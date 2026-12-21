# Native D3D11 專案工作狀態

更新日期：2026-12-21
工作分支：`native-d3d11-dev`
最新 source／test slice：`08acf210f938ab36452391a91723a8204085ce6a`
最新人工 build／runtime evidence commit：`08d084331297c0150270d39adac51f0ba1f75183`
文件職責：本文件是唯一 current-state 摘要；完整日期化歷史與每輪 impact review 見 [WORK_LOG.md](WORK_LOG.md)。

## 目前狀態

- 使用者回報最新 Debug／Release 的視覺功能正常。此為實機 visual smoke report；目前沒有原始 PNG／pixel diff，因此不等同逐材質 reference equivalence、D3D11 debug-layer audit 或完整 HTML rendering equivalence。
- 最新人工 `tests/compile.log`：Debug math/profile/geometry/skirt regression **3,265,455 assertions PASS**；113-step serial／parallel stocking-to-skirt trajectory matched；jobs regression 與 deterministic wool test 通過（512×512 RGBA8、26,165 raised-fibre pixels、green-channel [72,229]）。Debug／Release 各編譯 19 個 SM5.0 runtime entrypoints；兩組 package／PE audit 均通過。Release 按 policy 不建置／執行獨立 math／jobs／wool regression executables。
- 最新人工 `tests/debug.log`：D3D11 Feature Level 11_1、three background workers plus caller；shutdown summary **266 frames、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors**。
- GPU timing scopes：`renderer.scene_draw_gpu` 平均 **26.0313 ms（n=262）**；`renderer.yarn_shadow_gpu` 平均 **0.7777 ms（n=140）**。前者包含 back-buffer clear／scene draws，但排除 yarn-shadow 與 Present；後者只計 dirty caster redraw。兩者均不是完整 frame time／FPS；CPU scopes 有巢狀關係，不可直接相加。
- 最新 Debug regression 已覆蓋 `silk_camera_rotate_by_pointer_delta`／`silk_test_camera_input_trajectory`：六種 viewport widths、340-pixel orbit-width lower clamp、NaN／Infinity／zero-width rejection、quaternion 與 camera-basis invariants。該 API-level regression 不取代 Win32 message／capture／focus／resize／screen-to-client replay。
- 本輪 source 已讓 `WM_SIZE` 只在 `silk_pointer_state_has_active_owner` 偵測到 active pointer owner／held drag 時，才於排程 renderer resize 前呼叫 `silk_win32_cancel_pointer_interaction`；idle resize 不呼叫 `ReleaseCapture`。Active stocking drag 釋放後保留 patch settling。`silk_test_pointer_state_resize_cancellation` 已加入 Debug math suite source，但尚未出現在人工 compile.log。
- Stage 2 的 geometry／CPU baseline、Stage 3A／3B 的主要 source integration 與 Stage 4 fixed-step／skirt integration 已有大量實作及 regression；但仍不得標示整個移植驗收完成。Stage 5 correctness baseline freeze 仍進行中。

## 尚未完成的 acceptance

1. **Win32 input integration：**resize source path 已有 active-owner gate 與 shared gesture cleanup；仍待真實 LMB／RMB／wheel message routing、mouse capture acquisition/loss、focus loss、cancel mode、deactivation、non-client move／size、WM_SIZE／client/screen coordinate replay，以及 gesture owner cleanup 的目標 Windows 驗收。
2. **HTML numerical reference：**完整 fixed-step golden values／tolerances；逐步比較 pose、strain、normals、collider、contact、skirt state，而不只比較 serial／parallel digest。
3. **Stage 3A renderer acceptance：**D3D11 debug-layer resource-hazard audit、逐材質 pixel/reference comparison、目標黑色 120D hosiery 樣本校準、clean-machine acceptance。
4. **性能採納門檻：**沒有 Release runtime timing 或同軌跡 Debug／Release A/B；現有 Debug trace 不足以批准侵略性 solver／shader optimization。白色 diagnostic background 依 WORK_PROMPT 保持不變。

## 本次工作與驗證界線

本輪修改 `src/win32_app.c`、`src/pointer_state.h`、`tests/math_test.c`，並同步 `docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、`docs/WORK_LOG.md`、`docs/WORK_STATUS.md`、`docs/LAST_WORK_REPORT.md`。`WM_SIZE` 現在只在 active-owner predicate 成立時取消 pointer interaction，再更新 minimized／pending viewport state；idle resize 不觸碰 capture。Pure state regression 覆蓋 idle／held fallback 與 ROTATE／STOCKING_DRAG／PAN cancellation。沒有修改 camera math、picker、solver、renderer／GPU resources、HLSL／CSO、Makefile、build script、人工 logs 或 ABI。新 source/test 尚未在目標環境 build／run；真實 Win32 message/capture replay 仍待驗收。
