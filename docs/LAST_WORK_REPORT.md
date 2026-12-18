# LAST WORK REPORT — 2026-12-18

## 工作範圍

已將 `native-d3d11-dev` 的 build-time shader compilation 從外部 FXC 改為新增的 `tests/shader_checker.c` 呼叫 `D3DCompile`，並同步更新 Makefile、唯一 build script、工作提示、逐函式規格、階段驗收、命名、source index 與 D3D11 optimization guide。

## 開工基線與來源

- Branch：`native-d3d11-dev`；開工 HEAD：`f63d6a3311312e141ad00fa5fc33f696b686e04e`。
- 按 WORK_PROMPT 規定依序讀取 `WORK_PROMPT.txt`、`LAST_WORK_REPORT.md`、`WORK_STATUS.md`、`tests/debug.log`、`tests/compile.log`；再讀取 IMPLEMENT_DETAIL §7.5.1–§7.5.2、Plan Stage 1／3A、SILK_REF §12.2、NAMING_CONVENTIONS、D3D_11_1_OPT_GUIDE，以及 Makefile／scripts/build.sh／renderer／solid HLSL。
- 確認當前 branch tree 沒有 `tools/` 或 `tools/shadercheck.c`。SILK_REF 歷史段落提及的 `tools/shadercheck.c`／13-shader workflow 不代表本 branch 既有 source；依本次明確要求，新工具放在 `tests/shader_checker.c`。
- 開工人工 `tests/compile.log` 記錄 **2,644,053 assertions PASS**、`make clean test`、Debug／Release app build、package、PE import audit 與 clean；Debug app 為 `-O0`，Debug test 為 `-O2`，Release app／test 為 `-O3`。`tests/debug.log` 記錄 D3D11 Feature Level 11_1、205 frames、正常 shutdown；`renderer.clear_present` 平均 16.0570 ms 是舊版局部 CPU scope，不是 GPU time／完整 frame time／FPS。這些是本輪前的人工紀錄，沒有把它們誤當本輪 checker 驗證。

## 編譯 API 與 flags 決策

- Microsoft Learn `D3DCompile function (d3dcompiler.h)` 說明 D3DCompile 接受 source byte pointer／size、source name、include handler、entrypoint、target profile、兩組 flags，輸出 `ID3DBlob`；本工具依此傳入 source bytes、absolute source name、`D3D_COMPILE_STANDARD_FILE_INCLUDE`、entrypoint、target 和 flags。
- Microsoft Learn `D3DCOMPILE Constants` 將 `D3DCOMPILE_OPTIMIZATION_LEVEL3` 定義為最高 HLSL compile optimization level。檢查本 branch WORK_PROMPT／Plan／Detail／optimization guide，沒有相衝突的 HLSL compile-level 規定，因此採用 `D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3`，`Flags2=0`。Debug／Release C application optimization 不改變 HLSL flags。
- Microsoft Learn `ID3D10Blob interface (d3dcommon.h)` 說明 `ID3DBlob` 是 `ID3D10Blob` 的 typedef；MinGW-w64 `d3dcommon.h` 的 C `COBJMACROS` wrappers 名稱是 `ID3D10Blob_GetBufferPointer`、`ID3D10Blob_GetBufferSize`、`ID3D10Blob_Release`。Checker 已按該 C wrapper spelling 修正。

## 實作

### 1. `tests/shader_checker.c`

- 新增 build-time C command-line tool，介面為 `<source.hlsl> <entrypoint> <vs_5_0|ps_5_0|cs_5_0> <output.cso>`。
- 使用 Win32 APIs 解析 source/output absolute paths，讀取 HLSL source bytes，呼叫 `D3DCompile`；include handler 為 `D3D_COMPILE_STANDARD_FILE_INCLUDE`，`pSourceName` 傳 absolute source path，便於標準相對 include 解析。
- 只接受 SM5.0 VS／PS／CS target；目前 Makefile 生成 `solid_vs.cso` 與 `solid_ps.cso`。
- Compiler diagnostics blob 輸出 stderr；D3DCompile failure、空 bytecode、source read、CSO write／replace failure 均有錯誤訊息。CSO 先寫同目錄 `.tmp`、FlushFileBuffers，再 `MoveFileExA` replace，避免 compile/write failure 直接截斷既有 output。
- `shader_checker.exe` 只在 `build/`；checker 連結 `-ld3dcompiler`，build/test host 需具備 `d3dcompiler_47.dll`；正式 app 不連結 D3DCompiler，runtime 仍只載入 CSO，不執行 D3DCompile。

### 2. Makefile／build entry

