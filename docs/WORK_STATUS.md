# Native D3D11 專案工作狀態

更新日期：2026-12-21
工作分支：`native-d3d11-dev`
最新 source／test slice：`233dfb2dbfb1d5655553bb774b0b48b2158453e8`
最新人工 build／runtime evidence commit：`08d084331297c0150270d39adac51f0ba1f75183`
文件職責：本文件是唯一 current-state 摘要；完整日期化歷史與每輪 impact review 見 [WORK_LOG.md](WORK_LOG.md)。

## 目前狀態

- 使用者回報最新 Debug／Release 的視覺功能正常。此為實機 visual smoke report；目前沒有原始 PNG／pixel diff，因此不等同逐材質 reference equivalence、D3D11 debug-layer audit 或完整 HTML rendering equivalence。
- 最新人工 `tests/compile.log`：Debug math/profile/geometry/skirt regression **3,265,455 assertions PASS**；113-step serial／parallel stocking-to-skirt trajectory matched；jobs regression 與 deterministic wool test 通過（512×512 RGBA8、26,165 raised-fibre pixels、green-channel [72,229]）。Debug／Release 各編譯 19 個 SM5.0 runtime entrypoints；兩組 package／PE audit 均通過。Release 按 policy 不建置／執行獨立 math／jobs／wool regression executables。
- 最新人工 `tests/debug.log`：D3D11 Feature Level 11_1、three background workers plus caller；shutdown summary **508 frames、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors**。
- GPU timing scopes：`renderer.scene_draw_gpu` 平均 **26.2681 ms（n=504）**；`renderer.yarn_shadow_gpu` 平均 **0.7684 ms（n=113）**。前者包含 back-buffer clear／scene draws，但排除 yarn-shadow 與 Present；後者只計 dirty caster redraw。兩者均不是完整 frame time／FPS；CPU scopes 有巢狀關係，不可直接相加。
- 最新 Debug regression 已覆蓋 `silk_camera_rotate_by_pointer_delta`／`silk_test_camera_input_trajectory`：六種 viewport widths、340-pixel orbit-width lower clamp、NaN／Infinity／zero-width rejection、quaternion 與 camera-basis invariants。該 API-level regression 不取代 Win32 message／capture／focus／resize／screen-to-client replay。
- Stage 2 的 geometry／CPU baseline、Stage 3A／3B 的主要 source integration 與 Stage 4 fixed-step／skirt integration 已有大量實作及 regression；但仍不得標示整個移植驗收完成。Stage 5 correctness baseline freeze 仍進行中。

## 尚未完成的 acceptance

1. **Win32 input integration：**真實 LMB／RMB／wheel message routing、mouse capture acquisition/loss、focus loss、cancel mode、deactivation、resize、client/screen coordinate replay，以及 gesture owner cleanup。
2. **HTML numerical reference：**完整 fixed-step golden values／tolerances；逐步比較 pose、strain、normals、collider、contact、skirt state，而不只比較 serial／parallel digest。
3. **Stage 3A renderer acceptance：**D3D11 debug-layer resource-hazard audit、逐材質 pixel/reference comparison、目標黑色 120D hosiery 樣本校準、clean-machine acceptance。
4. **性能採納門檻：**沒有 Release runtime timing 或同軌跡 Debug／Release A/B；現有 Debug trace 不足以批准侵略性 solver／shader optimization。白色 diagnostic background 依 WORK_PROMPT 保持不變。

## 本次工作與驗證界線

本輪只重整 docs：把日期化工作紀錄集中到 `WORK_LOG.md`，將 Plan、Detail、SILK_REF、WORK_STATUS 的文件職責分開。未修改 C／HLSL／CSO、Makefile、build script、人工測試 log、runtime behavior 或 ABI。沒有重新執行目標 UCRT64 Debug／Release build 或 Windows D3D11.1 runtime；本輪沒有需要由文件整理本身重新產生的實機測試結果。
