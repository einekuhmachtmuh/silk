# 本輪工作報告（2026-12-23）

## 結論

已依 \`docs/WORK_PROMPT.txt\` 重新核對分支、最新工作報告／狀態、人工 \`tests/compile.log\` 與 \`tests/debug.log\`，並依 \`IMPLEMENT_PLAN.md\` §8.2／§8.5、\`IMPLEMENT_DETAIL.md\` §5.6 及 \`SILK_REF.md\` §14.17，完成一項 profile-guided CPU optimization：平行化 outer skirt 與 hem-facing mesh 的 bounds reductions，並加入 serial-reference regression。

- Source：[commit \`cf4f0c256a4810290c6d4e1c1eb91c2646fb5705\`](https://github.com/einekuhmachtmuh/silk/commit/cf4f0c256a4810290c6d4e1c1eb91c2646fb5705)，[src/skirt.c bounds implementation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/skirt.c#L1572-L1770)
- Regression：[commit \`19e017f05af012edc8db0b50270a0cdcd1d0f4aa\`](https://github.com/einekuhmachtmuh/silk/commit/19e017f05af012edc8db0b50270a0cdcd1d0f4aa)，[serial reference and direct-drag fixture](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/math_test.c#L3664-L3960)
- 文件同步：[IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/IMPLEMENT_DETAIL.md)、[SILK_REF.md §14.17](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/SILK_REF.md#L1536-L1575)、[WORK_LOG.md §40](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/WORK_LOG.md#plan-40)、[WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/docs/WORK_STATUS.md)。

**本次 source 與 test 已 GitHub read-back，並完成呼叫點、範圍索引、數值路徑、partial-slot ownership、synchronous join、失敗路徑與下游影響的靜態遞迴檢查。沒有目標 Windows/UCRT64 compiler、D3DCompiler 或 D3D11 runtime；因此本切片的 post-change Debug／Release build、regression、runtime visual acceptance 及效能收益仍是 pending。不能把修改前的人工測試紀錄當成本切片 PASS。**

## 工作基線

本次工作開始時 branch HEAD 為 \`409f1704920bdacec1f5cf70e74f6e4b5e751ee4\`，最後一個 source baseline 為 \`8536ac5734963a361207e1ed493da3962e0379c2\`。兩者之間六個 commits 只更新文件與人工測試 logs，未改 source；因此下列最新 logs 是本切片修改前、對應 source \`8536ac5\` 的有效基線：

- [tests/compile.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/compile.log)，blob \`ddb76ea56c1a19ccac80d3cbd214b8e81d6e9c8d\`：Debug math／profile／geometry／skirt suite 3,388,956 assertions；stocking-to-skirt native serial／parallel trajectory 113 fixed steps matched；jobs、deterministic wool tests PASS；Win32 input replay 17/17；Debug／Release app builds、19 個 SM5.0 shader entrypoints、package／PE audit PASS。Win32 \`WM_ACTIVATEAPP(FALSE)\` 是注入訊息，並非實體 Alt+Tab 測試；Release 依專案政策不執行 standalone regression executables。
- [tests/debug.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/tests/debug.log)，blob \`2bef558a654b66cb478117b1bc2a50f4f6cd0b48\`：D3D11 Feature Level 11_1、665 frames、29 CPU metrics、11 GPU metrics、4 dropped GPU query samples、0 GPU query errors，正常 shutdown。
- 主要 bounds scopes：\`skirt.render_flush.bounds\` n=664、平均 0.7582 ms；\`skirt.hem_facing.bounds\` n=665、平均 0.9178 ms。這是兩個不同 skirt meshes 的 Debug CPU scopes，不是完整 frame time，也不是本次修改後的量測。
- 使用者回報最新 Debug／Release 實機畫面正常；該視覺觀察是本次 source 修改前的 baseline。

## Source 與測試

\`silk_skirt_build_mesh_bounds\` 現採兩階段 reductions：

1. 每個 \`silk_jobs_parallel_for\` range 只寫自己的 \`SilkSkirtBoundsPartial\`，累積 finite-checked AABB minima／maxima；同步 join 後由 caller 合併。
2. 沿用 \`0.5 * (minimum + maximum)\` 的 double midpoint，存成原本 float \`bounds_center\`；第二次 parallel pass 以這個 stored float center 計算 squared distance，每個 range 各自保留 maximum；同步 join 後由 caller 合併、\`sqrt\`，再沿用 \`FLT_MAX\` check、float conversion 與 \`nextafterf(..., INFINITY)\` outward rounding。

Grain size 為 1,024，stack partial array 以最大 hem-facing mesh 25,965 vertices 為上限。現有 \`silk_jobs_parallel_for\` 會將每個 parallel range 保持在 minimum grain 以上，range 起點除以 grain size 可選出獨立 partial slot；無 worker pool、工作量不足或 queue fallback 時，callback 由 caller thread 執行。兩次 parallel dispatch 都在返回前完成 synchronous join，第二階段只在第一階段建立 float center 後開始。

\`tests/math_test.c\` 新增獨立 serial bounds reference，使用既有順序重算 AABB、float center、maximum squared distance、sqrt 與 outward rounding，並在 \`silk_test_skirt_direct_drag\` 的八步 near-limit flush fixture 中，分別精確核對 outer mesh 與 hem-facing mesh 的 \`bounds_center\`／\`bounds_radius\`。原有 finite position／normal、zero-or-unit normal、bounding-sphere containment、UV row consistency 與 cyclic hem ordering checks 保留。

## 遞迴影響檢查

- \`silk_skirt_build_mesh_bounds\` 的呼叫點僅涵蓋 hem-facing mesh initial build、hem-facing update 及 outer render-mesh flush；目前固定 topology 均不超過 25,965 vertices。
- Partial array 是 stack-owned；callback 在同步 join 完成前不會離開呼叫生命週期。每個 range 只寫獨立 partial，不需 atomic、mutex 或 shared reduction。兩個階段之間的 join 是必要資料相依屏障。
- AABB min／max 的 \`fmin\`／\`fmax\`、double midpoint、轉存 float center、以 float center 計算 radius 的語意、finite checks、\`FLT_MAX\` guard、sqrt 與 outward rounding 均保留。此切片沒有宣稱 bitwise identity 以外的畫面或效能結果；新的 serial reference 將驗證儲存結果一致性。
- 僅更新 derived \`bounds_center\`／\`bounds_radius\`。沒有修改 positions／normals／indices／UV、collision hull、stocking／skirt solver、PBD ordering、fixed-step、contact、dirty lifecycle、render flush stage order、GPU upload、renderer ownership、HLSL／CSO／ABI、camera／input 或 authoritative \`silk.html\`。
- 未新增 Debug timer labels；\`IMPLEMENT_PLAN.md\` §8.2／§8.5 已充分規範 profile-first 與 disjoint CPU reductions，故未修改該計畫文件。人工 \`tests/compile.log\`／\`tests/debug.log\` 未覆寫。

## 文件同步與驗證界線

已在 \`IMPLEMENT_DETAIL.md\` §5.6 記錄兩階段 bounds reduction 與 regression；更新 \`SILK_REF.md\` §14.17 的 source line anchors；新增 \`WORK_LOG.md\` §40；並覆寫本報告、更新 \`WORK_STATUS.md\` current checkpoint。以上僅說明已完成的 GitHub source／document read-back 與靜態檢查。

待目標 Windows/UCRT64 環境執行：

1. \`scripts/build.sh debug\`：確認完整 math／jobs／wool／Win32 regression，尤其兩個 serial bounds reference assertions 及原有八步 near-limit drag fixture。
2. \`scripts/build.sh release\`：重新確認 app／CSO build、19 個 SM5.0 entrypoints、package 與 PE audit。
3. D3D11 Feature Level 11_1 Debug／Release runtime：確認 outer／hem-facing geometry、bounds、正常畫面與 shutdown。
4. 在相同 scene／camera／drag／release-settling workload 重取 \`skirt.render_flush.bounds\` 與 \`skirt.hem_facing.bounds\` distributions，對照上方 baseline；GPU／FPS 結論不得由這兩個 CPU scopes 推論。

完成上述驗收前，source compile、regression、visual 與 performance status 一律保持 **pending**；不宣稱已實測 speedup。
