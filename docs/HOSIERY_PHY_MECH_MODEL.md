# HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

要使用 Fréchet derivative，取包含所考慮變形的開鄰域 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

U_m\subset X_m`$，並假設能量密度在此處有 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

C^1`$ 延拓；例如其成長可滿足 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

|W_m(\mathbf F)|\leq C(1+|\mathbf F|^q)`$ 及 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

|D_{\mathbf F}W_m(\mathbf F)|\leq C(1+|\mathbf F|^{q-1})`$。這使積分泛函在 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

U_m`$ 上可定義 Fréchet derivative。實際 admissible set # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

\mathcal A_m`$ 仍須另外施加 trace、非退化及接觸條件；不能把這些限制集合誤當成整個 Banach space 的開集。對 $`\boldsymbol\chi\in\mathcal A_m`$，Fréchet derivative $`DE_m[\boldsymbol\chi]`$ 是作用於 $`V_m`$ 的有界線性泛函；其方向導數為：

$$DE_m[\boldsymbol\chi](\boldsymbol\eta)=\lim_{h\to0}\frac{E_m[\boldsymbol\chi+h\boldsymbol\eta]-E_m[\boldsymbol\chi]}{h}.$$

此處 $`h`$ 為實數，且 $`\boldsymbol\eta\in V_m`$；對固定的 admissible $`\boldsymbol\chi`$，$`h`$ 取足夠小且使該變分路徑仍位於 immersion 與能量定義域內。下文的 $`\delta E_m`$ 只作為這個 Fréchet derivative 的簡寫，不另代表一個未定義的運算。

由 $`W_m`$ 對面內 deformation gradient 作變分，可得 reference-configuration 的 surface first Piola stress resultant：

$$\mathbf P_s=\frac{\partial W_m}{\partial\mathbf F_s}.$$

它把參考切向量映射成目前方向的膜內力合力，單位為 N/m。由於 $`W_m`$ 實際以 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 表示，對 $`\mathbf F_s`$ 的導數必須經由第 2 節的運動學變數依 chain rule 計算。

由 $`\mathbf F_s(\boldsymbol\chi)`$ 對 $`\boldsymbol\chi`$ 的線性依賴，任一 $`\boldsymbol\eta\in V_m`$ 的變分滿足 $`D\mathbf F_s[\boldsymbol\chi](\boldsymbol\eta)=\nabla_{S_0}\boldsymbol\eta`$。因此 chain rule 給出膜能量泛函的 Fréchet derivative：

$$DE_m[\boldsymbol\chi](\boldsymbol\eta)=\int_{S_0}\mathbf P_s:\nabla_{S_0}\boldsymbol\eta\,\mathrm dA_0.$$

其中 $`:`$ 表示切平面分量的內積收縮，$`\mathbf P_s=D_{\mathbf F_s}W_m`$。此式是弱式的一階變分，並非單點能量密度本身的變分。若進一步有 $`\mathbf P_s\in H(\mathrm{Div}_{S_0};S_0)`$，即可使用 surface integration by parts：

$$\int_{S_0}\mathbf P_s:\nabla_{S_0}\boldsymbol\eta\,\mathrm dA_0=-\int_{S_0}\mathrm{Div}_{S_0}\mathbf P_s\cdot\boldsymbol\eta\,\mathrm dA_0+\langle\mathbf P_s\boldsymbol\nu_0,\mathrm{Tr}\boldsymbol\eta\rangle_{\partial S_0}.$$

$`H(\mathrm{Div}_{S_0};S_0)`$ 表示 $`\mathbf P_s`$ 與其 surface divergence 均為平方可積的場；$`\boldsymbol\nu_0`$ 是參考曲面的外 conormal，邊界 pairing 是適當 trace space 間的對偶配對。對 $`\Gamma_D`$ 上的虛位移，trace 為零，該部分邊界項消失；未指定位移的邊界則由自然 traction condition 決定。若場足夠光滑，上式退化為通常的邊界線積分。故強式內力密度為 $`\mathrm{Div}_{S_0}\mathbf P_s`$；若 $`\mathbf P_s`$ 不具上述 divergence regularity，仍可保留前一個弱式，不能逕自宣稱已得到逐點成立的強式。$`\mathbf P_s`$ 是 reference stress resultant，不能未經構形轉換便當作目前表面每單位長度上的張力。

目前構形的 membrane stress resultant 記為 $`\mathbf N_s`$。兩者的面積轉換關係為：

$$\mathbf N_s=\frac{1}{J_s}\mathbf P_s\mathbf F_s^{T}.$$

$`\mathbf N_s`$ 是目前切平面內每單位目前邊長的力合力，單位仍為 N/m；它也不是三維 Cauchy stress（Pa）。後續曲率壓力式使用的是目前構形的 $`\mathbf N_s`$，不是直接把 $`\mathbf P_s`$ 的分量代入。

令 $`\rho_A^0`$ 為單位參考面積質量，$`\mathbf f_g^0`$ 為重力、$`\mathbf f_{\mathrm{ext}}^0`$ 為其他外力、$`\mathbf f_{\mathrm{contact}}^0`$ 為接觸力，以上外力皆以每單位參考面積表示。

若某項接觸力先以目前面積上的 traction $`\mathbf t_c`$ 表示，則換成此處的 reference-area density 時須乘上面積倍率：$`\mathbf f_{\mathrm{contact}}^0=J_s\mathbf t_c`$。因此不能把目前面積上的壓力數值直接當作每單位參考面積的力密度。純 membrane 模型不含 $`E_b`$。若採 shell，先將 bending energy 定義為 $`C^1`$ 泛函 $`E_b:\mathcal A_b\subset H^2(S_0;\mathbb R^3)\to\mathbb R`$；其一階變分 $`DE_b[\boldsymbol\chi](\boldsymbol\eta)`$ 先以弱式理解。只有在解與曲率能量密度具有足夠的額外 regularity、可合法再次分部積分時，才能把它寫成面力密度加上高階邊界項。若該表示成立，定義 $`\mathbf f_b^0`$ 的符號為：

$$DE_b[\boldsymbol\chi](\boldsymbol\eta)=-\int_{S_0}\mathbf f_b^0\cdot\boldsymbol\eta\,\mathrm dA_0+\text{boundary terms}.$$

若 $`\mathbf f_b^0`$ 尚不能表示成普通可積函數，則 $`DE_b`$ 應保留為對偶空間中的弱作用量，不可先假設存在 pointwise bending force density。相應的高階自然邊界條件仍須由所選 shell model 指定。當上述面力密度存在時，參考構形上的強式動量平衡為：

$$\rho_A^0\ddot{\boldsymbol\chi}=\mathrm{Div}_{S_0}\mathbf P_s+\mathbf f_g^0+\mathbf f_{\mathrm{ext}}^0+\mathbf f_{\mathrm{contact}}^0+\mathbf f_b^0.$$

左側與右側的單位均為 N/m²：$`\rho_A^0`$ 是 kg/m²，$`\ddot{\boldsymbol\chi}`$ 是 m/s²，surface divergence 使 N/m 的 $`\mathbf P_s`$ 變成 N/m²。由於 $`\mathbf P_s`$ 是 reference stress resultant，這裡必須使用 reference surface divergence $`\mathrm{Div}_{S_0}`$；若改用目前構形的 divergence，便須整套改用目前構形的 stress resultant 與面積力密度，不能混合兩種寫法。

這個方程必須與初始位置、初始速度、邊界條件及接觸條件一起求解。只有在慣性相對於內力與外力足夠小時，才可採 quasi-static balance 並省略左側加速度；不能只因希望計算較快便省略 inertia。

若量測支持局部 rate-dependent viscous response，可用耗散勢 $`\mathcal R`$ 表示一類 viscous contribution：

$$\mathbf P_s=\frac{\partial W_m}{\partial\mathbf F_s}+\frac{\partial\mathcal R}{\partial\dot{\mathbf F}_s}.$$

此式只適用於可由該耗散勢描述的 rate-dependent model；$`\mathcal R`$ 是單位參考面積、單位時間的耗散勢。它不是所有 knitted-fabric hysteresis 的通用公式。若循環測試顯示 permanent set、stress relaxation、cyclic softening 或歷史依賴，便須引入 internal variables 及其 evolution law。單一 scalar damping 只能耗散動能，不能自動重現這些歷史效應。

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

這只是一個 circumference-based initial estimate，不是局部真實 strain；它忽略軸向伸長、線圈滑移、非圓截面、縫合／褲底幾何及雙軸耦合。正式初始狀態應由參考網格到人體表面的 material correspondence 求出 $`\mathbf F_s`$，再計算 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 及 $`J_s`$。

### 4.2 穿著平衡與邊界條件

穿著後的平衡由材料內力、重力、人體接觸及 garment boundary constraints 共同決定。必須明確指定：

- waistband／上緣的邊界位置、允許滑動方向與約束方式；
- 足部／腳踝端的開口、toe／heel 結構是否建模；
- crotch、gusset 與左右腿之間的連接關係；
- 褲襪相對人體的滑移與摩擦；
- 人腿姿勢變化時，body surface 是固定剛體、變形 soft body，還是由外部 pose 驅動的 kinematic collider。

若模型只處理腿部局部區域，可把上端／下端的裁切邊界設成明確的 Dirichlet 或 traction boundary；但不能將裁切邊界造成的假性應力集中解讀為真實 waistband 或 toe 的材料反應。

在 frictionless、quasi-static 的初始穿著問題中，選定的膜／殼 admissible space 上定義總勢能泛函：

$$\Pi[\boldsymbol\chi]=\int_{S_0}\left(W_m(\mathbf F_s)+W_b\right)\,\mathrm dA_0+E_g[\boldsymbol\chi].$$

$`E_g`$ 是重力位能；須假設各能量項有限且在所選 admissible neighbourhood 內為 Fréchet differentiable。記 $`D\Pi[\boldsymbol\chi]\in V^*`$ 為其導數，則：

$$D\Pi[\boldsymbol\chi](\boldsymbol\eta)=DE_m[\boldsymbol\chi](\boldsymbol\eta)+DE_b[\boldsymbol\chi](\boldsymbol\eta)+DE_g[\boldsymbol\chi](\boldsymbol\eta).$$

純 membrane 模型取 $`DE_b=0`$。無 active unilateral contact 且沒有其他不等式限制時，局部極小解必須滿足對所有 $`\boldsymbol\eta\in V`$ 的 stationary condition：

$$D\Pi[\boldsymbol\chi](\boldsymbol\eta)=0.$$

這是必要的一階條件，不是局部極小的充分條件；局部穩定性還須檢查二階變分或其他適當穩定性條件。

有 body non-penetration 時，令 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

要使用 Fréchet derivative，取包含所考慮變形的開鄰域 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

U_m\subset X_m`$，並假設能量密度在此處有 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

C^1`$ 延拓；例如其成長可滿足 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

|W_m(\mathbf F)|\leq C(1+|\mathbf F|^q)`$ 及 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

|D_{\mathbf F}W_m(\mathbf F)|\leq C(1+|\mathbf F|^{q-1})`$。這使積分泛函在 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

U_m`$ 上可定義 Fréchet derivative。實際 admissible set # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

\mathcal A_m`$ 仍須另外施加 trace、非退化及接觸條件；不能把這些限制集合誤當成整個 Banach space 的開集。對 $`\boldsymbol\chi\in\mathcal A_m`$，Fréchet derivative $`DE_m[\boldsymbol\chi]`$ 是作用於 $`V_m`$ 的有界線性泛函；其方向導數為：

$$DE_m[\boldsymbol\chi](\boldsymbol\eta)=\lim_{h\to0}\frac{E_m[\boldsymbol\chi+h\boldsymbol\eta]-E_m[\boldsymbol\chi]}{h}.$$

此處 $`h`$ 為實數，且 $`\boldsymbol\eta\in V_m`$；對固定的 admissible $`\boldsymbol\chi`$，$`h`$ 取足夠小且使該變分路徑仍位於 immersion 與能量定義域內。下文的 $`\delta E_m`$ 只作為這個 Fréchet derivative 的簡寫，不另代表一個未定義的運算。

由 $`W_m`$ 對面內 deformation gradient 作變分，可得 reference-configuration 的 surface first Piola stress resultant：

$$\mathbf P_s=\frac{\partial W_m}{\partial\mathbf F_s}.$$

它把參考切向量映射成目前方向的膜內力合力，單位為 N/m。由於 $`W_m`$ 實際以 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 表示，對 $`\mathbf F_s`$ 的導數必須經由第 2 節的運動學變數依 chain rule 計算。

