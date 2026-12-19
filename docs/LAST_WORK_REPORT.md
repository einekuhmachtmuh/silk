# Latest Work Report — 2026-12-19

Repository：einekuhmachtmuh/silk  
Branch：native-d3d11-dev  
工作範圍：重新驗證 skirt waist cut edge／waistband 幾何、前次 foldDepth 與 draw-order 修正的有效性，檢查 silk.html 原始實作及現有 seam regression。

## 0. 結論

- **穿出／露出問題仍未解決。**依使用者回報，最新 Debug／Release 畫面與前次完全相同；本次未收到新圖與新 log，因此沿用「兩處黑色細縫／短片仍存在」作為驗收狀態，不把它們當成本次直接檢視的影像證據。
- 前次 foldDepth normalization 是正確的 HTML source port，但對腰部 cut edge 沒有作用：在裙面頂列 (v=1)，HTML 的 `pleating(1)=0)、`drop=0`，因此該項修正不能消除 waist seam 穿出。
- 前次 renderer order 改成 skirt → hem-facing → waistband，方向上符合 HTML opaque material 建立／排序順序；但使用者回報畫面完全相同，故它不是已證實的問題修正。保留此 parity 修正不等於宣稱它解決穿出。
- 上次的 577 點／576 線測試有明顯證明力缺口：waistband row 0 本來就是直接複製 skirt row 36，逐點相等及線向量相等主要是在驗證複製流程，並非獨立驗證兩個幾何是否穿插。其 clearance assertion 取樣的是同一個離散 collision hull，而不是逐一檢查原始 briefs／hosiery triangles；不能據此證明裙面位於實際絲襪外側。
- silk.html 不是可以排除的可能性。原始 HTML 與 native 都使用離散 radial collision hull／liner approximation；即使 waistband 與 skirt cut edge 完全共座標，collision support 的取樣／插值仍可能低估局部真實三角面。需要把裙邊線段與原始 hosiery／briefs triangle sections 作獨立幾何比較，才能定位是否為 HTML 原始模型的近似誤差，或 native port 的差異。
- 本次**沒有提交猜測性的幾何位移或加厚修正**。在沒有實際 triangle intersection／clearance 證據及可執行 regression 的情況下，任意增加 seam offset 可能只把裙腰推離身體、改變 HTML 預設版型，或掩蓋真正的錯誤位置，並不符合本專案的 source-parity 要求。

## 1. 圖學與原始碼核對

### 1.1 實際幾何對應

- skirt outer surface：`SilkSkirtRestGeometry.render_mesh`，576 columns × 36 rows；腰部 cut edge 是 row 36。
- waistband：`SilkSkirtRestGeometry.waistband_mesh`，576 columns × 16 rows；與 skirt 相接的是 row 0。
- C builder `silk_skirt_build_waistband_mesh()` 以 `render_mesh->vertex_count - SILK_SKIRT_RENDER_STRIDE + column` 取得 row 36，row 0 直接複製 position。
- silk.html 的 `waistband` grid callback 同樣從 `skirt.geometry.attributes.position` 取最後一列；row 0 直接回傳該位置。因此，接口點座標相等是設計本身，不足以證明 skirt 對 hosiery 的 clearance。

### 1.2 foldDepth 與 seam 的數學關係

HTML 的 `fittedPleat(u,v)` 在 (v=1) 時：
- `pleating(v)=0`，故 fold phase 不再扭曲；
- `drop=1-v=0`，故 arc、panel sag、fold-depth height correction 均不再影響 y；
- `lip=0`、`separation=0`；
- `waistFit(y)=1`，頂列半徑由 `fittedWaistRadius(y,nx,nz)+seamThickness` 決定。

故 foldDepth 正規化正確與否，不會改變 waist cut edge 的位置。前次修正應保留為下方 pleat 的 HTML parity 修正，但不得再列為 seam fix。

### 1.3 Waistband 逐列公式

C 的 `silk_skirt_build_waistband_mesh()` 與 HTML waistband callback 對應相同資料流：
1. 從 skirt row 36 取 source position；
2. 以 radial direction 求 `nx,nz`；
3. 由 `waistbandTop` 算 band top；
4. 以 `fittedWaistRadius` 求 source 下方與當前高度的支撐半徑；
5. 依 `continued`、`seam_start`、`along_seam` 混合 cut continuation 與 fitted support；
6. 加入 waistband ease、seam thickness、turn offset 及 inside drop。

目前讀到的 C 公式與 HTML 對應式在結構上相符；尚未完成所有 577 columns × 17 rows 的獨立數值 differential test，因此不能宣稱逐列逐點已證明完全等價。

## 2. 前次修正的有效性判定

| 前次項目 | 圖學判定 | 對本問題的結論 |
|---|---|---|
| foldDepth normalization | 數學正確，符合 HTML | 不影響 (v=1) waist edge，不能修復本問題 |
| renderer draw order | skirt → hem-facing → waistband 符合 HTML opaque order 的意圖 | 使用者回報畫面未變，非已證實根因 |
| 577 seam points equality | waistband row 0 直接複製 skirt row 36 | 屬於 owner/copy invariant，不是獨立的 non-intersection proof |
| 576 seam segment equality | 兩側端點均由相同複製來源取得 | 只能證明共享邊，不證明線段相對 hosiery 的 clearance |
| collision-hull clearance | 對同一離散 hull 取樣 | 不能取代原始 hosiery／briefs triangles 的直接檢查 |

## 3. 下一個必要的獨立幾何驗證

在改動 seam positions 前，應新增獨立 reference test，而不是再測 waistband 對 skirt 的複製相等：

1. 對 skirt row 36 的每一點，依其 (y)、radial direction，直接切取兩側 `scene.stockings[]` 及 `scene.briefs` 的原始 triangles，求與該 radial ray 相交的最大半徑。
2. 比較 skirt seam radius 與實際 triangle support radius，記錄每個 column 的最小 clearance、最大穿透量及對應 mesh／triangle index。
3. 對 576 條 seam segments 取內插樣本；不可只檢查端點，因為 render surface 是 triangle mesh，segment／adjacent face 可能在端點之間低於實際支撐面。
4. 另作 HTML-vs-C differential sampling：相同 (u,v) 下比較 skirt positions、waist support、waistband rows；將 HTML 函式值與 native C 值分項記錄，區分 source 原有的 hull approximation 與 native port drift。
5. 若直接 triangle test 證明 hull interpolation 低估，才依測得的最大誤差修正 hull sampling／conservative margin；若只有特定 triangle 或局部高度失敗，則只修該幾何／取樣，不應全域加大 waistband。

## 4. silk.html 的可能性

不能排除原始 HTML 的 collision hull approximation。HTML `dressHull` 將 briefs／hosiery triangle sections rasterize 到 144 × 128 polar grid，再以 bilinear interpolation 提供 skirt support；這不是 exact triangle collision。native `silk_skirt_build_collision_hull()` 也採相同類型的離散 polar hull。故即使 C 完全照抄 HTML，兩者仍可能保留相同的局部低估或三角面交錯；source parity 本身不等於幾何無穿透。

此外，HTML 的 `skirt`、`hemFacing`、`waistband` 均有各自的 material／side／depth 行為；native 目前只顯示 opaque static rest meshes，不能以這個 diagnostic renderer 判定正式 transparent hosiery 的最終遮蔽結果。這是渲染驗收限制，不代表可忽略幾何交錯。

## 5. 本次修改與驗證狀態

- 本次已重新核對 `docs/WORK_PROMPT.txt`、前次報告、工作狀態、人工 logs、`docs/SILK_REF.md`、`src/skirt.c`、`src/renderer.c`、`tests/math_test.c` 及 `silk.html` 的相關 skirt／waistband 區段。
- 使用者回報本次 Debug／Release 編譯成功且 PE audit 成功，並指定新畫面與上次完全相同；新 log／圖片未上傳。本分支現有 `tests/compile.log` 與 `tests/debug.log` 仍是前次 source 的人工紀錄，不能拿來聲稱本次新增或修改程式已受測。
- 本次沒有修改 C/HLSL 幾何程式，也沒有新增可執行 regression；原因是現有 seam regression 的證明對象不充分，而本工作環境無法執行目標 UCRT64／D3D11 build。沒有證據支持任何特定幾何位移量。
- 未執行新的 HTML browser render、triangle-level numerical test、Debug／Release runtime capture 或 GPU raster comparison。
- **狀態：未修復。**不把前次 draw-order parity 或 foldDepth source-port correction 改稱成功修復。

## 6. 恢復資訊

- Branch：`native-d3d11-dev`
- 主要幾何：`src/skirt.c` — `silk_skirt_sample_fitted_pleat_internal`、`silk_skirt_build_waistband_mesh`、`silk_skirt_build_collision_hull`
- Renderer：`src/renderer.c` — static diagnostic upload order：skirt → hem-facing → waistband
- 現有測試：`tests/math_test.c` — `silk_test_scene_geometry_owner` 的 seam copy／collision-hull checks
- HTML 參考：`silk.html` — `dressHull`、`waistSupport`、`fittedWaistRadius`、`fittedPleat`、`waistband`
- 問題狀態：仍有相同兩處黑色細縫／短片（依使用者回報）；等待 triangle-level independent clearance test 後才可決定幾何修正。
