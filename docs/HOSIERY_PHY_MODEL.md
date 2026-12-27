# HOSIERY_PHY_MODEL — 褲襪光譜物理外觀模型

- 狀態：研究模型與校準方案；不是已校準材料規格，也不是 renderer implementation。
- 研究基準：main branch 的 silk.html（檢查時 blob a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57）。
- 目標：以可量測的纖維、紗線、針織幾何與光學參數預測絲襪在不同光源、視角、伸長及觀看距離下的顏色、反射與透射，並將模型降階至即時渲染可用的形式。

## 1. 結論與模型邊界

值得建立物理光學外觀模型；但不應把它設計成每個 fragment 即時追蹤所有纖維、求解完整 Maxwell 方程或 QED。建議的架構是：

1. 以顯微影像與材料規格描述單絲、紗線與針織線圈。
2. 在離線階段，以 Maxwell-based scattering、適用的幾何光學近似及實測資料取得纖維／紗線的光譜散射。
3. 將單絲的反射、透射和多重散射分層聚合到紗線，再聚合到針織網布；明確分開「穿過線圈孔隙」與「穿過纖維／紗線本體」兩種光路。
4. 將結果降階為光譜 BSDF／BTDF、方向性參數、孔隙／覆蓋統計及少量查找表，供即時 GPU shader 使用。
5. 在最終色彩轉換之前先積分光譜；依 CIE 標準觀察者及顯示器色彩管理轉換為 RGB。

這確實有機會大幅降低對高解析度、手工繪製的線圈／反光貼圖的依賴，但不等於完全不需要貼圖：染料不均、纖維粗細變動、紗線 slub、針織瑕疵、接縫、磨損及個別樣本差異仍是空間變化資料。可將可由幾何推導的規律微結構改為 procedural／parametric representation，把貼圖保留給無法由少量材料參數預測的殘差。

物理模型也不會自動產生正確外觀。沒有目標黑色褲襪的組成、結構、光譜量測與伸長資料時，只能稱為 physics-based but uncalibrated model，不能稱為真實 120D 褲襪的精確模擬。

## 2. 物理量：不是一個「物理 RGB」

RGB 是在特定觀察者、光源、相機／顯示器及色彩轉換條件下的三刺激表示，不是材料本身完整的光學性質。具有不同光譜反射率的兩種材料，在某個光源下可能得到相同 RGB（metamerism）；更換光源後便可能分離。因此若目標是跨光源、背景及視角預測，材料端應保存光譜響應，而不是只保存一個 base RGB。

### 2.1 光譜光學常數

以波長 λ 表示光譜（在真空中的波長記作 λ₀），單絲材料的複數折射率可寫為：

$$\tilde n(\lambda)=n(\lambda)+i\kappa(\lambda).$$

其中 n 控制相位傳播／折射，κ 是消光係數。對均勻、線性、非磁性吸收介質，強度的 Beer–Lambert absorption coefficient 為：

$$\mu_a(\lambda)=\frac{4\pi\kappa(\lambda)}{\lambda_0}.$$

這個式子只描述均勻介質內的吸收衰減，不是整根紗線的散射模型。真實單絲還需考慮截面形狀、表面粗糙、染料分布、內部非均勻性、纖維排列及 Fresnel interface。不能在沒有材料資料時，假定所有 nylon／polyamide 都有同一組 n(λ)、κ(λ)。

### 2.2 波動尺度與近似選擇

單絲截面半徑為 a 時，可先用 size parameter 判斷波動效應的重要程度：

$$x=\frac{2\pi a}{\lambda_0}.$$

- x 約為 1 或更小時，繞射、相位與截面形狀會強烈影響散射；應使用適當的 cylinder／T-matrix 解，或以 FEM／FDTD 等方法解 Maxwell equations。
- x 很大時，可評估以幾何光學處理局部反射／折射，再加上繞射或經量測校準的散射近似。
- 中間區域不能只由「纖維看起來很細」判斷；應以實際單絲直徑、波長、複數折射率及模型誤差選擇 solver。

