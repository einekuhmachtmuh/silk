# 工作報告：建立 native-d3d11-dev 與移植規格

日期：2026-12-17  
Repository：`einekuhmachtmuh/silk`  
Branch：`native-d3d11-dev`  
起始點：`main`，commit `a9fd4787c8d7bb1a63190e26ace492cae9afd88c`

## 1. 分支與來源檔案

已實際建立 `native-d3d11-dev`，由 `main` 建立，不是由 `native-d3d11-foundation` 建立。此 branch 不包含 foundation branch 的 native C/HLSL 實作。

已帶入：
- `silk.html`：foundation branch 原始 blob，保持 byte-exact。
- `docs/NAMING_CONVENTIONS.md`：foundation branch 原始 blob，保持 byte-exact。
- `docs/GITHUB_MARKDOWN_LATEX_RULES.txt`：`native-d3d12-rtx4060-dev` 原始 blob，保持 byte-exact。
- `docs/SILK_REF.md`：由 foundation branch 複製，之後為遵守 LaTeX 規則調整公式排版。原先 40 個 display-math 區塊整理為 56 行單行公式；多行獨立等式拆開，唯一的 `operatorname` 正規化為帽號單位化記法，並補齊公式前後空行。未刻意改寫其演算法內容。

`main` 開工時沒有 `docs/LAST_WORK_REPORT.md`（GitHub 404）。因此本文件是在新 branch 新建，不能聲稱已讀取 main 上不存在的舊報告。foundation branch 的舊報告已閱讀，但只作背景參考。

## 2. 新增文件

- `docs/WORK_PROMPT.txt`：將本任務長提示整理為目標、優先序、固定範圍、平台／建置、效能等價性、debug 與文件規則。
- `docs/IMPLEMENT_PLAN.md`：概括移植計畫及索引，涵蓋架構、資料流、CPU/GPU 分工、render passes、camera/input、最佳化驗證、階段與驗收矩陣。
- `docs/IMPLEMENT_DETAIL.md`：逐函式規格，涵蓋 Win32 lifecycle、diagnostics/jobs、數學／geometry、stocking picking/patch/physics、skirt solver、camera、resources/HLSL/renderer、fixed-step、error handling 與 build/test contract。
- `docs/WORK_STATUS.md`：記錄分支起點、來源檔案、文件工作與未執行的驗證。

兩份 IMPLEMENT 文件均明確標示為**規格，不是已完成實作**。函式名稱與模組是建議的目標介面；實作時仍須依 NAMING_CONVENTIONS、Allman style，並按工作項目重新閱讀 SILK_REF 對應章節及 silk.html 實際程式段落。

## 3. 已核實的源碼差異

HTML 原始 `fabric` 初始值為 denier 20、elastic 65、skirt 0；專案要求把 denier 固定為 120、elastic 維持 65、skirt 維持預設款式。120D shader base coverage 公式在 120D 時得到 0.966，但這是 shader 的視覺 heuristic，不是實測孔隙率、透明率或材料纖維覆蓋率。

HTML 原始右鍵控制是 orbit，pitch target 受窄範圍限制；本專案要求右鍵沿 camera right/up pan，yaw/pitch 完全自由。HTML tension 達閾值會觸發 tear；本專案不做撕裂，故無 tear 後的拉伸飽和政策屬於必須明確設計及驗證的專案行為，不可宣稱是原始 HTML 的既有語意。

## 4. 最佳化與驗證界線

Plan/Detail 將 CPU reference、逐 fixed-step state comparison、GPU ping-pong、rise-stitch synchronization、face-correction wavefront、skirt PBD ordering、nonblocking GPU timestamps、UCRT PE import audit 與 runtime screenshot 列為驗證門檻。沒有測量／比較前，不把 GPU compute、更多執行緒或 shader 複雜化當作效能改善。

## 5. 本次未執行事項

本次是 branch／文件初始化，**尚未**新增 C/HLSL source、`scripts/build.sh`、Makefile、CSO、textures 或測試程式；也沒有可執行檔。因此沒有執行 MinGW UCRT build、Feature Level 11_1 啟動、MSYS2 DLL import audit、shader compilation、debug log、GPU profiling、畫面等價性或 benchmark。這些結果不可標記為通過。

## 6. 參考來源

- [foundation: silk.html](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html)
- [foundation: SILK_REF.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md)
- [foundation: NAMING_CONVENTIONS.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md)
- [foundation: IMPLEMENT_DETAIL.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md)
- [foundation: HOSIERY_DENIER_AND_RENDERING.md](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/HOSIERY_DENIER_AND_RENDERING.md)
- [d3d12: GITHUB_MARKDOWN_LATEX_RULES.txt](https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/docs/GITHUB_MARKDOWN_LATEX_RULES.txt)
