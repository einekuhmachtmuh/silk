# Native D3D11 工作報告（2026-12-22）

## 本輪範圍

依 native-d3d11-dev 的 WORK_PROMPT、IMPLEMENT_PLAN、IMPLEMENT_DETAIL 與 SILK_REF，檢查 release1／release2 實機圖，修正 hosiery 的近距週期 pattern 與 patch-shaped transparency。前一工作已完成的獨立 outer-skirt drag 與 anisotropic GGX normalization 保持不變；使用者回報相機、裙料拖拉與其他互動均正常，因此本輪不更動這些路徑。

## 實機圖分析

- release1（tests/test_tightsReflex_release1.png，blob 0c52b389b97fb023e9a288fb91c1e781e8f32c80）呈現規律高頻亮暗紋。舊 native shader 會把 knit／filament／slub／wale pattern 加入顏色，另有 189×82 rib pattern；其 pixel-footprint resolve 只在訊號 minified 時抑制，放大近看時 pattern 會重新顯現。這些頻率／振幅來自 legacy visual heuristic，沒有黑色 120D 樣本量測支持。
- release2（tests/test_tightsReflex_release2.png，blob 5ed230dd20b0e42805b909e34821281554197ced）中使用者標記兩側 tights 有矩形露膚／細縫。候選原因是舊 shader 把 solver 的局部 stretch 直接映射成 alpha：active patch 的 mesh stretch 不是全域均勻值；舊公式 R(e)=1/(1+2.65e) 再用 thin-sheet transform 降低 coverage，因此透明區的輪廓會攜帶 patch 範圍。此機制只在 active／release-settling patch 尚存時成立；patch 完全 park 後 stretch 會清零，單純 body reflex 且沒有 active patch 不會自行寫入 stretch。檔名中的 release 不能證明截圖處於 release-settling，因此第二張根因仍屬 conditional hypothesis。
- 在 facing=1、baseDensity=0.966、尚未加 stretched-knit K 項時，e=0／0.25／0.5／1.0 的舊 sheet coverage 分別約 0.966／0.869／0.766／0.604。此數值是由 source 公式計算，不是 screenshot pixel alpha 或布料量測。
- 已查閱 leg skin／hosiery upper chart、saddle cut、rise bridge reserved vertices、body-pose 同步位移，以及 renderer 的透明材質 front/back passes。沒有證據足以把矩形 patch 首先歸因於 mesh topology；不以擴大 mesh offset 或修改裁切範圍掩蓋透明度問題。若新 shader 仍在相同位置露膚，再用 wireframe、skin-only／hosiery-only、depth／coverage diagnostic 確認幾何覆蓋與 depth occlusion。

## Source change

HLSL source commit：

- f35eceb647c5f053bc6d37066c3170bb7dce9a09 — fix: decouple hosiery coverage from patch strain
- shaders/hosiery.hlsl 新 blob：7f70d5daa763abc88e95b62500d0d9f03a4a4663

修改內容：

1. 從 native hosiery PS 移除 silkBand／silkHash／silkNoise／silkKnitDetail 與 knit、filament、slub、wale、rib periodic channels；不再用它們調制黑色 120D 顏色或 coverage。
2. 移除 R(e)、thin-sheet stretch retention、stretched-knit coverage contribution 及 stretch-driven color tint。alpha 回到既有 view-angle empirical baseline；相同 facing 下不會只因 solver stretch 形成透明 patch。
3. stretch 仍供 restWale 與 UV-derived tangent 的 relaxed／deformed direction blend 使用，保留幾何變形對 anisotropic GGX direction 的影響；不把 stretch 當成 fabric biaxial strain 或 pore-area ratio。
4. 保留 provisional anisotropic GGX、F0／roughness 候選、方向光 approximation、hem light、seat contact、CB、VS／PS entrypoints、vertex input layout、texture/sampler slots 與 renderer front/back passes。沒有修改 C solver、mesh topology、pointer/camera、skirt drag 或 silk.html。

## 文件更新