由 $`\mathbf F_s(\boldsymbol\chi)`$ 對 $`\boldsymbol\chi`$ 的線性依賴，任一 $`\boldsymbol\eta\in V_m`$ 的變分滿足 $`D\mathbf F_s[\boldsymbol\chi](\boldsymbol\eta)=\nabla_{S_0}\boldsymbol\eta`$。因此 chain rule 給出膜能量泛函的 Fréchet derivative：

$$DE_m[\boldsymbol\chi](\boldsymbol\eta)=\int_{S_0}\mathbf P_s:\nabla_{S_0}\boldsymbol\eta\,\mathrm dA_0.$$

其中 $`:`$ 表示切平面分量的內積收縮，$`\mathbf P_s=D_{\mathbf F_s}W_m`$。此式是弱式的一階變分，並非單點能量密度本身的變分。若進一步有 $`\mathbf P_s\in H(\mathrm{Div}_{S_0};S_0)`$，即可使用 surface integration by parts：

$$\int_{S_0}\mathbf P_s:\nabla_{S_0}\boldsymbol\eta\,\mathrm dA_0=-\int_{S_0}\mathrm{Div}_{S_0}\mathbf P_s\cdot\boldsymbol\eta\,\mathrm dA_0+\langle\mathbf P_s\boldsymbol\nu_0,\mathrm{Tr}\boldsymbol\eta\rangle_{\partial S_0}.$$

$`H(\mathrm{Div}_{S_0};S_0)`$ 表示 $`\mathbf P_s`$ 與其 surface divergence 均為平方可積的場；$`\boldsymbol\nu_0`$ 是參考曲面的外 conormal，邊界 pairing 是適當 trace space 間的對偶配對。對 $`\Gamma_D`$ 上的虛位移，trace 為零，該部分邊界項消失；未指定位移的邊界則由自然 traction condition 決定。若場足夠光滑，上式退化為通常的邊界線積分。故強式內力密度為 $`\mathrm{Div}_{S_0}\mathbf P_s`$；若 $`\mathbf P_s`$ 不具上述 divergence regularity，仍可保留前一個弱式，不能逕自宣稱已得到逐點成立的強式。$`\mathbf P_s`$ 是 reference stress resultant，不能未經構形轉換便當作目前表面每單位長度上的張力。

目前構形的 membrane stress resultant 記為 $`\mathbf N_s`$。兩者的面積轉換關係為：

$$\mathbf N_s=\frac{1}{J_s}\mathbf P_s\mathbf F_s^{T}.$$

$`\mathbf N_s`$ 是目前切平面內每單位目前邊長的力合力，單位仍為 N/m；它也不是三維 Cauchy stress（Pa）。後續曲率壓力式使用的是目前構形的 $`\mathbf N_s`$，不是直接把 $`\mathbf P_s`$ 的分量代入。

令 $`\rho_A^0`$ 為單位參考面積質量，$`\mathbf f_g^0`$ 為重力、$`\mathbf f_{\mathrm{ext}}^0`$ 為其他外力、$`\mathbf f_{\mathrm{contact}}^0`$ 為接觸力，以上外力皆以每單位參考面積表示。

若某項接觸力先以目前面積上的 traction $`\mathbf t_c`$ 表示，則換成此處的 reference-area density 時須乘上面積倍率：$`\mathbf f_{\mathrm{contact}}^0=J_s\mathbf t_c`$。因此不能把目前面積上的壓力數值直接當作每單位參考面積的力密度。純 membrane 模型不含 $`E_b`$。若採 shell，先將 bending energy 定義為 $`C^1`$ 泛函 $`E_b:\mathcal A_b\subset H^2(S_0;\mathbb R^3)\to\mathbb R`$；其一階變分 $`DE_b[\boldsymbol\chi](\boldsymbol\eta)`$ 先以弱式理解。只有在解與曲率能量密度具有足夠的額外 regularity、可合法再次分部積分時，才能把它寫成面力密度加上高階邊界項。若該表示成立，定義 $`\mathbf f_b^0`$ 的符號為：

$$DE_b[\boldsymbol\chi](\boldsymbol\eta)=-\int_{S_0}\mathbf f_b^0\cdot\boldsymbol\eta\,\mathrm dA_0+\text{boundary terms}.$$

若 $`\mathbf f_b^0`$ 尚不能表示成普通可積函數，則 $`DE_b`$ 應保留為對偶空間中的弱作用量，不可先假設存在 pointwise bending force density。相應的高階自然邊界條件仍須由所選 shell model 指定。當上述面力密度存在時，參考構形上的強式動量平衡為：

$$\rho_A^0\ddot{\boldsymbol\chi}=\mathrm{Div}_{S_0}\mathbf P_s+\mathbf f_g^0+\mathbf f_{\mathrm{ext}}^0+\mathbf f_{\mathrm{contact}}^0+\mathbf f_b^0.$$

左側與右側的單位均為 N/m²：$`\rho_A^0`$ 是 kg/m²，$`\ddot{\boldsymbol\chi}`$ 是 m/s²，surface divergence 使 N/m 的 $`\mathbf P_s`$ 變成 N/m²。由於 $`\mathbf P_s`$ 是 reference stress resultant，這裡必須使用 reference surface divergence $`\mathrm{Div}_{S_0}`$；若改用目前構形的 divergence，便須整套改用目前構形的 stress resultant 與面積力密度，不能混合兩種寫法。

這個方程必須與初始位置、初始速度、邊界條件及接觸條件一起求解。只有在慣性相對於內力與外力足夠小時，才可採 quasi-static balance 並省略左側加速度；不能只因希望計算較快便省略 inertia。

若量測支持局部 rate-dependent viscous response，可用耗散勢 $`\mathcal R`$ 表示一類 viscous contribution：

$$\mathbf P_s=\frac{\partial W_m}{\partial\mathbf F_s}+\frac{\partial\mathcal R}{\partial\dot{\mathbf F}_s}.$$

此式只適用於可由該耗散勢描述的 rate-dependent model；$`\mathcal R`$ 是單位參考面積、單位時間的耗散勢。它不是所有 knitted-fabric hysteresis 的通用公式。若循環測試顯示 permanent set、stress relaxation、cyclic softening 或歷史依賴，便須引入 internal variables 及其 evolution law。單一 scalar damping 只能耗散動能，不能自動重現這些歷史效應。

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

這只是一個 circumference-based initial estimate，不是局部真實 strain；它忽略軸向伸長、線圈滑移、非圓截面、縫合／褲底幾何及雙軸耦合。正式初始狀態應由參考網格到人體表面的 material correspondence 求出 $`\mathbf F_s`$，再計算 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 及 $`J_s`$。

### 4.2 穿著平衡與邊界條件

穿著後的平衡由材料內力、重力、人體接觸及 garment boundary constraints 共同決定。必須明確指定：

- waistband／上緣的邊界位置、允許滑動方向與約束方式；
- 足部／腳踝端的開口、toe／heel 結構是否建模；
- crotch、gusset 與左右腿之間的連接關係；
- 褲襪相對人體的滑移與摩擦；
- 人腿姿勢變化時，body surface 是固定剛體、變形 soft body，還是由外部 pose 驅動的 kinematic collider。

若模型只處理腿部局部區域，可把上端／下端的裁切邊界設成明確的 Dirichlet 或 traction boundary；但不能將裁切邊界造成的假性應力集中解讀為真實 waistband 或 toe 的材料反應。

在 frictionless、quasi-static 的初始穿著問題中，選定的膜／殼 admissible space 上定義總勢能泛函：

$$\Pi[\boldsymbol\chi]=\int_{S_0}\left(W_m(\mathbf F_s)+W_b\right)\,\mathrm dA_0+E_g[\boldsymbol\chi].$$

$`E_g`$ 是重力位能；須假設各能量項有限且在所選 admissible neighbourhood 內為 Fréchet differentiable。記 $`D\Pi[\boldsymbol\chi]\in V^*`$ 為其導數，則：

$$D\Pi[\boldsymbol\chi](\boldsymbol\eta)=DE_m[\boldsymbol\chi](\boldsymbol\eta)+DE_b[\boldsymbol\chi](\boldsymbol\eta)+DE_g[\boldsymbol\chi](\boldsymbol\eta).$$

純 membrane 模型取 $`DE_b=0`$。無 active unilateral contact 且沒有其他不等式限制時，局部極小解必須滿足對所有 $`\boldsymbol\eta\in V`$ 的 stationary condition：

$$D\Pi[\boldsymbol\chi](\boldsymbol\eta)=0.$$

這是必要的一階條件，不是局部極小的充分條件；局部穩定性還須檢查二階變分或其他適當穩定性條件。

G(\boldsymbol\chi)`$ 為第 5.1 節定義的 gap field；若 collider field # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

要使用 Fréchet derivative，取包含所考慮變形的開鄰域 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

U_m\subset X_m`$，並假設能量密度在此處有 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

C^1`$ 延拓；例如其成長可滿足 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

|W_m(\mathbf F)|\leq C(1+|\mathbf F|^q)`$ 及 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

|D_{\mathbf F}W_m(\mathbf F)|\leq C(1+|\mathbf F|^{q-1})`$。這使積分泛函在 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

U_m`$ 上可定義 Fréchet derivative。實際 admissible set # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