Yamada 與 Kurosaki 的纖維集合體研究以單纖維表面鏡面反射及 Fraunhofer diffraction 建立大 size parameter 的近似，並與 exact solutions 比較；其論文報告該近似在文中模型條件下，當 size parameter 大於 50 且 absorption index 大於 0.1 時有用。這是特定近似的適用條件，不是任何絲襪纖維都能直接套用的通用分界。[參考文獻 2]

## 3. 開孔針織物的光傳輸

絲襪不是完整、均勻、無孔的薄塑膠片。光到達觀察者的主要路徑至少有兩類，兩者的物理意義不可混在同一個 alpha。

### 3.1 孔隙路徑

光穿過相鄰線圈／紗線之間的開口，與後方的皮膚、衣物或背景互動，再進入觀察者方向。此路徑取決於：

- course／wale 密度、stitch length、線圈形狀及紗線直徑；
- 穿著伸長及局部變形；
- 觀察方向、入射方向、腿部曲率和 pixel footprint；
- 後方皮膚／背景的光譜反射與陰影。

孔隙比例不是單由 denier 決定，也不必等於一張 UV alpha map 的灰階平均值。

### 3.2 纖維／紗線路徑

光入射到紗線後可能在纖維表面反射、進入纖維後折射與吸收、由其他纖維散射、在紗束內多次反射，最後返回入射側或穿出另一側。反射、纖維本體透射與紗束內多重散射應由其光學參數及幾何共同決定。

若以從正面觀察的兩側傳輸模型表示，可寫為：

$$L_o^+(\lambda,\omega_o)=\int_{\Omega^+}f_r^{++}(\lambda,\omega_i,\omega_o)L_i^+(\lambda,\omega_i)|n\cdot\omega_i|\,d\omega_i+\int_{\Omega^-}f_t^{-+}(\lambda,\omega_i,\omega_o)L_i^-(\lambda,\omega_i)|n\cdot\omega_i|\,d\omega_i.$$

f_r 是同側反射 kernel（spectral BSDF）；f_t 是由背側傳至正側的透射 kernel（spectral BTDF）。上式採用包含介質折射率／radiance convention 因子的 BTDF 定義；實作時必須固定 convention，不能混用不同來源的 BTDF 而漏掉 Jacobian 或折射率因子。若要描述後方皮膚，L_i^- 應是已由皮膚材質與場景光照形成、朝向絲襪的背側 radiance，而不是任意指定的膚色 RGB。

第一階段可以採用低階面積混合作近似：

$$L_o(\lambda)\approx\phi_{\mathrm{open}}L_{\mathrm{behind}}(\lambda)+(1-\phi_{\mathrm{open}})L_{\mathrm{yarn}}(\lambda).$$

但 φ_open 是投影至觀察方向及 pixel footprint 的有效開口比例；它會隨變形、方向、視角與線圈遮蔽而變。L_yarn 也不能只是固定黑 RGB，必須包含紗線自身的光譜反射與透射。此混合式是降階起點，不是完整解。

### 3.3 能量與互易性檢查

對被動、無發光材料，固定波長與入射方向後，對所有出射方向積分的反射能量與透射能量不得超過入射能量；差額由吸收等機制解釋。數值模型應做 energy conservation 與 reciprocity checks。這些條件是對角度積分後的能量的約束，不是要求每個方向的 BSDF／BTDF 數值相加等於 1。

## 4. 分層幾何與光學模型

| 層級 | 必要幾何／材料輸入 | 要產生的物理量 |
|---|---|---|
| Fiber | 單絲截面、半徑、表面形貌、材料與染料、n(λ)／κ(λ) | 光譜 Fresnel reflection、折射、吸收、角度散射及必要時偏振響應 |
| Ply／yarn | filament count、DPF、纖維方向分布、捻度／包覆結構、packing、紗線半徑與截面 | 紗線反射／透射、各向異性、多重散射、自遮蔽 |
| Knit | stitch topology、loop curve／長度、course／wale pitch、接觸與孔隙幾何 | 開口投影比例、紗線可見性、線圈自遮蔽、方向性 |
| Deformation | 物理 solver 的 deformation gradient F、course／wale 方向伸長及 shear | 更新線圈間距、紗線方向、孔隙率、幾何與光學統計 |
| Pixel／scale | view、light、pixel footprint、可見微結構分布 | 積分後的 spectral BSDF／BTDF、有效 roughness／visibility 與穩定遠景外觀 |

