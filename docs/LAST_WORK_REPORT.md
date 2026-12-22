# 本輪工作報告（2026-12-22）

## 工作範圍

本輪僅作研究與規格文件更新，不作任何 C／HLSL／runtime 實作。開始前完整讀取 WORK_PROMPT、LAST_WORK_REPORT、WORK_STATUS、tests/debug.log（155 lines）及 tests/compile.log（238 lines），再依任務閱讀 geometry、body pose、scene、stocking、renderer、IMPLEMENT_PLAN、IMPLEMENT_DETAIL、HOSIERY_PHYSICS_ROADMAP、HOSIERY_DENIER_AND_RENDERING、SILK_REF、數學排版與 D3D11.1 guide。

## 主要決策

採用 appearance-driven inference，不把取得商品 tech pack、COA 或實驗室量測設為第一輪開工條件。初始材料與 fit 參數從三類資訊推估：

1. current lower-body geometry：環向 ring circumference、沿 U/V 的 material path、曲率、rise/saddle connectivity。
2. peer-reviewed hosiery／knit research：microfiber PA、covered elastane、biaxial cover factor、cyclic response、multi-level homogenization。
3. fixed-condition runtime screenshots：以 silhouette、皺褶、seam、coverage appearance、local slip 與 release/recovery 作 visual fit。

各數值必須標示 SOURCE_FIXED、GEOMETRY_DERIVED、LITERATURE_PRIOR、VISUAL_PRIOR 或 UNKNOWN。即使畫面擬合成功，也只稱為 visual-prior fit／uncalibrated，不稱為已測出真實材料常數。

## 現有幾何可推導的量

- 每側 leg chart 為 129×141（18,189 vertices），兩側共 36,378 vertices。
- body/leg profile 高度在 model-space y=0–3.92；沒有 metres-per-unit 換算。
- 完整 leg ring 的 U seam endpoint 是 duplicate，因此 circumference 只累加 128 條 segment。
- Saddle rows 114–123 與 8 rise bands 形成非圓筒式 rise bridge；不能直接把該處當完整圓周。
- 現有 hosiery mesh 是貼近 body 的 support geometry，約有 0.004 model-unit gap；它不是 intrinsic free-garment rest shape，也不是布料厚度。
- 因沒有 SI scale，現在能算的是 model-space lengths 與 dimensionless ratios；不虛構真實 cm、N/m、Pa 或 kg/m²。

## 參數推估範圍

docs/TIGHTS_SHADER_TO_REAL.md §10 記錄完整參數表與推理依據：

- Zone lambda_course 起始範圍：waistband 1.18–1.32、panty/seat/rise 1.16–1.30、upper thigh 1.10–1.22、mid-thigh/knee 1.07–1.17、calf 1.10–1.22、ankle 1.04–1.12。
- Zone lambda_wale 起始範圍：waistband 1.05–1.16、panty/seat/rise 1.10–1.24、upper thigh 1.05–1.15、mid-thigh/knee 1.03–1.10、calf 1.03–1.12、ankle 1.02–1.08。
- 以上全部是低可信度 VISUAL_PRIOR；negative ease 由 1−1/lambda 換算，並非商品 POM。
- 研究樣本給出 yarn-length-per-area 的 weak prior 約 18,700–30,300 m/m²；若把 120D 當有效總紗線線密度，推得 areal mass 約 0.25–0.40 kg/m²。此 extrapolation 假設 construction 相近且 120D component mapping 正確，因此只作低可信度 prior。
- 研究 microfiber samples 的 relaxed image-based cover factor 約 0.977–0.981；5 cm reference hoop 約 0.925–0.927；area ratio 1.21 約 0.880；1.44 約 0.8315。這是 2D image cover factor，不是 visible-light transmittance。
- normalized shell ratios：K_course=1、K_wale/K_course 0.55–0.90、K_shear/sqrt(K_course K_wale) 0.15–0.40、K_cross/sqrt(K_course K_wale) −0.10–0.20、beta_bend 1e-4–1e-2；摩擦 0.20–0.40、visual recovery time 0.25–0.80 s。全部是視覺搜尋起始值，沒有物理校準。
- 120D 線密度是 133.33 dtex = 1.3333e−5 kg/m，僅能歸屬於產品標示的 yarn component；不能單獨決定纖維數、厚度、密度或透光。

## Build-time pre-dressing bake

定義 CPU-only build data-generation pipeline，不是 compiler constant folding 或 D3D shader compilation：

