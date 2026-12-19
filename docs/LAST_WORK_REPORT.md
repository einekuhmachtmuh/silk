# LAST WORK REPORT

日期：2026-12-19
分支：native-d3d11-dev
本輪起始 HEAD：4eca972bc16a1dc4d01334b5aa8d108baa6a1785

## 1. 任務與使用者回報

依 WORK_PROMPT 指示閱讀工作提示、IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF、silk.html 索引、命名規則與 Markdown/LaTeX 規則，再檢查 dev source 及 foundation branch 的 jobs 參考。

使用者在本輪 source 修改前回報：Debug／Release 視覺功能正常；絲襪拉扯正確影響 skirt solver；與前一版相比掉幀已有明顯改善；但彈回後約 2–3 秒，在絲襪區域按左鍵仍被判定為 camera movement。這些是使用者硬體觀察，不是本輪 source 的測試結果。

## 2. Input bug analysis and correction

舊 WndProc 在 `silk_win32_stocking_release_is_settling` 為 true 時整段略過 `silk_renderer_pick_surface`，之後直接進入 camera ROTATE path。因此即使左鍵落在目前可見的 hosiery chart 上，也沒有 STOCKING／BLOCKED hit classification，會 fall through 成 background orbit。

本輪修改 `src/win32_app.c`：
- 每次 `WM_LBUTTONDOWN` 都執行 nearest-hit picker，settling state 不再略過 hit-test。
- 最近 hit 為 `BLOCKED`：consume click，不 orbit。
- 最近 hit 為 `STOCKING` 且仍在 release settling：consume click、保留原 solver patch，不啟動 orbit，也不覆寫 patch arrays。
- 只有 `NONE`：才交給 background orbit。
- Settling 狀態仍允許 camera gestures；held drag 的 capture／camera exclusion 與既有 cleanup path 不改。

這項修改避免「在絲襪表面點擊被當成移動視角」。它刻意不在舊 patch park 前建立第二個獨立 patch，因此不等於 settling 中可即時 re-grab。若未來要支援 re-grab，必須設計現有 topology、anchor、displacement／velocity 與 drag plane 的 state rebase，不能直接丟棄 active patch 並以零位移新 patch 取代。

另修正 `src/renderer_pick.h` 的過時說明：hosiery 使用 live CPU positions／normals；skirt outer／hem-facing blocker 已改用 simulation-owned dynamic render meshes；waistband 與尚未變形的 body／briefs／saddle 使用 rest geometry。

## 3. CPU worker-pool design and implementation

新增 `src/jobs.h`／`src/jobs.c`：
- Bounded ring queue，capacity 128，最多 8 個 background workers；預設 processor count 減一，clamp 至 1–8。
- Synchronous `silk_jobs_parallel_for` 使用 disjoint half-open ranges；呼叫者 thread 也參與計算。
- 每個 batch 有 completion barrier 與 aggregated callback failure；即使某 range 失敗，其餘已提交 ranges 仍完成後才返回。
- Pool 未初始化、工作量過小或 enqueue 不成功時，以 caller-thread 執行對應 range；不丟棄工作。
- Main 在 scene build 前初始化 pool；renderer destroy 後、scene owners 釋放前 shutdown／join。
- Worker callbacks 僅處理 CPU memory；D3D11 immediate-context operations 留在 renderer owner thread。
- Callback 不支援遞迴 dispatch/wait/shutdown；app owner 不可與 dispatch 同時 shutdown。

接入的安全範圍：
- `src/scene.c`：左右 leg skin／hosiery chart builders，各自寫 disjoint side owners，join 後才建立 rise stitch graph。
- `src/geometry.c`：bilateral leg radial colliders 各寫自己的 output owner。
- `src/stocking.c`：ordinary／rise patch 的 old-displacement snapshot velocity pass；兩側 derived-data normal／bounds staging。
- `src/skirt.c`：render-to-simulation mapping、simulation-to-render vertex interpolation、panel final-column correction、hem-facing vertex construction。
- `tests/jobs_test.c` 與 Makefile：加入 serial fallback、remainder 1／2 partition coverage、callback failure barrier、shutdown fallback 測試目標。

