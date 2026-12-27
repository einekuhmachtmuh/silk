# silk.html 執行流程與渲染運算完整分析

## 1. 分析目的、範圍與證據界線

本文以指定 branch 的 silk.html 為唯一執行行為基準，依文件載入順序、初始化依賴、互動事件、模擬更新及最終渲染順序，說明應用程式底層實作。分析分成兩條主線：

1. **執行流程**：何時建立資源、資料如何流動、使用者事件如何形成幾何或物理狀態更新，以及每個 frame 最後做哪些 GPU 工作。
2. **數學與渲染運算**：曲面參數化、插值、幾何法線、接觸投影、彈簧／阻尼、Verlet／PBD、貼圖 coverage、各向異性反射及陰影。

本次不比較 native branch 的 C／HLSL 實作，也不從 branch 的其他程式碼推論 HTML 行為。test11 相關內容只記錄 HTML 實際採用的接觸修正流程，不把畫面觀察當成已證明的幾何根因。

### 1.1 本次核對的來源版本

- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- 本次分析起始 HEAD：7bf40dd19b9ecd4ce90ba38c65670473c37a717f
- 原始頁面：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- silk.html blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec
- 原始檔案大小：43,937 行、1,935,711 字元。
- GitHub Markdown 數學表達式排版依據：`docs/GITHUB_MARKDOWN_LATEX_RULES.txt`；本文公式使用的分隔符應依該檔記錄的 GitHub 官方語法。

上述 HEAD 是本次讀取時的 branch commit；頁面及文件 blob SHA 用來識別分析所依據的具體內容。若 branch 後續移動，應以 blob SHA 判斷本文是否仍與原始 HTML 相符，而不能只看 branch 名稱。

### 1.2 檔案內部區段及分析界線

| 區段 | 行數 | 實際責任 |
|---|---:|---|
| HTML／CSS／UI markup | 1–1,400 | 顯示容器、操作面板、控制項、提示、音訊元素及版面 |
| Three.js r174 打包程式 | 1,401–38,341 | 第三方 WebGL 引擎本體，最後將引擎暴露為 window.THREE |
| 自製材質貼圖生成 | 38,342–38,600 | Canvas procedural textures、重複取樣與 anisotropy |
| 自製場景、模型、shader、短裙及輔助陰影 | 38,601–41,536 | renderer、parametric geometry、材質、collision hull、CPU skirt solver、tear relief、yarn shadow |
| 自製聲音、互動、物理及主動畫迴圈 | 41,537–43,888 | cloth sound、camera、ray picking、grab patch、collision、reflex、UI、frame update |
| Cloudflare 注入程式及 beacon | 43,889–43,937 | 瀏覽器 challenge iframe 與 analytics beacon，不屬於模型或布料模擬 |

Three.js 區段約 36,941 行，是打包的第三方引擎程式，不是 silk 的應用程式演算法。本文界定應用程式呼叫它的入口、資源及執行責任，但不把第三方 bundle 的每個內部 WebGL API、shader compiler、buffer binding、state cache 或 renderer branch 偽稱為已逐函式審計。這是本文的明確範圍限制；不可將對應用程式流程的完整追蹤，誤讀成對 Three.js 36,941 行第三方實作逐行驗證。

本次另對自製 app 區段建立 named-function／arrow-function inventory，並以專案需求篩選幾何、stocking、skirt、collision、camera、picking、shader、buffer、texture 及 render-target 路徑；app 區段靜態解析結果為 157 個具名 function declarations、28 個 arrow-function declarations，直接引用 38 種 THREE.* API。這些數量是範圍盤點，不代表所有函式的每條分支都經人工形式驗證。SILK_REF.md §9.12–9.13 另外追查這些 app 呼叫實際進入的 Three.js r174 methods／internal functions，並附官方 r174 source links。完整 bundle 中 526 個具名 functions、class methods、anonymous functions 及不被 app 呼叫的子系統仍未逐一人工審閱；此處不能稱為全 bundle exhaustive function audit。

本文件只分析原始 silk.html 的行為，不負責比較 native C／HLSL。針對 native 專案的語意映射，以及 silk 實際使用的 Three.js r174 API 呼叫鏈與相關 renderer 內部流程，補充見 [SILK_REF.md](SILK_REF.md) 第 9 章。該章只審計 app-facing API 與其必要執行路徑，不代表逐函式審閱整個第三方 bundle。

## 1.3 符號、座標及計算責任

模型空間以三維分量有序組表示位置及向量：$`p=(p_x,p_y,p_z)`$。二維參數或螢幕位置以有序對表示：$`u=(u_1,u_2)`$。向量加法、純量乘法、內積、外積及範數分別記為 $`a+b`$、$`\lambda a`$、$`a\cdot b`$、$`a\times b`$ 及 $`\lVert a\rVert`$；非零向量的單位化為 $`\hat a=a/\lVert a\rVert`$。若範數為零，必須使用本文對應段落明列的 fallback，不定義零向量的單位化。

本文以 $`u,v`$ 表示曲面參數，$`i,j,k`$ 表示離散頂點、網格列／行或樣本索引，$`t`$ 表示插值參數或時間，$`n`$ 表示表面法線，$`d`$ 表示位移，$`w`$ 表示權重。不同段落會重新指出其索引範圍與含義。模型座標的數值單位是頁面自訂的 model-space unit；原始碼沒有提供可普遍套用的公尺／公分換算，因此本文不擅自換算成實際長度。

本頁的主要計算責任如下：

- JavaScript／CPU：建立參數曲面與 mesh topology、產生 texture canvas、更新 tights geometry、執行 tights contact／grab solver、執行 skirt drape PBD、計算法線、更新 typed arrays 及觸發 GPU buffer upload。
- Three.js／WebGL：管理 scene graph、camera、材質及 GPU resources，提交 draw calls，執行 vertex／fragment shader，並提供 render target、depth texture、texture sampling 與 rasterization。
- GPU shader：執行皮膚、絲襪、短裙、binding、hem facing 的 per-vertex／per-fragment 顯示運算及 yarn shadow pass。布料拉扯與短裙的 constraint solver 並不是 GPU compute shader。

## 2. 文件載入與初始化總流程

### 2.1 HTML 與頁面元件

文件根節點標記為 `lang="zh-CN"`，viewport 設定為 `width=device-width,initial-scale=1,viewport-fit=cover`，頁面標題為「Filament · 织物实验室」。唯一的 style block 定義 124 組 CSS selectors；全頁使用 CSS custom properties、DM Sans／系統字型、深青色 full-viewport stage、glass panel、topbar／dock、material dialog 及 toast。CSS 按 max-width 640／420／390／360 px、max-height 480 px、hover capability、coarse pointer 及 prefers-reduced-motion 調整版面與互動顯示。stage 高度以 100vh 與 100dvh fallback，fullscreen API 不可用時另有 expand-fallback class。focus-visible、ARIA roles／labels、hidden state 及 reduced-motion 規則是 UI 行為的一部分。

應用程式本身的 Three.js bundle 與自製 JavaScript 都內嵌在 HTML；沒有以外部 script src 或 stylesheet link 載入 app code。不過文件尾端另有 Cloudflare challenge script／iframe，且載入外部 Cloudflare Insights beacon，不能概括成整份 HTML 完全沒有 external script。獨立相對路徑資產包括 favicon、apple touch icon、support QR 及背景音樂檔；photo／grain／dermis 與衣料 tile 的貼圖另在應用程式 script 中以 data URI 或 CanvasTexture 建立。

#stage 是主要 viewport，#scene 是 Three.js WebGL canvas；scene canvas 設有 tabindex=0、操作說明 aria-label 及 data-engine="three.js r174"。材質 swatch 的 canvas 只繪製縮圖，不是獨立 3D scene。頁面另外有品牌與操作導覽、支援／QR 展示、help、材料選擇、settings、toast、error 及 immersive controls。

主要介面節點包括：

- #scene：3D renderer 的輸出目標，使用者的 ray picking 也以此 canvas 的座標建立。
- #exploreToggle、#support、#help：導覽展開、作者支援資訊及操作指南。
- #materialPanel、#stockingPanel、#skirtPanel：以 dialog／tablist／tabpanel 結構組織材質選擇。
- #strain、.meter、#condition：顯示拉伸程度及目前互動狀態。
- #zoomPanel、#magnification、#resetZoom：orthographic camera 的 zoom 與全景重置。
- #soundOn、#touchPulse：互動音效與振動回饋開關。
- #musicPlayer、#musicToggle：背景音樂播放控制。
- #stillAir、#sideLight：短裙 wind force 與 inspection lighting 控制。
- #unpin、#undoTear、#repair：當前抓取固定狀態、破損 undo 及 repair。
- #guide、#expand、#immersiveToggle：操作說明、fullscreen 及沉浸顯示。
- #toast、#error：狀態通知及錯誤訊息出口。

材質 dialog 初始為 open；絲襪及短裙各有四個預先宣告的 swatch buttons，縮圖 canvas 尺寸為 360×140。絲襪 denier range 為 8…120、預設 20；elastic range 為 20…95、預設 65。zoom range 為 1…8、step 0.01。設定面板另有 stillAir、sideLight、soundOn、touchPulse 及 musicToggle。絲襪／短裙的 swatch 節點雖然預先存在，其實際材質縮圖仍由初始化程式依 wardrobe 資料繪製。ARIA selected／pressed、focus、pointer capture、鍵盤及觸控處理均屬執行流程的一部分，不能只把頁面視為靜態 3D 圖。

### 2.2 引擎建立及 renderer 設定

第二個自製 script 先建立 THREE.Scene、THREE.OrthographicCamera、綁定 #scene 的 THREE.WebGLRenderer、body 這個 scene group，以及 createTextiles(renderer) 產生的 wardrobe texture。

renderer 初始化參數為 alpha、antialias、high-performance power preference，且 preserveDrawingBuffer 為 false。背景清除色為透明，輸出色彩空間指定為 sRGB。若 WebGLRenderer 建立失敗，頁面顯示啟用瀏覽器硬體加速及使用 Chrome／Edge 的錯誤訊息，然後重新拋出 exception；它不會在建立失敗後繼續進入一般 render loop。

相機初始範圍為左右各 2、上下各 1.4，near／far 為 0.03／25；後續 resize() 會依 stage aspect ratio 重設左右上下範圍。這是 orthographic projection，不是 perspective camera：zoom 改變的是垂直視野高度，而不是 camera-to-object distance。

### 2.3 初始化依賴順序

幾何之間不是任意建立。實際依賴順序為：

1. 建立 renderer、全域場景、基本 uniforms 及共同 shader source。
2. 建立 profile、torso／pelvis／thigh surface 的參數函式。
3. 建立兩條腿的 skin mesh 與 stocking mesh，並生成 rise stitch adjacency。
4. 由既有腿部幾何建立 yoke、saddle、briefs。
5. 建立 skirt collision hull；該 hull 依賴 modal briefs 與兩條 stocking mesh 的靜止三角形剖面。
6. 建立 short skirt mesh、pile shell、hem facing、waistband 及 abdomen。
7. 建立 skirt drape simulation，初始化 rest state，並先在重力下預模擬 208 個 1/90 秒 step。
8. 建立 tear relief、yarn shadow render targets。
9. 建立聲音及互動控制，建立 glove helper，建立 leg collider 與 reflex state。
10. 由 requestAnimationFrame(animate) 開始 frame loop。

