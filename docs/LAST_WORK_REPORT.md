# LAST WORK REPORT

Date: 2026-12-15
Branch: native-d3d11-foundation

## 1. 本次任務與來源基準

本次工作依專案要求，重新閱讀既有 LAST_WORK_REPORT.md，並讀取 SILK_REF.md、SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md、NAMING_CONVENTIONS.md 及 GITHUB_MARKDOWN_LATEX_RULES.txt。分析以 branch native-d3d11-foundation 在本次工作開始時的 HEAD 為準：

- Branch 起始 HEAD：7bf40dd19b9ecd4ce90ba38c65670473c37a717f
- silk.html blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec
- silk.html：43,937 lines、1,935,711 characters
- Third-party engine：Three.js r174

本次焦點限於 silk.html 的原始語意、應用程式函式的數學實作與實際呼叫流程，以及 app 直接使用之 Three.js r174 方法的底層責任。不以過往測試結果或 native branch 既有功能作為判斷 silk.html 語意的依據。

## 2. silk.html 全檔結構及 app function inventory

重新取得原始 silk.html，確認頁面含六個 script elements，其中五個 inline，另有 Cloudflare Insights module script。區段如下：

- Lines 1–1,400：HTML、CSS、UI markup。
- Lines 1,401–38,341：inline Three.js r174 bundle，將引擎暴露為 window.THREE。
- Lines 38,342–38,600：createTextiles procedural texture generation。
- Lines 38,601–41,536：renderer、scene、geometry、material、shader、skirt simulation、tear relief、yarn shadow。
- Lines 41,537–43,888：audio、camera、pointer events、ray picking、garment physics、reflex、animation。
- Lines 43,889–43,937：Cloudflare challenge／beacon，與 3D garment semantics 無關。

對 app 區段建立 named function／arrow function 靜態 inventory，得到 157 個具名 function declarations、28 個 arrow-function declarations。app 直接引用 38 種不同 THREE.* APIs，共 200 次引用。這些數字是語法及 API inventory，不代表每個函式所有分支都已形式化證明。

本次選取並拆解的 project-relevant function groups：

1. Procedural textiles：createTextiles、tile、texture、stroke、brushedWool、random。
2. Renderer／materials／yarn shadow：renderer IIFE、updateEdgeShadow、skinUniforms、surfaceMaterial、yarnShadows IIFE、renderShadow。
3. Body／leg profiles：curveSlopes、sampleCurve、sampleProfile、torsoSection、pelvicSurface、halfPelvis、stanceHeight、inguinalRecess、adductorWidth、legCenter、halfDepth、thighSurface、cutHeight、courseOffset、courseHeight、courseAtHeight、legAzimuth、legPoint、legSectionPoint。
4. Grid／stocking／rise topology：closeNormalSeam、grid、briefWaist、riseHeight、tightsForm、tightsSupport、tightsGeometry、createLeg、riseStitches、joinKnitNormals。
5. Pelvic saddle／briefs／skirt geometry：abdomenAzimuth、saddleRail、saddleCrown、saddleNormal、saddleSection、acrossSaddle、saddleRow、sew、bind、foldDepth、pleating、waistFit、fittedPleat、waistbandTop、waistSeamHeight、waistbandEase、waistRadius、waistSupport、fittedWaistRadius、updateHemFacing、hemAttachment、abdomenChart。
6. Dress collision hull：dressHull、sample、deposit。
7. Skirt simulation：link、updateAir、begin、pinPosition、collide、step、unwrap、separatePanels、flush。
8. Camera／ray／pull：positionCamera、constrainFocus、updateLens、resize、zoomAnchor、placeZoom、zoomAt、updateRay、hitCloth、parkPatch、risePatch、beginGrab、legPatch、startOrbit、capturePointer、targetFromVector、finishOrbit、release。
9. Stocking／body collision：clearLegSurface、clearPatchFaces、physics。
10. Load response／normal／strain：poseTravel、setLegPose、tickReflex、settleReflex、updateContactSkin、updateMeshStrain。
11. Frame orchestration：animate。

另將 settings／swatches、background music、glove helper、tear／repair 及展示 UI 分類為不需移植的功能；這不代表可以刪除被上述主要流程共用的數學函式或資料。

## 3. 數學模型與實際資料流

### 3.1 Profile 與 parametric body geometry

