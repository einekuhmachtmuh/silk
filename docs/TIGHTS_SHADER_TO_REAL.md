# TIGHTS Shader、紡織結構與真實材料／光學：實作規格研究

- 日期：2026-12-22
- 適用 branch：native-d3d11-dev
- 文件用途：研究、source audit、後續模型設計與實作規格；本文件不代表任何 C/HLSL 已修改或已校準。
- 固定產品目標：黑色 120D hosiery。120D 是紗線線密度規格，不是 opacity、厚度、fiber diameter 或孔隙率。
- 證據標記：[SOURCE] 程式實際行為；[PAPER] 同行審查研究支持的概念；[PROPOSAL] 尚未實作的資料／演算法規格；[UNKNOWN] 缺少目標產品量測，不能填入數值。

## 0. 使用方式與限制

本文分開回答三個問題：

1. 目前程式究竟算了甚麼？以目前 branch source 為準；歷史 shader 只用來解釋 release1 問題。
2. 這些計算與真實絲襪的關係是甚麼？只在物理意義可成立的層級作對照，不把視覺 heuristic 改稱材料定律。
3. 下一步要如何實作？提供資料欄位、座標、運算次序、ownership 和測試條件。凡需要實物資料者明確標示 unknown，不以任意常數補空缺。

本文件不是已校準的 120D 材質配方，也不是要求 runtime 每根 filament 都必須顯式建模。目標是令未來能在 fiber、yarn、loop、fabric、pixel 五個尺度間建立可追蹤的映射。

## 1. 結論

### 1.1 實機觀察的模型層級解釋

「纖維畫出來了，但看起來像褲襪表面的裝飾且難以辨認」與 release1 pre-fix shader 的資料表示一致：當時的 filament 是 UV 上的 Gaussian scalar lane，knit／slub／wale 也是 UV periodic scalar fields；它們被加入 surface pixel color，沒有生成 filament 的三維路徑、截面、側面輪廓、視差、互相遮蔽或纖維內部散射。

這是可以由 source 確認的模型限制；但單張 screenshot 不能證明每一條明暗帶的唯一成因。UV parameterization、normal／tangent、GGX、alpha blending、繪製順序、hem／seat heuristic、皮膚接收的 yarn shadow 和 lighting 都可能同時改變畫面。故本文不把「提高紋理振幅」視為已證實的修正方案。

### 1.2 後續程式應分開表示的層次

1. Fiber／filament：單絲形狀、截面、折射／吸收、表面反射、方向與鄰絲遮蔽。
2. Yarn：多根 filament 的集合、紗線外包絡、截面、排列、捻度／包覆、毛羽和紗線尺度散射。
3. Stitch／loop：連續 yarn 的 loop path、course／wale、線圈交疊、孔隙與接觸。
4. Fabric／garment：針織布面伸長、剪切、彎曲、局部覆蓋、皺褶、皮膚接觸及透射。
5. Pixel／view：投影、pixel footprint、可見性、filtering、反射／透射與背景合成。

目前 native geometry 是 hosiery surface mesh，不是 yarn graph；目前 GGX 是 fabric surface tangent frame 的 microfacet lobe，不是 filament BCSDF；目前 shadow target 是皮膚接收紗線陰影的代理資源，不是 hosiery 的 fiber texture。

### 1.3 實作原則

- 用可量測的物理材料座標和 stitch／yarn topology 定義微結構，不把 normalized UV frequency 當成針數。
- 幾何、力學、光學、coverage／transmission、skin-side shadow 各有獨立資料與 owner。
- 先建立離線／小型 patch 的 yarn／loop reference，再比較 runtime shell、explicit yarn geometry 與 statistical fiber-scattering 路線。
- 120D 只轉成 yarn linear density；沒有 yarn construction、filament count、截面和針織資料時，相關欄位必須維持 unknown。
- 目前 legacy solver 和 shader 可保留 A/B baseline。不能因 function 名稱含 reference，就把 HTML-derived solver 當成物理真值。

## 2. Source provenance：歷史版本與目前 branch 必須分開

### 2.1 版本表

| 版本 | Source | 微結構／coverage 行為 | 解讀用途 |
|---|---|---|---|
| Release1 pre-fix | cfbb1c69d002025557cc187a932388e21e631a7e:shaders/hosiery.hlsl | UV knit、Gaussian filament、slub、wale；共用 resolve gate；舊 surface alpha 受 stretch retention 影響 | 解釋舊畫面及舊模型缺陷 |
| Microstructure reintroduction | 29f8a039ca8288391bc1c2b9d56ba0531e2d91a8 | 曾重新加入低振幅 microstructure | 歷史中間狀態 |
| Release2 coverage decoupling | f35eceb647c5f053bc6d37066c3170bb7dce9a09 | hosiery surface alpha 不再使用 solver stretch retention；舊 microstructure channels 同時被移除 | 分辨 patch-shaped alpha 與紋理問題 |
| 後續 microstructure／LOD correction | 214ee4338c5e768c046327f85976138e869d4346 及其同步文件 commits | 兩個 coherent knit harmonics + filament lane；每個 harmonic 個別 footprint filter；不再有獨立 U×157 wale channel | 解釋目前 branch 設計脈絡 |
| 目前 HOSIERY source | shaders/hosiery.hlsl，blob c44b8183ff529f38a9ae0ccc4c4467c88e3db076 | diffuse microstructure、surface alpha、anisotropic GGX 分開；stretch 不驅動 hosiery alpha | 目前 source audit 基準 |
| 目前 shadow source | shaders/hosiery_shadow.hlsl，blob 124c85b1e58ea271ad07393800d52151e0694fa9 | stretch-derived R coverage proxy 仍用於 skin-side yarn shadow | 不能與 hosiery surface alpha 混淆 |

歷史 shader 的內容只應在標示歷史版本的段落出現。本文凡使用「目前」均指本節所列目前 branch source；不得把歷史函式或已移除的 alpha 路徑直接複製到新實作。

### 2.2 Release1 screenshot 的證據能力

tests/test_tightsReflex_release1.png 是 legacy renderer 輸出，不是目標實物校準圖。它可顯示當時 renderer 產生 knit-like 周期圖樣及大尺度明暗變化；不能單獨分離 UV 週期訊號、rise chart blending、normal／tangent、GGX、surface alpha、雙面透明繪製、hem／seat attenuation、skin-side yarn shadow 和背景合成。

要確認具體一條 band 的來源，必須以固定相機、光照、背景和 geometry 做單變因 A/B render，不能只由 screenshot 推斷 shader root cause。

## 3. 目前 CPU → GPU 的真實資料流

### 3.1 Geometry：`silk_geometry_build_stocking_mesh`

[SOURCE] src/geometry.c::`silk_geometry_build_stocking_mesh`（目前約 lines 6140–6574）建立每側 hosiery surface chart：

1. 以 grid row／column 建立 normalized u,v∈[0,1]。
2. `silk_geometry_sample_tights_course` 將 u,v 映射至 course height、角度等 garment chart 資料。
3. 普通腿部區域由 `silk_geometry_sample_leg_point` 取得位置；上部 saddle／rise 由 `silk_geometry_sample_tights_support`、rise station 與 bridge 形成連續表面。
4. 儲存 rest／current positions、rest／current normals、UV、indices、rest wale direction、stretch。
5. rest_wale 由上下 row 的 rest-position 差向量正規化而來；它是 direction proxy，不是實測 wale spacing。
6. Rise bridge 會調整 surface positions 和 UV；不會生成實際 yarn centreline 或 stitch loop。

**重要結論：**一個 surface quad 不等於一個 stitch；一條 grid edge 不等於一條 yarn。Normalized $`u,v\in[0,1]`$ 不是公尺、紗線弧長或已量測的 course／wale pitch。把 u,v 乘以 shader frequency 只產生視覺週期，不會令其成為實際針織密度。

### 3.2 Patch、drag、solver 與 derived data

目前 src/stocking.c 的主要資料路徑如下：

| Function | Source 行為 | 物理可對應概念 | 不能宣稱 |
|---|---|---|---|
| `silk_stocking_build_leg_patch_internal` | 依 pick、barycentric hit、grid 範圍建立局部 nodes／neighbors／weights | 局部 kinematic loading region | patch weights 是壓力分布 |
| `silk_stocking_build_rise_patch_internal` | 建立跨 chart rise patch、stitch copies 和 neighbors | seam／chart continuity | copies 是多條 yarn |
| `silk_stocking_begin_drag_with_transform` | 設定 owner、anchor 與 body-local state | kinematic handle | pointer displacement 是外力 |
| `silk_stocking_update_drag_target` | 更新 drag target | prescribed displacement | target displacement 是 stress |
| `silk_stocking_step_leg_patch` | 更新普通腿段 nodes 的 displacement／velocity，並執行 radial／face collision correction | surface inertia、簡化 contact | 完整 membrane／shear／bending constitutive law |
| `silk_stocking_step_rise_patch` | 更新 rise nodes 和跨 chart copies | seam continuity | loop-by-loop mechanics |
| `silk_stocking_step_cpu_reference` | 固定 1/90 s step；held/release springs、coupling、damping、collision、contact deposit、release settling | legacy dynamic response baseline | 物理材料 reference |
| `silk_stocking_update_leg_strain` | 由 rest/current tangent-frame area ratio、edge ratio 和 anchor load 組合 scalar extension | local geometric extension proxy | strain tensor、stress、pore ratio |
| `silk_stocking_update_rise_strain` | 由 rise neighbor edge length ratio 和 anchor load 建立 proxy | rise edge extension proxy | measured strain |
| `silk_stocking_update_derived_data` | 暫存並重建兩個 chart normals／bounds、strain；reconcile rise seam normals；finite check 後 commit | render-derived data | fiber micro-normal 或 material stress |

目前 fixed-step constants 是 legacy model-space values：held spring # TIGHTS Shader、紡織結構與真實材料／光學：實作規格研究

- 日期：2026-12-22
- 適用 branch：native-d3d11-dev
- 文件用途：研究、source audit、後續模型設計與實作規格；本文件不代表任何 C/HLSL 已修改或已校準。
- 固定產品目標：黑色 120D hosiery。120D 是紗線線密度規格，不是 opacity、厚度、fiber diameter 或孔隙率。
- 證據標記：[SOURCE] 程式實際行為；[PAPER] 同行審查研究支持的概念；[PROPOSAL] 尚未實作的資料／演算法規格；[UNKNOWN] 缺少目標產品量測，不能填入數值。

## 0. 使用方式與限制

本文分開回答三個問題：

1. 目前程式究竟算了甚麼？以目前 branch source 為準；歷史 shader 只用來解釋 release1 問題。
2. 這些計算與真實絲襪的關係是甚麼？只在物理意義可成立的層級作對照，不把視覺 heuristic 改稱材料定律。
3. 下一步要如何實作？提供資料欄位、座標、運算次序、ownership 和測試條件。凡需要實物資料者明確標示 unknown，不以任意常數補空缺。

本文件不是已校準的 120D 材質配方，也不是要求 runtime 每根 filament 都必須顯式建模。目標是令未來能在 fiber、yarn、loop、fabric、pixel 五個尺度間建立可追蹤的映射。

## 1. 結論

### 1.1 實機觀察的模型層級解釋

「纖維畫出來了，但看起來像褲襪表面的裝飾且難以辨認」與 release1 pre-fix shader 的資料表示一致：當時的 filament 是 UV 上的 Gaussian scalar lane，knit／slub／wale 也是 UV periodic scalar fields；它們被加入 surface pixel color，沒有生成 filament 的三維路徑、截面、側面輪廓、視差、互相遮蔽或纖維內部散射。

這是可以由 source 確認的模型限制；但單張 screenshot 不能證明每一條明暗帶的唯一成因。UV parameterization、normal／tangent、GGX、alpha blending、繪製順序、hem／seat heuristic、皮膚接收的 yarn shadow 和 lighting 都可能同時改變畫面。故本文不把「提高紋理振幅」視為已證實的修正方案。

### 1.2 後續程式應分開表示的層次

1. Fiber／filament：單絲形狀、截面、折射／吸收、表面反射、方向與鄰絲遮蔽。
2. Yarn：多根 filament 的集合、紗線外包絡、截面、排列、捻度／包覆、毛羽和紗線尺度散射。
3. Stitch／loop：連續 yarn 的 loop path、course／wale、線圈交疊、孔隙與接觸。
4. Fabric／garment：針織布面伸長、剪切、彎曲、局部覆蓋、皺褶、皮膚接觸及透射。
5. Pixel／view：投影、pixel footprint、可見性、filtering、反射／透射與背景合成。

目前 native geometry 是 hosiery surface mesh，不是 yarn graph；目前 GGX 是 fabric surface tangent frame 的 microfacet lobe，不是 filament BCSDF；目前 shadow target 是皮膚接收紗線陰影的代理資源，不是 hosiery 的 fiber texture。

### 1.3 實作原則

- 用可量測的物理材料座標和 stitch／yarn topology 定義微結構，不把 normalized UV frequency 當成針數。
- 幾何、力學、光學、coverage／transmission、skin-side shadow 各有獨立資料與 owner。
- 先建立離線／小型 patch 的 yarn／loop reference，再比較 runtime shell、explicit yarn geometry 與 statistical fiber-scattering 路線。
- 120D 只轉成 yarn linear density；沒有 yarn construction、filament count、截面和針織資料時，相關欄位必須維持 unknown。
- 目前 legacy solver 和 shader 可保留 A/B baseline。不能因 function 名稱含 reference，就把 HTML-derived solver 當成物理真值。

## 2. Source provenance：歷史版本與目前 branch 必須分開

### 2.1 版本表

| 版本 | Source | 微結構／coverage 行為 | 解讀用途 |
|---|---|---|---|
| Release1 pre-fix | cfbb1c69d002025557cc187a932388e21e631a7e:shaders/hosiery.hlsl | UV knit、Gaussian filament、slub、wale；共用 resolve gate；舊 surface alpha 受 stretch retention 影響 | 解釋舊畫面及舊模型缺陷 |
| Microstructure reintroduction | 29f8a039ca8288391bc1c2b9d56ba0531e2d91a8 | 曾重新加入低振幅 microstructure | 歷史中間狀態 |
| Release2 coverage decoupling | f35eceb647c5f053bc6d37066c3170bb7dce9a09 | hosiery surface alpha 不再使用 solver stretch retention；舊 microstructure channels 同時被移除 | 分辨 patch-shaped alpha 與紋理問題 |
| 後續 microstructure／LOD correction | 214ee4338c5e768c046327f85976138e869d4346 及其同步文件 commits | 兩個 coherent knit harmonics + filament lane；每個 harmonic 個別 footprint filter；不再有獨立 U×157 wale channel | 解釋目前 branch 設計脈絡 |
| 目前 HOSIERY source | shaders/hosiery.hlsl，blob c44b8183ff529f38a9ae0ccc4c4467c88e3db076 | diffuse microstructure、surface alpha、anisotropic GGX 分開；stretch 不驅動 hosiery alpha | 目前 source audit 基準 |
| 目前 shadow source | shaders/hosiery_shadow.hlsl，blob 124c85b1e58ea271ad07393800d52151e0694fa9 | stretch-derived R coverage proxy 仍用於 skin-side yarn shadow | 不能與 hosiery surface alpha 混淆 |

歷史 shader 的內容只應在標示歷史版本的段落出現。本文凡使用「目前」均指本節所列目前 branch source；不得把歷史函式或已移除的 alpha 路徑直接複製到新實作。

### 2.2 Release1 screenshot 的證據能力

tests/test_tightsReflex_release1.png 是 legacy renderer 輸出，不是目標實物校準圖。它可顯示當時 renderer 產生 knit-like 周期圖樣及大尺度明暗變化；不能單獨分離 UV 週期訊號、rise chart blending、normal／tangent、GGX、surface alpha、雙面透明繪製、hem／seat attenuation、skin-side yarn shadow 和背景合成。

要確認具體一條 band 的來源，必須以固定相機、光照、背景和 geometry 做單變因 A/B render，不能只由 screenshot 推斷 shader root cause。

## 3. 目前 CPU → GPU 的真實資料流

### 3.1 Geometry：`silk_geometry_build_stocking_mesh`

[SOURCE] src/geometry.c::`silk_geometry_build_stocking_mesh`（目前約 lines 6140–6574）建立每側 hosiery surface chart：

1. 以 grid row／column 建立 normalized u,v∈[0,1]。
2. `silk_geometry_sample_tights_course` 將 u,v 映射至 course height、角度等 garment chart 資料。
3. 普通腿部區域由 `silk_geometry_sample_leg_point` 取得位置；上部 saddle／rise 由 `silk_geometry_sample_tights_support`、rise station 與 bridge 形成連續表面。
4. 儲存 rest／current positions、rest／current normals、UV、indices、rest wale direction、stretch。
5. rest_wale 由上下 row 的 rest-position 差向量正規化而來；它是 direction proxy，不是實測 wale spacing。
6. Rise bridge 會調整 surface positions 和 UV；不會生成實際 yarn centreline 或 stitch loop。

**重要結論：**一個 surface quad 不等於一個 stitch；一條 grid edge 不等於一條 yarn。Normalized $`u,v\in[0,1]`$ 不是公尺、紗線弧長或已量測的 course／wale pitch。把 u,v 乘以 shader frequency 只產生視覺週期，不會令其成為實際針織密度。

### 3.2 Patch、drag、solver 與 derived data

目前 src/stocking.c 的主要資料路徑如下：

| Function | Source 行為 | 物理可對應概念 | 不能宣稱 |
|---|---|---|---|
| `silk_stocking_build_leg_patch_internal` | 依 pick、barycentric hit、grid 範圍建立局部 nodes／neighbors／weights | 局部 kinematic loading region | patch weights 是壓力分布 |
| `silk_stocking_build_rise_patch_internal` | 建立跨 chart rise patch、stitch copies 和 neighbors | seam／chart continuity | copies 是多條 yarn |
| `silk_stocking_begin_drag_with_transform` | 設定 owner、anchor 與 body-local state | kinematic handle | pointer displacement 是外力 |
| `silk_stocking_update_drag_target` | 更新 drag target | prescribed displacement | target displacement 是 stress |
| `silk_stocking_step_leg_patch` | 更新普通腿段 nodes 的 displacement／velocity，並執行 radial／face collision correction | surface inertia、簡化 contact | 完整 membrane／shear／bending constitutive law |
| `silk_stocking_step_rise_patch` | 更新 rise nodes 和跨 chart copies | seam continuity | loop-by-loop mechanics |
| `silk_stocking_step_cpu_reference` | 固定 1/90 s step；held/release springs、coupling、damping、collision、contact deposit、release settling | legacy dynamic response baseline | 物理材料 reference |
| `silk_stocking_update_leg_strain` | 由 rest/current tangent-frame area ratio、edge ratio 和 anchor load 組合 scalar extension | local geometric extension proxy | strain tensor、stress、pore ratio |
| `silk_stocking_update_rise_strain` | 由 rise neighbor edge length ratio 和 anchor load 建立 proxy | rise edge extension proxy | measured strain |
| `silk_stocking_update_derived_data` | 暫存並重建兩個 chart normals／bounds、strain；reconcile rise seam normals；finite check 後 commit | render-derived data | fiber micro-normal 或 material stress |

