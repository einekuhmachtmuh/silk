# Native D3D12／RTX 4060 侵略性優化實作計畫

基準日期：2026-12-17  
目標分支：native-d3d12-rtx4060-dev  
唯一視覺／行為基準：native-d3d11-foundation 的 silk.html  
基準 HTML blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec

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

目標分支 silk.html 已直接複製 native-d3d11-foundation 的完整 Git blob。Source／target blob SHA 相同：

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

### 3.2 Native D3D12 source 已開始從零建立

目標 branch 起始時只有 docs／silk.html，沒有 Native source tree。依本次實作要求，native-d3d11-foundation 僅作為行為／資料流比較來源；不把它的 C renderer、D3D11 shader、Makefile 或 build output 複製進本分支。

本次新增：
- `src/main.c`：Win32 window、message/render loop；Debug 組態使用 Console `main` entry，Release 保留 GUI `WinMain`。
- `src/debug.h`、`src/debug.c`：`SILK_DEBUG` 控制的 QPC 計時與 console metrics；Release 巨集展開為 no-op。
- `src/renderer.h`、`src/renderer.c`：D3D12 device／queue／swapchain／RTV／fence 的第一版啟動骨架。
- `src/geometry.h`、`src/geometry.c`：Phase 1 的 profile／thighArch／torsoSections 數學 oracle，含 leg cross-section helpers、thighSurface pre-pelvis base、standalone `pelvicSurface` 與 `halfPelvis` C APIs；尚未接入 scene mesh 或完成 `thighSurface` upper merge。
- `tests/geometry_curve_test.c`：135 項 profile／leg／thigh／pelvicSurface／halfPelvis 固定數值與 invalid-input oracle checks。
- `scripts/build.sh`、`Makefile`、`.clang-format`：UCRT64 Release／Debug build、portable package、PE subsystem／runtime DLL import checks、`test` 入口與 Allman／Tab 格式設定。

目前 renderer 只選取非 software 的 NVIDIA adapter，要求 `D3D12CreateDevice` 成功建立 Feature Level 12_2 device，再明確查核 Feature Level 12_2 與 Shader Model 6.5；建立 Direct queue、雙 buffer flip-discard swapchain、RTV、fence，並清除／Present 畫面。它尚未建立 scene geometry、root signature、PSO、HLSL／DXIL、texture、camera、Picking 或物理系統。package 會建立 executable sibling 的 `shader/`、`textures/` 空目錄；本次尚未複製任何 texture，因為目前沒有材質取樣路徑需要它們。

參考分支的 D3D11 source、SM5／DXBC `.cso` 與其測試結果均不能視為本分支的實作或驗收。後續 C／HLSL 必須依 HTML 的函式語意重新實作；只有經確認被 HTML 預設畫面實際使用的必要 texture 才可選擇性複製。

### 3.3 已查明的主要 HTML ↔ Native 落差

| HTML 行為 | foundation Native 實況 | D3D12 必要修正 |
|---|---|---|
| 每個 fixed substep：clear hull → 更新 stocking nodes → 每個有效 node deposit → skirt step | silk_skirt_update 先執行；該函式只沿 stocking origin→target 取 5 個 segment samples；之後 renderer draw 才 dispatch GPU stocking | 同一 queue：stocking update → per-particle contact deposit → skirt update；不 readback 全粒子。 |
| updateMeshStrain 使用 tangent-frame area ratio、axial ratio、load weight | stocking.hlsl 以 max(stretch_u,stretch_v) 作 elongation | 重現 HTML descriptor，並以相同 geometry／patch state 比對每個節點與 pixel shader coverage。 |
| risePatch 在 p.y >= tightsTop-.012 時停止該節點的 BFS traversal | silk_stitch_begin_patch 不給該 node weight，但仍遍歷其 adjacency | 上界 node 不可繼續擴張 BFS；比較 visited set、weights、copies。 |
| tightsSupport 用 theta±.002、height±.001 估 tangent | silk_geometry_sample_tights_support 兩方向都用 .002 | 分離有限差分步長；對照 position、normal、offset surface。 |
| hitCloth 以目前 render geometry 做 nearest hit，再取 triangle／UV／barycentric | renderer_pick 線性 CPU scan；絲襪 triangles 使用 particle.rest，不是 GPU live state，且以最大 barycentric corner 當 drag particle | 以 live GPU surface 作 hit；保留 full barycentric anchor／UV；使用非阻塞 GPU pick 或同版本 live-geometry CPU BVH。 |
| 每腿獨立 1024² yarn depth／coverage shadow；完整絲襪無 tear 仍投影至 skin | D3D11 renderer 只有 192×1 skirt edge-shadow texture，沒有 per-leg intact yarn depth／coverage pass | 新增 intact yarn shadow；只移除 damage／fray branch，不可刪除完整 yarn shadow。 |
| poseTravel／setLegPose／tickReflex 依正常拉力改變腿部 pose、skin、collider | foundation Native 沒有完整 load-driven reflex pose 對應 | 加回 normal load response；只刪除 tear pulse。 |
| orthographic sightLine 使用相機方向；softbox phase 隨時間改變 | Native hosiery shader 使用 normalize(cameraPosition-worldPosition)，softbox 固定 | 改成符合 orthographic view 的平行視線；保留 time-dependent softbox phase。 |
| 單一 1/90 accumulator 串起 stocking physics 與 skirt drape | Native skirt 與 cloth 使用分開 accumulator，分別在 WinMain 與 renderer draw 更新 | 統一 fixed-step scheduler，讓跨系統資料順序可證明。 |

