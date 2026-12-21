# 本輪工作報告（2026-12-21）

Repository：einekuhmachtmuh/silk  
Branch：native-d3d11-dev

## 1. 本輪依據與工作範圍

已先閱讀 [docs/WORK_PROMPT.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)，再核對 [docs/IMPLEMENT_PLAN.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_PLAN.md)、[docs/IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md)、[docs/SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md)、authoritative [silk.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html)，以及目前 test page、work status／logs、兩份使用者指定的 JSON。

Plan／Detail 的硬性前提仍然適用：**Stage 5 correctness freeze 尚未完成前，不得修改 authoritative CPU solver**。目前缺少經重複性驗證的 ordinary／rise HTML fixed-step goldens、per-field tolerances 與 native comparator。這一輪因此選擇修正 test-only profiler，沒有進入 native solver／renderer／shader optimization。foundation branch 未用於本輪實作；沒有大段複製其原始碼。

## 2. 專案工作狀態

Native 專案既有狀態依本 branch 的 [WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md)、[tests/compile.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/compile.log) 與 [tests/debug.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/debug.log) 判讀：

- Native scene／geometry／camera-input／stocking CPU solver／skirt CPU simulation／D3D11 renderer 與專用 material passes 已 source-integrated。
- 目前保存的 Debug build regression 記錄為 3,272,315 assertions PASS、stocking-to-skirt serial／parallel trajectory 113 steps matched、jobs／wool tests PASS、Win32 integration 17/17 PASS；Debug／Release 各 19 個 SM5.0 shader entrypoints 與 package／PE audit PASS。
- 目前保存的 Debug runtime log 記錄 D3D11 Feature Level 11_1、renderer/material resources 初始化、176 frames 正常 shutdown，以及局部 CPU／GPU metrics。
- 上述 log 是本 branch 先前實測記錄，不是本輪重新建置或執行的結果。**本輪沒有重跑 Windows/UCRT64 build、native regression 或 D3D11 runtime**；人工 logs 沒有修改。
- Stage 5 correctness freeze、逐材質 pixel/reference acceptance、120D 實物 calibration、clean-machine deployment 與真實 OS focus-loss／滑鼠硬體驗收仍未完成。

## 3. 指定兩份性能 JSON

### 3.1 第一份：silk_M_perf_1797853407860.json

Source：[tests/html_test/silk_M_perf_1797853407860.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797853407860.json)  
Blob：`f0f723edeb65fee24acac240c88373e053700ff5`

Chrome 159／Windows 10，1920×911、DPR 1，30 秒 capture：

- 328 callbacks、322 rendered frames、effective RAF 10.89 Hz。
- Rendered callback CPU mean 80.445 ms；1,544 fixed steps，平均 4.795 steps／rendered frame。
- CPU mean：`reflexPose` 13.119 ms、`physics` 8.761 ms、`skirtStep` 23.570 ms、`fixedStepTransaction` 32.417 ms、`skirtFlush` 27.529 ms、`rendererSubmit` 2.577 ms。
- GPU query：`sceneRender` n=320、mean 28.728 ms、p50 31.011 ms、p95 32.535 ms；`yarnShadow` n=321、mean 3.101 ms、p50 4.897 ms、p95 6.389 ms。dropped／disjoint／errors／skipped 均為 0，pendingAtEnd=3。

這是本次兩份資料中 GPU sample count 與 rendered frame 數相符的一份，但當時程式仍有跨 capture 累加風險；JSON 沒有 page-session marker，故仍保守視為 provisional，不能直接當成已凍結的獨立 GPU baseline。

### 3.2 第二份：silk_M_perf_1797853462015.json

Source：[tests/html_test/silk_M_perf_1797853462015.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797853462015.json)  
Blob：`86a0e7a3584909153527810269c09b8afd70fb10`

相同 browser／viewport／DPR，30 秒 capture：

