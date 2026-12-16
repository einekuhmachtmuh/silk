# Native D3D12／RTX 4060 函式級實作細節

基準日期：2026-12-16  
Canonical HTML：native-d3d11-foundation/silk.html  
HTML blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec  
Native reference：native-d3d11-foundation 的 C／HLSL source

本文件描述可由 source 重建的數學與資料流，並將 HTML 行為、D3D11 reference 現況、D3D12 目標實作分開。D3D12 部分是實作規格，不代表已實作或已通過測試。

## 1. 座標、狀態與符號

### 1.1 座標

- 幾何與 solver 採 body-local model-space；y 是垂直軸，x/z 是截面方向。數值不是 SI 公尺。
- HTML hit point 先由 world space 轉 body local，再計算 garment patch；camera-facing drag plane 在 world space 定義，轉成 local displacement 後才供 solver 使用。
- Position、normal、direction 不可混用：position 使用 affine transform；direction 使用線性 transform；normal 必須使用 inverse-transpose 或在 uniform scale 下經驗證的等價方式。
- D3D11 renderer 採 left-handed view／projection；D3D12 必須保持相同 clip convention、winding、depth direction 與 NDC-to-pixel mapping。

### 1.2 時間與 state

令 display frame index 為 f，fixed simulation step index 為 n。HTML 使用：

$$
\Delta t=\frac{1}{90}\ \mathrm{s}
$$

Display delta 先 clamp 至 0.055 秒，再累加：

$$
A\leftarrow A+\min(\Delta t_f,0.055)
$$

$$
\text{while }A\geq\frac{1}{90}:\quad
\mathrm{step}(1/90),\quad A\leftarrow A-\frac{1}{90}
$$

一個 display frame 可以執行零個、一個或多個 fixed substeps。所有 stocking／dressHull／skirt 的交互資料必須在同一 n 中消費；不能把 frame 更新視為只有一個物理 step。

主要狀態：
- S_n：絲襪 particle position、velocity、stretch、rise representatives。
- H_n：該 fixed substep 的 dressHull contact field。
- D_n：短裙 Verlet position／previous position、pins、panel state。
- G_n：camera、body pose、geometry／normal／bounds versions。
- R_f：本 display frame 的 render resources／command submission。

## 2. HTML 完整執行資料流

### 2.1 Initial construction

| 順序 | 函式／函式群 | 主要輸入 | 輸出／依賴 |
|---|---|---|---|
| 1 | createTextiles、brushedWool | 固定 seed、tile size、筆觸參數 | default skirt wool texture |
| 2 | profile、curveSlopes、sampleCurve、sampleProfile | landmarks | body／leg profile 與 tangent |
| 3 | archOffsets、thighSurface、legPoint、legSectionPoint | profiles、stance、local fields | body／leg rest surfaces |
| 4 | tightsForm、tightsSupport、tightsGeometry | leg、saddle、course mapping | stocking rest geometry、UV charts |
| 5 | riseStitches、joinKnitNormals | rest vertices、triangle edges | shared stitch representatives、adjacency、joined normals |
| 6 | modalBriefs、pelvicSaddle | body／leg charts | opaque inner briefs／saddle |
| 7 | dressHull | body、briefs、stocking triangles | radial support、liners、hanging field |
| 8 | fittedPleat／skirt grid、drape state | dressHull、waist support | render skirt、low-resolution solver |
| 9 | yarnShadows | stocking geometry、intact coverage | per-leg depth／coverage targets |
| 10 | camera、ray、input、animate | scene、state | interactive execution |

依賴不可任意重排：dressHull liners 需要 legs／briefs；skirt waist fitting 會 sample dressHull；rise graph 需要 stockings 的 indexed triangles；yarn shadow caster 需要 stockings geometry 與材質 attributes。

### 2.2 每個 display frame

HTML animate(ms) 的關鍵次序：

1. requestAnimationFrame 排程；document.hidden 時重置 lastClock 並暫停本 frame。
2. display dt clamp 至 0.055 秒；空閒且視角穩定時可略過不必要 render。
3. camera angle／pitch 向 goal 平滑移動，更新 positionCamera。
4. keyboard pull input、tickReflex 更新 load-driven pose。
5. accumulator 累積 display dt。
6. 每個 fixed substep 執行 dressHull.clear()、physics(step)、drape.step(step, grab, windTime, windStrength)。
7. substep 完成後 drape.flush()。
8. 更新 body rotation／translation／world matrix。
9. 有 grab 時更新 contact skin、strain、cloth normals、stitch joined normals。
10. 更新 hosiery light phase、yarn shadows。
11. renderer.render。

D3D12 應保持此因果關係，但不必保持 JavaScript 函式呼叫形式。可以合併 compute passes、以 GPU buffer 直接串接，但 consumer 必須讀取正確的 substep version。

## 3. Geometry functions 與公式

### 3.1 Profile interpolation

profile row 可抽象為 (x_i,p_i)。相鄰 secant：

$$
d_i=\frac{p_{i+1}-p_i}{x_{i+1}-x_i}
$$

若相鄰 secant 異號或其中之一為零，內部 tangent 設為零；否則使用 weighted harmonic mean：

$$
h_0=x_i-x_{i-1},\quad h_1=x_{i+1}-x_i
$$

$$
w_0=2h_1+h_0,\quad w_1=h_1+2h_0
$$

$$
m_i=\frac{w_0+w_1}{w_0/d_{i-1}+w_1/d_i}
$$

在 interval [x_i,x_{i+1}] 中令 t=(x-x_i)/h，h=x_{i+1}-x_i。Cubic Hermite：

$$
p(t)=(2t^3-3t^2+1)p_i+(t^3-2t^2+t)hm_i
$$

$$
\quad+(-2t^3+3t^2)p_{i+1}+(t^3-t^2)hm_{i+1}
$$

前提：landmark x 嚴格遞增，h>0。HTML 與 C 的輸入 landmarks 是固定資料；native 外部化 profile 時仍須驗證 NaN、duplicate x、零寬 interval。

