# 本輪工作報告（2026-12-21）

Repository：`einekuhmachtmuh/silk`  
Branch：`native-d3d11-dev`

## 1. 本輪讀取依據

按 `docs/WORK_PROMPT.txt` 規定，依序讀取：

1. [WORK_PROMPT.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)
2. [LAST_WORK_REPORT.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/LAST_WORK_REPORT.md)（修改前版本）
3. [WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md)（修改前版本）
4. [tests/debug.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/debug.log)
5. [tests/compile.log](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/compile.log)

另讀取 `IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`、`SILK_REF.md`、`NAMING_CONVENTIONS.md`、`GITHUB_MARKDOWN_LATEX_RULES.txt`、`WORK_LOG.md`，並檢查指定 test HTML、JSON 及本 branch 實際 HTML source anchors。沒有使用 `native-d3d11-foundation` 原始碼。

## 2. 專案狀態

- Stage 4：stocking → contact deposit → skirt fixed-step transaction 已 source-integrated；現有 native serial／parallel 113-step trajectory matched。
- Stage 5 correctness freeze：**尚未完成**。缺少獨立 deterministic HTML fixed-substep golden dataset，未能逐步保存與比較 stocking node／velocity、collision／stitch-copy、contact field、skirt state 及 per-field tolerances。
- 因此 native serial／parallel matching 不可當作 HTML equivalence；在 Stage 5 freeze 前不改 authoritative CPU solver，也不開始以目前 profiler data 為依據的 native renderer／shader optimization。
- Renderer/material pipeline、camera/picker、drag／settling、skirt simulation 的既有 source integration 與驗收界線維持 WORK_STATUS 所載。

## 3. 既有人工 build／runtime log

本輪完整讀取目前 branch 的兩份人工紀錄，沒有修改或重跑：

- `tests/compile.log`（blob `719fb9f278359bffe9006a879761d7eaa61cffe0`）：Debug math/profile/geometry/skirt **3,272,315 assertions PASS**；113-step serial／parallel trajectory matched；jobs、wool、Win32 input integration **17/17 PASS**；Debug／Release 各編譯 19 個 SM5.0 entrypoints；package／PE audit PASS，正式 app 無 D3DCompiler 或 MSYS2／MinGW runtime DLL import。
- `tests/debug.log`（blob `293005da7893718b6d3e8a5f89fb5bc36c4f1bcd`）：D3D11 Feature Level 11_1 runtime，176 frames，正常 shutdown；13 CPU metrics、2 GPU metrics、4 dropped GPU queries、0 query errors。scene draw GPU mean 27.8526 ms（n=172）與 yarn shadow GPU mean 0.7736 ms（n=77）是各自局部 scope，不是完整 frame time／FPS。
- 以上是 repository 最新人工紀錄，非本輪新程式碼的重新測試結果。Win32 integration 的 `WM_ACTIVATEAPP(FALSE)` 是注入訊息，非實體 Alt+Tab。

## 4. 指定 performance JSON 判讀

檢查 [silk_M_perf_1797844796969.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797844796969.json)，blob `4324b1f45dc2607392ad690854ac0ea7b2a9431e`。

Capture metadata：`2026-12-21T09:19:40.546Z` UTC（台北 17:19:40）、Chrome 159／Windows 10、1920×911、DPR 1、15 秒；GPU timer extension supported。

| 指標 | 結果 |
|---|---:|
| Rendered callbacks | 14 |
| Effective RAF | 0.84 Hz |
| Frame interval mean／p95／max | 1,192.269／1,550／1,550 ms |
| Callback CPU mean／p95／max | 308.586／624.5／624.5 ms |
| Renderer submission mean | 179.007 ms |
| Actual fixed steps | 69（mean 4.929／callback，max 5） |
| Draw calls | 317（mean 22.64／callback） |
| Buffer uploads | 205 calls／36,494,180 bytes |
| Raycaster | 40 samples，均為 pointerdown；mean 25.075 ms／max 101.4 ms |

主要 CPU stages：`skirtStep` mean 33.021 ms、`skirtFlush` 35.693 ms、`physics` 21.000 ms、`reflexPose` 19.464 ms、`yarnShadowUpdate` 12.200 ms。Fixed-step transaction mean 54.079 ms 包含內部 stages，不可重複相加。

Renderer／WebGL attribution：

