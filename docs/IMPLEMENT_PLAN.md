# Native D3D11 移植計畫（概括與索引）

文件職責：定義目標、固定範圍、架構、實作順序與驗收閘門；不保存逐次 source-change 日誌或最新測試數字。  
目標 branch：`native-d3d11-dev`（由 `main` 建立）。  
物理目標與模型規範：`docs/HOSIERY_PHYSICS_ROADMAP.md`；紡織／光學證據：`docs/HOSIERY_DENIER_AND_RENDERING.md`。`silk.html` 與 `docs/SILK_REF.md` 是場景及 legacy 行為參考，不是物理模型權威。進度見 `docs/WORK_STATUS.md`，變更歷史見 `docs/WORK_LOG.md`，函式／資料契約見 `docs/IMPLEMENT_DETAIL.md`。

## 1. 目的與驗收定義

本專案以 silk.html 的預設場景、身體／服裝幾何與互動為起點，建立更接近真實世界 hosiery 的純 C、Windows Direct3D 11.1（Feature Level 11_1）互動式模擬。主要成果是可信的褲襪力學反應、body contact、garment geometry、optical appearance，以及能在目標平台即時運行的整合系統；不是對 HTML 的內部演算法逐式移植。

驗收分成互相獨立、不可互相冒充的軌道：

1. **Scene／interaction contract：**固定場景、服裝範圍、nearest-hit picking、drag handle、camera yaw／pitch、右鍵 pan、wheel zoom 等明確要求必須維持 deterministic regression。
2. **Mechanical validation：**若有真實量測，以方向性 stress–strain、shear／bending、cyclic recovery／hysteresis、contact／friction 與殘餘變形驗證；在資料尚未取得時，第一輪使用現有 body geometry、褲襪研究 priors 與 fixed-condition runtime captures 建立 VISUAL_PRIOR，明確標示未校準，不能將畫面擬合宣稱為實物測量。不可用 HTML trajectory 相等代替。
3. **Optical／appearance validation：**先在固定 body pose／曲率、相機、光源、背景與 color management 下比較 runtime silhouette、coverage appearance、reflection、transmission proxy、wrinkle／knit scale 及皮膚接觸效果；若取得實物樣本，再追加受控樣本比較。
4. **Numerical validation：**檢查量綱、有限值、碰撞、穩定性、mesh／timestep sensitivity、convergence、state ownership 與 regression。CPU reference 對應所選 target model，不必重現 HTML solver。
5. **Performance validation：**同一硬體／driver／場景／輸入／畫質下量測 end-to-end frame time、CPU substep、GPU pass、memory 與 synchronization；不能以「使用 GPU」或「增加執行緒」作為改善證明。
6. **Legacy compatibility：**HTML 的 geometry、預設畫面與原有互動可作 A/B／source regression；只對明確指定需保留的可見行為要求相容，不要求新物理模型逐步複製 HTML 內部 state。

本 branch 起始於 `main`，不含 foundation branch 的原生程式碼。本文及 `IMPLEMENT_DETAIL.md` 是實作規格，不表示相關模組已經存在或通過編譯。物理模型、量測和校準狀態另見 HOSIERY_PHYSICS_ROADMAP；不得把 proposed model 或待測參數寫成已完成實作。

## 2. 權威來源與衝突處理

規格優先序如下：

1. 使用者明確固定的 scope、互動／場景契約及本計畫列出的平台硬限制。
2. `docs/HOSIERY_PHYSICS_ROADMAP.md`：hosiery mechanical model 的目標、材料輸入、候選模型、驗收與聲明界線。
3. `docs/HOSIERY_DENIER_AND_RENDERING.md`：紡織實驗、denier／yarn construction、optical appearance 與校準資料的證據。
4. 經核實的研究、現有幾何與固定條件 runtime appearance inference；可取得的真實樣本、供應商規格及受控力學／光學量測用於後續替換／縮窄先驗。缺資料時明確標示 unknown／uncalibrated，不把猜測稱為測量。
5. 本 branch 的 `silk.html` 與 `docs/SILK_REF.md`：場景、幾何、拓樸、互動和舊 solver／shader 的實際行為證據；不具備覆蓋物理目標的權力。
6. `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`：依上述目標定義架構、ownership、runtime order 與實作規格。若舊章節仍寫有 HTML equivalence gate，按本次物理目標修訂與 HOSIERY_PHYSICS_ROADMAP 解讀。
7. foundation branch 的文件／native source 只作歷史設計、資料 layout、測試及建置經驗參考；不能視為本 branch 現況或自動採用的目標模型。
8. 命名、排版與平台官方文件規範依各自文件及 Microsoft 官方文件執行。

每一項偏離 HTML 的改動應標示為「物理模型改進」、「視覺模型改進」、「專案互動覆寫」或「平台實作差異」，說明依據、測試與未解風險。不得把新模型說成 HTML 原有行為，也不得因 HTML 不具備某項物理行為而禁止採用經驗證的模型。

## 3. 固定功能範圍

### 3.1 必須保留

- 原始 body、leg、pelvic saddle、briefs、stocking、預設 skirt、hem／waist support 等構成預設畫面的必要幾何及 shader。
- 單色墨黑絲襪，固定 120D；原始 elastic 預設為 65，專案固定保留 65。
- 原始預設短裙樣式、褶皺、wool 外觀及必要的裙擺支撐／碰撞／動態下垂。
- 左鍵命中可見絲襪表面後建立普通 leg patch 或 rise stitch patch，拖拉後能伸展、回復及更新材質。
- 左鍵命中可見外裙面時可建立獨立 skirt-drag handle 並拖拉局部裙料；腰頭及 hem-facing surface 保持不可抓取，且不得重用 STOCKING_DRAG owner 或 hosiery solver state。
- 左鍵拖曳空白區域旋轉 camera yaw/pitch。
- 右鍵按住並移動時，沿 camera screen-right 與 screen-up 平移焦點／視角。
- 遮擋面阻止從皮膚、briefs 或其他前景表面穿透拾取背後絲襪。
- 透明絲襪的 alpha blending、depth test、depth-write disabled、雙面繪製及遠近腿排序。
- 完整的絲襪 coverage 與必要的 garment/skin contact shading；不能把完整紗線遮蔽與 tear-only damage mask 混為一談。

### 3.2 明確排除

