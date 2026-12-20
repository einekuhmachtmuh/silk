# Native D3D11 專案工作狀態

更新日期：2026-12-20
工作分支：native-d3d11-dev
本輪 source slice：Win32 camera-orbit pixel-delta mapping shared API + camera trajectory regression（Stage 5）。
最新 source slice commit：`233dfb2dbfb1d5655553bb774b0b48b2158453e8`。

## 目前狀態

- 使用者回報最新 Debug／Release 的所有畫面功能正常。這是使用者實機視覺 smoke-test 回報；沒有附原始 PNG，因此不等同 pixel diff、逐材質 reference equivalence 或 D3D11 debug-layer audit。
- 最新人工 `tests/compile.log` 記錄 Debug math/profile/geometry/skirt regression **3,265,333 assertions PASS**；113-step serial／parallel stocking-to-skirt trajectory matched；jobs regression 與 deterministic wool test 通過。Debug／Release 各編譯 19 個 SM5.0 entrypoints，兩組 package／PE audit 通過；Release 依 build policy 不執行獨立 regression executables。
- 相較先前 3,263,968 assertions snapshot，最新 count 增加 1,365；這與 450-sample `silk_test_body_transform_animation` 的 1,350 個逐 sample checks 加 15 個 boundary／failure checks 相符。因此 body-transform fixture 已由更新後的人工 Debug log 覆蓋。
- 最新人工 `tests/debug.log` 記錄 D3D11 Feature Level 11_1。Shutdown summary：**271 frames、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors**。GPU scopes：`renderer.scene_draw_gpu` 平均 **28.3179 ms（n=267）**；`renderer.yarn_shadow_gpu` 平均 **0.7897 ms（n=100）**。兩者不是完整 frame time／FPS，CPU scopes 亦不可彼此相加。
- 本輪新增 `silk_camera_rotate_by_pointer_delta`，將 Win32 orbit 的 pixel-to-radian mapping 集中於 `src/camera.c`；WndProc 與 CPU trajectory regression 共用同一 API。既有換算值保持不變：`orbit_width=max(0.9×client_width,340)`、`yaw=−dx×2π/orbit_width`、`pitch=dy×0.0021`。
- `silk_test_camera_input_trajectory` 現在加入六種 viewport 寬度的 pointer-delta orbit steps，覆蓋 340-pixel minimum clamp 與 invalid-input failure atomicity。最新人工 logs 早於此 camera helper／test slice，**不能用 3,265,333 PASS 宣稱新 orbit regression 已通過**。
- 沒有修改 HLSL／CSO、renderer／picker／drag consumers、camera quaternion representation、RMB pan／wheel zoom、pointer-owner transitions、solver、D3D resource owners 或 ABI；沒有從 `native-d3d11-foundation` 複製 source。

## 本輪修改與遞迴影響檢查

- 修改 `src/camera.h`／`.c`：宣告並實作 `silk_camera_rotate_by_pointer_delta`。輸入 pixel deltas 與 client width；用 double 中間值計算既有 yaw／pitch mapping，先驗證有限性、角度範圍與正 viewport width，再呼叫既有 quaternion rotation。無效輸入不改寫 camera。
- 修改 `src/win32_app.c`：ROTATE branch 改呼叫共用 camera API。`WM_MOUSEMOVE` 的 pointer-owner dispatch、SetCapture／ReleaseCapture、focus cleanup、hit test 與 stocking drag 分支保持不變；PAN 與 wheel zoom 仍走原 API。
- 修改 `tests/math_test.c`：新增 `silk_test_camera_orbit_trajectory_step`，以獨立公式算預期 yaw／pitch，與 production helper 的 quaternion output 比較，並核對 camera basis／invariants。操作序列包含 viewport widths 320、800、1,024、1,920、2,560、3,440，以及 NaN／infinity／zero-width rejection。
- Build graph：`Makefile` 的 app `SOURCES` 與 Debug `TEST_SOURCES` 已包含 `src/camera.c`，`TEST_HEADERS` 已包含 `src/camera.h`；不需變更 target dependency。Naming／format：符合 `docs/NAMING_CONVENTIONS.md` 的 `silk_<module>_<verb>_<object>` 及 `.clang-format` Tab／Allman 規則。
- Call graph：原本 pixel-to-orbit 的 inline mapping 只在 `src/win32_app.c` 的 CAMERA_ORBIT 分支；`silk_camera_rotate` 保留為 quaternion primitive，camera initialization 與數學測試繼續直接使用。未更動其他呼叫端或 renderer／picker／drag／solver consumers。
- 不新增 heap、COM、D3D resource、constant-buffer field、shader entrypoint、HLSL／CSO、thread 或 cleanup path。沒有更改 `SilkCamera` 結構布局、camera orientation semantics、fixed-step order、build policy 或 package ABI。

## 驗證狀態與環境限制

- 最新人工 logs 可證明上述 3,265,333 assertion Debug baseline、113-step serial／parallel trajectory、jobs／wool tests、19 個 Debug／Release SM5.0 entrypoints、package／PE audits，以及 FL 11_1 runtime summary；亦記錄使用者回報的 Debug／Release 畫面正常。
- **本輪新 camera pointer-delta helper／trajectory 尚未由上述 logs 覆蓋。**執行環境沒有 MinGW-w64 UCRT64 compiler、D3D11 headers 或 Windows runtime；本輪沒有執行新 Debug regression、Release build、shader compile、package／PE audit 或 native runtime。沒有修改人工 `tests/compile.log`／`tests/debug.log`。
- 下一步目標機依序執行 `scripts/build.sh debug` 與 `scripts/build.sh release`，核對新增 assertions、19 個 runtime CSO 與 package／PE audit；再以真實 Win32 mouse／capture／focus／resize replay 驗收實際輸入路徑。
- Stage 5 仍進行中：完整 HTML golden values／容差、Win32 message／capture／focus／resize replay、stocking／contact／skirt／pose／strain／normal per-step comparison、hardware／driver／scene metadata 尚未齊備。Stage 3A 仍缺 D3D11 debug-layer hazard audit、per-material pixel/reference comparison、120D 樣本校準與 clean-machine acceptance。沒有同軌跡 A/B，不擴大侵略性 solver／shader optimization。

## 歷史紀錄

以下章節保留前次 source snapshots 的工作歷史；其中較早的 target-log 數字與待辦只代表當時狀態。當前證據以本節及最新追加段落為準。
## 歷史紀錄


以下各節是依當時 source／test snapshot 記錄的開發歷史；其中「尚未 build／test」等文字只表示該節當時狀態。當前狀態以本節及最後的最新追加段落為準。

## 追加修正：左鍵 press-scoped hit-test latch（2026-12-19；settling 行為後續被取代）

使用者建議將 hit classification 綁定於一次 mouse-down／mouse-up，避免按住滑鼠時因游標跨區而改變操作 owner。本輪已採納並修改：

- `src/app.h` 新增 `SilkLeftButtonState`：NONE、CONSUMED、STOCKING_DRAG、CAMERA_ORBIT。
- `src/win32_app.c`：每次接受的 `WM_LBUTTONDOWN` 先設 CONSUMED 並取得 mouse capture，再做一次 nearest-hit picker。成功的 STOCKING hit 才轉為 STOCKING_DRAG；NONE 才轉為 CAMERA_ORBIT；BLOCKED、settling 中 STOCKING、invalid viewport、picker／patch setup failure 保持 CONSUMED。
- `WM_MOUSEMOVE` 不再做任何 hit-test：只更新原本 STOCKING_DRAG target、更新原本 CAMERA_ORBIT，或在 CONSUMED 狀態忽略移動。
- 只有 `WM_LBUTTONUP` 或 capture/focus/cancel/deactivation cleanup 才解除 owner。左鍵 owner 活躍期間，第二個左／右鍵 gesture 與 wheel zoom 均受 gate。
- 修正 left-up 在沒有左鍵 owner 時不會 release 正在執行的 right-button PAN capture。

這個模型讓「先在 skirt/body 上按下、移動到 hosiery」仍維持 BLOCKED／CONSUMED；「先在 hosiery 上按下、移到背景」仍維持同一個 stocking patch；「背景按下、移過 model」仍只做 orbit。當時版本中 settling patch 按到 hosiery 會保持 CONSUMED 至該次 mouse-up、不替換舊 patch；這條歷史規則已由下方 2026-12-20 immediate re-grab 修正取代。

**幾何判定限制：**nearest-hit picker 現在讀取 live stocking positions／normals 與 simulation-owned dynamic skirt outer／hem meshes；waistband、body／briefs／saddle 尚未變形，仍使用 rest geometry。Picker 仍是逐 triangle scan，未建立 BVH/refit。

**驗證：**此追加 source 尚未在目標 UCRT64 編譯或於 Windows D3D11.1 實機執行；新增的手勢狀態矩陣待測。舊 compile/debug logs 未修改。

Microsoft API 依據：
- SetCapture：https://learn.microsoft.com/en-us/windows/desktop/api/winuser/nf-winuser-setcapture
- WM_LBUTTONUP：https://learn.microsoft.com/en-us/windows/desktop/inputdev/wm-lbuttonup
- Mouse Input：https://learn.microsoft.com/en-us/windows/desktop/inputdev/mouse-input


## 左鍵按下時的裙身幾何來源

`src/renderer_pick.c` 現在在 `scene.skirt_simulation.initialized == 1` 時，使用 `skirt_simulation.render_mesh`／`hem_facing_mesh` 判定 skirt／hem blocker；這與 renderer slot 8／9 動態 VB 的 CPU source arrays 相同。只有沒有 initialized simulation owner 的 geometry-only fixture 才 fallback 到 rest meshes。Waistband 仍是 immutable rest mesh。新增的 `tests/math_test.c` regression 以動態 skirt triangle 在絲襪前後移動，檢查最近 hit 由 BLOCKED/SKIRT 切換至 STOCKING。此 regression 尚未執行。


## 本輪追加修正：動態 skirt picker regression 與失焦 release（2026-12-19）

使用者回報 `./scripts/build.sh debug` 在執行 `math_test.exe` 時，`tests/math_test.c:342` 的 dynamic skirt blocker regression 失敗。已依 camera ray 與既有 picker 測試查明 fixture 的前後景 Z 值顛倒：初始 camera 沿負 Z 方向觀察，較大的 Z 較近；測試卻把 skirt blocker 設為 z=4、stocking 設為 z=5，卻預期 blocker 在前。已改為 skirt z=6／stocking z=5，並將 blocker 移至 z=4 後預期 STOCKING；兩個階段另驗證 ray distance 約為 1／2。這是測試 fixture 修正，沒有更改 picker 最近命中演算法。

本輪 source commit：
- Input release transitions：`05dbd29ff556da8dc7216fb8e7ced596bfd2c7c0`；helper declaration-order correction：`e8ca289f514c5ce53ba4702c49981c3ad937cba1`。
- Dynamic skirt test fixture：`7361952045081f03306a915176db0aa0aa928565`。

實際驗收邊界：本環境只有 Linux GCC，沒有 MinGW-w64 UCRT toolchain 或 Windows SDK／D3D11 headers，因此無法在此重建 `math_test.exe` 或執行 Win32 focus-loss 實機測試。使用者在修改前提供的 log 顯示 `math_test.exe` 已成功編譯並運行到 line 342 assertion；它不是修改後 source 的結果。修改後應由目標 UCRT64 環境重新跑 Debug／Release；不可把現有 `tests/compile.log`／`tests/debug.log` 當成此次修正的驗收證據。

## 2026-12-20 左鍵 hit-region routing 修正（後續 settling re-grab 規則見下節）

Source commit：`073b02c955667510131d9ae9efd6dfe87c78b46c`（parent `471bc559c5fdc469f8b7a7e22c75f9a914a33ac2`）。

### 本輪修改
- `src/renderer_pick.h`／`src/renderer_pick.c` 新增 `SilkRendererPickRegion` 與 `silk_renderer_pick_classify_region`。分類依 nearest pick 的 disposition＋surface pair，會拒絕 null、錯誤配對與未知 surface。
- `src/win32_app.c` 的 `WM_LBUTTONDOWN` 維持先將 owner 設為 CONSUMED、取得 capture，再做一次 picker。BACKGROUND／OTHER 轉 CAMERA_ORBIT；STOCKING 只有 patch 與 drag 都成功才轉 STOCKING_DRAG；SKIRT、當時的 settling 中 hosiery、viewport／picker／分類／setup failure 保持 CONSUMED。此處 settling hit 的 CONSUMED 是當時版本行為，已由文件下方 immediate re-grab 修正取代。
- SKIRT 包含 skirt outer、waistband、hem-facing。Native skirt drag 尚未實作，沒有新增假性的 skirt drag solver；未來必須另增 skirt-drag state。裙子 hit 不會啟動 hosiery solver，也不會誤 orbit。
- OTHER 包含 nearest torso／abdomen／leg skin／pelvic saddle／briefs surface。因為它們不在 hosiery/skirt 區域，依使用者要求改為 CAMERA_ORBIT。這是 control mapping 改變，不是穿透 picking；nearest hit 仍唯一。
- `WM_MOUSEMOVE` 的現有 dispatch 不變。`WM_LBUTTONUP` 按 owner 結束動作並清除 left state；共同 focus/capture/cancel cleanup 最終強制清除 `left_button_state` 與 `camera_gesture`，再釋放共用 capture。Stocking release 仍保留 solver patch 進入 settling。
- `tests/math_test.c` 新增 region mapping regression：涵蓋 null、BACKGROUND、左右 STOCKING、三種 SKIRT surface、六種 OTHER surface，以及不一致／未知 pair；既有 nearest-hit fixture 增加真實 surface 對應區域的斷言。

### 影響範圍檢查
- Camera quaternion、rotate／pan／zoom 數學、MVP、renderer draw、D3D resource、CPU solver、stocking patch topology、skirt solver 與 jobs pool 均未修改。
- Picker 的 ray 建構、triangle intersection、nearest-distance tie precedence、11 個 mesh slots 與 CPU mesh ownership 未修改；只在 picker 結果後新增 semantic region mapping。
- `WM_MOUSEMOVE` 不新增 picker call，不改變原 owner；`WM_LBUTTONUP`／`WM_RBUTTONUP` 仍各自只結束所屬 gesture。focus／capture loss 會同時結束左右 owner，且最終清除 camera gesture。
- `silk.html` 沒有被修改；dev 與 `native-d3d11-foundation` 的 blob SHA 均為 `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`，不需從 foundation 還原。

