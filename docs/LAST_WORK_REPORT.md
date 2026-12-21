# 本輪工作報告（2026-12-22）

## 1. 工作結論

已修正 `tests/html_test/silk_M.html` 的 V3 reference capture 錯誤 `Capture 失敗：nextFrameIndex is not defined`。根因是 `runCapture()` 的 `afterFrame` closure 使用 `nextFrameIndex`，卻沒有任何 lexical declaration；第一個 frame callback 因而拋出 `ReferenceError`，既有 error handler 隨後 abort 未完成的 JSONL 檔案。

已在每次 `runCapture()` invocation 內新增 `let nextFrameIndex=0`。普通與 rise capture 每次均從 frame index 0 起算，原有 150-step clock／index invariants 保留。更新了 IMPLEMENT_DETAIL、WORK_STATUS、WORK_LOG 與本報告。

## 2. 工作基線與專案狀態

- 工作分支：`native-d3d11-dev`。
- 已讀取 [WORK_PROMPT.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)、[IMPLEMENT_PLAN.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_PLAN.md)、[IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md)、[SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md)，並檢查目前的 [WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md)、[WORK_LOG.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_LOG.md)、[tests/compile.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/compile.log) 與 [tests/debug.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/debug.log)。
- 現有 compile log 記錄其所執行的 Debug build、shader compilation／package／PE audit、3,272,315 assertions、jobs／wool tests 及 Win32 input integration 17/17 PASS；debug log 記錄既有 D3D11 runtime smoke、互動與 shutdown diagnostics。這些紀錄保留不動，並只用於其明確涵蓋的 native build／test／runtime 範圍。
- V3 已具備每個 1/90 s fixed step 的 dynamic solver state 與 derived render output JSONL streaming exporter，以及 V1／V2／V3 repeatability reader。這次修正只解除 exporter 的 frame-counter runtime error；沒有產生新的 target-browser capture。
- Stage 5 correctness baseline 尚未 freeze。Stage 6 profiling／optimization 仍須等待 Stage 5 的 HTML oracle、tolerances 與 native comparison gates。

## 3. 原始碼修正

修改 [tests/html_test/silk_M.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M.html)：

- `runCapture(kind)` 在設定 `silkReferenceCapture.running=true` 後、capture try block 前宣告 invocation-local `let nextFrameIndex=0`。
- `silkReferenceCapture.afterFrame` 使用同一 lexical binding：先驗證 `fixedSteps===1`、`displayDtSeconds===1/90`、`accumulatorSeconds===0) 與預期 wind time，再用當前 index 建立 frame，之後才遞增。
- 外層 loop 原本的 `nextFrameIndex===i+1` 與 `capturedFrame.stepIndex===i` 檢查完全保留。每次 ordinary／rise capture 或失敗後重試都會建立新 counter，不會共用前一次狀態。
- 沒有把 counter 放到 `window`、共享 capture object 或全域 scope；其生命週期與唯一使用者 `runCapture()` invocation 相同。

## 4. 遞迴影響檢查

本次修改只補上 test harness 的區域變數 binding：

- **不變更 authoritative HTML：**`silk.html` 與其函式、公式及畫面語意未修改。
- **不變更 simulation：**`animate()`、1/90 s fixed dt、wind clock、150-step input trajectory、45-step release boundary、`physics()`、collision、contact deposit、`drape.step()`／`drape.flush()`、derived data 與 update order 均未修改。
- **不變更 capture format：**V3 header／frame payload、JSONL／gzip writer、File System Access、failure abort、source/test SHA metadata 均未修改。
- **不變更 comparator：**`reference_repeatability.html` 的 V1／V2／V3 validation、streaming read、numeric／typed-array comparison 與 EOF checks 均未修改。
- **不變更 native 專案：**C／HLSL／CSO／ABI、build/package scripts、native regression 及人工 logs 均未修改。這次錯誤沒有 native source 對應需求，因此未引用或移植 `native-d3d11-foundation` 原始碼。
- **文件取捨：**IMPLEMENT_DETAIL §10.3 補充 per-run frame-index ownership；WORK_STATUS、WORK_LOG、LAST_WORK_REPORT 同步。IMPLEMENT_PLAN 的 acceptance wording 未變，SILK_REF 索引對應的 authoritative source 未變，所以兩者不修改。

## 5. 驗證結果與界線

已執行的 source／synthetic checks：

- 修改後 reference-capture IIFE 通過 V8 syntax parsing。
- 靜態 scope assertion 確認 `nextFrameIndex` 宣告位於 `runCapture()` 內且先於 `afterFrame` closure；修改後共有一個 declaration 與六個 references。
- `reference_repeatability.html` inline comparator script 通過 V8 syntax parsing。
- Synthetic callback-loop 以固定 clock contract 執行 150 次，逐步驗證每次恰好一步、counter 由 `i` 變成 `i+1)、frame index 等於 `i)；首末 frame index 為 0／149，PASS。

**未完成的實機驗證：**目前執行環境沒有目標 Chrome DOM／WebGL／File System Access browser runtime，因此沒有實際點擊頁面執行 ordinary／rise capture，也沒有實際驗證 `CompressionStream`、檔案寫入、gzip read-back 或兩份真實 V3 JSONL 比較。V8 syntax 與 synthetic loop 只驗證這次 lexical fix 和 callback/index control flow，不等同 Chrome integration PASS。這次沒有重新執行 Windows/UCRT64 build 或 D3D11 runtime；既有人工 logs 沒有被改寫，也不宣稱它們覆蓋這次 browser capture。

## 6. Commits

- [V3 frame-counter 修正](https://github.com/einekuhmachtmuh/silk/commit/ee898cd3e15cf80da8d830afccec792b64a0980a)；新 `silk_M.html` blob：`96801a5a608f62ee1410e771b68ebb7c7b476431`。
- [IMPLEMENT_DETAIL §10.3](https://github.com/einekuhmachtmuh/silk/commit/be66f384215b951bb5d4e4938faad347a1336fcc)。
- [WORK_STATUS](https://github.com/einekuhmachtmuh/silk/commit/da59843c996af79028887421923023d4fbc8cdb1)。
- [WORK_LOG §68](https://github.com/einekuhmachtmuh/silk/commit/6f02b1de7c29ca26cc3e618569d3f2d58ce0a3d3)。

## 7. 下一個實作閘門

在固定 target Chrome、GPU／driver、viewport、DPR、camera 與 lighting 下，ordinary 與 rise 各至少執行兩份新的 V3 150-step capture，再用 `reference_repeatability.html` 比較相同 scenario。確認 repeatability 後，才有根據制定 per-field tolerances、完成 native decoder／comparator 並接入 native regression。未達成前不凍結 Stage 5 correctness baseline，也不修改 authoritative stocking／skirt solver 或 HLSL。
