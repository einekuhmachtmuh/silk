# Native D3D11 專案工作狀態

更新日期：2026-12-21
工作分支：native-d3d11-dev
本輪工作：擴充 HTML 測試 profiler，記錄實際 fixed steps、分段 CPU timing 與 WebGL upload bytes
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

- 已修改 `tests/html_test/silk_M.html` 的測試用 profiler，錄製窗由 5 秒改為 15 秒；不修改原始 `silk.html`。
- 每個 RAF callback 記錄實際 callback duration、frame interval、clamped display dt、fixed-step accumulator remainder，以及 `animate()` 迴圈實際執行的 fixed-step 數；移除從 frameDelta 推算 `estimatedSubsteps` 的錯誤代理值。
- 新增 camera update、display-clock reflex、contact clear、HTML `physics(step)`、`drape.step`、fixed-step transaction、`drape.flush`、body transform、stocking derived data、UI/uniform、yarn-shadow 與 renderer CPU submission 的分段計時。各 stage 是 callback 內的巢狀 scope，不可與 callback 或 transaction totals 相加。
- WebGL counters 擴充至 indexed/non-indexed、triangle strip/fan 與 instanced draw calls；記錄 `bufferSubData`／typed-array `bufferData` 上傳次數與 bytes，並將 numeric `bufferData` allocation bytes 分開。Triangle primitive 數是由 draw mode／count 推估值，不是 GPU counter。
- 原先兩份 JSON 僅有 5／6 frames；其 `avgFPS` 約 0.9／1.0、`avgMainThreadMs` 約 421.940／241.433 ms，樣本不足以形成穩態 FPS／效能結論。新 profiler 尚未由瀏覽器重新執行，等待新 JSON 才能做 phase attribution。
- 新 profiler 已通過 V8 syntax parsing，並以隔離 mock RAF／DOM 測試驗證 JSON capture／summary（2 frames、3 fixed steps）；mock WebGL 測試驗證 4 draw calls、20 個推估 triangle primitives、20 upload bytes 與 2,048 allocation bytes。這些只驗證 probe logic，不是 Chrome／GPU 實機測試。
- **Stage 5 仍未完成：**本輪只補效能 scope，沒有捕捉／輸出 stocking、contact field、skirt 的逐 fixed-step golden states；不得把 profiler JSON 當成數值 oracle。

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