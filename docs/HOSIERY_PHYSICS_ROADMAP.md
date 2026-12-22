# Hosiery 物理模擬目標與實作路線圖

文件定位：定義本專案 hosiery 的物理目標、材料輸入、模型選型、驗收與實作次序。它與 `docs/HOSIERY_DENIER_AND_RENDERING.md` 分工：本文件處理 mechanical simulation；後者處理 denier、紡織結構、optical appearance 與量測方法。兩者共同優先於 `silk.html` 的歷史 heuristic。  
適用分支：`native-d3d11-dev`。  
狀態：目標與驗收規格；目前採 appearance-driven inference 作為第一輪參數策略，沒有宣稱實物量測校準。即時主候選為 homogenized anisotropic shell；build-time worn-equilibrium bake 與 runtime incremental solver 尚未實作。

## 1. 核心目標

本專案不是把 `silk.html` 的 hosiery solver 逐式翻譯成 C，而是以它提供的身體／服裝場景、幾何起點、拖拉互動與視覺參考為基礎，建立更接近真實世界褲襪的互動式模擬。

最終 hosiery model 必須同時處理：

- **Mechanical response：**wale／course 方向拉伸、shear、彎曲、局部皺褶、載荷傳遞、回彈、循環 hysteresis 與可能的 residual deformation。
- **Body contact：**貼膚、法向支撐、摩擦、滑移、局部 lift、雙腿與 rise／gusset 區域的連續性，以及避免穿透。
- **Garment geometry：**穿著伸長後的 course／wale 方向、loop／yarn 結構、局部 covering 與皺褶尺度；不能只把粒子偏移當成布面應變。
- **Optical appearance：**黑色染色纖維的 absorption／reflection、紗線方向性、針織 loop／pore coverage 與 transmission 必須分開建模，再依尺度聚合至即時 renderer。

最終物理真實度仍以可追溯材料資料、受控測量與實物對照為高證據標準；但本專案不把取得完整 tech pack／實驗室數據設為開始工作的前置條件。第一輪採現有 body geometry + 研究先驗 + 固定條件 runtime 畫面作推估校準，所有猜測標示 VISUAL_PRIOR／LITERATURE_PRIOR／uncalibrated；有實物資料時再更新，而不把猜測偽稱為測量。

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

## 3. 目前 native hosiery 的定位

截至本規格建立時，`src/stocking.c` 的 `silk_stocking_step_cpu_reference` 仍沿用 HTML patch-spring model 的核心結構：held spring 760、release spring 依固定 elastic 設定為 245、coupling 70／110、held damping 34、ordinary／rise release damping 分支，並以 displacement／velocity、one-sided rest-normal constraint、radial／face correction 及 release settling 更新表面。Derived strain 是由局部 tangent-frame ratio 與 load term 組合的 scalar。

`shaders/hosiery.hlsl` 目前仍包含 legacy `baseDensity=0.966`、view-angle coverage、knit／loop／slub／wale modulation，以及手工 strip reflection。這些可作為可執行的視覺與互動起點，但不能證明其力學參數已由 120D 褲襪量測校準。

因此目前的 CPU function 名稱含有 `reference`，只表示可重複執行的程式路徑；**它不是已經驗證的真實 hosiery reference，也不應永久綁定 HTML solver。** 新模型建立後，應保留它作 legacy A/B／regression path，並另立 target-model CPU reference。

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

若尚無真實樣本，資料欄位明確標記 unknown／uncalibrated；以 docs/TIGHTS_SHADER_TO_REAL.md 的 VISUAL_PRIOR／LITERATURE_PRIOR 範圍作第一輪猜測，按固定條件即時畫面調整並保存每次 preset。不要等待量測才開始，也不能把 provisional values 寫成實物參數。可取得的真實數據是後續修正先驗與縮窄範圍的機會，不是第一輪 prototype 的 blocker。

