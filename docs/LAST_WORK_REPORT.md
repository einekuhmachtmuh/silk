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


## 10. 2026-12-15 連線中斷後重新恢復工作狀態

### 10.1 工作前重新確認

- 依專案要求重新讀取本報告（更新前 blob：`26fe2f39914db21b2987f8272a9c9193313483d0`）及 `docs/NAMING_CONVENTIONS.md`；命名規範仍要求 C/HLSL 使用 snake_case、Allman style，C 型別使用 `SilkPascalCase`。
- 重新確認 branch `native-d3d11-foundation` 最新 HEAD：`cf3e5061ad14ddc4e24e8cc7b9e6e1ebcece2181`，commit message：`Document resumed test10 investigation state`。本次恢復階段沒有修改程式碼。
- `silk.html` 完整檔案仍為 43,937 lines，blob：`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`；`src/geometry.c` blob：`d18d2a1798152831985ffba53d897ea630e41464`；`shaders/cloth_cs.hlsl` blob：`5e398dfa45591664dbfb086e77dcdd0249768215`。
- 重新讀取 `.github/workflows/windows-ucrt.yml`（blob：`8901ac2d3dd8fd91b15c7dca5a36e9368c43cbef`），確認 workflow 在 push 至本分支時會安裝 pinned clang-format 19.1.7 與 Prettier 3.6.2、執行 HTML/C/HLSL 格式檢查、`scripts/build.sh release`、上傳 portable artifact，最後可能自動提交格式化變更。這是 branch 自動化流程，不應在本機或工具修改後忽略其可能產生的後續 formatting commit。
- HEAD `cf3e5061...` 對應 Actions run `49331713759`，workflow「Windows UCRT64 Make build」結論為 success；唯一 build job 的 setup、formatter、format verification、release build/package、artifact upload、formatting commit 全部成功。此 run 是 build/format/package 證據，不等於實體 GPU 視覺驗收。
- 這次恢復可讀取到的前一輪推理紀錄僅限對話中已呈現的摘要與工作報告；無法存取或重建未呈現的隱藏內部推理逐字紀錄。以下只記錄可重新核實的程式碼事實，不把推測當成既定結論。

### 10.2 原始 HTML 的碰撞流程重新定位

已在完整 `silk.html` 中重新定位並讀取：

- `clearLegSurface()`：第 43033 行起。依粒子高度計算姿態後腿部 collider row，對 128 個 radial samples 插值半徑；當粒子進入表面時，沿原側或 peer-side entry direction 將粒子推出。
- `clearPatchFaces()`：第 43071 行起。對接觸面每個 quad 的邊與三角形中心做測試，最多三輪將接觸面整體平移離開 peer thigh，並再次清除 patch nodes 的 own-leg／peer-leg penetration。
- `physics()`：緊接上述函式之後。更新 grab nodes 後先做逐粒子 body/peer collision；非 rise patch 再執行 `clearPatchFaces()`；最後把投影後位移回寫至 node displacement。
- `tightsGeometry()`：第 39642 行起。其 grid callback 在 `y < 2.94` 時使用腿部表面；當 `Math.abs(theta) > saddleAngle + .00001` 且 `v * V > saddleStartRow + .001` 時回傳零向量；其他區域使用 `tightsSupport()`。這項裁切頂點清零差異確實存在，但不能僅由此推斷它造成 test10 裸露，仍需檢查其對有效 indices、rise-stitch copies、GPU particle initialization 及 rest attributes 的實際影響。
- `risePatch()` 與 `legPatch()` 分別建立上襠與一般腿部拖曳的 node/stitch patch；其差異意味著不能把 `clearPatchFaces()` 不加區分地套用到 rise patch。

### 10.3 目前可確認的 native 差異與限制

- native `silk_geometry_sample_tights_point()` 在 `y < 2.94` 時使用腿部表面，否則回傳 `silk_geometry_sample_tights_support()`；目前 sample callback 本身沒有實作 HTML grid callback 的「裁切區非有效頂點歸零」分支。
- native 的 `silk_geometry_append_mesh()` 會依 `saddle_start_row` 和 chart angle 跳過內側三角形；但它仍為整張 grid 配置並填入所有頂點。因此「頂點存在」與「頂點被有效 triangle index 使用」必須分開分析，不能只因 native 保留座標就認定會顯示穿透。
- native C 版已實作 upper rise patch outward-only constraint（見先前第 3 節及目前 `cloth_cs.hlsl`）；不能再把它描述為完全缺失。下一步應核對其法線方向、套用粒子集合、collision dispatch 次序和與 HTML `physics()` 的效果差異。
- 報告第 5 節記錄的 native 下腿碰撞尚未完整等價於 HTML `clearLegSurface()`／`clearPatchFaces()`，仍是 test10_2 的主要待查方向；本次尚未證明 native 完全沒有任何碰撞處理，必須讀取 GPU compute shader、collision collider 資料建構及所有 dispatch/更新呼叫後，才能準確界定缺口。
- test10_1 的臀溝／briefs 局部穿出可能涉及 briefs mesh 與 tights rise-band 的幾何間距、body/brief collision、rise stitch patch 的作用範圍或深度排序；僅靠「裁切頂點清零」尚不足以解釋全部現象。
- 本次沒有變更 `src/geometry.c`、`shaders/cloth_cs.hlsl`、`tests/geometry_test.c` 或任何其他程式碼，也沒有執行新的實機 GPU 測試。

### 10.4 恢復後的下一步（尚未執行）

1. 讀取 `shaders/cloth_cs.hlsl` 全部 compute kernel，以及 `src/scene.c`、`src/stitch.c`、renderer/compute dispatch 呼叫鏈，建立 HTML `physics()` → collision → mesh update 與 native GPU/CPU 更新順序的逐步對照。
2. 追查 HTML `leg.colliders` 的建立流程及 native 對應 collider 資料；確認 native 是否具有相同的 per-height radial surface、pose/stance 修正、peer-thigh 判斷和 clearance margin。
3. 針對 test10_1 分開核對 briefs 幾何、rise-band/stitch adjacency、粒子 rest/position 初值及 draw/depth 狀態；不要把內褲穿出與腿內側裸露先驗地當成同一根因。
4. 只有在確認差異及受影響索引／粒子範圍後才修改；新增針對幾何覆蓋、碰撞投影與 index validity 的 regression tests，並遞迴檢查所有呼叫者、GPU buffer layout、dispatch 次序及效能影響。
5. 執行 branch workflow 的 UCRT release build、shader compile、tests、format checks；最後仍需使用者以實體 D3D11 GPU 重做 test10_1／10_2，才能確認視覺結果。


## 11. 2026-12-15 test10_1／test10_2 radial collision 修正

### 11.1 工作基準

- 本次從 branch HEAD a7edeeae51339375e014658c5d54f262318ea5b7 開始；工作前重新讀取本報告、docs/NAMING_CONVENTIONS.md，並完整取得 silk.html（43,937 lines）。C/HLSL 依專案 snake_case、Allman style 與 SilkPascalCase 型別規則。
- 重新直接檢視 tests/result/test10_1.png、test10_2.png。test10_1 可辨識出臀溝附近深色布料邊界露出及下方局部膚色缺口；test10_2 是大腿內側延伸向前側的連續膚色區。兩者不能先驗地當成同一幾何問題。
- 實作 commit：bd1b5b30f3ed7967b45b22a8a89928753ecae20d（Add source-equivalent per-height leg collision to cloth compute）。
- CI 自動執行 Allman formatting 後，branch 最新 HEAD 為 cca2269c9794877732685c07c70e2ef0f9219f3f（Apply Allman formatting to source files [skip ci]）。該 formatting commit 僅調整 src/geometry.c 與 shaders/cloth_cs.hlsl 的排版，沒有改變碰撞邏輯。

### 11.2 原始 HTML 與 native 差異

- 原始 silk.html 的 clearLegSurface() 建立在每側腿部的 257 個高度 row × 129 個角向 sample。每 row 包含 legCenter、radial surface 和 max-radius + 0.032 的 broad-phase bound；建表使用 stanceHeight() 與 legSectionPoint()，後者會以最多六次修正把取樣點收斂至指定 skin y。
- clearLegSurface() 依粒子 y 對相鄰兩 row 的中心及 radial 半徑作雙線性（角向、垂直）插值，內部點沿原 entry direction 推出；own-leg clearance 為 0.005，peer-leg clearance 為 0.010。peer leg 方向還使用前一位置處理穿越中心或反向進入的情況。
- native 原本只有 tights rest-surface normal 的單側限制，沒有這組 per-height body／peer-thigh radial collider。裙子的 CPU collision hull 並非 tights 自身的 body collider，不能替代 clearLegSurface()。
- clearPatchFaces() 是另一個步驟：只對一般 legPatch 的 contactFaces，檢查 long-quad 的邊中點及三角形中心，最多三輪平移接觸面，再重新做節點 own/peer collision。HTML 不對 risePatch 套用這個 face pass；risePatch 的節點 body collision 另受 rest height <= 3.00 的限制。
- 因此 test10_2 的確有一項明確的 native collision parity gap；但僅憑截圖尚不能證明裸露完全由這個差異造成。test10_1 的臀溝／briefs 穿出更不能由下腿 radial collision 單獨解釋。

### 11.3 本次實作內容