函式責任：
- curveSlopes：建立受 shape-preserving limiter 約束的 tangent。
- sampleCurve：選 interval，clamp t 後評估 Hermite。
- sampleProfile：以同一 tangent／curve 規則取得 torso 欄位。
- torsoSection：取得 width/front/back；front/back 是截面相對邊界，不是 world-space z。

D3D12 最佳化：profile 不隨 frame 改變，可先建立 compact lookup table 或 static structured buffer；若用 table，需比較 interpolation error 對 geometry landmarks、cut／seam、collision。可採 GPU vertex evaluation，但不能同時用 table approximation 和不等價的 linear interpolation。

### 3.2 Pelvis、thigh 與 leg point

pelvicSurface(y,sn,cs,section) 以 torso width、front、back 形成截面，再疊加 gluteal／groove／sacrum／belly／iliac scalar fields。前後場不是對稱項：groove、sacrum、cheek 依 posterior weight；belly、iliac 依 anterior weight。不得將此曲面簡化成固定橢圓。

halfPelvis 以 angle branch 在主要 pelvic surface 與前／後閉合弧之間切換。外側 closure 使用 clamp interpolation；不是另一張獨立 sphere。

legCenter、halfDepth 使用 profile 與側別 stance correction：

$$
h_{\mathrm{stance}}(y,side)=
\begin{cases}
0.018(1-\operatorname{smooth}(2.76,3.19,y)),&side<0\\
0,&side\geq0
\end{cases}
$$

thighSurface(u,v,side) 由 u 繞腿部週期方向、v 高度方向取樣，再加入 kneecap、quadriceps、tibial ridge、tendon、calf heads、hamstring、popliteal、adductor 等 Gaussian fields。這些是實際 geometry displacement，不是可任意替換成 diffuse texture 的假陰影。

prepare_arch_offsets 以 256 個 angular samples 將 contour 與 ellipse radial difference 建成 arch offset table。legPoint 依順序套用 inner arch、anterior fairing、inguinal recess、posterior seat、posterior fold、garment gap。函式次序會影響最終結果，不可只將所有 offset 堆成未排序 sum。

legSectionPoint(u,y,side,gap) 是反解固定 y 截面的曲面取樣，從初始高度估計 v，最多 6 次 fixed-point correction；停止條件 abs(y-p.y)<=0.0001 或下一步不再改變。六次是演算法上限，不是任意曲面收斂保證。

### 3.3 Course、rise、saddle

cutHeight(theta) 取週期 Hermite cut curve；theta 正規化至 [-π,π] 後轉換成 degree domain。courseOffset 在 saddle angle 附近平滑補償不同腿根高度；courseHeight 將 offset 以 saddleStartRow 附近的 smooth window 混入；courseAtHeight 最多 5 次 fixed-point iteration 反解 course。

riseHeight 將 torso 上段 course height 混合至 tights top。tightsForm 在 torso height 以下 sample saddleRail，以上 sample pelvicSurface。tightsSupport 先以 theta±0.002 估 across tangent，再以 y±0.001 估 up tangent：

$$
a=p(\theta+0.002,y)-p(\theta-0.002,y)
$$

$$
u=p(\theta,y+0.001)-p(\theta,y-0.001)
$$

$$
n=\operatorname{normalize}(-side\,(a\times u))
$$

其後依 seam、saddle normal、x 分量、anterior direction 調整 normal，再沿該 normal 加入 skin separation／brief support／inguinal recess。兩方向 finite-difference step 不相同；foundation geometry.c 把二者都設成 0.002，需修正。

append_stocking_rise_station、append_stocking_rise_bands 形成跨 UV chart rise bridge；左右腿的 triangle winding 不同。UV chart copies 不等同物理節點。

### 3.4 Briefs 與 skirt waist

modalBriefs 是獨立 opaque inner garment。panel 下段透過 fittedTriangle 對 skin triangle 做 barycentric interpolation；上段由 pelvicSurface 提供；再經 saddle stations、sew rows、binding／rolled rim 連成一體。其 collision liner 與 depth coverage 不可直接併入 skin。

waistRadius 解 torso section 的橢圓截面 radial intersection；waistSupport 將 skin radius、brief／stocking layer support、dressHull sample 依高度與 waistFit 混合；fittedWaistRadius 使用 y±0.021 chord fairing，correction 限制在 [-.001,.0028]。

fittedPleat(u,v)：
1. 將 u 分成 18 sectors；以 pleating(v) 和 fold Hermite curve 扭曲 sector phase。
2. phase 加入 v／hem drop 相關角度變化。
3. 以 width(v)、depth(v) 建 radial direction。
4. 由 waistSeamHeight、arc、panel sag、fold layer、hem balance 求 y。
5. 讀 dressHull hanging support 並加 gap .023。
6. 由 lip／gutter／valley 算 layer support，以 sqrt((g-h)^2+0.035^2) 平滑 valley。
7. 在 waistFit 區域混合至 fittedWaistRadius+seamThickness。

短裙 render grid 為 576 columns ×36 rows，即 21,349 vertices。不得以較低 render resolution 代替原 mesh，除非經 silhouette、fold、normal、影像差異驗證；simulation grid 可以較低解析，因為 render map 已獨立定義。


## 4. Rise stitches 與 topology

riseStitches／Native silk_stitch_build_topology 建立跨 chart 共享節點：

1. 遍歷兩腿 indexed triangles；忽略指定的低 y 區域。
2. 將 rest position 各分量乘 1e5 並 round，作為同一 rest-space point 的 hash key。
3. 每個 key 建一個 representative；每個 render/chart vertex 保存其 representative ID。
4. 由真實 triangle edges 建立雙向 CSR adjacency。
5. 每個 shared representative 收集 incident faces。
6. joinKnitNormals 將 incident face 未正規化 cross product 累加，再 normalize 並寫回所有 copies。

