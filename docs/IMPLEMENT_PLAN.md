# Native D3D11 移植計畫（概括與索引）

狀態：設計規格；不是已完成的 C/HLSL 實作或效能報告。  
目標 branch：`native-d3d11-dev`（由 `main` 建立）。  
最高行為基準：本 branch 的 `silk.html`；逐項語意參考：`docs/SILK_REF.md`。

## 1. 目的與驗收定義

本計畫將 silk.html 的可見場景、身體／服裝幾何、黑色絲襪、預設短裙、絲襪拖拉及相機互動，移植為 MinGW UCRT 編譯的原生純 C Windows Direct3D 11.1 應用程式。移植目標不是重製瀏覽器 UI 或 Three.js 物件模型，而是在固定專案範圍內重建其可觀察的幾何、狀態轉移、材質與互動效果。

「等價」須分層驗收，不能只以一張畫面或 FPS 認定：

1. 幾何等價：固定輸入參數時，關鍵頂點、索引拓樸、rest pose、曲面及 garment boundary 與來源一致，差異有明確容差。
2. 狀態轉移等價：對每一個固定時間步，CPU reference 與候選最佳化 solver 的位置、速度、patch state、contact field、stretch 及 skirt nodes 可逐項比較。
3. 渲染等價：相同相機、姿勢、解析度、曝光／光源與資產條件下，檢查 silhouette、透明排序、黑色 coverage、紗線方向性高光、短裙褶皺及接觸陰影。
4. 互動等價：左鍵拖拉、背景旋轉及右鍵平移的 hit selection、座標轉換、拖拉方向及 release 行為可重複測試。
5. 效能改善：在同一硬體／driver／場景／畫質基準上量測 CPU frame time、GPU pass time、記憶體流量及同步等待；不能以「使用 GPU」或「增加執行緒」作為改善證明。

本 branch 起始於 `main`，不含 foundation branch 的原生程式碼。本文及 `IMPLEMENT_DETAIL.md` 是實作規格，不表示相關模組已經存在或通過編譯。

## 2. 權威來源與衝突處理

規格優先序如下：

1. 本專案提示與本文件明列的固定限制。
2. 本 branch 的 silk.html 實際 application code、shader 公式及預設參數；它是原始顯示與互動行為的主要證據。
3. 本 branch 的 docs/SILK_REF.md：函式級語意、數學模型、執行次序、Three.js API 審計與底層實作契約。
4. foundation branch 的 docs/IMPLEMENT_DETAIL.md：只用來參考先前 native 分解方式、已知差異、測試及建置經驗。它描述的是另一 branch 的 C/HLSL 現況，不能視為本 branch 已有程式，也不能把其已完成狀態直接移植成目標規格。
5. foundation branch 的 docs/HOSIERY_DENIER_AND_RENDERING.md：用來界定 denier、褲襪結構、渲染研究、校準資料與可採用候選模型的證據範圍。它是材料研究依據，不得凌駕本專案固定需求或 silk.html 的畫面基準。
6. 本 branch 的 docs/NAMING_CONVENTIONS.md 與 docs/GITHUB_MARKDOWN_LATEX_RULES.txt：分別約束程式識別字及文件數學排版。

每一項與來源不同的行為必須標記為「專案覆寫」，例如固定 120D、自由 yaw/pitch、右鍵 pan、移除手模型與 skirt grabbing，以及 no-tear 拉伸上限。不得把專案覆寫寫成 HTML 原有行為；也不得把 foundation 分支的歷史 native 實作描述成此 branch 的現況。

## 3. 固定功能範圍

### 3.1 必須保留

- 原始 body、leg、pelvic saddle、briefs、stocking、預設 skirt、hem／waist support 等構成預設畫面的必要幾何及 shader。
- 單色墨黑絲襪，固定 120D；原始 elastic 預設為 65，專案固定保留 65。
- 原始預設短裙樣式、褶皺、wool 外觀及必要的裙擺支撐／碰撞／動態下垂。
- 左鍵命中可見絲襪表面後建立普通 leg patch 或 rise stitch patch，拖拉後能伸展、回復及更新材質。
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
- 不在需求內的 skirt grabbing、額外 UI、自由換材質、照片／模型替代資產或未經證明的額外物理效果。

非音樂 cloth sound effects 與背景音樂在來源中是不同路徑；本次可視覺移植的最低範圍不要求音效，先不建立音訊子系統，避免擴大目標。若日後要求音效，應獨立提出，不得把 rip cue 帶回本專案。

## 4. 原始頁面參數與不可混淆的物理意義

`silk.html` 中 `fabric` 初始值為 `denier: 20`、`elastic: 65`、`skirt: 0`。本專案把 denier 覆寫為 120，elastic 與 skirt 保持預設值。HTML 原始 UI denier slider 雖然最大可到 120，但初始化並非 120。

黑色 hosiery shader 的染色值為約 `(0.092, 0.091, 0.098)`。原始 coverage heuristic 包含：

$$b=0.246+0.0060d$$

其中 d 是 denier；120D 時 b=0.966。它是來源 shader 的畫面 coverage 起點，不是實際褲襪孔隙率、透明率、紗線質量分率或光學透射率。來源另以 facing、stretch retention、knit／loop／slub／wale 訊號及 anisotropic reflection 改變輸出。這些視覺訊號應按原始公式和畫面比對移植，不可把 120D 單獨換算成 IOR、fiber diameter、roughness 或實際 coverage。

短裙 brushed-wool source tile 為 512×512，LCG seed 13259，生成 17,500 fibre strokes，其中末段約 1,250 條採 raised-fibre 路徑；pile layer 的法線 offset 約 0.0048 model units。這些是程式可直接核對的視覺參數，不是紡織品實測值。

Denier 是紗線線密度：120D = 13.333 tex = 133.333 dtex = 1.333333×10⁻⁵ kg/m；後者是 SI 線質量密度 λ，不是布料面密度。若 solver 採 yarn segment／beam，element mass 可按 λ×segment length 計算；若採整片 shell／patch，必須另取得 yarn length per fabric area，才能由 μ_A=λ(L_y/A) 建立面密度（kg/m²）。從 120D 無法單獨推導 DPF、filament count、纖維截面、covered-yarn covering level、針織密度或放鬆／伸長後的透射率。HTML 的 base = 0.246 + 0.0060 * denier 在 120D 得到 0.966，必須視為原始 shader 的 empirical visual coverage term，而非實測物理量。後續任何 material model 改動，先保持 HTML baseline 可重現，再以實際 120D 樣本、紗線 COA、顯微影像及受控光學照片校準；沒有資料時，把參數標成 uncalibrated，不可填入貌似精確的 IOR、roughness、孔隙率或 fiber diameter。

ISO 1144:2016 是 Tex System 線密度表示與其他編號系統換算的現行標準；其官方公開頁面記載 2021 review 後確認仍為 current。HOSIERY_DENIER_AND_RENDERING.md §6.12–§6.13 的研究進一步要求保留 yarn construction／covering level、stitch geometry 與 pantyhose-specific appearance metrics，不得只用 denier 作材質輸入。

HOSIERY_DENIER_AND_RENDERING.md 專門記錄材料定義、公開研究、校準資料缺口與可考慮的 rendering research。其 §6.10 新增五款黑色 class II compression stockings 的穿著式反射色度測量方法；§6.11 另整理醫療壓力襪的 ground／inlaid yarn 線密度與伸長力學。前者的 T_v 是黑／白背條的相對 CIE L* 指標，後者的 120 dtex 等結構資料也不是本專案 120D 的物理參數；兩者都只提供測量變因與 protocol 參考，不提供本專案可直接套用的 alpha／透射率常數。Plan 只規定本專案應採取的決策順序，詳細研究不在本文件重複。foundation 研究文件頂端的 50D temporary runtime override 僅是來源 branch 的歷史比較設定；本 branch 仍固定 120D。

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
| Build/package | `scripts/build.sh`、`Makefile` | debug/release/clean、shader precompile、static link、deployment audit |


C 程式模組在 build time 編譯並靜態 link 進單一 executable；不設計 LoadLibrary plugin 或執行時 C/DLL module discovery。Runtime 只載入 executable 旁 shader/ 的 CSO 與 textures/ 的必要 image assets。HTML 中的 Data URI skin images 必須在 asset preparation 階段抽出原始 bytes；程序式 wool、dynamic edge texture 與 per-leg yarn shadow target 則分別由 CPU generator 或 GPU pass 建立，不是磁碟貼圖。逐檔 manifest、WIC decode、CSO binary read 與 ABI validation 細節見 IMPLEMENT_DETAIL §§7.1.1–7.1.3、7.5.1。

此清單是目標組織，不表示目前 repository 已有這些檔案。命名遵守 `docs/NAMING_CONVENTIONS.md`；新 C 函式採 `silk_<module>_<verb>_<object>`，型別採 `SilkPascalCase`，變數採 `lower_snake_case`，巨集採 `SILK_UPPER_SNAKE_CASE`。

## 6. 建置、部署與平台硬限制

- 唯一建置入口：`scripts/build.sh debug`、`scripts/build.sh release`、`scripts/build.sh clean`。
- 使用 MinGW-w64 UCRT toolchain；最終 exe 不得匯入 MSYS2 runtime DLL。需檢查實際 PE import table，不能只因使用 `-static` 就宣稱獨立。
- D3D device 建立必須明確取得 Feature Level 11_1；若系統不支援，顯示可定位錯誤並停止，不可靜默降低要求。
- HLSL 在 build time 編譯為 DXBC CSO；runtime 只載入 CSO，不讀取 HLSL。CSO 是可攜 DXBC，不是目標 GPU 最終 ISA；driver 可能仍執行硬體專屬轉換。
- 可執行檔旁 runtime shader 目錄固定為單數 `shader/`；source HLSL 目錄固定為複數 `shaders/`；貼圖位於執行檔旁 `textures/`。
- release package 應只包含 exe、所需 CSO、必要 textures 及明確允許的 runtime data。禁止依賴建置機的工作目錄或 MSYS2 路徑。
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

每份 dynamic solver state 只能有一個 authoritative owner。初始 reference 由 CPU 擁有 stocking、contact field、skirt、pose/reflex 與 picking proxy；GPU 負責 render／shadow。若未來選擇 GPU solver，必須連同 contact reduction、skirt solver、derived geometry 與 picking 對應一併設計，不能靠每粒子同步 readback 拼接 CPU/GPU solver。

## 8. CPU／GPU 分工與侵略性最佳化政策

### 8.1 先建立可驗證的 reference

先實作清楚、可測試的 CPU baseline，保留來源更新次序。CPU reference 不必在 release 每 frame 執行，但必須能由測試程式以固定輸入執行，輸出每一步的粒子位置、速度、contact、stretch、skirt node 及 render vertex。其存在不是效能目標，而是 GPU 替代方案的可信比較基準。

### 8.2 候選優化與採納順序

候選優化按「先消除重複工作、再處理可證明獨立的工作、最後才改變 solver ownership／演算法」排序；每一項都先由 end-to-end profiling 指出瓶頸：

1. **Immutable precompute。** Profile、lookup、mesh topology、canonical stitch graph、render-to-sim mapping、collider radial samples 與固定 procedural wool tile 在初始化建立並重用；runtime 不重算不變資料。
2. **安全 CPU parallelism（本專案核心路徑）。** 以專案自有 worker pool 執行 disjoint scene side builders、bilateral colliders、stocking old-state velocity ranges、chart-local derived-data staging、skirt render mapping／flush／panel-column／hem-vertex ranges。使用固定 output ranges 與同步 join barriers；有共享節點、共享頂點 reduction 或 in-place constraint 相依的工作不得任意切分。
3. **資源更新與 render scheduling。** 靜態資源只建立／上傳一次；動態 skirt、shadow 與 auxiliary pass 依 dirty/version gating 更新；只在需要時 upload。GPU timestamp query 以多 frame ring 非阻塞回收，不以 Flush 或每 dispatch 阻塞 GetData 製造量測點。
4. **Render／shader 候選。** 先保留 HTML shader baseline，再針對 pixel footprint、ALU、texture bandwidth、register pressure、render-target traffic 逐項測試 LUT、額外 target、yarn geometry 或 material model。任何 HLSL／D3D11 shader optimization 必須先通過 §8.4 的文件核對閘門。
5. **Simulation GPU migration。** 只有 profiling 證明 CPU solver 是 end-to-end bottleneck，且可避免每 substep GPU→CPU stall 時才評估。若 GPU 成為 stocking authoritative owner，候選必須涵蓋 stocking integration／collision／face correction、rise canonical graph、contact max reduction、skirt PBD／collision、normals／strain、render mapping 與相依 picking；不得只搬 stocking kernel，卻讓 CPU skirt solver 每個 substep 都必須讀取 GPU particle state。

每個候選都要保留已驗證的 CPU reference，對固定輸入逐 substep 比較 state，再做相同場景的 pixel／timing／memory comparison。單一 kernel 變快、FPS 上升或使用更多 threads，不足以採納優化。

**GCC CPU optimization／test profile：**`scripts/build.sh debug` 使用 `OPT_LEVEL=-O3`、`TEST_OPT_LEVEL=-O2`，保留 `SILK_DEBUG`／`-g3`，並自動執行完整 `make test` regression suite；不需另行手動執行 `make test`。`scripts/build.sh release` 使用 application `OPT_LEVEL=-O3`，不建置或執行 math／jobs／wool regression executables；仍透過 `package` 的依賴建立 build-time `shader_checker` 並編譯所有 runtime CSO，再執行 PE audit。Release 的 `TEST_OPT_LEVEL=-O3` 僅供 shader checker helper 的 C compilation，不代表執行 regression suite。旗標由 Makefile 集中管理；不加入 `-Ofast`、`-ffast-math` 或其他放寬浮點語意的旗標。`-O3` 的正確性與效能收益仍須由 regression fixtures、逐步數值對照及 end-to-end profiling 驗證。

**2026-12-19 CPU pull-path candidate（source 已修改、效能採納仍待新量測）：**

