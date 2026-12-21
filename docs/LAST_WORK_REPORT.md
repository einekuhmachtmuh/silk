# 本輪工作報告（2026-12-21）

Repository：`einekuhmachtmuh/silk`  
Branch：`native-d3d11-dev`

## 1. 讀取與核對依據

依 `docs/WORK_PROMPT.txt` 要求，工作開始時依序完整讀取上輪 `docs/LAST_WORK_REPORT.md`、`docs/WORK_STATUS.md`、`tests/debug.log`、`tests/compile.log`。另讀取：

- [docs/IMPLEMENT_PLAN.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_PLAN.md)
- [docs/IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md)（Stage 5、frame order、profiler）
- [docs/SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md)（stocking／physics／skirt／animate 索引及相應原始碼）
- `docs/NAMING_CONVENTIONS.md`、`docs/WORK_LOG.md`
- [tests/html_test/silk_M.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M.html)
- [silk.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html)
- [tests/html_test/silk_M_perf_1797848605577.json](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M_perf_1797848605577.json)

未使用 `native-d3d11-foundation` 分支程式碼。

## 2. 專案工作狀態

- Stage 4 native stocking → contact deposit → skirt fixed-step integration 已存在；先前人工紀錄的 113-step native serial／parallel trajectory matched。
- Stage 5 correctness freeze **仍未完成**。缺少已重複驗證、具逐欄 tolerances 並接入 native comparator 的 HTML fixed-step reference dataset。
- 本輪完成的是 HTML reference capture exporter，不是已接受的 golden data，也不是 Stage 5 完成。
- 因 correctness oracle 尚未取得，本輪沒有修改 authoritative CPU solver、native renderer、HLSL／shader 或 native ABI。

## 3. 最新性能 JSON 判讀

JSON blob：`10d5c2e2c5ba94fe43b79aa4df3580a526843edc`。

| 指標 | 結果 |
|---|---:|
| 30 秒 capture rendered callbacks | 31 |
| Effective RAF | 0.97 Hz |
| Callback CPU mean／P95／max | 229.574／499.5／709.6 ms |
| Fixed steps | 153 |
| Renderer submission mean | 133.49 ms |
| Skirt step mean | 28.126 ms |
| Skirt flush mean | 29.429 ms |
| Physics mean | 20.165 ms |
| Raycaster | 36 次；mean 20.047 ms；max 46.9 ms |

`renderBufferDirect` 有 688 個 samples，mean 5.602 ms、max 448.7 ms；`drawElements` max 152.8 ms，`bufferSubData` max 164 ms。這些數值是巢狀的 CPU-side renderer／WebGL submission timings，不是 GPU execution time，也不可和外層 renderer scope 相加。

GPU timer 僅有一筆可用的 sceneRender sample（697.641 ms），capture 結束時 60 筆 pending。這不足以估算穩態 GPU 成本或鎖定 shader／mesh／driver 根因。Raycaster 資料亦不足以支持優先投入 BVH。故本輪沒有根據該 JSON 做 renderer／shader optimization。

## 4. 已提交的 HTML reference capture

### 測試頁修改

- 初版 commit：`c90009d5de47df806372e0c1f40e13b1ac246e26`。
- 狀態與資料欄位補全 commit：`aac1a6a9a328411ca16211e35b2895d11dadf508`。
- 最終 [tests/html_test/silk_M.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/silk_M.html) blob：`c5841798da668b2269615aa1742bec2ab5395bf3`。

測試頁新增兩個場景按鈕：

1. `ordinary`：一般 hosiery leg patch。
2. `rise`：hip／rise stitch patch。

兩種場景皆由固定 camera-angle／NDC 掃描選取真實可見 hosiery triangle，然後呼叫既有 `beginGrab()`。拖曳呼叫原有 `targetFromVector()`，釋放呼叫原有 `release()`；沒有重寫 `physics()`、`drape.step()`、collision 或 derived-data 演算法。

### 時鐘與輸入

- 場景重設為 wardrobe index 0、120D、elastic 65、wind enabled／strength 1。
- Capture 暫時覆寫 reduced-motion 對模擬的差異，並記錄使用者原本的偏好。
- 每個 synthetic display frame 傳入固定 `1/90 s` timestamp，並斷言實際完成恰好一個 fixed substep。
- 共 150 frames：step index 0–44 為 45 個 world-space drag frames；index 45 呼叫 `release()`；index 46–149 為 104 個 settling frames。
- 原本的 frame order 保持不變：`dressHull.clear()` → `physics(step)` → `drape.step(...)` → `drape.flush()`／derived data → render。
- Capture 期間暫停正常 RAF callback 的 solver 執行，由 harness 依序手動執行固定 timestamps。完成後先清除 synthetic clock／accumulator，再恢復正常 RAF，避免時間戳交接造成額外 fixed-step burst。

### 保存資料

