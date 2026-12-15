# SILK 參考：silk.html 的執行語意、數學模型與 native 實作映射

查核日期：2026-12-15  
基準 branch：native-d3d11-foundation  
本次工作開始時 HEAD：7bf40dd19b9ecd4ce90ba38c65670473c37a717f  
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

原始 stockings 是 transparent、DoubleSide、depthWrite=false；兩腿依 camera angle 調整 renderOrder。可見結果依賴 alpha coverage、blend state、depth test 與繪製次序共同決定。只改 shader 顏色或 alpha，而不檢查 depth write／blend／排序，不能保證畫面相同。

native D3D11 需明確設定 blend state、depth-stencil state 與 draw order。透明面不寫 depth 的效果，不能以一般 opaque depth-write state 代替。相機旋轉時若近側／遠側排序固定，也可能產生不連續的透明重疊結果。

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

這是帶指數阻尼的顯式 spring／neighbor-coupling 更新。$`k`$、$`c`$、$`\gamma`$ 及 patch weights 共同決定反應；不能只調整 stiffness 就視為保持原有手感。rise patch 另把 target 分解為 normal load 與 tangential shear，依 lift 計算 slide，再組合 normal／outward component；此分支是 sewn rise 的特定接觸語意。

### 5.4 單側表面限制與 radial collision

普通 patch 更新後先執行 rest-normal half-space restriction：若 displacement 在 rest normal 上的分量為負，就移除該負分量，避免粒子穿入原始表面一側。其後使用高度 row × azimuth bin 的 radial collider，依 y 插值 collider center 與 radius；若 node 位於 radius 內，僅沿 x/z radial direction 投影到表面外側。own clearance 與 peer clearance 不同；peer leg collision 另有高度啟用條件及 previous-position radial fallback。

這不是完整 triangle-mesh continuous collision detection，而是離散 radial approximation。若替換 collider，必須比較穿透方向、padding、height interpolation、near-center fallback 及每步執行時序。

### 5.5 Face-interior correction

普通 patch 另外檢查每個受影響 quad 的五個離散 interior samples：三個 edge midpoints 與兩個 triangle centroids。每個 sample 若進入 peer collider，就把其 x/z correction 分配回參與該 sample 的頂點。原始 HTML 對 positions 做 serial in-place mutation，最多三輪；後續 sample 會看到前面 sample 已更新的頂點。每輪末重新做 node radial projection，沒有接觸時可提早結束。

這是近似 face-interior penetration correction，不是 continuous collision detection，也不保證整個三角形內部都沒有穿透。其語意包括五個 sample 的位置、sample 對應頂點集合、peer collider、in-place 更新順序、最多輪數及每輪末 particle projection。改成 gather／average 會改變原始數值結果，即使能避免 GPU write race。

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

HTML 的 yaw 可持續旋轉，pitch pointer target 限制在 [-0.13,0.17]。本專案要求 yaw／pitch 盡可能自由，因此 pitch 限制應依專案視覺與數值安全重新決定，不應把 HTML 的窄 pitch range 當成必須遵守的語意。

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

`WebGLRenderLists` 的預設 comparator 不是單純「依深度排序」：opaque 先按 `groupOrder`、`renderOrder`、`material.id` 遞增，再按 z 遞增；transparent 先按 `groupOrder`、`renderOrder` 遞增，再按 z 遞減。這是 object-level sorting，不是把一個透明 mesh 的所有 triangles 做 per-triangle depth sort 或 order-independent transparency。app 另以兩腿 `renderOrder` 1／2 控制絲襪疊合順序。

每次 `renderer.render(scene,camera)` 大致依序：

1. 更新 scene／camera world matrices（在 auto-update 開啟時），計算 projection-view frustum。
2. 遞迴 scene graph，跳過 invisible 或 layer 不匹配的物件；依 bounding volume 做 frustum culling，收集 lights、shadow casters 及 mesh render items。
3. 將 render items 分成 opaque、transmissive、transparent lists，依 group order、object renderOrder 及 z sort。
4. 執行 shadow maps；再依 material 類別提交 opaque、transmissive、transparent draw calls。
5. per object 設 modelView matrix、normal matrix，綁定 geometry attributes／index、shader program、textures、uniforms 及 render state，最後呼叫 GL draw。

