# 本輪工作報告：skirt collision projection 的安全分區優化（2026-12-20）

## 工作基線與目前狀態

- Repository：`einekuhmachtmuh/silk`；branch：`native-d3d11-dev`；本輪起始 HEAD：`731d80f8a21092cc3c158a2c16e8fe9972653e66`。
- 已閱讀 `docs/WORK_PROMPT.txt`，並核對 `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、`docs/D3D_11_1_OPT_GUIDE`、naming／Markdown rules、`silk.html` 對應程式段落，以及完整 `tests/debug.log`、`tests/compile.log`。
- 既有 source 已有 CPU-authoritative stocking／skirt simulation、bilateral pose/reflex、pull-swing numerical state、HOSIERY／skin shader、per-leg yarn-shadow caster／receiver、WIC skin maps 與 sRGB RTV source path。完整 body transform／world matrix、transform-aware picker／renderer／shadow invalidation、完整 skirt wool material 及目標平台 acceptance 仍未完成。
- 使用者提供最新 Debug／Release 圖片 `tests/test_StockingPose_debug1.png`、`tests/test_StockingPose_release1.png`，且回報絲襪有些微透明感與光澤、拉動絲襪會改變腿姿勢，但尚有輕微掉幀。圖片可檢視目前 pulled pose 外觀；動態變化是使用者實機觀察，靜態圖片不能單獨證明 temporal smoothness 或物理材料校準。

## Profiling 判斷

目前人工 `tests/debug.log` 記錄 2,379 frames；CPU scope 平均值包括 `simulation.fixed_step_batch` 41.5968 ms、`skirt.render_flush` 21.5670 ms、`skirt.fixed_step` 7.4563 ms、`stocking.fixed_step` 4.0768 ms、`stocking.derived_data` 9.9585 ms、`skirt.render_upload` 1.4897 ms。這些是 CPU timings，不是 GPU pass time；部分 scopes 巢狀，不能相加。它們足以支持先拆分 fixed-step／flush 熱點，不足以證明 GPU 是瓶頸。

不應此時全面重寫 solver 或把 authoritative state 移到 GPU：Verlet integration 會讀取鄰點；三輪 PBD edge constraints 是 in-place 並且下一輪依賴上一輪結果。這些順序相依必須保留。每輪 edge traversal 後的 collision projection 則逐 node 讀寫自己的 position、只讀共享 collision hull 與本 node mobility／clearance，具備分區條件。

## 本輪實作

- `src/skirt.c` 新增 `silk_skirt_simulation_collide_range`，以既有 `silk_jobs_parallel_for` 將 node collision projection 分成互不重疊的 half-open ranges，minimum grain 64。每輪 range dispatch 是 synchronous；所有 node 完成後才開始下一輪 in-place PBD traversal。No-pool／queue fallback 沿用 caller-thread serial path。
- 保留原 collision function、padding、hull sampling、三輪 PBD edge order、Verlet integration、calm settle、contact transaction、render flush、shared-vertex normals、seam／edge-shadow reductions 及 D3D11 immediate-context thread。
- Debug 新增 `skirt.fixed.collision_projection` CPU timing scope，便於下一份實機 log 將 collision projection 從總 `skirt.fixed_step` 拆出；Release debug macro 維持 no-op。
- `tests/math_test.c` 新增 serial caller-thread fallback 與兩-worker pool state equivalence fixture。相同 fixed-step input 後逐 node exact 比較 current／previous positions，並比較 awake／dirty／gust／wind state；最後重設兩個 simulation owner 並恢復 worker pool。
- 已更新 `docs/IMPLEMENT_DETAIL.md` §14.31、`docs/IMPLEMENT_PLAN.md` §27、`docs/SILK_REF.md` §14.31、`docs/WORK_STATUS.md` §27；本檔完整覆寫為本輪報告。
- 未修改 HLSL，不需要改動 `docs/D3D_11_1_OPT_GUIDE`。本輪沒有必要複製 `native-d3d11-foundation` 原始碼；改動只使用本 branch 已有的 CPU job API，未移植 foundation 的 compute-owned GPU simulation。

## Recursive impact review

- Callback 的每一個 index 都落在唯一 range，且只寫 `simulation->positions[node]`；collision hull 在整個 phase 期間作 read-only input。不同 range 不會碰到同一個 node position。
- `silk_jobs_parallel_for` 返回前會等待所有 range 結束，所以 PBD 下一輪不會與 collision projection 重疊。Callback 不做 nested dispatch／wait／shutdown，不配置長生命週期資源。
- 沒有增加 heap、COM、D3D11 resource 或 cleanup owner；simulation state ownership 與 CPU/GPU boundary 不變。既有 serial fallback 和 callback failure propagation 仍在。
- 新 regression 若在目標機 exact comparison 失敗，應先停用此 partition 並查明 shared dependency／data race，不可略過比對繼續擴大平行化。

## Commits

- Source：`af185881fc04390da76cf84dacacffa6d8a23465`。
- Regression：`c95010a292d7afdd4d3df007f0cebe04d61dde38`。
- `IMPLEMENT_DETAIL`：`57ae61df1e6fbd457c9cb0e532741e338a38e4f7`；`IMPLEMENT_PLAN`：`8b9daf0f6d8d3c9c7b82e8b4f9026c1982b822ef`；`SILK_REF`：`a35ad9675ae682eeb4aa439b423b263d5cb809f1`；`WORK_STATUS`：`2fd9616821a2ff5342fad7c939e5584f67cd6f28`。

## 驗證與限制

- `tests/compile.log` 的 3,258,510 assertions、jobs tests、Debug／Release build、SM5 shader compile、package／PE audit，以及 `tests/debug.log` 的 2,379-frame runtime，都是本輪修改前的人工基線。未修改這些 log，也不把它們當成本輪 PASS。
- 目前執行環境無法使用目標 MSYS2 UCRT64／Windows SDK／D3D11.1 runtime，且無法在此啟動使用者的 Windows GPU 實機。因此本輪沒有執行 `scripts/build.sh debug`、`scripts/build.sh release`、`make test`、shader checker、PE audit 或實機 A/B benchmark。Source 與 test 已提交，不等於成功編譯或通過測試；目前沒有可誠實宣稱的性能改善數字。

## 下一步

1. 目標機重跑 `scripts/build.sh debug`、`scripts/build.sh release`、`make test`，特別確認 serial／parallel collision state exact comparison。
2. 用相同 StockingPose drag／release trajectory 再產生 Debug／Release log，檢查 `skirt.fixed.collision_projection`、`skirt.fixed_step`、`skirt.render_flush`、`skirt.render_upload`、整體 Release frame pacing 與畫面；只在結果支持時保留性能結論。
3. 接著完整整合原始 `silk.html` 的 `body.rotation.z`、`body.position.x`、`updateMatrixWorld(true)`，一併處理 renderer、skin／hosiery、picker、world-space drag anchor／plane、body quaternion、yarn-shadow light matrix 與 dirty generation。不得只旋轉 mesh。
4. 完成預設 skirt wool material 與剩餘 Stage 3A／3B／4 acceptance；維持白色 diagnostic background，直到使用者明確要求移除。