- 311 rendered frames、effective RAF 10.32 Hz。
- Rendered callback CPU mean 79.684 ms；1,487 fixed steps，平均 4.781 steps／rendered frame。
- CPU mean：`reflexPose` 11.313 ms、`physics` 10.283 ms、`skirtStep` 23.188 ms、`fixedStepTransaction` 33.560 ms、`skirtFlush` 27.507 ms、`rendererSubmit` 1.869 ms。
- GPU query 數量卻為 `sceneRender` 628、`yarnShadow` 630，約為 311 rendered frames 的兩倍。

Source audit 找到原因：舊版 `createGpuTimer().start()` 沒有清空 closure-scoped GPU sample arrays 與 dropped／disjoint／errors／skipped counters。同一頁面連續錄製時，第二份 JSON 會累加上一份 GPU query results。File System Access handle 會在同一頁面工作階段重用，因此這是實際可行的使用路徑。舊 JSON 未記錄頁面是否重載，無法單靠 JSON 證明兩次 capture 一定在同一 page session；基於 sample count 與已確認的 source defect，**第二份 GPU 統計不作獨立測量解讀**。其 CPU frame/stage summary 是每次新建 report，仍可解讀。

### 3.3 可支持與不可支持的結論

- 兩次 CPU profile 均顯示 skirt `drape.step` 約 23.2–23.6 ms／rendered frame、`drape.flush` 約 27.5 ms、reflex/pose 約 11.3–13.1 ms。它們是 parent scopes；子階段包含在 parent 內，不能把 parent 和 children 再相加。
- 第一份的主場景 GPU p50 約 31 ms 是需要重新驗證的高成本候選；沒有逐物件 GPU query，不能歸因到特定 shader、mesh 或材質。
- `rendererSubmit` 是 CPU-side WebGL submission，不是 GPU 執行時間。GL draw／buffer API 計時又巢狀於 renderer submission，不可重複相加。
- 最慢的 CPU `renderBufferDirect` 呼叫多次對應 yarn-shadow caster mesh（18,189 positions／104,928 indices），單次約 11–17 ms；這不是 GPU elapsed time，也不足以單獨證明該 mesh 是 GPU root cause。
- Pointer raycast 只在 pointerdown 事件取樣，兩次分別 35、67 筆；不是每幀連續 picking。Buffer upload 約 2.1 MB／rendered frame，屬觀察數據。
- 兩份 capture 都是未固定輸入軌跡的 unscripted performance runs，不是 A/B 測試，也不是 Stage 5 correctness oracle。

## 4. 本輪實作

### 4.1 HTML CPU substage attribution

