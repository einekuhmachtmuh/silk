# HOSIERY_PHY_OPTICS_MODEL — 褲襪光譜物理光學外觀模型

- 範圍提醒：本文件只涵蓋褲襪的光學／外觀模型，不建立材料拉伸、穿著預應變、接觸、摩擦、碰撞或布料動力學模型；機械模型另見 [HOSIERY_PHY_MECH_MODEL.md](HOSIERY_PHY_MECH_MODEL.md)。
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

### 2.1 從 Maxwell 方程到複數折射率

先固定模型假設：材料在局部尺度上是線性、均勻、各向同性、非磁性介質；沒有自由電流與自由電荷；採用時間因子 $`e^{-i\omega t}`$。介電響應可寫成 $`\mathbf D=\epsilon_0\mathbf E+\mathbf P`$、$`\mathbf P=\epsilon_0\chi^{(1)}(\omega)\mathbf E`$，故 $`\epsilon_r(\omega)=\epsilon(\omega)/\epsilon_0=1+\chi^{(1)}(\omega)`$。複數 susceptibility 把材料在該頻率下的線性極化響應封裝進連續介質係數；它仍須由材料資料或量測取得。令真空介電常數、磁導率分別為 $`\epsilon_0`$、$`\mu_0`$，真空波數為 $`k_0=\omega/c=2\pi/\lambda_0`$，其中 $`\lambda_0`$ 是真空波長。

無源 Maxwell 方程為：

$$\nabla\times\mathbf E=i\omega\mu_0\mathbf H,\qquad\nabla\times\mathbf H=-i\omega\epsilon\mathbf E.$$

對第一式取旋度，再代入第二式：

$$\nabla\times(\nabla\times\mathbf E)=\omega^2\mu_0\epsilon\mathbf E.$$

定義相對介電常數 $`\epsilon_r=\epsilon/\epsilon_0`$，並在非磁性假設 $`\mu_r=1`$ 下定義複數折射率 $`\tilde n^2=\epsilon_r`$，便得到均勻介質中的電場波動方程：

$$\nabla\times(\nabla\times\mathbf E)-k_0^2\tilde n^2\mathbf E=0.$$

令 $`\tilde n=n+i\kappa`$，其中 $`n`$、$`\kappa`$ 均為實數且被動吸收介質取 $`\kappa\geq0`$。沿 z 傳播的平面波解可寫成 $`\mathbf E(z,t)=\mathbf E_0e^{ik_0(n+i\kappa)z}e^{-i\omega t}`$。分離實部與虛部後，振幅因子為 $`e^{-k_0\kappa z}`$；因時間平均強度正比於電場振幅平方，故：

$$I(z,\lambda)=I(0,\lambda)e^{-2k_0\kappa(\lambda)z}=I(0,\lambda)e^{-\mu_{a,f}(\lambda)z}.$$

比較指數係數，即得：

$$\mu_{a,f}(\lambda)=2k_0\kappa(\lambda)=\frac{4\pi\kappa(\lambda)}{\lambda_0}.$$

這裡的 $`\mu_{a,f}`$ 單位是 $`\mathrm{m}^{-1}`$，描述均勻纖維材料內沿實際光程的 bulk absorption；下標 f 用來區分它與紗束的有效 transport coefficient。它不是反射率、透射率，也不是有限纖維段的吸收截面。對非磁性、各向同性介質，平均體積吸收功率密度可寫成 $`q_{\mathrm{abs}}=\frac{\omega\epsilon_0}{2}\Im(\epsilon_r)|\mathbf E|^2`$，單位為 $`\mathrm{W\,m}^{-3}`$；對纖維體積積分才得到該 Maxwell 場解下的吸收功率。若採用相反的時間相位慣例，複數折射率虛部的符號也會相反，但可觀測的衰減率仍須為正。實際纖維的 $`n(\lambda)`$、$`\kappa(\lambda)`$ 取決於 polymer chemistry、dye、溫度及材料狀態，不能由「nylon」或 denier 單獨決定。若拉伸取向造成可量測的 birefringence／anisotropy，scalar $`\tilde n`$ 假設便不成立，必須改用 tensor dielectric response，並保留 polarization dependence。

### 2.2 從纖維邊界值問題到散射量

上式只處理均勻纖維內部的傳播。纖維外部與內部具有不同的複數介電常數；入射電磁場到達纖維表面時，必須同時滿足 Maxwell boundary conditions：界面兩側切向電場與切向磁場連續（沒有額外表面電流／磁流時）。因此，給定纖維截面、複數介電常數、入射方向、偏振及波長後，求解前述 Maxwell 方程與界面條件，才會得到反射、折射、繞射及遠場散射。