纖維→ply→yarn 的分層聚合已有可借鑑的 cloth shading 研究。Zhu 等人使用 dual-scattering 理論解析聚合 fiber-level light simulation，以較有效率的方式得到 ply／yarn shading。[參考文獻 4] Aliaga 等人的纖維模型則把單纖維散射連結到低層級光學及幾何參數，並與真實 yarn scattering measurements 比較。[參考文獻 3]

針織幾何可以另以參數化 stitch／loop 表示，而不必在所有觀看距離建立完整三維單絲。Khattar 等人的 knitted-fabric 模型以參數化曲線表達 stitch，並在不同尺度聚合幾何與 visibility；它提供的是幾何／多尺度表示方向，不是已校準的絲襪光譜材質模型。[參考文獻 5]

## 5. 從光譜到人眼與顯示器

對同一觀察方向，將出射光譜 radiance 轉換為 CIE XYZ 的概念式為：

$$X=k\int L_o(\lambda)\bar{x}(\lambda)\,d\lambda,\qquad Y=k\int L_o(\lambda)\bar{y}(\lambda)\,d\lambda,\qquad Z=k\int L_o(\lambda)\bar{z}(\lambda)\,d\lambda.$$

其中 x̄、ȳ、z̄ 是所選 CIE standard observer 的 colour-matching functions；k 依採用的 photometric／colorimetric normalization 而定。應先對光源與材質傳輸後的光譜求積分，再進行 XYZ→目標 RGB space、tone mapping 及 display color management。CIE 公開的 1931 2° 標準觀察者資料提供 1 nm 間隔的 colour-matching functions，來源為 CIE 018:2019 Table 6。[參考文獻 6]

低成本實作不一定需要逐一追蹤 1 nm 波段。可將材料光譜壓縮成一組 spectral basis 或少數經量測選出的 bands，再預計算／擬合光譜 BSDF／BTDF 查找表；basis 維度必須以 held-out samples 的光譜與色差誤差決定，不能先任意固定成某個頻帶數。若只有 RGB 照片，光譜反射率重建並不唯一，不能把推測的 spectrum 當成量測值。

## 6. 為何不需要把 QED 放進每個 pixel

本題的核心是普通寬頻照明下，染色高分子纖維與開孔針織結構對可見光的反射、散射、吸收與透射。宏觀材料以實測或估計的複數折射率／吸收係數描述，再用 Maxwell equations 求解纖維尺度的電磁場，已能處理所需的 Fresnel effect、diffraction、interference 及 scattering。材料的電子量子結構確實在更底層決定其介電響應；但對本渲染模型而言，這個線性光學響應已由量測或材料資料中的 n(λ)、κ(λ) 表達，不必在每個 pixel 重新求解電子或光子量子態。

需要分清楚三件事：

1. **Maxwell field solver** 保留相位，可以在局部纖維／線圈尺度計算波動干涉。
2. **Radiative transfer／Monte Carlo path tracing** 通常在強度／radiance 層級處理大量散射事件；它不是逐條量子機率幅路徑積分。
3. **Quantum optics／QED** 描述量子化電磁場與光子統計等效應；一般絲襪在普通照明下的渲染，並不需要追蹤單光子 probability amplitude。除非研究對象涉及相干光、非線性光學、螢光發射或光子統計等額外現象，否則引入 QED 不會補足缺少的纖維尺寸、染料光譜或針織資料。

因此合理做法是：局部微結構需要波動精度時用 Maxwell solver；當光在大量隨機纖維／紗線間傳輸，且觀察量是一般視覺強度時，將局部解轉換為散射係數／相函數／BSDF-BTDF，再用 radiative transfer 或 Monte Carlo 聚合。這比在即時 renderer 中全域使用量子光學模型更符合測量量與計算成本。

## 7. 減少貼圖需求的實際架構

建議採離線高精度、執行期降階的 hybrid pipeline：

