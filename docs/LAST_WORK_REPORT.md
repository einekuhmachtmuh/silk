# Native D3D11 — 本輪工作報告

日期：2026-12-20
分支：native-d3d11-dev
起始 branch HEAD：0411c793938e6f6fdfaeff6021899af4c64ae41a
source slice：HTML no-pinch body-swing multi-phase reference trajectory regression（Stage 5）

## 目前工作狀態

使用者回報最新 Debug／Release 的所有畫面功能正常。最新人工記錄亦包含 D3D11 Feature Level 11_1 runtime smoke、普通／rise hosiery patch、release settling／re-grab、camera orbit ownership、正常 shutdown，以及完整的 Debug／Release shader/package build evidence。

目前 `tests/compile.log` 記錄 Debug math suite **3,261,268 assertions PASS**、113-step serial／parallel stocking-to-skirt trajectory match、jobs regression 與 deterministic wool test；Debug／Release 各編譯 19 個 SM5.0 entrypoints，兩組 package／PE audit 通過。Release 按政策略過 standalone regression executables。`tests/debug.log` 記錄 FL 11_1、337 frames、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors。GPU 平均 scope 為 scene draw 25.3743 ms（n=333）及 dirty yarn shadow 0.7737 ms（n=198）；兩者都不是完整 frame time／FPS。

上述人工 log 已包括前一輪 `silk_test_body_pose_reflex_reference`，但早於本輪新增的 450-step body-swing oracle；不可把現有 PASS 數字延伸到新 fixture。

## 本輪實作

### HTML no-pinch body-swing trajectory

擴充 `tests/math_test.c::silk_test_body_swing`，在既有固定 target held response、360-step release settle 與 invalid-input failure-atomicity checks 之外，新增 450 個 1/90 s fixed-step trajectory samples。輸入包含三段 held pull、變動 x／y target 與 tension、兩段中間 release、兩次 re-grab 及最後 release tail；每個 released step 故意傳入 stale nonzero target／tension。

Test oracle 獨立計算 HTML `physics(dt)` 的 no-pinch path：released 時 tension 依 `exp(-9dt)` 衰減；held target x／y 分別乘 0.065／0.05；spring／damping 為 62／6，先更新 velocity 再更新 offset。Target z 也刻意變動，確保 sway 不錯誤消費 z。每一步比較 offset、velocity、tension。

原頁 `drape.pinch` forcing 不納入 oracle，符合本專案固定排除項目。這個測試不修改 runtime behavior。

## 來源與遞迴影響檢查

- HTML source：`silk.html` `physics(dt)`，lines 43133–43145；與 `docs/SILK_REF.md` §14.7.4／§14.30 對照。
- Native mapping：`SilkBodySwing` 與 `silk_body_swing_step` 位於 `src/body_pose.h`／`src/body_pose.c`；main 每個 1/90 s substep 在 contact clear 後、stocking solver 前呼叫。
- 檢查 held／release tension semantics、fixed-step ordering、target local x/y/z、pinch exclusion、test main registration、existing failure-atomicity cases、Debug automatic regression target。沒有修改 production C、camera／pointer、picker、stocking／skirt solver、renderer／resource ownership、HLSL／CSO、Makefile、build scripts、silk.html 或人工 test logs。
- 同步修改 `docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、`docs/IMPLEMENT_PLAN.md`、`docs/WORK_STATUS.md`，並完整重寫本報告。未從 `native-d3d11-foundation` 複製程式碼。

## 驗證界線

本輪新增的 450-step fixture 尚未執行。現有人工 `tests/compile.log`／`tests/debug.log` 是修改前最新基線，應保留而不改寫；本輪環境沒有 MSYS2 UCRT64／MinGW-w64、Windows SDK、D3DCompile 或 D3D11.1 runtime，故未執行 `scripts/build.sh debug`、`scripts/build.sh release`、完整新 math regression、shader compilation、package／PE audit 或 native runtime。

本次沒有需要截圖才能判斷的視覺修改，因此未要求新增實機圖片。使用者的「最新 Debug／Release 畫面功能正常」回報予以記錄，但不宣稱 pixel diff、完整 HTML numerical equivalence、D3D11 debug-layer resource-hazard audit、clean-machine acceptance 或 120D 物理樣本校準已完成。

## 下一驗收閘門

在目標 UCRT64 先執行 `scripts/build.sh debug`，確認新增 450-step oracle 與完整 regression suite PASS；再執行 `scripts/build.sh release`，確認 19 個 runtime CSO、package 與 PE audit。Stage 5 仍須補足完整 HTML fixed-step golden values／容差、Win32 pointer capture／focus／resize replay、pose／strain／normal 逐步比較，以及 hardware／driver／scene metadata；Stage 3A／3B／4 的 pixel、D3D11 debug-layer 與素材校準 acceptance 仍未完成。