其中 dressHull 的初始化發生在 briefs 與 tights 都建立之後，否則無法從它們的三角形面得到 lining radius；drape 又依賴已建立的 skirt geometry 與 dressHull。這是必要初始化拓樸，不可任意調換。

## 3. 程序化材質貼圖

### 3.1 共通 CanvasTexture

createTextiles(renderer) 以 2D canvas 畫出 tile，再將 canvas 包裝為 THREE.CanvasTexture。主要 tile 使用 RepeatWrapping，讓 UV 超出 $`[0,1]`$ 時週期性重複。anisotropy 依 renderer 支援上限裁切，通常最多 8；絲襪破損 mask 的 anisotropy 上限另為 4。

Canvas texture 的圖案建立在 CPU，後續由 Three.js 將 texture 上傳至 GPU。這些 CanvasTexture 並不是每個 fragment 重新生成圖案。

### 3.2 魚網與蕾絲

魚網 tile 為 256×256，先填黑色，再用兩組斜率相反的直線畫出交錯網格，並在週期邊界與中心 junction 畫橢圓節點。網格線先畫暗線，再疊加較窄的亮線，讓高倍率 zoom 下仍可分辨線股。

蕾絲 tile 為 512×512。先畫細密斜網，再用 Bézier path 建構葉片、花瓣、葉脈及花心。圖案透過周圍偏移的重複繪製，讓 tile 邊緣接合；兩條 strand 的起始偏移不同，花朵尺度亦不同。絲襪 shader 另設定 repeat 數量，而不是把蕾絲 tile 的單一像素尺寸當成世界長度。

### 3.3 格紋與刷毛羊毛

tartan tile 以 256×256 pixel buffer 逐點產生。半組 warp sett 由固定的 count／dye 列表構成，再反轉鏡像形成完整週期。每個 texel 根據 $`(x+y)\bmod 8`$ 選擇 warp／weft 的混合比，並加入像素奇偶造成的微小 nap 偏移。這是程式化格紋，不是外部照片。

brushed wool tile 為 512×512。它先以固定 seed 的 32-bit linear congruential generator 產生可重現的 pseudo-random sequence，再根據 warp、weft 的週期函數建立底層色彩；其後繪製 17,500 條具曲率的 fibre stroke，其中最後 1,250 條使用更長、更亮的 raised-fibre 分布。纖維若跨越 tile 邊界，會複製到相對邊界，避免 repeat 時出現斷線。RGB channel 被 shader 分別用來表示 yarn tone、pile height、raised fibre／coverage 類資訊；其真正使用方式依 flannel() 及 skirtPile shader 而定。

### 3.4 wardrobe 與初始材質

wardrobe 回傳 brushed wool、四種 stockings 及四種 skirts。初始 fabric state 為：

- stocking color index：0（墨黑）
- skirt index：0（墨黑雙線百褶短裙）
- denier：20
- elastic：65

四種絲襪分別為墨黑、珍珠白、黑色細網格、白色蕾絲提花；後兩者引用魚網／蕾絲 map。四種裙料分別為墨黑雙線、灰藍格紋、紅黑格紋、白色。這是原始 HTML 初始值；控制面板仍容許使用者修改 denier、elastic 及材質樣式。

## 4. 共用座標、曲線及幾何基礎

### 4.1 Hermite interpolation 與內部 tangent limiting

腿部 profile、torso sections、thigh arch、leg opening、folds 及 seat sections 都以離散 landmark 建立，再使用共通 curveSlopes() 和 sampleCurve() 取得連續曲線。

令 landmark 為 $`(x_i,y_i)`$，其中 $`x_i`$ 嚴格遞增。相鄰 secant slope 定義為 $`a_i=(y_i-y_{i-1})/(x_i-x_{i-1})`$ 及 $`b_i=(y_{i+1}-y_i)/(x_{i+1}-x_i)`$。若兩側 slope 符號不一致或任一為零，節點 tangent 設為零，避免局部反向過衝；否則使用 weighted harmonic mean。令 $`h_0=x_i-x_{i-1}`$、$`h_1=x_{i+1}-x_i`$、$`w_0=2h_1+h_0`$、$`w_1=h_1+2h_0`$，則：

$$m_i=\frac{w_0+w_1}{w_0/a_i+w_1/b_i}$$

對被插值的 ordinate（k>0），兩端 tangent 採相鄰單側 secant；資料第 0 欄是獨立變數，其 tangent 在程式中回傳 0，且 sampleCurve() 不以它作為 ordinate。內部節點採 weighted harmonic mean 並在相鄰 secant 反號或為零時設零 tangent，降低局部過衝；本文不把這個有限規則擴張成任意資料集的全域 shape-preserving 或曲率最小保證。

在區間 $`[x_i,x_{i+1}]`$ 內，令 $`h=x_{i+1}-x_i`$、$`t=(x-x_i)/h`$、$`q=t^2`$，並將 t 裁切到 $`[0,1]`$。取樣值為：

$$f(x)=(2t^3-3t^2+1)y_i+(t^3-2t^2+t)hm_i+(-2t^3+3t^2)y_{i+1}+(t^3-t^2)hm_{i+1}$$

程式會先搜尋所在區間；若 x 在 landmark 外，t 會被 clamp，因此取值固定於端點，不外插。資料必須提供至少兩個不同 x 的有效 landmark，否則區間長度或 tangent 計算會退化；原始 profile 資料本身沒有重複 x。

### 4.2 smoothstep 與 Gaussian field

幾何過渡大量使用 cubic smoothstep。當 $`b>a`$ 時，令 $`t=\min(1,\max(0,(x-a)/(b-a)))`$：

$$S(a,b,x)=t^2(3-2t)$$

其一階導數在兩端為零，適合用來做區域權重淡入淡出；若 a=b，原始公式會除以零，因此呼叫端應保證上下界不同。頁面各主要呼叫使用不同且有序的界限。

局部形狀常用 Gaussian bell：對中心 c、寬度 w，$`G(x;c,w)=\exp(-((x-c)/w)^2)`$。這裡 w 必須非零且正值。它被用於膝蓋、肌肉、腰臀、摺線、材質噪聲及接觸區域的局部控制。

### 4.3 參數網格、triangle topology 與法線

grid(U,V,point,side) 對 $`u=i/U`$、$`v=j/V`$ 建立 $`(U+1)(V+1)`$ 個頂點。每個 quad 使用固定對角線分成兩個 triangle，頂點索引分別為 $`(a,a+1,b+1)`$ 及 $`(a,b+1,b)`$，其中 $`a=j(U+1)+i`$、$`b=a+U+1`$。特定腿部網格在 medial saddle 區會跳過指定 cells，避免保留應由中間 saddle mesh 接合的內側面。

UV 與位置是一對一 vertex attribute；同一個幾何位置若屬不同 UV chart，仍可以是不同 vertex。這是 stocking rise 需要額外 stitch identity 的原因。

每個 triangle 的未正規化面法線由兩條邊的外積得到。頂點法線由相鄰面法線累加後正規化。closeNormalSeam() 將週期 UV seam 的兩端 normal 相加，再共同正規化並寫回兩側；在指定 saddle columns，則將 x 分量設為零後正規化 y/z。這是 normal continuity 修整，不會合併 position vertex，也不會改變 triangle topology。

### 4.4 Barycentric interpolation

若 triangle 頂點為 $`p_0,p_1,p_2`$，點位於其平面內且權重非負時，其內點可表為：

$$p=\lambda_0p_0+\lambda_1p_1+\lambda_2p_2,\qquad \lambda_0+\lambda_1+\lambda_2=1$$

$`\lambda_i`$ 是 barycentric weights。原始碼在 ray hit 後用 Three.js Triangle.getBarycoord() 求權重；briefs、hem attachment、skirt pin 等也用相同概念將三角形表面點映射至來源幾何或 simulation nodes。退化 triangle 沒有唯一 barycentric solution；本頁幾何正常建構時依賴非退化 triangle，部分自訂投影路徑另有 determinant threshold，未達 threshold 就跳過該投影。

## 5. 身體、腿及骨盆曲面建立

### 5.1 腿部 sagittal profile

profile 以 y 高度為索引，保存半寬、前側深度、中心深度及後側深度。sampleProfile(y,k) 以 Hermite curve 得到 y 截面的對應參數。腿的截面中心另由 legCenter(y,side) 計算：x 位置包含髖部支撐、膝部 bend 及左右側差異；z 位置取前後 profile 的平均，並在上段逐漸轉成骨盆接合位置。

截面半深度為前後深度差的一半。這些 profile 值不是從每 frame skeletal skinning 得來，而是 rest geometry 的解析參數。

### 5.2 torso 與 pelvic surface

torso sections 提供高度 y 對應的 width、front、back。關鍵高度包括 navel height 4.187、lower abdomen 4.004、torso frame top 與 torso mesh top。skirt waist 亦依 navel height 定位。

pelvicSurface(y,sn,cs,section) 以 sn、cs 作環向參數，x 方向為 section width 乘上 sn；z 方向由 front/back 深度混合而成，再疊加臀部 fold、cheek、groove、sacrum、belly、iliac 等局部 Gaussian／smoothstep 形狀。這些項目都是 rest-shape 幾何位移，不是皮膚 shader 的顏色效果。

halfPelvis() 把腿上端的圓柱參數區域轉接到骨盆的半環曲面；超出可用 angular sector 的部分改以 sagittal plane 高度插值閉合。兩腿以相同的 torso sections 建立，藉 side sign 決定左右鏡向。

### 5.3 thighSurface 的橫截面與局部解剖形狀

腿部網格使用 $`U=128`$ 個環向 subdivisions、$`V=140`$ 個高度 subdivisions。對每個 $`(u,v)`$，先以 $`a=(u-0.5)2\pi`$ 得到 $`s=\sin a`$、$`c=\cos a`$，再讀取 profile 半徑及腿部中心，建立圓周截面。

截面不是單純橢圓。前側加入 patella facet、quad、tibial ridge、thigh plane；凹陷項包含 knee recess、tendon；後側加入 popliteal、hamstring、calf heads；另有 calf、condyle 等項目。每個項目都以 y、medial coordinate 的 Gaussian／smoothstep 權重局部化。這些變形在 thighSurface() 生成位置時完成。

當 y 超過上腿接合區，surface 逐漸融合到 halfPelvis()；medial sector 會依 thighArch、adductor width 及 saddle height 逐步收束。其後再處理 inner thigh、inguinal recess、posterior seat volume 及 gluteal fold。legPoint() 在 thighSurface() 之外再執行 arch fairing、腹部／內收肌前側 junction blending、posterior seat adjustment，及可選的 radial gap offset。這些變形共同定義皮膚 rest surface；絲襪與 briefs 的 fit 會重用此結果。

### 5.4 leg opening、saddle 與 y-height reparameterization

legOpening 是角度到 leg opening height 的週期曲線，從 -180° 到 180°。端點 slope 被設為零，避免週期 seam 接合時高度方向產生不連續 tangent。cutHeight(theta) 將弧度角轉成 degrees，再以 Hermite curve 取樣。

saddle 起始及結束高度分別來自 torsoHeight 的 row index。courseOffset(theta) 在 saddle 角附近將一個 grid course 朝實際 U-shaped opening 拉動；courseHeight() 將 offset 以高度權重加到原始 course；courseAtHeight() 透過五次固定迭代近似反解 course index。這不是解析逆函數，精度取決於固定迭代及局部映射平滑性。

