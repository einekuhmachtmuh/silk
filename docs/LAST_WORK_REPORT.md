# LAST WORK REPORT

日期：2026-12-14  
專案分支：\`native-d3d11-foundation\`  
本次起始 HEAD：\`47ee088fb2cbeb62ac7c74d566a2628ef0764215\`  
本次最終程式碼 HEAD：\`536b71fe39519e7555c711b56672a7aa6e9581bc\`

## 1. 工作前檢查與範圍

- 工作前重新完整讀取本文件（原 blob：\`63c2b2dbe2777fa5f30dcc7319d6fa7ba2e29b39\`）及 \`docs/NAMING_CONVENTIONS.md\`。
- 取得完整 \`silk.html\`（43,937 lines，blob：\`3d303ec2fd11c47990f9ad715b72a2d09ec246ec\`），並追查與本次現象直接相關的 body／tights geometry、stitch topology、drag physics、collision hull、skirt simulation 及動畫更新順序。
- 視覺檢查 \`test10_1.png\`、\`test10_2.png\`、\`test10_3.png\`。三張圖的 blob SHA 依序為 \`066e390b56d4d124e2a0c712b17abdcf6bbfcd17\`、\`f402f6f4afccb8b8fcf51d68ca1cdc67ed316200\`、\`6a3b74708241e967af8efa7ee606ed7518bb1ad7\`。
- C 源碼遵循命名規範；CI 的 pinned clang-format 與格式檢查已驗證 Allman formatting。未修改原始 HTML、裙子模擬或相機輸入。

## 2. test10 現象與原始流程比較

| 測試圖 | 實際現象 | 分析 |
|---|---|---|
| test10_1 | 臀溝附近內褲輪廓穿出，局部皮膚可見 | 上襠／臀部接合處的覆蓋與 outward constraint 需要檢查。 |
| test10_2 | 大腿內側皮膚裸露並延伸至前側 | 除上襠以外，還涉及腿部布料與身體表面的碰撞；不能只靠材質不透明度處理。 |
| test10_3 | 裙內出現大量交錯三角形，裙子整體輪廓仍正常 | 外觀不像一般裙褶；可能涉及絲襪動態三角形拉伸、自交或裙子 collision-hull 接觸資料，單張畫面不足以判定唯一根因。 |

原始 silk.html 的相關流程：

1. 上襠由兩側 tights chart 經八段 rise bands 和 stitch topology 接合；\`risePatch()\` 透過 stitched adjacency 把拖曳作用傳遞至共縫粒子。
2. 上襠 \`physics()\` 以 rest-surface normal 限制位移不得進入布料內側；下腿另外使用 \`clearLegSurface()\` 及 \`clearPatchFaces()\` 處理身體表面與拉長三角形的穿透。
3. 動畫固定步進先更新 tights physics 並把變形後的實際粒子位置 deposit 到 \`dressHull\`，再更新 \`drape.step()\` 的裙子模擬。
4. C 版上襠 stitch patch 原本未完整執行相同的 outward-only 位移限制；C 版 tights support 的 seam normal blend 也比 HTML 提早終止。
5. C 版下腿碰撞尚未完整等價於 HTML 的 \`clearLegSurface()\`／\`clearPatchFaces()\`。另外，native GPU tights 與 CPU skirt 分開更新；目前裙子接觸以拖曳路徑的取樣點近似，並非從 GPU 取得每粒子變形後的位置。這仍是 test10_3 的一項重要待查差異。

## 3. 本次實作

### 3.1 上襠 outward constraint 與 rest normal

修改 \`shaders/cloth_cs.hlsl\`：

- stitched face normal 和 fallback finite-difference normal 改由 rest positions 計算，避免投影方向隨每輪變形網格而漂移。
- upper rise patch 算出 next position 後，計算其相對 rest position 沿法線的 inward component；若小於零，便移除該 inward component。這對應原始 HTML 上襠 physics 的 outward-only projection。
- 下腿 chart 的 collision normal 由 rest mesh 的 U/V finite differences 計算，再正規化並保留退化 fallback。
- **沒有保留額外的左右腿 \`±side\` 法線乘數。** 實際 UV／grid 參數化已包含鏡像方向；額外翻轉會令其中一側與實際 triangle winding 相反。

### 3.2 上襠 seam normal blend 範圍

修改 \`src/geometry.c\`：

- 原本 seam normal blend 使用固定的 \`y < 3.444f\`。
- 改為依 \`SILK_GEOMETRY_TORSO_HEIGHT\` 及 \`SILK_STOCKING_GRID_V\` 計算 welded height，再延伸至 \`welded_height + 0.05f\`，與 \`silk.html\` 的 \`weldedHeight + 0.05\` 規則一致。

### 3.3 材質規格

修改 \`shaders/stocking.hlsl\`：

- denier 常數由暫時比較用的 \`50.0\` 改為專案指定的 \`120.0\`。
- 保留墨黑材質及預設彈性；沒有新增設定選項。

原始 HTML 有一項資料不一致：畫面文字標示 120D，但其 JavaScript \`fabric.denier\` 及滑桿初值仍為 20。本次遵循 native 專案明確規格設定 120D，未擅自修改 \`silk.html\`。

### 3.4 Regression test

修改 \`tests/geometry_test.c\`：

- 新增左右 tights chart 的 collision-normal orientation test。
- 從實際 \`stock_indices\` 三角面計算 area-weighted face normals，再與 GPU 所用 rest-grid finite-difference normals 比較方向。
- 取樣兩側各 75 個內側／前側網格點；檢查退化 normal、索引越界及方向相反。
- 測試不增加執行時 GPU 工作、GPU readback 或 draw calls。

## 4. CI 與測試

最終成功 workflow：

- Run：49328161288  
  https://github.com/einekuhmachtmuh/silk/actions/runs/49328161288
- 結果：Windows UCRT64 workflow 全部成功，包括 formatter／syntax、MinGW release build、HLSL compile、tests、PE audit 及 portable artifact upload。
- HLSL Shader Model 5.0 編譯成功：solid VS/PS、stocking VS/PS、cloth compute CS、skirt VS/PS、pile VS/PS、hem PS、waistband PS。
- Shared stocking topology test passed。
- 512x512 brushed wool texture test passed。
- WIC 外部 skin texture tests passed。
- Native scene geometry tests passed：body=58201、briefs=43937、stocking=36378 vertices／209856 indices、skirt=21349。
- PE import audit：沒有 MinGW／MSYS2 runtime DLL imports。
- Portable artifact：\`silk-native-windows-ucrt64\`，ID \`16776345999\`，511,652 bytes；SHA-256 \`5efc0993b4b0887cc520b881171619178e6c1037477686268f955562daebe1b0\`。可從上述 Actions run 的 Artifacts 下載。

本輪 regression test 開發期間曾有測試失敗，均已依 log 修正，沒有隱去：

- 初版誤用 \`stitch_faces\` 作為整條腿的 face normal 來源，低位粒子依原設計沒有 incident stitch faces。
- 第二版再以錯誤高度條件篩選，仍取不到有效 stitching samples。
- 改用 \`stock_indices\` 後，測試揭露舊版 \`-side\` 預期與 chart 1 實際 triangle winding 相反；已移除 shader 中錯誤的額外 side sign，並同步修正測試公式。
- 最終版測試與 shader 使用相同的 grid winding 計算，CI 完整通過。

**驗證界線：**CI 的 Windows runner 證明了 UCRT 編譯、shader compilation、WARP input-layout validation、幾何／資源測試及封裝成功；本次沒有在使用者的實體 D3D11 GPU 上操作程式，也沒有產生 test10 修正後的新截圖。因此不能宣稱 test10_1／10_2 的視覺穿透已由實機證實消失，也不能宣稱 test10_3 已解決。

## 5. 尚未完成與下一輪應驗證項目

1. **內側及前側裸露：**native 尚未完整移植 HTML 的 \`clearLegSurface()\` 和 \`clearPatchFaces()\`。若本輪 outward constraint 與 seam 修正後仍有裸露，下一步應補齊 body／peer-thigh surface collision 及 stretched-face edge/center checks，而不是改 denier 或 opacity。
2. **裙內三角形異常：**本次沒有修改裙子 mesh、skirt collision hull 或 skirt shader。應用同一拉動路徑重新實測；若裙面異常仍存在，須追查 native 以 drag-path samples 近似 HTML 逐粒子 deposit 的差異。直接每幀 GPU readback 可能造成 CPU/GPU synchronization stall，未證明必要前不應加入。
3. **外觀確認：**請以本次 artifact 在實際目標 GPU 重做 test10_1、test10_2、test10_3，視角與拉動位置盡量保持一致，才能判定覆蓋與裙面效果是否等價或更好。

## 6. 既有相機功能狀態

前次已完成的右鍵 camera pan 保留在本分支：camera offset 同時套用於 view matrix 與 CPU picking；Win32 mouse capture、失焦／取消清理及左鍵互動互斥狀態均未在本次修改。本次沒有改相機、滑鼠操作、裙款或 renderer draw order。

## 7. 本次修改檔案

- \`shaders/cloth_cs.hlsl\`
- \`src/geometry.c\`
- \`shaders/stocking.hlsl\`
- \`tests/geometry_test.c\`

未修改 \`silk.html\`、裙子模擬與 shader、textures、Win32 input、renderer 或既有 camera pan。

## 8. 來源與檔案

- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- Original reference：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- Naming conventions：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md
- Test images：
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/result/test10_1.png
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/result/test10_2.png
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/result/test10_3.png
- Changed files：
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/geometry.c
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/stocking.hlsl
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/geometry_test.c
  - https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/LAST_WORK_REPORT.md
- Final code commit：https://github.com/einekuhmachtmuh/silk/commit/536b71fe39519e7555c711b56672a7aa6e9581bc
- Final successful CI：https://github.com/einekuhmachtmuh/silk/actions/runs/49328161288


## 9. 2026-12-15 工作中斷後的狀態恢復

- 重新讀取本報告（更新前 blob：`e16f3be98cf3abc8ec3bee79c270d339809fefb3`）、`docs/NAMING_CONVENTIONS.md`（blob：`39151c985d9222d0b7d24af0a917091797d6956c`），並重新取得完整 `silk.html`（43,937 lines；blob：`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`）。
- 當前 branch HEAD：`5629e61843a0b6bddd84fd88df939bd75e597c6f`。此 commit 僅更新本報告，沒有程式碼差異；最後一個程式碼 commit 仍為 `536b71fe39519e7555c711b56672a7aa6e9581bc`。
- 最近 Actions push run：`49328726415`（Windows UCRT64 Make build，run 514），結論 success；formatter、build/package、portable artifact upload 及 formatting commit steps 均成功。前一個完整程式碼驗證 run `49328161288` 亦成功。
- 本次連線中斷前，尚未修改 `src/geometry.c`、`tests/geometry_test.c` 或任何 shader；先前訊息所述「補齊裁切頂點歸零並新增測試」是待驗證方案，不是已完成的修改。
- 重新核對既有報告後，現階段優先根因方向應以尚未完整移植的 `clearLegSurface()`、`clearPatchFaces()`（下腿 body／peer-thigh surface collision 與 stretched-face checks），以及 upper rise outward constraint／seam normal 為主。先前發現的內側裁切頂點清零差異仍是待驗證的 source-parity 細節，不能在尚未確認它對有效 triangle／rise band 的影響前，直接視為根因或照搬。
- 尚未在實體 GPU 重跑 test10_1／10_2；CI 成功不代表視覺穿透已修復。下一步須以原始 `silk.html` 的實際 `clearLegSurface()`／`clearPatchFaces()` 流程逐段對照 native GPU compute shader、particle attributes、collision data 與更新順序，再決定最小修正及 regression tests。
