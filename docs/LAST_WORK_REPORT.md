# 本輪工作報告（2026-12-21）

Repository：einekuhmachtmuh/silk  
Branch：native-d3d11-dev

## 1. 工作基準與決策

本輪先閱讀 [WORK_PROMPT.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)、[IMPLEMENT_PLAN.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_PLAN.md)、[IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md)、[SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md)，並讀取目前 [WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md)、[WORK_LOG.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_LOG.md)、[tests/compile.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/compile.log)、[tests/debug.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/debug.log)、authoritative [silk.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html)、測試頁及兩份指定 JSON。

Plan／Detail 的 correctness gate 仍優先於性能改善：Stage 5 尚未完成 ordinary／rise HTML fixed-step golden 的重複性檢查、per-field tolerances 與 native comparator。兩份新 JSON 是未固定操作軌跡的 performance captures，不能代替 correctness oracle。因此本輪不改 authoritative stocking／skirt solver、collision、PBD constraint order、derived-data order 或 HLSL。未使用 native-d3d11-foundation 的程式碼。

## 2. 兩份性能 JSON 判讀

### 2.1 Capture 基本數據

來源：
- [silk_M_perf_1797855051198.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797855051198.json)，blob fe6d9f3a83232802c3930e5c96954cf4aca45189。
- [silk_M_perf_1797855095333.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797855095333.json)，blob 84540f9ca64dc0d33287be7403123c839b4fc90f。

兩份都是 Chrome 159／Windows 10、1920×911、DPR 1、30 秒、profilerVersion 2026-12-21-substage-v1；metadata 說明為 unscripted user interaction。

| 項目 | 第一份 | 第二份 |
|---|---:|---:|
| Rendered frames | 301 | 259 |
| Effective RAF | 9.97 Hz | 8.59 Hz |
| Callback CPU mean | 82.590 ms | 93.074 ms |
| Callback CPU p50／p95 | 75.5／128.2 ms | 90.6／149.5 ms |
| Fixed steps | 1,473 | 1,274 |
| Fixed steps／rendered frame | 4.894 | 4.919 |
| Buffer upload calls／bytes | 2,646／624,969,416 | 2,576／606,809,112 |

這些是各自 capture 的實際 callback／fixed-step 計數；不把 30 秒除以平均 frame time 當作替代數據。未固定軌跡及未控制操作時序，不適合視為穩態 benchmark 或 before/after A/B。

### 2.2 CPU substage 歸因

| Stage mean（ms） | 第一份 | 第二份 |
|---|---:|---:|
| physics | 8.089 | 9.959 |
| skirtStep | 24.597 | 25.470 |
| skirtIntegration | 2.189 | 2.207 |
| skirtConstraints | 22.175 | 23.047 |
| skirtFlush | 30.432 | 32.412 |
| skirtFlushMapping | 0.875 | 0.889 |
| skirtFlushSeparation | 9.237 | 9.315 |
| skirtFlushNormalsBounds | 6.671 | 7.120 |
| skirtFlushHemFacing | 13.472 | 14.909 |
| reflexPose | 11.563 | 16.252 |
| reflexNormalRebuild | 20.237（147 samples） | 22.375（163 samples） |
| stockingDerivedData | 10.619（103 samples） | 9.373（132 samples） |
| rendererSubmit | 2.525 | 2.473 |

Stage timing 的 parent／child 關係必須保留：skirtConstraints 是 skirtStep 的 child；flush mapping／separation／normals-bounds／hem-facing／edge-shadow 是 skirtFlush 的 children；reflex state／pose／normal rebuild／bounds／joined normals 是 reflexPose 的 children。不可將 parent 和 children 相加。reflexNormalRebuild 的 sample count 也不是 rendered-frame 數。

