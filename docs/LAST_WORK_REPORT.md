# Latest Work Report — 2026-12-18

Repository：einekuhmachtmuh/silk  
Branch：native-d3d11-dev  
工作範圍：覆核 foldDepth 修正、逐點逐線檢查 skirt／waistband cut edge、核對 silk.html 的幾何與 opaque draw order，並修正 native diagnostic submission order、補 seam regression。

## 0. 結果摘要

- debug10／release10 仍顯示兩處細黑縫。兩個位置都在 skirt 上端附近；目前只能確認是 rest-mesh opaque pass 可見的黑色表面，不足以單憑畫面證明一定是褲襪 mesh 穿出。
- 上一輪 foldDepth normalization 在數學上正確，符合 HTML；但它不是這兩處縫隙的充分解釋。當裙面參數 (v=1) 時，`pleating(1)=0`、`drop=0`、`separation=0`，所以 foldDepth 對最上列 cut edge 沒有影響。上一輪 regression 只測 v=0 的兩個 landmark，不能驗收腰部接口。
- 程式中的實際接口是 `SilkSkirtRestGeometry.render_mesh` 的 row 36 與 `waistband_mesh` 的 row 0。C builder 直接複製每個 row-36 position 到 waistband row 0；HTML 的 waistband callback 也在 row 0 直接回傳 outer skirt position。因此，目前沒有證據顯示兩側 cut-edge coordinates 不一致。
- 找到一項真正的 native／HTML rendering-order 差異：native diagnostic renderer 原先是 skirt → waistband → hem-facing；HTML opaque material creation／material-id sorting 的順序是 skirt → hem-facing → waistband。因三者採 opaque、depth-write，且 depth function 是 LESS_EQUAL，順序會影響共面 cut-edge 像素的最後寫入者。
- 已將 native diagnostic submission 改為 skirt → hem-facing → waistband，並新增逐點、逐線與 seam-support regression。**目前沒有目標 Windows／UCRT64 build 或修改後實機測試，因此這次排序修正尚未證明會消除兩處縫隙。**

## 1. 依規格讀取與最新證據

已依 `docs/WORK_PROMPT.txt` 的指定順序讀取 WORK_PROMPT、LAST_WORK_REPORT、WORK_STATUS、tests/debug.log、tests/compile.log，再讀取本次相關的 IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF、src/skirt.c、src/renderer.c、src/scene.c、tests/math_test.c 及 silk.html。

### 最新人工 build／runtime logs（涵蓋本次修改之前）

- `tests/compile.log`：Debug 與 Release 各記錄 2,705,143 assertions PASS；涵蓋 fitted-pleat foldDepth normalization regression、UCRT64 Debug／Release build、D3DCompile SM5.0 VS／PS CSO、package 與 PE import audit。正式 app 無 D3DCompiler／MSYS2／MinGW runtime DLL imports，checker 不進 package。
- `tests/debug.log`：D3D11 Feature Level 11_1、4,774 frames、兩項 CPU metrics、正常 renderer／CPU scene shutdown。`renderer.static_geometry` mean 16.4862 ms 包含 draw submission／Present，不是 GPU time、完整 frame time 或 FPS。
- 上述 logs 是 branch 上最新的人工測試結果，依 WORK_PROMPT 完全採信；但它們早於本報告新增的 renderer draw-order 修改與 seam regression，不可延伸成目前 source 的 PASS。

### 最新圖片

- `tests/test_scene_debug10.png`，blob SHA：`1f6af277c08f113f76710dee4e03009be3c7df63`。
- `tests/test_scene_release10.png`，blob SHA：`beaf3de7d84e8c9661d3bdd15afeec1a73feebc6`。
- 兩張都是 white-background opaque rest-mesh diagnostic output；兩處黑色細縫在 Debug／Release 均可見。圖片只能證明該視角下有黑色表面可見，不能僅憑影像辨識它是 hosiery、hem-facing 或 raster edge artifact。

## 2. 上一輪 foldDepth 修正的圖學驗證

HTML 定義：

`foldDepth(phase) = (sampleCurve(folds, foldSlopes, phase, 2) + 0.109) / 0.144`

native `silk_skirt_fold_depth()` 現在採用相同正規化，並將結果用在 fitted-pleat 的高度與徑向層位置；這是正確的 source port，應保留，不應因為畫面仍有縫隙就回退。

但這項修正與腰部 cut edge 的關係有限：