1. **樣本描述**：保存材料、單絲與針織幾何資料，以及每項資料的來源、單位、不確定度與校準狀態。
2. **Fiber lookup generation**：依波長、入射／觀察方向、纖維截面與方向，使用 Maxwell solver 或經驗證的近似取得散射資料。
3. **Yarn aggregation**：把纖維散射聚合成 ply／yarn 的光譜響應；處理 filament packing、多重散射及方向分布。
4. **Knit aggregation**：以 parametric loop／stitch geometry 求孔隙可見性、coverage、self-shadowing 及背後材質透射；以實際 deformation state 更新幾何。
5. **Scale reduction**：對 pixel footprint 積分 subpixel loop／fiber 的可見性、方向及散射分布；近景可顯示參數化微幾何，中遠景改用預積分查找表／統計模型。
6. **Color output**：將有效光譜 radiance 積分成 XYZ，再依 renderer 的 output color space 與 display transform 輸出。

像素尺度的基本目標是對 pixel footprint 內的 radiance 做加權積分，而不是單純把高頻 albedo／alpha 貼圖 mipmap 化。若微結構低於一個 pixel，應平均其可見性與散射分布，不能因線圈從畫面消失便把能量或透射路徑一併丟掉。需要保留的 residual texture 僅包括幾何模型無法預測的局部差異，例如染色不均、slub、磨損與樣本瑕疵。

Khattar 等人 2026 年的 knitted-fabric 研究可作為 surface-based parametric stitch 與多尺度 footprint aggregation 的參考；「texture-free」應理解為不依賴傳統大型 knit texture maps 或完整顯式纖維幾何，並非不需要任何材料參數、微幾何表示或空間資料。Aliaga 與 Zhu 的研究則可作為 fiber scattering 與 yarn aggregation 的參考。三者的研究對象涵蓋一般紡織纖維／布料／針織物，不能未經量測就宣稱其參數已適用於薄型黑色絲襪。

## 8. 必要校準資料與驗證

### 8.1 材料與幾何資料

目標應是同一批、明確記錄的黑色褲襪實物，而不是從商品照片反推全部參數。至少取得：

- 纖維／紗線材質、尼龍或 polyamide 類型、染料、elastane 是否存在及其結構位置；
- 每組 ground／cover／inlaid yarn 的 linear density、總 filament count、DPF、截面與包覆／合股結構；
- relaxed 與指定雙軸伸長狀態下的顯微影像、scale calibration、course／wale density、stitch length、紗線直徑／厚度、面密度；
- 由顯微影像或 micro-CT（若可行）取得的 loop geometry、開口面積、紗線遮蔽及方向分布；
- 每項值的儀器、試樣批次、溫濕度、方向、伸長狀態、重複次數及 uncertainty。

### 8.2 光學量測

- 以 spectrophotometer／integrating sphere 量測已知光源、波長、背板與伸長條件下的 spectral reflectance、hemispherical transmittance。
- 以 gonioreflectometer 及適當透射幾何量測 angle-resolved reflectance／transmittance，以建立 BRDF／BTDF 或可識別的低維方向性參數。
- 至少比較黑、白及 skin-like backing；另記錄光源光譜、入射角、觀察角、偏振（若量測設備支援）、曝光及儀器幾何。
- 量測裸樣與穿著式腿模外觀時，分別記錄 fabric-only transmission 與「穿過絲襪、由皮膚反射、再離開絲襪」的整體觀察量。兩者不是同一測量。

Morooka 等人直接以可調入射角／觀察角的影像裝置研究褲襪腿部細針織布，顯示反射點分布與強度會受到 yarn structure、入射及接收角影響；該實驗可作為本專案角度量測設計的直接褲襪證據，但不能提供本專案黑色 120D 的通用 BRDF。[參考文獻 1]

### 8.3 驗收項目

1. 能量守恆、互易性、數值收斂，以及光譜／角度查找表的插值穩定性。
2. 與實測樣本比較 spectral reflectance、transmittance、角度分布及 CIE XYZ／色差；訓練／擬合樣本與 held-out validation samples 分開。
3. 同一樣本在放鬆、縱向／橫向伸長、斜視角、不同背景與近／中／遠距離下的比較。
4. 視覺檢查反光帶、ring-like periodicity、孔隙閃爍、遠景 aliasing 及皮膚接觸陰影；同時檢查資料是否過度依賴殘差貼圖。
5. 量測 CPU／GPU time、lookup memory、texture bandwidth 及不同解析度成本，證明減少貼圖後沒有將成本轉移成更昂貴的 shader。

