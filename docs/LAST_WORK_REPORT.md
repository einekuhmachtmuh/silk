# LAST WORK REPORT — 2026-12-18

## 工作範圍

依 `native-d3d11-dev` 的 WORK_PROMPT、IMPLEMENT_PLAN、IMPLEMENT_DETAIL 與 SILK_REF，檢查最新人工 build/runtime logs 及 Debug／Release 實機圖片；針對診斷畫面過暗，將 `shaders/solid.hlsl` 的 pixel lighting 改為多項 diagnostic lighting，並同步修正階段狀態、逐函式限制與 source index。沒有將 diagnostic shading 描述為 HTML 正式材質。

## 開工基線

- Branch：`native-d3d11-dev`；開工 HEAD：`8f35fea606b698b296a19ea49eb3cc6b1a187832`。
- 按 WORK_PROMPT 規定依序讀取 `docs/WORK_PROMPT.txt`、`docs/LAST_WORK_REPORT.md`、完整 `docs/WORK_STATUS.md`、`tests/debug.log`、`tests/compile.log`，再核對 Plan Stage 3A、Detail §§7.3–7.10、SILK_REF §12.2、D3D_11_1_OPT_GUIDE、Makefile、`scripts/build.sh`、`src/renderer.c/.h`、`shaders/solid.hlsl`。
- 最新人工 `tests/compile.log` 記錄 **2,644,053 assertions PASS**，以及 `make clean test`、Debug／Release build、build-time D3DCompile checker 產生 VS／PS CSO、package、PE import audit（無 MSYS2／MinGW runtime DLL imports）與 clean。Debug app 使用 `-O0`、Debug tests 使用 `-O2`，Release app／tests 使用 `-O3`。
- 最新人工 `tests/debug.log` 記錄 D3D11 Feature Level 11_1、1,877 frames、renderer／window 正常 shutdown；`renderer.static_geometry` mean 16.4131 ms 是包含 draw submission／Present 的局部 CPU scope，不是 GPU time、純 GPU frame time 或 FPS。
- 直接查看 `tests/test_scene_debug3.png`、`tests/test_scene_release3.png`。兩張都已顯示靜態場景 geometry，Debug／Release 外觀接近；裙子及尤其兩腿 hosiery 太暗，輪廓與表面細節難以辨認。它們是本次 lighting source edit 前的基線。

## 實作

### 1. Diagnostic pixel lighting

只修改 `shaders/solid.hlsl` 的 `solid_ps_main`。保留原 vertex shader、cbuffer、80-byte C/HLSL constant layout、tint offset、POSITION／NORMAL input semantics、COLOR0／SV_POSITION output semantics、entrypoint name 與 CSO output path。

新 pixel shader 在依 `SV_IsFrontFace` 翻轉背面 normal 後，組合：
- hemisphere ambient：`0.66 + 0.10 * saturate(0.5 + 0.5 * normal.y)`；
- key directional：方向 `(-0.73, 0.52, 0.87))，權重 0.26；
- fill directional：方向 `(0.58, 0.30, 0.76))，權重 0.16；
- grazing rim：`pow(saturate(1 - abs(dot(normal, view_direction))), 2)`，權重 0.10；
- low-strength half-vector highlight：`pow(saturate(dot(normal, half_direction)), 24)`，權重 0.04；
- total illumination 上限 1.32。

最低 ambient contribution 0.66，使原有 0.055 hosiery diagnostic tint 的最低輸出約為 0.0363（target conversion 前），高於原本約 0.0176 的 darkest diffuse output，改善其與近黑背景的分離。這些固定係數只為 opaque rest-mesh diagnostics；不是 `silk.html` 的正式光源／材質模型、物理校準 BRDF 或效能最佳化。

### 2. 遞迴影響檢查

