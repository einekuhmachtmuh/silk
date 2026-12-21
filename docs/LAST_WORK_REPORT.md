# 本輪工作報告（2026-12-21）

Repository：`einekuhmachtmuh/silk`  
Branch：`native-d3d11-dev`

## 1. 規格與現況讀取

依工作提示要求，按序讀取並核對：

1. [docs/WORK_PROMPT.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)
2. [docs/LAST_WORK_REPORT.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/LAST_WORK_REPORT.md)
3. [docs/WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md)
4. [tests/debug.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/debug.log)
5. [tests/compile.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/compile.log)

其後讀取 [IMPLEMENT_PLAN.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_PLAN.md)、[IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md)、[SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md)，並逐段檢查 [tests/html_test/silk_M.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M.html) 的 `animate()`、raycast、pointer handlers 與 profiler。沒有使用 foundation branch 原始碼。

## 2. 專案工作狀態

### 已 source-integrate 的主要部分

- Native C／Win32／UCRT／D3D11.1 Feature Level 11_1 platform、scene geometry、CPU worker pool、camera／picker／ordinary 與 rise stocking patches、release settling/re-grab、body reflex／pose、skirt fixed-step solver 與 contact coupling。
- Renderer 已接入 skin／torso／briefs／120D hosiery／default skirt material paths、far-to-near hosiery transparency、intact-yarn shadow caster／receiver 及 dirty hem-edge texture consumer。
- 固定專案範圍仍是黑色 120D hosiery、elastic 65、預設短裙；不把 HTML 的 tear、手模型或 skirt grabbing 當作 native 必須移植的功能。
- [現有 compile.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/compile.log) 記錄 Debug math 等 regression 3,272,315 assertions PASS、native serial／parallel 113-step trajectory matched、jobs／wool／Win32 17/17 PASS，以及 Debug／Release 各 19 個 SM5.0 entrypoints 和 package／PE audit PASS。
- [現有 debug.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/debug.log) 記錄 D3D11 FL 11_1 runtime、176 frames、正常 shutdown、13 CPU metrics、2 GPU metrics、4 dropped GPU queries、0 query errors。既有 GPU scene draw 27.8526 ms（n=172）及 yarn shadow 0.7736 ms（n=77）是局部 query scopes，不是完整 frame time。

以上 build/runtime 數字取自本輪讀到的 repository log；本輪沒有重新執行 Windows/UCRT64 build 或 D3D11 runtime，也沒有把舊 log 延伸當成新修改的測試結果。

### 尚未通過的主要閘門

**Stage 5 correctness baseline 尚未完成。**目前沒有獨立 HTML golden dataset，能逐 fixed substep 比對 stocking nodes／velocity、collision 與 stitch-copy、contact field、skirt simulation state 及預先定義的 tolerances。Native serial／parallel 相同只能證明兩條 native 路徑相同，不能證明兩者等價於 HTML。

另待驗收項目包括逐材質 pixel/reference comparison、120D 實物校準、真實 OS Alt+Tab/deactivation／實體滑鼠 smoke、clean-machine deployment，以及完整 Release frame pacing。現階段不以 native solver rewrite、BVH/refit 或 GPU solver migration 取代 Stage 5。

## 3. 最新 HTML profiler JSON 分析

檢查檔案：[silk_M_perf_1797842321351.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797842321351.json)（blob `02fd23155c92ca9ad769bbc39b253a1cbea1e3db`）。

Metadata：2026-12-21 08:38:25.612 UTC（台北時間 16:38:25.612）、Chrome 159、Windows 10、1920×911、DPR 1、15 秒、unscripted interaction。

| 指標 | 結果 |
|---|---:|
| Rendered callbacks | 16 |
| Effective RAF | 0.99 Hz |
| Frame interval mean／p95 | 1,012.2／1,333.4 ms |
| Callback CPU mean／p95／max | 254.863／834.5／834.5 ms |
| Actual fixed steps | 79 |
| Fixed steps／rendered callback mean | 4.938 |
| Draw calls／frame mean | 20.56 |
| Estimated triangle primitives／frame mean | 551,046.5 |
| Buffer upload calls／bytes | 234／43,785,416 |

主要 stage mean：

| CPU scope | Mean |
|---|---:|
| `renderer.render()` submission | **154.762 ms** |
| `drape.step()` | 27.200 ms |
| `drape.flush()` | 26.100 ms |
| `tickReflex()` | 21.081 ms |
| `physics()` | 15.937 ms |
| Stocking derived data | 9.012 ms（8 samples） |

最慢的 frame 8 callback 為 834.5 ms，其中 `renderer.render()` CPU submission 是 720.3 ms，且該 frame 有 57 次 buffer upload calls。Fixed-step transaction 是包含內部 stages 的 aggregate，不可與其內部值重複相加。

**判讀：**目前最大已量測成本是 renderer 的 CPU-side submission，其次是裙料 step／flush；但 `rendererSubmit` 不是 GPU execution time。RAF 約一秒一次，而 `animate()` 的 display dt 每 callback clamp 至 55 ms、fixed-step loop 最多五步，代表模擬時鐘落後於真實時間。這份 JSON 沒有 GPU timer、pointer event timing 或 Raycaster timing，不能解釋為 GPU 已是瓶頸，也不能將使用者觀察到的 5–10 秒操作延遲歸因於 picker 或單一 solver function。JSON metadata 只標示 unscripted operation；即使使用者描述有拖裙與絲襪，檔案本身沒有記錄每個操作的種類與時間。

## 4. 本輪實作

