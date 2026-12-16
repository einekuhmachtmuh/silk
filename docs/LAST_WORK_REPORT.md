# LAST_WORK_REPORT

工作日期：2026-12-16（Asia/Taipei）
Repository／branch：einekuhmachtmuh/silk／native-d3d12-rtx4060-dev

## 1. 工作目標

依本次要求，把以下規則納入專案規格並落地：實機測試（尤其效能）使用 `bash scripts/build.sh debug` 建置；從 Windows CMD 啟動 Debug Console executable，保存 stdout／stderr；主程式計時點使用與 Debug build 掛勾的 C macros；並修改 CI，分別驗證 Release 與 Debug。

## 2. 工作前閱讀與 HTML 核對

工作前讀取上一版 `docs/LAST_WORK_REPORT.md`，並檢查 `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/TEMP_WORK_STATUS.txt`、`docs/SILK_REF.md`、`docs/NAMING_CONVENTIONS.md`、`docs/GITHUB_MARKDOWN_LATEX_RULES.txt`，及 `scripts/build.sh`、`Makefile`、workflow、main／renderer source。

重新核對 canonical `silk.html`：blob SHA `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`，與過去完整讀取的版本一致（43,937 lines、1,935,711 characters）。本次檢視 application-owned frame loop／animation 資料流。HTML fixed-step 因果關係仍是 dressHull clear、stocking physics、skirt drape step、drape flush，再更新 pose／world state、strain／normals／shadow 並 render。

新增計時只包住 Win32／renderer host call，不改 HTML 資料流，也沒有改變 D3D12 queue submission、fence、Present 或 GPU workload；沒有修改 `silk.html`。

## 3. 新增測試規則與文件修改

`docs/IMPLEMENT_PLAN.md` 已更新固定規格、Phase 0 CI Gate、Phase 7 profiling 與驗收矩陣。

`docs/IMPLEMENT_DETAIL.md` 已更新 §18.5 benchmark protocol、§19 QPC 官方技術來源、§20.1 source inventory、§20.3 runtime next step、§20.4 UCRT64 CI，並新增 §20.7 Debug Console／實機測試契約。

規則重點：

1. 所有實機測試使用 instrumented Debug Console build，從 Windows CMD 啟動並保存 stdout／stderr。
2. Debug 保留 `-O3`，增加 `-g`、`-DSILK_DEBUG=1` 及 Windows CUI subsystem。
3. 主程式 timing sites 使用 `src/debug.h` 的 `SILK_DEBUG_*` macros；Release 巨集展開為 no-op。
4. `SILK_DEBUG` compile-time instrumentation 與 `SILK_D3D12_DEBUG=1` runtime validation-layer 開關獨立；Debug build 不自動啟用 D3D12 Debug Layer。
5. CI 只驗證 build／link／static package，不冒稱為 CMD、RTX 4060 runtime 或 GPU performance test。

## 4. Source／build／CI 實作

### 4.1 Build entry 與 Makefile

`scripts/build.sh` 現在支援 `release`、`debug`、`verify release`、`verify debug`。Makefile 兩組態都使用 `-O3`；Release 使用 `-mwindows`，Debug 使用 `-g -DSILK_DEBUG=1 -mconsole`。新增 PE subsystem check，要求 Release 是 Windows GUI、Debug 是 Windows CUI。`src/debug.c` 已加入 source list。

### 4.2 QPC instrumentation

新增 `src/debug.h` 與 `src/debug.c`，主程式計時點透過 `SILK_DEBUG_TIMER_BEGIN`、`SILK_DEBUG_TIMER_ELAPSED_MS`、`SILK_DEBUG_RECORD_FRAME` macros 控制。

Debug 啟動輸出 adapter、Feature Level 12_2、Shader Model 6.5、client resolution、renderer initialization wall-time。每 frame 收集 frame-loop 與 renderer draw host wall-time；120 warm-up frames 後，每 600 samples 輸出 min／p50／p95／p99／mean／max，程序結束時亦輸出未滿完整 window 的 samples。

Release macros 全部展開為 no-op，QPC implementation 由 `#ifdef SILK_DEBUG` 包住。Release 不執行 QPC、sample collection、sorting 或 console logging。

### 4.3 Windows UCRT64 CI

` .github/workflows/windows-ucrt.yml `
分別建置、驗證與上傳 Release GUI artifact 及 Debug Console artifact。除 C compilation／linking 外，還檢查 GUI／CUI PE subsystem、imported DLL 與 package 的 executable／sibling asset folders。

## 5. Timing data 的解釋限制

本次指標刻意命名為 host wall-time，而非 GPU time：