- Stocking radial collision 新增 height-only collider query。先以兩個相鄰 row 的 interpolated center 與 conservative bound 排除確定不會接觸的節點；只有 broadphase candidate 才計算 `atan2`／angular radius。Candidate 的原始 radial interpolation、own／peer padding、previous-direction fallback 及 projection 保持原順序。
- Skirt collision hull 對每個 y row 保存 immutable base maximum 與含 contact 的 current maximum。Stocking contact deposit 更新 current maximum；每 substep clear contact 同時恢復 base maximum。Skirt node 先用相鄰兩 row 的最大支持半徑作 conservative squared-radius reject，候選才執行既有 angular sample／radial projection。
- 每條 skirt PBD link 在初始化時計算 `stiffness/(mobility[a]+mobility[b])`，runtime 三輪只載入預計算係數；原 link traversal、奇偶輪方向與 serial in-place endpoint update 不改。
- Debug 增加 fixed-step batch、stocking solver、skirt solver、contact clear、derived-data、render flush／upload 的 CPU scopes；Release scopes 為 no-op。這些是下一次量測工具，不是效能改善已驗證的證據。

- 上述皆限於 CPU collision／PBD bookkeeping；不修改 HLSL／CSO、material／alpha／texture inputs、stocking render attributes 或其未實作的 CPU material binding。不得以這批 solver cache 代替未來 material data owner。未經 UCRT64 Debug／Release regression、同一場景 CPU timing 與實機視覺比較前，仍列為 candidate，不宣稱已通過最佳化採納門檻。

**2026-12-20 skirt hem-edge profile single-owner upload（source 修改，target acceptance pending）：**`silk_skirt_flush_render_mesh` 已在 `SilkSkirtSimulation.edge_shadow_rgba` 產生 192×1 RGBA profile；舊 renderer 又從同一個 576-segment hem boundary 以 float 重算相同 bins，初始化和每次 dirty upload 都重做。現改為 renderer 建立 texture／更新 `UpdateSubresource` 時直接使用 simulation-owned bytes，移除第二份 binning loop。`silk_skirt_update_edge_shadow` 的 double-precision CPU 計算與 `edge_shadow_rgba` ownership、dirty gating、texture format／wrap／linear filtering、HLSL／CSO 與 hem-light formula 不變；新增 clean-flush profile-byte stability assertion。這消除重複 CPU work，但尚無 target UCRT64 regression、runtime pixel comparison 或 timing，不能宣稱效能改善已量測或已完成視覺驗收。

### 8.3 必須先證明再採用的優化

- 原始普通 stocking patch 先讀鄰接位移，再更新節點；直接原地多執行緒寫會讀到部分新狀態。需 ping-pong 或相依排程。
- Rise stitch 共用跨 UV chart representatives；不能單純按左右腿各自 dispatch。
- Face-interior correction 在每 face 內有 AB、AC、AD、ABD、ACD 次序，face 間又有共享 vertices 的依賴。可使用 vertex-disjoint wavefront，但 wave 順序需與來源 row-major dependency 一致並有 barrier。
- Skirt constraints 是三輪 sequential in-place PBD，奇數輪反向 edge order；普通 Jacobi 同時更新會改變結果。未有每步對照前不可替換。
- CPU/GPU 混合時避免每粒子 readback；由單一 solver 擁有 authoritative state。
- D3D11 immediate context 不可由多執行緒無同步地同時呼叫。Deferred context／command lists 必須先測試 driver feature、記憶體與實際收益。
- 「減少指令」、「增加 threads」、「提高 shader complexity」不是可量化優化；必須記錄前後 build hash、硬體、driver、場景、影像條件及量測分布。

### 8.5 CPU jobs：正式架構與目前落地範圍

CPU 多執行緒不是臨時 optimization toggle，而是專案核心 execution pillar；其責任是執行可證明沒有資料相依的 CPU ranges。API 是 `silk_jobs_init`／`silk_jobs_parallel_for`／`silk_jobs_wait`／`silk_jobs_shutdown`，具體契約見 IMPLEMENT_DETAIL §2.4。

- 一次同步 `parallel_for` 把連續元素切成 non-overlapping half-open ranges；partition count 不超過 floor(N/minimum_grain)，確保每個 range 至少達 grain；呼叫 thread 亦參與。所有 range 完成後才返回，callback failure 仍須 join 全部工作，再向 caller 回報失敗。
- Worker pool 採 bounded queue（128 entries）、最多 8 個 background workers；預設為 logical processors minus one，clamp 到 1–8。未初始化、worker 建立失敗、工作量小於 grain 或 enqueue 無法接受時，缺少的 range 由 caller thread 執行，不丟棄工作。
- Main 在 scene construction 前初始化 pool；每個 callback context 與輸出 owner 活到同步 barrier；shutdown 只在停止 dispatch 後執行，並在 scene owners 釋放前 join。
- 已接入：左右 leg／hosiery scene-side builders、雙腿 radial colliders、stocking ordinary／rise velocity snapshot pass、左右 stocking chart derived-data staging、skirt render-to-simulation mapping、render-vertex interpolation、panel final-column correction 與 hem-facing vertex construction。
- 保持 serial：stocking face correction／collision／canonical-copy fan-out、contact-field max reduction、skirt in-place Verlet/PBD、shared-vertex normal／seam reductions、edge-shadow bins，以及所有 D3D11 immediate-context 操作。未通過 read/write-set 與數值 regression，不因 pool 存在而擅自平行化。
- `tests/jobs_test.c` 已接入 `make test`，覆蓋 serial fallback、partition remainder 1／2 的每元素唯一覆蓋、callback failure barrier 與 shutdown 後 fallback；目前仍待目標 UCRT64 實際 build/run。

CPU workers 只建立或更新 CPU memory。GPU command submission、resource mapping、Present、GPU query 仍由 renderer owner thread 執行。效能採納仍須在相同硬體／driver／scene 下比較 fixed-step state、visual output、CPU timing 與 end-to-end frame cost；目前 source 接入不等於已量測效能提升。

### 8.4 Direct3D 11.1 執行模型、HLSL 前置閘門與同步界線

**HLSL／D3D11 shader optimization 前置閘門：**凡開始規劃、評估、選擇或實作任何 HLSL／D3D11 shader optimization 前，先完整閱讀 `docs/D3D_11_1_OPT_GUIDE`。該文件只作快速記憶與風險索引，不是規範性 API 文件，也不是效能保證；涉及 API、Feature Level、Shader Model、resource binding、同步語意或 feature support 的主張，必須回查對應版本的 Microsoft 官方文件。效能假說須標示硬體／driver／compiler／場景條件並實測；完成 HLSL 相關工作時同步維護該指南。未通過此閘門，不開始 shader optimization。

- Feature Level 11_1 是本專案必要目標，不等於可使用任意較新 shader feature。HLSL entrypoint、resource binding、thread-group size 與 UAV 操作必須符合實際編譯 target/profile 及 D3D11.1 API 限制。
- D3D11 immediate context 由 renderer-owning thread 序列化提交；不得假設它是可由任意 worker thread 同時呼叫的 concurrent command queue。CPU jobs 可準備資料，但不能在缺少明確同步與 context ownership 設計時操作同一 immediate context。
- D3D11.1 threading capability flags 只描述 runtime/device 支援的功能，不代表本程式已啟用 deferred contexts、command lists 或多 context submission。這些路徑必須先核對 capability，再量測 command-list recording、execution 與 resource synchronization 的總成本。
- D3D11 compute shader 與 graphics pass 共用 D3D11 command stream；不可把它描述成具有獨立 asynchronous compute queue。dispatch 後的 UAV/SRV hazard、resource unbind 與後續 draw 的順序要明確處理。
- build-time CSO 是 D3DCompiler 產生的 DXBC bytecode，不是可攜的最終 GPU ISA。runtime driver 仍可能在 Create*Shader 階段作 adapter／driver-specific translation；不得把 CSO 當成已離線固定的硬體機器碼。
- GPU query 只用 timestamp/disjoint query，透過多 frame ring 非阻塞回收。資料未 ready 就略過該 slot；不可用 Flush、同步 readback 或 per-particle GetData 取得會改變執行節奏的數字。

## 9. Render pass 與視覺重建

Native pass 順序依本 branch source owner 固定為：leg skin → yoke／pelvic-saddle skin → briefs → skirt outer → hem-facing → waistband → outer pile overlay → abdomen skin → stocking legs（遠腿先、近腿後）。Yoke／saddle 與 abdomen 分開排序：abdomen 需在 waistband／pile 後，以 source heightAboveBand 做腰帶遮蔽；不得把三個 torso mesh 合併成單一材質 pass。遠近腿必須依 HTML 的 predicate `0.78*sin(yaw)+0.10*cos(yaw)>0` 決定，不可只按固定 side order；每腿先執行 back-face pass（Cull Front），再執行 front-face pass（Cull Back）。絲襪使用 alpha blending、LESS_EQUAL depth test、depth write disabled。這是 per-leg ordering 與每腿 two-sided passes，不是 per-triangle sorting 或 OIT。

Hosiery shader 保留原始黑色 dye、denier-derived coverage heuristic、view-angle compensation、fiber retention、knit/loop/slub/wale、screen derivative filtering、rest wale tangent frame 及 strip reflection。移除 tear/hole/fray-only branches，不移除完整衣料覆蓋及必要 shadow。短裙使用 default `fittedPleat` geometry、wool tile、flannel response、pile／hem／waistband；不建立其他 wardrobe branch。

絲襪除主材質 pass 外，必須保留完整 intact-yarn shadow 對皮膚的遮蔽。silk.html 的 yarn shadow 是每腿獨立 1024×1024 color/depth target，沿固定 softbox direction 建立 orthographic caster pass；skin shader 以 shadow depth、coverage 及加權 3×3 PCF 查詢。移除 tear/hole/fray 後，只能刪除 damage-only channels／frayed contribution，不能刪除 intact coverage、depth map 或 yarn shadow 的 dirty dependencies。完整函式規格見 IMPLEMENT_DETAIL §7.9。

拉伸絲襪時，非破損的 load-induced pose/reflex 與 body swing 是可見場景的一部分；不移植 hand/glove mesh 不代表可以把它們一併刪掉。移植的是由 stocking pull state 驅動的 pose／collider／skin／cloth state update，並移除 tear-only pulse。逐函式規格見 IMPLEMENT_DETAIL §4.9。

任何 shader 的參數調整都應先與原始公式及 reference screenshot 對照。當畫面無法判定時，以幾何、數值、光照與 sampling 的嚴格檢查釐清，不憑「看起來比較漂亮」任意改公式。研究提出的 fiber BSDF、孔隙模型或 multi-scale aggregation 不是預設替代方案；須先保持 HTML shader baseline，再證明目標樣本上的效果等價或更好且成本合理。

### 9.1 HOSIERY 物理／光學輸入閘門

- 保留固定設定 120D／elastic 65；120D 只作產品／紗線標稱欄位。SI yarn-level solver 使用 λ=1.333333×10⁻⁵ kg/m；shell／patch solver 另需 μ_A（kg/m²），由線圈幾何及單位面積紗長量測／估算，不能由 D 單獨推導。
- 材料樣本輸入至少區分總紗線、ground/core yarn、cover yarn、filament count／DPF、yarn construction、covering level（若適用）、yarn cross-section、stitch length、course／wale density 與受控伸長狀態。不得由 120D 自動猜測上述欄位。
- 外觀 calibration 記錄固定腿模曲率／伸長下的 knee-to-ankle lightness difference mean／standard deviation、反射幾何與背景條件；若 shader 要用 spectral transmission／BTDF，必須另做透射量測。Laplanche 的 T_v 與 Ishizawa 的 ΔL* 是反射／色度外觀指標，不可直接當 transmission 或 alpha。
- 120D 的 HTML empirical term base=0.966 僅作 legacy baseline 保留；未取得可追溯樣本量測前，不將它改名為 physical coverage、porosity 或 opacity，也不設定推測性的 IOR／F0／roughness／DPF。
- 本閘門先交付 metadata schema、量測方法與 reference data；不表示已取得本專案 120D 實物數據或可開始定案 shader 常數。詳細研究與研究限制見 docs/HOSIERY_DENIER_AND_RENDERING.md §§2、6.10–6.13、7。

## 10. Camera 與 input

### 目前已實作的診斷相機控制

- `SilkCamera` 以 unit quaternion 保存 orientation，並快取由 quaternion 旋轉所得的 normalized right／up／forward basis。初始化值維持 focus=(0,2.36,0)、eye-focus radius=7、orthographic view height=3.96、初始 pitch=0.01 rad。
- `silk_camera_rotate` 以 world-up yaw pre-multiply、camera-local-right pitch post-multiply；兩者均累積於 quaternion，不把 pitch clamp 至有限角，也不以 world-up × forward 重建 right，因此穿越垂直視線時不會因該外積退化而翻轉。
- `silk_camera_pan` 的每 pixel world scale 為 H/P，沿 camera right/up 平移 focus；方向採用拖曳內容跟隨 pointer 的慣例，不改變 orientation 或 radius。
- `silk_camera_build_orthographic_mvp` 以同一 basis 建立 row-vector orthographic view/projection matrix，與 `solid.hlsl` 的 `row_major`／`mul(position,mvp)` 契約一致。`renderer.c` 每 frame 使用 `SilkApp.camera`，不再使用獨立的固定 MVP。
- Win32 已接上左鍵拖曳旋轉、右鍵拖曳 pan、`WM_MOUSEWHEEL` 游標錨定 zoom、mouse capture 與 gesture cleanup；禁用 context menu，Escape 關閉視窗。WndProc 不建立 mesh 或呼叫 D3D draw。
- **目前左鍵狀態：**`WM_LBUTTONDOWN` 先將 owner 設為 CONSUMED 並 capture，再執行一次 nearest-hit pick 與 `silk_renderer_pick_classify_region`。BACKGROUND（`NONE/NONE`）與 OTHER（最近命中為 torso／leg skin／saddle／briefs 等非絲襪、非裙子 surface）→ CAMERA_ORBIT；STOCKING 且 ordinary／rise patch＋drag 初始化成功 → STOCKING_DRAG；SKIRT（skirt outer／waistband／hem-facing）→ 目前 CONSUMED，等待未來獨立 skirt-drag state；settling 中若 nearest hit 為 STOCKING，會 park released patch 並以同次 press 的 captured hit 建立新 patch；invalid viewport／picker／classification、patch setup failure 仍 CONSUMED。OTHER 會 orbit 是本專案「絲襪／裙子區域外」的明確 mapping，不是穿透 picking；nearest surface 仍只有一個。WM_MOUSEMOVE 不重做 picker，只更新原 owner；WM_LBUTTONUP／focus／capture／cancel cleanup 令 left owner 與 camera gesture 結束，狀態回 NONE。Skirt drag 尚未實作，不得把裙面命中交給 stocking solver。
- **功能限制：**picker 仍是逐 triangle CPU scan，未建立 BVH/refit。Main 已接入 CPU stocking／skirt fixed-step、release settling、post-substep derived-data 與 current stocking dynamic diagnostic VB upload；使用者已確認 Debug／Release stocking pull 能正確影響 skirt solver 的可見形變。Display-frame bilateral leg pose、pull-swing 與 body-group transform 已 source-integrated；body／briefs／saddle blocker 仍使用未變形 rest geometry。Skin map／skin shader、per-leg yarn-shadow PCF 與透明 hosiery draw pass 亦已 source-integrated；body／briefs／waistband 等 diagnostic materials 仍未完成；default skirt wool／pile 已於 §32 source-integrated，runtime visual acceptance 仍待完成。注意，本輪新增 release-settling camera input gate 與 render-vertex broadphase 雖已提交，仍待目標 UCRT64 build／regression 與 D3D11.1 實機驗證；既有可見形變回報不能替代新 source 的驗收。

