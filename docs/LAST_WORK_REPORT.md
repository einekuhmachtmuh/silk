# LAST WORK REPORT — 2026-12-18

## 工作範圍

Branch：`native-d3d11-dev`。本輪把既有 CPU `SilkSceneGeometry` 接到一條暫用的 D3D11 static geometry diagnostic draw path，建立 11 組 immutable vertex/index buffers、build-time VS／PS CSO 與 opaque depth-tested indexed draw，並同步修正 build、package、shader loading、resource cleanup 與狀態文件。

本輪不是 faithful renderer 完成：沒有移植 HTML skin／hosiery／skirt material shader、texture assets、透明絲襪排序、intact-yarn shadow、camera／picking、dynamic stocking patch 或 skirt render flush。Stage 3A 仍未通過。

## 開工基線與規範

- 開工 HEAD：`d654f057baed5a35478dd2db0fc0786d7e1980f7`，branch：`native-d3d11-dev`。
- 依 `docs/WORK_PROMPT.txt` 規定順序讀取 WORK_PROMPT、`docs/LAST_WORK_REPORT.md`、`docs/WORK_STATUS.md`、`tests/debug.log`、`tests/compile.log`；再讀取 Plan／Detail／SILK_REF／命名規範／LaTeX 規範及相關 source。
- 完整讀取 `docs/D3D_11_1_OPT_GUIDE`。本輪只加入最小的 SM5.0 diagnostic VS／PS，未進行 shader optimization、compute、效能候選或 optimization claim；指南已有 cbuffer packing／ABI 原則，未因本輪改變其內容。
- 沒有從 `native-d3d11-foundation` 複製 C/HLSL；本切片可由 dev branch `silk.html`、CPU scene owners 與目前分層規格直接確定。

## 開工人工紀錄與最新實機截圖

- `tests/compile.log` 記錄 **2,644,053 assertions PASS**；`make clean test`、Debug／Release app build、package、PE import audit（無 MSYS2／MinGW runtime DLL imports）與 clean 均成功。這些是 renderer 修改之前的人工紀錄，不涵蓋本輪新增的 `renderer.c`、`renderer.h`、`solid.hlsl`、Makefile shader rules 或 FXC discovery。
- 該次 Debug application 使用 `-O0`，Debug test 使用 `-O2`；Release application／test 使用 `-O3`。
- `tests/debug.log` 記錄 D3D11 Feature Level 11_1、205 frames 與正常 renderer/window shutdown；`renderer.clear_present` 平均 16.0570 ms 是舊版 clear／Present 的 local CPU scope，不是 GPU time、完整 frame time 或 FPS。
- 已檢視最新指定的 [Debug screenshot](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/test_scene_debug2.png) 與 [Release screenshot](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/test_scene_release2.png)：兩者均為黑色 clear-only window，沒有幾何。它們拍攝於本輪 diagnostic draw path 實作前，只能作為舊版 renderer 的 baseline，不能代表新程式的輸出。
- 本輪未覆寫 `tests/compile.log`／`tests/debug.log`，也未產生／偽造新截圖。

## 實作內容

### 1. Scene owner 接入與生命週期

- `src/app.h` 的 `SilkApp` 新增 `SilkSceneGeometry scene` owner。
- `src/main.c` 在建立 HWND 前呼叫 `silk_scene_build_geometry`；失敗即記錄 error 並走統一 shutdown。建立 renderer 時將 scene pointer 傳入。
- Shutdown 次序為 renderer destroy → CPU scene destroy → HWND destroy，讓 renderer-owned GPU buffers 不會超過 source CPU scene owner 的生命週期。
- Frame CPU scope 改名為 `renderer.static_geometry`，以反映現在會執行 static draw，不再沿用 `renderer.clear_present`。

### 2. D3D11 static diagnostic draw path

- `src/renderer.h/.c` 暫時增加 11 個 renderer-owned mesh resource slots，來源依序是 torso yoke、abdomen、左右 leg skin、pelvic saddle、briefs、左右 stocking rest mesh、skirt outer render mesh、waistband、hem-facing。
- 每頂點只 upload position／normal float3；index 使用 uint32。Vertex／index buffers 使用 `D3D11_USAGE_IMMUTABLE`。CPU scene 中的 UV、`height_above_band`、rest wale、stretch、四點 simulation mapping 等資料尚未上傳。
- 建立 D24_UNORM_S8_UINT depth texture／DSV、dynamic 80-byte diagnostic constant buffer、input layout、VS／PS、cull-none rasterizer、explicit opaque/no-blend state 與 LESS_EQUAL／depth-write-enabled depth-stencil state。
- 以 11 次 indexed draw 畫出 rest meshes。暫時 camera 是固定 orthographic approximation（view height=3.96、distance=7、pitch=0.01、focusY=2.36）；材質只用不同 tint 與單一 Lambert directional light。
- Resize 前 ClearState/unbind，釋放 RTV／DSV／depth texture，再 ResizeBuffers 並重建 views。Partial initialization failure 由 destroy path 回收已建立的 COM objects；正常 shutdown 先 ClearState，再逆序釋放 GPU owners。
- **不是正式 render pass：** stockings 目前被視為 opaque diagnostic geometry；沒有 HTML alpha blend、far/near predicate、backface/frontface two-pass、完整 tights shader、skin texture、wool tile、yarn shadow 或動態 geometry upload。不能由此宣稱視覺等價。

