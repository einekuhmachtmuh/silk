# Hosiery 物理模擬目標與實作路線圖

文件定位：定義本專案 hosiery 的物理目標、材料輸入、模型選型、驗收與實作次序。它與 `docs/android/HOSIERY_DENIER_AND_RENDERING.md` 分工：本文件處理 mechanical simulation；後者處理 denier、紡織結構、optical appearance 與量測方法。兩者共同優先於 `silk.html` 的歷史 heuristic。  
適用分支：`native-armv8-dev`（Android 12／API 31／arm64-v8a；Vulkan 1.1 renderer baseline）。  
狀態：目標與驗收規格；尚未完成實物材料校準，也尚未選定／實作最終 constitutive model。

## 1. 核心目標

本專案不是把 `silk.html` 的 hosiery solver 逐式翻譯成 C，而是以它提供的身體／服裝場景、幾何起點、拖拉互動與視覺參考為基礎，建立更接近真實世界褲襪的互動式模擬。

最終 hosiery model 必須同時處理：

- **Mechanical response：**wale／course 方向拉伸、shear、彎曲、局部皺褶、載荷傳遞、回彈、循環 hysteresis 與可能的 residual deformation。
- **Body contact：**貼膚、法向支撐、摩擦、滑移、局部 lift、雙腿與 rise／gusset 區域的連續性，以及避免穿透。
- **Garment geometry：**穿著伸長後的 course／wale 方向、loop／yarn 結構、局部 covering 與皺褶尺度；不能只把粒子偏移當成布面應變。
- **Optical appearance：**黑色染色纖維的 absorption／reflection、紗線方向性、針織 loop／pore coverage 與 transmission 必須分開建模，再依尺度聚合至即時 renderer。

物理與視覺模型是否更好，應由可追溯的材料資料、受控測量、數值性質與實物對照判定，而非只看是否重現 HTML 的每一步數值。

## 2. `silk.html` 的地位

`silk.html` 是重要的**場景與 legacy reference**，不是物理真值，也不是品質上限。

### 應保留或作為起點的內容

- 預設場景的身體、雙腿、骨盆、內褲、黑色褲襪、預設短裙與其相對配置。
- 120D 黑色 hosiery 的產品目標、elastic 設定 65、預設裙型；這些是本專案的固定 scope，不代表 HTML 原始 UI 初值。
- 已明確固定的互動契約：nearest visible surface picking、絲襪拖拉、camera yaw／pitch、右鍵沿 camera screen-right／screen-up pan、wheel zoom 及游標下 zoom anchor。
- rise／seam、裙擺、腰帶、完整 hosiery coverage、必要 garment／skin contact shading 等場景依賴。
- HTML 原始材質與 solver 可保留為 A/B legacy baseline，方便定位目前結果與歷史行為的差異。

### 不再視為規範的內容

下列項目是 HTML 的實作選擇，不是實際褲襪的材料定律；可由更適合目標的模型取代：

- `physics(dt)` 的固定 spring／coupling／damping 常數與 velocity-first explicit update。
- 由拖曳 displacement 推導的 source `tension`、固定 target limit，以及以 `patch` 節點權重直接產生位移的規則。
- 單側 rest-normal 限制、離散 radial collider 與五個 face samples 的碰撞近似，作為唯一 contact model 的地位。
- 以 patch displacement、tangent-frame area ratio 與 anchor load 組合出的 scalar `stretch`，作為完整 fabric strain／stress 的地位。
- 120D 導出的 `baseDensity=0.966`、knit／loop／slub 訊號同時影響顏色與 alpha、手工 Gaussian strip reflection 等 shader heuristic。
- 為了完全相同的 HTML fixed-step trajectory 而必須保留的內部 array layout、in-place mutation order 或 solver constants。

若更換這些內容，應清楚記錄 model change、證據、回歸測試及與 legacy baseline 的差異；不得把新結果偽稱為 HTML 原始行為。

## 3. Android branch 的 source 與 runtime 定位

`native-armv8-dev` 是 Android 12／API 31／arm64-v8a 的移植規畫 branch；目前尚未建立 Android NDK／Gradle runtime target。Branch 中繼承的 `src/stocking.c`、`src/renderer.c`、`src/win32_app.c` 與 `shaders/*.hlsl` 屬於 Windows／D3D11 source baseline，不能描述成已接入 Android 的 implementation。

`silk_stocking_step_cpu_reference`、HTML-derived spring／contact／release-settling 與 `shaders/hosiery.hlsl` 的 coverage／reflection 路徑，可作為 legacy behavior、source audit 與 A/B reference；它們不構成已量測的 120D constitutive model，也不能直接成為 Android Vulkan renderer 的 shader 或 runtime dependency。Android target 應保留可觀察的 scene／interaction semantics，重新建立 platform adapter、portable C core integration、Vulkan resource pipeline 與 GLSL／SPIR-V shader path。

