# LAST WORK REPORT

日期：2026-12-14  
專案分支：`native-d3d11-foundation`  
本次程式碼 HEAD：`27851331b746d9aa5afb0eb78e4ee597d47b950d`

## 1. 本次檢查範圍

工作開始前已重新閱讀本檔、`docs/NAMING_CONVENTIONS.md`，並完整讀取目前分支的 `silk.html`；另檢查 `test7.png`、C 幾何生成、stitch topology、stocking HLSL、briefs 建構、透明繪製設定、幾何測試及 Windows UCRT64 workflow。

本次不是從舊報告的 HEAD 開始。開始檢查時，branch HEAD 已是 `f8150d80931fabce024e497e6f2daff1c2a272a4`，較舊報告記錄的 `a0a872cc5d70323aebbbf543b08a862741a501f5` 更新。

## 2. test7.png 的版本與根因判讀

`tests/result/test7.png` 的檔案 SHA：
`eed9e3b8bcd2881264a64e4266ecb49c10aa227f`

Git history 顯示 `tests/result/test7.png` 路徑下最後一次檔案變更是 commit `b4ba1c829e62cfae42e19f75099f1f160ff7b160`（2026-12-14 12:40:36 UTC，訊息為 `change path of test image`）；該路徑在此後沒有新的 PNG commit。褲襪八層 rise topology 的修正 `bfd551aa063bb37173f756465c4acb756acb5a31` 則於 13:32:38 UTC 才提交；其後 `f8150d80931fabce024e497e6f2daff1c2a272a4` 又調整過 regular hosiery normal 的 fast path。

這個時間線能確認目前保存的 `test7.png` blob 不是已提交的 post-fix 截圖；但由於 `b4ba1c8` 的訊息是路徑變更，不能單憑 commit 時間嚴格推斷 PNG 最初 render 的執行檔版本或生成時間。因此，該圖不能證明目前 HEAD 的實際畫面。紅框覆蓋中斷與缺少 source-matched rise bands 相符，但仍須用目前 HEAD 重新執行並截圖驗證；不能直接據此判定目前 HEAD 的 briefs 形狀錯誤。

### 已存在的 rise topology 修正

commit `bfd551a` 已將原始 `silk.html` 的八層 rise bands 移植至 C 版：左右兩側褲襪 chart 重用預留頂點，依照 source station/band 的位置、UV 插值及 side-dependent triangle winding 連接襠部。獨立的 `16 × 50` pelvic saddle 是 body skin mesh，不是第三片褲襪布料。

目前 `silk_geometry_build_stockings()` 會建立雙側八層 rise bands；其計數在本次補上的幾何測試中驗證為 816 個 rise vertices、1,600 個 rise triangles。

### briefs 與褲襪包覆關係

原始 `silk.html` 的 `modalBriefs` 使用左右 fitted panels、centre joins、gusset/saddle rows 及腰部／腿口包邊。C 版 `silk_geometry_build_briefs()` 也具備對應的左右裁片、中心接合、襠部 row 及包邊流程；`silk_geometry_sample_brief_surface()` 使用相同的主要 cut-height、brief-waist、course/rib、edge-ease 等構造。這只能說明主要幾何流程已對應，並不代表已由 GPU 畫面證明逐像素相同。

原始 `tightsSupport()` 與 C 版 `silk_geometry_sample_tights_support()` 都有 anterior normal adjustment、over-brief offset（`0.004 + 0.019 × over`）及 inguinal recess。現有程式碼沒有顯示必須先任意改變 briefs 輪廓的充分證據，因此本次沒有改動 briefs 形狀。

渲染路徑是先畫 opaque body/briefs，再畫透明 tights；絲襪使用 alpha blending 與不寫入 depth 的狀態。現有資料沒有證明 draw order 是這張舊圖的首要根因。

## 3. 本次新增修正：上襠裁切區的法線

檢查發現 `f8150d8` 的效能調整只為 shared seam nodes 及 UV 標記的非矩形 rise vertices 保留 incident-face records。其餘 referenced vertices 使用 regular-grid finite-difference fallback。

上襠 chart 已裁掉部分 grid triangles；在該處使用完整矩形鄰點差分，可能把沒有有效 incident triangles 的零填充鄰點納入法線估計。這與原始 `tightsGeometry()` 建立完整 index 後執行 `computeVertexNormals()` 的面積加權 incident-face normal 不等價，可能造成透明絲襪在裁切邊界附近的明暗／織紋方向不連續。

本次修改：