- `pleating(1)=0)，所以 top row 的 fold phase warp amount 為零。
- `drop=1-v=0)，高度修正項為零。
- `lip=0)，separation 被夾到零。
- 因此 top row 的 y 與 radius 不依賴 foldDepth。

上一輪新 test `silk_test_skirt_fold_depth_normalization()` 只以兩個 landmark、v=0 驗證高度與半徑，無法檢查 waistband 邊界，也不能作為縫隙修復的視覺證據。最新人工 compile.log 證明這項數學 regression 通過，但不證明穿出問題已解決。

## 3. 接口逐點、逐線比對

### 實際幾何名稱

使用者所稱的「腰帶／裙子接口」在本 branch 對應：

- outer skirt：`SilkSkirtRestGeometry.render_mesh`，576 columns × 36 rows。
- waistband：`SilkSkirtRestGeometry.waistband_mesh`，576 columns × 16 rows。
- shared cut edge：outer `render_mesh` row 36 與 `waistband_mesh` row 0。

在 `silk_skirt_build_waistband_mesh()` 中，row 0 的 source index 是 outer render mesh 最後一列同 column，並直接複製 position；不是再次執行一條近似曲線。HTML 對應的 waistband grid callback 在 row 0 亦直接回傳 outer skirt 的位置。故接縫點的 construction 本身已是共享座標。

### 新增 regression

`silk_test_scene_geometry_owner()` 現新增以下逐項驗證：

1. 逐點比較 577 個 waistband row-0 vertices 與 outer skirt row-36 vertices 的 x/y/z，要求 float 值完全相同。
2. 逐線比較 576 條相鄰 seam segments 的方向向量，要求每段的 dx/dy/dz 完全相同。
3. 對每個 cut-edge point 取樣 collision-support radius，檢查 radial seam allowance 不低於 `SILK_SKIRT_SEAM_THICKNESS - 0.001`（另留 1e-5 numerical tolerance）。

第三項是對 native collision-hull sample 的幾何 invariant，不等同於逐個實際 stocking triangle 的精確 triangle-intersection，也不能取代 GPU screenshot。

## 4. Native／HTML draw-order discrepancy 與修正

檢查依據：

- `src/renderer.c` 的 debug mesh 原順序：index 8 outer skirt、index 9 waistband、index 10 hem-facing。
- Renderer 的 depth state：depth write enabled，`D3D11_COMPARISON_LESS_EQUAL`。
- `silk.html` 建立／加入順序：skirt → hemFacing → waistband；opaque sorter 以 renderOrder 後的 material.id 排序，相關 material 按此順序建立。

已修改 `src/renderer.c`：

- index 8 保持 outer skirt。
- index 9 改為 hem-facing。
- index 10 改為 waistband。
- 對應調整 tints，讓 mesh 與顏色仍一一匹配。

這是一項可驗證的 source-order parity 修正，能使共享 cut edge 的 waistband 在 diagnostic pass 最後提交；但目前不能斷言它就是兩處黑縫的根因。若黑色表面在遠離 cut edge 的裙面內部，仍可能是 collision-hull approximation、underlying geometry intersection 或其他 mesh overlap，而不是 draw order。

## 5. 遞迴影響檢查

- 修改範圍僅限 renderer debug mesh upload order／tint association；不改變 mesh positions、indices、vertex layouts、D3D buffers、ownership、lifetime、scene aggregation、camera、input、simulation 或 collision hull。
- Mesh count 仍是 11；GPU upload／destroy loop 仍按 0…10 遍歷，resource creation／cleanup 數量不變。
- `silk_renderer_pick_surface()` 在 `src/renderer_pick.c` 直接依序讀取 scene 的 skirt、waistband、hem-facing owners，沒有讀取 renderer debug mesh array；因此本次 array reordering 不改變 picker surface identity、tie handling 或 nearest-hit semantics。
- 調整後的順序只影響 static opaque diagnostic rendering；不代表正式透明 hosiery renderer 或最終 material pass 的排序已完成。
- 測試範圍只新增 scene geometry test assertions；沒有改變 public API 或 production state.
- 文件同步：IMPLEMENT_DETAIL 說明 geometry cut-edge ownership 與 opaque draw order；IMPLEMENT_PLAN／WORK_STATUS 更新最新 logs、images 與待驗證狀態；本報告完整覆寫。

## 6. 未執行項目與下一步驗收

目前工作環境沒有可用的 Windows／MinGW UCRT64／D3D11 runtime，也沒有本地 clone，因此本輪未執行 build、math_test 或 GPU rasterization；不得把 branch 上的前一輪人工 logs 說成本次修改已通過。

請在目標主機執行：

1. `./scripts/build.sh debug`，確認全部 tests PASS，並以同一 static scene、同一相機構圖擷取 `tests/test_scene_debug11.png`。
2. `./scripts/build.sh release`，確認全部 tests PASS，並以同一 static scene、同一相機構圖擷取 `tests/test_scene_release11.png`。
3. 圖片保持原始 PNG，不要事後加圈或合成。確認兩處細縫是否消失；若仍在，再依縫隙位置擷取單一高倍率局部圖，才能區分 seam raster artifact 與 skirt／hosiery surface intersection。

在上述兩種 build 與兩張新圖確認以前，裙面問題狀態維持 **未解決／待實機驗證**；不開始下一階段 skirt／interaction 功能。
