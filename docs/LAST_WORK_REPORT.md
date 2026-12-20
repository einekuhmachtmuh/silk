# Native D3D11 — Last Work Report

更新日期：2026-12-20  
工作分支：`native-d3d11-dev`

## 1. 本輪工作結論

本輪依 `docs/WORK_PROMPT.txt`、`docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md` 執行，並以 `docs/SILK_REF.md` 定位 `silk.html` 的實際 shader／geometry。新增一個正式材質切片：將 HTML `modalBriefs` 從 solid diagnostic 改為專用的 opaque knitted-fabric shader/pass。

**目前只能標示為 source integration + static source checks。**本輪沒有在目標 Windows／UCRT64／D3D11.1 環境編譯或執行新 source，因此不能宣稱本輪 Debug／Release、HLSL compile、package、runtime 或視覺驗收 PASS。

使用者所述「最新 Debug／Release 的所有畫面功能正常」仍是本輪 source 修改前的實機基線；本輪新加入的 briefs pass 需要重新驗收。

## 2. 既有 build／runtime baseline（不涵蓋本輪 briefs source）

既有 `tests/compile.log`／`tests/debug.log` 對應本輪 source 修改前的 repository HEAD：

`e6eabdfadcc14c162d06b14f78c075dee8b60d0d`

該 snapshot 的既有證據：

- Debug／Release build 均有完整輸出；math/profile/geometry/skirt tests 各通過 3,258,546 assertions。
- Jobs regression pass；wool_test 記錄 deterministic 512×512 RGBA8 tile、26,165 raised-fibre pixels、G channel range [72,229]。
- 六個 skirt SM5.0 entrypoints（skirt VS、pile VS、skirt／hem／waistband／pile PS）在 Debug／Release 均由既有 shader checker 產生 CSO。
- Package／PE import audit pass；正式 application 沒有 MSYS2／MinGW runtime DLL imports，也沒有 D3DCompiler runtime dependency。
- `debug.log` 記錄 D3D11 Feature Level 11_1、1,615 frames、13 CPU metrics、2 GPU metrics、4 dropped query samples、0 GPU query errors。GPU `renderer.scene_draw_gpu` n=1,611、avg=31.6669 ms；`renderer.yarn_shadow_gpu` n=1,057、avg=0.7783 ms。Scene draw scope 不含 yarn-shadow／Present；兩項都不是完整 frame time 或 FPS。

這些 logs 均未被修改。它們不包含本輪 `briefs_vs.cso`／`briefs_ps.cso`、176-byte briefs constant buffer 或新 draw pass，不得延伸成新 source 的驗收證據。

## 3. 本輪 source 修改

### 3.1 新增 briefs material shader

新增 `shaders/briefs.hlsl`：

- `briefs_vs_main`（`vs_5_0`）與 `briefs_ps_main`（`ps_5_0`）。
- 移植 HTML `modalBriefs` 的周向 yarn chart、wale/course、marl noise、pixel-footprint filtering、binding／stitch、lilac dye、key／fill／silk response、enclosure、seat cavity 與裙擺 edge hem light。
- `fwidth` 僅出現在 pixel shader。
- 使用現有 192×1 edge-shadow SRV／sampler，不建立重複的 edge map owner。

### 3.2 C／HLSL ABI 與座標

- 新增專用 `SilkRendererBriefsConstants`，176 bytes：MVP、body rotation、world-space view／key／fill directions。
- C 的 `offsetof`／`sizeof` assertions 對齊 HLSL `row_major` constant buffer；原有 skirt `SilkRendererSkirtConstants` 仍維持 112 bytes，沒有擴張其 ABI。
- HTML vertex shader 的 normal 經 `mat3(modelMatrix)` 轉到 world-space。Native VS 使用 body rotation 將 local normal 轉到 world-space，保留 local position／UV；PS 的 view direction 使用 `-camera.forward`，key／fill 使用 HTML 的固定 world-space vectors。這同時保持 tangent frame、lighting 與 source local chart 的座標語意。
- 新增 dedicated dynamic constant buffer，由 renderer 建立、WRITE_DISCARD map、綁定及釋放。

