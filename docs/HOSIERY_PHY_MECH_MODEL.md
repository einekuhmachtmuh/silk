# HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

這個尺度分離可用 representative volume element（RVE）表達：

$$\ell_{\mathrm{stitch}}\ll\ell_{\mathrm{RVE}}\ll L_{\mathrm{macro}}.$$

其中 $`\ell_{\mathrm{stitch}}`$ 是線圈週期尺度，$`\ell_{\mathrm{RVE}}`$ 是統計上含有足夠重複線圈的取樣尺度，$`L_{\mathrm{macro}}`$ 是局部伸長、曲率或接觸場的最短顯著變化尺度。除了尺度不等式，還要求 RVE 內微結構與載入方向具有代表性，且宏觀變形在一個 RVE 內變化不大；否則週期性 homogenization 的前提不成立。loop 幾何、紗線非線性與纖維／紗線接觸共同決定宏觀 response，故均質本構應由代表性試樣量測或 meso-scale homogenization 得到，而不是由任意調高 stiffness 得到。[5,7,8]

建議採分層模型：

1. **材料層**：以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層**：以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層**：處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層**：使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層**：輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制**：目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的夾角。兩角均依 wale 到 course 的材料方向次序及同一個連續法線慣例定義；在 $`\mathbf F_s`$ 保持 rank two 且不翻轉的局部構形中，$`\theta`$ 位於 $`(0,\pi)`$。如此 $`\gamma=\theta-\theta_0`$ 的正負表示夾角相對鬆弛參考構形的增加或減少；它不是相對任意世界座標軸的角度。

$$\gamma=\theta-\theta_0.$$

夾角可由目前兩切向量的 normalized dot product 與 cross-product magnitude 確定：

$$\cos\theta=\frac{\mathbf a_w\cdot\mathbf a_c}{|\mathbf a_w||\mathbf a_c|},\qquad\sin\theta=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf a_w||\mathbf a_c|}.$$

因此 $`\gamma`$ 是一個有正負的角度增量；若需要以 metric strain 表達 shear，還可使用以兩個參考單位切向量正規化的 Green–Lagrange mixed component：

$$E_{wc}^{\mathrm{dir}}=\frac12\left(\lambda_w\lambda_c\cos\theta-\cos\theta_0\right).$$

此分量來自變形前後兩個方向內積之差，不是另一個獨立自由度；給定 $`\lambda_w`$、$`\lambda_c`$ 及 $`\gamma`$ 後，它已被決定。若本構同時使用 $`\gamma`$ 與 $`E_{wc}^{\mathrm{dir}}`$，必須避免將同一 shear response 重複計入。

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

若參考兩方向不共線，將交叉積分別寫成方向長度與夾角，可得等價關係：

