# Native D3D11 工作紀錄

本文件是日期化開發紀錄的唯一歸檔位置。各來源區塊完整保留原紀錄的技術敘述、決策理由、source scope、影響檢查及當時驗證範圍；只增加導覽與穩定錨點。各紀錄中的「尚未 build／test」只代表其記錄當時，不可覆蓋最新狀態。

**讀取順序：**先看 [WORK_STATUS.md](WORK_STATUS.md) 取得 current state，再按下列來源區塊追溯歷史。原始章節編號是來源文件的歷史編號，不是本文件的新章節編號。

## 索引

- [WORK_STATUS 原歷史工作紀錄](#work-status-history)
- [IMPLEMENT_PLAN 日期化追加紀錄](#plan-history)
- [IMPLEMENT_DETAIL 日期化 source／驗證紀錄](#detail-history)
- [SILK_REF 日期化 native integration snapshots](#silk-ref-history)

## WORK_STATUS 原歷史工作紀錄
<a id="work-status-history"></a>

以下為原 `WORK_STATUS.md` 自第一筆日期化條目起的歷史內容；原檔重複的「歷史紀錄」導言已合併，本體逐段保留。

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


## 2026-12-20 latest log reconciliation and recovery note

- 最新 branch log commit：`08d084331297c0150270d39adac51f0ba1f75183`；camera-orbit source/test slice commit：`233dfb2dbfb1d5655553bb774b0b48b2158453e8`。兩者間比較為 13 commits，檔案差異僅 docs 與人工 build/runtime logs，無後續 C／HLSL source edits。
- `tests/compile.log` 的 3,265,455 assertions 包含 `silk_test_camera_input_trajectory`；`tests/debug.log` 的 508-frame trace 是該 source/test 版本之後的人工 runtime evidence。不要再沿用舊版 3,265,333／271-frame 摘要來判定 orbit helper 未驗證。
- API regression 仍不能代替真實 Win32 mouse／capture／focus／resize replay；也不能代替完整 HTML fixed-step golden data、per-material pixel comparison、debug-layer audit 或材料校準。
- 本次同步的文件：`docs/WORK_STATUS.md`、`docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、`docs/LAST_WORK_REPORT.md`。沒有修改手動維護的 `tests/compile.log`／`tests/debug.log`，也沒有變更 production source。

## IMPLEMENT_PLAN 日期化追加紀錄
<a id="plan-history"></a>

以下保存原 `IMPLEMENT_PLAN.md` §§16–41。它們是當時的 source／decision snapshots，不再構成計畫正文；計畫與 acceptance gates 見 `IMPLEMENT_PLAN.md`。

<a id="plan-16"></a>
## 16. 2026-12-19 release-settling input and render-flush follow-up

The retained release patch has solver ownership but must not retain pointer ownership. While a stocking drag is held, it continues to own capture and camera gestures remain blocked. After button-up, retain the patch for CPU release settling but allow orbit, pan, and wheel zoom; do not run a second stocking pick or replace retained patch data. Button-up and cursor priority must respect a camera gesture started during settling. Capture/focus loss continues through common cleanup.

The latest pre-follow-up Debug log reports skirt.render_flush avg 24.4366 ms (n=924), stocking.derived_data avg 12.8031 ms (n=506), skirt.fixed_step avg 6.9016 ms (n=4558), and stocking.fixed_step avg 3.7740 ms (n=2588). simulation.fixed_step_batch avg 44.3564 ms includes the nested solver scopes and must not be added to them. renderer.diagnostic_pass is a CPU scope around diagnostic submission/Present, not GPU time. These are baseline diagnostics, not a before/after result.

Extend the existing conservative row-maximum rejection into render-vertex collision: definite misses skip exact angle interpolation, while potential candidates preserve the exact sampler and projection. Test fractional heights and angular positions before deposit, after deposit, and after clear. Do not yet change full-chart derived-data, normal accumulation, solver iteration/order, D3D context ownership, shader/material path, or GPU migration. Re-run UCRT64 Debug/Release and the same lift/release trajectory before adopting any performance claim.


<a id="plan-17"></a>
## 17. 2026-12-19 CPU jobs core and release-settling hit-test follow-up

This update turns the CPU worker pool from a proposed optimization into a project execution pillar while retaining the existing CPU reference algorithms and dependency order.

- `src/jobs.c`／`src/jobs.h`: bounded Windows worker pool, synchronous `parallel_for`, caller-thread participation, bounded queue fallback, callback failure aggregation, completion barrier and explicit shutdown. Pool initialization occurs before scene construction; shutdown joins workers before CPU scene owners are freed.
- Scene construction: parallel left/right leg-skin and hosiery chart builders, then join before rise-stitch graph construction; bilateral radial colliders use independent side outputs.
- Runtime: ordinary/rise stocking force-velocity snapshot passes, two chart-local derived-data staging ranges, skirt render-map construction, render-vertex flush interpolation, final panel-column correction and hem-facing vertex construction.
- Serial boundaries remain explicit: shared-face correction, collision and canonical-copy operations; contact-field max reductions; skirt in-place Verlet and three-round PBD; shared-vertex normals, seam reductions, edge-shadow profile; every D3D11 immediate-context call.
- `tests/jobs_test.c` and a separate `jobs_test.exe` target are added to `make test`; exact-coverage cases include both remainder 1 and remainder 2 for three partitions. The tests are source changes, not a recorded PASS.
- `src/renderer_pick.c` now uses `SilkSkirtSimulation.render_mesh`／`hem_facing_mesh` when initialized, matching the CPU owners uploaded to dynamic renderer slots 8／9; geometry-only fixtures retain a rest-mesh fallback. `tests/math_test.c` checks that a moved skirt in front of stockings is BLOCKED/SKIRT, then ceases to block when moved behind the same stocking triangle. This regression is source-only until UCRT64 execution.
- Historical 2026-12-19 behavior: during settling, BLOCKED and STOCKING hits were consumed and only NONE orbited. This was superseded by the 2026-12-20 region map in §18: BACKGROUND／OTHER orbit, STOCKING requires successful patch initialization, SKIRT remains CONSUMED until a dedicated skirt-drag state exists, and INVALID／settling STOCKING remain CONSUMED.

User-reported pre-change state: Debug and Release both show correct stocking pull affecting the skirt solver, with noticeably improved frame pacing versus the earlier build. The remaining reported defect was a left-click on the hosiery region during roughly 2–3 seconds after rebound being treated as camera motion. The source correction addresses the identified picker bypass, but has not been built or hardware-tested here. The added CPU jobs may change performance, but no improvement is claimed until same-machine measurements are recorded.

The existing compile/debug logs predate this update and were not edited. Local clone/build is unavailable in this tool environment; target MSYS2 UCRT64 Debug/Release build, `make test`, package/import audit and Windows D3D11.1 interaction remain mandatory acceptance steps.


<a id="plan-18"></a>
## 18. 2026-12-20 left-button hit-region routing

Every left-button press is a single classified gesture: `WM_LBUTTONDOWN` first assigns CONSUMED and captures the pointer, performs one nearest-hit query, then validates the result through `silk_renderer_pick_classify_region`. BACKGROUND (`NONE/NONE`) and OTHER (nearest body／skin／saddle／briefs surface) route to CAMERA_ORBIT; STOCKING routes to STOCKING_DRAG only after ordinary/rise patch and drag initialization succeed; SKIRT (outer／waistband／hem-facing) remains CONSUMED until button-up because native skirt dragging is not implemented; INVALID, stale viewport, picker failure and patch setup failure also remain CONSUMED. During settling, a STOCKING hit parks the old released patch and attempts to establish a replacement from that press's captured hit. A dedicated skirt-drag state and solver path are future work.

WM_MOUSEMOVE never re-runs the picker or changes the owner. It only updates the already-selected stocking patch or rotates the camera, while CONSUMED ignores movement. WM_LBUTTONUP ends the left owner and sets it to NONE; focus/capture/cancel/deactivation/close/shutdown cleanup ends both left and right owners, sets camera gesture to NONE and releases shared capture once. A left-up without a left owner remains a no-op and cannot terminate right PAN.

Target acceptance: hosiery→move across other areas; skirt→move onto hosiery; body／skin／saddle→orbit; background→orbit; settling-hosiery click→old patch parks and same press begins replacement; settling BACKGROUND／OTHER clicks orbit without parking old patch; release outside window; focus/capture cancellation; and right-pan capture unaffected by unrelated left-up. Source regression tests were added, but target UCRT64 build／test and Windows D3D11.1 runtime validation remain pending.


<a id="plan-19"></a>
## 19. 2026-12-20 immediate hosiery re-grab during release settling

Settling-time STOCKING is no longer CONSUMED. After the initial nearest hit classifies as STOCKING, Win32 validates and parks the released interaction through silk_stocking_park_released_patch(), clears the old SilkStockingInteraction, and constructs a replacement ordinary／rise patch from the hit already captured for this press. This mirrors the original HTML sequence (hit/contact/barycentric/UV first, then parkPatch(), then create the new patch); it deliberately does not perform a second pick after resetting the current mesh. The affected chart(s) return to rest positions／normals, zero stretch and rest bounds before the new patch advances. The tail of the previous rebound can therefore snap to rest on re-grab; a multi-patch velocity/state rebase is not implemented.

A BACKGROUND／OTHER click while the old patch settles still routes to CAMERA_ORBIT and leaves the patch alone. SKIRT／INVALID remain CONSUMED. The old solver retains its 0.98 simulation-second auto-park fallback. The renderer pick is taken from the current/deformed mesh, whereas the ordinary builders validate against rest positions; therefore the re-grab branch uses explicit captured-hit builder variants that retain the captured contact but validate triangle indices／barycentric weights／UV against the rest topology. Normal initial-grab builders remain strict. stocking_render_upload_pending makes the main loop synchronize the parked CPU mesh to the D3D11 vertex buffers even when the frame contains no fixed step.

A new math-test fixture covers rejection while held, nonzero deformed hit positions, rejection by strict rest-hit builders, acceptance by captured-hit builders, ordinary／rise chart restoration, and rebuilding／starting a new drag from the same pre-park hit. The user explicitly confirms all previously requested validation items passed; these pre-existing results are recorded as PASS without re-reading the manual logs. That confirmation does not establish that this later source revision or its new fixture has been built/run. Target UCRT64 Debug／Release, make test, package／PE audit and D3D11.1 immediate-re-grab runtime acceptance remain to be rerun for this change.


<a id="plan-20"></a>
## 20. 2026-12-20 shared non-tear pose-travel sampler

The source-derived full-load leg displacement is now exposed as `silk_geometry_sample_leg_pose_travel`. The radial leg-collider builder uses the same internal sampler for every one of its 257 height rows; its original double-precision row-height evaluation is retained. Regression source independently recomputes the source smoothstep/available-width formula for both sides and all collider rows, and checks invalid-input output preservation. The public sampler also rejects heights outside the closed leg-curve interval (0…3.92 model units) rather than inheriting the generic curve sampler's endpoint clamp; failed lower- and upper-bound queries preserve all caller output components.

This is a prerequisite for `silk_body_calculate_pose_travel`, not completion of body pose/reflex. No skin or hosiery rest/current vertices, live patch state, rest-wale, chart normals/bounds, rise-stitch anchors, renderer streams, reflex state, swing transform or yarn shadow are changed by this sampler. The next integration must update those CPU-owned dependants transactionally and only then publish dynamic vertex buffers. The new regression has not been executed in this environment; target UCRT64 Debug/Release and `make test` remain required.

This records the sampler-only intermediate snapshot. It is superseded by §21, which wires the source-derived reflex and bilateral leg-pose transaction into the main display-frame path; the new integration is still awaiting target build/test/runtime validation.

<a id="plan-21"></a>
## 21. 2026-12-20 display-frame reflex／bilateral leg-pose integration

依原始 silk.html §43325–43530 與 IMPLEMENT_DETAIL §4.9，將 non-tear reflex response 接入 display-frame（固定步 accumulator 之前，每 frame 一次）。src/body_pose.c／.h 新增 app-owned pose controller：依 source onset／load-rate excitation／critically-damped response 更新 active 與 contralateral leg amount；tear pulse 與 damage-relief 不移植。Full-load pose-travel 乘以當前 pose amount 後，左右兩側 skin positions、hosiery rest/current positions、rest-wale、normals／bounds、joined rise normals、collider centers 與 canonical rise rest positions 一併更新。

Live ordinary／rise patch 的 current-minus-rest displacement 會保留；對應 patch nodes 的 cached rest normal 與 previous position 亦在 commit 時重設至新姿勢，避免下一個 fixed step 將姿勢位移誤認成速度或沿舊 rest normal 投影。Stocking strain 的 anchor load 改為 current anchor 相對當前 posed rest anchor，符合 HTML updateMeshStrain；drag 的初始 anchor rest 仍保留供 solver target offset compensation。Renderer leg-skin slots 2／3 改為 dynamic VB，main loop 在 CPU pose／fixed-step 完成後同步 skin／hosiery streams。

新增 math-test source 檢查 travel sign／invalid input、pose amount scaling、雙側 geometry／collider 更新、active patch frame rebasing、pose release 回復與 no-op。這只是 source-level integration：本環境無 UCRT64／Windows SDK／D3D11 runtime，未執行 Debug／Release build、make test 或硬體驗收；不得將使用者回報的 continuous-drag Debug／Release PASS 延伸為本輪新 pose source 的 PASS。Pull-swing、body transform／world matrix、yarn-shadow update、正式材質與透明 renderer 仍待實作。


<a id="plan-22"></a>
## 22. 2026-12-20 HOSIERY shader／transparent draw pass first slice

本輪從 branch HEAD 5d93615ef743b58195f46d01959715be555d2977 開始；本次 source changes 依 HTML、IMPLEMENT_DETAIL 與 D3D11.1 guide 過濾後才參考 foundation branch。foundation 的 StructuredBuffer／SV_VertexID／compute-owned particle data 與本 branch CPU-authoritative SilkStockingMesh 不相容，未整段移植。

- 新增 shaders/hosiery.hlsl，並在 Makefile 設定由既有 tests/shader_checker.c 產生 SM5.0 VS／PS CSO 的 build rules；本輪未實際執行 shader compile。固定黑色 dye 與 120D legacy empirical term（base=0.966）、view-angle compensation、stretch fiber retention、knit／loop／slub／wale、pixel-stage fwidth filtering、rest-wale tangent 與 elongated softbox／rim reflection均保留；tear／hole／fray／integrity-mask-only branches 不移植。0.966 不代表物理 opacity／porosity。
- src/renderer.h／src/renderer.c 增加獨立 36-byte hosiery attribute stream，與既有 24-byte position／normal stream分離；每 display update 同步 UV、rest-wale、rest-position、stretch。新增 alpha pipeline、LESS_EQUAL、depth-write disabled、per-leg back-face（Cull Front）後 front-face（Cull Back）兩次 draw，遠腿 predicate 依 HTML 0.78*sin(yaw)+0.10*cos(yaw)>0。
- HTML 192×1 edgeTexture 改由目前 skirt render mesh top row 建立 GPU RGBA texture／SRV／sampler；初始化配置，dirty skirt flush 後更新，供 hosiery hem-light／air response 使用。這是 contact/hem input，不是每腿 yarn shadow。
- textures/skin_photo.png、skin_grain.png、skin_dermis.jpg 從 silk.html Data URI 原樣解碼成獨立檔案，依 MIME 保留副檔名；Makefile 會複製至 executable-adjacent build/textures/ 與 package dist/textures/。這三張是 skin maps，不是 hosiery yarn tile；固定 black path 的 patterned=0 不使用 pattern-only yarn tile，brushed wool 仍由 CPU generator 產生。
- 目前只完成 HOSIERY shading／alpha pass 與 dynamic hem edge input 的 source slice。尚未實作每腿 1024×1024 intact-yarn color/depth targets、skin shader 3×3 PCF consumer、WIC texture loading／skin material、sRGB render-target conversion／encoding、材質校準與 screenshot acceptance；Stage 3A 仍 incomplete。

本輪沒有目標 MSYS2 UCRT64／MinGW-w64、Windows SDK、D3D11 runtime 或 HLSL compiler，因此沒有執行 Debug／Release build、make test、shader compile、package／PE import audit 或硬體測試。舊 tests/compile.log／tests/debug.log 是本輪前的人工紀錄，不能驗證本輪 source。下一步先在目標 UCRT64 compile shader／C、修正 compiler errors，再做 FL 11_1 runtime 與 transparency／camera-yaw／drag／release acceptance，之後補完整 yarn shadow 與 skin consumer。

<a id="plan-23"></a>
## 23. 2026-12-20 pose-travel regression reliability and HOSIERY yarn-shadow caster

- pose-travel sampler 明確拒絕 leg-chart closed domain 外高度 [0,3.92]；generic curve endpoint clamp 不變。`tests/math_test.c` 新增合法最大高度 regression；Makefile 對 math/jobs test executable 加入 `FORCE` prerequisite，每次 `make test` 都重編。
- 新增 `shaders/hosiery_shadow.hlsl` 與 SM5.0 VS/PS build rules；renderer 為左右腿各配置獨立 1024×1024 RGBA8 intact coverage RT/SRV 與 R32 depth SRV/DSV，caster 使用 current dynamic hosiery vertex streams，依 geometry version dirty refresh。
- 固定 black 120D、patterned=0、no-tear path 的 fray channel 為零；不建立 integrity、tear、hole、fray texture 或 UI。這是 offscreen shadow data slice，不是已完成 skin shading。
- Shader blob loader 改以 `GetModuleFileNameW` 取得 executable path，逐步擴大 buffer 並從 executable-adjacent shader directory 載入，避免 current-working-directory 依賴。
- Stage 3A 仍 incomplete：skin-side weighted 3×3 PCF、WIC skin maps、正式 skin shader、output sRGB verification、材料量測／校準及目標平台 screenshot/runtime acceptance 未完成。
- 本輪環境沒有 UCRT64／Windows SDK／D3D11 runtime／HLSL compiler，因此 C build、`make test`、shader compile 及硬體驗收均未執行；不得以舊 `tests/compile.log` 或 `tests/debug.log` 宣稱 PASS。
<a id="plan-24"></a>
## 24. 2026-12-20 independent skin maps and hosiery shadow receiver

- Test fixture repair: tests/math_test.c no longer shallow-shares the mutable skirt-hull arrays used by contact deposit/clear. Both affected fixtures own copies of hanging, base_row_max_radius and row_max_radius as well as their local contact/radius arrays; scene geometry is validated after each mutating stocking regression. This preserves production validation rather than suppressing it.
- src/resources.c／.h: WIC loads the three existing skin maps independently from executable-adjacent textures/, validates dimensions/byte counts and owns separate D3D11 texture/SRV pairs. COM apartment initialization is balanced only when this code initialized it. Skin/photo, dermis and grain samplers retain their separate clamp/wrap/anisotropy contracts.
- shaders/skin.hlsl: source-derived leg skin response now samples the separate maps, retains hem/seat contact and lighting, and consumes the matching per-leg 1024² yarn depth/coverage targets with the weighted 3×3 PCF contract in IMPLEMENT_DETAIL §7.10.2.
- src/renderer.c／.h: two skin meshes receive a dedicated immutable UV stream, opaque skin draw occurs before transparent hosiery, and each skin side binds only its own yarn-shadow targets. The receiver unbinds shader resources after drawing; the existing transparent HOSIERY path/order remains separate.
- Makefile adds src/resources.c, ole32／windowscodecs, and SM5.0 skin VS/PS compilation. Existing three independent image files remain staged by the pre-existing runtime/package rules. No yarn pattern tile was added because the fixed black 120D path remains patterned=0.
- This is still source-only. The WIC loader／HLSL have not been compiled in the target toolchain, make test has not been executed after the fixture repair, and no Windows D3D11.1 runtime or visual verification was possible here. sRGB/output encoding, real material calibration, camera/light interaction, shadow receiver correctness and complete Stage 3A acceptance remain pending.


<a id="plan-25"></a>
## 25. 2026-12-20 exact pose displacement／sRGB HOSIERY output path

- src/body_pose.c now evaluates the current-minus-rest displacement before adding it to the new rest position. A zero live displacement therefore remains exactly zero; nonzero active-patch displacement is retained.
- tests/math_test.c checks exact current/rest equality for x/y/z and includes a separate nonzero displacement-preservation assertion.
- src/renderer.c keeps the flip-model swap chain as DXGI_FORMAT_R8G8B8A8_UNORM, while the RTV is explicitly DXGI_FORMAT_R8G8B8A8_UNORM_SRGB. Device setup checks both render-target and blend support for the sRGB view. No manual gamma encode was added to HLSL.
- The three skin maps remain separate WIC-loaded assets and UNORM sample resources. Yarn depth／coverage and hem edge resources remain data paths. This avoids gamma decoding packed values and prevents double output conversion.
- Recursive review: the pose fix does not change geometry ownership, collider travel, patch anchors, derived data or solver order. The sRGB view is the existing RTV owner, reused by skin, hosiery, clear and shadow-pass restoration; no additional resource/cleanup path was added.
- Target UCRT64／Windows/HLSL compilation, make test, Debug／Release link, D3D11 debug layer, sRGB output, alpha blend and texture orientation have not been executed. Stage 3A remains incomplete.

<a id="plan-26"></a>
## 26. 2026-12-20 pull-swing fixed-step state

- src/body_pose.h／.c 新增 SilkBodySwing 與 silk_body_swing_step，保存 body-local x／y offset、velocity 與 tension。Velocity-first 更新沿用 silk.html 的 sway scale（x=target.x×0.065、y=target.y×0.05）、spring=62、damping=6；未 held 時零 forcing，tension 依 exp(-9dt) 衰減。Native 不含原頁 skirt pinch，唯一 forcing 是 held hosiery drag。
- src/app.h 由 SilkApp 持有 swing state；src/main.c 在每個 1/90 s fixed substep 的 contact clear 後、stocking solver 前呼叫一次，active patch、release-settling、patch 已 park／無 patch 時都不跳過。這段 §26 記錄的是 body transform 切片之前的狀態；body rotation／position／world matrix 已於後續 §29 完成 source integration，目標 build／test／runtime acceptance 仍待驗證。
- tests/math_test.c 新增 90-step held response、360-step no-force settling／tension decay、stale target ignored 與 invalid-input failure-atomicity regression。這些是 source tests，並非已執行的 PASS。
- 未修改 HLSL、D3D11 resources 或 solver/contact/skirt 順序；當時 body transform 與 transform-aware picker／renderer／yarn-shadow integration 尚未進入本 §26 snapshot，已於後續 §29 source-integrated。目標 UCRT64 Debug／Release、make test 與 D3D11.1 runtime 尚未執行。


<a id="plan-27"></a>
## 27. 2026-12-20 measured stutter and targeted skirt collision partition

User-reported Debug／Release screenshots (`tests/test_StockingPose_debug1.png`、`tests/test_StockingPose_release1.png`) show a dark hosiery surface with slight translucency／sheen; the user reports that dragging changes the leg pose. The static images establish the visible pulled pose, not temporal smoothness or physical material calibration. The supplied current `tests/debug.log` records 2,379 frames and the following CPU scopes: `simulation.fixed_step_batch` 41.5968 ms average, `skirt.render_flush` 21.5670 ms, `skirt.fixed_step` 7.4563 ms, `stocking.fixed_step` 4.0768 ms, and `stocking.derived_data` 9.9585 ms. These scopes are nested where applicable; do not add them. They are CPU timing scopes, not GPU pass timings, and the visible user-reported stutter is consistent with the large fixed-step／flush costs.

Do not begin with a full solver rewrite or GPU migration. `src/skirt.c` keeps serial Verlet integration and all three in-place PBD edge traversals because their read/write order is authoritative. This slice parallelizes only the collision projection after each PBD round: each callback reads the same immutable hull and per-node mobility／clearance, writes only its own `positions[node]`, and returns through the synchronous `silk_jobs_parallel_for` barrier before the next PBD round. A Debug-only `skirt.fixed.collision_projection` scope and serial-fallback／worker-pool exact-state regression were added to measure and verify this boundary.

Optimization gate: the new source and regression have not been built or run on target UCRT64／Windows. Re-run `scripts/build.sh debug`、`scripts/build.sh release` and `make test`; then compare identical stocking-pull trajectories and logs before／after. Accept the optimization only if exact simulation-state comparison passes and Release frame pacing improves without changing skirt silhouette／hosiery pose／contact behavior. Keep shared-vertex normals, seam／edge-shadow reductions, dynamic derived-data staging and D3D11 immediate-context work on their existing ownership paths until a separate dependency proof and measurement justify a change. The old compile/debug logs predate this source slice and are not its validation.

Next functional integration remains source-derived `body.rotation.z`／`body.position.x`／`updateMatrixWorld(true)` from `silk.html`; it must be implemented as one coherent body transform across camera-relative picking, drag anchors／plane, skin and hosiery rendering, lights／yarn-shadow matrix and dirty generation. It must not be approximated by rotating only the mesh or by changing the already-working pull-swing state.

<a id="plan-28"></a>
## 28. 2026-12-20 Windows identifier collision and evidence-gated optimization

- src/skirt.c::silk_skirt_separate_panels 將區域識別字 near 改為 column_reference_angle；數值、公式、執行順序與資料布局不變。原因是 af185881fc04390da76cf84dacacffa6d8a23465 將 debug.h（間接引入 <windows.h>）加入該 translation unit，而部分 Windows legacy compatibility headers 會把裸 near／far 當成空 macro。此為 header macro collision，不應描述成現代 C 標準保留字。
- docs/NAMING_CONVENTIONS.md §2.3.1 新增規則：專案自有 identifiers 不得使用可能與平台 SDK／compiler compatibility macros 衝突的裸 token，尤其 near／far；不得以 #undef 或 include order 修補。
- 使用者口頭回報 Debug／Release 均有改善但仍有輕微掉幀，Release 主觀觀感較好；本輪無實機圖片。tests/debug.log 的 2,379-frame CPU scope 提示 fixed-step batch／skirt flush 仍是優先量測對象，但該 log 不含新增 skirt.fixed.collision_projection scope，且沒有 Release frame-time，所以不可當成 collision range 的新性能驗收，也不能證明 Debug／Release 的相對差異。
- **優化決策：暫停擴大侵略性優化。**先在目標 UCRT64 機重跑 Debug／Release build、make test，再以同一操作軌跡記錄 collision projection、fixed-step、flush、upload 和 Release frame pacing；通過 serial／parallel exact-state regression 且 end-to-end pacing 有改善，才考慮下一片優化。保留 in-place PBD edge traversal、shared-vertex normal／seam／shadow reductions 及 D3D11 immediate-context ownership。
- 上述 body rotation／translation／world-matrix 工作已於 §29 完成 source-level 整合；目標 UCRT64／Windows D3D11.1 acceptance 尚未完成，未通過前不得把它標成 runtime PASS。


<a id="plan-29"></a>
## 29. 2026-12-20 source-derived body-group transform integration

- `SilkBodyTransform` 已跨 `src/main.c`、`src/math.c`、renderer、picker、Win32 input 與 stocking drag 接線，保留 CPU geometry／solver 的 body-local ownership。HTML rotation／translation formula 在每個 display frame、render 前更新。
- Renderer 用 body-composed MVP；Solid／Skin normals 轉 world light space；HOSIERY view／light vectors inverse-transform 至 local。Yarn shadow 維持 body-local caster／receiver 與 local light matrix，按 HTML direction threshold 0.000018 及 stocking geometry version dirty refresh；新增 `renderer.yarn_shadow_update` CPU timing scope。
- `tests/math_test.c` 已新增 transform math、picker inverse-ray、drag world-anchor／local-target regression。
- 最新人工 log commit 為 `585e5a2c22442108e96ad1c873659382199862d6`，它位於 body-transform integration 與 `243886b7ac7f52057e401a3f9b63a6514c8efb7a` math-header fix 之後。`tests/compile.log` 的 Debug／Release math tests 各為 3,258,546 assertions；jobs test、solid／hosiery／hosiery-shadow／skin SM5.0 shader compile、package／PE audit 均有 PASS 紀錄。
- 同一 snapshot 的 `tests/debug.log` 記錄 1,541 frames、FL 11_1、3 background workers plus caller，且正常 shutdown。CPU scope averages：`simulation.fixed_step_batch` 35.8812 ms、`skirt.render_flush` 21.5536 ms、`skirt.fixed_step` 6.7626 ms、`stocking.derived_data` 9.7462 ms、`renderer.yarn_shadow_update` 0.0483 ms、`renderer.diagnostic_pass` 0.8216 ms、`skirt.fixed.collision_projection` 0.4364 ms。Scopes 有巢狀關係，不能相加；均為 CPU QPC scope，不是 GPU time、完整 frame time 或 dropped-frame counter。
- 因為 `585e5a2` 是最新人工 log commit，這些 build/test/runtime 紀錄涵蓋至 math-header fix；不涵蓋後續 `0242306`／`54127ea` 的 GPU profiler source。這個區分不否定 log 對其實際 snapshot 的有效性。
- 使用者最新口述 Debug／Release 實機驗收：光照、絲襪拖曳、姿勢改變、相機旋轉均正常。此為使用者提供的 runtime 結果；沒有附新 screenshots。掉幀依使用者要求暫不列入本輪優化目標。
- Stage 3A／3B／4 尚未整體完成；skirt wool／pile 已 source-integrated，但目標 build／shader/runtime／visual acceptance 尚待完成；其餘 renderer／solver correctness gate 仍待完成。

<a id="plan-30"></a>
## 30. 2026-12-20 renderer math declaration repair and HLSL optimization gate

- `src/renderer.c` 直接 include `src/silk_math.h`，確保 body-transform／vector utility prototypes 在 call site 可見。四個 implicit-declaration diagnostics 的 root cause 是缺少直接 header dependency，不是缺少函式或 shader entrypoint。該修正已由 `585e5a2` 後的人工 Debug／Release build log 涵蓋。
- `tests/shader_checker.c` 以 `D3DCOMPILE_OPTIMIZATION_LEVEL3`（/O3）編譯 entrypoints；這是 compiler optimization，不是 GPU runtime cost 已下降的證據。
- 不先改寫 HLSL。`skin.hlsl` 的 texture／PCF sampling 與 `hosiery.hlsl` 的 derivative／noise／anisotropic-reflection 都只是 profiling candidates；保留 pixel shader 的 `ddx`／`ddy`／`fwidth` filtering，除非另有非等價近似的驗證。
- HLSL 前置閱讀及官方 API 核對遵守 `docs/D3D_11_1_OPT_GUIDE` §8.4；本次只新增 GPU timestamp instrumentation，沒有修改 HLSL、CSO 或 shader compiler flags。

<a id="plan-31"></a>
## 31. 2026-12-20 Debug GPU timestamp profiler

### Source integration
- `0242306b4cfd9dc3e2c7c12c31c564de4e9ebf02` 在 `src/renderer.h`／`src/renderer.c` 加入 Debug-only 8-slot query ring；`src/debug.h`／`src/debug.c` 新增 GPU metric aggregation 與 shutdown summary。
- 每個 render frame 最多一組 `TIMESTAMP_DISJOINT` Begin／End。Ring slot 包含 yarn-shadow 與 main scene draw 的 timestamp pairs；3 frames 後才 poll oldest。每次 frame 最多輪詢一次，不 busy-loop、不 Flush、不在 shader dispatch 或 particle 粒度 readback。
- `GetData` 使用 `D3D11_ASYNC_GETDATA_DONOTFLUSH`，`S_FALSE` 保留 slot；Disjoint 或 Frequency=0 樣本丟棄；ring full、失敗 frame 與 shutdown 未完成 slot 計入 dropped。Query error 停用 profiler，query creation 不支援則 renderer 繼續執行。
- `renderer.scene_draw_gpu` 包含 back-buffer clear、opaque／skin／hosiery draws，排除 yarn-shadow caster 與 `Present`；`renderer.yarn_shadow_gpu` 只在 dirty yarn-shadow caster pass 真的重繪時記錄。兩者不代表 full frame time／FPS，不能直接與 CPU scope 相加。
- Query COM owners 由 renderer 管理，僅 immediate-context thread 發出與 poll；renderer shutdown 在 `ClearState` 後釋放 query objects，未完成 slot 不等待。

### Control-flow correction and impact
- Source review 發現第一版 profiler hook 插入到 5 個原本無 braces 的單行 failure `if` 時，可能把 `return 0` 變為 unconditional。`54127ea6f2181c1796a18c5c07216fc60207d327` 已把 abort hook 與 return 放回相同條件 block（yarn-shadow update、三個方向向量 transform、skin draw）。這是必要的 control-flow correction，不是功能更改。
- `3284cde0b156bb571c3e3c5eff51914bb77fc02c`：修正六個 D3D11 query `Begin`／`End` 呼叫的 C interface pointer type；呼叫時把 `ID3D11Query *` 明確轉為 `ID3D11Asynchronous *`，不改變 query owner、建立／釋放或量測範圍。此為 source-level compile fix，仍待目標 UCRT64 Debug／Release build 驗證。
- 其餘 renderer state validation、CB Map／Unmap、draw ordering、透明 blend/depth state、camera input、body transform、CPU solver／jobs、dynamic VB updates 與 white diagnostic clear 均未改動。沒有新增 HLSL／shader output 或正式 app 對 D3DCompiler 的 dependency。

### Verification gate
- 目前 `tests/debug.log` 已記錄 profiler runtime：`renderer.scene_draw_gpu` n=381／average=18.1370 ms、`renderer.yarn_shadow_gpu` n=230／average=0.8074 ms、3 dropped／0 query errors。此 log 已涵蓋 profiler 的既有 runtime，修正了先前「尚無 GPU timing」的舊敘述；它仍不涵蓋本輪後續新增的 skirt wool／pile source。
- 下一次目標機先執行 `scripts/build.sh debug`、`scripts/build.sh release`、`make test`；再 Debug 啟動並確認 profiler initialization、`renderer.scene_draw_gpu`、dirty `renderer.yarn_shadow_gpu` 與 shutdown counters。以新 `tests/debug.log` 查看 GPU summary；若 query unsupported，應只見 profiler disabled／error counters，renderer 仍應正常。
- 不索取截圖；本切片驗證 query lifecycle 與數值 log 即可。使用者已口述 Debug／Release lighting、hosiery drag、pose change、camera rotation 正常；掉幀依使用者要求延後處理。

<a id="plan-32"></a>
## 32. 2026-12-20 default skirt wool／pile material source integration

### Source scope

- 依 silk.html 的 createTextiles.brushedWool()，新增 src/wool.h／src/wool.c：512×512 RGBA8 tile、LCG seed 13259、17,500 fibre strokes（最後約 1,250 條為 raised fibres）、週期邊界重複與 coverage compositing。C rasterizer 以 16 段線性近似 quadratic Bézier stroke；這是 source-derived approximation，不宣稱 Canvas rasterization 的逐像素等價。
- 新增 shaders/skirt.hlsl：skirt_vs_main、skirt_pile_vs_main、skirt_ps_main、skirt_hem_ps_main、skirt_waistband_ps_main、skirt_pile_ps_main。保留 §7.10.2 的 pileUV、flannel channels／slope、marl／tufts、grazing lighting、ribbon／selvage／groove、hem／waistband detail，以及 pile alpha filtering；pile VS 沿 normal 偏移 0.0048 model units。
- SilkRendererSkirtConstants 為 112 bytes（7 個 16-byte registers），C offsetof／sizeof assertions 與 HLSL b0 layout 對齊。POSITION／NORMAL 位於 input slot 0，TEXCOORD0 位於 immutable UV slot 1；UV 分別從 current outer mesh、hem-facing mesh 及 immutable waistband mesh 的既有 CPU geometry owners 建立。
- Renderer 建立 generated RGBA8 texture／SRV／8× anisotropic WRAP sampler；format 支援 mip autogeneration 時建立 mip chain，否則使用單層 texture。Outer、hem、waistband 使用 opaque depth-writing passes；outer pile 使用 SRC_ALPHA／INV_SRC_ALPHA 與 LESS_EQUAL、depth-write disabled 的獨立 overlay。Draw 後解除 wool SRV 綁定，shutdown／partial initialization 共用 silk_renderer_destroy 回收所有新增 COM owners。
- Makefile 將 src/wool.c 納入 app sources，新增 wool_test target，並新增六個 skirt SM5.0 VS／PS CSO build outputs；test 會執行 deterministic/channel regression，package 會隨既有 shader outputs staging 規則帶入 CSO。

### Impact review and retained constraints

- Skirt draw slots 8／9／10 不再進入 solid diagnostic loop；skin 與 HOSIERY 專屬 passes、CPU skirt simulation／dirty flush、picker mesh ownership、camera／body transform 及 fixed-step order 未改。Skirt constants 使用與現有 body-composed MVP 一致的 matrix，view/key/fill vectors 先 inverse-transform 至 body-local。
- 保留白色 diagnostic clear。沒有變更 silk.html、stocking shader、skin shader、GPU profiler schedule、CPU workers 或 immediate-context ownership；所有新 D3D11 operations 仍由 renderer owner thread 執行。
- tests/wool_test.c 已新增 deterministic output、opaque alpha、raised-fibre channel、green-channel range 與 non-empty ground checks；source read-back 期間修正了一次變數重新命名不完整的 test source。該 test 尚未實際執行。

### Verification boundary

- 本工作環境沒有 MSYS2 UCRT64／MinGW-w64 Windows toolchain、Windows SDK／D3D11 runtime 或可用 HLSL compiler；GitHub Actions 對本次可查 commit 沒有 workflow run。沒有執行 Debug／Release build、make test、六個 skirt HLSL entrypoints 的 shader checker、package／PE audit 或 D3D11.1 runtime／visual acceptance。
- tests/compile.log 與 tests/debug.log 沒有修改。既有 log 可支持其記錄的既有 build/test/runtime 結果；debug.log 中已有 GPU timings，但這些結果早於本次 skirt source，不能當成本輪新 code 的 PASS。使用者所述最新 Debug／Release 畫面正常也屬本次修改之前的基線，不能視為新 pile／wool pass 的實機驗收。
- Stage 3A／Stage 4 不標 complete。下一 gate 是目標 UCRT64 的 Debug／Release builds、make test、六個 SM5.0 skirt entries、package／PE audit；通過後再以 D3D11.1 實機檢查 tile orientation／mip／pile silhouette／z-fighting、skirt dynamics、hem／waistband continuity，以及 hosiery／camera non-regression。


<a id="plan-33"></a>
## 33. 2026-12-20 modalBriefs knitted material source integration

### Source mapping

- 依本 branch `silk.html` 的 `modalBriefs` mesh／fragment shader，新增 `shaders/briefs.hlsl`：`briefs_vs_main`（`vs_5_0`）及 `briefs_ps_main`（`ps_5_0`）。保留 pelvis azimuth yarn chart、wale/course frequencies、`band` 的 pixel-footprint filtering、marl noise、tangent-frame normal perturbation、binding／stitch、dusty-lilac dye、key／fill response、enclosure、seat cavity 與 skirt-edge hem illumination。
- 新增獨立 `SilkRendererBriefsConstants`，176 bytes（11 個 16-byte registers）：MVP、body rotation、world-space view／key／fill directions。C 的 `offsetof`／`sizeof` assertions 對齊 HLSL b0；不改 skirt 既有 112-byte constants ABI。
- HTML vertex shader 的 `vNormal = mat3(modelMatrix) * normal` 是 world-space normal。Native VS 以 body rotation matrix 將 local mesh normal 轉成 world space；PS 的 view direction 為 `-camera.forward`，key／fill 使用 HTML 固定 world-space vectors。Local position 與 UV 仍保留給原始 azimuth／hem／stitch functions。這避免在 body Z rotation 下錯誤地於 local normal 建立 tangent frame。
- POSITION／NORMAL 使用既有 slot 0；TEXCOORD0 由 mesh slot 5 的 immutable UV stream 提供。Material 使用 opaque、double-sided 對應的 no-cull rasterizer、depth-write enabled state；draw 排序位於 pelvic saddle diagnostic 之後、skirt material 之前。slot 5 自 solid diagnostic loop 排除。
- Renderer 新增 briefs VS／PS／input layout／獨立 dynamic constant buffer owners；edgeShadow SRV／sampler 沿用既有 192×1 skirt edge profile。Draw 後解除 SRV binding；partial initialization 與正常 shutdown 均由 renderer destroy 釋放新增 COM owners。
- Makefile 新增兩個 SM5.0 CSO outputs；既有 shader checker 負責編譯，package 沿用既有 shader staging 規則。Runtime 仍只載入 executable-adjacent CSO，不增加 D3DCompiler runtime dependency。

### Impact review

- 未改 `silk.html`、CPU geometry／briefs mesh builder、picker／drag、camera、body transform、skirt／stocking solver、skin／hosiery HLSL、yarn-shadow caster／receiver、worker pool 或 GPU profiler schedule。
- 本段是 §33 modalBriefs slice 當時的 impact snapshot：當時未改 white diagnostic background，torso yoke／abdomen／pelvic saddle 仍走 solid diagnostic pass；後續 §34 已另行接入 torso skin material，故目前狀態以 §34 為準。
- 已 source-level 核對 HLSL input semantics、C/HLSL 176-byte packing、body normal transform、world-space light/view vectors、shader output/package rules、draw order、SRV unbind、resource create／release 與 failure cleanup。這些檢查不是 D3DCompile、target C compiler 或 D3D11 runtime 的替代。

### Verification boundary

- 最新既有 `tests/compile.log`／`tests/debug.log` 來自本次 source change 之前的 baseline（source HEAD `e6eabdfadcc14c162d06b14f78c075dee8b60d0d`）。它們記錄 Debug／Release build、各 3,258,546 math/profile/geometry/skirt assertions、jobs／wool regression、六個 skirt SM5.0 entries、package／PE audit，以及 FL 11_1 runtime；並沒有本次新增的 `briefs_vs.cso`／`briefs_ps.cso` 或 176-byte CB。
- 本執行環境無法解析 github.com 以 clone／checkout，且沒有可用的目標 UCRT64／Windows SDK／D3D11 runtime／GPU；本輪未執行 Debug／Release build、`make test`、briefs HLSL compile、package／PE audit 或視覺檢查。未修改或補寫既有 logs。
- 使用者回報 Debug／Release 最新畫面功能正常，是本次 briefs source 修改前的實機基線；本次新增 material 仍需目標 build/runtime。目標機需檢查 default front view 的 lilac knit／stitch／seat cavity／hem shadow，並旋轉 body／camera 確認 world-space lighting／tangent response；建議原始截圖存為 `tests/test_briefs_front_01.png`。通過前不得宣稱 visual equivalence 或 Stage 3A complete。

<a id="plan-34"></a>
## 34. 2026-12-20 torso yoke／abdomen／pelvic saddle skin material source integration

### Source mapping and renderer integration

- 依本 branch `silk.html`：yoke 使用 `pelvicSkin` 周向 chart，頂端 y>3.93 混合 `sampleSkin`；pelvic saddle 明確共用 yoke material；abdomen 使用獨立 `heightAboveBand`，navelY=4.187，並在 waistband 後套用 belt-distance concealment。未修改 CPU geometry、picker 或 mesh ownership。
- `shaders/skin.hlsl` 新增 `torso_skin_vs_main`、`pelvic_skin_ps_main`、`abdomen_skin_ps_main` 三個 SM5.0 entrypoints。VS 將 normal 依 body_rotation 轉至 world space，local position／UV／height 保留 source chart 語意；PS 沿用既有 skin sampling、lighting、hem-edge texture，不連接每腿 yarn-shadow receiver。
- `SilkRendererTorsoVertex` 為 12-byte immutable TEXCOORD stream（UV float2 + height float）。Yoke／pelvic saddle 的 height 輸入設 0；abdomen 逐 vertex 使用 scene torso 的 height_above_band，且 count 必須與 abdomen mesh vertex_count 相符。POSITION／NORMAL 仍沿用既有 slot 0；新 stream 位於 slot 1。
- Renderer slots 0／4（yoke／pelvic saddle）在 leg skin 後、briefs 前繪製；slot 1（abdomen）在 skirt outer／hem／waistband／pile 後、hosiery 前繪製。三個 mesh 從 solid diagnostic loop 排除。沿用 224-byte `SilkRendererSkinConstants`；不更改 leg skin cbuffer ABI。
- Makefile 新增 `torso_skin_vs.cso`、`pelvic_skin_ps.cso`、`abdomen_skin_ps.cso`，使目前 shader outputs 由既有 16 個增至 19 個；既有 `shader_checker`／package staging 路徑不變。Renderer 對三個 shader objects、input layout 及每個 mesh torso vertex buffer 均有 partial-init／shutdown release 路徑。

### Impact review and acceptance gate

- source-level 遞迴檢查涵蓋 HTML UV／navel／heightAboveBand、C／HLSL semantics 與 12-byte stride、224-byte CB reuse、body world-normal tangent frame、SRV t0–t3 bind／unbind、mesh slot exclusion、pass order、COM cleanup、Makefile outputs。原有 leg skin shader、hosiery yarn-shadow、briefs／skirt material ABI、CPU geometry／picker／camera／solver／workers／GPU profiler 與白色 diagnostic clear 未改。
- 這是 source integration，不是 build 或視覺驗收。既有 `tests/compile.log`／`tests/debug.log` 早於這三個新 entrypoints；使用者回報的 Debug／Release 畫面正常亦是本次改動前的基線。沒有更動人工 logs。
- 目標 UCRT64 機需重新執行 Debug／Release build、`make test`、19 個 shader outputs 的完整 compile／package／PE audit；D3D11.1 實機需檢查 yoke／saddle seamless transition、abdomen navel detail、waistband concealment、body Z rotation 下 world-space normal／lighting，以及 camera rotation／resize、briefs／skirt／hosiery non-regression。通過前 Stage 3A 不標 complete。


<a id="plan-35"></a>
## 35. 2026-12-20 Debug／Release build 與 runtime smoke（歷史摘要；最新數值見 §37）

- 最新測試紀錄提交：`4db86e474263f5e25485b8540e4d0bd061434ba3`（commit message：`test log`；其後為文件狀態更新提交）。目前 `tests/compile.log` 與 `tests/debug.log` 已更新；本節取代前述各 source slice 在當時記錄的「logs 尚早於該 slice」狀態。歷史章節仍保留當時資訊，不應單獨作為最新驗證狀態。
- `tests/compile.log`：`scripts/build.sh debug` 與 `scripts/build.sh release` 均有完整建置輸出；Debug／Release math/profile/geometry/skirt tests 各通過 3,258,546 assertions，jobs tests 通過 serial fallback／parallel range／failure barrier，wool_test 執行 deterministic 512×512 RGBA8 tile 並記錄 26,165 raised-fibre pixels。19 個 SM5.0 shader outputs 在 Debug 與 Release 各編譯一次（共 38 個 entrypoint results），包含 torso、briefs、skirt wool／pile、skin、hosiery 與 shadow entries。兩組 package／PE audit 均記錄無 MSYS2／MinGW runtime DLL imports、application 無 D3DCompiler runtime dependency，且 build-time shader_checker 未打包。
- 此 log 明確執行的是 `scripts/build.sh debug/release` 所帶的 regression targets；沒有獨立的 `make test` command line，故不把它寫成 `make test` 已執行。
- `tests/debug.log`：D3D11 Feature Level 11_1、3 個 background workers plus caller、8-slot GPU timestamp profiler 初始化；skin photo／dermis／grain、torso yoke／saddle／abdomen、briefs knit、skirt wool／pile、HOSIERY transparent 與兩腿 1024² yarn-shadow resources 均記錄建立成功；11 meshes upload；普通腿 patch、rise patch、release／settling／captured-hit re-grab、background orbit 路徑均留下 event。最後 renderer／CPU scene cleanup 完成，summary 為 957 frames、13 CPU metrics、2 GPU metrics、4 dropped、0 query errors。
- CPU QPC averages：`skirt.fixed.collision_projection` 0.4139 ms；`simulation.fixed_step_batch` 40.5640 ms；`skirt.render_flush` 20.0490 ms；`skirt.render_upload` 1.3988 ms；`skirt.fixed_step` 6.5411 ms；`stocking.fixed_step` 3.9243 ms；`stocking.derived_data` 9.8353 ms；`stocking.render_upload` 2.4008 ms。GPU timestamp averages：`renderer.scene_draw_gpu` 26.2997 ms（n=953）、`renderer.yarn_shadow_gpu` 0.7791 ms（n=469）。Scopes 有巢狀關係，不可相加；GPU scene scope 不含 yarn-shadow／Present，亦不是 full-frame time／FPS。
- 使用者本輪確認最新 Debug／Release 的所有畫面功能正常。此口述結果作為最新視覺 smoke-test 回報記錄；沒有附新的原始 screenshot，因此不將其擴張成 pixel diff、逐材質 reference comparison、D3D11 debug-layer hazard audit 或 120D 實物校準。
- 最新量測顯示 skirt collision projection scope 相對 render flush／stocking derived-data scope 較小；但只有單一 Debug trace、沒有 Release timings、沒有 before／after 相同軌跡，且 GPU scene draw 是多個 pass 的合計。故不能據此宣稱瓶頸已完整歸因或任何 optimization 已獲採納。下一步先凍結 correctness baseline 與可重複操作軌跡；除非取得 per-pass／A-B 證據，不擴大 solver 或 HLSL optimization。
- 本節不代表 Stage 3A／3B／4／5／6／7／8／9 全部完成。剩餘事項依各階段 gate：固定操作軌跡逐步 state comparison、必要的原始視覺證據、D3D11 debug-layer／resource hazard check、hardware／driver metadata、120D 樣本校準，以及完整 clean-machine release acceptance。

<a id="plan-36"></a>
## 36. 2026-12-20 camera-control trajectory regression（當時狀態；log 更新見 §37）

- 新增 silk_test_camera_input_trajectory（tests/math_test.c），把多段 unrestricted yaw／pitch、wheel zoom、RMB pan 串成一個固定操作序列。測試在 1920×1080、1024×768、2560×1440 等不同 viewport dimensions 間切換，逐次獨立核對 zoom 指數倍率及 view-plane anchor、pan 的 camera-basis focus 位移、quaternion／basis 正交性、camera radius／overview height，以及 focus 經 orthographic MVP 投影至畫面中心。
- 這是 camera API／數學層測試，不模擬 WndProc、WM_SIZE、pointer capture、gesture ownership、picker 或 focus-loss；不宣稱 HTML zoom anchor 等價（HTML 會先做 scene hit，Native 專案規格使用 camera-facing view plane），亦不覆蓋 HTML 的右鍵 orbit／pitch clamp（本專案分別覆寫為 pan／free pitch）。
- 本輪只修改 regression source 與規格／狀態文件，沒有更改 production camera、Win32 input、CPU solver、renderer、HLSL／CSO、Makefile、resource owners 或 manual logs。
- 最新人工 log correction：branch HEAD 的後續 commit e02ddcb 只更新 tests/compile.log／tests/debug.log，其 parent 是先前完成文件更新的 140ba629。因此 §35／本計畫先前的「logs 尚早於 Stage 5／edge-profile source」敘述已由目前 log snapshot 取代。現有 compile log 記錄 Debug／Release 各編譯 19 個 SM5.0 entrypoints 並完成 package／PE audit；Debug regression 為 3,259,226 assertions、113 fixed-step serial／parallel stocking-to-skirt trajectory match、jobs／wool tests PASS；Release 不執行獨立 regression executables。現有 debug log 正常啟動 FL 11_1，載入目前 materials／shadow resources，interaction log 包含普通／rise patch、release／settling／captured-hit re-grab、orbit 與 consumed skirt click，正常 shutdown。
- 目前 debug log 實際 shutdown summary 為 638 frames、13 CPU metrics、2 GPU metrics、4 dropped、0 query errors；過往文件的 957／1,158 frames、3,258,546 assertions 均為舊摘要，不能繼續當作目前值。使用者確認最新 Debug／Release 所有畫面功能正常；這是使用者實機視覺 smoke 回報，不是 pixel diff、per-material equivalence 或 debug-layer proof。
- 本輪新增 camera fixture 尚未在目標 MSYS2 UCRT64 執行；目前 log 不含此新測試。沒有執行新 Debug build／自動 regression，也沒有 Release build。環境無 MinGW-w64 UCRT64、Windows SDK／D3D11 runtime／D3DCompile，故不宣稱新 fixture PASS。下一次目標機 scripts/build.sh debug 會依 build policy 自動執行完整 regression；再執行 Release shader／package／PE audit，並確認新的 math assertion count。
- Stage 5 仍進行中。完成 camera API trajectory 後，仍需 Win32 message／capture-owner trajectory、HTML reference numerical golden data、stocking／contact／skirt／pose／strain／normal per-step comparison、D3D11 debug-layer hazard audit、必要的 per-material pixel evidence 與 hardware／driver／scene metadata。沒有同一軌跡 A/B，不擴大侵略性 solver／shader optimization。

<a id="plan-37"></a>
## 37. 2026-12-20 pointer-owner state extraction and current verification boundary

- 最新已完成的 target verification log snapshot 是 commit `d491075ce340c22290da3aece741e539a0d0a9c4`。其 `tests/compile.log` 記錄 Debug regression **3,259,510 assertions PASS**、113 fixed-step serial／parallel stocking-to-skirt trajectory matched、jobs regression 與 deterministic wool test；Debug／Release 各編譯 19 個 SM5.0 entrypoints，兩組 package／PE audit 均通過。Release 依 build policy 不執行獨立 regression executables。
- 同一 snapshot 的 `tests/debug.log` 記錄 D3D11 Feature Level 11_1、ordinary／rise patch、release settling、immediate re-grab、background orbit、正常 cleanup；summary 為 **502 frames、13 CPU metrics、2 GPU metrics、4 dropped、0 query errors**。GPU scopes：`renderer.scene_draw_gpu` 28.8406 ms（n=498），`renderer.yarn_shadow_gpu` 0.7662 ms（n=281）。Scopes 不是 full-frame time／FPS，CPU scope 也不可與 GPU scope 相加。
- 3,259,510 assertions 的 source snapshot 已含前一輪 `silk_test_camera_input_trajectory`；本輪 pointer-state source/test commits 發生在該 log commit 之後，不能用該數字宣稱新 fixture PASS。使用者另回報最新 Debug／Release 畫面功能正常；未提供新 PNG，故不視為 pixel diff 或 material equivalence。
- 本輪新增 `src/pointer_state.h`，以純 C header-only functions 管理 left-button owner、camera gesture、move dispatch 與 cancel/end transitions。Production `src/win32_app.c` 與 `tests/math_test.c` 共用同一邏輯；新增 `silk_test_pointer_state_transitions` 覆蓋 CONSUMED latch、orbit／stocking drag／PAN promotion、move dispatch、unmatched left-up during PAN、right-up during orbit 與 cancellation。Makefile `TEST_HEADERS` 已加入該 header。
- 此抽取不搬動 `SetCapture`／`ReleaseCapture`、focus／cursor、hit test、drag solver、client-coordinate conversion、resize／WM_SIZE 或 camera operations；所以新 fixture 只測 pure state transitions，不是 Win32 message／capture replay。沒有改動 `silk.html`、camera math、picker、CPU solver、renderer／resource owners、HLSL／CSO 或 manual logs；未從 `native-d3d11-foundation` 複製 code。
- 以 GCC 14.2、C11、pedantic、`-Wall -Wextra -Werror -Wstrict-prototypes` 對 portable helper 的獨立 harness 編譯與執行，涵蓋 owner transition 與 button-up isolation，PASS。這不是整個 `math_test.exe`，也不是 UCRT64／Windows build。該 header blob SHA 為 `253982dac9c47eaff22b8f3026b88e0d3b1df55a`，與本地 harness 編譯的 header bytes 相符。
- 本輪新增 source/test 尚待目標 UCRT64 Debug regression 及 Release build／package／PE audit；亦未執行 Windows capture/focus/resize replay。Stage 5 仍需 HTML numerical golden values／tolerance、實際 Win32 message/capture replay、pose／strain／normal per-step comparison 與 hardware／driver／scene metadata。Stage 3A／4 仍需 debug-layer／pixel evidence、no-tear 與 120D calibration；Stage 6 不做無 A/B 證據的 optimization。


<a id="plan-38"></a>
## 38. 2026-12-20 non-tear reflex reference trajectory regression

- tests/math_test.c 新增 silk_test_body_pose_reflex_reference：以獨立 test oracle 逐 display update 重建 silk.html tickReflex(dt) 的 non-tear load／onset／excitation／critical-damping／following／balance recurrence；每一步比較 native balance，並在 phase boundaries 將 silk_body_pose_apply 的左右 collider pose_amount 與 oracle active／contralateral pose 比較。
- 固定輸入涵蓋 tension 恰等於 0.065 的 gate、0.055 s onset crossing、上升／下降 load rate、變動 display dt、held side switching、release 時 stale tension、反側 re-grab、critically-damped recovery 與最終零狀態。Oracle 明確排除 reflex.pulse，因專案 no-tear scope 已排除 tear pulse；非破損 load-induced pose 保留。
- HTML source 已定位於 silk.html setLegPose／tickReflex 與 animate(ms)；函式來源／執行順序及 test map 已同步寫入 docs/SILK_REF.md、docs/IMPLEMENT_DETAIL.md。
- 目前 `tests/compile.log` 已記錄包含此 reflex fixture 的 Debug regression（3,261,268 assertions PASS）；Release 依 policy 跳過 regression executable，但完成 19 個 CSO 與 package／PE audit。這只核對 reflex／pose recurrence，不等同完整 HTML geometry golden dataset、Win32 capture replay 或 pixel equivalence。


<a id="plan-39"></a>
## 39. 2026-12-20 body-swing reference trajectory regression extension（當時紀錄；log 覆蓋狀態見 §35／§40）

- 擴充 `tests/math_test.c::silk_test_body_swing`，加入 450 個 1/90 s fixed steps 的 test-only HTML `physics(dt)` no-pinch oracle；三段 held pull 以變動 x／y target 與 tension 驅動，中間 release 並重新抓取，最後進入完整 settle。
- 每步獨立更新 tension decay／held tension、0.065／0.05 sway、62／6 velocity-first oscillator 與 offset；released steps 傳入 stale target／tension，並改變 target.z 以確認 no-pinch source path 不消費它。逐步比較 offset、velocity、tension；production C、main-loop ordering、solver、renderer 與 HLSL 不變。
- 本條保留新增 fixture 當時的驗證狀態：它尚未由當時的人工 log 覆蓋。後續 log 覆蓋證據已在本計畫階段表與 §40 更新，現況不可再以本歷史句判斷。body-transform regression 後續已由 3,265,333-assertion Debug log 覆蓋；§41 的 camera pointer-delta orbit regression 亦已由後續 3,265,455-assertion Debug log 覆蓋；Win32 event／capture replay 仍待目標機驗收。

<a id="plan-40"></a>
## 40. 2026-12-20 body-group transform evaluator and display-frame trajectory regression

- HTML reference is `silk.html:43865–43869`: after the fixed-step batch and `drape.flush()`, before render, the default path clamps the combined pull-swing／reflex Z angle to ±0.045, adds the elapsed-time breathing term, then derives world-X translation from the final rotation.
- `src/body_pose.c::silk_body_pose_evaluate_body_transform` now owns this pure mapping. `src/main.c::silk_main_update_body_transform` reads the current reflex balance and swing offset, calls the helper with display elapsed time, then commits a local candidate. The main-loop call site and fixed-step／render order are unchanged.
- `tests/math_test.c::silk_test_body_transform_animation` adds 450 variable-display-dt samples with independent expected rotation／translation, both clamp limits and failure-atomicity checks for invalid inputs. The test follows the HTML default breathing path; Native has no reduced-motion preference input yet.
- Recursive impact review covers the body_pose public header and implementation, sole main caller, test registration and existing Makefile source/header lists. `SilkBodyTransform` layout, app ownership, renderer／picker／drag／yarn-shadow consumers, constant-buffer ABI, D3D resource lifetime, solver order, HLSL／CSO and build policy are unchanged.
- At the time this source slice was introduced, the then-current logs predated both the body-transform helper and fixture. A subsequent manual log update recorded 3,265,333 Debug assertions and covered the 450-sample transform fixture. The later camera pointer-delta source／test slice in §41 is covered by the subsequent 3,265,455-assertion Debug log; this API-level regression does not verify native Win32 message／capture／focus replay.

<a id="plan-41"></a>
## 41. 2026-12-20 Win32 orbit pixel-delta mapping regression

- The WndProc previously converted `WM_MOUSEMOVE` pixel deltas to yaw／pitch inline. The exact mapping is now owned by `silk_camera_rotate_by_pointer_delta` in `src/camera.c` and declared in `src/camera.h`; WndProc calls that API. The values are unchanged: orbit width is `max(0.9×client_width,340)`, yaw is `−dx×2π/orbit_width`, and pitch is `dy×0.0021`.
- `silk_test_camera_orbit_trajectory_step` independently computes expected angles and compares the production helper's quaternion. The ordered camera trajectory now includes six client widths (320–3,440 pixels), checks the 340-pixel minimum clamp, and rejects NaN／infinity／zero width without partially changing the orientation.
- Recursive impact review: the only production pixel-to-orbit mapping was the WndProc ROTATE branch; direct quaternion rotation remains the low-level API. `Makefile` already includes `src/camera.c` in app and Debug-test sources and `src/camera.h` in test headers. PAN, wheel zoom, pointer owner／capture transitions, picking, drag, simulation, renderer, D3D resource ownership, shader ABI and Release policy are unchanged. No code was copied from `native-d3d11-foundation`.
- The latest manual `tests/compile.log` records 3,265,455 Debug assertions and includes `silk_test_camera_input_trajectory`; the log commit follows the source／test commit with no intervening C／HLSL changes. The latest `tests/debug.log` records 508 runtime frames. This verifies the API-level camera trajectory in Debug, while Release compile／shader／package／PE acceptance is recorded separately; neither log is a Win32 event replay or pixel-diff. Target-machine acceptance still requires real mouse／capture／focus／resize replay.

## IMPLEMENT_DETAIL 日期化 source／驗證紀錄
<a id="detail-history"></a>

以下保存原 `IMPLEMENT_DETAIL.md` 自原 §13 起的日期化追加內容。逐函式與 algorithm contracts 已回歸該文件 §§0–12；此處只作歷史追溯。

<a id="detail-13"></a>
## 13. 2026-12-19 release-settling input and render-collision follow-up

**Historical input state:** the pointer description below records the 2026-12-19 revision and is superseded by the region-aware current contract in §14.20.

### Pointer ownership versus retained solver state

A retained non-NONE stocking interaction kind means the solver patch still exists; it does not mean the pointer is still held. The current input owner is tracked separately by `SilkLeftButtonState`. The original 2026-12-19 implementation used NONE→CAMERA_ORBIT and treated other blocked surfaces as CONSUMED; this historical mapping was superseded by §14.20. At the 2026-12-19 snapshot, the mapping validated each nearest pick into BACKGROUND／STOCKING／SKIRT／OTHER／INVALID: BACKGROUND and OTHER→CAMERA_ORBIT; successfully initialized STOCKING→STOCKING_DRAG; SKIRT, invalid input and settling-time STOCKING→CONSUMED. The press-scoped owner remained immutable until release. No mouse-move path called the picker or changed region. A settling patch remained solver-owned after mouse-up, and a later left click on that hosiery was consumed until its own mouse-up. This historical settling rule was later superseded by §14.20's immediate park/re-grab path.

This only fixes pointer gating. Main-loop CPU phases remain synchronous and can still delay the message pump; frame drop and input ownership are separate acceptance questions.

### Render-vertex collision broadphase

`silk_skirt_collide_render_vertex` now uses the existing two-adjacent-row current maximum plus the same effective waist-dependent padding as a conservative squared-radius rejection. Because the exact collision sampler uses bilinear angular and height interpolation, a candidate support radius cannot exceed the maximum support in either adjacent height row. Definite misses skip the exact angular sample; candidates preserve the original exact sampler, padding and radial projection. The current maxima include stocking contact deposits and return to base maxima when contact is cleared. This does not change simulation-node collision, face correction order, render mapping, panel separation, or flush scheduling.

Regression samples fractional positions within every hull height interval and non-grid azimuths; it checks the invariant for base hull, after contact deposit, and after contact clear. This regression is source-only until executed by the target UCRT64 test binary.

### Baseline and limits

Latest pre-change Debug CPU profiles: fixed-step batch avg 44.3564 ms; render flush avg 24.4366 ms; stocking derived-data avg 12.8031 ms; skirt fixed-step avg 6.9016 ms; stocking fixed-step avg 3.7740 ms. Batch timing contains nested solver scopes; do not add nested averages to it. These are CPU measurements, not GPU timings or before/after evidence. No claim of performance gain can be made before identical UCRT64 Debug/Release tests and the same lift/release hardware scenario are rerun.


<a id="detail-14"></a>
## 14. 2026-12-19 synchronous CPU jobs and settling hit-test correction

### CPU job system is a core execution pillar

`src/jobs.c`／`src/jobs.h` now provide a bounded Windows worker pool and synchronous fork-join `silk_jobs_parallel_for`. The caller thread participates; up to eight background workers receive disjoint half-open ranges. The queue capacity is 128. Default worker count is logical processors minus one, clamped to [1,8]. A missing pool, small workload, or rejected enqueue runs the affected range on the caller thread. Every submitted range is joined before return; callback failure is aggregated without abandoning other ranges. This API intentionally does not expose detached/asynchronous jobs.

Runtime lifetime: WinMain initializes the pool before scene construction. Every dispatch returns before its caller can continue to the next dependent phase. Shutdown occurs after renderer destruction and before CPU scene owners are freed. Worker callbacks access CPU memory only; all D3D11 immediate-context calls remain on the renderer owner thread.

### Actual parallel ranges

| Module / function | Independent range | Join / serial dependency retained |
|---|---|---|
| `silk_scene_build_geometry` | Left/right leg skin + hosiery chart builders | Join before canonical rise graph and all dependent scene geometry |
| `silk_geometry_build_leg_colliders` | Left/right radial collider owners | Join before scene validation / publication |
| `silk_stocking_step_leg_patch` | Per-node velocity from old displacement snapshot | Join before serial integration / collision / face correction |
| `silk_stocking_step_rise_patch` | Per-node force/velocity from old displacement snapshot | Join before serial integration / collision / canonical copy fan-out |
| `silk_stocking_update_derived_data` | Two chart-local normals / bounds staging outputs | Rise-stitch joined normals, validation and commit remain ordered |
| Skirt render-map construction | Per-render-vertex four-node map | Join before use by the skirt solver |
| `silk_skirt_flush_render_mesh` | Per-render-vertex interpolation | Join before panel separation and derived mesh data |
| `silk_skirt_separate_panels` | Final per-column panel correction | Angle preparation and per-column row traversal remain ordered |
| Hem-facing update | Per-hem vertex construction | Join before normal generation / seam closure / bounds |

No multi-threading was added to stocking shared-face corrections, contact max reduction, skirt Verlet in-place integration, three-round in-place PBD, shared-vertex normal accumulation, periodic seam reduction, or edge-shadow bins. Their dependency/read-write sets are not disjoint under the current algorithms. In particular, changing the skirt PBD to Jacobi or reordering the original constraints would change the reference solver rather than merely improve scheduling.

### Settling click classification

The previous WndProc skipped `silk_renderer_pick_surface` while a release-settling patch existed, then fell through to the camera ROTATE path. Since the retained patch kind describes solver ownership rather than a physically held pointer, any left click during settling could be interpreted as background orbit, even above visible hosiery.

The 2026-12-19 WndProc revision performed nearest-hit classification during settling: BLOCKED and settling-time STOCKING hits were consumed, and NONE alone started orbit. That was the behavior at that revision, not the current routing rule. §14.20 supersedes that intermediate behavior with explicit region classification and immediate re-grab: OTHER surfaces can orbit, SKIRT remains consumed pending its own drag state, and a STOCKING hit during settling parks the released patch before constructing a replacement from the captured hit. The earlier recommendation for a future topology/state-rebase feature is historical; the current implementation uses the source park semantics and captured-hit builders described in §14.20.

### Verification status

The user reports that the pre-change Debug and Release builds both show correct stocking-to-skirt response and noticeably improved frame pacing; their remaining issue was the settling-period click classification. These are user-provided hardware observations, not a test of the new source. The new job core, range callbacks, WndProc fix, and regression tests have **not** been compiled or run in the target MSYS2 UCRT64 / Windows D3D11.1 environment here. Existing `tests/compile.log` and `tests/debug.log` predate these source changes and remain untouched; they are not evidence for this update.


<a id="detail-1420"></a>
## 14.20 2026-12-20 left-button hit-region classification and gesture ownership

The left-button gesture is a press-scoped transaction. `WM_LBUTTONDOWN` first assigns `SILK_LEFT_BUTTON_STATE_CONSUMED`, captures the window, validates the current viewport, and performs exactly one nearest-hit query. The input-facing region classifier validates the disposition/surface pair before the owner is changed.

| `SilkRendererPickRegion` | Meaning | Left-button owner | `WM_MOUSEMOVE` |
|---|---|---|---|
| `BACKGROUND` | `NONE` disposition paired with `NONE` surface | `CAMERA_ORBIT` | Rotate camera only |
| `OTHER` | Nearest hit is torso／abdomen／leg skin／pelvic saddle／briefs; outside hosiery/skirt regions | `CAMERA_ORBIT` | Rotate camera only |
| `STOCKING` | Nearest hit is left or right stocking | `STOCKING_DRAG` after patch and drag initialization succeed | Update selected ordinary／rise patch target only |
| `SKIRT` | Nearest hit is skirt outer／waistband／hem-facing | `CONSUMED` until release; native skirt drag is not implemented | Ignore movement |
| `INVALID` | Null pick or inconsistent/unknown disposition-surface pair | `CONSUMED` until release | Ignore movement |

When the first nearest hit is STOCKING while a previous stocking interaction is release-settling, the handler does not consume the click. It calls silk_stocking_park_released_patch() for the initialized released patch, clears the old interaction, and continues patch construction using the hit captured before parking. This deliberately does not issue a second ray query: silk.html beginGrab() obtains the hit point, triangle, barycentric coordinates and UV first, calls parkPatch(), then builds the new patch from those saved values. Native's normal builders intentionally require a static rest-chart hit, while the renderer picker reads current/deformed stocking positions. Reusing the captured dynamic `pick.position` with the normal builder would fail its 0.0001 rest-position comparison after park. The re-grab path therefore uses `silk_stocking_build_leg_patch_from_captured_hit()`／`silk_stocking_build_rise_patch_from_captured_hit()`: these variants keep the original contact for drag-plane anchoring and rise BFS, while still validating triangle indices, barycentric weights and UV against rest topology. The ordinary static builders remain strict and unchanged. A successful park restores the affected chart(s) to rest positions, rest normals, zero stretch and rest bounds before the replacement grab; this may visibly snap the remainder of the old rebound to rest, matching the source parkPatch() contract rather than blending two active patches. If park validation fails, the click remains CONSUMED and the previous solver state is left intact. Clicks on BACKGROUND／OTHER during settling keep the old patch alive and route to orbit; SKIRT／INVALID, stale viewport, picker failure and patch/drag setup failure remain CONSUMED. The default CONSUMED assignment prevents a failed or partially initialized gesture from falling through into orbit or a solver. The nearest-hit result is never bypassed: an OTHER surface may start orbit because that is the selected control mapping, not because the picker re-tests through that surface.

The skirt region is deliberately not mapped to STOCKING_DRAG. The original application has a separate skirt drape interaction, but the native branch does not yet have its skirt drag state/target lifecycle. A future implementation must introduce a dedicated skirt-drag owner and corresponding pointer-move/release/solver path. Until then a skirt press is consumed and cannot accidentally start hosiery physics or camera orbit.

The owner remains immutable until `WM_LBUTTONUP` or cancellation. `WM_MOUSEMOVE` does not call the picker or change region. `WM_LBUTTONUP` ends only the left owner and sets it to NONE; a stocking patch releases `held` but remains alive for CPU release settling. `WM_KILLFOCUS`, `WM_CAPTURECHANGED`, `WM_CANCELMODE`, application deactivation, close/destroy and main shutdown use common cleanup to end both left and right gesture owners, clear left state and camera gesture, then release shared capture once. Wheel zoom and competing mouse gestures remain gated while a left owner is active.

Regression coverage in `tests/math_test.c` checks every known region surface, both hosiery sides, empty background, null pick, inconsistent disposition/surface pairs and unknown enum values. The nearest-hit fixture checks real SKIRT, STOCKING, OTHER and BACKGROUND mappings. A further `silk_test_stocking_release_patch_replacement()` fixture rejects parking while held, uses nonzero deformed contacts, verifies strict rest-hit builders reject them while captured-hit builders accept them, then verifies ordinary and cross-chart rise parking restores positions／normals／stretch／bounds and rebuilds both patch types from the same pre-park captured hit. These additions are source-level tests until run by the target UCRT64 build.

**Manual target regression matrix:** (1) press on either stocking chart, move across skirt／other surface／background, and confirm the original stocking patch alone receives updates; (2) press on skirt outer／waistband／hem-facing and confirm CONSUMED until up, with no orbit or stocking patch; (3) press on body／skin／saddle／briefs and confirm CAMERA_ORBIT; (4) press on empty background and confirm CAMERA_ORBIT; (5) during release settling, click hosiery before and after several solver steps and confirm the old patch is parked and the same press starts a new ordinary／rise patch; verify the first click uses its captured pre-park hit and the mesh is restored to rest before the new patch advances; (6) during settling click BACKGROUND／OTHER and confirm orbit without parking the old patch; (7) verify SKIRT／INVALID remain CONSUMED; (8) release each owner outside the client area, force focus/capture loss, and confirm the common cleanup clears both gesture states; (9) verify unrelated left-up does not terminate right PAN.

The previous validation set is marked PASS on the user's explicit confirmation in this conversation; its logs were not re-read. This confirmation applies to the pre-existing baseline, not automatically to the new immediate re-grab implementation. The new park/replacement regression source and Win32/D3D upload path still require target MSYS2 UCRT64 Debug／Release build, `make test`, package／PE audit and Windows D3D11.1 runtime acceptance.

<a id="detail-1424"></a>
## 14.24 2026-12-20 display-frame reflex／bilateral leg-pose integration

本輪依 §4.9／silk.html §43325–43530 新增 src/body_pose.h／src/body_pose.c。Owner 由 SilkApp 持有，初始化於 scene geometry build／validation 後、renderer/window 建立前；shutdown 時先 join jobs，再 destroy pose owner，最後 destroy scene。Controller 保留 onset、excitation、lastLoad、active side、following、balance 與 critically-damped value／velocity；loaded 條件為 held 且 tension>0.065，onset threshold 0.055 s。tear pulse／damage relief 不移植。Balance state 已於後續 §14.33 由 `silk_main_update_body_transform` 消費；本節記錄的是 pose controller 初次接入時的狀態。

Pose application 在 display frame、fixed accumulator 前執行。每個 geometry row 先取 silk_geometry_sample_leg_pose_travel 的 full-load offset，再乘該側 current pose amount；同一 amount 亦套用至 collider row centers。Candidate skin／hosiery arrays 先重建 normals／bounds、rest wale 與 cross-chart rise normals，再驗證兩側 collider rows，完成後才發布。若無 active patch，current hosiery positions 直接回到 posed rest；若有 ordinary／rise patch，保留 current-minus-old-rest displacement。Commit 時亦將 active patch node 的 rest_normal、previous_position rebase 到新 posed surface，displacement／velocity 與原始 drag anchor 不清除。這對應 HTML setLegPose 的 live-patch branch，並避免 native solver 在下一 fixed step 將 pose movement 當成 velocity。

src/stocking.c strain anchor load 已從 current_anchor - drag.anchor_rest_position 改為 current_anchor - mesh->rest_positions[anchor]；drag.anchor_rest_position 仍留在 solver target offset equation。這是分離 fabric strain 與 initial drag anchor reference 所必需，否則 reflex rest translation 會誤報為絲襪拉伸負載。

Renderer leg skin slots 2／3 改用 DYNAMIC／CPU_WRITE vertex buffers，silk_renderer_update_leg_skin_meshes 在 CPU geometry transaction 後更新。Stocking slots 6／7、skirt slots 8／9 仍依原本 post-solver／post-flush 時點更新。新 test source 涵蓋 full-load sampler sign／range、pose amount scaling、bilateral skin／hosiery movement、collider center、active patch frame rebase、release restore 與 unchanged no-op。

本節是 2026-12-20 display-frame pose integration 的歷史切片；其當時未完成項目已由後續 source slices 推進：pull-swing 於 §26 接線，body-group transform／world matrix 與 transform-aware picker／renderer／yarn-shadow light mapping 於 §14.33 接線；skin maps／skin shader／PCF receiver 與 hosiery transparent ordering 於 §§14.28–14.31 接線。這些均為 source integration，目標 UCRT64／D3D11.1 build、math tests、debug-layer 與視覺驗收仍待執行。Skirt wool／pile material 已於 §7.10.6 source-integrated，目標驗收仍待完成。

<a id="detail-1428"></a>
## 14.28 2026-12-20 independent skin maps／WIC loader／yarn-shadow receiver

本節記錄 HOSIERY 外觀的 skin-side consumer source slice；不代表 Stage 3A 已通過目標平台驗收。

### 資產及 owner

- 既有 textures/skin_dermis.jpg（768×768）、textures/skin_grain.png（192×192）、textures/skin_photo.png（256×512）維持三個獨立 asset、三個 ID3D11Texture2D 與三個 SRV。它們是 skin appearance maps，不是 hosiery yarn tile；本 branch 固定 patterned=0，不應為 plain black 120D 另造 pattern-only texture。
- src/resources.c 以 GetModuleFileNameW 建立 executable-adjacent textures/ absolute path，透過 WIC decoder frame 0 → GUID_WICPixelFormat32bppRGBA converter → dimensions/overflow validation → CopyPixels 取得 top-down RGBA8。
- CoInitializeEx(COINIT_MULTITHREADED) 只有在 SUCCEEDED 時配對 CoUninitialize；RPC_E_CHANGED_MODE 沿用呼叫執行緒原 apartment，不執行錯誤的 uninitialize。WIC factory／decoder／frame／converter 只在 loader scope 存活；D3D texture／SRV 由 renderer owner 持有並在共同 destroy 釋放。
- WIC top-down row 0 對應 D3D texture v=0。原 HTML TextureLoader 的 flipY 是對 OpenGL upload convention 的補償；D3D11 不再做第二次 vertical flip。這項座標判斷仍須在 Windows 畫面驗證。
- Photo 使用 linear clamp sampler；dermis 使用 wrap／anisotropy 8；grain 使用 wrap／anisotropy 4。RGBA8 UNORM 不會自動將 dermis/grain packed data 當 sRGB 轉換。Mip autogen 僅在 format support 同時允許 MIP_AUTOGEN 與 render-target 時啟用，否則退化成 single-level texture。

### Skin shader／binding ABI

shaders/skin.hlsl 的 skin_vs_main／skin_ps_main 由既有 tests/shader_checker.c 編譯為 SM5.0。POSITION/NORMAL 使用既有 24-byte SilkRendererDebugVertex slot 0；TEXCOORD0 使用獨立 8-byte immutable SilkRendererSkinVertex slot 1。UV 不屬於 pose transaction 的 mutable fields；pose 只更新既有 dynamic position/normal VB。

| HLSL slot | Resource | Owner |
|---|---|---|
| t0／s0 | skin photo | skin_photo_texture／linear clamp |
| t1／s1 | packed dermis | skin_dermis_texture／wrap anisotropy 8 |
| t2／s2 | skin grain | skin_grain_texture／wrap anisotropy 4 |
| t3／s3 | 192×1 skirt edge／hem input | existing edge SRV／wrap |
| t4／s4 | this leg's depth | per-leg R32_FLOAT SRV／point clamp |
| t5／s4 | this leg's intact-yarn coverage | per-leg RGBA8 SRV／point clamp |

C SilkRendererSkinConstants 與 HLSL SilkSkinConstants 為 160 bytes：mvp[16]、已完成 D3D [0,1] UV/depth bias 的 yarn_light_matrix[16]、view_direction[4]、skin_parameters[4]。_Static_assert 固定總大小及各 register-boundary offsets。左右 skin owner 分別套用 HTML 的 side 與 skinOffset 參數；不要把這些值與 hosiery chart side 混為一談。

### Yarn contact／pass order

- Skin pixel shader 對該腿 local position 乘已 bias 的 row-vector light matrix；矩陣不再重複乘 bias。UV／depth 出界直接不接收 yarn shadow。
- Weighted 3×3 PCF 延用 §7.10.2 的 bias、depth gap、distance-dependent step、coverage (R×0.15 + G×0.40)、contact attenuation 與 16-weight normalization。Caster 的 G/fray channel 目前固定為 0；保留公式是為了完整對應 reference contract，不代表啟用 damage/fray feature。
- Opaque skin depth pass 在 hosiery transparent pass 前執行；每腿只取相同 index 的 depth／coverage SRV。Draw 後解除 t0…t5 SRV，避免下一 display frame 將同一資源重新綁成 offscreen RTV／DSV 時觸發 D3D11 resource hazard。D3D immediate context 操作仍只在 renderer owner thread。
- Makefile 將 src/resources.c 加入 application sources，link ole32／windowscodecs，並以既有 shader checker 建立 skin_vs.cso／skin_ps.cso。runtime_dirs／package 原有 texture staging 規則不變。

### 尚未驗證／不可宣稱

這是 source integration，不是 compiler 或畫面 PASS。當前執行環境沒有 MSYS2 UCRT64／MinGW-w64、Windows SDK、D3DCompiler 或 D3D11.1 runtime；WIC ABI、SM5 compile、Debug／Release link、D3D debug-layer hazards、texture orientation、material output、PCF direction／bias 與 sRGB RTV output 均未經目標平台驗證。Renderer source 已採 UNORM swap chain + UNORM_SRGB RTV，尚不可宣稱實際畫面已正確轉換。不得據此宣稱 120D 材質已校準或 Stage 3A 完成。


<a id="detail-1429"></a>
## 14.29 2026-12-20 pose displacement exactness／sRGB backbuffer output

### Pose transaction correction
- src/body_pose.c 的 active-patch path 現在先計算 old_current - old_rest，再把 displacement 加到 new_rest。當舊 current 與 old rest 相同，差向量精確為零，輸出 position 因而與新 rest position 逐分量相同；非零 patch displacement 仍被帶入新 pose。
- tests/math_test.c 對 x／y／z 三分量加入 exact-rest assertion，另加入非零 current displacement preservation regression。這針對測試所見的一 ULP 殘差，不修改 rest generation、patch anchor 或 pose travel。

### Output color-space path
- Swap chain 仍為 DXGI_FORMAT_R8G8B8A8_UNORM；renderer 明確建立 DXGI_FORMAT_R8G8B8A8_UNORM_SRGB render-target view，並於 device initialization 驗證該 format 支援 render-target 與 blending。
- 此 RTV 負責唯一一次 linear-to-sRGB output conversion；HLSL 不再做手動 gamma encoding。Feature Level 11_1 的 sRGB render-target blending 在 linear space 執行。
- Photo／dermis／grain 各自維持既有 UNORM sampling 語意；hem edge、depth、coverage 等資料資源仍走 linear/data path，沒有將 data texture 改成 sRGB SRV。

### Recursive impact review／verification
- Pose arithmetic 改動僅改變浮點運算結合順序；rest generation、collider rows、patch anchoring、normals、skirt solver 與 renderer upload contract 不變。
- sRGB 使用既有 renderer-owned RTV；opaque skin、透明 hosiery、white clear 與 shadow pass restore 沿用該 view，未增加 GPU resource、COM owner 或 cleanup path。Swap-chain underlying resource format 不變；destroy 仍先釋放 RTV，再釋放 swap chain。
- Microsoft API basis: https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/converting-data-color-space (documents an sRGB RTV over a UNORM swap-chain backbuffer); https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ns-d3d11-d3d11_blend_desc (Feature Levels above 9_3 blend sRGB targets in linear space).
- No target UCRT64／Windows SDK／D3DCompiler／D3D11.1 runtime is available here. Source and regression have not been compiled or executed; texture orientation, sRGB output, alpha blending and PCF still need target-runtime acceptance. This is not a PASS and Stage 3A remains incomplete.

<a id="detail-1430"></a>
## 14.30 2026-12-20 body pull-swing fixed-step source integration

### Source semantics and ownership
- 原始來源是 silk.html 的 physics(dt)，函式位於 [lines 43,133–43,145](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43133-L43145)。每一步先在沒有 held pull 時令 tension 依 exp(-9dt) 衰減，再取 held drag target，計算 swayX=target.x×0.065／swayY=target.y×0.05，按 spring=62／damping=6 更新 velocity，最後以新 velocity 更新 x／y offset；之後才執行 stocking solver。原頁另有 skirt pinch forcing，本專案不移植 pinch。
- Native 新增 app-owned SilkBodySwing：offset_x／offset_y／velocity_x／velocity_y／tension。State 由 SilkApp.body_swing 持有；沒有額外 allocation／cleanup owner。
- silk_body_swing_step 驗證 swing state、dt、held、body-local target 與 tension 全部有效後，在 candidate copy 上完成更新，finite checks 通過才 commit。dt 上限配合 display-clock clamp；main 僅傳入固定 1/90 s。Held 時 tension 由 drag input 更新；released／absent 時以 exp(-9dt) 衰減。Target 只在 held 時提供 forcing。
- silk_main_fixed_substep 在 transient contact clear 之後、stocking solver 之前呼叫一次；即使 patch release-settling 已結束或沒有 patch，也仍更新 oscillator。Substep 後續順序維持 stocking solve／contact deposit → skirt solver，沒有改變 solver ownership 或 D3D immediate-context ownership。

### Regression and limits
- tests/math_test.c 新增固定 dt 的 held response、no-force release settle、tension decay、release 時忽略 stale target，以及負 dt／invalid held／NaN target／NaN tension 的 failure-atomicity checks。Test 已加入 make test 既有 math_test target；本輪未執行。
- 此 source slice 只建立 pull-swing numerical state。Body rotation.z、body.position.x、world matrix、body quaternion／world-space picker conversion、renderer transforms、yarn-shadow light transform／dirty key 尚未接線；不能宣稱視覺 body swing 或完整 body transform 已完成。
- 本環境沒有 MSYS2 UCRT64／MinGW-w64、Windows SDK／D3DCompiler／D3D11.1 runtime；沒有執行 Debug／Release build、make test、shader checker 或實機驗收。Stage 3A／3B／4 仍 incomplete。


<a id="detail-1431"></a>
## 14.31 2026-12-20 disjoint-node skirt collision projection

### Partition boundary and execution order

`silk_skirt_simulation_step_internal` 仍保留 serial Verlet integration 與三輪 in-place PBD edge traversal。每輪的 edge constraints 完成後，才執行獨立的 node collision projection；新增 `silk_skirt_simulation_collide_range`，以既有 `silk_jobs_parallel_for` 將 node index 切成互不重疊的 half-open ranges（minimum grain 64）。

每個 callback：
- 讀取共享且在整段 collision phase 內不變的 collision hull，以及該 node 的 mobility／clearance／position；
- 只修改自己負責的 `positions[node]`，不讀寫其他 node 的 position；
- 不修改 contact hull、simulation flags 或 renderer resources。

`parallel_for` 是 synchronous：所有 range callback 完成後才返回，因此下一輪 PBD edge traversal 不會與前一輪 collision projection 重疊。沒有 worker pool 或 queue submission fallback 時，沿用 caller-thread serial execution。Callback failure 會在 barrier 後回傳失敗，呼叫端維持原本 solver failure path。

### Instrumentation and regression

- Debug profile 新增 `skirt.fixed.collision_projection`，計量每輪整個同步 `silk_jobs_parallel_for` dispatch（包含 caller／worker ranges 的執行與 join barrier），不是單一 callback 或每個 range 各自的時間；Release 的 debug macros 仍為 no-op。既有 `skirt.fixed_step` 與 `simulation.fixed_step_batch` scope 不變，巢狀指標不可相加。
- `tests/math_test.c` 新增 serial-fallback／worker-pool equivalence fixture：同一份 initialized calm state 分別在 pool shutdown 與兩個 worker 的 pool 中執行相同 fixed step，逐 node exact 比較 current／previous position，並比對 awake、dirty、gust cycle 與 wind state；完成後重設兩份 simulation，並恢復測試主流程的 worker pool。
- 這項比較檢查的是本輪 collision range 的確定性與 state equivalence，不表示測試已執行，也不單獨證明 frame-time 改善。

### Recursive impact review and acceptance gate

此切片只把原有每輪 collision node loop 換成 synchronous disjoint ranges；碰撞函式與參數、三輪次序、edge traversal、Verlet integration、calm-pose settle、contact deposit、render flush、shared-vertex normals、seam／edge-shadow reductions、CPU/GPU ownership與 D3D11 immediate-context thread 均不變。Range callback 不分配記憶體、不持有長生命週期 owner，也不增加 cleanup route。

最新人工測試 snapshot `585e5a2c22442108e96ad1c873659382199862d6` 已涵蓋此 collision-range source 與 math regression：Debug／Release math tests 各通過 3,258,546 assertions，jobs test pass；Debug log 的 `skirt.fixed.collision_projection` n=21,630、平均 0.4364 ms。這是 CPU QPC dispatch scope，不能單獨證明相對 serial 的 A/B 效能改善，也不是 GPU timing。沒有相同 trajectory 的 pre/post baseline；掉幀依使用者本次指示暫不處理。

<a id="detail-1432"></a>
## 14.32 2026-12-20 Windows legacy identifier collision and optimization gate

### Identifier collision correction

src/skirt.c 的 silk_skirt_separate_panels 原先使用裸識別字 near 作為欄位參考角。af185881fc04390da76cf84dacacffa6d8a23465 將 #include "debug.h" 加入同一 translation unit；src/debug.h 直接包含 <windows.h>。Windows compatibility headers 在部分 SDK／工具鏈組態中會將 near／far 定義成空 macro，因此 preprocessor 可能在編譯該區域宣告時刪除識別字。此名稱不是現代 C 標準保留字；風險來自 Windows legacy compatibility macro 的 token substitution。

此技術判斷可由以下可公開核對來源交叉確認：Microsoft Q&A〈Why this program with near pointer doesn't work?〉（提問者 Debojit Acharjee；Minxin Yu，Microsoft External Staff，2023-07-31 回覆，展示 minwindef.h 的 near macro）：https://learn.microsoft.com/en-nz/answers/questions/1338523/why-this-program-with-near-pointer-doesnt-work；GitHub issue #1486〈Windows build fails: near/far are empty macros from <windows.h> (compiler.hpp prefetch, deepseek41 prefill.cpp)〉（slavinjo，2026-12-05，記錄 Windows SDK 10.0.26100／MSVC 環境的同類編譯錯誤）：https://github.com/jesdga95/basalt/issues/1486；MinGW issue #2144〈windef.h defines for "far" and "near" should not be set by default〉（David Mathog，2013-12-04，記錄舊版 windef.h 宏污染識別字）：https://sourceforge.net/p/mingw/bugs/2144/。後兩者為其他專案／工具鏈的案例，只用於佐證 Windows header 的相容性風險，不代表 SILK 本身使用相同編譯器版本或 SDK。

本輪將變數改名為 column_reference_angle，所有運算式及執行順序保持不變。src/renderer_pick.h 註解中的自然語言 near/far 仍保留，因它不是 C 識別字。docs/NAMING_CONVENTIONS.md §2.3.1 新增跨平台 SDK／compiler macro 避用規則；不允許以 #undef 或 include 順序作為 workaround。

### 遞迴影響檢查

- 變更只涉及 silk_skirt_separate_panels 內單一區域變數宣告及其一處讀取；型別、初值、浮點運算、rounding、陣列寫入及迴圈次序完全不變。
- 無 ABI、struct layout、公開 header、shader interface、資源 ownership、job range、solver state 或 cleanup path 變動。
- 全 repository 的 C／H／HLSL 自有識別字應避免裸 near／far；註解、字串及平台 API 的固定名稱不做機械式替換。

### 性能回報與下一個切片

使用者本輪口頭回報 Debug／Release 均較前改善但仍有輕微掉幀，Release 主觀感受較佳；本輪沒有新的實機圖片。最新可讀 tests/debug.log 為 2,379 frames，CPU scope 平均值包括 simulation.fixed_step_batch 41.5968 ms、skirt.render_flush 21.5670 ms、skirt.fixed_step 7.4563 ms、stocking.fixed_step 4.0768 ms、stocking.derived_data 9.9585 ms 及 skirt.render_upload 1.4897 ms。這些 scope 有巢狀關係，不可相加；也不是 GPU timestamp、完整 frame time 或掉幀計數。此 log 沒有新加的 skirt.fixed.collision_projection scope，亦沒有 Release timing，因此不能驗證該 parallel collision slice 的效益，也不能由它判斷 Release 優於 Debug。

本節當時排定的 body transform 後續切片已由 §14.33 完成 source integration；目標 UCRT64 build／test 與 D3D11.1 視覺驗收仍待執行。新的性能基線與不擴大侵略性 solver 優化的決策更新見 docs/WORK_STATUS.md §29、docs/IMPLEMENT_PLAN.md §29。


<a id="detail-1433"></a>
## 14.33 2026-12-20 source-derived body-group rigid transform

### HTML semantic contract

silk.html 建立一個共同 body group（約 line 38645），skin、hosiery、briefs、skirt、hem-facing 與 waistband geometry 均為其 children；HemisphereLight 與 DirectionalLight 則位於 scene root（約 lines 42158–42161），不隨 body group 旋轉。animate(ms) 在 fixed-step simulation／drape flush 後、render 前更新 body transform（lines 43865–43869）：rotation 由 pull-swing、reflex balance 與 elapsed breathing 項組成，world-X translation 為 sin(rotation) * 0.22。本專案沒有 reduced-motion UI，因此 Native 保留預設 breathing 項。

### Native mapping

- src/silk_types.h — SilkBodyTransform 只保存 Z rotation 與 world-X translation；src/math.c／src/silk_math.h 提供 point／vector local↔world、row-vector body matrix 與 body_matrix * view_projection composition。這是 rigid transform，無 scale／shear；normal 的 inverse-transpose 等於相同 rotation。
- src/main.c — silk_main_update_body_transform 透過 silk_body_pose_get_reflex_balance 讀取 reflex balance，結合 SilkBodySwing.offset_x 與 display elapsed clock，按 HTML formula 算出 rotation／translation；在 fixed-step batch、derived-data／dynamic upload 後、silk_renderer_draw_frame 前更新。
- src/renderer.c／.h — 所有 body-owned meshes 使用同一 composed MVP；Solid／Skin constant buffers 帶入 body rotation。Solid normals 轉 world space；Skin shader 保留 local position 給 hem／seat／material functions，另以 body rotation 將 shading normals 轉 world space。HOSIERY geometry／normals 保留 local space，renderer 將 world view／key／edge light directions inverse-transform 到 local，避免重複轉 mesh vertices。
- src/renderer_pick.c／.h — pointer ray 先在 world space 建立，再 inverse-transform 成 body-local ray 與 CPU local meshes 相交；SilkRendererPick.position 仍為 body-local，供原有 patch／solver 使用。
- src/stocking.c／.h、src/win32_app.c — hit point 經 body transform 轉成 world-space drag anchor；camera-facing plane 保持 world-space；pointer delta／plane-depth correction 再 inverse-transform 為 target_body_local。這與 HTML beginGrab() 的 body.worldToLocal(point)、保留 worldAnchor／dragPlane，以及 targetFromVector() 的 inverse quaternion mapping 一致。
- Yarn shadow：caster／receiver 的 stocking positions 與 yarn_light_matrix 仍是 body-local，不將 body matrix 重複乘入 shadow projection。renderer 將固定 world light direction (-0.73, 0.52, 0.87) inverse-transform 到 body-local，並沿用 HTML yarnShadows() 的 squared-direction threshold 0.000018；shadow 只在 stocking geometry version 改變或 local light direction 差值超過門檻時刷新。Body translation 不改變 local shadow projection。新增 renderer.yarn_shadow_update Debug CPU scope。
- 不新增 D3D resource／COM owner；既有 constant-buffer layout 變更由 C sizeof／offsetof assertions 保護：Solid 144 bytes、Skin 224 bytes。shaders/solid.hlsl／shaders/skin.hlsl 使用 row-major body rotation；shaders/hosiery.hlsl 與 shaders/hosiery_shadow.hlsl 不需改變 local-space interface。

### Regression and recursive impact

tests/math_test.c 新增 silk_test_body_transform_math，覆蓋 point／vector round-trip、body matrix、MVP composition 與 failure atomicity；picker nearest-surface fixture 增加 inverse-ray regression；drag fixture 改用 SilkBodyTransform，測試 world anchor 轉換與 local target。這些是新增 regression source，尚未在目標機執行。

CPU geometry／solver／collider／patch topology、camera controls、fixed-step order、PBD／collision scheduling、GPU resource ownership、D3D11 immediate-context thread、swap chain、render target 與 cleanup order均未改動。現有 mouse orbit／pan／zoom API 不變。Body group transform 只作用於 rendering／input coordinate mapping；不將 CPU-authoritative simulation state 搬至 world space。

### Acceptance boundary

本節 body-transform source 先於最新人工測試紀錄；最新 `tests/compile.log`／`tests/debug.log` 所屬 commit 為 `585e5a2c22442108e96ad1c873659382199862d6`，其測試已涵蓋 body-transform／144-byte Solid CB／224-byte Skin CB 與 `src/renderer.c` 的 math-header fix；但不涵蓋後續 GPU profiler source commits `0242306b4cfd9dc3e2c7c12c31c564de4e9ebf02`／`54127ea6f2181c1796a18c5c07216fc60207d327`。該 log 之後的 profiler 仍須在目標 UCRT64 build、`make test`、shader checker／PE audit 與 FL 11_1 runtime 驗證；口述視覺 PASS 另見本次工作報告。



<a id="detail-1434"></a>
## 14.34 2026-12-20 Debug-only non-blocking GPU timestamp profiler

### Query ownership and schedule

- `src/renderer.h` 讓 `SilkRenderer` 在 `SILK_DEBUG` 下持有 8 個 query slots；每 slot 具一個 `D3D11_QUERY_TIMESTAMP_DISJOINT` 及 scene／yarn-shadow 起訖 timestamp。Query objects 由 renderer device 建立，僅 renderer-owning thread 的 immediate context 操作；CPU jobs 不接觸 context。
- 每個 render frame 最多 Begin／End 一次 disjoint query。`GetData` 最早在 3 個後續 frame 之後開始輪詢；每次 `draw_frame` 只 poll 最舊 slot 一次。`S_FALSE` 保留 slot，不 busy-loop；ring 滿時丟棄新樣本並累計 dropped。
- 以 `D3D11_ASYNC_GETDATA_DONOTFLUSH` 輪詢，不呼叫 `Flush`／不同步等待。Disjoint 或 Frequency=0 的結果不換算；有效頻率存於 slot 的 `timestamp_frequency`，避免與 frame index 混用。
- Query create／GetData failure 會記錄錯誤並停用 profiler，不使 query-support failure 成為 renderer 初始化的必要條件。Draw 中途失敗會 End disjoint 並將 slot 標為 discarded；shutdown 不等待未 ready queries。

### Measurement scope

- `renderer.scene_draw_gpu`：從主 back-buffer clear 前的 scene marker 至 opaque／skin／hosiery draws 結束後；包含 back-buffer clear 和 scene draws，不包括 yarn-shadow caster 或 swap-chain `Present`。
- `renderer.yarn_shadow_gpu`：只在 `silk_renderer_update_yarn_shadow` 判定 dirty 並實際提交兩腿 caster redraw 時記錄；cache hit 不記錄 0 ms，也不產生虛構 pass 樣本。
- GPU summary 於既有 shutdown summary 列出各 label 的 count、average、min、max、total，並列 `gpu_dropped`／`gpu_query_errors`。這些 scope 不是完整 frame time，不等同 FPS，也不能直接與 CPU QPC scopes 相加。

### Recursive impact and verification boundary

- Query COM owners 在 `silk_renderer_destroy` 的 `ClearState` 之後、context/device release 之前釋放；renderer partial initialization／query creation failure 可重入同一 cleanup，未完成 slot 只計入 dropped。
- `SILK_DEBUG` 以外不建立 profiler state／query objects；`scripts/build.sh release` 的 app 不帶 profiler，shader checker 的 build-time D3DCompiler 路徑不變。
- 本次沒有修改 HLSL、CSO、material constant buffers、shader slots、D3D resources used by scene rendering、camera、input、CPU solver、fixed-step schedule、CPU jobs 或 render ordering。白色 diagnostic background 保留。
- Source commits：`0242306b4cfd9dc3e2c7c12c31c564de4e9ebf02` 加入 profiler；`54127ea6f2181c1796a18c5c07216fc60207d327` 修正 5 個失敗分支，確保 profiler abort hook 不改變原本 `if` 的控制範圍。
- `3284cde0b156bb571c3e3c5eff51914bb77fc02c` 將六個 `Begin`／`End` 呼叫的 `ID3D11Query *` 引數明確轉型為 `ID3D11Asynchronous *`。Query slot fields、CreateQuery output、GetData results、Release calls、COM reference ownership 與 query issue／poll order 均不變。
- 六個 `Begin`／`End` pointer-type compiler diagnostics 已由 source commit `3284cde0b156bb571c3e3c5eff51914bb77fc02c` 修正。其後最新 `tests/compile.log` 已涵蓋 19 個 SM5.0 entries（Debug／Release 各一輪）、math/jobs/wool test outputs 與 package／PE audit；最新 `tests/debug.log` 記錄 FL 11_1、957 frames、`renderer.scene_draw_gpu` 953 samples／26.2997 ms average、`renderer.yarn_shadow_gpu` 469 samples／0.7791 ms average、4 dropped 與 0 query errors。完整 scope 與 acceptance boundary 見 §14.36；上述 GPU scopes 不是完整 frame time／FPS。

Microsoft API references (Microsoft Learn; these pages do not display individual authors):
- “D3D11_QUERY enumeration (d3d11.h)”: https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ne-d3d11-d3d11_query
- “D3D11_QUERY_DATA_TIMESTAMP_DISJOINT structure (d3d11.h)”: https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ns-d3d11-d3d11_query_data_timestamp_disjoint
- “ID3D11DeviceContext::GetData method (d3d11.h)”: https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-getdata
- “D3D11_ASYNC_GETDATA_FLAG enumeration (d3d11.h)”: https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ne-d3d11-d3d11_async_getdata_flag
- “ID3D11DeviceContext::Begin method (d3d11.h)”: https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-begin
- “ID3D11DeviceContext::End method (d3d11.h)”: https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-end
- “ID3D11Query interface (d3d11.h)”: https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nn-d3d11-id3d11query


<a id="detail-1435"></a>
## 14.35 2026-12-20 historical skirt wool pipeline status before target verification (superseded by §14.36)

- §7.10.6 已新增 default skirt wool／flannel／hem／waistband／pile source integration：src/wool.c／h、shaders/skirt.hlsl、renderer resource／draw passes、Makefile CSOs 與 wool_test source。這些變更晚於目前已提交的 tests/compile.log／tests/debug.log，故不得由舊 log 宣稱新 source 已編譯、測試或在 D3D11.1 實機顯示正常。
- 目前 tests/compile.log 仍記錄既有 Debug／Release build 與 3,258,546 assertions、jobs test、Solid／Hosiery／Hosiery-shadow／Skin shader compilation、package／PE audit。它沒有 skirt HLSL entries 或 wool_test result。
- 目前 tests/debug.log 記錄 384 frames、D3D11 Feature Level 11_1、GPU metrics 2 labels、gpu_dropped=3、gpu_query_errors=0；renderer.scene_draw_gpu n=381 average=18.1370 ms，renderer.yarn_shadow_gpu n=230 average=0.8074 ms。這是既有 profiler baseline，不含新 skirt draw／pile overlay；scene_draw_gpu 也不是完整 frame time／FPS。
- 沒有覆寫兩份人工測試紀錄，沒有將 source-only changes 偽裝成 target validation。目標 UCRT64 Debug／Release、make test、six skirt SM5.0 entrypoints、package／PE audit、D3D11.1 runtime 與 visual acceptance 均待實際執行。


<a id="detail-1436"></a>
## 14.36 2026-12-20 latest integrated Debug／Release build, runtime and profiling evidence

### Build／test／shader／package evidence

- Latest manually maintained evidence is in the current branch files [`tests/compile.log`](../tests/compile.log) and [`tests/debug.log`](../tests/debug.log). The compile log records `./scripts/build.sh debug` and `./scripts/build.sh release`; the evidence update commit is `08d084331297c0150270d39adac51f0ba1f75183`.
- Debug math/profile/geometry/skirt regression reports **3,265,455 assertions PASS** and `serial/parallel stocking-to-skirt trajectory matched: 113 fixed steps`; jobs regression passes its parallel range／serial fallback／failure-barrier checks; wool_test reports deterministic 512×512 RGBA8 output with 26,165 raised-fibre pixels and green-channel range [72,229].
- The current Debug test source registers `silk_test_camera_input_trajectory`; its pointer-delta orbit steps exercise viewport widths 320, 800, 1,024, 1,920, 2,560 and 3,440 pixels, the 340-pixel lower clamp, NaN／infinity／zero-width rejection, quaternion output and camera-basis invariants. The latest log follows the source/test commit; the intervening 13 commits changed documentation and manual logs only, not C／HLSL source. Therefore this Debug PASS covers `silk_camera_rotate_by_pointer_delta` and its API-level trajectory. It does **not** establish Win32 message／capture／focus／resize replay.
- Release follows the current policy and does not build or run standalone math／jobs／wool regression executables. Both Debug and Release compile all 19 SM5.0 runtime entrypoints (38 compilation records total): solid (2), hosiery (2), hosiery shadow (2), skin (2), torso/pelvic/abdomen skin (3), skirt/pile/hem/waistband (6), and briefs (2).
- Both package／PE audits report no MSYS2／MinGW runtime DLL imports in the application, no D3DCompiler runtime dependency in the application, and no packaged build-time `shader_checker`; the checker itself imports D3DCompiler as expected.

### D3D11.1 runtime smoke

- `tests/debug.log` records D3D11 Feature Level 11_1, three background workers plus caller, and initialization of the Debug-only 8-slot timestamp profiler.
- It records successful creation of the independent skin photo／dermis／grain pipeline; yoke／pelvic-saddle／abdomen torso skin pipelines; hosiery transparent pipeline; six skirt wool／pile pipelines; modalBriefs knit pipeline; and both 1024×1024 hosiery yarn-shadow targets. It records upload of 11 CPU meshes and ordinary／rise stocking patch, release-settling／re-grab and pointer ownership events.
- Shutdown records renderer and CPU-scene cleanup, then one summary: **508 frames**, 13 CPU metrics, 2 GPU metrics, 4 dropped queries and 0 query errors. User reports all visual functions in the latest Debug／Release builds are normal; this is user-provided visual smoke evidence, not a pixel-diff result.

### Timing interpretation and remaining limits

- CPU QPC averages (ms): `skirt.fixed.collision_projection` 0.2920; `app.message_pump` 1.0620; `simulation.fixed_step_batch` 13.8454; `skirt.render_flush` 11.3494; `skirt.render_upload` 0.7928; `renderer.yarn_shadow_update` 0.0402; `renderer.diagnostic_pass` 5.2703; `skirt.contact_clear` 0.0063; `body.swing.fixed_step` 0.0007; `skirt.fixed_step` 3.8079; `stocking.fixed_step` 1.9459; `stocking.derived_data` 4.9433; `stocking.render_upload` 1.5156.
- GPU timestamps: `renderer.scene_draw_gpu` n=504／26.2681 ms average; `renderer.yarn_shadow_gpu` n=113／0.7684 ms average. Scene draw excludes yarn-shadow and Present; yarn-shadow records only dirty caster redraws. Neither scope is complete frame time／FPS. CPU scopes are nested and must not be summed with each other or GPU scopes.
- This is one Debug trace; there are no Release runtime metrics, same-trajectory before／after A/B data, per-material GPU timings, per-material pixel comparisons, D3D11 debug-layer resource-hazard audit, complete HTML fixed-step golden states, 120D physical sample calibration or clean-machine acceptance. Do not infer speedup or full rendering equivalence from these records. Stage 5 remains in progress.

<a id="detail-1437"></a>
## 14.37 2026-12-20 body-group transform evaluator and display-frame regression

- HTML reference: `silk.html:43865–43869` updates body Z rotation after all fixed substeps and `drape.flush()`, before rendering. The default path clamps the combined pull-swing／reflex angle to ±0.045, adds `sin(elapsed×0.77)×0.0022`, then computes world-X translation as `sin(rotation)×0.22`. The reduced-motion browser preference is not currently represented by a Native platform setting; this helper maps the default breathing path.
- Native calculation is centralized as `silk_body_pose_evaluate_body_transform` in `src/body_pose.c`, declared in `src/body_pose.h`. `src/main.c::silk_main_update_body_transform` obtains reflex balance, supplies `SilkBodySwing.offset_x` and display elapsed time, then commits the candidate transform. The call remains after simulation／derived-data uploads and before `silk_renderer_draw_frame`.
- The C structure layout, shared body transform consumers, renderer constant buffers, picker ray conversion, drag coordinate conversion, yarn-shadow local-space mapping, fixed-step physics order and D3D resource ownership are unchanged.
- `silk_test_body_transform_animation` independently checks 450 display samples with variable display dt, rotation／translation results, both clamp limits, and invalid-input failure atomicity. This verifies the pure mapping only; it does not establish main-loop scheduling, Win32 replay, D3D runtime success or pixel identity.
- At the time this transform helper／fixture was introduced, the then-current manual logs predated it. The subsequent 3,265,333-assertion Debug log covered its 450-sample fixture; the newer 3,265,455-assertion log remains the latest aggregate. Current evidence and limits are summarized in §14.36.


<a id="detail-1438"></a>
## 14.38 2026-12-20 pointer-delta orbit mapping moved into camera API

- `src/camera.c` adds `silk_camera_rotate_by_pointer_delta` and `src/camera.h` declares it. It preserves the existing WndProc mapping exactly: `orbit_width=max(0.9×viewport_width,340)`, `delta_yaw=−dx×2π/orbit_width`, `delta_pitch=dy×0.0021`. Double intermediates and finite／range checks reject invalid inputs before camera mutation.
- `src/win32_app.c` now calls the shared camera helper for CAMERA_ORBIT; right-button PAN and wheel zoom paths are unchanged. No pointer-owner transition, hit classification, renderer, picker, drag, simulation, resource, HLSL／CSO or ABI behavior was changed.
- `tests/math_test.c::silk_test_camera_orbit_trajectory_step` independently computes the expected yaw／pitch, compares quaternion output, and checks camera basis／invariants. The complete camera trajectory now includes viewport widths 320, 800, 1,024, 1,920, 2,560 and 3,440 pixels, exercising the 340-pixel lower bound and different client widths; NaN／infinity／zero-width inputs must fail without changing orientation.
- Recursive impact review: Makefile already compiles `src/camera.c` in both app and Debug test source lists and already lists `src/camera.h` in `TEST_HEADERS`; no build-graph update is needed. The old inline mapping existed only in the WndProc orbit branch; `silk_camera_rotate` remains the quaternion primitive used by camera initialization and direct mathematical tests. Pan／zoom and all renderer／solver consumers remain untouched. The change follows `docs/NAMING_CONVENTIONS.md` and existing Tab／Allman formatting.
- Verification: the latest `tests/compile.log` records **3,265,455 Debug assertions PASS** and includes `silk_test_camera_input_trajectory`; the latest `tests/debug.log` records 508 runtime frames. The build-log commit follows the camera source/test commit with no intervening C／HLSL changes, so the API-level orbit regression is covered. The Debug／Release shader compilation and package／PE audits are also recorded. This still does not verify actual Win32 mouse-message／capture／focus／resize replay, per-material pixel identity or complete HTML numerical equivalence; see §14.36 for the current evidence boundary.

## SILK_REF 日期化 native integration snapshots
<a id="silk-ref-history"></a>

以下保存原 `SILK_REF.md` §§14.16–14.39 的日期化 native implementation notes。現在的 source locator 見 `SILK_REF.md` §14.16。

<a id="silk-ref-1416"></a>
## 14.16 2026-12-19 main／skirt render integration slice

本輪在 native-d3d11-dev 依本分支 silk.html 的 drape.flush／separatePanels／updateHemFacing／updateEdgeShadow 順序，新增 dirty-only silk_skirt_flush_render_mesh：simulation-to-render four-node displacement mapping、waist seam restore、六輪 circumferential panel separation、逐列 twist／radial clearance、outer normals／periodic seam／bounds、hem-facing mesh update 與 192-bin CPU edge profile。simulation 對 dynamic outer／hem meshes 有獨立 ownership；waistband 不更新，因 waist seam 依來源還原為 rest geometry。

Main 在全部 fixed substeps 後 flush 一次並更新 Renderer slot 8／9 的 dynamic vertex streams；slot 10 waistband 與全部 index buffers 保持 immutable。tests/math_test.c 增加 flush regressions。沒有從 native-d3d11-foundation 複製 native implementation；只比較其歷史方向，實作仍按本分支 ownership、API 和 HTML source filtering。

尚未完成／接線：silk_body_update_pull_swing、display-frame reflex／pose、body transform、GPU edge-shadow texture consumer、formal hosiery／skirt material、transparency／draw ordering、intact yarn shadow。這次只有 C source path；未宣稱目標 GPU 上裙身動態可見驗收通過。

<a id="silk-ref-1417"></a>
## 14.17 2026-12-19 CPU stocking／skirt pull-path optimization candidate

本輪只調整 CPU simulation／collision 資料路徑，並新增 Debug phase timing；不修改 silk.html 的 reference model，也不修改任何 HLSL、CSO、renderer material input、alpha／transparency state 或未實作的 hosiery material CPU binding。

- `src/geometry.h`／`src/geometry.c`：`SilkLegColliderBroadphase`、`silk_geometry_sample_leg_collider_broadphase`；height-row helper 與完整 angular sampler 共用同一 row selection。
- `src/stocking.c`：`silk_stocking_project_radial_collision` 先執行 height-only conservative reject；只有 candidate 才執行完整 angular radial sample，own／peer fallback 保留。
- `src/skirt.h`／`src/skirt.c`：`SilkSkirtCollisionHull` 保存 base/current row maxima；contact deposit 更新 current maxima，clear 還原 base；`silk_skirt_simulation_collide_node` 以兩 row maximum 做 squared-radius conservative reject。每條 PBD link 的 immutable `edge_constraint_factors` 在 init 預先計算，三輪 serial in-place order 不變。
- `src/scene.c`：scene empty／validation 檢查 row maxima 與 edge factors 的 ownership、finite 與計算一致性。
- `src/main.c`：Debug-only scopes 拆分 fixed-step batch、stocking／skirt solver、contact clear、derived data、render flush／upload。
- `tests/math_test.c`：新增 leg broadphase parity／failure preservation、hull row maximum build/deposit/clear、edge coefficient consistency 及 owner cleanup regressions。

這些是 source-level candidates，尚待 UCRT64 Debug／Release build、math_test、同場景 phase timing 與實機 Debug／Release drag comparison。使用者回報修改前的 Debug／Release 已能正確呈現 stocking pull 推動 skirt solver，但 lift 時 frame rate 明顯下降；這是動機與人工觀察，不是本輪修改的效能數據。

## 15. 本輪驗證範圍與限制

本輪讀取 WORK_PROMPT、LAST_WORK_REPORT、WORK_STATUS、人工 tests/debug.log／tests/compile.log，再對照 IMPLEMENT_PLAN、IMPLEMENT_DETAIL、本文件 quick index、NAMING_CONVENTIONS 與本分支 silk.html。沒有從 native-d3d11-foundation 大段移植 source；本輪程式修改依目前分支 API／HTML 呼叫順序實作。

遞迴檢查涵蓋：main fixed-step flush 位置（全部 substeps 後、stocking derived-data 前）、四-node mapping bounds／finite checks、simulation／rest mesh ownership、hem-facing preallocation／update／failure cleanup、scene validation／destroy、renderer slot 8／9 dynamic resource creation／Map／Unmap、waistband slot 10 static、11 組 immutable index buffers、dirty/no-op 行為與 math regression。未修改 Win32 input、stocking solver／contact deposit、camera、HLSL／CSO、Makefile、build scripts、tests/compile.log 或 tests/debug.log。

既有人工 build log（修改前 source）：Debug／Release math_test 各 2,973,559 assertions；35,719／35,719 skirt samples hit、0 misses；minimum clearance 0.00567703593、maximum penetration 0、maximum hull underestimate 0；70-ray bucket/exhaustive cross-check PASS。既有 debug log（修改前 source）：D3D11 Feature Level 11_1、4,092 frames、stocking interaction／release-settling messages與正常 shutdown。上述數據均不是本輪新增 flush／renderer source 的測試結果。兩張本輪使用者指出的 tests/test_stocking_debug1.png、tests/test_stocking_release1.png 已在 branch 找到並開啟；兩者均呈現 app window 成功啟動，不能單獨證明本輪修改後的 skirt flush 已執行。

**本輪沒有在目標 MSYS2 UCRT64 執行 Debug／Release build、math_test，也沒有在 Windows D3D11.1 硬體執行新 binary。**目前工具環境不能連線完成本機 clone，repository 亦沒有可用 Actions workflow，因此不能宣稱新 regression PASS 或硬體驗收完成。下一步先在目標 UCRT64 build／run tests，再作真實 D3D11.1 drag／release／skirt deformation 驗收。


<a id="silk-ref-1418"></a>
## 14.18 2026-12-19 release-settling camera input and render-collision broadphase

This follow-up uses dev-branch ownership and source-order contracts; it does not import foundation-branch solver or renderer code.

- src/win32_app.c initially separated held stocking drag from retained release-settling patch, but that version still skipped the picker during settling and allowed a click over visible hosiery to fall through to orbit. The corrective hit-test behavior is documented in §14.19 below.
- src/skirt.c uses the hull's two-row current maximum as a conservative radial broadphase in silk_skirt_collide_render_vertex. Definite misses skip atan2 and bilinear sampling; candidates retain exact sample and projection. Contact deposit expands current maxima; contact clear restores base maxima.
- tests/math_test.c samples fractional heights and non-grid angular positions across each hull row pair, checking exact bilinear radius against the two-row maximum before deposit, after deposit and after clear. Existing skirt flush tests still exercise the render collision caller.
- No change to stocking force, collision traversal, face correction order, skirt PBD order, contact transaction order, dynamic mesh ownership, renderer VBs, HLSL/CSO, material state or D3D context/thread ownership.

Latest user observations before this follow-up: Debug/Release visually show correct stocking pull affecting the skirt solver, but still have conspicuous lift/rebound frame drops. Camera input was gated until settling finished; the source audit found the retained interaction kind was treated as an active pointer owner. This source fix is not yet built or tested on the target Windows/UCRT64 environment.


<a id="silk-ref-1419"></a>
## 14.19 2026-12-19 CPU jobs core and settling click correction

`src/jobs.h`／`src/jobs.c` now define the dev branch's CPU execution core. `silk_jobs_init(0)` creates up to eight background workers (logical processors minus one, clamped to 1–8); the caller thread participates in each synchronous `silk_jobs_parallel_for`. The bounded queue capacity is 128. Ranges are disjoint half-open intervals, and the call joins all ranges before returning. Pool unavailability, small jobs and rejected queue submissions use caller-thread execution; callback failure is returned only after the remaining ranges have completed. The app initializes the pool before scene construction and shuts it down after renderer destruction but before scene memory is freed. See [jobs API](../src/jobs.h), [worker pool](../src/jobs.c) and [range/barrier regression source](../tests/jobs_test.c).

Current CPU partitions:
- Scene left/right leg skin and hosiery chart builders; the rise stitch graph remains after the side-build barrier.
- Left/right radial collider construction into separate output owners.
- Stocking ordinary/rise per-node velocity calculation from an immutable displacement snapshot; serial integration, collision and face/canonical-copy work follow the barrier.
- Two stocking chart-local derived-data ranges into staging buffers; joined rise normals, finite validation and commit remain serial.
- Skirt render-to-simulation map, render vertex interpolation, final panel-column correction and hem-facing vertex construction.
- Stocking face correction, contact max reduction, skirt in-place Verlet/PBD, shared-vertex normals/seam reduction, edge-shadow binning and D3D11 immediate-context calls remain serial. The current range set does not change solver traversal or authoritative state ownership.

At the 2026-12-19 revision the input used NONE→CAMERA_ORBIT and treated all BLOCKED surfaces as CONSUMED; that mapping was superseded by §14.22. The intermediate §14.22 snapshot routed BACKGROUND／OTHER to CAMERA_ORBIT, successfully initialized STOCKING to STOCKING_DRAG, and SKIRT／INVALID／settling STOCKING to CONSUMED. The settling-time rule and its statement that immediate re-grab required a separate patch-rebase design were themselves superseded by §14.23: a new STOCKING hit now parks the released patch and builds a replacement from the captured hit. The picker continues to use simulation-owned dynamic CPU meshes for skirt outer／hem-facing blockers; waistband and static body／briefs／saddle remain on rest geometry.

The user reports the pre-change Debug and Release builds have correct visible stocking-to-skirt response and noticeably improved frame pacing, while the settling-period hosiery click remained misclassified. New worker-pool and input source changes have not been built or run in target MSYS2 UCRT64 / Windows D3D11.1 here. Existing artificial logs predate these changes and have not been edited or relabelled.


<a id="silk-ref-1421"></a>
## 14.21 2026-12-19 initial left-button press-scoped hit-test owner (superseded by §14.22)

At the 2026-12-19 revision, each left press was treated as one input transaction. It captured the window and initialized owner `CONSUMED` before one nearest-hit test. A successfully created stocking patch changed owner to `STOCKING_DRAG`; a true no-hit changed owner to `CAMERA_ORBIT`; a nearest non-stocking surface, settling-time hosiery hit, invalid viewport, or setup failure remained `CONSUMED`. The owner did not change during `WM_MOUSEMOVE`, and the picker was not called again until another press after `WM_LBUTTONUP`. Capture/focus loss and cancellation ran both left-button and right-PAN release transitions, then released shared capture once. The BLOCKED→CONSUMED routing described here is historical; see current region routing in §14.22.

This historical implementation established the press/release boundary and prevented a press beginning on skirt／body from becoming a hosiery drag after the cursor moved over stockings. The picker used simulation-owned dynamic CPU meshes for skirt outer／hem-facing blockers; waistband and static body／briefs／saddle remained on rest-pose geometry. Current region routing and immediate re-grab behavior are documented in §14.23 and IMPLEMENT_DETAIL.md §6.4. This section records the first press-scoped owner implementation and is retained as historical context. Its BLOCKED→CONSUMED mapping was superseded by the region-aware mapping in §14.22. This source change was not built or hardware-verified at that earlier point.

<a id="silk-ref-1422"></a>
## 14.22 2026-12-20 left-button hit-region routing (intermediate snapshot; STOCKING settling rule superseded by §14.23)

The previous §14.21 records the first press-scoped owner implementation. The current native input mapping adds a second, explicit hit-region classification stage without changing the nearest-hit ray algorithm:

- `silk_renderer_pick_classify_region()` accepts only consistent disposition/surface pairs and returns BACKGROUND, STOCKING, SKIRT, OTHER or INVALID.
- BACKGROUND (`NONE/NONE`) and OTHER (nearest torso／leg skin／saddle／briefs surface) are outside the hosiery/skirt interaction region and route to CAMERA_ORBIT.
- STOCKING (left/right hosiery) routes to STOCKING_DRAG only after ordinary/rise patch and drag initialization both succeed.
- SKIRT (outer／waistband／hem-facing) remains CONSUMED until button-up because native skirt dragging is not implemented. Future skirt interaction requires its own state and solver path.
- In this intermediate snapshot, INVALID, stale viewport, picker failure, settling-time stocking hit and patch setup failure remained CONSUMED. The settling-time STOCKING rule is superseded by §14.23; the other CONSUMED cases remain current.

`WM_MOUSEMOVE` preserves the press-selected owner and performs no new hit test. `WM_LBUTTONUP` or common focus/capture/cancel cleanup clears the left owner; cancellation also clears camera gesture and releases the shared capture after both button-specific release transitions. The regression source now covers the region map and adds assertions for real nearest-hit results.

This section records the intermediate region-routing change only. Its settling-time STOCKING behavior is historical and is superseded by §14.23. Target UCRT64 build/tests and D3D11.1 runtime confirmation for the immediate re-grab change are still pending.


<a id="silk-ref-1423"></a>
## 14.23 2026-12-20 immediate re-grab during stocking release settling

The §14.22 region map remains in force, except a STOCKING hit during release settling is no longer CONSUMED. The initial left press captures exactly one nearest hit before any park. When a released patch is still active, silk_stocking_park_released_patch() validates the ordinary／rise patch, drag release state, mesh owners and rise copy mask; failure is atomic and leaves the old patch active. On success, the existing park path restores the affected chart(s) to rest positions／normals, zero stretch and rest bounds, destroys the old patch and clears drag state. Win32 then clears the old SilkStockingInteraction and uses the same captured SilkRendererPick to build the new ordinary／rise patch and drag plane. No second ray query is performed. This follows HTML beginGrab(): hit contact／triangle／barycentric／UV are captured first, parkPatch() runs next, and the replacement patch is built from the captured hit. The native picker reads current/deformed positions while the normal builders require a rest-position hit; re-grab therefore uses the dedicated `_from_captured_hit()` builder variants. They retain the pre-park contact for the drag plane and rise BFS but still validate triangle indices, barycentric weights and UV against the immutable rest topology. Normal initial-grab builders keep their strict rest-hit validation.

The old rebound's remaining deformation is intentionally reset to rest when a new STOCKING press occurs; this does not blend two active patches or preserve the old patch velocity. BACKGROUND／OTHER clicks during settling still orbit without parking the old patch. SKIRT／INVALID remain CONSUMED. If no new stocking press occurs, the solver retains its 0.98 simulation-second automatic park. The new stocking_render_upload_pending flag ensures the restored CPU mesh is uploaded to the D3D11 VBs even when no fixed substep ran in that frame.

The new math-test source covers rejection while held, nonzero deformed hit positions, rejection by strict rest-hit builders, acceptance by captured-hit builders, ordinary patch restoration and cross-chart rise restoration, then rebuilds both ordinary and rise patches from their saved pre-park hits and begins a new drag. It has not yet been run against this latest source in the target UCRT64／D3D11.1 environment.

<a id="silk-ref-1424"></a>
## 14.24 2026-12-20 display-frame reflex／bilateral leg-pose integration

依 silk.html §43325–43530，src/body_pose.c 將 display-frame reflex state 與 bilateral leg pose 接入 main；在 fixed-step accumulator 前呼叫一次，且 pose travel 會乘以 active／contralateral current amount。
CPU transaction 同步 skin、hosiery rest/current geometry、rest wale、兩種 normal/bounds、rise stitch graph rest anchors、joined normals 與兩側 collider centers；active ordinary／rise patch 的 current-minus-rest displacement 會保留，node rest_normal／previous_position 會 rebase。
src/stocking.c strain anchor load 現在相對當前 posed rest anchor 計算，但 drag 初始 anchor reference 保留於 solver target compensation。
Renderer slots 2／3 leg skin 改為 dynamic VB；slots 6／7 hosiery、8／9 skirt outer／hem-facing 仍維持各自更新路徑。
Regression source 新增 pose amount scaling、bilateral geometry／collider、patch frame rebasing、release restore 等檢查；尚未在目標 UCRT64／D3D11.1 build／run。
此切片不包含 pull-swing、body transform／world matrix、yarn-shadow 或正式 material renderer；不修改 HLSL。


<a id="silk-ref-1425"></a>
## 14.25 2026-12-20 HOSIERY material／transparent renderer first source slice

原始程式錨點為 silk.html §38601–39103（common／stockingShader）、§39000–39103（black 120D fragment response）、§39700–39886（createLeg／restWale／riseWeave／transparent double-side material）、§38645–38657（192×1 edgeTexture）及 §41457–41535（per-leg yarn-shadow targets）。

- 新增 shaders/hosiery.hlsl，沿用 HTML 固定 black dye、120D empirical base=0.966、view-angle compensation、fiber retention、knit/loop/slub/wale、fwidth filtering、rest-wale tangent、rise chart、strip reflection、hemLight 與 seatContact。patterned／ivory 固定為 0，damage/integrity/tear/fray paths 不移植。HLSL 的 C input／constant buffer ABI 以 static assertions 配對。
- src/renderer.c 新增 hosiery-specific stream 與 pipeline。draw order 保留其他 meshes 的 opaque diagnostic pass，略過 hosiery slots 後再按 HTML yaw predicate far→near draw，每腿 Cull Front pass 後 Cull Back pass；alpha blend、LESS_EQUAL、depth-write disabled。
- edgeTexture 為 192×1 RGBA GPU resource，以當前 skirt outer render mesh 的 hem boundary CPU 產生資料並在 dirty flush 後更新。此 contact map 已由 HOSIERY PS 消費，但不能取代完整 yarn-shadow depth／coverage map。
- 獨立皮膚圖檔已由原 Data URI 抽出；native Makefile 負責 build／package staging，但目前未載入 WIC／未被 skin shader 消費。
- foundation branch 的 GPU stocking shader 依賴 StructuredBuffer／SV_VertexID／GPU particle owner；本 branch 保留 CPU-authoritative mesh 與 dynamic VBs，只借用文件中可對應的原始公式／資源思想，未複製 renderer／compute pipeline。

不可宣稱已完成：每腿 1024×1024 yarn-shadow color/depth render targets、caster pass、skin shader 的 depth＋coverage 3×3 PCF、photo/grain/dermis 的 WIC sampling、sRGB output conversion、正式 skin／skirt materials、物理校準與目標平台驗收仍待做。本節 source 尚無 UCRT64／HLSL／D3D11.1 build/run 結果。
本節是 HOSIERY shader／transparent pass 的早期 snapshot；每腿 caster 與 skin-side PCF/WIC map consumer 的後續 source integration 見 §14.27 與 §14.28。
<a id="silk-ref-1426"></a>
## 14.26 2026-12-20 leg pose-travel domain guard

silk_geometry_sample_leg_pose_travel is defined only over the leg curve's closed height interval (0…3.92 model units on this branch). Unlike the generic curve sampler, which clamps out-of-range x to an endpoint, pose-travel rejects out-of-domain y because the displacement has no meaning outside the leg chart. The public sampler and collider-row builder share this check; failure preserves caller output. Regression source covers both lower and upper out-of-domain queries and output preservation. Target UCRT64 execution is still pending.

<a id="silk-ref-1427"></a>
## 14.27 2026-12-20 no-tear hosiery yarn-shadow caster source slice

原始對照為 `silk.html` §41457–41535（每腿 1024² coverage/depth targets、orthographic light camera、dirty refresh）及 §38900–39020（skin-side `shadowTap`／weighted 3×3 PCF）。本輪新增 `shaders/hosiery_shadow.hlsl`，以獨立 SM5.0 entrypoints 將 current stocking POSITION／stretch 投影至每腿獨立 RGBA8 coverage 與 D32 depth target；fixed black 120D、patterned=0、intact=1 路徑的 coverage R channel 為 stretch retention，G/fray channel 固定 0。Renderer light matrix 使用 row-vector、D3D [0,1] depth convention；geometry version 變更才刷新兩腿 target。

本切片只有 offscreen target/caster 與 depth/coverage resource owner；未新增 skin shader、未消費 yarn shadow SRV，也未實作 §38900–39020 的 skin-side contact attenuation／3×3 PCF。因此不得把它描述為已完成可見 yarn shadow。獨立 `skin_photo.png`、`skin_grain.png`、`skin_dermis.jpg` 仍是 skin maps，WIC loading/sampling 與 output color-space 尚待實作。`edgeTexture` 仍是 192×1 hem-light input，並非 yarn shadow。
此段僅記錄 caster 完成時的中間狀態，已由 §14.28 的 WIC skin-map loading、skin shader sampling 與 skin-side PCF receiver source integration 後續更新；目標平台驗證與 sRGB/output contract 仍未完成。
<a id="silk-ref-1428"></a>
## 14.28 2026-12-20 skin map／yarn-shadow receiver source integration

本 branch source 快速索引（source 尚未由目標 Windows toolchain 編譯或實機驗收）：

- WIC／COM loader：src/resources.c、src/resources.h；從 executable-adjacent textures/ 載入三個獨立資產 skin_dermis.jpg、skin_grain.png、skin_photo.png。
- Skin material：shaders/skin.hlsl（skin_vs_main／skin_ps_main），renderer owner／bindings／draw order：src/renderer.h、src/renderer.c。
- Build：Makefile 的 SKIN_SOURCE、skin_vs.cso、skin_ps.cso；仍使用 tests/shader_checker.c。
- Yarn receiver：shaders/skin.hlsl 的 silk_skin_yarn_shadow／silk_skin_shadow_tap；對應每腿 caster／targets：shaders/hosiery_shadow.hlsl、src/renderer.c。PCF 數值契約見 docs/IMPLEMENT_DETAIL.md §7.10.2 與本文件 §14.27。
- 三張 skin maps 不是 yarn tile；edgeTexture 是 192×1 hem/contact input。Plain black 120D 仍為 patterned=0。
- 未完成／未驗證：WIC／HLSL／C 目標編譯、D3D11 debug-layer resource-hazard checks、skin texture orientation、sRGB output contract、material calibration、Windows runtime screenshot；Stage 3A 不可標記完成。


<a id="silk-ref-1429"></a>
## 14.29 2026-12-20 pose displacement exactness／sRGB backbuffer output

- Pose transaction：src/body_pose.c 先計算 old_current - old_rest 再加到 new_rest；tests/math_test.c 檢查零位移 vertex 的 x／y／z exact equality，並檢查非零 active-patch displacement 仍被保留。
- Renderer output：src/renderer.c 保留 flip-model swap-chain DXGI_FORMAT_R8G8B8A8_UNORM，明確建立 DXGI_FORMAT_R8G8B8A8_UNORM_SRGB RTV；device setup 檢查 sRGB view 的 render-target／blend support。RTV 作唯一一次 linear-to-sRGB output conversion，不在 HLSL 重複 encode。
- Photo／dermis／grain 仍是獨立 UNORM skin maps；edge、depth、coverage 仍是 linear/data resources。它們不因 backbuffer sRGB 而改為 sRGB SRV。
- Microsoft API references：Converting data for the color space，https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/converting-data-color-space（明列 UNORM swap-chain backbuffer 可建立 sRGB RTV）；D3D11_BLEND_DESC，https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ns-d3d11-d3d11_blend_desc（Feature Level 9_3 以上的 sRGB render-target blending 在 linear space）。
- Source 尚未於目標 UCRT64／HLSL／D3D11.1 toolchain 編譯或 runtime 驗收；texture orientation、output conversion、alpha blending 與 PCF 仍待確認。Stage 3A 不得標 complete。

<a id="silk-ref-1430"></a>
## 14.30 2026-12-20 body pull-swing fixed-step native mapping

原始 HTML 的 physics(dt) 位於 silk.html lines 43,133–43,145，先於 stocking solver 更新 swing／tension；其 C-native source mapping 為 SilkBodySwing（src/body_pose.h）與 silk_body_swing_step（src/body_pose.c）。Main 在每個 1/90 s substep 的 contact clear 後、stocking solver 前呼叫，且不以 patch 是否存在作為執行條件。

- Held stocking drag 使用 target_body_local；sway input 為 x×0.065、y×0.05，velocity-first spring／damping 為 62／6，velocity 更新後才更新 offset。Held tension 由目前 drag 輸入更新。
- Released 或無 patch 時 forcing 為零；swing 仍持續 spring／damping settle，tension 依 exp(-9dt) 衰減。原頁的 drape.pinch path 不屬本專案 scope。
- 此 bullet 記錄 pull-swing 初次落地時的狀態；body rotation／position、rigid transform、renderer／picker／drag 與 body-aware yarn-shadow mapping 已在後續 §14.32 整合。現況以 §14.32 及最新 quick index 為準。
- `tests/math_test.c::silk_test_body_swing` 的固定 target／release oracle 與 §14.37 的 450-step multi-target extension 均已由後續人工 Debug log 覆蓋；最新 math suite 為 3,265,333 assertions。相較 3,263,968 snapshot 增加 1,365 checks，對應 body-transform fixture；更完整的 log 對照見 §14.38。


<a id="silk-ref-1431"></a>
## 14.31 2026-12-20 skirt collision projection native optimization index

HTML semantic baseline remains the skirt drape／collision step indexed under `silk.html` §40922–41348. This is a native execution optimization, not a new source behavior or a change to the HTML formula.

- `src/skirt.c:2884` — `silk_skirt_simulation_collide_node`: exact per-node radial collision projection and conservative hull broadphase.
- `src/skirt.c:2944` — `SilkSkirtCollisionRangeContext`／`silk_skirt_simulation_collide_range`: disjoint half-open node interval callback; reads the immutable hull and per-node inputs, writes only the current node's position.
- `src/skirt.c:3236` — each of the three serial in-place PBD rounds dispatches the collision callback via synchronous `silk_jobs_parallel_for` (minimum grain 64); the barrier completes before the next edge traversal.
- `tests/math_test.c` — `silk_test_skirt_collision_parallel_equivalence`: compares serial caller-thread fallback and two-worker pool state exactly, then restores the pool and both simulation states.
- Detailed dependency proof, profiling scope and acceptance boundary: `docs/IMPLEMENT_DETAIL.md` §14.31 and `docs/IMPLEMENT_PLAN.md` §27. This source slice has not been built or executed in the target environment.

<a id="silk-ref-1432"></a>
## 14.32 body-group transform source mapping（Native source integration complete; target acceptance pending）

### HTML source
- body group is created at silk.html:38645–38646; skin、cloth、yoke、pelvic saddle、briefs、skirt、hem-facing、waistband 及 upperBody are children. Scene HemisphereLight／DirectionalLight are added outside body at lines 42158–42161.
- beginGrab at lines 42441–42471 converts the world hit with body.worldToLocal for patch construction, but retains worldAnchor and a camera-facing dragPlane in world space.
- targetFromVector at lines 42667–42674 subtracts the world anchor, applies plane-depth correction, and inverse-rotates the result through body.quaternion for the local solver target.
- animate at lines 43865–43869 updates body.rotation.z and body.position.x after fixed-step／drape.flush and before renderer.render. Rotation uses clamp(-swing.x×0.54 + reflex.balance×0.018, -0.045, 0.045) plus the elapsed breathing term sin(elapsed×0.77)×0.0022; position.x = sin(rotation)×0.22.
- yarnShadows at lines 41457–41555 keeps caster／receiver meshes body-local; it inverse-rotates the scene light direction into body-local space and refreshes when geometry changes or squared direction difference exceeds 0.000018. Body translation does not change this local projection.

### Native implementation map
- Transform type and math: src/silk_types.h (SilkBodyTransform); src/silk_math.h／src/math.c (point/vector local↔world, rigid row-vector matrix and MVP composition).
- Display update: src/body_pose.h／src/body_pose.c (read-only reflex balance); src/main.c (silk_main_update_body_transform; update after simulation／uploads and before renderer draw); src/app.h (app-owned transform).
- Rendering／lighting: src/renderer.h／src/renderer.c (shared body-composed MVP, Solid／Skin body rotation, local HOSIERY light/view vectors, local yarn-shadow direction/cache); shaders/solid.hlsl and shaders/skin.hlsl transform normals for world-space lighting. shaders/hosiery.hlsl and shaders/hosiery_shadow.hlsl keep local-space mesh contracts.
- Picking/input: src/renderer_pick.h／src/renderer_pick.c (world pointer ray inverse-transformed to body-local mesh); src/win32_app.c passes the same transform to pick and drag.
- Drag/solver boundary: src/stocking.h／src/stocking.c (world drag anchor／camera plane, local solver target); patch origin, rest chart and CPU simulation remain body-local.

### Regression／acceptance
- tests/math_test.c: silk_test_body_transform_math checks point/vector round-trip, body matrix and MVP composition, invalid-input failure atomicity. silk_test_renderer_pick_nearest_surface checks inverse-ray picking under rotation／translation. silk_test_stocking_drag_target checks world-anchor conversion and inverse local target.
- C/HLSL constant-buffer ABI is guarded by sizeof／offsetof static assertions: Solid 144 bytes, Skin 224 bytes; renderer uses sizeof for D3D11 buffer creation.
- 該 body-transform slice 當時最新的人工 log snapshot `585e5a2c22442108e96ad1c873659382199862d6` 包含 transform math／inverse-ray picker／drag regressions：Debug／Release 各通過 3,258,546 assertions；同一 commit 的 compile.log 亦記錄當時的 SM5.0 shader compile、package／PE audit。使用者另回報 Debug／Release 光照、絲襪拖曳、姿勢改變與相機旋轉正常。後續 profiler、skirt wool／pile、briefs 與 torso passes 的 build／runtime 證據以 §14.33 為準。
- Existing camera orbit／pan／zoom functions and CPU local solver ownership are unchanged. Runtime validation must explicitly verify picker／drag, both hosiery charts, world-space lighting／normals, shadow refresh threshold and camera input non-regression.


<a id="silk-ref-1433"></a>
## 14.33 2026-12-20 integrated branch build／runtime quick index（historical snapshot；最新 log 見 §14.37）

- Test-log snapshot commit: [`4db86e474263f5e25485b8540e4d0bd061434ba3`](https://github.com/einekuhmachtmuh/silk/commit/4db86e474263f5e25485b8540e4d0bd061434ba3). It is the manually maintained test-log snapshot; source／script changes made afterward are indexed in §14.34. The log commit itself does not modify C／HLSL source.
- Build／regression／shader／package quick index: [`tests/compile.log`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/compile.log). This is the pre-§14.34 build-policy snapshot: it records Debug and Release `scripts/build.sh`; 3,258,546 math/profile/geometry/skirt assertions per configuration; jobs regression; deterministic wool-test output; 19 SM5.0 entrypoints compiled in each configuration; package／PE audit with no application MSYS2／MinGW DLL imports and no application D3DCompiler runtime dependency. Its Release regression run is historical; the updated Release script skips standalone regression executables while still precompiling all shipping CSOs and performing package／PE audit.
- Runtime quick index: [`tests/debug.log`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/debug.log). It records Feature Level 11_1, the current skin／torso／briefs／skirt／hosiery material pipelines, 11 CPU mesh uploads, both 1024² hosiery yarn-shadow targets, ordinary／rise stocking patch events, release／re-grab, background orbit, and normal renderer／scene cleanup. User reports all visual functions normal in the latest Debug／Release builds.
- Debug QPC average scopes: `simulation.fixed_step_batch` 46.9251 ms; `skirt.render_flush` 19.5520 ms; `skirt.fixed_step` 6.5381 ms; `skirt.fixed.collision_projection` 0.4055 ms; `stocking.fixed_step` 3.7977 ms; `stocking.derived_data` 9.5576 ms; `skirt.render_upload` 1.3842 ms; `stocking.render_upload` 2.3581 ms. GPU timestamp: `renderer.scene_draw_gpu` n=1,154／23.6430 ms average; `renderer.yarn_shadow_gpu` n=938／0.7774 ms average. These scopes are nested／partial, not full-frame time or FPS; no Release timing or same-trajectory A/B benchmark is included.
- The latest manual logs predate the new build policy and serial/parallel trajectory fixture. They do not verify the changed Release target list or the new regression; rerun `scripts/build.sh debug` and `scripts/build.sh release` on target UCRT64. User-reported normal appearance is recorded without claiming pixel equality; no new original PNGs, pixel diff, D3D11 debug-layer hazard audit or 120D sample calibration were attached.
- Historical entries (§14.16–§14.31) preserve their then-current state. Where they say a later-added path was not yet built or runtime-verified, that statement is historical and is superseded only for the evidence actually listed here. Detailed gates remain in `docs/IMPLEMENT_PLAN.md` and `docs/IMPLEMENT_DETAIL.md`.



<a id="silk-ref-1434"></a>
## 14.34 2026-12-20 build/test policy and first Stage 5 trajectory fixture

- Build policy source: [`scripts/build.sh`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/scripts/build.sh). Debug uses application `-O3`, test executables `-O2`, and automatically invokes the complete `make test` target. Release uses application `-O3`, skips math／jobs／wool regression executables, but retains the `package → all → SHADER_OUTPUTS → SHADER_CHECKER` dependency so every runtime CSO is precompiled before package／PE audit.
- Regression source: [`tests/math_test.c`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/math_test.c). `silk_test_serial_parallel_pull_trajectory` records six state digests at every 1/90 s step for one fixed ordinary-stocking pull／release／skirt-recovery trajectory, then compares caller-thread serial fallback with a two-worker run.
- This is a source-level first step toward Stage 5, not a recorded PASS: current `tests/compile.log`／`tests/debug.log` predate both modifications, and target UCRT64 execution remains required. The fixture checks serial／parallel repeatability, not HTML golden-state equivalence, full pointer/camera replay, pixel identity or hardware/driver calibration.



<a id="silk-ref-1435"></a>
## 14.35 2026-12-20 skirt hem-edge profile single-owner upload

- HTML source contract: silk.html 的 updateEdgeShadow 建立 192×1 RGBA DataTexture，按裙襬 hem boundary 的 azimuth bins 保存最低 edge height 與 radial distance；hemLight 讀取 .r/.g 計算 skirt-to-leg attenuation。這是 skirt hem edge profile，不是每腿 1024² intact-yarn depth／coverage target。Source index／逐步公式見 §12.1、§14.6.2 與 §14.8.4。
- Native CPU owner: silk_skirt_initialize 初始建立 SilkSkirtSimulation.edge_shadow_rgba；每次 dirty silk_skirt_flush_render_mesh 在完成 outer positions、normals、hem-facing 後呼叫 silk_skirt_update_edge_shadow，以 double precision 從 576-segment hem boundary 產生完整 192×1 RGBA bytes。這份 buffer 與 simulation owner 同生命週期。
- Removed duplicate work: 舊 src/renderer.c 另有 silk_renderer_build_edge_shadow_pixels，以 float 從同一 576 segments 重算 192 bins；texture initialization 與每次 silk_renderer_update_skirt_meshes 均會重跑。它與 CPU owner 的算法目標相同，但 precision 不同。現在 renderer 的 create／update helpers 只驗證 pixels != NULL，以 scene.skirt_simulation.edge_shadow_rgba 作 initial_data.pSysMem／UpdateSubresource，不再保留第二套 binning、atan2f／ceilf／hypotf 計算。
- Ordering／resource contract unchanged: main 在全部 fixed substeps 後先 flush dirty skirt；Renderer 再更新 dynamic outer／hem VBs，並用同一份已完成的 edge bytes 更新 192×1 R8G8B8A8_UNORM texture。SRV、U-wrap、linear min/mag filter、consumer shader inputs、texture lifetime／destroy order均未改；HLSL／CSO 未修改。每腿 1024² yarn shadow 是另一套 D3D11 render-target resource，不受本修改影響。
- tests/math_test.c 新增 clean-flush assertion：dirty==0 再次呼叫 flush 時，edge profile bytes 必須維持逐 byte 不變；Stage 5 trajectory digest 亦已包含整份 edge profile。這些是 source regression，不是已執行的 PASS。
- 影響與 acceptance：刪除 renderer 重複計算可避免每次 skirt dirty update 再掃描 576 hem segments／192 bins，且避免 float／double 兩份 profile 來源分歧；真正的 speedup 尚未量測。目標 UCRT64 Debug／Release、math regression、D3D11 runtime／skin hem-light pixel comparison 尚待執行。§14.13 中「edge profile 尚未接 GPU consumer」是較早 source snapshot，現由本節更新。
<a id="silk-ref-1436"></a>
## 14.36 2026-12-20 body reflex source-reference trajectory

- HTML source：`silk.html:43325–43416` 涵蓋 `setLegPose` 與 `tickReflex(dt)`；`tickReflex` 起始於第 43369 行。`silk.html:43825–43875` 定位 `animate(ms)` 的 display-frame 更新：第 43853 行呼叫 `tickReflex(dt)`，隨後累積 dt 並以 1/90 s 執行 fixed-step solver，全部 substeps 完成後再呼叫 `drape.flush()` 並更新 body transform。
- Non-tear recurrence：loaded 條件為 stocking grab held 且 tension 嚴格大於 0.065；onset 必須超過 0.055 s；excitation 取 0.68 s exponential decay 與正向 load rate smoothstep 的較大值；active load 使用 `smooth(0.065,0.66,tension)`。Critically-damped response 的 omega 上升／下降值為 18／8.7；contralateral following 的比例／速率為 0.88／8.2 s⁻¹，body balance 速率為 6.5 s⁻¹。專案只移除 tear pulse target branch，保留 non-tear load response。
- Native owner：`src/body_pose.c:270` 的 `silk_body_pose_advance_reflex` 以 display dt 推進相同狀態；`silk_body_pose_apply` 發布 bilateral pose geometry／collider state。`tests/math_test.c:8184` 的 `silk_test_body_pose_reflex_reference` 以獨立 test oracle 對照 HTML non-tear branch，每個 sample 比較 balance，並在 phase boundaries 檢查左右 collider pose amounts。
- 此 fixture 只驗證 time-domain recurrence 與 pose amount routing；不代表 HTML full-scene numerical golden equivalence、Win32 pointer／capture replay、D3D11 runtime 成功或 pixel identity。後續人工 Debug log 已包含此 fixture，最新 math suite 為 3,265,333 assertions；同一 log 亦包含 450-step body-swing 與 450-sample body-transform fixtures，詳見 §14.38。


<a id="silk-ref-1437"></a>
## 14.37 2026-12-20 body-swing HTML trajectory regression extension

- HTML reference: `silk.html` 的 `physics(dt)` 位於 [lines 43133–43145](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43133-L43145)。No-pinch path 先在未 held 時讓 tension 乘 `exp(-9dt)`，再取 held target 的 x／y 分量乘 0.065／0.05，依 velocity-first spring／damping（62／6）更新速度，最後以新速度更新 swing offset。`drape.pinch` 是本專案明確排除的分支。
- Native owner 是 `SilkBodySwing`／`silk_body_swing_step`（`src/body_pose.h`／`src/body_pose.c`）；main 每個 1/90 s fixed substep 在 contact clear 後、stocking solver 前呼叫。既有 unit test 已覆蓋固定 held target、release decay 與 invalid-input atomicity；新增的 `silk_test_body_swing` trajectory extension 以 450 個 fixed steps 覆蓋三段變動 target／tension、兩次 re-grab、release tail、stale target／tension 忽略及 z 分量不影響 sway。
- Test oracle 每步獨立推導 tension、velocity、offset，並逐項比對五個 state values；這只驗證 no-pinch swing recurrence，不證明 main-loop call timing、完整 HTML scene state、body-transform pixel equivalence 或 Win32 capture replay。較早人工 Debug log 為 3,263,968 assertions PASS，該次增加的 2,700 checks 對應此 450-step extension。後續 log 已更新至 3,265,333 assertions，並包含 body-transform fixture；最新範圍見 §14.38。

<a id="silk-ref-1438"></a>
## 14.38 2026-12-20 body-group transform evaluator and display-frame trajectory regression

- HTML source：`silk.html:43865–43869`。在全部 fixed substeps 與 `drape.flush()` 後、renderer draw 前，先計算 `clamp(-swing.x×0.54 + reflex.balance×0.018, -0.045, 0.045)`，再加預設 breathing term `sin(elapsed×0.77)×0.0022`；`body.position.x` 等於最終 rotation 的 sine 乘 0.22。這是 HTML default non-reduced-motion path。
- Native calculation owner：`src/body_pose.c::silk_body_pose_evaluate_body_transform`，declaration `src/body_pose.h`。Main 在原有 render 前時點取 reflex balance、body swing offset x 與 display elapsed time，呼叫 helper 後一次提交 `SilkBodyTransform` candidate；結構 layout 與 renderer／picker／drag／yarn-shadow consumers 不變。
- Regression：`tests/math_test.c::silk_test_body_transform_animation` 用 450 個變動 display-dt samples 獨立比較 rotation／translation，並檢查正負 clamp、NaN／infinity／negative elapsed rejection 與 failure atomicity。此 fixture 僅測 pure mapping，不證明 main-loop schedule、Win32 capture replay、D3D11 runtime 或 pixel equivalence。
- 後續 `tests/compile.log` 的 3,265,333 assertions 已覆蓋此 body-transform fixture（相較 3,263,968 snapshot 增加 1,365 checks，與 450 samples × 3 checks 加 15 個 boundary／failure checks 相符）；但新增的 camera pointer-delta helper／trajectory 在該 log 之後，尚未 build／run。Native 尚未建立對應瀏覽器 `prefers-reduced-motion` 的 OS preference path；本 helper 保留 HTML 預設 breathing path。

<a id="silk-ref-1439"></a>
## 14.39 2026-12-20 camera orbit pixel-delta mapping and shared regression

- `silk_camera_rotate_by_pointer_delta` is the single native owner of the Win32 orbit sensitivity mapping. It uses `orbit_width=max(0.9×viewport_width,340)`, `yaw=−dx×2π/orbit_width`, and `pitch=dy×0.0021`; its double intermediates and finite／range checks reject invalid inputs before delegating to the quaternion rotation API.
- `src/win32_app.c` uses the shared helper only for `SILK_CAMERA_GESTURE_ROTATE`. The right-button `PAN` and wheel zoom paths remain unchanged. Gesture ownership, mouse capture, nearest-hit classification and the camera's orientation representation are unchanged.
- `tests/math_test.c::silk_test_camera_orbit_trajectory_step` derives the expected angles independently, checks the resulting quaternion and basis invariants, and is included in the ordered camera trajectory at six viewport widths. It also verifies NaN／infinity／zero-width rejection and failure atomicity.
- Source index: `src/camera.c` lines 173–204; `src/camera.h` lines 33–37; `src/win32_app.c` lines 541–550; `tests/math_test.c` lines 400–440. No `native-d3d11-foundation` code was copied for this slice.
- The latest manual `tests/compile.log` records **3,265,455 Debug assertions PASS** and includes `silk_test_camera_input_trajectory`; the log commit follows the source/test commit with no intervening C／HLSL changes. `tests/debug.log` records **508 runtime frames**, 13 CPU metrics, 2 GPU metrics, 4 dropped queries and 0 query errors. This establishes the camera helper's API-level Debug regression, not Win32 message／capture／focus／resize replay. The user reports all latest Debug／Release visual functions normal; per-material pixel/reference acceptance remains open.

## IMPLEMENT_DETAIL 主章節歷史狀態快照

以下段落原本散落於函式／演算法章節，屬於特定日期的 source、build、test 或 runtime snapshot，而非持續有效的函式契約。為保留資訊，附上原始行號與原文；目前狀態以 `WORK_STATUS.md` 與最新人工 logs 為準。

### 原 IMPLEMENT_DETAIL.md 行 163 — Scene integration snapshot before later source integration

此 owner **不等於完整 runtime scene**：目前只新增 cropped torso yoke／abdomen skin，並非完整 upper-body／full-body skin。Camera／current-position hosiery picking、ordinary／rise patch builders、Win32 drag target、CPU stocking solver／release settling、stocking contact→skirt fixed-step、post-substep derived-data 與 D3D11 opaque diagnostic renderer 已有 source connection；本輪再新增 skirt dirty flush 與 dynamic outer／hem VBs。Body pull-swing 與 display-frame reflex／bilateral leg-pose 已 source-integrated，尚待目標 build／test／runtime；body world transform 尚未接線；skirt outer／hem blocker picker 已讀 simulation-owned dynamic render meshes，waistband 與 body／briefs／saddle 仍讀 rest geometry；正式 material／transparent draw passes 與 GPU edge-shadow consumer 尚未建立。Completeness validation 只涵蓋 CPU owners，renderer resource validation 另由 renderer 建立時執行。

### 原 IMPLEMENT_DETAIL.md 行 296 — Rise stitch graph source-only snapshot

- `joined_stitch_count` 對應 copies 數大於一的 nodes。建圖成功時會先完成所有配置及 face references，再對 joined nodes 累加 incident triangles 的未正規化 cross products、正規化一次並寫回每個 copy；零向量和回傳零 normal。`silk_geometry_update_rise_stitch_normals` 接收 caller 提供的目前 positions／normal arrays，因此可在先完成 chart-local normal 計算後覆寫 joined-copy slots；失敗不部分寫入 normals。Graph build 的 output 必須零初始化或先 destroy；所有失敗路徑保留 caller graph 與 mesh normals。已在 `tests/math_test.c` 新增 graph-specific fixtures，涵蓋 source-order IDs／quantized cross-chart copies、invalid IDs、CSR offsets/counts、undirected unique adjacency、incident-face corner order（包含重複 corner 及第二輪仍收集首頂點低於 1.95 的 faces）、rest／current joined normals、unjoined-normal preservation、invalid-input failure atomicity 與 destroy；**本次尚未執行編譯或測試，故 fixtures 尚未驗證**。此程式仍未接入 scene／solver。

### 原 IMPLEMENT_DETAIL.md 行 301 — Pelvic saddle source integration snapshot

`silk_geometry_build_pelvic_saddle_mesh` 已建立獨立共享支撐面，輸出使用 `SilkGeometryMesh.side=0`。拓樸為 16 columns × 50 rows、867 vertices、4,800 indices；section 取樣順序、反轉後的 grid winding、area-weighted normals、column-edge normal seam 與 bounds 依本 branch `silk.html` 的 `pelvicSaddle`／`grid`／`closeNormalSeam` 路徑。它讀取 profile、arch lookup 與 tights course map，不併入兩側 hosiery charts 或 modalBriefs。新增 saddle fixtures 涵蓋拓樸、來源 rail／floor junctions、winding、normal seam、bounds、invalid／occupied output preservation 與 destroy；UCRT debug／release 各以 364,586 assertions 通過，PE import audit 亦通過。此 builder 尚未接入 scene；數值與索引契約以 SILK_REF §14.5.1 為準。

### 原 IMPLEMENT_DETAIL.md 行 307 — Briefs builder test snapshot

`silk_test_geometry_briefs_surface` 與新加入的 `silk_test_geometry_briefs_mesh` 均已登錄 test runner；後者檢查 owner／side、panel fitting reference、UV step、panel／join indices、determinism、finite position／normal／UV、bounds、index ranges、invalid input 與 output preservation。**本次新增的 builder 及其 regression fixtures 尚未執行編譯或測試**，因此目前只能確認程式與 fixtures 已寫入 branch，不能標示為通過。

### 原 IMPLEMENT_DETAIL.md 行 319 — Pre-flush skirt regression snapshot

目前 `tests/compile.log` 的目標 UCRT64 Debug／Release 記錄仍是前一版測試程式：兩種 build 各有 2,973,559 assertions PASS，裙身 rows 30–36 診斷為 samples=35719、hits=35719、misses=0、candidate_triangles=51640759、min_clearance=0.00567703593（row=33、column=235、skirt_triangle=38486、underlay=stocking_right triangle=33025）、max_penetration=0、max_hull_underestimate=0。Debug／Release 均記錄此結果；這是修改前 source 的離散三角形取樣基線，不是本輪 flush regression。

### 原 IMPLEMENT_DETAIL.md 行 321 — Skirt triangle diagnostic method and historic run

本次已將 `tests/math_test.c` 的 diagnostic 擴至 skirt render rows 30–36：七列逐一取樣 vertices 與水平 edge midpoints，共 8,071 點；六個 row bands 的每個實際 indexed triangle 再取 centroid 及三個內部 barycentric points，共 27,648 點，合計預期 35,719 samples。底層八組 mesh triangle 先按其 y interval 建立 128 個 buckets，query 時仍以原始 triangle y bounds 精確複核；另在 rows 30–36 各選 10 個 columns（共 70 條 reference rays），將 bucket query 的 candidate count、support radius、underlay mesh／triangle 與 exhaustive triangle scan 比對，避免索引漏列造成假陰性。診斷輸出最小 radial clearance、最大 penetration、hull support underestimate，並定位 skirt row／column／triangle、sample 類型／序號／座標及 underlay mesh／triangle。此變更只擴充 test-side measurement，沒有改動 skirt rest geometry、collision hull、renderer 或 shader。**驗證紀錄：**目前 tests/compile.log 的 Debug／Release 均已執行 35,719-point diagnostic 並記錄 35,719 hits／0 misses；math_test 各 2,973,559 assertions。70-ray bucket／exhaustive 比對由 regression source 執行，但 compile log 沒有獨立列印該 fixture 的摘要。此結果仍只代表離散樣本與測試涵蓋，不是連續曲面或 GPU rasterization 的完整證明；且 log 早於本輪新增的 skirt flush source。

### 原 IMPLEMENT_DETAIL.md 行 339 — Scene validator initial regression snapshot

`silk_scene_validate_stocking` 現在對每個 vertex 檢查：rest position finite；rest normal 與 rest wale 為 finite unit-or-zero vectors；UV 的兩個分量皆 finite 且落在 [0,1]；stretch finite 且非負；所有 indices 均在 vertex range。`silk_scene_is_unit_or_zero_vec3` 以 double 累加 length-squared，接受 length-squared ≤ 1e-12 的零向量（保留退化 chart 的合法輸出），或與 1 的差不超過 1e-3 的單位向量。這個檢查是目前 CPU mesh 的 renderer-input precondition，不代表 UV／wale／stretch 已上傳 GPU 或正式 shader ABI 已完成。`silk_test_scene_geometry_owner` 新增四項 malformed-data checks：UV < 0、非單位 rest wale、非單位 rest normal、負 stretch；每次都在 validation 後恢復原始 owner buffer。新增 assertions 尚未反映於人工 compile.log，需在目標 UCRT64 重跑 regression。

### 原 IMPLEMENT_DETAIL.md 行 413 — Briefs scene integration pending snapshot

- Native 已有 §3.5 所述的 fitted-surface evaluator 與完整 briefs mesh builder；但 builder 尚未接入 scene、renderer、picking 或 `dressHull`，且本次新增 fixtures 尚未執行。因此目前不能宣稱整體 briefs pipeline 已通過驗收或已可在畫面中 draw／pick／提供 liner triangles。

### 原 IMPLEMENT_DETAIL.md 行 497 — Old picker assertion baseline

- Earlier tests/compile.log snapshot 曾記錄 Debug／Release 各 2,973,559 assertions PASS，以及 rows 30–36 共 35,719 samples、35,719 hits、0 misses、min clearance 0.00567703593、max penetration 0 與 max hull underestimate 0。這是舊 baseline，已由 WORK_STATUS §29 所列較新的 3,258,511-assertion snapshot 取代；兩者均早於 body-transform integration／本次 include 修正，不得視為目前 source PASS。

### 原 IMPLEMENT_DETAIL.md 行 505 — Ordinary patch builder initial source snapshot

**目前已建立 topology-only builder：**`src/stocking.h`／`src/stocking.c` 提供 `silk_stocking_build_leg_patch` 與 `silk_stocking_destroy_patch`。輸入 initialized profiles、對應 side 的 `SilkStockingMesh`、`SILK_RENDERER_PICK_DISPOSITION_STOCKING` 的 `SilkRendererPick`；驗證 hit triangle、indices、barycentric、UV、position 一致，再依 SILK_REF §14.7.2 建立 ordinary patch 的橢圓支撐區域。實作包含 `reach=min(0.68,2.6*radius)`、U=128/V=140 chart、U seam wrap、row 1…139 範圍、saddle cut exclusion、`(1-d)^2.35` node weight、`(1-d)^1.35` load weight、rest normal、zero displacement／velocity、四向 local neighbor indices、完整 quad 的 xyz-component contact-face offsets，以及 `3*(centerY*(U+1)+centerX)` anchor offset。所有 arrays 由 patch 擁有；建立採 temporary aggregate，失敗不改寫 destination，destroy 可重複呼叫。Regression source 檢查 seam-wrap neighbor、node/load weights、neighbor ranges、contact-face component offsets、anchor component offset、saddle cut row exclusion、low-end y<0.02 rejection、rise-height y>2.72 rejection、side mismatch、invalid input／occupied destination transactionality 與 idempotent destroy。既有 UCRT64 Debug／Release math_test log 曾涵蓋當時的 ordinary／rise topology regressions；該人工紀錄不涵蓋本輪新加的 Win32／app lifecycle。

### 原 IMPLEMENT_DETAIL.md 行 511 — Rise patch regression source snapshot

Regression 在 `tests/math_test.c` 以實際 scene graph 尋找一個 y 位於範圍內且同時有左右 chart copies 的 joined stitch，驗證 anchor、跨 chart mask／copy identity、代表 normal、row、weights、zero dynamics、local adjacency、height cutoff、invalid barycentric input、occupied destination 與 idempotent destroy。先前目標 UCRT64 Debug／Release math_test log 涵蓋當時這組 topology regression；該紀錄不代表本輪新增的 Win32／app lifecycle 已通過編譯或實機測試。

### 原 IMPLEMENT_DETAIL.md 行 513 — Rise patch topology-only intermediate state

**刻意保留的後續界線：**目前 pick 與圖表都使用 rest positions；app 只持有 topology 與 copy descriptors，沒有把代表 position 寫回各 chart copy，也沒有 deformed-position picking、drag plane／target、dynamic normal update 或 solver。所有 copies 的 position／normal 同步屬於後續 particle update／solver transaction，不能把 topology selection 誤認為已完成動態 rise simulation。

### 原 IMPLEMENT_DETAIL.md 行 517 — Pointer/solver state separation snapshot

目前 SilkStockingDrag 保存 world anchor、固定 plane normal、raw／bounded world delta、body-local target、raw length／tension、depth offset、initialized 與 held。silk_stocking_begin_drag 只接受 nearest-hit picker 判定的左／右 hosiery hit；以 mouse-down 當刻 camera forward 正規化後固定 drag plane，並採 temporary aggregate 成功後才提交。Triangle、barycentric、UV 與 patch owner 仍分開保存在 SilkRendererPick／SilkStockingPatch。source solver 所需的 origin、age、anchor-rest、contact-node 或 release velocity state 尚未實作，不得把規格欄位視為已落地。現階段不建立 glove／hand mesh。

### 原 IMPLEMENT_DETAIL.md 行 527 — No-tear pointer target pre-solver snapshot

**No-tear 專案覆寫：**目前 C input path 保留未截斷的 raw_delta_world、raw_delta_length 與 raw_tension（所以 tension 可大於 1），但先將 drag-plane 平面內的位移長度限制在 0.918，再依 bounded length 計算 depth offset，最後轉成 body-local target_body_local。這讓輸入可持續至 button-up，而 solver input 不會隨 pointer 距離無界增加；depth offset 仍使 target 長度不等於 0.918。tension>=1 不呼叫 tear、rip cue 或 auto-release。這是專案覆寫，不是 HTML 在 tension>=1 後的行為。**目前只產生 target，尚無 solver 消費 target、vertices deformation、release settling 或實機連續拖拉驗收；新 regression source 尚待目標 UCRT64 build。**

### 原 IMPLEMENT_DETAIL.md 行 531 — Stocking solver integration source snapshot

**已落地的 CPU reference integration／collision slice（2026-12-19，尚待目標平台驗證）：**silk_stocking_step_cpu_reference 只接受 1/90 s fixed step，要求 ordinary／rise patch 恰有一個 active owner，並明確接收 scene-owned SilkLegColliders 與 borrowed SilkSkirtCollisionHull contact owner；caller 每個 fixed substep 先 clear contact field，solver 在碰撞修正／chart-copy 同步完成後 deposit，且不自行 clear。Velocity pass 先完整讀取舊 displacement 計算 neighbor coupling；下一 pass 才積分 displacement，執行 one-sided rest-normal constraint 與 collision correction。held spring=760、release spring=180+100×0.65=245，coupling held=70／release=110，damping held=34／ordinary release=12.55／rise release=2×sqrt(245)。Rise force 另依 rest normal 分解 normal load、tangent shear 與 slide/outward components。

### 原 IMPLEMENT_DETAIL.md 行 543 — Stocking collision regression initial snapshot

**本輪新增 collision regression source（2026-12-19，尚未執行）：**tests/math_test.c 的 silk_test_stocking_cpu_collision_regressions 以獨立 mesh positions、collider rows 與 contact arrays 建立 isolated fixture，不寫回 scene-owned storage。它直接執行 CPU reference，驗證 own +0.005／peer +0.010 padding、非均勻 angular radius 下從 current -X 改採 previous +X 後重新取樣、current／previous near-zero 及 deterministic degenerate fallback；另以 synthetic face quad 分別隔離 AB、AC、AD、ABD、ACD，檢查參與頂點的共同 correction。額外 fixture 驗證 AB correction 對同一 pass 後續 AC sample 的 in-place 影響、三輪上限及 no-contact early exit。既有 silk_test_geometry_leg_colliders 覆核 collider height-row／angular interpolation；這些均為 regression source，尚無本輪執行結果。

### 原 IMPLEMENT_DETAIL.md 行 544 — Derived-data API pre-main integration snapshot

**Derived-data source 已新增（細節見 §4.8，尚待目標平台驗證）：**ordinary／rise strain、current chart normals／seams、joined rise normals 與 current bounds 已有 CPU API；此 API 尚未由 main fixed-step loop 呼叫。Pose/reflex、Win32 release／capture-loss settling lifecycle、skirt solver 同 substep 呼叫、dynamic renderer upload 與 visible deformation 仍未完成。Regression source 已含 collision/contact fixtures，並新增 derived-data fixtures；兩者都不可在未執行目標 UCRT64 前標示 PASS。

### 原 IMPLEMENT_DETAIL.md 行 550 — Radial collision projection initial source snapshot

**Source 已實作（2026-12-19，尚待目標平台驗證）。**Radial projection 透過既有 silk_geometry_sample_leg_collider 取得 height-row／angular interpolation，保留 own／peer padding、peer previous radial direction fallback 及退化距離 fallback。Ordinary patch 先對 own leg 做 radial projection，再於 y<3.23 時投影 peer leg。Rise patch 僅在 canonical representative rest y<=3.00 的 lower-rise nodes 做同樣 own／peer projection；上方 continuous hip panel 不套用腿部圓柱碰撞。

### 原 IMPLEMENT_DETAIL.md 行 554 — Old collision acceptance snapshot

**驗收狀態：**上述 numeric fixtures 已寫入 tests/math_test.c，並納入 silk_test_scene_geometry_owner。修改前人工 tests/compile.log 的 Debug／Release math_test 各為 2,973,559 assertions；該 log 含 upper-skirt 35,719-point geometry diagnostic，但早於本輪 dirty skirt flush regression，不能宣稱新 flush 已通過。此次環境未執行本輪目標 MSYS2 UCRT64 Debug／Release build 或 math_test。CPU face correction 仍是 source-order serial in-place implementation。GPU wavefront 只有在 face dependency graph 驗證後才可啟用：同一 wave faces 不共享 vertices；所有共享 vertex face 的 wave order 必須保留 HTML row-major dependency；wave barrier 必須由所有 threads 一致通過。不得只因 workgroup 內不衝突就省略跨 group ordering。

### 原 IMPLEMENT_DETAIL.md 行 568 — Derived-data regression initial snapshot

**Regression source（尚未執行）：**tests/math_test.c 已加入 ordinary／rise derived-data fixtures，檢查 current strain、兩 chart bounds containment、U seam normals、rise-copy stretch／joined normals exact equality、非 finite input 導致失敗時所有 chart outputs 保持不變，以及 ordinary／rise park 後 bounds exact restore。現有人工 compile.log 不含這些新增 assertions。

### 原 IMPLEMENT_DETAIL.md 行 570 — Derived-data runtime integration intermediate snapshot

Main loop 已在全部 fixed substeps 後呼叫 derived-data transaction，並在 state changed 時更新 dynamic stocking vertex buffers；active release-settling patch 保留至 park。使用者已在 Debug／Release 實機確認 stocking pull 能正確影響 skirt solver 的可見形變。此項 runtime integration 已接線，但本輪新增的 Win32 input-state 與 render-collision broadphase source 尚未完成目標 UCRT64 regression／實機驗證；此句為該舊 snapshot 的待辦狀態；HOSIERY material／shadow 已由後續 §§7.10.5、14.28–14.31 source-integrate，目標驗證仍待完成。

### 原 IMPLEMENT_DETAIL.md 行 587 — Body reflex integration source snapshot

**Native connection status（2026-12-20）：**`src/body_pose.h`／`.c` 現已提供 app-owned reflex controller 與 bilateral pose transaction。Main loop 在 display dt clamp 後、fixed-step accumulator 前呼叫一次 `silk_body_pose_advance_reflex`／`silk_body_pose_apply`；不在 1/90 s loop 重複推進 reflex。Controller 保留 onset／excitation／lastLoad／active side／following／balance，使用 source 的 load threshold、0.055 s onset、critically-damped constants 與 contralateral 0.88／8.2 s⁻¹／balance 6.5 s⁻¹；tear pulse branch 排除。Balance state 已由 `silk_main_update_body_transform` 轉為 body Z rotation，並與 pull-swing／idle term 合成；transform source 尚待目標 build／runtime 驗證。

### 原 IMPLEMENT_DETAIL.md 行 589 — Pull-swing integration snapshot

Fixed-step pull-swing 亦已 source-integrated：SilkApp.body_swing 持有 body-local offset／velocity／tension；silk_main_fixed_substep 在 contact clear 後、stocking solver 前，每個 1/90 s substep 呼叫 silk_body_swing_step，不因沒有 active patch 而跳過。Held target 僅取 body-local x/y，沿用 0.065／0.05 sway scale、spring 62、damping 6 的 velocity-first 更新；released／absent pull 改用零 forcing，tension 按 exp(-9dt) 衰減。Skirt pinch 不移植。pull-swing state 已由 post-substep `silk_main_update_body_transform` 消費；body transform 接至 renderer／picker／drag，yarn-shadow light direction 亦轉換至 body-local 後依 dirty threshold 更新。這些均為 source integration，尚待目標 build／runtime 驗證。

### 原 IMPLEMENT_DETAIL.md 行 609 — Main-loop integration pre-build snapshot

**Native connection status（2026-12-20）：**main loop 已接入 display-frame reflex／leg pose transaction（每 frame 一次、在 fixed-step accumulator 之前）、1/90 s accumulator、每 substep transient contact clear → silk_body_swing_step → active stocking solver/contact deposit → skirt CPU solver，以及 post-substep stocking derived-data／skirt flush。Pose transaction 同步 bilateral skin／hosiery rest-current geometry、rest-wale、normals／bounds、joined rise normals／rest anchors、radial collider centers 與 live patch node rest-normal／previous-position；leg skin slots 2／3、stocking slots 6／7 皆為 dynamic VB。Pointer-up／capture-loss／focus-loss 以 held=false 保留 patch 進入 release settling；settling 期間重新命中 STOCKING 時會 park 舊 patch 並從同次 press 的 captured hit 建立新 patch。`silk_body_swing_step` 與 `silk_main_update_body_transform` 均已 source-integrated；body transform 在 fixed-step／post-substep uploads 後、renderer draw 前更新，並供 picker、drag、renderer 與 yarn-shadow light mapping 共用。上述新 source／regression 尚待目標 UCRT64 build／run。

### 原 IMPLEMENT_DETAIL.md 行 621 — Post-substep integration source snapshot

6. **Post-substep flush／derived data。** 所有 fixed steps 完成後，對 dirty skirt mesh 呼叫一次 `silk_skirt_flush_render_mesh`，依序完成 render mapping、panel separation、normal、hem／waistband 與 bounds 更新；dirty 時同步 skirt outer／hem-facing dynamic VBs。若 ordinary／rise patch 仍 active，呼叫 `silk_stocking_update_derived_data` 一次，更新 strain、兩 chart current normals／U／saddle seams、joined rise normals 與 current bounds，再同步 stocking dynamic VBs。main loop 隨後呼叫 `silk_main_update_body_transform`，將 pull-swing、reflex balance 與 elapsed breathing 映射成共享 rigid transform；renderer 在 draw 前建立 body-composed MVP，picker／drag 以同一 transform 維持 world/body-local 契約，yarn-shadow refresh 依 geometry version／local light direction 判斷。這些皆為 source integration，目標 build／test/runtime 尚待驗證。不可在每個 node 或每個 substep 重複 flush 高解析 render mesh。

### 原 IMPLEMENT_DETAIL.md 行 646 — Waistband/hull geometry regression pre-run snapshot

- 新增的 scene geometry regression 對 577 個 waist-edge 頂點逐點比較 waistband row 0 與 outer render row 36，並對 576 條相鄰 edge 逐線比較方向向量；同時檢查 top edge 相對 collision-support sample 的 seam allowance。這驗證的是 native 幾何資料與 hull field，不等同於對實際 GPU rasterization 或三角形間 hosiery 穿插的證明；尚待目標 UCRT64 regression 執行。

### 原 IMPLEMENT_DETAIL.md 行 648 — Old skirt assertion baseline

- silk_test_skirt_collision_hull 現檢查 outer render／simulation mapping，以及 waistband／hem-facing counts、top／hem endpoint attachment、U-seam positions／指定 normals、UV、hem reversed winding、finite geometry／normals、indices、bounds、invalid／occupied output preservation 與 destroy。開工時人工 tests/compile.log 的 2,121,423-assertion baseline 已包含 shell source／fixtures，但早於本輪 simulation source／fixtures；本輪新增的 shell 之後 assertions 與 simulation assertions 均尚未執行，不能以該 baseline 宣稱 PASS。

### 原 IMPLEMENT_DETAIL.md 行 649 — Skirt simulation owner / flush integration snapshot

- `SilkSkirtRestGeometry` 只擁有 outer／waistband／hem-facing rest-pose meshes、simulation rest positions 與 render mapping；動態 state 由分離的 `SilkSkirtSimulation` 擁有，避免混淆 immutable rest data 與 runtime data。Simulation initialization 深拷貝 outer／hem mesh，dirty flush 後更新 positions／normals／bounds 與 hem-facing derivative；waistband 仍為 rest baseline。Per-leg collider、stocking contact producer／skirt consumer fixed-step 已接線；本輪 flush／dynamic VBs 尚待目標環境驗證。

### 原 IMPLEMENT_DETAIL.md 行 656 — Skirt solver test initial snapshot

- Regression assertions 已加入 `silk_test_skirt_collision_hull`：覆蓋 owner arrays、3,078／20,736 counts、link order／stiffness、finite node state、重複初始化 calm-pose determinism、reset、invalid inputs、stocking pointer/held distinction、wind activation、inactive no-op 與 destroy。這些新 assertions 尚未執行；開工時人工 log 的 2,121,423 assertions 不涵蓋本次 source／fixtures。

### 原 IMPLEMENT_DETAIL.md 行 657 — Skirt simulation pre-integration snapshot

- 此切片尚未執行目標 UCRT64 compiler／runtime；不得標示 solver tests PASS。`SilkSkirtSimulation` 尚未由 scene builder 建立，亦未整合 fixed-step accumulator／stocking contact producer／render flush。

### 原 IMPLEMENT_DETAIL.md 行 675 — Contact producer/consumer integration snapshot

Native connection status（2026-12-19）：silk_stocking_step_cpu_reference 接收 caller-owned SilkSkirtCollisionHull *，在 collision／U-seam／rise-copy 修正後，對 y>2.54 的 ordinary patch nodes 或 rise canonical representatives 執行 contact deposit。ordinary patch 使用 silk_stocking_deposit_leg_patch_contact，rise patch 使用 silk_stocking_deposit_rise_patch_contact；兩者再呼叫 silk_skirt_deposit_collision_contact。Caller 必須在該 fixed substep 開始時先 clear；solver 不清除、不擁有 hull，並在 release park 前完成 deposit。**Main loop 已接入** clear → stocking step/deposit → silk_skirt_step_cpu_reference 的同一步順序。Skirt CPU simulation 與 post-substep stocking derived-data 已接線；本輪亦新增 skirt dirty-only render flush 與 outer／hem dynamic VB upload source，尚待目標環境驗證。

### 原 IMPLEMENT_DETAIL.md 行 748 — Old camera assertion snapshot

- CPU regression 檢查 anchor 不漂移、zoom 上下限、wheel 方向、distance／orientation 不變及 invalid input transactionality。2,973,559 assertions 是較早的歷史 log snapshot，不是目前最新數字；目前人工 log 與測試範圍見 `docs/WORK_STATUS.md`。該歷史 log 不涵蓋 source/test revision 634ba47a473cabf43d83f561546dcd76978f3b3c 的 upper-skirt multi-row／triangle-interior diagnostic。**實機驗收 PASS（依使用者 2026-12-18 確認）：**wheel up/down、倍率 1–8、游標 anchor、zoom 後 pan、viewport resize 與非 client pointer 處理。後續修改只需保持原行為，不再列為待驗收。

### 原 IMPLEMENT_DETAIL.md 行 762 — Pre-final renderer/picker integration snapshot

目前 picker 仍是逐 triangle CPU scan，尚未建立 dynamic BVH/refit；ray 在 world space 建立後 inverse-transform 為 body-local，`SilkRendererPick.position` 保持 body-local。Display-frame bilateral leg pose、pull-swing、body-group transform 與 transform-aware renderer／picker／drag／yarn-shadow mapping 均已 source-integrated，目標 UCRT64／D3D11.1 build／runtime 尚待驗證。Stocking CPU solver、rise-copy synchronization、contact deposit、release settling 與 post-substep derived-data／dynamic VBs 已接線；skin maps／skin shader、intact-yarn shadow PCF、透明 hosiery far/near back/front draw passes亦已 source-integrated。此段為較早 renderer snapshot；目前 torso yoke／abdomen／pelvic saddle 已由 §7.10.8 source-integrate，briefs 已由 §7.10.7 source-integrate；其他尚未列出專用 pass 的 geometry 仍依其各自 acceptance 狀態處理；skirt wool/pile 已於 §7.10.6 source-integrated，待目標 acceptance；此處不得稱為正式 material renderer 完成。使用者先前確認的 Debug／Release stocking-to-skirt visual response 僅適用舊 source snapshot，不代表本次 source 已通過 build／runtime。

### 原 IMPLEMENT_DETAIL.md 行 950 — Old 4,092-frame runtime snapshot

repository 目前保存的人工 tests/compile.log 記錄 UCRT64 Debug／Release build、D3DCompile VS／PS CSO、package 與 PE import audit；兩次 math_test 均為 2,973,559 assertions PASS，另有 35,719／35,719 upper-skirt samples hit、0 misses、minimum clearance 0.00567703593、maximum penetration 0、maximum hull underestimate 0。tests/debug.log 記錄 D3D11 FL 11_1、4,092 frames、stocking drag／release-settling 與正常 shutdown；renderer.diagnostic_pass mean 4.6669 ms 包含 draw submission／Present，是局部 CPU scope，不是 GPU time／完整 frame time／FPS。這些 log 均早於本輪新增的 skirt flush source。

### 原 IMPLEMENT_DETAIL.md 行 971 — Yarn-shadow body-transform snapshot

HTML 的原始流程為每條腿建立獨立 1024×1024 coverage/depth target；caster 使用該腿目前 deformed stocking geometry。shadow camera 為 orthographic bounds x/y ±2.20、near=0.25、far=9，focus=(0,2.05,0)，eye 位於 focus + normalized direction×5。光方向為 (-0.73,0.52,0.87)。截至 `docs/WORK_LOG.md#detail-1433`，body-group rigid transform 已完成 source integration：renderer 將固定 world light direction (-0.73,0.52,0.87) 經 body rotation 的 inverse 轉為 body-local；caster、receiver 與 yarn_light_matrix 維持 body-local，body translation 不改變 local shadow projection。目標 UCRT64／D3D11.1 runtime 與視覺驗收尚未執行。

### 原 IMPLEMENT_DETAIL.md 行 1104 — sRGB output source snapshot

silk.html 明確設定 renderer output color space 為 sRGB。Native 選擇：swap chain 保持 DXGI_FORMAT_R8G8B8A8_UNORM，backbuffer RTV 明確使用 DXGI_FORMAT_R8G8B8A8_UNORM_SRGB；RTV 寫入時作一次 linear-to-sRGB encoding，不另加 HLSL gamma encoding。Device 初始化檢查 sRGB format 的 D3D11_FORMAT_SUPPORT_RENDER_TARGET 與 D3D11_FORMAT_SUPPORT_BLENDABLE；Feature Level 11_1 對 sRGB render target 的 alpha blending 在 linear space 執行。Data／normal／depth／coverage 不因 backbuffer 是 sRGB 就改成 sRGB SRV；photo／grain／dermis 依 §7.1.3 保留各自 UNORM sampling 語意。Source 尚待目標 runtime 驗證。

### 原 IMPLEMENT_DETAIL.md 行 1150 — HOSIERY phase integration snapshot

- HOSIERY `phase[0]` 已接上 display clock：native 以獨立累積、未受 physics 55 ms clamp 影響的 display clock，按 `0.68 rad/s` 換算 HTML 的 `(ms * 0.00068) % TAU`，驅動 HLSL softbox 方向；source 已接通，尚待 UCRT64／實機驗證。HTML 的 `reduced` 分支會停用 phase；native 尚未接入等價的 reduced-motion preference，因此目前在 app 前景執行時持續動畫。

### 原 IMPLEMENT_DETAIL.md 行 1164 — Pre-integration skin pipeline toolchain snapshot

- 目標 Windows toolchain 尚未編譯 WIC／skin／hosiery／shadow HLSL，亦未執行 Debug／Release build、shader checker、math tests、package／PE import audit。

### 原 IMPLEMENT_DETAIL.md 行 1165 — Skin-map visual inspection acceptance note

- Skin map 的 top-down orientation、UV、packed-channel 語意與 minification sampling 尚未用目標畫面／測試圖核實；不可只憑 source 推論視覺相等。

### 原 IMPLEMENT_DETAIL.md 行 1180 — Wool test source-only snapshot

- 新增 tests/wool_test.c，檢查兩次生成逐 byte deterministic、alpha 全為 255、raised-fibre B channel 非空、ground channels 非空與 G-channel range。Makefile 的 wool_test 已加入 make test，但尚未執行。

### 原 IMPLEMENT_DETAIL.md 行 1193 — Renderer draw-order intermediate snapshot

- 本節當時的 renderer snapshot：skirt slots 8／9／10 已從 solid diagnostic loop 排除；briefs slot 5 由 §7.10.7 專用 knitted pass 繪製；在本節 commit 當時，yoke／abdomen／pelvic saddle 仍為 solid diagnostic。後續 §7.10.8 已將 slots 0／1／4 改由 torso skin passes 消費；現況以 §7.10.8 為準。Skirt 仍沿 body-local normal／view／lighting contract，MVP 使用既有 body-composed matrix；沒有改動 camera、fixed-step、CPU solver、picker 或 worker pool。

### 原 IMPLEMENT_DETAIL.md 行 1198 — Skirt material pre-build snapshot

- 本工作環境沒有目標 MSYS2 UCRT64／MinGW-w64、Windows SDK／D3D11 runtime 或可用 HLSL compiler；本節當時尚未執行 Debug／Release build、make test、六個 skirt shader entries、package／PE audit 或 D3D11.1 hardware runtime。現行完整 shader output list 已於後續增加 briefs 與 torso entries；目前驗收清單見 §7.10.7–§7.10.8。

### 原 IMPLEMENT_DETAIL.md 行 1199 — Skirt material pre-runtime visual baseline

- 現有 tests/compile.log、tests/debug.log 未修改；其 GPU timing baseline 不代表新增 skirt pass 的 GPU cost。使用者提供的 Debug／Release 畫面正常回報是本次 source 修改之前的基線，不能代替新 skirt material 畫面檢查。

### 原 IMPLEMENT_DETAIL.md 行 1223 — Briefs material pre-build snapshot

- Existing tests/compile.log 與 tests/debug.log 早於這個 slice，不含 briefs CSOs。需在目標機重跑 Debug／Release build、`make test`、shader checker、package／PE audit；並以 D3D11.1 檢查 front view 的 knit／stitch／seat cavity／hem light，以及 body／camera rotation 下的 lighting／tangent response。必要截圖依 §10.1 保存為 `tests/test_briefs_front_01.png`。通過前不宣稱 pixel equivalence 或 Stage 3A complete。

### 原 IMPLEMENT_DETAIL.md 行 1251 — Torso material pre-build snapshot

- Existing tests/compile.log／debug.log 早於這三個新 entrypoints；使用者回報的 Debug／Release 畫面正常亦是 source change 前的基線。未修改人工 logs。此輪未執行 Debug／Release build、`make test`、三個新增 entrypoints 的 SM5.0 compile、package／PE audit 或 D3D11.1 runtime／visual test。

### 原 IMPLEMENT_DETAIL.md 行 1252 — Torso material later validation snapshot

- 目前這些目標 build／shader／package／PE audit 已由最新 `tests/compile.log` 記錄，D3D11.1 pipeline creation／正常 shutdown 亦見最新 `tests/debug.log`，使用者另回報 Debug／Release 畫面功能正常；精確紀錄見 `docs/WORK_STATUS.md`。仍需保留 yoke／saddle seam、abdomen navel detail、waistband concealment、body Z rotation 下 world-space tangent／lighting、briefs／skirt／hosiery 與 camera／picker／drag 的逐項 reference acceptance。最新 log 沒有獨立記錄 D3D11 debug-layer hazard audit、pixel diff 或材料校準，因此不據此宣稱 visual equivalence 或 Stage 3A complete。

### 原 IMPLEMENT_DETAIL.md 行 1449 — Fixed-step integration historic snapshot

4. `silk_body_pose_advance_reflex`／`silk_body_pose_apply` 已在 main.c display-frame pre-step 接線；pose CPU transaction 與 leg-skin／stocking dynamic VBs 均在固定步批次後完成同步。`silk_stocking_step_cpu_reference`、`silk_stocking_update_derived_data` 與 fixed-step connection 亦已接線：每 frame accumulator、每 substep clear contact→stocking solve/contact deposit→skirt solve；全部 substeps 後 dirty skirt flush 一次，再對 active stocking patch 更新 derived data 並同步 stocking dynamic VBs。Skirt outer／hem dynamic VBs 於 flush 後同步；waistband 靜態。此段紀錄的是 fixed-step／pose integration 初次接線時的歷史驗證狀態；當時 2,973,559 assertions 的 log 不能證明該時點之後的 source。後續人工 log 已更新為 3,265,333 Debug assertions，涵蓋 reflex、body-swing 與 body-transform fixtures；但仍早於 `docs/WORK_LOG.md#detail-1438` 的 camera pointer-delta helper／trajectory，該新 slice 尚未 build／run。

### 原 IMPLEMENT_DETAIL.md 行 1470 — Body transform source-only verification snapshot

3. 所有 post-substep dynamic uploads 完成後，`silk_main_update_body_transform` 將 `SilkBodySwing.offset_x`、reflex balance 與 elapsed breathing 項映射至 body Z rotation，並依 `sin(rotation) * 0.22` 設定 world-X translation。此函式在 `silk_renderer_draw_frame` 前執行；renderer、picker、drag 與 yarn-shadow light mapping 共用同一 `SilkBodyTransform`，CPU solver state 不離開 body-local。這是 source integration，目標平台 build／test／runtime 尚待驗證。

### 原 IMPLEMENT_DETAIL.md 行 1472 — Renderer old 386-frame GPU metrics snapshot

5. Renderer 目前已 source-integrate 11-slot material pass：先清除白色 diagnostic background；leg-skin slots 2／3 使用 `skin.hlsl`、各自 skin maps 與 per-leg yarn-shadow PCF；再繪製 yoke slot 0／pelvic-saddle slot 4 的 torso pelvic-skin pass、briefs slot 5 knitted pass、skirt slots 8／9／10 的 outer／hem／waistband opaque passes 與 outer pile alpha overlay、abdomen slot 1 torso-skin pass；最後依 HTML yaw predicate 將 HOSIERY slots 6／7 far-to-near 排序，每腿依序執行 Cull Front／Cull Back 透明 passes，採 alpha blend、LESS_EQUAL 與 depth-write disabled。Hosiery caster pass 以兩組 1024×1024 intact coverage／depth targets 更新 leg-skin receiver。上述專用材質 owners 自 solid diagnostic loop 排除；renderer destroy 負責其資源生命週期。11 組 index buffers 全 immutable；七組 base POSITION／NORMAL streams 與六組 dynamic leg-skin／hosiery／skirt streams 保持各自 owner。Debug-only 8-slot timestamp/disjoint ring 已 source-integrated：`renderer.scene_draw_gpu` 量測 back-buffer clear／scene material draws（不含 yarn-shadow 或 Present），`renderer.yarn_shadow_gpu` 只量測實際 dirty refresh 的 caster redraw。結果以 disjoint Frequency 換算，延遲至少 3 frames、使用 DONOTFLUSH 非阻塞輪詢；現有 log 的 GPU 數值僅為 386-frame 舊 snapshot，不能替代新 torso pass 的 runtime evidence，也不是完整 frame time／FPS。

### 原 IMPLEMENT_DETAIL.md 行 1495 — CPU timing instrumentation snapshot

Debug CPU timing scopes（2026-12-19 source candidate）：main loop 將輸出 `simulation.fixed_step_batch`、`stocking.fixed_step`、`skirt.fixed_step`、`skirt.contact_clear`、`stocking.derived_data`、`skirt.render_flush`、`skirt.render_upload`、`stocking.render_upload`。其目的在 lift path 中區分 stocking integration／collision、skirt PBD／collision、post-substep mapping 與 dynamic VB upload；batch scope 用來與子 scope 比較，不可將兩者相加。這些 scope 只在 `SILK_DEBUG` 編譯為 QPC measurement，Release 為 no-op。既有 `tests/debug.log` 沒有這批 scopes，必須由新 binary 執行相同 drag trajectory 才有資料；renderer 的 CPU Present scope 不代表 GPU time 或 FPS。

## IMPLEMENT_PLAN call-flow 圖的驗證狀態標籤修訂

原 Plan 圖中的 source-only／target-pending 標籤，是建立該圖時的狀態快照；現已依最新人工 build／runtime logs 修正為已覆核的範圍。保留原標籤與行號供追溯：

### 原 IMPLEMENT_PLAN.md 行 273

        T0 --> T1["[source 已接線；待目標驗證] silk_body_swing_step(step)"]

### 原 IMPLEMENT_PLAN.md 行 283

        F5 --> F6["[source 已實作；待目標驗證] dirty only：silk_skirt_flush_render_mesh（once）"]

### 原 IMPLEMENT_PLAN.md 行 284

        F6 --> F6a["[source 已實作；待目標驗證] outer／hem dynamic VB WRITE_DISCARD；waistband static"]

### 原 IMPLEMENT_PLAN.md 行 288

        F8a --> F7["[source integrated; target validation pending] silk_main_update_body_transform + body-composed renderer/picker/drag"]

### 原 IMPLEMENT_PLAN.md 行 291

        F10 --> F11["UNORM_SRGB RTV output → silk_renderer_present；Debug GPU timestamp/disjoint ring source-integrated；target validation pending"]

### 原 IMPLEMENT_PLAN.md 行 299

`silk_body_calculate_pose_travel` 是 scene 建置時的 pose-row／collider-travel 預計算，不是每 frame 重算；`silk_body_update_reflex_pose(display_dt)` 在 accumulator 前每 display frame 執行一次。`silk_body_swing_step(step)` 對應 HTML `physics(step)` 開頭的 pull-swing／tension update，已 source-integrated；必須每個 fixed substep 執行，即使沒有 active patch，仍待目標 UCRT64 regression 驗證。`silk_main_update_body_transform` 亦已 source-integrated：在 fixed-step／post-substep uploads 後、draw 前更新共享 body transform；renderer、picker、drag 與 yarn-shadow light mapping 使用一致座標契約。每一 substep 保持 `dressHull.clear → body swing/tension → stocking physics/collision → contact deposit → skirt step`；全部 substeps 完成後才 flush 一次 skirt render mesh。



## 44. 2026-12-21 WM_SIZE viewport-change pointer cancellation

### Source and regression changes
- `src/win32_app.c` commits `ffa9cdbe4ba4ad1b3573645da0996b54273f3eb2`、`51c88c24beb8506676fcdd1ac679ff564085a6ee`、`822acf4edf54b863d0470cdb683267c2f87bcbff`：`WM_SIZE` 只在 `silk_pointer_state_has_active_owner` 判定 app 有 active owner／held drag 時才呼叫 `silk_win32_cancel_pointer_interaction`；idle size 不碰 capture，避免打斷系統 non-client sizing loop。
- `src/pointer_state.h` commit `2f7b0d9f91064facb47188a4700780def4d43a74`：新增無配置、Win32-independent 的 `silk_pointer_state_has_active_owner` predicate；包含 pointer state 與 held-stocking fallback。
- `tests/math_test.c` commits `d526d474b58a8de42eb9342c52a746e1fb050b8f`、`08acf210f938ab36452391a91723a8204085ce6a`：新增並註冊 `silk_test_pointer_state_resize_cancellation`，覆蓋 idle／null／held fallback 與有效 CAMERA_ORBIT／STOCKING_DRAG／PAN 的 owner predicate、取消、move dispatch 停止及重新開始 gesture。

### Recursive impact review
- `silk_win32_cancel_pointer_interaction` 先結束 left owner，再結束 right PAN，必要時修復不一致狀態，最後清空 pointer state 並釋放該 HWND 的 capture。被取消的 stocking drag 經 `silk_stocking_end_drag` 釋放 held flag，但保留 patch 供既有 1/90 s release-settling solver 使用；不呼叫 park/destroy。
- Active cleanup 在清空 pointer owner／drag held 後才 `ReleaseCapture`；相應 `WM_CAPTURECHANGED` 再進入時不會重複結束 active drag。Idle `WM_SIZE` 不呼叫 cleanup，因此不會因 app 沒有 pointer owner 而釋放可能由系統 move／size modal loop 使用的 capture。Resize dimensions、minimized handling 與 renderer frame-boundary resource recreation 順序維持原狀。
- Microsoft Learn 已核對：`WM_ENTERSIZEMOVE` 在視窗進入 move／size modal loop 時送達（https://learn.microsoft.com/en-us/windows/win32/winmsg/wm-entersizemove）；window message reference 列明 `WM_SIZE` 在視窗尺寸改變後送達（https://learn.microsoft.com/en-us/windows/desktop/winmsg/windows）；`GetCapture` 讀取目前 thread 的 capture window（https://learn.microsoft.com/en-us/windows/desktop/api/winuser/nf-winuser-getcapture），`ReleaseCapture` 會釋放目前 thread 的 mouse capture（https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-releasecapture）。
- Camera quaternion／focus／zoom、wheel anchor、orbit pixel mapping、right-pan basis、client／screen conversion、picker／hit classification、stocking patch topology、solver／skirt contact、renderer／GPU resources、HLSL／CSO、ABI 及 jobs scheduling 均未修改。Existing wheel／pan／zoom-after-pan／outside-client handling paths were not edited.
- 沒有使用 `native-d3d11-foundation` source；本分支既有 shared cleanup 足以實現規格。

### Verification boundary
- 新 regression source 已加入 Debug `math_test` registration，但本環境只有 Linux GCC，沒有 MinGW UCRT／Windows SDK／D3D11 runtime；未執行目標 Debug／Release build 或 Windows message／capture replay。
- 最新人工 `tests/compile.log`／`tests/debug.log` 是這次 source/test commit 之前的基線，不涵蓋新 test 或 `WM_SIZE` integration。舊的 3,265,455 assertions／19 shader entries／package／PE audit 與 266-frame runtime log仍按原內容記錄，不修改人工 logs。
- 本切片只完成 source integration 與 pure state regression source；Stage 3B 真實 Win32 message/capture/focus/resize replay 仍待目標 Windows 驗收。


## 45. 2026-12-21 HTML no-pinch pull-swing numerical checkpoints

### Source and regression change
- `tests/math_test.c` commit `30da2430dd4cd13add43d3522ff3080d01df6ae4` adds and registers `silk_test_body_swing_html_reference`. The fixture advances the production `silk_body_swing_step` for 30 deterministic 1/90 s substeps and checks static offset／velocity／tension checkpoints at steps 5、10、16、21、30 with absolute tolerance 1e-12.
- Inputs deliberately cover held pull, release, re-grab, and stale nonzero target values while released. The latter must not become forcing when the no-pinch path has no active grab.
- The reference equations were checked against the current branch's actual `silk.html` `physics(dt)` implementation: velocity-first spring／damping update, followed by position advance; released tension decays by exp(-9 dt). The runtime implementation in `src/body_pose.c` was inspected and not changed.
- `docs/IMPLEMENT_DETAIL.md` §4.9 now records the fixture and its limited scope; `docs/SILK_REF.md` §14.16 links directly to the test source.

### Recursive impact review
- This is test-only source. `Makefile` already includes `tests/math_test.c` in `TEST_SOURCES`; `make test` already runs `math_test.exe`; `scripts/build.sh debug` invokes the test target. No build-script or Makefile change is needed. Release intentionally does not build or run the separate math/jobs/wool regression executables.
- `silk_body_swing_step` inputs／outputs, `SilkBodySwing` layout, main-loop scheduling, fixed-step order, body transform, camera/picker coordinate mapping, stocking／skirt solver, renderer resources, shaders／CSO, Win32 message handling, packaging, imports, and runtime behavior were not modified.
- No code was copied from `native-d3d11-foundation`. The current branch's source and its HTML behavior were sufficient for this filtered test-only addition.
- The fixture covers only the no-pinch pull-swing recurrence. It is not a full stocking／skirt HTML golden trajectory and does not close Stage 5.

### Verification boundary
- A standalone C arithmetic check on this Linux host reproduced all five hard-coded checkpoints with zero summed absolute difference. This checks the stored constants and recurrence arithmetic, not the repository's Windows build or execution of `silk_test_body_swing_html_reference`.
- This environment has Linux GCC/Clang tools only; it has no `x86_64-w64-mingw32-gcc`, MSYS2 UCRT64 environment, Windows SDK headers, or D3D11 runtime. Therefore `scripts/build.sh debug`／`scripts/build.sh release` and the updated `math_test.exe` were not run. The existing manual logs predate this new test and were not edited.
- Latest manual baseline remains `tests/compile.log`: 3,265,482 assertions, 113-step serial／parallel match, jobs／wool tests, 19 SM5.0 entrypoints, package and PE audit. Latest `tests/debug.log` records 287 frames、13 CPU metrics、2 GPU metrics、4 dropped queries、0 errors; scene draw average 28.4037 ms (n=283), yarn-shadow average 0.7648 ms (n=78). These are prior evidence, not validation of this newly added test.


## 46. 2026-12-21 display／fixed-step／render clock integration regression

### Source and regression changes
- Source/test commit：`1282e9399aa9f0f38486ac07cb92e82e04a6f16a`，只修改 `tests/math_test.c`；新增並由 `silk_test_scene_geometry_owner` 呼叫 `silk_test_body_animation_clock_integration`。
- Regression 以 240 個 deterministic display frames 驅動 production `silk_body_pose_advance_reflex`／`silk_body_pose_apply`、`silk_body_swing_step`、`silk_body_pose_get_reflex_balance` 與 `silk_body_pose_evaluate_body_transform`。獨立 test oracle 分別覆核 reflex、每個 1/90 s pull-swing substep 與 render-frame transform。
- 時鐘順序按目前 `src/main.c`：raw display delta 累加 visual elapsed time；simulation/reflex delta clamp 至 0.055 s；每 display frame 更新一次 reflex／bilateral pose；accumulator 可執行零至多個 fixed substeps；全部 substeps 後每 display frame 評估 body transform。輸入包括 80 ms raw frame、held pull、release、re-grab、左右側切換與變動 target／tension。
- 對應來源是本 branch `silk.html` 的 `physics(dt)`、`tickReflex(dt)` 與 `animate(ms)` clock/render 順序。專案排除 `drape.pinch`，不把 pinch force 放入 fixture。

### Recursive impact review
- 測試呼叫者與被呼叫 API 已逐層核對：`silk_test_scene_geometry_owner` → 新整合 fixture → 既有獨立 reflex oracle／geometry checker、production body-pose API、pull-swing API、body-transform evaluator。測試沒有直接呼叫 main 的 static helper，且明確不宣稱驗證 WinMain 排程。
- `Makefile` 的 `TEST_SOURCES` 已包含 `tests/math_test.c`，`test` target 執行 `math_test.exe`；`scripts/build.sh debug` 會執行 test target。Release 按 `WORK_PROMPT` 規則不執行 standalone math/jobs/wool regression。
- 沒有修改任何 runtime source、`SilkBodyPose`／`SilkBodySwing` ABI、fixed-step schedule、stocking／skirt solver、contact ordering、camera／picker／Win32 input、renderer／GPU resource、HLSL／CSO、Makefile 或 build script。既有相機 wheel／zoom／pan／orbit 路徑與白色 diagnostic background 均未碰觸。
- 未使用 `native-d3d11-foundation` 原始碼；本 branch HTML、Detail 與 production C functions 已足以建立此測試。

### Verification boundary and log reconciliation
- 獨立數值模擬核對此 240-frame 序列會產生 527 個 1/90 s steps、9 個沒有 fixed step 的 display frames、144 個具有多個 fixed steps 的 display frames；最終 reflex value／following／balance 均回到零。這只核對 trajectory arithmetic，**不是 C regression 執行或 repository build**。
- 本環境只有 Linux GCC，沒有 MSYS2 UCRT64、MinGW-w64 GCC、Windows SDK／D3D11 runtime；因此新 fixture 尚未在目標 `math_test.exe` 執行，也未執行本輪後的 Debug／Release build。
- 本輪重新讀取目前 branch 的人工 logs，發現既有狀態摘要數字已過時：目前 `tests/compile.log` blob `7c48c1d8afc9352021eeba152e2c444fc8a552cb` 報告 **3,265,538 assertions PASS**、113-step serial／parallel trajectory match、jobs／wool tests PASS、Debug／Release 各 19 個 SM5.0 entrypoints、package／PE audit PASS。相較舊摘要 3,265,482 多 56，恰等於前一個 30-step checkpoint fixture 的 56 checks；log 未記錄 source SHA，因此只據實記錄 log 結果，不推論精確 build commit。此 log 在本次新整合 fixture 加入前讀取，不能作為新 fixture 的通過證據。
- 目前 `tests/debug.log` blob `a7e52bca77ebfcd4bc598987119c3a5607e4fa8f` 實際記錄 **185 frames**、13 CPU metrics、2 GPU metrics、4 dropped queries、0 query errors；GPU scene draw avg **28.1764 ms（n=181）**、yarn shadow avg **0.7795 ms（n=80）**。這取代 WORK_STATUS／LAST_WORK_REPORT 中舊記載的 287 frames／28.4037 ms／0.7648 ms；人工 log 本身未修改。兩個 GPU scopes 均不是完整 frame time／FPS。
- 使用者回報最新 Debug／Release 顯示與互動畫面功能正常；這是使用者提供的實機狀態，本輪沒有重新執行 Windows runtime 或產生新的 visual evidence。Win32 message replay、完整 HTML state golden trajectory、D3D11 debug-layer hazard audit、逐材質 pixel/reference、120D 實物校準及 clean-machine acceptance 仍未完成。

## 47. 2026-12-21 Debug-mode Win32 replay and D3D11 InfoQueue audit integration

### Source and test changes

- src/app.h commit e63f431414f5cce0a3fe3a47e9592799f5ad1dbf declares the Debug-only Win32 test entrypoint.
- src/win32_app.c final integration source commit b693a7cf18a54e5ceedd626427f1d71481e44055 adds silk_win32_run_input_integration_tests. It registers a temporary class using the production silk_win32_window_proc, creates an isolated SilkApp without scene or renderer, briefly shows/activates the test window to meet the foreground requirement of SetCapture, then hides and destroys it.
- tests/win32_input_test.c commit 304a60f93582de499f11200366b9de347402b8ae supplies the executable entrypoint and writes the test outcome through the existing Debug logger to tests/debug.log.
- Makefile commit 4b84c89cd7fd6b312a16d5c9a00bb7a400e84e62 adds build/win32_input_test.exe to the Debug make test target. scripts/build.sh debug already invokes this target. Release does not build or run this test executable.
- Replay assertions cover press-scoped ownership/capture, left/right exclusion and independent release, captured movement beyond client bounds, wheel screen/client coordinate conversion and outside-client rejection, actual ReleaseCapture → WM_CAPTURECHANGED, actual SetFocus to a child edit control → WM_KILLFOCUS, injected WM_CANCELMODE and WM_ACTIVATEAPP(FALSE), and actual SetWindowPos → WM_SIZE for active cancellation and idle-capture preservation.
- The test uses SendMessage for the pointer/button/wheel events, WM_CANCELMODE and WM_ACTIVATEAPP(FALSE). It does not emulate physical mouse hardware or a cross-process Alt+Tab; the latter remains a target-Windows manual OS smoke item. If Windows denies foreground activation, the test fails explicitly rather than skipping capture assertions.
- src/renderer.h commit d1de8b05333ca218463cab2fbef85985c28cd500 adds the Debug-only ID3D11InfoQueue owner and changes silk_renderer_destroy to return audit success.
- src/renderer.c final Debug audit source commit cb751a23e3b21451248c71c9567b9c8f5f10f753 sets D3D11_CREATE_DEVICE_DEBUG only under SILK_DEBUG, queries ID3D11InfoQueue, and reads all stored messages during renderer teardown. It counts corruption/error/warning messages and messages discarded by the InfoQueue message-count limit; warning-or-higher or discarded messages make the audit fail. The InfoQueue helper and interface field are compile-time isolated from Release.
- src/main.c commit 718c94d57bace1ee47be380534c8457a67dd19ac propagates a failed D3D11 audit as nonzero process exit code 6, unless an earlier failure already selected another exit code. A missing SDKLayers runtime is reported explicitly; no non-debug fallback device is silently accepted.
- docs/IMPLEMENT_DETAIL.md commit 35b15dbc66ada56216fc41475f78ffb4e36572ad adds §10.2 with test scope and evidence boundaries. docs/IMPLEMENT_PLAN.md commit 2b91d0a5c0b4d72f9f65f9aaa01b385624dd1d98 updates the Stage 3A／3B／5 gates. The current-state summary and latest report are synchronized separately.

### Recursive impact review

- Win32 production event mapping, camera yaw/pitch math, wheel zoom range/anchor, screen-right/up pan basis, picker and hit classification, stocking drag ownership/solver, release settling, geometry, scene, and renderer presentation paths were not changed. The added function is #ifdef SILK_DEBUG-only and calls the existing window procedure on a private temporary HWND.
- SetCapture is documented as foreground-window-only for full mouse capture. The harness makes its temporary window visible and foreground before capture; it does not attempt to use a hidden background window. It then releases capture, hides/destroys the window, unregisters its class, and attempts to restore the previous foreground window.
- Focus test uses a child EDIT control created on the same UI thread; this produces an OS focus transition into WM_KILLFOCUS. WM_ACTIVATEAPP(FALSE) remains directly injected and therefore is not a substitute for switching away to another process. The test checks active gesture owner cleanup and does not claim complete interactive-window lifecycle coverage.
- silk_renderer_destroy return-type call sites were checked across the current C source/test files: the application shutdown in src/main.c consumes the result; the renderer's own partial-initialization cleanup remains a failure path that already returns initialization failure. No other external caller was found.
- Debug-only D3D members/includes/helper are guarded by SILK_DEBUG; Release keeps only the original BGRA device flag and returns success from the cleanup routine without InfoQueue work. Release target policy remains unchanged and no release regression executable was added.
- The InfoQueue reference acquired via QI is released before the underlying context/device references; renderer-owned resources are released after ClearState and before queue inspection. The audit does not change resource ownership of the renderer's other COM objects.
- Existing tests/math_test.c HTML pull-swing checkpoints, mixed display/fixed-step integration regression, and 113-step native serial/parallel trajectory remain unchanged. They are distinct partial tests. No native output was relabelled as an independent HTML golden value, and no full HTML trajectory fixture was fabricated.
- No silk.html, SILK_REF.md, camera, body pose, stocking/skirt solver, HLSL/CSO, texture, or white diagnostic background changes were made. tests/compile.log and tests/debug.log were not modified.

### Verification boundary

- These source and test changes are integrated but have **not** been compiled or executed on the target platform. This environment has Linux GCC but no x86_64-w64-mingw32-gcc, Windows SDK windows.h, or D3D11 runtime. Therefore no claim is made that the Win32 test executable compiles/passes, that D3D11 Debug Layer can be loaded, or that the InfoQueue audit returns PASS.
- The current manual build/runtime logs predate this integration and remain untouched. The previous 3,265,538 assertions, 113-step serial/parallel result, 19 shader-entrypoint builds, package/PE audits and 185-frame runtime trace are still valid only for their recorded earlier scope; they do not cover this new Win32 replay or Debug Layer audit.
- Stage 5 full HTML golden values/tolerances remain open. Existing body-swing recurrence and mixed-clock tests are not full stocking/contact/skirt per-step HTML state equivalence. A separate independently generated HTML reference dataset is required.
- No screenshots are required for these API/state/numerical tests. Visual material/pixel acceptance remains a separate Stage 3A requirement under §10.1.


## 48. 2026-12-21 Remove mandatory SDKLayers dependency from Debug startup

### Root cause evidence
- Previous tests/debug.log records a separate Win32 input integration executable completing 17/17 checks and exiting successfully. The subsequent application process builds the CPU scene, then fails at D3D11CreateDevice(Feature Level 11_1) with HRESULT 0x887A002D (DXGI_ERROR_SDK_COMPONENT_MISSING), followed by a log message identifying the unavailable D3D11 Debug Layer runtime. The application records zero rendered frames.
- Previous src/renderer.c added D3D11_CREATE_DEVICE_DEBUG only under SILK_DEBUG and then queried IID_ID3D11InfoQueue. src/renderer.h conditionally included d3d11sdklayers.h and owned an ID3D11InfoQueue pointer. Thus the failure followed directly from the optional Debug Layer flag, not from tests/win32_input_test.c or the regression suite.
- Microsoft Learn D3D11_CREATE_DEVICE_FLAG states that D3D11_CREATE_DEVICE_DEBUG creates a device supporting the debug layer and requires D3D11*SDKLayers.dll; without it, device creation fails. D3D11CreateDevice documents DXGI_ERROR_SDK_COMPONENT_MISSING when the debug-layer version is missing or incorrect. Microsoft Software Layers documentation states that Core Layer exists by default and Debug Layer supplies additional parameter/consistency validation. URLs:
  - https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ne-d3d11-d3d11_create_device_flag
  - https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-d3d11createdevice
  - https://learn.microsoft.com/en-us/windows/win32/direct3d11/overviews-direct3d-11-devices-layers

### Source changes
- src/renderer.c removes the SILK_DEBUG D3D11_CREATE_DEVICE_DEBUG flag, SDKLayers-specific HRESULT hint, ID3D11InfoQueue QueryInterface, message-queue audit helper, and teardown reference release. Device creation retains D3D11_CREATE_DEVICE_BGRA_SUPPORT and the explicit Feature Level 11_1 requirement.
- src/renderer.h removes the d3d11sdklayers.h conditional include and debug_info_queue member. silk_renderer_destroy changes from int to void.
- src/main.c calls silk_renderer_destroy as cleanup only; it no longer promotes an optional Debug Layer audit failure to exit code 6.
- Renderer destruction still clears context state, releases renderer-owned resources, then releases context and device in the existing order. The existing Debug GPU timestamp/disjoint profiler remains enabled because it uses core D3D11 query interfaces and does not require SDKLayers.
- All declaration/call sites for silk_renderer_destroy were inspected in src/renderer.c, src/renderer.h and src/main.c. The only callers are the partial-initialization failure path and WinMain shutdown; neither needs an audit result after this change.
- UINT_MAX overflow checks remain in renderer.c, so limits.h remains required. The existing device/threading/format capability checks, renderer resources, shader paths, camera/picker/solver/input state and Release device flags were not changed.

### Test policy
- scripts/build.sh debug still runs the complete make test target before package/PE verification. A code comment explains why a prior PASS does not retire regression coverage.
- tests/math_test.c keeps all active registrations and adds a note that tests should be retired only when their behavior is removed or replacement coverage is added.
- No current registered test was found to be obsolete: math_test fixtures protect extant camera, wheel anchor, pan, pointer lifecycle, picker, drag, body pose, geometry, collision, skirt and serial/parallel behavior; jobs_test, wool_test and Win32 input replay protect their still-used subsystems. Therefore no test was commented out. Release continues not to build/run the standalone regression executables, per WORK_PROMPT.
- D3DCOMPILER_47.dll remains a separate build-time shader_checker dependency. It is not the SDKLayers runtime that caused the application device-creation failure.

### Documentation
- WORK_PROMPT.txt now states that ordinary Debug uses Direct3D core runtime and may not require D3D11_CREATE_DEVICE_DEBUG, SDKLayers or ID3D11InfoQueue. An extra Debug Layer may only be an explicitly selected external diagnostic.
- IMPLEMENT_PLAN.md Stage 3A／5 gates now require core runtime plus project diagnostics; SDKLayers/InfoQueue is optional, not a general build/startup condition.
- IMPLEMENT_DETAIL.md §10.2 records Win32 replay coverage, the core-vs-debug-layer boundary, the distinct shader_checker D3DCompiler dependency and the persistent regression policy. It explicitly says project diagnostics do not equal Debug Layer API/resource validation.
- WORK_STATUS.md and LAST_WORK_REPORT.md have been refreshed with the root cause, corrected actual manual-log counts, source changes, test policy and verification boundary.

### Recursive impact review
- No behavior change was made to camera yaw/pitch, wheel zoom/anchor, pan, pointer capture, picker, stocking patch/release settling, body pose, geometry, stocking/skirt solvers, contact order, renderer draw sequence, material/shadow passes, HLSL/CSO, textures, package contents or white diagnostic background.
- The previous Debug Layer path had no dependency on Win32 integration test state. The Win32 harness stays isolated in its separate executable and had already passed all 17 recorded checks.
- No native-d3d11-foundation code was copied. The fix follows the current branch source and official API contract.

### Verification boundary
- The latest available manual tests/compile.log (blob f15b111e37e9a63dc20f34a68e11b4c883758e9b) records 3,272,315 math/profile/geometry/skirt assertions, a 113-fixed-step serial/parallel stocking-to-skirt trajectory match, jobs and wool PASS, Win32 input replay 17/17 PASS, 19 SM5.0 entrypoints for Debug and Release, and package/PE import audits. The application did not import D3DCompiler or MSYS2/MinGW runtime DLLs. This log predates the source fix and is not evidence for the modified files.
- The latest available manual tests/debug.log (blob 2fc3f4adb6b2ff8e8d1a28d5325e957ac4ee3d80) records the 17/17 test session followed by the application's missing-SDKLayers failure and zero frames. It too predates the fix and remains unmodified.
- The current environment has no MSYS2 UCRT64／MinGW-w64 Windows compiler, Windows SDK headers or D3D11 runtime. No target Debug/Release build, math/jobs/wool/Win32 test executable or post-fix D3D11 runtime smoke was executed. The source is integrated, but target-platform verification remains pending.
- Stage 5 still lacks an independent HTML fixed-step golden dataset and per-field tolerances. Existing no-pinch recurrence and native serial/parallel tests are limited-scope regressions, not the full HTML oracle.


## 49. 2026-12-21 Reconcile current source status with the latest pushed build/runtime logs

### Evidence reconciliation

- 重新讀取 branch `native-d3d11-dev` 的人工 `tests/compile.log` blob `719fb9f278359bffe9006a879761d7eaa61cffe0` 與 `tests/debug.log` blob `293005da7893718b6d3e8a5f89fb5bc36c4f1bcd`。兩者已比 §48 所列舊 blobs 更新；舊版「Debug device creation 因 SDKLayers 缺失而失敗、frames=0」不能再作 current status。
- 最新 compile log：Debug math/profile/geometry/skirt 3,272,315 assertions PASS；113 fixed-step native serial/parallel stocking-to-skirt trajectory matched；jobs、wool、Win32 input replay 17/17 PASS；Debug／Release 各 19 個 SM5.0 entrypoints、package／PE import audit PASS。Release 沒有獨立 regression executable，符合 WORK_PROMPT。
- 最新 debug log：D3D11 Feature Level 11_1 device ready；material／shadow resources initialized；ordinary／rise patch、release settling、re-grab 等 runtime interactions 有記錄；176 frames、正常 shutdown、13 CPU metrics、2 GPU metrics、4 dropped GPU queries、0 query errors。GPU scene draw 27.8526 ms（n=172）及 yarn shadow 0.7736 ms（n=77）是 partial scopes，不是 complete frame time／FPS。
- 使用者回報最新 Debug／Release 顯示均正常；此項依使用者回報記錄，與 repository 中 Debug runtime log、Release build/package log 分開標示。Logs 未被修改。

### Source audit and stale TODO correction

- `src/renderer_pick.c::silk_renderer_pick_surface` 讀取 live leg-skin／stocking arrays；skirt simulation initialized 時讀取 simulation-owned current outer／hem meshes。Picker world ray 會依傳入的 shared `SilkBodyTransform` inverse-transform；Win32 caller 傳入 app 的同一 body transform，renderer 亦以該 transform compose MVP。
- Yoke／abdomen／pelvic saddle／briefs／waistband 目前是 body-local static geometry；HTML pose transaction 不對這些 mesh 另作 per-frame deformation，它們隨共同 body transform 移動。故舊 WORK_STATUS 所列「body／briefs／saddle dynamic picker synchronization」不是缺少的獨立動態更新工作。
- `src/skirt.c` 的 simulation-owned edge profile 由 dirty flush 產生；`src/renderer.c` 使用同一 RGBA bytes 建立／更新 192×1 texture；HOSIERY／skin／briefs shaders 已有 consumers。它不是每腿 yarn-shadow depth／coverage maps。故舊 WORK_STATUS 所列「GPU edge-shadow texture consumer」已過期。
- Hosiery far-to-near draw order、兩個 cull passes、alpha blending／depth-write state、per-leg intact-yarn shadow caster／receiver 均已 source-integrated。現存待辦是 pixel/reference／calibration acceptance，不是缺少 draw/shader path。
- Picker 仍為 CPU triangle scan，但沒有 profile 證據顯示它是 bottleneck。依 correctness-first gate，不在 Stage 5 HTML oracle 之前新增 BVH/refit；先保留 CPU path。
- 交叉核對了 `silk.html` 的 skirt `drape.step/flush`、`physics(dt)` 與 main animation order，以及 current C source／tests。未使用 `native-d3d11-foundation` 原始碼。

### Implementation decision

- 本輪沒有 C／HLSL implementation delta。最新 source/log 已表明原先懷疑的 edge-texture consumer 與 picker synchronization paths 已實作；再新增相同功能會造成重複 owner／重複 work。
- Stage 5 full HTML fixed-step golden dataset 仍不存在。現有 no-pinch swing checkpoint、mixed display/fixed-step clock fixture 與 native serial／parallel trajectory 各自是局部 coverage；不得將 native self-comparison 或局部 recurrence 當成 complete HTML oracle。
- 下一個 correctness-first source task 應是建立 deterministic independent HTML reference capture，逐 fixed substep 保存 stocking nodes／velocity、collision 與 chart-copy state、contact field、skirt pos／prev 等資料及 tolerances，再接入 native regression。該資料本輪未生成，沒有虛構 golden values。

### Recursive impact review and verification boundary

- 本輪只同步 `WORK_STATUS.md`、`LAST_WORK_REPORT.md`、`IMPLEMENT_PLAN.md` 與本工作紀錄；沒有修改 C／HLSL／CSO、ABI、ownership、fixed-step ordering、camera/picker execution、renderer resource lifetime、tests、Makefile、build scripts 或人工 logs。
- 文件更正依 current source owners 與 HTML dataflow 逐項核對：dynamic mesh owners、shared body transform、skirt dirty flush、edge-profile upload／shader consumers、transparent passes、yarn-shadow targets。
- 本輪沒有在當前環境重跑 Windows／UCRT64 build、regression executables 或 D3D11 runtime；所有 build/runtime numbers 均取自本次實際讀取的 repository log blobs。Stage 5 full oracle、per-material pixel/reference、physical 120D calibration、true OS Alt+Tab／hardware mouse、clean-machine deployment、Release complete frame pacing 仍未驗收。
## 50. 2026-12-21 HTML test profiler: actual fixed-step and phase timing

### Source and documentation changes

- `tests/html_test/silk_M.html` was updated in the test-only profiler and in the existing `animate(ms)` function's diagnostic timing hooks. The original `silk.html`, production C source, HLSL, shaders, native ABI, and runtime build files were not changed.
- The capture window is now 15 seconds. Each RAF callback records callback CPU duration and actual frame interval. The page records the clamped display dt, accumulator remainder, and exact number of iterations through the existing 1/90 s fixed-step loop; the previous `estimatedSubsteps` value derived from RAF delta was removed.
- Timed phases follow the current HTML execution boundaries: camera update, `tickReflex`, per-step `dressHull.clear`, `physics(step)`, `drape.step`, aggregate fixed-step transaction, `drape.flush`, body transform, stocking derived data, UI/uniform updates, `yarnShadows`, and CPU-side `renderer.render` submission.
- WebGL instrumentation now counts indexed/non-indexed/range/instanced draw calls, estimates triangle primitives for TRIANGLES/TRIANGLE_STRIP/TRIANGLE_FAN, measures `bufferSubData` and typed-array `bufferData` upload calls/bytes, and reports numeric `bufferData` allocation bytes separately. It does not claim GPU timing or count multi-draw extensions.
- `docs/IMPLEMENT_DETAIL.md` §10.3 records metric semantics and limitations; `WORK_STATUS.md` records the initial profile limitations and current verification boundary.

### Existing HTML profile interpretation

- The two existing JSON files were read directly from the branch. They contain only 5 and 6 sampled RAF callbacks. Their mean callback times are about 421.940 ms and 241.433 ms; reported average callback rates are about 0.9 and 1.0 Hz. These samples show severe long callbacks in those captures but are too few, with very long RAF gaps, to establish a steady-state FPS or stable phase attribution.
- Both reports' `estimatedSubsteps` were computed from clamped RAF interval, not read from the actual accumulator loop. That field therefore does not represent observed fixed-step count. The old draw counter also omitted instanced and some triangle primitive modes; bufferSubData call count omitted upload bytes and bufferData updates.
- The existing native Debug log's local QPC and GPU timestamp scopes remain useful evidence under their logged scope only; they are not complete frame duration and cannot be directly added or compared with HTML callback time.

### Recursive impact review

- The timer hooks are conditional on an active profiler recording. The simulation equations, fixed dt, accumulator update, loop iteration/order, contact clear → `physics` → `drape.step` dependency, flush placement, input mapping, camera updates, render order, and state ownership are unchanged.
- `profileFrame.fixedSteps` increments once per actual loop iteration. `fixedStepTransaction` is recorded only for frames that execute at least one substep. Per-stage timings are nested inside callback/transaction scopes and include the timing instrumentation cost; they must not be summed as independent totals.
- The RAF wrapper still forwards the original callback and timestamp. WebGL method wrappers forward original arguments and receiver with `original.apply(this, arguments)`; they only update counters while recording. No forced flush, query readback, GPU synchronization, shader edit, or native resource update was introduced.
- This profiler modifies only the test page `silk_M.html`, not `silk.html`; it leaves prior JSON files and user manual build/runtime logs untouched. No `native-d3d11-foundation` code was used.

### Verification boundary and next gate

- The modified `animate` function and profiler script both passed JavaScript syntax parsing through the available V8 runtime. The source patch also checked that each expected replacement anchor was unique.
- An isolated mocked RAF/DOM run exercised recording, frame capture, report export and summary aggregation (2 frames, 3 fixed steps). Mock WebGL methods verified draw-call/triangle estimates and upload/allocation byte counters (4 draw calls, 20 estimated triangle primitives, 20 upload bytes, 2,048 allocation bytes). These are probe-logic tests only, not browser/WebGL hardware verification.
- The browser page was not executed here, so no new profiler JSON, browser timing, visual check, or WebGL result is claimed. The existing two JSONs predate this profiler change.
- No Windows/UCRT64 build, native regression executable, D3D11 runtime, or manual compile/debug log was run or altered. Native source/test status remains exactly the evidence in the existing `tests/compile.log` and `tests/debug.log`.
- The new profiler provides phase attribution, not Stage 5 golden state. The independent HTML fixed-step oracle remains open; it must separately record deterministic initial conditions/input/wind and per-substep stocking, collision/copy/seam, contact-field, and skirt state before any authoritative solver optimization is accepted.



## 51. 2026-12-21 HTML profiler: GPU time、input latency 與 Raycaster attribution

### Source and documentation changes

- HTML test-page source commit：`dbc53f37dae945ef850bb04734ed337f923ceec1`；只修改 `tests/html_test/silk_M.html`。原始 `silk.html`、native C／HLSL、CSO、ABI、Makefile 與 build scripts 均未修改。
- 在現有 15 秒 profiler 加入 feature-detected `EXT_disjoint_timer_query_webgl2`。以非同步 `TIME_ELAPSED_EXT` 分別包住 `yarnShadows()` 與主場景 `renderer.render()`；後續 RAF 僅 poll `QUERY_RESULT_AVAILABLE)，disjoint samples 作廢，capture 結束不等待 pending queries。沒有使用 `gl.finish`、Flush 或同步 readback。
- WebGL `draw*` 與 `bufferData／bufferSubData` wrappers 額外累計各自 API entrypoint 的 CPU elapsed time；保留原 draw／upload counts、triangle estimate 與 bytes。
- Window capture listener 記錄 pointer／wheel dispatch 到 microtask 的時間，以及事件到下一個 rendered RAF callback 返回的時間。另包裝 `THREE.Raycaster.intersectObjects()`，保存候選物件數、hit 數、CPU duration，並以同期 input event type 作關聯。原始 input／raycast samples 有筆數上限並提供 overflow counters。
- `docs/IMPLEMENT_DETAIL.md` §10.3、`docs/WORK_STATUS.md` 與本輪報告同步更新；current state 仍明確保留 Stage 5 oracle pending。
- 文件 commits：IMPLEMENT_DETAIL `ee8eaf9af5d574701a288a5cf2e9b52af615987e`；WORK_STATUS `7ae24a7fec026e63d05156fa88a57d24d5d7dee8`。

### Latest JSON interpretation

- 已讀取 `tests/html_test/silk_M_perf_1797842321351.json`（blob `02fd23155c92ca9ad769bbc39b253a1cbea1e3db`）。這是 profiler 擴充前的 capture；Chrome 159、DPR 1、1920×911、15 秒、16 rendered callbacks、effective RAF 0.99 Hz；frame interval mean 1,012.2 ms／p95 1,333.4 ms；callback CPU mean 254.863 ms／p95=max 834.5 ms。
- 79 個實際 fixed steps；callback 平均執行 4.938 步、最多 5 步。由於 display dt clamp 55 ms，這次約一秒一次的 callback 沒有讓 simulation clock 追上真實經過時間。
- 最大已量測 CPU scope 是 renderer submission mean 154.762 ms；`drape.step` 27.2 ms、`drape.flush` 26.1 ms、`tickReflex` 21.081 ms、`physics` 15.937 ms。最慢 frame 的 callback 834.5 ms，其中 renderer submission 720.3 ms。
- 234 次 buffer upload、總計 43,785,416 bytes；draw calls/frame mean 20.56，estimated triangle primitives/frame mean 551,046.5。
- 舊 JSON 不含 GPU timer query、input event timing 或 Raycaster sample，故只能指出 renderer CPU submission 是最大已觀測 scope，不能將其解讀為 GPU time，也不能將 5–10 秒操作延遲歸因到 picker 或單一 solver stage。

### Recursive impact review

- 新增觀測只在 profiler recording 時啟用。WebGL wrappers 仍呼叫原 method，保留原 receiver／arguments／return value；Raycaster wrapper亦轉呼叫原 `intersectObjects` 並回傳同一結果。
- 新增 GPU queries 僅包住既有 `yarnShadows()`／`renderer.render()` command spans，使用非同步 availability poll；沒有插入同步 wait、readback、Flush 或任何 compute／shader pass。
- Input listener只讀取事件型別、pointer type/button 與時間，不修改 event、不呼叫 `preventDefault`，也不改動既有 canvas handlers、capture owner、camera／drag state。
- `animate()` 的物理方程、display dt clamp、1/90 accumulator、contact clear → physics/deposit → skirt step → flush 次序、pose、derived data、camera、material、shadow invalidation 與 render order均未改；唯一應用主迴圈修改是錄製時在既有 yarn-shadow／scene-render calls 外開始及結束 GPU timer query。
- 未執行 HLSL／D3D11 shader optimization，未使用 `native-d3d11-foundation` source；Stage 5 golden oracle 尚未存在，不開始 CPU solver rewrite、BVH 或 GPU solver migration。

### Verification boundary and next gate

- 新版 HTML 重新從 branch 讀回；7 個 inline script 均經目前 V8 isolate 的 syntax parse，所有 source replacement anchors 都唯一命中。
- **未在 Chrome／WebGL GPU 實機執行新版 profiler**；尚無 extension-support、GPU timing、input latency、Raycaster latency 或新版 report 的實測結果。也未執行原生 Windows／UCRT64 build、regression 或 D3D11 runtime；人工 `tests/compile.log`／`tests/debug.log` 未修改。
- 下一步先以相同 1920×911／DPR／camera／light 條件重跑 15 秒測試，確保實際操作包含 hosiery drag 與裙子相關碰撞刺激；檢查 GPU timer extension 是否支援、GPU query pending/disjoint、pointer event-to-render latency 與 Raycaster duration，再決定可重現瓶頸。
- 另外的 correctness gate 仍是 deterministic HTML fixed-step reference capture：保存固定 initial state、display/fixed clock、input／wind trajectory，以及每步 stocking、collision/stitch-copy、contact field、skirt state 與 tolerances。Performance profiler report 不能代替這份 golden dataset。


## 52. 2026-12-21 HTML picker hit-region attribution

- Follow-up source commit：`227e7ab942daabf1bfdd52eb6ecaaf925f741c14`，仍只修改 `tests/html_test/silk_M.html`。
- 在測試頁原始 `hitCloth()` nearest-hit 分支標記 miss、skirt、hem-facing、waistband、upper-body、yoke、pelvic-saddle、briefs、hosiery、hosiery mask／height rejection；hosiery 另記 side。Profiler 將標籤附加至同一同步 `Raycaster.intersectObjects()` sample。zoom-anchor 等其他 Raycaster call 不帶此 tag。
- 此標記能使使用者拖裙／絲襪時，將 pointerdown raycast 的候選／hit／CPU duration 與 nearest surface 分類對照；它不是 drag 成功、solver 被啟動或 native 功能範圍的證明。Native skirt grabbing 仍是明確排除項目。
- 遞迴檢查：標記只讀 nearest hit 與既有 `leg.side`，不改變 blocker、hem attachment、mask cutoff、return value、barycentric mapping、patch builder、drag target、event owner 或 solver state；無 profiler 時 optional call 為 no-op。
- 新版 7 個 inline scripts 再次通過 V8 syntax parsing。仍未在 Chrome／GPU 實機執行，沒有新 report JSON；不得宣稱 hit-region probe 已實測。


## 53. 2026-12-21 HTML input event timestamp age

- Source commit：`db9f7b2d40a2505f2279ecbf44923f8b17936ce7`；新增 `eventTimestampAgeMs`，以 handler entry 的 `performance.now()` 減 `Event.timeStamp`，供比較事件時間戳與實際 handler 開始處理時的差距。
- Summary 依 pointer／wheel event type 統計此值，並保留既有 dispatch-to-microtask 與 event-to-next-rendered-callback 指標。三者分別觀察事件 timestamp age、同步 handler dispatch cost、以及下一次 rendered callback return latency。
- 此欄位只是 DOM event timestamp age estimate，不可宣稱是 physical device timestamp、OS input queue latency 或 monitor scan-out latency；需要與 Chrome trace／OS input telemetry 分別核對。
- 只讀取 `event.timeStamp`，未修改事件、取消預設行為或變更 input routing；不影響 solver、camera、picking 或 render。
- 新版 7 個 inline scripts 均通過 V8 syntax parsing；仍未在目標 Chrome／GPU 實機執行。

## 54. 2026-12-21 HTML performance capture review and renderer draw attribution

### Latest 15-second capture

- Reviewed `tests/html_test/silk_M_perf_1797843761506.json`, blob `f6c22b7a47dc5dc4344f6d4d3e7d00b6f79cd3a3`. Metadata: capture `2026-12-21T09:02:25.505Z` UTC (Taipei 17:02:25.505), Chrome 159／Windows 10, 1920×911, DPR 1, 15 seconds.
- 15 rendered callbacks; mean frame interval 1,107.136 ms, p95 1,350.1 ms; effective RAF 0.90 Hz. Main-thread callback CPU mean 342.567 ms, p95／max 583.6 ms. Actual fixed-step count 74 (mean 4.933／rendered callback, maximum 5). Display dt remains clamped to 55 ms; this capture therefore cannot maintain wall-clock simulation time at the observed callback cadence.
- Mean CPU stages: `rendererSubmit` 228.833 ms; `skirtStep` 29.553 ms; `skirtFlush` 30.693 ms; `reflexPose` 25.380 ms; `physics` 15.513 ms; `stockingDerivedData` 8.538 ms (8 samples); `yarnShadowUpdate` 7.440 ms. `fixedStepTransaction` 45.180 ms is an aggregate containing the inner solver stages; do not add it to those children. Renderer submission is about 66.8% of mean callback CPU duration.
- 22.47 estimated draw calls per rendered callback; 556,160.5 estimated triangle primitives. The report counts 232 buffer upload calls／42,795,392 bytes. Wrapped GL draw API CPU time averaged 10.307 ms per frame but reached 149.6 ms; wrapped buffer API CPU time averaged 0.980 ms, p95／max 4.5 ms. Frame 2 had 583.6 ms callback CPU／472.4 ms renderer submission／58 uploads; frame 13 had 260.4／155.3 ms and 149.6 ms cumulative wrapped draw-method time.
- 130 input events: 61 pointermove, 24 pointerdown, 23 pointerup and 22 lostpointercapture. `eventTimestampAgeMs` mean 442.05 ms／p95 950.7／max 1,093.9; dispatch-to-microtask mean 0.060 ms／max 0.5; event-to-next-rendered-callback return mean 426.58 ms／p95 645.2／max 804.5. These are DOM timestamp / callback timing estimates, not OS hardware-to-display latency.
- 20 Raycaster calls; mean 29.65 ms／p95 52.7／max 56.3. Hit-region labels: hosiery 9, skirt 7, miss 3, hosiery mask rejection 1. This supports continuing to prioritize renderer profiling over BVH as the first candidate. The old report labelled every raycast input type `other`, so its input-event correlation was incomplete.
- `EXT_disjoint_timer_query_webgl2` was unavailable. No GPU elapsed-time data was produced. The report shows severe CPU-side pacing loss but cannot separate GPU execution, driver synchronization/backpressure, command submission or other renderer costs. The user-reported 5–10 second feel is not directly reproduced by this JSON: event-to-next-rendered-callback return max is about 805 ms and frame interval max about 1.35 s. Do not equate these measures with physical display latency.

### Probe change

- Commit `15b74ca6c58ae610d1a0c7a2ca6e3240e9e43eaf`; only `tests/html_test/silk_M.html` changed. Read-back confirmed the committed blob `4ebfe34b348a24b43b506a6a7f2eb2c3b719fbd6`.
- During the 15-second recording, wrap the renderer's `renderBufferDirect()` and record each call's CPU duration, renderer pass (`yarnShadow`／`sceneRender`), object/material identity and material flags, geometry position/index counts and group range. Report by-pass distributions and slowest calls; bounded to 4096 samples.
- Each wrapped WebGL draw／buffer method now records per-call duration, API name, category, frame and elapsed time, bounded to 8192 samples; summary reports per-method distributions and slow calls. These per-call API timings are nested inside renderer draws and renderer scopes, not additive independent stages.
- Correct the Raycaster sample's input attribution at its actual source: `capturePointer(e)` calls `hitCloth(e.type)`; the nearest-hit tag now attaches that event type to the matching Raycaster sample. Other Raycaster calls retain `other`.
- CPU pass markers distinguish yarn-shadow renderer submissions from main-scene renderer submissions even if the GPU timer extension is unsupported. The wrapper calls the original renderer／WebGL methods with the same receiver and arguments, returns the original result, and does not suppress thrown exceptions.

### Recursive impact review

- Only the test copy `tests/html_test/silk_M.html`, not authoritative `silk.html`, native C／HLSL／CSO, ABI, build scripts or native test logs, was changed. No foundation-branch source was copied.
- The `hitCloth(inputType)` change adds a diagnostic argument only; it does not alter ray construction, nearest-hit ordering, blocker／hem／mask rules, surface return value, pointer capture, patch creation, drag target or solver state.
- `profile.setRendererPass()` markers only set profiler state around the existing `yarnShadows()` and `renderer.render()` calls. They do not reorder passes or modify material／geometry state. Renderer and GL wrappers run only during recording and preserve original method dispatch. Added per-call timing and sample objects create measurement overhead, so comparisons must use the same probe version and test conditions.
- The full profiler block, changed `hitCloth()` and changed `animate()` function bodies passed V8 syntax parsing; all 19 replacement anchors were unique. The original combined application script was not claimed as independently parsed by `new Function` (the repository's large inline bundle contains legacy embedded markup); this check is limited to the changed functions and profiler script.
- **No Chrome／WebGL runtime test of this new profiler has been run in this environment.** No new JSON exists yet. No Windows/UCRT64 build or D3D11 runtime was rerun. The existing `tests/compile.log` and `tests/debug.log` remain unchanged baseline evidence only.

### Next gate

Re-run the 15-second test using this updated `silk_M.html` under the same viewport／DPR／camera／lighting／browser／GPU conditions and the same skirt／hosiery drag plus left/right orbit activity. Inspect `summary.renderBufferDirect`, raw `renderCalls[]`, `summary.glApiCpuMs`, raw `glApiCalls[]`, and the now pointer-tagged `raycasts[]`. Only then decide whether the long tail sits in a mesh/material draw, a GL entrypoint, or renderer work outside those calls. Keep Stage 5's deterministic per-substep HTML golden dataset as the correctness gate; do not change the authoritative CPU solver from this performance report alone.

## 55. 2026-12-21 HTML profiler frame interaction correlation

- Follow-up test-page commit：`b15647a8e82dbc03fd16fec317714ccd2ace2a48`；只修改 `tests/html_test/silk_M.html`，final test-page blob `c512e62d90f3be420afabeed61ad392d87f23815`。
- 每個 recorded RAF frame 增加 read-only `frame.interaction` snapshot：`stockingHeld`、`stockingSettling`、`skirtActive`、`skirtPinched`、`skirtPinned`、`cameraOrbit`、`pointerCaptured`、`keyboard`。
- `renderCalls[]`、`glApiCalls[]` 都保留 frame index，故下一次報表可以用 frame index 對回實際 interaction state，再將慢 draw／GL API 呼叫區分為 hosiery held、skirt active／pinched、camera orbit 或其他時段。這比只按 pointerdown／move event 時間戳推測操作狀態更直接。
- 遞迴影響檢查：只讀取既有 `grab`、`drape`、`dressPinned`、`orbit`、`activePointer`、`keyboard` state；未寫入這些 state，也未改變 camera、pointer capture、cloth／skirt solver、renderer 或 material path。Snapshot 只在 profiler recording 且 RAF callback 有 `profileFrame` 時建立。
- Profiler script 與修改後 `animate()` function body 通過 V8 syntax parsing；尚未在 Chrome／WebGL 實機執行，沒有此版本 JSON，也未執行 native build/runtime。需待相同 15 秒互動測試驗證欄位和 per-draw correlation。


## 56. 2026-12-21 Extend HTML performance capture to 30 seconds

### Latest capture review

- Reviewed [tests/html_test/silk_M_perf_1797844796969.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797844796969.json), blob `4324b1f45dc2607392ad690854ac0ea7b2a9431e`. It is a 15-second capture at 1920×911／DPR 1 with 14 rendered callbacks and 0.84 effective RAF Hz.
- Callback CPU mean was 308.586 ms (p95/max 624.5 ms); outer `rendererSubmit` mean was 179.007 ms. All 14 display-dt samples were clamped to 55 ms; the capture accumulated 69 actual fixed steps.
- The 317 `renderBufferDirect` samples included a 241.2 ms scene-render call for a 21,349-vertex／124,416-index mesh. Object and material names were null, so the exact scene object cannot yet be identified from this report.
- Wrapped `drawElements` reached 161.9 ms; `bufferSubData` reached 160.3 ms. These are nested CPU-side WebGL call durations, not GPU execution timings and not additive to the outer renderer scope.
- The 40 Raycaster samples are now all attributed to `pointerdown`; mean duration was 25.075 ms and maximum 101.4 ms. This does not presently justify prioritizing the picker over the renderer path.
- The GPU timer extension was available, but both GPU sample sets were empty and 28 queries remained pending at the end, with zero disjoint/error counts. This leaves GPU execution／driver backpressure attribution unresolved.

### Probe change

- Commit `19c83a5b69ab73d559b88e6aee2fd9517855d8f9`; only `tests/html_test/silk_M.html` changed. Capture duration and UI label are now 30 seconds; the reusable asynchronous GPU query pool is increased from 32 to 64 slots to reduce pool exhaustion during the longer capture.
- Commit `c06a5c9bee7d40eb061973c76f76181300ade556`; `docs/IMPLEMENT_DETAIL.md` §10.3 now documents the 30-second duration and 64-slot query pool.
- Query handling remains non-blocking: poll only checks availability, does not call `gl.finish`／Flush, and does not wait for pending results. Queries still pending at capture end are reported and released; a larger pool does not guarantee that GPU timing samples will become available.

### Recursive impact review

- The only source edit is in the test-only profiler block of `tests/html_test/silk_M.html`: duration constant, button label and query-pool capacity. The HTML application's scene, geometry, materials, pointer handlers, `physics()`, `drape.step()`, `animate()` update order and rendering logic are unchanged.
- The 64-slot query pool is allocated only when recording starts and is released by the existing profiler finish path. Its extra query objects affect diagnostic capture overhead, not normal page operation; comparisons must continue to use the same profiler version and conditions.
- `docs/IMPLEMENT_DETAIL.md` changes only §10.3 to reflect the implemented recording controls. No authoritative `silk.html`, native C／HLSL／CSO, ABI, build scripts, Makefile, native regression source or manually maintained `tests/compile.log`／`tests/debug.log` was modified. No `native-d3d11-foundation` source was used.

### Verification boundary and next gate

- GitHub read-back and source-anchor checks are used to verify the edits. This environment did not run Chrome／WebGL, so the 30-second capture, GPU query availability and actual browser runtime remain unverified until a new JSON is produced.
- The existing manual compile/debug logs remain the latest native test evidence; no Windows/UCRT64 build, native regression or D3D11 runtime was rerun in this work.
- Next, inspect a new 30-second JSON under the same viewport／DPR／camera／lighting／browser／GPU conditions and comparable interaction sequence. Then continue Stage 5 by designing an independent deterministic HTML fixed-substep golden capture. Do not modify the authoritative native solver or perform HLSL optimization until the Stage 5 correctness dataset／tolerances and the relevant shader documentation gate are satisfied.


## 57. 2026-12-21 Deterministic HTML fixed-step reference capture

### Source review and performance JSON

- Per WORK_PROMPT, first read the previous LAST_WORK_REPORT, WORK_STATUS, tests/debug.log and tests/compile.log. Also reviewed IMPLEMENT_PLAN.md, IMPLEMENT_DETAIL.md §0.4／§4–5／§8.2／§10.3, SILK_REF.md relevant stocking／physics／skirt／frame-loop sections, and the actual test-page and authoritative source anchors.
- Reviewed tests/html_test/silk_M_perf_1797848605577.json, blob 10d5c2e2c5ba94fe43b79aa4df3580a526843edc. It records 31 rendered callbacks in 30 seconds (0.97 effective RAF Hz), mean callback CPU 229.574 ms, mean rendererSubmit 133.49 ms, mean skirtStep 28.126 ms, skirtFlush 29.429 ms, physics 20.165 ms. renderBufferDirect has 688 samples, mean 5.602 ms and max 448.7 ms; drawElements max 152.8 ms and bufferSubData max 164 ms. These are nested CPU-side submission measurements, not GPU timings.
- There are 36 Raycaster samples (mean 20.047 ms／max 46.9 ms). GPU timer returned only one sceneRender sample (697.641 ms) and ended with 60 pending. This is insufficient to identify a steady-state GPU／shader／mesh／driver bottleneck; do not start renderer or HLSL optimization from this report. This unscripted perf JSON is not a correctness oracle.

### Test-page implementation

- Commit c90009d5de47df806372e0c1f40e13b1ac246e26 updates only tests/html_test/silk_M.html (blob 6185ed509911490ab73db6a3c58a184f4e6012cb). Adds two explicit capture scenarios: ordinary leg patch and rise stitch patch. Selection uses a fixed camera-angle／NDC scan and existing hitCloth; setup and drag invoke existing beginGrab／targetFromVector／release. No second implementation of physics or drape solver was introduced.
- Test setup resets tear/contact/pose state and selects wardrobe index 0, 120D hosiery, elastic 65, wind enabled at strength 1. During capture the reduced-motion simulation variation is overridden to avoid OS preference changing the trajectory; the original preference remains in metadata.
- For each frame the harness supplies a timestamp exactly 1/90 s after the previous one and asserts exactly one fixed substep completed. There are 150 frames: indices 0–44 execute deterministic world-space drag; index 45 calls release(); indices 46–149 settle. The source animate update ordering is preserved. Normal RAF simulation callbacks are held while the manually timestamped capture frame runs, then the ordinary RAF chain resumes.
- Initial data includes patch topology／neighbors／stitch copies, leg rest／pose／collider data, dress-hull radii／hanging／contact, drape rest／calm pose／constraints／render mappings, and skirt／hem／edge-shadow state. Per step data includes stocking node displacement／velocity／position／normal／stretch and copies, leg pose／collider centers, reflex／swing／body matrix, sparse dress-hull contact, drape position／previous／air state, skirt and hem render positions／normals, and edge-shadow pixels.
- Typed arrays are encoded as little-endian base64; browser CompressionStream creates gzip JSON, with a plain JSON fallback. Metadata includes authoritative silk.html source blob SHA 3d303ec2fd11c47990f9ad715b72a2d09ec246ec and pre-edit test-page base blob SHA 91363c6c2957b619b0108d932c26f5b54032c66e.
- The harness output intentionally retains comparisonReady=false and tolerances=null. It is capture-only: it does not dispatch DOM PointerEvents, does not validate OS／Win32 input routing and is not an accepted golden baseline.

### Documentation and recursive impact

- Commit b289115b838281475b874669d04ab63cccd82f98 updates IMPLEMENT_DETAIL.md §10.3 (blob a50669e0a50f338ef33691314d21279742f52cd6) to document the exporter and its non-acceptance conditions.
- Commit 6ef9b46240b9c33a6e6913ade5dd6511c6ca93cb updates WORK_STATUS.md (blob 9b73596835a20a294e60a9771242fe1cc1f81951) with the latest performance JSON findings, capture coverage, and current next gate.
- Only tests/html_test/silk_M.html and the related documentation were changed. Authoritative silk.html remains blob 3d303ec2fd11c47990f9ad715b72a2d09ec246ec. No native C／HLSL／CSO／ABI／build script／native test source or manually recorded tests/debug.log／tests/compile.log was changed. No native-d3d11-foundation source was used.
- GitHub read-back confirms test-page blob 6185ed509911490ab73db6a3c58a184f4e6012cb. All seven actual script blocks in the updated HTML were compiled with the V8 Function parser and passed; structural checks confirmed one after-frame hook, both capture choices, and the source SHA metadata.
- This environment did not run Chrome／WebGL or produce the ordinary／rise JSON files; it did not run Windows/UCRT64 build, native regression or D3D11 runtime. Existing manual Debug／Release build and runtime logs remain evidence for their previously tested source revision only and were not edited.

### Next gate

- On the target Chrome／GPU environment, execute both ordinary and rise capture, repeat each at least twice, and provide the resulting JSON／JSON.GZ files. Confirm each has 150 frames, one 1/90 s substep per frame, correct source/test-page hashes, expected release point and reproducible state.
- Then implement a native decoder／per-field comparator and derive tolerances from repeated HTML references before marking Stage 5 frozen. Do not change the authoritative CPU solver before that correctness gate.
- Revisit renderer／shader optimization only after obtaining attributable GPU results and identifiable mesh／draw evidence; current perf capture cannot assign root cause.


### Follow-up field-completeness review

- Follow-up test-page commit aac1a6a9a328411ca16211e35b2895d11dadf508; final tests/html_test/silk_M.html blob c5841798da668b2269615aa1742bec2ab5395bf3. Added drape exposure snapshots and leg calmRest; per-frame grab state now includes anchor index／rest, contact-node owner／index, held／rise state and tension; capture metadata includes the actual planeNormal used by targetFromVector. The capture clock and accumulator are reset before the normal RAF chain resumes after the last synthetic step.
- Re-read beginGrab(), setLegPose(), clearLegSurface() and clearPatchFaces() to verify these additions against real source dependencies: anchorRest and contactNode are consumed by release／settling; planeNormal participates in targetFromVector; calmRest is used by leg-pose reconstruction; collider radius arrays are static while row centers change with pose; drape exposure is updated by the wind cycle. These are copied snapshots only and do not mutate solver-owned arrays.
- GitHub read-back and V8 parsing were repeated after the follow-up: all seven actual script blocks pass. Structural checks confirm a single after-frame hook and presence of exposure／calmRest／anchorRest／contactNode／planeNormal／tension fields.
- Follow-up detail-document commit 612b4d1394cfa1b78e948a64fbaef0ff76dc1ce4; IMPLEMENT_DETAIL.md blob 8baafb44eb1b53104dc13efdc2ae33760a93b86e. WORK_STATUS follow-up commit 91e3550382cebccfb9a2d8c71176c7a317899194; final scope-correction commit cab8761e3cafb80b99a65eff9b6ca47963ed03c5; final WORK_STATUS.md blob b030ecefdbb2fe908da2de1bbf7dcd2ef6baac09.
- No browser runtime capture was performed, so no ordinary／rise data file or accepted golden baseline exists. No native build／test／D3D11 runtime was run.

## 58. 2026-12-21 HTML test JSON 直接儲存至指定資料夾

### 問題與設計

- 使用者在 silk_M_chrome.bat 的 Chrome --app 啟動方式下確認 GPU 路徑較順，但原有 JSON 仍透過 Blob、URL.createObjectURL() 與 <a download> 交給瀏覽器下載管理。該機制使用瀏覽器下載位置，不會因為 HTML 位於 tests/html_test/ 就自動寫入來源資料夾。
- 改用 Chrome File System Access API：由 capture 按鈕的 user gesture 呼叫 showDirectoryPicker({mode:'readwrite'})，明確授權使用者選取 tests/html_test；使用 getFileHandle()、createWritable()、write()、close() 將報表寫入該目錄。瀏覽器必須取得使用者明確選取／授權，頁面不會自行推斷並靜默寫入 file:// 所在目錄。
- 建立單一 window.__silkTestOutputDirectory，供 30 秒 performance profiler 與 ordinary／rise fixed-step reference capture 共用。Directory handle 只存在頁面記憶體，同一頁面工作階段沿用；重新載入後需再次選取。所有 fixed-step 輸出檔名加 timestamp，避免同類 capture 覆蓋既有資料。
- 最終 HTML source commit 6266e06717d6206c44a29951c28b3afb45cf5370（blob 50714c4d80bf895b2d02de2c7a409566fc1f4060）。Reference 寫入失敗時保留 pending Blob，並鎖住下一次 ordinary／rise capture，直到重試成功，避免待存資料被覆蓋。
- 效能報表在 30 秒 capture 結束後自動寫入；fixed-step reference JSON／JSON.GZ 在 150 steps 完成及編碼後寫入。I/O 不放進 animate()、RAF 或 fixed-step 迴圈。寫入失敗會明確顯示錯誤並保留待存資料，供使用者重新選取資料夾後重試；不再使用 a.download 或 object URL。

### 遞迴影響檢查

- 修改範圍限於 tests/html_test/silk_M.html 的 test-only output helper、兩個 capture 啟動／完成儲存流程與 UI 提示。silk.html authoritative source、場景／geometry／material、pointer handlers、physics()、drape.step()、animate() 的 fixed-step／render ordering、profiler metrics／query pool 均未更動。
- 檔案寫入僅在使用者選定資料夾且 capture 已結束後執行；一般頁面啟動不會觸發 picker 或檔案 I/O。silk_M_chrome.bat 保持不變，GPU 啟動參數不受影響。
- 同步 docs/IMPLEMENT_DETAIL.md §10.3、docs/WORK_STATUS.md、本工作紀錄及完整覆寫的 docs/LAST_WORK_REPORT.md。未修改 C／HLSL／CSO／ABI、Makefile／build scripts、native tests 或人工 tests/compile.log／tests/debug.log；未使用 native-d3d11-foundation source。

### 驗證與界線

- GitHub read-back 後，六個 inline JavaScript script blocks 均通過 V8 Function parser；source checks 確認共用 writer 唯一、兩個 JSON flows 均寫入該 writer，並且舊有 createObjectURL()／a.download 匯出路徑已移除。
- 以 mock File System Access API 驗證：首次選取以 readwrite 開啟、同頁面後續 ensureDirectory() 重用 handle，並依序呼叫 getFileHandle、createWritable、write、close。這是 writer control-flow test，不是真實 Chrome filesystem integration test。
- 本環境未執行 Windows Chrome --app、Intel HD 4400、真實資料夾 picker 或實際 JSON 寫入；未能確認目標機器的 file:// secure-context／policy 狀態及實際 driver runtime。必須在使用者的 Chrome 中第一次按 capture 時選取 tests/html_test，才能完成實機驗證。
- 未重跑 Windows/UCRT64 build、native regression 或 D3D11 runtime；現存 tests/compile.log／tests/debug.log 維持原樣。此工作不改變 Stage 5 correctness freeze 仍未完成的狀態。


## 59. 2026-12-21 HTML profiler：raw sample overflow 後仍完整統計

### 來源資料與問題

- 使用者指定的 `silk_M_perf_1797852364549.json`（blob `0c48c1d395d06b87021e2f9362565dbc062dbe5c`）記錄 30 秒、Chrome 159／Windows 10、929×973、DPR 1；257 callbacks／246 rendered frames，effective RAF 8.51 Hz，callback CPU mean 99.857 ms。Render call raw array 達 4,096 上限，另有 1,409 calls 未保存。
- `silk_M_perf_1797852527077.json`（blob `02b83bba2608a399b4eb3947da0dff0e8d8c3dde`）同為 30 秒 capture；297 rendered frames，effective RAF 9.84 Hz，callback CPU mean 87.963 ms。Render call raw array overflow 2,595；GL API raw array overflow 1,417。
- 兩份報表的 `gpuTimer.supported=false`，原因都是 `EXT_disjoint_timer_query_webgl2 unavailable`。兩份皆為 unscripted performance capture，不能當 fixed-step correctness oracle，亦無 GPU elapsed data 可作 GPU bottleneck attribution。
- 原 profiler 的 `summary.renderBufferDirect`／`summary.glApiCpuMs`／slowest lists 從 capped raw arrays 計算；raw array 達上限後，後半段呼叫沒有納入分布與 slowest 排名。Per-frame GL CPU counters 仍涵蓋其 frame 呼叫，但 per-call summary 會被截斷。這是測試工具的統計完整性問題，不是 renderer／solver source 的性能根因。

### 實作與設計

- 修改 `tests/html_test/silk_M.html`，最終 source commit `835366fa774e329f1929cba575ed99e0756e87ab`，blob `dc413ec177d649912af4ed478eba0ca31b82c74b`。
- 保留 bounded raw timeline：`renderCalls[]` 前 4,096 筆、`glApiCalls[]` 前 8,192 筆。每次 intercepted render call 的 duration 另存入 per-pass numeric accumulator；每次 draw／buffer API call 的 duration 另存入 per-method numeric accumulator。完成後 summary 由完整 accumulator 計算 count／mean／p50／p95／max／total，不再依賴 raw timeline 是否 overflow。
- 以線上 bounded top-K 保留完整 capture 最慢 16 個 render calls 與 12 個 GL API calls；排序採未四捨五入 duration，輸出才格式化至既有 0.001 ms 精度。summary 增加 raw samples stored／dropped 欄位；metadata 說明 bounded timeline 與 full-capture summary 的差異。
- 這項修改只影響後續 capture。兩份既有 JSON 已丟棄的 per-call raw records 無法由現存檔案重建，不能追溯性補齊舊報表的分布或 slowest list。
- Numeric duration arrays 的記憶體成本與 per-call top-K comparison 是刻意保留的測量開銷；仍不保存無上限的完整 call objects。此為 test-only profiler 變更。

### 遞迴影響檢查

- 修改範圍僅限 profiler 的 renderBufferDirect／WebGL API instrumentation、summary reduction、capture reset 與 metadata。未改變 source `silk.html`、測試頁的 `animate()`／fixed-step update order、`physics()`、`drape.step()`、`drape.flush()`、pointer handling、reference capture 的 synthetic clock／input trajectory、File System Access writer 或 capture state snapshot。
- 未改 native C／HLSL／CSO／ABI、Makefile／build scripts、native test sources、`silk_M_chrome.bat`、人工 `tests/compile.log`／`tests/debug.log`，也未使用 `native-d3d11-foundation` source。Stage 5 correctness gate 不變。

### 文件與驗證

- `docs/IMPLEMENT_DETAIL.md` §10.3 已同步；commit `b5311359de73497a991721bb65afd5ad16fc66cb`，blob `26b6e90b093e09b331b3bad628ce64e15a90d518`。
- GitHub read-back 的 profiler inline script 通過 V8 Function syntax parsing。Synthetic test 將 6,000 render durations 與 10,000 GL durations 餵入同一 accumulator／top-K helpers：完整 summaries 分別保留 count 6,000／10,000、mean 3,000.5／500.05、p95 5,700／950、max 6,000／1,000；raw timelines 仍限制 4,096／8,192 並正確回報 dropped 1,904／1,808；top-K 仍保留全程最大的 16／12 筆。這證明統計 helper／截斷界線，不等同 Chrome runtime 驗證。
- 本輪未在目標 Chrome／GPU 重跑 profiler，故尚未確認實際 30 秒 capture 的 overflow 報表輸出；亦未重跑 Windows/UCRT64 build、native regression 或 D3D11 runtime。人工 logs 保持原樣，其既有 PASS 範圍不擴張至本輪 test-page 修改。
- Stage 5 correctness freeze 仍未完成。下一步仍是 ordinary／rise reference capture 各重複至少兩次，檢查 150 個固定步長 state 的可重現性，之後建立 native decoder／per-field comparator 與 tolerances；在此之前不修改 authoritative solver。

## 60. 2026-12-21 HTML profiler substage attribution 與 GPU query capture reset

### 指定 JSON 的完整判讀

- `tests/html_test/silk_M_perf_1797853407860.json`（blob `f0f723edeb65fee24acac240c88373e053700ff5`；[source](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797853407860.json)）為 Chrome 159／Windows 10、1920×911、DPR 1 的 30 秒 capture：328 callbacks、322 rendered frames、effective RAF 10.89 Hz；rendered callback CPU mean 80.445 ms；1,544 fixed steps（4.795／rendered frame）。主要 CPU stage mean：reflexPose 13.119 ms、physics 8.761 ms、skirtStep 23.570 ms、fixedStepTransaction 32.417 ms、skirtFlush 27.529 ms、rendererSubmit 2.577 ms。
- 這份檔案回報 sceneRender GPU n=320、mean 28.728 ms、p50 31.011 ms、p95 32.535 ms；yarnShadow n=321、mean 3.101 ms、p50 4.897 ms、p95 6.389 ms；dropped／disjoint／errors／skipped=0，pendingAtEnd=3。樣本數接近本次 rendered frames，但舊 profiler 尚未 reset；若此前已有同頁錄製，無法排除樣本累積，所以只列作 provisional GPU evidence。
- `tests/html_test/silk_M_perf_1797853462015.json`（blob `86a0e7a3584909153527810269c09b8afd70fb10`；[source](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797853462015.json)）為相同 browser／viewport／DPR 的另一個 30 秒 capture：311 rendered frames、effective RAF 10.32 Hz；rendered callback CPU mean 79.684 ms；1,487 fixed steps（4.781／rendered frame）。主要 CPU stage mean：reflexPose 11.313 ms、physics 10.283 ms、skirtStep 23.188 ms、fixedStepTransaction 33.560 ms、skirtFlush 27.507 ms、rendererSubmit 1.869 ms。
- 第二份 GPU 統計回報 sceneRender 628、yarnShadow 630，約為本次 rendered frames 兩倍。檢查 test-page source 後發現舊版 `createGpuTimer().start()` 只重設 started flag 和 query pool，沒有清空 closure-scoped `samples` 陣列及 dropped／disjoint／errors／skipped counters；同頁面連續按 profiler 時第二份 JSON 因而累加前次 GPU query results。File System Access writer 讓同一頁面工作階段可連續錄製，故這是實際使用路徑上的測試工具缺陷。舊報表沒有記錄頁面重載／session ID，無法由 JSON 唯一判斷 capture 間是否重新載入；基於 sample count 與 source bug，第二份 GPU fields 採保守作廢，不當成獨立 capture。其 CPU summary 每次重新建立 report，仍然有效。
- 兩份都是 unscripted 操作，不是重複輸入軌跡的 A/B，也不是 correctness oracle。CPU stages 顯示 skirt step 約 23.2–23.6 ms／rendered frame、flush 約 27.5 ms、reflex pose 約 11.3–13.1 ms；各 parent stage 含其子階段，不能跨 parent／child 重複相加。GPU 第一份 sceneRender p50 約 31 ms 是重要但 provisional 的主場景負載線索；沒有逐物件 GPU query，不能把它歸因到某一 shader。RendererSubmit 是 CPU-side WebGL submission。renderBufferDirect 的慢呼叫多次對應 yarn-shadow caster mesh（18,189 positions／104,928 indices），約 11–17 ms 的單次 CPU submission；不是 GPU elapsed time。Pointer raycast 僅由 pointerdown 引發，35／67 samples，並非每幀 polling。Buffer upload 約 2.1 MB／rendered frame；這些都只是觀察，不足以單獨決定 renderer／solver 優化。
 
### Test-page profiler 變更

- Source audit 對照 `silk.html` skirt drape 與 reflex 函式：`drape.step` 的 updateAir、node force/Verlet integration、三輪 in-place PBD constraints/pinch/collision、quiet-tail；`drape.flush` 的 sim-to-render mapping、separatePanels、normals/seam/bounds、hem-facing、edge-shadow；`tickReflex` 的 state update、setLegPose、joined normals。新增的 CPU timers 直接放在這些現有函式的 phase 邊界。
- HTML source substage commit：[a3ef0ba37646a5c0ff0dc2be915a971259d03940](https://github.com/einekuhmachtmuh/silk/commit/a3ef0ba37646a5c0ff0dc2be915a971259d03940)。新增 `skirtAir`、`skirtIntegration`、`skirtConstraints`、`skirtQuietTail`；`skirtFlushMapping`、`skirtFlushSeparation`、`skirtFlushNormalsBounds`、`skirtFlushHemFacing`、`skirtFlushEdgeShadow`；`reflexStateUpdate`、`reflexPoseApply`、`reflexNormalRebuild`、`reflexBoundsRebuild`、`reflexJoinedNormals`。報表 metadata 標記 `profilerVersion=2026-12-21-substage-v1`，並說明每個 substage 巢狀於既有 parent scope，禁止把 parent 與 child 相加。
- 後續修正 commit：[97e53aa0cf76fd342fdef2b70dc9ac831f8c4f53](https://github.com/einekuhmachtmuh/silk/commit/97e53aa0cf76fd342fdef2b70dc9ac831f8c4f53)。每次 `gpuTimer.start()` 都清空兩個 samples arrays，重設 dropped／disjoint／errors／skipped counters 與 active state，再建／重用 query pool。這使同一頁面中的每個 JSON GPU summary 都只含本輪 capture 的 samples。最終 test page blob 為 `cccb52f8ef40c29e6a3a328328cff61eb3bd449e`。
- GPU reset 驗證：抽出修改後同一 `createGpuTimer()` 函式，以 mock WebGL query context 執行兩個連續 capture。第一輪產生 4 ms scene sample 並注入一個 disjoint/dropped；第二輪只產生 7 ms scene sample。結果第一輪為 n=1、mean=4、dropped=1、disjoint=1；第二輪為 n=1、mean=7、dropped=0、disjoint=0。證明 sample arrays 與 counters per-capture reset；不等於真實 Chrome／GPU integration。
- main HTML script 與 profiler script 均通過 V8 Function syntax parsing。沒有在這個環境執行 Chrome --app／實際 GPU capture。

### 遞迴影響檢查

- 新增計時只在 `window.__silkProfiler.current` 存在時取 `performance.now()` 並累加 stage；未 recording 時不進入計時。沒有調整 node force 公式、integration、constraint order、碰撞次序、quiet-tail blend、render mapping、separatePanels、normal／bounds 更新或 tickReflex 的 state transition。
- GPU query reset 只清理 test-only report accumulator／diagnostic counters；不改 WebGL context state、query availability polling、nonblocking policy、render commands 或 shader。
- 未修改 authoritative `silk.html`、reference-capture harness／trajectory／snapshot、native C／HLSL／CSO／ABI、build scripts、pointer input、File System Access writer、`silk_M_chrome.bat`、人工 `tests/compile.log`／`tests/debug.log`；未使用 `native-d3d11-foundation` source。
- `docs/IMPLEMENT_DETAIL.md` §10.3 更新 commit：[67f2e0e34e7f0835d2892b1d192680066ba85533](https://github.com/einekuhmachtmuh/silk/commit/67f2e0e34e7f0835d2892b1d192680066ba85533)；補充 stage phase 定義、巢狀規則、GPU query per-capture reset 和舊報表 caveat。

### 驗證界線與下一 gate

- 本輪已完成 source read-back／V8 syntax checks／mock GPU-query lifecycle test；GitHub file update 後仍需再 fetch 確認最終 blob 與文件互相一致。
- **沒有**目標 Windows Chrome／GPU 的 profiler rerun，**沒有**MSYS2 UCRT64 Debug／Release build、native tests、D3D11 runtime 或真實 filesystem-picker test。既有人工 build/debug logs 不涵蓋本輪 HTML test-page 變更，不可挪作本輪 PASS。
- Stage 5 correctness freeze 仍未完成：ordinary 與 rise reference capture 各至少重複兩次，檢查 150 steps 的 deterministic state repeatability，建立 per-field tolerance 並接入 native comparator。未完成前不改 authoritative solver。新 CPU substages 只提供下一次 profile attribution，不等於已批准優化。
- 下一步先以修正版 test page 在固定 browser／viewport／DPR／camera／lighting 條件下連續錄製兩份 30 秒 profiler；確認各 JSON 的 GPU query count 不再跨 capture 累積，再用 substage 統計比較 integration、constraints、flush mapping／derived rebuild 與 reflex geometry work。若之後進入優化，仍需 Stage 5 baseline、before/after capture、完整 source dependency review 及視覺 acceptance。



## 61. 2026-12-21 指定 substage profiler captures 與 HTML reference repeatability utility

### 來源資料與 profiler 判讀

- 使用者指定 [silk_M_perf_1797855051198.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797855051198.json)，blob fe6d9f3a83232802c3930e5c96954cf4aca45189。Metadata：Chrome 159／Windows 10、1920×911、DPR 1、30,000 ms、profilerVersion 2026-12-21-substage-v1。301 total/rendered frames、9.97 Hz；callback CPU mean 82.590 ms、p50 75.5、p95 128.2、max 270.4 ms；1,473 fixed steps，4.894 steps／rendered frame。
- 該 JSON 的 CPU stage mean：reflexPose 11.563 ms；reflexStateUpdate 0.023；reflexPoseApply 11.418；reflexNormalRebuild 20.237（147 samples）；reflexBoundsRebuild 2.007（147）；physics 8.089；skirtStep 24.597；skirtAir 0.143；skirtIntegration 2.189；skirtConstraints 22.175；skirtQuietTail 0.014；fixedStepTransaction 32.771；skirtFlush 30.432；flushMapping 0.875；flushSeparation 9.237；flushNormalsBounds 6.671；flushHemFacing 13.472；flushEdgeShadow 0.153；stockingDerivedData 10.619（103）；rendererSubmit 2.525 ms。
- 同一份 JSON 的 GPU query：sceneRender n=297、mean 29.959、p50 30.959、p95 31.682、max 33.391 ms；yarnShadow n=298、mean 3.039、p50 4.827、p95 6.834、max 15.209 ms；dropped／disjoint／errors／skipped 均為 0，pendingAtEnd=7。Renderer draw intercepted calls 6,346，其中 sceneRender 5,996、yarnShadow 350；bounded raw render timeline stored 4,096、dropped 2,250。GL API raw timeline stored 8,192、dropped 800；drawElements 6,346，bufferSubData 2,602、bufferData 44；buffer upload 2,646 calls／624,969,416 bytes。
- 使用者指定 [silk_M_perf_1797855095333.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797855095333.json)，blob 84540f9ca64dc0d33287be7403123c839b4fc90f。Metadata 與前份相同 browser／viewport／DPR／profiler version；259 total/rendered frames、8.59 Hz；callback CPU mean 93.074 ms、p50 90.6、p95 149.5、max 250.9 ms；1,274 fixed steps，4.919 steps／rendered frame。
- 第二份 CPU stage mean：reflexPose 16.252 ms；reflexStateUpdate 0.019；reflexPoseApply 16.065；reflexNormalRebuild 22.375（163 samples）；reflexBoundsRebuild 2.112（163）；physics 9.959；skirtStep 25.470；skirtAir 0.149；skirtIntegration 2.207；skirtConstraints 23.047；skirtQuietTail 0.007；fixedStepTransaction 35.499；skirtFlush 32.412；flushMapping 0.889；flushSeparation 9.315；flushNormalsBounds 7.120；flushHemFacing 14.909；flushEdgeShadow 0.152；stockingDerivedData 9.373（132）；rendererSubmit 2.473 ms。
- 第二份 GPU query：sceneRender n=256、mean 27.362、p50 27.318、p95 31.589、max 33.757 ms；yarnShadow n=256、mean 3.762、p50 4.896、p95 6.813、max 8.773 ms；dropped／disjoint／errors／skipped 均為 0，pendingAtEnd=6。Renderer draw intercepted calls 5,845，其中 sceneRender 5,463、yarnShadow 382；bounded raw render timeline stored 4,096、dropped 1,749。GL API raw timeline stored 8,192、dropped 229；drawElements 5,845，bufferSubData 2,576；buffer upload 2,576 calls／606,809,112 bytes。
- 兩份 GPU sample count 分別接近各自的 301／259 rendered frames，且 dropped／disjoint／error／skipped 為 0，與先前 test-page commit 已實作的 per-capture reset 相符；不能從 pendingAtEnd=7／6 推定最後未完成的 query 已回收，因設計本來就不等待。GPU sceneRender 約 27–31 ms p50 是主場景成本的量測線索；尚不能以整段 pass timer 歸因到單一 shader／mesh。rendererSubmit 是 CPU-side WebGL submission。每份 raw draw/API timeline 都有 bounded overflow，但 per-pass／per-method summary 以完整 duration accumulator 計算，不是只基於保存的 raw prefix。
- 兩份都是 unscripted interaction，並非固定輸入的 A/B 或 fixed-step correctness oracle。Raycaster 為 pointerdown event driven，兩份分別 56／75 samples（mean 22.741／25.403 ms），不是每 frame picking。CPU nested scopes 不可相加：reflexNormalRebuild 是 reflexPose 的 child；skirtConstraints 是 skirtStep 的 child；flush separation／normals／hem-facing 是 skirtFlush 的 children。兩份的主要時間歸因都落在 skirt in-place constraints、hem-facing／panel separation 及 pose-triggered normal rebuild；這是後續分析線索，不構成 Stage 5 前可改寫其演算法或次序的依據。

### Repeatability utility 的設計

- 目前 tests/html_test/silk_M.html 已提供 150-step ordinary／rise capture exporter，但輸出仍設 comparisonReady=false、tolerances=null。Stage 5 要求需先各重複至少兩次，確認相同初始 pick／環境／trajectory 下 reference state 可重現，再建立 per-field tolerances 及 native comparator；本輪沒有收到任何 ordinary／rise reference JSON。
- 新增 [tests/html_test/reference_repeatability.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/reference_repeatability.html)，source commit 3419cb671cbcdc9ecca719ab8f6c4aa25a377486，final blob baad4eb8b048ef3a0fc33ff6939b2b402b42e5d2。兩個 capture file 由使用者明確選取；工具可讀 JSON 或 gzip JSON，先檢查 schema／version、source 與 test-page base blob SHA、browser／platform／DPR／viewport、scenario、pick metadata、黑色 120D／elastic 65／default-skirt project overrides、wind／reduced-motion override、150 frames、1/90 s clock、step 45 release boundary、wind clock 與 ordinary/rise patch topology。metadata 不相容或 frame contract 失敗時不執行 diff。
- 相容時對 initial snapshot 及全部 150 frames 做 recursive comparison；little-endian base64 typed arrays 依 descriptor 解碼，累計每欄位 sample count、exact numeric value count、typed-array bitwise-equal element count、最大 absolute／relative difference、第一個 differing index，以及 structure／non-numeric mismatch。Array path 使用 wildcard 聚合同類元素，避免 per-node／per-index 報表爆量。
- 工具不選 tolerance、不自動將資料升格為 golden、不比較 native output、不替代後續 native decoder／per-field comparator，也不接入 native regression；它只協助判斷 HTML reference 彼此是否重複。獨立 HTML 不載入測試主頁或 authoritative silk.html，不影響 RAF、solver、renderer 或 profiler，沒有改動 silk_M.html。
- docs/IMPLEMENT_DETAIL.md §10.3 已補充本工具的 schema／validation／差異輸出與驗收界線；更新 commit 5091723523b87691433626894c6af1a19d6ff638，blob 4f44f9dea8ffff45638e2b49e18664e4bb163b34。docs/WORK_STATUS.md 更新 commit bb715be08f932988e3439e9f9c135ab025ac4424，blob 7c723d198f69602c239d4d4f59e6abbdb05cb09a。

### 遞迴影響檢查與驗證

- 只新增一個 standalone HTML test utility，及更新 IMPLEMENT_DETAIL §10.3／WORK_STATUS／本 WORK_LOG／LAST_WORK_REPORT。沒有修改 silk_M.html 的 profiler、capture harness、fixed-step state 或 output writer；沒有修改 authoritative silk.html 的 geometry／physics／input／render code；沒有修改 native C／HLSL／CSO／ABI、Makefile／build scripts、native tests、package，亦沒有更動人工 tests/compile.log／tests/debug.log。沒有讀取或採用 native-d3d11-foundation 的 source。
- Utility 更新後 GitHub read-back 確認 final blob baad4eb8b048ef3a0fc33ff6939b2b402b42e5d2。Inline script 通過 V8 Function syntax parsing。Synthetic tests 驗證 schema／150-step fixed-clock metadata、ordinary/rise precondition、typed-array byte/value difference、scalar array diff、array/object shape mismatch，以及完整 compare UI flow 能列出 field summary。Mock fixture 只有少量 synthetic data；不等於真實 JSON／JSON.GZ、Chrome file picker、DecompressionStream 或大型 state report runtime validation。
- 本輪無法在目前 execution environment 取得本機 Windows／MSYS2 UCRT64 repo workspace；GitHub remote fetch／commit 可用，但 git clone DNS 解析失敗。因此沒有執行 Chrome／WebGL 實機 capture、ordinary／rise exporter、Windows/UCRT64 Debug／Release build、native regression、D3D11 runtime 或目標機 filesystem picker。既有 tests/compile.log／tests/debug.log 未改動，PASS 範圍仍僅屬其紀錄的較早 source revision。
- Stage 5 仍未完成。下一步在相同 Chrome／GPU／viewport／DPR／camera／lighting 條件下，ordinary 與 rise 各捕捉至少兩份 150-step JSON／JSON.GZ，使用新 utility 檢查相容性與逐欄位 repeatability；再基於實際差異決定 tolerance，完成 native decoder／comparator 與 regression integration。此 gate 未完成前不修改 authoritative stocking／skirt CPU solver；HLSL／D3D11 optimization 另須先完成 D3D_11_1_OPT_GUIDE 與 Microsoft reference audit。



## 62. 2026-12-21 修正 HTML fixed-step reference capture 的 rise picker

### 問題定位與 source audit

- 使用者指出目前已產生的 fixed-step reference JSON 都是 ordinary；啟動 rise capture 時出現「找不到可見 hosiery hit」。
- 檢查 tests/html_test/silk_M.html 的 findPick、hitCloth、risePatch、beginGrab，以及 authoritative silk.html 的對應實作和 docs/SILK_REF.md §§5.1、14.7.1–14.7.3。
- findPick('rise') 與 findPick('ordinary') 原先共用固定四個 cardinal yaw、10×11 NDC grid。rise 另以 body-local contact.y>2.72 篩選。這個 grid 是有限的螢幕取樣 heuristic，不是對可見 rise surface 的完整搜尋；細窄的 hip/rise stitched region 可完全落在取樣點之間，因此找不到 hit 並不表示 geometry 不存在。
- beginGrab() 的原始語意是依 hit triangle barycentric anchor 決定 patch；contact.y>2.72 時呼叫 risePatch()。risePatch() 以 leg.riseIds 找 shared riseStitches representative，再沿 adjacency graph 建立跨 chart patch。沒有證據顯示這次啟動錯誤來自 rise solver／patch 演算法，故只修 test-only picker，不改 authoritative silk.html／risePatch。

### 修正設計

- ordinary 路徑維持原有四個 cardinal yaw 與 10×11 NDC grid，不更動既有 ordinary capture 的 hit selection。
- 新增 rise-only projected mesh candidate search。從左右 hosiery indexed triangles 中排除退化面，取 0.70／0.15／0.15 等 interior barycentric samples；候選須高於 y=2.72，且其最大 barycentric weight 對應 vertex 有有效 riseIds。
- 候選先以 source-leg local coordinates 去重；每個 view 將它們透過 cloth local-to-world 及 camera projection 轉成 NDC。八個 yaw views（每 45° 一個）分別依 320×320 screen cells 去重，並按螢幕中心距離排序。
- 每個 NDC candidate 仍呼叫原始 hitCloth()。只有 nearest hit 真正屬於 hosiery、body-local y>2.72、hit face 的 barycentric anchor 有有效 riseIds，且以該實際 face／contact 執行 risePatch() 後 nodes 非空，才接受。前景 skin／briefs／其他 blocker 仍由 hitCloth() 阻止；沒有 raycast 穿透或直接從預設座標建立 patch。
- 找不到時保留診斷計數：mesh candidate samples、projected screen cells、ray tests、visible hosiery hits、high hosiery hits、valid rise patches。成功時將 searchMethod 與 searchDiagnostics 寫入 JSON meta.pick，方便後續 reference repeatability comparator 核對實際初始 pick。
- 同步更新 tests/html_test/reference_repeatability.html，讓 comparator 驗證 picker contract：ordinary 必須使用 coarse-ndc-grid 且 searchDiagnostics=null；rise 必須使用 projected-rise-mesh-candidates，並要求 candidateSamples、projectedCells、rayTests、visibleHosieryHits、highHosieryHits、validRisePatches 均為正整數。未含新欄位的舊格式 JSON 會被拒絕，避免與新搜尋行為不一致的資料混比。Comparator commit d0cefb4c8fb3ed1c044c0bbf2c40a2e6629cda9e；final blob edd25ac3c45819f4167c27e93efc6cbc78eeff72。
- Rise picker 實作 commit cdc34a139bb3f48af5359bec0fca081761f34651；為避免拆分搜尋時改變 ordinary hit 範圍，follow-up commit ae858dd79dd43f1da7bd26f6b144bc41e05eafe8 明確保留 ordinary 的 body-local 0.02≤y≤2.72 gate。最終 tests/html_test/silk_M.html blob 為 82573dbb080fab54e87bcb9005c3ec00e7de4d3f。
- 修改僅在 tests/html_test/silk_M.html 的 reference-capture test harness；pointer handling、hitCloth()、beginGrab()、risePatch()、physics()、fixed-step trajectory 及 solver 都未修改。沒有更動 ordinary search、profiler 或 File System Access writer。

### 驗證與影響界線

- 更新後讀回 GitHub 最終 blob 82573dbb080fab54e87bcb9005c3ec00e7de4d3f；rise search function 通過 V8 Function syntax parsing。
- Synthetic projected-geometry fixture 驗證新搜尋可找到投影落在舊 10×11 NDC grid 取樣點之間的可見 rise hit；另一組 blocker fixture 驗證 nearest non-hosiery blocker 不會被穿透；empty-risePatch fixture 驗證沒有 nodes 的 hit 不會被接受。
- 以上是針對搜尋演算法的 synthetic tests，不是目標 Chrome／WebGL 真實場景測試。尚未實際產生 rise JSON；必須在目標 Chrome 執行一次 rise capture，才能確認此測試修正已消除使用者遇到的實際失敗。
- docs/IMPLEMENT_DETAIL.md §10.3 已補充 ordinary／rise 不同 picking strategy、rise geometry projection、nearest-hit blocker 保留、risePatch preflight 與 diagnostics；原始 picker 文件 commit 2eeadeb03a918fec0b25f02d384436a665e4b3f8、ordinary 高度範圍補充 commit a9817d1af6048232485f3bcd4f7297ca4318c228、picker metadata 驗證 commit 36ece276262d0712f7ce2e78c682214f894a4572；final blob f44468330c833ade8056d81c30014dde39d0b20d。
- docs/WORK_STATUS.md 已將本輪修正列為 latest status；commit ba53a1c65a64c2c06be0a7a83cfa2c32305f4adb，ordinary guard 與 comparator 驗證狀態更新 commit 58c478ce9068f637dc9e4a7a218820bb0e13bb57、637c32e638fcef9656828e2d710a4f983bfed70e；final blob 6b821642b6376304edd9f6f5bedd3a55e753c677。
- 本輪沒有修改 silk.html、native C／HLSL／CSO／ABI、Makefile／build scripts、native regression、tests/compile.log 或 tests/debug.log；沒有使用 native-d3d11-foundation source。未執行 Windows/UCRT64 build、native regression 或 D3D11 runtime。Stage 5 correctness freeze 仍未完成。

## 63. 2026-12-21 修正 HTML fixed-step reference capture 的 clock precision

### 指定 profiler JSON 與分析界線

- 使用者指定 `tests/html_test/silk_M_perf_1797857324302.json`（blob `71517b02168b860a16f130adf8cb489125bd0e92`）：Chrome 159／Windows 10、1920×911、DPR 1、30 s；276 rendered frames、effective RAF 9.16 Hz、callback CPU mean 90.084 ms；1,361 fixed steps。主要 CPU means：`physics` 12.187 ms、`skirtStep` 26.233 ms、`skirtConstraints` 23.707 ms、`skirtFlush` 30.557 ms、`skirtFlushHemFacing` 14.634 ms、`rendererSubmit` 2.686 ms。
- 該檔 GPU query：`sceneRender` n=273、mean 30.398 ms、p50 31.028、p95 32.052；`yarnShadow` n=274、mean 3.756 ms、p50 4.902、p95 5.058；disjoint／errors／dropped／skipped 均為 0，pendingAtEnd=5。
- 使用者指定 `tests/html_test/silk_M_perf_1797857407858.json`（blob `4bc8da64713b95385d93fd0bc07d8398a6e09e28`）：相同 browser／viewport／DPR／duration；252 rendered frames、effective RAF 8.35 Hz、callback CPU mean 98.536 ms；1,247 fixed steps。主要 CPU means：`physics` 15.356 ms、`skirtStep` 26.900 ms、`skirtConstraints` 24.190 ms、`skirtFlush` 30.440 ms、`skirtFlushHemFacing` 14.679 ms、`rendererSubmit` 2.731 ms。
- 第二檔 GPU query：`sceneRender` n=249、mean 31.436 ms、p50 31.645、p95 32.188；`yarnShadow` n=249、mean 4.412 ms、p50 4.906、p95 5.095；disjoint／errors／dropped／skipped 均為 0，pendingAtEnd=6。
- 這兩份 30 s performance captures 的每個 rendered callback 都有 4–5 個 fixed substeps（zeroFixed=0）；它們不是 150-step reference-capture JSON，不能用來證明 correctness harness 的每步 clock contract。兩份 sceneRender GPU scope 約 30–31 ms，反映整段場景 GPU commands；`rendererSubmit` 仍是 CPU submission，不是 GPU time。CPU parent／child stages 巢狀，禁止重複相加。上述數據不足以單獨歸因某個 shader／mesh，也不授權在 Stage 5 前改 solver 或 HLSL。

### 問題定位

- 使用者回報 reference capture 錯誤：`固定步長時鐘偏離預期：fixedSteps=0, dt=0.011111111111110858`。
- 對照 `tests/html_test/silk_M.html` 的 `runCapture()`、`animate(ms)` 和 authoritative `silk.html` 的原始 `animate(ms)`。Harness 原先令 `lastClock=windEpoch`，再傳入 `windEpoch+(i+1)*STEP_SECONDS*1000`；test page 的 `animate()` 仍由兩個 absolute timestamp 相減計算 `dt`。當次回報 dt 與 binary `1/90`（`0.011111111111111112`）相差 `-2.5326962749261384e-16`，略低於 solver step。
- Capture 前 accumulator 為 0；原 solver loop 使用嚴格 `while (accumulator >= step)`，故該 frame 沒有進入迴圈，回報 fixedSteps=0。這是 test-only synthetic clock 的 floating-point quantization，不是 `physics()`／`drape.step()` 出錯，也不是兩份 performance JSON 的 frame-step anomaly。authoritative `silk.html` 的固定步長／solver 未修改。

### 實作與下游相容性

- 修改 `tests/html_test/silk_M.html`（source commit [a630807459514a5f4d0fec839986a24cf2581822](https://github.com/einekuhmachtmuh/silk/commit/a630807459514a5f4d0fec839986a24cf2581822)，blob `e3c34e4167438371ab6cd37f704bcca15d0df9be`）：
  - `silkReferenceCapture.fixedDtSeconds` 讓 harness 對每次人工 callback 直接傳入與 solver `step=1/90` 同一個浮點值，避免從 epoch timestamp subtraction 重建 dt。
  - `fixedWindTimeSeconds=(i+1)/90` 使 simulation wind time 直接對應 step index；reference capture 的 `drape.step()` 直接消費該值，不再由 display timestamp／accumulator 重建。
  - capture running 時略過一般 idle-RAF gate，確保 150 個 harness frame 都進入更新路徑；一般 RAF 模式的 clock、wind formula、idle gate 與 solver 的嚴格 `>=` 均保持不變。
  - 每步要求 `fixedSteps===1`、`displayDtSeconds===STEP_SECONDS`、`accumulatorSeconds===0)、wind time 等於 `(stepIndex+1)/90)。每次 callback 的 finally 及整次 capture 的 finally 都清空兩個 clock override，避免狀態洩漏。
  - JSON `meta.clockMode='explicit-fixed-dt-and-step-wind-time'` 記錄新 clock contract。
- 修改 `tests/html_test/reference_repeatability.html`（commit [0237e2d67f678c244fad37f16510aba81168dacc](https://github.com/einekuhmachtmuh/silk/commit/0237e2d67f678c244fad37f16510aba81168dacc)，blob `b3f690fc18bc13a9372e027e89df8a020c927b47`）：將 `clockMode` 加入 compatibility keys，且只接受 `explicit-fixed-dt-and-step-wind-time`。舊 capture 缺少此欄位或採不同時計方式時，compare validation 會拒絕混比。
- 更新 `docs/IMPLEMENT_DETAIL.md` §10.3（commit [1a066ac548c51ce6dd80d742ac639775fc0c6880](https://github.com/einekuhmachtmuh/silk/commit/1a066ac548c51ce6dd80d742ac639775fc0c6880)，blob `d94999c26688af5773d1e6182f6da6a3f1acef7e`），說明絕對 timestamp quantization 根因、明確 dt／wind contract、idle gate bypass、strict solver gate 不變及 comparator 相容性。

### 遞迴影響檢查

- 修改限定於 test-only `silk_M.html` clock adapter／reference capture assertions，以及只消費其 JSON 的 `reference_repeatability.html`；更新 IMPLEMENT_DETAIL §10.3。本次不改 `silk.html`、geometry、`hitCloth()`、`beginGrab()`、`risePatch()`、`physics()`、`drape.step()` 的公式／constraint order、render update order、pointer／camera input、native C／HLSL／CSO／ABI、Makefile／build scripts、native tests、package 或 profiler instrumentation。
- 不改 `tests/compile.log`／`tests/debug.log`；其現有 PASS 記錄仍只適用先前記錄的 source revision。本輪沒有使用 `native-d3d11-foundation` source，沒有大段照搬其他分支。

### 驗證與未完成事項

- GitHub read-back blob：`silk_M.html=e3c34e4167438371ab6cd37f704bcca15d0df9be`、`reference_repeatability.html=b3f690fc18bc13a9372e027e89df8a020c927b47`、`IMPLEMENT_DETAIL.md=d94999c26688af5773d1e6182f6da6a3f1acef7e`。
- V8 Function parser 對修改後 `animate()`、reference capture harness 及 repeatability utility inline script 均通過。Synthetic clock regression 重現舊 dt：`0.011111111111110858 < 1/90`，從零 accumulator 得到 0 substeps；改用 direct `STEP_SECONDS` 後 150 frame 產生 150 個 substeps，每 frame 恰一個、remainder 全為 0，wind time 符合 `(i+1)/90`。Source checks 確認 metadata／comparator clockMode gating 與 override cleanup 存在。
- 上述是 V8 syntax／synthetic arithmetic and control-flow checks，不是目標 Chrome／WebGL 實測。本輪沒有執行 ordinary／rise 150-step capture，沒有產生 reference JSON，也沒有執行 Windows/UCRT64 Debug／Release build、native regression、D3D11 runtime 或 filesystem-picker integration。
- Stage 5 correctness freeze 仍未完成：需在目標 Chrome 對 ordinary／rise 各至少重複兩次，使用更新後 repeatability utility 檢查初始 pick、150 個 state frames 與逐欄位差異，再依實際 repeatability 建立 tolerances，完成 native decoder／comparator 並接入 regression。完成前不改 authoritative solver 或 shader。
## 64. 2026-12-21 新增 interaction-conditioned profiler 摘要並分析最新 ordinary／rise capture

### 指定 capture 與量測界線

- [ordinary：silk_M_perf_1797858383783.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797858383783.json)，blob 09f38cb9cf47863ea3ad0224f7f4e255cfc1e861；Chrome 159／Windows 10、1920×911、DPR 1、30 秒、profilerVersion=2026-12-21-substage-v1。268 rendered frames、8.89 Hz、callback CPU mean 87.488 ms、1,319 fixed steps。CPU stage means：reflexPose 16.036 ms（其中 normal rebuild 20.402 ms／182 samples，該子階段巢狀於 parent）、physics 10.379 ms、skirtStep 24.876 ms（skirtConstraints 22.451 ms，巢狀）、fixedStepTransaction 35.346 ms、skirtFlush 28.186 ms（mapping .841、separation 7.369、normals/bounds 6.225、hem-facing 13.596、edge-shadow .134 ms，全部巢狀）、stockingDerivedData 7.335 ms、rendererSubmit 2.220 ms。GPU query：sceneRender n=266、mean 29.983 ms；yarnShadow n=267、mean 3.788 ms；dropped／disjoint／errors／skipped 均為 0，pendingAtEnd=3。
- [rise：silk_M_perf_1797858484049.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797858484049.json)，blob 6849bcebca5536fb29c5a4b95d15c3322d89efae；相同 browser／viewport／DPR／capture duration 及 profiler version。223 rendered frames、7.39 Hz、callback CPU mean 101.330 ms、1,099 fixed steps。CPU stage means：reflexPose 21.443 ms（normal rebuild 25.439 ms／163 samples）、physics 8.391 ms、skirtStep 28.510 ms（skirtConstraints 25.794 ms）、fixedStepTransaction 36.996 ms、skirtFlush 34.835 ms（mapping 1.019、separation 8.692、normals/bounds 8.001、hem-facing 16.936、edge-shadow .158 ms）、stockingDerivedData 10.922 ms、rendererSubmit 2.730 ms。GPU query：sceneRender n=221、mean 30.835 ms；yarnShadow n=222、mean 4.031 ms；dropped／disjoint／errors／skipped 均為 0，pendingAtEnd=3。
- 兩份都是 30 秒 unscripted performance capture，不是 HTML correctness oracle，也不是 controlled A/B。互動狀態分布不同：ordinary／rise 的 stockingHeld 分別 54／21 frames，stockingSettling 114／55，skirtPinched 25／45，cameraOrbit 15／8。因此 callback mean、physics 或其他 stage 的差值不能單獨歸因於 rise patch。
- 以 callback-entry 的 skirtPinched=false 分組後（ordinary n=243、rise n=178），skirtStep 分別為 24.663／28.547 ms、skirtFlush 28.166／35.401 ms、skirtFlushHemFacing 13.611／17.237 ms。這顯示 rise capture 中相同 boolean state 下也有較高量測值，但其他 input、trajectory、姿勢及時間分布仍未控制，故僅列為後續 profiling 線索，不是演算法根因或優化驗收。
- skirtConstraints 是 skirtStep 子階段；skirtFlushHemFacing／separation／normals-bounds 是 skirtFlush 子階段；reflexNormalRebuild 是 reflexPose 子階段；fixedStepTransaction 又包含 fixed-step 工作。禁止把 parent／child 再相加。GPU sceneRender 約 30 ms 是整個該 pass 的 GPU elapsed；rendererSubmit 是 CPU-side WebGL submission，兩者不可互換。Raycast 僅有 54／48 次 pointerdown samples，mean 19.420／30.429 ms，不是每 frame 工作。Raw renderCalls／glApiCalls timelines 有 bounded overflow；相應 per-pass／per-method summaries 仍由完整 duration accumulator 計算。

### Profiler 的 test-only 改進

- 修改 tests/html_test/silk_M.html：finishReport() 在 capture 結束時計算 summary.stageByInteraction，針對八個既有 boolean flags（stocking held／settling、skirt active／pinched／pinned、camera orbit、pointer capture、keyboard）分別輸出 true／false groups；每組包括 rendered frameCount、callback CPU duration、fixedSteps 及全部 CPU stages 的 summary，另記錄缺少 boolean snapshot 的 unclassifiedFrameCount。
- 分組使用 animate() callback entry 已保存的 read-only interaction snapshot；不新增 RAF timing call，不改變既有 stage scopes、solver、輸入、renderer、GPU query 或檔案 writer。Metadata 明確註明 snapshot 的時間點。Profiler version 更新為 2026-12-21-substage-interaction-v1；本節所列兩份使用者提供的 JSON 仍是舊 substage-v1，未被重寫。
- 更新 docs/IMPLEMENT_DETAIL.md §10.3，補充輸出 schema、callback-entry grouping semantics、empty／unclassified group 及舊 JSON 版本界線；本段工作日誌與 WORK_STATUS 記錄最新數據及驗收限制。

### 遞迴影響檢查、驗證與未完成事項

- 變更只觸及 test-only profiler 的 capture-end summary、profiler metadata/version，以及 IMPLEMENT_DETAIL／WORK_LOG／WORK_STATUS／LAST_WORK_REPORT。沒有修改 silk.html、reference capture 的 150-step harness、reference_repeatability.html、HTML physics／geometry／camera／input／render 運算、native C／HLSL／CSO／ABI、build scripts、native tests 或人工 tests/compile.log／tests/debug.log；沒有使用 native-d3d11-foundation source。
- 更新前確認 silk_M.html 原始 blob e3c34e4167438371ab6cd37f704bcca15d0df9be；更新後 blob 26bbfff098b8cbd2e8dd393f5ee7757150e94af9。新增 profiler inline script 通過 V8 Function syntax parsing；synthetic frames 驗證 true／false 分組、rendered frame exclusion、frame count、callback／fixed-step summaries 與 stage mean。GitHub read-back 確認新增的 stageByInteraction 位於 summary、八個狀態鍵完整，profiler version 已更新。
- 以上不是 Chrome／WebGL runtime integration，也未真正錄製新版 profiler。此次沒有執行 Windows/UCRT64 Debug／Release build、native regression、D3D11 runtime、visual comparison 或 filesystem picker。人工 logs 未更動，其既有 PASS 只對其記錄的 source revision 有效。沒有修改 native solver，因此不以這些 profiler 數字宣稱 native 效能改善。
- 原始 silk.html 的 skirt solver 仍為三輪順序 in-place PBD；flush 仍須依序執行 render mapping、panel separation、normals／seam／bounds、hem-facing 與 edge-shadow。Stage 5 尚未 freeze：仍須 target Chrome ordinary／rise 各至少兩份 150-step fixed-step JSON／JSON.GZ，經 repeatability utility 檢查初始 pick 與逐欄 state，再建立有依據的 per-field tolerances、native decoder／comparator 並接入 regression。完成前不更動 authoritative stocking／skirt solver 或 HLSL optimization。


## 65. 2026-12-21 將 150-step HTML reference capture 改為 V2 compact state／checkpoint format

### 問題與設計判斷

- 使用者回報 150-step capture 即使 gzip 仍超過 200 MB。檢查 V1 exporter 後，確認每一個 fixed step 都重複序列化完整 skirt render position／normal、hem-facing position／normal、edge-shadow pixels；active stocking patch 的每個 node 也重複保存 rest values 與 position／normal／stretch，另保存 seam／canonical copies。靜態 topology／rest／render mapping 和 derived render outputs 的重複資料是可直接減少的部分。
- 保留 150 steps、1/90 s、releaseAtStep=45、明確 fixedDtSeconds／fixedWindTimeSeconds、原始 physics()／drape.step()／collision／flush ordering。沒有縮短 trajectory，也沒有修改 solver。
- 固定 topology、rest、constraint links、collider setup、render-to-simulation mapping 仍只存 initial。每一步保留 stocking 8 個 Float32/node（dx/dy/dz、vx/vy/vz、previousX/Z）、leg pose／collider centers、reflex、swing、body matrix、sparse contact field、完整 drape dynamic state、input 與 clock。
- 完整 stocking derived node／copy outputs 與 skirt／hem／edge-shadow arrays 改由九個 derived checkpoints 保存：0、44、45、46、74、119、132、133、149。step 132 對應 release 後 age=88/90 s（仍未超過 .98 s），step 133 對應 age=89/90 s（超過 .98 s，觸發 parkPatch）；因此涵蓋首次更新、拖曳末段、release、release 後第一步、settling 中段及 patch park 前後邊界。V2 仍保留 initial full derived baselines。
- 這是資料檔案大小與逐步 render-output coverage 間的 trade-off。每步 authoritative solver state 仍完整，但每步 render vertex arrays 不再存檔；IMPLEMENT_PLAN §8.1 原要求未因此視為完成，Stage 5 必須另行確認 checkpoint sampling 是否足夠，不足時改用 streaming／binary export 或其它無重複靜態資料的格式。

### Source changes

- 修改 tests/html_test/silk_M.html：加入 V2 state serializers；per-frame stocking 使用 compact dynamic state，derivedCheckpoint 僅於固定 9 indices 產生；schemaVersion=2、captureLayout、derivedCheckpointIndices metadata；下載狀態同時顯示原始 JSON 與 gzip 大小；gzip API 不支援時正確回報 uncompressed Blob byte size。
- 修改 tests/html_test/reference_repeatability.html：保留 V1 reader，加入 V2 metadata、dynamic node layout／length、checkpoint presence／layout／geometry descriptor validation；比較器仍對初始狀態、所有 150 dynamic frames、所有 derived checkpoints 逐欄位比較，不自動建立 tolerance。V1／V2 不可混比。
- 修改 docs/IMPLEMENT_DETAIL.md §10.3，補上 V2 payload layout 及其不滿足「每一步完整 render vertex output」的明確限制。IMPLEMENT_PLAN.md、SILK_REF.md 不修改：前者 acceptance 原文仍作為未解 gate；後者是 authoritative HTML source quick index，本輪 source 未動。

### 遞迴影響與驗證

- 修改前重新讀取 WORK_PROMPT.txt、LAST_WORK_REPORT.md、WORK_STATUS.md、tests/debug.log、tests/compile.log，再讀取 IMPLEMENT_PLAN／IMPLEMENT_DETAIL／SILK_REF、silk_M capture harness、repeatability comparator 及指定 profiler JSON。
- 影響檢查：序列化層只讀取既有 solver／derived arrays；沒有改動被讀取的資料 owner、函式呼叫、運算式、固定步長時計、輸入軌跡、wind、physics、contact、drape constraints、panel separation、normal rebuild、hem-facing 或 edge-shadow update。原始 silk.html 及所有 native source／shader／build／ABI 不變。
- V8 Function parser：capture harness 和 comparator script PASS。Mock patch tests 驗證 8 dynamic floats/node、7 derived floats/node／copy、null patch empty arrays。Synthetic capture tests 驗證 ordinary／rise V2、V1 backward compatibility、150-frame／9-checkpoint layout、缺 checkpoint／損壞 initial／missing metadata rejection、同 schema metadata compatibility；另修正 comparator 的 geometryKeys scope bug 後重跑全套通過。
- GitHub update commits：capture harness 最終提交 896da4445808f39a6a2ee602dc65cf51638bb317（blob fff5465388da7a355a69bed778f33e6272b17263）；comparator 最終提交 224daf7e2d69422a58d6686b5ee597acbc6b3783（blob e605855d0ac25b982659868ccf81f57237439afc）。初版 V2／七點 checkpoint commits 已由上述最終提交 supersede。
- 尚未進行目標 Chrome capture、實際 gzip size／File System Access 寫檔、Windows/UCRT64 build、native regression、D3D11 runtime 或 real-GPU 測試。沒有建立新 profiler／oracle files。所有人工 log 保留原樣。

### 最新使用者指定 profiler JSON（僅效能資料）

- [ordinary JSON](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797859895166.json)：274 rendered frames／1,352 fixed steps；callback mean 87.918 ms；skirtStep 26.779 ms、skirtFlush 30.364 ms、hem-facing child 14.545 ms；GPU sceneRender 29.778 ms、yarnShadow 4.266 ms。
- [rise JSON](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797859963705.json)：321 rendered frames／1,574 fixed steps；callback mean 82.913 ms；skirtStep 26.995 ms、skirtFlush 31.386 ms、hem-facing child 15.010 ms；GPU sceneRender 28.597 ms、yarnShadow 3.204 ms。
- 兩份均為 30 秒 unscripted profiler capture，互動分布不同，並非 matched A/B 或 correctness oracle；skirtConstraints、hem-facing 等為 parent scopes 的 nested child，不得相加。


## 66. 2026-12-21 修正 ordinary／rise V2 reference 的 initial wind-state nondeterminism

### 使用者提供的比較結果

- [ordinary_diff.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/ordinary_diff.txt)：5,879 numeric fields、11,657,016 numeric values；11,656,629 exact values、11,599,571 typed-array bitwise-equal elements；只有 6 個欄位不同，結構／非數值差異為 0。
- [rise_diff.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/rise_diff.txt)：5,878 numeric fields、14,951,040 numeric values；14,950,551 exact values、14,841,780 typed-array bitwise-equal elements；只有 6 個欄位不同，結構／非數值差異為 0。
- 兩種 scenario 的六個差異欄位完全相同，且全部限定在 `initial.drape`：`lastGust`、`windX`、`windZ`、`airSpeed`、`flowDelay`、`exposure`。沒有任何 150-step frame 的結構／數值差異，也沒有其他 initial 欄位差異。這些結果尚未套 tolerance，不能據此宣稱 Stage 5 完成。

### 根因與來源核對

- 對照本 branch authoritative `silk.html` 的 skirt `updateAir()`、`step()` 與 `reset()`，並核對 `docs/SILK_REF.md` §14.8。`reset()` 只回復 `pos`／`prev`、`awake`、`dirty`、`pinch`；不重設 wind direction、gust cycle 或 wind arrays。`step()` 則在每個 substep 一開始，以傳入的 `windTime`／`windStrength` 呼叫 `updateAir()`。
- test harness 先 `repair()`／選擇 hit／建立 patch，然後保存 `drape.captureState(true)`；當時第一個明確 `fixedWindTimeSeconds=(i+1)/90` 尚未送入 `drape.step()`。因一般 RAF 在頁面載入至 capture 前已運作，initial snapshot 的 wind-derived 欄位會殘留 ambient display-clock cycle。
- 這與 solver trajectory 無關：使用者 diff 將六項差異全部定位於 initial state，且其他初始資料與完整 150-step dynamic state 均相同。沒有證據支持對這些欄位或其他 solver fields 套用 tolerance。

### 修改

- `tests/html_test/silk_M.html`（commit `4a7fc2fc03705e0d58265a380078bd2f1aa6700e`，blob `0906c79a7b2f683b8c5ce8a08b33009eb4260fe4`）：在 test-only drape API 增加 `prepareReferenceWind(time, strength)`，其唯一工作為呼叫既有 `updateAir()`。capture 在保存 initial state 前，以 `STEP_SECONDS`、`strength=1` 預先計算 wind direction／gust cycle／wind arrays；加入 `lastGust` 與三個 wind-array 長度檢查。initial snapshot 改為保存這次正規化後的 `drape.captureState(true)`。
- V2 metadata 增加 `windInitialization`、`initialWindTimeSeconds`，精確記錄初始化契約。
- `tests/html_test/reference_repeatability.html`（commit `7a76ba2d293c2812898e4dab2f8a631a6049b644`，blob `061d3c4e5cd37def8e9b8939634405210a63702d`）：把兩個欄位加入 compatibility keys；V2 capture 必須明確符合第一個 fixed-step wind baseline。修正前產生、缺少這兩欄的 V2 capture 會被拒絕，避免新舊初始條件混比；V1 reader／格式未改。

### 遞迴影響檢查

- 這次只改 `silk_M.html` 的 test-only Drape wrapper 與 `runCapture()` initial snapshot，以及獨立 comparator 的 metadata validation。`prepareReferenceWind()` 只呼叫原始 `updateAir()`；沒有改 `updateAir()` 公式、`step()`、wind envelope、gravity、Verlet integration、PBD link order、collision、contact deposit、render mapping、`flush()`、derived-data checkpoints、pointer／camera 或正常 RAF clock。
- authoritative `silk.html`、native C／HLSL／CSO／ABI、build scripts、native regression、package 與人工 `tests/compile.log`／`tests/debug.log` 均未修改。沒有使用 `native-d3d11-foundation` source；`IMPLEMENT_PLAN.md`、`SILK_REF.md` 不需改動，因 HTML 原始語意及 Stage 5 acceptance 要求沒有變更。`IMPLEMENT_DETAIL.md` §10.3、`WORK_STATUS.md`、`LAST_WORK_REPORT.md` 已同步說明新 contract。

### 驗證與限制

- 對修改後 `silk_M.html` 的七個 inline scripts 及 comparator script 執行 V8 `Function` syntax parse；均通過。
- 從測試頁抽出實際 `updateAir()`，以相同固定 rest data 執行 synthetic fixture：cold state、先經過其他 wind cycle 的 stale state、及重複的 first-step initialization，在 `time=1/90`、`strength=1` 後的 `windX`／`windZ`／`lastGust`／`airSpeed`／`flowDelay`／`exposure` 全部逐值相同。此為 source-level synthetic check，不是 Chrome／WebGL runtime。
- 尚未執行目標 Chrome ordinary／rise 150-step recapture、實際 gzip／File System Access 寫檔、Windows/UCRT64 Debug／Release build、native regression 或 D3D11 runtime。既有人工 logs 維持原樣，其 PASS 不覆蓋本輪 HTML test-only 修改。
- 下一閘門是以新 V2 harness 對 ordinary／rise 各至少重複 capture，使用 comparator 確認 initial state 與 150-step dynamic states 的 repeatability，再審查 V2 九個 derived checkpoints 是否足以支持 IMPLEMENT_PLAN §8.1 的 every-step render-output acceptance。未完成前不凍結 tolerances、不宣稱 Stage 5 PASS，也不進入 solver／HLSL optimization。

## 67. 2026-12-22 將 HTML reference 擴充為 V3 per-step derived-render JSONL streaming

### 使用者提供的 V2 repeatability 結果

- ordinary_diff.txt：5,879 numeric fields／11,657,016 numeric values 全部數值相同；typed-array bitwise-equal 11,599,955 elements；0 個 differing fields、0 個 structural／non-numeric differences。
- rise_diff.txt：5,878 numeric fields／14,951,040 numeric values 全部數值相同；typed-array bitwise-equal 14,842,266 elements；0 個 differing fields、0 個 structural／non-numeric differences。
- Exact numeric equality 與 typed-array bit equality 是不同統計，不能混稱。兩份結果代表各 scenario 自身的 initial + 150 frames 可重複；不能推論 ordinary 與 rise 互相等價，也不能推論 native equivalence 或 Stage 5 acceptance。

### 問題與設計決定

- 依 IMPLEMENT_PLAN §8.1，CPU HTML reference 必須逐步輸出 solver state、contact、stretch、skirt nodes 及 render vertices。V2 的 solver/contact/drape dynamic state 每步完整保存，但 hosiery patch derived outputs 與 skirt／hem／edge-shadow arrays 僅保留九個 checkpoints，仍缺每一步完整 render-derived outputs。
- 恢復所有 per-step derived arrays 會令單一 JSON report 增大至數百 MB，並把 150 個 frame objects 同時保留在記憶體。採 schemaVersion=3 JSON Lines：一行 header、150 行逐步 frame；每行序列化後即寫入，不建立整份 report aggregate。支援 CompressionStream 時輸出 gzip JSONL，否則輸出純 JSONL。
- 不變更 150-step trajectory、1/90 fixed dt、step 45 release、wind-time contract 或 authoritative update order；V3 的 serialization／file I/O 在每個 animate() callback 返回後、下一 fixed step 開始前進行。

### Source changes

- tests/html_test/silk_M.html（V3 exporter commit b988a86ca47bdc6e90afa45cd711274ef737f4c7，writer hardening commit 44beaabd9d2117c743da3f6ccc0f54c0bf7e2205，static skirt／hem index commit b954f66174c75e4a248a44d416ac0af0e2f9d5d5，最終縮排修正 commit 49509c23c04af66304655b3e011e27446d75b995，最終 blob 4df806c5fdf1e7bdae74519f7c0c418915a53eb6）：
  - 將 reference format 升為 schemaVersion=3，輸出 header metadata captureFormat／captureLayout／derivedFrameCount／derivedCheckpointIndices。
  - 每一步保存兩腿 hosiery cloth position／normal／stretch 與 skin position／normal；stocking patch node／canonical-copy derived outputs；skirt render position／normal；hem-facing position／normal；edge-shadow pixels；並保留原有 stocking、leg pose、reflex、swing、body matrix、contact 與 drape dynamic state。
  - Initial 保存兩腿 cloth／skin static topology、indices、rest／calm pose、restWale／riseWeave、stretch、collider 與 render baseline arrays，並保存 skirt／hem mesh static index buffers。
  - 增加 File System Access writable stream API；逐行 JSON.stringify／UTF-8 encoding／gzip／file write，顯示 raw／stored bytes。CompressionStream 初始化失敗、frame write 失敗會 abort 未完成檔案及清除 directory handle，不把部分資料當完整 capture。
- tests/html_test/reference_repeatability.html（V3 frame validation hardening commit 7a5e1611cf390bb682c46328561e2ada380daa68；static skirt／hem index validation commit c3297656f30d4fb7fc5558b43b940a443c054713，最終 blob b41ea99d473a0985e381e3514daec8b35c59bc88）：
  - 增加 V3 JSONL／gzip streaming read；以 TextDecoder 和逐行 reader 讀 header，再逐對讀取兩份 150-step frame。
  - 驗證 source/test-page SHA、browser／viewport、scenario／pick、clock／wind／input、initial patch／leg topology、每步 dynamic／derived arrays layout／type／length，並檢查 frame 數量及 EOF。
  - 逐欄比較 initial state 及每步 frame numeric／typed arrays。保留 V1／V2 single-JSON reader，並強制同 schema／format 配對，不允許 V1／V2／V3 混比。
  - 修正 V3 frame validator 的錯誤條件，加入 malformed frame early return；synthetic tests 確認舊 V1／V2 validation 仍維持相容。

### 文件與遞迴影響檢查

- IMPLEMENT_DETAIL.md §10.3 更新 V3 schema、payload、stream I/O boundary、V3 comparator 與限制；WORK_STATUS.md 增加 2026-12-22 最新狀態；LAST_WORK_REPORT.md 改為本輪完整報告。IMPLEMENT_PLAN.md 不修改：每步 oracle acceptance 原文沒有變；SILK_REF.md 不修改：authoritative silk.html semantic 沒有變。
- 所有新增資料均由現有 owner 的 arrays／geometry attributes 讀取；沒有重算或改動 cloth／skin／patch／skirt／hem／edge derived algorithms。captureFrame 仍於原始 render callback 完成時取樣；序列化／write 在 callback 返回後、下個 fixed step 前完成。這會增加 capture 的 wall-clock duration，但不改 solver dt、wind time、input sequence 或各 update order。
- 未改 authoritative silk.html、native C／HLSL／CSO／ABI、build/package scripts、native tests、normal RAF／input／camera／renderer 或 manual tests/compile.log／tests/debug.log。沒有使用 native-d3d11-foundation source；本輪任務僅涉及 test-only HTML oracle，沒有把 foundation native source 帶入本 branch。

### 驗證與限制

- V8 syntax parse：modified silk_M.html file-output IIFE、reference-capture IIFE 及 comparator script 均 PASS；read-back source 確認沒有殘留 pendingDownloadData、download retry UI 或 makeDownload path。
- Synthetic validation：V3 header valid fixture 0 errors；derivedFrameCount=149／缺少 skirt index invalid fixtures 均被拒；V3 frame valid fixture 0 errors；錯誤 stocking nodeState length 被拒；V1／V2 historical fixtures 均 0 errors；JSONL reader mock stream 將行分割於不同 chunks，仍正確解析兩行 JSON。另以兩份 151-line JSONL mock files 執行完整 compareJsonLinesFiles 控制流程，完成 header／150 frames validation、paired read 與 EOF；compareNode 使用計數 stub，因此這只驗證 stream／validation control flow，不代表真實 numeric／typed-array comparison。
- Synthetic tests 不會驗證真實 Three.js render arrays、Chrome DOM、CompressionStream／DecompressionStream、FileSystemWritableFileStream 或目標 GPU。此執行環境沒有 browser File System Access／DOM／ReadableStream，故未執行目標 Chrome V3 ordinary／rise capture、實際 gzip/filesystem write、real JSONL compare。
- 沒有執行 Windows/UCRT64 Debug／Release build、native regression、D3D11 runtime 或 GPU profiling。人工 compile/debug logs 未改動，PASS 只屬原紀錄版本；不能拿來當作 V3 browser integration 證據。
- Stage 5 尚未 freeze。需目標 Chrome ordinary／rise 各至少兩份 V3 capture、以 V3 comparator 驗證 repeatability，之後再建立 per-field tolerances、native decoder／comparator 並接入 native regression。完成前不宣稱 Stage 5 acceptance，也不開始 authoritative solver／HLSL optimization。

## 68. 2026-12-22 修正 V3 reference capture 的 nextFrameIndex 未定義錯誤

### 問題與根因

- 使用者回報 `silk_M.html` 顯示 `Capture 失敗：nextFrameIndex is not defined`。
- 檢查 `tests/html_test/silk_M.html` 的 `runCapture(kind)`、`silkReferenceCapture.afterFrame` 及 `animate()` callback。Closure 以 `nextFrameIndex` 計算預期 wind time、建立 frame、遞增 counter，外層 loop 又驗證 counter 與 frame index；但原版沒有任何 lexical declaration。第一個 `afterFrame` 被呼叫時即會觸發 `ReferenceError`，catch block 隨後 abort 尚未完成的 JSONL writer。這是 test harness 的變數 scope defect，不是 authoritative solver／wind／drape 問題。

### Source change

- `tests/html_test/silk_M.html`：在每次 `runCapture()` 設定 `silkReferenceCapture.running=true` 後、進入 capture try block 前，新增 invocation-local `let nextFrameIndex=0`。Callback 與原有 150-step loop 使用同一 closure binding；每次 ordinary／rise capture invocation 都重新初始化，無需共享 global state。Snapshot 完成後才遞增，原有 clock、step count 與 0-based frame index invariants 不變。
- Source commit：`ee898cd3e15cf80da8d830afccec792b64a0980a`；新 blob：`96801a5a608f62ee1410e771b68ebb7c7b476431`。

### 遞迴影響檢查

- 變更只有 test-only JavaScript lexical binding。未修改 `silk.html`、`animate()` solver path、fixed dt、wind time、input trajectory、`physics()`、collision/contact deposit、`drape.step()`／`drape.flush()`、derived data、camera/picking、renderer 或 RAF scheduling。
- JSONL schema/header/frame payload、stream writer／gzip／abort path、File System Access API 及 `reference_repeatability.html` 的 V1／V2／V3 readers／validator／comparator 均未修改。故不需改 `IMPLEMENT_PLAN.md` 或 `SILK_REF.md)：plan acceptance 與 authoritative HTML semantics 沒有變動。
- 本次無 native C／HLSL／ABI 修改；沒有引用或移植 `native-d3d11-foundation` source，因故障完全位於 HTML test harness 的局部變數 scope，native foundation 不提供相關修正依據。
- `tests/compile.log`、`tests/debug.log` 保留原樣；不以既有 native build／runtime logs 宣稱此次 Chrome capture 已通過。

### 驗證與限制

- 修改後 capture IIFE 通過 V8 syntax parse；靜態 scope assertion 確認 `nextFrameIndex` 只有一個 declaration，且在 `afterFrame` closure 前；6 個使用點均位於該 invocation scope。Comparator inline script syntax parse PASS。
- Synthetic callback-loop check 驗證 150 次 clock callback、每次固定一步及 counter invariant，首末 frame index 分別為 0／149，PASS。
- 未執行目標 Chrome DOM／WebGL、CompressionStream、File System Access writable stream 或真實 ordinary／rise JSONL capture/comparison。上述 synthetic／syntax checks 不能替代 browser integration。
- Stage 5 correctness baseline 尚未 freeze：仍須目標 Chrome ordinary／rise 各至少兩份 V3 captures，並由 comparator 證明同 scenario repeatability；其後才能制定 per-field tolerances、native decoder／comparator 並接入 regression。未達此 gate 前不改 authoritative solver 或 HLSL。


## 69. 2026-12-22 V3 static skirt／hem index buffers header correction

### 問題定位
- ordinary 與 rise 的錯誤訊息相同，檢查 comparator 後確認不是 scenario/pick compatibility failure，而是 V3 header schema mismatch：validator 讀取 initial.skirtRenderIndex／initial.hemFacingIndex；capture exporter 卻把兩者放在每個 derivedCheckpoint，initial header 沒有這兩欄。
- V3 derivedCheckpointIndices 是 0–149，兩組 static mesh index buffers 因而重複輸出 150 次。這是 payload 結構問題；不應用放寬 validator 或改成讀第一個 frame 的方式掩蓋。

### 修改
- tests/html_test/silk_M.html commit 2430c2c23a18c46933608c0ddc7a3470be8e732b（blob 31db9445387dd697cc5efb058cd6bb610987cd73）：把 skirtRenderIndex／hemFacingIndex 移入唯一的 initial header；每個 frame 僅保留 per-step skirt／hem positions、normals、stocking／leg derived arrays 與 edge-shadow pixels。meta.staticIndexBufferLayout='initial-header-only' 明示所有權。
- capture status 現明確標示 rawBytes 為未壓縮 UTF-8 JSONL bytes、storedBytes 為實際 gzip/plain bytes。原本數百 MiB 的兩數差距本身是 gzip 壓縮後大小不同，並非檔案截斷證據；仍須真實輸出後獨立 read-back 才能證明完整性。
- tests/html_test/reference_repeatability.html commit 7f939a4ec53c7e1e39cc300706acc1bac11ef2b1（blob dc08de9f7358ad144d29779ce7b4f4302eef35a9）：將 staticIndexBufferLayout 納入 compatibility keys；新增 triangle-index-array validator，核對 Uint16／Uint32 typed-array、index count 為非零且可被 3 整除、對應 position array 為 xyz tuples，並逐一確認 index 小於 vertex count。V3 frame validator 拒絕重複攜帶 skirt／hem static index buffers。
- docs/IMPLEMENT_DETAIL.md §10.3 commit 7fd509fa7e64b5d54127d650e90f461362c2516c（blob b4f65ac719b501d763ed79c6c3b893a7bf2e707b）；docs/WORK_STATUS.md 更新 commit 09b28665d4b20ba1867c44e7f6308a77b04b42b6（blob 8e49a5e21546e384f24fcfa86c7995b3e8d32453）。

### 遞迴影響檢查
- 只調整 test-only serialization ownership、capture metadata/status 與 comparator validation；static index buffers 本來就是 geometry topology，不會隨 fixed step 改變。每一步動態 positions／normals 仍完整保存 150 次，沒有減少 solver step、改變 1/90 clock、wind time、input trajectory、release boundary 或 source update order。
- authoritative silk.html、native C／HLSL／CSO／ABI、build/package scripts、native tests、silk_M_chrome.bat、tests/compile.log、tests/debug.log 均未修改。未使用 native-d3d11-foundation source，因根因只在 HTML V3 schema ownership；IMPLEMENT_PLAN.md／SILK_REF.md 不需改動，acceptance 與 authoritative semantics 均不變。

### 驗證與限制
- V8 syntax parse：silk_M.html 主 app script（405,464 chars）、profiler script（31,504 chars）及 reference_repeatability.html comparator（30,160 chars）均 PASS。
- Source assertions：兩個 static indices 在 initial header 存在、在 frame capture source 不存在；metadata layout 與 raw／stored labels 存在。
- 從 comparator 取出實際 validateCapture()／validateJsonLinesFrame() 及 typed-array helpers 建立 synthetic V3 fixtures：合法 header／frame 0 errors；缺 hem index、out-of-range index、錯誤 static layout 均拒絕；frame 重複包含 static indices 也拒絕。Triangle index helper 對有效 Uint16 triangle list 通過，對 missing／越界／非三角形長度／Float32 index array 拒絕。
- 上述是 source／synthetic checks，不是瀏覽器 integration。此執行環境沒有目標 Chrome／WebGL／File System Access；沒有真的產生 ordinary／rise V3 JSONL(.gz)、驗證 gzip footer、close 後重新讀檔／核對 bytes 或測量修正後檔案大小。沒有執行 Windows/UCRT64 build、native regression 或 D3D11 runtime；人工 logs 沒有修改，且不覆蓋本輪 HTML 變更。
- Stage 5 尚未 freeze。目標 Chrome 仍須 ordinary／rise 各至少兩份新 V3 captures，通過 comparator repeatability 後才可建立 per-field tolerances、native decoder／comparator 並接入 native regression；在此之前不改 authoritative solver／HLSL。


## 70. 2026-12-22 ordinary／rise V3 150-step repeatability 結果

### 結果來源與數值

- 使用者提供並提交的 `tests/html_test/ordinary_diff.txt` 與 `tests/html_test/rise_diff.txt`，均記錄 V3 JSON Lines streaming comparison 完成，範圍為 initial state + 150 frames。
- ordinary：7,777 numeric fields、91,986,453 numeric values；91,986,453 個數值完全相同；typed-array bitwise-equal 91,929,092 elements；0 個 differing fields、0 個 structural／non-numeric differences。
- rise：7,776 numeric fields、102,961,815 numeric values；102,961,815 個數值完全相同；typed-array bitwise-equal 102,852,741 elements；0 個 differing fields、0 個 structural／non-numeric differences。
- Comparator 的 decoded numeric equality 使用 `Object.is`（成對 NaN 也視為相同）；typed-array byte equality 另行計數。比較未使用 tolerance。bitwise count 低於 numeric count 不代表 decoded numeric values 有差異；沒有證據時不推定 byte-level 差異原因。

### 技術判斷

- 兩個 scenario 各自已通過 V3 HTML capture repeatability gate：comparator 對相容 header／initial state、150 個逐步 frame、dynamic／derived typed-array layouts 與完整 EOF 執行 streaming compare，結果沒有 numeric field 或 structural mismatch。
- 這個結果不表示 ordinary 與 rise 相等、不表示 native C 與 HTML 等價、不建立任何 per-field tolerance，也不將 V3 metadata 的 `comparisonReady=false`／`tolerances=null` 改成 accepted。Stage 5 correctness baseline 尚未 freeze。
- GitHub `tests/html_test/` 目前沒有原始 `.jsonl`／`.jsonl.gz` capture pairs，只有兩份 diff 摘要、test page、comparator 與 launcher。Diff 摘要不含各欄原始數值，不能用來建立 native goldens 或 native comparison input。

### 遞迴影響與工作範圍

- 本輪只更新 `WORK_STATUS.md`、`LAST_WORK_REPORT.md`、`WORK_LOG.md` 與 `IMPLEMENT_DETAIL.md` §10.3 的最新狀態說明；沒有修改 `silk_M.html` 或 `reference_repeatability.html`，因兩份實際 comparator summary 均無 mismatch，沒有由結果支持的 test-page source defect。
- 沒有修改 authoritative `silk.html`、native C／HLSL／CSO／ABI、build／package scripts、native tests、camera／input／solver／renderer 或 manual `tests/compile.log`／`tests/debug.log`。沒有使用 `native-d3d11-foundation` source；目前沒有任何 foundation 實作可取代缺失的原始 V3 captures 或定義本 branch 的 tolerance。
- `IMPLEMENT_PLAN.md` 與 `SILK_REF.md` 不修改：Stage 5 acceptance 及 authoritative HTML semantics 都未改；只更新 Stage 5 的已完成子 gate 狀態。

### 驗證與限制

- GitHub read-back 核實兩份 diff 摘要、V3 capture header 仍標示 `comparisonReady=false`／`tolerances=null`，comparator 也明確拒絕非 capture-only metadata。
- Comparator source read-back 核實：V3 header compatibility check、150 次 paired frame read、每 frame layout validation、extra-frame EOF check；numeric equality 與 typed-array byte equality分開統計。兩份 diff 的 0 mismatch 與 100% numeric exact 結果與 comparator 的成功訊息一致。
- 已核實 repository `tests/html_test/` 目錄未包含原始 paired JSONL／JSONL.GZ；未能由本次 checkout 重新跑 comparator，也未執行 native decoder／comparison。
- 本輪沒有執行 Windows/UCRT64 Debug／Release build、native regression 或 D3D11 runtime；`tests/compile.log`／`tests/debug.log` 保持原樣，其既有 PASS 不涵蓋任何未執行的新 native 測試。

### 下一個 gate

取得並保留 ordinary／rise V3 原始 capture pairs 後，依 V3 schema 建立 native streaming decoder，將 HTML initial、stocking／contact／drape／skirt 及 per-step derived-render fields 映射到 native state，定義有依據的 per-field tolerances，接入 Debug regression。完成此項前不宣稱 Stage 5 freeze，不開始 authoritative solver／HLSL optimization。


## 71. 2026-12-22 將 hosiery physical realism 提升為專案主要目標

### 問題與根因

- 使用者指出專案初衷是以 silk.html 為藍本，進一步改善真實世界褲襪的質感與拉彈模擬；實際文件卻逐漸把 HTML source semantics、逐步 state comparison 與 Stage 5 correctness freeze 設成主目標。
- 檢查 WORK_PROMPT、IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF、HOSIERY_DENIER_AND_RENDERING、src/stocking.c、shaders/hosiery.hlsl 與 silk.html 後，確認這個疑慮有文件與 source 依據：現有 stocking CPU solver 繼承 HTML patch spring／coupling／damping 數值及其 integration／collision path；current hosiery shader 仍有 denier-derived baseDensity=0.966、screen-space knit details 及 hand-authored strip reflection。這些是 legacy heuristics，不是經實物材料量測校準的 constitutive law 或 optical model。
- HOSIERY_DENIER_AND_RENDERING.md 已提供 denier／yarn construction／mechanical／optical measurement 的研究與資料架構，但舊 IMPLEMENT_PLAN 的來源排序將其置於 HTML behavior 之後，且 Stage 5 HTML golden freeze 被寫成 authoritative solver／HLSL 修改前置條件，使研究目標難以真正主導實作。

### 方向修訂

- 將核心目標改為更接近真實 hosiery 的 interactive model：wale／course anisotropy、tensile／biaxial／shear／bending response、hysteresis／recovery、body contact／friction／slip、garment geometry 與分層 optical appearance。
- silk.html 改定位為 scene／geometry／interaction 起點、legacy behavior audit 與 A/B baseline。其 spring constants、solver update order、scalar stretch、collision approximation、denier-to-alpha heuristic 與 hand-authored reflection 不再是物理規範。
- 保留固定產品與互動範圍：黑色 120D、elastic setting 65、預設短裙、既有 camera yaw／pitch、右鍵 camera-basis pan、wheel zoom anchor、nearest-hit picking 與 pointer lifecycle；不擴增手／手套／tear／holes／額外 wardrobe。
- 120D 仍只可直接換算 yarn linear density λ；shell areal density 需要 yarn length per fabric area。elastic=65 仍只是專案設定，沒有資料證明它等於 elastane percentage 或 constitutive coefficient。
- 明確區分 legacy HTML reference、target-model CPU reference、HTML-vs-HTML repeatability、target CPU-vs-candidate numerical consistency、simulation-vs-measured response。這些比較不得再統稱為同一種 equivalence。
- 新模型候選包括 discrete cloth、anisotropic shell／continuum FEM、yarn／loop offline 或 hybrid。沒有實測資料與 prototype 比較前，不鎖定最終方法或假造材料係數。

### 文件修改與提交

- 新增 docs/HOSIERY_PHYSICS_ROADMAP.md，commit d15cfe8b6807f91c128b56c522bf639fd687be98：定義物理目標、legacy baseline 邊界、模型族、SI／材料 schema、drag／contact 分層、實作階段及 acceptance。
- 修改 docs/WORK_PROMPT.txt，commit ebccd7b4ab55f3fdc8e7460dee26ecdfe2d308e9：重新排序權威來源、物理與效能驗證原則，並解除 HTML parity／大型 capture upload 的前置限制。
- 修改 docs/IMPLEMENT_PLAN.md，commit d192d40e420b976c9b7fb0180700d1b9cb5a4356 及 12431a6f48e9ca31ef6b929d6c1cb9591becf874：重寫目的／驗收、權威來源、CPU reference、材質原則、phase table 與 acceptance matrix；Stage 5 legacy HTML oracle 不再阻擋物理模型研發。
- 修改 docs/IMPLEMENT_DETAIL.md，commit e438fedfc3f8c6fabda855566d9c5952ffb9622f 及 84569c9b698e5bf179d6e4cea43fe79af7677360：新增 legacy solver／target-model reference 界線、更新 Plan-to-Detail stage mapping，並把 V1／V2／V3 utility 明確標記為 legacy HTML capture／compatibility 工具。
- 修改 docs/SILK_REF.md，commit 6a483600a0c49371d80ca3b401c145235d7d4c0f：明確標示其為描述性 source audit。
- 修改 docs/WORK_STATUS.md，commit 13238043691e1f0233ef045b9f2fcb66d18d0c89：新增最新物理目標、狀態與下一 gate；過往 Stage 5 記錄保留為歷史決策，不刪除歷史。後續 commit 亦將 V3 repeatability 區塊明確改標為歷史測試紀錄。
- 後續文件一致性修訂：docs/IMPLEMENT_PLAN.md commit 0ae51b4b257fe3db4006898b091381d6ce815719（明確區分 legacy solver ownership 與 target model）；docs/SILK_REF.md source snapshot wording 修訂；docs/LAST_WORK_REPORT.md commit c3e6902ea08f24df2cf70a2d847a3ebf0e6b1f33。
- 本次 source edits 只限上述規格文件；未修改 src/*.c、shaders/*.hlsl、silk.html、tests/html_test harness、ABI、CSO、build scripts 或 test logs。

### 遞迴影響檢查

- WORK_PROMPT 的優先順序現在引用 HOSIERY_PHYSICS_ROADMAP 與 HOSIERY_DENIER_AND_RENDERING；HTML source 仍須閱讀以理解實際行為與 side effects，但不得再覆蓋物理模型目標。
- IMPLEMENT_PLAN 的 §1／§2／§4／§8／§9／§12／§13 已將驗收分成 scene／interaction、mechanical、optical、numerical、performance、legacy compatibility 等獨立軌道；既有 camera／pointer invariants、UCRT／D3D11.1、resource ownership、CPU/GPU synchronization 與 shader optimization official-document gate 保留。
- IMPLEMENT_DETAIL 的 §0.5 和 §4.6 保留現有 source solver 的具體函式／數值契約，但將其降為 legacy baseline；新 target model 必須另立 state、material schema、CPU reference 與 tests。§10.3 的歷史 V3 schema／comparator 不刪除，只改變其現行驗收定位。
- SILK_REF 保留完整 HTML formulas 與 source mappings，方便追溯，但新增聲明避免新工程師將描述性 source audit 誤讀成 physics requirements。
- WORK_STATUS／WORK_LOG 保留既有 V3 repeatability evidence、build/debug records 與歷史 Stage 5 計畫；新增最新決策說明其不再是新 constitutive model 的 gate。既有 ordinary／rise V3 exact numeric repeatability 結果不作廢，但也不升格為 physical validation。
- HOSIERY_DENIER_AND_RENDERING.md 未改動，避免複製其研究內容；新 roadmap 引用該文件的既有 metadata／測量架構。
- 未改變既有 source behavior，因此無需聲稱或要求 build／runtime PASS；後續新增物理 solver 才需要新增相應數值、材料及整合 regression。

### 驗證與未執行項目

- 已透過 GitHub connector 讀取並更新各文件，回讀 roadmap、WORK_PROMPT、IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF、WORK_STATUS、WORK_LOG 與 LAST_WORK_REPORT，檢查 source authority、legacy gate、target CPU reference 與文件連結是否互相矛盾。
- 沒有本地 checkout；沒有在本輪執行 Windows/UCRT64 Debug／Release build、math/jobs/wool test、Win32 replay、D3D11 runtime、real-GPU pixel comparison 或實物材料測量。
- tests/compile.log blob 719fb9f278359bffe9006a879761d7eaa61cffe0 與 tests/debug.log blob 293005da7893718b6d3e8a5f89fb5bc36c4f1bcd 保持原樣。其既有測試 PASS 只適用其記錄的 source revision／測試範圍；本次文件修改沒有新增測試證據。
- 尚未選定 constitutive model、取得樣本或 fit 物理參數。下一 gate 是材料 metadata／measurement protocol 與 prototype comparison，不是上傳原始 HTML capture pairs。



## 2026-12-22：外裙面獨立拖拉與 hosiery microfacet candidate

### Source commits

- 86f63a77889e0f95651869a4539ae6b33d13e6a8 — feat: add independent outer-skirt drag interaction
- ce61164e4d26e4ac433b045644116b3c48159599 — feat: use anisotropic microfacet highlights for hosiery
- 7d2f9bc798ac25d696dbc828b0536c1f2ab825dd — fix: normalize anisotropic GGX distribution by pi

### Direct skirt drag

最新明確需求要求優先處理裙料拉扯，因此先前文件中「裙面永遠 CONSUMED／skirt grabbing 不在 scope」由本次需求覆寫，但只開放可見外裙面。新增 SilkSkirtDrag 作獨立短生命週期 input owner；picker hit 必須為 BLOCKED＋SKIRT，並驗證 live triangle、vertex indices、barycentric sum 與 render-to-simulation mapping。pin set 由 mapped anchor 周圍 movable simulation nodes 建立；使用 source interaction-derived kernel（radius 0.11 m、0.62·exp(−d²/0.0048)，nearest fallback 0.70），不得把它們解讀成真實 fabric mechanics coefficients。

Pointer update 以 camera-facing plane intersection 計算 target，clamp 0.78 m，depth offset 為 min(0.30 m,0.48×bounded displacement)，再轉 body-local。Fixed step 將 pin projection 放在每輪 edge sweep 後、hull collision 前。active drag 保持 solver awake；release frees allocated pins 並保持既有 settle path。Legacy silk_skirt_step_cpu_reference 保留為 drag=NULL wrapper。

Win32 新增獨立 SKIRT_DRAG left owner；既有 STOCKING_DRAG／CAMERA_ORBIT／PAN owner contract 不合併。Outer skirt hit 成功建立 pin 後才 promotion；waistband／hem-facing 保持 CONSUMED。Button-up、capture/focus cancel、resize、close/destroy 與 main shutdown 共用 cleanup。Picker 仍 nearest-hit，不新增穿透行為或 BVH。新增 silk_test_skirt_direct_drag 檢查 synthetic triangle、非有限 barycentric rejection、pin owner、deterministic nonzero target、solver movement 與 release cleanup；pointer-state regression 增加新 owner 與 dispatch cases。

### Hosiery specular candidate

Shader 將三個 hand-authored Gaussian strips 換為 provisional anisotropic GGX dielectric microfacet lobe，使用 wale/course tangent axes、Smith masking-shadowing lambda term 與 Schlick Fresnel；兩組方向光仍為 approximate scene-light inputs，而非 area-light integral。F0=0.04、roughness axes 0.34／0.48 均未由本專案樣本量測。初次公式覆核發現原 silkTau 定義為 2π，故 NDF normalization 改為 0.5*silkTau=π。Knit detail 的 footprint resolve 現在套用到 knit、filament、slub、wale 四個輸出 channel；使用 pixel-shader derivatives，不搬入 VS／CS。Constant-buffer ABI、shader entrypoint、legacy alpha coverage 與 yarn shadow pipeline 未變。

### Recursive impact review

- 舊 skirt solver public API 保持 source compatibility；new API extends step only through separate function and optional drag pointer.
- Win32 production move dispatcher and math regression calls updated for fourth skirt_drag_is_held parameter；repository-wide call sites reviewed.
- Application shutdown calls pointer cancel before scene destroy，因此 pin allocation 在 simulation teardown 前釋放。
- Input geometry classification uses picker disposition contract: non-stocking visible hit is BLOCKED; only surface SKIRT starts drag. Waistband／hem-facing remain blocked.
- HLSL formula normalization corrected against the existing silkTau=2π constant; no cbuffer or vertex-output ABI changes.
- Related plan/detail/prompt/index/research/status/report/optimization documents updated to remove stale "not implemented" statements and record the provisional/unvalidated state.

### Verification boundary

Source files and relevant call sites were read back from the branch after commits. No target Windows/UCRT compiler, Windows SDK/D3DCompiler, D3D11 runtime, dxc or glslangValidator is available in the current Linux x86_64 environment. No Debug/Release build, make test, SM5 compile, CSO generation, Win32 message replay, FL 11_1 runtime or GPU image comparison was run. The added C regressions are committed but unexecuted, therefore not PASS. Existing compile/debug logs are unchanged and only describe their historical revisions.


## 2026-12-22：實機 hosiery screenshot diagnosis 與 stretch/coverage 解耦

### Evidence

- tests/test_tightsReflex_release1.png（blob 0c52b389b97fb023e9a288fb91c1e781e8f32c80）顯示 close-up tights surface 有規律的高頻明暗。舊 native shader 的 silkKnitDetail 以 U×242／V×660 建立 loop／filament，另加 slub noise、U×157 wale band；pixel shader 再把它們加入 albedo，另有 U×189／V×82 rib contribution。footprint resolve 只在 minification 時降低 pattern，close-up 並不會抹除規律訊號。
- tests/test_tightsReflex_release2.png（blob 5ed230dd20b0e42805b909e34821281554197ced）被使用者指出兩側 tights 存在矩形露膚／細縫。最強 source-level hypothesis 是 patch stretch 改寫 alpha：active stocking patch 只對其 nodes/copies 更新 mesh->stretch；PS 再將 e 映射為 R(e)=1/(1+2.65e)，並經 thin-sheet transform 降低 coverage。
- facing=1、baseDensity=0.966 時，不含 stretched-knit K 項的 legacy sheet coverage 在 e=0／0.25／0.5／1.0 約為 0.966／0.869／0.766／0.604。這是源碼公式的數學推導，不是 screenshot 像素 alpha／真布料數據。由於 stretch 僅出現在 active patch，透明度變化可攜帶 patch 的空間邊界，與矩形形狀吻合。此機制只在 patch 尚存時成立：pointer-up 後仍會經 release-settling 更新 strain，直到 patch park／destroy；完全 idle 的 body-reflex-only frame 不會自行寫入 stretch。截圖檔名中的 release 可能代表 Release build，不能推定它表示 release-settling，因此這是需硬體再驗證的 conditional hypothesis。
- 已檢查 leg skin／hosiery chart 分區、medial saddle cut、rise bridge reserved grid vertices、body-pose 對 skin／hosiery 的同步位移、renderer transparent order、front/back passes。當前證據不足以把該現象歸因於 geometry topology／depth pass；本輪不修改它們。若新 shader 後同位置仍露膚，必須用 skin-only／hosiery-only／depth diagnostics 再分離 mesh coverage 與 depth occlusion。

### Source change

- Commit f35eceb647c5f053bc6d37066c3170bb7dce9a09；shaders/hosiery.hlsl blob 7f70d5daa763abc88e95b62500d0d9f03a4a4663。
- 從 native PS 移除 silkBand、silkHash、silkNoise、silkKnitDetail 與 knit／filament／slub／wale／rib periodic channels；它們不再調制 120D color 或 alpha。
- 移除 stretch retention R(e)、thin-sheet alpha transform、stretched-knit coverage term 與 stretch color tint。alpha 使用原 view-angle baseline；同 facing 下不再因局部 solver stretch 產生 patch-shaped transparency。
- 保留 stretch 作為 restWale／current UV tangent blend 的輸入，讓幾何變形與各向異性 GGX 方向仍可互動；沒有將它解讀為 porosity 或 fabric areal strain。
- 保留 F0=0.04／roughness=(0.34,0.48) 的 provisional GGX、key／edge lights、hemLight／seatContact、CB、entrypoints、input layout、renderer front/back passes；未修改 skirt drag、stocking solver、body pose、geometry、camera／pointer 或 HTML baseline。

### Recursive review

- 移除的 helper 只在 hosiery pixel shader 的 periodic material channels 中使用；read-back 確認無剩餘 HLSL 呼叫。ddx／ddy 仍構成 UV tangent frame；本輪沒有把 derivative 移到非 pixel stage。
- 沒有改 C-side SilkRendererHosieryVertex 欄位、D3D11 input layout、resource slots、constant-buffer packing、CSO assets 或 build scripts。Rise chart varying 仍存在於現有 VS output contract，但 current PS 不再取樣其週期 pattern。
- silk.html 未改動；SILK_REF 的 §4.2／§4.3 現明確分隔 source legacy formula 與 native override。IMPLEMENT_DETAIL §7.10／§7.10.1 更新為目前 native coverage contract。HOSIERY_DENIER_AND_RENDERING 增加 screenshot diagnosis、numerical evidence、source change 與 hardware acceptance gate。
- Previous outer-skirt direct drag and independent pointer owner remain unchanged; reported camera movement and skirt response were not disturbed.

### Verification boundary

- GitHub source read-back 已確認 native shader 不含 silkBand／silkHash／silkNoise／silkKnitDetail、retention／thin-sheet／stretched-knit output path；density expression不讀 input.stretch，GGX entrypoint calls 與原 CB 保留。
- 手算／數值計算確認 legacy stretch mapping 的 coverage 下降幅度。這是 source/formula inspection，不能代替 D3DCompile、SM5 shader execution 或 pixel validation。
- Current environment has no Windows/UCRT build toolchain、Windows SDK／D3DCompiler、D3D11.1 runtime 或使用者 GPU。沒有執行 Debug/Release build、make test、SM5 compile、CSO generation、Win32 replay、GPU compare 或新實機 capture。人工 tests/compile.log／tests/debug.log 未修改，歷史 PASS 不涵蓋本次 HLSL。
- Target-host acceptance：以新 source rebuild Release，在與兩張 release screenshots 相同 zoom/view/light/pose 下重拍；比較規律 pattern 是否消失、patch-shaped skin gaps 是否消失，GGX sheen／相機／裙料拖拉是否仍正常。若 gap 留在原位置，才進一步啟用 geometry/depth diagnostics；不能再以 arbitrary alpha／mesh offset 掩蓋。



## 2026-12-22：skirt drag flush robustness 與 hosiery microstructure recovery

### 最新人工測試基線

- Branch head 開始時為 `6f8339eaaa7458c1cfdf225e910f603195d78b19`。當時 branch 的人工 log 實際 blob 為 `tests/compile.log=a8194da424e09fd4e489a88644a003080a760be8`、`tests/debug.log=8ac9f9cc82b433ec524547b0122c473bdf350eb6`；這與舊 WORK_STATUS 中記載的 blob 不同，已以 branch tree 的實際內容為準更新狀態。
- Debug compile log 記錄 `./scripts/build.sh debug`、math suite 3,272,347 assertions、jobs／wool／Win32 input tests、19 個 SM5.0 shader entries、package 與 PE import audit；未看到 Release build invocation，因此不能宣稱本輪有 Release build。
- Debug runtime log 記錄 D3D11 Feature Level 11_1、shader/material pipeline 初始化及 1,123 frames；在多次 successful stocking／skirt interactions 後，最後一次 skirt drag 於 `silk_skirt_flush_render_mesh(post-substep)` 回傳 E_FAIL，main 隨即 fail-fast shutdown。log 沒有 flush 內部 stage，不能單憑 HRESULT 證明 panel angle 是唯一根因。

### Source diagnosis and changes

- `src/skirt.c`：舊 `silk_skirt_separate_panels` 在六輪 pairwise separation 後以單向 clamp 建立 hem angular order；嚴重局部 inversion 可令後續 bounds 不可滿足。改為 transformed-angle pool-adjacent-violators projection，固定週期端點與最小 gap，將整段序列投影為單調角度。render radial 長度低於 1e-6 時，採用同 vertex 的 rest radial length 作 fallback。Flush 後續各 stage 增加分項 Debug log（panel separation、normals、normal seam、bounds、hem-facing、edge profile），保留其他結構性錯誤的 fail-fast。
- `tests/math_test.c`：`silk_test_skirt_direct_drag` 新增 near-limit repeated pull（8 fixed steps）後 flush，並逐頂點驗證 outer render positions／normals finite，另檢查 hem row unwrapped angular gaps 不小於 0.00065 rad。此 regression source 尚未執行。
- `shaders/hosiery.hlsl`：恢復低振幅 procedural knit／filament／wale diffuse microstructure，頻率暫用 HTML-derived U×242／V×660 與 U×157 basis，amplitude 分別為 1.0%、0.6%、0.4%；使用 pixel-shader `fwidth` footprint attenuation；ordinary／rise chart UV 先 blend 成單一 microUv，再計算一次 microstructure。Microstructure 不進 alpha、solver stretch、normal 或 GGX distribution；不恢復舊 slub noise 與獨立 rib lane。Coverage 仍與 stretch 解耦，GGX 保留。

### Source commits

- `5c6a22de06b620609f07cd911bc9701e76dc5a4b` — skirt hem-order projection、radial fallback、flush stage diagnostics。
- `44655e44f7e2333830e23de6ee0a8de0ce38577f` — flush diagnostic newline formatting。
- `c724e935ce7411d25edba08106d406f8e555285a` — precondition／render mapping failure attribution。
- `caa1a014f8a7f45a939bc3ca7b3a62a27f626af4` — final diagnostic string formatting.
- `8e1a6ae91df3d7a26b0c7742e83efd7ddfde1392` — repeated strong skirt-drag flush regression source。
- `29f8a039ca8288391bc1c2b9d56ba0531e2d91a8` — filtered low-contrast hosiery microstructure recovery。
- `bf0e3d85a1a661cfd8b4d03a8aabce666ffb85af` — intermediate derivative-safe two-field chart blend; superseded by the single-field UV mapping below.
- `5a56d4278ecccaaacc3dc91cb5e6b2dfcb82bfea` — blend ordinary／rise UVs first and evaluate one microstructure field, avoiding phase-overlay and duplicate evaluation.
- `970c0b4dff54b27482328e6f9e7677a5c2046038` — IMPLEMENT_DETAIL 更新。
- `ccdea1be15b02dcc22f73b6954f9f70cd8c197fb` — SILK_REF 更新。
- `98663f54165079e19fa2c270e9b20aed550c2e60` — HOSIERY_DENIER_AND_RENDERING 更新。
- `3e6ba013c7d4d112afbea708879cffafc81950a0`／`846b82b5c4af0735c59280ce7594835fdec73946` — derivative-safe chart blending documentation.
- `9f63442018e1d38851f81ec7605e2cf1e41ada2c` — D3D_11_1_OPT_GUIDE derivative／flow-control constraints and current HOSIERY usage note.
- `af8509e96f84a3b7fd32ce27c15e7032f5a9c4d6` — update the guide for single blended microUv evaluation.

### Recursive impact review

- Skirt changes do not alter simulation node/link topology, PBD edge order, drag owner／pin API、camera／pointer state、rest geometry、waistband ownership、renderer VB ABI 或 index buffers。PAVA 只在 render flush 的 hem-angle ordering 階段工作；simulation positions 與 drag pin target 不變。Radial fallback 僅在 render mapping 幾何退化時使用 rest vertex radial，不改 collision hull 或物理 node state。
- Hosiery change only adds pixel-shader helper／local values. C vertex slots、input layout、128-byte CB、resource slots、VS／PS entrypoints、blend/depth/cull states、GGX function 與 alpha expression unchanged。所有 derivatives remain pixel-shader-only。No HLSL optimization claim is made; D3D_11_1_OPT_GUIDE was read before this shader edit.
- `silk.html` remains unchanged and is used only as legacy source audit. No foundation-branch source was copied.

### Validation boundary

- GitHub read-back was used to confirm changed source and documentation. No local checkout or Windows/UCRT toolchain, D3DCompiler, D3D11.1 runtime or GPU is available in this work environment.
- No Debug/Release build, `make test`, math regression, SM5 compilation, CSO generation, GPU pixel comparison or new hardware screenshot was executed after these source commits. Existing manual logs predate the current changes and do not cover them.
- The skirt angular-order failure is a source-supported root-cause candidate, not yet proven to be the sole cause of the logged E_FAIL. Stage diagnostics should identify any remaining failure in the next Debug log. The main loop still intentionally stops on any unhandled flush failure rather than drawing partially updated mesh.
- Hosiery microstructure coefficients remain provisional. Need a new Release build and same-condition close-up image to assess texture visibility／color uniformity／GGX sheen; no physical 120D calibration is claimed.


### 2026-12-22 additional hosiery tone-source audit

- Read current `shaders/hosiery.hlsl` and the corresponding `SILK_REF.md` / `silk.html` source sections. Uneven tone is not uniquely attributable to texture: periodic knit／filament／wale／rib superposition can produce beat／moire; UV parameterization can change world-space yarn density; rise-chart transition can disagree with the ordinary-UV anisotropic tangent; provisional GGX can amplify normal／wale-axis variation; seatContact／hemLight／skin occlusion／yarn-shadow／transparent pass order can also create local contrast.
- The previous shader change removed both periodic microstructure and stretch-to-alpha retention. The latter can make an active／release-settling solver patch appear as a local rectangular coverage change. Therefore the release2 apparent improvement cannot be attributed to texture removal alone. Current shader keeps view-angle alpha independent of stretch while restoring only low-amplitude diffuse microstructure.
- `docs/HOSIERY_DENIER_AND_RENDERING.md` and `docs/LAST_WORK_REPORT.md` now record these competing hypotheses and a discriminating GPU capture plan: microstructure-only, GGX-only, normal／tangent, alpha-only, then contact／shadow isolation at matched close／mid views.
- `docs/D3D_11_1_OPT_GUIDE` was updated at commits `9f63442018e1d38851f81ec7605e2cf1e41ada2c` and `af8509e96f84a3b7fd32ce27c15e7032f5a9c4d6` with Microsoft Learn references for pixel derivatives and varying flow-control restrictions; current `silkKnitMicrostructure` first blends ordinary／rise chart UVs into one `microUv`, then evaluates a single field; this keeps `fwidth` outside varying flow control while avoiding phase-offset pattern overlay and duplicate field evaluation. This is a correctness constraint, not a performance claim.
- No new screenshot or GPU isolation pass was available; no material calibration or visual pass is claimed.


## 2026-12-22：修正裙子 drag regression 的 cyclic angular-order 判定

### User-reported failure

使用者在目標端執行 `./build/math_test.exe`，回報：

- `tests/math_test.c:3774`：`angle - previous_angle >= 0.00065` 失敗。
- `tests/math_test.c:4664`：`silk_test_skirt_direct_drag(&simulation, &hull)` 因上述 assertion 失敗。

本輪 repository 中的 `tests/compile.log` 仍記錄先前 3,272,347 assertions PASS；`tests/debug.log` 仍記錄之前的 skirt flush E_FAIL。使用者這次提供的獨立 math-test failure 尚未寫入兩份人工 log，故保留原始 logs，不覆寫或把舊 PASS 說成覆蓋本次修改。

### Root cause

- `src/skirt.c::silk_skirt_separate_panels` 的 PAVA 先對 transformed hem-angle control sequence 強制 0.0007 rad 最小間隔。
- 之後 `silk_skirt_separate_panels_column_range` 對每個 render vertex 使用自己的 `y` 計算 `silk_skirt_hull_smoothstep(2.96, seam_y, y)`，再混合該欄 hem angle 與 waist angle。因不同欄位／頂點的 blend weight 不同，最終 render row 的相鄰角差可以小於 0.0007；原測試要求其必須至少 0.00065，錯把 pre-twist control bound 當成 post-twist mesh invariant。
- 原測試以 `while (angle <= previous_angle) angle += TAU` unwrap，會把任何局部倒退也當成週期 seam，因此不是可靠的 cyclic-order test。
- 已回讀同 branch `silk.html` 的 `separatePanels()`：其順序正是六輪 hem pairwise separation／clamp 後，逐欄逐列按 vertex height 將 hem angle 混合至 waist angle，再 radial collide；並沒有宣稱 height-blended render row 保留固定 0.0007 rad gap。此處未將 HTML solver 提升為物理規範，只用它核對既有 render behavior。

### Changes

- `tests/math_test.c::silk_test_skirt_direct_drag`：移除錯誤的固定 0.00065 rad final-row gap 門檻。對唯一的 576 個 hem-row vertices，將相鄰 atan2 difference 只在跨越 ±π branch cut 時加／減 TAU；要求每個 signed cyclic angular step 嚴格大於 0。另檢查最後一個唯一頂點到第一個頂點加 TAU 的 seam gap 嚴格大於 0。這可接受合法的細小正間距，同時拒絕局部逆序與整圈 seam 反轉。
- 若 cyclic ordering failure，測試現在會輸出 column、signed step、前後角度；seam failure 會輸出 seam gap。
- `src/skirt.c` 只新增註解，明確說明 0.0007 rad 是 hem control sequence 的下界，不是經 height-dependent twist 後每一個 render row 的固定 gap。沒有改 PAVA、panel separation、collision、render positions、simulation topology 或 runtime ownership。
- `docs/IMPLEMENT_DETAIL.md` §5.5–5.6 記錄 control gap 與 final-row ordering 的區別；`docs/SILK_REF.md` §14.14.1 更新 skirt source／regression line locators。

### Recursive impact review

- Runtime C behavior unchanged：PBD nodes／links／pin order、drag owner／pin targets、fixed-step transaction、collision hull、height-dependent twist、normal／bounds／hem-facing／edge profile、renderer VB／IB ABI 均未改。
- Test only changes one assertion from a fixed minimum-gap requirement to a cyclic non-crossing invariant; it still runs after the same repeated 8-step near-limit pull and successful render flush.
- No changes to `silk.html`, shaders、build scripts、CSO、camera／Win32 input、hosiery 或 foundation branch source。

### Validation boundary

- GitHub read-back confirms the modified regression, source comment and documents. No Windows/UCRT64 compiler／runtime is available in this environment; I did not execute `scripts/build.sh debug`, `math_test.exe`, jobs／wool／Win32 tests, SM5 compilation or D3D11 runtime.
- Therefore this is a source-level correction to the invalid regression expectation, not a claimed target-side PASS. The corrected cyclic-order regression must be run by the target Debug build before considering the failure closed.
- Stage 5 correctness freeze remains incomplete. This render-mesh regression does not establish full HTML solver parity or physical skirt/hosiery validation; no authoritative solver change is made in this checkpoint.

## 2026-12-22 Native hosiery microstructure LOD／beat correction

Source change `214ee4338c5e768c046327f85976138e869d4346` 調整 `shaders/hosiery.hlsl`：

- 原 native 將單一 `max(fwidth(yarn.x),fwidth(yarn.y))` gate 套用於 knit／filament／wale 全部 channels。原始 `silk.html` 只將 `resolved` 用於 filament；兩個 knit harmonics 各自透過 `band(phase)` 的 phase footprint filter。native 現恢復此分工。
- 移除額外 U×157 wale harmonic，避免它與 U×242／V×660 loop basis 形成第三組不相干週期；rest-wale orientation data 保留給 GGX。
- Filament width 固定為原始 UV profile 0.090；5.5%／3.5% 暫定 microcontrast 僅調制 diffuse dye，不影響 alpha／GGX／其他照明。
- Recursive review 確認沒有更動 geometry UV、rise chart ABI、vertex／constant buffer layout、solver、renderer pass／blend／depth／cull、shadow、contact 或 pointer／camera 路徑。
- 同步文件：`IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`、`SILK_REF.md`、`D3D_11_1_OPT_GUIDE`、`HOSIERY_DENIER_AND_RENDERING.md` 與 `WORK_STATUS.md`。
- 驗證限制：本環境沒有 Windows/UCRT64、D3DCompiler、D3D11 runtime/GPU，沒有執行 SM5 compile、build、CPU suite 或 GPU A/B；未取得新實機 screenshot。source change 不得標示為 build/runtime/visual PASS。


## 2026-12-22：Stage 2 intrinsic hosiery material metric intermediate

### Scope and decision

- 按 WORK_PROMPT 先讀取本輪 work prompt、上一輪 report/status、人工 Debug/Release logs，再以 IMPLEMENT_PLAN Stage 2、IMPLEMENT_DETAIL §2.8、TIGHTS_SHADER_TO_REAL §10–§11、SILK_REF 的 geometry/rise index 對照現有 source。
- 本輪只執行 Stage 2 的可分離交付：將目前 body-conforming hosiery support surface 轉成 per-element intrinsic rest metric intermediate。沒有把 release3 screenshot 的低對比／光澤當成 shader 修改要求；也沒有改 hosiery HLSL/material constants。
- 已確認既有 0.004 model-unit skin gap 是 support-surface clearance，不是 fabric thickness；目前無 model-unit-to-metre scale。U/column、V/row 的 UV parameterization 可支持第一輪 U→course、V→wale 假設，但 material direction 尚未由 knit sample 確認。

### Source changes

- 新增 `src/hosiery_intrinsic.h`、`src/hosiery_intrinsic.c`：以現有兩側 `SilkStockingMesh`、`SilkRiseStitchGraph` 為輸入，逐 indexed triangle 解 UV differential 與 body support tangent，建立 body metric、以 provisional lambda_course/wale midpoint 映射至 intrinsic rest metric，保留 off-diagonal shear、rest area、rest basis tangents、zone ids/blend 及 rise canonical topology。
- 新增 `tools/hosiery_intrinsic_bake.c`：重用 production profile/arch-offset/course-map/stocking/rise builders，輸出 build-only `build/hosiery/intrinsic_rest_v1.bin`；不包含 solve contact、gravity、shell force 或 worn state。
- 新增 `tests/hosiery_intrinsic_test.c`：檢查實際 production builder 建 mesh 的 source path（目標端待執行）、triangle metric、area、zone、rise copies、deterministic write、hash mismatch 和 CRC corruption。
- Makefile 新增獨立 host-tool/test source set；`make test` 建置 bake tool、asset 與 regression；一般 `all/package` 不依賴 Stage 2 中介工具，且不把 asset 複製到 `dist/`。主 app `SOURCES` 未新增該模組。

### Binary/data contract

- Magic `SILKIM1\0`、schema 1、92-byte little-endian header；欄位明確序列化，不直接寫 C struct padding。
- Header 保存 payload size、geometry hash、preset hash、各 chart/element/rise counts、CRC32、unit-scale marker 0（UNKNOWN）與 flags（unknown unit、U/course+V/wale provisional、visual priors、support geometry）。
- Geometry/preset provenance 使用 FNV-1a64；它不是 cryptographic hash。CRC32 只用於 accidental corruption detection。
- Payload includes zone range/provenance、UV/rise ids、triangles、canonical rise nodes/copies/adjacency/faces、per-triangle metric/tangents/area. Writer 使用 temp file、flush/close、schema/hash/length/CRC validation、read-back byte compare，成功後 atomic rename。

### Recursive impact review

- 未改動目前 app runtime、scene build ownership、`SilkStockingMesh` layout、`SilkRiseStitchGraph` ABI、body pose bind order、stocking/skirt simulation、pointer/camera、renderer dynamic VB、D3D11 resources/passes、HLSL shaders、textures、CSO ABI 或 transparency/shadow/contact pipeline。
- 新模組只讀 support mesh／graph，不回寫其 positions/normals/UV/indices；沒有改 geometry builder output 或現有 test expectations。
- Test target 與 app package graph 分離；未將未消費的 asset 引入 Release deployment。未改任何人工 test log、screenshot、HTML source 或 foundation branch。

### Validation and limitations

- 較早的 intermediate snapshot 曾在隔離 synthetic/stub geometry harness 的 C11 strict-warning compile 與 64 assertions test 下通過；其後加入 allocation-overflow guards 與獨立重建 geometry 的 determinism regression，最後變更未再以該 harness 重跑。此 harness 只使用合成 input，不驗證本專案 129×141 support charts、mask transition 或 rise faces。
- 本環境無目標 MSYS2 UCRT64／MinGW-w64、D3DCompiler、D3D11.1 runtime/GPU；production `make test`、Debug/Release app build、SM5 compile、D3D11 run、GPU A/B 均未執行。專用 regression 對 production geometry 的 degenerate indexed triangles 相容性仍 pending，故不把 source integration 說成 target PASS。
- 既有 `tests/compile.log` 與 `tests/debug.log` 只代表較早基線，不含本輪新增 module/test；保持原樣。
- Stage 3 的 quasi-static anisotropic shell/contact/gravity/seam/rise equilibrium、`worn_rest_v1.bin` schema/loader、runtime initialization order integration 和 Stage 4 incremental solver 均未實作。Stage 2 metric file 不能冒充 worn equilibrium。


## 2026-12-22：Fix intrinsic bake/test unresolved jobs symbol

### Diagnosis

- 使用者提供的 UCRT64 linker output 指向 tests/hosiery_intrinsic_test.c + src/hosiery_intrinsic.c + src/geometry.c + src/profile.c + src/math.c，linker 無法解析 silk_jobs_parallel_for。
- src/geometry.c include jobs.h，silk_geometry_build_leg_colliders 定義中會直接呼叫 silk_jobs_parallel_for。一般 app、math_test 與 win32_input_test 的 source lists 都包含 src/jobs.c；上一輪新加的 HOSE_INTRINSIC_SOURCES 沒有包含它。
- 這是 translation-unit link dependency，不是 intrinsic test 實際呼叫 leg-collider builder 的證據。由於獨立 test/bake targets 沒有 function-section garbage collection，整個 geometry.c object 被連入時仍須解析該 external symbol。

### Change

- Makefile HOSE_INTRINSIC_SOURCES 增加 src/jobs.c。
- Makefile HOSE_INTRINSIC_HEADERS 增加 src/jobs.h。
- Bake 與 test rules 共用這兩個變數，因此兩個獨立 executable 都會 link jobs implementation；保留既有 -lkernel32 -lm。參照原有 jobs_test.exe 規則，亦是 tests/jobs_test.c + src/jobs.c + -lkernel32。
- 沒有呼叫 silk_jobs_init：目前 bake/test 不建立 leg colliders或其他平行 job work。若未來 geometry builder 呼叫 parallel_for 而 pool 未初始化，jobs API 明定 caller-thread fallback，仍維持正確同步語意。

### Recursive impact review

- 修改僅限 Makefile source/header lists 與相應 IMPLEMENT_DETAIL／WORK_STATUS／WORK_LOG／LAST_WORK_REPORT 記錄。
- src/geometry.c、src/jobs.c、src/jobs.h、hosiery intrinsic source/test、app source list、runtime scene lifecycle、worker initialization/shutdown、renderer、shader、asset schema 均不修改。
- 兩個 intrinsic targets 都使用 shared source list，因此不會只修測試 executable 而讓下一個 bake executable 再出現相同 undefined reference。
- 普通 all/package 不依賴 intrinsic targets；jobs.c 只進這兩個 test/build utilities，不改 app runtime ownership。
- tests/compile.log 與 tests/debug.log 保持原樣，沒有偽造新的人工測試紀錄。

### Validation boundary

- 已核對 geometry.c 唯一 jobs API external reference 為 silk_jobs_parallel_for；src/jobs.c 定義該 API，src/jobs.h 提供 declaration。
- 已核對 Makefile 兩個 intrinsic recipes 均展開同一 HOSE_INTRINSIC_SOURCES，且 headers dependency 同步包含 jobs.h。
- 既有人工 compile.log 已有 jobs_test.exe 使用 src/jobs.c -lkernel32 並通過 jobs regression 的紀錄；但該 log 尚未包含本輪新 intrinsic target。
- 此容器未安裝 x86_64-w64-mingw32-gcc／MSYS2 UCRT64，不能在此重跑使用者的 Windows linker。修正已 source-integrated，target-side scripts/build.sh debug、完整 make test、Debug app/runtime 均 pending，不能宣稱 PASS。


## 2026-12-22：Split hosiery intrinsic bake failure diagnostics

### Source diagnosis

- 原 bake CLI 將 profile initialization、arch-offset preparation、course-map preparation、兩側 stocking mesh、rise graph、intrinsic metric build、write 與 final file validation 放在同一個短路 OR chain。所有失敗都只顯示同一行 `metric bake failed`，無法辨識第一個失敗步驟。
- `silk_hosiery_intrinsic_build()` 對 invalid input、allocation、vertex/index、triangle UV differential、body/rest metric、rise records 與 final validation 多處直接回傳 0／goto cleanup，沒有保留 failure cause。
- `silk_hosiery_intrinsic_build_element()` 會拒絕 `fabs(determinant_uv) <= 1.0e-12`、非正 definite／過小 rest-metric determinant（`<= 1.0e-18`）、無效 rest area 及 non-finite tangent。production 129×141 chart 是否實際觸發這些條件尚未驗證；不能把它當作本次 root cause。
- CLI 原字串稱所有失敗都發生在 asset publication 前，但 source 顯示 writer 在 temporary file read-back 後會 atomic rename；CLI 的 final validation 是 rename 後執行。故 final validation failure 可能已發布／取代 output asset，舊訊息不精確。

### Source changes

- `src/hosiery_intrinsic.h`：新增 `SilkHosieryIntrinsicFailureCode` 與 `SilkHosieryIntrinsicDiagnostic`，公開 diagnostic reset、failure-name 及 `silk_hosiery_intrinsic_build_ex()`。
- `src/hosiery_intrinsic.c`：將 build validation 分類為 argument／destination、mesh／rise metadata、count overflow、allocation、vertex、index、triangle element、rise node/copy/adjacency/face 與 final validation failure。element diagnostic 保存 chart index、element index、vertex triplet、UV determinant、body/rest metric、rest-metric determinant、rest area 及 centroid y。
- 舊 `silk_hosiery_intrinsic_build()` 保留為 wrapper，轉呼叫 `silk_hosiery_intrinsic_build_ex(..., NULL)`；既有使用者不需更改。
- `tools/hosiery_intrinsic_bake.c`：每個 top-level build stage 輸出 begin／ok／failed；成功建立 mesh／rise graph 後輸出 counts。intrinsic build failure 額外輸出 code、chart、item、vertices 與 metric intermediates。asset write/publish 與 published-asset validation 各自成為獨立 stage。
- `tests/hosiery_intrinsic_test.c`：新增獨立 copied-UV fixture，刻意令首個 triangle 的三個 UV 重合，測試 build_ex 回報 UV-degenerate 及正確 chart／element／vertex indices；原 repeat-build 仍使用舊 wrapper。
- `docs/IMPLEMENT_DETAIL.md`、`docs/WORK_STATUS.md`、`docs/LAST_WORK_REPORT.md` 同步記錄 diagnostics 與驗證界線。

### Recursive impact review

- intrinsic metric equations、zone sample、`1.0e-12` UV determinant threshold、`1.0e-18` rest metric determinant threshold、rest area／finite checks 均未改；沒有跳過 triangle 或放寬 acceptance。
- binary schema/version、92-byte header、payload field order、hash／CRC、temporary write、read-back validation、atomic rename 均未改。
- 沒有更動 `geometry.c` 的 profile/mesh/rise builders、geometry layouts、runtime owner、solver、renderer、HLSL、D3D resource／pass、Makefile source set 或 app package graph。
- 新的 test fixture 只改獨立配置的 UV copy，不寫回 production mesh。現有 `silk_hosiery_intrinsic_build()` caller compatibility 由 wrapper 保留。
- GitHub read-back 確認修改只落在 intrinsic header/source、bake tool、intrinsic test 與文件。

### Validation boundary and next action

- 本環境沒有 Windows／MSYS2 UCRT64 target compiler/runtime；沒有編譯或執行新 source，也沒有執行 bake／`make test`。不能標示 build、regression 或 runtime PASS。
- 沒有讀取或依據舊的 compile/debug logs，亦未更新這些 logs。
- 根因仍待目標機輸出確認。下一步在 Windows／UCRT64 執行 `make build/hosiery/intrinsic_rest_v1.bin`，保留完整 console output。若停在 `intrinsic-metric-build`，diagnostic 會指出 triangle 或 record；若停在 geometry/rise 或 asset stage，下一輪再針對該 stage 加細，不先修改其演算法。


## 2026-12-22：Add failure localization to intrinsic final validation

- 原 build diagnostics 對 `silk_hosiery_intrinsic_validate()` 只能回報通用 final-validation failure。新增 `silk_hosiery_intrinsic_validate_ex()`，逐一區分 rest metadata、zone、chart metadata、vertex、index、element vertex mapping、element fields、element metric consistency、rise node/copy/adjacency/face。
- 舊 `silk_hosiery_intrinsic_validate()` 保留為 wrapper；build_ex 改呼叫 validate_ex，將 validation diagnostic 原樣交給 CLI。
- CLI 亦輸出 validation element field／metric failure 的 vertex triplet 與 metric intermediates。
- Regression 在有效 rest asset 上暫時將 copied rest element 的 `metric_uu` 設為 0，檢查 validator 回報 chart 0／element 0／element-field-invalid，再還原原值並確認 validate_ex 成功；沒有寫入 asset 或改動 production mesh。
- Recursive review：所有原 validation predicates、tolerances、iteration order 及 return semantics 保持一致；只把原本的 return 0 分類。Binary schema、serializer、geometry builders、solver、renderer 與 runtime 不變。
- 目標 UCRT64 build／bake／make test 仍未執行，新增 regression 未驗證；不可將 diagnostics source integration 稱為 root-cause fix 或 PASS。

## 2026-12-22：Fix first rise-bridge UV singularity and stale triangle diagnostics

### Root-cause reconstruction

- 使用者提供的 failure 為 chart 0 / item 34176 / vertices (15947,15818,14916)，UV determinant=0。
- Leg grid stride 為 129；vertex ids 解碼為 (row 123,col 80)、(row 122,col 80)、(row 115,col 81)。Grid builder 在 rise bridge 前恰好輸出 34,176 個 triangles，因此 item 34176 是第一個新增 bridge triangle。
- Rise station count=51。station 0..8 使用固定 saddle angle；對 left chart 它們都 round 到 col 80，故 station 0 與 station 1 的 U 都是 80/128。第一個 bridge band 的 station_index=0 原 seam_u 亦等於 stations[0].u，第三個 vertex 的 U 仍相同；三個 UV 共線，determinant 精確為 0。right chart 具有對稱的同類端點 singularity。
- 因此這不是 profile、body support metric 或 rise graph build failure，也不是浮點 rounding noise；問題是 bridge endpoint UV mapping 未為第一個 face 保留第二個材料座標維度。

### Geometry correction

- src/geometry.c：對 station_index=0，將 seam target 從 interpolation endpoint 移至第一個 seam interval 的 midpoint；其餘 station mapping 不變。
- 修正只改兩側 rise bridge 的首 station UV（每側 8 個 band vertices）。不改 vertex／index count、position、normal、index order、triangle winding、rise graph 或 solver input topology；沒有刪 face 或放寬 metric determinant guard。
- 以 source 中相同的 128×140 grid mask、station rounding、51 stations、8 bands、index order 和 UV interpolation 作獨立數值枚舉：兩側各有 34,976 triangles；修正後零個 UV determinant <=1e-12、零個 negative determinant，minimum absolute determinant 約 2.232142857e-6，UV range 仍為 [0,1]。這是公式／索引層 numerical check，不能代替 UCRT64 C regression。
- Geometry hash includes UV values，故新生成的 intrinsic asset 會得到新的 geometry provenance hash；asset schema、payload layout、CRC、writer 與 atomic rename 不變。

### Diagnostic correctness correction

- 使用者輸出同時包含 item 34176 的 uv_det=0 及非零 body/rest metric、rest_area、centroid_y。source execution order 顯示 UV-degenerate guard 位於 body/rest metric assignment 之前；diagnostic 原本只在整個 build 開始時 reset，所以這些非零欄位實際殘留自前一個成功元素 item 34175，不屬於 item 34176。
- SilkHosieryIntrinsicDiagnostic 新增 UV deltas、三個 vertex positions／UVs 與 3D support triangle area。每個 element build 開始時把尚未計算的 diagnostic values 設為 NaN，於 UV guard 前填入當前 triangle geometry；CLI 對 UV failure 明確輸出 metrics not evaluated。這修正診斷資料所有權，不更改 metric algorithm。
- tests/hosiery_intrinsic_test.c 的 synthetic degenerate-UV regression 新增 assertions，檢查 diagnostic UVs／determinant 對應當前失敗 triangle，且尚未計算的 body/rest metric 為 NaN。

### Recursive impact review

- Runtime mesh positions／normals、render／simulation indices、triangle count／winding、rest_wale、rise stitch node/copy/adjacency/face mapping 與 solver geometry 均不變。
- 唯一可見資料變化為 bridge 首 station 每側 8 個 UV pairs； hosiery shader 的局部 material-coordinate sampling 會因此變更。這是讓 bridge chart 有非退化材料座標，不是 texture/material prior calibration。
- Intrinsic metric values 及 geometry hash 會依修正 UV 重新生成；SILKIM1 schema v1、92-byte header、payload field order、version、hash/CRC algorithms、atomic publication semantics 未改。
- Diagnostic struct 是 tool/test 的 transient API，不屬於 persisted SilkHosieryIntrinsicRest，故不改 asset ABI。舊 build/validate APIs 均保留。
- 未更動 silk.html 或 SILK_REF；該文件仍記錄 legacy HTML source，而本輪是 native geometry chart correction。未更動 HLSL、renderer、D3D resources、Makefile source lists 或 package graph。

### Validation boundary

- GitHub read-back 核對 geometry UV correction、diagnostic reset/data fill、CLI output 與 regression assertions。
- Source-formula numerical enumeration covered both side charts and all grid/bridge triangles as described above。尚未在 Windows／MSYS2 UCRT64 編譯或執行 production C，未執行 scripts/build.sh debug、make test、Debug runtime 或實機 rendering。
- 本次不以舊 compile.log/debug.log 作為本輪 source 的驗證依據；使用者提供的即時 console output 是 root-cause evidence。
- Next target-side gate：在 MSYS2 UCRT64 執行 bash scripts/build.sh debug，確認完整 regression、intrinsic bake、package 與 verify。Stage 2 仍須等該輪結果後才能標示 PASS。

## 2026-12-22：Regress positive signed UV orientation for all production triangles

- `tests/hosiery_intrinsic_test.c` 的 production geometry element loop 現逐一從已建構 `SilkHosieryIntrinsicVertex` 取三角形 UV，計算 signed determinant，要求每個 triangle 均大於 `1.0e-12`。這比既有正定 metric／abs determinant 驗證更嚴格，會捕捉非退化但 orientation 反轉的 UV chart。
- 此 assertion 涵蓋 base grid 與兩側 rise bridge 全部元素；source-formula enumeration 已確認修正後全部 signed determinant 為正。Regression source 尚未在 UCRT64 執行，故仍是 pending assertion。
- 新 source commit：`ba85b80ebaf189e321f17bd7f161ee3259d1c461`。IMPLEMENT_DETAIL／WORK_STATUS 已同步。
- 影響範圍僅限 build-time regression；不更動 runtime、metric builder、asset schema、geometry 或 shader。


## 2026-12-22：Separate rise-bridge support degeneracy from rest-metric failure

### Root-cause localization from supplied output and source

- The supplied failure is left chart element 34176 with indices (15947, 15818, 14916). Its UV determinant is nonzero (2.2322077839476151e-6), but its 3D support area is only 1.1117138507797809e-19; p0 and p2 have the same y/z coordinates and x values differing only at roughly 1e-17.
- With grid stride 129, those indices decode to (row 123,column 80), (row 122,column 80), and (row 115,column 81). The production mesh contains 34,176 base-chart triangles before the appended rise bridge; item 34176 is therefore the first rise-bridge triangle. Each bridge band has 100 triangles (51 stations, 50 intervals, 2 triangles per interval).
- The bridge builder copies each station edge position into a reserved grid slot, then applies a blend-dependent x scale and normal/bow offset. The supplied coordinates show the first copied point is effectively coincident with its source endpoint. The exact contribution of station width, bow, normal and float rounding still needs a target-side diagnostic; do not assume a particular one without the next output.
- From the supplied body metric components, det(G_body) = guu*gvv-guv^2 evaluates to approximately -4.656612873077393e-10, and the scale-free relative determinant is approximately -3.7649719370065618e-16. The body metric is already non-positive-definite before zone priors are sampled. The original code 20 was reported later by the rest-metric determinant guard. rest_area=nan is expected because execution returned before rest area was evaluated, not a separate rest-area failure.

### Source changes

- src/hosiery_intrinsic.h: appended failure code 40 ELEMENT_BODY_METRIC_NOT_POSITIVE_DEFINITE without renumbering the existing 0–39 codes. Extended only the transient diagnostic structure with edge lengths, dimensionless support-triangle quality, body determinant/relative determinant, zone bracket/blend and lambda values.
- src/hosiery_intrinsic.c: calculate AB/BC/CA lengths and support quality; calculate det(G_body) after checking finite positive diagonal entries; classify non-finite or non-positive body determinant before zone sampling. This uses the exact sign test (<= 0) and introduces no epsilon threshold. Existing UV and rest-metric thresholds and all material metric equations remain unchanged. Diagnostic reset initializes the new not-yet-evaluated fields to NaN.
- tools/hosiery_intrinsic_bake.c: print geometric quality/edge lengths, body metric determinant and relative determinant, zone/rest-metric evaluation state, grid row/column coordinates, and rise-bridge band/station interval/triangle half. Code 40 is handled by the element diagnostic printer.
- tests/hosiery_intrinsic_diagnostic_test.c: added a temporary production-geometry regression for the known first rise-bridge element. It asserts that the same triangle is localized as non-positive-definite and that zone/rest-area fields remain unevaluated.
- Makefile: the diagnostic regression executable is a prerequisite of the intrinsic asset recipe and runs before the bake. This ensures scripts/build.sh debug shows the localized cause before the bake returns failure. The pre-existing full asset bake remains a hard failure until geometry/degenerate-face policy is resolved.

### Recursive impact review

- No edits to src/geometry.c, support vertex positions, UV values, triangle indices/winding/count, normal computation, rise stitch graph, solver, renderer, HLSL or runtime ownership.
- The new body-metric check only distinguishes the already-failing non-positive body metric from the later rest-metric invalid category. It does not relax the existing guards, accept a degenerate triangle, or omit a face. For positive but near-singular body metrics, the existing rest-metric threshold still decides.
- The diagnostic structure is not serialized. SILKIM1 schema v1, 92-byte header, payload fields, hashes, CRC, writer, read-back validation and atomic publication are unchanged.
- The temporary diagnostic regression intentionally records the current unresolved state; when the geometry issue is fixed, replace it with an acceptance regression for the selected zero-area-face policy rather than keeping this expected failure as a permanent invariant.
- docs/IMPLEMENT_DETAIL.md, docs/HOSIERY_PHYSICS_ROADMAP.md, docs/WORK_STATUS.md and this report were synchronized. The dressing roadmap now explicitly separates fixed topology from solved vertex positions.

### Validation boundary and next target-side action

- GitHub source read-back and arithmetic over the user-supplied metric components only. No Windows/MSYS2 UCRT64 compiler, target build, C regression, bake, make test, Debug runtime or image acceptance was available in this environment. Do not mark any of these as PASS.
- tests/compile.log and tests/debug.log were not used as evidence or edited, per the current request.
- Run bash scripts/build.sh debug from the MSYS2 UCRT64 terminal. The new diagnostic regression should pass first; the bake is still expected to fail on code 40. Return the complete new intrinsic-metric diagnostic output so the next change can decide whether the bridge apex face is intentionally degenerate topology or the station/bow construction is wrong.


## 2026-12-22 — CPU garment-recovery inverse-fit prototype

### Scope and implementation

- Added tests/regarment.c as a standalone CPU command-line diagnostic. It reuses silk_profile_initialize, silk_geometry_prepare_arch_offsets, silk_geometry_prepare_tights_course_map, silk_geometry_build_stocking_mesh and silk_geometry_build_rise_stitch_graph; it does not duplicate the project's body/profile geometry evaluator or mutate production scene geometry.
- The diagnostic owns two source-generated SilkStockingMesh values, a SilkRiseStitchGraph, per-triangle analysis, edge constraints and 2D atlas arrays. It preserves source triangle indices, order, winding and positions.
- Six zone parameters store course/wale stretch ratios as VISUAL_PRIOR. CLI overrides are --set-zone NAME:COURSE:WALE, --axis-swap, --iterations 0..500 and --out DIRECTORY.
- Each triangle computes UV derivatives, body metric components and determinant, then rest metric components with the off-diagonal shear term scaled by the course/wale lambda product. It records support area, normalized support quality, edge lengths, UV/body/rest determinants and source vertex IDs. Ill-conditioned positive metrics are warnings; invalid body/rest metrics remain explicit diagnostics.
- Ordinary leg POM uses source support positions segment-by-segment. Summary circumference includes only complete 128-segment U rings; summary axial length includes only complete 113-segment V columns. Rise/panty regions are reported as bridge diagnostics and are not treated as complete rings.
- The initial atlas averages directional segment lengths by row/column, then performs a fixed-weight shared-edge length relaxation (default 80 iterations). It reports edge mean/RMS/max relative residual and inverted triangle count. This is an approximate first atlas, not a globally convergent isometric unfolding or a unique relaxed 3D garment.
- The CLI writes report.txt, preset.csv, pom.csv, axial_pom.csv, metrics.csv, worn_front.svg and left/right rest-atlas SVG outputs.
- Added Makefile target recover to build tests/regarment.exe and run it into build/regarment. Added scripts/build.sh recover, isolated from ordinary debug/release/test/package/verify targets. Both script clean and make clean remove tests/regarment.exe.
- Updated GARMENT_RECOVER.md with literature-based model limits and implemented CLI details; updated HOSIERY_PHYSICS_ROADMAP.md with the CPU diagnostic milestone; updated WORK_STATUS.md with current validation boundary; replaced LAST_WORK_REPORT.md with this work segment's report.

### Mechanical literature and scope decision

- Reviewed peer-reviewed experimental work on cyclic loading of elastane-containing knitted fabrics, multiscale knitted textile mechanics, polyamide/elastane compression-sportswear fabrics (Jawairia Umar, Tanveer Hussain, Muhammad Maqsood, 2016), and multi-level mechanical modeling of weft-knitted fabrics. The Jovanović et al. study distinguishes course/wale cyclic measures and reports no identifiable elastane-percentage effect on hysteresis index within the analysed elastane fabrics. The corresponding bibliographic details and DOI URLs are listed in GARMENT_RECOVER.md §2.4 and §10.
- This literature supports separate course/wale directions, nonlinear/structural response, and the importance of loading/unloading and knit construction. It does not identify the construction or coefficients of the user's specific 120D target product.
- No literature moduli, force curves, stretch percentages, friction or bending coefficients were transplanted into this product's preset. The six directional lambdas remain visual priors only. 120D is retained as yarn linear density; the legacy elastic value 65 remains an uncalibrated application setting.
- ISO 20932-1:2018 is documented as a strip-test starting point, not a substitute for biaxial, shear or bending tests.

### Recursive impact review

- No edits to existing production geometry, profile/scene ownership, hosiery solver, HLSL/CSO, renderer ABI, camera, Win32 pointer dispatch, hosiery drag, skirt drag, or runtime app startup.
- The new source reads from existing builders and owns its own diagnostic mesh allocations. It does not write to the source rest_positions/positions/uvs/indices arrays, alter topology, repair the existing rise-bridge singularity, or consume the currently blocked intrinsic material-rest asset.
- Makefile's recover target is independent; the existing all/test/package/verify dependency graph is unchanged. Build-script recover performs only the independent recovery executable build/run after the same UCRT64 platform checks; the clean modes remove the extra executable.
- Preset hashing is field-based and includes the algorithm ID; no pointer values or struct padding are hashed. The per-triangle metrics CSV header and printf format were statically checked to have 34 fields/conversions.

### Commit record

- tests/regarment.c: f35f590, 7c38cdd, cd0ae89, a1d153d, f2b960e, bb8db80, 081e4d5, 8caa1f0, f8fb6a2.
- Makefile recover target: 6367c58.
- scripts/build.sh recover mode and clean handling: cc082ae, 5ec9c6c.
- Design/report documents: 9e3b8b3, 871b6b6, 358fe9d, 69503ac, b781fca.

### Validation boundary

- GitHub source read-back and static review completed. No successful local clone because the container could not resolve github.com.
- The environment is Linux x86_64 with native GCC 14.2.0 only; x86_64-w64-mingw32-gcc, MSYS2 UCRT64, Windows SDK and D3D11 runtime are absent. Therefore C compilation, linking, execution of tests/regarment.exe, CSV/SVG generation, target regression and runtime acceptance have not been performed. No PASS is claimed.
- tests/compile.log and tests/debug.log were not changed and do not validate this revision.
- The requested Shopify reference PNG was not retrievable through the available web/download path. I did not inspect an unrelated search result or claim visual matching; parameter calibration against that image remains undone.


## 2026-12-22 — Correct recovery atlas relaxation direction and version

- Final source read-back found that the original edge correction applied each endpoint displacement in the opposite direction: a target edge longer than its current edge was being shortened. This would make repeated relaxation worsen the residual.
- Corrected the Jacobi update so endpoint A moves opposite the edge direction and endpoint B moves along it for positive target-minus-current error; the signs reverse naturally when the target is shorter. For a single isolated edge, one 0.35 relaxation step now changes its length by 35% of the remaining error.
- Triangle inversion checks now compare the signed atlas area against the source triangle UV determinant sign, rather than assuming every source chart has positive winding.
- The null check in the relaxation function now precedes reading mesh vertex_count.
- Bumped the hashed and serialized algorithm identity from regarment-cpu-atlas-v1 to regarment-cpu-atlas-v2 so presets created by the pre-correction implementation cannot be mistaken for outputs of this algorithm.
- This changes only the new diagnostic's 2D atlas solver and preset identity. It does not modify source geometry, UVs, indices, winding, rise graph, renderer, shader, production solver, or any existing app behavior.
- Source-only review confirms the sign direction and CSV column/format counts. No compiler/toolchain is available here; no numerical executable test or target build is claimed. Actual atlas residual/inversion distributions remain unmeasured until a UCRT64 run.


## 2026-12-22 — Make uncomputed triangle values explicit

- Per-triangle diagnostic initialization now sets all unevaluated floating-point metrics, area/quality/edge lengths, centroid, lambdas and zone blend to NaN; unevaluated zone indices use UINT32_MAX. This prevents zero-initialization from being mistaken for measured zero values after an early validation failure.
- Body metric components and its determinant/relative determinant are saved immediately after calculation and before the positive-definiteness guard. A non-positive body-metric failure therefore still reports the actual computed components rather than NaN placeholders.
- Bumped the preset algorithm identity to regarment-cpu-atlas-v3. The serialized algorithm ID and hashed algorithm ID match.
- Static GitHub read-back confirms metrics.csv header and format string still both contain 34 fields/conversions. No C compilation or runtime test was possible.
- This is confined to the new diagnostic source and its preset metadata; production geometry, asset ABI, scene/runtime ownership and the existing test/package graph are unchanged.

## 2026-12-22 — Fix regarment output constness and tighten POM completion checks

### Compiler error and root cause

- User-provided UCRT64 diagnostic identified -Werror=discarded-qualifiers at silk_regarment_write_outputs: it passed &fit->charts[chart_index] as const SilkRegarmentChart *, but silk_regarment_calculate_pom accepts SilkRegarmentChart * because it writes four derived POM summary fields into the chart.
- This was an interface constness mismatch, not a reason to cast away const. silk_regarment_write_outputs now accepts SilkRegarmentFit *, matching its transitive mutation through silk_regarment_calculate_pom. Its sole caller supplies the local mutable SilkRegarmentFit fit; downstream serializers/readers still accept const fit pointers.

### Deeper logic review and correction

- silk_regarment_calculate_pom previously returned success when at least one complete circumference ring existed, even if there were no complete axial columns; the axial summary would then be zero and still reach report.txt/console as if valid.
- It now counts full axial columns explicitly and succeeds only when both at least one complete U ring and at least one complete V column are present. Partial rows/columns remain in the CSV with their validity flags but do not enter the corresponding summary averages.
- Added argument/source-position preconditions before dereferencing fit/chart/mesh/POM streams.
- Reviewed triangle metrics serialization (34 header columns and 34 format conversions), write-output sequencing (POM summaries are populated before report serialization), chart allocations/cleanup, edge table capacity/probing, atlas iteration, source winding checks, CLI range parsing, and geometry-owner cleanup. No additional change was justified by the source evidence.
- No const cast was added. The mutable API reflects the actual summary-cache write.

### Recursive impact review

- Changes are confined to tests/regarment.c. No production scene, geometry builder, mesh data/topology, intrinsic asset format, shader, renderer, camera/pointer input, or runtime owner is modified.
- The recover Makefile target remains isolated from the regular all/test/package/verify dependency graph.
- Output files and POM formulas remain otherwise unchanged. The new success condition only prevents reporting an axial zero-summary case as successful.

### Verification record

- Re-read docs/WORK_PROMPT.txt, docs/LAST_WORK_REPORT.md, docs/WORK_STATUS.md, tests/debug.log and tests/compile.log before editing.
- tests/debug.log is an empty file (0 bytes). tests/compile.log is 238 lines: it records the existing Debug regression run (including 3,315,630 math/profile/geometry/skirt assertions and 17/17 Win32 input integration checks), shader compilation and PE import checks, followed by a Release build/package/PE audit. It does not contain a recover build command or compile of tests/regarment.c. The user supplied the actual recovery compile error separately.
- The current environment cannot execute the Windows UCRT64 compiler. Therefore the modified regarment source has not been recompiled here; no successful recovery build is claimed. The target-side bash scripts/build.sh recover remains required.

## 2026-12-22 — Move regarment outputs and add preset round-trip

### Source changes

- Changed the default output directory in tests/regarment.c from build/regarment/ to tests/regarment/. The explicit --out DIRECTORY option remains available for side-by-side candidate runs.
- Changed the isolated Makefile recover recipe to execute the CLI without overriding its default output path. The regular app, regression, package, verify and clean dependency behaviour is otherwise unchanged; scripts/build.sh recover still enters the same isolated target.
- Added --preset FILE. The reader accepts only schema 1 and algorithm ID regarment-cpu-atlas-v3; it requires the exact zone header, all six unique zones, matching zone anchors, finite and bounded range/value fields, and VISUAL_PRIOR provenance. It imports only the six lambda_course／lambda_wale midpoint values. Geometry and preset hashes are recomputed for the current run.
- Command-line options are applied left to right. A --set-zone appearing after --preset overrides only that zone; this keeps the previous manual parameter workflow and adds a compact round-trip for future feedback.

### Documentation

- Updated docs/GARMENT_RECOVER.md to describe the tracked output directory, preset schema/validation, override precedence, candidate output directories and the still-manual visual calibration boundary.
- Updated docs/HOSIERY_PHYSICS_ROADMAP.md §8.3 with the preset feedback path and default output location.
- Updated docs/WORK_STATUS.md with the new current checkpoint.
- Replaced docs/LAST_WORK_REPORT.md with this work segment's report.

### Recursive impact review

- No edits to production geometry/profile builders, SilkStockingMesh data, indices/UVs/winding, SilkRiseStitchGraph, intrinsic asset schema, stocking/skirt solver, HLSL/CSO, renderer ABI or resources, scene startup, camera, Win32 pointer routing, hosiery/skirt drag owner or package assets.
- The CLI still owns its own temporary source geometry and diagnostic buffers. Preset loading occurs before geometry construction and only updates the six fit parameters in its local SilkRegarmentFit; it cannot write into the production scene.
- The recover target remains outside all, test, package and verify. Existing reports under tests/regarment/ were not regenerated or modified by these source commits.

### Verification boundary

- GitHub read-back and static source inspection completed for the loader, usage text, default path, Makefile recipe and updated design documents.
- No Windows／MSYS2 UCRT64 compiler is available in this environment. The modified C file has not been compiled; the new --preset parser has not been executed against tests/regarment/preset.csv; scripts/build.sh recover and the full Debug regression have not been run. No target-side PASS is claimed.
- tests/compile.log remains the existing 238-line user-provided Debug／Release build record and contains no recover build; tests/debug.log is empty. Neither log was changed.
- The specified Shopify PNG could not be retrieved through the available download or webpage path. No target-image inspection or parameter fit was performed, and the six default lambda values were not changed without evidence.

## 2026-12-22 — Clarify what regarment lambda changes can affect

- Source read-back of silk_regarment_write_svg_worn confirms that worn_front.svg projects the fixed source mesh rest_positions. It does not deform that surface from the six zone lambda values.
- The zone lambdas change inverse rest metrics, POM and the 2D rest-atlas edge targets/coordinates. They do not change the displayed worn-support silhouette. A product-photo fit of the worn 3D silhouette therefore requires a later image-conditioned geometry or dressing-solver path; it must not be claimed from a successful rest-atlas fit.
- Added this distinction to docs/GARMENT_RECOVER.md and docs/WORK_STATUS.md. No source code or existing generated output was changed in this documentation-only clarification.

## 2026-12-22 — First image-conditioned regarment lambda candidate

### Reference inspection and comparison contract

- The requested image is now present at `ref/8447658270157-1.png` on `native-d3d11-dev`; the earlier checkpoint that said the image was unavailable is obsolete. Visual inspection shows a front-view laid-flat full pantyhose, with a more opaque panty/seat area and two long, tapered leg tubes.
- The current CLI's `rest_atlas_left/right.svg` unfold a full circumferential tube chart. A laid-flat tube places its front/back layers together, so a first-order single-leg width proxy is half the relaxed full-ring circumference: `r_flat=(C_rest/2)/L_rest`. This is an explicit simplifying assumption, not a reconstructed physical fold or exact garment pattern.
- The photo's single-leg width-to-leg-length proportion was estimated by visual inspection at about 0.16–0.18. No pixel segmentation, pixel-to-metre conversion, or measured relaxed POM was performed.

### Candidate parameters and predicted effect

- Added `tests/regarment/target_8447658270157-1_candidate_01.csv` as an importable schema-1 / `regarment-cpu-atlas-v3` preset. It preserves the old `tests/regarment/preset.csv` baseline.
- Candidate `lambda_course` by ankle/calf/knee/upper_thigh/seat_rise/waistband: 1.28 / 1.78 / 1.72 / 1.75 / 1.88 / 1.84. Candidate `lambda_wale`: 1.045 / 1.055 / 1.065 / 1.080 / 1.120 / 1.075. These are VISUAL_PRIOR guesses; course negative ease is approximately 21.9%–46.8%, and is intentionally labelled as uncalibrated.
- Recomputed from the existing full-ring POM rows, using the candidate lambda interpolated at row mean height: estimated mean relaxed circumference changes from 1.55065 to 1.04924 model units (about −32.3%). Existing mean relaxed axial length is 2.96396; a first-order correction by the mean wale-lambda ratio estimates candidate length around 3.0088. Thus `r_flat` estimates 0.2616→0.1744, inside the rough visual target band. These are offline calculations over the previous run's CSV, not a new execution of the diagnostic; exact CLI per-edge results may differ.
- The candidate targets leg slenderness only. Existing POM includes complete leg rings only below the saddle-start row; it does not solve or unfold the full panty/rise panel. Therefore this does not prove full-photo silhouette matching, nor does it solve a free-hanging 3D garment.

### Repeatable candidate execution

- Makefile now defines optional `REGARMENT_ARGS`; the `recover` recipe appends it to the executable invocation. `scripts/build.sh recover` forwards the environment variable. With it unset, the previous default run into `tests/regarment/` is unchanged.
- Candidate command:
  `REGARMENT_ARGS='--preset tests/regarment/target_8447658270157-1_candidate_01.csv --out tests/regarment/target_8447658270157-1_candidate_01_run01' bash scripts/build.sh recover`.
- This directs all generated report/CSV/SVG files into an isolated directory and preserves the existing baseline. No candidate output directory has been generated in this environment.

### Recursive impact review and validation boundary

- Only the standalone diagnostic invocation plumbing, a new input preset, and garment-recovery/roadmap/work-status/work-log/report documents are changed. No production geometry, UV, rise topology, stocking/skirt solver, HLSL/CSO, renderer, runtime scene, camera/pointer, package asset, or existing baseline output is modified.
- `REGARMENT_ARGS` does not affect app/debug/release/test/package targets; it is consumed only by `recover`. Default recover semantics remain the same when the variable is empty.
- Static inspection confirms the candidate file contains the required schema, algorithm ID, all six unique zone rows, in-range lambdas, and VISUAL_PRIOR provenance; the loader ignores the extra reference metadata before the zone header and recomputes hashes for each actual run.
- The current environment lacks MinGW-w64 UCRT64. No recover compilation, candidate CLI run, generated CSV/SVG, Debug/Release regression, or D3D11 runtime/image A/B was performed. Existing `tests/compile.log` and `tests/debug.log` were not modified and do not validate these changes.

### Next feedback gate

- Run the above candidate command on UCRT64 and inspect report validity, per-row POM, axial POM, atlas edge residual/inversions and the two rest-atlas SVGs.
- Compare normalized width at ankle/calf/knee/thigh levels, not only the mean ratio. Tune each zone from the observed residual; keep seat/rise values provisional until rise/panty topology is represented.
## 2026-12-22 — Preserve zone search ranges during preset round-trip

- Final review of the new photo candidate found that `silk_regarment_load_preset` validated `course_min/max` and `wale_min/max` but imported only the lambda midpoints. The next generated `preset.csv` would therefore write the default search ranges alongside the candidate lambda values, losing candidate range provenance.
- The loader now copies all four range fields into the local `SilkRegarmentZone` as well as the two lambda values. The existing parser validation remains unchanged. The ranges are metadata for later manual search; they are not clipping limits and do not alter the metric calculation, which still uses the current course/wale lambda values.
- Existing baseline preset values are within their recorded ranges, so loading the old baseline retains the same parameter values and range fields. Candidate input ranges now survive the next output preset and its subsequent reload. Preset hashes already include all six range fields, so the resulting hash is consistent with the preserved metadata.
- Recursive impact review: change is confined to the standalone diagnostic's local fit preset loader. It does not affect source mesh construction, geometry hash, triangles/UV/topology, metric formulas, atlas solver, production intrinsic bake, runtime solver, renderer, shaders, camera/pointer, or package.
- Validation: GitHub source inspection confirms the four validated values are assigned before `silk_regarment_make_preset_hash` and output serialization. No UCRT64 compilation or CLI preset round-trip was available in this environment; no runtime PASS is claimed.

## 2026-12-22 — Read back candidate_01 run01 and expose the flat-leg proxy in reports

### Candidate output read-back

- Read the checked-in `ref/8447658270157-1.png` and the complete existing output directory `tests/regarment/target_8447658270157-1_candidate_01_run01/`. The reference is a complete flat tights silhouette with waistband/panty/seat and two joined legs; the current regular-leg atlas does not represent that complete panel.
- The run01 report records mean relaxed circumference / axial length of 1.048282179 / 2.997364167 model units on side -1 and 1.050187083 / 3.017884641 on side +1. The idealized half-circumference / axial-length proxy is therefore 0.1748673369 / 0.1739939076.
- These values lie in the previous rough visual prior interval 0.16–0.18. The candidate_01 six-zone lambda values are retained; no additional parameter change is justified by the current average proxy.
- The run01 report records 34,960 valid and 16 invalid metric elements per side, with all 16 invalid elements in the rise bridge. The ordinary-leg atlas has 28,928 triangles and 43,633 unique edges per side. Left/right inverted triangle counts are 1 / 0. Mean/RMS/max edge residuals are 1.567% / 2.757% / 26.604% on the left and 1.421% / 2.650% / 26.767% on the right.
- The POM is limited to complete U rings and V columns below saddle start. The upper panty/seat/rise silhouette is not represented by complete panels; the average ordinary-leg ratio cannot prove whole-product silhouette matching.

### Source and document changes

- `tests/regarment.c`: report writer now prints `0.5 * mean relaxed circumference / mean relaxed axial length` when both summary means are finite and positive. The field is explicitly labelled an idealized ordinary-leg proxy and not a full panty/rise silhouette. This is diagnostic output only and does not change the metric calculations, preset hash, CLI semantics, or any geometry.
- The new report line applies to the next recover run only. Existing run01 output was not modified or manually rewritten to imitate a result from the newer source.
- Updated `docs/GARMENT_RECOVER.md`, `docs/HOSIERY_PHYSICS_ROADMAP.md`, and `docs/WORK_STATUS.md` with the observed run01 metrics, remaining atlas defects, scope limits, and current validation boundary.
- `candidate_01.csv`, baseline `tests/regarment/*`, `tests/compile.log`, and `tests/debug.log` were not modified. No production geometry, UVs, indices, rise topology, intrinsic asset, solver, renderer, shaders, camera/pointer, or build dependency graph was changed.

### Recursive impact review

- The report calculation reads only the already-populated `rest_circumference_mean` and `rest_axial_mean` summary values after `silk_regarment_calculate_pom`. Both quantities are length means in the same model-unit system, so the quotient is dimensionless.
- Guards reject non-finite or non-positive inputs and print an unavailable marker instead of dividing by zero. The output does not feed back into lambda, element metrics, atlas construction, or any serialized preset.
- The source edit is confined to the standalone test diagnostic report writer. No cross-module data layout, public API, runtime behavior, platform contract, or application package dependency changes.

### Validation boundary

- GitHub source read-back confirmed the report string, C newline escapes, and document edits. The checked-in run01 report/CSV outputs were read and independently recomputed from their recorded mean values.
- This environment has no MSYS2 UCRT64 / MinGW-w64 compiler or Windows runtime. The new C source was not compiled, and the updated recover CLI was not executed. The existing 238-line `tests/compile.log` predates this source change; `tests/debug.log` remains empty. Neither log is claimed as validation for this work.
- The existing run01 artifacts demonstrate the candidate output that is present in the repository, but they do not validate the newly added report line. The next target-side step is to rebuild and run the recover target, then check the new report line and visually inspect the generated atlas SVGs.



## 2026-12-22 — Add candidate_02 for ordinary-leg width-profile feedback

### Reference and diagnosis
- Read the checked-in `ref/8447658270157-1.png`: a front-view, laid-flat full pantyhose with waistband/panty/seat and two long leg tubes. No pixel segmentation, dimensional calibration, or contour extraction was performed.
- Read the root `tests/regarment/report.txt` and `preset.csv`: the default-preset ordinary-leg proxy is 0.262403 / 0.260772. Its geometry hash matches candidate_01/run01 (`d72cdeb6cd40b2af`), so the difference is attributable to the fit preset rather than a different support geometry.
- Read candidate_01's `report.txt`, `pom.csv`, `axial_pom.csv`, and `preset.csv`. The ordinary-leg mean flat-width/axial-length proxy is 0.174867 / 0.173994, but the row-wise half-circumference profile has max/min ratio about 2.017 / 2.017. The average proxy alone does not characterize the width distribution.
- The current CLI applies zone lambdas to the intrinsic metric, POM, and rest atlas. It does not alter the fixed source support silhouette in `worn_front.svg`, and the present POM/atlas still excludes the complete panty/rise panel.

### Candidate_02
- Added `tests/regarment/target_8447658270157-1_candidate_02.csv`, schema 1 / `regarment-cpu-atlas-v3`, based on the same geometry hash and reference image.
- Course lambda by ankle/calf/knee/upper_thigh/seat_rise/waistband: 1.05 / 1.70 / 1.45 / 2.00 / 2.00 / 1.84. Wale lambda remains 1.045 / 1.055 / 1.065 / 1.080 / 1.120 / 1.075 from candidate_01. Updated course search ranges contain each candidate value; provenance remains VISUAL_PRIOR.
- Rationale: reduce circumferential stretch at ankle/knee and increase it at upper thigh/seat-rise to test a less strongly varying inferred relaxed-width profile. This is an appearance prior, not a measured or constitutive material parameter.
- First-order estimates from the run01 row-mean POM are left/right max-to-min flat-width ratios 1.575 / 1.553, mean flat widths 0.5342 / 0.5360 model units, and ordinary-leg proxies 0.1782 / 0.1776. The estimate rescales each old row rest circumference by old mean lambda_u / candidate_02 interpolated lambda_course. It is not a CLI result; row-mean lambda does not preserve exact per-segment integration. The new run must replace these estimates.

### Recursive impact review
- No C source, geometry builder, mesh positions/UV/indices/winding, rise graph, production solver, intrinsic asset format, HLSL/CSO, renderer, camera/pointer, runtime, Makefile, build script, package, or dependency graph was changed.
- The new preset is an independent input artifact; its six zones, anchors, numeric ranges, lambda values, and VISUAL_PRIOR labels were checked. Its `--preset` compatibility depends on the existing schema-1 loader, which was source-read but not executable in this environment.
- The candidate's output path is separate from candidate_01. Existing run01 artifacts, `tests/compile.log`, and `tests/debug.log` were not modified.

### Validation boundary and next gate
- GitHub read-back confirmed the target image, candidate_01 input/output files, diagnostic source, and design docs. Candidate_02 was created and read back; static checks confirmed six unique zones, matching anchors, bounded ranges and values, and VISUAL_PRIOR provenance.
- The first-order POM estimate was recomputed from the checked-in candidate_01 CSV values. It is explicitly not a candidate_02 report.
- This environment has no MSYS2 UCRT64 / MinGW-w64 compiler or Windows runtime. No `scripts/build.sh recover`, candidate_02 CLI, preset round-trip, or new atlas SVG generation was executed. No run02 output directory/report is claimed.
- `tests/debug.log` remains 0 bytes. `tests/compile.log` remains the existing 238-line Debug/Release build and PE audit log; it contains no recover build and does not validate candidate_02. Both user-maintained logs remain unchanged.
- Next step: run the command documented in GARMENT_RECOVER.md §4.6 on UCRT64, then compare the actual POM profile and atlas residual/inversion diagnostics before creating a third candidate.


## 2026-12-22 — Read back candidate_02_run01 and add candidate_03 seat/rise trial

### candidate_02 actual output

- The latest user-designated folder tests/regarment/target_8447658270157-1_candidate_02_run01/ is present on native-d3d11-dev. Read back its report, preset, row POM, axial POM and metrics CSV. Geometry hash: d72cdeb6cd40b2af; preset hash: 9aace3eb05738356.
- Mean relaxed circumference / axial length: left 1.068361345 / 2.997364167; right 1.071936438 / 3.017884641. Ordinary-leg proxy: 0.178216807 / 0.177597318.
- Row-wise C_rest/2 max/min width ratios are 1.575 / 1.554. This is materially different from judging only the mean proxy: the upper ordinary-leg rows remain much wider than the narrowest rows.
- Left/right metric valid counts are 34,962 / 34,961 of 34,976; invalid rise-bridge counts 14 / 15; ill-conditioned positive metrics 2 / 1; atlas inverted triangles 1 / 0. Mean/RMS/max edge residuals: left 1.604% / 2.784% / 25.510%; right 1.436% / 2.632% / 25.346%.
- The sampled first invalid element 34176 on each side is body-metric-not-positive-definite, with support area about 1.1117e-19 model units² and body metric determinant about -4.6566e-10. This is a support-geometry degeneracy, not a lambda-prior issue; it remains diagnostic-only and is not repaired or deleted.

### candidate_03

- Added tests/regarment/target_8447658270157-1_candidate_03.csv. Only seat_rise.lambda_course changes from 2.00 to 2.90; other five course values and all six wale values are retained from candidate_02. This isolates the upper ordinary-leg circumferential metric change.
- Because the existing recovery CLI rejected course lambda values above 2.0, updated the recovery-only tests/regarment.c guards consistently in preset loading, --set-zone override and final zone validation. Course guard is now 0.75–3.5; wale remains 0.75–2.0. Help/error text documents the separate ranges. The 3.5 ceiling is only a CLI search guard, not a material calibration or physical limit.
- Derived negative ease at lambda_course=2.90 is about 65.5%. This is an aggressive, low-confidence VISUAL_PRIOR, not a measured 120D fabric coefficient.
- From candidate_02 row POM, reconstructing worn circumference as old C_rest × mean_lambda_u and applying the new interpolated course lambda gives first-order left/right flat-width max/min estimates 1.198 / 1.181, mean flat widths 0.509019 / 0.511449 model units, and ordinary-leg proxies 0.169822 / 0.169473. These are pre-run estimates, not candidate_03 CLI output. No candidate_03_run01 directory or report was fabricated.

### Recursive impact review

- C change is confined to the independent recovery CLI built by Makefile target recover from tests/regarment.c; the file is not in the main application SOURCES, ordinary regression target, or release package dependencies. Its new course bound does not change production solver or material behavior.
- The new candidate uses the same source geometry hash, algorithm ID, zone anchors, axis mapping and atlas iteration count. The only lambda midpoint change is seat_rise course=2.90; its metadata range is updated to 2.40–3.20. All zones remain marked VISUAL_PRIOR.
- No production C/HLSL, geometry, UVs, indices, winding, normals, rise graph, P2 intrinsic asset, P3 solver, renderer ABI, camera/pointer, runtime, Makefile dependency graph, build script, package, or existing run artifacts were changed. worn_front.svg remains the fixed support silhouette; only rest metric/POM/atlas are parameter-sensitive.
- Updated GARMENT_RECOVER §§4.3/4.6/4.7/9, HOSIERY_PHYSICS_ROADMAP §§8.3.3–8.3.4, WORK_STATUS and LAST_WORK_REPORT.

### Validation boundary and next gate

- Read back candidate_02 report and metrics; independently calculated row-wise width max/min and candidate_03 first-order estimates.
- Static checks confirm six unique candidate_03 zones, exact anchors, values within the new CLI guards, matching provenance and valid CSV schema. The source guard occurrences and help/error messages were inspected after edits.
- This environment has no MSYS2 UCRT64 / MinGW-w64 / Windows runtime. No C compile/link, scripts/build.sh recover, preset round-trip, candidate_03 CLI, generated candidate_03 CSV/SVG, or D3D11 runtime comparison was performed. Do not mark any of these as PASS.
- tests/debug.log remains 0 bytes. tests/compile.log remains the existing 238-line Debug/Release regression, shader and PE audit log; it does not cover the recover target. Both user-maintained logs remain unchanged.
- Next command on the target UCRT64 environment:
  REGARMENT_ARGS='--preset tests/regarment/target_8447658270157-1_candidate_03.csv --out tests/regarment/target_8447658270157-1_candidate_03_run01' bash scripts/build.sh recover
- After execution, inspect preset hash, metric validity, row POM, axial POM, atlas edge residuals/inversions and both SVGs before selecting another candidate. Full panty/seat/rise panels and P3 dressing remain incomplete.
