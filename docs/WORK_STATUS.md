# Native D3D11 專案工作狀態

更新日期：2026-12-21
工作分支：native-d3d11-dev
本輪工作：擴充 HTML 測試 profiler，新增非同步 GPU timing、input／render latency、Raycaster 與 WebGL API CPU timing
最新人工 build log blob：719fb9f278359bffe9006a879761d7eaa61cffe0
最新人工 Debug runtime log blob：293005da7893718b6d3e8a5f89fb5bc36c4f1bcd
本輪 native C／HLSL source：未修改；僅修改 tests/html_test/silk_M.html 的測試量測探針
文件職責：本文件是唯一 current-state 摘要；日期化技術決策與遞迴影響檢查見 WORK_LOG.md；本輪完整結論見 LAST_WORK_REPORT.md。

## 最新驗證證據

### tests/compile.log

- Debug：math／profile／geometry／skirt regression **3,272,315 assertions PASS**；stocking-to-skirt native serial／parallel fixed-step trajectory **113 steps matched**；jobs regression PASS；wool deterministic test PASS（512×512 RGBA8、26,165 raised-fibre pixels、green channel [72,229]）；Win32 input integration **17/17 PASS**。
- Debug 與 Release 各編譯 **19 個 SM5.0 shader entrypoints**；兩者的 package／PE import audit PASS。
- Release 按政策不建置或執行 standalone math／jobs／wool／Win32 regression executables。
- App 的 PE imports 沒有 D3DCompiler、MSYS2 或 MinGW runtime DLL dependency；build-time shader checker 的 D3DCOMPILER_47.dll 不屬於 app package。

### tests/debug.log

- Win32 integration session 17/17 checks PASS；隨後 app 成功建立 **D3D11 Feature Level 11_1** device，不再出現舊版 SDKLayers 缺失造成的 DXGI_ERROR_SDK_COMPONENT_MISSING。
- Skin、torso、briefs、hosiery、skirt／wool／hem、per-leg yarn-shadow 等 renderer resources／material pipelines 初始化成功。
- Debug app 執行 **176 frames**，含 ordinary leg patch、rise patch、release settling 與 settling 期間 re-grab 路徑，最後正常 shutdown。
- Log 結算 13 CPU metrics、2 GPU metrics、4 dropped GPU queries、0 GPU query errors。`renderer.scene_draw_gpu` 平均 **27.8526 ms（n=172）**，`renderer.yarn_shadow_gpu` 平均 **0.7736 ms（n=77）**；兩者是局部 GPU scopes，均不是完整 frame time 或 FPS。

使用者本輪另回報最新 Debug／Release 畫面顯示正常。這是使用者提供的實機視覺觀察；Debug log 記錄的是 Debug runtime，Release 證據則是 compile/package log 加上使用者回報，不能混寫成 Release runtime log。

## 目前實作狀態

- **Core scene／geometry／interaction：**native geometry owners、camera、ray picking、pointer lifecycle、ordinary／rise patch、stocking CPU solver、release settling、body reflex／pose、body transform 與 skirt CPU simulation 已整合。
- **Renderer／materials：**11-slot renderer、skin／torso／briefs／skirt 專用 passes、hosiery far-to-near ordering 與兩側透明 passes、intact-yarn shadow caster／receiver，以及 skirt hem-edge map 的 GPU consumer 已 source-integrated；最新 Debug runtime log 記錄相應 resources／pipelines 初始化。逐材質 pixel/reference comparison 與實物 120D calibration 仍未完成；額外 D3D11 Debug Layer validation 屬 optional diagnostic，不是一般 Debug／Release 啟動 gate。
- **Stage 3B input：**Win32 integration replay 17/17 PASS；它使用 production WndProc，但 `WM_ACTIVATEAPP(FALSE)` 是注入訊息，不等同跨 process Alt+Tab，也不等同實體滑鼠硬體測試。
- **Stage 4 solver：**stocking→contact deposit→skirt fixed-step transaction 已整合；113-step native serial／parallel trajectory 已匹配。這只能證明該 native trajectory 的兩個執行路徑相同，不代表與 HTML 完整等價。
- **Stage 5 correctness freeze：**仍未完成。完整、獨立的 HTML fixed-step reference dataset 與 per-field/per-step tolerances 尚不存在。現有 no-pinch pull-swing checkpoints、mixed display/fixed-step clock regression 及 native serial／parallel comparison，皆是局部測試，不可替代完整 HTML oracle。
- **Build／package：**最新 compile log 的 Debug／Release build、19 個 SM5.0 entrypoints、package／PE audit 均 PASS；clean-machine deployment／首次啟動驗收尚未完成。
- **Performance：**目前有 Debug CPU QPC scopes 與局部 GPU timestamp scopes，並非完整 frame pacing／FPS baseline。Stage 5 correctness freeze 之前不改 authoritative CPU solver。Picker 仍是 triangle scan；BVH/refit 是待 profiling 證實收益後才考慮的 optimization，不列為 correctness blocker。