對照 [silk.html skirt drape source](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L40922-L41348)、[reflex／pose source](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L43325-L43415) 及 [SILK_REF.md skirt execution contract](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md#L1320-L1490)，在 `tests/html_test/silk_M.html` 現有函式 phase 邊界加入測量：

- `drape.step`: `skirtAir`（updateAir）、`skirtIntegration`（node force／Verlet）、`skirtConstraints`（三輪 in-place PBD、pin 與 collision）、`skirtQuietTail`。
- `drape.flush`: `skirtFlushMapping`、`skirtFlushSeparation`、`skirtFlushNormalsBounds`、`skirtFlushHemFacing`、`skirtFlushEdgeShadow`。
- `tickReflex`／`setLegPose`: `reflexStateUpdate`、`reflexPoseApply`、`reflexNormalRebuild`、`reflexBoundsRebuild`、`reflexJoinedNormals`。

報表 metadata 標記 `profilerVersion=2026-12-21-substage-v1`，並明示 child scopes 巢狀於 `reflexPose`、`skirtStep)、`skirtFlush` parent scope，不可重複加總。

Source commit：[a3ef0ba37646a5c0ff0dc2be915a971259d03940](https://github.com/einekuhmachtmuh/silk/commit/a3ef0ba37646a5c0ff0dc2be915a971259d03940)

### 4.2 GPU timer 每次 capture 重設

修正 `createGpuTimer().start()`：每次新 capture 清空 `yarnShadow`／`sceneRender` sample arrays，並重設 dropped／disjoint／errors／skipped counters 與 active scope。這防止同一頁面連續錄製時將不同 JSON 的 GPU samples 累加在一起。

Source commit：[97e53aa0cf76fd342fdef2b70dc9ac831f8c4f53](https://github.com/einekuhmachtmuh/silk/commit/97e53aa0cf76fd342fdef2b70dc9ac831f8c4f53)  
最終 test-page blob：`cccb52f8ef40c29e6a3a328328cff61eb3bd449e`

### 4.3 文件更新

- [IMPLEMENT_DETAIL.md §10.3](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md#L1599-L1635)：新增 CPU substage 定義、parent-child 計時關係、GPU query reset 與舊版累加問題。Commit：[67f2e0e34e7f0835d2892b1d192680066ba85533](https://github.com/einekuhmachtmuh/silk/commit/67f2e0e34e7f0835d2892b1d192680066ba85533)。
- [WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md)：新增最新兩份 JSON 的數據、GPU 第二份的失效 caveat、source commits、驗證界線及下一 gate。
- [WORK_LOG.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_LOG.md)：新增第 60 節，記錄 JSON 判讀、source audit、修改、遞迴影響與驗證。
- 本文件覆寫為本輪報告。

## 5. 遞迴影響檢查

- 新增的 CPU timers 只在 `window.__silkProfiler.current` 存在時執行；未錄製時不呼叫額外計時。沒有更動 force equation、Verlet integration、PBD link order、collision ordering、quiet-tail blend、simulation-to-render mapping、separatePanels、normal/bounds update 或 reflex state transition。
- GPU reset 只影響 test-only query report buffers／counters；不改 query availability polling、nonblocking policy、WebGL render commands 或 shader。
- 沒有修改 authoritative `silk.html`、reference capture input／clock／snapshot、native C／HLSL／CSO／ABI、Makefile／build scripts、pointer handling、File System Access writer、`silk_M_chrome.bat`、人工 build/debug logs。
- 未使用 foundation branch source，沒有把外部分支程式碼直接移植進本 branch。

## 6. 驗證

### 已完成驗證
- 修改後 HTML main script 與 profiler script 均通過 V8 Function syntax parsing。
- 抽取修改後同一 `createGpuTimer()` 函式，以 mock WebGL query context 連續執行兩輪。第一輪測得 scene 4 ms 並注入 disjoint/drop；第二輪測得 scene 7 ms。結果第一輪 n=1、mean=4、dropped=1、disjoint=1；第二輪 n=1、mean=7、dropped=0、disjoint=0，確認每次 start 都重設 sample arrays／diagnostic counters。
- GitHub read-back 已確認 test-page、IMPLEMENT_DETAIL、WORK_STATUS、WORK_LOG 的來源版本及更新成功。

### 未執行驗證
- 未在目標 Windows Chrome／GPU 重新錄製 profiler，故尚未實測新的 substage JSON 或 per-capture GPU reset 的真實 driver 行為。
- 未執行 MSYS2 UCRT64 Debug／Release build、native regressions、D3D11 runtime、真實 filesystem picker／檔案寫入。
- 未重拍或比對任何材質 reference image；本輪不涉及視覺改動。
- 原有 `tests/compile.log`／`tests/debug.log` 未修改，其 PASS 不構成本輪變更的驗收證據。

## 7. 下一個工作 gate

1. 在目標 Chrome 重新載入目前 test page，固定 browser／GPU／driver、viewport／DPR、camera、lighting，連續錄製至少兩份 30 秒 profiler；逐份確認 GPU sample count 不跨 capture 累加、query errors/disjoint/pending boundary 合理，並取得新增的 skirt/reflex CPU substages。
2. 再分別執行 ordinary 與 rise fixed-step reference capture，各至少重複兩次；比較初始狀態、150 個 fixed steps、逐欄位 state repeatability。
3. 建立 native decoder／per-field comparator 與 tolerances，完成 Stage 5 correctness freeze。只有完成後，才可依新 profiling 數據評估並實作 authoritative solver／renderer optimization。
4. 若後續修改 native source，依 WORK_PROMPT 對依賴關係遞迴檢查，執行規定的 Debug／Release build、regressions、D3D11 runtime 與視覺 acceptance；不得以本輪 test-only 驗證替代。