以上均是 correctness work，不是可有可無的微調。詳細方程與函式責任放在 docs/IMPLEMENT_DETAIL.md。

## 4. D3D12 execution architecture

### 4.1 Authoritative state

每一類可變 state 只能有一個 authoritative owner：

- GPU：stocking particle position／velocity、patch integration、rise representatives、strain descriptor、collision projection、contact deposit、skirt solver、dynamic skirt vertices／normals、yarn depth／coverage。
- CPU：Win32 input、camera control、immutable geometry／topology initialization、resource lifetime metadata、diagnostics、CPU reference tests。
- 不允許 CPU 每 frame 修改 GPU-owned particles；不允許為了 log／Picking 每 frame readback 整份 particle buffer。

CPU 產生的 dynamic mesh 若需 GPU draw，須比較 UPLOAD direct draw 與 DEFAULT＋copy 的端到端成本；不可僅憑 heap 名稱推論效能。

### 4.2 Fixed substep graph

第一版使用單一 Direct queue，使同一 queue 中的 command order 先提供正確性基線。每個 1/90 s substep 必須依序：

1. 清空該 substep 的 hull_contact。
2. 更新 stocking regular patch／rise patch 的 source/destination particle state。
3. 完成 owner／peer collision、face correction、stitch copy sync、strain／normal 所需 pass。
4. 對當步實際移動並符合 HTML 條件的 stocking nodes deposit 到 hull_contact。
5. skirt solver 讀取同一步 hull_contact，更新 Verlet、constraints、pin、collision。
6. 更新 skirt render mapping、panel separation、normal、hem／waistband。
7. 進入下一 substep 或 graphics pass。

多個 fixed substeps 必須重複整個 graph；不可以先跑完所有 stocking substeps，最後只讓 skirt 讀取一份 contact。GPU queue／barrier 是實現資料順序的機制，不是改變演算法順序的藉口。

### 4.3 合法平行化與 PBD

Stocking particle integration 以每個 particle 一個 owner thread、讀 source／寫 destination ping-pong；不同輸出粒子互不覆寫，可全域平行。

Skirt PBD 為 in-place sequential projection。令 link e_i 的端點集合 V_i={a_i,b_i}。若 i<j 且 V_i∩V_j 非空，則 e_i 必須先於 e_j：

$$e_i\rightarrow e_j\iff i<j\land V_i\cap V_j\ne\varnothing$$
對 dependency DAG 做 topological levelization；同一 level 的 links 沒有共享端點，可平行；不同 level 必須有全域順序。此法能保留原始 link insertion order 的 shared-node 更新次序。dispatch／barrier overhead 可能高於 CPU solver，故只有經 PIX 實測改善 total frame time 才採用；不可直接把 ordered PBD 改成 Jacobi snapshot solver。

### 4.4 CPU worker pool

