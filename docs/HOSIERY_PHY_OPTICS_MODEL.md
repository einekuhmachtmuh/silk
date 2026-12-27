# HOSIERY_PHY_OPTICS_MODEL — 褲襪光譜物理光學外觀模型

- 範圍：本文件建立纖維、紗線、針織幾何至像素光譜外觀的光學模型；不建立拉伸本構、穿著預應變、接觸、摩擦、碰撞或布料動力學。力學部分見 [HOSIERY_PHY_MECH_MODEL.md](HOSIERY_PHY_MECH_MODEL.md)。
- 狀態：研究模型與校準方案；不是已校準材料規格，也不是 renderer implementation。
- 程式檢視基準：main branch 的 silk.html，檢查時 blob a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57。
- 目標：由可量測的材料光學響應、紗線方向、針織線圈幾何、變形與場景光譜，預測不同光源、偏振、視角、伸長及觀看距離下的反射、透射與顏色，再將模型降階至即時渲染。

## 1. 結論與模型邊界

絲襪外觀不是單一 base RGB、alpha 或均勻薄膜的結果。至少有三種不同來源的方向性，必須分開描述：

1. **纖維材料本徵光學異向性**：聚合物鏈段取向、結晶取向、染料與加工狀態可能使複數介電響應依偏振方向不同；在適當的連續介質尺度上，以複數介電張量描述。
2. **纖維／紗線結構異向性**：長纖維排列、紗線捻度、包覆、filament packing 及紗束截面使散射與遮蔽依紗線方向而變；其輸入是幾何與方向分布，不應全部塞進單纖維介電張量。
3. **針織拓樸與孔隙異向性**：wale／course 方向、loop topology、孔隙形狀和穿著變形決定視線可見的開孔與紗線覆蓋區；這是幾何可見性問題，不等同於材料本體的 birefringence。

三者可以同時存在，但所需模型不同。介電張量只描述指定 homogenization 尺度內的局部材料電磁響應；它不會自動產生線圈孔洞、紗線接觸或方向性遮蔽。反過來，程序化線圈紋理也不能代替複數介電響應或偏振傳輸。

建議的物理計算順序是：

1. 量測纖維或聚合物的光譜複數介電張量及其方向依賴；若無法直接量測，將其標為 unknown／uncalibrated。
2. 依纖維截面、入射方向與偏振求解 Maxwell boundary-value problem，取得複數場、功率通量與散射截面。
3. 依 filament packing、纖維方向分布、紗線截面及針織幾何，將 fiber response 聚合為 yarn response；只有 homogenization 條件成立時才使用 bulk transport coefficients。
4. 依實際變形後的 loop geometry 計算孔隙 visibility、紗線遮蔽及 view-dependent coverage。
5. 對孔隙路徑與紗線覆蓋路徑分別求取光譜 radiance，再對 pixel footprint 積分。
6. 最後才由光譜 radiance 計算 CIE XYZ，轉換至指定 display color space。

這個架構可降低對手工繪製高解析度 knit／reflection texture 的依賴，但不代表完全不需要貼圖。染料不均、slub、磨損、接縫及個別樣本瑕疵仍是殘差資料。沒有目標黑色褲襪的成分、結構、複數介電響應、伸長狀態及角度解析光學量測時，只能稱為 physics-based but uncalibrated model，不能宣稱精確描述某個 denier 的實物。

## 2. 從各向異性 Maxwell 方程到纖維散射

### 2.1 線性各向異性單色場的 Maxwell 解

先固定本節的局部模型假設：

- 介質在考慮的局部區域內均勻、線性、局部響應；介電響應可依頻率變化。
- 介質非磁性，磁導率為真空磁導率；沒有自由體電荷與自由體電流，也沒有外加表面電流。
- 使用時間因子 $`e^{-i\omega t}`$，其中角頻率 $`\omega>0`$。
- 以三維直角座標分量表示場與材料係數。下標 $`i,j,k,m`$ 均取 $`1,2,3`$；重複指標不採 Einstein convention，所有求和均明寫。
- 相對介電響應是複數二階張量 $`\varepsilon_{ij}(\omega)`$。它在一般座標系不必對角化；只有在主軸座標系且材料具相應對稱性時，才可化為對角分量。若材料具有 magneto-optic 或其他非互易響應，亦不可先驗假定 $`\varepsilon_{ij}=\varepsilon_{ji}`$。

電位移分量定義為：

$$D_i=\epsilon_0\sum_{j=1}^{3}\varepsilon_{ij}E_j.$$

在上述假設下，無源 Maxwell 方程的分量形式為：

$$\sum_{j,k=1}^{3}\epsilon_{ijk}\frac{\partial E_k}{\partial x_j}=i\omega\mu_0H_i,\qquad\sum_{j,k=1}^{3}\epsilon_{ijk}\frac{\partial H_k}{\partial x_j}=-i\omega\epsilon_0\sum_{j=1}^{3}\varepsilon_{ij}E_j.$$

其中 $`\epsilon_{ijk}`$ 是 Levi-Civita 符號；它負責表示 curl 的分量排列，與材料介電張量 $`\varepsilon_{ij}`$ 不同。這兩式不是各向同性假設：各向異性已完整保留在 $`\varepsilon_{ij}`$ 的分量耦合中。

在一個均勻區域內考慮單色平面波，令：

$$E_i(\mathbf x,t)=E_{i0}\exp\left(i\sum_{j=1}^{3}k_jx_j-i\omega t\right),\qquad H_i(\mathbf x,t)=H_{i0}\exp\left(i\sum_{j=1}^{3}k_jx_j-i\omega t\right).$$

波數分量 $`k_j`$ 在吸收介質中一般是複數。將空間微分替換為 $`ik_j`$，Maxwell 方程成為：

$$\sum_{j,k=1}^{3}\epsilon_{ijk}k_jE_k=\omega\mu_0H_i,\qquad\sum_{j,k=1}^{3}\epsilon_{ijk}k_jH_k=-\omega\epsilon_0\sum_{j=1}^{3}\varepsilon_{ij}E_j.$$

第一式表示 $`\mathbf H`$ 由 $`\mathbf k`$ 與 $`\mathbf E`$ 的方向關係決定；將它代入第二式，並使用 Levi-Civita contraction identity，可將磁場消去。令真空波數 $`k_0=\omega\sqrt{\epsilon_0\mu_0}=\omega/c`$，便得到電場分量的齊次線性方程：

$$\sum_{j=1}^{3}\left(k_ik_j-\delta_{ij}\sum_{m=1}^{3}k_m^2+k_0^2\varepsilon_{ij}\right)E_j=0,\qquad i=1,2,3.$$

這一步只使用 Maxwell 方程、均勻介質的平面波假設及 $`\mu_r=1`$；沒有將 $`\varepsilon_{ij}`$ 當成純量。定義純量係數 $`A_{ij}=k_ik_j-\delta_{ij}\sum_m k_m^2+k_0^2\varepsilon_{ij}`$，非零電場解存在的條件是三條齊次方程線性相依。為避免引入矩陣或 determinant notation，該條件直接展開為：

$$A_{11}A_{22}A_{33}+A_{12}A_{23}A_{31}+A_{13}A_{21}A_{32}-A_{13}A_{22}A_{31}-A_{12}A_{21}A_{33}-A_{11}A_{23}A_{32}=0.$$

這個色散條件決定給定頻率與傳播方向下允許的波數；再代回三條分量方程，求其非零電場分量比例，便得到相應 eigenmode 的 polarization。對通常非退化的透明或吸收各向異性介質，給定傳播方向通常有兩個向前傳播的 eigenmodes；在 optic axis、mode degeneracy 或 exceptional-point 等特殊情況，必須另外檢查根與本徵向量是否退化，不能機械地假定永遠有兩個獨立模式。

由 Maxwell divergence equation 還可得到：

$$\sum_{i=1}^{3}k_iD_i=\epsilon_0\sum_{i,j=1}^{3}k_i\varepsilon_{ij}E_j=0.$$

因此一般各向異性材料只要求電位移 $`\mathbf D`$ 與波向量 $`\mathbf k`$ 滿足此橫向條件；不能一概把電場 $`\mathbf E`$ 當成與 $`\mathbf k`$ 垂直。只有在特定介電張量與傳播方向下，兩者才會同時呈現簡化的正交關係。

例如局部材料主軸取為 wale、course、normal，且該座標系內的相對介電張量為對角形式 $`\varepsilon_{ww},\varepsilon_{cc},\varepsilon_{nn}`$。若波沿 normal 軸傳播，令 $`\mathbf k=(0,0,q)`$，則三條分量方程化為：

$$\left(k_0^2\varepsilon_{ww}-q^2\right)E_w=0,\qquad\left(k_0^2\varepsilon_{cc}-q^2\right)E_c=0,\qquad k_0^2\varepsilon_{nn}E_n=0.$$

在 $`\varepsilon_{nn}\ne0`$ 且兩個橫向 eigenvalues 不退化時，兩個 eigenmodes 分別沿 wale 與 course 偏振，其複數波數為 $`q_w=k_0\sqrt{\varepsilon_{ww}}`$ 與 $`q_c=k_0\sqrt{\varepsilon_{cc}}`$。這個例子清楚顯示：同一個 propagation direction 可有不同 phase velocity 與 attenuation；不能用一個不分偏振的 $`\tilde n=n+i\kappa`$ 取代整個各向異性材料。

任意入射偏振通常是兩個 eigenmodes 的線性組合。沿 normal 軸的簡化表示為：

$$\mathbf E(z)=a_w\mathbf e_w\exp(iq_wz)+a_c\mathbf e_c\exp(iq_cz).$$

其中 $`a_w,a_c`$ 由界面入射條件決定，$`\mathbf e_w,\mathbf e_c`$ 是兩個模式的電場 polarization vector。因 $`q_w`$ 與 $`q_c`$ 一般具有不同實部及虛部，兩模式的相位差、振幅比會隨傳播距離改變。若兩個模式在量測基底中不正交，總場強度還包含交叉項；故一般不能將整體強度寫成一條單一 Beer–Lambert exponential。若入射場恰好只激發其中一個 eigenmode，或兩個模式的傳播常數退化，才會回到單一模式的簡化衰減。這種 polarization evolution 與 mode interference 已在各向異性吸收介質的研究中明確分析；其晶體材料案例不能直接提供絲襪參數，但足以說明使用 scalar extinction coefficient 的限制。[參考文獻 10]

吸收應由電磁功率耗散推導，而不是將折射率虛部當作無條件適用的 scalar parameter。令極化向量為 $`P_i=\epsilon_0\sum_j(\varepsilon_{ij}-\delta_{ij})E_j`$，極化電流為 $`J_{p,i}=-i\omega P_i`$。時間平均電場對極化電流所做的功率密度是 $`q_{\mathrm{abs}}=\frac12\Re\sum_i E_i^*J_{p,i}`$。定義介電張量的 Hermitian dissipative part：

$$\eta_{ij}=\frac{\varepsilon_{ij}-\varepsilon_{ji}^*}{2i}.$$

代入極化電流並取實部，可得一般各向異性介質的局部吸收功率密度：

$$q_{\mathrm{abs}}=\frac{\omega\epsilon_0}{2}\sum_{i,j=1}^{3}E_i^*\eta_{ij}E_j.$$

對被動材料，$`\eta`$ 必須是 positive semidefinite，故任何允許的場態均不能產生負吸收功率。此條件是材料被動性的限制，不等於互易性；互易性另由 constitutive tensor 的對稱條件判定。把 $`q_{\mathrm{abs}}`$ 對纖維體積積分得到吸收功率，才可進一步定義截面或有效衰減係數。

對沿真實單位方向 $`\mathbf p`$ 傳播、波數為 $`q_m`$ 的單一均勻 eigenmode，場振幅沿 $`s`$ 以 $`\exp[-\Im(q_m)s]`$ 衰減，該模式的 time-averaged Poynting flux 因而以 $`\exp[-2\Im(q_m)s]`$ 衰減。此時才可定義該 eigenmode 的強度衰減係數：

$$\alpha_m=2\Im(q_m).$$