$$J_s=\lambda_w\lambda_c\frac{|\sin\theta|}{|\sin\theta_0|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

Green–Lagrange surface strain 沿兩個單位材料方向的投影分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$；上述 Green–Lagrange 分量滿足 $`E_i=e_i+\tfrac12e_i^2`$（$`i=w,c`$），因此只有在 $`|e_i|\ll1`$ 時才可近似以 $`e_i`$ 代替 $`E_i`$。這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

這些量也須滿足 material objectivity。若對目前構形施加任意剛體旋轉 $`\mathbf Q`$，其中 $`\mathbf Q\in SO(3)`$，則切向量變為 $`\mathbf Q\mathbf a_w`$、$`\mathbf Q\mathbf a_c`$；正交旋轉保留內積、長度及交叉積大小，所以 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 與 $`J_s`$ 均不變。故後續 $`W_m`$ 若只依賴這些量，便不會因整件褲襪在世界座標中的剛體轉動而改變材料能量。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。 各加項的分拆本身不唯一；實驗真正約束的是總能量及其對變形的導數，而不是 $`W_w`$、$`W_c`$ 等任意分拆。擬合時須固定分解慣例，並以多方向資料避免參數互相補償。

為把這個能量接到應力合力，令 $`\mathbf H_s`$ 為 $`\mathbf F_s`$ 的任意一階擾動，則 $`\delta\mathbf a_w=\mathbf H_s\mathbf t_w`$、$`\delta\mathbf a_c=\mathbf H_s\mathbf t_c`$。對向量長度作微分可得：

$$D\lambda_w[\mathbf F_s] (\mathbf H_s)=\frac{\mathbf a_w\cdot(\mathbf H_s\mathbf t_w)}{|\mathbf a_w||\mathbf t_w|},\qquad D\lambda_c[\mathbf F_s] (\mathbf H_s)=\frac{\mathbf a_c\cdot(\mathbf H_s\mathbf t_c)}{|\mathbf a_c||\mathbf t_c|}.$$

令 $`\cos\theta=(\mathbf a_w\cdot\mathbf a_c)/(|\mathbf a_w||\mathbf a_c|)`$，由 $`d(\cos\theta)=-\sin\theta\thinspace d\theta`$，並微分兩個向量的 dot product 與長度，可得（$`\sin\theta\ne0`$）：

$$D\theta[\mathbf F_s] (\mathbf H_s)=-\frac{(\mathbf H_s\mathbf t_w)\cdot\mathbf a_c+\mathbf a_w\cdot(\mathbf H_s\mathbf t_c)}{|\mathbf a_w||\mathbf a_c|\sin\theta}+\cot\theta\left(\frac{\mathbf a_w\cdot(\mathbf H_s\mathbf t_w)}{|\mathbf a_w|^2}+\frac{\mathbf a_c\cdot(\mathbf H_s\mathbf t_c)}{|\mathbf a_c|^2}\right).$$

參考角 $`\theta_0`$ 固定，故 $`D\gamma=D\theta`$；將這些方向導數代入總能量的 chain rule：

$$DW_m[\mathbf F_s] (\mathbf H_s)=\partial_{\lambda_w}W_m\thinspace D\lambda_w[\mathbf F_s] (\mathbf H_s)+\partial_{\lambda_c}W_m\thinspace D\lambda_c[\mathbf F_s] (\mathbf H_s)+\partial_{\gamma}W_m\thinspace D\theta[\mathbf F_s] (\mathbf H_s).$$

因此 $`\mathbf P_s^{\mathrm e}`$ 是與 $`\mathbf H_s`$ 作功共軛的 reference surface first Piola stress resultant。這組公式在 $`\sin\theta`$ 接近零時會病態；該情況表示 wale/course 方向退化，應拒絕該構形或改用非退化的完整 metric invariant，而非把奇異導數截斷當成材料物理。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；此局部式另外假設伸長與 shear 的二次交叉項可忽略；若試樣具有顯著 chiral response 或非對稱 plating，應由測試判斷是否須加入伸長–shear coupling。若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要以面內 tension 傳遞載荷。若某主方向出現負的 membrane resultant，純 membrane 模型仍可能形式上保留該壓縮值，但它沒有 out-of-plane bending 自由度，不能預測壓縮如何分岔成皺褶。理想 tension-field limit 將可鬆弛的壓縮主應力釋放為零，並把載荷改由皺褶方向的拉力承擔；有限厚度及紗線彎曲則會保留非零的局部彎曲能與皺褶波長。針織物還可能透過 loop rearrangement、yarn contact／sliding 重新分配壓縮，因此 tension-field 是特定尺度下的近似，不是可直接套用的完整針織本構。若要保留皺褶形狀與有限波長，須使用具有非零 bending regularization 的 shell；若只要大尺度平均拉力場與鬆弛應變，才可採 tension-field membrane。後者以面內鬆弛應變等效 wrinkle，不會給出真實皺褶波長與局部表面形貌；其適用性須依所需輸出尺度判斷。[10,11,12,13]

若需表達彎曲，必須說明 $`W_b`$ 不是由 denier 或 membrane stiffness 自動推出的額外項，而是對 shell 的 through-thickness mechanics 作降階後得到的 effective energy。以 Kirchhoff–Love 型運動學作局部說明：令 $`z`$ 是距參考中面的厚度座標，$`h`$ 是厚度，$`\boldsymbol\varepsilon^0`$ 是中面的面內應變，$`\Delta\mathbf b`$ 是曲率變化；小厚度展開的一階項可寫成 $`\boldsymbol\varepsilon(z)\approx\boldsymbol\varepsilon^0+z\Delta\mathbf b`$，正負號依第二基本形式的定義固定。若厚度內增量三維能量密度在工作點附近可作局部二次近似，並以已消去 transverse stress 的有效面內 tangent stiffness $`\mathbb C(z)`$ 表示，則每單位中面面積的 shell energy 為：

$$W_{\mathrm{shell}}=\frac12\int_{-h/2}^{h/2}(\boldsymbol\varepsilon^0+z\Delta\mathbf b):\mathbb C(z):(\boldsymbol\varepsilon^0+z\Delta\mathbf b)\thinspace \mathrm dz.$$

展開厚度積分後，可辨認 membrane、membrane-bending coupling 與 bending 三類項：

$$W_{\mathrm{shell}}=\frac12\boldsymbol\varepsilon^0:\mathbb A:\boldsymbol\varepsilon^0+\boldsymbol\varepsilon^0:\mathbb M:\Delta\mathbf b+\frac12\Delta\mathbf b:\mathbb D:\Delta\mathbf b.$$

其中 $`\mathbb A=\int_{-h/2}^{h/2}\mathbb C(z)\thinspace \mathrm dz`$、$`\mathbb M=\int_{-h/2}^{h/2}z\mathbb C(z)\thinspace \mathrm dz`$、$`\mathbb D=\int_{-h/2}^{h/2}z^2\mathbb C(z)\thinspace \mathrm dz`$；三者依序具有 N/m、N、N·m 的單位。若厚度方向剛性關於所選中面對稱，即 $`\mathbb C(z)=\mathbb C(-z)`$，奇函數積分使 $`\mathbb M=0`$；若 plating、covering 或其他紗線配置造成厚度不對稱，$`\mathbb M`$ 未必為零。這個推導只說明 shell 降階的來源，不代表褲襪可視為均質三維彈性體；實際有效剛性仍須由對應 knit geometry 的測試或 meso-scale homogenization 取得。[10,11]

因此一般 shell 不應先驗地把 membrane 與 bending 完全解耦。若量測或細觀模型證明 coupling 可忽略，才採 $`W_{\mathrm{shell}}=W_m+W_b`$；否則須保留 $`W_{mb}`$ 並以組合拉伸／彎曲資料識別。當 wale/course 方向與主曲率方向近似對齊、且 coupling 可忽略時，可用下列局部 orthotropic bending energy：

此處的 $`W_b`$ 定義為每單位參考面積的彎曲能量密度，因此總勢能使用 $`W_b\thinspace \mathrm dA_0`$。若另以每單位目前面積定義彎曲能量密度 $`W_b^t`$，則換算至參考面積時必須改用 $`J_sW_b^t\thinspace \mathrm dA_0`$，不可混用兩種面積測度。

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與依所選 shell convention 定義的扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。若這個局部二次能量要在參考曲率附近穩定，須有 $`B_w>0`$、$`B_c>0`$、$`B_s>0`$ 及 $`B_wB_c>B_{wc}^2`$。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。
### 3.2 應力合力、動量平衡與耗散

#### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\lbrace \boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D \rbrace.$$

$`\mathrm{Tr}`$ 表示 Sobolev trace operator，$`\mathrm{rank}`$ 表示線性映射的 rank；$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分。若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含彎曲能量 $`W_b`$ 或 membrane–bending coupling $`W_{mb}`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

先在函數空間 $`X_m`$ 的開鄰域 $`U_m`$ 上，藉由能量密度的 $`C^1`$ 延拓定義膜能量泛函 $`E_m:U_m\to\mathbb R`$；實際可行的變形再限制於 $`\mathcal A_m\subset U_m`$。該延拓在 $`\mathcal A_m`$ 上須與所選物理能量一致；它在 $`U_m\setminus\mathcal A_m`$ 上只用於建立可微泛函，不代表那些點是物理可容許構形：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\thinspace \mathrm dA_0.$$

要保證該積分泛函在 $`U_m`$ 上為 $`C^1`$，須假設能量密度對 $`\mathbf F`$ 連續可微，並具足以使導數 Nemytskii operator 連續的成長條件；例如 $`|W_m(\mathbf F)|\leq C(1+|\mathbf F|^q)`$ 及 $`|D_{\mathbf F}W_m(\mathbf F)|\leq C(1+|\mathbf F|^{q-1})`$。此處延拓只需在 $`U_m`$ 上滿足上述可微條件，物理上的 rank、trace 與接觸限制仍由 $`\mathcal A_m`$ 及可行集合施加；不可把這些限制集合誤當成整個 Banach space 的開集。$`DE_m[\boldsymbol\chi]`$ 原本是 $`X_m`$ 上的有界線性泛函，弱變分中使用它在 $`V_m`$ 上的 restriction；其方向導數為：

$$DE_m[\boldsymbol{\chi}] (\boldsymbol{\eta})=\lim_{h\to 0}\frac{E_m[\boldsymbol{\chi}+h\boldsymbol{\eta}]-E_m[\boldsymbol{\chi}]}{h}.$$

此處 $`h`$ 為實數，且 $`\boldsymbol\eta\in V_m`$；對固定的 admissible $`\boldsymbol\chi`$，只要求 $`h`$ 充分小，使 $`\boldsymbol\chi+h\boldsymbol\eta\in U_m`$。不要求整條變分路徑都屬於 $`\mathcal A_m`$ 或保持 immersion，因為 rank、接觸與其他 admissibility constraints 通常定義受限制的物理狀態集合；Fréchet derivative 是對開鄰域上的能量延拓求得，再於物理平衡問題中限制可行變分。若能量密度無法延拓至此開鄰域，便須另選適當函數拓撲或明確構造可微延拓，不可將非退化 immersion 集合默認為 $`W^{1,q}`$ 中的開集。下文的 $`\delta E_m`$ 只作為這個 Fréchet derivative 的簡寫，不另代表一個未定義的運算。

由 $`W_m`$ 對面內 deformation gradient 作變分，可得 reference-configuration 的彈性 surface first Piola stress resultant：

$$\mathbf P_s^{\mathrm e}=D_{\mathbf F_s}W_m.$$

它是儲存能對面內變形的功共軛導數，單位為 N/m。第 3.1 節已由方向長度及夾角的微分明列其 chain rule；因此 $`\mathbf P_s^{\mathrm e}`$ 不是額外假設的彈簧常數。

若量測支持局部 viscous response，可另定義每單位參考面積、單位時間的耗散勢 $`\mathcal R`$。為避免有限剛體旋轉造成的非客觀 $`\dot{\mathbf F}_s`$，可先以 surface right Cauchy–Green metric $`\mathbf C_s=\mathbf F_s^T\mathbf F_s`$ 的時間導數作客觀 rate measure：

$$\dot{\mathbf C}_s=\dot{\mathbf F}_s^T\mathbf F_s+\mathbf F_s^T\dot{\mathbf F}_s,\qquad\mathbf P_s^{\mathrm v}=2\mathbf F_sD_{\dot{\mathbf C}_s}\mathcal R,\qquad\mathbf P_s=\mathbf P_s^{\mathrm e}+\mathbf P_s^{\mathrm v}.$$

在 superposed time-dependent spatial rotation $`\mathbf Q(t)\in SO(3)`$ 下，$`\mathbf C_s`$ 及 $`\dot{\mathbf C}_s`$ 不變，故由它們建立的耗散勢不會把剛體旋轉誤認為材料伸長率。此簡式假設 $`\mathcal R`$ 對 $`\dot{\mathbf C}_s`$ 凸、$`\mathcal R(0)=0`$ 且最小值位於零 rate；於是 $`\mathbf P_s^{\mathrm v}:\dot{\mathbf F}_s=D_{\dot{\mathbf C}_s}\mathcal R:\dot{\mathbf C}_s\geq0`$，符合非負耗散。$`\mathcal R`$ 的單位為 J/(m²·s)，$`\mathbf P_s^{\mathrm v}`$ 的單位為 N/m；rate-independent model 取 $`\mathbf P_s^{\mathrm v}=0`$。若實際材料需要不同 objective rate、非線性歷史變數或 internal variables，必須另行建立相應演化式，不能只用此簡化耗散勢代替。

由 $`\mathbf F_s(\boldsymbol\chi)`$ 對 $`\boldsymbol\chi`$ 的線性依賴，任一 $`\boldsymbol\eta\in V_m`$ 的變分滿足 $`D\mathbf F_s[\boldsymbol\chi] (\boldsymbol\eta)=\nabla_{S_0}\boldsymbol\eta`$。因此 chain rule 給出膜能量泛函的 Fréchet derivative：

$$DE_m[\boldsymbol\chi] (\boldsymbol\eta)=\int_{S_0}\mathbf P_s^{\mathrm e}:\nabla_{S_0}\boldsymbol\eta\thinspace \mathrm dA_0.$$

其中 $`:`$ 表示切平面分量的內積收縮；此變分只來自儲存能 $`W_m`$，故使用彈性 resultant $`\mathbf P_s^{\mathrm e}`$，不把耗散勢誤當成位能。此式是弱式的一階變分，並非單點能量密度本身的變分。若進一步有 $`\mathbf P_s^{\mathrm e}\in H(\mathrm{Div}_{S_0};S_0)`$，即可對儲存能虛功使用 surface integration by parts：

$$\int_{S_0}\mathbf P_s^{\mathrm e}:\nabla_{S_0}\boldsymbol\eta\thinspace \mathrm dA_0=-\int_{S_0}\mathrm{Div}_{S_0}\mathbf P_s^{\mathrm e}\cdot\boldsymbol\eta\thinspace \mathrm dA_0+\langle\mathbf P_s^{\mathrm e}\boldsymbol\nu_0,\mathrm{Tr}\boldsymbol\eta\rangle_{\partial S_0}.$$

$`H(\mathrm{Div}_{S_0};S_0)`$ 表示 $`\mathbf P_s^{\mathrm e}`$ 與其 surface divergence 均為平方可積的場；$`\boldsymbol\nu_0`$ 是參考曲面的外 conormal，邊界 pairing 是適當 trace space 間的對偶配對。對 $`\Gamma_D`$ 上的虛位移，trace 為零，該部分邊界項消失；未指定位移的邊界則由自然 traction condition 決定。若場足夠光滑，上式退化為通常的邊界線積分。故儲存能的強式內力密度為 $`\mathrm{Div}_{S_0}\mathbf P_s^{\mathrm e}`$；若此場不具上述 divergence regularity，仍可保留前一個弱式，不能逕自宣稱已得到逐點成立的強式。耗散 resultant $`\mathbf P_s^{\mathrm v}`$ 若也具 divergence regularity，則在動量平衡中以總 resultant $`\mathbf P_s`$ 的 divergence 出現；否則同樣應保留弱形式的虛功，而非強行指定 pointwise force density。

目前構形的 membrane stress resultant 記為 $`\mathbf N_s`$。其 reference/current 構形轉換如上式所示：

這個公式不是單純把力除以面積：reference edge 上的 resultant $`\mathbf P_s\boldsymbol\nu_0`$ 必須等於同一實體 edge 在目前構形上的 resultant $`\mathbf N_s\boldsymbol\nu`$；surface Piola transformation 同時改變 edge conormal 與方向，解出來才是：

$$\mathbf N_s=\frac{1}{J_s}\mathbf P_s\mathbf F_s^{T}.$$

$`\mathbf N_s`$ 是目前切平面內每單位目前邊長的力合力，單位仍為 N/m；它也不是三維 Cauchy stress（Pa）。後續曲率壓力式使用 $`\mathbf N_s`$；rate-independent 時 $`\mathbf P_s=\mathbf P_s^{\mathrm e}`$，rate-dependent 時則使用彈性與黏性 resultant 的總和。

令 $`\rho_A^0`$ 為單位參考面積質量，$`\mathbf f_g^0`$ 為重力、$`\mathbf f_{\mathrm{ext}}^0`$ 為其他外力、$`\mathbf f_{\mathrm{contact}}^0`$ 為接觸力，以上外力皆以每單位參考面積表示。

若某項接觸力先以目前面積上的 traction $`\mathbf t_c`$ 表示，則換成此處的 reference-area density 時須乘上面積倍率：$`\mathbf f_{\mathrm{contact}}^0=J_s\mathbf t_c`$。因此不能把目前面積上的壓力數值直接當作每單位參考面積的力密度。

純 membrane 模型不含 $`E_b`$。若採 shell，定義補充能量 $`E_b[\boldsymbol\chi]=\int_{S_0}(W_b+W_{mb})\thinspace \mathrm dA_0`$；其中 $`W_{mb}`$ 同時依賴中面伸長與曲率，其變分會同時產生 membrane-like 與 bending-like 貢獻。以下將這些 shell 補充能量的弱變分統一記為 $`DE_b`$，不把 coupling 的導數漏掉或重複計入 $`\mathbf P_s`$。若採 shell，至少需要二階弱導數，故可先取 $`X_b=H^2(S_0;\mathbb R^3)`$ 作為能量空間，並以符合 shell 邊界條件的 trace 子空間作為 $`V_b`$。但 $`H^2`$ 在二維曲面上不保證一階導數連續，因此不能只憑 $`H^2`$ norm 宣稱 immersion／surface metric 非退化集合是開集。若幾何能量需要在開鄰域上作 Fréchet 微分，必須二擇一：在 $`H^2`$ 拓撲中明確構造與物理能量一致的 $`C^1`$ 延拓；或改選較強的 shell 變分空間，例如二維曲面上的 $`W^{2,p}`$、$`p>2`$，並在該拓撲中重新定義 $`X_b`$、$`V_b`$，同時要求 surface metric 有一致正下界。後者由 Sobolev embedding 使一階導數連續，才可在一致非退化條件下取 immersion 的開鄰域。以下 $`U_b`$ 一律指所選 shell 變分空間中的開鄰域；實際 shell admissible set $`\mathcal A_b`$ 仍另行施加 immersion、metric、trace 與接觸限制。假設 $`W_b+W_{mb}`$ 的能量密度及其成長條件足以使 shell 補充能量在該 $`U_b`$ 上成為 $`C^1`$ 泛函 $`E_b:U_b\to\mathbb R`$；其一階變分 $`DE_b[\boldsymbol\chi] (\boldsymbol\eta)`$ 先以弱式理解。只有在解與曲率能量密度具有足夠的額外 regularity、可合法再次分部積分時，才能把它寫成面力密度加上高階邊界項。若該表示成立，定義 $`\mathbf f_b^0`$ 的符號為：

$$DE_b[\boldsymbol\chi] (\boldsymbol\eta)=-\int_{S_0}\mathbf f_b^0\cdot\boldsymbol\eta\thinspace \mathrm dA_0+\text{boundary terms}.$$

此處 $`\mathbf f_b^0`$ 代表 $`E_b`$（包括 $`W_b`$ 與 $`W_{mb}`$）經弱式及合法分部積分後的等效 shell force density；若它尚不能表示成普通可積函數，則 $`DE_b`$ 應保留為對偶空間中的弱作用量，不可先假設存在 pointwise bending force density。相應的高階自然邊界條件仍須由所選 shell model 指定。當上述面力密度存在時，參考構形上的強式動量平衡為：

$$\rho_A^0\ddot{\boldsymbol\chi}=\mathrm{Div}_{S_0}\mathbf P_s+\mathbf f_g^0+\mathbf f_{\mathrm{ext}}^0+\mathbf f_{\mathrm{contact}}^0+\mathbf f_b^0.$$

此處的 $`\mathbf P_s`$ 是總 resultant $`\mathbf P_s^{\mathrm e}+\mathbf P_s^{\mathrm v}`$；若採 rate-independent 模型則 $`\mathbf P_s^{\mathrm v}=0`$。

左側與右側的單位均為 N/m²：$`\rho_A^0`$ 是 kg/m²，$`\ddot{\boldsymbol\chi}`$ 是 m/s²，surface divergence 使 N/m 的 $`\mathbf P_s`$ 變成 N/m²。由於 $`\mathbf P_s`$ 是 reference stress resultant，這裡必須使用 reference surface divergence $`\mathrm{Div}_{S_0}`$；若改用目前構形的 divergence，便須整套改用目前構形的 stress resultant 與面積力密度，不能混合兩種寫法。

這個方程必須與初始位置、初始速度、邊界條件及接觸條件一起求解。只有在慣性相對於內力與外力足夠小時，才可採 quasi-static balance 並省略左側加速度；不能只因希望計算較快便省略 inertia。

上述耗散勢只描述可由局部 rate law 表示的 viscous contribution。若循環測試顯示 permanent set、stress relaxation、cyclic softening 或不同載入歷史下的回線差異，便須引入 internal variables 及其 evolution law；單一 scalar damping 不能重現這些歷史效應。rate-independent 平衡與能量最小化仍以 $`W_m`$、$`W_b`$ 及採用時的 $`W_{mb}`$ 為儲存能；若載入速率不可忽略，則必須把 $`\mathbf P_s^{\mathrm v}`$ 納入動量平衡，而不能只在視覺上加阻尼。

### 3.3 必要的材料量測

最少應取得同一批目標褲襪在下列條件的資料：

1. relaxed 尺寸、面密度、厚度、yarn composition、ground／plating／inlaid yarn 結構、filament count／DPF、course／wale density 及 stitch length。
2. wale、course、45° 方向的 uniaxial force–extension curves；記錄 preload、試樣寬度／標距、伸長率、載入速度與溫濕度。
3. biaxial tension tests，至少包含不同 wale/course stretch ratio；否則 $`W_{wc}`$ 及雙軸 coupling 無法被可靠識別。
4. cyclic loading/unloading、stress relaxation 或 creep tests，以判斷 viscoelasticity、hysteresis 及 permanent set 是否需要進入模型。
5. shear／picture-frame 或等效測試，以識別線圈旋轉與面內 shear response。
6. 穿著到已知尺寸腿模時的周長、局部伸長及接觸壓力量測；將 body geometry、穿著方向與試樣初始尺寸一併保存。

$`120D`$ 只約束名目 yarn linear density；它不決定針織物的等效剛性。$`elastic=65`$ 是 `silk.html` 的舊設定值，不能當成 elastane 比例、Young's modulus、面內剛性或可直接移植的 constitutive coefficient。

## 4. 穿著褲襪時的幾何與預應變

### 4.1 從鬆弛構形到人體腿部

穿著不是把一張沒有應力的表面直接貼到人體表面。鬆弛褲襪的 circumference、length、stitch pitch 與人體腿部尺寸不同；穿上後會產生非均勻的 wale/course pre-strain。人體的 ankle、calf、knee、thigh、pelvis 幾何也不是同一個圓柱。

令人體表面為 $`S_b`$，褲襪材料參考面為 $`S_0`$。穿著狀態的初始映射 $`\boldsymbol\chi_0:S_0\to S_b`$ 應保留材料方向及 seam／waistband／crotch 的對應關係。若只作初始估算，在同一高度以腿部周長 $`C_b`$ 和褲襪鬆弛周長 $`C_0`$ 比較，可得環向平均伸長估計：

$$\bar\lambda_c\approx\frac{C_b}{C_0}.$$

這只是一個 circumference-based initial estimate，不是局部真實 strain；它忽略軸向伸長、線圈滑移、非圓截面、縫合／褲底幾何及雙軸耦合。若整個 course 確實沿腿部截面閉合、保持拉緊且沒有接縫／紗線滑移，則 $`C_b=\int_{\Gamma_{c,0}}\lambda_c\thinspace \mathrm ds_0`$，故 $`C_b/C_0`$ 是沿該 course 參考弧長的平均伸長；一旦上述條件不成立，連這個平均關係也只能作估算。褲襪線圈在圓柱上的幾何會隨半徑、yarn diameter、course／wale 數與 covered height 改變，因此穿著映射需保留 stitch geometry 與人體截面的 material correspondence，而非只比對單一圓周。[1,2,9]

正式初始狀態應由參考網格到人體表面的 material correspondence 求出 $`\mathbf F_s`$，再計算 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 及 $`J_s`$。此處 $`S_0`$ 仍是鬆弛參考構形；若動畫從已穿著平衡狀態開始，初始 $`\mathbf F_{s,\mathrm{wear}}`$ 已包含穿著預應變。拖曳時若只想顯示相對穿著姿態的額外伸長，可用 $`\lambda_{w,\mathrm{inc}}=\lambda_w(t)/\lambda_{w,\mathrm{wear}}`$ 與 $`\lambda_{c,\mathrm{inc}}=\lambda_c(t)/\lambda_{c,\mathrm{wear}}`$ 作增量指標；但 constitutive energy 仍須相對鬆弛參考構形計算，除非模型明確引入新的 stress-free reference 或塑性／內部變數更新。

### 4.2 穿著平衡與邊界條件

穿著後的平衡由材料內力、重力、人體接觸及 garment boundary constraints 共同決定。必須明確指定：

- waistband／上緣的邊界位置、允許滑動方向與約束方式；
- 足部／腳踝端的開口、toe／heel 結構是否建模；
- crotch、gusset 與左右腿之間的連接關係；
- 褲襪相對人體的滑移與摩擦；
- 人腿姿勢變化時，body surface 是固定剛體、變形 soft body，還是由外部 pose 驅動的 kinematic collider。

若模型只處理腿部局部區域，可把上端／下端的裁切邊界設成明確的 Dirichlet 或 traction boundary；但不能將裁切邊界造成的假性應力集中解讀為真實 waistband 或 toe 的材料反應。

在 frictionless、quasi-static 的初始穿著問題中，選定的膜／殼 admissible space 上定義總勢能泛函：

$$\Pi[\boldsymbol\chi]=\int_{S_0}\left(W_m(\mathbf F_s)+W_b+W_{mb}\right)\thinspace \mathrm dA_0+E_g[\boldsymbol\chi].$$

此處 $`W_{mb}`$ 表示 membrane–bending coupling energy；若厚度對稱或量測證明 coupling 可忽略，取 $`W_{mb}=0`$。純 membrane 模型則取 $`W_b=W_{mb}=0`$。若 $`\mathbf g`$ 是固定重力加速度、$`\rho_A^0`$ 是單位參考面積質量，則重力位能及其方向導數分別為：

$$E_g[\boldsymbol\chi]=-\int_{S_0}\rho_A^0\mathbf g\cdot\boldsymbol\chi\thinspace \mathrm dA_0,\qquad DE_g[\boldsymbol\chi] (\boldsymbol\eta)=-\int_{S_0}\rho_A^0\mathbf g\cdot\boldsymbol\eta\thinspace \mathrm dA_0.$$

所以參考面積上的重力面力密度為 $`\mathbf f_g^0=\rho_A^0\mathbf g`$；若 $`\rho_A^0`$ 隨材料組分改變，應使用其實測空間分布。總勢能的其他項須有限且在所選 admissible neighbourhood 內 Fréchet differentiable。記 $`D\Pi[\boldsymbol\chi]\in V^{\ast}`$ 為其導數，則：

$$D\Pi[\boldsymbol\chi] (\boldsymbol\eta)=DE_m[\boldsymbol\chi] (\boldsymbol\eta)+DE_b[\boldsymbol\chi] (\boldsymbol\eta)+DE_g[\boldsymbol\chi] (\boldsymbol\eta).$$

純 membrane 模型取 $`DE_b=0`$。無 active unilateral contact 且沒有其他不等式限制時，局部極小解必須滿足對所有 $`\boldsymbol\eta\in V`$ 的 stationary condition：

$$D\Pi[\boldsymbol\chi] (\boldsymbol\eta)=0.$$

這是必要的一階條件，不是局部極小的充分條件；局部穩定性還須檢查二階變分或其他適當穩定性條件。

有 body non-penetration 時，令 $`G(\boldsymbol\chi)`$ 為第 5.1 節定義的 gap field；若 collider field $`\phi_b`$ 為 $`C^1`$ 且人體 collider 固定，則 $`DG[\boldsymbol\chi] (\boldsymbol\eta)=\nabla\phi_b(\boldsymbol\chi)\cdot\boldsymbol\eta`$。若 body pose 也是未知量，gap variation 還須包含 body 位移的反向項，並將接觸反力同步放入 body equilibrium；把動畫 body 當作 fixed kinematic collider 是單向耦合假設，不是雙向人體－衣物平衡。定義 feasible set $`K=\lbrace \boldsymbol\chi\in\mathcal A:G(\boldsymbol\chi)\geq0\text{ on }S_0 \rbrace`$。不先假設 multiplier 存在，受約束局部極小解首先須滿足局部 variational inequality（$`\boldsymbol\zeta`$ 取自 $`\boldsymbol\chi`$ 的一個可行鄰域）：

$$D\Pi[\boldsymbol\chi] (\boldsymbol\zeta-\boldsymbol\chi)\geq0,\qquad\text{for all }\boldsymbol\zeta\in K\cap U(\boldsymbol\chi).$$

只有在 gap mapping 的 differentiability 與適當 constraint qualification 成立時，才能進一步引入 KKT multiplier。對 $`G`$ 的值域取 $`C(S_0)`$ 時，其連續對偶可由有限 signed Radon measures 表示；非負 multiplier 因而一般先是非負 measure，而不必然有普通壓力函數。若額外 regularity 保證 multiplier 對參考面積絕對連續，才可寫成 $`J_s p\thinspace \mathrm dA_0`$，其中 $`p`$ 是目前面積上的非負 contact pressure。此時 KKT stationarity 與 complementarity 為；以下 $`J_s p`$ 是在候選平衡態定義的 reference-area multiplier density，在取 $`D\Pi`$ 與 $`DG`$ 時視為固定的 multiplier，不對它再作變分：

$$D\Pi[\boldsymbol\chi] (\boldsymbol\eta)-\int_{S_0}J_s p\thinspace DG[\boldsymbol\chi] (\boldsymbol\eta)\thinspace \mathrm dA_0=0,\qquad J_s p\geq0,\quad G\geq0,\quad J_s pG=0.$$

此處 $`DG[\boldsymbol\chi] (\boldsymbol\eta)`$ 是 gap mapping 的 Fréchet derivative；$`J_s`$ 是目前／參考面積比，故 $`J_s p`$ 才是參考面積上的 multiplier density。若 multiplier 是 measure，最後三個條件應改以 measure 的非負性及 $`\int_{S_0}G\thinspace \mathrm d\mu_0=0`$ 表達，不應寫成逐點壓力函數。KKT 是在適當 constraint qualification 下的必要條件，並非單由 $`G\geq0`$ 就自動成立。

只有在該解穩定且能量局部極小時，才可稱為局部能量 minimum；非線性模型不應預設全域唯一最小值。若使用非保守摩擦或有載入歷史，則需另外處理 friction state／history，不能只靠這個能量式。

這說明「把每個布料頂點投影到人體表面」只建立幾何貼合，沒有求得內力平衡：它未必同時滿足材料能量、邊界條件及力學接觸反力。穿著 pre-strain 必須由材料 mapping 與平衡共同決定。

### 4.3 接觸壓力與曲率

令目前曲面的正交單位切向基底為 $`\mathbf e_1`$、$`\mathbf e_2`$，單位法線為 $`\mathbf n`$。在貼合接觸區，假設布料中面法線與支撐面法線一致；定義有號第二基本形式的分量 $`b_{ij}=-\mathbf n\cdot\partial_{\mathbf e_i}\mathbf e_j`$，並選取符號使外凸圓柱／球面的主曲率為正。$`\mathbf N_s`$ 是目前切平面中的對稱 membrane resultant tensor，分量 $`N_{ij}`$ 的單位為 N/m；$`b_{ij}`$ 的單位為 1/m。

其法向力來源可由小面片的邊界 traction 推出。取面片兩側沿 $`\mathbf e_1`$ 相對的邊，兩側單位切向因曲率沿法線方向的變化而相差一個一階角度；乘上張力 resultant 後，兩側 traction 的法向分量相減，除以面片面積，極限即為 $`N_{11}b_{11}`$。沿 $`\mathbf e_2`$ 的另一對邊同理給出 $`N_{22}b_{22}`$；若有面內 shear resultant，混合分量在兩組邊界均有貢獻。等價地，由 $`\mathbf n\cdot\partial_{\mathbf e_i}\mathbf e_j=-b_{ij}`$ 及 surface divergence 的 product rule，法向投影正好是對稱 membrane resultant 與第二基本形式的負 contraction：

$$\mathbf n\cdot\mathrm{div}_{S_t}\mathbf N_s=-\mathbf N_s:\mathbf b=-(N_{11}b_{11}+2N_{12}b_{12}+N_{22}b_{22}).$$

負號來自上述有號曲率慣例：外凸曲面上，張力所造成的內力散度指向曲面內側。若支撐面沿 $`\mathbf n`$ 方向對布料施加非負接觸壓力 $`p`$，另有法向面力 $`f_n`$ 及法向加速度 $`a_n=\ddot{\boldsymbol\chi}\cdot\mathbf n`$，目前面積質量密度為 $`\rho_A=\rho_A^0/J_s`$，並將 $`f_n`$ 定義為每單位目前面積的其他法向外力密度，法向平衡為：

$$-\mathbf N_s:\mathbf b+p+f_n=\rho_Aa_n.$$

因此：

$$p=\mathbf N_s:\mathbf b+\rho_Aa_n-f_n.$$

在 quasi-static、沒有其他法向載荷且忽略 shell bending resultant 的薄膜近似下，才化為 $`p=\mathbf N_s:\mathbf b`$。這就是曲率造成法向壓力的來源：張力方向沿曲面連續轉動，故在小面片兩側不再完全抵消；曲率越大、目前 membrane resultant 越大，所需支撐反力便越大。若 shell bending moment 不可忽略，法向平衡還包含 bending moment／transverse shear 的散度項，不能只用 $`\mathbf N_s:\mathbf b`$ 判斷壓力。

在主曲率基底中，$`b_{12}=0`$、$`b_{11}=\kappa_1`$、$`b_{22}=\kappa_2`$；若膜內力也在此基底對角化，便得到：

$$p=N_1\kappa_1+N_2\kappa_2.$$

若 wale/course 方向同時與兩個主曲率方向對齊，則可寫成：

$$p=N_w\kappa_w+N_c\kappa_c.$$

$`N_w`$、$`N_c`$ 是目前構形的 membrane tension resultant，單位 N/m；$`\kappa_w`$、$`\kappa_c`$ 是相應曲率，單位 1/m；$`p`$ 因此為 Pa。對任一目前正交基底，若 $`\mathbf N_s`$ 含 shear，公式為：

$$p=N_{11}b_{11}+2N_{12}b_{12}+N_{22}b_{22}.$$

這個近似可用圓柱檢查：若只有環向 tension $`N`$ 且半徑為 $`R`$，則 $`\kappa=1/R`$，得到 $`p=N/R`$；球面兩方向相同時得到 $`p=2N/R`$。若算得的 $`\mathbf N_s:\mathbf b`$ 為負，單邊支撐面不能提供負接觸壓力；這表示假設的完全貼合構形與單邊接觸不相容，必須解除該處接觸並重新求解自由布料平衡，而不是只把負值截成零後保留原形狀。這也直接連回第 5.1 節的 $`g\geq0`$、$`p\geq0`$ 及互補條件。
## 5. 人體接觸、摩擦與碰撞

### 5.1 Normal contact

令人體 collider 的 signed-distance function 為 $`\phi_b(\mathbf x)`$，約定人體外部為正；$`d_c`$ 是布料中面到人體表面的目標間距（可包含半厚度及數值 margin）。接觸 gap 定義為：

$$g(\mathbf x)=\phi_b(\mathbf x)-d_c.$$

不可穿透條件為 $`g\geq0`$。令法向接觸壓力為 $`p`$，單邊 contact complementarity 為：

$$g\geq0,\qquad p\geq0,\qquad pg=0.$$

這代表布料未接觸時沒有法向壓力；接觸時 gap 為零且允許有非負壓力。$`p`$ 是 contact constraint 的反力，不是另外指定的材料常數。離散實作可用 penalty、augmented Lagrangian 或 constraint projection，但必須分清楚這些是求解方法，不是材料本構。

對 penetration correction，若 $`\phi_b`$ 可微且其 gradient 非零，令位置修正沿 gradient，並先作一階線性化：

$$\phi_b(\mathbf x+\delta\mathbf x)\approx\phi_b(\mathbf x)+\nabla\phi_b(\mathbf x)\cdot\delta\mathbf x.$$

令修正後滿足 $`\phi_b(\mathbf x+\delta\mathbf x)=d_c`$，將 $`\delta\mathbf x`$ 設為 gradient 的 scalar multiple 並解之，即得到 Newton normal step：

$$\mathbf x\leftarrow\mathbf x+\frac{d_c-\phi_b(\mathbf x)}{|\nabla\phi_b(\mathbf x)|^2}\nabla\phi_b(\mathbf x).$$

若 $`\phi_b`$ 是精確 signed-distance function，則 $`|\nabla\phi_b|=1`$，此式退化為沿單位法線移動距離 $`d_c-\phi_b`$。若使用近似 implicit field，不能默認 gradient 長度為一；gradient 接近零、不連續或查詢點跨越高曲率區時，必須拒絕該步或重新求最近點。 若該 implicit field 尚未 distance-normalize，其數值不能直接用作實體厚度或碰撞 margin。以 $`\phi_b`$ 為約束函數的 multiplier $`\lambda_\phi`$ 所產生的 normal traction 為 $`\lambda_\phi\nabla\phi_b`$，故物理接觸壓力為 $`p_{\mathrm{phys}}=\lambda_\phi|\nabla\phi_b|`$；未作此換算的 multiplier 不能直接解讀成 Pa。單次 projection 只是局部修正；多個接觸同時存在時仍須迭代求解，不能假定一次投影已滿足全部 constraints。

### 5.2 Tangential friction

令相對切向速度為 $`\mathbf v_t`$，切向摩擦 traction 為 $`\mathbf t_t`$，靜摩擦係數為 $`\mu_s`$，動摩擦係數為 $`\mu_k`$。Coulomb friction 的 stick 上限為：

$$|\mathbf t_t|\leq\mu_s p.$$

stick 狀態要求相對切向速度為零，且摩擦 traction 位於此界限內。slip 狀態則沿相對滑動方向施加反向 traction：

$$\mathbf t_t=-\mu_k p\frac{\mathbf v_t}{|\mathbf v_t|},\qquad |\mathbf v_t|>0.$$

將滑動 traction 與相對切向速度內積，可得接觸的切向功率密度：

$$\mathbf t_t\cdot\mathbf v_t=-\mu_kp|\mathbf v_t|\leq0.$$

因此 slip traction 的方向必須與相對滑動速度相反，且其功率不能向布料注入能量；這是 Coulomb friction 的耗散條件。stick 則要求 $`\mathbf v_t=0`$，並由約束反力在 $`|\mathbf t_t|\leq\mu_sp`$ 的 friction cone 內維持無滑移；當所需 traction 超出此界限時才進入 slip。數值上還需保存接觸點的 tangential history／return-mapping state，否則僅在每一幀檢查 $`\mathbf v_t`$ 無法可靠區分 stick、slip 與重新黏著。[6]

$`\mathbf t_t`$ 與 $`p`$ 都是力／面積，單位 Pa。若原型只使用單一摩擦係數，等於額外假設 $`\mu_s=\mu_k`$；這是數值簡化，不是所有 hosiery–skin 接觸的必然性質。若 solver 只限制 normal penetration，卻沒有計算切向 traction 或滑移，就不能宣稱已模擬 stick–slip friction。

Hosiery–body、左右腿之間的 hosiery–hosiery，以及 hosiery–briefs／skirt contact 是不同 contact pair；應保留各自的 normal、friction、collision thickness 與 owner。不同 garment 的 solver state 不應因共用 collider 而混在一起。

### 5.3 Self-collision 與跨腿碰撞

完整 cloth self-contact 通常需要 vertex–triangle 及 edge–edge contact，並排除同一局部 mesh 的拓撲鄰居，否則相鄰 stitch 會被錯誤推開。可用 BVH、spatial hash 或 uniform grid 找候選接觸，再依距離與相對法線作窄相測試。跨腿碰撞則至少需把另一條腿的 surface 當成獨立 collider，不能只測試當前腿。

若使用低解析度 hosiery mesh，需額外檢查三角形內部的穿透；只修正頂點不足以保證整片三角形不穿過膝蓋或另一條腿。大步長或快速移動時，應採 swept collision／continuous collision detection，避免離散時間取樣直接跨過薄碰撞面。

## 6. 即時模擬可採用的幾何近似

### 6.1 Body collision proxy

依成本由低至高可採：

1. **Swept radial profiles**：沿腿部高度取多個截面，每個截面保存中心、角度方向與半徑；適合近似大致 star-shaped 的腿部截面，成本低，但對凹陷、複雜 pelvis、腿間接觸與非單值截面有限制。
2. **Capsule／ellipsoid chain**：以多個重疊 primitive 近似腿部，便於 broad phase；但在 knee、calf、ankle 連接處可能產生不自然的曲率與接觸法線。
3. **Low-resolution body triangle mesh**：以 BVH 查詢最近三角形並求 contact normal；幾何較通用，但需處理網格品質、法線連續性與更新成本。
4. **Signed-distance field**：以 3D texture、稀疏 grid 或解析函數儲存距離；查詢快速且可提供平滑法線，但解析度與窄區域細節會限制精度。

推薦先以 radial profile 作 Android baseline，再以低解析度 body mesh 或 SDF 作 reference comparison。profile collider 應由同一份 body geometry 產生，避免 renderer body surface 與 collision surface 使用不一致的尺寸。

### 6.2 Hosiery simulation mesh 與 render mesh

- **Simulation mesh**：以 wale/course 拓撲建立低解析度 shell；保留材料方向、鄰接、質量、stretch/shear/bending constraints 及 contact state。
- **Render mesh**：可比 simulation mesh 更密，透過 material coordinates 插值 simulation displacement；不得把插值後的 vertex count 當成新增物理自由度。
- **Collision mesh**：可低於 render resolution，但需以三角形內部 contact test 或保守 margin 防止穿透。
- **Microgeometry**：單絲、紗線毛羽及 stitch-scale detail 不應全部成為動態 collision vertices；它們由 parametric geometry、procedural detail 或 optical model 處理。
- **LOD**：遠景可降 mesh density，但應保留總體輪廓、局部 stretch field 與 contact silhouette；不能只因遠景看不到細節便移除必要的物理覆蓋。

模擬網格輸出的 $`\mathbf F_s`$、$`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 及 contact state，可作為 renderer 的 derived data。這些量的物理定義必須固定；不可再以未定義的「stretch」scalar 混合幾何面積、拉動距離與視覺亮度。

## 7. 對 `silk.html` 現有實作的逐項檢視

本節只描述上述 main branch `silk.html` blob 的程式行為；它是 legacy reference，不是材料真值，也不代表 Android branch 已移植相同演算法。

| 程式位置／識別符 | 實際作法 | 連續介質力學觀點與限制 |
|---|---|---|
| `createLeg()`、`tightsGeometry()`（約 L4946–4973） | 建立 skin mesh 與 hosiery mesh；保存 `rest`、`baseSkin`、`restWale`，另建立 `stretch` vertex attribute。 | 有 material-like reference geometry 與 wale tangent 的起點；但尚未建立完整 course/wale deformation gradient、constitutive stress 或全域 equilibrium。 |
| `legPatch()`（約 L6670 起） | 依 UV／腿部半徑選取局部 nodes，建立四鄰接及局部 drag patch。 | 屬局部自由度更新；patch 邊界外沒有完整 membrane equilibrium，不能代表整件褲襪的雙軸張力傳遞。 |
| `physics(dt)`（約 L7041–7117） | 以 `n.dx/dy/dz`、`n.vx/vy/vz` 更新局部位移；以 `spring`、`coupling`、`damping` 控制回復與鄰點耦合。 | 有質量／阻尼／局部回復的動力學外觀，但沒有由 $`W_m(\lambda_w,\lambda_c,\gamma)`$ 推導的 stress resultant；參數也沒有 N、N/m 或 Pa 的校準單位。 |
| `clearLegSurface()`（約 L6985–7005） | 以 257 個高度截面及角度插值的 radial profile，把 hosiery node 投影到腿部外表面。 | 是低成本 body collision proxy；適用於截面可用單一半徑描述的區域。不是一般 signed-distance contact solver，也沒有明確的 friction complementarity。 |
| `clearPatchFaces()`（約 L7007–7040） | 對 patch 的邊、三角形／四邊形代表點作最多三輪 separation，再修正 nodes。 | 比只推開 vertex 更能抑制局部長三角形穿透；仍是取樣式修正，不能保證所有 face interior、快速運動或多重接觸都無穿透。 |
| `updateMeshStrain()`（約 L7228–7260） | 由局部 tangent area ratio、較長軸伸長及 anchor displacement 合成 stretch。 | 是視覺用 strain proxy；area ratio、axial ratio 與 drag load 被經驗權重混合，並非完整 strain tensor、stress 或材料伸長本構。 |
| `updateContactSkin()`（約 L7211–7226） | 在存在既有 holes 且不是 rise patch 時，以 cloth–skin separation 調整 skin mesh 的局部 relief。 | 是局部視覺接觸／壓痕近似；沒有由接觸壓力、軟組織 compliance 或摩擦滑移推導。 |
| `poseTravel()`／`setLegPose()`（約 L7143–7190） | 以高度權重改變 knee、skin、hosiery rest position 及 collider center。 | 是 kinematic body pose deformation；不是 hosiery material strain，也不能把其位移直接計入 fabric constitutive response。 |
| `targetFromVector()`（約 L6766 起） | 以拖曳距離與 `fabric.elastic`、`fabric.denier` 合成 drag limit，超過門檻時觸發 tear。 | 是互動門檻 heuristic，不是拉伸極限或破壞應力模型；沒有試樣 force–extension／failure data 支持其物理量值。 |
| `drape`（約 L5808–6120） | 以裙子節點、link rest length、gravity、wind、三輪 position-based length/shear/bend solve 及 body collision 更新 skirt。 | 這是 skirt PBD／mass-spring-like solver，不是 hosiery solver。它的 link stiffness、mobility、wind response 不能直接移植成褲襪本構參數。 |

### 7.1 必須修正的解讀

1. `elastic=65` 目前同時影響局部 drag spring/damping 與 drag limit；這種程式耦合不代表它在物理上同時是材料 modulus 和破壞門檻。
2. `updateMeshStrain()` 的輸出適合暫作 rendering hint；在有真正 $`\mathbf F_s`$ 後，應由 wale/course stretch、shear、面積變化等分量重新定義 shader inputs。
3. `clearLegSurface()` 的 radial profile 可以作為快速 collider，但應以 body mesh／SDF 的 reference test 驗證其 penetration error，尤其是 knee、inner thigh、pelvis 及兩腿交疊區。
4. `physics(dt)` 是局部 patch 行為；若保留作互動近似，應明確稱為 local drag response，而不是完整 garment simulation。
5. `silk.html` 的 skirt solver 可供 PBD constraint ordering、低成本碰撞及 render mesh interpolation 參考；不得把 skirt 的 gravity、wind、fold memory 或 link stiffness 當成 hosiery material law。
6. `silk.html` 的 tear／holes／repair 功能屬 legacy interaction；native project 的固定 scope 若排除 tearing、holes 與 damage，不能因 HTML 有此功能便將它們加入新模型。

### 7.2 目前參數與分支差異

`HOSIERY_PHY_OPTICS_MODEL.md` §9 記錄的 main HTML 初始 `fabric.denier` 是 20，`elastic` 是 65。native Android 工作提示中的 120D 是另一個 branch 的固定移植目標；兩者不能混寫成 main `silk.html` 的目前設定。無論 20D 或 120D，denier 都只描述 yarn linear density，不能單獨決定面內剛性、loop geometry 或接觸壓力。

## 8. 建議的實作次序與驗收

### Phase A — 材料與參考幾何

- 取得目標樣本與量測資料，建立 material metadata、單位、試樣批次、方向、伸長範圍及 uncertainty。
- 從顯微／micro-CT 或可校準影像取得 course/wale pitch、stitch geometry 與鬆弛尺寸。
- 先離線擬合 wale/course/shear 與雙軸 coupling；若採 shell，再量測彎曲及 membrane–bending coupling，並以 held-out test samples 驗證，不以同一批資料同時擬合及驗收。

### Phase B — 靜態穿著與接觸

- 建立人體 body collision proxy 與褲襪材料座標 mapping。
- 解出鬆弛尺寸到人體幾何的 pre-strain；加入 waistband、toe、crotch 等必要邊界條件。
- 先完成 quasi-static body contact，量測局部 stretch、contact gap 與 pressure；確認不穿透及接觸壓力趨勢合理。

### Phase C — 動態 patch／摩擦

- 在靜態平衡上加入 inertia、客觀 rate-dependent dissipation、friction 及局部 drag boundary condition；黏性與接觸摩擦的耗散須分開核對。
- 拖曳點應以 material coordinates／barycentric coordinates 固定，不能在 mesh 更新後任意跳到另一個 material point。
- release 時保留一致的 velocity／momentum；檢查 timestep、solver iteration 與 mesh resolution 的敏感度。

### Phase D — 幾何與 renderer coupling

- Simulation mesh、collision proxy、render mesh 分離管理；由 simulation mesh 插值至 render mesh。
- 以明確的 deformation quantities 更新 renderer；光學 scattering、coverage／transmission 仍由光學模型處理。
- 以近／中／遠距離及不同 stretch state 比較 silhouette、contact、folding 與 shading；不得以 shader visually plausible 取代機械驗證。

### 最低驗收條件

1. uniaxial、biaxial、shear、cyclic tests 的 force–extension／stress–strain curve 在校準範圍內可重現。
2. 穿著到已知腿模時，wale/course strain、局部壓力及接觸區分布與量測趨勢一致。
3. body contact、跨腿 contact 與必要 self-contact 不出現持續穿透；快速運動時需有 swept test 或可量測的穿透上界。
4. 改變 timestep、mesh resolution 與 solver iteration 後，關鍵物理量維持在已定義 tolerance 內。
5. 能量／動量平衡、非負 viscous／frictional dissipation、接觸法線及摩擦方向符合模型定義；不得把數值穩定但非物理解釋的結果標成物理正確。
6. 所有未校準參數明確標為 `unknown`、`empirical` 或 `uncalibrated`；沒有實測時不得宣稱 120D 材料已校準。

## 9. 研究依據

以下引用為已核對出版者或學術資料庫書目紀錄的同行評審期刊論文；英文原題後附本文繁體中文譯名。各研究樣本的材料及結構不同；引用其模型或量測方法，不代表可直接移植其材料係數。

1. **Rong Liu, Yi Lin Kwok, Yi Li, Terence T. Lao, Xin Zhang, Xiao Qun Dai (2006).** “A three-dimensional biomechanical model for numerical simulation of dynamic pressure functional performances of Graduated Compression Stocking (GCS).”（漸進式壓力襪動態壓力功能的三維生物力學數值模型） *Fibers and Polymers*, 7(4), 389–397. DOI: [10.1007/BF02875771](https://doi.org/10.1007/BF02875771). [PolyU Scholars Hub record](https://research.polyu.edu.hk/en/publications/a-three-dimensional-biomechanical-model-for-numerical-simulation-/)。該研究以真實腿部幾何及材料資料建立 orthotropic shell stocking model，並模擬穿著過程中的 finite relative sliding contact；學術資料庫將其標示為 peer-reviewed journal article。研究對象為 medical graduated compression stocking，不是本專案一般黑色褲襪。
2. **Miloš Lozo, Ivo Lovričević, Željka Pavlović, Zlatko Vrljičak (2021).** “Designing compression of preventive compression stockings.”（預防性壓力襪的壓力設計） *Journal of Engineered Fibers and Fabrics*, 16. DOI: [10.1177/15589250211060406](https://doi.org/10.1177/15589250211060406). [Publisher article](https://journals.sagepub.com/doi/full/10.1177/15589250211060406)；[SAGE peer-review policy](https://journals.sagepub.com/author-instructions/jef)。研究 tubular hosiery knit 的結構、紗線與 force–elongation；其樣本是 preventive compression hosiery，不能直接視為本專案目標材料。
3. **Miloš Lozo, Željko Penava, Ivo Lovričević, Zlatko Vrljičak (2022).** “The Structure and Compression of Medical Compression Stockings.”（醫療壓力襪的結構與壓縮） *Materials*, 15(1), 353. DOI: [10.3390/ma15010353](https://doi.org/10.3390/ma15010353). [Publisher article](https://www.mdpi.com/1996-1944/15/1/353)；[PubMed record](https://pubmed.ncbi.nlm.nih.gov/35009499/)；[Materials peer-review policy](https://www.mdpi.com/journal/materials/instructions)。提供 stocking yarn arrangement、loop structure、elongation 及 leg pressure 的實驗資料；醫療壓力襪的構造與材料不可直接當成一般 pantyhose。
4. **Baptiste Pierrat, Vít Nováček, Stéphane Avril (2021).** “Mechanical characterization and modeling of knitted textile implants with permanent set.”（具有永久變形的針織紡織植入網之力學特性分析與建模） *Journal of the Mechanical Behavior of Biomedical Materials*, 114, 104210. DOI: [10.1016/j.jmbbm.2020.104210](https://doi.org/10.1016/j.jmbbm.2020.104210). [PubMed record](https://pubmed.ncbi.nlm.nih.gov/33338783/)；[Publisher article](https://www.sciencedirect.com/science/article/abs/pii/S1751616120307529)。提出具 anisotropy 與 permanent set 的 knitted textile constitutive model，並以 cyclic uniaxial、planar equibiaxial 及 plunger tests 校準／驗證。研究對象是 surgical mesh，僅作本構與量測方法參考。
5. **Minh Quang Pham, Oliver Döbrich, Wolfgang Trümper, Thomas Gereke, Chokri Cherif (2019).** “Numerical Modelling of the Mechanical Behaviour of Biaxial Weft-Knitted Fabrics on Different Length Scales.”（不同尺度下雙軸緯編針織物的力學行為數值建模） *Materials*, 12(22), 3693. DOI: [10.3390/ma12223693](https://doi.org/10.3390/ma12223693). [Publisher article](https://www.mdpi.com/1996-1944/12/22/3693)；[PubMed record](https://pubmed.ncbi.nlm.nih.gov/31717408/)；[Materials peer-review policy](https://www.mdpi.com/journal/materials/instructions)。比較 macro-scale shell 與 meso-scale yarn beam models，並以實驗比較 tensile、shear、friction 及 forming response。研究對象是雙軸增強針織複合材料，不是 hosiery；可參考多尺度方法，不可直接移植其材料係數。
6. **Jie Li, Gilles Daviet, Rahul Narain, Florence Bertails-Descoubes, Matthew Overby, George E. Brown, Laurence Boissieux (2018).** “An implicit frictional contact solver for adaptive cloth simulation.”（用於自適應布料模擬的隱式摩擦接觸求解器） *ACM Transactions on Graphics*, 37(4), Article 52, 1–15. DOI: [10.1145/3197517.3201308](https://doi.org/10.1145/3197517.3201308). [ACM record](https://doi.org/10.1145/3197517.3201308)。研究 cloth–body 與 cloth self-contact 的 Coulomb friction，並以 adaptive refinement 處理局部接觸。它是高精度接觸方法參考，不表示本專案即時 renderer 必須採用相同成本的 solver。

7. **A. U. Loginov, S. A. Grishanov, R. J. Harwood (2002).** “Modelling the Load–Extension Behaviour of Plain-knitted Fabric: Part I: A Unit-cell Approach towards Knitted-fabric Mechanics.”（平針織物負載－伸長行為建模：第一部分，針織物力學的單元胞方法） *The Journal of The Textile Institute*, 93(3), 218–238. DOI: [10.1080/00405000208630566](https://doi.org/10.1080/00405000208630566). [Publisher record](https://www.tandfonline.com/doi/abs/10.1080/00405000208630566)。以線圈幾何與紗線機械性質建立 quasi-static load–extension unit-cell model；其樣本與結構須和本專案褲襪另行比對。

8. **Ka Fai Choi, Tin Yee Lo (2006).** “The Shape and Dimensions of Plain Knitted Fabric: A Fabric Mechanical Model.”（平針織物的形狀與尺寸：布料力學模型） *Textile Research Journal*, 76(10), 777–786. DOI: [10.1177/0040517507069030](https://doi.org/10.1177/0040517507069030). [Publisher record](https://journals.sagepub.com/doi/10.1177/0040517507069030)。模型考慮彎曲紗線、非線性 yarn mechanics、residual torque 及 loop rotation，並與布料尺寸／wale spirality 測量比較。

9. **Hideo Morooka, Yoichi Matsumoto, Harumi Morooka (1998).** “A Geometric Analysis of the Stitch Form of a Circular Plain Knit Fabric Inserted Over a Cylinder.”（圓筒上圓編平針織物線圈形態的幾何分析） *Textile Research Journal*, 68(12), 930–936. DOI: [10.1177/004051759806801208](https://doi.org/10.1177/004051759806801208). [Publisher record](https://journals.sagepub.com/doi/10.1177/004051759806801208)。研究分析褲襪腿部使用的 circular plain knit stitch，將其置於圓柱後，以半徑、紗線直徑、course／wale 數、覆蓋高度及紗線長度推導局部 loop geometry；這支持穿著映射需保留 stitch geometry，但不是本專案目標紗線的本構量測。

10. **David J. Steigmann (2008).** “Two-dimensional models for the combined bending and stretching of plates and shells based on three-dimensional linear elasticity.”（以三維線性彈性為基礎、結合板殼彎曲與伸展的二維模型） *International Journal of Engineering Science*, 46(7), 654–676. DOI: [10.1016/j.ijengsci.2008.01.015](https://doi.org/10.1016/j.ijengsci.2008.01.015). [Publisher record](https://www.sciencedirect.com/science/article/pii/S0020722508000256)。由厚度方向的三維能量降階至二維 shell energy，作為 membrane、bending 與 coupling 項來源的理論參考；其材料假設不是針織褲襪本構。

11. **Xiang Yu, Yibin Fu, Hui-Hui Dai (2020).** “A refined dynamic finite-strain shell theory for incompressible hyperelastic materials: equations and two-dimensional shell virtual work principle.”（不可壓縮超彈性材料的精化動態有限應變殼理論：方程與二維殼虛功原理） *Proceedings of the Royal Society A: Mathematical, Physical and Engineering Sciences*, 476(2237), Article 20200031. DOI: [10.1098/rspa.2020.0031](https://doi.org/10.1098/rspa.2020.0031). [Royal Society／PMC record](https://pmc.ncbi.nlm.nih.gov/articles/PMC7277122/)。推導 finite-strain shell equations 與二維 virtual-work principle，作為 surface force／shell balance 的數學參考；研究材料為不可壓縮 hyperelastic continuum，不是 knitted fabric.

12. **H. M. Verhelst, M. Möller, J. H. Den Besten (2025).** “A wrinkling model for general hyperelastic materials based on tension field theory.” *Computer Methods in Applied Mechanics and Engineering*, 441, Article 117955. DOI: [10.1016/j.cma.2025.117955](https://doi.org/10.1016/j.cma.2025.117955). [Publisher record](https://www.sciencedirect.com/science/article/pii/S0045782525002270)。研究將 tension-field formulation 擴展至 finite-strain hyperelastic materials，並比較平均皺褶面與 shell solution；此方法降低自由度，但不取代解析真實 wrinkle geometry 的 shell model。

13. **Takashi Iwasa (2018).** “Experimental verification on wrinkling behavior given by wrinkling analysis using the tension field theory.” *International Journal of Solids and Structures*, 136–137, 1–12. DOI: [10.1016/j.ijsolstr.2017.11.028](https://doi.org/10.1016/j.ijsolstr.2017.11.028). [Publisher record](https://www.sciencedirect.com/science/article/pii/S0020768317305310)。以 shear-loaded membrane 的 photogrammetry measurements 對照 tension-field analysis；其結果指出分析面形對應皺褶平均／中性面而非實際 wrinkle surface，支持不能用此理論預測局部皺褶波長與真實表面細節。

## 10. 模型結論

第一個可實作且可驗證的目標應是 **orthotropic, nonlinear membrane/shell + measured pre-strain + body contact**，而不是先把現有 `elastic` 係數改名成 Young's modulus。完整因果鏈為：由鬆弛參考曲面與 material mapping 得到 $`\mathbf F_s`$，由 metric invariants 求 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 與 $`J_s`$，以目標樣本的 force–extension／biaxial／shear tests 識別 $`W_m`$，再由 chain rule 得到 $`\mathbf P_s^{\mathrm e}`$；若速率效應有量測證據，另加客觀耗散 resultant $`\mathbf P_s^{\mathrm v}`$。透過 surface Piola transformation 得到目前膜內力合力 $`\mathbf N_s`$，並在 shell model 中以厚度降階及彎曲量測決定 $`W_b`$ 與必要的 $`W_{mb}`$。最後以穿著邊界、單邊 contact、摩擦及 body geometry 解出平衡，曲率壓力則由 $`\mathbf N_s:\mathbf b`$ 的法向平衡推得；求得的 deformation/contact quantities 才能離散至 simulation mesh 並輸出 renderer。

若後續量測顯示 stitch rotation、yarn sliding 或 contact friction 主導局部行為，應把該區升級為 meso-scale loop/yarn model；不必在整條腿上都建立單纖維／單線圈自由度。若資料不足，保留經驗式 solver 作明確標記的 visual approximation，並與物理模型分開，不應虛構校準參數。