### 3.3 Renderer／build integration

- Mesh slot 5（`scene->briefs`）新增 immutable UV stream，並從 solid diagnostic loop 排除。
- 專用 opaque／no-cull／depth-write pass 排在 pelvic saddle diagnostic 之後、skirt material 之前。
- 新增 briefs VS／PS／input layout／constant-buffer owners；draw 後解除 t0 SRV binding；partial initialization failure 與 normal shutdown 均使用既有 renderer cleanup。
- Makefile 加入兩個 briefs SM5.0 CSO outputs／D3DCompile checker rules；package 依既有 shader staging 規則收錄 CSO。Runtime 仍只讀 executable-adjacent CSO。

### 3.4 遞迴影響檢查

Source-level checks 已確認：

- HLSL input/output semantics 與 slot 0 POSITION／NORMAL、slot 1 UV stream 相符。
- 176-byte briefs cbuffer offsets／size 與 HLSL packing 一致；skirt 112-byte layout 保持不變。
- World-space normal／camera view／key／fill direction 對應 HTML；local position／UV 保留原始 chart semantics。
- Pipeline create／frame guard／map／bind／SRV unbind／COM release、mesh slot exclusion、draw order 與 Makefile CSO／package outputs 均已核對。
- 未改 `silk.html`、geometry／picker／drag、camera、simulation、skin／hosiery shader、yarn-shadow caster／receiver、CPU jobs、GPU profiler 或白色 diagnostic background；沒有整段複製 foundation branch renderer。

上述只屬 source/static checks，不是 target compiler／GPU runtime 結果。

## 4. 文件同步

已更新：

- `docs/IMPLEMENT_PLAN.md)：Stage 3A material status 與 §33。
- `docs/IMPLEMENT_DETAIL.md)：把 §7.5.2 標成歷史 diagnostic baseline；更新 §7.10.6、加入 §7.10.7、修正 §11 的 logs／驗收邊界。
- `docs/SILK_REF.md)：加入 §14.6.4 modalBriefs shader contract 與 native source quick index。
- `docs/WORK_STATUS.md)：新增 §34，更新目前實機回報及既有 logs 的 baseline。
- 本檔完整替換為本輪報告。

`docs/D3D_11_1_OPT_GUIDE` 已先行閱讀；其既有規範已涵蓋 pixel shader-only `fwidth`、cbuffer packing、resource hazard 等必要限制，因此本輪沒有重複新增相同條目。

## 5. 未完成與下一個驗收閘門

本輪工作環境無法解析 github.com 以 clone／checkout repository，亦未提供可用的 Windows UCRT64／D3D11.1 target environment。尚未執行：

1. `scripts/build.sh debug` 與 `scripts/build.sh release`。
2. `make test)（math／jobs／wool regression）。
3. `briefs_vs_main`／`briefs_ps_main` 的實際 SM5.0 D3DCompile。
4. Package／PE import audit。
5. D3D11.1 runtime、Debug layer、實機 screenshot／visual comparison。

目標機下一步應在最新 branch 執行 Debug／Release build、make test、確認兩個 briefs CSOs 及 package／PE audit；再檢查 default front view 的 knit／stitch／seat cavity／hem light，並旋轉 body／camera 檢查 world-space normal／lighting。若需畫面證據，依 Detail §10.1 儲存原始 PNG：`tests/test_briefs_front_01.png`。

Yoke／abdomen／pelvic saddle 的正式 torso skin/material path 仍未完成；目前 leg skin shader 並不代表 torso skin 已移植。Stage 3A、correctness freeze、optimization acceptance、Stage 4 integration 與 release acceptance 均不得因 source integration 而標示完成。