- 背景音樂、music controls、音樂下載／解碼路徑。
- 手、手指、手套、袖口或以手模型作為拖拉條件的任何 mesh。
- 設定列表、衣料／顏色／denier／elastic 選單與 swatches；所有指定參數固定在程式設定，不提供使用者選單。
- tear、hole、frayed yarn、gradient damage、undo、repair、rip pulse 及只為破損服務的 shader／texture channels。
- HTML 不屬於預設畫面的其他 wardrobe、魚網、蕾絲、tartan 或替代服裝。
- 原始右鍵 orbit 行為；它被專案要求的右鍵 pan 取代。
- 不在需求內的任意 garment grabbing 或其他未指定服裝互動；僅允許 §3.1 明列的可見外裙面抓取。額外 UI、自由換材質、照片／模型替代資產或未經證明的額外物理效果仍排除。

非音樂 cloth sound effects 與背景音樂在來源中是不同路徑；本次可視覺移植的最低範圍不要求音效，先不建立音訊子系統，避免擴大目標。若日後要求音效，應獨立提出，不得把 rip cue 帶回本專案。

## 4. 原始頁面參數與物理意義界線

- `silk.html` 的原始設定為 denier 20、elastic 65、skirt 0；本專案將 denier 固定覆寫為 120，elastic 與預設短裙維持 65／0。
- 120D 是紗線線密度標稱，不代表布料厚度、opacity、porosity、fiber diameter 或 optical transmission。來源 shader 的 `base = 0.246 + 0.0060 × denier` 在 120D 得到 0.966；此值只是一項 empirical visual term，不是物理覆蓋率或 alpha 校準結果。
- 不得只由 120D 推定單絲數、DPF、紗線結構、針織密度、孔隙率或光學常數。HTML material shader 僅保留為 legacy A/B baseline；第一輪目標模型以褲襪研究先驗、現有 body geometry 與固定條件 runtime 畫面推估，不需要先取得可追溯樣本或受控量測，也不需先證明與 HTML shader 等價。
- 固定參數、SI 換算與 shader 欄位契約見 `IMPLEMENT_DETAIL.md` §§0.3、7.10.4；研究證據與校準限制集中於 `HOSIERY_DENIER_AND_RENDERING.md`。預設短裙 wool tile 的生成常數與演算法見 `IMPLEMENT_DETAIL.md` §7.2.1。

## 5. 系統架構

架構分成 platform、scene data、simulation、renderer/resource、diagnostics/build 五層。模組邊界依資料擁有權與相依方向劃分，不為追求層數而拆分。

| 子系統 | 建議模組 | 擁有資料／責任 |
|---|---|---|
| Win32 application | `src/main.c`、`src/win32_app.c` | Window、message pump、pointer capture、resize、QPC frame clock、shutdown |
| Core types/math | `src/silk_types.h`、`src/math.c` | 對齊 C/HLSL 的型別、向量／矩陣／曲線數學、有限值檢查 |
| Scene/geometry | `src/scene.c`、`src/geometry.c` | profile、body、legs、briefs、stockings、rise、skirt rest geometry、colliders |
| Jobs | `src/jobs.c`、`src/jobs.h` | 專案核心 CPU execution pool；以 synchronous fork-join ranges 支援 scene、solver 的獨立 CPU 工作與 render-data preparation；D3D11 immediate context 不交給 workers |
| Stocking simulation | `src/stocking.c`、`src/stocking.h` | patch、stitch、drag target、CPU reference、stretch、collision |
| Skirt simulation | `src/skirt.c`、`src/skirt.h` | 固定預設裙型、rest/prev/pos、PBD constraints、wind、hull contact、render mapping |
| Camera/input | `src/camera.c`、`src/renderer_pick.c` | 無限 yaw/pitch orientation、camera basis、pan、nearest-hit picking |
| Renderer | `src/renderer.c`、`src/renderer_draw.c` | D3D11 device/context/swap chain、buffers、passes、states、present |
| Resources | `src/resources.c`、`src/wool.c` | WIC textures、預設 wool tile、資源檢查及釋放 |
| Shader build | `tools/shadercheck.c`、`shaders/*.hlsl` | HLSL entry compilation、diagnostics、CSO staging |
| Diagnostics | `src/debug.c`、`tests/*` | Compile-time debug instrumentation、log、CPU/GPU timing、test fixtures |
| Hosiery intrinsic metric（Stage 2 partial） | `src/hosiery_intrinsic.c`、`src/hosiery_intrinsic.h`、`tools/hosiery_intrinsic_bake.c` | 從兩側現有 support charts 與 canonical rise graph 建立 per-triangle intrinsic metric intermediate；CPU-only，不連結 D3D11／renderer |
| Hosiery dressing bake（Stage 3 planned） | `tools/hosiery_bake.c`（future） | 共用 body geometry／target shell-contact solver 產生 deterministic worn-equilibrium asset；目前尚未實作 |
| Build/package | `scripts/build.sh`、`Makefile` | debug/release/clean、bake asset generation、shader precompile、static link、deployment audit |


C 程式模組在 build time 編譯並靜態 link 進單一 executable；不設計 LoadLibrary plugin 或執行時 C/DLL module discovery。Hosiery 的 build-time data generation 分成兩個階段：目前 Stage 2 的 `hosiery_intrinsic_bake.exe` 只生成 `build/hosiery/intrinsic_rest_v1.bin` 作為 metric/topology intermediate，僅由 `make test` 建置與驗證，不進 `dist/`、不由 runtime 載入，也不阻擋一般 app/package build；未來 Stage 3 才由獨立 `hosiery_bake.exe` 求 quasi-static worn equilibrium 並產生 `worn_rest_v1.bin`。兩者都是 CPU-only data generation，不是 C compiler optimization、shader compiler 或 runtime plugin。Runtime 只載入 executable 旁 shader/ 的 CSO 與 textures/ 的必要 image assets。HTML 中的 Data URI skin images 必須在 asset preparation 階段抽出原始 bytes；程序式 wool、dynamic edge texture 與 per-leg yarn shadow target 則分別由 CPU generator 或 GPU pass 建立，不是磁碟貼圖。逐檔 manifest、WIC decode、CSO binary read 與 ABI validation 細節見 IMPLEMENT_DETAIL §§7.1.1–7.1.3、7.5.1。

此清單是目標組織，不表示目前 repository 已有這些檔案。命名遵守 `docs/NAMING_CONVENTIONS.md`；新 C 函式採 `silk_<module>_<verb>_<object>`，型別採 `SilkPascalCase`，變數採 `lower_snake_case`，巨集採 `SILK_UPPER_SNAKE_CASE`。

## 6. 建置、部署與平台硬限制

