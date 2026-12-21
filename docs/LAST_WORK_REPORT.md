# Latest Work Report — 2026-12-21

## 最新狀態基線

- Branch：`native-d3d11-dev`；本輪新增 source/test commit：`30da2430dd4cd13add43d3522ff3080d01df6ae4`。
- 使用者回報目前最新 Debug／Release 畫面與互動功能均正常。這是使用者提供的實機功能狀態；本輪沒有重新執行 Windows runtime 或產生新的畫面證據。
- 最新人工 `tests/compile.log`／`tests/debug.log` 來自 commit `6811b79a5b350f01276ba32e4b478be78e10eb26`，早於本輪 test-only source change。Compile log：Debug math／profile／geometry／skirt **3,265,482 assertions PASS**、113-step stocking-to-skirt serial／parallel trajectory match、jobs／wool tests PASS、19 個 SM5.0 entrypoints、Debug／Release package／PE audit PASS。Release 按 policy 不執行獨立 math／jobs／wool tests。
- 最新 debug runtime summary：**287 frames**、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors。GPU `renderer.scene_draw_gpu` 平均 **28.4037 ms（n=283）**；`renderer.yarn_shadow_gpu` 平均 **0.7648 ms（n=78）**。前者含 back-buffer clear／scene draws，不含 yarn-shadow／Present；後者只量 dirty caster redraw。兩者不是完整 frame time／FPS。先前文件所記 266 frames、26.0313 ms／0.7777 ms 已由最新人工 log 取代；未修改人工 log。

## 本輪實作

- `tests/math_test.c` 新增並註冊 `silk_test_body_swing_html_reference`。測試呼叫 production `silk_body_swing_step`，使用 30 個 deterministic 1/90 s steps，包含兩段 held pull、中間 release、re-grab，以及 release 時故意保留的 stale nonzero target。
- 在第 5、10、16、21、30 步比對靜態 offset／velocity／tension checkpoints；每個 scalar absolute tolerance 為 1e-12。固定數值按目前 branch `silk.html` no-pinch `physics(dt)` 的 velocity-first spring／damping recurrence、position advance 與 release tension decay 建立。
- `docs/IMPLEMENT_DETAIL.md` §4.9 記錄測試契約及其有限範圍；`docs/SILK_REF.md` §14.16 加入 source locator；`docs/WORK_LOG.md` 追加第 45 節；更新 `WORK_STATUS.md` 與本報告。
- 沒有修改 `silk_body_swing_step` 或任何 runtime source。未使用 `native-d3d11-foundation` 原始碼；current dev source 與 HTML contract 已足以完成這項 test-only 增補。

## 遞迴影響檢查

- `Makefile` 的 `TEST_SOURCES` 已包含 `tests/math_test.c`，`test` target 會執行 `math_test.exe`；`scripts/build.sh debug` 呼叫該 test target。因此不需改動 Makefile 或 build script。Release 按既有政策不建置／執行 standalone math／jobs／wool regression。
- 測試只讀寫 stack-local `SilkBodySwing` state，沒有新增 global state、memory ownership、ABI、threading、GPU resources 或 runtime side effects。
- Main fixed-step scheduling、stocking／skirt solver、body pose／transform、camera／picker 座標、Win32 input／capture、renderer／material passes、HLSL／CSO、package／PE imports 均未修改。
- HTML 對照範圍刻意排除原始 `drape.pinch` forcing，符合本專案不移植 skirt-drag pinch 的 scope。這個測試只固定 pull-swing recurrence，不能代替完整 stocking／skirt solver 的逐步 golden comparison，也不表示 Stage 5 已完成。

## 驗證界線

- 已用獨立 standalone C arithmetic harness 重算五組 hard-coded checkpoints；五個 checkpoint 的總絕對差均為 0。這只確認固定值與 recurrence 算術一致，不是 repository test 或 Windows build。
- 本環境為 Linux，雖有一般 Linux compiler，沒有 `x86_64-w64-mingw32-gcc`、MSYS2 UCRT64、Windows SDK headers 或 D3D11 runtime。故未執行更新後的 `scripts/build.sh debug`／`math_test.exe`，也未執行 Release build／Windows runtime。最新人工 compile/debug logs 未涵蓋新增 fixture，不可當成本輪新測試 PASS 的證據。
- 目標 UCRT64 後續仍需重新執行 Debug build/test；在新版 log 出現前，新增 fixture 狀態維持 **source-integrated、target execution pending**。
- Stage 3B 真實 Win32 message／capture／focus／resize replay、Stage 5 完整 HTML fixed-step golden values、D3D11 debug-layer hazard audit、逐材質 pixel/reference、120D calibration 與 clean-machine acceptance 仍未完成。