k=760`$；release spring # TIGHTS Shader、紡織結構與真實材料／光學：實作規格研究

- 日期：2026-12-22
- 適用 branch：native-d3d11-dev
- 文件用途：研究、source audit、後續模型設計與實作規格；本文件不代表任何 C/HLSL 已修改或已校準。
- 固定產品目標：黑色 120D hosiery。120D 是紗線線密度規格，不是 opacity、厚度、fiber diameter 或孔隙率。
- 證據標記：[SOURCE] 程式實際行為；[PAPER] 同行審查研究支持的概念；[PROPOSAL] 尚未實作的資料／演算法規格；[UNKNOWN] 缺少目標產品量測，不能填入數值。

## 0. 使用方式與限制

本文分開回答三個問題：

1. 目前程式究竟算了甚麼？以目前 branch source 為準；歷史 shader 只用來解釋 release1 問題。
2. 這些計算與真實絲襪的關係是甚麼？只在物理意義可成立的層級作對照，不把視覺 heuristic 改稱材料定律。
3. 下一步要如何實作？提供資料欄位、座標、運算次序、ownership 和測試條件。凡需要實物資料者明確標示 unknown，不以任意常數補空缺。

本文件不是已校準的 120D 材質配方，也不是要求 runtime 每根 filament 都必須顯式建模。目標是令未來能在 fiber、yarn、loop、fabric、pixel 五個尺度間建立可追蹤的映射。

## 1. 結論

### 1.1 實機觀察的模型層級解釋

「纖維畫出來了，但看起來像褲襪表面的裝飾且難以辨認」與 release1 pre-fix shader 的資料表示一致：當時的 filament 是 UV 上的 Gaussian scalar lane，knit／slub／wale 也是 UV periodic scalar fields；它們被加入 surface pixel color，沒有生成 filament 的三維路徑、截面、側面輪廓、視差、互相遮蔽或纖維內部散射。

這是可以由 source 確認的模型限制；但單張 screenshot 不能證明每一條明暗帶的唯一成因。UV parameterization、normal／tangent、GGX、alpha blending、繪製順序、hem／seat heuristic、皮膚接收的 yarn shadow 和 lighting 都可能同時改變畫面。故本文不把「提高紋理振幅」視為已證實的修正方案。

### 1.2 後續程式應分開表示的層次

1. Fiber／filament：單絲形狀、截面、折射／吸收、表面反射、方向與鄰絲遮蔽。
2. Yarn：多根 filament 的集合、紗線外包絡、截面、排列、捻度／包覆、毛羽和紗線尺度散射。
3. Stitch／loop：連續 yarn 的 loop path、course／wale、線圈交疊、孔隙與接觸。
4. Fabric／garment：針織布面伸長、剪切、彎曲、局部覆蓋、皺褶、皮膚接觸及透射。
5. Pixel／view：投影、pixel footprint、可見性、filtering、反射／透射與背景合成。

目前 native geometry 是 hosiery surface mesh，不是 yarn graph；目前 GGX 是 fabric surface tangent frame 的 microfacet lobe，不是 filament BCSDF；目前 shadow target 是皮膚接收紗線陰影的代理資源，不是 hosiery 的 fiber texture。

### 1.3 實作原則

- 用可量測的物理材料座標和 stitch／yarn topology 定義微結構，不把 normalized UV frequency 當成針數。
- 幾何、力學、光學、coverage／transmission、skin-side shadow 各有獨立資料與 owner。
- 先建立離線／小型 patch 的 yarn／loop reference，再比較 runtime shell、explicit yarn geometry 與 statistical fiber-scattering 路線。
- 120D 只轉成 yarn linear density；沒有 yarn construction、filament count、截面和針織資料時，相關欄位必須維持 unknown。
- 目前 legacy solver 和 shader 可保留 A/B baseline。不能因 function 名稱含 reference，就把 HTML-derived solver 當成物理真值。

## 2. Source provenance：歷史版本與目前 branch 必須分開

### 2.1 版本表

| 版本 | Source | 微結構／coverage 行為 | 解讀用途 |
|---|---|---|---|
| Release1 pre-fix | cfbb1c69d002025557cc187a932388e21e631a7e:shaders/hosiery.hlsl | UV knit、Gaussian filament、slub、wale；共用 resolve gate；舊 surface alpha 受 stretch retention 影響 | 解釋舊畫面及舊模型缺陷 |
| Microstructure reintroduction | 29f8a039ca8288391bc1c2b9d56ba0531e2d91a8 | 曾重新加入低振幅 microstructure | 歷史中間狀態 |
| Release2 coverage decoupling | f35eceb647c5f053bc6d37066c3170bb7dce9a09 | hosiery surface alpha 不再使用 solver stretch retention；舊 microstructure channels 同時被移除 | 分辨 patch-shaped alpha 與紋理問題 |
| 後續 microstructure／LOD correction | 214ee4338c5e768c046327f85976138e869d4346 及其同步文件 commits | 兩個 coherent knit harmonics + filament lane；每個 harmonic 個別 footprint filter；不再有獨立 U×157 wale channel | 解釋目前 branch 設計脈絡 |
| 目前 HOSIERY source | shaders/hosiery.hlsl，blob c44b8183ff529f38a9ae0ccc4c4467c88e3db076 | diffuse microstructure、surface alpha、anisotropic GGX 分開；stretch 不驅動 hosiery alpha | 目前 source audit 基準 |
| 目前 shadow source | shaders/hosiery_shadow.hlsl，blob 124c85b1e58ea271ad07393800d52151e0694fa9 | stretch-derived R coverage proxy 仍用於 skin-side yarn shadow | 不能與 hosiery surface alpha 混淆 |

歷史 shader 的內容只應在標示歷史版本的段落出現。本文凡使用「目前」均指本節所列目前 branch source；不得把歷史函式或已移除的 alpha 路徑直接複製到新實作。

### 2.2 Release1 screenshot 的證據能力

tests/test_tightsReflex_release1.png 是 legacy renderer 輸出，不是目標實物校準圖。它可顯示當時 renderer 產生 knit-like 周期圖樣及大尺度明暗變化；不能單獨分離 UV 週期訊號、rise chart blending、normal／tangent、GGX、surface alpha、雙面透明繪製、hem／seat attenuation、skin-side yarn shadow 和背景合成。

要確認具體一條 band 的來源，必須以固定相機、光照、背景和 geometry 做單變因 A/B render，不能只由 screenshot 推斷 shader root cause。

## 3. 目前 CPU → GPU 的真實資料流

### 3.1 Geometry：`silk_geometry_build_stocking_mesh`

[SOURCE] src/geometry.c::`silk_geometry_build_stocking_mesh`（目前約 lines 6140–6574）建立每側 hosiery surface chart：

1. 以 grid row／column 建立 normalized u,v∈[0,1]。
2. `silk_geometry_sample_tights_course` 將 u,v 映射至 course height、角度等 garment chart 資料。
3. 普通腿部區域由 `silk_geometry_sample_leg_point` 取得位置；上部 saddle／rise 由 `silk_geometry_sample_tights_support`、rise station 與 bridge 形成連續表面。
4. 儲存 rest／current positions、rest／current normals、UV、indices、rest wale direction、stretch。
5. rest_wale 由上下 row 的 rest-position 差向量正規化而來；它是 direction proxy，不是實測 wale spacing。
6. Rise bridge 會調整 surface positions 和 UV；不會生成實際 yarn centreline 或 stitch loop。

**重要結論：**一個 surface quad 不等於一個 stitch；一條 grid edge 不等於一條 yarn。Normalized $`u,v\in[0,1]`$ 不是公尺、紗線弧長或已量測的 course／wale pitch。把 u,v 乘以 shader frequency 只產生視覺週期，不會令其成為實際針織密度。

### 3.2 Patch、drag、solver 與 derived data

目前 src/stocking.c 的主要資料路徑如下：

| Function | Source 行為 | 物理可對應概念 | 不能宣稱 |
|---|---|---|---|
| `silk_stocking_build_leg_patch_internal` | 依 pick、barycentric hit、grid 範圍建立局部 nodes／neighbors／weights | 局部 kinematic loading region | patch weights 是壓力分布 |
| `silk_stocking_build_rise_patch_internal` | 建立跨 chart rise patch、stitch copies 和 neighbors | seam／chart continuity | copies 是多條 yarn |
| `silk_stocking_begin_drag_with_transform` | 設定 owner、anchor 與 body-local state | kinematic handle | pointer displacement 是外力 |
| `silk_stocking_update_drag_target` | 更新 drag target | prescribed displacement | target displacement 是 stress |
| `silk_stocking_step_leg_patch` | 更新普通腿段 nodes 的 displacement／velocity，並執行 radial／face collision correction | surface inertia、簡化 contact | 完整 membrane／shear／bending constitutive law |
| `silk_stocking_step_rise_patch` | 更新 rise nodes 和跨 chart copies | seam continuity | loop-by-loop mechanics |
| `silk_stocking_step_cpu_reference` | 固定 1/90 s step；held/release springs、coupling、damping、collision、contact deposit、release settling | legacy dynamic response baseline | 物理材料 reference |
| `silk_stocking_update_leg_strain` | 由 rest/current tangent-frame area ratio、edge ratio 和 anchor load 組合 scalar extension | local geometric extension proxy | strain tensor、stress、pore ratio |
| `silk_stocking_update_rise_strain` | 由 rise neighbor edge length ratio 和 anchor load 建立 proxy | rise edge extension proxy | measured strain |
| `silk_stocking_update_derived_data` | 暫存並重建兩個 chart normals／bounds、strain；reconcile rise seam normals；finite check 後 commit | render-derived data | fiber micro-normal 或 material stress |

k=180+100e`$（# TIGHTS Shader、紡織結構與真實材料／光學：實作規格研究

- 日期：2026-12-22
- 適用 branch：native-d3d11-dev
- 文件用途：研究、source audit、後續模型設計與實作規格；本文件不代表任何 C/HLSL 已修改或已校準。
- 固定產品目標：黑色 120D hosiery。120D 是紗線線密度規格，不是 opacity、厚度、fiber diameter 或孔隙率。
- 證據標記：[SOURCE] 程式實際行為；[PAPER] 同行審查研究支持的概念；[PROPOSAL] 尚未實作的資料／演算法規格；[UNKNOWN] 缺少目標產品量測，不能填入數值。

## 0. 使用方式與限制

本文分開回答三個問題：

1. 目前程式究竟算了甚麼？以目前 branch source 為準；歷史 shader 只用來解釋 release1 問題。
2. 這些計算與真實絲襪的關係是甚麼？只在物理意義可成立的層級作對照，不把視覺 heuristic 改稱材料定律。
3. 下一步要如何實作？提供資料欄位、座標、運算次序、ownership 和測試條件。凡需要實物資料者明確標示 unknown，不以任意常數補空缺。

本文件不是已校準的 120D 材質配方，也不是要求 runtime 每根 filament 都必須顯式建模。目標是令未來能在 fiber、yarn、loop、fabric、pixel 五個尺度間建立可追蹤的映射。

## 1. 結論

### 1.1 實機觀察的模型層級解釋

「纖維畫出來了，但看起來像褲襪表面的裝飾且難以辨認」與 release1 pre-fix shader 的資料表示一致：當時的 filament 是 UV 上的 Gaussian scalar lane，knit／slub／wale 也是 UV periodic scalar fields；它們被加入 surface pixel color，沒有生成 filament 的三維路徑、截面、側面輪廓、視差、互相遮蔽或纖維內部散射。

這是可以由 source 確認的模型限制；但單張 screenshot 不能證明每一條明暗帶的唯一成因。UV parameterization、normal／tangent、GGX、alpha blending、繪製順序、hem／seat heuristic、皮膚接收的 yarn shadow 和 lighting 都可能同時改變畫面。故本文不把「提高紋理振幅」視為已證實的修正方案。

### 1.2 後續程式應分開表示的層次

1. Fiber／filament：單絲形狀、截面、折射／吸收、表面反射、方向與鄰絲遮蔽。
2. Yarn：多根 filament 的集合、紗線外包絡、截面、排列、捻度／包覆、毛羽和紗線尺度散射。
3. Stitch／loop：連續 yarn 的 loop path、course／wale、線圈交疊、孔隙與接觸。
4. Fabric／garment：針織布面伸長、剪切、彎曲、局部覆蓋、皺褶、皮膚接觸及透射。
5. Pixel／view：投影、pixel footprint、可見性、filtering、反射／透射與背景合成。

目前 native geometry 是 hosiery surface mesh，不是 yarn graph；目前 GGX 是 fabric surface tangent frame 的 microfacet lobe，不是 filament BCSDF；目前 shadow target 是皮膚接收紗線陰影的代理資源，不是 hosiery 的 fiber texture。

### 1.3 實作原則

- 用可量測的物理材料座標和 stitch／yarn topology 定義微結構，不把 normalized UV frequency 當成針數。
- 幾何、力學、光學、coverage／transmission、skin-side shadow 各有獨立資料與 owner。
- 先建立離線／小型 patch 的 yarn／loop reference，再比較 runtime shell、explicit yarn geometry 與 statistical fiber-scattering 路線。
- 120D 只轉成 yarn linear density；沒有 yarn construction、filament count、截面和針織資料時，相關欄位必須維持 unknown。
- 目前 legacy solver 和 shader 可保留 A/B baseline。不能因 function 名稱含 reference，就把 HTML-derived solver 當成物理真值。

## 2. Source provenance：歷史版本與目前 branch 必須分開

### 2.1 版本表

| 版本 | Source | 微結構／coverage 行為 | 解讀用途 |
|---|---|---|---|
| Release1 pre-fix | cfbb1c69d002025557cc187a932388e21e631a7e:shaders/hosiery.hlsl | UV knit、Gaussian filament、slub、wale；共用 resolve gate；舊 surface alpha 受 stretch retention 影響 | 解釋舊畫面及舊模型缺陷 |
| Microstructure reintroduction | 29f8a039ca8288391bc1c2b9d56ba0531e2d91a8 | 曾重新加入低振幅 microstructure | 歷史中間狀態 |
| Release2 coverage decoupling | f35eceb647c5f053bc6d37066c3170bb7dce9a09 | hosiery surface alpha 不再使用 solver stretch retention；舊 microstructure channels 同時被移除 | 分辨 patch-shaped alpha 與紋理問題 |
| 後續 microstructure／LOD correction | 214ee4338c5e768c046327f85976138e869d4346 及其同步文件 commits | 兩個 coherent knit harmonics + filament lane；每個 harmonic 個別 footprint filter；不再有獨立 U×157 wale channel | 解釋目前 branch 設計脈絡 |
| 目前 HOSIERY source | shaders/hosiery.hlsl，blob c44b8183ff529f38a9ae0ccc4c4467c88e3db076 | diffuse microstructure、surface alpha、anisotropic GGX 分開；stretch 不驅動 hosiery alpha | 目前 source audit 基準 |
| 目前 shadow source | shaders/hosiery_shadow.hlsl，blob 124c85b1e58ea271ad07393800d52151e0694fa9 | stretch-derived R coverage proxy 仍用於 skin-side yarn shadow | 不能與 hosiery surface alpha 混淆 |

歷史 shader 的內容只應在標示歷史版本的段落出現。本文凡使用「目前」均指本節所列目前 branch source；不得把歷史函式或已移除的 alpha 路徑直接複製到新實作。

### 2.2 Release1 screenshot 的證據能力

tests/test_tightsReflex_release1.png 是 legacy renderer 輸出，不是目標實物校準圖。它可顯示當時 renderer 產生 knit-like 周期圖樣及大尺度明暗變化；不能單獨分離 UV 週期訊號、rise chart blending、normal／tangent、GGX、surface alpha、雙面透明繪製、hem／seat attenuation、skin-side yarn shadow 和背景合成。

要確認具體一條 band 的來源，必須以固定相機、光照、背景和 geometry 做單變因 A/B render，不能只由 screenshot 推斷 shader root cause。

## 3. 目前 CPU → GPU 的真實資料流

### 3.1 Geometry：`silk_geometry_build_stocking_mesh`

[SOURCE] src/geometry.c::`silk_geometry_build_stocking_mesh`（目前約 lines 6140–6574）建立每側 hosiery surface chart：

1. 以 grid row／column 建立 normalized u,v∈[0,1]。
2. `silk_geometry_sample_tights_course` 將 u,v 映射至 course height、角度等 garment chart 資料。
3. 普通腿部區域由 `silk_geometry_sample_leg_point` 取得位置；上部 saddle／rise 由 `silk_geometry_sample_tights_support`、rise station 與 bridge 形成連續表面。
4. 儲存 rest／current positions、rest／current normals、UV、indices、rest wale direction、stretch。
5. rest_wale 由上下 row 的 rest-position 差向量正規化而來；它是 direction proxy，不是實測 wale spacing。
6. Rise bridge 會調整 surface positions 和 UV；不會生成實際 yarn centreline 或 stitch loop。

**重要結論：**一個 surface quad 不等於一個 stitch；一條 grid edge 不等於一條 yarn。Normalized $`u,v\in[0,1]`$ 不是公尺、紗線弧長或已量測的 course／wale pitch。把 u,v 乘以 shader frequency 只產生視覺週期，不會令其成為實際針織密度。

### 3.2 Patch、drag、solver 與 derived data

目前 src/stocking.c 的主要資料路徑如下：

| Function | Source 行為 | 物理可對應概念 | 不能宣稱 |
|---|---|---|---|
| `silk_stocking_build_leg_patch_internal` | 依 pick、barycentric hit、grid 範圍建立局部 nodes／neighbors／weights | 局部 kinematic loading region | patch weights 是壓力分布 |
| `silk_stocking_build_rise_patch_internal` | 建立跨 chart rise patch、stitch copies 和 neighbors | seam／chart continuity | copies 是多條 yarn |
| `silk_stocking_begin_drag_with_transform` | 設定 owner、anchor 與 body-local state | kinematic handle | pointer displacement 是外力 |
| `silk_stocking_update_drag_target` | 更新 drag target | prescribed displacement | target displacement 是 stress |
| `silk_stocking_step_leg_patch` | 更新普通腿段 nodes 的 displacement／velocity，並執行 radial／face collision correction | surface inertia、簡化 contact | 完整 membrane／shear／bending constitutive law |
| `silk_stocking_step_rise_patch` | 更新 rise nodes 和跨 chart copies | seam continuity | loop-by-loop mechanics |
| `silk_stocking_step_cpu_reference` | 固定 1/90 s step；held/release springs、coupling、damping、collision、contact deposit、release settling | legacy dynamic response baseline | 物理材料 reference |
| `silk_stocking_update_leg_strain` | 由 rest/current tangent-frame area ratio、edge ratio 和 anchor load 組合 scalar extension | local geometric extension proxy | strain tensor、stress、pore ratio |
| `silk_stocking_update_rise_strain` | 由 rise neighbor edge length ratio 和 anchor load 建立 proxy | rise edge extension proxy | measured strain |
| `silk_stocking_update_derived_data` | 暫存並重建兩個 chart normals／bounds、strain；reconcile rise seam normals；finite check 後 commit | render-derived data | fiber micro-normal 或 material stress |