### HTML test profiler

修改 [tests/html_test/silk_M.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M.html) 的測試 profiler，commit：

`dbc53f37dae945ef850bb04734ed337f923ceec1`（GPU／input／Raycaster timing）、`227e7ab942daabf1bfdd52eb6ecaaf925f741c14`（hit-region tags）、`db9f7b2d40a2505f2279ecbf44923f8b17936ce7`（event timestamp age）

新增：

1. **GPU timer query：**若 WebGL2 支援 `EXT_disjoint_timer_query_webgl2`，分開量測 `yarnShadows()` 與主場景 `renderer.render()` 的 GPU elapsed time；非同步 poll query availability，丟棄 disjoint data，不使用 `gl.finish`、Flush、同步 readback 或等待。
2. **Input latency：**記錄 `eventTimestampAgeMs = performance.now() - Event.timeStamp`（event timestamp age estimate）、handler dispatch 至 microtask 的時間，以及事件至下一個 rendered RAF callback 返回的時間。三者可分別觀察事件時間戳年齡、同步 handler 成本與 render callback 回應，但不等於完整 OS hardware-to-display latency。
3. **Picking cost：**包裝 `THREE.Raycaster.intersectObjects()`，記錄 CPU duration、candidate object count、hit count，並關聯當下同步 input event type。原始 `hitCloth()` nearest-hit 分支另標記 skirt、hem-facing、waistband、torso、briefs、hosiery、mask/cutoff rejection 或 miss，hosiery 記 side；zoom-anchor 等其他 raycast 不帶 surface tag。標籤只描述 HTML 測試頁 nearest hit，不代表 native 有 skirt-grabbing 功能。數字涵蓋 `hitCloth`、zoom-anchor 等所有呼叫位置，不只代表 hosiery hit-test。
4. **WebGL entrypoint CPU time：**累計 draw methods 與 bufferData／bufferSubData methods 自身的 CPU call duration；這不是完整 renderer CPU cost，也不能用相減方式宣稱得到純 JavaScript cost。

量測只在 15 秒 profiler recording 期間啟用；原 method 的 receiver、arguments、return path 保留。這次改動只用來補齊歸因資料，沒有採納效能最佳化候選。

### 文件同步

- [IMPLEMENT_DETAIL.md §10.3](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md)：補上 GPU query、input latency、Raycaster 與 WebGL method timing 的語意／限制。commit `d8747ad58a130de2e4fc51b9b22590392f0e5c15`。
- [WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md)：同步最新 JSON 判讀、新 profiler 欄位與 Stage 5 pending。commit `9b46b0e01260d52821d8c7b5c7dde393ef4d264e`。
- [WORK_LOG.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_LOG.md)：新增第 51 節，記錄實作、影響檢查與驗證界線。commit `840abed0a250c9c513e12d43e6df8f09b32d1225`。

## 5. 遞迴影響檢查

- 原始 `silk.html`、native C、HLSL／CSO、D3D11 ABI、Makefile、build scripts、native solver ownership、fixed-step sequencing、camera／picker routing、render pass order 均未修改。測試副本 `silk_M.html` 的 `hitCloth()` 只新增 nearest-hit 診斷標籤；miss／blocker／hem attachment／mask cutoff／return value 與 patch 路徑不變。
- `silk_M.html` 只在 profiler recording 時包裝 raycaster／WebGL methods、觀測 input events、建立／poll GPU timer queries；原 physics equations、display dt clamp、1/90 step、contact clear → physics/deposit → skirt step → flush 順序、pose 與 render ordering 未改。
- 新 GPU queries 不同步等待；input listener 不修改事件或呼叫 preventDefault；method wrappers 仍呼叫原函式。測試探針仍會有少量計時／query overhead，跨版本比較必須固定測試環境與操作軌跡。
- 沒有修改或覆寫人工 `tests/compile.log`／`tests/debug.log`，也沒有複製 `native-d3d11-foundation` 程式碼。

## 6. 驗證界線

- 修改後 HTML 已從 branch 讀回；7 個 inline scripts 均通過 V8 syntax parsing，所有 source replacement anchors 都唯一命中。
- **新版 profiler 尚未在 Chrome／WebGL 實機執行。**目前沒有新 GPU timing、input latency、Raycaster measurements，亦未核實目標 GPU 是否提供 timer-query extension。
- 本輪沒有執行 Windows/UCRT64 build、native regression executables 或 D3D11 runtime；舊 compile/debug logs 只代表它們記錄時的 source。
- 不宣稱新 profiler 的實機效能、GPU timing 或 interaction latency 已 PASS。

## 7. 下一步

1. 用更新後的 `silk_M.html`，固定 1920×911／DPR／camera／lighting 與 browser/GPU 條件，重錄 15 秒並執行絲襪拖拉及裙料碰撞刺激；檢查 GPU timer 支援／pending／disjoint、input-to-render latency、Raycaster duration 與 GL method CPU time。
2. 依新的分段資料確認瓶頸後，再按 IMPLEMENT_PLAN 的 correctness-first gate 評估 renderer、simulation 或 picking 優化；目前沒有足夠證據批准 BVH／GPU solver 或重排 solver。
3. 獨立建立 deterministic HTML fixed-step reference capture，凍結 initial state、display/fixed clocks、input／wind trajectory，保存每步必要 stocking／collision／contact／skirt state 與 tolerances，再接入 native regression。

本輪完成的是補足 profiler 歸因能力與文件狀態同步，不代表 Stage 5、完整效能驗收或 native project release 已完成。