詳細 denier、紡織研究、產品測量與 optical input 請維護於 `docs/HOSIERY_DENIER_AND_RENDERING.md`，避免在兩份文件重複定義。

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
- strain 至少應能分別描述 wale、course 與 shear deformation；scalar stretch 可保留作視覺用途，但不能成為唯一 mechanical state。
- 依 constitutive model 所需，記錄 deformation gradient、方向性 stretch、stress 或 internal variables。選擇哪些量由模型推導，不預先要求每種模型都保存同一組欄位。
- Geometry、mechanical state、contact state 與 optical shading parameters 應有清楚 ownership／update order；GPU migration 不得造成每粒子同步 readback。
- 由物理 state 輸出到 shader 的量應有定義、單位及取樣時點；例如 wale/course tangent、方向性 strain 與 wrinkle scale，不應以含糊的 `pull` scalar 同時控制所有通道。

## 8. Visual inference、worn-equilibrium bake 與實作階段

本專案採「先推估、再以畫面校準」而非「先量完所有材料」的順序。物理模型的變數定義與單位仍須嚴謹；但初始數值可以是可追溯的猜測範圍。參數 provenance、現有 body geometry 推導方式、120D microfibre 弱先驗與第一輪搜尋區間，以 docs/TIGHTS_SHADER_TO_REAL.md §10 為準。

| 階段 | 工作 | 完成條件 |
|---|---|---|
| P0. Scene geometry extraction | 從目前 leg charts、pelvic saddle、rise graph 抽取 body ring circumference、axial path、curvature 與 topology | 所有 length/area ratios 可重現；模型單位未確認前不報告虛構的 cm／Pa |
| P1. Visual/literature priors | 固定 120D／elastic 65 的專案 preset；用褲襪研究給 weak priors，以 VISUAL_PRIOR ranges 建立 zone fit | 每個數值有 provenance、搜尋範圍與低／中／高可信度；不得標成 measured |
| P2. Intrinsic material rest | 由 body-support triangles 與 UV differential 建立 per-element rest metric、zone priors provenance、course/wale basis 與 canonical rise mapping | **Source partial／bake blocked：**metric intermediate／serializer／diagnostic source 已接入；現行 production geometry 的第一個 rise-bridge triangle 產生近零 support area，body metric 不再 positive-definite，故 intrinsic asset 尚不能成功 bake。需先判定 apex zero-area face 的 topology policy；production UCRT64 build、幾何 regression 與 target acceptance pending；不宣稱 garment dressing 完成 |
| P3. Build-time dressing bake | 用 body geometry、intrinsic material metric、anisotropic shell、gravity、contact/friction 與 boundary conditions 求 worn equilibrium，寫 deterministic asset | 收斂／穿透／seam／hash checks 通過；重複 bake 輸出一致 |
| P4. Runtime incremental solver | 載入 worn equilibrium，處理 body pose、drag、local strain、slip/contact、release recovery | 不再執行全局初次 dressing；drag/release 與 pose 連續，contact 不穿透 |
| P5. Optical prior integration | 由局部 strain/RUC lookup 推 projected coverage、pore fraction；分開 transmission/reflection/shadow | 固定條件下對畫面作 visual fit；不把 cover factor 當 visible-light transmittance |
| P6. Visual acceptance | 使用正面／側面／背面／3-4 view、固定 light/camera/background、drag/release frame checkpoints | silhouette、seam、wrinkle、coverage、recovery 逐項記錄；preset 有版本與比較紀錄 |
| P7. Optional measurement refinement | 若日後取得樣本／廠商資料，替換或縮窄 visual/literature prior | 來源、單位、測量條件與 uncertainty 可追溯；保留舊 preset 供 A/B |
| P8. Profiling／release | 量測 CPU/GPU end-to-end 與 build/package | 先證明瓶頸；UCRT／D3D11.1／asset validation 全部通過 |

**2026-12-22 Stage 2 source checkpoint：**目前新增 src/hosiery_intrinsic.c、src/hosiery_intrinsic.h 與 tools/hosiery_intrinsic_bake.c，從現有兩腿 support chart 與 SilkRiseStitchGraph 建立 per-triangle intrinsic metric intermediate；Makefile 將專用 regression 接入 make test，但普通 app/package 不依賴此中介檔。該資料不包含 worn_equilibrium、不產生 worn_rest_v1.bin、沒有 runtime loader。U→course、V→wale 及 lambda midpoint 仍是未校準 VISUAL_PRIOR。因未能在目標 UCRT64 環境跑 production geometry，P2 暫列 source partial，不能標 PASS；P3 quasi-static dressing bake 仍完全 planned。