- IMPLEMENT_DETAIL.md：更新 §7.10／§7.10.1 的 current native material contract，保留 legacy HTML 公式作來源追溯。
- SILK_REF.md：更新 §§4.2–4.3，明確區分 HTML source shader 與 native current override。
- HOSIERY_DENIER_AND_RENDERING.md：新增兩張圖的 source diagnosis、stretch／coverage 計算、shader 修正與實機 acceptance gate。
- WORK_STATUS.md：新增最新 checkpoint、source SHA、驗證限制與下一步。
- WORK_LOG.md：追加詳細 evidence、recursive impact review 與驗證界線。
- IMPLEMENT_PLAN.md、WORK_PROMPT.txt、silk.html、tests/compile.log、tests/debug.log 未修改。

文件 commits：

- 9a8a5f378d006ebf889e2750777b81a75c2d81f8 — IMPLEMENT_DETAIL.md
- 76d9d5626f8030808ebf58f7800ea291ebd011a1 — SILK_REF.md
- af931bc6e8149febd101290ffec7cc5c4729ad54 — HOSIERY_DENIER_AND_RENDERING.md
- 2eddcf038a3c6a30e1921a48f48b7ab17b501f61 — WORK_STATUS.md
- cd85c3233541e27dd778e8f79322659697fe3b55 — WORK_LOG.md

## Recursive impact review

- HLSL source helper references were checked after removal; no remaining hosiery shader call to the deleted pattern helpers.
- ddx／ddy remain in pixel shader solely for UV tangent construction. No derivative function was moved into VS／CS.
- C-side SilkRendererHosieryVertex fields, vertex input descriptors, buffer strides, CB packing, resource slots, shader entrypoint names, CSO assets and build scripts are unchanged.
- Body pose, stocking patch state, mesh normals/bounds, transparent render order and alpha blend/depth state are unchanged.
- Outer-skirt drag has separate input owner and PBD pin path from the prior source commits; this work did not change its pin lifecycle or fixed-step projection.
- GGX NDF still uses the corrected 0.5*silkTau=π normalization. F0=0.04 and roughness axes 0.34／0.48 remain uncalibrated placeholders, not measured 120D optical constants.

## Verification and limitations

已完成的 source-level checks：

- GitHub branch read-back 確認 shader 移除舊 pattern helpers／outputs、stretch retention 與 thin-sheet path。
- 確認 coverage expression 不讀 input.stretch；stretch 仍只進入 wale-frame blend。
- 確認 GGX calls、existing CB definition 與 VS／PS entrypoint 保留。
- 以公式計算核對舊 coverage 隨 stretch 下降的數值。

**未執行項目：**目前環境沒有 Windows／UCRT toolchain、Windows SDK／D3DCompiler、D3D11.1 runtime 或使用者 GPU；未執行 Debug／Release build、make test、SM5 HLSL compile、CSO generation、Win32 replay、D3D11 runtime、GPU pixel comparison 或新實機 screenshot。沒有本地 checkout，也沒有模擬聲稱的目標硬體測試。tests/compile.log 與 tests/debug.log 未修改；其歷史 PASS 不涵蓋此 HLSL commit。

因此，本輪修正是 source-level fix hypothesis，不是已完成的實機驗收。新 Release 必須重建並以相同 zoom／view／lighting／pose 重拍，確認：
- release1 的規律週期顏色不均已消退，GGX sheen 仍可辨識且沒有新的條紋／斷裂；
- release2 的兩側矩形露膚是否消失；
- camera、skirt direct drag、stocking drag／reflex 的原有響應未退化。

若 release2 的縫隙仍固定出現在相同幾何位置，下一輪應保存同角度的 skin-only／hosiery-only／depth diagnostics，才進一步修改 mesh coverage 或 depth handling；不應直接調高 alpha 或擴大幾何 offset。

## Skirt drag 與後續實作

外裙面獨立 drag 由先前 commits 86f63a77889e0f95651869a4539ae6b33d13e6a8 實作，包含獨立 SKIRT_DRAG pointer owner、barycentric/render-to-simulation mapping、PBD pin projection 及 release/cancel/resize/shutdown cleanup。使用者本輪表示 skirt tug 與 camera interaction 正常，本輪沒有改動它。下一階段在取得新 Release 測試後，優先完成 hosiery sheen／coverage acceptance；裙料 drag 則依後續實機拉扯回饋再擴展，不以未量測係數假造真實布料模型。