### 驗證狀態
- 已完成 source diff／WndProc dispatch／release lifecycle／分類對照與文件一致性檢查。
- 已新增 regression source，但尚未在本輪執行目標 MSYS2 UCRT64 Debug／Release build、`make test`、package／PE audit 或 Windows D3D11.1 實機測試。現存 `tests/compile.log`／`tests/debug.log` 不涵蓋 commit `073b02c9`；未修改兩份人工 log，也不宣稱新測試 PASS。
- 實機仍須驗證：絲襪 press＋cross-region move；裙面 press 不觸發 solver／orbit；body／skin 等 OTHER press 啟動 orbit；背景 press orbit；settling 中 hosiery press 應先 park 舊 patch，並以該次 captured hit 立即建立新 ordinary／rise patch；settling 中 BACKGROUND／OTHER 不應中斷舊回彈；各 owner 在 client 外 mouse-up 與 focus/capture loss 時均清零；右鍵 PAN 不被無關 left-up 終止。


## 2026-12-20 release-settling immediate re-grab 修正

### 根因與函式追蹤
- native-d3d11-dev 的 WM_LBUTTONUP 呼叫 silk_win32_end_stocking_interaction()，將 drag.held 設為 0，但保留 interaction／patch，讓 solver 繼續回彈。
- silk_main_fixed_substep() 將 released patch 繼續送入 silk_stocking_step_cpu_reference()；該 solver 在 age_seconds > 0.98 時才呼叫 silk_stocking_park_cpu_patch() 恢復 mesh 並銷毀 patch。
- 舊 WM_LBUTTONDOWN 對 settling-time STOCKING hit 直接 return，這是 2–3 秒內不能 re-grab 的直接 gate；不是 ray picker miss，也不是 camera move 分派本身錯誤。
- native-d3d11-foundation 的 WM_LBUTTONDOWN 會在新 hit 前呼叫 silk_stitch_end_patch()，並清除 drag_enabled／drag_index 等舊 input state；silk_stitch_end_patch() 本身只清空 stitch weights／active flag，不等同 HTML 的 mesh reset。
- 原始 silk.html 的 beginGrab() 先取得 contact、triangle、barycentric、UV，再呼叫 parkPatch()，最後用保存的 hit 建立新 patch。Native 新實作依此順序，不從 foundation 大段複製程式。

### 本輪修改
- src/stocking.h／src/stocking.c 新增 silk_stocking_park_released_patch()：僅接受一個初始化且已 released 的 ordinary／rise patch；驗證兩側 mesh owner、patch topology、drag state 及 rise copy mask，通過後呼叫既有 park path。另新增 leg／rise 的 `_from_captured_hit()` builder；它們略過 captured contact 與 rest-position 的錯誤等值要求，但仍驗證 triangle／indices／barycentric／UV，rise BFS 使用原始 dynamic contact。一般 builder 的嚴格 rest-hit 驗證不變。驗證失敗不改動原 interaction。
- src/win32_app.c：settling 時若當次 nearest hit 是 STOCKING，先 park 舊 patch，再清空舊 SilkStockingInteraction，並使用該次捕捉的 pick 建立新 patch／drag；沒有第二次 ray query。其他區域不 park 舊 patch。
- src/app.h／src/main.c：新增 stocking_render_upload_pending；main loop 在 solver update 或 pending park upload 時同步 stocking vertex buffers，成功才清除 pending，避免 WndProc 即時恢復 CPU mesh 後 GPU 仍停在前一姿態。
- tests/math_test.c 新增 ordinary 與 cross-chart rise 的 park/replacement fixture，涵蓋 held 狀態拒絕、非零變形 hit、一般 builder 拒絕 dynamic hit、captured-hit builder 成功、rest positions／normals／stretch／bounds 復原，以及用同一 captured pick 重建 patch 並重新開始 drag。
- docs/IMPLEMENT_DETAIL.md、docs/IMPLEMENT_PLAN.md、docs/SILK_REF.md 同步更新；docs/LAST_WORK_REPORT.md 本次重寫。

### 影響範圍
- 改動僅涉及 stocking patch lifecycle、Win32 left-button dispatch、stocking renderer upload trigger 及對應文件／math regression。
- 未改動 ray／triangle picker、camera quaternion/orbit/pan/zoom、mouse-move owner dispatch、right-button PAN、skirt solver/contact equations、CPU jobs scheduling、renderer resource formats 或 shaders。
- Immediate re-grab 會在新 click 時將舊 patch 影響的 chart(s) 整體恢復 rest；這是原始 HTML parkPatch() 語意。它不是平滑的雙 patch state transfer，也不保留舊 patch 剩餘速度。
- BACKGROUND／OTHER click during settling continues camera orbit while old solver patch remains; SKIRT／INVALID continues consumed.

### 驗證
- **先前已要求的驗證全部 PASS（依使用者本次明確確認）**；本輪未讀取 tests/debug.log／tests/compile.log，也未修改兩份人工 log。
- 本輪新加的 park API、Win32 replacement path、pending GPU upload 與 regression source 是在該確認之後提交；本輪未執行最新 source 的 UCRT64 Debug／Release build、make test、package／PE audit 或 Windows D3D11.1 實機 re-grab，因此不可把先前 PASS 延伸宣稱為本輪新程式 PASS。
- Source review 已完成：park 前 validation 不改寫 owner；ordinary 只 park 所屬 chart；rise 依 copy mask 同步 park 所有 charts；failed setup 留下 consumed owner；成功 upload 才清 pending。


## 2026-12-20：共用 non-tear leg pose-travel sampler

### 本輪 source 修改
- `src/geometry.h` 新增 `silk_geometry_sample_leg_pose_travel(..., SilkVec3 *result)`，回傳指定 body-local height／side 的 full-load rest-relative displacement，不改動 caller geometry 或 collider。
- `src/geometry.c` 將原本藏在 radial collider builder 的 pose-travel 公式抽為共用 helper。Collider 257 rows 仍以原本 double-precision `source_y` 計算 smoothstep／weight；profile sampling 仍按原本 float row height 取樣，避免因抽取 helper 改變既有數值路徑。
- `tests/math_test.c` 對左右腿所有 257 rows 獨立重算公式，核對 collider 存下的 x/z travel；另測公開 sampler 與 invalid NaN／side／null output 的 atomic preservation。
- `docs/IMPLEMENT_DETAIL.md` 已將此 API 記為 body pose 的前置能力，並修正 §4.11 對 skirt flush／dynamic VBs 的過期狀態；`docs/IMPLEMENT_PLAN.md` 增加本輪切片與未完成界線。

### 影響範圍檢查
- 改動只影響 geometry public type/API、collider builder 內 pose-travel 公式來源、相應 math regression 與規格狀態文件。
- radial collider center／radial samples／bound、own/peer projection、skirt contact、hosiery solver、patch topology、pick/current mesh、renderer resources、shader、camera 與 Win32 gesture state 均未改動。
- collider builder 的 row height 仍使用原本 double `source_y`；center／half-width profile query 仍轉成原本 float `row_y`。抽離後公式在 builder 的數值取樣精度與呼叫次序不變；新公開 API 則遵循既有 geometry API 的 float height contract。
- 此段記錄 sampler-only 的中間狀態，已由本檔 §21 supersede；目前已由 src/body_pose.c 將 sampler 用於 skin／hosiery pose transaction，並同步 live patch frame、rest-wale、normals／bounds、rise-stitch anchors 與 collider centers。Body transform 仍待實作。

### 驗證狀態
- 已完成相關 source call-site／header／collider data owner／math test fixture／detail mapping 的 source-level consistency review。
- 本環境沒有目標 MSYS2 UCRT64／MinGW-w64 toolchain、Windows SDK 或 D3D11 runtime；本輪未執行 `scripts/build.sh debug`、`scripts/build.sh release` 或 `make test`，因此新增 regression **尚未 PASS**。既有 compile/debug logs 不代表此 commit。
- 使用者另行確認的連續拉絲襪功能 Debug／Release 通過，記作使用者回報的既有結果；本輪沒有最新實機圖片，也沒有重新執行該實機測試。正式 HTML-faithful material／transparent pass／intact-yarn shadow／body reflex pose 均未完成。

## 2026-12-20 display-frame reflex／bilateral leg-pose integration

### 最新使用者實機回報
- 使用者確認連續拖拉／連續拉絲襪功能在 Debug 與 Release 均通過。這是本輪使用者提供的測試結果，不是我在目前工具環境重新建置或執行的結果。
- 本輪沒有新的實機圖片；因此不對本次新增的 reflex pose 做視覺驗收判定，也不嵌入過往圖片代替。

### 本輪 source 修改
- src/geometry.h／src/geometry.c：保留 source-derived full-load pose-travel sampler，並新增 leg-chart candidate positions 的 normals／bounds rebuild helper。
- 新增 src/body_pose.h／src/body_pose.c：app-owned reflex state、display-frame active／contralateral response，以及雙側 skin／hosiery／collider／rise seam 的 CPU pose transaction。Full-load travel 必須乘以 current pose amount；transaction 在 candidate validation 後才 commit。
- Live ordinary／rise patch 保留 current-minus-rest displacement；active patch node 的 rest_normal 與 previous_position 會 rebased 到 posed geometry，避免下一 fixed step 將 pose translation 誤判為 velocity。drag.anchor_rest_position 保留給 solver target offset compensation。
- src/stocking.c：strain anchor load 改為 current anchor 相對當前 posed rest anchor；solver 的 drag anchor reference 與 target compensation 未改。
- src/renderer.h／src/renderer.c：leg skin slots 2／3 由 immutable 改為 DYNAMIC／CPU_WRITE，新增 silk_renderer_update_leg_skin_meshes；main 在 CPU pose／fixed-step 後同步 leg skin 與 stocking streams。
- src/app.h／src/main.c／Makefile：加入 pose owner、display-frame hook、upload pending、startup／shutdown lifecycle 與 source/test build registration。
- tests/math_test.c：新增 pose amount scaling、bilateral skin／hosiery／collider、active patch frame rebase、release restore 與 no-op regression source。
- docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、docs/SILK_REF.md 同步更新；本檔追加本紀錄，LAST_WORK_REPORT 依規範完整重寫。

### 遞迴影響檢查
- **Frame order：**reflex 每 display frame 執行一次，位於 fixed-step accumulator 前；沒有將 display clock 混入 1/90 s physics loop。
- **Geometry consistency：**雙側 skin positions／normals／bounds、hosiery rest/current positions／rest wale／normals／bounds、rise joined normals／canonical rest anchors 與 collider centers 同步更新；CPU picker／collision 讀取的 owner arrays 因而與 GPU VBs 使用相同 pose epoch。
- **Live solver state：**保留 patch node displacement／velocity 與 current-minus-rest offset；只更新 rest normal／previous position。原始 drag anchor 不重設；strain load 改用目前 rest anchor，以免把 reflex translation 當作 fabric strain。
- **Renderer ownership：**只有 leg skin slots 2／3 改成 dynamic；stocking／skirt 的既有 slot 與 upload 時點不變。所有 D3D11 immediate-context 呼叫仍在 renderer/main owner thread。
- **Other contracts：**未修改 HLSL、D3D11 device/import policy、camera／picker region contract、fixed-step stocking/skirt ordering、skirt constraints、right-pan、white clear color、no-tear scope 或 HTML source。
- **Known pending：**body reflex balance 尚未輸入 body rotation；pull-swing、body transform／world matrix、yarn shadow、正式 materials／transparency 仍未接線。

### 驗證狀態
- 本輪完成 source-level call-site、data-owner、commit ordering、live-patch solver state、renderer dynamic slot、startup／shutdown 與 test registration review。
- 本環境無 MSYS2 UCRT64／MinGW-w64、Windows SDK、D3D11 runtime；本輪未執行 scripts/build.sh debug、scripts/build.sh release、make test、package／PE audit 或 Windows runtime。
- tests/compile.log／tests/debug.log 保持未修改；兩者皆早於本輪新 source，不能代表本輪 pose source 已 PASS。使用者回報的 continuous-pull Debug／Release PASS 僅確認該既有功能，不可延伸到新增 pose source。

### 下一步
1. 先在目標 UCRT64 執行 Debug／Release build 與 make test；修正任何 compiler／regression failure。
2. 實機測試 held pull 時 active leg 與 contralateral response、pose amount 回復、普通／rise patch 拖動時無跳動、release settling／re-grab 與 skirt contact 同步。
3. 補 Debug／Release 圖片及 runtime log，確認 skin／hosiery／collider／pick 同一 pose epoch。
4. 再實作 pull-swing fixed-step state 與 body rotation／position／world matrix；不要在完成前把 body transform 或 Stage 3B／4 標記為 complete。


## 22. 2026-12-20 HOSIERY shader／transparent draw pass

### 本輪起點與來源過濾
- Repository：einekuhmachtmuh/silk；branch：native-d3d11-dev；本輪起始 HEAD：5d93615ef743b58195f46d01959715be555d2977。
- 已讀 docs/WORK_PROMPT.txt、docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、docs/SILK_REF.md、docs/D3D_11_1_OPT_GUIDE，並以 HTML source anchors 核實 shader／edge／createLeg／shadow 資料流。
- foundation branch 的 stocking shader／renderer 假設 GPU StructuredBuffer／SV_VertexID 與 GPU-owned particle data；本 branch 的 scene／picker／solver 仍以 CPU arrays 為 authoritative owner。故只採原始 shader formula 與 192×1 edge-map 語意，不移植其 compute／renderer architecture。

### 本輪 source 變更
- 新增 shaders/hosiery.hlsl：SM5.0 VS／PS entrypoints；固定 black dye、120D legacy base=0.966、angle coverage、stretch retention、knit／loop／slub／wale、fwidth filtering、rest-wale tangent、rise chart、softbox／silk／rim reflection、hemLight、seatContact；排除 integrity／tear／hole／fray／patterned／ivory 的非目標 branch。
- src/renderer.h／src/renderer.c：絲襪新增第二個 dynamic vertex stream，36 bytes／vertex，承載 UV、rest-wale、rest-position、stretch；每次 stocking upload 與 CPU authoritative mesh 同步。新 pipeline 使用 alpha blend、LESS_EQUAL、depth-write disabled、per-leg Cull Front 後 Cull Back，且依 HTML predicate far→near。其他 meshes 保留原 white-background opaque diagnostic pass。
- edgeTexture：由 576-segment skirt top row 計算 192×1 RGBA map，建立 GPU texture／SRV／sampler；skirt dirty render flush 後更新，PS 使用於 hem-light。這不是 yarn shadow map。
- textures/skin_photo.png（256×512）、skin_grain.png（192×192）、skin_dermis.jpg（768×768）已原樣抽出，保留 MIME 與副檔名；Makefile 複製到 build／dist textures。它們尚未由 WIC 載入或接上 skin material。因固定 HOSIERY patterned=0，未建立 pattern-only yarnTile；brushed wool 仍應 CPU procedural generate。
- 修改 Makefile 以既有 shader checker build hosiery VS／PS CSOs，且不更動應用程式 D3DCompiler link contract。

