# 目標褲襪（120D 黑色 microfiber tights）幾何、力學與光學渲染規格

- 日期：2026-12-22
- 適用 branch：native-d3d11-dev
- 文件定位：目標產品的物理模型、穿著 fit、紡織結構、光學 rendering 與後續實作規格；不是對任何舊 shader／solver 的忠實重述。
- 固定專案 scope：黑色 120D hosiery；elastic=65 僅為既有 project setting；不代表 elastane percentage 或材料係數。
- 材料假設：目標是 polyamide/nylon microfiber 與 elastane yarn system 組成的針織褲襪；目前不知道 elastane 是 covered yarn、knitted-in yarn、core component 或其他結構，不先假設它與 PA microfiber 合成同一條 yarn。這是材料類型假設，不代表已取得目標商品的 yarn specification。
- 證據標記：[PAPER] 同行審查研究；[STANDARD] 標準／官方測試方法；[INDUSTRY] 品牌／供應鏈公開產品資料；[SOURCE] repository source；[PROPOSAL] 目標模型設計；[UNKNOWN] 尚無目標樣本數據。

## 0. 文件規範與優先序

本文件描述「我們要做的褲襪」，不以 silk.html、release1 或目前 native HLSL 的計算方式定義真實材料。規範優先序依 docs/WORK_PROMPT.txt：

1. 使用者固定 scope、畫面／服裝需求、互動契約與平台限制。
2. docs/HOSIERY_PHYSICS_ROADMAP.md 的物理目標，以及 docs/HOSIERY_DENIER_AND_RENDERING.md 的紡織／光學研究與量測要求。
3. 可追溯的目標商品 tech pack、紗線 COA、實物測量與受控實驗。
4. 本文件選定的 target model。
5. silk.html、目前 native shader 與歷史版本只作 legacy baseline、場景起點及差異診斷。

本文把「穿著後褲襪貼合下半身形狀」解讀為：**褲襪本身有獨立的放鬆幾何、負鬆量（negative ease）、針織方向性、區域結構及邊界；穿上後受拉伸、接觸、摩擦、身體曲率及重力共同作用，形成貼身外形。**它不是先複製皮膚表面，再把一層均勻薄片貼在皮膚上。

## 1. 目標模型決策

### 1.1 主模型

[PROPOSAL] 即時主模型採用 **具有方向性材料響應的 homogenized anisotropic shell**，而不是把整件褲襪當成各向同性 surface mesh 或沿用 HTML spring patch。

Shell 的 material coordinates 代表放鬆針織布的 course／wale 方向與物理尺度。它必須表達：

- wale、course 兩個方向的非線性拉伸及方向耦合；
- in-plane shear；
- 與 membrane response 分離的 bending；
- 必要時依量測加入 rate dependence、hysteresis、stress relaxation 及 residual deformation；
- body contact、normal support、friction、slip、局部 lift、雙腿接觸及 rise/gusset continuity；
- waistband、panty／brief panel、leg tube 等不同區域的材料及結構差異。

### 1.2 為何不把整件 garment 做成顯式 yarn solver

[PAPER] Poincloux 等人的 knitted-fabric model [1] 顯示，針織片材的主要力學可由 yarn bending energy、crossing-point topology 及 yarn-length constraint 共同解釋；但其實驗樣本是單根 nylon monofilament 的 stockinette sheet，不是多絲 microfiber／elastane pantyhose，故只採其物理機制，不移植材料係數。Dinh 等人 [2] 則以 representative unit cell（RUC）及 mesoscale analysis 預測 tensile/shear response，納入 yarn contact/friction 與 periodic boundary conditions，並與其測試布料實驗比較；它同樣不是本專案 120D 商品的校準資料。Morooka 等人直接研究褲襪腿部圓筒上的 plain-knit stitch geometry [5]，說明 loop geometry 必須連同 cylinder/body geometry 與紗線結構考慮。這些結果支持 yarn/loop 結構是物理來源，但不代表即時應逐根 yarn 求解。

**採用決策：**
1. 用 yarn/loop RUC 或實物雙軸量測建立 shell constitutive response。
2. 以 shell 作全局互動力學與 body fit。
3. 顯式 yarn/loop geometry 主要用於 rendering、局部近距細節及離線 reference；初期不讓每根 filament/yarn 參與全身 runtime mechanics。
4. 只有當 shell 在局部 loop rearrangement、接觸、滑移或特定皺褶上出現可量化失真，才把該區升級成 yarn/loop-level submodel。

此 hybrid 路線比純 mass-spring 更容易連接實測材料曲線，也比全身顯式 yarn graph 更符合 D3D11 即時成本。這是目前最合理的工程選型，不是已由目標商品實驗證明的唯一模型。

### 1.3 明確排除的簡化

- 不把 120D 直接映射成 opacity、thickness、fiber diameter 或 coverage。
- 不把 elastic=65 當成 elastane ratio、Young's modulus 或 stretch limit。
- 不把 UV frequency 當作 course/wale density 或 stitch pitch。
- 不把一個 scalar stretch 同時當成 wale strain、course strain、shear、stress、porosity 及 shadow opacity。
- 不把 Fresnel term 當成 opacity／透射率。
- 不把 vertex-color zone mask 當成實際針織結構本身。
- 不把 garment vertices 固定焊接到 skin vertices；接觸必須允許法向分離與切向滑移。

## 2. 穿著前褲襪幾何與負鬆量（negative ease）

### 2.1 兩個不同的幾何狀態

必須分開建立：

- **Garment rest state：**褲襪未穿著、無外力、放鬆後的尺寸與幾何。以 material coordinates $`(\xi,\eta)`$（單位 m）定義；保存各區域的實際長度、周長、針織方向及 topology。
- **Worn/equilibrium state：**褲襪穿在指定 body pose 上，經 shell mechanics、contact、friction、邊界與重力求得的平衡形狀。它不是 rest mesh 的逐頂點皮膚投影。

Rest geometry 不應由 skin mesh 縮放一個固定百分比生成。它應由產品版型／tech pack 的 relaxed POM、樣本掃描或經標示的 provisional pattern 建立；腿筒、臀部／panty、腰頭與 crotch/rise 的負鬆量可不同。

### 2.2 POM（Point of Measurement）資料契約

每一個 POM 必須標明：garment_relaxed 或 body_target、測量位置、方向、單位、平量／環量、是否施加張力、尺寸／樣本批次、量測方法與 uncertainty。不得將 body size chart 與 garment flat-lay chart 混在同一欄。

| Zone | Garment relaxed POM（未伸長） | Body target POM（穿著目標） | 必要的幾何對應 |
|---|---|---|---|
| Waistband | 腰頭上緣全周長、平量寬度、腰頭高度 | natural waist circumference、腰頭落點 | 腰頭環線、腰頭高度、環向預張力 |
| Panty／brief panel | fullest hip/seat 周長、front rise、back rise、panel height | hip/seat circumference、waist-to-crotch-to-waist path | 骨盆包覆面、前後 rise、臀部曲率 |
| Upper thigh | 每腿上大腿周長及 panel transition | 相同 anatomical landmark 的 thigh circumference | 腿筒與 panty panel 接合 |
| Mid-thigh／knee | 指定高度的 garment circumference | 相同高度 body circumference | 沿腿軸的分段 ring |
| Calf | 最大 calf circumference 與位置 | calf circumference 與最大圍位置 | 小腿曲率及局部 course/wale strain |
| Ankle | ankle opening circumference | ankle circumference | 腿筒下端邊界 |
| Length | side length、inseam、foot length（若 footed） | waist-to-crotch、crotch-to-ankle／foot path、body height | 軸向負鬆量與 crotch/rise 深度 |
| Optional gusset／toe | gusset 寬長、toe reinforcement length | crotch／foot anatomy 對應 | 獨立 patch、seam／transition |

若只有平量寬度 $`W_{flat}`$，只有在 garment 完整平放、量測線橫跨整個折疊寬度且左右對稱時，才可用 $`G_{relaxed}\approx2W_{flat}`$ 估計該處環長；有 gusset、seam、形狀不對稱或局部 elastic 時，必須直接量整圈或以 3D scan 取得，不能機械式乘二。

### 2.3 Zone-average fit ratio 不是 local strain

對同一 anatomical zone，令 $`G_{0,i}`$ 是 garment relaxed circumference，$`B_i`$ 是 body target circumference：

$$\lambda_{fit,i}=B_i/G0_i$$

$$negativeEase_i=1-G0_i/B_i$$

當 $`B_i>G_{0,i}`$ 時，negative ease 為正，代表穿著時需要拉伸。這兩個量只用於版型初始條件、size grading 與 fit sanity check；它們不是該 zone 每個 vertex 的實際 strain，也不應直接寫入 shader 當 opacity multiplier。

實際局部拉伸取決於 3D 曲率、材料各向異性、邊界、摩擦、接觸及鄰區載荷傳遞。即使 waist、hip 的平均 fit ratio 相同，臀部凸面、內側大腿、膝窩與小腿仍會有不同的 local strain field。

### 2.4 Worn geometry 的求解順序

[PROPOSAL] 初始穿著狀態採下列流程：

1. 由 relaxed POM 建立各 zone 的 rest pattern／rest surface 與 course/wale material frame。
2. 把 garment 放在 body 外側的初始 dressing configuration；不把 garment surface vertices 直接設為 skin vertices。
3. 以 waistband／必要的 garment boundaries 建立實際約束；腿筒與 panty panel 不應被任意固定在整圈 skin 上。
4. 以 quasi-static continuation 逐步完成 dressing／boundary engagement；rest material coordinates 與 rest lengths 始終不變，負鬆量由已建立的 garment pattern 與 body target 尺寸差決定，不可每一步直接縮放 rest mesh 來「製造」strain。同步開啟 body unilateral contact、friction 與 shell constitutive response。
5. 迭代至 contact penetration、force residual、energy／constraint residual 與 garment motion 達到設定容差。
6. 將平衡狀態作為互動開始時的 worn state；之後 body pose、drag handle 與重力變化再由動態 solver 更新。

若沒有 tech pack，rest pattern 可以先由現有場景的 body dimensions 反推 provisional fit，但必須標示 estimated_pattern，並且以負鬆量範圍做 sensitivity analysis；不得將反推值寫成商品實測尺寸。

## 3. Local deformation：由材料座標計算 strain

### 3.1 Deformation gradient

令 rest garment surface 的局部正交 material basis 為 $`e_c`$（course）與 $`e_w`$（wale），單位向量位於 rest tangent plane。當前位置映射為 $`x(X,t)`$，其 surface deformation gradient $`F`$ 將 rest tangent vector 映射到當前 3D tangent plane。

令 $`F`$ 為由 rest tangent plane 映射至 current tangent plane 的微分線性映射；令 $`\xi`$、$`\eta`$ 分別沿 course、wale，且以公尺為單位；以該處正交單位 material basis 定義 $`F e_c=\partial x/\partial\xi`$、$`F e_w=\partial x/\partial\eta`$。對任意 rest tangent vectors $`a`$、$`b`$，定義 $`C(a,b)=(F a)\cdot(F b)`$，$`E(a,b)=0.5[C(a,b)-a\cdot b]`$。$`C`$ 是 right Cauchy–Green surface metric，$`E`$ 是 Green–Lagrange surface strain；此定義不要求以矩陣形式儲存。

### 3.2 Wale/course/shear measures

