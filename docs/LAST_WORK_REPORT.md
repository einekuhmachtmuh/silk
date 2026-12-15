# LAST WORK REPORT

Date: 2026-12-15
Branch: native-d3d11-foundation

## 1. 任務與基準

本次任務是檢查 docs/SILK_REF.md 對專案需要移植的 silk.html 函式，是否已經細緻到可直接依其原意實作 DirectX 11.1 對應程式碼；若不足，回到 silk.html 原始碼補齊。

本次開始時 branch HEAD：

- `5f4a3fc850e7a629fd4a2845b9a7427624e2fea9`
- 前一個 commit：`c9fd9ae3a8fa444a1860d9d898f28dd011bdfd30)
- `silk.html` blob：`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`
- 原始檔：43,937 lines、1,935,711 characters。
- Third-party renderer/library：Three.js r174。

本次修改後的文件 commit：

- `b5e24338fe1aea846210df3da73787ec45bae8f0`
- 修改前 `SILK_REF.md` blob：`4bcb3df58ede0ed0f6cc66f778d1d8d616040345`
- 修改後 `SILK_REF.md` blob：`7d39152db0e75d22332d173098abfb32a1f60275)

所有判斷以本次開始時固定的 branch 與 silk.html blob 為準；不以其他 branch、舊截圖或未驗證的 native 執行結果替代原始碼證據。

## 2. 閱讀範圍

本次開始前先重新讀取本檔，再讀取：

- `docs/SILK_REF.md`：原有 804 lines、62,577 characters。
- `docs/NAMING_CONVENTIONS.md`：確認 C/HLSL 函式、變數、型別、巨集及檔名規則。
- `docs/GITHUB_MARKDOWN_LATEX_RULES.txt`：確認 GitHub Markdown inline/display math 格式與本專案行內公式慣例。

本次新增函式規格只以 `silk.html` 的應用程式程式碼作為原始行為依據。重新讀取及比對的主要 app 區段：

- Lines 38,342–38,600：procedural textiles、布料與羊毛貼圖。
- Lines 38,601–39,100：renderer、skin/stocking shader、yarn shadow。
- Lines 39,101–40,000：profile、body/leg surface、tights geometry、rise stitches。
- Lines 40,001–41,536：pelvic saddle、briefs、skirt rest geometry、dressHull、drape simulation。
- Lines 41,749–42,783：camera、zoom、ray picking、patch construction、pointer drag。
- Lines 43,000–43,530：collision、stocking physics、collider、pose/reflex、contact skin、strain。
- Lines 43,820–43,895：main animation、fixed-step orchestration 與 render。

上述範圍涵蓋本次函式契約新增所需的主要流程，但不應誤稱為逐字人工審閱整個 43,937 行檔案的每一行。未重新審閱 Three.js r174 bundle 的全部內部實作；原有 SILK_REF §9.13 的 selected Three.js call-path 分析不在本次修改範圍。HTML/CSS UI、Cloudflare 注入程式、base64 embedded assets、音訊資料及 tear/repair 專屬流程不作本次新增函式規格的主體。

## 3. 原有 SILK_REF 的不足

原有文件已建立系統分層、主要數學概念、函式群、Three.js API 摘要及部分 frame flow；但函式敘述多數仍停留在責任摘要，不能一概視為可直接實作的規格。主要缺口：