同一代表節點 identity、UV chart vertex identity、normal sharing 是三種不同關係。不可因 GPU buffer 合併就刪除 chart copies／UV seam。

令三角形為 a,b,c，area-weighted normal accumulation：

$$
n_v=\operatorname{normalize}\left(\sum_{f\ni v}(p_b-p_a)\times(p_c-p_a)\right)
$$

先 normalize 每個 face normal 再平均，會改變面積權重，不等價。

risePatch 沿 representative adjacency 做 BFS。對每個 node，先檢查 y boundary。如果 p.y >= tightsTop-.012，必須停止該 node 的 traversal；否則依距離決定 weight：

$$
d=\operatorname{length}\left(\frac{\Delta u}{r_u},\frac{\Delta v}{r_v}\right)
$$

$$
w=(1-d)^{2.35},\qquad w_L=(1-d)^{1.35}\qquad(d<1)
$$

HTML 把上界判斷放在 BFS continuation 之前。Native 目前只把該 node weight 設零但仍 traversal，可能把 patch 傳到不應抵達的 node。

## 5. Stocking pull、physics 與 collision

### 5.1 Pull target、patch 與 state

目標拉扯長度：

$$
L=0.29+0.56(0.65)+120(0.0022)=0.918
$$

這是 model-space length，不是公尺。tear threshold 分支移除後，tension 可作為 strain／pose response；不得在 tension 到達舊 tear threshold 時自動 release 或中斷 pull。

普通 leg patch 在 UV 橢圓鄰域內建立 weights：

$$
w_i=(1-d_i)^{2.35},\qquad w_{L,i}=(1-d_i)^{1.35}
$$

其中 d_i 為 normalized patch distance，僅 d_i<1 節點有效。沿 U seam 採週期距離；不得把 seam duplicated column 當獨立的 far-away vertex。

### 5.2 Spring／neighbor response

HTML physics(dt) 先決定 held／release spring、coupling、damping：

| 狀態 | spring k | coupling c | damping γ |
|---|---:|---:|---:|
| held | 760 | 70 | 34 |
| release，rise patch | 180+100e | 110 | 2√k |
| release，普通 patch | 180+100e | 110 | 11.5+3(1-e) |

e=elastic/100，專案固定 0.65。

每 node neighbor displacement coupling：

$$
a_i=\sum_{j\in N(i)}(d_j-d_i)
$$

$$
v_i^{n+1}=(v_i^n+((w_iT-d_i^n)k+c\,a_i)\Delta t)e^{-\gamma\Delta t}
$$

$$
d_i^{n+1}=d_i^n+v_i^{n+1}\Delta t
$$

rise patch 另按 contact normal 將 target 分解：
- normal load q=T·n，lift=max(0,q)；
- slide=.08+.60 smooth(.09,.44,lift)；
- shear=|T-qn|；
- outward=(1-slide)lift+.25 shear；
- 以 slide T + outward n 形成修正 target。

位移需受 rest-normal half-space constraint 限制，避免往 skin 內側。Native compute 應保留 source snapshot、node representative owner、copy sync 和所有邊界條件。

### 5.3 Radial collider

每條腿有 257 height rows，每列 129 angular samples；由 legSectionPoint 對 skin surface 取樣建立 radial lookup。對 position p，先依 y 和 stance offset 找相鄰 rows，插值 center 與 radial radius，再用 atan2(dx,dz) 查 128 interval 的 angular radius。

owner-leg margin .005；peer-leg margin .010。若 peer collision 的 desired direction 穿過中心或與 previous xz entry side 相反，採 previous xz 作方向 fallback；若 radius 接近零，按 leg side 指定 fallback direction。這不是完整 continuous collision detection，也不是 triangle BVH。

### 5.4 Face-interior correction

普通 patch 每 quad 檢查 5 個位置，次序不能改：
1. AB midpoint；
2. AC midpoint；
3. AD diagonal midpoint；
4. ABD centroid；
5. ACD centroid。

sample 在 peer collider 內時，將同一 xz correction 寫回 sample 所有 participant vertices。每一 pass 的後續 sample 會讀前面已更新的位置，最多 3 passes；無任何 correction 時 early out；每輪結束再做 node projection。這是 serial in-place operation，不是 snapshot Jacobi。

Foundation HLSL 已用 wavefront key 2*row+rawColumn 令共享 vertex 的 faces 不會同時執行，並以 DeviceMemoryBarrierWithGroupSync 排序 waves；此機制須在 D3D12 以合法 global ordering 重建，不可把 group barrier 誤當全 dispatch barrier。last pass 的 projection shader 還會 clamp x/z velocity 至 [-4,4]，需保留。

## 6. DressHull 與 skirt solver

### 6.1 DressHull

dressHull 是 radial support/contact field，不只是 bounding volume。y 範圍 2.39..4.39，144 vertical intervals；每圈 128 azimuth bins，seam column 重複。

分開保存：
- base radii：由 body／leg／briefs geometry 建出的基礎支撐。
- liners：briefs／stocking triangles 與固定 y plane 相交得到的外層 radius。
- hanging field：自下往上遞推的裙片垂墜 support。
- transient contact：當下 fixed substep 的 stocking contact；clear 時歸零，不重建 base radii／liners／hanging。

sample 以 y／azimuth bilinear interpolation 讀 max(baseRadius,contactRadius)；pattern mode 讀 hanging field。deposit 若 y 超界或 radius 低於 base hull 容許範圍，忽略；否則在附近 ±2 rows、±2 angular bins 以 radial attenuation 做 max update，並同步 0／128 seam。D3D12 parallel deposit 必須保持 max semantics，不能直接讓 threads 以 non-atomic load/store 寫同一 cell。

### 6.2 Verlet、wind、forces

Skirt solver position update：

$$
p_{n+1}=p_n+D(p_n-p_{n-1})+a_n\Delta t^2
$$

$$
D=e^{-\gamma\Delta t}
$$

