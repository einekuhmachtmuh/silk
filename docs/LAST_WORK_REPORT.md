# Native D3D11 — 本輪工作報告

日期：2026-12-20  
分支：native-d3d11-dev  
起始 HEAD：e02ddcb4d80cb3322b0ba1def07adc1d157e2574
本輪提交：4fedece3b7237383f2f1c16e6abac6efb0955bf3

## 工作狀態與最新驗證

使用者確認最新 Debug／Release 的所有畫面功能正常。這項實機回報作為目前視覺 smoke-test 結果；未附原始 PNG，因此不視為 pixel diff、逐材質 reference equivalence 或 D3D11 debug-layer audit。

目前人工 logs 已由較早的工作報告後續更新。起始 HEAD 的 e02ddcb 是 test log commit，parent 為 140ba629，該 commit 只更新 tests/compile.log 與 tests/debug.log。因此目前 logs 覆蓋當時已提交的 Stage 5 113-step serial／parallel fixture 與 skirt hem-edge profile single-owner source；舊文件中「logs 早於這些 source changes」的結論已過時。

- tests/compile.log：Debug math/profile/geometry/skirt tests 通過 **3,259,226 assertions**；serial／parallel stocking-to-skirt trajectory **113 fixed steps matched**；jobs regression 與 deterministic wool_test 通過。Debug／Release 各編譯 **19 個 SM5.0 entrypoints**（合計 38 次），兩組態皆完成 package／PE audit；application 沒有 MSYS2／MinGW runtime DLL imports，也沒有 D3DCompiler runtime dependency；build-time shader_checker 未打包。Release 依 policy 不建置／執行獨立 regression executables。該 log 記錄的是 scripts/build.sh debug／release；沒有另行聲稱使用者獨立執行 shell command make test。
- tests/debug.log：D3D11 Feature Level 11_1、3 background workers plus caller、Debug 8-slot timestamp profiler；skin／torso／briefs／skirt／hosiery／兩腿 yarn-shadow resources 初始化及 11 meshes upload 成功；記錄普通／rise patch、release settling、captured-hit re-grab、background orbit、skirt click consumed。Renderer 與 CPU scene 正常 cleanup。實際 summary：**638 frames、13 CPU metrics、2 GPU metrics、4 dropped、0 query errors**。
- GPU average：renderer.scene_draw_gpu 24.8883 ms（n=634）；renderer.yarn_shadow_gpu 0.7806 ms（n=379）。前者不含 yarn-shadow／Present，後者只量實際 dirty caster redraw；都不是完整 frame time／FPS。CPU scopes 巢狀，不能相加；沒有 Release timing、相同軌跡 A/B 或 per-material breakdown。

較早文件中的 957／1,158 frames 及 3,258,546 assertions 與目前 log 不一致，應以目前 log 實際內容為準。GitHub Actions branch workflow-runs API 目前回傳空集合，沒有 CI run 可作額外驗證。

## 本輪完成的工作

新增 tests/math_test.c 的 silk_test_camera_input_trajectory，將原本分開驗證的 camera operation 串成固定序列：

1. unrestricted quaternion yaw／pitch rotation，檢查 quaternion normalization、right/up/forward 單位長度、正交性與 handedness。
2. 多個 viewport 尺寸下的 exponential wheel zoom，逐步檢查 view-plane anchor 不漂移、倍率符合 clamp [1,8]，且 camera radius／orientation 不變。
3. zoom 後以 RMB pan 的 pixel delta 和當前 camera right/up basis 獨立計算預期 focus，核對 pan 後 orientation／zoom／distance invariants。
4. 在多段 rotation／zoom／pan 後建立 orthographic MVP，確認 world-space focus 投影到 NDC 中心且 depth 位於 [0,1]。

此 fixture 是 camera API／數學層 deterministic trajectory；它沒有模擬 WndProc、WM_SIZE、pointer capture、gesture ownership、hit classification 或 focus/capture loss。HTML 的 scene-hit-first zoom anchor、pitch clamp、right orbit 也不是 Native 的規格：本專案明確採 view-plane anchor、unrestricted pitch 與 right-button pan。

同步更新：
- docs/IMPLEMENT_DETAIL.md §6.5：新 camera trajectory fixture 的契約與限制。
- docs/IMPLEMENT_PLAN.md：刷新 Stage 2／3A／3B／4／5 evidence、camera acceptance matrix 與最新 log correction。
- docs/WORK_STATUS.md：修正過時的 logs 摘要，新增本輪 source／test／驗收紀錄。
- 本文件完整覆寫為本輪報告。

## 影響檢查

只修改 math regression source 與文件。沒有修改 production camera API／quaternion 實作、Win32 message handling／pointer ownership、picker、body pose、stocking／skirt solver、renderer、HLSL／CSO、Makefile、COM／D3D resource owners、manual logs 或 white diagnostic clear。沒有從 native-d3d11-foundation 複製程式碼；此測試直接檢查 dev branch 現有 camera API 與 Plan／Detail 規格。

測試設計核對：
- Zoom anchor 使用既有 native view-plane 定義，不將 HTML scene-raycast anchor 混入。
- Pan expected focus 使用操作前 basis 與 overview_height / zoom_factor / viewport_height，不能從被測函式回讀結果。
- 每次 rotation 後檢查 quaternion／basis invariants；每次 zoom／pan 後檢查狀態所有權不變。
- 最後使用 row-vector MVP indexing 驗證 focus 的 clip-space result。
- Camera viewport size 改變只在 API 測試輸入中模擬 client-size change；不宣稱測試了實際 WM_SIZE 或 Win32 coordinate conversion。

## 尚未執行與剩餘工作

本環境可透過 GitHub connector 更新 repository，但沒有 MSYS2 UCRT64／MinGW-w64、Windows SDK、D3D11 runtime 或 D3DCompile。故本輪未執行新增 camera test 的 Debug build／regression，也未執行 Windows runtime。現存 compile log 不含本輪新 camera fixture；本輪不宣稱它已 PASS。

下一個必要驗收是在目標環境執行 scripts/build.sh debug（自動完整 regression），再執行 scripts/build.sh release（19 個 CSO、package／PE audit）。確認新 camera trajectory fixture 後，繼續 Stage 5：HTML golden numerical reference、完整 Win32 input/capture owner replay、stocking／contact／skirt／pose／strain／normal per-step comparison、必要的 D3D11 debug-layer／pixel evidence與 hardware／driver／scene metadata。

在取得 Release runtime timing、同一操作軌跡 before／after A/B、per-material GPU breakdown 前，不採納新的 aggressive solver／shader optimization，也不宣稱已量得效能改善。Stage 3A／3B／4／5／6／7／8／9 不因本輪 test source 或既有 smoke logs 而整體標為 complete。
