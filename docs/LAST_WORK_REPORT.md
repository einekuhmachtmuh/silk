# 本輪工作報告（2026-12-21）

Repository：einekuhmachtmuh/silk  
Branch：native-d3d11-dev

## 1. 本輪結論

- 已讀取 `docs/WORK_PROMPT.txt`、上一輪報告、工作狀態、人工 build／debug logs，以及 `IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md)、`SILK_REF.md)；並對照 authoritative `silk.html` 的原始 `animate(ms)` fixed-step 路徑。
- 指定的兩份 30 秒 profiler JSON 有有效的 CPU stage 與 asynchronous GPU timer samples。兩份均顯示低 effective RAF（8.35–9.16 Hz）、callback CPU mean 約 90–99 ms，以及 sceneRender GPU mean 約 30–31 ms。這是後續 attribution 線索，不足以單獨指定某個 shader／mesh；nested CPU stages 不可相加，rendererSubmit 不是 GPU time。
- 使用者回報的 `fixedSteps=0` 已定位為 test-only reference clock 的浮點時間量化，不是 authoritative solver 或 physics regression。已修正測試 harness 的 clock contract，並讓 repeatability utility 拒絕與舊 clock mode 混比。
- Stage 5 correctness freeze 仍未完成：尚未取得 ordinary／rise 的真實 150-step capture，更沒有完成重複性、tolerances、native comparator 與 regression acceptance。

## 2. 指定效能資料

| 指標 | `1797857324302` | `1797857407858` |
|---|---:|---:|
| Rendered frames | 276 | 252 |
| Effective RAF | 9.16 Hz | 8.35 Hz |
| Callback CPU mean | 90.084 ms | 98.536 ms |
| Fixed steps | 1,361 | 1,247 |
| Physics mean | 12.187 ms | 15.356 ms |
| Skirt step mean | 26.233 ms | 26.900 ms |
| Skirt flush mean | 30.557 ms | 30.440 ms |
| Renderer submission mean | 2.686 ms | 2.731 ms |
| Scene GPU mean | 30.398 ms | 31.436 ms |
| Yarn shadow GPU mean | 3.756 ms | 4.412 ms |

兩份 JSON 均為 Chrome 159／Windows 10、1920×911、DPR 1、30,000 ms。GPU timer extension 可用，disjoint／errors／dropped／skipped 均為 0，結束時分別有 5／6 個 query pending。Perf capture 的 rendered callbacks 實際 fixed step 數為 4–5，zeroFixed=0；它們不是 fixed-step reference capture，不能拿來證明後者的 clock contract。

來源：
- [silk_M_perf_1797857324302.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797857324302.json)
- [silk_M_perf_1797857407858.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797857407858.json)

## 3. fixed-step clock 錯誤與修正

原 harness 在 capture 開始時設 `lastClock=windEpoch`，每步呼叫 `animate(windEpoch+(i+1)*STEP_SECONDS*1000)`。測試頁的 `animate(ms)` 再以 `(ms-lastClock)/1000` 重建 dt。這次回報：

- Expected `1/90`：`0.011111111111111112`
- Reported dt：`0.011111111111110858`
- Difference：`-2.5326962749261384e-16`

Accumulator 為 0 時，該略小的 dt 不滿足原本嚴格的 `accumulator >= step`，因此 fixedSteps 為 0。若以 epsilon 放寬 solver gate，會掩蓋測試時鐘問題，也會改變待驗證的 solver acceptance；本輪沒有採用此作法。

修改 [tests/html_test/silk_M.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M.html)：
- Harness 對每個人工 callback 直接提供與 solver step 相同的 `fixedDtSeconds=1/90)，不從 absolute timestamp subtraction 推導 dt。
- 直接提供當步 `fixedWindTimeSeconds=(stepIndex+1)/90)，capture path 的 `drape.step()` 直接使用它。
- Capture mode bypass 一般 idle-RAF gate，以確保 150 個 harness callback 都執行。
- 每步檢查恰好一個 fixed substep、dt 精確相等、accumulator 為 0、wind time 符合 step index；callback 與整體 capture finally 都清除 clock overrides。
- JSON metadata 新增 `clockMode=explicit-fixed-dt-and-step-wind-time`。

