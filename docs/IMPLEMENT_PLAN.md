# Native D3D12／RTX 4060 移植與效能計畫

基準日期：2026-12-25  
目標分支：native-d3d12-rtx4060-dev  
主要實作／測試來源：native-d3d11-stable-0.0（commit cb28dc3794276cbf51f3bd3097770eae7a1afab1）  
Canonical HTML：native-d3d11-stable-0.0／silk.html（blob 3d303ec2fd11c47990f9ad715b72a2d09ec246ec）

## 1. 優化目標與判定原則

目標是在完整保留 HTML 預設畫面、拉扯結果、物理狀態轉移、相機操作與材質表現的前提下，最大化 RTX 4060 的總體效能。不是以使用最多 D3D12 功能、最多 GPU dispatch 或最高理論 occupancy 作為成功標準。

判定優先序：

1. **Visual correctness**：絲襪密度、紗線細節、皮膚、褲襪接縫、短裙褶線／裙擺、陰影、透明重疊、拉扯及放手回復均須保留。
2. **Numerical correctness**：若畫面無法可靠判定，先比較幾何、物理、碰撞、strain、coverage、normal、Picking 等數學輸出。不得用主觀相似取代可重現的數值比較。
3. **Performance**：只有前兩項通過，才接受 solver 重排、資料精度變更、GPU 化、平行化或 shader restructuring。
4. **Operational correctness**：錯誤必須指出階段、API、HRESULT、資源及裝置狀態；不得把 WARP／software renderer 或較低 feature level fallback 報成 RTX 4060 正式驗收成功。

侵略性最佳化的方向是消除不必要的 CPU 工作、GPU readback、重複 upload、冗餘 dispatch、descriptor churn、resource transition 與同步等待，並把可證明獨立的計算交給 GPU。不可為了平行化而將 in-place solver 改成不同數學演算法。

## 2. 專案固定規格

- C11／HLSL，Windows x86-64，MinGW-w64 UCRT64；唯一 build entry 是 `scripts/build.sh`。
- Release package 必須能離開 MSYS2 terminal 獨立執行；執行檔相鄰資產路徑固定為 `shader/` 與 `textures/`。DXIL 必須 build-time 預編譯，runtime 不可呼叫 DXC。
- 正式 target 要求 RTX 4060 驅動明確回報 Feature Level 12_2；Shader Model 6.5 是最低正式 shader profile。若實機 driver 沒有回報 12_2，必須判為 target failure；12_0／12_1 僅能標記為相容性／除錯測試。
- 褲襪固定墨黑 plain、120D、elastic=65。HTML 初始 denier=20，不是本專案基準；120D 是明確 material override。
- 短裙採 HTML 預設 skirt cut／pleating／wool appearance，不提供其他裙型或設定清單。
- 不移植 glove／hand mesh，但保留 ray hit、barycentric anchor、patch、rise stitch、pull、release。
- 不做 tear／hole／opening／frayed-yarn 增量／undo／repair／damage relief；不播放背景音樂。不可以因此刪除 intact yarn coverage、skin shadow、正常 tension／strain、pose response 或 release damping。
- yaw／pitch 可持續旋轉；正交相機須 pole-safe。右鍵 pan 沿 camera screen-right／screen-up，而不是 world X/Y。 這是本專案的明確 input override：silk.html 現況是右鍵 orbit／Shift+左鍵 orbit，不能照搬右鍵 mapping；專案要求的自由 yaw／pitch 也優先於 HTML 目前較窄的 pitch clamp。
- C 源碼遵守 docs/NAMING_CONVENTIONS.md、Allman braces、Tab indentation。Markdown 行內公式使用 $`LaTeX`$；每個 $$...$$ display formula 必須完整位於同一實體行。
- 所有實機測試（尤其效能測試）必須使用 `bash scripts/build.sh debug` 建置的最佳化 Debug Console executable，從 Windows CMD 啟動並保存 stdout／stderr。主程式 timing sites 必須透過 `src/debug.h` 的 `SILK_DEBUG_*` C macros 掛勾 `SILK_DEBUG`；Release macros 展開為 no-op。Debug 保留 `-O3`，不自動開啟 D3D12 Debug Layer。

## 3. Canonical HTML 與 repository 狀態

### 3.1 HTML 覆蓋已完成

目標分支 silk.html 與 native-d3d11-stable-0.0 使用相同完整 Git blob；該 blob 亦曾由舊 foundation 分支沿用。Source／target blob SHA：

3d303ec2fd11c47990f9ad715b72a2d09ec246ec

檔案為 43,937 行、1,935,711 字元。這是原始 blob 的逐字節複製，不是用格式化工具重新輸出或改寫語意。

主要 source 區間：

