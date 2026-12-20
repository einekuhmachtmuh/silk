# Silk Native D3D11 — 最新工作報告（2026-12-20）

## 1. 本輪摘要

- Repository／branch：`einekuhmachtmuh/silk`／`native-d3d11-dev`。
- 本輪起始 source HEAD：`585e5a2c22442108e96ad1c873659382199862d6`。本次新增 GPU profiler source commit：`0242306b4cfd9dc3e2c7c12c31c564de4e9ebf02`；recursive source review 後修正控制流程的 commit：`54127ea6f2181c1796a18c5c07216fc60207d327`。
- 依 `WORK_PROMPT.txt`、`IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`、`SILK_REF.md`、命名／Markdown 規範及 `D3D_11_1_OPT_GUIDE` 工作；未修改 HLSL，也沒有大段移植 `native-d3d11-foundation` 程式碼。
- 新增 Debug-only D3D11 timestamp/disjoint profiler source；完成控制流程修正及文件同步。目標 Windows/UCRT64 compiler、D3D11 runtime 和實機 query readback 尚未驗證。
## 2. 最新人工 log 與實機驗收狀態

最新人工測試 commit 為 `585e5a2c22442108e96ad1c873659382199862d6`（`test log`）。它位於 body-group transform、Solid／Skin constant-buffer ABI 與 renderer math-header fix 之後，故可涵蓋這些 source；這修正了舊報告將 log snapshot 誤判為早於 body transform 的時間關係。

- `tests/compile.log`：Debug／Release `scripts/build.sh` 均成功；兩種模式的 math/profile/geometry/skirt tests 各通過 `3,258,546 assertions`；jobs test pass；Solid／Hosiery／Hosiery-shadow／Skin SM5.0 VS／PS entrypoints compile；package／PE import audit pass。正式 app 無 D3DCompiler runtime dependency、無 MSYS2／MinGW runtime DLL import，shader checker 未打包。
- `tests/debug.log`：1,541 frames、3 background workers plus caller、D3D Feature Level 11_1，正常 shutdown。CPU QPC averages：`simulation.fixed_step_batch` 35.8812 ms、`skirt.render_flush` 21.5536 ms、`skirt.fixed_step` 6.7626 ms、`stocking.fixed_step` 3.9425 ms、`stocking.derived_data` 9.7462 ms、`skirt.fixed.collision_projection` 0.4364 ms、`renderer.yarn_shadow_update` 0.0483 ms、`renderer.diagnostic_pass` 0.8216 ms。
- CPU scopes 有巢狀關係，不能相加；均不是 GPU time、完整 frame time 或 dropped-frame counter。
- 使用者本輪口述 Debug／Release 實機：光照、絲襪拖曳、姿勢改變及相機旋轉均正常。此為使用者提供的 runtime 驗收結果；本輪沒有新圖片。掉幀依使用者要求暫不處理。
## 3. GPU timestamp profiler source integration

### 設計與輸出

- `src/renderer.h`／`src/renderer.c` 在 `SILK_DEBUG` 下持有 8-slot query ring；每 slot 有 1 個 `D3D11_QUERY_TIMESTAMP_DISJOINT` 及 scene／yarn-shadow timestamp pairs（8 × 5 query objects）。每個有效 render frame 最多一個 disjoint query。
- 至少延後 3 frames 才開始 poll oldest slot；每次 frame 最多 poll 一次。`GetData` 使用 `D3D11_ASYNC_GETDATA_DONOTFLUSH`，`S_FALSE` 保留 slot；不 busy-loop、不呼叫 Flush、不同步等待。Disjoint／Frequency=0、ring full、失敗 frame 與 shutdown 未完成 slot 計入 dropped。
- `renderer.scene_draw_gpu`：量測 back-buffer clear、opaque／skin／hosiery draws；排除 yarn-shadow caster 與 `Present`。`renderer.yarn_shadow_gpu`：只有 dirty yarn-shadow caster 實際重繪才產生樣本；cache hit 不記錄為零毫秒。
- `src/debug.c` 將 GPU timing 聚合為 count／average／min／max／total，並輸出 `gpu_dropped`／`gpu_query_errors`。這兩個 GPU scopes 不是完整 frame time 或 FPS，不能直接與 CPU QPC scopes 相加。
- Query COM owners 只由 renderer-owning immediate-context thread 操作；renderer shutdown 在 `ClearState` 後釋放 query objects。Query creation 不支援時停用 profiler、不阻止 renderer 啟動；GetData error 停用後續 profiler poll。Release 不建立 query objects。
## 4. Recursive source review 修正