## 本輪 HTML profiler 更新

- 已修改 `tests/html_test/silk_M.html` 的測試用 profiler；不修改原始 `silk.html` 或 native C／HLSL。
- 保留 15 秒 capture、callback／frame interval、clamped display dt、accumulator remainder、實際 fixed-step count，以及 camera／reflex／contact／physics／skirt／derived-data／shadow／renderer CPU scopes。
- 新增 WebGL draw 與 buffer API entrypoint CPU call time；它只量到被 wrapper 的 GL methods，不等於完整 renderer JavaScript 或 driver cost。
- 新增可選 `EXT_disjoint_timer_query_webgl2` GPU timer scopes，分別量測 yarn-shadow 與主場景 render。只非阻塞 poll available query，處理 GPU disjoint；不呼叫 `gl.finish`、Flush 或同步 readback。若 extension 不支援會明確記錄 unsupported。
- 新增 pointer／wheel 的 `eventTimestampAgeMs`（handler entry 減 `Event.timeStamp`，作為 event timestamp age estimate）、dispatch 至 microtask 時間、事件至下一個 rendered RAF callback 返回的延遲，以及 `THREE.Raycaster.intersectObjects()` 的 CPU time、candidate object count 與 hit count。這些不是完整 OS hardware-to-display latency。原始 `hitCloth()` nearest-hit 另標註 skirt／hem／waistband／torso／briefs／hosiery／mask rejection 等 region 與 hosiery side；zoom-anchor 等其他 raycast 不帶此標籤。這只描述 HTML 測試頁命中，不改變 native 不支援 skirt grabbing 的範圍。Event-to-render 不是 OS input latency 或 display scan-out；Raycaster 指標涵蓋所有呼叫位置，不單指 `hitCloth`。
- 所有額外量測在 profiler recording 時才啟用；程式仍轉呼叫原始 WebGL method，且未改變 solver equations、fixed-step ordering、camera／input routing 或 rendering order。
- 更新後整份 HTML 的 7 個 inline script 均通過 V8 syntax parsing，所有替換 anchor 均唯一命中。**未在 Chrome／WebGL 實機執行新版 profiler**；目前沒有新版 GPU／input／raycast JSON，也不宣稱 GPU query 支援。
  
## 最新 HTML 性能資料（舊版 profiler capture）

- 來源：`tests/html_test/silk_M_perf_1797842321351.json`，capture timestamp `2026-12-21T08:38:25.612Z` UTC（台北時間 16:38:25.612），Chrome 159、1920×911、DPR 1、15 秒 unscripted operation。
- 實際記錄 16 rendered callbacks，平均 frame interval **1,012.2 ms**（p95 1,333.4 ms），effective RAF **0.99 Hz**；callback CPU time 平均 **254.863 ms**、p95／max **834.5 ms**。實際 fixed-step loop 共執行 **79 steps**，平均每個 rendered callback 4.938 steps、最多 5。
- CPU stage 平均值：`renderer.render` submission **154.762 ms**；`drape.step` **27.200 ms**；`drape.flush` **26.100 ms**；`tickReflex` **21.081 ms**；`physics` **15.937 ms**；stocking derived data **9.012 ms**（只有 8 個 samples）。`fixedStepTransaction` 是 nested aggregate，不可再與內部 stages 相加。
- 共 234 次 WebGL buffer upload，合計 **43,785,416 bytes**；平均每個 rendered frame 約 20.56 draw calls、551,046.5 estimated triangle primitives。最重的 frame 8 callback 為 **834.5 ms**，其中 renderer CPU submission **720.3 ms**，該 frame 有 57 次 upload calls。
- 這份 JSON **沒有 GPU timer query、pointer dispatch／event-to-render 或 Raycaster timings**，因為它是在本次擴充前產生。故只能說 CPU-side renderer submission 是最大已量測 scope；不能據此斷言 GPU 是瓶頸，也不能把 5–10 秒操作延遲歸因於 Raycaster／單一 solver function。RAF 約一秒一次而 display dt clamp 到 55 ms，代表本次顯示／模擬時鐘明顯落後實際時間；低 sample count 與 unscripted trajectory 亦不構成穩態 FPS。
  
