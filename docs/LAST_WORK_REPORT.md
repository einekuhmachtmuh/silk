# 本輪工作報告（2026-12-21）

Repository：`einekuhmachtmuh/silk`  
Branch：`native-d3d11-dev`

## 1. 依序讀取的專案依據

按 `WORK_PROMPT.txt` 規定先讀取工作提示、上一輪報告、工作狀態、人工 Debug／compile logs，再讀 implementation plan/detail 與 HTML source index：

1. [docs/WORK_PROMPT.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)
2. [docs/LAST_WORK_REPORT.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/LAST_WORK_REPORT.md)（本次讀取的是修改前上一輪版本）
3. [docs/WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md)（本次讀取的是本輪修改前 current-state）
4. [tests/debug.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/debug.log)
5. [tests/compile.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/compile.log)
6. [docs/IMPLEMENT_PLAN.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_PLAN.md)
7. [docs/IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md)
8. [docs/SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md)

另讀取 [tests/html_test/silk_M.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M.html)、原始 [silk.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html) 的對照段落，以及指定 JSON。沒有使用 `native-d3d11-foundation` 分支原始碼。

## 2. 專案目前工作狀態

### 已整合

- Native C／Win32／UCRT／D3D11.1 Feature Level 11_1 platform、scene geometry、camera／picker／pointer lifecycle、ordinary／rise hosiery patch、release settling／re-grab、body reflex／pose、skirt CPU simulation 與 contact-coupled fixed-step transaction 已 source-integrated。
- Renderer 已接入 skin／torso／briefs／120D hosiery／default skirt material paths、hosiery far-to-near transparent ordering、per-leg intact-yarn shadow caster／receiver 與 skirt hem-edge map consumer。
- 專案範圍仍為黑色 120D hosiery、elastic 65、預設短裙；不將 HTML 的 tearing、hand/glove 或 skirt grabbing 納入 native 必須功能。
- Repository 現有 [tests/compile.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/compile.log) 記錄 Debug regression 3,272,315 assertions PASS、native serial／parallel 113-step trajectory matched、jobs／wool／Win32 input 17/17 PASS；Debug 與 Release 各編譯 19 個 SM5.0 entrypoints，package／PE audit PASS。
- Repository 現有 [tests/debug.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/debug.log) 記錄 D3D11 FL 11_1 runtime、176 frames、正常 shutdown、13 CPU metrics、2 GPU metrics、4 dropped GPU queries、0 query errors。既有 `renderer.scene_draw_gpu` 平均 27.8526 ms（n=172）及 `renderer.yarn_shadow_gpu` 0.7736 ms（n=77）只代表各自局部 scope，不是完整 frame time。

以上是本輪讀取的既有 repository log，沒有在本輪重新執行 Windows/UCRT64 build、native regression 或 D3D11 runtime；不能把舊 log 當成本輪 source 修改後的測試結果。

### 尚未通過的主要閘門

**Stage 5 correctness baseline 尚未完成。**目前仍缺少獨立 HTML golden dataset，逐 fixed substep 保存 stocking nodes／velocity、collision 與 stitch-copy、contact field、skirt simulation state 及 per-field tolerances。Native serial／parallel matching 不代表與 HTML 等價，因此本輪不修改 authoritative CPU solver，也不因 performance report 開始 BVH／GPU solver migration。

另待逐材質 pixel/reference comparison、實物 120D calibration、真實 OS Alt+Tab／實體滑鼠 smoke、clean-machine deployment 與完整 Release frame pacing 驗收。

## 3. 最新效能 JSON

檢查 [tests/html_test/silk_M_perf_1797843761506.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797843761506.json)，blob `f6c22b7a47dc5dc4344f6d4d3e7d00b6f79cd3a3`。

Metadata：`2026-12-21T09:02:25.505Z` UTC（台北時間 17:02:25.505）、Chrome 159、Windows 10、1920×911、DPR 1、15 秒 capture。此 JSON 由擴充前的 profiler 產生，尚未包含本輪新增的 per-draw 與 per-API raw samples。

| 指標 | 結果 |
|---|---:|
| Rendered callbacks | 15 |
| Effective RAF | 0.90 Hz |
| Frame interval mean／p95／max | 1,107.136／1,350.1／1,350.1 ms |
| Callback CPU mean／p95／max | 342.567／583.6／583.6 ms |
| Actual fixed steps | 74（mean 4.933／rendered callback，max 5） |
| Draw calls／rendered callback | mean 22.47 |
| Estimated triangle primitives／rendered callback | mean 556,160.5 |
| Buffer upload calls／bytes | 232／42,795,392 |

