# TIGHTS Shader 與真實材料／光學的逐函式對照

- 日期：2026-12-22
- 適用 branch：`native-d3d11-dev`
- 文件性質：研究／source audit；**不包含實作建議的直接落地、程式碼或 shader 修改**。
- 研究基準：`tests/test_tightsReflex_release1.png`（blob `0c52b389b97fb023e9a288fb91c1e781e8f32c80`）；release1 問題修正前的 native shader snapshot 為 commit `cfbb1c69d002025557cc187a932388e21e631a7e`，其後的 coverage 修正為 `f35eceb647c5f053bc6d37066c3170bb7dce9a09`。纖維／microstructure 曾在 `29f8a039ca8288391bc1c2b9d56ba0531e2d91a8` 加回，之後在 `f35eceb` 因 release2 patch-shaped alpha 問題而一併移除。
- 重要區分：本文分析的是 release1 前後的舊 native CPU/HLSL 實際路徑；目前 branch 的 `shaders/hosiery.hlsl` 已經過後續重構，不可把本文的 historical formula 當作 current shader contract。

## 1. 結論摘要

### 1.1 為什麼看起來像「貼在表面上的纖維裝飾」

這個觀察與舊程式的模型層級相符。舊 shader 並沒有建立或追蹤單根 filament 的三維位置、截面、曲率、扭轉、接觸、遮蔽或內部散射；它是在 hosiery surface 的 UV 上計算週期函數，再把結果加到 surface pixel color。也就是說，畫面上的 filament／knit signal 是 **surface-space procedural shading**，不是可辨識的真實 filament geometry。

舊版甚至將 knit、filament、slub、wale 以小振幅直接疊加至已照明的表面顏色，並另有 rib harmonic；這會形成可見的表面紋理／裝飾感，但不會自動形成「纖維束在紗線內部、被鄰近纖維遮蔽、沿紗線截面改變方向並共同散射」的體積外觀。

因此「纖維已畫出但難辨認」不能只歸因於 contrast 太低。更根本的差別是模型沒有描述纖維束的幾何與多重散射。即使提高振幅，也可能只把表面裝飾畫得更明顯，並不會讓它更像真實絲襪纖維。

### 1.2 此專案中至少有五個不同尺度

1. **Fiber／filament scale**：單絲截面、折射率、雙折射、表面反射、透射、吸收與單絲間遮蔽。
2. **Yarn scale**：多根 filament 的集合、紗線截面、捻度／包覆、纖維排列、毛羽與 yarn-level scattering。
3. **Stitch／loop scale**：course／wale、loop legs／heads、線圈交疊、孔隙、接觸與摩擦。
4. **Fabric／garment scale**：穿著伸長、曲率、局部面密度、皺褶、皮膚接觸與透射。
5. **Pixel／view scale**：相機投影、footprint、遮蔽、BRDF／BSDF、alpha compositing 與 mip／filtering。

舊 shader 將多個尺度壓縮成同一組 UV periodic channels 和單層 surface color／alpha。這是即時近似，不是分層的物理模型。

### 1.3 對 release1 圖片的觀察邊界

圖中可見密集且近似週期性的 knit-like pattern，並有大尺度亮度變化；它可證明畫面中存在規律紋理，不能單獨證明那些細線是實際 filament，也不能分辨其來源是 UV pattern、normal／tangent、specular、transparent blending、shadow 或 lighting。圖片是 legacy reference，不是實物材料的 ground truth。

## 2. Source provenance 與執行資料流

### 2.1 被分析的歷史版本

- Release1 pre-fix shader：`cfbb1c69d002025557cc187a932388e21e631a7e:shaders/hosiery.hlsl`。
- 加回低振幅 microstructure 的版本：`29f8a039ca8288391bc1c2b9d56ba0531e2d91a8`。
- 移除 stretch-retention alpha、knit／filament／slub／wale／rib 舊 channels 的修正：`f35eceb647c5f053bc6d37066c3170bb7dce9a09`。
- 原始 HTML source：`silk.html` 的 `knitDetail`、`stockingShader`、`createLeg`、`physics` 等區段；函式與行號索引見 `docs/SILK_REF.md`。

這個時間序列很重要：release1 的高頻規則明暗問題、release2 的 patch-shaped transparency、之後 microstructure 再引入與移除，是不同問題。不能將不同 commit 的函式混成一個「當時 shader」。

### 2.2 CPU geometry：`silk_geometry_build_stocking_mesh`

位置：`src/geometry.c` 約 lines 6140–6690。

1. 依 `SILK_GEOMETRY_LEG_GRID_COLUMNS/ROWS` 建立左右 leg charts，對每個 normalized `u,v` 呼叫 `silk_geometry_sample_tights_course`，取得 course height／theta 等資料。
2. 一般腿段透過 `silk_geometry_sample_leg_point` 由 body profiles／arch offsets 取得位置；上方 saddle／rise 區透過 `silk_geometry_sample_tights_support` 與 rise station／bridge 建立支撐幾何。
3. 每個 vertex 保存 `rest_positions`、`uvs`、`rest_normals`、`rest_wale`、current `positions/normals`、`stretch` 及 triangle indices。
4. `u) 是周向 chart coordinate，`v) 是腿長／course chart coordinate；兩者都是 normalized chart coordinates，不是公尺或紗線弧長。
5. `rest_wale` 由上下相鄰 row 的 rest-position 差向量正規化而來；它是方向資料，不是實際 wale spacing 或 course spacing。
6. Rise bridge 會重新配置位置與 UV，使跨 chart 的表面連續；它不會生成實際 yarn strand 或 loop tube。