\mathcal A_m`$ 仍須另外施加 trace、非退化及接觸條件；不能把這些限制集合誤當成整個 Banach space 的開集。對 $`\boldsymbol\chi\in\mathcal A_m`$，Fréchet derivative $`DE_m[\boldsymbol\chi]`$ 是作用於 $`V_m`$ 的有界線性泛函；其方向導數為：

$$DE_m[\boldsymbol\chi](\boldsymbol\eta)=\lim_{h\to0}\frac{E_m[\boldsymbol\chi+h\boldsymbol\eta]-E_m[\boldsymbol\chi]}{h}.$$

此處 $`h`$ 為實數，且 $`\boldsymbol\eta\in V_m`$；對固定的 admissible $`\boldsymbol\chi`$，$`h`$ 取足夠小且使該變分路徑仍位於 immersion 與能量定義域內。下文的 $`\delta E_m`$ 只作為這個 Fréchet derivative 的簡寫，不另代表一個未定義的運算。

由 $`W_m`$ 對面內 deformation gradient 作變分，可得 reference-configuration 的 surface first Piola stress resultant：

$$\mathbf P_s=\frac{\partial W_m}{\partial\mathbf F_s}.$$

它把參考切向量映射成目前方向的膜內力合力，單位為 N/m。由於 $`W_m`$ 實際以 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 表示，對 $`\mathbf F_s`$ 的導數必須經由第 2 節的運動學變數依 chain rule 計算。

由 $`\mathbf F_s(\boldsymbol\chi)`$ 對 $`\boldsymbol\chi`$ 的線性依賴，任一 $`\boldsymbol\eta\in V_m`$ 的變分滿足 $`D\mathbf F_s[\boldsymbol\chi](\boldsymbol\eta)=\nabla_{S_0}\boldsymbol\eta`$。因此 chain rule 給出膜能量泛函的 Fréchet derivative：

$$DE_m[\boldsymbol\chi](\boldsymbol\eta)=\int_{S_0}\mathbf P_s:\nabla_{S_0}\boldsymbol\eta\,\mathrm dA_0.$$

其中 $`:`$ 表示切平面分量的內積收縮，$`\mathbf P_s=D_{\mathbf F_s}W_m`$。此式是弱式的一階變分，並非單點能量密度本身的變分。若進一步有 $`\mathbf P_s\in H(\mathrm{Div}_{S_0};S_0)`$，即可使用 surface integration by parts：

$$\int_{S_0}\mathbf P_s:\nabla_{S_0}\boldsymbol\eta\,\mathrm dA_0=-\int_{S_0}\mathrm{Div}_{S_0}\mathbf P_s\cdot\boldsymbol\eta\,\mathrm dA_0+\langle\mathbf P_s\boldsymbol\nu_0,\mathrm{Tr}\boldsymbol\eta\rangle_{\partial S_0}.$$

$`H(\mathrm{Div}_{S_0};S_0)`$ 表示 $`\mathbf P_s`$ 與其 surface divergence 均為平方可積的場；$`\boldsymbol\nu_0`$ 是參考曲面的外 conormal，邊界 pairing 是適當 trace space 間的對偶配對。對 $`\Gamma_D`$ 上的虛位移，trace 為零，該部分邊界項消失；未指定位移的邊界則由自然 traction condition 決定。若場足夠光滑，上式退化為通常的邊界線積分。故強式內力密度為 $`\mathrm{Div}_{S_0}\mathbf P_s`$；若 $`\mathbf P_s`$ 不具上述 divergence regularity，仍可保留前一個弱式，不能逕自宣稱已得到逐點成立的強式。$`\mathbf P_s`$ 是 reference stress resultant，不能未經構形轉換便當作目前表面每單位長度上的張力。

目前構形的 membrane stress resultant 記為 $`\mathbf N_s`$。兩者的面積轉換關係為：

$$\mathbf N_s=\frac{1}{J_s}\mathbf P_s\mathbf F_s^{T}.$$

$`\mathbf N_s`$ 是目前切平面內每單位目前邊長的力合力，單位仍為 N/m；它也不是三維 Cauchy stress（Pa）。後續曲率壓力式使用的是目前構形的 $`\mathbf N_s`$，不是直接把 $`\mathbf P_s`$ 的分量代入。

令 $`\rho_A^0`$ 為單位參考面積質量，$`\mathbf f_g^0`$ 為重力、$`\mathbf f_{\mathrm{ext}}^0`$ 為其他外力、$`\mathbf f_{\mathrm{contact}}^0`$ 為接觸力，以上外力皆以每單位參考面積表示。

若某項接觸力先以目前面積上的 traction $`\mathbf t_c`$ 表示，則換成此處的 reference-area density 時須乘上面積倍率：$`\mathbf f_{\mathrm{contact}}^0=J_s\mathbf t_c`$。因此不能把目前面積上的壓力數值直接當作每單位參考面積的力密度。純 membrane 模型不含 $`E_b`$。若採 shell，先將 bending energy 定義為 $`C^1`$ 泛函 $`E_b:\mathcal A_b\subset H^2(S_0;\mathbb R^3)\to\mathbb R`$；其一階變分 $`DE_b[\boldsymbol\chi](\boldsymbol\eta)`$ 先以弱式理解。只有在解與曲率能量密度具有足夠的額外 regularity、可合法再次分部積分時，才能把它寫成面力密度加上高階邊界項。若該表示成立，定義 $`\mathbf f_b^0`$ 的符號為：

$$DE_b[\boldsymbol\chi](\boldsymbol\eta)=-\int_{S_0}\mathbf f_b^0\cdot\boldsymbol\eta\,\mathrm dA_0+\text{boundary terms}.$$

若 $`\mathbf f_b^0`$ 尚不能表示成普通可積函數，則 $`DE_b`$ 應保留為對偶空間中的弱作用量，不可先假設存在 pointwise bending force density。相應的高階自然邊界條件仍須由所選 shell model 指定。當上述面力密度存在時，參考構形上的強式動量平衡為：

$$\rho_A^0\ddot{\boldsymbol\chi}=\mathrm{Div}_{S_0}\mathbf P_s+\mathbf f_g^0+\mathbf f_{\mathrm{ext}}^0+\mathbf f_{\mathrm{contact}}^0+\mathbf f_b^0.$$

左側與右側的單位均為 N/m²：$`\rho_A^0`$ 是 kg/m²，$`\ddot{\boldsymbol\chi}`$ 是 m/s²，surface divergence 使 N/m 的 $`\mathbf P_s`$ 變成 N/m²。由於 $`\mathbf P_s`$ 是 reference stress resultant，這裡必須使用 reference surface divergence $`\mathrm{Div}_{S_0}`$；若改用目前構形的 divergence，便須整套改用目前構形的 stress resultant 與面積力密度，不能混合兩種寫法。

這個方程必須與初始位置、初始速度、邊界條件及接觸條件一起求解。只有在慣性相對於內力與外力足夠小時，才可採 quasi-static balance 並省略左側加速度；不能只因希望計算較快便省略 inertia。

若量測支持局部 rate-dependent viscous response，可用耗散勢 $`\mathcal R`$ 表示一類 viscous contribution：

$$\mathbf P_s=\frac{\partial W_m}{\partial\mathbf F_s}+\frac{\partial\mathcal R}{\partial\dot{\mathbf F}_s}.$$

此式只適用於可由該耗散勢描述的 rate-dependent model；$`\mathcal R`$ 是單位參考面積、單位時間的耗散勢。它不是所有 knitted-fabric hysteresis 的通用公式。若循環測試顯示 permanent set、stress relaxation、cyclic softening 或歷史依賴，便須引入 internal variables 及其 evolution law。單一 scalar damping 只能耗散動能，不能自動重現這些歷史效應。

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

這只是一個 circumference-based initial estimate，不是局部真實 strain；它忽略軸向伸長、線圈滑移、非圓截面、縫合／褲底幾何及雙軸耦合。正式初始狀態應由參考網格到人體表面的 material correspondence 求出 $`\mathbf F_s`$，再計算 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 及 $`J_s`$。

### 4.2 穿著平衡與邊界條件

穿著後的平衡由材料內力、重力、人體接觸及 garment boundary constraints 共同決定。必須明確指定：

- waistband／上緣的邊界位置、允許滑動方向與約束方式；
- 足部／腳踝端的開口、toe／heel 結構是否建模；
- crotch、gusset 與左右腿之間的連接關係；
- 褲襪相對人體的滑移與摩擦；
- 人腿姿勢變化時，body surface 是固定剛體、變形 soft body，還是由外部 pose 驅動的 kinematic collider。

若模型只處理腿部局部區域，可把上端／下端的裁切邊界設成明確的 Dirichlet 或 traction boundary；但不能將裁切邊界造成的假性應力集中解讀為真實 waistband 或 toe 的材料反應。

在 frictionless、quasi-static 的初始穿著問題中，選定的膜／殼 admissible space 上定義總勢能泛函：

$$\Pi[\boldsymbol\chi]=\int_{S_0}\left(W_m(\mathbf F_s)+W_b\right)\,\mathrm dA_0+E_g[\boldsymbol\chi].$$

$`E_g`$ 是重力位能；須假設各能量項有限且在所選 admissible neighbourhood 內為 Fréchet differentiable。記 $`D\Pi[\boldsymbol\chi]\in V^*`$ 為其導數，則：

$$D\Pi[\boldsymbol\chi](\boldsymbol\eta)=DE_m[\boldsymbol\chi](\boldsymbol\eta)+DE_b[\boldsymbol\chi](\boldsymbol\eta)+DE_g[\boldsymbol\chi](\boldsymbol\eta).$$

純 membrane 模型取 $`DE_b=0`$。無 active unilateral contact 且沒有其他不等式限制時，局部極小解必須滿足對所有 $`\boldsymbol\eta\in V`$ 的 stationary condition：

$$D\Pi[\boldsymbol\chi](\boldsymbol\eta)=0.$$

這是必要的一階條件，不是局部極小的充分條件；局部穩定性還須檢查二階變分或其他適當穩定性條件。

\phi_b`$ 為 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

要使用 Fréchet derivative，取包含所考慮變形的開鄰域 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

U_m\subset X_m`$，並假設能量密度在此處有 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

C^1`$ 延拓；例如其成長可滿足 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

|W_m(\mathbf F)|\leq C(1+|\mathbf F|^q)`$ 及 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

|D_{\mathbf F}W_m(\mathbf F)|\leq C(1+|\mathbf F|^{q-1})`$。這使積分泛函在 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

U_m`$ 上可定義 Fréchet derivative。實際 admissible set # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

\mathcal A_m`$ 仍須另外施加 trace、非退化及接觸條件；不能把這些限制集合誤當成整個 Banach space 的開集。對 $`\boldsymbol\chi\in\mathcal A_m`$，Fréchet derivative $`DE_m[\boldsymbol\chi]`$ 是作用於 $`V_m`$ 的有界線性泛函；其方向導數為：

$$DE_m[\boldsymbol\chi](\boldsymbol\eta)=\lim_{h\to0}\frac{E_m[\boldsymbol\chi+h\boldsymbol\eta]-E_m[\boldsymbol\chi]}{h}.$$

此處 $`h`$ 為實數，且 $`\boldsymbol\eta\in V_m`$；對固定的 admissible $`\boldsymbol\chi`$，$`h`$ 取足夠小且使該變分路徑仍位於 immersion 與能量定義域內。下文的 $`\delta E_m`$ 只作為這個 Fréchet derivative 的簡寫，不另代表一個未定義的運算。

由 $`W_m`$ 對面內 deformation gradient 作變分，可得 reference-configuration 的 surface first Piola stress resultant：

$$\mathbf P_s=\frac{\partial W_m}{\partial\mathbf F_s}.$$

它把參考切向量映射成目前方向的膜內力合力，單位為 N/m。由於 $`W_m`$ 實際以 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 表示，對 $`\mathbf F_s`$ 的導數必須經由第 2 節的運動學變數依 chain rule 計算。

由 $`\mathbf F_s(\boldsymbol\chi)`$ 對 $`\boldsymbol\chi`$ 的線性依賴，任一 $`\boldsymbol\eta\in V_m`$ 的變分滿足 $`D\mathbf F_s[\boldsymbol\chi](\boldsymbol\eta)=\nabla_{S_0}\boldsymbol\eta`$。因此 chain rule 給出膜能量泛函的 Fréchet derivative：

$$DE_m[\boldsymbol\chi](\boldsymbol\eta)=\int_{S_0}\mathbf P_s:\nabla_{S_0}\boldsymbol\eta\,\mathrm dA_0.$$

其中 $`:`$ 表示切平面分量的內積收縮，$`\mathbf P_s=D_{\mathbf F_s}W_m`$。此式是弱式的一階變分，並非單點能量密度本身的變分。若進一步有 $`\mathbf P_s\in H(\mathrm{Div}_{S_0};S_0)`$，即可使用 surface integration by parts：

$$\int_{S_0}\mathbf P_s:\nabla_{S_0}\boldsymbol\eta\,\mathrm dA_0=-\int_{S_0}\mathrm{Div}_{S_0}\mathbf P_s\cdot\boldsymbol\eta\,\mathrm dA_0+\langle\mathbf P_s\boldsymbol\nu_0,\mathrm{Tr}\boldsymbol\eta\rangle_{\partial S_0}.$$

$`H(\mathrm{Div}_{S_0};S_0)`$ 表示 $`\mathbf P_s`$ 與其 surface divergence 均為平方可積的場；$`\boldsymbol\nu_0`$ 是參考曲面的外 conormal，邊界 pairing 是適當 trace space 間的對偶配對。對 $`\Gamma_D`$ 上的虛位移，trace 為零，該部分邊界項消失；未指定位移的邊界則由自然 traction condition 決定。若場足夠光滑，上式退化為通常的邊界線積分。故強式內力密度為 $`\mathrm{Div}_{S_0}\mathbf P_s`$；若 $`\mathbf P_s`$ 不具上述 divergence regularity，仍可保留前一個弱式，不能逕自宣稱已得到逐點成立的強式。$`\mathbf P_s`$ 是 reference stress resultant，不能未經構形轉換便當作目前表面每單位長度上的張力。

目前構形的 membrane stress resultant 記為 $`\mathbf N_s`$。兩者的面積轉換關係為：

$$\mathbf N_s=\frac{1}{J_s}\mathbf P_s\mathbf F_s^{T}.$$

$`\mathbf N_s`$ 是目前切平面內每單位目前邊長的力合力，單位仍為 N/m；它也不是三維 Cauchy stress（Pa）。後續曲率壓力式使用的是目前構形的 $`\mathbf N_s`$，不是直接把 $`\mathbf P_s`$ 的分量代入。

令 $`\rho_A^0`$ 為單位參考面積質量，$`\mathbf f_g^0`$ 為重力、$`\mathbf f_{\mathrm{ext}}^0`$ 為其他外力、$`\mathbf f_{\mathrm{contact}}^0`$ 為接觸力，以上外力皆以每單位參考面積表示。

若某項接觸力先以目前面積上的 traction $`\mathbf t_c`$ 表示，則換成此處的 reference-area density 時須乘上面積倍率：$`\mathbf f_{\mathrm{contact}}^0=J_s\mathbf t_c`$。因此不能把目前面積上的壓力數值直接當作每單位參考面積的力密度。純 membrane 模型不含 $`E_b`$。若採 shell，先將 bending energy 定義為 $`C^1`$ 泛函 $`E_b:\mathcal A_b\subset H^2(S_0;\mathbb R^3)\to\mathbb R`$；其一階變分 $`DE_b[\boldsymbol\chi](\boldsymbol\eta)`$ 先以弱式理解。只有在解與曲率能量密度具有足夠的額外 regularity、可合法再次分部積分時，才能把它寫成面力密度加上高階邊界項。若該表示成立，定義 $`\mathbf f_b^0`$ 的符號為：

$$DE_b[\boldsymbol\chi](\boldsymbol\eta)=-\int_{S_0}\mathbf f_b^0\cdot\boldsymbol\eta\,\mathrm dA_0+\text{boundary terms}.$$