### 遞迴影響檢查
- Dynamic geometry／picker／solver 的 CPU authoritative arrays 不變；新 VB 只作 render mirror，沒有把 renderer GPU stream 反向當成 physics/picking input。
- 左右 stocking existing position／normal stream layout 未變；新 attribute stream 使用獨立 slot 1，避免破壞其他 geometry 的 24-byte diagnostic layout。
- 初始化順序為 device／swapchain／targets → solid／hosiery pipelines → diagnostic meshes／stocking attribute VBs → edge texture；任一 partial failure 走同一 renderer destroy cleanup。每 frame draw 後 unbind edge SRV，skirt dirty update 才寫入該 resource。
- Fixed-step order、stocking patch／drag、skirt solver／contact ownership、camera／picker／WndProc、body pose、white clear color、no-tear 功能範圍與 app D3DCompiler link policy均不應受此 slice 改動。
- 尚未加入 skin shader，因此 skin maps 目前只 stage，不對其 texture loading／shadow reception 做完成宣稱。

### 驗證狀態與未完成項目
- source-level review 檢查 VS／PS entrypoints、C／HLSL input stride／offset／CB packing、dynamic VB create/update/destroy、renderer init／partial cleanup、far/near ordering、two-sided culling、alpha/depth state、edge map dirty refresh、SRV unbind 與 Makefile asset／CSO staging。
- 已修正 renderer cleanup 新增資源釋放及 C file tail replacement；目前沒有目標 MinGW-w64／UCRT64、Windows SDK、HLSL compiler 或 D3D11 runtime，因此未執行 Debug／Release build、shader checker、math test、package／PE audit 或實機畫面。舊 compile.log／debug.log 均不得作為本輪 PASS。
- 下一個必要依賴：每腿 1024×1024 intact-yarn color/depth targets、固定 softbox caster、skin shader depth／coverage 3×3 PCF；並須完成 WIC skin maps 與 sRGB backbuffer output contract。之後再做 FL 11_1 runtime、camera-yaw leg ordering、transparent back/front blending、drag／release、screenshot acceptance。Stage 3A 尚未完成。


### 23. 2026-12-20 compile repair and HOSIERY phase integration

- Fixed pose-travel type mismatch by using the public API's existing `SilkVec3` consistently in `src/geometry.c` and `tests/math_test.c`; the travel vector is zero-initialized so its unused Y component is deterministic.
- Extended geometry regression checks to assert `pose_travel.y == 0` on valid samples and that invalid queries preserve all three caller-provided components.
- Fixed `target_amount` scope in the second chart-application loop of `src/body_pose.c` by reading `state->target_pose_amount[chart_index]` in that scope.
- Connected the HTML hosiery silk-light phase to the display clock: `(elapsed_display_seconds * 0.68) mod 2π`, equivalent to `silkLightPhase.value = (ms * 0.00068) % TAU`; this clock accumulates the full frame delta independently of the physics clock's 55 ms clamp. This updates the HLSL softbox direction without changing material constants or CPU cloth state. The HTML reduced-motion branch is not yet represented in the native app, so phase currently runs whenever the app is active.
- Validation status: source-level checks only. The current execution host is Linux with GCC/Clang but no MinGW UCRT64 cross-compiler, Windows SDK, D3DCompiler, Wine, or D3D11 runtime. No build, shader compilation, math test, PE import audit, or runtime image was executed after these edits. Earlier `tests/compile.log` and `tests/debug.log` remain historical evidence for earlier diagnostic source only.
- Remaining hosiery appearance dependencies: intact-yarn shadow caster and per-leg 1024² depth+coverage targets; skin-side 3×3 PCF consumer; WIC-backed skin image loading/sampling; swap-chain sRGB/output color-space verification. The skin maps remain separate assets; the hem edge map is not a per-leg yarn shadow.
## 2026-12-20 pose-travel domain regression 修正

### 根因
- 首發失敗是負高度拒絕測試。通用 curve sampler 的既定行為是將超出範圍的輸入 clamp 到 endpoint；pose-travel internal sampler 沿用這個行為，因而錯誤接受 y=-0.01。
- SILK_TEST_CHECK 在第一個 assertion 失敗後立即返回，因此後續 silk_test_body_pose／scene-owner 的失敗是前一個 assertion 的 cascade，並無證據顯示另有 body-pose transaction defect。

### Source 修改
- src/geometry.c：共用 pose-travel sampler 現在驗證 leg curve 的 landmark pointer／point count，拒絕低於首 landmark 或高於末 landmark 的 y。generic curve sampler 的 endpoint-clamp 契約及合法範圍內的 pose 公式不變。
- tests/math_test.c：保留負高度 regression，新增高於最大高度的查詢；兩次 invalid query 都以非零 sentinel 驗證 caller output 的 x/y/z 不被改寫。
- IMPLEMENT_DETAIL.md、IMPLEMENT_PLAN.md 與 SILK_REF.md 已補充 API 的 closed-domain 契約。

### 遞迴影響檢查
- Public sampler、body-pose geometry-row sampling 與 257-row radial-collider build 共用同一 internal sampler；合法高度範圍仍為 0…3.92 model units。
- 沒有修改 generic curve sampler、合法範圍內的幾何公式、body-pose transaction、collider radii／bounds、stocking solver、stitch graph、skirt、renderer、HLSL、camera 或 Win32 input。
- Domain guard 在寫入 caller output 前執行；新增 regression 覆蓋上下界失敗及 output preservation。

### 驗證狀態與待辦
- Source 與 regression 已推送至 native-d3d11-dev。此環境無法執行目標 MSYS2 UCRT64／MinGW Windows build、make test、shader checker、PE import audit 或 Windows D3D11.1 runtime；新增 regression 尚未執行，不得標示為 PASS。
- tests/compile.log 與 tests/debug.log 保持原樣，僅作較早版本的人工基線，不作為本輪驗證證據。
- HOSIERY appearance 仍待實作：每腿 1024×1024 intact-yarn color/depth target 與 caster pass、skin-side weighted 3×3 PCF、以 WIC 載入並取樣獨立 skin maps，以及 backbuffer sRGB／output color-space 驗證。本輪未要求亦未產生實機圖片。

## 2026-12-20 pose-travel regression／HOSIERY yarn-shadow caster slice

### 測試根因與修正
- 現有 branch source 已有 curve first/last landmark guard；此次明確增列 `SILK_GEOMETRY_LEG_MIN_HEIGHT=0` 與 `SILK_GEOMETRY_LEG_MAX_HEIGHT=3.92f` chart-domain guard，保留 landmark guard 作第二層檢查。
- `tests/math_test.c` 另檢查合法最大高度取樣，既有 `-0.01f`／`3.93f` invalid cases 及三分量 sentinel preservation 均保留。
- Makefile 的 math/jobs test executables 加入 phony `FORCE` prerequisite；`make test` 每次都重新編譯兩個 test executable。這降低 stale binary 的風險，但不能代替目標環境執行。

### HOSIERY appearance source
- 新增獨立 `shaders/hosiery_shadow.hlsl` 與 SM5.0 VS／PS build rules。左右腿各自擁有 1024×1024 RGBA8 coverage RT/SRV 及 R32_TYPELESS depth texture、D32_FLOAT DSV、R32_FLOAT SRV。
- Caster 重用既有 current position stream 與獨立 hosiery attribute stream 的 stretch 欄位；固定 black 120D plain path 只輸出 intact coverage R，G/fray 固定 0，depth 正常寫入。沒有引入 damage mask 或 tear/hole/fray path。
- Renderer 建立並保存 D3D row-vector light matrix；geometry version 變更才刷新兩腿 offscreen target；所有 immediate-context 操作在 renderer owner thread。
- Shader CSO loader 現依 `GetModuleFileNameW` 建立 executable-adjacent absolute path，逐步擴大 module-path buffer；不再依賴啟動 shell 的 current directory。
- 此切片尚未接 skin shader／3×3 PCF consumer，故目前不產生可見 skin yarn shadow。`skin_photo`／`skin_grain`／`skin_dermis` WIC sampling、sRGB output、材質校準仍待做；192×1 edge map 仍只供 hosiery hem-light。

### 遞迴影響檢查
- pose-travel guard 只限制該 API 合法高度；generic curve clamping、leg geometry、pose formula、collider rows、solver、stocking patch、skirt 均未改。
- Test `FORCE` 只改 test build graph，不影響 application build/link/release package；shader outputs 只增加 shadow VS/PS CSO，沿用既有 shader checker。
- Shadow targets/caster 只讀 renderer 已同步的 hosiery VBs，不改 CPU authoritative geometry、picker、solver、VB stride、透明材質 pass 或遠近腿排序。
- 初始化失敗沿用 renderer destroy；partial COM objects 由 renderer owner 釋放。Shadow pass 先 unbind PS SRVs，完成後恢復 scene RTV/DSV 與 viewport；主畫面 pass 重新設定自己的 raster/depth/blend/shader state。
- Fixed black 120D／固定 light／現階段無 body rotation 的前提下以 stocking geometry version 作 dirty key。接入 body transform、light/material changes 時必須擴充 dirty generation。

### 驗證與限制
- 本環境無 MSYS2 UCRT64／MinGW-w64、Windows SDK headers、D3D11.1 runtime、D3DCompiler／FXC／DXC，不能執行 `scripts/build.sh debug`、`scripts/build.sh release`、`make test`、shader compile、PE audit 或實機測試；本輪不宣稱任何 PASS。
- `tests/compile.log`／`tests/debug.log` 保持未修改，仍是歷史人工基線，不能驗證本輪 source。
- 本輪未要求及未產生實機圖片。
## 24. 2026-12-20 test fixture isolation／skin map and yarn-shadow receiver

### Test failure root cause and source repair

- The reported silk_body_pose_initialize(&pose, scene) failure occurs after silk_test_stocking_cpu_reference_step／silk_test_stocking_release_patch_replacement／silk_test_stocking_cpu_collision_regressions. These regression fixtures shallow-copied scene->skirt_hull, then replaced only radii／contact; mutable row_max_radius still aliased the scene owner. Contact deposit/clear therefore changed the original row maxima without changing its canonical base/radius data, and the later full silk_scene_validate_geometry in body-pose initialization rejected the polluted scene. The outer silk_test_body_pose failure is the propagated assertion, not a separately established pose-controller defect.
- tests/math_test.c now allocates/copies all mutable collision-hull arrays for the heap-backed fixture and uses independent stack arrays in the CPU-reference fixture; both base_row_max_radius and row_max_radius are isolated alongside hanging, radii and contact. The scene owner is revalidated immediately after each state-mutating regression. Production validation rules remain unchanged.
- Source repair commit: 63bd805594b238e2a949169487ad765f19897d7c.

### Skin texture／receiver source slice

- Added src/resources.c／.h: WIC frame-0 RGBA8 decode of three separate existing skin maps; module-adjacent textures/ absolute paths; dimension/byte overflow checks; COM init/uninit pairing; separate texture/SRV owners; map-specific sampler contracts; optional supported mip generation.
- Added shaders/skin.hlsl: source-derived skin material, separate photo／dermis／grain sampling, local-space hem and seat attenuation, and weighted 3×3 yarn-shadow PCF. This is the receiver, not another copy of the hosiery shader.
- src/renderer.h／.c: dedicated immutable skin UV streams for leg meshes only; C/HLSL 160-byte skin constant-buffer ABI assertions; per-leg depth＋coverage SRV binding; opaque skin draw before the existing transparent hosiery draw; SRV unbind after skin draw.
- Makefile: compile new skin VS／PS through existing tests/shader_checker.c; add src/resources.c and WIC／COM system libraries. The three maps remain separate assets staged by the existing runtime/package rules; no pattern-only yarn tile is added to fixed patterned=0 black 120D.
- Source commit series: 9c3fa6d／4f0be94 (resource loader files), 1dc67f0 (renderer owners), f008862／d11b299／312ca3b (skin shader and fixes), 1e4c2c9／def3aee (build rules), 49d99e9／4ec0df7 (texture paths and WIC size check), f4c5c51／fb894ec／cee6716／ccf41ce／cdeeebe (renderer stream, pipeline, lifetime and draw integration), b67356b (resource type include).
 
### Recursive impact review

- Test isolation is confined to test fixtures; no collision solver, row-max production logic, body-pose initializer or scene validation behavior was weakened. Added assertions make later fixtures fail at the first point where the scene owner is corrupted.
- Skin UV is immutable because pose does not alter chart parameterization; dynamic position／normal remain in their existing VB. silk_renderer_debug_upload_dynamic_geometry_mesh is used only for the two leg-skin charts; skirt outer/hem streams retain their existing geometry upload path and no skin texture/UV requirements.
- WIC resource ownership is renderer-scoped. Initialization order is device／swapchain／solid pipeline → WIC map loading → skin pipeline → HOSIERY pipeline／mesh streams／shadow targets. Partial failure uses shared renderer destroy; renderer first clears context state, then releases SRV/texture and sampler/shader owners.
- Each skin draw binds matching per-leg shadow depth/coverage SRVs only; after DrawIndexed it unbinds t0…t5 before the next frame can bind those textures as shadow outputs. Existing hosiery transparent pass and far/near order remain intact. C/HLSL cbuffer sizes and semantic offsets are asserted in C, but shader reflection/actual compilation is still pending.
- Source output path remains UNORM; no sRGB render-target conversion/encoding or visual orientation claim is accepted without target image verification. Fixed source light/camera assumptions and current geometry-version shadow invalidation remain; future body/light transforms must extend invalidation.

### Validation and remaining work

- Current host cannot run MSYS2 UCRT64／MinGW-w64, Windows SDK, WIC, D3DCompiler or D3D11.1 runtime. make test, scripts/build.sh debug/release, shader compilation, application link, package/PE import audit and Windows hardware acceptance have **not** been run for this source update. Latest commit push has no associated GitHub Actions workflow run; this is not CI PASS.
- The supplied failure fix is source-level only until target make test is executed. Do not edit tests/compile.log／tests/debug.log to manufacture new evidence; old contents remain historical.
- Outstanding: compile and test the fixture fix; compile WIC and both skin shader entry points; verify app/package imports; inspect skin texture orientation and map channels; validate per-leg shadow coordinates/depth/PCF with D3D11 debug layer or GPU capture; verify sRGB/output encoding; calibrate 120D material; complete camera/light/body-transform invalidation and Stage 3A target screenshot acceptance. No runtime image was requested or produced.


## 25. 2026-12-20 pose exact-rest regression／sRGB HOSIERY output

