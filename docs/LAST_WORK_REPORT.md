# 本輪工作報告：stocking／skirt fixed-step runtime connection（2026-12-19）

## 1. 起始狀態與工作依據

- Repository：einekuhmachtmuh/silk；branch：native-d3d11-dev。
- 本輪實際起始 HEAD：560fcfe6666bb5f4e0d0a46e395b19f7d8eedffc。
- 依 WORK_PROMPT 指示，先讀 docs/WORK_PROMPT.txt、前次 docs/LAST_WORK_REPORT.md、docs/WORK_STATUS.md、tests/compile.log／tests/debug.log，再讀 docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、docs/SILK_REF.md、docs/NAMING_CONVENTIONS.md 與 Markdown／LaTeX 規範；另核對本分支 silk.html 的 drag／physics／drape／frame loop 相關段落。
- 語意依據為目前分支 silk.html 與 project override。沒有將 native-d3d11-foundation 的大段 native source 移植到 dev；本輪也沒有修改 HLSL、Makefile、build scripts 或 test source。
- 本輪未要求實機圖片；工作範圍是接通既有 CPU solver／renderer APIs，目標平台驗證仍未執行。

## 2. 開始時可核實的狀態

- Stocking ordinary／rise CPU reference solver、own／peer radial collision、ordinary face correction、rise canonical-copy synchronization、release park、stocking-to-skirt contact deposit，以及 silk_stocking_update_derived_data 均已有 CPU source，但 main fixed-step loop 尚未呼叫。
- src/main.c 只計算／clamp frame dt，將 frame_dt_seconds 丟棄後直接 draw；skirt simulation 尚未每 substep 推進。
- Win32 pointer-up／capture-loss cleanup 會立即 destroy patch，令已寫好的 release-settling solver lifecycle 無法由正常 pointer release 延續。
- Renderer 有 11 組 immutable vertex／index buffers，左右 stocking 初始從 rest arrays 上傳；picker 卻讀取 stocking mutable current arrays。若只接 solver，CPU picker 與畫面 geometry 會分離，必須同時更新 GPU stocking streams。
- silk.html 的固定步依序 clear transient contact → physics(step)（stocking update／contact deposit）→ drape.step(step, grab, windTime)；全部 steps 後才 flush skirt、更新 body／derived data 與 render。本輪按此順序接入已有 CPU owner，未假造尚未存在的 pose／flush API。

## 3. 程式修改

### 3.1 Main fixed-step transaction

src/main.c 新增 silk_main_fixed_substep，並以 QPC display dt、0.055 s clamp、1/90 s accumulator 執行固定步：

1. 每個真正執行的 substep 呼叫 silk_skirt_clear_collision_contact，只清 transient contact field。
2. 如有 ordinary／rise patch，建立同一步 SilkSkirtStockingPull（origin 為 pick position、target 為 drag target、held 取自 drag state），呼叫 silk_stocking_step_cpu_reference；solver 於碰撞與 seam／canonical-copy 修正後 deposit contact。
3. 呼叫 silk_skirt_step_cpu_reference 消費同一步 contact。即使 pointer 已 up，release-settling 期間仍傳入 non-null pull 且 held=false，讓 skirt 維持 HTML 所需 wake interval；held=false 不會施加 held pull。
4. Stocking solver park 後，清除 SilkStockingInteraction。該 substep 的 skirt step 已先使用 non-null release pull 完成。
5. 全 display frame 的 fixed substeps 完成後，若 patch 仍 active，呼叫一次 silk_stocking_update_derived_data；沒有 substep 時不 clear contact、不推進 CPU solver、不更新 stocking stream。

Accumulator wind timestamp 依 wind_clock - accumulator + fixed_step 計算；minimize 等待時沿用既有 QPC rebase，沒有累積背景時間。

**未實作項目：**silk_body_update_pull_swing、display-frame reflex／pose、collider pose travel 與 body transform／world matrix 尚無目前可呼叫的 source API，因此本輪沒有以虛構函式或替代算法填補。silk_skirt_flush_render_mesh 也尚不存在，故 skirt solver 雖會推進，renderer 尚不會顯示 skirt dynamic deformation。

### 3.2 Win32 release／capture lifecycle