- 移除 `FXC` 變數與外部 FXC recipe，新增 `build/shader_checker.exe` target。
- `solid_vs.cso`／`solid_ps.cso` recipes 改由 checker 呼叫 `D3DCompile`，傳入 source、entrypoint、target profile、output。
- `make test` 現在除執行 CPU geometry/math regression 外，也會依賴 `SHADER_OUTPUTS`，因而建置 checker 並編譯 shader。`all/package` 也使用同一組 outputs；`package` 只複製 app 與 CSO。
- `scripts/build.sh` 移除 FXC executable discovery／`FXC` override，debug／release 都使用同一 HLSL O3 flags。
- `verify` 除既有 MSYS2／MinGW runtime audit，另檢查 checker PE 有 D3DCompiler import、正式 app 沒有 `d3dcompiler*.dll` import，且 `dist/` 沒有 `shader_checker.exe`。

### 3. 文件同步

- `WORK_PROMPT.txt` 平台建置區新增唯一 shader compile rule：C checker／D3DCompile／O3、禁止外部 FXC、checker 不包進 dist、正式 app 不連 D3DCompiler。
- `IMPLEMENT_DETAIL.md` §7.5.1 加入 checker CLI、source/include handling、flags、diagnostics、safe CSO replacement、test/build graph 及 ABI audit boundary；§7.5.2 更新目前 diagnostic shader 的編譯路徑。
- `IMPLEMENT_PLAN.md` Stage 3A 的驗收由 FXC 改為 D3DCompile checker／CSO generation，並明列 checker/app import separation 與 package exclusion。
- `SILK_REF.md` §12.2 更新 diagnostic shader/checker index；`NAMING_CONVENTIONS.md` 新增 `tests/shader_checker.c` module prefix；`D3D_11_1_OPT_GUIDE` 補入 O3 compile-level 的證據邊界及 Microsoft Learn source links。

## 主要 source commits

- `a4ee4839703624973347d60eb360aa6579e2ca98`：新增 C checker，Makefile／build.sh 改為 D3DCompile build path。
- `e82bc37702e348d9c3f0c8170c8846e6142143e9`：同步規則、Detail、Plan、SILK_REF、命名與 optimization guide。
- `4252afd7e4c2599bd49b68aacaf7c4433663306a`：只在成功建立 temp file 後才清理該 temp file。
- `496777b52d37751c69c2f9cc74bf5a282bd18705`：明確列出 build/test host 的 D3DCompiler DLL 需求並整理 guide source numbering。
- `1c82ffc4782564279df8318b44365381df9e2448`：改善 source／output handle cleanup。
- `64e3c51edfcd6baf7ae9877b3b59215c67706bd0`：保護 COBJMACROS include definition。
- `d5544dd7289c160630d13c7229bbada3196c52a7`：使用 `ID3D10Blob_*` C wrapper 以配合 `ID3DBlob` typedef。
- `05a382a715c0049df27fddbf5941800253aa5a3e`：擴充 PE audit，驗證 checker／app 的 D3DCompiler dependency boundary 及 package exclusion。

## 遞迴影響檢查

已檢查 Makefile `test`／`all`／`package`／`verify`／`clean` dependencies、shader prerequisites、checker one-time build、C linker library、app linker flags、build.sh debug/release、source include path、CSO temporary write/replace/cleanup、PE import isolation 及 package content。Runtime `renderer.c` 的 CSO loading 不需改動，仍只載入 `shader/*.cso`；HLSL entrypoint、`solid.hlsl`、CPU geometry、skirt solver、runtime app linkage、人工 logs 和 screenshots 未修改。

`D3DReflect`／manifest ABI reflection audit 尚未實作；checker 目前只完成 compile、diagnostics 與 non-empty CSO gate。不能把它宣稱為完整 shader ABI validation。

## 驗證限制

- 已完成 GitHub branch source/document read-back、Makefile dependency／linker separation／PE audit recipe 靜態檢查、checker API／flags／profile／blob wrapper／error path 靜態檢查。
- 此執行環境沒有 MSYS2 UCRT64 MinGW compiler、MinGW D3DCompiler headers/import library 或 Windows `d3dcompiler_47.dll`，因此**沒有執行** `make test`、`scripts/build.sh debug/release`、D3DCompile、CSO generation、package、PE import audit 或 Windows runtime。
- 舊的 2,644,053 assertion PASS 與 Debug／Release build/package log 是開工前的人工結果；它們沒有涵蓋新 checker。沒有更新 `tests/compile.log`／`tests/debug.log`，也沒有宣稱本輪編譯成功。

## 下一步

在目標 MSYS2 UCRT64 環境執行 `scripts/build.sh debug`、`scripts/build.sh release`，確認 CPU assertions、`-ld3dcompiler` link、checker 實際 import、兩個 CSO 的 D3DCompile generation、正式 app 無 D3DCompiler import、package 不含 checker、PE import audit 與 clean；通過後再由使用者更新人工測試 logs。