legSectionPoint(u,y,side) 將指定物理 y 映射回曲面參數高度。先扣除 stanceHeight，再最多執行六次 h += y-p.y 修正；若高度誤差小於 0.0001 或 h 不再改變則停止。這是固定步數的校正法，不是對所有 y 的收斂證明；輸入會 clamp 到合法高度範圍。

### 5.5 saddle fairing 與兩腿內側連接

archOffsets 沿指定 sagittal samples 取得 thigh surface 輪廓，轉成以 archCenterY、archCenterZ 為中心的角度／半徑資料，再與指定橢圓弧比較，形成 257 個 offset。legPoint() 以角度查表及 x/y smooth weights 將 offset 分配到內側接合區。

saddleRail() 取兩條腿在同一 theta/y 的邊界點。saddleNormal() 以有限差分估算沿 saddle section 的方向，轉成 y/z normal；若 tangent 長度過小，以長度 1 作 fallback，避免零除。saddleCrown() 由跨腿 tangent 與 saddle normal 估算橫向彎曲斜率，再用 tanh 限制極端斜率；saddleSection() 組合左右 rail、width、bow 及 central relief。

pelvicSaddle 使用 16 columns 與依 leg row 算出的 saddle rows，沿兩側及 U-shaped underside 取 section，將 rail 間的位置以 acrossSaddle 的 arch offset 補上。最後反轉 triangle winding，使 underside 面向正確。

## 6. Stocking 幾何、rise stitch graph 與 briefs

### 6.1 tightsGeometry

每條腿建立獨立 stocking chart。y 小於 2.94 的區域重用 legPoint() 並略加 .004 radial offset；較高區域使用 tightsSupport()。越過指定 saddle angle 且高於 saddle 起始 row 的無效 chart 部分不生成有效位置。

在兩條腿 chart 的 rise 接合處，函式列出 stations，沿兩側 opening 及底部 U-shaped course 建立 seam strip，並以 8 個 bands 在原有 grid 上補點。每個 seam station 取 saddleSection()，再依 f 將邊界點向其法線方向彎曲；新 vertices 的 UV 在原 chart 與共同 seam chart 間插值。建立 indices 後重新計算法線並修正 normal seam。

tightsSupport() 以 theta 與 y 的中心差分估計 normal：沿 theta 的差向量與沿 y 的差向量取外積，再依 side 反向。saddle seam 附近把 normal 向 saddleNormal 混合；x 分量在中線附近衰減；anterior region 再朝 +z 法線混合。幾何位置最後依 normal 加上基礎 .004 offset 及 over-brief 區域的額外偏移，另對 inguinal recess 做局部調整。此法線估計的差分步長是實際程式常數；若差分向量退化，Three.js normalize 的結果受向量長度處理影響，原始此處未另設顯式方向 fallback。

### 6.2 leg mesh 與兩張 UV chart 的物理縫合

createLeg(side) 同時建立 skin mesh 及 stocking mesh。skin mesh 使用 grid 與 skinShader。stocking integrity mask 為 1024×1536 canvas，初始白色；其 CanvasTexture 以 RepeatWrapping 及 anisotropy 建立。

每個 stocking vertex 保存：

- rest position；
- restWale：沿相鄰高度 row 的差向量估算之 rest yarn direction；
- stretch：每個頂點的拉伸值；
- riseWeave：上段共同材質 chart 座標。

stocking mesh 使用 transparent、DoubleSide、depthWrite=false；兩條腿以不同 renderOrder 避免視角改變時的透明面繪製順序固定錯誤。每條 leg object 保存 geometry、mask、Canvas context、texture、rest position、base skin／cloth position 及 holes list。

### 6.3 riseStitches 代表點與鄰接圖

兩條腿的 rise 以不同 UV chart 儲存，但部分 vertices 在 rest geometry 中具有相同物理位置。初始化以 position 各分量乘 1e5 後 round，組成 key，將相同位置 vertices 指向同一 stitch representative。y 小於 2.0 的 vertices 不納入；triangles 若最低頂點低於 1.95 則跳過。

每個 stitch 存 copies 與 adjacent set。遍歷 triangle edges 建立無向 adjacency graph；copies 數大於 1 的代表點為 joined stitches，並收集其 incident faces。joinKnitNormals() 對每一個 joined stitch 的 incident face cross-product 加總，再把正規化後的 area-weighted normal 寫到所有 copies。若累加法線接近零，程式使用範數 1 作除數 fallback，因此結果仍是零向量；正常非退化相鄰 faces 預期不會完全抵消。

共同 riseWeave chart 以位置 x、z、y 轉換成共同的材質座標，並依 y 及 |x| 限定 blending 區域。restWale 在該區域朝 tangent direction 調整，且先檢查與舊方向的 dot sign，避免 yarn direction 翻轉。

### 6.4 yoke 與 pelvicSaddle

yoke 是 168×22 的 grid，從 torsoHeight 接至 lowerAbdomenY，使用 pelvicSurface 產生 skin geometry。其 UV azimuth 隨高度由腿部 chart 平滑改映為 abdomenAzimuth，使兩者 material chart 接續。yoke 使用皮膚材質 shader，並乘上 hemLight。

pelvicSaddle 連接兩腿內側，重用 yoke 的 skin material。它是獨立 mesh，並非由絲襪 cloth solver 直接生成。

### 6.5 Opaque briefs

modalBriefs 由兩側 panels、中心 joins、underside saddle strips 及 binding 組成。每側 64 rows；角度沿 legOpening 取樣，並按角度變化量或高度變化量自適應細分，避免狹窄區域出現過長三角形。

fittedTriangle() 以 grid 原有的對角線選取 triangle，再計算 triangle 內 barycentric weights；position 與 normal 使用相同 weights 插值。若兩個 panel 要在中線焊接，normal 的 x 分量會乘上 smooth fade，讓中心 normal 接近 sagittal plane。取樣位置再沿 normal 加 ease。

panel surface 在腿部高度取對應 skin triangle；高於 torsoHeight 後改取 pelvicSurface 及其有限差分 normal。saddle rows 對 pelvicSaddle geometry 做相同的 triangle interpolation，再補上左右 rail 的差值及中央跨接。接合區的 normal 先對兩側 tangent frame 混合，之後在半徑 0.054 的空間鄰域中，依 face center distance 的平方權重做 area-normal averaging，並以 x、y 範圍 fade。

briefs 的 waist 及 leg openings 最後使用 bind() 生成截面厚度。每個 binding route 取 surface position、normal 及 inward direction；沿七個 profile sample 建立內外轉折面，並以閉合 quad topology 連結。腰邊寬 0.021，腿口寬 0.012；這是有實際厚度的幾何，不是 shader 上的單條線。

## 7. 身體與服裝材質 shader

### 7.1 Shared vertex shader

共用 vertex shader 輸出 UV、local position、world position、world-space transformed normal，最後經 model、view、projection transform 得到 clip-space position。cloth vertex shader 再傳入 stretch、restWale、riseWeave，將其轉成 fragment shader 可取樣的 varying。

此處的矩陣轉換由 GLSL／Three.js 提供的 modelMatrix、viewMatrix、projectionMatrix 及 normal attribute 路徑執行。本文依 TEST10 第 13 章規範不以數值矩陣重寫其資料；但這些轉換仍是實際 shader pipeline 的一部分。

### 7.2 common shader functions

所有主要 shader 共用下列函式：

- band(phase)：週期 cosine weave function，乘上依 fwidth(phase) 的 exponential footprint attenuation。令 q 為傳入的 phase，則 $`B(q)=\cos(2\pi q)\exp(-3.2\thinspace fwidth(q)^2)`$。遠離鏡頭時降低超出 pixel sampling frequency 的高頻線條，抑制 aliasing。
- hash()、noise()：hash 將 fractional coordinate 映成 scalar pseudo-random value；noise 先以 $`f\leftarrow f^2(3-2f)`$ 平滑 cell 內座標，再對四個 lattice hash 值做 bilinear interpolation。
- bell()：Gaussian scalar field，$`G(x;c,r)=\exp(-((x-c)/r)^2)`$；r 為正的空間尺度。
- hemLight()：按 world point 的 polar azimuth 取樣 edgeTexture，還原 skirt hem height、radius 與 air gap，再計算布料下方的 illumination transition。
- studioDirection()、keyLight()、edgeLight()、sightLine()：定義固定 studio light、檢視燈及 camera viewing direction。
- seatCavity()、seatContact()：根據位置及 normal 對骨盆／腿後側遮蔽與接觸區域做 lighting attenuation。

hemLight() 取樣的是短裙 edgeTexture，不等同 shadow map。令取樣 channel 為 $`(e_h,e_r)`$，令 $`r=(p_x,p_z+0.048)`$，則 $`h=2.1+1.9e_h`$、$`a=\min(0.55,\max(0,1.95e_r-\lVert r\rVert))`$、$`b=h-p_y`$。它先計算 legacy illumination：
$$L_0=0.50+0.36S(-0.018,0.11+0.36a,b)+0.14S(0.012,0.05+0.18a,b)$$
再計算 opening illumination：
$$\eta=0.10+0.59a,\qquad L_1=0.52+0.12a+0.43S(-\eta,0.25+\eta,b)+0.05S(0,\eta,b)$$
最終值為 $`L=(1-S(2.64,2.99,p_y))L_0+S(2.64,2.99,p_y)\min(1,L_1)`$。這是依最低裙擺輪廓估算的解析式陰影／透光邊界近似。

### 7.3 Skin material

photo、grain、dermis 三個 raster textures 以 data URI 內嵌於 HTML，再由 TextureLoader 載入；不是相對於執行檔的 textures 資料夾檔案。grain 與 dermis 使用 RepeatWrapping，anisotropy 最高分別為 4 與 8。

skinAtUV() 讀取 dermis 的不同尺度 sample，分出 blood／perfusion、pigment 及 follicle height 等 channel，組成 albedo；grain sample 與 dermis blue-channel 差分形成 tangent／bitangent slope，擾動 skin normal。roughness 由 dryness、field 與 broad sample 混合並 clamp 至 0.37…0.64。

令 N、V、L 為單位 normal、view、light 向量，$`H=(V+L)/\lVert V+L\rVert`$，$`n_l=\max(0,N\cdot L)`$、$`n_v=\max(0.025,N\cdot V)`$、$`n_h=\max(0,N\cdot H)`$。若 roughness 為 r，則 $`\alpha_2=r^4+0.017`$、$`q=n_h^2(\alpha_2-1)+1`$，shader 的 distribution、visibility 與 Fresnel 分別為：
$$D=\frac{\alpha_2}{\pi q^2},\qquad G=\frac{0.5}{\max(0.001,n_v\sqrt{n_l^2(1-\alpha_2)+\alpha_2}+n_l\sqrt{n_v^2(1-\alpha_2)+\alpha_2})}$$
$$F=0.031+0.969(1-\min(1,\max(0,V\cdot H)))^5,\qquad R=D\thinspace G\thinspace F\thinspace n_l$$
illuminateSkin() 混合 direct diffuse、subsurface-like scatter、兩組 dielectric microfacet reflection、edge light、上身 fill 及 rear softbox。這是此頁自訂的近似 shading model，不應稱為完整物理正確的 skin BSSRDF。

腿部 skin fragment 另按 UV／height 計算 knee warmth、inner thigh、back knee、patella hollow 及 thigh form，並在上端混合 pelvicSkin。最後乘以 hemLight 與 seatContact，輸出不透明 skin color。

