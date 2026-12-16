# LAST_WORK_REPORT

工作日期：2026-12-16
分支：native-d3d12-rtx4060-dev
本次工作：核對 silk.html 與 foundation reference；深化 DXIL／target-native shader delivery 與 shared memory banking；新增 display-math 單行規則。

## 1. 本次實際檢查的基準

### 1.1 工作前報告與文件

本次工作前先讀取本文件，並讀取 docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、docs/GITHUB_MARKDOWN_LATEX_RULES.txt、docs/NAMING_CONVENTIONS.md、指定 branch 的 silk.html，以及 build／source 路徑存在性。

指定 branch 的 silk.html 與前次報告記錄相同：

- Blob SHA：3d303ec2fd11c47990f9ad715b72a2d09ec246ec。
- 行數：43,937。
- 字元數：1,935,711。

完整 HTML blob 已取得；本次掃描 app 自有 function index，並核對初始幾何、絲襪、rise stitch topology、dressHull、skirt drape、camera、Picking／pull、collider、reflex、strain、yarn shadow 與 animate 的關鍵程式區段。

### 1.2 Target branch 實際檔案狀態

下列路徑在 native-d3d12-rtx4060-dev 均回傳 404：

- scripts/build.sh
- Makefile
- src/renderer.c
- src/renderer_draw.c
- src/renderer.h
- shaders/cloth_cs.hlsl
- textures/skin_dermis.jpg

因此本次只能直接修改現存文件；沒有 C／HLSL source 可供 D3D12 port、compile 或 RTX 4060 實機測試。

### 1.3 Foundation reference branch 的 build／shader compiler 核對

另讀取 native-d3d11-foundation 的 scripts/build.sh、Makefile、.clang-format、src/renderer_draw.c、shaders/cloth_cs.hlsl 與 tools/shadercheck.c：

- scripts/build.sh 要求 MSYS2 UCRT64，檢查 GCC target 為 x86_64-w64-mingw32；release 執行 make clean package，verify 執行 make verify。
- Foundation Makefile 使用 GCC C11／O3／static package，將 executable、shader、textures 放進 package sibling folders；也有 stitch／wool／resource／geometry／pick tests 及 MSYS2 DLL import check。
- .clang-format 設定 Allman braces 與 Tab indentation。本次只改 Markdown／TXT，沒有變更原始碼格式。
- tools/shadercheck.c 的 compiler 實際是 D3DCompileFromFile，targets 為 vs_5_0／ps_5_0／cs_5_0，輸出 .cso；這是 D3D11 Shader Model 5.0／DXBC 流程，不是 D3D12 DXIL。

故文件將恢復 UCRT64 package／verify 有效流程與改用 build-time DXC 編譯 DXIL 分開規劃，不將舊 .cso 改名後冒充 DXIL。

## 2. silk.html 流程核對結果

確認的初始建構依賴順序：textile／brushed wool、profile、body／leg、tights、rise stitches、briefs／saddle、dressHull、skirt solver/render mapping、yarn shadows、camera／input。

Display frame 先將 display dt clamp 至 0.055 秒，再使用 1/90 秒 fixed-step accumulator。每個 substep 都依序執行 dressHull.clear()、physics(step)、drape.step(step, grab, windTime, windStrength)；所有 substeps 完成後執行 drape.flush()，再更新 body transform、contact skin、strain、cloth normals、joined stitch normals、time-varying light、yarn shadows，最後 render。

physics() 更新 stocking patch／collision，並把符合條件的實際移動節點交給 dressHull.deposit()；drape.step() 在同一個 fixed substep 讀取 contact field。deposit 對局部最多 5×5 cells 寫入 max(old,new)。這與以 origin→target 的固定 5 個 segment samples 近似不同，不能替代。

另核對 input override：HTML capturePointer() 現況把右鍵或 Shift+左鍵指定為 orbit；使用者專案要求卻明確指定右鍵沿 camera screen-right／screen-up 平移。新文件將其標為 project override，不把它錯寫成 HTML 現況。專案允許自由 yaw／pitch，也優先於 HTML 現有較窄的 pitch clamp。

## 3. 文件修改

### 3.1 docs/IMPLEMENT_DETAIL.md

- 完整保留原文件，將所有既有 display-math block 轉為單一實體行 $$...$$。
- 新增第 17 節：DXIL、target-native machine code、PSO cache 與 Advanced Shader Delivery。包含 D3D12_SHADER_BYTECODE、DXC build-time pipeline、reflection／manifest／ABI validation、主程式 runtime load、Pipeline Library／Cached PSO、ASD 的 SODB→IHV compiler plugin→PSDB→registration 流程、support prerequisites 與 fallback。
- 結論明確：預編譯 DXIL 可由主程式讀取並交給 PSO API；DXIL 不是 NVIDIA SASS；本機 PSO cache 是 machine／driver-specific cache；ASD 是 optional deployment path。
- 新增第 18 節：NVIDIA 32-bank 模型、地址映射公式、32×32 transpose 32-way conflict、33-word padding、向量／packed type caveat、wave size 與 group barrier 界線。
- 針對 stocking ping-pong、stitch CSR、face correction、DressHull contact、skirt PBD、normal reduction 逐一設定是否值得試 groupshared、必須維持的演算法語意與 profiling gate。
- 新增第 19 節技術來源網址。

### 3.2 docs/IMPLEMENT_PLAN.md