e=0.65`$ 時為 245）；held/release coupling # TIGHTS Shader、紡織結構與真實材料／光學：實作規格研究

- 日期：2026-12-22
- 適用 branch：native-d3d11-dev
- 文件用途：研究、source audit、後續模型設計與實作規格；本文件不代表任何 C/HLSL 已修改或已校準。
- 固定產品目標：黑色 120D hosiery。120D 是紗線線密度規格，不是 opacity、厚度、fiber diameter 或孔隙率。
- 證據標記：[SOURCE] 程式實際行為；[PAPER] 同行審查研究支持的概念；[PROPOSAL] 尚未實作的資料／演算法規格；[UNKNOWN] 缺少目標產品量測，不能填入數值。

## 0. 使用方式與限制

本文分開回答三個問題：

1. 目前程式究竟算了甚麼？以目前 branch source 為準；歷史 shader 只用來解釋 release1 問題。
2. 這些計算與真實絲襪的關係是甚麼？只在物理意義可成立的層級作對照，不把視覺 heuristic 改稱材料定律。
3. 下一步要如何實作？提供資料欄位、座標、運算次序、ownership 和測試條件。凡需要實物資料者明確標示 unknown，不以任意常數補空缺。

本文件不是已校準的 120D 材質配方，也不是要求 runtime 每根 filament 都必須顯式建模。目標是令未來能在 fiber、yarn、loop、fabric、pixel 五個尺度間建立可追蹤的映射。

## 1. 結論

### 1.1 實機觀察的模型層級解釋

「纖維畫出來了，但看起來像褲襪表面的裝飾且難以辨認」與 release1 pre-fix shader 的資料表示一致：當時的 filament 是 UV 上的 Gaussian scalar lane，knit／slub／wale 也是 UV periodic scalar fields；它們被加入 surface pixel color，沒有生成 filament 的三維路徑、截面、側面輪廓、視差、互相遮蔽或纖維內部散射。

這是可以由 source 確認的模型限制；但單張 screenshot 不能證明每一條明暗帶的唯一成因。UV parameterization、normal／tangent、GGX、alpha blending、繪製順序、hem／seat heuristic、皮膚接收的 yarn shadow 和 lighting 都可能同時改變畫面。故本文不把「提高紋理振幅」視為已證實的修正方案。

### 1.2 後續程式應分開表示的層次

1. Fiber／filament：單絲形狀、截面、折射／吸收、表面反射、方向與鄰絲遮蔽。
2. Yarn：多根 filament 的集合、紗線外包絡、截面、排列、捻度／包覆、毛羽和紗線尺度散射。
3. Stitch／loop：連續 yarn 的 loop path、course／wale、線圈交疊、孔隙與接觸。
4. Fabric／garment：針織布面伸長、剪切、彎曲、局部覆蓋、皺褶、皮膚接觸及透射。
5. Pixel／view：投影、pixel footprint、可見性、filtering、反射／透射與背景合成。

目前 native geometry 是 hosiery surface mesh，不是 yarn graph；目前 GGX 是 fabric surface tangent frame 的 microfacet lobe，不是 filament BCSDF；目前 shadow target 是皮膚接收紗線陰影的代理資源，不是 hosiery 的 fiber texture。

### 1.3 實作原則

- 用可量測的物理材料座標和 stitch／yarn topology 定義微結構，不把 normalized UV frequency 當成針數。
- 幾何、力學、光學、coverage／transmission、skin-side shadow 各有獨立資料與 owner。
- 先建立離線／小型 patch 的 yarn／loop reference，再比較 runtime shell、explicit yarn geometry 與 statistical fiber-scattering 路線。
- 120D 只轉成 yarn linear density；沒有 yarn construction、filament count、截面和針織資料時，相關欄位必須維持 unknown。
- 目前 legacy solver 和 shader 可保留 A/B baseline。不能因 function 名稱含 reference，就把 HTML-derived solver 當成物理真值。

## 2. Source provenance：歷史版本與目前 branch 必須分開

### 2.1 版本表

| 版本 | Source | 微結構／coverage 行為 | 解讀用途 |
|---|---|---|---|
| Release1 pre-fix | cfbb1c69d002025557cc187a932388e21e631a7e:shaders/hosiery.hlsl | UV knit、Gaussian filament、slub、wale；共用 resolve gate；舊 surface alpha 受 stretch retention 影響 | 解釋舊畫面及舊模型缺陷 |
| Microstructure reintroduction | 29f8a039ca8288391bc1c2b9d56ba0531e2d91a8 | 曾重新加入低振幅 microstructure | 歷史中間狀態 |
| Release2 coverage decoupling | f35eceb647c5f053bc6d37066c3170bb7dce9a09 | hosiery surface alpha 不再使用 solver stretch retention；舊 microstructure channels 同時被移除 | 分辨 patch-shaped alpha 與紋理問題 |
| 後續 microstructure／LOD correction | 214ee4338c5e768c046327f85976138e869d4346 及其同步文件 commits | 兩個 coherent knit harmonics + filament lane；每個 harmonic 個別 footprint filter；不再有獨立 U×157 wale channel | 解釋目前 branch 設計脈絡 |
| 目前 HOSIERY source | shaders/hosiery.hlsl，blob c44b8183ff529f38a9ae0ccc4c4467c88e3db076 | diffuse microstructure、surface alpha、anisotropic GGX 分開；stretch 不驅動 hosiery alpha | 目前 source audit 基準 |
| 目前 shadow source | shaders/hosiery_shadow.hlsl，blob 124c85b1e58ea271ad07393800d52151e0694fa9 | stretch-derived R coverage proxy 仍用於 skin-side yarn shadow | 不能與 hosiery surface alpha 混淆 |

歷史 shader 的內容只應在標示歷史版本的段落出現。本文凡使用「目前」均指本節所列目前 branch source；不得把歷史函式或已移除的 alpha 路徑直接複製到新實作。

### 2.2 Release1 screenshot 的證據能力

tests/test_tightsReflex_release1.png 是 legacy renderer 輸出，不是目標實物校準圖。它可顯示當時 renderer 產生 knit-like 周期圖樣及大尺度明暗變化；不能單獨分離 UV 週期訊號、rise chart blending、normal／tangent、GGX、surface alpha、雙面透明繪製、hem／seat attenuation、skin-side yarn shadow 和背景合成。

要確認具體一條 band 的來源，必須以固定相機、光照、背景和 geometry 做單變因 A/B render，不能只由 screenshot 推斷 shader root cause。

## 3. 目前 CPU → GPU 的真實資料流

### 3.1 Geometry：`silk_geometry_build_stocking_mesh`

[SOURCE] src/geometry.c::`silk_geometry_build_stocking_mesh`（目前約 lines 6140–6574）建立每側 hosiery surface chart：

1. 以 grid row／column 建立 normalized u,v∈[0,1]。
2. `silk_geometry_sample_tights_course` 將 u,v 映射至 course height、角度等 garment chart 資料。
3. 普通腿部區域由 `silk_geometry_sample_leg_point` 取得位置；上部 saddle／rise 由 `silk_geometry_sample_tights_support`、rise station 與 bridge 形成連續表面。
4. 儲存 rest／current positions、rest／current normals、UV、indices、rest wale direction、stretch。
5. rest_wale 由上下 row 的 rest-position 差向量正規化而來；它是 direction proxy，不是實測 wale spacing。
6. Rise bridge 會調整 surface positions 和 UV；不會生成實際 yarn centreline 或 stitch loop。

**重要結論：**一個 surface quad 不等於一個 stitch；一條 grid edge 不等於一條 yarn。Normalized $`u,v\in[0,1]`$ 不是公尺、紗線弧長或已量測的 course／wale pitch。把 u,v 乘以 shader frequency 只產生視覺週期，不會令其成為實際針織密度。

### 3.2 Patch、drag、solver 與 derived data

目前 src/stocking.c 的主要資料路徑如下：

| Function | Source 行為 | 物理可對應概念 | 不能宣稱 |
|---|---|---|---|
| `silk_stocking_build_leg_patch_internal` | 依 pick、barycentric hit、grid 範圍建立局部 nodes／neighbors／weights | 局部 kinematic loading region | patch weights 是壓力分布 |
| `silk_stocking_build_rise_patch_internal` | 建立跨 chart rise patch、stitch copies 和 neighbors | seam／chart continuity | copies 是多條 yarn |
| `silk_stocking_begin_drag_with_transform` | 設定 owner、anchor 與 body-local state | kinematic handle | pointer displacement 是外力 |
| `silk_stocking_update_drag_target` | 更新 drag target | prescribed displacement | target displacement 是 stress |
| `silk_stocking_step_leg_patch` | 更新普通腿段 nodes 的 displacement／velocity，並執行 radial／face collision correction | surface inertia、簡化 contact | 完整 membrane／shear／bending constitutive law |
| `silk_stocking_step_rise_patch` | 更新 rise nodes 和跨 chart copies | seam continuity | loop-by-loop mechanics |
| `silk_stocking_step_cpu_reference` | 固定 1/90 s step；held/release springs、coupling、damping、collision、contact deposit、release settling | legacy dynamic response baseline | 物理材料 reference |
| `silk_stocking_update_leg_strain` | 由 rest/current tangent-frame area ratio、edge ratio 和 anchor load 組合 scalar extension | local geometric extension proxy | strain tensor、stress、pore ratio |
| `silk_stocking_update_rise_strain` | 由 rise neighbor edge length ratio 和 anchor load 建立 proxy | rise edge extension proxy | measured strain |
| `silk_stocking_update_derived_data` | 暫存並重建兩個 chart normals／bounds、strain；reconcile rise seam normals；finite check 後 commit | render-derived data | fiber micro-normal 或 material stress |

c=70/110`$；held damping # TIGHTS Shader、紡織結構與真實材料／光學：實作規格研究

- 日期：2026-12-22
- 適用 branch：native-d3d11-dev
- 文件用途：研究、source audit、後續模型設計與實作規格；本文件不代表任何 C/HLSL 已修改或已校準。
- 固定產品目標：黑色 120D hosiery。120D 是紗線線密度規格，不是 opacity、厚度、fiber diameter 或孔隙率。
- 證據標記：[SOURCE] 程式實際行為；[PAPER] 同行審查研究支持的概念；[PROPOSAL] 尚未實作的資料／演算法規格；[UNKNOWN] 缺少目標產品量測，不能填入數值。

## 0. 使用方式與限制

本文分開回答三個問題：

1. 目前程式究竟算了甚麼？以目前 branch source 為準；歷史 shader 只用來解釋 release1 問題。
2. 這些計算與真實絲襪的關係是甚麼？只在物理意義可成立的層級作對照，不把視覺 heuristic 改稱材料定律。
3. 下一步要如何實作？提供資料欄位、座標、運算次序、ownership 和測試條件。凡需要實物資料者明確標示 unknown，不以任意常數補空缺。

本文件不是已校準的 120D 材質配方，也不是要求 runtime 每根 filament 都必須顯式建模。目標是令未來能在 fiber、yarn、loop、fabric、pixel 五個尺度間建立可追蹤的映射。

## 1. 結論

### 1.1 實機觀察的模型層級解釋

「纖維畫出來了，但看起來像褲襪表面的裝飾且難以辨認」與 release1 pre-fix shader 的資料表示一致：當時的 filament 是 UV 上的 Gaussian scalar lane，knit／slub／wale 也是 UV periodic scalar fields；它們被加入 surface pixel color，沒有生成 filament 的三維路徑、截面、側面輪廓、視差、互相遮蔽或纖維內部散射。

這是可以由 source 確認的模型限制；但單張 screenshot 不能證明每一條明暗帶的唯一成因。UV parameterization、normal／tangent、GGX、alpha blending、繪製順序、hem／seat heuristic、皮膚接收的 yarn shadow 和 lighting 都可能同時改變畫面。故本文不把「提高紋理振幅」視為已證實的修正方案。

### 1.2 後續程式應分開表示的層次

1. Fiber／filament：單絲形狀、截面、折射／吸收、表面反射、方向與鄰絲遮蔽。
2. Yarn：多根 filament 的集合、紗線外包絡、截面、排列、捻度／包覆、毛羽和紗線尺度散射。
3. Stitch／loop：連續 yarn 的 loop path、course／wale、線圈交疊、孔隙與接觸。
4. Fabric／garment：針織布面伸長、剪切、彎曲、局部覆蓋、皺褶、皮膚接觸及透射。
5. Pixel／view：投影、pixel footprint、可見性、filtering、反射／透射與背景合成。

目前 native geometry 是 hosiery surface mesh，不是 yarn graph；目前 GGX 是 fabric surface tangent frame 的 microfacet lobe，不是 filament BCSDF；目前 shadow target 是皮膚接收紗線陰影的代理資源，不是 hosiery 的 fiber texture。

### 1.3 實作原則

- 用可量測的物理材料座標和 stitch／yarn topology 定義微結構，不把 normalized UV frequency 當成針數。
- 幾何、力學、光學、coverage／transmission、skin-side shadow 各有獨立資料與 owner。
- 先建立離線／小型 patch 的 yarn／loop reference，再比較 runtime shell、explicit yarn geometry 與 statistical fiber-scattering 路線。
- 120D 只轉成 yarn linear density；沒有 yarn construction、filament count、截面和針織資料時，相關欄位必須維持 unknown。
- 目前 legacy solver 和 shader 可保留 A/B baseline。不能因 function 名稱含 reference，就把 HTML-derived solver 當成物理真值。

## 2. Source provenance：歷史版本與目前 branch 必須分開

### 2.1 版本表

| 版本 | Source | 微結構／coverage 行為 | 解讀用途 |
|---|---|---|---|
| Release1 pre-fix | cfbb1c69d002025557cc187a932388e21e631a7e:shaders/hosiery.hlsl | UV knit、Gaussian filament、slub、wale；共用 resolve gate；舊 surface alpha 受 stretch retention 影響 | 解釋舊畫面及舊模型缺陷 |
| Microstructure reintroduction | 29f8a039ca8288391bc1c2b9d56ba0531e2d91a8 | 曾重新加入低振幅 microstructure | 歷史中間狀態 |
| Release2 coverage decoupling | f35eceb647c5f053bc6d37066c3170bb7dce9a09 | hosiery surface alpha 不再使用 solver stretch retention；舊 microstructure channels 同時被移除 | 分辨 patch-shaped alpha 與紋理問題 |
| 後續 microstructure／LOD correction | 214ee4338c5e768c046327f85976138e869d4346 及其同步文件 commits | 兩個 coherent knit harmonics + filament lane；每個 harmonic 個別 footprint filter；不再有獨立 U×157 wale channel | 解釋目前 branch 設計脈絡 |
| 目前 HOSIERY source | shaders/hosiery.hlsl，blob c44b8183ff529f38a9ae0ccc4c4467c88e3db076 | diffuse microstructure、surface alpha、anisotropic GGX 分開；stretch 不驅動 hosiery alpha | 目前 source audit 基準 |
| 目前 shadow source | shaders/hosiery_shadow.hlsl，blob 124c85b1e58ea271ad07393800d52151e0694fa9 | stretch-derived R coverage proxy 仍用於 skin-side yarn shadow | 不能與 hosiery surface alpha 混淆 |

歷史 shader 的內容只應在標示歷史版本的段落出現。本文凡使用「目前」均指本節所列目前 branch source；不得把歷史函式或已移除的 alpha 路徑直接複製到新實作。

### 2.2 Release1 screenshot 的證據能力

tests/test_tightsReflex_release1.png 是 legacy renderer 輸出，不是目標實物校準圖。它可顯示當時 renderer 產生 knit-like 周期圖樣及大尺度明暗變化；不能單獨分離 UV 週期訊號、rise chart blending、normal／tangent、GGX、surface alpha、雙面透明繪製、hem／seat attenuation、skin-side yarn shadow 和背景合成。

要確認具體一條 band 的來源，必須以固定相機、光照、背景和 geometry 做單變因 A/B render，不能只由 screenshot 推斷 shader root cause。

## 3. 目前 CPU → GPU 的真實資料流

### 3.1 Geometry：`silk_geometry_build_stocking_mesh`

[SOURCE] src/geometry.c::`silk_geometry_build_stocking_mesh`（目前約 lines 6140–6574）建立每側 hosiery surface chart：

1. 以 grid row／column 建立 normalized u,v∈[0,1]。
2. `silk_geometry_sample_tights_course` 將 u,v 映射至 course height、角度等 garment chart 資料。
3. 普通腿部區域由 `silk_geometry_sample_leg_point` 取得位置；上部 saddle／rise 由 `silk_geometry_sample_tights_support`、rise station 與 bridge 形成連續表面。
4. 儲存 rest／current positions、rest／current normals、UV、indices、rest wale direction、stretch。
5. rest_wale 由上下 row 的 rest-position 差向量正規化而來；它是 direction proxy，不是實測 wale spacing。
6. Rise bridge 會調整 surface positions 和 UV；不會生成實際 yarn centreline 或 stitch loop。

**重要結論：**一個 surface quad 不等於一個 stitch；一條 grid edge 不等於一條 yarn。Normalized $`u,v\in[0,1]`$ 不是公尺、紗線弧長或已量測的 course／wale pitch。把 u,v 乘以 shader frequency 只產生視覺週期，不會令其成為實際針織密度。

### 3.2 Patch、drag、solver 與 derived data

目前 src/stocking.c 的主要資料路徑如下：

| Function | Source 行為 | 物理可對應概念 | 不能宣稱 |
|---|---|---|---|
| `silk_stocking_build_leg_patch_internal` | 依 pick、barycentric hit、grid 範圍建立局部 nodes／neighbors／weights | 局部 kinematic loading region | patch weights 是壓力分布 |
| `silk_stocking_build_rise_patch_internal` | 建立跨 chart rise patch、stitch copies 和 neighbors | seam／chart continuity | copies 是多條 yarn |
| `silk_stocking_begin_drag_with_transform` | 設定 owner、anchor 與 body-local state | kinematic handle | pointer displacement 是外力 |
| `silk_stocking_update_drag_target` | 更新 drag target | prescribed displacement | target displacement 是 stress |
| `silk_stocking_step_leg_patch` | 更新普通腿段 nodes 的 displacement／velocity，並執行 radial／face collision correction | surface inertia、簡化 contact | 完整 membrane／shear／bending constitutive law |
| `silk_stocking_step_rise_patch` | 更新 rise nodes 和跨 chart copies | seam continuity | loop-by-loop mechanics |
| `silk_stocking_step_cpu_reference` | 固定 1/90 s step；held/release springs、coupling、damping、collision、contact deposit、release settling | legacy dynamic response baseline | 物理材料 reference |
| `silk_stocking_update_leg_strain` | 由 rest/current tangent-frame area ratio、edge ratio 和 anchor load 組合 scalar extension | local geometric extension proxy | strain tensor、stress、pore ratio |
| `silk_stocking_update_rise_strain` | 由 rise neighbor edge length ratio 和 anchor load 建立 proxy | rise edge extension proxy | measured strain |
| `silk_stocking_update_derived_data` | 暫存並重建兩個 chart normals／bounds、strain；reconcile rise seam normals；finite check 後 commit | render-derived data | fiber micro-normal 或 material stress |

