# Native D3D12／RTX 4060 函式級實作細節

基準日期：2026-12-17  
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

$$\Delta t=\frac{1}{90}\ \mathrm{s}$$
Display delta 先 clamp 至 0.055 秒，再累加：

$$A\leftarrow A+\min(\Delta t_f,0.055)$$
$$\text{while }A\geq\frac{1}{90}:\quad \mathrm{step}(1/90),\quad A\leftarrow A-\frac{1}{90}$$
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

$$d_i=\frac{p_{i+1}-p_i}{x_{i+1}-x_i}$$
若相鄰 secant 異號或其中之一為零，內部 tangent 設為零；否則使用 weighted harmonic mean：

$$h_0=x_i-x_{i-1},\quad h_1=x_{i+1}-x_i$$
$$w_0=2h_1+h_0,\quad w_1=h_1+2h_0$$
$$m_i=\frac{w_0+w_1}{w_0/d_{i-1}+w_1/d_i}$$
在 interval [x_i,x_{i+1}] 中令 t=(x-x_i)/h，h=x_{i+1}-x_i。Cubic Hermite：

$$p(t)=(2t^3-3t^2+1)p_i+(t^3-2t^2+t)hm_i$$
$$\quad+(-2t^3+3t^2)p_{i+1}+(t^3-t^2)hm_{i+1}$$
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

target C 已完成這組純數學前置量，但尚未將它們組成完整 surface。`legCenter(y,side)` 的 X 由 support profile 與左腿 knee-bend correction 組成，Z 由 profile front/back 平均與 side-specific offset fade 組成；side 僅接受 -1（left）或 +1（right）。`halfDepth(y)` 是 profile front/back 差的一半。`stanceHeight(y,side)` 僅在 left side 於高度 2.76–3.19 間依 smoothstep 淡出 0.018 的 rest-space vertical offset。`adductorWidth(y,medial,c)` 由 12-row `thighArch` 取得 gap 與 front/rear rail，依 c 正負選 rail，再依 HTML 原式作 medial interpolation 與 quadratic extension；不額外 clamp medial。四個 helper 的 canonical HTML 行號為 L39220-L39271，均為 `thighSurface()` 的必要輸入，不是 thigh surface 替代品。

legCenter、halfDepth 使用 profile 與側別 stance correction。令 # Native D3D12／RTX 4060 函式級實作細節

基準日期：2026-12-17  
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

$$\Delta t=\frac{1}{90}\ \mathrm{s}$$
Display delta 先 clamp 至 0.055 秒，再累加：

$$A\leftarrow A+\min(\Delta t_f,0.055)$$
$$\text{while }A\geq\frac{1}{90}:\quad \mathrm{step}(1/90),\quad A\leftarrow A-\frac{1}{90}$$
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

$$d_i=\frac{p_{i+1}-p_i}{x_{i+1}-x_i}$$
若相鄰 secant 異號或其中之一為零，內部 tangent 設為零；否則使用 weighted harmonic mean：

$$h_0=x_i-x_{i-1},\quad h_1=x_{i+1}-x_i$$
$$w_0=2h_1+h_0,\quad w_1=h_1+2h_0$$
$$m_i=\frac{w_0+w_1}{w_0/d_{i-1}+w_1/d_i}$$
在 interval [x_i,x_{i+1}] 中令 t=(x-x_i)/h，h=x_{i+1}-x_i。Cubic Hermite：

$$p(t)=(2t^3-3t^2+1)p_i+(t^3-2t^2+t)hm_i$$
$$\quad+(-2t^3+3t^2)p_{i+1}+(t^3-t^2)hm_{i+1}$$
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

target C 已完成這組純數學前置量，但尚未將它們組成完整 surface。`legCenter(y,side)` 的 X 由 support profile 與左腿 knee-bend correction 組成，Z 由 profile front/back 平均與 side-specific offset fade 組成；side 僅接受 -1（left）或 +1（right）。`halfDepth(y)` 是 profile front/back 差的一半。`stanceHeight(y,side)` 僅在 left side 於高度 2.76–3.19 間依 smoothstep 淡出 0.018 的 rest-space vertical offset。`adductorWidth(y,medial,c)` 由 12-row `thighArch` 取得 gap 與 front/rear rail，依 c 正負選 rail，再依 HTML 原式作 medial interpolation 與 quadratic extension；不額外 clamp medial。四個 helper 的 canonical HTML 行號為 L39220-L39271，均為 `thighSurface()` 的必要輸入，不是 thigh surface 替代品。

S(a,b,x)=t^2(3-2t)`$，其中 # Native D3D12／RTX 4060 函式級實作細節

基準日期：2026-12-17  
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

$$\Delta t=\frac{1}{90}\ \mathrm{s}$$
Display delta 先 clamp 至 0.055 秒，再累加：

$$A\leftarrow A+\min(\Delta t_f,0.055)$$
$$\text{while }A\geq\frac{1}{90}:\quad \mathrm{step}(1/90),\quad A\leftarrow A-\frac{1}{90}$$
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

$$d_i=\frac{p_{i+1}-p_i}{x_{i+1}-x_i}$$
若相鄰 secant 異號或其中之一為零，內部 tangent 設為零；否則使用 weighted harmonic mean：

$$h_0=x_i-x_{i-1},\quad h_1=x_{i+1}-x_i$$
$$w_0=2h_1+h_0,\quad w_1=h_1+2h_0$$
$$m_i=\frac{w_0+w_1}{w_0/d_{i-1}+w_1/d_i}$$
在 interval [x_i,x_{i+1}] 中令 t=(x-x_i)/h，h=x_{i+1}-x_i。Cubic Hermite：

$$p(t)=(2t^3-3t^2+1)p_i+(t^3-2t^2+t)hm_i$$
$$\quad+(-2t^3+3t^2)p_{i+1}+(t^3-t^2)hm_{i+1}$$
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

target C 已完成這組純數學前置量，但尚未將它們組成完整 surface。`legCenter(y,side)` 的 X 由 support profile 與左腿 knee-bend correction 組成，Z 由 profile front/back 平均與 side-specific offset fade 組成；side 僅接受 -1（left）或 +1（right）。`halfDepth(y)` 是 profile front/back 差的一半。`stanceHeight(y,side)` 僅在 left side 於高度 2.76–3.19 間依 smoothstep 淡出 0.018 的 rest-space vertical offset。`adductorWidth(y,medial,c)` 由 12-row `thighArch` 取得 gap 與 front/rear rail，依 c 正負選 rail，再依 HTML 原式作 medial interpolation 與 quadratic extension；不額外 clamp medial。四個 helper 的 canonical HTML 行號為 L39220-L39271，均為 `thighSurface()` 的必要輸入，不是 thigh surface 替代品。

t=\min(1,\max(0,(x-a)/(b-a)))`$ 且 # Native D3D12／RTX 4060 函式級實作細節

基準日期：2026-12-17  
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

$$\Delta t=\frac{1}{90}\ \mathrm{s}$$
Display delta 先 clamp 至 0.055 秒，再累加：

$$A\leftarrow A+\min(\Delta t_f,0.055)$$
$$\text{while }A\geq\frac{1}{90}:\quad \mathrm{step}(1/90),\quad A\leftarrow A-\frac{1}{90}$$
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

$$d_i=\frac{p_{i+1}-p_i}{x_{i+1}-x_i}$$
若相鄰 secant 異號或其中之一為零，內部 tangent 設為零；否則使用 weighted harmonic mean：

$$h_0=x_i-x_{i-1},\quad h_1=x_{i+1}-x_i$$
$$w_0=2h_1+h_0,\quad w_1=h_1+2h_0$$
$$m_i=\frac{w_0+w_1}{w_0/d_{i-1}+w_1/d_i}$$
在 interval [x_i,x_{i+1}] 中令 t=(x-x_i)/h，h=x_{i+1}-x_i。Cubic Hermite：

$$p(t)=(2t^3-3t^2+1)p_i+(t^3-2t^2+t)hm_i$$
$$\quad+(-2t^3+3t^2)p_{i+1}+(t^3-t^2)hm_{i+1}$$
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

target C 已完成這組純數學前置量，但尚未將它們組成完整 surface。`legCenter(y,side)` 的 X 由 support profile 與左腿 knee-bend correction 組成，Z 由 profile front/back 平均與 side-specific offset fade 組成；side 僅接受 -1（left）或 +1（right）。`halfDepth(y)` 是 profile front/back 差的一半。`stanceHeight(y,side)` 僅在 left side 於高度 2.76–3.19 間依 smoothstep 淡出 0.018 的 rest-space vertical offset。`adductorWidth(y,medial,c)` 由 12-row `thighArch` 取得 gap 與 front/rear rail，依 c 正負選 rail，再依 HTML 原式作 medial interpolation 與 quadratic extension；不額外 clamp medial。四個 helper 的 canonical HTML 行號為 L39220-L39271，均為 `thighSurface()` 的必要輸入，不是 thigh surface 替代品。

a<b`$：

$$h_{\mathrm{stance}}(y,side)= \begin{cases} 0.018(1-S(2.76,3.19,y)),&side<0\\ 0,&side\geq0 \end{cases}$$
thighSurface(u,v,side) 由 u 繞腿部週期方向、v 高度方向取樣，再加入 kneecap、quadriceps、tibial ridge、tendon、calf heads、hamstring、popliteal、adductor 等 Gaussian fields。這些是實際 geometry displacement，不是可任意替換成 diffuse texture 的假陰影。

prepare_arch_offsets 以 256 個 angular samples 將 contour 與 ellipse radial difference 建成 arch offset table。legPoint 依順序套用 inner arch、anterior fairing、inguinal recess、posterior seat、posterior fold、garment gap。函式次序會影響最終結果，不可只將所有 offset 堆成未排序 sum。

legSectionPoint(u,y,side,gap) 是反解固定 y 截面的曲面取樣，從初始高度估計 v，最多 6 次 fixed-point correction；停止條件 abs(y-p.y)<=0.0001 或下一步不再改變。六次是演算法上限，不是任意曲面收斂保證。

### 3.3 Course、rise、saddle

cutHeight(theta) 取週期 Hermite cut curve；theta 正規化至 [-π,π] 後轉換成 degree domain。courseOffset 在 saddle angle 附近平滑補償不同腿根高度；courseHeight 將 offset 以 saddleStartRow 附近的 smooth window 混入；courseAtHeight 最多 5 次 fixed-point iteration 反解 course。

riseHeight 將 torso 上段 course height 混合至 tights top。tightsForm 在 torso height 以下 sample saddleRail，以上 sample pelvicSurface。tightsSupport 先以 theta±0.002 估 across tangent，再以 y±0.001 估 up tangent：

$$a=p(\theta+0.002,y)-p(\theta-0.002,y)$$
$$u=p(\theta,y+0.001)-p(\theta,y-0.001)$$
$$n=\widehat{-side\,(a\times u)}$$
此處帽號表示單位化：非零向量 # Native D3D12／RTX 4060 函式級實作細節

基準日期：2026-12-17  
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

$$\Delta t=\frac{1}{90}\ \mathrm{s}$$
Display delta 先 clamp 至 0.055 秒，再累加：

$$A\leftarrow A+\min(\Delta t_f,0.055)$$
$$\text{while }A\geq\frac{1}{90}:\quad \mathrm{step}(1/90),\quad A\leftarrow A-\frac{1}{90}$$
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

$$d_i=\frac{p_{i+1}-p_i}{x_{i+1}-x_i}$$
若相鄰 secant 異號或其中之一為零，內部 tangent 設為零；否則使用 weighted harmonic mean：

$$h_0=x_i-x_{i-1},\quad h_1=x_{i+1}-x_i$$
$$w_0=2h_1+h_0,\quad w_1=h_1+2h_0$$
$$m_i=\frac{w_0+w_1}{w_0/d_{i-1}+w_1/d_i}$$
在 interval [x_i,x_{i+1}] 中令 t=(x-x_i)/h，h=x_{i+1}-x_i。Cubic Hermite：

$$p(t)=(2t^3-3t^2+1)p_i+(t^3-2t^2+t)hm_i$$
$$\quad+(-2t^3+3t^2)p_{i+1}+(t^3-t^2)hm_{i+1}$$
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

target C 已完成這組純數學前置量，但尚未將它們組成完整 surface。`legCenter(y,side)` 的 X 由 support profile 與左腿 knee-bend correction 組成，Z 由 profile front/back 平均與 side-specific offset fade 組成；side 僅接受 -1（left）或 +1（right）。`halfDepth(y)` 是 profile front/back 差的一半。`stanceHeight(y,side)` 僅在 left side 於高度 2.76–3.19 間依 smoothstep 淡出 0.018 的 rest-space vertical offset。`adductorWidth(y,medial,c)` 由 12-row `thighArch` 取得 gap 與 front/rear rail，依 c 正負選 rail，再依 HTML 原式作 medial interpolation 與 quadratic extension；不額外 clamp medial。四個 helper 的 canonical HTML 行號為 L39220-L39271，均為 `thighSurface()` 的必要輸入，不是 thigh surface 替代品。

legCenter、halfDepth 使用 profile 與側別 stance correction。令 # Native D3D12／RTX 4060 函式級實作細節

基準日期：2026-12-17  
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

$$\Delta t=\frac{1}{90}\ \mathrm{s}$$
Display delta 先 clamp 至 0.055 秒，再累加：

$$A\leftarrow A+\min(\Delta t_f,0.055)$$
$$\text{while }A\geq\frac{1}{90}:\quad \mathrm{step}(1/90),\quad A\leftarrow A-\frac{1}{90}$$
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

$$d_i=\frac{p_{i+1}-p_i}{x_{i+1}-x_i}$$
若相鄰 secant 異號或其中之一為零，內部 tangent 設為零；否則使用 weighted harmonic mean：

$$h_0=x_i-x_{i-1},\quad h_1=x_{i+1}-x_i$$
$$w_0=2h_1+h_0,\quad w_1=h_1+2h_0$$
$$m_i=\frac{w_0+w_1}{w_0/d_{i-1}+w_1/d_i}$$
在 interval [x_i,x_{i+1}] 中令 t=(x-x_i)/h，h=x_{i+1}-x_i。Cubic Hermite：

$$p(t)=(2t^3-3t^2+1)p_i+(t^3-2t^2+t)hm_i$$
$$\quad+(-2t^3+3t^2)p_{i+1}+(t^3-t^2)hm_{i+1}$$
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

target C 已完成這組純數學前置量，但尚未將它們組成完整 surface。`legCenter(y,side)` 的 X 由 support profile 與左腿 knee-bend correction 組成，Z 由 profile front/back 平均與 side-specific offset fade 組成；side 僅接受 -1（left）或 +1（right）。`halfDepth(y)` 是 profile front/back 差的一半。`stanceHeight(y,side)` 僅在 left side 於高度 2.76–3.19 間依 smoothstep 淡出 0.018 的 rest-space vertical offset。`adductorWidth(y,medial,c)` 由 12-row `thighArch` 取得 gap 與 front/rear rail，依 c 正負選 rail，再依 HTML 原式作 medial interpolation 與 quadratic extension；不額外 clamp medial。四個 helper 的 canonical HTML 行號為 L39220-L39271，均為 `thighSurface()` 的必要輸入，不是 thigh surface 替代品。

S(a,b,x)=t^2(3-2t)`$，其中 # Native D3D12／RTX 4060 函式級實作細節