保留 serial 的範圍：
- Stocking collision、face-interior correction、canonical rise-copy fan-out。
- Contact-field max reduction。
- Skirt Verlet in-place integration 及三輪 in-place PBD。
- Shared-vertex normals／seam reduction、edge-shadow binning。
- 所有 D3D11 immediate-context、resource map、draw、Present 與 GPU query。

在 source review 時發現 remainder=1 的 range begin offset 公式錯誤，已修正並增加 32770-element regression；另有 32771-element remainder=2 test。這些測試目前只存在 source，未實際執行。

## 4. 遞迴影響檢查

- **Application lifetime：**job pool 於 scene build 前初始化；所有 `parallel_for` 為 synchronous；shutdown 在 renderer destroy 後、scene CPU owners free 前執行。沒有 detached job 會跨越 scene cleanup。
- **Scene build：**每側 builder 讀取共用 immutable profile／arch／course inputs，但只寫自己的 leg skin／stocking output；rise graph 僅在 join 後執行。Collider sides 也只寫各自 temporary outputs；任何 callback failure 會讓 builder fail 並保留既有 cleanup path。
- **Stocking solver：**parallel range 只讀同一舊 displacement snapshot、寫每個 node 自己的 velocity；integration／collision／face correction／copy fan-out 仍依原序列執行。Derived-data 的兩側 chart normals／bounds 先寫 staging buffers，joined-rise normals／finite checks／final commit 保留 serial。
- **Skirt solver：**parallel ranges 只處理固定 render vertex／column／hem vertex slices；後續 normals、seam closure、bounds、edge profile 依序執行。三輪 PBD、Verlet integration、contact field reduction 未更改。
- **Renderer／GPU：**沒有 worker 操作 D3D11 device/context、resource、Map/Unmap、draw、Present 或 query ring；renderer resource ownership 未改。
- **Input／camera：**只調整 settling 時左鍵 down 的 hit classification；background NONE 仍 orbit、BLOCKED 仍 consume、STOCKING 一般狀態仍開始 patch；camera basis、rotation、pan、wheel math 未改。
- **Build／logs：**Makefile 加入 jobs source、測試 target 與 kernel32 linkage；沒有修改 HLSL／CSO／shader inputs、scripts/build.sh、人工 `tests/compile.log` 或 `tests/debug.log`。

## 5. 文件更新