- src/silk_types.h、src/geometry.h、src/geometry.c：新增 SilkLegColliderRow 與場景建表函式。每側 257 rows，每 row 129 radial samples，共 514 rows；取樣的 stance 修正、angle unwrap、uniform-angle resampling、radial interpolation 及 bound 計算依 HTML leg collider 流程實作。資料約 273,448 bytes，在 scene construction 時建立一次。
- src/scene.c：於 body／tights 幾何建構後建立 collider，scene completeness 檢查 row 數，destroy 時釋放記憶體；失敗時透過 OutputDebugStringA 回報。
- src/renderer.h、src/renderer.c：建立 D3D11 structured buffer 與 SRV，並在 renderer destroy 釋放 SRV／buffer。
- src/renderer_draw.c、shaders/cloth_cs.hlsl：新增 t5 StructuredBuffer，compute dispatch 改綁定六個 SRV。一般 legPatch 針對 own leg 與符合高度條件的 peer leg 做 radial projection；rise stitch patch 僅對 representative rest.y <= 3.00 的節點執行 own-leg projection，並在位置 y < 3.23 時檢查 peer leg。兩個分支沿用 HTML 的 0.005／0.010 clearance 與 peer entry-direction fallback。
- collision table 在場景初始化時 CPU 建立，之後由 GPU 直接讀取；每個模擬步驟沒有 CPU/GPU readback，也沒有增加 draw call。
- tests/geometry_test.c：新增 collider regression test，驗證 514 rows、C/HLSL row stride 532 bytes、中心／bound／radial 值有限、radial 正值、bound=max(radial)+0.032 及左右腿中心方向。

### 11.4 CI 與可重現驗證

- Windows UCRT workflow run 49341854379：https://github.com/einekuhmachtmuh/silk/actions/runs/49341854379，conclusion success。
- 同一 push 的 run 49341867139：https://github.com/einekuhmachtmuh/silk/actions/runs/49341867139，conclusion success。
- 完整 formatter run 的 pinned formatter 與 Format and verify source style 成功；release build、PE import audit、HLSL shadercheck、stitch／wool／resource／geometry tests、portable artifact upload 及自動格式化提交全部成功。
- shadercheck 確認 cloth_cs_main 的 cs_5_0 編譯成功；另有 solid、stocking、skirt shaders 全部編譯成功。
- 幾何測試輸出：native scene geometry tests passed；body=58,201、briefs=43,937、stocking=36,378 vertices／209,856 indices、colliders=514、skirt=21,349。
- PE audit 輸出 No MinGW/MSYS2 runtime DLL imports detected。
- Portable artifact：silk-native-windows-ucrt64，ID 16785386210，513,701 bytes；SHA-256 27457eedc65b81b2a71330a04ac45d22bf30fe57cf887710a25c2998447c8b12。下載入口：https://github.com/einekuhmachtmuh/silk/actions/runs/49341854379/artifacts/16785386210

### 11.5 尚未完成與驗證界線

- clearPatchFaces() 尚未移植。它不是單純逐頂點投影，而是對共享 patch face 的邊與三角中心作測試，並將修正位移施加到多個頂點；若直接塞進目前 one-thread-per-particle kernel，會產生多執行緒對共享頂點的寫入競爭。要保持 GPU 正確性，應另行設計明確的 face pass／資料配置與同步順序，不能以未驗證的 atomics 或逐頂點近似冒充等價實作。
- test10_2：本次已補上最主要的逐粒子 radial own/peer collision 缺口，幾何資料與 shader 編譯、CPU regression test 均通過；但 clearPatchFaces 尚缺，且沒有實體目標 GPU 的新截圖，故只能稱為有針對性的修正，不能宣稱視覺問題已解決。
- test10_1：尚未證明修正。risePatch 對 rest.y > 3.00 的節點依原始 HTML 本來就不套用 leg radial collision；目前沒有證據支持額外加入 briefs collider、改變上襠厚度或更動深度排序。下一步須逐點核對 briefs 表面、tights rise-band／stitch nodes 的 rest 與 current positions、有效 triangle coverage 和 depth 狀態，確認根因後才可修改。
- CI 的 shadercheck 與 geometry tests 證明 UCRT release build、SM5 shader compile、collider data、測試與封裝成功；它不等於在實體 D3D11 GPU 執行完整互動，也不證明畫面穿透消失。本次沒有完成實機效能 benchmark。

### 11.6 下一步

1. 使用本次 portable artifact 在目標 D3D11 GPU 重做 test10_1／test10_2，盡量保持原先拉動點、拉動方向和相機視角一致，回傳新截圖。
2. 若 test10_2 仍有拉長面穿透，先設計無 write race 的 GPU face-contact pass，對照 HTML clearPatchFaces() 的每個 quad edge／triangle center 及三輪迭代順序。
3. 獨立追查 test10_1 的 briefs／rise-band 覆蓋幾何及 stitch displacement；在沒有數據證明前，不增加原始 HTML 沒有的材質或碰撞規則。

### 11.7 本次檔案與來源

- 實作 commit：https://github.com/einekuhmachtmuh/silk/commit/bd1b5b30f3ed7967b45b22a8a89928753ecae20d
- 最新 branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- 本次修改經 CI 驗證時的程式碼 HEAD（包含自動格式化）：cca2269c9794877732685c07c70e2ef0f9219f3f
- 原始參考：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- 命名規範：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md
- 測試圖：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/result/test10_1.png 、https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/result/test10_2.png
- 變更檔案：src/silk_types.h、src/geometry.h、src/geometry.c、src/scene.c、src/renderer.h、src/renderer.c、src/renderer_draw.c、shaders/cloth_cs.hlsl、tests/geometry_test.c
- CI：https://github.com/einekuhmachtmuh/silk/actions/runs/49341854379 、https://github.com/einekuhmachtmuh/silk/actions/runs/49341867139


## 12. 2026-12-15：移植腿部布料 face-contact，處理大腿內側面穿透

### 12.1 本次檢查基準與已讀內容