$$\lambda_c=|F e_c|$$

$$\lambda_w=|F e_w|$$

$$\cos\theta_{cw}=\frac{(F e_c)\cdot(F e_w)}{|F e_c||F e_w|}$$

其中 $`\lambda_c`$、$`\lambda_w`$ 分別是 course／wale 方向 stretch；$`\theta_{cw}`$ 的改變表示方向夾角改變，需用來推導 in-plane shear。另可由 $`C`$ 的 mixed component 或 angle change 建立 shear measure。

$$J_A=|(F e_c)\times(F e_w)|$$

$`J_A`$ 是相對於正交單位 rest basis 的 local area ratio。它不等於 opacity，也不等於孔隙率；它只描述布面面積變化。

### 3.3 UV 不可直接當成物理 metric

目前 normalized UV 不是公尺，也沒有保證每個 chart 的 UV texel 對應固定的物理長度。未來 strain 必須由 rest material coordinates／rest metric 與 current positions 求得。UV 可作 sampling coordinate，但要先保存 UV-to-material metric；若 UV stretch、chart seam 或 rise blending 改變，不能把 ddx(uv) 直接稱為物理 strain。

### 3.4 由 strain 輸出到 rendering

Shader 至少接收 `lambda_course`、`lambda_wale`、`shear_measure`、`area_ratio`、`wale_tangent`、`course_tangent`、`zone_weights` 及由 knit cell 得到的 `open_pore_fraction`／`projected_yarn_coverage`。這些欄位分別代表不同物理量；禁止把它們壓成單一 stretch 後重複驅動所有通道。

## 4. Mechanics：anisotropic shell + body contact

### 4.1 Constitutive response

[PROPOSAL] 每個 zone 定義方向性 membrane strain-energy density $`W_{zone}(\lambda_c,\lambda_w,\gamma_{cw};\theta)`$，以 reference surface area 為基準，單位為 J/m²（等價於 N/m）。參數 $`\theta`$ 由 wale/course uniaxial、biaxial、shear 與 cyclic test 擬合。Membrane stress resultant 由能量對 strain measure 的導數取得，單位為 N/m；它不是 bulk 3D stress（Pa），也不是由 drag displacement 或 shader stretch 直接指定。

Bending energy 另以曲率變化及 bending stiffness 表示，不可把 bending stiffness 混進 membrane spring。若 load/unload curve 顯示顯著 hysteresis、stress relaxation 或 residual set，再加入內部狀態／viscoelastic term；沒有測量證據時不先填入任意 damping constants。

### 4.2 為何 shell 是 runtime 主模型

- 相較 isotropic mass-spring，shell 能直接表達 wale/course anisotropy、shear coupling 與 bending。
- 相較 full yarn/loop simulation，shell element 數量與 contact solve 可控，較適合全身即時互動。
- RUC／yarn-level model 可在離線建立 effective constitutive response，減少對全身顯式 yarn graph 的需求。
- Shell 不是天然正確：若沒有 biaxial calibration、mesh convergence、contact/friction validation，它仍只是另一個未校準模型。

### 4.3 Body contact 與滑移

令 g_n 為 garment 與 body contact surface 的 normal gap，p_n 為 compressive contact pressure：

$$g_n\geq0,\quad p_n\geq0,\quad g_np_n=0$$

此 complementarity 表示 garment 不得穿入 body，但可在無接觸壓力時局部離開皮膚。若 shell state 儲存 mid-surface，g_n 必須先扣除／納入量測厚度的一半及必要 clearance，不能把 mid-surface 直接當成零厚度 skin contact surface。切向接觸採 friction law；可先以 Coulomb bound $`|\tau_t|\leq\mu p_n`$ 作候選，再由材料／穿著實驗確認是否需要 stick-slip 或 rate-dependent friction。

Body 是支撐與碰撞對象，不是 garment 的 welded target。褲襪可在皮膚表面滑移、在骨點附近局部 lift，也可能因張力而形成皺褶；必須允許這些狀態，而非強制所有 garment vertices 貼在 skin mesh 上。

### 4.4 Boundary 與 zone transition

- Waistband：可有獨立 elastic ring／高回復力材料；其材料參數不能直接套用 leg tube。
- Panty／brief panel：可與 leg tube 使用不同 stitch density、yarn construction 或 reinforcement；transition 要連續傳遞力。
- Leg tube：沿 course/wale 方向的各向異性 shell。
- Rise／crotch／gusset：拓撲連接與 seam continuity 必須正確；不能只靠 UV blending 假裝布片連續。
- Optional toe reinforcement：僅在目標款式為 footed tights 且實物有此區時建立。
- Seam／gusset 若有厚度或局部剛度差異，需以 geometry/material boundary 表示，不可只加顏色。

## 5. Zone-based textile construction

### 5.1 Zone 是結構資料，不是純色遮罩

[PROPOSAL] 以 material-space zone map／mesh region IDs 表達 waistband、panty panel、leg tube、gusset、toe 等區域。每區獨立保存：

- yarn composition／linear density／filament fineness distribution；
- yarn construction、covering level、filament count／DPF；
- course/wale density、stitch length、knit topology；
- thickness、areal mass、porosity／projected coverage；
- membrane／bending constitutive data；
- dye／finish 與 optical measurements。

zone_weights 可在邊界做平滑混合，但不能因 vertex color 是 0.8 就推斷該處紗線密度是 80%。若實物沒有 reinforcement，該區不應被任意加厚或加深顏色。

### 5.2 目標款式的必要與可選區域

本專案先建立 waistband、panty_panel、leg_tube 三個可獨立描述的主區域。gusset、toe_reinforcement、back_panel、control_top 等是否存在，依實際目標商品 tech pack 決定；沒有產品證據時標記 unknown/not_specified，不自動假設每款都有。

## 6. Microfiber／120D 材料假設與資料限制

### 6.1 Microfiber 的定義邊界

Microfiber 通常描述細旦纖維／纖維束，但單絲 DPF 的界線會依產業語境、產品分類與供應商標示而異。小於 1 dtex 常被用作工作門檻；Nordic Ecolabelling 文件以此門檻描述其清潔用品產品組 [I1]，但該文件 scope 是清潔布／拖把，不是 hosiery 標準。

更直接的褲襪研究 Tomovska 等人 [4] 將 44M 與 66M 樣本標為 microfiber polyamide；其 yarn notation 分別為 22/20×2 與 33/34×2。若按兩個相同 yarn ends 解讀，單絲線密度約為 $`22/20=1.10`$ dtex 與 $`33/34\approx0.97`$ dtex。這說明不應把 $`DPF<1`$ dtex 寫成唯一硬性判準。**本專案將 microfiber 作為材料類型／商品描述，實際 DPF distribution 必須由供應商資料或顯微量測取得，不預設固定門檻。**

### 6.2 120D 只給出總線密度

$$120D=120\ g/9000\ m=133.333\ldots\ dtex$$

此值是商品／紗線名目 denier 的線密度換算。若 120D 是多組分 covered yarn、含 elastane core 或多種 yarn system 的產品標示，必須先查清楚 120D 究竟指哪一個 yarn component；不能假設所有 133.33 dtex 都是 polyamide filament。

只有在「總線密度完全由等細度、單一材料 filaments 構成」的條件下，DPF<1 dtex 才能推出 filament count 大於約 133.3 根。真實 covered yarn／core-spun／multi-end construction 不符合此簡化前提時，不能用這個推論估計 filament count。

### 6.3 公開商品規格只能作範圍證據

本輪找到的公開 120D microfiber 商品資料顯示不同產品的成分及結構並不一致：

- Bellissima Micro 120 品牌產品頁 [I2] 列出 88% polyamide、10% elastane、2% cotton，並描述 cotton gusset；該頁未提供 reinforced-toe 資訊。來源是品牌商品頁，不是 yarn COA 或 tech pack。
- Fiore 120 DEN 商品資料 [I3] 列出 81% polyamide、18% elastane、1% cotton，並描述 covered yarn、cotton gusset、reinforced zones。來源是零售商品資料，不是供應商規格。
- Knittex Silky 120 denier 商品頁 [I4] 列出 95% polyamide、4% elastane、1% cotton，並提供 body height／hip size chart：2/S 為 158–164 cm／hip 96–104 cm，3/M 為 164–170 cm／104–108 cm，4/L 為 170–176 cm／108–116 cm，5/XL 為 164–176 cm／116–128 cm。這些是穿著者 body-size guidance，不是 garment relaxed POM。
- 以上成分差異足以否定「120D microfiber 自動等於某個固定 PA/EA 比例」；不能把任一品牌的配方直接指定成我們的材料。

## 7. Optical model：纖維、紗線、孔隙與透射分離

### 7.1 需分開的量

1. fiber_reflectance／fiber BCSDF：單絲表面 Fresnel reflection、截面形狀、吸收與內部散射。
2. yarn_scattering：多根 filament 的排列、packing、covering、捻度、表面毛羽及互相遮蔽。
3. loop_geometry：針織線圈中心線、交疊、孔隙及方向。
4. projected_yarn_coverage：指定視線方向下 yarn／loop 投影遮蔽的面積比例。
5. open_pore_fraction：針織孔隙的幾何開口比例；不是 shader alpha。
6. fabric_transmittance：纖維本體吸收／透射與孔隙直通共同形成的有效透射。
7. fabric_reflectance：由 fiber/yarn scattering 與 fabric geometry 聚合的反射。
8. skin_contact_shadow：由 garment geometry、body contact、光源與 skin receiver visibility 得到的陰影，不是 hosiery transparency。

### 7.2 Stretch 如何改變孔隙與 coverage

局部 stretch 會改變 loop shape、course/wale pitch、yarn orientation、yarn length per current area 及 pore geometry；但不代表 stretch 只要增加 10%，alpha 就按某個固定比例下降。Tomovska 等人對 nylon pantyhose 的研究量測的是水蒸氣 permeability 在 relaxed／extended 狀態下的變化 [4]，不是可見光 transmittance；不能拿該研究的 moisture permeability 結果直接當 opacity／alpha 數據。應由 deformed unit cell 或受控 stretched sample 的影像量測，取得不同 $`(\lambda_c,\lambda_w,\gamma_{cw})`$ 下的 projected coverage／open-pore fraction。

對單一 yarn orientation family，若 reference yarn length per reference area 為 $`q_0`$（m yarn/m² fabric，即 m⁻¹），其材料方向為單位向量 $`t_0`$，在局部 affine surface deformation 下：

$$q=q_0|F t_0|/J_A$$

這只描述 yarn length per current area 的幾何變化；它還不是 projected coverage。要得到 coverage，仍需 yarn effective projected width／cross-section、方向、交疊與 loop topology。對高 coverage 或多層重疊，必須在 RUC geometry 中計算 union area，不能把各紗線投影面積直接相加後當精確 coverage。

### 7.3 Fresnel angle 的正確用途

Fresnel term 描述界面反射隨入射角／視角的變化；它應影響 fiber/yarn reflected radiance，不是 fabric opacity。Local deformation gradient 可以改變 pore geometry 和 yarn projection，但 Fresnel 不會因為 fabric stretch 就自動改變孔隙率。

因此提示詞提出的「Fresnel angle + local UV stretch Jacobian 直接控制 alpha」不成立為一般物理定律。較合理的資料流是：

F/material strain → deformed knit cell → projected coverage + pore fraction → effective transmittance

