# LAST WORK REPORT

Date: 2026-12-15
Branch: native-d3d11-foundation

## 1. 任務與基準

將 native D3D11 專案的全部 shader 改為 build-time compilation，執行時只載入預編譯 bytecode；同步修正建置、部署及實作文件。

- 開始工作時 branch HEAD：`a1ca15cbd6c7cdd6133e6e92bc7cba204b4e0bd3`。
- 工作前讀取的本報告 blob：`64326486fa5a237c5859b84b7c3dcb23917ae6e8`；覆寫前再次完整讀取。
- 本次 source commit：`a638d5ed1d7a484473e074a93a5133cbc17ddef6`。
- 本次 `docs/IMPLEMENT_DETAIL.md` 更新 commit：`4659a47a045d551515b4348bb8a87768f307eeda`。
- 本報告覆寫前 branch HEAD：`4659a47a045d551515b4348bb8a87768f307eeda`。

## 2. 閱讀與分析

- 完整讀取 `silk.html`（43,937 lines；blob `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`），檢查 Three.js/WebGL renderer、material/shader 使用及其 runtime rendering pipeline。HTML 的 WebGL shader pipeline 不會產生可供 native D3D11 直接使用的 DXBC。
- 閱讀 `docs/LAST_WORK_REPORT.md`；覆寫前再次完整讀取。
- 閱讀 `docs/IMPLEMENT_DETAIL.md` shader、renderer initialization、Makefile/package、error handling 章節及 source index。
- 核對 `docs/NAMING_CONVENTIONS.md`、`docs/GITHUB_MARKDOWN_LATEX_RULES.txt`、`Makefile`、`scripts/build.sh`、Windows UCRT64 workflow。
- 遞迴核對 `tools/shadercheck.c` 的 11 個 shader cases、DXBC 輸出路徑、WARP regression/input-layout checks；`src/renderer.c` 的所有 shader object creation、input layout bytecode 使用、compute shader loading、錯誤清理；以及 Makefile staging、依賴與 package 複製路徑。
- 官方 build-time shader workflow 參考：Microsoft Learn, [Compiling Shaders](https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/dx-graphics-hlsl-part1)。

## 3. 技術判斷

- D3DCompiler 的輸出是 compiled shader bytecode（本專案輸出為 `.cso`/DXBC），不是跨 GPU 廠牌及架構可攜的最終硬體 ISA。
- D3D11 的 `ID3D11Device::Create*Shader` 接收 compiled bytecode。driver 仍可在建立 shader object 時依 GPU、driver version 將 DXBC 編譯／轉譯成硬體程式；D3D11 沒有標準可攜 API 讓應用程式擷取、部署及跨不同 adapter 重用 driver 私有的 machine-code cache。
- 因此採用官方支援的 build-time compilation：編譯一次 HLSL 並部署 DXBC，移除 runtime HLSL compilation；不把 driver 私有 cache 假稱為可攜 GPU machine code。
- runtime 仍使用 `D3DReadFileToBlob` 讀取檔案，並非 runtime compile；它仍連結 D3DCompiler library，但不執行 HLSL compilation。

## 4. 實際修改

1. `tools/shadercheck.c`
   - 保留原本 11 個 shader cases：solid 2、stocking 2、cloth compute 1、skirt 6。
   - 每個 case 以 `D3DCompileFromFile`、strictness 與 optimization level 3 編譯。
   - 新增通用 bytecode writer，依 entry point 輸出 `<entry>.cso`；檢查 bytecode size、路徑長度、CreateFile/WriteFile/CloseHandle 結果，失敗時刪除不完整輸出並回報 Win32 error。
   - 保留 cloth compute 的 WARP regression 與 skirt vertex input-layout validation；通過後才輸出對應 bytecode。
2. `src/renderer.c`
   - 移除 runtime `D3DCompileFromFile` helper。
   - 新增 `silk_renderer_load_shader_blob()`，以 `D3DReadFileToBlob` 載入預編譯 VS/PS bytecode。
   - 十個 VS/PS 及一個 CS 全改為讀取 `shader/<entry>.cso`，之後仍使用既有 `CreateVertexShader`、`CreatePixelShader`、`CreateComputeShader` 建立 D3D shader objects。
   - 保留原有 input layout、shader stage、constant buffer、資源 ABI 與 shader logic；載入失敗會記錄操作、檔名及 HRESULT，沿用 renderer init failure cleanup。
