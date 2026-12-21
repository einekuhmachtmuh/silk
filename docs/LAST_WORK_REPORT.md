# Latest Work Report — 2026-12-21

## 本輪結論

已把可在現有架構中可靠自動化的 Stage 3B Win32 integration replay 及 D3D11 Debug Layer／InfoQueue audit 接入 Debug 路徑與文件。Stage 5 的完整 HTML fixed-step golden states **無法在缺少獨立 HTML reference dataset 時誠實地完成**；沒有產生假 fixture，也沒有把 native serial／parallel equality 當成 HTML equivalence。

## Source／test 變更

- Branch：native-d3d11-dev。
- Debug Win32 entrypoint：src/app.h，commit e63f431414f5cce0a3fe3a47e9592799f5ad1dbf。
- Win32 integration replay：src/win32_app.c，final source commit b693a7cf18a54e5ceedd626427f1d71481e44055；test executable runner tests/win32_input_test.c，commit 304a60f93582de499f11200366b9de347402b8ae。
- Makefile commit 4b84c89cd7fd6b312a16d5c9a00bb7a400e84e62 adds build/win32_input_test.exe to make test. scripts/build.sh debug already runs make test, so Debug automatically builds/runs it. Release does not build/run this test executable.
- Win32 test reuses production silk_win32_window_proc with an isolated temporary HWND and zero-initialized SilkApp; no scene or renderer is initialized. It checks left/right owner exclusivity and independent release, capture acquisition, captured moves beyond client bounds, wheel screen/client coordinate mapping and outside-client rejection, ReleaseCapture-generated WM_CAPTURECHANGED, SetFocus-generated WM_KILLFOCUS, WM_CANCELMODE cleanup, WM_ACTIVATEAPP(FALSE) handler cleanup, SetWindowPos-generated WM_SIZE cancellation, and idle capture preservation.
- To honor SetCapture's foreground-window restriction, the harness temporarily shows and activates its test window. It hides/destroys the HWND and attempts to restore the previous foreground window at cleanup. A Windows foreground-policy denial is a test failure, not a skipped assertion.
- Input button/move/wheel messages and WM_CANCELMODE／WM_ACTIVATEAPP(FALSE) are injected using SendMessage. Capture loss, focus loss and resize are also caused by the corresponding real OS APIs (ReleaseCapture, SetFocus to child EDIT, SetWindowPos). This does not emulate physical mouse hardware nor a cross-process Alt+Tab. A real deactivation/Alt+Tab smoke remains pending.
- D3D11 Debug Layer integration: src/renderer.h commit d1de8b05333ca218463cab2fbef85985c28cd500; src/renderer.c final audit commit cb751a23e3b21451248c71c9567b9c8f5f10f753; main shutdown result propagation src/main.c commit 718c94d57bace1ee47be380534c8457a67dd19ac.
- Under SILK_DEBUG, D3D11CreateDevice adds D3D11_CREATE_DEVICE_DEBUG; the renderer queries ID3D11InfoQueue. silk_renderer_destroy scans queued messages after renderer resources have been released and counts warning/error/corruption plus queue-overflow/discard counts. Warning-or-higher or discarded messages fail the audit and cause nonzero exit code 6 unless an earlier failure has precedence. Release keeps the original BGRA-only device flag and has no InfoQueue member/helper/runtime call.
- If the SDKLayers runtime is missing, Debug renderer initialization fails explicitly with DXGI_ERROR_SDK_COMPONENT_MISSING guidance. There is no fallback device that would silently skip the audit.

## 文件變更