### User-reported math-test failure
- tests/math_test.c:7350 的 x equality 失敗，來自 src/body_pose.c active-patch path 使用 new_rest + old_current - old_rest。C 浮點運算依左結合順序先作加法再作減法，即使 current 與 rest 原本相等，也可能因 rounding 留下一個 ULP 殘差。
- 第 7467 行是 silk_test_body_pose(&scene) 的外層 aggregate assertion；依目前 source trace，它傳遞同一個內層失敗，沒有證據顯示第二個獨立根因。
- 已改為 new_rest + (old_current - old_rest)，x／y／z 均先計算 displacement。測試擴大為三分量 exact equality，並新增非零 displacement preservation assertion。

### HOSIERY appearance source continuation
- 既有 source 已有獨立 skin maps／WIC loader、skin shader、per-leg intact-yarn caster／1024² depth＋coverage targets、skin-side weighted 3×3 PCF、HOSIERY transparent double-sided shader/pass 與 192×1 hem edge input。
- 本次 src/renderer.c 保留 flip-model swap chain 的 DXGI_FORMAT_R8G8B8A8_UNORM，建立 explicit DXGI_FORMAT_R8G8B8A8_UNORM_SRGB RTV；device initialization 檢查 sRGB format 的 render-target／blend support。沒有對 skin／hosiery HLSL 加第二次 gamma encode。
- Photo／dermis／grain 保持各自獨立 UNORM sampling；packed skin fields、depth／coverage、edge map 也保留 linear/data semantics。沒有合併 maps，也沒有新增固定 plain-black 120D 不需要的 pattern tile。

### Recursive impact review
- Pose fix 僅改浮點運算結合順序。Rest positions、collider rows、pose travel、patch anchor、skin、normals、rise stitching、skirt solver 與 dynamic vertex-buffer ownership 未改。
- sRGB 使用既有 renderer-owned RTV；opaque skin、hosiery alpha、white clear 和 shadow pass restore 都沿用同一 view。沒有增加 GPU resource、SRV、COM owner 或 cleanup route；renderer destroy 仍在 swap-chain 前釋放 RTV。
- Swap-chain underlying UNORM format 不變；output conversion 僅發生於 RTV write，不在 HLSL 重複執行。

### Validation status
- 此環境沒有目標 MSYS2 UCRT64／MinGW-w64、Windows SDK、D3DCompiler 或 D3D11.1 runtime；make test、math/jobs executable、Debug／Release build、HLSL checker、PE audit、D3D11 debug-layer 與 visual acceptance 均未執行。Source fix 不等於 test PASS。
- 舊 tests/compile.log／tests/debug.log 沒有修改，仍是早期版本的歷史紀錄，不覆蓋此次 source。
- 未要求亦未產生實機圖片。Skin orientation／packed channel sampling、sRGB output、透明混合、PCF 與 120D 物理校準仍待目標平台／實物驗收；Stage 3A 仍 incomplete。

## 26. 2026-12-20 body pull-swing fixed-step state

- 本輪讀取順序：WORK_PROMPT.txt → LAST_WORK_REPORT.md → WORK_STATUS.md → tests/debug.log → tests/compile.log，再核對 IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md、SILK_REF.md 與 silk.html 原始 source。修改前 branch HEAD：e4245be79624d5b52ab403b9cf83daac71ce2731。
- src/body_pose.h／.c 新增 app-owned SilkBodySwing 與 silk_body_swing_step。沿用 HTML velocity-first spring/damping 更新（target.x×0.065、target.y×0.05、spring 62、damping 6）及未 held 時 exp(-9dt) tension decay；只有 held hosiery drag 提供 forcing，不移植 skirt-pinch path。
- src/app.h 由 SilkApp 持有 swing state。src/main.c 在每個 1/90 s fixed substep 的 contact clear 後、stocking solver 前呼叫；release-settling 與無 patch 時仍執行。後續 stocking/contact/skirt 順序不變。
- tests/math_test.c 新增 90-step held response、360-step zero-forcing settle、tension decay、stale-target suppression 與 invalid-input failure-atomicity assertions，並註冊至既有 math_test。此為尚未執行的 regression source。
- 此切片不套用 body rotation／translation／world matrix，也未更新 body quaternion、picker／renderer transform 或 yarn-shadow light matrix／dirty key；HLSL 與 D3D11 resources 未修改。
- 舊人工 log 僅對應先前 source snapshot：Debug／Release math_test 各 3,239,448 assertions、jobs_test、solid.hlsl VS／PS compile、package／PE import audit，以及 349-frame FL 11_1 solid diagnostic runtime。這些不是本輪變更的 PASS；本輪 UCRT64 build、make test 與 D3D11.1 runtime 尚未執行。

## 27. 2026-12-20 skirt collision projection range optimization

### 工作基線與實機狀態
- 本輪起始 HEAD：`731d80f8a21092cc3c158a2c16e8fe9972653e66`；branch：`native-d3d11-dev`。先閱讀 `docs/WORK_PROMPT.txt`，再核對 `LAST_WORK_REPORT.md`、`WORK_STATUS.md`、完整 `tests/debug.log`／`tests/compile.log`，以及 `IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`、`SILK_REF.md`、`D3D_11_1_OPT_GUIDE`、naming／Markdown rules 和 `silk.html` 對應來源段落。
- 使用者指出最新 `tests/test_StockingPose_debug1.png`、`tests/test_StockingPose_release1.png` 均能看到黑色絲襪輪廓帶有些微透明感與光澤，拉絲襪會改變腿姿勢，但仍有輕微掉幀。兩張靜態圖能檢視當下外觀與 pulled pose；動態變化依使用者實機觀察記錄，靜態圖本身不能證明整段 temporal smoothness 或材料物理校準。
- 目前人工 `tests/debug.log` 記錄 2,379 frames。CPU scope 平均值：`simulation.fixed_step_batch` 41.5968 ms、`skirt.render_flush` 21.5670 ms、`skirt.fixed_step` 7.4563 ms、`stocking.fixed_step` 4.0768 ms、`stocking.derived_data` 9.9585 ms、`skirt.render_upload` 1.4897 ms。部分 scope 巢狀，不能相加；這些是 CPU timing，不是 GPU pass time。數據支持優先拆分 fixed-step 與 flush 工作，但不能單憑它們指定 GPU 瓶頸。
- `tests/compile.log` 的人工基線記錄 3,258,510 math/profile/geometry/skirt assertions、jobs tests、solid／hosiery／hosiery-shadow／skin SM5.0 shader compile、Debug／Release build 與 PE/package audit。這些結果屬於本輪修改前的 source snapshot，不能作為本輪變更的 PASS。

### 本輪 source slice
- `src/skirt.c` 新增 `silk_skirt_simulation_collide_range`。每個 range 只讀 shared immutable collision hull 與該 node mobility／clearance／position，僅寫自己負責的 `positions[node]`。在每輪 PBD edge traversal 完成後，以 `silk_jobs_parallel_for(..., 64u, ...)` 執行 collision projection；同步 barrier 完成後才進入下一輪 edge traversal。
- 保留 serial Verlet integration、三輪 in-place PBD edge order、collision 函式／padding／hull sample、calm settle、contact transaction、render flush、normal／seam／edge-shadow reduction 與 D3D11 immediate-context thread。沒有移植 foundation branch 的 compute-owned solver，也沒有修改 HLSL。
- Debug 新增 `skirt.fixed.collision_projection` CPU scope，包住每輪整個同步 `silk_jobs_parallel_for` dispatch（含 caller／worker ranges 與 join barrier），不是單一 callback 或各 range 的獨立時間。Release 的 debug macro 為 no-op；該時間仍是 CPU scope，不能當成 GPU 時間。
- `tests/math_test.c` 新增 serial caller-thread fallback 與兩-worker pool 的 exact-state comparison：相同 fixed-step input 後逐 node 比較 current／previous position，並比較 awake／dirty／gust cycle／wind state；測試結尾重設兩份 simulation 並恢復 worker pool。

### 遞迴影響檢查
- `silk_skirt_simulation_collide_node` 只讀寫目前 node，且碰撞 hull 在該 phase 期間不由其他 producer 修改；range 不重疊，因此 position writes 不構成跨 worker 資料競爭。下一輪 PBD 由 synchronous `silk_jobs_parallel_for` return barrier 保證先後順序。
- 沒有新 heap／COM／D3D resource owner、沒有額外 cleanup path；range callback 不遞迴 dispatch／wait／shutdown。Pool 不存在或 queue 無法提交時，既有 job system 保留 caller-thread fallback。
- PBD edge constraints 會原地更新共享 endpoint，因此不平行化、不改 traversal direction 或三輪次序。Shared-vertex normals、seam closure、bounds reduction、edge-shadow bins 也維持既有順序；不因「看似每個 vertex」就視作無相依工作。
- 已更新 `IMPLEMENT_DETAIL.md` §14.31、`IMPLEMENT_PLAN.md` §27、`SILK_REF.md` §14.31，記錄 dependency proof、profiling 與驗收閘門。

### 驗證狀態與待辦
- Source／test／docs 已提交至目前 branch；比較起始 HEAD，branch 現在包含兩個 source/test commits 及文件更新。新增 source regression 尚未執行。
- 本執行環境無法啟動目標 MSYS2 UCRT64／Windows toolchain，亦無 D3D11.1 runtime／目標 GPU；本輪沒有執行 `scripts/build.sh debug`、`scripts/build.sh release`、`make test`、shader checker、PE audit 或實機比較。未宣稱 build／test／performance PASS。
- 下一次需在目標機重跑上述 build／test；再以相同 StockingPose trajectory 比較 Debug collision scope、Release frame pacing、`skirt.render_flush`、`skirt.render_upload` 與實際掉幀／畫面。若精確 state comparison 失敗，先停用此 range 路徑並追查資料競爭／未察覺的 shared dependency，不可繼續侵略性優化。
- 下一個功能切片仍是 source-faithful `body.rotation.z`、`body.position.x`、`updateMatrixWorld(true)` 的完整 body transform；必須一次涵蓋 renderer、skin／hosiery、picker、world-space drag anchor／plane、body quaternion、yarn-shadow light matrix 與 dirty generation，不能只轉 mesh。完整 skirt wool material、其餘 acceptance 與 Stage 3A／3B／4 仍未完成。

## 28. 2026-12-20 Windows legacy identifier collision、實機回報與優化閘門

### 使用者本輪回報
- 使用者口頭表示 Debug／Release 掉幀都有改善，但仍有輕微掉幀；Release 主觀感受較佳。本輪沒有新實機圖片，因此不記錄任何圖片觀察，也不把主觀感受視為量測結果。

### debug.log 可支持的結論
- 最新可讀 tests/debug.log 記錄 2,379 frames、3 個 background workers 加 caller thread，以及 D3D Feature Level 11_1。
- CPU scopes 平均：simulation.fixed_step_batch 41.5968 ms；skirt.render_flush 21.5670 ms；skirt.fixed_step 7.4563 ms；stocking.fixed_step 4.0768 ms；stocking.derived_data 9.9585 ms；skirt.render_upload 1.4897 ms。
- scopes 有巢狀關係，不可相加；它們不是 GPU timestamps、完整 frame time 或 dropped-frame counter。該 log 沒有 skirt.fixed.collision_projection，也沒有 Release timing，故不能評估最新 collision range 的性能，亦不能以此證明 Release 比 Debug 好。
- tests/compile.log 含 Debug／Release build、3,258,510 assertions、jobs tests、SM5.0 shader compile 與 PE audit，但它的 source snapshot 早於 collision range 新增及本輪命名修正，不能視為目前 HEAD 的 PASS。

### 本輪實作
- src/skirt.c：將 silk_skirt_separate_panels 的 near 局部變數改為 column_reference_angle；僅改名，不改數值、計算、rounding、迴圈或資料布局。
- docs/NAMING_CONVENTIONS.md §2.3.1：新增 Windows SDK／compiler legacy compatibility identifier 規則。專案自有 identifier 不使用裸 near／far；不以 #undef 或 include order 作修補。註解和字串不受此限制。
- docs/IMPLEMENT_DETAIL.md §14.32、docs/IMPLEMENT_PLAN.md §28：記錄 macro collision 背景、性能判讀及驗收閘門。
- docs/SILK_REF.md §14.32：把 silk.html 的 body rotation／translation／world-matrix 來源與 Native 受影響模組列為下一功能切片索引；明確標記尚未實作。
- 本輪沒有新增 solver／GPU／renderer 優化，也沒有直接移植 native-d3d11-foundation 原始碼。

### Commit 核對與命名問題
- af185881fc04390da76cf84dacacffa6d8a23465 在 src/skirt.c 新增 debug.h include；src/debug.h 包含 windows.h。與同一 translation unit 內原有 near 識別字構成 Windows compatibility macro collision 風險。
- 檢查目前可讀 branch commit history，未找到明確標示 near／far 修正的 commit；在修正前的目前 branch source 仍看得到 near 宣告。故不能聲稱使用者手動修正已出現在該 branch 的 commit history；本輪已提交具體改名。
- src/renderer_pick.h 中 camera near/far 是一般註解，不是識別字，刻意保留。

### 優化決策與下一步
- 暫停擴大侵略性優化。先在目標 MSYS2 UCRT64／Windows 環境執行 scripts/build.sh debug、scripts/build.sh release、make test，再用相同拖曳／release trajectory 收集 Debug 的 collision projection scope 與 Release 的 frame pacing、flush／upload 數據。
- 只有 serial／parallel exact-state regression 通過，且端到端 Release frame pacing 有可重複改善，才擴大 CPU parallelization。維持 in-place PBD edge traversal、shared-data reductions 及 D3D11 immediate-context renderer-thread ownership。
- 下一個功能切片是 silk.html 的 body.rotation.z、body.position.x、updateMatrixWorld(true) 完整 transform；需一起完成 camera-relative picking、world-space drag anchor／plane、solver local chart、所有相關 rendering／normal／lighting 及 yarn-shadow matrix／dirty key。不得只旋轉 mesh。
- 本次執行環境沒有目標 Windows／UCRT64／D3D11.1 runtime，未執行 build、make test、shader checker 或實機 benchmark；Stage 3A／3B／4 仍未完成。

## 29. 2026-12-20 latest人工 logs 與 body-group transform source integration