## 9. silk.html（main）的現況審計

本節只描述檢查時 main/silk.html 的實際程式，不把其他 branch 的舊 shader 或 Android 規畫誤稱為 main implementation。

| 程式位置／識別符 | 目前近似方式 | 物理限制 |
|---|---|---|
| wardrobe／fabric 初值 | plain black hosiery；fabric.denier=20、elastic=65 | 這是 main HTML UI 初值；不能與 Android branch 的 120D 固定目標混為一談 |
| knitDetail() | 由 uv*vec2(242,660)、週期 band、filament path、Gaussian-like profile、slub noise 合成線圈細節；以 fwidth 降低低於像素尺度的訊號 | 週期參數是視覺控制值，並非由實測針織幾何推導；局部訊號衰減也不等於整個 BSDF／BTDF 的 footprint integration |
| fiberRetention()、density | 1/(1+2.65*clamp(extension,0,5))、base=.246+.0060*denier，再疊加 knit／slub／loops 等訊號 | 經驗式；denier 不足以決定孔隙、覆蓋率或吸收係數；extension 不是經校準材料應變的替代量 |
| stripReflection() | 將 half-vector 投影到 wale／course tangent，透過 Gaussian-like lobe 及數個人工 RGB 項產生方向性亮帶 | 可用作外觀近似，但不是以光譜複數折射率或量測 BRDF 擬合的介電反射模型；也沒有完整多重散射 |
| patterned／openCoverage() | 網眼／蕾絲模式取樣 yarnTile，並用 denier 及 UV repeat 調整 coverage；plain black 預設不走 patterned map 分支 | tile 的 coverage 不是由目標絲襪的實測線圈幾何及變形場推導 |
| transparent:true、density*intact | 以 fragment alpha 混合表現薄層與完整性；integrity canvas 初始為白色 | alpha 是 raster compositing 權重，不等於光譜 BTDF、孔隙率或透過纖維本體的光能 |
| yarnShadows | 以獨立 1024² depth／coverage render target 近似紗線投影陰影 | 是 shadow pass，不是透射光譜或紗束內多重散射的求解 |

因此，silk.html 已經具備不少可保留的微結構與各向異性視覺線索；問題不是「完全沒有纖維／線圈模型」，而是部分經驗訊號同時控制顏色、alpha、反光與密度，卻沒有一組由同一份實測結構和光譜量測約束的材料參數。下一代模型應保留其可用的 parametric geometry、wale/course orientation 及互動變形資訊，逐步替換未校準的 optical heuristics，而不是把目前畫面公式直接宣稱為物理模型。

## 10. Denier 與專案參數的限制

Denier 是質量線密度，不是纖維直徑、單絲數、厚度、面密度、孔隙率、覆蓋率、黑色吸收率或 alpha。若目標材料的總紗線標示為 120D，其名目線質量密度為：

$$\lambda_m=\frac{120\ \mathrm{g}}{9000\ \mathrm{m}}=1.333333\ldots\times10^{-5}\ \mathrm{kg/m}.$$

這只給出每單位紗線長度的質量；仍需 filament count／DPF、材料密度、截面、紗線結構、course／wale 密度、stitch length 及伸長狀態才能描述布面幾何。elastic=65 是 HTML 的 UI 設定值，不是 65% elastane、Young's modulus、光學透射係數或物理 constitutive parameter。

專案 scope 若固定 120D，必須把它保留為 declared_yarn_denier metadata，再依供應商資料與測量結果建立實際 fiber/yarn/knit inputs。不得直接把 120 代入 alpha 或吸收模型。

## 11. 研究依據與來源

以下研究均為期刊論文，所列作者、標題及出版資料已依出版者／學術資料庫頁面核對。期刊審查資訊亦列出官方政策來源；標準色彩資料則引用 CIE 官方資料集，而非冒稱為期刊論文。