- `renderBufferDirect` 317 samples（sceneRender 295、yarnShadow 22），mean 6.850 ms、p95 13.9 ms、max 241.2 ms。最慢一筆是 sceneRender ShaderMaterial Mesh，position count 21,349、index count 124,416、transparent=true、depthWrite=false；objectName/materialName 均為 null，尚無法精確對應 scene object。
- `drawElements` 317 calls，mean 0.991 ms、max 161.9 ms；`bufferSubData` 161 calls，mean 2.021 ms、max 160.3 ms；`bufferData` 44 calls，max 0.3 ms。它們都是 renderer 內部巢狀 CPU call timings，不是 GPU elapsed time，不應與外層 renderer scope 相加。
- GPU query 結束時 yarnShadow／sceneRender 均沒有完成 sample，pendingAtEnd=28、disjoint=0、errors=0、skipped=0。故仍無法分辨 GPU execution、driver synchronization/backpressure 或其他 renderer work。
- 14 個 frame 的 display dt 全被 clamp 至 55 ms。Event timestamp age 和 event-to-next-RAF-return 不是 OS hardware-to-display latency；此次量測未完整證明使用者感受到的 5–10 秒硬體／顯示延遲。
- 判斷：可確認嚴重 callback starvation，以及 renderer／GL calls 有長尾；不能據此斷言單一 shader、GPU 或 Raycaster 是 root cause。Raycaster 目前不足以優先於 renderer path。

## 5. 本輪修改

### `tests/html_test/silk_M.html`

Source commit：`19c83a5b69ab73d559b88e6aee2fd9517855d8f9`。

- `DURATION_MS` 由 15,000 改為 30,000。
- 錄製按鈕標籤同步改為 30 秒。
- `EXT_disjoint_timer_query_webgl2` reusable query pool 由 32 增至 64 slots，降低更長 capture 因 pool 耗盡而跳過 GPU scopes 的風險。
- 原有 non-blocking `QUERY_RESULT_AVAILABLE` polling 保持不變；沒有加入 `gl.finish`、Flush、同步 readback 或 query wait。仍 pending 的 query 在報表中列出並於結束時釋放。64 slots 不能保證 GPU query 會完成，只是增加可容納量。

### 文件同步

- [IMPLEMENT_DETAIL.md §10.3](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md)：30 秒 capture／64 query slots。Commit `c06a5c9bee7d40eb061973c76f76181300ade556`。
- [WORK_LOG.md §56](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_LOG.md)：指定 JSON 分析、修改與遞迴影響界線。Commit `40f52f1737f12f6a2b21ccce4d0a00f4381e9463`。
- [WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md)：更新最新 JSON 數據與下一個 30 秒測試閘門。Commit `852e366928212d239f8b727f32cd3da187671c5d`。
- 本文件依規定完全覆寫，不延續舊報告的結論。

## 6. 遞迴影響檢查

- HTML 修改局限於 test-only profiler 的 duration 常數、UI label、GPU query pool capacity。原始應用程式 scene／geometry／material／pointer handlers、`physics()`、`drape.step()`、`animate()` substep ordering 與 renderer 呼叫均未更動。
- query pool 只在錄製開始時建立，沿用既有 availability polling，在 finish 時釋放；新增 query objects 只增加 capture 時的診斷資源／測量 overhead。
- `IMPLEMENT_DETAIL.md` 只修改 §10.3 的實際 capture duration 與 query pool 描述。
- authoritative `silk.html`、native C／HLSL／CSO、ABI、Makefile、build scripts、regression source、`tests/compile.log`、`tests/debug.log` 均未修改。沒有使用 foundation branch source。

## 7. 驗證界線與下一步

- GitHub source reads／replacement-anchor checks 驗證了編輯位置與更新內容；但**本輪沒有在 Chrome／WebGL 實機執行修改後的 30 秒 profiler**，也沒有新的 30 秒 JSON，因此 query completion、pool behavior 與 runtime overhead 尚待使用者端實測。
- **本輪沒有重跑 Windows/UCRT64 build、native regression 或 D3D11 runtime。**既有人工 logs 仍是上一輪 native 驗證證據，不覆蓋本輪 test-page 修改。
- 下一閘門：在相同 viewport／DPR／camera／lighting／browser／GPU 與相近互動軌跡下執行 30 秒 capture，檢查 per-draw／per-API、interaction state、Raycaster attribution、GPU samples／pending／overflow。
- Stage 5 之後仍需建立獨立 deterministic HTML fixed-substep golden capture，凍結 initial state、input／wind trajectory，逐 substep 保存 stocking nodes／velocity、collision／stitch-copy、contact field、skirt state 與 tolerances。完成此 correctness freeze 前，不改 authoritative native solver；任何 HLSL optimization 另須先通過 `D3D_11_1_OPT_GUIDE` 閱讀與 Microsoft 官方文件核實閘門。

