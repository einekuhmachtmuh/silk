# LAST WORK REPORT

Date: 2026-12-15
Branch: native-d3d11-foundation

## 1. 任務與基準

依 `docs/IMPLEMENT_DETAIL.md` 第十二章選定一項缺口，核對 `silk.html` 與 `SILK_REF.md` 後實際修改 native source、測試與相關文件。

- 開始時 branch HEAD：`447b66f7c8796b79a578d359a39a8b819e2d8f46`。
- 實作 commit：`d30d68e98426b8c2029e51dbb468939ff499f8c0`。
- 移除 obsolete renderer state：`cc10d404ca18b3372128679c8259de6338a6ae68`。
- CI Allman formatting commit：`81345d76b9c4205490e7dfd4943cbbed8325ceda`。
- 前次文件與報告 commit：`505845fc0300279368707f86b781346e90d1b18a`。
- 本次報告寫入前的 branch HEAD：`505845fc0300279368707f86b781346e90d1b18a`。

## 2. 閱讀與比對

- 完整讀取 `silk.html`（43,937 lines；blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`），核對 `createLeg(-1)`、`createLeg(1)` 與 `positionCamera()`。
- 工作開始前及覆寫本報告前，均重新讀取舊版 `docs/LAST_WORK_REPORT.md`。
- 詳讀 `docs/IMPLEMENT_DETAIL.md` 第十二章、geometry、scene completeness、renderer draw 與 transparency 相關段落。
- 詳讀 `docs/SILK_REF.md` §4.4、§7、§9.6、§14.1、§14.9、§14.13，以及 `docs/SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md` 的 camera／render-order 分析。
- 重核 `docs/NAMING_CONVENTIONS.md`、`docs/GITHUB_MARKDOWN_LATEX_RULES.txt`、Makefile、`scripts/build.sh` 和 Windows UCRT workflow。
- 遞迴檢查 `stock_indices`、`stock_index_count`、`stock_vertex_count` 的所有相關用法，包括 GPU buffer creation、CPU picking、stitch topology 及 tests。

原始 HTML 的 `positionCamera()` 使用 `0.78 * sin(yaw) + 0.10 * cos(yaw) > 0`。條件成立時 side=-1／`legs[0]` 的 renderOrder 為 1，side=+1／`legs[1]` 為 2；否則交換。Three.js transparent list 按 renderOrder 升序提交，所以遠側先、近側後。這是 per-leg object ordering，不是 per-triangle sorting 或 OIT。

## 3. 選定項目

第十二章 `14.9 transparent leg render-order by yaw` 原先標為未實作。Native 原先將兩腿 indices 合併為一次固定順序的 `DrawIndexed`，無法隨 yaw 改變近遠腿排序。此差異直接影響自由旋轉時的透明疊合；既有 index buffer 可按建構時的連續區段拆繪，不必重建幾何或更動 shader ABI。

## 4. 實作內容

1. `src/silk_types.h`：在 `SilkSceneData` 新增 CPU-only `stock_leg_index_offset[2]`、`stock_leg_index_count[2]`；未更動 `SilkParticle`、structured-buffer stride 或 HLSL layout。
2. `src/geometry.c`：`silk_geometry_build_stockings()` 依 side=-1、side=+1 的建構順序，於每腿 mesh 與 rise bridge 完成後記錄共用 index buffer 中的 offset/count。
3. `src/scene.c`：`silk_scene_is_complete()` 檢查兩段 ranges 非空、三角形對齊、連續且完整覆蓋 `stock_index_count`，失敗時輸出錯誤。
4. `src/renderer_draw.c`：複製 HTML yaw 判斷式，遠側先、近側後分兩次 `DrawIndexed`。不重排／上傳 index buffer、不做 GPU readback；每 frame 增加一次 draw call 與一組 sin/cos 計算。
5. `tests/geometry_test.c`：驗證 ranges 連續、完整、count 為 3 的倍數，並逐 index 確認其只引用該腿的 vertex block。
6. `src/renderer.h`、`src/renderer.c`：移除轉成 per-leg draw 後不再使用的 `SilkRenderer.stock_index_count` 欄位與賦值；保留 `scene->stock_index_count`，因為 GPU buffer 建立、CPU picking、stitch topology 仍需要完整 indices。

未改動 shader、blend/depth state、絲襪物理、camera controls、短裙、材質或 UI。HTML `DoubleSide`／`forceSinglePass=false` 的 back/front 雙 pass 沒有在本次移植；這次只補齊 per-leg sorting。

## 5. 遞迴影響

- `renderer.c` 仍用完整 `scene->stock_index_count` 建立 immutable index buffer。
- `renderer_pick.c` 仍掃描完整 `scene->stock_indices`，兩腿 picking 都保留。
- `stitch.c` 仍使用全體 indices 建 faces、shared representatives 與 adjacency；跨腿 rise seam 沒有被拆開。
- `SilkRenderer.stock_index_count` 原先只有宣告與初始化賦值，沒有讀取；移除不影響資源配置。`SilkSceneData.stock_index_count` 仍被必要路徑使用，故保留。
- Range metadata 不進 GPU structured buffers，不改變 C/HLSL ABI；rise helper 產生的 indices 均落在傳入 leg base 的 vertex block，另由新增 test 逐索引驗證。

## 6. 驗證結果與限制

- GitHub Actions Windows UCRT64 run `49552154581`，以 **success** 完成，checked-out commit 為 `505845fc0300279368707f86b781346e90d1b18a`。所有 steps 均成功，包括 UCRT64 setup、pinned formatters、Allman／style verification、release build、package 與 artifact upload。
- `bash scripts/build.sh release` 執行 `make clean all package`。`all` 包含 shader、stitch、wool、resource、geometry checks，因此這些自動化 checks、UCRT64 release build 與 portable package 均通過。
- CI formatter 產生 `81345d76b9c4205490e7dfd4943cbbed8325ceda`；後續 cleanup `cc10...` 及 run `49552154581` 已涵蓋移除 obsolete renderer state 的最終 source。
- **未執行 `make verify`**：此為獨立 Make target，不在 `scripts/build.sh release` 中；因此沒有 DLL import scan 證據，不能宣稱已證明 exe 完全不依賴 MinGW/MSYS2 runtime DLL。
- 本地沒有 MinGW UCRT cross-compiler，未另行作本機 Windows build；建置證據來自上述 GitHub Actions。
- 未執行 D3D11 runtime/frame capture、多 yaw/pitch 畫面比對、透明 overlap visual inspection、GPU/CPU profiling 或 benchmark。per-leg ordering 與 index topology tests 通過，不代表整體透明渲染視覺等價，也不代表效能最大化。

## 7. 文件更新

- `docs/IMPLEMENT_DETAIL.md`：同步更新 data layout、geometry ranges、scene validation、draw path、Chapter 12 對照列、未驗證事項與 source index；source index 固定至程式碼 commit `81345d76b9c4205490e7dfd4943cbbed8325ceda`。
- `docs/SILK_REF.md`：同步更新 §4.4、§7、§9.6、§14.1、§14.9、§14.13 及查核基準，記錄 HTML 的 yaw formula、native 對應和仍未補齊的 DoubleSide pass。
- 本檔 `docs/LAST_WORK_REPORT.md` 已完整覆寫為本次工作紀錄。

## 8. 來源

- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- `silk.html` blob：`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`
- 實作：https://github.com/einekuhmachtmuh/silk/commit/d30d68e98426b8c2029e51dbb468939ff499f8c0
- Cleanup：https://github.com/einekuhmachtmuh/silk/commit/cc10d404ca18b3372128679c8259de6338a6ae68
- Allman formatting：https://github.com/einekuhmachtmuh/silk/commit/81345d76b9c4205490e7dfd4943cbbed8325ceda
- Final UCRT64 CI：https://github.com/einekuhmachtmuh/silk/actions/runs/49552154581
- `IMPLEMENT_DETAIL.md`：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md
- `SILK_REF.md`：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md
- `LAST_WORK_REPORT.md`：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/LAST_WORK_REPORT.md
