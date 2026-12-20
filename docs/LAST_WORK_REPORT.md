# Native D3D11 — Last Work Report

更新日期：2026-12-20  
工作分支：`native-d3d11-dev`

## 1. 本輪結論

依 `docs/WORK_PROMPT.txt`、`docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`，以 `docs/SILK_REF.md` 定位本 branch `silk.html` 的原始材質與幾何契約，已完成 torso yoke／abdomen／pelvic saddle skin 的 source integration。

**本輪狀態為 source integration + source-level recursive review；不是 Debug／Release build、HLSL compile、package、D3D11 runtime 或 visual acceptance PASS。** 使用者回報最新 Debug／Release 所有畫面功能正常，已保留為本次 source change 前的實機基線。

## 2. 既有 build／runtime baseline（不涵蓋本輪 torso source）

本輪回讀的人工 logs：

- `tests/compile.log` 記錄 Debug／Release build、math/profile/geometry/skirt tests 各通過 3,258,546 assertions、jobs／wool tests pass、package／PE audit pass；其中只有 16 個 SM5.0 entries，包含 briefs VS／PS，沒有本輪新增的 torso VS／pelvic PS／abdomen PS。
- `tests/debug.log` 記錄 D3D11 Feature Level 11_1、386 frames、13 CPU／2 GPU metrics、gpu_dropped=3、gpu_query_errors=0，renderer 與 CPU scene 正常 cleanup。GPU scene_draw n=383、average=20.7332 ms；yarn-shadow n=256、average=0.7822 ms。兩者均為局部 scope，不是完整 frame time／FPS。
- 使用者本輪口述 Debug／Release 所有畫面功能正常。這是 torso shader／pass 加入前的畫面基線。

上述 logs 沒有因本輪修改而變更，且都不能證明本輪新增三個 shader 已編譯或顯示正確。

## 3. 本輪 source changes

### 3.1 HLSL skin material

修改 `shaders/skin.hlsl`：

- 新增 `torso_skin_vs_main`（`vs_5_0`）、`pelvic_skin_ps_main` 與 `abdomen_skin_ps_main`（`ps_5_0`）。
- 抽出共用 `silk_skin_sample_surface`，按 HTML skin sampling 保留 dermis fine／broad coordinates、blood／pigment／follicle、albedo、grain、ridge slope、TBN 與 roughness；ridge 使用 HLSL integer texel-offset overload，對應 GLSL `textureOffset` 的 selected-mip 語意。
- Yoke／pelvic saddle 使用同一 pelvic skin material；yoke 上緣按 local y 與 UV.x 混合 waist sample。Abdomen 保留 navel hollow／inner fold、warmth／golden、navelY=4.187、heightAboveBand waistband concealment 與 hem-light under-cloth mix。
- 遞迴比對後，torso VS 已將 normal 先透過 body_rotation 轉到 world space，再由 PS 建立 tangent frame；local position／UV／height 仍保留 source-local 語意。既有 leg skin entrypoints 未改。

### 3.2 Vertex data、renderer 與 draw order

修改 `src/renderer.h`／`src/renderer.c`：

- 新增 `SilkRendererTorsoVertex` 12-byte stream（UV float2 + height float），以 C static assertions 固定 stride／offset。POSITION／NORMAL 仍沿用既有 slot 0；TEXCOORD0／TEXCOORD1 位於 slot 1。
- Yoke／pelvic saddle 的 height input 設 0；abdomen 從 `scene->torso.height_above_band` 逐 vertex upload，renderer 邊界強制 pointer 非 null 且 count exact-match，並檢查 UV／height finite。
- 新增 torso VS、pelvic／abdomen PS、input layout；沿用既有 224-byte `SilkRendererSkinConstants`，未更改 leg skin cbuffer ABI。
- Draw order：leg skin → yoke → pelvic saddle → briefs → skirt outer／hem-facing／waistband／outer pile → abdomen → HOSIERY。Slots 0／1／4 自 solid diagnostic loop 排除。
- Torso pass 綁定 dermis／grain／edge resources t0–t3，draw 後解除 SRV；不接入 per-leg yarn-shadow t4／t5。新 shader、input layout 與 torso vertex buffers 均納入 partial-init／normal-shutdown cleanup。
- 修正新增 pipeline log message 的 newline escape。

### 3.3 Build integration

修改 `Makefile`：

- 新增 `torso_skin_vs.cso`、`pelvic_skin_ps.cso`、`abdomen_skin_ps.cso` 三個輸出與既有 shader checker rules。
- 本輪後完整 shader output list 已逐項核對為 19 個（原有 16 個加本輪三個）；package 仍沿用既有 `SHADER_OUTPUTS` staging。正式 app 不增加 D3DCompiler runtime dependency。

## 4. 遞迴影響檢查

已回讀／核對：