若截面近似圓形且纖維足夠長，可採 infinite-cylinder scattering 解；截面或材料更複雜時，可考慮 T-matrix、FEM 或 FDTD。求解結果應轉成可量測的 differential scattering cross section、吸收／散射 cross section，或在指定入射與出射方向下的散射核。這一步把「電磁場」轉成「光如何離開單根纖維」；尚未包含多根纖維在紗束中的遮蔽、接觸與多重散射。對長度 $`\ell`$ 的有限纖維段，令 $`P_{\mathrm{abs}}`$、$`P_{\mathrm{sca}}`$ 分別為吸收與所有出射方向散射的時間平均功率，令 $`I_{\mathrm{inc}}`$ 為入射 irradiance，則三維截面 $`C_{\mathrm{abs},f}=P_{\mathrm{abs}}/I_{\mathrm{inc}}`$、$`C_{\mathrm{sca},f}=P_{\mathrm{sca}}/I_{\mathrm{inc}}`$ 的單位為 $`\mathrm{m}^2`$。對長圓柱近似，改用 per-unit-length 截面 $`c_{\mathrm{abs},f}=P_{\mathrm{abs}}/(I_{\mathrm{inc}}\ell)`$、$`c_{\mathrm{sca},f}=P_{\mathrm{sca}}/(I_{\mathrm{inc}}\ell)`$，單位為 $`\mathrm m`$；第 6 節會以纖維總長度密度將它們轉成紗束體積係數。截面依賴纖維方向、偏振、波長及截面形狀，不能與 $`\mu_{a,f}`$ 混為一談。

在局部界面可近似為平面、且兩側為均勻介質時，Maxwell boundary conditions 會導出 Fresnel amplitude coefficients。以 s polarization 為例，令入射介質折射率為 $`n_1`$、纖維介質為 $`\tilde n_2`$，入射角與透射角為 $`\theta_i`$、$`\theta_t`$，則：

$$r_s=\frac{n_1\cos\theta_i-\tilde n_2\cos\theta_t}{n_1\cos\theta_i+\tilde n_2\cos\theta_t},\qquad t_s=\frac{2n_1\cos\theta_i}{n_1\cos\theta_i+\tilde n_2\cos\theta_t}$$

$$T_s=\frac{\Re(k_{z2})}{k_{z1}}|t_s|^2=\frac{\Re(\tilde n_2\cos\theta_t)}{n_1\cos\theta_i}|t_s|^2.$$

其中角度由 Snell relation $`n_1\sin\theta_i=\tilde n_2\sin\theta_t`$ 決定；吸收介質中 $`\theta_t`$ 一般可為複數。上述係數可由切向邊界條件直接推出：令 $`k_{z1}=k_0n_1\cos\theta_i`$、$`k_{z2}=k_0\tilde n_2\cos\theta_t`$，電場連續給出 $`1+r_s=t_s`$，磁場連續給出 $`k_{z1}(1-r_s)=k_{z2}t_s`$；解聯立式即得到前述 $`r_s,t_s`$。反射率為 $`R_s=|r_s|^2`$。透射功率必須比較 time-averaged Poynting flux 法向分量；平面波的該分量正比於 $`\Re(k_z)|E|^2/(\omega\mu_0)`$，故在入射側無吸收且兩側磁導率相同時：所以 $`|t_s|^2`$ 一般不是透射功率率；吸收介質中須選取沿透射方向衰減的波數分支。若入射側也吸收或兩側磁導率不同，應直接由完整 Poynting flux 計算。這個 Fresnel 解只處理局部界面；有限曲率、繞射及纖維內多次反射仍須回到 cylinder／full-wave problem。p polarization 有不同的切向場條件，不能共用 s polarization 係數。若纖維表面曲率半徑與波長同量級，局部平面 Fresnel approximation 不足以描述整體繞射，應回到 cylinder／full-wave scattering problem。

### 2.3 波動尺度與近似選擇

對特徵半徑為 $`a`$ 的纖維截面，定義無因次 size parameter：

$$x=\frac{2\pi a}{\lambda_0}.$$

它是截面尺度與真空波長之比的量級指標；若以直徑 $`d=2a`$ 表示，則 $`x=\pi d/\lambda_0`$。它本身不是誤差界，也不存在對所有截面、折射率與偏振都成立的單一 solver 分界。

- $`x`$ 不大時，波動、繞射、相位及截面形狀通常不可忽略；應使用適當的 cylinder／T-matrix 解，或 FEM／FDTD。
- $`x`$ 很大時，可評估以幾何光學處理局部反射／折射，再以繞射修正或量測校準的散射近似補足波動效應。
- 中間區域應比較候選 solver 與高精度解／實測的誤差，而不是只憑「纖維看起來很細」選擇方法。

Yamada 與 Kurosaki 的纖維集合體研究以單纖維表面鏡面反射及 Fraunhofer diffraction 建立大 size parameter 的近似，並與 exact solutions 比較；其報告的 size parameter 大於 50、absorption index 大於 0.1，是該論文模型與誤差條件下的適用範圍，不是所有 hosiery fibers 的通用分界。[參考文獻 2]

## 3. 開孔針織物的光傳輸

絲襪不是完整、均勻、無孔的薄塑膠片。光到達觀察者的主要路徑至少有兩類：觀察光線穿過線圈孔隙，或穿過紗線覆蓋區。後者還包含纖維內部吸收／散射；像素層級可混合兩類路徑，但其物理參數不能合併成同一個 alpha。

### 3.1 孔隙路徑

光穿過相鄰線圈／紗線之間的開口，與後方的皮膚、衣物或背景互動，再進入觀察者方向。此路徑取決於：

- course／wale 密度、stitch length、線圈形狀及紗線直徑；
- 穿著伸長及局部變形；
- 觀察方向、入射方向、腿部曲率和 pixel footprint；
- 後方皮膚／背景的光譜反射與陰影。

孔隙比例不是單由 denier 決定，也不必等於一張 UV alpha map 的灰階平均值。它隨視線方向、變形後 loop geometry、腿部曲率、遮蔽及 pixel footprint 改變。

