# 工作報告：Hosiery UV-to-course mapping 前置切片

日期：2026-12-17  
目標分支：native-d3d11-dev  
本次開工前 HEAD：202d48ae1ca0d3b2c86c36ab540f394541c2a253  
本次最後一個程式提交：a3396f30ea29718ceb789cb3b5201ef0c6a98967  
本次工作：建立絲襪 UV chart 到 source knit-course／rise height 的獨立 C evaluator，補充 regression fixtures，並同步 Plan、Detail、SILK_REF 與工作紀錄。

## 1. 規格與來源基線

已閱讀 docs/WORK_PROMPT.txt、前次 LAST_WORK_REPORT.md、完整 WORK_STATUS.md、tests/debug.log、tests/compile.log，以及本 branch 的 IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md、SILK_REF.md、NAMING_CONVENTIONS.md、GITHUB_MARKDOWN_LATEX_RULES.txt。專案行為優先序依 WORK_PROMPT：專案固定要求 → 本 branch silk.html → SILK_REF.md → Plan／Detail；foundation branch 只作符合本專案條件後的設計參考。本次沒有複製 foundation branch 的 C/HLSL。

開工基線的人工 log：
- tests/compile.log 記錄 make clean test 為 1230 assertions PASS，以及 debug/release build、package、PE import audit 與 clean。
- tests/debug.log 記錄 D3D11 Feature Level 11_1、662 frames 及正常 renderer/window cleanup。其 renderer.clear_present 是局部 CPU timing scope，不是完整 frame time、GPU time 或 FPS。

以上紀錄是開工時分支上的最新人工測試結果。本次 source/test commits 發生在這些紀錄之後，因此它們不涵蓋本次新增的 course-map API 和 fixtures；本次沒有覆寫或偽造人工 logs。

## 2. Source audit 與實作邊界

本次核對本 branch silk.html 中的 legOpening Hermite curve、courseOffset、courseHeight、legAzimuth、riseHeight 與 tightsGeometry，並對照 SILK_REF.md §14.3.1、§14.4.1–14.4.3。來源索引：