第一版 profiler hook 自動插入到 renderer draw failure paths 時，5 個原本沒有 braces 的單行 `if` 會把後續 `return 0` 變成 unconditional，可能改變原 renderer control flow。此問題由 source review 發現，已在 `54127ea6f2181c1796a18c5c07216fc60207d327` 將 abort hook 與 return 放回各自條件 block：yarn-shadow update、三個 view/light vector transforms、skin draw。

修正只恢復原有 if 條件範圍，並未更改 shader／draw order／visual math；但仍必須由目標 C compiler 驗證。除上述 5 個分支外，其他既有 braced failure paths 保留原狀。
## 5. 影響範圍

- 沒有修改 HLSL、CSO、shader compiler flags、material constant buffers、shader resource slots、alpha blend／depth state、white diagnostic clear、camera／input、body transform、CPU solver／fixed-step／CPU jobs scheduling、dynamic VB update 或 render ordering。
- 新增的是 Debug-only query COM resources 與 GPU metric aggregation；不將 immediate context 交給 workers，不做 per-particle readback，不呼叫 Flush。
- `native-d3d11-foundation` 僅作概念參考；本次無 renderer/shader 大段複製。
## 6. 尚未完成的驗證

本執行環境沒有 MSYS2 UCRT64／MinGW-w64 Windows toolchain、Windows SDK／D3D11 headers/runtime 或目標 GPU；本輪沒有執行 `scripts/build.sh debug`、`scripts/build.sh release`、`make test`、SM5.0 shader checker、package／PE audit 或 Windows D3D11.1 runtime。因此：

- 最新人工 log 的 PASS 只適用於 `585e5a2` source snapshot；不涵蓋 `0242306`／`54127` profiler source。
- 新 query ring 僅 source-integrated，尚未證明 Windows target compile、D3D11 query creation、GetData readiness／disjoint frequency、GPU metric summary 或 shutdown 清理。
- 沒有本輪 GPU timing 數值，不能推斷現有 shader 哪個 pass 是 bottleneck，也不能宣稱任何 GPU 效能改善。
- Stage 3A／3B／4 尚未整體完成；skirt wool／pile material、完整 renderer visual acceptance 與材料校準仍未完成。
## 7. 下一步

在目標 Windows UCRT64 機執行 `scripts/build.sh debug`、`scripts/build.sh release`、`make test`，再確認 shader checker、package／PE audit。接著以 Debug 啟動，檢查 profiler initialization、`renderer.scene_draw_gpu`、dirty `renderer.yarn_shadow_gpu`、drop/error counters 與正常 shutdown；更新人工 `tests/compile.log`／`tests/debug.log` 後才分析 GPU pass cost。此階段不需要截圖；在取得穩定 GPU baseline 前不改寫 HLSL。

## 8. Microsoft API references

以下 Microsoft Learn 頁面均已按頁面標題核對；頁面未顯示個別作者，發布者為 Microsoft Learn。

- “D3D11_QUERY enumeration (d3d11.h)”：https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ne-d3d11-d3d11_query
- “D3D11_QUERY_DATA_TIMESTAMP_DISJOINT structure (d3d11.h)”：https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ns-d3d11-d3d11_query_data_timestamp_disjoint
- “ID3D11DeviceContext::GetData method (d3d11.h)”：https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-getdata
- “D3D11_ASYNC_GETDATA_FLAG enumeration (d3d11.h)”：https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ne-d3d11-d3d11_async_getdata_flag
