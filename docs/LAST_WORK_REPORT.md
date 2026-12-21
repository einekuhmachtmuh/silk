# Native D3D11 本輪工作報告

日期：2026-12-21  
分支：native-d3d11-dev

## 結論

本輪完成 test-only HTML fixed-step reference exporter 的 V2 compact snapshot 格式，以及 repeatability utility 的 V1／V2 validation。150 個 fixed steps 與每一步動態 solver state 均保留；完整 render-derived arrays 改為 9 個 checkpoints。同步更新 IMPLEMENT_DETAIL §10.3、WORK_STATUS、WORK_LOG。

未修改 authoritative silk.html、native C／HLSL／CSO／ABI、build scripts、native tests 或人工 logs。Stage 5 correctness freeze 尚未完成。

## 最新 profiler captures

| 指標 | ordinary | rise |
|---|---:|---:|
| Capture | 30 s | 30 s |
| Rendered frames | 274 | 321 |
| Effective RAF | 9.10 Hz | 10.64 Hz |
| Fixed steps | 1,352 | 1,574 |
| Callback CPU mean | 87.918 ms | 82.913 ms |
| skirtStep mean | 26.779 ms | 26.995 ms |
| skirtFlush mean | 30.364 ms | 31.386 ms |
| hem-facing child mean | 14.545 ms | 15.010 ms |
| CPU rendererSubmit | 2.008 ms | 2.040 ms |
| GPU sceneRender | 29.778 ms | 28.597 ms |
| GPU yarnShadow | 4.266 ms | 3.204 ms |

CPU skirtConstraints 是 skirtStep 子階段；hem-facing 是 skirtFlush 子階段，不得與 parent 相加。GPU query 為非同步 pass elapsed，rendererSubmit 是 CPU submission。兩份 capture 都是 unscripted 30 秒 profiler runs，frame／fixed-step 數與 interaction states 不同，不是 matched A/B，也不包含 150-step correctness state。

來源：
- ordinary：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797859895166.json
- rise：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797859963705.json

## 150-step exporter V2

V1 每一個 fixed step 都重複輸出 skirt render position／normal、hem-facing position／normal、edge-shadow pixels，以及 stocking patch node 的 rest／position／normal／stretch 和 stitch copies，導致資料量龐大。

V2：
- 保留 150 steps、每步 1/90 s、release step 45、固定 input trajectory 與 wind clock。
- 每一步保留 stocking node displacement／velocity／previous position（8 Float32/node）、leg pose／collider centers、reflex／swing／body matrix、sparse contact、完整 drape dynamic arrays、input 與 clock。
- Static topology、rest、constraint links、collider setup 及 render mapping 只在 initial 保存。
- Stocking derived node／copy outputs 及 skirt／hem／edge-shadow render arrays，完整保存於 frame indices [0,44,45,46,74,119,132,133,149] 九個 checkpoints。
- schemaVersion=2 與 metadata 明示 capture layout。下載狀態顯示原始 JSON 與 gzip byte size。
- Repeatability utility 保留 V1 支援，並驗證 V2 的 150-step dynamic states、九個 checkpoint 的 presence／layout／descriptor；不同 schema version 不可混比。

這保留每一步模擬 state，但完整 render vertex arrays 不再每步留存。這與 IMPLEMENT_PLAN §8.1 的 per-step render-vertex reference 要求尚有差距；不能以 V2 exporter 自動宣稱 Stage 5 已完成。必須先以實際 native acceptance 決定 9 點是否足夠；若不夠，下一個方案應是避免靜態重複資料的 streaming／binary trajectory，而非減少 solver steps。

## 遞迴影響與驗證

- 只修改 tests/html_test/silk_M.html 的 snapshot serialization、tests/html_test/reference_repeatability.html 的 schema validation，以及 docs/IMPLEMENT_DETAIL.md、docs/WORK_STATUS.md、docs/WORK_LOG.md、本報告。
- 新 serializers 只讀取既有狀態陣列；沒有更動 solver formulas、state owner、physics／drape ordering、clock、input、contact、flush 或 rendering behavior。
- V8 Function syntax parsing：capture harness、comparator 均 PASS。
- Synthetic tests：ordinary／rise V2、V1 backwards compatibility、150-frame／9-checkpoint layout、8-float/node dynamic state、7-float/node／copy derived outputs、empty patch，以及 missing checkpoint／corrupt initial／missing metadata rejection均 PASS；過程中修正 comparator `geometryKeys` scope bug，修正後完整重跑通過。
- 新 commits：
  - tests/html_test/silk_M.html: 896da4445808f39a6a2ee602dc65cf51638bb317；blob fff5465388da7a355a69bed778f33e6272b17263
  - tests/html_test/reference_repeatability.html: 224daf7e2d69422a58d6686b5ee597acbc6b3783；blob e605855d0ac25b982659868ccf81f57237439afc

未執行目標 Chrome／WebGL 實際 ordinary／rise 150-step capture，未量得 V2 真實 gzip 大小，也未驗證 Chrome File System Access 寫檔；未執行 Windows/UCRT64 Debug／Release build、native regression、D3D11 runtime 或實機 GPU tests。人工 logs 未更動，其既有 PASS 不代表新 source 已通過實機驗收。

## 專案 gate

Stage 5 仍 pending：ordinary／rise 各至少重複兩次 V2 capture；檢查 repeatability 並根據實測建立 per-field tolerances；完成 native decoder／comparator 並接入 regression；另須處理 IMPLEMENT_PLAN §8.1 的 per-step render-vertex oracle 覆蓋差距。Stage 5 前不修改 authoritative stocking／skirt solver 或 HLSL。