### 最新人工測試 snapshot（在本節 source changes 之前）
- 使用者補上的 log commit：71882b2c2cc5d6fa6cd7e4402852aabb32e870bd。依 WORK_PROMPT §測試紀錄信任原則，視為該 snapshot 的最新人工結果；不因缺少 source hash 降格其可信度。
- tests/compile.log（176 lines）記錄 scripts/build.sh debug 與 release：兩種模式的 math/profile/geometry/skirt tests 均通過，各 3,258,511 assertions；jobs tests 通過，記錄 1 range in parallel、serial fallback 與 failure barrier；solid、hosiery、hosiery_shadow、skin 的 VS／PS 六/八個 SM5.0 entrypoints 均由 shader_checker／D3DCompile 編譯；Debug／Release application package 與 PE import audit 完成。PE audit 顯示無 MSYS2／MinGW runtime DLL、正式 app 無 D3DCompiler dependency，build-time shader_checker 不打包。
- tests/debug.log（197 lines）記錄 887 frames、3 background workers plus caller、D3D Feature Level 11_1、正常 shutdown summary，沒有記錄 fatal error。CPU scope 平均：simulation.fixed_step_batch 50.2063 ms；skirt.render_flush 20.9772 ms；skirt.fixed_step 6.9133 ms；skirt.fixed.collision_projection 0.4576 ms（每次同步 dispatch scope，n=13,659）；skirt.render_upload 1.4626 ms；stocking.fixed_step 4.0527 ms；stocking.derived_data 10.0797 ms；stocking.render_upload 2.5375 ms；renderer.diagnostic_pass 0.4558 ms。
- scopes 有巢狀關係：collision_projection 是 skirt.fixed_step 內部；skirt／stocking fixed-step scopes 又位於 simulation.fixed_step_batch 內，不可相加。全部是 CPU QPC scopes，不是 GPU timestamps、完整 frame time 或 dropped-frame counter。collision projection 的 cumulative 6,251.0133 ms 約為 skirt.fixed_step cumulative 30,135.0038 ms 的 20.7%；這是同一份 log 的 scope ratio，不代表 A/B 性能增益。該 log 沒有 Release timing，不能量化 Debug／Release 差異。
- 這組人工結果涵蓋 near→column_reference_angle rename、collision range source／regression，以及當時已有的原有 shader／renderer snapshot。它不能涵蓋以下 §29 新增的 body transform C/HLSL/test source；不可把 3,258,511 assertion 或既有 SM5.0 shader compile PASS 延伸至本節之後的 source。

### Near macro collision
- 使用者已補上先前漏傳的 near 修正；目前 src/skirt.c 的 silk_skirt_separate_panels 使用 column_reference_angle，裸 near identifier 已不在該 translation unit。新 tests/compile.log 的 Debug／Release build 證明該命名修正已在該 snapshot 成功編譯。
- docs/NAMING_CONVENTIONS.md §2.3.1 已記錄 Windows SDK／compiler compatibility identifier 避用規則。near／far 在此是 legacy compatibility macro collision，不是現代 C 標準保留字；不以 #undef 或 include order 修補。

### 最新 profiling decision
- Collision projection 現有實機 scope avg 0.4576 ms／range callback、n=13,659；skirt.fixed_step avg 6.9133 ms，skirt.render_flush avg 20.9772 ms，stocking.derived_data avg 10.0797 ms，simulation.fixed_step_batch avg 50.2063 ms。
- Collision range 已有新人工 log 與測試 snapshot 支持，保留目前 disjoint-node partition；但未有同 trajectory 的 pre/post pair，不能把 timing 差額歸因於該優化。render_flush／derived_data 仍有顯著 CPU cost。尚無 Release timing，故暫不擴大 in-place PBD／shared reduction parallelization 或 GPU migration；先驗證本節 body transform integration，再以相同 trajectory 量測。

### 本節 source integration
- Added SilkBodyTransform (Z rotation + world-X translation), validated point/vector local↔world transforms, row-vector matrix construction and body*MVP composition in src/silk_types.h／src/silk_math.h／src/math.c.
- src/main.c reads SilkBodyPose reflex balance and SilkBodySwing offset, computes the source body.rotation.z／body.position.x formula, updates once per display frame after fixed-step／derived uploads and before draw.
- src/renderer_pick.c inverse-transforms world pointer rays to local CPU geometry; pick.position stays local. src/stocking.c／src/win32_app.c use world-space drag anchor／camera plane and convert drag target back to local solver space.
- src/renderer.c／.h applies one body-composed MVP to all body-owned meshes, rotates Solid／Skin shading normals for world lighting and transforms HOSIERY view／light vectors into local space. Camera controls and CPU geometry／solver／collider／patch ownership remain unchanged.
- Yarn-shadow caster／receiver and light matrix remain body-local. The world light direction is inverse-transformed into body space; cache refresh follows HTML squared direction threshold 0.000018 or stocking geometry version change. Translation alone does not refresh local shadow map. Added Debug CPU scope renderer.yarn_shadow_update.
- C/HLSL cbuffer layouts now align: Solid 144 bytes (mvp+body_rotation+tint), Skin 224 bytes (mvp+yarn_light_matrix+body_rotation+view_direction+skin_parameters). C offsetof／sizeof static assertions match HLSL row_major declarations and CreateBuffer uses sizeof. Updated docs/D3D_11_1_OPT_GUIDE.
- tests/math_test.c adds body point/vector round-trip, matrix／MVP composition, inverse-ray picker, transformed drag-anchor／local-target and failure-atomicity regression source. Not executed in this session.

### Recursive impact and current validation
- No new D3D11 resource／COM owner or cleanup path. Existing resource lifetimes, immediate-context renderer-thread ownership, swap chain／RTV, camera rotate／pan／zoom functions, fixed-step order, collision／PBD schedule, skirt render flush, stocking derived-data ownership and local solver coordinates are preserved.
- Current branch source HEAD at the start of documentation update was 37646a582025afe4bf7d3af729d33948c9f1fbc2. Body-transform C/HLSL/tests commits are newer than the supplied logs; this session did not run target MSYS2 UCRT64 compiler, scripts/build.sh debug/release, make test, shader_checker, PE audit or Windows D3D11.1 runtime. Therefore current transform source is **implemented at source level but not build/test/runtime verified**.
- Next gate: on target UCRT64, run scripts/build.sh debug, scripts/build.sh release and make test; confirm new 144／224-byte C/HLSL buffer ABIs and all transform regressions; then run FL 11_1 drag/pick／camera／lighting／yarn-shadow scenario and collect updated Debug+Release logs. A visual capture is needed to judge transformed silhouette/lighting, not for pure compile/math assertions.
- Stage 3A／3B／4 are not complete; no screenshot or performance improvement claim is made for this new body transform slice.


## 30. 2026-12-20 renderer math declaration repair and HLSL optimization decision

### 編譯錯誤修正（source-level；target build pending）
- 使用者回報的四個 implicit-declaration errors 均來自 `src/renderer.c` 呼叫 math API，卻未直接 include 宣告該 API 的 `src/silk_math.h`。四個 prototypes 已存在於該 header，實作位於 `src/math.c`；並非缺少函式或 shader entrypoint。
- `src/renderer.c` 現已在 `#include "renderer.h"` 後加入 `#include "silk_math.h"`。未複製宣告、未新增 extern、未改動 math 函式、矩陣／座標公式、constant-buffer ABI、renderer resource ownership 或執行順序。
- 修正 commit：243886b7ac7f52057e401a3f9b63a6514c8efb7a（source blob af726bbe2ac47e40fbc11df890aa02fdc4b842ee）。靜態 source audit 確認 renderer.c 使用的 silk_math_* 名稱均在 silk_math.h 有宣告。
- 本執行環境無法啟動目標 MSYS2 UCRT64／Windows SDK／D3D11.1 runtime／FXC；GitHub repository 無法 clone 到可執行建置的本機環境。因此尚未執行 `scripts/build.sh debug`、`scripts/build.sh release`、`make test`、shader checker、PE audit 或實機 runtime。**不能宣稱四個 compiler errors 已由目標 compiler 驗證消失**；須在目標 UCRT64 重建，並以實際新 log 證明。
- 使用者本輪提供的 compile diagnostics 不構成 compile.log；沒有偽造或更新 tests/compile.log／tests/debug.log。上節記錄的人工 log snapshot 71882b2... 早於 body-transform integration 和本次 include fix，不能當成本次驗證。

### HLSL 優化判斷
- 本 branch 的 `tests/shader_checker.c` 已用 `D3DCOMPILE_OPTIMIZATION_LEVEL3`（/O3）編譯 shader。Microsoft Learn 的 **D3DCOMPILE Constants** 說明 /O3 是 compiler 的最高優化等級，適用於效能優先的 final build；它不表示產生的 DXBC 已是特定 GPU 的最佳 ISA，也不證明 runtime GPU cost 已下降。來源：https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/d3dcompile-constants（頁面標示 last updated 2022-02-13）。
- 現有 `skin.hlsl` 有多組 skin-map samples、derivative-based texture slopes 與 per-leg weighted 3×3 yarn-shadow PCF；`hosiery.hlsl` 有 knit/noise、`ddx`／`ddy`／`fwidth` footprint filtering、tangent-frame reconstruction 與 anisotropic reflection。它們是待 profiling 的候選熱點，不是已證明瓶頸。把 derivative/filtering 從 PS 移到 VS／CS、減少 PCF taps、降低材質取樣或合併 material path，都可能改變 minification、yarn silhouette、contact shadow 或視覺響應；不可先行當成等價優化。
- 目前 renderer／debug source 沒有 D3D11 timestamp/disjoint query ring；既有 debug.log 只有 CPU QPC scope。Microsoft Learn 的 **D3D11_QUERY enumeration** 明確要求 timestamp 差值置於 timestamp-disjoint query 內，且用 disjoint 頻率換算秒數；該 query 用於判定 timestamp 是否可靠。來源：https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ne-d3d11-d3d11_query（頁面標示 last updated 2022-07-27）。所以現有 log 不能用來比較 skin／hosiery shader GPU cost。
- **本輪決策：暫不侵略性修改現有 HLSL。**先讓目前 body transform／144-byte Solid CB／224-byte Skin CB 等 ABI 變更連同本次 include fix，通過 Debug／Release build、math/jobs tests、SM5.0 shader check、PE audit 與 FL 11_1 runtime。其後增加非阻塞 timestamp/disjoint ring，按 skin、hosiery、yarn-shadow 等 pass 量測 GPU time，再選一個局部候選；需同時比較固定場景的 pixel output、shadow／blend 結果、CPU submission、GPU time 與 end-to-end frame pacing。保留 current source 和 CPU reference 以便回退。

### 文件同步及當前狀態
- 已修正 `docs/IMPLEMENT_DETAIL.md`：§7.9 yarn-shadow local-light／dirty condition；§4.1 與 §8.2.3 settling re-grab／world-body-local picker & drag；§8.2.6 body-transform update、skin／hosiery／shadow pass；§8.2.7 移除不存在的 query-profiler shutdown 說法。
- 已修正 `docs/IMPLEMENT_PLAN.md`：§10 input／stage status、§12.1 runtime flow、body transform／shadow dirty node、GPU query 未實作狀態；新增 §30 優化閘門。
- 已修正 `docs/SILK_REF.md` §14.9，使 current region routing／captured-hit re-grab／body transform／skin and transparent hosiery source status 不再沿用舊 identity／opaque-only 記述。
- HLSL／shader checker／GPU resource 本輪均未修改；沒有移植或大段複製 native-d3d11-foundation 的程式碼。Stage 3A／3B／4 目前是 source integration，target build／runtime acceptance pending；不標示 complete。
- 下一個必要切片是目標 UCRT64 Debug／Release build、`make test`、SM5.0 shader check、PE audit；修正實際產生的新錯誤後，再驗證 FL 11_1 transform-aware pick／drag、camera non-regression、skin／hosiery／yarn-shadow、sRGB／alpha blend。此驗收前不開始 HLSL invasive optimization。

## 31. 2026-12-20 Debug GPU timestamp profiler 與最新驗收狀態

### 最新人工測試紀錄與本次實機口述

- 最新人工 log commit：`585e5a2c22442108e96ad1c873659382199862d6`（`test log`）。其 parent source 已包含 body-group transform、Solid 144-byte／Skin 224-byte CB ABI 與 `src/renderer.c` 對 `src/silk_math.h` 的 direct include fix；從 `243886b7ac7f52057e401a3f9b63a6514c8efb7a` 到 log commit 之間沒有新的 C／HLSL source 修改。因此，該 log 是上述 source snapshot 的最新人工 build/runtime 紀錄，不應再標成早於 body transform。
- `tests/compile.log`：Debug／Release `scripts/build.sh` 均成功；兩種模式 math/profile/geometry/skirt tests 各 `3,258,546 assertions`；jobs test pass；Solid／Hosiery／Hosiery-shadow／Skin 的 SM5.0 VS／PS entrypoints compile；package／PE import audit pass。正式 application 沒有 D3DCompiler runtime dependency，沒有 MSYS2／MinGW runtime DLL import，build-time shader checker 未打包。
- `tests/debug.log`：1,541 frames、3 background workers plus caller、D3D Feature Level 11_1、正常 renderer／scene cleanup 與 shutdown summary。CPU QPC averages：`simulation.fixed_step_batch` 35.8812 ms；`skirt.render_flush` 21.5536 ms；`skirt.fixed_step` 6.7626 ms；`stocking.fixed_step` 3.9425 ms；`stocking.derived_data` 9.7462 ms；`skirt.fixed.collision_projection` 0.4364 ms；`renderer.yarn_shadow_update` 0.0483 ms；`renderer.diagnostic_pass` 0.8216 ms。
- CPU scopes 有巢狀關係，不可相加；`renderer.diagnostic_pass` 是 CPU QPC scope，不能視為 GPU pass time、完整 frame time 或 FPS。該 log 沒有 GPU query metrics，也沒有 dropped-frame counter。
- 使用者本次口述實機測試：Debug／Release 的光照、絲襪拖曳、姿勢改變及相機旋轉均正常。這是本次使用者提供的 runtime 結果；沒有新截圖。掉幀依使用者要求暫不列為本輪優化目標。

### Source changes

- `0242306b4cfd9dc3e2c7c12c31c564de4e9ebf02`：`src/renderer.h`／`src/renderer.c` 新增 Debug-only 8-slot GPU query ring；每 slot 具 1 個 timestamp-disjoint query 與 scene／yarn-shadow timestamp pairs。`src/debug.h`／`src/debug.c` 新增 GPU metrics、dropped／error counters 與 shutdown summary。
- Ring 在每個有效 render frame 最多 Begin／End 一次 disjoint query；至少延後 3 frames 才開始 poll，每次 frame 最多 poll oldest slot 一次。`GetData` 使用 `D3D11_ASYNC_GETDATA_DONOTFLUSH`，`S_FALSE` 保留 slot；不 busy-loop、不 Flush、不同步等待。Disjoint／Frequency=0、ring full、失敗 frame 與 shutdown 未完成 slot 計為 dropped。
- `renderer.scene_draw_gpu` 包含 back-buffer clear、opaque／skin／hosiery draws，排除 yarn-shadow caster 與 `Present`；`renderer.yarn_shadow_gpu` 只在 dirty yarn-shadow caster pass 實際重繪時記錄。它們不是 full frame time／FPS，也不能與 CPU QPC scopes 相加。
- `54127ea6f2181c1796a18c5c07216fc60207d327`：source review 發現初版 instrumentation 在 5 個原本沒有 braces 的 failure `if` 插入額外敘述，會改變 `return 0` 的條件作用域。已將 abort hook／return 放回原條件 block：yarn-shadow update、三個 view／light vector transforms、skin draw。此 control-flow correction 已提交；仍待 target compiler 驗證。