若 $`\mathbf f_b^0`$ 尚不能表示成普通可積函數，則 $`DE_b`$ 應保留為對偶空間中的弱作用量，不可先假設存在 pointwise bending force density。相應的高階自然邊界條件仍須由所選 shell model 指定。當上述面力密度存在時，參考構形上的強式動量平衡為：

$$\rho_A^0\ddot{\boldsymbol\chi}=\mathrm{Div}_{S_0}\mathbf P_s+\mathbf f_g^0+\mathbf f_{\mathrm{ext}}^0+\mathbf f_{\mathrm{contact}}^0+\mathbf f_b^0.$$

左側與右側的單位均為 N/m²：$`\rho_A^0`$ 是 kg/m²，$`\ddot{\boldsymbol\chi}`$ 是 m/s²，surface divergence 使 N/m 的 $`\mathbf P_s`$ 變成 N/m²。由於 $`\mathbf P_s`$ 是 reference stress resultant，這裡必須使用 reference surface divergence $`\mathrm{Div}_{S_0}`$；若改用目前構形的 divergence，便須整套改用目前構形的 stress resultant 與面積力密度，不能混合兩種寫法。

這個方程必須與初始位置、初始速度、邊界條件及接觸條件一起求解。只有在慣性相對於內力與外力足夠小時，才可採 quasi-static balance 並省略左側加速度；不能只因希望計算較快便省略 inertia。

若量測支持局部 rate-dependent viscous response，可用耗散勢 $`\mathcal R`$ 表示一類 viscous contribution：

$$\mathbf P_s=\frac{\partial W_m}{\partial\mathbf F_s}+\frac{\partial\mathcal R}{\partial\dot{\mathbf F}_s}.$$

此式只適用於可由該耗散勢描述的 rate-dependent model；$`\mathcal R`$ 是單位參考面積、單位時間的耗散勢。它不是所有 knitted-fabric hysteresis 的通用公式。若循環測試顯示 permanent set、stress relaxation、cyclic softening 或歷史依賴，便須引入 internal variables 及其 evolution law。單一 scalar damping 只能耗散動能，不能自動重現這些歷史效應。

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

這只是一個 circumference-based initial estimate，不是局部真實 strain；它忽略軸向伸長、線圈滑移、非圓截面、縫合／褲底幾何及雙軸耦合。正式初始狀態應由參考網格到人體表面的 material correspondence 求出 $`\mathbf F_s`$，再計算 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 及 $`J_s`$。

### 4.2 穿著平衡與邊界條件

穿著後的平衡由材料內力、重力、人體接觸及 garment boundary constraints 共同決定。必須明確指定：

- waistband／上緣的邊界位置、允許滑動方向與約束方式；
- 足部／腳踝端的開口、toe／heel 結構是否建模；
- crotch、gusset 與左右腿之間的連接關係；
- 褲襪相對人體的滑移與摩擦；
- 人腿姿勢變化時，body surface 是固定剛體、變形 soft body，還是由外部 pose 驅動的 kinematic collider。

若模型只處理腿部局部區域，可把上端／下端的裁切邊界設成明確的 Dirichlet 或 traction boundary；但不能將裁切邊界造成的假性應力集中解讀為真實 waistband 或 toe 的材料反應。

在 frictionless、quasi-static 的初始穿著問題中，選定的膜／殼 admissible space 上定義總勢能泛函：

$$\Pi[\boldsymbol\chi]=\int_{S_0}\left(W_m(\mathbf F_s)+W_b\right)\,\mathrm dA_0+E_g[\boldsymbol\chi].$$

$`E_g`$ 是重力位能；須假設各能量項有限且在所選 admissible neighbourhood 內為 Fréchet differentiable。記 $`D\Pi[\boldsymbol\chi]\in V^*`$ 為其導數，則：

$$D\Pi[\boldsymbol\chi](\boldsymbol\eta)=DE_m[\boldsymbol\chi](\boldsymbol\eta)+DE_b[\boldsymbol\chi](\boldsymbol\eta)+DE_g[\boldsymbol\chi](\boldsymbol\eta).$$

純 membrane 模型取 $`DE_b=0`$。無 active unilateral contact 且沒有其他不等式限制時，局部極小解必須滿足對所有 $`\boldsymbol\eta\in V`$ 的 stationary condition：

$$D\Pi[\boldsymbol\chi](\boldsymbol\eta)=0.$$

這是必要的一階條件，不是局部極小的充分條件；局部穩定性還須檢查二階變分或其他適當穩定性條件。

C^1`$，則 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

要使用 Fréchet derivative，取包含所考慮變形的開鄰域 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

U_m\subset X_m`$，並假設能量密度在此處有 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

C^1`$ 延拓；例如其成長可滿足 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

|W_m(\mathbf F)|\leq C(1+|\mathbf F|^q)`$ 及 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

|D_{\mathbf F}W_m(\mathbf F)|\leq C(1+|\mathbf F|^{q-1})`$。這使積分泛函在 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

U_m`$ 上可定義 Fréchet derivative。實際 admissible set # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

\mathcal A_m`$ 仍須另外施加 trace、非退化及接觸條件；不能把這些限制集合誤當成整個 Banach space 的開集。對 $`\boldsymbol\chi\in\mathcal A_m`$，Fréchet derivative $`DE_m[\boldsymbol\chi]`$ 是作用於 $`V_m`$ 的有界線性泛函；其方向導數為：

$$DE_m[\boldsymbol\chi](\boldsymbol\eta)=\lim_{h\to0}\frac{E_m[\boldsymbol\chi+h\boldsymbol\eta]-E_m[\boldsymbol\chi]}{h}.$$

此處 $`h`$ 為實數，且 $`\boldsymbol\eta\in V_m`$；對固定的 admissible $`\boldsymbol\chi`$，$`h`$ 取足夠小且使該變分路徑仍位於 immersion 與能量定義域內。下文的 $`\delta E_m`$ 只作為這個 Fréchet derivative 的簡寫，不另代表一個未定義的運算。

由 $`W_m`$ 對面內 deformation gradient 作變分，可得 reference-configuration 的 surface first Piola stress resultant：

$$\mathbf P_s=\frac{\partial W_m}{\partial\mathbf F_s}.$$

它把參考切向量映射成目前方向的膜內力合力，單位為 N/m。由於 $`W_m`$ 實際以 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 表示，對 $`\mathbf F_s`$ 的導數必須經由第 2 節的運動學變數依 chain rule 計算。

由 $`\mathbf F_s(\boldsymbol\chi)`$ 對 $`\boldsymbol\chi`$ 的線性依賴，任一 $`\boldsymbol\eta\in V_m`$ 的變分滿足 $`D\mathbf F_s[\boldsymbol\chi](\boldsymbol\eta)=\nabla_{S_0}\boldsymbol\eta`$。因此 chain rule 給出膜能量泛函的 Fréchet derivative：

$$DE_m[\boldsymbol\chi](\boldsymbol\eta)=\int_{S_0}\mathbf P_s:\nabla_{S_0}\boldsymbol\eta\,\mathrm dA_0.$$

其中 $`:`$ 表示切平面分量的內積收縮，$`\mathbf P_s=D_{\mathbf F_s}W_m`$。此式是弱式的一階變分，並非單點能量密度本身的變分。若進一步有 $`\mathbf P_s\in H(\mathrm{Div}_{S_0};S_0)`$，即可使用 surface integration by parts：

$$\int_{S_0}\mathbf P_s:\nabla_{S_0}\boldsymbol\eta\,\mathrm dA_0=-\int_{S_0}\mathrm{Div}_{S_0}\mathbf P_s\cdot\boldsymbol\eta\,\mathrm dA_0+\langle\mathbf P_s\boldsymbol\nu_0,\mathrm{Tr}\boldsymbol\eta\rangle_{\partial S_0}.$$

$`H(\mathrm{Div}_{S_0};S_0)`$ 表示 $`\mathbf P_s`$ 與其 surface divergence 均為平方可積的場；$`\boldsymbol\nu_0`$ 是參考曲面的外 conormal，邊界 pairing 是適當 trace space 間的對偶配對。對 $`\Gamma_D`$ 上的虛位移，trace 為零，該部分邊界項消失；未指定位移的邊界則由自然 traction condition 決定。若場足夠光滑，上式退化為通常的邊界線積分。故強式內力密度為 $`\mathrm{Div}_{S_0}\mathbf P_s`$；若 $`\mathbf P_s`$ 不具上述 divergence regularity，仍可保留前一個弱式，不能逕自宣稱已得到逐點成立的強式。$`\mathbf P_s`$ 是 reference stress resultant，不能未經構形轉換便當作目前表面每單位長度上的張力。

目前構形的 membrane stress resultant 記為 $`\mathbf N_s`$。兩者的面積轉換關係為：

$$\mathbf N_s=\frac{1}{J_s}\mathbf P_s\mathbf F_s^{T}.$$

$`\mathbf N_s`$ 是目前切平面內每單位目前邊長的力合力，單位仍為 N/m；它也不是三維 Cauchy stress（Pa）。後續曲率壓力式使用的是目前構形的 $`\mathbf N_s`$，不是直接把 $`\mathbf P_s`$ 的分量代入。

令 $`\rho_A^0`$ 為單位參考面積質量，$`\mathbf f_g^0`$ 為重力、$`\mathbf f_{\mathrm{ext}}^0`$ 為其他外力、$`\mathbf f_{\mathrm{contact}}^0`$ 為接觸力，以上外力皆以每單位參考面積表示。

若某項接觸力先以目前面積上的 traction $`\mathbf t_c`$ 表示，則換成此處的 reference-area density 時須乘上面積倍率：$`\mathbf f_{\mathrm{contact}}^0=J_s\mathbf t_c`$。因此不能把目前面積上的壓力數值直接當作每單位參考面積的力密度。純 membrane 模型不含 $`E_b`$。若採 shell，先將 bending energy 定義為 $`C^1`$ 泛函 $`E_b:\mathcal A_b\subset H^2(S_0;\mathbb R^3)\to\mathbb R`$；其一階變分 $`DE_b[\boldsymbol\chi](\boldsymbol\eta)`$ 先以弱式理解。只有在解與曲率能量密度具有足夠的額外 regularity、可合法再次分部積分時，才能把它寫成面力密度加上高階邊界項。若該表示成立，定義 $`\mathbf f_b^0`$ 的符號為：

$$DE_b[\boldsymbol\chi](\boldsymbol\eta)=-\int_{S_0}\mathbf f_b^0\cdot\boldsymbol\eta\,\mathrm dA_0+\text{boundary terms}.$$

若 $`\mathbf f_b^0`$ 尚不能表示成普通可積函數，則 $`DE_b`$ 應保留為對偶空間中的弱作用量，不可先假設存在 pointwise bending force density。相應的高階自然邊界條件仍須由所選 shell model 指定。當上述面力密度存在時，參考構形上的強式動量平衡為：

$$\rho_A^0\ddot{\boldsymbol\chi}=\mathrm{Div}_{S_0}\mathbf P_s+\mathbf f_g^0+\mathbf f_{\mathrm{ext}}^0+\mathbf f_{\mathrm{contact}}^0+\mathbf f_b^0.$$

左側與右側的單位均為 N/m²：$`\rho_A^0`$ 是 kg/m²，$`\ddot{\boldsymbol\chi}`$ 是 m/s²，surface divergence 使 N/m 的 $`\mathbf P_s`$ 變成 N/m²。由於 $`\mathbf P_s`$ 是 reference stress resultant，這裡必須使用 reference surface divergence $`\mathrm{Div}_{S_0}`$；若改用目前構形的 divergence，便須整套改用目前構形的 stress resultant 與面積力密度，不能混合兩種寫法。

這個方程必須與初始位置、初始速度、邊界條件及接觸條件一起求解。只有在慣性相對於內力與外力足夠小時，才可採 quasi-static balance 並省略左側加速度；不能只因希望計算較快便省略 inertia。

若量測支持局部 rate-dependent viscous response，可用耗散勢 $`\mathcal R`$ 表示一類 viscous contribution：

$$\mathbf P_s=\frac{\partial W_m}{\partial\mathbf F_s}+\frac{\partial\mathcal R}{\partial\dot{\mathbf F}_s}.$$

此式只適用於可由該耗散勢描述的 rate-dependent model；$`\mathcal R`$ 是單位參考面積、單位時間的耗散勢。它不是所有 knitted-fabric hysteresis 的通用公式。若循環測試顯示 permanent set、stress relaxation、cyclic softening 或歷史依賴，便須引入 internal variables 及其 evolution law。單一 scalar damping 只能耗散動能，不能自動重現這些歷史效應。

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

這只是一個 circumference-based initial estimate，不是局部真實 strain；它忽略軸向伸長、線圈滑移、非圓截面、縫合／褲底幾何及雙軸耦合。正式初始狀態應由參考網格到人體表面的 material correspondence 求出 $`\mathbf F_s`$，再計算 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 及 $`J_s`$。

### 4.2 穿著平衡與邊界條件

穿著後的平衡由材料內力、重力、人體接觸及 garment boundary constraints 共同決定。必須明確指定：

- waistband／上緣的邊界位置、允許滑動方向與約束方式；
- 足部／腳踝端的開口、toe／heel 結構是否建模；
- crotch、gusset 與左右腿之間的連接關係；
- 褲襪相對人體的滑移與摩擦；
- 人腿姿勢變化時，body surface 是固定剛體、變形 soft body，還是由外部 pose 驅動的 kinematic collider。

若模型只處理腿部局部區域，可把上端／下端的裁切邊界設成明確的 Dirichlet 或 traction boundary；但不能將裁切邊界造成的假性應力集中解讀為真實 waistband 或 toe 的材料反應。

在 frictionless、quasi-static 的初始穿著問題中，選定的膜／殼 admissible space 上定義總勢能泛函：

$$\Pi[\boldsymbol\chi]=\int_{S_0}\left(W_m(\mathbf F_s)+W_b\right)\,\mathrm dA_0+E_g[\boldsymbol\chi].$$

$`E_g`$ 是重力位能；須假設各能量項有限且在所選 admissible neighbourhood 內為 Fréchet differentiable。記 $`D\Pi[\boldsymbol\chi]\in V^*`$ 為其導數，則：

$$D\Pi[\boldsymbol\chi](\boldsymbol\eta)=DE_m[\boldsymbol\chi](\boldsymbol\eta)+DE_b[\boldsymbol\chi](\boldsymbol\eta)+DE_g[\boldsymbol\chi](\boldsymbol\eta).$$

純 membrane 模型取 $`DE_b=0`$。無 active unilateral contact 且沒有其他不等式限制時，局部極小解必須滿足對所有 $`\boldsymbol\eta\in V`$ 的 stationary condition：

$$D\Pi[\boldsymbol\chi](\boldsymbol\eta)=0.$$

這是必要的一階條件，不是局部極小的充分條件；局部穩定性還須檢查二階變分或其他適當穩定性條件。

DG[\boldsymbol\chi](\boldsymbol\eta)=\nabla\phi_b(\boldsymbol\chi)\cdot\boldsymbol\eta`$。定義 feasible set $`K=\{\boldsymbol\chi\in\mathcal A:G(\boldsymbol\chi)\geq0\text{ on }S_0\}`$。不先假設 multiplier 存在，受約束局部極小解首先須滿足局部 variational inequality（# HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