**物理意義與限制：**這個函式建立的是 garment surface mesh。它有 leg curvature、saddle support、rise topology、UV 與 rest wale orientation，足以承載 surface-level shading；但每個 quad 不是一個 knit stitch，每條 grid edge 也不是一根 yarn。把 `u/v) 乘 242/660 不會自動得到實際線圈數。

### 2.3 CPU stocking solver：拖曳與變形

主要函式位於 `src/stocking.c`：

| 函式 | 程式實際責任 | 可對應的物理概念 | 不可等同之處 |
|---|---|---|---|
| `silk_stocking_build_leg_patch_internal` | 由 pick／barycentric hit 建立局部節點、neighbor、weights 與 contact face 資料 | 局部載荷作用區 | patch weight 不是實際壓力分布 |
| `silk_stocking_build_rise_patch_internal` | 建立跨左右 chart 的 rise patch、stitch copies 與 neighbors | 針織接合／拓撲連續性 | chart copies 不是多條實際 yarn |
| `silk_stocking_begin_drag_with_transform` | 設定拖曳 owner、anchor 與 body-local state | 外部 kinematic constraint | 滑鼠位移不是已知力或應力 |
| `silk_stocking_update_drag_target` | 更新拖曳 target | 位移控制邊界條件 | target displacement 不等於 fabric strain |
| `silk_stocking_step_cpu_reference` | fixed 1/90 s step；held/release spring、coupling、damping；呼叫 leg/rise patch solver、碰撞與 contact deposit；release settling | 彈性回復、阻尼、接觸的簡化動態 | HTML-derived patch spring 不是經實物量測的 knit constitutive law |
| `silk_stocking_step_leg_patch` | 更新 ordinary leg patch nodes 的 displacement／velocity，並套用 radial／face collision correction | 局部面內變形、慣性與碰撞近似 | 沒有完整 wale/course/shear stress tensor 或 yarn-level contact |
| `silk_stocking_step_rise_patch` | 更新 rise patch 與跨 chart copies | rise seam 的連續性 | 不是顯式 loop-by-loop 力學 |
| `silk_stocking_update_leg_strain` | 以 rest/current tangent frame 的面積比、軸向長度比與 anchor load 組合 scalar extension | 局部幾何伸長的 proxy | 不是工程應變張量、Cauchy stress 或孔隙率 |
| `silk_stocking_update_rise_strain` | 以 neighbor edge length ratio 與 load proxy 產生 rise stretch | 局部邊長延伸 proxy | 不是材料試驗所得 strain |
| `silk_stocking_update_derived_data` | 在 fixed substeps 後重建 normals、bounds、stretch 等 derived data，並同步 chart seam | 更新表面幾何／著色所需資料 | derived normal 不是纖維微表面 normal |

歷史 solver 的主要常數包括 fixed elastic 0.65、held spring 760、release spring 180+100×elastic、coupling 70／110、held damping 34，以及不同 release damping 分支。這些值是 legacy model-space dynamics。沒有 SI mass、yarn length per area、material tensile curves、shear/bending data、friction test 或 rate-dependent cyclic measurements，故不能把它們稱為 nylon／elastane 的實際材料常數。

**特別注意：**`stretch` 是 solver-derived scalar。它混合局部 area ratio、axial ratio、anchor displacement/load weighting；在舊 shader 中曾被當作 transparency retention、stretched knit 與 color tint 的輸入。它不是 biaxial strain、stress、course/wale spacing 或 pore-area ratio。

### 2.4 CPU→GPU：`silk_renderer_update_one_stocking_mesh`

位置：`src/renderer.c` 約 lines 3055–3150。

- 驗證 current `positions/normals`、`rest_positions`、`rest_wale`、UV 與 stretch 都是 finite。
- 分別 Map dynamic position/normal vertex buffer 與 HOSIERY attribute buffer。
- POSITION/NORMAL 寫入第一個 stream；UV、rest_wale、rest_position、stretch 寫入第二個 stream。
- `silk_renderer_update_stocking_meshes` 更新左右腿並增加 geometry version；version 改變會使 yarn shadow target 需要重新計算。

這個 upload path 沒有傳送 fiber count、fiber diameter、yarn cross-section、filament directions、fiber normal distribution、per-filament albedo 或 volume density。PS 收到的是 surface vertex attributes。

### 2.5 Renderer pass：透明 hosiery 與 yarn shadow

主要函式：

- `silk_renderer_create_hosiery_pipeline)：載入 hosiery VS/PS CSO，建立 input layout、constant buffer、rasterizer、blend、depth state、sampler/SRV bindings。
- `silk_renderer_draw_stocking_leg)：按 far-to-near leg predicate 畫兩腿；每腿先 back-face pass（Cull Front）再 front-face pass（Cull Back），alpha blend，LESS_EQUAL depth test，depth write disabled。
- `silk_renderer_update_yarn_shadow)：以目前 deformed stocking geometry 為 caster，更新每腿獨立 yarn-shadow target。
- `silk_renderer_build_yarn_shadow_matrices)：以 body-local light direction 建立 orthographic shadow projection；focus=(0,2.05,0)、bounds ±2.20、near=0.25、far=9、eye offset 5。
- `silk_renderer_update_edge_shadow)：將 skirt-owned 192-bin edge profile 更新至 192×1 texture，供 hosiery／skin hem-light 使用。