### 7.4 Stocking material 的纖維、密度及方向性反射

絲襪 shader 的輸入包含 ivory、denier、patterned、integrity、yarnTile、yarnRepeat、stretch、restWale、riseWeave 及 silkPhase。

首先由 integrity texture 讀取 surviving yarn（R）、opening（G）及 gathered yarn（B）。R 低於 .015 的 fragment discard。相鄰 G samples 形成 tear lip，並依 UV 鄰域決定撕裂邊緣 yarn 是否聚集。

knitDetail() 以週期 band 建立 wale/course pattern；fwidth 算出 screen-space footprint，在高頻細節小於像素時降低 loops／fibre detail。slub 用 noise 表示 yarn irregularity。rise chart blend 使跨兩個 UV chart 的 rise yarn pattern 連續。

基礎密度與 view angle compensation 為：

$$b=0.246+0.0060d,\qquad \rho_0=1-(1-b)^{1/\max(0.20,\lvert n\cdot v\rvert^{0.71})}$$

其中 d 為 denier，n 為視角修正前的單位法線，v 為 shader sightLine 單位向量。這使斜視角的 apparent coverage 增加；不是物理上改變紗線數量。

stretch retention 定義為：

$$r(e)=\frac{1}{1+2.65\min(5,\max(0,e))}$$

其中 e 是頂點 stretch attribute。拉伸越大，保留的纖維 coverage 越小。絲襪 density 再加入 knit、slub、loops、tear lip、pattern coverage 及 denier 相關項目。非 patterned fabric 使用 thin-sheet 轉換；patterned fabric 使用 yarn coverage 與 thread relief。令 $`\tilde{\rho}`$ 為已加入 knit、slub、loops 及 tear-lip 後、進行 thin-sheet 轉換前的 density，p 為 patterned uniform，K 為 stretchedKnit，$`r(e)`$ 為 fiber retention。兩種 coverage 分別為：
$$\rho_s=1-(1-\min(0.992,\max(0.001,\tilde{\rho})))^{r(e)},\qquad \rho_p=\tilde{\rho}(0.60r(e)+0.40\sqrt{r(e)})$$
最終 density 為 $`\rho_f=(1-p)\rho_s+p\rho_p+0.094K(1-r(e))\sqrt{r(e)}(1-p)`$；fragment alpha 為 $`\alpha=\min(0.98,\max(0,\rho_f I))`$，其中 I 是 integrity mask 的 surviving-yarn channel。

黑色與 ivory dye 分別選擇不同 base color。反射方向性由 UV screen derivatives 建立切線，投影 restWale 到表面切平面，再計算 wale／course frame。令 $`W`$ 為 wale 單位切線、$`T=W\times N`$ 為 course frame、$`H=(L+V)/\lVert L+V\rVert`$，則 stripReflection() 計算：
$$s=\left(\frac{H\cdot T}{w},\frac{H\cdot W}{\ell}\right),\qquad R=\exp(-s\cdot s)S(-0.15,0.30,N\cdot L)S(0.16,0.70,N\cdot H)$$
其中 w 與 $`\ell`$ 分別是 course、wale 方向的 lobe width。softbox、silk lobe 及 rim light 分別相加。這是各向異性 yarn highlight，而不是 isotropic Phong highlight。

patterned material 另外由 yarn coverage 的 screen derivative 推算坡度，再沿 surface normal 偏移，形成微細 thread relief。當圖案細節已小於 screen pixel 時，fwidth 會降低該細節的可見度，避免遠距離 moiré。

### 7.5 Modal briefs、skirt flannel 與 pile

briefs shader 使用紫灰染色、wale/course band、marl noise、stitch line 及雙光源 diffuse／specular，並以 seatCavity、hemLight 修飾。它是獨立的 opaque mesh，depthWrite=true，和 transparent stockings 的繪製規則不同。

skirt shader 以 tailoredDye() 決定單色、tartan 或 white。pileUV() 在布料 UV 上加上週期偏移；flannel() 讀取 woolTile 的 fibre tone、height slope、loft、marl 及 tuft，形成法線擾動、diffuse response 與 grazing response。default skirt 的兩條 ribbon bands 由 vUv.y 的 smoothstep 帶寬定義；fold groove 產生 AO attenuation。

skirtPile 重用 skirt geometry，vertex position 沿 normal 偏移 .0048；fragment shader 只保留較高 fibre sample，且依視角 grazing、fwidth 與 fibre channel 計算 alpha。它是一層透明的 raised-fibre rendering shell，不是另一套動態布料。

## 8. 短裙 cut、collision hull 及固定幾何

### 8.1 fittedPleat 幾何

短裙 render grid 為 576 columns × 36 rows，即 $`(576+1)(36+1)=21,349`$ 個 render vertices。u 跨 18 個 pleat sectors；v=0 位於下方 hem、v=1 位於 waistband seam。每一 sector 依 fold landmarks 建立 phase warp，另加多組週期 sinusoid 產生褶線偏移及 panel sag。fold landmarks 為 $`(0,0,0.035)`$、$`(0.065,0.061,0.027)`$、$`(0.14,0.108,0.002)`$、$`(0.24,0.151,-0.095)`$、$`(0.30,0.196,-0.109)`$、$`(0.40,0.29,-0.045)`$、$`(0.50,0.40,-0.012)`$、$`(0.67,0.56,0.008)`$、$`(0.86,0.82,0.021)`$、$`(1,1,0.035)`$；三個分量分別是 phase parameter、fold phase、fold depth sample。第二分量以 Hermite curve 產生 $`F(f)`$，第三分量經 $`(x+0.109)/0.144`$ 正規化為 $`F_d=foldDepth(f)`$。pleating amount 為 $`A(v)=(0.99-0.42S(0.36,1,v))(1-S(0.82,1,v))`$。令 $`s=\min(17,\lfloor18u\rfloor)`$、$`f=18u-s`$，則：
$$\phi=f+A(F(f)-f),\qquad b=\frac{2\pi(s+\phi)}{18},\qquad d=1-v$$
角度及截面為：
$$a=b+0.130+0.050v+0.030d\sin(3b+0.62)+0.017d\cos(5b+v)$$
$$w=1.123-0.353v-0.077v^2+0.032\sin(\pi v),\quad q=0.700-0.272v-0.071v^2+0.053\sin(\pi v)$$
$$r_0=\sqrt{(w\sin a)^2+(q\cos a)^2},\qquad n_x=\frac{w\sin a}{r_0},\quad n_z=\frac{q\cos a}{r_0}$$
高度偏移由 arc、panel sag、fold depth 及 hem balance 組成：
$$y=2.978+(y_s-2.978)v+d^{1.35}(0.56A_r+0.68A_s+0.012(1-F_d)+A_h)$$
其中 $`y_s`$ 是方向 $`(n_x,n_z)`$ 的 waist seam height；$`A_r=0.047\sin(3a+0.45)+0.024\sin(5a-1.1)+0.013\cos(8a)`$；$`A_s=-0.032\sin^2(\pi\min(1,\max(0,(f-0.29)/0.71)))`$；$`F_d`$ 為 foldDepth(f)；$`A_h=-0.054+0.015(1-\cos a)+0.008\sin^2a`$。
令 $`h`$ 為呼叫 `dressHull.sample(nx, y, zc + nz, true)` 所得的 hanging-field 取樣值再加上 0.023；fold lip 為 $`l=0.128A(0.94+0.06\sin(3b+0.4))`$，gutter 為 $`g=r_0-0.099A`$，則 valley radius 與 layer separation 為：
$$r_v=\frac{g+h+\sqrt{(g-h)^2+0.035^2}}{2},\qquad \delta=\min(l,\max(0.034A,r_0+0.023A-r_v)),\qquad r=r_v+\delta F_d$$
最後以 waistFit(y) 將半徑混合至 fittedWaistRadius(y,n_x,n_z)+seamThickness。position 為 $`(n_xr,y,z_c+n_zr)`$。

### 8.2 dressHull 的 polar envelope

dressHull 是短裙 collision support 的離散 polar field。高度方向 Y=144，角度方向 A=128，y 範圍 2.39…4.39，中心 z 為 dressCenterZ。每個高度／角度 cell 保存 radii 及 contact。

初始化時，先逐 triangle intersect horizontal y slice，從 modalBriefs 及兩條 stocking cloth 收集其 x/z 剖面線段，建立 liners radius。每個 y row 再取得兩腿的 128 角度截面；高於 torsoHeight 時改取 pelvicSurface。對每個方向，計算所有點集在 support direction 的最大 dot，建立 convex support envelope；同時與實際 section edge 求交，得到 surface radial distance。

對方向角 a_k，令方向單位向量 q_k=(sin a_k,cos a_k)，section point 集合為 P。support 值為：

$$h_k=\max_{p\in P}(q_k\cdot p)$$

對要查詢的方向 q，程式只考慮 dot 大於 .05 的 support direction，取 $`h_k/(q\cdot q_k)`$ 的最小值作 convex hull radius 近似。之後與實際 surface、brief／stocking liners 取最大值，再扣除 bridge allowance 並加 padding。這是離散 support-plane envelope，並非連續曲面精確 Minkowski sum。

hanging 另由下往上遞迴，確保下層裙面沿每個 azimuth 不會穿回上方的 widest support；其目的為讓 hanging panel 從髖部支撐處自然往下延續，而非沿臀部 crease 貼回去。

### 8.3 dressHull.sample 與 deposit

sample(x,y,z,pattern) 先把位置轉成 polar azimuth 與 y grid 座標，對相鄰四個 cell 做 bilinear interpolation。一般 collision sampling 使用 max(radii,contact)，pattern sampling 使用 hanging field。y 超出 grid 會 clamp 至 valid row，azimuth 則週期 wrap。

deposit(x,y,z) 將 tights patch 的變形節點向 hull contact field 投影。若點位於原始 hull 半徑內超過 .015，直接忽略；否則在目前 polar grid 周圍 5×5 鄰域，以角度／高度距離遞減的半徑更新 contact maximum。這個 contact 是當前 physics substep 中的暫時資料；每個 fixed step 前會 clear()，再由本步 tights physics 重新 deposit。

### 8.4 waistband、hem facing 與 abdomen

waistband top 是以方向 nx/nz 決定的非水平曲線。waistRadius 以 torso section 的橢圓截面求 ray radius。令橢圓半寬為 w、半深為 d、中心 z 為 c，射線方向 $`(n_x,n_z)`$ 為單位向量，$`o=z_c-c`$，則 $`A=n_x^2/w^2+n_z^2/d^2`$、$`B=o n_z/d^2`$，外側交點半徑為：
$$r_w=\frac{-B+\sqrt{B^2+A(1-o^2/d^2)}}{A}$$
若 A 為零則公式退化，而有效的水平截面 width/depth 為正，正常方向不會落入該情況。waistSupport 取 skin 與 dressHull 支撐的較大半徑，再於 tightsTop 上方逐步淡出外層 garment support。

fittedWaistRadius 用上下 y ± .021 的 chord average 修正 seam 附近半徑突變。waistband geometry 從 skirt 最上排褶面取點，沿曲線向上翻折並形成 seam thickness；這是實際幾何轉折。

hemTurn 是 hem cross-section profile。hemFacing 反轉 indices 形成 skirt 內側面。updateHemFacing() 在 skirt 變形後，以 row interpolation 取得外層位置與 normal，將 inset 與 drop 分別沿修正後 normal／row tangent 計算，再重新計算法線與 bounding sphere。hemAttachment() 將點選 hem facing 的 UV 映回 skirt 外層 triangle，讓使用者拉內折邊時實際作用於主裙面。