### Dynamic hit-testing 與 hosiery drag（CPU solver／stocking VB 已接線；runtime validation pending）

- 目前左右 stocking dynamic VB 與 picker 已使用同一組 current positions／normals；後續 body pose／skirt deformations 接通時，其他 hit-test meshes 亦必須跟實際 draw data／transform 同步。任何 BVH/refit 都要與逐 triangle reference 比較 hit distance、surface、triangle、barycentric。
- `silk_renderer_pick_classify_region` 將 picker 的 disposition／surface 一致性檢查後分類為 BACKGROUND、STOCKING、SKIRT、OTHER 或 INVALID。Win32 左鍵先 CONSUMED，再依區域變更 owner：BACKGROUND／OTHER→CAMERA_ORBIT；STOCKING 只有 patch／drag 初始化成功才轉 STOCKING_DRAG；settling 中 STOCKING 會 park 舊 released patch 後以 captured hit 重建；SKIRT／錯誤路徑保持 CONSUMED。從 down 到 up 期間不再 picker；captured pointer 可移出 client area，mouse-up 仍回到本視窗。Skirt outer／waistband／hem-facing 目前不啟動任何拖拉，未來須增設獨立 skirt-drag owner。
- Stocking drag 已接通 CPU ordinary／rise patch solver、contact production、release settling、post-substep current geometry／normal／bounds update 與 dynamic stocking VB upload；picker 讀取同一 current arrays，前景 non-stocking surface 仍為 BLOCKED，只有完全 no-hit 才開始 camera orbit。Orbit／pan 與 **held** stocking drag 互斥；button-up 後 retained release-settling patch 仍由 solver 擁有，但不再佔用 pointer，因此 settling 期間可 orbit／pan／wheel，若 settling 期間 nearest hit 為 STOCKING，Win32 會 park 舊 patch 並以該次 press 的 captured hit 建立新 patch；BACKGROUND／OTHER 允許 orbit 且不 park 舊 patch，SKIRT／INVALID 仍 CONSUMED。此行為已 source-integrated，目標 UCRT64／D3D11.1 regression/runtime 尚待驗證。SilkBodyTransform、transform-aware picker／drag／renderer／yarn-shadow mapping 亦已 source-integrated；dynamic BVH/refit、完整 skirt wool material 與視覺／效能驗收仍待後續階段。

### 滾輪 zoom

- `WM_MOUSEWHEEL` 只在沒有其他 camera／pointer gesture 時處理；Win32 screen point 先轉 client point，離開 client area 時忽略。
- wheel `zDelta` 採 exponential curve，倍率限制 1–8；每次 zoom 以目前游標下的 view-plane point 保持 anchor，並同步影響 pan 的 H/P 尺度及 orthographic MVP。`distance=7` 是 eye-focus 半徑，不是 orthographic zoom 參數。
- **實機驗收 PASS（依使用者 2026-12-18 確認）：**wheel up/down、倍率 1–8、游標 anchor、zoom 後 pan、viewport resize、pointer 位於非 client 區域時的既有處理。這些行為列為不可回歸條件；後續功能實作須維持原 camera input 行為，不再列為待驗收項目。

### 右鍵 pan

- 右鍵只執行 pan，沿同一份 camera right/up basis 更新 focus；`H/P` 是每 pixel world displacement。不得沿固定 world X/Y 或 camera forward 平移，也不得更改 yaw／pitch／radius。
- context menu 禁用；capture loss／cancel／focus loss／視窗停用均須解除 pan 狀態。

### 自由 yaw／pitch

`silk.html` 的 `positionCamera` 提供 radius=7 的 orthographic orbit 語意；本專案刻意不採用 HTML 原本窄 pitch clamp。yaw 可累積任意圈數；pitch 亦不 clamp、不在穿越垂直方向時反向摺返。camera、renderer、未來 pick ray、drag plane、pan 與 shadow camera input 必須共用同一 orientation／basis。

## 11. Diagnostics 與 Debug

Debug build 由 C macro 啟用 instrumentation；Release 不包含 profiling/test-only 路徑。Debug 應：

- 先檢查 inherited CRT `stderr`：若 `GetFileType` 為 disk／pipe，保留該 handle 並跳過 `AttachConsole`／`AllocConsole`，避免 console attach 替換 process standard handles；否則才 attach parent console，失敗再建立 console。只有 CRT handle 無效時才將 `stderr` 接至 `CONOUT$`，不得覆蓋 shell 的 `2>&1` 重導向。
- 人工 log 預設寫至 executable directory 下的 `tests/debug.log`；若 `stderr` 已明確重導向至 disk file／pipe，則保留該外部目的地並略過 fallback log file，讓呼叫端指定的路徑成為唯一 log destination。記錄 timestamp、thread、module、event、重要數值、HRESULT／Win32 error。
- QPC CPU scopes 聚合 count、min、max、average、total。
- **Source 已接入 Debug-only GPU profiler：**8-slot timestamp/disjoint ring；每個 render frame 最多一個 disjoint query，至少延後 3 frames 才 poll；使用 immediate context 與 `D3D11_ASYNC_GETDATA_DONOTFLUSH`，每 frame 只輪詢 oldest slot 一次。`S_FALSE` 不等待、不 busy-loop；不呼叫 `Flush`。
- GPU summary 分別記錄 `renderer.scene_draw_gpu`（back-buffer clear／opaque／skin／hosiery draws，不含 yarn-shadow／Present）與 `renderer.yarn_shadow_gpu`（只有 dirty caster redraw 時有樣本）；另列 count/min/max/average/total、dropped samples 與 query errors。這些 scope 不等同完整 frame time 或 FPS。
- 收集關鍵物理與渲染資料：patch size、rise-node count、substep count、collision corrections、face samples、skirt constraints、upload bytes、draw calls、shader failures、device removed。
- WM_CLOSE 只發出 shutdown request；由主流程先釋放 renderer／swap chain，再銷毀 HWND，最後輸出一次 summary、flush log 並關閉。正常與 fatal shutdown 均遵守反向資源生命週期；未完成 query 不阻塞 shutdown。
- 缺少 GPU timing support 時停用 profiler 並保留 CPU timing／錯誤記錄，不使 renderer 初始化失敗。

最新人工 runtime 紀錄見本文件 §35：tests/debug.log 記錄 renderer.scene_draw_gpu n=953、average 26.2997 ms，renderer.yarn_shadow_gpu n=469、average 0.7791 ms，gpu_dropped=4、gpu_query_errors=0。scene_draw_gpu 包含 back-buffer clear 與 scene draws，但不含 yarn-shadow／Present；yarn_shadow_gpu 只計實際 dirty caster redraw。兩者均非完整 frame time／FPS，亦不可與 CPU QPC scopes 相加。CPU scope 另見 §35；所有數值只代表該次 Debug 操作軌跡。

## 12. 實作階段與完成閘門

以下總圖是跨文件的實作流程索引，不是已完成程式的現況圖。實線表示必要資料／驗收依賴；3A 與 3B 在靜態 scene contract 穩定後可平行開發；優化分支只有在 reference baseline 通過且 profiling 指出瓶頸後才能進入。

```mermaid
flowchart TD
    A0["0. 規格、分支與 silk.html source audit"] --> A1["1. UCRT build、Win32 window、D3D11.1 device、diagnostics"]
    A1 --> A2["2. Immutable math／profile／asset foundations"]
    A2 --> A3A["2A. Body／leg skin geometry"]
    A2 --> A3B["2B. Hosiery charts／rest state"]
    A3A --> A4["3. Rise canonical graph → pelvic saddle → fitted briefs"]
    A3B --> A4
    A4 --> A5["4. Skirt hull → fitted rest mesh → simulation links／render map"]
    A5 --> A6["5. Leg colliders／attributes → scene validation"]
    A6 --> A7A["6A. Faithful renderer／shadow baseline"]
    A6 --> A7B["6B. Camera／picking／CPU stocking reference"]
    A7A --> A8["7. CPU skirt reference + display／fixed-step integration"]
    A7B --> A8
    A8 --> A9["8. Freeze numerical、interaction、visual baseline"]
    A9 --> A10["9. End-to-end profiling／bottleneck attribution"]
    A10 --> Q{"有可重現的 end-to-end bottleneck？"}
    Q -- "No" --> KEEP["保留已驗證 baseline"]
    Q -- "Yes" --> R{"候選優化所在路徑"}
    R -- "CPU independent work" --> CPU["Immutable reuse、disjoint jobs、deterministic reductions"]
    R -- "GPU rendering" --> SHADER["先讀 D3D_11_1_OPT_GUIDE，再核對 Microsoft API 文件"]
    R -- "Coupled simulation" --> GPU["單一 authoritative owner；完整 stocking → contact → skirt → derived-data pipeline"]
    CPU --> V["逐 fixed-step 數值、畫面與 end-to-end 成本驗證"]
    SHADER --> V
    GPU --> V
    V --> PASS{"等價性閘門通過且 end-to-end 成本下降？"}
    PASS -- "Yes" --> ADOPT["採納候選；保留 CPU reference／回退路徑"]
    PASS -- "No" --> REJECT["拒絕或回退；保留上一個已驗證版本"]
    REJECT --> A10
    ADOPT --> RELEASE["9. Package、UCRT import、clean-machine acceptance"]
    KEEP --> RELEASE
```

| 階段 | 交付內容 | 進入下一階段前的驗收 |
|---|---|---|
| 0. 規格／source audit | 讀取 WORK_PROMPT、兩分支規格、silk.html 與材料研究；記錄 branch／blob、來源優先序及 project override | HTML 函式與 shader source anchors、固定 scope、foundation-only native evidence、未知事項均有定位；不把 foundation 的實作狀態當成 dev 現況 |
| 1. Build／platform skeleton | UCRT build script、Win32 window/message pump、D3D11.1 FL 11_1 device、QPC、diagnostics、partial-init cleanup | debug/release/clean；FL 11_1 明確成功或可定位失敗；PE import audit；stderr 重導向不被 console attach 覆蓋；一般／最小化狀態下 close 均可結束程序；錯誤路徑及單次 shutdown summary 可測 |
| 2. Static scene／CPU geometry | Immutable math／profile、geometry、scene、skirt owners 與 CPU jobs 已 source-integrated。 | 最新 `tests/compile.log` 的 Debug regression 為 **3,265,455 assertions PASS**，113-step serial／parallel stocking-to-skirt trajectory match、jobs regression 與 deterministic wool_test 均通過；Release 依政策不執行獨立 regression executables。這些 log 不替代 HTML golden-state comparison。|
| 3A. Renderer baseline | 已整合 skin maps／WIC、torso／briefs／skirt／hosiery materials、兩腿 intact-yarn shadow caster／PCF receiver、透明 pass 與 192×1 hem edge texture。 | Debug／Release 各編譯 19 個 SM5.0 entrypoints，並完成 package／PE audit；`tests/debug.log` 記錄 FL 11_1、508 frames、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors。使用者回報最新 Debug／Release 所有畫面功能正常。仍缺 D3D11 debug-layer resource-hazard audit、逐材質 pixel/reference comparison、120D 實物校準與 clean-machine acceptance。|
| 3B. Camera／interaction／CPU reference | 已實作 quaternion free yaw/pitch、orthographic camera/MVP、RMB pan、cursor-anchored wheel zoom（1–8）、nearest-hit region routing、ordinary／rise stocking drag、release settling／re-grab、CPU solver 與 body transform；src/pointer_state.h 由 WndProc 與 regression 共用 pointer-owner transitions。 | 最新 target Debug regression 已包含 silk_test_camera_input_trajectory 與 silk_test_pointer_state_transitions；debug.log 有 patch／settling／re-grab／orbit 等互動事件。仍需真實 Win32 capture-loss／focus／resize／coordinate replay 及 HTML numerical reference。|
| 4. Skirt／fixed-step integration | CPU skirt reference、contact transaction、dirty render flush、dynamic outer／hem VBs 與 single-owner hem edge profile 已 source-integrated。 | 最新 Debug regression 的 113-step serial／parallel trajectory 比較 stocking／contact／skirt／render-derived state digests，兩路徑相符；Debug runtime log 與使用者回報提供 integrated visual smoke。仍缺 HTML 每步 state comparison、完整 pose／strain／normal acceptance、D3D11 debug-layer hazard audit 與獨立 pixel comparison。|
| 5. Correctness baseline freeze（進行中） | `silk_test_serial_parallel_pull_trajectory` 逐 1/90 s step 比較六類 state digests；camera pointer-delta trajectory、pointer-owner transitions、`silk_test_body_pose_reflex_reference`、450-step `silk_test_body_swing` 與 450-sample `silk_test_body_transform_animation` 均已納入目前人工 Debug regression。 | 最新人工 `tests/compile.log` 的 Debug **3,265,455 assertions PASS**，並記錄 113 fixed-step serial／parallel trajectory match、jobs／wool tests；Release 依政策完成 19 個 CSO 與 package／PE audit，但不執行 regression。最新 `tests/debug.log` 記錄 FL 11_1、508 frames、13 CPU metrics、2 GPU metrics、4 dropped、0 errors；GPU scene draw 26.2681 ms（n=504）、yarn shadow 0.7684 ms（n=113），均非完整 frame time。camera pointer-delta helper／API trajectory 已由這次 Debug log 覆蓋，但仍不等同 Win32 message／capture replay。之後仍須完整 HTML golden values／容差、Win32 message/capture replay、pose／strain／normal trajectory 與 hardware／driver／scene metadata。此階段未完成。|
| 6. Profiling／bottleneck attribution | CPU scope、GPU timestamp ring、upload／memory／sync metrics、end-to-end benchmark | 證明瓶頸所在；記錄 build hash、硬體、driver、解析度、場景及畫質；不以 FPS 單一指標決策 |
| 7. Optimization candidates | 先做 immutable reuse／安全 CPU jobs／dirty updates；shader candidates 遵守 §8.4；simulation GPU migration 採完整耦合路徑 | 每候選有明確 owner、read/write set、barrier、precision、memory 與視覺風險；未通過逐步及整體驗證不採納 |
| 8. Candidate acceptance | CPU/GPU fixed-step state comparison、collision/contact/strain/normals、pixel diff、GPU/CPU timings 與 memory footprint | 誤差在預先定義容差內，no-tear／ownership invariants 成立，且 end-to-end frame cost 確實下降；否則回退 |
| 9. Release | package、CSO／textures staging、UCRT import audit、clean-machine launch、fatal-path／shutdown summary | 不依賴 MSYS2 runtime 或建置工作目錄；缺資產／CSO、device removed、resize、close 等路徑可定位 |