3. `Makefile`
   - 讓 `$(BUILD_DIR)/$(TARGET)` 明確依賴 `check-shaders`，直接建置 executable 時也先產生全部 bytecode。
   - package 僅複製 executable、`.cso` 與 textures，不再部署 HLSL source。
4. 沒有修改 HLSL、shader entry point、shader 數學、渲染狀態、geometry、physics、camera、UI 或 C/HLSL ABI。

## 5. 遞迴影響檢查

- 11 個 shader cases 與 runtime 的 11 個 bytecode 載入目標逐一對應；compute shader 檔名亦已由舊的 `cloth_cs.cso` 改為 `cloth_cs_main.cso`，與 entry-based writer 一致。
- Vertex shader bytecode 仍供 `CreateInputLayout` 使用；bytecode blob 在建立 shader object/input layout 後依原流程釋放。
- Makefile staging 仍將 repo 的 `shaders/` 複製到執行期單數 `shader/`；build tool 從自身 executable directory 定位 source folder，bytecode 也寫在該目錄；runtime working directory 仍由 Win32 app 設為 executable directory。
- package 只帶 `.cso`，故執行檔不再需要 HLSL source。編譯工具仍在 build 時讀取 staged HLSL。
- 沒有更動 renderer COM resource ownership、shader object lifetime、input-layout descriptor、GPU buffers、render pass 或 compute dispatch。

## 6. 文件更新

- `docs/IMPLEMENT_DETAIL.md`：更新 shader loader function、renderer initialization、Makefile/build/package、錯誤路徑及全部 11 個 entry point 的 build/runtime 流程；說明 DXBC 與 GPU-specific ISA 的界線，加入 Microsoft Learn build-time shader compilation 來源，並更新 source baseline。
- 未修改 `docs/SILK_REF.md`：本次沒有改變 `silk.html` 的功能契約或 reference execution semantics；變更屬於 native build/runtime shader delivery pipeline。
- `docs/LAST_WORK_REPORT.md`：本次完整覆寫，不 append 舊報告。

## 7. 驗證與限制

- GitHub Actions run `49572417322`：Allman/style check 通過，但 build 失敗。log 明確指出 shader writer 的 wide-character path separator 被寫成多字元 literal（`L'\\\\'`）；已修正為正確的 wide backslash literal，修正 source commit 為 `a638d5ed1d7a484473e074a93a5133cbc17ddef6`。不將這次失敗隱去。
- GitHub Actions run `49572638387`：針對修正後 source commit 執行；本報告撰寫時 style check 已 success，`Build and package` 仍為 `in_progress`，因此不能宣稱 UCRT64 build、shader validation、package 或 DLL import scan 已通過。
- 本環境沒有本機 MinGW UCRT toolchain，未在本機執行 Windows build。
- 尚未執行 D3D11 hardware runtime、GPU frame capture、實機 shader creation、GPU/CPU profiling 或 benchmark；不能宣稱 driver 第一次 shader creation 沒有 compilation stutter，也不能宣稱效能最大化。
- `D3DReadFileToBlob` 仍使用 D3DCompiler library 作為檔案讀取 API；本次只移除 runtime HLSL compilation，沒有移除 executable 對 D3DCompiler DLL 的連結依賴。
- DXBC 與 driver cache 的結論是 D3D11 公開 API／部署契約層面的判斷；沒有宣稱能讀取任何特定 GPU driver 的私有 cache。

## 8. 來源

- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- `silk.html` blob：`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`
- Source commit：https://github.com/einekuhmachtmuh/silk/commit/a638d5ed1d7a484473e074a93a5133cbc17ddef6
- `IMPLEMENT_DETAIL.md` commit：https://github.com/einekuhmachtmuh/silk/commit/4659a47a045d551515b4348bb8a87768f307eeda
- Earlier failed CI (corrected afterwards)：https://github.com/einekuhmachtmuh/silk/actions/runs/49572417322
- Corrected source CI：https://github.com/einekuhmachtmuh/silk/actions/runs/49572638387
- Microsoft Learn, Compiling Shaders：https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/dx-graphics-hlsl-part1
- `docs/IMPLEMENT_DETAIL.md`：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md
- `docs/LAST_WORK_REPORT.md`：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/LAST_WORK_REPORT.md
