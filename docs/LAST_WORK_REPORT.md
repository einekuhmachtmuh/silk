# Last Work Report

日期：2026-12-26  
Repository：einekuhmachtmuh/silk  
Branch：native-armv8-dev  
本輪起始 HEAD：`b579947956bf7d23faa89e6b156a462f13c13001`

## 1. 本輪範圍與既有狀態

依 `docs/WORK_PROMPT.txt`，本輪先延續既有 hosiery 圖片線索搜尋 texture，再建立 `ref/TEXTURES_SEARCH.md`；之後研究以物理光學為基礎的 hosiery appearance／color model。**沒有開始實作。**

本輪完整重讀工作提示與 `tests/compile.log`（78 行）、`tests/debug.log`（429 行），並核對 `docs/LAST_WORK_REPORT.md`、`docs/android/WORK_STATUS.md`、`docs/android/HOSIERY_PHYSICS_ROADMAP.md`、`docs/android/HOSIERY_DENIER_AND_RENDERING.md`、`android/ASSETS.md` 及目前 `shaders/vulkan/scene.frag`。

既有 build/device evidence：
- Build log：source revision `134eebb12b730ae1beeea6195fc7ea92ed62992e`，Windows host，NDK 30.0.16248370、SDK Platform 31、Build-Tools 37.0.0；記錄 SPIR-V 1.3 ABI validation、NDK compile/link、Debug APK package/alignment/signing/audit 成功。這是該 revision 的 Debug evidence，不是本輪新 build，也不等於 Release 驗證。
- Device log：同 embedded revision；Xiaomi 22041219NY、Android 12/API 31、Mali-G57 MC2、Vulkan 1.1.177。記錄兩次 in-memory 2×2 upload smoke、兩次 AAsset/AImageDecoder/Vulkan upload smoke success，觀察到 RGBA path，另外有 resize、hosiery/skirt drag 與 two-finger camera takeover。
- Device log 沒有 BGRA success、production hosiery texture sampling/draw 或 `SESSION_END`。沒有新增實機測試，也不對舊 log 作超出其內容的推論。
- `android/assets/textures/` 仍只有合成 2×2 `rgba8_upload_probe.png`；不是 hosiery texture。

## 2. Texture catalogue

建立 `ref/TEXTURES_SEARCH.md`，並經後續核對擴充兩次。檔案內容分開列出真實 hosiery microscopy、SEM、穿著照片、針織結構／服裝部位圖、產品近攝與通用 nylon PBR maps；各來源的作者、尺寸、授權、用途與限制分開記錄。

### 2.1 最重要的顯微／微結構候選

- **Alexander Klepnev**：`Черные чулки.jpg`（40D、7,035 × 4,690）、`Плетение нейлоновых чулок.jpg`（10,498 × 6,999），以及 12D、20D、30D、40D 的多張 TIFF。各 Commons 檔案頁列 CC BY 4.0。這組系列最有用的是實際 hosiery loop/yarn-bundle 結構對照；其中多張頁面 caption 明示 crossed polarizers + retarder。
- 偏光原文：“Weave nylon stockings. Polarization, crossed polarizers + retarder”  
  翻譯：「尼龍長襪針織結構；使用交叉偏光片與補償片觀察。」