- `src/silk_types.h`：新增 `SILK_STOCKING_FACE_NORMAL_MINIMUM_HEIGHT 3.0f`，作為上襠法線區域界線；其值低於 source chart 的約 3.18 高度裁切起點，讓邊界差分 stencil 不會落回零填充區。
- `src/stitch.c`：以 `silk_stitch_needs_face_normal()` 判斷 referenced particle 是否位於上襠區。shared seams 照舊保留 incident faces；所有高度高於 3.0 的 referenced vertices 也保留其 incident-face records。
- `shaders/stocking.hlsl` 的 `resolve_stitch_normal()` 已使用這些 face records，依目前 particle positions 累加 triangle cross products，得到 area-weighted normal；下腿 regular grid 仍使用較便宜的 finite-difference fallback。
- `tests/geometry_test.c`：除原有索引檢查外，新增 rise vertices/triangles 的預期數量，以及每個上襠 referenced vertex 都必須有有效 stitch node 和 incident face 的斷言。
- `tests/stitch_test.c`：將測試 fixture 的高度安排調整為明確落在 3.0 閾值兩側，避免「UV rise 標記」與「高度 fast-path 分區」使用互相矛盾的測試資料。
- `docs/PORTING.md`：同步記錄上襠完整面法線與下腿 fast path 的分工。

修改保留低處規則網格的快速路徑，不對整張 tights chart 無差別建立／查詢所有 incident faces。這是針對上襠裁切區的局部成本增加；目前尚未取得 GPU frame-time benchmark，故不宣稱已量得效能提升或無回歸。

## 4. 提交紀錄

- `0814b754fab74570b4950fdc1c31dee9c19e10c4` — Use face normals at the cropped hosiery rise boundary
- `27851331b746d9aa5afb0eb78e4ee597d47b950d` — Align stitch fixture with upper-rise normal threshold

最終程式碼 HEAD：`27851331b746d9aa5afb0eb78e4ee597d47b950d`。

## 5. 驗證結果

GitHub Actions push run `49303759563` 與 PR run `49303773206` 均成功：

- Windows Server 2025 / MSYS2 UCRT64 環境。
- Allman/clang-format、HTML formatting、shell syntax 及 `git diff --check` 驗證通過。
- MinGW UCRT64 Release C 程式編譯、連結成功（`-O3 -Wall -Wextra -Werror`）。
- PE import 檢查通過：沒有 MinGW/MSYS2 runtime DLL imports。
- `shadercheck` 通過 solid、stocking、cloth compute、skirt 全部既有 HLSL entry points；skirt input layout 的 WARP checks 亦通過。
- `stitch_test` 輸出：`shared stocking topology tests passed`。
- 完整場景幾何測試輸出：`native scene geometry tests passed: body=58201 briefs=43937 stocking=36378/209856 skirt=21349`。
- portable package 上傳成功。

Artifact：`silk-native-windows-ucrt64`，ID `16761190107`，SHA-256：
`9c50a75984756876ec4c67b9cc46ef460331429cac328935d9b7fe6143faa5eb`

CI：
- https://github.com/einekuhmachtmuh/silk/actions/runs/49303759563
- https://github.com/einekuhmachtmuh/silk/actions/runs/49303773206

第一個修正 commit `0814b75` 的 CI 曾因舊 `stitch_test` fixture 將 3.0/3.1 高度分配成與新閾值不相容而失敗；我依照日誌修正 fixture，之後上述 push/PR runs 均通過。失敗紀錄未被隱藏。

## 6. 尚未能宣稱完成的部分

本次沒有在實體 Direct3D 11 GPU 上啟動應用程式並擷取修正後畫面。CI 證明 UCRT64 編譯、HLSL 編譯檢查、CPU stitch/geometry tests 及 portable packaging 通過；它不等於已驗證真實 GPU 的透明褲襪覆蓋、畫面條紋、briefs 輪廓或互動效果。

所以本次的結論是：

1. `test7.png` 來自八層 rise topology 修正之前，不能用它判斷目前 HEAD。
2. 目前 branch 已有 source-matched eight-band rise。
3. 本次已修補上襠裁切區使用零填充 grid neighbours 導致法線不一致的風險，並通過 UCRT64 CI。
4. 尚需用目前 HEAD 的 executable 在目標 Windows GPU 重新產生同視角畫面，才能判定紅框覆蓋與彩條問題是否真正消失。若新畫面仍有異常，再針對 tights/briefs 局部表面距離、UV 與透明層深度進一步定位；在取得新畫面前，不應憑舊圖任意改變 briefs 輪廓。

相關來源：
- 原始實作：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- 舊畫面：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/result/test7.png
- rise topology 修正：https://github.com/einekuhmachtmuh/silk/commit/bfd551aa063bb37173f756465c4acb756acb5a31
- 本次法線修正：https://github.com/einekuhmachtmuh/silk/commit/0814b754fab74570b4950fdc1c31dee9c19e10c4
- 測試 fixture 修正：https://github.com/einekuhmachtmuh/silk/commit/27851331b746d9aa5afb0eb78e4ee597d47b950d
- 移植差異紀錄：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/PORTING.md