這個 $`\alpha_m`$ 依 propagation direction、eigenmode、波長及材料狀態而變；它不是對所有偏振都相同的 scalar absorption coefficient。若總場包含多個具有不同 $`q_m`$ 的相干 eigenmodes，交叉項會使 Poynting flux 不再是單一 exponential，須直接計算總場的 $`\frac12\Re(\mathbf E\times\mathbf H^*)`$ 或量測實際光譜透射，而不能任意擬合一個唯一 $`\alpha`$。

### 2.2 從各向異性纖維邊界值問題到散射量

上一節只處理均勻纖維材料內部。實際單絲有有限截面，纖維內外具有不同的介電響應；入射電磁波到達界面時，在沒有自由表面電流的條件下，切向電場及切向磁場必須連續。纖維的反射、折射、繞射與內部場因此由外部入射場、內外介電響應、纖維截面及界面條件共同決定。

對各向同性透射介質，可將邊界條件化為 familiar Fresnel s/p coefficients；但各向異性透射介質一般有兩個不同的 transmitted eigenmodes，不能把 isotropic Fresnel coefficient 中的單一 $`\tilde n_2`$ 直接替換成一個平均折射率。令界面法線 $`\mathbf n`$ 由入射介質指向纖維介質，並在界面內選兩個正交切向方向 $`\alpha=1,2`$。若入射側為均勻各向同性介質，反射場可分解為 s/p 兩個波，透射側則以兩個非退化 eigenmodes 表示。切向相位匹配先固定各波的切向波數；再由各介質的色散關係選取向外傳播或向內衰減的法向波數分支。四個未知振幅 $`r_s,r_p,t_1,t_2`$ 由以下四條標量邊界方程決定：

$$E_{i,\alpha}+r_sE_{r,s,\alpha}+r_pE_{r,p,\alpha}=t_1E_{t,1,\alpha}+t_2E_{t,2,\alpha},\qquad \alpha=1,2.$$

$$H_{i,\alpha}+r_sH_{r,s,\alpha}+r_pH_{r,p,\alpha}=t_1H_{t,1,\alpha}+t_2H_{t,2,\alpha},\qquad \alpha=1,2.$$

這四個方程是切向 $`\mathbf E`$ 與 $`\mathbf H`$ 連續的直接分量形式；模式場分量由前一節的 anisotropic eigenproblem 求得。若 eigenmodes 退化、成為 evanescent mode，或透射側同時包含多重反射，必須依完整 boundary-value problem 調整解的基底，不能固定使用上式的非退化兩模式參數化。

振幅係數本身不是能量反射率／透射率。對每側總場使用 time-averaged Poynting vector：

$$\mathbf S=\frac12\Re(\mathbf E\times\mathbf H^*).$$

在上述法線方向約定下，入射功率通量為 $`\Phi_i=\mathbf S_i\cdot\mathbf n>0`$；反射功率通量為 $`-\mathbf S_r\cdot\mathbf n`$；透射功率通量為 $`\mathbf S_t\cdot\mathbf n`$。因此：

$$R=\frac{-\mathbf S_r\cdot\mathbf n}{\mathbf S_i\cdot\mathbf n},\qquad T=\frac{\mathbf S_t\cdot\mathbf n}{\mathbf S_i\cdot\mathbf n}.$$

$`\mathbf S_r`$、$`\mathbf S_t`$ 必須由各側總場計算；若多個相干模式同時存在，不可只分別加總各模式的 $`|t_m|^2`$ 而忽略交叉項。對無源、被動的有限樣本，將所有反射及透射出射通道完整計入後，剩餘比例才是吸收；半無限吸收介質的界面透射通量則會在材料內持續耗散，並不是穿過某個有限厚度樣本後的總透射率。

對長度為 $`\ell`$ 的有限纖維段，令 $`P_{\mathrm{abs}}`$ 為吸收功率、$`P_{\mathrm{sca}}`$ 為散射至所有已定義出射方向的功率，$`I_{\mathrm{inc}}`$ 為入射 irradiance。有限纖維段的三維截面定義為：

$$C_{\mathrm{abs},f}=\frac{P_{\mathrm{abs}}}{I_{\mathrm{inc}}},\qquad C_{\mathrm{sca},f}=\frac{P_{\mathrm{sca}}}{I_{\mathrm{inc}}}.$$

其單位為 $`\mathrm{m}^2`$。對足夠長且截面沿軸近似不變的纖維，可改用 per-unit-length cross-section：

$$c_{\mathrm{abs},f}=\frac{P_{\mathrm{abs}}}{I_{\mathrm{inc}}\ell},\qquad c_{\mathrm{sca},f}=\frac{P_{\mathrm{sca}}}{I_{\mathrm{inc}}\ell}.$$

其單位為 $`\mathrm m`$。以上量均依賴波長、纖維軸向、入射方向及偏振；對各向異性材料還依賴介電張量主軸與纖維截面方向。它們與材料內部的 $`q_{\mathrm{abs}}`$ 及模式衰減係數 $`\alpha_m`$ 是不同定義的量，不能直接互換。

若纖維截面近似圓形且足夠長，可比較 infinite-cylinder scattering 的解析解；一般截面或非均勻材料則可考慮 T-matrix、FEM 或 FDTD。選擇 solver 前須確認其是否保留複數介電張量、偏振、吸收與目標截面幾何；不能用只支援 isotropic index 的 solver 假裝求得完整各向異性響應。[參考文獻 7、8]

### 2.3 波動尺度與近似選擇

對特徵半徑為 $`a`$ 的纖維截面，定義無因次 size parameter：

$$x=\frac{2\pi a}{\lambda_0}.$$

它只表示截面尺度相對於真空波長的量級，不是誤差界，也不存在對所有截面、介電張量、偏振及入射方向都成立的單一 solver 分界。

- $`x`$ 不大時，繞射、相位、截面形狀及偏振耦合通常不可忽略；應使用適用的 cylinder／T-matrix 解或 FEM／FDTD。
- $`x`$ 很大時，可評估局部反射／折射的幾何光學近似，再以 diffraction correction 或經量測驗證的散射近似補足波動效應。
- 中間區域須比較候選 solver 與高精度解／實測的誤差；若材料具有不同主軸折射率或吸收率，測試組必須涵蓋不同偏振與方位。
- 當纖維間距與波長相近、接觸或近場耦合顯著時，孤立單纖維 solver 不能直接代表整束 yarn；需改用 yarn-level field solve 或實測有效 response。

Yamada 與 Kurosaki 的纖維集合體研究以單纖維表面鏡面反射及 Fraunhofer diffraction 建立大 size-parameter 近似，並與 exact solutions 比較；該文報告的 size parameter 大於 50 及 absorption index 大於 0.1，只是其模型與誤差條件的結果，不是所有 hosiery fibers 的通用 solver 門檻。[參考文獻 2]

## 3. 開孔針織物的光傳輸

絲襪不是完整、均勻、無孔的薄塑膠片。到達觀察者的光至少有兩種主要路徑：穿過線圈孔隙，或穿過紗線覆蓋區。後者還包含纖維表面反射、纖維內吸收、紗束散射及多重反射。像素層級可以混合兩種路徑，但不能把孔隙比例、紗線透射及 fragment alpha 當成同一個物理量。

### 3.1 孔隙路徑

光線穿過相鄰 loop／yarn 之間的開口，再與背後的皮膚、衣物或背景互動。孔隙路徑取決於：

- course／wale 密度、stitch length、線圈曲線與紗線直徑；
- 穿著伸長、局部 shear、紗線滑移、loop 接觸及 garment deformation；
- 入射方向、觀察方向、腿部曲率及 self-occlusion；
- 背景材質的光譜反射與陰影；
- pixel footprint 對微小開口的投影及濾波。

因此有效孔隙比例是 view-dependent geometric visibility，不是單由 denier 決定，也不必等於 UV alpha map 的灰階平均。

### 3.2 纖維／紗線路徑

光落在紗線覆蓋區後，可能在不同纖維表面反射、進入聚合物後吸收或折射、由其他纖維散射，並在紗束內多次相互作用。若纖維材料本身具有 birefringence，散射結果亦依偏振與光軸方向改變。為避免將不同尺度的量混在一起，至少須分開：

- $`q_{\mathrm{abs}}`$：單位纖維體積的局部吸收功率密度，單位 $`\mathrm{W\,m^{-3}}`$。
- $`C_{\mathrm{abs},f}`$、$`C_{\mathrm{sca},f}`$：有限纖維段的三維截面，單位 $`\mathrm{m^2}`$。
- $`c_{\mathrm{abs},f}`$、$`c_{\mathrm{sca},f}`$：長纖維的 per-unit-length 截面，單位 $`\mathrm m`$。
- $`\mu_{a,\mathrm{eff}}`$、$`\mu_{s,\mathrm{eff}}`$：滿足 homogenization 條件後，紗束連續介質模型的有效吸收／散射係數，單位 $`\mathrm{m^{-1}}`$。

其中單纖維的吸收截面需由場解積分得到；紗束係數則還要包含纖維長度密度、方向分布、packing 及纖維相關性。不存在從某個 denier 直接算出全部這些量的通用代數關係。

### 3.3 由偏振解析場到雙側 rendering equation

各向異性 Maxwell field solve 的輸出是複數電磁場，並不天然是 scalar RGB 或單一 scalar BRDF。若不同偏振狀態的反射、透射不同，應保留 polarization information 到場景 radiance 計算。

在固定 propagation direction 的橫向正交基底中，令兩個複數電場分量為 $`E_1,E_2`$。以時間平均或適當的 coherence average 定義 Stokes components：

$$S_0=|E_1|^2+|E_2|^2,\qquad S_1=|E_1|^2-|E_2|^2.$$

$$S_2=2\Re(E_1E_2^*),\qquad S_3=-2\Im(E_1E_2^*).$$

$`S_0`$ 表示總強度；$`S_1`$、$`S_2`$ 描述線偏振分量，$`S_3`$ 描述圓偏振分量。$`S_3`$ 的正負依選定橫向基底及 handedness convention；整份資料庫、入射方向與出射方向的基底轉換必須一致。對非完全偏振或不相干照明，Stokes components 應由適當的時間／統計平均取得，而不是將不相干場振幅直接相加。

令 $`M_{r,ab}^{++}`$ 表示正側入射至正側出射的 Mueller kernel element，$`M_{t,ab}^{-+}`$ 表示背側入射至正側出射的 Mueller kernel element；$`a,b=0,1,2,3`$。依本節定義，kernel 已包括所選兩側 radiance convention、偏振基底轉換及必要的折射率／方向 Jacobian，其單位為 $`\mathrm{sr^{-1}}`$。沿用局部法線 $`\mathbf n`$ 指向正側的慣例，兩側入射共同造成正側出射 Stokes radiance：

$$S_{o,a}^+(\lambda,\omega_o)=\int_{\Omega_+}\sum_{b=0}^{3}M_{r,ab}^{++}(\lambda,\omega_i,\omega_o)S_{i,b}^+(\lambda,\omega_i)|\mathbf n\cdot\omega_i|\,d\omega_i+\int_{\Omega_-}\sum_{b=0}^{3}M_{t,ab}^{-+}(\lambda,\omega_i,\omega_o)S_{i,b}^-(\lambda,\omega_i)|\mathbf n\cdot\omega_i|\,d\omega_i.$$

此式由線性場響應在入射方向及偏振統計上的疊加得到；其成立條件是材料在該頻帶可視為線性、elastic scattering，且沒有未建模的 wavelength conversion。若存在 fluorescence，kernel 必須同時依賴入射與出射波長；不能仍使用單一波長的 elastic form。

若輸入為 unpolarized illumination，且 renderer／sensor 只讀取總強度，則可在指定偏振平均之後將 Stokes equation 降階為 scalar spectral BSDF／BTDF equation。這不是說各向異性效應消失，而是將偏振變化對所量測強度的影響吸收到該特定入射條件與量測幾何下的有效 kernel。若材料或照明對偏振敏感，或要跨不同光源與方向預測，就必須保留 Stokes／Mueller response；不能只保存一個未定義的 scalar reflectance。