curveSlopes 先計算 profile 相鄰區間的 secants；內部斜率在 secants 異號或任一為零時設為零，否則採 interval-width weighted harmonic mean。sampleCurve 以 cubic Hermite basis 在相鄰 landmarks 間取樣。這是局部 shape-preserving tangent limiter，不構成任意輸入下的全域無自交保證。

thighSurface 等函式以角度／高度參數產生腿部截面及局部形狀場；pelvicSurface、halfPelvis、saddleRail 等建立骨盆、腿根與 rise 的接續曲面。legSectionPoint 以最多六次 fixed-point correction 逼近指定高度截面；有限迭代次數不是全域收斂證明。

### 3.2 Grid、UV charts 與 rise physical topology

grid 建立 indexed triangles、position 及 UV；它本身不會把不同 UV chart 的重合點自動焊接。tightsGeometry 建立左右腿 charts 和跨 rise bridge bands。riseStitches 以 rest-space position 分量量化至 1e-5 後建立代表節點，再依實際 triangle edges 建 graph adjacency。joinKnitNormals 將 incident triangles 的未正規化 face cross products 累加，之後同步寫回所有 UV copies。

因此 UV seam、physical stitch graph、normal seam 三者是不同資料關係。僅用 BufferGeometry.computeVertexNormals() 無法替代跨 chart 的物理焊接及 joined-normal aggregation。

### 3.3 Skirt rest geometry、collision hull 與 solver

fittedPleat 建立預設 pleated skirt，包括 angular sectors、fold ridge／gutter、waist fit、hem depth 及 support envelope。dressHull 從 briefs／stocking geometry 建 polar height-radius contact envelope，sample 查詢接觸界面，deposit 接收拉動中的 stocking contact／stress。

drape 使用比 render mesh 稀疏的 simulation nodes，以 Verlet-like integration 更新位置，再以三輪 sequential PBD length constraints、pin constraints 及 radial collision 更新狀態；flush 將 simulation nodes 映射回高解析度 render mesh，並更新 normals／hem state。三輪 PBD 是有限次序列投影，不是全域精確約束解。

### 3.4 Stocking pull 與 collision

hitCloth 以 Raycaster 對可互動服裝 objects 做 nearest-hit selection。beginGrab 將 hit point 轉入 body local space，以 triangle barycentric／UV 建立 patch，並建立 camera-facing drag plane。一般 legPatch 依局部 UV 權重選取 nodes；risePatch 沿跨 chart stitched graph 選取 shared nodes。

physics(dt) 包含 spring／neighbor coupling、damping／integration、own-leg／peer-leg radial projection；一般 patch 額外經 clearPatchFaces 執行 face-interior correction。clearPatchFaces 以 quad edge midpoints 及 triangle centroids 做有限次 serial in-place correction，最多三輪，並非 continuous collision detection。copy synchronization、seam update、dressHull.deposit 及 GPU attribute dirty marking 均有先後依賴。

### 3.5 主 frame 資料流

animate 使用 requestAnimationFrame，處理 hidden document、display dt、idle frame gate 及 camera smoothing。物理固定步長為 1/90 s。每個 fixed substep 的順序為：

1. dressHull.clear()
2. physics(step)：更新 tights patch、collision 及 dressHull contact deposit。
3. drape.step(step, …)：讀取同一 substep 剛更新的 contact field，再更新 skirt simulation。
4. accumulator 扣除 step。

完成所有 substeps 後才呼叫 drape.flush()；之後更新 body world transform、contact skin、strain、cloth normals／joined normals、yarn shadow dirty state，最後 renderer.render(scene,camera)。

clear → tights physics／deposit → skirt step → flush 的資料時序不可任意交換。將兩個 solver 平行化時，必須保留讀取的是哪一 substep 的 contact field，不能只以同步呼叫完成作為等價證明。

## 4. Three.js r174：app 真正使用的底層方法

### 4.1 Scene graph 與 camera

直接 API 清單共 38 種，包含 Scene、Group、OrthographicCamera、Vector2、Vector3、Matrix4、Quaternion、Plane、Raycaster、Triangle、MathUtils、BufferGeometry、Float32BufferAttribute、BufferAttribute、Mesh、ShaderMaterial、CanvasTexture、TextureLoader、DataTexture、WebGLRenderTarget、DepthTexture、WebGLRenderer 及 glove helper 相關型別。

