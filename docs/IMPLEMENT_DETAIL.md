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