- 專案分支：\`native-d3d11-foundation\`。
- 本輪開始時最新基準：\`fd65c8168d89dbced61ef768302dfc1e302eaf57\`。
- 本輪程式完成後 commit：\`09d24cb64b8bb213de2d3652f4b3b38e3ebc45c4\`。
- 完整讀取本文件原有 237 行，並保留此前各節內容。
- 完整讀取 \`docs/NAMING_CONVENTIONS.md\`（355 行）。
- 完整讀取 \`silk.html\`（43,937 行、1,935,711 字元），並對照與問題直接相關的 \`legPatch\`、\`risePatch\`、\`clearLegSurface\`、\`clearPatchFaces\`、\`physics\`、\`tightsSupport\` 及 briefs surface sampling 實作。
- 使用者提供的 test10_1/test10_2 圖片描述作為問題範圍；本輪沒有在圖像檢視器中逐像素檢查 PNG，也沒有在實際 GPU 畫面上重現，因此不把程式測試結果等同於視覺問題已完全消失。

### 12.2 差異定位

**test10_2：大腿內側裸露皮膚延伸到正面**

原始 HTML 的一般腿部布料 patch 不只檢查粒子點與腿部 collider。它還會建立接觸 quad，並在 \`clearPatchFaces()\` 中逐面檢查：

1. 三條 edge 的中點：\`(a,b)\`、\`(a,c)\`、\`(a,d)\`。
2. 兩個 triangle centroid：\`(a,b,d)\`、\`(a,c,d)\`。
3. 任一樣本穿入對側腿部表面時，將該樣本投影到既有 radial collider surface，再把相同的 xz 位移施加於該 edge／triangle 的頂點。
4. 每輪 face correction 後，再對受影響 patch nodes 執行 owner-leg 與 peer-leg collision；最後同步 U seam。

既有 native compute shader 已有逐粒子 own/peer radial collision，但沒有對應的 face-edge／triangle-centroid contact pass。這個差異可解釋為何頂點可能都在皮膚外側，布料三角面本身卻仍穿過對側大腿；只做粒子碰撞不能保證三角面不穿透。

**test10_1：臀縫內褲局部穿出褲襪**

這是另一個上襠／briefs 幾何問題，不能由下腿 face-contact 缺失直接推定原因。原始 HTML 的 \`risePatch\` 使用獨立的上襠支撐／摩擦流程，其 \`contactFaces\` 為空，且一般 \`clearPatchFaces()\` 不套用於 \`grab.rise\`。本輪核對了 HTML \`tightsSupport()\` 與 native \`silk_geometry_sample_tights_support()\` 的 over-brief、前側與後側支撐相關公式，主要公式相互對應；亦檢視了 HTML briefs surface sampling 與 native \`silk_geometry_sample_brief_surface()\` 的相關路徑，但沒有完成整個 briefs mesh 拓樸及逐頂點畫面等價性的證明。

因此本輪沒有擅自改 briefs 尺寸、拉高襪口、改變服裝層級或另造碰撞形狀。**test10_1 尚未修正，也不能宣稱已解決。** Native 目前也沒有完整保留 HTML 的 \`grab.rise\` 狀態語意；本次 face pass 只按有效腿部 drag、非 stitch patch、腿部高度範圍等條件執行，不能把它視為 rise/briefs 問題的完整處理。

### 12.3 實作內容

修改檔案：

- \`shaders/cloth_cs.hlsl\`
  - 新增 \`silk_patch_face_separate()\` 與 \`cloth_face_cs_main\`。
  - 沿用既有 \`silk_resolve_leg_surface()\` 及 radial collider 資料，不另造第二套碰撞半徑或簡化成固定圓柱。
  - 以拖曳中心、半徑及 grid bounds 限定候選 patch；逐 quad 檢查三條 edge 中點與兩個 triangle centroid。
  - face sample 的碰撞位移作用於對應頂點；每次 face sweep 後，再做 patch nodes 的 owner/peer surface correction，並同步 seam。
  - 碰撞修正速度以完整 frame \`dt\` 累加，最後限制 x/z velocity 範圍；主 cloth solver 仍維持原本兩個 half-step 的 \`dt * 0.5\`。
  - 為避免多個 GPU threads 同時寫入共享頂點而產生 data race，這個具順序相依性的 contact pass 使用單一 compute thread 執行；候選範圍仍受拖曳 patch 限制，沒有 CPU readback 或額外 particle scratch buffer。

- \`src/renderer.h\`、\`src/renderer.c\`
  - 增加 \`cloth_face_cs\` compute shader handle。
  - 從執行檔旁的 \`shader/cloth_cs.hlsl\` 編譯 \`cloth_face_cs_main\)，建立失敗時提供錯誤階段資訊，並於 renderer teardown 釋放資源。

- \`src/renderer_draw.c\`
  - face pass 放在兩個主 simulation half-step 之後，每次更新最多 dispatch 一次。
  - 只在有效腿部 drag、stitch patch 未啟用且半徑有效時執行；不在 idle frame 額外派送。
  - face pass 使用完整 frame \`dt\`，主 solver constant buffer 仍使用 half-step \`dt\`。

- \`tools/shadercheck.c\`
  - 使用專案既有 \`SilkParticle\`、\`SilkLegColliderRow\`、\`SilkClothCB\` 佈局。
  - 增加 D3D11 WARP compute regression，分別驗證 edge-only 與 triangle-only 接觸，並檢查修正後的接觸樣本位置及 velocity state。
  - edge-only fixture 的 AB edge midpoint 初始位於半徑 0.4 內，其他受測 edge midpoint 與 triangle centroids 位於半徑外。
  - triangle-only fixture 的三個 triangle vertices 與三條 edge midpoints 位於半徑外，只有指定 triangle centroid 位於半徑內。

### 12.4 迭代上限修正的依據

HTML 原始流程最多執行三輪 face/node correction。本輪把 WARP 測例做成 edge-only 後，三輪結果實際量得：

- edge endpoint A：\`-1.15\`
- edge endpoint B：\`0.41\`
- edge midpoint：\`-0.37\`
- peer collider 半徑（含 peer margin）：\`0.41\`

原因是 face pass 將 edge 兩端一起推出後，後續個別 node projection 可能把其中一端推回表面，因而再次使 edge midpoint 穿入。這不是單純 shader compile 問題，而是原始三輪上限在此接觸排列下留下了可重現的殘餘穿透。

因此將 face/node alternation 上限提高為 **10 輪**，保留「當一輪沒有任何接觸時立即停止」的 early exit。這是相較 HTML 原始三輪的明確加強，而非聲稱完全逐行相同；目的是使接觸收斂更充分。它增加最壞情況下的 serial GPU 工作量，尚無實機 GPU profiler 數據，不能宣稱效能已優於舊版。

### 12.5 建置與測試

最新程式 commit：\`09d24cb64b8bb213de2d3652f4b3b38e3ebc45c4\`

Windows UCRT64 workflow：  
\`https://github.com/einekuhmachtmuh/silk/actions/runs/49351530742\`

結果：**整個 workflow completed / success**。其中包括：

- Allman source formatting 與 HTML/CSS/JavaScript/GLSL formatting/syntax 檢查通過。
- MinGW UCRT64 release build 通過。
- \`cloth_cs_main\` 與 \`cloth_face_cs_main\` 均成功編譯為 Shader Model 5 compute shader。
- WARP 輸出：\`Cloth face-contact WARP regression OK: isolated edge-only and triangle-only contacts projected; velocity state restored.\`
- shared stocking topology tests passed。
- 512x512 brushed wool texture test passed。
- WIC dermis、grain、photo 外部 texture load tests passed。
- native scene geometry tests passed（body=58201、briefs=43937、stocking=36378/209856、colliders=514、skirt=21349）。
- PE import audit：\`No MinGW/MSYS2 runtime DLL imports detected.\`；可確認沒有依賴 MSYS2 runtime DLL，但這不替代在乾淨 Windows 環境中的人工啟動測試。

Portable artifact：  
\`https://github.com/einekuhmachtmuh/silk/actions/runs/49351530742/artifacts/16792175938\`

- 名稱：\`silk-native-windows-ucrt64\`
- 大小：515,291 bytes
- SHA-256：\`e456786b53a58053eafb6b0422eb76899f7a28af2093f77c9acd4fe5a0864009\`
- 目前記錄的到期日：2027-03-14。

### 12.6 結論與尚待驗證事項

1. test10_2 對應的 native face-contact 缺漏已補上；獨立 edge-only 與 triangle-only WARP regression 均通過。這證明 compute shader 在受測幾何上能修正 face-level penetration，但**尚未證明使用者原本畫面中的裸露區域已完全消失**。仍需在實際 Windows GPU 執行 portable build，重現相同拖曳姿勢並檢查大腿內側與正面。
2. test10_1 的 briefs／臀縫穿出尚未修正；本次沒有加入未經證明的 briefs collision 或改動服裝幾何。
3. 本輪沒有做實際 GPU frame-time、throughput 或 drag latency benchmark。單 thread face pass 是為了保留共享頂點修正的確定順序、避免 data race；最多 10 輪可能增加高穿透情況下的延遲，後續應以 profiler 量測，再考慮不改變接觸語意的平行化。
4. 目前最有價值的下一步，是先用此 build 重跑 test10_2 並提供新的 test10_1/test10_2 執行圖；test10_1 應獨立追查 rise/briefs 的頂點間距、深度測試／繪製順序及上襠支撐，不要把下腿 face pass 當成已涵蓋它。


## 13. 2026-12-15 test10 contact analysis and serial face-pass rollback

- 起始 HEAD：9e1c63b1a28731f5cecbb406e435071f9d012743。工作前重新讀取本報告、NAMING_CONVENTIONS.md 及完整 silk.html（43,937 行）。
- 新增 docs/TEST10_CONTACT_ANALYSIS.md：含 HTML/native 流程圖、向量／內積／外積／範數／求和數學表達、test10_1 briefs 穿插分析、test10_2 radial particle 與 face-interior 條件、差異表及下一步驗證計畫。沒有使用矩陣或行列式。
- test10_1：使用者實際拉動的觀察支持 tights 進入 briefs 幾何，但仍需 nearest briefs triangle、signed distance、stitch copy 診斷定位階段。Native scene 有 briefs mesh，但 cloth compute 沒有 briefs collider；rest-normal one-sided constraint 不能保證對 briefs 曲面的全域非穿透。
- test10_2：radial own/peer particle collision 與 HTML clearLegSurface 有對應，但 vertex non-penetration 不推出 triangle interior non-penetration。HTML clearPatchFaces 是一般 leg patch 的離散 sample heuristic，不適用 rise patch。
- 撤回上一輪單 thread serial face pass，而不是只把 10 輪改回 3 輪：移除 HLSL face kernel、renderer resource／startup compilation／teardown release、drag-time dispatch，以及僅供該 pass 的 WARP fixture。保留兩個 cloth half-step、GPU ping-pong、stitch topology 及 radial particle collision。
- 此 rollback 確定移除一個 drag-time dispatch 與 shader object；沒有實機 profiling，不能量化 FPS/frame-time 增益。test10_1、test10_2 均未宣稱修復。
- 下一步依新文件先建立實際 pose 診斷：test10_1 nearest briefs triangle／signed distance／stitch copies；test10_2 active node radial clearance／skip reasons／stock_indices topology。若需 face collision，採 parallel correction gather，不能回到單 thread scan。
- 本次程式變更：src/renderer.h、src/renderer.c、src/renderer_draw.c、shaders/cloth_cs.hlsl、tools/shadercheck.c；新增 docs/TEST10_CONTACT_ANALYSIS.md；完整更新 docs/LAST_WORK_REPORT.md。


## 14. 2026-12-15 test10 rest-geometry parity 核驗與 normal seam 修正

### 14.1 工作前基準

- 工作開始時 branch HEAD：bee611ba7c412fd1a71a9cd62c4d69d7b3368b41。此 HEAD 與前次中斷報告中的 HEAD 不同，故以本次 branch 最新狀態重新讀取，不沿用舊程式狀態假設。
- 工作前完整讀取本報告（blob：46d837f593b1a1b67310b157df96b6a0a87daa02）、docs/NAMING_CONVENTIONS.md（blob：39151c985d9222d0b7d24af0a917091797d6956c）、docs/TEST10_CONTACT_ANALYSIS.md（blob：7548ec2e7893ecbae59dd5bf392578902496a97e），並取得完整 silk.html（43,937 lines；blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec）。
- 命名規範維持 C/HLSL snake_case、C 型別 SilkPascalCase、Allman braces 及 Tab indentation；沒有更動 C/HLSL ABI、StructuredBuffer stride、register slots 或 vertex layout。
- 本次先前工作報告所記錄的 serial face pass 已不在程式中；本次再次確認沒有 cloth_face_cs_main，renderer 每次固定模擬步進仍 dispatch 兩次 cloth half-step。

### 14.2 深入比對後確認的 test10_1 差異

- HTML silk.html 的 grid() 在計算法線後會呼叫 closeNormalSeam()。該函式對每 row 平均 U=0／U=128 的 normals；對 side > 0 的 U/8、3U/8 及 side < 0 的 5U/8、7U/8，從 saddleEndRow 起將 normal.x 設為 0 並重新正規化 y/z。
- HTML modalBriefs.surface() 在腿部高度呼叫 fittedTriangle()，以 leg.skin.geometry 的 position 及 normal 作三角形插值，並沿插值法線加上 ease。故 seam-normal post-processing 會改變 briefs panel 的 rest vertex positions，而不只是畫面 shading。
- native silk_geometry_sample_body_point() 使用與 leg skin 對應的 grid positions；silk_geometry_sample_mesh_triangle() 亦使用相同 grid diagonal 與 interpolation weights。native silk_geometry_sample_brief_surface() 同樣用 body chart normals 加上 ease，但原本 body normal pass 後沒有 closeNormalSeam() 的對應操作。
- 這是可由原始程式碼確認的 source-parity defect，足以令局部 briefs rest geometry 與 HTML 不同。它是 test10_1 的合理 contributing factor；尚無實機 signed-distance 數據證明它是唯一根因，也不應在尚未重跑畫面前宣稱 test10_1 已修復。
- 原始 HTML 未建立獨立 briefs dynamic triangle collider。native 同樣沒有此 collider。因此未把「新增 briefs collider」冒充成原始功能或本次 source-parity 修正。

相關原始碼：
- HTML closeNormalSeam：silk.html 第 39538 行起。
- HTML modalBriefs fittedTriangle/surface：silk.html 第 40047 行起。
- native body sampler：src/geometry.c 第 1114 行起。
- native normal seam helper：src/geometry.c 第 1589 行起。
- native briefs sampler：src/geometry.c 第 1866 行起。

### 14.3 已實作的程式及 regression test

- src/geometry.c：新增 silk_geometry_close_leg_normal_seams()，依既有 SILK_STOCKING_GRID_U、SILK_STOCKING_GRID_V、SILK_STOCKING_GRID_VERTEX_COUNT 推導兩個 chart 的 row/column 索引。此函式在 silk_geometry_compute_mesh_normals(&scene->body) 後執行。
- seam endpoints：以兩端 normal 相加後共同正規化，再寫入 U=0 和 U=U 的兩個 vertices。
- saddle columns：對左右 legs 使用 HTML 相同的 side-specific columns；對 saddleEndRow 之後的 rows 將 normal.x 設為 0，並依 y/z 的 Euclidean norm 正規化。退化的零向量維持零向量。
- tests/geometry_test.c：新增 silk_geometry_test_body_leg_normal_seams()。逐 row 檢查 seam endpoints 三個 normal components 相同；逐一檢查 saddle columns 的 normal.x 為 0，且非零 yz 向量長度為 1。測試已加入 geometry test main。
- 修正不正確的診斷字串跳脫；目前診斷字串使用 C newline escape。
- 增量工作提交：geometry helper 5bd16bd1e2802401e9deb188680a7e9138f25a32；regression test a25406a98421f2358ef476aaac58e2dc71773db7；診斷字串修正的 source commit 261628815a3319bf8a304cb051cfe73216a509e4。
- branch 自動格式化提交：38e1ec812d3a164094dc08e2d572f5b6cb9ddba5；只變更 src/geometry.c 排版，沒有演算法差異。

### 14.4 test10_2 的核驗結果與未修項目

- native 已有 514 rows 的 per-height leg collider（每側 257 rows，每 row 129 radial samples），包含 own／peer collision。clearance 分別為 0.005／0.010；目前 cloth kernel 讀取 collider structured buffer。
- HTML clearPatchFaces() 是另一個步驟，只適用一般 legPatch；每個 quad 取三條 edge midpoint 與兩個 triangle centroids，最多三輪修正，並在 sweep 後再次處理 patch nodes。risePatch() 明確建立 contactFaces=[]，HTML physics() 不對 rise patch 呼叫 clearPatchFaces()。
- native 目前仍沒有 parallel face-interior pass。先前單執行緒 serial pass 已撤回；重新加回會違反目前每粒子 GPU 平行架構與效能方向。若改為每 face thread 直接寫共享頂點，會造成 write race；每粒子 gather 若用同一 snapshot，又不等價於 HTML 在一次 sweep 中立即修改共享頂點的次序。
- 因此本次沒有偽稱 test10_2 已完成，也沒有未經驗證地加入 serial kernel 或不等價的平行近似。後續須以實際 patch topology 建立確定的 gather/Jacobi 更新規則、誤差及收斂測試，才可決定是否加入 production。

### 14.5 文件修正與 LaTeX 驗證

- 完整重寫 docs/TEST10_CONTACT_ANALYSIS.md，依最新分析整理 rest geometry、triangle interpolation、normal seam、briefs collider 邊界、radial collision、face-interior condition、GPU dispatch 與接續診斷資料。
- 文件內行內數學式使用單錢字號 $...$；區塊公式使用獨立行的雙錢字號 $$...$$。程式檢查確認沒有舊式 \(...\) 或 \[...\] delimiter，且 $$ delimiter 數量成對。
- 本次檢查沒有使用外部二手論述；結論指向本專案 silk.html、C、HLSL 及 regression test 原始檔。文件包含對應 GitHub source links。
- docs/TEST10_CONTACT_ANALYSIS.md 更新後 blob：76bd275a2ae771e3a2cafe045b596c6b042bf7d3（250 lines）。
- docs/NAMING_CONVENTIONS.md 未修改：此次新增識別字符合其既有規則，該文件屬命名規範而非描述被改動演算法的技術文件。

### 14.6 CI 與驗證狀態

- Windows UCRT push workflow：run 49439041356（run number 560），https://github.com/einekuhmachtmuh/silk/actions/runs/49439041356；head SHA 為程式碼修改 commit 261628815a3319bf8a304cb051cfe73216a509e4，conclusion success。
- Pull request workflow：run 49439046178（run number 561），https://github.com/einekuhmachtmuh/silk/actions/runs/49439046178；同一程式碼 head SHA，conclusion success。
- Push workflow 的 pinned clang-format 19.1.7／Prettier 3.6.2 安裝、HTML/C/HLSL format verification、UCRT release build/package、shadercheck、各項 native tests、PE import audit、portable artifact upload 與格式化 commit 全部成功。
- PR workflow 的 Windows UCRT release build/package、shadercheck、native tests、PE import audit 與 portable artifact upload 全部成功；PR workflow 按 workflow 條件略過只在 branch push 執行的 formatter installation/formatting commit 步驟。
- artifact：silk-native-windows-ucrt64，ID 16833146375，514,226 bytes，尚未過期。下載入口：https://github.com/einekuhmachtmuh/silk/actions/runs/49439041356/artifacts/16833146375
- 這些 CI 結果證明指定 Windows runner 上的 UCRT build、shader compiler、測試及封裝流程成功。它們不等於使用者目標實體 GPU 上的互動視覺驗收；本次沒有實機重做 test10_1／test10_2，也沒有做 frame-time／throughput benchmark。

### 14.7 本次涉及的檔案與來源

程式碼：
- src/geometry.c
- tests/geometry_test.c

技術文件：
- docs/TEST10_CONTACT_ANALYSIS.md
- docs/LAST_WORK_REPORT.md（本次完整替換更新）

來源：
- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- Current formatted source commit：https://github.com/einekuhmachtmuh/silk/commit/38e1ec812d3a164094dc08e2d572f5b6cb9ddba5
- Original HTML：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- Naming conventions：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md
- Test analysis：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/TEST10_CONTACT_ANALYSIS.md


## 15. 2026-12-15 remote repository recovery verification

### 15.1 檢查結論

- 本次工作開始時 remote branch HEAD 為 `138169542f35147adb91fca04fdc1a3f17337ab7`，commit message：`Merge branch 'native-d3d11-foundation' of https://github.com/einekuhmachtmuh/silk into native-d3d11-foundation`。
- 該 merge commit 的兩個 parents：
  - `cfbf7c4cf0677403679476623de8d850441f0b2d`：`Create test11.png`，本機端分支提交。
  - `660faec7177b1c9c542dc65f65045f5c62cef0fc`：前一次工作完成並記錄本報告的 remote commit。