### 3.2 纖維／紗線路徑

光入射到紗線後可能在纖維表面反射、進入纖維後折射與吸收、由其他纖維散射、在紗束內多次反射，最後返回入射側或穿出另一側。反射、纖維本體透射與紗束內多重散射應由其光學參數及幾何共同決定。必須區分單纖維 bulk absorption ⟪\mu_{a,f}⟫、單纖維幾何截面 ⟪C_{\mathrm{abs},f}⟫／⟪c_{\mathrm{abs},f}⟫，以及將纖維群 homogenize 後紗束的 ⟪\mu_{a,\mathrm{eff}}⟫、⟪\mu_{s,\mathrm{eff}}⟫；這些量的定義域和單位不同，不能直接互換。

### 3.3 從微分入射能量導出雙側 rendering equation

先定義幾何與方向慣例，否則透射項的正負號與 cosine factor 容易混亂。令局部表面法線 $`\mathbf n`$ 指向正側 $`+`$；$`\omega_i`$ 一律表示「由外部指向表面」的 incoming propagation direction，$`\omega_o`$ 表示「由表面離開」的 outgoing direction。$`\Omega_+`$、$`\Omega_-`$ 分別表示從正側、背側入射的方向集合；兩側 cosine factor 都寫成 $`|\mathbf n\cdot\omega_i|`$。

光譜 radiance $`L_i(\lambda,\omega_i)`$ 穿過面積 $`dA`$、由立體角 $`d\omega_i`$ 入射時，其微分光譜功率為 $`d\Phi_i=L_i|\mathbf n\cdot\omega_i|dA\,d\omega_i`$。對線性、elastic scattering（波長不變）且已對 polarization 作適當平均的 radiance 模型，定義 kernel 使微小入射束造成 $`dL_o=fL_i|\mathbf n\cdot\omega_i|d\omega_i`$；由兩側入射束疊加，得到：

$$L_o^+(\lambda,\omega_o)=\int_{\Omega_+}f_r^{++}(\lambda,\omega_i,\omega_o)L_i^+(\lambda,\omega_i)|\mathbf n\cdot\omega_i|\,d\omega_i+\int_{\Omega_-}f_t^{-+}(\lambda,\omega_i,\omega_o)L_i^-(\lambda,\omega_i)|\mathbf n\cdot\omega_i|\,d\omega_i.$$

此式不是額外假設「反射與透射互不作用」；它是線性、elastic scattering（波長不變）下，將兩側入射方向的線性響應分別積分後相加。$`f_r^{++}`$ 是正側入射至正側出射的 spectral BSDF；$`f_t^{-+}`$ 是背側入射至正側出射的 spectral BTDF。依本式定義，兩 kernel 的單位為 ⟪\mathrm{sr}^{-1}⟫；折射率、方向映射及 radiance transport convention 所需因子均納入 ⟪f_t^{-+}⟫。若使用不同文獻的 BTDF convention，必須先轉換其 Jacobian／折射率因子，不能直接代入。若改用其他文獻的 BTDF convention，必須先轉換其 Jacobian／折射率因子，不能直接代入。若材料有 fluorescence 等 wavelength conversion，則 kernel 必須同時依賴入射波長與出射波長，不能使用此處的 elastic form。

$`L_i^-`$ 是由背側場景（例如皮膚）形成、朝向絲襪入射的 radiance；皮膚的反射已包含在背側場景解中。這個透射項因而不是把膚色 RGB 直接加到絲襪顏色，而是把背側入射光經絲襪傳輸後的方向性貢獻算入。

### 3.4 從 pixel footprint 積分導出開孔混合近似

令 $`A_p`$ 為一個 pixel 對應到布面上的 footprint，$`W(\mathbf x)\geq0`$ 為該 pixel 的重建／濾波權重（包含 surface-to-pixel projection Jacobian 與 pixel reconstruction filter），並令 $`\chi_{\mathrm{open}}(\mathbf x)`$ 在投影光路確實穿過線圈孔隙時為 1，否則為 0。pixel radiance 是 footprint 內 radiance 的加權平均：

$$L_p(\lambda)=\frac{\int_{A_p}W(\mathbf x)L_o(\mathbf x,\lambda)\,dA}{\int_{A_p}W(\mathbf x)\,dA}.$$

定義有效開孔比例，並令 ⟪A_o⟫、⟪A_c⟫ 分別是 footprint 中視線穿過孔隙與紗線覆蓋的互斥子區域：

$$\phi_{\mathrm{open}}=\frac{\int_{A_p}W(\mathbf x)\chi_{\mathrm{open}}(\mathbf x)\,dA}{\int_{A_p}W(\mathbf x)\,dA}.$$

再把 footprint 分成孔隙區與紗線覆蓋區，並在各區 radiance 可由代表值近似時，才得到：

$$L_{\mathrm{pore}}=\frac{\int_{A_o}W L_o\,dA}{\int_{A_o}W\,dA},\qquad L_{\mathrm{covered}}=\frac{\int_{A_c}W L_o\,dA}{\int_{A_c}W\,dA}.$$

$$L_p(\lambda)=\phi_{\mathrm{open}}L_{\mathrm{pore}}(\lambda)+(1-\phi_{\mathrm{open}})L_{\mathrm{covered}}(\lambda).$$