- 原始 HTML yoke UV、pelvic saddle material reuse、abdomen UV／navel／heightAboveBand。
- C／HLSL input／output semantics、slot、12-byte stride／offset、224-byte cbuffer reuse、body world normal 與 local coordinate split。
- Mesh slot exclusion、draw order、SRV bind／unbind、buffer／shader／layout ownership、failure cleanup、Makefile CSO／package dependency。
- 未改 CPU geometry builders／scene owner、picker／drag、camera／body-pose solver、skirt solver、briefs／skirt ABI、leg skin／hosiery HLSL、yarn-shadow caster／receiver、CPU jobs、GPU profiler 或 white diagnostic clear；未整段複製 foundation branch renderer。

這些是 source-level checks，不可替代 C compiler、D3DCompile 或實機觀察。

## 5. 文件更新

已更新：

- `docs/IMPLEMENT_PLAN.md`：Stage 3A torso status、renderer pass order、新增 §34。
- `docs/IMPLEMENT_DETAIL.md`：更新 §7.5.2 historical diagnostic scope、新增 §7.10.8 torso shader／ABI／resource／acceptance contract、更新 §11 verification boundary。
- `docs/SILK_REF.md`：更新 §14.6.4 狀態、新增 §14.6.5 torso source mapping，並更新 native quick index。
- `docs/WORK_STATUS.md`：追加 §35。
- 本檔完整替換為本輪報告。

沒有修改 `tests/compile.log`、`tests/debug.log`。

## 6. Source commit audit

本輪 source commits：

- `shaders/skin.hlsl`：`b32d12c01858be6fd3604deea3718f5145b9c8a9`；world-space tangent-frame correction：`6cd3f081d9dadbd7e8cf911ca8279b0a4c7a6c4d`；GLSL integer texel-offset sampling correction：`161177364bdf58155f9c9d09a334323dddaaa5cd`。
- `src/renderer.h`：`28aec7eb1dcac8867bb21aa0f94aa881b1ea3ec1`。
- `src/renderer.c`：`f11df44306ed864befdcb25f15278d9ed1e5725e`、`ddab102cbef8e34cf55bbad51509a99625c4f6e7`、`72a2c7c94056f8875991b762bf775ba83b5bc802`、`f15b33e55f4e4f6d6accd917517649c8ba06b9d1`、abdomen HBA non-null／count guard：`1592279d1d93e6d33ccbc01762f1ad0eea33ad74`。
- `Makefile`：`f08e91eb0ec74dd4f8ee130f3b98f99d2f779312`。

Documentation commits：

- `IMPLEMENT_PLAN.md`：`d16e087ec9e84c86f30dfcdd04ebbb029d748389`、`73b2081dd311b5428e2a20a6791ada17e657b53d`、`bd8239a649e0d6ee27c3fa67b6bf43eeb9a88745`、`c8cc3d281038656a9f7b98b1a4374e4bd87d9afb`。
- `IMPLEMENT_DETAIL.md`：`7be9ed85d3cf620da6a9569b0a464fc4cea86790`、`8d0baff1d49f7b053583aa54434244e5cdf0818e`、`f281e432fb31c0211b88882f580099a313fc5f73`。
- `SILK_REF.md`：`b42afac9eee0491bba8d2059454eb3d5a46ca775`、`77ab69cd147a174fa6fc811b8cad8d12c46f6744`、`2fdce854d6ebc4b555f1207f84936b94113c58d5`、`152013027cac5dddb59ca4f530d30dc5cb6bd213`。
- `WORK_STATUS.md`：`a0472bce96dd8584dc1edf46426f218daf402871`、`b5e5b6186209908ac2d5b090a75cfa938952eafd`、`7515cb27847119b7c0e1cbba9c61770c9bd45c42`。
- `LAST_WORK_REPORT.md`：本輪報告的前版／修正 commits：`b39a0cb106da8dbb0a204e539fbb5a1e7105a4cd`、`3dfaae825b6a46c01aa366bce3acfabb31ba2719`；後續補記以本檔最新 commit 為準。

## 7. 尚未執行與下一個驗收閘門

本執行環境沒有 MSYS2 UCRT64／MinGW-w64、Windows SDK／D3D11 runtime、D3DCompile shader checker 或 GPU；只有通用 clang，且沒有本地 repository checkout。因此，本輪未執行：

1. `scripts/build.sh debug`／`scripts/build.sh release`。
2. `make test`。
3. 三個 torso shader entries 的 SM5.0 D3DCompile。
4. 19 個 outputs 的 package／PE import audit。
5. D3D11.1 Debug-layer／runtime／visual acceptance。

目標機下一步應對最新 branch 執行 Debug／Release build、`make test`、完整 19 個 shader outputs 與 package／PE audit；再檢查 yoke／pelvic saddle seam、abdomen navel detail、waistband concealment、body Z rotation 下 world-space tangent／lighting，以及 briefs／skirt／hosiery、camera／picker／drag non-regression。

**Stage 3A、correctness freeze、Stage 4 與 release acceptance 均未完成。** 未取得目標 build／runtime evidence 前，不得宣稱新 torso materials 已通過驗收或與 HTML 視覺等價。