- 將目前 HEAD 與前次完成 commit 比較：目前 HEAD 僅多一個 `tests/result/test11.png`；其餘 72 個既有檔案的 Git blob SHA 完全相同，沒有檔案被修改、刪除或以舊版本取代。
- 本機 parent `cfbf7c4...` 與前次 remote history 有 13 commits 的歷史分歧，但其 snapshot 與前次版本相比也只有新增 `tests/result/test11.png`。因此本次 merge result 保留了前次 remote 的完整工作內容，並帶入該新增圖片。
- **恢復處理決策：不執行 reset、force-push、revert 或重寫程式檔案。** 目前 remote 的程式碼及文件已等同前次回答完成的狀態；強制退回 `660faec...` 反而會刪除新增的 test11.png，且沒有任何程式碼修復收益。

### 15.2 前次工作成果的 blob 核對

目前 HEAD `138169542...` 與前次 commit `660faec...` 的既有檔案 blob 完全一致，包含：

- `src/geometry.c`：`b862daef052e1dd6b7c20a94100710a0e7d230ff`
- `tests/geometry_test.c`：`4dacab99d2989c46a14c936d9c92724d2e0a3d37`
- `docs/TEST10_CONTACT_ANALYSIS.md`：`76bd275a2ae771e3a2cafe045b596c6b042bf7d3`
- `docs/LAST_WORK_REPORT.md`（本次恢復紀錄寫入前）：`ab7b065a089be0ac2461ba3839212912d8242e0c`
- `docs/NAMING_CONVENTIONS.md`：`39151c985d9222d0b7d24af0a917091797d6956c`
- `silk.html`：`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`，43,937 lines。

其中 `silk.html` 已從目前 remote HEAD 完整取得，長度與前次核對相同；本次無須重新移植或重建它。命名規範未改；test10 技術文件及 LaTeX 修正亦完整保留。

### 15.3 CI

- Merge HEAD `138169542...` 對應 Windows UCRT workflow run `49441138917`，conclusion success。
- pinned formatter、format verification、UCRT build/package、shadercheck、native tests、PE audit、portable artifact upload 及 formatting commit 全部成功。
- 這是與目前 merge HEAD 對應的 CI 證據；它不額外代表實體 GPU 的 test10 視覺驗收已完成。

### 15.4 本次變更與界線

- 本次沒有修改任何 C、HLSL、shader、texture 或 `silk.html`。
- 本次沒有移除 `tests/result/test11.png`，也沒有覆寫使用者新增的測試資料。
- 本次只更新本工作報告，記錄 remote merge ancestry、tree comparison、blob 核對及 CI 結果。
- 因確認 remote tree 已完整保有前次工作，本次不需要從 commit `660faec...` 再複製四個檔案；避免產生沒有必要的 duplicate commits 或 branch rewrite。

來源：
- Current branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- Current merge commit：https://github.com/einekuhmachtmuh/silk/commit/138169542f35147adb91fca04fdc1a3f17337ab7
- Previous verified state：https://github.com/einekuhmachtmuh/silk/commit/660faec7177b1c9c542dc65f65045f5c62cef0fc
- Merge CI：https://github.com/einekuhmachtmuh/silk/actions/runs/49441138917

## 16. 2026-12-15 TEST10_CONTACT_ANALYSIS.md LaTeX 修正與深入擴充

### 16.1 工作前核對

