# SILK 參考：silk.html 的執行語意、數學模型與 native 實作映射

查核日期：2026-12-15  
基準 branch：native-d3d11-foundation  
基準 HEAD：9e9e2af8ba9106df8383d581d03a74427c01a3a6  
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

原始 HTML 的初始絲襪 denier 是 20、elastic 是 65，並可由 UI 改變；本專案的 120D 是明確目標設定，不能把 HTML 初始 20D 誤認為本專案目標。原始頁面的背景音樂與 cloth sound effects 是不同子系統；去除背景音樂不代表必須移植或刪除音效系統。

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

## 9. 重要數值限制與等價性檢查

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

## 10. 對 native 專案有用的語意清單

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
- Tear、hole、undo、repair、tear relief、frayed-yarn shadow。
- 其他絲襪花色、魚網／蕾絲 pattern、其他裙料及其 swatches。

原始 HTML 的 yarn shadow pass 是針對 tear integrity、frayed yarn 與 partial transmission 設計；本專案既然不做 tear／hole，該 pass 的主要語意依賴已不存在。不能因此直接推論所有絲襪 self-shadow 都不重要；但原始 tear-specific coverage/depth pass 不屬於必須移植的功能。skirt hem edge profile 是另一個獨立機制，仍可用來呈現裙擺對腿部的柔和遮蔽。

## 11. 原始碼索引與來源

以下連結均指向本文件查核時的 repository source。原始 HTML 行號以該 blob 為準。

### 11.1 原始 silk.html

- [silk.html（完整原始頁面）](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html)
- [Procedural textile texture generator，lines 38,342–38,600](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L38342-L38600)
- [Renderer、shared shader、profile／body／leg／stocking geometry，lines 38,601–39,886](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L38601-L39886)
- [Briefs、skirt geometry、dressHull 與 drape solver，lines 39,887–41,348](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L39887-L41348)
- [Tear relief 與 yarn shadow，lines 41,349–41,536](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L41349-L41536)
- [Camera、ray picking、grab、physics、interaction 與 animate，lines 41,537–43,888](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L41537-L43888)

### 11.2 Native source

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

### 11.3 專案文件與規則

- [SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md)：原始 HTML 的完整執行與數學分析。
- [NAMING_CONVENTIONS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md)：C／HLSL 命名與跨語言資料規則。
- [GITHUB_MARKDOWN_LATEX_RULES.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/GITHUB_MARKDOWN_LATEX_RULES.txt)：本文件的 inline／display math 格式依據。

## 12. 結論

對 native 專案最有價值的不是照搬 HTML 的 UI 或 Three.js 結構，而是保留其幾何與資料流語意：共用 rest surface、rise stitched topology、patch-based stocking pull、camera-facing drag plane、skirt low-resolution simulation 到 high-resolution render mapping、radial contact hull、anisotropic yarn shading，以及 fixed-step 的跨服裝資料相依。

GPU compute、CPU worker pool、D3D11 draw calls 是 native 的執行手段，不是原始頁面本身的行為。要判斷優化是否等價，必須分開核對幾何位置、物理 state transition、碰撞約束、材質 coverage、透明混合與最終 rasterization。不可把不同 stretch metric、不同 constraint traversal、不同 time integration 或不同 transparency state 僅因名稱相似而視為相同。

本文件是基於指定 blob 的靜態原始碼核對與數學拆解；沒有聲稱完成 browser visual comparison、GPU profiling、frame capture 或 benchmark。這些實測結果若尚未執行，必須保持為未驗證事項。