γ=4.3（pinch）或 3.85（一般）。加速度含：
- gravity y=-7.15；
- rest memory 3.8+12.2(1-h)^2；
- calm pose recovery 4.5+2.5(1-h)；
- wind normal pressure、drag、hem lift、radial outward force；
- stocking pull 對裙布的加速度耦合。

風場使用 2 秒 gust period；phase 大於 1.24 時停止該 gust。每列有 flow delay 與 exposure；normal pressure 近似 1.85 s|s| 並 clamp [-60,60]；drag=.49×speed；lift=.73×hem²×speed²；radial outward=.50×lift/r。這是視覺導向的受力模型，不是 CFD，不能任意替換成不同 wind function。

### 6.3 PBD links

每條 link 儲存端點 a,b、rest length ℓ₀、stiffness k。令 d=p_b-p_a，ℓ=|d|，mobility m_a,m_b：

$$
c=\frac{\ell-\ell_0}{\ell}\frac{k}{m_a+m_b}
$$

$$
p_a\leftarrow p_a+m_acd,\qquad p_b\leftarrow p_b-m_bcd
$$

若 ℓ<1e-6 或 m_a+m_b=0，不更新。每 fixed step 三輪；第二輪反向 traversal。link set 包含 circumferential 1-hop（.86）、2-hop（.21）、fold memory（.042）、vertical（.95）、diagonal shear（.38）、vertical 2-hop bend（.35）。只留 horizontal／vertical nearest neighbours 不等價。

### 6.4 Pins、panel separation、flush

drape.begin(hit) 先把 skirt triangle hit barycentric weights 經 render-to-simulation 4-node weights 分配至 sim nodes。anchor 是有權重 node positions 的 normalized weighted sum；pin radius .11，pin weight .62 exp(-d²/.0048)；沒有有效 pin 時取最近 node，weight .7。每輪 PBD 後重施 pin，再做 radial collision。

Render mapping：每個 skirt render vertex 保存四個 simulation node IDs 與 bilinear weights。drape.flush() 將四節點相對 rest displacement 加回 render rest vertex；其後：
1. 6 rounds pairwise hem angle separation；
2. hem angle 單調 clamp，minimum gap .0007；
3. 由 hem 向 waist 混合 panel angle；
4. collision；
5. 更新 dynamic vertices、area-weighted normals、UV seam、bounds；
6. 更新 hem-facing 與 edge-shadow profile。

flush 只在 dirty state 執行。這個 dirty gating 可延續至 D3D12，不要在每個 display frame 無條件重建所有 skirt buffers／shadow targets。


## 7. Stocking shader、skin shader、shadow

### 7.1 Hosiery vertex／pixel data

每腿 grid U=128、V=140；每腿 (128+1)(140+1)=18,189 vertices；兩腿 36,378 particles。Particle stride=48 bytes，由 position／velocity／rest 三個 float4 組成。

stocking_vs_main：
- 由 SV_VertexID 求 leg、row、column；
- 取 periodic left/right 和 vertical neighbors；
- current tangent across/up 與 rest tangent across/up；
- stretch_u、stretch_v 為當前／rest tangent length ratio 減 1；
- resolve stitch normal；取 rest_wale、rise_weave；
- 傳 world position、normal、wale、UV、elongation、rise chart 至 PS。

HTML updateMeshStrain 不等於 Native 的 max(stretch_u,stretch_v)。普通 patch descriptor：

$$
A=\frac{|a_c\times u_c|}{\max(10^{-6},|a_r\times u_r|)}
$$

$$
X=\max\left(\frac{|a_c|}{\max(10^{-4},|a_r|)},\frac{|u_c|}{\max(10^{-4},|u_r|)}\right)
$$

$$
e=0.74\max(0,A-1)+0.42\max(0,X-1)+0.95Lw_L\,smooth(0.50,1,A)
$$

Rise patch descriptor 依 representative adjacency edges 取最大 extension，再加 .95×anchorLoad×loadWeight。D3D12 應將 descriptor 寫在 GPU buffer 並供 PS／shadow shader 共用。

### 7.2 Knit filtering and anisotropic response

HTML knit UV frequency 約 (242,660)。band function：

$$
B(q)=\cos(2\pi q)e^{-3.2\,fwidth(q)^2}
$$

knit_detail 由 wale/course band、filament、slub noise 與 resolved footprint 組成。minification resolve 依 pixel footprint attenuation。不可把 fwidth 移到 vertex shader。Tangent frame 由 screen derivatives 建立，rest wale 在 relaxed rise 區混合回 tangent；反光包含 softbox、silk、rim three lobes；stretch 同時影響 fiber retention、rib、highlights。若將材質做預烘焙／texture atlas，須證明在不同視角、縮放、stretch 下結果相同。

### 7.3 Skin yarn shadow

每腿 target 1024×1024，depth texture 為 unsigned integer，nearest filter，no mip。HTML light ortho bounds ±2.20，near=.25、far=9，focus=(0,2.05,0)，light direction=(-.73,.52,.87) 受 body rotation inverse 轉換。Depth bias：

$$
b_d=0.000075+0.00016(1-\max(N\cdot L,0))
$$

3×3 taps；中心列／欄權重各 2，總 weight 16。step size：

$$
s=\frac{\operatorname{clamp}(0.80+320\,gap,0.8,6)}{1024}
$$

Dirty state 由 cloth geometry version、coverage texture version、fabric／denier、light direction 驅動。no-tear target 讓 intact coverage 照常輸出，frayed green component 固定 0。

## 8. Native function map 與 D3D12 target responsibility

