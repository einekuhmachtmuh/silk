# LAST WORK REPORT

日期：2026-12-19
分支：`native-d3d11-dev`
本輪起始 HEAD：`a757c3e3bd4a2b4165a0d6e46b21199beff8cdf2`

## 1. 使用者回報與工作範圍

使用者提供 `./scripts/build.sh debug` 的輸出：`math_test.exe` 已編譯成功，但執行時在 `tests/math_test.c:342` 的 dynamic skirt blocker regression 失敗，`make test` 因而停止。另要求視窗失去焦點時，left／right mouse 都按 mouse-up 語意結束。

本輪重新閱讀 `docs/WORK_PROMPT.txt`、`docs/WORK_STATUS.md`、`docs/LAST_WORK_REPORT.md`、兩份舊測試 log、`docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、`docs/NAMING_CONVENTIONS.md`、Markdown／LaTeX 規則，並檢查 `silk.html` 的 pointer release／window blur 流程，以及最近 left-button owner 相關 commits。

使用者本輪另回報：Debug／Release 都能看見絲襪拉扯正確影響 skirt solver；絲襪拉起時仍有掉幀現象。這是使用者的實機觀察，沒有附 profiler 數據，本輪未將其視為量化效能結論。

## 2. math_test failure 根因與修正

失敗位於新增的 dynamic skirt nearest-hit fixture，不是 picker 的動態 mesh owner 選擇邏輯。

`silk_camera_initialize` 的 forward 為 `(0,0,-1)`，pointer ray origin 位於 camera focus 的正 Z 側並沿負 Z 前進。因此正 Z 較大的表面較靠近 camera。該測試卻把 stocking 設為 z=5、前方 skirt blocker 設為 z=4，然後期待裙身先命中；這與相機方向相反。測試隨後把 blocker 移到 z=6，反而讓 blocker 比 stocking 更近，故第二段期望也顛倒。

已修正 `tests/math_test.c`：
- 初始 stocking 設為 z=5，simulation-owned dynamic skirt blocker 設為 z=6；預期 nearest hit 是 `BLOCKED / SKIRT`。
- 再將 dynamic skirt blocker 移到 z=4；預期 nearest hit 是 `STOCKING / STOCKING_LEFT`。
- 兩階段分別增加 ray-distance 範圍檢查，預期距離約為 1 與 2，避免未來只檢查 disposition 而未檢查前後順序。

既有前面的 picker 測試已用同方向證明距離語意：camera ray 沿負 Z，z=6 blocker 位於 z=5 stocking 前方；移到 z=4 後應由 stocking 勝出。這次只修正 test fixture 與測試斷言，未更改 `src/renderer_pick.c` 的 nearest-hit 算法或動態裙身 mesh owner。

## 3. Mouse release／focus-loss 修正

`src/win32_app.c` 將一般左右鍵放開路徑拆成 owner-specific helpers：

- `WM_LBUTTONUP` 呼叫 left-button release helper，依 `CONSUMED`、`STOCKING_DRAG`、`CAMERA_ORBIT` 結束相應 owner。
- `WM_RBUTTONUP` 呼叫 right-button release helper，只結束 right-button PAN。
- 若 left owner 為 `NONE`，無對應 left gesture 可結束，handler 保持 no-op；因此額外的 `WM_LBUTTONUP` 不會解除仍由右鍵 PAN 擁有的 capture。
- `WM_KILLFOCUS`、`WM_ACTIVATEAPP(FALSE)`、`WM_CANCELMODE`、外部 capture change、close／destroy 與 shutdown 共用 cancellation cleanup。Cleanup 先執行 left release 與 right-PAN release，處理可能殘留的不一致狀態，最後才釋放共用 Win32 capture 一次。
- 若左鍵 owner 是 stocking drag，release 會令 drag 的 `held` 結束，但保留原 patch 供 solver release-settling；不清除仍由 solver 使用的 deformation state。
- Capture／focus cancellation 可能因 `ReleaseCapture` 再觸發 `WM_CAPTURECHANGED`，cleanup 先清除各 owner 狀態後才釋放 capture，因此重入時不會重複釋放 drag 或重啟 gesture。

曾在 source audit 發現 helper 宣告順序早於其呼叫的 `silk_win32_end_stocking_interaction`／`silk_win32_stocking_drag_is_held`，會在嚴格 C11 編譯下造成 implicit declaration 問題。已將 helpers 放到依賴函式定義之後；目前 source 的定義順序符合其呼叫關係。

未更動 press-scoped hit-test 契約：每次 `WM_LBUTTONDOWN` 只執行一次 picker；`WM_MOUSEMOVE` 不重做 hit-test，只更新已選 owner。左鍵 owner 活躍時，右鍵 pan 與 wheel zoom 仍受 gate。

## 4. 遞迴影響檢查

檢查範圍包括：

1. `WM_LBUTTONDOWN` 與四種 `SilkLeftButtonState`，確認 picker 仍只在 down 執行。
2. `WM_MOUSEMOVE`，確認沒有新增 picker call，也不會改變既有 gesture owner。
3. `WM_LBUTTONUP`／`WM_RBUTTONUP`，確認各自只終止自己的按鍵 owner，left NONE 不釋放 right PAN。
4. `WM_CAPTURECHANGED`、`WM_CANCELMODE`、`WM_KILLFOCUS`、`WM_ACTIVATEAPP(FALSE)`、`WM_CLOSE`、`WM_DESTROY` 及 main shutdown，確認皆經共同的雙 owner cancellation。
5. Stocking release 的 held flag、patch 保留與 solver settling；沒有在失焦時 destroy 仍被 solver 使用的 patch。
6. Static helper 的 C11 定義／呼叫順序。
7. Dynamic skirt test fixture 的 ray direction、Z ordering、disposition、surface 與 ray distance。
8. `IMPLEMENT_PLAN`、`IMPLEMENT_DETAIL`、`SILK_REF`、`WORK_STATUS` 的 input contract／驗收描述同步。

## 5. 本輪變更

Source commits：
- `05dbd29ff556da8dc7216fb8e7ced596bfd2c7c0`：新增左右鍵 owner-specific release transition 與 focus-loss 雙 release。
- `e8ca289f514c5ce53ba4702c49981c3ad937cba1`：調整 helper 定義順序，避免 C11 implicit declaration。
- `7361952045081f03306a915176db0aa0aa928565`：修正 dynamic skirt test Z ordering 並補 ray-distance assertions。

同步文件：
- `docs/IMPLEMENT_DETAIL.md`：更新 WndProc、picker input contract、focus-loss cleanup 與手動測試矩陣。
- `docs/IMPLEMENT_PLAN.md`：更新 left／right release 及 focus-loss 規格。
- `docs/SILK_REF.md`：更新 native input 索引與 press-scoped owner 記錄。
- `docs/WORK_STATUS.md`：記錄本輪根因、source commit、驗證狀態與恢復步驟。

`tests/compile.log` 與 `tests/debug.log` 沒有被修改。它們是先前 source snapshot 的人工驗證紀錄，不包含此次 test fixture 與 focus-loss 修正。

## 6. 驗證狀態與限制

**本輪沒有取得修正後的 build／test PASS。**

使用者提供的命令輸出證明修正前的 `math_test.exe` 已編譯並執行至失敗 assertion；它不能驗證修改後 source。此執行環境只有 Linux GCC，沒有 MinGW-w64 UCRT toolchain、Windows SDK headers 或 D3D11 runtime，因此無法在此重建 Windows `math_test.exe`、執行 `make test`、package／PE import audit，或實機驗證視窗失焦。

必要驗收：
1. 在目標 MSYS2 UCRT64 執行 `./scripts/build.sh debug`，確認 `math_test.exe`、`jobs_test.exe` 與完整 `make test` 通過。
2. 執行 `./scripts/build.sh release`，確認 Release build 與測試通過。
3. 實機分別在 left stocking drag、left camera orbit、CONSUMED click、right PAN 期間切換到其他視窗／讓 app 失焦；確認兩種按鍵狀態均終止、right PAN 不殘留、capture 釋放，且 stocking patch 進入 settling。
4. 驗證沒有 left owner 時收到 left-up 不會結束 right PAN；capture-loss 與 focus-loss 重複到達時 cleanup 仍安全。
5. 重新觀察絲襪拉起時的掉幀現象，記錄相同硬體、場景及 build 設定下的 CPU／GPU frame timing；目前沒有足夠數據判斷掉幀原因或改善幅度。

在上述驗收完成前，不得宣稱本輪 Debug／Release、test suite 或 focus-loss 實機測試通過。