Object3D.updateMatrixWorld 以 parent world matrix × local matrix 更新子節點；Camera 另更新 matrixWorldInverse。OrthographicCamera.updateProjectionMatrix 依 bounds、zoom、near／far 建立 projection matrix；zoom 改變 orthographic span。Vector3.applyMatrix4 是 homogeneous point transform，transformDirection 是 3×3 direction transform 並 normalize，applyQuaternion 依 unit quaternion 旋轉；三種 operation 不可混用。

### 4.2 Raycaster、Mesh.raycast 與 barycentric

Raycaster.setFromCamera 在 orthographic branch 將 NDC 位置 unproject 成 ray origin，direction 由 camera world direction 取得，因此各螢幕位置的 ray direction 平行。intersectObjects(recursive=false) 不遍歷 children，結果依 world hit distance 遞增排序。

Mesh.raycast 先測 geometry.boundingSphere，再把 ray 轉 local space；若 boundingBox 已建立才額外做 ray-box test；最後線性掃描 indexed／non-indexed triangles，遵守 groups、drawRange、material side。該路徑沒有 BVH。frustumCulled=false 只影響 renderer frustum culling，並不略過 Mesh.raycast 的 boundingSphere broad phase；若動態 vertex 已超過舊 sphere，可能導致 picking false negative。這是靜態程式路徑風險，不能未經量測就宣稱預設情境必然觸發。

Triangle.getBarycoord 使用 Gram determinant，僅在 denominator 精確等於 0 時判定退化，沒有 epsilon threshold。Ray.distanceToPlane 在 ray 與 plane 平行時，只有 origin 已落在 plane 才回傳 0；交點在 ray 後方則回傳 null。這些邊界條件直接影響 pull hit 與 drag plane。

### 4.3 Geometry attributes 與 GPU buffers

BufferGeometry.computeVertexNormals 在 indexed geometry 對三角形未正規化 face cross products 做頂點累加再 normalize，故為 area-weighted normals；non-indexed path 則給每個 triangle 三個獨立 vertices 寫入相同 face normal。

BufferAttribute.needsUpdate=true 只增加 version，不會即時執行 GPU upload；DynamicDrawUsage 是 usage hint。WebGLGeometries／WebGLAttributes 在 renderer 更新 geometry 時依 version 同步資源；首次建立以 bufferData，之後更新以 bufferSubData。本 app 未使用 addUpdateRange()，所以 dirty attributes 的更新通常是完整 array。既有 attribute 的 array.byteLength 改變，r174 會 throw，不會自動 resize。WebGLBindingStates 負責 VAO、index buffer 與 vertex attribute binding，不負責布料運算。

### 4.4 Shader、render lists、透明雙面與 texture

ShaderMaterial 預設 forceSinglePass=true；silk app 對 stocking material 明確設 forceSinglePass=false。對 transparent + DoubleSide + forceSinglePass=false，WebGLRenderer.renderObject 先以 BackSide draw，再以 FrontSide draw，最後還原 DoubleSide。app 另設定 depthWrite=false 並以兩腿 renderOrder 1／2 管理疊合。WebGLRenderLists 以 object-level comparator 排序，並非透明 mesh 內逐 triangle 排序。

WebGLPrograms 收集 shader parameters 並建立 program cache key；WebGLProgram 生成 prefix／defines、compile／link vertex 與 fragment shader。CanvasTexture 會使 texture version dirty；DataTexture 接受 typed pixel data；DepthTexture 是 depth format，不是一般 RGBA color texture。RenderTarget 預設 samples=0，故 yarn shadow target 沒有 MSAA；canvas context antialias 不能推導成 offscreen target 也有 MSAA。

yarnShadows 為每條腿建立 caster scene、render target 及 depth／coverage map，透過 dirty version 與 light state 決定是否重繪。完整絲襪狀態仍需要 intact-yarn coverage／skin shadow；依賴 tear opening 的 loose/frayed yarn 增量才可隨 tear 功能一起排除。

## 5. 原始頁面語意與專案需求的差異