- 原有多行 display-math block 全部轉為單行。
- 新增 5.1：build-time DXIL／主程式載入／本機 pipeline cache。
- 新增 5.2：optional ASD 與 SODB／PSDB／registration／driver ABI 前提。
- 新增 5.3：shared memory banking 與各 kernel 的初始策略及 benchmark。
- 明確記錄右鍵 pan 是 project override，不等於 HTML 原始右鍵 orbit。
- 更新 Phase 2／Phase 7 gate：冷啟動 DXIL PSO creation、cache hit／invalid cache fallback、ASD optional check、bank layout／occupancy／barrier profiling。
- 新增 D3D12 shader delivery、ASD registration、NVIDIA GPU capability／shared-memory bank model 的官方技術來源。

### 3.3 docs/GITHUB_MARKDOWN_LATEX_RULES.txt

- 全檔重寫並保留既有行內數學、美元字元跳脫、TEST10_CONTACT_ANALYSIS.md 的數學表示慣例。
- 新增強制規則：每個 $$...$$ 開啟符、公式內容、關閉符必須完整位於同一實體行；公式前後留空行；多步推導分成多個獨立單行公式。
- GitHub Docs Writing mathematical expressions 的 Cauchy–Schwarz display formula 範例本身即將完整 $$...$$ 放在單行；新規則是本 repository 的強制格式，並非聲稱 GitHub 不支援 multiline math fenced block。

## 4. 修改後查核

- 三份文件透過 GitHub API 寫入並重新讀取；最後又重新讀取並補齊 IMPLEMENT_PLAN 的官方來源清單。
- IMPLEMENT_DETAIL.md：所有含 $$ 的行都恰有兩個 delimiter；沒有 standalone $$ 行；delimiter 總數為偶數。
- IMPLEMENT_PLAN.md：同樣逐行驗證所有 display-math delimiter，沒有 standalone delimiter 行。
- GITHUB_MARKDOWN_LATEX_RULES.txt：確認存在單一實體行規則及範例。
- LAST_WORK_REPORT.md：本文件為本次工作報告，整份內容取代前次報告。
- 沒有修改 C／HLSL source，也沒有修改 NAMING_CONVENTIONS.md。

## 5. 尚未完成

- 尚未將 src／shaders／textures／tests／tools／scripts/build.sh／Makefile 恢復至目標 branch。
- 尚未建立 D3D12 device／queue／descriptor／resource／barrier／PSO implementation。
- 尚未加入 DXC compiler build rules、DXIL validation／reflection／ABI checks。
- 尚未在 RTX 4060 實機查詢 Feature Level 12_2、Wave Ops、driver／runtime 或 ASD compiler ABI support。
- 尚未執行 WARP、D3D12 debug layer／DRED、PIX／Nsight profiling、visual regression、per-substep numerical regression 或 RTX 4060 benchmark。
- 尚未實測任何 groupshared layout、Pipeline Library 或 ASD 的效能。

建議下一階段先恢復 native-d3d11-foundation 的 C/HLSL/build/test baseline 至目標 branch，重現既有 D3D11 regression；之後再改成 DXC／DXIL pipeline。ASD 與 groupshared 優化應排在可重複的 correctness baseline 後。

## 6. 本次核實的技術來源

1. **D3D12_SHADER_BYTECODE structure** — Microsoft Learn，頁面未標示個人作者。 https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ns-d3d12-d3d12_shader_bytecode
2. **ID3D12Device1::CreatePipelineLibrary method** — Microsoft Learn，頁面未標示個人作者。 https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12device1-createpipelinelibrary
3. **ID3D12PipelineLibrary::Serialize method** — Microsoft Learn，頁面未標示個人作者。 https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12pipelinelibrary-serialize
4. **D3D12_CACHED_PIPELINE_STATE structure** — Microsoft Learn，頁面未標示個人作者。 https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ns-d3d12-d3d12_cached_pipeline_state
5. **D3D12 Advanced Shader Delivery - State Object Database** — Microsoft DirectX-Specs，文件未標示個人作者。 https://microsoft.github.io/DirectX-Specs/d3d/StateObjectDatabase.html
6. **Prepare your game for Advanced Shader Delivery (ASD)** — Microsoft DirectX-Graphics-Samples README，未標示個人作者。 https://github.com/microsoft/DirectX-Graphics-Samples/blob/master/Samples/Desktop/D3D12AdvancedShaderDelivery/readme.md
7. **Advanced Shader Delivery: D3D Shader Cache Registration (D3DSCR) API** — Microsoft DirectX-Specs，文件未標示個人作者。 https://github.com/microsoft/DirectX-Specs/blob/master/d3d/ShaderCacheRegistrationAPI.md
8. **DirectX 12 Agility SDK Downloads** — Microsoft DirectX Developer Blog，官方頁未標示個人作者。 https://devblogs.microsoft.com/directx/directx12agility/
9. **CUDA GPU Compute Capability** — NVIDIA Developer，官方頁未標示個人作者。 https://developer.nvidia.com/cuda/gpus
10. **2.3. Writing SIMT Kernels** — NVIDIA CUDA Programming Guide，章節 2.3.4.2 Shared Memory Access Patterns。 https://docs.nvidia.com/cuda/cuda-programming-guide/02-basics/writing-cuda-kernels.html
11. **Writing mathematical expressions** — GitHub Docs，官方頁未標示個人作者。 https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/writing-mathematical-expressions

本報告只記錄本次實際完成與查核事項；沒有宣稱已經 build、執行 D3D12 或取得 RTX 4060 benchmark。