1. **Hideo Morooka, Kiyohito Wakashima, Yoichi Matsumoto, Harumi Morooka (1999).** “Reflective Properties of Pantyhose Cloth as Analyzed by an Image Analysis System.” *Textile Research Journal*, 69(1), 68–74. DOI: [10.1177/004051759906900111](https://doi.org/10.1177/004051759906900111). [SAGE publisher page](https://journals.sagepub.com/doi/10.1177/004051759906900111). 直接研究褲襪腿部細針織布的反射，檢查 yarn structure、入射角、接收角與反射點分布。SAGE 官方作者指引明載本刊採 double-anonymized peer review，且一般稿件須有兩份 independent reviews 才可進入 revise／accept 決策（Letters to the Editor 例外）：[Textile Research Journal – Submission Guidelines / Peer Review Policy](https://journals.sagepub.com/author-instructions/trj)。

2. **Jun Yamada, Yasuo Kurosaki (1993).** “Radiation Transfer in Fibrous Media with Large Size Parameters.” *Transactions of the Japan Society of Mechanical Engineers Series B*, 59(566), 3187–3194. DOI: [10.1299/kikaib.59.3187](https://doi.org/10.1299/kikaib.59.3187). [J-STAGE publisher page](https://www.jstage.jst.go.jp/article/kikaib1979/59/566/59_566_3187/_article/-char/en). 研究纖維散射與大 size-parameter 近似；J-STAGE 將該 Series B 期刊標示為 peer-reviewed。

3. **Carlos Aliaga, Carlos Castillo, Diego Gutierrez, Miguel A. Otaduy, Jorge Lopez-Moreno, Adrian Jarabo (2017).** “An Appearance Model for Textile Fibers.” *Computer Graphics Forum*, 36(4), 35–45. DOI: [10.1111/cgf.13222](https://doi.org/10.1111/cgf.13222). [Wiley publisher page](https://onlinelibrary.wiley.com/doi/10.1111/cgf.13222). 將纖維散射與低層級光學、幾何及製造參數連結，並以真實紗線散射量測比較。

4. **Junqiu Zhu, Zahra Montazeri, Jean-Marie Aubry, Ling-Qi Yan, Andrea Weidlich (2023).** “A Practical and Hierarchical Yarn-based Shading Model for Cloth.” *Computer Graphics Forum*, 42(4), e14894. DOI: [10.1111/cgf.14894](https://doi.org/10.1111/cgf.14894). [Wiley publisher page](https://onlinelibrary.wiley.com/doi/10.1111/cgf.14894); [NVIDIA Research author/project page](https://research.nvidia.com/labs/rtr/publication/weidlich2023hierarchical/). 使用 dual-scattering 將 fiber-level light simulation 聚合至 ply／yarn shading。

5. **Apoorv Khattar, Jean-Marie Aubry, Ling-Qi Yan, Zahra Montazeri (2026).** “A Texture-Free Multi-Scale Model for Surface-Based Rendering of Knitted Fabrics.” *Computer Graphics Forum*, 45(2), e70356. DOI: [10.1111/cgf.70356](https://doi.org/10.1111/cgf.70356). [Eurographics Digital Library paper record](https://diglib.eg.org/items/0be71589-7d03-4135-b6e3-359634627d99). 以參數化 stitch curves 和多尺度幾何／可見性聚合處理 knitted-fabric appearance；不代表絲襪光譜參數已校準。

6. **CIE (2019).** “Colour-matching functions of CIE 1931 standard colorimetric observer.” International Commission on Illumination, DOI: [10.25039/CIE.DS.xvudnb9b](https://doi.org/10.25039/CIE.DS.xvudnb9b). [CIE dataset](https://www.cie.co.at/datatable/cie-1931-colour-matching-functions-2-degree-observer). CIE 官方資料集，提供 1 nm wavelength steps 的 1931 2° observer colour-matching functions。

7. **Computer Graphics Forum peer-review policy.** Eurographics 官方投稿指引說明該刊採 referee panel：[Preparing and Submitting a Paper — Refereeing the Paper](https://www.eg.org/wp/eurographics-publications/guidelines/preparing-and-submitting-a-paper/)。此政策用於核實參考文獻 3–5 所屬期刊的審稿制度。