1. Makefile 編譯暫用 tools/hosiery_bake.c，輸出 build/hosiery/worn_rest_v1.bin。
2. Bake tool 共用 runtime 的 profile/body/leg/pelvic/rise geometry evaluator 與 target shell/contact CPU solver，不連結 D3D11、renderer、HWND 或 shader checker。
3. 建立兩個獨立狀態：intrinsic_material_rest（材料座標、course/wale rest metric、rest lengths、RUC/loop topology）及 worn_equilibrium（body bind pose 下的平衡位置、prestrain、normal、contact binding）。
4. 先由現有 geometry 取得 body ring／axial metrics，再以 zone fit priors 建立 intrinsic rest metric；將 garment 初始配置於 body 外側，逐步施加 negative ease，做 quasi-static anisotropic shell + shear + bending + gravity + unilateral contact + friction + seam/rise constraints。
5. 檢查 penetration、force/constraint residual、energy delta、element inversion、rise seam gap、duplicate-copy mismatch；不收斂即 bake/package fail。
6. 序列化 schema、profile/topology/material/bake hashes、unit scale provenance、intrinsic rest、worn equilibrium、prestrain、zone fields、contact binding 與 optical LUT lookup；read-back validator 通過後 atomic rename，再複製至 dist/hosiery/worn_rest_v1.bin。
7. Runtime 在 silk_body_pose_initialize 之前載入 baked data，讓 pose bind baseline 捕捉 baked equilibrium。最終 scene builder 需拆分 non-hosiery geometry 與 baked hosiery/rise asset，避免重複建出 legacy stocking grid。
8. Runtime 不再做全局 initial dressing，但每個 fixed step 仍要更新 body pose、drag、incremental strain、contact、friction/slip、skin collision、rise continuity、recovery。

Asset schema、錯誤路徑與讀取次序詳列在 IMPLEMENT_DETAIL §2.8、§8.2.1–§8.2.2。目前尚未新增 bake tool／asset loader；這仍是計畫規格。

## 文件更新

- docs/TIGHTS_SHADER_TO_REAL.md：新增 appearance-driven inference、現有 geometry metric extraction、zone lambda/negative-ease priors、microfiber/yarn/cover-factor estimates、normalized mechanics parameters、runtime screenshot visual-fit procedure 與 build-time pre-dressing bake §11。
- docs/HOSIERY_PHYSICS_ROADMAP.md：把階段路線改為 geometry extraction → visual/literature priors → intrinsic rest → build-time bake → runtime incremental solver → optical fit → optional measurement refinement；明示 visual fit 不是 material measurement。
- docs/HOSIERY_DENIER_AND_RENDERING.md：Phase 0 改為先做 fixed-condition runtime visual baseline；量測資料可在之後取得時用來縮窄／替換先驗，不作 prototype blocker。
- docs/IMPLEMENT_PLAN.md：加入 planned CPU-only bake tool、baked data package contract、new stage sequence、Debug/Release 同 preset/hash 與 fail-closed package policy。
- docs/IMPLEMENT_DETAIL.md：新增 planned §2.8，定義 bake owner、build graph、兩種 rest state、8 個 dressing bake stages、SILKHOS1 asset schema、validation、runtime load order 與 current-vs-planned source boundary；修正 Plan-to-detail index。
- docs/WORK_STATUS.md：追加完整 checkpoint。
- docs/LAST_WORK_REPORT.md：本文件完整覆寫前一份工作報告。

## 研究來源

- Tomovska, Hes, Zafirova（2023）, “Water vapour permeability of nylon pantyhose”, Hemijska industrija 77(3), 203–210, DOI 10.2298/HEMIND230103019T. 研究包含 PA microfiber 與 PA-covered elastane pantyhose samples；paper page: https://www.ache-pub.org.rs/index.php/HemInd/en/article/view/1089
- Jovanović, Penava, Vrljičak（2022）, “Impact of the Elastane Percentage on the Elastic Properties of Knitted Fabrics under Cyclic Loading”, Materials 15(19), 6512, DOI 10.3390/ma15196512. Publisher: https://www.mdpi.com/1996-1944/15/19/6512
- du Pasquier, Jeong, Liu, Williams, Mnejja, Okamura, Tibbits, Chen（2026）, “Multi-level mechanical modeling and computational design framework for weft knitted fabrics”, Extreme Mechanics Letters 82, Article 102423, DOI 10.1016/j.eml.2025.102423. Publisher: https://www.sciencedirect.com/science/article/pii/S235243162500135X
- ISO 5971:2017, Size designation of clothes — Tights: https://www.iso.org/standard/67038.html
- docs/TIGHTS_SHADER_TO_REAL.md §13 保留 Poincloux、Dinh、Aliaga、Morooka 1998/1999 等原先已核對的同行審查研究、peer-review policy、DOI 與 URL。所有新研究均標明與 120D target 的外推限制；本輪沒有使用逐字外文引文。

## 變更與驗證界線

- 本輪僅修改 docs/TIGHTS_SHADER_TO_REAL.md、docs/HOSIERY_PHYSICS_ROADMAP.md、docs/HOSIERY_DENIER_AND_RENDERING.md、docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、docs/WORK_STATUS.md、docs/LAST_WORK_REPORT.md。
- 沒有修改 C/HLSL、renderer、textures、Makefile/build scripts、tests、test logs、material constants 或 runtime behaviour。文件中提到的 Makefile target、tools/hosiery_bake.c、binary asset 與 loader 皆為 planned design，並非已實作。
- 本輪沒有新的 target runtime screenshots，也沒有執行 build、shader compile、unit/regression tests、D3D11 runtime、GPU capture 或 image A/B。既有 tests/compile.log 與 tests/debug.log 僅用作既有基線，不能當作新 bake／solver 的 PASS。
- 目前最重要的未知值仍為 model-unit-to-metre scale、120D 標示所指 yarn component、PA/elastane construction、filament DPF/count/cross-section、course/wale orientation、zone fit ratios 的真實值、接觸摩擦歷史及目標光學 transmission。文件提供的是第一輪可搜尋假設，不是實物量測或已校準材料。