- docs/IMPLEMENT_DETAIL.md commit 35b15dbc66ada56216fc41475f78ffb4e36572ad：新增 §10.2，記錄 Debug test runner、OS-generated vs injected messages、D3D11 InfoQueue audit、runtime execution boundary 與 HTML oracle limitation。
- docs/IMPLEMENT_PLAN.md commit 2b91d0a5c0b4d72f9f65f9aaa01b385624dd1d98：更新 Stage 3A／3B／5 acceptance gate，不將 source-integrated 誤標為 target PASS。
- docs/WORK_LOG.md commit cee993244fd8c07ab2eb3a535d0a4ea04785ae78：新增 §47，記錄 source commits、遞迴影響與驗證界線。
- 本文件與 docs/WORK_STATUS.md 同步更新。
- 沒有修改 WORK_PROMPT.txt、silk.html、SILK_REF.md、HLSL／CSO、貼圖、白色 diagnostic background 或 tests/compile.log／tests/debug.log。

## Stage 5 HTML golden data 尚未完成的原因

目前已有局部 no-pinch pull-swing HTML recurrence checkpoints、mixed display/fixed-step clock regression，以及 113-step native serial／parallel trajectory。前兩者只驗證特定 recurrence／clock composition；serial／parallel 只確認兩條 native execution paths 相互一致。它們都不能獨立證明 native stocking／collision／contact／skirt state 與 HTML 來源逐步等價。

完整 Stage 5 尚需從獨立 HTML reference execution 凍結相同初始 state、1/90 s step、drag/release／wind inputs，並逐 substep 匯出 stocking node positions／velocities、collision corrections、rise/seam copies、contact field、skirt solver state 與適用的 derived data，再定義各欄位 tolerance。沒有這些 reference values，不能以目前 native output 建立自我驗證的 oracle。

## Recursive impact review

- Win32 生產 WndProc 的既有 mapping、camera yaw/pitch、zoom range／anchor、camera-space pan、picker、stocking patch／release solver、scene geometry、renderer draw sequence 均未更動；只新增 SILK_DEBUG 下的 test entrypoint 與 test harness。
- silk_renderer_destroy 的 return-type change 已追查 current C sources/tests：WinMain shutdown consumes audit result；renderer 自己的 initialization-failure cleanup 呼叫保留原有 early-failure behavior；未發現其他外部 caller。Debug InfoQueue field/header/helper 均由 SILK_DEBUG guard，Release 只回傳 cleanup success。
- InfoQueue 是透過 QueryInterface 取得的獨立 COM reference；renderer-owned resources 在 context ClearState 後釋放，audit 完成才釋放 InfoQueue，最後釋放 context/device。未改變其他 D3D resource ownership。
- Makefile 新增獨立 Win32 test binary，使用 app/win32/renderer-pick/camera/stocking/geometry/scene/jobs 等 production translation units；該 target 僅列在 make test，不加入 Release app/package。
- Stage 5 沒有改動既有數值 regression，也沒有建造不可信的 golden fixtures。
- 未使用 native-d3d11-foundation 的程式碼。

## 驗證界線

- 本環境只有 Linux GCC；已確認沒有 x86_64-w64-mingw32-gcc、Windows SDK windows.h 或 D3D11 runtime。因此**沒有執行任何本輪新增的 Windows 編譯、Debug build、Win32 test executable、Debug Layer device creation 或 InfoQueue runtime audit**。這些均為 source-integrated／target execution pending，不是 PASS。
- tests/compile.log 與 tests/debug.log 保持未修改。當前人工基線 compile.log 仍記錄先前 3,265,538 assertions、113-step serial／parallel、jobs／wool、19 shader entrypoints、package／PE audit PASS；debug.log 仍記錄先前 185 frames、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors。這些舊 log 不涵蓋本輪新增 source。
- D3D11 Debug Layer 需要對應 SDKLayers runtime。Microsoft 文件指出 D3D11_CREATE_DEVICE_DEBUG 若缺少 SDKLayers 元件會使 device creation 失敗；Debug Layer 會增加執行成本，因此這個 audit 只應在 Debug 進行，不可用作效能量測。
- 沒有索取或新增截圖：Win32 event/state 及 InfoQueue 是 API／state 診斷，Stage 5 是數值 oracle，均不需視覺截圖。材質 pixel/reference、120D 實物校準及真實視覺 acceptance 仍按 §10.1 另行處理。