- `docs/IMPLEMENT_DETAIL.md)：更新 jobs API contract、scene DAG、已接入 runtime ranges、serial boundaries、settling hit-test semantics 與驗證限制。
- `docs/IMPLEMENT_PLAN.md)：CPU jobs 正式列為 core execution pillar，更新 architecture table、startup/shutdown DAG、stage 2 與 current work record。
- `docs/SILK_REF.md)：更新 dev source status、picker/input semantics、worker-pool execution mapping。
- `docs/WORK_STATUS.md`) 與本報告：更新實機回報、source changes、驗證限制與恢復步驟。

## 6. 驗證狀態與限制

本輪沒有在目標 MSYS2 UCRT64 執行 Debug／Release build、`make test`、math_test、jobs_test、package 或 PE import audit；也沒有在 Windows D3D11.1 實機執行新 binary。嘗試本機 clone 時，執行環境無法解析 github.com；未取得可供本輪確認的 Actions build/test 結果。

既有 `tests/compile.log`／`tests/debug.log` 早於本輪 source 變更，且保持原樣。因此不能宣稱 worker pool、callback ranges、partition regression、WndProc correction、效能變化或新的 Debug／Release 視覺已 PASS。使用者先前報告的 visuals／frame pacing 只是上一版本的實機觀察。

## 7. 更新檔案

- 新增：`src/jobs.h`、`src/jobs.c`、`tests/jobs_test.c`。
- 修改：`src/main.c`、`src/scene.c`、`src/geometry.c`、`src/stocking.c`、`src/skirt.c`、`src/win32_app.c`、`src/renderer_pick.h`、`tests/math_test.c`、`Makefile`。
- 文件：`docs/IMPLEMENT_DETAIL.md`、`docs/IMPLEMENT_PLAN.md`、`docs/SILK_REF.md`、`docs/WORK_STATUS.md`、`docs/LAST_WORK_REPORT.md`。
- 未修改：`silk.html`、HLSL／CSO、`scripts/build.sh`、`tests/compile.log`、`tests/debug.log`。

## 8. 下一步

1. 在目標 UCRT64 完成 Debug／Release build、`make test`、package 與 PE import audit；若 compile／test 有任何錯誤，先修正再做硬體驗收。
2. 重複同一 release trajectory，測試 settling 時點選 hosiery／foreground blocker／background 的分類，並確認 RButton pan／wheel zoom 可用。
3. 確認舊 patch park 後可正常開始下一個 stocking drag；如需求包含 settling 中立即 re-grab，再設計 state-rebase，不可簡單重建 zero-displacement patch。
4. 同一硬體與 trajectory 比較 Debug／Release CPU phase timings、frame pacing、solver state／skirt visual；目前不宣稱多執行緒已有量化效能增益。


## 9. User-proposed left-button state latch

The input audit found that the previous source already performed picking only on `WM_LBUTTONDOWN`; its mouse-move path did not call the picker. However, the BLOCKED path returned without taking mouse capture or storing a left-button owner. This made the press/release boundary implicit and could lose the `WM_LBUTTONUP` if the pointer left the client area. A later drag begun on a blocked skirt/body hit therefore had no explicit CONSUMED state to preserve.

The implementation now follows a press-scoped transaction:

1. `WM_LBUTTONDOWN` initializes `left_button_state=CONSUMED` and calls `SetCapture`／`SetFocus` before validating the viewport and performing one nearest-hit test.
2. A successfully created stocking patch changes the owner to `STOCKING_DRAG`; a `NONE` hit changes it to `CAMERA_ORBIT`; `BLOCKED`, settling-time stocking hits, invalid viewport and setup failures remain `CONSUMED`.
3. `WM_MOUSEMOVE` never calls the picker. It dispatches exclusively to the established owner: update the selected stocking drag, update camera orbit, or ignore movement.
4. `WM_LBUTTONUP` clears the corresponding owner and releases capture. Capture/focus/cancel/deactivation/close paths use common cleanup. A left-up with no left owner is explicitly a no-op, so it cannot release a right-button PAN capture.

This enforces the proposed behavior for skirt/body as well as hosiery: pressing on a blocker and moving over hosiery cannot start a new stocking patch during the same press. Pressing on hosiery and moving across other geometry cannot change the selected patch. A background press stays camera orbit until release. Wheel and right-button pan initiation are gated while a left owner is active.

The picker now uses simulation-owned dynamic CPU meshes for skirt outer／hem-facing blockers, matching renderer dynamic VBs; waistband and static body／briefs／saddle remain rest geometry. A new regression checks dynamic skirt front/behind nearest-hit ordering; it is not yet executed.

The target regression matrix is recorded in IMPLEMENT_DETAIL §14.20. It includes cross-region movement for all three owners, settling clicks, releasing outside the window, capture/focus loss, and ensuring unrelated left-up does not terminate right-pan.

**Not verified:** no target UCRT64 Debug／Release build, `make test`, Windows D3D11.1 runtime, or mouse hardware test was performed. The host has GCC／Clang but no MinGW cross-compiler or Windows SDK headers; existing logs predate this change and remain untouched.

Microsoft documentation used for capture routing:
- https://learn.microsoft.com/en-us/windows/desktop/api/winuser/nf-winuser-setcapture
- https://learn.microsoft.com/en-us/windows/desktop/inputdev/wm-lbuttonup
- https://learn.microsoft.com/en-us/windows/desktop/inputdev/mouse-input


## 10. Dynamic skirt hit-test owner alignment

A source audit found that the renderer uploads `SilkSkirtSimulation.render_mesh` and `hem_facing_mesh`, while `silk_renderer_pick_surface` previously tested `SilkSkirtRestGeometry.render_mesh`／`hem_facing_mesh`. This could make the left-down classification disagree with the visible deformed skirt. The picker now selects the simulation-owned current outer／hem CPU meshes whenever the simulation owner is initialized; the renderer and picker therefore share the same positions, normals, UV and indices. Geometry-only test fixtures without an initialized simulation retain a rest-mesh fallback. Waistband remains immutable rest geometry.

`tests/math_test.c` adds a front/behind nearest-hit regression: the dynamic skirt blocks a stocking behind it while it is in front, and ceases to block when moved behind the stocking. This source has not been compiled or run in target UCRT64.