- 唯一建置入口：`scripts/build.sh debug`、`scripts/build.sh release`、`scripts/build.sh clean`。
- 使用 MinGW-w64 UCRT toolchain；最終 exe 不得匯入 MSYS2 runtime DLL。需檢查實際 PE import table，不能只因使用 `-static` 就宣稱獨立。
- D3D device 建立必須明確取得 Feature Level 11_1；若系統不支援，顯示可定位錯誤並停止，不可靜默降低要求。
- HLSL 在 build time 編譯為 DXBC CSO；runtime 只載入 CSO，不讀取 HLSL。CSO 是可攜 DXBC，不是目標 GPU 最終 ISA；driver 可能仍執行硬體專屬轉換。
- 可執行檔旁 runtime shader 目錄固定為單數 `shader/`；source HLSL 目錄固定為複數 `shaders/`；貼圖位於執行檔旁 `textures/`。
- release package 應只包含 exe、所需 CSO、必要 textures、版本化 hosiery worn-equilibrium data 及明確允許的 runtime data。Bake executable 不進 dist；禁止依賴建置機的工作目錄或 MSYS2 路徑。
- Debug／Release package 都須由同一 preset／profile/topology hash 生成 bake asset；bake 或 asset validation 失敗即停止 package，不可在 Release 靜默改跑 runtime dressing fallback。Runtime data 建議放在 exe sibling hosiery/，例如 hosiery/worn_rest_v1.bin。
- 所有 API failure 應記錄 API／階段／HRESULT 或 Win32 error；device lost 另取得 `GetDeviceRemovedReason`。部分初始化失敗必須釋放已取得的 COM／heap 資源。

## 7. Frame、simulation 與資料流

使用 QPC 取得 display dt，將 dt 限制在 [0, 0.055] 秒，再累積 fixed-step accumulator；來源 simulation step 固定為 1/90 秒。必須把一個 display frame 拆成三個責任區段，不可把 display-clock 更新誤作 fixed-step solver：

1. **Display-frame pre-step。** 處理已併入 app state 的 pointer／camera input，更新 camera；依來源順序以 display dt 呼叫 reflex／pose 更新。原始 `silk.html` 的 `tickReflex(dt)` 在 accumulator 與 fixed-step loop 之前執行，`setLegPose` 會更新 leg rest/current geometry、pose-aware collider row centers、normal、bounds 與 rise normal seam。這不是每個 1/90 s substep 各執行一次的工作；若 native 改用 fixed-step pose clock，必須視為時間語意變更並加入對照測試。
2. **每個 fixed substep 的有序 transaction。**
   1. 清除本 substep transient skirt-hull contact。
   2. 執行 stocking `physics(step)`：由同一 substep 的舊 displacement／velocity state 求鄰接耦合，更新 spring／damping 與 node state，再依來源次序執行 one-sided constraint、own／peer radial projection、普通 patch face correction 或 rise canonical-copy 更新；碰撞修正完成後，對符合高度條件的 patch nodes deposit contact。
   3. 執行 skirt `drape.step(step, ...)`，讀取剛完成的同一 substep contact field。
   4. 扣除 accumulator。
3. **Post-substep render preparation。** 全部 fixed steps 完成後只 flush 一次 dirty skirt render mesh；接著更新 body swing transform／world matrix、活動 patch 的 strain 與 derived normals／seams／bounds、camera／shader inputs 及 yarn-shadow dirty state，最後提交 render passes 與 Present。

一個 render frame 可執行零個、一個或多個 substeps。當本 frame 沒有 substep 時，不清 contact、不執行 stocking／skirt solver；仍可更新 display-clock reflex、camera 與 render-only state。當有多個 substeps 時，contact field 每個 substep 都重新 clear／deposit，而 skirt render mapping、panel separation、normal rebuild、hem／waist update 只在最後一次 substep 後 flush。來源 wind phase 以 display clock 取樣，再映射到各 fixed substep；不可因低 frame rate 而拉長 gust cycle。

初始化依賴順序：immutable math/profile lookup → body／leg skin 與 hosiery charts 的獨立建置 → rise canonical stitch topology → pelvic saddle → fitted briefs → skirt collision hull → fitted skirt rest geometry／simulation mapping → pose rows、leg colliders 與 render attributes → scene completeness validation。只有在輸入已完成、write set 不相交且有明確 barrier 時才可平行工作；GPU resource creation／renderer initialization 必須等待 CPU scene validation 成功。

每份 dynamic solver state 只能有一個 authoritative owner。目前 legacy integration 由 CPU 擁有 stocking、contact field、skirt、pose/reflex 與 picking proxy；GPU 負責 render／shadow。未來 target model 可依 profiling 選擇 CPU 或 GPU authoritative owner；若選擇 GPU solver，必須連同 contact reduction、skirt solver、derived geometry 與 picking 對應一併設計，不能靠每粒子同步 readback 拼接 CPU/GPU solver。

## 8. CPU／GPU 分工與侵略性最佳化政策

### 8.1 建立兩種不同用途的 reference

1. **Legacy HTML reference：**保留 HTML 原始 solver／shader 輸出、150-step ordinary／rise trajectories 及對照工具，用於理解舊行為、scene／interaction regression 與 A/B 分析。它不是物理真值，也不是新 solver 或材質改進的前置 freeze gate。
2. **Target-model CPU reference：**依 HOSIERY_PHYSICS_ROADMAP 選定的 constitutive model 建立清晰、可測試的 CPU implementation；用於候選 solver、parallel／GPU execution 與 numerical regression 的比較。其 state、單位及測試輸入由 target model 定義，不必沿用 HTML patch layout 或每一步 trajectory。

任何數值比較都必須標明比較對象及目的：HTML-vs-HTML repeatability、HTML-vs-native legacy compatibility、target-model CPU-vs-candidate numerical consistency、或 simulation-vs-measured material response。這四者不得混稱為「equivalence」。

### 8.2 候選優化與採納順序

所有候選先由 end-to-end profiling 證明瓶頸，再按下列順序評估：