| Module／function group | foundation C/HLSL reference responsibility | D3D12 target |
|---|---|---|
| geometry.c：sample_curve/profile、pelvic_surface、thigh_surface、leg_point、leg_section_point | rest body／leg geometry、有限次 section inversion | 保留公式；immutable lookup／GPU vertex evaluation 需 numerical fixture |
| geometry.c：tights_form/support/geometry、saddle、rise bands | tights surface、brief-support separation、UV rise bridge | 保留 chart topology／winding／normal |
| geometry.c：build_skirt_hull、build_briefs、build_skirt | liners、briefs、radial hull、render mesh | CPU worker 建 static data；GPU upload once |
| stitch.c：build_topology、begin_patch、end_patch | representative、CSR adjacency、incident faces、BFS patch | 保留 node identity、boundary traversal、copies |
| skirt.c：sample_collision_hull、deposit_contact、simulate_fixed_step | contact field、Verlet、ordered PBD、pin、collision、wind | GPU kernels；atomic/reduction deposit；依賴順序明確 |
| skirt.c：create_render_map、flush_mesh、separate_panels | 4-node bilinear map、panel angle separation、normal／hem | GPU-owned render output；dirty gating |
| renderer_draw.c：dispatch_cloth_pass | 64-thread source→destination particle integration | D3D12 dispatch + UAV barrier + ping-pong |
| renderer_draw.c：dispatch_cloth_correction | 3 face wavefront / projection passes | 全 dispatch ordering，不能只用 group barrier |
| renderer_pick.c：pick_surface | triangle hit、nearest blocker、barycentric | GPU ID/depth asynchronous readback 或 live CPU BVH |
| renderer.c：camera、resources、shader、states | D3D11 device／buffers／PSO／swapchain／edge texture | D3D12 device／queues／fences／descriptor／PSO／resource state |
| win32_app.c／main.c | message loop、mouse capture、executable sibling paths、QPC | 保留 UX；camera state 與 render/pick transform 單一來源 |
| jobs.c／scene.c | max 8 workers；body／stockings parallel build | initialization-only CPU parallelism，避免共享資料 race |

## 9. D3D12 memory layout／dispatch

Particle count N=36,378；stride=48 bytes：

$$
M_p=36,378\times48=1,746,144\ \mathrm{bytes}
$$

兩份 ping-pong：

$$
M_{pp}=2M_p=3,492,288\ \mathrm{bytes}\approx3.33\ \mathrm{MiB}
$$

64 threads/group：

$$
G=\left\lceil\frac{36,378}{64}\right\rceil=569
$$

最後 group 的 thread 必須檢查 id<N。此 buffer 不構成 8GB VRAM 壓力；應優先關注 memory traffic、barrier、透明 overdraw、texture sampling 與 dispatch latency，而不是為省少量 MiB 改變模型品質。

C/HLSL layout 必須核對：
- sizeof(SilkParticle)=48；
- SilkVertex stride=36；
- SilkCameraCB／SilkClothCB 對應 cbuffer packing；
- descriptor register／root parameter；
- shader reflection input／output、resource type、stride；
- CBV 256-byte address alignment；
- texture row pitch 由 GetCopyableFootprints 得出。

## 10. Picking、camera、drag

### 10.1 Orthographic ray

對 viewport width W、height H、pixel x,y：

$$
x_{ndc}=2x/W-1,\qquad y_{ndc}=1-2y/H
$$

Orthographic camera rays 方向相同，只是 origin 沿 screen-right／screen-up 平移。必須使用與 render 同一個 camera matrix／frame version。Opaque body／briefs 是 blockers；closest hit 才能被互動。

### 10.2 Barycentric anchor

對 triangle vertices a,b,c，hit point：

$$
p=\lambda_a a+\lambda_b b+\lambda_c c,\quad
\lambda_a+\lambda_b+\lambda_c=1
$$

必須保留三個 barycentric weights，而不是只取最大的 corner particle。若 render vertices 映射到 sim nodes，hit weights 再乘 render-to-sim mapping weights，聚合至 sim node IDs；這才是實際 drag anchor。

### 10.3 Drag plane

HTML begin grab 時以 camera forward 與初始 hit point 建立 camera-facing plane，整次 pointer drag 使用同一個 plane。對 ray x(t)=o+td，plane n·x+c=0：

$$
t=-\frac{n\cdot o+c}{n\cdot d}
$$

若 n·d=0 或 t<0，無有效 hit。此 drag plane 與 RMB camera pan 是不同 input path；不可混為一談。

### 10.4 RMB camera-basis pan

令 camera screen-right 為 R_c，screen-up 為 U_c；orthographic view height 為 H_v，pixel viewport height 為 H_p。對 pointer delta (dx,dy)，每 pixel world displacement：

$$
s_x=\frac{H_v}{H_p}dx,\qquad
s_y=\frac{H_v}{H_p}dy
$$

$$
\Delta F=-s_xR_c+s_yU_c
$$

dy 的符號按 Windows pointer y-down convention 決定。此 pan 只更新 camera focus；不修改 model 或 rest geometry。yaw 可 normalize 以維持浮點精度，但不可限制可旋轉圈數；pitch 接近 pole 時需 fallback screen-right axis，避免 up×forward 接近 zero。

## 11. Reference tests 與 tolerance

每個 test fixture 固定 HTML reference parameters、rest geometry、camera、input、wind clock、fixed-step count。每 step 比較：

- profile／leg／tights／brief／skirt points；
- patch membership、weights、BFS visited nodes、representative copies；
- stocking position／velocity／strain／normal；
- own／peer collider projection；
- face correction 5 samples 每輪輸出；
- dressHull base/contact/hanging fields；
- skirt positions、previous positions、pins、link residual、panel angles；
- Picking triangle、distance、UV、barycentric、drag target；
- hosiery alpha／knit／reflection、yarn shadow、skin contact、hem／wool image regions。

Position、normal、coverage、depth、state index 使用不同 tolerance。離散拓樸與 pass order 比較 exact；浮點 geometry 記錄 max absolute 與 RMS；normal 使用 angular error；影像用固定 render settings／ROI diff。Tolerance 未經測試前不得在文件寫死為已通過。

## 12. 尚未完成

