# 本輪工作報告

更新日期：2026-12-21  
工作分支：`native-d3d11-dev`

## 工作狀態

依使用者提供的 `ordinary_diff.txt`／`rise_diff.txt`，完成 V2 HTML reference harness 的 initial wind-state nondeterminism 修正，並同步更新 repeatability validator 與實作文件。原生專案的 Stage 5 correctness baseline 尚未 freeze；本輪沒有修改 native solver、renderer 或 HLSL。

## 比較結果

ordinary capture pair：5,879 numeric fields、11,657,016 numeric values；11,656,629 values 完全相同，typed-array bitwise 相同 11,599,571 個元素；只有 6 個欄位不同。

rise capture pair：5,878 numeric fields、14,951,040 numeric values；14,950,551 values 完全相同，typed-array bitwise 相同 14,841,780 個元素；同樣只有 6 個欄位不同。

兩組差異的欄位均為：

`initial.drape.lastGust`、`initial.drape.windX`、`initial.drape.windZ`、`initial.drape.airSpeed`、`initial.drape.flowDelay`、`initial.drape.exposure`。

兩組皆為 0 個 structural／non-numeric differences；其餘 initial fields 及全部 150 個 frame 的 dynamic fields 相同。沒有套用 tolerance。這份證據支持問題位於 initial wind snapshot，不支持修改 solver trajectory，也不構成 Stage 5 acceptance。

## 根因

authoritative `silk.html` 的 skirt `reset()` 只回復 `pos`／`prev`、`awake`、`dirty`、`pinch`，不重設 `windX`、`windZ`、`lastGust`、`airSpeed`、`flowDelay`、`exposure`。正常 RAF 在 capture 前已推進頁面 wind cycle；舊 harness 卻在送入第一個明確 `fixedWindTimeSeconds=(stepIndex+1)/90` 前就執行 initial `drape.captureState(true)`，將 ambient clock 留下的 wind data 寫入 initial snapshot。

原始 `updateAir()` 是 deterministic function of time／strength／rest geometry。第一個 solver substep 使用 `time=1/90`、`strength=1`，因此 initial snapshot 應先記錄該同一輸入對應的 wind-derived state。

## 修改

1. `tests/html_test/silk_M.html`：test-only drape API 新增 `prepareReferenceWind(time,strength)`，僅包裝既有 `updateAir()`。capture 在 initial snapshot 前呼叫 `drape.prepareReferenceWind(STEP_SECONDS,1)`，檢查 `lastGust` 與 wind array lengths，並保存正規化後的 initial drape state。沒有執行 `step()`、integration、constraints、collision 或 render flush。
2. 同檔 V2 metadata 新增 `windInitialization='pre-evaluated-first-fixed-step-before-initial-snapshot'` 及 `initialWindTimeSeconds=1/90`。
3. `tests/html_test/reference_repeatability.html`：兩欄加入 compatibility keys；V2 validator 嚴格要求新 contract，避免舊 V2 initial state 與新 captures 混比。V1 reader 保留。

Source commit：`4a7fc2fc03705e0d58265a380078bd2f1aa6700e`（blob `0906c79a7b2f683b8c5ce8a08b33009eb4260fe4`）  
Comparator commit：`7a76ba2d293c2812898e4dab2f8a631a6049b644`（blob `061d3c4e5cd37def8e9b8939634405210a63702d`）  
Implementation detail commit：`b3a72210f764e7e8294e1d9b924b008c1251719d`（blob `b5dc505ca97d443908a80eb017f4a71657c7d52e`）  
Work log commit：`f18f1c108638bf492640abb505d24c619fa83852`（blob `ee2388acb5d4eea82566c97f48c03acd529a7a00`）  
Work status commit：`0b6b585f5b1413bfce877012860f07fc712540d8`（blob `b1944ccc70b2871b9c6dc34739967bb2d0271546`）

## 影響範圍檢查

僅修改 test-only HTML capture 的 wind pre-evaluation／initial serialization 與 comparator metadata validation。原始 `updateAir()` 公式、`step()`、wind envelope、Verlet integration、三輪 in-place PBD、collision、contact、render mapping／flush、input、camera、正常 RAF 時鐘均未修改。authoritative `silk.html`、native C／HLSL／CSO／ABI、build scripts、native regression、package 與人工 `tests/compile.log`／`tests/debug.log` 均未修改。

本輪依 `docs/SILK_REF.md` §14.8 核對 authoritative source；未使用 `native-d3d11-foundation`。`IMPLEMENT_PLAN.md` 與 `SILK_REF.md` 不需修改：它們的規範／source semantic 沒有變化。`IMPLEMENT_DETAIL.md` §10.3、`WORK_LOG.md` §66、`WORK_STATUS.md` 與本報告已更新。

## 驗證

- V8 syntax parse：修改後 `silk_M.html` 七個 inline scripts 全數通過；`reference_repeatability.html` script 通過。
- Synthetic wind-state fixture：從測試頁抽取實際 `updateAir()`，比較 cold initial state、先前已推進其他 gust cycle 的 stale state，以及重複 first-step initialization。以相同 rest geometry、`time=1/90`、`strength=1` 更新後，`windX`／`windZ`／`lastGust`／`airSpeed`／`flowDelay`／`exposure` 逐值一致。
- GitHub read-back：source 與 comparator 更新提交完成；文件記錄了相應 commit／blob SHA。修正前 diff files 保留不變。

## 尚未完成／不可宣稱

沒有目標 Chrome／WebGL 執行環境，故本輪沒有取得修正後 ordinary／rise 150-step captures，也沒有執行實際 gzip／File System Access 寫檔。沒有 Windows/UCRT64 Debug／Release build、native regression、D3D11.1 runtime 或 GPU 測試。原有人工 compile/debug logs 是較早 source revision 的有效紀錄，不覆蓋本輪 test-page 修改。

V2 仍只在 9 個固定 indices 保存完整 derived render arrays；`IMPLEMENT_PLAN.md` §8.1 的 per-step render-output oracle 要求尚未證明滿足。Stage 5 必須等新 ordinary／rise capture 重複性通過、per-field tolerances 有依據、native decoder／comparator 接入 regression，且 derived checkpoint 覆蓋足夠後才能 freeze。Stage 5 前不修改 authoritative stocking／skirt solver 或 HLSL optimization。

## 下一步

使用修正後 `silk_M.html`，在相同目標 Chrome／GPU／viewport／DPR 下對 ordinary 與 rise 各重複至少兩次，將新 V2 JSON／JSON.GZ 用 comparator 比較；舊 V2 captures 因缺少新 wind-initialization metadata，必須重新 capture。