1. **Immutable precompute／資料重用。** Profile、lookup、topology、canonical stitch graph、render-to-simulation mapping、collider samples 與固定 procedural assets 在初始化建立並重用。
2. **安全 CPU parallelism。** 先處理 disjoint output ranges；對共享節點、共享頂點 reduction、in-place constraints 與 source-order dependency 保留明確 barrier 或 serial phase。
3. **Dirty resource updates。** 靜態資源只建立／上傳一次；動態 geometry、shadow 與 auxiliary pass 依 owner、version 與 dirty state 更新。
4. **Renderer／shader。** HTML material 只作 legacy A/B baseline；目標材質依 HOSIERY_DENIER_AND_RENDERING 的實物／光學輸入設計。逐項量測 pixel footprint、ALU、texture bandwidth、register pressure 及 render-target traffic。任何 HLSL／D3D11 performance optimization 先通過 §8.4 的文件核對閘門。
5. **Simulation GPU migration。** 只有 CPU solver 被證明是 end-to-end bottleneck，且可避免每個 substep 的同步 readback 時才評估；必須完整設計 stocking、contact reduction、skirt、derived geometry 與 picking 的 authoritative ownership。

每個 solver execution candidate 均須保留所選 target model 的 CPU reference，以相同材料參數與輸入比較 state、constraint／contact residual 及 numerical error；再比較畫面、CPU／GPU timing、memory 與同步成本。物理模型候選則應用相同實物量測與邊界條件比較擬合能力，不要求複製 legacy HTML state。單一 kernel 變快、FPS 上升或增加 threads 均不足以採納。

編譯器 optimization flags、Debug／Release test policy 與 shader checker 的建置依賴，集中規定於 `IMPLEMENT_DETAIL.md` §10；不在此重述。

### 8.3 必須先證明再採用的優化

以下 in-place ordering 與 wavefront 條件描述的是目前 HTML-derived legacy solver；若 target constitutive model 改變，必須依新模型的 energy／constraint／contact dependencies 重新分析，不能把舊 solver scheduling 契約當作新模型的物理要求。

- 原始普通 stocking patch 先讀鄰接位移，再更新節點；直接原地多執行緒寫會讀到部分新狀態。需 ping-pong 或相依排程。
- Rise stitch 共用跨 UV chart representatives；不能單純按左右腿各自 dispatch。
- Face-interior correction 在每 face 內有 AB、AC、AD、ABD、ACD 次序，face 間又有共享 vertices 的依賴。可使用 vertex-disjoint wavefront，但 wave 順序需與來源 row-major dependency 一致並有 barrier。
- Skirt constraints 是三輪 sequential in-place PBD，奇數輪反向 edge order；普通 Jacobi 同時更新會改變結果。未有每步對照前不可替換。
- CPU/GPU 混合時避免每粒子 readback；由單一 solver 擁有 authoritative state。
- D3D11 immediate context 不可由多執行緒無同步地同時呼叫。Deferred context／command lists 必須先測試 driver feature、記憶體與實際收益。
- 「減少指令」、「增加 threads」、「提高 shader complexity」不是可量化優化；必須記錄前後 build hash、硬體、driver、場景、影像條件及量測分布。

### 8.4 Direct3D 11.1 執行模型、HLSL 前置閘門與同步界線

**HLSL／D3D11 shader optimization 前置閘門：**凡開始規劃、評估、選擇或實作任何 HLSL／D3D11 shader optimization 前，先完整閱讀 `docs/D3D_11_1_OPT_GUIDE`。該文件只作快速記憶與風險索引，不是規範性 API 文件，也不是效能保證；涉及 API、Feature Level、Shader Model、resource binding、同步語意或 feature support 的主張，必須回查對應版本的 Microsoft 官方文件。效能假說須標示硬體／driver／compiler／場景條件並實測；完成 HLSL 相關工作時同步維護該指南。未通過此閘門，不開始 shader optimization。

- Feature Level 11_1 是本專案必要目標，不等於可使用任意較新 shader feature。HLSL entrypoint、resource binding、thread-group size 與 UAV 操作必須符合實際編譯 target/profile 及 D3D11.1 API 限制。
- D3D11 immediate context 由 renderer-owning thread 序列化提交；不得假設它是可由任意 worker thread 同時呼叫的 concurrent command queue。CPU jobs 可準備資料，但不能在缺少明確同步與 context ownership 設計時操作同一 immediate context。
- D3D11.1 threading capability flags 只描述 runtime/device 支援的功能，不代表本程式已啟用 deferred contexts、command lists 或多 context submission。這些路徑必須先核對 capability，再量測 command-list recording、execution 與 resource synchronization 的總成本。
- D3D11 compute shader 與 graphics pass 共用 D3D11 command stream；不可把它描述成具有獨立 asynchronous compute queue。dispatch 後的 UAV/SRV hazard、resource unbind 與後續 draw 的順序要明確處理。
- build-time CSO 是 D3DCompiler 產生的 DXBC bytecode，不是可攜的最終 GPU ISA。runtime driver 仍可能在 Create*Shader 階段作 adapter／driver-specific translation；不得把 CSO 當成已離線固定的硬體機器碼。
- GPU query 只用 timestamp/disjoint query，透過多 frame ring 非阻塞回收。資料未 ready 就略過該 slot；不可用 Flush、同步 readback 或 per-particle GetData 取得會改變執行節奏的數字。

### 8.5 CPU jobs：核心執行原則

CPU worker pool 是正式架構的一部分，不是臨時開關。只允許在 write set 不相交且同步點明確時分派 ranges；呼叫端必須等待所有 range 完成，失敗時亦不得遺留仍持有 owner pointer 的工作。未初始化、工作量不足或 enqueue 失敗時，caller-thread fallback 不得丟棄工作。

worker 數量、queue、range partition、callback failure、實際已接入的 ranges 與 serial phases，統一見 `IMPLEMENT_DETAIL.md` §§2.4–2.7。D3D11 immediate context 與 GPU resource mapping 仍由 renderer owner thread 操作。

## 9. Render pass 與視覺重建

Native pass 順序依本 branch source owner 固定為：leg skin → yoke／pelvic-saddle skin → briefs → skirt outer → hem-facing → waistband → outer pile overlay → abdomen skin → stocking legs（遠腿先、近腿後）。Yoke／saddle 與 abdomen 分開排序：abdomen 需在 waistband／pile 後，以 source heightAboveBand 做腰帶遮蔽；不得把三個 torso mesh 合併成單一材質 pass。遠近腿必須依 HTML 的 predicate `0.78*sin(yaw)+0.10*cos(yaw)>0` 決定，不可只按固定 side order；每腿先執行 back-face pass（Cull Front），再執行 front-face pass（Cull Back）。絲襪使用 alpha blending、LESS_EQUAL depth test、depth write disabled。這是 per-leg ordering 與每腿 two-sided passes，不是 per-triangle sorting 或 OIT。