1. 部分函式缺少明確參數、回傳值、資料欄位、index/offset 語意及 buffer ownership。
2. model/body-local、world、screen、UV、rest-space 的轉換次序未在各流程一致列出。
3. 幾何建立中的 finite difference、Hermite interpolation、fixed-point iteration、seam blend 及 topology branch 不夠完整。
4. rise stitch identity、跨 UV chart copies、render vertices 與物理 nodes 的不同層次容易被混淆。
5. stocking patch 的 node weights、neighbor graph、spring/damping、碰撞順序及 face-interior correction 缺少可照寫的契約。
6. skirt 的低解析度 simulation topology、link 建立順序、Verlet-like integration、三輪 in-place PBD、pin/collision 及 render mapping 需要更具體的數值與執行次序。
7. dressHull 的 baseline radius、contact deposit、hanging support 是不同資料，原有概述不足以避免錯誤合併。
8. shader 的 120D 覆寫、yarn anisotropic reflection、coverage/retention 及 shadow pass 的保留依賴需要獨立說明。
9. 多執行緒化及 CPU/GPU 搬移可能改變原始 sequential update 的可見結果；單憑「同樣使用 spring/PBD」不足以主張等價。
10. 原始控制行為和本專案刻意改變的 camera controls 必須分開記錄。

因此，本次判定是：原有 SILK_REF 對設計理解有用，但函式級實作資訊不足，不能只靠當時版本直接實作並聲稱忠於原意。

## 4. SILK_REF 本次補充

新增 §14「函式級實作契約：DirectX 11.1 移植所需的底層規格」及 §15「本次補充的覆核範圍與限制」。更新後：

- `docs/SILK_REF.md`：1,267 lines、96,174 characters。
- 新 blob：`7d39152db0e75d22332d173098abfb32a1f60275`。

§14 的內容依底層數學、資料契約及實際執行順序整理：

### 4.1 座標與數學 primitive

明確區分 model units、body local、world、UV、screen、rest/current positions；補入 `smooth`、`gauss`、`curveSlopes`、`sampleCurve`、`sampleProfile`、`torsoSection` 的輸入輸出與計算規則，包括 monotone/shape-preserving slope limiter、cubic Hermite basis、clamp 與退化輸入檢查。

### 4.2 Body、leg、grid 及 rise geometry

補足 `pelvicSurface`、`halfPelvis`、`thighSurface`、`legPoint`、`legSectionPoint`、`legCenter`、`cutHeight`、`courseOffset/courseHeight/courseAtHeight`、`legAzimuth`、`grid` 及 `closeNormalSeam` 的責任和分支。

說明 `tightsSupport` 以角度 ±0.002、高度 ±0.001 的 finite difference 建立 tangent frame；依 seam、anterior 與 over-brief 區域修正 normal 及位置。說明 `tightsGeometry` 的 2.94 高度分支、saddle cut branch 及八條 bridge bands。

說明 `riseStitches` 以 rest-space position 乘 1e5 量化形成 shared stitch identity；triangle edges 建立 adjacency；`joinKnitNormals` 對所有 incident triangle 的未正規化 cross product 累加後 normalize，再寫回 UV chart copies。另區分 `riseWeave` 材質 chart 與物理 stitch graph。

### 4.3 Saddle、briefs、waist 與 dressHull

補足 `saddleNormal` 的 finite-difference、`pelvicSaddle` triangle winding、`modalBriefs` 的 panel interpolation/barycentric fitting/opaque depth coverage、brief seam normal smoothing 與 rolled binding。

說明 `fittedPleat` 的 18-sector phase mapping、waist support、fold/gutter/valley、layer separation；補入 skirt render resolution 及 waist-fit 範圍。

將 `dressHull` 的 baseline `radii`、動態 `contact`、`liners` 及自由裙擺用 `hanging` 分開描述；明確列出 144 vertical intervals、128 azimuth bins、sample bilinear interpolation、deposit ignore tests、±2 rows/columns update 及 clear 的資料範圍。

### 4.4 材質及 yarn shadow

補足黑色 120D 的 shader constants、density、fiber retention、thin-sheet alpha、knit UV derivative、rest wale/rise weave tangent、anisotropic softbox/silk/rim reflection。

明確指出原始 HTML 初始 denier 是 20，而 native 專案要求固定 120D；原始 elastic 預設是 65。描述 `skinAtUV`、`sampleSkin`、`pelvicSkin`、`illuminateSkin` 及 `yarnShadow` 的資料流程，保留 intact yarn coverage/contact shadow 的必要性，避免刪除 tear 時一併刪除完整絲襪對皮膚的陰影。