透明雙面繪製能讓薄片兩側可見，但不是 volume rendering；先後繪製兩個 face pass 也不等於對每根 filament 做排序。Alpha blending 是單層 surface coverage 的合成近似，不是完整的 wavelength-dependent transmission／multiple scattering solution。

## 3. 貼圖與 texture resource inventory

**HOSIERY 主 shader 沒有載入任何外部 hosiery bitmap texture。** 舊 `shaders/hosiery.hlsl` 的 `Texture2D` 只有 `edgeShadowTexture : register(t0)`。紋理細節主要由 HLSL 公式即時計算。

| 名稱／資源 | 尺寸／格式 | 建立／來源 | 實際用途 | 是否褲襪纖維貼圖 |
|---|---|---|---|---|
| `textures/skin_photo.png` | 256×512，RGBA8；WIC load，runtime mip chain | repository image | leg skin photo/color input，供 `skin.hlsl` | 否 |
| `textures/skin_dermis.jpg` | 768×768，RGBA8；WIC load，runtime mip chain | repository image | dermis/broad skin field；影響 skin albedo、blood/pigment/follicle/roughness | 否 |
| `textures/skin_grain.png` | 192×192，RGBA8；WIC load，runtime mip chain | repository image | skin grain／micro-normal input | 否 |
| `edgeShadowTexture`／`edge_shadow_texture` | 192×1 RGBA8 | `silk_skirt` 的 192-bin edge profile；renderer 建立 SRV | 以周向角度取樣裙擺 edge／hem profile，供 hosiery 與 skin hem-light approximation | 否 |
| 每腿 `hosiery_shadow_coverage` target | 1024×1024 RGBA8，獨立 RTV/SRV | renderer 動態建立；`hosiery_shadow.hlsl` caster pass 寫入 | R channel 保存 intact-yarn coverage proxy；G channel 為 0（no-fray path） | 否；不是彩色纖維貼圖 |
| 每腿 `hosiery_shadow_depth` target | 1024×1024 R32_TYPELESS depth resource，DSV + R32_FLOAT SRV | renderer 動態建立 | 光源方向下 deformed hosiery geometry 的深度；skin receiver 用來估算 yarn shadow | 否 |
| `textures/*` hosiery pattern map | 不存在 | — | HOSIERY 主 PS 沒有此類 bitmap SRV | — |

### 3.1 Skin maps 的使用者

`shaders/skin.hlsl` 綁定：

- `photo_texture : t0`：照片色彩／skin photo input。
- `dermis_texture : t1`：較大尺度 dermis field，取樣多個通道影響血色、色素、follicle proxy 與 roughness。
- `grain_texture : t2`：grain sample 影響 skin micro-normal／color。
- `edge_shadow_texture : t3`：與 hosiery 共用的 192×1 hem edge profile。
- `yarn_depth_texture : t4`：每腿 1024² shadow depth。
- `yarn_coverage_texture : t5`：每腿 1024² coverage。

這些 maps 是皮膚材質或皮膚接收 hosiery shadow 的資源，不可把它們誤稱為 hosiery 的 fiber albedo／normal／roughness textures。

### 3.2 Yarn shadow 的物理意義與限制

`shaders/hosiery_shadow.hlsl` 的 VS 傳遞 current position 與 stretch；PS 將 `1/(1+2.65×clamp(stretch,0,5))` 寫入 coverage R channel，G/fray 固定 0。這個 R 值在 shader 註解中是 intact-yarn coverage proxy；它不是量測的實際 yarn volume fraction，也不是 shadow opacity 的物理解。

Skin receiver `silk_skin_yarn_shadow` 將 body-local position 乘 light matrix，使用 depth map，依 depth gap 計算 3×3 weighted PCF；`silk_skin_shadow_tap` 讀 coverage 的 R/G channel，再乘 contact／bias smoothstep。這是在皮膚上投射紗線結構陰影的近似。它不會反向產生 HOSIERY surface 上可見的單絲幾何，也不會取代 fiber-level scattering。

## 4. 舊 HLSL：逐函式物理對照

以下函式描述 release1 pre-fix historical snapshot，而非目前 branch 的最終 HLSL。

### 4.1 `hosiery_vs_main`

**程式行為：**將 current position 乘 MVP；傳遞 current normal、UV、rest wale、stretch；由 rest position 建立 rise chart：

- `blend = smoothstep(2.96,3.15,rest.y) × (1-smoothstep(0.13,0.31,abs(rest.x))))
- `riseChart.xy = (0.5+0.43×rest.x, 0.84+0.13×atan2(rest.z+0.055,3.65-rest.y)))

**物理對應：**rise 區域的 chart blending／UV parameterization，讓上部 garment region 有另一組 pattern coordinate。

**優點：**把普通腿部 chart 與 rise chart 分開管理，避免直接以單一 UV chart 強迫跨越不同拓撲區域。

