# 本次工作報告：恢復並完成 test10 zero-normal 幾何修正紀錄（2026-12-16）

## 基準與恢復狀態

- Repository：`einekuhmachtmuh/silk`
- Branch：`native-d3d11-foundation`
- 恢復時程：2026-12-16 23:50（Asia/Taipei）附近
- 恢復時 branch HEAD：`de4a7cd30a380b1875866723030b4cf49927c563`
- 恢復前的 `LAST_WORK_REPORT.md` 仍記錄「PNG binary 不可讀、未修復」；該紀錄已過時。
- 本次已重新讀取三張 PNG、逐一檢查中斷後 commit diff、核對 HTML／C 幾何流程、檢視 UCRT64 CI log，並更新 `docs/IMPLEMENT_DETAIL.md`。

## 最近一小時的 commit 恢復結果

以下四個 commit 位於原先 `d456d0f4ed8eec201ac042e2529c8f3ba8b47ea1` 之後，依序構成已完成的程式修正：

1. `fd2c3dfa74cce2df7b59afd055cfc89fa5daa070`（23:30:27）：修正 `silk_geometry_normalize_vec3()` 的零向量語意。
2. `1ab95df51847b6dbb270fe1757cad77b3ce2be06`（23:30:49）：新增 `silk_geometry_test_body_unreferenced_medial_normals()` regression。
3. `ddd4d9e16ffe449bf10ab2cc9323364a880436e1`（23:32:07）：把 test10 zero-normal 根因與修正寫入 `IMPLEMENT_DETAIL.md`。
4. `de4a7cd30a380b1875866723030b4cf49927c563`（23:32:48）：將 `silk_geometry_normalize_vec3_or_zero()` 的非零長度判斷門檻改為 `q > 0`，使它不再把小於等於 `1e-12` 的非零向量當作零。

四個 commit 的實際 diff 已核對，並由 `compare_commits` 確認該段歷史總計修改 `docs/IMPLEMENT_DETAIL.md`、`src/geometry.c`、`tests/geometry_test.c` 三個檔案。此後本次工作只補全文件，沒有再次改動 C/HLSL。

## 圖片恢復與症狀確認

以 GitHub Contents API 的 base64 encoding 取得並解碼三張 PNG：

- `test10_1.png`：blob `066e390b56d4d124e2a0c712b17abdcf6bbfcd17`
- `test10_2.png`：blob `f402f6f4afccb8b8fcf51d68ca1cdc67ed316200`
- `test10_3.png`：blob `38a27b3e87d77d41396179fab2ff94bd536acef8`

實際影像確認兩類症狀：後側 briefs／stocking 邊界有局部內褲露出；兩腿中央接合區兩側亦可見皮膚露出。這些圖是修正前既有測試結果；本次沒有把它們誤當成修正後 screenshot。

## 幾何根因：逐函式與數值核對

### A. Skin normal 的來源

1. HTML `BufferGeometry.computeVertexNormals()` 先把 indexed triangle 的 face cross product 累加到頂點，再遍歷整個 normal attribute 執行 `normalizeNormals()`。
2. `normalizeNormals()` 對每個 vertex 呼叫 Three.js `Vector3.normalize()`。原始打包程式碼的實際實作以 `length() || 1` 作為除數；因此零向量除以 1 後仍為 `(0,0,0)`。
3. HTML `grid()` 對 medial saddle 區域排除部分 triangles。被排除區內未被任何 indexed triangle 引用的 vertices 仍保留在 vertex buffer，其累積 normal 為零。
4. Native `silk_geometry_compute_mesh_normals()` 也只從 indexed triangles 累加 face normal，但舊 `silk_geometry_normalize_vec3()` 在 `q <= 1e-12` 時將 zero normal 改成 `(0,0,1)`。這與 HTML 不等價。

### B. Briefs fitted surface 的幾何差異

HTML `modalBriefs.surface()` 使用 `fittedTriangle()` 對 skin chart 取樣；native `silk_geometry_sample_brief_surface()` 使用 `silk_geometry_sample_mesh_triangle()`。兩側的 triangle selection、barycentric weights、position／normal interpolation、welded centerline attenuation 與 ease offset 公式有對應。

關鍵是這個 fitted sampling **不依賴 index buffer 是否引用所選 triangle**；它會直接讀取 chart vertex position/normal。因此未被 skin draw topology 引用的 medial vertices，仍可能影響 briefs fitted surface。

若 interpolation 得到 zero normal：

- HTML：normalize 後仍為零，ease 不會造成沿 normal 的幾何位移。
- 舊 Native：zero normal 被改成 +Z。
- 當代表性 `ease = 0.009 m`，舊 Native 額外位移為 `(0,0,0.009 m)`，與 HTML 相差 **9 mm**。

此 9 mm 是該條件下由程式公式直接算出的差值，不宣稱三張修正前截圖每一個像素均可用 9 mm 解釋。