Native hosiery 保留黑色 dye、legacy denier-derived view-angle coverage heuristic 與 rest-wale tangent frame；不移植 HTML 的 fiber-retention／stretch-to-alpha、slub noise、rib 或 damage-only branches。現行 microstructure 由同一 knit chart 的兩個相干 loop/course harmonics（UV frequency 242×660）與 filament lane 組成：各 knit harmonic 由自身 phase footprint 過濾，filament 才使用雙軸 resolved gate；移除獨立 U×157 wale 色帶，以避免第三組不相干週期產生 beat。5.5%／3.5% provisional modulation 僅作用於 diffuse dye，不調制 GGX／edge／grazing lighting。上述頻率仍是 legacy-derived visual coordinates，不代表實測 wale/course density。現行 anisotropic GGX 使用 provisional F0=0.04、wale/course roughness=0.34/0.48，均未校準；0.966 coverage heuristic 亦非物理 opacity。不得將此候選標示為已完成或實測校準的 hosiery BRDF。移除 tear/hole/fray-only branches，不移除完整衣料覆蓋及必要 shadow。短裙使用 default `fittedPleat` geometry、wool tile、flannel response、pile／hem／waistband；不建立其他 wardrobe branch。

絲襪除主材質 pass 外，必須保留完整 intact-yarn shadow 對皮膚的遮蔽。silk.html 的 yarn shadow 是每腿獨立 1024×1024 color/depth target，沿固定 softbox direction 建立 orthographic caster pass；skin shader 以 shadow depth、coverage 及加權 3×3 PCF 查詢。移除 tear/hole/fray 後，只能刪除 damage-only channels／frayed contribution，不能刪除 intact coverage、depth map 或 yarn shadow 的 dirty dependencies。完整函式規格見 IMPLEMENT_DETAIL §7.9。

拉伸絲襪時，非破損的 load-induced pose/reflex 與 body swing 是可見場景的一部分；不移植 hand/glove mesh 不代表可以把它們一併刪掉。移植的是由 stocking pull state 驅動的 pose／collider／skin／cloth state update，並移除 tear-only pulse。逐函式規格見 IMPLEMENT_DETAIL §4.9。

HTML hosiery shader 是 legacy A/B baseline。目標材質應依實物樣本、光學量測與 HOSIERY_DENIER_AND_RENDERING 的分層輸入設計；fiber／yarn reflection、knit geometry／coverage、pore transmission 與 contact shadow 應有獨立語意。新 shader 不必重現 HTML 公式，但每次改動須固定光源／曝光／背景／相機並比較實物參考、sampling、aliasing 與效能；未量測的 IOR、F0、roughness、coverage 等參數標示 uncalibrated。材質模型設計與 shader micro-optimization 分開審查。

### 9.1 HOSIERY 物理／光學輸入閘門

- 保留固定設定 120D／elastic 65；120D 只作產品／紗線標稱欄位。SI yarn-level solver 使用 λ=1.333333×10⁻⁵ kg/m；shell／patch solver 另需 μ_A（kg/m²），由線圈幾何及單位面積紗長量測／估算，不能由 D 單獨推導。
- 材料樣本輸入至少區分總紗線、ground/core yarn、cover yarn、filament count／DPF、yarn construction、covering level（若適用）、yarn cross-section、stitch length、course／wale density 與受控伸長狀態。不得由 120D 自動猜測上述欄位。
- 外觀 calibration 記錄固定腿模曲率／伸長下的 knee-to-ankle lightness difference mean／standard deviation、反射幾何與背景條件；若 shader 要用 spectral transmission／BTDF，必須另做透射量測。Laplanche 的 T_v 與 Ishizawa 的 ΔL* 是反射／色度外觀指標，不可直接當 transmission 或 alpha。
- 120D 的 HTML empirical term base=0.966 僅作 legacy baseline 保留；未取得可追溯樣本量測前，不將它改名為 physical coverage、porosity 或 opacity，也不設定推測性的 IOR／F0／roughness／DPF。
- 本閘門先交付 metadata schema、量測方法與 reference data；不表示已取得本專案 120D 實物數據或可開始定案 shader 常數。詳細研究與研究限制見 docs/HOSIERY_DENIER_AND_RENDERING.md §§2、6.10–6.13、7。

## 10. Camera 與 input

- Camera orientation 使用穩定 quaternion basis；yaw／pitch 不作功能性 clamp。Camera、renderer、picker、drag plane、pan 與 shadow mapping 共用同一座標／orientation 契約。
- 左鍵只對 nearest visible surface 做一次 hit classification。有效 hosiery hit 建立 ordinary／rise patch；可見外裙面在成功建立獨立 SKIRT_DRAG pin owner 後拖拉局部布面；waistband／hem-facing 與其他不可抓取區域保持 CONSUMED；背景與本專案指定的其他非 hosiery／非 skirt region 旋轉 camera。不得穿透前景面拾取背後 hosiery。
- 一次 pointer gesture 的 owner 在 press 時建立並維持至 release／cancel；mouse capture、focus loss、cancel mode、deactivation、resize 與 window close 都必須清理相應狀態。Released solver patch 可以繼續 settling，但不再佔用 pointer owner；settling 中再次命中 hosiery 時，須依已捕捉的同次 hit 安全重建 patch。
- 右鍵只沿 camera screen-right／screen-up 平移，不作 orbit，也不使用固定 world X/Y；wheel zoom 倍率限制 1–8，保持游標下的 view-plane anchor，且不改變 eye-focus radius。
- 操作狀態、Win32 message／capture 生命週期、picker、camera API 與 regression 契約見 `IMPLEMENT_DETAIL.md` §§4.1–4.5、6。

## 11. Diagnostics 與 Debug

Debug instrumentation 以 compile-time macro 限定；Release 不建立 debug-only profiler／test instrumentation。診斷須涵蓋可定位的 initialization／API failure、CPU timing、非阻塞 GPU timestamp、錯誤與單次 shutdown summary；stdout／stderr redirect 必須保留呼叫端指定目的地。

具體 log destination、QPC aggregation、GPU query ring、scope 定義、cleanup 與 build/test policy，統一見 `IMPLEMENT_DETAIL.md` §§2、9–10。本節只定義必要能力，不記錄每輪量測數字；最新實際證據見 `WORK_STATUS.md`。

## 12. 實作階段與完成閘門