| 行號 | 範圍 | 本專案處理 |
|---|---|---|
| 1–1,400 | HTML／CSS／UI | 只保留 3D viewport、input 與必要狀態；移除 settings／swatches／music／tear UI。 |
| 1,401–38,341 | Three.js r174 bundle | 不移植第三方 bundle；只核對 app 實際使用的 API 語意。 |
| 38,342–38,600 | createTextiles／procedural textile | 保留預設 brushed-wool 素材或經驗證等價的預製 asset。 |
| 38,601–41,536 | geometry、materials、rise stitches、briefs、dressHull、skirt drape、yarn shadow | 核心幾何／材質／solver 基準。 |
| 41,537–43,888 | camera、Picking、pull、physics、collider、reflex、strain、animate | 核心互動與時間資料流。 |
| 43,889–43,937 | Cloudflare challenge／beacon | 與本專案 3D 行為無關，不移植。 |

### 3.2 D3D12 target 現況

本分支目前只有啟動骨架及少量幾何數學 API；尚未開始移植 stable branch 的 scene／solver／完整 renderer。

- Makefile 目前只編譯 src/main.c、src/debug.c、src/renderer.c、src/geometry.c。
- renderer 建立 NVIDIA hardware adapter、D3D12 device、Direct queue、swapchain、RTV、command objects、fence，執行 clear／Present；尚無 scene draw、PSO、DXIL、texture upload 或 GPU simulation。
- geometry 有 profile／pelvis／thigh／leg cross-section／periodic cutHeight 與 saddle course mapping scalar evaluators；course mapping 新增四個 API，270 項 HTML function-oracle／invalid-input checks 已由 Windows UCRT64 workflow #842 通過。尚未組成完整 mesh／scene。
- scripts/build.sh 是唯一 build entry。CI 的 Release／Debug build/package pass 不等於 D3D12 scene runtime／visual／performance 驗收。
- tests/debug.log 記錄 RTX 4060 Laptop、FL 12_2、SM 6.5；`frame_loop_wall` scope 為 message pump 後的 resize-if-any＋renderer draw，`renderer_draw_wall` 包含 fence wait、command recording／submission、clear、Present 與 queue Signal。兩者是 clear-only bootstrap 的 host QPC，不是 GPU timestamp 或完整場景效能。tests/compile.log 不存在。

### 3.3 Active stable source 基線

目前移植基線是 native-d3d11-stable-0.0，不是較早的 native-d3d11-foundation；兩個 branch 的檔案、shader 與 solver 結構不可混用。完整 source map、scene dependency、fixed-step order 和 tests migration 在 docs/MIGRATION_MAP.md。

已核實的 stable facts：

- Rise stitch representative／CSR graph 建構位於 geometry.c；rise patch BFS／solver 位於 stocking.c。沒有 stable stitch.c。
- Stocking 與 skirt simulation 都有 CPU reference path：silk_stocking_step_cpu_reference()、silk_skirt_step_cpu_reference_with_drag()。stable 六個 HLSL 檔僅有 render VS／PS entries；沒有 cloth_cs.hlsl、renderer_draw.c 或 cloth compute entries。
- stable main.c 每個 fixed substep 的順序是 clear transient contact → body swing → stocking update／collision／moved-node contact deposit → skirt solver。不可照抄舊 foundation reversed-order findings。
- stable silk_geometry_sample_tights_support() 的有限差分是 angular ±0.002、vertical ±0.001。
- stable 已有 body_pose/reflex、camera basis pan、CPU ray picking，以及 per-leg 1024×1024 yarn shadow targets。
- stable tests/compile.log 記錄 3,388,966 assertions、113 fixed-step serial／parallel trajectory matches、jobs／wool tests、17/17 Win32 input checks 與 SM5 VS／PS compile。這些只屬 D3D11 source baseline，必須在 D3D12 target 重跑。

HTML ↔ stable 差異仍須逐項裁決；stable source 用於縮短重建與回歸測試，不可視為 D3D12 implementation 或正確性的直接證明。

## 4. D3D12 execution architecture

### 4.1 Authoritative state 與移植原則

- 第一階段以 stable CPU implementation 作 semantic reference；D3D12 simulation 先保留 CPU authoritative state，直到 GPU path 通過相同 deterministic fixtures 與 per-step parity。
- 每個 mutable state domain 只能有一個 authoritative owner。CPU→GPU 遷移須明確記錄切換點、版本、producer／consumer、resource state、barrier、fence 與 cleanup。
- Immutable geometry／topology 先在 CPU 建構與驗證，再 upload 至 DEFAULT resources。GPU simulation 是後續可選性能移植，不是第一個 scene slice 的前置條件。
- 不得每 frame readback 整份 particle／skirt state；Picking／debug／numerical checks 優先使用 CPU mirror、局部 readback 或非同步 staging，並量測成本。
- CPU 產生的 dynamic mesh 可先以 upload resource 建立正確性基線，再比較 UPLOAD direct draw 與 DEFAULT＋copy 的端到端成本。

### 4.2 Fixed substep graph

依 stable src/main.c 保留 1/90 s fixed step。每個 substep 順序如下：