abdomenGeometry 為 168×100 grid，將較高 topology density 放在 navel 區域。abdomenChart 將高度分配為 lower abdomen、navel 下方、navel 上方與 torso top 四段；幾何函式以 Gaussian fields 建立 rectus、midline、tendinous、oblique、furrow、navel hollow、hood 及 lower fold。heightAboveBand attribute 儲存 belly 相對 waistband 的高度，fragment shader 用它決定衣料遮蔽的 hem light。

## 9. CPU 短裙布料模擬

### 9.1 Simulation topology 與 rest state

drape solver 在 skirt render mesh 之外建立較稀疏的 simulation grid。folds 有 10 個 landmarks，排除最後一個週期 endpoint 後有 9 個 phases；水平節點數 $`N=18\times9=162`$，垂直節點數 $`M=18`$，總節點數 $`N(M+1)=3,078`$。水平 index 週期 wrap；垂直 index 的 j=0 是 hem、j=M 是 waistband，腰側節點因 mobility 權重趨近零而固定。

每節點保存 rest、current pos、previous pos、mobility、hem weight、collision clearance 及四個方向的 neighbor indices。初始 position 由 fittedPleat 直接取樣。令水平差向量為 $`t_i`$、垂直差向量為 $`s_i`$，則節點面積估計為 $`A_i=0.25\lVert t_i\times s_i\rVert`$，平均面積為 $`\bar A=\frac{1}{N(M+1)}\sum_i A_i`$。令 row index 為 j，程式使用 inverse-density／air-response factor $`R_i=1/(1.22+0.93\exp(-j/1.35))`$，mobility 為：
$$m_i=\min(1,\max(0,7(0.97-v_i)))\thinspace  \min(1.32,\max(0.55,\bar A/\max(0.00001,A_i)))R_i$$
hem weight 為 $`h_i=(1-v_i)^{1.27}`$，因此它在下方 hem 最大，往 waistband 逐步降至零；mobility 則在 waistband 一側 $`v_i\geq0.97`$ 降至零。clearance 為 $`c_i=0.016\thinspace foldDepth(phase_i)\thinspace pleating(v_i)`$。hem weight 與 mobility 不是同一個量；額外的 row-dependent airResponse 也降低 hem 區域的空氣力回應。

每條 link 保存兩端 node、rest length 及 stiffness。水平相鄰節點的 stiffness 為 .86；水平隔一個節點為 .21；跨一個 pleat phase group 的記憶連接為 .042；垂直相鄰節點為 .95；兩條斜向 shear links 各為 .38；垂直隔一 row 的 bending link 為 .35。因此 solver 並非只用水平／垂直 structural springs；它有 shear、bend 及跨 fold phase 的軟連結。

### 9.2 render mesh 對 simulation nodes 的映射

每個 skirt render vertex 依 UV 找到 sector、phase 及垂直 cell，映射至四個 simulation nodes；其權重為 bilinear weights。render position 之後以四個節點相對 rest position 的位移加權累加，不直接把整個 render mesh 當成 solver 粒子。

若 render vertex 基準位置為 $`r_i`$，四個關聯 simulation nodes 為 $`q_{i,k}`$，權重為 $`w_{i,k}`$，simulation 位移為 $`d_{i,k}=q_{i,k}-q^{rest}_{i,k}`$，則：

$$r_i^{current}=r_i+\sum_{k=0}^{3}w_{i,k}d_{i,k},\qquad \sum_{k=0}^{3}w_{i,k}=1$$

這表示 solver topology 與 render topology 不相同；render vertex 的密度可高於 simulation node 密度。

### 9.3 Wind model

gust period 為 2 秒。每個 gust cycle 由 cycle index 產生 wind heading，並對每個 horizontal column 計算 along-wind coordinate、flow delay 與 exposure。wind envelope 由 smoothstep 前緣及後緣構成，另加兩個 sine variation，使 gust 沿裙面傳遞而非整件裙子同時受力。

stillAir 勾選時 windStrength 為 0；一般為 1，reduced-motion 時為 .32。windTime 由 display clock 決定，不直接累加低 frame rate 的 dt，因此低幀率不會把 gust period 拉長。

### 9.4 Verlet integration 及外力

每個可動 node 的初始 acceleration 包含 y 方向 gravity -7.15。若有 wind，依鄰節點差向量估計 surface normal；由 wind vector 減去目前 Verlet velocity，取其 normal component 得 normalSpeed。pressure 為 $`P=\min(60,\max(-60,1.85s_n|s_n|))`$，其中 $`s_n`$ 是相對空氣速度在表面 normal 上的分量；drag magnitude 為 $`0.49s`$，lift 為 $`0.73h^2s^2`$，其中 s 是 local gust speed、h 是 hem weight；radial outward coefficient 為 $`0.50L/\max(0.01,r)`$。wind force 分量依 airResponse 加權組合 pressure、drag、lift 及 outward force。

若使用者正拉絲襪，solver 將 stocking drag target 轉成作用於 skirt node 的 force。令 $`d=(d_x,d_y,d_z)`$ 為 stocking target、$`o`$ 為拉取起點、$`p^{rest}`$ 為 node rest position，則 influence 為 $`I=R(o_y)h\exp(-((p_x^{rest}-o_x)^2+(p_z^{rest}-o_z)^2)/0.52)`$；其中 R 是原始程式在 $`2.08`$ 與 $`\max(2.45,p_y^{rest}-0.12)`$ 間的 smoothstep。外力增量為 $`F_x=40Id_x`$、$`F_z=40Id_z`$、$`F_y=I(24d_y+9\sqrt{d_x^2+d_z^2})`$。

設當前座標分量為 x，前一時刻座標為 $`x^{-}`$，時間步長為 $`\Delta t`$，阻尼因子 D，rest spring、calmPose correction 與外力合成 acceleration 為 A，則原始碼的分量更新等價於：

$$x^{new}=x+D(x-x^{-})+A(\Delta t)^2,\qquad x^{-new}=x$$

D 為 $`\exp(-c\Delta t)`$，pinch 時 $`c=4.3`$，沒有 pinch 時 $`c=3.85`$。A 包含 rest-position memory $`m(x_{rest}-x)`$，其中 $`m=3.8+12.2(1-h)^2`$；若 calmPose 存在，另加 $`(4.5+2.5(1-h))(x_{calm}-x)`$；最後加入 gravity／wind／stocking drag。這是 damped Verlet-style position integration，不是 velocity-first semi-implicit Euler。

### 9.5 PBD length constraints

每個 step 對所有 link 執行三輪 position-based length correction。偶數輪正向掃描，奇數輪反向掃描，減少固定 traversal direction 對 seam 的偏差。每條 link 讀取當前兩端位置，即時修改它們；因此這是 sequential in-place constraint projection，不是 Jacobi snapshot update。

對端點 a、b，令 $`d=p_b-p_a`$、$`\ell=\lVert d\rVert`$、rest length 為 $`\ell_0`$、stiffness 為 k、mobility 為 $`m_a,m_b`$。若 $`\ell`$ 大於 $`10^{-6}`$ 且 $`m_a+m_b>0`$，則定義：

$$c=\frac{\ell-\ell_0}{\ell}\frac{k}{m_a+m_b}$$

$$p_a\leftarrow p_a+m_acd,\qquad p_b\leftarrow p_b-m_bcd$$

兩端 mobility 同為零則不更新；$`\ell<10^{-6}`$ 則跳過該 link，避免除以零。k 只控制當輪 correction 佔長度誤差的比例，三輪後不保證完全滿足全部 constraints。多條 link 會共享頂點，故先前 link 的修正會影響後續 link。

每輪 link solve 後，如果 pinch 尚存在，會重新施加 pin weights；之後對所有 mobility 非零 nodes 執行 dressHull radial projection。三輪全部完成後，若 solver 進入 calm tail 且沒有 external force，將 pos 與 prev 同時向 calmPose 混合，以保留剩餘 swing velocity。

### 9.6 Pinch mapping、collision 與 panel separation

使用者點選 skirt 後，hit triangle 的 barycentric weights 先分配到三角形三個 render vertices；每個 render vertex 再透過四個 render-to-sim weights 分配至 simulation nodes。重複 node 權重會累加。pin radius 內的 nodes 建立 pin set，若沒有 node 被選中，使用離 anchor 最近的 node 作 fallback。

碰撞以 radial direction 定義。令 node 的 x/z 相對 dressHull center 為 $`r=(x,z-z_c)`$，半徑為 $`\lVert r\rVert`$；若小於 dressHull sampled support 加 padding 且半徑大於 $`10^{-6}`$，便將 x/z 同比例放大至 support radius。半徑接近零時不投影，避免除以零。

panel separation 在 skirt hem row 依 waist rest azimuth 與 current azimuth 建立 unwrap angle。先做六輪相鄰 angular spacing correction，再做嚴格遞增 clamp，防止相鄰 pleat panel 的環向次序翻轉。接著將 hem angle 的變化依 y 高度 smooth blend 到固定腰部 angle，並再次做 radial collision。這是角度次序約束及 hull projection，不是完整 self-collision triangle solver。

### 9.7 預模擬、reset 及 flush

初始化執行 208 次 step(1/90,null,0,0)，使短裙先在重力和既有 collision support 下落到 calm pose；結果儲存到 calmPose。後續不活躍時 solver 可以停止計算；有 pinch、stocking drag 或 wind 才重新喚醒。

flush() 對每個 render vertex 執行四點位移插值，執行 panel separation，更新 position attribute，重新計算法線與 bounding sphere，更新 hem facing 及 edge shadow texture。reset() 清除 pinch，將 pos 與 prev 還原 calmPose，並令下一次 flush 更新 render mesh。

## 10. Stocking grab、局部物理及碰撞

### 10.1 Ray picking 與 hit filtering

pointer 的 client coordinate 先轉成 normalized device coordinates，再由 Raycaster.setFromCamera() 建立 ray。ray 對 skirt、hemFacing、waistband、upperBody、yoke、pelvicSaddle、modalBriefs 及兩條 stocking meshes 進行 intersection。

若最近 hit 是 hemFacing，透過 hemAttachment() 映回 skirt；若 hit skirt，啟動 drape pinch。若 hit 是 stocking mesh，則先檢查 hit y 是否在有效高度，再用 hit UV 讀取 integrity mask；mask alpha／red channel 低於 35 的像素會被視為 blocked，避免點擊破洞位置仍抓到已消失的織物。若最近 hit 是皮膚或 briefs 而不是可抓的 leg cloth，hit 會被 blocked，避免 ray 穿透前層後錯抓後層。

Three.js r174 的 `Mesh.raycast()` 在逐 triangle intersection 前，固定先用 `geometry.boundingSphere` 做 world-space ray-sphere broad phase；只有 `geometry.boundingBox` 非 null 才會再做 local-space ray-box test。這個 broad phase 與 renderer 的 frustum culling 是兩回事：`cloth.frustumCulled=false` 只令 renderer 不以 frustum 剔除該 mesh，不會令 `Mesh.raycast()` 跳過 bounding sphere。原始 app 的 grid 初始建立時會計算 bounding sphere，`setLegPose()` 與 `updateTearRelief()` 也會重算；但一般 `physics()` 修改 cloth position array 並設 `needsUpdate=true`，沒有同步呼叫 `computeBoundingSphere()`，而 `computeVertexNormals()` 亦不會自動重算 bounds。app 沒有對這些 grid 呼叫 `computeBoundingBox()`。因此當變形超出既有 sphere 時，raycaster 可能在 triangle phase 前拒絕本來位於變形表面上的 hit；這是由靜態程式路徑推出的潛在 false negative，是否在預設拖曳幅度觸發仍須以實際 bounds／hit 對照確認。Three.js 內部呼叫鏈及對 native 的意義另見 [SILK_REF.md](SILK_REF.md) 第 9.4、9.5、9.9 節。