3A 與 3B 可在靜態 geometry layout、resource ownership 及測試輸入已凍結後平行開發；4 必須等兩者完成才能整合。最新人工 `tests/compile.log` 記錄 Debug regression **3,265,455 assertions PASS**、113 fixed-step serial／parallel trajectory match、jobs／wool tests；Debug／Release 各編譯 19 個 SM5.0 entrypoints 並完成 package／PE audit，Release 依 build policy 不執行 regression executables。`tests/debug.log` 記錄 Feature Level 11_1、508 frames、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors；GPU scopes 為 `renderer.scene_draw_gpu` 26.2681 ms（n=504）及 `renderer.yarn_shadow_gpu` 0.7684 ms（n=113），不是 full-frame time／FPS。`silk_camera_rotate_by_pointer_delta` 與其 camera API trajectory 已在最新 Debug regression 中通過；這不取代 Win32 message/capture replay。使用者回報最新 Debug／Release 所有畫面功能正常；沒有本輪原始 screenshot／pixel diff。Stage 3A／3B／4 仍未完全完成；Stage 5 尚缺完整 HTML golden values、Win32 input/capture replay、pose／strain／normal comparisons、debug-layer audit、per-material pixel acceptance 與 hardware metadata。單次 Debug trace 沒有 Release runtime timing 或 A/B，未批准新的效能最佳化採納；保持 CPU reference 與現有 solver order.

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
        T0 --> T1["[source 已接線；待目標驗證] silk_body_swing_step(step)"]
        T1 --> T2{"held / release-settling patch？"}
        T2 -- "Yes" --> T3["silk_stocking_step_cpu_reference：old-state coupling / integration"]
        T3 --> T4["one-sided + own/peer radial collision；face correction OR rise-copy sync"]
        T4 --> T5["stocking contact deposit：silk_stocking_deposit_leg_patch_contact／silk_stocking_deposit_rise_patch_contact → silk_skirt_deposit_collision_contact（post-collision max）"]
        T2 -- "No" --> T6["skip stocking solver / contact deposit"]
        T5 --> T7["silk_skirt_step_cpu_reference：air → Verlet → PBD → hull collision"]
        T6 --> T7
        T7 --> T8["accumulator -= step；repeat"]
        T8 --> F5["all substeps complete"]
        F5 --> F6["[source 已實作；待目標驗證] dirty only：silk_skirt_flush_render_mesh（once）"]
        F6 --> F6a["[source 已實作；待目標驗證] outer／hem dynamic VB WRITE_DISCARD；waistband static"]
        F6a --> F8["active patch：silk_stocking_update_derived_data（已接線）"]
        F8 --> F8b["leg-skin dynamic VB WRITE_DISCARD（pose dirty 時）"]
        F8b --> F8a["stocking dynamic VB WRITE_DISCARD（已接線）"]
        F8a --> F7["[source integrated; target validation pending] silk_main_update_body_transform + body-composed renderer/picker/drag"]
        F7 --> F9["silk_renderer_update_yarn_shadow：local body-space caster／receiver；geometry version or local-light direction threshold dirty refresh"]
        F9 --> F10["silk_renderer_draw：opaque skin + per-leg yarn PCF receiver → HOSIERY far-to-near alpha pass"]
        F10 --> F11["UNORM_SRGB RTV output → silk_renderer_present；Debug GPU timestamp/disjoint ring source-integrated；target validation pending"]
    end
    W5 --> F0
    I1 -. "next frame consumes state" .-> F2
    F11 --> Z0
    Z0 --> Z1["silk_renderer_destroy"] --> Z2["silk_jobs_shutdown：join workers"] --> Z3["silk_scene_destroy：free CPU scene owners"] --> Z4["silk_debug_write_summary → silk_debug_shutdown"]