基準日期：2026-12-17  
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

$$\Delta t=\frac{1}{90}\ \mathrm{s}$$
Display delta 先 clamp 至 0.055 秒，再累加：

$$A\leftarrow A+\min(\Delta t_f,0.055)$$
$$\text{while }A\geq\frac{1}{90}:\quad \mathrm{step}(1/90),\quad A\leftarrow A-\frac{1}{90}$$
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

$$d_i=\frac{p_{i+1}-p_i}{x_{i+1}-x_i}$$
若相鄰 secant 異號或其中之一為零，內部 tangent 設為零；否則使用 weighted harmonic mean：

$$h_0=x_i-x_{i-1},\quad h_1=x_{i+1}-x_i$$
$$w_0=2h_1+h_0,\quad w_1=h_1+2h_0$$
$$m_i=\frac{w_0+w_1}{w_0/d_{i-1}+w_1/d_i}$$
在 interval [x_i,x_{i+1}] 中令 t=(x-x_i)/h，h=x_{i+1}-x_i。Cubic Hermite：

$$p(t)=(2t^3-3t^2+1)p_i+(t^3-2t^2+t)hm_i$$
$$\quad+(-2t^3+3t^2)p_{i+1}+(t^3-t^2)hm_{i+1}$$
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

target C 已完成這組純數學前置量，但尚未將它們組成完整 surface。`legCenter(y,side)` 的 X 由 support profile 與左腿 knee-bend correction 組成，Z 由 profile front/back 平均與 side-specific offset fade 組成；side 僅接受 -1（left）或 +1（right）。`halfDepth(y)` 是 profile front/back 差的一半。`stanceHeight(y,side)` 僅在 left side 於高度 2.76–3.19 間依 smoothstep 淡出 0.018 的 rest-space vertical offset。`adductorWidth(y,medial,c)` 由 12-row `thighArch` 取得 gap 與 front/rear rail，依 c 正負選 rail，再依 HTML 原式作 medial interpolation 與 quadratic extension；不額外 clamp medial。四個 helper 的 canonical HTML 行號為 L39220-L39271，均為 `thighSurface()` 的必要輸入，不是 thigh surface 替代品。

t=\min(1,\max(0,(x-a)/(b-a)))`$ 且 # Native D3D12／RTX 4060 函式級實作細節

基準日期：2026-12-17  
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

$$\Delta t=\frac{1}{90}\ \mathrm{s}$$
Display delta 先 clamp 至 0.055 秒，再累加：

$$A\leftarrow A+\min(\Delta t_f,0.055)$$
$$\text{while }A\geq\frac{1}{90}:\quad \mathrm{step}(1/90),\quad A\leftarrow A-\frac{1}{90}$$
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

$$d_i=\frac{p_{i+1}-p_i}{x_{i+1}-x_i}$$
若相鄰 secant 異號或其中之一為零，內部 tangent 設為零；否則使用 weighted harmonic mean：

$$h_0=x_i-x_{i-1},\quad h_1=x_{i+1}-x_i$$
$$w_0=2h_1+h_0,\quad w_1=h_1+2h_0$$
$$m_i=\frac{w_0+w_1}{w_0/d_{i-1}+w_1/d_i}$$
在 interval [x_i,x_{i+1}] 中令 t=(x-x_i)/h，h=x_{i+1}-x_i。Cubic Hermite：

$$p(t)=(2t^3-3t^2+1)p_i+(t^3-2t^2+t)hm_i$$
$$\quad+(-2t^3+3t^2)p_{i+1}+(t^3-t^2)hm_{i+1}$$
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

target C 已完成這組純數學前置量，但尚未將它們組成完整 surface。`legCenter(y,side)` 的 X 由 support profile 與左腿 knee-bend correction 組成，Z 由 profile front/back 平均與 side-specific offset fade 組成；side 僅接受 -1（left）或 +1（right）。`halfDepth(y)` 是 profile front/back 差的一半。`stanceHeight(y,side)` 僅在 left side 於高度 2.76–3.19 間依 smoothstep 淡出 0.018 的 rest-space vertical offset。`adductorWidth(y,medial,c)` 由 12-row `thighArch` 取得 gap 與 front/rear rail，依 c 正負選 rail，再依 HTML 原式作 medial interpolation 與 quadratic extension；不額外 clamp medial。四個 helper 的 canonical HTML 行號為 L39220-L39271，均為 `thighSurface()` 的必要輸入，不是 thigh surface 替代品。

a<b`$：

$$h_{\mathrm{stance}}(y,side)= \begin{cases} 0.018(1-S(2.76,3.19,y)),&side<0\\ 0,&side\geq0 \end{cases}$$
thighSurface(u,v,side) 由 u 繞腿部週期方向、v 高度方向取樣，再加入 kneecap、quadriceps、tibial ridge、tendon、calf heads、hamstring、popliteal、adductor 等 Gaussian fields。這些是實際 geometry displacement，不是可任意替換成 diffuse texture 的假陰影。

prepare_arch_offsets 以 256 個 angular samples 將 contour 與 ellipse radial difference 建成 arch offset table。legPoint 依順序套用 inner arch、anterior fairing、inguinal recess、posterior seat、posterior fold、garment gap。函式次序會影響最終結果，不可只將所有 offset 堆成未排序 sum。

legSectionPoint(u,y,side,gap) 是反解固定 y 截面的曲面取樣，從初始高度估計 v，最多 6 次 fixed-point correction；停止條件 abs(y-p.y)<=0.0001 或下一步不再改變。六次是演算法上限，不是任意曲面收斂保證。

### 3.3 Course、rise、saddle

cutHeight(theta) 取週期 Hermite cut curve；theta 正規化至 [-π,π] 後轉換成 degree domain。courseOffset 在 saddle angle 附近平滑補償不同腿根高度；courseHeight 將 offset 以 saddleStartRow 附近的 smooth window 混入；courseAtHeight 最多 5 次 fixed-point iteration 反解 course。

riseHeight 將 torso 上段 course height 混合至 tights top。tightsForm 在 torso height 以下 sample saddleRail，以上 sample pelvicSurface。tightsSupport 先以 theta±0.002 估 across tangent，再以 y±0.001 估 up tangent：

$$a=p(\theta+0.002,y)-p(\theta-0.002,y)$$
$$u=p(\theta,y+0.001)-p(\theta,y-0.001)$$
$$n=\widehat{-side\,(a\times u)}$$
q`$ 取 # Native D3D12／RTX 4060 函式級實作細節

基準日期：2026-12-17  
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

$$\Delta t=\frac{1}{90}\ \mathrm{s}$$
Display delta 先 clamp 至 0.055 秒，再累加：

$$A\leftarrow A+\min(\Delta t_f,0.055)$$
$$\text{while }A\geq\frac{1}{90}:\quad \mathrm{step}(1/90),\quad A\leftarrow A-\frac{1}{90}$$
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

$$d_i=\frac{p_{i+1}-p_i}{x_{i+1}-x_i}$$
若相鄰 secant 異號或其中之一為零，內部 tangent 設為零；否則使用 weighted harmonic mean：

$$h_0=x_i-x_{i-1},\quad h_1=x_{i+1}-x_i$$
$$w_0=2h_1+h_0,\quad w_1=h_1+2h_0$$
$$m_i=\frac{w_0+w_1}{w_0/d_{i-1}+w_1/d_i}$$
在 interval [x_i,x_{i+1}] 中令 t=(x-x_i)/h，h=x_{i+1}-x_i。Cubic Hermite：

$$p(t)=(2t^3-3t^2+1)p_i+(t^3-2t^2+t)hm_i$$
$$\quad+(-2t^3+3t^2)p_{i+1}+(t^3-t^2)hm_{i+1}$$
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

target C 已完成這組純數學前置量，但尚未將它們組成完整 surface。`legCenter(y,side)` 的 X 由 support profile 與左腿 knee-bend correction 組成，Z 由 profile front/back 平均與 side-specific offset fade 組成；side 僅接受 -1（left）或 +1（right）。`halfDepth(y)` 是 profile front/back 差的一半。`stanceHeight(y,side)` 僅在 left side 於高度 2.76–3.19 間依 smoothstep 淡出 0.018 的 rest-space vertical offset。`adductorWidth(y,medial,c)` 由 12-row `thighArch` 取得 gap 與 front/rear rail，依 c 正負選 rail，再依 HTML 原式作 medial interpolation 與 quadratic extension；不額外 clamp medial。四個 helper 的 canonical HTML 行號為 L39220-L39271，均為 `thighSurface()` 的必要輸入，不是 thigh surface 替代品。

legCenter、halfDepth 使用 profile 與側別 stance correction。令 # Native D3D12／RTX 4060 函式級實作細節

基準日期：2026-12-17  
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

$$\Delta t=\frac{1}{90}\ \mathrm{s}$$
Display delta 先 clamp 至 0.055 秒，再累加：

$$A\leftarrow A+\min(\Delta t_f,0.055)$$
$$\text{while }A\geq\frac{1}{90}:\quad \mathrm{step}(1/90),\quad A\leftarrow A-\frac{1}{90}$$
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

$$d_i=\frac{p_{i+1}-p_i}{x_{i+1}-x_i}$$
若相鄰 secant 異號或其中之一為零，內部 tangent 設為零；否則使用 weighted harmonic mean：

$$h_0=x_i-x_{i-1},\quad h_1=x_{i+1}-x_i$$
$$w_0=2h_1+h_0,\quad w_1=h_1+2h_0$$
$$m_i=\frac{w_0+w_1}{w_0/d_{i-1}+w_1/d_i}$$
在 interval [x_i,x_{i+1}] 中令 t=(x-x_i)/h，h=x_{i+1}-x_i。Cubic Hermite：

$$p(t)=(2t^3-3t^2+1)p_i+(t^3-2t^2+t)hm_i$$
$$\quad+(-2t^3+3t^2)p_{i+1}+(t^3-t^2)hm_{i+1}$$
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

target C 已完成這組純數學前置量，但尚未將它們組成完整 surface。`legCenter(y,side)` 的 X 由 support profile 與左腿 knee-bend correction 組成，Z 由 profile front/back 平均與 side-specific offset fade 組成；side 僅接受 -1（left）或 +1（right）。`halfDepth(y)` 是 profile front/back 差的一半。`stanceHeight(y,side)` 僅在 left side 於高度 2.76–3.19 間依 smoothstep 淡出 0.018 的 rest-space vertical offset。`adductorWidth(y,medial,c)` 由 12-row `thighArch` 取得 gap 與 front/rear rail，依 c 正負選 rail，再依 HTML 原式作 medial interpolation 與 quadratic extension；不額外 clamp medial。四個 helper 的 canonical HTML 行號為 L39220-L39271，均為 `thighSurface()` 的必要輸入，不是 thigh surface 替代品。

S(a,b,x)=t^2(3-2t)`$，其中 # Native D3D12／RTX 4060 函式級實作細節

基準日期：2026-12-17  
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

$$\Delta t=\frac{1}{90}\ \mathrm{s}$$
Display delta 先 clamp 至 0.055 秒，再累加：

$$A\leftarrow A+\min(\Delta t_f,0.055)$$
$$\text{while }A\geq\frac{1}{90}:\quad \mathrm{step}(1/90),\quad A\leftarrow A-\frac{1}{90}$$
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

$$d_i=\frac{p_{i+1}-p_i}{x_{i+1}-x_i}$$
若相鄰 secant 異號或其中之一為零，內部 tangent 設為零；否則使用 weighted harmonic mean：

