# Native D3D11 專案工作狀態

更新日期：2026-12-21
工作分支：`native-d3d11-dev`
最新 source／test slice：`30da2430dd4cd13add43d3522ff3080d01df6ae4`
最新人工 build／runtime evidence commit：`6811b79a5b350f01276ba32e4b478be78e10eb26`
文件職責：本文件是唯一 current-state 摘要；完整日期化歷史與每輪 impact review 見 [WORK_LOG.md](WORK_LOG.md)。

## 目前狀態

- 使用者回報目前最新 Debug／Release 的畫面與互動功能均正常。這是使用者提供的實機功能回報；現有記錄沒有逐材質 pixel diff 或原始 reference images，因此不等同完整 HTML rendering equivalence、D3D11 debug-layer hazard audit 或材料校準。
- 最新人工 `tests/compile.log`（commit `6811b79a`，早於本輪新增 test）：Debug math／profile／geometry／skirt suite **3,265,482 assertions PASS**；stocking-to-skirt serial／parallel trajectory **113 fixed steps matched**；jobs regression、deterministic wool test 通過（512×512 RGBA8、26,165 raised-fibre pixels、green-channel [72,229]）。Debug／Release 各編譯 19 個 SM5.0 entrypoints；兩組 package／PE audit 均通過。Release 按 policy 不建置／執行獨立 math／jobs／wool regression executables。
- 最新人工 `tests/debug.log`：D3D11 Feature Level 11_1、3 background workers plus caller；shutdown summary **287 frames、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors**。
- GPU timing scopes：`renderer.scene_draw_gpu` 平均 **28.4037 ms（n=283）**；`renderer.yarn_shadow_gpu` 平均 **0.7648 ms（n=78）**。前者包含 back-buffer clear／scene draws，但排除 yarn-shadow 與 Present；後者只計 dirty caster redraw。兩者均不是完整 frame time／FPS；CPU scopes 有巢狀關係，不可直接相加。
- 本輪新增 `tests/math_test.c::silk_test_body_swing_html_reference`：30 個 deterministic 1/90 s steps，包含 held pull、release、re-grab 與 released stale target；於 steps 5／10／16／21／30 比對五組靜態 offset／velocity／tension checkpoints（absolute tolerance 1e-12）。該測試已註冊至 Debug math suite，但**尚未包含在現有 compile.log，也尚未於目標 UCRT64 執行**。來源與範圍見 `IMPLEMENT_DETAIL.md` §4.9 及 `SILK_REF.md` §14.16。
- 最新人工 log 的 resize-owner regression 已執行，包含在 **3,265,482 assertions PASS** 中；它驗證 Win32-independent pointer-state gate，不是實際 `WM_SIZE`／`SetCapture`／`ReleaseCapture` message replay。
- Stage 2 geometry／CPU baseline、Stage 3A／3B 主要 source integration 與 Stage 4 fixed-step／skirt integration 已有大量實作及 regression；但不可標示整個移植驗收完成。Stage 5 correctness baseline freeze 仍進行中。

## 尚未完成的 acceptance

1. **Win32 input integration：**真實 LMB／RMB／wheel message routing、mouse capture acquisition/loss、focus loss、cancel mode、deactivation、non-client move／size、`WM_SIZE`／client-screen coordinate replay，以及 gesture-owner cleanup 的目標 Windows 驗收。
2. **HTML numerical reference：**本輪只新增 no-pinch pull-swing recurrence 的靜態數值 checkpoints；完整 fixed-step golden trajectory／tolerances，以及逐步比較 stocking pose、strain、normals、collider、contact、skirt state 仍未完成。
3. **Stage 3A renderer acceptance：**D3D11 debug-layer resource-hazard audit、逐材質 pixel/reference comparison、目標黑色 120D hosiery 樣本校準、clean-machine acceptance。
4. **性能採納門檻：**沒有 Release runtime timing 或同軌跡 Debug／Release A/B；現有 Debug trace 不足以批准侵略性 solver／shader optimization。白色 diagnostic background 依 WORK_PROMPT 保持不變。

## 本次工作與驗證界線

本輪只修改 `tests/math_test.c`，新增並註冊 `silk_test_body_swing_html_reference`；同步更新 `docs/IMPLEMENT_DETAIL.md` §4.9、`docs/SILK_REF.md` §14.16、`docs/WORK_LOG.md` 與本文件／`docs/LAST_WORK_REPORT.md`。已核對 `silk.html` 的 no-pinch `physics(dt)` 公式、`src/body_pose.c::silk_body_swing_step`、`Makefile` 的 test source／target，以及 Debug／Release build policy。沒有修改 runtime source、camera／picker、stocking／skirt solver、renderer／GPU resources、Win32 handlers、HLSL／CSO、ABI、Makefile、build script 或人工 logs。未使用 `native-d3d11-foundation` source。

本工作環境為 Linux，沒有 MSYS2 UCRT64、MinGW-w64 GCC、Windows SDK／D3D11 runtime；因此本輪未執行 `scripts/build.sh debug`、`scripts/build.sh release` 或更新後的 `math_test.exe`。獨立 C 算術核對確認五組 hard-coded checkpoints 與該 recurrence 的計算一致，但不是 repository build／production test 的替代。人工 logs 僅代表其記錄的上一個 source revision；不可用來宣稱新 fixture 已通過。