$`L_i^-`$ 表示由背側場景（例如皮膚）形成、朝向絲襪入射的 spectral radiance；皮膚的反射已在背側場景中計算。透射項不是把膚色 RGB 直接加到絲襪顏色，而是將背側入射光經絲襪的方向性、偏振相關傳輸後，計入觀察方向。

### 3.4 從 pixel footprint 積分導出開孔混合近似

令 $`A_p`$ 為一個 pixel 對應到布面的 footprint，$`W(\mathbf x)\geq0`$ 為該 pixel 的重建／濾波權重（包含 surface-to-pixel projection Jacobian 與 pixel reconstruction filter）。令 $`\chi_{\mathrm{open}}(\mathbf x)`$ 在視線穿過實際線圈孔隙時為 1，否則為 0。pixel 的 spectral radiance 是 footprint 內 radiance 的加權平均：

$$L_p(\lambda)=\frac{\int_{A_p}W(\mathbf x)L_o(\mathbf x,\lambda)\,dA}{\int_{A_p}W(\mathbf x)\,dA}.$$

令 $`A_o`$ 與 $`A_c`$ 分別為 footprint 中穿過孔隙及被紗線覆蓋的互斥子區域，定義有效開孔比例：

$$\phi_{\mathrm{open}}=\frac{\int_{A_o}W(\mathbf x)\,dA}{\int_{A_p}W(\mathbf x)\,dA}.$$

孔隙區與覆蓋區的 weighted mean radiance 分別為：

$$L_{\mathrm{pore}}(\lambda)=\frac{\int_{A_o}W(\mathbf x)L_o(\mathbf x,\lambda)\,dA}{\int_{A_o}W(\mathbf x)\,dA},\qquad L_{\mathrm{covered}}(\lambda)=\frac{\int_{A_c}W(\mathbf x)L_o(\mathbf x,\lambda)\,dA}{\int_{A_c}W(\mathbf x)\,dA}.$$

由 $`A_p=A_o\cup A_c`$ 且兩子區域不相交，將 pixel footprint 積分拆成兩項後得到：

$$L_p(\lambda)=\phi_{\mathrm{open}}L_{\mathrm{pore}}(\lambda)+(1-\phi_{\mathrm{open}})L_{\mathrm{covered}}(\lambda).$$

這是 weighted partition identity，不要求孔隙區或覆蓋區 radiance 各自均勻。當 $`\phi_{\mathrm{open}}=0`$ 或 $`\phi_{\mathrm{open}}=1`$ 時，權重為零的子區 mean 不計算，以避免零分母。$`L_{\mathrm{pore}}`$ 是孔隙後方場景提供的 radiance；$`L_{\mathrm{covered}}`$ 是紗線區的出射 radiance，內含 yarn reflection、fiber/yarn transmission 與多重散射。

這個近似只處理面積分割與 pixel filtering；孔隙邊緣遮蔽、紗線重疊、各向異性散射及局部多重散射須由幾何解析度或有效 BSDF／BTDF 表示。不能藉由任意調整 alpha 取代這些機制。

### 3.5 被動性、互易性與能量檢查

被動材料不會產生淨能量增益。對任一固定入射方向、偏振或 Stokes state，須將正反兩側所有出射方向的 Poynting flux 積分，再除以入射功率通量；在沒有 emission、wavelength conversion 或其他外加能量源時，反射與透射的總出射功率比例不得大於 1。未進入出射通道的能量才可歸入吸收或模型未解析的耗散。

在偏振解析模型中，這項限制必須對所有物理允許的入射 polarization state 成立；不能只檢查某一個線偏振。若使用 scalar BSDF／BTDF，則該 scalar model 必須是明確指定入射偏振統計與 detector averaging 後的能量一致近似。

Passivity 與 reciprocity 是不同性質。Passivity 是耗散／能量增益限制；reciprocity 來自 reciprocal constitutive response。對局部線性、無 magneto-optic bias、無非互易耦合且採一般介電／磁性張量描述的材料，互易性要求 constitutive tensors 具有相應對稱性；本文件的非磁性純介電模型中，對應條件為 $`\varepsilon_{ij}=\varepsilon_{ji}`$。若存在磁光偏置或非對稱 constitutive tensor，不能直接套用此條件。跨越不同折射率介質時，BSDF／BTDF 的 reciprocity relation 還會依 radiance convention 帶有方向與折射率因子；應先固定 kernel 定義再檢查，不能直接將不同文獻的 BTDF 數值互換。

## 4. 分層幾何與各向異性光學方向

| 層級 | 必要幾何／材料輸入 | 要產生的物理量 |
|---|---|---|
| Fiber material | 聚合物／染料、結晶與鏈段取向、複數介電張量、波長與溫度 | eigenmode、phase／attenuation、偏振相關 Fresnel／散射 |
| Fiber geometry | 單絲截面、半徑、表面形貌、軸向與入射方向 | 光譜反射、折射、吸收、繞射及偏振散射 |
| Ply／yarn | filament count、DPF、纖維方向分布、捻度／包覆結構、packing、紗線截面 | 紗線反射／透射、方向性散射、多重散射與 self-occlusion |
| Knit | stitch topology、loop curve／長度、course／wale pitch、接觸與孔隙 | view-dependent opening、coverage、紗線可見性及線圈遮蔽 |
| Deformation | mechanics solver 的 deformation gradient、course／wale stretch 與 shear | 更新紗線軸向、局部 optical frame、loop geometry 及孔隙可見性 |
| Pixel／scale | view、light、pixel footprint、可見微結構與偏振平均條件 | spectral BSDF／BTDF 或降階 lookup response |

### 4.1 從 deformation gradient 推導紗線方向與介電張量座標

令 $`\mathbf X`$ 是參考布面位置，$`\boldsymbol\chi(\mathbf X)`$ 是變形後位置，surface deformation gradient $`\mathbf F`$ 定義為 $`\mathbf F\mathbf v=D\boldsymbol\chi(\mathbf X)[\mathbf v]`$。參考 wale／course tangent $`\mathbf t_w,\mathbf t_c`$ 因此變成 $`\mathbf F\mathbf t_w`$ 與 $`\mathbf F\mathbf t_c`$。非零且不退化時，其單位方向為：

$$\mathbf a_w=\frac{\mathbf F\mathbf t_w}{|\mathbf F\mathbf t_w|},\qquad\mathbf a_c=\frac{\mathbf F\mathbf t_c}{|\mathbf F\mathbf t_c|}.$$

由於局部 shear 可能使兩個變形後方向不再正交，不能直接將它們當成 orthonormal optical frame。可在 tangent plane 內以正交化方式建立局部基底：

$$\mathbf e_w=\mathbf a_w,\qquad\mathbf e_c=\frac{\mathbf a_c-(\mathbf a_c\cdot\mathbf e_w)\mathbf e_w}{|\mathbf a_c-(\mathbf a_c\cdot\mathbf e_w)\mathbf e_w|},\qquad\mathbf e_n=\mathbf e_w\times\mathbf e_c.$$

若分母為零，表示兩個方向在當前構形中退化，該點不能建立此 optical frame，必須回報退化或使用受控的鄰域 fallback；不能以任意常數掩蓋退化。

若介電張量在材料主軸基底 $`(w,c,n)`$ 中具有分量 $`\varepsilon^{\mathrm{mat}}_{ab}`$，且該材料主軸相對於布面隨材料旋轉，則在當前正交基底中的座標分量為：

$$\varepsilon^{\mathrm{lab}}_{ij}=\sum_{a,b\in\{w,c,n\}}e_{a,i}\varepsilon^{\mathrm{mat}}_{ab}e_{b,j}.$$

此式只作座標旋轉，並不自動描述 strain-induced birefringence。若拉伸或壓縮會改變聚合物鏈段取向、結晶取向或光軸，則 $`\varepsilon^{\mathrm{mat}}_{ab}`$ 本身也會依 deformation state 改變；其 strain-optic relation 必須透過偏振光學量測或獨立材料研究校準，不能僅由 mechanics solver 的 $`\mathbf F`$ 推出數值。

同一個 deformation gradient 亦可用來更新 wale／course stretch 與當前夾角。令 surface right Cauchy–Green metric $`\mathbf C_s=\mathbf F^T\mathbf F`$，則：

$$\lambda_w=\sqrt{\frac{\mathbf t_w\cdot\mathbf C_s\mathbf t_w}{\mathbf t_w\cdot\mathbf t_w}},\qquad\lambda_c=\sqrt{\frac{\mathbf t_c\cdot\mathbf C_s\mathbf t_c}{\mathbf t_c\cdot\mathbf t_c}}.$$

$$\cos\theta=\frac{\mathbf t_w\cdot\mathbf C_s\mathbf t_c}{\sqrt{(\mathbf t_w\cdot\mathbf C_s\mathbf t_w)(\mathbf t_c\cdot\mathbf C_s\mathbf t_c)}}.$$

這些量要求參考切向量非零、線性獨立，且變形後方向不退化。它們可用來更新微結構方向、loop geometry 及可能的 optical frame，但 stretch 值本身不等於介電張量的變化。

若參考布面兩個獨立切向量為 $`\mathbf t_1,\mathbf t_2`$，變形後局部面積倍率為：

$$J_s=\frac{|(\mathbf F\mathbf t_1)\times(\mathbf F\mathbf t_2)|}{|\mathbf t_1\times\mathbf t_2|}.$$

$`J_s`$ 只描述布面局部面積變化；它本身不等於開孔率，也不能推得紗線直徑、厚度或纖維複數折射率。開孔邊界會同時受 loop geometry、紗線半徑、接觸／遮蔽及視線方向影響。因此正確次序是先以變形映射更新整條 loop centerline 與 yarn geometry，再沿 view ray 計算實際可見孔隙，最後依第 3.4 節的 pixel footprint weighted partition 求 $`\phi_{\mathrm{open}}`$。

纖維到 ply／yarn 的分層聚合可參考已發表的 textile shading 研究；但它們處理的纖維／布料模型與本專案薄型黑色 hosiery 不完全相同。必須保留 sample geometry、光譜資料與伸長條件差異，不能把論文的 shader parameters 當成本專案材料係數。[參考文獻 3、4、5]

## 5. 從光譜到人眼與顯示器

令 $`L_o(\lambda)`$ 為指定視線方向到達觀察者的 spectral radiance，單位為 $`\mathrm{W\,m^{-2}\,sr^{-1}\,nm^{-1}`$；# HOSIERY_PHY_OPTICS_MODEL — 褲襪光譜物理光學外觀模型

- 範圍：本文件建立纖維、紗線、針織幾何至像素光譜外觀的光學模型；不建立拉伸本構、穿著預應變、接觸、摩擦、碰撞或布料動力學。力學部分見 [HOSIERY_PHY_MECH_MODEL.md](HOSIERY_PHY_MECH_MODEL.md)。
- 狀態：研究模型與校準方案；不是已校準材料規格，也不是 renderer implementation。
- 程式檢視基準：main branch 的 silk.html，檢查時 blob a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57。
- 目標：由可量測的材料光學響應、紗線方向、針織線圈幾何、變形與場景光譜，預測不同光源、偏振、視角、伸長及觀看距離下的反射、透射與顏色，再將模型降階至即時渲染。

## 1. 結論與模型邊界

絲襪外觀不是單一 base RGB、alpha 或均勻薄膜的結果。至少有三種不同來源的方向性，必須分開描述：

1. **纖維材料本徵光學異向性**：聚合物鏈段取向、結晶取向、染料與加工狀態可能使複數介電響應依偏振方向不同；在適當的連續介質尺度上，以複數介電張量描述。
2. **纖維／紗線結構異向性**：長纖維排列、紗線捻度、包覆、filament packing 及紗束截面使散射與遮蔽依紗線方向而變；其輸入是幾何與方向分布，不應全部塞進單纖維介電張量。
3. **針織拓樸與孔隙異向性**：wale／course 方向、loop topology、孔隙形狀和穿著變形決定視線可見的開孔與紗線覆蓋區；這是幾何可見性問題，不等同於材料本體的 birefringence。

