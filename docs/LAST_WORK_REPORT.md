# Latest Work Report — 2026-12-21

## 本輪結論

本輪完成的是測試量測工具的補強：修改 `tests/html_test/silk_M.html`，使 15 秒 profiler 直接記錄真正執行的 1/90 s fixed-step 次數，並對 HTML frame pipeline 分段計時、量測 WebGL upload bytes。沒有修改 production `silk.html`、native C/HLSL solver、renderer、camera 或 build system。

這不等於完成 Stage 5 correctness freeze，也不等於完成效能瓶頸歸因：新 profiler 尚未在瀏覽器執行，必須取得新 JSON 後才能判斷各階段成本。原先兩份 JSON 樣本太少，不能作穩態 FPS 基準。

## 既有 HTML 數據判讀

- `silk_M_perf_1797840690685.json`：5 frames；`avgFPS=0.9`；`avgMainThreadMs=421.940`；p95／max callback 約 966.8 ms。
- `silk_M_perf_1797840713812.json`：6 frames；`avgFPS=1.0`；`avgMainThreadMs=241.433`；p95／max callback 約 316.3 ms。
- 兩份紀錄均為 Chrome 159、1920×911、DPR 1、fixed-step target 11.1111 ms。只有 5／6 個 callback samples，且 RAF intervals 多落在約 0.7–1.3 秒；因此它們只能證明當次採樣 callback 很慢，不能代表穩態 FPS。
- 舊版 `estimatedSubsteps` 由 `min(frameDelta,55ms)` 推算，沒有讀取真正 accumulator；新版本已移除此代理欄位。
- 舊版 WebGL draw counter 只看部分 draw methods／TRIANGLES，buffer counter 只看 `bufferSubData` calls，欠缺 instanced/strip/fan 與上傳 bytes。

## 本輪程式修改

`tests/html_test/silk_M.html` 的新測量內容：

1. 15 秒擷取；記錄每個 RAF callback 的 CPU duration、frame interval、clamped display dt、substep 後 accumulator remainder、實際 fixed-step count。
2. 分段 CPU timing：camera update、`tickReflex`、contact clear、HTML `physics(step)`、`drape.step`、fixed-step transaction、`drape.flush`、body transform、stocking derived data、UI/uniform、`yarnShadows`、CPU-side renderer submission。
3. WebGL counters：indexed／non-indexed／range／instanced draw calls；TRIANGLES／TRIANGLE_STRIP／TRIANGLE_FAN 推估 triangle primitives；`bufferSubData`／typed-array `bufferData` upload calls／bytes，以及 numeric `bufferData` allocation bytes。
4. JSON summary 包含 sample count、mean、p50、p95、max、rendered／idle／hidden frame counts、fixed-step 統計及各階段分布。

`docs/IMPLEMENT_DETAIL.md` §10.3 已記錄量測範圍與限制；`WORK_STATUS.md`、`WORK_LOG.md` 已同步。

## 執行語意與影響檢查

- 所有數學更新、1/90 s step、accumulator、contact clear → `physics` → `drape.step` 順序、flush 位置與 render ordering 都保持不變。只有 profiler recording 時才執行 stage 的 `performance.now()` 計時。
- `fixedStepTransaction` 包含 contact clear、physics、drape step 的子 scope；callback、transaction 與子 scope 是巢狀時間，不可互相相加。
- `rendererSubmit` 是 CPU-side WebGL submission，不是 GPU 執行時間或完成時間；triangle primitives 是 draw mode/count 推估；不含 multi-draw extensions。
- WebGL wrappers 保留 receiver、arguments 和原方法呼叫；無同步 GPU readback、flush、shader、camera、drag state、solver、native source 或人工 log 變更。
- 未複製 `native-d3d11-foundation` 程式碼。

## 最新 native 驗證基線

- `tests/compile.log` blob `719fb9f278359bffe9006a879761d7eaa61cffe0`：Debug math／profile／geometry／skirt 3,272,315 assertions PASS；native serial／parallel trajectory 113 steps matched；jobs、wool、Win32 replay 17/17 PASS；Debug／Release 各 19 個 SM5.0 entries，package／PE audits PASS。Release 不執行 standalone regressions。
- `tests/debug.log` blob `293005da7893718b6d3e8a5f89fb5bc36c4f1bcd`：D3D11 FL 11_1 app runtime 176 frames，正常 shutdown；13 CPU metrics、2 GPU metrics、4 dropped queries、0 errors；scene draw 27.8526 ms (n=172)、yarn shadow 0.7736 ms (n=77)。它們只是局部 scope，不是完整 frame time／FPS。
- 上述人工 log 是本輪讀取的最新 repository 基線，沒有修改；其 source coverage 僅限 log 記錄的那次 build/runtime。它們不驗證本輪 HTML profiler。

## 驗證限制與下一步

- V8 syntax parsing 已通過：新 `animate()` function 與 profiler script 均能成功解析；七組 source replacement anchor 均唯一。
- 隔離 mock RAF／DOM 測試通過：錄製、frame capture、15 秒到期、JSON export 與 summary aggregation 正確（2 frames、3 fixed steps）。mock WebGL 測試通過：4 draw calls、20 個推估 triangle primitives、20 upload bytes、2,048 allocation bytes。這些只驗證 profiler 邏輯，不是 Chrome／GPU 實機測試。
- 沒有可用的 browser runtime 來執行本輪修改，故沒有聲稱生成新 JSON、瀏覽器量測 PASS 或畫面驗收 PASS。
- 本輪未在 Windows/UCRT64 執行 `scripts/build.sh debug/release`、native tests 或 D3D11 runtime；沒有修改 compile.log/debug.log。
- Stage 5 仍未完成：新 profiler 只收集 timing，不收集 stocking node／velocity、collision/chart-copy、contact field、skirt pos／prev 的逐 fixed-step golden states。仍須建立獨立 HTML reference capture 與 field tolerances，再接入 native regression；不能將 profiler JSON 或 native serial／parallel 自我比較充作 HTML oracle。
- 下一步先在固定 viewport／DPR、camera、lighting、browser/GPU 下重跑 15 秒 profiler，並明確重複相同的 idle／camera／ordinary-drag／rise-drag 操作情境，取得新 JSON；完成瓶頸歸因後再依 Stage 5 oracle 與 profiling 結果選擇 native implementation slice。效能測試不需要截圖。