本計畫的主線改為「現有幾何推估 → visual/literature priors → intrinsic garment rest → build-time worn-equilibrium bake → runtime incremental solver → optics → profiling／acceptance」。第一輪不以材料實驗或 tech pack 作前置 gate；可取得量測資料時再用來縮窄先驗。既有 build、geometry、renderer、camera 與 input 的 source integration 可以作為工程底座；表格描述目標完成條件，不應被解讀為目前進度。**完整 HTML oracle／Stage 5 legacy capture 不再是修改 authoritative hosiery solver 或設計新材質模型的前置硬閘門。**

| 階段 | 交付目標 | 進入下一階段前的完成閘門 |
|---|---|---|
| 0. 目標／幾何盤點 | 核實 scope、互動 invariants、leg charts、pelvic saddle、rise graph 與 model-space scale | 明確區分 body target geometry、intrinsic garment rest 與 legacy rest；未知 SI scale 不得虛構 |
| 1. Visual/literature priors | 以褲襪研究、固定 120D／elastic 65、幾何比例與 runtime 畫面建立各 zone fit／material ranges | 每項猜測有 provenance、range、confidence；明確標示 VISUAL_PRIOR／LITERATURE_PRIOR，非實測 |
| 2. Intrinsic pattern/rest metric | 由 body support triangles、UV differential 與估計 lambda_course/wale 生成 per-element rest metric、zone provenance、rise/seam topology | **部分 source implemented；**需通過目標 UCRT64 `make test` 的 real-geometry build、determinism、asset integrity checks；不以 normalized UV 當 metre，且與 body support mesh 分離 |
| 3. Build-time pre-dressing bake | 編譯並執行 CPU-only hosiery_bake tool，解 quasi-static fit/contact equilibrium，輸出 worn_rest_v1 asset | Bake 收斂、接觸／seam／finite/hash validation 通過；同輸入重複輸出一致 |
| 4. Target runtime CPU solver | 以 intrinsic rest + baked worn equilibrium 建立 target constitutive solver、incremental state、recovery | 保存 prestrain；fixed-step local deformation 不重做全局 dressing；dimensional/stability/convergence checks 通過 |
| 5. Runtime contact／garment integration | Body pose、skin contact、friction/slip、two-leg/rise/seam、drag handle、skirt contact | 穿透／滑移／seam continuity／drag-release response 有驗收；pointer/camera regression 不回歸 |
| 6. Optical/appearance model | 分離 fiber、yarn、knit/pore coverage、transmission、reflection、skin shadow | 固定條件 runtime visual fit；可取得實物時追加量測比較，無數據參數仍標 uncalibrated |
| 7. Integrated acceptance | Mechanical、contact、appearance、geometry、legacy scene/interaction 與 regression | 各軌道分別達標；HTML compatibility 僅限明確要求保留的行為 |
| 8. Profiling/optimization | CPU/GPU/memory/upload/sync end-to-end attribution，選擇 CPU parallel 或 GPU candidates | 有可重現瓶頸、明確 ownership/read-write set/barrier/precision/memory 成本；HLSL optimization 先通過 §8.4 |
| 9. Release | Package、CSO／textures／hosiery asset staging、UCRT audit、clean-machine launch、fatal/shutdown paths | 不依賴 MSYS2 runtime 或建置工作目錄；部署及錯誤路徑可重現 |

**目前進度註記（2026-12-22）：**Stage 2 已新增 `hosiery_intrinsic_bake.exe`、`src/hosiery_intrinsic.*` 與專用 regression source；它由現有兩側 `SilkStockingMesh` 和 `SilkRiseStitchGraph` 計算 per-triangle material metric、course/wale tangent、zone-prior provenance，並輸出只供 build/test 的 `intrinsic_rest_v1.bin`。此交付仍是 Stage 2 partial：U→course、V→wale 和 lambda midpoint 均是明確標記的 provisional `VISUAL_PRIOR`，尚未 target-side 驗證，也未由實物校準。這不是 Stage 3 的 quasi-static dressing；沒有 `worn_equilibrium`、contact solve、runtime loader，也不生成／包裝 `worn_rest_v1.bin`。`make test` 會納入此專用測試，普通 `all/package` 不依賴該中介產物，避免未驗證的研究工具阻斷既有執行檔交付。

舊有 HTML 150-step captures 可繼續作 legacy repeatability／A/B test；即使原始 pairs 尚未納入 repository，也不阻止 visual-prior、intrinsic pattern、bake、target solver 或 optics 工作。完整 native importer 只有在明確需要 source-level compatibility regression 時才排程，不得再把 raw capture upload 設為新模型研發門檻。當前進度只在 `docs/WORK_STATUS.md` 維護，歷史決策見 `docs/WORK_LOG.md`。

### 12.1 逐函式執行總圖

本圖補足階段圖未展開的函式呼叫順序。圖中以 source integration／target acceptance 標示目前程式狀態；原始 HTML 語意與 native 實作差異依 SILK_REF.md／IMPLEMENT_DETAIL 核對。詳細輸入輸出、演算法與錯誤條件見 IMPLEMENT_DETAIL §8.2 及各函式章節。