```

`silk_body_calculate_pose_travel` 是 scene 建置時的 pose-row／collider-travel 預計算，不是每 frame 重算；`silk_body_update_reflex_pose(display_dt)` 在 accumulator 前每 display frame 執行一次。`silk_body_swing_step(step)` 對應 HTML `physics(step)` 開頭的 pull-swing／tension update，已 source-integrated；必須每個 fixed substep 執行，即使沒有 active patch，仍待目標 UCRT64 regression 驗證。`silk_main_update_body_transform` 亦已 source-integrated：在 fixed-step／post-substep uploads 後、draw 前更新共享 body transform；renderer、picker、drag 與 yarn-shadow light mapping 使用一致座標契約。每一 substep 保持 `dressHull.clear → body swing/tension → stocking physics/collision → contact deposit → skirt step`；全部 substeps 完成後才 flush 一次 skirt render mesh。

HTML 對照：`animate(ms)` → `silk_app_run_frame`；`tickReflex(dt)`／`setLegPose` → display-frame reflex／pose；`physics(step)` → pull-swing、stocking solver、contact deposit；`drape.step`／`drape.flush` → skirt substep／post-substep flush；`yarnShadows()`／`renderer.render()` → shadow update、draw、Present。來源定位見 §14 及本 branch `SILK_REF.md` §§2、5–8、14.10。

foundation branch 的舊 native frame 曾先更新 CPU skirt，再於 renderer draw 執行 GPU stocking compute，並以 drag-path approximation 產生 skirt contact；這是另一 branch 的歷史實作，不是本圖的順序。本 branch 以 `silk.html` 同一步 contact dependency 為準，CPU reference 是第一個 authoritative solver。

## 13. 驗收矩陣

最低測試場景：

- Math/profile／geometry scalar：20 個 leg landmarks、14 個 torso sections、12 個 thighArch landmarks、adductorWidth 的 cosine rail selection／medial interpolation、thighSurface 的左右側與 pelvis blend fixtures、257-entry archOffsets 的 contour／端點取樣、derived torso top、profile owner copy、Hermite interpolation 與 endpoint clamp；torsoSection、legCenter、halfDepth、pelvicSurface、halfPelvis 的左右側／anterior-posterior／closure fixtures。 Hosiery UV course mapping 另測左右 legAzimuth、saddle course offset、rise top height 與 invalid-input output preservation。
- 幾何：左右 leg skin chart（18,189 vertices／102,528 indices per side）、source winding、side-specific saddle omission、UV／normal seam、bounds 與 zero-normal vertices；hosiery chart／八條 rise bridge、共享 pelvic saddle、rise graph、briefs evaluator／完整 mesh builder，以及 skirt collision-hull owner 均有 regression fixtures。silk_scene_validate_stocking 另須拒絕非 finite 或非 unit-or-zero 的 rest normal／rest wale、超出 [0,1] 的 UV 及負 stretch；silk_test_scene_geometry_owner 已新增四類 malformed-input assertions，但尚未執行。silk_test_skirt_collision_hull 另檢查 skirt simulation owner、3,078 nodes、20,736 constraints、calm-pose repeatability、wind／stocking wake、reset 與 destroy。
- 拾取：前景 body/briefs 遮擋、絲襪各區段、兩腿、極端 yaw/pitch、視窗縮放後 ray mapping。
- 拉伸：普通 leg patch、跨 rise stitch patch、四周鄰接、own/peer radial collision、五種 face interior samples、release settling、超過原 tear threshold 的 bounded no-tear policy；確認 pointer 保持 active，沒有 tear/release side effect。現有 solver regression 覆核 1/90 s integration、ordinary／rise displacement、rise copy equality、invalid dt／contact hull、0.98 s park 與 contact deposit；collision fixtures 覆核 padding／fallback／face sample participants／in-place order／three-round cap／early exit；derived-data fixtures 另覆核 ordinary tangent-frame strain、rise edge strain 及 chart-copy propagation、current normals／U seam／joined rise normals、bounds containment、失敗時 atomicity 與 park 後 bounds restore。新 derived-data source/tests 尚未在目標 UCRT64 Debug／Release build／run；舊 compile.log 不得用作新 PASS。
- Pose：在相同 pull trajectory 下比較 onset、reflex response、反側 leg follow、body balance、collider row center、skin/cloth vertices、normals/bounds；確認移除 tear pulse 不會移除非破損 pose response。
- Yarn shadow：靜止、拉伸、不同 body orientation 與 geometry dirty 時比較 intact coverage、depth、PCF skin shading；確認 no-tear path 不會把完整 yarn shadow 清空。
- Camera：yaw 多圈連續旋轉、pitch 穿越垂直方向、不同 view size／zoom 下的 anchor 不漂移、zoom 後 RMB pan 仍沿 camera right/up、distance 與 orientation invariants、resize 後 MVP／ray mapping、focus loss/capture loss；silk_test_camera_input_trajectory 覆蓋 API 級操作序列，但不替代 Win32 event/capture replay。
- Renderer：每個 pass 的 blend/depth/cull state、兩腿順序轉換、近遠透明交疊、intact yarn shadow 與 dirty refresh、貼圖缺失／CSO 缺失／resize／device removed。
- Hosiery material：固定 120D／65 elastic／black dye；以相同 view/light/scale 比較 coverage、stretch retention、knit frequency、fwidth minification、wale direction 與 anisotropic strip lobe。所有未經產品測量的物理參數須標示 uncalibrated。
- Skirt：重力初始 calm pose、wind cycle、stocking contact deposit、三輪 constraints、separatePanels、hem-facing／edge shadow 更新。
- Packaging：debug/release/clean；執行檔旁的 shader/、textures/；UCRT imports；不在 MSYS2 環境下啟動。
- Diagnostics：stderr、tests/debug.log、每個 fatal path、視窗關閉 summary、GPU query ring 未完成資料的安全關閉。

未在目標 GPU 上實際執行，不得宣稱通過視覺驗收；CI／WARP 成功也不能取代真實硬體透明排序、shader precision 與效能量測。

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
| §4 原始參數、材料意義與校準界線 | IMPLEMENT_DETAIL §§0.3、7.10–7.10.1；材料研究見 HOSIERY_DENIER_AND_RENDERING.md |
| §5–6 架構、build/package、runtime module boundary | IMPLEMENT_DETAIL §§0.4、1–3、2.5–2.7、3.9–3.11、7.1.1–7.1.3、7.5.1 |
| §7 display frame、fixed-step 與主要資料相依 | IMPLEMENT_DETAIL §§2.6、4.10–4.11、5、8–8.1 |
| §8 CPU/GPU 最佳化、shader gate 與同步 | IMPLEMENT_DETAIL §§2.4–2.7、3.7–3.11、4.6–4.11、5.3–5.7、7.3、7.11.1–7.11.9、8–8.1；HLSL 前置閱讀為 D3D_11_1_OPT_GUIDE |
| §9 材質、陰影與 draw passes | IMPLEMENT_DETAIL §§7.1–7.2.1、7.5–7.10.3、7.11.7 |
| §10 相機、拾取及 pointer | IMPLEMENT_DETAIL §6、§4.1–4.5、§4.10 |
| §11 debug／量測 | IMPLEMENT_DETAIL §§2、10、14.34；D3D_11_1_OPT_GUIDE 的 GPU timestamp query 小節 |
| §12 implementation phases；§12.1 逐函式 runtime call flow | IMPLEMENT_DETAIL §0.4 提供階段定位；函式呼叫次序與 display／fixed-step 邊界見 §8.2；詳細契約見 §§1–8、10 |
| §13 驗收矩陣 | IMPLEMENT_DETAIL §§3–8、10–11 |

尚未實測的 policy、GPU candidate 與未校準材料參數，必須在 Detail 中標示狀態與驗收方式；Plan 列出候選流程不代表已批准、已實作或已達成。


## 16. 2026-12-19 release-settling input and render-flush follow-up

The retained release patch has solver ownership but must not retain pointer ownership. While a stocking drag is held, it continues to own capture and camera gestures remain blocked. After button-up, retain the patch for CPU release settling but allow orbit, pan, and wheel zoom; do not run a second stocking pick or replace retained patch data. Button-up and cursor priority must respect a camera gesture started during settling. Capture/focus loss continues through common cleanup.

The latest pre-follow-up Debug log reports skirt.render_flush avg 24.4366 ms (n=924), stocking.derived_data avg 12.8031 ms (n=506), skirt.fixed_step avg 6.9016 ms (n=4558), and stocking.fixed_step avg 3.7740 ms (n=2588). simulation.fixed_step_batch avg 44.3564 ms includes the nested solver scopes and must not be added to them. renderer.diagnostic_pass is a CPU scope around diagnostic submission/Present, not GPU time. These are baseline diagnostics, not a before/after result.

Extend the existing conservative row-maximum rejection into render-vertex collision: definite misses skip exact angle interpolation, while potential candidates preserve the exact sampler and projection. Test fractional heights and angular positions before deposit, after deposit, and after clear. Do not yet change full-chart derived-data, normal accumulation, solver iteration/order, D3D context ownership, shader/material path, or GPU migration. Re-run UCRT64 Debug/Release and the same lift/release trajectory before adopting any performance claim.


## 17. 2026-12-19 CPU jobs core and release-settling hit-test follow-up

This update turns the CPU worker pool from a proposed optimization into a project execution pillar while retaining the existing CPU reference algorithms and dependency order.

- `src/jobs.c`／`src/jobs.h`: bounded Windows worker pool, synchronous `parallel_for`, caller-thread participation, bounded queue fallback, callback failure aggregation, completion barrier and explicit shutdown. Pool initialization occurs before scene construction; shutdown joins workers before CPU scene owners are freed.
- Scene construction: parallel left/right leg-skin and hosiery chart builders, then join before rise-stitch graph construction; bilateral radial colliders use independent side outputs.
- Runtime: ordinary/rise stocking force-velocity snapshot passes, two chart-local derived-data staging ranges, skirt render-map construction, render-vertex flush interpolation, final panel-column correction and hem-facing vertex construction.
- Serial boundaries remain explicit: shared-face correction, collision and canonical-copy operations; contact-field max reductions; skirt in-place Verlet and three-round PBD; shared-vertex normals, seam reductions, edge-shadow profile; every D3D11 immediate-context call.
- `tests/jobs_test.c` and a separate `jobs_test.exe` target are added to `make test`; exact-coverage cases include both remainder 1 and remainder 2 for three partitions. The tests are source changes, not a recorded PASS.
- `src/renderer_pick.c` now uses `SilkSkirtSimulation.render_mesh`／`hem_facing_mesh` when initialized, matching the CPU owners uploaded to dynamic renderer slots 8／9; geometry-only fixtures retain a rest-mesh fallback. `tests/math_test.c` checks that a moved skirt in front of stockings is BLOCKED/SKIRT, then ceases to block when moved behind the same stocking triangle. This regression is source-only until UCRT64 execution.
- Historical 2026-12-19 behavior: during settling, BLOCKED and STOCKING hits were consumed and only NONE orbited. This was superseded by the 2026-12-20 region map in §18: BACKGROUND／OTHER orbit, STOCKING requires successful patch initialization, SKIRT remains CONSUMED until a dedicated skirt-drag state exists, and INVALID／settling STOCKING remain CONSUMED.

User-reported pre-change state: Debug and Release both show correct stocking pull affecting the skirt solver, with noticeably improved frame pacing versus the earlier build. The remaining reported defect was a left-click on the hosiery region during roughly 2–3 seconds after rebound being treated as camera motion. The source correction addresses the identified picker bypass, but has not been built or hardware-tested here. The added CPU jobs may change performance, but no improvement is claimed until same-machine measurements are recorded.

The existing compile/debug logs predate this update and were not edited. Local clone/build is unavailable in this tool environment; target MSYS2 UCRT64 Debug/Release build, `make test`, package/import audit and Windows D3D11.1 interaction remain mandatory acceptance steps.


## 18. 2026-12-20 left-button hit-region routing

Every left-button press is a single classified gesture: `WM_LBUTTONDOWN` first assigns CONSUMED and captures the pointer, performs one nearest-hit query, then validates the result through `silk_renderer_pick_classify_region`. BACKGROUND (`NONE/NONE`) and OTHER (nearest body／skin／saddle／briefs surface) route to CAMERA_ORBIT; STOCKING routes to STOCKING_DRAG only after ordinary/rise patch and drag initialization succeed; SKIRT (outer／waistband／hem-facing) remains CONSUMED until button-up because native skirt dragging is not implemented; INVALID, stale viewport, picker failure and patch setup failure also remain CONSUMED. During settling, a STOCKING hit parks the old released patch and attempts to establish a replacement from that press's captured hit. A dedicated skirt-drag state and solver path are future work.

WM_MOUSEMOVE never re-runs the picker or changes the owner. It only updates the already-selected stocking patch or rotates the camera, while CONSUMED ignores movement. WM_LBUTTONUP ends the left owner and sets it to NONE; focus/capture/cancel/deactivation/close/shutdown cleanup ends both left and right owners, sets camera gesture to NONE and releases shared capture once. A left-up without a left owner remains a no-op and cannot terminate right PAN.

Target acceptance: hosiery→move across other areas; skirt→move onto hosiery; body／skin／saddle→orbit; background→orbit; settling-hosiery click→old patch parks and same press begins replacement; settling BACKGROUND／OTHER clicks orbit without parking old patch; release outside window; focus/capture cancellation; and right-pan capture unaffected by unrelated left-up. Source regression tests were added, but target UCRT64 build／test and Windows D3D11.1 runtime validation remain pending.


## 19. 2026-12-20 immediate hosiery re-grab during release settling

Settling-time STOCKING is no longer CONSUMED. After the initial nearest hit classifies as STOCKING, Win32 validates and parks the released interaction through silk_stocking_park_released_patch(), clears the old SilkStockingInteraction, and constructs a replacement ordinary／rise patch from the hit already captured for this press. This mirrors the original HTML sequence (hit/contact/barycentric/UV first, then parkPatch(), then create the new patch); it deliberately does not perform a second pick after resetting the current mesh. The affected chart(s) return to rest positions／normals, zero stretch and rest bounds before the new patch advances. The tail of the previous rebound can therefore snap to rest on re-grab; a multi-patch velocity/state rebase is not implemented.

A BACKGROUND／OTHER click while the old patch settles still routes to CAMERA_ORBIT and leaves the patch alone. SKIRT／INVALID remain CONSUMED. The old solver retains its 0.98 simulation-second auto-park fallback. The renderer pick is taken from the current/deformed mesh, whereas the ordinary builders validate against rest positions; therefore the re-grab branch uses explicit captured-hit builder variants that retain the captured contact but validate triangle indices／barycentric weights／UV against the rest topology. Normal initial-grab builders remain strict. stocking_render_upload_pending makes the main loop synchronize the parked CPU mesh to the D3D11 vertex buffers even when the frame contains no fixed step.

A new math-test fixture covers rejection while held, nonzero deformed hit positions, rejection by strict rest-hit builders, acceptance by captured-hit builders, ordinary／rise chart restoration, and rebuilding／starting a new drag from the same pre-park hit. The user explicitly confirms all previously requested validation items passed; these pre-existing results are recorded as PASS without re-reading the manual logs. That confirmation does not establish that this later source revision or its new fixture has been built/run. Target UCRT64 Debug／Release, make test, package／PE audit and D3D11.1 immediate-re-grab runtime acceptance remain to be rerun for this change.


## 20. 2026-12-20 shared non-tear pose-travel sampler

The source-derived full-load leg displacement is now exposed as `silk_geometry_sample_leg_pose_travel`. The radial leg-collider builder uses the same internal sampler for every one of its 257 height rows; its original double-precision row-height evaluation is retained. Regression source independently recomputes the source smoothstep/available-width formula for both sides and all collider rows, and checks invalid-input output preservation. The public sampler also rejects heights outside the closed leg-curve interval (0…3.92 model units) rather than inheriting the generic curve sampler's endpoint clamp; failed lower- and upper-bound queries preserve all caller output components.

This is a prerequisite for `silk_body_calculate_pose_travel`, not completion of body pose/reflex. No skin or hosiery rest/current vertices, live patch state, rest-wale, chart normals/bounds, rise-stitch anchors, renderer streams, reflex state, swing transform or yarn shadow are changed by this sampler. The next integration must update those CPU-owned dependants transactionally and only then publish dynamic vertex buffers. The new regression has not been executed in this environment; target UCRT64 Debug/Release and `make test` remain required.

This records the sampler-only intermediate snapshot. It is superseded by §21, which wires the source-derived reflex and bilateral leg-pose transaction into the main display-frame path; the new integration is still awaiting target build/test/runtime validation.

## 21. 2026-12-20 display-frame reflex／bilateral leg-pose integration

依原始 silk.html §43325–43530 與 IMPLEMENT_DETAIL §4.9，將 non-tear reflex response 接入 display-frame（固定步 accumulator 之前，每 frame 一次）。src/body_pose.c／.h 新增 app-owned pose controller：依 source onset／load-rate excitation／critically-damped response 更新 active 與 contralateral leg amount；tear pulse 與 damage-relief 不移植。Full-load pose-travel 乘以當前 pose amount 後，左右兩側 skin positions、hosiery rest/current positions、rest-wale、normals／bounds、joined rise normals、collider centers 與 canonical rise rest positions 一併更新。

Live ordinary／rise patch 的 current-minus-rest displacement 會保留；對應 patch nodes 的 cached rest normal 與 previous position 亦在 commit 時重設至新姿勢，避免下一個 fixed step 將姿勢位移誤認成速度或沿舊 rest normal 投影。Stocking strain 的 anchor load 改為 current anchor 相對當前 posed rest anchor，符合 HTML updateMeshStrain；drag 的初始 anchor rest 仍保留供 solver target offset compensation。Renderer leg-skin slots 2／3 改為 dynamic VB，main loop 在 CPU pose／fixed-step 完成後同步 skin／hosiery streams。

新增 math-test source 檢查 travel sign／invalid input、pose amount scaling、雙側 geometry／collider 更新、active patch frame rebasing、pose release 回復與 no-op。這只是 source-level integration：本環境無 UCRT64／Windows SDK／D3D11 runtime，未執行 Debug／Release build、make test 或硬體驗收；不得將使用者回報的 continuous-drag Debug／Release PASS 延伸為本輪新 pose source 的 PASS。Pull-swing、body transform／world matrix、yarn-shadow update、正式材質與透明 renderer 仍待實作。


## 22. 2026-12-20 HOSIERY shader／transparent draw pass first slice

本輪從 branch HEAD 5d93615ef743b58195f46d01959715be555d2977 開始；本次 source changes 依 HTML、IMPLEMENT_DETAIL 與 D3D11.1 guide 過濾後才參考 foundation branch。foundation 的 StructuredBuffer／SV_VertexID／compute-owned particle data 與本 branch CPU-authoritative SilkStockingMesh 不相容，未整段移植。

- 新增 shaders/hosiery.hlsl，並在 Makefile 設定由既有 tests/shader_checker.c 產生 SM5.0 VS／PS CSO 的 build rules；本輪未實際執行 shader compile。固定黑色 dye 與 120D legacy empirical term（base=0.966）、view-angle compensation、stretch fiber retention、knit／loop／slub／wale、pixel-stage fwidth filtering、rest-wale tangent 與 elongated softbox／rim reflection均保留；tear／hole／fray／integrity-mask-only branches 不移植。0.966 不代表物理 opacity／porosity。
- src/renderer.h／src/renderer.c 增加獨立 36-byte hosiery attribute stream，與既有 24-byte position／normal stream分離；每 display update 同步 UV、rest-wale、rest-position、stretch。新增 alpha pipeline、LESS_EQUAL、depth-write disabled、per-leg back-face（Cull Front）後 front-face（Cull Back）兩次 draw，遠腿 predicate 依 HTML 0.78*sin(yaw)+0.10*cos(yaw)>0。
- HTML 192×1 edgeTexture 改由目前 skirt render mesh top row 建立 GPU RGBA texture／SRV／sampler；初始化配置，dirty skirt flush 後更新，供 hosiery hem-light／air response 使用。這是 contact/hem input，不是每腿 yarn shadow。
- textures/skin_photo.png、skin_grain.png、skin_dermis.jpg 從 silk.html Data URI 原樣解碼成獨立檔案，依 MIME 保留副檔名；Makefile 會複製至 executable-adjacent build/textures/ 與 package dist/textures/。這三張是 skin maps，不是 hosiery yarn tile；固定 black path 的 patterned=0 不使用 pattern-only yarn tile，brushed wool 仍由 CPU generator 產生。
- 目前只完成 HOSIERY shading／alpha pass 與 dynamic hem edge input 的 source slice。尚未實作每腿 1024×1024 intact-yarn color/depth targets、skin shader 3×3 PCF consumer、WIC texture loading／skin material、sRGB render-target conversion／encoding、材質校準與 screenshot acceptance；Stage 3A 仍 incomplete。

本輪沒有目標 MSYS2 UCRT64／MinGW-w64、Windows SDK、D3D11 runtime 或 HLSL compiler，因此沒有執行 Debug／Release build、make test、shader compile、package／PE import audit 或硬體測試。舊 tests/compile.log／tests/debug.log 是本輪前的人工紀錄，不能驗證本輪 source。下一步先在目標 UCRT64 compile shader／C、修正 compiler errors，再做 FL 11_1 runtime 與 transparency／camera-yaw／drag／release acceptance，之後補完整 yarn shadow 與 skin consumer。

## 23. 2026-12-20 pose-travel regression reliability and HOSIERY yarn-shadow caster

- pose-travel sampler 明確拒絕 leg-chart closed domain 外高度 [0,3.92]；generic curve endpoint clamp 不變。`tests/math_test.c` 新增合法最大高度 regression；Makefile 對 math/jobs test executable 加入 `FORCE` prerequisite，每次 `make test` 都重編。
- 新增 `shaders/hosiery_shadow.hlsl` 與 SM5.0 VS/PS build rules；renderer 為左右腿各配置獨立 1024×1024 RGBA8 intact coverage RT/SRV 與 R32 depth SRV/DSV，caster 使用 current dynamic hosiery vertex streams，依 geometry version dirty refresh。
- 固定 black 120D、patterned=0、no-tear path 的 fray channel 為零；不建立 integrity、tear、hole、fray texture 或 UI。這是 offscreen shadow data slice，不是已完成 skin shading。
- Shader blob loader 改以 `GetModuleFileNameW` 取得 executable path，逐步擴大 buffer 並從 executable-adjacent shader directory 載入，避免 current-working-directory 依賴。
- Stage 3A 仍 incomplete：skin-side weighted 3×3 PCF、WIC skin maps、正式 skin shader、output sRGB verification、材料量測／校準及目標平台 screenshot/runtime acceptance 未完成。
- 本輪環境沒有 UCRT64／Windows SDK／D3D11 runtime／HLSL compiler，因此 C build、`make test`、shader compile 及硬體驗收均未執行；不得以舊 `tests/compile.log` 或 `tests/debug.log` 宣稱 PASS。
## 24. 2026-12-20 independent skin maps and hosiery shadow receiver

- Test fixture repair: tests/math_test.c no longer shallow-shares the mutable skirt-hull arrays used by contact deposit/clear. Both affected fixtures own copies of hanging, base_row_max_radius and row_max_radius as well as their local contact/radius arrays; scene geometry is validated after each mutating stocking regression. This preserves production validation rather than suppressing it.
- src/resources.c／.h: WIC loads the three existing skin maps independently from executable-adjacent textures/, validates dimensions/byte counts and owns separate D3D11 texture/SRV pairs. COM apartment initialization is balanced only when this code initialized it. Skin/photo, dermis and grain samplers retain their separate clamp/wrap/anisotropy contracts.
- shaders/skin.hlsl: source-derived leg skin response now samples the separate maps, retains hem/seat contact and lighting, and consumes the matching per-leg 1024² yarn depth/coverage targets with the weighted 3×3 PCF contract in IMPLEMENT_DETAIL §7.10.2.
- src/renderer.c／.h: two skin meshes receive a dedicated immutable UV stream, opaque skin draw occurs before transparent hosiery, and each skin side binds only its own yarn-shadow targets. The receiver unbinds shader resources after drawing; the existing transparent HOSIERY path/order remains separate.
- Makefile adds src/resources.c, ole32／windowscodecs, and SM5.0 skin VS/PS compilation. Existing three independent image files remain staged by the pre-existing runtime/package rules. No yarn pattern tile was added because the fixed black 120D path remains patterned=0.
- This is still source-only. The WIC loader／HLSL have not been compiled in the target toolchain, make test has not been executed after the fixture repair, and no Windows D3D11.1 runtime or visual verification was possible here. sRGB/output encoding, real material calibration, camera/light interaction, shadow receiver correctness and complete Stage 3A acceptance remain pending.


## 25. 2026-12-20 exact pose displacement／sRGB HOSIERY output path

- src/body_pose.c now evaluates the current-minus-rest displacement before adding it to the new rest position. A zero live displacement therefore remains exactly zero; nonzero active-patch displacement is retained.
- tests/math_test.c checks exact current/rest equality for x/y/z and includes a separate nonzero displacement-preservation assertion.
- src/renderer.c keeps the flip-model swap chain as DXGI_FORMAT_R8G8B8A8_UNORM, while the RTV is explicitly DXGI_FORMAT_R8G8B8A8_UNORM_SRGB. Device setup checks both render-target and blend support for the sRGB view. No manual gamma encode was added to HLSL.
- The three skin maps remain separate WIC-loaded assets and UNORM sample resources. Yarn depth／coverage and hem edge resources remain data paths. This avoids gamma decoding packed values and prevents double output conversion.
- Recursive review: the pose fix does not change geometry ownership, collider travel, patch anchors, derived data or solver order. The sRGB view is the existing RTV owner, reused by skin, hosiery, clear and shadow-pass restoration; no additional resource/cleanup path was added.
- Target UCRT64／Windows/HLSL compilation, make test, Debug／Release link, D3D11 debug layer, sRGB output, alpha blend and texture orientation have not been executed. Stage 3A remains incomplete.

## 26. 2026-12-20 pull-swing fixed-step state

- src/body_pose.h／.c 新增 SilkBodySwing 與 silk_body_swing_step，保存 body-local x／y offset、velocity 與 tension。Velocity-first 更新沿用 silk.html 的 sway scale（x=target.x×0.065、y=target.y×0.05）、spring=62、damping=6；未 held 時零 forcing，tension 依 exp(-9dt) 衰減。Native 不含原頁 skirt pinch，唯一 forcing 是 held hosiery drag。
- src/app.h 由 SilkApp 持有 swing state；src/main.c 在每個 1/90 s fixed substep 的 contact clear 後、stocking solver 前呼叫一次，active patch、release-settling、patch 已 park／無 patch 時都不跳過。這段 §26 記錄的是 body transform 切片之前的狀態；body rotation／position／world matrix 已於後續 §29 完成 source integration，目標 build／test／runtime acceptance 仍待驗證。
- tests/math_test.c 新增 90-step held response、360-step no-force settling／tension decay、stale target ignored 與 invalid-input failure-atomicity regression。這些是 source tests，並非已執行的 PASS。
- 未修改 HLSL、D3D11 resources 或 solver/contact/skirt 順序；當時 body transform 與 transform-aware picker／renderer／yarn-shadow integration 尚未進入本 §26 snapshot，已於後續 §29 source-integrated。目標 UCRT64 Debug／Release、make test 與 D3D11.1 runtime 尚未執行。


## 27. 2026-12-20 measured stutter and targeted skirt collision partition

User-reported Debug／Release screenshots (`tests/test_StockingPose_debug1.png`、`tests/test_StockingPose_release1.png`) show a dark hosiery surface with slight translucency／sheen; the user reports that dragging changes the leg pose. The static images establish the visible pulled pose, not temporal smoothness or physical material calibration. The supplied current `tests/debug.log` records 2,379 frames and the following CPU scopes: `simulation.fixed_step_batch` 41.5968 ms average, `skirt.render_flush` 21.5670 ms, `skirt.fixed_step` 7.4563 ms, `stocking.fixed_step` 4.0768 ms, and `stocking.derived_data` 9.9585 ms. These scopes are nested where applicable; do not add them. They are CPU timing scopes, not GPU pass timings, and the visible user-reported stutter is consistent with the large fixed-step／flush costs.

Do not begin with a full solver rewrite or GPU migration. `src/skirt.c` keeps serial Verlet integration and all three in-place PBD edge traversals because their read/write order is authoritative. This slice parallelizes only the collision projection after each PBD round: each callback reads the same immutable hull and per-node mobility／clearance, writes only its own `positions[node]`, and returns through the synchronous `silk_jobs_parallel_for` barrier before the next PBD round. A Debug-only `skirt.fixed.collision_projection` scope and serial-fallback／worker-pool exact-state regression were added to measure and verify this boundary.

Optimization gate: the new source and regression have not been built or run on target UCRT64／Windows. Re-run `scripts/build.sh debug`、`scripts/build.sh release` and `make test`; then compare identical stocking-pull trajectories and logs before／after. Accept the optimization only if exact simulation-state comparison passes and Release frame pacing improves without changing skirt silhouette／hosiery pose／contact behavior. Keep shared-vertex normals, seam／edge-shadow reductions, dynamic derived-data staging and D3D11 immediate-context work on their existing ownership paths until a separate dependency proof and measurement justify a change. The old compile/debug logs predate this source slice and are not its validation.

Next functional integration remains source-derived `body.rotation.z`／`body.position.x`／`updateMatrixWorld(true)` from `silk.html`; it must be implemented as one coherent body transform across camera-relative picking, drag anchors／plane, skin and hosiery rendering, lights／yarn-shadow matrix and dirty generation. It must not be approximated by rotating only the mesh or by changing the already-working pull-swing state.

## 28. 2026-12-20 Windows identifier collision and evidence-gated optimization

- src/skirt.c::silk_skirt_separate_panels 將區域識別字 near 改為 column_reference_angle；數值、公式、執行順序與資料布局不變。原因是 af185881fc04390da76cf84dacacffa6d8a23465 將 debug.h（間接引入 <windows.h>）加入該 translation unit，而部分 Windows legacy compatibility headers 會把裸 near／far 當成空 macro。此為 header macro collision，不應描述成現代 C 標準保留字。
- docs/NAMING_CONVENTIONS.md §2.3.1 新增規則：專案自有 identifiers 不得使用可能與平台 SDK／compiler compatibility macros 衝突的裸 token，尤其 near／far；不得以 #undef 或 include order 修補。
- 使用者口頭回報 Debug／Release 均有改善但仍有輕微掉幀，Release 主觀觀感較好；本輪無實機圖片。tests/debug.log 的 2,379-frame CPU scope 提示 fixed-step batch／skirt flush 仍是優先量測對象，但該 log 不含新增 skirt.fixed.collision_projection scope，且沒有 Release frame-time，所以不可當成 collision range 的新性能驗收，也不能證明 Debug／Release 的相對差異。
- **優化決策：暫停擴大侵略性優化。**先在目標 UCRT64 機重跑 Debug／Release build、make test，再以同一操作軌跡記錄 collision projection、fixed-step、flush、upload 和 Release frame pacing；通過 serial／parallel exact-state regression 且 end-to-end pacing 有改善，才考慮下一片優化。保留 in-place PBD edge traversal、shared-vertex normal／seam／shadow reductions 及 D3D11 immediate-context ownership。
- 上述 body rotation／translation／world-matrix 工作已於 §29 完成 source-level 整合；目標 UCRT64／Windows D3D11.1 acceptance 尚未完成，未通過前不得把它標成 runtime PASS。


## 29. 2026-12-20 source-derived body-group transform integration

- `SilkBodyTransform` 已跨 `src/main.c`、`src/math.c`、renderer、picker、Win32 input 與 stocking drag 接線，保留 CPU geometry／solver 的 body-local ownership。HTML rotation／translation formula 在每個 display frame、render 前更新。
- Renderer 用 body-composed MVP；Solid／Skin normals 轉 world light space；HOSIERY view／light vectors inverse-transform 至 local。Yarn shadow 維持 body-local caster／receiver 與 local light matrix，按 HTML direction threshold 0.000018 及 stocking geometry version dirty refresh；新增 `renderer.yarn_shadow_update` CPU timing scope。
- `tests/math_test.c` 已新增 transform math、picker inverse-ray、drag world-anchor／local-target regression。
- 最新人工 log commit 為 `585e5a2c22442108e96ad1c873659382199862d6`，它位於 body-transform integration 與 `243886b7ac7f52057e401a3f9b63a6514c8efb7a` math-header fix 之後。`tests/compile.log` 的 Debug／Release math tests 各為 3,258,546 assertions；jobs test、solid／hosiery／hosiery-shadow／skin SM5.0 shader compile、package／PE audit 均有 PASS 紀錄。
- 同一 snapshot 的 `tests/debug.log` 記錄 1,541 frames、FL 11_1、3 background workers plus caller，且正常 shutdown。CPU scope averages：`simulation.fixed_step_batch` 35.8812 ms、`skirt.render_flush` 21.5536 ms、`skirt.fixed_step` 6.7626 ms、`stocking.derived_data` 9.7462 ms、`renderer.yarn_shadow_update` 0.0483 ms、`renderer.diagnostic_pass` 0.8216 ms、`skirt.fixed.collision_projection` 0.4364 ms。Scopes 有巢狀關係，不能相加；均為 CPU QPC scope，不是 GPU time、完整 frame time 或 dropped-frame counter。
- 因為 `585e5a2` 是最新人工 log commit，這些 build/test/runtime 紀錄涵蓋至 math-header fix；不涵蓋後續 `0242306`／`54127ea` 的 GPU profiler source。這個區分不否定 log 對其實際 snapshot 的有效性。
- 使用者最新口述 Debug／Release 實機驗收：光照、絲襪拖曳、姿勢改變、相機旋轉均正常。此為使用者提供的 runtime 結果；沒有附新 screenshots。掉幀依使用者要求暫不列入本輪優化目標。
- Stage 3A／3B／4 尚未整體完成；skirt wool／pile 已 source-integrated，但目標 build／shader/runtime／visual acceptance 尚待完成；其餘 renderer／solver correctness gate 仍待完成。

## 30. 2026-12-20 renderer math declaration repair and HLSL optimization gate

- `src/renderer.c` 直接 include `src/silk_math.h`，確保 body-transform／vector utility prototypes 在 call site 可見。四個 implicit-declaration diagnostics 的 root cause 是缺少直接 header dependency，不是缺少函式或 shader entrypoint。該修正已由 `585e5a2` 後的人工 Debug／Release build log 涵蓋。
- `tests/shader_checker.c` 以 `D3DCOMPILE_OPTIMIZATION_LEVEL3`（/O3）編譯 entrypoints；這是 compiler optimization，不是 GPU runtime cost 已下降的證據。
- 不先改寫 HLSL。`skin.hlsl` 的 texture／PCF sampling 與 `hosiery.hlsl` 的 derivative／noise／anisotropic-reflection 都只是 profiling candidates；保留 pixel shader 的 `ddx`／`ddy`／`fwidth` filtering，除非另有非等價近似的驗證。
- HLSL 前置閱讀及官方 API 核對遵守 `docs/D3D_11_1_OPT_GUIDE` §8.4；本次只新增 GPU timestamp instrumentation，沒有修改 HLSL、CSO 或 shader compiler flags。

## 31. 2026-12-20 Debug GPU timestamp profiler

### Source integration
- `0242306b4cfd9dc3e2c7c12c31c564de4e9ebf02` 在 `src/renderer.h`／`src/renderer.c` 加入 Debug-only 8-slot query ring；`src/debug.h`／`src/debug.c` 新增 GPU metric aggregation 與 shutdown summary。
- 每個 render frame 最多一組 `TIMESTAMP_DISJOINT` Begin／End。Ring slot 包含 yarn-shadow 與 main scene draw 的 timestamp pairs；3 frames 後才 poll oldest。每次 frame 最多輪詢一次，不 busy-loop、不 Flush、不在 shader dispatch 或 particle 粒度 readback。
- `GetData` 使用 `D3D11_ASYNC_GETDATA_DONOTFLUSH`，`S_FALSE` 保留 slot；Disjoint 或 Frequency=0 樣本丟棄；ring full、失敗 frame 與 shutdown 未完成 slot 計入 dropped。Query error 停用 profiler，query creation 不支援則 renderer 繼續執行。
- `renderer.scene_draw_gpu` 包含 back-buffer clear、opaque／skin／hosiery draws，排除 yarn-shadow caster 與 `Present`；`renderer.yarn_shadow_gpu` 只在 dirty yarn-shadow caster pass 真的重繪時記錄。兩者不代表 full frame time／FPS，不能直接與 CPU scope 相加。
- Query COM owners 由 renderer 管理，僅 immediate-context thread 發出與 poll；renderer shutdown 在 `ClearState` 後釋放 query objects，未完成 slot 不等待。

### Control-flow correction and impact
- Source review 發現第一版 profiler hook 插入到 5 個原本無 braces 的單行 failure `if` 時，可能把 `return 0` 變為 unconditional。`54127ea6f2181c1796a18c5c07216fc60207d327` 已把 abort hook 與 return 放回相同條件 block（yarn-shadow update、三個方向向量 transform、skin draw）。這是必要的 control-flow correction，不是功能更改。
- `3284cde0b156bb571c3e3c5eff51914bb77fc02c`：修正六個 D3D11 query `Begin`／`End` 呼叫的 C interface pointer type；呼叫時把 `ID3D11Query *` 明確轉為 `ID3D11Asynchronous *`，不改變 query owner、建立／釋放或量測範圍。此為 source-level compile fix，仍待目標 UCRT64 Debug／Release build 驗證。
- 其餘 renderer state validation、CB Map／Unmap、draw ordering、透明 blend/depth state、camera input、body transform、CPU solver／jobs、dynamic VB updates 與 white diagnostic clear 均未改動。沒有新增 HLSL／shader output 或正式 app 對 D3DCompiler 的 dependency。

### Verification gate
- 目前 `tests/debug.log` 已記錄 profiler runtime：`renderer.scene_draw_gpu` n=381／average=18.1370 ms、`renderer.yarn_shadow_gpu` n=230／average=0.8074 ms、3 dropped／0 query errors。此 log 已涵蓋 profiler 的既有 runtime，修正了先前「尚無 GPU timing」的舊敘述；它仍不涵蓋本輪後續新增的 skirt wool／pile source。
- 下一次目標機先執行 `scripts/build.sh debug`、`scripts/build.sh release`、`make test`；再 Debug 啟動並確認 profiler initialization、`renderer.scene_draw_gpu`、dirty `renderer.yarn_shadow_gpu` 與 shutdown counters。以新 `tests/debug.log` 查看 GPU summary；若 query unsupported，應只見 profiler disabled／error counters，renderer 仍應正常。
- 不索取截圖；本切片驗證 query lifecycle 與數值 log 即可。使用者已口述 Debug／Release lighting、hosiery drag、pose change、camera rotation 正常；掉幀依使用者要求延後處理。

## 32. 2026-12-20 default skirt wool／pile material source integration

### Source scope

- 依 silk.html 的 createTextiles.brushedWool()，新增 src/wool.h／src/wool.c：512×512 RGBA8 tile、LCG seed 13259、17,500 fibre strokes（最後約 1,250 條為 raised fibres）、週期邊界重複與 coverage compositing。C rasterizer 以 16 段線性近似 quadratic Bézier stroke；這是 source-derived approximation，不宣稱 Canvas rasterization 的逐像素等價。
- 新增 shaders/skirt.hlsl：skirt_vs_main、skirt_pile_vs_main、skirt_ps_main、skirt_hem_ps_main、skirt_waistband_ps_main、skirt_pile_ps_main。保留 §7.10.2 的 pileUV、flannel channels／slope、marl／tufts、grazing lighting、ribbon／selvage／groove、hem／waistband detail，以及 pile alpha filtering；pile VS 沿 normal 偏移 0.0048 model units。
- SilkRendererSkirtConstants 為 112 bytes（7 個 16-byte registers），C offsetof／sizeof assertions 與 HLSL b0 layout 對齊。POSITION／NORMAL 位於 input slot 0，TEXCOORD0 位於 immutable UV slot 1；UV 分別從 current outer mesh、hem-facing mesh 及 immutable waistband mesh 的既有 CPU geometry owners 建立。
- Renderer 建立 generated RGBA8 texture／SRV／8× anisotropic WRAP sampler；format 支援 mip autogeneration 時建立 mip chain，否則使用單層 texture。Outer、hem、waistband 使用 opaque depth-writing passes；outer pile 使用 SRC_ALPHA／INV_SRC_ALPHA 與 LESS_EQUAL、depth-write disabled 的獨立 overlay。Draw 後解除 wool SRV 綁定，shutdown／partial initialization 共用 silk_renderer_destroy 回收所有新增 COM owners。
- Makefile 將 src/wool.c 納入 app sources，新增 wool_test target，並新增六個 skirt SM5.0 VS／PS CSO build outputs；test 會執行 deterministic/channel regression，package 會隨既有 shader outputs staging 規則帶入 CSO。

### Impact review and retained constraints

- Skirt draw slots 8／9／10 不再進入 solid diagnostic loop；skin 與 HOSIERY 專屬 passes、CPU skirt simulation／dirty flush、picker mesh ownership、camera／body transform 及 fixed-step order 未改。Skirt constants 使用與現有 body-composed MVP 一致的 matrix，view/key/fill vectors 先 inverse-transform 至 body-local。
- 保留白色 diagnostic clear。沒有變更 silk.html、stocking shader、skin shader、GPU profiler schedule、CPU workers 或 immediate-context ownership；所有新 D3D11 operations 仍由 renderer owner thread 執行。
- tests/wool_test.c 已新增 deterministic output、opaque alpha、raised-fibre channel、green-channel range 與 non-empty ground checks；source read-back 期間修正了一次變數重新命名不完整的 test source。該 test 尚未實際執行。

### Verification boundary

- 本工作環境沒有 MSYS2 UCRT64／MinGW-w64 Windows toolchain、Windows SDK／D3D11 runtime 或可用 HLSL compiler；GitHub Actions 對本次可查 commit 沒有 workflow run。沒有執行 Debug／Release build、make test、六個 skirt HLSL entrypoints 的 shader checker、package／PE audit 或 D3D11.1 runtime／visual acceptance。
- tests/compile.log 與 tests/debug.log 沒有修改。既有 log 可支持其記錄的既有 build/test/runtime 結果；debug.log 中已有 GPU timings，但這些結果早於本次 skirt source，不能當成本輪新 code 的 PASS。使用者所述最新 Debug／Release 畫面正常也屬本次修改之前的基線，不能視為新 pile／wool pass 的實機驗收。
- Stage 3A／Stage 4 不標 complete。下一 gate 是目標 UCRT64 的 Debug／Release builds、make test、六個 SM5.0 skirt entries、package／PE audit；通過後再以 D3D11.1 實機檢查 tile orientation／mip／pile silhouette／z-fighting、skirt dynamics、hem／waistband continuity，以及 hosiery／camera non-regression。


## 33. 2026-12-20 modalBriefs knitted material source integration

### Source mapping

- 依本 branch `silk.html` 的 `modalBriefs` mesh／fragment shader，新增 `shaders/briefs.hlsl`：`briefs_vs_main`（`vs_5_0`）及 `briefs_ps_main`（`ps_5_0`）。保留 pelvis azimuth yarn chart、wale/course frequencies、`band` 的 pixel-footprint filtering、marl noise、tangent-frame normal perturbation、binding／stitch、dusty-lilac dye、key／fill response、enclosure、seat cavity 與 skirt-edge hem illumination。
- 新增獨立 `SilkRendererBriefsConstants`，176 bytes（11 個 16-byte registers）：MVP、body rotation、world-space view／key／fill directions。C 的 `offsetof`／`sizeof` assertions 對齊 HLSL b0；不改 skirt 既有 112-byte constants ABI。
- HTML vertex shader 的 `vNormal = mat3(modelMatrix) * normal` 是 world-space normal。Native VS 以 body rotation matrix 將 local mesh normal 轉成 world space；PS 的 view direction 為 `-camera.forward`，key／fill 使用 HTML 固定 world-space vectors。Local position 與 UV 仍保留給原始 azimuth／hem／stitch functions。這避免在 body Z rotation 下錯誤地於 local normal 建立 tangent frame。
- POSITION／NORMAL 使用既有 slot 0；TEXCOORD0 由 mesh slot 5 的 immutable UV stream 提供。Material 使用 opaque、double-sided 對應的 no-cull rasterizer、depth-write enabled state；draw 排序位於 pelvic saddle diagnostic 之後、skirt material 之前。slot 5 自 solid diagnostic loop 排除。
- Renderer 新增 briefs VS／PS／input layout／獨立 dynamic constant buffer owners；edgeShadow SRV／sampler 沿用既有 192×1 skirt edge profile。Draw 後解除 SRV binding；partial initialization 與正常 shutdown 均由 renderer destroy 釋放新增 COM owners。
- Makefile 新增兩個 SM5.0 CSO outputs；既有 shader checker 負責編譯，package 沿用既有 shader staging 規則。Runtime 仍只載入 executable-adjacent CSO，不增加 D3DCompiler runtime dependency。

### Impact review

- 未改 `silk.html`、CPU geometry／briefs mesh builder、picker／drag、camera、body transform、skirt／stocking solver、skin／hosiery HLSL、yarn-shadow caster／receiver、worker pool 或 GPU profiler schedule。
- 本段是 §33 modalBriefs slice 當時的 impact snapshot：當時未改 white diagnostic background，torso yoke／abdomen／pelvic saddle 仍走 solid diagnostic pass；後續 §34 已另行接入 torso skin material，故目前狀態以 §34 為準。
- 已 source-level 核對 HLSL input semantics、C/HLSL 176-byte packing、body normal transform、world-space light/view vectors、shader output/package rules、draw order、SRV unbind、resource create／release 與 failure cleanup。這些檢查不是 D3DCompile、target C compiler 或 D3D11 runtime 的替代。

### Verification boundary

- 最新既有 `tests/compile.log`／`tests/debug.log` 來自本次 source change 之前的 baseline（source HEAD `e6eabdfadcc14c162d06b14f78c075dee8b60d0d`）。它們記錄 Debug／Release build、各 3,258,546 math/profile/geometry/skirt assertions、jobs／wool regression、六個 skirt SM5.0 entries、package／PE audit，以及 FL 11_1 runtime；並沒有本次新增的 `briefs_vs.cso`／`briefs_ps.cso` 或 176-byte CB。
- 本執行環境無法解析 github.com 以 clone／checkout，且沒有可用的目標 UCRT64／Windows SDK／D3D11 runtime／GPU；本輪未執行 Debug／Release build、`make test`、briefs HLSL compile、package／PE audit 或視覺檢查。未修改或補寫既有 logs。
- 使用者回報 Debug／Release 最新畫面功能正常，是本次 briefs source 修改前的實機基線；本次新增 material 仍需目標 build/runtime。目標機需檢查 default front view 的 lilac knit／stitch／seat cavity／hem shadow，並旋轉 body／camera 確認 world-space lighting／tangent response；建議原始截圖存為 `tests/test_briefs_front_01.png`。通過前不得宣稱 visual equivalence 或 Stage 3A complete。

## 34. 2026-12-20 torso yoke／abdomen／pelvic saddle skin material source integration

### Source mapping and renderer integration

- 依本 branch `silk.html`：yoke 使用 `pelvicSkin` 周向 chart，頂端 y>3.93 混合 `sampleSkin`；pelvic saddle 明確共用 yoke material；abdomen 使用獨立 `heightAboveBand`，navelY=4.187，並在 waistband 後套用 belt-distance concealment。未修改 CPU geometry、picker 或 mesh ownership。
- `shaders/skin.hlsl` 新增 `torso_skin_vs_main`、`pelvic_skin_ps_main`、`abdomen_skin_ps_main` 三個 SM5.0 entrypoints。VS 將 normal 依 body_rotation 轉至 world space，local position／UV／height 保留 source chart 語意；PS 沿用既有 skin sampling、lighting、hem-edge texture，不連接每腿 yarn-shadow receiver。
- `SilkRendererTorsoVertex` 為 12-byte immutable TEXCOORD stream（UV float2 + height float）。Yoke／pelvic saddle 的 height 輸入設 0；abdomen 逐 vertex 使用 scene torso 的 height_above_band，且 count 必須與 abdomen mesh vertex_count 相符。POSITION／NORMAL 仍沿用既有 slot 0；新 stream 位於 slot 1。
- Renderer slots 0／4（yoke／pelvic saddle）在 leg skin 後、briefs 前繪製；slot 1（abdomen）在 skirt outer／hem／waistband／pile 後、hosiery 前繪製。三個 mesh 從 solid diagnostic loop 排除。沿用 224-byte `SilkRendererSkinConstants`；不更改 leg skin cbuffer ABI。
- Makefile 新增 `torso_skin_vs.cso`、`pelvic_skin_ps.cso`、`abdomen_skin_ps.cso`，使目前 shader outputs 由既有 16 個增至 19 個；既有 `shader_checker`／package staging 路徑不變。Renderer 對三個 shader objects、input layout 及每個 mesh torso vertex buffer 均有 partial-init／shutdown release 路徑。

### Impact review and acceptance gate

- source-level 遞迴檢查涵蓋 HTML UV／navel／heightAboveBand、C／HLSL semantics 與 12-byte stride、224-byte CB reuse、body world-normal tangent frame、SRV t0–t3 bind／unbind、mesh slot exclusion、pass order、COM cleanup、Makefile outputs。原有 leg skin shader、hosiery yarn-shadow、briefs／skirt material ABI、CPU geometry／picker／camera／solver／workers／GPU profiler 與白色 diagnostic clear 未改。
- 這是 source integration，不是 build 或視覺驗收。既有 `tests/compile.log`／`tests/debug.log` 早於這三個新 entrypoints；使用者回報的 Debug／Release 畫面正常亦是本次改動前的基線。沒有更動人工 logs。
- 目標 UCRT64 機需重新執行 Debug／Release build、`make test`、19 個 shader outputs 的完整 compile／package／PE audit；D3D11.1 實機需檢查 yoke／saddle seamless transition、abdomen navel detail、waistband concealment、body Z rotation 下 world-space normal／lighting，以及 camera rotation／resize、briefs／skirt／hosiery non-regression。通過前 Stage 3A 不標 complete。


## 35. 2026-12-20 Debug／Release build 與 runtime smoke（歷史摘要；最新數值見 §37）

- 最新測試紀錄提交：`4db86e474263f5e25485b8540e4d0bd061434ba3`（commit message：`test log`；其後為文件狀態更新提交）。目前 `tests/compile.log` 與 `tests/debug.log` 已更新；本節取代前述各 source slice 在當時記錄的「logs 尚早於該 slice」狀態。歷史章節仍保留當時資訊，不應單獨作為最新驗證狀態。
- `tests/compile.log`：`scripts/build.sh debug` 與 `scripts/build.sh release` 均有完整建置輸出；Debug／Release math/profile/geometry/skirt tests 各通過 3,258,546 assertions，jobs tests 通過 serial fallback／parallel range／failure barrier，wool_test 執行 deterministic 512×512 RGBA8 tile 並記錄 26,165 raised-fibre pixels。19 個 SM5.0 shader outputs 在 Debug 與 Release 各編譯一次（共 38 個 entrypoint results），包含 torso、briefs、skirt wool／pile、skin、hosiery 與 shadow entries。兩組 package／PE audit 均記錄無 MSYS2／MinGW runtime DLL imports、application 無 D3DCompiler runtime dependency，且 build-time shader_checker 未打包。
- 此 log 明確執行的是 `scripts/build.sh debug/release` 所帶的 regression targets；沒有獨立的 `make test` command line，故不把它寫成 `make test` 已執行。
- `tests/debug.log`：D3D11 Feature Level 11_1、3 個 background workers plus caller、8-slot GPU timestamp profiler 初始化；skin photo／dermis／grain、torso yoke／saddle／abdomen、briefs knit、skirt wool／pile、HOSIERY transparent 與兩腿 1024² yarn-shadow resources 均記錄建立成功；11 meshes upload；普通腿 patch、rise patch、release／settling／captured-hit re-grab、background orbit 路徑均留下 event。最後 renderer／CPU scene cleanup 完成，summary 為 957 frames、13 CPU metrics、2 GPU metrics、4 dropped、0 query errors。
- CPU QPC averages：`skirt.fixed.collision_projection` 0.4139 ms；`simulation.fixed_step_batch` 40.5640 ms；`skirt.render_flush` 20.0490 ms；`skirt.render_upload` 1.3988 ms；`skirt.fixed_step` 6.5411 ms；`stocking.fixed_step` 3.9243 ms；`stocking.derived_data` 9.8353 ms；`stocking.render_upload` 2.4008 ms。GPU timestamp averages：`renderer.scene_draw_gpu` 26.2997 ms（n=953）、`renderer.yarn_shadow_gpu` 0.7791 ms（n=469）。Scopes 有巢狀關係，不可相加；GPU scene scope 不含 yarn-shadow／Present，亦不是 full-frame time／FPS。
- 使用者本輪確認最新 Debug／Release 的所有畫面功能正常。此口述結果作為最新視覺 smoke-test 回報記錄；沒有附新的原始 screenshot，因此不將其擴張成 pixel diff、逐材質 reference comparison、D3D11 debug-layer hazard audit 或 120D 實物校準。
- 最新量測顯示 skirt collision projection scope 相對 render flush／stocking derived-data scope 較小；但只有單一 Debug trace、沒有 Release timings、沒有 before／after 相同軌跡，且 GPU scene draw 是多個 pass 的合計。故不能據此宣稱瓶頸已完整歸因或任何 optimization 已獲採納。下一步先凍結 correctness baseline 與可重複操作軌跡；除非取得 per-pass／A-B 證據，不擴大 solver 或 HLSL optimization。
- 本節不代表 Stage 3A／3B／4／5／6／7／8／9 全部完成。剩餘事項依各階段 gate：固定操作軌跡逐步 state comparison、必要的原始視覺證據、D3D11 debug-layer／resource hazard check、hardware／driver metadata、120D 樣本校準，以及完整 clean-machine release acceptance。

## 36. 2026-12-20 camera-control trajectory regression（當時狀態；log 更新見 §37）

- 新增 silk_test_camera_input_trajectory（tests/math_test.c），把多段 unrestricted yaw／pitch、wheel zoom、RMB pan 串成一個固定操作序列。測試在 1920×1080、1024×768、2560×1440 等不同 viewport dimensions 間切換，逐次獨立核對 zoom 指數倍率及 view-plane anchor、pan 的 camera-basis focus 位移、quaternion／basis 正交性、camera radius／overview height，以及 focus 經 orthographic MVP 投影至畫面中心。
- 這是 camera API／數學層測試，不模擬 WndProc、WM_SIZE、pointer capture、gesture ownership、picker 或 focus-loss；不宣稱 HTML zoom anchor 等價（HTML 會先做 scene hit，Native 專案規格使用 camera-facing view plane），亦不覆蓋 HTML 的右鍵 orbit／pitch clamp（本專案分別覆寫為 pan／free pitch）。
- 本輪只修改 regression source 與規格／狀態文件，沒有更改 production camera、Win32 input、CPU solver、renderer、HLSL／CSO、Makefile、resource owners 或 manual logs。
- 最新人工 log correction：branch HEAD 的後續 commit e02ddcb 只更新 tests/compile.log／tests/debug.log，其 parent 是先前完成文件更新的 140ba629。因此 §35／本計畫先前的「logs 尚早於 Stage 5／edge-profile source」敘述已由目前 log snapshot 取代。現有 compile log 記錄 Debug／Release 各編譯 19 個 SM5.0 entrypoints 並完成 package／PE audit；Debug regression 為 3,259,226 assertions、113 fixed-step serial／parallel stocking-to-skirt trajectory match、jobs／wool tests PASS；Release 不執行獨立 regression executables。現有 debug log 正常啟動 FL 11_1，載入目前 materials／shadow resources，interaction log 包含普通／rise patch、release／settling／captured-hit re-grab、orbit 與 consumed skirt click，正常 shutdown。
- 目前 debug log 實際 shutdown summary 為 638 frames、13 CPU metrics、2 GPU metrics、4 dropped、0 query errors；過往文件的 957／1,158 frames、3,258,546 assertions 均為舊摘要，不能繼續當作目前值。使用者確認最新 Debug／Release 所有畫面功能正常；這是使用者實機視覺 smoke 回報，不是 pixel diff、per-material equivalence 或 debug-layer proof。
- 本輪新增 camera fixture 尚未在目標 MSYS2 UCRT64 執行；目前 log 不含此新測試。沒有執行新 Debug build／自動 regression，也沒有 Release build。環境無 MinGW-w64 UCRT64、Windows SDK／D3D11 runtime／D3DCompile，故不宣稱新 fixture PASS。下一次目標機 scripts/build.sh debug 會依 build policy 自動執行完整 regression；再執行 Release shader／package／PE audit，並確認新的 math assertion count。
- Stage 5 仍進行中。完成 camera API trajectory 後，仍需 Win32 message／capture-owner trajectory、HTML reference numerical golden data、stocking／contact／skirt／pose／strain／normal per-step comparison、D3D11 debug-layer hazard audit、必要的 per-material pixel evidence 與 hardware／driver／scene metadata。沒有同一軌跡 A/B，不擴大侵略性 solver／shader optimization。

## 37. 2026-12-20 pointer-owner state extraction and current verification boundary

- 最新已完成的 target verification log snapshot 是 commit `d491075ce340c22290da3aece741e539a0d0a9c4`。其 `tests/compile.log` 記錄 Debug regression **3,259,510 assertions PASS**、113 fixed-step serial／parallel stocking-to-skirt trajectory matched、jobs regression 與 deterministic wool test；Debug／Release 各編譯 19 個 SM5.0 entrypoints，兩組 package／PE audit 均通過。Release 依 build policy 不執行獨立 regression executables。
- 同一 snapshot 的 `tests/debug.log` 記錄 D3D11 Feature Level 11_1、ordinary／rise patch、release settling、immediate re-grab、background orbit、正常 cleanup；summary 為 **502 frames、13 CPU metrics、2 GPU metrics、4 dropped、0 query errors**。GPU scopes：`renderer.scene_draw_gpu` 28.8406 ms（n=498），`renderer.yarn_shadow_gpu` 0.7662 ms（n=281）。Scopes 不是 full-frame time／FPS，CPU scope 也不可與 GPU scope 相加。
- 3,259,510 assertions 的 source snapshot 已含前一輪 `silk_test_camera_input_trajectory`；本輪 pointer-state source/test commits 發生在該 log commit 之後，不能用該數字宣稱新 fixture PASS。使用者另回報最新 Debug／Release 畫面功能正常；未提供新 PNG，故不視為 pixel diff 或 material equivalence。
- 本輪新增 `src/pointer_state.h`，以純 C header-only functions 管理 left-button owner、camera gesture、move dispatch 與 cancel/end transitions。Production `src/win32_app.c` 與 `tests/math_test.c` 共用同一邏輯；新增 `silk_test_pointer_state_transitions` 覆蓋 CONSUMED latch、orbit／stocking drag／PAN promotion、move dispatch、unmatched left-up during PAN、right-up during orbit 與 cancellation。Makefile `TEST_HEADERS` 已加入該 header。
- 此抽取不搬動 `SetCapture`／`ReleaseCapture`、focus／cursor、hit test、drag solver、client-coordinate conversion、resize／WM_SIZE 或 camera operations；所以新 fixture 只測 pure state transitions，不是 Win32 message／capture replay。沒有改動 `silk.html`、camera math、picker、CPU solver、renderer／resource owners、HLSL／CSO 或 manual logs；未從 `native-d3d11-foundation` 複製 code。
- 以 GCC 14.2、C11、pedantic、`-Wall -Wextra -Werror -Wstrict-prototypes` 對 portable helper 的獨立 harness 編譯與執行，涵蓋 owner transition 與 button-up isolation，PASS。這不是整個 `math_test.exe`，也不是 UCRT64／Windows build。該 header blob SHA 為 `253982dac9c47eaff22b8f3026b88e0d3b1df55a`，與本地 harness 編譯的 header bytes 相符。
- 本輪新增 source/test 尚待目標 UCRT64 Debug regression 及 Release build／package／PE audit；亦未執行 Windows capture/focus/resize replay。Stage 5 仍需 HTML numerical golden values／tolerance、實際 Win32 message/capture replay、pose／strain／normal per-step comparison 與 hardware／driver／scene metadata。Stage 3A／4 仍需 debug-layer／pixel evidence、no-tear 與 120D calibration；Stage 6 不做無 A/B 證據的 optimization。


## 38. 2026-12-20 non-tear reflex reference trajectory regression

- tests/math_test.c 新增 silk_test_body_pose_reflex_reference：以獨立 test oracle 逐 display update 重建 silk.html tickReflex(dt) 的 non-tear load／onset／excitation／critical-damping／following／balance recurrence；每一步比較 native balance，並在 phase boundaries 將 silk_body_pose_apply 的左右 collider pose_amount 與 oracle active／contralateral pose 比較。
- 固定輸入涵蓋 tension 恰等於 0.065 的 gate、0.055 s onset crossing、上升／下降 load rate、變動 display dt、held side switching、release 時 stale tension、反側 re-grab、critically-damped recovery 與最終零狀態。Oracle 明確排除 reflex.pulse，因專案 no-tear scope 已排除 tear pulse；非破損 load-induced pose 保留。
- HTML source 已定位於 silk.html setLegPose／tickReflex 與 animate(ms)；函式來源／執行順序及 test map 已同步寫入 docs/SILK_REF.md、docs/IMPLEMENT_DETAIL.md。
- 目前 `tests/compile.log` 已記錄包含此 reflex fixture 的 Debug regression（3,261,268 assertions PASS）；Release 依 policy 跳過 regression executable，但完成 19 個 CSO 與 package／PE audit。這只核對 reflex／pose recurrence，不等同完整 HTML geometry golden dataset、Win32 capture replay 或 pixel equivalence。


## 39. 2026-12-20 body-swing reference trajectory regression extension（當時紀錄；log 覆蓋狀態見 §35／§40）

- 擴充 `tests/math_test.c::silk_test_body_swing`，加入 450 個 1/90 s fixed steps 的 test-only HTML `physics(dt)` no-pinch oracle；三段 held pull 以變動 x／y target 與 tension 驅動，中間 release 並重新抓取，最後進入完整 settle。
- 每步獨立更新 tension decay／held tension、0.065／0.05 sway、62／6 velocity-first oscillator 與 offset；released steps 傳入 stale target／tension，並改變 target.z 以確認 no-pinch source path 不消費它。逐步比較 offset、velocity、tension；production C、main-loop ordering、solver、renderer 與 HLSL 不變。
- 本條保留新增 fixture 當時的驗證狀態：它尚未由當時的人工 log 覆蓋。後續 log 覆蓋證據已在本計畫階段表與 §40 更新，現況不可再以本歷史句判斷。body-transform regression 後續已由 3,265,333-assertion Debug log 覆蓋；§41 的 camera pointer-delta orbit regression 亦已由後續 3,265,455-assertion Debug log 覆蓋；Win32 event／capture replay 仍待目標機驗收。

## 40. 2026-12-20 body-group transform evaluator and display-frame trajectory regression

- HTML reference is `silk.html:43865–43869`: after the fixed-step batch and `drape.flush()`, before render, the default path clamps the combined pull-swing／reflex Z angle to ±0.045, adds the elapsed-time breathing term, then derives world-X translation from the final rotation.
- `src/body_pose.c::silk_body_pose_evaluate_body_transform` now owns this pure mapping. `src/main.c::silk_main_update_body_transform` reads the current reflex balance and swing offset, calls the helper with display elapsed time, then commits a local candidate. The main-loop call site and fixed-step／render order are unchanged.
- `tests/math_test.c::silk_test_body_transform_animation` adds 450 variable-display-dt samples with independent expected rotation／translation, both clamp limits and failure-atomicity checks for invalid inputs. The test follows the HTML default breathing path; Native has no reduced-motion preference input yet.
- Recursive impact review covers the body_pose public header and implementation, sole main caller, test registration and existing Makefile source/header lists. `SilkBodyTransform` layout, app ownership, renderer／picker／drag／yarn-shadow consumers, constant-buffer ABI, D3D resource lifetime, solver order, HLSL／CSO and build policy are unchanged.
- At the time this source slice was introduced, the then-current logs predated both the body-transform helper and fixture. A subsequent manual log update recorded 3,265,333 Debug assertions and covered the 450-sample transform fixture. The later camera pointer-delta source／test slice in §41 is covered by the subsequent 3,265,455-assertion Debug log; this API-level regression does not verify native Win32 message／capture／focus replay.

## 41. 2026-12-20 Win32 orbit pixel-delta mapping regression

- The WndProc previously converted `WM_MOUSEMOVE` pixel deltas to yaw／pitch inline. The exact mapping is now owned by `silk_camera_rotate_by_pointer_delta` in `src/camera.c` and declared in `src/camera.h`; WndProc calls that API. The values are unchanged: orbit width is `max(0.9×client_width,340)`, yaw is `−dx×2π/orbit_width`, and pitch is `dy×0.0021`.
- `silk_test_camera_orbit_trajectory_step` independently computes expected angles and compares the production helper's quaternion. The ordered camera trajectory now includes six client widths (320–3,440 pixels), checks the 340-pixel minimum clamp, and rejects NaN／infinity／zero width without partially changing the orientation.
- Recursive impact review: the only production pixel-to-orbit mapping was the WndProc ROTATE branch; direct quaternion rotation remains the low-level API. `Makefile` already includes `src/camera.c` in app and Debug-test sources and `src/camera.h` in test headers. PAN, wheel zoom, pointer owner／capture transitions, picking, drag, simulation, renderer, D3D resource ownership, shader ABI and Release policy are unchanged. No code was copied from `native-d3d11-foundation`.
- The latest manual `tests/compile.log` records 3,265,455 Debug assertions and includes `silk_test_camera_input_trajectory`; the log commit follows the source／test commit with no intervening C／HLSL changes. The latest `tests/debug.log` records 508 runtime frames. This verifies the API-level camera trajectory in Debug, while Release compile／shader／package／PE acceptance is recorded separately; neither log is a Win32 event replay or pixel-diff. Target-machine acceptance still requires real mouse／capture／focus／resize replay.