恢復 foundation silk_jobs worker pool；優先用於 profile／arch lookup、獨立 body／stocking rest mesh、texture decode、wool generation、靜態 upload staging preparation。不可直接平行寫共享 stitch node、hull max bins、normal、contact cell；需先分割輸出再 deterministic reduction／atomic。D3D12 command recording 起初使用單一 recording thread；只有 QPC 顯示其為瓶頸，才拆分獨立 render pass command lists。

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

foundation .cso 是 D3D11／DXBC，不能當作 D3D12 DXIL。恢復後需將 DXC 置於 build-time，正式 shader profile 為 vs_6_5／ps_6_5／cs_6_5；執行 DXIL validation、reflection、C/HLSL ABI checks，runtime 只載入 executable sibling shader/ 的 DXIL。

必須保留的 entry points：
- solid_vs_main、solid_ps_main
- stocking_vs_main、stocking_ps_main
- cloth_cs_main、cloth_faces_cs_main、cloth_projection_cs_main
- skirt_vs_main、skirt_ps_main、skirt_pile_vs_main、skirt_pile_ps_main、skirt_hem_ps_main、skirt_waistband_ps_main
### 5.1 預編譯 DXIL 與 target-native machine code 的界線

D3D12 Graphics／Compute PSO 接受 D3D12_SHADER_BYTECODE（pointer＋byte length）；Microsoft 文件說明 FXC／DXC 編譯 blob 可整個原樣載入。因此本專案可在 build-time 使用 DXC 預先產生 DXIL，package 至執行檔旁 shader/，由主程式直接讀取 blob 並傳入 PSO descriptor，runtime 不呼叫 DXC。

DXIL **不是** NVIDIA SASS，也不是 RTX 4060 最終 machine instruction stream。公開 D3D12 PSO API 沒有把 CUDA cubin／SASS 當成 shader bytecode 的輸入契約。舊 foundation .cso 是 D3DCompileFromFile、Shader Model 5.0 的 D3D11／DXBC 輸出，不能重新命名或直接當 DXIL。

目標產物與資料流：

