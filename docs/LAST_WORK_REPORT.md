# Last Work Report — 2026-12-20

## 1. 工作範圍與依據

本輪依 native-d3d11-dev 的 docs/WORK_PROMPT.txt 執行；讀取 docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、docs/SILK_REF.md、docs/LAST_WORK_REPORT.md、docs/WORK_STATUS.md，以及 tests/compile.log／tests/debug.log。實作前另讀取完整 docs/D3D_11_1_OPT_GUIDE、docs/NAMING_CONVENTIONS.md、docs/GITHUB_MARKDOWN_LATEX_RULES.txt，並以目前分支 silk.html 的 createTextiles.brushedWool()、default skirt shader／geometry 區段核對來源。

native-d3d11-foundation 僅用來辨識 wool generator／skirt shader 的 D3D11 結構；所有實作均按本分支 CPU-owned meshes、body-local coordinates、renderer COM ownership 與 WORK_PROMPT 固定限制重新接線，沒有整段複製 reference renderer。

## 2. 修改內容

- 新增 src/wool.h／src/wool.c：建立 deterministic 512×512 RGBA8 wool tile，LCG seed 13259、17,500 fibre strokes（末段 1,250 raised fibres）、periodic edge handling 與 stroke coverage blending。Quadratic curves 以 16 段線性近似；尚未證明和 Canvas rasterizer 逐像素相同。
- 新增 shaders/skirt.hlsl：六個 SM5.0 entrypoints：skirt_vs_main、skirt_pile_vs_main、skirt_ps_main、skirt_hem_ps_main、skirt_waistband_ps_main、skirt_pile_ps_main。實作 flannel／ribbon／selvage／groove／hem／waistband／pile shading；pile geometry normal offset 0.0048 model units。
- 修改 src/renderer.h／src/renderer.c：加入 112-byte SilkRendererSkirtConstants 與 ABI assertions、skirt input layout、wool texture／SRV／sampler、pile blend／depth states、shader loading 及 draws。Outer／hem／waistband 使用 opaque depth-writing passes；outer pile 使用 alpha blend、LESS_EQUAL、depth-write disabled overlay。
- Skirt outer／hem／waistband 使用 slot-1 immutable UV streams，來源分別為 current outer mesh、hem-facing mesh、rest waistband mesh。將原 skin 專用 UV buffer 名稱泛化為 uv_vertex_buffer；skin／hosiery 各自 attributes 不合併。
- 修改 Makefile：src/wool.c 加入 app source；新增 tests/wool_test.c build target；加入六個 skirt CSO outputs；make test 會執行 wool deterministic/channel regression。
- 修改 docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、docs/SILK_REF.md、docs/WORK_STATUS.md；本檔完全覆寫為本輪報告。

## 3. 遞迴影響檢查

- Skirt slots 8／9／10 從 solid diagnostic draw loop 排除，改由專用 skirt passes 繪製；body／briefs diagnostic、skin pipeline、HOSIERY transparent passes 保留。
- Skirt MVP 使用既有 body-composed camera matrix；view／key／fill direction 轉成 body-local。未改 camera／input、CPU skirt simulation／fixed-step／flush、picker ownership、stocking solver、skin／hosiery HLSL、yarn-shadow cache、GPU profiler schedule 或 worker pool。
- 白色 diagnostic background 保留；沒有修改 silk.html。新 D3D11 operations 留在 renderer owner thread，CPU workers 不操作 immediate context。
- wool texture、SRV、sampler、shaders、input layout、constant buffer、pile blend/depth states 均在 silk_renderer_destroy 對應釋放；draw 完成解除 wool SRV 綁定；partial initialization failure 使用既有 renderer cleanup。
- tests/wool_test.c 的一次變數 rename 不完整已在回讀時發現並重寫；source 尚未實際編譯或執行，因此 regression 僅有 source，沒有 PASS 結果。

## 4. 目前可確認的測試基線

目前 repository 的 tests/compile.log 記錄 UCRT64 Debug／Release build 成功、math/profile/geometry/skirt tests 各 3,258,546 assertions、jobs test pass、Solid／Hosiery／Hosiery-shadow／Skin SM5.0 shader compilation、package 與 PE import audit。

目前 tests/debug.log 記錄 D3D11 Feature Level 11_1、384 frames、GPU metrics 2 labels、gpu_dropped=3、gpu_query_errors=0；renderer.scene_draw_gpu n=381 average=18.1370 ms；renderer.yarn_shadow_gpu n=230 average=0.8074 ms。這些 scope 不是完整 frame time 或 FPS。

使用者提供的最新人工狀態是 Debug／Release 畫面功能正常。該結果以及上述 logs 均是本輪新增 skirt source 之前的基線，不能充當新 skirt pipeline 的 build／shader／runtime／visual acceptance。

## 5. 未執行項目與原因

此工作環境沒有 MSYS2 UCRT64／MinGW-w64 Windows toolchain、Windows SDK／D3D11 runtime 或可用 HLSL compiler；查詢到的 GitHub Actions runs 亦沒有提供本輪測試結果。因此本輪沒有執行：
- scripts/build.sh debug／release；
- make test（包括新增 wool_test）；
- 六個 skirt.hlsl SM5.0 entrypoints 的 D3DCompile；
- package／PE import audit；
- D3D11.1 hardware runtime、debug layer 或新畫面截圖。

tests/compile.log 與 tests/debug.log 保持原樣，沒有偽造或補寫測試結果。Stage 3A／Stage 4 仍不得標示 complete。

## 6. 下一驗收閘門

在目標 Windows UCRT64 機執行 Debug／Release build、make test、六個 skirt shader entries、package／PE audit；修正實際 compiler／shader diagnostics 後，再以 D3D11.1 實機檢查 wool tile orientation／mip、flannel appearance、raised pile silhouette／z-fighting、hem／waistband continuity、裙身動態，以及 hosiery／skin／shadow／camera non-regression。新 source 未通過這些檢查前，不宣稱 visual equivalence 或效能改善。

## 7. 主要修改檔案

- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/wool.h
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/wool.c
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/shaders/skirt.hlsl
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/renderer.h
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/renderer.c
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/wool_test.c
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/Makefile

規格／狀態索引：
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_PLAN.md
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_DETAIL.md
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md
- https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_STATUS.md