**2026-12-22 production geometry diagnostic checkpoint：**使用者提供的 item 34176 是 left chart 第一個 rise-bridge triangle；vertex IDs 解碼為 (row 123,column 80)、(row 122,column 80)、(row 115,column 81)。UV determinant 已大於原 guard，但 p0/p2 幾乎重合、support area 約 1.11e-19。以已提供 body metric components 計算，body determinant 約 -4.6566e-10、relative determinant 約 -3.7650e-16；故 code 20 是在後段 rest metric guard 才暴露的分類，不是 zone λ 造成的負 determinant。新 code 40 在 body metric 層明確報告非正定，並輸出 edge lengths／triangle quality／grid coordinate／bridge band context。這輪沒有改 mesh geometry、indices、UV、winding 或 element set；first bridge face 的 zero-area policy 尚待輸出與 topology semantics 共同判斷。目標 UCRT64 尚未實際執行。

### 8.1 Build-time wearing bake

Build-time 是由 make 執行一個 CPU-only bake executable 的 data-generation step，不是 GCC constant folding 或 D3D shader compilation。

1. Bake executable 使用與 runtime 相同的 profile／geometry evaluator，建立 body、two leg charts、pelvic saddle 與 canonical rise graph。
2. 以 zone fit priors 建立 intrinsic material coordinates、course/wale rest metric 與 relaxation lengths；normalized UV 只作 lookup，不直接當物理長度。
3. 建立不穿透 body 的 garment initial placement，沿 zone boundary 逐步施加 negative ease。
4. 以 homogenized anisotropic shell 求 static/quasi-static equilibrium：membrane + shear + bending + gravity + unilateral body contact + friction + waistband/seam/rise constraints；不把整個 garment 焊接在 skin 上。
5. 收斂後計算 normals、tangent frames、prestrain、contact binding、zone fields 與 optical coverage LUT coordinates。
6. 將 intrinsic_material_rest 與 worn_equilibrium 分開序列化，做 read-back validation，再由 package 複製至 runtime data directory。

**幾何／狀態界線：**這個計畫不是「保持一個鬆垮的幾何不動，只把 shader 或纖維資料拉伸到 skin 上」。mesh topology、vertex identity 與 triangle connectivity 可以固定，但 build-time dressing solve 必須更新 garment vertex positions，求出穿著平衡下的形狀、方向性 prestrain、接觸／滑移 binding 等狀態；否則沒有真正得到 worn equilibrium。Runtime 不重跑全局 dressing solve，也不重建 topology，但 body pose、drag 與 contact 仍可能更新現有 vertices 的 positions。Fiber／reflection／coverage 等 optical quantities 是由材料結構與局部 deformation state 另行推導／校準的 render data，不是以 shader 位移替代 garment geometry。未建模的腳掌不在這張目前的 stocking surface 中，也不應用推測的 foot geometry 補出。

Runtime 只載入 bake asset 並由 worn_equilibrium 初始化位置；不重新執行全局 dressing solve。但仍需以每個 fixed step 處理 body pose、drag handle、local incremental strain、normal contact、friction/slip、skin collision 與 recovery。若將 runtime 描述成完全沒有 contact／pose，只剩一個 stretch scalar，會漏掉身體移動時必需的約束。

### 8.2 Runtime scene integration prerequisite

目前 silk_scene_build_geometry 會在啟動時建立 stocking charts 與 rise graph，silk_body_pose_initialize 會複製 stocking bind rest positions。因此最終 runtime loader 順序必須是：建立 body/skin/collider geometry → 載入 baked stocking geometry／rise topology 與兩種 rest state → 驗證 hash/topology → 再執行 body-pose initialize → renderer initialize。否則 pose system 會捕捉錯誤的 bind baseline。

為避免 runtime 重複建置已 baked 的 hosiery geometry，正式整合時應把 scene build 拆成 non-hosiery geometry owner 與 baked hosiery asset owner；初期可用現有 scene builder 作 staging comparison，但那不是最終的 startup optimization。

### 8.3 獨立 CPU garment-recovery diagnostic（2026-12-22）