### 4.5 Stocking picking、patch、solver 與 collision

明確列出 `updateRay` 的 NDC 轉換、`hitCloth` 的拾取對象與 blocked branch、`beginGrab` 的 world-to-local、triangle barycentric、drag plane 及 patch initialization。

分開說明：
- `legPatch`：依 UV、局部 radius、橢圓距離權重建單腿 node set；建立 U wrap、上下鄰接與 contactFaces。
- `risePatch`：從最大 barycentric vertex 對應的 shared stitch 以 breadth-first traversal 沿 shared adjacency 建 patch，並同步所有 chart copies。
- `targetFromVector`：依拉動長度、elastic、denier 計算 target depth、local target、tension；在本專案設定下 limit=.918 model units。
- `physics(dt)`：spring/coupling/damping、neighbor displacement coupling、rise normal friction、velocity/integration、own/peer radial projection、copy synchronization、dressHull deposit 及 release/park 條件。
- `clearLegSurface`：257 rows、每 row 129 radial samples、own/peer padding 與方向回復。
- `clearPatchFaces`：edge midpoints/triangle centroids 的 face-interior collision、broad phase、最多三輪與 early exit。
- `updateMeshStrain`：rise graph edge stretch 及一般 patch tangent-frame area/axial stretch。
- `poseTravel`、`setLegPose`、`tickReflex`：受力 pose、collider center 同步及非 tear load response。

同時指出原始 `tension>=1` 會走 tear/release branch；本專案不撕裂，不能保留該 branch 來中斷正常拉扯。超過原始 tear threshold 後要採取的非破損飽和政策，需由 native 實作明確定義，不能冒稱原始 HTML 已定義此行為。

### 4.6 Skirt drape solver

補足低解析度 sim nodes 與高解析度 render mesh 的分離、mobility/hem/clearance、across/diagonal/vertical links 及 stiffness、wind cycle、Verlet-like update、三輪 sequential in-place PBD、pinning、radial collision、calmPose 恢復及 `flush` 的四節點加權 mapping。

明確提醒：原始 links 的執行是 in-place sequential projection，奇偶輪反向 traversal。直接換成同時讀取舊位置的 Jacobi solver，會改變原始結果，不能只以 PBD 名稱相同宣稱等價。

### 4.7 Camera、main frame 及 native mapping

補入 orthographic camera、camera basis、zoom anchor/pan mapping 的責任。區分原始右鍵 orbit／原始 pitch clamp 與 native 要求的右鍵 camera-plane pan、較自由 yaw/pitch。

記載初始化依賴、pointer hit-to-patch 流程及每個 frame 的精確次序：

1. display dt / camera smoothing / input target。
2. tickReflex。
3. 累積 fixed-step accumulator。
4. 每個 1/90 s substep 執行 `dressHull.clear → physics → dressHull.deposit → drape.step`。
5. 所有 substeps 完成後執行一次 `drape.flush`。
6. 更新 body transform、stocking strain/normals/joined normals、shadow state。
7. renderer draw。

並指出多執行緒/GPU compute 必須保留 sequential dependencies、shared data reduction barrier、每 substep 的 state version 與 buffer synchronization；不能讓 skirt solver 讀到上一 substep 的 contact field。

### 4.8 專案功能排除及依賴保留

列出背景音樂、wardrobe/settings/swatches、手模型、tear/holes/repair、tear-only mask/channel、tear pulse 等可移除功能；同時標明 hit-to-patch mapping、完整 120D yarn shading、intact yarn contact shadow、dressHull、stocking physics、skirt drape 等不可誤刪依賴。

## 5. 專案差異確認

