# Native D3D11 — 本輪工作報告

日期：2026-12-20
分支：native-d3d11-dev
起始 target-log HEAD：d491075ce340c22290da3aece741e539a0d0a9c4
本輪 source slice commits：b591d1e、b48fab0、24254c2、46eef78、89a5c1e、a9bcd8e、cb1cc49

## 工作狀態

使用者回報最新 Debug／Release 的所有畫面功能正常。最新已提交的 target logs 在本輪 source 修改之前；因此本報告只把它們視為上一個 verified snapshot，不延伸成新 source 的 build／runtime PASS。

該 snapshot 的 `tests/compile.log` 記錄：
- Debug math/profile/geometry/skirt tests：**3,259,510 assertions PASS**。
- 113 fixed-step serial／parallel stocking-to-skirt trajectory matched；jobs regression、deterministic wool test 通過。
- Debug／Release 各編譯 19 個 SM5.0 entrypoints，並完成 package／PE audit。Release 依政策不建置／執行 regression executables。
- 這次 assertion count 已包含前一輪 camera API trajectory fixture；不包含本輪新增 pointer-state fixture。

該 snapshot 的 `tests/debug.log` 記錄 D3D11 Feature Level 11_1、材質與資源初始化、普通／rise patch drag、release settling、immediate re-grab、skirt-region consumed、background orbit 及正常 shutdown。Summary 為 **502 frames、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors**。GPU scopes：scene draw 28.8406 ms（n=498），yarn-shadow redraw 0.7662 ms（n=281）；均非完整 frame time／FPS。

## 本輪實作

### 共用 pointer-owner state machine

新增 `src/pointer_state.h`，將 pointer ownership 純狀態轉移抽出為 header-only C，避免測試複製另一套模擬規則。包含：
- LMB owner：NONE／CONSUMED／STOCKING_DRAG／CAMERA_ORBIT。
- Camera gesture：NONE／ROTATE／PAN。
- Mouse-move dispatch：NONE／CONSUMED／STOCKING_DRAG／CAMERA_GESTURE。
- Admission、left／right begin、orbit／stocking promotion、move classification、owner-specific end 及 cancellation helpers。

### Win32 integration

`src/win32_app.c` 現在在 LMB／RMB admission、背景／其他區域 orbit promotion、成功 hosiery drag promotion、mouse-move dispatch、left/right button-up 與 cancellation path 使用相同的 helper。原本的 Win32 side effects 和業務邏輯留在 WndProc／其 helper：`SetCapture`／`ReleaseCapture`、focus／cursor、nearest-hit picker、patch setup／solver release、client-coordinate conversion、resize gate、camera rotate／pan／zoom 都沒有搬進 portable module。

重要 owner invariants 由共用邏輯維持：
- 一次 LMB 從 CONSUMED 開始，按下期間不因游標移動而重新 hit-test。
- 只有成功的 background／other hit 才轉 CAMERA_ORBIT；只有成功建立 stocking drag 才轉 STOCKING_DRAG。
- 不匹配的 LMB-up 不會終止仍作用中的 RMB PAN。
- RMB-up 只終止 PAN，不會取消 LMB orbit。
- Capture/focus/cancel cleanup 最終重置兩個 state fields；stocking patch 的 release settling 仍由原有 solver owner 管理。

### Regression and build dependencies

`tests/math_test.c` 新增並註冊 `silk_test_pointer_state_transitions`，覆蓋 null input、blocked gate、CONSUMED latch、orbit／stocking drag／PAN transition、held/not-held move dispatch、independent button-up、right-up during orbit 及 cancellation。Makefile 的 `TEST_HEADERS` 加入 `src/pointer_state.h`，確保 header 修改會使 regression target rebuild。

## 影響檢查

- `src/app.h` 只將 enum definition 移至 `pointer_state.h`；`SilkApp` 欄位順序與內容未變。
- `src/win32_app.c` 保留原本 hit classification、capture／focus／cursor、mouse coordinate、viewport、drag solver、camera math 與 cleanup side effects；狀態決策改由 shared helper 提供。
- `src/camera.c`、`src/renderer_pick.c`、stocking／skirt／body solver、renderer／D3D resources、HLSL／CSO 均未修改。
- 沒有改動 `silk.html` 行為基準、manual test logs 或 diagnostic clear；沒有複製 `native-d3d11-foundation` source。
- 文件更新 `IMPLEMENT_DETAIL.md` §6.6、`IMPLEMENT_PLAN.md` Stage 2／3B／5 與最新 target log snapshot、`WORK_STATUS.md` current state，以及本報告。

## 已執行的有限驗證

以 GCC 14.2 對 portable pointer-state helper 建立獨立 C harness，採用 C11、pedantic、`-Wall -Wextra -Werror -Wstrict-prototypes` 編譯；包含主要 owner transition、LMB/RMB release isolation 與 cancel scenario，執行結果 PASS。

這不是整個 `tests/math_test.c` 的建置或執行，也不是 UCRT64／Windows regression。此次新增的 `silk_test_pointer_state_transitions` 尚未在目標機編譯或執行。現有 target logs 早於本輪 source commits，不能當成本輪新 source 的驗收。

## 尚待目標環境完成

1. `scripts/build.sh debug`：確認新 pointer-state regression、camera trajectory fixture、113-step solver trajectory 與其餘 regression。
2. `scripts/build.sh release`：重新完成 shader、package、PE audit。
3. Windows runtime：真實 `SetCapture`／capture loss、focus loss、`WM_SIZE`、client-coordinate conversion、LMB／RMB interleaving、wheel gating。
4. Stage 5：HTML numerical golden values／tolerance、完整 Win32 input replay、pose／strain／normal 每步比較、hardware／driver／scene metadata。
5. Stage 3A／4：D3D11 debug-layer audit、per-material pixel comparison、transparent overlap／no-tear acceptance、120D sample calibration。沒有 Release runtime timing／A-B 時不宣稱效能改善或擴張 optimization。

## 執行環境限制

目前環境沒有 MSYS2 UCRT64／MinGW-w64 Windows toolchain、Windows SDK、D3D11 runtime 或 D3DCompile。已完成的內容是 GitHub source changes、portable helper harness、source review 及文件更新；無法在此誠實宣稱本輪原生 Debug／Release build 或 GPU runtime PASS。