三者可以同時存在，但所需模型不同。介電張量只描述指定 homogenization 尺度內的局部材料電磁響應；它不會自動產生線圈孔洞、紗線接觸或方向性遮蔽。反過來，程序化線圈紋理也不能代替複數介電響應或偏振傳輸。

建議的物理計算順序是：

1. 量測纖維或聚合物的光譜複數介電張量及其方向依賴；若無法直接量測，將其標為 unknown／uncalibrated。
2. 依纖維截面、入射方向與偏振求解 Maxwell boundary-value problem，取得複數場、功率通量與散射截面。
3. 依 filament packing、纖維方向分布、紗線截面及針織幾何，將 fiber response 聚合為 yarn response；只有 homogenization 條件成立時才使用 bulk transport coefficients。
4. 依實際變形後的 loop geometry 計算孔隙 visibility、紗線遮蔽及 view-dependent coverage。
5. 對孔隙路徑與紗線覆蓋路徑分別求取光譜 radiance，再對 pixel footprint 積分。
6. 最後才由光譜 radiance 計算 CIE XYZ，轉換至指定 display color space。

這個架構可降低對手工繪製高解析度 knit／reflection texture 的依賴，但不代表完全不需要貼圖。染料不均、slub、磨損、接縫及個別樣本瑕疵仍是殘差資料。沒有目標黑色褲襪的成分、結構、複數介電響應、伸長狀態及角度解析光學量測時，只能稱為 physics-based but uncalibrated model，不能宣稱精確描述某個 denier 的實物。

## 2. 從各向異性 Maxwell 方程到纖維散射

### 2.1 線性各向異性單色場的 Maxwell 解

先固定本節的局部模型假設：

- 介質在考慮的局部區域內均勻、線性、局部響應；介電響應可依頻率變化。
- 介質非磁性，磁導率為真空磁導率；沒有自由體電荷與自由體電流，也沒有外加表面電流。
- 使用時間因子 $`e^{-i\omega t}`$，其中角頻率 $`\omega>0`$。
- 以三維直角座標分量表示場與材料係數。下標 $`i,j,k,m`$ 均取 $`1,2,3`$；重複指標不採 Einstein convention，所有求和均明寫。
- 相對介電響應是複數二階張量 $`\varepsilon_{ij}(\omega)`$。它在一般座標系不必對角化；只有在主軸座標系且材料具相應對稱性時，才可化為對角分量。若材料具有 magneto-optic 或其他非互易響應，亦不可先驗假定 $`\varepsilon_{ij}=\varepsilon_{ji}`$。

電位移分量定義為：

$$D_i=\epsilon_0\sum_{j=1}^{3}\varepsilon_{ij}E_j.$$

在上述假設下，無源 Maxwell 方程的分量形式為：

$$\sum_{j,k=1}^{3}\epsilon_{ijk}\frac{\partial E_k}{\partial x_j}=i\omega\mu_0H_i,\qquad\sum_{j,k=1}^{3}\epsilon_{ijk}\frac{\partial H_k}{\partial x_j}=-i\omega\epsilon_0\sum_{j=1}^{3}\varepsilon_{ij}E_j.$$

其中 $`\epsilon_{ijk}`$ 是 Levi-Civita 符號；它負責表示 curl 的分量排列，與材料介電張量 $`\varepsilon_{ij}`$ 不同。這兩式不是各向同性假設：各向異性已完整保留在 $`\varepsilon_{ij}`$ 的分量耦合中。

在一個均勻區域內考慮單色平面波，令：

$$E_i(\mathbf x,t)=E_{i0}\exp\left(i\sum_{j=1}^{3}k_jx_j-i\omega t\right),\qquad H_i(\mathbf x,t)=H_{i0}\exp\left(i\sum_{j=1}^{3}k_jx_j-i\omega t\right).$$

波數分量 $`k_j`$ 在吸收介質中一般是複數。將空間微分替換為 $`ik_j`$，Maxwell 方程成為：

$$\sum_{j,k=1}^{3}\epsilon_{ijk}k_jE_k=\omega\mu_0H_i,\qquad\sum_{j,k=1}^{3}\epsilon_{ijk}k_jH_k=-\omega\epsilon_0\sum_{j=1}^{3}\varepsilon_{ij}E_j.$$

第一式表示 $`\mathbf H`$ 由 $`\mathbf k`$ 與 $`\mathbf E`$ 的方向關係決定；將它代入第二式，並使用 Levi-Civita contraction identity，可將磁場消去。令真空波數 $`k_0=\omega\sqrt{\epsilon_0\mu_0}=\omega/c`$，便得到電場分量的齊次線性方程：

$$\sum_{j=1}^{3}\left(k_ik_j-\delta_{ij}\sum_{m=1}^{3}k_m^2+k_0^2\varepsilon_{ij}\right)E_j=0,\qquad i=1,2,3.$$

這一步只使用 Maxwell 方程、均勻介質的平面波假設及 $`\mu_r=1`$；沒有將 $`\varepsilon_{ij}`$ 當成純量。定義純量係數 $`A_{ij}=k_ik_j-\delta_{ij}\sum_m k_m^2+k_0^2\varepsilon_{ij}`$，非零電場解存在的條件是三條齊次方程線性相依。為避免引入矩陣或 determinant notation，該條件直接展開為：

$$A_{11}A_{22}A_{33}+A_{12}A_{23}A_{31}+A_{13}A_{21}A_{32}-A_{13}A_{22}A_{31}-A_{12}A_{21}A_{33}-A_{11}A_{23}A_{32}=0.$$

這個色散條件決定給定頻率與傳播方向下允許的波數；再代回三條分量方程，求其非零電場分量比例，便得到相應 eigenmode 的 polarization。對通常非退化的透明或吸收各向異性介質，給定傳播方向通常有兩個向前傳播的 eigenmodes；在 optic axis、mode degeneracy 或 exceptional-point 等特殊情況，必須另外檢查根與本徵向量是否退化，不能機械地假定永遠有兩個獨立模式。

由 Maxwell divergence equation 還可得到：

$$\sum_{i=1}^{3}k_iD_i=\epsilon_0\sum_{i,j=1}^{3}k_i\varepsilon_{ij}E_j=0.$$

因此一般各向異性材料只要求電位移 $`\mathbf D`$ 與波向量 $`\mathbf k`$ 滿足此橫向條件；不能一概把電場 $`\mathbf E`$ 當成與 $`\mathbf k`$ 垂直。只有在特定介電張量與傳播方向下，兩者才會同時呈現簡化的正交關係。

例如局部材料主軸取為 wale、course、normal，且該座標系內的相對介電張量為對角形式 $`\varepsilon_{ww},\varepsilon_{cc},\varepsilon_{nn}`$。若波沿 normal 軸傳播，令 $`\mathbf k=(0,0,q)`$，則三條分量方程化為：

$$\left(k_0^2\varepsilon_{ww}-q^2\right)E_w=0,\qquad\left(k_0^2\varepsilon_{cc}-q^2\right)E_c=0,\qquad k_0^2\varepsilon_{nn}E_n=0.$$

在 $`\varepsilon_{nn}\ne0`$ 且兩個橫向 eigenvalues 不退化時，兩個 eigenmodes 分別沿 wale 與 course 偏振，其複數波數為 $`q_w=k_0\sqrt{\varepsilon_{ww}}`$ 與 $`q_c=k_0\sqrt{\varepsilon_{cc}}`$。這個例子清楚顯示：同一個 propagation direction 可有不同 phase velocity 與 attenuation；不能用一個不分偏振的 $`\tilde n=n+i\kappa`$ 取代整個各向異性材料。

任意入射偏振通常是兩個 eigenmodes 的線性組合。沿 normal 軸的簡化表示為：

$$\mathbf E(z)=a_w\mathbf e_w\exp(iq_wz)+a_c\mathbf e_c\exp(iq_cz).$$

其中 $`a_w,a_c`$ 由界面入射條件決定，$`\mathbf e_w,\mathbf e_c`$ 是兩個模式的電場 polarization vector。因 $`q_w`$ 與 $`q_c`$ 一般具有不同實部及虛部，兩模式的相位差、振幅比會隨傳播距離改變。若兩個模式在量測基底中不正交，總場強度還包含交叉項；故一般不能將整體強度寫成一條單一 Beer–Lambert exponential。若入射場恰好只激發其中一個 eigenmode，或兩個模式的傳播常數退化，才會回到單一模式的簡化衰減。這種 polarization evolution 與 mode interference 已在各向異性吸收介質的研究中明確分析；其晶體材料案例不能直接提供絲襪參數，但足以說明使用 scalar extinction coefficient 的限制。[參考文獻 10]

吸收應由電磁功率耗散推導，而不是將折射率虛部當作無條件適用的 scalar parameter。令極化向量為 $`P_i=\epsilon_0\sum_j(\varepsilon_{ij}-\delta_{ij})E_j`$，極化電流為 $`J_{p,i}=-i\omega P_i`$。時間平均電場對極化電流所做的功率密度是 $`q_{\mathrm{abs}}=\frac12\Re\sum_i E_i^*J_{p,i}`$。定義介電張量的 Hermitian dissipative part：

$$\eta_{ij}=\frac{\varepsilon_{ij}-\varepsilon_{ji}^*}{2i}.$$

代入極化電流並取實部，可得一般各向異性介質的局部吸收功率密度：

$$q_{\mathrm{abs}}=\frac{\omega\epsilon_0}{2}\sum_{i,j=1}^{3}E_i^*\eta_{ij}E_j.$$

對被動材料，$`\eta`$ 必須是 positive semidefinite，故任何允許的場態均不能產生負吸收功率。此條件是材料被動性的限制，不等於互易性；互易性另由 constitutive tensor 的對稱條件判定。把 $`q_{\mathrm{abs}}`$ 對纖維體積積分得到吸收功率，才可進一步定義截面或有效衰減係數。

對沿真實單位方向 $`\mathbf p`$ 傳播、波數為 $`q_m`$ 的單一均勻 eigenmode，場振幅沿 $`s`$ 以 $`\exp[-\Im(q_m)s]`$ 衰減，該模式的 time-averaged Poynting flux 因而以 $`\exp[-2\Im(q_m)s]`$ 衰減。此時才可定義該 eigenmode 的強度衰減係數：

$$\alpha_m=2\Im(q_m).$$

這個 $`\alpha_m`$ 依 propagation direction、eigenmode、波長及材料狀態而變；它不是對所有偏振都相同的 scalar absorption coefficient。若總場包含多個具有不同 $`q_m`$ 的相干 eigenmodes，交叉項會使 Poynting flux 不再是單一 exponential，須直接計算總場的 $`\frac12\Re(\mathbf E\times\mathbf H^*)`$ 或量測實際光譜透射，而不能任意擬合一個唯一 $`\alpha`$。

### 2.2 從各向異性纖維邊界值問題到散射量

上一節只處理均勻纖維材料內部。實際單絲有有限截面，纖維內外具有不同的介電響應；入射電磁波到達界面時，在沒有自由表面電流的條件下，切向電場及切向磁場必須連續。纖維的反射、折射、繞射與內部場因此由外部入射場、內外介電響應、纖維截面及界面條件共同決定。

對各向同性透射介質，可將邊界條件化為 familiar Fresnel s/p coefficients；但各向異性透射介質一般有兩個不同的 transmitted eigenmodes，不能把 isotropic Fresnel coefficient 中的單一 $`\tilde n_2`$ 直接替換成一個平均折射率。令界面法線 $`\mathbf n`$ 由入射介質指向纖維介質，並在界面內選兩個正交切向方向 $`\alpha=1,2`$。若入射側為均勻各向同性介質，反射場可分解為 s/p 兩個波，透射側則以兩個非退化 eigenmodes 表示。切向相位匹配先固定各波的切向波數；再由各介質的色散關係選取向外傳播或向內衰減的法向波數分支。四個未知振幅 $`r_s,r_p,t_1,t_2`$ 由以下四條標量邊界方程決定：

$$E_{i,\alpha}+r_sE_{r,s,\alpha}+r_pE_{r,p,\alpha}=t_1E_{t,1,\alpha}+t_2E_{t,2,\alpha},\qquad \alpha=1,2.$$