src/win32_app.c 的 silk_win32_end_stocking_interaction 新增 preserve_for_settling 分支：

- 正常 pointer-up、capture-changed、cancel、focus-loss／app deactivation：若仍 held，呼叫 silk_stocking_end_drag 清除 held／重設 release age，保留 patch／drag state。後續 mouse move 不再改 target，cursor 回復 arrow。
- Begin-drag／SetCapture 失敗：立即 destroy patch／zero interaction，不啟動 settling。
- Solver 達到 park threshold 後，由 main loop 清除 interaction；shutdown 仍有明確 destroy path。
- 已靜態核對所有 helper call sites 均使用新的四參數簽名；WM_CAPTURECHANGED 的重入路徑在 held 已 false 時不會重複 destroy patch。

### 3.3 Dynamic stocking diagnostic vertex streams

src/renderer.h／src/renderer.c：

- SilkRendererDebugMesh 增加 vertex count 與 dynamic-buffer metadata。
- 兩側 stocking VB（slot 6／7）使用 D3D11_USAGE_DYNAMIC + D3D11_CPU_ACCESS_WRITE；其餘 9 組 scene VB 仍 immutable；所有 11 組 IB 保持 immutable。
- Stocking VB 初始從 current positions／normals 建立，而非 rest arrays；這保留 scene build 時已 join 的 rise-copy current normals，並與 CPU picker 起始狀態一致。
- 新增 silk_renderer_update_stocking_meshes：validate current positions／normals finite，對左右 stocking streams 各執行一次 D3D11_MAP_WRITE_DISCARD、複製 current SilkRendererDebugVertex 後 Unmap。由 main 在全部 substeps／derived data 完成後、draw 前呼叫一次。
- 沒有改 diagnostic HLSL、opaque／depth state、white clear color、draw order 或正式材質路徑。CPU picker 與 GPU stocking geometry 在 code path 上使用相同 current arrays；仍待 D3D11 runtime 驗證。

### 3.4 Diagnostic clarity

- main CPU timing scope label 由 renderer.static_geometry 改為 renderer.diagnostic_pass，避免新 stocking dynamic streams 接入後仍誤稱整個 draw pass 為 static geometry。
- Renderer resource error labels 改用 diagnostic terminology；stocking mesh slot 6／7 改用 named constants。

## 4. 遞迴影響檢查

- SilkStockingInteraction owner／patch memory：正常 release 保留 owner 至 park；setup failure／shutdown 清理；沒有改 patch alloc／free API。
- SilkSkirtCollisionHull：仍由 scene 擁有；main 每 substep clear，stocking solver 借用並 deposit，隨後 skirt solver 消費；main helper 返回前沒有保存 stack SilkSkirtStockingPull pointer。
- Fixed step：Stocking solver 需要的 dt 直接取 SILK_SKIRT_FIXED_STEP_SECONDS，值與其 1/90 s contract 相同；contact clear 僅在 accumulator 真正執行 substep 時發生。
- Renderer：11 slots 未變；stocking slot indices 6／7 與 create/draw/update/destroy 路徑一致；兩個 dynamic VBs 的 byte width／vertex count 沿用同一 mesh；IB 使用 immutable usage／無 CPU access。Map failure／non-finite data 會使 update fail 並中止該 frame，不繼續 draw。
- Picker：仍讀 SilkStockingMesh.positions/normals；initial VB 也從同一 current arrays 建立；solver 有執行時於 draw 前同步 GPU VB。其他 blocker meshes 沒有改變。
- Win32：搜尋並核對 silk_win32_end_stocking_interaction 所有呼叫點，包括 WM_LBUTTONUP、WM_CAPTURECHANGED、WM_CANCELMODE、WM_KILLFOCUS、WM_ACTIVATEAPP 與 failure path；shutdown 在 renderer destroy 前清理 patch owner。
- SILK_RENDERER_DEBUG_MESH_COUNT、public renderer API、main.c consumers、C/HLSL vertex layout未改；SilkRendererDebugVertex 仍是 position + normal float3。未發現 SilkRendererDebugMesh positional initializer。
- 沒有修改 tests/math_test.c、tests/compile.log、tests/debug.log、HLSL／CSO build inputs、Makefile 或 scripts。

## 5. 文件同步

本輪更新：