兩份共同指向 skirt in-place constraints 是 skirtStep 中主要 CPU 成本；skirt flush 中 hem-facing 與 panel separation 成本較高；reflexPose 大部分成本不是 reflex state recurrence，而在 pose geometry rebuild。這些是本次數據能支持的歸因，不證明某個函式可直接刪除、合併或平行化。尤其 PBD／collision／normal 更新相互依賴，仍須先有 HTML oracle 和逐步 state 對照。

### 2.3 GPU query 與 renderer evidence

| GPU scope | 第一份 | 第二份 |
|---|---:|---:|
| sceneRender count／mean | 297／29.959 ms | 256／27.362 ms |
| sceneRender p50／p95 | 30.959／31.682 ms | 27.318／31.589 ms |
| yarnShadow count／mean | 298／3.039 ms | 256／3.762 ms |
| yarnShadow p50／p95 | 4.827／6.834 ms | 4.896／6.813 ms |
| dropped／disjoint／errors／skipped | 0／0／0／0 | 0／0／0／0 |
| pendingAtEnd | 7 | 6 |

GPU sample count 與各自 rendered-frame 數相稱，沒有上一輪跨 capture 累加的跡象，與前次修正的 per-capture GPU sample/counter reset 相符。pendingAtEnd 是刻意不等待的 query boundary，不能當成已回收樣本。sceneRender 約 27–31 ms 的 p50 是主場景 GPU scope 的成本證據，卻沒有把 GPU time 細分到單一 material／shader／mesh；不能僅憑此數據開始 HLSL optimization。

兩份 renderBufferDirect 共有 6,346／5,845 calls，sceneRender 5,996／5,463、yarnShadow 350／382。最慢 CPU submissions 中反覆出現 yarn-shadow caster geometry（18,189 positions／104,928 indices），但 renderBufferDirect 與 GL API duration 都是 CPU call/submission timing，不是 GPU execution time。bounded raw timeline 分別 drop 2,250／1,749 render records 及 800／229 GL API records；per-pass/per-method summaries 由完整 duration accumulators 計算，所以 raw timeline overflow 不等於 summary 只覆蓋前綴。Raycaster 56／75 次、mean 22.741／25.403 ms，均由 pointerdown 觸發，不是每幀 polling。

可支持的結論：兩份量測都顯示 skirt constraints、flush derived work 與 reflex pose geometry 是 CPU profiling 的主要關注項；sceneRender GPU scope 也有較高成本。不可支持的結論：任何一個函式可安全平行化、某一 shader 是 GPU root cause、目前 8.59–9.97 Hz 就是固定場景的穩態上限，或 native solver 已與 HTML 等價。

## 3. 新增 HTML reference repeatability utility

### 3.1 實作

新增 [tests/html_test/reference_repeatability.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/reference_repeatability.html)，最終 blob baad4eb8b048ef3a0fc33ff6939b2b402b42e5d2；最後 source update commit 3419cb671cbcdc9ecca719ab8f6c4aa25a377486。

工具獨立於 silk_M.html。使用者選取同一 scenario 的兩份 .json／.json.gz，它先核對 schema/version、source 與 test-page base blob SHA、browser／platform／DPR／viewport、scenario／pick、project overrides（black／120D／elastic 65／default skirt）、wind、reduced-motion override、step count／fixed step／release index，再逐欄位比較 initial state 與 150 frames。對 frame index、恰好一個 1/90 s substep、wind clock、drag／release／settling phase 及 ordinary／rise patch type 另設 validation；不相容資料不會直接混算。

比較器會解碼 little-endian base64 typed arrays，輸出各 field 的樣本數、exact numeric values、typed-array byte-equal count、最大 absolute／relative difference、first differing index，以及 structural／categorical mismatch。它只量測 HTML reference 的 repeatability，不選 tolerance、不產生 golden、不比較 native state、不接入 regression，也不會把 comparisonReady=false 的 capture 轉成 accepted baseline。

### 3.2 驗證