1. 清除 transient skirt contact，不清除 base／hanging／liner support。
2. 更新 body swing／reflex。
3. 執行 active regular／rise stocking patch CPU reference，包含 particle update、collision correction、face correction、copy synchronization、strain／derived data。
4. 由 stocking step 對符合條件且實際移動的 nodes deposit contact。
5. skirt CPU solver 讀取同一步 contact，更新 wind、Verlet、ordered PBD、pin、collision。
6. 更新 skirt render mapping、panel separation、normal、hem／waistband，然後 rendering。

多個 accumulated substeps 必須重複完整 graph。不可先跑完所有 stocking substeps，最後只讓 skirt 消費一次 contact。第一版 D3D12 用單一 Direct queue 與明確 resource barriers；CPU reference path 在 GPU parity gate 前保留。

### 4.3 合法平行化與 PBD

Stocking particle integration 以每個 particle 一個 owner thread、讀 source／寫 destination ping-pong；不同輸出粒子互不覆寫，可全域平行。

本節的 dependency-DAG levelization 是未來 GPU 化候選策略；stable semantic reference 仍是 CPU in-place ordered PBD，未通過 per-step parity 前不可取代它。

Skirt PBD 為 in-place sequential projection。令 link e_i 的端點集合 V_i={a_i,b_i}。若 i<j 且 V_i∩V_j 非空，則 e_i 必須先於 e_j：

$$e_i\rightarrow e_j\iff i<j\land V_i\cap V_j\ne\varnothing$$
對 dependency DAG 做 topological levelization；同一 level 的 links 沒有共享端點，可平行；不同 level 必須有全域順序。此法能保留原始 link insertion order 的 shared-node 更新次序。dispatch／barrier overhead 可能高於 CPU solver，故只有經 PIX 實測改善 total frame time 才採用；不可直接把 ordered PBD 改成 Jacobi snapshot solver。

### 4.4 CPU worker pool

移植 stable src/jobs.c 的 bounded worker-pool 語意；先用於彼此獨立的 geometry／chart initialization、texture decode、wool generation 與 upload staging preparation。worker 數量、grain、serial fallback 與 join 行為以 stable tests 為基線，再在 target CPU 實測調整。不可直接平行寫共享 stitch node、hull max bins、normal、contact cell；需先分割輸出再 deterministic reduction／atomic。D3D12 command recording 起初使用單一 recording thread；只有 QPC 顯示其為瓶頸，才拆分獨立 render pass command lists。

## 5. RTX 4060 capability 與 shader pipeline

正式 target 要求 driver 明確回報 D3D_FEATURE_LEVEL_12_2。Feature Level 12_2 規格包含 Shader Model 6.5、Raytracing tier 1.1、VRS tier 2、Mesh Shader tier 1、Sampler Feedback tier 0.9 等 capability；這是功能可用集合，並非每個都要用。啟動時以 D3D12_FEATURE_FEATURE_LEVELS 查詢，再對 optional capability 呼叫 CheckFeatureSupport。若沒有明確回報 12_2，12_0／12_1 僅能用於 compatibility／debug testing，正式 RTX 4060 Gate 失敗。

| 能力 | 決策 |
|---|---|
| Compute ALU／memory bandwidth | 主力：stocking integration、strain、collision、contact deposit、skirt solver、normal／render mesh。 |
| Wave Operations | 查詢實際 lane count；用於有 reduction／scan 的 kernel，不假設 wave 是 32 或 64。 |
| RT cores／DXR | 原始效果是 rasterized yarn depth／coverage，DXR 不會自動等價或更快，第一版不導入。 |
| Mesh Shader | 固定 indexed mesh 尚無證據顯示更快，先保留 indexed draw。 |
| VRS | 120D knit 為高頻核心細節，不在 hosiery／近距離區域降低 shading rate。 |
| Sampler Feedback | texture set 固定且小，不需 streamed residency，暫不導入。 |
| Tensor Cores | 沒有 matrix-heavy ML workload，不使用。 |
| Async Compute | 只有有可重疊且無資料相依的任務，並經 PIX 證明減少 total frame time 才新增 queue。 |
| Enhanced Barriers | 依 driver/runtime query；先以 legacy barriers 建立正確性，另行驗證支援路徑，不能假設 Windows 或 SDK 必然提供。 |

stable .cso 是 D3D11／DXBC，不能當作 D3D12 DXIL。以 build-time DXC 重編譯 active stable render HLSL，正式 VS／PS profile 為 vs_6_5／ps_6_5；只有新增並驗證 D3D12 compute source 後才加入 cs_6_5。執行 DXIL validation、reflection、C/HLSL ABI checks，runtime 只載入 executable sibling shader/ 的 DXIL。

stable 的實際 render entries：
- solid.hlsl：solid_vs_main、solid_ps_main
- hosiery.hlsl：hosiery_vs_main、hosiery_ps_main
- hosiery_shadow.hlsl：hosiery_shadow_vs_main、hosiery_shadow_ps_main
- skin.hlsl：skin_vs_main、skin_ps_main、torso_skin_vs_main、pelvic_skin_ps_main、abdomen_skin_ps_main
- skirt.hlsl：skirt_vs_main、skirt_pile_vs_main、skirt_ps_main、skirt_hem_ps_main、skirt_waistband_ps_main、skirt_pile_ps_main
- briefs.hlsl：briefs_vs_main、briefs_ps_main