$$H_{i,\alpha}+r_sH_{r,s,\alpha}+r_pH_{r,p,\alpha}=t_1H_{t,1,\alpha}+t_2H_{t,2,\alpha},\qquad \alpha=1,2.$$

這四個方程是切向 $`\mathbf E`$ 與 $`\mathbf H`$ 連續的直接分量形式；模式場分量由前一節的 anisotropic eigenproblem 求得。若 eigenmodes 退化、成為 evanescent mode，或透射側同時包含多重反射，必須依完整 boundary-value problem 調整解的基底，不能固定使用上式的非退化兩模式參數化。

振幅係數本身不是能量反射率／透射率。對每側總場使用 time-averaged Poynting vector：

$$\mathbf S=\frac12\Re(\mathbf E\times\mathbf H^*).$$

在上述法線方向約定下，入射功率通量為 $`\Phi_i=\mathbf S_i\cdot\mathbf n>0`$；反射功率通量為 $`-\mathbf S_r\cdot\mathbf n`$；透射功率通量為 $`\mathbf S_t\cdot\mathbf n`$。因此：

$$R=\frac{-\mathbf S_r\cdot\mathbf n}{\mathbf S_i\cdot\mathbf n},\qquad T=\frac{\mathbf S_t\cdot\mathbf n}{\mathbf S_i\cdot\mathbf n}.$$

$`\mathbf S_r`$、$`\mathbf S_t`$ 必須由各側總場計算；若多個相干模式同時存在，不可只分別加總各模式的 $`|t_m|^2`$ 而忽略交叉項。對無源、被動的有限樣本，將所有反射及透射出射通道完整計入後，剩餘比例才是吸收；半無限吸收介質的界面透射通量則會在材料內持續耗散，並不是穿過某個有限厚度樣本後的總透射率。

對長度為 $`\ell`$ 的有限纖維段，令 $`P_{\mathrm{abs}}`$ 為吸收功率、$`P_{\mathrm{sca}}`$ 為散射至所有已定義出射方向的功率，$`I_{\mathrm{inc}}`$ 為入射 irradiance。有限纖維段的三維截面定義為：

$$C_{\mathrm{abs},f}=\frac{P_{\mathrm{abs}}}{I_{\mathrm{inc}}},\qquad C_{\mathrm{sca},f}=\frac{P_{\mathrm{sca}}}{I_{\mathrm{inc}}}.$$

其單位為 $`\mathrm{m}^2`$。對足夠長且截面沿軸近似不變的纖維，可改用 per-unit-length cross-section：

$$c_{\mathrm{abs},f}=\frac{P_{\mathrm{abs}}}{I_{\mathrm{inc}}\ell},\qquad c_{\mathrm{sca},f}=\frac{P_{\mathrm{sca}}}{I_{\mathrm{inc}}\ell}.$$

其單位為 $`\mathrm m`$。以上量均依賴波長、纖維軸向、入射方向及偏振；對各向異性材料還依賴介電張量主軸與纖維截面方向。它們與材料內部的 $`q_{\mathrm{abs}}`$ 及模式衰減係數 $`\alpha_m`$ 是不同定義的量，不能直接互換。

若纖維截面近似圓形且足夠長，可比較 infinite-cylinder scattering 的解析解；一般截面或非均勻材料則可考慮 T-matrix、FEM 或 FDTD。選擇 solver 前須確認其是否保留複數介電張量、偏振、吸收與目標截面幾何；不能用只支援 isotropic index 的 solver 假裝求得完整各向異性響應。[參考文獻 7、8]

### 2.3 波動尺度與近似選擇

對特徵半徑為 $`a`$ 的纖維截面，定義無因次 size parameter：

$$x=\frac{2\pi a}{\lambda_0}.$$

它只表示截面尺度相對於真空波長的量級，不是誤差界，也不存在對所有截面、介電張量、偏振及入射方向都成立的單一 solver 分界。

- $`x`$ 不大時，繞射、相位、截面形狀及偏振耦合通常不可忽略；應使用適用的 cylinder／T-matrix 解或 FEM／FDTD。
- $`x`$ 很大時，可評估局部反射／折射的幾何光學近似，再以 diffraction correction 或經量測驗證的散射近似補足波動效應。
- 中間區域須比較候選 solver 與高精度解／實測的誤差；若材料具有不同主軸折射率或吸收率，測試組必須涵蓋不同偏振與方位。
- 當纖維間距與波長相近、接觸或近場耦合顯著時，孤立單纖維 solver 不能直接代表整束 yarn；需改用 yarn-level field solve 或實測有效 response。

Yamada 與 Kurosaki 的纖維集合體研究以單纖維表面鏡面反射及 Fraunhofer diffraction 建立大 size-parameter 近似，並與 exact solutions 比較；該文報告的 size parameter 大於 50 及 absorption index 大於 0.1，只是其模型與誤差條件的結果，不是所有 hosiery fibers 的通用 solver 門檻。[參考文獻 2]

## 3. 開孔針織物的光傳輸

絲襪不是完整、均勻、無孔的薄塑膠片。到達觀察者的光至少有兩種主要路徑：穿過線圈孔隙，或穿過紗線覆蓋區。後者還包含纖維表面反射、纖維內吸收、紗束散射及多重反射。像素層級可以混合兩種路徑，但不能把孔隙比例、紗線透射及 fragment alpha 當成同一個物理量。

### 3.1 孔隙路徑

光線穿過相鄰 loop／yarn 之間的開口，再與背後的皮膚、衣物或背景互動。孔隙路徑取決於：

- course／wale 密度、stitch length、線圈曲線與紗線直徑；
- 穿著伸長、局部 shear、紗線滑移、loop 接觸及 garment deformation；
- 入射方向、觀察方向、腿部曲率及 self-occlusion；
- 背景材質的光譜反射與陰影；
- pixel footprint 對微小開口的投影及濾波。

因此有效孔隙比例是 view-dependent geometric visibility，不是單由 denier 決定，也不必等於 UV alpha map 的灰階平均。

### 3.2 纖維／紗線路徑

光落在紗線覆蓋區後，可能在不同纖維表面反射、進入聚合物後吸收或折射、由其他纖維散射，並在紗束內多次相互作用。若纖維材料本身具有 birefringence，散射結果亦依偏振與光軸方向改變。為避免將不同尺度的量混在一起，至少須分開：

- $`q_{\mathrm{abs}}`$：單位纖維體積的局部吸收功率密度，單位 $`\mathrm{W\,m^{-3}}`$。
- $`C_{\mathrm{abs},f}`$、$`C_{\mathrm{sca},f}`$：有限纖維段的三維截面，單位 $`\mathrm{m^2}`$。
- $`c_{\mathrm{abs},f}`$、$`c_{\mathrm{sca},f}`$：長纖維的 per-unit-length 截面，單位 $`\mathrm m`$。
- $`\mu_{a,\mathrm{eff}}`$、$`\mu_{s,\mathrm{eff}}`$：滿足 homogenization 條件後，紗束連續介質模型的有效吸收／散射係數，單位 $`\mathrm{m^{-1}}`$。

其中單纖維的吸收截面需由場解積分得到；紗束係數則還要包含纖維長度密度、方向分布、packing 及纖維相關性。不存在從某個 denier 直接算出全部這些量的通用代數關係。

### 3.3 由偏振解析場到雙側 rendering equation

各向異性 Maxwell field solve 的輸出是複數電磁場，並不天然是 scalar RGB 或單一 scalar BRDF。若不同偏振狀態的反射、透射不同，應保留 polarization information 到場景 radiance 計算。

在固定 propagation direction 的橫向正交基底中，令兩個複數電場分量為 $`E_1,E_2`$。以時間平均或適當的 coherence average 定義 Stokes components：

$$S_0=|E_1|^2+|E_2|^2,\qquad S_1=|E_1|^2-|E_2|^2.$$

$$S_2=2\Re(E_1E_2^*),\qquad S_3=-2\Im(E_1E_2^*).$$

$`S_0`$ 表示總強度；$`S_1`$、$`S_2`$ 描述線偏振分量，$`S_3`$ 描述圓偏振分量。$`S_3`$ 的正負依選定橫向基底及 handedness convention；整份資料庫、入射方向與出射方向的基底轉換必須一致。對非完全偏振或不相干照明，Stokes components 應由適當的時間／統計平均取得，而不是將不相干場振幅直接相加。

令 $`M_{r,ab}^{++}`$ 表示正側入射至正側出射的 Mueller kernel element，$`M_{t,ab}^{-+}`$ 表示背側入射至正側出射的 Mueller kernel element；$`a,b=0,1,2,3`$。依本節定義，kernel 已包括所選兩側 radiance convention、偏振基底轉換及必要的折射率／方向 Jacobian，其單位為 $`\mathrm{sr^{-1}}`$。沿用局部法線 $`\mathbf n`$ 指向正側的慣例，兩側入射共同造成正側出射 Stokes radiance：

$$S_{o,a}^+(\lambda,\omega_o)=\int_{\Omega_+}\sum_{b=0}^{3}M_{r,ab}^{++}(\lambda,\omega_i,\omega_o)S_{i,b}^+(\lambda,\omega_i)|\mathbf n\cdot\omega_i|\,d\omega_i+\int_{\Omega_-}\sum_{b=0}^{3}M_{t,ab}^{-+}(\lambda,\omega_i,\omega_o)S_{i,b}^-(\lambda,\omega_i)|\mathbf n\cdot\omega_i|\,d\omega_i.$$

此式由線性場響應在入射方向及偏振統計上的疊加得到；其成立條件是材料在該頻帶可視為線性、elastic scattering，且沒有未建模的 wavelength conversion。若存在 fluorescence，kernel 必須同時依賴入射與出射波長；不能仍使用單一波長的 elastic form。

若輸入為 unpolarized illumination，且 renderer／sensor 只讀取總強度，則可在指定偏振平均之後將 Stokes equation 降階為 scalar spectral BSDF／BTDF equation。這不是說各向異性效應消失，而是將偏振變化對所量測強度的影響吸收到該特定入射條件與量測幾何下的有效 kernel。若材料或照明對偏振敏感，或要跨不同光源與方向預測，就必須保留 Stokes／Mueller response；不能只保存一個未定義的 scalar reflectance。

$`L_i^-`$ 表示由背側場景（例如皮膚）形成、朝向絲襪入射的 spectral radiance；皮膚的反射已在背側場景中計算。透射項不是把膚色 RGB 直接加到絲襪顏色，而是將背側入射光經絲襪的方向性、偏振相關傳輸後，計入觀察方向。

### 3.4 從 pixel footprint 積分導出開孔混合近似

令 $`A_p`$ 為一個 pixel 對應到布面的 footprint，$`W(\mathbf x)\geq0`$ 為該 pixel 的重建／濾波權重（包含 surface-to-pixel projection Jacobian 與 pixel reconstruction filter）。令 $`\chi_{\mathrm{open}}(\mathbf x)`$ 在視線穿過實際線圈孔隙時為 1，否則為 0。pixel 的 spectral radiance 是 footprint 內 radiance 的加權平均：

$$L_p(\lambda)=\frac{\int_{A_p}W(\mathbf x)L_o(\mathbf x,\lambda)\,dA}{\int_{A_p}W(\mathbf x)\,dA}.$$

令 $`A_o`$ 與 $`A_c`$ 分別為 footprint 中穿過孔隙及被紗線覆蓋的互斥子區域，定義有效開孔比例：

$$\phi_{\mathrm{open}}=\frac{\int_{A_o}W(\mathbf x)\,dA}{\int_{A_p}W(\mathbf x)\,dA}.$$

孔隙區與覆蓋區的 weighted mean radiance 分別為：

$$L_{\mathrm{pore}}(\lambda)=\frac{\int_{A_o}W(\mathbf x)L_o(\mathbf x,\lambda)\,dA}{\int_{A_o}W(\mathbf x)\,dA},\qquad L_{\mathrm{covered}}(\lambda)=\frac{\int_{A_c}W(\mathbf x)L_o(\mathbf x,\lambda)\,dA}{\int_{A_c}W(\mathbf x)\,dA}.$$