### Recursive impact review

- Query COM objects 由 renderer 擁有，總計 8 slots × 每 slot 5 queries；只由 renderer-owning immediate-context thread 建立、Begin／End／GetData／release。CPU workers 不接觸 D3D context。
- Renderer destroy 在 `ClearState` 後釋放 query COM owners，再釋放既有 renderer resources／context／device；partial query creation failure 會走同一 cleanup。Query support failure 只停用 profiler，不中止 renderer initialization；GetData error 停用後續 poll。Shutdown 不等待最後一批未完成 query。
- 沒有修改 HLSL／CSO／shader compiler flags、material constant buffers、shader resource slots、透明 blend/depth state、white diagnostic clear、camera／input、body transform、CPU solver／fixed-step／jobs scheduling、dynamic VB update 或 draw order。沒有複製 foundation branch renderer／shader 原始碼。

### Validation boundary and next gate

- 新 profiler source commits `0242306...` 與 `54127...` 晚於 `585e5a2` 人工 log。此環境沒有 MSYS2 UCRT64／MinGW-w64 Windows toolchain、Windows SDK／D3D11 headers/runtime 或目標 GPU，未執行 `scripts/build.sh debug`、`scripts/build.sh release`、`make test`、shader checker、PE audit 或實機 query readback。因此目前只能標示 source-integrated；不能宣稱新 profiler 已編譯、查詢可用或已有 GPU 數值。
- 下一輪於目標機重跑 Debug／Release build、`make test`、shader checker／package／PE audit；再 Debug 啟動檢查 profiler initialized、`renderer.scene_draw_gpu`、dirty `renderer.yarn_shadow_gpu`、drop/error counters 與正常 shutdown。產生新人工 `tests/compile.log`／`tests/debug.log` 後，再根據 GPU timings 判斷 GPU bottleneck；沒有數據之前不改寫 shader。
- 不索取截圖：這個 instrumentation slice 的驗收重點是 compiler、query lifecycle、GPU summary 數值與 shutdown，不是新視覺內容。Stage 3A／3B／4 的完整 acceptance、skirt wool／pile material、以及 shader／CPU 優化採納均未因此自動完成。

## 32. 2026-12-20 D3D11 GPU query Begin／End interface pointer type 修正

### 根因與 source 修正
- 使用者提供的六個 compiler diagnostics 都指向 `ID3D11DeviceContext1_Begin／End`：C vtable wrapper 的第二參數要求 `ID3D11Asynchronous *`，呼叫端傳入 `ID3D11Query *`。Microsoft API 文件確認 `ID3D11Query` 繼承自 `ID3D11Asynchronous`，而 `Begin`／`End` 參數型別是後者。
- Source commit：`3284cde0b156bb571c3e3c5eff51914bb77fc02c`。在 `src/renderer.c` 的一個 disjoint `Begin` 與五個 `End` 呼叫處，明確將 query pointer 轉成 `(ID3D11Asynchronous *)`；這與同一 profiler 已使用的 `GetData` cast 一致。
- `SilkRendererGpuQuerySlot` 欄位、`CreateQuery` output 與 `ID3D11Query_Release` 仍維持 `ID3D11Query *`；不更改 COM ownership／reference count、slot state、query 建立／銷毀、Begin／End／GetData 時序或 GPU scope。

### 遞迴影響檢查
- 六處 Begin／End 引數型別已統一轉為基底 asynchronous interface；CreateQuery、GetData、Release 的介面使用方式分別維持正確。沒有改變 ring indexing、3-frame poll latency、DONOTFLUSH、disjoint frequency conversion、dropped/error accounting 或 shutdown cleanup。
- 沒有修改 HLSL／CSO、shader flags、constant-buffer ABI、resource bindings、render states／draw order、white diagnostic clear、camera／input、body transform、CPU solver／jobs 或 HTML source；沒有複製 `native-d3d11-foundation` 程式碼。
- `docs/IMPLEMENT_PLAN.md` 已更新 GPU profiler flow node 與 source-fix 狀態；`docs/IMPLEMENT_DETAIL.md` 補上 D3D11 base-interface type contract 與 Microsoft API references；`docs/SILK_REF.md` 修正 profiler section cross-reference。

### 驗證狀態
- 已完成 source-level exact-match check：原本六個不相容 Begin／End 呼叫均已改為明確基底介面轉型；現存 `GetData` casts、CreateQuery query type 與 Release query type 保持不變。
- 本執行環境無法 clone GitHub repository（DNS 無法解析 github.com），也沒有目標 MSYS2 UCRT64／MinGW-w64 Windows SDK／D3D11 headers/runtime；未執行 `scripts/build.sh debug`、`scripts/build.sh release`、`make test`、shader checker、PE audit 或 FL 11_1 query readback。故本次是 source-level compiler fix，不能宣稱已由目標 compiler 證明六個 diagnostics 消失。
- `tests/compile.log`／`tests/debug.log` 保持未修改；最新人工 snapshot `585e5a2c22442108e96ad1c873659382199862d6` 早於 profiler 與本次 type-fix source，不代表本次 PASS。該 snapshot 既有 Debug／Release build、3,258,546 math assertions、jobs test、SM5.0 shader compile、package／PE audit 與 1,541-frame FL 11_1 runtime 結果仍只適用其原始 source 範圍，且沒有 GPU timings。
- 下一驗收閘門：目標 UCRT64 重新執行 Debug／Release build、`make test`、shader checker／package／PE audit；Debug 實機確認 query initialization、scene／dirty shadow metrics、dropped／error counters 與正常 shutdown。純型別修正不需要截圖。


## 33. 2026-12-20 default skirt wool／pile material source integration

### 既有執行狀態與使用者回報

- 使用者本輪提供的最新狀態：Debug／Release 的畫面功能均正常。這是本次 skirt material source 修改前的基線，不能等同於新 wool／pile pass 的畫面驗收。
- 目前 repository 的 tests/compile.log 記錄 UCRT64 Debug／Release build、math/profile/geometry/skirt assertions（各 3,258,546）、jobs test、Solid／Hosiery／Hosiery-shadow／Skin SM5.0 shader compilation、package 與 PE import audit。
- 目前 tests/debug.log 記錄 D3D11 Feature Level 11_1、384 frames、GPU metrics 2 labels、gpu_dropped=3、gpu_query_errors=0；renderer.scene_draw_gpu n=381 average=18.1370 ms，renderer.yarn_shadow_gpu n=230 average=0.8074 ms。兩者分別排除 yarn-shadow／Present，以及只記錄 dirty caster redraw；不是完整 frame time 或 FPS。
- 上述 log 沒有本輪 skirt shader／wool test source；因此仍是 pre-change baseline。未竄改或補寫 tests/compile.log、tests/debug.log。

### 本輪已新增 source

- src/wool.h／src/wool.c：新增 512×512 RGBA8 brushed-wool generator，LCG seed 13259、17,500 strokes、末段 1,250 raised fibres，保留來源 RNG 順序、periodic edge handling 與 coverage compositing。Quadratic curve 以 16 segments 近似，需實機視覺比對，不宣稱 Canvas pixel-exact。
- shaders/skirt.hlsl：新增 skirt_vs_main、skirt_pile_vs_main、skirt_ps_main、skirt_hem_ps_main、skirt_waistband_ps_main、skirt_pile_ps_main。沿用 IMPLEMENT_DETAIL §7.10.2 所列 flannel／ribbon／selvage／groove／pile shading；pile vertex normal offset 0.0048 model units。
- src/renderer.h／src/renderer.c：增加 112-byte SilkRendererSkirtConstants 與 offsetof／sizeof assertions、獨立 skirt input layout、wool texture／SRV／sampler、pile blend／depth state、六個 CSO loader 與 draws。Skirt outer／hem／waistband 分開 opaque passes；outer pile 是 alpha-blended、LESS_EQUAL、depth-write disabled overlay。
- Skirt outer／hem／waistband 使用既有 CPU geometry UV 建立 immutable slot-1 stream；slot-0 POSITION／NORMAL 與既有 mesh／index ownership 共用。原 skin-only UV buffer 成員重命名為共用 uv_vertex_buffer；skin 與 hosiery 自有 attributes 仍各自獨立。
- Makefile：納入 src/wool.c，新增 tests/wool_test.c target，新增六個 SM5.0 skirt CSO 產物；make test 會執行 deterministic/channel regression，package 依既有 shader staging 規則納入產物。
- renderer destroy 在 ClearState 後釋放新增 skirt COM owners；draw 完成解除 wool SRV binding。初始化失敗仍由既有 partial-initialization cleanup 管理。

### 遞迴影響檢查

- Skirt slots 8／9／10 從 solid diagnostic draw loop 排除並改由專用 material draws；body／briefs diagnostic、skin、hosiery transparent passes 保留。新的 view／key／fill vectors 轉為 body-local，MVP 使用目前 body-composed camera matrix。
- 未修改 camera／input、CPU skirt solver／fixed-step、mesh flush／picker ownership、stocking solver、skin／hosiery HLSL、yarn-shadow cache／GPU profiler schedule、worker pool 或 silk.html。白色 diagnostic background 保留。
- Wool texture 只在初始化產生一次，renderer immediate context 操作仍由 renderer owner thread執行；CPU worker 不接觸 D3D11 context。新增資源都有對應 release 路徑。
- source audit 發現過 wool test channel rename 不一致，已整份重寫 tests/wool_test.c 並回讀核對；但仍未實際執行測試。

### 驗證邊界與下一步

- 目前工作環境沒有 MSYS2 UCRT64／MinGW-w64、Windows SDK／D3D11 runtime 或可用 HLSL compiler；沒有執行 scripts/build.sh debug、scripts/build.sh release、make test、skirt shader checker、package／PE audit 或 D3D11.1 runtime。可查 GitHub Actions commit runs 亦沒有提供本輪測試結果。
- 因此本輪狀態只能標示為 source integration；不能宣稱 C build、HLSL compile、wool_test、package、D3D11 runtime 或畫面驗收通過。既有人工 logs 保持不變。
- 目標機需依序執行 Debug／Release build、make test、六個 skirt SM5.0 shader entries、package／PE audit，再以 D3D11.1 實機檢查 wool tile orientation／mip、flannel appearance、pile silhouette／z-fighting、hem／waistband、skirt dynamics，並重測 HOSIERY／skin／camera non-regression。Stage 3A／Stage 4 不得因 source integration 而標 complete。


## 34. 2026-12-20 modalBriefs knitted material source integration

### 既有實機與 log baseline

- 使用者本輪最新回報：Debug／Release 的所有畫面功能正常。該實機結果早於本節 briefs shader／pass，不用來宣稱新增材質已經驗收。
- 現有 `tests/compile.log`／`tests/debug.log` 位於本輪 material source 前的 source HEAD `e6eabdfadcc14c162d06b14f78c075dee8b60d0d`。Compile log 記錄 Debug／Release build 成功；兩模式 math/profile/geometry/skirt regression 各 3,258,546 assertions；jobs tests pass；wool_test deterministic 512×512 RGBA8、26,165 raised-fibre pixels、G channel [72,229]；六個 skirt SM5.0 entrypoints 在兩模式均編譯；package／PE audit pass，正式 app 無 MSYS2／MinGW runtime DLL 及 D3DCompiler runtime dependency。
- Debug log 記錄 D3D Feature Level 11_1、1,615 frames、13 CPU metrics、2 GPU metrics、gpu_dropped=4、gpu_query_errors=0；`renderer.scene_draw_gpu` n=1,611 avg=31.6669 ms，`renderer.yarn_shadow_gpu` n=1,057 avg=0.7783 ms。前者排除 yarn-shadow／Present，後者只記錄 dirty caster redraw；均不是 complete frame time 或 FPS。
- 這些資料只支援 log 對應的既有 source snapshot，沒有 briefs shader／CB；沒有修改或偽造兩份 log。

### 本節 source changes

- 新增 `shaders/briefs.hlsl`，含 `briefs_vs_main`／`briefs_ps_main`，將 HTML `modalBriefs` 的 pelvis azimuth knit、wale/course、marl、binding／stitch、lilac dye、world-space lighting、enclosure、seat cavity 與 skirt-edge hem light 移植成 SM5.0 HLSL。Pixel-footprint `fwidth` 只在 PS 使用。
- `src/renderer.h`／`src/renderer.c`：新增專屬 VS／PS／input layout／176-byte dynamic constant buffer owner。C ABI 為 MVP + body rotation + world-space view/key/fill；`offsetof`／`sizeof` assertions 與 HLSL row-major cbuffer 對齊。VS 將 local normal 轉成 world-space，對應 HTML 的 `vNormal=mat3(modelMatrix)*normal`；PS 使用 `-camera.forward` 與 HTML 固定 world-space lights，local position／UV 保持 source chart。
- Mesh slot 5 的 `scene->briefs` 新增 immutable UV stream，並自 solid diagnostic loop 排除；opaque no-cull／depth-write material draw 排在 pelvic saddle diagnostic 後、skirt material 前。沿用既有 192×1 skirt-edge SRV／sampler，draw 後解除 t0 SRV binding。
- 新增 briefs CB 在 renderer initialization 建立、draw 時 WRITE_DISCARD map、shutdown／partial failure 時 release。Skirt 的 112-byte `SilkRendererSkirtConstants` 不改；briefs 使用獨立 176-byte ABI。
- `Makefile` 加入 `briefs_vs.cso`／`briefs_ps.cso` shader outputs 與既有 D3DCompile checker rules，package 自動 staging；runtime 仍只載入 CSO。
- 修改規格文件：`IMPLEMENT_PLAN.md` Stage 3A／section 33、`IMPLEMENT_DETAIL.md` §7.5.2 historical scope／§7.10.6／§7.10.7／§11、`SILK_REF.md` §14.6.4 與 native source quick index。未修改白色 diagnostic background、silk.html、geometry／picker／camera／solver、skin／hosiery shader、yarn-shadow、CPU workers 或 GPU profiler。

### 遞迴影響檢查

- HLSL POSITION／NORMAL／TEXCOORD semantics 與兩個 input slots 相符；176-byte cbuffer offsets／size、world normal／view／light space、Draw order、slot exclusion、CB create／map／bind／release、edge SRV unbind、COM cleanup、Makefile output/package path 已完成 source-level exact-match／static check。
- Body rotation matrix 只作用於 normal（w=0），不把 translation 帶入方向；shader pattern／hem functions 仍讀 body-local position。這保留 HTML local yarn chart 與 world-space lighting/tangent frame 的座標分工。
- No changes to skirt 112-byte CB、skin／hosiery CB、shader compiler flags、D3D11 state ownership、immediate-context thread、geometry/index ownership、interaction、simulation 或 CPU worker scheduling。沒有整段複製 foundation branch renderer。