**缺點：**blend 由 rest position 的人工區間決定，不是由實際 stitch topology、loop path 或變形後 material coordinates 推導。若 blend 在表面上空間變化，pattern phase／frequency 可能改變；它不保證 yarn path 跨 chart 的位置、切線與弧長連續。輸出 `riseChart` 仍是 2D coordinates，不是 yarn graph。

### 4.2 `silkBand`

歷史公式：`B(q)=cos(2πq) exp(-3.2 fwidth(q)^2)`。

**物理對應：**週期訊號加 screen-space anti-aliasing attenuation。

**優點：**當頻率在 pixel footprint 內無法解析時，降低週期訊號的 aliasing／閃爍。

**缺點：**cosine harmonic 不表示 loop cross-section 或纖維散射；`fwidth` 是 screen-space derivative，不是 yarn diameter、loop spacing 或固定世界尺度。相位輸入的變化只影響一個表面顏色訊號，沒有對應真實紗線遮蔽、透射或微表面法線。若同一 global resolve gate 乘上多個不同方向的 channel，單一軸的 minification 可能不合理地抑制其他軸的可解析細節。

### 4.3 `silkHash` 與 `silkNoise`

**程式行為：**以 `frac`、dot-product hash 與 smooth interpolation 建立 deterministic 2D value noise；`silkKnitDetail` 將其取樣於 `(u×47,v×1160)`，再乘 `exp(-fwidth(v)×410)`。

**物理對應：**試圖模擬紗線粗細／表面不規則（slub-like variation）的低成本隨機場。

**優點：**不依賴 bitmap，結果可重現；比固定單頻正弦更不容易形成單一明顯長週期。

**缺點：**noise 沒有和 yarn path、filament packing、twist、纖維長度、材料截面或製造變異建立統計對應；它只是 UV 上的標量場。乘上 `exp(-fwidth(v)×410)` 只按垂直螢幕 footprint 衰減，不能保證符合 2D anisotropic filtering。若把 noise 加進 surface albedo，畫面只會得到染色顆粒，不會得到纖維體積散射。

### 4.4 `silkKnitDetail`

歷史基底：`yarn = uv × (242,660)`。

兩個 knit harmonics：

- `0.55 × B(y + 0.24 cos(2πx)))
- `0.45 × B(2x + |frac(y)-0.5|))

Filament lane：

- `course = frac(y)`
- `needle = abs(frac(x+0.5)-0.5)`
- `yarnPath = 0.09 + 0.27 sin(π course)`
- `filament = exp(-((needle-yarnPath)/0.090)^2)`

另外有 slub noise 與 `wale=B(157u+0.10 sin(2π×12v)))。所有 channels 乘 `resolved = 1-smoothstep(0.19,0.58,max(fwidth(yarn.x),fwidth(yarn.y))))。

**物理對應：**嘗試以週期 UV field 模擬 plain-knit loop／course／wale 的規律，並以 Gaussian lane 表示沿 course 變化的紗線輪廓；slub 表示紗線粗細不均。

**優點：**能用極低幾何成本呈現規律 knit-like microstructure；相位公式可以和 UV chart 對應；screen footprint filter 能在縮小時抑制高頻閃爍。

**主要缺點：**

1. `242×660` 是視覺頻率，不是由產品的 course/wale density 或 yarn length per area 得到的數據。
2. 兩個 cosine harmonics 是 scalar color fields；不會改變 surface normal、纖維 silhouette、遮蔽、局部高度或透射。
3. `filament` 的 Gaussian profile 是 2D UV stripe，不是 filament tube；它沒有截面、橫向曲率、方向連續性或多根 filament packing。
4. slub noise 沒有 yarn construction／製程統計校準。
5. U×157 的獨立 wale harmonic 與 U×242／V×660 的 loop basis 不共享幾何相位，可能疊加出不屬於實際 stitch 的 beat／moire。
6. 全通道共用 max(fwidth(U),fwidth(V)) resolve gate，對不同方向的 signals 過度簡化。
7. Pattern 會跟 UV parameterization 而不是實際 material arc length 走；UV stretch、rise blend、曲率變化都會改變螢幕上的實際 loop 尺度。

**關鍵判斷：**這個函式是 procedural knit texture generator，不是 yarn／fiber geometry generator。畫面上「像表面裝飾」是它的模型結構預期，而非一定是 shader compile 或 texture loading failure。

### 4.5 `silkHemLight`

