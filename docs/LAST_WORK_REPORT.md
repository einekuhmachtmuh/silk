# Last Work Report

日期：2026-12-27  
Repository：einekuhmachtmuh/silk  
目標文件 branch：main  
工作紀錄 branch：native-armv8-dev

## 1. 工作目標與分支界線

依使用者指定，先讀取 `native-armv8-dev/docs/WORK_PROMPT.txt`，再以 `main/docs/HOSIERY_PHY_MECH_MODEL.md` 為唯一目標文件，改善物理假設、公式推導、章節連貫性及 GitHub Markdown／LaTeX 相容性。

遵守專案分支規則：模型文件只提交至 main；`docs/android/WORK_STATUS.md` 與本報告只更新於 `native-armv8-dev`。本輪屬文件研究及審查，不代表 solver 已實作或 Android runtime 已整合。

## 2. 修改前讀取與 source audit

修改前已讀取：
- `docs/WORK_PROMPT.txt`、前一版 `docs/LAST_WORK_REPORT.md`、`docs/android/WORK_STATUS.md`。
- `tests/compile.log`（78 行）及 `tests/debug.log`（429 行）。
- `docs/GITHUB_MARKDOWN_LATEX_RULES.txt`。
- `docs/android/HOSIERY_PHYSICS_ROADMAP.md`、`docs/android/HOSIERY_DENIER_AND_RENDERING.md`、`docs/android/legacy/SILK_REF.md` 的相關章節。
- main `silk.html` 中 hosiery mesh 建立、drag patch、radial collider、face correction、physics update、pose、contact-skin relief 及 skirt drape 的實際程式碼。