### 驗證邊界與下一步

- 本執行環境無法解析 github.com 以 clone／checkout repository，亦未具備可用的 Windows UCRT64／D3D11.1 target toolchain／GPU。此輪未執行新的 `scripts/build.sh debug`、`scripts/build.sh release`、`make test`、`briefs.hlsl` D3DCompile、package／PE audit 或 runtime／screenshot。
- 舊 tests logs 不涵蓋本節 changes，使用者的正常畫面回報亦是本節 changes 前的狀態。當前狀態僅為 source integration + static checks，不是 Debug／Release build PASS 或視覺 PASS。
- 本節是 §34 modalBriefs slice 當時的驗收紀錄；其兩個 briefs CSOs 已納入目前 16-entry compile.log，但本輪 §35 的三個 torso CSOs 不在該 log。最新驗收 gate 以 §35 為準：目標機須 build／test 19 個 shader outputs 並進行 D3D11.1 torso visual checks。

## 35. 2026-12-20 torso yoke／abdomen／pelvic saddle skin material source integration（當時 source-only 狀態；由 §36 最新 logs 更新）

### 使用者基線與人工 logs

- 使用者本輪回報：最新 Debug／Release 的所有畫面功能正常。這是本節 torso source changes 之前的實機基線；不延伸為新 torso materials 已通過實機驗收。
- 目前 repository 的 `tests/compile.log` 記錄 Debug／Release builds、math/profile/geometry/skirt 各 3,258,546 assertions、jobs／wool tests、package／PE import audit 成功；其中 shader checker 只有 16 個 entries（包含 briefs VS／PS），沒有本節新增的 torso VS／pelvic PS／abdomen PS。
- 目前 `tests/debug.log` 記錄 D3D11 Feature Level 11_1、386 frames、13 CPU／2 GPU metrics、gpu_dropped=3、gpu_query_errors=0，並完成 renderer 與 CPU scene cleanup。GPU scene_draw n=383、average=20.7332 ms；yarn-shadow n=256、average=0.7822 ms。兩者都是局部 scope，不是完整 frame time／FPS，且 log 早於本節 source changes。
- 以上人工 logs 未被修改；它們只證明 log 對應的舊 source snapshot。

### 本節 source changes

- `shaders/skin.hlsl` 新增 `torso_skin_vs_main`、`pelvic_skin_ps_main`、`abdomen_skin_ps_main` 三個 SM5.0 entrypoints，並抽出 `silk_skin_sample_surface`，重用 HTML skinAtUV／sampleSkin 的雙頻 dermis、pigment、grain、ridge、TBN 與 roughness 公式；ridge 改用 HLSL integer texel-offset overload，對應 GLSL `textureOffset` 的 selected-mip 語意。Yoke／pelvic saddle 共用 pelvic material；abdomen 保留 navel、inner fold 與 waistband concealment。
- Source review 發現 HTML torso tangent frame 使用已轉為 world-space 的 `vNormal`。已修正 torso VS 在輸出前以 body_rotation 轉 normal；PS 在 world-space 建立 tangent／bitangent；local position／UV／height 保持 source-local 語意。既有 leg skin VS／PS 未改。
- `src/renderer.h`／`src/renderer.c`：新增 12-byte immutable torso UV／height stream；yoke／saddle height 為 0，abdomen stream 逐 vertex 讀取 `scene->torso.height_above_band`，upload 前要求 pointer 非 null 且 count 與 abdomen vertex_count 完全相符，並檢查 UV／height finite values。新增 torso VS／兩個 PS／input layout owners，沿用 224-byte `SilkRendererSkinConstants`，不擴張 leg skin cbuffer。
- Renderer slots 0／4（yoke／pelvic saddle）在 leg skin 後、briefs 前繪製；slot 1（abdomen）在 skirt outer／hem／waistband／pile 後、hosiery 前繪製。三者從 solid diagnostic loop 排除；SRV t0–t3 draw 後 unbind；新增 buffer／shader／layout 均納入 partial-init／normal-shutdown cleanup。
- `Makefile` 新增 `torso_skin_vs.cso`、`pelvic_skin_ps.cso`、`abdomen_skin_ps.cso` 三個 SM5.0 outputs；目前完整 `SHADER_OUTPUTS` 已逐項核對為 19 個。Runtime 仍讀 executable-adjacent CSO，不新增 D3DCompiler runtime dependency。
- 更新 `IMPLEMENT_PLAN.md` §34／Stage 3A／pass order、`IMPLEMENT_DETAIL.md` §7.5.2／§7.10.8／§11、`SILK_REF.md` §14.6.4–§14.6.5／native quick index，以及本輪 `LAST_WORK_REPORT.md`。

### 遞迴影響檢查

- 檢查涵蓋 HTML yoke UV／pelvic saddle material reuse／abdomen UV、navelY=4.187 與 heightAboveBand；C／HLSL semantics、slot／stride／offset、224-byte CB reuse、world/local coordinate split、SRV bind／unbind、draw order、resource creation／release、Makefile output／package dependency。
- 沒有改動 CPU geometry builder／scene ownership／picker／drag／camera／body-pose solver／skirt solver／HOSIERY／yarn-shadow／briefs／skirt shader ABI／CPU jobs／GPU profiler／white diagnostic clear；沒有整段複製 foundation branch renderer。
- 靜態回讀亦修正了 torso pipeline log 的換行 escape。以上為 source-level review，不是 target compiler 或 D3D11 runtime 證據。

### 驗證狀態與下一步

- 本環境沒有 MSYS2 UCRT64／MinGW-w64、Windows SDK／D3D11 runtime、D3DCompile shader checker 或 GPU；目前只有通用 clang，且未有本地 repository checkout。故未執行本節後的 Debug／Release build、`make test`、19 個 SM5.0 entries、package／PE audit、D3D11.1 runtime、Debug layer 或視覺驗收。
- 舊 compile.log 僅列出 16 個 shaders；舊 debug.log 及使用者的正常畫面回報皆早於本節變更。不得以它們聲稱新增 torso materials 已 PASS。Logs 保持原樣。
- 下一 gate：目標 UCRT64 pull 最新 branch 後執行 Debug／Release build、`make test`、完整 19 個 SM5.0 outputs 與 package／PE audit；再以 D3D11.1 實機檢查 yoke／saddle seam、abdomen navel、waistband concealment、body Z rotation 下 world-space tangent／lighting，並重測 briefs／skirt／hosiery、camera／picker／drag。Stage 3A／correctness freeze 仍未完成。


## 36. 2026-12-20 latest integrated build／runtime／profiling status

### Latest branch and logs
- Test-log snapshot commit: `4db86e474263f5e25485b8540e4d0bd061434ba3` (`test log`). This is the manual log snapshot; later source／script policy changes are documented in §37, and this log commit itself does not modify C／HLSL source.
- `tests/compile.log` records `scripts/build.sh debug` and `scripts/build.sh release`. Both configurations record math/profile/geometry/skirt tests at 3,258,546 assertions; jobs regression passes parallel range／serial fallback／failure-barrier checks; wool_test prints deterministic 512×512 RGBA8 output with 26,165 raised-fibre pixels and green-channel range [72,229].
- 19 SM5.0 shader entrypoints are compiled under each configuration (38 compilation records total): solid (2), hosiery (2), hosiery shadow (2), skin (2), torso/pelvic/abdomen skin (3), skirt/hem/waistband/pile (6), briefs (2). Both configuration sections include package／PE audit: no MSYS2／MinGW runtime DLL imports in the application, no D3DCompiler runtime dependency in the application, and the build-time shader_checker is not packaged.
- The log records regression targets invoked by the former build scripts; it does not show a separate shell command `make test`. §37 changes the Debug script to invoke the `test` target automatically and removes that target from Release.

### Latest Debug runtime and user visual report
- `tests/debug.log` records D3D11 Feature Level 11_1; three background workers plus caller; initialization of the Debug-only 8-slot GPU timestamp profiler; loading/creation of the skin photo／dermis／grain pipeline, torso yoke／pelvic saddle／abdomen pipelines, modalBriefs knit pipeline, skirt wool／pile passes, HOSIERY transparent pipeline, and two 1024×1024 hosiery yarn-shadow targets; upload of 11 CPU meshes with torso UV／height streams.
- Interaction events include ordinary left/right stocking patches, rise patches, release/settling, captured-hit re-grab, background orbit ownership and consumed skirt-region input. Shutdown completed renderer cleanup and CPU scene cleanup, with one summary: 1,158 frames, 13 CPU metrics, 2 GPU metrics, 4 dropped queries, 0 query errors.
- User explicitly reports all visual functions in the latest Debug／Release builds are normal. No new original PNGs were attached; this is recorded as a user-reported visual smoke test, not as pixel-diff or per-material visual-equivalence evidence.

### Profiling and interpretation
- CPU QPC averages in this Debug trace: `skirt.fixed.collision_projection` 0.4055 ms; `simulation.fixed_step_batch` 46.9251 ms; `skirt.render_flush` 19.5520 ms; `skirt.render_upload` 1.3842 ms; `renderer.yarn_shadow_update` 0.1233 ms; `renderer.diagnostic_pass` 0.4730 ms; `skirt.contact_clear` 0.0054 ms; `body.swing.fixed_step` 0.0007 ms; `skirt.fixed_step` 6.5381 ms; `stocking.fixed_step` 3.7977 ms; `stocking.derived_data` 9.5576 ms; `stocking.render_upload` 2.3581 ms.
- GPU timestamp averages: `renderer.scene_draw_gpu` n=1,154／23.6430 ms; `renderer.yarn_shadow_gpu` n=938／0.7774 ms. Scene draw includes backbuffer clear and scene material draws, excludes yarn-shadow caster and Present; yarn-shadow records only actual dirty caster redraws. Neither is complete frame time／FPS. CPU scopes are nested and must not be added together or to GPU scopes.
- Only one Debug trace is available here; there is no Release runtime timing, same-trajectory pre/post A/B, per-material GPU breakdown, or clean frame-time benchmark. Collision projection is much smaller than skirt flush／stocking derived-data in this trace, but this does not prove a speedup or authorize more parallelism. Scene-draw time aggregates multiple passes and does not identify a specific shader bottleneck.

### Updated acceptance boundary
- The previous §35 statements that the available logs contained only 16 shader entries and pre-dated torso／briefs／skirt materials are historical and superseded by this section. The current logs provide build／test／shader／package evidence for the integrated 19-entrypoint source and a Debug D3D11.1 runtime smoke. The user's latest visual report applies to the latest Debug／Release app.
- Stage 3A／3B／4 are not automatically marked complete: D3D11 debug-layer resource-hazard audit, fixed interaction trajectories with stepwise CPU state／contact／strain／normal comparisons, per-material pixel/reference acceptance, hardware／driver／scene baseline, and 120D physical sample calibration are not all represented in the logs.
- Stage 5 correctness baseline freeze remains the next gate; §37 now adds an initial serial／parallel fixed-step trajectory regression source, which still requires execution and does not complete the gate.
- At the time of §36, no C／HLSL／HTML source was changed in that documentation update.



## 37. 2026-12-20 Debug／Release test policy and fixed-step trajectory baseline

### Source and script changes
- `scripts/build.sh` commit `6a7fbc8cdaf866331691e79b6bd21ce08c8fb800`：
  - Debug：`DEBUG=1 OPT_LEVEL=-O3 TEST_OPT_LEVEL=-O2 test package verify`。Application 使用 `-O3` 並保留 `-g3`／`SILK_DEBUG`；regression executables 維持 `-O2`，並由此入口自動執行 `make test` target。
  - Release：`OPT_LEVEL=-O3 TEST_OPT_LEVEL=-O3 package verify`。不建置／執行 math、jobs、wool regression executables；`package` 仍依賴 `all` 與全部 runtime CSO，故 build-time `shader_checker` 仍會被建立並以 D3DCompile 預編譯所有必要 shader，之後照常 package／PE audit。
  - `Makefile`、shader HLSL flags、runtime app linkage、clean 路徑與手動維護的兩份 test logs 均未修改。 `TEST_OPT_LEVEL=-O3` 在 Release 僅供必要的 shader checker helper C compilation。
- `tests/math_test.c` commit `2c9c87249e96d1c63827017b5ebd90a6b16e1a6b` 新增 `silk_test_serial_parallel_pull_trajectory`。它分別以 caller-thread serial fallback 與兩個 background workers 建立 scene 並執行同一 ordinary-stocking target ramp、release settling、skirt recovery；每個 1/90 s fixed step 保存 stocking／patch+drag／body-swing／contact／skirt solver／render-derived state 的 digest，再逐步比較。主程式執行完既有 geometry／interaction regressions 後才切換 jobs pool，因此不改變既有 fixtures 的執行環境。
- 這個 fixture 驗證目前 CPU paths 的 serial／parallel 可重複性；它不是預先凍結的 HTML golden data、不是 mouse/camera 完整輸入重播，也不能單獨證明與 silk.html 的逐步數值等價。

### 文件同步
- `docs/WORK_PROMPT.txt` 明定 Debug 自動執行 regression、Release 跳過獨立 regression executables，以及兩組態 application `-O3` 的規則。
- `docs/IMPLEMENT_PLAN.md`／`docs/IMPLEMENT_DETAIL.md` 已同步更新 optimization profile、build/test 入口與 Stage 5 進度；Stage 5 僅列為進行中。
- `docs/SILK_REF.md` quick index、`docs/WORK_STATUS.md` §36／§37 與 `docs/LAST_WORK_REPORT.md` 同步目前 logs 和驗證界線。

### 影響與驗證界線
- 遞迴檢視的範圍包括 Makefile target graph（`package → all → SHADER_OUTPUTS → SHADER_CHECKER`）、19 個 runtime CSO 的依賴、PE audit、Debug-only instrumentation、Release runtime query exclusion、jobs pool shutdown/re-init、scene owner cleanup、fixed-step 更新順序與 per-frame skirt flush／stocking derived-data。未更動 solver／renderer／HLSL／HTML 的 production implementation；新 trajectory 邏輯只在 test executable。
- Trajectory replay 依 main 的 fixed-step 順序執行 contact clear → body swing → stocking solver/contact deposit → skirt solver；每個測試 frame 的 post-step 順序為 dirty skirt render flush → active stocking derived-data。Serial run 先關閉 pool；parallel run 再建立兩個 workers；每步分別比較六類 state digest。
- 本環境不能執行 MSYS2 UCRT64／MinGW-w64、Windows SDK／D3D11 或 D3DCompile，因此本輪沒有執行 `scripts/build.sh debug`、`scripts/build.sh release`、新 regression、19 個 shader compile、package／PE audit 或實機 runtime。現有 `tests/compile.log`／`tests/debug.log` 是本輪 source／script 修改前的人工紀錄；其中 Release regression PASS 屬舊政策，不能證明新 Release 行為；最新畫面正常是使用者對修改前 build 的回報。兩份 log 均未改寫。
- 下一步在目標 UCRT64 執行 `scripts/build.sh debug`（它會自動跑完整 `make test`）與 `scripts/build.sh release`；確認 Debug serial／parallel trajectory PASS、Release 無 regression executable 執行但所有 CSO／package／PE audit 成功。之後繼續 Stage 5：加入 HTML-reference 數值容差、完整 input trajectory 及必要的 hardware／driver／scene metadata；只有在 source／數值資料不足以回答特定視覺問題時才索取 §10.1 原始 screenshots。