以及另一條：

fiber optical constants + cross-section + orientation + light/view → fiber/yarn scattering → reflected radiance

兩條路徑最後才在 linear-light compositing 中合成。

### 7.4 Effective transmission 與 compositing

在最簡單、單層、忽略多重散射的面積混合近似下：

$$T_{eff}\approx P_{open}T_{air}+(1-P_{open})T_{yarn}$$

其中 $`P_{open}(\omega_i,\omega_o)`$ 是當前入射／觀察方向下的有效開孔比例；$`T_{yarn}`$ 是穿過 yarn material volume 的透射，不是 0。這個近似只作初始模型；多層 loop overlap、斜視角、multiple scattering 與 skin proximity 需要更完整的 visibility／radiative transfer 或量測 LUT。

對線性空間的背景 radiance $`L_{bg}`$，單層近似的 radiance compositing 是：

$$L_{out}=L_{refl}+T_{eff}L_{bg}$$

不可把 $`T_{eff}`$ 與 `projected_yarn_coverage` 混為同一值。一般 alpha blending 只有在 blend-state 與輸出通道明確實作上述傳輸關係時才可當近似；直接輸出 $`alpha=1-coverage`$ 並把黑色 RGB 當 source color，並不自動等於物理透射。現有 transparent pass 若只有傳統 source-alpha blending，未必足以表達獨立的 `L_refl` 與 `T_eff`；後續 renderer integration 必須單獨設計 linear-light compositing／layer ordering，不能假設只改 PS alpha 就完成。

### 7.5 Reflection model 選擇

- **首選研究基礎：**fiber/yarn BCSDF 或可查表的 fiber scattering model，再依 yarn/loop topology 聚合；Aliaga 等人的 textile-fiber appearance model [3] 提供纖維層級外觀模型依據。Morooka 等人的 pantyhose reflectance 實驗 [6] 則顯示 yarn structure 與量測方向／角度需一併考慮，故不能只用一個 isotropic roughness 代表整個樣本。該研究的量測結果仍只適用其樣本與實驗條件，不能直接當成本專案的 BRDF。
- **即時近似：**對 yarn envelope 使用非金屬介電 microfacet model（例如 anisotropic GGX）作較大尺度反射，再以預計算 fiber/yarn scattering LUT 補足 filament effect。F0、roughness、anisotropy 需用目標樣本量測 fit。
- **Kajiya–Kay：**適合具明確細長方向的 hair/fiber-like strand highlight，可用於顯式 strand/yarn detail 的局部近似；不宜直接當作整件 knitted fabric 的完整 BRDF，也不能代替孔隙透射。
- **禁止：**用單一 stylized strip highlight 代替實際 yarn orientation distribution，或以 Fresnel term 產生假 opacity。

## 8. Shader／renderer 的目標資料契約

### 8.1 物理資料由 CPU／solver 提供

建議每個 shading sample 至少取得：

- current surface position／normal；
- material coordinates 及其 rest metric；
- lambda_course、lambda_wale、shear_measure、area_ratio；
- course/wale tangent frame；
- zone ID／zone blend weights；
- knit RUC identity／phase 或等價的 physically scaled loop coordinates；
- projected_yarn_coverage、open_pore_fraction；
- yarn thickness／cross-section descriptor（未知時明確標記，不塞入假數值）；
- fiber/yarn optical LUT parameters；
- skin-side contact／shadow visibility data。

所有欄位必須定義單位、來源、取樣時點及 valid range。Render-derived normal、tangent、LOD 不可回寫成 authoritative mechanical state。

### 8.2 Shader 順序

1. 取得 interpolated physical strain／zone/material fields。
2. 以 screen-space derivatives 估計每個 loop/fiber signal 的 pixel footprint；每個 harmonic 依自身 phase 做 filtering。
3. 從 RUC／lookup data 取得 local loop geometry、pore fraction、projected yarn coverage；minification 時以預計算／統計模型聚合，不讓遠景出現 aliasing。
4. 根據 fiber/yarn BCSDF 或 calibrated anisotropic microfacet approximation 計算 reflected radiance。
5. 根據 `T_eff` 計算 transmitted background contribution。
6. 將 skin-side shadow/contact visibility 獨立處理。
7. 在 linear-light space 合成 reflected + transmitted radiance，再進行 display transform。

HLSL 仍須遵守 D3D11.1 FL11_1／SM5.0。任何後續 HLSL optimization 前，必須完整閱讀 docs/D3D_11_1_OPT_GUIDE，並按該指南回查 Microsoft 官方 API／HLSL 文件；本文件只定義模型資料流，不預先指定 shader micro-optimization。

## 9. 本輪可查得的業界資料與缺口

### 9.1 使用者提供的 Abel & Lula 圖片／商品