$`L_{\mathrm{pore}}`$ 是孔隙後方場景沿該觀察方向提供的 radiance；$`L_{\mathrm{covered}}`$ 是紗線覆蓋區的出射 radiance，內含 yarn reflection、fiber/yarn transmission 及其多重散射。這個推導只使用面積分割與 pixel filtering，沒有假設紗線是純黑或不透光。由 ⟪A_p=A_o\cup A_c⟫ 且兩子區不相交，把 pixel footprint 積分拆開後，上式是 exact weighted partition，不要求兩區 radiance 均勻。當 ⟪\phi_{\mathrm{open}}=0⟫ 或 ⟪\phi_{\mathrm{open}}=1⟫ 時，權重為零的子區 mean 不必計算，以避免零分母。

因此 $`\phi_{\mathrm{open}}`$ 是由當前視角、投影幾何、變形與 pixel filter 決定的有效比例，不是 denier 的函數，也不必等於 UV alpha map 的灰階平均。這個近似忽略或預先吸收了孔隙邊緣遮蔽、紗線重疊、方向性 visibility 與局部多重散射；若這些效應不可忽略，應提升幾何解析度或把它們納入有效 BSDF／BTDF，而不是任意調整 alpha。

### 3.5 能量與互易性檢查

被動材料不會憑空增加能量。以正側入射、兩側外部介質相同，且沿用上節已把 radiance transport 因子納入 kernel 的 convention 為例，入射方向 $`\omega_i\in\Omega_+`$ 所有反射與透射出射方向的功率比例為：

$$\eta_+(\omega_i,\lambda)=\int_{\Omega_+}f_r^{++}(\lambda,\omega_i,\omega_o)|\mathbf n\cdot\omega_o|\,d\omega_o+\int_{\Omega_-}f_t^{+-}(\lambda,\omega_i,\omega_o)|\mathbf n\cdot\omega_o|\,d\omega_o\leq1.$$

第二項使用正側入射至背側出射的 kernel $`f_t^{+-}`$，不是上一式中背側入射至正側出射的 $`f_t^{-+}`$。此不等式由出射功率通量除以相同入射功率得到；在無 fluorescence、無其他發射且採 elastic model 時，$`1-\eta_+`$ 才可解讀為吸收或未進入已建模出射通道的能量比例。若外側介質不同，須依實際兩側 radiance／Poynting convention 換算 kernel 後再作功率積分。不能把各方向的 BSDF 與 BTDF 數值直接相加並要求等於 1。

Reciprocity 要求材料線性 constitutive response 具有 reciprocal symmetry；存在 magneto-optic bias 或非對稱 constitutive tensor 時，不能直接假定互易性。被動性是能量不增益條件，與互易性是不同假設。跨越不同折射率介質時，radiance-form BSDF／BTDF 的互易關係還會含有 convention-dependent 的折射率與方向因子；因此須先固定方向定義、介質與 radiance convention，再檢查 generalized reciprocity relation。

## 4. 分層幾何與光學模型

| 層級 | 必要幾何／材料輸入 | 要產生的物理量 |
|---|---|---|
| Fiber | 單絲截面、半徑、表面形貌、材料與染料、$`n(\lambda)`$／$`\kappa(\lambda)`$ | 光譜 Fresnel reflection、折射、吸收、角度散射及必要時偏振響應 |
| Ply／yarn | filament count、DPF、纖維方向分布、捻度／包覆結構、packing、紗線半徑與截面 | 紗線反射／透射、各向異性、多重散射、自遮蔽 |
| Knit | stitch topology、loop curve／長度、course／wale pitch、接觸與孔隙幾何 | 開口投影比例、紗線可見性、線圈自遮蔽、方向性 |
| Deformation | 物理 solver 的 deformation gradient F、course／wale 方向伸長及 shear | 更新線圈間距、紗線方向、孔隙率、幾何與光學統計 |
| Pixel／scale | view、light、pixel footprint、可見微結構分布 | 積分後的 spectral BSDF／BTDF、有效 roughness／visibility 與穩定遠景外觀 |

### 4.1 從 deformation gradient 推導紗線方向與開孔變化

令 $`\mathbf X`$ 是參考布面 $`S_0\subset\mathbb R^3`$ 上的位置，$`\boldsymbol\chi:S_0\to\mathbb R^3`$ 是變形後的位置映射。局部 surface deformation gradient $`\mathbf F`$ 定義為對任一參考切向量 $`\mathbf v`$ 的線性映射 $`\mathbf F\mathbf v=D\boldsymbol\chi(\mathbf X)[\mathbf v]`$；因此原本的 wale／course tangent $`\mathbf t_w`$、$`\mathbf t_c`$ 變形後分別為 $`\mathbf F\mathbf t_w`$、$`\mathbf F\mathbf t_c`$，再正規化才得到當前方向。這直接說明方向性光學參數必須跟隨變形後的紗線方向，而不能永遠沿用 rest UV tangent。令 surface right Cauchy–Green metric $`\mathbf C_s=\mathbf F^T\mathbf F`$，則方向伸長與當前 wale/course 夾角可寫成：

$$\lambda_w=\sqrt{\frac{\mathbf t_w\cdot\mathbf C_s\mathbf t_w}{\mathbf t_w\cdot\mathbf t_w}},\qquad\lambda_c=\sqrt{\frac{\mathbf t_c\cdot\mathbf C_s\mathbf t_c}{\mathbf t_c\cdot\mathbf t_c}},\qquad\cos\theta=\frac{\mathbf t_w\cdot\mathbf C_s\mathbf t_c}{\sqrt{(\mathbf t_w\cdot\mathbf C_s\mathbf t_w)(\mathbf t_c\cdot\mathbf C_s\mathbf t_c)}}.$$ 