新增 tests/regarment.c、tests/regarment.exe 的 Makefile target 與 scripts/build.sh recover 模式。此工具直接使用既有 profile／stocking geometry／rise-stitch builders，建立自己的 SilkRegarmentFit 暫存 owner；不改正式 scene、renderer、shader 或 mesh topology，也不讀取尚未成功 bake 的 intrinsic_rest_v1.bin。

第一版 source 範圍：

- R0：建立左右 support stocking charts 與 rise graph；保存 geometry／preset hash。
- R1：六區 course／wale lambda VISUAL_PRIOR、手動 CLI override、完整環列／縱列 POM。
- R2：逐三角形計算 body metric 與 rest metric，包含 off-diagonal shear term；輸出 UV／body／rest determinant、support quality、triangle indices 與 rise band mapping。Invalid elements 保留在 diagnostics，並不修補或刪除。
- R3：ordinary leg charts 的 provisional 2D atlas，以共享邊長作 iterative relaxation（目前 algorithm ID `regarment-cpu-atlas-v3`（未計算的 metric fields 以 NaN 表示）；端點校正方向已核對），報告 edge residual 與依 source UV orientation 計算的 inverted triangles；這只是近似展開，不等於完整 constrained isometric unfolding。
- 輸出 report／preset／POM／metrics CSV 與 worn／rest-atlas SVG。

CLI 另支援 `--preset FILE` 從上一輪的 schema-1／`regarment-cpu-atlas-v3` `preset.csv` 載入六區 `lambda_course`／`lambda_wale`，並可在其後以 `--set-zone` 局部覆寫；這形成可重複的人工參數回饋路徑。預設報告／CSV／SVG 輸出位置為 `tests/regarment/`，候選版本可用 `--out DIRECTORY` 分開保存。repository 已保存 candidate_01/run01 與 candidate_02/run01 的實際輸出，見 §§8.3.2–8.3.3；candidate_03 新增輸入 preset，並擴大 recovery-only course-lambda parser guard，尚未在 Windows／MSYS2 UCRT64 重建或重跑，因此不代表 R0–R3 acceptance PASS。它不進入一般 debug regression prerequisites 或 release package。P2 intrinsic asset 仍因既有 rise-bridge geometry failure 而 blocked；P3 shell dressing bake、gravity、bending、contact/friction、worn-equilibrium asset 與 runtime incremental solver 仍未實作。R4 D3D11 UI 與 R5 商品照片視覺校準亦未實作。

材料文獻與 measurement limitations 集中見 docs/GARMENT_RECOVER.md §2.4 與 §10。特別注意：literature data 是特定 yarn／knit construction 的試驗結果，不可直接當成本產品 120D 的係數；ISO 20932-1 strip test 也不取代 biaxial、shear 或 bending characterization。

### 8.3.1 商品照片導向的第一輪平放比例候選（2026-12-22）

目標圖 `ref/8447658270157-1.png` 現已可由 repository 直接讀取。第一輪先將其視為平放外觀參考，對普通腿筒以 `(relaxed circumference / 2) / relaxed axial length` 作為 dimensionless width-to-length proxy；`1/2` 代表圓筒前後兩層疊合的理想化寬度，不代表完整裁片寬度。照片上單腿比例暫以人工視覺估計 0.16–0.18，沒有做 pixel segmentation 或尺寸標定。

`tests/regarment/target_8447658270157-1_candidate_01.csv` 將六區 course lambda 暫調為 1.28／1.78／1.72／1.75／1.88／1.84，wale lambda 暫調為 1.045／1.055／1.065／1.080／1.120／1.075（依 ankle、calf、knee、upper thigh、seat/rise、waistband 排列）。由現有 POM CSV 得到的 pre-run 一階估算為：平均 relaxed circumference 1.55065→1.04924 model units，平放寬度／軸長 proxy 0.2616→0.1744。所有候選值仍是 VISUAL_PRIOR；這不是物理校準。

候選只針對普通腿筒比例。現有 POM 的完整 U rings 止於 saddle start row，rise／panty 尚未取得完整展開，因此不能宣稱整件平放輪廓已匹配。應以隔離的輸出目錄執行候選，逐高度檢查 CSV 與 SVG，再調整 zone lambda；既有 baseline 不得覆寫。