**程式行為：**以 `atan2(p.x,p.z+0.048)/(2π)` 取得周向座標，從 192×1 edge texture 取 `edge.rg)，推估 hem height、air gap、below-hem distance，再以多個 smoothstep 組成 legacy/opening blend。

**物理對應：**裙擺邊緣對褲襪／皮膚的遮蔽與 hem-facing illumination approximation。

**優點：**可讓 skirt hem 的遮蔽與裙擺輪廓跟隨 skirt-owned edge profile，而不是完全固定的水平遮罩。

**缺點：**edge texture 是裙擺一維 profile，不是 yarn map；`air`、`hem` 與 smoothstep 的係數是 heuristic，沒有 area-light visibility 或真實接觸距離積分。它影響整體 brightness，但不是纖維細節。

### 4.6 `silkSeatCavity` 與 `silkSeatContact`

**程式行為：**以 position-local 的 x/y/z 和 Gaussian／smoothstep 區域，建立 seat cavity、fold band 與 contact attenuation。

**物理對應：**模擬臀部／大腿交界處的遮蔽、接觸與凹陷陰影。

**優點：**在缺少完整 garment/body radiative transfer 的情況下，補上局部 contact shading。

**缺點：**不是從 contact pressure、gap field、surface visibility 或 measured BRDF 推導；以固定 model-space landmarks 定義，對 pose／body variation 的物理泛化有限。它只能改變亮度，不會生成 yarn/fiber occlusion。

### 4.7 `silkKeyLight`、`silkEdgeLight`、`silkSightLine`

三者只是 normalize constant-buffer vectors。

- Key light：單一方向光近似。
- Edge light：另一個手工指定方向光。
- Sight line：camera view direction。

它們提供 BRDF 的方向輸入，但沒有光源面積、角度分布、光譜、environment illumination 或實際場景 radiance。真實布料的高光位置／寬度會依光源 angular extent 與 fiber/yarn geometry 變化；兩個固定方向不能代表完整照明環境。

### 4.8 `silkAnisotropicLambda`

**程式行為：**將 view/light direction 投影到 wale/course tangent axes，經 roughness axes 計算 slope term，再以 `0.5(sqrt(1+slope²)-1)` 形成 Smith-like masking-shadowing lambda。

**物理對應：**微表面分布造成的 masking／shadowing。

**優點：**比單純 `pow(dot(N,H),n)` 更有明確 microfacet interpretation；可表達方向性粗糙度。

**缺點：**輸入 wale/course axes 是表面切線，不是單絲軸線；roughness 參數不是由纖維截面、紗線扭轉或表面高度統計反推。模型將 fabric surface 當作單層 anisotropic microfacet surface，忽略紗線的 volumetric cross-section、內部纖維散射與 loop self-occlusion。

### 4.9 `silkAnisotropicGGX`

**程式行為：**以 anisotropic GGX NDF、Smith lambda visibility 與 Schlick Fresnel 組合 specular term。歷史候選值為 `roughnessW=0.34`、`roughnessT=0.48`、`F0=0.04)。

**物理對應：**介電表面微表面反射的簡化 BRDF。

**優點：**比手工 Gaussian highlight strip 有較清楚的 BRDF 結構；可用不同 wale/course roughness 表示方向性高光。

**缺點：**

1. `F0=0.04` 是一般介電材料常見起點，不代表已量測的 nylon 纖維／成品褲襪。
2. roughness 0.34／0.48 未從 yarn/fiber surface profilometry 或 gonioreflectometry fit。
3. 這是 surface microfacet lobe，不是纖維 BSDF／BCSDF；沒有 fiber cross-section、內部透射、吸收、多重散射或 yarn-level volume occlusion。
4. W/T 是 fabric tangent frame，不能直接解釋為每根 filament 的 tangent。
5. 只有兩個方向光 sample，不是對實際 area light／environment 做積分。

### 4.10 `hosiery_ps_main`

此函式將前述資料整合：

