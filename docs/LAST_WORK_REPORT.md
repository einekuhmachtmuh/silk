# 工作報告：Debug 輸出重導向與 Win32 shutdown 修正

日期：2026-12-17
目標分支：`native-d3d11-dev`

## 1. 工作基線與依據

- 先閱讀本分支 `docs/WORK_PROMPT.txt`，再核對 `LAST_WORK_REPORT.md`、`WORK_STATUS.md`、`IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`、`SILK_REF.md`、`NAMING_CONVENTIONS.md`、`GITHUB_MARKDOWN_LATEX_RULES.txt` 與 `HOSIERY_DENIER_AND_RENDERING.md`。
- 確認目前已落地 Stage 1 的 Win32／D3D11.1 skeleton；目前仍只有深色 clear frame，尚無 scene／geometry／HLSL／texture／simulation。Plan 的下一個階段是 static scene／CPU geometry，但 Stage 1 的 UCRT build、PE import 與 Windows runtime 驗收仍是進入下一階段前的必要閘門。
- 此次只修改 Debug output 與 Win32 lifecycle，未修改 `silk.html`、HLSL 或 shader optimization；因此未進入 `D3D_11_1_OPT_GUIDE` 所規定的 shader optimization 工作。

## 2. 問題核對

### 2.1 stderr 無法流向命令列指定的檔案

原 `silk_debug_initialize()` 在 attach console 後無條件執行 `freopen("CONOUT$", "w", stderr)`，會把 CRT `stderr` 改接至 console。除此之外，Microsoft 的 `GetStdHandle` 文件指出，`AttachConsole` 在未使用特定 `STARTF_USESTDHANDLES` 啟動條件時可能替換 process standard handles。因此，只在 attach 之後避免 `freopen` 並不足夠；修正後必須在 attach 前辨識 disk／pipe redirect，並完全跳過 console attach／alloc，才能最大程度保留命令列 `>> ...\\debug.log 2>&1` 的目的地。

此外，`silk_win32_set_executable_directory()` 將 current directory 切到 executable 所在資料夾；原本的相對路徑 `tests/debug.log` 因此是 exe sibling 下的 `tests/debug.log`，不是使用者 shell redirect 指定的 repository root 檔案。兩個目的地應明確區分。

### 2.2 視窗關閉與資源生命週期

原 `WM_CLOSE` 在 WindowProc 內立即呼叫 `DestroyWindow`，而 D3D renderer／swap chain 則在主迴圈退出後才釋放。這讓 HWND 先於依附它的 swap chain 被銷毀，違反本專案應採用的反向資源生命週期。這是可由 source 確認的 cleanup ordering 問題，但在缺少 Windows runtime 的情況下，不能宣稱它已被證明是使用者所見程序不退出的唯一原因。

修正後，`WM_CLOSE` 僅提出 shutdown request：清除 `app->running` 並 `PostQuitMessage(0)`，不在 WindowProc 內 DestroyWindow。主流程離開 frame loop 後先釋放 renderer／swap chain，再 DestroyWindow。若最後 DestroyWindow 失敗，會保留錯誤記錄並回傳非零 exit code。

### 2.3 最小化等待

原 minimized path 使用 `WaitMessage()`。Microsoft 文件說明它不會因先前 queue inspection 已標記為 old 的未處理訊息而返回；`MWMO_INPUTAVAILABLE` 可令 `MsgWaitForMultipleObjectsEx` 在 queue 仍有 input 時返回，即使該 input 已被檢視但尚未移除。這是必要的等待語意修正，但不能單憑原始碼斷定它就是使用者環境中程序未退出的唯一原因。

## 3. 本次程式修改

### Debug output

- `src/debug.c` 新增 CRT descriptor／OS handle 檢查，在 `AttachConsole` 前辨識 `FILE_TYPE_DISK`／`FILE_TYPE_PIPE`；存在外部 redirect 時跳過 `AttachConsole`／`AllocConsole`，否則才附加或建立 console。
- 以 `GetFileType` 判斷外部重導向；僅將 `FILE_TYPE_DISK`／`FILE_TYPE_PIPE` 視為明確的外部目的地。
- 當 `stderr` 已重導向時，保留原 handle、略過 console attach 與 exe sibling fallback log file，讓呼叫端命令列所指定的檔案成為 diagnostics destination。未重導向時才 attach／建立 console，並開啟 exe sibling `tests/debug.log`。
- 將 session-ended marker 改為無論使用 fallback file 或 external stderr 都輸出。

