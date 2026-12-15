# LAST WORK REPORT

Date: 2026-12-15
Branch: `native-d3d11-foundation`

## 1. 任務與基準

本次工作依使用者要求，繼續深化 `docs/SILK_REF.md)：聚焦 `silk.html` 的執行語意、數學運算、Three.js r174 的實際 API 呼叫路徑，以及它們對 native C／HLSL 實作的意義。不修改 runtime source。

工作開始時 branch HEAD：`bcf732a55edbefa42977be764cbb5e915a3b3ae7`。
本次工作開始時 `silk.html` blob：`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`。
`silk.html`：43,937 lines、1,935,711 characters。

先讀取既有 `LAST_WORK_REPORT.md`、`SILK_REF.md`、`SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md`、`NAMING_CONVENTIONS.md`、`GITHUB_MARKDOWN_LATEX_RULES.txt)，再讀取 branch 最近提交紀錄。上一輪之後、HEAD `264dab3` 之後的四個相關文件提交為：

- `fe49aa5f2d50c1c1415b7801518a3b0a511314ac`：深化 silk／Three.js 執行分析。
- `313dda86c846a28baf9c0a824f33f1bf9578cf58`：加入 Three.js r174 官方 source index。
- `bcc938b6b5285d9a9e37a215a7f6cbea8f496faa`：釐清審計範圍及未完成事項。
- `bcf732a55edbefa42977be764cbb5e915a3b3ae7`：修正 Three.js 審計段落的 display math delimiters。

另以 GitHub compare 核對 `9e9e2af8ba9106df8383d581d03a74427c01a3a6` 至本次工作開始 HEAD 的差異：變動只涉及 docs；`silk.html` 及 native C／HLSL 原始碼未變。故原始碼基準仍可用該 commit 識別。

## 2. 本次實際核對

### 2.1 silk.html 全檔結構

重新取得完整 `silk.html`，建立全檔 line／script／selector／external-resource inventory，並依下列區段核對既有應用程式分析：

- 1–1,400：HTML、CSS、UI markup。
- 1,401–38,341：Three.js r174 inline bundle。
- 38,342–38,600：`createTextiles` procedural texture generator。
- 38,601–41,536：scene、geometry、materials、shader、render target、tear relief、yarn shadow。
- 41,537–43,888：音訊、camera、pointer、ray picking、物理、animation。
- 43,889–43,937：Cloudflare challenge／beacon。

頁面共有六個 script elements，五個 inline、一個 Cloudflare Insights module script。自製 app script 未發現 `new Worker` 或 `OffscreenCanvas`；原始 cloth／skirt CPU solver 在 main JavaScript thread 執行，沒有 WebGL compute shader dispatch。

### 2.2 Three.js r174

對 bundle 建立完整 export／declaration inventory：

- 419 export entries。
- 526 named function declarations。
- 173 named class declarations。
- 自製 app 直接引用 38 個不同的 `THREE.*` APIs。

追蹤並核對對 silk 執行結果有直接影響的核心呼叫路徑：scene／camera transforms、orthographic ray creation、Raycaster／Mesh.raycast、barycentric interpolation、camera-facing drag plane、normal generation、BufferAttribute version／update ranges、WebGL buffer upload、render-list sorting、transparent DoubleSide two-pass、render-target 與 texture update。

另外取得並核對 Three.js 官方 `r174` source files 共 19 項，涵蓋 Object3D、Camera、OrthographicCamera、Raycaster、Ray、Plane、Mesh、Triangle、BufferGeometry、BufferAttribute、WebGLAttributes、WebGLGeometries、WebGLBindingStates、WebGLRenderLists、WebGLRenderer、WebGLPrograms、WebGLTextures、WebGLShadowMap、RenderTarget。官方 source links 已列入 `SILK_REF.md`。

### 2.3 重要補充發現

Three.js r174 的 `Mesh.raycast()` 即使在 mesh 設定 `frustumCulled=false` 時，仍會先使用 `geometry.boundingSphere` 作 ray-sphere broad phase。原始 app 的一般 `physics()` 會改動 cloth position array 並設 `needsUpdate=true`，但不會同步重算 bounding sphere；`computeVertexNormals()` 亦不會自動更新 bounds。這在變形超出舊 sphere 時可能造成 picking false negative。這是靜態程式路徑推論，尚未證明預設操作幅度一定觸發。

同時補充核對：