CPU function 名稱含有 `reference` 只表示既有程式路徑可重複執行；**它不是已驗證的真實 hosiery reference，也不應永久綁定 HTML solver。** 新模型建立後，應另立 target-model CPU reference；既有 D3D11 source 只在實際移植時作為 legacy comparator。

## 4. 物理模型的選型原則

不可在未取得材料輸入前，直接指定一組看似精確的 stiffness、mass、damping、friction 或 bending constants。模型選型分成「物理層級」與「即時實作」兩個問題。

### 4.1 必須表達的物理量

至少要能分辨：

- **Inertia／mass：**以一致 SI units 表示，不得把 model-space units 當成 m。
- **Membrane deformation：**沿 wale、course 方向的 tensile response 與方向耦合。
- **In-plane shear：**course／wale 夾角改變時的抗力。
- **Bending：**薄型針織片材在曲面、膝部與皺褶處的彎曲阻力；不得把 bending resistance 與 membrane stiffness 混為一個 spring 常數。
- **Rate dependence／hysteresis：**載入、卸載、循環與等待時間可能產生不同 response；若資料支持，使用 viscoelastic/internal-state model 表示，而不是單靠調大 damping 假裝重現。
- **Contact／friction：**法向不可穿透條件、切向摩擦、stick–slip 或可滑移行為，並處理腿部曲率、相鄰腿與 rise topology。
- **Boundary／seam：**腰部固定、腳部／開口邊界、rise／gusset 接合及 chart copies 的幾何連續性。

### 4.2 建議先評估的模型族

第一個即時候選是 **anisotropic shell／cloth model**：以三角形或規則表面網格承載布面位置與速度，採用獨立的 wale／course membrane response、shear、bending、inertia、接觸與摩擦。若用 energy formulation，可把內部能量概念分成 membrane、bending 及 rate-dependent terms；這是模型結構，不是已經選定的公式或係數。

同時評估以下選項，不預先宣告哪一個必勝：

1. **Discrete cloth／mass-spring：**開發成本低、適合快速互動原型；但需證明其能正確表達方向性、面積／網格依賴、shear、bending 與 hysteresis，不能沿用 HTML 常數便稱為物理模型。
2. **Continuum／FEM shell：**較容易將量測到的 stress–strain 與方向性材料資料映射到 membrane response；必須評估非線性、接觸、數值穩定性與即時成本。
3. **Yarn／loop-level model：**可在離線、局部 patch 或較低解析度 prototype 中研究紗線與 loop 幾何、接觸及力學；不預設每根 yarn 都要在 runtime 顯式求解。
4. **Hybrid model：**以 shell 作全局即時模型，以 yarn／loop-level data 或離線模擬提供 constitutive response、微結構及外觀參數。

候選模型應用相同材料資料、邊界條件與測試輸入比較。選型依據包括測量擬合能力、穩定性、網格／時間步敏感度、接觸品質、可校準性與端到端成本。

## 5. 材料輸入與 SI 單位

### 5.1 120D 的正確用途

保留 `declared_yarn_denier=120` 作為產品規格欄位。依定義：

`lambda = 120 / 9,000,000 = 1.333333... × 10^-5 kg/m`

這是 yarn linear mass density，不是 fabric areal density、厚度、fiber diameter、porosity、opacity 或 alpha。

若採 yarn-element model，單一 element 的 mass 可由線密度與實際 yarn arc length 計算。若採 shell／patch model，則還需要 yarn length per fabric area：

`mu_A = lambda × (yarn_length_per_fabric_area)`

其中 `mu_A` 單位為 kg/m²；沒有 loop length、course／wale density、knit topology 與伸長狀態，不能只由 120D 算出。

### 5.2 Elastic 65 的定位

`elastic=65` 是本專案固定保留的 HTML 風格設定。除非能取得 slider 定義與真實產品規格間的對應關係，否則不得將 65 當作 elastane percentage、Young's modulus、彈性恢復率或 constitutive coefficient。

### 5.3 必須建立的材料資料表

每一樣本需保存來源、批次、測量方法、單位、方向、伸長狀態、溫濕度、重複次數、平均值／離散度與 uncertainty。至少包含：

- yarn composition、total／ground／cover yarn denier、filament count、DPF、yarn construction、covering level、fiber material 與 cross-section。
- stitch length、course density、wale density、relaxed／stretched dimensions、fabric thickness、areal mass、yarn length per fabric area。
- wale／course 方向 tensile force–extension 或 stress–strain、biaxial response、in-plane shear、bending、friction，以及載入／卸載／循環後的 recovery／residual strain。
- 受控腿模曲率與穿著伸長狀態下的局部接觸、滑移、覆蓋與皺褶觀察。