- HTML 原始 denier 初始值為 20；專案要求固定黑色 120D，故 120D 是明確專案覆寫，不是 HTML 原始預設。Elastic 原始預設為 65，專案保持 65。
- HTML 原始右鍵是 orbit；專案要求右鍵沿 camera horizontal/vertical direction pan，必須重新實作 control mapping。
- HTML 原始 pitch 限制約為 [-0.13,0.17] radians；專案希望 yaw/pitch 更自由，不能機械照搬原限制。
- glove mesh 僅是視覺回饋；拉扯本身由 hit/barycentric/drag plane/patch solver 完成，因此移除手模型不能刪除拉扯互動。
- tear、hole、gradient damage、repair 及背景音樂是明確排除項目；完整 yarn shading、接觸陰影、裙擺物理仍是執行效果的一部分。
- 原始 solver 在 JavaScript CPU 執行；GPU 主要執行 shader、texture sampling 及 shadow rasterization。原始碼沒有 cloth compute dispatch 或 Worker solver。native GPU compute/多執行緒屬於新實作策略，需逐步比對 state transition，不可說成沿用原始架構。

## 6. 文件變更與格式

本次修改：

1. `docs/SILK_REF.md`：新增 §14、§15；僅補文件，不更改既有函式或 native 程式碼。
2. `docs/LAST_WORK_REPORT.md`：本次以完整新報告取代舊報告，不 append 舊內容。

未修改：

- `silk.html`
- 任何 C source/header
- 任何 HLSL/shader source
- build scripts、tests 或 asset files
- `docs/NAMING_CONVENTIONS.md`
- `docs/GITHUB_MARKDOWN_LATEX_RULES.txt`

本次新增函式規格以文字、表格及程式符號敘述，未新增不符合專案 LaTeX delimiter 規則的行內／區塊數學公式。若後續增補正式 LaTeX，行內公式須用本專案規定的反引號形式；C/HLSL 原始碼則須遵循 Allman style 與 NAMING_CONVENTIONS.md。

## 7. 驗證結果與未完成事項

已完成：

- 讀取本次基準分支的 LAST_WORK_REPORT、SILK_REF、NAMING_CONVENTIONS、GITHUB_MARKDOWN_LATEX_RULES。
- 回到 silk.html 主要 app source ranges 核對本次增補的函式、數學常數、分支、資料結構與呼叫先後。
- 更新 SILK_REF；回讀驗證 blob SHA、長度、行數，以及 §14、§15 標題及文件結尾存在。
- 確認分支 HEAD 已更新到本次 SILK_REF 文件 commit。

尚未執行，因此不能宣稱完成：

- 沒有修改或編譯 native C/HLSL，沒有執行 MinGW UCRT build。
- 沒有執行 D3D11 runtime、GPU profiling、benchmark、frame capture 或 browser visual comparison。
- 沒有以實際畫面驗證 120D opacity、transparency sorting、yarn shadow、細節近距離顯示或 camera control。
- 沒有完成整個 silk.html 每一行的人工逐字審閱；本次只重讀與專案要求函式規格直接相關的 app 區段。第三方 Three.js r174 bundle 本次沒有再做全函式 audit。
- 沒有證明任何新的 CPU/GPU parallelization 與原始 solver 數值等價。

因此，本次完成的是**依固定 silk.html blob 補齊函式級靜態實作規格**，不是完成 DirectX 11.1 實作或視覺／效能等價驗收。

## 8. 來源與文件網址

- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- 本次 SILK_REF 文件 commit：https://github.com/einekuhmachtmuh/silk/commit/b5e24338fe1aea846210df3da73787ec45bae8f0
- SILK_REF.md：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md
- LAST_WORK_REPORT.md：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/LAST_WORK_REPORT.md
- silk.html：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- NAMING_CONVENTIONS.md：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md
- GITHUB_MARKDOWN_LATEX_RULES.txt：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/GITHUB_MARKDOWN_LATEX_RULES.txt
