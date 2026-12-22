# 本輪工作報告（2026-12-22）

## 工作範圍

本輪僅作研究與規格文件更新，不作任何 C／HLSL／runtime 實作。開始前完整讀取 WORK_PROMPT、LAST_WORK_REPORT、WORK_STATUS、tests/debug.log（155 lines）及 tests/compile.log（238 lines），再依任務閱讀 geometry、body pose、scene、stocking、renderer、IMPLEMENT_PLAN、IMPLEMENT_DETAIL、HOSIERY_PHYSICS_ROADMAP、HOSIERY_DENIER_AND_RENDERING、SILK_REF、數學排版與 D3D11.1 guide。

## 主要決策

採用 appearance-driven inference，不把取得商品 tech pack、COA 或實驗室量測設為第一輪開工條件。初始材料與 fit 參數從三類資訊推估：現有 lower-body geometry；同行審查的 hosiery／knit research；固定條件 runtime screenshots。所有數值標示 SOURCE_FIXED、GEOMETRY_DERIVED、LITERATURE_PRIOR、VISUAL_PRIOR 或 UNKNOWN。即使畫面擬合成功，也只稱為 visual-prior fit／uncalibrated，不稱為已測出真實材料常數。

## 現有幾何與數值推估

- 每側 leg chart 為 129×141（18,189 vertices），兩側共 36,378 vertices。Body/leg profile 高度 y 範圍 0–3.92 model units。U seam endpoint duplicate，完整 circumference 只累加 128 segments。Saddle rows 114–123 與 rise bridge 必須以 canonical topology 求路徑，不能視作完整圓筒。
- 現有 hosiery mesh 是貼近 body 的 support geometry，約有 0.004 model-unit gap；不是 intrinsic free-garment rest shape，也不是布料厚度。沒有 metres-per-unit，因此只報 model-space lengths／dimensionless ratios，不虛構 cm、N/m、Pa 或 kg/m²。
- 本輪另以 src/profile.c control points 及 src/geometry.c 的 curve slope／Hermite sampling／leg center／thigh surface／leg point evaluator 公式做固定高度 source-function reconstruction；每側 U 取 128 segments、129 samples，gap=0.004 model units。得 y=0.22 ankle C≈1.0744；y=0.48 distal calf 1.2614；y=0.87 calf 1.7345；y=1.08 upper calf 1.7360；y=1.62 knee 1.5946；y=2.26 upper thigh 1.9577 model units。
- 套用 zone lambda_course priors 後反推 intrinsic relaxed circumferences：ankle 0.9593–1.0331；distal calf 1.0339–1.1467；calf 1.4218–1.5769；upper calf 1.4230–1.5782；knee 1.3629–1.4903；upper thigh 1.6047–1.7798 model units。
- 上述是固定-height profile evaluator reconstruction，不是從 runtime mesh vertex rows 直接讀取；實際 stocking builder 另經 angle-dependent silk_geometry_sample_tights_course offset，本次未包含該修正。故僅作 first-pass fit prior／sanity baseline，不是精確 rendered-mesh circumference或實物量測。

## 參數推估範圍

docs/TIGHTS_SHADER_TO_REAL.md §10 記錄完整參數表與依據：
- Zone lambda_course：waistband 1.18–1.32、panty/seat/rise 1.16–1.30、upper thigh 1.10–1.22、mid-thigh/knee 1.07–1.17、calf 1.10–1.22、ankle 1.04–1.12。
- Zone lambda_wale：waistband 1.05–1.16、panty/seat/rise 1.10–1.24、upper thigh 1.05–1.15、mid-thigh/knee 1.03–1.10、calf 1.03–1.12、ankle 1.02–1.08。
- 全部為低可信度 VISUAL_PRIOR；negative ease 由 1−1/lambda 換算，並非商品 POM。
- 研究樣本 q prior 約 18,700–30,300 m yarn/m²；若把 120D 當有效總紗線線密度，推得 areal mass 約 0.25–0.40 kg/m²。依賴 construction 相近及 120D component mapping 正確，故低可信度。
- 研究 microfiber samples relaxed image-based cover factor 約 0.977–0.981；5 cm reference hoop 約 0.925–0.927；area ratio 1.21 約 0.880；1.44 約 0.8315。它是 2D image cover factor，不是 visible-light transmittance。
- normalized shell ratios：K_course=1、K_wale/K_course 0.55–0.90、K_shear/sqrt(K_course K_wale) 0.15–0.40、K_cross/sqrt(K_course K_wale) −0.10–0.20、beta_bend 1e-4–1e-2；摩擦 0.20–0.40、visual recovery 0.25–0.80 s。全為視覺搜尋起始值，沒有物理校準。
- 120D=133.33 dtex=1.3333e−5 kg/m，只適用於產品標示所指的 yarn component；不能單獨決定纖維數、厚度、密度或透光。

## Build-time pre-dressing bake