Initial snapshot 包含 patch topology／neighbors／stitch copies、腿部 rest／calmRest／pose／collider 資料、dress-hull radii／hanging／contact、drape rest／calm pose／exposure／constraints／render mapping，以及 skirt／hem／edge-shadow 初值。

每個 fixed substep 包含：

- Stocking node displacement／velocity／position／normal／stretch，以及 seam／canonical stitch copies。
- Grab 的 anchor index／rest、contact-node owner／index、held／rise／releaseLift、tension；metadata 保存實際 pick triangle／face／UV／hit position 及 `planeNormal`。
- Leg pose／collider centers、reflex／swing／body matrix。
- Dress-hull sparse contact field；drape position／previous／airSpeed／flowDelay／exposure。
- Skirt render position／normal、hem-facing position／normal、edge-shadow pixels。

Typed arrays 以 little-endian base64 編碼。優先使用 `CompressionStream` 產生 gzip JSON；不支援時退回普通 JSON。Metadata 記錄 authoritative source blob SHA（`silk.html`：`3d303ec2fd11c47990f9ad715b72a2d09ec246ec) 及 test-page pre-edit base blob SHA（`91363c6c2957b619b0108d932c26f5b54032c66e)）。

### Capture 的驗收邊界

輸出刻意標記 `comparisonReady=false`、`tolerances=null`。此 harness 直接呼叫 HTML high-level input functions，不 dispatch DOM PointerEvent；因此不等於實體滑鼠、Win32 pointer capture／focus／Alt+Tab integration 測試。

必須在目標環境分別重複 ordinary／rise capture，核對逐步資料的 bitwise／numeric repeatability，制定每個 state field 的 tolerances，並實作 native decoder／comparator 接入 regression，才能接受 golden baseline 並完成 Stage 5。

## 5. 文件與版本

- [docs/IMPLEMENT_DETAIL.md §10.3](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md)：commit `612b4d1394cfa1b78e948a64fbaef0ff76dc1ce4`；blob `8baafb44eb1b53104dc13efdc2ae33760a93b86e`。
- [docs/WORK_STATUS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md)：final scope-correction commit `cab8761e3cafb80b99a65eff9b6ca47963ed03c5`；blob `b030ecefdbb2fe908da2de1bbf7dcd2ef6baac09`。
- [docs/WORK_LOG.md §57](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_LOG.md)：final commit `8ecd3f20e2bc1d52836c2c296455a2a7cc7cfe60`；blob `e433ea434a98774010791765db8490212f42f93a`。
- 本文件依 WORK_PROMPT 要求完整覆寫，不延續舊報告的結論。

## 6. 遞迴影響檢查與驗證

- 修改範圍是測試頁及文件。Authoritative `silk.html` 未修改，blob 仍為 `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`。
- `dressHull.captureState()`、`drape.captureState()` 都回傳 typed-array copies，不把 solver-owned arrays 交給序列化流程修改。Profiler 只新增 `recording` read-only getter。
- `animate()` 的 RAF schedule gate 只在 reference capture 執行期間生效；正常頁面仍走原有 RAF callback 和原有 solver ordering。Reduced-motion override 也只在 capture active 時生效。
- GitHub read-back 後，最終 test page 的 7 個實際 script blocks 均通過 V8 syntax parsing；source checks 確認只有一個 after-frame hook，並確認新增 snapshot fields 與 source SHA metadata。
- 本環境**沒有**執行 Chrome／WebGL runtime capture，未產生 ordinary／rise JSON；也**沒有**重跑 Windows/UCRT64 build、native regression 或 D3D11 runtime。
- 本輪沒有修改 native C／HLSL／CSO／ABI、build scripts、native regression source、人工 `tests/compile.log`／`tests/debug.log`，也沒有使用 foundation branch source。

## 7. 既有人工測試基線與下一步

本輪重新讀取的人工紀錄：

- `tests/compile.log`（blob `719fb9f278359bffe9006a879761d7eaa61cffe0`）：Debug math/profile/geometry/skirt 3,272,315 assertions PASS；native serial／parallel 113-step trajectory matched；jobs／wool 測試通過；Win32 integration 17/17；Debug／Release 各 19 個 SM5.0 entrypoints 編譯成功，package／PE audit PASS。
- `tests/debug.log`（blob `293005da7893718b6d3e8a5f89fb5bc36c4f1bcd`）：D3D11 Feature Level 11_1、176 frames、正常 shutdown；13 CPU metrics、2 GPU metrics、4 dropped GPU queries、0 query errors。

這些人工結果只代表原先被測試的 native source revision；本輪沒有重跑，不能當成本輪新修改的 runtime test。

**下一個必要步驟：**在目標 Chrome／GPU 環境分別執行 ordinary 與 rise capture，各至少重複兩次並提供 JSON／JSON.GZ。核對 150 frames、每 frame 一個 1/90 s substep、來源 SHA 與重複性後，才能建立 native decoder／comparator 及逐欄 tolerances。Stage 5 freeze 前不改 authoritative solver；性能優化則另需可歸因的 GPU／mesh 證據。
