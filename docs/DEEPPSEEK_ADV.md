# DeepSeek 渲染建議與實物目標整合結論

文件日期：2026-12-23  
適用分支：`native-d3d11-stable-0.0`  
文件定位：渲染模型設計審查與後續驗收規格；不是已實作的 shader 規格，也不是已完成的材質校準報告。

## 0. 證據範圍與重要限制

本文件整合三種不同層級的材料，避免把轉述、source fact 與實測結論混在一起：

1. **DeepSeek 建議原文：**已完整讀取 [deepseek_markdown_20261223_28c703.md](deepseek_markdown_20261223_28c703.md)，其主要內容涵蓋 anisotropic GGX、LTC sheen、應變相關孔隙率、孔隙／纖維體透射、Fresnel、多尺度 footprint 與透明管線。
2. **專案規格與現況：**核對 WORK_PROMPT、IMPLEMENT_PLAN §8–9.1、IMPLEMENT_DETAIL §7.10、HOSIERY_PHYSICS_ROADMAP、HOSIERY_DENIER_AND_RENDERING、D3D_11_1_OPT_GUIDE、目前 hosiery／skin HLSL、renderer 與最新人工 logs。
3. **指定實物照片：**使用者指定 [原始 PNG](https://pbs.twimg.com/media/FZKcu4DaMAg3ag6?format=png&name=4096x4096)。本次工具無法取得該 URL 的圖像位元資料，直接讀取與下載均失敗。因此本文件**沒有把照片描述成已由我獨立目視檢查**。下文涉及照片外觀時，會明確標示為「DeepSeek 對目標圖的文字描述」，不能當成已核實的照片測量或像素觀察。

DeepSeek 對目標圖的文字描述是：高光寬而柔、沒有明顯單一條帶；膝窩與腳踝較厚實、偏冷且有絨感；大腿拉伸區域較均勻半透明，暖色底層僅微弱透出；透光與局部拉伸有關。這些可作為待驗證的視覺假說，不能在缺少原圖時當作已確認的圖像事實。

**結論邊界：**本文件可以審查 DeepSeek 提出的模型結構、數學假設與其和現有專案的相容性；但無法完成「照片像素級觀察—材質參數反推—實物匹配」這條證據鏈。取得原圖上傳檔後，才可補上獨立視覺分析。

## 1. 專案固定條件與目前渲染基線

### 1.1 不可更動的 scope

- 目標為黑色 120D hosiery，保留專案設定 elastic=65 與既有短裙款式。
- 120D 是紗線線密度標稱，不是 opacity、厚度、纖維直徑或孔隙率。
- 必須保留完整 hosiery coverage、必要 garment/skin contact shading、intact-yarn shadow；移除 tear／hole／fray-only 功能不能連帶刪除這些完整衣料效果。
- 暫時的純白 clear color 是 static-geometry diagnostic background，移除時機由使用者決定。不能因目標照片背景不同就自行改掉；正式透明材質比較必須另行固定並記錄背景與透射場景。
- HLSL／D3D11 優化必須先依 IMPLEMENT_PLAN §8.4 完整通過 D3D_11_1_OPT_GUIDE 與 Microsoft 官方文件核對閘門。本文件是材質模型審查，不構成已批准的 shader micro-optimization。

### 1.2 目前 active hosiery shader 並非 DeepSeek 所假設的單一高光路徑

目前 `shaders/hosiery.hlsl` 已有：

- 黑色 dye 與 legacy density／view-facing response；
- stretch retention、knit／rib／rise response；
- knit、filament、slub、wale 四個 detail lanes；
- rest-wale tangent frame 與由 surface derivatives 推得的 wale direction；
- anisotropic GGX microfacet reflection，含 Smith-style masking-shadowing 與 Schlick Fresnel；
- softbox 與 edge 兩個 directional-light approximation lobes；
- `silkKnitDetail` 以 pixel-shader `fwidth` 對四個 detail lanes 做 footprint filtering。

因此 DeepSeek「現行反射是單一方向性各向異性反射」的描述不夠精確：目前已經有兩個不同方向光近似的 GGX lobe，但兩者仍不是積分過的 area-light transport，也不是實測的紗線 BRDF。真正尚缺的是經校準的 fiber/yarn scattering、knit pore transmission、纖維體吸收／透射，以及一致的多尺度聚合，而不是單純再增加一個 specular lobe。

目前 shader 中：
- `F0=(0.04,0.04,0.04)`；
- `roughnessW=0.34`、`roughnessT=0.48`；
- `baseDensity=0.966`。

三者均不得當作 120D 實物量測值。尤其 `baseDensity=0.966` 是 HTML-derived legacy visual heuristic，不能重新命名為 96.6% physical coverage 或 porosity。

### 1.3 現有透明與 shadow pipeline 已經存在

目前 native renderer 已不是「可能尚未建立透明 pass」的狀態。IMPLEMENT_PLAN §9、IMPLEMENT_DETAIL §7.10 與 source 顯示：

- pass order：leg skin → yoke／pelvic-saddle skin → briefs → skirt outer → hem-facing → waistband → outer pile overlay → abdomen skin → hosiery legs；
- hosiery legs 按 yaw predicate 遠腿先、近腿後；
- 每腿先 Cull Front、再 Cull Back，使用 alpha blending、LESS_EQUAL depth test、depth write disabled；
- 這是 per-leg ordering 加每腿 two-sided passes，不是 per-triangle sorting，也不是 OIT；
- skin shader 有獨立 yarn depth／coverage input 與加權 3×3 PCF；左右腿各自維護 yarn-shadow resources。

DeepSeek §5.2 將透明 pass 描述為「若尚未建立」的條件式前提，對目前 branch 已過時。未發現實際透明排序錯誤前，不應為了套用新模型而先重寫整套 compositing，也不可移除 intact-yarn shadow。

### 1.4 最新人工 Debug profile 的可用資訊

目前 branch 的 `tests/debug.log` 記錄 D3D11 Feature Level 11_1、UNORM back buffer 與 UNORM_SRGB render-target view、1,083 frames、33 CPU metrics、11 GPU metrics、4 dropped GPU query samples、0 query errors，並正常 shutdown。四個 stocking derived-data child scopes 各有 480 samples：

| CPU scope | 平均時間 |
|---|---:|
| `stocking.derived_data.chart_rebuild` | 3.5981 ms |
| `stocking.derived_data.strain` | 0.9444 ms |
| `stocking.derived_data.stitch_normals` | 0.2397 ms |
| `stocking.derived_data.validate_commit` | 0.3452 ms |
| `stocking.derived_data` parent | 5.3594 ms |

Child scopes 巢狀於 parent，不可相加。GPU `renderer.scene_draw_gpu` 平均 26.8388 ms、`renderer.base_geometry_gpu` 13.0611 ms、左右 hosiery GPU scopes 分別 3.2322／2.2689 ms。這些 scopes 的量測範圍不同，不能相加成 frame time，也不能由 GPU 時間直接推導材質外觀問題。

目前 `tests/compile.log` 記錄 3,388,958 assertions、jobs／wool tests PASS、Win32 input integration 17/17、Debug／Release build、19 個 SM5.0 shader entrypoints 及 package／PE audit。引用時只將 PASS 歸於 log 實際記錄的命令與檢查，不擴大成未列出的視覺校準結果。

## 2. 對 DeepSeek 模型提案的逐項審查

### 2.1 保留 anisotropic GGX，避免用更多高光瓣掩蓋問題

**判斷：採納其方向，修正其落地方式。**

DeepSeek 建議混合 anisotropic GGX 與較寬的 isotropic GGX，並將 roughness 起始值提高至約 T=0.55、W=0.45。這是可測試的視覺候選，不是物理推導值。

目前已有 anisotropic GGX 與兩個 directional lobes。下一步不應直接把 roughness 常數改成 0.55／0.45，也不應直接再疊 isotropic lobe。應先確認現有高光是否因下列因素形成條帶：
- tangent frame 與實際 wale/course orientation 不一致；
- directional light approximation 不能代表實物照片的 area-light source；
- roughness、light size、light direction、exposure 互相補償，造成錯誤擬合；
- knit／wale 高频訊號在當前 pixel footprint 下 alias；
- surface normal、skin shading 或透明重疊共同造成明暗帶。

建議建立固定條件的 parameter sweep，將現有 GGX 當 baseline，比較 roughness axes、anisotropy ratio、lobe energy 與光源 angular size。所有參數先標記 uncalibrated；只有在固定光照／曝光／背景／相機下與目標圖及實物量測比較後，才能選值。

### 2.2 LTC sheen：只作候選補充，不應先行加入

**判斷：修正後保留研究價值，暫不採納為首要反射模型。**

DeepSeek 自己指出 LTC sheen 的原始適用對象偏向纖維法線朝向的覆蓋層，而 hosiery yarn／knit 結構並不等同該幾何。這項限制很重要。不能因為目標圖有柔和絨光，就把 cloth/velvet sheen 直接視為 hosiery 的主 BRDF。

可保留的研究方向是：以 yarn／fiber 層級的多重散射或預計算近似，補足現有微表面反射沒有表達的纖維集合體散射。LTC 只是候選數值表示方法之一；需先確認其輸入方向、法線分布、能量歸一化與實際紗線結構相符。

DeepSeek 的 `w_sheen=(1-stretchedKnit)*retained*c_cover`、`c_cover=0.15–0.25` 與 sheen roughness 0.5–0.7 都是未校準擬合參數。沒有實物 fiber/yarn reflectance data 時，不可寫成材料常數。也不應為了 LTC 先建立 32×32 lookup texture；先用離線 reference 或簡化數值測試比較其視覺增益與成本，再決定是否需要 LUT。

### 2.3 應變相關孔隙率：概念合理，現有公式不能直接視為物理模型

**判斷：採納「透射需依 knit geometry／strain 改變」的分層概念；拒絕直接照搬參數與公式作為已校準模型。**

DeepSeek 提出孔隙率先隨伸長增加、接近鎖定應變後回落的非單調曲線。這可以作為某一 knit geometry 的候選形狀，但不是所有平針／褲襪在所有載荷路徑下都成立的通用定律。孔隙變化需由 loop geometry、course/wale spacing、yarn diameter、fabric thickness、邊界條件及 biaxial strain 決定。

其候選式的 `P0`、`dPMax`、`epsC`、`epsLock` 均無本專案 120D 樣本量測支持。式中硬切換的 `step(epsLock-eps)` 還可能在鎖定點造成不連續；若未來採用，需由幾何模型或連續且可微的 transition 表達鎖定行為，並驗證數值穩定性。

更重要的是，shader 現有 `input.stretch`／`pull`／`retained`／`stretchedKnit` 是 legacy solver 的幾何與經驗狀態，不等同受控材料試驗的 strain tensor。若暫時以它們驅動視覺模型，必須標記為 uncalibrated engineering proxy；不可把 `pull` 直接當成物理應變，亦不可宣稱符合 IMPLEMENT_PLAN §9.1 的材料輸入閘門。

### 2.4 孔隙透射與纖維體透射：必須分開，但要重寫傳輸與能量定義

**判斷：採納分層；拒絕直接使用 DeepSeek 的示範數值與簡化合成式。**

至少分開以下路徑：

1. **Pore/gap transmission：**光線經由針織間隙穿過，主要受孔隙幾何、孔隙方向、視角投影、前後層遮蔽與背景 radiance 影響。
2. **Fiber/yarn transmission：**光線穿過染色纖維／紗線本體，受材料吸收、散射、路徑長度、纖維截面、covering level 與染料影響。
3. **Surface reflection：**纖維／紗線表面的 Fresnel reflection 與微表面散射。
4. **Intact-yarn shadow/contact：**紗線對皮膚、相鄰腿與自身的遮蔽，維持現有獨立 shadow／coverage pipeline。

Beer–Lambert 可作纖維體吸收的基本形式，但 `d_yarn=d0/(1+eps)` 不是可直接採用的通用截面收縮律。若假設紗線體積近似守恆、軸向應變為 epsilon，圓截面半徑／直徑的變化還取決於橫向變形與 Poisson response；而 knit fabric strain 也不等於 yarn axial strain。必須先明確定義所用 strain、路徑長度及截面模型。

同樣地，`T_gap=P*(NoV^2)*gapColor` 只是極簡方向性權重，不足以代表真實 aperture projection、折射或多層 knit occlusion。它可以當作 shader prototype 的可比較候選，但不能標示為孔隙透射定律。

### 2.5 Fresnel：物理上應存在，但不能將單一係數套到所有透射路徑

**判斷：採納 Fresnel interface response；修正套用位置。**

DeepSeek 以 `n_eff≈1.54` 推出 `F0≈0.045`。這是以簡化、各向同性、非吸收介質界面作出的起始估計；真實聚醯胺纖維可能有 birefringence，染料、finish、纖維方向與混紡也會影響有效光學行為。故 0.045 不能當成 120D 黑色 hosiery 的實測 F0。

此外，gap path 與 fiber path 不應不加區分地乘上同一個 `1-F_view`：孔隙路徑可能沒有相同的纖維界面，纖維路徑則可能穿越多個界面並有吸收／散射。應按實際 layer/interface 定義反射與透射，避免 Fresnel 重複計算或能量憑空增加。

### 2.6 最終合成與 alpha blending：必須先定義 radiometric contract

**判斷：DeepSeek 的 `C_final` 不可直接作為目前 pixel shader 輸出。**

`(L_spec+L_sheen)*coverage+T_out` 只是示意式，沒有完整交代：
- 每項是 BRDF、radiance、irradiance 還是已乘 cosine 的 outgoing contribution；
- coverage 是幾何面積分率、可見纖維比例還是 shader alpha；
- gap/fiber transmission 的背景 radiance 從何處取得；
- 前後兩層 hosiery、skin 與背景的遮蔽／合成順序；
- 目前 SRC_ALPHA／INV_SRC_ALPHA blend state 如何使用輸出 RGB 與 alpha。

若把透射色先加進 RGB，之後又讓整個 RGB 乘上 alpha，可能將 transmission 再次衰減；反之，若 transmission 已包含背景 radiance，又由後方 skin/background 再做一次 alpha blend，也可能重複合成。下一版模型必須先定義清楚的 compositing equation 與 premultiplied／straight-alpha contract，再映射至現有 D3D11 blend state。不能只把示範程式碼貼入 `hosiery_ps_main`。

## 3. DeepSeek HLSL 範例的具體修正清單

DeepSeek 的 HLSL 區塊適合作為概念草稿，不是可直接編譯或可直接採用的 implementation。主要問題：

1. `D_GGX_Aniso`、`V_SmithGGX_Aniso`、`D_LTC`、`C_sheen`、`R_table`、LUT 資料布局與取樣座標只有假設，沒有和本 branch helper、constant buffer、SRV slot 或 shader ABI 對接。
2. `P0=0.08`、`dPMax=0.18`、`epsC=0.25`、`epsLock=0.60`、`d0=12`、`kappaFiber=0.02`、gap/fiber colors 全是 placeholder。未定義單位、量測來源及校準範圍，不能進入正式 material constants。
3. `d0` 與 `kappaFiber` 必須使用互相一致的長度單位；Beer–Lambert exponent 必須 dimensionless。若吸收具波長差異，應以 RGB/spectral absorption data 表達，而不是單一未定義 scalar。
4. `strain` 需先定義是 yarn axial strain、fabric principal strain、area strain，還是 legacy vertex stretch proxy；不同量不能互換。
5. `stepLock` 會在鎖定點產生硬切換；需要連續性、導數行為與材料／幾何依據。
6. `NoV^2` 不可在未驗證孔隙方向與投影模型前視為通用孔隙透射角度函數。
7. `F0=0.045` 與現有 `F0=0.04` 只差 0.005；在光源、曝光、base response 未固定前，調這個值不會解決主要不確定性。
8. `roughnessT/W` 的 0.55／0.45 只能作 sweep sample，不能直接替換 0.48／0.34。
9. Sheen weight 與 coverage 的相乘方式需通過 energy／layering review，避免將同一覆蓋率重複乘入反射、alpha 與 transmission。
10. HLSL 仍須遵守 SM5.0、pixel-shader derivatives 限制、constant-buffer packing、resource binding、D3D11 blend/depth state 與現有 C/HLSL ABI。不可將 `fwidth` 搬到 VS／CS。

## 4. 綜合後建議的材質架構

建議採用分層 hosiery appearance model，而非把整體材質改成單一 sheen 或單一 alpha：

| Layer | 責任 | 主要輸入 | 校準／驗收 |
|---|---|---|---|
| A. Fiber/yarn surface reflection | Fresnel、微表面與 yarn-oriented reflection | IOR／F0、roughness axes、yarn orientation、light geometry | directional reflectance／BRDF fitting |
| B. Fiber aggregate scattering | 紗線／纖維集合體的柔和散射與 sheen-like response | fiber/yarn structure、covering、fiber scattering | measured yarn/fabric reflectance |
| C. Knit geometry & coverage | wale/course、loop geometry、有效覆蓋與孔隙 | stitch length、course/wale density、yarn cross-section、stretch tensor | microscopy／image segmentation／geometry |
| D. Pore transmission | 光線經針織孔隙穿透 | pore distribution、orientation、view/light direction、front/back layer | controlled transmission／BTDF |
| E. Fiber/yarn transmission | 光線穿過染色纖維／紗線本體 | absorption、path length、dye、cross-section | spectral／RGB transmission |
| F. Contact & intact-yarn shadow | 皮膚、相鄰腿與紗線遮蔽 | existing yarn depth／coverage、skin receiver | shadow map／contact visual checks |
| G. Footprint aggregation | 近、中、遠距的顏色／coverage／normal／reflection 一致性 | pixel footprint、loop/yarn frequency、view distance | fixed-resolution multi-distance comparison |

其中 A、F 有現成 baseline；C 有部分 procedural knit signals 與 derivative filtering，但不是 measured knit geometry；B、D、E 尚未建立可校準模型。這個分工可避免重複新增功能，也避免把現有的 `baseDensity` 或 `stretchedKnit` 重新包裝成物理量。

## 5. 材料輸入與校準閘門

### 5.1 120D 能提供什麼

120D 只能直接提供 yarn linear density。SI 換算為線質量密度：

- 120 denier = 133.333 dtex；
- yarn linear density lambda = 1.333333×10⁻⁵ kg/m。

若使用 shell／patch solver，仍需單位面積紗長才能取得 areal mass density。120D 不能單獨推出 yarn diameter、filament count、DPF、fabric thickness、porosity、coverage、opacity 或 transmission。

Elastic=65 仍是專案既有設定；沒有定義／產品規格佐證前，不得當作 elastane percentage 或 constitutive coefficient。

### 5.2 必須補齊的產品／樣本 metadata

至少需要：
- 總紗線線密度與 ground/core yarn、cover yarn 的分項；
- filament count／DPF、纖維截面與 yarn construction；
- covering level、covering direction（若適用）；
- stitch length、course/wale density、loop geometry；
- yarn length per fabric area、fabric thickness、areal mass；
- 受控單軸／雙軸伸長、腿模曲率與載荷狀態；
- 黑色染料／finish 資訊（可取得時）；
- 同一樣本在放鬆及受控伸長狀態下的反射、透射與顯微影像。

沒有資料的欄位保留 unknown，不得以 DeepSeek 範例 placeholder 填補。

### 5.3 量測與照片比較

目標照片可用於整體視覺匹配，但不能單獨反推出 IOR、F0、roughness、porosity 或 spectral transmission。正式比較至少要固定：
- 相機投影、焦距／視角、曝光、白平衡與 tone mapping；
- 光源方向、尺寸、強度、色溫及環境填充；
- 背景與皮膚底色；
- 腿部姿勢、曲率、hosiery stretch／orientation；
- 輸出解析度、viewport、render scale 與視距。

若要校準反射，需 directional reflectance／BRDF 類資料；若要校準透射，需獨立 transmission／BTDF 測量。Laplanche 等人的壓力襪穿著式色度指標與 Ishizawa 等人的 sheerness 指標可協助設計外觀比較 protocol，但不能直接當作 shader alpha 或光譜透射率。

## 6. 多尺度訊號與即時渲染策略

DeepSeek 提出 footprint 增大時同步聚合 color、alpha、reflection、normal 與 pore pattern，方向正確；但目前已對 knit、filament、slub、wale 使用 pixel-shader `fwidth`。後續應先量化現有 filtering 的實際效果，不要重複加入第二套同義 filtering。

建議：
1. 先檢查四個 lane 的 frequency、amplitude 與 footprint transition，確認近距細節、中距紋理、遠距平均值是否連續。
2. coverage、透射、normal relief 與 reflection lobe 必須以一致的 footprint／filtering 邏輯聚合，不能只 filter albedo 而讓 alpha 或 normal 保留 aliasing。
3. 只有當固定解析度／距離比較證明現有 procedural lanes 不足，才研究 loop-level prefilter、analytic aggregation 或 LUT。
4. 不因照片有微細紋理就建立大量實體 fiber geometry；先評估分層解析模型或預計算表的品質／成本。
5. 不把 knitted sweater 的深 loop、parallax 或輪廓位移直接套到薄型 hosiery；可借用多尺度 aggregation 方法，幾何幅度必須由實物資料校準。

`fwidth`／`ddx`／`ddy` 僅能在 pixel shader 使用。若未來改為 compute shader 或 vertex stage，不可直接複製現有 footprint code，必須重新定義可用的 projection／LOD 資料流。

## 7. 建議的實作與驗收順序

### Phase 0 — 取得可用目標資料

- 取得使用者指定 PNG 的實際檔案，而非只依賴 URL 或 DeepSeek 的文字描述。
- 記錄照片是否經社群平台縮放／壓縮，並標示未知的曝光、白平衡、光源與相機資訊。
- 若有實物，建立樣本 metadata 與受控 stretch／reflectance／transmission protocol。

### Phase 1 — 凍結現有 A/B baseline

- 保留現有 shader、透明 pass、skin、yarn shadow 與 white diagnostic background。
- 固定相機、光源、曝光、背景、腿部姿勢、輸出尺寸與 zoom。
- 建立近／中／遠三種 view 的可重複 render captures。
- 分別保存 hosiery color、alpha／coverage、normal／detail、skin shadow 的診斷輸出；不以單一 final beauty image 判斷所有問題。

### Phase 2 — 先分離 coverage 與 transmission

- 將 legacy density heuristic 與任何新 porosity model 明確區隔。
- 建立以 knit geometry／受控 strain 為輸入的 pore coverage candidate。
- 分別測試 gap transmission 與 fiber/yarn transmission，先不加入 sheen。
- 檢查透射是否與現有 alpha blending 重複計算，並定義 radiometric/compositing contract。

### Phase 3 — 校準 surface reflection 與 yarn scattering

- 以目前 anisotropic GGX 作 baseline。
- 在固定光源下 sweep roughness axes、anisotropy 與 lobe energy；不要直接採用 0.55／0.45。
- 以實物方向反射資料判斷是否需要 area-light approximation、fiber scattering 或 LTC-like sheen。
- 確保新增 scattering 不重複計入現有兩個 directional GGX lobes。

### Phase 4 — 多尺度 knit aggregation

- 對照四個現有 detail lanes 的 footprint filtering。
- 以固定解析度與視距比較 aliasing、moire、閃爍及細節消失。
- 必要時才加入 loop-level aggregation／LUT，並量測 GPU cost。

### Phase 5 — 整合 skin、shadow 與 transparent legs

- 保留現有 far-to-near leg ordering、每腿 back/front two-pass 與 depth-write-disabled contract。
- 保留 intact-yarn shadow 與 skin receiver。
- 對左右腿重疊、膝窩、腳踝與 skirt/body occlusion 做專項驗收。
- 若發現 sorting artifact，先定位到 leg ordering、two-sided pass、depth state 或 skin shadow；未有證據前不改成 OIT。

### Phase 6 — 校準與性能驗收

- 物理／外觀模型以受控實物資料驗收，不以舊 HTML 數值一致性代替。
- Shader compile 由既有 `scripts/build.sh debug/release` 路徑執行，維持 `D3DCompile`／SM5.0 規格。
- 性能比較需同一 GPU、driver、resolution、scene、camera、material、frame workload；同時量測 GPU pass、CPU submission、memory、texture traffic 與 end-to-end frame cost。
- 只有當影像品質達標且成本可接受，才採納候選模型。單一 shader scope 變快或 FPS 上升不能代替視覺／物理驗收。

## 8. 研究依據與適用範圍

以下研究資料已列於專案研究文件，這裡只引用與本次設計直接相關者。它們支持模型結構與量測方法，不提供本專案 120D 黑色 hosiery 的可直接套用常數。

### 8.1 紡織纖維與紗線外觀

- Aliaga, C. et al. (2017), “An Appearance Model for Textile Fibers,” *Computer Graphics Forum*, 36(4), 35–45. DOI: [10.1111/cgf.13222](https://doi.org/10.1111/cgf.13222)。纖維層級散射與實測紗線外觀的建模參考。
- Zhu, J. et al. (2023), “A Practical and Hierarchical Yarn-based Shading Model for Cloth,” *Computer Graphics Forum*, 42(4), e14894. DOI: [10.1111/cgf.14894](https://doi.org/10.1111/cgf.14894)。fiber／ply／yarn／fabric 分層與 dual-scattering 的即時聚合參考。
- Irawan, P. & Marschner, S. (2012), “Specular Reflection from Woven Cloth,” *ACM Transactions on Graphics*, 31(1). DOI: [10.1145/2077341.2077352](https://doi.org/10.1145/2077341.2077352)。梭織纖維反射研究，只作 yarn orientation／fiber reflection 方法參考，不等同針織褲襪模型。
- Heitz, E. (2014), “Understanding the Masking-Shadowing Function in Microfacet-Based BRDFs,” *Journal of Computer Graphics Techniques*, 3(2), 48–107. [JCGT paper](https://jcgt.org/published/0003/02/03/)。支援 microfacet masking-shadowing 理論理解，不提供 hosiery-specific roughness。

### 8.2 針織結構與褲襪測量

- Tomovska, E., Hes, L. & Zafirova, K. (2023), “Water vapour permeability of nylon pantyhose,” *Hemijska Industrija*, 77(3), 203–210. DOI: [10.2298/HEMIND230103019T](https://doi.org/10.2298/HEMIND230103019T)。樣本涉及不同 nylon yarn 與伸長狀態；其線密度範圍不能直接外插為 120D 的孔隙率。
- Imrith, M. K., Unmar, R. & Rosunee, S. (2016), “Determination of Knitted Fabric Porosity Using Digital Imaging Techniques,” *Advances in Materials Science and Engineering*, 2016, 6470351. DOI: [10.1155/2016/6470351](https://doi.org/10.1155/2016/6470351)。支持以影像分析孔隙，並指出 knit geometry／loop density 的影響。
- Morooka, H. et al. (1999), “Reflective Properties of Pantyhose Cloth as Analyzed by an Image Analysis System,” *Textile Research Journal*, 69(1), 68–74. DOI: [10.1177/004051759906900111](https://doi.org/10.1177/004051759906900111)。直接褲襪反射研究。
- Matsumoto, Y. et al. (1999), “Light Transmittivity of an Extended Circular Plain Knitted Fabric,” *Textile Research Journal*, 69(9), 641–647. DOI: [10.1177/004051759906900904](https://doi.org/10.1177/004051759906900904)。針織物伸長與透射關係的研究參考。
- Ishizawa, H. et al. (2004), “Control of Sheerness in Pantyhose Fabric,” *Journal of Textile Engineering*, 50(1), 12–16. DOI: [10.4188/jte.50.12](https://doi.org/10.4188/jte.50.12)。直接研究 covering level 與 pantyhose sheerness。
- Laplanche, M.-A. et al. (2014), “New method to measure compression stockings transparency,” *Journal of Industrial Textiles*, 43(4), 577–592. DOI: [10.1177/1528083712471695](https://doi.org/10.1177/1528083712471695)。可參考穿著式色度比較 protocol；其指標不是 spectral transmission，也不是本專案 120D 的 alpha。

### 8.3 研究證據的限制

上述論文在專案研究文件中有作者、題名、出版資訊與 DOI／出版者頁面的核對紀錄。它們研究的材料、織法、壓力襪類型與量測條件各不相同；同行評審不代表其參數可外推到本專案產品。會議論文、期刊論文與技術文件的證據類型亦不可混稱。API／HLSL 行為以 Microsoft 官方文件為準，研究論文不取代 API 規格。

## 9. 最終採納矩陣

| DeepSeek 提案 | 結論 | 理由／前置條件 |
|---|---|---|
| 分離 reflection、pore transmission、fiber transmission | **採納** | 這是最重要的架構方向；先定義輸入、能量與 compositing contract |
| 保留 anisotropic GGX 並測試更寬 lobe | **採納但不直接改常數** | 現有已具備 GGX；roughness 0.55／0.45 僅作 sweep 候選 |
| 加入 isotropic GGX 混合 | **暫緩** | 先確認現有兩個 directional lobes 與 area-light mismatch，不要重複增加反射瓣 |
| LTC sheen | **暫緩作補充研究** | 幾何適用性、energy normalization、LUT 成本與樣本校準尚未證明 |
| strain-dependent porosity | **採納概念、重建模型** | 必須使用定義清楚的 fabric/yarn strain 與 knit geometry；DeepSeek placeholder 不可用 |
| Beer–Lambert fiber transmission | **採納物理形式作候選** | 必須取得吸收、路徑長度、截面與染色資料；不可直接用假設直徑公式 |
| Fresnel transmission correction | **採納但重新分層** | 不同 gap/fiber path 不可共用一個無差別透射乘數 |
| footprint-consistent filtering | **採納驗收方向** | 現有四個 lanes 已有 fwidth filtering，先測不足之處 |
| 重做透明 pass／改 OIT | **不採納為預設方案** | 現有 pass 已存在；只在證實排序問題後針對性處理 |
| 直接貼入 DeepSeek HLSL 範例 | **拒絕** | placeholders、輸入語意、ABI、blend contract 與物理量測均未完成 |

## 10. 下一步與完成條件

本文件確立的下一步不是立即修改 `shaders/hosiery.hlsl`，而是：

1. 取得指定 PNG 的可讀檔案，補做獨立的視覺特徵記錄；若能取得實物，建立對應材料 metadata。
2. 固定相機／光源／曝光／背景與姿勢，建立現有 shader 的近、中、遠距 baseline。
3. 把 reflection、coverage、gap transmission、fiber transmission、skin shadow 分開建立可觀察輸出與驗收指標。
4. 先以現有 GGX 做 controlled parameter sweep，再決定是否需要額外 fiber scattering／LTC。
5. 只有在材料輸入與 radiometric contract 清楚後，才編寫新 shader；進入任何 shader optimization 前重新遵守 D3D_11_1_OPT_GUIDE 閘門。

**完成標準：**能指出每個可見效果由哪一層產生、每個參數的來源與單位、哪些參數仍 uncalibrated、使用何種受控影像／量測驗收，以及其 GPU／CPU 成本。未達成前，只能稱為 visually guided prototype，不能稱為已校準的真實 120D hosiery optical model。

## 11. 專案內部規格與 source 索引

- [WORK_PROMPT.txt](WORK_PROMPT.txt)：固定 scope、材料優先序、白色診斷背景、HLSL gate 與測試政策。
- [IMPLEMENT_PLAN.md §8–9.1](IMPLEMENT_PLAN.md)：優化採納順序、HLSL 前置閘門、render pass 與 hosiery input gate。
- [IMPLEMENT_DETAIL.md §7.10](IMPLEMENT_DETAIL.md)：目前 shader、材質參數、C/HLSL ABI 與 render integration。
- [HOSIERY_PHYSICS_ROADMAP.md](HOSIERY_PHYSICS_ROADMAP.md)：物理模型與驗收目標。
- [HOSIERY_DENIER_AND_RENDERING.md](HOSIERY_DENIER_AND_RENDERING.md)：120D、褲襪量測、紡織外觀研究與校準限制。
- [SILK_REF.md](SILK_REF.md)：`silk.html` legacy source audit；不是新物理材質規範。
- [D3D_11_1_OPT_GUIDE](D3D_11_1_OPT_GUIDE)：D3D11.1／SM5.0 API、HLSL 與效能風險索引。
- [tests/compile.log](../tests/compile.log)、[tests/debug.log](../tests/debug.log)：目前人工 build／runtime 紀錄；數值解讀依各 scope 的實際涵蓋範圍。