## Stage 5 correctness baseline

- **仍未完成。**現有 profiler 只輸出 timing／WebGL counters，沒有逐 fixed substep 的 stocking node／velocity、collision／stitch-copy、contact field、skirt pos／prev 或 tolerances；native serial／parallel matching 不能充當 HTML golden oracle。
- 下一個正確性閘門仍是獨立、可重複的 HTML reference capture：凍結 deterministic initial state、display/fixed clock、input／wind trajectory，逐 substep 保存必要 state，再接入 native regression。不能用 unscripted performance run 產生的 state 或 native 自產資料冒充 oracle。


## 已核實、不得再列為「尚未實作」

1. `src/renderer_pick.c::silk_renderer_pick_surface` 讀取 pose 後的 live leg-skin／stocking mesh arrays；skirt simulation initialized 時讀取 simulation-owned current outer／hem meshes。`src/main.c`、renderer、picker 與 drag 共用同一 `SilkBodyTransform`。
2. Yoke／abdomen／pelvic saddle／briefs／waistband 是 body-local 靜態 geometry，並非缺少每幀獨立 deformation update；它們隨共同 body transform 映射。不可把「靜態 rest mesh」誤判成 picker 未同步。
3. Skirt simulation owner 在 dirty flush 時產生 192-bin RGBA hem-edge profile；renderer 建立／更新 192×1 texture，HOSIERY／skin／briefs shader consumers 取用。它不是每腿 1024×1024 intact-yarn depth／coverage target。
4. Hosiery far-to-near transparent draw ordering、Cull Front／Cull Back passes、alpha blending、depth-write disabled，以及 per-leg intact-yarn shadow passes均已 source-integrated；尚待的是逐材質 reference／pixel acceptance，不是缺少這些 source paths。
5. 一般 Debug 使用 Direct3D core runtime，不強制要求 SDKLayers／D3D11 Debug Layer；Feature Level 11_1 仍是硬性要求。

## 下一個正確工作閘門

先建立可重複執行的獨立 HTML reference capture，凍結 deterministic initial state、display/fixed clock、input／wind trajectory，逐 substep 保存 stocking node／velocity、collision 與 chart-copy state、contact field、skirt simulation state 及 tolerances；再將資料接入 native regression。沒有獨立 HTML 輸出前，不得用 native 自產數值充作 golden values。

其餘未完成 acceptance：逐材質 pixel/reference comparison、120D 實物校準、真正 OS Alt+Tab/deactivation 與實體滑鼠 smoke、clean-machine deployment、完整 Release frame pacing／性能基線。只有在 reference freeze 後且 profiler 顯示 picker 是瓶頸時，才評估 BVH/refit。

## 測試與驗證政策

1. `scripts/build.sh debug` 必須持續執行完整 `make test`；目前所有 math／geometry／camera／picking／physics／jobs／wool／Win32 tests 仍保護 active contracts，不因單次 PASS 而退役。
2. `scripts/build.sh release` 不執行 standalone regression executables；仍須完成 app／CSO build、package 與 PE audit。
3. 不修改或覆寫人工 `tests/compile.log`／`tests/debug.log` 以製造本輪測試結果。這次讀取的是 repository 現存 blob；本輪沒有在此環境重跑 Windows/UCRT64 build 或 D3D11 runtime。
4. 白色 diagnostic background 依 WORK_PROMPT 保留，除非使用者明確要求移除。
5. 本輪沒有修改 C／HLSL／CSO／Makefile／build script，也沒有複製 `native-d3d11-foundation` 程式碼。