- `BufferAttribute` 的既有 array byte length 改變時，r174 `WebGLAttributes.update()` 會丟出 resizing unsupported error。
- `DynamicDrawUsage` 是 usage hint；本頁 app 未對 attributes 使用 `addUpdateRange()`，一般 dirty attribute 走整個 typed array upload。
- `devicePixelRatio` 被限制在 2；canvas antialias 不代表 offscreen render target 也有 MSAA，原始 yarn target 的 samples 預設為 0。
- 內建 `WebGLShadowMap.enabled` 預設 false；原始 yarn shadow 是自建 render-target pass。
- opaque／transparent render-list sorting 的 comparator 次序與方向已補充。
- camera-facing drag plane 的 `Plane.setFromNormalAndCoplanarPoint()`／`Ray.intersectPlane()` 交點公式已補充。

native 對照只用於確認對應的資源與執行責任，沒有把 native 的既有演算法誤當成 HTML 原始語意。

## 3. 文件變更

1. `docs/SILK_REF.md`
   - 更新本次工作開始時 HEAD 與原始碼基準 HEAD。
   - 補入 Three.js app-facing function call chain。
   - 補充 camera drag plane、buffer resize、pixel ratio、MSAA、shadow map、render sorting。
   - 補入 dynamic cloth bounding sphere 與 ray-picking 的潛在 false-negative 分析。
   - 補入全檔結構盤點及明確審計界線。
   - 擴充 Three.js 官方 r174 source index。

2. `docs/SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md`
   - 在 §10.1 加入 `Mesh.raycast()` boundingSphere broad-phase、動態 geometry bounds 可能過期的限制。
   - 在 §16.4 將 boundingSphere／boundingBox 狀態加入效果診斷觀測項目。
   - 此修改同步更新了另一份基於原始碼的分析文件，避免同一個 ray-picking 行為在兩份 docs 中描述不一致。

3. `docs/LAST_WORK_REPORT.md`
   - 本檔本次以完整新內容取代，不 append 舊報告。

沒有修改 C、HLSL、shader、build script 或其他 runtime source。命名規則及 LaTeX 規則文件僅讀取，未修改。

## 4. 格式與版本驗證

本次更新後的文件：

- `SILK_REF.md`：688 lines；inline math 開啟／關閉 delimiter 各 90；display math delimiter lines 78（39 pairs）；沒有單獨一個 `$` 的 display delimiter。
- `SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md`：813 lines；inline math 開啟／關閉 delimiter 各 228；display math delimiter lines 52（26 pairs）；沒有單獨一個 `$` 的 display delimiter。
- `silk.html` blob 仍為 `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`，未修改。
- `NAMING_CONVENTIONS.md`、`GITHUB_MARKDOWN_LATEX_RULES.txt` 未修改。

本次文件提交：

- `SILK_REF.md` 深化及 function call chain：`29d7642547fe1e311d2929cd9095763fdb6a8afb`。
- `SILK_REF.md` baseline／scope wording：`65eaaa7c7a4f6b29674fb218b970ca01a042df74`。
- `SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md` picking bounds caveat：`a089b5e52e736457c0460913a07a1ee0c9f85f19`。

## 5. 未完成事項與限制

**本次仍未完成使用者要求的 exhaustive review，不能宣稱已逐行人工審閱整份 silk.html，也不能宣稱已逐函式審計整個 Three.js bundle。**

具體而言：

- 已取得及結構掃描全部 43,937 行，並依責任區段核對 app 程式及其流程；但未人工逐行閱讀每一行 HTML／CSS／bundle。
- 已盤點 419 exports、526 named functions、173 classes，並深入核對 app 直接使用的 38 個 API 與其核心可達呼叫路徑；但未逐一審閱所有 526 個函式、全部 class methods、anonymous／arrow functions 及未被 app 使用的引擎子系統。
- 沒有 source map，bundle 內部 symbol 多為縮寫；因此完整函式審計需要按 Three.js 子系統逐批展開，不能以 API inventory 取代。
- 未執行 build、runtime test、browser visual comparison、GPU capture、profiling 或 benchmark。bounding sphere 的 picking 風險目前是靜態分析結果，尚無實機觸發證據。

若要真正完成使用者要求的 exhaustive audit，後續必須分批逐一審閱 Three.js bundle 的所有 class／function，並對整份 HTML／CSS 做人工逐段核查；在完成前應保留上述限制，不得把本次 app-facing audit 說成完整 bundle audit。

## 6. 參考網址

- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- SILK_REF：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md
- HTML execution analysis：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md
- Source page：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- Three.js r174 source：https://github.com/mrdoob/three.js/tree/r174/src