### C. Stocking support 的另一條 zero-normal 路徑

HTML `tightsSupport()`／native `silk_geometry_sample_tights_support()` 以 finite-difference tangents 的 cross product 產生 surface normal。當 cross product 為零且 `anterior = 0`：

- HTML 保留 zero normal。
- 舊 Native 轉成 +Z，然後施加 `0.004 + 0.019·overBrief` m 的 normal offset。
- 因 `overBrief` 位於 0…1，條件式額外位移為 **4–23 mm**。

當 `anterior > 0` 時，兩側後續都會把 normal 向 +Z 混合，因此必須使用完整 blending 公式比較，不能把 4–23 mm 套用到所有位置。

此外 `silk_geometry_sample_saddle_section()`、`silk_geometry_build_brief_binding()` 也共用幾何 normalizer；所以應修正共用正規化語意，而非只在單一表面加入補償 offset。

### D. 實際程式修正

- `silk_geometry_normalize_vec3()`：改為只有 `q > 0` 時才除以長度；`q = 0` 時保持原零向量，不再 fallback 成 +Z。
- `silk_geometry_normalize_vec3_or_zero()`：最新 commit 將門檻由 `q > 1e-12` 改為 `q > 0`；精確零向量仍設定為零，非零向量改為正規化。此 helper 用於 stocking `rest_wale` 等材質方向屬性，不直接移動 skin、stocking 或 briefs vertices；它是相鄰的一致性修正，不應和主要 9 mm fitted-surface 根因混為一談。
- 沒有改動 skin／stocking／brief 的網格拓樸、ease、offset 常數或材質；沒有用加厚絲襪、位移頂點或擴大遮罩掩蓋症狀。

注意：兩個 C helper 仍使用 float 的 `sqrtf(x*x + y*y + z*z)` 計算長度。對本次證實的 exact-zero fallback 差異已足夠；本次沒有證據顯示 subnormal／underflow 是 test10 畫面穿出的成因，也沒有宣稱所有浮點運算順序已與 JS double 完全等價。

## Regression test

新增的 `silk_geometry_test_body_unreferenced_medial_normals()`：

1. 對兩腿 medial exclusion 內部選擇代表頂點：row 116；左 chart column 96、右 chart column 32。
2. 掃描 body index buffer，確認該頂點沒有被任何 rendered triangle 引用。
3. 確認 normal 的 x/y/z 三個分量都保持零。
4. 舊版 +Z fallback 會令此測試失敗。

這個 regression 鎖定了本次找到的來源條件，但它不是完整的 triangle intersection 測試，也不取代修正後 GPU screenshot。

## UCRT64 build／CI 驗證

GitHub Actions run [#49834062934](https://github.com/einekuhmachtmuh/silk/actions/runs/49834062934)：

- Workflow：Windows UCRT64 Make build
- Run number：824
- Head SHA：`de4a7cd30a380b1875866723030b4cf49927c563`
- Status／conclusion：completed／success
- 實際執行 `bash scripts/build.sh release`。
- 完成格式檢查、Release build/package、incremental shader compilation、Debug instrumentation build。
- `geometry_test.exe` 通過，輸出：`native scene geometry tests passed: body=58201 briefs=43937 stocking=36378/209856 colliders=514 skirt=21349`。
- `renderer_pick_test.exe` 輸出：`Camera pitch tests passed.`
- `make verify` 輸出：`No MinGW/MSYS2 runtime DLL imports detected.`

因此程式修正已通過 branch 最新 code commit 的 UCRT64 Release build 與 geometry regression；不是只做 source-level 靜態分析。

## 本次文件更新

- 已更新 `docs/IMPLEMENT_DETAIL.md`：補齊恢復的 commit 歷史、HTML／C 逐函式差異、條件式數值差、兩個 normalizer 的實際改動、regression 與 UCRT64 CI 結果；標示前次「PNG binary 不可讀」紀錄已被後續工作補完，並把 `geometry_test.c` 的 Source index 連結更新至目前 branch。
- 已更新 `docs/SILK_REF.md` §2.3：明確記錄 Three.js `computeVertexNormals()` 對未被 index buffer 引用頂點的 zero-normal 語意，以及 `modalBriefs.fittedTriangle()` 仍會取樣被 skin render topology 排除之 chart vertices 的關係。
- 本報告完整覆寫本檔，不延續先前過時的「尚未取得圖片／尚未修正」結論。

## 尚未完成的視覺驗收

**仍未取得修正後同姿態的 GPU screenshot。** GitHub Actions 的 geometry test 與 build 成功不會證明實際 rasterized frame 的皮膚／絲襪／內褲交界全部消失。剩餘驗收方式是在目標 Windows GPU 執行最新 branch，按原 test10_1～test10_3 的相同 camera、pose、相機距離與 draw settings 重拍，並對照三張修正前圖片。若仍有局部露出，應再做該區域 triangle proximity／intersection／signed separation 分析，不能直接增加全域 offset。