本次已完成 canonical HTML 覆蓋與文件深化；沒有修改任何 C／HLSL source，也沒有恢復 D3D11 source tree。未執行 scripts/build.sh、DXC、DXIL validation、WARP、D3D12 device、PIX、visual regression 或 RTX 4060 benchmark。本文中的 D3D12 function/kernel/resource descriptions 仍是實作規格，不是已測得結果。


## 13. HTML app function → Native function contract index

本節以 HTML 自製 app function 名稱為基準。Three.js r174 內部方法不是本專案自行重寫的函式；只在相關章節描述它們的 API 語意。表中的差異是靜態 source 對照結果，尚未包含視覺／數值回歸測試。

### 13.1 Profile 與 body／leg geometry

| HTML function | Native reference function | 數學／資料責任 | D3D12 檢查點 |
|---|---|---|---|
| curveSlopes | profile slope preparation／silk_geometry_sample_curve | 由 secants 與 weighted harmonic mean 產生 shape-preserving tangents | landmark x 嚴格遞增；相同 tangent rule；不可改中央差分 |
| sampleCurve | silk_geometry_sample_curve | interval selection、clamped cubic Hermite evaluation | 比較 landmarks、interval endpoints、interior samples |
| sampleProfile | silk_geometry_sample_profile | 取用共同 profile columns | 不可在不同模組重複另一套插值 |
| torsoSection | silk_geometry_sample_torso_section | 由 profile 求 width/front/back | 保留 body-local cross-section semantics |
| pelvicSurface | silk_geometry_sample_pelvic_surface | posterior／anterior scalar fields 疊加於截面 | 分開檢查 groove／sacrum／cheek 與 belly／iliac |
| halfPelvis | silk_geometry_sample_half_pelvis | pelvis 主要曲面與前／後閉合弧轉接 | branch boundary 連續性及 side sign |
| thighSurface | silk_geometry_sample_thigh_surface | kneecap、quad、tibial、tendon、calf、hamstring 等局部場 | geometry output 比對，不可只比 shader color |
| legCenter／halfDepth | silk_geometry_calculate_leg_center／silk_geometry_calculate_half_depth | 每高度截面中心與半深度 | 左右腿 stance correction、中心點與 radial bounds |
| cutHeight | silk_geometry_calculate_cut_height | 週期 Hermite leg opening height | atan2 angle normalization、週期首尾 tangent |
| courseOffset／courseHeight／courseAtHeight | silk_geometry_calculate_course_offset／silk_geometry_calculate_course_height／silk_geometry_calculate_course_at_height | 不同腿根 cut line 到共同 knit course 的映射及反解 | 保留 fixed-point 次數、clamp 與停止條件 |
| legAzimuth | silk_geometry_calculate_leg_azimuth | u 與 side 到 leg angular convention | 左右鏡像一致；所有 cut/stitch/collider 共用 |
| prepareArchOffsets | silk_geometry_prepare_arch_offsets | sagittal contour 對 ellipse 的 256-sample radial correction | lookup sample ordering／interpolation／degenerate radius |
| legPoint | silk_geometry_sample_leg_point | thigh surface 加 arch、fairing、inguinal、seat、fold、gap | 保持修正套用順序 |
| legSectionPoint | silk_geometry_sample_leg_section_point | 最多 6 次 fixed-point 求固定 body-local y 的表面點 | 不假定全域收斂；保留 1e-4 stop |
| tightsForm | silk_geometry_sample_tights_form | leg／pelvic surface 在 torso height 邊界切換 | seam／side branch |
| tightsSupport | silk_geometry_sample_tights_support | across/up finite differences、normal blending、support offset | HTML theta step=.002、y step=.001；修正 Native 兩者皆 .002 的差異 |
| tightsGeometry | silk_geometry_build_stockings 的 surface generation | UV grid、legPoint/tightsSupport、rise bridge bands | positions、indices、winding、UV charts、bounds |
| createLeg | silk_geometry_build_stockings 的 per-leg construction | skin/rest cloth、particle、UV、rest wale、attribute layout | 不將 UV copies 與 shared stitch nodes 混為一類 |

### 13.2 Stitch、pull、physics、collision、reflex

| HTML function | Native reference function | 數學／資料責任 | D3D12 檢查點 |
|---|---|---|---|
| riseStitches | silk_stitch_build_topology | 依 rest-position quantization 建 representative、CSR adjacency、incident faces | quantization key、triangle edge graph、copy sets |
| joinKnitNormals | stitch face references／stocking vertex normal resolve | 累加 incident face cross products，再 normalize 並同步 chart copies | area weighting 必須一致 |
| legPatch | cloth_cs.hlsl patch_weight／renderer_draw patch bounds | UV periodic elliptical patch；weight exponent 2.35、load exponent 1.35 | periodic seam；normalized distance；row/column bounds |
| risePatch | silk_stitch_begin_patch／cloth_cs_main stitch branch | BFS over representative adjacency、normal response、friction/sliding | y>=tightsTop-.012 時禁止繼續 traversal；Native 目前只清 weight 未停 traversal |
| targetFromVector | silk_renderer_calculate_drag_target、Win32 drag path | pointer-plane delta、pull target、anchor rest compensation | preserve model-space length；移除 tear auto-release branch |
| beginGrab／hitCloth | silk_renderer_pick_surface、silk_renderer_pick_particle | ray nearest-hit、blocker、triangle barycentric、UV、drag anchor | Native 目前使用 rest particle data 且 corner pick；需 live surface/full barycentrics |
| physics | cloth_cs_main／renderer_draw dispatch path | spring、neighbor coupling、damping、integration、half-space、own/peer collision | preserve held/release constants、fixed dt、source/destination ownership |
| clearLegSurface | silk_resolve_leg_surface | radial table lookup、entry-side preserving peer collision、projection | row/angle interpolation、zero-radius fallback、margin |
| clearPatchFaces | cloth_faces_cs_main／cloth_projection_cs_main | 五個 edge/centroid samples，serial in-face updates，最多三輪 | wavefront key、global ordering、group barrier vs dispatch barrier |
| poseTravel | Native 無完整對應 | upper/lower leg opposing translation envelope | restore normal load-driven pose；查 bounds/collider 同步 |
| setLegPose | Native 無完整對應 | 修改 skin／cloth rest pose、collider centers、normals、bounds | live patch displacement 疊加 calm pose；更新 particle rest 與 collider version |
| tickReflex／settleReflex | Native 無完整對應 | load excitation、closed-form damped response、follow/balance low-pass | time-step stability、onset、release decay、左右腿 side |
| updateContactSkin | tear-only branch | hole-conditioned local skin impression | 本專案不做 hole，故此函式連同 damage-only branch 不移植 |
| updateMeshStrain | stocking.hlsl stretch_u/stretch_v | 普通 patch area ratio + axial ratio + anchor load；rise patch edge extension | Native max directional stretch 不等價；建立獨立 GPU strain kernel |

