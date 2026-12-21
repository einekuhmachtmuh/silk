# Native D3D11 專案工作狀態

更新日期：2026-12-21
工作分支：native-d3d11-dev
本輪 source/test integration：Win32 test runner／renderer D3D11 InfoQueue audit（source-integrated；target execution pending）
本輪最新 source/test integration commit：304a60f93582de499f11200366b9de347402b8ae
本輪 renderer InfoQueue audit source commit：cb751a23e3b21451248c71c9567b9c8f5f10f753
本輪 Makefile test integration commit：4b84c89cd7fd6b312a16d5c9a00bb7a400e84e62
本輪文件紀錄：IMPLEMENT_DETAIL §10.2、IMPLEMENT_PLAN Stage 3A／3B／5、WORK_LOG §47、LAST_WORK_REPORT
目前人工 build log blob：7c48c1d8afc9352021eeba152e2c444fc8a552cb
目前人工 runtime log blob：a7e52bca77ebfcd4bc598987119c3a5607e4fa8f
文件職責：本文件是唯一 current-state 摘要；完整日期化歷史與 recursive impact review 見 WORK_LOG.md，本輪詳細紀錄見 LAST_WORK_REPORT.md。

## 目前狀態

- 使用者先前回報 Debug／Release 畫面及互動功能正常；這是使用者提供的實機狀態，不代表本輪新增的 Win32 integration 或 D3D11 Debug Layer audit 已在目標機執行。
- 目前人工 tests/compile.log 記錄既有 Debug／Release build；Debug math／profile／geometry／skirt suite 3,265,538 assertions PASS、stocking-to-skirt serial／parallel trajectory 113 fixed steps matched、jobs regression 與 deterministic wool test PASS（512×512 RGBA8、26,165 raised-fibre pixels、green-channel [72,229]）。Debug 與 Release 各編譯 19 個 SM5.0 entrypoints；兩組 package／PE audit PASS；application 無 D3DCompiler runtime dependency，亦無 MSYS2／MinGW runtime DLL imports。Release 依政策不執行獨立 math／jobs／wool regression executables。
- Compile log 的 3,265,538 比先前摘要 3,265,482 多 56，恰等於先前 pull-swing checkpoint fixture 的 56 checks；log 沒有 source SHA，只記錄 log 明載結果，不推定精確 source commit。該 log 不涵蓋本輪新增的 Win32 test executable 或 renderer Debug Layer source。
- 目前人工 tests/debug.log 記錄 D3D11 Feature Level 11_1、3 background workers plus caller、185 frames、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors；GPU scene draw avg 28.1764 ms（n=181），yarn-shadow avg 0.7795 ms（n=80）。兩者均不是完整 frame time／FPS。該 log 早於本輪 D3D11 Debug Layer 整合，不含 InfoQueue audit 結果。
- 既有 no-pinch pull-swing HTML recurrence checkpoints、mixed display/fixed-step clock regression、reflex/body-transform regression，以及 113-step native serial/parallel test 均留在原有數值 regression。它們只代表各自測試範圍，不是完整 HTML stocking/contact/skirt golden trajectory。
- 本輪將 Win32 input integration executable 接入 Debug regression，並將 D3D11 Debug Layer／InfoQueue audit 接入 Debug renderer shutdown。它們目前均為 source-integrated，尚未在目標 Windows/UCRT64 執行。
- Stage 5 correctness baseline freeze 仍未完成；完整且獨立的 HTML reference dataset／per-step tolerances 尚不存在。材質 pixel/reference、120D hosiery physical calibration、clean-machine acceptance 與 performance acceptance 也未完成。

## 本輪 Debug 整合

1. **Win32 integration regression**
   - 新增 tests/win32_input_test.c 與 Debug-only silk_win32_run_input_integration_tests；Makefile 的 make test 會建置及執行 build/win32_input_test.exe，scripts/build.sh debug 已呼叫 make test。
   - 測試重用 production silk_win32_window_proc，但使用隔離的 temporary HWND／零初始化 SilkApp，不初始化 scene／renderer。
   - 覆蓋 press-scoped owner、left/right exclusion、capture acquire/release、captured move beyond client、wheel screen/client coordinate conversion、outside-client wheel rejection、ReleaseCapture→WM_CAPTURECHANGED、SetFocus(child)→WM_KILLFOCUS、WM_CANCELMODE、WM_ACTIVATEAPP(FALSE) handler cleanup、SetWindowPos→WM_SIZE active cancellation 與 idle capture preservation。
   - 為符合 SetCapture 的 foreground 限制，測試視窗會短暫顯示並取得 foreground；如果 Windows 拒絕 foreground activation，測試會明確失敗。測試後隱藏／銷毀 HWND。
   - Pointer/button/wheel messages、WM_CANCELMODE、WM_ACTIVATEAPP(FALSE) 是 SendMessage 注入；capture loss、focus loss、resize 分別由 ReleaseCapture、SetFocus、SetWindowPos API 產生 OS message。因此未宣稱實體 mouse hardware replay 或真正跨 process Alt+Tab；兩者仍須目標 Windows 的 manual OS smoke。