由 $`A_p=A_o\cup A_c`$ 且兩子區域不相交，將 pixel footprint 積分拆成兩項後得到：

$$L_p(\lambda)=\phi_{\mathrm{open}}L_{\mathrm{pore}}(\lambda)+(1-\phi_{\mathrm{open}})L_{\mathrm{covered}}(\lambda).$$

這是 weighted partition identity，不要求孔隙區或覆蓋區 radiance 各自均勻。當 $`\phi_{\mathrm{open}}=0`$ 或 $`\phi_{\mathrm{open}}=1`$ 時，權重為零的子區 mean 不計算，以避免零分母。$`L_{\mathrm{pore}}`$ 是孔隙後方場景提供的 radiance；$`L_{\mathrm{covered}}`$ 是紗線區的出射 radiance，內含 yarn reflection、fiber/yarn transmission 與多重散射。

這個近似只處理面積分割與 pixel filtering；孔隙邊緣遮蔽、紗線重疊、各向異性散射及局部多重散射須由幾何解析度或有效 BSDF／BTDF 表示。不能藉由任意調整 alpha 取代這些機制。

### 3.5 被動性、互易性與能量檢查

被動材料不會產生淨能量增益。對任一固定入射方向、偏振或 Stokes state，須將正反兩側所有出射方向的 Poynting flux 積分，再除以入射功率通量；在沒有 emission、wavelength conversion 或其他外加能量源時，反射與透射的總出射功率比例不得大於 1。未進入出射通道的能量才可歸入吸收或模型未解析的耗散。

在偏振解析模型中，這項限制必須對所有物理允許的入射 polarization state 成立；不能只檢查某一個線偏振。若使用 scalar BSDF／BTDF，則該 scalar model 必須是明確指定入射偏振統計與 detector averaging 後的能量一致近似。

Passivity 與 reciprocity 是不同性質。Passivity 是耗散／能量增益限制；reciprocity 來自 reciprocal constitutive response。對局部線性、無 magneto-optic bias、無非互易耦合且採一般介電／磁性張量描述的材料，互易性要求 constitutive tensors 具有相應對稱性；本文件的非磁性純介電模型中，對應條件為 $`\varepsilon_{ij}=\varepsilon_{ji}`$。若存在磁光偏置或非對稱 constitutive tensor，不能直接套用此條件。跨越不同折射率介質時，BSDF／BTDF 的 reciprocity relation 還會依 radiance convention 帶有方向與折射率因子；應先固定 kernel 定義再檢查，不能直接將不同文獻的 BTDF 數值互換。

## 4. 分層幾何與各向異性光學方向

| 層級 | 必要幾何／材料輸入 | 要產生的物理量 |
|---|---|---|
| Fiber material | 聚合物／染料、結晶與鏈段取向、複數介電張量、波長與溫度 | eigenmode、phase／attenuation、偏振相關 Fresnel／散射 |
| Fiber geometry | 單絲截面、半徑、表面形貌、軸向與入射方向 | 光譜反射、折射、吸收、繞射及偏振散射 |
| Ply／yarn | filament count、DPF、纖維方向分布、捻度／包覆結構、packing、紗線截面 | 紗線反射／透射、方向性散射、多重散射與 self-occlusion |
| Knit | stitch topology、loop curve／長度、course／wale pitch、接觸與孔隙 | view-dependent opening、coverage、紗線可見性及線圈遮蔽 |
| Deformation | mechanics solver 的 deformation gradient、course／wale stretch 與 shear | 更新紗線軸向、局部 optical frame、loop geometry 及孔隙可見性 |
| Pixel／scale | view、light、pixel footprint、可見微結構與偏振平均條件 | spectral BSDF／BTDF 或降階 lookup response |

### 4.1 從 deformation gradient 推導紗線方向與介電張量座標

令 $`\mathbf X`$ 是參考布面位置，$`\boldsymbol\chi(\mathbf X)`$ 是變形後位置，surface deformation gradient $`\mathbf F`$ 定義為 $`\mathbf F\mathbf v=D\boldsymbol\chi(\mathbf X)[\mathbf v]`$。參考 wale／course tangent $`\mathbf t_w,\mathbf t_c`$ 因此變成 $`\mathbf F\mathbf t_w`$ 與 $`\mathbf F\mathbf t_c`$。非零且不退化時，其單位方向為：

$$\mathbf a_w=\frac{\mathbf F\mathbf t_w}{|\mathbf F\mathbf t_w|},\qquad\mathbf a_c=\frac{\mathbf F\mathbf t_c}{|\mathbf F\mathbf t_c|}.$$

由於局部 shear 可能使兩個變形後方向不再正交，不能直接將它們當成 orthonormal optical frame。可在 tangent plane 內以正交化方式建立局部基底：

$$\mathbf e_w=\mathbf a_w,\qquad\mathbf e_c=\frac{\mathbf a_c-(\mathbf a_c\cdot\mathbf e_w)\mathbf e_w}{|\mathbf a_c-(\mathbf a_c\cdot\mathbf e_w)\mathbf e_w|},\qquad\mathbf e_n=\mathbf e_w\times\mathbf e_c.$$

若分母為零，表示兩個方向在當前構形中退化，該點不能建立此 optical frame，必須回報退化或使用受控的鄰域 fallback；不能以任意常數掩蓋退化。

若介電張量在材料主軸基底 $`(w,c,n)`$ 中具有分量 $`\varepsilon^{\mathrm{mat}}_{ab}`$，且該材料主軸相對於布面隨材料旋轉，則在當前正交基底中的座標分量為：

$$\varepsilon^{\mathrm{lab}}_{ij}=\sum_{a,b\in\{w,c,n\}}e_{a,i}\varepsilon^{\mathrm{mat}}_{ab}e_{b,j}.$$

此式只作座標旋轉，並不自動描述 strain-induced birefringence。若拉伸或壓縮會改變聚合物鏈段取向、結晶取向或光軸，則 $`\varepsilon^{\mathrm{mat}}_{ab}`$ 本身也會依 deformation state 改變；其 strain-optic relation 必須透過偏振光學量測或獨立材料研究校準，不能僅由 mechanics solver 的 $`\mathbf F`$ 推出數值。

同一個 deformation gradient 亦可用來更新 wale／course stretch 與當前夾角。令 surface right Cauchy–Green metric $`\mathbf C_s=\mathbf F^T\mathbf F`$，則：

$$\lambda_w=\sqrt{\frac{\mathbf t_w\cdot\mathbf C_s\mathbf t_w}{\mathbf t_w\cdot\mathbf t_w}},\qquad\lambda_c=\sqrt{\frac{\mathbf t_c\cdot\mathbf C_s\mathbf t_c}{\mathbf t_c\cdot\mathbf t_c}}.$$

$$\cos\theta=\frac{\mathbf t_w\cdot\mathbf C_s\mathbf t_c}{\sqrt{(\mathbf t_w\cdot\mathbf C_s\mathbf t_w)(\mathbf t_c\cdot\mathbf C_s\mathbf t_c)}}.$$

這些量要求參考切向量非零、線性獨立，且變形後方向不退化。它們可用來更新微結構方向、loop geometry 及可能的 optical frame，但 stretch 值本身不等於介電張量的變化。

若參考布面兩個獨立切向量為 $`\mathbf t_1,\mathbf t_2`$，變形後局部面積倍率為：

$$J_s=\frac{|(\mathbf F\mathbf t_1)\times(\mathbf F\mathbf t_2)|}{|\mathbf t_1\times\mathbf t_2|}.$$

$`J_s`$ 只描述布面局部面積變化；它本身不等於開孔率，也不能推得紗線直徑、厚度或纖維複數折射率。開孔邊界會同時受 loop geometry、紗線半徑、接觸／遮蔽及視線方向影響。因此正確次序是先以變形映射更新整條 loop centerline 與 yarn geometry，再沿 view ray 計算實際可見孔隙，最後依第 3.4 節的 pixel footprint weighted partition 求 $`\phi_{\mathrm{open}}`$。

纖維到 ply／yarn 的分層聚合可參考已發表的 textile shading 研究；但它們處理的纖維／布料模型與本專案薄型黑色 hosiery 不完全相同。必須保留 sample geometry、光譜資料與伸長條件差異，不能把論文的 shader parameters 當成本專案材料係數。[參考文獻 3、4、5]

## 5. 從光譜到人眼與顯示器

令 $`L_o(\lambda)`$ 為指定視線方向到達觀察者的 spectral radiance，單位為 $`\mathrm{W\,m^{-2}\,sr^{-1}\,\bar x,\bar y,\bar z`$ 是所選標準觀察者的 colour-matching functions。CIE XYZ 是由完整出射光譜作線性加權積分：

$$X=k\int_{\lambda_{\min}}^{\lambda_{\max}}L_o(\lambda)\bar{x}(\lambda)\,d\lambda,\qquad Y=k\int_{\lambda_{\min}}^{\lambda_{\max}}L_o(\lambda)\bar{y}(\lambda)\,d\lambda,\qquad Z=k\int_{\lambda_{\min}}^{\lambda_{\max}}L_o(\lambda)\bar{z}(\lambda)\,d\lambda.$$

若要由絕對光譜 radiance 取得 photopic luminance，且採用 CIE 1931 2° observer，則取 $`k=683\ \mathrm{lm\,W^{-1}}`$；所得 $`Y`$ 的單位為 $`\mathrm{cd\,m^{-2}}`$，因 $`\mathrm{lm\,sr^{-1}}=\mathrm{cd}`$。若 $`L_o`$ 以每 nm 光譜密度表示，積分變數與資料步長也須以 nm 表示。絕對尺度不可對每個 pixel 或材料各自 normalize，否則亮度比較失去共同基準。

若只需要相對色度，可先指定共同 reference spectrum $`S_{\mathrm{ref}}(\lambda)`$，例如相同觀察幾何下的 reference white，令 $`k=100/\int S_{\mathrm{ref}}(\lambda)\bar y(\lambda)\,d\lambda`$，再把同一個 $`k`$ 用於全部待比較樣本。若以物體反射率表示，$`S_{\mathrm{ref}}`$ 必須由指定 illuminant 與 reference diffuser 定義；不能讓每個樣本各自選擇 normalization constant。

光譜積分只把已形成的 radiance 轉成三刺激值，不會由 XYZ 反推出唯一的材料光譜。有限維 XYZ 資訊不足以唯一決定任意光譜反射率；RGB 照片更不能唯一還原材料複數折射率或完整偏振響應。CIE 1931 2° observer 的官方資料集提供 1 nm wavelength steps，離散實作應依實際 wavelength spacing 作數值積分，而不是把每個 band 無條件等權相加。[參考文獻 6]

正確順序是先由光源光譜、材料光譜傳輸、偏振平均條件及場景幾何得到 $`L_o(\lambda)`$，再積分為 XYZ，經指定 RGB primaries／white point 的線性轉換得到 linear RGB，最後才執行 tone mapping、display transfer function encoding 與 display color management。使用不同白點時須明確指定 chromatic adaptation。不可在光譜求解前先把材料壓成 base RGB，否則會失去不同光源下的 metamerism 與波長相關吸收資訊。

即時渲染不一定要逐一追蹤 1 nm 波段。可將材料光譜壓縮成 spectral basis 或少數由量測選出的 bands，再預計算偏振／方向相關的 BSDF／BTDF lookup response；basis 維度須由 held-out samples 的光譜與色差誤差決定，不能任意指定固定頻帶數。若 renderer 不追蹤偏振，須先說明其使用的入射偏振統計與平均條件。

## 6. 為何不需要把 QED 放進每個 pixel

Maxwell equations 描述經典電磁場；QED 描述更底層的量子化場及光子統計。聚合物的電子結構、分子躍遷、結晶與鏈段取向會影響其介電響應，因此各向異性的 $`\varepsilon_{ij}(\omega)`$ 並非與微觀量子物理無關。但若研究尺度可由線性、局部的宏觀介電張量及量測光學常數描述，微觀效應已經進入其有效響應；renderer 再逐 pixel 求解電子量子態，不會自動補回缺失的材料與幾何資料。

