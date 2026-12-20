# Last Work Report

日期：2026-12-20
分支：`native-d3d11-dev`

## 1. 工作基線與最近提交

已重新閱讀 `docs/WORK_PROMPT.txt`、`docs/LAST_WORK_REPORT.md`、`docs/WORK_STATUS.md`、`tests/debug.log`、`tests/compile.log`，再核對 `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、Makefile、`scripts/build.sh`、`src/main.c`、`src/skirt.c`、`src/renderer.c`、`tests/math_test.c` 與相關 headers。`silk.html` 的 animate／drape／hem edge dataflow 依 `SILK_REF.md` 指定索引查核；沒有從 `native-d3d11-foundation` 大段複製 source。

最近相關提交已逐一確認：

- `6a7fbc8cdaf866331691e79b6bd21ce08c8fb800`：更新 Debug／Release build target policy。
- `2c9c87249e96d1c63827017b5ebd90a6b16e1a6b`：完善 serial／parallel fixed-step stocking-to-skirt trajectory state digest。
- `8e52c5e2819f90e8015875180c958db8ba1078aa`：renderer 改為直接上傳 simulation-owned skirt hem edge profile，刪除重複的 renderer binning。
- `0b81fc580443bde81ac7cf597a2ffee6cebb9047`：新增 clean skirt flush 時 edge profile bytes 不變的 regression assertion。
- 文件同步提交包括 `f5e2f6e9d39b379c4e630a89d3c4cea2a4a5938e`、`990175f463058ed3ec30eea9d15c83e4b6c82d7e`、`9cf44fef9d3355452ce8a3bf2aaf43b2b049d334`、`761f6c263af083f650487064b403caca4a0782a5`；後續又修正 `IMPLEMENT_PLAN.md` 重複 bullet 及人工 log 適用界線。

使用者回報修改前最新 Debug／Release 的畫面功能均正常。此回報是本輪 source/script 變更前的視覺 smoke baseline，不代表新版本已重新 build 或完成 runtime acceptance。

## 2. Debug／Release build policy

`scripts/build.sh` 現在採用：

- Debug：`DEBUG=1 OPT_LEVEL=-O3 TEST_OPT_LEVEL=-O2 test package verify`。Application 使用 GCC `-O3`，保留 `SILK_DEBUG`／`-g3`；math／jobs／wool regression executables 使用 `-O2`，並由 `scripts/build.sh debug` 自動執行完整 `make test` target。後續測試不需再另外要求或手動補跑 `make test`。
- Release：`OPT_LEVEL=-O3 TEST_OPT_LEVEL=-O3 package verify`。Application 使用 GCC `-O3`，不建置／執行 math、jobs、wool regression executables；`package` 仍依賴 `all` 與完整 `SHADER_OUTPUTS`，所以必要的 build-time `shader_checker` 仍會被建立並以 D3DCompile 編譯所有 runtime CSO，最後仍執行 package 與 PE import audit。
- Release 的 `TEST_OPT_LEVEL=-O3` 只用於必要的 shader checker C helper，不代表執行 regression suite。HLSL compiler flags、`D3DCOMPILE_OPTIMIZATION_LEVEL3`、正式 app 的 D3DCompiler／MSYS2 import exclusion、runtime shader staging 及 `clean` 行為均未改。

## 3. Stage 5：固定輸入 trajectory regression source

`tests/math_test.c` 新增 `silk_test_serial_parallel_pull_trajectory`。它以固定 ordinary-stocking target ramp、release settling、skirt recovery 建立 1/90 s fixed-step trajectory，先關閉 jobs pool 執行 caller-thread serial fallback，再建立兩個 background workers 重播。每步比較六類 digest：兩側 stocking mesh（含 bounds）、patch／drag 與 topology、body swing、contact field、skirt solver、skirt render-derived state（含完整 edge profile bytes）。

呼叫順序對照 `src/main.c`：contact clear → body swing → stocking solver／contact deposit → skirt solver；每一步的 post-step 工作是 dirty skirt flush → active stocking derived-data。這是 serial／parallel repeatability regression source，不是 HTML golden-state data、完整 pointer／camera event replay 或 pixel-equivalence proof；尚未在目標環境執行。

## 4. Skirt hem edge profile single-owner upload

Source 修改：

- `src/skirt.c` 原本已由 `SilkSkirtSimulation.edge_shadow_rgba` 擁有 192×1 RGBA edge profile。初始化建立 initial profile；dirty `silk_skirt_flush_render_mesh` 在 outer positions／normals／hem-facing 更新後，以 double-precision `silk_skirt_update_edge_shadow` 重建 bytes。
- 舊 `src/renderer.c` 另有 `silk_renderer_build_edge_shadow_pixels`，在 renderer 初始化及每次 skirt dirty upload 時，再由相同 576-segment hem boundary 以 float 計算 192 bins。這是重複 CPU work，而且有兩套 precision path。
- 現在 renderer 的 `silk_renderer_create_edge_shadow_resources` 與 `silk_renderer_update_edge_shadow` 接收 `const uint8_t *pixels`；初始化直接以 `scene->skirt_simulation.edge_shadow_rgba` 填入 `initial_data.pSysMem`，dirty skirt update 則以同一 buffer 呼叫 `UpdateSubresource`。renderer-side `atan2f`／binning／`hypotf` 重複迴圈已移除。
- `tests/math_test.c` 新增 clean-flush assertion：在 `dirty==0` 時再次呼叫 `silk_skirt_flush_render_mesh`，要求完整 edge profile bytes 逐 byte 不變；trajectory digest 也包含 profile bytes。

Dataflow 與影響檢查：

- `silk_skirt_initialize` 與 `silk_skirt_flush_render_mesh` 是 edge profile 唯一 CPU producer；renderer 是 GPU texture consumer。Main 仍在所有 fixed substeps 完成後 flush dirty skirt，再更新 outer／hem dynamic VBs 與 edge texture。
- 保留 192×1 `R8G8B8A8_UNORM` texture、U wrap、linear min/mag sampling、SRV／COM ownership／destroy path、consumer shader bindings、hem-light equations、draw order 與 dirty gating。
- 此 profile 是 hosiery／skin hem-light 的 skirt-edge attenuation 資料，不是每腿 1024×1024 intact-yarn depth／coverage shadow。後者完全未更動。
- 未修改 `src/skirt.c` 的原有 double-precision profile producer、solver／flush order、HLSL／CSO、HTML、Makefile、D3D11 immediate-context thread ownership 或物理 state owner。

## 5. 文件同步與遞迴檢查

已更新 `docs/WORK_PROMPT.txt`、`docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、`docs/WORK_STATUS.md` 與本報告。`IMPLEMENT_PLAN.md` §8.2 已記錄單一 edge profile owner 與尚待 target acceptance 的狀態；CPU collision／PBD candidate 的適用範圍與 renderer edge-profile 切片分開，重複的 profiler bullet 已清除，並完成段落間距整理。`SILK_REF.md` §14.35 與 `WORK_STATUS.md` §38 記錄 HTML／native contract、變更及測試限制。