d=34`$。Release damping 依 patch 類型分支：rise 為 # TIGHTS Shader、紡織結構與真實材料／光學：實作規格研究

- 日期：2026-12-22
- 適用 branch：native-d3d11-dev
- 文件用途：研究、source audit、後續模型設計與實作規格；本文件不代表任何 C/HLSL 已修改或已校準。
- 固定產品目標：黑色 120D hosiery。120D 是紗線線密度規格，不是 opacity、厚度、fiber diameter 或孔隙率。
- 證據標記：[SOURCE] 程式實際行為；[PAPER] 同行審查研究支持的概念；[PROPOSAL] 尚未實作的資料／演算法規格；[UNKNOWN] 缺少目標產品量測，不能填入數值。

## 0. 使用方式與限制

本文分開回答三個問題：

1. 目前程式究竟算了甚麼？以目前 branch source 為準；歷史 shader 只用來解釋 release1 問題。
2. 這些計算與真實絲襪的關係是甚麼？只在物理意義可成立的層級作對照，不把視覺 heuristic 改稱材料定律。
3. 下一步要如何實作？提供資料欄位、座標、運算次序、ownership 和測試條件。凡需要實物資料者明確標示 unknown，不以任意常數補空缺。

本文件不是已校準的 120D 材質配方，也不是要求 runtime 每根 filament 都必須顯式建模。目標是令未來能在 fiber、yarn、loop、fabric、pixel 五個尺度間建立可追蹤的映射。

## 1. 結論

### 1.1 實機觀察的模型層級解釋

「纖維畫出來了，但看起來像褲襪表面的裝飾且難以辨認」與 release1 pre-fix shader 的資料表示一致：當時的 filament 是 UV 上的 Gaussian scalar lane，knit／slub／wale 也是 UV periodic scalar fields；它們被加入 surface pixel color，沒有生成 filament 的三維路徑、截面、側面輪廓、視差、互相遮蔽或纖維內部散射。

這是可以由 source 確認的模型限制；但單張 screenshot 不能證明每一條明暗帶的唯一成因。UV parameterization、normal／tangent、GGX、alpha blending、繪製順序、hem／seat heuristic、皮膚接收的 yarn shadow 和 lighting 都可能同時改變畫面。故本文不把「提高紋理振幅」視為已證實的修正方案。

### 1.2 後續程式應分開表示的層次

1. Fiber／filament：單絲形狀、截面、折射／吸收、表面反射、方向與鄰絲遮蔽。
2. Yarn：多根 filament 的集合、紗線外包絡、截面、排列、捻度／包覆、毛羽和紗線尺度散射。
3. Stitch／loop：連續 yarn 的 loop path、course／wale、線圈交疊、孔隙與接觸。
4. Fabric／garment：針織布面伸長、剪切、彎曲、局部覆蓋、皺褶、皮膚接觸及透射。
5. Pixel／view：投影、pixel footprint、可見性、filtering、反射／透射與背景合成。

目前 native geometry 是 hosiery surface mesh，不是 yarn graph；目前 GGX 是 fabric surface tangent frame 的 microfacet lobe，不是 filament BCSDF；目前 shadow target 是皮膚接收紗線陰影的代理資源，不是 hosiery 的 fiber texture。

### 1.3 實作原則

- 用可量測的物理材料座標和 stitch／yarn topology 定義微結構，不把 normalized UV frequency 當成針數。
- 幾何、力學、光學、coverage／transmission、skin-side shadow 各有獨立資料與 owner。
- 先建立離線／小型 patch 的 yarn／loop reference，再比較 runtime shell、explicit yarn geometry 與 statistical fiber-scattering 路線。
- 120D 只轉成 yarn linear density；沒有 yarn construction、filament count、截面和針織資料時，相關欄位必須維持 unknown。
- 目前 legacy solver 和 shader 可保留 A/B baseline。不能因 function 名稱含 reference，就把 HTML-derived solver 當成物理真值。

## 2. Source provenance：歷史版本與目前 branch 必須分開

### 2.1 版本表

| 版本 | Source | 微結構／coverage 行為 | 解讀用途 |
|---|---|---|---|
| Release1 pre-fix | cfbb1c69d002025557cc187a932388e21e631a7e:shaders/hosiery.hlsl | UV knit、Gaussian filament、slub、wale；共用 resolve gate；舊 surface alpha 受 stretch retention 影響 | 解釋舊畫面及舊模型缺陷 |
| Microstructure reintroduction | 29f8a039ca8288391bc1c2b9d56ba0531e2d91a8 | 曾重新加入低振幅 microstructure | 歷史中間狀態 |
| Release2 coverage decoupling | f35eceb647c5f053bc6d37066c3170bb7dce9a09 | hosiery surface alpha 不再使用 solver stretch retention；舊 microstructure channels 同時被移除 | 分辨 patch-shaped alpha 與紋理問題 |
| 後續 microstructure／LOD correction | 214ee4338c5e768c046327f85976138e869d4346 及其同步文件 commits | 兩個 coherent knit harmonics + filament lane；每個 harmonic 個別 footprint filter；不再有獨立 U×157 wale channel | 解釋目前 branch 設計脈絡 |
| 目前 HOSIERY source | shaders/hosiery.hlsl，blob c44b8183ff529f38a9ae0ccc4c4467c88e3db076 | diffuse microstructure、surface alpha、anisotropic GGX 分開；stretch 不驅動 hosiery alpha | 目前 source audit 基準 |
| 目前 shadow source | shaders/hosiery_shadow.hlsl，blob 124c85b1e58ea271ad07393800d52151e0694fa9 | stretch-derived R coverage proxy 仍用於 skin-side yarn shadow | 不能與 hosiery surface alpha 混淆 |

歷史 shader 的內容只應在標示歷史版本的段落出現。本文凡使用「目前」均指本節所列目前 branch source；不得把歷史函式或已移除的 alpha 路徑直接複製到新實作。

### 2.2 Release1 screenshot 的證據能力

tests/test_tightsReflex_release1.png 是 legacy renderer 輸出，不是目標實物校準圖。它可顯示當時 renderer 產生 knit-like 周期圖樣及大尺度明暗變化；不能單獨分離 UV 週期訊號、rise chart blending、normal／tangent、GGX、surface alpha、雙面透明繪製、hem／seat attenuation、skin-side yarn shadow 和背景合成。

要確認具體一條 band 的來源，必須以固定相機、光照、背景和 geometry 做單變因 A/B render，不能只由 screenshot 推斷 shader root cause。

## 3. 目前 CPU → GPU 的真實資料流

### 3.1 Geometry：`silk_geometry_build_stocking_mesh`

[SOURCE] src/geometry.c::`silk_geometry_build_stocking_mesh`（目前約 lines 6140–6574）建立每側 hosiery surface chart：

1. 以 grid row／column 建立 normalized u,v∈[0,1]。
2. `silk_geometry_sample_tights_course` 將 u,v 映射至 course height、角度等 garment chart 資料。
3. 普通腿部區域由 `silk_geometry_sample_leg_point` 取得位置；上部 saddle／rise 由 `silk_geometry_sample_tights_support`、rise station 與 bridge 形成連續表面。
4. 儲存 rest／current positions、rest／current normals、UV、indices、rest wale direction、stretch。
5. rest_wale 由上下 row 的 rest-position 差向量正規化而來；它是 direction proxy，不是實測 wale spacing。
6. Rise bridge 會調整 surface positions 和 UV；不會生成實際 yarn centreline 或 stitch loop。

**重要結論：**一個 surface quad 不等於一個 stitch；一條 grid edge 不等於一條 yarn。Normalized $`u,v\in[0,1]`$ 不是公尺、紗線弧長或已量測的 course／wale pitch。把 u,v 乘以 shader frequency 只產生視覺週期，不會令其成為實際針織密度。

### 3.2 Patch、drag、solver 與 derived data

目前 src/stocking.c 的主要資料路徑如下：

| Function | Source 行為 | 物理可對應概念 | 不能宣稱 |
|---|---|---|---|
| `silk_stocking_build_leg_patch_internal` | 依 pick、barycentric hit、grid 範圍建立局部 nodes／neighbors／weights | 局部 kinematic loading region | patch weights 是壓力分布 |
| `silk_stocking_build_rise_patch_internal` | 建立跨 chart rise patch、stitch copies 和 neighbors | seam／chart continuity | copies 是多條 yarn |
| `silk_stocking_begin_drag_with_transform` | 設定 owner、anchor 與 body-local state | kinematic handle | pointer displacement 是外力 |
| `silk_stocking_update_drag_target` | 更新 drag target | prescribed displacement | target displacement 是 stress |
| `silk_stocking_step_leg_patch` | 更新普通腿段 nodes 的 displacement／velocity，並執行 radial／face collision correction | surface inertia、簡化 contact | 完整 membrane／shear／bending constitutive law |
| `silk_stocking_step_rise_patch` | 更新 rise nodes 和跨 chart copies | seam continuity | loop-by-loop mechanics |
| `silk_stocking_step_cpu_reference` | 固定 1/90 s step；held/release springs、coupling、damping、collision、contact deposit、release settling | legacy dynamic response baseline | 物理材料 reference |
| `silk_stocking_update_leg_strain` | 由 rest/current tangent-frame area ratio、edge ratio 和 anchor load 組合 scalar extension | local geometric extension proxy | strain tensor、stress、pore ratio |
| `silk_stocking_update_rise_strain` | 由 rise neighbor edge length ratio 和 anchor load 建立 proxy | rise edge extension proxy | measured strain |
| `silk_stocking_update_derived_data` | 暫存並重建兩個 chart normals／bounds、strain；reconcile rise seam normals；finite check 後 commit | render-derived data | fiber micro-normal 或 material stress |

d=2\sqrt{k}`$，leg 為 # TIGHTS Shader、紡織結構與真實材料／光學：實作規格研究

- 日期：2026-12-22
- 適用 branch：native-d3d11-dev
- 文件用途：研究、source audit、後續模型設計與實作規格；本文件不代表任何 C/HLSL 已修改或已校準。
- 固定產品目標：黑色 120D hosiery。120D 是紗線線密度規格，不是 opacity、厚度、fiber diameter 或孔隙率。
- 證據標記：[SOURCE] 程式實際行為；[PAPER] 同行審查研究支持的概念；[PROPOSAL] 尚未實作的資料／演算法規格；[UNKNOWN] 缺少目標產品量測，不能填入數值。

## 0. 使用方式與限制

本文分開回答三個問題：

1. 目前程式究竟算了甚麼？以目前 branch source 為準；歷史 shader 只用來解釋 release1 問題。
2. 這些計算與真實絲襪的關係是甚麼？只在物理意義可成立的層級作對照，不把視覺 heuristic 改稱材料定律。
3. 下一步要如何實作？提供資料欄位、座標、運算次序、ownership 和測試條件。凡需要實物資料者明確標示 unknown，不以任意常數補空缺。

本文件不是已校準的 120D 材質配方，也不是要求 runtime 每根 filament 都必須顯式建模。目標是令未來能在 fiber、yarn、loop、fabric、pixel 五個尺度間建立可追蹤的映射。

## 1. 結論

### 1.1 實機觀察的模型層級解釋

「纖維畫出來了，但看起來像褲襪表面的裝飾且難以辨認」與 release1 pre-fix shader 的資料表示一致：當時的 filament 是 UV 上的 Gaussian scalar lane，knit／slub／wale 也是 UV periodic scalar fields；它們被加入 surface pixel color，沒有生成 filament 的三維路徑、截面、側面輪廓、視差、互相遮蔽或纖維內部散射。

這是可以由 source 確認的模型限制；但單張 screenshot 不能證明每一條明暗帶的唯一成因。UV parameterization、normal／tangent、GGX、alpha blending、繪製順序、hem／seat heuristic、皮膚接收的 yarn shadow 和 lighting 都可能同時改變畫面。故本文不把「提高紋理振幅」視為已證實的修正方案。

### 1.2 後續程式應分開表示的層次

1. Fiber／filament：單絲形狀、截面、折射／吸收、表面反射、方向與鄰絲遮蔽。
2. Yarn：多根 filament 的集合、紗線外包絡、截面、排列、捻度／包覆、毛羽和紗線尺度散射。
3. Stitch／loop：連續 yarn 的 loop path、course／wale、線圈交疊、孔隙與接觸。
4. Fabric／garment：針織布面伸長、剪切、彎曲、局部覆蓋、皺褶、皮膚接觸及透射。
5. Pixel／view：投影、pixel footprint、可見性、filtering、反射／透射與背景合成。

目前 native geometry 是 hosiery surface mesh，不是 yarn graph；目前 GGX 是 fabric surface tangent frame 的 microfacet lobe，不是 filament BCSDF；目前 shadow target 是皮膚接收紗線陰影的代理資源，不是 hosiery 的 fiber texture。

### 1.3 實作原則

- 用可量測的物理材料座標和 stitch／yarn topology 定義微結構，不把 normalized UV frequency 當成針數。
- 幾何、力學、光學、coverage／transmission、skin-side shadow 各有獨立資料與 owner。
- 先建立離線／小型 patch 的 yarn／loop reference，再比較 runtime shell、explicit yarn geometry 與 statistical fiber-scattering 路線。
- 120D 只轉成 yarn linear density；沒有 yarn construction、filament count、截面和針織資料時，相關欄位必須維持 unknown。
- 目前 legacy solver 和 shader 可保留 A/B baseline。不能因 function 名稱含 reference，就把 HTML-derived solver 當成物理真值。

## 2. Source provenance：歷史版本與目前 branch 必須分開

### 2.1 版本表

| 版本 | Source | 微結構／coverage 行為 | 解讀用途 |
|---|---|---|---|
| Release1 pre-fix | cfbb1c69d002025557cc187a932388e21e631a7e:shaders/hosiery.hlsl | UV knit、Gaussian filament、slub、wale；共用 resolve gate；舊 surface alpha 受 stretch retention 影響 | 解釋舊畫面及舊模型缺陷 |
| Microstructure reintroduction | 29f8a039ca8288391bc1c2b9d56ba0531e2d91a8 | 曾重新加入低振幅 microstructure | 歷史中間狀態 |
| Release2 coverage decoupling | f35eceb647c5f053bc6d37066c3170bb7dce9a09 | hosiery surface alpha 不再使用 solver stretch retention；舊 microstructure channels 同時被移除 | 分辨 patch-shaped alpha 與紋理問題 |
| 後續 microstructure／LOD correction | 214ee4338c5e768c046327f85976138e869d4346 及其同步文件 commits | 兩個 coherent knit harmonics + filament lane；每個 harmonic 個別 footprint filter；不再有獨立 U×157 wale channel | 解釋目前 branch 設計脈絡 |
| 目前 HOSIERY source | shaders/hosiery.hlsl，blob c44b8183ff529f38a9ae0ccc4c4467c88e3db076 | diffuse microstructure、surface alpha、anisotropic GGX 分開；stretch 不驅動 hosiery alpha | 目前 source audit 基準 |
| 目前 shadow source | shaders/hosiery_shadow.hlsl，blob 124c85b1e58ea271ad07393800d52151e0694fa9 | stretch-derived R coverage proxy 仍用於 skin-side yarn shadow | 不能與 hosiery surface alpha 混淆 |

歷史 shader 的內容只應在標示歷史版本的段落出現。本文凡使用「目前」均指本節所列目前 branch source；不得把歷史函式或已移除的 alpha 路徑直接複製到新實作。

### 2.2 Release1 screenshot 的證據能力

tests/test_tightsReflex_release1.png 是 legacy renderer 輸出，不是目標實物校準圖。它可顯示當時 renderer 產生 knit-like 周期圖樣及大尺度明暗變化；不能單獨分離 UV 週期訊號、rise chart blending、normal／tangent、GGX、surface alpha、雙面透明繪製、hem／seat attenuation、skin-side yarn shadow 和背景合成。

要確認具體一條 band 的來源，必須以固定相機、光照、背景和 geometry 做單變因 A/B render，不能只由 screenshot 推斷 shader root cause。

## 3. 目前 CPU → GPU 的真實資料流

### 3.1 Geometry：`silk_geometry_build_stocking_mesh`

[SOURCE] src/geometry.c::`silk_geometry_build_stocking_mesh`（目前約 lines 6140–6574）建立每側 hosiery surface chart：

1. 以 grid row／column 建立 normalized u,v∈[0,1]。
2. `silk_geometry_sample_tights_course` 將 u,v 映射至 course height、角度等 garment chart 資料。
3. 普通腿部區域由 `silk_geometry_sample_leg_point` 取得位置；上部 saddle／rise 由 `silk_geometry_sample_tights_support`、rise station 與 bridge 形成連續表面。
4. 儲存 rest／current positions、rest／current normals、UV、indices、rest wale direction、stretch。
5. rest_wale 由上下 row 的 rest-position 差向量正規化而來；它是 direction proxy，不是實測 wale spacing。
6. Rise bridge 會調整 surface positions 和 UV；不會生成實際 yarn centreline 或 stitch loop。

**重要結論：**一個 surface quad 不等於一個 stitch；一條 grid edge 不等於一條 yarn。Normalized $`u,v\in[0,1]`$ 不是公尺、紗線弧長或已量測的 course／wale pitch。把 u,v 乘以 shader frequency 只產生視覺週期，不會令其成為實際針織密度。

### 3.2 Patch、drag、solver 與 derived data

目前 src/stocking.c 的主要資料路徑如下：

| Function | Source 行為 | 物理可對應概念 | 不能宣稱 |
|---|---|---|---|
| `silk_stocking_build_leg_patch_internal` | 依 pick、barycentric hit、grid 範圍建立局部 nodes／neighbors／weights | 局部 kinematic loading region | patch weights 是壓力分布 |
| `silk_stocking_build_rise_patch_internal` | 建立跨 chart rise patch、stitch copies 和 neighbors | seam／chart continuity | copies 是多條 yarn |
| `silk_stocking_begin_drag_with_transform` | 設定 owner、anchor 與 body-local state | kinematic handle | pointer displacement 是外力 |
| `silk_stocking_update_drag_target` | 更新 drag target | prescribed displacement | target displacement 是 stress |
| `silk_stocking_step_leg_patch` | 更新普通腿段 nodes 的 displacement／velocity，並執行 radial／face collision correction | surface inertia、簡化 contact | 完整 membrane／shear／bending constitutive law |
| `silk_stocking_step_rise_patch` | 更新 rise nodes 和跨 chart copies | seam continuity | loop-by-loop mechanics |
| `silk_stocking_step_cpu_reference` | 固定 1/90 s step；held/release springs、coupling、damping、collision、contact deposit、release settling | legacy dynamic response baseline | 物理材料 reference |
| `silk_stocking_update_leg_strain` | 由 rest/current tangent-frame area ratio、edge ratio 和 anchor load 組合 scalar extension | local geometric extension proxy | strain tensor、stress、pore ratio |
| `silk_stocking_update_rise_strain` | 由 rise neighbor edge length ratio 和 anchor load 建立 proxy | rise edge extension proxy | measured strain |
| `silk_stocking_update_derived_data` | 暫存並重建兩個 chart normals／bounds、strain；reconcile rise seam normals；finite check 後 commit | render-derived data | fiber micro-normal 或 material stress |