- 原始 HTML 初始 hosiery denier 是 20，elastic 是 65；專案固定黑色 120D，故 120D 是明確覆寫，不是原始初始值。預設彈性 65 保留。
- 原始右鍵操作 orbit；中鍵或 Alt+左鍵為 camera gesture。專案要求右鍵沿 camera horizontal／vertical basis 平移，是刻意變更 control mapping，不可說成完全照搬 HTML。
- 原始 yaw 可持續旋轉，但 pitch clamp 約為 [-0.13, 0.17] radians；專案希望 pitch 儘可能自由，亦是有意放寬限制。
- 原始手套 mesh 只提供視覺回饋；真正 pull 由 ray hit、barycentric／UV、drag plane 及 patch solver 實現。可不移植手模型，但不可刪除 hit-to-patch mapping。
- 原始 tear threshold 會觸發 tear 狀態轉移；移除 tear branch 後，仍需保留 pull tension／strain response，並確認不殘留因 tear threshold 而中斷拉扯的狀態。
- 背景音樂與 cloth drag／contact sound effects 是獨立路徑。專案明確移除背景音樂，不應擴大解讀為也必須移除拖曳音效；tear 專用 rip cue 可隨 tear 排除。
- 原始內嵌 cloth／skirt solver 在 main JavaScript thread；Three.js GPU 負責 shader rasterization、texture sampling 及 yarn shadow render pass。原始 app 沒有 WebGL compute cloth dispatch，也未見 app 建立 Worker 或 OffscreenCanvas。

## 6. 文件變更

1. docs/SILK_REF.md
   - 新增 §9.12：依專案需求分類的 app function groups、數學責任與移植範圍。
   - 新增 §9.13：Three.js r174 實際使用方法與底層執行路徑。
   - 補入 157 named functions、28 arrow-function declarations、38 THREE APIs 的範圍盤點與限制。
   - 修正起始 HEAD、補入 Raycaster API、animate frame orchestration、yarn shadow function。
   - 補全 Three.js r174 official source index，包含 Matrix4、Vector3、ShaderMaterial、WebGLProgram、WebGLRenderTarget、RenderTarget、Texture、CanvasTexture、TextureLoader、DataTexture、DepthTexture 等。

2. docs/SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md
   - 更新起始 HEAD。
   - 同步 app function inventory 及 Three.js selected call-path 的審計邊界。
   - 更新結論，避免將 selected app/API path review 寫成整份 bundle exhaustive audit。

3. docs/LAST_WORK_REPORT.md
   - 本檔本次以完整內容取代，不 append 舊報告。

未修改 C、HLSL、shader source、build scripts 或 silk.html。NAMING_CONVENTIONS.md 與 GITHUB_MARKDOWN_LATEX_RULES.txt 僅作為規範讀取，未修改。

## 7. 格式、檔案版本與未完成範圍

本次文件更新後：

- SILK_REF.md：804 lines、62,577 characters。
- SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md：815 lines、55,603 characters。
- SILK_REF.md inline math opening／closing delimiters 各 90；display math delimiter lines 78（39 pairs）。
- SILK_REF.md 的 38 種 API 清單及 29 個 Three.js r174 source links 經重新讀取核對。
- silk.html blob 仍為 3d303ec2fd11c47990f9ad715b72a2d09ec246ec。
- NAMING_CONVENTIONS.md 與 GITHUB_MARKDOWN_LATEX_RULES.txt 未修改。

本次文件更新 commits：

- SILK_REF.md：51a4483ff87b66f1cd3de83525259582ca54fb0f
- SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md：c9fd9ae3a8fa444a1860d9d898f28dd011bdfd30

**未完成且不可宣稱完成的部分：**

- 本次依專案需求選取並追查 app 相關函式與實際可達的 Three.js r174 methods；尚未逐一人工審閱 bundle 內全部 526 個 named function declarations、全部 class methods、anonymous／arrow functions 或 419 exports。不得宣稱完成整份 Three.js bundle 的 exhaustive function audit。
- 已取得並分段核對 43,937 行 silk.html，並建立 function/API inventory；不代表已人工逐行審閱整份 HTML、CSS 與第三方 bundle 的每一行，也不代表所有函式分支均已形式驗證。
- 本次未作 browser visual comparison、frame capture、GPU profiling 或 benchmark。因此文中數值與等價性判斷是依固定 blob 與官方 r174 原始碼作靜態分析；不能代替實際影像與效能量測。
- Mesh.raycast boundingSphere 可能過期的風險是靜態路徑推論；預設操作是否實際觸發仍未證明。

## 8. 來源網址

- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- silk.html：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- SILK_REF.md：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md
- HTML execution analysis：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md
- Naming conventions：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md
- GitHub Markdown LaTeX rules：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/GITHUB_MARKDOWN_LATEX_RULES.txt
- Three.js r174 source tree：https://github.com/mrdoob/three.js/tree/r174/src
