# LAST WORK REPORT

Date: 2026-12-15
Branch: native-d3d11-foundation

## 1. 任務與程式碼基準

本次依 `docs/IMPLEMENT_DETAIL.md` 第十二章選出一項差異，閱讀 `silk.html` 與 `SILK_REF.md` 對應實作契約後，直接補齊 native 程式碼，並同步更新文件。

- 開始時 branch HEAD：`447b66f7c8796b79a578d359a39a8b819e2d8f46`。
- 實作 commit：`d30d68e98426b8c2029e51dbb468939ff499f8c0`。
- 移除過時 renderer state 的 commit：`cc10d404ca18b3372128679c8259de6338a6ae68`。
- CI 執行格式整理後的程式碼 commit：`81345d76b9c4205490e7dfd4943cbbed8325ceda`。
- 本報告寫入前的 branch HEAD：`81345d76b9c4205490e7dfd4943cbbed8325ceda`。

## 2. 閱讀與比對範圍

- 完整讀取 `silk.html`（43,937 lines；blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`），包括 `createLeg()` 與 `positionCamera()` 的原始程式碼。
- 工作開始前與覆寫前重新讀取 `docs/LAST_WORK_REPORT.md`。
- 詳讀 `docs/IMPLEMENT_DETAIL.md` 第十二章及 geometry、scene、renderer、transparency 相關段落。
- 詳讀 `docs/SILK_REF.md` §4.4、§7、§9.6、§14.1、§14.9、§14.13，以及 `docs/SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md` 的 camera／render-order 相關分析。
- 重新核對 `docs/NAMING_CONVENTIONS.md`、`docs/GITHUB_MARKDOWN_LATEX_RULES.txt`、`Makefile`、Windows UCRT workflow。
- 遞迴搜尋 native sources 中 `stock_indices`、`stock_index_count`、`stock_vertex_count` 的使用點，確認 renderer buffer creation、CPU picking、stitch topology 仍使用完整索引資料。

原始 HTML 的 `positionCamera()` 判斷式為 `0.78 * sin(yaw) + 0.10 * cos(yaw) > 0`。成立時 side=-1／`legs[0]` 為遠側、side=+1／`legs[1]` 為近側，透明 renderOrder 依序為 1、2；條件不成立時交換。Three.js transparent list 按 renderOrder 升序提交，因此遠側先、近側後。這是 per-leg object ordering，不是 per-triangle sorting 或 OIT。

## 3. 選定差異

第十二章的 `14.9 transparent leg render-order by yaw` 原先標為未見實作。native 將兩腿索引合併成一次固定順序的 `DrawIndexed`，旋轉 yaw 時沒有對應原始 HTML 的兩腿透明排序。這項缺口會影響自由旋轉視角下的透明疊合，且不需改動物理模型或 shader，即可用既有兩腿連續 index ranges 補齊。

## 4. 實際修改

1. `src/silk_types.h`：在 CPU-only `SilkSceneData` 新增 `stock_leg_index_offset[2]` 與 `stock_leg_index_count[2]`。不改變 `SilkParticle`、C/HLSL structured-buffer stride 或 GPU vertex layout。
2. `src/geometry.c`：`silk_geometry_build_stockings()` 每完成一腿的網格及 rise bridge，就記錄該腿在共用 index buffer 的 offset/count。range 0 對應 side=-1，range 1 對應 side=+1；原始三角形與 rise bridge index 順序不變。
3. `src/scene.c`：`silk_scene_is_complete()` 檢查 range 0 從 index 0 開始、兩段非空、各自 count 為 3 的倍數、range 1 緊接 range 0，且 range 1 正好結束於 `stock_index_count`；失敗時輸出明確錯誤訊息。
4. `src/renderer_draw.c`：使用與 HTML 相同的 yaw 判斷式，依遠側至近側對兩段 range 執行兩次 `DrawIndexed`。不重排或上傳 index buffer，不做 GPU readback；每 frame 相對舊流程多一次 draw call 與一組 sin/cos 計算。
5. `tests/geometry_test.c`：驗證兩段 range 連續、完整、三角形對齊，而且每個 range 只引用自己腿部的 vertex block。
6. `src/renderer.h`、`src/renderer.c`：移除改成 per-leg draw 後已不再讀取的 `SilkRenderer.stock_index_count` 及其初始化賦值。保留 `scene->stock_index_count`，因為完整 index buffer 仍用於 GPU buffer 建立、CPU picking 與 stitch topology。
7. `docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`：更新資料布局、range validation、geometry build、renderer draw、透明排序契約、第十二章對照列與 readiness 判斷；IMPLEMENT_DETAIL source index 固定到實際程式碼 commit。

未更改 shader、透明 blend/depth state、絲襪物理、camera controls、短裙樣式、絲襪材質或使用者介面。HTML 原有 `DoubleSide`／`forceSinglePass=false` 的 back/front 雙 pass 並未在本次改動中複製；本次只補齊 per-leg ordering。

## 5. 遞迴影響檢查

- `renderer.c` 仍以完整 `scene->stock_index_count` 建立 immutable index buffer；沒有因分段繪製而縮小 GPU buffer。
- `renderer_pick.c` 仍掃描完整 `scene->stock_indices`，因此兩腿均可被 CPU picking 命中。
- `stitch.c` 仍以完整索引建立 faces、shared representatives 與 adjacency；跨兩腿的 rise seam 不會被錯誤拆開。
- `SilkRenderer.stock_index_count` 只有原先的賦值與欄位宣告，沒有其他讀取；因此移除不改變執行結果或資源配置。
- index ranges 僅作 draw partition metadata，不寫入任何 GPU structured buffer，不會改變 compute shader 的資料 ABI。

## 6. 驗證與限制

- 靜態檢查確認 source/doc 對應、HTML yaw 判斷式、兩個 per-leg draw call、scene range partition 與 geometry ownership assertions。
- GitHub Actions Windows UCRT64 run `49551234514`（head `d30d68e98426b8c2029e51dbb468939ff499f8c0`）已 success；所有 workflow steps 包括 formatter/style check、`bash scripts/build.sh release`、portable package 與 artifact upload 均成功。此 run 啟動時的 checked-out SHA 是 `d30d68e...`，早於後續移除 obsolete renderer field 的 `cc10d40...`；因此不能把該 run 當作 `cc10d40...` 之後完整 tree 的 build 證據。新文件 commit 會再觸發 CI，須以其結果確認完整 tree。
- 本地環境沒有 MinGW UCRT cross-compiler，未在本機另行執行 Windows build。
- 尚未做 D3D11 runtime／GPU frame capture、多 yaw/pitch screenshot comparison、透明 overlap 視覺檢查、GPU/CPU profiling 或 benchmark。因此只能宣稱 per-leg ordering 程式路徑已實作且 topology tests 已加入；不能宣稱完整視覺等價或效能最大化。

## 7. 來源

- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- `silk.html` source blob：`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`
- 實作 commit：https://github.com/einekuhmachtmuh/silk/commit/d30d68e98426b8c2029e51dbb468939ff499f8c0
- Renderer dead-state cleanup：https://github.com/einekuhmachtmuh/silk/commit/cc10d404ca18b3372128679c8259de6338a6ae68
- Allman format commit：https://github.com/einekuhmachtmuh/silk/commit/81345d76b9c4205490e7dfd4943cbbed8325ceda
- `docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation/docs
