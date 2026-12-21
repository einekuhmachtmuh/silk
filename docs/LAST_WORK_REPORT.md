# Latest Work Report — 2026-12-21

## 基線與狀態核對

- 目標 branch：`native-d3d11-dev`。
- 最新人工 Debug／Release logs 仍記錄 Debug math suite **3,265,455 assertions PASS**、113-step stocking-to-skirt serial／parallel trajectory match、jobs／wool tests PASS；Debug／Release 各 19 個 SM5.0 entrypoints、package 與 PE import audit PASS。Release 按專案規則不執行獨立 regression executables。
- `tests/debug.log` 的實際 shutdown summary 是 **266 frames**、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors。GPU scopes：`renderer.scene_draw_gpu` 平均 26.0313 ms（n=262），`renderer.yarn_shadow_gpu` 平均 0.7777 ms（n=140）；均非完整 frame time／FPS。此處修正先前 current-state 文件的過時 frame count；未修改人工 logs。
- 使用者回報最近 Debug／Release 畫面功能正常。此視覺回報屬這輪 source 修改前的實機結果；本輪沒有新畫面或新實機驗收。

## 本輪實作

- `src/win32_app.c` commits `ffa9cdbe4ba4ad1b3573645da0996b54273f3eb2`、`51c88c24beb8506676fcdd1ac679ff564085a6ee`、`822acf4edf54b863d0470cdb683267c2f87bcbff`：`WM_SIZE` 只有在 active-owner predicate 判定有 Silk gesture／held drag 時才呼叫 shared cleanup；idle resize 不呼叫 `ReleaseCapture`，保護系統 non-client sizing loop。
- `src/pointer_state.h` commit `2f7b0d9f91064facb47188a4700780def4d43a74`：新增 Win32-independent `silk_pointer_state_has_active_owner` predicate。
- `tests/math_test.c` commits `d526d474b58a8de42eb9342c52a746e1fb050b8f`、`08acf210f938ab36452391a91723a8204085ce6a`：新增並註冊 `silk_test_pointer_state_resize_cancellation`，測試 idle／null／held fallback 與有效 ROTATE、STOCKING_DRAG、PAN owner 的判斷及取消。
- 同步修改 `IMPLEMENT_DETAIL.md`、`SILK_REF.md`、`WORK_LOG.md`、`WORK_STATUS.md`。`IMPLEMENT_PLAN.md` 原已明確規定 resize 必須清理 pointer owner，無需改寫規格。

## 遞迴影響檢查

- 有 active owner 時，resize 使用既有 cleanup：結束 left owner、right PAN 與 fallback held drag；held stocking drag 經 `silk_stocking_end_drag` 釋放 held flag，保留 patch 給既有 1/90 s release-settling solver，不 park／destroy。
- Cleanup 先整理 owner／held state 再 ReleaseCapture；由此觸發的 `WM_CAPTURECHANGED` 再次進入時不會重複結束 active drag。Idle WM_SIZE 不呼叫 cleanup，因此不釋放可能由系統 non-client move／size loop 使用的 capture。
- Microsoft Learn 已核對：`WM_ENTERSIZEMOVE` 在視窗進入 move／size modal loop 時送達；`WM_SIZE` 在尺寸改變後送達；`GetCapture` 讀取目前 thread 的 capture window；`ReleaseCapture` 釋放目前 thread 的 mouse capture。
- 沒有改變 camera quaternion／focus／zoom、orbit pixel mapping、wheel anchor、right-pan basis、picker／hit classification、patch topology、stocking／skirt solver、renderer、D3D resource ownership、HLSL／CSO、jobs scheduling 或 ABI。wheel up/down、zoom 1–8、view-plane anchor、zoom 後 pan、pointer outside client 的既有路徑未修改。
- 沒有使用 `native-d3d11-foundation` source；dev branch 現有 shared cleanup 已足以實現此修正。

## 驗證界線

- 新增 regression 已登錄 Debug `math_test`，但尚未執行。此執行環境只有 Linux GCC，沒有 MinGW UCRT／Windows SDK／D3D11 runtime；未執行 `scripts/build.sh debug`、`scripts/build.sh release`、新 math suite 或 Win32 runtime replay。
- 現有 `tests/compile.log`／`tests/debug.log` 是本輪 source/test 修改之前的最新人工紀錄，不能作為新 WM_SIZE path／新 regression 的通過證據。沒有修改兩份人工 logs。
- `silk_test_pointer_state_resize_cancellation` 是 Win32-independent state transition test；不會建立 HWND、不送出實際 `WM_SIZE`，也不測試 Windows `SetCapture`／`ReleaseCapture`、focus loss 或 screen/client coordinate conversion。因此 Stage 3B 真實 Win32 message/capture/resize replay 仍未完成。
- Stage 5 correctness baseline freeze 仍進行中；完整 HTML fixed-step golden values、debug-layer hazard audit、逐材質 pixel/reference comparison、120D calibration 與 clean-machine acceptance 仍待完成。