透明 stockings 的 material 明確為 `transparent=true`、`depthWrite=false`、`side=DoubleSide`、`forceSinglePass=false`，兩腿 renderOrder 是 1／2。r174 的 transparent DoubleSide 且 forceSinglePass=false 路徑會分別提交 back-side 與 front-side draw，再還原 material side；因此不能把原始材質簡化描述成「一次雙面透明 draw」。opaque skin／briefs 與 transparent stocking 的 depth-write、排序與 pass 數量不同。D3D11 原生優化可改變 pass 結構，但必須核對 front/back shading、blend、depth test/write、render order 與兩層絲襪的疊合結果。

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
- 原始 renderer 的 transparent double-sided two-pass 可成為 draw-call 成本；若 native 改一個 pass，需實際核對背面法線／光照及透明混合結果，不可只以 draw count 較少宣稱等價。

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
| Stocking／body collision（43,033–43,324） | clearLegSurface、clearPatchFaces、physics | clearLegSurface 在 257 height rows × 128 angular samples 的 radial collider 上插值半徑並投影出表面；clearPatchFaces 用每 quad 的三條 edge midpoint 及兩個 triangle centroid 檢查 face interior，最多三輪 serial in-place correction，再重做 own／peer node projection；physics 執行 spring／neighbor coupling／damping、integration、collision 與 dressHull.deposit。 | 保留 own／peer collider 及 face-interior correction 語意；它不是 continuous collision detection。CPU → GPU 若改為 gather／parallel update，不能只保留函式名稱就聲稱數值等價。 |
| Load response／normal／strain（43,325–43,510） | poseTravel、setLegPose、tickReflex、settleReflex、updateContactSkin、updateMeshStrain | 拉力觸發 thigh pose response，並同步改變 skin、cloth rest geometry 與 collider rows；updateContactSkin 依 cloth-skin separation 改變局部 skin；updateMeshStrain 對一般 patch 計算 tangent-frame area ratio／axial ratio，rise patch 比較 graph edge extension。 | 這些函式改變原始頁面可見 silhouette、contact 與 shader stretch attribute；若目標是保留完整 pull response，不能無理由刪除。stretch attribute 是視覺 strain descriptor，不是完整織物本構模型。 |
| Main frame orchestration（43,825–43,888） | animate | 以 requestAnimationFrame 排程；隱藏頁面時暫停；計算 display dt 並累積 1/90 s fixed steps；每個 substep 依序 clear dress hull、更新 stocking physics、更新 skirt drape；substeps 後 flush skirt render mesh、更新 body transform、contact／strain／normals、yarn shadow，再 renderer.render。 | 這是跨 solver 的主資料流；GPU dispatch／worker 移動計算時必須保留各 substep 讀寫時刻與 barrier，不能因平行化而交換 dressHull.deposit 與 drape.step。 |
| Off-scope UI／audio／tear／helper | setGarmentTab、updateFabricLabel、syncFabric、paintSwatch、buildSwatches、playMusic、updateMusicButton、gloveSection、finger、poseHand、drawLadders、projectRiseTear、tear、openingField、openAt、updateTearRelief、undoTear、repair、setExplore、setImmersive 等 | 服裝／denier／elastic options、背景音樂、手套 helper mesh、tear stamp／repair、展示面板及沉浸 UI。clothSound IIFE 的 begin／play／pulse／drag／contact 則是獨立的互動音效／haptic 路徑，不等同背景音樂。 | 排除 user 明確指定的背景音樂、settings list、手／手套模型、撕裂破洞與修補流程；不要因此把絲襪拖曳音效一併當成已被要求移除。若保留互動音效，只移除依賴 tear 的 rip cue；不必移植聲音設定面板。Cloudflare challenge／beacon 不屬於 3D 語意。 |

#### 9.12.1 幾何函式的數學責任

profile rows 的 x 必須嚴格遞增，相鄰 interval 寬度為正。curveSlopes 先計算相鄰 secants；若兩者異號或任一為零，內部 tangent 設為零，否則使用以相鄰 interval 寬度加權的 harmonic mean。這是局部 shape-preserving tangent limiter，可降低局部 overshoot，但不是對任意無效輸入或所有 contour 的全域無自交證明。sampleCurve 再以 cubic Hermite basis 對每個 profile interval 評估位置、半徑及前後深度。

thighSurface 由參數 (u,v) 直接計算點：u 繞腿部週期方向，v 對應高度；profile 決定橫截面半徑及中心，Gaussian／smoothstep fields 改變局部曲率。halfPelvis、pelvicSurface、saddleRail 及 fairing 將兩個腿部 charts 轉接到骨盆／rise。legSectionPoint 解的是固定高度截面反函數問題，採最多六次 fixed-point update；六次上限與 0.0001 停止容差是演算法本身，不表示所有輸入都保證收斂。

grid 只把連續參數點離散為 vertices、UVs 及 index triplets；它不保證不同 chart 邊界成為同一物理 vertex。riseStitches 建立額外 equivalence relation：當 rest-space 三個分量各自四捨五入至 1e-5 後 key 相同，便歸入同一 representative node。這不是拓樸焊接的普遍定理，必須與此網格取樣及 triangle adjacency 一起使用。joined normals 的正確累加對象是同一代表點 incident faces 的未正規化 cross products；先各自 normalize 再平均會改變面積權重。

#### 9.12.2 Pull 物理、collision 與 skirt 的執行順序

一般 legPatch 使用局部 UV 鄰域及權重分配受力；risePatch 改用 stitch adjacency graph，讓兩個 chart 中同一實際縫合點只更新一次，再將位移同步到所有 copies。每個 physics(dt) step 先計算鄰點耦合與 spring force，再做 damping/integration，接著 own-leg／peer-leg radial projection；一般 patch 才額外執行 clearPatchFaces 的 face-interior correction。之後同步 copies、更新 seam、對符合高度的 nodes 呼叫 dressHull.deposit，最後標記 position attributes needsUpdate。這個序列有 serial write-after-write dependency。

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
7. **Parallelization**：HTML face correction 的 serial in-place semantics 與 GPU gather／average semantics 不同；若改成 deterministic gather，需把它視為有意選擇的新數值模型，再以可觀察效果核對。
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