要使用 Fréchet derivative，取包含所考慮變形的開鄰域 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

U_m\subset X_m`$，並假設能量密度在此處有 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

C^1`$ 延拓；例如其成長可滿足 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

|W_m(\mathbf F)|\leq C(1+|\mathbf F|^q)`$ 及 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

|D_{\mathbf F}W_m(\mathbf F)|\leq C(1+|\mathbf F|^{q-1})`$。這使積分泛函在 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

U_m`$ 上可定義 Fréchet derivative。實際 admissible set # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

\mathcal A_m`$ 仍須另外施加 trace、非退化及接觸條件；不能把這些限制集合誤當成整個 Banach space 的開集。對 $`\boldsymbol\chi\in\mathcal A_m`$，Fréchet derivative $`DE_m[\boldsymbol\chi]`$ 是作用於 $`V_m`$ 的有界線性泛函；其方向導數為：

$$DE_m[\boldsymbol\chi](\boldsymbol\eta)=\lim_{h\to0}\frac{E_m[\boldsymbol\chi+h\boldsymbol\eta]-E_m[\boldsymbol\chi]}{h}.$$

此處 $`h`$ 為實數，且 $`\boldsymbol\eta\in V_m`$；對固定的 admissible $`\boldsymbol\chi`$，$`h`$ 取足夠小且使該變分路徑仍位於 immersion 與能量定義域內。下文的 $`\delta E_m`$ 只作為這個 Fréchet derivative 的簡寫，不另代表一個未定義的運算。

由 $`W_m`$ 對面內 deformation gradient 作變分，可得 reference-configuration 的 surface first Piola stress resultant：

$$\mathbf P_s=\frac{\partial W_m}{\partial\mathbf F_s}.$$

它把參考切向量映射成目前方向的膜內力合力，單位為 N/m。由於 $`W_m`$ 實際以 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 表示，對 $`\mathbf F_s`$ 的導數必須經由第 2 節的運動學變數依 chain rule 計算。

由 $`\mathbf F_s(\boldsymbol\chi)`$ 對 $`\boldsymbol\chi`$ 的線性依賴，任一 $`\boldsymbol\eta\in V_m`$ 的變分滿足 $`D\mathbf F_s[\boldsymbol\chi](\boldsymbol\eta)=\nabla_{S_0}\boldsymbol\eta`$。因此 chain rule 給出膜能量泛函的 Fréchet derivative：

$$DE_m[\boldsymbol\chi](\boldsymbol\eta)=\int_{S_0}\mathbf P_s:\nabla_{S_0}\boldsymbol\eta\,\mathrm dA_0.$$

其中 $`:`$ 表示切平面分量的內積收縮，$`\mathbf P_s=D_{\mathbf F_s}W_m`$。此式是弱式的一階變分，並非單點能量密度本身的變分。若進一步有 $`\mathbf P_s\in H(\mathrm{Div}_{S_0};S_0)`$，即可使用 surface integration by parts：

$$\int_{S_0}\mathbf P_s:\nabla_{S_0}\boldsymbol\eta\,\mathrm dA_0=-\int_{S_0}\mathrm{Div}_{S_0}\mathbf P_s\cdot\boldsymbol\eta\,\mathrm dA_0+\langle\mathbf P_s\boldsymbol\nu_0,\mathrm{Tr}\boldsymbol\eta\rangle_{\partial S_0}.$$

$`H(\mathrm{Div}_{S_0};S_0)`$ 表示 $`\mathbf P_s`$ 與其 surface divergence 均為平方可積的場；$`\boldsymbol\nu_0`$ 是參考曲面的外 conormal，邊界 pairing 是適當 trace space 間的對偶配對。對 $`\Gamma_D`$ 上的虛位移，trace 為零，該部分邊界項消失；未指定位移的邊界則由自然 traction condition 決定。若場足夠光滑，上式退化為通常的邊界線積分。故強式內力密度為 $`\mathrm{Div}_{S_0}\mathbf P_s`$；若 $`\mathbf P_s`$ 不具上述 divergence regularity，仍可保留前一個弱式，不能逕自宣稱已得到逐點成立的強式。$`\mathbf P_s`$ 是 reference stress resultant，不能未經構形轉換便當作目前表面每單位長度上的張力。

目前構形的 membrane stress resultant 記為 $`\mathbf N_s`$。兩者的面積轉換關係為：

$$\mathbf N_s=\frac{1}{J_s}\mathbf P_s\mathbf F_s^{T}.$$

$`\mathbf N_s`$ 是目前切平面內每單位目前邊長的力合力，單位仍為 N/m；它也不是三維 Cauchy stress（Pa）。後續曲率壓力式使用的是目前構形的 $`\mathbf N_s`$，不是直接把 $`\mathbf P_s`$ 的分量代入。

令 $`\rho_A^0`$ 為單位參考面積質量，$`\mathbf f_g^0`$ 為重力、$`\mathbf f_{\mathrm{ext}}^0`$ 為其他外力、$`\mathbf f_{\mathrm{contact}}^0`$ 為接觸力，以上外力皆以每單位參考面積表示。

若某項接觸力先以目前面積上的 traction $`\mathbf t_c`$ 表示，則換成此處的 reference-area density 時須乘上面積倍率：$`\mathbf f_{\mathrm{contact}}^0=J_s\mathbf t_c`$。因此不能把目前面積上的壓力數值直接當作每單位參考面積的力密度。純 membrane 模型不含 $`E_b`$。若採 shell，先將 bending energy 定義為 $`C^1`$ 泛函 $`E_b:\mathcal A_b\subset H^2(S_0;\mathbb R^3)\to\mathbb R`$；其一階變分 $`DE_b[\boldsymbol\chi](\boldsymbol\eta)`$ 先以弱式理解。只有在解與曲率能量密度具有足夠的額外 regularity、可合法再次分部積分時，才能把它寫成面力密度加上高階邊界項。若該表示成立，定義 $`\mathbf f_b^0`$ 的符號為：

$$DE_b[\boldsymbol\chi](\boldsymbol\eta)=-\int_{S_0}\mathbf f_b^0\cdot\boldsymbol\eta\,\mathrm dA_0+\text{boundary terms}.$$

若 $`\mathbf f_b^0`$ 尚不能表示成普通可積函數，則 $`DE_b`$ 應保留為對偶空間中的弱作用量，不可先假設存在 pointwise bending force density。相應的高階自然邊界條件仍須由所選 shell model 指定。當上述面力密度存在時，參考構形上的強式動量平衡為：

$$\rho_A^0\ddot{\boldsymbol\chi}=\mathrm{Div}_{S_0}\mathbf P_s+\mathbf f_g^0+\mathbf f_{\mathrm{ext}}^0+\mathbf f_{\mathrm{contact}}^0+\mathbf f_b^0.$$

左側與右側的單位均為 N/m²：$`\rho_A^0`$ 是 kg/m²，$`\ddot{\boldsymbol\chi}`$ 是 m/s²，surface divergence 使 N/m 的 $`\mathbf P_s`$ 變成 N/m²。由於 $`\mathbf P_s`$ 是 reference stress resultant，這裡必須使用 reference surface divergence $`\mathrm{Div}_{S_0}`$；若改用目前構形的 divergence，便須整套改用目前構形的 stress resultant 與面積力密度，不能混合兩種寫法。

這個方程必須與初始位置、初始速度、邊界條件及接觸條件一起求解。只有在慣性相對於內力與外力足夠小時，才可採 quasi-static balance 並省略左側加速度；不能只因希望計算較快便省略 inertia。

若量測支持局部 rate-dependent viscous response，可用耗散勢 $`\mathcal R`$ 表示一類 viscous contribution：

$$\mathbf P_s=\frac{\partial W_m}{\partial\mathbf F_s}+\frac{\partial\mathcal R}{\partial\dot{\mathbf F}_s}.$$

此式只適用於可由該耗散勢描述的 rate-dependent model；$`\mathcal R`$ 是單位參考面積、單位時間的耗散勢。它不是所有 knitted-fabric hysteresis 的通用公式。若循環測試顯示 permanent set、stress relaxation、cyclic softening 或歷史依賴，便須引入 internal variables 及其 evolution law。單一 scalar damping 只能耗散動能，不能自動重現這些歷史效應。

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

這只是一個 circumference-based initial estimate，不是局部真實 strain；它忽略軸向伸長、線圈滑移、非圓截面、縫合／褲底幾何及雙軸耦合。正式初始狀態應由參考網格到人體表面的 material correspondence 求出 $`\mathbf F_s`$，再計算 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 及 $`J_s`$。

### 4.2 穿著平衡與邊界條件

穿著後的平衡由材料內力、重力、人體接觸及 garment boundary constraints 共同決定。必須明確指定：

- waistband／上緣的邊界位置、允許滑動方向與約束方式；
- 足部／腳踝端的開口、toe／heel 結構是否建模；
- crotch、gusset 與左右腿之間的連接關係；
- 褲襪相對人體的滑移與摩擦；
- 人腿姿勢變化時，body surface 是固定剛體、變形 soft body，還是由外部 pose 驅動的 kinematic collider。

若模型只處理腿部局部區域，可把上端／下端的裁切邊界設成明確的 Dirichlet 或 traction boundary；但不能將裁切邊界造成的假性應力集中解讀為真實 waistband 或 toe 的材料反應。

在 frictionless、quasi-static 的初始穿著問題中，選定的膜／殼 admissible space 上定義總勢能泛函：

$$\Pi[\boldsymbol\chi]=\int_{S_0}\left(W_m(\mathbf F_s)+W_b\right)\,\mathrm dA_0+E_g[\boldsymbol\chi].$$

$`E_g`$ 是重力位能；須假設各能量項有限且在所選 admissible neighbourhood 內為 Fréchet differentiable。記 $`D\Pi[\boldsymbol\chi]\in V^*`$ 為其導數，則：

