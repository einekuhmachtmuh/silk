# LAST_WORK_REPORT

工作日期：2026-12-16
分支：native-d3d12-rtx4060-dev
本次工作：核對 silk.html 與 foundation reference；深化 DXIL／target-native shader delivery 與 shared memory banking；新增 display-math 單行規則。

## 1. 本次實際檢查的基準

本次開始前先讀取本文件及 docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、docs/GITHUB_MARKDOWN_LATEX_RULES.txt、docs/NAMING_CONVENTIONS.md，並檢查指定 branch 的 silk.html 與 build／source 路徑。

指定 branch 的 silk.html：Blob SHA 3d303ec2fd11c47990f9ad715b72a2d09ec246ec；43,937 行；1,935,711 字元。完整 HTML blob 已取得；本次掃描 app 自有 function index，並核對初始幾何、絲襪、rise stitch topology、dressHull、skirt drape、camera、Picking／pull、collider、reflex、strain、yarn shadow 與 animate 的關鍵程式區段。

Target branch 中下列路徑均回傳 404：scripts/build.sh、Makefile、src/renderer.c、src/renderer_draw.c、src/renderer.h、shaders/cloth_cs.hlsl、textures/skin_dermis.jpg。因此目前沒有可供本次修改／編譯的 D3D12 C／HLSL source tree。

## 2. Foundation reference 核對

另讀取 native-d3d11-foundation 的 scripts/build.sh、Makefile、.clang-format、src/renderer_draw.c、shaders/cloth_cs.hlsl 與 tools/shadercheck.c：

- scripts/build.sh 要求 MSYS2 UCRT64，檢查 GCC target 為 x86_64-w64-mingw32；release 執行 make clean package，verify 執行 make verify。
- Foundation Makefile 使用 GCC C11／O3／static package，把 executable、shader、textures 放進 package sibling folders；包含 tests 及 MSYS2 DLL import check。
- .clang-format 設定 Allman braces 與 Tab indentation；本次只改 Markdown／TXT，沒有變更原始碼格式。
- tools/shadercheck.c 使用 D3DCompileFromFile，targets 為 vs_5_0／ps_5_0／cs_5_0，輸出 .cso；這是 D3D11 Shader Model 5.0／DXBC，不是 D3D12 DXIL。

故規劃把 UCRT64 package／verify 有效流程與 build-time DXC／DXIL pipeline 分開，不將舊 .cso 改名冒充 DXIL。

## 3. silk.html 流程核對結果

初始建構依賴包括 textile／brushed wool、profile、body／leg、tights、rise stitches、briefs／saddle、dressHull、skirt solver／render mapping、yarn shadows 與 camera／input。

Display frame 將 dt clamp 至 0.055 秒，再用 1/90 秒 fixed-step accumulator。每個 substep 依序執行 dressHull.clear()、physics(step)、drape.step(step, grab, windTime, windStrength)；substeps 完成後執行 drape.flush()，再更新 body transform、contact skin、strain、cloth normals、joined stitch normals、time-varying light、yarn shadows，最後 render。

physics() 更新 stocking patch／collision，並把符合條件的實際移動節點交給 dressHull.deposit()；drape.step() 在同一個 fixed substep 讀取 contact field。deposit 對局部最多 5×5 cells 寫入 max(old,new)，不能用固定 5 個 drag segment samples 取代。

HTML capturePointer() 現況把右鍵或 Shift+左鍵指定為 orbit；專案要求卻明確指定右鍵沿 camera screen-right／screen-up 平移。新文件將其標為 project override。自由 yaw／pitch 也優先於 HTML 現有較窄 pitch clamp。

## 4. 文件修改

### 4.1 docs/IMPLEMENT_DETAIL.md

- 保留原內容並將所有 display-math block 轉為單一實體行 $$...$$。
- 新增第 17 節：DXIL、target-native machine code、PSO cache 與 ASD，涵蓋 build-time DXC、manifest／reflection／ABI validation、主程式載入、Pipeline Library／Cached PSO、SODB→IHV compiler→PSDB→registration 與 fallback。
- 明確區分 DXIL 與 NVIDIA SASS；本機 PSO cache 是 machine／driver-specific；ASD 是 optional deployment path。
- 新增第 18 節：RTX 4060 CC 8.9 的 NVIDIA 32-bank model、bank address、32×32 transpose conflict、33-word padding、vector／packed type caveats、wave／group barrier 與各主要 kernel 的 groupshared 取捨。
- 新增第 19 節技術來源網址。

### 4.2 docs/IMPLEMENT_PLAN.md

- 以修改前原始 blob SHA 0c48c3cc569f209cd2f2c1ec3fc3872eda5ba295 為基底重新建立，避免保留中間版本的替換錯誤。
- 原有 display-math block 全部轉為單行。
- 新增 5.1 DXIL／PSO cache、5.2 optional ASD、5.3 shared memory banking。
- 記錄右鍵 pan 是 project override，更新 Phase 2／Phase 7 acceptance gates，新增 D3D12 shader delivery、ASD registration、NVIDIA GPU capability／banking 官方來源。

