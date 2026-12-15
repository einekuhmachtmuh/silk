# LAST WORK REPORT

日期：2026-12-15
專案分支：`native-d3d11-foundation`
本次工作起始 HEAD：`beca53c7240f2a779ae308e76d246eadcb22d794`
本次最後已知 HEAD（文件更新前）：`62ab2b4b6689d4d81a8b7429e3354aa50db9aeae`

## 1. 工作前檢查

- 重新讀取本報告原內容（blob：`c2a41dfb60cfb3a4eb2e57dd376c18022bf9ca6f`），並依本次要求以本輪工作紀錄完全取代，不保留舊報告正文。
- 重新讀取 `docs/NAMING_CONVENTIONS.md`（blob：`39151c985d9222d0b7d24af0a917091797d6956c`）；新增 C/HLSL 識別字遵循 snake_case，C 型別 SilkPascalCase，Allman style。
- 取得完整 `silk.html`（43,937 行，blob：`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`），並詳細核對與本問題直接相關的 `legPatch()`、`risePatch()`、`clearLegSurface()`、`clearPatchFaces()`、`physics()` 及更新順序。完整檔案已取得；本次細讀範圍集中在應用程式相關流程，未把嵌入的第三方 library 當作專案邏輯。
- 讀取 `docs/TEST10_CONTACT_ANALYSIS.md`、`docs/PORTING.md` 及相關 C/HLSL、WARP regression、renderer dispatch。
- 檢視 `test11_1.png`（blob：`ee78f277b9b1556e53799b3237df8c2697a6710f`）及 `test11_2.png`（blob：`1c88c3a40721a6721ace39210735676cb1c1c7b6`）。

## 2. 問題分析與根因判斷

- 兩張 test11 圖片標示的異常都集中在拖曳 patch 與外圍未受拉區域的交界，表現為局部不自然凹凸／暗折線。
- rest geometry、texture 與 lighting 不能僅憑截圖排除；但程式碼時間線顯示，test10 ordinary `legPatch` 新增的 GPU face-interior correction 是優先嫌疑。
- 原始 HTML `clearPatchFaces()` 對每個 face sample 直接平移參與 sample 的頂點，採 serial in-place mutation。
- native `silk_apply_leg_patch_face_correction()` 採 per-particle Jacobi gather：每個 particle 收集最多四個 incident quads 的五種 contact samples，再對有效位移作算術平均。它避免 shared-vertex UAV write race，但不是 HTML serial mutation 的逐步數值等價。
- 原 shader 對任何正值 `patch_weight` 都施加完整的平均 face correction。可是 drag weight 按 `(1-d)^{2.35}` 在 patch 邊界連續趨近零，face correction 卻沒有相同衰減。故低權重邊界粒子可能承受與 patch 中央相近的碰撞修正，形成不合理的位移梯度。這是由程式碼可確認的設計不一致，也是本次修正的主要依據；是否完全解釋實機圖像，仍需實機驗收。

## 3. 本次程式修改

### `shaders/cloth_cs.hlsl`

- `silk_apply_leg_patch_face_correction()` 先保留 owner-leg、grid 與 row 的有效性檢查，再計算一次 `patch_influence = patch_weight(particle_id, anchor_leg)`。
- 將平均 face-contact displacement 乘上該粒子的 `patch_influence`。
- patch 中央的高權重粒子保留大部分／完整修正；靠近 patch 邊緣時修正量隨既有 drag weight 平順衰減。
- 保留五種離散 contact samples、最多四個 incident quads、三輪 GPU gather、own／peer particle projection、velocity update、rise/stitch patch 排除及既有 C/HLSL constant-buffer ABI。
- 沒有新增 GPU readback、buffer、resource binding、dispatch 次數或同步點。
- 額外確認零 grid guard 在呼叫 `patch_weight()` 前執行，避免在無效 grid_u 下先進行除法。

### `tools/shadercheck.c`