主要 CPU scopes：

| Scope | Mean |
|---|---:|
| `rendererSubmit` | **228.833 ms** |
| `skirtStep` | 29.553 ms |
| `skirtFlush` | 30.693 ms |
| `reflexPose` | 25.380 ms |
| `physics` | 15.513 ms |
| Stocking derived data | 8.538 ms（8 samples） |
| Yarn shadow update | 7.440 ms |

`rendererSubmit` 約佔平均 callback CPU time 66.8%，是目前最清楚的主要 CPU-side scope。Frame 2 callback 583.6 ms，其中 renderer submission 472.4 ms，另有 58 uploads；Frame 13 callback 260.4 ms，其中 renderer submission 155.3 ms，而被包裝 draw methods 累計 149.6 ms。後者是巢狀計時，不應與 renderer total 再相加。

### Input 與 picking

- 130 input events：pointermove 61、pointerdown 24、pointerup 23、lostpointercapture 22。
- `eventTimestampAgeMs` mean 442.05 ms／p95 950.7／max 1,093.9；dispatch-to-microtask mean 0.060 ms／max 0.5 ms；event-to-next-rendered-callback return mean 426.58 ms／p95 645.2／max 804.5 ms。
- 20 Raycaster calls：mean 29.65 ms／p95 52.7／max 56.3 ms。Hit tags：hosiery 9、skirt 7、miss 3、hosiery mask rejection 1。
- 舊 JSON 的 20 筆 Raycaster sample 均為 `inputType: other`，即與實際 pointerdown 的關聯不可靠；本輪在 `hitCloth()` 呼叫點補上明確事件型別標記，供下一份 JSON 驗證。
- 上述是 DOM event timestamp age／下一個 RAF callback 返回時間，不是 OS hardware-to-display latency；最大 804.5 ms 也沒有直接重現使用者描述的 5–10 秒物理顯示延遲。

### GPU 歸因邊界

`EXT_disjoint_timer_query_webgl2` 不支援，沒有 GPU elapsed-time samples。因此可以確認 CPU-side rendering submission 嚴重且 draw API 有長尾，但無法區分 GPU execution、driver synchronization/backpressure、command submission 或其他 renderer cost。不可據此將全部瓶頸歸因於 shader 或 GPU 算力。

此外，HTML `animate()` 每次 display callback 的 dt clamp 為 55 ms；在本次約 1.1 秒的 callback cadence 下，simulation clock 無法跟上實際 wall clock。這解釋了模擬／視角更新遲緩的觀測，但不是對 5–10 秒 OS input/display latency 的直接量測。

## 4. 本輪實作

### HTML profiler