- docs/IMPLEMENT_PLAN.md：Stage 3B／4 狀態、fixed-step runtime connection 與 12.1 flow node。
- docs/IMPLEMENT_DETAIL.md：§4.11、§5.4、§5.6、§8.2.5–8.2.6 的 runtime status 與實際呼叫順序。
- docs/SILK_REF.md：§12.2 quick index、§14.15 current runtime map、§14.16 本輪 integration slice、§15 驗證限制。
- docs/WORK_STATUS.md：重寫為單一目前狀態，移除舊有多份互相矛盾的 baseline／完成狀態。
- docs/LAST_WORK_REPORT.md：以本報告取代前一輪 report。

人工 logs 未改。

## 6. 驗證結果與限制

**本輪沒有執行目標 MSYS2 UCRT64 build／math_test，也沒有執行 Windows D3D11.1 runtime。**目前工作環境不能提供專案規定的目標 compiler、Windows SDK／D3D11 device 與實機輸入環境；GitHub push workflow runs／commit combined status 查詢也沒有回傳 records。

可核實的舊人工 baseline（不是本輪 PASS）：

- tests/compile.log：Debug／Release math_test 各 2,973,559 assertions；35,719／35,719 samples hit、0 misses；minimum clearance 0.00567703593、maximum penetration 0、maximum hull underestimate 0；70-ray bucket／exhaustive cross-check PASS。這是本輪起始 HEAD 560fcfe 的 source snapshot，早於本輪五個 runtime files 的修改。
- tests/debug.log：D3D11 Feature Level 11_1、444 frames、正常 shutdown；app.message_pump／renderer.static_geometry 是舊 log 的 local CPU timing scope，不是 GPU time、完整 frame time 或 FPS；同樣早於本輪修改。
- 因此新增 main／Win32／renderer code 只能標示 source implemented／not yet verified。不可聲稱 Debug／Release build、math_test、D3D11 runtime、release interaction 或 visible deformation PASS。
- 本輪沒有索取或分析實機圖片；不產生未經實機執行的示意截圖。

## 7. 本輪 commits

### Source

- bbfcdfca533d9ef843a9133d7d1837c7d1ffd896 — integrate CPU stocking and skirt fixed steps（src/main.c）。
- 784671b70b64c6cd9bf55eab58413de71703227b — preserve stocking patches through release settling（src/win32_app.c）。
- 96a6b5ebe7d69a453874040e5d690113011881e1 — expose dynamic stocking vertex upload（src/renderer.h）。
- 6fddb55bfb9e0dc5a2318a8dc8ebbffaf12f4cb9 — stream current stocking vertices to diagnostic renderer（src/renderer.c）。
- 1045718547ca7b64d93511981533509400d0ff38 — name diagnostic stocking mesh slots（src/renderer.c）。
- d376519b5fc57c07e2c42de1f4732a689450d179 — rename diagnostic renderer timing scope（src/main.c）。
- 6ec9e65ca6757ac1353409ea54bead2226d2b4f9 — initialize stocking streams from current chart data and clarify diagnostic resource labels（src/renderer.c）。

### Documents

- 1e14ca1947672a4d24eef5fe2d2134caa830ee03 — update fixed-step implementation status（docs/IMPLEMENT_PLAN.md）。
- 26252037d11ccf1565759c1c55c99f8e5b8dd5d5 — document fixed-step and release integration（docs/IMPLEMENT_DETAIL.md）。
- bde9d3099e8a1f7a65aa540a0d0a3c5ed57c4652 — refresh native runtime source index（docs/SILK_REF.md）。
- 5c7385ef6474cda0acbbe334737aa009d0c1b818 — refresh native project work status（docs/WORK_STATUS.md）。
- c1d716f80ce35fc23ddbf327682b632e8a09b38b — correct picker and solver status（docs/IMPLEMENT_PLAN.md）。
- 29f3644e79648290885a6a98b3dc779436533759 — correct derived-data integration status（docs/IMPLEMENT_DETAIL.md）。

第一次寫入本報告的 commit 為 c0430ac0c469a04f0311418629efd385fca7a27c；之後的兩筆文件修正均已再度納入本報告。本次最後更新本報告後的 branch HEAD 以 GitHub branch metadata 為準。
