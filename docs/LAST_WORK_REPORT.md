# 工作報告：Release -O3 與 hosiery tightsSupport 前置 evaluator

日期：2026-12-18  
目標分支：native-d3d11-dev  
本次開工前 HEAD：`2c6ca43ab5c57fe95bb0b11cda69f7e4c7852a39`  
程式提交：`67c6e201508e7ff9faa308346252dc68376c2903`（build／geometry）、`652208822320ec16dab37f94aec170a99183a2f2`（tests）  
文件提交：`137ccf4cd9a11050e7a231e7df80e8f93f1a000d`

## 1. 規格與工作基線

已依 `docs/WORK_PROMPT.txt` 的順序閱讀 WORK_PROMPT、前次 LAST_WORK_REPORT、完整 WORK_STATUS、人工 `tests/debug.log` 與 `tests/compile.log`，再核對本 branch 的 IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF、NAMING_CONVENTIONS、Markdown／LaTeX 規則及 `silk.html` 原始碼。沒有將 foundation branch 的 native C/HLSL 當成 dev branch 現有實作，也未從該分支複製程式碼。

開工時最新人工紀錄為：`tests/compile.log` 的 `make clean test` 顯示 1259 assertions PASS，另有 debug／release package 與 PE import audit 記錄；`tests/debug.log` 記錄 Feature Level 11_1、637 frames 與正常 renderer／window cleanup。`renderer.clear_present` 平均 16.4574 ms 是該局部 CPU timing scope，不是完整 frame time、GPU time 或 FPS。這些 log 均早於本次修改，不能當成這次的驗證結果。

## 2. Release GCC optimization

`scripts/build.sh release` 明確傳入 `OPT_LEVEL=-O3` 與 `TEST_OPT_LEVEL=-O3`；Makefile 以這兩個變數組合 application `CFLAGS` 與 test `TEST_CFLAGS`。Debug application 使用 `-O0 -g3`；Debug test 維持 `-O2`。因此 Release 的 application 與 regression test compile path 均設定為 `-O3`，而不只是其中一個 target。

沒有加入 `-Ofast`、`-ffast-math`、`-ffinite-math-only` 或其他放寬浮點語意的旗標。`-O3` 是 compiler optimization setting，不構成效能改善證據；仍須以 regression tests、逐步數值對照及 end-to-end profiling 驗證。

## 3. `tightsSupport` scalar evaluator

核對本 branch `silk.html` 的 `tightsForm`、`tightsSupport`、`saddleRail`、`saddleNormal`、`briefWaist`、`inguinalRecess` 與 `pelvicSurface`，並對照 SILK_REF §14.4.1。新增 `silk_geometry_sample_tights_support`：

- torso height 以下透過 side-aware `saddleRail` mapping 取樣 `legPoint`；torso height 以上透過 `torsoSection`／`pelvicSurface` 取樣骨盆面。
- across tangent 使用 `theta±0.002`；up tangent 使用 `y±0.001`；normal 依 `-side * cross(across,up)`。
- 保留 bifurcation seam 對 `saddleNormal` 的混合、normal.x lateral fade、anterior normal blending、overBrief offset、inguinal recess 與中央 shallow recess 的原始次序。
- API 要求 profile、arch lookup、course map 已初始化，theta 位於 [-π,π]，side 為 -1 或 +1，y 位於 [2.94,4.015]；失敗時不部分覆寫 result。

這是 scalar support position evaluator，不會建立 vertex／UV／index、mesh normals／bounds、完整 `tightsGeometry`、8-band rise bridge 或 canonical stitch topology。

## 4. Regression fixtures 與文件同步

`tests/math_test.c` 新增左右兩側上段 pelvic support reference comparison、lower saddle 與 seam-region finite checks，以及 invalid dependencies、domain、side、NaN、NULL output 和 output-preservation fixtures。測試已登錄至 `main`，但本次沒有執行。

同步更新 IMPLEMENT_PLAN §8.2／Stage 2、IMPLEMENT_DETAIL §3.4／§10、SILK_REF §12.2／§14.3.2、WORK_STATUS 與本報告。保留既有章節順序；Plan 只記錄階段與最佳化政策，函式細節留在 Detail，原始演算法索引留在 SILK_REF。

Source references:

- [本 branch hosiery／pelvis 原始碼](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39104-L39886)
- [SILK_REF §14.4.1](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md#L975-L1005)
- [新 C evaluator](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/geometry.c#L1502-L1825)
- [新增 regression fixtures](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/math_test.c#L686-L866)

## 5. 驗證限制

本次完成 GitHub source readback 與靜態 diff／章節比對，但沒有可用本機 checkout／MSYS2 UCRT64 環境，因此沒有執行 GCC／Clang、`make clean test`、ASan／UBSan、`scripts/build.sh debug`／`release`／`clean`、PE import audit 或 Windows D3D11 runtime。不能宣稱新增 evaluator 編譯成功、tests PASS，或 `-O3` Release 實際建置完成。既有 compile.log 的 1259 assertions PASS 僅屬修改前人工基線；未修改 `tests/compile.log` 或 `tests/debug.log`。

本次沒有修改 `silk.html`、renderer、HLSL、shader、CSO、textures 或其他 assets；沒有做 shader optimization，因此沒有觸發 D3D_11_1_OPT_GUIDE 的 shader optimization gate。

## 6. 尚未完成與下一步

尚未實作每腿 hosiery chart positions／UV／indices、saddle face omission、8-band rise bridge、canonical rise stitch identities／copies／adjacency／incident faces、joined normals、restWale／riseWeave／stretch attributes，以及 pelvic saddle、briefs、skirt、colliders、scene integration。

下一步先在 MSYS2 UCRT64 驗證 Release 的 application 與 test compile commands 均使用 `-O3`，並執行 `make clean test`、Debug／Release／clean 與 PE import audit；通過後再按 IMPLEMENT_DETAIL §3.4 建立每腿 hosiery chart 與 rise bridge。
