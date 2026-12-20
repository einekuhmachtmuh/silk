# Last Work Report

日期：2026-12-20  
分支：`native-d3d11-dev`  
本次依據的原始分支 HEAD：`4db86e474263f5e25485b8540e4d0bd061434ba3`（`test log`；本次文件更新後 HEAD 另見 GitHub branch）

## 1. 工作基線

已先閱讀 `docs/WORK_PROMPT.txt`、`docs/LAST_WORK_REPORT.md`、`docs/WORK_STATUS.md`、`tests/compile.log`、`tests/debug.log`，再依序核對 `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md` 與 `docs/SILK_REF.md`。以本 branch 的 `silk.html` 作為行為來源；沒有把 `native-d3d11-foundation` 的原生實作直接移植到 dev branch。

使用者明確回報：最新 Debug／Release 的所有畫面功能均正常。此回報已作為目前 visual smoke-test baseline 記錄；未收到新的原始 PNG，因此不宣稱已完成 pixel diff 或逐材質 reference comparison。

## 2. 目前可確認的測試狀態

### Build／regression／shader／package

目前 repository 的 `tests/compile.log` 記錄：

- `scripts/build.sh debug` 與 `scripts/build.sh release` 均有建置紀錄。
- Debug／Release 的 math/profile/geometry/skirt tests 各通過 3,258,546 assertions。
- Jobs regression 記錄 parallel ranges、serial fallback、failure barrier 均通過。
- `wool_test` 執行 deterministic 512×512 RGBA8 tile，記錄 26,165 raised-fibre pixels，green-channel range [72,229]。
- 完整 19 個 SM5.0 shader entrypoints 在 Debug／Release 各編譯一次，共 38 筆結果；包含 torso、briefs、skirt wool／pile、skin、hosiery 與 yarn-shadow shaders。
- Debug／Release package／PE audit 均記錄 app 沒有 MSYS2／MinGW runtime DLL imports、沒有 D3DCompiler runtime dependency，build-time shader_checker 未被打包。

Log 顯示 regression targets 由 build scripts 執行；未看到獨立的 `make test` 命令，故不將它寫成單獨執行過的命令。

### D3D11.1 runtime

目前 `tests/debug.log` 記錄 Feature Level 11_1、三個 background workers plus caller、8-slot GPU timestamp profiler 初始化；skin maps、torso yoke／saddle／abdomen、briefs knit、skirt wool／pile、hosiery transparent pipelines 與兩腿 1024×1024 yarn-shadow targets 建立；11 個 CPU meshes 上傳。Log 亦包含 ordinary／rise stocking patches、release settling／captured-hit re-grab、background orbit 等互動事件，並記錄 renderer 與 CPU scene 正常清理。

Shutdown summary：957 frames、13 CPU metrics、2 GPU metrics、4 dropped、0 query errors。

## 3. Profiling 數據與限制

Debug CPU QPC averages：

- `simulation.fixed_step_batch`: 40.5640 ms
- `skirt.render_flush`: 20.0490 ms
- `skirt.fixed_step`: 6.5411 ms
- `skirt.fixed.collision_projection`: 0.4139 ms
- `stocking.fixed_step`: 3.9243 ms
- `stocking.derived_data`: 9.8353 ms
- `skirt.render_upload`: 1.3988 ms
- `stocking.render_upload`: 2.4008 ms

GPU timestamp averages：

- `renderer.scene_draw_gpu`: n=953，26.2997 ms
- `renderer.yarn_shadow_gpu`: n=469，0.7791 ms

CPU scopes 有巢狀關係，不可相加。GPU scene scope 包含 back-buffer clear 與 scene material draws，但排除 yarn-shadow caster／Present；yarn-shadow 只統計 dirty caster redraw。兩者均不是完整 frame time／FPS。這裡只有單次 Debug trace，沒有 Release runtime timings、同一操作軌跡的 pre/post A/B 或 per-material GPU breakdown；故不能據此確定端到端瓶頸，也不採納新的侵略性優化。

## 4. 階段判定

- Stage 3A：目前整合 renderer 已通過 logs 所示 Debug／Release build、19 個 shader compilation、package／PE audit 與 FL 11_1 runtime smoke；使用者確認 Debug／Release 畫面功能正常。仍缺 D3D11 debug-layer resource-hazard 結果、逐材質 pixel/reference acceptance 與 120D 實物校準，不標 complete。
- Stage 3B：math／jobs regression 與 Debug interaction smoke 已有紀錄；仍須固定 camera／drag／release／re-grab trajectory，逐步比較 CPU state、contact、strain、normals 與 bounds。
- Stage 4：fixed-step／skirt／stocking 路徑已有 build/test/runtime smoke；尚未凍結完整 trajectory 的 state equivalence 與 HTML reference comparison。
- Stage 5：correctness baseline freeze 尚未完成，為下一個必要 gate。依 `IMPLEMENT_DETAIL.md` §10.1，只有需要回答具體視覺驗收問題時才索取原始 PNG。
- Stage 6 以後：GPU／CPU timings 已開始提供瓶頸線索，但仍需 hardware／driver／scene metadata、Release pacing、A/B 與更細的 pass attribution；不得僅憑 FPS 或單一 scope 作優化採納。

## 5. 本次文件修改與影響

已更新：

- `docs/IMPLEMENT_PLAN.md`：同步 Stage 2／3A／3B／4 的最新 build、shader、package 與 runtime evidence；更新 GPU timings；新增 §35。
- `docs/IMPLEMENT_DETAIL.md`：更正 torso 與 profiler 的過時驗證敘述；保留 §14.35 作歷史 snapshot；新增 §14.36。
- `docs/SILK_REF.md`：更新 briefs／torso／hosiery／skirt／main／renderer 的 quick-index 驗證狀態；新增 §14.33。
- `docs/WORK_STATUS.md`：保留 §35 作 source-only 當時紀錄；更新頂端狀態；新增 §36。
- `docs/LAST_WORK_REPORT.md`：本檔完整替換為本輪報告。

沒有修改 C／HLSL／HTML source、Makefile、測試程式或人工維護的 `tests/compile.log`／`tests/debug.log`。本回合未在此執行環境重新啟動 Windows／MSYS2 UCRT64／D3D11.1 build 或 runtime；測試結論依 repository 現有 logs 與使用者明確回報，不將文件更新冒充成重新實機測試。

## 6. 下一步

依 Plan Stage 5，先固定一組可重複的操作軌跡與 CPU state fixtures，記錄 build／hardware／driver／scene metadata；再決定哪些視覺項目真的需要原始 PNG。完成 correctness baseline 前，不改變 serial in-place PBD、shared-vertex reductions、D3D11 immediate-context ownership，也不先做 HLSL 改寫。