$$D\Pi[\boldsymbol\chi](\boldsymbol\eta)=DE_m[\boldsymbol\chi](\boldsymbol\eta)+DE_b[\boldsymbol\chi](\boldsymbol\eta)+DE_g[\boldsymbol\chi](\boldsymbol\eta).$$

純 membrane 模型取 $`DE_b=0`$。無 active unilateral contact 且沒有其他不等式限制時，局部極小解必須滿足對所有 $`\boldsymbol\eta\in V`$ 的 stationary condition：

$$D\Pi[\boldsymbol\chi](\boldsymbol\eta)=0.$$

這是必要的一階條件，不是局部極小的充分條件；局部穩定性還須檢查二階變分或其他適當穩定性條件。

有 body non-penetration 時，令 $`G(\boldsymbol\chi)`$ 為第 5.1 節定義的 gap field，並定義 feasible set $`K=\{\boldsymbol\chi\in\mathcal A:G(\boldsymbol\chi)\geq0\text{ on }S_0\}`$。不先假設 multiplier 存在，\boldsymbol\zeta`$ 取自 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

要使用 Fréchet derivative，取包含所考慮變形的開鄰域 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

U_m\subset X_m`$，並假設能量密度在此處有 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

C^1`$ 延拓；例如其成長可滿足 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

|W_m(\mathbf F)|\leq C(1+|\mathbf F|^q)`$ 及 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

|D_{\mathbf F}W_m(\mathbf F)|\leq C(1+|\mathbf F|^{q-1})`$。這使積分泛函在 # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

U_m`$ 上可定義 Fréchet derivative。實際 admissible set # HOSIERY_PHY_MECH_MODEL — 褲襪連續介質力學與幾何模型

> **範圍提醒：本文件只討論褲襪的材料力學、穿著變形、接觸、碰撞及幾何近似，不包含纖維／紗線的光學散射、光譜 BSDF／BTDF、顏色或 shader 光照模型。** 光學部分獨立記錄於 [HOSIERY_PHY_OPTICS_MODEL.md](HOSIERY_PHY_OPTICS_MODEL.md)。

- 狀態：研究模型與實作檢視方案；不是已校準的材料規格，也不是已實作的 continuum solver。
- 程式檢視基準：[`main/silk.html`](../silk.html)，檢查時 blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 模型目標：以可量測的針織結構與材料力學參數，描述褲襪由鬆弛狀態穿到人體腿部後的雙軸伸長、應力、接觸壓力與局部拖曳；再以較低成本的 shell、collision proxy 與 render mesh 近似供即時模擬及渲染使用。

## 1. 模型邊界與先行結論

褲襪不是均質橡膠薄膜。其巨觀伸長來自紗線本身的伸長、線圈旋轉／展開、線圈間滑移、紗線接觸與摩擦，以及可能存在的 elastane 覆紗結構。當求解尺度明顯大於 stitch pitch，且仍小於腿部輪廓及主要皺褶的變化尺度時，才適合把針織物 homogenize 成具有方向性的薄膜／薄殼；若單個 loop 的旋轉、接觸或滑移主導局部反應，便須回到 meso-scale loop／yarn 模型，不能靠調整宏觀 stiffness 取代。

建議採分層模型：

1. **材料層：**以 wale／course 為材料方向，建立非線性、正交異向性、可選速率依賴的 membrane constitutive model。
2. **穿著層：**以人體表面幾何、鬆弛褲襪的參考幾何及穿著邊界條件，求出初始雙軸 pre-strain 與接觸平衡。
3. **接觸層：**處理 hosiery–body、hosiery–hosiery 及必要的 hosiery–other garment contact，分開 normal contact 與 tangential friction。
4. **離散層：**使用低解析度 shell／surface mesh 做力學，另以更高解析度 render mesh 插值；collision proxy 不必與 render mesh 共用解析度。
5. **視覺層：**輸出 deformation gradient、wale/course stretch、surface normal 及可識別的接觸量給 renderer；光學效果由另一份模型處理。

**重要限制：**目前沒有本專案目標黑色褲襪的完整 yarn composition、stitch geometry、雙軸 cyclic tensile data、厚度及穿著壓力資料。因此以下是可校準的模型架構，不提供未量測的 Young's modulus、Poisson ratio、friction coefficient、bending stiffness 或壓力值。

## 2. 參考構形、變形映射與面內應變

令鬆弛狀態的褲襪中面為參考曲面 $`S_0`$，材料座標為 $`\boldsymbol\xi=(\xi_w,\xi_c)`$，其中 $`\xi_w`$ 沿 wale，$`\xi_c`$ 沿 course。時間 $`t`$ 的位置映射為 $`\boldsymbol\chi(\boldsymbol\xi,t)`$，因此目前曲面為 $`S_t`$。

在參考切平面選取沿 wale／course 的切向量 $`\mathbf t_w`$、$`\mathbf t_c`$。表面 deformation gradient $`\mathbf F_s`$ 是從參考切平面到目前切平面的線性映射；變形後的材料切向量為：

$$\mathbf a_w=\mathbf F_s\mathbf t_w,\qquad\mathbf a_c=\mathbf F_s\mathbf t_c.$$

這是二維 surface kinematics：$`\mathbf F_s`$ 只描述中面切向量如何變形，不是把零厚度布面當成三維實體後直接套用的 bulk deformation gradient。

兩個材料方向的伸長比由「變形後切向量長度／參考切向量長度」得到：

$$\lambda_w=\frac{|\mathbf a_w|}{|\mathbf t_w|},\qquad\lambda_c=\frac{|\mathbf a_c|}{|\mathbf t_c|}.$$

為描述面內 shear，令 $`\theta_0`$ 為參考 wale 與 course 的有向夾角，$`\theta`$ 為變形後兩切向量在目前切平面中的有向夾角；兩者使用同一個面法線及正向慣例。定義角度剪切量：

$$\gamma=\theta-\theta_0.$$

因此鬆弛參考構形的 $`\gamma=0`$；$`\gamma`$ 是角度變化（以弧度表示），不是夾角 cosine。若只取無向夾角，會失去剪切方向資訊；對非正交的初始針織方向，也不能把 $`\theta_0`$ 默認為直角。

局部面積倍率由兩個材料方向張成的面積比得到：

$$J_s=\frac{|\mathbf a_w\times\mathbf a_c|}{|\mathbf t_w\times\mathbf t_c|}.$$

$`J_s`$ 是中面面積變化，不是 pore fraction，也不是材料厚度的直接量測。只有在另外假設材料不可壓縮、厚度均勻且沒有紗線重排／孔隙變化時，才可能由體積條件估算厚度變化；針織物具有大量孔隙與 yarn rearrangement，不能默認採用該假設。若 $`J_s`$ 接近零，或變形後材料方向退化，該處的連續膜描述已失去有效性，不能繼續把結果當成正常 fabric strain。

對小變形，Green–Lagrange surface strain 的兩個材料方向分量為：

$$E_w=\frac{\lambda_w^2-1}{2},\qquad E_c=\frac{\lambda_c^2-1}{2}.$$

這兩項只描述方向伸長；角度剪切仍由 $`\gamma`$ 描述。大變形時應保留有限伸長比或適當的有限應變度量，不可把小應變線性式外推到褲襪的大幅伸長區域。

## 3. 針織物的有效材料本構

### 3.1 正交異向性與非線性

在 stitch pitch 以上的有效尺度，最小可用模型是 wale/course 正交異向性的二維 membrane。以單位參考面積的 membrane strain-energy density $`W_m`$ 表示：

$$W_m=W_w(\lambda_w)+W_c(\lambda_c)+W_s(\gamma)+W_{wc}(\lambda_w,\lambda_c,\gamma).$$

$`W_m`$ 的單位是能量／面積，即 J/m²，等價於 N/m。$`W_w`$、$`W_c`$、$`W_s`$ 分別描述 wale 拉伸、course 拉伸及面內 shear；$`W_{wc}`$ 描述雙軸伸長、紗線接觸與線圈幾何造成的方向耦合。這是本構分解，不是預先指定的材料函數；函數形狀與係數須由目標樣本的 uniaxial、biaxial 及 shear tests 擬合。

若選定的參考構形確為無應力狀態，能量零點可取 $`W_m(1,1,0)=0`$，且該點的一階變分為零。若鬆弛樣本本身有 residual tension 或製程預應變，則不得強迫這個條件成立；應先量測並把初始內力納入參考狀態。

若只在參考狀態附近作局部線性化，可令 $`e_w=\lambda_w-1`$、$`e_c=\lambda_c-1`$，使用二次近似：

$$W_{\mathrm{local}}=\frac12K_we_w^2+\frac12K_ce_c^2+K_{wc}e_we_c+\frac12K_s\gamma^2.$$

$`K_w`$、$`K_c`$、$`K_{wc}`$、$`K_s`$ 是該狀態附近的 tangent stiffness，單位均為 N/m。這個近似只在其校準鄰域內有效；若這個簡化二次能量要在參考點附近穩定，至少須有 $`K_w>0`$、$`K_c>0`$、$`K_s>0`$ 及 $`K_wK_c>K_{wc}^2`$。它不能代替全伸長範圍的非線性曲線，也不能在未檢查穩定性前任意指定係數。

薄膜主要承受面內 tension。若某方向出現壓縮，真實針織布通常以 out-of-plane wrinkling、loop rearrangement 或局部屈曲釋放壓縮，而不是像厚實固體一樣均勻承受很大的面內壓縮。因此需採 tension-dominated membrane 加上小而非零的 bending regularization，或採 shell formulation；不可單純把負伸長當成與正伸長同等的材料剛性。

若需表達彎曲，可在 wale/course 與局部主曲率方向近似對齊時，使用獨立的局部 orthotropic bending energy：

$$W_b=\frac12B_w(\Delta\kappa_w)^2+\frac12B_c(\Delta\kappa_c)^2+B_{wc}\Delta\kappa_w\Delta\kappa_c+\frac12B_s(\Delta\kappa_s)^2$$

$`\Delta\kappa_w`$、$`\Delta\kappa_c`$、$`\Delta\kappa_s`$ 分別是相對參考構形的兩個方向曲率與扭曲曲率變化；$`B_w`$、$`B_c`$、$`B_{wc}`$、$`B_s`$ 的單位為 N·m，使 $`W_b`$ 的單位同樣是 N/m。這是待量測校準的 shell bending approximation，不是由 denier 推導的常數；若不具備彎曲測試，應標記為 unknown／uncalibrated，而不是任意指定。若材料方向與主曲率方向不對齊，應使用完整曲率能量，而非把方向性彎曲簡化成這個對角近似。

### 3.2 應力合力、動量平衡與耗散

### 3.2.1 變分所需的函數空間與可微性

以下先固定連續模型的數學範圍。假設參考中面 $`S_0`$ 是緊緻、具 Lipschitz 邊界的二維 $`C^2`$ 曲面，面積元素為 $`\mathrm dA_0`$；所有映射均以幾乎處處意義定義。令 $`q>2`$，膜模型的變形空間及齊次虛位移空間為：

$$X_m=W^{1,q}(S_0;\mathbb R^3),\qquad V_m=\{\boldsymbol\eta\in X_m:\mathrm{Tr}\boldsymbol\eta=0\text{ on }\Gamma_D\}.$$

$`\Gamma_D`$ 是施加 Dirichlet garment boundary condition 的邊界部分；若沒有位移型邊界條件，則 $`V_m=X_m`$。因 $`q>2`$ 且 $`S_0`$ 為二維有界 Lipschitz 曲面，$`X_m`$ 的元素具有連續代表，因此可逐點表達 body gap constraint。可容許的變形還須滿足 $`\mathrm{rank}\mathbf F_s=2`$ 幾乎處處、能量有限，以及指定的邊界 trace；這些條件定義膜模型的 admissible set $`\mathcal A_m`$，而非所有 $`X_m`$ 元素都自動是可容許變形。

若包含曲率能量 $`W_b`$，變形需具有二階弱導數；相應地改用 $`X_b=H^2(S_0;\mathbb R^3)`$，並以符合實際 shell 邊界條件的 trace 子空間作為 $`V_b`$。因此 membrane-only 與 shell model 的 admissible spaces 不可混為一談。以下的 $`X`$、$`V`$、$`\mathcal A`$ 分別表示本次選用模型的空間、虛位移空間及 admissible set。

將總膜能量定義為泛函 $`E_m:\mathcal A_m\to\mathbb R`$：

$$E_m[\boldsymbol\chi]=\int_{S_0}W_m(\mathbf F_s(\boldsymbol\chi))\,\mathrm dA_0.$$

