# Last Work Report

日期：2026-12-20
分支：`native-d3d11-dev`

## 1. 基線與使用者回報

已依工作提示要求閱讀 `WORK_PROMPT.txt`、上一份 `LAST_WORK_REPORT.md`、`WORK_STATUS.md`、`tests/debug.log`、`tests/compile.log`，再核對 `IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`、`SILK_REF.md`、Makefile 與相關 C source。沒有從 `native-d3d11-foundation` 大段複製程式碼；本輪以 dev branch 的既有 API、`silk.html` 契約和文件為準。

使用者表示修改前最新 Debug／Release 的畫面功能均正常。這仍是本輪修改前的 visual smoke baseline；新 script／test 尚未在目標機重新 build/run，因此不把該回報延伸成修改後的驗收結果。

## 2. 建置設定變更

`scripts/build.sh` 已修改（commit `6a7fbc8cdaf866331691e79b6bd21ce08c8fb800`）：

- Debug：`DEBUG=1 OPT_LEVEL=-O3 TEST_OPT_LEVEL=-O2 test package verify`。Application 改用 GCC `-O3`，保留 `-g3` 與 `SILK_DEBUG`；math/jobs/wool regression executables 維持 `-O2`，由 Debug build script 自動執行 `make test` target。
- Release：`OPT_LEVEL=-O3 TEST_OPT_LEVEL=-O3 package verify`。Application 維持 `-O3`，不建置或執行 math/jobs/wool regression executables；仍保留必要 build-time shader checker、所有 runtime CSO precompile、package 與 PE import audit。
- `TEST_OPT_LEVEL=-O3` 在 Release 僅供 shader checker helper 的 C compilation；HLSL 仍由 D3DCompile 使用原本 strictness + `D3DCOMPILE_OPTIMIZATION_LEVEL3`，不因 GCC C optimization profile 改變。
- Makefile、HLSL、runtime linkage、`clean` 行為與人工維護的 test logs 未修改。Release 的 PE import audit 是 package／runtime dependency audit，不是 math/jobs/wool regression suite。

## 3. Correctness baseline 的第一個 trajectory fixture

`tests/math_test.c` 已新增 `silk_test_serial_parallel_pull_trajectory`（最新 fixture commit `2c9c87249e96d1c63827017b5ebd90a6b16e1a6b`）。該 digest 同時涵蓋 stocking bounds、patch anchor 與 patch topology arrays，固定 wind/body-swing clock 使用 double 1/90 s；stocking solver API 則接收其既定 float dt。它以固定 ordinary-stocking target ramp、release settling 和 skirt recovery 建立 1/90 s fixed-step trajectory；先關閉 worker pool 跑 caller-thread serial fallback，再建立兩個 background workers 重播。每步比較六類 state digests：stocking mesh、patch／drag、body swing、contact field、skirt solver、skirt render-derived data。

Fixture 的呼叫順序對照 `src/main.c`：contact clear → body swing → stocking solver／contact deposit → skirt solver；每個單步 frame 後依序 dirty skirt flush → active stocking derived-data。此測試是 serial／parallel repeatability fixture，不是 HTML golden-state comparison、完整滑鼠／相機輸入重播或 pixel-equivalence 證明；目前只提交 source，尚未執行。

## 4. 文件與影響檢查

已更新：

- `docs/WORK_PROMPT.txt`：加入 Debug 自動 regression、Release test policy 與 application `-O3` 規則。
- `docs/IMPLEMENT_PLAN.md`：更新 GCC optimization/test profile、Stage 2–5 evidence boundary；Stage 5 標示進行中。
- `docs/IMPLEMENT_DETAIL.md`：更新 Build／test／debug 交付條件與既有 logs 的驗證邊界。
- `docs/SILK_REF.md`：更新 quick index 與最新 runtime metrics，新增 trajectory fixture 索引。
- `docs/WORK_STATUS.md`：修正 957-frame 舊摘要，補入 1,158-frame log snapshot、§37 變更與待驗證項目。
- `docs/LAST_WORK_REPORT.md`：本文件完整取代前一份工作報告。

遞迴檢查涵蓋 Makefile 的 `package → all → SHADER_OUTPUTS → SHADER_CHECKER` 依賴、全部 runtime CSO、PE audit、Debug instrumentation、Release profiler/query exclusion、jobs pool shutdown/re-init、scene owner cleanup，以及 main fixed-step／post-step 更新順序。未修改 production solver、renderer、HLSL、HTML 或 Makefile；新增 trajectory logic 僅位於 regression test executable。

## 5. 現有 log 與本輪驗證狀態

現存 `tests/compile.log` 是 build policy 修改前的人工記錄：當時 Debug／Release 都跑 regression，兩組態 math tests 各 3,258,546 assertions，jobs／wool regression、19 個 SM5.0 entrypoints 與 package／PE audit 均有紀錄。該 Release regression 結果是舊設定的歷史記錄，不代表更新後 Release 仍執行 regression。

現存 `tests/debug.log` 的最新 summary 為 1,158 frames、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors。CPU scope 平均包含 `simulation.fixed_step_batch` 46.9251 ms、`skirt.render_flush` 19.5520 ms、`skirt.fixed_step` 6.5381 ms、`stocking.fixed_step` 3.7977 ms、`stocking.derived_data` 9.5576 ms；GPU `renderer.scene_draw_gpu` n=1,154／23.6430 ms、`renderer.yarn_shadow_gpu` n=938／0.7774 ms。這些是巢狀／部分 scope，不是 full-frame time 或 FPS。

本環境沒有 MSYS2 UCRT64／MinGW-w64、Windows SDK／D3D11 runtime 或 D3DCompile 可執行環境，因此本輪未執行 `scripts/build.sh debug`、`scripts/build.sh release`、trajectory regression、19 個 shader compile、package／PE audit 或實機 runtime。兩份人工 logs 保持原樣；沒有把舊 log 宣稱為本輪新 source／script 的 PASS。

## 6. 下一個驗收步驟

在目標 UCRT64 執行 `scripts/build.sh debug`（會自動執行完整 `make test`），確認新 serial／parallel trajectory 每一步一致；再執行 `scripts/build.sh release`，確認沒有 regression executables 被建置／執行，但所有 runtime CSO、package 與 PE audit 仍成功。通過後繼續 Stage 5，補上 HTML reference 數值容差、完整 input trajectory 與 hardware／driver／scene metadata；只有在 source／數值資料不足以回答特定視覺驗收問題時，才依 Detail §10.1 索取原始 screenshots。