stable 沒有 cloth_cs_main、cloth_faces_cs_main、cloth_projection_cs_main；未來 solver CS 是新的 D3D12 design，不是既有 shader port。
### 5.1 預編譯 DXIL 與 target-native machine code 的界線

D3D12 Graphics／Compute PSO 接受 D3D12_SHADER_BYTECODE（pointer＋byte length）；Microsoft 文件說明 FXC／DXC 編譯 blob 可整個原樣載入。因此本專案可在 build-time 使用 DXC 預先產生 DXIL，package 至執行檔旁 shader/，由主程式直接讀取 blob 並傳入 PSO descriptor，runtime 不呼叫 DXC。

DXIL **不是** NVIDIA SASS，也不是 RTX 4060 最終 machine instruction stream。公開 D3D12 PSO API 沒有把 CUDA cubin／SASS 當成 shader bytecode 的輸入契約。舊 foundation .cso 是 D3DCompileFromFile、Shader Model 5.0 的 D3D11／DXBC 輸出，不能重新命名或直接當 DXIL。

目標產物與資料流：

1. stable 既有 VS／PS HLSL → build-time DXC，以明確 entry point 與 vs_6_5／ps_6_5 profile 編譯；compute profile 僅在新增 D3D12 compute shader 時加入。
2. DXIL validation＋reflection＋C/HLSL ABI／thread-group／resource binding 檢查；產生包含 source hash、DXC version、flags、entry/profile、ABI version、DXIL hash 的 manifest。
3. package 產出 exe、shader/*.dxil、textures/*；不要求執行時有 HLSL source、DXC、MSYS2。
4. 主程式由 executable path 定位 sibling shader/，驗證 hash／size／manifest，再以 D3D12_SHADER_BYTECODE 填入 Graphics／Compute PSO descriptor。
5. 先載入本機 Pipeline Library；miss／cache error 則以 DXIL 建立 PSO，成功後存回快取。PSO 必須於 loading／initialization 建立，避免第一次 draw／dispatch hitch。

本機 PSO cache 以 ID3D12Device1::CreatePipelineLibrary、ID3D12PipelineLibrary::LoadGraphicsPipeline／LoadComputePipeline／StorePipeline／Serialize 為主；可評估 GetCachedBlob＋D3D12_CACHED_PIPELINE_STATE。這類快取與 hardware／driver／machine 綁定；driver／runtime 更新、adapter 改變或 blob 不匹配時必須丟棄並退回 DXIL。不可把開發機 cache blob 當成跨機器安裝包。

### 5.2 Optional Advanced Shader Delivery（ASD）

若希望更接近將目標 GPU 編譯結果預先交付，應研究 D3D12 Advanced Shader Delivery，而不是 private SASS injection。其流程是：

- 應用程式建立 SODB，記錄 PSO／State Object descriptors 與重建所需 DXIL，並設定 app identity、object keys／versions。
- IHV compiler plugin 將 SODB 編譯成對應 adapter family／compiler ABI 的 PSDB。
- Installer／storefront 透過 D3D Shader Cache Registration API 註冊 PSDB；D3D12 runtime 建立 PSO 時使用命中的 precompiled cache。
- SODB／PSDB miss 或不支援時，原有 DXIL＋PSO creation 必須能 fallback。

Microsoft ASD sample 所列 prerequisites 為 Agility SDK 1.619.5 或更新版本、Windows 11 24H2 build 26100.1000 或更新版本，以及支援 ASD 的 GPU／driver。Microsoft Agility SDK page 在 2026-12-16 顯示最新正式 release 為 1.621.0（2026-12-02）；但不能因此推定 RTX 4060 的實際 driver 已支援 ASD，必須在目標機執行 D3D12StateObjectCompiler.exe list --adapters，確認 IHV compiler plugin 與 ABI support。

ASD 是有環境與 installer／registration 前提的 optional distribution optimization；它不取代 shader/*.dxil fallback，也不應成為 portable executable 能啟動的必要條件。最終決策：build-time DXIL＋主程式載入＋本機 pipeline cache 為必做 baseline；ASD 在 RTX 4060 driver support 與實際部署流程確認後再追加。

### 5.3 Shared memory／groupshared banking

RTX 4060 為 NVIDIA Compute Capability 8.9。NVIDIA shared-memory 分析模型為 32 banks，每個 bank 對應連續 32-bit words；不同地址落在同一 bank 會 serialize，相同 read address 則 broadcast。對 32-bit word 可用 bank(a)=floor(byteAddress(a)/4) mod 32 作第一輪地址分析；32×32 row-major tile 的 column read 可能形成 32-way conflict，33-word padded row 可解除這個特定模式。

這是 RTX 4060 的 NVIDIA 硬體模型，不是 D3D12 groupshared 的跨 vendor API guarantee。float2／float4、64-bit、packed 16-bit access 需依實際編譯後 load/store width 與 address pattern 重新分析，不可機械式 padding。

初始策略：

- Stocking ping-pong 每個 thread 讀 source、寫唯一 destination；除非存在重複鄰域讀取且 global traffic 被 profile 證明為瓶頸，先不用 groupshared。
- Stitch CSR adjacency 不規則，先保持 global CSR；只對已證明的 group-local reuse 試 shared staging。
- Face correction 的 groupshared 僅可處理 group-local flags／reduction，不能取代跨 thread groups 的 wavefront order 或 dispatch／UAV barrier。
- DressHull 每次 deposit 最多寫周圍 5×5 contact cells；這是 global atomic contention 候選，group-local max reduction 必須維持 exact max semantics、wrap seam 與 substep 順序。
- Skirt in-place PBD 不可為了載入 shared memory 而重排 shared endpoints constraints；Jacobi snapshot 不自動等價。
- Normal／stitch accumulation 可測試 group-local partial sums，但須保留未 normalize 的 area-weighted cross products，最後才 normalize。

D3D12 thread group size 不等於 wave size；query D3D12_FEATURE_D3D12_OPTIONS1 的 WaveOps／WaveLaneCountMin／WaveLaneCountMax，shader 以 WaveGetLaneCount() 查實際大小。Group barrier 不能同步不同 thread groups；跨 group producer／consumer 必須用不同 dispatch 及正確 UAV/resource barrier 建立順序。

Banking benchmark 至少比較 no-groupshared、原始 tile、padding／swizzle tile；固定相同 input、thread group、DXC flags、driver、GPU 與 simulation path。記錄 GPU timestamp、global memory transactions、shared-memory bank conflicts（tooling 有提供時）、register count、groupshared bytes、occupancy、barrier stall 與總 frame p50／p95／p99。若 tooling 不提供 bank-conflict counter，明確記錄 unavailable，不得視為零 conflict。所有 kernel 仍須通過逐 fixed-step state 與畫面 regression。


## 6. Render correctness

### 6.1 Black 120D hosiery

固定 denier d=120 時 base coverage：

$$b=0.246+0.0060d=0.966$$
view-angle density：

$$\rho=1-(1-b)^{1/\max(0.20,|N\cdot V|^{0.71})}$$
fiber retention：

$`r(e)=\frac{1}{1+2.65\min(5,\max(0,e))}`$
thin-sheet coverage：

$`\alpha_s=1-(1-\min(0.992,\max(0.001,\rho+0.039k+0.083s+0.115l)))^{r(e)}`$
k、s、l 分別為 knit、slub、resolved filament terms。這不是 final fragment alpha；必須保留 rib、grazing、wale/course tangent frame、softbox／silk／rim highlights、黑色 dye 及 alpha blend。120D 的 b=0.966 不可直接當作 opaque 黑色替代材質。

Pixel shader 必須使用 fwidth／screen derivatives 管理 knit minification；不可改為固定頻率、vertex attenuation 或低解析貼圖。Orthographic view vector 為全螢幕平行方向，不是逐 fragment 指向 camera eye。

### 6.2 Intact yarn shadow

每腿獨立 1024² depth／coverage target；light 為 orthographic projection；保留 3×3 weighted taps、depth bias、contact threshold、coverage factor、geometry／light／material dirty gating。無 tear 版本把 frayed contribution 固定為 zero，移除 opening、damage mask、tear lip、repair relief；完整 yarn coverage 仍須 shadow skin。

### 6.3 Skin／skirt／transparent passes

保留 dermis／grain／photo maps、micro-normal、roughness、microfacet reflection、seat contact、hem light、back lamp 及 yarn shadow。短裙保留 default wool、pile shell、hem facing、waistband、edge shadow。絲襪維持 depth test、depth write disabled、blend、DoubleSide 等價語意；依 yaw 遠腿先、近腿後，每腿 back-face 再 front-face。不可因 draw-call reduction 任意合併透明 passes，除非畫面 diff 通過。

## 7. Resource lifetime 與 diagnostics

- Static profile／indices／rest geometry／stitch graph：DEFAULT heap，初始化 upload 一次。
- Stocking ping-pong particles／skirt solver/contact／dynamic render data：GPU-owned DEFAULT buffers，避免 readback。
- Texture upload 使用 GetCopyableFootprints；不得假設 row pitch=width×bytes-per-pixel。
- Per-frame constants 用 upload ring，CBV alignment 256 bytes。
- Frame contexts 先用 2–3 frames in flight；allocator、upload range、descriptor range 必須等相應 fence 完成後才能重用。
- Descriptor heap 的 persistent descriptors 與 frame-transient descriptors 分開；避免每 frame 重建全部 SRV/UAV/CBV。
- 明確追蹤 COPY_DEST、UNORDERED_ACCESS、NON_PIXEL_SHADER_RESOURCE、PIXEL_SHADER_RESOURCE、VERTEX_AND_CONSTANT_BUFFER、INDEX_BUFFER、RENDER_TARGET、DEPTH_WRITE、PRESENT 等 resource states；UAV dependency 必須有 barrier。
- Device removal 記錄 HRESULT、adapter／driver、DRED breadcrumbs／page fault、最後 fence。
- Error diagnostics 包含 API、階段、HRESULT、path、shader entry/profile、resource size/stride/format/state、descriptor index、fence value；partial initialization 只釋放成功建立的資源。

## 8. Implementation phases and gates

### Phase 0 — D3D12 bootstrap／build baseline（已建立；完整場景尚未開始）

保留 target UCRT64 build/package、Win32 window、NVIDIA adapter selection、FL 12_2／SM 6.5 query、Direct queue、swapchain、RTV、fence、resize、clear／Present。

**Gate：** Release／Debug build、PE imports／package layout CI pass；實機記錄 adapter／driver／FL／SM。現有 tests/debug.log 僅證明 clear／Present bootstrap；tests/compile.log 不存在。

### Phase 1 — Geometry scalar dependency chain

已完成 profile、leg cross-section、pelvic／half-pelvis、thighSurface、periodic cutHeight，以及 saddleFloor、courseOffset、courseHeight、courseAtHeight 四個 course-mapping scalar APIs；新增 38 checks，累計 270 checks 已由 Windows UCRT64 workflow #842 通過。Release／Debug build、PE subsystem／runtime import checks 與兩個 package uploads 亦成功。上述仍是 scalar functions，未組成完整 mesh／scene。下一步為 legAzimuth／archOffsets、獨立 inguinalRecess 與 seat/fold fields，再完成 legPoint／legSectionPoint，之後才進入 tights support／brief separation／rise surface。

**Gate：** 每個 slice 都要有 HTML line/blob、stable source function、domain／invalid cases、fixed expected outputs、max／RMS error 和 target UCRT64 test result。

### Phase 2 — Scene geometry／topology／CPU data model

依 stable scene dependency order：profile／arch offsets／course map → torso → left/right leg skin 與 stocking charts → rise graph／normal copies → pelvic saddle → briefs → skirt collision hull → skirt rest geometry／simulation state → leg colliders → scene validation。保留 transactional temporary aggregate、failure cleanup、ownership transfer、borrowed pointer rebase。Rise graph 位於 geometry.c，patch BFS 位於 stocking.c；不要以舊 foundation 檔案名臆造 stable module mapping。

**Gate：** scene aggregate validation、topology／indices／chart copies／colliders／bounds／normals fixtures、allocation failure 與 partial cleanup tests。

### Phase 3 — CPU reference simulation／interaction

先移植 stable stocking.c、skirt.c、body_pose.c、camera.c、renderer_pick.c、pointer_state.h、win32_app.c、jobs.c 行為與資料所有權。D3D12 GPU simulation 不屬本階段完成條件。

**Gate：** 113 fixed-step trajectory comparisons、patch/rise weights、contact field、skirt state、body pose、Picking barycentric data、Win32 pointer capture／release replay 全部在 target 通過。

### Phase 4 — D3D12 rendering／resources／shader pipeline

移植 stable renderer behavior、resources.c、wool.c 與六個 HLSL source，重建 descriptor、root signature、PSO、upload/readback、resource state、fence lifetime、blend/depth/raster state、per-leg yarn shadow。DXBC .cso 必須使用 DXC 編譯為 DXIL；WIC texture upload 需遵守 GetCopyableFootprints row pitch。

**Gate：** 固定 pose／camera／resolution／lighting screenshot／ROI diff；檢查 120D coverage、skin maps、wool／pile、transparent two-sided draw order、brief depth、per-leg yarn shadow、hem／waistband。

### Phase 5 — Optional D3D12 GPU compute

先把 stable CPU reference 暴露成 deterministic per-step fixtures，再逐一設計 stocking integration、collision／face correction、stitch copy／normal、strain、contact deposit、skirt solver／render mesh candidates。stable 沒有 cloth compute shader；新 GPU kernels 必須視為新設計。定義 owner、source/destination version、producer／consumer、resource state、UAV barrier、thread ownership、reduction order、fixed-step boundary 與 fallback。不得把 ordered PBD 改成 Jacobi 而宣稱等價。

**Gate：** 每 fixed step 比較 positions、velocities、patch weights、colliders、face correction、strain、contact、skirt state、normals；保留可切回 CPU reference 的路徑。無 parity 或無端到端效益就不採用。

### Phase 6 — Integrated runtime／input／visual acceptance

整合 camera、Picking、Win32 capture、resize、drag plane、release settling、body reflex、fixed-step scheduler 與 render／simulation synchronization；處理 device lost、partial initialization、resize race、fence reuse、asset path、portable package。

**Gate：** scripted input replay 與 manual interaction 通過；front／side／rear／close-up／near-pole／high-yaw paths 無 NaN、basis flip 或錯誤 hit；D3D12 screenshots 及數值 fixtures 通過。

### Phase 7 — Profiling／aggressive optimization

先完成完整 scene runtime gate，再在 RTX 4060 實機以相同 build／scene／camera／input 建 before baseline。CPU QPC wall-time、D3D12 timestamp GPU scopes、PIX、VRAM、upload/readback、descriptor churn、barriers、draw／dispatch counts 分開記錄；Present／fence wait 不可誤稱 GPU execution time。warm-up 後輸出 p50／p95／p99 並保存原始 logs／PIX captures。

只有 bottleneck 經 profiling 證明且 visual／numerical regression pass，才測 async compute、multiple queues、parallel command lists、wave ops、groupshared、mesh shaders、VRS、ASD。每次只改一個主要因素，比較 end-to-end frame latency，不以單一 kernel speedup 或理論 occupancy 代替結果。

**Gate：** 固定 workload、相同 driver／clock policy、完整 before／after 數據與數值／畫面回歸；總體性能下降即拒收。

## 9. 驗收矩陣

- Geometry：rest samples 的 max/RMS position error；profile landmarks、cut boundary、rise bridge、waist、hem 分開比對。
- Normals：角度差及 seam copy 一致性；不可只比較平均值。
- Physics：每個 fixed step 比較 position／velocity／patch weights／collision／contact／PBD state。
- Picking：surface、nearest distance、triangle、UV、barycentric、world/local anchor、drag target。
- Shader：固定 camera/resolution 比較 hosiery coverage、weave frequency、grazing/highlight、skin shadow、wool/pile/hem ROI。
- Camera：front／side／rear、近 pole、close-up pattern、RMB horizontal／vertical pan scale。
- Performance：一律使用 `build.sh debug` Console binary 在 RTX 4060 Windows host 執行，由 CMD 保存原始 stdout／stderr。固定 scene、resolution、driver、camera path、fixed-step input、VSync／frame cap 與 clock policy，warm-up 後重複量測 p50／p95／p99。GPU execution time 必須另外以 PIX／D3D12 timestamp 取得，不能用 host wall-time 代替。

Tolerance 必須按欄位訂定。若無法證明等價，採用數學語意清楚的 reference path，不以肉眼暫時看不出直接通過。

## 10. 本次未執行事項

本次新增 Win32／D3D12 啟動骨架、UCRT64 build/package script 與 Windows UCRT64 CI，並以實際 Windows runner 找出兩項 build 問題：

- Run 49728320031：UCRT64 setup 與 shell syntax 通過，但 `-Werror` 將 Makefile 與 source 重複定義的 `COBJMACROS`／`WIN32_LEAN_AND_MEAN` 視為錯誤。已移除 Makefile 的重複 `-D`，修正 commit `736d687e541edf4f5c7f038b3e3fb74240fddc06`。
- Run 49728538328：`main.c` 編譯成功，`renderer.c` 因 MinGW-w64 的 aggregate-return COM wrapper 未啟用而失敗。依 MinGW-w64 header 的實際 C wrapper 定義，在 `src/main.c`、`src/renderer.c`、`src/renderer.h` 的 Windows／D3D12 headers 前加入 `WIDL_C_INLINE_WRAPPERS`；保留原本 `COBJMACROS` 呼叫形式。相關 source commits 為 `3ccc354dcb31ebca3b6e229c7d3933fb92792c2d`、`d1c6f3ccd2ab201d10aa0d010e6a27cc8617c1f1`、`80c1705a950a03ee7d59956e7509054f33bb26ad`。

最終 workflow revision commit `abc7c26e5ce82231bfda88af1bddc58390e46a1f` 的 run 49728898504 已全部通過：兩個 C translation units 編譯、D3D12／DXGI link、`objdump` runtime DLL import 檢查、package executable／sibling directories 檢查與 artifact upload。產物 artifact ID `16966538430`（31,498 bytes）。import table 包含 D3D12、DXGI、Windows system DLL 與 Windows UCRT API-set；沒有 MSYS2／MinGW runtime DLL imports。最新 workflow 以 build inputs path filter 與 branch-scoped concurrency 執行。

Run #794（ID `49735205864`）證明 Windows UCRT64 下 Release／Debug 兩組態可編譯、連結、通過 GUI／CUI PE subsystem、import table 與 package layout checks。尚未在 MSYS2 外以 Windows CMD 啟動 Debug Console binary，也未在 RTX 4060 實機驗證 adapter selection、Feature Level 12_2、Shader Model 6.5、D3D12 runtime、visual／numerical correctness 或 performance。新增 QPC 指標只有 clear-only bootstrap 的 host wall-time，沒有 D3D12 timestamp query heap，不能視為 GPU pass 或場景效能。尚未建立 HLSL／DXIL、PSO、geometry、textures（dist 內兩個 sibling folders 仍為空）、GPU simulation、Picking、camera control、yarn shadow、裙擺物理、tests、PIX capture 或 GPU benchmark。


本輪另修改 `src/renderer.c` 的 fence completion/error path。每次 event wait 後重新查核 `ID3D12Fence::GetCompletedValue`，辨識 device-removal sentinel；frame wait 與 queue-idle wait 共用同一 checked helper。這不改變 command submission order 或 GPU workload。最新 UCRT64 CI run 49732704029 已成功編譯、連結、完成 imported DLL／package layout checks 並上傳 artifact 16969535113。這仍不是 RTX 4060 runtime/device 驗收。

## 11. 官方技術來源與 repository 來源

### Microsoft／DirectX

1. **Feature Level 12_2** — Microsoft DirectX-Specs  
   https://microsoft.github.io/DirectX-Specs/d3d/D3D12_FeatureLevel12_2.html
2. **Hardware Feature Levels** — Microsoft Learn  
   https://learn.microsoft.com/en-us/windows/win32/direct3d12/hardware-feature-levels
3. **D3D_FEATURE_LEVEL enumeration** — Microsoft Learn  
   https://learn.microsoft.com/en-us/windows/win32/api/d3dcommon/ne-d3dcommon-d3d_feature_level
4. **D3D12_FEATURE_DATA_FEATURE_LEVELS structure** — Microsoft Learn  
   https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ns-d3d12-d3d12_feature_data_feature_levels
5. **D3D12 enhanced barriers** — Microsoft Learn  
   https://learn.microsoft.com/en-us/windows-hardware/drivers/display/enhanced-barriers
6. **D3D12_FEATURE_DATA_D3D12_OPTIONS12 structure** — Microsoft Learn  
   https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ns-d3d12-d3d12_feature_data_d3d12_options12
7. **DirectX Shader Compiler** — Microsoft DirectXShaderCompiler  
   https://github.com/microsoft/DirectXShaderCompiler

### NVIDIA

8. **GeForce RTX 4060 Ti & RTX 4060 Graphics Cards** — NVIDIA  
   https://www.nvidia.com/en-us/geforce/graphics-cards/40-series/rtx-4060-4060ti/

### Repository

9. **Canonical silk.html** — native-d3d11-stable-0.0，blob 3d303ec2fd11c47990f9ad715b72a2d09ec246ec  
   https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/silk.html
10. **Active stable source tree**  
   https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-stable-0.0/src
11. **Active stable shaders／tests／build**  
   https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-stable-0.0/shaders  
   https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-stable-0.0/tests  
   https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/Makefile  
   https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/scripts/build.sh
12. **Stable compile／debug evidence**  
   https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/compile.log  
   https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/debug.log
13. **D3D12 target WORK_PROMPT**  
   https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/docs/WORK_PROMPT.txt

### Additional D3D12 shader delivery and shared-memory references

16. **D3D12_SHADER_BYTECODE structure** — Microsoft Learn，頁面未標示個人作者。 https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ns-d3d12-d3d12_shader_bytecode
17. **ID3D12Device1::CreatePipelineLibrary method** — Microsoft Learn，頁面未標示個人作者。 https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12device1-createpipelinelibrary
18. **ID3D12PipelineLibrary::Serialize method** — Microsoft Learn，頁面未標示個人作者。 https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12pipelinelibrary-serialize
19. **D3D12_CACHED_PIPELINE_STATE structure** — Microsoft Learn，頁面未標示個人作者。 https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ns-d3d12-d3d12_cached_pipeline_state
20. **D3D12 Advanced Shader Delivery - State Object Database** — Microsoft DirectX-Specs，文件未標示個人作者。 https://microsoft.github.io/DirectX-Specs/d3d/StateObjectDatabase.html
21. **Prepare your game for Advanced Shader Delivery (ASD)** — Microsoft DirectX-Graphics-Samples README，未標示個人作者。 https://github.com/microsoft/DirectX-Graphics-Samples/blob/master/Samples/Desktop/D3D12AdvancedShaderDelivery/readme.md
22. **Advanced Shader Delivery: D3D Shader Cache Registration (D3DSCR) API** — Microsoft DirectX-Specs，文件未標示個人作者。 https://github.com/microsoft/DirectX-Specs/blob/master/d3d/ShaderCacheRegistrationAPI.md
23. **DirectX 12 Agility SDK Downloads** — Microsoft DirectX Developer Blog，官方頁未標示個人作者。 https://devblogs.microsoft.com/directx/directx12agility/
24. **CUDA GPU Compute Capability** — NVIDIA Developer，官方頁未標示個人作者。 https://developer.nvidia.com/cuda/gpus
25. **2.3. Writing SIMT Kernels** — NVIDIA CUDA Programming Guide，章節 2.3.4.2 Shared Memory Access Patterns。 https://docs.nvidia.com/cuda/cuda-programming-guide/02-basics/writing-cuda-kernels.html

本節新增來源是 DXIL、PSO cache、ASD registration 與 NVIDIA shared-memory bank model 的直接技術依據；RTX 4060 driver 是否支援 ASD 仍須在目標機確認。


本計畫把 HTML 行為、foundation Native 實作、D3D12 target design 分成三層；不把待實作方案敘述成現況，也不把未量測優化寫成已證明加速。