遞迴檢查範圍包括：Makefile 的 `package → all → SHADER_OUTPUTS → SHADER_CHECKER` target chain；Debug／Release `scripts/build.sh` target list；Debug-only instrumentation 與 Release query exclusion；renderer texture initialization／partial failure／destroy；`initial_data.pSysMem` 使用的 scene-owned buffer lifetime；`UpdateSubresource` 的 192×4 row pitch；scene validity gate；main fixed-step／post-substep flush 與 dynamic uploads；skin／briefs／hosiery hem-light consumers；SRV／sampler bindings。檢查結果未發現需要改動其他 production owner 或 texture format 的依賴。

## 6. Log 與測試驗證界線

目前人工 `tests/compile.log` 記錄的是 build policy 與新 source 變更前的版本：舊 Debug／Release 都執行 regression，math tests 各 3,258,546 assertions，jobs／wool tests、19 個 SM5.0 entrypoints、package／PE audit 均有紀錄。舊 Release regression 結果不代表新 Release 還會執行 regression。

目前人工 `tests/debug.log` 最新 shutdown summary 為 1,158 frames、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors。Debug CPU／GPU scope 是部分或巢狀量測，不是完整 frame time／FPS；該 log 不含本輪 source 變更。

本環境沒有 MSYS2 UCRT64／MinGW-w64、Windows SDK／D3D11 runtime 或 D3DCompile，因此本輪未執行 `scripts/build.sh debug`、`scripts/build.sh release`、`make test`、trajectory／clean-flush regressions、19 個 shader compile、package／PE audit、D3D11 debug-layer 或 runtime pixel comparison。人工 `tests/compile.log`／`tests/debug.log` 保持原樣；沒有將舊 logs 或使用者修改前的畫面回報宣稱為本輪新 source 的 PASS。

## 7. 下一步

在目標 MSYS2 UCRT64 執行 `scripts/build.sh debug`；此命令會自動跑完整 `make test`，需確認既有 regression、serial／parallel trajectory 與 clean-flush edge profile stability 均通過。再執行 `scripts/build.sh release`，確認不建置／執行獨立 math／jobs／wool tests，但所有 runtime CSO、package 與 PE audit 仍成功。隨後在 D3D11.1 runtime 核對 skirt hem attenuation 及 hosiery／skin hem-light 無畫面回歸；再繼續 Stage 5，建立 HTML-reference 數值容差、完整 input trajectory 與 hardware／driver／scene metadata。只有數值／source evidence 不足以回答特定視覺問題時，才依 `IMPLEMENT_DETAIL.md` §10.1 索取原始 screenshots。