d=11.5+3(1-e)`$（# TIGHTS Shader、紡織結構與真實材料／光學：實作規格研究

- 日期：2026-12-22
- 適用 branch：native-d3d11-dev
- 文件用途：研究、source audit、後續模型設計與實作規格；本文件不代表任何 C/HLSL 已修改或已校準。
- 固定產品目標：黑色 120D hosiery。120D 是紗線線密度規格，不是 opacity、厚度、fiber diameter 或孔隙率。
- 證據標記：[SOURCE] 程式實際行為；[PAPER] 同行審查研究支持的概念；[PROPOSAL] 尚未實作的資料／演算法規格；[UNKNOWN] 缺少目標產品量測，不能填入數值。

## 0. 使用方式與限制

本文分開回答三個問題：

1. 目前程式究竟算了甚麼？以目前 branch source 為準；歷史 shader 只用來解釋 release1 問題。
2. 這些計算與真實絲襪的關係是甚麼？只在物理意義可成立的層級作對照，不把視覺 heuristic 改稱材料定律。
3. 下一步要如何實作？提供資料欄位、座標、運算次序、ownership 和測試條件。凡需要實物資料者明確標示 unknown，不以任意常數補空缺。

本文件不是已校準的 120D 材質配方，也不是要求 runtime 每根 filament 都必須顯式建模。目標是令未來能在 fiber、yarn、loop、fabric、pixel 五個尺度間建立可追蹤的映射。

## 1. 結論

### 1.1 實機觀察的模型層級解釋

「纖維畫出來了，但看起來像褲襪表面的裝飾且難以辨認」與 release1 pre-fix shader 的資料表示一致：當時的 filament 是 UV 上的 Gaussian scalar lane，knit／slub／wale 也是 UV periodic scalar fields；它們被加入 surface pixel color，沒有生成 filament 的三維路徑、截面、側面輪廓、視差、互相遮蔽或纖維內部散射。

這是可以由 source 確認的模型限制；但單張 screenshot 不能證明每一條明暗帶的唯一成因。UV parameterization、normal／tangent、GGX、alpha blending、繪製順序、hem／seat heuristic、皮膚接收的 yarn shadow 和 lighting 都可能同時改變畫面。故本文不把「提高紋理振幅」視為已證實的修正方案。

### 1.2 後續程式應分開表示的層次

1. Fiber／filament：單絲形狀、截面、折射／吸收、表面反射、方向與鄰絲遮蔽。
2. Yarn：多根 filament 的集合、紗線外包絡、截面、排列、捻度／包覆、毛羽和紗線尺度散射。
3. Stitch／loop：連續 yarn 的 loop path、course／wale、線圈交疊、孔隙與接觸。
4. Fabric／garment：針織布面伸長、剪切、彎曲、局部覆蓋、皺褶、皮膚接觸及透射。
5. Pixel／view：投影、pixel footprint、可見性、filtering、反射／透射與背景合成。

目前 native geometry 是 hosiery surface mesh，不是 yarn graph；目前 GGX 是 fabric surface tangent frame 的 microfacet lobe，不是 filament BCSDF；目前 shadow target 是皮膚接收紗線陰影的代理資源，不是 hosiery 的 fiber texture。

### 1.3 實作原則

- 用可量測的物理材料座標和 stitch／yarn topology 定義微結構，不把 normalized UV frequency 當成針數。
- 幾何、力學、光學、coverage／transmission、skin-side shadow 各有獨立資料與 owner。
- 先建立離線／小型 patch 的 yarn／loop reference，再比較 runtime shell、explicit yarn geometry 與 statistical fiber-scattering 路線。
- 120D 只轉成 yarn linear density；沒有 yarn construction、filament count、截面和針織資料時，相關欄位必須維持 unknown。
- 目前 legacy solver 和 shader 可保留 A/B baseline。不能因 function 名稱含 reference，就把 HTML-derived solver 當成物理真值。

## 2. Source provenance：歷史版本與目前 branch 必須分開

### 2.1 版本表

| 版本 | Source | 微結構／coverage 行為 | 解讀用途 |
|---|---|---|---|
| Release1 pre-fix | cfbb1c69d002025557cc187a932388e21e631a7e:shaders/hosiery.hlsl | UV knit、Gaussian filament、slub、wale；共用 resolve gate；舊 surface alpha 受 stretch retention 影響 | 解釋舊畫面及舊模型缺陷 |
| Microstructure reintroduction | 29f8a039ca8288391bc1c2b9d56ba0531e2d91a8 | 曾重新加入低振幅 microstructure | 歷史中間狀態 |
| Release2 coverage decoupling | f35eceb647c5f053bc6d37066c3170bb7dce9a09 | hosiery surface alpha 不再使用 solver stretch retention；舊 microstructure channels 同時被移除 | 分辨 patch-shaped alpha 與紋理問題 |
| 後續 microstructure／LOD correction | 214ee4338c5e768c046327f85976138e869d4346 及其同步文件 commits | 兩個 coherent knit harmonics + filament lane；每個 harmonic 個別 footprint filter；不再有獨立 U×157 wale channel | 解釋目前 branch 設計脈絡 |
| 目前 HOSIERY source | shaders/hosiery.hlsl，blob c44b8183ff529f38a9ae0ccc4c4467c88e3db076 | diffuse microstructure、surface alpha、anisotropic GGX 分開；stretch 不驅動 hosiery alpha | 目前 source audit 基準 |
| 目前 shadow source | shaders/hosiery_shadow.hlsl，blob 124c85b1e58ea271ad07393800d52151e0694fa9 | stretch-derived R coverage proxy 仍用於 skin-side yarn shadow | 不能與 hosiery surface alpha 混淆 |

歷史 shader 的內容只應在標示歷史版本的段落出現。本文凡使用「目前」均指本節所列目前 branch source；不得把歷史函式或已移除的 alpha 路徑直接複製到新實作。

### 2.2 Release1 screenshot 的證據能力

tests/test_tightsReflex_release1.png 是 legacy renderer 輸出，不是目標實物校準圖。它可顯示當時 renderer 產生 knit-like 周期圖樣及大尺度明暗變化；不能單獨分離 UV 週期訊號、rise chart blending、normal／tangent、GGX、surface alpha、雙面透明繪製、hem／seat attenuation、skin-side yarn shadow 和背景合成。

要確認具體一條 band 的來源，必須以固定相機、光照、背景和 geometry 做單變因 A/B render，不能只由 screenshot 推斷 shader root cause。

## 3. 目前 CPU → GPU 的真實資料流

### 3.1 Geometry：`silk_geometry_build_stocking_mesh`

[SOURCE] src/geometry.c::`silk_geometry_build_stocking_mesh`（目前約 lines 6140–6574）建立每側 hosiery surface chart：

1. 以 grid row／column 建立 normalized u,v∈[0,1]。
2. `silk_geometry_sample_tights_course` 將 u,v 映射至 course height、角度等 garment chart 資料。
3. 普通腿部區域由 `silk_geometry_sample_leg_point` 取得位置；上部 saddle／rise 由 `silk_geometry_sample_tights_support`、rise station 與 bridge 形成連續表面。
4. 儲存 rest／current positions、rest／current normals、UV、indices、rest wale direction、stretch。
5. rest_wale 由上下 row 的 rest-position 差向量正規化而來；它是 direction proxy，不是實測 wale spacing。
6. Rise bridge 會調整 surface positions 和 UV；不會生成實際 yarn centreline 或 stitch loop。

**重要結論：**一個 surface quad 不等於一個 stitch；一條 grid edge 不等於一條 yarn。Normalized $`u,v\in[0,1]`$ 不是公尺、紗線弧長或已量測的 course／wale pitch。把 u,v 乘以 shader frequency 只產生視覺週期，不會令其成為實際針織密度。

### 3.2 Patch、drag、solver 與 derived data

目前 src/stocking.c 的主要資料路徑如下：

| Function | Source 行為 | 物理可對應概念 | 不能宣稱 |
|---|---|---|---|
| `silk_stocking_build_leg_patch_internal` | 依 pick、barycentric hit、grid 範圍建立局部 nodes／neighbors／weights | 局部 kinematic loading region | patch weights 是壓力分布 |
| `silk_stocking_build_rise_patch_internal` | 建立跨 chart rise patch、stitch copies 和 neighbors | seam／chart continuity | copies 是多條 yarn |
| `silk_stocking_begin_drag_with_transform` | 設定 owner、anchor 與 body-local state | kinematic handle | pointer displacement 是外力 |
| `silk_stocking_update_drag_target` | 更新 drag target | prescribed displacement | target displacement 是 stress |
| `silk_stocking_step_leg_patch` | 更新普通腿段 nodes 的 displacement／velocity，並執行 radial／face collision correction | surface inertia、簡化 contact | 完整 membrane／shear／bending constitutive law |
| `silk_stocking_step_rise_patch` | 更新 rise nodes 和跨 chart copies | seam continuity | loop-by-loop mechanics |
| `silk_stocking_step_cpu_reference` | 固定 1/90 s step；held/release springs、coupling、damping、collision、contact deposit、release settling | legacy dynamic response baseline | 物理材料 reference |
| `silk_stocking_update_leg_strain` | 由 rest/current tangent-frame area ratio、edge ratio 和 anchor load 組合 scalar extension | local geometric extension proxy | strain tensor、stress、pore ratio |
| `silk_stocking_update_rise_strain` | 由 rise neighbor edge length ratio 和 anchor load 建立 proxy | rise edge extension proxy | measured strain |
| `silk_stocking_update_derived_data` | 暫存並重建兩個 chart normals／bounds、strain；reconcile rise seam normals；finite check 後 commit | render-derived data | fiber micro-normal 或 material stress |

e=0.65`$ 時為 12.55）。Fixed timestep 是 # TIGHTS Shader、紡織結構與真實材料／光學：實作規格研究

- 日期：2026-12-22
- 適用 branch：native-d3d11-dev
- 文件用途：研究、source audit、後續模型設計與實作規格；本文件不代表任何 C/HLSL 已修改或已校準。
- 固定產品目標：黑色 120D hosiery。120D 是紗線線密度規格，不是 opacity、厚度、fiber diameter 或孔隙率。
- 證據標記：[SOURCE] 程式實際行為；[PAPER] 同行審查研究支持的概念；[PROPOSAL] 尚未實作的資料／演算法規格；[UNKNOWN] 缺少目標產品量測，不能填入數值。

## 0. 使用方式與限制

本文分開回答三個問題：

1. 目前程式究竟算了甚麼？以目前 branch source 為準；歷史 shader 只用來解釋 release1 問題。
2. 這些計算與真實絲襪的關係是甚麼？只在物理意義可成立的層級作對照，不把視覺 heuristic 改稱材料定律。
3. 下一步要如何實作？提供資料欄位、座標、運算次序、ownership 和測試條件。凡需要實物資料者明確標示 unknown，不以任意常數補空缺。

本文件不是已校準的 120D 材質配方，也不是要求 runtime 每根 filament 都必須顯式建模。目標是令未來能在 fiber、yarn、loop、fabric、pixel 五個尺度間建立可追蹤的映射。

## 1. 結論

### 1.1 實機觀察的模型層級解釋

「纖維畫出來了，但看起來像褲襪表面的裝飾且難以辨認」與 release1 pre-fix shader 的資料表示一致：當時的 filament 是 UV 上的 Gaussian scalar lane，knit／slub／wale 也是 UV periodic scalar fields；它們被加入 surface pixel color，沒有生成 filament 的三維路徑、截面、側面輪廓、視差、互相遮蔽或纖維內部散射。

這是可以由 source 確認的模型限制；但單張 screenshot 不能證明每一條明暗帶的唯一成因。UV parameterization、normal／tangent、GGX、alpha blending、繪製順序、hem／seat heuristic、皮膚接收的 yarn shadow 和 lighting 都可能同時改變畫面。故本文不把「提高紋理振幅」視為已證實的修正方案。

### 1.2 後續程式應分開表示的層次

1. Fiber／filament：單絲形狀、截面、折射／吸收、表面反射、方向與鄰絲遮蔽。
2. Yarn：多根 filament 的集合、紗線外包絡、截面、排列、捻度／包覆、毛羽和紗線尺度散射。
3. Stitch／loop：連續 yarn 的 loop path、course／wale、線圈交疊、孔隙與接觸。
4. Fabric／garment：針織布面伸長、剪切、彎曲、局部覆蓋、皺褶、皮膚接觸及透射。
5. Pixel／view：投影、pixel footprint、可見性、filtering、反射／透射與背景合成。

目前 native geometry 是 hosiery surface mesh，不是 yarn graph；目前 GGX 是 fabric surface tangent frame 的 microfacet lobe，不是 filament BCSDF；目前 shadow target 是皮膚接收紗線陰影的代理資源，不是 hosiery 的 fiber texture。

### 1.3 實作原則

- 用可量測的物理材料座標和 stitch／yarn topology 定義微結構，不把 normalized UV frequency 當成針數。
- 幾何、力學、光學、coverage／transmission、skin-side shadow 各有獨立資料與 owner。
- 先建立離線／小型 patch 的 yarn／loop reference，再比較 runtime shell、explicit yarn geometry 與 statistical fiber-scattering 路線。
- 120D 只轉成 yarn linear density；沒有 yarn construction、filament count、截面和針織資料時，相關欄位必須維持 unknown。
- 目前 legacy solver 和 shader 可保留 A/B baseline。不能因 function 名稱含 reference，就把 HTML-derived solver 當成物理真值。

## 2. Source provenance：歷史版本與目前 branch 必須分開

### 2.1 版本表

| 版本 | Source | 微結構／coverage 行為 | 解讀用途 |
|---|---|---|---|
| Release1 pre-fix | cfbb1c69d002025557cc187a932388e21e631a7e:shaders/hosiery.hlsl | UV knit、Gaussian filament、slub、wale；共用 resolve gate；舊 surface alpha 受 stretch retention 影響 | 解釋舊畫面及舊模型缺陷 |
| Microstructure reintroduction | 29f8a039ca8288391bc1c2b9d56ba0531e2d91a8 | 曾重新加入低振幅 microstructure | 歷史中間狀態 |
| Release2 coverage decoupling | f35eceb647c5f053bc6d37066c3170bb7dce9a09 | hosiery surface alpha 不再使用 solver stretch retention；舊 microstructure channels 同時被移除 | 分辨 patch-shaped alpha 與紋理問題 |
| 後續 microstructure／LOD correction | 214ee4338c5e768c046327f85976138e869d4346 及其同步文件 commits | 兩個 coherent knit harmonics + filament lane；每個 harmonic 個別 footprint filter；不再有獨立 U×157 wale channel | 解釋目前 branch 設計脈絡 |
| 目前 HOSIERY source | shaders/hosiery.hlsl，blob c44b8183ff529f38a9ae0ccc4c4467c88e3db076 | diffuse microstructure、surface alpha、anisotropic GGX 分開；stretch 不驅動 hosiery alpha | 目前 source audit 基準 |
| 目前 shadow source | shaders/hosiery_shadow.hlsl，blob 124c85b1e58ea271ad07393800d52151e0694fa9 | stretch-derived R coverage proxy 仍用於 skin-side yarn shadow | 不能與 hosiery surface alpha 混淆 |

歷史 shader 的內容只應在標示歷史版本的段落出現。本文凡使用「目前」均指本節所列目前 branch source；不得把歷史函式或已移除的 alpha 路徑直接複製到新實作。

### 2.2 Release1 screenshot 的證據能力

tests/test_tightsReflex_release1.png 是 legacy renderer 輸出，不是目標實物校準圖。它可顯示當時 renderer 產生 knit-like 周期圖樣及大尺度明暗變化；不能單獨分離 UV 週期訊號、rise chart blending、normal／tangent、GGX、surface alpha、雙面透明繪製、hem／seat attenuation、skin-side yarn shadow 和背景合成。

要確認具體一條 band 的來源，必須以固定相機、光照、背景和 geometry 做單變因 A/B render，不能只由 screenshot 推斷 shader root cause。

## 3. 目前 CPU → GPU 的真實資料流

### 3.1 Geometry：`silk_geometry_build_stocking_mesh`

[SOURCE] src/geometry.c::`silk_geometry_build_stocking_mesh`（目前約 lines 6140–6574）建立每側 hosiery surface chart：

1. 以 grid row／column 建立 normalized u,v∈[0,1]。
2. `silk_geometry_sample_tights_course` 將 u,v 映射至 course height、角度等 garment chart 資料。
3. 普通腿部區域由 `silk_geometry_sample_leg_point` 取得位置；上部 saddle／rise 由 `silk_geometry_sample_tights_support`、rise station 與 bridge 形成連續表面。
4. 儲存 rest／current positions、rest／current normals、UV、indices、rest wale direction、stretch。
5. rest_wale 由上下 row 的 rest-position 差向量正規化而來；它是 direction proxy，不是實測 wale spacing。
6. Rise bridge 會調整 surface positions 和 UV；不會生成實際 yarn centreline 或 stitch loop。

**重要結論：**一個 surface quad 不等於一個 stitch；一條 grid edge 不等於一條 yarn。Normalized $`u,v\in[0,1]`$ 不是公尺、紗線弧長或已量測的 course／wale pitch。把 u,v 乘以 shader frequency 只產生視覺週期，不會令其成為實際針織密度。

### 3.2 Patch、drag、solver 與 derived data

目前 src/stocking.c 的主要資料路徑如下：

| Function | Source 行為 | 物理可對應概念 | 不能宣稱 |
|---|---|---|---|
| `silk_stocking_build_leg_patch_internal` | 依 pick、barycentric hit、grid 範圍建立局部 nodes／neighbors／weights | 局部 kinematic loading region | patch weights 是壓力分布 |
| `silk_stocking_build_rise_patch_internal` | 建立跨 chart rise patch、stitch copies 和 neighbors | seam／chart continuity | copies 是多條 yarn |
| `silk_stocking_begin_drag_with_transform` | 設定 owner、anchor 與 body-local state | kinematic handle | pointer displacement 是外力 |
| `silk_stocking_update_drag_target` | 更新 drag target | prescribed displacement | target displacement 是 stress |
| `silk_stocking_step_leg_patch` | 更新普通腿段 nodes 的 displacement／velocity，並執行 radial／face collision correction | surface inertia、簡化 contact | 完整 membrane／shear／bending constitutive law |
| `silk_stocking_step_rise_patch` | 更新 rise nodes 和跨 chart copies | seam continuity | loop-by-loop mechanics |
| `silk_stocking_step_cpu_reference` | 固定 1/90 s step；held/release springs、coupling、damping、collision、contact deposit、release settling | legacy dynamic response baseline | 物理材料 reference |
| `silk_stocking_update_leg_strain` | 由 rest/current tangent-frame area ratio、edge ratio 和 anchor load 組合 scalar extension | local geometric extension proxy | strain tensor、stress、pore ratio |
| `silk_stocking_update_rise_strain` | 由 rise neighbor edge length ratio 和 anchor load 建立 proxy | rise edge extension proxy | measured strain |
| `silk_stocking_update_derived_data` | 暫存並重建兩個 chart normals／bounds、strain；reconcile rise seam normals；finite check 後 commit | render-derived data | fiber micro-normal 或 material stress |

