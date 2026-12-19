# Last Work Report — 2026-12-20

## 1. Repository／revision
- Repository：`einekuhmachtmuh/silk`
- Branch：`native-d3d11-dev`
- 本輪起始 HEAD：`5d93615ef743b58195f46d01959715be555d2977`
- 本輪 source commit：`e726d0064ebbb0a79c57b97531f4eae24025b5e8`

本輪已閱讀 `docs/WORK_PROMPT.txt`、`docs/LAST_WORK_REPORT.md`、`docs/WORK_STATUS.md`、`tests/debug.log`、`tests/compile.log`，並核對 `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、`docs/D3D_11_1_OPT_GUIDE` 及 `silk.html` 原始 shader／texture／leg／yarn-shadow 區段。

## 2. 工作基線與 foundation 過濾
本輪起點已有 CPU-authoritative stocking／skirt geometry、picker、drag／release settling、fixed-step solver、dynamic mesh upload，以及 body reflex／bilateral leg pose source integration。Renderer 原先仍以 `solid.hlsl` 做 opaque diagnostic pass；沒有正式 HOSIERY material／transparent pass。

`native-d3d11-foundation` 的 stocking shader／renderer 使用 GPU `StructuredBuffer`、`SV_VertexID` 與 compute-owned particle data，與本 branch CPU-owned `SilkStockingMesh`、picker 及 solver ownership 不同。本輪沒有整段移植 foundation renderer；僅依本 branch 文件與 `silk.html` 對照可相容的 material 公式、vertex attributes、transparent two-sided pass 與 edge-map 行為。

## 3. 本輪實際修改

### 3.1 HOSIERY shader 與 renderer pass
- 新增 `shaders/hosiery.hlsl`，包含 `hosiery_vs_main`／`hosiery_ps_main`。固定黑色 dye RGB=(0.092, 0.091, 0.098)、120D legacy empirical base=0.966；保留 view-angle coverage、stretch fiber retention、knit／loop／slub／wale、pixel-stage `fwidth` filtering、rest-wale tangent、rise chart、softbox／silk／rim elongated reflection、hemLight 與 seatContact。
- 固定設定下 patterned／ivory 為關閉路徑；沒有移植 integrity mask、tear、hole、fray 或 damage UI。0.966 是原始 HTML 的 legacy visual heuristic，不是實測物理 opacity／porosity。
- `src/renderer.h`／`src/renderer.c` 增加獨立 36-byte hosiery attribute vertex stream（UV、rest-wale、rest-position、stretch），與原有 24-byte position／normal stream分開；每次 stocking mesh upload 同步兩條 stream。新增 C／HLSL stride、offset 與 128-byte constant-buffer layout static assertions。
- 新增 HOSIERY VS／PS、input layout、constant buffer、alpha blend state、LESS_EQUAL／depth-write disabled state，以及 Cull Front 後 Cull Back 的 per-leg two-sided passes。兩腿依原始 HTML yaw predicate 遠腿先、近腿後；其他 meshes 仍先走 white-background opaque diagnostic pass。
- 原始 HTML 的 192×1 `edgeTexture` 已改由目前 skirt render mesh hem boundary 的 576 segments 建立 RGBA texture／SRV／sampler，並在 skirt dirty render flush 後更新；HOSIERY PS 以此處理 hem-light／air response。此 texture 不是 yarn-shadow depth map。
- HOSIERY constants 的 `phase[0]` 目前固定為 0；HTML `silkPhase` 的 display-time animation 尚未接線。

### 3.2 獨立 texture assets
從 `silk.html` 原始 Data URI 原樣抽出三張 skin maps，未重採樣或重壓縮，副檔名與 MIME 相符：

| Asset | 尺寸 | Git blob SHA |
|---|---:|---|
| `textures/skin_photo.png` | 256×512 | `4818a8d54c882f4fef362b2e88d694533bceef9b` |
| `textures/skin_grain.png` | 192×192 | `7c15180926162d95bbdd8f901223abba86613263` |
| `textures/skin_dermis.jpg` | 768×768 | `c3954b17635291b5f5066091d72c7212ef326ae1` |

這三張是 skin material maps，不是 hosiery knit tile。固定黑色 hosiery path 的 patterned 設定為 0，原始 knit／wale detail 由 shader 程序式產生；沒有虛構額外 fabric texture。Makefile 已安排複製上述 maps 至 executable-adjacent `build/textures/` 及 `dist/textures/`。WIC loading 與 skin shader consumer 尚未實作，故目前只完成獨立檔案及 package staging。

### 3.3 Build／文件
- Makefile 加入 HOSIERY VS／PS SM5.0 CSO build rules，並將 texture assets stage 至 build／dist；正式 app 的 link libraries 未新增 D3DCompiler。
- 更新 `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、`docs/WORK_STATUS.md)、`docs/D3D_11_1_OPT_GUIDE`。
- Stage 3A 明確維持 incomplete；沒有把 source addition 誤報為 compiler、runtime 或 visual acceptance PASS。

## 4. Recursive impact review
- CPU geometry、stocking solver、skirt solver、picker、collision、drag／release state 與 fixed-step ownership 沒有改成 GPU authoritative；新增 hosiery VB 僅是 renderer mirror。
- 原有 position／normal stream layout 保持 24 bytes；hosiery attributes 使用 slot 1，避免改變其他 scene mesh 的 input layout。
- 每次 stocking dynamic upload 同步 UV／rest-wale／rest-position／stretch；edge texture 只在 skirt render mesh flush 後更新。
- Renderer partial initialization 仍走同一 destroy path；新增第二 vertex buffer、shader、input layout、constant buffer、rasterizer／blend／depth state、edge texture／SRV／sampler 均加入 cleanup。
- 每 frame hosiery draw 完成後 unbind edge SRV，避免後續 skirt dirty update 對同一 resource 執行 `UpdateSubresource` 時留下 binding hazard。
- WndProc、camera input／zoom／pan、pointer capture、solver ordering、scene geometry ownership、body pose owner、white clear color 與 no-tear scope 未改動。
- Source review 核對 skirt hem boundary 的首列與原始 edge profile 使用位置；192 bins 對應 576 skirt segments。未把它誤稱為完整 yarn shadow。

## 5. Validation／limitations

### 既有人工測試紀錄（僅屬本輪起始 source）
依本分支當時的 `tests/compile.log`：
- `scripts/build.sh debug` 與 `scripts/build.sh release` 均有成功紀錄。
- 兩次 math／profile／geometry／skirt test 各報告 3,181,721 assertions passed。
- 當時 `shader_checker` 只編譯 `solid.hlsl` 的 VS／PS；PE audit 顯示 checker 有 D3DCompiler import，正式 app 沒有 D3DCompiler runtime dependency，未檢出 MSYS2／MinGW runtime DLL imports，且 checker 未打包。

依 `tests/debug.log`，當時 D3D device 為 Feature Level 11_1；該 session 有 1,209 frames，renderer metric 是 `renderer.diagnostic_pass`。這些紀錄證明當時 diagnostic renderer 與既有互動路徑的測試範圍，不涵蓋本輪新增的 HOSIERY HLSL、vertex stream、alpha state、edge texture 或 Makefile rules。

### 本輪未執行的項目
目前執行環境是 Linux，只有 host GCC／Clang／Make，沒有 MSYS2 UCRT64／MinGW-w64 cross-compiler、Windows SDK／D3D11 headers、FXC／DXC 或 Wine。因此本輪沒有執行：
- Debug／Release target build、`make test`；
- `tests/shader_checker.exe` 對 HOSIERY VS／PS 的 D3DCompile；
- package／PE import audit；
- D3D11.1 runtime、透明排序／雙面 rasterization／texture upload、camera yaw、drag／release 的硬體測試。

本輪只完成 source-level review 與 Git source／asset／documentation updates；不得把上述既有 log 標示成新 source 的測試結果。沒有要求或製作實機截圖，本報告不作 hosiery 視覺效果已驗收的聲稱。

## 6. 仍未完成的 HOSIERY appearance dependencies
1. **Intact-yarn shadow**：每腿 1024×1024 color／depth targets、固定 softbox caster pass、skin shader 的 yarn depth／coverage 加權 3×3 PCF consumer。
2. **Skin material**：WIC loader 及 photo／grain／dermis sampling，正式 leg-skin shader 對 yarn shadow 的接收；這是上述獨立 skin maps 產生可見效果的必要消費端。
3. **Remaining render fidelity**：backbuffer sRGB output format／conversion contract、HTML `silkPhase` dynamic phase、inspection-light state 與實際 120D appearance calibration。
4. **Acceptance**：目標 UCRT64 Debug／Release build、math regression、HLSL checker、PE import audit、D3D11.1 runtime；之後做透明重疊、雙面、shadow 與 hosiery visual acceptance。

下一輪應優先完成 yarn-shadow targets／caster 與 skin PCF consumer，而不是先進入 skirt wool 或其他非 hosiery materials。Stage 3A 仍未完成。