## 38. 2026-12-20 skirt hem-edge profile single-owner upload

### Source changes
- `src/renderer.c` commit `8e52c5e2819f90e8015875180c958db8ba1078aa`：移除 `silk_renderer_build_edge_shadow_pixels` 的 renderer-side float binning。`silk_renderer_create_edge_shadow_resources` 與 `silk_renderer_update_edge_shadow` 改為接收 `const uint8_t *pixels`；初始化由 `scene->skirt_simulation.edge_shadow_rgba` 建立 texture，dirty skirt update 則用同一 bytes 呼叫 `UpdateSubresource`。
- `tests/math_test.c` commit `0b81fc580443bde81ac7cf597a2ffee6cebb9047`：skirt clean-flush regression 現在快照 192×1 RGBA edge profile；`dirty==0` 時再次呼叫 flush，要求 profile bytes 逐 byte 不變。既有 serial／parallel trajectory digest 亦已包含完整 edge profile bytes。
- Single authoritative producer：`silk_skirt_initialize` 初始建置 profile；`silk_skirt_flush_render_mesh` 只在 dirty 時由 `silk_skirt_update_edge_shadow` 更新 profile。Renderer 只負責建立／更新 GPU texture，不再從 render mesh 重新執行 576-segment／192-bin scan。

### SILK／dataflow核對與影響
- `docs/SILK_REF.md` §14.6.2／§14.8.4 的原始契約將 skirt hem edge profile 與 per-leg intact-yarn shadow 分開；edge texture 為 192×1 RGBA，供 hosiery／skin hem-light 使用。每腿 1024×1024 depth／coverage targets 不受本輪修改影響。
- `src/skirt.c` 原本已用 double precision、`SILK_SKIRT_HULL_CENTER_Z`、192-bin wrap 與最低 edge height 產生 profile；renderer 舊函式則以 float 再計算同一資訊。現在採用 CPU owner 的 bytes，避免重複工作與雙精度路徑不一致。Texture format `R8G8B8A8_UNORM`、U wrap、linear min/mag sampler、SRV／COM owner、shader bindings、draw order 與 dirty gating 均未改。
- Main ordering 不變：所有 fixed substeps 完成後先執行 dirty skirt flush；隨後 `silk_renderer_update_skirt_meshes` 更新 dynamic outer／hem VBs，並以相同 flush 產生的 edge bytes 更新 texture。初始 renderer resource creation 則使用 `silk_skirt_initialize` 已建立的 initial profile。
- 遞迴檢查包含 renderer init／partial failure／destroy 路徑、texture `initial_data.pSysMem` lifetime、`UpdateSubresource` row pitch（192×4）、scene validity gate、dirty flush order、skin／briefs／hosiery hem-light SRV／sampler consumers，以及 `FLT_MAX` 仍被其他 texture sampler 的 `MaxLOD` 使用。沒有修改 HLSL／CSO、Makefile、solver ownership 或 D3D11 immediate-context thread policy。

### 驗證界線
- Source references 已更新：`docs/IMPLEMENT_DETAIL.md` §5.6／§7.1.1／§8.2.6、`docs/SILK_REF.md` renderer map／§14.35、`docs/IMPLEMENT_PLAN.md` §8.2。
- 新 regression source 尚未執行。此環境沒有 MSYS2 UCRT64／MinGW-w64、Windows SDK／D3D11 runtime 或 D3DCompile，因此未執行 Debug／Release build、`make test`、19 個 shader compile、package／PE audit、D3D11 debug layer 或 runtime pixel comparison。現有 `tests/compile.log`／`tests/debug.log` 保持原樣，且不覆蓋本節 source changes。
- 預期收益是移除 dirty skirt 更新時 renderer 重複的 edge-profile CPU scan；目前沒有 timing／pixel data，不能宣稱已量得 speedup 或 visual equivalence。下一個目標 UCRT64 acceptance 應由 `scripts/build.sh debug` 自動執行 regression，再執行 `scripts/build.sh release`，並於實機確認 skirt／hem edge attenuation、hosiery／skin hem-light 無回歸。

## 39. 2026-12-20 camera API trajectory regression；current manual logs reconciliation

- 起始 branch HEAD：e02ddcb4d80cb3322b0ba1def07adc1d157e2574。HEAD 的 e02ddcb commit parent 為 140ba629，變更檔案只有 tests/compile.log 與 tests/debug.log；因此這兩份現有 logs 是 source／script 文件更新之後再提交的更新快照，應覆蓋 §36–§38 當時所寫的待驗證狀態。
- 最新 compile log 的具體 PASS 與 debug summary／GPU scopes 已列於本文件上方「目前狀態」。特別注意實際 shutdown summary 為 638 frames，並非舊報告記載的 957／1,158；math assertion count 為 3,259,226，並非 3,258,546。
- 新增 silk_test_camera_input_trajectory，將 camera rotate／zoom／pan／MVP 的既有分開測試提升為一條 deterministic 操作序列。Zoom helper 用舊／新 view-plane anchor 比較；pan helper 由操作前 basis 和 zoom 後 orthographic height 獨立算出預期 focus；最後檢查 focus 經 row-vector orthographic MVP 落於 NDC 中心。多個 viewport width／height 用來覆蓋 resize 後 pixel scale／anchor 計算。
- Test-only change；production camera／Win32 input owner／renderer／solver／HLSL／Makefile／logs 不變。新 fixture 尚未進入現存 manual compile.log，因此未宣稱 PASS。由於環境無 UCRT64／Windows SDK／D3D11 runtime，本輪未執行 build 或 native test。
- 文件更新同步 IMPLEMENT_PLAN Stage 5／camera acceptance matrix、IMPLEMENT_DETAIL §6.5、LAST_WORK_REPORT。SILK_REF／silk.html 沒有語意修改需求：本輪是測試覆蓋，不是改寫 source behavior。

## 40. 2026-12-20 HTML non-tear reflex reference trajectory regression

- 新增 tests/math_test.c::silk_test_body_pose_reflex_reference，以 test-only independent oracle 對照 silk.html::tickReflex(dt) 的 non-tear recurrence。每一 display dt 比對 native／reference body balance；在 load／release／side-switch phase boundaries 對正式 pose apply 後的左右 collider pose amount 作比較。
- 驗證時間條件包括 strict tension threshold、onset crossing、load rate／excitation、critically-damped response、contralateral following／balance、active side switching、release／re-grab 與 zero settling。No-tear scope 排除 tear pulse，但保留 intact load-induced pose。
- 本輪只改 test 與文件；production C／Win32／renderer／shader／build scripts／logs 均未改。沒有從 foundation branch 複製 code。
- 新 regression 尚未在目標 UCRT64 執行；目前 target log 不含此 fixture。完整 HTML golden values、Win32 capture／focus／resize replay、D3D11 debug-layer audit、逐材質 pixel evidence 與 hardware／driver metadata 仍是 Stage 5／3A 驗收項目。


## 41. 2026-12-20 body-swing HTML trajectory regression extension

### Source change
- `tests/math_test.c::silk_test_body_swing` 新增 450 個 1/90 s fixed steps 的 independent no-pinch HTML `physics(dt)` trajectory；輸入含三段 held pull、變動 x／y target／tension、兩次 re-grab、release tail，以及故意傳入的 stale target／tension。每一步比較 offset、velocity、tension；target.z 變化用來確認 HTML no-pinch sway 僅消費 x／y。
- Oracle 遵守 HTML 更新次序：released 時 tension decay；依 held state 選 forcing；velocity-first spring／damping；最後更新 offset。`drape.pinch` 依固定專案 scope 排除。

### 影響與文件
- 不修改 production C、Win32 pointer state、camera／picker、stocking／skirt solver、renderer／D3D resource、HLSL／CSO、Makefile、build scripts、HTML 或人工 logs；未從 `native-d3d11-foundation` 複製 source。
- 同步 `IMPLEMENT_DETAIL.md` §4.9／§6.7–§6.8／§11／§14.36、`SILK_REF.md` §14.30／§14.33／§14.36–§14.37、`IMPLEMENT_PLAN.md` Stage 5／§38–§39、本文件與完整重寫的 `LAST_WORK_REPORT.md`。
- 遞迴檢查範圍：fixed-step dt 與 main call ordering、held／release tension semantics、target local x/y/z usage、drape.pinch exclusion、test main registration、existing failure-atomicity assertions、regression build target、Stage 5 completion claims。沒有改變 production data ownership、solver ordering 或 rendering/resource lifetime。

### 驗證界線
- 在此歷史 snapshot，人工 `tests/compile.log` 的 Debug math suite 為 **3,263,968 assertions PASS**；相較先前 3,261,268 的差額 2,700 正好等於此 fixture 的 450 steps × 六個 assertions。後續人工 log 已更新為 3,265,333 assertions，並包含 body-transform fixture；當前狀態見文件開頭。Debug／Release 各 19 個 shader entries 與 package／PE audit 均記錄成功。
- 在此歷史 snapshot，`tests/debug.log` 為 FL 11_1、329 frames、13 CPU／2 GPU metrics、4 dropped／0 query errors；scene draw GPU 25.9422 ms（n=325），yarn-shadow 0.7807 ms（n=213）。後續 log 已更新為 271 frames，當前數值見文件開頭；這些 GPU scopes 均非完整 frame time／FPS。
- 在此歷史 snapshot，使用者已回報 Debug／Release 畫面功能正常；該回報不等同 pixel diff、HTML golden-state equivalence、D3D11 debug-layer hazard audit 或 120D 實物校準。當時新加入的 body-transform helper／fixture 尚未 build/run；後續 3,265,333-assertion log 已覆蓋該 fixture，當前狀態見文件開頭。Stage 5 保持進行中。

## 42. 2026-12-20 source-derived body transform evaluator and display-frame regression

### Source change
- `src/body_pose.c::silk_body_pose_evaluate_body_transform` 現在集中計算 HTML `animate(ms)` 的預設 body-group transform；`src/body_pose.h` 明確 include `silk_types.h` 並公開純數學 helper。
- `src/main.c::silk_main_update_body_transform` 保留原本 render 前呼叫位置，改為取得 reflex balance、呼叫 helper、成功後一次提交 candidate。沒有改變 transform 公式、display elapsed time、fixed-step ordering 或 renderer call order。
- `tests/math_test.c::silk_test_body_transform_animation` 加入 450 個 display-frame samples，dt 在 1/120、1/60、1/30 與 0.055 秒間輪替；每 frame 獨立核對 rotation／translation，另測 ±0.045 clamp、NaN／infinity／negative elapsed 與 failure atomicity。

### 遞迴影響檢查
- 追蹤 `body_pose.h` 直接依賴、`body_pose.c` application／math-test compilation units、`main.c` 唯一 production caller、`tests/math_test.c` main registration 與 Makefile `TEST_HEADERS`／`TEST_SOURCES`。現有 Makefile 已包含所需 source／headers，不需新增 target。
- `SilkBodyTransform` layout／ABI、`SilkApp` owner、renderer constant buffers、picker ray conversion、drag world/local conversion、yarn-shadow local-space mapping、D3D resources／COM cleanup、HLSL／CSO、solver scheduling 均未改。
- 新 oracle 只核對 pure formula，不等同 full HTML animation、Win32 message/capture replay 或 pixel identity；HTML reduced-motion preference 尚未在 Native 接線。

### 驗證界線
- 在此歷史 snapshot，人工 logs 已證明 body-swing 450-step fixture PASS，Debug 3,263,968 assertions；當時仍先於本節新 helper／fixture。後續 3,265,333-assertion log 已覆蓋 body-transform regression，當前 camera orbit mapping regression 則尚未由 logs 覆蓋。
- 本執行環境沒有 MinGW-w64 UCRT64、D3D11 headers／runtime；GitHub local clone 亦受當前 DNS 無法解析 github.com 限制。本輪未執行新 Debug／Release build、math regression、shader compile、package／PE audit 或實機確認。
- 目標機須依序執行 `scripts/build.sh debug` 與 `scripts/build.sh release`。在新 fixture 進入人工 log 前，不得標示其 PASS。

## 43. 2026-12-20 camera orbit pixel-delta mapping extraction

### Source change
- `src/camera.c::silk_camera_rotate_by_pointer_delta` owns the exact previous Win32 mapping: `orbit_width=max(0.9×viewport_width,340)`, `delta_yaw=−dx×2π/orbit_width`, `delta_pitch=dy×0.0021`. It validates finite inputs and positive viewport width, uses double intermediates, and delegates to the existing transaction-safe quaternion rotation.
- `src/win32_app.c` calls the helper only for CAMERA_ORBIT. PAN, wheel zoom, gesture routing, capture lifecycle and hit classification are unchanged.
- `tests/math_test.c::silk_test_camera_orbit_trajectory_step` independently computes the expected angles and checks the resulting quaternion, camera invariants, multiple viewport widths, the 340-pixel clamp and invalid-input failure atomicity.

### Recursive impact review
- The former pixel-to-angle formula was only in the Win32 ROTATE branch. `silk_camera_rotate` remains the underlying quaternion primitive; initialization and direct math coverage still call it as before.
- `Makefile` already lists `src/camera.c` in application and Debug-test source sets and `src/camera.h` in `TEST_HEADERS`; no build-graph change is required. No new types, layout, ABI, allocation, COM/D3D ownership, thread, HLSL／CSO, solver order or renderer consumer was introduced.
- Names follow `docs/NAMING_CONVENTIONS.md`; formatting follows Tab／Allman. No source was copied from `native-d3d11-foundation`.

### Verification boundary
- Current manual logs report 3,265,333 Debug assertions and 271 runtime frames, but predate this source/test change. They do not verify the new camera helper or trajectory fixture.
- No target UCRT64 build/test, Release build, shader／package／PE audit or D3D11 runtime replay was performed in this environment. Run `scripts/build.sh debug` then `scripts/build.sh release` on the target machine.
