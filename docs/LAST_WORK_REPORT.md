# 工作報告：單側 leg skin chart builder

日期：2026-12-17  
目標分支：native-d3d11-dev  
本次開工前 HEAD：e2132032a03a99148dd30c692d08eb38491a6df8  
更新本報告前 HEAD：7a8ef4d0e7bd06fc4795e4b9917aa018719a43db  
本次工作：依本 branch 的 silk.html，實作獨立單側 leg skin chart mesh builder，補上 topology／normal／bounds／ownership regression fixtures，並同步更新 Plan、Detail、SILK_REF 與工作狀態。

## 1. 開工基線與來源優先序

已先依 `docs/WORK_PROMPT.txt` 指定順序閱讀工作提示、上一份工作報告、工作狀態及兩份人工測試 log，再閱讀 `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、命名規範與 Markdown／LaTeX 規則。

開工前本 branch 已有：
- math／profile primitives，以及 20 點 leg、14 點 torso、12 點 thighArch、11 點 seatSections profiles。
- torso／pelvis／thigh／leg scalar evaluators、257-entry archOffsets、source-ordered `legPoint` 與 bounded `legSectionPoint`。
- 尚無 skin／hosiery mesh builder、rise graph、briefs／skirt mesh、colliders、scene builder 或完整 renderer geometry integration。

本次只使用本 branch `silk.html`（開工時 blob：`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`）的 `grid`、`closeNormalSeam`、`createLeg` 及現有 C scalar API。對照位置：
- [HTML grid 與 closeNormalSeam](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39538-L39598)
- [HTML createLeg](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39703-L39782)

沒有從 `native-d3d11-foundation` 大段搬入 C／HLSL；SILK_REF 中的 foundation native source 仍明確作為 reference only。

## 2. 本次實作

### 2.1 Mesh API 與 ownership

在 `src/geometry.h` 新增 `SilkGeometryMesh`，保存 positions、normals、UVs、uint32 indices、vertex/index counts、bounding sphere 及 side；並新增：

- `silk_geometry_build_leg_skin_mesh`
- `silk_geometry_destroy_mesh`

Builder 只負責單側 skin chart，不代表完整 `createLeg` 已移植，也不包含 hosiery 的 `tightsGeometry`、material、stocking attributes、rise stitching 或 renderer integration。

Result 必須零初始化或先經 destroy。Builder 先以 temporary owner 建構所有 arrays、normals 與 bounds，全部成功後才提交給 caller；任何失敗會釋放暫存配置並保持 caller result 不變。Destroy 釋放四個 arrays 並將結構清零。

### 2.2 Source topology 與 course mapping

依來源 U=128、V=140：
- 每側 chart 有 (128+1)×(140+1)=18,189 vertices。
- 每個 U column 先計算 source `courseOffset`；每個 row 依 `courseHeight` 修正高度，再呼叫既有 `silk_geometry_sample_leg_point` 產生 skin position。
- Saddle start row 為 114；index generation 依來源條件 `side * sin(angle) < -sqrt(1/2)` 略去 saddle 外側 triangles。
- row 114 至 139 共 26 rows，每列略去 32 cells，總計 832 cells；每側保留 17,088 cells，因此實際 index count 為 102,528。
- 有效 quad 使用來源 winding：(a,a+1,b+1) 與 (a,b+1,b)。

位置與 UV chart 保留完整 129×141 samples。略去 triangles 不代表刪除相應 vertices；未被引用的 vertex normals 保持零。

### 2.3 Normals 與 bounds

依 indexed triangle cross products 累加 area-weighted vertex normals，再執行來源 row-wise normal seam averaging，以及 side-specific saddle columns 的 normal.x=0 修正（從 row 123 起）。Seam 只連續化法線，不焊接 positions／indices，也不建立物理 adjacency。

Bounding sphere 以全部 chart positions 計算，包含未被 triangles 引用的 vertices。為避免 center 轉成 float 後造成 radius 因 round-down 而漏掉頂點，radius 以實際儲存的 float center 計算，並在 float rounding 向下時向上取到下一個可表示值。

## 3. Tests 與驗證狀態

`tests/math_test.c` 已加入並接入 main test runner 的 leg skin mesh fixtures，涵蓋：
- 左右 side 的 vertex／index counts；
- 首個 quad 的 source index winding；
- 左右側 saddle cell inclusion／omission；
- UV chart 角點；
- row endpoints 與既有 scalar `legPoint` 的對照；
- normal finite／unit checks、normal seam equality、side-specific saddle normals；
- bounding sphere containment；
- invalid profile／lookup／side、occupied destination、failure output preservation 與 destroy 行為。

**本次沒有執行上述新增測試。** 本輪沒有可供實際編譯此 branch 的本機工作樹，因此沒有執行 GCC／Clang、`make clean test`、ASan／UBSan、MSYS2 UCRT64 debug/release／clean build、PE import audit 或 Windows D3D11 runtime。新增 fixtures 只能記為「已寫入」，不能宣稱 PASS；也沒有聲稱已確認新程式碼能編譯或運行。

工作前讀取的 `tests/compile.log` 記錄 680 assertions PASS、GCC application compile/link、package staging 與 PE import audit（未發現 MSYS2／MinGW runtime DLL imports）。這份人工紀錄早於本次程式與測試修改，不能作為本次 builder 的編譯／測試證據。

工作前 `tests/debug.log` 記錄 D3D11 Feature Level 11_1、603 frames 及正常 renderer/window cleanup；`renderer.clear_present` CPU scope 平均 16.4434 ms。它不是完整 frame time、GPU time 或 FPS。本次沒有新的 Windows runtime session，也沒有修改人工 logs。

## 4. 文件與影響範圍

- `src/geometry.h`：新增 mesh owner／dimensions／API；最後以開工前原始 header 為底重建，回讀確認只有一份 `SilkGeometryMesh` 定義且所有宣告位於 include guard 內。
- `src/geometry.c`：新增 leg skin grid、course mapping、index generation、normal finalization、bounds 與 transactional cleanup。
- `tests/math_test.c`：新增並註冊上述 regression fixtures。
- `docs/IMPLEMENT_DETAIL.md`：更新 scalar／mesh 現況、skin／hosiery 分界及 mesh ownership／topology 契約。
- `docs/IMPLEMENT_PLAN.md`：更新 Stage 2 交付與驗收矩陣；明確指出這只是單側 skin chart builder，其他 Stage 2 閘門未完成。
- `docs/SILK_REF.md`：15 個 `silk.html` links 改指本 branch；新增 current native implementation 索引，將 foundation native source 區塊標成 reference only。
- `docs/WORK_STATUS.md`：追加本輪工作、來源、commit、測試限制及未完成事項。
- `docs/LAST_WORK_REPORT.md`：本報告。

沒有新增 translation unit，因此未修改 Makefile。沒有修改 `silk.html`、renderer、HLSL、shader、asset 或 build script；沒有進行 shader optimization，故未觸發 D3D_11_1_OPT_GUIDE gate。

程式變更的關鍵 commits：
- [Geometry builder](https://github.com/einekuhmachtmuh/silk/commit/ab12970b702e10d719d7dab8fdd35e32f12cfeb7)
- [Final geometry header rebuild](https://github.com/einekuhmachtmuh/silk/commit/ab826234ad51334ca67c70d0fb559586552e304e)
- [Conservative bounds rounding](https://github.com/einekuhmachtmuh/silk/commit/9d68ca42cfcbc4d0193bef750a387be85c86ebf6)
- [Mesh regression fixtures](https://github.com/einekuhmachtmuh/silk/commit/a8e743b2252507b4529dcb80f59551a3cb521ff3)

最終 header 是在回讀檢查發現中間修補仍有 guard／重複宣告問題後，從開工前原始檔重建；目前 branch 版本已通過文字結構回讀檢查。中間修補 commits 留在 branch history，但不是目前檔案狀態。

## 5. 尚未完成與下一步

目前只完成 Stage 2 的一個部分：單側 leg skin chart builder。仍未完成：
- 完整 body／雙腿 orchestrator 與 hosiery `tightsGeometry`、restWale／stretch 等 stocking attributes；
- rise canonical stitch graph、pelvic saddle、briefs；
- skirt hull/rest geometry、colliders、scene builder；
- renderer integration、materials、interaction、simulation。

下一步應先在可用 host／MSYS2 UCRT64 環境執行最新 branch 的 `make clean test`、GCC／Clang 與 ASan／UBSan，再跑 debug/release/clean build 並核對 PE imports。修正所有 compiler／fixture 偏差後，才接續 hosiery chart，再依 Plan／Detail 的資料依賴完成 rise graph、pelvic saddle、briefs、skirt、colliders 與 scene completeness gate。

因此，本次成果是**已寫入但未實測的單側 skin mesh implementation slice**，不是 Stage 2 完成，也不是完整 body、hosiery、scene 或 renderer 完成。