- 偏光干涉色彩不是自然照明下黑色褲襪的 albedo，也不是 BRDF、roughness 或 transmission 校準值。不同 denier 的圖片亦未證明除 denier 外其他材料、結構與拍攝條件完全相同。
- **Vigorini** 的 `Particolare di calza di nylon.jpg`（4,288 × 3,216，CC BY 4.0）作較大尺度孔隙／紗線束近攝參照；頁面拍攝說明與 EXIF 對閃光燈狀態不一致，且沒有實物比例尺。
- **Nicola Angeli/MUSE** 的 `Women nylon stockings 500x - SEM MUSE.tif`（2,048 × 1,536，CC BY-SA 3.0）為 500× SEM，圖上有 20 μm scale bar；適合作 fiber/bundle 形貌與尺度線索，不是可見光 albedo 或 normal map。
- **DrHughManning** 的 `Conductive Silver material.jpg`（4,942 × 3,249，CC BY-SA 4.0）是銀鍍 nylon conductive knit 的 SEM，只是 nylon-knit 形貌旁證，不是 hosiery 樣本。
- **Opaquetights99** 的 `40 denier black tights.jpg`（3,648 × 5,472，CC BY-SA 4.0）提供穿著狀態的 40D 黑色褲襪外觀；不是顯微微紋理。
- **Erik Liljeroth／Nordiska museet** 的 1954 檢查照片，呈現絲襪舉向光源檢查的歷史情境；只能作 against-light transmission 視覺參照，不是透射率測量。
- **Mary Mark Ockerbloom／Science History Institute** 的 Du Pont Nylon 原包裝照片（3,240 × 4,192，CC BY-SA 3.0）作歷史產品／包裝參照，不是表面 texture。
- **AG Nahtstrumpf** fully-fashioned 45 den／45 gauge stocking photo、**Inapond** flat-knitted stocking construction illustration、**Tobias Maier** panty/gusset overview 可協助理解 garment section、seam、reinforcement 及結構分區，不是腿部 microtexture。
- Science Museum Group 的 Enkalon micromesh stockings（object 1991-266）是 1950–1959 年英國實物；該照片授權為 CC BY-NC-SA 4.0，非商業限制不可忽略。館藏資料文字另有自己的授權標示，不能把資料文字授權套用到圖像。

### 2.2 商業產品與通用 PBR maps

- 已列入 FALKE Matt Deluxe 30D、Wolford Fatal 15、Calzedonia Matt 100D、John Lewis ANYDAY 40D、La Redoute 40D、Wolford Aurora 70、Bellissima Micro 120、Fiore 120D 等產品頁。這些商品頁能提供不同 denier、matte/sheer/opaque、polyamide/elastane composition 等產品線索；商品圖片沒有因此取得再利用授權。
- Bellissima Micro 120 官方頁的全產品成分比例含 cotton gusset，不可誤當腿部紗線組成；Fiore 的 120D 組成目前只在零售頁核實，應再向製造商交叉確認。
- 3DTextures 的 Fabric Nylon 001、Nylon Weave 001、Fabric Nylon Weave 001 提供 Diffuse/Normal/Displacement/Roughness/AO，其中一款另有 Opacity；網站 FAQ 聲明其 textures 為 CC0。它們是 generic woven/synthetic nylon，不是 pantyhose knit。即使有 opacity map，也不能把它視為實際 hosiery pore fraction。
- 已加入 Commons 的 Nylon stockings、Microscopic images of textile fibres、MUSE SEM、Tights construction/detail、Pantyhose 分類入口，供下輪逐檔擴大搜尋；分類頁本身不構成每個檔案的授權依據。

**目前沒有找到**具有明確可再利用授權、且經驗證符合 hosiery knit 結構的成套 seamless PBR map（albedo/base color、normal、roughness、height、coverage/transmission）。因此不把 generic woven nylon map 當成目標材質，也沒有為湊通道而匯入不匹配素材。

### 2.3 原始檔驗證限制

已核對公開來源頁的作者、尺寸、日期、授權及頁面描述；部分影像預覽可供結構判讀。但本輪沒有成功取得全部大型原始 TIFF/JPEG/SEM bytes，因此尚未完成全套 ICC/profile、原始 pixel statistics、scale calibration、compression artifact、seam/tileability 或衍生資產 QC。先前未知的 `ref/FZKcu4DaMAg3ag6_M.png` 內容仍為 unknown。不得把 metadata/page preview 說成原始檔完整驗證。

## 3. 物理與數學：不只是建立一個 RGB 顏色值

### 3.1 問題的正確表述

你的方向合理，但「物理顏色模型」需要更精確地定義為：

**一個由纖維／紗線／針織結構、光譜吸收與散射、反射與透射，以及布料變形共同決定的多尺度 appearance model。**

顏色不是獨立於照明與觀看條件的單一材料常數。材料能提供的是光學參數／反射與透射函數；觀察到的顏色是材料與入射光、方向、幾何、背景及觀察者／顯示系統共同作用的結果。

### 3.2 薄型開孔 hosiery 的雙側光傳輸

對朝向正面 (+) 的觀察方向，最基本的兩側 spectral rendering equation 可寫為：