應區分下列計算層級：

1. **Maxwell field solver**：解複數電磁場，保留相位、偏振及必要的 near-field coupling；適合單纖維、纖維束或小型紗線代表體積。
2. **Polarization-resolved radiative transfer**：當不同散射路徑的相位在所考慮尺度上已被平均，才以 Stokes radiance、吸收／散射係數及 polarization transfer kernel 描述能量傳輸。
3. **Scalar radiative transfer**：只有在偏振已經依指定光源／偵測條件平均，或材料對所關心的偏振量測可視為不敏感時，才能將 Stokes equation 降階為 scalar radiance equation。
4. **Monte Carlo path tracing**：可用隨機抽樣估計 radiative-transfer integral 或 BSDF／BTDF 路徑貢獻；它抽樣的是模型定義的能量／機率分布，不是相干量子機率幅路徑積分。
5. **Quantum optics／QED**：只有研究目標涉及量子光源、光子統計、量子干涉或非線性量子光學等效應時，才有理由引入。若染料存在 fluorescence，則至少需要 wavelength conversion 與 emission model；只使用 elastic absorption／scattering kernel 並不足夠。

對纖維方向分布非均勻的紗束，令 $`\mathcal L_f`$ 為單位紗束體積內纖維中心線長度總和，單位 $`\mathrm{m^{-2}}`$；令 $`\rho(\mathbf u)`$ 為無頭尾軸向分布，滿足 $`\rho(\mathbf u)=\rho(-\mathbf u)`$ 及 $`\int_{S^2}\rho(\mathbf u)\,d\Omega_{\mathbf u}=1`$。若纖維在考慮尺度內可視為 independent scatterers，並忽略強 near-field coupling、packing correlation 及纖維接觸，則方向與偏振指定後的第一階有效係數為：

$$\mu_{a,\mathrm{eff}}(\lambda,\omega,\mathbf e)=\mathcal L_f\int_{S^2}\rho(\mathbf u)c_{a,f}(\lambda,\omega,\mathbf e,\mathbf u)\,d\Omega_{\mathbf u}.$$

$$\mu_{s,\mathrm{eff}}(\lambda,\omega,\mathbf e)=\mathcal L_f\int_{S^2}\rho(\mathbf u)c_{s,f}(\lambda,\omega,\mathbf e,\mathbf u)\,d\Omega_{\mathbf u}.$$

$`c_{a,f}`$、$`c_{s,f}`$ 是第 2.2 節定義的 per-unit-length cross-section，單位 $`\mathrm m`$；與 $`\mathcal L_f`$ 相乘後，$`\mu_{a,\mathrm{eff}}`$、$`\mu_{s,\mathrm{eff}}`$ 的單位才是 $`\mathrm{m^{-1}}`$。這些係數依纖維軸向、入射方向及偏振改變。若實際紗束具有明顯纖維接觸、緊密 packing 或 spatial correlation，獨立纖維截面不能直接相加；應以 yarn-level Maxwell simulation 或實際量測取得有效係數。上述式子只是有條件的 homogenization 近似，不代表 hosiery yarn 已符合 dilute-scattering condition。

在不考慮 emission、波長轉換，且採 scalar／polarization-averaged radiance 時，方向性媒介的 steady-state radiative-transfer equation 為：