更新 [tests/html_test/reference_repeatability.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/reference_repeatability.html)：將 `clockMode` 列入 compatibility keys，並拒絕缺少或不同 clock mode 的資料，避免舊、新時計方式混比。

重要邊界：這些修改只作用於 test-only capture。一般 RAF clock、wind formula、idle gate、原本 strict accumulator condition 及 fixed-step solver order 保持不變；authoritative `silk.html` 沒有修改。

## 4. 檔案與 commits

- Test harness：commit [a630807459514a5f4d0fec839986a24cf2581822](https://github.com/einekuhmachtmuh/silk/commit/a630807459514a5f4d0fec839986a24cf2581822)，blob `e3c34e4167438371ab6cd37f704bcca15d0df9be`。
- Repeatability clock contract：commit [0237e2d67f678c244fad37f16510aba81168dacc](https://github.com/einekuhmachtmuh/silk/commit/0237e2d67f678c244fad37f16510aba81168dacc)，blob `b3f690fc18bc13a9372e027e89df8a020c927b47`。
- [IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md) §10.3：commit [1a066ac548c51ce6dd80d742ac639775fc0c6880](https://github.com/einekuhmachtmuh/silk/commit/1a066ac548c51ce6dd80d742ac639775fc0c6880)，blob `d94999c26688af5773d1e6182f6da6a3f1acef7e`。
- [WORK_LOG.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_LOG.md) §63：commit [3dbd800de13b3f4c63bf67a878ca69e6168cb0b7](https://github.com/einekuhmachtmuh/silk/commit/3dbd800de13b3f4c63bf67a878ca69e6168cb0b7)，blob `d7842e65599e8462f2819de31fd130639b3548d9`。
- [WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md)：commit [c4ef7a937f9ab1b672af9b4334efebe787e0c638](https://github.com/einekuhmachtmuh/silk/commit/c4ef7a937f9ab1b672af9b4334efebe787e0c638)，blob `391286b1ffd3ba0887d3772f3787167dd661ae76`。
- 本文件完整覆寫，記錄本輪結論及尚未完成的 acceptance。

## 5. 驗證與遞迴影響

已完成：
- 修改後 `animate()`、reference capture harness、repeatability utility inline script 通過 V8 Function syntax parsing。
- Synthetic arithmetic regression 重現舊 dt：從零 accumulator 得到 0 substeps。
- 使用 direct `STEP_SECONDS` 的 synthetic 150-frame run 得到 150 substeps；每 frame 恰好一個且 accumulator 每步歸零；wind-time sequence 等於 `(i+1)/90)。
- Source checks 確認 clockMode metadata、repeatability compatibility validation、每步 clock assertion 和兩個 override 的 cleanup。

遞迴 impact review：
- 只改 `silk_M.html) 的 reference-capture clock adapter、idle gate bypass、metadata／assertions，以及下游 repeatability utility validation。
- 沒有改 `silk.html)、geometry／picking／patch builder、`physics()`、`drape.step()` formulas／constraints、render update order、camera/pointer interaction、native C／HLSL／CSO／ABI、build scripts、native tests 或 package。
- `tests/compile.log`、`tests/debug.log` 完全未更動；沒有使用 `native-d3d11-foundation` source。

驗證限制：
- V8／synthetic checks 不等於真實 Chrome／WebGL／GPU integration。本輪未在目標 Chrome 執行 ordinary／rise reference capture，未產生 150-frame JSON，也未實測 File System Access 寫檔。
- 本輪未執行 Windows/UCRT64 Debug／Release build、native regressions 或 D3D11 runtime。既有人工 logs 的 PASS 僅適用其記錄的 source revision，不能宣稱本輪 build/runtime PASS。

## 6. 下一個 gate

1. 在目標 Chrome 載入更新後的 `silk_M.html`，先執行 ordinary 與 rise 各一次，確認每份都有 150 frames 且成功寫檔。
2. ordinary 與 rise 分別重複 capture 至少兩次，使用更新後的 `reference_repeatability.html` 驗證初始 pick／環境／clock compatibility 及逐欄位 repeatability。
3. 依真實比較結果建立 per-field tolerances，完成 native decoder／comparator 並接入 regression。
4. Stage 5 完成前，不改 authoritative stocking／skirt solver 或開始 HLSL／D3D11 optimization。