定義 CPU-only build data-generation pipeline，不是 compiler constant folding 或 D3D shader compilation：
1. Makefile 編譯暫用 tools/hosiery_bake.c，輸出 build/hosiery/worn_rest_v1.bin。
2. Bake tool 共用 runtime profile/body/leg/pelvic/rise geometry evaluator 與 target shell/contact CPU solver，不連結 D3D11、renderer、HWND 或 shader checker。
3. 建立兩個獨立狀態：intrinsic_material_rest（材料座標、course/wale rest metric、rest lengths、RUC/loop topology）及 worn_equilibrium（body bind pose 下平衡位置、prestrain、normal、contact binding）。
4. 由現有 geometry 取得 body ring/axial metrics，以 zone priors 建 intrinsic rest metric；初始 garment 放在 body 外側，逐步施加 negative ease，做 quasi-static anisotropic shell + shear + bending + gravity + unilateral contact + friction + seam/rise constraints。
5. 檢查 penetration、force/constraint residual、energy delta、element inversion、rise seam gap、duplicate-copy mismatch；未收斂即 bake/package fail。
6. 序列化 schema、profile/topology/material/bake hashes、unit scale provenance、intrinsic rest、worn equilibrium、prestrain、zone fields、contact binding 與 optical LUT lookup；read-back validator 通過後 atomic rename，再複製至 dist/hosiery/worn_rest_v1.bin。
7. Runtime 在 silk_body_pose_initialize 之前載入 baked data；最終 scene builder 拆分 non-hosiery geometry 與 baked hosiery/rise asset，避免 runtime 重複建 legacy stocking grid。
8. Runtime 不再做全局 initial dressing，但每個 fixed step 仍須更新 body pose、drag、incremental strain、contact、friction/slip、skin collision、rise continuity 與 recovery。

Asset schema、錯誤路徑與讀取次序詳列在 IMPLEMENT_DETAIL §2.8、§8.2.1–§8.2.2。目前尚未新增 bake tool／asset loader；這仍是 planned specification。

## 研究來源

- Tomovska, Hes, Zafirova（2023）, “Water vapour permeability of nylon pantyhose”, Hemijska industrija 77(3), 203–210, DOI 10.2298/HEMIND230103019T. 研究包含 PA microfiber 與 PA-covered elastane pantyhose samples；publisher/PDF records 見 TIGHTS_SHADER_TO_REAL §13。
- Jovanović, Penava, Vrljičak（2022）, “Impact of the Elastane Percentage on the Elastic Properties of Knitted Fabrics under Cyclic Loading”, Materials 15(19), 6512, DOI 10.3390/ma15196512。
- du Pasquier, Jeong, Liu, Williams, Mnejja, Okamura, Tibbits, Chen（2026）, “Multi-level mechanical modeling and computational design framework for weft knitted fabrics”, Extreme Mechanics Letters 82, Article 102423, DOI 10.1016/j.eml.2025.102423。
- ISO 5971:2017, “Size designation of clothes — Tights”。該標準提供 tights body-size designation control dimensions，不是 garment relaxed POM。
- TIGHTS_SHADER_TO_REAL §13 保留 Poincloux、Dinh、Aliaga、Morooka 1998/1999 等已核對的同行審查研究、peer-review policy、DOI 與 URL。沒有使用逐字外文引文。

## 文件更新

- docs/TIGHTS_SHADER_TO_REAL.md：新增 appearance-driven inference、source-derived ring circumference samples、zone lambda／negative-ease priors、microfiber/yarn/cover priors、normalized shell energy與正定條件、visual-fit protocol、build-time pre-dressing bake。
- docs/HOSIERY_PHYSICS_ROADMAP.md：改採 geometry extraction → visual/literature priors → intrinsic rest → build-time bake → runtime incremental solver → optics → visual acceptance。
- docs/HOSIERY_DENIER_AND_RENDERING.md：Phase 0 改為 fixed-condition runtime visual baseline；實物測量可於之後取得時縮窄先驗，不作 prototype blocker。
- docs/IMPLEMENT_PLAN.md：加入 planned CPU-only bake tool、baked asset package contract、new stage sequence、Debug/Release same input hash 與 fail-closed package policy。
- docs/IMPLEMENT_DETAIL.md：新增 planned §2.8，定義 bake owner、build graph、兩種 rest state、dressing algorithm、SILKHOS1 schema、validation、runtime load order；修正階段索引與啟動流程說明。
- docs/WORK_STATUS.md：追加本輪完整 checkpoint 及 source-derived geometry numeric supplement。
- docs/LAST_WORK_REPORT.md：以本文件完整覆寫前一輪工作報告。

## 變更與驗證界線

- 本輪只修改 docs/TIGHTS_SHADER_TO_REAL.md、docs/HOSIERY_PHYSICS_ROADMAP.md、docs/HOSIERY_DENIER_AND_RENDERING.md、docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、docs/WORK_STATUS.md、docs/LAST_WORK_REPORT.md。
- 沒有修改 C/HLSL、renderer、textures、Makefile/build scripts、tests、test logs、material constants 或 runtime behaviour。所有 tools/hosiery_bake.c、binary asset、loader target 都是 planned design，未實作。
- 本輪沒有新 target runtime screenshots，也沒有執行 build、shader compile、unit/regression tests、D3D11 runtime、GPU capture 或 image A/B。既有 logs 只作歷史基線，不能當成新 bake／solver PASS。
- 最重要的未知仍是 model-unit-to-metre scale、120D label 所指 yarn component、PA/elastane construction、filament DPF/count/cross-section、course/wale orientation、zone fit ratios 真實值、接觸摩擦歷史與目標光學 transmission。現有先驗是第一輪可搜尋假設，不是實物量測或已校準材料。