### 13.3 DressHull、skirt、camera、render

| HTML function | Native reference function | 數學／資料責任 | D3D12 檢查點 |
|---|---|---|---|
| dressHull.clear | silk_skirt_clear_collision_contact | 清除本 substep transient contact，不清 base/hanging/liners | 每 fixed step 清一次，不能每 display frame 任意清 |
| dressHull.sample | silk_skirt_sample_collision_hull | height／azimuth bilinear sample；base/contact max 或 pattern hanging | texture/buffer coordinate mapping、seam wrap |
| dressHull.deposit | silk_skirt_deposit_collision_contact | 對有效 node 做局部 radial max deposit | atomic max 或 deterministic reduction；保留 bounds／radius reject |
| drape.begin／pinPosition | silk_skirt_begin_drag／silk_skirt_move_drag | triangle barycentric→4 sim node map；pin weights | render map、pin radius、normalization、no-node fallback |
| drape.collide | silk_skirt_resolve_collision | radial skirt hull projection | base/contact/hanging 的正確版本及 step |
| drape.step | silk_skirt_simulate_fixed_step | Verlet forces、ordered PBD、pin、collision | exact link insertion/traversal order；3 iterations、odd reverse |
| updateAirflow | silk_skirt_update_airflow | gust、exposure、wind delay、pressure/drag/lift | wind time sampled from display clock；fixed solver dt |
| separatePanels／unwrap | silk_skirt_separate_panels／silk_skirt_unwrap_angle | hem azimuth unwrap、6 rounds pairwise panel separation | angle monotonicity、minimum gap、waist blend |
| drape.flush | silk_skirt_flush_mesh／silk_skirt_flush_vertex_range | 4-node bilinear render mapping、panels、normal、hem | dirty-only update；GPU render output no readback |
| positionCamera／constrainFocus／updateLens | silk_renderer_update_camera／silk_renderer_pan_camera | orthographic projection、focus、yaw/pitch、screen basis | one camera state shared by render and Picking |
| zoomAt／zoomAnchor | Native renderer camera height calculation | pointer anchor preserving zoom | update projection and inverse projection together |
| hitCloth | silk_renderer_pick_surface | nearest interactive object and blockers | current rendered geometry version, not rest-only |
| beginGrab／targetFromVector | silk_renderer_calculate_drag_target／Win32 input | camera-facing plane and local target | frame/state consistency and barycentric anchor |
| yarnShadows | D3D11 no equivalent per-leg target | per-leg intact yarn depth/coverage, PCF, dirty gating | new D3D12 pass; retain it with damage disabled |
| animate | Win32 main loop + silk_skirt_update + renderer_draw split | display clock, fixed-step accumulator, substep dependency, render | consolidate into a single scheduler; same-substep ordering is mandatory |

## 14. Foundation Native C/HLSL function responsibilities

本節列出目前 source 中確實存在的函式責任，不代表 D3D11 implementation 已與 HTML 完全等價。

### 14.1 geometry.c

- silk_geometry_sample_curve／sample_profile／sample_torso_section：profile interpolation and torso section。
- silk_geometry_sample_pelvic_surface／sample_half_pelvis：pelvis shape fields and side closure。
- silk_geometry_sample_thigh_surface／sample_leg_point／sample_leg_section_point：leg rest geometry and y-slice inversion。
- silk_geometry_prepare_arch_offsets：256-sample arch lookup。
- silk_geometry_build_leg_colliders：每腿 257 rows ×129 angular radii。
- silk_geometry_calculate_course_offset／course_height：rise/course mapping。
- silk_geometry_sample_tights_form／sample_tights_support：stocking rest surface and support offset；finite-difference step mismatch。
- silk_geometry_append_stocking_rise_station／append_stocking_rise_bands：cross-chart rise bridges。
- silk_geometry_build_skirt_liners／build_skirt_hull：radial base、liners、hanging field。
- silk_geometry_calculate_waist_radius／waist_support／fitted_waist_radius：skirt waist fit。
- silk_geometry_sample_fold_pleat／sample_skirt_point／build_skirt：default pleat mesh。
- silk_geometry_compute_mesh_normals／close_leg_normal_seams：area-weighted normals and chart seam sync。
- silk_geometry_build_briefs／build_stockings／build_stock_attributes：opaque inner garment、stocking grids、rest wale/rise weave。

### 14.2 stitch.c

- silk_stitch_compute_hash：quantized rest-position identity。
- silk_stitch_get_or_create_node：representative/copy insertion。
- silk_stitch_needs_face_normal：identify shared-node incident faces。
- silk_stitch_build_topology／build：build representative IDs、CSR adjacency、incident face data。
- silk_stitch_begin_patch：BFS patch initialization；boundary traversal discrepancy must be corrected。
- silk_stitch_end_patch：release／clear transient patch weights。
- silk_stitch_destroy：free topology buffers。

### 14.3 skirt.c