若尚無真實樣本，資料欄位明確標記 `unknown`／`uncalibrated`；可用 provisional parameters 進行架構與穩定性原型，但須給出來源、假設範圍與 sensitivity analysis，不能把 provisional 值寫成實物參數。

詳細 denier、紡織研究、產品測量與 optical input 請維護於 `docs/android/HOSIERY_DENIER_AND_RENDERING.md`，避免在兩份文件重複定義。

## 6. Drag、contact 與 observable response

滑鼠拖曳首先是一個使用者指定的 **kinematic handle／target**，不是已知的物理力。Pointer displacement、camera plane、target clamp 及視角 mapping 屬於 input contract；solver 應由布料變形、邊界及接觸反力決定實際受力與節點運動。

因此應分離：

- pointer／camera 的原始輸入與使用者拖曳目標；
- solver 接收的 handle constraint、作用區域及其時間平滑；
- 從 solver state 推導的 force、strain、stress、contact pressure 與 slip；
- 用於 UI／debug 的 normalized load indicator。

HTML 的 `tension`、固定 drag limit 或 patch weight 不得直接充當實物張力或材料 stress。其 mapping 可暫時保留以避免互動突變，但要與物理狀態解耦並單獨校準。

接觸模型至少檢查 normal non-penetration、切向摩擦／滑移、雙腿間接觸、rise continuity、布面自接觸（若實際會發生）及 seam continuity。碰撞 proxy 可為效能而使用，但必須與實際接觸表面對照，並報告最大穿透、接觸偏差及滑移誤差。

## 7. Strain、derived data 與 renderer 的界線

- 物理 solver 應保存足以恢復動態的 authoritative state；render normal、tangent、bounds、coverage、wrinkle descriptors 等是 derived data，不應反過來冒充物理應力。
- strain 至少應能分別描述 wale、course 與 shear deformation；scalar stretch 可保留作視覺用途，但不能成為唯一 mechanical state。目前 native Vulkan 的 per-vertex stretch 是 legacy-derived scalar cue，僅用於 shader periodic course/wale mean 的視覺權重；沒有經驗證的 SI-unit 或材料校準意義，不可稱為物理 strain/stress，也不可回饋作 constitutive input。
- 依 constitutive model 所需，記錄 deformation gradient、方向性 stretch、stress 或 internal variables。選擇哪些量由模型推導，不預先要求每種模型都保存同一組欄位。
- Geometry、mechanical state、contact state 與 optical shading parameters 應有清楚 ownership／update order；GPU migration 不得造成每粒子同步 readback。
- 由物理 state 輸出到 shader 的量應有定義、單位及取樣時點；例如 wale/course tangent、方向性 strain 與 wrinkle scale，不應以含糊的 `pull` scalar 同時控制所有通道。

## 8. 實作與驗收階段

以下是目標路線，不代表目前已完成或已取得相應材料資料。

| 階段 | 工作 | 完成條件 |
|---|---|---|
| P0. 需求與資料盤點 | 確認固定畫面／互動、產品規格、現有 HTML/native legacy 行為；建立 material metadata schema | 每項欄位有來源、單位、未知狀態；HTML heuristic 均標為 legacy |
| P1. 測量基準 | 建立固定腿模、曲率、環境、伸長及量測流程；收集可取得樣本 | Mechanical 與 optical data 分開；原始資料、校正與 uncertainty 可追溯 |
| P2. 模型 prototype | 對 discrete cloth、continuum shell／FEM 及必要的 yarn／loop offline model 作小型 prototype | 同一資料集下比較擬合、穩定性、mesh／timestep sensitivity、contact 與計算成本 |
| P3. Target CPU reference | 實作選定模型的 CPU reference、SI state、材料參數及 deterministic tests | 量綱一致、基本材料曲線與測量相符；沒有以 HTML 數值相等作為物理通過條件 |
| P4. Contact／garment integration | 整合 skin support、摩擦、雙腿／rise、seams、drag handle 與 skirt contact | 穿透／滑移／接縫誤差有量化界限；拖拉與 release 的響應符合測量趨勢 |
| P5. Optical model | 依 `HOSIERY_DENIER_AND_RENDERING.md` 建立 fiber／yarn／knit／pore／transmission 分層 | 在固定照明、相機、背景、距離與伸長下對實物比較；未量測參數仍標示 uncalibrated |
| P6. Integrated validation | 測試 material、contact、dynamic drape、camera／picking、rendering 與 skirt interaction | 各測試可分別通過；HTML parity 僅對明確固定的 scene／input invariants 驗收 |
| P7. Profiling／optimization | 量測完整 CPU／GPU frame、substep、upload、memory 與 synchronization | 先指出可重現 bottleneck，再選 CPU parallelism、GPU solver 或 shader optimization |
| P8. Release | Android API 31／arm64-v8a APK、NDK／Gradle packaging、Vulkan 1.1 capability gate、資源與 clean-device | 原有平台／部署限制全部維持 |