```mermaid
flowchart TD
    subgraph BUILD["A. Build-time"]
        B0["scripts/build.sh debug / release"] --> B1["silk_shadercheck_compile + material / ABI validation"]
        B1 --> B2["Static-link C translation units；stage exe、shader/、textures/"]
    end
    subgraph START["B. Runtime startup / scene DAG"]
        W0["WinMain"] --> W1["silk_debug_initialize（debug only）"] --> W2["silk_win32_set_executable_directory"]
        W2 --> W3{"shader/、textures/ 有效？"}
        W3 -- "No" --> Z0["silk_app_shutdown"]
        W3 -- "Yes" --> J0["silk_jobs_init：before scene construction"]
        J0 --> S0["silk_scene_build_geometry → immutable profile / arch / course preparation"]
        S0 --> S1{"worker pool available？"}
        S1 -- "Yes" --> S2["left/right leg skin + hosiery side ranges → synchronous join"]
        S1 -- "No" --> S3["same side builders；caller-thread fallback"]
        S2 --> S4["silk_geometry_build_rise_stitch_graph + initial joined normals"]
        S3 --> S4
        S4 --> S5["silk_geometry_build_pelvic_saddle_mesh → silk_geometry_build_briefs：modalBriefs"]
        S5 --> S6["silk_skirt_build_collision_hull → silk_geometry_build_skirt → silk_skirt_initialize"]
        S6 --> S7["208-step calm pre-roll → bilateral leg colliders via disjoint side ranges"]
        S7 --> S8{"scene completeness gate passed？"}
        S8 -- "No" --> Z0
        S8 -- "Yes" --> W3a["silk_win32_create_window → silk_renderer_create_device（FL 11_1）"]
        W3a --> W4["silk_renderer_create_resources → load CSO / textures / generate wool"]
        W4 --> W5["QPC → message / frame loop"]
    end
    B2 --> W0
    subgraph INPUT["C. Pointer events / app state"]
        I0["Win32 message dispatch → silk_win32_window_proc"] --> I1["silk_app_update → silk_input_process_pointer"]
        I1 --> I2{"left / right / move / release"}
        I2 -- "Left down" --> I3["silk_renderer_pick_surface：visible nearest hit"]
        I3 --> I3a["silk_renderer_pick_classify_region：region mapping"]
        I3a --> I4{"hit region"}
        I4 -- "Ordinary hosiery" --> I5["silk_stocking_build_leg_patch"]
        I4 -- "Rise hosiery" --> I6["silk_stocking_build_rise_patch"]
        I5 --> I7["silk_stocking_begin_drag"]
        I6 --> I7
        I4 -- "Skirt / waistband / hem" --> I8["CONSUMED：保留至 release；待獨立 skirt-drag state"]
        I4 -- "Other surface or no hit" --> I9["silk_camera_rotate → quaternion basis（CAMERA_ORBIT）"]
        I2 -- "Right button" --> I10["quaternion basis → silk_camera_pan"]
        I2 -- "Held stocking move" --> I11["silk_stocking_update_drag_target（ray-plane / no-tear bound）"]
        I2 -- "Up / cancel / lost capture / blur" --> I12["silk_stocking_end_drag → release settling"]
    end
    subgraph FRAME["D. Display frame / fixed-step runtime"]
        F0["silk_app_run_frame：dispatch / minimized wait"] --> F1["QPC display dt；clamp 0.055 s"]
        F1 --> F2["silk_app_update：camera / pointer-derived target"]
        F2 --> F3["silk_body_update_reflex_pose(display_dt) → silk_body_apply_leg_pose（both legs）"]
        F3 --> F4["accumulator += display_dt；while ≥ 1/90 s"]
        F4 --> T0["silk_skirt_clear_collision_contact（已接線）"]
        T0 --> T1["[source integration；Debug regression PASS] silk_body_swing_step(step)"]
        T1 --> T2{"held / release-settling patch？"}
        T2 -- "Yes" --> T3["silk_stocking_step_cpu_reference：old-state coupling / integration"]
        T3 --> T4["one-sided + own/peer radial collision；face correction OR rise-copy sync"]
        T4 --> T5["stocking contact deposit：silk_stocking_deposit_leg_patch_contact／silk_stocking_deposit_rise_patch_contact → silk_skirt_deposit_collision_contact（post-collision max）"]
        T2 -- "No" --> T6["skip stocking solver / contact deposit"]
        T5 --> T7["silk_skirt_step_cpu_reference：air → Verlet → PBD → hull collision"]
        T6 --> T7
        T7 --> T8["accumulator -= step；repeat"]
        T8 --> F5["all substeps complete"]
        F5 --> F6["[source integration；D3D11.1 runtime smoke] dirty only：silk_skirt_flush_render_mesh（once）"]
        F6 --> F6a["[source integration；D3D11.1 runtime smoke] outer／hem dynamic VB WRITE_DISCARD；waistband static"]
        F6a --> F8["active patch：silk_stocking_update_derived_data（已接線）"]
        F8 --> F8b["leg-skin dynamic VB WRITE_DISCARD（pose dirty 時）"]
        F8b --> F8a["stocking dynamic VB WRITE_DISCARD（已接線）"]
        F8a --> F7["[source integration；Debug／Release build＋Debug runtime smoke] silk_main_update_body_transform + body-composed renderer/picker/drag"]
        F7 --> F9["silk_renderer_update_yarn_shadow：local body-space caster／receiver；geometry version or local-light direction threshold dirty refresh"]
        F9 --> F10["silk_renderer_draw：opaque skin + per-leg yarn PCF receiver → HOSIERY far-to-near alpha pass"]
        F10 --> F11["UNORM_SRGB RTV output → silk_renderer_present；Debug GPU timestamp/disjoint ring 已有 runtime metrics（非完整 frame time）"]
    end
    W5 --> F0
    I1 -. "next frame consumes state" .-> F2
    F11 --> Z0
    Z0 --> Z1["silk_renderer_destroy"] --> Z2["silk_jobs_shutdown：join workers"] --> Z3["silk_scene_destroy：free CPU scene owners"] --> Z4["silk_debug_write_summary → silk_debug_shutdown"]
```

`silk_body_calculate_pose_travel` 是 scene 建置時的 pose-row／collider-travel 預計算，不是每 frame 重算；`silk_body_update_reflex_pose(display_dt)` 在 accumulator 前每 display frame 執行一次。`silk_body_swing_step(step)` 對應 HTML `physics(step)` 開頭的 pull-swing／tension update，已 source-integrated；目前 Debug regression 包含 `silk_test_body_swing_html_reference` 的 30-step no-pinch recurrence checkpoints，以及 `silk_test_body_animation_clock_integration` 的 240 display-frame／mixed fixed-step clock fixture，最新 math suite aggregate PASS 見 `tests/compile.log`。這些測試只覆蓋 swing recurrence 與 clock composition，不等於完整 stocking／contact／skirt HTML oracle。`silk_main_update_body_transform` 亦已 source-integrated，且最新 Debug runtime smoke 記錄 renderer／picker／drag pipeline 正常初始化及執行；在 fixed-step／post-substep uploads 後、draw 前更新共享 body transform，三者與 yarn-shadow light mapping 使用一致座標契約。每一 substep 保持 `dressHull.clear → body swing/tension → stocking physics/collision → contact deposit → skirt step`；全部 substeps 完成後才 flush 一次 skirt render mesh.

HTML 對照：`animate(ms)` → `silk_app_run_frame`；`tickReflex(dt)`／`setLegPose` → display-frame reflex／pose；`physics(step)` → pull-swing、stocking solver、contact deposit；`drape.step`／`drape.flush` → skirt substep／post-substep flush；`yarnShadows()`／`renderer.render()` → shadow update、draw、Present。來源定位見 §14 及本 branch `SILK_REF.md` §§2、5–8、14.10。