使用者提供的原始 URL 路徑（/products/abel-lula-kids-girls-maillot-in-black）未能直接解析；可核對的商品頁是 [Abel & Lula Kids Girls Maillot In Black] [I5](https://superstellar.us/collections/tights/products/abel-lula-kids-girls-maillot-in-black)。該頁提供的是 age／body-height size chart（例如 4 years 對應 104 cm、6 years 對應 116 cm），並描述 black tights 與 subtle glitter finish；沒有 relaxed garment waist/hip/thigh POM、yarn construction、fiber DPF、knit gauge 或伸長曲線。

因此該圖片可作為「完整 maillot/tights 穿著外觀與上身／下身連續包覆」的視覺參考，但不能拿它推算 120D microfiber 的物理參數，也不能把 age/height size chart 當成 garment flat-lay dimensions。頁面描述的 glitter finish 亦未證明是本專案目標的 matte／black microfiber finish。

### 9.2 同行審查研究中的 nylon pantyhose 實測樣本

**[PAPER] 最接近目標的公開 pantyhose 結構資料。**Tomovska 等人直接測試 nylon pantyhose，樣本包含 pure PA、PA microfiber 及 PA-covered elastane blend；材料由工業 circular knitting machine 製成。研究提供 yarn fineness／filament notation、stitch density、areal mass、thickness、fabric density、air permeability、theoretical porosity，並用 microscope image analysis 量測 stretch 下的 cover factor [4]。下表照論文 Table 1 抄錄；不是本專案 120D 的材料規格。

| Sample | 論文分類 | Yarn notation（dtex） | Stitch density (cm⁻²) | Areal mass (g/m²) | Thickness (mm) | Fabric density (kg/m³) | Air permeability (L/m²/s) | Theoretical porosity (%) |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 44P | pure PA | 44/13 | 720 | 89.5 | 0.44 | 203.4 | 1334.0 | 82.2 |
| 44M | microfiber PA | 22/20×2 | 735 | 133.4 | 0.47 | 283.8 | 473.8 | 75.1 |
| 66M | microfiber PA | 33/34×2 | 630 | 136.4 | 0.49 | 278.4 | 291.5 | 75.6 |
| 88CE | PA-covered elastane blend | 44/13×2 | 360 | 164.2 | 0.66 | 248.8 | 367.5 | 78.4 |

論文指出 pure PA samples 使用 single-jersey structure；elastane addition 的 sample 使用 knitted hopsack structure。44M／66M 是 microfiber PA sample，88CE 是 PA-covered elastane blend；這些分類不可混成同一種 yarn construction。論文的 44M／66M total yarn fineness 分別為 44／66 dtex，低於本專案 120D（133.33 dtex）；因此可作為結構與量測方法的近似研究樣本，不能按 denier 線性外插成 120D 參數。

**Biaxial extension 與 cover factor。**該研究將 pantyhose 套在 medium model leg 上，再以圓形 template／hoop 施加 biaxial extension。論文報告的 extension columns 0、100、121、144% 對應 relaxed、原始 5 cm 直徑（19.6 cm²）、5.5 cm（23.7 cm²）、6 cm（28.3 cm）的樣本面積狀態。故 100／121／144% 是相對面積比，不是額外增加 100／121／144% 的工程應變；若假設兩個面內方向等比例，直徑比才約為 1.0／1.1／1.2。實際 wale/course local stretch 仍需由 deformation field 求得。

| Sample | Cover factor at relaxed (0) | 100% area | 121% area | 144% area |
|---|---:|---:|---:|---:|
| 44M | 97.7% | 92.7% | 87.3% | 81.8% |
| 66M | 98.1% | 92.5% | 88.7% | 84.5% |
| 88CE | 89.2% | 86.2% | 86.5% | 83.2% |

論文的 cover factor 由 microscope images 中的 macro-porosity 黑色像素比例反推，是 2D projected surface coverage；它不是 visible-light transmittance。該研究另外以纖維密度與布料體積密度計算 theoretical porosity。44M 的 image-based cover factor 在 relaxed state 為 97.7%，而 theoretical porosity 為 75.1%；兩者定義與量測尺度不同，不能互換。論文也指出 cover factor 與 relaxed theoretical porosity 的相關係數為 0.74，與 air permeability 的相關係數為 0.59；因此 cover factor 不能單獨取代 volume porosity、air permeability 或 optical transmittance。

**對 target model 的用途：**
1. 這組結果直接支持 biaxial stretch → loop gaps 增大 → 2D cover factor 下降的方向性關係；它比任意 alpha-versus-stretch 曲線更適合作為 knit-cell／projected-coverage prototype 的 validation target。
2. 目標 solver 應由 deformed loop/yarn geometry 產生 projected coverage；若先用 lookup table，至少應以 (lambda_course, lambda_wale) 的兩軸資料索引，而不是只用單一 stretch scalar。
3. 論文量測的是 macro porosity／cover factor 及 water-vapour evaporative resistance，不是 visible-light transmission、BRDF 或黑色染料吸收；不能把 cover factor 數值直接當 shader alpha。
4. microfiber sample 的高 relaxed cover factor 與 stretch 後下降，支持孔隙幾何需隨穿著變形更新；但樣本 fineness、knit density、areal mass、厚度與本專案 120D 目標不同，數值不可直接複製。

### 9.3 可追溯的公開 120D 商品例| 公開產品 | 可核對資料 | 不能推導的資料 |
|---|---|---|
| Bellissima Micro 120 | 120D；88% PA、10% elastane、2% cotton；品牌頁提及 cotton gusset；未提供 reinforced-toe 資訊 | filament count、DPF、covered yarn 結構、gauge、relaxed POM、stress-strain |
| Fiore opaque microfiber 120 DEN | 81% PA、18% elastane、1% cotton；商品頁提及 covered yarn、cotton gusset、reinforced zones | 供應商 yarn COA、精確分區 POM、stitch topology、光學數據 |
| Knittex Silky 120 DEN | 95% PA、4% elastane、1% cotton；size chart 提供 body height／hip ranges | garment relaxed dimensions、各區負鬆量、單絲 DPF、雙軸力學曲線 |

這些是品牌／零售公開產品資料，不是工廠 tech pack；它們只用來證明 120D microfiber 商品的配方與結構可以不同，不能把任一組成分指定為我們的唯一真實材料。Bellissima 品牌頁可核對 Micro 120 的 120D 標示、88/10/2 composition 與 cotton gusset；該頁未提供 reinforced-toe 資訊；Fiore 頁列出 120 DEN、covered yarns、81/18/1 composition；Knittex 頁列出 95/4/1 composition 及 body height/hip chart。這些描述均不是 filament DPF 或 relaxed POM。

### 9.4 非 hosiery 的公開 flat-lay POM 範例（只作方法參考）

Perky Peche 公開了 full-length sports tights 的 laid-flat／unstretched 尺寸，並明確提醒這些數字不是穿著者身體尺寸。取其 S/M/L 三個尺碼作為 POM 記錄格式範例：

| Sports tights size | Waist flat (cm) | Waistband height (cm) | Front rise (cm) | Back rise (cm) | Thigh flat (cm) | Leg opening flat (cm) | Inseam (cm) |
|---|---:|---:|---:|---:|---:|---:|---:|
| S (8–10) | 25 | 12 | 14 | 18.5 | 23 | 10 | 64 |
| M (10–12) | 27 | 12 | 15 | 19.5 | 24 | 10.5 | 64 |
| L (12–14) | 29 | 12 | 16 | 20.5 | 25 | 11 | 64 |

這些是 sports leggings 的實際公開 POM，不是 pantyhose；不能把 waist flat×2、rise、thigh 或 leg-opening 數值移植到 120D hosiery。其價值在於示範 industry POM 會將 garment laid-flat／unstretched 尺寸與 wearer body size 分開列示，並同時提供 waistband、rise、thigh、leg opening、inseam 等測量位置。

### 9.5 Tech pack／POM 搜尋結果

本輪公開搜尋沒有找到能核實為目標 120D microfiber pantyhose 的完整 tech pack，尤其沒有同一 size 的 relaxed flat-lay POM 與穿著 target body POM 成對資料。公開 hosiery size chart 多半是 body height／hip 指引；已找到的 flat-lay POM 是 sports leggings／training tights，不能把其數值移植到 pantyhose。

因此本文件不虛構 S/M/L 的 relaxed waist／hip／thigh dimensions，也不計算假精確的 per-zone stretch ratio。下一步應向目標商品製造商索取 tech pack／COA，或取得同款實物進行放鬆尺寸與穿著量測。

## 10. 量測與材料資料取得計畫

### 10.1 Garment／body geometry

每個 size 至少收集：
- garment relaxed：waistband circumference/height、hip/seat、front/back rise、upper thigh、mid-thigh、knee、calf、ankle、inseam/total length、gusset／toe（若存在）；
- body target：對應 anatomical circumference、waist-to-crotch-to-waist path、crotch-to-ankle／foot length、身高；
- garment measurement method：flat-lay／full circumference／3D scan、是否有 preload、量測位置圖；
- size grading：相鄰 size 的 POM 增量，而不是只拿 S/M/L 標籤插值。

### 10.2 Yarn／knit structure

索取供應商資料：
- 120D 的定義對象：PA yarn、elastane core、covered yarn，或成品標示；
- PA/elastane/cotton mass fraction；
- total yarn linear density、每一組分線密度、filament count、DPF distribution、cross-section microscopy；
- single/multifilament、covering direction／turns per metre、twist、core/sheath construction；
- machine gauge、needle count、course/wale density、stitch length、yarn length per unit fabric area；
- relaxed／stretched thickness、areal mass、pore fraction、projected coverage。

### 10.3 Mechanics tests

- ISO 20932-1:2018：可採 straight-strip 或 loop specimen；量測 stretch、recovery 與 related elasticity properties。loop method 仍是該標準 Part 1 的 specimen method，不應誤稱為獨立的 Part 2。
- ISO 20932-2:2018：multiaxial fabric elasticity test；需固定採 dynamic 或 static method，標準指出兩種方法結果不可直接互比。
- 另外測 wale/course uniaxial、biaxial loading、in-plane shear、bending、cyclic loading/unloading、stress relaxation、residual deformation。
- 對 leg tube／panty／waistband 各區分別測試；不能只測一塊 fabric coupon 就假設整件 garment 所有區域相同。
- ISO 13938-2 可作 knitted fabric bursting strength/distension 補充測試，但 bursting test 不可替代方向性 tensile／biaxial constitutive data。

### 10.4 Optical tests

固定並記錄 light spectrum／size／direction、camera/view angle、exposure、color management、background/backing、sample tension、sample curvature。至少測：
- normal／oblique transmission；
- directional reflectance／BRDF 或 goniophotometric response；
- macro/micro image for pore fraction 與 projected yarn coverage；
- matte/dyed black spectral reflectance；
- relaxed 與多組受控 $`(\lambda_c,\lambda_w,\gamma)`$ stretched states；
- 若可行，顯微尺度 yarn／filament orientation 與 cross-section。

## 11. 分階段實作與驗收

| Stage | 內容 | Gate |
|---|---|---|
| A | 收集目標商品 tech pack／sample／COA，建立 metadata schema | 所有數據標記來源、單位、size、sample、uncertainty；缺少欄位明列 unknown |
| B | 建立 relaxed garment rest geometry、zone map、POM landmark | 尺寸與版型可追溯；不以 skin mesh 當 garment rest shape |
| C | 建立 knit RUC／yarn construction prototype | loop topology、course/wale pitch、yarn path 可量測；不能只靠 UV frequency |
| D | 建立 anisotropic shell CPU reference | wale/course/biaxial/shear/bending curve 與量測相符；mesh/timestep convergence |
| E | 整合 body contact／friction／negative ease equilibrium | 無不可接受穿透；滑移、局部 lift、接縫與 pressure trend 有量化驗收 |
| F | 建立 fiber/yarn/pore optical prototype | 分離 reflection、transmission、open pores、skin shadow；與受控樣本對照 |
| G | GPU/HLSL integration 與 LOD | fixed-light/camera/background A/B；near/mid/far 無週期 aliasing；不以 shader compile PASS 當物理驗收 |
| H | Runtime integration／profiling | 保留 camera／pointer／skirt interaction contract；以完整 CPU/GPU profiling 驗證成本 |

### Minimum acceptance matrix

- Fit：relaxed garment dimensions、body target dimensions、zone-average fit ratio 與 equilibrium local strain 必須可追溯。
- Mechanics：wale/course uniaxial、biaxial、shear、bending、cycle recovery；與測量曲線比較。
- Contact：最大 penetration、contact gap、slip distance、contact pressure trend、rise/seam continuity。
- Geometry：worn silhouette、wrinkle location、zone transitions、garment thickness/offset。
- Optics：projected coverage、open-pore fraction、transmittance、reflectance 分開比較；固定曝光與背景。
- LOD：近距可辨 yarn/loop 細節，中距維持整體均勻，遠距無 moiré／條紋。
- Legacy：舊 shader／solver 只作 A/B；不得作物理 ground truth。
- Runtime：保留既有 D3D11.1／UCRT build、camera、pointer、skirt drag 與 resource ownership 契約。

## 12. 目前可確定與仍未知

**可確定：**
- 120D 對應名目 yarn linear density 換算 133.33 dtex；不會單獨給出 filament diameter／count、fabric thickness、coverage 或 transmission。
- 真正的 knitted fabric mechanics 受 yarn／loop geometry、course/wale orientation、stretch/shear 及接觸影響；不能用一個 isotropic scalar stretch 完整表示。
- 目標應有獨立 garment rest shape、negative ease、zonal construction 與 body contact，而非與皮膚完全重合的表面。
- Fresnel reflection 與 pore transmission 是不同物理量。

**仍未知：**
- 本專案目標商品的真實 PA/elastane ratio、120D 標示所指的 yarn component、filament count／DPF、截面與 covering construction。
- 每個 size 的 relaxed garment POM、對應 body target POM、分區 negative ease。
- course/wale density、stitch length、machine gauge、yarn length per fabric area、厚度與面密度。
- 各區的 tensile/biaxial/shear/bending/cyclic curves、friction 與 contact pressure。
- 目標黑色 microfiber 的 spectral reflectance、transmittance、BRDF/BCSDF 及 stretched pore geometry。

沒有取得以上資料前，可建立可互動、物理啟發的 prototype，但不可宣稱已校準為某款真實 120D microfiber tights。

## 13. 研究與業界來源

### 13.1 同行審查研究

1. **Samuel Poincloux, Mokhtar Adda-Bedia, Frédéric Lechenault（2018）**, “Geometry and Elasticity of a Knitted Fabric”（針織布的幾何與彈性）, *Physical Review X* 8, 021075. DOI: https://doi.org/10.1103/PhysRevX.8.021075. Publisher record: https://journals.aps.org/prx/abstract/10.1103/PhysRevX.8.021075. APS peer-review policy: https://journals.aps.org/prx/authors
2. **Tien Dung Dinh, Oliver Weeger, Sawako Kaijima, Sai-Kit Yeung（2018）**, “Prediction of Mechanical Properties of Knitted Fabrics under Tensile and Shear Loading: Mesoscale Analysis Using Representative Unit Cells and Its Validation”（以代表性單元細觀分析及驗證預測針織布的拉伸與剪切力學性質）, *Composites Part B: Engineering* 148, 81–92. DOI: https://doi.org/10.1016/j.compositesb.2018.04.052. Publisher record: https://www.sciencedirect.com/science/article/pii/S1359836818302439. Peer-review record: https://researchportal.hkust.edu.hk/en/publications/prediction-of-mechanical-properties-of-knitted-fabrics-under-tens/
3. **Carlos Aliaga, Carlos Castillo, Diego Gutierrez, Miguel A. Otaduy, Jorge Lopez-Moreno, Adrian Jarabo（2017）**, “An Appearance Model for Textile Fibers”（紡織纖維外觀模型）, *Computer Graphics Forum* 36(4), 35–45. DOI: https://doi.org/10.1111/cgf.13222. Publisher record: https://onlinelibrary.wiley.com/doi/10.1111/cgf.13222. Journal peer-review information: https://onlinelibrary.wiley.com/page/journal/14678659/homepage/ForAuthors.html
4. **Elena Tomovska, Lubos Hes, Koleta Zafirova（2023）**, “Water vapour permeability of nylon pantyhose”（尼龍褲襪的水蒸氣透過性）, *Hemijska industrija* 77(3), 203–210. DOI: https://doi.org/10.2298/HEMIND230103019T. Publisher record: https://www.ache-pub.org.rs/index.php/HemInd/article/view/1089. Journal peer-review policy: https://www.ache-pub.org.rs/index.php/HemInd/en/about
5. **Hideo Morooka, Yoichi Matsumoto, Harumi Morooka（1998）**, “A Geometric Analysis of the Stitch Form of a Circular Plain Knit Fabric Inserted Over a Cylinder”（圓筒上圓形平針織物線圈形態的幾何分析）, *Textile Research Journal* 68(12), 930–936. DOI: https://doi.org/10.1177/004051759806801208. Publisher record: https://journals.sagepub.com/doi/10.1177/004051759806801208. 研究直接討論 pantyhose leg/cylinder 上 plain-knit stitch geometry；研究條件仍不能直接代替本商品 tech pack。
6. **Hideo Morooka, Kiyohito Wakashima, Yoichi Matsumoto, Harumi Morooka（1999）**, “Reflective Properties of Pantyhose Cloth as Analyzed by an Image Analysis System”（以影像分析系統分析褲襪布料的反射特性）, *Textile Research Journal* 69(1), 68–74. DOI: https://doi.org/10.1177/004051759906900111. Publisher record: https://journals.sagepub.com/doi/10.1177/004051759906900111. 研究直接測量 pantyhose fabric 的方向性反射；不提供本專案目標商品的 BRDF。

- Textile Research Journal peer-review policy（References 5–6；double-anonymous peer review）: https://journals.sagepub.com/author-instructions/TRJ

### 13.2 標準與官方技術資料

- ISO 20932-1:2018, *Textiles — Determination of the elasticity of fabrics — Part 1: Strip tests*: https://www.iso.org/standard/69489.html
- ISO 20932-2:2018, *Textiles — Determination of the elasticity of fabrics — Part 2: Multiaxial tests*: https://www.iso.org/standard/69490.html
- ISO 13938-2:2019, *Textiles — Bursting properties of fabrics — Part 2: Pneumatic method for determination of bursting strength and bursting distension*: https://www.iso.org/standard/74896.html
- ISO 1144:2016, *Textiles — Universal system for designating linear density (Tex System)*: https://www.iso.org/standard/70774.html
- Nordic Swan Ecolabel, *Background document: Supplies for microfibre-based cleaning*（其 scope 限於清潔用品；用來說明 <1 dtex 是某一產品組的定義，並非 hosiery universal standard）: https://www.nordic-swan-ecolabel.org/4afec1/contentassets/b8e5cd2c60294154964a7b2db2b3b98f/background-document_083_supplies-for-microfibre-based-cleaning-083_english2.pdf

### 13.3 品牌／商品公開規格（非 tech pack）

- [I1] Nordic Ecolabelling, *Background document: Supplies for microfibre-based cleaning*（該產品組將 microfibre 定義為小於 1 dtex；只限 cleaning supplies）: https://www.nordic-swan-ecolabel.org/4afec1/contentassets/b8e5cd2c60294154964a7b2db2b3b98f/background-document_083_supplies-for-microfibre-based-cleaning-083_english2.pdf
- [I2] Bellissima by FAP, *Micro Tights 120*: https://www.bellissimafap.it/en/products/micro-120
- [I3] Tightsstore, *Fiore - Opaque, microfiber tights, 120 DEN*: https://www.tightsstore.co.uk/brands/fiore/elite/fiore-opaque-microfiber-tights-120-den.html
- [I4] Pippi Hosiery／Knittex, *SILKY 120 denier ladies opaque extra smooth tights*: https://pippi.ie/products/silky-120-denier-ladies-opaque-extra-smooth-tights-black-or-grigio
- [I5] Superstellar, *Abel & Lula Kids Girls Maillot In Black*: https://superstellar.us/collections/tights/products/abel-lula-kids-girls-maillot-in-black
- [I6] Perky Peche, garment flat-lay measurement guide（sports tights only）: https://perkypeche.co.nz/pages/guides-and-faqs

- Textile Research Journal peer-review policy（References 5–6）: https://journals.sagepub.com/author-instructions/TRJ

## 14. Repository source index

- Project requirements: https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt
- Mechanical model roadmap: https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_PHYSICS_ROADMAP.md
- Denier／textile／optical research: https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_DENIER_AND_RENDERING.md
- Implementation plan: https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_PLAN.md
- Native function／ownership detail: https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md
- Legacy HTML source audit: https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md
- D3D11.1／SM5.0 guide: https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/D3D_11_1_OPT_GUIDE
- Current hosiery shader: https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/shaders/hosiery.hlsl
- Current hosiery shadow shader: https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/shaders/hosiery_shadow.hlsl

## Appendix A. Legacy source audit（非目標模型規範）

以下內容只保存目前 branch／歷史版本的 source audit，方便日後追查既有行為與做 A/B。它不決定 target model、材料參數、版型、negative ease、constitutive law 或最終 HLSL。若本附錄與本文 §1–§13 的目標模型衝突，以本文與 docs/HOSIERY_PHYSICS_ROADMAP.md 為準。

### A.1 Source provenance：歷史版本與目前 branch 必須分開

#### A.1.1 版本表

| 版本 | Source | 微結構／coverage 行為 | 解讀用途 |
|---|---|---|---|
| Release1 pre-fix | cfbb1c69d002025557cc187a932388e21e631a7e:`shaders/hosiery.hlsl` | UV knit、Gaussian filament、slub、wale；共用 resolve gate；舊 surface alpha 受 stretch retention 影響 | 解釋舊畫面及舊模型缺陷 |
| Microstructure reintroduction | 29f8a039ca8288391bc1c2b9d56ba0531e2d91a8 | 曾重新加入低振幅 microstructure | 歷史中間狀態 |
| Release2 coverage decoupling | f35eceb647c5f053bc6d37066c3170bb7dce9a09 | hosiery surface alpha 不再使用 solver stretch retention；舊 microstructure channels 同時被移除 | 分辨 patch-shaped alpha 與紋理問題 |
| 後續 microstructure／LOD correction | 214ee4338c5e768c046327f85976138e869d4346 及其同步文件 commits | 兩個 coherent knit harmonics + filament lane；每個 harmonic 個別 footprint filter；不再有獨立 U×157 wale channel | 解釋目前 branch 設計脈絡 |
| 目前 HOSIERY source | `shaders/hosiery.hlsl`，blob c44b8183ff529f38a9ae0ccc4c4467c88e3db076 | diffuse microstructure、surface alpha、anisotropic GGX 分開；stretch 不驅動 hosiery alpha | 目前 source audit 基準 |
| 目前 shadow source | `shaders/hosiery_shadow.hlsl`，blob 124c85b1e58ea271ad07393800d52151e0694fa9 | stretch-derived R coverage proxy 仍用於 skin-side yarn shadow | 不能與 hosiery surface alpha 混淆 |

歷史 shader 的內容只應在標示歷史版本的段落出現。本文凡使用「目前」均指本節所列目前 branch source；不得把歷史函式或已移除的 alpha 路徑直接複製到新實作。

#### A.1.2 Release1 screenshot 的證據能力

tests/test_tightsReflex_release1.png 是 legacy renderer 輸出，不是目標實物校準圖。它可顯示當時 renderer 產生 knit-like 周期圖樣及大尺度明暗變化；不能單獨分離 UV 週期訊號、rise chart blending、normal／tangent、GGX、surface alpha、雙面透明繪製、hem／seat attenuation、skin-side yarn shadow 和背景合成。

要確認具體一條 band 的來源，必須以固定相機、光照、背景和 geometry 做單變因 A/B render，不能只由 screenshot 推斷 shader root cause。

### A.2 目前 CPU → GPU 的歷史資料流

#### A.2.1 Geometry：`silk_geometry_build_stocking_mesh`

[SOURCE] `src/geometry.c`::`silk_geometry_build_stocking_mesh`（目前約 lines 6140–6574）建立每側 hosiery surface chart：

1. 以 grid row／column 建立 normalized u,v∈[0,1]。
2. `silk_geometry_sample_tights_course` 將 u,v 映射至 course height、角度等 garment chart 資料。
3. 普通腿部區域由 `silk_geometry_sample_leg_point` 取得位置；上部 saddle／rise 由 `silk_geometry_sample_tights_support`、rise station 與 bridge 形成連續表面。
4. 儲存 rest／current positions、rest／current normals、UV、indices、rest wale direction、stretch。
5. rest_wale 由上下 row 的 rest-position 差向量正規化而來；它是 direction proxy，不是實測 wale spacing。
6. Rise bridge 會調整 surface positions 和 UV；不會生成實際 yarn centreline 或 stitch loop。

**重要結論：**一個 surface quad 不等於一個 stitch；一條 grid edge 不等於一條 yarn。Normalized $`u,v\in[0,1]`$ 不是公尺、紗線弧長或已量測的 course／wale pitch。把 u,v 乘以 shader frequency 只產生視覺週期，不會令其成為實際針織密度。

#### A.2.2 Patch、drag、solver 與 derived data

目前 `src/stocking.c` 的主要資料路徑如下：

| Function | Source 行為 | 物理可對應概念 | 不能宣稱 |
|---|---|---|---|
| `silk_stocking_build_leg_patch_internal` | 依 pick、barycentric hit、grid 範圍建立局部 nodes／neighbors／weights | 局部 kinematic loading region | patch weights 是壓力分布 |
| `silk_stocking_build_rise_patch_internal` | 建立跨 chart rise patch、stitch copies 和 neighbors | seam／chart continuity | copies 是多條 yarn |
| `silk_stocking_begin_drag_with_transform` | 設定 owner、anchor 與 body-local state | kinematic handle | pointer displacement 是外力 |
| `silk_stocking_update_drag_target` | 更新 drag target | prescribed displacement | target displacement 是 stress |
| `silk_stocking_step_leg_patch` | 更新普通腿段 nodes 的 displacement／velocity，並執行 radial／face collision correction | surface inertia、簡化 contact | 完整 membrane／shear／bending constitutive law |
| `silk_stocking_step_rise_patch` | 更新 rise nodes 和跨 chart copies | seam continuity | loop-by-loop mechanics |
| `silk_stocking_step_cpu_reference` | 固定 1/90 s step；held/release springs、coupling、damping、collision、contact deposit、release settling | legacy dynamic response baseline | 物理材料 reference |
| `silk_stocking_update_leg_strain` | 由 rest/current tangent-frame area ratio、edge ratio 和 anchor load 組合 scalar extension | local geometric extension proxy | strain tensor、stress、pore ratio |
| `silk_stocking_update_rise_strain` | 由 rise neighbor edge length ratio 和 anchor load 建立 proxy | rise edge extension proxy | measured strain |
| `silk_stocking_update_derived_data` | 暫存並重建兩個 chart normals／bounds、strain；reconcile rise seam normals；finite check 後 commit | render-derived data | fiber micro-normal 或 material stress |

目前 fixed-step constants 是 legacy model-space values：held spring $`k=760`$；release spring $`k=180+100e`$（$`e=0.65`$ 時為 245）；held/release coupling $`c=70/110`$；held damping $`d=34`$。Release damping 依 patch 類型分支：rise 為 $`d=2\sqrt{k}`$，leg 為 $`d=11.5+3(1-e)`$（$`e=0.65`$ 時為 12.55）。Fixed timestep 是 $`\Delta t=1/90\ s`$。這些數值只是 legacy solver tuning；沒有 SI mass、yarn length per area、量測 tensile curve、shear、bending、friction 或 cyclic recovery 作基礎，不得當作 nylon／elastane 的材料係數。

##### A.2.2.1 現有 stretch 公式的限制

以下公式是把 C source 精確改寫成數學符號；其中所有位置與長度仍使用現有 model-space unit，並未經 SI calibration。

**普通腿 patch：**對 patch node $`i`$，source 取同一 row 的左右鄰點與同一 column 的上下鄰點，形成 across vector $`a_i=p_{right}-p_{left}`$、up vector $`u_i=p_{above}-p_{below}`$。定義 $`A_i=|a_i\times u_i|`$、$`L_{a,i}=|a_i|`$、$`L_{u,i}=|u_i|`$。rest state 用上標 $`0`$，current state 不加上標。則：

$$J_A=\frac{A_i}{\max(10^{-6},A_i^0)}$$

$$J_{axial}=\max\left(\frac{L_{a,i}}{\max(10^{-4},L_{a,i}^0)},\frac{L_{u,i}}{\max(10^{-4},L_{u,i}^0)}\right)$$

定義 anchor displacement 長度 $`h=|p_{anchor}-p_{anchor}^0|`$。面積 blend 使用標準 smoothstep：$`q_A=\min(1,\max(0,2(J_A-0.50)))`$、$`s_A=q_A^2(3-2q_A)`$。節點 load weight 記作 $`w_i^{load}`$，則 source 寫入的 scalar 為：

$$e_i^{leg}=0.74\max(0,J_A-1)+0.42\max(0,J_{axial}-1)+0.95h\,w_i^{load}s_A$$

**Rise patch：**對 node $`i`$ 的每個 graph neighbor $`j`$，先計算 rest edge length $`l_{ij}^0=|p_i^0-p_j^0|`$；若 $`l_{ij}^0\leq0.002`$，該 edge 被略過。否則 current edge 含兩端 displacement：$`l_{ij}=|(p_i^0-p_j^0)+(d_i-d_j)|`$。令 $`e_i^{edge}=\max(0,\max_j(l_{ij}/l_{ij}^0-1))`$；若沒有有效 neighbor，這一項保持 0。Rise node scalar 為：

$$e_i^{rise}=\max\left(0,\max_{j\in\mathcal N(i)}\left(\frac{l_{ij}}{l_{ij}^0}-1\right)\right)+0.95h\,w_i^{load}$$

若沒有有效 neighbor，第一項為 0；source 將此 scalar 寫入該 stitch 的所有 chart copies，因此 rise seam copies 使用相同 stretch。

**Patch weights 的來源：**leg patch 建立時，以 pick radius $`r`$ 計算 $`R=\min(0.68,2.6r)`$；節點 chart-distance 為 $`D_i=\sqrt{(\Delta x_i/R)^2+(\Delta y_i/0.73)^2}`$，只保留 $`D_i<1`$ 的 nodes。其 displacement target weight 是 $`w_i=(1-D_i)^{2.35}`$，stretch load weight 是 $`w_i^{load}=(1-D_i)^{1.35}`$。這兩個權重不同，不可互換。Rise patch 有自己的 graph/node weights，不能直接套用上面的 leg-patch distance formula。其建立方式是從 anchor stitch 做 breadth-first traversal：對每個 stitch 的 canonical representative rest position，計算 $`D_i=\sqrt{((x_i-x_p)/0.68)^2+((y_i-y_p)/0.73)^2+((z_i-z_p)/0.68)^2}`$；若 $`D_i\geq1`$，該節點不加入 patch，也不再由該節點擴展 adjacency；若在半徑內，先排入 adjacency traversal，再以原始 tights-top boundary $`y_i\geq4.015-0.012=4.003`$ 排除 dynamic node。其餘節點沿用 $`w_i=(1-D_i)^{2.35}`$、$`w_i^{load}=(1-D_i)^{1.35}`$，並保存 canonical copy 與 chart copies。這個 radius 是 body-local model-space ellipsoid，不是布料物理尺寸。

**物理限制：**$`J_A`$ 是 chart tangent parallelogram area ratio，$`J_{axial}`$ 是兩條跨格距離比的最大值，$`h`$ 是 anchor 位移；係數 0.74、0.42、0.95 與 $`w_i^{load}`$ 的混合並非應變張量定義。這些輸出既不是 engineering strain tensor，也不是 Cauchy stress、孔隙面積、yarn coverage 或光學 transmittance。任何新的物理 shader attribute 必須另有定義，不能直接把目前 stretch 改名為 strain。

##### A.2.2.2 現有 patch solver 的離散更新式

**Leg patch。**令 $`d_i^n`$、$`v_i^n`$ 分別為 substep 前 displacement／velocity，$`N_i=\sum_{j\in\mathcal N(i)}(d_j^n-d_i^n)`$ 為 graph 鄰接節點的 displacement coupling sum，$`w_i`$ 為 patch target weight。先選 target：held 時取 drag target body-local position，released 時取零向量；source 再用 captured anchor rest position 和當前 rest anchor 做 x、z offset adjustment。以 $`k`$、$`c`$、$`d`$ 分別表示 spring、coupling、damping，$`\Delta t=1/90`$，$`g=\exp(-d\Delta t)`$。Velocity 更新為：

$$v_i^{n+1}=g\left[v_i^n+\left(k(w_iT-d_i^n)+cN_i\right)\Delta t\right]$$

接著做 semi-implicit position update：$`d_i^{n+1}=d_i^n+v_i^{n+1}\Delta t`$。若 $`d_i^{n+1}\cdot n_i^0<0`$，source 會移除該 inward normal component；再以 $`p_i^{n+1}=p_i^0+d_i^{n+1}`$ 形成 current position。後續依序執行 node collision projection、patch face correction、位置／速度 reconciliation，並將 U seam duplicate vertex 同步。這是 spring-like displacement solver，不是由應變能量導出的 cloth constitutive solver。

**Rise patch。**先把 drag target 分解成 rest-normal load 與 tangent shear。定義 $`q_n=T\cdot n_i^0`$、$`lift=\max(0,q_n)`$、$`s=0.08+0.60\,smoothstep(0.09,0.44,lift)`$、$`q_s=T-q_n n_i^0`$、$`outward=(1-s)lift+0.25|q_s|`$，然後形成修正 target $`T_i'=sT+outward\,n_i^0`$。Velocity 更新式與 leg patch 相同，只是 T 換成 T_i'。Rise position integration 後只對 rest y≤3.00 的 lower-rise nodes 做 leg-cylinder own/peer collision projection；chart copies receive canonical representative position，避免各自用略有差異的 rest coordinate 再加 displacement。

**Drag target 與 release lifecycle。**`silk_stocking_begin_drag_with_transform` 將 pick position 轉至 world space 作 anchor，並將 normalized camera-forward 設為 drag plane normal。`silk_stocking_update_drag_target` 將 pointer ray 與該平面相交，得到 raw world delta；最大 drag length 是 $`r_{drag}=0.29+0.56(0.65)+120(0.0022)=0.918`$ model-space units，超過時沿 raw delta 方向截斷。Depth offset 為 $`z_d=0.016+\min(0.40,0.57|d_{bounded}|)`$；world target 是 bounded delta 減去 plane normal 乘 depth offset，再轉回 body-local。legacy tension 欄位只記 $`|d_{raw}|/r_{drag}`$，不是力或 stress。

**Release settling。**release 後 age 每 substep 加 $`\Delta t`$，tension 乘 $`\exp(-9\Delta t)`$；age 超過 0.98 s 時，patch 被 park：positions/normals/stretch 還原到 rest state，patch 和 drag state 清除。這是明確的 legacy interaction lifecycle，不代表真實材料 stress relaxation 或 viscoelastic recovery。


#### A.2.3 CPU → GPU attribute stream

[SOURCE] `silk_renderer_create_hosiery_vertex_buffer` 與 `silk_renderer_update_one_stocking_mesh` 將資料分成兩個 per-vertex streams：

- POSITION／NORMAL stream：目前變形後的位置與法線；
- hosiery attribute stream：UV（TEXCOORD0）、rest wale（TEXCOORD1）、rest position（TEXCOORD2）、stretch（TEXCOORD3）。

Hosiery attribute stream 現有 36 bytes／vertex（8 bytes UV + 12 bytes rest wale + 12 bytes rest position + 4 bytes stretch）。它沒有 fiber count、filament diameter、yarn cross-section、filament directions、filament normal distribution 或 yarn centreline samples。Constant buffer 為 128 bytes；這是當前 HLSL ABI，不是新模型應永久沿用的限制。

#### A.2.4 Renderer、blend 與 shadow pass

目前 `src/renderer.c`：

- `silk_renderer_create_hosiery_pipeline` 建立 HOSIERY VS／PS、input layout、128-byte constant buffer、兩個 cull state、blend state 和 depth state。
- HOSIERY PS 的 SRV 只有 `edgeShadowTexture`:t0，sampler s0。
- hosiery pass 在目前 `silk_renderer_draw_frame` 的 draw path 中執行；依 far／near leg predicate 繪製兩腿，每腿先 Cull Front，再 Cull Back。
- Blend 為 straight-alpha：color Src=SRC_ALPHA、Dest=INV_SRC_ALPHA；depth test 為 LESS_EQUAL，depth write disabled。
- `silk_renderer_update_edge_shadow` 將 skirt-owned 192-bin edge profile 更新到 192×1 RGBA8 texture。
- 每腿另有 1024×1024 yarn-shadow depth／coverage targets，供 skin receiver shader 使用；它們不是 HOSIERY PS 的 texture maps。Light transform 是固定 orthographic projection：focus 約為 local (0,2.05,0)，視域半寬／半高 2.20，near/far 約 0.25／9.0；每腿各自 render 到 light-space depth／coverage target。這些是當前 rendering bounds，不是物理穿透深度或實際光源大小。

目前的透明雙面 rasterization 只是 surface compositing，不等於對每條 yarn／filament 排序，也不等於 volume rendering 或 multiple scattering。

### A.3 舊版貼圖與 shader resource：source audit

| 名稱 | 尺寸／格式 | Owner／使用者 | 實際用途 | 是 hosiery fiber map？ |
|---|---|---|---|---|
| `textures/skin_photo.png` | 256×512 RGBA8 | WIC load；skin.hlsl t0 | 腿部 skin photo/color input | 否 |
| `textures/skin_dermis.jpg` | 768×768 RGBA8 | WIC load；skin.hlsl t1 | broad dermis field，影響皮膚色彩／粗糙度等 proxy | 否 |
| `textures/skin_grain.png` | 192×192 RGBA8 | WIC load；skin.hlsl t2 | skin grain／micro-normal input | 否 |
| `edgeShadowTexture`／`edge_shadow_texture` | 192×1 RGBA8 UNORM | skirt simulation 擁有 edge profile；renderer 建立 SRV；hosiery PS t0、skin PS t3 | skirt hem／edge profile 的周向取樣，用於 hem-light approximation | 否 |
| 每腿 `hosiery_shadow_coverage` | 1024×1024 RGBA8 | renderer 建立；shadow PS 寫入；skin PS t5 讀取 | R channel 為 intact-yarn coverage proxy；G channel 為 0 | 否 |
| 每腿 `hosiery_shadow_depth` | 1024×1024 R32_TYPELESS depth resource，另以 R32_FLOAT SRV 讀取 | renderer 建立；shadow pass 寫入；skin PS t4 讀取 | light-space depth，用於皮膚上的 hosiery shadow test | 否 |
| hosiery pattern bitmap | 目前不存在 | HOSIERY PS 沒有 pattern bitmap SRV | Knit／filament signal 目前由 HLSL procedural function 計算 | — |

#### A.3.1 Skin receiver 與 shadow coverage

目前 `shaders/hosiery_shadow.hlsl` 的 vertex shader 傳遞 current position 和 stretch；pixel shader 寫入：

$$r_{shadow}=\frac{1}{1+2.65\,\min(\max(stretch,0),5)}$$

R channel；G 為 0（固定無 tear/fray branch）。Skin shader 以 light matrix 投影位置，取樣 depth 和 coverage，做 3×3 weighted PCF／bias／contact attenuation。

這個 stretch-derived value 仍存在，但它是 **skin-side shadow coverage proxy**。它不是目前 hosiery surface alpha，也不是實測 yarn volume fraction。若將來要把它物理化，必須由 projected yarn geometry／measured areal yarn coverage 推導，不能因同一公式曾出現在舊 hosiery alpha 就視為有效材料定律。

### A.4 歷史／目前 HLSL source audit（非目標 shader 規格）

本節以目前 blob c44b8183ff529f38a9ae0ccc4c4467c88e3db076 為準。

#### A.4.1 Release1 pre-fix：歷史函式及與目前版本的差異

**Source pin：**`cfbb1c69d002025557cc187a932388e21e631a7e:shaders/hosiery.hlsl`，shader blob `8c513db800dc80a35d8c2bc22ebd09f62e2f9d23`。本節只還原 release1 pre-fix；不能將這組公式描述為目前 branch 行為。

##### A.4.1.1 `silkHash`、`silkNoise`、`silkBell`

- `silkHash(p)` 先作 componentwise $`frac(p\times(0.1031,0.11369))`$，再令 $`p=p+dot(p,p^{yx}+19.19)`$，最後輸出 $`frac((p_x+p_y)p_x)`$。這是 deterministic 2D hash，不是真實隨機纖維排列。
- `silkNoise(p)` 以 $`i=floor(p)`$、$`f=frac(p)`$ 取得格點與局部座標；以 $`f=f^2(3-2f)`$ 作 cubic smooth interpolation，再對四個格點 hash 做 bilinear interpolation。這是 value noise。
- `silkBell(x,c,r)` 輸出 $`\exp(-((x-c)/r)^2)`$。它只是 Gaussian scalar mask；radius 是輸入座標空間的寬度，不是物理纖維半徑。

##### A.4.1.2 `silkKnitDetail`：舊版四通道微結構

舊版輸入 $`uv`$，先令 $`yarn=(242u,660v)`$。其中名稱 yarn 只是 scaled UV，並非幾何 yarn。接著：

- $`course=frac(yarn_y)`$；
- $`knit=0.55\,silkBand(yarn_y+0.24\cos(2\pi yarn_x))+0.45\,silkBand(2yarn_x+|frac(yarn_y)-0.5|)`$；
- $`footprint=fwidth(yarn)`$，$`resolved=1-smoothstep(0.19,0.58,\max(footprint_x,footprint_y))`$；
- $`needle=|frac(yarn_x+0.5)-0.5|`$，$`yarnPath=0.09+0.27\sin(\pi course)`$；
- $`filament=\exp(-((needle-yarnPath)/0.090)^2)`$；
- $`slub=(\mathrm{silkNoise}(47u,1160v)-0.5)\exp(-410fwidth(v))`$；
- $`wale=silkBand(157u+0.10\sin(24\pi v))`$。

Function 輸出是 $`(resolved\cdot knit,\ resolved(filament-0.30),\ resolved\cdot slub,\ resolved\cdot wale)`$，即四個 diffuse/material scalar channels。四者共用同一個雙軸 max-footprint gate；這可抑制整體高頻 aliasing，但一個 axis minification 會同時抹去另一個仍可解析方向的細節。

**物理對照與缺點：**knit harmonic 是 UV periodic field；filament lane 是 UV Gaussian band；slub 是 UV value-noise modulation；wale 是另一個 U-direction periodic field。所有訊號都只在 surface pixel 上成為 scalar，不會建立中心線、截面、height、parallax、self-occlusion、fiber-to-fiber contact、transmission 或 multiple scattering。它們的 frequency／width 都不是 measured course/wale pitch、stitch length 或 filament diameter。

##### A.4.1.3 舊版 `hosiery_ps_main` 對 channels 的使用

定義 $`pull=\min(5,\max(0,stretch))`$、$`retained=1/(1+2.65pull)`$、$`facing=|n\cdot v|`$。舊版 alpha-like density 先算：

$$d_0=1-(1-0.966)^{1/\max(0.20,facing^{0.71})}+0.039knit+0.083slub+0.115loops$$

接著 $`thinSheet=1-(1-\min(0.992,\max(0.001,d_0)))^{retained}`$。舊版還用 U/V 基礎 UV 和 rise chart blend 出 rib：

- $`rib=silkBand(189u+0.13\cos(164\pi v))`$；
- $`stretchedKnit=lerp(0.53knit+0.47rib,rib,0.55smoothstep(0.65,1.8,pull))`$；
- 最終 alpha before clamp 為 $`thinSheet+0.094\,stretchedKnit(1-retained)\sqrt{retained}`$，最後 clamp 到 $`[0,0.98]`$。
- color 還會加 $`0.059loops+0.045knit+0.063slub+\min(pull,1)(0.050,0.056,0.055)wale`$，以及 $`0.090\,stretchedKnit(1-retained)`$。另有 pull-dependent tint $`\min(pull,1.4)(0.032,0.049,0.050)`$。

因此舊版 stretch 同時影響 transparency retention、stretched-knit tint、wale tint 與方向 frame relaxation。這是 release1 產生局部 patch-shaped appearance 的一條可驗證耦合路徑；它不是物理 pore fraction。release2 後 hosiery surface alpha 已解除 stretch retention；目前 skin-side shadow shader 中同型式 retention 仍是另一個用途，見 Appendix A.3.1。

##### A.4.1.4 舊版與目前 branch 對照

| 項目 | Release1 pre-fix | 目前 branch |
|---|---|---|
| Detail function | `silkKnitDetail` 四通道 | `silkKnitMicrostructure` 二通道 |
| Random/slub | `silkHash` + `silkNoise` slub | 已移除 |
| Wale/rib | U×157 wale + U×189 rib channels | 已移除獨立 wale/rib |
| Resolve | knit、filament、slub、wale 共用一個 max-axis gate | knit harmonic 個別 phase filter；filament 才使用雙軸 gate |
| Stretch | 參與 alpha retention、diffuse tint 和 frame relax | 不參與 hosiery alpha／microstructure amplitude；仍只參與 tangent-frame relaxed blend |
| Diffuse detail | knit/loop/slub/wale 以不同係數加到 color | 0.055×knit + 0.035×filament 乘 diffuse dye |
| Transmission | 以 alpha blend 近似，無 yarn transmission model | 仍是 surface alpha baseline；尚未有 measured yarn transmission model |

#### A.4.2 `hosiery_vs_main`

**輸入：** current position／normal、UV、rest wale、rest position、stretch。

**輸出：** clip-space position；current local position／normal；原始 normalized UV；rest wale direction；stretch proxy；riseChart=(x,y,blend)，其中：

- blend = smoothstep(2.96,3.15,rest.y) × (1-smoothstep(0.13,0.31,abs(rest.x)))
- riseChart.x = 0.5 + 0.43 × rest.x
- riseChart.y = 0.84 + 0.13 × atan2(rest.z+0.055, 3.65-rest.y)

**物理意義：**以 rest-position landmark 建立另一組 rise chart coordinates，並混合兩個 surface parameterization。

**優點：**普通腿 chart 和 rise chart 可分開調整。

**限制：**這是 position heuristic，不是依 stitch graph 或 yarn path 產生的 material coordinate；blend region 不保證真實紗線沿弧長與切線連續。Rise chart 是 2D parameterization，不是 yarn graph。

#### A.4.3 `silkBand`

目前公式：$`B(q)=\cos(2\pi q)\exp(-3.2\,fwidth(q)^2)`$。

**物理意義：**週期 scalar signal 加 screen-space footprint attenuation。

**優點：**能抑制無法在 pixel footprint 解析的高頻週期訊號。

**限制：**fwidth 是螢幕導數，不是物理 yarn diameter、stitch pitch 或 surface roughness。cosine 不表示 loop cross-section，也不會產生 occlusion、height 或 scattering。未來多個不同 phase 的 pattern 必須各自評估 footprint，不應不加區分地共用一個 axis-maximum gate。

#### A.4.4 `silkKnitMicrostructure`

目前實際計算：

此處 shader local variable 名稱 `yarn` 只表示頻率縮放後的 UV vector，並不是 yarn centreline、紗線截面或實體紗線幾何。

- $`yarn=(242u,660v)`$；
- course = frac(yarn.y)；
- knit field 為兩個 harmonic：
  - $`0.55\,\mathrm{silkBand}(yarn_y+0.24\cos(2\pi yarn_x))`$；
  - $`0.45\,\mathrm{silkBand}(2yarn_x+|course-0.5|)`$；
- filament lane：
  - needle = abs(frac(yarn.x+0.5)-0.5)
  - $`yarnPath=0.09+0.27\sin(\pi course)`$；
  - $`filament=\exp(-((needle-yarnPath)/0.090)^2)`$；
- 只有 filament lane 使用雙軸 fwidth(yarn) gate；每個 knit harmonic 在 `silkBand` 內以自己的 phase derivative 過濾。
- 輸出 float2(knit, filamentResolved × (filament-0.30))。

**物理意義：**這是低成本 knit-like diffuse color modulation 和 filament-like lane 的視覺 proxy。

**優點：**目前兩組 knit harmonic 保持 coherent；將每個 harmonic 的 footprint 與 filament 的雙軸 resolve gate 分開，避免一個方向 minification 將另一方向仍可解析的 loop pattern 一併抹去；不需要外部 hosiery bitmap。

**限制：**
1. 242×660 是歷史視覺頻率，不是量測的 course／wale density 或 yarn length per fabric area。
2. 0.090 是 UV-space Gaussian width，不是 filament 半徑或直徑。
3. knit 和 filament 仍只影響 diffuse dye；沒有改 geometry、normal、depth、shadow caster 或 transmission。
4. 目前 diffuse modulation 為 0.055×knit 與 0.035×filament（即 5.5%／3.5%）；兩者都是 provisional visual coefficients，沒有以目標商品反射影像 fit。Filament resolve gate 另為 1-smoothstep(0.19,0.58,max(fwidth(yarn.x),fwidth(yarn.y)))；這只是 pixel footprint threshold，不是實際 filament count。
5. 獨立 U×157 wale harmonic、slub noise、rib lane 已不在目前 function；不能把它們當作目前 shader features。

**判定：**目前 function 是 procedural surface microstructure baseline，不是實際 knit-loop 或 filament geometry generator。它適合當作低成本遠距比較基線，不應作為近距纖維實作終點。

#### A.4.5 `silkHemLight`

讀取裙擺 edge profile，依 radial angle 取樣 edge RG，估計 hem height、air gap、below-hem distance，使用 smoothstep 組成 legacy/opening blend。

**物理意義：**skirt hem 的遮蔽與開口亮度近似。

**優點：**遮罩隨 skirt-owned edge profile 變化，不是固定水平 cut。

**限制：**不是 area-light visibility integral，也不是 yarn texture；係數沒有以 hem／hosiery radiometry 校準。

#### A.4.6 `silkSeatCavity` 與 `silkSeatContact`

以 body-local position landmark、Gaussian 和 smoothstep 建立 seat cavity／fold band／contact attenuation。

**物理意義：**局部遮蔽及接觸暗化的視覺近似。

**優點：**在尚無完整 body/garment visibility 或 radiative-transfer 模型時，提供穩定的大尺度視覺線索。

**限制：**沒有讀取 contact pressure、gap field、摩擦或測量 BRDF；不能生成 yarn／fiber self-occlusion。

#### A.4.7 `silkKeyLight`、`silkEdgeLight`、`silkSightLine`

只 normalize constant-buffer vectors，分別提供 key direction、edge direction、view direction。它們不是光源面積、angular distribution、environment radiance 或光譜資料。

#### A.4.8 `silkAnisotropicLambda`

把 view/light direction 投影至 wale/course tangent axes，依兩方向 roughness 計算 Smith-like masking-shadowing lambda。

**物理意義：**單層 anisotropic microfacet surface 的遮蔽近似。

**優點：**比手寫亮條更接近 microfacet BRDF 結構。

**限制：**方向軸是 fabric surface tangent basis，不是單根 filament tangent；roughness 並非由纖維／紗線截面與高度統計 fit。

#### A.4.9 `silkAnisotropicGGX`

目前候選參數：$`roughness_W=0.34`$、$`roughness_T=0.48`$、$`F_0=0.04`$。函式以 anisotropic GGX NDF、Smith-like geometry、Schlick Fresnel 組合 specular lobe。

**優點：**有明確 surface microfacet interpretation，能表達 fabric-level directional sheen。

**限制：**
- 0.34／0.48／0.04 全是 uncalibrated starting values。
- F0=0.04 不能當成目標 polyamide/elastane filament 的實測 Fresnel reflectance。
- 沒有 filament cross-section、折射／吸收、內部透射、multiple scattering 或 yarn-volume occlusion。
- 兩個 directional samples 不是對真實 softbox／environment radiance 的完整積分。

#### A.4.10 `hosiery_ps_main`

目前主要計算順序：

1. normalize current normal，建立 view／facing。
2. 以 rest-position rise blend 混合 ordinary UV 和 rise chart UV，呼叫 `silkKnitMicrostructure`。
3. 以 $`baseDensity=0.966`$ 及 view angle 計算 surface alpha baseline。
4. 從 screen-space position／UV derivatives 建立 tangent，結合 rest wale 建立 W/T frame。
5. 計算 directional lighting、anisotropic GGX、grazing／edge terms。
6. 只把 knit／filament microstructure 乘到黑色 diffuse dye；不讓它改 alpha 或 GGX。
7. 乘上 hem／seat attenuation。
8. 輸出 RGB 和 clamp 後的 alpha。Tangent W 起初由 ddx/ddy(input.uv) 與 ddx/ddy(localPosition) 建立，再投影至 tangent plane；若 tangent 退化，使用 fallback axis。其後才按 relaxed weight 將 projected restWale 混入 W，T 由 cross(W,litNormal) 得到。注意：microstructure 使用已 blend 的 microUv，但 tangent derivatives 仍來自原始 input.uv；rise 區的這種差異屬現行 heuristic，不能當作 stitch-level yarn orientation field。

**Surface alpha 的歷史／現況區分：**

- 目前 surface alpha 公式：$`d=1-(1-b)^{1/\max(0.20,f^{0.71})}`$，其中 $`b=0.966`$、$`f=|n\cdot v|`$，最後限制在 0.98 以下。
- $`baseDensity=0.966`$ 來自 HTML 經驗式 $`0.246+0.0060\times120`$。它不是物理面密度、porosity、transmittance 或由 120D 推出的 opacity。
- 舊 release1 曾將 $`R(e)=1/(1+2.65e)`$ 與 stretch 合併進 alpha retention；目前 hosiery surface alpha 已不使用這個 stretch retention。
- 同型式公式仍在 `shaders/hosiery_shadow.hlsl`，但用途是 skin-side shadow coverage proxy，不能混稱為目前 hosiery alpha。

#### A.4.11 `hosiery_shadow_vs_main` 與 `hosiery_shadow_ps_main`

**[SOURCE]** 這是一條獨立的 skin receiver shadow caster path，不是 hosiery visible-material pass。

- `hosiery_shadow_vs_main` 只讀 POSITION 和 TEXCOORD3 stretch；POSITION 乘 lightMvp 取得 light clip-space position，stretch 原樣傳到 pixel shader。該 input layout 不包含 UV、restWale 或任何 yarn geometry stream。
- `hosiery_shadow_ps_main` 將 retainedCoverage 寫入 R，G/B 寫 0，A 寫 1。公式見 Appendix A.3.1；目前固定 black 120D、patterned=0、intact=1，沒有 tear/fray branch。
- Depth 由獨立 shadow pass 的 depth target／depth state 形成；coverage RT 是額外的 R8G8B8A8_UNORM receiver data。Skin PS 將它和 light-space depth 一起取樣，再計算 contact／shadow attenuation。

**物理意義：**目前只是一個 stretch-conditioned shadow opacity proxy，不能代表 yarn projected area、fiber self-shadow 或光學 transmittance。未來應由 projected yarn/loop geometry 或經量測校準的 projected coverage 產生；不可把這條 shadow path 當作 visible filament renderer。

#### A.4.12 目前 shared helpers 與 pixel shader 的可重現公式

以下公式是把目前 `shaders/hosiery.hlsl` 的 function body 改寫成數學／資料流，不是新的物理模型。

**`silkBell`、`silkHemLight`。**$`silkBell(x,c,r)=\exp(-((x-c)/r)^2)`$。令 $`r=(p_x,p_z+0.048)`$，以 $`\theta=atan2(r_x,r_y)/(2\pi)`$、texture V=0.5 取樣 `edgeShadowTexture` 的 RG，記為 $`(e_x,e_y)`$。然後：

- $`hem=2.1+1.9e_x`$，$`air=\min(0.55,\max(0,1.95e_y-|r|))`$，$`below=hem-p_y`$；
- $`legacy=0.50+0.36smoothstep(-0.018,0.11+0.36air,below)+0.14smoothstep(0.012,0.05+0.18air,below)`$；
- $`penumbra=0.10+0.59air`$；
- $`opening=0.52+0.12air+0.43smoothstep(-penumbra,0.25+penumbra,below)+0.05smoothstep(0,penumbra,below)`$；
- $`H=lerp(legacy,\min(1,opening),smoothstep(2.64,2.99,p_y))`$。

這是 skirt edge profile 驅動的 hem／opening brightness heuristic，不是 measured area-light visibility。

**`silkSeatCavity`、`silkSeatContact`。**先定義 $`ax=|p_x|`$、$`foldY=3.008+0.72(ax-0.275)^2+0.035\exp(-(ax/0.11)^2)`$、$`span=smoothstep(0.004,0.080,ax)[1-smoothstep(0.44,0.72,ax)]`$。Cavity 為：

$$C=smoothstep(0.14,0.39,-p_z)\exp(-(p_x/0.092)^2)smoothstep(3.02,3.21,p_y)[1-smoothstep(3.38,3.78,p_y)]$$

Contact mask 為：

$$K=0.145\exp(-((p_y-foldY+0.006)/0.049)^2)+0.048\exp(-((p_y-foldY+0.032)/0.12)^2)$$

最後 $`S=1-0.16C-span\cdot K\cdot smoothstep(0.18,0.70,-n_z)(0.58+0.42smoothstep(-0.1,0.6,-n_y))`$。這是 landmark-based contact darkening heuristic，不是 pressure/contact-force solution。

**`silkAnisotropicLambda`、`silkAnisotropicGGX`。**對 direction $`d`$、normal $`n`$、fabric wale/course axes $`W,T`$，令 $`N_d=\max(n\cdot d,10^{-5})`$、$`s_W=\alpha_W(d\cdot W)`$、$`s_T=\alpha_T(d\cdot T)`$。則：

$$\Lambda(d)=0.5\left(\sqrt{1+\frac{s_W^2+s_T^2}{N_d^2}}-1\right)$$

對 light $`l`$、view $`v`$，$`h=normalize(l+v)`$、$`N_v=\max(n\cdot v,10^{-5})`$、$`N_l=\max(n\cdot l,0)`$、$`N_h=\max(n\cdot h,10^{-5})`$、$`V_h=saturate(v\cdot h)`$。現有 uncalibrated values 為 $`roughness_W=0.34`$、$`roughness_T=0.48`$、$`\alpha_W=roughness_W^2`$、$`\alpha_T=roughness_T^2`$、$`F_0=(0.04,0.04,0.04)`$。再令 $`q=(h\cdot W/\alpha_W)^2+(h\cdot T/\alpha_T)^2+N_h^2`$，則：

$$D=\frac{1}{\max(\pi\alpha_W\alpha_Tq^2,10^{-8})}$$

$$G=\frac{1}{1+\Lambda(v)+\Lambda(l)}$$

$$F=F_0+(1-F_0)(1-V_h)^5$$

$$f_{spec}=\frac{FDG}{\max(4N_vN_l,10^{-6})}$$

這是 anisotropic microfacet BRDF lobe 的 surface-level approximation；W/T 是 fabric axes，不是 filament tangents。這些 roughness/F0 並非目標 hosiery 實測值。

**目前 `hosiery_ps_main` 的 color／alpha 組裝。**令 $`microUv=lerp(uv,riseChart.xy,riseChart.z)`$，`silkKnitMicrostructure` 回傳 $`(k,f)`$。令 $`litNormal`$ 是朝向 view 的 normal，$`facing=|n\cdot v|`$，$`b=0.966`$。目前 alpha 前置量為：

$$d=1-(1-b)^{1/\max(0.20,facing^{0.71})}$$

再 clamp 至 $`[0,0.98]`$。與舊版不同，stretch 不進入此式。Dye $`Dye=(0.092,0.091,0.098)`$，key diffuse $`D_0=Dye[0.75+0.25\max(litNormal\cdot key,0)]`$；microstructure 只做：

$$C_{diff}=D_0[1+0.055k+0.035f]$$

Grazing term 是 $`(0.105,0.10,0.115)[\max(0,1-facing)]^{2.3}`$；edge term 是 $`(0.053,0.086,0.106)\max(litNormal\cdot edge,0)^{3.6}`$；額外 facing term 是 $`(0.023,0.023,0.026)[\max(0,1-facing)]^{3.6}`$。兩個 directional specular samples 分別乘 $`softboxNoL(0.78,0.75,0.80)`$ 與 $`edgeNoL(0.36,0.43,0.50)`$。最後 RGB 乘 $`H\cdot S`$，alpha 輸出 $`\min(0.98,\max(0,d))`$。

**Tangent frame 的可重現建構。**目前用原始 UV 的 screen derivatives 建立 tangent，而不是用 rise-blended `microUv` 建立。令 `dpdx=ddx(localPosition)`、`dpdy=ddy(localPosition)`、`du=ddx(uv)`、`dv=ddy(uv)`：

$$t_0=du_x\,dpdy-dv_x\,dpdx$$

$$det=du_xdv_y-du_ydv_x$$

令 $`t_1=t_0`$（$`det>0`$）、$`t_1=-t_0`$（$`det<0`$）、否則 $`t_1=0`$。投影切線 $`t_2=t_1-litNormal(litNormal\cdot t_1)`$；若 $`|t_2|>10^{-8}`$，$`W=normalize(t_2)`$。否則 fallback axis $`a=(0,1,0)`$（若 $`|litNormal_y|<0.90`$），否則 $`a=(1,0,0)`$；再令 $`W=normalize(a\times litNormal)`$。

Rest wale projection 為 $`waleAxis=restWale-litNormal(litNormal\cdot restWale)`$。Relaxation 權重為：

$$r_W=smoothstep(2.85,3.12,localPosition_y)[1-smoothstep(0.03,0.30,stretch)]$$

若 $`|waleAxis|>0.1`$，令 $`restDirection=normalize(waleAxis)`$；若 $`restDirection\cdot W<0`$，將其反向；最後 $`W=normalize(lerp(W,restDirection,r_W))`$。另一軸 $`T=normalize(W\times litNormal)`$。因此 stretch 在目前 HOSIERY shader 仍會影響 tangent frame orientation blending，但不影響 surface alpha 或 microstructure amplitude。此 W/T 是 fabric-surface frame，不是由實際 loop/yarn graph 求得的 filament tangent。