各階段可在依賴允許時並行；不得因舊 HTML reference 尚未變成可匯入的 golden files，就阻止物理模型設計、prototype 或材料量測。反之，沒有量測資料時也不得把原型參數宣稱為完成校準。

## 9. 測試矩陣

### Mechanical／material

- Wale、course 單軸拉伸；biaxial loading；in-plane shear；bending。
- Load／unload cycles、不同速率及必要的 hold／recovery；比較 hysteresis loop、residual strain 與 recovery time。
- 不同腿圍／曲率及伸長條件下的 fabric force、局部 stretch、滑移與皺褶。
- 對相同材料資料改變 mesh resolution、fixed timestep 與 solver iteration，檢查 convergence／sensitivity。
- 做 dimensional analysis、finite-state checks、energy／stability diagnostics；不得只用 position trajectory 相等來代替材料曲線驗證。

### Contact／interaction

- Leg contact、兩腿 proximity、rise／gusset、seam 與 skirt contact。
- 法向穿透、接觸壓力或其可觀測 proxy、切向 slip、摩擦轉換與 release recovery。
- 保留既有 camera／pointer integration tests；source semantic regression 不得因新 solver 改動而失效。

### Appearance

- 放鬆與受控伸長、正面與斜視角、近／中／遠距離。
- 固定 light source size／direction／spectrum、exposure、color space、camera response、background 與 backing。
- 分開檢查 black dye、fiber reflection、yarn directionality、knit visibility、pore／transmission、skin contact shadow 與 minification／aliasing。
- 以真實樣本作比較；HTML 畫面只作 legacy A/B，不是實物 ground truth。

### Runtime／performance

- 在相同硬體、driver、解析度、視角、模擬步數與畫質下量測 end-to-end frame time、CPU substep、GPU pass、upload bytes、memory 與 synchronization。
- 不得預設 GPU solver 一定比 CPU 好；不得用 FPS、單一 kernel timing 或增加 threads 作為採納證據。
- 所有 Vulkan／GLSL performance optimization 仍須先遵守 `docs/android/IMPLEMENT_PLAN.md` §7–8 與 `docs/android/VULKAN_GL_OPT_GUIDE` 的官方文件核對閘門；重新設計材質模型與 shader micro-optimization 是不同類型的工作，應分開審查。

## 10. Acceptance 與聲明界線

只有在取得有代表性的真實樣本及受控量測，且模型在 mechanical、contact、appearance 與 numerical tests 上達到事先定義的誤差範圍，才可稱為「已校準至該樣本／條件」。若只完成可互動原型，應稱為「物理啟發／未校準模型」，不能稱為真實物理褲襪模擬。

原始 HTML 的 ordinary／rise 150-step captures 是 deterministic legacy repeatability tests；它們只涵蓋各自固定 input sequence 的初始狀態、45-step drag、release 與 settling trajectory。它們不涵蓋一般材料試驗、不同載荷／速率、其他接觸條件、完整穿著姿勢，也不等於 native equivalence 或 physical validation。

原始 capture pairs 可保留在使用者本機，由 streaming comparator 產生 compact diagnostics；不應把上百 MB 原始檔上傳設定成開發新物理模型的前置條件。若要診斷差異，優先提供 field mapping、first mismatch、absolute／relative error、最大誤差與小型樣本。

## 11. 相關文件

- `docs/WORK_PROMPT.txt`：本 branch 的核心工作提示（本輪不修改）。
- `docs/android/IMPLEMENT_PLAN.md`：Android 系統架構、實作順序與驗收 gate。
- `docs/android/IMPLEMENT_DETAIL.md`：Android 函式、資料 owner、runtime schedule 與 legacy source mapping。
- `docs/android/legacy/SILK_REF.md`：`silk.html`／舊 D3D11 source 的描述性 audit；不是 Android implementation，也不是 hosiery constitutive model 規範。
- `docs/android/HOSIERY_DENIER_AND_RENDERING.md`：denier、褲襪實驗、紗線／針織結構與 Android/Vulkan rendering calibration。
- `ref/`：褲襪物理模擬相關論文 PDF 與真實褲襪圖片 PNG/JPG，可隨時用於模型假設、材料／結構線索及外觀研究；研究結果仍須核對樣本與實驗條件，不取代本專案實物量測。
- `docs/android/WORK_STATUS.md`：本 branch 狀態；`docs/WORK_LOG.md`、`docs/LAST_WORK_REPORT.md` 為保留的歷史／核心工作紀錄。
