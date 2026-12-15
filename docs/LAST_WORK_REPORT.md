# LAST WORK REPORT

Date: 2026-12-15
Branch: native-d3d11-foundation

## 1. 任務與基準

依 `docs/IMPLEMENT_DETAIL.md` 第十二章選擇最值得補齊的差異，閱讀參考頁面和 native 實作後直接修改程式碼，並同步更新實作說明、參考對照及本報告。

- 開始工作時 branch HEAD：`505845fc0300279368707f86b781346e90d1b18a`。
- 工作開始時 `LAST_WORK_REPORT.md` blob：`e0290cc14e6179f1c2f1418074877d93324fb92d`；工作前已讀取，覆寫前再次完整讀取。
- 本次 source 最終 commit：`e4c33656ac82c122c46cdc68dca646d7c2f1e8d0`。
- 本次 `IMPLEMENT_DETAIL.md` 最終更新 commit：`41bdc8d38702f9477c881daca039d7b8a1de4720`。
- 本次 `SILK_REF.md` 最終更新 commit：`af0720af2c272c86ee7d979d1bd802105cd38e27`。
- 本報告覆寫前 branch HEAD：`af0720af2c272c86ee7d979d1bd802105cd38e27`。

## 2. 閱讀與分析範圍

- 完整載入並索引 `silk.html`（43,937 lines；blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`），深入核對 `createLeg()` 的 stocking material 設定、`positionCamera()` 的左右腿 renderOrder，以及 Three.js r174 `WebGLRenderer.renderObject()` 的 transparent DoubleSide 執行路徑。
- 工作前閱讀 `docs/LAST_WORK_REPORT.md`；覆寫本報告之前再次讀取其完整內容。
- 閱讀 `docs/IMPLEMENT_DETAIL.md` 第十二章對比表，並回讀 renderer state、stocking geometry/index ranges、draw order、shader、source index 與視覺等價限制等相關章節。
- 閱讀 `docs/SILK_REF.md` §4.4、§9.6、§9.8、§9.13.4、§14.9、§14.13、Three.js r174 selected call paths，以及本次修改對應的原始碼定位。
- 核對 `docs/NAMING_CONVENTIONS.md`、`docs/GITHUB_MARKDOWN_LATEX_RULES.txt`、`Makefile`、`scripts/build.sh`、Windows UCRT64 workflow。
- 遞迴檢查 `src/renderer.h`、`src/renderer.c`、`src/renderer_draw.c`、`src/geometry.c`、`src/scene.c`、`shaders/stocking.hlsl`、`tests/geometry_test.c` 中 rasterizer、stocking index ranges、winding、normal 與 GPU draw state 的關係。

## 3. 選定差異與判斷

選定的是透明絲襪的 **DoubleSide back/front two-pass rendering**。

HTML 的 stocking material 設為 `transparent=true`、`side=DoubleSide`、`depthWrite=false`、`forceSinglePass=false`。Three.js r174 對這種透明雙面材質會先提交 back-side pass，再提交 front-side pass。原生實作此前雖已依 yaw 將遠腿排在近腿之前，但每條腿只用 `CULL_NONE` 提交一次 `DrawIndexed`，尚未複製兩個 face pass 的執行順序。

曾檢查另一個看似缺口的 drag target 計算。native 的 pixel-delta 公式在目前固定拖曳平面與 orthographic camera 條件下，是 camera-facing ray-plane mapping 的解析解；只把它改寫成 ray-plane intersection 不會增加精度或改善效果，因此沒有為形式上的差異重做該演算法。

## 4. 實際原始碼修改

1. `src/renderer.h`：新增 `stock_backface_rasterizer` 與 `stock_frontface_rasterizer` 兩個 `ID3D11RasterizerState *`。
2. `src/renderer.c`：在 `silk_renderer_create_states()` 建立絲襪專用 rasterizer states。兩者皆使用 `FrontCounterClockwise=FALSE`；back-face pass 使用 `D3D11_CULL_FRONT`，front-face pass 使用 `D3D11_CULL_BACK`。建立失敗時回報具體 HRESULT 操作名稱；`silk_renderer_destroy()` 釋放兩個 COM resources。
3. `src/renderer_draw.c`：新增 `silk_renderer_draw_stocking_leg()`。此 helper 檢查 renderer/context、leg index、rasterizer state、index count、triangle alignment 與 index range bounds；先套用 back-face state 並 `DrawIndexed`，再套用 front-face state 並 `DrawIndexed`。
4. 保留原有 yaw 判斷及遠腿先、近腿後的 per-leg sorting。實際順序是遠腿 back pass、遠腿 front pass、近腿 back pass、近腿 front pass。兩腿繪製結束後恢復一般 `CULL_NONE` state；失敗路徑也先恢復 state，再設置 `fatal_error`。
5. `stocking_blend`、`stocking_depth`、LESS_EQUAL depth test、depth-write disabled、stocking VS/PS、vertex/index buffers 與 C/HLSL buffer ABI 均未改動。

沒有修改 `silk.html`、HLSL、shader source、geometry topology、physics、camera、短裙、材質參數或 UI。

## 5. Winding、shader 與遞迴影響檢查

- Native 基本 stocking triangles 使用 `(a, a+1, b+1)` 與 `(a, b+1, b)`。以現有 parametric leg surface 在正面區域的 U/V 切向量檢查，其外向法線為 `+Z`；D3D11 viewport 的 Y 軸映射使原始 front face 在 render-target 座標中呈 clockwise。`FrontCounterClockwise=FALSE` 因此將其辨識為 front face；`CULL_FRONT` 留下背面，`CULL_BACK` 留下正面。
- Rise bridge 會依 side 使用不同 index 順序；其 range 仍包含在相應腿的 index partition 內。既有 `silk_test_stocking_collision_normal_orientation()` 以面積加權 face normals 對照 grid normal，對兩腿抽樣，檢查 normal 不反向。這不是逐 triangle 的 GPU rasterizer readback 測試。
- `stocking.hlsl` 的 `normal_light = dot(normal, view_direction) >= 0.0 ? normal : -normal` 已將 shading normal 轉向觀察者；兩個 face passes 可共用現有 VS/PS，不需增加 shader permutation 或改變 buffer layout。
- 兩腿 yaw sort 與本次每腿 back/front pass 的巢狀順序，對應 HTML object render order 加上每物件 back-then-front pass。此處不是 per-triangle sorting，也不是 OIT。
- 新增兩個 rasterizer states 會增加少量固定 D3D resource；每 frame 的絲襪 draw calls 由每腿一次、合計兩次增加為每腿兩次、合計四次。此為對齊參考材質語意的成本，不能宣稱效能提升；尚無 benchmark。
- 其他 body、briefs、skirt、pile、hem、waistband pass 仍使用原先 generic rasterizer；絲襪 pass 結束或失敗時恢復該 state，避免污染後續 draw。
- 沒有改動完整 index buffer 的建立方式、CPU picking、stitch graph、GPU particle structured buffers 或 compute dispatch，故不改變這些資料路徑及 C/HLSL ABI。

## 6. 文件更新

- `docs/IMPLEMENT_DETAIL.md`：更新 source baseline、renderer state table、draw function 描述、transparency 執行流程、Chapter 12 新增 DoubleSide back/front pass 對照列、效能／視覺限制及 source index；修正因新增 helper 造成的 renderer draw line references。
- `docs/SILK_REF.md`：更新 native source baseline、§4.4、§9.6、§9.8、§9.13.4、§14.9、§14.13 及本次審閱範圍；將原先「native 每腿只提交一次」的過時描述改為 back/front two-pass，並記錄 draw-call 成本及尚未實測的事項。
- `docs/LAST_WORK_REPORT.md`：本次完整覆寫本檔，不 append 舊報告。

## 7. 驗證與不能宣稱完成的事項

- Windows UCRT64 GitHub Actions run `49558626554`（source commit `e4c33656ac82c122c46cdc68dca646d7c2f1e8d0`）結果為 `success`。這是本次 C source 修改後的 UCRT64 workflow build 證據。
- 文件更新後另觸發 Windows UCRT64 workflow：`IMPLEMENT_DETAIL.md` commit `41bdc8d38702f9477c881daca039d7b8a1de4720` 對應 run `49559860542`；`SILK_REF.md` commit `af0720af2c272c86ee7d979d1bd802105cd38e27` 對應 run `49559866483`。本報告寫入前兩者狀態仍為 `in_progress`，不能記作成功。
- `make verify` 的 DLL import scan 未執行；因此沒有證據宣稱最終 executable 已完全獨立於 MinGW／MSYS2 runtime DLL。
- 沒有在本環境執行 D3D11 runtime、GPU frame capture、Front/Back culling screenshot comparison、不同 yaw/pitch 的透明重疊檢查或 reference/native 逐像素比較。
- 沒有執行 CPU/GPU profiling 或 benchmark。每 frame 額外兩次 stocking draw call 的實際 GPU 成本尚未量測。
- source CI success 只證明該 workflow 所執行的 build/checks 成功，不等於 D3D11 runtime 畫面逐角度等價，也不等於效能最大化。

## 8. 來源

- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- `silk.html` blob：`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`
- Source commit：https://github.com/einekuhmachtmuh/silk/commit/e4c33656ac82c122c46cdc68dca646d7c2f1e8d0
- `IMPLEMENT_DETAIL.md` commit：https://github.com/einekuhmachtmuh/silk/commit/41bdc8d38702f9477c881daca039d7b8a1de4720
- `SILK_REF.md` commit：https://github.com/einekuhmachtmuh/silk/commit/af0720af2c272c86ee7d979d1bd802105cd38e27
- Source CI：https://github.com/einekuhmachtmuh/silk/actions/runs/49558626554
- `IMPLEMENT_DETAIL.md` CI：https://github.com/einekuhmachtmuh/silk/actions/runs/49559860542
- `SILK_REF.md` CI：https://github.com/einekuhmachtmuh/silk/actions/runs/49559866483
- `docs/IMPLEMENT_DETAIL.md`：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md
- `docs/SILK_REF.md`：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md
- `docs/LAST_WORK_REPORT.md`：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/LAST_WORK_REPORT.md