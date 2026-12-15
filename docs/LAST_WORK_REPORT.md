# LAST WORK REPORT

Date: 2026-12-15
Branch: native-d3d11-foundation

## 1. 任務與來源基準

本次任務是檢查 docs/SILK_REF.md 對專案所需 silk.html 函式的描述，是否足以讓 DirectX 11.1 native 移植依照原意直接實作；不足之處回到 silk.html 補充。使用本次工作開始時的 branch HEAD 作為來源基準：

- 起始 HEAD：`5f4a3fc850e7a629fd4a2845b9a7427624e2fea9`
- silk.html blob：`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`
- silk.html：43,937 lines、1,935,711 characters。
- Third-party renderer/library：Three.js r174。

本次最後一個 SILK_REF 文件 commit：

- Commit：`f9cfa9ecf82ddad885707260cde9d83e3a253435`
- SILK_REF blob：`f0efd43841dadd34d5972c02f5cf3e591b9f99ff)

所有分析均固定在上述 silk.html blob；不以其他 branch、舊截圖或未驗證 native 執行結果替代來源證據。

## 2. 閱讀範圍

本次開始前先讀取當時的 docs/LAST_WORK_REPORT.md，再讀取：

- docs/SILK_REF.md：原有 804 lines、62,577 characters。
- docs/NAMING_CONVENTIONS.md：核對 C/HLSL 命名規則。
- docs/GITHUB_MARKDOWN_LATEX_RULES.txt：核對 GitHub Markdown LaTeX 格式。

本次新增函式規格以 silk.html 的應用程式程式碼為來源。重讀範圍包括：

- Lines 38,342–38,600：procedural textiles、布料與羊毛貼圖。
- Lines 38,601–39,100：renderer、skin/stocking shader、yarn shadow。
- Lines 39,101–40,000：profile、pelvis/thigh/leg surfaces、tights geometry、rise stitches。
- Lines 40,001–41,536：pelvic saddle、briefs、skirt geometry、dressHull、drape。
- Lines 41,749–42,783：camera、zoom、ray picking、patch construction、pointer drag。
- Lines 43,000–43,530：collision、stocking physics、collider、pose/reflex、contact skin、strain。
- Lines 43,820–43,895：main animation、fixed-step orchestration、render。

本次沒有逐字人工審閱整個 43,937 行檔案的每一行；沒有重新 audit Three.js r174 bundle 的全部內部實作。HTML/CSS 展示 UI、Cloudflare 注入程式、base64 embedded assets、音訊資料及 tear/repair 專屬實作不是本次新增函式規格的重點。這些範圍限制不得被描述成已完成整份 HTML 的 exhaustive audit。

## 3. 原有 SILK_REF 的檢查結論

原有文件已包含 profile/Hermite、絲襪 coverage/retention、short-skirt fittedPleat、基本 skirt simulation、stocking spring/collision、Three.js selected call paths 及部分 frame flow；但部分函式仍只列出責任或 shape-field 名稱，資料契約和逐步更新式不足以避免實作時猜測。

主要缺口：

1. 部分函式缺少明確參數、回傳值、buffer layout、index/float offset、資料 owner 及生命週期。
2. model/body-local、world、screen、UV、rest-space 的轉換次序未在互動流程一致列出。
3. pelvis/thigh/leg 的局部形狀場只列出 relief 名稱，未把 scalar field、混合範圍及分支完整展開。
4. rise stitch identity、UV chart copies、物理代表節點、joined normals 容易被誤認為單純 vertex welding。
5. stocking pull patch 的 node weights、BFS adjacency、spring/damping、own/peer collision、face-interior correction 需要可照寫的資料契約及順序。
6. skirt solver 的風場、gravity、stocking force、Verlet integration、三輪 in-place PBD、pinning、collision、separatePanels 和 render mapping 尚需更完整的式子。
7. dressHull 的 baseline radii、dynamic contact、liners、hanging support 是不同資料，不可合併。
8. shader 的 120D 覆寫、knit anisotropic reflection、coverage/retention、intact yarn shadow 及 tear-only branches 要分開處理。
9. 原始 sequential update 改成 parallel/GPU solver 可能改變數值結果；僅有 spring/PBD 名稱相同不構成等價證明。
10. 原始 camera control 和專案指定的右鍵 pan、自由 yaw/pitch 是兩種不同語意。

因此，原有 SILK_REF 對理解架構有用，但當時部分函式描述不足以直接落實成 native 程式碼。

## 4. SILK_REF 本次補充

新增 §14「函式級實作契約：DirectX 11.1 移植所需的底層規格」及 §15「本次補充的覆核範圍與限制」。最後驗證結果：

- docs/SILK_REF.md：1,455 lines、109,215 characters。
- 最後 blob：`f0efd43841dadd34d5972c02f5cf3e591b9f99ff`。
- 最後文件 commit：`f9cfa9ecf82ddad885707260cde9d83e3a253435`。

### 4.1 座標、數學 primitive 與 body/leg shape

補足 model units、body local/world、UV、screen、rest/current state 的區分；列出 smooth、gauss、curveSlopes、sampleCurve、sampleProfile、torsoSection 的輸入輸出和 Hermite/tangent limiter 規則。

新增 §14.3.3，將 pelvis/thigh surface 的主要公式寫清楚：

- pelvicSurface：front/back 分量、backArc exponent、glutealFold、seat、cheek、groove、sacrum、belly、iliac 的 scalar fields 及最終 z。
- halfPelvis：角度分支、phi 映射及外側 anterior/posterior z closure。
- stanceHeight、legCenter、halfDepth、adductorWidth 的數值式。
- thighSurface：patella cap、facet、recess、quadriceps、tibial ridge、thigh plane、tendon、calf heads、hamstrings、popliteal、calf、condyle；另外列出 pelvis blend、medial adductor merge 及 inner recess 的分支和常數。
- legOpening 的角度週期輸入、首尾 slope 條件、saddleCourse、courseOffset/courseHeight/courseAtHeight。

新增 §14.3.4，補足 archOffsets 的 contour sampling、目標橢圓半徑與 offset table 建立；再依正確順序列出 legPoint 的 inner-arch correction、anterior fairing、inguinal recess、posterior seat、posterior fold、garment gap，以及 legSectionPoint 最多六次 fixed-point correction。

### 4.2 Grid、tights、rise 與 sewn topology

補入 grid 的 vertex/UV/index 生成、normal seam 與 bounding sphere；列出 tightsSupport 的兩方向 finite differences（theta ±0.002、y ±0.001）、normal blend、over-brief offset 和 anterior recess。

補足 tightsGeometry 的 height/cut branch、八條 bridge bands，以及 createLeg 的 skin/stocking mesh、restWale、stretch、rest arrays、tear mask 排除處理。

riseStitches 以 rest-space xyz 各乘 1e5 量化建立 stitch identity；triangle edges 建 adjacency；joinedStitches 收集多 chart copies 及 incident faces；joinKnitNormals 以未正規化 triangle cross product 累加，再將共同 normal 寫回所有 copies。riseWeave 是連續材質 chart，不是物理 stitch graph 的替代品。

### 4.3 Saddle、briefs、waist、fitted skirt 與 dressHull

補足 saddleNormal finite difference、pelvicSaddle triangle winding、modalBriefs panel interpolation/barycentric fitting/opaque depth coverage、seam normal smoothing 與 rolled binding。

既有 §6.1 已列 fittedPleat 的 sector phase warp、橢圓截面、panel sag、fold layers、hanging support、waist fit 公式；新增說明各函式依賴及執行順序。

dressHull 分開描述 baseline radii、dynamic contact、liners、hanging；補入 144 vertical intervals、128 azimuth bins、sample bilinear interpolation、deposit ignore tests、±2 row/bin updates 及 clear 的作用範圍。

### 4.4 Shader 與 yarn shadow

補足黑色 120D 的 dye/base coverage、view-angle density、fiber retention、thin-sheet alpha、knit detail filtering、restWale/riseWeave tangent、softbox/silk/rim anisotropic reflection。

原始 HTML 初始 denier 是 20；專案指定 120D，因此 120D 是明確覆寫。原始 elastic 預設 65，專案維持 65。完整 yarn coverage/contact shadow 不得因刪除 tear/fray 一併移除；tear-only integrity/fray channels 可固定化或移除。

### 4.5 Stocking picking、patch、physics 與 collision

說明 updateRay 的 NDC 轉換、hitCloth 的 hit/blocked 邏輯、beginGrab 的 world-to-local、triangle barycentric、drag plane 與 patch initialization。

區分兩種 patch：

- legPatch：依 UV、local radius、橢圓 normalized distance 選單腿 nodes，含 weight/loadWeight、U wrap、鄰接與 contactFaces。
- risePatch：從最大 barycentric vertex 對應的 shared stitch 以 BFS 沿 riseStitches adjacency 搜尋，所有 chart copies 必須同步更新。

補足 targetFromVector 的 limit/depth/local target/tension；專案 65 elastic、120D 下 limit=.918 model units。原始 tension>=1 會觸發 tear/release；本專案不撕裂，所以不得保留 tear branch 來中斷正常拉扯。threshold 外的非破損飽和政策必須作為 native 明確決策，不可冒稱是 HTML 原有行為。

physics(dt) 補入 spring/coupling/damping、neighbor displacement、rise normal load/shear、velocity/integration、own/peer radial projection、shared copies、dressHull deposit 及 release/park 條件。clearLegSurface 列出 257 rows、每 row 129 radial samples、own/peer padding；clearPatchFaces 列出五個 interior samples、peer broad phase、最多三輪與 early exit。updateMeshStrain 分開描述 rise graph extension 與一般 patch area/axial stretch。

### 4.6 Skirt drape solver

原有 §6 已有 fittedPleat、低解析 simulation/high-resolution render mapping、Verlet integration 和 PBD 基礎。本次新增 §14.8.5 展開：

- updateAir：2-second gust cycle、heading、flow delay、exposure、envelope、variation、airSpeed 及 return branch。
- collide：dressHull radial query、waist-dependent padding、只改 x/z 的 radial projection 與 near-axis no-op。
- separatePanels：hem/waist angle unwrap、6 次 pairwise separation、最小 .0007 angular spacing、waist seam restore、height-dependent twist、逐點 collision。
- step：wind normal/pressure/drag/lift/outward force、stocking pull influence、memory/crease/gravity、Verlet-like per-coordinate integration、三輪 sequential constraint solve、pin、radial collision、quiet-tail blend。
- reset/release、208 次 1/90 s gravity pre-simulation、calmPose 保留。

原始 PBD 是三輪 in-place sequential projection，奇數輪反向 traversal。若直接換成 Jacobi simultaneous update，會改變原始 state transition。stocking object 的存在會影響 forced/awake timing，但外力只在 stocking.held 時施加；兩者不可合併成同一旗標。

### 4.7 Camera、execution order 與 native mapping

補入 orthographic camera、camera basis、zoom anchor、ray/pick、原始右鍵 orbit 和專案右鍵 camera horizontal/vertical pan 的差異；原始 pitch clamp 與專案自由 yaw/pitch 需求亦分開標示。

整理初始化依賴、pointer hit-to-patch、main frame。固定步長為 1/90 s；每個 substep 順序為：

1. dressHull.clear()
2. physics(step)，含當前絲襪 patch/collision/deposit
3. drape.step(step,...)，讀取同一 substep 剛產生的 contact
4. accumulator 扣除 step

所有 substeps 完成後才執行一次 drape.flush()；再更新 body transform、strain/normals/joined normals、shadow state 並 render。多執行緒/GPU compute 必須保存上述資料依賴、state versions、barriers/reduction 與 shared copy synchronization。

### 4.8 專案排除及必須保留的依賴

移除 background music、wardrobe/settings/swatches、glove/finger model、tear/holes/repair、tear-only integrity/fray channels、tear pulse。保留真正拉扯所需的 hit/barycentric/drag plane/patch physics，黑色 120D yarn shading、完整 yarn shadow/contact、dressHull、stocking physics、skirt drape。

## 5. 專案差異核對

- HTML 初始 denier=20；專案固定黑色 120D，屬明確覆寫。HTML elastic 預設=65，專案保持。
- HTML 右鍵是 orbit；native 右鍵必須沿 camera horizontal/right 與 vertical/up basis pan。
- HTML pitch clamp 約 [-0.13,0.17] radians；native pitch/yaw 需更自由，不能照搬原限制。
- glove mesh 只提供拉扯視覺回饋；真正拉扯由 ray hit、barycentric、drag plane 與 patch solver 完成。
- 無 tear/holes/repair；完整 yarn shadow、contact、裙擺和絲襪物理仍屬必要效果。
- 原始 garment solver 在 JavaScript CPU；GPU 執行 shader、texture sampling、shadow raster pass。原始碼沒有 cloth compute dispatch 或 Worker solver；native GPU compute/thread pool 是新架構策略，需作 state-by-state 驗證。

## 6. 檔案變更

已修改：

1. docs/SILK_REF.md：新增/擴寫 §14、§15。
2. docs/LAST_WORK_REPORT.md：本檔每次完整取代舊報告，不 append。

未修改：

- silk.html
- C source/header
- HLSL/shader source
- build scripts、tests、assets
- docs/NAMING_CONVENTIONS.md
- docs/GITHUB_MARKDOWN_LATEX_RULES.txt

本次文件增補公式使用文字與純數學符號，沒有新增違反專案規則的 LaTeX inline/display delimiters。未修改任何原始碼，因此 Allman style 及 C/HLSL 命名規則僅作為後續實作的約束。

## 7. 驗證及限制

已完成：

- 重新讀取當時 LAST_WORK_REPORT、SILK_REF、NAMING_CONVENTIONS、GITHUB_MARKDOWN_LATEX_RULES。
- 回到指定 silk.html 應用程式區段核對公式、常數、資料結構、分支及呼叫順序。
- 更新 SILK_REF，回讀確認最終 blob SHA、1,455 lines、109,215 characters、§14.3.3、§14.3.4、§14.8.5、§15 均存在。
- 確認分支 HEAD 到達最後 SILK_REF commit。

尚未執行，不能宣稱通過：

- 沒有修改/編譯 C 或 HLSL，沒有執行 MinGW UCRT build。
- 沒有執行 D3D11 runtime、GPU profiling、benchmark、frame capture 或 browser visual comparison。
- 沒有驗證 120D opacity、transparency ordering、yarn shadow、近距離細節或 camera control 的最終畫面。
- 沒有逐字人工審閱 silk.html 每一行；本次是針對專案所需應用程式函式的主要區段作靜態核對。Three.js r174 bundle 本次沒有做全函式 audit。
- 沒有證明新的 CPU/GPU parallelization 與原始 solver 數值等價。

本次完成的是依固定 silk.html blob 將主要 project-relevant functions 的數學式、資料契約及執行順序補入 SILK_REF；不是完成 DirectX 11.1 程式碼，也不是視覺或效能等價驗收。

## 8. 來源網址

- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- 最後 SILK_REF 文件 commit：https://github.com/einekuhmachtmuh/silk/commit/f9cfa9ecf82ddad885707260cde9d83e3a253435
- SILK_REF.md：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md
- LAST_WORK_REPORT.md：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/LAST_WORK_REPORT.md
- silk.html：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- NAMING_CONVENTIONS.md：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md
- GITHUB_MARKDOWN_LATEX_RULES.txt：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/GITHUB_MARKDOWN_LATEX_RULES.txt