已檢查 pixel shader 唯一 entrypoint consumer 及所有相依 ABI：
- `solid_vs_main`、input layout、vertex stride／normal offset 不變。
- C／HLSL constant buffer 不變：MVP 64 bytes、tint offset 64 bytes、總長 80 bytes；既有 `sizeof`／`offsetof`／`_Static_assert` 不需調整。
- `src/renderer.c` 的 11 組 immutable VB／IB、mesh tint、draw order、opaque/no-blend、LESS_EQUAL depth/write、DSV、resize release/recreate 與 reverse COM cleanup 不變。
- Makefile 已將同一 HLSL source 作為 VS／PS CSO prerequisite；`make test`、Debug／Release build 均會透過現有 `tests/shader_checker.c` 的 D3DCompile path 重編 entrypoints。沒有新增 C state、resource、link dependency 或 runtime shader compiler。
- 沒有改變 CPU geometry、simulation、scene ownership、draw topology、transparency、render target format 或 color-space conversion。

## 文件同步

- `docs/IMPLEMENT_DETAIL.md` §7.5.2：記錄新 diagnostic lighting 組成、係數、背面 normal 處理與可讀性目的；明確說明不是 HTML material／物理 BRDF。
- `docs/IMPLEMENT_PLAN.md` Stage 2／3A：更新最新 2,644,053 assertion、Debug／Release／CSO／package／PE audit、1,877-frame runtime 與 debug3／release3 screenshot 狀態；明確標示它們早於這次 shader change，Stage 3A 尚未完成。
- `docs/SILK_REF.md` §12.2：更新 renderer／HLSL quick index 及最新人工測試／圖片狀態。
- `docs/D3D_11_1_OPT_GUIDE`：增加 diagnostic-lighting scope note；沒有把視覺亮度變化當作 shader optimization 或 performance evidence。
- `docs/WORK_STATUS.md`：追加本次工作摘要，保留既有歷史。
- `docs/LAST_WORK_REPORT.md`：依 WORK_PROMPT 全檔覆寫為本報告。

沒有修改 WORK_PROMPT、`silk.html`、`src/renderer.c/.h`、Makefile、build script、CPU geometry／solver、tests source、人工 logs 或既有 screenshots。沒有使用 `native-d3d11-foundation` 原始碼；本次診斷光照只涉及本 branch 現有 simple shader，foundation 的材質／pass/resource layout 不是所需依據。

## 驗證限制

- 已完成 GitHub source/document read-back 與靜態影響檢查；工作前人工 logs 的 2,644,053 assertions、Debug／Release build、D3DCompile CSO generation、package／PE audit、FL 11_1 runtime 與 1,877-frame shutdown 均按 WORK_PROMPT 信任其紀錄範圍。
- 本輪 HLSL 修改晚於上述 compile/runtime logs 與 debug3／release3 screenshots。因此那些紀錄不能覆蓋新的 `solid_ps_main`；它們只證明修改前的 shader／renderer baseline。
- 本執行環境沒有 MSYS2 UCRT64、Windows D3DCompiler runtime 或 D3D11 device；本輪**沒有執行** `make test`、`scripts/build.sh debug/release`、D3DCompile、CSO generation、package、PE import audit、硬體 runtime 或新 screenshots。沒有宣稱新 HLSL 已成功編譯或改善後畫面已經實測。
- D3DReflect／shader manifest ABI audit 仍未實作；本次也沒有新增 shader resource binding 或 cbuffer 欄位，故沒有擴大該項工作。

## 下一步

在目標 MSYS2 UCRT64 執行 `scripts/build.sh debug` 與 `scripts/build.sh release`，確認新 VS／PS CSO 編譯、CPU regression、package 及 PE import audit；再以相同解析度、相機與場景條件保存 `tests/test_scene_debug4.png`、`tests/test_scene_release4.png`，檢查兩腿、裙褶、接縫與 silhouette 可讀性。完成後依 Stage 3A 順序移植 HTML-faithful skin／hosiery／skirt materials、textures、透明排序、每腿 facing passes 與 intact-yarn shadow。
