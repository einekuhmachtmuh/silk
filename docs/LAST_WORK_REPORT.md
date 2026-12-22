# 本輪工作報告（2026-12-22）

## 工作範圍

- Repository：einekuhmachtmuh/silk
- Branch：native-d3d11-dev
- 檢查：`docs/WORK_PROMPT.txt`、`docs/LAST_WORK_REPORT.md`、`docs/WORK_STATUS.md`、`tests/debug.log`、`tests/compile.log`、`docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md)、V3 test page／comparator、ordinary／rise diff。
- 本輪目標：核實使用者提供的 ordinary／rise V3 comparison，更新當前 gate 狀態，判斷是否有依據繼續修改 capture source 或 native implementation。

## V3 repeatability 結果

| 指標 | ordinary | rise |
|---|---:|---:|
| 比較範圍 | Initial + 150 frames | Initial + 150 frames |
| Numeric fields | 7,777 | 7,776 |
| Numeric values | 91,986,453 | 102,961,815 |
| Exact numeric values | 91,986,453 | 102,961,815 |
| Typed-array bitwise-equal elements | 91,929,092 | 102,852,741 |
| Differing numeric fields | 0 | 0 |
| Structural／non-numeric differences | 0 | 0 |

來源：
- [ordinary_diff.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/ordinary_diff.txt)
- [rise_diff.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/html_test/rise_diff.txt)

Comparator 的 numeric exact 判斷使用 `Object.is`（成對 NaN 也視為相同）；typed-array byte equality 是獨立統計。比較未套 tolerance。故兩個 scenario 各自的 initial state + 150 frames 已有 exact numeric repeatability 證據，但 bitwise equality 未達 100% 不等於數值欄位差異。

## Source／comparator 核對

- V3 exporter 為一行 header + 150 行 frame，每步保存 solver dynamic state 與 hosiery／skin／skirt／hem／edge-shadow derived render arrays；skirt／hem static index buffers 唯一位於 initial header。
- Comparator 驗證 source/test-page SHA、scenario／pick、clock／wind／input、initial topology、typed-array descriptors、每一步的 dynamic／derived arrays，以及恰好 150 frames／EOF；不比較 native state，也不建立 tolerances。
- V3 header 仍使用 `comparisonReady=false`、`tolerances=null`。這符合工具只負責 HTML repeatability 的契約，不能因 comparison PASS 擅自提升成 accepted golden。

## 原始檔可取得性

GitHub `tests/html_test/` 目錄目前包含 `ordinary_diff.txt`、`rise_diff.txt`、`silk_M.html`、`reference_repeatability.html` 與 Chrome launcher，沒有原始 `.jsonl`／`.jsonl.gz` capture pairs。Diff 只記錄 aggregate metrics，不含 native comparator 所需的 per-field values；無法從摘要反推出原始 oracle。

因此，本輪確認的是 HTML 同一 scenario 的 repeatability gate；尚未完成 native decoder、HTML-vs-native per-field comparison、tolerances、native regression，Stage 5 仍未 freeze。

## 修改與遞迴影響

本輪沒有修改 `silk_M.html` 或 comparator：目前兩份差異摘要皆為 0 differing numeric fields／0 structural differences，沒有測試結果支持進一步修改 capture source。只同步更新：
- `docs/WORK_STATUS.md`：記錄兩個 scenario 的最新數值、repeatability 已完成及缺少原始 capture 的限制。
- `docs/WORK_LOG.md`：新增 §70，記錄 evidence、判斷、影響界線與下一 gate。
- `docs/IMPLEMENT_DETAIL.md` §10.3：移除「V3 真實 capture 尚未執行」的過期狀態敘述，保留 capture-only／native comparison 限制。
- `docs/LAST_WORK_REPORT.md`：以本報告取代前一輪完整報告。

沒有修改 authoritative `silk.html`、native C／HLSL／CSO／ABI、build／package scripts、native tests、camera／input／solver／renderer 或 manual `tests/compile.log`／`tests/debug.log`。沒有使用 `native-d3d11-foundation` source；它無法補足目前缺失的原始 V3 files，也不能代替 HTML/native comparison。

`IMPLEMENT_PLAN.md` 與 `SILK_REF.md` 不修改：Stage 5 acceptance 和 authoritative source semantics 沒有改變。

## 驗證與未執行項目

- GitHub read-back：確認兩份 diff numbers、V3 metadata 保持 `comparisonReady=false`／`tolerances=null`，並核對 comparator 的 exact numeric 與 byte equality 分離統計。
- 已核實 repository 未提交原始 V3 paired captures，因此不能在目前 branch checkout 中重新執行完整 comparator 或 native comparison。
- 本輪沒有執行 V8 syntax tests、Windows/UCRT64 build、native regression、D3D11 runtime 或 GPU profiling；沒有修改 source，因此也沒有宣稱這些測試通過。
- `tests/compile.log`（blob `719fb9f278359bffe9006a879761d7eaa61cffe0`）及 `tests/debug.log`（blob `293005da7893718b6d3e8a5f89fb5bc36c4f1bcd`）保持原樣；其既有 PASS 只對應各自記錄的 source revision，不涵蓋本輪任何新 native change。

## 下一步

取得 ordinary／rise V3 原始 JSONL／JSONL.GZ capture pairs 後，實作 native streaming decoder／comparator，將每一 HTML state field 映射到 native owner，先定義欄位語意及單位，再以重複 capture 結果與數值分析決定 per-field tolerances，最後接入 `scripts/build.sh debug` 執行的 regression suite。完成前不凍結 Stage 5，也不進入 authoritative solver／HLSL optimization。