- WARP face-contact regression 改用 quad vertices 位於 peer collider 外、面內 samples 位於 collider 內的測試資料，避免將 particle-level collision 誤當成 face-interior correction。
- 比較 patch 中央粒子與低權重邊界粒子的位移，要求邊界位移小於中央位移的 25%。
- 保留 patch 外粒子與對側 leg 不應被修改的檢查。
- 修正測試失敗路徑：Map 成功後若 assertion 失敗，先 Unmap 再進入 cleanup。

## 4. 文件同步

- `docs/TEST10_CONTACT_ANALYSIS.md`：
  - 更新 test10_3 狀態：使用者已回報解決，不再列為目前待修復項目；沒有足夠資料推定其修正機制或聲稱本次獨立驗證。
  - 明確記錄 test10_1、test10_2 仍未解決。
  - 新增 test11 patch-boundary 異常分析、修正公式、WARP regression 與實機驗收界線。
- `docs/PORTING.md`：同步記錄 face-contact correction 使用 drag patch weight 衰減及新增的 boundary-falloff WARP regression。
- `docs/NAMING_CONVENTIONS.md`：本次沒有新增命名類型或改變規範，不需修改。
- 本文件依要求清空舊正文並只記錄本次工作。

## 5. 影響範圍檢查

- 修改 runtime 檔案只有 `shaders/cloth_cs.hlsl`；測試檔只有 `tools/shadercheck.c`。
- 沒有修改 `src/geometry.c`、`src/renderer_draw.c`、`src/renderer.h`、`src/scene.c`、`src/stitch.c`、`src/skirt.c`、`silk.html)、貼圖、材質參數或相機／滑鼠功能。
- C/HLSL constant-buffer 欄位、offset、size、resource registers、particle buffer layout、ping-pong 次序與 renderer dispatch 數量均未變更。
- face correction 仍只作用於一般低位 legPatch；rise/stitch patch 不受影響。
- 本次修正可能減少 patch 邊界附近的 face-contact correction，因而容許極小的 residual face penetration；這是以避免低權重粒子產生不連續位移為目的的明確取捨，必須以實機圖像確認沒有造成新的可見穿透。
- 沒有變更 test10_1／test10_2 的碰撞與幾何邏輯，也沒有更動 test10_3 的裙子模擬。

## 6. 自動化驗證與限制

- Windows UCRT64 workflow run：49469042251
  - https://github.com/einekuhmachtmuh/silk/actions/runs/49469042251
  - 對應程式碼 commit：`5d1413b5ff544ba606f7875694cbd58998c14d64`
  - 本報告寫入時 workflow 仍為 `in_progress`；尚不能宣稱格式檢查、UCRT build、HLSL compile、WARP regression 或 artifact upload 已通過。
- 本工作環境不是 Windows MSYS2 UCRT64，且不能在實體 D3D11 GPU 上執行本程式。因此目前沒有本機 UCRT build、實體 GPU 視覺驗收或效能 benchmark 證據。
- 即使 workflow 成功，WARP 仍只是軟體裝置 regression，不等於使用者實機上的 test11_1／test11_2 已修復。
- 最終驗收仍須使用實體 GPU，以相同拖曳位置、方向、視角與距離重做 test11_1／test11_2，檢查紅框原位置的輪廓是否平順，並確認 test10_1／test10_2 未出現新回歸。

## 7. 本次變更來源

- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- Original HTML：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- Naming conventions：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md
- TEST10 analysis：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/TEST10_CONTACT_ANALYSIS.md
- Porting notes：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/PORTING.md
- Test images：
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/result/test11_1.png
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/result/test11_2.png
- Modified runtime shader：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl
- Modified regression：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tools/shadercheck.c
- Shader correction commit：https://github.com/einekuhmachtmuh/silk/commit/32619e360abdd8748eca86f9cb4fc33882d5fcd1
- Regression fixture commit：https://github.com/einekuhmachtmuh/silk/commit/197b3444d2b0d5e11384bb1c0b0a00b0d31334c5
- Regression failure-path fix：https://github.com/einekuhmachtmuh/silk/commit/5d1413b5ff544ba606f7875694cbd58998c14d64