2. **D3D11 Debug Layer／InfoQueue audit**
   - SILK_DEBUG device 使用 D3D11_CREATE_DEVICE_DEBUG，並 QueryInterface 取得 ID3D11InfoQueue。
   - silk_renderer_destroy 在 context ClearState 與 renderer resource cleanup 後，讀取 InfoQueue stored messages，列印 corruption/error/warning 和 discarded-message count。任何 warning-or-higher 或 queue discarded messages 均令 audit fail；WinMain 會傳回非零 exit code 6（保留既有更早錯誤碼）。
   - Debug SDKLayers runtime 缺失時不 fallback 成無 Debug Layer device；記錄 DXGI_ERROR_SDK_COMPONENT_MISSING 提示並讓 renderer initialization 失敗。
   - 此 audit 不是 make test 的獨立單元測試；必須啟動 Debug application，讓 renderer/material/shadow/resize 路徑實際執行，然後正常關閉才會彙總整個 device lifetime 的 InfoQueue。
   - Release 不新增 Debug Layer flag、InfoQueue ownership 或 runtime audit。

## 尚未完成的 acceptance

1. **本輪 Win32 test：**source-integrated；尚未在目標 Windows/UCRT64 build/run。真正跨 process Alt+Tab／WM_ACTIVATEAPP(FALSE) OS transition 與實際 mouse hardware input 未自動化。
2. **D3D11 Debug Layer audit：**source-integrated；尚未在目標 Windows/GPU 啟動 Debug device、執行 renderer passes 並讀取實際 InfoQueue 結果。必須確認 Windows 上有對應 SDKLayers runtime。
3. **Stage 5 HTML numerical reference：**完整 fixed-step HTML golden trajectories／tolerances 尚未建立；目前 recurrence／clock 局部 oracle與 serial/parallel 等價不可替代完整 HTML state oracle。
4. **Renderer visual acceptance：**逐材質 pixel/reference、透明排序／shadow／120D hosiery visual comparison；必要時才按 IMPLEMENT_DETAIL §10.1 取得實機截圖。
5. **Hosiery calibration／deployment：**120D 實物校準及 clean-machine acceptance。
6. **Performance acceptance：**尚無 Release end-to-end A/B baseline；現有 Debug timing scopes 不代表完整 frame time/FPS，也不能批准侵略性最佳化。白色 diagnostic background 依 WORK_PROMPT 保持。

## Recursive impact 與驗證界線

- Win32 production gesture mapping、camera yaw/pitch／wheel／pan、picker、stocking patch/solver/release settling、geometry、scene 與 renderer draw logic 未修改。新增 input replay 為 SILK_DEBUG-only，直接呼叫 production WndProc on a private temporary HWND。
- silk_renderer_destroy 的 return-type change 已掃描 current C source/test call sites：WinMain shutdown consumes result；renderer 自身 initialization-failure cleanup 保留既有 failure path；未發現其他外部 caller。Debug-only InfoQueue members/includes/helper 以 SILK_DEBUG guard；Release 保持 BGRA-only device flag，無額外 runtime audit。
- InfoQueue 是透過 QueryInterface 取得的 COM reference；renderer resources 在 context ClearState 後釋放，audit 完成後釋放 InfoQueue，再釋放 context/device。
- Makefile 新增的 Win32 test executable 僅列於 make test，不加入 Release application/package；Debug build script 自動呼叫 test，Release regression policy 不變。
- 未修改 silk.html、SILK_REF.md、body-pose、stocking/skirt solver、HLSL/CSO、textures、白色 diagnostic background、tests/compile.log 或 tests/debug.log。未使用 native-d3d11-foundation source。
- 本環境只有 Linux GCC，沒有 x86_64-w64-mingw32-gcc、Windows SDK windows.h 或 D3D11 runtime。因此未執行本輪 Windows Debug/Release build、Win32 test executable 或 D3D11 Debug Layer runtime audit。所有新項目不得標示 PASS。
- 舊人工 logs 保持原樣且可信於其記載範圍，但不是本輪新增 source 的驗證。請勿將舊 log 的 assertions／shader／package／runtime 數字當作新測試 PASS。