### 10.2 一般 legPatch

點選絲襪後，beginGrab() 將 world hit point 轉回 body local space，從 hit triangle 取得 barycentric weights，再依 contact y 分流到 risePatch 或一般 legPatch。一般 legPatch 以 UV 中心位置建立橢圓形 patch：環向距離依該高度 profile radius 換算成 model-space distance；垂直距離依 .73 scale；兩者組成 normalized distance d。

只有 d<1 的 nodes 納入 patch；位置權重為 $`(1-d)^{2.35}`$，load weight 為 $`(1-d)^{1.35}`$。每個 node 儲存 index、normal、offset、velocity、row 及鄰接點。鄰接點包含左右週期方向與上下高度方向。若四個 quad corner 都在 patch 內，就以四個 vertex index 建立 contact face record。

這種 patch selection 是固定橢圓支撐範圍及 smooth falloff，不是由實際 cloth material stress 解出的連續影響函數。

### 10.3 Rise patch

若接觸點高於 y=2.72，改由 risePatch 建立 sewn surface patch。先選 barycentric 權重最大的 triangle corner 作起點，再沿 riseStitches adjacency graph 做 breadth-first traversal。每個候選代表點以 x、y、z 分別除以 .68、.73、.68 的 normalized distance 計算 d；d≥1 不納入。高於 tightsTop-.012 的節點不抓取。加入節點的 weight 為 $`(1-d)^{2.35}`$，loadWeight 為 $`(1-d)^{1.35}`$，並保存各 UV chart copies 及對應 mesh。

rise patch 的 nodes 是代表 stitch，而不是每一個 UV duplicate vertex；模擬更新後，代表點位置會複製到所有 copies。risePatch 的 contactFaces 是空集合，因此一般 legPatch 的 face-interior correction 不適用於 rise patch。

### 10.4 beginGrab 與 target plane

beginGrab() 建立 camera-facing drag plane，法線為 camera world direction，平面通過初始 hit point。後續 pointer ray 與 drag plane 交點減去初始 world anchor，形成 world-space drag delta。target 再轉換為 body local orientation，並沿 camera plane normal 補入深度偏移；因此拖曳不是只改變 UV，也不是沿皮膚法線直接拉動。

普通 patch 的 target length 限制會參考 elasticity 與 denier；若 tension 達到 1，觸發 tear、reflex pulse 及 release。tear 是原始 HTML 的完整行為，不代表 native project requirement 需要保留它。

### 10.5 Patch spring／damping 及鄰接耦合

physics(dt) 對每個 patch node 計算目標拉力與鄰接相對位移。spring stiffness 在 held 狀態為 760，釋放後則依 elasticity 取 $`180+100e`$；coupling 在 held 狀態 70，否則 110。damping 在 held 狀態 34；釋放後 rise 使用 $`2\sqrt{k}`$，普通 patch 使用 $`11.5+3(1-e)`$。每個 node 的 neighbor coupling 是鄰節點 displacement 與自身 displacement 差的累加。

node velocity 更新可寫為：

$$v_i^{new}=D\left(v_i+\left[k(w_i f-d_i)+c\sum_{j\in N(i)}(d_j-d_i)\right]\Delta t\right)$$

其中 $`d_i`$ 是目前位移，$`f`$ 是 target displacement／force，$`w_i`$ 是 node weight，$`N(i)`$ 是 patch adjacency，k 是 spring stiffness，c 是 coupling，D 是指數阻尼因子。原始碼把 x、y、z 分量分開計算。rise patch 在套用 spring 前，會將 load 分解成 normal 與 tangential components，依 lift 決定 slide friction，再組合 outward／shear force；這讓 rise fabric 可在被抬起時滑動，受壓時仍較貼合支撐面。

### 10.6 單側法線限制及 radial collider

更新 node displacement 後，目標點先以 rest position 加 dx/dy/dz 得到，再投影回不穿越原始表面的一側。若 displacement 在 rest normal 上的分量為負，便將該負分量移除。這是單側 half-space constraint。

其後對一般 patch node 執行 own leg collider；若 y<3.23，亦執行 peer leg collider。rise patch 只對符合 lower-y 條件的節點執行 own leg collision，不做 face-interior correction。

每條腿的 collider 初始化有 257 個高度 rows，每 row 有 129 個角度 sample。從 legSectionPoint() 取物理高度截面，將採樣角度 unwrap，再插值到 128 個等距 angular bins。每個 row 保存 center、radial profile、uv mapping、bound 及 base radius。後續 reflex pose 只平移 center；tear relief 則會局部增加 radius。

clearLegSurface() 先依 y 在兩個相鄰 collider rows 間插值 center 與 radial profile，再做 broad phase bound test。通過 broad phase 後，以 atan2 取得 angular bin，對 radius 線性插值。own collider clearance 為 .005，peer collider clearance 為 .010。當 d 小於 surface radius 時，只在 x/z 平面將位置沿 radial direction 投影到 collider radius；y 不變。

若 peer collider 的目前 radial direction 與前一位置方向不一致，或距中心太近，程式先用上一位置方向作 fallback；若仍接近零向量，使用 $`(-side,0)`$ 作 radial fallback。這些條件避免用近零向量正規化。

### 10.7 clearPatchFaces：face-interior contact correction

一般 legPatch 會額外呼叫 clearPatchFaces()。patch 的 contactFaces 每四個 scalar index 表示一個 quad 的四個角 a、b、c、d。每個 quad 檢查五個離散位置：

1. 邊 midpoint $`(a+b)/2`$
2. 邊 midpoint $`(a+c)/2`$
3. 邊 midpoint $`(a+d)/2`$
4. triangle centroid $`(a+b+d)/3`$
5. triangle centroid $`(a+c+d)/3`$

三頂點樣本的 x、y、z 均為相同權重平均；邊樣本則為兩端平均。每個樣本以 peer collider 的 clearLegSurface() 檢查，若位於 peer collider 內，取得其 x/z correction，並將同一 correction 平移回樣本所屬的兩個或三個 triangle vertices；y 分量不改。

對一個 quad 的五個 sample 全部執行完成後，再處理下一 quad；因此後續 sample 會讀取已經被前面 sample 改過的 positions。整體最多執行三輪，若某一輪沒有任何 sample 被修正便提早終止。若某一輪有修正，該輪結束後重新對 patch nodes 做 own leg radial projection，並在 y<3.23 的 node 上做 peer radial projection。

這是 **serial、in-place、order-dependent 的離散 face-interior correction**。它並不是 continuous triangle collision detection，也不是將每一 face 轉成一次獨立 rigid translation；其結果會受 quad 順序、五種 sample 順序、前一 sample 的頂點位置變更及每輪重新做 node projection 影響。它只用於普通 legPatch，不用於 risePatch。這個具體流程是理解 test11 patch 邊界行為時不可省略的原始 HTML 基準。

### 10.8 patch release、reset 與 mesh strain

pointer release 後，grab 不會立即被刪除。patch 以較低 spring／阻尼繼續回復，age 超過 .98 秒才 parkPatch。parkPatch 把 mesh positions 還原到 leg.rest，清空 stretch attribute，重算法線及 rise joined normals。若一般 patch 上有 holes，皮膚位置還會依 poseRows／poseAmount 更新。

updateMeshStrain() 先計算 anchor 的 load distance $`\ell_a=\lVert p_{anchor}-p^{rest}_{anchor}\rVert`$。對一般 patch node，取左右鄰點形成 across tangent $`T`$，上下鄰點形成 up tangent $`U`$；rest area 為 $`A_0=\lVert T_0\times U_0\rVert`$，current area ratio 為 $`J=\lVert T\times U\rVert/\max(10^{-6},A_0)`$，axial ratio 為 $`Q=\max(\lVert T\rVert/\max(10^{-4},\lVert T_0\rVert),\lVert U\rVert/\max(10^{-4},\lVert U_0\rVert))`$。stretch attribute 為 $`e=0.74\max(0,J-1)+0.42\max(0,Q-1)+0.95\ell_a w_L S(0.50,1,J)`$，其中 $`w_L`$ 是該節點 loadWeight；週期 seam 的 duplicate vertex 會複製相同值。

rise patch 不使用此 area ratio。對每個代表 stitch i 及鄰接代表 stitch j，rest edge $`d_{ij}=p_i^{rest}-p_j^{rest}`$，目前 edge 為 $`d'_{ij}=d_{ij}+(\delta_i-\delta_j)`$；取所有長度大於 .002 的鄰接 edge，計算 $`e_i=\max(0,\max_j(\lVert d'_{ij}\rVert/\lVert d_{ij}\rVert-1))+0.95\ell_a w_{L,i}`$。該值複製到 rise stitch 的所有 UV-chart copies。stretch 最後進入 stocking shader 的 fiberRetention、密度及高光計算。

## 11. Reflex pose、skin contact relief 與 yarn shadow

### 11.1 Reflex state

reflex 由 tension 及 load rate 驅動。當 grab held 且 tension 大於 .065 時 onset 累加；第一次跨過 .055 秒，excitation 直接設成 1。其後 $`E\leftarrow\max(E\exp(-dt/0.68),S(0.25,1.6,\dot T))`$，其中 $`\dot T=\max(0,(T-T_{prev})/dt)`$。若 tear pulse 尚未歸零，pulse target 為 .98。一般 target 為 $`g=\max(L(0.49+0.51E),P)`$，其中 $`L=S(0.065,0.66,T)`$（只有 onset>.055 且仍 held 才非零），P 是 pulse target。

令 $`\omega=18`$（target 高於目前 value）或 $`8.7`$（target 不再上升），$`e_r=value-g`$、$`b_r=velocity+\omega e_r`$、$`q_r=\exp(-\omega dt)`$，則 critically damped update 為 $`value'=\min(1,\max(0,g+(e_r+b_rdt)q_r))`$、$`velocity'=(velocity-\omega b_rdt)q_r`$。following 以 $`1-\exp(-8.2dt)`$ 追隨 $`0.88value`$；balance 以 $`1-\exp(-6.5dt)`$ 追隨 $`side\cdot following`$。兩條腿的 setLegPose 使用主側 reflex.value 與對側 following，形成有限幅度的膝／腿部 pose travel。

### 11.2 setLegPose

poseTravel 的高度權重為 $`w(y)=S(0.38,1.61,y)^{1.18}(1-S(1.66,3.00,y))`$。令 $`g(y)=\max(0,|legCenter_x(y)|-profileWidth(y)-0.023)`$，則平移量為 $`\Delta x=-side\cdot\min(0.162w,g)`$、$`\Delta z=0.055w`$。膝部附近權重最大，腳踝與骨盆上方逐漸回到零。setLegPose 同時更新 cloth rest、skin position 及 collider row center。若當前有 live patch，cloth 現有相對 rest 位移會保留；否則 cloth 直接設為新 calmRest。

