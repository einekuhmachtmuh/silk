# 工作報告：深化 D3D11 移植計畫與逐函式規格

日期：2026-12-17  
Repository：`einekuhmachtmuh/silk`  
Branch：`native-d3d11-dev`  
本次工作起點：`36edf7d8c50b366f0efa0a9564bf446aa616e9fe`

## 1. 本次工作範圍

開始前讀取本 branch 的 `docs/WORK_PROMPT.txt`、`docs/LAST_WORK_REPORT.md)、`docs/WORK_STATUS.md)，再對照本 branch 的 `silk.html`、`SILK_REF.md)、`NAMING_CONVENTIONS.md)、`GITHUB_MARKDOWN_LATEX_RULES.txt)，及 foundation branch 的 `IMPLEMENT_DETAIL.md)、`SILK_REF.md)、`HOSIERY_DENIER_AND_RENDERING.md)。

已深化 `IMPLEMENT_PLAN.md` 與 `IMPLEMENT_DETAIL.md)，保留原本章節分段與順序。Plan 補充材料證據界線、D3D11 執行模型、yarn shadow／pose 的高層驗收、精確遠近腿排序 predicate 及 Plan-to-Detail 索引。Detail 補充 nearest-hit input contract、bounded no-tear policy、非破損 pose/reflex、精確 skirt solver topology／contact deposit／hull、camera orientation、intact yarn shadow、HLSL/material pipeline 及 CPU/GPU 同步限制。

## 2. 匯入 HOSIERY 研究文件

已將 foundation branch 的 `docs/HOSIERY_DENIER_AND_RENDERING.md` 帶入本 branch。來源 blob：`b4d0c31c7d9cfba8d066debdf366d457f0d726df`。

為避免錯誤套用分支設定，已把原檔頂端的 50D temporary override 改成明確說明：該值只屬於 foundation branch 的歷史比較測試；本 branch 仍依專案要求固定為黑色 120D、elastic 65。亦已註明 §6.2–6.3 是 foundation branch 當時 native C/HLSL 的歷史審計，不代表本 branch 已有那些原始碼。原研究主體與參考資料保留，display math 改成符合 repository 規則的單行形式。

## 3. 重要規格深化與核實

- **Denier/material：**120D 是 yarn linear density，不是 opacity、厚度或孔隙率；HTML 的 coverage equation 是視覺 heuristic。材料研究文件負責完整測量與研究資訊，Plan/Detail 僅訂定不應過度推論及 baseline-first 的實作順序。
- **Skirt topology：**原始 folds 有 10 個 landmark（含終點），使用前 9 個 phase；simulation grid 為 162×19 = 3,078 nodes。Render mesh 為 577×37 = 21,349 vertices，明確分開記錄。
- **Collision hull/contact：**dressHull 有 Y=144、A=128 intervals，y 範圍 [2.39,4.39]；contact deposit 是 5×5 max accumulation，需保持 azimuth wrap、seam duplicate 及 clear/deposit/drape 的同 substep 依賴順序。
- **No-tear：**移除 tear、rip cue 及自動 release；Detail 將 raw pointer delta 的 bounded input 寫成明確 project override，並要求以相同拖拉軌跡測試手感、release settling 與 solver stability。未把 tension>=1 後的行為冒稱為 HTML 定義。
- **Pull pose/reflex：**非破損腿部 pose、另一腿 follow 及 body swing 是來源可見行為；不移植 hand/glove 不代表可以一起刪除。只移除 tear pulse 與 hole-only skin relief。
- **Yarn shadow：**保留 intact yarn coverage、depth target、PCF skin shading 及 dirty dependencies；只移除 tear-only fray contribution。
- **D3D11 optimization：**補入 immediate context 單一 owner、沒有獨立 async compute queue 的假設限制、deferred context 必須經 capability check 與量測、DXBC 非最終 GPU ISA，以及不阻塞的 GPU query ring。

## 4. 文件結構與格式檢查

- `IMPLEMENT_PLAN.md` 原 §§1–14 保留，新增 §15 索引；沒有將逐函式規格重複貼入 Plan。
- `IMPLEMENT_DETAIL.md` 原 §§0–12 保留，新增 §4.9、§5.7、§7.9–§7.10，並補強原章節的資料依賴和輸入／輸出契約。
- `HOSIERY_DENIER_AND_RENDERING.md` 以 foundation 版本為主體，僅增加 branch applicability guard、歷史 native audit 範圍說明及單行 display math 排版。
- 三份修改文件的 display math 均檢查為單一實體行、公式前後留空行，且沒有 `\\operatorname`。
- 檢查 Plan-to-Detail 索引所指的 §4.9、§5.7、§7.9、§7.10 均存在。

## 5. 未執行事項與限制

本次只修改文件，沒有新增或修改 C/HLSL source、Makefile、`scripts/build.sh`、CSO 或 texture assets。未執行 MinGW UCRT build、D3D11 Feature Level 11_1 runtime、shader compilation、PE import audit、人工 `tests/debug.log`、GPU timestamp、畫面比較或 benchmark。因此本次屬於設計規格深化及靜態來源核對，不代表任何程式功能已完成或通過測試。

## 6. 參考文件

- [本 branch WORK_PROMPT.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)
- [本 branch silk.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html)
- [foundation IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md)
- [foundation SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md)
- [foundation HOSIERY_DENIER_AND_RENDERING.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/HOSIERY_DENIER_AND_RENDERING.md)
- [本 branch GITHUB_MARKDOWN_LATEX_RULES.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/GITHUB_MARKDOWN_LATEX_RULES.txt)