foundation branch 的舊 native frame 曾先更新 CPU skirt，再於 renderer draw 執行 GPU stocking compute，並以 drag-path approximation 產生 skirt contact；這是另一 branch 的歷史實作，不是本圖的順序。本 branch 的現有 CPU path 是 HTML-derived legacy solver／integration baseline。新物理模型的 authoritative state 與 CPU reference，須依 HOSIERY_PHYSICS_ROADMAP 選定的 constitutive model 另行建立；contact dependency 可改善，但必須保持 ownership、同步與可驗證的 substep transaction。

## 13. 驗收矩陣

下列項目定義最低 acceptance coverage；實際 PASS／pending 狀態一律以最新 `tests/compile.log`、`tests/debug.log` 與 `WORK_STATUS.md` 為準。物理、視覺、legacy 相容與效能是不同驗收軌道，不可互相替代。

- **Math／geometry：**rest geometry、topology、profile、UV／normal seams、bounds、rise graph、malformed-input failure atomicity；若變更 geometry，要確認接觸面與 garment boundary。
- **Scene／picking／interaction：**遮擋、nearest-hit classification、ordinary／rise／seam targets、camera extremes、resize mapping、pointer owner、capture/focus/cancel/deactivation；所有既有 camera gestures 是不可回歸契約。
- **Mechanical／material：**SI dimensional consistency、wale／course tensile curves、biaxial／shear、bending、cyclic loading／unloading／recovery、residual strain、stress relaxation（若量測）、model fitting 與 uncertainty。
- **Contact／integration：**skin／leg／rise／two-leg／skirt contact、normal penetration、tangential slip、friction transitions、seam continuity、drag／release recovery、contact state exchange。
- **Numerical solver：**finite values、stability、energy／residual diagnostics、mesh／timestep sensitivity、convergence、CPU target-model reference consistency、serial／parallel execution consistency。
- **Renderer／optics：**fiber／yarn reflection、knit／pore coverage、transmission、skin／garment shadow、sRGB／blend/depth states、distance minification、aliasing、fixed-light／camera／background real-sample comparison。
- **Legacy compatibility：**silk.html ordinary／rise capture repeatability、scene geometry／appearance A/B 及指定 input invariants；不作為新的 physical model ground truth 或強制逐步 trajectory target。
- **Performance／packaging：**完整 CPU／GPU frame scope、substep、upload、memory、sync、Debug／Release／clean、CSO／UCRT imports、fatal cleanup、device removal 與 shutdown。

未在目標 GPU 上實際執行，不得宣稱通過視覺或效能驗收；CI／WARP 成功也不能取代真實硬體透明排序、shader precision、resource hazard 與效能量測。

## 14. 來源索引

### 本 branch 的原始來源

- `silk.html`：本 branch 從 `native-d3d11-foundation` 複製的來源版本；主要程式索引見下列連結。
- [Textile generation / brushed wool](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L38342-L38600)
- [Material/shader/shadow setup](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L38601-L39103)
- [Profile/body/leg/tights geometry](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39104-L39886)
- [Briefs/skirt rest geometry/hull](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39887-L40920)
- [Skirt drape solver](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L40922-L41348)
- [Camera/picking/drag input](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L41749-L42783)
- [Collision/stocking physics](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43033-L43324)
- [Pose/strain/animation order](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43325-L43895)
- [Yarn shadow pass and update invalidation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L41457-L41555)

### 規格文件

- `docs/SILK_REF.md`（本 branch）：完整函式契約及 Three.js r174 API 執行審計；另以 [foundation branch 原始版本](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md) 比對。
- [Reference IMPLEMENT_DETAIL](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md)：舊 native 實作／測試設計參考；不得視為本 branch 目前實作。
- [HOSIERY_DENIER_AND_RENDERING.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_DENIER_AND_RENDERING.md)：本 branch 120D 單位、針織結構、外觀模型及量測限制；[foundation 原始研究文件](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/HOSIERY_DENIER_AND_RENDERING.md) 中的 50D temporary override 不套用到本 branch。
- `docs/NAMING_CONVENTIONS.md`、`docs/GITHUB_MARKDOWN_LATEX_RULES.txt`：識別字與 Markdown 數學格式。

## 15. Plan 與逐函式規格索引

本文件只回答「系統要建什麼、為何這樣分層、實作順序與優化何時可以進入」；逐函式輸入輸出、資料 owner、狀態轉移、退化條件及同步細節統一放在 `docs/IMPLEMENT_DETAIL.md`，避免兩份文件維護相同公式或函式敘述。

| Plan | 逐函式細節 |
|---|---|
| §4 原始參數與物理意義界線 | IMPLEMENT_DETAIL §§0.3、7.10.4；材料研究見 HOSIERY_DENIER_AND_RENDERING.md |
| §5–6 架構、build/package、runtime module boundary | IMPLEMENT_DETAIL §§0.4、1–3、2.5–2.7、3.9–3.11、7.1.1–7.1.3、7.5.1 |
| §7 display frame、fixed-step 與主要資料相依 | IMPLEMENT_DETAIL §§2.6、4.10–4.11、5、8–8.1 |
| §8 CPU/GPU 最佳化、shader gate 與同步 | IMPLEMENT_DETAIL §§2.4–2.7、3.7–3.11、4.6–4.11、5.3–5.7、7.3、7.11.1–7.11.9、8；HLSL 前置閱讀為 D3D_11_1_OPT_GUIDE |
| §9 材質、陰影與 draw passes | IMPLEMENT_DETAIL §§7.1–7.2.1、7.5–7.10.3、7.11.7 |
| §10 相機、拾取及 pointer | IMPLEMENT_DETAIL §6、§4.1–4.5、§4.10 |
| §11 debug／量測 | IMPLEMENT_DETAIL §§2、10；GPU timestamp query 的 API／風險索引見 D3D_11_1_OPT_GUIDE；歷史 source slice 見 WORK_LOG.md |
| §12 implementation phases；§12.1 逐函式 runtime call flow | IMPLEMENT_DETAIL §0.4 提供階段定位；函式呼叫次序與 display／fixed-step 邊界見 §8.2；詳細契約見 §§1–8、10 |
| §13 驗收矩陣 | IMPLEMENT_DETAIL §§3–8、10–11 |

本文件不追蹤逐次 source-change 狀態，也不保存測試數字。`docs/IMPLEMENT_DETAIL.md` 定義函式／資源／同步契約；`docs/WORK_STATUS.md` 是當前狀態的唯一摘要；`docs/WORK_LOG.md` 保存日期、source commit、影響檢查及當時驗證範圍。Plan 列出候選流程不代表已批准、已實作或已達成。