Source 基準：
- main `silk.html` blob：`a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 目標文件起始 blob：`1a008e788bd531b1c98ba44e5d12ecbff4edf7c3`。
- `HOSIERY_PHY_OPTICS_MODEL.md` 本輪未修改，回讀 blob 仍為 `81d84cd65fe87c77b5383a0703355ee39398c7d2`。

核對後保留的事實界線：main HTML 初始 `fabric.denier=20`、`elastic=65`；native Android 的 120D 是另一分支的固定目標，不可混為 HTML 初始值。120D 只表示名目 yarn linear density；`elastic=65` 是 legacy control value，不是 Young's modulus 或 constitutive coefficient。現有 hosiery solver 是局部 drag／spring-like heuristic，沒有完整 orthotropic constitutive law 或全域穿著平衡；`drape` 是 skirt PBD solver，不是 hosiery material solver。

## 3. main 文件物理內容修訂

保留原有 10 個主章節及其順序；重排必要的章內推理、補足定義，未另造章節架構。

### 3.1 Surface kinematics 與 strain

- 以 reference surface tangents 及 surface deformation gradient 定義變形後 wale/course tangents。
- 由 tangent length ratio 定義方向伸長比。
- 將 shear 明確定義為同一面法線／有向角度慣例下的角度變化 `gamma = theta - theta_0`，避免把 cosine 誤當 shear angle。
- 定義 `J_s` 為中面面積比，並說明它不是 pore fraction，也不能直接推導厚度變化。
- 區分方向性 Green–Lagrange strain 與有限伸長，限制小變形近似的適用範圍。

### 3.2 Membrane／shell constitutive response 與動量平衡

- 將 membrane strain-energy density 定義為單位參考面積能量，明示 J/m² 與 N/m 的等價量綱。
- 說明無應力參考構形、局部二次近似的適用鄰域與穩定條件；係數仍須由目標樣本資料擬合。
- 將 bending energy 與 membrane energy 分開，並說明 bending stiffness 不可由 denier 推導。
- 區分 reference first-Piola surface stress resultant `P_s` 與 current membrane resultant `N_s = J_s^{-1} P_s F_s^T`。
- 明確寫出虛位移關係 `delta F_s = grad_{S_0}(delta chi)` 及膜能量的一階變分；由 surface integration by parts 說明 reference surface divergence 與邊界 traction 的來源。
- 定義 bending energy variation 對應的等效面力，將 shell bending contribution 放入同一套 reference-configuration momentum balance。
- 所有慣性、stress resultant、surface divergence 及外力密度採一致的 reference-area measure；current-area contact traction 換成 reference-area force density 時乘上 `J_s`。
- rate-dependent dissipation 只限於耗散勢能描述的材料 response；permanent set、stress relaxation、cyclic softening 等 history-dependent 行為需要 internal variables，不能由單一 scalar damping 推出。

### 3.3 穿著預應變、接觸平衡與 KKT

- 保留 circumference ratio 作初始估算，明確列出它忽略的軸向伸長、非圓截面、滑移及雙軸耦合；不把它稱為局部真實 strain。
- 將穿著視為 material mapping、garment boundary conditions、重力與 body contact 共同決定的平衡問題；幾何投影不等於力學平衡。
- 區分無 active unilateral contact 區域的 stationary condition 與 active contact 的 constrained equilibrium。
- 對 active contact 補上 KKT virtual-work relation：contact pressure 是 current-area quantity，總勢能使用 reference-area measure，因此 contact term 以 `J_s p` 在 `S_0` 上積分；同時滿足 `g >= 0`、`p >= 0`、`p g = 0`。
- 說明只有穩定解才可稱為局部 energy minimum，不預設非線性問題有唯一全域最小值。

### 3.4 曲率壓力、normal contact 與 friction

- 從微小曲面面片兩側 tension resultant 隨曲率改變方向的法向差量，推導 `p ≈ N_1 kappa_1 + N_2 kappa_2`。
- 補上 wale/course 與主曲率方向對齊時的特例、含 shear 的 tensor-curvature contraction、量綱及圓柱／球面 sanity checks。
- 明確限定曲率壓力式的薄膜、貼合及忽略局部 bending force 假設，保留有號曲率慣例。
- contact normal projection 由 implicit distance field 的一階線性化推出；exact SDF 的 gradient magnitude 為 1，近似 implicit field 不可假定如此。
- 對未 distance-normalize 的 field，區分 level-set constraint multiplier 與物理壓力：normal traction 為 `lambda_phi grad(phi_b)`，故物理壓力為 `p_phys = lambda_phi |grad(phi_b)|`；未換算的 multiplier 不可直接標為 Pa。
- 分開 static／kinetic friction coefficient、stick bound 及 slip traction direction。

### 3.5 Legacy source audit

逐項核對 main `silk.html` 的 local drag patch、radial collider、face samples、visual strain proxy、contact-skin relief、kinematic pose 及 skirt-only PBD；明確維持 legacy heuristic 不等同已校準 material law 的界線。

## 4. 研究引用核對

文件保留六篇同行評審期刊論文，核對原文標題、作者、出版資料及 DOI／publisher records，並附繁體中文譯名：

1. Rong Liu, Yi Lin Kwok, Yi Li, Terence T. Lao, Xin Zhang, Xiao Qun Dai (2006), “A three-dimensional biomechanical model for numerical simulation of dynamic pressure functional performances of Graduated Compression Stocking (GCS).” *Fibers and Polymers*, 7(4), 389–397. [DOI](https://doi.org/10.1007/BF02875771)。
2. Miloš Lozo, Ivo Lovričević, Željka Pavlović, Zlatko Vrljičak (2021), “Designing compression of preventive compression stockings.” *Journal of Engineered Fibers and Fabrics*, 16. [DOI](https://doi.org/10.1177/15589250211060406)。
3. Miloš Lozo, Željko Penava, Ivo Lovričević, Zlatko Vrljičak (2022), “The Structure and Compression of Medical Compression Stockings.” *Materials*, 15(1), 353. [DOI](https://doi.org/10.3390/ma15010353)。
4. Baptiste Pierrat, Vít Nováček, Stéphane Avril (2021), “Mechanical characterization and modeling of knitted textile implants with permanent set.” *Journal of the Mechanical Behavior of Biomedical Materials*, 114, 104210. [DOI](https://doi.org/10.1016/j.jmbbm.2020.104210)。
5. Minh Quang Pham, Oliver Döbrich, Wolfgang Trümper, Thomas Gereke, Chokri Cherif (2019), “Numerical Modelling of the Mechanical Behaviour of Biaxial Weft-Knitted Fabrics on Different Length Scales.” *Materials*, 12(22), 3693. [DOI](https://doi.org/10.3390/ma12223693)。
6. Jie Li, Gilles Daviet, Rahul Narain, Florence Bertails-Descoubes, Matthew Overby, George E. Brown, Laurence Boissieux (2018), “An implicit frictional contact solver for adaptive cloth simulation.” *ACM Transactions on Graphics*, 37(4), Article 52. [DOI](https://doi.org/10.1145/3197517.3201308)。

研究對象包括 compression hosiery、medical stocking、knitted implant、reinforced knit 及一般 cloth simulation；文件明確指出材料／幾何差異，引用只用於模型方法或量測方法，不將其他研究的材料係數直接套用到目標褲襪。沒有加入未經量測的材料常數或逐字長引文。

## 5. GitHub Markdown／LaTeX 核對

依 repository 的 `docs/GITHUB_MARKDOWN_LATEX_RULES.txt`，並核對 GitHub 官方文件：
- [Writing mathematical expressions](https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/writing-mathematical-expressions)
- [Basic writing and formatting syntax](https://docs.github.com/en/get-started/writing-on-github/getting-started-with-writing-and-formatting-on-github/basic-writing-and-formatting-syntax)
- [Organizing information with tables](https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/organizing-information-with-tables)

最終 main 文件回讀靜態結果：
- 348 行、1 個 H1、10 個 H2、18 個 H3。
- 27 個 display-math blocks；每個 block 位於單一實體行，前後均有空行。
- 149 個 inline-math spans，符合 repository 指定的反引號形式。
- 沒有 `\\operatorname`、未配對／未包裹的美元符號或 fenced code block。
- 表格保留三欄結構，程式識別符採 Markdown code spans。
- `HOSIERY_PHY_OPTICS_MODEL.md` 與 `../silk.html` 相對連結目標存在。
- GitHub API 已回讀最後文件及 diff；沒有直接在瀏覽器檢視 GitHub rendered page，因此不宣稱 live-render visual inspection PASS。

## 6. 最終 main commit 與 diff

- 最終 main commit：`066eccbfcedbabba13928744311486abd60df3c0`。
- 最終目標文件 blob：`3188420ac83121abaadf5fc2939fff1c81887ac0`。
- 與工作開始時 main commit `7b74d9e3942bc0568086274c297011003bfe5c8c` 比較，唯一變更檔案為 `docs/HOSIERY_PHY_MECH_MODEL.md`，diff 為 116 additions／48 deletions。
- main `silk.html` 與 `HOSIERY_PHY_OPTICS_MODEL.md` 未修改。

文件修訂期間曾有一次中間 JavaScript replacement 將文件前綴誤插入能量段落；GitHub API read-back 發現後已修復，並再次回讀全文。最終版本只有一個 H1，重複內容已消失；最終 compare diff 仍只包含目標 MD。中間錯誤狀態不作為完成結果。

## 7. 工作紀錄更新

- `native-armv8-dev/docs/android/WORK_STATUS.md` 已新增／修訂 §83，記錄最終 KKT 修正、公式、commit、靜態檢查與限制。最新狀態文件 commit：`7d2c4cc0a539afa9614a1dffeb92e9ecc4e7cd55`。
- 本文件 `docs/LAST_WORK_REPORT.md` 由本次工作完整覆寫，並於最後再次同步最終 main blob／commit。

## 8. 未執行項目與限制

- 沒有目標褲襪實物或可追溯的 yarn composition、stitch geometry、厚度及面密度完整資料。
- 沒有目標樣本的 wale/course uniaxial、biaxial、shear、cyclic、bending、rate-dependence 試驗；也沒有 leg-form contact pressure、friction 或 slip 量測。因此文件仍是研究模型與 legacy source review，不是 calibrated material model。
- 沒有執行 build、host regression、SPIR-V validation、APK audit、install、Android 實機測試、效能測試、影像比較或實物物理量測。
- `tests/compile.log` 與 `tests/debug.log` 只在開始前讀取，沒有修改；舊 revision 紀錄不是本輪測試結果。
- 沒有修改 C／header、GLSL／SPIR-V、renderer、simulation source、build script／checker、test source/log、runtime assets、`silk.html` 或 `ref/` binary。

## 9. 最終結論

本輪完成的是力學文件的物理假設、推導鏈、量綱／構形一致性、單邊接觸 KKT、legacy 實作界線，以及 GitHub Markdown／LaTeX 靜態檢查。文件現已明確串接 surface kinematics、orthotropic energy、reference/current stress resultant、virtual work、momentum balance、wearing pre-strain、curvature-induced contact pressure 及 unilateral contact。

所有未量測材料參數仍標示為 unknown／uncalibrated；實物校準、solver implementation、build、browser rendered-page inspection 及 Android device validation 均未宣稱完成。