\Delta t=1/90\ s`$。這些數值只是 legacy solver tuning；沒有 SI mass、yarn length per area、量測 tensile curve、shear、bending、friction 或 cyclic recovery 作基礎，不得當作 nylon／elastane 的材料係數。

#### 3.2.1 現有 stretch 公式的限制

以下公式是把 C source 精確改寫成數學符號；其中所有位置與長度仍使用現有 model-space unit，並未經 SI calibration。

**普通腿 patch：**對 patch node i，source 取同一 row 的左右鄰點與同一 column 的上下鄰點，形成 across vector a_i=p_right-p_left、up vector u_i=p_above-p_below。定義 A_i=|a_i×u_i|、L_a,i=|a_i|、L_u,i=|u_i|。rest state 用上標 0，current state 不加上標。則：

$J_A=\frac{A_i}{\max(10^{-6},A_i^0)}$

$J_{axial}=\max\left(\frac{L_{a,i}}{\max(10^{-4},L_{a,i}^0)},\frac{L_{u,i}}{\max(10^{-4},L_{u,i}^0)}\right)$

定義 anchor displacement 長度 h=|p_anchor-p_anchor^0|。面積 blend 使用標準 smoothstep：q_A=min(1,max(0,2(J_A-0.50)))，s_A=q_A²(3-2q_A)。節點 load weight 記作 w_i^load，則 source 寫入的 scalar 為：

$e_i^{leg}=0.74\max(0,J_A-1)+0.42\max(0,J_{axial}-1)+0.95h\,w_i^{load}s_A$

**Rise patch：**對 node i 的每個 graph neighbor j，先計算 rest edge length l_ij^0=|p_i^0-p_j^0|；若 l_ij^0≤0.002，該 edge 被略過。否則 current edge 含兩端 displacement：l_ij=|(p_i^0-p_j^0)+(d_i-d_j)|。令 e_i^edge=max(0,max_j(l_ij/l_ij^0-1))；若沒有有效 neighbor，這一項保持 0。Rise node scalar 為：

$e_i^{rise}=e_i^{edge}+0.95h\,w_i^{load}$

**Patch weights 的來源：**leg patch 建立時，以 pick radius r 計算 R=min(0.68,2.6r)；節點 chart-distance 為 D_i=sqrt((Δx_i/R)²+(Δy_i/0.73)²)，只保留 D_i<1 的 nodes。其 displacement target weight 是 w_i=(1-D_i)^2.35，stretch load weight 是 w_i^load=(1-D_i)^1.35。這兩個權重不同，不可互換。Rise patch 有自己的 graph/node weights，不能直接套用上面的 leg-patch distance formula。

**物理限制：**J_A 是 chart tangent parallelogram area ratio，J_axial 是兩條跨格距離比的最大值，h 是 anchor 位移；係數 0.74、0.42、0.95 與 w_i^load 的混合並非應變張量定義。這些輸出既不是 engineering strain tensor，也不是 Cauchy stress、孔隙面積、yarn coverage 或光學 transmittance。任何新的物理 shader attribute 必須另有定義，不能直接把目前 stretch 改名為 strain。

#### 3.2.2 現有 patch solver 的離散更新式

**Leg patch。**令 d_i^n、v_i^n 分別為 substep 前 displacement／velocity，N_i=Σ_{j∈N(i)}(d_j^n-d_i^n) 為 graph 鄰接節點的 displacement coupling sum，w_i 為 patch target weight。先選 target：held 時取 drag target body-local position，released 時取零向量；source 再用 captured anchor rest position 和當前 rest anchor 做 x、z offset adjustment。以 k、c、d 分別表示 spring、coupling、damping，Δt=1/90，g=exp(-dΔt)。Velocity 更新為：

$v_i^{n+1}=g\left[v_i^n+\left(k(w_iT-d_i^n)+cN_i\right)\Delta t\right]$

接著做 semi-implicit position update：d_i^{n+1}=d_i^n+v_i^{n+1}Δt。若 d_i^{n+1}·n_i^0<0，source 會移除該 inward normal component；再以 p_i^{n+1}=p_i^0+d_i^{n+1} 形成 current position。後續依序執行 node collision projection、patch face correction、位置／速度 reconciliation，並將 U seam duplicate vertex 同步。這是 spring-like displacement solver，不是由應變能量導出的 cloth constitutive solver。

**Rise patch。**先把 drag target 分解成 rest-normal load 與 tangent shear。定義 q_n=T·n_i^0、lift=max(0,q_n)、s=0.08+0.60 smoothstep(0.09,0.44,lift)、q_s=T-q_n n_i^0、outward=(1-s)lift+0.25|q_s|，然後形成修正 target T_i'=sT+outward n_i^0。Velocity 更新式與 leg patch 相同，只是 T 換成 T_i'。Rise position integration 後只對 rest y≤3.00 的 lower-rise nodes 做 leg-cylinder own/peer collision projection；chart copies receive canonical representative position，避免各自用略有差異的 rest coordinate 再加 displacement。

**Release settling。**release 後 age 每 substep 加 Δt，tension 乘 exp(-9Δt)；age 超過 SILK_STOCKING_RELEASE_SETTLE_SECONDS 時，patch 被 park：positions/normals/stretch 還原到 rest state，patch 和 drag state 清除。這是明確的 legacy interaction lifecycle，不代表真實材料 stress relaxation 或 viscoelastic recovery。


### 3.3 CPU → GPU attribute stream

[SOURCE] `silk_renderer_create_hosiery_vertex_buffer` 與 `silk_renderer_update_one_stocking_mesh` 將資料分成兩個 per-vertex streams：

- POSITION／NORMAL stream：目前變形後的位置與法線；
- hosiery attribute stream：UV（TEXCOORD0）、rest wale（TEXCOORD1）、rest position（TEXCOORD2）、stretch（TEXCOORD3）。

Hosiery attribute stream 現有 36 bytes／vertex（8 bytes UV + 12 bytes rest wale + 12 bytes rest position + 4 bytes stretch）。它沒有 fiber count、filament diameter、yarn cross-section、filament directions、filament normal distribution 或 yarn centreline samples。Constant buffer 為 128 bytes；這是當前 HLSL ABI，不是新模型應永久沿用的限制。

### 3.4 Renderer、blend 與 shadow pass

目前 src/renderer.c：

- `silk_renderer_create_hosiery_pipeline` 建立 HOSIERY VS／PS、input layout、128-byte constant buffer、兩個 cull state、blend state 和 depth state。
- HOSIERY PS 的 SRV 只有 edgeShadowTexture:t0，sampler s0。
- hosiery pass 在目前 `silk_renderer_draw_frame` 的 draw path 中執行；依 far／near leg predicate 繪製兩腿，每腿先 Cull Front，再 Cull Back。
- Blend 為 straight-alpha：color Src=SRC_ALPHA、Dest=INV_SRC_ALPHA；depth test 為 LESS_EQUAL，depth write disabled。
- `silk_renderer_update_edge_shadow` 將 skirt-owned 192-bin edge profile 更新到 192×1 RGBA8 texture。
- 每腿另有 1024×1024 yarn-shadow depth／coverage targets，供 skin receiver shader 使用；它們不是 HOSIERY PS 的 texture maps。Light transform 是固定 orthographic projection：focus 約為 local (0,2.05,0)，視域半寬／半高 2.20，near/far 約 0.25／9.0；每腿各自 render 到 light-space depth／coverage target。這些是當前 rendering bounds，不是物理穿透深度或實際光源大小。

目前的透明雙面 rasterization 只是 surface compositing，不等於對每條 yarn／filament 排序，也不等於 volume rendering 或 multiple scattering。

## 4. 貼圖與 shader resource：精確用途

| 名稱 | 尺寸／格式 | Owner／使用者 | 實際用途 | 是 hosiery fiber map？ |
|---|---|---|---|---|
| textures/skin_photo.png | 256×512 RGBA8 | WIC load；skin.hlsl t0 | 腿部 skin photo/color input | 否 |
| textures/skin_dermis.jpg | 768×768 RGBA8 | WIC load；skin.hlsl t1 | broad dermis field，影響皮膚色彩／粗糙度等 proxy | 否 |
| textures/skin_grain.png | 192×192 RGBA8 | WIC load；skin.hlsl t2 | skin grain／micro-normal input | 否 |
| edgeShadowTexture／edge_shadow_texture | 192×1 RGBA8 UNORM | skirt simulation 擁有 edge profile；renderer 建立 SRV；hosiery PS t0、skin PS t3 | skirt hem／edge profile 的周向取樣，用於 hem-light approximation | 否 |
| 每腿 hosiery_shadow_coverage | 1024×1024 RGBA8 | renderer 建立；shadow PS 寫入；skin PS t5 讀取 | R channel 為 intact-yarn coverage proxy；G channel 為 0 | 否 |
| 每腿 hosiery_shadow_depth | 1024×1024 R32_TYPELESS depth resource，另以 R32_FLOAT SRV 讀取 | renderer 建立；shadow pass 寫入；skin PS t4 讀取 | light-space depth，用於皮膚上的 hosiery shadow test | 否 |
| hosiery pattern bitmap | 目前不存在 | HOSIERY PS 沒有 pattern bitmap SRV | Knit／filament signal 目前由 HLSL procedural function 計算 | — |

### 4.1 Skin receiver 與 shadow coverage

目前 shaders/hosiery_shadow.hlsl 的 vertex shader 傳遞 current position 和 stretch；pixel shader 寫入：

$$r_{shadow}=\frac{1}{1+2.65\,\min(\max(stretch,0),5)}$$

R channel；G 為 0（固定無 tear/fray branch）。Skin shader 以 light matrix 投影位置，取樣 depth 和 coverage，做 3×3 weighted PCF／bias／contact attenuation。

這個 stretch-derived value 仍存在，但它是 **skin-side shadow coverage proxy**。它不是目前 hosiery surface alpha，也不是實測 yarn volume fraction。若將來要把它物理化，必須由 projected yarn geometry／measured areal yarn coverage 推導，不能因同一公式曾出現在舊 hosiery alpha 就視為有效材料定律。

## 5. 目前 HLSL：逐函式意義、限制與輸入輸出

本節以目前 blob c44b8183ff529f38a9ae0ccc4c4467c88e3db076 為準。

### 5.1 `hosiery_vs_main`

**輸入：** current position／normal、UV、rest wale、rest position、stretch。

**輸出：** clip-space position；current local position／normal；原始 normalized UV；rest wale direction；stretch proxy；riseChart=(x,y,blend)，其中：

- blend = smoothstep(2.96,3.15,rest.y) × (1-smoothstep(0.13,0.31,abs(rest.x)))
- riseChart.x = 0.5 + 0.43 × rest.x
- riseChart.y = 0.84 + 0.13 × atan2(rest.z+0.055, 3.65-rest.y)

**物理意義：**以 rest-position landmark 建立另一組 rise chart coordinates，並混合兩個 surface parameterization。

**優點：**普通腿 chart 和 rise chart 可分開調整。

**限制：**這是 position heuristic，不是依 stitch graph 或 yarn path 產生的 material coordinate；blend region 不保證真實紗線沿弧長與切線連續。Rise chart 是 2D parameterization，不是 yarn graph。

### 5.2 `silkBand`

目前公式：$`B(q)=\cos(2\pi q)\exp(-3.2\,fwidth(q)^2)`$。

**物理意義：**週期 scalar signal 加 screen-space footprint attenuation。

**優點：**能抑制無法在 pixel footprint 解析的高頻週期訊號。

**限制：**fwidth 是螢幕導數，不是物理 yarn diameter、stitch pitch 或 surface roughness。cosine 不表示 loop cross-section，也不會產生 occlusion、height 或 scattering。未來多個不同 phase 的 pattern 必須各自評估 footprint，不應不加區分地共用一個 axis-maximum gate。

### 5.3 `silkKnitMicrostructure`

目前實際計算：

- $`yarn=(242u,660v)`$；
- course = frac(yarn.y)；
- knit field 為兩個 harmonic：
  - $`0.55\,`silkBand`(yarn_y+0.24\cos(2\pi yarn_x))`$；
  - $`0.45\,`silkBand`(2yarn_x+|course-0.5|)`$；
- filament lane：
  - needle = abs(frac(yarn.x+0.5)-0.5)
  - $`yarnPath=0.09+0.27\sin(\pi course)`$；
  - $`filament=\exp(-((needle-yarnPath)/0.090)^2)`$；
- 只有 filament lane 使用雙軸 fwidth(yarn) gate；每個 knit harmonic 在 `silkBand` 內以自己的 phase derivative 過濾。
- 輸出 float2(knit, filamentResolved × (filament-0.30))。

**物理意義：**這是低成本 knit-like diffuse color modulation 和 filament-like lane 的視覺 proxy。

**優點：**目前兩組 knit harmonic 保持 coherent；將每個 harmonic 的 footprint 與 filament 的雙軸 resolve gate 分開，避免一個方向 minification 將另一方向仍可解析的 loop pattern 一併抹去；不需要外部 hosiery bitmap。

**限制：**
1. 242×660 是歷史視覺頻率，不是量測的 course／wale density 或 yarn length per fabric area。
2. 0.090 是 UV-space Gaussian width，不是 filament 半徑或直徑。
3. knit 和 filament 仍只影響 diffuse dye；沒有改 geometry、normal、depth、shadow caster 或 transmission。
4. 目前 diffuse modulation 為 0.055×knit 與 0.035×filament（即 5.5%／3.5%）；兩者都是 provisional visual coefficients，沒有以目標商品反射影像 fit。Filament resolve gate 另為 1-smoothstep(0.19,0.58,max(fwidth(yarn.x),fwidth(yarn.y)))；這只是 pixel footprint threshold，不是實際 filament count。
5. 獨立 U×157 wale harmonic、slub noise、rib lane 已不在目前 function；不能把它們當作目前 shader features。

**判定：**目前 function 是 procedural surface microstructure baseline，不是實際 knit-loop 或 filament geometry generator。它適合當作低成本遠距比較基線，不應作為近距纖維實作終點。

### 5.4 `silkHemLight`

讀取裙擺 edge profile，依 radial angle 取樣 edge RG，估計 hem height、air gap、below-hem distance，使用 smoothstep 組成 legacy/opening blend。

**物理意義：**skirt hem 的遮蔽與開口亮度近似。

**優點：**遮罩隨 skirt-owned edge profile 變化，不是固定水平 cut。

**限制：**不是 area-light visibility integral，也不是 yarn texture；係數沒有以 hem／hosiery radiometry 校準。

### 5.5 `silkSeatCavity` 與 `silkSeatContact`

以 body-local position landmark、Gaussian 和 smoothstep 建立 seat cavity／fold band／contact attenuation。

**物理意義：**局部遮蔽及接觸暗化的視覺近似。

**優點：**在尚無完整 body/garment visibility 或 radiative-transfer 模型時，提供穩定的大尺度視覺線索。

**限制：**沒有讀取 contact pressure、gap field、摩擦或測量 BRDF；不能生成 yarn／fiber self-occlusion。

### 5.6 `silkKeyLight`、`silkEdgeLight`、`silkSightLine`

只 normalize constant-buffer vectors，分別提供 key direction、edge direction、view direction。它們不是光源面積、angular distribution、environment radiance 或光譜資料。

### 5.7 `silkAnisotropicLambda`

把 view/light direction 投影至 wale/course tangent axes，依兩方向 roughness 計算 Smith-like masking-shadowing lambda。

**物理意義：**單層 anisotropic microfacet surface 的遮蔽近似。

**優點：**比手寫亮條更接近 microfacet BRDF 結構。

**限制：**方向軸是 fabric surface tangent basis，不是單根 filament tangent；roughness 並非由纖維／紗線截面與高度統計 fit。

### 5.8 `silkAnisotropicGGX`

目前候選參數：$`roughness_W=0.34`$、$`roughness_T=0.48`$、$`F_0=0.04`$。函式以 anisotropic GGX NDF、Smith-like geometry、Schlick Fresnel 組合 specular lobe。

**優點：**有明確 surface microfacet interpretation，能表達 fabric-level directional sheen。

**限制：**
- 0.34／0.48／0.04 全是 uncalibrated starting values。
- F0=0.04 不能當成目標 polyamide/elastane filament 的實測 Fresnel reflectance。
- 沒有 filament cross-section、折射／吸收、內部透射、multiple scattering 或 yarn-volume occlusion。
- 兩個 directional samples 不是對真實 softbox／environment radiance 的完整積分。

### 5.9 `hosiery_ps_main`

目前主要計算順序：

1. normalize current normal，建立 view／facing。
2. 以 rest-position rise blend 混合 ordinary UV 和 rise chart UV，呼叫 `silkKnitMicrostructure`。
3. 以 $`baseDensity=0.966`$ 及 view angle 計算 surface alpha baseline。
4. 從 screen-space position／UV derivatives 建立 tangent，結合 rest wale 建立 W/T frame。
5. 計算 directional lighting、anisotropic GGX、grazing／edge terms。
6. 只把 knit／filament microstructure 乘到黑色 diffuse dye；不讓它改 alpha 或 GGX。
7. 乘上 hem／seat attenuation。
8. 輸出 RGB 和 clamp 後的 alpha。Tangent W 起初由 ddx/ddy(input.uv) 與 ddx/ddy(localPosition) 建立，再投影至 tangent plane；若 tangent 退化，使用 fallback axis。其後才按 relaxed weight 將 projected restWale 混入 W，T 由 cross(W,litNormal) 得到。注意：microstructure 使用已 blend 的 microUv，但 tangent derivatives 仍來自原始 input.uv；rise 區的這種差異屬現行 heuristic，不能當作 stitch-level yarn orientation field。

**Surface alpha 的歷史／現況區分：**

- 目前 surface alpha 公式：$`d=1-(1-b)^{1/\max(0.20,f^{0.71})}`$，其中 $`b=0.966`$、$`f=|n\cdot v|`$，最後限制在 0.98 以下。
- $`baseDensity=0.966`$ 來自 HTML 經驗式 $`0.246+0.0060\times120`$。它不是物理面密度、porosity、transmittance 或由 120D 推出的 opacity。
- 舊 release1 曾將 $`R(e)=1/(1+2.65e)`$ 與 stretch 合併進 alpha retention；目前 hosiery surface alpha 已不使用這個 stretch retention。
- 同型式公式仍在 hosiery_shadow.hlsl，但用途是 skin-side shadow coverage proxy，不能混稱為目前 hosiery alpha。

### 5.10 `hosiery_shadow_vs_main` 與 `hosiery_shadow_ps_main`

**[SOURCE]** 這是一條獨立的 skin receiver shadow caster path，不是 hosiery visible-material pass。

- `hosiery_shadow_vs_main` 只讀 POSITION 和 TEXCOORD3 stretch；POSITION 乘 lightMvp 取得 light clip-space position，stretch 原樣傳到 pixel shader。該 input layout 不包含 UV、restWale 或任何 yarn geometry stream。
- `hosiery_shadow_ps_main` 將 retainedCoverage 寫入 R，G/B 寫 0，A 寫 1。公式見本文件 §4.1；目前固定 black 120D、patterned=0、intact=1，沒有 tear/fray branch。
- Depth 由獨立 shadow pass 的 depth target／depth state 形成；coverage RT 是額外的 R8G8B8A8_UNORM receiver data。Skin PS 將它和 light-space depth 一起取樣，再計算 contact／shadow attenuation。

**物理意義：**目前只是一個 stretch-conditioned shadow opacity proxy，不能代表 yarn projected area、fiber self-shadow 或光學 transmittance。未來應由 projected yarn/loop geometry 或經量測校準的 projected coverage 產生；不可把這條 shadow path 當作 visible filament renderer。

## 6. 實作目標：建立可量測的材料與幾何資料契約

本節是 [PROPOSAL]。以下名稱是建議的概念資料型別，不是目前 repository 已存在的 C struct／API。

### 6.1 單位與資料狀態規範

| 欄位類型 | 建議單位 | 規則 |
|---|---|---|
| 世界／材料位置、長度、半軸 | m | 不把現有 model-space unit 直接標成 SI |
| 時間 | s | fixed-step time 與 display time 分開 |
| 質量 | kg | 不從未量測厚度推質量 |
| Yarn linear density | kg/m | 由 denier 或供應商 tex/dtex 換算 |
| Yarn length per fabric area | m/m²（等同 m⁻¹） | 需 stitch length、course/wale density 或實測 |
| Fabric areal mass | kg/m² | 由 linear density × yarn length per area 得到 |
| Course／wale density | m⁻¹ 或 courses/cm、wales/cm | 記錄方向與伸長狀態 |
| Stitch length | m/stitch | 說明量測或推導方法 |
| Strain | dimensionless | 記錄分量與材料方向 |
| Stress | Pa | 只有 constitutive law／量測支持時才輸出 |
| Refractive index | dimensionless，依波長 | 不用單一未知常數冒充完整 optical data |
| Absorption coefficient | m⁻¹，依波長 | 記錄量測條件 |
| Reflectance／transmittance／coverage | dimensionless | 三者不同欄位，不共用 density/alpha 名稱 |
| Yarn twist | turns/m 或 rad/m | 不從視覺 pattern 推導 |

每項材料值附 status：measured、manufacturer_specified、literature_prior、estimated 或 unknown；另保存 sample/batch、方法、方向、伸長、溫濕度、重複次數、uncertainty 和來源。Unknown 不得被默認轉成 0 或「常見尼龍值」。

### 6.2 120D 可直接給出的值

Denier 定義為 9,000 m 紗線的克數。因此 120D：

$$\lambda_y=\frac{120\ g}{9000\ m}=1.333333\ldots\times10^{-5}\ kg/m$$

即 yarn linear mass density。這不代表總 yarn 直徑、每根 filament 的直徑、filament count、cross-section、密度、porosity、opacity 或 transmittance。

只有取得實際 yarn length per fabric area 後，才能用下式計算 fabric areal mass：

$$\mu_A=\lambda_y\frac{L_y}{A_{fabric}}$$

其中 L_y/A_fabric 是單位 fabric area 中的 yarn length，單位 m/m²。即使已知總 denier，未知道 yarn construction 仍不能將總紗線線密度唯一拆成每根 filament 的線密度。

### 6.3 建議的概念資料結構

**A. Material specification（產品／材料 metadata）**

HosieryMaterialSpec 應保存：

- declared_denier、yarn_linear_density_kg_per_m；
- fiber_material[]、composition fractions；
- filament_count、每絲 DPF 或 distribution；
- yarn construction（single／multifilament、covering、twist、core/sheath 等）；
- filament/yarn cross-section descriptor；
- elastic_setting=65 作 project compatibility metadata，不作物理材料係數；
- 每個欄位的 status、source、uncertainty。

**B. Knit unit cell（實際針織單元）**

KnitUnitCell 應保存：

- course pitch、wale pitch（m）；
- stitch length（m）；
- relaxed reference dimensions；
- 連續 yarn 的 ordered centreline samples；
- loop/stitch identity、yarn connectivity、跨 cell 的連接邊；
- sample 的局部切線和必要的建構 frame；
- source image／microscopy scale calibration 與 uncertainty。

不能只有兩組 frequency 或一張無尺度 seamless bitmap。幾何單元要能在 course／wale 鄰接處拼接，且 yarn graph 必須連續；若目前只有單個 isolated loop，不能將它宣稱為完整 fabric topology。

**C. Surface binding（微結構到動態 garment surface 的綁定）**

每個 yarn centreline sample 建議有：

- chart_id：leg-left、leg-right、rise 或其他 material chart；
- triangle_id：在 rest hosiery surface topology 中的三角形識別；
- barycentric weights (b0,b1,b2)，滿足 $`b_0+b_1+b_2=1`$；
- topology/version identifier；
- rest-space offset／orientation data（若中心線不位於 surface 中面）。

每個 fixed step 後，利用同一 triangle 的 current vertices 更新綁定位置：

$$x(q,t)=b_0x_0(t)+b_1x_1(t)+b_2x_2(t)$$

這比每幀重新由 UV 搜尋三角形更穩定，也能避免 rise chart UV blending 導致 yarn path 相位漂移。若 surface topology 改變，必須重建 bindings；只改 vertex positions 時可沿用 triangle ID／barycentric weights。

此 binding 是把獨立 yarn geometry 隨 surface deform 的視覺映射，不是 yarn-level mechanics。若 yarn／loop 接觸實際影響 cloth mechanics，則需將 yarn graph 加入物理 solver 或以經驗證的 homogenized shell constitutive law 表達，不能只做 render-time tube displacement。

**D. Optical specification（光學資料）**

至少分開保存：

- fiber-level refractive index／absorption（波長依賴）；
- fiber cross-section 與 orientation distribution；
- yarn-level scattering／packing／void；
- fabric-level directional reflectance、transmittance、projected coverage；
- dye／finish、sample thickness、stretch state、backing/background。

可以由量測資料建立 fiber/yarn scattering table 或 BCSDF lookup；每項 LUT 必須記錄輸入參數範圍、測量光譜／角度、插值方法和 calibration status。

## 7. Yarn／loop geometry：建構及隨 surface 變形

### 7.1 不可由目前 UV 直接猜 loop path

目前 normalized UV 僅用於 surface shader lookup。未來 loop path 必須先在有物理尺度的 reference material coordinates 中定義，例如：

- ξ：course direction，單位 m；
- η：wale direction，單位 m；
- s：沿連續 yarn centreline 的弧長，單位 m；
- r(s)：由 microscopy／經過驗證的 knit geometry model 得到的三維中心線。

一個 unit cell 中的 loop path 必須有進入、離開相鄰 cell 的連接點和一致切線；若 yarn construction 或 knit topology 不明，先把 model 標為 illustrative_geometry，不得宣稱是真實 120D loop。

Morooka 等人的 pantyhose cylinder stitch geometry 研究提供 loop/cylinder parameterization 的研究依據；但該論文樣本及假設不能直接視為本商品規格。[1]

### 7.2 Rest path 到 garment surface

建議兩層 mapping：

1. 在 measured material coordinates 建立 yarn／loop path；
2. 透過 SurfaceBinding 將 centreline sample 對應到 garment rest surface，並保存 triangle+barycentric identity。

對每個動態 substep，按 barycentric interpolation 更新 centreline base position，再加上 yarn cross-section 的 offset。不可只以 uv×(242,660) 作為 material distance，也不可把 rise chart blending 的輸出當作 topology graph。

當 garment strain 較大時，還要判斷「只對 rest surface 作 barycentric deformation」是否足夠。若實際 yarn 會相對 loop contact、滑移或重新排列，固定綁定只是近似，需升級為 yarn/loop solver 或在 shell 模型中校準相對滑移。

### 7.3 Yarn cross-section 與 tube frame

只有取得 cross-section measure 後，才可建立真實尺寸的 yarn tube。若截面近似橢圓，半軸 a,b 都以 m 保存；不得從 denier 直接反推 a,b。若 yarn 是 multifilament bundle，外包絡 tube 只表示 yarn boundary，不能冒稱每根 filament geometry。

**[PROPOSAL]** 對中心線 sample p_i：

1. tangent：t_i = normalize(p_(i+1)-p_(i-1))，端點用單側差分；
2. 初始 normal：將綁定 surface normal 投影至 tangent 的垂直平面，再 normalize；
3. 後續 frame 使用 parallel transport，把前一 sample 的 normal 以兩個 tangent 間的最小旋轉帶到下一個 tangent；
4. 若 tangent 幾乎相同，沿用上一 frame；若近乎反向，使用上一個 binormal 作穩定 180° rotation axis，並記錄此處為 high-curvature／degenerate case；
5. binormal 由 b_i = normalize(cross(t_i,n_i)) 得到；
6. 若有實測 yarn twist，依 turns/m 或 rad/m 旋轉截面 frame；無 twist data 時不可填入任意「物理 twist」。

橢圓截面的 ring vertex 可由下式建立，再連接相鄰 ring 形成 tube triangles：

$$v(i,\theta)=p_i+a\cos\theta\,n_i+b\sin\theta\,b_i$$

此公式只定義幾何離散方式；a,b、ring count、sample spacing 和 twist 都須由目標精度／實測／數值收斂決定，不是本文件給定的產品參數。

對每條 loop 還必須測試自交、相鄰 yarn 交疊、body penetration、seam continuity 和由 frame transport 造成的 twist flip。Tube geometry 只提供 yarn-level silhouette／occlusion；若沒有每根 filament 的路徑與截面，仍不能稱為 explicit filament rendering。

### 7.4 Near／mid／far representation

**[PROPOSAL]** 後續比較三種尺度，而不是強迫一種幾何涵蓋所有距離：

- Near／macro：explicit yarn tubes；只有在 filament specification 足夠且像素確實解析時，才進一步建立 explicit filaments。
- Mid：yarn geometry 或 yarn-volume statistical scattering，保留 loop curvature、self-occlusion 和 directional highlight。
- Far：以量測或離線 yarn model 預積分的 fabric BSDF／BCSDF、coverage/transmission 與 mip-filtered material parameters 表示。

LOD 的切換依 projected feature size 和 pixel footprint，不以固定世界距離硬切。遠距離必須對 coverage、reflectance 和 transmittance 做面積／能量一致的 aggregation；不能只把 loop pattern blur 掉，卻保留過強的高光或錯誤 alpha。

## 8. Mechanics：從現有 scalar stretch 到可校準材料量

### 8.1 物理 reference state

若採 shell／cloth candidate，建立有 SI 單位的 reference material coordinates X=(ξ,η)，並使用目前變形後的位置 x(X,t)。對局部 chart，deformation gradient 可由兩個 material basis 的 current spatial derivatives 組成：



令 $`x_{,\xi}=\partial x/\partial\xi`$、$`x_{,\eta}=\partial x/\partial\eta`$。定義 current surface metric components：$`g_{\xi\xi}=x_{,\xi}\cdot x_{,\xi}`$、$`g_{\xi\eta}=x_{,\xi}\cdot x_{,\eta}`$、$`g_{\eta\eta}=x_{,\eta}\cdot x_{,\eta}`$；reference metric components 記為 $`G^0_{ab}`$。Green–Lagrange strain components 為 $`E_{ab}=0.5(g_{ab}-G^0_{ab})`$。其中 tensor shear component 是 $`E_{\xi\eta}`$，engineering shear strain convention 則是 $`\gamma_{\xi\eta}=2E_{\xi\eta}`$。若 reference material coordinates 是正交且以 m 定義的單位基底，reference diagonal entries 才是 1、off-diagonal entry 才是 0；若 chart metric 不等距或不正交，必須使用實際 reference metric，不能把 normalized UV 差分直接當 SI strain。

至少要能分辨 wale-direction extension、course-direction extension、in-plane shear、membrane deformation 與 bending、contact/slip，以及必要時的 rate dependence、hysteresis 和 internal variables。

這些是輸出變數的定義層級，不代表已選定某個特定 constitutive equation。實際 energy／stress law 必須由目標布料的 wale/course tensile、biaxial、shear、bending、friction 與 cyclic test fit。

### 8.2 候選模型比較

| 模型族 | 可提供的東西 | 優勢 | 主要風險／驗證 |
|---|---|---|---|
| Legacy patch spring | 目前可互動的 surface displacement | 最低整合成本、可作 A/B | 沒有 SI calibration，不應視為物理模型 |
| Anisotropic shell／cloth | fabric-level membrane／shear／bending state | 容易將量測曲線映射至全局 surface | 網格／時間步敏感、接觸與 hysteresis 需驗證 |
| Yarn／loop graph | 顯式 yarn length、bending、loop contact、friction | 最接近 stitch／yarn mechanics | topology／接觸數量與 runtime cost 高 |
| Hybrid shell + yarn representation | shell 負責全局 response；yarn geometry/optics 負責局部外觀 | 可把物理成本與視覺細節分尺度 | shell deformation 對 yarn path 的 mapping 必須量測驗證 |

Poincloux 等人以 knitted fabric 幾何、yarn bending、yarn length 和 stitch topology 連結整體形狀與彈性；Dinh 等人以 representative unit cell／mesoscale yarn 結構比較 tensile／shear response。這些研究支持以 loop/yarn geometry 和方向性材料行為作模型依據，但不替代本商品的材料量測。[6][7]

### 8.3 與現有 native solver 的整合邊界

- 保留 `silk_stocking_step_cpu_reference` 作 legacy baseline；另立明確命名的 target-model CPU reference。
- 可先以獨立 prototype／offline patch 取得 material curve fit、unit-cell deformation 和 yarn path deformation，不必先改 authoritative runtime solver。
- 依 project roadmap，Stage 5 HTML repeatability capture 不是開展材料研究或 offline prototype 的前置條件；但在 correctness gate 完成前，不應宣稱舊 solver 已被新模型取代，也不應把新物理 solver 混入既有 runtime without regression。
- Drag handle 仍是 kinematic constraint。從 solver state 推導的力、strain、stress 和 contact response 必須分別保存；pointer displacement 和 legacy tension 不直接作材料 stress。

## 9. Optics：反射、透射、孔隙與 skin shadow 分離

### 9.1 至少四種不同光學量

1. Fiber/yarn reflection：纖維表面 Fresnel、截面形狀、方向分布、吸收和 fiber-to-fiber scattering。
2. Fabric-level reflectance：許多 yarn/loop 聚合後的方向性反射；可以用 BRDF 或更完整的 BCSDF／textile scattering representation。
3. Transmission：光穿過 yarn/fiber bundle、loop opening 和 fabric backing 的光譜／方向性結果。
4. Projected coverage／pore fraction：投影方向下 yarn 覆蓋和孔隙面積的幾何統計；它不等同表面 alpha，也不等同光譜 transmittance。

Sirikasemlert、Tao、Dhingra 的 knitted-fabric goniophotometric model 將 refractive index、fiber/yarn cross-section、knitting angle 和 incidence angle 納入；Sirikasemlert、Tao 的 multifilament model 進一步分析 yarn cross-section、fiber ellipticity 等對 specular reflection 的影響。這說明以單一 surface F0／roughness 無法識別所有 yarn/fiber optical effects。[4][5]

Morooka 等人直接研究 pantyhose cloth 的反射分布及方向變化，並研究不同 yarn structure／厚度的 pantyhose/tights color、transparency 和 luminance。這些資料支持把 reflectance、transparency 和 sample construction 分開量測。[2][3]

### 9.2 光譜與能量帳

**[PROPOSAL]** 光學資料以 wavelength λ、入射方向 ω_i、出射方向 ω_o、材料伸長／結構狀態為索引；反射與透射應由各自測量或 physically based model 提供。

對簡化的薄布像素，可先用概念式表示：

$$L_{out}(\lambda)=cL_{reflect,yarn}(\lambda)+[1-c+cT_{yarn}(\lambda)]L_{back}(\lambda)$$

其中：
- c 是該 view/light condition 下的 projected yarn coverage；
- L_reflect,yarn 是 yarn-covered fraction 對 camera 方向的反射 radiance；
- T_yarn 是 covered yarn bundle 的有效 spectral transmittance；
- L_back 是 hosiery 背後已渲染的 radiance（通常包含 skin/background）；
- 1-c 是直接開孔比例。

這是忽略多層相關性、偏振和更複雜 angular scattering 的簡化 compositing model，不是最終 BSDF。若量測顯示 transmission 具顯著方向散射，必須改用 angular transmission function，而非單一 scalar T_yarn。

在同一入射條件下，反射、透射與吸收應符合能量守恆；對 hemispherical energy fractions 可寫 $`R(\lambda)+T(\lambda)+A(\lambda)=1`$。不可將這條守恆式直接套到未積分的單一方向 radiance sample。

### 9.3 為何不能直接把 coverage 當 alpha

一般 straight-alpha blend 的操作是：

$$L_{out}=\alpha L_{source}+(1-\alpha)L_{back}$$

它隱含 source term 可用一個 scalar alpha 與 source color 表示。真實 knit covered region 內仍可能有 transmission；c、T(λ,ω_i,ω_o)、R(λ,ω_i,ω_o) 是不同量，RGB／spectral transmission 也不一定可由單一 alpha 精確表示。

因此：
- baseDensity=0.966 只能保留為 legacy visual alpha baseline；
- 不可由 120D 直接推 alpha；
- 不可把 solver stretch 直接轉成 pore fraction；
- 近似方案必須明確說明採用的 c、T 和 source radiance 如何合成；
- 若要求 spectral／directional transmission，需在有背景 radiance 的 compositor／pass 中計算，不應只靠現有單層 alpha blend 假稱完整物理透射。

### 9.4 Fiber BCSDF 與現有 GGX 的關係

Aliaga 等人的 textile fiber appearance model 以纖維幾何與光學參數建立 fiber-based scattering representation，指出 textile appearance 是 volumetric、multiscale 問題。這是研究 fiber/yarn scattering 的理論依據，但不表示可不經參數／樣本校準就直接移植為本商品模型。[8]

現有 anisotropic GGX 仍可作 fabric surface lobe 的 baseline；未來 fiber/yarn scattering 應是另一個明確 layer。不能把 W/T fabric tangent 軸說成 filament axis，也不能將現有 GGX roughness 直接當作 filament roughness。

### 9.5 Skin-side yarn shadow 的獨立地位

Skin receiver 的 depth／coverage map 表示 hosiery 遮蔽投射到皮膚的空間線索。它不負責 hosiery visible surface 的 filament silhouette、fiber scattering 或 fabric transmission。新架構應保留獨立資料流：

- hosiery visible material：反射／透射／孔隙／yarn geometry；
- skin receiver：由 yarn geometry 或 calibrated coverage 得到的 shadow；
- body/hosiery contact：由 mechanical gap／contact state 得到的接觸，不應由 shadow darkening 反推壓力。

## 10. 可實作的分階段資料流程

本節給出不修改現有程式的實作順序。每階段都可單獨驗證；未知材料參數不阻止建立可標記為 uncalibrated 的 geometry prototype。

### Stage A — 建立目標材料資料檔

1. 建立 versioned material asset，固定 sample ID、batch、declared 120D、source、status 和 uncertainty。
2. 取得 yarn construction、filament count/DPF、cross-section image、twist/covering data。
3. 量測 relaxed/stretched course/wale density、stitch length、yarn length per fabric area、fabric thickness 和 areal mass。
4. 取得 wale/course tensile、biaxial、shear、bending、friction、loading/unloading/cyclic recovery。
5. 取得光譜 reflectance/transmittance、gonioreflectance／BRDF/BCSDF 和固定 backing/background 下的影像。

輸出：一份帶有來源狀態的 material asset；缺資料欄位保持 unknown，不填預設值。

### Stage B — 建立 knit unit-cell reference

1. 從 microscopy／受控影像重建至少一個有完整 yarn connectivity 的 unit cell。
2. 以物理尺度校正 image coordinates，取得 course pitch、wale pitch、stitch length 和 yarn centreline。
3. 延伸 unit cell 的 boundary connection，確認 tiling 後 centreline position／tangent continuity。
4. 記錄 loop/stitch IDs 與 yarn segment graph。
5. 以離線幾何檢查 self-intersection、minimum separation、loop closure 和 length distribution。

輸出：可重現生成的 reference knit graph／centreline mesh；若只有視覺估計，資料狀態標為 illustrative／estimated。

### Stage C — 綁定至目前 garment surface

1. 保留目前 garment surface topology 作 body-fit carrier。
2. 將 reference yarn centreline sample 投影／匹配到指定 chart 的 rest surface，保存 triangle ID + barycentric coordinates + rest offset。
3. 驗證所有 samples 都有合法 triangle、weights finite 且總和為 1；rise／左右腿 chart boundary 要檢查連續性。
4. 以測試 deformation field 驗證 binding 不會跨 chart 跳轉或沿 UV seam 發生相位跳變。

輸出：surface-bound yarn paths。此步只完成 render mapping，不代表已把 yarn mechanics 耦合至 cloth solver。

### Stage D — 變形更新與 yarn geometry

每次 hosiery geometry 更新後：

1. 先由 authoritative mechanical state 更新 surface positions。
2. 用 triangle+barycentric binding 更新 yarn centreline sample positions。
3. 重新計算 centreline tangent 和 parallel-transport frame。
4. 以 measured cross-section/twist 生成 tube rings、normals 和 indices；若沒有截面資料，使用 uncalibrated placeholder geometry，且不能宣稱物理尺寸正確。
5. 檢查 tube self-intersection、相鄰 loop overlap、body penetration、rise seam continuity。
6. 把 geometry buffer update 與 material parameter update 分開，避免每次材質調整都重建 topology。

輸出：可沿 garment deformation 更新的 yarn-level geometry。若採 offline pre-generated static topology，更新時只改 vertex positions/normals；若 tube tessellation 變動，需明確管理 topology version。

### Stage E — 光學 layer prototypes

至少比較三個可獨立開關的 candidate：

- surface_baseline：目前 diffuse microstructure + anisotropic GGX + legacy alpha，作 A/B。
- yarn_geometry：explicit yarn tubes／measured cross-section + geometry self-occlusion；以固定 lighting 比較。
- statistical_fiber：由 measured yarn/fiber parameters 建立 scattering table／BCSDF，配合 measured coverage/transmission。

每個候選必須分別輸出或記錄 reflectance、transmission、coverage 和 shadow；不能將全部 effects 打包進單一 opacity scalar。surface_baseline 只是回歸基線，不是新模型 ground truth。

### Stage F — LOD 與 compositing

1. 由 projected loop/yarn/fiber width 與 pixel footprint 決定 representation。
2. Explicit geometry 只在 feature size 可解析時使用；minification 時切換至經能量／面積校準的 statistical representation。
3. LOD cross-fade 必須保持 coverage、reflectance 和 transmission 的平均量連續。
4. 針對 $`L_{reflect}+T\,L_{back}`$ 比較 separate compositor 與現有 alpha-blend approximation；記錄色差與透射誤差。
5. 若 HLSL 工作包含 optimization，而非單純實作材料公式，先遵守 WORK_PROMPT 要求閱讀 D3D11.1 optimization guide 並核對 Microsoft 官方規範。

### Stage G — Mechanical integration

1. 先以離線／小型 patch 將 measured material response fit 到 anisotropic shell 或 yarn/loop model。
2. 對 shell model 驗證 wale/course/shear/bending；對 yarn model 驗證 yarn length、bending、contact/friction 和 loop topology。
3. 將 solver output 的 material directions／strain/internal state 提供給 geometry mapping 和 optical layers。
4. 把 skin contact、skirt contact、drag handle 分成獨立 input/state；shadow 不代替 contact force。
5. 建立新的 target-model CPU reference 和 deterministic tests，再依專案 Stage 5／integration gate 決定是否取代 runtime legacy path。

## 11. 建議的程式介面與 ownership（概念，不是既有 API）

| 概念 owner | 建議持有資料 | 更新時點 | 不應持有／推導 |
|---|---|---|---|
| Material asset | denier、filament/yarn spec、mechanical curves、optical data、provenance | load／calibration revision | dynamic vertices、camera state |
| Knit geometry asset | unit cell、yarn graph、stitch IDs、rest centreline、cross-section | offline build／asset load | pointer drag、pixel alpha |
| Garment surface | rest/current positions、chart topology、material coordinates、contact | simulation fixed step | fiber Fresnel constants |
| Surface binding | chart/triangle/barycentric/rest offset、topology version | geometry topology change | material fit parameters |
| Yarn geometry | current centreline、frame、tube mesh、bounds | after surface deformation | skin shadow light matrix |
| Mechanical solver | position/velocity、constitutive/internal state、contact/slip | fixed step | shader microcontrast |
| Optical model | reflectance／BCSDF／transmittance／coverage parameters or LUT | material load／stretch-state update | solver node authority |
| Skin shadow receiver | light-space depth、coverage、bias／filter data | geometry/light dirty | hosiery visible surface color |
| Renderer | pass ordering、GPU resources、binding lifetime | frame/draw | unmeasured material values |

### 11.1 概念 shader inputs

未來新 shader inputs 應有單一用途及定義；建議至少區分：

- material_coordinates：物理尺度的 course/wale coordinates，非 normalized screen UV；
- wale_direction、course_direction：由材料方向場取得的正交／經校正 tangent frame；
- strain_ww、strain_cc、strain_wc：若 target mechanics 已提供，明確標示 dimensionless；
- projected_yarn_coverage：投影幾何／量測取得，dimensionless；
- spectral_or_rgb_reflectance、transmittance：光學資料，不使用 density 泛稱；
- fiber_scattering_parameters 或 LUT coordinates：fiber/yarn model 專用；
- skin_shadow：receiver-side visibility，不作 yarn color input。

這只是語意契約；是否以 per-vertex、structured buffer、texture 或 constant buffer 傳輸，應依資料數量、update frequency、D3D11.1 resource ownership 和量測成本另行設計。

## 12. 驗收矩陣：每一層要證明甚麼

| 層級 | 測試 | 必要輸出／判定 |
|---|---|---|
| Material metadata | 單位、provenance、unknown handling | 不允許缺資料被默認為物理常數 |
| Knit unit cell | periodic tiling、yarn connectivity、loop closure | boundary position/tangent continuity、yarn length error |
| Surface binding | triangle validity、barycentric sum、chart seam | max binding distance、invalid count、seam jump |
| Yarn geometry | parallel transport、截面 ring、loop contact | frame flip count、self-intersection、penetration、bounds |
| Mechanics | wale/course tensile、biaxial、shear、bending、cycles | force-extension curves、hysteresis、recovery、mesh/timestep sensitivity |
| Contact | skin、雙腿、rise、skirt contact | normal penetration、slip、contact state consistency |
| Optics | spectral reflectance/transmittance、angle/direction | measured-vs-rendered error by wavelength/angle |
| Coverage/LOD | projected yarn area、distance／pixel footprint | mean coverage、LOD transition discontinuity、aliasing |
| Compositing | fixed backing/background、known transmittance | color/radiance error，確認 R/T/coverage 沒被 alpha 混為一談 |
| Shadow receiver | skin-side yarn shadow | shadow location/width/contrast error；與 hosiery visible fiber 不混測 |
| Runtime | 固定 hardware／camera／resolution／light | CPU/GPU time、buffer bytes、memory、synchronization；不能以 FPS alone 代替 correctness |

### 12.1 Minimum deterministic geometry tests

- Unit-cell tiling 的 seam position 和 tangent error 必須低於由 microscopy resolution／measurement uncertainty 導出的 tolerance；沒有 measurement uncertainty 時，先報告 error，不任意宣告 pass。
- 所有 barycentric weights finite，總和接近 1；triangle IDs 在相同 topology version 內有效。
- Parallel-transport frame 必須保持 unit length、互相正交；frame flips、degenerate tangent 和 near-180° turns 都要計數。
- Tube ring normals finite，截面 orientation 在相鄰 samples 間連續；若 loop 自交，輸出具體 segment IDs。
- 對固定 deformation field，所有 bound centreline samples 都跟隨對應 surface triangles，不可只比較最終 screenshot。

### 12.2 Minimum optical tests

- 固定 sample、伸長、light spectrum／angular size、camera、exposure、color transform、background/backing。
- 量測多個 incident／view angles 和 wale/course relative orientations。
- 獨立比較 reflected radiance、transmitted radiance、projected coverage 和 skin shadow。
- 在每個 wavelength／angle sample 比較量測與模型的 error；記錄 uncertainty 和重複量測差異。
- 遠距縮小時檢查 mean radiance、coverage 和 transmission，不只檢查是否看不到 aliasing。

## 13. 還缺哪些目標商品資料

| 必要資料 | 用途 | 現況 |
|---|---|---|
| Yarn composition／ground-cover construction | 決定 fiber materials 與 yarn organization | UNKNOWN |
| Filament count、DPF、individual filament cross-section | filament geometry／scattering | UNKNOWN |
| Yarn cross-section、twist／covering level、hairiness | yarn envelope、orientation、occlusion | UNKNOWN |
| Relaxed／stretched course density、wale density、stitch length | knit unit-cell dimensions | UNKNOWN |
| Yarn length per fabric area、fabric thickness、areal mass | shell mass／coverage prior | UNKNOWN |
| Wale/course/biaxial tensile、shear、bending、friction、cyclic recovery | constitutive model | UNKNOWN |
| Spectral reflectance/transmittance、gonioreflectance／BRDF/BCSDF | optical parameters／LUT | UNKNOWN |
| Dye／finish、sample condition、stretch state | black appearance and absorption | UNKNOWN |
| Imaging scale、light/camera calibration、backing | reference measurements | UNKNOWN |

此清單與 HOSIERY_PHYSICS_ROADMAP.md、HOSIERY_DENIER_AND_RENDERING.md 的 material acquisition protocol 配合使用；詳細採樣表和量測流程由這兩份主文件維護，避免在本文件重複擴寫。

## 14. 研究文獻

下列論文的 publisher／journal records、作者、題名、卷頁及 DOI 已核對；均為期刊研究論文，按學術期刊 peer-review publication 引用。本文以可核實的論文摘要／書目資訊作轉述，沒有把摘要轉述當作逐字引文。英文題名附中文暫譯。

1. **Hideo Morooka, Yoichi Matsumoto, Harumi Morooka（1998）**，*A Geometric Analysis of the Stitch Form of a Circular Plain Knit Fabric Inserted Over a Cylinder*（圓筒上圓形平針織物線圈形態的幾何分析），*Textile Research Journal* 68(12)，930–936。研究以 pantyhose leg/cylinder 為對象分析 circular plain-knit stitch geometry。DOI：https://doi.org/10.1177/004051759806801208。出版來源：https://journals.sagepub.com/doi/10.1177/004051759806801208

2. **Hideo Morooka, Kiyohito Wakashima, Yoichi Matsumoto, Harumi Morooka（1999）**，*Reflective Properties of Pantyhose Cloth as Analyzed by an Image Analysis System*（以影像分析系統分析褲襪布料的反射特性），*Textile Research Journal* 69(1)，68–74。研究改變 pantyhose sample 的方向及入射／接收條件，分析反射分布。DOI：https://doi.org/10.1177/004051759906900111。出版來源：https://journals.sagepub.com/doi/10.1177/004051759906900111

3. **Hideo Morooka, Kiyohito Wakashima, Yoshiaki Azuma, Yoichi Matsumto, Harumi Morooka（1999）**，*Visual Impression and Optical Properties of Pantyhose and Tights*（褲襪與厚褲襪的視覺印象及光學性質），*Sen'i Kikai Gakkaishi / Journal of the Textile Machinery Society of Japan* 52(9)，T186–T194。J-STAGE 的作者欄位拼作「Yoichi Matsumto」，本文忠實保留來源 spelling，不自行改正。研究比較不同 yarn structure／厚度樣本的色彩、transparency 和 luminance distribution。DOI：https://doi.org/10.4188/transjtmsj.52.9_T186。出版來源：https://www.jstage.jst.go.jp/article/transjtmsj1972/52/9/52_9_T186/_article/-char/en

4. **Alec Sirikasemlert, Xiaoming Tao, Rup Dhingra（1997）**，*A Mathematical Model for Prediction of Goniophotometric Curves for Single-Jersey Knitted Fabrics*（單面平針織物測角光度曲線預測的數學模型），*Journal of the Textile Machinery Society of Japan* 50(11)，T307–T315。模型考慮 fiber refractive index、yarn/fiber cross-section、knitting angle 和 incident angle，並與 goniophotometric measurement 比較。DOI：https://doi.org/10.4188/transjtmsj.50.11_T307。出版來源：https://www.jstage.jst.go.jp/article/transjtmsj1972/50/11/50_11_T307/_article/-char/en

5. **A. Sirikasemlert, X. Tao（1999）**，*Effects of Fabric Parameters on Specular Reflection of Single-Jersey Knitted Fabrics*（布料參數對單面平針織物鏡面反射的影響），*Textile Research Journal* 69(9)，663–675。研究 multifilament model 及 yarn/fiber optical/geometric parameters 對 specular reflection 的影響。DOI：https://doi.org/10.1177/004051759906900907。出版來源：https://journals.sagepub.com/doi/10.1177/004051759906900907

6. **Samuel Poincloux, Mokhtar Adda-Bedia, Frédéric Lechenault（2018）**，*Geometry and Elasticity of a Knitted Fabric*（針織布的幾何與彈性），*Physical Review X* 8，021075。以 knitted sheet 的幾何與 yarn-level constraints 研究整體彈性。DOI：https://doi.org/10.1103/PhysRevX.8.021075。出版來源：https://journals.aps.org/prx/abstract/10.1103/PhysRevX.8.021075

7. **Tien Dung Dinh, Oliver Weeger, Sawako Kaijima, Sai-Kit Yeung（2018）**，*Prediction of Mechanical Properties of Knitted Fabrics under Tensile and Shear Loading: Mesoscale Analysis Using Representative Unit Cells and Its Validation*（以代表性單元細觀分析及驗證預測針織布的拉伸與剪切力學性質），*Composites Part B: Engineering* 148，81–92。使用 representative unit cells／mesoscale yarn representation 研究 tensile／shear properties。DOI：https://doi.org/10.1016/j.compositesb.2018.04.052。出版來源：https://www.sciencedirect.com/science/article/pii/S1359836818302439

8. **Carlos Aliaga, Carlos Castillo, Diego Gutierrez, Miguel A. Otaduy, Jorge Lopez-Moreno, Adrian Jarabo（2017）**，*An Appearance Model for Textile Fibers*（紡織纖維外觀模型），*Computer Graphics Forum* 36(4)，35–45。研究 fiber-based appearance/scattering representation，作為區別 surface microfacet 與 textile fiber scattering 的圖形學依據。DOI：https://doi.org/10.1111/cgf.13222。出版來源：https://onlinelibrary.wiley.com/doi/10.1111/cgf.13222；作者研究頁：https://graphics.unizar.es/projects/clothEGSR17/


### 14.1 同儕審查核對

- References [1]、[2]、[5] 所屬 Textile Research Journal：SAGE 官方 author guidelines 說明一般稿件經 double-anonymized peer review，且 revise／accept 前需要兩份獨立 review（Letters to the Editor 例外）：https://journals.sagepub.com/author-instructions/TRJ
- References [3]、[4] 所屬 Sen'i Kikai Gakkaishi / Journal of the Textile Machinery Society of Japan：J-STAGE journal record 明確標示 JOURNAL PEER REVIEWED：https://www.jstage.jst.go.jp/browse/transjtmsj/_pubinfo/-char/en
- Reference [6] 所屬 Physical Review X：APS 官方 author information 說明 APS journals 使用 single-anonymized peer review：https://journals.aps.org/prx/authors
- Reference [7] 所屬 Composites Part B: Engineering：HKUST institutional record 將該篇標示為 journal article／peer-review，並列出作者、卷頁和 DOI：https://researchportal.hkust.edu.hk/en/publications/prediction-of-mechanical-properties-of-knitted-fabrics-under-tens/
- Reference [8] 所屬 Computer Graphics Forum：Wiley 官方 author guidelines 說明期刊採 referee panel，並提到標準 peer-review process：https://onlinelibrary.wiley.com/page/journal/14678659/homepage/ForAuthors.html

以上是期刊／機構層級的審查制度證據，不代表研究結論已由本專案重複實驗。各篇論文本身的題名、作者、年份、卷頁與 DOI，仍以其各自 publisher／journal record 為準。

## 15. Repository source index

### Current branch

- Current HOSIERY shader：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/shaders/hosiery.hlsl
- Current shadow shader：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/shaders/hosiery_shadow.hlsl
- Skin receiver shader：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/shaders/skin.hlsl
- Hosiery geometry builder：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/geometry.c#L6140-L6690
- Stocking solver／derived data：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/stocking.c
- Renderer resource creation／shadow／upload／draw：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/renderer.c
- Mechanical model roadmap：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_PHYSICS_ROADMAP.md
- Optical/material research：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_DENIER_AND_RENDERING.md
- HTML legacy source index：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/SILK_REF.md

### Historical source

- Release1 pre-fix HLSL：https://github.com/einekuhmachtmuh/silk/blob/cfbb1c69d002025557cc187a932388e21e631a7e/shaders/hosiery.hlsl
- Microstructure reintroduction commit：https://github.com/einekuhmachtmuh/silk/commit/29f8a039ca8288391bc1c2b9d56ba0531e2d91a8
- Stretch／surface coverage decoupling：https://github.com/einekuhmachtmuh/silk/commit/f35eceb647c5f053bc6d37066c3170bb7dce9a09
- Later microstructure LOD correction：https://github.com/einekuhmachtmuh/silk/commit/214ee4338c5e768c046327f85976138e869d4346

## 16. 結論與未宣稱事項

目前可確定：

- release1 pre-fix 的 filament 是 UV scalar lane，不是 3D filament。
- 目前 branch 有兩組低振幅 UV microstructure harmonics、Gaussian filament lane、fabric tangent anisotropic GGX、view-dependent surface alpha 和獨立 skin-side shadow pass。
- 目前 garment geometry 是 surface carrier；CPU stretch 是 solver proxy；skin shadow coverage 是另一個 proxy。
- 真正可實作的下一層需要 measured knit unit cell、yarn topology、surface binding、yarn cross-section／filament information 和 optical/mechanical measurements。

目前不能宣稱：

- 已知道目標 hosiery 的 filament count、diameter、cross-section、twist、refractive index 或 absorption；
- 已知道實物的 course/wale density、stitch length、yarn length per fabric area、fabric thickness 或 porosity；
- 已校準 0.966 alpha、242×660 frequency、0.090 lane width、5.5%／3.5% diffuse modulation 或 GGX 參數；
- 現有 shadow coverage proxy 等於真實 yarn coverage；
- 新 geometry／BCSDF／shell model 已實作或已經過實機驗證。

本文的 implementation-ready 意義是：資料欄位、座標、綁定方法、幾何更新、光學分層、ownership、階段順序和驗收項目已明確；實際產品參數仍需測量，候選模型仍須 prototype 比較後選定。