### 4.3 docs/GITHUB_MARKDOWN_LATEX_RULES.txt

- 全檔重寫並保留 inline math、美元字元跳脫與 TEST10_CONTACT_ANALYSIS.md 的數學表示慣例。
- 強制每個 $$...$$ 的開啟符、公式內容與關閉符完整位於同一實體行；前後留空行；多步推導拆成多個單行公式。
- GitHub Docs Writing mathematical expressions 的 Cauchy–Schwarz 範例本身使用單行 $$...$$；本專案將該格式定為 repository style constraint。

## 5. 修改後查核與修復記錄

- 三份規劃／規則文件均已寫入並從指定 branch 回讀。
- 首次回讀發現 IMPLEMENT_PLAN.md 的字串替換污染了第二節一行，原因是 JavaScript String.replace replacement string 將 $` 當作 prefix substitution。
- 已找到第一次修改前的 commit parent，從精確原始 blob SHA 0c48c3cc569f209cd2f2c1ec3fc3872eda5ba295 重新取回原始 305 行文件，重做公式轉換、內容整合與來源清單；沒有在污染版本上作局部修補。
- 重建後確認文件標題只出現一次，原本章節與內容結構保留，DXIL／ASD／banking 章節存在。
- IMPLEMENT_DETAIL.md：所有含 $$ 的行恰有兩個 delimiter，無 standalone $$ 行，delimiter 數為偶數。
- IMPLEMENT_PLAN.md：所有含 $$ 的行恰有兩個 delimiter，無 standalone $$ 行，delimiter 數為偶數。
- GITHUB_MARKDOWN_LATEX_RULES.txt：單行 display-math 規則與官方來源存在。
- LAST_WORK_REPORT.md：本文件整份取代前次工作報告。
- 未修改 C／HLSL source，未修改 NAMING_CONVENTIONS.md。

## 6. 尚未完成

- 尚未將 src／shaders／textures／tests／tools／scripts/build.sh／Makefile 恢復至目標 branch。
- 尚未建立 D3D12 device／queue／descriptor／resource／barrier／PSO implementation。
- 尚未加入 DXC build rules、DXIL validation／reflection／ABI checks。
- 尚未在 RTX 4060 實機查詢 Feature Level 12_2、Wave Ops、driver／runtime 或 ASD compiler ABI support。
- 尚未執行 WARP、D3D12 debug layer／DRED、PIX／Nsight profiling、visual regression、per-substep numerical regression 或 RTX 4060 benchmark。
- 尚未實測任何 groupshared layout、Pipeline Library 或 ASD 的效能。

下一階段應先恢復 native-d3d11-foundation 的 C/HLSL/build/test baseline 至目標 branch，重現既有 regression；之後再移植 DXC／DXIL。ASD 與 groupshared 優化排在 correctness baseline 後。

## 7. 本次核實的技術來源

1. **D3D12_SHADER_BYTECODE structure** — Microsoft Learn。 https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ns-d3d12-d3d12_shader_bytecode
2. **ID3D12Device1::CreatePipelineLibrary method** — Microsoft Learn。 https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12device1-createpipelinelibrary
3. **ID3D12PipelineLibrary::Serialize method** — Microsoft Learn。 https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12pipelinelibrary-serialize
4. **D3D12_CACHED_PIPELINE_STATE structure** — Microsoft Learn。 https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ns-d3d12-d3d12_cached_pipeline_state
5. **D3D12 Advanced Shader Delivery - State Object Database** — Microsoft DirectX-Specs。 https://microsoft.github.io/DirectX-Specs/d3d/StateObjectDatabase.html
6. **Prepare your game for Advanced Shader Delivery (ASD)** — Microsoft DirectX-Graphics-Samples。 https://github.com/microsoft/DirectX-Graphics-Samples/blob/master/Samples/Desktop/D3D12AdvancedShaderDelivery/readme.md
7. **Advanced Shader Delivery: D3D Shader Cache Registration (D3DSCR) API** — Microsoft DirectX-Specs。 https://github.com/microsoft/DirectX-Specs/blob/master/d3d/ShaderCacheRegistrationAPI.md
8. **DirectX 12 Agility SDK Downloads** — Microsoft DirectX Developer Blog。 https://devblogs.microsoft.com/directx/directx12agility/
9. **CUDA GPU Compute Capability** — NVIDIA Developer。 https://developer.nvidia.com/cuda/gpus
10. **2.3. Writing SIMT Kernels** — NVIDIA CUDA Programming Guide。 https://docs.nvidia.com/cuda/cuda-programming-guide/02-basics/writing-cuda-kernels.html
11. **Writing mathematical expressions** — GitHub Docs。 https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/writing-mathematical-expressions

本報告沒有宣稱已 build、執行 D3D12 或取得 RTX 4060 benchmark。
