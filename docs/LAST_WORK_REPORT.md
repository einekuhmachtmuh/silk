# 工作報告：legPoint correction pipeline 與 legSectionPoint

日期：2026-12-17  
目標分支：native-d3d11-dev  
本次工作前 HEAD：e5bf5083f8cdf6099854932399d0c2d24d5cd9e3  
程式提交：f2d5f281fca2cbee42cfe82546fc73eec856f0e4  
本次工作：加入 seatSections profile、source-ordered legPoint scalar evaluator、legSectionPoint bounded iteration 與 regression fixtures。

## 1. 開工基線

已依 docs/WORK_PROMPT.txt 指定順序閱讀本文件、docs/WORK_STATUS.md、tests/debug.log、tests/compile.log，再檢查 IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md、SILK_REF.md、命名規範與 Markdown 數學排版規則。

本次開始前的現況：
- 已有 math／profile primitives、20 點 leg profile、14 點 torso profile、12 點 thighArch profile。
- 已有 torso／leg center／half depth／pelvic surface／half-pelvis／adductorWidth／thighSurface scalar evaluators。
- 已建立 257-entry archOffsets lookup，但尚未由 legPoint 消費。
- 尚無完整 skin／hosiery mesh、scene builder、renderer geometry passes、HLSL 或 texture pipeline。

## 2. 人工測試紀錄基線

工作前讀取的 tests/compile.log 記錄：
- math/profile/geometry regression：637 assertions PASS；
- GCC 編譯、連結 application translation units；
- package staging 與 PE import audit；
- 未發現 MSYS2／MinGW runtime DLL imports。

這是本次修改前的人工紀錄；本次新加入的 seat profile、legPoint、legSectionPoint 與 assertions 未被該紀錄覆蓋。沒有修改該人工 log。

工作前讀取的 tests/debug.log 記錄 D3D11 Feature Level 11_1、1324 frames、renderer cleanup 與正常視窗關閉。其 CPU scopes 僅為 app.message_pump 與 renderer.clear_present；後者平均 16.5559 ms 不是 GPU time、完整 frame time 或 FPS。沒有修改該人工 log。

## 3. 本次實作

### 3.1 seatSections profile

- 從本 branch silk.html 的 11 個 seatSections landmark 擷取 height、peak、inset、breadth。
- 以 immutable static const arrays 保存 values；每個 SilkProfileSet 擁有相應 weighted-harmonic Hermite slopes。
- silk_profile_initialize 將 seat slopes 納入既有 temporary-owner transaction；新增 silk_profile_get_seat_curve non-owning view。
- profile 初始化若任一 curve slope 建置失敗，caller object 保持原狀。

### 3.2 legPoint

新增 silk_geometry_sample_leg_point，以本 branch silk.html 與 SILK_REF.md §14.3.4 為行為依據，按來源順序執行：
1. thighSurface base sample；
2. 以已建好的 257-entry archOffsets 執行 inner-arch radial correction；
3. anterior fairing，接續 inguinal recess；
4. 由 seatSections、glutealFold 計算 posterior seat volume；
5. posterior fold；
6. gap 非零時執行 side-aware radial garment offset。

輸入與所有中間值在 local storage 計算，只有全部成功且 float-representable 後才寫入 caller output。對來源 JavaScript 未明定的退化除數，本實作採失敗且不修改 output 的明確行為；特別是 arch radial length 為零、profile breadth 非正數或相關採樣失敗時不產生 NaN mesh point。

### 3.3 legSectionPoint

新增 silk_geometry_sample_leg_section_point：
- 初始參數按 side-specific stanceHeight 修正並 clamp 至 [0, torsoHeight]；
- 呼叫 legPoint 後，以 body-local target y 與 point.y 的差更新參數；
- 最多執行六輪；達到 source tolerance 或下一步不再改變參數即停止。

此 API 對應原始 bounded fixed-point procedure，不宣稱可解任意曲面或保證六輪內收斂。

## 4. Tests 與驗證狀態

新增 regression assertions 涵蓋：
- seatSections profile view 及 peak／inset／breadth landmarks；
- 未修正的 lower-leg sample；
- inner arch lookup consumption；
- anterior fairing／inguinal recess；
- posterior seat volume／fold；
- optional garment gap；
- left-side legSectionPoint fixed-point sample；
- invalid lookup、invalid side、NaN 及 output preservation。

本次沒有執行新增測試或建置。目前執行環境無法解析 GitHub host，無法取得工作樹；因此沒有 GCC／Clang、make clean test、ASan／UBSan、MSYS2 UCRT64、PE import audit 或 Windows D3D11 runtime 的本次結果。新增 assertions 不可宣稱 PASS。舊 compile.log 的 637 PASS 僅代表該 log 所列的前一輪 source／命令，不覆蓋本次修改。

沒有新的畫面、GPU timestamp、CPU/GPU numerical comparison 或 benchmark 結果。

## 5. 文件與來源

- IMPLEMENT_DETAIL.md：加入 seat profile getter、legPoint／legSectionPoint API contract；更新 archOffsets 已被 legPoint 消費的狀態及 geometry slice 現況。
- IMPLEMENT_PLAN.md：Stage 2 交付與驗收矩陣納入 seatSections、archOffsets、legPoint、legSectionPoint。
- WORK_STATUS.md：append 本次可恢復狀態、測試限制及尚未完成項目。
- LAST_WORK_REPORT.md：本文件完整覆寫。

本次以本 branch silk.html 及 SILK_REF.md 為語意來源；沒有從 native-d3d11-foundation 搬入 C/HLSL，也沒有修改 HLSL、shader guide、renderer、Makefile、build script、assets 或人工 logs。

## 6. 下一步

1. 在可用環境執行最新 HEAD 的 make clean test、GCC／Clang、ASan／UBSan；先確認新增 fixtures 與編譯警告。
2. 依 Plan／Detail 建立 legSectionPoint consumers、skin grid 與 hosiery grid；分別保留 topology、UV seam、normal seam、bounds 與資料 owner。
3. 完成 rise canonical graph、pelvic saddle、briefs、skirt hull/rest geometry 與 colliders，再進入 scene completeness gate。
4. renderer、interaction、solver integration 與任何 HLSL optimization 仍須遵守各自階段及 HLSL 前置閱讀閘門。

本次只完成 scalar geometry evaluator slice；沒有完成完整 geometry、scene、renderer、物理 solver 或效能最佳化驗收。