Preset round-trip 同步保存六區的 course／wale min/max 欄位，使下一輪輸出不會把新的 lambda 值搭配舊搜尋範圍。這些 min/max 是可追溯 metadata，不是目前 metric builder 的 clipping bounds，也沒有自動 search／optimizer。

### 8.3.2 candidate_01 run01 read-back（2026-12-22）

repository 已包含 `tests/regarment/target_8447658270157-1_candidate_01_run01/` 的完整輸出。讀取其 `report.txt`、`pom.csv`、`axial_pom.csv` 與 `preset.csv` 後，得到普通腿筒平均數值：

| 指標 | 左側 | 右側 |
|---|---:|---:|
| Mean relaxed circumference | 1.048282179 | 1.050187083 |
| Mean relaxed axial length | 2.997364167 | 3.017884641 |
| Idealized half-circumference／axial-length proxy | 0.174867 | 0.173994 |
| Valid／total metric elements | 34,960／34,976 | 34,960／34,976 |
| Invalid rise-bridge elements | 16 | 16 |
| Atlas inverted triangles | 1 | 0 |

兩側 proxy 都落在照片人工估計的 0.16–0.18 範圍內，因此保留 candidate_01 的六區 lambda，不以進一步縮窄腿筒平均值作為本輪目標。這個 proxy 是完整 U-ring circumference 與完整 V-column axial length 的平均值之比；只涵蓋 saddle start row 以下，不含完整 panty／seat／gusset／rise 裁片。

Atlas edge residual mean/RMS/max 分別為 left 1.567%／2.757%／26.604%、right 1.421%／2.650%／26.767%。平均值不高，但局部最大 residual 仍大，且左 atlas 有一個 inverted triangle；不能把目前 atlas 視為已達幾何展開驗收。Invalid metric element 均位於 rise bridge；本輪不放寬 determinant guard、不刪面、不改 topology。

`tests/regarment.c` 的 report writer 已增加無量綱 ordinary-leg proxy 輸出，公式為 `0.5 * mean relaxed circumference / mean relaxed axial length`。此修改僅影響下一次執行產生的 report text，不回寫或偽造既有 run01 報告。當前工作環境無 UCRT64 toolchain，修改後 source 未編譯／執行；既有 run01 是 repository 中既存的 candidate output，不代表新 report line 已經由 binary 驗證。

目前正確決策是保留 candidate_01 作普通腿筒基準，先補足 rise／panty panel mapping、完整 garment atlas 與局部幾何品質診斷，再做整件照片比對。不得把 0.174 的腿筒平均 proxy 外推成整件褲襪的 flat silhouette。

### 8.3.3 candidate_02 run01 實際輸出回讀（2026-12-22）

repository 現在包含 tests/regarment/target_8447658270157-1_candidate_02_run01/。讀取實際 report／preset／POM／axial POM／metrics 後，ordinary-leg 指標如下：

| 指標 | left | right |
|---|---:|---:|
| Mean relaxed circumference | 1.068361345 | 1.071936438 |
| Mean relaxed axial length | 2.997364167 | 3.017884641 |
| Idealized half-circumference／axial-length proxy | 0.178216807 | 0.177597318 |
| Metric valid／total | 34,962／34,976 | 34,961／34,976 |
| Invalid rise-bridge elements | 14 | 15 |
| Ill-conditioned positive metrics | 2 | 1 |
| Atlas inverted triangles | 1 | 0 |
| Edge residual mean／RMS／max | 1.604%／2.784%／25.510% | 1.436%／2.632%／25.346% |

實際 row POM 的 half-circumference max/min 為 1.575／1.554。這顯示 candidate_02 的 mean proxy 不能描述高度方向的寬度 profile；腿筒上段仍比最窄 row 寬約 55–57%。因此下一輪將針對 seat/rise 起始附近的 course parameter 作單變量試驗。

metrics.csv 顯示兩側 element 34176 均因 body-metric-not-positive-definite 失敗；support area 約 1.1117e-19，body metric determinant 約 -4.6566e-10。這是 rise-bridge support geometry degeneracy，並非 lambda 可校正的材料問題。invalid elements 仍保留，不修改 topology／winding，也不放寬 metric guard。