1. shaders/*.hlsl → build-time DXC，以明確 entry point 與 vs_6_5／ps_6_5／cs_6_5 profile 編譯。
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

$r(e)=\frac{1}{1+2.65\min(5,\max(0,e))}$
thin-sheet coverage：

$\alpha_s=1-(1-\min(0.992,\max(0.001,\rho+0.039k+0.083s+0.115l)))^{r(e)}$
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

### Phase 0 — Construct the native D3D12 baseline from scratch

不恢復或複製 D3D11 foundation source。從零建立 C11／MinGW-w64 UCRT64 build 與 portable package，先實作 Win32 window、NVIDIA hardware-adapter selection、Feature Level 12_2／Shader Model 6.5 查核、Direct command queue、雙 buffer flip-discard swapchain、RTV、frame fence、resize 與 clear／Present。D3D12 Debug Layer 預設關閉；只有明確設定 `SILK_D3D12_DEBUG=1` 才嘗試啟用。接著才增加 DRED、DXC／DXIL、root signature、PSO 與真正的 scene rendering。不得把建立空的 sibling folder 說成資產載入已完成。

**CI Gate（Release／Debug 雙組態，已通過）：** `.github/workflows/windows-ucrt.yml` 對 build-input push／pull_request 安裝 MSYS2 UCRT64、GCC、binutils、make，先執行 CPU function-oracle tests，再分別建置 Release GUI package 與 instrumented Debug Console package。Run #794（ID `49735205864`）驗證雙組態 build／package；Run #795（ID `49737240174`）通過 23 profile checks；Run #796（ID `49738917469`，source commit `9e1718b07f088ed15b4f94b0d9bd575642ab9069`）通過 57 個累計 checks，Release／Debug build、verify 與 artifact uploads 均成功。Run #796 Release artifact `16972235265`，36,554 bytes，SHA-256 `a821d8ea48ede5cc65b8dddade30a41a94fe2113f3cab597342678a07ca1ce33`；Debug artifact `16971995908`，150,354 bytes，SHA-256 `afd35c37f8fd71052fac40ed9cc532ccfcba87d300362c70137c7f606eb457ae`。CI 不啟動 application，也不提供 RTX 4060 GPU scene 驗收.

**Manual Runtime Gate（硬體/API 部分已有五份使用者 log；portable-launch provenance 尚未獨立核實）：** 五份 instrumented Debug runtime logs 均記錄 `NVIDIA GeForce RTX 4060 Laptop GPU`、`feature_level=12_2`、`shader_model=6_5` 與 `process_exit_code=0`。最新紀錄是使用者於 2026-12-17 在 commit `24977228a93f1b9defd28f70273b1f8afde27f49` 更新的 repository `tests/debug.log`（1440×895）：5 個完整 600-sample windows 加 1 個 245-sample partial window，共 3,245 samples。依 log 中四捨五入後 window means 與 sample count 加權，`frame_loop_wall` 約 6.044151 ms，`renderer_draw_wall` 約 6.043966 ms；完整 windows 的 frame means 為 6.060、6.058、6.059、6.059、6.033 ms，partial mean 為 5.926 ms；renderer means 分別為 6.059、6.058、6.059、6.059、6.033、5.926 ms。Median 範圍 5.871–6.080 ms，p95 為 6.569–7.124 ms，p99 為 6.882–7.939 ms，max 為 8.448–18.485 ms。另記錄 `renderer_init_wall_ms=379.645`，這是獨立初始化量測，不計入 frame samples。先前 5,305-sample 與 1,902-sample logs 是不同執行批次，不可合併成一個 run，也不可據此宣稱場景效能改善。所有這些數值都是目前 clear／Present path 的 host QPC wall-time，可能包含 fence wait、driver overhead 與 Present blocking，不是 GPU execution time。`frame_loop_wall` 與 `renderer_draw_wall` scope 不同且逐筆統計並非完全相同。最新 `tests/debug.log` 沒有 executable 完整路徑、建置來源或啟動 shell，故不能單憑它證明 Release package 已在 MSYS2 外獨立啟動；目前也沒有 scene、simulation、GPU timestamp 或 GPU pass，不能作為場景正確性／GPU 效能驗收。

### Phase 1 — HTML ↔ Native function oracle

為 profile、leg／tights、rise、pull、strain、collider、skirt field、PBD、Picking、camera、shader input 建立 fixed fixtures。修正第三節落差；每項測試保留 canonical HTML blob／line range 註記。

**第一個 slice 已完成（2026-12-16）：** 新增 `src/geometry.c`／`src/geometry.h`，以 HTML `profile`、`curveSlopes()`、`sampleCurve()`、`sampleProfile()`（canonical `silk.html` L39093-L39135）建立 20-row profile sampler，涵蓋 half-width、front、horizontal centre、back。Run #795（ID `49737240174`，commit `a68ce78edfb16f91bdedefe3d3d8d99e90b55738`）的 UCRT64 CI 通過 23 checks，並完成 Release／Debug build、verify 與 artifact upload。

**第二個 slice 已完成（2026-12-16）：** 依 HTML `thighArch`、`adductorWidth()`、`legCenter()`、`halfDepth()`（L39235-L39271）新增 12-row arch table，以及 `silk_geometry_calculate_leg_center()`、`silk_geometry_calculate_half_depth()`、`silk_geometry_calculate_stance_height()`、`silk_geometry_calculate_adductor_width()`。在相同 `geometry_curve_test.c` 增加 34 項固定輸出／邊界／錯誤輸入 checks。Run #796（ID `49738917469`，source commit `9e1718b07f088ed15b4f94b0d9bd575642ab9069`）在 Windows UCRT64 GCC 通過全部 57 checks，並完成 Release／Debug package build、verify 與 upload。這仍只是 leg cross-section primitives；完整 `thighSurface()`、`halfPelvis()`、`legPoint()`、tights support 與 mesh topology 尚未完成，Phase 1 gate 仍開啟。

**第三個 slice 已完成（2026-12-16）：** 依 HTML `thighSurface(u,v,side)`（L39273-L39303）新增 `SilkGeometryPoint` 與 `silk_geometry_calculate_thigh_surface_base()`，移植 profile／leg centre／stance 基礎截面及 patella facet、recess、quadriceps、tibial ridge、thigh plane、tendon、calf heads、hamstrings、popliteal、calf、condyle 位移。此 API 僅接受 `u∈[0,1]`、`height∈[0,2.48]`、side=-1／+1；高度上界是刻意的語意界線：HTML 在 `y>2.48` 開始 adductor／halfPelvis inner join，`y>2.86` 開始 pelvis blend，`y>2.96` 又加入上方 recess，故不可把 base-only 輸出冒充完整上腿表面。新增 20 個 double-precision HTML oracle 點位與 7 個 invalid-input checks，累計 84 checks。Windows UCRT64 Run #797（ID `49741113291`，source commit `41c11c52744122b36b8171cef0f6c0d5226e1bb5`）通過 84 checks、Release／Debug build、verify 與 artifact upload。`thighSurface` 上半部、`halfPelvis`、`legPoint`、`legSectionPoint`、tights support 與 mesh topology 仍未完成。

**第四個 slice 已完成（2026-12-17）：** 依 HTML `torsoSections`／`torsoSection()`（L39150-L39174）、`glutealFold()`（L39175-L39178）與 `pelvicSurface()`（L39179-L39200）新增 14-row torso section table 及 `silk_geometry_calculate_pelvic_surface()`。此 API 按 HTML 順序計算 torso width/front/back、front/rear weighting、gluteal fold、seat／cheek、groove、sacrum、belly 與 iliac fields；高度以同一 cubic Hermite curve 規則作端點 clamp，輸入 sine/cosine 僅接受有限且落在 [-1,1] 的 trig components。新增 22 個 double-precision HTML oracle 點位及 6 個 invalid-input／null-output checks，累計 112 checks。Windows UCRT64 Run #832（ID `49995053232`，source commit `c733bd12ce05fbcf40f081b2a77371fd1de767d6`）通過 112 checks、Release／Debug build、verify 與 artifact upload。這只完成可獨立驗證的 `pelvicSurface` primitive；當時 `halfPelvis` angular branch／closure、`thighSurface` upper blend、saddle、adductor merge、groin recess 與完整 pelvis／leg mesh 仍未完成。

**第五個 slice 已完成（2026-12-17）：** 依 HTML `halfPelvis(y,side,s,c)`（L39207-L39218）新增 `silk_geometry_calculate_half_pelvis()`。以 `atan2(c,side*s)` 分割左右 half-pelvis 的 angular domain；保留 `0.75π + 1e-8` 的 HTML seam threshold，主區域將角度乘 `2/3` 後呼叫已驗證的 `pelvicSurface`，閉合區域則以 posterior／anterior sagittal endpoints 和 `clamp(0.5+c/√2,0,1)` 線性內插建立 x=0 closure。使用 double 計算 angular decision／mapping，再轉 float 餵入既有 C primitive；輸出仍維持 HTML 的輸入 y。新增 16 個 double-precision HTML oracle 點位與 7 個 invalid-input／null-output checks，累計 135 checks。Windows UCRT64 Run #833（ID `49997363272`，source commit `9e709a88a512cfc315d26a39ccdcd2b8adbb9111`）通過 135 checks、Release／Debug build、verify 與 artifact upload。此 slice 只關閉 `halfPelvis` primitive；`thighSurface` upper blend、saddle、adductor merge、groin recess、`legPoint`／`legSectionPoint`、tights support／mesh 及 scene rendering 仍未完成。

**Gate：** 每項功能都有來源位置、公式／資料流、邊界條件、輸出比較；未通過不可進 D3D12 port.

### Phase 2 — Complete D3D12 device validation and diagnostics

在 Phase 0 啟動骨架上補齊 adapter／driver identification、D3D12 options 與 wave capability query、DRED breadcrumbs／page fault、device-removal recovery diagnostics、timestamp query heap、descriptor/root-signature layout、minimal graphics PSO 與 GPU validation。Render target／depth target formats 需與後續 shader pipeline 共用一致規格。

**Gate：** RTX 4060 實機 driver 回報 FL12_2／SM6.5；DRED／resize／device-removal diagnostics 能指出 API、階段、HRESULT、adapter／driver、resource 與 fence。未回報 12_2 即正式 target failure。

### Phase 3 — Graphics pipeline

移植 solid、skin、stocking、skirt、pile、hem、waistband shaders；建立 PSO、sampler、blend、depth-stencil、rasterizer、two-sided passes、leg order、edge texture、intact yarn shadow。不在此階段引入 simulation 變數。

**Gate：** 固定 pose、camera、resolution 下畫面 diff 通過，特別檢查 120D texture、grazing highlights、transparent overlap、skin shadow、skirt pleats／hem／waist。

### Phase 4 — GPU stocking simulation

移植 ping-pong、regular patch／rise patch、own／peer collision、ordered face correction wavefront、stitch copies、normal、strain。修正 rise BFS 上界條件。

**Gate：** 每個 1/90 s step 對比 position、velocity、collision projection、patch weights、rise copies、face samples、strain、normal。

### Phase 5 — GPU same-substep contact 與 skirt

將 moved nodes 真正 deposit 到 hull bins，平行化採 deterministic atomic max 或分段 reduction，維持 contact=max(old,new)。同一 queue 接 skirt solver。先保留 ordered PBD，再評估 dependency DAG；GPU compute 若不改善總 frame time，保留 CPU reference。

**Gate：** 每 step 比較 contact field、skirt state、PBD link residual、pin/collision、panel angles、render position/normal；不可只比較最後靜止畫面。

### Phase 6 — Picking／camera／pose／input

實作 live geometry picking、nearest blocker、hem mapping、barycentric anchor、drag plane；加回 pose/reflex；yaw／pitch 大範圍自由且 pole-safe；RMB camera-basis pan；camera／zoom／near-far／picking 使用相同 projection state。

**Gate：** hit point 與 visible geometry 一致；drag patch 正確；RMB pan 按 camera basis；大 yaw／pitch 不出 NaN／basis flip。

### Phase 7 — Aggressive performance pass

所有實機效能測試一律先執行 `bash scripts/build.sh debug`，再從 Windows CMD 啟動 `dist/silk_native.exe` 並保存完整 stdout／stderr；不得以 CI runner、compile time、Release GUI process 或肉眼 FPS 代替。主程式 timing points 使用 `src/debug.h` 的 `SILK_DEBUG_TIMER_BEGIN`、`SILK_DEBUG_TIMER_ELAPSED_MS`、`SILK_DEBUG_RECORD_FRAME` 等 C macros；只有 `build.sh debug` 所設定的 `SILK_DEBUG` 啟用計時。Debug 與 Release 均保留 `-O3`。目前 QPC 輸出 renderer initialization、frame-loop 與 renderer-call host wall-time；120 frames warm-up 後每 600 samples 輸出 min／p50／p95／p99／mean／max。renderer call 可能包含 fence wait、driver overhead 與 Present blocking，不是 GPU execution time。

待 Phase 2 建立 D3D12 timestamp query heap 後，才用 PIX／GPU timestamps 拆分 stocking integration、rise、face correction、contact deposit、skirt PBD、panel／normal／hem、yarn shadow、opaque、transparent。GPU query resolve／readback 不得每 frame 強制 CPU-GPU synchronization。QPC 記錄 CPU input、geometry init、job scheduling、command record、submit／wait；另量測 VRAM、upload/readback、descriptor churn、barriers、draw／dispatch counts、p50／p95／p99 frame time。

只有當 profiling 顯示 bottleneck 且 visual/numerical regression pass 時，才新增 compute/copy queue、parallel command lists、wave ops、mesh shaders、VRS。Shared-memory variants 另須通過 bank-layout／occupancy／barrier profiling；缺少 bank counter 時要記錄 unavailable，不得當作零 conflict。ASD 只能在 RTX 4060 driver／compiler ABI／deployment registration 確認後列入 package optimization。不得為使用硬體功能而引入功能無關的工作。

**Gate：** 每項優化都有 before／after 數據與 visual/numerical regression；只改善單一 pass 卻增加總 GPU time 不算成功。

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

9. **Canonical silk.html** — native-d3d11-foundation，blob 3d303ec2fd11c47990f9ad715b72a2d09ec246ec  
   https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
10. **D3D11 foundation IMPLEMENT_DETAIL.md**  
    https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md
11. **D3D11 foundation SILK_REF.md**  
    https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md
12. **D3D11 foundation SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md**  
    https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_HTML_EXECUTION_AND_RENDERING_ANALYSIS.md
13. **D3D11 foundation scripts/build.sh**  
    https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/scripts/build.sh
14. **D3D11 foundation Makefile**  
    https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/Makefile
15. **D3D11 foundation source and shaders**  
    https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation/src
    https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation/shaders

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
