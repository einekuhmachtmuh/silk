# Native D3D11 專案工作狀態

更新日期：2026-12-21
工作分支：native-d3d11-dev
本輪工作：檢查指定 HTML performance JSON；將測試 profiler capture 延長至 30 秒並擴大 GPU query pool
最新人工 build log blob：719fb9f278359bffe9006a879761d7eaa61cffe0
最新人工 Debug runtime log blob：293005da7893718b6d3e8a5f89fb5bc36c4f1bcd
本輪程式碼：僅修改 tests/html_test/silk_M.html 的測試 profiler 設定；native C／HLSL／CSO 未修改。另同步 IMPLEMENT_DETAIL、WORK_LOG、WORK_STATUS、LAST_WORK_REPORT。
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


## 前輪 HTML profiler 更新

- HTML test profiler attribution commit：[15b74ca6c58ae610d1a0c7a2ca6e3240e9e43eaf](https://github.com/einekuhmachtmuh/silk/commit/15b74ca6c58ae610d1a0c7a2ca6e3240e9e43eaf)；frame interaction follow-up commit：[b15647a8e82dbc03fd16fec317714ccd2ace2a48](https://github.com/einekuhmachtmuh/silk/commit/b15647a8e82dbc03fd16fec317714ccd2ace2a48)。兩者只修改 `tests/html_test/silk_M.html`，final blob `c512e62d90f3be420afabeed61ad392d87f23815`。原始 `silk.html`、native C／HLSL／CSO、build scripts 與人工測試 log 未修改。
- 保留原有 15 秒 capture、callback／frame interval、clamped display dt、accumulator remainder、實際 fixed-step count、CPU scopes、GPU timer capability check、input timing、Raycaster 與 WebGL draw／buffer counters。
- 新增 renderer `renderBufferDirect()` per-call CPU timing：記錄 `yarnShadow`／`sceneRender` pass、object／material name/type、material side／transparency／depthWrite、geometry position/index count、group range 和 per-call duration；raw sample 上限 4096，summary 提供 by-pass 與最慢呼叫。
- WebGL draw／buffer methods 現在保存 per-call method/category/frame/duration，raw sample 上限 8192；summary 按 API method 分組並列出最慢呼叫。這些時間均巢狀於 renderer CPU submission，不可與外層 scope 相加，也不代表 GPU execution time。
- 每個 RAF frame 增加 read-only interaction snapshot：stocking held／settling、skirt active／pinched／pinned、camera orbit、pointer capture、keyboard；draw／GL API samples 用 frame index 對回狀態，讓慢呼叫能與實際操作階段關聯。
- 修正 Raycaster input attribution：測試頁的 `capturePointer(e)` 以 `hitCloth(e.type)` 傳入 pointer event type，nearest-hit tag 將事件型別附加至對應 Raycaster sample；其他 raycast 仍可標記 `other`。
- `yarnShadows()` 與主場景 `renderer.render()` 外的 profiler-only pass marker，令 GPU timer extension 不支援時仍可分類各自 CPU draw submissions。GPU query 如有支援仍只非阻塞 poll；不呼叫 `gl.finish`、Flush 或同步 readback。
- 遞迴影響檢查：`hitCloth` 只新增診斷參數，不改變 nearest-hit、blocker／hem／mask、return value、pointer capture、patch／drag 或 solver；renderer／GL wrappers 只在 recording 時呼叫原方法，保留 receiver／arguments／return／exception；pass marker 不改動 render order。探針有額外 CPU timing／sample allocation overhead。
- 驗證：前輪 GitHub read-back 確認兩個 profiler commits 均只改一個 test HTML file，profiler script 及修改後 `hitCloth()`／`animate()` function bodies 通過 V8 syntax parsing，各次 source replacement anchors 均唯一命中。其後指定的 15 秒 JSON 已包含 per-draw／per-API samples、frame interaction snapshots 與 pointerdown Raycaster attribution；但本輪剛調整的 30 秒版本尚未在 Chrome／WebGL 實機執行。

## 最新 HTML 性能資料（2026-12-21 17:19 capture）

- 來源：[tests/html_test/silk_M_perf_1797844796969.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797844796969.json)，blob `4324b1f45dc2607392ad690854ac0ea7b2a9431e`。Capture `2026-12-21T09:19:40.546Z` UTC（台北 17:19:40）、Chrome 159／Windows 10、1920×911、DPR 1、15 秒。
- 14 rendered callbacks；frame interval mean **1,192.269 ms**、p95／max **1,550 ms**，effective RAF **0.84 Hz**。Callback CPU mean **308.586 ms**、p95／max **624.5 ms**；14 個 display dt 全部 clamp 至 55 ms；實際 fixed steps **69**（mean 4.929／callback，max 5）。
- CPU stage mean：`rendererSubmit` **179.007 ms**；`skirtStep` 33.021 ms；`skirtFlush` 35.693 ms；`physics` 21.000 ms；`reflexPose` 19.464 ms；`yarnShadowUpdate` 12.200 ms。Fixed-step transaction 54.079 ms 包含內部 solver stages，不可與子 stages 相加。
- `renderBufferDirect` 有 **317** samples（295 sceneRender／22 yarnShadow）；mean **6.850 ms**、p95 **13.9 ms**、max **241.2 ms**。最慢呼叫屬 sceneRender、21,349 positions／124,416 indices、transparent=true、depthWrite=false；objectName／materialName 均為 null，尚不能精確辨識 mesh。單次慢呼叫不能直接代表每 frame 穩態成本。
- `drawElements` 317 calls：mean **0.991 ms**、max **161.9 ms**；`bufferSubData` 161 calls：mean **2.021 ms**、max **160.3 ms**；`bufferData` 44 calls：max **0.3 ms**。這些是巢狀於 renderer submission 的 JavaScript／WebGL API CPU 呼叫時間，不是 GPU execution time，也不可與外層 scope 相加。
- Input events **218**；Raycaster **40** 筆且全部正確標記為 `pointerdown`，mean **25.075 ms**、p95 **53.6 ms**、max **101.4 ms**。Pointer event 到下一個 rendered RAF callback 返回的平均值約 **396–426 ms**（依事件類型），max **809.9 ms**；event timestamp age 不是 OS hardware latency 或實際 display presentation latency。
- `EXT_disjoint_timer_query_webgl2` supported，但 yarnShadow／sceneRender 都沒有已完成 samples；capture end 尚有 **28 pending**，disjoint／errors／skipped 均為 0。GPU 執行時間與 driver/backpressure 因果仍未確定；不得由 CPU GL call duration 推論 shader 是唯一瓶頸。
- 結論：嚴重 frame starvation 已再次重現；15 秒仍只有 14 個 callbacks，故延長至 30 秒以取得更多歸因樣本。這不是穩態 FPS 測量，也不會自行改善掉幀。測試頁 profiler 已改成 30 秒、64 query slots；尚未經 Chrome／WebGL 實機確認。

## Stage 5 correctness baseline

- **仍未完成。**現有 profiler 只輸出 timing／WebGL counters，沒有逐 fixed substep 的 stocking node／velocity、collision／stitch-copy、contact field、skirt pos／prev 或 tolerances；native serial／parallel matching 不能充當 HTML golden oracle。
- 下一個正確性閘門仍是獨立、可重複的 HTML reference capture：凍結 deterministic initial state、display/fixed clock、input／wind trajectory，逐 substep 保存必要 state，再接入 native regression。不能用 unscripted performance run 產生的 state 或 native 自產資料冒充 oracle。


## 本輪 profiler 30 秒延長（2026-12-21）

- Source commit：`19c83a5b69ab73d559b88e6aee2fd9517855d8f9`；`tests/html_test/silk_M.html` 的 `DURATION_MS`／按鈕標籤改為 30 秒，WebGL asynchronous query pool 由 32 增至 64。Profiler 其餘 timing scopes、input attribution、interaction snapshots 與應用程式更新順序未改。
- Detail commit：`c06a5c9bee7d40eb061973c76f76181300ade556`；同步 `docs/IMPLEMENT_DETAIL.md` §10.3。
- WORK_LOG commit：`40f52f1737f12f6a2b21ccce4d0a00f4381e9463`；記錄 JSON 判讀、改動與影響界線。
- 這只是測試採樣容量調整，沒有證明 GPU queries 會在 30 秒內完成。仍使用 availability polling，禁止同步 query wait／`gl.finish`／Flush；Chrome／WebGL 新 capture 待實機測試。
- 本輪沒有修改 authoritative `silk.html`、native solver／renderer／HLSL、build、ABI 或人工測試 logs；沒有重跑 Windows build／native regression／D3D11 runtime。

## 已核實、不得再列為「尚未實作」

1. `src/renderer_pick.c::silk_renderer_pick_surface` 讀取 pose 後的 live leg-skin／stocking mesh arrays；skirt simulation initialized 時讀取 simulation-owned current outer／hem meshes。`src/main.c`、renderer、picker 與 drag 共用同一 `SilkBodyTransform`。
2. Yoke／abdomen／pelvic saddle／briefs／waistband 是 body-local 靜態 geometry，並非缺少每幀獨立 deformation update；它們隨共同 body transform 映射。不可把「靜態 rest mesh」誤判成 picker 未同步。
3. Skirt simulation owner 在 dirty flush 時產生 192-bin RGBA hem-edge profile；renderer 建立／更新 192×1 texture，HOSIERY／skin／briefs shader consumers 取用。它不是每腿 1024×1024 intact-yarn depth／coverage target。
4. Hosiery far-to-near transparent draw ordering、Cull Front／Cull Back passes、alpha blending、depth-write disabled，以及 per-leg intact-yarn shadow passes均已 source-integrated；尚待的是逐材質 reference／pixel acceptance，不是缺少這些 source paths。
5. 一般 Debug 使用 Direct3D core runtime，不強制要求 SDKLayers／D3D11 Debug Layer；Feature Level 11_1 仍是硬性要求。

## 下一個工作閘門

1. **先完成 performance attribution retest：**以更新後的 `tests/html_test/silk_M.html` 固定 viewport／DPR／camera／lighting／browser／GPU，重做 30 秒裙料／絲襪拖動及左右鍵 orbit；檢查 `summary.renderBufferDirect`、`renderCalls[]`、`summary.glApiCpuMs`、`glApiCalls[]` 與已修正 pointerdown association 的 `raycasts[]`。在得到這份新 JSON 前，不宣稱本輪找到單一 draw／API root cause，也不據此提交 renderer optimization。
2. **Stage 5 correctness freeze 仍是 solver 修改前的硬閘門：**獨立建立 deterministic HTML reference capture，凍結 initial state、display/fixed clock、input／wind trajectory，逐 substep 保存 stocking node／velocity、collision／stitch-copy、contact field、skirt simulation state 及 tolerances，再接入 native regression。不能用 unscripted performance capture 或 native 自產資料冒充 HTML golden oracle。

其餘未完成 acceptance：逐材質 pixel/reference comparison、120D 實物校準、真正 OS Alt+Tab/deactivation 與實體滑鼠 smoke、clean-machine deployment、完整 Release frame pacing／性能基線。只有 Stage 5 correctness freeze 完成，且 profiler 證實 picker 是瓶頸時，才評估 BVH/refit。

## 測試與驗證政策

1. `scripts/build.sh debug` 必須持續執行完整 `make test`；目前所有 math／geometry／camera／picking／physics／jobs／wool／Win32 tests 仍保護 active contracts，不因單次 PASS 而退役。
2. `scripts/build.sh release` 不執行 standalone regression executables；仍須完成 app／CSO build、package 與 PE audit。
3. 不修改或覆寫人工 `tests/compile.log`／`tests/debug.log` 以製造本輪測試結果。這次讀取的是 repository 現存 blob；本輪沒有在此環境重跑 Windows/UCRT64 build 或 D3D11 runtime。
4. 白色 diagnostic background 依 WORK_PROMPT 保留，除非使用者明確要求移除。
5. 本輪沒有修改 C／HLSL／CSO／Makefile／build script，也沒有複製 `native-d3d11-foundation` 程式碼。