- 工作前重新取得 branch 最新 HEAD：58ede9e1e73d87787f1209d39e2ca3486e2306a3，並重新讀取 docs/LAST_WORK_REPORT.md、docs/NAMING_CONVENTIONS.md、docs/TEST10_CONTACT_ANALYSIS.md。
- 重新取得完整 silk.html（43,937 lines；blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec），並逐段核對 leg grid／normal seam、briefs fitted surface、risePatch／legPatch、clearLegSurface／clearPatchFaces／physics 及 animate 固定步進流程。
- 另核對 native src/geometry.c、src/stitch.c、src/scene.c、src/renderer_draw.c、src/skirt.c、shaders/cloth_cs.hlsl，以及命名規範。沒有修改任何 C、HLSL、shader、texture 或原始 HTML。
- 命名規範維持 C/HLSL snake_case、C/HLSL 自有型別 SilkPascalCase、Allman style；本次只修改 Markdown 文件，沒有新增識別字。

### 16.2 文件修正及擴充

- 完整重寫 docs/TEST10_CONTACT_ANALYSIS.md，將原本約 250 行擴充為更完整的 HTML/native 流程與數學分析。
- 修正原文件中以單獨 $ 行包覆多行分段公式的錯誤；所有行內公式使用單錢字號，所有區塊公式以獨立行的雙錢字號包覆。沒有使用 LaTeX 的圓括號或方括號形式 delimiter。
- 依要求完全避免矩陣與行列式，改用分量有序對、內積、外積、Euclidean norm、有限求和、barycentric weights 及投影算子。
- 擴充內容包括：HTML leg chart 與 seam-normal 建構順序、briefs fitted-triangle 插值、rise／leg patch 分流、stitch graph／representative／copies、own／peer radial collider、face-interior discrete correction、native GPU ping-pong dispatch、CPU skirt solver 與 HTML/native skirt contact data-flow 差異。
- 明確區分程式碼事實、數學推論與仍待實機驗證的視覺根因；沒有把 test10_1、test10_2 或 test10_3 宣稱為已修復。
- 補充 parallel face correction 的 data race、Jacobi snapshot 與 HTML serial mutation 順序差異；未把未驗證的平行近似描述成 source-equivalent。

### 16.3 影響分析

- 本次只改動 docs/TEST10_CONTACT_ANALYSIS.md 與本報告；沒有修改 source、shader、GPU buffer ABI、resource register、dispatch、tests 或 runtime behavior。
- docs/NAMING_CONVENTIONS.md 是命名規範，未因本次演算法敘述擴充而需要改動。
- 文件中的程式位置與數值依據已對照 branch 原始 HTML、C、HLSL；本次沒有引用外部來源。
- 本次未執行 build、shader compile、native tests 或實體 GPU 視覺測試；這是文件工作，不能把既有 CI 結果挪作本次新修改的測試證據。

### 16.4 修改檔案與提交

- docs/TEST10_CONTACT_ANALYSIS.md：完整替換，增加幾何／碰撞／GPU／CPU skirt 流程與數學分析。
- docs/LAST_WORK_REPORT.md：完整保留既有工作紀錄並新增本節。
- 原始 HTML、C、HLSL、tests、textures 與命名規範均未修改。

來源：
- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- TEST10 analysis：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/TEST10_CONTACT_ANALYSIS.md
- LAST WORK REPORT：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/LAST_WORK_REPORT.md
- Original HTML：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- Geometry：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/geometry.c
- Stitch topology：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/stitch.c
- Cloth shader：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl
- Renderer dispatch：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer_draw.c
- Skirt solver：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/skirt.c

## 17. 2026-12-15 TEST10 接觸分析的數學表述與流程核驗修正

### 17.1 工作前檢查與基準

- 工作開始前取得分支 `native-d3d11-foundation` 的最新 HEAD：`8c55a3afae83237c6f449690a6e0fcb86b4e1859`。
- 完整讀取本工作報告、`docs/NAMING_CONVENTIONS.md` 及 `docs/TEST10_CONTACT_ANALYSIS.md`；確認 C/HLSL 命名仍依專案規範，且本次不需改動命名規範。
- 完整取得 `silk.html`（43,937 行，blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`），並核對 HTML 的 leg geometry、normal seam、fitted briefs、rise／leg patch、particle collision、face correction 與固定步進順序。
- 對照 native 的 `src/geometry.c`、`src/stitch.c`、`src/scene.c`、`src/main.c`、`src/renderer_draw.c`、`src/skirt.c` 及 `shaders/cloth_cs.hlsl`。本次沒有修改程式碼。

### 17.2 文件修訂

完整改寫 `docs/TEST10_CONTACT_ANALYSIS.md` 的數學排版規範，並依原始碼補正幾處會改變演算法理解的敘述：

- 三維位置、位移與方向改以三分量有序組表示；二維截面量使用有序對。向量運算以明確的加法、純量乘法、內積、外積、範數、正規化、投影、有限求和與分量函數表達。
- 增補 rest-normal projection 的明確 signed-offset 公式，並分開說明一般 chart path 的 `-0.003` inward tolerance、速度法線分量修正，以及 stitch patch 的零 inward offset 限制與退化法線 fallback。沒有把兩條 shader 分支寫成相同更新式。
- 修正 HTML `clearPatchFaces()` 的 sample 說明：實際取樣為 `a-b`、`a-c`、`a-d` 三個中點，其中 `a-d` 是 quad 對角線；另取 `(a,b,d)`、`(a,c,d)` 兩個三角形重心。補上 sample 位置、只更新 x/z 的投影位移、共享頂點立即寫回的 serial mutation，以及最多三輪修正的關係。
- 將離散 sample 的數學結論改寫為明確的有限取樣限制：有限 sample 全部通過，不足以推出其餘所有 barycentric points 均不穿透；HTML 此處仍是 heuristic，不是 continuous collision guarantee。
- 修正 native skirt contact 資料流：native 並非沒有動態 hull deposit；`silk_skirt_update()` 每個固定步進會沿 drag displacement 取五個位置樣本寫入 `hull_contact`，並以拖曳輸入對 skirt nodes 施力。但這不是 GPU tights 變形粒子的逐粒子 readback。另確認 main loop 先更新 CPU skirt，再於 `silk_renderer_draw()` 內執行 GPU cloth dispatch，因此 skirt step 不消費同一 frame 後續 dispatch 才得到的 GPU cloth positions。
- 更新文件摘要、HTML/native 比較表、test10_2 後續驗證項目及 main-loop source link，使各處結論與上述核驗一致。
- 新增文件第 13 節「數學表述與 Markdown／LaTeX 規則」，明定不使用矩陣與行列式；使用算子、內積、求和、分量有序組／有序對；不得以 Markdown code fence 包住 LaTeX；區塊公式需獨立 delimiter 行，且公式不得與 heading marker 混排。

### 17.3 格式與內容檢查

最終 `docs/TEST10_CONTACT_ANALYSIS.md` 為 529 行。對遠端提交後實際內容重新檢查：

- Markdown code fence 數量：0。
- 區塊公式：29 組；共 58 行獨立的雙錢字號分隔符，數量成對，沒有未閉合區塊。
- 單獨佔一行的單錢字號：0；行內錢字號數量成對。
- 沒有 LaTeX matrix／determinant 環境或 `\\det` 表示式。
- 沒有舊式圓括號／方括號公式 delimiter。
- 沒有把 heading marker 放入區塊公式，也沒有多餘的雙反斜線命令。
- 公式使用一般 Markdown／LaTeX 文字，沒有 codeblock 包裝。

### 17.4 影響分析、限制與提交

- 本次只修改 `docs/TEST10_CONTACT_ANALYSIS.md` 與本工作報告；沒有修改 C、HLSL、HTML、tests、shader、textures、GPU resource／buffer ABI、dispatch 或 runtime behavior。
- 文件本身是源碼分析文件，因此已同步修正與本次理解變動直接相關的 sample geometry、native skirt contact flow、rest-normal projection、摘要及比較表；其他文件沒有依賴這些新結論而必須連動修改的內容。
- `docs/NAMING_CONVENTIONS.md` 只定義命名規則，本次沒有變更原始碼或命名規則，故未修改。
- 本次沒有執行 MinGW UCRT build、shader compile、native tests 或實機 GPU 視覺驗收。文件格式及遠端內容核驗不等於執行測試；test10_1、test10_2、test10_3 仍不能宣稱已通過實機視覺驗收。
- 分析文件提交：`88bcc9dd04f6e35b1cf810165570b9fe4e569c93`。
- 以上文件變更以工作起始 HEAD `8c55a3afae83237c6f449690a6e0fcb86b4e1859` 為基準；該提交與起始 HEAD 比較只涉及 `docs/TEST10_CONTACT_ANALYSIS.md`。

來源：
- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- TEST10 analysis：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/TEST10_CONTACT_ANALYSIS.md
- Original HTML：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- Geometry：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/geometry.c
- Stitch topology：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/stitch.c
- Main-loop order：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/main.c
- Cloth shader：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl
- Renderer dispatch：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer_draw.c
- Skirt solver：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/skirt.c
- Naming conventions：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md

## 18. 2026-12-15 TEST10_CONTACT_ANALYSIS.md 新 LaTeX 規則

### 18.1 工作前基準

- 工作開始時 branch `native-d3d11-foundation` 的 HEAD 為 `ade51b39ec3c2e558dd93f976be6159971da5d59`。
- 先讀取本報告、`docs/NAMING_CONVENTIONS.md` 及整份 `docs/TEST10_CONTACT_ANALYSIS.md`；命名規範 blob 為 `39151c985d9222d0b7d24af0a917091797d6956c`。
- 再次完整取得 `silk.html`（43,937 行、1,935,711 字元；blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`）。本次屬文件數學排版與規範修正，未改動程式碼；原始 HTML 與 native 執行流程仍以同一 branch commit 為準。
- 前一輪文件版本的 Actions run #580（run ID `49449635997`）已完成且 success；該結果只驗證上一個文件提交，不預先代表本次新提交的 CI 結果。

### 18.2 LaTeX 與數學記號修正