- silk_skirt_sample_collision_hull／clear_collision_contact／deposit_collision_contact：support/contact fields。Current deposit call site samples the drag segment at five locations; it does not deposit each actual moved stocking node as HTML does.
- silk_skirt_resolve_collision：radial hull collision projection。
- silk_skirt_add_constraint_link／create_constraint_links：constraint graph and link insertion order。
- silk_skirt_update_airflow：wind gust and force terms。
- silk_skirt_simulate_fixed_step：Verlet + 3 ordered PBD passes + pin + collision。
- silk_skirt_create_render_map：4-node mapping from simulation to render vertices。
- silk_skirt_separate_panels：hem ordering/panel spacing。
- silk_skirt_flush_vertex_range／flush_mesh：parallel mapping、normal rebuild、hem geometry。
- silk_skirt_init：allocate state、pre-simulate 208 fixed steps。
- silk_skirt_begin_drag／move_drag／release_drag：skirt pin interaction。
- silk_skirt_update：owns its own accumulator and contact proxy；must join the unified fixed-step schedule。

### 14.4 renderer_draw.c／renderer_pick.c

- silk_renderer_dispatch_cloth_pass：64-thread source/destination ping-pong particle pass。
- silk_renderer_calculate_cloth_patch_bounds：derive rectangular dispatch bounds from UV patch radius。
- silk_renderer_dispatch_cloth_correction：three face-correction/projection rounds。
- silk_renderer_draw_stocking_leg：back-face then front-face draw for each leg。
- silk_renderer_draw：currently advances stocking simulation inside draw；this splits simulation ownership from CPU skirt update。
- silk_renderer_intersect_ray_triangle／silk_renderer_pick_surface：CPU Möller–Trumbore triangle scan；no BVH。
- silk_renderer_pick_particle：current corner-based stocking particle selection；replace with barycentric sim mapping。
- silk_renderer_calculate_drag_target：camera-plane hit to pull target。
- silk_renderer_pan_camera／update_camera：camera matrices and pan basis。

### 14.5 renderer.c／resources.c／wool.c／jobs.c／scene.c

- silk_renderer_create_particle_buffers／create_stitch_buffers：GPU particle ping-pong and topology SRV/UAV。
- silk_renderer_create_edge_shadow_resources／update_edge_shadow：Native skirt edge profile only, not HTML yarn shadow。
- silk_renderer_create_wool_texture：runtime wool tile upload；can remain initialization-only。
- silk_renderer_init／destroy／resize：device/resource creation and lifetime。
- silk_resources_load_skin_textures／release_skin_textures：WIC decode and texture ownership。
- silk_wool_generate：deterministic default wool tile generation。
- silk_jobs_init／submit／wait／shutdown：CPU worker queue；currently initialization task pool, max eight workers。
- silk_scene_build：body and stockings queued in parallel；briefs/skirt follow after wait；colliders/stitches/attributes built in dependency order。
- silk_win32_set_executable_directory：sets current directory to executable path and checks sibling shader/textures folders. D3D12 may use absolute paths instead of changing process CWD, but must preserve standalone package lookup。

## 15. D3D12 kernel and synchronization contracts

1. Stocking integration：one thread owns one destination particle；reads neighbors only from source snapshot. Ping-pong index changes only after dispatch completion.
2. Face correction：retain wavefront ordering by shared vertices. A group barrier synchronizes threads only in that group; a global ordering point between waves requires separate dispatches or an equivalent globally correct dependency.
3. Rise patch：BFS graph expansion is not a trivial one-thread-per-particle operation. Use frontier expansion or precomputed adjacency traversal with deterministic visited-state handling；copies update after representative state is finalized.
4. Collider：use row and angle interpolation identical to HTML. Owner/peer projection and previous-side fallback are separate branches.
5. Contact deposit：contact cell value is max(old,new). Floating point atomic max support/bit ordering must be verified for finite nonnegative radii；otherwise use integer-encoded positive floats or a two-pass deterministic reduction with proven ordering.
6. Skirt solver：if exact ordered PBD cannot be retained efficiently, keep CPU reference until an alternative has passed per-step state comparison. Dependency-DAG levels are a candidate, not a guaranteed speedup.
7. Normals：face cross products remain unnormalized until accumulated per vertex/representative；normalize once after reduction. Seam copies receive identical final normal.
8. Picking：async readback latency means input must bind to a specific rendered frame version. Stale GPU pick results must not be applied to newer geometry state without a reconciliation rule.
9. Rendering：compute outputs remain in DEFAULT resources and are consumed directly by vertex/pixel shaders；avoid readback to CPU.
10. Barriers：each producer/consumer edge has explicit resource state and UAV ordering. D3D11 implicit immediate-context sequencing is not a D3D12 synchronization model.

## 16. Test fixtures

- Geometry fixture：fixed sample sets over profile landmarks、leg surfaces、saddle、briefs、skirt waist/hem；compare max/RMS position and normal angular error.
- Stitch fixture：exact representative ID、copies、adjacency edges、incident face IDs、BFS visited set and patch weights.
- Stocking fixture：fixed anchor、pull vector、elastic=0.65、denier=120、fixed 1/90 steps；compare position/velocity/stretch after each step.
- Collision fixture：boundary angles、row interpolation、center fallback、peer-side entry and face samples.
- Skirt fixture：fixed wind clock、calm pre-state、pin、contact field；compare Verlet state after each PBD pass and all six panel separation rounds.
- Picking fixture：blocker order、triangle ID、barycentric、UV、world/local hit、drag plane target.
- Shader fixture：fixed cameras and render dimensions；compare 120D coverage、knit detail、slub、wale/course、anisotropic reflection、skin yarn shadow.
- Camera fixture：front/side/rear、near pole、high zoom；verify projection、pick rays and RMB basis delta.
- Performance fixture：same simulation trajectory、camera、viewport、VSync and adapter；log per-pass GPU timestamps and p50/p95/p99 frame times.

Tolerance must be field-specific. Topology、ordering and owner IDs should compare exactly；floating geometry uses max/RMS；normals use angle；images use fixed ROI metrics. Until measured, no tolerance is claimed as passed.