- [Profile/body/leg/tights 原始碼](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39104-L39886)
- [SILK_REF §14.3–§14.4](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md#L802-L1021)
- [本 branch geometry API](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/geometry.h)
- [本 branch geometry implementation](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/geometry.c)

Plan 的 Stage 2 已有單側 leg skin chart builder，但尚沒有獨立 hosiery chart 的 UV-to-course mapping API。這一輪只落地該 evaluator，不把它擴稱成完整 tightsGeometry。

## 3. 本次程式變更

新增 SilkTightsCourseMap 與 SilkTightsCourse。新增函式：

- silk_geometry_prepare_tights_course_map：由本 branch 36 個 legOpening landmarks 建立 Hermite slopes，並依來源把週期曲線首尾 tangent 設為零。斜率資料集中準備一次，避免每次 vertex sample 重算。
- silk_geometry_sample_tights_course：接收 u、v、side 與唯讀 course map，依來源次序執行 side-aware legAzimuth、courseOffset、courseHeight、riseHeight，輸出角度、course offset 及最終 model-space height。輸入需 finite、U/V 位於 [0,1]、side 為 -1 或 +1；失敗時不部分覆寫 output。

相關 commits：
- src/geometry.h：[09a5b800ab9825a90b65252e6b4fde1048462f15](https://github.com/einekuhmachtmuh/silk/commit/09a5b800ab9825a90b65252e6b4fde1048462f15)
- src/geometry.c：[8c4ad64e18714229503867db6570f4ff89f067cb](https://github.com/einekuhmachtmuh/silk/commit/8c4ad64e18714229503867db6570f4ff89f067cb)
- tests/math_test.c：[a3396f30ea29718ceb789cb3b5201ef0c6a98967](https://github.com/einekuhmachtmuh/silk/commit/a3396f30ea29718ceb789cb3b5201ef0c6a98967)

新增測試 fixtures 涵蓋左右腿在 saddle course 的角度／offset／height、上緣 rise height、未初始化／NULL map、U/V 超界、NaN、無效 side、NULL output 與 output preservation。測試已登錄至 main，但本次沒有執行。

## 4. 文件同步

- docs/IMPLEMENT_DETAIL.md §3.4：記錄 map preparation、sample API、錯誤語意及尚未完成的 mesh／rise work。
- docs/IMPLEMENT_PLAN.md Stage 2 與驗收矩陣：標記 evaluator 已落地；完整 hosiery chart、rise graph 等仍待建置。
- docs/SILK_REF.md §12.2、§14.3.2：補入目前 native implementation quick links，清楚區分 source mapping evaluator 與完整 tightsGeometry。
- docs/WORK_STATUS.md：追加本次工作狀態、提交及驗證限制。
- 本報告已完整覆寫，以免沿用前一輪 skin-chart 工作的舊結論。

文件提交：
- Detail：[33ab10e91f1ed755ae8031065c6e27df6d8ff3e9](https://github.com/einekuhmachtmuh/silk/commit/33ab10e91f1ed755ae8031065c6e27df6d8ff3e9)
- Plan：[77a37c5ee92fbfdf2788d1990d35366eaa2c64f5](https://github.com/einekuhmachtmuh/silk/commit/77a37c5ee92fbfdf2788d1990d35366eaa2c64f5)
- SILK_REF：[418e82f0489a13351b6d699eaeb89f9a8c69d519](https://github.com/einekuhmachtmuh/silk/commit/418e82f0489a13351b6d699eaeb89f9a8c69d519)
- WORK_STATUS：[4f436ebeac6d9e7ffe26a7f84b398a0c5df14a64](https://github.com/einekuhmachtmuh/silk/commit/4f436ebeac6d9e7ffe26a7f84b398a0c5df14a64)

## 5. 驗證結果與限制

本次透過 GitHub source readback 靜態核對：
- header 中型別、API 宣告及 include guard 位置；
- C implementation 的 helper／API 順序、source course mapping 次序、map reuse 與 output commit；
- regression test 的宣告及 main registration；
- Detail／Plan／SILK_REF／WORK_STATUS 的章節位置與索引連結。

**本次沒有執行 GCC、Clang、make clean test、ASan／UBSan、MSYS2 UCRT64 debug/release build、PE import audit 或 Windows D3D11 runtime。** 我嘗試用 git clone 建立本機 checkout，但執行環境回報 DNS 無法解析 github.com（Could not resolve host），因此無法取得本機工作樹執行 host tests；GitHub API 查詢最終提交亦沒有回傳 push workflow run。故不能確認新增程式已編譯，也不能宣稱新增 fixtures 通過。開工時 1230 assertions PASS 是前次人工 log 的基線結果，不是本次結果。

未修改 silk.html、Makefile、build script、renderer、HLSL、shader 或 assets；沒有進行 shader optimization，故本次沒有觸發 D3D_11_1_OPT_GUIDE 的 shader optimization gate。

## 6. 尚未完成與下一步

仍未實作：
- tightsSupport 的 finite-difference surface／normal 與 seam、anterior、overBrief 修正；
- 每腿 hosiery chart positions／UV／indices、saddle face omission、8-band rise bridge；
- canonical rise stitch graph、copies／adjacency／incident faces、joined normals；
- restWale、riseWeave、stretch attribute 與 material integration；
- pelvic saddle、briefs、skirt hull/rest geometry、leg colliders、scene build integration。

下一步先在可用 host／MSYS2 UCRT64 環境執行最新 branch 的 make clean test、scripts/build.sh debug、release、clean，修正編譯或數值偏差；通過後再實作 tightsSupport 及 hosiery grid，然後依 Detail 的依賴順序建立 rise graph 與後續幾何。