$$h_0=x_i-x_{i-1},\quad h_1=x_{i+1}-x_i$$
$$w_0=2h_1+h_0,\quad w_1=h_1+2h_0$$
$$m_i=\frac{w_0+w_1}{w_0/d_{i-1}+w_1/d_i}$$
在 interval [x_i,x_{i+1}] 中令 t=(x-x_i)/h，h=x_{i+1}-x_i。Cubic Hermite：

$$p(t)=(2t^3-3t^2+1)p_i+(t^3-2t^2+t)hm_i$$
$$\quad+(-2t^3+3t^2)p_{i+1}+(t^3-t^2)hm_{i+1}$$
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

target C 已完成這組純數學前置量，但尚未將它們組成完整 surface。`legCenter(y,side)` 的 X 由 support profile 與左腿 knee-bend correction 組成，Z 由 profile front/back 平均與 side-specific offset fade 組成；side 僅接受 -1（left）或 +1（right）。`halfDepth(y)` 是 profile front/back 差的一半。`stanceHeight(y,side)` 僅在 left side 於高度 2.76–3.19 間依 smoothstep 淡出 0.018 的 rest-space vertical offset。`adductorWidth(y,medial,c)` 由 12-row `thighArch` 取得 gap 與 front/rear rail，依 c 正負選 rail，再依 HTML 原式作 medial interpolation 與 quadratic extension；不額外 clamp medial。四個 helper 的 canonical HTML 行號為 L39220-L39271，均為 `thighSurface()` 的必要輸入，不是 thigh surface 替代品。

t=\min(1,\max(0,(x-a)/(b-a)))`$ 且 # Native D3D12／RTX 4060 函式級實作細節

基準日期：2026-12-17  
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

$$\Delta t=\frac{1}{90}\ \mathrm{s}$$
Display delta 先 clamp 至 0.055 秒，再累加：

$$A\leftarrow A+\min(\Delta t_f,0.055)$$
$$\text{while }A\geq\frac{1}{90}:\quad \mathrm{step}(1/90),\quad A\leftarrow A-\frac{1}{90}$$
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

$$d_i=\frac{p_{i+1}-p_i}{x_{i+1}-x_i}$$
若相鄰 secant 異號或其中之一為零，內部 tangent 設為零；否則使用 weighted harmonic mean：

$$h_0=x_i-x_{i-1},\quad h_1=x_{i+1}-x_i$$
$$w_0=2h_1+h_0,\quad w_1=h_1+2h_0$$
$$m_i=\frac{w_0+w_1}{w_0/d_{i-1}+w_1/d_i}$$
在 interval [x_i,x_{i+1}] 中令 t=(x-x_i)/h，h=x_{i+1}-x_i。Cubic Hermite：

$$p(t)=(2t^3-3t^2+1)p_i+(t^3-2t^2+t)hm_i$$
$$\quad+(-2t^3+3t^2)p_{i+1}+(t^3-t^2)hm_{i+1}$$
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

target C 已完成這組純數學前置量，但尚未將它們組成完整 surface。`legCenter(y,side)` 的 X 由 support profile 與左腿 knee-bend correction 組成，Z 由 profile front/back 平均與 side-specific offset fade 組成；side 僅接受 -1（left）或 +1（right）。`halfDepth(y)` 是 profile front/back 差的一半。`stanceHeight(y,side)` 僅在 left side 於高度 2.76–3.19 間依 smoothstep 淡出 0.018 的 rest-space vertical offset。`adductorWidth(y,medial,c)` 由 12-row `thighArch` 取得 gap 與 front/rear rail，依 c 正負選 rail，再依 HTML 原式作 medial interpolation 與 quadratic extension；不額外 clamp medial。四個 helper 的 canonical HTML 行號為 L39220-L39271，均為 `thighSurface()` 的必要輸入，不是 thigh surface 替代品。

a<b`$：

$$h_{\mathrm{stance}}(y,side)= \begin{cases} 0.018(1-S(2.76,3.19,y)),&side<0\\ 0,&side\geq0 \end{cases}$$
thighSurface(u,v,side) 由 u 繞腿部週期方向、v 高度方向取樣，再加入 kneecap、quadriceps、tibial ridge、tendon、calf heads、hamstring、popliteal、adductor 等 Gaussian fields。這些是實際 geometry displacement，不是可任意替換成 diffuse texture 的假陰影。

prepare_arch_offsets 以 256 個 angular samples 將 contour 與 ellipse radial difference 建成 arch offset table。legPoint 依順序套用 inner arch、anterior fairing、inguinal recess、posterior seat、posterior fold、garment gap。函式次序會影響最終結果，不可只將所有 offset 堆成未排序 sum。

legSectionPoint(u,y,side,gap) 是反解固定 y 截面的曲面取樣，從初始高度估計 v，最多 6 次 fixed-point correction；停止條件 abs(y-p.y)<=0.0001 或下一步不再改變。六次是演算法上限，不是任意曲面收斂保證。

### 3.3 Course、rise、saddle

cutHeight(theta) 取週期 Hermite cut curve；theta 正規化至 [-π,π] 後轉換成 degree domain。courseOffset 在 saddle angle 附近平滑補償不同腿根高度；courseHeight 將 offset 以 saddleStartRow 附近的 smooth window 混入；courseAtHeight 最多 5 次 fixed-point iteration 反解 course。

riseHeight 將 torso 上段 course height 混合至 tights top。tightsForm 在 torso height 以下 sample saddleRail，以上 sample pelvicSurface。tightsSupport 先以 theta±0.002 估 across tangent，再以 y±0.001 估 up tangent：

