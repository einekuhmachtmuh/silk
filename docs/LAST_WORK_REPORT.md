# 本輪工作報告（2026-12-21）

Repository：einekuhmachtmuh/silk  
Branch：native-d3d11-dev

## 1. 工作目標與依據

依序閱讀 `docs/WORK_PROMPT.txt`、本報告、`docs/WORK_STATUS.md`、`tests/debug.log`、`tests/compile.log`，再核對 `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、authoritative `silk.html` 與 `tests/html_test/silk_M.html`。工作範圍依目前 Stage 5 correctness gate 判斷；未使用 `native-d3d11-foundation` source。

## 2. 工作狀態與最新測試資料

- Native core scene、geometry、camera／input、stocking CPU solver、skirt CPU simulation、renderer／material paths 已 source-integrated。人工 `tests/compile.log` 記錄 Debug／Release build、19 個 SM5.0 entrypoints、package／PE audit PASS；Debug regression 有 3,272,315 assertions、113-step native serial／parallel trajectory match、jobs／wool PASS、Win32 input 17/17 PASS。人工 `tests/debug.log` 記錄 D3D11 Feature Level 11_1 初始化成功、Debug app 176 frames 正常 shutdown，以及相應 CPU／GPU scopes。
- Stage 5 correctness freeze 仍未完成：缺少獨立 HTML fixed-step golden dataset 的重複性結論、per-field tolerances 與 native comparator。現有 native serial／parallel matching 只證明兩條 native path 在該 trajectory 相同，不代表符合 HTML。
- `silk_M_perf_1797852364549.json`（blob `0c48c1d395d06b87021e2f9362565dbc062dbe5c`）：30 秒／Chrome 159／Windows 10／929×973／DPR 1；257 callbacks、246 rendered frames、effective RAF 8.51 Hz；callback CPU mean 99.857 ms；1,195 fixed steps。主要 per-rendered-frame mean scopes：reflexPose 16.837 ms、physics 19.111 ms、skirtStep 26.437 ms、fixedStepTransaction 45.684 ms、skirtFlush 31.765 ms、rendererSubmit 2.084 ms。renderCalls 保存上限 4,096，另 overflow 1,409。
- `silk_M_perf_1797852527077.json`（blob `02b83bba2608a399b4eb3947da0dff0e8d8c3dde`）：相同 browser／viewport／DPR；297 rendered frames、effective RAF 9.84 Hz；callback CPU mean 87.963 ms；1,457 fixed steps。reflexPose 15.256 ms、physics 10.450 ms、skirtStep 26.386 ms、fixedStepTransaction 36.938 ms、skirtFlush 29.212 ms、rendererSubmit 1.911 ms。renderCalls overflow 2,595；glApiCalls overflow 1,417。
- 兩份性能報表的 GPU timer extension 均 unavailable（`EXT_disjoint_timer_query_webgl2` 不支援），沒有 GPU elapsed samples。RendererSubmit 是 CPU-side WebGL submission；fixedStepTransaction 包含內部 stages，不能重複相加。這兩份 unscripted performance captures 不能作 correctness oracle 或證明 GPU bottleneck。

## 3. 本輪實作

- 根據 raw sample overflow，修正 `tests/html_test/silk_M.html` profiler：保留 raw `renderCalls[]` 前 4,096 筆及 `glApiCalls[]` 前 8,192 筆，但每一筆 intercepted render／GL call 的 duration 另行進入 per-pass／per-method numeric accumulators。
- `summary.renderBufferDirect` 的 count／distribution／byPass 及 `summary.glApiCpuMs` 的 method distribution／total 現在涵蓋整段 capture；分別使用 bounded top-K 保留全程最慢 16 筆 render calls 與 12 筆 GL API calls。Top-K 以未四捨五入的 duration 排序，輸出時才格式化。
- Summary 新增 raw samples stored／dropped 數字，並在 metadata 說明 raw timeline 是 bounded detail，而分布 summary 與 slowest list 涵蓋完整錄製期間。Per-call duration arrays 與 top-K 比較會增加少量 profiler overhead。本輪修正只影響後續 capture；舊 JSON 已被 cap 丟棄的 per-call raw records 無法從現存檔案重建。

Source commit：`835366fa774e329f1929cba575ed99e0756e87ab`  
Source blob：`dc413ec177d649912af4ed478eba0ca31b82c74b`

## 4. 遞迴影響檢查

- 修改只涉及 test-only profiler wrappers、summary aggregation、top-K retention、capture reset 與 metadata。
- 未修改 authoritative `silk.html`，亦未修改 test page 的 `animate()` 更新次序、`physics()`、`drape.step()`、`drape.flush()`、pointer handling、reference capture 的 synthetic clock／input trajectory、capture state snapshot 或 File System Access writer。
- 未修改 native C／HLSL／CSO／ABI、Makefile／build scripts、native tests、`silk_M_chrome.bat`，或人工 `tests/compile.log`／`tests/debug.log`。本輪不做 solver、renderer、shader 或 BVH optimization；Stage 5 gate 不變。

## 5. 驗證與限制

- GitHub read-back 的修改後 profiler inline script 通過 V8 Function syntax parsing。
- Synthetic test 使用 6,000 render durations、10,000 GL durations，確認完整 summary 分別得到 count 6,000／10,000、mean 3,000.5／500.05、p95 5,700／950、max 6,000／1,000；raw sample caps 4,096／8,192、dropped 1,904／1,808 均正確；top-K 保留完整輸入中最大的 16／12 筆。
- 以上只驗證 source syntax 與 aggregation helper，不等於 Chrome／WebGL runtime。**本輪未在目標 Chrome／GPU 重跑 30 秒 profiler，也未驗證新 JSON 在實際 overflow 下的輸出。**
- 未重跑 Windows/UCRT64 build、native regression 或 D3D11 runtime。人工 logs 保持原樣；其 PASS 只適用於 log 所記錄的 source／環境，不能視為本輪 test-page 修改的實機驗證。
- 尚未產生／分析新的 ordinary／rise reference capture JSON，因此 Stage 5 未完成。下一步仍是兩種 capture 各至少重複兩次，核對 150 steps、固定 dt、source metadata 與 repeatability，再建立 native decoder／per-field comparator 和 tolerances。

## 6. 同步文件

- `docs/IMPLEMENT_DETAIL.md` §10.3：commit `b5311359de73497a991721bb65afd5ad16fc66cb`；blob `26b6e90b093e09b331b3bad628ce64e15a90d518`。
- `docs/WORK_STATUS.md`：commit `d753a4522cc73cfdb74d882ff1a89b11ab684cc7`；blob `787771c309d76ab256d17e03a933ba1e65cff3f6`。
- `docs/WORK_LOG.md` §59：commit `c36ec6cd33948ca479308b4755c4a398129f0e5a`；blob `5b258163be6f8d1e4291e9ecc1c17892400e71bc`。
- 本文件依 `WORK_PROMPT.txt` 完整覆寫。