$$\frac{dL(\mathbf x,\omega,\lambda)}{ds}=-[\mu_{a,\mathrm{eff}}(\mathbf x,\omega,\lambda)+\mu_{s,\mathrm{eff}}(\mathbf x,\omega,\lambda)]L(\mathbf x,\omega,\lambda)+\int_{4\pi}\mu_{s,\mathrm{eff}}(\mathbf x,\omega',\lambda)p(\mathbf x,\omega'\to\omega,\lambda)L(\mathbf x,\omega',\lambda)\,d\omega'.$$

$`p(\omega'\to\omega)`$ 是方向 phase function，單位 $`\mathrm{sr^{-1}}`$；對每個固定入射方向 $`\omega'`$，滿足 $`\int_{4\pi}p(\omega'\to\omega)\,d\omega=1`$。沿方向 $`\omega`$ 傳播的 radiance，在距離 $`ds`$ 內因吸收及 out-scattering 減少 $`[\mu_a(\omega)+\mu_s(\omega)]L(\omega)ds`$；從其他方向 $`\omega'`$ 散射進來的能量則是積分項。把兩者相加、除以 $`ds`$ 並取極限，得到上式。特別注意 out-scattering 使用當前傳播方向 $`\omega`$ 的消光係數，而 in-scattering 的散射來源係數使用入射方向 $`\omega'`$；將兩者都寫成同一個方向係數會破壞方向性介質的能量帳目。

若需要保留偏振，應改用 Stokes transfer components：

$$\frac{dS_a(\mathbf x,\omega,\lambda)}{ds}=-\sum_{b=0}^{3}K_{ab}(\mathbf x,\omega,\lambda)S_b(\mathbf x,\omega,\lambda)+\int_{4\pi}\sum_{b=0}^{3}P_{ab}(\mathbf x,\omega'\to\omega,\lambda)S_b(\mathbf x,\omega',\lambda)\,d\omega'.$$

其中 $`K_{ab}`$ 包含方向相關 extinction 與偏振耦合，$`P_{ab}`$ 是 polarization-resolved scattering phase kernel；它們須由纖維／紗束 scattering data 或量測建立。Scalar RTE 是此描述在指定偏振平均條件下的降階形式。兩種 radiative-transfer equation 都不保留相干路徑相位；若 near-field coupling 或 coherent interference 重要，就必須回到 Maxwell field solver，或以 yarn-level measured response 校準。

對一般寬頻照明的染色 hosiery，合理的模型階層是：在單纖維尺度以 anisotropic Maxwell solver 或經驗證的解析解建立光譜偏振散射資料；在紗束尺度視相關性與接觸選擇 yarn-level field solve、polarization-resolved radiative transfer、dual-scattering 或量測擬合；在針織尺度使用參數化 loop geometry 求孔隙與遮蔽；最後由 renderer 對 pixel footprint 積分。這樣才將 field-level polarization、energy transport、knit visibility 與 display color 的責任分開。

## 7. 減少貼圖需求的實際架構

建議採離線高精度、執行期降階的 hybrid pipeline：

1. **樣本描述**：保存材料組成、單絲／紗線／針織幾何、複數介電張量、偏振基底、單位、不確定度、來源及校準狀態。
2. **Fiber lookup generation**：依波長、纖維截面、軸向、入射／觀察方向及偏振，以 anisotropic Maxwell solver 或適用近似取得複數場、Poynting flux、吸收／散射截面。
3. **Yarn transport aggregation**：保存纖維方向分布、長度密度、packing、接觸及相關性；只有 independent-scattering 條件足夠時才把單纖維截面聚合成 effective coefficients，密集紗束改用 yarn-level solve 或量測 response。
4. **Yarn shading aggregation**：將 fiber response 聚合為 ply／yarn 的光譜 BSDF／BTDF；若偏振不可忽略，使用 Stokes／Mueller representation，若已證明可作偏振平均，才使用 scalar lookup。
5. **Knit aggregation**：以 parametric loop／stitch geometry 計算孔隙 visibility、coverage、self-shadowing、紗線遮蔽及背後材質透射；由當前 deformation state 更新幾何與 wale/course optical frame。
6. **Scale reduction**：對 pixel footprint 積分 subpixel loop／fiber 的可見性、方向及散射分布；近景可顯示參數化微幾何，中遠景改用經驗證的預積分 lookup／統計模型。
7. **Color output**：將有效光譜 radiance 積分成 XYZ，再依 renderer output color space、white point 與 display transform 輸出。

像素尺度的目標是對 pixel footprint 內 radiance、孔隙可見性與散射分布作適當積分，而不是單純把高頻 albedo／alpha 貼圖 mipmap 化。若微結構低於一個 pixel，應平均其 visibility 與方向性散射，不能因線圈從畫面消失就把能量或透射路徑丟掉。仍需要的 residual texture 僅包括幾何與材料模型無法預測的局部差異，例如染色不均、slub、磨損與樣本瑕疵。

Khattar 等人的 knitted-fabric 研究提供 surface-based parametric stitch 與多尺度 visibility aggregation 的參考；「texture-free」不是完全不需要材料參數、微幾何或空間資料。Aliaga 等人及 Zhu 等人的研究可供 fiber scattering 與 yarn aggregation 的模型設計參考。這些研究對象並非本專案目標黑色 120D 褲襪，參數不得未經試樣校準而直接移植。[參考文獻 3、4、5]

## 8. 必要校準資料與驗證

### 8.1 材料與幾何資料

目標應是同一批、明確記錄的黑色褲襪實物，而不是從商品照片反推全部參數。至少取得：

- 聚合物與染料種類、polyamide／nylon grade、是否含 elastane 及其在 yarn 中的位置；
- 單絲截面、filament count、DPF、總 linear density、纖維密度及紗線結構；
- 若材料具有本徵 birefringence，量測各主軸的波長依賴複數折射率／介電響應，或以 ellipsometry／polarized spectroscopy 取得足以識別的 tensor data；
- relaxed 與指定雙軸伸長／shear 狀態下的顯微影像、scale calibration、course／wale density、stitch length、紗線直徑、厚度及面密度；
- 由顯微影像或 micro-CT（若可行）取得 loop geometry、孔隙面積、紗線遮蔽、接觸及纖維方向分布；
- 每項數值的儀器、試樣批次、溫濕度、方向、伸長狀態、重複次數、uncertainty 及校準方式。

Afaf Ali 對 nylon 66 melt spinning／cold drawing 的研究使用 DSC、polarized optical microscopy 與 X-ray diffraction，並量測結晶、birefringence 及 chain orientation 隨 draw ratio 的變化。這支持「加工取向可造成聚醯胺纖維光學異向性」的材料物理機制，但其試樣不是本專案褲襪；不可將其數值當作絲襪的 dielectric tensor。[參考文獻 9]

### 8.2 光學量測

- 以 spectrophotometer／integrating sphere 量測已知光源、波長、背板及伸長條件下的 spectral reflectance、hemispherical transmittance。Integrating sphere 取得 hemispherical quantity，不會單獨提供完整角度分布。
- 以 gonioreflectometer 及適當透射幾何量測 angle-resolved reflectance／transmittance，以建立 BRDF／BTDF 或可識別的低維方向性參數。
- 對可能具有 birefringence 的纖維，使用 polarized spectrophotometry、spectroscopic ellipsometry 或等效量測取得複數主軸響應；至少比較 wale、course、normal 相對方向與不同入射偏振。
- 若儀器允許，量測 Mueller matrix 或足以識別 Stokes response 的偏振資料；若只量測 unpolarized intensity，文件必須明示模型僅在該偏振平均條件下成立。
- 至少比較黑、白及 skin-like backing，記錄光源光譜、入射角、觀察角、偏振、曝光與儀器幾何。
- 裸樣 fabric-only transmission 與「光穿過絲襪、由皮膚反射、再穿出絲襪」的穿著式觀察量需分開量測；兩者不是同一 BTDF。

Morooka 等人直接研究褲襪腿部細針織布的反射，並分析 yarn structure、入射角、接收角與反射點分布；該研究可作為 hosiery 角度量測設計的直接文獻依據，但不能提供本專案黑色 120D 的通用 BRDF，也不能取代偏振解析材料量測。[參考文獻 1]

### 8.3 驗收項目

1. **Maxwell／interface**：檢查 eigenmode、邊界條件、功率通量、被動性、互易性（僅在 reciprocal assumptions 下）及數值收斂。
2. **Polarization**：比較不同入射偏振、wale/course 方位、波長及伸長狀態下的 Stokes／Mueller response；若使用 scalar reduction，量化其相對於完整偏振模型的誤差。
3. **Transport**：檢查 yarn homogenization 的尺度條件、independent-scattering 假設、能量守恆及 phase-function normalization；不符合時改用紗束級求解或量測參數。
4. **Image formation**：與實測樣本比較 spectral reflectance、transmittance、角度分布及 CIE XYZ／色差；擬合樣本與 held-out validation samples 必須分開。
5. **Deformation**：同一試樣在放鬆、縱向／橫向伸長及 shear 狀態下比較 loop visibility、coverage、散射方向及顏色。
6. **Scale**：視覺檢查反光帶、periodic knit structure、孔隙閃爍、遠景 aliasing 與皮膚接觸陰影；檢查 footprint integration 是否保留低於 pixel 的平均能量。
7. **Performance**：量測 CPU／GPU time、lookup memory、texture bandwidth 及不同解析度成本，證明降階沒有將成本轉移成昂貴的 shader 或過量 lookup。

## 9. silk.html（main）的現況審計

本節描述檢查時 main/silk.html 的實際程式，不將其他 branch 的舊 shader 或 Android 實作誤稱為 main implementation。該頁仍是以 heuristic shader、procedural knit detail 與即時幾何為主的視覺模型，不是 anisotropic Maxwell field solver。

| 程式位置／識別符 | 目前近似方式 | 物理限制 |
|---|---|---|
| fabric 初值與材質控制 | JavaScript 初值包含 denier=20、elastic=65；HTML slider 提供 denier 與 elastic 調節 | elastic=65 是 UI 設定，不是 Young's modulus、介電係數、strain-optic coefficient 或已校準 constitutive parameter |
| knitDetail() | 以 UV 週期、band、filament path、Gaussian-like profile、slub noise 合成線圈／紗線細節，並用 fwidth 降低低於像素尺度的訊號 | 週期與 profile 是視覺控制量，並非由目標針織幾何或纖維複數介電張量推導；局部訊號衰減不等於完整 pixel footprint integration |
| fiberRetention() | 以 extension 的有界經驗函數估計紗線 retained amount | 不等於實測纖維吸收、有效 scattering coefficient 或偏振衰減；不能從此式反推材料參數 |
| openCoverage() | 取樣 yarnTile，必要時以 riseChart 座標混合，再乘以 denier 相關的經驗因子 | tile coverage 不是由目標絲襪的實測 loop geometry、當前 view ray 與變形場完整計算 |
| stripReflection() | 將 half-vector 投影到 wale/course tangent，使用兩個方向寬度形成 elongated lobe | 可表現方向性反光線索，但沒有複數介電張量、polarization eigenmodes、Maxwell boundary solve 或量測校準的光譜 Fresnel response |
| yarnShadows | 以 1024² depth／coverage render target 近似紗線投影陰影 | 是幾何 shadow pass，不是透射光譜、紗束內多重散射或偏振傳輸求解 |
| transparent／density | 使用 fragment alpha／density 控制薄層與 coverage 外觀 | fragment alpha 是 raster compositing 權重，不等於孔隙幾何比例、spectral BTDF 或纖維本體吸收 |

因此 silk.html 已有值得保留的程序化線圈細節、wale/course 方向性反光及伸長相關 coverage 線索；限制在於這些訊號是 shader heuristic，沒有由同一批實物的複數介電張量、紗束結構、偏振量測與變形後 loop geometry 共同約束。下一代模型應保留有用的 procedural geometry 與方向資訊，逐步替換未校準的 optical heuristics；不可把目前的 elongated reflection lobe 稱為各向異性 Maxwell solution，也不可把 denier 直接代入 alpha 或 absorption。

## 10. Denier 與專案參數的限制

Denier 是質量線密度，不是纖維直徑、單絲數、厚度、面密度、孔隙率、覆蓋率、黑色吸收率或 alpha。若目標材料的總紗線標示為 120D，其名目線質量密度為：

$$\lambda_m=\frac{120\ \mathrm g}{9000\ \mathrm m}=1.333333\ldots\times10^{-5}\ \mathrm{kg\,m^{-1}}.$$

這只給出每單位紗線長度的質量；仍需 filament count／DPF、材料密度、截面、紗線結構、course／wale 密度、stitch length 與伸長狀態，才能描述布面幾何。即使已知材料密度，也必須先知道質量分配到各根 filament 的方式，才可能對單絲截面作估計；不能由 total denier 唯一反推 filament radius 或 packing fraction。

本專案若固定 120D，應將其保留為 declared_yarn_denier metadata，再依供應商資料與實物量測建立 fiber/yarn/knit inputs。120D 不會決定複數介電張量、偏振、孔隙率或有效吸收係數。HTML 的 elastic=65 也不是 65% elastane、Young's modulus、介電張量或物理 strain-optic parameter；在校準前只能當既有 UI 設定。

## 11. 研究依據與來源

以下學術研究的作者、題名、出版資訊及 DOI 以 publisher／學術資料庫紀錄核對；期刊審稿政策另列出版社或學會官方頁面。文獻中的材料、波長、樣本與幾何條件不同，不得未經校準便移植其參數。沒有使用未經同行評審的學術文章作為材料物理結論依據。

1. **Hideo Morooka, Kiyohito Wakashima, Yoichi Matsumoto, Harumi Morooka (1999).** “Reflective Properties of Pantyhose Cloth as Analyzed by an Image Analysis System.” *Textile Research Journal*, 69(1), 68–74. DOI: [10.1177/004051759906900111](https://doi.org/10.1177/004051759906900111). [SAGE publisher record](https://journals.sagepub.com/doi/10.1177/004051759906900111). 直接研究褲襪腿部細針織布的反射與角度依賴。SAGE 官方 [Textile Research Journal peer-review policy](https://journals.sagepub.com/author-instructions/trj) 說明本刊採 double-anonymized peer review。
2. **Jun Yamada, Yasuo Kurosaki (1993).** “Radiation Transfer in Fibrous Media with Large Size Parameters.” *Transactions of the Japan Society of Mechanical Engineers Series B*, 59(566), 3187–3194. DOI: [10.1299/kikaib.59.3187](https://doi.org/10.1299/kikaib.59.3187). [J-STAGE article record](https://www.jstage.jst.go.jp/article/kikaib1979/59/566/59_566_3187/_article/-char/en). J-STAGE journal information 將該期刊標示為 peer-reviewed。
3. **Carlos Aliaga, Carlos Castillo, Diego Gutierrez, Miguel A. Otaduy, Jorge Lopez-Moreno, Adrian Jarabo (2017).** “An Appearance Model for Textile Fibers.” *Computer Graphics Forum*, 36(4), 35–45. DOI: [10.1111/cgf.13222](https://doi.org/10.1111/cgf.13222). [Wiley publisher record](https://onlinelibrary.wiley.com/doi/10.1111/cgf.13222). 用於纖維散射與幾何／光學參數之間的建模參考。
4. **Junqiu Zhu, Zahra Montazeri, Julien Aubry, Ling-Qi Yan, Andrea Weidlich (2023).** “A Practical and Hierarchical Yarn-based Shading Model for Cloth.” *Computer Graphics Forum*, 42(4), e14894. DOI: [10.1111/cgf.14894](https://doi.org/10.1111/cgf.14894). [Wiley publisher record](https://onlinelibrary.wiley.com/doi/10.1111/cgf.14894); [NVIDIA Research project record](https://research.nvidia.com/labs/rtr/publication/weidlich2023hierarchical/). 用於 fiber-level response 聚合到 ply／yarn shading 的參考。
5. **Apoorv Khattar, Jean-Marie Aubry, Ling-Qi Yan, Zahra Montazeri (2026).** “A Texture-Free Multi-Scale Model for Surface-Based Rendering of Knitted Fabrics.” *Computer Graphics Forum*, 45(2), e70356. DOI: [10.1111/cgf.70356](https://doi.org/10.1111/cgf.70356). [Eurographics Digital Library record](https://diglib.eg.org/items/0be71589-7d03-4135-b6e3-359634627d99). 用於參數化 stitch curves 及多尺度 geometry／visibility aggregation 參考，不代表其光譜參數已適用於 hosiery。
6. **CIE (2019).** “Colour-matching functions of CIE 1931 standard colorimetric observer.” International Commission on Illumination. DOI: [10.25039/CIE.DS.xvudnb9b](https://doi.org/10.25039/CIE.DS.xvudnb9b). [CIE official dataset](https://www.cie.co.at/datatable/cie-1931-colour-matching-functions-2-degree-observer). 官方 2° observer 標準資料集，提供 1 nm wavelength steps；這是標準資料，不冒稱為期刊論文。
7. **B. K. P. Scaife, J. K. Vij (2005).** “Propagation of an electromagnetic wave in an absorbing anisotropic medium and infrared transmission spectroscopy of liquid crystals.” *The Journal of Chemical Physics*, 122(17), 174901. DOI: [10.1063/1.1874833](https://doi.org/10.1063/1.1874833). [PubMed bibliographic record](https://pubmed.ncbi.nlm.nih.gov/15910063/). 以複數二階介電張量建立吸收各向異性介質的傳播／吸收理論；其液晶樣本不提供 hosiery 的材料參數。AIP 官方 [JCP editorial policies](https://pubs.aip.org/aip/jcp/pages/policies) 說明期刊文章的審查與編輯決策政策。
8. **J. M. Diñeiro, M. Berrogui, S. Alfonso, C. Alberdi, B. Hernández, C. Sáenz (2007).** “Complex unitary vectors for the direction of propagation and for the polarization of electromagnetic waves in uniaxial and absorbing dielectric media.” *Journal of the Optical Society of America A*, 24(6), 1767–1775. DOI: [10.1364/JOSAA.24.001767](https://doi.org/10.1364/JOSAA.24.001767). [Optica publisher record](https://opg.optica.org/josaa/abstract.cfm?uri=josaa-24-6-1767); [PubMed record](https://pubmed.ncbi.nlm.nih.gov/17491647/). 用於吸收單軸介質中的 inhomogeneous wave 與 elliptic polarization 參考。Optica 官方 [JOSA A journal information](https://opg.optica.org/content/journal/about/item/josaa/about) 明列本刊刊載 peer-reviewed articles。
9. **Afaf M. Ali (2019).** “The impact of processing conditions on the structural and optical properties of the as-spun polyamides fibers.” *Microscopy Research and Technique*, 82(11), 1922–1927. DOI: [10.1002/jemt.23360](https://doi.org/10.1002/jemt.23360). [Wiley publisher record](https://onlinelibrary.wiley.com/doi/abs/10.1002/jemt.23360); [PubMed record](https://pubmed.ncbi.nlm.nih.gov/31407835/). 研究 nylon 66 在 cold drawing 下的結晶、鏈段取向及 birefringence；不是本專案褲襪試樣。Wiley 官方 [MRT author guidelines](https://analyticalsciencejournals.onlinelibrary.wiley.com/hub/journal/10970029/homepage/forauthors.html) 明載稿件經同行審查。
10. **Chris Sturm, Marius Grundmann (2025).** “Propagation of Electromagnetic Waves in Optically Anisotropic Materials: Polarization and Intensity Behavior.” *physica status solidi (RRL) – Rapid Research Letters*, 19(11), 2400402. DOI: [10.1002/pssr.202400402](https://doi.org/10.1002/pssr.202400402). [Wiley publisher record](https://onlinelibrary.wiley.com/doi/10.1002/pssr.202400402). 分析各向異性材料兩個 eigenmodes 的相位、消光、干涉及 Stokes polarization 隨傳播距離的變化。Wiley 官方 [RRL peer-review policy](https://onlinelibrary.wiley.com/page/journal/18626270/homepage/author-guidelines) 說明正式送審稿件通常由至少兩位 reviewers 評估。

Computer Graphics Forum 的 peer-review 程序另由 [Eurographics Review and Decision](https://www.eg.org/wp/eurographics-publications/cgf/computer-graphics-forum-faq/review-and-decision/) 與 [Wiley CGF Author Guidelines](https://onlinelibrary.wiley.com/page/journal/14678659/homepage/ForAuthors.html) 核實。文獻 [1]–[5] 所屬期刊審查資訊以各自出版社／學會政策為準；[6] 是 CIE 官方標準資料集，不列入同行評審論文。本文沒有新增逐字外文引文，因此沒有以未核實的轉述冒充原文引句。