### Window／main loop

- `WM_CLOSE` 只設定 `app->running = 0` 並 PostQuitMessage；HWND 保留至統一 shutdown。
- `WM_DESTROY` 記錄視窗銷毀並再次清除 running／送出 WM_QUIT；message pump 在 running 為 false 時停止繼續 dispatch。
- 主流程在 `silk_renderer_destroy()` 完成後才 `DestroyWindow()`，使 swap chain／renderer 先於 HWND 釋放。
- minimized wait 改用 `MsgWaitForMultipleObjectsEx(0, NULL, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE)`，wait failure 會記錄並進入 shutdown；wake 後仍重設 QPC。
- 加入 close、destroy、main-loop exit、renderer cleanup 的階段 log，以便若程序仍未退出，可判斷最後停在何處。
- 若 shutdown 的 `DestroyWindow` 失敗，會記錄 Win32 error，並在原 exit code 為 0 時回傳非零碼。

## 4. 文件同步

- 更新 `docs/IMPLEMENT_PLAN.md` §11 與 Stage 1 acceptance：明定保留 inherited stderr redirect、fallback log 條件、renderer-before-HWND teardown 與 close 測試。
- 更新 `docs/IMPLEMENT_DETAIL.md` §§1.1、1.3、2.1、2.3、8、8.2.2：明定 close request、反向資源生命週期、log destination 判定、minimized wait 與 startup 呼叫順序。
- 在 Detail 加入 Microsoft Learn 的 `_get_osfhandle`、`GetFileType`、`GetStdHandle`、`STARTUPINFO`、`MsgWaitForMultipleObjectsEx`、`WaitMessage` 官方 API 文件連結。
- append `docs/WORK_STATUS.md`，並完整覆寫本報告；保留既有章節架構，沒有複製整段 Plan／Detail 規格。

## 5. 驗證結果與限制

已完成：
- GitHub branch source/document updates 成功。
- 透過 GitHub fetch 讀回修改後的 C 與 Markdown 檔案，確認關鍵修改和文件契約已存在。
- 比對修改前後 branch：本次修正涉及 `src/debug.c`、`src/win32_app.c`、`src/main.c`、`docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/WORK_STATUS.md` 與本報告。
- Microsoft Learn 文件核對 `GetFileType` 的 disk／pipe 類型，以及 `MWMO_INPUTAVAILABLE` 與 `WaitMessage` 的 queue semantics。

未完成、不可宣稱通過：
- 執行環境是 Linux，沒有 MSYS2 UCRT64、`x86_64-w64-mingw32-gcc`、Windows SDK/runtime、Wine 或 D3D11.1 device。
- 未執行 `scripts/build.sh debug`、compile/link、PE import audit、實際命令列 redirect、視窗 close/minimize、D3D cleanup 或 shutdown runtime test。
- repository 對此次 push 沒有可用的 GitHub Actions workflow run。
- 因此尚未確認使用者本機 `E:\coding\D3D\silk\tests\debug.log` 實際收到內容，也未確認本機程序確實退出。此次是 source-level 修正與靜態讀回，不是 Windows runtime 驗收。

## 6. 恢復後的專案狀態

- 目前仍停留在 **Stage 1：Build／platform skeleton**。這次改善了 log routing、close request 與 shutdown resource ordering，但未通過該階段的 compile、PE、D3D11.1 與 Windows runtime acceptance。
- 依 `IMPLEMENT_PLAN.md`，下一階段是 immutable math／profile／asset foundations；然而在 Windows UCRT64 build、PE imports、FL 11_1、window resize／close／cleanup 實測前，不應跳過 Stage 1 gate 開始宣稱 Stage 2 已完成。
- 下一個可驗收切片：在使用者的 MSYS2 UCRT64 環境執行 debug build 與 PE audit，使用命令列指定的 stderr redirect 啟動，確認 close 後 process exit，並確認同一個指定檔案包含 close／renderer cleanup begin／renderer cleanup complete／summary／session-ended 記錄；再依最後一筆階段 log 判斷是否仍停在 renderer 或 HWND cleanup。