- GitHub read-back 確認 comparator final blob 為 baad4eb8b048ef3a0fc33ff6939b2b402b42e5d2。
- Inline JavaScript 通過 V8 Function syntax parsing。
- Synthetic fixtures 通過 capture schema／150-step contract validation、typed-array byte/value diff、scalar array diff、array/object type mismatch，以及完整 UI compare flow。合成資料能展示欄位差異和 summary；這不等於真實 Chrome file picker、gzip decompression、大型 capture JSON 或實機瀏覽器測試。
- 工具為獨立 HTML，不載入 silk_M.html／silk.html，不進入 profiler、RAF、solver、renderer 或 native app；不增加原測量頁的 instrumentation overhead。

## 4. 文件更新與影響檢查

- [IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md) §10.3 新增 repeatability utility 的輸入檢查、field comparison、不能宣稱的驗收範圍；update commit 5091723523b87691433626894c6af1a19d6ff638，blob 4f44f9dea8ffff45638e2b49e18664e4bb163b34。
- [WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md) 更新指定 JSON 數據、當前 gate 及新工具；commit bb715be08f932988e3439e9f9c135ab025ac4424，blob 7c723d198f69602c239d4d4f59e6abbdb05cb09a。
- [WORK_LOG.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_LOG.md) 新增第 61 節，保留本輪數據、工具設計、測試結果與 impact review。
- 本報告完整覆寫 LAST_WORK_REPORT.md。
- 沒有修改 tests/html_test/silk_M.html、authoritative silk.html、native C／HLSL／CSO／ABI、Makefile／build scripts、native regression source、package 或人工 tests/compile.log／tests/debug.log；沒有使用 native-d3d11-foundation source。兩份 performance JSON 沒有修改。

## 5. 當前專案狀態與下一個 gate

既有 native source 已整合 scene／geometry／camera／Win32 input／ordinary 與 rise stocking patch／CPU stocking solver／skirt CPU simulation／D3D11 material passes。已保存的早前人工測試證據包括 3,272,315 assertions PASS、native serial／parallel 113 steps matched、jobs／wool tests PASS、Win32 integration 17/17、Debug／Release 各 19 個 SM5.0 entrypoints，以及 package／PE audit PASS。Debug runtime log 記錄 D3D11 Feature Level 11_1、material resource initialization、176 frames 後正常 shutdown。

以上是原 log 所屬 source revision 的既有證據；本輪未重新執行 Windows/UCRT64 build、native regression 或 D3D11 runtime，不可把舊 log 寫成新 source 的測試結果。Win32 integration 不是物理滑鼠測試，WM_ACTIVATEAPP(FALSE) 仍是 message-injected，並非實際 Alt+Tab。逐材質 pixel/reference acceptance、120D 實物 calibration、clean-machine deployment 及真實 OS focus-loss／硬體輸入驗收仍待完成。

Stage 5 尚未 freeze。目前未收到 ordinary／rise fixed-step reference JSON，故新工具尚未被用於兩份真實 reference capture；native decoder／per-field comparator 與 per-field tolerances 仍不存在。下一步必須在相同 Chrome／GPU／viewport／DPR／camera／lighting 條件下，ordinary 與 rise 各 capture 至少兩次，檢查 150-step state repeatability；再按觀測差異建立 tolerance，實作 native decoder／comparator，接入 Debug regression。完成以前不改 authoritative stocking／skirt CPU solver。HLSL/D3D11 optimization 另須先完整讀取 D3D_11_1_OPT_GUIDE 並核對 Microsoft reference。

## 6. 執行環境限制

本輪可透過 GitHub connector 讀取及提交 branch 檔案；本地 git clone 因 DNS 解析失敗而不可用，故沒有本機 Windows／MSYS2 UCRT64 workspace。實際 Chrome／WebGL／File System Access／DecompressionStream、ordinary／rise capture、Debug／Release build、native regression、D3D11 runtime 都未執行。對這些未執行項目不宣稱 PASS；synthetic tests 的範圍已在上節限定。