每次 pose 改變都重算 skin／cloth normals、close seam 及 bounding sphere，並更新 joined rise normals。因此 reflex 不只是 shader 假象，而是實際修改 CPU geometry。

### 11.3 updateContactSkin

若 leg 有 holes 且 patch 不是 rise patch，令 cloth 與 rest 的距離為 $`d=\lVert p_{cloth}-p_{rest}\rVert`$，attachment weight 為 $`a=1-S(0.006,0.045,d)`$。skin x/z position 由 baseSkin 加上目前 pose displacement，再加 $`(calmSkin-baseSkin)a`$；因此絲襪越接近 rest surface，皮膚越朝 calmSkin 混合，離開表面時則回到 baseSkin。此函式只改變相關 skin vertices，並在有差異時更新 normals。

### 11.4 tear relief

integrity mask 的 R、G、B channel 分別承擔 surviving yarn、structural opening、gathered yarn 的資料。openingField() 把 1024×1536 mask 縮至 256×384，將 G channel 的 missing coverage 轉成平方場，再做三輪水平週期 box filter（半徑 2、3、3）與垂直邊界 clamp filter。openAt() 以週期 u、clamped v 做 bilinear sample。

updateTearRelief() 只在 tights／skin 接觸區域把 opening field 轉成皮膚與絲襪間的微小 x/z 位移；opening 最大附近另形成 loose edge offset。其後更新 collider radial profile，並重算法線。它不是布料粒子模擬本身，而是破洞後的皮膚與纖維幾何補充效果。

### 11.5 Yarn shadow pass

每條腿各有一個 1024×1024 WebGLRenderTarget，包含 depth texture；以 orthographic light camera 將對應絲襪 mesh render 到 caster scene。shadow fragment shader 讀取 integrity mask、相鄰 coverage、stretch retention 及 patterned yarn coverage，分開輸出 coverage 與 fray 資訊。

skin shader 透過 yarnLightMatrix 將 skin local point 投影到 shadow map，在落入 0…1 範圍時以 3×3 weighted taps 取樣 depth／coverage，估計 yarn shadow。兩條腿各自 render，避免 caster geometry 混用。若 cloth position attribute version、integrity texture version、fabric color、denier 及 light direction 都沒變，就不重新 render shadow target。這是 dirty-state cache，不是每個 frame 無條件重建所有陰影。

## 12. 互動事件及操作狀態

### 12.1 Camera、zoom 與 pan

camera yaw 使用 angle，pitch 使用 pitch。camera position 由 cameraFocus 加上半徑 7 的球面偏移，亦即 $`C=F+7(\sin\theta\cos\phi,\sin\phi,\cos\theta\cos\phi)`$，其中 F 是 cameraFocus，$`\theta`$ 是 angle、$`\phi`$ 是 pitch。positionCamera() 另外先計算 $`a=F_x\sin\theta+F_z\cos\theta`$、$`s=\sin\phi`$，並把 cameraFocus.y 限制在 torso frame／mesh 上緣可見範圍：$`y_{top}=y_{meshTop}-0.032-(camHeight/2+0.60|s|-as)/\cos\phi`$，$`F_y\leftarrow\min(F_y,y_{frameTop}-camHeight/2,y_{top})`$。其後 camera.lookAt(F)。yaw 由 pointer drag 改變時不設固定角度 clamp；pitch 的 pointer target 限制在 $`[-0.13,0.17]`$。cameraFocus 在 zoom=1 時回到 $`(0,restY,0)`$；放大時 vertical focus 受 overview travel 與畫面上界限制，水平 focus 的 x/z 長度不超過 1.36。

orthographic zoom factor 限制在 1…8。令 stage aspect ratio 為 $`A_s`$、overviewHeight 為 $`H_0`$，則 $`camHeight=H_0/zoomFactor`$，左右範圍為 $`\pm A_s camHeight/2`$，上下範圍為 $`\pm camHeight/2`$。縮放時先以 zoomAnchor() 對指定螢幕位置 raycast 3D surface；若無 hit，取 camera-facing plane 與 ray 的交點。placeZoom() 再以 camera screen-right／screen-up basis 補償 focus，使指定 anchor 留在使用者螢幕位置。wheel zoom 的倍率更新為 $`z'=z\exp(-0.0019\min(500,\max(-500,\Delta)))`$，其中 $`\Delta`$ 是依 deltaMode 轉成 pixel unit 的 wheel delta；最後仍 clamp 到 1…8。

wheel 以 exponential factor 改變 zoom。touch two-finger 使用兩指距離比值控制 zoom，中心點追蹤 anchor；middle mouse 或 Alt+left drag 在固定 zoom 下移動 anchor，形成 pan。一般左鍵點到空背景會 orbit；右鍵或 Shift+left 進入 orbit。右鍵 context menu 被取消。

pointer orbit 的目標更新為 $`\theta_g=\theta_0-\Delta x\thinspace 2\pi/\max(340,0.9W)`$、$`\phi_g=\min(0.17,\max(-0.13,\phi_0+0.0021\Delta y))`$，W 是 stage 寬度。鍵盤方向鍵以每次 $`\pi/18`$ 或 .04 改變目標 yaw／pitch。view buttons 依 0、$`\pi/2`$ 選定預設角度，再以最短角差更新。positionCamera() 亦依 $`0.78\sin\theta+0.10\cos\theta`$ 的符號，交換兩條透明絲襪 mesh 的 renderOrder 1／2，使較近一側先後次序隨視角改變。

### 12.2 Stocking drag 與 skirt pinch

pointerdown 先決定是否為 rotate。若不是 rotate，就 hitCloth：skirt hit 啟動 drape.begin()；stocking hit 啟動 beginGrab()；沒有 hit 則 startOrbit。成功操作會 capture pointer、focus canvas 並更新 cursor。touch 單指沿用一般 pointer 流程；兩指時會終止單指 drag，改由 cameraGesture 接管。

stocking pointermove 以 camera-facing drag plane 的交點減初始 anchor，送到 targetFromVector。其 target 會加入依移動距離變化的深度 offset，再轉到 body local orientation。tension 為 delta length 除以 elastic／denier 共同決定的 limit；達到 1 時呼叫 tear、reflex pulse、release。

skirt pointermove 更新 pinch delta，限制最大長度 .78，並沿 camera normal 加入深度 offset；傳入 drape solver 的是 body local delta。與 stocking 不同，skirt pinch 不會呼叫絲襪 tear threshold。

### 12.3 Keyboard drag、view 與其他 UI

Space 會在多個螢幕 NDC 候選位置 raycast，尋找可抓的 leg cloth；成功後建立一般 grab。方向鍵在 keyboard drag 期間修改 camera-relative x/z 及 y target；未抓取時方向鍵則控制 orbit。Ctrl／Meta+Z 可 undo last tear；R／2 repair；1 可 pin／unpin 當前 grab 或 skirt pinch。Escape 關閉 material dialog、zoom、guide、immersive 或 fallback fullscreen 狀態。

onTap() 同時支援 click 及 touch swipe 後的短距離 tap，並以 8 px 門檻避免把 swipe 誤當 tap。material tabs 與 swatches 更新 ARIA selected 狀態、材質 uniforms、顯示標籤及縮圖。這些 UI 更新不會自行改變 rest geometry；大多數材質選擇只更新 shader uniforms。

### 12.4 Glove helper

頁面另外建立 glove group，內含 wrist／palm section、五個 finger、cuff、lining 及 seam。gloveSection() 以 Catmull-Rom centerline 及 tangent 建立 tube-like cross-section，半徑沿 curve smooth interpolation。poseHand() 依 grab triangle barycentric point 或 skirt pin position 擺放手部；handAxis、handUp、handDepth 建立局部 basis，再轉成 quaternion，持續使用 slerp 平滑旋轉。

手部只是在視覺上提供拉取位置的 helper mesh；它不是 cloth simulation 的碰撞物，也不參與 tights／skirt 的 collision solver。這與實際網格被拉動的數學狀態分離。

### 12.5 音效與背景音樂

clothSound 內嵌五組 24 kHz mono PCM recording：nylon、heavy、cotton、snap、rip。使用者首次互動時才建立 AudioContext，將 base64 samples 解碼成 AudioBuffer，並經 low-pass filter、gain node 播放。drag sound 依累積位移、時間差、load 及 fabric denier／skirt type 決定播放速率、音量與播放片段；tear/contact 會播放 rip／snap，touchPulse 另可使用 navigator.vibrate。

**背景音樂與上述 cloth sound effects 是兩個不同子系統。** HTML 有 #musicPlayer，其 data-src 指向 ./audio/night-blues.96d3f876c9ee.mp3，volume 為 .085。playMusic() 在首次 trusted pointerup、click 或 keydown（排除 music toggle 本身）後嘗試載入及播放；使用者也能透過 music toggle 暫停／播放。故原始 silk.html 並未移除背景音樂，而是具有自動解鎖播放的背景音樂流程。這裡只記錄原始行為，不把專案需求誤寫成已完成修改。

## 13. 主動畫迴圈與每 frame 資料流

### 13.1 時間步長

animate(ms) 每次先排程下一個 requestAnimationFrame。文件隱藏時重設 lastClock 並跳過更新。dt 由 display timestamp 差計算，最大 clamp 為 .055 秒；第一 frame 使用 1/60 秒。若沒有 grab、drape inactive、沒有 orbit、camera 已接近目標且距上一 frame 未達 32 ms，會略過這次更新，以減少 idle rendering。

dynamics 使用固定 step $`\Delta t=1/90`$ 秒。顯示 frame 的 dt 累加到 accumulator；只要 accumulator ≥ 1/90，就重複執行 fixed update。這讓模擬時間步長不直接隨螢幕 refresh rate 改變。由於單一 frame dt 最多 .055 秒，每 frame 最多消化有限數量的 fixed steps；程式沒有將超出部分直接丟棄。

### 13.2 單一 display frame 的順序

每個非 idle frame 按下列順序執行：

1. 以 $`q=1-\exp(-dt\lambda)`$ 插值 angle／pitch 目標，其中 orbit 時 $`\lambda=28`$，否則 $`\lambda=12`$；reduced-motion 時 q=1，直接到目標；其後 positionCamera()。
2. 如為 keyboard drag，更新 keyboard target。
3. tickReflex(dt) 更新 reflex 與兩腿 pose。
4. 將 display dt 加入 accumulator。
5. 對每個 1/90 fixed substep：
   - dressHull.clear()
   - physics(step)：更新 tights patch，執行 own／peer radial collision；一般 patch 額外執行 clearPatchFaces；將受拉 tights nodes deposit 到 dressHull。
   - 令 $`windTime=(ms-windEpoch)\times0.001`$，並令 $`t_s=\max(0,windTime-accumulator+step)`$，將 display-clock wind time 對齊目前 fixed substep，呼叫 drape.step(step, grab, $`t_s`$, windStrength)：使用同一 substep 新生成的 dressHull contact 資料更新 skirt nodes、length constraints 及 radial collision。
   - accumulator 扣除 step。
6. drape.flush() 將 skirt simulation nodes 插值到 render vertices，更新 normals、hem facing 及 edge shadow。
7. 依 swing／reflex 更新 body rotation 與 x position，呼叫 body.updateMatrixWorld(true)。
8. 若仍有 grab，更新 contact skin、stretch attribute、cloth normals 及 joined rise normals。
9. poseHand(dt) 更新 glove helper。
10. 更新 tension UI 與 silkLightPhase。
11. yarnShadows() 檢查 dirty state，必要時重繪兩張 yarn depth／coverage maps。
12. renderer.render(scene,camera) 執行最終 scene rendering。