- 將全部 29 組區塊公式改為「雙錢字號各自獨立成行，公式內容盡量維持單一原始碼行」。只有 piecewise `cases` 內部保留必要的 LaTeX row-break token；沒有把單一公式任意拆成 Markdown 多行。
- 移除所有文字型正規化運算子寫法。第 2 章改以帽號符號定義單位化向量，非零向量使用 $p/\|p\|$，零向量使用 $(0,0,0)$；brief normal interpolation 改以同一帽號記號表示加權法線的單位化。
- 刪除數學式中不必要的伸縮括號命令，改用一般括號／集合括號，使公式更直接並降低 Markdown／LaTeX 混淆風險。
- 精簡第 2 章重複的向量記號說明；三維向量使用三分量有序組，二維位置／位移使用有序對，保留有限求和與 barycentric weight 的定義。
- 更新第 13 章，明文規定不使用文字型 LaTeX 運算子命令；數學運算以符號表達；區塊公式內容盡量單行；分隔符獨立成行；不使用 code fence 或會與 Markdown heading 衝突的排版。
- 修正前一節工作紀錄中三角形索引 tuple 多出的一個右括號，避免文件紀錄本身造成誤讀。

### 18.3 遠端文件格式核驗

更新後 `docs/TEST10_CONTACT_ANALYSIS.md` 共 507 行。對寫入前候選內容及遠端回讀內容執行以下檢查：

- 區塊公式：29 組；每組公式內容各只有一個原始碼行，雙錢字號分隔符成對。
- 行內公式：單錢字號成對；沒有單獨一行的單錢字號。
- Markdown code fence：0。
- 沒有文字型正規化運算子命令、伸縮括號命令或舊式 inline/display 公式 delimiter。
- 沒有 matrix／determinant 環境或表示式。
- 沒有多餘的雙反斜線命令，也沒有將 Markdown heading 放入區塊公式。
- 第 13 章已包含新規則，並與文件中的實際公式排版一致。

### 18.4 影響分析與限制

- 本次只修改 `docs/TEST10_CONTACT_ANALYSIS.md` 與 `docs/LAST_WORK_REPORT.md`；沒有修改 C、HLSL、HTML、tests、shader、textures、GPU buffer ABI、resource register、dispatch 或 runtime behavior。
- `docs/NAMING_CONVENTIONS.md` 是識別字命名規範，且本次沒有修改任何程式碼或新增識別字，故不需修改。
- 本次沒有重新執行 UCRT build、shader compile、native tests 或實機 GPU 視覺驗收；數學標記格式掃描不能替代渲染器對 LaTeX 的實際視覺確認，也不能作為 runtime 測試證據。
- 本次分析文件提交：`5a391d8d31d3d8a7a40c7e1b1240feb3a3b1e888`。
- 工作報告更新後的提交會觸發 branch workflow；其狀態須以該最終提交對應的 Actions run 為準，不能沿用 run #580 宣稱本次 CI 成功。

來源：
- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- TEST10 analysis：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/TEST10_CONTACT_ANALYSIS.md
- LAST WORK REPORT：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/LAST_WORK_REPORT.md
- Original HTML：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- Naming conventions：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md
- Geometry：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/geometry.c
- Cloth shader：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl

## 19. 2026-12-15 TEST10_CONTACT_ANALYSIS.md 數學記號與 source parity 再檢查

### 19.1 工作前基準與來源核對

- 工作開始時 branch `native-d3d11-foundation` 的 HEAD 為 `c3fd5971c9c1b8cb1be0a1606700a0e773ca249c`；本報告原 blob 為 `ffe9fce4994731b963733fede71bddaade0370de`。
- 重新讀取本報告、`docs/NAMING_CONVENTIONS.md`（blob：`39151c985d9222d0b7d24af0a917091797d6956c`）及完整 `docs/TEST10_CONTACT_ANALYSIS.md`（原 blob：`bc301bc67c187b92b2cfcbda6a9a59d3a3322769`）。
- 重新取得完整 `silk.html`，43,937 行、1,935,711 字元，blob 仍為 `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`；並重新核對 `closeNormalSeam()`、`fittedTriangle()`、`risePatch()`、`legPatch()`、`clearLegSurface()`、`clearPatchFaces()`、`physics()` 及固定步進順序。
- 對照 native `src/geometry.c`、`src/stitch.c`、`src/main.c`、`src/skirt.c`、`src/renderer_draw.c` 與 `shaders/cloth_cs.hlsl`。比較程式碼基準 `8c55a3afae83237c6f449690a6e0fcb86b4e1859` 至本次起始 HEAD 的四個 commits，差異只有 `docs/TEST10_CONTACT_ANALYSIS.md` 與 `docs/LAST_WORK_REPORT.md`；沒有任何 C、HLSL 或其他 runtime source 差異。
- 命名規範仍是 C/HLSL 自有識別字 snake_case、型別 SilkPascalCase，並依 Allman style；本次只有文件修改，未新增識別字。

### 19.2 找到並修正的數學與程式語意問題

- 第 2 章原本只明確定義三維向量的 Euclidean norm，卻在第 5.1 章將二維有序對取範數。補上二維有序對的範數定義，並明確指出三維向量、向量與純量的角色。
- 第 3.2 章原本先定義加權插值法線，再描述 welded 情況下會縮放其 x 分量並重新單位化，但最終位置公式仍沿用未調整法線符號。新增調整後法線 `tilde n(u,v)` 的明確定義，並說明 `s(u,v)`、`e(u,v)` 的來源與意義；最終 briefs rest position 改用調整後法線。
- 第 5.1 章把二維向量 `d` 與純量閾值直接比較，修正為比較其範數 `rho`；將 fallback 條件改寫成 previous-position 向量與目前 radial vector 的內積不大於零，並定義退化方向使用的 `side`。
- 上述修正對照 HTML 實際程式：`clearLegSurface()` 使用 `Math.hypot(dx,dz)` 作為距離，peer fallback 條件為距離小於 `0.0001` 或 previous-position vector 與目前 radial vector 的 dot product 不大於零；若重取樣後距離仍小於 `1e-7`，才使用側別退化方向。HTML `fittedTriangle()` 則先對插值法線 x 分量施加 smoothstep 權重，再 normalize，最後沿調整後法線加入 ease。

### 19.3 LaTeX／Markdown 格式驗證

最終遠端回讀的 `docs/TEST10_CONTACT_ANALYSIS.md` 為 515 行，blob：`77cd0285d323065b858986ebb814b1d4bc161b6c`。自動格式掃描結果：

- 區塊公式 30 組，雙錢字號分隔行 60 行；每個公式本體均為單一原始碼行，分隔符成對且前後留空行。
- 行內公式錢字號成對；沒有獨立成行的單錢字號。
- 沒有舊式圓括號／方括號公式 delimiter、`\operatorname`、`\left`／`\right`、Markdown code fence、matrix／determinant 環境或多餘的雙反斜線命令。
- 沒有將 Markdown heading 放入區塊公式；分段 `cases` 的必要內部 row-break 保持在同一原始碼行。
- 第 13 章的規則沒有改動；目標文件公式及行內記號均按該章重新核驗。

第一次遠端回讀曾抓到文件寫入過程產生的 7 行單錢字號分隔符；該中間狀態沒有被當作完成結果，已在後續提交中逐行恢復成雙錢字號，再重新完整掃描並確認上述最終結果。相關提交依序為 `4a440aecd6dd9723879758b4feb99b312317c8b0`、`54b302bd818741e9be37875e63bd8c9a9a218450`、`1702f36f5a2fb9540fca49a4a961afc3a2c5f136`；最後一個是本次目標文件最終修訂。

### 19.4 影響分析與限制

- 本次只修改 `docs/TEST10_CONTACT_ANALYSIS.md` 及本報告；沒有修改 C、HLSL、HTML、tests、shader、textures、GPU buffer ABI、resource register、dispatch 或 runtime behavior。
- 由於沒有修改程式碼，也沒有改動命名規則，故不需修改 `docs/NAMING_CONVENTIONS.md`。
- 本次沒有執行 UCRT build、shader compile、native tests 或實體 GPU 視覺驗收。格式掃描只驗證 Markdown／LaTeX 原始碼結構，不等於實際 renderer 的公式視覺渲染或 runtime 測試。
- 目標文件來源：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/TEST10_CONTACT_ANALYSIS.md
- 原始 HTML：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- 命名規範：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md


## 20. 2026-12-15 TEST10_CONTACT_ANALYSIS.md 完整閱讀與後續修正依據確認

### 20.1 工作前基準與文件核對

- 專案：`einekuhmachtmuh/silk`；branch：`native-d3d11-foundation`。
- 本次起始 branch HEAD：`0368037a54473c67a2bc08da6a63d0035ba547db`，commit message：`Record TEST10 analysis recheck and notation corrections`。
- 工作前重新讀取本報告；原 blob：`29a00a049dfaf064d325e57e31c50f2fe0993ac5`，共 657 行。
- 完整讀取 `docs/TEST10_CONTACT_ANALYSIS.md`；blob：`77cd0285d323065b858986ebb814b1d4bc161b6c`，共 515 行。內容涵蓋 HTML/native rest geometry、briefs fitted triangle、normal seam、rise／leg patch、stitch topology、own／peer radial collision、face-interior correction、GPU cloth dispatch、CPU skirt solver、數學正確性界線、後續診斷資料及 Markdown／LaTeX 規範。
- 讀取 `docs/NAMING_CONVENTIONS.md`；blob：`39151c985d9222d0b7d24af0a917091797d6956c`，共 355 行。此輪沒有修改程式碼或新增識別字，故不需修改命名規範。
- branch tree 顯示 `silk.html` blob 仍為 `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`；與前次完整取得的原始 HTML 相同。此次直接複核與 TEST10 分析相關的 HTML 區段，而非重新逐行輸出整份 43,937 行 HTML。

### 20.2 TEST10 文件對應的 HTML 流程複核

直接讀取並核對以下原始碼區段：

