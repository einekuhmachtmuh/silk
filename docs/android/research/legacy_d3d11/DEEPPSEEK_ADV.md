> **Android branch archival notice（2026-12-24）：**本文件原本是針對舊 Windows／D3D11 branch 與 HLSL shader 的歷史渲染審查。現已移至 `docs/android/research/legacy_d3d11/` 保存研究脈絡；其中 D3D11／HLSL API、shader entry、Windows screenshots／logs 與 performance observations 不適用於 Android runtime，也不是 Vulkan／GLSL implementation spec。材料物理與影像觀察可作研究線索，但所有 Android shader／pipeline 決策須以 `docs/android/IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`、`VULKAN_GL_OPT_GUIDE` 及可核實的 Android/Khronos 規格重新判定。

# DeepSeek 渲染建議與上傳實物照片綜合分析

文件日期：2026-12-23（依使用者上傳目標照片修訂）  
適用分支：`native-d3d11-stable-0.0`  
文件定位：渲染模型設計審查與後續驗收規格；不是已實作的 shader 規格，也不是已完成的材質校準報告。

## 0. 證據範圍與更新說明

本文件分開記錄 DeepSeek 的文字建議、專案 source／規格事實，以及使用者提供照片中可直接觀察的現象。

1. **DeepSeek 建議原文：**已完整讀取 [DEEPSEEK_HLSL_PROPOSAL.md](DEEPSEEK_HLSL_PROPOSAL.md)。主要提案包括 anisotropic GGX、LTC sheen、應變相關孔隙率、孔隙／纖維體透射、Fresnel、多尺度 footprint 與透明合成。
2. **專案規格與現況：**核對 WORK_PROMPT、IMPLEMENT_PLAN §8–9.1、IMPLEMENT_DETAIL §7.10、HOSIERY_PHYSICS_ROADMAP、HOSIERY_DENIER_AND_RENDERING、legacy D3D11 optimization guide (removed from active docs)、目前 hosiery／skin HLSL、renderer 與最新人工 logs。
3. **目標照片：**使用者指定 [原始 PNG 來源網址](https://pbs.twimg.com/media/FZKcu4DaMAg3ag6?format=png&name=4096x4096)，並直接上傳了圖片。本輪可實際檢視的附件副本為 **1887×2048、RGB、WebP、附 sRGB ICC profile**，未包含可用的相機／曝光 EXIF 資料。因此以下是對目前可讀附件影像的定性觀察；不宣稱已取得 URL 所指原始 4096 尺寸 PNG 的完整位元資料，也不進行像素級材質反演。

照片可作為**視覺目標**，但不能單獨確定 denier、yarn construction、實際孔隙率、折射率、光譜透射率或 BRDF。尤其不能只憑亮暗區域，就把變化全部歸因於 local strain、Fresnel 或某一種纖維散射機制。

### 0.1 上傳照片的直接視覺觀察

| 可觀察項目 | 照片中可見的特徵 | 對渲染的含義 |
|---|---|---|
| 整體色調 | 褲襪整體呈深藍黑／冷炭灰，而非各處一致的中性純黑；受光表面較容易顯出藍灰色。 | 目標需保留低亮度的冷色層次；但色偏可能同時來自光源、白平衡與相機色彩處理，不能直接指定 dye RGB 或 edge-light color。 |
| 表面光澤 | 主要是低光澤、柔和的寬幅亮度漸層；沒有明確狹窄且高強度的長條鏡面高光。 | 不支持 latex／塑料式窄高光；也沒有足夠證據因「絨感」文字描述而加入強 velvet-like sheen。 |
| 細部紋理 | 近看可見細密、規律且低對比的針織／縱向紋理；在此影像解析度下看不到可逐一辨識的開孔或粗大的 loop 輪廓，也沒有清楚的纖維毛羽。 | 目標 microstructure 應細而密，不應直接套用厚毛衣般的深線圈、明顯 parallax 或 furry pile；遠距仍須做 footprint aggregation。 |
| 區域性密度／構造 | 臀部與大腿上部可見較透的區域，旁邊有邊界清楚、弧形延伸的較深色寬帶，局部另有較窄的分界／摺線。 | 不能預設整件衣料是單一均質 knit sheet；應把 garment zone／panel／reinforcement 候選與 strain-induced coverage change 分開。照片不能判斷深色帶究竟是加密織區、雙層、縫接、摺疊還是陰影。 |
| 局部透視 | 凸出的膝部有一小塊較亮、偏膚色／紫灰的透出感；相對地，小腿與足部大部分仍是深色、較高覆蓋感。 | 可把「局部而非全腿均勻的透視變化」作為目標行為；但這不是受控 backlit transmission measurement，也不能直接量成 porosity。 |
| 層疊與接觸 | 雙腿交疊，交界和彎曲處有較深的接觸陰影與摺皺；前後腿的布面覆蓋相疊。 | 最終畫面須考慮 layer count、far/near ordering、self/contact shadow 與褶皺；重疊變暗不能全當作單層布料 albedo 下降。 |

### 0.2 觀察與機制推論的界線

- **直接觀察：**上部區域存在色調／透視分區；膝部有局部透出感；小腿與足部較深；布面細密且低光澤；腿部交疊造成接觸與遮蔽。
- **合理但尚未證實的機制假說：**上部深色帶可能是 reinforcement／panel／double-layer construction；膝部較亮可能與局部拉伸、曲率、單層覆蓋或照明共同相關；重疊處較暗可能來自多層透射衰減與接觸陰影。
- **不能由單張照片判定：**任何區域的實際 denier、DPF、紗線直徑、孔隙率、材料 IOR、F0、roughness、BTDF、染料吸收係數，或 panel 的真實織法。

### 0.3 對 DeepSeek 目標描述的修正

DeepSeek 的文字描述指出高光寬而柔、膝窩與腳踝較厚實且有絨感、大腿拉伸區較均勻半透明。上傳照片支持「柔和、沒有尖銳長條高光」及「局部透視不同」兩點，但需修正其餘判斷：

1. 膝部不是單純厚實不透；照片中凸起膝部反而出現局部較亮、帶膚色的透出區。下方小腿與足部則維持較暗、較高覆蓋感。
2. 照片沒有足夠證據顯示明顯絨毛／nap。可見的是細密低對比 knit texture，不是可辨識的 fuzzy fibre pile。因此 LTC／velvet sheen 不應因這張照片而升級為優先項。
3. 臀部／大腿上方的半透明感並非均勻覆蓋；可見深色寬帶與區域邊界。需先容納 panel／reinforcement／layering 等構造差異，再討論 strain 對孔隙的影響。

**分析定位：**這些觀察更新的是視覺目標與驗收條件；不會反向證明任何單一物理機制，也不替代實物材料規格或受控光學量測。

## 1. 專案固定條件與目前渲染基線

### 1.1 不可更動的 scope

- 目標為黑色 120D hosiery，保留專案設定 elastic=65 與既有短裙款式。
- 120D 是紗線線密度標稱，不是 opacity、厚度、纖維直徑或孔隙率。
- 必須保留完整 hosiery coverage、必要 garment/skin contact shading、intact-yarn shadow；移除 tear／hole／fray-only 功能不能連帶刪除這些完整衣料效果。
- 暫時的純白 clear color 是 static-geometry diagnostic background，移除時機由使用者決定。不能因目標照片背景不同就自行改掉；正式透明材質比較必須另行固定並記錄背景與透射場景。
- 本文件的 HLSL／D3D11 審查僅屬 legacy。Android port 必須重新依 `docs/android/IMPLEMENT_PLAN.md`、`docs/android/IMPLEMENT_DETAIL.md`、`docs/android/VULKAN_GL_OPT_GUIDE` 與 Khronos／Android 官方文件核對 Vulkan／GLSL 語意；本文件不構成 Android shader implementation。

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

目前 `tests/compile.log` 記錄 3,388,958 assertions、jobs／wool tests PASS、Win32 input integration 17/17、Debug／Release build、19 個 legacy SM5.0 shader entrypoints 及 package／PE audit。引用時只將 PASS 歸於 log 實際記錄的命令與檢查，不擴大成未列出的視覺校準結果。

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

### 2.3 應變相關孔隙率：概念合理，但不能把照片區域差異簡化成 strain-only

**判斷：採納「coverage／pore response 會受 knit geometry 與 strain 共同影響」；拒絕直接照搬 DeepSeek 曲線及其參數。**

DeepSeek 提出孔隙率先隨伸長增加、接近鎖定應變後回落的非單調曲線。這可以作為特定 knit geometry 的候選形狀，但不是所有平針／褲襪在所有載荷路徑下都成立的通用定律。孔隙變化需由 loop geometry、course/wale spacing、yarn diameter、fabric thickness、邊界條件及 biaxial strain 決定。

**上傳照片新增的重要約束：**臀部／大腿上部出現較透區域與邊界清楚的深色寬帶，而膝部只有局部透出，小腿及足部仍相當深。這些空間分布不宜預先全部歸因於單一 scalar strain。深色帶可能是不同 panel、reinforcement、雙層或摺疊造成；局部膝部透出才是可供檢驗的 strain／曲率候選現象。兩者必須在模型語意上分離。

未來 coverage model 至少要把下列輸入區分開：
- **Garment construction／zone identity：**基礎 knit、不同密度區、reinforcement、縫接／panel、局部多層等靜態或資產定義資訊；照片只能提供視覺分區線索，不能直接確定其物理構造。
- **Knit geometry：**stitch length、course/wale density、loop geometry、yarn cross-section 等可追溯資料。
- **Deformation state：**定義清楚的 fabric strain tensor、方向及受控載荷歷史；不能把 legacy `pull` 直接當成物理應變。
- **Layer／overlap state：**同一視線穿越一層或多層 fabric 的差異，以及接觸陰影。

DeepSeek 的 `P0`、`dPMax`、`epsC`、`epsLock` 均無本專案 120D 樣本量測支持。式中硬切換的 `step(epsLock-eps)` 還可能在鎖定點造成不連續；若未來採用，需由幾何模型或連續且可微的 transition 表達鎖定行為，並驗證數值穩定性。

shader 現有 `input.stretch`／`pull`／`retained`／`stretchedKnit` 是 legacy solver 的幾何與經驗狀態，不等同受控材料試驗的 strain tensor。若暫時以它們驅動視覺模型，必須標記為 uncalibrated engineering proxy；不可宣稱符合 IMPLEMENT_PLAN §9.1 的材料輸入閘門。

### 2.4 孔隙透射、纖維體透射與區域構造：必須分開

**判斷：採納分層；拒絕直接使用 DeepSeek 的示範數值與簡化合成式。**

至少分開以下路徑：

1. **Pore/gap transmission：**光線經由針織間隙穿過，主要受孔隙幾何、孔隙方向、視角投影、前後層遮蔽與背景 radiance 影響。
2. **Fiber/yarn transmission：**光線穿過染色纖維／紗線本體，受材料吸收、散射、路徑長度、纖維截面、covering level 與染料影響。
3. **Construction-zone／reinforcement response：**不同 panel、紗線配置、加密區或可能的雙層區可能有不同 coverage／透射；它不是 Fresnel，也不應被硬塞進同一個 strain-only porosity scalar。只有取得產品結構或受控影像證據後，才確定 zone 的物理含義。
4. **Surface reflection：**纖維／紗線表面的 Fresnel reflection 與微表面散射。
5. **Intact-yarn shadow/contact：**紗線對皮膚、相鄰腿與自身的遮蔽，維持現有獨立 shadow／coverage pipeline。
6. **Layered overlap：**視線穿越前後腿或同一 garment 的多層區域時，必須按實際遮蔽與傳輸順序組合；不能將多層效果當成單層布料 albedo 變暗。

照片顯示局部透視與層疊，但不是 controlled backlit target，也沒有白／黑背板或獨立 transmission measurement。因此它只能支持「局部與重疊區的有效透明感不同」這項定性驗收，不能提供 pore fraction、光譜透射率或 BTDF 數值。

Beer–Lambert 可作纖維體吸收的基本形式，但 `d_yarn=d0/(1+eps)` 不是可直接採用的通用截面收縮律。若假設紗線體積近似守恆、軸向應變為 epsilon，圓截面半徑／直徑的變化還取決於橫向變形與 Poisson response；而 knit fabric strain 也不等於 yarn axial strain。必須先明確定義所用 strain、路徑長度及截面模型。

同樣地，`T_gap=P*(NoV^2)*gapColor` 只是極簡方向性權重，不足以代表真實 aperture projection、折射或多層 knit occlusion。它可以當作 shader prototype 的可比較候選，但不能標示為孔隙透射定律。

照片中的腿部交疊也提醒：即使現有 renderer 已按遠腿／近腿順序執行每腿 back/front passes，仍應以交疊姿勢檢查實際 compositing。這不是目前排序已失效的證據；未發現 artifact 前不應預設改成 OIT。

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

若把透射色先加進 RGB，之後又讓整個 RGB 乘上 alpha，可能將 transmission 再次衰減；反之，若 transmission 已包含背景 radiance，又由後方 skin/background 再做一次 alpha blend，也可能重複合成。下一版模型必須先定義清楚的 compositing equation 與 premultiplied／straight-alpha contract，再映射至現有 legacy D3D11 blend state。不能只把示範程式碼貼入 `hosiery_ps_main`。

## 3. DeepSeek HLSL legacy 範例的具體修正清單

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
| 0. Garment construction／zone map | 基底 knit、可能的 panel／reinforcement、縫接邊界與局部層數 | 資產區域標記、產品結構資料、layer count | panel identity／區域邊界與透射分區的 reference comparison |
| A. Fiber/yarn surface reflection | Fresnel、微表面與 yarn-oriented reflection | IOR／F0、roughness axes、yarn orientation、light geometry | directional reflectance／BRDF fitting |
| B. Fiber aggregate scattering | 紗線／纖維集合體的柔和散射與 sheen-like response | fiber/yarn structure、covering、fiber scattering | measured yarn/fabric reflectance |
| C. Knit geometry & coverage | wale/course、loop geometry、有效覆蓋與孔隙；分清不同 construction zone | stitch length、course/wale density、yarn cross-section、fabric strain tensor、zone identity | microscopy／image segmentation／geometry／受控伸長比較 |
| D. Pore transmission | 光線經針織孔隙穿透 | pore distribution、orientation、view/light direction、front/back layer | controlled transmission／BTDF |
| E. Fiber/yarn transmission | 光線穿過染色纖維／紗線本體 | absorption、path length、dye、cross-section | spectral／RGB transmission |
| F. Contact & intact-yarn shadow | 皮膚、相鄰腿與紗線遮蔽 | existing yarn depth／coverage、skin receiver | shadow map／contact visual checks |
| G. Footprint aggregation | 近、中、遠距的顏色／coverage／normal／reflection 一致性 | pixel footprint、loop/yarn frequency、view distance | fixed-resolution multi-distance comparison |

其中 A、F 有現成 baseline；C 有部分 procedural knit signals 與 derivative filtering，但不是 measured knit geometry；B、D、E 尚未建立可校準模型。0 是照片提示出的建模維度，不代表已證實目標產品存在何種 panel／reinforcement，也不要求新增材質 UI 或 wardrobe variation。這個分工可避免重複新增功能，也避免把現有的 `baseDensity` 或 `stretchedKnit` 重新包裝成物理量。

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
- 若產品確有區域差異，需記錄各 panel／reinforcement／seam 的區域範圍、層數與對應 yarn construction；未知時保留 unknown，不由照片硬判成特定工藝；
- filament count／DPF、纖維截面與 yarn construction；
- covering level、covering direction（若適用）；
- stitch length、course/wale density、loop geometry；
- yarn length per fabric area、fabric thickness、areal mass；
- 受控單軸／雙軸伸長、腿模曲率與載荷狀態；
- 黑色染料／finish 資訊（可取得時）；
- 同一樣本在放鬆及受控伸長狀態下的反射、透射與顯微影像。

沒有資料的欄位保留 unknown，不得以 DeepSeek 範例 placeholder 填補。

### 5.3 量測與照片比較

上傳照片可用於整體色調、表面質感、區域差異與局部透視的定性視覺匹配，但不能單獨反推出 IOR、F0、roughness、porosity 或 spectral transmission。現有可讀影像副本為 1887×2048 WebP／sRGB；原始拍攝曝光、white balance、lighting geometry、相機響應與服裝型號未知。正式比較至少要固定：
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

### Phase 0 — 凍結目標照片與可追溯材料資料

- 以使用者已上傳的照片作 qualitative visual target；目前可讀副本為 1887×2048 WebP／sRGB，不把它宣稱為原始完整解析度檔。
- 記錄照片可觀察到的整體色調、低光澤細密 knit、上部區域帶狀構造、局部膝部透出、腿部交疊與接觸陰影；把 panel／reinforcement、strain、layering 與 illumination 保留為不同假說。
- 曝光、白平衡、光源大小／方向、相機 tone mapping、服裝型號與 120D denier 均未由照片 metadata 證實。若取得實物，建立樣本 metadata 與受控 stretch／reflectance／transmission protocol。

### Phase 1 — 凍結現有 A/B baseline

- 保留現有 shader、透明 pass、skin、yarn shadow 與 white diagnostic background。
- 固定相機、光源、曝光、背景、腿部姿勢、輸出尺寸與 zoom；白色 diagnostic background 仍依 WORK_PROMPT 保留，不可直接拿它當成照片的已知背景條件。
- 建立近／中／遠三種 view 的可重複 render captures；另保存上部 panel／band、膝部透出與腿部交疊的局部對照區。
- 分別保存 hosiery color、alpha／coverage、normal／detail、skin shadow 的診斷輸出；不以單一 final beauty image 判斷所有問題。

### Phase 2 — 先分離 coverage 與 transmission

- 將 legacy density heuristic 與任何新 porosity model 明確區隔。
- 先把 construction-zone／panel identity 與 strain response 分開；不要以單一 strain scalar 產生照片中的所有帶狀差異。
- 建立以 knit geometry／受控 strain 為輸入的 pore coverage candidate；區域 mask 只描述有依據的靜態 garment construction，不自行新增衣料選單或款式。
- 分別測試 gap transmission 與 fiber/yarn transmission，先不加入 sheen；再測單層、腿部交疊及可能雙層區域的傳輸組合。
- 檢查透射是否與現有 alpha blending 重複計算，並定義 radiometric/compositing contract。

### Phase 3 — 校準 surface reflection 與 yarn scattering

- 以目前 anisotropic GGX 作 baseline。
- 在固定光源下 sweep roughness axes、anisotropy 與 lobe energy；不要直接採用 0.55／0.45。
- 以實物方向反射資料判斷是否需要 area-light approximation、fiber scattering 或 LTC-like sheen。
- 確保新增 scattering 不重複計入現有兩個 directional GGX lobes。

### Phase 4 — 多尺度 knit aggregation

- 對照四個現有 detail lanes 的 footprint filtering。
- 以固定解析度與視距比較 aliasing、moire、閃爍及細節消失。
- 必要時才加入 loop-level aggregation／LUT，並量測 GPU cost。照片顯示細密而非粗大 loop；在未能解析實際 apertures 前，不應把每個亮暗細點當成一個可見針織孔。

### Phase 5 — 整合 skin、shadow 與 transparent legs

- 保留現有 far-to-near leg ordering、每腿 back/front two-pass 與 depth-write-disabled contract。
- 保留 intact-yarn shadow 與 skin receiver。
- 對照片所示的交叉腿／前後腿重疊、膝部局部透出、上部帶狀區域、膝窩／小腿與 skirt/body occlusion 做專項驗收；重疊區需同時檢查 layer ordering、skin shadow 與多層有效透射。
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
| 分離 reflection、pore transmission、fiber transmission | **採納** | 先定義輸入、能量與 compositing contract；此外將 construction-zone／panel 與 layer count 作獨立維度 |
| 保留 anisotropic GGX 並測試更寬 lobe | **採納但不直接改常數** | 現有已具備 GGX；roughness 0.55／0.45 僅作 sweep 候選 |
| 加入 isotropic GGX 混合 | **暫緩** | 先確認現有兩個 directional lobes 與 area-light mismatch，不要重複增加反射瓣 |
| LTC sheen | **暫緩作補充研究** | 幾何適用性、energy normalization、LUT 成本與樣本校準尚未證明 |
| strain-dependent porosity | **採納概念、重建模型** | 必須使用定義清楚的 fabric/yarn strain 與 knit geometry；DeepSeek placeholder 不可用；不得將 panel／reinforcement 的區域差異誤當 strain-only response |
| Beer–Lambert fiber transmission | **採納物理形式作候選** | 必須取得吸收、路徑長度、截面與染色資料；不可直接用假設直徑公式 |
| Fresnel transmission correction | **採納但重新分層** | 不同 gap/fiber path 不可共用一個無差別透射乘數 |
| footprint-consistent filtering | **採納驗收方向** | 現有四個 lanes 已有 fwidth filtering，先測不足之處 |
| 重做透明 pass／改 OIT | **不採納為預設方案** | 現有 pass 已存在；只在證實排序問題後針對性處理 |
| 照照片增加 velvet／fuzzy sheen | **不採納為預設** | 上傳圖可見細密 knit 與低光澤寬幅漸層，沒有清楚毛羽證據；LTC 仍只作補充研究候選 |
| 以單一 strain scalar 解釋所有透光帶 | **拒絕** | 照片包含明確區域邊界、可能的 panel／層疊與膝部局部透出，construction 與 deformation 必須分離 |
| 直接貼入 DeepSeek HLSL 範例 | **拒絕** | placeholders、輸入語意、ABI、blend contract 與物理量測均未完成 |

## 10. 下一步與完成條件

本輪新增的實機結果已能檢查上一輪 global detail gains 的實際視覺輸出，但尚未構成受控 A/B：

1. tests/test_general_debug3.png 顯示近距仍有可辨識的規律 knit／loop pattern；目前全 lane 共用 coverage/color gain，不能分別控制 loop/course、wale 與 slub 的視覺權重。
2. tests/test_general_debug4.png 顯示遠距 pattern 已聚合成較平滑的深灰布面，局部膝部亮斑仍存在；不能由單張圖判定它是 reflection、透射、skin response 或曲率照明。
3. 下一個 shader 方法應先拆分 lane-level amplitude，並將 periodic microstructure 的 minification 從「整組訊號乘同一 resolved scalar」改為具有正確平均值的 footprint filtering；保留獨立的低頻 wale／slub variation。此項是待實作設計，不代表本輪已修改 HLSL。
4. 先固定 viewport、相機、姿勢、曝光、光源與背景，對近／中／遠距和膝部、上部區域、腿部重疊做 matched captures。現有白色診斷背景不可拿來校準實物 transmission。
5. 未取得產品 metadata、顯微影像或受控反射／透射量測前，仍不擬合 F0、roughness、porosity、BTDF、dye spectrum，也不新增 panel／reinforcement 的實體斷言。

**完成標準：**每個可見效果可追溯到獨立模型層；每個參數有來源、單位與 uncertainty；近／中／遠距不出現明顯 alias／moire；在受控光照與背景下通過實物比較。未達成前仍是 visually guided、uncalibrated prototype。

## 11. 專案內部規格與 source 索引

- [WORK_PROMPT.txt](../../../WORK_PROMPT.txt)：固定 scope、材料優先序、白色診斷背景、HLSL gate 與測試政策。
- [IMPLEMENT_PLAN.md §8–9.1](../../IMPLEMENT_PLAN.md)：優化採納順序、HLSL 前置閘門、render pass 與 hosiery input gate。
- [IMPLEMENT_DETAIL.md §7.10](../../IMPLEMENT_DETAIL.md)：目前 shader、材質參數、C/HLSL ABI 與 render integration。
- [HOSIERY_PHYSICS_ROADMAP.md](../../HOSIERY_PHYSICS_ROADMAP.md)：物理模型與驗收目標。
- [HOSIERY_DENIER_AND_RENDERING.md](../../HOSIERY_DENIER_AND_RENDERING.md)：120D、褲襪量測、紡織外觀研究與校準限制。
- [SILK_REF.md](../../legacy/SILK_REF.md)：`silk.html` legacy source audit；不是新物理材質規範。
- [D3D_11_1_OPT_GUIDE] (legacy D3D11 guide removed; not applicable to Android)：D3D11.1／SM5.0 API、HLSL 與效能風險索引。
- [tests/compile.log](../../../../tests/compile.log)、[tests/debug.log](../../../../tests/debug.log)：目前人工 build／runtime 紀錄；數值解讀依各 scope 的實際涵蓋範圍。

## 12. 第二輪實機影像比較與渲染方法修訂（2026-12-23）

### 12.1 本輪證據與限制

- 最新 branch head：6d473c7f9765131efb4290b8716d655d69362f01。實機圖：tests/test_general_debug3.png（blob 85794b681b1634c27c42499e96325f4fd6b624d9）及 tests/test_general_debug4.png（blob dffc2607f07ef0bf576b47497215aae8009b0959）。
- 目標圖 repository PNG：ref/FZKcu4DaMAg3ag6_M.png（blob 59becd12219ee701c7e3c5fbe5c44be24b554676，4,694,379 bytes）。本輪能核實檔案與 metadata，但影像工具無法接收完整 PNG payload，因此未能在本輪重新放大檢視該 PNG 的局部像素。細節目標沿用前一輪對使用者上傳、1887×2048、sRGB WebP 副本的直接觀察；不把它冒稱為本輪 PNG crop inspection。
- 最新人工 tests/compile.log（blob 6705e27b399c4efb413d744f7380e863f1a44d4d）記錄 3,388,966 assertions、113-step serial/parallel trajectory match、jobs／wool tests、Win32 input 17/17、Debug／Release builds、19 個 SM5.0 entrypoints 與 package／PE audit。最新 tests/debug.log（blob 1187de5251f01b9824e042e21cc231d1b005afea）記錄 FL 11_1、3,761 frames、33 CPU／11 GPU metrics、4 dropped GPU samples、0 query errors 與正常 shutdown。這些是使用者最新人工紀錄；其 PASS 只涵蓋 log 實際記載的測試，不等同視覺或物理校準。

### 12.2 新實機圖可支持的觀察

- **近距圖 debug3：**畫面可辨識密集、規律、週期性較強的細紋；這證明上一輪 silkDetailCoverageGain=0.60／silkDetailColorGain=0.48 後仍保留明顯 procedural pattern。它不能證明真實 loop geometry 正確，也不能單憑這張圖斷定 aliasing，因為缺少相同相機／解析度下的 reference crop。
- **遠距圖 debug4：**細紋大多聚合成平滑、偏中性的深灰布面；膝部有局部較亮區。這與目標照片的深藍黑、低光澤、柔和寬幅亮度變化只有部分一致。膝部亮區不能直接標成 knee transmission：也可能包含 surface reflection、skin shading、curvature、pose 或曝光差異。
- **區域覆蓋不足：**兩張新圖沒有提供與目標照片相同的上部弧形深色帶、完整膝部近拍及交疊姿勢，因此本輪不能驗證 construction-zone、layer count、upper band 或 far/near compositing。
- **背景條件：**新圖使用白色 diagnostic background。這有助於觀察輪廓與透明邊界，但不是受控 backlit transmission target，也不代表最終場景背景。

### 12.3 對現行 shader 方法的修訂

現行 shaders/hosiery.hlsl 將 knit、filament、slub、wale 四個 lanes 的輸出先以共同 resolved footprint scalar 衰減，再由兩個 global gains 縮放 coverage 與 color。這種做法成本低且保留既有 ABI，但有兩個可由 source 確認的限制：

1. 不同 lanes 的訊號統計與視覺任務不同：loop/course 的週期性細節、wale 方向性、slub 非週期變化不應被當成同一個 amplitude family。
2. resolved 直接把訊號往零衰減，沒有明確區分 minified pattern 的平均 coverage／mean color 與高頻 variance；即使不再看見單個 loop，也可能使遠距平均外觀隨 footprint 改變。

後續渲染方法改為以下順序，先做模型正確性，再考慮效能：

- **Lane separation：**分別定義 loop/course、wale、slub 對 coverage 與 color 的獨立權重；不再以單一 global detail gain 同時調整所有 lanes。各權重仍是視覺係數，除非有顯微／量測資料，不命名為 porosity 或 yarn density。
- **Footprint-aware aggregation：**對週期性 lane，當一個 pixel 覆蓋多個 stitch periods 時，向其預期平均 coverage/color 收斂，而非單純將所有 signal 乘同一個 fade-to-zero。對非週期 slub，分開控制低頻 variance；對 wale，保留可見方向性但避免遠距 alias／moire。
- **Reflection separation：**保留現有 anisotropic GGX 作 surface-reflection baseline；不因遠距畫面偏灰就直接降低 roughness、提高 F0、加 isotropic lobe 或 LTC sheen。須先固定 light size／direction、exposure 與 tone mapping，否則這些參數互相補償。
- **Coverage／transmission separation：**保持 legacy baseDensity=0.966 標示為 empirical appearance term；在 radiometric contract 和材料 metadata 未建立前，不把 shader alpha 重新命名為 pore fraction，也不把 skin visible patch 直接當成 transmission measurement。
- **Construction／deformation／overlap separation：**照片上部深色帶、膝部亮區、交疊暗區各自作獨立驗收區域；construction zone、fabric strain、layer count、contact shadow 分開建模，未知構造保留 unknown。

原文件沒有修改 HLSL 或 renderer source；移入 Android branch 只作歷史研究保存，並未將其 port 成 GLSL。以上是根據現有兩張實機圖與 source audit 修訂的下一階段方法規格；需先取得 matched reference crops，再實作 lane-specific filtering，避免在缺乏可比影像時以猜測係數反覆調色。

### 12.4 下一個可驗收工作切片

1. 建立固定相機／viewport／腿部姿勢／曝光／光源／tone mapping／背景的 capture preset，至少 near、mid、far 三個距離。
2. 對同一 pose 分別保存 hosiery full-leg、thigh close-up、knee close-up、upper-band region、leg-overlap 五種 crop；對照 reference crop 時使用同一輸出尺寸與相同 crop framing。
3. 以純 shader debug views 分離 coverage、detail lane、normal／wale direction、reflection、shadow；debug view 只用於診斷，不作最終外觀。
4. 再實作 lane-specific gains 與 footprint mean/variance aggregation；保留目前 GGX、alpha blend、two-sided passes、far/near order、yarn-shadow resources 與 C/HLSL ABI，除非診斷證據指出它們是問題來源。
5. 重新跑 Debug／Release build、19 個 SM5.0 shader entries、legacy D3D11.1 runtime；同條件新圖與 GPU timing 另行驗收，不沿用本輪舊圖作 post-change PASS。