- `renderer_init_wall_ms`：renderer 初始化呼叫區間。
- `frame_loop_wall`：message pump 後 frame 工作區間，包含 resize（若有）與 renderer draw。
- `renderer_draw_wall`：`silk_renderer_draw` 呼叫區間，可能包含 fence wait、driver overhead、Present blocking。

QPC 記錄 CPU host-side elapsed interval，不是 CPU active cycles，也不是 GPU execution duration。現有 renderer 仍然只有 clear／Present，沒有 scene、simulation 或 D3D12 timestamp query heap。因此目前只建立 bootstrap host-path baseline，不能宣稱取得 shader/pass time 或真實場景效能。

Phase 2 建立 timestamp query heap 後，才可增加 GPU pass timings；query resolve／readback 應採 frame-context non-blocking 設計，避免每 frame 同步讀回改變 CPU／GPU overlap。

## 6. CI 實際結果

首次雙組態 run #793（ID `49734909475`）Release 成功；Debug 因 `src/debug.h` 缺少 `struct SilkRenderer;` forward declaration，在 `-Werror` 下失敗。已補上 forward declaration，source fix commit 為 `9c7ed84bf028702723dad2b50299d443eb4eebae`。

後續 Run #794：

- Workflow run ID：`49735205864`
- Source commit：`9c7ed84bf028702723dad2b50299d443eb4eebae`
- Job ID：`153210540326`
- Status／conclusion：completed／success
- URL：https://github.com/einekuhmachtmuh/silk/actions/runs/49735205864

所有步驟成功，包括 UCRT64 setup、shell syntax、Release／Debug compile、D3D12／DXGI link、GUI／CUI subsystem checks、DLL import checks、package layout 與兩個 artifact uploads。

| 組態 | Artifact ID | Size | SHA-256 |
|---|---:|---:|---|
| Release GUI | 16969886921 | 31,758 bytes | `bcdf2b11e8091be8200d2199d2e09ecc007e4772ae0f7a9f61cd8d296dad2420` |
| Debug Console | 16970820228 | 135,350 bytes | `f3a8194608d466a63eda49a6a55d64e3d1b3c8c2c92d649dc2fce63b53c614c9` |

CI log 確認 Debug 編譯包含 `-DSILK_DEBUG=1`、`-O3`、`-g`、`-mconsole`，且通過 Windows CUI subsystem；Release 通過 Windows GUI subsystem。兩者均未檢出 MinGW／MSYS2 runtime DLL imports。

## 7. 尚未執行／不能宣稱的事項

本環境沒有實際執行使用者 Windows CMD，也沒有 RTX 4060 實機可供測試。因此 Debug Console executable 離開 MSYS2 後實際啟動、實機 adapter／FL12_2／SM6.5、D3D12 runtime、視覺／數值正確性、GPU timestamps 與場景效能均未驗證。

目前 Debug metrics 只是已編譯進程式的 QPC host wall-time instrumentation；沒有實機執行所得的數字，故不填入虛構測量值。下一個硬體驗證應從 Windows CMD 啟動 Debug artifact，保存完整輸出，再依 Phase 1 function-oracle 規格往下做。

## 8. 已核實的 Microsoft 技術來源

以下官方頁面均已確認存在、標題及 API 說明相符。Microsoft Learn 頁面沒有列出個別作者，因此不虛構個人作者；以下是中文意譯，沒有將英文內容當作直接引文。

1. **Acquiring high-resolution time stamps**：說明 Windows native code 的主要高解析度 timestamp API 是 QPC，適合同一系統內 interval measurement；亦建議初始化時查詢 counter frequency 並快取。https://learn.microsoft.com/en-us/windows/win32/sysinfo/acquiring-high-resolution-time-stamps
2. **QueryPerformanceCounter function**：說明函式取得可供 interval measurement 使用的高解析度 counter value，並以 BOOL 回報成敗。https://learn.microsoft.com/en-us/windows/win32/api/profileapi/nf-profileapi-queryperformancecounter
3. **QueryPerformanceFrequency function**：說明 counter frequency 在系統啟動時固定、各 processor 一致，因此可在 application initialization 查詢並快取。https://learn.microsoft.com/en-us/windows/win32/api/profileapi/nf-profileapi-queryperformancefrequency

## 9. Repository links

- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d12-rtx4060-dev
- Plan：https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/docs/IMPLEMENT_PLAN.md
- Detail：https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/docs/IMPLEMENT_DETAIL.md
- Build entry：https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/scripts/build.sh
- CI run #794：https://github.com/einekuhmachtmuh/silk/actions/runs/49735205864