這個順序有一個重要資料相依：每個 fixed substep 先清空 hull contact，再由當下 tights physics 重新 deposit，然後 skirt solver 才取樣 hull。若將 skirt solver 移到 physics 前面，便會讀取舊資料或空資料；若一個 display frame 有多個 fixed substeps，這組 clear→deposit→drape.step 會對每個 substep 重複。

### 13.3 CPU 與 GPU 的分工

| 工作 | 執行位置 | 動態頻率 |
|---|---|---|
| Parametric rest geometry 建構 | JavaScript CPU | 初始化 |
| Canvas texture 生成 | Canvas 2D CPU | 初始化／swatch |
| tights grab、spring、collision、clearPatchFaces | JavaScript CPU | 每 fixed substep |
| reflex pose／geometry position 更新 | JavaScript CPU | 每 display frame |
| skirt Verlet／PBD／collision | JavaScript CPU | 每 fixed substep |
| skirt render vertex mapping、normal rebuild | JavaScript CPU | drape dirty 時 |
| texture／BufferAttribute upload | Three.js／WebGL resource path | attribute／texture 標記更新時 |
| skin、stocking、briefs、skirt shading | GPU vertex／fragment shader | draw |
| yarn shadow depth／coverage render | GPU render target | dirty 時 |
| final rasterization／depth test／blend | GPU | display frame render |

本頁沒有將布料 solver 寫成 compute shader。自製應用程式 script 亦未建立 Web Worker、OffscreenCanvas 或 SharedArrayBuffer；tights／skirt physics、normal rebuild、geometry mutation 都在 JavaScript 主執行緒執行，並非 CPU 多執行緒工作佇列。GPU 主要負責 rasterization、shader shading、texture lookup、depth rendering 與最終畫面輸出。不能只因它使用 WebGL／shader 就將 tights 或 skirt physics 說成 GPU simulation。

## 14. Tear、undo 及 repair 的原始頁面流程

### 14.1 tear stamp

超過 tension limit 後，tear() 先保存受影響 legs 的 hole list 及完整 mask ImageData，供 undo。tearStamp 為 1024×1536 canvas；依 UV、denier、拉伸方向建立 pseudo-random seed、橢圓尺度與旋轉角。drawLadders() 畫出 ladder runs、兩側 surviving yarn、跨越 opening 的少數 cross threads，再畫中央缺失區。R/G/B channel 的語意與 stocking shader 一致。

普通 leg tear 將 stamp 以週期 UV offset darken compositing 到 leg mask，並在 rear seam 做 wrap。若同一 wale 上相近高度再發生破損，會另外畫出縱向 runs。rise tear 則以 rest-space hit triangle 建立 local tangent frame，投影 stamp 至所有相關 rise UV charts；triangle barycentric interpolation、depth tolerance 及 UV determinant threshold 控制哪些 texels 被更新。

### 14.2 undo 與 repair

undoTear 還原 lastTear 保存的 image pixels、holes array，更新 texture 及 tear relief。repair 則清空 lastTear，release／park patch，settle reflex，清除 dressHull contact，reset drape，清空 tension／swing，將兩腿 mask 填回白色並重建 tear relief。

這些流程在 HTML 原始頁存在；使用者要求 native 專案不做撕裂及破洞時，這一節只是原始參考行為紀錄，不代表必須移植。

## 15. 與 test11 相關的 HTML 實作事實

本節只陳述原始 HTML 的資料流程，不對 native source 做比較，也不從 test11 截圖反推唯一根因。

1. 一般腿部拉扯會建立 legPatch nodes 及 contactFaces；rise patch 則以 riseStitches 代表點及 copies 工作，而且 contactFaces 為空。
2. 一般 patch 每個 quad 取三個 edge midpoint 及兩個 triangle centroid，共五種 face-interior samples。
3. face sample 由 peer leg radial collider 檢查；若在 collider 內，依 sample projection 的 x/z correction 平移構成該 sample 的兩或三個頂點。
4. 每個 sample 與 quad 都讀寫同一份 positions array；同一輪後面的 sample 會看到前面修正後的位置，這是 serial in-place order-dependent update。
5. 最多三輪；每輪若無接觸便 early exit；每輪有接觸時，輪末還會對 patch nodes 重做 own projection 及符合高度條件的 peer projection。
6. peer radial collision 在 y<3.23 時啟用；face broad phase 也使用 peer collider row bound 加 .13 margin。
7. 每次 fixed step 由 dressHull.clear() 開始；tights physics 對 y>2.54 的受拉 nodes deposit，緊接著 skirt solver 才讀取該 step contact field。

這些是可以直接從原始碼核對的執行事實。它們本身不能證明 test11 畫面異常必然來自哪一個 sample、哪一條 patch boundary、法線或透明混合；要辨認具體根因仍須對同一 pose 取得頂點位置、face sample、collider radius、normal、stretch、render order 及 shader depth／coverage 的對照數據。

## 16. 效能與數值特性

### 16.1 初始化成本

初始化成本集中在 procedural texture 產生、parametric geometry 建立、briefs 的 adaptive topology、dressHull triangle slicing、collider radial sampling、rise stitch graph 及 skirt 的 208 次 pre-drape fixed steps。這些工作多數不會在每個 frame 重複執行。dressHull 及 leg colliders 的建置有大量 CPU loops；它們是初始化成本，不應跟 per-frame cost 混為一談。

### 16.2 每 frame／fixed substep 成本

高成本工作包括：

- tights patch node spring／neighbor coupling 與 radial collision；
- 普通 patch 的 clearPatchFaces() 五點樣本及最多三輪 serial mutation；
- skirt 所有 active nodes 的 Verlet integration、三輪 link constraints、每輪 hull collision；
- skirt render vertices 的四點 mapping、normal recomputation、hem facing update；
- grab 時 skin／cloth normals、joined stitch normals 的更新；
- dirty yarn shadow 的兩次 1024² render target pass。

drape inactive 時會停止 step；dirty=false 時 flush 不會重寫 mesh；yarn shadow versions 未變時不重新 render shadow maps。idle animation 也可低於約 32 ms 的節奏略過畫面更新。這些是頁面既有的 activity／dirty gating。

### 16.3 數值限制

- Hermite profile 以 landmark interpolation 表示，不是 measured continuous anatomy 的解析解。
- legSectionPoint 只做最多六次固定修正，不提供對所有高度的收斂保證。
- tights collision 是 height-row × angle-bin 的 radial approximation，並非完整 triangle-mesh continuous collision detection。
- clearPatchFaces 只在五個 sample points 檢查 triangle／quad interior，無法證明整個 face 沒有穿透。
- skirt length constraints 只有三輪 sequential projection，constraint system 可能留下 residual error。
- skirt collision 以 radial hull 近似，不做任意 mesh-to-mesh triangle collision。
- skirt self-interaction 以 angular panel separation 維持環向次序，不是通用 self-collision。
- stocking shader 中的 density、fiber retention、lighting、shadow coverage 是為了得到預期視覺而設定的模型，不應直接解釋成實際織物微觀材料定律。
- normal 與 shadow quality 受 mesh tessellation、screen derivative、render target resolution、texture sampling 及 draw order 共同影響。

### 16.4 效果判斷所需的分層觀測

若需要判斷畫面異常，應依資料流觀察而非只看最終顏色：

1. rest geometry：triangle index、位置、UV、rest normal、seam copies。
2. interaction：hit triangle、barycentric weights、patch node set、patch weights、target plane，以及 Mesh.raycast broad-phase 所使用的 boundingSphere／boundingBox 是否仍涵蓋當前變形。
3. physics：每步 node displacement、velocity、own／peer collision result。
4. face correction：五個 sample 的 pre/post coordinates、peer radius、每個 sample 實際套用到的 vertices、輪次及 early-exit。
5. mesh reconstruction：current positions、stretch、recomputed normals、joined normals、bounding sphere。
6. rendering：depth write、transparent blend、renderOrder、fragment discard、density alpha、shadow depth／coverage。

只有在這些層次的資料可以對應到同一個 fixed substep 及同一個畫面狀態時，才足以區分 geometry displacement、normal discontinuity、texture coverage、shadowing 或透明繪製排序等不同類型原因。

## 17. 核對索引

以下索引指向原始 silk.html 的自製應用程式程式碼，不包含 Three.js bundle 的逐函式索引。

| 主題 | 原始碼位置 |
|---|---|
| createTextiles、fishnet、lace、tartan、brushedWool | 38,342–38,599 |
| WebGL renderer、edgeTexture、shared shader | 38,601–38,890 |
| skin／stocking shader | 38,775–39,090 |
| profile、pelvis、thigh、legPoint、grid | 39,091–39,590 |
| tightsGeometry、createLeg、riseStitches | 39,591–39,886 |
| yoke、saddle、modalBriefs | 39,887–40,371 |
| skirt shader、dressHull、fittedPleat、hem、waistband、abdomen | 40,372–40,921 |
| drape solver、Verlet、PBD、collision、flush | 40,922–41,348 |
| tear relief、yarn shadow pass | 41,349–41,536 |
| clothSound、camera、zoom、swatches、ray picking | 41,537–42,162 |
| glove helper、risePatch、beginGrab、legPatch | 42,163–42,533 |
| orbit、touch、target、release、tear | 42,534–43,032 |
| clearLegSurface、clearPatchFaces、tights physics、colliders | 43,033–43,324 |
| reflex、contact skin、mesh strain、undo、repair | 43,325–43,646 |
| music、guide、immersive、animate | 43,647–43,888 |
| Cloudflare challenge／beacon | 43,889–43,937 |

---

## 18. 結論

silk.html 是一個由 JavaScript CPU 建立及更新 parametric body／garment geometry、以 Three.js r174 WebGL renderer 進行 GPU shader rasterization 的互動式 3D 頁面。腿部與 pelvis 由 profile／Hermite 曲線及局部解析形狀生成；絲襪以兩個 UV charts 表示，再用 riseStitches 把實際相接位置合併成物理代表點；briefs、saddle、短裙及其 collision hull 依序重用前面生成的 geometry。

絲襪拉扯的主體是 CPU patch spring／damping、own／peer radial collision 及一般 patch 專有的 face-interior correction。短裙則另有較稀疏的 CPU Verlet／PBD simulation grid，將位移插值回高密度 render mesh。shader 負責 yarn／skin／flannel appearance、各向異性高光、細節 footprint filtering 與 yarn shadow，而不是負責布料的主要動態求解。

理解 test11 必須保留 HTML 的實際更新語意：一般 patch 的五個 face samples、serial in-place correction、最多三輪及每輪末的 particle projection 是一個整體程序；只用「有做碰撞」或「有做 face correction」概括，會丟失影響結果的更新順序與資料相依。

本文未執行瀏覽器實機視覺測試或 GPU benchmark。本文已依固定 silk.html blob 對自製應用程式的主要 function groups 作靜態執行流程／數學實作拆解，並在 SILK_REF.md §9.12–9.13 補充 project-selected app functions 與其實際使用的 Three.js r174 methods／internal call paths；但沒有逐一人工審閱第三方 bundle 全部 526 個具名 functions、所有 methods／anonymous／arrow functions 或 419 exports，因此仍不能稱為全 bundle exhaustive function audit。未經實機量測的效能及畫面推論，均不視為已驗證結果。