[
egin{aligned}
L_o^+(lambda,omega_o)
={}&
int_{Omega_+}
f_r^{++}(lambda,omega_i,omega_o)
L_i^+(lambda,omega_i)
|ncdotomega_i|,domega_i \
&+
int_{Omega_-}
f_t^{-+}(lambda,omega_i,omega_o)
L_i^-(lambda,omega_i)
|ncdotomega_i|,domega_i .
end{aligned}
]

其中：

- (L_i,L_o) 是 spectral radiance；
- (f_r^{++}) 是同側反射的 spectral BSDF；
- (f_t^{-+}) 是由背側穿過材料到正側的 spectral BTDF；
- (Omega_+)、(Omega_-) 分別是材料兩側的 incoming hemisphere；
- (lambda) 是波長，方向積分的 cosine factor 使用絕對值。

對 hosiery，第二項不是可忽略的小修正：針織物是稀疏 yarn/loop 結構，既有 yarn/fiber 本體的 transmission，也有 loop 之間 open pores 造成的 transmission。透過孔隙看見的通常是 skin/backing，而非「一張半透明黑色平面」。

第一階近似可將一個 pixel footprint 中的 output 寫成：

[
L_o approx
phi_{mathrm{open}}L_{mathrm{behind}}
+
(1-phi_{mathrm{open}})L_{mathrm{yarn}}.
]

這只是一個 area-mixture approximation：
- (phi_{mathrm{open}}) 是投影到當前視角／照明條件的有效開孔比例，會隨 knit geometry、deformation、view direction、light direction 改變；
- (L_{mathrm{behind}}) 是經過孔隙看到的皮膚／背景 radiance；
- (L_{mathrm{yarn}}) 是覆蓋區域內纖維束的反射與透射結果。

這個式子尚未表示 yarn self-shadowing、overlap、multiple scattering、directional visibility 或角度相關 BTDF；更完整模型要把它們併入有效 BSDF/BTDF 或明確幾何傳輸。**所以 alpha 不能直接等同 fabric coverage、pore fraction 或 yarn transmission。**

### 3.3 Fiber → yarn → knit → pixel 的層級

**Fiber 層級：**對吸收性介電纖維，可用複數折射率 (	ilde n(lambda)=n(lambda)+ikappa(lambda)) 描述其折射與吸收。在均勻介質的簡化 Beer–Lambert 描述下，

[
I(z,lambda)=I_0(lambda)e^{-mu_a(lambda)z},
qquad
mu_a(lambda)=rac{4pikappa(lambda)}{lambda}.
]

這裡 (mu_a) 是 intensity absorption coefficient。實際 nylon/polyamide fiber 還涉及橫截面、表面形貌、入射角、dye concentration、內部散射與界面 Fresnel reflection；單一 Beer–Lambert 指數不是完整 fiber scattering model。

**Yarn／ply 層級：**將 filament 依數量、DPF、截面、twist、covering/core construction 與 wale/course 方向聚合。Aliaga et al. 提供由 fiber 光學／幾何／製程參數建立 textile-fiber scattering model，並與 real-yarn scattering measurement 比較的先例；Zhu et al. 用 dual-scattering 將 fiber-level transport 解析地聚合至 ply/yarn shading。

**Knit 層級：**用參數化 stitch/loop curves、course/wale spacing、loop height/width、yarn radius 與接觸／遮蔽表示針織結構。布料 deformation gradient (F) 應更新 loop spacing、wale/course tangent、投影開孔、yarn orientation 及 contact/backing visibility。孔隙比例不應被寫成固定 material alpha。

**Pixel／scale 層級：**近景可呈現 stitch/yarn geometry；中遠景應將 pixel footprint 覆蓋範圍內的 geometry、visibility、normal distribution、roughness 與 transmitted fraction 聚合，否則會 alias 或產生週期帶紋。Khattar et al.（2026）的 texture-free knitted-fabric model 以 parameterized thick stitch curves、curvature-aware parallax 與 multi-scale footprint aggregation，正是可參照的方向。不過它不是 hosiery 專用模型；而且「texture-free」不代表完全沒有任何 texture data，論文仍使用小型 1D ply/fiber microgeometry lookups（文中比較約 0.02 MB）及 knit-pattern representation。

### 3.4 從光譜輻射轉成顯示顏色

若 (L_o(lambda)) 是到達觀察者的 spectral radiance，可透過標準觀察者 colour-matching functions 形成 CIE XYZ：