### 3. HLSL build／runtime loading

- 新增 `shaders/solid.hlsl`，entrypoints 為 `solid_vs_main`、`solid_ps_main`。
- Makefile 使用 FXC 以 `vs_5_0`／`ps_5_0` 編譯，輸出 `build/shader/solid_vs.cso`、`solid_ps.cso`；package 複製到執行檔旁 `dist/shader/`。
- `scripts/build.sh debug|release` 搜尋 `fxc.exe`／`fxc`，亦允許透過 `FXC` 指定 executable path。FXC command path 在 Makefile recipe 中加引號以支援含空格路徑。
- Runtime 解析 `shader/solid_vs.cso` 與 `solid_ps.cso` 的 absolute path，再以 CreateFile／GetFileSizeEx／ReadFile 載入；不讀取 HLSL source，也不在 runtime 呼叫 D3DCompile。
- C 端以 `_Static_assert`／`offsetof` 檢查 diagnostic vertex stride、NORMAL offset、SilkVec3 size、80-byte constants layout 與 `tint` offset=64。這還不是 Detail §7.5.1 要求的 shader reflection／manifest ABI gate。

## 主要修正與影響檢查

本輪連續提交 source commits：
- `b963d43af646d960f802ec93afd4a40d45ac6d6d`：建立 scene-to-static-diagnostic renderer 與 build-time shader path。
- `c4592c6129d711a576c4c62788eb4ec1038d4e26`：修正成功 frame timer label、還原 PE import audit 原始 `libstdc++` regex、增加 C/HLSL layout assertions、改善 CSO file size/read failure reporting、處理 zero normal，並明確設定 stencil descriptor。
- `24216eca94a23e59cb6a5605aa80d1fd6aff588a`：將 CSO path 解析成 absolute path、建立／綁定 explicit no-blend state、resize／cleanup 納入完整資源。
- `447e854a6251724961f0c07b75b2a65273994e5c`：補入 `<math.h>` 並使用 `cosf`／`sinf`，使 fixed diagnostic camera 的 math calls 有明確 declarations。
- `874180c093472617bbe369ab10e6a3c1bc86e9b1`：修正 PE audit 的 `libstdc++` regex escape、逐一初始化 8 個 opaque blend target descriptors，並補上 cbuffer `tint` offset=64 bytes 的 compile-time assertion。

Impact review 檢查唯一 `silk_renderer_initialize` caller、app scene owner、scene build failure path、renderer partial-init rollback、11 組 GPU buffer ownership、constant-buffer／vertex layout、CSO runtime folder／package staging、resize target lifetime、renderer-before-scene cleanup，以及 Makefile PE import audit regex（最終 pattern 已逐字核對為 `libstdc\\+\\+` 的 source representation，即實際 grep pattern `libstdc\+\+`）。未修改 CPU geometry／skirt algorithms、scene builders、test fixtures、HTML source 或 texture assets。

## 文件同步

- `docs/IMPLEMENT_DETAIL.md` 新增 §7.5.2，記錄 diagnostic pass 的 source、buffer ABI、state、camera、resource lifetime 與未完成正式 Stage 3A 範圍；明確指出尚缺 D3DReflect／manifest ABI gate。
- `docs/IMPLEMENT_PLAN.md` 更新 Stage 2 人工 baseline 與 Stage 3A／Stage 4 狀態；Stage 3A 明確為 diagnostic-only、未驗收。
- `docs/SILK_REF.md` §12.2 新增 app／renderer／HLSL quick index，並將舊 logs／debug2 screenshots 標示為本次 renderer 改動前歷史紀錄。
- `docs/WORK_STATUS.md` 追加本輪恢復資訊，未刪除既有工作歷史。
- `docs/D3D_11_1_OPT_GUIDE` 已完整回讀；因本輪沒有 optimization 或新 compute technique，未修改其既有快速索引內容。

## 驗證結果與限制

- 執行環境檢查結果：Linux；存在 `/usr/bin/gcc` 與 clang，但沒有 `x86_64-w64-mingw32-gcc`、`fxc.exe`／`fxc`／`dxc`，也沒有 Windows D3D11 runtime／hardware device。
- 因而本輪**未執行** `make clean test`、`scripts/build.sh debug`、`scripts/build.sh release`、package、PE import audit、HLSL compile、D3D11 runtime 或新 screenshot。以上三個 source commits 已寫入 branch，但沒有聲稱通過編譯或實機驗收。
- 既有 2,644,053 assertions 與 Debug／Release build log 只覆蓋 renderer 改動之前的 source baseline；test target 本身也不編譯 `renderer.c`。不能將它們作為新 renderer 的通過證據。
- 沒有修改人工 test logs 或 screenshot files。

## 下一步

在目標 MSYS2 UCRT64 + Windows SDK FXC 環境先執行 `scripts/build.sh debug`、`scripts/build.sh release` 與 `scripts/build.sh clean`，確認 11 組 mesh upload、shader creation、PE import audit、resize 與 shutdown；實際啟動後依 IMPLEMENT_DETAIL §10.1 保存新的 Debug／Release screenshots。完成這一 diagnostic gate 後，才繼續 HTML faithful material／texture、透明絲襪排序、intact-yarn shadow、camera／picking 與 dynamic runtime integration。