### 8.3.4 candidate_03 seat／rise course profile trial（2026-12-22）

新增 tests/regarment/target_8447658270157-1_candidate_03.csv。本輪只把 seat_rise.lambda_course 由 2.00 改為 2.90；其他五區 course 值與所有 wale 值沿用 candidate_02。此隔離變因讓 profile 變化可歸因於上段環向 rest metric，而非同時改動縱向軸長。

Course parser ceiling 在 recovery-only tests/regarment.c 中由 2.0 放寬至 3.5（wale 仍為 2.0），以允許這個候選值。這只是 CLI search guard，不代表材料可達的 stretch 上限；2.90 對應約 65.5% derived negative ease，仍是高度不確定的 VISUAL_PRIOR，不是實測係數。沒有修改 production geometry、solver、renderer、HLSL 或 runtime。

以 candidate_02/run01 的逐列 POM、舊 row lambda 與 candidate_03 新 course interpolation 作第一階估算，left/right flat-width max/min 約為 1.198／1.181、mean flat width 約為 0.509019／0.511449 model units，沿用 run01 axial mean 後的 ordinary-leg proxy 約 0.169822／0.169473。這不是 candidate_03 CLI 結果；必須實際執行後以新的 POM、metrics 與 SVG 取代此估算。

執行命令：

```sh
REGARMENT_ARGS='--preset tests/regarment/target_8447658270157-1_candidate_03.csv --out tests/regarment/target_8447658270157-1_candidate_03_run01' bash scripts/build.sh recover
```

目前尚未生成 candidate_03_run01。完整 panty／seat／gusset／rise mapping、像素分割、尺寸標定與 P3 dressing solve 仍未完成，因此不作整件褲襪輪廓已匹配的結論。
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
- 所有 HLSL／D3D11 performance optimization 仍須先遵守 `IMPLEMENT_PLAN.md` §8.4 的官方文件核對閘門；重新設計材質模型與 shader micro-optimization 是不同類型的工作，應分開審查。

## 10. Acceptance 與聲明界線

只有在取得有代表性的真實樣本及受控量測，且模型在 mechanical、contact、appearance 與 numerical tests 上達到事先定義的誤差範圍，才可稱為「已校準至該樣本／條件」。以現有 body geometry、研究先驗與實機畫面建立的 VISUAL_PRIOR 即使成功擬合，也只能稱為「視覺推估／未實測校準模型」；不可稱為已測得真實材料常數或已驗證的真實物理褲襪模擬。

原始 HTML 的 ordinary／rise 150-step captures 是 deterministic legacy repeatability tests；它們只涵蓋各自固定 input sequence 的初始狀態、45-step drag、release 與 settling trajectory。它們不涵蓋一般材料試驗、不同載荷／速率、其他接觸條件、完整穿著姿勢，也不等於 native equivalence 或 physical validation。

原始 capture pairs 可保留在使用者本機，由 streaming comparator 產生 compact diagnostics；不應把上百 MB 原始檔上傳設定成開發新物理模型的前置條件。若要診斷差異，優先提供 field mapping、first mismatch、absolute／relative error、最大誤差與小型樣本。

## 11. 相關文件

- `docs/WORK_PROMPT.txt`：本專案最低限度目標與不可回歸限制。
- `docs/IMPLEMENT_PLAN.md`：系統架構、實作順序與驗收 gate。
- `docs/IMPLEMENT_DETAIL.md`：既有函式、資料 owner、runtime schedule 與 legacy source mapping。
- `docs/SILK_REF.md`：`silk.html` 的描述性 source audit；不再作為 hosiery constitutive model 的規範。
- `docs/HOSIERY_DENIER_AND_RENDERING.md`：denier、褲襪實驗、紗線／針織結構與 rendering calibration。
- docs/TIGHTS_SHADER_TO_REAL.md：target worn-garment model、visual-prior parameter ranges 與 build-time pre-dressing bake 規格。
- `docs/WORK_STATUS.md`、`docs/WORK_LOG.md`、`docs/LAST_WORK_REPORT.md`：目前狀態、決策歷史與本輪報告。