Profiler attribution commit：[15b74ca6c58ae610d1a0c7a2ca6e3240e9e43eaf](https://github.com/einekuhmachtmuh/silk/commit/15b74ca6c58ae610d1a0c7a2ca6e3240e9e43eaf)；互動 state follow-up commit：[b15647a8e82dbc03fd16fec317714ccd2ace2a48](https://github.com/einekuhmachtmuh/silk/commit/b15647a8e82dbc03fd16fec317714ccd2ace2a48)。兩次 commit 均只修改 `tests/html_test/silk_M.html`；final read-back blob 為 `c512e62d90f3be420afabeed61ad392d87f23815`。

1. **Per-object renderer attribution：**recording 時包裝 `renderer.renderBufferDirect()`，保存每次 CPU duration、`yarnShadow`／`sceneRender` pass、object/material name/type、material side／transparent／depthWrite、position/index counts 與 group range；保留 slowest calls 與 by-pass summary，raw sample 上限 4096。
2. **Per-API WebGL timing：**draw／buffer wrappers 保存每次 API method、category、frame、elapsed time 與 CPU duration；summary 提供 method-wise 分布及最慢呼叫，raw sample 上限 8192。它們是 renderer/draw 內部的巢狀計時，不是可相加的獨立階段。
3. **Raycaster input attribution：**`capturePointer(e)` 現在呼叫 `hitCloth(e.type)`；nearest-hit tag 把實際 pointer event type 附加至對應 Raycaster sample。其他 raycast 仍可標為 `other`。
4. **Pass marker：**現有 yarn-shadow 與主 scene render 外增加 profiler-only pass marker，讓 GPU timer extension 不支援時，仍可分類各自 CPU render submissions。
5. **Frame interaction snapshot：**每個 RAF frame 記錄 `stockingHeld`／`stockingSettling`、`skirtActive`／`skirtPinched`／`skirtPinned`、`cameraOrbit`、`pointerCaptured` 與 `keyboard`。`renderCalls[]`／`glApiCalls[]` 的 frame index 可對應當時互動 state，避免只依 event timestamp 猜測慢 draw 發生時的動作。

### 文件同步

- [docs/IMPLEMENT_DETAIL.md §10.3](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md)：補充 per-draw/per-API timing、sample caps、nested timing、input association 與 frame interaction snapshot 語意。初始 commit [e42f87b82ee5965ed3af592438acb0048052afa3](https://github.com/einekuhmachtmuh/silk/commit/e42f87b82ee5965ed3af592438acb0048052afa3)，後續 commit [d47f7319437e7cca06a170fb07a99e6fb7523695](https://github.com/einekuhmachtmuh/silk/commit/d47f7319437e7cca06a170fb07a99e6fb7523695)。
- [docs/WORK_LOG.md §54](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_LOG.md)：記錄最新 JSON、診斷、量測補丁與影響檢查；後續另新增 frame interaction correlation。初始 commit [d6a5cce935b789f6c4be6b115ca3d57dd41977a3](https://github.com/einekuhmachtmuh/silk/commit/d6a5cce935b789f6c4be6b115ca3d57dd41977a3)，追加 commit [f4d26461bb1989e50f7cd598fc8113830f746ca2](https://github.com/einekuhmachtmuh/silk/commit/f4d26461bb1989e50f7cd598fc8113830f746ca2)。

## 5. 遞迴影響檢查

- 原始 `silk.html`、native C／HLSL／CSO、ABI、Makefile、build scripts、native regression source、人工 compile/debug logs 均未修改；沒有使用或複製 foundation branch 程式碼。
- `hitCloth(inputType)` 只新增診斷參數，不改變 ray、nearest-hit ordering、blocker／hem／mask rules、return value、pointer capture、patch creation、drag target 或 solver state。
- `rendererPass` marker 只更新 profiler 狀態，不重排 yarn shadow／scene render；`renderBufferDirect` 與 WebGL wrappers 仍以原 receiver／arguments 呼叫原 method，回傳原結果，原始例外仍向外傳播。
- 每 draw／API 物件與計時器僅在 recording 時建立，使用有上限的 raw arrays。探針本身有額外 overhead；不同 probe version 的報表不可直接當成完全同條件基準。

## 6. 本輪驗證與限制

- GitHub read-back 確認兩個 profiler commit 均只改一個 test HTML file，且新增 marker／per-draw wrapper／pointer event attribution／frame interaction snapshot 均存在。
- 本輪 profiler script、修改後的 `hitCloth()`、`animate()` function bodies 通過 V8 syntax parsing；19 個 source replacement anchors 均唯一命中。原始合併主程式檔未聲稱通過獨立完整 script parser。
- **沒有在 Chrome／WebGL 實機執行這版 profiler**，因此尚無 per-draw/per-API 新 JSON，亦未驗證 8192／4096 sample overflow、GPU extension support 或實際 runtime behavior。
- **沒有在本輪重跑 Windows/UCRT64 build、native regression 或 D3D11 runtime。**現存人工 `tests/compile.log`／`tests/debug.log` 未修改，只作先前版本的基線證據。
- 新增 profiler overhead 不能以目前尚未重跑的 JSON 估算；必須在相同版本、同條件下重新 capture。

## 7. 下一步

1. 使用更新後的 `tests/html_test/silk_M.html`，保持 viewport／DPR／camera／lighting／browser／GPU 條件，按相同方式在 15 秒內拖絲襪及裙料並反覆左右鍵旋轉視角。
2. 優先檢查 `summary.renderBufferDirect`／`renderCalls[]`，找出耗時 mesh/material/pass；檢查 `summary.glApiCpuMs`／`glApiCalls[]`，找出是否為特定 draw/buffer API 長尾；並確認 raycast input type 已能對上 pointerdown。
3. 若 GPU timer extension 仍不支援，需另以 Chrome Performance trace 或可用的 GPU diagnostics 補齊 CPU/GPU 因果；不能把 GL call duration 當 GPU execution time。
4. Stage 5 仍先建立 deterministic HTML fixed-step golden dataset，逐步保存必要 solver state 與 tolerances；在此之前不改 authoritative CPU solver 或重排 physics。

本輪完成的是最新 capture 診斷、HTML test profiler 的下一層歸因能力與文件同步，不代表新版 profiler 已實機通過、Stage 5 已完成或 native 效能已改善。