[
egin{aligned}
X &= kint L_o(lambda)ar{x}(lambda),dlambda,\
Y &= kint L_o(lambda)ar{y}(lambda),dlambda,\
Z &= kint L_o(lambda)ar{z}(lambda),dlambda.
end{aligned}
]

之後才轉換到選定 display RGB space、套用 display transform。CIE 官方 1931 2° observer dataset 提供 1 nm wavelength step 的 (ar x,ar y,ar z) 資料，來源為 CIE 018:2019 Table 6 與 ISO/CIE 11664-1:2019。

實作時未必必須全光譜 path tracing；可評估 compact spectral basis／少量 wavelength bands／lookup tables，但前提是它們在指定 illuminant、material、viewing angle、stretch 與 backing 範圍內能重現測量。固定 RGB base color 不等同 spectral reflectance。

### 3.5 為什麼這能降低高解析 texture 需求

目前高頻 knit/yarn texture 通常同時承擔幾件事情：週期幾何、surface normal、反射方向性、孔隙／coverage、transmission、細小不規則性。物理模型可以把其中前幾項改由可解釋的幾何與光學參數產生：
- 規則 stitch/loop 不必每次烘焙成高解析 normal/albedo image，可由參數曲線或程序化模型求出；
- yarn reflection/transmission 可由 fiber/yarn scattering model 產生，而不是用彩色高光貼圖；
- pore visibility 可由 loop geometry、deformation 及投影決定，而不是用一張 alpha map 同時代表多種現象；
- pixel footprint aggregation 可以在遠景解析 loop/yarn 的平均散射與可見性，降低把所有微細結構完整解析至螢幕像素的需求。

但這不表示所有 texture 都可以刪除。真實布料仍有染色不均、slub、局部磨損、織造變異、接縫、皺褶與瑕疵；這些空間變化要有實際參數、procedural stochastic field 或低頻 map 表達。均勻的物理模型不會自行重建沒有輸入的個別空間細節。

### 3.6 文獻與本專案的適用界線

- **Morooka, Hideo; Wakashima, Kiyohito; Matsumoto, Yoichi; Morooka, Harumi (1999)**, “Reflective Properties of Pantyhose Cloth as Analyzed by an Image Analysis System,” *Textile Research Journal*, 69(1), DOI 10.1177/004051759906900111. 直接對 pantyhose leg knit 做不同 incidence/receptor angle 與 yarn construction 的反射點影像分析。它是最直接的 hosiery optics evidence，但三種樣本的 stitch density/elongation/construction 不同，不提供本專案 120D 的通用 BRDF 參數。SAGE 的 TRJ peer-review policy 明示 double-anonymized、兩份 independent reviews（Letters to Editor 例外）。
- **Carlos Aliaga, Carlos Castillo, Diego Gutierrez, Miguel A. Otaduy, Jorge Lopez-Moreno, Adrian Jarabo (2017)**, “An Appearance Model for Textile Fibers,” *Computer Graphics Forum*, 36(4), 35–45, DOI 10.1111/cgf.13222. 從 fiber optical/geometric/manufacturing inputs 建立 physically based scattering，並比對 yarn scattering measurements。這支持 fiber-first 模型，但其 cotton/silk/polyester examples 不能當成 nylon hosiery 的直接校準。
- **Junqiu Zhu, Zahra Montazeri, Julien Aubry, Ling-Qi Yan, Andrea Weidlich (2023)**, “A Practical and Hierarchical Yarn-based Shading Model for Cloth,” *Computer Graphics Forum*, 42(4), e14894, DOI 10.1111/cgf.14894. 利用 dual-scattering 聚合 fiber→ply→yarn light transport；對即時 rendering 的分層計算有參考價值，但不是 hosiery-specific.
- **Apoorv Khattar, Jean-Marie Aubry, Ling-Qi Yan, Zahra Montazeri (2026)**, “A Texture-Free Multi-Scale Model for Surface-Based Rendering of Knitted Fabrics,” *Computer Graphics Forum*, 45(2), e70356, DOI 10.1111/cgf.70356. 用 parametric stitches、curvature-aware parallax 與 pixel-footprint aggregation 減少大型預烘焙 knit maps；支持本專案探索此類架構，不表示已驗證薄型 hosiery 或本專案樣本。
- **Yoshi Ohno (2000)**, “CIE Fundamentals for Color Measurements,” NIST publication/conference paper，概述 CIE XYZ、standard illuminants 與物體顏色量測方法；CIE official dataset 為後續光譜轉色依據。