1. normalize vertex normal，建立 view／facing。
2. 取得 knit detail；rise 區將 ordinary chart 與 rise chart 的 detail 混合。
3. 以 `baseDensity=0.966` 和 view angle 建立 coverage baseline；舊版再加 knit/slub/loop contributions。
4. 用 `ddx/ddy` 的 position／UV derivatives 建立 tangent；結合 restWale 與 stretch 建立 W/T。
5. 計算 softbox／rim directional lights、GGX specular 與 grazing terms。
6. 舊版將 loop／knit/slub/wale/rib 與 stretch retention 加到 color／alpha。
7. 最後乘 `silkHemLight × silkSeatContact)，回傳 color 與 alpha。

**物理分層缺陷：**一個 PS 同時負責 coverage、diffuse dye、procedural stitch color、anisotropic specular、hem occlusion、seat contact。它沒有將 yarn geometry、fiber scattering、pore transmission、skin transmission、surface reflection 分成可獨立量測的層。

**Alpha 的特別限制：**`baseDensity=0.966` 源自 HTML 經驗式 `0.246+0.0060×120`，不是 120D 的物理 opacity。舊 `R(e)=1/(1+2.65e)` 將 solver scalar stretch 轉成 coverage retention，會使局部 patch 的透明度跟著 solver patch 變化；這正是後續 release2 修正要切斷的錯誤關係。

## 5. 為什麼「纖維」難以辨識：由現有模型推得的具體原因

1. **沒有單絲幾何。** Surface triangle rasterization 只知道 garment surface；HLSL 的 Gaussian filament 是 color lane，不存在 filament silhouette 或 parallax。
2. **沒有 yarn volume。** 真實紗線是多根纖維構成的集合；纖維之間有遮蔽、空隙、反射與內部散射。舊 shader 沒有這一層。
3. **沒有纖維方向場。** W/T 是 fabric wale/course tangent frame，不是每根 filament 的三維方向分布。
4. **沒有 filament cross-section。** 圓形、三葉形或其他截面會改變反射與 luster；shader 沒有截面資料。
5. **沒有 fiber-level BSDF/BCSDF。** GGX 是整個表面的 microfacet approximation；它不描述單根纖維內外界面與透射。
6. **紋理只影響 surface color。** 舊 knit/filament/slub/wale 主要加在顏色，並不產生幾何高度、normal microstructure 或體積遮蔽。
7. **微對比與高光未校準。** 小振幅 color modulation 與固定 F0/roughness 不會自然重建實物紗線反射；單純提高振幅會提高裝飾感。
8. **UV 不等於 material distance。** 在腿部曲率與 rise chart 混合處，固定 UV frequency 的實際世界尺度不均勻。
9. **影子是 receiver-side approximation。** Yarn shadow pass 的 coverage channel 是 stretch-derived scalar proxy；它可在皮膚上形成 shadow，不會讓 hosiery 本身的 filament 變成可見立體纖維。
10. **透明片材合成不是多重散射。** Alpha blend 只近似 surface coverage；它不處理多層 yarn/fiber 的 wavelength-dependent absorption、forward scattering 與 backscattering。

因此，舊模型可呈現 knit pattern，卻不能僅靠它產生可靠的 fiber-level realism。

## 6. 與材料力學、紡織幾何及物理光學的對照

### 6.1 Knit geometry／mechanics

針織布不是在平面上貼上兩組正弦紋理。Loop 由連續 yarn 形成，具有 yarn bending、loop length conservation、接觸／摩擦與拓撲 crossing。拉伸時先有 loop rotation／straightening，再逐漸進入 yarn extension／jamming；course、wale、shear 與局部曲率會共同影響 response。

Poincloux、Adda-Bedia、Lechenault（2018）以 nylon knitted sheet 的實驗與模型，將 yarn bending energy、yarn length conservation、stitch topology constraints 連結到整體形狀與 tensile response。Dinh、Weeger、Kaijima、Yeung（2018）則以 yarn-level mesostructure 的 representative unit cell、transversely isotropic yarn、contact friction 與 periodic boundary conditions 預測 tensile/shear properties，並與實驗資料比較。兩者都顯示 loop/yarn geometry 與接觸是力學核心，不能由 `stretch` scalar 或 UV sine wave 取代。

本專案目前 CPU mesh/solver 是 surface patch spring dynamics；可用於互動與形變，但沒有足夠材料輸入建立真實的 wale/course/shear constitutive law。其 stretch proxy 不應控制真實孔隙率或透射率，除非後續以同款 hosiery 的受控 biaxial extension／optical measurement 建立關係。

### 6.2 Hosiery reflectance／transmission

Morooka、Wakashima、Matsumoto、Morooka（1999）直接研究 pantyhose leg-section fine-knit fabrics，改變 incident／receiver angles 與樣本相對方向，分析反射點分布及強度；這與單一固定方向 GGX lobe 有重要差異：實際反射受 yarn structure、角度及樣本方向影響。

Sirikasemlert、Tao、Dhingra（1997）提出 single-jersey knitted fabrics 的 goniophotometric model，將 fiber refractive index、yarn/fiber cross-section、knitting angle 與 incident angle 納入，並以測量曲線做驗證。Sirikasemlert、Tao（1999）再將理論擴展至 multifilament yarn，研究 fiber refractive index、yarn cross-section、incident angle、fiber ellipticity 對反射曲線與 luster 的影響。這些參數在舊 shader 中沒有完整輸入。

Morooka 等人（1999）對 pantyhose/tights 的視覺印象與 optical properties 量測，使用不同 yarn structure、不同厚度樣本，檢查 color、transparency 與 step-luminance distribution；結果也顯示外觀評價與樣本結構及穿著／疊穿狀態相關。這支持把 color、transmission、reflectance 分開量測，而不是把 120D 直接映射成單一 alpha。

### 6.3 Fiber scattering 與 textile appearance

Aliaga、Castillo、Gutierrez、Otaduy、Lopez-Moreno、Jarabo（2017）提出 textile fiber appearance model，指出 cloth 是 volumetric、multiscale material，單根 fiber 的 shape 與 low-level optical/geometric parameters 會影響 scattering；其 BCSDF 以真實 yarn measurement／textile parameters 為基礎。這與目前 surface-only GGX 的層級不同。

此研究的啟示不是「直接移植其模型」，而是：若目標是辨識 filament，而非僅辨識 knit pattern，必須有 fiber/yarn geometry 或其統計等效表示，並考慮 fiber-level scattering。對即時 renderer，可能採多尺度／預積分或 yarn-level statistical model；但具體方案須先依目標產品資料、效能與驗收條件比較。

### 6.4 Nylon optical constants 的限制

Polyamide/nylon 的 refractive index 與 birefringence 會依 polymer type、drawing/orientation、wavelength、strain、treatment 改變。文獻中的 nylon 6 或 nylon 6.6 數值不可不加區分地當作本產品 filament 的常數。產品的 yarn construction、filament count、DPF、截面、染料、finish、covering yarn 與伸長狀態均可能影響最終反射／透射。

120D 只定義線密度；不能由此推出 filament diameter、截面、filament count、折射率、粗糙度或 BSDF。

## 7. 目前公式與真實物理的對照表

| 現有程式量／公式 | 真實世界可能對應 | 目前優點 | 主要缺陷／不可宣稱 |
|---|---|---|---|
| normalized UV `u,v` | 周向／腿長 chart coordinate | 容易建立 pattern | 不是實際弧長、course/wale density |
| `uv×(242,660)` | 規律 loop/course frequency 的視覺 proxy | 低成本 pattern | 不是量測 stitch count |
| `silkBand` cosine | 週期明暗訊號 | 可 anti-alias | 不是紗線截面或 BRDF |
| `silkNoise` slub | yarn irregularity | 破除完美週期 | 沒有製程統計校準 |
| Gaussian filament lane | filament/yarn lane silhouette 的色彩 proxy | 可見細線 | 無 3D tube、截面、parallax、occlusion |
| `rest_wale`／W/T | fabric material directions | 支援 anisotropic response | 不等於每根 filament axis |
| `stretch` | 局部 solver geometry change | 可供視覺診斷 | 不是 stress/strain tensor 或 pore ratio |
| `baseDensity=0.966` | 視覺 coverage baseline | 保持黑色絲襪整體效果 | 非實測 opacity/transmittance |
| `F0=0.04` | generic dielectric starting point | 合理的初始 BRDF 參數 | 非 nylon fiber / hosiery calibration |
| roughness 0.34/0.48 | wale/course directional microfacet width | 可呈現方向性 sheen | 非實測 yarn/fiber roughness |
| 192×1 edge profile | hem boundary / skirt edge visibility | 跟隨裙擺形狀 | 不是纖維或褲襪 pattern map |
| 1024² yarn depth/coverage | light-space yarn shadow proxy | 皮膚可收到褲襪投影 | 非 fiber volume、非真實 yarn opacity |
| alpha blend | surface coverage compositing | 適合即時薄片近似 | 非多重散射／spectral transmission |

## 8. 後續研究需要的實物資料與可驗證假說

不在本輪修改程式。若未來要判斷何種模型值得實作，至少要為同一批目標黑色 120D hosiery 建立：

1. **Yarn construction**：ground/cover yarn composition、filament count、DPF、total denier、twist/covering level、filament cross-section。
2. **Knit geometry**：relaxed/stretched course density、wale density、stitch length、yarn length per unit area、fabric thickness、areal mass。
3. **Mechanical data**：wale/course tensile curves、biaxial response、shear、bending、friction、loading/unloading hysteresis、cyclic recovery。
4. **Optical data**：spectral reflectance/transmittance、gonioreflectance／BRDF/BSDF、不同角度與方向、不同伸長、不同 backing/background、黑色染料與 finish 資訊。
5. **Imaging protocol**：固定相機、焦距／視角、曝光、光源 angular extent、光譜、偏振條件、背景、腿模曲率與伸長；同時拍 macro yarn／stitch、近距、一般觀看距離。
6. **Calibration**：把每個參數標示為 measured、manufacturer-specified、literature prior、estimated 或 unknown；保留 sample batch、儀器、校正與 uncertainty。

可先檢驗的假說：

- H1：release1 的「裝飾感」主要由 surface-only periodic color fields，而不是 fiber geometry／fiber scattering 缺失造成。
- H2：當前 W/T anisotropic GGX 可呈現 fabric-direction sheen，但不能重建 filament-level luster 的 angular distribution。
- H3：同一 UV frequency 在腿部不同曲率／伸長下代表不同 world-space stitch size。
- H4：若只增加 knit/filament color amplitude，會提升紋理對比，卻不會改善 fiber volume cues。
- H5：skin-side yarn shadow 可改善皮膚接觸的空間線索，但不能使 hosiery 自身出現真實 filament silhouette。

以上均是可由 controlled render／sample measurement 反駁的假說，不是已完成實驗的結論。

## 9. 研究來源（學術著作）

以下列出已核對的作者、標題、期刊／卷頁與 DOI。英文標題附中文暫譯；本文以摘要／書目可核實的範圍作轉述，不將摘要轉述冒充全文逐字引文。

1. **Hideo Morooka, Yoichi Matsumoto, Harumi Morooka（1998）**，*A Geometric Analysis of the Stitch Form of a Circular Plain Knit Fabric Inserted Over a Cylinder*（中文暫譯：圓筒上圓形平針織物線圈形態的幾何分析），*Textile Research Journal* 68(12)，DOI：https://doi.org/10.1177/004051759806801208。研究對象是 pantyhose leg 的 circular plain-knit stitch geometry；模型變數包括 cylinder radius、yarn diameter、courses、wales、covered height、course yarn length。來源：https://journals.sagepub.com/doi/10.1177/004051759806801208

2. **Hideo Morooka, Kiyohito Wakashima, Yoichi Matsumoto, Harumi Morooka（1999）**，*Reflective Properties of Pantyhose Cloth as Analyzed by an Image Analysis System*（中文暫譯：以影像分析系統分析褲襪布料的反射特性），*Textile Research Journal* 69(1)，68–74，DOI：https://doi.org/10.1177/004051759906900111。研究改變褲襪細針織樣本的入射／接收角與樣本方向，量測反射點分布及強度。來源：https://journals.sagepub.com/doi/10.1177/004051759906900111

3. **Hideo Morooka, Kiyohito Wakashima, Yoshiaki Azuma, Yoichi Matsumto, Harumi Morooka（1999）**，*Visual Impression and Optical Properties of Pantyhose and Tights*（中文暫譯：褲襪與厚褲襪的視覺印象及光學性質），*Sen'i Kikai Gakkaishi / Journal of the Textile Machinery Society of Japan* 52(9)，T186–T194，DOI：https://doi.org/10.4188/transjtmsj.52.9_T186。測量 yarn structure／厚度不同樣本的 color、transparency 與 step-luminance distribution。來源：https://www.jstage.jst.go.jp/article/transjtmsj1972/52/9/52_9_T186/_article/-char/en

4. **Alec Sirikasemlert, Xiaoming Tao, Rup Dhingra（1997）**，*A Mathematical Model for Prediction of Goniophotometric Curves for Single-Jersey Knitted Fabrics*（中文暫譯：單面平針織物測角光度曲線預測的數學模型），*Journal of the Textile Machinery Society of Japan* 50(11)，T307–T315，DOI：https://doi.org/10.4188/transjtmsj.50.11_T307。模型納入 fiber refractive index、yarn/fiber cross-section、knitting angle 與 incident angle，並與實測 goniophotometric curves 比較。來源：https://www.jstage.jst.go.jp/article/transjtmsj1972/50/11/50_11_T307/_article/-char/en

5. **A. Sirikasemlert, X. Tao（1999）**，*Effects of Fabric Parameters on Specular Reflection of Single-Jersey Knitted Fabrics*（中文暫譯：布料參數對單面平針織物鏡面反射的影響），*Textile Research Journal* 69(9)，663–675，DOI：https://doi.org/10.1177/004051759906900907。研究 multifilament extension model，分析 fiber refractive index、yarn cross-section、incident angle、fiber ellipticity。來源：https://journals.sagepub.com/doi/10.1177/004051759906900907

6. **Samuel Poincloux, Mokhtar Adda-Bedia, Frédéric Lechenault（2018）**，*Geometry and Elasticity of a Knitted Fabric*（中文暫譯：針織布的幾何與彈性），*Physical Review X* 8，021075，DOI：https://doi.org/10.1103/PhysRevX.8.021075。結合 nylon knitted sheet tensile experiment 與 yarn-bending energy、yarn-length conservation、stitch topology 的模型。來源：https://journals.aps.org/prx/abstract/10.1103/PhysRevX.8.021075

7. **Tien Dung Dinh, Oliver Weeger, Sawako Kaijima, Sai-Kit Yeung（2018）**，*Prediction of Mechanical Properties of Knitted Fabrics under Tensile and Shear Loading: Mesoscale Analysis Using Representative Unit Cells and Its Validation*（中文暫譯：以代表性單元的細觀分析及驗證預測針織布拉伸與剪切力學性質），*Composites Part B: Engineering* 148，81–92，DOI：https://doi.org/10.1016/j.compositesb.2018.04.052。模型以 yarn-level mesostructure、transversely isotropic yarn、yarn contact friction、periodic boundary conditions 與 nonlinear FEM 預測 tensile/shear response。來源：https://researchportal.hkust.edu.hk/en/publications/prediction-of-mechanical-properties-of-knitted-fabrics-under-tens/

8. **Carlos Aliaga, Carlos Castillo, Diego Gutierrez, Miguel A. Otaduy, Jorge Lopez-Moreno, Adrian Jarabo（2017）**，*An Appearance Model for Textile Fibers*（中文暫譯：紡織纖維外觀模型），*Computer Graphics Forum* 36(4)，35–45，DOI：https://doi.org/10.1111/cgf.13222。以纖維幾何與光學參數建立 fiber scattering／BCSDF，並以實際 yarn measurement 比較。來源：https://onlinelibrary.wiley.com/doi/10.1111/cgf.13222；作者研究頁：https://graphics.unizar.es/projects/clothEGSR17/

## 10. Repository source index

- Historical pre-fix HLSL snapshot：https://github.com/einekuhmachtmuh/silk/blob/cfbb1c69d002025557cc187a932388e21e631a7e/shaders/hosiery.hlsl
- Microstructure reintroduction commit：https://github.com/einekuhmachtmuh/silk/commit/29f8a039ca8288391bc1c2b9d56ba0531e2d91a8
- Stretch/coverage decoupling commit：https://github.com/einekuhmachtmuh/silk/commit/f35eceb647c5f053bc6d37066c3170bb7dce9a09
- Geometry builder：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/geometry.c#L6140-L6690
- CPU stocking solver／derived data：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/stocking.c
- Renderer resources／shadow／dynamic upload：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/renderer.c
- HOSIERY shadow shader：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/shaders/hosiery_shadow.hlsl
- Skin receiver shader：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/shaders/skin.hlsl
- Current material research：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_DENIER_AND_RENDERING.md
- Mechanical model roadmap：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_PHYSICS_ROADMAP.md
- HTML source index：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md

## 11. 本文限制

- 本文以 source snapshot 與已發表論文摘要／書目資料為依據；未取得目標產品樣本、供應商 yarn specification、截面顯微影像、反射／透射量測或實驗室 BRDF/BCSDF。
- 因此本文能判斷舊 shader 的數學結構與其缺失的物理層級，不能推導目標 120D 商品的真實 fiber diameter、filament count、折射率、孔隙率、透射率或 BRDF 參數。
- 本文是研究參考，不是新材質方案的最終選型；任何後續方案都應依同一產品樣本、固定照明／相機／背景與量測不確定度比較。