這些式子要求參考方向非零、線性獨立，且變形後方向不退化；若映射失去 rank，伸長與夾角不能再由此定義。

若參考布面兩個獨立切向量為 $`\mathbf t_1`$、$`\mathbf t_2`$，變形後局部面積倍率為：

$$J_s=\frac{|(\mathbf F\mathbf t_1)\times(\mathbf F\mathbf t_2)|}{|\mathbf t_1\times\mathbf t_2|}$$

這個量只描述布面局部面積如何改變；它本身不等於孔隙率，也不能推得紗線直徑或厚度變化。孔隙邊界也會隨 loop geometry、紗線直徑、接觸／遮蔽及局部旋轉一起變化。故正確程序是先用 ⟪\boldsymbol\chi⟫ 或 ⟪\mathbf F⟫ 更新整條 loop centerline／yarn geometry，再沿實際 view ray 投影並計算可見開孔區，最後依第 3.4 節的 pixel footprint weighted partition 求 ⟪\phi_{\mathrm{open}}⟫。不能只把面積倍率或 scalar stretch 直接代入 alpha。

纖維→ply→yarn 的分層聚合已有可借鑑的 cloth shading 研究。Zhu 等人使用 dual-scattering 理論解析聚合 fiber-level light simulation，以較有效率的方式得到 ply／yarn shading。[參考文獻 4] Aliaga 等人的纖維模型則把單纖維散射連結到低層級光學及幾何參數，並與真實 yarn scattering measurements 比較。[參考文獻 3]

針織幾何可以另以參數化 stitch／loop 表示，而不必在所有觀看距離建立完整三維單絲。Khattar 等人的 knitted-fabric 模型以參數化曲線表達 stitch，並在不同尺度聚合幾何與 visibility；它提供的是幾何／多尺度表示方向，不是已校準的絲襪光譜材質模型。[參考文獻 5]

## 5. 從光譜到人眼與顯示器

令 $`L_o(\lambda)`$ 為指定視線方向到達觀察者的 spectral radiance，單位為 $`\mathrm{W\,m^{-2}\,sr^{-1}\,nm^{-1}}`$；$`\bar x,\bar y,\bar z`$ 是所選標準觀察者的 colour-matching functions。CIE XYZ 是對光譜的線性加權積分：

$$X=k\int_{\lambda_{\min}}^{\lambda_{\max}}L_o(\lambda)\bar{x}(\lambda)\,d\lambda,\qquad Y=k\int_{\lambda_{\min}}^{\lambda_{\max}}L_o(\lambda)\bar{y}(\lambda)\,d\lambda,\qquad Z=k\int_{\lambda_{\min}}^{\lambda_{\max}}L_o(\lambda)\bar{z}(\lambda)\,d\lambda.$$

若要由絕對光譜 radiance 取得 photopic luminance，且採用 CIE 1931 2° observer，則取 $`k=683\ \mathrm{lm\,W^{-1}}`$；所得 $`Y`$ 的單位為 $`\mathrm{cd\,m^{-2}}`$，因 $`\mathrm{lm\,sr^{-1}}=\mathrm{cd}`$。若 $`L_o`$ 以每 nm 光譜密度表示，積分變數與資料步長亦須以 nm 表示。絕對尺度不應再對每個 pixel 或每個材料獨立 normalize，否則會破壞亮度比較。

若只需要相對色度，可先指定共同 reference spectrum $`S_{\mathrm{ref}}(\lambda)`$（例如相同觀察幾何下的 reference white），令 $`k=100/\int S_{\mathrm{ref}}(\lambda)\bar y(\lambda)\,d\lambda`$，再將同一個 $`k`$ 用於所有待比較樣本，使 reference white 的 $`Y=100`$。若以物體反射率表示，$`S_{\mathrm{ref}}`$ 應由指定 illuminant 與 reference diffuser 定義；不能把每個樣本各自選取的 k 混在同一組色彩比較中。

這一步只把已形成的光譜轉成三刺激值，不會反推出唯一的材料光譜：有限維 XYZ 資訊不足以唯一決定任意光譜反射率。CIE 1931 2° observer 的標準資料以 1 nm wavelength steps 提供；離散實作應按實際波長步長作數值積分，而不是把每一 band 無條件等權相加。[參考文獻 6]

正確順序是先由光源光譜、材料光譜傳輸與場景幾何得到 $`L_o(\lambda)`$，再積分為 XYZ，經指定 RGB primaries／white point 的線性轉換得到 linear RGB，最後才做 tone mapping、display transfer function encoding 與 display color management。若使用不同白點，須明確指定 chromatic adaptation；不可在 XYZ 積分前把光譜壓成一個 base RGB。

低成本實作不一定需要逐一追蹤 1 nm 波段。可將材料光譜壓縮成一組 spectral basis 或少數經量測選出的 bands，再預計算／擬合光譜 BSDF／BTDF 查找表；basis 維度必須以 held-out samples 的光譜與色差誤差決定，不能先任意固定成某個頻帶數。若只有 RGB 照片，光譜反射率重建並不唯一，不能把推測的 spectrum 當成量測值。