- `silk.html` 第 39525–39615 行：`grid()` 先依有效 triangle indices 建立幾何、計算法線，再呼叫 `closeNormalSeam()`。該 helper 合併週向兩端 normals，並依 leg side 及 saddle columns 將指定 normals 的 x 分量歸零後正規化。
- `silk.html` 第 40017–40115 行：`modalBriefs.surface()` 的 `fittedTriangle()` 依同一 grid cell diagonal 選取三角形，以 barycentric weights 插值 position／normal；welded 位置再依 smoothstep 權重調整 normal.x，最後沿調整後法線加上 ease。因此 normal seam 差異會影響 briefs rest geometry，不只是 shading。
- `silk.html` 第 42395–42545 行：`beginGrab()` 依 contact height 分流，`contact.y > 2.72` 使用 `risePatch()`，否則使用 `legPatch()`。rise patch 由 anchor 對應的 rise stitch node 沿 adjacency 做 breadth-first traversal，並回傳 `contactFaces: []`；一般 leg patch 則建立 contact quad records。
- `silk.html` 第 43020–43245 行：`clearLegSurface()` 依 collider height rows 與 radial samples 進行 own／peer projection，保留 0.005／0.010 clearance 及 peer entry-side／中心退化 fallback。`clearPatchFaces()` 對一般 leg patch 測試三個 midpoint（其中一個為 quad 對角線中點）及兩個 triangle centroids；修正只改 x/z，最多三輪，並在每輪後再次修正 patch nodes。`physics()` 只在非 rise patch 呼叫 `clearPatchFaces()`，最後同步 rise stitch copies，並把修正後節點位置 deposit 到 `dressHull`。
- 上述流程確認 TEST10 文件對 rise／leg patch 分流、face sample 數目、serial mutation、碰撞順序及「離散 sample 不構成全域 continuous collision guarantee」的描述有相應原始碼依據。

### 20.3 Native 實作與資料流複核

本次讀取目前 branch 的下列程式；各 blob 與 TEST10 文件分析基準的 runtime source 保持一致：

- `src/main.c`：`silk_skirt_update()` 在 `silk_renderer_draw()` 之前呼叫。
- `src/skirt.c`：每個 skirt fixed step 先清空 `hull_contact`，沿 stocking origin 到 drag displacement 以 0、0.25、0.5、0.75、1 五個參數取樣，對高度大於 2.54 的位置 deposit；CPU skirt solver 再執行局部 drag force、三輪 link correction 與 collision-hull projection。
- `src/renderer_draw.c`：cloth dispatch 每個固定 cloth step 執行兩次 half-step；每次讀取 current particle SRV、寫入另一個 particle UAV，dispatch group size 為 64，解除資源綁定後交換 ping-pong index。
- `shaders/cloth_cs.hlsl`：目前有一般 chart 與 stitch representative 兩條 particle-level 更新路徑，並使用 per-height own／peer radial collider；沒有對應 HTML `clearPatchFaces()` 的 face-interior kernel。
- 因此 TEST10 所述 skirt contact 差異成立：HTML 先完成 tights physics，再將已修正 patch-node positions deposit 到 `dressHull`；native 則由 CPU skirt 在 GPU cloth dispatch 前，使用五個拖曳路徑樣本建立 `hull_contact`。兩者不是相同的 contact data-flow。不能直接宣稱 native 已消費當前 GPU tights 的逐粒子變形位置，也不應未經測量就加入整個 GPU particle buffer 的同步 readback。

### 20.4 文件基準與目前 branch 的 source parity

- TEST10 文件標示的程式碼核驗基準為 `8c55a3afae83237c6f449690a6e0fcb86b4e1859`。
- GitHub compare：`8c55a3afae83237c6f449690a6e0fcb86b4e1859` → 本次起始 HEAD `0368037a54473c67a2bc08da6a63d0035ba547db`，共 ahead 8 commits、behind 0。
- 此比較列出的變更檔案只有 `docs/LAST_WORK_REPORT.md`（新增 139 行）及 `docs/TEST10_CONTACT_ANALYSIS.md`（新增 103 行、刪除 65 行）；沒有 C、HLSL、shader、tests、texture 或其他 runtime source 變動。
- 因此 TEST10 文件的程式碼基準與目前 branch 的 runtime source 相同；本次沒有發現需要因後續程式碼變動而修正 TEST10 分析的差異。這不代表文件中的視覺根因假說已獲實機驗證。

### 20.5 後續程式修正必須遵守的分析結論

1. **test10_1（briefs／rise geometry）：**已修正的 leg normal seam parity 是 rest geometry 條件，不是新增 briefs dynamic collider，也不是已證明穿出根因。後續須診斷 nearest briefs triangle、closest point／signed separation、有效 draw indices、active rise nodes、stitch representative／copies、rest/current positions 及 draw/depth 狀態；沒有數據前不擅自改 briefs 尺寸、服裝層級或新增碰撞規則。
2. **test10_2（腿內側／前側）：**native 已有 per-particle own／peer radial collider；尚有的明確結構差異是 HTML 一般 legPatch 的 face-interior correction。先確認實際受影響 triangle 屬於 legPatch 還是 risePatch；HTML 的 `clearPatchFaces()` 不作用於 risePatch，不可把它直接套用到 rise patch。任何平行化須避免多 thread 寫共享 vertex 的 data race，先定義 deterministic gather／reduction 規則，再比較位置誤差、最大 penetration、收斂率及 GPU cost；不得以單一 GPU thread 掃描整個 face list 取代平行 solver。
3. **test10_3（skirt 異常）：**分別追查 simulation nodes、render vertex mapping／weights、collision hull、panel separation、constraint correction、indices 與 dynamic upload 前資料。不得只因畫面有交錯三角形便直接修改 skirt shader 或增加碰撞強度；GPU readback、compact GPU reduction 或其他替代接觸資料流都須先比較效果與 synchronization／效能代價。
4. **證據界線：**CI、WARP、靜態 geometry tests 或 shader compile 不等於實體目標 D3D11 GPU 的相同互動姿勢視覺驗收，也不等於效能 benchmark。未取得相同 pose 的實機資料前，不宣稱 test10_1／10_2／10_3 已修復或效能已提高。
5. **數學與文件格式：**延續 TEST10 第 13 節：不用矩陣／行列式；三維量用分量有序組、二維量用有序對；明確定義向量運算、範數、fallback、barycentric weights；行內公式用單錢字號，區塊公式用獨立行雙錢字號，公式本體盡量單行，不把 LaTeX 放入 code fence，不使用舊式圓括號／方括號 delimiter 或文字型 LaTeX operator 命令。

### 20.6 本次變更與驗證界線

- 本次沒有修改 C、HLSL、HTML、tests、shader、textures、GPU buffer ABI、resource binding、dispatch 或 runtime behavior；也沒有執行 UCRT build、shader compile、native tests、實機 GPU 視覺驗收或效能 benchmark。
- 本次只新增本節並完整替換寫回 `docs/LAST_WORK_REPORT.md`；保留其先前全部工作紀錄。
- `docs/TEST10_CONTACT_ANALYSIS.md` 已完整讀取並作為後續相關程式修正的分析依據；沒有發現需要同步修改該分析文件的 source-code drift。命名規範未改，故不修改 `docs/NAMING_CONVENTIONS.md`。
- 本次起始 branch HEAD：`0368037a54473c67a2bc08da6a63d0035ba547db`。
- `silk.html` blob：`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`。
- `docs/TEST10_CONTACT_ANALYSIS.md` blob：`77cd0285d323065b858986ebb814b1d4bc161b6c`。
- `docs/NAMING_CONVENTIONS.md` blob：`39151c985d9222d0b7d24af0a917091797d6956c`。

來源：
- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- TEST10 analysis：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/TEST10_CONTACT_ANALYSIS.md
- LAST WORK REPORT：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/LAST_WORK_REPORT.md
- Original HTML：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- Naming conventions：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md
- Native geometry：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/geometry.c
- Native stitch topology：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/stitch.c
- Native cloth shader：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl
- Native renderer dispatch：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer_draw.c
- Native skirt solver：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/skirt.c
- Native main loop：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/main.c


## 21. 2026-12-15 TEST10 修正依據沿用與指定 GitHub Actions 工作狀態處理

### 21.1 工作前讀取

- 工作前重新讀取本文件完整內容（原 blob：`3b0e3c14739c1a23198dc5e85de4f071407a017f`，727 行）。
- 重新讀取 `docs/TEST10_CONTACT_ANALYSIS.md` 完整內容（blob：`77cd0285d323065b858986ebb814b1d4bc161b6c`，515 行）。
- 本次 branch 起始 HEAD：`4e194b7bc66f79914efd28ae2afc383a50d1dd13`。
- TEST10 文件仍是後續 test10_1（briefs／rise geometry）、test10_2（particle 與 face-interior contact）、test10_3（skirt contact data-flow）程式修正的必要依據。沿用第 20 節已核實的 HTML/native 流程差異及證據界線；不可把尚待實機驗證的視覺假說寫成已證實根因。

### 21.2 指定 workflow run 撤除要求

- 使用 GitHub API 重新查詢指定 run：`49454285297`。
- 查詢結果：workflow `Windows UCRT64 Make build`，event=`push`，head SHA=`4e194b7bc66f79914efd28ae2afc383a50d1dd13`，status=`completed`，conclusion=`success`。
- 該 run 在本次查詢前已完成，因此不存在仍在執行中的工作可供取消。不能將已完成的 run 描述成已取消，也不會為此重新觸發 workflow。
- 本次可用的 GitHub 工具介面沒有提供 cancel-workflow-run 寫入操作；而 GitHub fetch 介面僅支援 GET，不能藉由它執行取消。故未發送取消請求，亦未修改 workflow 設定。
- 該 workflow 已完成且不會阻塞本次或後續程式分析；後續工作不等待、不依賴該 run 的狀態，也不會因它而停止。
- 狀態來源：https://github.com/einekuhmachtmuh/silk/actions/runs/49454285297

### 21.3 本次變更與驗證界線

- 本次沒有修改 runtime source、shader、tests 或 workflow 設定。
- 僅新增本節至本工作報告，完整保留前 20 節。
- 本次沒有重新執行 build、tests、GPU 視覺驗收或 benchmark。
- 本次起始 branch HEAD：`4e194b7bc66f79914efd28ae2afc383a50d1dd13`。
- TEST10 analysis blob：`77cd0285d323065b858986ebb814b1d4bc161b6c`。