\mathcal A_m`$ 仍須另外施加 trace、非退化及接觸條件；不能把這些限制集合誤當成整個 Banach space 的開集。對 $`\boldsymbol\chi\in\mathcal A_m`$，Fréchet derivative $`DE_m[\boldsymbol\chi]`$ 是作用於 $`V_m`$ 的有界線性泛函；其方向導數為：

$$DE_m[\boldsymbol\chi](\boldsymbol\eta)=\lim_{h\to0}\frac{E_m[\boldsymbol\chi+h\boldsymbol\eta]-E_m[\boldsymbol\chi]}{h}.$$

此處 $`h`$ 為實數，且 $`\boldsymbol\eta\in V_m`$；對固定的 admissible $`\boldsymbol\chi`$，$`h`$ 取足夠小且使該變分路徑仍位於 immersion 與能量定義域內。下文的 $`\delta E_m`$ 只作為這個 Fréchet derivative 的簡寫，不另代表一個未定義的運算。

由 $`W_m`$ 對面內 deformation gradient 作變分，可得 reference-configuration 的 surface first Piola stress resultant：

$$\mathbf P_s=\frac{\partial W_m}{\partial\mathbf F_s}.$$

它把參考切向量映射成目前方向的膜內力合力，單位為 N/m。由於 $`W_m`$ 實際以 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 表示，對 $`\mathbf F_s`$ 的導數必須經由第 2 節的運動學變數依 chain rule 計算。

由 $`\mathbf F_s(\boldsymbol\chi)`$ 對 $`\boldsymbol\chi`$ 的線性依賴，任一 $`\boldsymbol\eta\in V_m`$ 的變分滿足 $`D\mathbf F_s[\boldsymbol\chi](\boldsymbol\eta)=\nabla_{S_0}\boldsymbol\eta`$。因此 chain rule 給出膜能量泛函的 Fréchet derivative：

$$DE_m[\boldsymbol\chi](\boldsymbol\eta)=\int_{S_0}\mathbf P_s:\nabla_{S_0}\boldsymbol\eta\,\mathrm dA_0.$$

其中 $`:`$ 表示切平面分量的內積收縮，$`\mathbf P_s=D_{\mathbf F_s}W_m`$。此式是弱式的一階變分，並非單點能量密度本身的變分。若進一步有 $`\mathbf P_s\in H(\mathrm{Div}_{S_0};S_0)`$，即可使用 surface integration by parts：

$$\int_{S_0}\mathbf P_s:\nabla_{S_0}\boldsymbol\eta\,\mathrm dA_0=-\int_{S_0}\mathrm{Div}_{S_0}\mathbf P_s\cdot\boldsymbol\eta\,\mathrm dA_0+\langle\mathbf P_s\boldsymbol\nu_0,\mathrm{Tr}\boldsymbol\eta\rangle_{\partial S_0}.$$

$`H(\mathrm{Div}_{S_0};S_0)`$ 表示 $`\mathbf P_s`$ 與其 surface divergence 均為平方可積的場；$`\boldsymbol\nu_0`$ 是參考曲面的外 conormal，邊界 pairing 是適當 trace space 間的對偶配對。對 $`\Gamma_D`$ 上的虛位移，trace 為零，該部分邊界項消失；未指定位移的邊界則由自然 traction condition 決定。若場足夠光滑，上式退化為通常的邊界線積分。故強式內力密度為 $`\mathrm{Div}_{S_0}\mathbf P_s`$；若 $`\mathbf P_s`$ 不具上述 divergence regularity，仍可保留前一個弱式，不能逕自宣稱已得到逐點成立的強式。$`\mathbf P_s`$ 是 reference stress resultant，不能未經構形轉換便當作目前表面每單位長度上的張力。

目前構形的 membrane stress resultant 記為 $`\mathbf N_s`$。兩者的面積轉換關係為：

$$\mathbf N_s=\frac{1}{J_s}\mathbf P_s\mathbf F_s^{T}.$$

$`\mathbf N_s`$ 是目前切平面內每單位目前邊長的力合力，單位仍為 N/m；它也不是三維 Cauchy stress（Pa）。後續曲率壓力式使用的是目前構形的 $`\mathbf N_s`$，不是直接把 $`\mathbf P_s`$ 的分量代入。

令 $`\rho_A^0`$ 為單位參考面積質量，$`\mathbf f_g^0`$ 為重力、$`\mathbf f_{\mathrm{ext}}^0`$ 為其他外力、$`\mathbf f_{\mathrm{contact}}^0`$ 為接觸力，以上外力皆以每單位參考面積表示。

若某項接觸力先以目前面積上的 traction $`\mathbf t_c`$ 表示，則換成此處的 reference-area density 時須乘上面積倍率：$`\mathbf f_{\mathrm{contact}}^0=J_s\mathbf t_c`$。因此不能把目前面積上的壓力數值直接當作每單位參考面積的力密度。純 membrane 模型不含 $`E_b`$。若採 shell，先將 bending energy 定義為 $`C^1`$ 泛函 $`E_b:\mathcal A_b\subset H^2(S_0;\mathbb R^3)\to\mathbb R`$；其一階變分 $`DE_b[\boldsymbol\chi](\boldsymbol\eta)`$ 先以弱式理解。只有在解與曲率能量密度具有足夠的額外 regularity、可合法再次分部積分時，才能把它寫成面力密度加上高階邊界項。若該表示成立，定義 $`\mathbf f_b^0`$ 的符號為：

$$DE_b[\boldsymbol\chi](\boldsymbol\eta)=-\int_{S_0}\mathbf f_b^0\cdot\boldsymbol\eta\,\mathrm dA_0+\text{boundary terms}.$$

若 $`\mathbf f_b^0`$ 尚不能表示成普通可積函數，則 $`DE_b`$ 應保留為對偶空間中的弱作用量，不可先假設存在 pointwise bending force density。相應的高階自然邊界條件仍須由所選 shell model 指定。當上述面力密度存在時，參考構形上的強式動量平衡為：

$$\rho_A^0\ddot{\boldsymbol\chi}=\mathrm{Div}_{S_0}\mathbf P_s+\mathbf f_g^0+\mathbf f_{\mathrm{ext}}^0+\mathbf f_{\mathrm{contact}}^0+\mathbf f_b^0.$$

左側與右側的單位均為 N/m²：$`\rho_A^0`$ 是 kg/m²，$`\ddot{\boldsymbol\chi}`$ 是 m/s²，surface divergence 使 N/m 的 $`\mathbf P_s`$ 變成 N/m²。由於 $`\mathbf P_s`$ 是 reference stress resultant，這裡必須使用 reference surface divergence $`\mathrm{Div}_{S_0}`$；若改用目前構形的 divergence，便須整套改用目前構形的 stress resultant 與面積力密度，不能混合兩種寫法。

這個方程必須與初始位置、初始速度、邊界條件及接觸條件一起求解。只有在慣性相對於內力與外力足夠小時，才可採 quasi-static balance 並省略左側加速度；不能只因希望計算較快便省略 inertia。

若量測支持局部 rate-dependent viscous response，可用耗散勢 $`\mathcal R`$ 表示一類 viscous contribution：

$$\mathbf P_s=\frac{\partial W_m}{\partial\mathbf F_s}+\frac{\partial\mathcal R}{\partial\dot{\mathbf F}_s}.$$

此式只適用於可由該耗散勢描述的 rate-dependent model；$`\mathcal R`$ 是單位參考面積、單位時間的耗散勢。它不是所有 knitted-fabric hysteresis 的通用公式。若循環測試顯示 permanent set、stress relaxation、cyclic softening 或歷史依賴，便須引入 internal variables 及其 evolution law。單一 scalar damping 只能耗散動能，不能自動重現這些歷史效應。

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

這只是一個 circumference-based initial estimate，不是局部真實 strain；它忽略軸向伸長、線圈滑移、非圓截面、縫合／褲底幾何及雙軸耦合。正式初始狀態應由參考網格到人體表面的 material correspondence 求出 $`\mathbf F_s`$，再計算 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 及 $`J_s`$。

### 4.2 穿著平衡與邊界條件

穿著後的平衡由材料內力、重力、人體接觸及 garment boundary constraints 共同決定。必須明確指定：

- waistband／上緣的邊界位置、允許滑動方向與約束方式；
- 足部／腳踝端的開口、toe／heel 結構是否建模；
- crotch、gusset 與左右腿之間的連接關係；
- 褲襪相對人體的滑移與摩擦；
- 人腿姿勢變化時，body surface 是固定剛體、變形 soft body，還是由外部 pose 驅動的 kinematic collider。

若模型只處理腿部局部區域，可把上端／下端的裁切邊界設成明確的 Dirichlet 或 traction boundary；但不能將裁切邊界造成的假性應力集中解讀為真實 waistband 或 toe 的材料反應。

在 frictionless、quasi-static 的初始穿著問題中，選定的膜／殼 admissible space 上定義總勢能泛函：

$$\Pi[\boldsymbol\chi]=\int_{S_0}\left(W_m(\mathbf F_s)+W_b\right)\,\mathrm dA_0+E_g[\boldsymbol\chi].$$

$`E_g`$ 是重力位能；須假設各能量項有限且在所選 admissible neighbourhood 內為 Fréchet differentiable。記 $`D\Pi[\boldsymbol\chi]\in V^*`$ 為其導數，則：

$$D\Pi[\boldsymbol\chi](\boldsymbol\eta)=DE_m[\boldsymbol\chi](\boldsymbol\eta)+DE_b[\boldsymbol\chi](\boldsymbol\eta)+DE_g[\boldsymbol\chi](\boldsymbol\eta).$$

純 membrane 模型取 $`DE_b=0`$。無 active unilateral contact 且沒有其他不等式限制時，局部極小解必須滿足對所有 $`\boldsymbol\eta\in V`$ 的 stationary condition：

$$D\Pi[\boldsymbol\chi](\boldsymbol\eta)=0.$$

這是必要的一階條件，不是局部極小的充分條件；局部穩定性還須檢查二階變分或其他適當穩定性條件。

有 body non-penetration 時，令 $`G(\boldsymbol\chi)`$ 為第 5.1 節定義的 gap field，並定義 feasible set $`K=\{\boldsymbol\chi\in\mathcal A:G(\boldsymbol\chi)\geq0\text{ on }S_0\}`$。不先假設 multiplier 存在，\boldsymbol\chi`$ 的一個可行鄰域）：

$$D\Pi[\boldsymbol\chi](\boldsymbol\zeta-\boldsymbol\chi)\geq0,\qquad\text{for all }\boldsymbol\zeta\in K.$$

只有在 gap mapping 的 differentiability 與適當 constraint qualification 成立時，才能進一步引入 KKT multiplier。對 $`G`$ 的值域取 $`C(S_0)`$ 時，其連續對偶可由有限 signed Radon measures 表示；非負 multiplier 因而一般先是非負 measure，而不必然有普通壓力函數。若額外 regularity 保證 multiplier 對參考面積絕對連續，才可寫成 $`J_s p\,\mathrm dA_0`$，其中 $`p`$ 是目前面積上的非負 contact pressure。此時 KKT stationarity 與 complementarity 為：

$$D\Pi[\boldsymbol\chi](\boldsymbol\eta)-\int_{S_0}J_s p\,DG[\boldsymbol\chi](\boldsymbol\eta)\,\mathrm dA_0=0,\qquad J_s p\geq0,\quad G\geq0,\quad J_s pG=0.$$

此處 $`DG[\boldsymbol\chi](\boldsymbol\eta)`$ 是 gap mapping 的 Fréchet derivative；$`J_s`$ 是目前／參考面積比，故 $`J_s p`$ 才是參考面積上的 multiplier density。若 multiplier 是 measure，最後三個條件應改以 measure 的非負性及 $`\int_{S_0}G\,\mathrm d\mu_0=0`$ 表達，不應寫成逐點壓力函數。KKT 是在適當 constraint qualification 下的必要條件，並非單由 $`G\geq0`$ 就自動成立。

只有在該解穩定且能量局部極小時，才可稱為局部能量 minimum；非線性模型不應預設全域唯一最小值。若使用非保守摩擦或有載入歷史，則需另外處理 friction state／history，不能只靠這個能量式。

這說明「把每個布料頂點投影到人體表面」只建立幾何貼合，沒有求得內力平衡：它未必同時滿足材料能量、邊界條件及力學接觸反力。穿著 pre-strain 必須由材料 mapping 與平衡共同決定。

### 4.3 接觸壓力與曲率