$$a=p(\theta+0.002,y)-p(\theta-0.002,y)$$
$$u=p(\theta,y+0.001)-p(\theta,y-0.001)$$
$$n=\widehat{-side\,(a\times u)}$$
q/\lVert q\rVert`$；零向量保留為零，與 HTML 所用 Three.js `Vector3.normalize()` 的退化結果一致。其後依 seam、saddle normal、x 分量、anterior direction 調整 normal，再沿該 normal 加入 skin separation／brief support／inguinal recess。兩方向 finite-difference step 不相同；foundation geometry.c 把二者都設成 0.002，需修正。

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

$$n_v=\widehat{\sum_{f\ni v}(p_b-p_a)\times(p_c-p_a)}$$
先 normalize 每個 face normal 再平均，會改變面積權重，不等價。

risePatch 沿 representative adjacency 做 BFS。對每個 node，先檢查 y boundary。如果 p.y >= tightsTop-.012，必須停止該 node 的 traversal；否則依距離決定 weight：

$$d=\sqrt{\left(\frac{\Delta u}{r_u}\right)^2+\left(\frac{\Delta v}{r_v}\right)^2}$$
$$w=(1-d)^{2.35},\qquad w_L=(1-d)^{1.35}\qquad(d<1)$$
HTML 把上界判斷放在 BFS continuation 之前。Native 目前只把該 node weight 設零但仍 traversal，可能把 patch 傳到不應抵達的 node。

## 5. Stocking pull、physics 與 collision

### 5.1 Pull target、patch 與 state

目標拉扯長度：

$$L=0.29+0.56(0.65)+120(0.0022)=0.918$$
這是 model-space length，不是公尺。tear threshold 分支移除後，tension 可作為 strain／pose response；不得在 tension 到達舊 tear threshold 時自動 release 或中斷 pull。

普通 leg patch 在 UV 橢圓鄰域內建立 weights：

$$w_i=(1-d_i)^{2.35},\qquad w_{L,i}=(1-d_i)^{1.35}$$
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

$$a_i=\sum_{j\in N(i)}(d_j-d_i)$$
$$v_i^{n+1}=(v_i^n+((w_iT-d_i^n)k+c\,a_i)\Delta t)e^{-\gamma\Delta t}$$
$$d_i^{n+1}=d_i^n+v_i^{n+1}\Delta t$$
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

$$p_{n+1}=p_n+D(p_n-p_{n-1})+a_n\Delta t^2$$
$$D=e^{-\gamma\Delta t}$$
γ=4.3（pinch）或 3.85（一般）。加速度含：
- gravity y=-7.15；
- rest memory 3.8+12.2(1-h)^2；
- calm pose recovery 4.5+2.5(1-h)；
- wind normal pressure、drag、hem lift、radial outward force；
- stocking pull 對裙布的加速度耦合。

風場使用 2 秒 gust period；phase 大於 1.24 時停止該 gust。每列有 flow delay 與 exposure；normal pressure 近似 1.85 s|s| 並 clamp [-60,60]；drag=.49×speed；lift=.73×hem²×speed²；radial outward=.50×lift/r。這是視覺導向的受力模型，不是 CFD，不能任意替換成不同 wind function。

### 6.3 PBD links

每條 link 儲存端點 a,b、rest length ℓ₀、stiffness k。令 d=p_b-p_a，ℓ=|d|，mobility m_a,m_b：

$$c=\frac{\ell-\ell_0}{\ell}\frac{k}{m_a+m_b}$$
$$p_a\leftarrow p_a+m_acd,\qquad p_b\leftarrow p_b-m_bcd$$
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

$$A=\frac{|a_c\times u_c|}{\max(10^{-6},|a_r\times u_r|)}$$
$$X=\max\left(\frac{|a_c|}{\max(10^{-4},|a_r|)},\frac{|u_c|}{\max(10^{-4},|u_r|)}\right)$$
$$e=0.74\max(0,A-1)+0.42\max(0,X-1)+0.95Lw_L\,smooth(0.50,1,A)$$
Rise patch descriptor 依 representative adjacency edges 取最大 extension，再加 .95×anchorLoad×loadWeight。D3D12 應將 descriptor 寫在 GPU buffer 並供 PS／shadow shader 共用。

### 7.2 Knit filtering and anisotropic response

HTML knit UV frequency 約 (242,660)。band function：

$$B(q)=\cos(2\pi q)e^{-3.2\,fwidth(q)^2}$$
knit_detail 由 wale/course band、filament、slub noise 與 resolved footprint 組成。minification resolve 依 pixel footprint attenuation。不可把 fwidth 移到 vertex shader。Tangent frame 由 screen derivatives 建立，rest wale 在 relaxed rise 區混合回 tangent；反光包含 softbox、silk、rim three lobes；stretch 同時影響 fiber retention、rib、highlights。若將材質做預烘焙／texture atlas，須證明在不同視角、縮放、stretch 下結果相同。

### 7.3 Skin yarn shadow

每腿 target 1024×1024，depth texture 為 unsigned integer，nearest filter，no mip。HTML light ortho bounds ±2.20，near=.25、far=9，focus=(0,2.05,0)，light direction=(-.73,.52,.87) 受 body rotation inverse 轉換。Depth bias：

$$b_d=0.000075+0.00016(1-\max(N\cdot L,0))$$
3×3 taps；中心列／欄權重各 2，總 weight 16。step size：

$$s=\frac{\min(6,\max(0.8,0.80+320\,gap))}{1024}$$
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

$$M_p=36,378\times48=1,746,144\ \mathrm{bytes}$$
兩份 ping-pong：

$$M_{pp}=2M_p=3,492,288\ \mathrm{bytes}\approx3.33\ \mathrm{MiB}$$
64 threads/group：

$$G=\left\lceil\frac{36,378}{64}\right\rceil=569$$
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

$$x_{ndc}=2x/W-1,\qquad y_{ndc}=1-2y/H$$
Orthographic camera rays 方向相同，只是 origin 沿 screen-right／screen-up 平移。必須使用與 render 同一個 camera matrix／frame version。Opaque body／briefs 是 blockers；closest hit 才能被互動。

### 10.2 Barycentric anchor

對 triangle vertices a,b,c，hit point：

$$p=\lambda_a a+\lambda_b b+\lambda_c c,\quad \lambda_a+\lambda_b+\lambda_c=1$$
必須保留三個 barycentric weights，而不是只取最大的 corner particle。若 render vertices 映射到 sim nodes，hit weights 再乘 render-to-sim mapping weights，聚合至 sim node IDs；這才是實際 drag anchor。

### 10.3 Drag plane

HTML begin grab 時以 camera forward 與初始 hit point 建立 camera-facing plane，整次 pointer drag 使用同一個 plane。對 ray x(t)=o+td，plane n·x+c=0：

$$t=-\frac{n\cdot o+c}{n\cdot d}$$
若 n·d=0 或 t<0，無有效 hit。此 drag plane 與 RMB camera pan 是不同 input path；不可混為一談。

### 10.4 RMB camera-basis pan

令 camera screen-right 為 R_c，screen-up 為 U_c；orthographic view height 為 H_v，pixel viewport height 為 H_p。對 pointer delta (dx,dy)，每 pixel world displacement：

$$s_x=\frac{H_v}{H_p}dx,\qquad s_y=\frac{H_v}{H_p}dy$$
$$\Delta F=-s_xR_c+s_yU_c$$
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

## 12. 本階段完成與尚未完成

本次已從零新增第一版 Win32／D3D12 啟動程式：`src/main.c`、`src/renderer.h`、`src/renderer.c`；新增 `scripts/build.sh`、`Makefile`、`.clang-format`。啟動流程為 Win32 window → NVIDIA 非 software adapter enumeration → Feature Level 12_2 device creation／feature query → Shader Model 6.5 query → Direct queue／fence → two-buffer flip-discard swapchain／RTV → clear／Present。Resize 會先等待 GPU idle 再釋放 backbuffers 與呼叫 ResizeBuffers；frame allocator 依 swapchain backbuffer index 與 fence 重用。

這是啟動骨架，不是完整 3D renderer。尚無 root signature／PSO／shader／geometry／texture／camera／Picking／simulation／worker pool／DRED／PIX。build script 與 Makefile 尚未在 UCRT64 環境執行；本次工作環境沒有 MinGW UCRT64 GCC、DXC、Windows SDK 或 RTX 4060，故所有 compile、device、package 與效能驗收均未完成。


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
| legCenter／halfDepth／stanceHeight | silk_geometry_calculate_leg_center／silk_geometry_calculate_half_depth／silk_geometry_calculate_stance_height | 每高度截面中心、半深度與側別 stance offset | 左右腿 center、profile clamp 與 stance fade |
| adductorWidth／thighArch | silk_geometry_calculate_adductor_width／silk_geometry_thigh_arch | front/rear arch rails 與 medial interpolation | front/rear branch、arch endpoints、medial extension |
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

本節列出 `native-d3d11-foundation` reference branch 中確實存在的函式責任，僅供 HTML ↔ Native 差異核對；不代表這些 C／HLSL source 已存在於 D3D12 target branch，也不表示應直接複製。D3D12 target 的 source 必須依 HTML 行為重新設計／實作。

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

## 17. DXIL、target-native machine code、PSO cache 與 Advanced Shader Delivery

### 17.1 可行性結論：預編譯 shader bytecode 可交給主程式，但不能把 SASS 當作 D3D12 shader bytecode

D3D12 的 Graphics／Compute PSO descriptor 使用 D3D12_SHADER_BYTECODE，其資料欄位是 shader bytecode 的記憶體指標與長度。Microsoft 文件明確允許將 FXC／DXC 編譯 blob 從磁碟完整讀入，再把整個 blob 原樣交給 D3D12。故本專案可在 build-time 預先編譯 shader，主程式啟動時讀取 executable sibling shader/ 下的 DXIL，填入 PSO descriptor；runtime 不需要啟動 DXC。

必須區分三種產物：

1. HLSL：可維護的 shader source。
2. DXIL：DXC 產生、可交給 D3D12 runtime／driver 的編譯 shader blob；它不是 NVIDIA SASS。
3. Target-native GPU code：依 adapter architecture、driver compiler、PSO descriptor 及 runtime／driver ABI 產生或快取的硬體執行形式。

公開 D3D12 Graphics／Compute PSO API 的 shader input 是 D3D12_SHADER_BYTECODE，不是 CUDA cubin 或 NVIDIA SASS。不可將 SASS／cubin 直接 cast 成 D3D12_SHADER_BYTECODE，也不可宣稱 DXIL 本身就是 RTX 4060 的最終 native instruction stream。一般 DXIL 路徑仍由 D3D12 runtime／driver 建立目標硬體 PSO。若要將目標 GPU／driver 編譯工作前移到使用者安裝前，應研究 17.5 的 Advanced Shader Delivery，而非未公開的 driver interface。

### 17.2 Build-time DXIL 產物流程

target branch 現已具備 `scripts/build.sh`、`Makefile`、`src/main.c`、`src/renderer.c` 與 `src/renderer.h` 的第一版 C11 UCRT64／Win32／D3D12 啟動骨架；目前尚無 `shaders/`、HLSL source 或 DXIL 產物。接下來要在本分支建立 DXC build rules、DXIL validation／reflection 與 ABI manifest。native-d3d11-foundation 參考分支的 `tools/shadercheck.c` 使用 D3DCompileFromFile，targets 為 vs_5_0、ps_5_0、cs_5_0，輸出 `.cso`；它是 D3D11 Shader Model 5.0／DXBC，不是 D3D12 DXIL。不可把舊 `.cso` 改名為 `.dxil`、交給 D3D12 或複製 D3D11 shader compiler 作為 target pipeline。

預定 build 流程：

1. 保留 shaders/*.hlsl 為 source of truth；每一個 entry point／profile 組合都要有明確 build rule。
2. 使用 build-time DXC，以明確 -E entry、-T vs_6_5／ps_6_5／cs_6_5 及 Release optimization flags 編譯。除非經驗證的 target requirement 改變，不因 SDK 支援更新 profile 就自動提高最低 profile。
3. 將結果寫入 build staging 的 shader/，例如 stocking_vs_main.dxil、cloth_cs_main.dxil、skirt_ps_main.dxil；package 時複製至執行檔旁 shader/。textures/ 仍依既定 sibling-folder 規格封裝。
4. 每個 DXIL 產物須通過 DXIL validation；build-time reflection／manifest 檢查 entry point、profile、thread-group size、resource binding、input／output signature、constant-buffer layout 及 StructuredBuffer stride。C/HLSL ABI 錯誤必須在 build 或 tests 階段攔截。
5. Manifest 記錄 shader source hash、DXC version、compile flags、entry／profile、shader model、ABI/layout version 與 DXIL hash。相同檔名但不同內容不得混入舊 package。
6. Release executable 只讀取已編譯 DXIL；正常 runtime 不依賴 DXC compiler、HLSL source 或 MSYS2 runtime DLL。除非另有明確需求，shader 保持 executable sibling shader/ 外部檔案，不改成 embedded resource，以符合專案既定路徑 contract。

### 17.3 Runtime 載入與 PSO 建立次序

1. 從主執行檔所在目錄解析 shader/，不可依賴 process current working directory。
2. 讀取 manifest，檢查檔案存在、長度非零、hash／版本吻合；錯誤訊息包含 executable path、shader path、entry point、profile、預期／實際 hash。
3. 建立 root signature 與完整 PSO descriptor，將 DXIL buffer pointer／length 填入 D3D12_SHADER_BYTECODE。
4. 先嘗試載入可用的本機 Pipeline Library；cache miss／不相容時，使用 DXIL 呼叫 CreateGraphicsPipelineState／CreateComputePipelineState。
5. PSO 建立成功後，輸入 DXIL CPU file buffer 可依已完成的 API 呼叫生命週期釋放；PSO 與 GPU resources 則按 COM reference 與 fence 規則管理。
6. 正常 render／dispatch 前先建立所有實際會用到的 PSO，避免首次 draw／dispatch 才發生 pipeline creation hitch。若使用多執行緒建立 PSO，須確認所用 driver／library API 的 concurrency 規則；同一 cache entry 的 concurrent load／store 必須同步。
7. PSO 建立失敗須回報 HRESULT、adapter description、driver version、PSO name、root-signature version、shader manifest hash、render-target／depth format，以及 API 可取得的 compiler／debug information；不能只顯示 shader failed。

### 17.4 本機 Pipeline Library／Cached PSO

第一個 cache 候選為 ID3D12Device1::CreatePipelineLibrary 與 ID3D12PipelineLibrary：

- 查詢 D3D12_FEATURE_SHADER_CACHE，確認 D3D12_SHADER_CACHE_SUPPORT_LIBRARY；不支援時退回直接從 DXIL 建立 PSO。
- 從磁碟載入 serialized library blob，呼叫 CreatePipelineLibrary；成功後以 LoadGraphicsPipeline／LoadComputePipeline 嘗試命中。
- Load miss、descriptor mismatch 或 invalid cache 時，從 DXIL 建立 PSO，再 StorePipeline。
- 使用 GetSerializedSize 配置 buffer、Serialize 輸出；以暫存檔加 atomic replace 寫回，避免中斷寫檔破壞最後一份有效 cache。
- 可另外評估 ID3D12PipelineState::GetCachedBlob 與 D3D12_CACHED_PIPELINE_STATE，但不得把它視為跨機器通用 shader binary。

Microsoft 明確指出 serialized Pipeline Library 可能因 runtime／driver 更新失效，且不具跨硬體／device portability；Cached PSO data 亦與取得時的 hardware、driver、machine 有關。因此它只可作本機 acceleration cache，不得成為安裝包唯一 shader 來源，也不得把開發機 RTX 4060 cache blob 複製給其他使用者。Cache miss／版本不符必須無損退回 DXIL PSO creation。

應用程式可將 shader hash、PSO descriptor schema、root-signature ABI、adapter LUID、driver／runtime version 作為 cache namespace 與診斷資料；即使 metadata 相同，仍須讓 D3D12 runtime 驗證 cache blob。Cache 放在使用者可寫的位置，不要求安裝目錄可寫。

### 17.5 Advanced Shader Delivery：最接近 target GPU 預編譯交付的公開機制

D3D12 Advanced Shader Delivery（ASD）比 DXIL 加本機 PSO cache 更接近 target-specific precompilation，但它不是 raw SASS file delivery：

1. 應用程式建立 State Object Database（SODB），收錄它會建立的 PSO／State Object descriptors，以及重建它們所需的 DXIL；SODB 不是 GPU-native machine-code blob。
2. 設定 executable identity、application version、engine identity／version；每個 pipeline 使用穩定 key 與 version，shader 或 descriptor 改變後更新相應 version。
3. 以程式列舉 pipeline descriptors 並呼叫 StorePipelineStateDesc／StoreStateObjectDesc，或在代表性 playthrough 中 capture SODB。Capture 必須覆蓋正常執行時的 PSO configurations。
4. 由支援的 Independent Hardware Vendor（IHV）compiler plugin 將 SODB 編譯成對應 adapter family／compiler ABI 的 Precompiled Shader Database（PSDB）。
5. Installer／storefront 依 adapter/compiler ABI 取得並註冊相符 PSDB；D3D12 runtime 建立 PSO／state object 時查詢已註冊資料。PSDB 命中時可避免一般 runtime shader compilation；miss 時仍須保留 SODB／DXIL fallback。
6. 使用 D3D12CacheListener／官方 ASD 工具檢查 cache hit rate，並測試 clean cache、PSDB miss、driver 更新、不同 adapter、shader version 更新等情況。

Microsoft DirectX-Graphics-Samples 的 ASD guide 列出 prerequisites：Agility SDK 1.619.5 或更新版本、Windows 11 24H2 build 26100.1000 或更新版本，以及支援 ASD 的 GPU／driver。必須執行 D3D12StateObjectCompiler.exe list --adapters，確認 IHV compiler plugin 路徑及 ABI Support 的 Feature Supported 狀態；不能從 RTX 4060 型號推定 driver 已支援 ASD。查核日 2026-12-16，Microsoft Agility SDK 官方下載頁最新正式 release 為 1.621.0，release date 為 2026-12-02；這不會自動證明安裝中的 RTX 4060 driver 有 ASD compiler support。

ASD 是具有 OS／Agility runtime／IHV plugin／ABI／registration 前提的 optional distribution path。若程式採單一 portable executable 且沒有 installer／storefront，不得假設使用者機器已有註冊 PSDB。正式 baseline 仍是 sibling shader/*.dxil、一般 PSO creation、本機 Pipeline Library；ASD 不支援時程式必須正常啟動。

### 17.6 本專案決策與驗收

- **正式 baseline：** DXC build-time 編譯 DXIL；主程式載入完整 DXIL blob 並交給 D3D12 PSO API；本機 Pipeline Library／Cached PSO 加速再次啟動。
- **條件式選項：** RTX 4060 driver／IHV compiler ABI 確認支援後，才評估 SODB→PSDB→registration 的 ASD。
- **不宣稱支援：** 將 NVIDIA SASS／CUDA cubin 直接餵給公開 D3D12 Graphics／Compute PSO API。若 NVIDIA 未來提供正式公開且明確支援 D3D12 的接口，再獨立評估。
- 比較 cold DXIL PSO creation、warm local cache、cache corruption／driver mismatch fallback、ASD PSDB hit／miss。記錄各 PSO 建立時間、啟動總時間、首次畫面 hitch、cache hit ratio；所有路徑的 render image 與 simulation output 必須一致。

## 18. Shared memory／groupshared bank conflict 設計

### 18.1 硬體事實與 API 保證界線

NVIDIA 官方 CUDA GPU Compute Capability 表將 GeForce RTX 4060 列為 Compute Capability 8.9。NVIDIA CUDA Programming Guide 描述其 shared memory bank model：32 個 banks，連續的 32-bit words 對應連續 banks；同一 warp 的多個 threads 存取同一 bank 的不同地址時會 serialize；read 同一地址則可 broadcast。這是 RTX 4060 的 NVIDIA 硬體參考模型。

D3D12／HLSL 的 groupshared 語言與 API contract 並未對跨 vendor 硬體承諾實際 bank mapping。以下 32-bank 公式是 RTX 4060 分析假設與量測模型，不是 D3D12 保證。必須對實際 DXIL、driver、RTX 4060 做 profiler／microbenchmark 驗證。

對 4-byte aligned 的 32-bit scalar word，NVIDIA 32-bank 模型可用：

$$bank(a)=floor(byteAddress(a)/4) mod 32$$

其中 a 是 groupshared byte address。Warp lanes 若依序存取連續 32-bit words，通常分布到不同 banks；若地址以 32 個 words 為 stride，32 個 lanes 可能都落在同一 bank，形成 32-way conflict。若所有 lanes read 同一個 address，則是 broadcast，不應誤算成 32-way conflict。

### 18.2 32×32 transpose 與 padding

假設 groupshared float tile[32][32] 採 row-major、每元素 4 bytes。當一個 warp 的 lane i 讀取 tile[i][0]，各 lane 的 word index 相差 32，bank index 相同，形成 32-way conflict。

改為 groupshared float tile[32][33] 後，每 row stride 為 33 words，lane i 的 bank index 隨 i 改變，可解除這個特定 column-read pattern。這不是所有 kernel 都應加 padding：row access 可能原本已無 conflict，padding 也會增加 groupshared footprint。

對 float2／float4、64-bit 值、16-bit packed values、不同 base alignment、vectorized load/store，不能直接套用 32-bit scalar 的簡單 lane→bank 推論。要檢查 compiler 最終 load/store width、address calculation、shared-memory transaction segmentation，再以 target profiler 驗證；不可看到 2D array 就機械式將 dimension +1。

### 18.3 Wave、thread group 與 barrier 層級

- D3D12 thread group size 不等於 hardware wave size。查詢 D3D12_FEATURE_D3D12_OPTIONS1 的 Wave Ops、WaveLaneCountMin、WaveLaneCountMax；shader 以 WaveGetLaneCount() 取得實際 lane count，不假設 wave 是 32 或 64。
- GroupMemoryBarrierWithGroupSync／DeviceMemoryBarrierWithGroupSync 只處理同一 thread group 的同步；不能讓不同 thread groups 在單一 dispatch 中形成 global rendezvous。
- HTML face correction 的 wavefront ordering 是跨依賴 faces 的全域順序。groupshared flag 可做 group-local aggregation，但不能代替 dispatch 之間的 UAV ordering／resource barrier；若 dependency wave 跨 group，須以獨立 dispatch 或可證明正確的全域排程保持順序。
- groupshared allocation、register count、resident waves、occupancy 與 barrier 次數必須一起量測。降低 bank conflict 若造成 occupancy 大幅下降，可能令整體更慢。

### 18.4 本專案主要 kernel 的候選判斷

| Kernel／資料 | 初始策略 | 可嘗試 groupshared 的條件 | 不可破壞的語意 |
|---|---|---|---|
| Stocking particle ping-pong | 先不用 groupshared；source／destination 依 particle owner 分工 | 鄰域資料在同一 tile 重複讀取，且可形成規則 tile＋halo，profile 顯示 global traffic 是瓶頸 | 每個 destination particle 唯一 owner；source snapshot 不變；ping-pong 次序不變 |
| Stitch representative／CSR adjacency | 保留 global CSR reads | 同一 group 重複使用相同 representatives，且可 coalesced load | representative identity、adjacency order、inactive node filtering、area-weighted normal accumulation |
| Face correction wavefront | groupshared 僅保存 group-local touched flags／小型 staging | group-local reduction 可少一次 global traffic，且跨 group 順序仍由 dispatch／barrier 保證 | 五個 face samples 的原始順序與 shared-vertex wavefront dependencies |
| DressHull contact deposit | 先做 exact max semantics 的 UAV atomic 或 deterministic segmented reduction baseline | 145×129 contact grid 的 local 5×5 deposit 出現 hot bins，可先做 group-local max | contact[cell]=max(old,new)、週期 seam、每 substep clear→deposit→skirt consume |
| Skirt PBD links | 不使用 groupshared 來重排 in-place constraints | 只有 dependency-DAG level 的 endpoints 完全位於 group-local tile，且跨 group dependency 已拆分 | 共享 endpoint 的原始 link order；不能默默改成 Jacobi snapshot solver |
| Normal／stitch reduction | 可測試 group-local partial sums | 多個 faces 對相同 local representative 的貢獻可先在 group 內合併 | 先累積未 normalize 的 area-weighted cross products，最後才 normalize；跨 group partial sums 需 reduction |

DressHull contact grid 在 HTML 中由 Y=144、A=128 及閉合邊界配置而來，儲存大小為 (Y+1)×(A+1)；每個 deposit 最多更新周圍 5×5 cells。這類 local write contention 首先是 atomic／reduction contention，不等於 shared-memory bank conflict。若將局部 max 暫存於 groupshared，仍須處理 cell-to-bank mapping、wrap seam、group halo、local initialization、barrier 與 flush 到 global UAV 的順序。

### 18.5 Benchmark 與接受條件

每個候選 kernel 至少比較 no-groupshared baseline、原始 tile、padding tile，必要時再比較 XOR-swizzled layout。固定 input、thread group size、dispatch count、DXC flags、driver、GPU clock policy 與 simulation frame path。記錄 GPU timestamp、global memory transaction／effective bandwidth、shared-memory bank conflict（工具有提供時）、register count、groupshared bytes、occupancy、barrier stall、整體 p50／p95／p99 frame time。

所有 RTX 4060 實機 benchmark 必須使用 `bash scripts/build.sh debug` 建置的 instrumented Console executable，並從 Windows CMD 收集 stdout／stderr。Debug 仍使用 `-O3`；`-g`、`-DSILK_DEBUG=1` 與 CUI subsystem 只為 symbol、計時 macros 與 console output。主程式 timing sites 必須使用 `src/debug.h` 的 `SILK_DEBUG_*` macros；Release macros no-op。效能 run 不應設定 `SILK_D3D12_DEBUG=1`，除非另開一輪並標記為 validation，而非 benchmark。

QPC 指標必須命名為 host wall-time 並記錄 scope。renderer draw wall-time 包含 fence wait、driver overhead、Present 等呼叫成本，不能解讀成 GPU execution duration。現階段只有 clear／Present，因此只建立 bootstrap host-path baseline。Phase 2 加入 D3D12 timestamp query heap 後，才可用 PIX／GPU timestamp 拆分 GPU passes；query resolve／readback 應採 frame-context 非阻塞設計，避免同步 readback 改變被測工作負載。報告至少保存 adapter／driver、FL／SM、resolution、VSync、clock policy、warm-up、sample count 與完整 raw output。

若 D3D12 tooling 未暴露對應 bank-conflict counter，不可填入推測值或把缺少 counter 當成零 conflict；應記錄 unavailable，並以地址 pattern proof、target microbenchmark、GPU timestamp 及 shader disassembly 綜合判斷。只有逐 fixed-step simulation state 與 render regression 均通過，且總 frame time 確實下降時才採用。

## 19. 本次新增技術來源

1. **D3D12_SHADER_BYTECODE structure** — Microsoft Learn，頁面未標示個人作者。 https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ns-d3d12-d3d12_shader_bytecode
2. **ID3D12Device1::CreatePipelineLibrary method** — Microsoft Learn，頁面未標示個人作者。 https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12device1-createpipelinelibrary
3. **ID3D12PipelineLibrary::Serialize method** — Microsoft Learn，頁面未標示個人作者。 https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12pipelinelibrary-serialize
4. **D3D12_CACHED_PIPELINE_STATE structure** — Microsoft Learn，頁面未標示個人作者。 https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ns-d3d12-d3d12_cached_pipeline_state
5. **D3D12 Advanced Shader Delivery - State Object Database** — Microsoft DirectX-Specs，文件未標示個人作者。 https://microsoft.github.io/DirectX-Specs/d3d/StateObjectDatabase.html
6. **Prepare your game for Advanced Shader Delivery (ASD)** — Microsoft DirectX-Graphics-Samples README，未標示個人作者。 https://github.com/microsoft/DirectX-Graphics-Samples/blob/master/Samples/Desktop/D3D12AdvancedShaderDelivery/readme.md
7. **Advanced Shader Delivery: D3D Shader Cache Registration (D3DSCR) API** — Microsoft DirectX-Specs，文件未標示個人作者。 https://github.com/microsoft/DirectX-Specs/blob/master/d3d/ShaderCacheRegistrationAPI.md
8. **DirectX 12 Agility SDK Downloads** — Microsoft DirectX Developer Blog，官方頁未標示個人作者。 https://devblogs.microsoft.com/directx/directx12agility/
9. **CUDA GPU Compute Capability** — NVIDIA Developer，官方頁未標示個人作者。 https://developer.nvidia.com/cuda/gpus
10. **2.3. Writing SIMT Kernels** — NVIDIA CUDA Programming Guide，章節 2.3.4.2 Shared Memory Access Patterns。 https://docs.nvidia.com/cuda/cuda-programming-guide/02-basics/writing-cuda-kernels.html
11. **Writing mathematical expressions** — GitHub Docs，官方頁未標示個人作者。 https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/writing-mathematical-expressions
12. **Acquiring high-resolution time stamps** — Microsoft Learn，官方頁未標示個人作者。 https://learn.microsoft.com/en-us/windows/win32/sysinfo/acquiring-high-resolution-time-stamps
13. **QueryPerformanceCounter function** — Microsoft Learn，官方頁未標示個人作者。 https://learn.microsoft.com/en-us/windows/win32/api/profileapi/nf-profileapi-queryperformancecounter
14. **QueryPerformanceFrequency function** — Microsoft Learn，官方頁未標示個人作者。 https://learn.microsoft.com/en-us/windows/win32/api/profileapi/nf-profileapi-queryperformancefrequency


## 20. Target branch：native D3D12 bootstrap 實作狀態

### 20.1 本次新增檔案與責任

| 檔案 | 實作責任 | 目前界線 |
|---|---|---|
| `src/main.c` | Win32 class／window、message pump、resize event、render loop、錯誤 dialog；Release 使用 GUI `WinMain`，Debug 使用 Console `main` 並輸出 QPC metrics | 尚無 camera／mouse input／scene；計時只涵蓋 host wall-time |
| `src/debug.h`、`src/debug.c` | compile-time `SILK_DEBUG` timing macros、QPC counter/frequency、warm-up、sample windows、percentiles、console diagnostics | 不含 GPU timestamp query；Release macros no-op |
| `src/renderer.h` | Renderer C interface、resource owner 欄位、FL12_2／SM6.5 target constants；為 C consumer 設定 `COBJMACROS` 與 `WIDL_C_INLINE_WRAPPERS` | COM object lifetime 由 renderer module 管理 |
| `src/renderer.c` | NVIDIA hardware adapter selection、D3D12 device／feature query、Direct queue、fence、flip-discard swapchain、RTV、clear／Present、resize／shutdown；啟用 MinGW 的 aggregate-return COM inline wrappers | 尚無 scene resource、root signature、PSO、DRED、timestamp、shader |
| `src/geometry.h`、`src/geometry.c` | 20-row profile、12-row thigh arch、14-row torso sections；shape-preserving cubic Hermite sampler、trusted static-table binary-search path、leg cross-section helpers、thighSurface pre-pelvis base、standalone pelvicSurface primitive、halfPelvis angular／closure primitive | 尚未實作 thighSurface upper blend、legPoint、legSectionPoint、tights support 或 render mesh |
| `tests/geometry_curve_test.c` | 135 個 profile／leg／thigh／pelvicSurface／halfPelvis oracle checks，涵蓋插值、左右／前後截面、pelvis volumes、angular seam／closure、endpoint clamp 與 invalid-input cases | 尚未覆蓋完整 leg／tights surface、rise、physics、Picking 或 shader output |
| `scripts/build.sh` | 僅接受 MSYS2 UCRT64；檢查 gcc／make／objdump 與 x86_64-w64-mingw32 target；提供 release／debug／test／verify [release\|debug]／clean | DXC 尚未加入，因 HLSL 尚不存在 |
| `Makefile` | C11／O3 build、static GCC runtime、D3D12／DXGI link、dist package、獨立 `test` target、PE subsystem／runtime DLL import checks；Debug 加 `-g -DSILK_DEBUG=1 -mconsole`，Release 維持 `-mwindows` | package 目前只建立空的 shader／textures sibling folders |
| `.github/workflows/windows-ucrt.yml` | Windows UCRT64 CI 執行 profile oracle tests，並建置／驗證 Release GUI 與 instrumented Debug Console package，分開上傳 artifact | 不執行 executable；不提供 RTX 4060／FL12_2／SM6.5 實機驗證 |

### 20.2 Device 與 frame lifecycle

1. `CreateDXGIFactory2` 後 enumerate DXGI adapters；只接受 VendorId `0x10DE` 且非 software adapter。此版不回退 WARP。
2. `D3D12CreateDevice` 的 minimum feature level 設為數值 `0xc200`（D3D_FEATURE_LEVEL_12_2）；再用 `D3D12_FEATURE_FEATURE_LEVELS` 查核，並以 `D3D12_FEATURE_SHADER_MODEL` 要求 `0x65`（Shader Model 6.5）。這只代表程式採嚴格拒絕條件，不代表 RTX 4060 driver 已在實機通過。
3. 建立單一 Direct queue、每個 swapchain backbuffer 一個 command allocator、一個共用 graphics command list、單一 fence/event。
4. 建立 two-buffer `DXGI_SWAP_EFFECT_FLIP_DISCARD` swapchain、RTV descriptor heap 與 backbuffer references。
5. 每 frame 取得當前 backbuffer index，透過 `silk_renderer_wait_for_fence` 等待其 fence value，reset 對應 allocator／command list，執行 PRESENT → RENDER_TARGET → PRESENT transitions，clear，close，execute，Present，再 signal fence。等待前與 event 喚醒後都重新讀取 `GetCompletedValue`；`UINT64_MAX` 代表 device removal，且完成值未達目標時視為錯誤。這個 frame fence ring 是之後多 frame-in-flight 的初始基線；GPU timestamp 與多 queue 尚未加入。
6. Resize 前由 `silk_renderer_wait_idle` 在 Direct queue signal 新 fence value，並委派同一個 `silk_renderer_wait_for_fence` 完成等待；成功後才 release 所有 backbuffer references、呼叫 ResizeBuffers、重建 RTV。Shutdown 亦先等待 queue idle，再按 COM ownership 逆序 release。
7. D3D12 Debug Layer 預設不開；只有 `SILK_D3D12_DEBUG=1` 才要求 `D3D12GetDebugInterface`。Release 正常路徑不因 Debug Layer 增加 validation overhead。
8. 初始化成功後，selected adapter description 與 FL12_2／SM6.5 寫入 window title 及 `OutputDebugStringA`，方便實機確認實際使用的 adapter；本版尚未讀取 driver version。

### 20.3 已知未驗證風險與下一步

- Windows UCRT64 Release／Debug build、link、PE subsystem、runtime DLL import 與 package checks 已由 Actions run #794（ID `49735205864`，source commit `9c7ed84bf028702723dad2b50299d443eb4eebae`）通過。Release artifact ID `16969886921`（31,758 bytes；SHA-256 `bcdf2b11e8091be8200d2199d2e09ecc007e4772ae0f7a9f61cd8d296dad2420`）；Debug artifact ID `16970820228`（135,350 bytes；SHA-256 `f3a8194608d466a63eda49a6a55d64e3d1b3c8c2c92d649dc2fce63b53c614c9`）。這不等於在 CMD 或 RTX 4060 上啟動成功。
- 使用者於 2026-12-16 提供的 instrumented runtime log 已顯示 RTX 4060 Laptop GPU、Feature Level 12_2、Shader Model 6.5、frame loop samples 與 `process_exit_code=0`；此 log 足以通過該次執行的 adapter／feature-level／shader-model 啟動核驗。惟 log 未提供 executable path 與 launch shell，不能單獨證明 portable Release package 在 MSYS2 外啟動；也不涵蓋 scene、GPU timestamps、DRED 或視覺／數值驗收。
- 現在畫面只有 clear color；不存在任何可供視覺比對的模型或 material。package 的 `shader/`、`textures/` sibling directories 目前仍為空。
- 下一個實機工作仍須核實 Release package 離開 MSYS2 後的獨立啟動與 sibling asset path。程式面則繼續 Phase 1：由 profile oracle 擴展至 leg／tights surface fixtures，再處理 rise／stitch；不得把目前 profile math unit test 說成完整 geometry 或 visual pass。不得先複製 D3D11 renderer／shader 以製造看似完整的 tree。

### 20.4 Windows UCRT64 CI

`.github/workflows/windows-ucrt.yml` 是本分支持續整合入口。Push／pull_request 只在 workflow、`Makefile`、`scripts/build.sh`、`src/**` 等 build inputs 變更時觸發；branch-scoped concurrency group 取消過期 build。Runner 使用 `windows-latest`，透過 `msys2/setup-msys2@v2` 建立 UCRT64，安裝 GCC／binutils／make，並以 read-only `contents: read` permission 執行。

工作順序：

1. `bash -n scripts/build.sh`：檢查入口 shell syntax。
2. `bash scripts/build.sh test`：以 UCRT64 GCC 執行 HTML function-oracle C tests。
3. `bash scripts/build.sh release`：建置 Release GUI executable，保留 `-O3 -mwindows`。
4. `bash scripts/build.sh verify release`：確認 Windows GUI PE subsystem、import table 無 MinGW／MSYS2 runtime DLL，並檢查 executable 與 sibling `shader/`、`textures/`。
5. 分開上傳 Release artifact。
6. `bash scripts/build.sh debug`：建置 instrumented Debug Console executable；仍保留 `-O3`，增加 `-g -DSILK_DEBUG=1 -mconsole`。
7. `bash scripts/build.sh verify debug`：確認 Windows CUI subsystem、import table 及 package layout。
8. 分開上傳 Debug artifact，避免與 Release 混淆。

Debug compile-time `SILK_DEBUG` 只啟用 QPC／console diagnostics；它不會自動設定 runtime `SILK_D3D12_DEBUG=1`，也不會自動啟用 D3D12 Debug Layer。CI 不執行 GUI／Console executable，也沒有 RTX 4060 GPU；目前可驗證 CPU function-oracle tests、build／link 與 static packaging，但不能標記為 application runtime、GPU scene correctness 或 performance test 通過。

原 workflow 只建置 Release package；本次改為 Release／instrumented Debug 雙組態。Run #794（ID `49735205864`）所有步驟成功，包含 shell syntax、Release／Debug compile、D3D12／DXGI link、Windows GUI／CUI subsystem checks、DLL import checks 及兩個 artifact uploads。Artifact 分別為 Release `16969886921` 與 Debug `16970820228`。Run #793 曾在 Debug compile 因 `debug.h` 缺少 `struct SilkRenderer;` forward declaration 而失敗；補上 declaration 後，#794 的 `-Werror` 編譯全部通過。更早的 CI 曾發現並修正 Makefile／source 重複定義 `COBJMACROS`／`WIN32_LEAN_AND_MEAN`，以及 MinGW-w64 aggregate-return COM wrapper 未啟用問題。

新增 profile oracle 後，Run #795（ID `49737240174`，source commit `a68ce78edfb16f91bdedefe3d3d8d99e90b55738`）全部成功，profile test 輸出 `Geometry curve tests passed: 23 checks.`。加入 leg cross-section fixtures 後，Run #796（ID `49738917469`，Job `153222640727`，source commit `9e1718b07f088ed15b4f94b0d9bd575642ab9069`）全部成功，輸出 `Geometry curve tests passed: 57 checks.`；UCRT64 setup、shell syntax、Release build／verify/upload、Debug build／verify/upload 均通過。Release artifact `16972235265`，36,554 bytes，SHA-256 `a821d8ea48ede5cc65b8dddade30a41a94fe2113f3cab597342678a07ca1ce33`；Debug artifact `16971995908`，150,354 bytes，SHA-256 `afd35c37f8fd71052fac40ed9cc532ccfcba87d300362c70137c7f606eb457ae`。Log 有 MSYS2 setup 的環境 warning（其他程序提醒及 `.profile.pacnew`），但無 build/test failure；此 CI 證明 Windows UCRT64 CPU tests、compile／link／static package，不啟動程式，也不提供 GPU／scene 驗收。
Run #832（ID `49995053232`，source commit `c733bd12ce05fbcf40f081b2a77371fd1de767d6`）在 UCRT64 原始 job log 輸出 `Geometry curve tests passed: 112 checks.`；build script syntax、Release GUI build／verify／upload 與 Debug Console build／verify／upload 全部成功，PE GUI／CUI subsystem checks 通過且沒有 MinGW／MSYS2 runtime DLL imports。Release artifact `17088591734`（39,949 bytes，archive SHA-256 `bea79a06b8737f39fa668935fe477fed67efc48025eeade7ada4e14df52ddb3d`）；Debug artifact `17088212271`（162,298 bytes，archive SHA-256 `89e521d6b67016edda9d1e191b828cd52508f4fa6dc232e21695d085a8b7f525`）。CI 未執行 application，無 GPU／scene 驗收。
Run #833（ID `49997363272`，source commit `9e709a88a512cfc315d26a39ccdcd2b8adbb9111`，Job `154115114494`）在 UCRT64 原始 job log 輸出 `Geometry curve tests passed: 135 checks.`；build script syntax、Release GUI build／verify／upload 與 Debug Console build／verify／upload 全部成功，PE GUI／CUI subsystem checks 通過且沒有 MinGW／MSYS2 runtime DLL imports。Release artifact `17088114890`（40,778 bytes，SHA-256 `618e25361ded209174e68bbc72b5a0913935763ab440fd6388e4e37e0b50a695`）；Debug artifact `17089771699`（164,049 bytes，SHA-256 `145b3c32d5bc97091f9bb1b0c9d5ab1d63f2bebc28ca77feb33f1dd1f749ddcf`）。CI 未執行 application，無 GPU／scene 驗收。

### 20.5 D3D11 foundation reference audit（source comparison, not port approval）

The following findings were checked against `native-d3d11-foundation`; they are implementation evidence for planning, not approval to copy D3D11 code unchanged.

| Area | D3D11 source evidence | Difference from `silk.html` / D3D12 decision |
|---|---|---|
| CPU geometry workers | `src/jobs.c` (blob `b23d5142f75b37f03cb9349ccba1c23d6491a5ba`): bounded queue capacity 128, maximum 8 workers, default `dwNumberOfProcessors - 1` (minimum 1). `src/scene.c` (blob `eb917295123cfcec4144deeb1f724ef61cc5803b`) submits body and hosiery construction as separate jobs, waits, then constructs briefs/skirt and derived topology. | Useful only as a CPU startup-construction baseline. It does not establish runtime simulation speedup or justify copying a fixed 8-worker policy. D3D12 worker count and task partition must be profiled on target CPUs; mutable shared stitch/contact/normal writes need deterministic reduction or unique ownership. |
| Stitch rise patch | `src/stitch.c` (blob `2fc8075bfcf507ac28921512122477462bb9fccc`), `silk_stitch_begin_patch`: a node at/above `SILK_STITCH_PATCH_TOP` receives no weight but its adjacency is still traversed. | HTML rise traversal stops expansion when the node reaches the upper boundary (`tightsTop - .012)); the D3D11 traversal can reach nodes beyond the intended patch. D3D12 must preserve the HTML visited set, not merely set out-of-range weights to zero. |
| Skirt contact and cross-system order | `src/skirt.c` (blob `e3d211466bcd5d281a16df36bdf0623bc885780b`), `silk_skirt_update`: each skirt fixed step clears the contact hull and deposits at most five samples (`t=0,.25,.5,.75,1`) along the stocking origin→target segment. `src/main.c` (blob `12e9117b5b17590be171b3dfd515e3d198895bfe`) calls `silk_skirt_update` before `silk_renderer_draw`; the latter dispatches the stocking compute step in `src/renderer_draw.c` (blob `3ab1e7e20070ea147a755cfd6517dd7ebe4c8d1f`). | This reverses the HTML dependency for the frame: HTML performs stocking physics and deposits each moved node before skirt `drape.step`. Five segment samples are not equivalent to per-moved-node contact deposit. D3D12 must use one ordered per-substep graph: stocking update/collision → per-node contact max-deposit → skirt Verlet/PBD. |
| Picking | `src/renderer_pick.c` (blob `44161983c97499c1043ba29273bff18122065e39`) linearly scans CPU triangles; the hosiery scan intersects `SilkParticle.rest`, and chooses the triangle vertex with maximum barycentric weight as `particle_index`. Body/brief occlusion is separately tested. | HTML hit testing uses the current rendered surface and retains triangle, UV and barycentric anchor data. Rest-pose picking can diverge from the deformed surface and a single corner vertex is not the same anchor as the barycentric point. D3D12 should use a live-state GPU picking path or a CPU mirror/BVH from the exact current geometry, then preserve the full anchor; do not read back the full particle buffer each frame. |
| Strain descriptor | `shaders/stocking.hlsl` (blob `263a6ec8d2e3b36db36ba79459223d03f33a5c39`) computes `max(stretch_u, stretch_v)` for vertex elongation. | HTML `updateMeshStrain` for a regular patch combines tangent-frame area ratio, maximum axial ratio and load-weighted response; rise patches have a separate extension plus load-weight rule. D3D12 must match those descriptors before attempting any lower-cost approximation. |
| GPU correction ordering | `src/renderer_draw.c` dispatches two cloth ping-pong passes per simulation call; when face correction is eligible, it performs three face/projection iterations. `shaders/cloth_cs.hlsl` (blob `138374ebe6744909c11137b9564958a98b755b58`) explicitly makes inactive lanes reach group barriers. | This is a useful dispatch/barrier reference but remains D3D11-specific. D3D12 needs explicit resource-state/UAV ordering across dispatches and must preserve HTML face dependency order; group barriers alone cannot synchronize different thread groups. |
| Geometry finite differences | `src/geometry.c` (blob `b548c2be09fb42a6b8cc24e8f0ec27194512cc0d`), `silk_geometry_sample_tights_support`, uses `d=.002f` for both angular and height samples. | The HTML-derived plan specifies angular `.002` and vertical `.001`; retain separate step sizes and compare positions/normals before deciding whether any numerical approximation is equivalent. |
| Shader bytecode | Foundation's `.cso` is D3D11/DXBC output. | It is not D3D12 DXIL. Rebuild HLSL with build-time DXC targeting the required Shader Model; validate reflection and C/HLSL ABI before runtime load. |

The target branch remains a clear-only D3D12 bootstrap. None of these D3D11 source files or shader binaries were copied. The source-level findings above define regression risks and candidate reference algorithms; they do not establish visual equivalence, GPU performance or runtime correctness.



最新 Windows UCRT64 驗證：run 49732704029（source commit `744862cb08bf9134e2361e774c1ce970da47d0e7`）全步驟 success；job 153202384795 已完成，artifact 16969535113 已上傳。此 CI 驗證 compile／link 與 package，不會觸發實際 GPU fence wait，因此不能驗證 device-removal fault path 的 runtime 行為。

### 20.6 Fence completion diagnostics

`silk_renderer_wait_for_fence` 是 frame allocator reuse 與 queue-idle wait 共用的唯一 blocking wait path：

1. 先讀取 `ID3D12Fence::GetCompletedValue`；若已達目標直接返回，避免不必要的 Win32 wait。
2. 若回傳 `UINT64_MAX`，呼叫 `ID3D12Device::GetDeviceRemovedReason` 並輸出 adapter／stage／HRESULT 診斷；若 driver reason 本身回報成功，使用 `DXGI_ERROR_DEVICE_REMOVED` 保留 removal 狀態。
3. 未完成時呼叫 `SetEventOnCompletion` 並等待 auto-reset event。
4. event 喚醒後再次讀取 completed value；device-removal sentinel 或 completed value 仍低於 requested fence value 均視為失敗，不得把 event wake-up 本身當成 GPU work 已完成。
5. `silk_renderer_wait_idle` 只負責在 queue signal 新 fence value，之後委派給同一 wait helper；避免 per-frame wait 與 resize／shutdown idle wait 有不同的 completion semantics。

此變更只加強 fence wait 的完成確認與錯誤診斷；沒有變更 command submission order、fence monotonic sequence、兩個 backbuffer／allocator 的配對、Present interval 或 frame-in-flight 數量。這不取代 Phase 2 預定的 DRED breadcrumbs／page-fault diagnostics，也未在實際 device-removal 環境注入故障測試。

相關 Microsoft API 文件（Microsoft Learn；頁面未列個人作者）：

- [ID3D12Fence::GetCompletedValue method](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12fence-getcompletedvalue)：定義 fence completion value，並說明 device removed 時回傳 `UINT64_MAX`。
- [ID3D12Fence::SetEventOnCompletion method](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12fence-seteventoncompletion)：定義 fence 達到指定 value 時觸發 event 的 API。
- [ID3D12Device::GetDeviceRemovedReason method](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12device-getdeviceremovedreason)：取得 device removal reason；若 device 未移除則回傳 `S_OK`。

### 20.7 Instrumented Debug Console 與實機測試契約

所有實機測試，尤其效能測試，必須使用 `bash scripts/build.sh debug` 建置的 executable，並從 Windows CMD 啟動，將 stdout／stderr 保存為測試紀錄。不得以 CI compile time、CI runner、Release GUI 的無 console 執行或單看視窗 FPS 代替實機數據。

Debug build 仍使用 `-O3`，額外啟用 `-g`、`-DSILK_DEBUG=1` 及 Windows CUI subsystem；Release 使用同一個 `-O3` optimized code path，並保留 GUI subsystem。Debug 的 C timing sites 必須透過 `src/debug.h` 的 macros：

- `SILK_DEBUG_TIMER_BEGIN(name)`：記錄 QPC 起點。
- `SILK_DEBUG_TIMER_ELAPSED_MS(name)`：取得以 milliseconds 表示的 elapsed wall-time。
- `SILK_DEBUG_RECORD_FRAME(frame_ms, renderer_ms)`：收集每 frame host wall-time 統計。

Macros 只有 `SILK_DEBUG` 定義時才執行；Release 展開為 no-op，因此不會執行 QPC、排序或 console logging。現有 Debug 輸出包含 adapter、FL12_2／SM6.5、client resolution、renderer initialization wall-time，以及 120 warm-up frames 後每 600 samples 一組的 min／p50／p95／p99／mean／max。結束時會輸出未滿 600 samples 的 partial window。

QPC 是 Windows host-side interval clock；frequency 在初始化時查詢一次並 cache。`frame_loop_wall` 從 message pump 後開始，包含 resize（若發生）與 renderer draw；`renderer_draw_wall` 包含 fence wait、driver overhead、Present 等呼叫成本。它們是 elapsed wall-time，不等同 CPU active time，也不是 GPU execution time。當前 renderer 僅 clear／Present，沒有 timestamp query heap、scene 或 simulation，因此數值只能當作 bootstrap host-path baseline。

`SILK_DEBUG` 是 compile-time instrumentation；`SILK_D3D12_DEBUG=1` 是獨立 runtime validation-layer 開關。build.sh debug 不會自動啟用 D3D12 Debug Layer。正式效能測試不應開啟 validation layer；若要查 validation 問題，另開測試並將該輪與 perf run 分開。

Phase 2 加入 D3D12 timestamp query heap 後，才可輸出 GPU pass execution time。query resolve/readback 應使用 frame-context／non-blocking 設計，避免每 frame CPU wait 使 measurement 改變原本 GPU／CPU overlap。後續測量需記錄 adapter／driver、FL／SM、resolution、VSync／frame cap、clock policy、warm-up、sample count 與完整 raw output。

Microsoft 文件將 QPC 說明為 Windows native code 的高解析度 interval timer；其 frequency 在系統啟動時固定，並跨 processor 保持一致，適合查詢一次後重用。這些文件描述的是 host counter，不是 GPU timestamp API。



### 20.8 Phase 1 function oracle：profile interpolation

#### Canonical HTML source

本切片只依 canonical HTML blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec` 的 profile 程式：

- `silk.html#L39093-L39103`：20 筆 `profile` landmark，欄位順序為 height、half width、front、horizontal centre、back。
- `silk.html#L39104-L39120`：`curveSlopes()`。首尾 tangent 使用相鄰 secant；內點先計算相鄰 secant slopes，若兩側斜率乘積小於或等於零則 tangent 為零，否則使用 weighted harmonic mean。
- `silk.html#L39122-L39130`：`sampleCurve()`，定位相鄰 height interval，使用 cubic Hermite basis；輸入超出 profile height 範圍時由 clamp 退化到端點值。
- `silk.html#L39132-L39135`：`sampleProfile()`，提供 profile curve 欄位取樣 wrapper。

原始 JavaScript number 使用 double precision。native 此階段採 C `float`，所以驗收使用明確 tolerance，而不是要求 bitwise identity；目前固定測試只證明選定輸入／邊界值通過，尚非完整 landmark sweep 或 leg mesh regression。

#### Native implementation

`src/geometry.c` 保存相同 20 rows，並提供：

- `silk_geometry_sample_curve()`：對 row-major float table 作通用 curve sampling。呼叫端提供 row count、row stride、非-domain 欄索引及有限 query。
- `silk_geometry_sample_profile()`：以 `SilkGeometryProfileColumn` 選取 half width、front、horizontal centre 或 back。
- interior tangent 使用 HTML 相同 sign limiter 與 weighted harmonic mean；端點使用單側 secant；finite out-of-range query clamp 到端點。
- 輸入驗證拒絕 null table／output、少於兩列、無效 stride／column、row-offset size overflow、非有限 query／sample datum、重複或非遞增 domain。失敗回傳 0，若 output pointer 有效則先設為 0；成功回傳 1。

D3D11 foundation 的 `src/geometry.c` 亦有局部計算 Hermite tangent 的參考實作。它與 HTML 的數學形式可在 strictly increasing profile landmarks 上對照；此切片重新以 C11 建立 generic API，沒有複製其 source、header、scene code 或 D3D11 shader。D3D11 reference 不作為 HTML 行為的最終權威。

#### Tests and build integration

`tests/geometry_curve_test.c` 包含 23 checks：profile low/high clamp、exact landmark、四個 profile 欄位的 interpolated outputs、flat tangent、turning-point limiter，以及 null／invalid dimensions／column／domain／non-finite／overflow 輸入。執行方式：

```sh
bash scripts/build.sh test
```

`Makefile` 的獨立 `test` target 以 C11、`-O3 -Wall -Wextra -Werror` 編譯，並連結 `-lm`。UCRT64 workflow 先執行 test，再分別建置／驗證 Release GUI 與 instrumented Debug Console package。Run #795 已在實際 Windows UCRT64 runner 通過 23 checks、兩種 package build／verify 及 artifact upload。

本 profile sampler 尚未接入 body／leg／tights mesh。第二個獨立 slice 的 `legCenter`／`halfDepth`／`stanceHeight`／`adductorWidth` 已依 HTML 輸出建立 34 項 fixtures（見 §20.10），但仍沒有 `thighSurface()`／pelvis blend 或實際 3D render output。不可因 57 項 primitive checks 通過，就宣稱 HTML 的完整 geometry 已被還原。

原始碼定位：

- [Canonical profile and interpolation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L39093-L39135)
- [Target C sampler](https://github.com/einekuhmachtmuh/silk/tree/native-d3d12-rtx4060-dev/src)
- [Target profile tests](https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/tests/geometry_curve_test.c)
- [UCRT64 workflow run #795](https://github.com/einekuhmachtmuh/silk/actions/runs/49737240174)

### 20.9 RTX 4060 runtime log update

截至 2026-12-17，使用者已提供五份 instrumented Debug runtime logs；均記錄 adapter `NVIDIA GeForce RTX 4060 Laptop GPU`、`feature_level=12_2`、`shader_model=6_5` 與 `process_exit_code=0`。目前 renderer 仍只有 D3D12 clear／Present bootstrap，故 logs 證實的是各次執行成功建立指定 adapter/device 並完成目前 frame loop，不是任何 scene／simulation 的正確性或效能驗收。

最新紀錄是使用者於 commit `24977228a93f1b9defd28f70273b1f8afde27f49` 更新的 repository `tests/debug.log`（1440×895）：5 個完整 600-sample windows 加 1 個 245-sample partial window，共 3,245 samples。window mean（ms）：

- `frame_loop_wall`：6.060、6.058、6.059、6.059、6.033、5.926；依 sample count 對已四捨五入 mean 加權約 6.044151 ms。
- `renderer_draw_wall`：6.059、6.058、6.059、6.059、6.033、5.926；同法加權約 6.043966 ms。

Median 範圍 5.871–6.080 ms；p95 範圍 6.569–7.124 ms；p99 範圍 6.882–7.939 ms；max 範圍 8.448–18.485 ms。獨立初始化量測為 `renderer_init_wall_ms=379.645`，不屬於 frame samples。

前兩份不同 run 的 log 分別為 5,305 samples 與 1,902 samples；各執行批次不可合併成同一分佈，也不可只憑這些數字推論場景效能改善。更早 logs 亦只測 clear／Present。

`frame_loop_wall` scope 是 resize-if-any 加 renderer draw；`renderer_draw_wall` scope 包含可能的 fence wait、driver overhead 與 Present blocking。兩者均是 host QPC wall-time，並非 GPU execution time，而且逐筆統計並不完全相同。最新 `tests/debug.log` 也沒有 executable 完整路徑、建置來源或啟動 shell，因此 portable Release package 離開 MSYS2 的獨立啟動 provenance 仍待確認。

目前仍無 D3D12 timestamp query heap、PIX pass capture、DRED runtime evidence、GPU pass timing、visual／numerical scene regression 或完整場景 benchmark。使用者所提交的 `tests/debug.log` 是已提供的人工執行 log；本工作只使用 CI 驗證 source，不宣稱本代理在使用者 RTX 4060 主機上人工啟動過 Debug executable。
### 20.10 Phase 1 function oracle：leg cross-section primitives

#### Canonical HTML dataflow

本切片依 canonical HTML blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`：

- `silk.html#L39235-L39248`：12-row `thighArch`，每列依序為 height、medial gap、front rail、rear rail。
- `silk.html#L39249-L39256`：`archSlopes` 與 `adductorWidth(y,medial,c)`；依 `c>=0` 選 front rail，否則選 rear rail，之後使用 medial interpolation 與 quadratic extension。
- `silk.html#L39257-L39268`：`legCenter(y,side)`；profile sagittal centre、side-specific support、left knee bend correction 與 upper-height fade。
- `silk.html#L39269-L39272`：`halfDepth(y)`，為 profile front/back depth difference 的一半。
- `silk.html#L39220-L39223`：`stanceHeight(y,side)`，只有 left side 在指定 height range 有 vertical rest offset。
- `silk.html#L39273-L39303`：`thighSurface(u,v,side)` 讀取以上結果後，再套用 patella、quadriceps、tibial ridge、tendon、calf heads、hamstrings、popliteal 與 condyle fields。

#### Target C implementation

`src/geometry.c` 新增固定 12-row `silk_geometry_thigh_arch`，及以下 API：

- `silk_geometry_calculate_leg_center()`：輸出左右腿的 body-local X/Z centre；只接受 side=-1／+1。
- `silk_geometry_calculate_half_depth()`：由 canonical profile front/back 算 sagittal half-depth。
- `silk_geometry_calculate_stance_height()`：重現 left-only stance offset；right side 為零。
- `silk_geometry_calculate_adductor_width()`：依 azimuth cosine sign 選前／後 rail，保留 HTML 的 medial interpolation 與 quadratic extension；不額外 clamp medial。

`silk_geometry_sample_curve()` 仍保留通用輸入資料驗證（finite／strictly increasing domain／valid dimensions／column／pointer／size overflow）。本專案內 static profile／arch table 則走 `silk_geometry_sample_static_curve()`：使用 lower-bound binary interval lookup，接著由區間端點及相鄰 rows 計算與 HTML `curveSlopes()` 相同的兩個 local Hermite tangents。嚴格遞增 landmark 下，binary lower-bound 選到的 interval 與 HTML 的 `while (y > rows[i+1][0])` 相同；剛好位於 landmark 時取前一 interval 並令 `t=1`。這避免每次 geometry sample 重複掃描／驗證已固定的 static tables，但不改變插值 polynomial。

這一切片只實作 `thighSurface()` 的前置量，沒有把 patella／muscle fields、`halfPelvis()`、saddle blend、`legPoint()`、`legSectionPoint()`、`tightsSupport()` 或 mesh topology 一併搬入。D3D11 foundation 的對應 `src/geometry.c` 只用於對照公式；target C 是依 HTML 重新建立，沒有複製 D3D11 source。

#### Function-oracle tests and CI

`tests/geometry_curve_test.c` 現有 57 checks：原先 23 個 profile／generic curve checks，新增 34 個 leg-center、half-depth、stance-height、adductor-width、front/rear rail、clamp 與 invalid-input checks。數值以 JavaScript Number/double oracle 計算，再對 native float output 設定欄位專屬 tolerance；這些 fixtures 不表示所有高度／角度的連續 surface error 已被界定。

Run #796（Windows UCRT64）輸出 `Geometry curve tests passed: 57 checks.`，並通過 Release GUI 與 Debug Console package build／verify。

- [Canonical HTML leg helpers](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L39220-L39303)
- [Target geometry source](https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/src/geometry.c)
- [Target geometry API](https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/src/geometry.h)
- [Function-oracle tests](https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/tests/geometry_curve_test.c)
- [UCRT64 workflow run #796](https://github.com/einekuhmachtmuh/silk/actions/runs/49738917469)

### 20.11 Phase 1 function oracle：pre-pelvis thigh surface base

#### Canonical HTML source and active domain

Canonical HTML blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`：

- `silk.html#L39273-L39279`：`thighSurface(u,v,side)` 的參數化；`y=v*torsoHeight`、`a=(u-.5)*TAU`、`s=sin(a)`、`c=cos(a)`、`medial=-s*side`，並讀取 profile half-width、half-depth、leg centre。
- `silk.html#L39280-L39303`：patella cap facet、三項 recess、quadriceps、tibial ridge、upper-thigh plane、tendon、兩個 calf-head fields、hamstrings、popliteal、calf 與 condyle；組成基礎 position。
- `silk.html#L39304-L39351`：之後還有 `halfPelvis()` blend、medial saddle join、upper volume／apron／underturn、adductor-to-pelvis correction 與 groin recess。

本切片只實作 HTML 的 pre-pelvis base output。高度限制為 `0 <= height <= 2.48`：HTML 的 medial adductor／halfPelvis correction 從 `y>2.48` 開始；half-pelvis blend 從 `y>2.86` 開始；groin recess 從 `y>2.96` 開始。因此在此閉區間，後續三個分支都不作用，base API 的輸出才與完整 HTML `thighSurface` 相同。對 `height>2.48` 回傳失敗而不回傳未套用 pelvis／adductor 變形的近似點，是為了避免 API 使用者誤把不完整資料當成完整 thigh surface。參數 `u` 限定在 `[0,1]`；side 只接受 -1／+1。

#### Native C implementation

`src/geometry.h` 新增 `SilkGeometryPoint` 與 `silk_geometry_calculate_thigh_surface_base()`。`src/geometry.c` 重用已 fixture-tested 的 profile、leg centre、half-depth、stance height 及 Gaussian／smoothstep helper，計算 HTML base section 的 X/Y/Z。左右膝關節中心分別使用 HTML 的 y=1.59／1.63；其餘 displacement 權重與順序依 HTML 公式重建。輸出在成功前先計算於 locals，無效輸入或非有限結果回傳 0，並將有效 output pointer 的欄位歸零。

此處未複製 D3D11 foundation 的函式實作；只比對其對應公式是否與 HTML 一致。C 使用 float／libm，HTML JavaScript Number 使用 double，故用固定 tolerance 驗收而非宣稱 bitwise identity。

#### Function-oracle tests and CI

`tests/geometry_curve_test.c` 新增 20 個代表性點位，涵蓋左右腿的前／後／內／外截面、膝、calf、upper thigh、u seam 與 height=2.48 上界；另新增 7 個 side、NaN／Infinity、u／height 範圍、null output 與失敗時 output reset checks。這些點位涵蓋各個主要 displacement fields 的代表區域，但不構成全域連續 surface error bound。

Windows UCRT64 Run #797（ID `49741113291`，source commit `41c11c52744122b36b8171cef0f6c0d5226e1bb5`）成功；原始 job log 明確輸出：

```text
Geometry curve tests passed: 84 checks.
```

同一 job 完成 build script syntax、Release GUI package build／verify／upload，以及 instrumented Debug Console package build／verify／upload。PE subsystem GUI／CUI checks 通過，未發現 MinGW／MSYS2 runtime DLL imports。Artifacts：Release ID `16973025739`（38,571 bytes，archive SHA-256 `76861eb0ef25c085b9964269f3a96f1df01ddbe1b2a0f6ad97cba1c136a7319e`）；Debug ID `16971948336`（157,098 bytes，archive SHA-256 `eac9441f72de9279748bb0d91738bafe17c68cba1a9c7abe9cbe69a7efd0ff71`）。MSYS2 setup 仍有 terminate-other-programs 與 `.profile.pacnew` warnings，但 job 全部成功。CI 沒有啟動 executable、沒有 GPU／scene test，也不等於 MSYS2 外 portability 的實機驗證。

- [Canonical HTML thighSurface](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L39273-L39351)
- [Target geometry source](https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/src/geometry.c)
- [Target geometry API](https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/src/geometry.h)
- [Function-oracle tests](https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/tests/geometry_curve_test.c)
- [UCRT64 workflow run #797](https://github.com/einekuhmachtmuh/silk/actions/runs/49741113291)

本 section 只關閉 thighSurface pre-pelvis base slice；standalone `pelvicSurface` primitive 另見 §20.12，`halfPelvis` angular branch／closure 已於 §20.13 完成。thighSurface 上段 blend、完整 legPoint／legSectionPoint、tights support 與 mesh 尚待實作。

### 20.12 Phase 1 function oracle：pelvicSurface primitive

#### Canonical HTML source and dependencies

Canonical HTML blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`：

- `silk.html#L39150-L39165`：14-row `torsoSections`，列依序為 height、width、front、back；最後一列使用 `torsoMeshTop`。
- `silk.html#L39166-L39174`：`torsoSlopes`／`torsoSection(y)`，width、front、back 三欄各自使用同一 shape-preserving cubic Hermite 規則及 endpoint clamp。
- `silk.html#L39175-L39178`：`glutealFold(ax)`。
- `silk.html#L39179-L39200`：`pelvicSurface(y,sn,cs,section)`；以截面 width/front/back 建立 x、middle、depth，再使用 anterior/posterior weights、shaped fade、seat／cheek、groove、sacrum、backArc、belly 與 iliac fields。

`pelvicSurface` 的 front／rear field 不對稱：groove、sacrum、cheek 乘 posterior weight；belly、iliac 乘 anterior weight。不能把它化約為固定橢圓或只用 normal map 模擬。此函式回傳的 y 是傳入 y；只有 torso section 欄位在 2.86–4.395 landmarks 範圍外 clamp。下一層 `halfPelvis` 在 L39207-L39218 才作 angle branch 與 sagittal closure，本 slice 不包含該分支。

#### Native C implementation

`src/geometry.c` 新增固定 14-row `silk_geometry_torso_sections`，重用既有 `silk_geometry_sample_static_curve()`、`silk_geometry_smoothstep()` 與 `silk_geometry_gaussian_weight()`，並新增 `silk_geometry_calculate_pelvic_surface(height,sine,cosine,point)`。

API 將 HTML 的 `sn`／`cs` 明確命名為 `sine`／`cosine`。高度必須 finite；兩個 trig components 必須 finite 且落在 [-1,1]，這是 HTML callers 以 `Math.sin`／`Math.cos` 提供的輸入前提。沒有額外要求浮點 `sine²+cosine²` 精確等於 1，以容許 float representation。torso curves 按 HTML 規則 endpoint clamp；返回 y 保留輸入高度。無效輸入回傳 0，若 output pointer 有效則先歸零。

此實作按 HTML 原式保留前後權重與每一項 Gaussian displacement；沒有從 D3D11 foundation 複製程式碼。C 以 float／libm 計算、HTML JavaScript Number 是 double，因此 oracle 以 3e-5 coordinate tolerance 比對，不宣稱 bitwise identity。

#### Function-oracle tests and CI

`tests/geometry_curve_test.c` 新增 22 個 double-precision oracle point fixtures，涵蓋 posterior／anterior centre、左右 lateral、oblique、seat／cheek、sacrum、iliac、belly、lumbar 及表格端點／clamp；另有 6 個 non-finite、trig range、null-output 與 output-reset checks。這些代表點位能驗證主要分量及邊界，但不是連續曲面的全域誤差界。

Windows UCRT64 Run #832（ID `49995053232`，source commit `c733bd12ce05fbcf40f081b2a77371fd1de767d6`）成功，raw job log 明確輸出：

```text
Geometry curve tests passed: 112 checks.
```

同一 job 通過 build-script syntax、Release GUI package build／verify／upload、instrumented Debug Console package build／verify／upload；PE GUI／CUI subsystem checks 通過，沒有 MinGW／MSYS2 runtime DLL imports。

- Release artifact：`17088591734`，39,949 bytes，archive SHA-256 `bea79a06b8737f39fa668935fe477fed67efc48025eeade7ada4e14df52ddb3d`。
- Debug artifact：`17088212271`，162,298 bytes，archive SHA-256 `89e521d6b67016edda9d1e191b828cd52508f4fa6dc232e21695d085a8b7f525`。

CI 沒有啟動 application；不代表 `tests/debug.log` 是這次 CI 執行產生，也不提供 renderer scene、GPU pass 或視覺 regression 驗收。

- [Canonical torsoSections／pelvicSurface／halfPelvis](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L39150-L39218)
- [Target geometry implementation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/src/geometry.c)
- [Target geometry API](https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/src/geometry.h)
- [Function-oracle tests](https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/tests/geometry_curve_test.c)
- [UCRT64 workflow run #832](https://github.com/einekuhmachtmuh/silk/actions/runs/49995053232)

本 slice 只完成 `pelvicSurface` primitive；後續 `halfPelvis` angular branch／closure 已於 §20.13 另行完成。`thighSurface` upper blend、saddle、adductor merge、groin recess 與完整 pelvis／leg mesh 仍未完成。


### 20.13 Phase 1 function oracle：halfPelvis angular branch／closure

#### Canonical HTML source and branch semantics

Canonical HTML blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`：

- `silk.html#L39207-L39218`：`halfPelvis(y,side,s,c)` 先取得 `torsoSection(y)`，並以 `theta = atan2(c,side*s)` 判斷角度分支。
- 若 `abs(theta) <= 0.75*pi + 1e-8`，則 `phi = theta*2/3`，將方向映射成 `(side*cos(phi),sin(phi))`，交由 `pelvicSurface(y,...)` 計算。
- 超出 angular sector 時，分別取 `pelvicSurface(y,0,-1)` 與 `pelvicSurface(y,0,1)` 的 z，再以 `clamp(0.5+c/sqrt(2),0,1)` 插值，輸出 x=0、原始 y 與閉合 z。

這不是單純把兩條腿的 x 座標鏡射。它把每條腿的外部角度域映射到 pelvis 的共同表面，並以 sagittal closure 封住 angular cut；若略過 closure，左右 pelvis chart 會留下缺口或錯誤重疊。`side` 必須為 -1／+1；height、sine、cosine 必須 finite，兩個 trig components 各自位於 [-1,1]。和 `pelvicSurface` 相同，API 不要求 float components 的平方和精確等於 1，以容許 native float representation。

#### Native C implementation

`src/geometry.h` 宣告 `silk_geometry_calculate_half_pelvis(height,side,sine,cosine,point)`。函式先驗證輸入並把有效 output pointer 歸零。角度計算與 seam comparison 使用 double `atan2`，明確保留 HTML 的 `1e-8` allowance；主 angular branch 也以 double 計算 `phi`，最後把方向 components 轉成 float 並重用已驗證的 `silk_geometry_calculate_pelvic_surface()`。closure branch 直接取 posterior／anterior endpoints，使用 double interpolation，輸出 x=0、y=height。這樣避免用 float PI 常數或 float `atan2f` 改變 seam 分支判斷；結果座標仍受 native float／libm 與 HTML Number/double 的精度差影響。

失敗條件包括 null output、side 不合法、非有限輸入、trig component 超出 [-1,1]，或底層 pelvic surface 計算失敗；若 output pointer 有效，失敗結果維持全零。Torso profile 欄位 endpoint clamp 沿用 §20.12 的既有實作，輸出 y 則保留呼叫端傳入值。

#### Function-oracle tests and CI

`tests/geometry_curve_test.c` 增加 16 個 double-precision HTML-oracle position fixtures，涵蓋左右兩側的 anterior／posterior oblique、正／負 angular seam、closure arc 正負角、sagittal midpoint，以及 torso table lower／upper endpoint clamp；另新增 7 個 side、NaN／Infinity、trig range、null-output 與 output-reset checks。native float 輸出以 3e-5 coordinate tolerance 比對。這些 fixtures 驗證代表性分支及端點，不構成整個 pelvis／thigh continuous surface 的全域誤差界。

Windows UCRT64 Run #833（ID `49997363272`，source commit `9e709a88a512cfc315d26a39ccdcd2b8adbb9111`，Job `154115114494`）成功；raw job log 明確輸出：

```text
Geometry curve tests passed: 135 checks.
```

同一 job 通過 `bash -n scripts/build.sh`、UCRT64 tests、Release GUI package build／verify／upload，以及 instrumented Debug Console package build／verify／upload。PE GUI／CUI subsystem checks 通過，沒有 MinGW／MSYS2 runtime DLL imports。

- Run：https://github.com/einekuhmachtmuh/silk/actions/runs/49997363272
- Release artifact：`17088114890`，40,778 bytes，SHA-256 `618e25361ded209174e68bbc72b5a0913935763ab440fd6388e4e37e0b50a695`。
- Debug artifact：`17089771699`，164,049 bytes，SHA-256 `145b3c32d5bc97091f9bb1b0c9d5ab1d63f2bebc28ca77feb33f1dd1f749ddcf`。

CI 沒有啟動 application、沒有產生 `tests/debug.log`，亦不提供 D3D12 scene／shader／GPU visual regression 驗收。此工作單元沒有在 RTX 4060 實機或本地 Windows UCRT64 環境人工 launch／compile。

- [Canonical HTML halfPelvis](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html#L39207-L39218)
- [Target geometry implementation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/src/geometry.c)
- [Target geometry API](https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/src/geometry.h)
- [Function-oracle tests](https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/tests/geometry_curve_test.c)

本 slice 只關閉 `halfPelvis` primitive；完整 `thighSurface` upper blend、saddle、adductor merge、groin recess、`legPoint`／`legSectionPoint`、tights support／mesh 與 scene rendering 仍待實作。
