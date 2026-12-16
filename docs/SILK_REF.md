# SILK 參考：silk.html 的執行語意、數學模型與 native 實作映射

查核日期：2026-12-15  
基準 branch：native-d3d11-foundation  
本次工作開始時 HEAD：505845fc0300279368707f86b781346e90d1b18a  
本次 native 實作對照 commit：e4c33656ac82c122c46cdc68dca646d7c2f1e8d0  
silk.html blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec

## 1. 證據範圍與判斷原則

本文件以指定 branch 的 silk.html 作為行為基準，並以同一 branch 的 C／HLSL 原始碼核對 native 實作映射。原始頁面自製程式碼位於 Three.js r174 bundle 之後；bundle 是第三方引擎，不把其內部實作誤稱為 silk 的演算法。

原始頁面自製程式的責任分為：

1. **CPU 建模**：建立 profile、body／leg／stocking／briefs／skirt 幾何、triangle topology、UV、stitch graph、碰撞資料及 procedural texture。
2. **CPU 動態更新**：處理 ray picking、grab patch、絲襪彈簧／阻尼、碰撞、短裙 Verlet／PBD、頂點法線及 render mesh 更新。
3. **GPU 顯示**：執行 skin／stocking／briefs／skirt shader、透明混合、depth test、texture sampling 及 yarn shadow render pass。
4. **互動控制**：把滑鼠／觸控／鍵盤輸入轉換成 camera 或 garment state；UI 本身不是幾何或物理模型。

這是原始程式的實際分工，不表示 CPU solver 是唯一正確選擇。native 專案可把計算搬到 GPU，但必須保留輸入、狀態轉移、約束順序、碰撞條件及輸出幾何的可觀察效果；僅有「同樣使用 spring」或「同樣有 collision」不足以證明等價。

### 1.1 本專案範圍優先於 HTML 功能清單

本專案要求固定採用墨黑 120D、原始預設彈性、原始預設短裙樣式；不提供材質／設置選單，不移植手模型，不做 tear、hole、undo、repair、梯度破損或修補，不播放背景音樂。這些是 native 專案的明確範圍限制，不是對 HTML 原始行為的描述。

原始 HTML 的初始絲襪 denier 是 20、elastic 是 65，並可由 UI 改變；本專案的 120D 是明確目標設定，不能把 HTML 初始 20D 誤認為本專案目標。原始頁面的背景音樂與 cloth sound effects 是不同子系統；去除背景音樂不代表必須移植或刪除音效系統。clothSound 的 drag／contact cue 與 playMusic 的背景音樂播放路徑應分別處理；tear 專用 rip cue 隨 tear 功能一併排除。

相機操作亦有明確差異：原始 HTML 以右鍵進行 orbit；本專案要求按住右鍵時，沿 camera 水平／垂直方向平移視角。native 應保留可自由旋轉的 yaw／pitch，並依本專案規格實作右鍵 pan，而不是照搬 HTML 的右鍵 orbit。

## 2. 載入、初始化與幾何依賴

### 2.1 原始頁面啟動順序

原始頁面先建立 Three.js scene、orthographic camera、WebGL renderer、body group、共同 uniforms 與 procedural textile textures，再建立 profile／曲面函式及服裝幾何。依賴順序如下：

1. renderer、scene、camera、共同 shader source 與 texture。
2. profile、torso、pelvis、thigh 等 rest-surface 函式。
3. 兩腿 skin／stocking mesh 與 rise stitch topology。
4. yoke、pelvic saddle、briefs。
5. 從 briefs 與 stockings 建立 skirt collision hull。
6. skirt、pile shell、hem facing、waistband。
7. 建立 skirt simulation、初始化 constraints，並在重力下預模擬 208 個 1/90 秒步長。
8. 建立輔助 shadow resources 與互動控制，最後啟動 animation loop。

skirt collision hull 需要已建立的 briefs／stocking surface；skirt simulation 又需要 skirt render geometry 與 hull。這是資料相依，不是可任意調換的初始化清單。

### 2.2 Profile 與 Hermite interpolation

原始頁面以離散 landmark 表示腿部 profile、torso section、fold、leg opening 等曲線。對嚴格遞增節點 $`x_i`$、$`y_i`$，相鄰 secant slope：

$$
a_i=\frac{y_i-y_{i-1}}{x_i-x_{i-1}},\qquad
b_i=\frac{y_{i+1}-y_i}{x_{i+1}-x_i}.
$$

若 $`a_ib_i\leq0`$，內部 tangent 設為零；否則使用 weighted harmonic mean。令 $`h_0=x_i-x_{i-1}`$、$`h_1=x_{i+1}-x_i`$、$`w_0=2h_1+h_0`$、$`w_1=h_1+2h_0`$：

$$
m_i=\frac{w_0+w_1}{w_0/a_i+w_1/b_i}.
$$

在區間 $`i`$，令 $`h=x_{i+1}-x_i`$、$`t=clamp((x-x_i)/h,0,1)`$，cubic Hermite interpolation：

$$
\begin{aligned}
f(x)={}&(2t^3-3t^2+1)y_i+(t^3-2t^2+t)hm_i\\
&+(-2t^3+3t^2)y_{i+1}+(t^3-t^2)hm_{i+1}.
\end{aligned}
$$

端點 tangent 使用相鄰單側 secant；超出節點範圍時 clamp 到端點，不作外插。此法提供連續輪廓插值並抑制部分局部 overshoot；不能據此宣稱任意資料集都具有全域 monotonicity、最小曲率或真實解剖精度。

native **silk_geometry_sample_curve()** 以相同 harmonic-slope 原理直接計算當前區間 tangent，避免預先保存 slope table。兩者在有效、嚴格遞增 landmark 上的數學目標一致；實際浮點結果仍可能因計算順序與精度不同而略有差異。

### 2.3 Smoothstep、Gaussian 與網格法線

當 $`b>a`$，cubic smoothstep 定義為：

$$
t=clamp\left(\frac{x-a}{b-a},0,1\right),\qquad S(a,b,x)=t^2(3-2t).
$$

其兩端一階導數為零，適合混合曲面、限制區域影響或淡化材質細節。呼叫端必須確保 $`b-a`$ 非零。局部形狀使用 Gaussian 權重：

$$
G(x;c,w)=\exp\left(-\left(\frac{x-c}{w}\right)^2\right),\qquad w>0.
$$

腿部 grid 使用 $`U=128`$、$`V=140`$。每個 vertex 由 $`u=i/U`$、$`v=j/V`$ 取樣曲面；每個 quad 以固定對角線分成 triangles，索引為 $`(a,a+1,b+1)`$ 與 $`(a,b+1,b)`$，其中 $`a=j(U+1)+i`$、$`b=a+U+1`$。特定 medial saddle cells 不建立，避免與共同 saddle surface 重疊。

triangle 的未正規化 face normal：

$$
n_f=(p_1-p_0)\times(p_2-p_0).
$$

vertex normal 是 incident face normals 的總和再正規化。這是 area-weighted normal（cross-product 長度等於平行四邊形面積），不是對各 face unit normal 做等權平均。週期 UV seam 的兩端 normal 相加後共用，但 vertex position 與 UV chart 不合併。同一物理位置可因 UV chart 不同而有多個 render vertices；若物理更新只改其中一份，rise seam 便會裂開。

對非退化 triangle，hit point 的 barycentric representation：

$$
p=\lambda_0p_0+\lambda_1p_1+\lambda_2p_2,\quad
\lambda_0+\lambda_1+\lambda_2=1,\quad \lambda_i\geq0.
$$

$`\lambda_i`$ 是 barycentric weights，可將 hit point 映射至來源 surface 或 simulation nodes。若 triangle 退化，權重不再有唯一解；必須拒絕 mapping 或使用明確 fallback。

## 3. 身體、絲襪與 rise seam

腿部截面由 profile 半寬、前／後深度與 leg center 組成，再疊加 knee、tendon、calf、hamstring、thigh plane、inner-thigh、inguinal、posterior seat 等局部 Gaussian／smoothstep 形狀。pelvis 由 torso sections 與局部形狀場組合。這些位移在幾何建立時完成，不是 shader 顏色假象。

絲襪與 briefs 的 fit、collider radial profile 及 skirt hull 都依賴同一 rest surface。因此幾何改動若只更新可見 mesh，卻不更新碰撞或 attachment 基準資料，互動結果就會與畫面脫節。

每條腿各有一張 stocking UV chart。兩張 chart 在 rise 處的部分 vertices 具有相同 rest position，但不是同一個 vertex index。原始 HTML 以位置量化 key（各分量乘 10^5 後 round）建立 stitch representative，並為每個代表點保存 UV-chart copies、相鄰代表點 adjacency、incident faces（供 area-weighted normal reconstruction）。

rise patch 沿 adjacency graph 做 breadth-first traversal，並以代表點而不是每個 UV duplicate vertex 作物理節點。更新代表點後，所有 copies 必須同步位置；joined normals 則由相關 faces 的 cross-products 加總。這是縫合接縫的物理連續性與視覺法線連續性兩個獨立條件。

native **silk_stitch_build()** 將位置 hash、edge deduplication、adjacency ranges 與 face lists 預先建好。hash key 的量化精度是一項幾何判定容差；不能把量化相等當成數學上的精確位置相等。

原始頁面每個 stocking vertex 保存 rest position、rest wale direction、stretch 及 rise chart 座標。rest wale 是沿高度方向的 rest tangent；rise 區域混合到共同 chart 方向，避免跨接縫時紗線方向翻轉。native **SilkStockAttribute** 同樣保存 **rest_wale** 與 **rise_weave**，這些屬性必須與 rest geometry 參數化一致。

## 4. 材質貼圖與 120D 墨黑絲襪

### 4.1 Procedural texture

原始頁面以 Canvas 2D 在 CPU 產生 tile，再建立 CanvasTexture 並上傳 GPU。主要材質 tile 使用 RepeatWrapping；anisotropy 受硬體上限裁切。魚網、蕾絲、tartan、brushed wool 是不同的 procedural texture generation，不是每個 fragment 即時重新畫出圖案。

本專案只需保留墨黑絲襪與預設墨黑雙線百褶短裙所需的貼圖／材質資料。魚網、蕾絲、其他顏色、其他裙料及 UI swatches 均非必要。短裙 brushed-wool tile 為 512×512 texels，使用固定 seed 的 pseudo-random sequence，繪製 17,500 條 fibre strokes；最後 1,250 條採較長、較亮的 raised-fibre 分布。native **silk_wool_generate()** 保留相同 tile 尺寸、seed 與纖維數量等核心生成語意。

### 4.2 Denier、coverage 與 stretch retention

原始 stocking shader 先依 denier 建立 base coverage：

$$
b=0.246+0.0060d
$$

其中 $`d`$ 為 denier。再依表面與視線夾角補償斜視 coverage：

$$
\rho_0=1-(1-b)^{1/\max(0.20,|n\cdot v|^{0.71})}.
$$

這是畫面 coverage model，不是實際紗線密度的微觀物理定律。當 $`d=120`$ 時，$`b=0.966`$；120D 的高 coverage 由 shader 模型直接決定，並非單純把黑色 RGB 加深。

拉伸保留率：

$$
r(e)=\frac{1}{1+2.65\,clamp(e,0,5)}
$$

普通絲襪使用 thin-sheet coverage 轉換：

$$
\rho_s=1-(1-clamp(\tilde\rho,0.001,0.992))^{r(e)}.
$$

再加入 stretched-knit contribution：

$$
\rho_f=\rho_s+0.094K(1-r(e))\sqrt{r(e)}
$$

其中 $`K`$ 是 stretched-knit signal；最終 alpha 受 0…0.98 限制，並乘上 surviving-yarn integrity。patterned branch 使用另一個 yarn-coverage 模型，但本專案固定 plain black stocking，不需要 patterned material 分支。

native **stocking.hlsl** 將 denier 固定為 120，並保留相同 base coverage、view-angle compensation、retention 與 knit-detail attenuation 概念。要注意 stretch attribute 的定義：原始 HTML 以局部 area ratio、axial ratio 與 anchor load 組合；native vertex shader 以相鄰方向長度比的最大值形成 elongation。兩者不是相同數學量，不能只因都叫 stretch 就宣稱完全相同。應以 shader 實際使用的 $`e`$ 值及 coverage 輸出為比較對象。

### 4.3 Knit filtering 與 anisotropic reflection

絲襪 knit pattern 由週期 band、loop、slub、wale 等訊號組成。高頻細節使用 screen-space derivative：

$$
B(q)=\cos(2\pi q)\exp(-3.2\,fwidth(q)^2).
$$

fwidth(q) 近似 fragment 在螢幕 x、y 方向的變化總量；當週期頻率超過 pixel sampling 能力時，exponential term 降低細節強度，以減少 aliasing／moiré。這不是 mipmapping 的替代品，而是針對 procedural frequency 的 footprint attenuation。

各向異性 yarn reflection 使用 wale／course tangent frame。令 $`N`$ 為表面法線、$`V`$ 為視線方向、$`L`$ 為光線方向、$`H=normalize(L+V)`$；$`W`$ 是投影到切平面的 wale direction，$`T=W\times N`$。strip lobe：

$$
s=\left(\frac{H\cdot T}{w},\frac{H\cdot W}{\ell}\right),\qquad
R=\exp(-s\cdot s)S(-0.15,0.30,N\cdot L)S(0.16,0.70,N\cdot H).
$$

$`w`$ 與 $`\ell`$ 分別控制 course、wale 方向的 lobe width。這是沿紗線方向拉長的高光，不等同 isotropic Phong highlight。normal、wale 與 tangent frame 若未保持一致，高光會在 UV seam 或拉伸時跳動。

### 4.4 Transparency 與 draw order

原始 stockings 是 transparent、DoubleSide、depthWrite=false；兩腿依 camera angle 調整 renderOrder。`createLeg(-1)` 建立 side=-1（`legs[0]`），`createLeg(1)` 建立 side=+1（`legs[1]`）。`positionCamera()` 以 `rightIsNear = 0.78 sin(yaw) + 0.10 cos(yaw) > 0` 判斷：條件成立時 side=-1 的 `renderOrder=1`、side=+1 的 `renderOrder=2`；否則交換。Three.js transparent list 按 `renderOrder` 升序，因此較遠腿先畫、較近腿後畫。這是 per-object/per-leg ordering，不是 mesh triangles 的逐三角形排序或 OIT。

native D3D11 需明確設定 blend state、depth-stencil state、rasterizer 與 draw order。透明面不寫 depth 的效果，不能以一般 opaque depth-write state 代替。native 已複製同一 yaw 判斷式，以每腿 index ranges 保留遠腿先、近腿後；每條腿再先使用 `D3D11_CULL_FRONT`（剔除 front faces，留下 back faces），再使用 `D3D11_CULL_BACK`（留下 front faces）各提交一次。兩個 state 使用 `FrontCounterClockwise=FALSE`，固定 D3D11 render-target winding convention。`stocking.hlsl` 的 `normal_light` 依 `dot(normal, view_direction)` 將法線轉向視線，因此兩 pass 共用同一 shader；alpha blending、LESS_EQUAL depth test、depth-write disabled 均維持不變。每條腿的兩個 pass 連續提交後才畫下一腿，對應 Three.js `renderObject()` 的 BackSide pass 再 FrontSide pass。這只補齊 per-leg object order 與 per-object two-sided passes，不是 per-triangle sorting 或 OIT；透明重疊結果仍須在 D3D11 runtime 逐 yaw/pitch 驗證。

## 5. Stocking drag 的輸入與物理狀態

### 5.1 Picking 與 mapping

原始頁面將 pointer client coordinates 轉成 normalized device coordinates，再由 camera raycast scene meshes。最近的可抓 hit 必須是有效 stocking surface；若前方 hit 是 skin／briefs，不能穿透它去抓後方絲襪。hit triangle 透過 barycentric weights 轉成 surface anchor，再建立 drag patch。

一般 leg patch 的影響區域以環向 model-space 距離與垂直距離形成橢圓支撐範圍。令正規化距離為 $`d_i`$，只納入 $`d_i<1`$ 的 nodes，位置權重：

$$
w_i=(1-d_i)^{2.35}.
$$

load weight 使用較緩的 exponent 1.35。rise patch 則沿 stitch adjacency graph 搜尋代表點，並限制在相同 normalized spatial support 內。普通 patch 以 chart vertices／quads 為主，rise patch 以 sewn representatives 為主，兩者不是同一種拓樸。

### 5.2 Camera-facing drag plane

拖曳不是直接改 UV，也不是沿皮膚 normal 拉動。初始 hit point 定義 camera-facing plane；pointer ray 與此 plane 相交，交點相對初始 anchor 的位移形成 world-space delta，再轉為 body local space。這使拖曳方向與視角一致。

為避免 pointer 深度漂移，plane normal 必須固定於 drag 開始時的 camera orientation；若每次 pointermove 都重建 plane，camera 或 pointer 的細微變化會改變 anchor mapping。

### 5.3 Spring、damping 與鄰接耦合

HTML 普通 patch 對每個 node 計算 target spring 與四鄰接 coupling。令 $`d_i`$ 為相對 rest displacement、$`f`$ 為 target displacement、$`w_i`$ 為 patch weight、$`N(i)`$ 為有效鄰接集合：

$$
F_i=k(w_i f-d_i)+c\sum_{j\in N(i)}(d_j-d_i).
$$

velocity update：

$$
v_i^{n+1}=\left(v_i^n+F_i\Delta t\right)e^{-\gamma\Delta t}
$$

position update：

$$
p_i^{n+1}=p_i^n+v_i^{n+1}\Delta t.
$$

這是帶指數阻尼的顯式 spring／neighbor-coupling 更新。# SILK 參考：silk.html 的執行語意、數學模型與 native 實作映射

查核日期：2026-12-15  
基準 branch：native-d3d11-foundation  
本次工作開始時 HEAD：505845fc0300279368707f86b781346e90d1b18a  
本次 native 實作對照 commit：e4c33656ac82c122c46cdc68dca646d7c2f1e8d0  
silk.html blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec

## 1. 證據範圍與判斷原則

本文件以指定 branch 的 silk.html 作為行為基準，並以同一 branch 的 C／HLSL 原始碼核對 native 實作映射。原始頁面自製程式碼位於 Three.js r174 bundle 之後；bundle 是第三方引擎，不把其內部實作誤稱為 silk 的演算法。

原始頁面自製程式的責任分為：

1. **CPU 建模**：建立 profile、body／leg／stocking／briefs／skirt 幾何、triangle topology、UV、stitch graph、碰撞資料及 procedural texture。
2. **CPU 動態更新**：處理 ray picking、grab patch、絲襪彈簧／阻尼、碰撞、短裙 Verlet／PBD、頂點法線及 render mesh 更新。
3. **GPU 顯示**：執行 skin／stocking／briefs／skirt shader、透明混合、depth test、texture sampling 及 yarn shadow render pass。
4. **互動控制**：把滑鼠／觸控／鍵盤輸入轉換成 camera 或 garment state；UI 本身不是幾何或物理模型。

這是原始程式的實際分工，不表示 CPU solver 是唯一正確選擇。native 專案可把計算搬到 GPU，但必須保留輸入、狀態轉移、約束順序、碰撞條件及輸出幾何的可觀察效果；僅有「同樣使用 spring」或「同樣有 collision」不足以證明等價。

### 1.1 本專案範圍優先於 HTML 功能清單

本專案要求固定採用墨黑 120D、原始預設彈性、原始預設短裙樣式；不提供材質／設置選單，不移植手模型，不做 tear、hole、undo、repair、梯度破損或修補，不播放背景音樂。這些是 native 專案的明確範圍限制，不是對 HTML 原始行為的描述。

原始 HTML 的初始絲襪 denier 是 20、elastic 是 65，並可由 UI 改變；本專案的 120D 是明確目標設定，不能把 HTML 初始 20D 誤認為本專案目標。原始頁面的背景音樂與 cloth sound effects 是不同子系統；去除背景音樂不代表必須移植或刪除音效系統。clothSound 的 drag／contact cue 與 playMusic 的背景音樂播放路徑應分別處理；tear 專用 rip cue 隨 tear 功能一併排除。

相機操作亦有明確差異：原始 HTML 以右鍵進行 orbit；本專案要求按住右鍵時，沿 camera 水平／垂直方向平移視角。native 應保留可自由旋轉的 yaw／pitch，並依本專案規格實作右鍵 pan，而不是照搬 HTML 的右鍵 orbit。

## 2. 載入、初始化與幾何依賴

### 2.1 原始頁面啟動順序

原始頁面先建立 Three.js scene、orthographic camera、WebGL renderer、body group、共同 uniforms 與 procedural textile textures，再建立 profile／曲面函式及服裝幾何。依賴順序如下：

1. renderer、scene、camera、共同 shader source 與 texture。
2. profile、torso、pelvis、thigh 等 rest-surface 函式。
3. 兩腿 skin／stocking mesh 與 rise stitch topology。
4. yoke、pelvic saddle、briefs。
5. 從 briefs 與 stockings 建立 skirt collision hull。
6. skirt、pile shell、hem facing、waistband。
7. 建立 skirt simulation、初始化 constraints，並在重力下預模擬 208 個 1/90 秒步長。
8. 建立輔助 shadow resources 與互動控制，最後啟動 animation loop。

skirt collision hull 需要已建立的 briefs／stocking surface；skirt simulation 又需要 skirt render geometry 與 hull。這是資料相依，不是可任意調換的初始化清單。

### 2.2 Profile 與 Hermite interpolation

原始頁面以離散 landmark 表示腿部 profile、torso section、fold、leg opening 等曲線。對嚴格遞增節點 $`x_i`$、$`y_i`$，相鄰 secant slope：

$$
a_i=\frac{y_i-y_{i-1}}{x_i-x_{i-1}},\qquad
b_i=\frac{y_{i+1}-y_i}{x_{i+1}-x_i}.
$$

若 $`a_ib_i\leq0`$，內部 tangent 設為零；否則使用 weighted harmonic mean。令 $`h_0=x_i-x_{i-1}`$、$`h_1=x_{i+1}-x_i`$、$`w_0=2h_1+h_0`$、$`w_1=h_1+2h_0`$：

$$
m_i=\frac{w_0+w_1}{w_0/a_i+w_1/b_i}.
$$

在區間 $`i`$，令 $`h=x_{i+1}-x_i`$、$`t=clamp((x-x_i)/h,0,1)`$，cubic Hermite interpolation：

$$
\begin{aligned}
f(x)={}&(2t^3-3t^2+1)y_i+(t^3-2t^2+t)hm_i\\
&+(-2t^3+3t^2)y_{i+1}+(t^3-t^2)hm_{i+1}.
\end{aligned}
$$

端點 tangent 使用相鄰單側 secant；超出節點範圍時 clamp 到端點，不作外插。此法提供連續輪廓插值並抑制部分局部 overshoot；不能據此宣稱任意資料集都具有全域 monotonicity、最小曲率或真實解剖精度。

native **silk_geometry_sample_curve()** 以相同 harmonic-slope 原理直接計算當前區間 tangent，避免預先保存 slope table。兩者在有效、嚴格遞增 landmark 上的數學目標一致；實際浮點結果仍可能因計算順序與精度不同而略有差異。

### 2.3 Smoothstep、Gaussian 與網格法線

當 $`b>a`$，cubic smoothstep 定義為：

$$
t=clamp\left(\frac{x-a}{b-a},0,1\right),\qquad S(a,b,x)=t^2(3-2t).
$$

其兩端一階導數為零，適合混合曲面、限制區域影響或淡化材質細節。呼叫端必須確保 $`b-a`$ 非零。局部形狀使用 Gaussian 權重：

$$
G(x;c,w)=\exp\left(-\left(\frac{x-c}{w}\right)^2\right),\qquad w>0.
$$

腿部 grid 使用 $`U=128`$、$`V=140`$。每個 vertex 由 $`u=i/U`$、$`v=j/V`$ 取樣曲面；每個 quad 以固定對角線分成 triangles，索引為 $`(a,a+1,b+1)`$ 與 $`(a,b+1,b)`$，其中 $`a=j(U+1)+i`$、$`b=a+U+1`$。特定 medial saddle cells 不建立，避免與共同 saddle surface 重疊。

triangle 的未正規化 face normal：

$$
n_f=(p_1-p_0)\times(p_2-p_0).
$$

vertex normal 是 incident face normals 的總和再正規化。這是 area-weighted normal（cross-product 長度等於平行四邊形面積），不是對各 face unit normal 做等權平均。週期 UV seam 的兩端 normal 相加後共用，但 vertex position 與 UV chart 不合併。同一物理位置可因 UV chart 不同而有多個 render vertices；若物理更新只改其中一份，rise seam 便會裂開。

對非退化 triangle，hit point 的 barycentric representation：

$$
p=\lambda_0p_0+\lambda_1p_1+\lambda_2p_2,\quad
\lambda_0+\lambda_1+\lambda_2=1,\quad \lambda_i\geq0.
$$

$`\lambda_i`$ 是 barycentric weights，可將 hit point 映射至來源 surface 或 simulation nodes。若 triangle 退化，權重不再有唯一解；必須拒絕 mapping 或使用明確 fallback。

## 3. 身體、絲襪與 rise seam

腿部截面由 profile 半寬、前／後深度與 leg center 組成，再疊加 knee、tendon、calf、hamstring、thigh plane、inner-thigh、inguinal、posterior seat 等局部 Gaussian／smoothstep 形狀。pelvis 由 torso sections 與局部形狀場組合。這些位移在幾何建立時完成，不是 shader 顏色假象。

絲襪與 briefs 的 fit、collider radial profile 及 skirt hull 都依賴同一 rest surface。因此幾何改動若只更新可見 mesh，卻不更新碰撞或 attachment 基準資料，互動結果就會與畫面脫節。

每條腿各有一張 stocking UV chart。兩張 chart 在 rise 處的部分 vertices 具有相同 rest position，但不是同一個 vertex index。原始 HTML 以位置量化 key（各分量乘 10^5 後 round）建立 stitch representative，並為每個代表點保存 UV-chart copies、相鄰代表點 adjacency、incident faces（供 area-weighted normal reconstruction）。

rise patch 沿 adjacency graph 做 breadth-first traversal，並以代表點而不是每個 UV duplicate vertex 作物理節點。更新代表點後，所有 copies 必須同步位置；joined normals 則由相關 faces 的 cross-products 加總。這是縫合接縫的物理連續性與視覺法線連續性兩個獨立條件。

native **silk_stitch_build()** 將位置 hash、edge deduplication、adjacency ranges 與 face lists 預先建好。hash key 的量化精度是一項幾何判定容差；不能把量化相等當成數學上的精確位置相等。

原始頁面每個 stocking vertex 保存 rest position、rest wale direction、stretch 及 rise chart 座標。rest wale 是沿高度方向的 rest tangent；rise 區域混合到共同 chart 方向，避免跨接縫時紗線方向翻轉。native **SilkStockAttribute** 同樣保存 **rest_wale** 與 **rise_weave**，這些屬性必須與 rest geometry 參數化一致。

## 4. 材質貼圖與 120D 墨黑絲襪

### 4.1 Procedural texture

原始頁面以 Canvas 2D 在 CPU 產生 tile，再建立 CanvasTexture 並上傳 GPU。主要材質 tile 使用 RepeatWrapping；anisotropy 受硬體上限裁切。魚網、蕾絲、tartan、brushed wool 是不同的 procedural texture generation，不是每個 fragment 即時重新畫出圖案。

本專案只需保留墨黑絲襪與預設墨黑雙線百褶短裙所需的貼圖／材質資料。魚網、蕾絲、其他顏色、其他裙料及 UI swatches 均非必要。短裙 brushed-wool tile 為 512×512 texels，使用固定 seed 的 pseudo-random sequence，繪製 17,500 條 fibre strokes；最後 1,250 條採較長、較亮的 raised-fibre 分布。native **silk_wool_generate()** 保留相同 tile 尺寸、seed 與纖維數量等核心生成語意。

### 4.2 Denier、coverage 與 stretch retention

原始 stocking shader 先依 denier 建立 base coverage：

$$
b=0.246+0.0060d
$$

其中 $`d`$ 為 denier。再依表面與視線夾角補償斜視 coverage：

$$
\rho_0=1-(1-b)^{1/\max(0.20,|n\cdot v|^{0.71})}.
$$

這是畫面 coverage model，不是實際紗線密度的微觀物理定律。當 $`d=120`$ 時，$`b=0.966`$；120D 的高 coverage 由 shader 模型直接決定，並非單純把黑色 RGB 加深。

拉伸保留率：

$$
r(e)=\frac{1}{1+2.65\,clamp(e,0,5)}
$$

普通絲襪使用 thin-sheet coverage 轉換：

$$
\rho_s=1-(1-clamp(\tilde\rho,0.001,0.992))^{r(e)}.
$$

再加入 stretched-knit contribution：

$$
\rho_f=\rho_s+0.094K(1-r(e))\sqrt{r(e)}
$$

其中 $`K`$ 是 stretched-knit signal；最終 alpha 受 0…0.98 限制，並乘上 surviving-yarn integrity。patterned branch 使用另一個 yarn-coverage 模型，但本專案固定 plain black stocking，不需要 patterned material 分支。

native **stocking.hlsl** 將 denier 固定為 120，並保留相同 base coverage、view-angle compensation、retention 與 knit-detail attenuation 概念。要注意 stretch attribute 的定義：原始 HTML 以局部 area ratio、axial ratio 與 anchor load 組合；native vertex shader 以相鄰方向長度比的最大值形成 elongation。兩者不是相同數學量，不能只因都叫 stretch 就宣稱完全相同。應以 shader 實際使用的 $`e`$ 值及 coverage 輸出為比較對象。

### 4.3 Knit filtering 與 anisotropic reflection

絲襪 knit pattern 由週期 band、loop、slub、wale 等訊號組成。高頻細節使用 screen-space derivative：

$$
B(q)=\cos(2\pi q)\exp(-3.2\,fwidth(q)^2).
$$

fwidth(q) 近似 fragment 在螢幕 x、y 方向的變化總量；當週期頻率超過 pixel sampling 能力時，exponential term 降低細節強度，以減少 aliasing／moiré。這不是 mipmapping 的替代品，而是針對 procedural frequency 的 footprint attenuation。

各向異性 yarn reflection 使用 wale／course tangent frame。令 $`N`$ 為表面法線、$`V`$ 為視線方向、$`L`$ 為光線方向、$`H=normalize(L+V)`$；$`W`$ 是投影到切平面的 wale direction，$`T=W\times N`$。strip lobe：

$$
s=\left(\frac{H\cdot T}{w},\frac{H\cdot W}{\ell}\right),\qquad
R=\exp(-s\cdot s)S(-0.15,0.30,N\cdot L)S(0.16,0.70,N\cdot H).
$$

$`w`$ 與 $`\ell`$ 分別控制 course、wale 方向的 lobe width。這是沿紗線方向拉長的高光，不等同 isotropic Phong highlight。normal、wale 與 tangent frame 若未保持一致，高光會在 UV seam 或拉伸時跳動。

### 4.4 Transparency 與 draw order

原始 stockings 是 transparent、DoubleSide、depthWrite=false；兩腿依 camera angle 調整 renderOrder。`createLeg(-1)` 建立 side=-1（`legs[0]`），`createLeg(1)` 建立 side=+1（`legs[1]`）。`positionCamera()` 以 `rightIsNear = 0.78 sin(yaw) + 0.10 cos(yaw) > 0` 判斷：條件成立時 side=-1 的 `renderOrder=1`、side=+1 的 `renderOrder=2`；否則交換。Three.js transparent list 按 `renderOrder` 升序，因此較遠腿先畫、較近腿後畫。這是 per-object/per-leg ordering，不是 mesh triangles 的逐三角形排序或 OIT。

native D3D11 需明確設定 blend state、depth-stencil state、rasterizer 與 draw order。透明面不寫 depth 的效果，不能以一般 opaque depth-write state 代替。native 已複製同一 yaw 判斷式，以每腿 index ranges 保留遠腿先、近腿後；每條腿再先使用 `D3D11_CULL_FRONT`（剔除 front faces，留下 back faces），再使用 `D3D11_CULL_BACK`（留下 front faces）各提交一次。兩個 state 使用 `FrontCounterClockwise=FALSE`，固定 D3D11 render-target winding convention。`stocking.hlsl` 的 `normal_light` 依 `dot(normal, view_direction)` 將法線轉向視線，因此兩 pass 共用同一 shader；alpha blending、LESS_EQUAL depth test、depth-write disabled 均維持不變。每條腿的兩個 pass 連續提交後才畫下一腿，對應 Three.js `renderObject()` 的 BackSide pass 再 FrontSide pass。這只補齊 per-leg object order 與 per-object two-sided passes，不是 per-triangle sorting 或 OIT；透明重疊結果仍須在 D3D11 runtime 逐 yaw/pitch 驗證。

## 5. Stocking drag 的輸入與物理狀態

### 5.1 Picking 與 mapping

原始頁面將 pointer client coordinates 轉成 normalized device coordinates，再由 camera raycast scene meshes。最近的可抓 hit 必須是有效 stocking surface；若前方 hit 是 skin／briefs，不能穿透它去抓後方絲襪。hit triangle 透過 barycentric weights 轉成 surface anchor，再建立 drag patch。

一般 leg patch 的影響區域以環向 model-space 距離與垂直距離形成橢圓支撐範圍。令正規化距離為 $`d_i`$，只納入 $`d_i<1`$ 的 nodes，位置權重：

$$
w_i=(1-d_i)^{2.35}.
$$

load weight 使用較緩的 exponent 1.35。rise patch 則沿 stitch adjacency graph 搜尋代表點，並限制在相同 normalized spatial support 內。普通 patch 以 chart vertices／quads 為主，rise patch 以 sewn representatives 為主，兩者不是同一種拓樸。

### 5.2 Camera-facing drag plane

拖曳不是直接改 UV，也不是沿皮膚 normal 拉動。初始 hit point 定義 camera-facing plane；pointer ray 與此 plane 相交，交點相對初始 anchor 的位移形成 world-space delta，再轉為 body local space。這使拖曳方向與視角一致。

為避免 pointer 深度漂移，plane normal 必須固定於 drag 開始時的 camera orientation；若每次 pointermove 都重建 plane，camera 或 pointer 的細微變化會改變 anchor mapping。

### 5.3 Spring、damping 與鄰接耦合

HTML 普通 patch 對每個 node 計算 target spring 與四鄰接 coupling。令 $`d_i`$ 為相對 rest displacement、$`f`$ 為 target displacement、$`w_i`$ 為 patch weight、$`N(i)`$ 為有效鄰接集合：

$$
F_i=k(w_i f-d_i)+c\sum_{j\in N(i)}(d_j-d_i).
$$

velocity update：

$$
v_i^{n+1}=\left(v_i^n+F_i\Delta t\right)e^{-\gamma\Delta t}
$$

position update：

$$
p_i^{n+1}=p_i^n+v_i^{n+1}\Delta t.
$$

k`$、# SILK 參考：silk.html 的執行語意、數學模型與 native 實作映射

查核日期：2026-12-15  
基準 branch：native-d3d11-foundation  
本次工作開始時 HEAD：505845fc0300279368707f86b781346e90d1b18a  
本次 native 實作對照 commit：e4c33656ac82c122c46cdc68dca646d7c2f1e8d0  
silk.html blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec

## 1. 證據範圍與判斷原則

本文件以指定 branch 的 silk.html 作為行為基準，並以同一 branch 的 C／HLSL 原始碼核對 native 實作映射。原始頁面自製程式碼位於 Three.js r174 bundle 之後；bundle 是第三方引擎，不把其內部實作誤稱為 silk 的演算法。

原始頁面自製程式的責任分為：

1. **CPU 建模**：建立 profile、body／leg／stocking／briefs／skirt 幾何、triangle topology、UV、stitch graph、碰撞資料及 procedural texture。
2. **CPU 動態更新**：處理 ray picking、grab patch、絲襪彈簧／阻尼、碰撞、短裙 Verlet／PBD、頂點法線及 render mesh 更新。
3. **GPU 顯示**：執行 skin／stocking／briefs／skirt shader、透明混合、depth test、texture sampling 及 yarn shadow render pass。
4. **互動控制**：把滑鼠／觸控／鍵盤輸入轉換成 camera 或 garment state；UI 本身不是幾何或物理模型。

這是原始程式的實際分工，不表示 CPU solver 是唯一正確選擇。native 專案可把計算搬到 GPU，但必須保留輸入、狀態轉移、約束順序、碰撞條件及輸出幾何的可觀察效果；僅有「同樣使用 spring」或「同樣有 collision」不足以證明等價。

### 1.1 本專案範圍優先於 HTML 功能清單

本專案要求固定採用墨黑 120D、原始預設彈性、原始預設短裙樣式；不提供材質／設置選單，不移植手模型，不做 tear、hole、undo、repair、梯度破損或修補，不播放背景音樂。這些是 native 專案的明確範圍限制，不是對 HTML 原始行為的描述。

原始 HTML 的初始絲襪 denier 是 20、elastic 是 65，並可由 UI 改變；本專案的 120D 是明確目標設定，不能把 HTML 初始 20D 誤認為本專案目標。原始頁面的背景音樂與 cloth sound effects 是不同子系統；去除背景音樂不代表必須移植或刪除音效系統。clothSound 的 drag／contact cue 與 playMusic 的背景音樂播放路徑應分別處理；tear 專用 rip cue 隨 tear 功能一併排除。

相機操作亦有明確差異：原始 HTML 以右鍵進行 orbit；本專案要求按住右鍵時，沿 camera 水平／垂直方向平移視角。native 應保留可自由旋轉的 yaw／pitch，並依本專案規格實作右鍵 pan，而不是照搬 HTML 的右鍵 orbit。

## 2. 載入、初始化與幾何依賴

### 2.1 原始頁面啟動順序

原始頁面先建立 Three.js scene、orthographic camera、WebGL renderer、body group、共同 uniforms 與 procedural textile textures，再建立 profile／曲面函式及服裝幾何。依賴順序如下：

1. renderer、scene、camera、共同 shader source 與 texture。
2. profile、torso、pelvis、thigh 等 rest-surface 函式。
3. 兩腿 skin／stocking mesh 與 rise stitch topology。
4. yoke、pelvic saddle、briefs。
5. 從 briefs 與 stockings 建立 skirt collision hull。
6. skirt、pile shell、hem facing、waistband。
7. 建立 skirt simulation、初始化 constraints，並在重力下預模擬 208 個 1/90 秒步長。
8. 建立輔助 shadow resources 與互動控制，最後啟動 animation loop。

skirt collision hull 需要已建立的 briefs／stocking surface；skirt simulation 又需要 skirt render geometry 與 hull。這是資料相依，不是可任意調換的初始化清單。

### 2.2 Profile 與 Hermite interpolation

原始頁面以離散 landmark 表示腿部 profile、torso section、fold、leg opening 等曲線。對嚴格遞增節點 $`x_i`$、$`y_i`$，相鄰 secant slope：

$$
a_i=\frac{y_i-y_{i-1}}{x_i-x_{i-1}},\qquad
b_i=\frac{y_{i+1}-y_i}{x_{i+1}-x_i}.
$$

若 $`a_ib_i\leq0`$，內部 tangent 設為零；否則使用 weighted harmonic mean。令 $`h_0=x_i-x_{i-1}`$、$`h_1=x_{i+1}-x_i`$、$`w_0=2h_1+h_0`$、$`w_1=h_1+2h_0`$：

$$
m_i=\frac{w_0+w_1}{w_0/a_i+w_1/b_i}.
$$

在區間 $`i`$，令 $`h=x_{i+1}-x_i`$、$`t=clamp((x-x_i)/h,0,1)`$，cubic Hermite interpolation：

$$
\begin{aligned}
f(x)={}&(2t^3-3t^2+1)y_i+(t^3-2t^2+t)hm_i\\
&+(-2t^3+3t^2)y_{i+1}+(t^3-t^2)hm_{i+1}.
\end{aligned}
$$

端點 tangent 使用相鄰單側 secant；超出節點範圍時 clamp 到端點，不作外插。此法提供連續輪廓插值並抑制部分局部 overshoot；不能據此宣稱任意資料集都具有全域 monotonicity、最小曲率或真實解剖精度。

native **silk_geometry_sample_curve()** 以相同 harmonic-slope 原理直接計算當前區間 tangent，避免預先保存 slope table。兩者在有效、嚴格遞增 landmark 上的數學目標一致；實際浮點結果仍可能因計算順序與精度不同而略有差異。

### 2.3 Smoothstep、Gaussian 與網格法線

當 $`b>a`$，cubic smoothstep 定義為：

$$
t=clamp\left(\frac{x-a}{b-a},0,1\right),\qquad S(a,b,x)=t^2(3-2t).
$$

其兩端一階導數為零，適合混合曲面、限制區域影響或淡化材質細節。呼叫端必須確保 $`b-a`$ 非零。局部形狀使用 Gaussian 權重：

$$
G(x;c,w)=\exp\left(-\left(\frac{x-c}{w}\right)^2\right),\qquad w>0.
$$

腿部 grid 使用 $`U=128`$、$`V=140`$。每個 vertex 由 $`u=i/U`$、$`v=j/V`$ 取樣曲面；每個 quad 以固定對角線分成 triangles，索引為 $`(a,a+1,b+1)`$ 與 $`(a,b+1,b)`$，其中 $`a=j(U+1)+i`$、$`b=a+U+1`$。特定 medial saddle cells 不建立，避免與共同 saddle surface 重疊。

triangle 的未正規化 face normal：

$$
n_f=(p_1-p_0)\times(p_2-p_0).
$$

vertex normal 是 incident face normals 的總和再正規化。這是 area-weighted normal（cross-product 長度等於平行四邊形面積），不是對各 face unit normal 做等權平均。週期 UV seam 的兩端 normal 相加後共用，但 vertex position 與 UV chart 不合併。同一物理位置可因 UV chart 不同而有多個 render vertices；若物理更新只改其中一份，rise seam 便會裂開。

對非退化 triangle，hit point 的 barycentric representation：

$$
p=\lambda_0p_0+\lambda_1p_1+\lambda_2p_2,\quad
\lambda_0+\lambda_1+\lambda_2=1,\quad \lambda_i\geq0.
$$

$`\lambda_i`$ 是 barycentric weights，可將 hit point 映射至來源 surface 或 simulation nodes。若 triangle 退化，權重不再有唯一解；必須拒絕 mapping 或使用明確 fallback。

## 3. 身體、絲襪與 rise seam

腿部截面由 profile 半寬、前／後深度與 leg center 組成，再疊加 knee、tendon、calf、hamstring、thigh plane、inner-thigh、inguinal、posterior seat 等局部 Gaussian／smoothstep 形狀。pelvis 由 torso sections 與局部形狀場組合。這些位移在幾何建立時完成，不是 shader 顏色假象。

絲襪與 briefs 的 fit、collider radial profile 及 skirt hull 都依賴同一 rest surface。因此幾何改動若只更新可見 mesh，卻不更新碰撞或 attachment 基準資料，互動結果就會與畫面脫節。

每條腿各有一張 stocking UV chart。兩張 chart 在 rise 處的部分 vertices 具有相同 rest position，但不是同一個 vertex index。原始 HTML 以位置量化 key（各分量乘 10^5 後 round）建立 stitch representative，並為每個代表點保存 UV-chart copies、相鄰代表點 adjacency、incident faces（供 area-weighted normal reconstruction）。

rise patch 沿 adjacency graph 做 breadth-first traversal，並以代表點而不是每個 UV duplicate vertex 作物理節點。更新代表點後，所有 copies 必須同步位置；joined normals 則由相關 faces 的 cross-products 加總。這是縫合接縫的物理連續性與視覺法線連續性兩個獨立條件。

native **silk_stitch_build()** 將位置 hash、edge deduplication、adjacency ranges 與 face lists 預先建好。hash key 的量化精度是一項幾何判定容差；不能把量化相等當成數學上的精確位置相等。

原始頁面每個 stocking vertex 保存 rest position、rest wale direction、stretch 及 rise chart 座標。rest wale 是沿高度方向的 rest tangent；rise 區域混合到共同 chart 方向，避免跨接縫時紗線方向翻轉。native **SilkStockAttribute** 同樣保存 **rest_wale** 與 **rise_weave**，這些屬性必須與 rest geometry 參數化一致。

## 4. 材質貼圖與 120D 墨黑絲襪

### 4.1 Procedural texture

原始頁面以 Canvas 2D 在 CPU 產生 tile，再建立 CanvasTexture 並上傳 GPU。主要材質 tile 使用 RepeatWrapping；anisotropy 受硬體上限裁切。魚網、蕾絲、tartan、brushed wool 是不同的 procedural texture generation，不是每個 fragment 即時重新畫出圖案。

本專案只需保留墨黑絲襪與預設墨黑雙線百褶短裙所需的貼圖／材質資料。魚網、蕾絲、其他顏色、其他裙料及 UI swatches 均非必要。短裙 brushed-wool tile 為 512×512 texels，使用固定 seed 的 pseudo-random sequence，繪製 17,500 條 fibre strokes；最後 1,250 條採較長、較亮的 raised-fibre 分布。native **silk_wool_generate()** 保留相同 tile 尺寸、seed 與纖維數量等核心生成語意。

### 4.2 Denier、coverage 與 stretch retention

原始 stocking shader 先依 denier 建立 base coverage：

$$
b=0.246+0.0060d
$$

其中 $`d`$ 為 denier。再依表面與視線夾角補償斜視 coverage：

$$
\rho_0=1-(1-b)^{1/\max(0.20,|n\cdot v|^{0.71})}.
$$

這是畫面 coverage model，不是實際紗線密度的微觀物理定律。當 $`d=120`$ 時，$`b=0.966`$；120D 的高 coverage 由 shader 模型直接決定，並非單純把黑色 RGB 加深。

拉伸保留率：

$$
r(e)=\frac{1}{1+2.65\,clamp(e,0,5)}
$$

普通絲襪使用 thin-sheet coverage 轉換：

$$
\rho_s=1-(1-clamp(\tilde\rho,0.001,0.992))^{r(e)}.
$$

再加入 stretched-knit contribution：

$$
\rho_f=\rho_s+0.094K(1-r(e))\sqrt{r(e)}
$$

其中 $`K`$ 是 stretched-knit signal；最終 alpha 受 0…0.98 限制，並乘上 surviving-yarn integrity。patterned branch 使用另一個 yarn-coverage 模型，但本專案固定 plain black stocking，不需要 patterned material 分支。

native **stocking.hlsl** 將 denier 固定為 120，並保留相同 base coverage、view-angle compensation、retention 與 knit-detail attenuation 概念。要注意 stretch attribute 的定義：原始 HTML 以局部 area ratio、axial ratio 與 anchor load 組合；native vertex shader 以相鄰方向長度比的最大值形成 elongation。兩者不是相同數學量，不能只因都叫 stretch 就宣稱完全相同。應以 shader 實際使用的 $`e`$ 值及 coverage 輸出為比較對象。

### 4.3 Knit filtering 與 anisotropic reflection

絲襪 knit pattern 由週期 band、loop、slub、wale 等訊號組成。高頻細節使用 screen-space derivative：

$$
B(q)=\cos(2\pi q)\exp(-3.2\,fwidth(q)^2).
$$

fwidth(q) 近似 fragment 在螢幕 x、y 方向的變化總量；當週期頻率超過 pixel sampling 能力時，exponential term 降低細節強度，以減少 aliasing／moiré。這不是 mipmapping 的替代品，而是針對 procedural frequency 的 footprint attenuation。

各向異性 yarn reflection 使用 wale／course tangent frame。令 $`N`$ 為表面法線、$`V`$ 為視線方向、$`L`$ 為光線方向、$`H=normalize(L+V)`$；$`W`$ 是投影到切平面的 wale direction，$`T=W\times N`$。strip lobe：

$$
s=\left(\frac{H\cdot T}{w},\frac{H\cdot W}{\ell}\right),\qquad
R=\exp(-s\cdot s)S(-0.15,0.30,N\cdot L)S(0.16,0.70,N\cdot H).
$$

$`w`$ 與 $`\ell`$ 分別控制 course、wale 方向的 lobe width。這是沿紗線方向拉長的高光，不等同 isotropic Phong highlight。normal、wale 與 tangent frame 若未保持一致，高光會在 UV seam 或拉伸時跳動。

### 4.4 Transparency 與 draw order

原始 stockings 是 transparent、DoubleSide、depthWrite=false；兩腿依 camera angle 調整 renderOrder。`createLeg(-1)` 建立 side=-1（`legs[0]`），`createLeg(1)` 建立 side=+1（`legs[1]`）。`positionCamera()` 以 `rightIsNear = 0.78 sin(yaw) + 0.10 cos(yaw) > 0` 判斷：條件成立時 side=-1 的 `renderOrder=1`、side=+1 的 `renderOrder=2`；否則交換。Three.js transparent list 按 `renderOrder` 升序，因此較遠腿先畫、較近腿後畫。這是 per-object/per-leg ordering，不是 mesh triangles 的逐三角形排序或 OIT。

native D3D11 需明確設定 blend state、depth-stencil state、rasterizer 與 draw order。透明面不寫 depth 的效果，不能以一般 opaque depth-write state 代替。native 已複製同一 yaw 判斷式，以每腿 index ranges 保留遠腿先、近腿後；每條腿再先使用 `D3D11_CULL_FRONT`（剔除 front faces，留下 back faces），再使用 `D3D11_CULL_BACK`（留下 front faces）各提交一次。兩個 state 使用 `FrontCounterClockwise=FALSE`，固定 D3D11 render-target winding convention。`stocking.hlsl` 的 `normal_light` 依 `dot(normal, view_direction)` 將法線轉向視線，因此兩 pass 共用同一 shader；alpha blending、LESS_EQUAL depth test、depth-write disabled 均維持不變。每條腿的兩個 pass 連續提交後才畫下一腿，對應 Three.js `renderObject()` 的 BackSide pass 再 FrontSide pass。這只補齊 per-leg object order 與 per-object two-sided passes，不是 per-triangle sorting 或 OIT；透明重疊結果仍須在 D3D11 runtime 逐 yaw/pitch 驗證。

## 5. Stocking drag 的輸入與物理狀態

### 5.1 Picking 與 mapping

原始頁面將 pointer client coordinates 轉成 normalized device coordinates，再由 camera raycast scene meshes。最近的可抓 hit 必須是有效 stocking surface；若前方 hit 是 skin／briefs，不能穿透它去抓後方絲襪。hit triangle 透過 barycentric weights 轉成 surface anchor，再建立 drag patch。

一般 leg patch 的影響區域以環向 model-space 距離與垂直距離形成橢圓支撐範圍。令正規化距離為 $`d_i`$，只納入 $`d_i<1`$ 的 nodes，位置權重：

$$
w_i=(1-d_i)^{2.35}.
$$

load weight 使用較緩的 exponent 1.35。rise patch 則沿 stitch adjacency graph 搜尋代表點，並限制在相同 normalized spatial support 內。普通 patch 以 chart vertices／quads 為主，rise patch 以 sewn representatives 為主，兩者不是同一種拓樸。

### 5.2 Camera-facing drag plane

拖曳不是直接改 UV，也不是沿皮膚 normal 拉動。初始 hit point 定義 camera-facing plane；pointer ray 與此 plane 相交，交點相對初始 anchor 的位移形成 world-space delta，再轉為 body local space。這使拖曳方向與視角一致。

為避免 pointer 深度漂移，plane normal 必須固定於 drag 開始時的 camera orientation；若每次 pointermove 都重建 plane，camera 或 pointer 的細微變化會改變 anchor mapping。

### 5.3 Spring、damping 與鄰接耦合

HTML 普通 patch 對每個 node 計算 target spring 與四鄰接 coupling。令 $`d_i`$ 為相對 rest displacement、$`f`$ 為 target displacement、$`w_i`$ 為 patch weight、$`N(i)`$ 為有效鄰接集合：

$$
F_i=k(w_i f-d_i)+c\sum_{j\in N(i)}(d_j-d_i).
$$

velocity update：

$$
v_i^{n+1}=\left(v_i^n+F_i\Delta t\right)e^{-\gamma\Delta t}
$$

position update：

$$
p_i^{n+1}=p_i^n+v_i^{n+1}\Delta t.
$$

c`$、# SILK 參考：silk.html 的執行語意、數學模型與 native 實作映射

查核日期：2026-12-15  
基準 branch：native-d3d11-foundation  
本次工作開始時 HEAD：505845fc0300279368707f86b781346e90d1b18a  
本次 native 實作對照 commit：e4c33656ac82c122c46cdc68dca646d7c2f1e8d0  
silk.html blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec

## 1. 證據範圍與判斷原則

本文件以指定 branch 的 silk.html 作為行為基準，並以同一 branch 的 C／HLSL 原始碼核對 native 實作映射。原始頁面自製程式碼位於 Three.js r174 bundle 之後；bundle 是第三方引擎，不把其內部實作誤稱為 silk 的演算法。

原始頁面自製程式的責任分為：

1. **CPU 建模**：建立 profile、body／leg／stocking／briefs／skirt 幾何、triangle topology、UV、stitch graph、碰撞資料及 procedural texture。
2. **CPU 動態更新**：處理 ray picking、grab patch、絲襪彈簧／阻尼、碰撞、短裙 Verlet／PBD、頂點法線及 render mesh 更新。
3. **GPU 顯示**：執行 skin／stocking／briefs／skirt shader、透明混合、depth test、texture sampling 及 yarn shadow render pass。
4. **互動控制**：把滑鼠／觸控／鍵盤輸入轉換成 camera 或 garment state；UI 本身不是幾何或物理模型。

這是原始程式的實際分工，不表示 CPU solver 是唯一正確選擇。native 專案可把計算搬到 GPU，但必須保留輸入、狀態轉移、約束順序、碰撞條件及輸出幾何的可觀察效果；僅有「同樣使用 spring」或「同樣有 collision」不足以證明等價。

### 1.1 本專案範圍優先於 HTML 功能清單

本專案要求固定採用墨黑 120D、原始預設彈性、原始預設短裙樣式；不提供材質／設置選單，不移植手模型，不做 tear、hole、undo、repair、梯度破損或修補，不播放背景音樂。這些是 native 專案的明確範圍限制，不是對 HTML 原始行為的描述。

原始 HTML 的初始絲襪 denier 是 20、elastic 是 65，並可由 UI 改變；本專案的 120D 是明確目標設定，不能把 HTML 初始 20D 誤認為本專案目標。原始頁面的背景音樂與 cloth sound effects 是不同子系統；去除背景音樂不代表必須移植或刪除音效系統。clothSound 的 drag／contact cue 與 playMusic 的背景音樂播放路徑應分別處理；tear 專用 rip cue 隨 tear 功能一併排除。

相機操作亦有明確差異：原始 HTML 以右鍵進行 orbit；本專案要求按住右鍵時，沿 camera 水平／垂直方向平移視角。native 應保留可自由旋轉的 yaw／pitch，並依本專案規格實作右鍵 pan，而不是照搬 HTML 的右鍵 orbit。

## 2. 載入、初始化與幾何依賴

### 2.1 原始頁面啟動順序

原始頁面先建立 Three.js scene、orthographic camera、WebGL renderer、body group、共同 uniforms 與 procedural textile textures，再建立 profile／曲面函式及服裝幾何。依賴順序如下：

1. renderer、scene、camera、共同 shader source 與 texture。
2. profile、torso、pelvis、thigh 等 rest-surface 函式。
3. 兩腿 skin／stocking mesh 與 rise stitch topology。
4. yoke、pelvic saddle、briefs。
5. 從 briefs 與 stockings 建立 skirt collision hull。
6. skirt、pile shell、hem facing、waistband。
7. 建立 skirt simulation、初始化 constraints，並在重力下預模擬 208 個 1/90 秒步長。
8. 建立輔助 shadow resources 與互動控制，最後啟動 animation loop。

skirt collision hull 需要已建立的 briefs／stocking surface；skirt simulation 又需要 skirt render geometry 與 hull。這是資料相依，不是可任意調換的初始化清單。

### 2.2 Profile 與 Hermite interpolation

原始頁面以離散 landmark 表示腿部 profile、torso section、fold、leg opening 等曲線。對嚴格遞增節點 $`x_i`$、$`y_i`$，相鄰 secant slope：

$$
a_i=\frac{y_i-y_{i-1}}{x_i-x_{i-1}},\qquad
b_i=\frac{y_{i+1}-y_i}{x_{i+1}-x_i}.
$$

若 $`a_ib_i\leq0`$，內部 tangent 設為零；否則使用 weighted harmonic mean。令 $`h_0=x_i-x_{i-1}`$、$`h_1=x_{i+1}-x_i`$、$`w_0=2h_1+h_0`$、$`w_1=h_1+2h_0`$：

$$
m_i=\frac{w_0+w_1}{w_0/a_i+w_1/b_i}.
$$

在區間 $`i`$，令 $`h=x_{i+1}-x_i`$、$`t=clamp((x-x_i)/h,0,1)`$，cubic Hermite interpolation：

$$
\begin{aligned}
f(x)={}&(2t^3-3t^2+1)y_i+(t^3-2t^2+t)hm_i\\
&+(-2t^3+3t^2)y_{i+1}+(t^3-t^2)hm_{i+1}.
\end{aligned}
$$

端點 tangent 使用相鄰單側 secant；超出節點範圍時 clamp 到端點，不作外插。此法提供連續輪廓插值並抑制部分局部 overshoot；不能據此宣稱任意資料集都具有全域 monotonicity、最小曲率或真實解剖精度。

native **silk_geometry_sample_curve()** 以相同 harmonic-slope 原理直接計算當前區間 tangent，避免預先保存 slope table。兩者在有效、嚴格遞增 landmark 上的數學目標一致；實際浮點結果仍可能因計算順序與精度不同而略有差異。

### 2.3 Smoothstep、Gaussian 與網格法線

當 $`b>a`$，cubic smoothstep 定義為：

$$
t=clamp\left(\frac{x-a}{b-a},0,1\right),\qquad S(a,b,x)=t^2(3-2t).
$$

其兩端一階導數為零，適合混合曲面、限制區域影響或淡化材質細節。呼叫端必須確保 $`b-a`$ 非零。局部形狀使用 Gaussian 權重：

$$
G(x;c,w)=\exp\left(-\left(\frac{x-c}{w}\right)^2\right),\qquad w>0.
$$

腿部 grid 使用 $`U=128`$、$`V=140`$。每個 vertex 由 $`u=i/U`$、$`v=j/V`$ 取樣曲面；每個 quad 以固定對角線分成 triangles，索引為 $`(a,a+1,b+1)`$ 與 $`(a,b+1,b)`$，其中 $`a=j(U+1)+i`$、$`b=a+U+1`$。特定 medial saddle cells 不建立，避免與共同 saddle surface 重疊。

triangle 的未正規化 face normal：

$$
n_f=(p_1-p_0)\times(p_2-p_0).
$$

vertex normal 是 incident face normals 的總和再正規化。這是 area-weighted normal（cross-product 長度等於平行四邊形面積），不是對各 face unit normal 做等權平均。週期 UV seam 的兩端 normal 相加後共用，但 vertex position 與 UV chart 不合併。同一物理位置可因 UV chart 不同而有多個 render vertices；若物理更新只改其中一份，rise seam 便會裂開。

對非退化 triangle，hit point 的 barycentric representation：

$$
p=\lambda_0p_0+\lambda_1p_1+\lambda_2p_2,\quad
\lambda_0+\lambda_1+\lambda_2=1,\quad \lambda_i\geq0.
$$

$`\lambda_i`$ 是 barycentric weights，可將 hit point 映射至來源 surface 或 simulation nodes。若 triangle 退化，權重不再有唯一解；必須拒絕 mapping 或使用明確 fallback。

## 3. 身體、絲襪與 rise seam

腿部截面由 profile 半寬、前／後深度與 leg center 組成，再疊加 knee、tendon、calf、hamstring、thigh plane、inner-thigh、inguinal、posterior seat 等局部 Gaussian／smoothstep 形狀。pelvis 由 torso sections 與局部形狀場組合。這些位移在幾何建立時完成，不是 shader 顏色假象。

絲襪與 briefs 的 fit、collider radial profile 及 skirt hull 都依賴同一 rest surface。因此幾何改動若只更新可見 mesh，卻不更新碰撞或 attachment 基準資料，互動結果就會與畫面脫節。

每條腿各有一張 stocking UV chart。兩張 chart 在 rise 處的部分 vertices 具有相同 rest position，但不是同一個 vertex index。原始 HTML 以位置量化 key（各分量乘 10^5 後 round）建立 stitch representative，並為每個代表點保存 UV-chart copies、相鄰代表點 adjacency、incident faces（供 area-weighted normal reconstruction）。

rise patch 沿 adjacency graph 做 breadth-first traversal，並以代表點而不是每個 UV duplicate vertex 作物理節點。更新代表點後，所有 copies 必須同步位置；joined normals 則由相關 faces 的 cross-products 加總。這是縫合接縫的物理連續性與視覺法線連續性兩個獨立條件。

native **silk_stitch_build()** 將位置 hash、edge deduplication、adjacency ranges 與 face lists 預先建好。hash key 的量化精度是一項幾何判定容差；不能把量化相等當成數學上的精確位置相等。

原始頁面每個 stocking vertex 保存 rest position、rest wale direction、stretch 及 rise chart 座標。rest wale 是沿高度方向的 rest tangent；rise 區域混合到共同 chart 方向，避免跨接縫時紗線方向翻轉。native **SilkStockAttribute** 同樣保存 **rest_wale** 與 **rise_weave**，這些屬性必須與 rest geometry 參數化一致。

## 4. 材質貼圖與 120D 墨黑絲襪

### 4.1 Procedural texture

原始頁面以 Canvas 2D 在 CPU 產生 tile，再建立 CanvasTexture 並上傳 GPU。主要材質 tile 使用 RepeatWrapping；anisotropy 受硬體上限裁切。魚網、蕾絲、tartan、brushed wool 是不同的 procedural texture generation，不是每個 fragment 即時重新畫出圖案。

本專案只需保留墨黑絲襪與預設墨黑雙線百褶短裙所需的貼圖／材質資料。魚網、蕾絲、其他顏色、其他裙料及 UI swatches 均非必要。短裙 brushed-wool tile 為 512×512 texels，使用固定 seed 的 pseudo-random sequence，繪製 17,500 條 fibre strokes；最後 1,250 條採較長、較亮的 raised-fibre 分布。native **silk_wool_generate()** 保留相同 tile 尺寸、seed 與纖維數量等核心生成語意。

### 4.2 Denier、coverage 與 stretch retention

原始 stocking shader 先依 denier 建立 base coverage：

$$
b=0.246+0.0060d
$$

其中 $`d`$ 為 denier。再依表面與視線夾角補償斜視 coverage：

$$
\rho_0=1-(1-b)^{1/\max(0.20,|n\cdot v|^{0.71})}.
$$

這是畫面 coverage model，不是實際紗線密度的微觀物理定律。當 $`d=120`$ 時，$`b=0.966`$；120D 的高 coverage 由 shader 模型直接決定，並非單純把黑色 RGB 加深。

拉伸保留率：

$$
r(e)=\frac{1}{1+2.65\,clamp(e,0,5)}
$$

普通絲襪使用 thin-sheet coverage 轉換：

$$
\rho_s=1-(1-clamp(\tilde\rho,0.001,0.992))^{r(e)}.
$$

再加入 stretched-knit contribution：

$$
\rho_f=\rho_s+0.094K(1-r(e))\sqrt{r(e)}
$$

其中 $`K`$ 是 stretched-knit signal；最終 alpha 受 0…0.98 限制，並乘上 surviving-yarn integrity。patterned branch 使用另一個 yarn-coverage 模型，但本專案固定 plain black stocking，不需要 patterned material 分支。

native **stocking.hlsl** 將 denier 固定為 120，並保留相同 base coverage、view-angle compensation、retention 與 knit-detail attenuation 概念。要注意 stretch attribute 的定義：原始 HTML 以局部 area ratio、axial ratio 與 anchor load 組合；native vertex shader 以相鄰方向長度比的最大值形成 elongation。兩者不是相同數學量，不能只因都叫 stretch 就宣稱完全相同。應以 shader 實際使用的 $`e`$ 值及 coverage 輸出為比較對象。

### 4.3 Knit filtering 與 anisotropic reflection

絲襪 knit pattern 由週期 band、loop、slub、wale 等訊號組成。高頻細節使用 screen-space derivative：

$$
B(q)=\cos(2\pi q)\exp(-3.2\,fwidth(q)^2).
$$

fwidth(q) 近似 fragment 在螢幕 x、y 方向的變化總量；當週期頻率超過 pixel sampling 能力時，exponential term 降低細節強度，以減少 aliasing／moiré。這不是 mipmapping 的替代品，而是針對 procedural frequency 的 footprint attenuation。

各向異性 yarn reflection 使用 wale／course tangent frame。令 $`N`$ 為表面法線、$`V`$ 為視線方向、$`L`$ 為光線方向、$`H=normalize(L+V)`$；$`W`$ 是投影到切平面的 wale direction，$`T=W\times N`$。strip lobe：

$$
s=\left(\frac{H\cdot T}{w},\frac{H\cdot W}{\ell}\right),\qquad
R=\exp(-s\cdot s)S(-0.15,0.30,N\cdot L)S(0.16,0.70,N\cdot H).
$$

$`w`$ 與 $`\ell`$ 分別控制 course、wale 方向的 lobe width。這是沿紗線方向拉長的高光，不等同 isotropic Phong highlight。normal、wale 與 tangent frame 若未保持一致，高光會在 UV seam 或拉伸時跳動。

### 4.4 Transparency 與 draw order

原始 stockings 是 transparent、DoubleSide、depthWrite=false；兩腿依 camera angle 調整 renderOrder。`createLeg(-1)` 建立 side=-1（`legs[0]`），`createLeg(1)` 建立 side=+1（`legs[1]`）。`positionCamera()` 以 `rightIsNear = 0.78 sin(yaw) + 0.10 cos(yaw) > 0` 判斷：條件成立時 side=-1 的 `renderOrder=1`、side=+1 的 `renderOrder=2`；否則交換。Three.js transparent list 按 `renderOrder` 升序，因此較遠腿先畫、較近腿後畫。這是 per-object/per-leg ordering，不是 mesh triangles 的逐三角形排序或 OIT。

native D3D11 需明確設定 blend state、depth-stencil state、rasterizer 與 draw order。透明面不寫 depth 的效果，不能以一般 opaque depth-write state 代替。native 已複製同一 yaw 判斷式，以每腿 index ranges 保留遠腿先、近腿後；每條腿再先使用 `D3D11_CULL_FRONT`（剔除 front faces，留下 back faces），再使用 `D3D11_CULL_BACK`（留下 front faces）各提交一次。兩個 state 使用 `FrontCounterClockwise=FALSE`，固定 D3D11 render-target winding convention。`stocking.hlsl` 的 `normal_light` 依 `dot(normal, view_direction)` 將法線轉向視線，因此兩 pass 共用同一 shader；alpha blending、LESS_EQUAL depth test、depth-write disabled 均維持不變。每條腿的兩個 pass 連續提交後才畫下一腿，對應 Three.js `renderObject()` 的 BackSide pass 再 FrontSide pass。這只補齊 per-leg object order 與 per-object two-sided passes，不是 per-triangle sorting 或 OIT；透明重疊結果仍須在 D3D11 runtime 逐 yaw/pitch 驗證。

## 5. Stocking drag 的輸入與物理狀態

### 5.1 Picking 與 mapping

原始頁面將 pointer client coordinates 轉成 normalized device coordinates，再由 camera raycast scene meshes。最近的可抓 hit 必須是有效 stocking surface；若前方 hit 是 skin／briefs，不能穿透它去抓後方絲襪。hit triangle 透過 barycentric weights 轉成 surface anchor，再建立 drag patch。

一般 leg patch 的影響區域以環向 model-space 距離與垂直距離形成橢圓支撐範圍。令正規化距離為 $`d_i`$，只納入 $`d_i<1`$ 的 nodes，位置權重：

$$
w_i=(1-d_i)^{2.35}.
$$

load weight 使用較緩的 exponent 1.35。rise patch 則沿 stitch adjacency graph 搜尋代表點，並限制在相同 normalized spatial support 內。普通 patch 以 chart vertices／quads 為主，rise patch 以 sewn representatives 為主，兩者不是同一種拓樸。

### 5.2 Camera-facing drag plane

拖曳不是直接改 UV，也不是沿皮膚 normal 拉動。初始 hit point 定義 camera-facing plane；pointer ray 與此 plane 相交，交點相對初始 anchor 的位移形成 world-space delta，再轉為 body local space。這使拖曳方向與視角一致。

為避免 pointer 深度漂移，plane normal 必須固定於 drag 開始時的 camera orientation；若每次 pointermove 都重建 plane，camera 或 pointer 的細微變化會改變 anchor mapping。

### 5.3 Spring、damping 與鄰接耦合

HTML 普通 patch 對每個 node 計算 target spring 與四鄰接 coupling。令 $`d_i`$ 為相對 rest displacement、$`f`$ 為 target displacement、$`w_i`$ 為 patch weight、$`N(i)`$ 為有效鄰接集合：

$$
F_i=k(w_i f-d_i)+c\sum_{j\in N(i)}(d_j-d_i).
$$

velocity update：

$$
v_i^{n+1}=\left(v_i^n+F_i\Delta t\right)e^{-\gamma\Delta t}
$$

position update：

$$
p_i^{n+1}=p_i^n+v_i^{n+1}\Delta t.
$$

\gamma`$ 及 patch weights 共同決定反應；不能只調整 stiffness 就視為保持原有手感。rise patch 另把 target 分解為 normal load 與 tangential shear，依 lift 計算 slide，再組合 normal／outward component；此分支是 sewn rise 的特定接觸語意。

Native 普通 leg patch 的 release damping 已改為 `# SILK 參考：silk.html 的執行語意、數學模型與 native 實作映射

查核日期：2026-12-15  
基準 branch：native-d3d11-foundation  
本次工作開始時 HEAD：505845fc0300279368707f86b781346e90d1b18a  
本次 native 實作對照 commit：e4c33656ac82c122c46cdc68dca646d7c2f1e8d0  
silk.html blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec

## 1. 證據範圍與判斷原則

本文件以指定 branch 的 silk.html 作為行為基準，並以同一 branch 的 C／HLSL 原始碼核對 native 實作映射。原始頁面自製程式碼位於 Three.js r174 bundle 之後；bundle 是第三方引擎，不把其內部實作誤稱為 silk 的演算法。

原始頁面自製程式的責任分為：

1. **CPU 建模**：建立 profile、body／leg／stocking／briefs／skirt 幾何、triangle topology、UV、stitch graph、碰撞資料及 procedural texture。
2. **CPU 動態更新**：處理 ray picking、grab patch、絲襪彈簧／阻尼、碰撞、短裙 Verlet／PBD、頂點法線及 render mesh 更新。
3. **GPU 顯示**：執行 skin／stocking／briefs／skirt shader、透明混合、depth test、texture sampling 及 yarn shadow render pass。
4. **互動控制**：把滑鼠／觸控／鍵盤輸入轉換成 camera 或 garment state；UI 本身不是幾何或物理模型。

這是原始程式的實際分工，不表示 CPU solver 是唯一正確選擇。native 專案可把計算搬到 GPU，但必須保留輸入、狀態轉移、約束順序、碰撞條件及輸出幾何的可觀察效果；僅有「同樣使用 spring」或「同樣有 collision」不足以證明等價。

### 1.1 本專案範圍優先於 HTML 功能清單

本專案要求固定採用墨黑 120D、原始預設彈性、原始預設短裙樣式；不提供材質／設置選單，不移植手模型，不做 tear、hole、undo、repair、梯度破損或修補，不播放背景音樂。這些是 native 專案的明確範圍限制，不是對 HTML 原始行為的描述。

原始 HTML 的初始絲襪 denier 是 20、elastic 是 65，並可由 UI 改變；本專案的 120D 是明確目標設定，不能把 HTML 初始 20D 誤認為本專案目標。原始頁面的背景音樂與 cloth sound effects 是不同子系統；去除背景音樂不代表必須移植或刪除音效系統。clothSound 的 drag／contact cue 與 playMusic 的背景音樂播放路徑應分別處理；tear 專用 rip cue 隨 tear 功能一併排除。

相機操作亦有明確差異：原始 HTML 以右鍵進行 orbit；本專案要求按住右鍵時，沿 camera 水平／垂直方向平移視角。native 應保留可自由旋轉的 yaw／pitch，並依本專案規格實作右鍵 pan，而不是照搬 HTML 的右鍵 orbit。

## 2. 載入、初始化與幾何依賴

### 2.1 原始頁面啟動順序

原始頁面先建立 Three.js scene、orthographic camera、WebGL renderer、body group、共同 uniforms 與 procedural textile textures，再建立 profile／曲面函式及服裝幾何。依賴順序如下：

1. renderer、scene、camera、共同 shader source 與 texture。
2. profile、torso、pelvis、thigh 等 rest-surface 函式。
3. 兩腿 skin／stocking mesh 與 rise stitch topology。
4. yoke、pelvic saddle、briefs。
5. 從 briefs 與 stockings 建立 skirt collision hull。
6. skirt、pile shell、hem facing、waistband。
7. 建立 skirt simulation、初始化 constraints，並在重力下預模擬 208 個 1/90 秒步長。
8. 建立輔助 shadow resources 與互動控制，最後啟動 animation loop。

skirt collision hull 需要已建立的 briefs／stocking surface；skirt simulation 又需要 skirt render geometry 與 hull。這是資料相依，不是可任意調換的初始化清單。

### 2.2 Profile 與 Hermite interpolation

原始頁面以離散 landmark 表示腿部 profile、torso section、fold、leg opening 等曲線。對嚴格遞增節點 $`x_i`$、$`y_i`$，相鄰 secant slope：

$$
a_i=\frac{y_i-y_{i-1}}{x_i-x_{i-1}},\qquad
b_i=\frac{y_{i+1}-y_i}{x_{i+1}-x_i}.
$$

若 $`a_ib_i\leq0`$，內部 tangent 設為零；否則使用 weighted harmonic mean。令 $`h_0=x_i-x_{i-1}`$、$`h_1=x_{i+1}-x_i`$、$`w_0=2h_1+h_0`$、$`w_1=h_1+2h_0`$：

$$
m_i=\frac{w_0+w_1}{w_0/a_i+w_1/b_i}.
$$

在區間 $`i`$，令 $`h=x_{i+1}-x_i`$、$`t=clamp((x-x_i)/h,0,1)`$，cubic Hermite interpolation：

$$
\begin{aligned}
f(x)={}&(2t^3-3t^2+1)y_i+(t^3-2t^2+t)hm_i\\
&+(-2t^3+3t^2)y_{i+1}+(t^3-t^2)hm_{i+1}.
\end{aligned}
$$

端點 tangent 使用相鄰單側 secant；超出節點範圍時 clamp 到端點，不作外插。此法提供連續輪廓插值並抑制部分局部 overshoot；不能據此宣稱任意資料集都具有全域 monotonicity、最小曲率或真實解剖精度。

native **silk_geometry_sample_curve()** 以相同 harmonic-slope 原理直接計算當前區間 tangent，避免預先保存 slope table。兩者在有效、嚴格遞增 landmark 上的數學目標一致；實際浮點結果仍可能因計算順序與精度不同而略有差異。

### 2.3 Smoothstep、Gaussian 與網格法線

當 $`b>a`$，cubic smoothstep 定義為：

$$
t=clamp\left(\frac{x-a}{b-a},0,1\right),\qquad S(a,b,x)=t^2(3-2t).
$$

其兩端一階導數為零，適合混合曲面、限制區域影響或淡化材質細節。呼叫端必須確保 $`b-a`$ 非零。局部形狀使用 Gaussian 權重：

$$
G(x;c,w)=\exp\left(-\left(\frac{x-c}{w}\right)^2\right),\qquad w>0.
$$

腿部 grid 使用 $`U=128`$、$`V=140`$。每個 vertex 由 $`u=i/U`$、$`v=j/V`$ 取樣曲面；每個 quad 以固定對角線分成 triangles，索引為 $`(a,a+1,b+1)`$ 與 $`(a,b+1,b)`$，其中 $`a=j(U+1)+i`$、$`b=a+U+1`$。特定 medial saddle cells 不建立，避免與共同 saddle surface 重疊。

triangle 的未正規化 face normal：

$$
n_f=(p_1-p_0)\times(p_2-p_0).
$$

vertex normal 是 incident face normals 的總和再正規化。這是 area-weighted normal（cross-product 長度等於平行四邊形面積），不是對各 face unit normal 做等權平均。週期 UV seam 的兩端 normal 相加後共用，但 vertex position 與 UV chart 不合併。同一物理位置可因 UV chart 不同而有多個 render vertices；若物理更新只改其中一份，rise seam 便會裂開。

對非退化 triangle，hit point 的 barycentric representation：

$$
p=\lambda_0p_0+\lambda_1p_1+\lambda_2p_2,\quad
\lambda_0+\lambda_1+\lambda_2=1,\quad \lambda_i\geq0.
$$

$`\lambda_i`$ 是 barycentric weights，可將 hit point 映射至來源 surface 或 simulation nodes。若 triangle 退化，權重不再有唯一解；必須拒絕 mapping 或使用明確 fallback。

## 3. 身體、絲襪與 rise seam

腿部截面由 profile 半寬、前／後深度與 leg center 組成，再疊加 knee、tendon、calf、hamstring、thigh plane、inner-thigh、inguinal、posterior seat 等局部 Gaussian／smoothstep 形狀。pelvis 由 torso sections 與局部形狀場組合。這些位移在幾何建立時完成，不是 shader 顏色假象。

絲襪與 briefs 的 fit、collider radial profile 及 skirt hull 都依賴同一 rest surface。因此幾何改動若只更新可見 mesh，卻不更新碰撞或 attachment 基準資料，互動結果就會與畫面脫節。

每條腿各有一張 stocking UV chart。兩張 chart 在 rise 處的部分 vertices 具有相同 rest position，但不是同一個 vertex index。原始 HTML 以位置量化 key（各分量乘 10^5 後 round）建立 stitch representative，並為每個代表點保存 UV-chart copies、相鄰代表點 adjacency、incident faces（供 area-weighted normal reconstruction）。

rise patch 沿 adjacency graph 做 breadth-first traversal，並以代表點而不是每個 UV duplicate vertex 作物理節點。更新代表點後，所有 copies 必須同步位置；joined normals 則由相關 faces 的 cross-products 加總。這是縫合接縫的物理連續性與視覺法線連續性兩個獨立條件。

native **silk_stitch_build()** 將位置 hash、edge deduplication、adjacency ranges 與 face lists 預先建好。hash key 的量化精度是一項幾何判定容差；不能把量化相等當成數學上的精確位置相等。

原始頁面每個 stocking vertex 保存 rest position、rest wale direction、stretch 及 rise chart 座標。rest wale 是沿高度方向的 rest tangent；rise 區域混合到共同 chart 方向，避免跨接縫時紗線方向翻轉。native **SilkStockAttribute** 同樣保存 **rest_wale** 與 **rise_weave**，這些屬性必須與 rest geometry 參數化一致。

## 4. 材質貼圖與 120D 墨黑絲襪

### 4.1 Procedural texture

原始頁面以 Canvas 2D 在 CPU 產生 tile，再建立 CanvasTexture 並上傳 GPU。主要材質 tile 使用 RepeatWrapping；anisotropy 受硬體上限裁切。魚網、蕾絲、tartan、brushed wool 是不同的 procedural texture generation，不是每個 fragment 即時重新畫出圖案。

本專案只需保留墨黑絲襪與預設墨黑雙線百褶短裙所需的貼圖／材質資料。魚網、蕾絲、其他顏色、其他裙料及 UI swatches 均非必要。短裙 brushed-wool tile 為 512×512 texels，使用固定 seed 的 pseudo-random sequence，繪製 17,500 條 fibre strokes；最後 1,250 條採較長、較亮的 raised-fibre 分布。native **silk_wool_generate()** 保留相同 tile 尺寸、seed 與纖維數量等核心生成語意。

### 4.2 Denier、coverage 與 stretch retention

原始 stocking shader 先依 denier 建立 base coverage：

$$
b=0.246+0.0060d
$$

其中 $`d`$ 為 denier。再依表面與視線夾角補償斜視 coverage：

$$
\rho_0=1-(1-b)^{1/\max(0.20,|n\cdot v|^{0.71})}.
$$

這是畫面 coverage model，不是實際紗線密度的微觀物理定律。當 $`d=120`$ 時，$`b=0.966`$；120D 的高 coverage 由 shader 模型直接決定，並非單純把黑色 RGB 加深。

拉伸保留率：

$$
r(e)=\frac{1}{1+2.65\,clamp(e,0,5)}
$$

普通絲襪使用 thin-sheet coverage 轉換：

$$
\rho_s=1-(1-clamp(\tilde\rho,0.001,0.992))^{r(e)}.
$$

再加入 stretched-knit contribution：

$$
\rho_f=\rho_s+0.094K(1-r(e))\sqrt{r(e)}
$$

其中 $`K`$ 是 stretched-knit signal；最終 alpha 受 0…0.98 限制，並乘上 surviving-yarn integrity。patterned branch 使用另一個 yarn-coverage 模型，但本專案固定 plain black stocking，不需要 patterned material 分支。

native **stocking.hlsl** 將 denier 固定為 120，並保留相同 base coverage、view-angle compensation、retention 與 knit-detail attenuation 概念。要注意 stretch attribute 的定義：原始 HTML 以局部 area ratio、axial ratio 與 anchor load 組合；native vertex shader 以相鄰方向長度比的最大值形成 elongation。兩者不是相同數學量，不能只因都叫 stretch 就宣稱完全相同。應以 shader 實際使用的 $`e`$ 值及 coverage 輸出為比較對象。

### 4.3 Knit filtering 與 anisotropic reflection

絲襪 knit pattern 由週期 band、loop、slub、wale 等訊號組成。高頻細節使用 screen-space derivative：

$$
B(q)=\cos(2\pi q)\exp(-3.2\,fwidth(q)^2).
$$

fwidth(q) 近似 fragment 在螢幕 x、y 方向的變化總量；當週期頻率超過 pixel sampling 能力時，exponential term 降低細節強度，以減少 aliasing／moiré。這不是 mipmapping 的替代品，而是針對 procedural frequency 的 footprint attenuation。

各向異性 yarn reflection 使用 wale／course tangent frame。令 $`N`$ 為表面法線、$`V`$ 為視線方向、$`L`$ 為光線方向、$`H=normalize(L+V)`$；$`W`$ 是投影到切平面的 wale direction，$`T=W\times N`$。strip lobe：

$$
s=\left(\frac{H\cdot T}{w},\frac{H\cdot W}{\ell}\right),\qquad
R=\exp(-s\cdot s)S(-0.15,0.30,N\cdot L)S(0.16,0.70,N\cdot H).
$$

$`w`$ 與 $`\ell`$ 分別控制 course、wale 方向的 lobe width。這是沿紗線方向拉長的高光，不等同 isotropic Phong highlight。normal、wale 與 tangent frame 若未保持一致，高光會在 UV seam 或拉伸時跳動。

### 4.4 Transparency 與 draw order

原始 stockings 是 transparent、DoubleSide、depthWrite=false；兩腿依 camera angle 調整 renderOrder。`createLeg(-1)` 建立 side=-1（`legs[0]`），`createLeg(1)` 建立 side=+1（`legs[1]`）。`positionCamera()` 以 `rightIsNear = 0.78 sin(yaw) + 0.10 cos(yaw) > 0` 判斷：條件成立時 side=-1 的 `renderOrder=1`、side=+1 的 `renderOrder=2`；否則交換。Three.js transparent list 按 `renderOrder` 升序，因此較遠腿先畫、較近腿後畫。這是 per-object/per-leg ordering，不是 mesh triangles 的逐三角形排序或 OIT。

native D3D11 需明確設定 blend state、depth-stencil state、rasterizer 與 draw order。透明面不寫 depth 的效果，不能以一般 opaque depth-write state 代替。native 已複製同一 yaw 判斷式，以每腿 index ranges 保留遠腿先、近腿後；每條腿再先使用 `D3D11_CULL_FRONT`（剔除 front faces，留下 back faces），再使用 `D3D11_CULL_BACK`（留下 front faces）各提交一次。兩個 state 使用 `FrontCounterClockwise=FALSE`，固定 D3D11 render-target winding convention。`stocking.hlsl` 的 `normal_light` 依 `dot(normal, view_direction)` 將法線轉向視線，因此兩 pass 共用同一 shader；alpha blending、LESS_EQUAL depth test、depth-write disabled 均維持不變。每條腿的兩個 pass 連續提交後才畫下一腿，對應 Three.js `renderObject()` 的 BackSide pass 再 FrontSide pass。這只補齊 per-leg object order 與 per-object two-sided passes，不是 per-triangle sorting 或 OIT；透明重疊結果仍須在 D3D11 runtime 逐 yaw/pitch 驗證。

## 5. Stocking drag 的輸入與物理狀態

### 5.1 Picking 與 mapping

原始頁面將 pointer client coordinates 轉成 normalized device coordinates，再由 camera raycast scene meshes。最近的可抓 hit 必須是有效 stocking surface；若前方 hit 是 skin／briefs，不能穿透它去抓後方絲襪。hit triangle 透過 barycentric weights 轉成 surface anchor，再建立 drag patch。

一般 leg patch 的影響區域以環向 model-space 距離與垂直距離形成橢圓支撐範圍。令正規化距離為 $`d_i`$，只納入 $`d_i<1`$ 的 nodes，位置權重：

$$
w_i=(1-d_i)^{2.35}.
$$

load weight 使用較緩的 exponent 1.35。rise patch 則沿 stitch adjacency graph 搜尋代表點，並限制在相同 normalized spatial support 內。普通 patch 以 chart vertices／quads 為主，rise patch 以 sewn representatives 為主，兩者不是同一種拓樸。

### 5.2 Camera-facing drag plane

拖曳不是直接改 UV，也不是沿皮膚 normal 拉動。初始 hit point 定義 camera-facing plane；pointer ray 與此 plane 相交，交點相對初始 anchor 的位移形成 world-space delta，再轉為 body local space。這使拖曳方向與視角一致。

為避免 pointer 深度漂移，plane normal 必須固定於 drag 開始時的 camera orientation；若每次 pointermove 都重建 plane，camera 或 pointer 的細微變化會改變 anchor mapping。

### 5.3 Spring、damping 與鄰接耦合

HTML 普通 patch 對每個 node 計算 target spring 與四鄰接 coupling。令 $`d_i`$ 為相對 rest displacement、$`f`$ 為 target displacement、$`w_i`$ 為 patch weight、$`N(i)`$ 為有效鄰接集合：

$$
F_i=k(w_i f-d_i)+c\sum_{j\in N(i)}(d_j-d_i).
$$

velocity update：

$$
v_i^{n+1}=\left(v_i^n+F_i\Delta t\right)e^{-\gamma\Delta t}
$$

position update：

$$
p_i^{n+1}=p_i^n+v_i^{n+1}\Delta t.
$$

\gamma=2\sqrt{k+8c}`# SILK 參考：silk.html 的執行語意、數學模型與 native 實作映射

查核日期：2026-12-15  
基準 branch：native-d3d11-foundation  
本次工作開始時 HEAD：505845fc0300279368707f86b781346e90d1b18a  
本次 native 實作對照 commit：e4c33656ac82c122c46cdc68dca646d7c2f1e8d0  
silk.html blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec

## 1. 證據範圍與判斷原則

本文件以指定 branch 的 silk.html 作為行為基準，並以同一 branch 的 C／HLSL 原始碼核對 native 實作映射。原始頁面自製程式碼位於 Three.js r174 bundle 之後；bundle 是第三方引擎，不把其內部實作誤稱為 silk 的演算法。

原始頁面自製程式的責任分為：

1. **CPU 建模**：建立 profile、body／leg／stocking／briefs／skirt 幾何、triangle topology、UV、stitch graph、碰撞資料及 procedural texture。
2. **CPU 動態更新**：處理 ray picking、grab patch、絲襪彈簧／阻尼、碰撞、短裙 Verlet／PBD、頂點法線及 render mesh 更新。
3. **GPU 顯示**：執行 skin／stocking／briefs／skirt shader、透明混合、depth test、texture sampling 及 yarn shadow render pass。
4. **互動控制**：把滑鼠／觸控／鍵盤輸入轉換成 camera 或 garment state；UI 本身不是幾何或物理模型。

這是原始程式的實際分工，不表示 CPU solver 是唯一正確選擇。native 專案可把計算搬到 GPU，但必須保留輸入、狀態轉移、約束順序、碰撞條件及輸出幾何的可觀察效果；僅有「同樣使用 spring」或「同樣有 collision」不足以證明等價。

### 1.1 本專案範圍優先於 HTML 功能清單

本專案要求固定採用墨黑 120D、原始預設彈性、原始預設短裙樣式；不提供材質／設置選單，不移植手模型，不做 tear、hole、undo、repair、梯度破損或修補，不播放背景音樂。這些是 native 專案的明確範圍限制，不是對 HTML 原始行為的描述。

原始 HTML 的初始絲襪 denier 是 20、elastic 是 65，並可由 UI 改變；本專案的 120D 是明確目標設定，不能把 HTML 初始 20D 誤認為本專案目標。原始頁面的背景音樂與 cloth sound effects 是不同子系統；去除背景音樂不代表必須移植或刪除音效系統。clothSound 的 drag／contact cue 與 playMusic 的背景音樂播放路徑應分別處理；tear 專用 rip cue 隨 tear 功能一併排除。

相機操作亦有明確差異：原始 HTML 以右鍵進行 orbit；本專案要求按住右鍵時，沿 camera 水平／垂直方向平移視角。native 應保留可自由旋轉的 yaw／pitch，並依本專案規格實作右鍵 pan，而不是照搬 HTML 的右鍵 orbit。

## 2. 載入、初始化與幾何依賴

### 2.1 原始頁面啟動順序

原始頁面先建立 Three.js scene、orthographic camera、WebGL renderer、body group、共同 uniforms 與 procedural textile textures，再建立 profile／曲面函式及服裝幾何。依賴順序如下：

1. renderer、scene、camera、共同 shader source 與 texture。
2. profile、torso、pelvis、thigh 等 rest-surface 函式。
3. 兩腿 skin／stocking mesh 與 rise stitch topology。
4. yoke、pelvic saddle、briefs。
5. 從 briefs 與 stockings 建立 skirt collision hull。
6. skirt、pile shell、hem facing、waistband。
7. 建立 skirt simulation、初始化 constraints，並在重力下預模擬 208 個 1/90 秒步長。
8. 建立輔助 shadow resources 與互動控制，最後啟動 animation loop。

skirt collision hull 需要已建立的 briefs／stocking surface；skirt simulation 又需要 skirt render geometry 與 hull。這是資料相依，不是可任意調換的初始化清單。

### 2.2 Profile 與 Hermite interpolation

原始頁面以離散 landmark 表示腿部 profile、torso section、fold、leg opening 等曲線。對嚴格遞增節點 $`x_i`$、$`y_i`$，相鄰 secant slope：

$$
a_i=\frac{y_i-y_{i-1}}{x_i-x_{i-1}},\qquad
b_i=\frac{y_{i+1}-y_i}{x_{i+1}-x_i}.
$$

若 $`a_ib_i\leq0`$，內部 tangent 設為零；否則使用 weighted harmonic mean。令 $`h_0=x_i-x_{i-1}`$、$`h_1=x_{i+1}-x_i`$、$`w_0=2h_1+h_0`$、$`w_1=h_1+2h_0`$：

$$
m_i=\frac{w_0+w_1}{w_0/a_i+w_1/b_i}.
$$

在區間 $`i`$，令 $`h=x_{i+1}-x_i`$、$`t=clamp((x-x_i)/h,0,1)`$，cubic Hermite interpolation：

$$
\begin{aligned}
f(x)={}&(2t^3-3t^2+1)y_i+(t^3-2t^2+t)hm_i\\
&+(-2t^3+3t^2)y_{i+1}+(t^3-t^2)hm_{i+1}.
\end{aligned}
$$

端點 tangent 使用相鄰單側 secant；超出節點範圍時 clamp 到端點，不作外插。此法提供連續輪廓插值並抑制部分局部 overshoot；不能據此宣稱任意資料集都具有全域 monotonicity、最小曲率或真實解剖精度。

native **silk_geometry_sample_curve()** 以相同 harmonic-slope 原理直接計算當前區間 tangent，避免預先保存 slope table。兩者在有效、嚴格遞增 landmark 上的數學目標一致；實際浮點結果仍可能因計算順序與精度不同而略有差異。

### 2.3 Smoothstep、Gaussian 與網格法線

當 $`b>a`$，cubic smoothstep 定義為：

$$
t=clamp\left(\frac{x-a}{b-a},0,1\right),\qquad S(a,b,x)=t^2(3-2t).
$$

其兩端一階導數為零，適合混合曲面、限制區域影響或淡化材質細節。呼叫端必須確保 $`b-a`$ 非零。局部形狀使用 Gaussian 權重：

$$
G(x;c,w)=\exp\left(-\left(\frac{x-c}{w}\right)^2\right),\qquad w>0.
$$

腿部 grid 使用 $`U=128`$、$`V=140`$。每個 vertex 由 $`u=i/U`$、$`v=j/V`$ 取樣曲面；每個 quad 以固定對角線分成 triangles，索引為 $`(a,a+1,b+1)`$ 與 $`(a,b+1,b)`$，其中 $`a=j(U+1)+i`$、$`b=a+U+1`$。特定 medial saddle cells 不建立，避免與共同 saddle surface 重疊。

triangle 的未正規化 face normal：

$$
n_f=(p_1-p_0)\times(p_2-p_0).
$$

vertex normal 是 incident face normals 的總和再正規化。這是 area-weighted normal（cross-product 長度等於平行四邊形面積），不是對各 face unit normal 做等權平均。週期 UV seam 的兩端 normal 相加後共用，但 vertex position 與 UV chart 不合併。同一物理位置可因 UV chart 不同而有多個 render vertices；若物理更新只改其中一份，rise seam 便會裂開。

對非退化 triangle，hit point 的 barycentric representation：

$$
p=\lambda_0p_0+\lambda_1p_1+\lambda_2p_2,\quad
\lambda_0+\lambda_1+\lambda_2=1,\quad \lambda_i\geq0.
$$

$`\lambda_i`$ 是 barycentric weights，可將 hit point 映射至來源 surface 或 simulation nodes。若 triangle 退化，權重不再有唯一解；必須拒絕 mapping 或使用明確 fallback。

## 3. 身體、絲襪與 rise seam

腿部截面由 profile 半寬、前／後深度與 leg center 組成，再疊加 knee、tendon、calf、hamstring、thigh plane、inner-thigh、inguinal、posterior seat 等局部 Gaussian／smoothstep 形狀。pelvis 由 torso sections 與局部形狀場組合。這些位移在幾何建立時完成，不是 shader 顏色假象。

絲襪與 briefs 的 fit、collider radial profile 及 skirt hull 都依賴同一 rest surface。因此幾何改動若只更新可見 mesh，卻不更新碰撞或 attachment 基準資料，互動結果就會與畫面脫節。

每條腿各有一張 stocking UV chart。兩張 chart 在 rise 處的部分 vertices 具有相同 rest position，但不是同一個 vertex index。原始 HTML 以位置量化 key（各分量乘 10^5 後 round）建立 stitch representative，並為每個代表點保存 UV-chart copies、相鄰代表點 adjacency、incident faces（供 area-weighted normal reconstruction）。

rise patch 沿 adjacency graph 做 breadth-first traversal，並以代表點而不是每個 UV duplicate vertex 作物理節點。更新代表點後，所有 copies 必須同步位置；joined normals 則由相關 faces 的 cross-products 加總。這是縫合接縫的物理連續性與視覺法線連續性兩個獨立條件。

native **silk_stitch_build()** 將位置 hash、edge deduplication、adjacency ranges 與 face lists 預先建好。hash key 的量化精度是一項幾何判定容差；不能把量化相等當成數學上的精確位置相等。

原始頁面每個 stocking vertex 保存 rest position、rest wale direction、stretch 及 rise chart 座標。rest wale 是沿高度方向的 rest tangent；rise 區域混合到共同 chart 方向，避免跨接縫時紗線方向翻轉。native **SilkStockAttribute** 同樣保存 **rest_wale** 與 **rise_weave**，這些屬性必須與 rest geometry 參數化一致。

## 4. 材質貼圖與 120D 墨黑絲襪

### 4.1 Procedural texture

原始頁面以 Canvas 2D 在 CPU 產生 tile，再建立 CanvasTexture 並上傳 GPU。主要材質 tile 使用 RepeatWrapping；anisotropy 受硬體上限裁切。魚網、蕾絲、tartan、brushed wool 是不同的 procedural texture generation，不是每個 fragment 即時重新畫出圖案。

本專案只需保留墨黑絲襪與預設墨黑雙線百褶短裙所需的貼圖／材質資料。魚網、蕾絲、其他顏色、其他裙料及 UI swatches 均非必要。短裙 brushed-wool tile 為 512×512 texels，使用固定 seed 的 pseudo-random sequence，繪製 17,500 條 fibre strokes；最後 1,250 條採較長、較亮的 raised-fibre 分布。native **silk_wool_generate()** 保留相同 tile 尺寸、seed 與纖維數量等核心生成語意。

### 4.2 Denier、coverage 與 stretch retention

原始 stocking shader 先依 denier 建立 base coverage：

$$
b=0.246+0.0060d
$$

其中 $`d`$ 為 denier。再依表面與視線夾角補償斜視 coverage：

$$
\rho_0=1-(1-b)^{1/\max(0.20,|n\cdot v|^{0.71})}.
$$

這是畫面 coverage model，不是實際紗線密度的微觀物理定律。當 $`d=120`$ 時，$`b=0.966`$；120D 的高 coverage 由 shader 模型直接決定，並非單純把黑色 RGB 加深。

拉伸保留率：

$$
r(e)=\frac{1}{1+2.65\,clamp(e,0,5)}
$$

普通絲襪使用 thin-sheet coverage 轉換：

$$
\rho_s=1-(1-clamp(\tilde\rho,0.001,0.992))^{r(e)}.
$$

再加入 stretched-knit contribution：

$$
\rho_f=\rho_s+0.094K(1-r(e))\sqrt{r(e)}
$$

其中 $`K`$ 是 stretched-knit signal；最終 alpha 受 0…0.98 限制，並乘上 surviving-yarn integrity。patterned branch 使用另一個 yarn-coverage 模型，但本專案固定 plain black stocking，不需要 patterned material 分支。

native **stocking.hlsl** 將 denier 固定為 120，並保留相同 base coverage、view-angle compensation、retention 與 knit-detail attenuation 概念。要注意 stretch attribute 的定義：原始 HTML 以局部 area ratio、axial ratio 與 anchor load 組合；native vertex shader 以相鄰方向長度比的最大值形成 elongation。兩者不是相同數學量，不能只因都叫 stretch 就宣稱完全相同。應以 shader 實際使用的 $`e`$ 值及 coverage 輸出為比較對象。

### 4.3 Knit filtering 與 anisotropic reflection

絲襪 knit pattern 由週期 band、loop、slub、wale 等訊號組成。高頻細節使用 screen-space derivative：

$$
B(q)=\cos(2\pi q)\exp(-3.2\,fwidth(q)^2).
$$

fwidth(q) 近似 fragment 在螢幕 x、y 方向的變化總量；當週期頻率超過 pixel sampling 能力時，exponential term 降低細節強度，以減少 aliasing／moiré。這不是 mipmapping 的替代品，而是針對 procedural frequency 的 footprint attenuation。

各向異性 yarn reflection 使用 wale／course tangent frame。令 $`N`$ 為表面法線、$`V`$ 為視線方向、$`L`$ 為光線方向、$`H=normalize(L+V)`$；$`W`$ 是投影到切平面的 wale direction，$`T=W\times N`$。strip lobe：

$$
s=\left(\frac{H\cdot T}{w},\frac{H\cdot W}{\ell}\right),\qquad
R=\exp(-s\cdot s)S(-0.15,0.30,N\cdot L)S(0.16,0.70,N\cdot H).
$$

$`w`$ 與 $`\ell`$ 分別控制 course、wale 方向的 lobe width。這是沿紗線方向拉長的高光，不等同 isotropic Phong highlight。normal、wale 與 tangent frame 若未保持一致，高光會在 UV seam 或拉伸時跳動。

### 4.4 Transparency 與 draw order

原始 stockings 是 transparent、DoubleSide、depthWrite=false；兩腿依 camera angle 調整 renderOrder。`createLeg(-1)` 建立 side=-1（`legs[0]`），`createLeg(1)` 建立 side=+1（`legs[1]`）。`positionCamera()` 以 `rightIsNear = 0.78 sin(yaw) + 0.10 cos(yaw) > 0` 判斷：條件成立時 side=-1 的 `renderOrder=1`、side=+1 的 `renderOrder=2`；否則交換。Three.js transparent list 按 `renderOrder` 升序，因此較遠腿先畫、較近腿後畫。這是 per-object/per-leg ordering，不是 mesh triangles 的逐三角形排序或 OIT。

native D3D11 需明確設定 blend state、depth-stencil state、rasterizer 與 draw order。透明面不寫 depth 的效果，不能以一般 opaque depth-write state 代替。native 已複製同一 yaw 判斷式，以每腿 index ranges 保留遠腿先、近腿後；每條腿再先使用 `D3D11_CULL_FRONT`（剔除 front faces，留下 back faces），再使用 `D3D11_CULL_BACK`（留下 front faces）各提交一次。兩個 state 使用 `FrontCounterClockwise=FALSE`，固定 D3D11 render-target winding convention。`stocking.hlsl` 的 `normal_light` 依 `dot(normal, view_direction)` 將法線轉向視線，因此兩 pass 共用同一 shader；alpha blending、LESS_EQUAL depth test、depth-write disabled 均維持不變。每條腿的兩個 pass 連續提交後才畫下一腿，對應 Three.js `renderObject()` 的 BackSide pass 再 FrontSide pass。這只補齊 per-leg object order 與 per-object two-sided passes，不是 per-triangle sorting 或 OIT；透明重疊結果仍須在 D3D11 runtime 逐 yaw/pitch 驗證。

## 5. Stocking drag 的輸入與物理狀態

### 5.1 Picking 與 mapping

原始頁面將 pointer client coordinates 轉成 normalized device coordinates，再由 camera raycast scene meshes。最近的可抓 hit 必須是有效 stocking surface；若前方 hit 是 skin／briefs，不能穿透它去抓後方絲襪。hit triangle 透過 barycentric weights 轉成 surface anchor，再建立 drag patch。

一般 leg patch 的影響區域以環向 model-space 距離與垂直距離形成橢圓支撐範圍。令正規化距離為 $`d_i`$，只納入 $`d_i<1`$ 的 nodes，位置權重：

$$
w_i=(1-d_i)^{2.35}.
$$

load weight 使用較緩的 exponent 1.35。rise patch 則沿 stitch adjacency graph 搜尋代表點，並限制在相同 normalized spatial support 內。普通 patch 以 chart vertices／quads 為主，rise patch 以 sewn representatives 為主，兩者不是同一種拓樸。

### 5.2 Camera-facing drag plane

拖曳不是直接改 UV，也不是沿皮膚 normal 拉動。初始 hit point 定義 camera-facing plane；pointer ray 與此 plane 相交，交點相對初始 anchor 的位移形成 world-space delta，再轉為 body local space。這使拖曳方向與視角一致。

為避免 pointer 深度漂移，plane normal 必須固定於 drag 開始時的 camera orientation；若每次 pointermove 都重建 plane，camera 或 pointer 的細微變化會改變 anchor mapping。

### 5.3 Spring、damping 與鄰接耦合

HTML 普通 patch 對每個 node 計算 target spring 與四鄰接 coupling。令 $`d_i`$ 為相對 rest displacement、$`f`$ 為 target displacement、$`w_i`$ 為 patch weight、$`N(i)`$ 為有效鄰接集合：

$$
F_i=k(w_i f-d_i)+c\sum_{j\in N(i)}(d_j-d_i).
$$

velocity update：

$$
v_i^{n+1}=\left(v_i^n+F_i\Delta t\right)e^{-\gamma\Delta t}
$$

position update：

$$
p_i^{n+1}=p_i^n+v_i^{n+1}\Delta t.
$$

。四鄰接 graph Laplacian 的最大特徵值由最大 degree=4 得到上界 8，故此係數是單位質量線性模型最高頻 mode 的 critical-damping bound；在預設 `# SILK 參考：silk.html 的執行語意、數學模型與 native 實作映射

查核日期：2026-12-15  
基準 branch：native-d3d11-foundation  
本次工作開始時 HEAD：505845fc0300279368707f86b781346e90d1b18a  
本次 native 實作對照 commit：e4c33656ac82c122c46cdc68dca646d7c2f1e8d0  
silk.html blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec

## 1. 證據範圍與判斷原則

本文件以指定 branch 的 silk.html 作為行為基準，並以同一 branch 的 C／HLSL 原始碼核對 native 實作映射。原始頁面自製程式碼位於 Three.js r174 bundle 之後；bundle 是第三方引擎，不把其內部實作誤稱為 silk 的演算法。

原始頁面自製程式的責任分為：

1. **CPU 建模**：建立 profile、body／leg／stocking／briefs／skirt 幾何、triangle topology、UV、stitch graph、碰撞資料及 procedural texture。
2. **CPU 動態更新**：處理 ray picking、grab patch、絲襪彈簧／阻尼、碰撞、短裙 Verlet／PBD、頂點法線及 render mesh 更新。
3. **GPU 顯示**：執行 skin／stocking／briefs／skirt shader、透明混合、depth test、texture sampling 及 yarn shadow render pass。
4. **互動控制**：把滑鼠／觸控／鍵盤輸入轉換成 camera 或 garment state；UI 本身不是幾何或物理模型。

這是原始程式的實際分工，不表示 CPU solver 是唯一正確選擇。native 專案可把計算搬到 GPU，但必須保留輸入、狀態轉移、約束順序、碰撞條件及輸出幾何的可觀察效果；僅有「同樣使用 spring」或「同樣有 collision」不足以證明等價。

### 1.1 本專案範圍優先於 HTML 功能清單

本專案要求固定採用墨黑 120D、原始預設彈性、原始預設短裙樣式；不提供材質／設置選單，不移植手模型，不做 tear、hole、undo、repair、梯度破損或修補，不播放背景音樂。這些是 native 專案的明確範圍限制，不是對 HTML 原始行為的描述。

原始 HTML 的初始絲襪 denier 是 20、elastic 是 65，並可由 UI 改變；本專案的 120D 是明確目標設定，不能把 HTML 初始 20D 誤認為本專案目標。原始頁面的背景音樂與 cloth sound effects 是不同子系統；去除背景音樂不代表必須移植或刪除音效系統。clothSound 的 drag／contact cue 與 playMusic 的背景音樂播放路徑應分別處理；tear 專用 rip cue 隨 tear 功能一併排除。

相機操作亦有明確差異：原始 HTML 以右鍵進行 orbit；本專案要求按住右鍵時，沿 camera 水平／垂直方向平移視角。native 應保留可自由旋轉的 yaw／pitch，並依本專案規格實作右鍵 pan，而不是照搬 HTML 的右鍵 orbit。

## 2. 載入、初始化與幾何依賴

### 2.1 原始頁面啟動順序

原始頁面先建立 Three.js scene、orthographic camera、WebGL renderer、body group、共同 uniforms 與 procedural textile textures，再建立 profile／曲面函式及服裝幾何。依賴順序如下：

1. renderer、scene、camera、共同 shader source 與 texture。
2. profile、torso、pelvis、thigh 等 rest-surface 函式。
3. 兩腿 skin／stocking mesh 與 rise stitch topology。
4. yoke、pelvic saddle、briefs。
5. 從 briefs 與 stockings 建立 skirt collision hull。
6. skirt、pile shell、hem facing、waistband。
7. 建立 skirt simulation、初始化 constraints，並在重力下預模擬 208 個 1/90 秒步長。
8. 建立輔助 shadow resources 與互動控制，最後啟動 animation loop。

skirt collision hull 需要已建立的 briefs／stocking surface；skirt simulation 又需要 skirt render geometry 與 hull。這是資料相依，不是可任意調換的初始化清單。

### 2.2 Profile 與 Hermite interpolation

原始頁面以離散 landmark 表示腿部 profile、torso section、fold、leg opening 等曲線。對嚴格遞增節點 $`x_i`$、$`y_i`$，相鄰 secant slope：

$$
a_i=\frac{y_i-y_{i-1}}{x_i-x_{i-1}},\qquad
b_i=\frac{y_{i+1}-y_i}{x_{i+1}-x_i}.
$$

若 $`a_ib_i\leq0`$，內部 tangent 設為零；否則使用 weighted harmonic mean。令 $`h_0=x_i-x_{i-1}`$、$`h_1=x_{i+1}-x_i`$、$`w_0=2h_1+h_0`$、$`w_1=h_1+2h_0`$：

$$
m_i=\frac{w_0+w_1}{w_0/a_i+w_1/b_i}.
$$

在區間 $`i`$，令 $`h=x_{i+1}-x_i`$、$`t=clamp((x-x_i)/h,0,1)`$，cubic Hermite interpolation：

$$
\begin{aligned}
f(x)={}&(2t^3-3t^2+1)y_i+(t^3-2t^2+t)hm_i\\
&+(-2t^3+3t^2)y_{i+1}+(t^3-t^2)hm_{i+1}.
\end{aligned}
$$

端點 tangent 使用相鄰單側 secant；超出節點範圍時 clamp 到端點，不作外插。此法提供連續輪廓插值並抑制部分局部 overshoot；不能據此宣稱任意資料集都具有全域 monotonicity、最小曲率或真實解剖精度。

native **silk_geometry_sample_curve()** 以相同 harmonic-slope 原理直接計算當前區間 tangent，避免預先保存 slope table。兩者在有效、嚴格遞增 landmark 上的數學目標一致；實際浮點結果仍可能因計算順序與精度不同而略有差異。

### 2.3 Smoothstep、Gaussian 與網格法線

當 $`b>a`$，cubic smoothstep 定義為：

$$
t=clamp\left(\frac{x-a}{b-a},0,1\right),\qquad S(a,b,x)=t^2(3-2t).
$$

其兩端一階導數為零，適合混合曲面、限制區域影響或淡化材質細節。呼叫端必須確保 $`b-a`$ 非零。局部形狀使用 Gaussian 權重：

$$
G(x;c,w)=\exp\left(-\left(\frac{x-c}{w}\right)^2\right),\qquad w>0.
$$

腿部 grid 使用 $`U=128`$、$`V=140`$。每個 vertex 由 $`u=i/U`$、$`v=j/V`$ 取樣曲面；每個 quad 以固定對角線分成 triangles，索引為 $`(a,a+1,b+1)`$ 與 $`(a,b+1,b)`$，其中 $`a=j(U+1)+i`$、$`b=a+U+1`$。特定 medial saddle cells 不建立，避免與共同 saddle surface 重疊。

triangle 的未正規化 face normal：

$$
n_f=(p_1-p_0)\times(p_2-p_0).
$$

vertex normal 是 incident face normals 的總和再正規化。這是 area-weighted normal（cross-product 長度等於平行四邊形面積），不是對各 face unit normal 做等權平均。週期 UV seam 的兩端 normal 相加後共用，但 vertex position 與 UV chart 不合併。同一物理位置可因 UV chart 不同而有多個 render vertices；若物理更新只改其中一份，rise seam 便會裂開。

對非退化 triangle，hit point 的 barycentric representation：

$$
p=\lambda_0p_0+\lambda_1p_1+\lambda_2p_2,\quad
\lambda_0+\lambda_1+\lambda_2=1,\quad \lambda_i\geq0.
$$

$`\lambda_i`$ 是 barycentric weights，可將 hit point 映射至來源 surface 或 simulation nodes。若 triangle 退化，權重不再有唯一解；必須拒絕 mapping 或使用明確 fallback。

## 3. 身體、絲襪與 rise seam

腿部截面由 profile 半寬、前／後深度與 leg center 組成，再疊加 knee、tendon、calf、hamstring、thigh plane、inner-thigh、inguinal、posterior seat 等局部 Gaussian／smoothstep 形狀。pelvis 由 torso sections 與局部形狀場組合。這些位移在幾何建立時完成，不是 shader 顏色假象。

絲襪與 briefs 的 fit、collider radial profile 及 skirt hull 都依賴同一 rest surface。因此幾何改動若只更新可見 mesh，卻不更新碰撞或 attachment 基準資料，互動結果就會與畫面脫節。

每條腿各有一張 stocking UV chart。兩張 chart 在 rise 處的部分 vertices 具有相同 rest position，但不是同一個 vertex index。原始 HTML 以位置量化 key（各分量乘 10^5 後 round）建立 stitch representative，並為每個代表點保存 UV-chart copies、相鄰代表點 adjacency、incident faces（供 area-weighted normal reconstruction）。

rise patch 沿 adjacency graph 做 breadth-first traversal，並以代表點而不是每個 UV duplicate vertex 作物理節點。更新代表點後，所有 copies 必須同步位置；joined normals 則由相關 faces 的 cross-products 加總。這是縫合接縫的物理連續性與視覺法線連續性兩個獨立條件。

native **silk_stitch_build()** 將位置 hash、edge deduplication、adjacency ranges 與 face lists 預先建好。hash key 的量化精度是一項幾何判定容差；不能把量化相等當成數學上的精確位置相等。

原始頁面每個 stocking vertex 保存 rest position、rest wale direction、stretch 及 rise chart 座標。rest wale 是沿高度方向的 rest tangent；rise 區域混合到共同 chart 方向，避免跨接縫時紗線方向翻轉。native **SilkStockAttribute** 同樣保存 **rest_wale** 與 **rise_weave**，這些屬性必須與 rest geometry 參數化一致。

## 4. 材質貼圖與 120D 墨黑絲襪

### 4.1 Procedural texture

原始頁面以 Canvas 2D 在 CPU 產生 tile，再建立 CanvasTexture 並上傳 GPU。主要材質 tile 使用 RepeatWrapping；anisotropy 受硬體上限裁切。魚網、蕾絲、tartan、brushed wool 是不同的 procedural texture generation，不是每個 fragment 即時重新畫出圖案。

本專案只需保留墨黑絲襪與預設墨黑雙線百褶短裙所需的貼圖／材質資料。魚網、蕾絲、其他顏色、其他裙料及 UI swatches 均非必要。短裙 brushed-wool tile 為 512×512 texels，使用固定 seed 的 pseudo-random sequence，繪製 17,500 條 fibre strokes；最後 1,250 條採較長、較亮的 raised-fibre 分布。native **silk_wool_generate()** 保留相同 tile 尺寸、seed 與纖維數量等核心生成語意。

### 4.2 Denier、coverage 與 stretch retention

原始 stocking shader 先依 denier 建立 base coverage：

$$
b=0.246+0.0060d
$$

其中 $`d`$ 為 denier。再依表面與視線夾角補償斜視 coverage：

$$
\rho_0=1-(1-b)^{1/\max(0.20,|n\cdot v|^{0.71})}.
$$

這是畫面 coverage model，不是實際紗線密度的微觀物理定律。當 $`d=120`$ 時，$`b=0.966`$；120D 的高 coverage 由 shader 模型直接決定，並非單純把黑色 RGB 加深。

拉伸保留率：

$$
r(e)=\frac{1}{1+2.65\,clamp(e,0,5)}
$$

普通絲襪使用 thin-sheet coverage 轉換：

$$
\rho_s=1-(1-clamp(\tilde\rho,0.001,0.992))^{r(e)}.
$$

再加入 stretched-knit contribution：

$$
\rho_f=\rho_s+0.094K(1-r(e))\sqrt{r(e)}
$$

其中 $`K`$ 是 stretched-knit signal；最終 alpha 受 0…0.98 限制，並乘上 surviving-yarn integrity。patterned branch 使用另一個 yarn-coverage 模型，但本專案固定 plain black stocking，不需要 patterned material 分支。

native **stocking.hlsl** 將 denier 固定為 120，並保留相同 base coverage、view-angle compensation、retention 與 knit-detail attenuation 概念。要注意 stretch attribute 的定義：原始 HTML 以局部 area ratio、axial ratio 與 anchor load 組合；native vertex shader 以相鄰方向長度比的最大值形成 elongation。兩者不是相同數學量，不能只因都叫 stretch 就宣稱完全相同。應以 shader 實際使用的 $`e`$ 值及 coverage 輸出為比較對象。

### 4.3 Knit filtering 與 anisotropic reflection

絲襪 knit pattern 由週期 band、loop、slub、wale 等訊號組成。高頻細節使用 screen-space derivative：

$$
B(q)=\cos(2\pi q)\exp(-3.2\,fwidth(q)^2).
$$

fwidth(q) 近似 fragment 在螢幕 x、y 方向的變化總量；當週期頻率超過 pixel sampling 能力時，exponential term 降低細節強度，以減少 aliasing／moiré。這不是 mipmapping 的替代品，而是針對 procedural frequency 的 footprint attenuation。

各向異性 yarn reflection 使用 wale／course tangent frame。令 $`N`$ 為表面法線、$`V`$ 為視線方向、$`L`$ 為光線方向、$`H=normalize(L+V)`$；$`W`$ 是投影到切平面的 wale direction，$`T=W\times N`$。strip lobe：

$$
s=\left(\frac{H\cdot T}{w},\frac{H\cdot W}{\ell}\right),\qquad
R=\exp(-s\cdot s)S(-0.15,0.30,N\cdot L)S(0.16,0.70,N\cdot H).
$$

$`w`$ 與 $`\ell`$ 分別控制 course、wale 方向的 lobe width。這是沿紗線方向拉長的高光，不等同 isotropic Phong highlight。normal、wale 與 tangent frame 若未保持一致，高光會在 UV seam 或拉伸時跳動。

### 4.4 Transparency 與 draw order

原始 stockings 是 transparent、DoubleSide、depthWrite=false；兩腿依 camera angle 調整 renderOrder。`createLeg(-1)` 建立 side=-1（`legs[0]`），`createLeg(1)` 建立 side=+1（`legs[1]`）。`positionCamera()` 以 `rightIsNear = 0.78 sin(yaw) + 0.10 cos(yaw) > 0` 判斷：條件成立時 side=-1 的 `renderOrder=1`、side=+1 的 `renderOrder=2`；否則交換。Three.js transparent list 按 `renderOrder` 升序，因此較遠腿先畫、較近腿後畫。這是 per-object/per-leg ordering，不是 mesh triangles 的逐三角形排序或 OIT。

native D3D11 需明確設定 blend state、depth-stencil state、rasterizer 與 draw order。透明面不寫 depth 的效果，不能以一般 opaque depth-write state 代替。native 已複製同一 yaw 判斷式，以每腿 index ranges 保留遠腿先、近腿後；每條腿再先使用 `D3D11_CULL_FRONT`（剔除 front faces，留下 back faces），再使用 `D3D11_CULL_BACK`（留下 front faces）各提交一次。兩個 state 使用 `FrontCounterClockwise=FALSE`，固定 D3D11 render-target winding convention。`stocking.hlsl` 的 `normal_light` 依 `dot(normal, view_direction)` 將法線轉向視線，因此兩 pass 共用同一 shader；alpha blending、LESS_EQUAL depth test、depth-write disabled 均維持不變。每條腿的兩個 pass 連續提交後才畫下一腿，對應 Three.js `renderObject()` 的 BackSide pass 再 FrontSide pass。這只補齊 per-leg object order 與 per-object two-sided passes，不是 per-triangle sorting 或 OIT；透明重疊結果仍須在 D3D11 runtime 逐 yaw/pitch 驗證。

## 5. Stocking drag 的輸入與物理狀態

### 5.1 Picking 與 mapping

原始頁面將 pointer client coordinates 轉成 normalized device coordinates，再由 camera raycast scene meshes。最近的可抓 hit 必須是有效 stocking surface；若前方 hit 是 skin／briefs，不能穿透它去抓後方絲襪。hit triangle 透過 barycentric weights 轉成 surface anchor，再建立 drag patch。

一般 leg patch 的影響區域以環向 model-space 距離與垂直距離形成橢圓支撐範圍。令正規化距離為 $`d_i`$，只納入 $`d_i<1`$ 的 nodes，位置權重：

$$
w_i=(1-d_i)^{2.35}.
$$

load weight 使用較緩的 exponent 1.35。rise patch 則沿 stitch adjacency graph 搜尋代表點，並限制在相同 normalized spatial support 內。普通 patch 以 chart vertices／quads 為主，rise patch 以 sewn representatives 為主，兩者不是同一種拓樸。

### 5.2 Camera-facing drag plane

拖曳不是直接改 UV，也不是沿皮膚 normal 拉動。初始 hit point 定義 camera-facing plane；pointer ray 與此 plane 相交，交點相對初始 anchor 的位移形成 world-space delta，再轉為 body local space。這使拖曳方向與視角一致。

為避免 pointer 深度漂移，plane normal 必須固定於 drag 開始時的 camera orientation；若每次 pointermove 都重建 plane，camera 或 pointer 的細微變化會改變 anchor mapping。

### 5.3 Spring、damping 與鄰接耦合

HTML 普通 patch 對每個 node 計算 target spring 與四鄰接 coupling。令 $`d_i`$ 為相對 rest displacement、$`f`$ 為 target displacement、$`w_i`$ 為 patch weight、$`N(i)`$ 為有效鄰接集合：

$$
F_i=k(w_i f-d_i)+c\sum_{j\in N(i)}(d_j-d_i).
$$

velocity update：

$$
v_i^{n+1}=\left(v_i^n+F_i\Delta t\right)e^{-\gamma\Delta t}
$$

position update：

$$
p_i^{n+1}=p_i^n+v_i^{n+1}\Delta t.
$$

k=245,c=110`# SILK 參考：silk.html 的執行語意、數學模型與 native 實作映射

查核日期：2026-12-15  
基準 branch：native-d3d11-foundation  
本次工作開始時 HEAD：505845fc0300279368707f86b781346e90d1b18a  
本次 native 實作對照 commit：e4c33656ac82c122c46cdc68dca646d7c2f1e8d0  
silk.html blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec

## 1. 證據範圍與判斷原則

本文件以指定 branch 的 silk.html 作為行為基準，並以同一 branch 的 C／HLSL 原始碼核對 native 實作映射。原始頁面自製程式碼位於 Three.js r174 bundle 之後；bundle 是第三方引擎，不把其內部實作誤稱為 silk 的演算法。

原始頁面自製程式的責任分為：

1. **CPU 建模**：建立 profile、body／leg／stocking／briefs／skirt 幾何、triangle topology、UV、stitch graph、碰撞資料及 procedural texture。
2. **CPU 動態更新**：處理 ray picking、grab patch、絲襪彈簧／阻尼、碰撞、短裙 Verlet／PBD、頂點法線及 render mesh 更新。
3. **GPU 顯示**：執行 skin／stocking／briefs／skirt shader、透明混合、depth test、texture sampling 及 yarn shadow render pass。
4. **互動控制**：把滑鼠／觸控／鍵盤輸入轉換成 camera 或 garment state；UI 本身不是幾何或物理模型。

這是原始程式的實際分工，不表示 CPU solver 是唯一正確選擇。native 專案可把計算搬到 GPU，但必須保留輸入、狀態轉移、約束順序、碰撞條件及輸出幾何的可觀察效果；僅有「同樣使用 spring」或「同樣有 collision」不足以證明等價。

### 1.1 本專案範圍優先於 HTML 功能清單

本專案要求固定採用墨黑 120D、原始預設彈性、原始預設短裙樣式；不提供材質／設置選單，不移植手模型，不做 tear、hole、undo、repair、梯度破損或修補，不播放背景音樂。這些是 native 專案的明確範圍限制，不是對 HTML 原始行為的描述。

原始 HTML 的初始絲襪 denier 是 20、elastic 是 65，並可由 UI 改變；本專案的 120D 是明確目標設定，不能把 HTML 初始 20D 誤認為本專案目標。原始頁面的背景音樂與 cloth sound effects 是不同子系統；去除背景音樂不代表必須移植或刪除音效系統。clothSound 的 drag／contact cue 與 playMusic 的背景音樂播放路徑應分別處理；tear 專用 rip cue 隨 tear 功能一併排除。

相機操作亦有明確差異：原始 HTML 以右鍵進行 orbit；本專案要求按住右鍵時，沿 camera 水平／垂直方向平移視角。native 應保留可自由旋轉的 yaw／pitch，並依本專案規格實作右鍵 pan，而不是照搬 HTML 的右鍵 orbit。

## 2. 載入、初始化與幾何依賴

### 2.1 原始頁面啟動順序

原始頁面先建立 Three.js scene、orthographic camera、WebGL renderer、body group、共同 uniforms 與 procedural textile textures，再建立 profile／曲面函式及服裝幾何。依賴順序如下：

1. renderer、scene、camera、共同 shader source 與 texture。
2. profile、torso、pelvis、thigh 等 rest-surface 函式。
3. 兩腿 skin／stocking mesh 與 rise stitch topology。
4. yoke、pelvic saddle、briefs。
5. 從 briefs 與 stockings 建立 skirt collision hull。
6. skirt、pile shell、hem facing、waistband。
7. 建立 skirt simulation、初始化 constraints，並在重力下預模擬 208 個 1/90 秒步長。
8. 建立輔助 shadow resources 與互動控制，最後啟動 animation loop。

skirt collision hull 需要已建立的 briefs／stocking surface；skirt simulation 又需要 skirt render geometry 與 hull。這是資料相依，不是可任意調換的初始化清單。

### 2.2 Profile 與 Hermite interpolation

原始頁面以離散 landmark 表示腿部 profile、torso section、fold、leg opening 等曲線。對嚴格遞增節點 $`x_i`$、$`y_i`$，相鄰 secant slope：

$$
a_i=\frac{y_i-y_{i-1}}{x_i-x_{i-1}},\qquad
b_i=\frac{y_{i+1}-y_i}{x_{i+1}-x_i}.
$$

若 $`a_ib_i\leq0`$，內部 tangent 設為零；否則使用 weighted harmonic mean。令 $`h_0=x_i-x_{i-1}`$、$`h_1=x_{i+1}-x_i`$、$`w_0=2h_1+h_0`$、$`w_1=h_1+2h_0`$：

$$
m_i=\frac{w_0+w_1}{w_0/a_i+w_1/b_i}.
$$

在區間 $`i`$，令 $`h=x_{i+1}-x_i`$、$`t=clamp((x-x_i)/h,0,1)`$，cubic Hermite interpolation：

$$
\begin{aligned}
f(x)={}&(2t^3-3t^2+1)y_i+(t^3-2t^2+t)hm_i\\
&+(-2t^3+3t^2)y_{i+1}+(t^3-t^2)hm_{i+1}.
\end{aligned}
$$

端點 tangent 使用相鄰單側 secant；超出節點範圍時 clamp 到端點，不作外插。此法提供連續輪廓插值並抑制部分局部 overshoot；不能據此宣稱任意資料集都具有全域 monotonicity、最小曲率或真實解剖精度。

native **silk_geometry_sample_curve()** 以相同 harmonic-slope 原理直接計算當前區間 tangent，避免預先保存 slope table。兩者在有效、嚴格遞增 landmark 上的數學目標一致；實際浮點結果仍可能因計算順序與精度不同而略有差異。

### 2.3 Smoothstep、Gaussian 與網格法線

當 $`b>a`$，cubic smoothstep 定義為：

$$
t=clamp\left(\frac{x-a}{b-a},0,1\right),\qquad S(a,b,x)=t^2(3-2t).
$$

其兩端一階導數為零，適合混合曲面、限制區域影響或淡化材質細節。呼叫端必須確保 $`b-a`$ 非零。局部形狀使用 Gaussian 權重：

$$
G(x;c,w)=\exp\left(-\left(\frac{x-c}{w}\right)^2\right),\qquad w>0.
$$

腿部 grid 使用 $`U=128`$、$`V=140`$。每個 vertex 由 $`u=i/U`$、$`v=j/V`$ 取樣曲面；每個 quad 以固定對角線分成 triangles，索引為 $`(a,a+1,b+1)`$ 與 $`(a,b+1,b)`$，其中 $`a=j(U+1)+i`$、$`b=a+U+1`$。特定 medial saddle cells 不建立，避免與共同 saddle surface 重疊。

triangle 的未正規化 face normal：

$$
n_f=(p_1-p_0)\times(p_2-p_0).
$$

vertex normal 是 incident face normals 的總和再正規化。這是 area-weighted normal（cross-product 長度等於平行四邊形面積），不是對各 face unit normal 做等權平均。週期 UV seam 的兩端 normal 相加後共用，但 vertex position 與 UV chart 不合併。同一物理位置可因 UV chart 不同而有多個 render vertices；若物理更新只改其中一份，rise seam 便會裂開。

對非退化 triangle，hit point 的 barycentric representation：

$$
p=\lambda_0p_0+\lambda_1p_1+\lambda_2p_2,\quad
\lambda_0+\lambda_1+\lambda_2=1,\quad \lambda_i\geq0.
$$

$`\lambda_i`$ 是 barycentric weights，可將 hit point 映射至來源 surface 或 simulation nodes。若 triangle 退化，權重不再有唯一解；必須拒絕 mapping 或使用明確 fallback。

## 3. 身體、絲襪與 rise seam

腿部截面由 profile 半寬、前／後深度與 leg center 組成，再疊加 knee、tendon、calf、hamstring、thigh plane、inner-thigh、inguinal、posterior seat 等局部 Gaussian／smoothstep 形狀。pelvis 由 torso sections 與局部形狀場組合。這些位移在幾何建立時完成，不是 shader 顏色假象。

絲襪與 briefs 的 fit、collider radial profile 及 skirt hull 都依賴同一 rest surface。因此幾何改動若只更新可見 mesh，卻不更新碰撞或 attachment 基準資料，互動結果就會與畫面脫節。

每條腿各有一張 stocking UV chart。兩張 chart 在 rise 處的部分 vertices 具有相同 rest position，但不是同一個 vertex index。原始 HTML 以位置量化 key（各分量乘 10^5 後 round）建立 stitch representative，並為每個代表點保存 UV-chart copies、相鄰代表點 adjacency、incident faces（供 area-weighted normal reconstruction）。

rise patch 沿 adjacency graph 做 breadth-first traversal，並以代表點而不是每個 UV duplicate vertex 作物理節點。更新代表點後，所有 copies 必須同步位置；joined normals 則由相關 faces 的 cross-products 加總。這是縫合接縫的物理連續性與視覺法線連續性兩個獨立條件。

native **silk_stitch_build()** 將位置 hash、edge deduplication、adjacency ranges 與 face lists 預先建好。hash key 的量化精度是一項幾何判定容差；不能把量化相等當成數學上的精確位置相等。

原始頁面每個 stocking vertex 保存 rest position、rest wale direction、stretch 及 rise chart 座標。rest wale 是沿高度方向的 rest tangent；rise 區域混合到共同 chart 方向，避免跨接縫時紗線方向翻轉。native **SilkStockAttribute** 同樣保存 **rest_wale** 與 **rise_weave**，這些屬性必須與 rest geometry 參數化一致。

## 4. 材質貼圖與 120D 墨黑絲襪

### 4.1 Procedural texture

原始頁面以 Canvas 2D 在 CPU 產生 tile，再建立 CanvasTexture 並上傳 GPU。主要材質 tile 使用 RepeatWrapping；anisotropy 受硬體上限裁切。魚網、蕾絲、tartan、brushed wool 是不同的 procedural texture generation，不是每個 fragment 即時重新畫出圖案。

本專案只需保留墨黑絲襪與預設墨黑雙線百褶短裙所需的貼圖／材質資料。魚網、蕾絲、其他顏色、其他裙料及 UI swatches 均非必要。短裙 brushed-wool tile 為 512×512 texels，使用固定 seed 的 pseudo-random sequence，繪製 17,500 條 fibre strokes；最後 1,250 條採較長、較亮的 raised-fibre 分布。native **silk_wool_generate()** 保留相同 tile 尺寸、seed 與纖維數量等核心生成語意。

### 4.2 Denier、coverage 與 stretch retention

原始 stocking shader 先依 denier 建立 base coverage：

$$
b=0.246+0.0060d
$$

其中 $`d`$ 為 denier。再依表面與視線夾角補償斜視 coverage：

$$
\rho_0=1-(1-b)^{1/\max(0.20,|n\cdot v|^{0.71})}.
$$

這是畫面 coverage model，不是實際紗線密度的微觀物理定律。當 $`d=120`$ 時，$`b=0.966`$；120D 的高 coverage 由 shader 模型直接決定，並非單純把黑色 RGB 加深。

拉伸保留率：

$$
r(e)=\frac{1}{1+2.65\,clamp(e,0,5)}
$$

普通絲襪使用 thin-sheet coverage 轉換：

$$
\rho_s=1-(1-clamp(\tilde\rho,0.001,0.992))^{r(e)}.
$$

再加入 stretched-knit contribution：

$$
\rho_f=\rho_s+0.094K(1-r(e))\sqrt{r(e)}
$$

其中 $`K`$ 是 stretched-knit signal；最終 alpha 受 0…0.98 限制，並乘上 surviving-yarn integrity。patterned branch 使用另一個 yarn-coverage 模型，但本專案固定 plain black stocking，不需要 patterned material 分支。

native **stocking.hlsl** 將 denier 固定為 120，並保留相同 base coverage、view-angle compensation、retention 與 knit-detail attenuation 概念。要注意 stretch attribute 的定義：原始 HTML 以局部 area ratio、axial ratio 與 anchor load 組合；native vertex shader 以相鄰方向長度比的最大值形成 elongation。兩者不是相同數學量，不能只因都叫 stretch 就宣稱完全相同。應以 shader 實際使用的 $`e`$ 值及 coverage 輸出為比較對象。

### 4.3 Knit filtering 與 anisotropic reflection

絲襪 knit pattern 由週期 band、loop、slub、wale 等訊號組成。高頻細節使用 screen-space derivative：

$$
B(q)=\cos(2\pi q)\exp(-3.2\,fwidth(q)^2).
$$

fwidth(q) 近似 fragment 在螢幕 x、y 方向的變化總量；當週期頻率超過 pixel sampling 能力時，exponential term 降低細節強度，以減少 aliasing／moiré。這不是 mipmapping 的替代品，而是針對 procedural frequency 的 footprint attenuation。

各向異性 yarn reflection 使用 wale／course tangent frame。令 $`N`$ 為表面法線、$`V`$ 為視線方向、$`L`$ 為光線方向、$`H=normalize(L+V)`$；$`W`$ 是投影到切平面的 wale direction，$`T=W\times N`$。strip lobe：

$$
s=\left(\frac{H\cdot T}{w},\frac{H\cdot W}{\ell}\right),\qquad
R=\exp(-s\cdot s)S(-0.15,0.30,N\cdot L)S(0.16,0.70,N\cdot H).
$$

$`w`$ 與 $`\ell`$ 分別控制 course、wale 方向的 lobe width。這是沿紗線方向拉長的高光，不等同 isotropic Phong highlight。normal、wale 與 tangent frame 若未保持一致，高光會在 UV seam 或拉伸時跳動。

### 4.4 Transparency 與 draw order

原始 stockings 是 transparent、DoubleSide、depthWrite=false；兩腿依 camera angle 調整 renderOrder。`createLeg(-1)` 建立 side=-1（`legs[0]`），`createLeg(1)` 建立 side=+1（`legs[1]`）。`positionCamera()` 以 `rightIsNear = 0.78 sin(yaw) + 0.10 cos(yaw) > 0` 判斷：條件成立時 side=-1 的 `renderOrder=1`、side=+1 的 `renderOrder=2`；否則交換。Three.js transparent list 按 `renderOrder` 升序，因此較遠腿先畫、較近腿後畫。這是 per-object/per-leg ordering，不是 mesh triangles 的逐三角形排序或 OIT。

native D3D11 需明確設定 blend state、depth-stencil state、rasterizer 與 draw order。透明面不寫 depth 的效果，不能以一般 opaque depth-write state 代替。native 已複製同一 yaw 判斷式，以每腿 index ranges 保留遠腿先、近腿後；每條腿再先使用 `D3D11_CULL_FRONT`（剔除 front faces，留下 back faces），再使用 `D3D11_CULL_BACK`（留下 front faces）各提交一次。兩個 state 使用 `FrontCounterClockwise=FALSE`，固定 D3D11 render-target winding convention。`stocking.hlsl` 的 `normal_light` 依 `dot(normal, view_direction)` 將法線轉向視線，因此兩 pass 共用同一 shader；alpha blending、LESS_EQUAL depth test、depth-write disabled 均維持不變。每條腿的兩個 pass 連續提交後才畫下一腿，對應 Three.js `renderObject()` 的 BackSide pass 再 FrontSide pass。這只補齊 per-leg object order 與 per-object two-sided passes，不是 per-triangle sorting 或 OIT；透明重疊結果仍須在 D3D11 runtime 逐 yaw/pitch 驗證。

## 5. Stocking drag 的輸入與物理狀態

### 5.1 Picking 與 mapping

原始頁面將 pointer client coordinates 轉成 normalized device coordinates，再由 camera raycast scene meshes。最近的可抓 hit 必須是有效 stocking surface；若前方 hit 是 skin／briefs，不能穿透它去抓後方絲襪。hit triangle 透過 barycentric weights 轉成 surface anchor，再建立 drag patch。

一般 leg patch 的影響區域以環向 model-space 距離與垂直距離形成橢圓支撐範圍。令正規化距離為 $`d_i`$，只納入 $`d_i<1`$ 的 nodes，位置權重：

$$
w_i=(1-d_i)^{2.35}.
$$

load weight 使用較緩的 exponent 1.35。rise patch 則沿 stitch adjacency graph 搜尋代表點，並限制在相同 normalized spatial support 內。普通 patch 以 chart vertices／quads 為主，rise patch 以 sewn representatives 為主，兩者不是同一種拓樸。

### 5.2 Camera-facing drag plane

拖曳不是直接改 UV，也不是沿皮膚 normal 拉動。初始 hit point 定義 camera-facing plane；pointer ray 與此 plane 相交，交點相對初始 anchor 的位移形成 world-space delta，再轉為 body local space。這使拖曳方向與視角一致。

為避免 pointer 深度漂移，plane normal 必須固定於 drag 開始時的 camera orientation；若每次 pointermove 都重建 plane，camera 或 pointer 的細微變化會改變 anchor mapping。

### 5.3 Spring、damping 與鄰接耦合

HTML 普通 patch 對每個 node 計算 target spring 與四鄰接 coupling。令 $`d_i`$ 為相對 rest displacement、$`f`$ 為 target displacement、$`w_i`$ 為 patch weight、$`N(i)`$ 為有效鄰接集合：

$$
F_i=k(w_i f-d_i)+c\sum_{j\in N(i)}(d_j-d_i).
$$

velocity update：

$$
v_i^{n+1}=\left(v_i^n+F_i\Delta t\right)e^{-\gamma\Delta t}
$$

position update：

$$
p_i^{n+1}=p_i^n+v_i^{n+1}\Delta t.
$$

 下約為 `# SILK 參考：silk.html 的執行語意、數學模型與 native 實作映射

查核日期：2026-12-15  
基準 branch：native-d3d11-foundation  
本次工作開始時 HEAD：505845fc0300279368707f86b781346e90d1b18a  
本次 native 實作對照 commit：e4c33656ac82c122c46cdc68dca646d7c2f1e8d0  
silk.html blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec

## 1. 證據範圍與判斷原則

本文件以指定 branch 的 silk.html 作為行為基準，並以同一 branch 的 C／HLSL 原始碼核對 native 實作映射。原始頁面自製程式碼位於 Three.js r174 bundle 之後；bundle 是第三方引擎，不把其內部實作誤稱為 silk 的演算法。

原始頁面自製程式的責任分為：

1. **CPU 建模**：建立 profile、body／leg／stocking／briefs／skirt 幾何、triangle topology、UV、stitch graph、碰撞資料及 procedural texture。
2. **CPU 動態更新**：處理 ray picking、grab patch、絲襪彈簧／阻尼、碰撞、短裙 Verlet／PBD、頂點法線及 render mesh 更新。
3. **GPU 顯示**：執行 skin／stocking／briefs／skirt shader、透明混合、depth test、texture sampling 及 yarn shadow render pass。
4. **互動控制**：把滑鼠／觸控／鍵盤輸入轉換成 camera 或 garment state；UI 本身不是幾何或物理模型。

這是原始程式的實際分工，不表示 CPU solver 是唯一正確選擇。native 專案可把計算搬到 GPU，但必須保留輸入、狀態轉移、約束順序、碰撞條件及輸出幾何的可觀察效果；僅有「同樣使用 spring」或「同樣有 collision」不足以證明等價。

### 1.1 本專案範圍優先於 HTML 功能清單

本專案要求固定採用墨黑 120D、原始預設彈性、原始預設短裙樣式；不提供材質／設置選單，不移植手模型，不做 tear、hole、undo、repair、梯度破損或修補，不播放背景音樂。這些是 native 專案的明確範圍限制，不是對 HTML 原始行為的描述。

原始 HTML 的初始絲襪 denier 是 20、elastic 是 65，並可由 UI 改變；本專案的 120D 是明確目標設定，不能把 HTML 初始 20D 誤認為本專案目標。原始頁面的背景音樂與 cloth sound effects 是不同子系統；去除背景音樂不代表必須移植或刪除音效系統。clothSound 的 drag／contact cue 與 playMusic 的背景音樂播放路徑應分別處理；tear 專用 rip cue 隨 tear 功能一併排除。

相機操作亦有明確差異：原始 HTML 以右鍵進行 orbit；本專案要求按住右鍵時，沿 camera 水平／垂直方向平移視角。native 應保留可自由旋轉的 yaw／pitch，並依本專案規格實作右鍵 pan，而不是照搬 HTML 的右鍵 orbit。

## 2. 載入、初始化與幾何依賴

### 2.1 原始頁面啟動順序

原始頁面先建立 Three.js scene、orthographic camera、WebGL renderer、body group、共同 uniforms 與 procedural textile textures，再建立 profile／曲面函式及服裝幾何。依賴順序如下：

1. renderer、scene、camera、共同 shader source 與 texture。
2. profile、torso、pelvis、thigh 等 rest-surface 函式。
3. 兩腿 skin／stocking mesh 與 rise stitch topology。
4. yoke、pelvic saddle、briefs。
5. 從 briefs 與 stockings 建立 skirt collision hull。
6. skirt、pile shell、hem facing、waistband。
7. 建立 skirt simulation、初始化 constraints，並在重力下預模擬 208 個 1/90 秒步長。
8. 建立輔助 shadow resources 與互動控制，最後啟動 animation loop。

skirt collision hull 需要已建立的 briefs／stocking surface；skirt simulation 又需要 skirt render geometry 與 hull。這是資料相依，不是可任意調換的初始化清單。

### 2.2 Profile 與 Hermite interpolation

原始頁面以離散 landmark 表示腿部 profile、torso section、fold、leg opening 等曲線。對嚴格遞增節點 $`x_i`$、$`y_i`$，相鄰 secant slope：

$$
a_i=\frac{y_i-y_{i-1}}{x_i-x_{i-1}},\qquad
b_i=\frac{y_{i+1}-y_i}{x_{i+1}-x_i}.
$$

若 $`a_ib_i\leq0`$，內部 tangent 設為零；否則使用 weighted harmonic mean。令 $`h_0=x_i-x_{i-1}`$、$`h_1=x_{i+1}-x_i`$、$`w_0=2h_1+h_0`$、$`w_1=h_1+2h_0`$：

$$
m_i=\frac{w_0+w_1}{w_0/a_i+w_1/b_i}.
$$

在區間 $`i`$，令 $`h=x_{i+1}-x_i`$、$`t=clamp((x-x_i)/h,0,1)`$，cubic Hermite interpolation：

$$
\begin{aligned}
f(x)={}&(2t^3-3t^2+1)y_i+(t^3-2t^2+t)hm_i\\
&+(-2t^3+3t^2)y_{i+1}+(t^3-t^2)hm_{i+1}.
\end{aligned}
$$

端點 tangent 使用相鄰單側 secant；超出節點範圍時 clamp 到端點，不作外插。此法提供連續輪廓插值並抑制部分局部 overshoot；不能據此宣稱任意資料集都具有全域 monotonicity、最小曲率或真實解剖精度。

native **silk_geometry_sample_curve()** 以相同 harmonic-slope 原理直接計算當前區間 tangent，避免預先保存 slope table。兩者在有效、嚴格遞增 landmark 上的數學目標一致；實際浮點結果仍可能因計算順序與精度不同而略有差異。

### 2.3 Smoothstep、Gaussian 與網格法線

當 $`b>a`$，cubic smoothstep 定義為：

$$
t=clamp\left(\frac{x-a}{b-a},0,1\right),\qquad S(a,b,x)=t^2(3-2t).
$$

其兩端一階導數為零，適合混合曲面、限制區域影響或淡化材質細節。呼叫端必須確保 $`b-a`$ 非零。局部形狀使用 Gaussian 權重：

$$
G(x;c,w)=\exp\left(-\left(\frac{x-c}{w}\right)^2\right),\qquad w>0.
$$

腿部 grid 使用 $`U=128`$、$`V=140`$。每個 vertex 由 $`u=i/U`$、$`v=j/V`$ 取樣曲面；每個 quad 以固定對角線分成 triangles，索引為 $`(a,a+1,b+1)`$ 與 $`(a,b+1,b)`$，其中 $`a=j(U+1)+i`$、$`b=a+U+1`$。特定 medial saddle cells 不建立，避免與共同 saddle surface 重疊。

triangle 的未正規化 face normal：

$$
n_f=(p_1-p_0)\times(p_2-p_0).
$$

vertex normal 是 incident face normals 的總和再正規化。這是 area-weighted normal（cross-product 長度等於平行四邊形面積），不是對各 face unit normal 做等權平均。週期 UV seam 的兩端 normal 相加後共用，但 vertex position 與 UV chart 不合併。同一物理位置可因 UV chart 不同而有多個 render vertices；若物理更新只改其中一份，rise seam 便會裂開。

對非退化 triangle，hit point 的 barycentric representation：

$$
p=\lambda_0p_0+\lambda_1p_1+\lambda_2p_2,\quad
\lambda_0+\lambda_1+\lambda_2=1,\quad \lambda_i\geq0.
$$

$`\lambda_i`$ 是 barycentric weights，可將 hit point 映射至來源 surface 或 simulation nodes。若 triangle 退化，權重不再有唯一解；必須拒絕 mapping 或使用明確 fallback。

## 3. 身體、絲襪與 rise seam

腿部截面由 profile 半寬、前／後深度與 leg center 組成，再疊加 knee、tendon、calf、hamstring、thigh plane、inner-thigh、inguinal、posterior seat 等局部 Gaussian／smoothstep 形狀。pelvis 由 torso sections 與局部形狀場組合。這些位移在幾何建立時完成，不是 shader 顏色假象。

絲襪與 briefs 的 fit、collider radial profile 及 skirt hull 都依賴同一 rest surface。因此幾何改動若只更新可見 mesh，卻不更新碰撞或 attachment 基準資料，互動結果就會與畫面脫節。

每條腿各有一張 stocking UV chart。兩張 chart 在 rise 處的部分 vertices 具有相同 rest position，但不是同一個 vertex index。原始 HTML 以位置量化 key（各分量乘 10^5 後 round）建立 stitch representative，並為每個代表點保存 UV-chart copies、相鄰代表點 adjacency、incident faces（供 area-weighted normal reconstruction）。

rise patch 沿 adjacency graph 做 breadth-first traversal，並以代表點而不是每個 UV duplicate vertex 作物理節點。更新代表點後，所有 copies 必須同步位置；joined normals 則由相關 faces 的 cross-products 加總。這是縫合接縫的物理連續性與視覺法線連續性兩個獨立條件。

native **silk_stitch_build()** 將位置 hash、edge deduplication、adjacency ranges 與 face lists 預先建好。hash key 的量化精度是一項幾何判定容差；不能把量化相等當成數學上的精確位置相等。

原始頁面每個 stocking vertex 保存 rest position、rest wale direction、stretch 及 rise chart 座標。rest wale 是沿高度方向的 rest tangent；rise 區域混合到共同 chart 方向，避免跨接縫時紗線方向翻轉。native **SilkStockAttribute** 同樣保存 **rest_wale** 與 **rise_weave**，這些屬性必須與 rest geometry 參數化一致。

## 4. 材質貼圖與 120D 墨黑絲襪

### 4.1 Procedural texture

原始頁面以 Canvas 2D 在 CPU 產生 tile，再建立 CanvasTexture 並上傳 GPU。主要材質 tile 使用 RepeatWrapping；anisotropy 受硬體上限裁切。魚網、蕾絲、tartan、brushed wool 是不同的 procedural texture generation，不是每個 fragment 即時重新畫出圖案。

本專案只需保留墨黑絲襪與預設墨黑雙線百褶短裙所需的貼圖／材質資料。魚網、蕾絲、其他顏色、其他裙料及 UI swatches 均非必要。短裙 brushed-wool tile 為 512×512 texels，使用固定 seed 的 pseudo-random sequence，繪製 17,500 條 fibre strokes；最後 1,250 條採較長、較亮的 raised-fibre 分布。native **silk_wool_generate()** 保留相同 tile 尺寸、seed 與纖維數量等核心生成語意。

### 4.2 Denier、coverage 與 stretch retention

原始 stocking shader 先依 denier 建立 base coverage：

$$
b=0.246+0.0060d
$$

其中 $`d`$ 為 denier。再依表面與視線夾角補償斜視 coverage：

$$
\rho_0=1-(1-b)^{1/\max(0.20,|n\cdot v|^{0.71})}.
$$

這是畫面 coverage model，不是實際紗線密度的微觀物理定律。當 $`d=120`$ 時，$`b=0.966`$；120D 的高 coverage 由 shader 模型直接決定，並非單純把黑色 RGB 加深。

拉伸保留率：

$$
r(e)=\frac{1}{1+2.65\,clamp(e,0,5)}
$$

普通絲襪使用 thin-sheet coverage 轉換：

$$
\rho_s=1-(1-clamp(\tilde\rho,0.001,0.992))^{r(e)}.
$$

再加入 stretched-knit contribution：

$$
\rho_f=\rho_s+0.094K(1-r(e))\sqrt{r(e)}
$$

其中 $`K`$ 是 stretched-knit signal；最終 alpha 受 0…0.98 限制，並乘上 surviving-yarn integrity。patterned branch 使用另一個 yarn-coverage 模型，但本專案固定 plain black stocking，不需要 patterned material 分支。

native **stocking.hlsl** 將 denier 固定為 120，並保留相同 base coverage、view-angle compensation、retention 與 knit-detail attenuation 概念。要注意 stretch attribute 的定義：原始 HTML 以局部 area ratio、axial ratio 與 anchor load 組合；native vertex shader 以相鄰方向長度比的最大值形成 elongation。兩者不是相同數學量，不能只因都叫 stretch 就宣稱完全相同。應以 shader 實際使用的 $`e`$ 值及 coverage 輸出為比較對象。

### 4.3 Knit filtering 與 anisotropic reflection

絲襪 knit pattern 由週期 band、loop、slub、wale 等訊號組成。高頻細節使用 screen-space derivative：

$$
B(q)=\cos(2\pi q)\exp(-3.2\,fwidth(q)^2).
$$

fwidth(q) 近似 fragment 在螢幕 x、y 方向的變化總量；當週期頻率超過 pixel sampling 能力時，exponential term 降低細節強度，以減少 aliasing／moiré。這不是 mipmapping 的替代品，而是針對 procedural frequency 的 footprint attenuation。

各向異性 yarn reflection 使用 wale／course tangent frame。令 $`N`$ 為表面法線、$`V`$ 為視線方向、$`L`$ 為光線方向、$`H=normalize(L+V)`$；$`W`$ 是投影到切平面的 wale direction，$`T=W\times N`$。strip lobe：

$$
s=\left(\frac{H\cdot T}{w},\frac{H\cdot W}{\ell}\right),\qquad
R=\exp(-s\cdot s)S(-0.15,0.30,N\cdot L)S(0.16,0.70,N\cdot H).
$$

$`w`$ 與 $`\ell`$ 分別控制 course、wale 方向的 lobe width。這是沿紗線方向拉長的高光，不等同 isotropic Phong highlight。normal、wale 與 tangent frame 若未保持一致，高光會在 UV seam 或拉伸時跳動。

### 4.4 Transparency 與 draw order

原始 stockings 是 transparent、DoubleSide、depthWrite=false；兩腿依 camera angle 調整 renderOrder。`createLeg(-1)` 建立 side=-1（`legs[0]`），`createLeg(1)` 建立 side=+1（`legs[1]`）。`positionCamera()` 以 `rightIsNear = 0.78 sin(yaw) + 0.10 cos(yaw) > 0` 判斷：條件成立時 side=-1 的 `renderOrder=1`、side=+1 的 `renderOrder=2`；否則交換。Three.js transparent list 按 `renderOrder` 升序，因此較遠腿先畫、較近腿後畫。這是 per-object/per-leg ordering，不是 mesh triangles 的逐三角形排序或 OIT。

native D3D11 需明確設定 blend state、depth-stencil state、rasterizer 與 draw order。透明面不寫 depth 的效果，不能以一般 opaque depth-write state 代替。native 已複製同一 yaw 判斷式，以每腿 index ranges 保留遠腿先、近腿後；每條腿再先使用 `D3D11_CULL_FRONT`（剔除 front faces，留下 back faces），再使用 `D3D11_CULL_BACK`（留下 front faces）各提交一次。兩個 state 使用 `FrontCounterClockwise=FALSE`，固定 D3D11 render-target winding convention。`stocking.hlsl` 的 `normal_light` 依 `dot(normal, view_direction)` 將法線轉向視線，因此兩 pass 共用同一 shader；alpha blending、LESS_EQUAL depth test、depth-write disabled 均維持不變。每條腿的兩個 pass 連續提交後才畫下一腿，對應 Three.js `renderObject()` 的 BackSide pass 再 FrontSide pass。這只補齊 per-leg object order 與 per-object two-sided passes，不是 per-triangle sorting 或 OIT；透明重疊結果仍須在 D3D11 runtime 逐 yaw/pitch 驗證。

## 5. Stocking drag 的輸入與物理狀態

### 5.1 Picking 與 mapping

原始頁面將 pointer client coordinates 轉成 normalized device coordinates，再由 camera raycast scene meshes。最近的可抓 hit 必須是有效 stocking surface；若前方 hit 是 skin／briefs，不能穿透它去抓後方絲襪。hit triangle 透過 barycentric weights 轉成 surface anchor，再建立 drag patch。

一般 leg patch 的影響區域以環向 model-space 距離與垂直距離形成橢圓支撐範圍。令正規化距離為 $`d_i`$，只納入 $`d_i<1`$ 的 nodes，位置權重：

$$
w_i=(1-d_i)^{2.35}.
$$

load weight 使用較緩的 exponent 1.35。rise patch 則沿 stitch adjacency graph 搜尋代表點，並限制在相同 normalized spatial support 內。普通 patch 以 chart vertices／quads 為主，rise patch 以 sewn representatives 為主，兩者不是同一種拓樸。

### 5.2 Camera-facing drag plane

拖曳不是直接改 UV，也不是沿皮膚 normal 拉動。初始 hit point 定義 camera-facing plane；pointer ray 與此 plane 相交，交點相對初始 anchor 的位移形成 world-space delta，再轉為 body local space。這使拖曳方向與視角一致。

為避免 pointer 深度漂移，plane normal 必須固定於 drag 開始時的 camera orientation；若每次 pointermove 都重建 plane，camera 或 pointer 的細微變化會改變 anchor mapping。

### 5.3 Spring、damping 與鄰接耦合

HTML 普通 patch 對每個 node 計算 target spring 與四鄰接 coupling。令 $`d_i`$ 為相對 rest displacement、$`f`$ 為 target displacement、$`w_i`$ 為 patch weight、$`N(i)`$ 為有效鄰接集合：

$$
F_i=k(w_i f-d_i)+c\sum_{j\in N(i)}(d_j-d_i).
$$

velocity update：

$$
v_i^{n+1}=\left(v_i^n+F_i\Delta t\right)e^{-\gamma\Delta t}
$$

position update：

$$
p_i^{n+1}=p_i^n+v_i^{n+1}\Delta t.
$$

67.08`# SILK 參考：silk.html 的執行語意、數學模型與 native 實作映射

查核日期：2026-12-15  
基準 branch：native-d3d11-foundation  
本次工作開始時 HEAD：505845fc0300279368707f86b781346e90d1b18a  
本次 native 實作對照 commit：e4c33656ac82c122c46cdc68dca646d7c2f1e8d0  
silk.html blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec

## 1. 證據範圍與判斷原則

本文件以指定 branch 的 silk.html 作為行為基準，並以同一 branch 的 C／HLSL 原始碼核對 native 實作映射。原始頁面自製程式碼位於 Three.js r174 bundle 之後；bundle 是第三方引擎，不把其內部實作誤稱為 silk 的演算法。

原始頁面自製程式的責任分為：

1. **CPU 建模**：建立 profile、body／leg／stocking／briefs／skirt 幾何、triangle topology、UV、stitch graph、碰撞資料及 procedural texture。
2. **CPU 動態更新**：處理 ray picking、grab patch、絲襪彈簧／阻尼、碰撞、短裙 Verlet／PBD、頂點法線及 render mesh 更新。
3. **GPU 顯示**：執行 skin／stocking／briefs／skirt shader、透明混合、depth test、texture sampling 及 yarn shadow render pass。
4. **互動控制**：把滑鼠／觸控／鍵盤輸入轉換成 camera 或 garment state；UI 本身不是幾何或物理模型。

這是原始程式的實際分工，不表示 CPU solver 是唯一正確選擇。native 專案可把計算搬到 GPU，但必須保留輸入、狀態轉移、約束順序、碰撞條件及輸出幾何的可觀察效果；僅有「同樣使用 spring」或「同樣有 collision」不足以證明等價。

### 1.1 本專案範圍優先於 HTML 功能清單

本專案要求固定採用墨黑 120D、原始預設彈性、原始預設短裙樣式；不提供材質／設置選單，不移植手模型，不做 tear、hole、undo、repair、梯度破損或修補，不播放背景音樂。這些是 native 專案的明確範圍限制，不是對 HTML 原始行為的描述。

原始 HTML 的初始絲襪 denier 是 20、elastic 是 65，並可由 UI 改變；本專案的 120D 是明確目標設定，不能把 HTML 初始 20D 誤認為本專案目標。原始頁面的背景音樂與 cloth sound effects 是不同子系統；去除背景音樂不代表必須移植或刪除音效系統。clothSound 的 drag／contact cue 與 playMusic 的背景音樂播放路徑應分別處理；tear 專用 rip cue 隨 tear 功能一併排除。

相機操作亦有明確差異：原始 HTML 以右鍵進行 orbit；本專案要求按住右鍵時，沿 camera 水平／垂直方向平移視角。native 應保留可自由旋轉的 yaw／pitch，並依本專案規格實作右鍵 pan，而不是照搬 HTML 的右鍵 orbit。

## 2. 載入、初始化與幾何依賴

### 2.1 原始頁面啟動順序

原始頁面先建立 Three.js scene、orthographic camera、WebGL renderer、body group、共同 uniforms 與 procedural textile textures，再建立 profile／曲面函式及服裝幾何。依賴順序如下：

1. renderer、scene、camera、共同 shader source 與 texture。
2. profile、torso、pelvis、thigh 等 rest-surface 函式。
3. 兩腿 skin／stocking mesh 與 rise stitch topology。
4. yoke、pelvic saddle、briefs。
5. 從 briefs 與 stockings 建立 skirt collision hull。
6. skirt、pile shell、hem facing、waistband。
7. 建立 skirt simulation、初始化 constraints，並在重力下預模擬 208 個 1/90 秒步長。
8. 建立輔助 shadow resources 與互動控制，最後啟動 animation loop。

skirt collision hull 需要已建立的 briefs／stocking surface；skirt simulation 又需要 skirt render geometry 與 hull。這是資料相依，不是可任意調換的初始化清單。

### 2.2 Profile 與 Hermite interpolation

原始頁面以離散 landmark 表示腿部 profile、torso section、fold、leg opening 等曲線。對嚴格遞增節點 $`x_i`$、$`y_i`$，相鄰 secant slope：

$$
a_i=\frac{y_i-y_{i-1}}{x_i-x_{i-1}},\qquad
b_i=\frac{y_{i+1}-y_i}{x_{i+1}-x_i}.
$$

若 $`a_ib_i\leq0`$，內部 tangent 設為零；否則使用 weighted harmonic mean。令 $`h_0=x_i-x_{i-1}`$、$`h_1=x_{i+1}-x_i`$、$`w_0=2h_1+h_0`$、$`w_1=h_1+2h_0`$：

$$
m_i=\frac{w_0+w_1}{w_0/a_i+w_1/b_i}.
$$

在區間 $`i`$，令 $`h=x_{i+1}-x_i`$、$`t=clamp((x-x_i)/h,0,1)`$，cubic Hermite interpolation：

$$
\begin{aligned}
f(x)={}&(2t^3-3t^2+1)y_i+(t^3-2t^2+t)hm_i\\
&+(-2t^3+3t^2)y_{i+1}+(t^3-t^2)hm_{i+1}.
\end{aligned}
$$

端點 tangent 使用相鄰單側 secant；超出節點範圍時 clamp 到端點，不作外插。此法提供連續輪廓插值並抑制部分局部 overshoot；不能據此宣稱任意資料集都具有全域 monotonicity、最小曲率或真實解剖精度。

native **silk_geometry_sample_curve()** 以相同 harmonic-slope 原理直接計算當前區間 tangent，避免預先保存 slope table。兩者在有效、嚴格遞增 landmark 上的數學目標一致；實際浮點結果仍可能因計算順序與精度不同而略有差異。

### 2.3 Smoothstep、Gaussian 與網格法線

當 $`b>a`$，cubic smoothstep 定義為：

$$
t=clamp\left(\frac{x-a}{b-a},0,1\right),\qquad S(a,b,x)=t^2(3-2t).
$$

其兩端一階導數為零，適合混合曲面、限制區域影響或淡化材質細節。呼叫端必須確保 $`b-a`$ 非零。局部形狀使用 Gaussian 權重：

$$
G(x;c,w)=\exp\left(-\left(\frac{x-c}{w}\right)^2\right),\qquad w>0.
$$

腿部 grid 使用 $`U=128`$、$`V=140`$。每個 vertex 由 $`u=i/U`$、$`v=j/V`$ 取樣曲面；每個 quad 以固定對角線分成 triangles，索引為 $`(a,a+1,b+1)`$ 與 $`(a,b+1,b)`$，其中 $`a=j(U+1)+i`$、$`b=a+U+1`$。特定 medial saddle cells 不建立，避免與共同 saddle surface 重疊。

triangle 的未正規化 face normal：

$$
n_f=(p_1-p_0)\times(p_2-p_0).
$$

vertex normal 是 incident face normals 的總和再正規化。這是 area-weighted normal（cross-product 長度等於平行四邊形面積），不是對各 face unit normal 做等權平均。週期 UV seam 的兩端 normal 相加後共用，但 vertex position 與 UV chart 不合併。同一物理位置可因 UV chart 不同而有多個 render vertices；若物理更新只改其中一份，rise seam 便會裂開。

對非退化 triangle，hit point 的 barycentric representation：

$$
p=\lambda_0p_0+\lambda_1p_1+\lambda_2p_2,\quad
\lambda_0+\lambda_1+\lambda_2=1,\quad \lambda_i\geq0.
$$

$`\lambda_i`$ 是 barycentric weights，可將 hit point 映射至來源 surface 或 simulation nodes。若 triangle 退化，權重不再有唯一解；必須拒絕 mapping 或使用明確 fallback。

## 3. 身體、絲襪與 rise seam

腿部截面由 profile 半寬、前／後深度與 leg center 組成，再疊加 knee、tendon、calf、hamstring、thigh plane、inner-thigh、inguinal、posterior seat 等局部 Gaussian／smoothstep 形狀。pelvis 由 torso sections 與局部形狀場組合。這些位移在幾何建立時完成，不是 shader 顏色假象。

絲襪與 briefs 的 fit、collider radial profile 及 skirt hull 都依賴同一 rest surface。因此幾何改動若只更新可見 mesh，卻不更新碰撞或 attachment 基準資料，互動結果就會與畫面脫節。

每條腿各有一張 stocking UV chart。兩張 chart 在 rise 處的部分 vertices 具有相同 rest position，但不是同一個 vertex index。原始 HTML 以位置量化 key（各分量乘 10^5 後 round）建立 stitch representative，並為每個代表點保存 UV-chart copies、相鄰代表點 adjacency、incident faces（供 area-weighted normal reconstruction）。

rise patch 沿 adjacency graph 做 breadth-first traversal，並以代表點而不是每個 UV duplicate vertex 作物理節點。更新代表點後，所有 copies 必須同步位置；joined normals 則由相關 faces 的 cross-products 加總。這是縫合接縫的物理連續性與視覺法線連續性兩個獨立條件。

native **silk_stitch_build()** 將位置 hash、edge deduplication、adjacency ranges 與 face lists 預先建好。hash key 的量化精度是一項幾何判定容差；不能把量化相等當成數學上的精確位置相等。

原始頁面每個 stocking vertex 保存 rest position、rest wale direction、stretch 及 rise chart 座標。rest wale 是沿高度方向的 rest tangent；rise 區域混合到共同 chart 方向，避免跨接縫時紗線方向翻轉。native **SilkStockAttribute** 同樣保存 **rest_wale** 與 **rise_weave**，這些屬性必須與 rest geometry 參數化一致。

## 4. 材質貼圖與 120D 墨黑絲襪

### 4.1 Procedural texture

原始頁面以 Canvas 2D 在 CPU 產生 tile，再建立 CanvasTexture 並上傳 GPU。主要材質 tile 使用 RepeatWrapping；anisotropy 受硬體上限裁切。魚網、蕾絲、tartan、brushed wool 是不同的 procedural texture generation，不是每個 fragment 即時重新畫出圖案。

本專案只需保留墨黑絲襪與預設墨黑雙線百褶短裙所需的貼圖／材質資料。魚網、蕾絲、其他顏色、其他裙料及 UI swatches 均非必要。短裙 brushed-wool tile 為 512×512 texels，使用固定 seed 的 pseudo-random sequence，繪製 17,500 條 fibre strokes；最後 1,250 條採較長、較亮的 raised-fibre 分布。native **silk_wool_generate()** 保留相同 tile 尺寸、seed 與纖維數量等核心生成語意。

### 4.2 Denier、coverage 與 stretch retention

原始 stocking shader 先依 denier 建立 base coverage：

$$
b=0.246+0.0060d
$$

其中 $`d`$ 為 denier。再依表面與視線夾角補償斜視 coverage：

$$
\rho_0=1-(1-b)^{1/\max(0.20,|n\cdot v|^{0.71})}.
$$

這是畫面 coverage model，不是實際紗線密度的微觀物理定律。當 $`d=120`$ 時，$`b=0.966`$；120D 的高 coverage 由 shader 模型直接決定，並非單純把黑色 RGB 加深。

拉伸保留率：

$$
r(e)=\frac{1}{1+2.65\,clamp(e,0,5)}
$$

普通絲襪使用 thin-sheet coverage 轉換：

$$
\rho_s=1-(1-clamp(\tilde\rho,0.001,0.992))^{r(e)}.
$$

再加入 stretched-knit contribution：

$$
\rho_f=\rho_s+0.094K(1-r(e))\sqrt{r(e)}
$$

其中 $`K`$ 是 stretched-knit signal；最終 alpha 受 0…0.98 限制，並乘上 surviving-yarn integrity。patterned branch 使用另一個 yarn-coverage 模型，但本專案固定 plain black stocking，不需要 patterned material 分支。

native **stocking.hlsl** 將 denier 固定為 120，並保留相同 base coverage、view-angle compensation、retention 與 knit-detail attenuation 概念。要注意 stretch attribute 的定義：原始 HTML 以局部 area ratio、axial ratio 與 anchor load 組合；native vertex shader 以相鄰方向長度比的最大值形成 elongation。兩者不是相同數學量，不能只因都叫 stretch 就宣稱完全相同。應以 shader 實際使用的 $`e`$ 值及 coverage 輸出為比較對象。

### 4.3 Knit filtering 與 anisotropic reflection

絲襪 knit pattern 由週期 band、loop、slub、wale 等訊號組成。高頻細節使用 screen-space derivative：

$$
B(q)=\cos(2\pi q)\exp(-3.2\,fwidth(q)^2).
$$

fwidth(q) 近似 fragment 在螢幕 x、y 方向的變化總量；當週期頻率超過 pixel sampling 能力時，exponential term 降低細節強度，以減少 aliasing／moiré。這不是 mipmapping 的替代品，而是針對 procedural frequency 的 footprint attenuation。

各向異性 yarn reflection 使用 wale／course tangent frame。令 $`N`$ 為表面法線、$`V`$ 為視線方向、$`L`$ 為光線方向、$`H=normalize(L+V)`$；$`W`$ 是投影到切平面的 wale direction，$`T=W\times N`$。strip lobe：

$$
s=\left(\frac{H\cdot T}{w},\frac{H\cdot W}{\ell}\right),\qquad
R=\exp(-s\cdot s)S(-0.15,0.30,N\cdot L)S(0.16,0.70,N\cdot H).
$$

$`w`$ 與 $`\ell`$ 分別控制 course、wale 方向的 lobe width。這是沿紗線方向拉長的高光，不等同 isotropic Phong highlight。normal、wale 與 tangent frame 若未保持一致，高光會在 UV seam 或拉伸時跳動。

### 4.4 Transparency 與 draw order

原始 stockings 是 transparent、DoubleSide、depthWrite=false；兩腿依 camera angle 調整 renderOrder。`createLeg(-1)` 建立 side=-1（`legs[0]`），`createLeg(1)` 建立 side=+1（`legs[1]`）。`positionCamera()` 以 `rightIsNear = 0.78 sin(yaw) + 0.10 cos(yaw) > 0` 判斷：條件成立時 side=-1 的 `renderOrder=1`、side=+1 的 `renderOrder=2`；否則交換。Three.js transparent list 按 `renderOrder` 升序，因此較遠腿先畫、較近腿後畫。這是 per-object/per-leg ordering，不是 mesh triangles 的逐三角形排序或 OIT。

native D3D11 需明確設定 blend state、depth-stencil state、rasterizer 與 draw order。透明面不寫 depth 的效果，不能以一般 opaque depth-write state 代替。native 已複製同一 yaw 判斷式，以每腿 index ranges 保留遠腿先、近腿後；每條腿再先使用 `D3D11_CULL_FRONT`（剔除 front faces，留下 back faces），再使用 `D3D11_CULL_BACK`（留下 front faces）各提交一次。兩個 state 使用 `FrontCounterClockwise=FALSE`，固定 D3D11 render-target winding convention。`stocking.hlsl` 的 `normal_light` 依 `dot(normal, view_direction)` 將法線轉向視線，因此兩 pass 共用同一 shader；alpha blending、LESS_EQUAL depth test、depth-write disabled 均維持不變。每條腿的兩個 pass 連續提交後才畫下一腿，對應 Three.js `renderObject()` 的 BackSide pass 再 FrontSide pass。這只補齊 per-leg object order 與 per-object two-sided passes，不是 per-triangle sorting 或 OIT；透明重疊結果仍須在 D3D11 runtime 逐 yaw/pitch 驗證。

## 5. Stocking drag 的輸入與物理狀態

### 5.1 Picking 與 mapping

原始頁面將 pointer client coordinates 轉成 normalized device coordinates，再由 camera raycast scene meshes。最近的可抓 hit 必須是有效 stocking surface；若前方 hit 是 skin／briefs，不能穿透它去抓後方絲襪。hit triangle 透過 barycentric weights 轉成 surface anchor，再建立 drag patch。

一般 leg patch 的影響區域以環向 model-space 距離與垂直距離形成橢圓支撐範圍。令正規化距離為 $`d_i`$，只納入 $`d_i<1`$ 的 nodes，位置權重：

$$
w_i=(1-d_i)^{2.35}.
$$

load weight 使用較緩的 exponent 1.35。rise patch 則沿 stitch adjacency graph 搜尋代表點，並限制在相同 normalized spatial support 內。普通 patch 以 chart vertices／quads 為主，rise patch 以 sewn representatives 為主，兩者不是同一種拓樸。

### 5.2 Camera-facing drag plane

拖曳不是直接改 UV，也不是沿皮膚 normal 拉動。初始 hit point 定義 camera-facing plane；pointer ray 與此 plane 相交，交點相對初始 anchor 的位移形成 world-space delta，再轉為 body local space。這使拖曳方向與視角一致。

為避免 pointer 深度漂移，plane normal 必須固定於 drag 開始時的 camera orientation；若每次 pointermove 都重建 plane，camera 或 pointer 的細微變化會改變 anchor mapping。

### 5.3 Spring、damping 與鄰接耦合

HTML 普通 patch 對每個 node 計算 target spring 與四鄰接 coupling。令 $`d_i`$ 為相對 rest displacement、$`f`$ 為 target displacement、$`w_i`$ 為 patch weight、$`N(i)`$ 為有效鄰接集合：

$$
F_i=k(w_i f-d_i)+c\sum_{j\in N(i)}(d_j-d_i).
$$

velocity update：

$$
v_i^{n+1}=\left(v_i^n+F_i\Delta t\right)e^{-\gamma\Delta t}
$$

position update：

$$
p_i^{n+1}=p_i^n+v_i^{n+1}\Delta t.
$$

。這是為抑制高頻局部網格回彈而採用的數值阻尼，不是對 120D 褲襪材料常數的實驗擬合。held damping 與 rise stitch damping 不在此修改範圍。

### 5.4 單側表面限制與 radial collision

普通 patch 更新後先執行 rest-normal half-space restriction：若 displacement 在 rest normal 上的分量為負，就移除該負分量，避免粒子穿入原始表面一側。其後使用高度 row × azimuth bin 的 radial collider，依 y 插值 collider center 與 radius；若 node 位於 radius 內，僅沿 x/z radial direction 投影到表面外側。HTML 將 `atan2(dx,dz)` 映射至 0–128 的角度 sample coordinate，以 `floor` 選取相鄰兩個 radial samples 並線性插值；own clearance 與 peer clearance 不同，peer leg collision 另有高度啟用條件及 previous-position radial fallback。

這不是完整 triangle-mesh continuous collision detection，而是離散 radial approximation。Native 必須保留 0–128 sample coordinate 的單位，不得把它當 normalized UV／比例值壓縮至 0–1。若替換 collider，必須比較穿透方向、padding、height interpolation、near-center fallback 及每步執行時序。

### 5.5 Face-interior correction

普通 patch 另外檢查每個受影響 quad 的五個離散 interior samples：兩個 edge midpoints、一個 diagonal midpoint 與兩個 triangle centroids。每個 sample 若進入 peer collider，就把其 x/z correction 分配回參與該 sample 的頂點。原始 HTML 對 positions 做 serial in-place mutation，最多三輪；後續 sample 會看到前面 sample 已更新的頂點。每輪末重新做 node radial projection，沒有接觸時可提早結束。

這是近似 face-interior penetration correction，不是 continuous collision detection，也不保證整個三角形內部都沒有穿透。其語意包括五個 sample 的位置、sample 對應頂點集合、peer collider、in-place 更新順序、最多輪數及每輪末 particle projection。原始 HTML 依 face／sample 順序立即修改共用頂點；後續 sample 會看到較早 sample 的位置更新。Native 原先將同一 source snapshot 的 correction gather 後相加，對重疊穿透 sample 不等價，可能重複套用已過時的修正。本次將該區段改為單一 GPU invocation 對目前 particle UAV 作有序 in-place 更新，保留五個 sample 的順序與每輪末 node projection；一般 spring integration 仍維持獨立 ping-pong dispatch。

### 5.6 彈性針織物的循環回復與遲滯

針織物的「回到原位」不是沒有時間尺度的幾何 reset。含 elastane 的針織物在拉伸—卸載循環中會有 loading/unloading hysteresis，回復區間會受 elastane 比例與紗線結構影響；針織結構的 course／wale 方向也可能呈現不同伸長行為。若負載或延伸超過彈性區，則可能留下 residual elongation。可核實的研究包括：

- Jovanović, T., Penava, Ž., & Vrljičak, Z. (2022). “Impact of the Elastane Percentage on the Elastic Properties of Knitted Fabrics under Cyclic Loading.” *Materials*, 15(19), 6512. [https://doi.org/10.3390/ma15196512](https://doi.org/10.3390/ma15196512)。研究使用 polyamide/elastane tubular knitted fabrics，並包含預防／壓力襪用途材料；不是本專案特定 120D pantyhose 的測試樣本。
- Matsuo, M., & Yamada, T. (2009). “Hysteresis of Tensile load—Strain Route of Knitted Fabrics under Extension and Recovery Processes Estimated by Strain History.” *Textile Research Journal*, 79(3), 275–284. [https://doi.org/10.1177/0040517507090504](https://doi.org/10.1177/0040517507090504)。

因此材料研究支持「存在彈性回復與能量損失／遲滯」，卻不能推出「卸載後零時間回復」或替本專案提供唯一的 damping coefficient。Native 的 mass-spring-damper 是視覺與數值近似；新 release damping 是依離散四鄰接模型的最高頻 mode 上界制定，未宣稱已由上述研究反算成絲襪的材料參數。若要實證校準，仍需量測與專案材質、編織結構、預拉伸及循環速率相符的 120D 樣本。

## 6. Skirt cut、collision hull 與布料模擬

### 6.1 預設短裙的 fittedPleat rest geometry

短裙的 render grid 為 576×36 cells（21,349 vertices），環向分成 18 個 pleat sectors。v=0 是 hem，v=1 是 waistband。每個 sector 以 fold landmarks 建立 phase warp；fold landmarks 的三欄分別是原始 phase、目標 fold phase、fold depth sample。令 f 為 sector 內局部座標，A(v) 為 pleating amount：

$$
A(v)=(0.99-0.42S(0.36,1,v))(1-S(0.82,1,v))
$$

令 s=min(17,floor(18u))、f=18u-s，F(f) 是第二欄 landmark 的 Hermite interpolation，則：

$$
\phi=f+A(F(f)-f),\qquad b=\frac{2\pi(s+\phi)}{18},\qquad d=1-v
$$

fold depth sample 經線性正規化得到 F_d。截面角度為：

$$
a=b+0.130+0.050v+0.030d\sin(3b+0.62)+0.017d\cos(5b+v)
$$

橢圓截面半寬及半深：

$$
w=1.123-0.353v-0.077v^2+0.032\sin(\pi v),\quad
q=0.700-0.272v-0.071v^2+0.053\sin(\pi v)
$$

$$
r_0=\sqrt{(w\sin a)^2+(q\cos a)^2},\qquad
n_x=\frac{w\sin a}{r_0},\quad n_z=\frac{q\cos a}{r_0}
$$

高度由 waist seam height、arc、panel sag、fold depth 與 hem balance 組成：

$$
y=2.978+(y_s-2.978)v+d^{1.35}(0.56A_r+0.68A_s+0.012(1-F_d)+A_h)
$$

其中 $`A_r=0.047\sin(3a+0.45)+0.024\sin(5a-1.1)+0.013\cos(8a)`$；$`A_s=-0.032\sin^2(\pi\,clamp((f-0.29)/0.71,0,1))`$；$`A_h=-0.054+0.015(1-\cos a)+0.008\sin^2a`$。令 $`h=hangingField(nx,y,z_c+n_z)+0.023`$、$`l=0.128A(0.94+0.06\sin(3b+0.4))`$、$`g=r_0-0.099A`$，則：

$$
r_v=\frac{g+h+\sqrt{(g-h)^2+0.035^2}}{2},\qquad
\delta=\min(l,\max(0.034A,r_0+0.023A-r_v)),\qquad r=r_v+\delta F_d
$$

最後以 $`waistFit(y)`$ 將半徑混合至 $`fittedWaistRadius(y,n_x,n_z)+seamThickness`$，位置為 $`(n_xr,y,z_c+n_zr)`$。因此短裙外形不是單一圓錐或 uniform pleat：它由 18 個 sector 的 phase warp、橢圓截面、隨高度變化的 arc／sag、hanging hull 及腰部 fit 共同決定。若只保留週期褶線而省略這些項目，無法視為同一 rest cut。

### 6.2 Render mesh 與 simulation mesh 分離

原始短裙有高密度 render mesh（576 columns × 36 rows，即 21,349 vertices），solver 使用較稀疏 grid：每個 fold landmark phase 建立 18 個 circumferential subdivisions，總共 $`N=phases\times18`$ columns，並使用 $`M=18`$ 個 vertical intervals。simulation nodes 不等於 render vertices。

每個 render vertex 預先保存四個相鄰 simulation nodes 的 indices 與 bilinear weights。solver 更新 simulation nodes 後，flush 才把位移插值到高密度 render mesh。模擬拓樸與顯示拓樸不必相同，但 mapping 必須固定、可重現且不越界。

### 6.3 Verlet-style integration

令 $`p_n`$、$`p_{n-1}`$ 為目前及前一位置，$`a_n`$ 為加速度，$`d=exp(-\gamma\Delta t)`$ 為 damping factor。原始更新：

$$
p_{n+1}=p_n+d(p_n-p_{n-1})+a_n\Delta t^2.
$$

$`a_n`$ 包含 gravity、將位置拉回 rest pose 的 memory spring、calm pose recovery、風壓／drag／hem lift／radial outward force，以及 stocking drag 對 skirt 的間接影響。pinch 不是加速度項，而是在 constraint iteration 後施加 soft positional pin。

風場使用週期 gust envelope、各 column 的 flow delay、exposure 與速度變化。相對風速投影到當前 surface normal，壓力近似為 $`1.85s|s|`$ 並 clamp；另有與風速成正比的 drag，以及與 $`hem^2\times speed^2`$ 成正比的 lift。這是視覺導向的簡化風力模型，不是流體力學求解。

### 6.4 Position-based length constraints

每條 link 儲存端點、rest length $`\ell_0`$ 與 stiffness $`k`$。令 $`d=p_b-p_a`$、$`\ell=|d|`$、端點 mobility 為 $`m_a,m_b`$。若 $`\ell>10^{-6}`$ 且 $`m_a+m_b>0`$：

$$
c=\frac{\ell-\ell_0}{\ell}\frac{k}{m_a+m_b}
$$

$$
p_a\leftarrow p_a+m_a c d,\qquad
p_b\leftarrow p_b-m_b c d.
$$

每個 fixed step 執行三輪；奇數輪反向遍歷 links，以降低固定 traversal direction 對 seam 的偏差。這是 sequential in-place PBD-style projection；共享端點使更新順序影響結果，三輪後也不保證所有 constraints 完全滿足。

link 集合不只有相鄰 yarn：它包含環向鄰接、跨兩格、跨 fold memory tie、縱向、斜向及跨兩列連結。若只保留 horizontal／vertical nearest-neighbor links，pleat memory、shear 與 bend response 都會改變。

### 6.5 Collision hull 與 contact deposit

dressHull 以 polar coordinates 表示 skirt 的支撐半徑，沿高度與 azimuth 離散取樣。初始化時從 briefs 與兩條 stockings 的 triangles 取得水平截面，並與腿／pelvis section 組合；它不是完整 triangle BVH。

每個 fixed substep 先清空 transient contact field，再將本 substep tights drag 的有效節點／拖曳路徑 deposit 到 hull contact。skirt solver 隨後 bilinear sample $`max(base\_radius,contact\_radius)`$，並沿 x/z radial direction 投影出 collision support。此順序不可顛倒：skirt 必須讀取同一 substep 由絲襪狀態產生的 contact，而不是上一個 frame 的殘留值。

### 6.6 Pinch、panel separation 與 flush

skirt hit triangle 先以 barycentric weights 映射到 render vertices，再經四點 render-to-sim mapping 將權重累加到 simulation nodes。若 pin radius 內沒有可用 node，選最近 node 作 fallback。每輪 PBD link solve 後重新施加 pin weights，再執行 collision projection。

為避免相鄰 pleat panels 在 hem 位置互相穿越，原始頁面以 unwrap azimuth 建立環向順序，做六輪 pairwise spacing correction，再 clamp 成嚴格遞增角度。此後把 hem angle 的變化沿高度混合到固定 waist angle，並再次碰撞投影。這不是一般性的 cloth self-collision。

flush 的資料流：render vertex 從四個 simulation nodes 取得位移加權和、加到 render rest position、執行 panel separation、更新 dynamic vertex data、重算法線與 bounding sphere，最後更新 hem facing 與 edge-shadow profile。若 solver 沒有 dirty state，flush 不應重算整張 mesh。

## 7. 相機、旋轉與拖曳平移

原始頁面使用 orthographic camera。令 yaw 為 $`\theta`$、pitch 為 $`\phi`$、focus 為 $`F`$、camera radius 為 $`R=7`$，camera position：

$$
C=F+R(\sin\theta\cos\phi,\sin\phi,\cos\theta\cos\phi).
$$

zoom 不改變 camera-to-focus distance，而是改變 orthographic view height。若 overview height 為 $`H_0`$、zoom factor 為 $`z`$、viewport aspect ratio 為 $`A`$：

$$
H=\frac{H_0}{z},\qquad
x\in[-AH/2,AH/2],\quad y\in[-H/2,H/2].
$$

HTML 的 yaw 可持續旋轉，pitch pointer target 限制在 [-0.13,0.17]。本專案要求 yaw／pitch 盡可能自由，因此 pitch 限制應依專案視覺與數值安全重新決定，不應把 HTML 的窄 pitch range 當成必須遵守的語意。絲襪近遠腿排序只依 yaw，判斷式為 `0.78 sin(yaw)+0.10 cos(yaw)>0`；pitch 不參與這項排序。

HTML wheel zoom 使用 exponential scale，並以 raycast hit 或 camera-facing plane intersection 求 anchor；改變 orthographic zoom 後，沿 camera screen-right／screen-up basis 補償 focus，使 anchor 仍位於相同螢幕位置。

HTML 原始右鍵是 orbit；本專案要求右鍵 pan。令 camera world-space unit vectors 為 screen-right $`R_c`$、screen-up $`U_c`$，pointer pixel displacement 為 $`(\Delta x,\Delta y)`$，viewport height 為 $`H_{px}`$，orthographic view height 為 $`H`$。world-space pan magnitude：

$$
s_x=\frac{H}{H_{px}}\Delta x,\qquad
s_y=\frac{H}{H_{px}}\Delta y.
$$

focus 位移為 $`-s_xR_c+s_yU_c`$ 或其對應的螢幕 y 軸符號版本；符號需由實際座標系與滑鼠向下為正的 convention 決定。關鍵是沿 camera right/up 平移，而不是沿 world X/Y，也不是沿 camera forward。zoom 改變時每 pixel 的 world displacement 必須同步改變。

## 8. Frame scheduling 與 CPU／GPU 分工

### 8.1 Fixed timestep

HTML 每個 display frame 計算 $`dt`$，clamp 最大 $`0.055s`$，再累加至 accumulator。physics 使用固定 $`\Delta t=1/90s`$：

$$
A\leftarrow A+dt,\qquad
\text{while }A\geq\Delta t:\quad update(\Delta t),\quad A\leftarrow A-\Delta t.
$$

這使 solver 時間步長不隨螢幕 refresh rate 變化。render frame 與 simulation step 是兩個不同時間尺度；一個 render frame 可執行零個、一個或多個 fixed steps。

### 8.2 同一 fixed step 的資料依賴

每個 substep 的必要順序：

1. 清除 transient skirt hull contact。
2. 更新 stocking patch、stitch patch 與 leg collision。
3. 將本步有效絲襪拖曳位置 deposit 至 hull contact。
4. skirt solver 讀取同一 substep 的 hull contact，更新 Verlet state、constraints、pin 與 radial collision。
5. 扣除 accumulator。

每個 display frame 的後續工作再 flush skirt render mesh、更新 body／reflex pose、更新 stocking contact／stretch／normals、更新 camera／hand helper、檢查 dirty shadow，最後 render。這些順序是資料相依，不是可任意重排的清單。

### 8.3 原始 HTML 與 native 的執行差異

原始 HTML 的 tights／skirt solver、geometry mutation、normal rebuild 都在 JavaScript main thread；沒有 Web Worker、OffscreenCanvas 或 SharedArrayBuffer。GPU 負責 vertex／fragment shading、texture sampling、depth／coverage render pass 與 rasterization。

native 專案可用 D3D11 compute shader 更新 tights particles。每個 dispatch 以一個 thread owner 更新一個 particle，使用 source／destination ping-pong buffers，避免同一 dispatch 多個 threads 寫同一粒子。這是適合 GPU 的資料平行模式，但與 HTML 的 serial in-place update 不自動等價。

native **silk_jobs** worker pool 用於可獨立的初始化工作；scene build 中 body 與 stockings 可並行，briefs 與 skirt 仍須等待其依賴資料。多執行緒不應跨越尚未完成的幾何依賴，也不應讓 GPU context 由多個未同步執行緒任意操作。

### 8.4 可安全採用的效能原則

- 初始化才需要的 profile、topology、stitch graph、rest attributes、render-to-sim mapping、collision hull 及 link lists，應預先建立並重用。
- GPU compute 使用 ping-pong buffers；每個 thread 明確擁有輸出粒子，跨粒子資料只讀取上一 pass 的 source。
- 靜態／不變資源不要每 frame upload；動態 mesh 只在 dirty 時更新。
- 低解析 simulation mesh 對應高解析 render mesh，以固定 weights 重建顯示頂點。
- shader 內 procedural high-frequency pattern 使用 screen footprint attenuation；texture filtering、anisotropy 與 mip level 必須共同評估。
- shadow／edge profile 等昂貴 pass 依幾何、材質、光線版本做 dirty-state gating。
- CPU parallelism 適用於互不依賴的 rest geometry／texture work；有資料相依的 simulation substeps 必須保留明確 barrier／順序。

這些是結構性優化原則；沒有 profiling、GPU timing、frame capture 與畫面對照時，不能宣稱已達到最大效能或完全等價。

## 9. Three.js r174 bundle 與實際 API 執行審計

### 9.1 Bundle 範圍與審計界線

HTML 的第三方引擎區段是 lines 1,401–38,341，將 Three.js r174 export object 指派至 `window.THREE`。renderer 亦設定 `data-engine="three.js r174"`。bundle 使用縮寫過的區域 symbol，且沒有 sourceMappingURL；因此 bundle 內部短名稱不能直接當作上游原始函式名稱。

靜態索引得到 419 個 export entries、526 個具名 `function name(...){...}` 宣告及 173 個 class 宣告。這三個統計對象不同：具名 function 統計不包含 class methods、anonymous function expressions 或 arrow functions；class 數量亦不等於 method 數量。它們是程式規模索引，不代表已逐一審計全部內部函式。

自製 app script 直接引用 38 個不同的 `THREE.*` API。以下核對這 38 個直接引用及其對 silk 執行結果有影響的 Three.js 內部呼叫鏈，並以官方 r174 原始碼核對。這不等於已逐函式審計 bundle 中全部 exports 或 WebGLRenderer 的所有分支；未被 silk 直接或間接執行的引擎子系統不能被描述成 silk 的功能。

### 9.2 silk 實際使用的 API

| 責任 | silk 實際引用的 API | 實際用途 |
|---|---|---|
| 場景與相機 | `Scene`、`Group`、`OrthographicCamera` | scene graph、body transform、正交投影 |
| 數學與拾取 | `Vector2`、`Vector3`、`Matrix4`、`Quaternion`、`Plane`、`Raycaster`、`Triangle`、`MathUtils` | 座標轉換、camera plane、barycentric mapping、插值 |
| 幾何與 attributes | `BufferGeometry`、`Float32BufferAttribute`、`BufferAttribute`、`Mesh` | parametric grid、索引、UV、normal、rest／stretch／rise attributes |
| Shader 與面狀態 | `ShaderMaterial`、`DoubleSide`、`FrontSide` | skin／stocking／skirt 自訂 GLSL 與 face culling |
| 貼圖 | `CanvasTexture`、`TextureLoader`、`DataTexture`、`RGBAFormat`、`RepeatWrapping`、`LinearFilter` | procedural tile、內嵌 skin texture、edge profile |
| Shadow render target | `WebGLRenderTarget`、`DepthTexture`、`UnsignedIntType`、`NearestFilter` | 兩條腿各自的 yarn depth／coverage map |
| Renderer | `WebGLRenderer`、`SRGBColorSpace`、`DynamicDrawUsage` | WebGL2 context、draw submission、色彩空間與動態 buffer usage |
| Glove-only helper | `CatmullRomCurve3`、`CircleGeometry`、`LatheGeometry`、`TubeGeometry`、`MeshStandardMaterial`、`HemisphereLight`、`DirectionalLight` | 原始手套 helper mesh、材質及其燈光 |

`Mesh`、`Vector3`、`Group` 等同時被多個系統使用，不能因 glove 不移植就整類刪除。相反，`CatmullRomCurve3`、`CircleGeometry`、`LatheGeometry`、`TubeGeometry`、`MeshStandardMaterial` 及 glove 專用的兩個燈光，若 native 不建立手模型，便沒有必要為這個 helper 移植。主要服裝表面使用自訂 `ShaderMaterial`，不能以 glove 的 standard material 取代。

### 9.3 Scene graph 與 orthographic camera

Three.js `Object3D` 將 position、rotation／quaternion、scale 及 parent-child 關係組成 local transform；`updateMatrixWorld()` 沿 scene graph 更新 world transform。camera 更新時另將 camera world matrix 的 inverse 寫入 `matrixWorldInverse`。renderer render 開始時會在 auto-update 條件成立時更新 scene 與 camera matrix，再使用 projection 與 view transform 建立 frustum。

HTML 使用 `OrthographicCamera`。令 left、right、top、bottom 為 view bounds，zoom 為 z，則視野半寬及半高：

$$
h_x=\frac{right-left}{2z},\qquad h_y=\frac{top-bottom}{2z}.
$$

projection matrix 將此範圍映射到 normalized device coordinates；zoom 改變 view bounds，不會像 perspective projection 一樣因距離改變而改變物體投影大小。HTML 另以 camera focus 及半徑建立 camera position，並以 `lookAt()` 與 world matrix 更新 camera orientation。這是原始相機語意；native 仍須遵守專案規格：yaw／pitch 盡可能自由，右鍵沿 camera screen-right／screen-up pan，而不是照搬 HTML 的右鍵 orbit。

### 9.4 Raycaster、Mesh.raycast 與 barycentric hit

HTML 先把 pointer 相對 stage 的 pixel position 轉成 NDC。令 stage rectangle 為 left、top、width、height，pointer 為 x、y：

$$
x_{ndc}=2\frac{x-left}{width}-1,\qquad
y_{ndc}=1-2\frac{y-top}{height}.
$$

`Raycaster.setFromCamera()` 對 orthographic camera 的 ray origin，是將 NDC x/y 與 near／far 對應的 camera-space z unproject 到 world space；ray direction 則由 camera local `(0,0,-1)` 經 camera world rotation 轉換並正規化。因此正交相機下，不同螢幕位置的 ray 方向平行，origin 隨螢幕座標平移；這與 perspective camera 的共同 camera origin、不同 ray direction 不同。

`intersectObjects(objects,false)` 只測傳入陣列的物件，不遞迴其 children；各 object 的 raycast 結果最後依 world-space hit distance 由近至遠排序。silk 的 `hitCloth()` 傳入 skirt、hemFacing、waistband、upperBody、yoke、pelvicSaddle、briefs 及兩條 stocking meshes，並使用最近 hit 決定是否可抓。前層 skin／briefs 若是最近 hit，便阻止 ray 穿透到後方絲襪；hemFacing hit 會先映回 skirt surface。

`Mesh.raycast()` 的執行順序：

1. 若 geometry 沒有 bounding sphere，先計算它；再將 sphere 轉至 world space，做 ray-sphere broad phase 及 near／far 範圍檢查。
2. 將 ray 乘上 mesh world matrix 的 inverse，轉入 geometry local space；若 bounding box 已存在，才再做 ray-box broad phase。
3. 對 indexed geometry 逐個 index triplet，或 non-indexed geometry 逐三個 position vertices，做 triangle intersection。material array 時還會受 geometry groups 及 drawRange 限制。
4. triangle hit 通過 material side 條件後，轉回 world point、計算 distance，並以 barycentric weights 插值 UV、UV1 及 vertex normal。

此路徑沒有建立 BVH。triangle phase 的成本隨可測試 triangles 數量線性增加；bounding sphere／box 只是 broad phase，不是三角形空間索引。若 native 加入 BVH 或其他 acceleration structure，必須處理 skirt／stocking 動態變形後的 refit 或 rebuild，並保留 nearest-hit、material side、UV、face index、barycentric 與 blocker 語意。對本專案動態網格，不能只建立一次靜態 BVH 後永遠不更新。

對 triangle 頂點 a、b、c 及 hit point p，Three.js `Triangle.getBarycoord()` 使用點積求係數。令：

$$
u_0=c-a,\quad u_1=b-a,\quad u_2=p-a,
$$
$$
d_{00}=u_0\cdot u_0,\quad d_{01}=u_0\cdot u_1,\quad d_{02}=u_0\cdot u_2,
$$
$$
d_{11}=u_1\cdot u_1,\quad d_{12}=u_1\cdot u_2,\quad
D=d_{00}d_{11}-d_{01}^{2}.
$$

若 D 等於 0，函式把 target 設成零並回傳 null；否則：

$$
\alpha=\frac{d_{11}d_{02}-d_{01}d_{12}}{D},\qquad
\beta=\frac{d_{00}d_{12}-d_{01}d_{02}}{D},
$$

並回傳 $(\lambda_a,\lambda_b,\lambda_c)=(1-\alpha-\beta,\beta,\alpha)$。這是代數上的退化判定「D 等於 0」，不是帶 epsilon 的 condition-number check；非常瘦長但非精確退化的 triangle 仍可能產生數值敏感的 weights。native 若採 epsilon threshold，需選擇能防止不穩定、又不會大量拒絕原本可用 triangles 的尺度相依容差。

拖曳平面另有一條獨立的 Three.js 數學路徑：`beginGrab()` 取得 `camera.getWorldDirection(planeNormal)`，再以初始 hit point 呼叫 `Plane.setFromNormalAndCoplanarPoint()`；pointer move 時以 `Ray.intersectPlane()` 求新位置。平面方程為 `n·x+c=0`，其中 `c=-n·p₀`；ray `x(t)=o+td` 的交點參數為 `t=-(n·o+c)/(n·d)`。`Ray.distanceToPlane()` 在 `n·d=0` 時，只有 ray origin 已在平面上才回傳 0，否則回傳 null；若 `t<0` 亦不回傳交點。因為 `n` 取 camera world forward，這個 plane 垂直於相機視線並通過最初 hit point：拖曳保持初始視深，不是每個 pointer move 都重新投影到 garment surface，也不是 cloth collision。

### 9.5 BufferGeometry、normal accumulation 與 GPU buffer 更新

silk 以 `BufferGeometry` 保存 position、UV、index 及自訂 attributes。`grid(U,V,point,side)` 先建立 typed arrays，再透過 `Float32BufferAttribute` 設定 position／UV；絲襪幾何另加 `restWale`、`stretch`、`riseWeave` attributes。這些 attributes 在 CPU 記憶體中是 typed arrays；僅修改 array 並不會自動修改 GPU buffer。

Three.js `BufferGeometry.computeVertexNormals()` 對 indexed geometry 逐三角形計算未正規化 face cross product，再把該向量累加到三個 vertex normal，最後對每個 vertex normalize。可寫為：

$$
n_f=(p_c-p_b)\times(p_a-p_b),\qquad
n_v=\operatorname{normalize}\left(\sum_{f\ni v}n_f\right).
$$

因此這是 area-weighted accumulation，不是 unit face normals 的 arithmetic mean。non-indexed geometry 沒有共享頂點；每個 triangle 的同一 face normal 會寫入該 triangle 的三個 vertices。silk 的 indexed leg／stocking grid 接著另行 close UV seam；rise seam 再由 stitch graph 聚合兩個 UV charts 相關 triangles 的 face crosses，重寫所有 copies 的 joined normals。這幾步不能互相替代。

`BufferAttribute.needsUpdate=true` 會增加 attribute version；renderer 的 `WebGLAttributes` 看到新版本後才更新 GPU buffer。第一次建立時使用 `bufferData`；之後同尺寸更新使用 `bufferSubData`。Three.js 若設定 update ranges，會先排序、合併相鄰／重疊範圍再作 partial uploads；但本頁自製 app scripts 沒有呼叫 `addUpdateRange()`，故被標記更新的 attribute 走整個 array upload 路徑。`setUsage(DynamicDrawUsage)` 只指定 buffer usage hint，不是 persistent mapping，不會自動產生 dirty ranges，也不會把 CPU simulation 改成 GPU compute。

`WebGLAttributes.update()` 另有一項重要限制：attribute 已建立後，若 `array.byteLength` 改變，r174 會丟出「Resizing buffer attributes is not supported」錯誤，而不是自動擴充 GPU buffer。需要改變頂點數時，必須建立新的 attribute／geometry 或自行管理新資源；不能只替換成更大的 typed array 再設 `needsUpdate`。

本頁短裙 hem／dynamic positions 部分使用 DynamicDrawUsage；絲襪 position、normal 及 stretch 等資料在變更後設 `needsUpdate=true`。絲襪 cloth mesh 設 `frustumCulled=false`，yarn shadow caster 亦如此，以避免 renderer frustum culling 使用不適用的舊 bounds 造成漏繪；其他需要 culling 的 mesh 則依 bounding sphere／bounding box 判斷。這解釋了為何 native 不能只更新 position 而漏掉 normal、bounds 或 draw visibility 狀態。

**Picking bounds 的額外限制：** `Mesh.raycast()` 無論 `object.frustumCulled` 為何，都會先用 `geometry.boundingSphere` 做 ray-sphere broad phase；只有 `geometry.boundingBox` 非 null 才再測 box。本頁 app scripts 沒有替這些服裝 geometry 呼叫 `computeBoundingBox()`。絲襪 geometry 初始建立時會 `computeBoundingSphere()`，`setLegPose()` 與 `updateTearRelief()` 也會重算；但一般 `physics()` 只改 position typed array 並設 `needsUpdate=true`，不會重算 sphere。`needsUpdate` 不會使 bounding sphere 自動失效，`frustumCulled=false` 只略過 renderer 的 frustum culling，不能略過 raycaster 的 sphere test。因此在頂點變形超出舊 sphere 的情況下，靜態程式結構容許 picking broad phase 出現 false negative；是否在預設操作幅度實際觸發，仍需量測當時 geometry bounds，不能只憑靜態碼斷言必然發生。native 必須讓 picking bounds 保守涵蓋變形範圍，或在更新後 refit／rebuild，不能把 `frustumCulled=false` 當成已處理 picking bounds。

### 9.6 WebGLRenderer、render lists、透明雙面與 shader pass

`WebGLRenderer` 初始化時請求 WebGL2；這個 r174 版本不支援 WebGL1。HTML 明確設定 alpha、antialias、high-performance power preference、preserveDrawingBuffer=false，並將 renderer output color space 設成 sRGB。建立 context 失敗時 app 顯示錯誤面板並重新 throw，而不是建立 software-rendering fallback。

Renderer 的實際解析度也有明確上限：app resize 時呼叫 `renderer.setPixelRatio(Math.min(devicePixelRatio || 1, 2))`，再以 `renderer.setSize(width, height, false)` 設定 drawing buffer；因此 `W_fb=floor(W_css·r)`、`H_fb=floor(H_css·r)`，`r≤2`，像素工作量近似隨 `r²` 增長，最高約為 CSS pixel 數的四倍。`antialias=true` 是建立 default WebGL2 context 時的屬性；yarn shadow 的 `WebGLRenderTarget` 沒有指定 `samples`，而 r174 `RenderTarget` 預設 `samples=0`，故不能把 canvas antialias 誤認為 1024² offscreen shadow target 也有 MSAA。`powerPreference:'high-performance'` 是交給 browser 的 context preference，不是保證選到 discrete GPU 的命令。

Three.js 的內建 `WebGLShadowMap.enabled` 預設為 false，app 沒有把它設為 true；原始 skin yarn shadow 是自建 render target／caster scene／shader sampling，不是 `Light.castShadow` 的標準 shadow-map pipeline。`WebGLRenderer.autoClear` 與 `sortObjects` 預設為 true，因此每次自訂 target 的 `renderer.render(casters, eye)` 也會走 renderer 的正常清除與 render-list 流程。

`WebGLRenderLists` 的預設 comparator 不是單純「依深度排序」：opaque 先按 `groupOrder`、`renderOrder`、`material.id` 遞增，再按 z 遞增；transparent 先按 `groupOrder`、`renderOrder` 遞增，再按 z 遞減。這是 object-level sorting，不是把一個透明 mesh 的所有 triangles 做 per-triangle depth sort 或 order-independent transparency。app 的 `positionCamera()` 以 `0.78 sin(yaw)+0.10 cos(yaw)>0` 設定兩腿 `renderOrder` 1／2：side=-1／`legs[0]` 與 side=+1／`legs[1]` 依近遠側交換。

每次 `renderer.render(scene,camera)` 大致依序：

1. 更新 scene／camera world matrices（在 auto-update 開啟時），計算 projection-view frustum。
2. 遞迴 scene graph，跳過 invisible 或 layer 不匹配的物件；依 bounding volume 做 frustum culling，收集 lights、shadow casters 及 mesh render items。
3. 將 render items 分成 opaque、transmissive、transparent lists，依 group order、object renderOrder 及 z sort。
4. 執行 shadow maps；再依 material 類別提交 opaque、transmissive、transparent draw calls。
5. per object 設 modelView matrix、normal matrix，綁定 geometry attributes／index、shader program、textures、uniforms 及 render state，最後呼叫 GL draw。

透明 stockings 的 material 明確為 `transparent=true`、`depthWrite=false`、`side=DoubleSide`、`forceSinglePass=false`，兩腿 renderOrder 是 1／2。r174 的 transparent DoubleSide 且 forceSinglePass=false 路徑會分別提交 back-side 與 front-side draw，再還原 material side；因此不能把原始材質簡化描述成「一次雙面透明 draw」。native `silk_renderer_draw()` 依 `0.78 sin(yaw)+0.10 cos(yaw)>0` 決定 side=-1／side=+1 兩腿遠近順序；`silk_renderer_draw_stocking_leg()` 對每一腿依序提交 back-face 與 front-face 兩個 `DrawIndexed` pass。其 per-leg order 與 two-pass face order 對應 HTML，但仍不是 per-triangle sorting。opaque skin／briefs 與 transparent stocking 的 depth-write、排序與 pass 數量不同。D3D11 每 frame 的 stocking draw calls 因雙面 pass 而增加；效能與透明重疊視覺仍須實測。

### 9.7 Texture、render target 與 skin yarn shadow

silk 的三類 texture 建立路徑不同：

- 衣料 procedural tiles 由 Canvas 2D 產生，再用 `CanvasTexture` 建立；主要 tile 設 RepeatWrapping，anisotropy 受 renderer capability 上限裁切。預設短裙使用 brushed-wool 512×512 tile；魚網、蕾絲、tartan 亦在 wardrobe 初始化時建立，但本專案固定預設黑色款，不需要建立 alternate swatches。
- skin 的 `photo`、`grain`、`dermis` 是 `TextureLoader` 載入的 data URI（base64 內嵌於 silk.html），不是遠端 URL。grain／dermis 設 repeat wrapping 及 anisotropy。native 依專案規定可把相同圖像資料解碼為執行檔旁的 textures assets；不可把內嵌 data URI 說成 HTML 從 textures 資料夾載入。
- 192×1 edge profile 使用 `DataTexture` 與 `RGBAFormat`，以 RepeatWrapping／LinearFilter 供 skin shader 查詢 skirt hem 的高度與半徑。

原始 yarn shadow 並不等同 tear relief。它為每條腿建立一個 1024×1024 `WebGLRenderTarget`，附 `DepthTexture(UnsignedIntType)`，depth／color sampling 使用 NearestFilter，且不產生 mipmaps。caster scene 用獨立 `ShaderMaterial` render stocking geometry，輸出 intact yarn coverage 及額外 frayed coverage；skin shader 再用 `yarnLightMatrix` 投影座標，讀取 depth／coverage，執行 3×3 weighted taps，將紗線遮蔽與接觸感加到皮膚 shading。target 更新以 cloth position attribute version、integrity texture version、fabric color／denier 及 light direction 等 dirty state 判斷，不是每個 frame 無條件重畫。

必須區分：
- **基礎 yarn shadow**：完整絲襪本身的 yarn coverage/depth 所形成的皮膚遮蔽；即使沒有 holes，caster shader 的 intact coverage 仍有輸出，skin shader 亦仍取樣。若要還原原始皮膚與絲襪的顯示效果，這項不能只因本專案不做破洞就整體刪除。
- **tear-specific 增量**：integrity green channel 代表 opening；相鄰 opening 導出的 frayed／loose yarn coverage，以及 `updateTearRelief()` 的 opening field blur、skin/cloth relief、collider radius relief。這些依賴 tear／hole，符合本專案明確排除項目，可不移植。

### 9.8 對 native 的實際影響

- `Raycaster/Mesh.raycast` 若在高密度動態 mesh 上使用，triangle linear scan 可能成為 CPU picking 成本；native 可用動態 BVH／分區加速，但要維護變形 bounds 並保持 hit filtering 與 barycentric attribute interpolation。
- Three.js 的 buffer update 是 CPU typed array → version dirty flag → WebGL bufferData/bufferSubData → vertex attribute binding。native 若直接由 GPU compute 寫入 render buffer，可省掉 readback／upload，但需確保 consumer dispatch／draw 的 resource state、同步及 ping-pong 正確；若仍由 CPU 修改，需使用合理 dynamic buffer strategy，避免每 frame 重建 resources。
- `DynamicDrawUsage` 只是 GL usage hint，並不構成最佳化證明；native 的 D3D11 dynamic/default/immutable usage 應依資源寫入者、更新頻率、是否要 CPU map、是否由 compute shader 輸出分別決定。
- `computeVertexNormals()` 在 CPU 對 indexed mesh 做面積加權累加。若改為 GPU reduction／compute，需保留 triangle winding、area weighting、degenerate normal fallback、UV seam copy sync 與 joined rise normal 的累加集合。
- 原始 renderer 的 transparent double-sided two-pass 會增加 draw-call；native 目前保留每腿 back/front 兩個 pass。若日後要合併成 single pass，必須實際核對背面法線／光照及透明混合結果，不可只以 draw count 較少宣稱等價。

### 9.9 與 silk 執行直接相關的 Three.js function call chain

以下是依 app 實際呼叫點追入 bundle，並與 Three.js 官方 `r174` 原始碼逐項核對的函式鏈；這比只列 `THREE.*` 類別名稱更接近實際執行路徑。

| 呼叫鏈 | 實際職責與對 native 的意義 |
|---|---|
| `Object3D.updateMatrixWorld()` → `Object3D.lookAt()` → `Camera.getWorldDirection()` → `OrthographicCamera.updateProjectionMatrix()` | parent world matrix 乘 local matrix，遞迴更新 children；camera 另更新 `matrixWorldInverse`。`lookAt()` 以 target／up 建立 camera orientation；orthographic projection 由 bounds、zoom、near／far 建立。native 應保持 local／world／view／projection 的座標責任分離。 |
| `Raycaster.setFromCamera()` → `Raycaster.intersectObjects()` → internal `intersect()` → `Mesh.raycast()` → `_computeIntersections()` → `checkIntersection()`／`checkGeometryIntersection()` → `Triangle.getBarycoord()`／`getInterpolatedAttribute()` | 由 NDC 建立 world ray；只測 app 傳入的 objects（`recursive=false`），收集後按 world distance 遞增排序；Mesh 先 sphere、再可選 box、再逐 triangle 測試，依 material side、groups、drawRange 過濾，最後插值 UV／normal。沒有 BVH，也不是 GPU ID picking。 |
| `Plane.setFromNormalAndCoplanarPoint()` → `Ray.intersectPlane()` → `Ray.distanceToPlane()` | 將 initial hit 固定為 camera-facing drag plane，pointer ray 與此平面相交後形成拖曳 delta；平行或交點在 ray 後方時不產生有效 hit。native 的右鍵 pan 與 garment drag plane 是不同互動路徑，不應混為一談。 |
| `BufferGeometry.computeVertexNormals()` → `BufferAttribute.needsUpdate`／`setUsage`／`addUpdateRange` → `WebGLGeometries.update()` → `WebGLAttributes.update()`／`createBuffer()`／`updateBuffer()` → `WebGLBindingStates.setup()` | CPU 先算 area-weighted normals；version 改變才觸發 GPU buffer update；沒有 update ranges 時整個 typed array `bufferSubData`，有 ranges 才合併後 partial upload；最後更新 VAO／attribute binding。native GPU compute 若直接產生 render data，可省去 CPU-to-GPU upload，但需維護 resource hazard 與 dispatch/draw 順序。 |
| `WebGLRenderer.render()` → `projectObject()` → `WebGLRenderLists.push()`／`sort()` → `renderObjects()` → `renderObject()` → `renderBufferDirect()` → `WebGLPrograms.getParameters()`／`getProgramCacheKey()` | 更新 scene／camera、frustum culling、lights、render lists、material program 與 draw state；transparent DoubleSide 在指定條件下由 `renderObject()` 分 front/back 兩次呼叫 `renderBufferDirect()`。不能只以一次 draw call 的數量判斷等價。 |
| `WebGLRenderer.setRenderTarget()` → `WebGLTextures.setupRenderTarget()`；材質取樣時 `WebGLTextures.setTexture2D()` | 建立／綁定 framebuffer、color texture、depth texture；texture `version` 變更時上傳新影像。原始 yarn shadow pass 是這條獨立 render-target 路徑。 |

這份表只涵蓋 app 可達且影響其執行結果的內部函式；它不是 Three.js 所有 exports 的函式目錄，也不是對未被 app 使用的引擎分支作功能推測。
### 9.10 頁面全檔結構盤點

本次重新取得的 `silk.html` 為 43,937 行、1,935,711 字元。全檔結構掃描與既有逐段 source analysis 的責任區間如下：HTML／CSS／UI markup（1–1,400）、Three.js r174 bundle（1,401–38,341）、`createTextiles`（38,342–38,600）、scene／geometry／material／render-target 初始化及 tear/yarn-shadow 程式（38,601–41,536）、音訊／camera／pointer／物理／animation（41,537–43,888）、Cloudflare challenge／beacon（43,889–43,937）。頁面共有六個 script elements，其中五個 inline，另有一個 Cloudflare Insights module script；Three.js 本身是 inline bundle，不是 CDN script。自製 app script 沒有 `new Worker` 或 `OffscreenCanvas`，所以原始 cloth／skirt CPU solver 在 main JavaScript thread 執行；沒有 WebGL compute shader dispatch。Cloudflare challenge／beacon 與本專案的 garment geometry、physics、renderer 語意無關，不應移植。

全檔已取得、分段、建立 script／API／selector／external-resource inventory，並結合 `SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md` 核對自製 app 的執行流程；但這仍不是人工逐行檢查 43,937 行每一行，也不代表每個 HTML/CSS selector 都已作視覺驗收。此處只記錄可核對的完整檔案範圍及審閱界線，不把機械式掃描誇大為 exhaustive manual review。

### 9.11 Three.js 審計界線

既有 bundle inventory 記錄 419 個 export entries、526 個具名 function declarations、173 個 class declarations；本次重新從 app 區段（lines 38,342–43,888）解析到 157 個具名 function declarations 及 28 個 arrow-function declarations（含巢狀 helper；此為語法型態盤點，不等於逐一人工驗證其所有分支）。app 對 THREE.* 的直接引用為 38 種、共 200 次引用。本次逐項整理這 38 種 API，並依專案需求選取 app 實際走到的 Three.js r174 methods／internal functions，向上游 r174 source 追查其計算及資源更新路徑；新增的 function-level review 見 §9.12–9.13。核對範圍包括 curve／geometry、mesh picking、camera plane、normal generation、BufferAttribute version、WebGL buffer upload、shader program、render-list、transparent two-pass、texture 與 render-target。仍未逐一人工審閱 bundle 內全部 526 個具名函式、所有 class methods／anonymous functions／arrow functions，或全部 419 exports；未被 silk 使用的 loader、audio、animation 及 renderer extensions 也不列為本專案需求。由於 bundle 沒有 source map 且內部 symbol 被縮寫，這不能稱為「整份 Three.js bundle exhaustive function audit」。app 區段的 function inventory 亦不代表已人工逐行閱讀所有 43,937 行 HTML／CSS／第三方 bundle。這些審計界線必須保留，不能以可達呼叫鏈或 inventory 取代對全部內部函式的人工審閱。

### 9.12 依專案需求選取的 app function 審閱

本節依函式呼叫點及資料讀寫關係，把自製 app functions 分成輸入資料、rest geometry、模擬狀態、fixed-step 更新及 render resources 五層。原始碼位置以 silk.html blob 3d303ec2fd11c47990f9ad715b72a2d09ec246ec 為準。

| 函式群及原始碼位置 | 本次選取核對的函式 | 真正計算／執行責任 | 本專案取捨 |
|---|---|---|---|
| Procedural textiles（38,345–38,600） | createTextiles、tile、texture、stroke、brushedWool、random | 建立 Canvas 2D tile；texture 將 canvas 包成 CanvasTexture 並設定 wrap／anisotropy；brushedWool 以固定 seed 的 LCG 產生刷毛筆觸及週期邊緣。 | 保留預設 brushed-wool 短裙貼圖或等價離線資產；fishnet、lace、tartan 及其他 swatches 不需成為可選項。 |
| Renderer／surface material／yarn shadow（38,601–39,103；41,508–41,536） | renderer IIFE、updateEdgeShadow、skinUniforms、surfaceMaterial、yarnShadows IIFE、renderShadow | 建立 192×1 RGBA DataTexture hem edge profile；建立 ShaderMaterial uniforms；裝配 GLSL vertex／fragment 程式及 blending／depth／side 狀態。 | 保留 skin、stocking、skirt shader inputs 及 edge attenuation；不把 tear relief texture 當成 edge profile。 |
| Profile／body／leg surface（39,104–39,590） | curveSlopes、sampleCurve、sampleProfile、torsoSection、pelvicSurface、halfPelvis、stanceHeight、inguinalRecess、adductorWidth、legCenter、halfDepth、thighSurface、cutHeight、courseOffset、courseHeight、courseAtHeight、legAzimuth、legPoint、legSectionPoint | 以 landmarks 及加權 harmonic tangent 建立 piecewise cubic Hermite profile；以參數角／高度建立腿部橫截面；加入 pelvis、groove、adductor 局部場；以 U-shape course remapping 對齊 seam；legSectionPoint 以最多六次 fixed-point correction 逼近指定 world-height slice。 | 是 rest geometry 與碰撞查詢的共同基準，必須保留其數學輸出或經驗證等價的表示；有限次迭代不是收斂證明。 |
| Grid／stocking／rise topology（39,538–39,886） | closeNormalSeam、grid、briefWaist、riseHeight、tightsForm、tightsSupport、tightsGeometry、createLeg、riseStitches、joinKnitNormals | grid 建立 indexed triangles 與 UV；tightsGeometry 建兩張腿部 UV chart 和跨 rise bridge bands；riseStitches 將 rest position 分量量化至 1e-5 後合併 coincident vertices，再依真實 triangle edges 建鄰接圖；joinKnitNormals 累加 incident face cross products 並同步 copies 的 joined normals。 | 必須保留 UV chart 與 physical topology 分離、跨 chart shared node、copy 同步及 area-weighted joined normal。computeVertexNormals 不會自動焊接分離 UV charts。 |
| Pelvic saddle／briefs／skirt rest geometry（39,887–40,467） | abdomenAzimuth、saddleRail、saddleCrown、saddleNormal、saddleSection、acrossSaddle、saddleRow、sew、bind、foldDepth、pleating、waistFit、fittedPleat、waistbandTop、waistSeamHeight、waistbandEase、waistRadius、waistSupport、fittedWaistRadius、updateHemFacing、hemAttachment、abdomenChart | 根據 body profile 與 saddle rails 建立連接曲面；以 fittedPleat 的 angular sectors、fold ridge／gutter、hem depth、waist fit 與 support envelope 建立預設裙型；updateHemFacing 產生裙擺內側面；hemAttachment 將 hit 映回 skirt triangle。 | 預設 skirt cut、waist、pleat、hem、panel order 都是顯示語意；不移植切換裙型或替代材質 UI，但不能因不做 UI 而省略預設 geometry。 |
| Dress collision hull（約 40,453–40,920） | dressHull IIFE、sample、deposit | 從 briefs／stocking triangles 建 polar height-radius envelope；sample 查詢接觸半徑／高度；deposit 將拉動中的 stocking contact/stress 反饋給 hull。 | skirt collision hull 是絲襪拉扯與裙布動態之間的資料接口，不是靜態包圍盒；必須保留 contact field 與更新順序。 |
| Skirt simulation（40,922–41,348） | link、updateAir、begin、pinPosition、collide、step、unwrap、separatePanels、flush | link 建 rest length constraints；step 先做 Verlet-like state update，再以三輪 sequential PBD links、pin constraints、radial collision 更新低解析度 nodes；flush 將 sim nodes 映回高解析度 render vertices 並重算 normals／hem state。 | 保留預設短裙動態、simulation-to-render mapping、gravity／wind／pin／collision 及 substep 順序。三輪 PBD 不是全域精確解；改成 parallel solver 會改變 constraint order。 |
| Camera／ray／pull input（41,749–42,783） | positionCamera、constrainFocus、updateLens、resize、zoomAnchor、placeZoom、zoomAt、updateRay、hitCloth、parkPatch、risePatch、beginGrab、legPatch、startOrbit、capturePointer、targetFromVector、finishOrbit、release | 建 orthographic camera；NDC pointer ray 對可互動 objects 做 nearest hit；以 triangle barycentric 定位 patch；camera-forward drag plane 將 pointer move 轉為 local target；legPatch 依 UV／鄰接權重選取 nodes，risePatch 沿 stitched graph 擴展；release 將 patch 交回彈簧回復。 | 保留 pull interaction、nearest blocker、UV／barycentric mapping 及 cloth response；glove geometry 不是輸入成立的必要條件。 |
| Stocking／body collision（43,033–43,324） | clearLegSurface、clearPatchFaces、physics | clearLegSurface 在 257 height rows × 128 angular samples 的 radial collider 上插值半徑並投影出表面；clearPatchFaces 用每 quad 的兩個 edge midpoints、一個對角線 midpoint 及兩個 triangle centroids 檢查 face interior，最多三輪 serial in-place correction，再重做 own／peer node projection；physics 執行 spring／neighbor coupling／damping、integration、collision 與 dressHull.deposit。 | 保留 own／peer collider 及 face-interior correction 語意；它不是 continuous collision detection。CPU → GPU 若改為 gather／parallel update，不能只保留函式名稱就聲稱數值等價。 |
| Load response／normal／strain（43,325–43,510） | poseTravel、setLegPose、tickReflex、settleReflex、updateContactSkin、updateMeshStrain | 拉力觸發 thigh pose response，並同步改變 skin、cloth rest geometry 與 collider rows；updateContactSkin 依 cloth-skin separation 改變局部 skin；updateMeshStrain 對一般 patch 計算 tangent-frame area ratio／axial ratio，rise patch 比較 graph edge extension。 | 這些函式改變原始頁面可見 silhouette、contact 與 shader stretch attribute；若目標是保留完整 pull response，不能無理由刪除。stretch attribute 是視覺 strain descriptor，不是完整織物本構模型。 |
| Main frame orchestration（43,825–43,888） | animate | 以 requestAnimationFrame 排程；隱藏頁面時暫停；計算 display dt 並累積 1/90 s fixed steps；每個 substep 依序 clear dress hull、更新 stocking physics、更新 skirt drape；substeps 後 flush skirt render mesh、更新 body transform、contact／strain／normals、yarn shadow，再 renderer.render。 | 這是跨 solver 的主資料流；GPU dispatch／worker 移動計算時必須保留各 substep 讀寫時刻與 barrier，不能因平行化而交換 dressHull.deposit 與 drape.step。 |
| Off-scope UI／audio／tear／helper | setGarmentTab、updateFabricLabel、syncFabric、paintSwatch、buildSwatches、playMusic、updateMusicButton、gloveSection、finger、poseHand、drawLadders、projectRiseTear、tear、openingField、openAt、updateTearRelief、undoTear、repair、setExplore、setImmersive 等 | 服裝／denier／elastic options、背景音樂、手套 helper mesh、tear stamp／repair、展示面板及沉浸 UI。clothSound IIFE 的 begin／play／pulse／drag／contact 則是獨立的互動音效／haptic 路徑，不等同背景音樂。 | 排除 user 明確指定的背景音樂、settings list、手／手套模型、撕裂破洞與修補流程；不要因此把絲襪拖曳音效一併當成已被要求移除。若保留互動音效，只移除依賴 tear 的 rip cue；不必移植聲音設定面板。Cloudflare challenge／beacon 不屬於 3D 語意。 |

#### 9.12.1 幾何函式的數學責任

profile rows 的 x 必須嚴格遞增，相鄰 interval 寬度為正。curveSlopes 先計算相鄰 secants；若兩者異號或任一為零，內部 tangent 設為零，否則使用以相鄰 interval 寬度加權的 harmonic mean。這是局部 shape-preserving tangent limiter，可降低局部 overshoot，但不是對任意無效輸入或所有 contour 的全域無自交證明。sampleCurve 再以 cubic Hermite basis 對每個 profile interval 評估位置、半徑及前後深度。

thighSurface 由參數 (u,v) 直接計算點：u 繞腿部週期方向，v 對應高度；profile 決定橫截面半徑及中心，Gaussian／smoothstep fields 改變局部曲率。halfPelvis、pelvicSurface、saddleRail 及 fairing 將兩個腿部 charts 轉接到骨盆／rise。legSectionPoint 解的是固定高度截面反函數問題，採最多六次 fixed-point update；六次上限與 0.0001 停止容差是演算法本身，不表示所有輸入都保證收斂。

grid 只把連續參數點離散為 vertices、UVs 及 index triplets；它不保證不同 chart 邊界成為同一物理 vertex。riseStitches 建立額外 equivalence relation：當 rest-space 三個分量各自四捨五入至 1e-5 後 key 相同，便歸入同一 representative node。這不是拓樸焊接的普遍定理，必須與此網格取樣及 triangle adjacency 一起使用。joined normals 的正確累加對象是同一代表點 incident faces 的未正規化 cross products；先各自 normalize 再平均會改變面積權重。

#### 9.12.2 Pull 物理、collision 與 skirt 的執行順序

一般 legPatch 使用局部 UV 鄰域及權重分配受力；risePatch 改用 stitch adjacency graph，讓兩個 chart 中同一實際縫合點只更新一次，再將位移同步到所有 copies。每個 physics(dt) step 先計算鄰點耦合與 spring force，再做 damping/integration，接著 own-leg／peer-leg radial projection；一般 patch 才額外執行 clearPatchFaces 的 face-interior correction。之後同步 copies、更新 seam、對符合高度的 nodes 呼叫 dressHull.deposit，最後標記 position attributes needsUpdate。這個序列有 serial write-after-write dependency。

Native mapping note：先前的 per-particle snapshot gather 會令後續 sample 看不到同一輪較早 sample 已移動的 vertices，重疊接觸時可能重複套用過時 correction；這是相對 HTML 的數值缺陷。本次已改為 `silk_apply_leg_patch_face_correction()` 由單一有效 GPU invocation 依 HTML face/sample 順序直接讀寫目前 particle UAV，保留完整 sample translation、三輪上限、early exit 與每輪末 node projection，不再加入 sample-level taper。其餘普通 spring integration 仍採 GPU ping-pong；因此只修正 face correction 的順序，不代表整個 solver 已逐步數值等價。

每個 display frame 的 fixed-step loop 先呼叫 dressHull.clear()，再呼叫 physics(1/90)，然後呼叫 drape.step(1/90)。因此 skirt solver 在同一 substep 讀到剛由 stocking pull deposit 的 contact field；若把 deposit 延後到 skirt step 後，或把兩個 solver 任意平行執行，會讀到不同時間層的資料。drape.flush() 在 fixed substeps 完成後才把 sim state 寫回 render mesh。這是跨服裝耦合的時間順序，不可任意交換。

#### 9.12.3 本專案的明確差異

- 原始 silk.html 初始 hosiery fabric 使用 20 denier、elastic 65；本專案指定黑色 120D，因此 120D 是專案覆寫，不是原 HTML 初始數值。Elastic 保留原始預設 65，不提供調整 UI。
- 原始頁面建立 fishnet、lace、tartan、swatches 及 fabric／denier／elastic 控制；本專案只保留黑色 120D 與預設彈性，短裙保持預設 brushed-wool／pleated appearance，不移植替代選項。
- 原始右鍵進入 orbit；中鍵或 Alt+左鍵才是 camera gesture，透過 zoom anchor 與 camera screen-right／screen-up 更新 focus。原始 app 不提供右鍵 pan。本專案把右鍵改為沿 camera horizontal／vertical basis 平移，是 user-specified control mapping change。
- 原始 orbit pitch clamp 約為 [-0.13,0.17] radians；本專案要求 pitch 儘可能自由，屬於刻意放寬限制。原始 yaw 可累積旋轉。
- 原始手套 mesh 只提供視覺回饋；拉扯由 ray hit、barycentric／UV、drag plane 及 patch solver 實現。本專案不需要 glove model，但不能刪除 hit-to-patch mapping。
- 原始 pull threshold 可觸發 tear；移除 tear branch 後，應保留 tension／strain 可見回饋，但不能殘留 tear threshold 導致 pull 中斷的隱性狀態轉移。
- 不移植 tear-specific opening／frayed-yarn／repair relief；保留 intact yarn coverage、depth-based skin shadow 及 hem edge attenuation，因為它們在完整絲襪狀態下仍參與 shading。

### 9.13 Three.js r174：直接引用 API 的底層方法追蹤

本節只追蹤 app 確實使用、且對顯示或互動結果有實質影響的方法。官方實作來源均指向 Three.js r174 tag；source URLs 集中列於 §12.4。

#### 9.13.1 Scene graph、camera 與座標轉換

- Object3D.updateMatrixWorld(force)：按 matrixAutoUpdate 更新 local matrix；若本物件 dirty／force，root 複製 local matrix，child 計算 parent.matrixWorld × matrix，再遞迴處理 children。
- Object3D.lookAt()：更新 ancestors 的 world matrices，從 matrixWorld 取 world position，再用 Matrix4.lookAt 建立 orientation，將 rotation 寫入 quaternion。Three.js lookAt 不支援一般 non-uniformly scaled parent 情況。
- Matrix4.lookAt(eye,target,up)：建立 z=normalize(eye-target)、x=normalize(up×z)、y=z×x；eye=target 或 up 與 z 平行時有 fallback。Camera 面向 -z，因此 Camera.getWorldDirection() 會對 Object3D 方向結果再 negate。
- Camera.updateMatrixWorld()：在 Object3D world matrix 更新後，計算 matrixWorldInverse=inverse(matrixWorld)。local、world、view、projection 不可混用。
- OrthographicCamera.updateProjectionMatrix()：視錐中心保持於原 bounds 中心，半寬及半高分別除以 zoom；再由 Matrix4.makeOrthographic() 組合 bounds／near／far，並計算 projection inverse。正交相機各 pixel rays 平行；zoom 改變 orthographic span，不是改變 perspective focal length。
- Vector3.applyMatrix4() 把位置視為 homogeneous w=1 並做 perspective divide；Vector3.transformDirection() 只使用 matrix 左上 3×3 並 normalize；Vector3.applyQuaternion() 使用 unit quaternion 公式。三者輸入語意不同，不能以一般 point transform 取代 direction transform。

#### 9.13.2 Raycaster、triangle hit 與 camera plane

- Raycaster.setFromCamera() 在 OrthographicCamera 分支，將 NDC x/y 與 near／far 對應 z unproject 成 ray origin，direction 由 camera world matrix 變換 local (0,0,-1) 並 normalize。PerspectiveCamera 分支則由 camera world position 發射方向依螢幕位置變化的 rays。
- Raycaster.intersectObjects(objects,recursive) 對傳入 array 逐項呼叫內部 intersect；layer 不匹配的物件不 raycast；recursive=false 不遍歷 children；最後依 hit distance ascending sort。
- Mesh.raycast() 先測 geometry.boundingSphere（若 null 才計算），將 sphere 轉 world space，再檢查 ray near／far；之後將 ray 轉 local space，若 boundingBox 已建立才做 ray-box test；最後依 index 或 position 三個頂點一組線性掃描 triangles，並遵守 groups、drawRange、material side。沒有 BVH。
- checkIntersection() 呼叫 Ray.intersectTriangle()；BackSide 會反轉 triangle 頂點順序，FrontSide 開啟 backface culling，DoubleSide 不因正反向直接排除。
- checkGeometryIntersection() 由 hit local point 及三角形頂點計算 barycentric weights，對 UV／UV1／normal 做線性插值，再將 point 轉 world space。這是 pull hit 定位資料，不是 GPU picking。
- Triangle.getBarycoord() 的 denominator 是 Gram determinant；實作只在 D===0 時判定 degenerate，不使用 epsilon。接近共線但非精確退化的 triangle 可能產生病態 weights，native 應依 model-space scale 選容差並驗證不會大量拒絕原本可用面。
- Plane.setFromNormalAndCoplanarPoint() 複製 normal 並設 constant=-point·normal；Ray.distanceToPlane() 計算 t=-(origin·normal+constant)/(normal·direction)。denominator 精確為 0 時只有 ray origin 已在 plane 才回傳 0；t<0 則回傳 null。這些是 drag ray-plane intersection 的實際邊界條件。

#### 9.13.3 BufferGeometry、attributes 與 WebGL buffer upload

- BufferGeometry.computeVertexNormals() 對 indexed geometry 每個 triangle 計算未正規化 face cross product，累加到三個頂點，再逐頂點 normalize；因此是 area-weighted normals。non-indexed path 把同一 face normal 寫給三個獨立 vertices。
- BufferAttribute.needsUpdate=true 只遞增 version；不是立即 GPU upload。setUsage(DynamicDrawUsage) 只設定 usage hint；addUpdateRange() 才提供 partial update ranges。
- WebGLGeometries.update() 逐項檢查 geometry attributes；WebGLAttributes.update() 首次呼叫 createBuffer() 用 bufferData 建 GPU storage；version 改變時 updateBuffer()。本 app 沒呼叫 addUpdateRange()，所以更新通常呼叫完整 array 的 bufferSubData。若使用 update ranges，r174 會先排序並合併相鄰／重疊範圍。
- WebGLBindingStates.setup() 綁定 VAO、更新 index buffer、確認 shader attribute locations，並在需要時 setup vertex attributes；它不計算布料位置或法線。
- WebGLAttributes.update() 若既有 buffer 的 array.byteLength 改變會 throw，不會自動 resize。native 若採容量預留或資源重建，必須明確處理 capacity、valid count、lifetime 及 draw range。
- 本頁 CPU typed arrays 是 geometry data owner；needsUpdate 使 Three.js 延後至 render 提交時同步 WebGL buffers。這證明原始頁面不是 GPU compute cloth；改成 GPU compute 是 native 執行模型改變，等價性須在 state update、normal、collision、buffer hazards 和結果影像上獨立核實。

#### 9.13.4 ShaderMaterial、program cache、render list 與 rasterization

- ShaderMaterial 保存 vertexShader、fragmentShader、uniforms、defines 等；預設 forceSinglePass=true，但 app 為絲襪材質明確覆寫 forceSinglePass=false。不能把 class default 誤當 app 的實際設定。
- WebGLPrograms.getParameters() 依 material、geometry、lights、shadows 收集 shader parameters；getProgramCacheKey() 把 shader identity、defines、output color space 及其他編譯選項組成 cache key。WebGLProgram 再建立 program、生成 prefix／defines、編譯並 link vertex／fragment shaders。
- WebGLRenderer.render() 更新 scene／camera matrices、projection frustum；projectObject() 跳過 invisible／layer mismatch objects，對可見 mesh 做 frustum culling 並建立 render lists。renderScene() 依 opaque、transmissive、transparent 順序提交 render objects。
- WebGLRenderLists 的 opaque sort 依 groupOrder、renderOrder、material.id、z、id 排序；transparent sort 依 groupOrder、renderOrder、反向 z、id 排序。這是 object sorting，不能保證透明 mesh 內每個 triangle 都 back-to-front。
- WebGLRenderer.renderObject() 對 transparent、DoubleSide 且 forceSinglePass=false 的 material，先把 side 暫設 BackSide draw 一次，再設 FrontSide draw 一次，最後還原 DoubleSide；這是本頁絲襪材質的實際 two-pass 條件。若 native 改 single pass，須核對 back-face normals、two-sided lighting、blend 及 depth write。
- Native `silk_renderer_draw_stocking_leg()` 已使用兩個 rasterizer states 複製 pass 次序：`D3D11_CULL_FRONT` 先留下 back-facing triangles，`D3D11_CULL_BACK` 再留下 front-facing triangles；兩者共用原有 stocking VS/PS、alpha blend 與 no-depth-write state。每腿的兩 pass 相鄰執行，兩腿仍依 HTML `renderOrder` 先遠後近。`stocking.hlsl` 的 `normal_light` 會依 view direction 翻轉 shading normal；未增加 shader variant 或 C/HLSL buffer ABI。
- app 設 stocking transparent、depthWrite=false，兩腿 renderOrder 為 1／2；opaque skin／briefs 的 depth write 與 stocking transparency 必須分開處理。triangle order、face side 及兩層 stockings 的重疊順序共同決定最終顏色。

#### 9.13.5 Texture 與 offscreen render target

- CanvasTexture(canvas) 繼承 Texture 並立即設 needsUpdate=true；Texture.needsUpdate 會增加 texture version 並標示 source dirty。TextureLoader.load() 經 ImageLoader 載入，完成後將 image 寫入 Texture 並設 needsUpdate。
- DataTexture 接受 typed pixel data、width／height／format／type，預設不產生 mipmaps、flipY=false、unpackAlignment=1；適合本頁 192×1 edge profile 這類程式資料貼圖。
- DepthTexture 只接受 DepthFormat／DepthStencilFormat，DepthFormat 預設 UnsignedIntType、NearestFilter、不產生 mipmaps。這是深度資料，不可當一般 RGBA 色彩貼圖解讀。
- WebGLRenderTarget 繼承 RenderTarget；r174 RenderTarget 預設 samples=0、generateMipmaps=false。原始 yarn shadow target 無額外 samples 設定，因此它不是 MSAA shadow target；canvas context antialias=true 不能推導至自建 offscreen targets。
- WebGLTextures.setTexture2D() 以 texture version/source version 判斷是否需要 upload；uploadTexture() 再處理 pixelStore、color-space conversion、format/type、sampler parameters 及 GPU storage。render-target texture 由 framebuffer 建立／管理，不走一般 CPU image upload 的相同分支。
- yarnShadows IIFE 以每腿獨立 target、caster scene 及自訂 ShaderMaterial 建立 intact-yarn depth／coverage；只有 geometry position／texture version、fabric parameter 或 light state 改變時才重新 render。基礎 intact-yarn shadow 屬於完整絲襪外觀；依賴 opening mask 的 loose/frayed yarn 增量才可因不做 tear 而排除。

#### 9.13.6 對原生 GPU／CPU 分工的推論邊界

原始 app 的 cloth/skirt solver 在 main JavaScript thread；Three.js 在 CPU 端管理 typed arrays、geometry、ray intersection、normal generation 及 resource version；GPU 主要負責 rasterization、vertex／fragment shader、texture sampling 與自訂 yarn shadow rendering。這是由 app 實際執行呼叫得出的事實，不是性能建議。

native 可以將 particle／patch update、裙布 PBD、normal reduction 或 picking acceleration 移到 GPU／worker，但至少要分別證明：
1. 每個 solver state transition 的輸入時刻與更新順序；
2. neighbor graph、constraint order、collision projection 及 shared stitch copies；
3. normal winding、area weights、seam aggregation 及 degenerate fallback；
4. CPU／GPU resource ownership、dispatch barrier、UAV／SRV／VB state transition 及 ping-pong；
5. draw-time position、normal、UV、stretch、texture coverage、depth/blend 及 render order；
6. 相同初始 pose／pointer trajectory／fixed-step 時序下的數值誤差與最終 rasterized output。

僅把演算法移至 GPU、減少 draw calls 或採用較高階 shader profile，都不能單獨構成效果等價或效能更高的證明。效能結論仍須由 GPU timestamp、CPU profiling 及 capture 實測。

## 10. 重要數值限制與等價性檢查

1. **Hermite**：landmark x 必須嚴格遞增；區間寬度不得為零。harmonic tangent 不是任意輸入下的全域 shape-preserving 證明。
2. **Normal**：cross product 長度可能為零；normalize 前需有 fallback。area-weighted normal 與 unit-face average 不同。
3. **Barycentric**：退化 triangle 需拒絕或 fallback；不可無條件除 determinant。
4. **Radial collider**：radial distance 接近零時不可除以零；必須採穩定方向 fallback。高度與角度 interpolation 的邊界／週期處理需一致。
5. **Spring integration**：顯式更新對 $`k`$、$`\gamma`$、$`\Delta t`$ 敏感；改 timestep、substep 數或更新順序會改變阻尼與振盪。把一次 $`\Delta t`$ 改成兩次 $`\Delta t/2`$ 並非一般情況下數值完全相同。
6. **PBD**：shared nodes 使 sequential projection order-dependent；三輪 constraint pass 不等於精確解出全部 constraints。
7. **Parallelization**：HTML face correction 的 serial in-place semantics 與 GPU source-snapshot gather-sum 不同；Native 以 sample participants 的平均 patch weight 作共同 taper，讓同一 sample 的各頂點收到一致位移，再由 per-particle invocation 累加。這仍是有意採用的新數值模型，須以可觀察效果核對。
8. **Transparency**：alpha、blend、depth write、double-sided state、draw order 缺一不可；透明 mesh 排序需隨視角／幾何關係更新。
9. **Shader detail**：fwidth 只描述 screen-space derivatives，並不代替完整 texture mipmapping；視距、解析度、anisotropy、normal frequency 都會影響結果。
10. **Performance claims**：沒有 profiling 與 GPU capture 時，只能指出潛在成本與可用 gating，不能宣稱某一方案一定更快。

## 11. 對 native 專案有用的語意清單

### 必須保留或以更精確方式實現

- 以 profile／Hermite 定義 body、leg、pelvis 的 rest surface，並讓 stocking／briefs／collision 共用同一基準。
- 兩腿 UV chart 在 rise 處的 stitched representative topology；同步 copies 與 area-weighted normals。
- 120D 墨黑 plain stocking 的 density、view-angle compensation、stretch retention、knit detail filtering 與 anisotropic yarn reflection。
- Stocking hit 到 patch／stitch graph 的 mapping、camera-facing drag plane、spring／damping、neighbor coupling、單側限制及 radial collision。
- 短裙預設 cut／pleat／waist／hem 幾何、render-to-simulation mapping、Verlet integration、length／shear／bend constraints、pin、collision hull 與 panel order。
- Fixed timestep 與同一 substep 的 tights-contact deposit → skirt collision update 資料順序。
- Orthographic zoom anchor、自由 yaw／pitch，以及本專案指定的 camera-plane right-button pan。
- Transparent stocking 的 blend／depth／render-order 語意與細節 anti-aliasing。

### 明確不移植

- 背景音樂與其自動播放／toggle 流程。
- 設置面板、材質選單、denier／elastic 可調 UI、裙料切換。
- 手／手套模型；只需輸入拖曳功能與正確的 garment response。
- Tear、hole、undo、repair、tear relief，以及 tear-specific 的 frayed／loose-yarn coverage 增量。
- 其他絲襪花色、魚網／蕾絲 pattern、其他裙料及其 swatches。

原始 HTML 的 yarn shadow 同時含基礎 intact-yarn depth／coverage 與 tear 後的 frayed-yarn 增量。前者即使完整絲襪沒有破洞仍會投影到 skin shader，為還原原始服裝遮蔽應保留；依賴 integrity opening 的 loose/frayed yarn 增量及 updateTearRelief() 才是本專案可省略的 tear-specific 流程。skirt hem edge profile 是另一個獨立機制，仍可用來呈現裙擺對腿部的柔和遮蔽。

## 12. 原始碼索引與來源

以下連結均指向本文件查核時的 repository source。原始 HTML 行號以該 blob 為準。

### 12.1 原始 silk.html

- [silk.html（完整原始頁面）](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html)
- [Procedural textile texture generator，lines 38,342–38,600](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L38342-L38600)
- [Renderer、shared shader、profile／body／leg／stocking geometry，lines 38,601–39,886](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L38601-L39886)
- [Briefs、skirt geometry、dressHull 與 drape solver，lines 39,887–41,348](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L39887-L41348)
- [Tear relief 與 yarn shadow，lines 41,349–41,536](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L41349-L41536)
- [Camera、ray picking、grab、physics、interaction 與 animate，lines 41,537–43,888](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L41537-L43888)

### 12.2 Native source

- [Geometry／profile／mesh construction](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/geometry.c)
- [Stitch representative graph](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/stitch.c)
- [Skirt simulation、collision、render mapping](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/skirt.c)
- [GPU cloth compute shader](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/cloth_cs.hlsl)
- [Stocking vertex／pixel shader](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/stocking.hlsl)
- [Skirt shader](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/skirt.hlsl)
- [D3D11 compute dispatch 與 render pass](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer_draw.c)
- [Renderer camera 與 edge-shadow resource](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/renderer.c)
- [Worker pool](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/jobs.c)
- [Scene build dependency order](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/scene.c)
- [Brushed-wool texture generator](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/wool.c)

### 12.3 專案文件與規則

- [SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md)：原始 HTML 的完整執行與數學分析。
- [NAMING_CONVENTIONS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md)：C／HLSL 命名與跨語言資料規則。
- [GITHUB_MARKDOWN_LATEX_RULES.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/GITHUB_MARKDOWN_LATEX_RULES.txt)：本文件的 inline／display math 格式依據。

### 12.4 Three.js r174 官方原始碼

以下為與本文件第 9 章呼叫鏈對應的上游 r174 檔案；它們用來確認打包 bundle 的 app-facing API 及 renderer 內部執行方式。來源為 Three.js 官方 repository 的 r174 tag：

- [Object3D.js](https://github.com/mrdoob/three.js/blob/r174/src/core/Object3D.js)：scene graph、local/world matrix、lookAt。
- [OrthographicCamera.js](https://github.com/mrdoob/three.js/blob/r174/src/cameras/OrthographicCamera.js)：orthographic projection matrix。
- [Raycaster.js](https://github.com/mrdoob/three.js/blob/r174/src/core/Raycaster.js)：setFromCamera、intersectObjects、hit distance sorting。
- [Ray.js](https://github.com/mrdoob/three.js/blob/r174/src/math/Ray.js)：intersectPlane、distanceToPlane 與 ray parameter。
- [Plane.js](https://github.com/mrdoob/three.js/blob/r174/src/math/Plane.js)：setFromNormalAndCoplanarPoint 與 plane equation。
- [Camera.js](https://github.com/mrdoob/three.js/blob/r174/src/cameras/Camera.js)：getWorldDirection 與 matrixWorldInverse。
- [WebGLBindingStates.js](https://github.com/mrdoob/three.js/blob/r174/src/renderers/webgl/WebGLBindingStates.js)：VAO／vertex attribute binding 與 GPU buffer association。
- [WebGLShadowMap.js](https://github.com/mrdoob/three.js/blob/r174/src/renderers/webgl/WebGLShadowMap.js)：內建 shadow map 預設 disabled 與 render gate。
- [Mesh.js](https://github.com/mrdoob/three.js/blob/r174/src/objects/Mesh.js)：bounding-volume tests、local-space ray、triangle iteration、side filtering。
- [Triangle.js](https://github.com/mrdoob/three.js/blob/r174/src/math/Triangle.js)：face normal、barycentric coordinates、attribute interpolation。
- [BufferGeometry.js](https://github.com/mrdoob/three.js/blob/r174/src/core/BufferGeometry.js)：indexed／non-indexed geometry、computeVertexNormals。
- [BufferAttribute.js](https://github.com/mrdoob/three.js/blob/r174/src/core/BufferAttribute.js)：typed-array attributes、version、usage、update ranges。
- [WebGLAttributes.js](https://github.com/mrdoob/three.js/blob/r174/src/renderers/webgl/WebGLAttributes.js)：bufferData／bufferSubData、attribute version tracking。
- [WebGLGeometries.js](https://github.com/mrdoob/three.js/blob/r174/src/renderers/webgl/WebGLGeometries.js)：geometry attribute resource update。
- [WebGLRenderLists.js](https://github.com/mrdoob/three.js/blob/r174/src/renderers/webgl/WebGLRenderLists.js)：opaque／transmissive／transparent classification 與 sorting。
- [WebGLRenderer.js](https://github.com/mrdoob/three.js/blob/r174/src/renderers/WebGLRenderer.js)：scene projection、renderObject、double-sided transparent two-pass、render target routing。
- [WebGLPrograms.js](https://github.com/mrdoob/three.js/blob/r174/src/renderers/webgl/WebGLPrograms.js)：shader parameter 與 program cache key。
- [WebGLTextures.js](https://github.com/mrdoob/three.js/blob/r174/src/renderers/webgl/WebGLTextures.js)：texture upload、sampler state、render-target texture。
- [Matrix4.js](https://github.com/mrdoob/three.js/blob/r174/src/math/Matrix4.js)：lookAt basis、matrix multiplication、orthographic projection。
- [Vector3.js](https://github.com/mrdoob/three.js/blob/r174/src/math/Vector3.js)：homogeneous point transform、direction transform、quaternion transform、project／unproject。
- [ShaderMaterial.js](https://github.com/mrdoob/three.js/blob/r174/src/materials/ShaderMaterial.js)：custom shader、uniforms、forceSinglePass default。
- [WebGLProgram.js](https://github.com/mrdoob/three.js/blob/r174/src/renderers/webgl/WebGLProgram.js)：shader prefix、compile、link。
- [WebGLRenderTarget.js](https://github.com/mrdoob/three.js/blob/r174/src/renderers/WebGLRenderTarget.js)：WebGLRenderTarget concrete class。
- [RenderTarget.js](https://github.com/mrdoob/three.js/blob/r174/src/core/RenderTarget.js)：render target defaults including samples and mipmaps。
- [Texture.js](https://github.com/mrdoob/three.js/blob/r174/src/textures/Texture.js)：texture version、needsUpdate、UV transform。
- [CanvasTexture.js](https://github.com/mrdoob/three.js/blob/r174/src/textures/CanvasTexture.js)：canvas-backed texture constructor。
- [TextureLoader.js](https://github.com/mrdoob/three.js/blob/r174/src/loaders/TextureLoader.js)：ImageLoader completion and texture update。
- [DataTexture.js](https://github.com/mrdoob/three.js/blob/r174/src/textures/DataTexture.js)：typed-array texture configuration。
- [DepthTexture.js](https://github.com/mrdoob/three.js/blob/r174/src/textures/DepthTexture.js)：depth texture format and sampler defaults。

## 13. 結論

對 native 專案最有價值的不是照搬 HTML 的 UI 或 Three.js 結構，而是保留其幾何與資料流語意：共用 rest surface、rise stitched topology、patch-based stocking pull、camera-facing drag plane、skirt low-resolution simulation 到 high-resolution render mapping、radial contact hull、anisotropic yarn shading，以及 fixed-step 的跨服裝資料相依。

GPU compute、CPU worker pool、D3D11 draw calls 是 native 的執行手段，不是原始頁面本身的行為。要判斷優化是否等價，必須分開核對幾何位置、物理 state transition、碰撞約束、材質 coverage、透明混合與最終 rasterization。不可把不同 stretch metric、不同 constraint traversal、不同 time integration 或不同 transparency state 僅因名稱相似而視為相同。

本文件是基於指定 blob 的靜態原始碼核對與數學拆解；沒有聲稱完成 browser visual comparison、GPU profiling、frame capture 或 benchmark。這些實測結果若尚未執行，必須保持為未驗證事項。

## 14. 函式級實作契約：DirectX 11.1 移植所需的底層規格

本章補足 §9.12 中函式群責任摘要與實際可實作規格之間的缺口。描述只以本分支 silk.html 應用程式程式碼為依據；不把 Three.js 物件名稱當成 native API，也不把尚未實測的 native 實作視為已證明等價。

### 14.1 座標、單位與資料布局

1. **模型座標**：下文的幾何與 solver 數值均為原始 model-space units，不是公尺、毫米或 SI 物理量。模型垂直軸為 y；前後方向由 z 表示；裙擺及腿部截面的繞軸角度使用 atan2(x,z-centerZ)。不得直接把重力常數、速度、距離當作 SI 值。
2. **Body local 與 world**：身體、腿、絲襪、短裙的幾何頂點是在 body local space。Raycaster 的 hit point 是 world space；開始拉扯時先以 body.worldToLocal 轉換，drag plane 則在 world space 建立。拉扯向量在送入 local-space solver 前，需反向套用 body rotation；不能把平移、位置和方向向量混用。
3. **三角形及索引**：grid 生成 indexed triangles。每個頂點的 position 為連續 x,y,z；UV 是獨立 attribute；stretch 是每個頂點一個 scalar；restWale、riseWeave 是每頂點三個分量。兩個腿部 UV chart 可以在 rest space 共點，但仍是不同 vertex indices。
4. **物理與顯示資料分離**：絲襪 patch 的節點狀態（位移、速度、權重、法線、鄰接）不等同 render vertex。短裙 drape 的低解析度 simulation nodes 也不等同短裙 render mesh vertices；後者依四個 simulation nodes 的權重插值。
5. **資料有效期**：rest 是 solver 參照；position 是當前可見位置；normal 是由當前三角形幾何計算的衍生資料；stretch 是送入 shader 的衍生資料。更新位置後，必須在正確階段更新 normals、strain、bounding volume 與 GPU buffer。不得讓 shader 讀到新位置配舊法線或舊 strain。
6. **Stocking draw ranges**：兩腿仍是獨立 UV／particle charts，但其 indices 可存於同一 index buffer 的兩個連續區段。native 建立時記錄 `stock_leg_index_offset[2]` 與 `stock_leg_index_count[2]`；index 0 對應 side=-1，index 1 對應 side=+1。兩段皆須非空、count 為 3 的倍數、連續且完整覆蓋 `stock_index_count`；每段索引只能引用相應腿的 vertex block。此 metadata 只控制 draw 分段，不改變 C/HLSL particle stride 或 shader layout。

### 14.2 共用數學 primitive

以下函式不依賴 Three.js 場景物件，應以純數學函式實作；輸入範圍與退化條件亦須保留。

| 函式 | 輸入／輸出契約 | 實作要求 |
|---|---|---|
| smooth(lo,hi,x) | 三個 scalar，回傳 scalar | t=clamp((x-lo)/(hi-lo),0,1)；回傳 t*t*(3-2*t)。所有呼叫點都要求 hi>lo；native debug build 應檢查無效區間。 |
| gauss(x,c,w) | scalar，回傳 scalar | 回傳 exp(-((x-c)/w)^2)；w 必須非零。 |
| curveSlopes(rows) | 有序 landmark rows；回傳每個 landmark、每個欄位的斜率 | 先計算每段 h=Δy/Δx。端點用相鄰 secant；內點若左右 secant 乘積不大於零，斜率設為零；否則使用 w0=2*h1+h0、w1=h1+2*h0、m=(w0+w1)/(w0/h0+w1/h1)。這個 limiter 是 shape-preserving tangent 選擇，不可換成未限幅的中央差分。 |
| sampleCurve(rows,slopes,x,column) | landmarks、對應斜率、查詢 x、欄索引；回傳 scalar | 找到滿足 x<=rows[i+1].x 的區間；t=clamp((x-x0)/(x1-x0),0,1)；使用 cubic Hermite basis：(2t³-3t²+1)p0+(t³-2t²+t)Δx*m0+(-2t³+3t²)p1+(t³-t²)Δx*m1。超出範圍時取首／末段並由 clamp 落在端點，不作線性外插。 |
| sampleProfile(y,column) | 模型高度及 profile 欄索引；回傳 scalar | 只轉呼叫 sampleCurve(profile,profileSlopes,y,column)；不得另套一組不同插值。 |
| torsoSection(y) | 模型高度；回傳 width、front、back | 三個輪廓欄位分別以相同 profile/Hermite 規則取樣；front、back 是相對截面中心的前後邊界資料，不是 world-space absolute Z。 |

所有 native 呼叫端都要防止 Δx=0、w=0、NaN 及無限值進入計算；原始輸入 landmark 是固定有效資料，這不等於 native 外部檔案輸入可不驗證。

### 14.3 Body、leg 與截面幾何

#### 14.3.1 主要形狀函式

| 函式 | 輸入／輸出 | 原始運算責任 |
|---|---|---|
| pelvicSurface(y,sn,cs,section) | 高度、截面角的 sine/cosine、torso section；回傳 3D point | 以 section 的 width/front/back 建截面橢圓，再疊加 sacrum、gluteal、cheek、abdomen 等局部 scalar relief。回傳值是完整表面位置，不是單純橢圓點。 |
| halfPelvis(y,side,s,c) | 高度、左右側、圓周參數；回傳 3D point | 在 pelvis 的前／後弧使用 pelvicSurface；越過側向弧時過渡至相應前後邊界。此函式建立腿部上端與骨盆的連續幾何。 |
| thighSurface(u,v,side) | u,v∈[0,1]、side 為左右側；回傳 3D point | y=v*3.92；以 (u-.5)*TAU 得角度，配合 profile 及 legCenter 取截面。其後依高度及角度疊加 patella、quadriceps、tibial ridge、tendon、calf heads、popliteal、hamstring、inner adductor、inguinal 及 pelvic join 等局部 relief。所有 relief 都在 body-local surface 上相加，不能移成貼圖假陰影替代幾何輪廓。 |
| legPoint(u,v,side,gap) | 圓周參數、高度比例、側別、可選 gap；回傳 3D point | 先呼叫 thighSurface；再套用以 archOffsets 為基礎的內側大腿 arch correction、anterior fairing、inguinal recess、posterior seat／gluteal fold 轉接；最後依 gap 沿表面法線方向偏移，並在縫合邊界做 smooth blend。gap=0 是 skin rest surface；絲襪呼叫使用小正值形成與 skin 的分離。 |
| legSectionPoint(u,y,side,gap) | 圓周參數、指定物理高度、側別、可選 gap；回傳該高度截面上的 3D point | 先以 y/torsoHeight 作初始 v，最多六次 fixed-point correction，使 legPoint(...).y 靠近目標 y；每次更新 v 後限制在 [0,1]；誤差低於約 1e-4 即停止。這是固定次數求解，不得宣稱對任意曲面保證收斂。 |
| legCenter(y,side)、halfDepth(y) | 高度及側別；回傳截面中心 x/z 或半深度 | 使用 profile 與分側的站姿／彎曲補償。碰撞截面及 patch 物理的座標中心均由此定義，不可另以 world origin 作圓心。 |
| cutHeight(theta) | 腿根角度；回傳 rise 下緣高度 | 以週期性 legOpening landmarks 和 Hermite slopes 取樣；跨 ±π 時必須維持週期連續。 |
| courseOffset(theta)、courseHeight(h,offset)、courseAtHeight(y,offset) | 圓周偏移、course 高度或物理高度 | 把左右不同的腿根／rise 位置映射至共同 knit course。courseAtHeight 用最多五次 fixed-point iteration 反求 course；不得將 height 直接線性正規化而省略這層映射。 |
| legAzimuth(u,side) | UV 圓周參數及側別；回傳該側的幾何角 | 保持左右腿鏡像的角度慣例；所有 cut、saddle、stitch、碰撞查詢都必須使用同一映射。 |

stanceHeight(y,side) 只對原始程式指定的一側套用低位站姿偏移，其高度衰減為 0.018*(1-smooth(2.76,3.19,y))；不得對左右腿對稱套用未經來源支持的額外位移。inguinalRecess、glutealFold、adductorWidth 和 archOffsets 是幾何場／衍生 lookup data，不是獨立 mesh；必須在建立腿部網格前完成其依賴的 profile／surface 取樣。

#### 14.3.2 grid、normal seam 與 UV topology

grid(U,V,point,side) 的契約：

1. 建立 (U+1)*(V+1) 個頂點；u=i/U、v=j/V，每個頂點呼叫 point(u,v) 取得位置，並將 (u,v) 寫入 UV。
2. 每個 cell 的兩個三角形固定使用 (a,a+1,b+1) 與 (a,b+1,b) 的 winding；native index winding 必須配合之後的正面／背面與法線規則。
3. 當 side 指定左右腿時，在 saddle 區按來源的 medial-angle 條件略過不屬於該側的三角形；不能只把頂點移到原點後仍保留所有三角形。
4. 建立 normals 及 bounding sphere。動態更新 position 後，需重新計算法線及 bounding volume；若採自行管理的保守 bounds，必須涵蓋所有可能位移。

closeNormalSeam(geometry,U,V) 對每一列的首尾頂點法線相加後 normalize，並寫回兩個 seam copies。腿部 saddle 的特定 row／column 另有 normal.x=0 的條件。這是**法線連續化**，不會焊接 position，也不會建立物理 adjacency。


#### 14.3.3 Pelvis 與 thigh surface 的 scalar field 公式

本節把前述 shape-field 名稱展開為可直接轉寫的數學項。所有座標仍是 body-local model units；Gaussian 定義沿用 §14.2 的 gauss(x,c,w)。

**Pelvis**

令 torso section 為 (width,front,back)，輸入方向分量為 (sn,cs)：

- x=width*sn，ax=abs(x)，mid=(front+back)/2，depth=(front-back)/2。
- F=max(0,cs)，B=max(0,-cs)，shaped=1-smooth(3.80,3.975,y)。
- glutealFold(ax)=3.008+.72*(ax-.275)^2+.035*gauss(ax,0,.11)。
- seat=gauss(y,3.38,.52)*smooth(glutealFold(ax)-.18,glutealFold(ax)+.14,y)。
- cheek=.048*gauss(ax,.34,.32)*seat。
- groove=(.148*gauss(y,3.31,.36)+.041*gauss(y,3.65,.33))*gauss(x,0,.096+.055*smooth(3.30,3.87,y))。
- sacrum=.023*gauss(y,3.99,.24)*gauss(x,0,.091)+.008*gauss(y,3.91,.18)*gauss(ax,.245,.11)。
- backArc=B^(1-.27*shaped)。
- belly=.030*gauss(x,0,.39)*gauss(y,3.86,.33)+.012*gauss(x,0,.30)*gauss(y,3.54,.25)。
- iliac=.023*gauss(ax,.55,.155)*gauss(y,4.00,.25)。

輸出 point=(x,y,z)，其中：

z=mid+depth*(F-backArc)+shaped*((groove+sacrum-cheek)*B+(belly+iliac)*F)。

注意 groove/sacrum/cheek 只由 posterior weight B 影響；belly/iliac 只由 anterior weight F 影響。backArc 的 exponent 又依 y 改變；不得將前後弧簡化成固定橢圓。

**halfPelvis**

theta=atan2(c,side*s)。當 abs(theta)<=.75*pi+1e-8 時，phi=2*theta/3，輸出 pelvicSurface(y,side*cos(phi),sin(phi),torsoSection(y))。否則取 pelvicSurface 在 (sn,cs)=(0,-1) 的 posterior z 與 (0,1) 的 anterior z，輸出 x=0、相同 y，z 在兩者間以 clamp(.5+c/sqrt(2),0,1) 線性插值。這個 branch 形成 pelvis 外側／背側的閉合轉接。

**Leg center 與截面**

- stanceHeight(y,side)=side<0 ? .018*(1-smooth(2.76,3.19,y)) : 0。
- bend=gauss(y,1.60,.70)。
- support=.407+.063*(1-smooth(.32,1.64,y))-.044*gauss(y,1.63,.56)+.022*smooth(2.10,3.23,y)。
- center.x=side*support+(side<0?.009*bend:0)。
- center.z=.5*(sampleProfile(y,2)+sampleProfile(y,4))+(side<0?-.085+.010*bend:.018)*(1-smooth(2.53,3.09,y))。
- halfDepth(y)=.5*(sampleProfile(y,2)-sampleProfile(y,4))。

adductorWidth(y,medial,c) 使用 thighArch 的 Hermite 欄位：gap=sampleCurve(thighArch,y,column 1)；rail 依 c>=0 取 column 2，否則 column 3；q=(1-medial)/(1-sqrt(1/2))；結果為 gap+(rail-gap)*q+.075*max(0,q-1)^2。

**thighSurface(u,v,side)**

先令 y=v*torsoHeight、a=(u-.5)*TAU、s=sin(a)、c=cos(a)、medial=-s*side；rx=sampleProfile(y,1)、rz=halfDepth(y)、center=legCenter(y,side)。anterior=max(0,c)，posterior=max(0,-c)，joint=side<0?1.59:1.63。

前膝骨面：

- height=(y-joint)/.147。
- halfFace=.32+.18*clamp((height+1)*.5,0,1)。
- capRadius=hypot((medial-.055)/halfFace,height+.074*medial)。
- facet=.023*exp(-capRadius^2.65)。

局部 scalar relief：

- recess=.023*gauss(y,joint-.10,.10)*gauss(medial,-.50,.25)+.015*gauss(y,joint-.05,.12)*gauss(medial,.56,.22)+.007*gauss(y,joint-.15,.065)*gauss(medial,.12,.36)。
- quad=.032*gauss(y,joint+.24,.18)*gauss(medial,.58,.34)。
- tibialRidge=.008*gauss(y,joint-.245,.145)*gauss(medial,.065,.24)。
- thighPlane=.014*gauss(y,2.39,.39)*gauss(medial,-.25,.44)。
- tendon=.010*gauss(y,1.44,.17)*s^2。
- calfHeads=.026*gauss(y,.97,.24)*gauss(medial,.44,.27)+.016*gauss(y,1.05,.23)*gauss(medial,-.40,.27)。
- hamstrings=.016*gauss(y,joint+.10,.25)*(gauss(medial,-.58,.21)+.78*gauss(medial,.58,.19))。
- popliteal=.020*gauss(y,joint-.025+.024*medial,.15)*gauss(medial,.03,.58)。
- calf=.022*gauss(y,.87,.30)*max(0,medial)+.014*gauss(y,1.07,.24)*max(0,-medial)。
- condyle=(.010+.005*medial)*gauss(y,joint+.02,.13)*medial^2。

初始 point：

x=center.x+(rx+calf+condyle)*s

y=y+stanceHeight(y,side)

z=center.z+rz*c+(facet+quad+tibialRidge+thighPlane-recess-tendon)*anterior+(popliteal-hamstrings-calfHeads)*posterior。

高位 pelvis blend 僅在 y>2.86 啟用：

- upper=halfPelvis(y,side,s,c)，blend=smooth(2.86,3.68,y)。
- saddle=3.255+.016*min(1,abs(c)/sqrt(1/2))-(.036+.033*posterior)*smooth(.50,.71,medial)*smooth(.12,.65,abs(c))。
- medialJoin=smooth(saddle-.139,saddle,y)*smooth(.51,.705,medial)。
- point.y += (y-point.y)*medialJoin；point.x += (upper.x-point.x)*blend。
- toSeat=smooth(2.87,3.44,y)，toBelly=smooth(2.86,3.57,y)，depthBlend=lerp(toBelly,toSeat,posterior)；point.z += (upper.z-point.z)*(depthBlend+(1-depthBlend)*medialJoin)。
- point.z -= .023*gauss(y,3.16,.161)*posterior。
- upperVolume=smooth(2.74,3.14,y)*(1-smooth(3.31,3.67,y))；point.z += .009*upperVolume*gauss(medial,.10,.82)*anterior。
- 若 y<3.918，front=smooth(.015,.24,point.z)，apron=.018*gauss(point.x,0,.29)*gauss(y,3.64,.21)，underturn=.029*gauss(point.x,0,.23)*gauss(y,3.255,.119)；point.z += front*(.62*apron-underturn)*(1-smooth(3.81,3.916,y))。

內側 adductor merge 僅在 medial>.42 且 2.48<y<3.68：

influence=smooth(2.48,2.71,y)*smooth(.42,sqrt(1/2)-1e-8,medial)；

inner=side*adductorWidth(y,medial,c)，upperX=halfPelvis(y,side,s,c).x；

target=lerp(inner,upperX,smooth(3.27,weldedHeight,y))；

point.x += influence*(target-point.x)。

pelvic inner recess 僅在 2.96<y<3.62：

turn=smooth(2.96,3.13,y)*(1-smooth(3.15,3.61,y))，inner=gauss(point.x,0,.19)；

point.z -= (point.z+.034)*turn*inner*.33。

**legOpening 與 course mapping**

legOpening 是以角度 degree 為 x 的週期 Hermite curve。呼叫 cutHeight(theta) 前先將 atan2(sin(theta),cos(theta)) 轉成 degree；首尾 tangent 強制設為零。saddleCourse=saddleStartRow*torsoHeight/legRows。

courseOffset(theta)=smooth(saddleAngle-.30,saddleAngle,abs(theta))*(cutHeight(sign(theta)*saddleAngle)-saddleCourse)，在 angle 接近 saddleAngle 時沿 cut line 平滑調整 course。

courseHeight(h,offset)=h+offset*(1-smooth(0,.19,abs(h-saddleCourse)))。

courseAtHeight(y,offset) 若 offset=0 或 abs(y-saddleCourse)>=.19，直接回傳 y/torsoHeight；否則從 h=y 開始，最多五次 h+=y-courseHeight(h,offset)，最後回傳 h/torsoHeight。

#### 14.3.4 legPoint 與 archOffsets 的完整建立

archOffsets 是建立腿部 mesh 前由 thighSurface 的 sagittal contour 推導，不是手工指定的任意 displacement table。常數：archCenterY=3.55、archCenterZ=-.035、archSamples=256。

建 contour 的次序：

1. 沿 theta=-saddleAngle，將 y 由 3.63 線性取樣至 saddleFloor(1)，共 81 點。
2. 沿 rise floor 從 f=1 走到 f=0，共 160 點，theta=saddleAngle+(TAU-2*saddleAngle)*f，y=saddleFloor(f)。
3. 沿 theta=+saddleAngle，將 y 由 saddleFloor(0) 線性取樣至 3.63，共 81 點。
4. 每點 u=.5+atan2(cos(theta),sin(theta))/TAU；p=thighSurface(u,y/torsoHeight,1)；z=p.z-archCenterZ、h=archCenterY-p.y；儲存 contour angle atan2(z,h) 與 radius hypot(z,h)。

對 i=0..256，令 a=pi*(i/256-.5)，在 contour angle 中找相鄰點並線性插值得 old radius。目標橢圓半深度 depth 在 a>=0 時為 .454，否則 .496；半徑：

radius=1/hypot(cos(a)/.396,sin(a)/depth)。

archOffsets[i]=radius-old。

legPoint(u,v,side,gap) 先取 thighSurface，然後按以下順序套修正：

1. **Inner arch correction**：若 abs(point.x)<.33 且 2.96<y<archCenterY，令 h=archCenterY-point.y、z=point.z-archCenterZ、r=hypot(h,z)；coord=clamp((atan2(z,h)/pi+.5)*archSamples,0,archSamples-.00001)，以相鄰 archOffsets 線性插值 offset。influence=(1-smooth(.085,.33,abs(point.x)))*smooth(2.96,3.12,y)*(1-smooth(3.43,archCenterY,y))。更新 point.y-=offset*influence*h/r、point.z+=offset*influence*z/r。
2. **Anterior fairing／inguinal recess／posterior volume**：只在 2.94<y<torsoHeight 執行。cosine=cos((u-.5)*TAU)，ax=abs(point.x)，h=point.y。front=smooth(.20,.68,cosine)*smooth(.043,.12,ax)*(1-smooth(.34,.55,ax))*smooth(3.04,3.18,h)*(1-smooth(3.38,3.60,h))。先以 thigh ellipse 與 lower-belly ellipse 取得 thigh、belly；overlap=max(0,.072-abs(thigh-belly))；skin=max(thigh,belly)+overlap^2/(4*.072)；point.z += .82*front*(skin-point.z)。隨後 point.z -= smooth(.045,.27,point.z)*inguinalRecess(point.x,h)。
3. **Posterior seat**：underSeam=(1-smooth(.060,.205,ax))*(1-smooth(3.28,3.50,h))；rear=(1-underSeam)*smooth(.23,.68,-cosine)*smooth(2.99,3.19,h)*(1-smooth(3.79,torsoHeight,h))*(1-smooth(.47,.69,ax))。rear>0 時，以 glutealFold(ax) 校正 sectionY，從 seatSections 取 peak/inset/breadth；medial=.60*exp(-(ax/(.64*breadth))^1.55)+.40*max(0,1-ax/.33)^2；target=-peak+inset*medial+.91*max(0,ax-.30)^2；point.z += rear*(target-point.z)。
4. **Posterior fold**：若 2.84<y<3.42 且 point.z<-.12，span=smooth(.004,.08,ax)*(1-smooth(.44,.72,ax))，back=smooth(.18,.76,-cos((u-.5)*TAU))，turn=.016*gauss(point.y,foldY-.007,.050)-.009*gauss(point.y,foldY+.095,.112)；point.z += span*back*turn*smooth(2.84,2.96,y)*(1-smooth(3.23,3.42,y))。
5. **Garment gap**：gap 非零時，center=legCenter(y,side)，medial=-sin((u-.5)*TAU)*side，sewn=max(smooth(3.18,3.68,y),smooth(3.03,3.31,y)*smooth(.70,.96,medial))；dx=point.x-center.x*(1-sewn)，dz=point.z-center.z，r=hypot(dx,dz)（若為零則取 1）；最後 point.x+=gap*dx/r、point.z+=gap*dz/r。

legSectionPoint(u,y,side,gap) 的初始 h=clamp(y-stanceHeight(y,side),0,torsoHeight)，p=legPoint(u,h/torsoHeight,side,gap)。最多 6 次，當 abs(y-p.y)>.0001 時更新 next=clamp(h+y-p.y,0,torsoHeight)；若 next===h 就停止，否則以 next 重算 p。這個迭代用來求指定 body-local height slice 的曲面交點；不得誤當成固定 v 的直接取樣。

### 14.4 Tights、rise 與跨 UV chart 縫合

#### 14.4.1 Rise surface

riseHeight(h) 在較高的 torso 區將 course height 平滑過渡至 tightsTop。tightsForm(theta,side,y) 在 y<=torsoHeight 取 saddleRail，高於 torsoHeight 則取 pelvicSurface；這是腿部下段與骨盆上段的兩種表面定義。

tightsSupport(theta,side,y) 的計算順序不能更改：

1. 以 tightsForm 取中心點 p。
2. 以角度 theta±0.002 的差向量作 across tangent；以高度 y±0.001 的差向量作 up tangent。
3. normal=normalize(-side * cross(across,up))。
4. 在 bifurcation seam 範圍內，將 normal 以 seam*0.87 混合至 saddleNormal 的 (0,ny,nz)；接著依 abs(p.x) 淡入 x 分量，再依 anterior 區域混合至正 z 方向。
5. 計算 overBrief，沿調整後 normal 偏移 0.004+0.019*overBrief。
6. 最後加上 anterior inguinalRecess 修正，並減去 over-brief 的中央 shallow recess 項。

因此 tights support 並非把原始皮膚沿一個固定 radial direction 推開；其 offset normal 會依 seam、前側斜面及 brief overlap 改變。

tightsGeometry(U,V,side)：

- 每個 UV grid point 先把 v*torsoHeight 經 courseOffset/courseHeight/riseHeight 轉成實際高度。
- 高度低於 2.94 時使用 legPoint(u,y/torsoHeight,side,0.004)。
- 落在 saddle cut 之外且越過 saddleStartRow 時不建立有效表面點／三角形。
- 其他位置使用 tightsSupport。
- 其後沿 ±saddleAngle 和 saddle start/end rows 產生 stations；以八條 bridge bands 把兩個 UV charts 的 rise 連接，按左右側使用不同 triangle winding；最後重新計算法線、normal seam 及 bounds。

#### 14.4.2 createLeg 的資料契約

每條腿分別建立 skin mesh 及 stocking mesh，並以 side=-1／side=+1 區分：

- U=legColumns、V=legRows；幾何網格每個 chart 有 (U+1)*(V+1) vertices。
- Skin 使用 legPoint 建立 rest surface；stocking 使用 tightsGeometry，兩者共用 profile 但不是同一個 geometry。
- 每個 stocking vertex 建立 restWale：由同一 column 的上、下鄰 row 差向量 normalize。
- 每個 stocking vertex 有 stretch scalar，初始為零；rest、baseCloth、baseSkin 保存建立時座標的副本。
- 原始 tear mask 是 1024*1536、初始全白；本專案不做 tear/hole，所以 mask 的動態破損、像素存取及修補不需要移植。若 yarn shadow pass 仍需要完整 coverage，使用等效的全覆蓋資料，不必保留可寫入的破損 canvas。
- cloth.userData.leg 在原始程式是 ray-hit 回溯至 leg state 的關聯；native 應以明確 owner/index 或 handle 取代，不要複製動態語言的 userData。

#### 14.4.3 riseStitches 與 joinKnitNormals

這組函式定義真正的跨腿縫合拓撲：

1. 每腿建立 riseIds[vertex]，初始為無效索引。
2. 遍歷 indexed triangles；第一個 vertex 的 y 低於 1.95 時跳過該 triangle；單一 vertex 的 y 低於 2.0 時不建立 stitch。
3. 將 rest position 三個分量各自乘 1e5 後四捨五入，組成 position key。相同 key 的不同腿／UV chart vertices 併入同一代表 stitch 的 copies。
4. 對每個有效 triangle 的三條邊建立雙向 adjacency；不能用 UV 距離或 grid 鄰接推斷縫合。
5. joinedStitches 是 copies.length>1 的 stitch。為每個 joined stitch 收集所有引用它的 incident triangle。
6. joinKnitNormals 對所有相關 triangle 計算未 normalize cross product 並累加，之後 normalize 一次，再將同一 normal 寫回所有 copies。

這裡同時存在三種關係：UV chart vertices、物理 stitch identity、共享 normal。它們不能以「焊接頂點」一個操作混為一談。native 若合併 vertex buffer，仍須保存 UV seam、材質 chart、索引與跨 chart adjacency 的獨立語意。

riseWeave 另建立連續材質 chart，約在 y=2.96..3.15 混合；其 chart x 由 0.5+0.43*x、chart y 由 0.84+0.13*atan2(z+0.055,3.65-y) 取得，並在 abs(x) 約 .13.. .31 淡出。它是 yarn direction／texture chart，不是 riseIds 的替代品。

### 14.5 Pelvic saddle、briefs 與短裙腰部支撐

#### 14.5.1 Saddle

- saddleRail(theta,side,y) 提供兩側 saddle rails。
- saddleCrown、saddleNormal、saddleSection、acrossSaddle 把 rails 之間的中間曲面建成連續截面。saddleNormal 以 d=0.0015 的鄰近樣本估計方向；靠近開口端點時使用 edge branch，避免將有限差分跨越不存在的面。
- pelvicSaddle 依 saddleStartRow、saddleEndRow、saddleIntervals 取樣並組成 indexed geometry；完成後反轉 triangle winding，再重新計算法線。它是 briefs/rise 的實體支撐，不是可省略的透明遮罩。
- briefWaist(theta) 定義 briefs 上緣；riseHeight、courseHeight 將 knit course 對齊到它與腿根的截面。

#### 14.5.2 Opaque inner briefs

modalBriefs 建立獨立 opaque inner garment，不能當成 body skin 的一部分：

1. 每側依 legOpening 的 cut height 和 briefWaist 建立 panel；高度方向使用 64 rows，角度細分受約 1.6° 上限及約 .009 高度步長約束。
2. panel 的每點沿下緣至上緣插值；中間距離以 min(t,1-t)*(upper-lower) 計算。
3. 其下段以 fittedTriangle 對 skin triangle 做 barycentric interpolation，插值 position 與 normal，再按 seam／ease 偏移；上段改由 pelvicSurface 提供。
4. 以 saddle stations 及 sew rows 把左右 panel 與 pelvic saddle 相連；binding 以中心線的 local frame、內側方向及 rim profile 建立多列 rolled geometry。
5. panel seam normals 經跨 chart 的 incident-face 平均；附近頂點另在半徑約 .054 的 spatial neighborhood 內按距離權重平滑。這與 joinKnitNormals 是不同階段、不同拓撲的操作。

任何 D3D11 重寫都必須保留 briefs 的 opaque depth coverage；若只保留一個穿戴者 skin mesh，裙擺與絲襪的 radial collision support 會失去原始 inner garment 這層支撐。

#### 14.5.3 Waist support 與 fitted skirt

waistbandTop(nx,nz) 定義 cut line 的前低側高形狀；waistSeamHeight 將同一形狀映射至裙腰 seam；waistbandEase 定義依方向改變的 wearing ease。waistRadius(y,nx,nz) 以 torso section 的橢圓解 ray radius；waistSupport 在 tights top 附近逐漸把 skin radius 與 dressHull.sample 的 layer support 混合；fittedWaistRadius 以 y 方向 ±.021 的兩側樣本作 chord fairing，並把 correction 限在 [-.001,.0028]。

fittedPleat(u,v) 的完整步驟：

1. 把 u 分成 18 個 sector；sector 內的 f 以 pleating(v) 和 folds 的 Hermite curve 扭曲，得到 phase。
2. 由 sector/phase 取得周向 base，加上 v 與 hem drop 相關的角度擾動。
3. 以 width(v)、depth(v) 的橢圓 cut 建 radial direction (nx,nz)。
4. 由 waistSeamHeight 取得腰部高度；由 sinusoidal arc、panel sag、fold layer、hem balance 算出 y。
5. 從 dressHull.sample(...,pattern=true) 讀取 hanging support；加上 .023 gap。
6. 以 pleating 得到 lip、gutter、valley；使用 sqrt((gutter-support)^2+.035^2) 平滑 valley；依 available distance 限制不同 fold layers 的 separation，避免層序反轉。
7. 在 waistFit(y) 區域，把 radial radius 混合至 fittedWaistRadius+seamThickness。

skirtColumns=18*32、skirtRows=36；腰部 fitting 的 blend 區間由 skirtSeamY-.267 至 skirtSeamY-.018 定義。這些 resolution 與常數是原始造型參數，不應只為降低 vertex count 而直接縮小。

#### 14.5.4 dressHull 的資料契約

dressHull 是 skirt／stocking interaction 的 radial contact field：

- y 範圍 2.39..4.39，144 個垂直 intervals；每圈 128 個 azimuth bins，首尾重複一欄封 seam。
- radii 儲存由 body／腿／briefs 外形建立的基礎支撐半徑；contact 儲存絲襪拉動時動態 deposit 的接觸半徑；liners 保存 modalBriefs 與 stockings 的 triangle cross-sections 對 hull 的外層限制。
- 建構 liners 時，將三角形與固定 y plane 相交；取得兩個交點後投影至 polar grid，在穿過的 bins 中取最大 radial support。
- 每個 y row 先建立腿部 ring 或 pelvic ring；以所有 ring points 計算 support planes。對每個查詢方向取 min(support[k]/dot(direction,normal[k]))（只接受 dot 大於 .05），再與 polygon edge ray intersection、liner radius 比較。中間 pelvis hollow 另有高度依賴 bridge 項。
- padding 為 .012-.011*waistFit(y)；最終 radius 是 surface/hull/liner 三者的最大支撐加 padding。
- hanging 自下往上以相鄰上 row 加上 .052+.036*abs(sin(azimuth)) 斜率遞推，用來讓自由裙片往下垂落；它不是 collision radius。
- sample(x,y,z,false) 以 azimuth/y 兩方向 bilinear interpolation 查詢 max(radii,contact)；sample(...,true) 改讀 hanging。
- deposit(x,y,z) 在 y 超界時直接忽略；若輸入 radius 小於基礎 hull radius 減 .015 亦忽略；否則以最近 bin 為中心，在 ±2 rows、±2 azimuth bins 內用半徑衰減更新 contact=max(old,new)，並同步 0/128 seam。
- clear() 將 contact field 全部清零，但不重建基礎 radii、hanging 或 liners。

不要把 dressHull.sample 和 dressHull.deposit 合併成同一資料。前者讀取支撐，後者只累積目前 fixed substep 產生的接觸。

### 14.6 材質 shader 與 yarn shadow

#### 14.6.1 Default black 120D hosiery

原始 shader 的初始材質參數是 20D／可變 ivory；native 的專案覆寫是黑色 120D、無 pattern。黑色染料取 vec3(.092,.091,.098)（ivory=0）；denier 固定設為 120，而不是照 HTML 初始值 20。普通黑色絲襪的 patterned=0，不走花紋 coverage 分支。

最重要的 coverage 方程：

- base = .246 + .0060*denier，120D 時為 .966。
- facing = abs(dot(N,V))。
- density = 1 - (1-base)^(1/max(.20,facing^(.71)))。
- fiberRetention(e)=1/(1+2.65*clamp(e,0,5))。
- thinSheet = 1-(1-clamp(density,.001,.992))^retained。
- 最後 alpha 為 clamp(density*intact,0,.98)。

knitDetail 以 UV 導數控制 minification 下是否仍解析 loops；來源的 knit UV frequency 為 (242,660)；另加入 wale band、slub noise、filament path。restWale 提供休息狀態 yarn direction；riseWeave 在 rise 接縫混合到共同 chart。shader 先以 UV derivative 估 tangent，再投影 rest wale，建立 W、T 及 N，再計算沿 yarn 的 softbox/silk/rim reflection。這不是一般 isotropic Blinn-Phong specular 的同義替代。

Stretch 會同時影響 coverage retention、rib emphasis、反光及局部 yarn highlight；不得只改顏色或 alpha 而忽略 stretch 的視覺用途。120D 的高密度使 coverage 大幅改變，因此 120D 是專案要求的刻意材質差異，必須按 120D 重新核對 opacity／透膚與 lighting，而不能拿 20D 的截圖當成等價基準。

#### 14.6.2 Skin 與 stocking contact shadow

skinAtUV 輸入 outward normal、warmth、golden、dryness、u、tiles、offset；從 dermis map 的 field/broad samples 推導 blood、pigment、follicle、albedo、grain、ridge slope、roughness，並在 tangent/bitangent frame 中建立微法線。sampleSkin 使用目前 skin UV；pelvicSkin 使用 atan2(vLocal.x,vLocal.z+.05) 重建 pelvis 周向 UV。illuminateSkin 輸入 SkinLayer、contact、cavity，結合 key light、fill、edge、back lamp 及兩個 microfacet-like reflection lobes。這些輸入值都是 shader 參數，不應在 CPU 每個 vertex 預先烘焙成固定光照。

yarnShadow：

1. 將 vLocal 經 yarnLightMatrix 投影到 light clip/texture coordinates，再轉到 [0,1]。
2. 超出 texture volume 則回傳零。
3. bias 為 .000075+.00016*(1-max(dot(N,L),0))。
4. 依 depth gap 決定 PCF step，clamp(.80+gap*320,.8,6)/1024。
5. 取 3×3 tap；中心列／欄權重各為 2，總權重除以 16。
6. 每個 tap 同時檢查 depth bias、contact gap 與 coverage .r/.g；無破損版本中 .g 的 frayed contribution 固定為零，只保留 intact yarn coverage。

yarnShadows 每條腿建立一個 1024² color/depth render target 及 caster scene；light camera 為 orthographic bounds ±2.20、near .25、far 9，focus (0,2.05,0)。光方向由 (-.73,.52,.87) 依 body quaternion 的 inverse 轉換。當 light direction 變化平方距離大於 .000018，或 cloth geometry version、coverage texture version、fabric color、denier 任一改變時，重畫該 shadow pass；其餘 frame 不重繪。

本專案沒有 tear/fray：可移除 tear mask 的 RGB damage channels、opening/fray shader 分支及其 dirty trigger；但如果保留 yarn shadow，就仍要提供完整絲襪 yarn coverage 的等效資料。不得因刪除 tear 就連完整布料對皮膚的 contact shadow 一起刪除。

#### 14.6.3 Skirt wool

createTextiles 的 brushedWool() 建立 512² procedural tile；LCG seed 為 13259，生成 17,500 根 fibre，其中最高約 1,250 根使用 raised-fibre 路徑。此 tile 是預設短裙 flannel/wool shader 所需的細纖維輸入之一。原始 fabric.skirt=0 是預設短裙樣式；本專案固定該樣式，無需搬移 wardrobe/swatches 或動態變更材質選單。

短裙 shader 的 pileUV／flannel 使用 wool tile 的色彩與 fibre channels，結合 skirt UV 上的 ribbon、selvage、groove、AO、grazing response。裙面另有 sparse skirt pile layer，沿法線偏移 .0048；這個 mesh 是可見 fibre silhouette，不等於把所有 fibre 都建成獨立 CPU geometry。

### 14.7 Stocking drag patch 與力學

#### 14.7.1 Picking 與 patch 建立

updateRay(e) 把 client coordinate 轉成 NDC：x=2*(clientX-left)/width-1，y=1-2*(clientY-top)/height；再用 camera 建立 world ray。

hitCloth() 對 skirt、hem、waistband、upper body、yoke、pelvic saddle、briefs 及左右 stocking meshes 作 nearest-hit query。若 hit 在 hemFacing，先由 hemAttachment 映射回主 skirt triangle；若 hit 在 skirt，回傳該 hit；若 hit object 無 leg owner，回傳 blocked；絲襪 hit 若 y<.02 則忽略。原始程式另依 tear mask pixel alpha 判斷破洞區域，無 tear 專案可移除此一像素測試。

beginGrab(leg,uv,worldPoint,face)：

1. 把 world point 轉為 body-local contact。
2. 取 hit triangle 的三個頂點，以 Triangle.getBarycoord 求 barycentric weights。
3. parkPatch() 先結束舊 patch 並把其 mesh 回復至 rest。
4. 若 contact.y>2.72 使用 risePatch；否則使用 legPatch。
5. 建立 patch state：triangle、bary、uv、worldAnchor、origin、target、held、age；以最大 weight 節點設 contactNode，並保存 anchor rest position。
6. 用 camera world direction 作 plane normal，在 hit point 上建立 drag plane。

手套／手模型只用來顯示接觸點，真正的拉扯從上述 hit、barycentric、patch 及 drag plane 完成；native 不需要建立 glove mesh 或手指 joints。

#### 14.7.2 一般腿部 patch：legPatch

- 輸入 leg 及 UV；從 U,V、命中 UV 及 sampleProfile(uv.y*torsoHeight,1) 取得當地 radius。
- reach=min(.68,2.6*radius)；周向列數 cols=ceil(U*reach/(TAU*radius))；垂直列數 rows=ceil(V*.73/torsoHeight)。
- 遍歷中心 row ± rows 與中心 column ± cols；column 以 modulo U wrap，保留 U seam；跳過 saddle cut 之外的無效 nodes。
- 對每個候選 node 計算 dx=(col/U-uv.x)*TAU*radius、dy=(j/V-uv.y)*torsoHeight、d=sqrt((dx/reach)^2+(dy/.73)^2)；只接受 d<1。
- node weight=(1-d)^2.35；loadWeight=(1-d)^1.35；保存當下 normal、零位移／速度及 row。
- adjacency 固定為同 row 左右 wrap neighbors、上 row、下 row；只保留已選入 patch 的鄰點。
- contactFaces 為符合四角都在 patch 內的 cell，保留四個頂點 position offsets，供後續 edge/triangle interior collision correction。
- anchorIndex=3*(centerY*(U+1)+centerX)，是 position float-array offset，不是 vertex index。

#### 14.7.3 Rise patch：risePatch

Rise 不是單腿 UV rectangle。起始點選 barycentric weight 最大的 triangle vertex，取得 leg.riseIds[anchor] 作 shared stitch ID。以 queue/seen 做 breadth-first traversal，沿 riseStitches[id].adjacent 搜尋；距離定義為 sqrt(((x-cx)/.68)^2+((y-cy)/.73)^2+((z-cz)/.68)^2)，d>=1 不展開、不加入。只把高度低於 tightsTop-.012 的節點加入 patch。

每個節點保存：
- shared stitch id、代表 vertex index、所屬 leg、跨 chart copies、row、目前 normal；
- weight=(1-d)^2.35、loadWeight=(1-d)^1.35；
- 位移 (dx,dy,dz) 及速度 (vx,vy,vz)；
- adjacency 僅保留本次 BFS patch 中的 neighbors。

回傳 meshLegs 是 patch 涉及的所有 owner legs；anchorIndex=anchor*3 是 position offset。拉扯後同一 stitch 的所有 copies 必須寫入相同 position。不可將此演算法簡化成只在命中腿的 UV chart 內作矩形 patch，否則 rise 會在跨縫處分裂。

#### 14.7.4 Pointer drag、target 與 physics(dt)

絲襪拖曳的 pointer move 先使 ray 與 camera-facing drag plane 相交，取得 world displacement。targetFromVector(delta) 的來源公式：

- length=|delta|。
- limit=.29+.56*(elastic/100)+denier*.0022。
- depth=.016+min(.40,length*.57)。
- targetLocal = inverse(bodyQuaternion) * (delta - depth*planeNormal)。
- tension=length/limit。

在本專案 fixed elastic=65、denier=120 時，這個 limit 的數值為 .918 model-space units。原始 HTML 的 tension>=1 會觸發 tear、rip sound 及 release；本專案明確禁止 tear，所以此 branch 必須移除，不能觸發 tear() 或用撕裂來終止操作。原始函式在 threshold 之外沒有定義不破損的持續拖曳行為；native 在 threshold 後如何飽和拉伸／保持接觸屬於專案需明確採用的政策，必須單獨記錄，不能冒稱是 HTML 已有行為。

physics(dt) 更新順序：

1. 若沒有 held patch 也沒有 skirt pinch，tension *= exp(-9*dt)。
2. 依 elastic=elasticPercent/100、是否 held、是否 rise 決定 spring/damping：
   - spring=held?760:(180+100*elastic)；
   - coupling=held?70:110；
   - damping=held?34:(rise?2*sqrt(spring):11.5+3*(1-elastic))；
   - velocity drag factor exp(-damping*dt)。
3. 計算 anchor-rest compensation：held 時 tx=target.x-(leg.rest[anchor].x-anchorRest.x)；tz 同理；ty=target.y。未 held 時目標為零。
4. 對每個 node 累加 neighbors 的 displacement difference，形成 coupling acceleration。
5. Rise node 另計算沿 normal 的 load、lift、tangential shear；slide factor 為 .08+.60*smooth(.09,.44,lift)，outward 為 (1-slide)*lift+.25*shear，把 force 拆成 tangent/normal 分量。
6. 更新速度：v=(v+((target*weight-displacement)*spring+neighborDelta*coupling)*dt)*drag；再以 displacement += v*dt 更新位置。
7. 先限制 node 不得穿過原始接觸面的反向半空間：inside=min(0,dot(displacement,normal))，扣除 inside*normal。
8. 把 rest+displacement 寫入可見 position；一般 leg patch 對 own leg 做 radial projection；y<3.23 時亦對 peer leg 做 projection。Rise patch 的高段由 shared stitched topology 管理；低段仍須保持原始 side。
9. 一般 patch 呼叫 clearPatchFaces 修正 face interior；rise patch 將代表節點 position 複製至全部 chart copies。
10. 更新每腿 vertex position dirty flag；當 node 高度大於 2.54 時呼叫 dressHull.deposit。
11. release 後以 contactNode 的 normal lift 及 inward velocity 判斷是否播放接觸效果；patch 在 age 超過 .98 s 後 parkPatch()。

此處原始 solver 直接修改陣列，屬於 sequential in-place integration；neighbor coupling 先讀所有 nodes 的舊 displacement，再進入位移寫入迴圈。若 native 改成多執行緒，必須拆開「讀取舊狀態」與「寫入新狀態」或使用明確的同步／雙 buffer，不能在未同步的情況下讓鄰點讀到部分更新後的 displacement。

#### 14.7.5 Radial collision 與 face correction

clearLegSurface(position,index,leg,fromX,fromZ,peer) 使用每腿預建的 257 個高度 rows；每 row 有 center 及 129 個 radial samples。將目前 y 扣除 stance height，再映射至相鄰兩 rows；線性插值中心及 radial radius。角度映射至 128 個區間，插值兩個 row 的半徑。peer collision padding 為 .010，own-leg padding 為 .005。若距中心大於 row bound 或距離大於 surface radius，直接回傳 false；若穿入則沿 radial direction 推回表面。角度 sample coordinate 是 0–128，不是 normalized 0–1；Native 的 `silk_leg_collider_radius()` 必須以 `clamp(angle,0,128)` 保留該範圍，再以 `min(127,floor(angle))` 和 `angle-k` 插值相鄰 entries。先前錯誤的 `saturate(angle)` 將方位查表壓縮至前兩個 entries，現已修正，並以非均勻 radial WARP fixture 覆核 bins 64、96。peer 情形若當前向量退化，或已跨到起始側反方向，使用 fromX/fromZ 恢復進入碰撞前的方向，避免節點從一腿穿到另一腿另一側。

clearPatchFaces(patch,peer,positions) 只對一般 leg patch 使用。HTML 以 patch.nodes 成員資格限制接觸修正，並不乘上連續 patch weight；Native 為配合 GPU gather 而在 sample 層級引入共同 taper（參與頂點權重的算術平均），這是視覺／數值穩定性取捨而非 HTML 原始行為：

- 每個 cell 以 corner offsets a,b,c,d 檢查兩個 edge midpoints (a,b)、(a,c)、一個 diagonal midpoint (a,d)，以及兩個 triangles (a,b,d)、(a,c,d) 的 centroid。
- y 高於 3.23 的 cell 跳過；先用 peer collider row 的 bound+.13 作 broad phase。
- 對 sample point 呼叫 peer clearLegSurface；若穿入，將得到的 x/z correction 同量加到該 sample 的所有來源頂點。
- 每輪完成後，再對所有 patch nodes 作 own-leg projection；高度低於 3.23 時再作 peer projection。
- 最多三輪；一輪未碰到任何 sample 即提早結束。

這不是 continuous collision detection，也不是對任意大時間步保證無穿透。必須保留 sample positions、三輪上限、early exit 與 in-place correction 順序。

#### 14.7.6 Strain、contact skin 與 pose

updateMeshStrain(patch) 先計算 anchor displacement length load。Rise patch 對每個 shared node 檢查 graph neighbors：以 rest edge length 大於 .002 為有效邊，取目前 edge length/rest length 的最大正伸長；每個 copy 寫入 extension+.95*load*loadWeight。一般 leg patch 比較 current/rest tangent frame：
- area=currentCrossLength/max(1e-6,baseCrossLength)；
- axial=max(currentAcrossLength/max(1e-4,baseAcrossLength), currentUpLength/max(1e-4,baseUpLength))；
- extension=.74*max(0,area-1)+.42*max(0,axial-1)+.95*load*loadWeight*smooth(.50,1,area)。
- U seam 的最後一欄複製首欄 extension。

updateContactSkin(patch) 只在 patch 非-rise 且該 leg 存在 holes 時執行；它依 cloth/rest separation 在 .006.. .045 之間 smooth blend，讓仍貼附的破損區 skin 保留 contact relief。因本專案沒有 holes，這整段 tear-related skin relief 可移除，不需要在完整 skin 上執行空迴圈。

poseTravel(y,leg) 定義受力時腿的局部位移：w=smooth(.38,1.61,y)^1.18*(1-smooth(1.66,3.00,y))；available=max(0,abs(legCenter(y,side).x)-sampleProfile(y,1)-.023)；輸出 x=min(w*.162,available)*-side、z=w*.055。setLegPose(leg,value) 將 calmRest／calmSkin 按 pose rows 平移；若仍有 live patch，保留 visible position 與 rest 的局部 offset；同步更新每個 collider row center，重算 skin/cloth normals 及 bounds。

tickReflex(dt) 是拉伸載荷引起的腿部 pose response，不是手模型。loaded=grab.held && tension>.065；onset 超過 .055 s 後以 tension／load-rate 建 target；response 使用 omega=18 上升、8.7 下降的解析 critically-damped update；另一側以 .88 的目標值、8.2/s 跟隨，body balance 以 6.5/s 跟隨。tear pulse .19 s 的觸發路徑要移除；loaded tensile response 可保留。settleReflex() 將所有 reflex state 歸零並令兩腿 pose 回到零。

### 14.8 Skirt drape solver

#### 14.8.1 Simulation state 與 topology

drape 的模擬網格不是 skirtColumns × skirtRows render mesh。其周向 nodes N=phases.length*18 個；垂直方向 M=18 intervals，node count=N*(M+1)。每個 node 有 rest、pos、prev、mobility、hem、clearance；另有 left/right/up/down neighbor offsets、wind arrays 及 node area/air response。

初始 rest node 由 fittedPleat(u,v) 取樣；mobility=clamp((.97-v)*7,0,1)，hem=(1-v)^1.27，clearance=.016*foldDepth(phase)*pleating(v)。以相鄰 across/down vectors 的 cross product 長度四分之一估算 local area；mobility 再乘 clamp(meanArea/max(.00001,area),.55,1.32) 及 1/(1.22+.93*exp(-row/1.35))。

#### 14.8.2 Constraints

建立 link 時保存 pair、rest length、stiffness。原始 links 依下列次序加入：

| Link | Offset | Stiffness |
|---|---:|---:|
| Circumference neighbor | (i+1,j) | .86 |
| Circumference 2-hop | (i+2,j) | .21 |
| Same pleat memory | (i+phases.length,j) | .042 |
| Vertical neighbor | (i,j+1) | .95 |
| Diagonal shear | (i±1,j+1) | .38 |
| Vertical 2-hop bend | (i,j+2) | .35 |

每條 constraint 使用目前兩端 delta、len，若 len<1e-6 跳過；corr=(len-restLength)/len*stiffness/(mobility[a]+mobility[b])；再按各自 mobility 分配相反位移。每個 substep 共做三輪；偶數輪按 link index 正向，奇數輪反向。這是**順序式 in-place PBD projection**，不是 Jacobi simultaneous solve。

#### 14.8.3 Wind、integration、pin 與 collision

updateAir(time,strength) 的 gust period 為 2 s；strength 為零或 phase 大於 1.24 時無 wind force。每個新 cycle 計算 heading .43+.49*sin(cycle*2.39)+.14*sin(cycle*.81)，並預先計算每 column flow delay .09*(along+1.25) 及 exposure .81-.19*along/hypot(x,z)。時間 envelope 為 smooth(0,.20,t)*(1-smooth(.51,.94,t))，再乘速度振幅、週期擾動與 exposure。

step(dt,stocking,windTime,windStrength)：
1. 更新 air；由 pinch、stocking held 或 wind 決定 awake；不活躍時直接 return。
2. damping=exp(-dt*(pinch?4.3:3.85))。
3. 對每個 mobility 非零的 node，gravity 固定 (0,-7.15,0)；有 wind 時用當前 position/previous 估速度、normal、normal pressure clamp(1.85*normalSpeed*abs(normalSpeed),-60,60)、drag .49*speed、lift .73*hem²*speed² 及 outward term。
4. stocking held 時依 rest-space xz 與 stocking origin 的 Gaussian distance、hem weight、reach，加入 40*influence 的 x/z force 及 y force。
5. 以 Verlet-like 更新：velocity=(pos-prev)*damping；accel=(rest-pos)*memory+calmPoseCorrection+force；pos+=velocity+accel*dt²；prev=current。memory=3.8+12.2*(1-hem)²。
6. 每輪 constraint solve 後套用 pinch pins，並對每個 mobility node 呼叫 radial collide。collision padding=.021+clearance。
7. quiet tail 期間若非 forced，使用 calmPose 將 position 與 previous position 同步漸進 blend 回預先計算的重力平衡形狀。

begin(hit) 將 hemFacing hit 先映射到主 skirt triangle；依 UV 取得 render triangle/barycentric，透過 render vertex 的四個 simulation ids/weights 分配至 simulation nodes。算出 anchor 後，選取 .11 model units 內且 mobility>0 的 nodes，pin weight=.62*exp(-dist/.0048)；若沒有 nodes 則 nearest node 使用 .7。pinPosition 以 hit triangle barycentric 讀取目前 render skirt positions，再轉回 world。release 解除 pinch 並喚醒 solver 進入回復期。

#### 14.8.4 Render mapping 與 flush

每個 render vertex 保存四個 simulation node ids 及 bilinear weights。flush 對每個 render vertex 計算：

render = renderRest + Σ(weight[k]*(simPos[node[k]]-simRest[node[k]]))。

隨後呼叫 separatePanels：先將 hem azimuth unwrap 到 waist angle 附近；以六輪鄰接 pairwise separation 防止 pleat 周向交叉；強制腰 seam 還原為 render rest；沿每列以 smooth(2.96,seamY,y) 把 hem angle 平滑轉回 waist angle；逐點再作 collision projection。

完成後依序更新 skirt position dirty flag、vertex normals、periodic normal seam、bounding sphere、hem facing geometry、edge shadow texture。updateHemFacing 由主 skirt surface 的 row interpolation 建 hem return/facing；pressed crease 會將 normal 往 radial direction 混合，並施加 inset/drop。hemAttachment 把 hem-facing hit 的 UV 轉成主 skirt mesh 上對應 triangle 與 barycentric weights，因此抓取 hem 與抓取 skirt 本體共用同一 solver。


#### 14.8.5 updateAir、collide、separatePanels 的逐步實作式

**updateAir(time,strength)**

- Gust period 固定為 2 s；phase=time mod 2。當 strength=0 或 phase>1.24 時，回傳 false，不產生風場。
- cycle=floor(time/2)。只有 cycle 改變時才更新方向及每個 column 的 delay/exposure：
  - heading=.43+.49*sin(2.39*cycle)+.14*sin(.81*cycle)
  - windX=cos(heading)、windZ=sin(heading)
  - 對 column i，從該 column 的 rest x/z（z 先減 dressHull.centerZ）計算 along=windX*x+windZ*z。
  - flowDelay[i]=.09*(along+1.25)
  - exposure[i]=.81-.19*along/sqrt(x*x+z*z)。原始 rest points 不在軸心；native 若允許外部幾何，仍應對分母作有效性檢查。
- 每個 column 的當前相位 t=phase-flowDelay[i]；包絡 envelope=smooth(0,.20,t)*(1-smooth(.51,.94,t))。
- 擾動項 variation=1+.115*sin(4.9*t+.65*cos(i/N*TAU))+.055*sin(8.3*t+i/N*TAU*2)。
- airSpeed[i]=(4.58+.12*sin(1.37*cycle))*strength*envelope*variation*exposure[i]；回傳值為「所有 column 的最大 airSpeed 大於 .00001」。這個 return 表示本次是否實際有足夠風力，不代表 UI 的風開關狀態。

**collide(buffer,floatOffset,pad)**

1. 讀取位置 x=buffer[i]、y=buffer[i+1]、z=buffer[i+2]；以 rz=z-dressHull.centerZ、r=sqrt(x*x+rz*rz) 取得相對裙擺中心的 radial coordinate。
2. 有效 padding 隨腰部 fitting 變化：padding=pad+(seamThickness-pad)*waistFit(y)。
3. 查詢 radius=dressHull.sample(x,y,z)+padding。
4. 只有 r<radius 且 r>1e-6 才投影；令 s=radius/r，寫回 x*=s、z=dressHull.centerZ+rz*s。y 不變。
5. 當 r 接近零時原始函式不作投影；native 可在該退化情況定義穩定 fallback，但不可任意選方向造成 seam 跳動。

這個 collision 是固定 y 截面上的 radial projection，不是 3D sphere collision；不可把 dressHull.sample 的 hanging mode 當成 collision radius。

**separatePanels(renderPositions)**

- hemSegments=skirtColumns，rowWidth=hemSegments+1。先由 renderRest 最後一列取得每個 waist angle；azimuth 為 atan2(x,z-dressHull.centerZ)，並以 unwrap(value,near)=value+TAU*round((near-value)/TAU) 對齊到預期周向位置。
- 從 renderPositions 第一列讀取 hem angle，unwrap 到對應 waist angle 附近。
- 做 6 次 circumferential pairwise separation。相鄰欄的允許角距為 space=.24*(waistAngles[col+1]-waistAngles[col])；跨最後一欄至第 0 欄時將下一角加 TAU。若 overlap=space-(hemAngles[next]+turn-hemAngles[col])>0，前一欄角減 overlap/2，後一欄角加 overlap/2。
- 以 end=hemAngles[0]+TAU 固定週期終點；依欄位順序將角度限制在前一欄至少加 .0007、且後方保留每欄 .0007 的區間，最後一欄設為 end。這避免 hem folds 在方位角排序上交叉。
- 每一欄先把最上方 waist seam vertex 精確還原成 renderRest。由 seam 向下逐列處理；每列 y 不得高於前一列限制的 ceiling，w=smooth(2.96,seamY,y)，角度為 hemAngle+(waistAngle-hemAngle)*w。保持該 vertex 當前 radial radius，以 x=sin(angle)*radius、z=centerZ+cos(angle)*radius 重建平面位置。
- 每個被重建的 render vertex 隨即呼叫 radial collide，padding 為 .016+renderClearance[vertex]；下一個 ceiling 設為目前 y 減 .003。因此 skirt 的周向 separation、waist seam restoration、height-dependent twist 及 collision 是有順序的串接，不能互換。
- flush 只在 dirty 時執行：先由每個 render vertex 的 4 個 sim node ids/weights，把 sim displacement 加到 renderRest；再呼叫 separatePanels；之後標記 position dirty、重算 vertex normals、關閉週期 normal seam、更新 bounding sphere、hem facing 及 edge shadow。不可在每個 simulation node 更新時重複執行 flush。
- reset 清除 pinch，將 pos/prev 設為 calmPose，awake=0 並標記 dirty。release 只有在 pinch 存在時才把 awake 設為 3.10，接著清掉 pinch。初始化以重力執行 208 個 1/90 s steps，將結果複製為 calmPose；這是預先計算的靜止下垂形狀，不是第一個 runtime frame 才開始從平板裙子下落。

**step 的 force 與 integration 展開**

前一節列出的 solver 次序再展開如下，以免把 wind、stocking pull 及 gravity 混成單一未定義 force：

- forced=windy || pinch || stocking；pinch 或 stocking 狀態存在時把 awake 重設為 3.10；只有 windy 時將 awake 至少設為 .80。若 awake<=0 直接 return；否則先扣除 dt，再更新 nodes。
- 每個 node 的 h=hem[a]、memory=3.8+12.2*(1-h)^2，初始力為 (fx,fy,fz)=(0,-7.15,0)。wind speed 取 airSpeed[a mod N]。
- 當 speed>.005：以 left/right/up/down node positions 的差向量 cross product 建當前 normal，除以 max(.00001,|cross|)。相對風加速度為 (ax,ay,az)=(windX*speed-vx, (.20+.56*h)*speed-vy, windZ*speed-vz)，其中 v=(pos-prev)/dt。normalSpeed 是其與 normal 的 dot product；pressure=clamp(1.85*normalSpeed*abs(normalSpeed),-60,60)；drag=.49*speed；lift=.73*h^2*speed^2；徑向 outward scalar 為 .50*lift/max(.01,sqrt(x^2+z^2))，x/z 的 z 以 dressHull.centerZ 為中心。三分量 wind force 再乘 airResponse[a]。
- 若 stocking state 存在且 stocking.held，令 d=stocking.target、o=stocking.origin，dx=rest.x-o.x、dz=rest.z-o.z，reach=smooth(2.08,max(2.45,rest.y-.12),o.y)，influence=reach*h*exp(-(dx^2+dz^2)/.52)。加力為 fx+=40*influence*d.x、fz+=40*influence*d.z、fy+=influence*(24*d.y+9*sqrt(d.x^2+d.z^2))。
- 每個座標分量分別作 Verlet-like update：velocity=(current-prev)*exp(-dt*(pinch?4.3:3.85))；crease=(calmPose-current)*(4.5+2.5*(1-h))（有 calmPose 時，否則為 0）；accel=(rest-current)*memory+crease+forceComponent；pos=current+velocity+accel*dt^2；prev=current。
- constraints 三輪照 §14.8.2 的 link order 執行；奇數輪反轉 edge index。每輪結束後套用 pinch pins，再對所有 mobility 非零 nodes 呼叫 collide(pos,3*a,.021+clearance[a])。
- 只有 calmPose && !forced && awake<.24 時進入 quiet tail；以 remaining=smooth(0,.24,awake)、previous=smooth(0,.24,awake+dt)、mix=1-remaining/max(1e-9,previous) 同步把 pos 與 prev 往 calmPose blend。兩者都要更新，否則會額外注入錯誤速度。

注意：本函式的 stocking 參數由 animate 傳入 grab state；它可能在 pointer release 後仍存在一段 patch settling period。forced 依該物件是否存在判斷，但 stocking force 僅在 stocking.held 為 true 時施加。native 若把兩個條件合併成同一個 bool，會改變 skirt quiet-tail timing。

### 14.9 Camera、pick 與專案指定的控制差異

原始相機為 OrthographicCamera。positionCamera 的相機相對位置是 (7*sin(yaw)*cos(pitch), 7*sin(pitch), 7*cos(yaw)*cos(pitch))，再加 cameraFocus 並 lookAt focus。updateLens 依 stage aspect 和 overviewHeight/zoomFactor 設置 left/right/top/bottom；zoomFactor 限制在 [1,8]。zoomAnchor 先 raycast 可檢視物件，沒有 hit 時與穿過 cameraFocus 的 view plane 相交；placeZoom 依 camera world right/up basis 重新定位 focus，使 anchor 留在指定螢幕位置。

原始 capturePointer 的控制語意：左鍵碰到布料開始拉扯；沒有 hit 時開始 orbit；右鍵或 shift+left 視為 rotate/orbit。原始 pitch clamp 約為 [-.13,.17] radians。這與本專案要求不同：

- native yaw 不限制累積角度；pitch 使用對稱 ±89.9° clamp，距 ±90° look-at pole 保留 0.1°，避免 world-up × forward 退化；非有限輸入回到 0。camera transform、pan、pick、drag target 共用同一 clamp。這比原始窄 pitch 範圍更符合本專案的自由檢視要求，但不宣稱包含精確垂直視線的奇異姿態。
- native 右鍵必須執行 camera pan，不可呼叫原始 startOrbit。Pan 位移必須沿相機 world horizontal/right 及 vertical/up basis，而非固定 world X/Y。螢幕拖曳方向與 focus 位移的正負號需依實際使用者控制測試確認。
- native 左鍵仍用 ray hit／drag plane 操作絲襪；空白處是否 orbit 依專案 UI 決策處理，不應讓右鍵 pan 與左鍵布料 drag 共用同一狀態。
- 可近距離觀察絲襪時，須同步調整 orthographic span、near/far、bounds 及 pick ray；不能只把 camera zoom 加大而讓模型裁切或 pick ray 仍使用舊 projection matrix。
- `positionCamera()` 的腿部 renderOrder 以 `0.78 sin(yaw)+0.10 cos(yaw)>0` 判斷。native 已在 `silk_geometry_build_stockings()` 記錄 side=-1、side=+1 兩段 index ranges，`silk_scene_is_complete()` 驗證它們連續、非空且三角形對齊；`silk_renderer_draw()` 依相同 yaw 決定遠腿與近腿，並由 `silk_renderer_draw_stocking_leg()` 對每腿先執行 back-face pass（`CULL_FRONT`），再執行 front-face pass（`CULL_BACK`）。每腿兩個 pass 連續完成，順序為遠腿後近腿。`stock_blend` 與 `stock_depth` 維持 alpha blend、LESS_EQUAL depth test、depth-write disabled；其他物件仍使用一般 `CULL_NONE` state。這補齊 per-leg object ordering 和 DoubleSide two-pass，但不代表已實現 per-triangle sorting 或 OIT，亦未完成多角度畫面比對。

### 14.10 Main frame 與互動的嚴格執行順序

#### 14.10.1 建立階段

依賴順序而非任意函式名稱排列：

1. 建立 renderer／scene／orthographic camera 與 lighting、共同 shader inputs。
2. 建立 procedural textile inputs；native 只保留黑色 120D hosiery 及預設 skirt wool，不建立 wardrobe、swatches、settings UI。
3. 建立 profile landmarks、slopes、torso/leg/saddle lookup data。
4. 建立 body/skin、兩側 tights geometry、rise bridge、stitch identities、joined normals、rise material chart。
5. 建立 modal briefs／pelvic saddle，再以這些 surface 建立 dressHull 的 liners 及 baseline radii。
6. 建立 fitted skirt rest mesh、pile、hem facing、waistband；建立低解析度 drape nodes、rest links、render-to-simulation mapping；在重力下預先跑 208 次 1/90 s steps，保存 calmPose。
7. 建立腿部 radial colliders；最後建立 ray/pick state 及 render resources。任何 collider／hull lookup 若引用尚未建立的 mesh，均屬初始化順序錯誤。

#### 14.10.2 Pointer 事件階段

1. 取得螢幕座標，轉 NDC，更新 ray。
2. 由近至遠取得 hit；分辨 skin/briefs/stocking/skirt/hem。
3. 若絲襪 hit，先建立 body-local contact、triangle barycentric、legPatch 或 risePatch。
4. 若 skirt hit，先把 hem hit 轉回 skirt face，再建立 drape pinch。
5. 對建立的 cloth drag plane，以當前 camera direction 為 plane normal、hit point 為 plane point。
6. pointer move 期間 ray-plane intersection 得到 world delta，再轉 local target；release／lost capture／window blur 必須使 held state、pinch、pointer capture 進入一致終止狀態。
7. 本專案不移植 glove mesh；該 mesh 只讀取已存在的 hit/patch/pinch 狀態，不參與物理。

#### 14.10.3 每個顯示 frame

animate(ms) 的實際順序：

1. request next animation frame；document hidden 時重設 lastClock 並不更新畫面。
2. 計算 display dt，上限 .055 s；idle 且無 grab/drape/orbit、相機目標穩定時可跳過 frame。
3. 對 yaw/pitch 作 exponential smoothing，更新 camera transform。
4. 若 keyboard drag active，將按鍵 delta 轉到 camera horizontal/vertical movement，再更新 target。
5. 呼叫 tickReflex(dt)。
6. 把 display dt 累加至 accumulator；simulation fixed step 為 1/90 s。
7. 每個 fixed substep 嚴格依序執行：
   1. dressHull.clear()；
   2. physics(step)，更新絲襪 patch、own/peer collision，並把新接觸 deposit 至 dressHull；
   3. drape.step(step,grab,windTime,windStrength)，讀取本 substep 剛更新的 dressHull contact；
   4. accumulator -= step。
8. 固定步數完成後呼叫一次 drape.flush()。
9. 更新 body swing/rotation/position，再更新 body world matrix。
10. 若有 stocking patch：updateMeshStrain、必要時 updateContactSkin，更新涉及 leg mesh normals/normal seam，最後 joinKnitNormals。
11. 更新 tension display state、silk light phase、yarn shadow dirty state。
12. renderer 依 camera/render order 繪製 scene。

最關鍵的資料相依是 clear → physics/deposit → drape.step → flush。若把 physics 與 drape.step 同時執行，drape 可能讀到上一 substep 的 contact；若把 drape.flush 放進每個 node iteration，則 render mesh 和 normals 被重複更新。native 可將無相依工作多執行緒化，但上述階段邊界不能消失。

### 14.11 Native CPU/GPU 與多執行緒映射限制

這節區分原始行為與可採用的 native 執行策略，不把優化構想當成已證明的等價實作：

1. **原始行為事實**：HTML 的絲襪 patch physics、dressHull deposit、skirt drape.step、render mesh mapping、normal updates 均在 JavaScript CPU 執行；GPU 執行 skin/stocking/skirt shaders、texture sampling 及 yarn shadow raster pass。原始碼沒有 cloth compute dispatch 或 Worker solver。
2. **不可直接 parallelize 的部分**：drape.step 的 link constraints 是三輪 in-place sequential projection，奇偶輪反轉 edge order；直接改成所有 constraint 同時讀舊位置、寫新位置的 Jacobi solver 會改變結果。不得因 GPU dispatch 更快就宣稱等價。
3. **可能可併行但須驗證的部分**：互不依賴的 profile／mesh 建立、不同 texture generation、每個 radial collider row 的預計算、各腿獨立 shader parameter preparation，可在資料輸入固定後分派 jobs。Rise graph、peer-leg collision、clearPatchFaces、shared hull contact、normals 具有跨節點相依，不可未加同步便按腿拆開。
4. **Contact deposit reduction**：dressHull.deposit 對 contact cell 使用 max 累積；若以 thread-local fields 分別累積，完成後逐 cell 做 deterministic max reduction，可保留 max 的數學結果。但需保留 row/azimuth wrap、ignore tests、各 node deposit 的輸入狀態及 reduction barrier，不能讓 skirt solver 在 reduction 完成前讀取。
5. **GPU compute 的驗證條件**：若將 solver 搬到 compute shader，必須明確定義 input/output buffers、每 substep 狀態版本、barrier、constraint 更新方式、float precision、radial field lookup、triangle face correction、normal seam copies。至少與 CPU reference 比較每個 fixed step 的 node positions、contact field、stretch、render vertices；只比較最終一張截圖不足以證明相同 state transition。
6. **Render-only GPU work**：stocking/shading、skirt wool/pile、skin shader、shadow pass 可直接以 HLSL／D3D11 render passes 重建；但 blend state、depth write/test、cull mode、render ordering、texture format/filter/wrap 及 premultiplied/straight alpha 必須逐項核實。
7. **CPU/GPU sync**：不要每個 node 對 GPU 做同步 readback。simulation state 應由選定的 authoritative solver 擁有；若 CPU 物理、GPU 顯示，按 fixed-step 批次上傳可見 position/normal/stretch。若 GPU solver，將 render mesh mapping／shadow pass 留在 GPU 以避免 readback。兩種路線是架構選擇，不是 silk.html 已採用的方式。

### 14.12 本專案確定排除與不得誤刪的依賴

| 原始程式區域 | 本專案處理 | 原因／保留要求 |
|---|---|---|
| Background music、audio context、recordings、music controls | 完全移除 | 專案明確要求去除背景音樂；不應保留 audio download/decode 或隱性 autoplay。 |
| Wardrobe、swatches、denier/elastic sliders、settings/material panel | 移除 UI 與動態切換 | 固定黑色 120D、elastic 65、預設短裙；材質常數改由 native config 固定。 |
| Glove/finger/cuff mesh、poseHand | 移除 | 手模型不移植；hit location、drag plane、patch physics 不得一併移除。 |
| Tear stamp、drawLadders、projectRiseTear、tear、undoTear、repair、openingField、openAt、updateTearRelief | 移除 | 不做撕裂、破洞、梯度破損、修補；完整 yarn coverage、絲襪拉伸與 skirt contact 仍保留。 |
| Tear-only integrity RGB channels 與 frayed yarn branch | 移除或常數化 | intact 永遠為 1，fray 永遠為 0；若 shadow pass 依賴 coverage，需提供等價全覆蓋資料。 |
| updateContactSkin 的 hole relief branch | 移除 | 只有 damage hole 狀態存在時才改 skin；本專案不存在這種狀態。 |
| Reflex 的 tear pulse／rip response | 移除 | 不做破損時不會觸發 tear pulse；拉伸 load 的非破損 pose response 可保留。 |
| yarnShadows intact coverage/depth map | 保留或以等價 pass 取代 | 它同時表達完整 yarn 對 skin 的遮蔽，不只有 tear/fray。 |
| dressHull、physics、drape、flush | 保留 | 這些是 skirt support、stocking pull、contact、hem drape 的核心依賴。 |

### 14.13 DirectX 11.1 implementation readiness 判斷

完成本章後，以下部分已具備可依原始數學及資料流程直接建立 native 對應的規格：profile interpolation、body/leg parametric surfaces、grid topology、tights/rise support、stitch graph、briefs/saddle、dressHull、stocking patch selection、normal/strain、radial/face collision、skirt PBD state/link/update/map、camera ray/pick 與主要 material/shadow equations。

透明絲襪的 per-leg yaw ordering 與 DoubleSide back/front two-pass 已在 native draw path 實作：前者由 scene completeness／geometry test 驗證 index range partition，後者由獨立 rasterizer states 與 range bounds checks 實現。此靜態證據不等於 D3D11 runtime 畫面已通過視覺核對。仍不能只憑本文件宣稱完成「視覺上等價」：blend/depth/cull state 的實機行為、resource formats、GPU precision、相機各角度透明重疊、120D opacity/shadow 調校及 runtime profiling 仍需驗證；本章沒有新增 benchmark 或 screenshot 的虛構結論。

### 14.14 本章原始碼定位

所有來源均為目前 silk.html blob 3d303ec2fd11c47990f9ad715b72a2d09ec246ec。行號是 branch file 的原始碼位置：

- [Procedural textiles / brushed wool](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L38342-L38600)
- [Renderer、skin、stocking shader、shadow function](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L38601-L39103)
- [Profile、pelvis、leg surface、saddle、tights geometry](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L39104-L39886)
- [Rise stitches、briefs、skirt rest geometry、dressHull](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L39887-L40920)
- [Skirt drape simulation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L40922-L41348)
- [Camera、ray picking、patch creation、pointer drag](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L41749-L42783)
- [Collision、stocking physics、radial collider setup](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L43033-L43324)
- [Pose、reflex、contact skin、strain](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L43325-L43530)
- [Main animation/fixed-step order](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L43820-L43895)

## 15. 本次補充的覆核範圍與限制

本次完整重讀 `silk.html`（43,937 lines），並聚焦 `createLeg()` 的 `transparent=true`／`DoubleSide`／`forceSinglePass=false` 材質設定、`positionCamera()` 的左右腿 renderOrder，以及 Three.js r174 `renderObject()` 的 back/front pass 語意；再對照 native rasterizer state creation、stocking draw path、shader two-sided normal、COM cleanup 和既有 per-leg index ranges。未將第三方 Three.js bundle 的實作誤稱為本專案演算法；HTML/CSS UI、base64 assets、音訊及 tear/repair 專屬路徑不屬於本次移植範圍。

本次修改 `src/renderer.h`、`src/renderer.c`、`src/renderer_draw.c`，新增兩個 stocking rasterizer states、每腿 back/front pass、range validation 與 state restore；未修改 HLSL、shader source、build script 或 `silk.html`。GitHub Actions Windows UCRT build 與其限制另於 `LAST_WORK_REPORT.md` 記錄。沒有執行 D3D11 runtime/frame capture、browser/native screenshot comparison、GPU profiling 或 benchmark；所有未做的畫面／效能實測不寫成已通過。