來源：
- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- TEST10 analysis：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/TEST10_CONTACT_ANALYSIS.md
- LAST WORK REPORT：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/LAST_WORK_REPORT.md
- Workflow run：https://github.com/einekuhmachtmuh/silk/actions/runs/49454285297


## 22. 2026-12-15 TEST10 ordinary legPatch face-interior correction 實際移植

### 22.1 工作前依據與完整閱讀

- 本次起始 branch HEAD：385f4e29262b372ce9a1e129270fa61d6e3f69e2。
- 工作前重新讀取本文件全部 760 行，未刪除或改寫既有歷史紀錄。
- 完整讀取 docs/TEST10_CONTACT_ANALYSIS.md（515 行）、docs/NAMING_CONVENTIONS.md（355 行），並重新檢查 docs/PORTING.md。
- 讀取目前 branch 的 silk.html（43,937 行、1,935,711 字元）。排除嵌入式第三方 library 後，對照應用程式的 legPatch()、risePatch()、clearLegSurface()、clearPatchFaces()、physics()、drape.step()、animate() 及 fitted briefs / rest geometry 實作。
- 確認 HTML face correction 只作用於一般 legPatch；risePatch 的 contactFaces 是空集合。HTML 每個 quad 取三個 midpoint（兩條相鄰邊加一條對角線）與兩個 triangle centroid，修正只作用於 x/z，serial in-place 最多三輪，且每輪修正後重做 patch particle collision。
- 確認 native 原本已有 own／peer per-height radial particle collider；本次不重複建立 collider、不改動 briefs rest geometry，也不改 skirt hull 或引入 GPU particle readback。

### 22.2 實際修改

1. shaders/cloth_cs.hlsl
   - 新增 face-sample、quad gather 與 per-particle correction functions。
   - 將 SilkClothCB 原 pad4 slot 改為 uint face_correction_enabled；維持原本 4-byte slot 及後續欄位 offset。
   - 每個 target particle 最多 gather 四個 incident contact quads；四角均須符合一般 patch 的 active weight。
   - 重用既有 peer radial collider 與 HTML 的 face broad-phase 高度／bound margin。
   - 保留 HTML 的五個離散 sample 與 x/z-only correction；每個 particle 對其 sample contributions 作 deterministic arithmetic-mean reduction。
   - correction 後重新執行 own／peer particle projection，並更新水平 velocity。
   - face pass 與原有 integration／stitch branch 分離；不對 rise/stitch patch 啟用。

2. src/renderer.h、src/renderer_draw.c
   - 將原 SilkClothCB.pad4 同 offset 的 32-bit slot改為 face_correction_enabled，不改變 constant-buffer 欄位 offset 或總大小。
   - 抽出單次 ping-pong compute dispatch helper；保留原本兩次 half-step integration。
   - 一般低位 legPatch（contact y 不高於 2.72、stitch patch 未啟用）在 integration 後額外執行三次 face gather dispatch。
   - 沒有新增 GPU→CPU readback 或額外動態資源。

3. tools/shadercheck.c
   - 增加 WARP synthetic regression：驗證一個 active quad 的 face-interior correction 會把粒子推出 peer collider，並驗證 patch 外粒子不被此 pass 改動。
   - 保留原 rise-patch adjacency regression，兩者都在 cloth_cs_main shader compile path 執行。

4. docs/TEST10_CONTACT_ANALYSIS.md、docs/PORTING.md
   - 將「native 缺少 face-interior pass」更新為實際的 per-particle Jacobi gather 實作。
   - 明確記錄它與 HTML serial in-place mutation 的差異、三次固定 dispatch、rise patch 排除條件及尚待實機驗證的項目。
   - 保留 test10_1 的幾何 parity／未證明穿透、test10_3 的 skirt data-flow 差異；本次沒有把兩者誤報為已修復。

### 22.3 數值規則與等價性界線

- 每次 dispatch 內，所有 face sample 都讀取同一個 source-particle snapshot；每個 thread 只寫一個 destination particle，避免 shared-vertex UAV write race。
- 對 target particle 收集所有涉及且成功投影 sample 的 x/z displacement，以算術平均合併；這是明確定義的 parallel Jacobi approximation，不是 HTML serial mutation 的逐步等價。
- renderer 固定執行三輪，沒有 GPU global reduction 來做 HTML 的全域 touched 判斷或 early exit。
- 離散 sample 依然不構成 continuous collision detection 或整個 triangle interior 的非穿透證明。
- 三次額外 dispatch 的實際 GPU cost 尚未量測；因此不宣稱 frame time 或整體效能已改善。

### 22.4 驗證狀態與限制

- 本次 source commit：8eea1027cac6957ddc0c9e6137e5c4527ddb77f0。該 commit 已更新 HLSL、C renderer 及 WARP regression source；本節另同步修正 HLSL constant-buffer flag 並更新分析文件。
- Windows UCRT64 workflow run 49456452477 已通過完整 build/package；log 明確顯示 cloth_cs_main HLSL compile、rise-patch WARP regression 與 leg-patch face-contact WARP regression 均成功。該 regression 也斷言 patch 外粒子與另一條 leg 的對應粒子不變。
- 本工作環境無法連線 clone GitHub repository，且不是 Windows MSYS2 UCRT64；因此未在本機執行 scripts/build.sh release、clang-format、實體 GPU 測試或 benchmark。
- 尚未進行同一實機 pose 的 test10_2 視覺驗收，也未證明最大 penetration、position error 或額外 GPU cost 的改善幅度。
- test10_1、test10_3 的根因與視覺結果仍依 TEST10 文件所列資料待驗；本次沒有改動相關 geometry、skirt solver 或 skirt shader。

來源：
- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- TEST10 analysis：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/TEST10_CONTACT_ANALYSIS.md
- Original HTML：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- Shader：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl
- Renderer dispatch：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer_draw.c
- Shader WARP tests：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tools/shadercheck.c
- Porting notes：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/PORTING.md


### 22.5 CI 回饋與跨 leg 防護補正

- workflow run 49456081687（source commit 8eea1027cac6957ddc0c9e6137e5c4527ddb77f0）已完成但結果為 failure。Logs 顯示 UCRT64 C compilation／link、PE DLL import audit、HTML／C／HLSL formatter 與 source style checks 均通過；shadercheck 在 cloth_cs_main 編譯時因 HLSL constant buffer 尚宣告 pad4，沒有 face_correction_enabled 而失敗。
- 已在後續 commit c9f69c4c451366f8b3cfe4ffac00921afbf71a0d 將 HLSL pad4 同 offset slot 改為 uint face_correction_enabled，與 C SilkClothCB 同步；此修正發生於第一次 CI 失敗之後，不能把第一次 run 說成成功。
- 隨後檢查 WARP 測試資料與 shader ownership，發現 gather 必須要求 owner_leg 等於 drag_index / grid_stride，否則兩條 leg chart 可能都被視為 active patch。現已補上 anchor-leg guard，並改成檢查對側 leg 對應 particle 不變。
- 對應修正 commit `3ff2199782b56ca71a2585872be1611fe20e34d4` 的 run `49456452477` 已 completed/success；CI 格式化步驟、UCRT64 build/package、HLSL compile、兩項 WARP tests 與 artifact upload 均成功。隨後的 formatting-only commit 為 `d170c540dd8a39fcb8d076ac1a4ec0024ceac41c`。

來源：https://github.com/einekuhmachtmuh/silk/actions/runs/49456081687


### 22.6 Windows UCRT64 CI 最終驗證

- Workflow run：https://github.com/einekuhmachtmuh/silk/actions/runs/49456452477；event=`push`，測試時的 source HEAD=`3ff2199782b56ca71a2585872be1611fe20e34d4`，結果 `completed / success`。
- `Format and verify source style` 通過；Windows runner 使用 pinned clang-format 19.1.7，HTML formatter／JavaScript syntax check、Allman source formatting、`clang-format --dry-run --Werror`、shell syntax 與 `git diff --check` 均成功。
- `Build and package` 成功：MinGW UCRT64 C 編譯及連結完成，PE DLL audit 顯示 `No MinGW/MSYS2 runtime DLL imports detected.`。
- HLSL `cloth_cs_main / cs_5_0` compile 成功（114,428 bytes）；`Rise-patch WARP regression OK`；`Leg-patch face-contact WARP regression OK`。後者的 assertions 包含 active target correction、patch 外粒子不變及另一條 leg 的對應粒子不變。
- portable artifact `silk-native-windows-ucrt64` 上傳成功，artifact ID=`16841085314`，ZIP size=`515485` bytes；下載頁：https://github.com/einekuhmachtmuh/silk/actions/runs/49456452477/artifacts/16841085314。
- workflow 在測試後透過 `Apply Allman formatting to source files [skip ci]` 建立 formatting-only commit `d170c540dd8a39fcb8d076ac1a4ec0024ceac41c`，對 `shaders/cloth_cs.hlsl`、`src/renderer_draw.c`、`tools/shadercheck.c` 套用格式化；該 diff 僅有 whitespace／line-wrap 變動。CI 中先執行 formatter，再執行 build／WARP，因此 build 和測試使用的工作樹已是格式化後內容。
- `d170c540...` 是本次最終程式碼 branch HEAD；後續只修改 docs 與本報告。沒有在本地 Windows 實機執行，亦沒有實際 GPU visual acceptance 或 benchmark；WARP 是軟體測試，不能替代實體 GPU。
- 第一次 run `49456081687` 的失敗仍如實保留：當時 shader cbuffer 尚未把 `pad4` 改名為 `face_correction_enabled`，HLSL 因 undeclared identifier 失敗；後續修正已通過上述 run，不能把第一次 run 改寫成成功。

CI 與 artifact 來源：
- Workflow：https://github.com/einekuhmachtmuh/silk/actions/runs/49456452477
- First failed workflow：https://github.com/einekuhmachtmuh/silk/actions/runs/49456081687
- Formatting commit：https://github.com/einekuhmachtmuh/silk/commit/d170c540dd8a39fcb8d076ac1a4ec0024ceac41c
- Artifact：https://github.com/einekuhmachtmuh/silk/actions/runs/49456452477/artifacts/16841085314