對貼合人體且忽略局部 bending force 的薄膜，面內 tension 會因曲面方向持續轉動而產生法向合力。先取目前曲面的局部主曲率方向，令目前膜內力合力分量為 $`N_1`$、$`N_2`$，對應有號曲率為 $`\kappa_1`$、$`\kappa_2`$。在接觸法線與該局部曲率法線一致、並以正值表示壓向支撐面的慣例下，法向平衡為：

$$p\approx N_1\kappa_1+N_2\kappa_2.$$

推導只需考慮一個小面片：沿第 1 方向長度為 $`\mathrm ds_1`$ 的兩側邊界，其 tension resultant 方向因曲率改變約 $`\kappa_1\mathrm ds_1`$；因此兩側力的法向差量除以面片面積後，得到每單位面積的法向合力 $`N_1\kappa_1`$。第 2 方向同理得到 $`N_2\kappa_2`$。接觸反力必須平衡這兩項法向合力，所以得到上式。

當 wale/course 方向與局部主曲率方向近似對齊時，可寫成：

$$p\approx N_w\kappa_w+N_c\kappa_c.$$

$`N_w`$、$`N_c`$ 是目前構形的 membrane tension resultant，單位 N/m；$`\kappa_w`$、$`\kappa_c`$ 是相應曲率，單位 1/m；$`p`$ 因此為 Pa。量綱也可由圓柱檢查：只有環向 tension $`N`$、半徑為 $`R`$ 時，得到 $`p=N/R`$；球面兩個方向相同時得到 $`p=2N/R`$。

若材料方向沒有與主曲率方向對齊，或存在顯著面內 shear，便不能直接把 wale/course 兩個標量相加。於目前切平面的任一正交基底中，令 $`N_{ij}`$ 為目前膜內力合力分量、$`b_{ij}`$ 為曲率分量，法向收縮應包含混合項：

$$p\approx N_{11}b_{11}+2N_{12}b_{12}+N_{22}b_{22}.$$

這是膜內力合力與曲率的 contraction；其正負仍取決於法線與曲率的有號慣例。若此式給出拉離支撐面的法向作用，該處不能要求人體提供負接觸壓力，而應依單邊接觸條件解除接觸。

因此，相同布料在不同腿部半徑、伸長及材料方向下會形成不同壓力。不能以單一全域 tension scalar 推斷所有高度的 contact pressure；壓力也不是由幾何半徑單獨決定，還需要當地已平衡的膜內力合力。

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

$`\mathbf t_t`$ 與 $`p`$ 都是力／面積，單位 Pa。若原型只使用單一摩擦係數，等於額外假設 $`\mu_s=\mu_k`$；這是數值簡化，不是所有 hosiery–skin 接觸的必然性質。若 solver 只限制 normal penetration，卻沒有計算切向 traction 或滑移，就不能宣稱已模擬 stick–slip friction。

Hosiery–body、左右腿之間的 hosiery–hosiery，以及 hosiery–briefs／skirt contact 是不同 contact pair；應保留各自的 normal、friction、collision thickness 與 owner。不同 garment 的 solver state 不應因共用 collider 而混在一起。

### 5.3 Self-collision 與跨腿碰撞

完整 cloth self-contact 通常需要 vertex–triangle 及 edge–edge contact，並排除同一局部 mesh 的拓撲鄰居，否則相鄰 stitch 會被錯誤推開。可用 BVH、spatial hash 或 uniform grid 找候選接觸，再依距離與相對法線作窄相測試。跨腿碰撞則至少需把另一條腿的 surface 當成獨立 collider，不能只測試當前腿。

若使用低解析度 hosiery mesh，需額外檢查三角形內部的穿透；只修正頂點不足以保證整片三角形不穿過膝蓋或另一條腿。大步長或快速移動時，應採 swept collision／continuous collision detection，避免離散時間取樣直接跨過薄碰撞面。

## 6. 即時模擬可採用的幾何近似

### 6.1 Body collision proxy

依成本由低至高可採：

1. **Swept radial profiles：**沿腿部高度取多個截面，每個截面保存中心、角度方向與半徑；適合近似大致 star-shaped 的腿部截面，成本低，但對凹陷、複雜 pelvis、腿間接觸與非單值截面有限制。
2. **Capsule／ellipsoid chain：**以多個重疊 primitive 近似腿部，便於 broad phase；但在 knee、calf、ankle 連接處可能產生不自然的曲率與接觸法線。
3. **Low-resolution body triangle mesh：**以 BVH 查詢最近三角形並求 contact normal；幾何較通用，但需處理網格品質、法線連續性與更新成本。
4. **Signed-distance field：**以 3D texture、稀疏 grid 或解析函數儲存距離；查詢快速且可提供平滑法線，但解析度與窄區域細節會限制精度。

推薦先以 radial profile 作 Android baseline，再以低解析度 body mesh 或 SDF 作 reference comparison。profile collider 應由同一份 body geometry 產生，避免 renderer body surface 與 collision surface 使用不一致的尺寸。

### 6.2 Hosiery simulation mesh 與 render mesh

- **Simulation mesh：**以 wale/course 拓撲建立低解析度 shell；保留材料方向、鄰接、質量、stretch/shear/bending constraints 及 contact state。
- **Render mesh：**可比 simulation mesh 更密，透過 material coordinates 插值 simulation displacement；不得把插值後的 vertex count 當成新增物理自由度。
- **Collision mesh：**可低於 render resolution，但需以三角形內部 contact test 或保守 margin 防止穿透。
- **Microgeometry：**單絲、紗線毛羽及 stitch-scale detail 不應全部成為動態 collision vertices；它們由 parametric geometry、procedural detail 或 optical model 處理。
- **LOD：**遠景可降 mesh density，但應保留總體輪廓、局部 stretch field 與 contact silhouette；不能只因遠景看不到細節便移除必要的物理覆蓋。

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
- 先離線擬合 $`W_w`$、$`W_c`$、$`W_s`$ 及雙軸 coupling；以 held-out test samples 驗證，不以同一批資料同時擬合及驗收。

### Phase B — 靜態穿著與接觸

- 建立人體 body collision proxy 與褲襪材料座標 mapping。
- 解出鬆弛尺寸到人體幾何的 pre-strain；加入 waistband、toe、crotch 等必要邊界條件。
- 先完成 quasi-static body contact，量測局部 stretch、contact gap 與 pressure；確認不穿透及接觸壓力趨勢合理。

### Phase C — 動態 patch／摩擦

- 在靜態平衡上加入 inertia、damping、friction 及局部 drag boundary condition。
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
5. 能量／動量、阻尼耗散、接觸法線及摩擦方向符合模型定義；不得把數值穩定但非物理解釋的結果標成物理正確。
6. 所有未校準參數明確標為 `unknown`、`empirical` 或 `uncalibrated`；沒有實測時不得宣稱 120D 材料已校準。

## 9. 研究依據

以下引用為已核對出版者或學術資料庫書目紀錄的同行評審期刊論文；英文原題後附本文繁體中文譯名。各研究樣本的材料及結構不同；引用其模型或量測方法，不代表可直接移植其材料係數。

1. **Rong Liu, Yi Lin Kwok, Yi Li, Terence T. Lao, Xin Zhang, Xiao Qun Dai (2006).** “A three-dimensional biomechanical model for numerical simulation of dynamic pressure functional performances of Graduated Compression Stocking (GCS).”（漸進式壓力襪動態壓力功能的三維生物力學數值模型） *Fibers and Polymers*, 7(4), 389–397. DOI: [10.1007/BF02875771](https://doi.org/10.1007/BF02875771). [PolyU Scholars Hub record](https://research.polyu.edu.hk/en/publications/a-three-dimensional-biomechanical-model-for-numerical-simulation-/)。該研究以真實腿部幾何及材料資料建立 orthotropic shell stocking model，並模擬穿著過程中的 finite relative sliding contact；學術資料庫將其標示為 peer-reviewed journal article。研究對象為 medical graduated compression stocking，不是本專案一般黑色褲襪。
2. **Miloš Lozo, Ivo Lovričević, Željka Pavlović, Zlatko Vrljičak (2021).** “Designing compression of preventive compression stockings.”（預防性壓力襪的壓力設計） *Journal of Engineered Fibers and Fabrics*, 16. DOI: [10.1177/15589250211060406](https://doi.org/10.1177/15589250211060406). [Publisher article](https://journals.sagepub.com/doi/full/10.1177/15589250211060406)；[SAGE peer-review policy](https://journals.sagepub.com/author-instructions/jef)。研究 tubular hosiery knit 的結構、紗線與 force–elongation；其樣本是 preventive compression hosiery，不能直接視為本專案目標材料。
3. **Miloš Lozo, Željko Penava, Ivo Lovričević, Zlatko Vrljičak (2022).** “The Structure and Compression of Medical Compression Stockings.”（醫療壓力襪的結構與壓縮） *Materials*, 15(1), 353. DOI: [10.3390/ma15010353](https://doi.org/10.3390/ma15010353). [Publisher article](https://www.mdpi.com/1996-1944/15/1/353)；[PubMed record](https://pubmed.ncbi.nlm.nih.gov/35009499/)；[Materials peer-review policy](https://www.mdpi.com/journal/materials/instructions)。提供 stocking yarn arrangement、loop structure、elongation 及 leg pressure 的實驗資料；醫療壓力襪的構造與材料不可直接當成一般 pantyhose。
4. **Baptiste Pierrat, Vít Nováček, Stéphane Avril (2021).** “Mechanical characterization and modeling of knitted textile implants with permanent set.”（具有永久變形的針織紡織植入網之力學特性分析與建模） *Journal of the Mechanical Behavior of Biomedical Materials*, 114, 104210. DOI: [10.1016/j.jmbbm.2020.104210](https://doi.org/10.1016/j.jmbbm.2020.104210). [PubMed record](https://pubmed.ncbi.nlm.nih.gov/33338783/)；[Publisher article](https://www.sciencedirect.com/science/article/abs/pii/S1751616120307529)。提出具 anisotropy 與 permanent set 的 knitted textile constitutive model，並以 cyclic uniaxial、planar equibiaxial 及 plunger tests 校準／驗證。研究對象是 surgical mesh，僅作本構與量測方法參考。
5. **Minh Quang Pham, Oliver Döbrich, Wolfgang Trümper, Thomas Gereke, Chokri Cherif (2019).** “Numerical Modelling of the Mechanical Behaviour of Biaxial Weft-Knitted Fabrics on Different Length Scales.”（不同尺度下雙軸緯編針織物的力學行為數值建模） *Materials*, 12(22), 3693. DOI: [10.3390/ma12223693](https://doi.org/10.3390/ma12223693). [Publisher article](https://www.mdpi.com/1996-1944/12/22/3693)；[PubMed record](https://pubmed.ncbi.nlm.nih.gov/31717408/)；[Materials peer-review policy](https://www.mdpi.com/journal/materials/instructions)。比較 macro-scale shell 與 meso-scale yarn beam models，並以實驗比較 tensile、shear、friction 及 forming response。研究對象是雙軸增強針織複合材料，不是 hosiery；可參考多尺度方法，不可直接移植其材料係數。
6. **Jie Li, Gilles Daviet, Rahul Narain, Florence Bertails-Descoubes, Matthew Overby, George E. Brown, Laurence Boissieux (2018).** “An implicit frictional contact solver for adaptive cloth simulation.”（用於自適應布料模擬的隱式摩擦接觸求解器） *ACM Transactions on Graphics*, 37(4), Article 52, 1–15. DOI: [10.1145/3197517.3201308](https://doi.org/10.1145/3197517.3201308). [ACM record](https://doi.org/10.1145/3197517.3201308)。研究 cloth–body 與 cloth self-contact 的 Coulomb friction，並以 adaptive refinement 處理局部接觸。它是高精度接觸方法參考，不表示本專案即時 renderer 必須採用相同成本的 solver。

## 10. 模型結論

第一個可實作且可驗證的目標應是 **orthotropic, nonlinear membrane/shell + measured pre-strain + body contact**，而不是先把現有 `elastic` 係數改名成 Young's modulus。推導順序應保持為：先由參考面與 material mapping 求出 $`\mathbf F_s`$，再由 $`\lambda_w`$、$`\lambda_c`$、$`\gamma`$ 建立材料能量與膜內力；接著以穿著邊界和不可穿透條件求 pre-strain／接觸平衡；最後才將已定義的物理量離散至 simulation mesh，並輸出 renderer 所需的 derived data。

若後續量測顯示 stitch rotation、yarn sliding 或 contact friction 主導局部行為，應把該區升級為 meso-scale loop/yarn model；不必在整條腿上都建立單纖維／單線圈自由度。若資料不足，保留經驗式 solver 作明確標記的 visual approximation，並與物理模型分開，不應虛構校準參數。
