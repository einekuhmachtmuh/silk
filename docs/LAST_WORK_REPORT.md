# 工作報告：Stage 1 原生平台骨架初次落地

日期：2026-12-17
目標分支：`native-d3d11-dev`

## 1. 工作基線與依據

- 先讀取指定的 [WORK_PROMPT.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)，再讀取本 branch 的 [IMPLEMENT_PLAN.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_PLAN.md)、[IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md)、[SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md)、[NAMING_CONVENTIONS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/NAMING_CONVENTIONS.md)、[GITHUB_MARKDOWN_LATEX_RULES.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/GITHUB_MARKDOWN_LATEX_RULES.txt) 及原有工作紀錄。
- 核對 branch tree 與 branch tip commit：本次開始前 tree 僅包含 `docs/` 與 `silk.html`；沒有 C source、build script、Makefile、tests、shader source 或 runtime assets。最新 LAST_WORK_REPORT 亦明確記載此前未新增程式碼。
- 對 foundation branch 僅檢視 `.clang-format`、Makefile、`scripts/build.sh`、`main.c`、`win32_app.c` 等作為工具鏈與平台 API 參考。沒有把 foundation native application／simulation／renderer source 大段照搬；尤其未移入其 skirt grabbing、舊右鍵行為或其他超出本 branch 固定範圍的控制。

## 2. 本次新增

### Build 與 packaging

- 新增 `.clang-format`，使用 Tab 縮排及 Allman braces。
- 新增 `scripts/build.sh`，只接受 `debug`、`release`、`clean` 三種模式；build 模式檢查 MSYS2 `UCRT64`、GCC target triple、`make` 與 `objdump`。
- 新增 Makefile，將目前 C translation units 靜態連結為 `silk_native.exe`；debug／release 共用相同 source graph，debug 以 `SILK_DEBUG` 啟用診斷。
- package 建立 exe 旁的單數 `shader/`、`textures/` 與 `tests/` 目錄。此階段尚無 shader CSO 或 texture files。PE audit 會列出 imports，並拒絕 MSYS2／MinGW runtime DLL 名稱；這是建置檢查規則，並非本次已實際執行的 audit 結果。

### Win32／D3D11.1 skeleton

- 新增 `SilkApp` 與基本 Win32 window、message pump、minimize／resize state、QPC frame clock。
- 新增 renderer device creation：只要求 `D3D_FEATURE_LEVEL_11_1`，不提供 FL 11_0 fallback；建立並取得 D3D11.1 device/context interfaces，檢查 threading capability 與 RGBA8 render-target format support。
- 新增 DXGI 1.2 flip-sequential swap chain、back-buffer RTV、frame-boundary resize、clear／Present 及 partial-initialization cleanup。
- 目前畫面只是一個深色 clear frame。沒有 scene mesh、HLSL、texture、camera、picking、input drag 或 simulation。

### Diagnostics

- Debug build 有 parent-console attach／console fallback、`tests/debug.log`、thread/timestamp log、QPC CPU scope aggregation 及一次性 shutdown summary。
- Win32／D3D failure helper 會輸出 operation、HRESULT／Win32 code 與可取得的 system message。Renderer operation failure 會查詢 device removed reason。
- GPU timestamp/disjoint ring 尚未建立；目前沒有 GPU passes 或可量測的 shader work。

## 3. 設計範圍與安全邊界

- 目前沒有碰觸 HLSL，也沒有選擇或實作 shader optimization，因此沒有以此切片取代或規避 WORK_PROMPT 的 HLSL 閱讀閘門。
- 沒有匯入 foundation branch 的 C/HLSL solver、renderer shader、geometry 或材質實作。
- Resize 僅由 WindowProc 設定 pending dimensions，實際釋放／重建 back-buffer view 在 frame loop 的安全邊界執行。
- Immediate context 只由主／renderer thread 操作；查到的 threading caps 只記錄，不推論為已啟用 deferred contexts 或 worker GPU command submission。
- `shader/` 與 `textures/` 目前只建立 package 目錄；runtime path check 只確認目錄存在，不宣稱 CSO、texture inventory、WIC decode 或完整資產 manifest 已完成。

## 4. 驗證結果與明確限制

本次工具執行環境為 Linux host，確認只有 host GCC／Clang／make，沒有 `x86_64-w64-mingw32-gcc)、MSYS2 UCRT64、Windows SDK/runtime 或可用 D3D11.1 device。因此：

- 未執行 `scripts/build.sh debug` 或 `scripts/build.sh release`。
- 未執行 MinGW compile/link、PE import audit、Windows runtime、FL 11_1 hardware check、WARP、resize、Present、device-removed 或 shutdown 測試。
- 未產生 executable、CSO、texture package 或 screenshot；沒有編譯／功能通過／視覺等價／效能改善的主張。
- 本次只能確認 repository 寫入動作及後續 GitHub 讀回的 source/document 內容；C／Win32/D3D11 compile correctness 仍待 UCRT64 環境實測。
- 寫入後的靜態複核另修正 D3D11 threading capability 的 `BOOL` 參數格式型別，將其明確轉為 `unsigned int` 以符合 `%u`；此為避免 `-Wformat -Werror` 編譯警告的 source-level correction，仍因缺少 UCRT compiler 而未實際編譯確認。

## 5. 文件紀錄

- 在 [WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md) append 本次範圍、修改清單及未測試項目。
- 完整覆寫本文件，避免沿用上一份只描述文件規格深化的過時摘要。
- Plan／Detail 保持為規格，不把本次 skeleton 描述成 Stage 1 已通過驗收。下一個切片應先在 UCRT64 驗證 build／import audit／window／FL 11_1／resize／cleanup，再進入 immutable math／scene foundation。