- **Elena Tomovska, Lubod Hes, Koleta Zafirova (2023)**, “Water vapour permeability of nylon pantyhose,” *Hemijska Industrija*, 77(3), 203–210, DOI 10.2298/HEMIND230103019T. The publisher article page and issue contents both spell the second author's name “Lubod Hes”; the journal's About page states that all contributions are peer reviewed. The PDF endpoint could not be opened for page-image verification in this turn, so the earlier secondary note suggesting the title page spells “Lubos Hes” remains unresolved and is not used as the citation authority. [Article metadata](https://www.ache-pub.org.rs/index.php/HemInd/en/article/view/1089) · [Issue contents](https://www.ache-pub.org.rs/index.php/HemInd/en/issue/view/54) · [Peer-review policy](https://www.ache-pub.org.rs/index.php/HemInd/en/about).
- **Per Edström (2007)**, “Examination of the revised Kubelka-Munk theory: considerations of modeling strategies,” *Journal of the Optical Society of America A*, 24(2), 548–556, DOI 10.1364/JOSAA.24.000548. 本研究針對 dyed paper sheets 與 revised Kubelka–Munk；指出該修正版的不一致，並說原始 KM 可在精度足夠時使用、較高精度需要更高解析 radiative-transfer method。它不是 hosiery 研究，也不能據此宣稱原始 KM 對所有 textile 都無效；對本專案而言應先視為可能的低階 reduced model，再以多角度 hosiery measurements 驗證其適用性。

### 3.7 回到目前 branch 的 shader

本輪讀取 `shaders/vulkan/scene.frag`（blob `e30bce5c67e2f6b5a804926544c868fffae0393e`）。目前已有：
- anisotropic dielectric microfacet approximation：anisotropic GGX-style distribution、Smith-style masking-shadowing 與 Schlick Fresnel；
- periodic course/wale procedural signal、UV-derivative footprint attenuation 及 analytic micro-normal；
- 由 deformed UV Jacobian 恢復的 wale tangent；
- HOSIERY 的 RGB base color、兩方向 roughness inputs、visual stretch cue 與 alpha preview proxies。

目前仍是物理啟發、視覺導向的近似，不是已校準的 physical optical model：F0=0.04 是介電預設、base RGB 不是 measured spectral reflectance、roughness/micro-height/phase frequency 均未以目標樣本校準；legacy `in_visual_stretch` 不是 constitutive strain；output alpha = coverage preview proxy × (1 − yarn-transmission preview proxy)，不等於實測 pore fraction／BTDF。Shader 中尚無 fiber absorption spectrum、fiber/yarn multiple scattering、separate pore and yarn transmission 或實測 hosiery BTDF。

## 4. 120D 與實物校準的限制

依 denier 定義：

[
120 mathrm{denier}
=rac{120 mathrm{g}}{9000 mathrm{m}}
=1.333ldots	imes10^{-5} mathrm{kg/m}.
]

這是名目 yarn linear mass density，不等於 filament diameter、filament count、DPF、fabric areal density、thickness、course/wale density、stitch length、pore fraction、coverage、opacity 或 optical absorption。產品標示的 120D 也未必足以分辨 polyamide yarn、covered elastane core 等各組分。原有 `elastic=65` 目前仍是 legacy setting，不是已驗證的 elastane fraction、Young's modulus 或 constitutive coefficient。

若要建立可校準模型，需要至少：
1. 樣本規格：fiber chemistry/dye、nylon/polyamide 與 elastane 各組分線密度、filament count/DPF、yarn covering/twist、knit machine gauge、stitch length、course/wale density。
2. 幾何量測：relaxed/stretch dimensions、fabric thickness、areal mass、loop shape、校準顯微倍率及 scale bars；放鬆與控制 biaxial extension 下重複量測。
3. 光學量測：已知光譜與角度下的 spectral reflectance/transmittance，必要時量測 BRDF/BTDF；使用黑、白與近似 skin backing 以分離孔隙與 yarn-body transmission；記錄光源、sample stretch、camera/spectrometer、曝光與觀察幾何。
4. 驗收：在相同 pose/stretch/camera/light/exposure/backing 下比較近、中、遠景；另做 wavelength/angle/deformation hold-out validation，並記錄不確定度及模型適用範圍。

### 參考來源（本節）

- Morooka et al. 1999, TRJ: https://journals.sagepub.com/doi/10.1177/004051759906900111
- Aliaga et al. 2017, CGF: https://onlinelibrary.wiley.com/doi/10.1111/cgf.13222
- Zhu et al. 2023, CGF: https://onlinelibrary.wiley.com/doi/10.1111/cgf.14894
- Khattar et al. 2026, CGF: https://doi.org/10.1111/cgf.70356 ; Eurographics Digital Library: https://diglib.eg.org/items/0be71589-7d03-4135-b6e3-359634627d99
- CIE 1931 2° colour-matching functions, 1 nm: https://www.cie.co.at/datatable/cie-1931-colour-matching-functions-2-degree-observer
- Yoshi Ohno, NIST, *CIE Fundamentals for Color Measurements*: https://tsapps.nist.gov/publication/get_pdf.cfm?pub_id=841491
- Per Edström 2007, DOI: https://doi.org/10.1364/JOSAA.24.000548 ; PubMed: https://pubmed.ncbi.nlm.nih.gov/17206272/
- Eurographics CGF referee process: https://www.eg.org/wp/eurographics-publications/guidelines/preparing-and-submitting-a-paper/
- SAGE Textile Research Journal peer-review policy: https://journals.sagepub.com/author-instructions/trj

## 5. 修改檔案、commit 與遞迴影響

### 已更新

- `ref/TEXTURES_SEARCH.md`：新增 texture source catalogue。初次建立 commit `f6e6b98058bdcb09bcb93c7d96e31651581b3833`；新增館藏照片／搜尋分類索引 commit `e29f1f56e411366f55e5b2351db6186b8488a596`；補入 Du Pont Nylon original packaging photo commit `a73dcd4879fc38d3140deb8eaa82186a05de73e5`；移除重複列項／分類段落並核對作者 metadata 的更新 commit `6f5fdacc3ee5860e561a66f1c20c5245d4f3fcf4`；依 NVIDIA 作者頁將 Zhu et al. 第三作者校正為 Julien Aubry 的更新 commit `8ffa2066525aeb5fcaec4ea5bb35d0ee098eacef`。
- `docs/android/WORK_STATUS.md`：新增 §76，記錄資料搜尋、物理模型研究、現有 shader 狀態與驗證限制（commit `ec41e1050dce8af13fc60a1a1c9e6d68d4128708`）；新增 §77 校正重複項目及作者 metadata（commit `6b92915d0cd1d400a2837aa7783af54c3e80138f`）；新增 §78 記錄 Zhu et al. 第三作者校正（commit `bc3e8d4b034ece73acd83831dd6f117fa1280bf3`）。
- `docs/LAST_WORK_REPORT.md`：本文件完整覆寫。

### 沒有修改

- C/header、GLSL/SPIR-V、Android.mk、Application.mk、build scripts/checker、scene/material ABI、descriptor/pipeline、renderer frame loop、simulation、input、lifecycle、runtime texture bytes、既有 `ref/` binary assets、tests source、`tests/compile.log`、`tests/debug.log`、Windows/WIC/D3D11 code 均未修改。
- 沒有下載／加入新的 image binary 至 repo，沒有把參考圖放入 APK。
- 沒有執行 checker、host regression、NDK build、Release build、APK audit、install、device test 或 rendering A/B；本輪沒有新 build/device evidence。

### 未完成與下一步 gate

- 大型 TIFF/JPEG/SEM 原始 bytes、ICC/profile、pixel-level、scale calibration、seam/tileability 尚未完成批次 QC。
- 尚無本專案目標 hosiery sample 的受控幾何及光譜 reflectance/transmittance measurements。
- 尚未決定 fiber/yarn BSDF/BTDF 的具體模型與校準參數；不能把通用 textile paper 的數值直接移植到本專案 nylon hosiery。
- 下一個研究 gate 是先取得可追溯實物樣本與受控影像／量測，再比較 procedural stitch geometry + hierarchical fiber/yarn scattering + pore/transmission model 與現有 shader。只有當 measured validation 支持時才選擇具體模型；本報告不授權直接修改 shader 或匯入素材。