## 6. 為何不需要把 QED 放進每個 pixel

Maxwell equations 描述的是經典電磁場；QED 則是更底層的量子場理論。材料的電子能階與量子躍遷會影響其介電響應，因此 $`n(\lambda)`$、$`\kappa(\lambda)`$ 並非與量子物理無關；但若研究條件可由線性、局部、被動的宏觀介電函數描述，這些微觀效應已被吸收到量測或材料模型的複數介電常數中。渲染時再逐 pixel 求解電子量子態，不會自動增加缺失的材料與幾何資訊。

應區分四個計算層級：

1. **Maxwell field solver**：解複數電磁場，保留相位，可處理單根纖維或小型紗束的 diffraction、interference、polarization 與近場耦合。
2. **Radiative transfer**：當不同散射路徑的相干相位在所考慮尺度上已被平均，才改以 radiance、effective absorption/scattering coefficients 與 phase function 描述能量傳輸。對長纖維，令 $`\mathcal L_f`$ 為單位紗束體積內所有纖維中心線長度總和，單位 $`\mathrm{m}^{-2}`$；令 $`\rho(\mathbf u)`$ 為纖維軸向分布，滿足 $`\int_{S^2}\rho(\mathbf u)\,d\Omega_{\mathbf u}=1`$ 且軸向無頭尾時 $`\rho(\mathbf u)=\rho(-\mathbf u)`$。在 independent-scattering、忽略強 near-field coupling 與 spatial correlation 的第一階近似下：

   $$\mu_{a,\mathrm{eff}}(\lambda,\omega)\approx\mathcal L_f\int_{S^2}\rho(\mathbf u)c_{a,f}(\lambda,\omega,\mathbf u)\,d\Omega_{\mathbf u},\qquad\mu_{s,\mathrm{eff}}(\lambda,\omega)\approx\mathcal L_f\int_{S^2}\rho(\mathbf u)c_{s,f}(\lambda,\omega,\mathbf u)\,d\Omega_{\mathbf u}.$$

   $`c_{a,f}`$、$`c_{s,f}`$ 是第 2.2 節定義的 per-unit-length 截面，單位 $`\mathrm m`$；與 $`\mathcal L_f`$ 相乘後，$`\mu_{a,\mathrm{eff}}`$、$`\mu_{s,\mathrm{eff}}`$ 的單位才是 $`\mathrm{m}^{-1}`$。對密集接觸的 hosiery yarn，獨立纖維假設可能失效；若 near-field interaction、packing correlation 或纖維接觸顯著，不能直接累加孤立纖維截面，應改用紗束級 Maxwell simulation 或由量測取得有效係數。此式是有條件的 homogenization 近似，不是宣稱實際紗束符合 dilute-scattering condition。

   在不考慮 emission、elastic scattering、scalar／polarization-averaged radiance 且局部可 homogenize 時，方向性媒介的 steady-state radiative-transfer equation 為：

   $$\frac{dL(\mathbf x,\omega,\lambda)}{ds}=-[\mu_{a,\mathrm{eff}}(\mathbf x,\omega,\lambda)+\mu_{s,\mathrm{eff}}(\mathbf x,\omega,\lambda)]L(\mathbf x,\omega,\lambda)+\int_{4\pi}\mu_{s,\mathrm{eff}}(\mathbf x,\omega',\lambda)p(\mathbf x,\omega'\to\omega,\lambda)L(\mathbf x,\omega',\lambda)\,d\omega'.$$

   $`p(\omega'\to\omega)`$ 是方向 phase function，單位 $`\mathrm{sr}^{-1}`$，對每個固定入射方向 $`\omega'`$，滿足 $`\int_{4\pi}p(\omega'\to\omega)\,d\omega=1`$。沿 $`\omega`$ 傳播的光在微小路徑 $`ds`$ 內因吸收和 out-scattering 減少 $`[\mu_{a,\mathrm{eff}}(\omega)+\mu_{s,\mathrm{eff}}(\omega)]L(\omega)ds`$；由所有入射方向 $`\omega'`$ 散射進該方向的貢獻則是積分項。兩者相加、除以 $`ds`$ 並取極限，即得此式。若纖維方向分布近似各向同性，係數可不依賴方向，才可把 $`\mu_{s,\mathrm{eff}}`$ 移出角度積分，還原常見 scalar form。此式不保留不同路徑的相干相位；若近場耦合或相干干涉重要，必須回到 Maxwell field solver 或用實測 yarn-level response 校準。3. **Monte Carlo path tracing**：可用隨機抽樣估計上述 radiative-transfer integral 或 BSDF／BTDF 路徑貢獻；它抽樣的是依模型定義的能量／機率分布，不等於逐條相干量子機率幅路徑積分。若需要相干干涉，單純的 radiance path tracing 不足以代替 Maxwell field solver。
4. **Quantum optics／QED**：描述量子化電磁場及光子統計等效應。一般寬頻照明下的 hosiery rendering，通常只需將微觀材料效應封裝在有效光學常數與散射資料中；只有研究目標涉及量子光源、光子統計或非線性量子光學時，才有理由引入相應模型。若染料存在 fluorescence，則需增加波長轉換與發射模型；單純的吸收係數加 elastic BSDF／BTDF 並不足夠。

對一般寬頻照明下的染色 hosiery，合理的模型階層是：在單纖維或小型紗束尺度，以 Maxwell solver 或經驗證的解析解建立光譜散射資料；在紗束與針織尺度，視相干性與纖維相關性選擇 radiative transfer、dual-scattering、有效 BSDF／BTDF 或量測擬合；最後由 renderer 對 pixel footprint 積分。

## 7. 減少貼圖需求的實際架構

建議採離線高精度、執行期降階的 hybrid pipeline：

1. **樣本描述**：保存材料、單絲與針織幾何資料，以及每項資料的來源、單位、不確定度與校準狀態。
2. **Fiber lookup generation**：依波長、入射／觀察方向、纖維截面與方向，使用 Maxwell solver 或經驗證的近似取得散射資料。
3. **Yarn transport aggregation**：以纖維長度密度與方向分布聚合單纖維截面；只有 independent-scattering 假設可接受時才形成有效連續介質係數，密集紗束則以 yarn-level Maxwell solver 或量測 response 取得係數，保留 packing、contact correlation 與多重散射。
4. **Yarn shading aggregation**：把纖維散射聚合成 ply／yarn 的光譜 BSDF／BTDF；處理 filament packing、多重散射及方向分布。
5. **Knit aggregation**：以 parametric loop／stitch geometry 求孔隙可見性、coverage、self-shadowing 及背後材質透射；以實際 deformation state 更新幾何。
6. **Scale reduction**：對 pixel footprint 積分 subpixel loop／fiber 的可見性、方向及散射分布；近景可顯示參數化微幾何，中遠景改用預積分查找表／統計模型。
7. **Color output**：將有效光譜 radiance 積分成 XYZ，再依 renderer 的 output color space 與 display transform 輸出。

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

- 以 spectrophotometer／integrating sphere 量測已知光源、波長、背板與伸長條件下的 spectral reflectance、hemispherical transmittance。Integrating sphere 取得 hemispherical quantity，不會單獨提供完整角度分布；識別 BRDF／BTDF lobe 仍需 gonioreflectometer 與對應透射幾何。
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
| `wardrobe`／`fabric` 初值 | plain black hosiery；`fabric.denier=20`、`elastic=65` | 這是 main HTML UI 初值；不能與 Android branch 的 120D 固定目標混為一談 |
| `knitDetail()` | 由 `uv*vec2(242,660)`、週期 band、filament path、Gaussian-like profile、slub noise 合成線圈細節；以 `fwidth` 降低低於像素尺度的訊號 | 週期參數是視覺控制值，並非由實測針織幾何推導；局部訊號衰減也不等於整個 BSDF／BTDF 的 footprint integration |
| `fiberRetention()`、`density` | `1/(1+2.65*clamp(extension,0,5))`、`base=.246+.0060*denier`，再疊加 knit／slub／loops 等訊號 | 經驗式；denier 不足以決定孔隙、覆蓋率或吸收係數；retained 參與 plain／patterned density 與 shadow coverage；denier 不足以決定孔隙、覆蓋率或吸收係數，extension 亦非校準光學厚度 |
| `stripReflection()` | 將 half-vector 投影到 wale／course tangent，透過 Gaussian-like lobe 及數個人工 RGB 項產生方向性亮帶 | 可用作外觀近似，但 lobe 再乘人工 RGB 項，不是以光譜複數折射率或量測 BRDF 擬合的介電反射模型；也沒有完整多重散射 |
| patterned／`openCoverage()` | 網眼／蕾絲模式取樣 `yarnTile`，並用 denier 及 UV repeat 調整 coverage；plain black 預設不走 patterned map 分支 | tile 的 coverage 不是由目標絲襪的實測線圈幾何及變形場推導 |
| `transparent:true`、`density*intact` | 以 fragment alpha 混合表現薄層與完整性；`integrity` canvas 初始為白色 | fragment alpha 是 raster compositing 權重，不等於光譜 BTDF、幾何孔隙率或纖維本體透射率 |
| `yarnShadows` | 以獨立 1024² depth／coverage render target 近似紗線投影陰影 | 是 shadow pass，不是透射光譜或紗束內多重散射的求解 |

因此，silk.html 已經具備不少可保留的微結構與各向異性視覺線索；問題不是「完全沒有纖維／線圈模型」，而是部分經驗訊號同時控制顏色、alpha、反光與密度，卻沒有一組由同一份實測結構和光譜量測約束的材料參數。下一代模型應保留其可用的 parametric geometry、wale/course orientation 及互動變形資訊，逐步替換未校準的 optical heuristics，而不是把目前畫面公式直接宣稱為物理模型。

## 10. Denier 與專案參數的限制

Denier 是質量線密度，不是纖維直徑、單絲數、厚度、面密度、孔隙率、覆蓋率、黑色吸收率或 alpha。若目標材料的總紗線標示為 120D，其名目線質量密度為：

$$\lambda_m=\frac{120\ \mathrm{g}}{9000\ \mathrm{m}}=1.333333\ldots\times10^{-5}\ \mathrm{kg/m}.$$

這只給出每單位紗線長度的質量；仍需 filament count／DPF、材料密度、截面、紗線結構、course／wale 密度、stitch length 及伸長狀態才能描述布面幾何。elastic=65 是 HTML 的 UI 設定值，不是 65% elastane、Young's modulus、光學透射係數或物理 constitutive parameter。

專案 scope 若固定 120D，必須把它保留為 declared_yarn_denier metadata，再依供應商資料與測量結果建立實際 fiber/yarn/knit inputs。不得直接把 120 代入 alpha 或吸收模型。

## 11. 研究依據與來源

以下研究均為期刊論文，所列作者、標題及出版資料已依出版者／學術資料庫頁面核對。期刊審查資訊亦列出官方政策來源；標準色彩資料則引用 CIE 官方資料集，而非冒稱為期刊論文。

1. **Hideo Morooka, Kiyohito Wakashima, Yoichi Matsumoto, Harumi Morooka (1999).** “Reflective Properties of Pantyhose Cloth as Analyzed by an Image Analysis System.”（以影像分析系統分析褲襪布料的反射特性） *Textile Research Journal*, 69(1), 68–74. DOI: [10.1177/004051759906900111](https://doi.org/10.1177/004051759906900111). [SAGE publisher page](https://journals.sagepub.com/doi/10.1177/004051759906900111). 直接研究褲襪腿部細針織布的反射，檢查 yarn structure、入射角、接收角與反射點分布。SAGE 官方作者指引明載本刊採 double-anonymized peer review，且一般稿件須有兩份 independent reviews 才可進入 revise／accept 決策（Letters to the Editor 例外）：[Textile Research Journal – Submission Guidelines / Peer Review Policy](https://journals.sagepub.com/author-instructions/trj)。

2. **Jun Yamada, Yasuo Kurosaki (1993).** “Radiation Transfer in Fibrous Media with Large Size Parameters.”（大尺寸參數纖維介質中的輻射傳輸） *Transactions of the Japan Society of Mechanical Engineers Series B*, 59(566), 3187–3194. DOI: [10.1299/kikaib.59.3187](https://doi.org/10.1299/kikaib.59.3187). [J-STAGE publisher page](https://www.jstage.jst.go.jp/article/kikaib1979/59/566/59_566_3187/_article/-char/en). 研究纖維散射與大 size-parameter 近似；J-STAGE 將該 Series B 期刊標示為 peer-reviewed。

3. **Carlos Aliaga, Carlos Castillo, Diego Gutierrez, Miguel A. Otaduy, Jorge Lopez-Moreno, Adrian Jarabo (2017).** “An Appearance Model for Textile Fibers.”（紡織纖維的外觀模型） *Computer Graphics Forum*, 36(4), 35–45. DOI: [10.1111/cgf.13222](https://doi.org/10.1111/cgf.13222). [Wiley publisher page](https://onlinelibrary.wiley.com/doi/10.1111/cgf.13222). 將纖維散射與低層級光學、幾何及製造參數連結，並以真實紗線散射量測比較。

4. **Junqiu Zhu, Zahra Montazeri, Julien Aubry, Ling-Qi Yan, Andrea Weidlich (2023).** “A Practical and Hierarchical Yarn-based Shading Model for Cloth.”（實用且分層的紗線式布料著色模型） *Computer Graphics Forum*, 42(4), e14894. DOI: [10.1111/cgf.14894](https://doi.org/10.1111/cgf.14894). [Wiley publisher page](https://onlinelibrary.wiley.com/doi/10.1111/cgf.14894); [NVIDIA Research author/project page](https://research.nvidia.com/labs/rtr/publication/weidlich2023hierarchical/). 使用 dual-scattering 將 fiber-level light simulation 聚合至 ply／yarn shading。

5. **Apoorv Khattar, Jean-Marie Aubry, Ling-Qi Yan, Zahra Montazeri (2026).** “A Texture-Free Multi-Scale Model for Surface-Based Rendering of Knitted Fabrics.”（用於針織物表面式渲染的無紋理多尺度模型） *Computer Graphics Forum*, 45(2), e70356. DOI: [10.1111/cgf.70356](https://doi.org/10.1111/cgf.70356). [Eurographics Digital Library paper record](https://diglib.eg.org/items/0be71589-7d03-4135-b6e3-359634627d99). 以參數化 stitch curves 和多尺度幾何／可見性聚合處理 knitted-fabric appearance；不代表絲襪光譜參數已校準。

6. **CIE (2019).** “Colour-matching functions of CIE 1931 standard colorimetric observer.”（CIE 1931 標準色度觀察者的配色函數） International Commission on Illumination, DOI: [10.25039/CIE.DS.xvudnb9b](https://doi.org/10.25039/CIE.DS.xvudnb9b). [CIE dataset](https://www.cie.co.at/datatable/cie-1931-colour-matching-functions-2-degree-observer). CIE 官方資料集，提供 1 nm wavelength steps 的 1931 2° observer colour-matching functions。

7. **Computer Graphics Forum peer-review policy.** Eurographics 官方的 [Review and Decision](https://www.eg.org/wp/eurographics-publications/cgf/computer-graphics-forum-faq/review-and-decision/) 說明 associate editor 會邀請外部 reviewers 評估論文並提出建議，再由編輯作出決定；Wiley 的 [Computer Graphics Forum Author Guidelines](https://onlinelibrary.wiley.com/page/journal/14678659/homepage/ForAuthors.html) 亦說明投稿經 peer review。兩個 publisher／學會來源用於核實參考文獻 3–5 所屬期刊的審稿流程。參考文獻 1 的 double-anonymized review 規則由 SAGE 官方作者指引核實；參考文獻 2 的 peer-reviewed 標示由 J-STAGE 期刊資料頁核實。
