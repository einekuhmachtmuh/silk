# Garment Recovery：由穿著後下半身幾何反推褲襪放鬆版型

- 日期：2026-12-22
- 適用分支：`native-d3d11-dev`
- 文件性質：視覺推估 prototype 規格；不是已實作功能、實物量測或物理校準結果。
- 固定產品範圍：黑色 120D hosiery、既有 `elastic=65` 設定、現有預設場景與褲襪 renderer。
- 主要目標：由目前可用的下半身／褲襪支撐幾何，反推出一組可調整、可保存、可比較的 **provisional intrinsic rest metric 與平面版型**，並以既有褲襪渲染呈現其穿著後目標外形。

## 0. 決策摘要

這個 prototype 要反推的是「未穿著材料的局部尺寸與方向性度量」，再生成能供視覺檢查的 rest-pattern representation；不是從皮膚表面直接猜出唯一的自由懸垂 3D 褲襪模型。

目前可用的主要資料是穿著支撐狀態的 garment surface。當材料方向與局部 stretch 假設給定時，可以由它反推 intrinsic metric、區域 relaxed circumference 與縱向 relaxed length。但單靠穿著後曲面不能唯一決定未穿著褲襪的 3D embedding：不同彎曲形狀、皺褶、摺疊與邊界條件可以具有相同或相近的 intrinsic metric。自由懸垂形狀還需要 bending response、重力、接縫／腰頭邊界、接觸與摩擦等資料。

因此分成兩個清楚不同的輸出：

1. **Rest-pattern estimate：**由反推 metric 建立的未穿放鬆尺寸估計與 2D／panel atlas。這是本 prototype 的核心結果。
2. **Worn-target visualization：**保留現有 body-support hosiery geometry，透過目前的 hosiery renderer 顯示穿著後目標曲面。這是供視覺對照的 stretched/worn appearance，不把它宣稱為重新求解出的物理穿著平衡。

第一版不做自由懸垂 3D cloth solve、不猜測未知材料常數，也不改既有 hosiery shader、mesh topology、camera 或 pointer input。

## 1. 可用幾何與目前資料的正確語意

### 1.1 Scene geometry 來源

prototype 從與正式 app 相同的 `silk_scene_build_geometry()` 建立 `SilkSceneGeometry`，不另寫一套 profile／body evaluator。左右兩側的 `SilkStockingMesh`、`SilkGeometryMesh`、`SilkRiseStitchGraph`、pelvic saddle 與 briefs 都由同一個 scene build graph 產生。

`SilkStockingMesh` 目前包含：

- `rest_positions`：建構時產生、保持不變的 body-support hosiery surface。
- `positions`：可變動的 current positions；初始化時逐頂點複製 `rest_positions`。
- `rest_normals`、`normals`：對應初始／目前位置的法線。
- `rest_wale`：由相鄰 V rows 的 support positions 差分正規化得到的方向向量。
- `uvs`：normalized U/V chart coordinates。
- `stretch`、`indices`：目前 solver／renderer 使用的欄位與三角索引。

**重要語意：`rest_positions` 不是未穿著、無外力的 hosiery rest shape。**它是已依下半身幾何建構的 body-support surface；`positions` 初始時與它相同。它可作為本次 inverse problem 的穿著目標幾何，但不可直接當作材料放鬆幾何、布料厚度或實測 skin surface。

目前幾何 builder 在小腿／腿部路徑使用約 0.004 model-unit 的 surface offset；brief-overlap 區域另有依區域變動的 offset。這些是幾何支撐／分離設計，不是量測布厚，也不能當成 hosiery thickness。

### 1.2 U/V 與 topology

每側 leg chart 目前是 128 個 U intervals、140 個 V intervals，即 129 × 141 個 vertices。U=0 與 U=1 是環向 seam 的重複端點；一般腿筒區可沿 U 計算一整圈長度。V 沿目前 chart 的縱向參數變化，但在 saddle／rise 區域會受到 course mapping、support geometry 與 bridge construction 影響，不能把每一列都視為完整圓環。

目前以 U→course（環向）、V→wale（縱向）作為第一輪假設。此對應是低可信度的 `VISUAL_PRIOR`，不是單由 UV 欄位名稱證明的產品針織方向。prototype 必須保留 axis-swap 測試選項，並可用近距 knit／loop 外觀再檢查方向。

rise 區域不是兩條完整圓筒 chart。它由兩側 chart、reserved bridge vertices 與 canonical `SilkRiseStitchGraph` 連接。不得在 saddle rows 把單側 chart 的剩餘弧段當成完整 360° circumference；該區的 path／panel 尺寸必須沿實際 rise topology 計算。

### 1.3 反推的基準幾何

Inverse calculation 使用固定 bind/support geometry 的 `rest_positions`，而不是每幀會被 drag／solver 改動的 `positions`。這可確保同一 scene geometry hash 與同一 preset 會產生相同結果。Worn-target rendering 則照常使用目前 renderer 所讀取的 current positions。

所有長度先保留為 model-space units。現有幾何未提供可核實的 model-unit-to-metre scale，因此不可把結果轉成 cm、mm、Pa 或 N/m。

## 2. 可確定的設定、先驗與未知量

### 2.1 固定設定

| 項目 | 值 | 語意 |
|---|---:|---|
| Hosiery denier | 120D | 專案固定商品標示；只可換算該標示所指紗線的線密度 |
| Yarn linear density | 1.3333 × 10⁻⁵ kg/m | 120D 的線密度換算；不等於 fabric areal mass |
| Legacy elastic | 65 | 保留的專案設定；不是 elastane percentage、Young's modulus 或 stretch coefficient |
| Leg chart | 129 × 141 vertices／side | 現有 source geometry resolution |
| Model length unit | unknown | 不可推定為 metre 或 centimetre |

120D 不提供布料厚度、面密度、孔隙率、opacity、fiber diameter 或 filament count。若標示 120D 涵蓋多組分紗線，還須確認它指哪一個 yarn component。prototype 不從 120D 或 elastic=65 推造這些未知量。

### 2.2 初始 zone fit priors

沿用目前 intrinsic module 的六個 zone anchors 與第一輪範圍。所有 lambda range 都是低可信度 `VISUAL_PRIOR`，不是供應商規格、研究論文的直接測值或目標商品實測。Anchor y 來自目前 model geometry 的分區位置，單位是 model units。

| Zone | Anchor y | lambda_course | lambda_wale | 初始中點 (course, wale) |
|---|---:|---:|---:|---:|
| Ankle | 0.22 | 1.04–1.12 | 1.02–1.08 | 1.08, 1.05 |
| Calf | 0.87 | 1.10–1.22 | 1.03–1.12 | 1.16, 1.075 |
| Knee | 1.62 | 1.07–1.17 | 1.03–1.10 | 1.12, 1.065 |
| Upper thigh | 2.26 | 1.10–1.22 | 1.05–1.15 | 1.16, 1.10 |
| Panty／seat／rise | 3.55 | 1.16–1.30 | 1.10–1.24 | 1.23, 1.17 |
| Waistband | 3.92 | 1.18–1.32 | 1.05–1.16 | 1.25, 1.105 |

定義：

- `lambda_course`：假設穿著後 course 方向長度與放鬆長度之比。
- `lambda_wale`：假設穿著後 wale 方向長度與放鬆長度之比。
- `negative_ease = 1 - 1/lambda`：只作區域平均 fit ratio 的衍生表示，不是 local strain，也不直接輸入 shader 作 opacity multiplier。

Zone anchor 之間以連續插值取得 lambda，避免在單一 row 形成不連續的 rest metric。測試畫面可調整各 zone 的 course／wale 中點或範圍；不得將調整後的值標成 measured。

### 2.3 明確未知、不可猜成固定常數的項目

第一版不設定或反推出下列物理常數：

- 實際產品的 relaxed POM、版型裁片、前後 rise、腰頭長度與 seam allowance。
- 布料厚度、areal mass、yarn length per fabric area。
- wale/course tensile constitutive curves、biaxial response、shear stiffness、bending stiffness。
- body／hosiery friction coefficient、contact pressure、hysteresis、stress relaxation 與 recovery constants。
- 真實 yarn construction、filament count、DPF、stitch length、course/wale density。

這些可在有可追溯樣本或供應商資料後再加入。視覺擬合得到的 lambda 只能稱為 appearance-driven estimate。

### 2.4 材料力學文獻核對與可用範圍

已核對的針織物研究支持不可把褲襪當成各向同性、線性、單軸彈簧，但不能直接提供本專案這件 120D 商品的材料係數：

- Jovanović、Penava、Vrljičak（2022）對多種 polyamide／elastane plated weft-knitted fabrics 分別沿 wale 與 course 方向進行 tensile 與循環載入／卸載測試，量測 elastic limit、unrecovered elongation、elastic elongation 與 hysteresis index。其結果顯示 elastane 比例會影響 elastic region 及第五循環的 elastic elongation；但作者亦指出，在其分析的 elastane fabrics 中，elastane 比例對 hysteresis index 沒有可辨識的影響。這支持分方向、分載入歷程量測，並不支持任意指定本商品的 hysteresis 係數。研究樣本與本商品的 yarn／knit construction 未證明相同，因此只作 literature prior。
- Tekerek 等人（2019 online first；2020 卷期）以實驗研究 knitted textiles 的多尺度機械行為，支持 loop／yarn 結構與 fabric-level response 不能只用一個 scalar stretch 描述。
- Umar、Hussain、Maqsood（2016）研究 polyamide/elastane compression-sportswear knitted fabrics 的機械與壓縮性質；結果將 elastane linear density 與 course density、areal density、recovery、compression 及 stretch／elongation response 聯繫起來。此研究對本專案材質類型較接近，但並非本商品的 tech pack 或同批樣本。
- du Pasquier 等人（2026）提出 weft-knitted fabric 的多層級機械建模與計算設計框架，支持以實驗資料約束 homogenized／multiscale 模型，而非從 denier 單獨反推出 shell modulus。

因此這輪只把六區 lambda_course／lambda_wale 當作 VISUAL_PRIOR 的 fit parameters。沒有將文獻中的模數、load、伸長率或 elastane 含量移植為本商品係數；也沒有新增 bending、shear stiffness、density、friction 或 hysteresis constants。取得樣本後，應至少分別量測 course／wale tensile response、biaxial response、in-plane shear、bending 及 load–unload cycles。ISO 20932-1:2018 可作 fabric elasticity strip-test 的標準方法起點，但單軸 strip test 不能取代雙軸／剪切測試。

## 3. 反推計算

### 3.1 從穿著目標度量反推 intrinsic rest metric

對每個有效三角形，使用其三個 support positions 與 UV coordinates 建立局部 body metric。以 U、V 方向的局部微分記為 `P_u`、`P_v`：

- `g_body_uu = dot(P_u, P_u)`
- `g_body_uv = dot(P_u, P_v)`
- `g_body_vv = dot(P_v, P_v)`

將 U→course、V→wale 及局部 lambda 假設代入，得到：

- `g_rest_uu = g_body_uu / lambda_course²`
- `g_rest_uv = g_body_uv / (lambda_course * lambda_wale)`
- `g_rest_vv = g_body_vv / lambda_wale²`

這是以方向性 stretch 假設反推的 **intrinsic material metric**。它足以估計每個 element 在未伸長狀態下的局部長度與剪切度量，但不是一組應力、彈性模數、彎曲係數或自由 3D shape。

每個 element 計算前須驗證 finite values、UV differential、body metric 正定性及 rest metric 正定性。若 body metric 不是 positive-definite，或 rest metric determinant 不符合既有 intrinsic path 使用的 1e-18 guard，該 element 標記 invalid 並輸出完整診斷；不能用 abs(det)、任意 epsilon 或篡改三角形位置將其轉成有效資料。相對 determinant 小於 1e-10 目前只列為 ill-conditioned warning，仍保留 positive metric 與 source triangle 診斷；這個警告門檻不是材料常數，也不是本商品的實驗 cut-off。 所有尚未進入計算階段的數值欄位輸出 NaN；body metric 的已計算分量與 determinant 即使在正定性 guard 失敗時仍會保留，避免 0 被誤認為量測結果。

### 3.2 由 metric 推回 relaxed POM

一般腿筒 row 的穿著後周長，直接由實際 chart positions 沿 U seam intervals 累加，不使用早期 profile-only approximation。若 lambda 沿周向近似常數，可用：

`C_rest(row) = C_worn(row) / lambda_course(row)`

若 lambda 隨周向位置變化，則逐 segment 計算：

`C_rest(row) = sum_j(length_worn_segment(j) / lambda_course(segment_midpoint(j)))`

縱向同理。對每條有效 U column，逐 V segment 計算：

`L_rest(column) = sum_r(length_worn_segment(r) / lambda_wale(segment_midpoint(r)))`

跨越無效／reserved vertices 的 segment 不得直接累加；需依實際 chart／rise graph mapping 判定其是否屬於連續 material path。第一版 CSV 仍逐列輸出可用 segment 數及 full_ring flag；只有完整 128-segment U ring 才納入平均周長摘要。縱向 CSV 同樣輸出 full_column flag；只有完整 113-segment V column 才納入平均軸向摘要。所有計算結果保留 model-space units。

報告另輸出 ordinary-leg 的無量綱平放寬長 proxy：

`r_leg = (0.5 * mean relaxed circumference) / mean relaxed axial length`

其中周長平均只取完整 U rings，軸向長度平均只取完整 V columns，範圍均止於 saddle start row。0.5 是圓筒平放時前後兩層重合的理想化近似；這個指標只描述普通腿筒，不能代表 panty／seat／gusset／waistband 的實際裁片寬度，也不是完整產品輪廓的 pixel-fit loss。若比較逐高度形狀，仍須查看 `pom.csv`，不可只看單一平均值。

### 3.3 由 rest metric 產生可視覺檢查的 2D pattern

第一版先支援兩條普通 leg charts，按各 element 的 rest metric 建立 2D atlas：

1. 對每個有效三角形，由 rest metric 與其 UV edge differences 計算三條 rest-edge lengths。
2. 以 seam correspondence、相鄰三角形共享頂點、固定 anchor 與 chart boundary constraints 建立 2D unfolding。
3. 以 edge-length residual 最小化求得 2D vertex positions；每個 element 的 shear／off-diagonal metric term 仍必須參與目標 edge lengths。
4. 對無法在 2D 平面完全保持全部 rest-edge lengths 的 chart，保存 residual 並以 debug heat map 顯示，不把 flattened result 宣稱為無失真的幾何展開。
5. 左右腿 chart 分開輸出；rise／panty panel 暫以獨立診斷區表示，待 rise topology 的有效性政策確定後才把兩側合併成完整 pattern。

目前 CPU prototype 的 atlas 只做第一階段近似：先依每列及每欄的平均 rest segment length 建立平面初值，再對共享 triangle edges 做固定權重（0.35）的迭代 edge-length relaxation；當目標邊長大於目前邊長時，兩端點沿邊方向分開移動，反之靠近。預設 80 iterations，最多 500。最初兩個 atlas vertices 固定以約束剛體自由度。程式輸出 mean／RMS／max edge relative residual 及依 source UV orientation 判斷的 inverted triangle count。它不是完整 constrained least-squares／isometric unfolding solver，也沒有保證全域收斂；edge residual 與 inversion 數字是必要診斷，不能以 SVG 外觀代替。 目前 correction direction、source winding 與 unevaluated metric diagnostics 已經過 source review；實際 numerical convergence 仍待 target run。

這個 2D atlas 是材料度量與 POM 的視覺化，不是自由懸垂的 3D 未穿褲襪。若後續需要 3D relaxed garment，必須另行選定 embedding／pattern-to-3D 方法，並以 bending、重力、邊界與接觸模型求解；不能只把當前 body surface 沿法線縮回某個固定百分比。

### 3.4 Material point correspondence 與 worn-target 回映

反推 metric 不只需要 body support surface，也需要知道「穿著後的哪個位置，對應到未穿材料上的哪個 material point」。現有 chart UV 與 rise graph 提供一個可重複的 topology correspondence，但不能證明穿著過程中沒有切向滑移或材料重新分配。摩擦、接縫與邊界資料不足時，material correspondence 本身也是未知量。

第一版採用固定的 source chart correspondence 作為明確的幾何先驗：

- 每個 rest-atlas vertex／element 保存 source `chart_index`、`vertex_index` 或 source triangle + barycentric weights，以及原始 UV。
- U/V 對 course/wale 的方向假設與 lambda prior 一起寫進 preset；不得把它們稱為由 body geometry 唯一推得。
- 對 atlas vertex 可回查其 source worn-target point，顯示該點的 lambda、zone 與 element residual。
- Worn-target rendering 直接讀取原始 support mesh/current positions 與既有 hosiery attributes；atlas coordinates 不寫回原始 scene mesh，也不以它們重建假的 3D rest embedding。

此固定 correspondence 只為第一版 inverse fit 提供 deterministic mapping，不代表材料實際上完全 no-slip。若日後要估計切向 slip／材料重分配，必須加入摩擦、邊界／seam 條件或外部可觀測的材料標記；不能只從單張穿著後幾何猜出唯一 correspondence。

### 3.5 本分支已知的 rise-bridge 例外

目前 intrinsic bake 的 production geometry diagnostic 已定位到 left chart 的第一個 appended rise-bridge triangle：element 34176，vertices=(15947,15818,14916)，support area 約 1.11×10⁻¹⁹ model-unit²；當時 body metric determinant 約 −4.66×10⁻¹⁰。這是非正定／近零面積的 support element，不是 lambda prior 可修正的材料參數問題。

其真正原因是否為 topology 中允許的零面積邊界面，或 bridge station／bow construction 需要修正，目前仍未決定。prototype 必須：

- 保留原始 vertices、indices、triangle order、winding 與 rise graph。
- 將 invalid triangle 標成明確的 topology／metric diagnostic，顯示 element index、vertex indices、edge lengths、area、determinant 與所在 bridge band。
- 不將 invalid element 放入 metric fitting／2D unfolding 的有效 element 集合；畫面中仍可顯示它的原始位置與診斷標記。
- 不靜默刪面、不移動 vertex、不放寬 determinant threshold，也不假定其餘 rise triangles 都有效。
- 第一階段的可靠 POM／pattern 結果以通過幾何檢查的普通 leg-chart elements 為主；rise、panty、waist transition 必須在報告中列出 coverage 與未解問題。

目前 P2 intrinsic asset 尚未成功 bake，P3 dressing solve 尚未實作。因此 prototype 不依賴 `intrinsic_rest_v1.bin`；它直接呼叫既有 `silk_profile_initialize`、`silk_geometry_build_stocking_mesh` 與 `silk_geometry_build_rise_stitch_graph`，在自己的 `SilkRegarmentFit` 中 own 兩份來源 `SilkStockingMesh`、rise graph 與 derived diagnostics。它沒有複製另一套 profile／body geometry evaluator，也不修改正式 scene 的 geometry。

## 4. Prototype app 架構

### 4.1 建置與程式隔離

第一版是獨立 CPU command-line diagnostic，而非 D3D11 GUI：

- source：tests/regarment.c
- target：tests/regarment.exe
- Makefile target：recover；編譯器使用與既有 tests 相同的 C11／warnings-as-errors 設定。
- build entry：bash scripts/build.sh recover。該模式只編譯並執行 recovery CLI，不觸發 intrinsic asset bake、完整 regression、release package 或 D3D shader build。
- 執行預設輸出：`tests/regarment/`；這是 repository 中刻意保留的診斷結果目錄。

此隔離讓 R0–R3 CPU diagnostic 可以在 P2 rise-bridge asset bake 仍 blocked 時獨立開發；但它不豁免正式 debug 的完整 regression，也不代表已通過 UCRT64 target build。原有 debug、release 行為維持不變；clean 同時清除 recovery executable。

### 4.2 Data ownership

- SilkRegarmentFit 擁有兩份由既有 geometry builders 產生的 SilkStockingMesh、canonical SilkRiseStitchGraph、每個 source triangle 的 metric／validity、2D atlas、edge constraints、POM、geometry hash 與 preset hash。
- 輸入幾何由既有 profile／geometry builder 計算；本程式不寫回正式 SilkSceneGeometry、renderer mesh 或 shader attributes。
- 不覆寫 source rest_positions、positions、uvs、indices、rest_wale 或 stretch；不修改 topology／triangle order／winding。
- 程式正常 cleanup 只釋放自己建立的 chart arrays、rise graph 與兩份 stocking meshes；profile、arch lookup 與 course map 是固定大小 value data。
- D3D11 resources、camera 與 Win32 pointer lifecycle 完全不在此 CLI 的 ownership 範圍。

### 4.3 第一版 CLI 輸出與未實作範圍

CLI 執行後輸出：

| 檔案 | 內容 |
|---|---|
| report.txt | geometry／preset hashes、zone／axis／iteration 設定、triangles validity、rise diagnostics、atlas residual、POM summary 與限制 |
| preset.csv | schema、algorithm ID、source branch、hash、120D／legacy elastic label、model-unit unknown、axis mapping、各 zone ranges／midpoint／provenance |
| pom.csv | 每個 row 的 height、worn/rest circumference、mean lambda、valid segments、full-ring flag |
| axial_pom.csv | 每個 U column 的 worn/rest axial length、valid segments、full-column flag |
| metrics.csv | 每個 source triangle 的 indices、bridge station mapping、validity/failure、zone、lambda、support area/quality/edge lengths、UV determinant、body metric、rest metric |
| worn_front.svg | 原始兩腿 support geometry 的 front projection，invalid source triangles 以紅色顯示 |
| rest_atlas_left.svg、rest_atlas_right.svg | ordinary leg charts 的 provisional 2D atlas；invalid element 紅色標示 |

CLI 參數：`--preset FILE` 載入本工具輸出的 schema-1／`regarment-cpu-atlas-v3` preset；載入時核對六個 zone、anchor 與 VISUAL_PRIOR 欄位，並同步載入 `course_min`／`course_max`／`wale_min`／`wale_max` 搜尋範圍及 `lambda_course`／`lambda_wale` 中點，再以目前輸入重新計算 geometry／preset hash。四個範圍欄位用於記錄及跨輪 round-trip，不會自動限制 lambda 或充當 optimizer bounds；實際 metric 仍只由當前 lambda 中點計算。`--set-zone NAME:COURSE:WALE` 可重複調整六區方向性 lambda；參數依命令列順序套用，因此放在 `--preset` 之後的覆寫會優先。`--axis-swap` 比較 U/V 對應互換；`--iterations 0..500` 控制 atlas relaxation；`--out DIRECTORY` 指定輸出位置。Recovery CLI 的 course lambda 輸入範圍目前為 [0.75, 3.5]，wale lambda 為 [0.75, 2.0]；course 上限是可調整的搜尋 guard，不是材料物理上限。所有 lambda 仍標記 VISUAL_PRIOR；此工具不會讀取或自動擬合目標商品照片，也沒有自動最佳化／參數搜尋器。 **輪廓界線：**`worn_front.svg` 直接繪製固定的 `SilkStockingMesh.rest_positions`，不是由 lambda 重建的穿著平衡；改變 lambda 會影響 rest metric、POM 與 2D rest atlas，不會改變 `worn_front.svg` 的穿著表面輪廓。要擬合商品圖中的穿著後 3D 形狀，仍需後續 image-conditioned geometry／dressing-solver 工作，不能把目前的 2D atlas 視為已完成該目標。

第一版不實作 D3D11 view modes、視窗／hotkeys、free-hanging 3D garment、gravity、bending、friction、contact、dressing equilibrium 或 runtime solver；這些仍是 R4／P3 之後工作。

### 4.4 Preset 與可重現性

Preset 包含 schema version、algorithm ID（目前 `regarment-cpu-atlas-v3`）、source branch、geometry hash、preset hash、120D、legacy elastic 65、unknown model-unit scale、axis mapping、atlas iteration count、zone anchors／ranges／midpoints 與 VISUAL_PRIOR provenance。Preset hash 逐欄位計算，不把 struct padding 或字串 pointer 納入 hash。相同 geometry、algorithm ID、axis mapping、iterations 及 zone parameters 應產生相同 preset hash；這項 determinism 尚待目標端執行驗證。

report.txt、CSV 與 SVG 預設寫入 `tests/regarment/`，並由使用者明確保留作可比較的診斷紀錄；`--out DIRECTORY` 可將候選版本分流至獨立目錄，避免覆寫基準結果。這些資料不包進 release package。圖面結果只供固定條件下後續人工 A/B；沒有可讀取的 reference image／實物 POM 時，不得宣稱視覺擬合已完成。

### 4.5 第一輪商品照片導向的平放輪廓先驗（2026-12-22）

目標圖已納入 repository：`ref/8447658270157-1.png`。它是正面、平放的完整褲襪照片，含較不透的 panty／seat 區與兩條腿筒。圖像可用來建立視覺先驗，但這不是穿著中的 body pose，也不能直接當作 relaxed POM 的量測值。

對普通圓筒腿段，先採一個明確、可推翻的平放近似：前後兩層重疊時，單腿平放寬度約為未拉伸周長的一半。因此比較的 dimensionless profile 指標為：

`r_flat = (C_rest / 2) / L_rest`

這裡的 `C_rest` 是完整 U ring 的 relaxed circumference，`L_rest` 是同一 leg chart 的 relaxed axial length。它只適用於普通腿筒，不能用來替 rise／panty panel 推完整寬度。依目前照片的單腿寬度與腿長作人工視覺估計，第一輪目標約為 `r_flat = 0.16–0.18`；沒有執行 PNG pixel segmentation，也沒有把照片像素轉成實際尺寸。

新增 candidate input：`tests/regarment/target_8447658270157-1_candidate_01.csv`。六區參數如下；所有數字都標為低可信度 `VISUAL_PRIOR`，不是實物量測或研究論文的材料係數：

| Zone | lambda_course | lambda_wale | course negative ease |
|---|---:|---:|---:|
| ankle | 1.28 | 1.045 | 21.9% |
| calf | 1.78 | 1.055 | 43.8% |
| knee | 1.72 | 1.065 | 41.9% |
| upper_thigh | 1.75 | 1.080 | 42.9% |
| seat_rise | 1.88 | 1.120 | 46.8% |
| waistband | 1.84 | 1.075 | 45.7% |

參數選擇理由是讓放平後的腿筒較窄長，同時保留 ankle→calf→thigh 的分區比例；course 方向的收縮增加較多，wale 方向只作小幅調整。使用既有 `pom.csv`／`axial_pom.csv` 作逐列一階估算，候選的 mean relaxed circumference 約由 1.55065 降至 1.04924 model units（約 −32.3%）；half-circumference／axial-length proxy 約由 0.2616 降至 0.1744。候選 axial length 約 3.0088 是依平均 `lambda_wale` 比值外推的 pre-run estimate，不是 CLI 新輸出。正式數值必須以 candidate rerun 的 CSV／report 為準。

為保留原 baseline，candidate rerun 必須輸出至新目錄，不可覆寫 `tests/regarment/`。現在 `recover` target 支援環境變數 `REGARMENT_ARGS`，可直接這樣執行：

```sh
REGARMENT_ARGS='--preset tests/regarment/target_8447658270157-1_candidate_01.csv --out tests/regarment/target_8447658270157-1_candidate_01_run01' bash scripts/build.sh recover
```

這個 candidate 只針對普通腿筒的 dimensionless 平放比例。現有 POM 仍只覆蓋 saddle start row 以下完整 U rings；目前 2D atlas 不包含完整 panty／gusset 展開，invalid rise-bridge elements 也仍保留診斷而不修補。因此即使 `r_flat` 落入照片估計範圍，也不代表整件褲襪輪廓已匹配。下一輪需檢查實際 candidate SVG／CSV，再按各高度寬度輪廓修正六區參數，不能只用單一平均比值宣稱完成。

### 4.6 candidate_02 run01 實際輸出回讀（2026-12-22）

repository 已包含 tests/regarment/target_8447658270157-1_candidate_02_run01/。本節以實際 report.txt、preset.csv、pom.csv、axial_pom.csv 與 metrics.csv 為準，不再沿用先前的 pre-run estimate。

candidate_02 的 course lambda（ankle／calf／knee／upper_thigh／seat_rise／waistband）為 1.05／1.70／1.45／2.00／2.00／1.84；wale lambda 維持 1.045／1.055／1.065／1.080／1.120／1.075。輸入、輸出 preset 的 geometry hash 均為 d72cdeb6cd40b2af，run01 的 preset hash 為 9aace3eb05738356。

| 實際 report 指標 | left | right |
|---|---:|---:|
| Mean worn circumference（model units） | 1.787333705 | 1.787443970 |
| Mean relaxed circumference（model units） | 1.068361345 | 1.071936438 |
| Mean worn axial length（model units） | 3.204422076 | 3.226107155 |
| Mean relaxed axial length（model units） | 2.997364167 | 3.017884641 |
| Idealized ordinary-leg proxy | 0.178216807 | 0.177597318 |
| Valid／total metric elements | 34,962／34,976 | 34,961／34,976 |
| Invalid rise-bridge elements | 14 | 15 |
| Ill-conditioned positive metrics | 2 | 1 |
| Atlas triangles／invalid triangles | 28,928／0 | 28,928／0 |
| Atlas inverted triangles | 1 | 0 |
| Edge residual mean／RMS／max | 1.604%／2.784%／25.510% | 1.436%／2.632%／25.346% |

以實際 pom.csv 每列的 estimated_relaxed_circumference_model_units 直接計算 W(row)=C_rest(row)/2，left/right 的平放寬度 max/min 為 1.575／1.554。也就是說，candidate_02 的平均 proxy 雖約 0.178，沿高度的腿筒寬度仍變化過大；不能只因平均 proxy 落在舊的人工估計範圍，就認定照片輪廓相符。

metrics.csv 亦確認兩側第一個 rise-bridge invalid element（element 34176）均為 body-metric-not-positive-definite；support area 約 1.1117e-19，body metric determinant 約 -4.6566e-10。這是既有 support geometry 的退化，並非改動 lambda 即可修正。報告仍保留 invalid elements，沒有刪面、改 winding 或放寬 determinant guard。Atlas 的最大 edge residual 仍約 25%，left 仍有一個 inverted triangle，因此 R3 尚未達幾何展開驗收。

### 4.7 第三輪 seat／rise course prior（2026-12-22）

新增 tests/regarment/target_8447658270157-1_candidate_03.csv。本輪只調整 seat_rise.lambda_course：由 2.00 提高到 2.90；其餘五區 course lambda 及全部六區 wale lambda 均沿用 candidate_02。這樣可隔離測試上段腿筒的環向縮放，不把縱向長度變更混進同一輪。

lambda_course=2.90 對應的 derived negative-ease 比例約為 65.5%（1 - 1/2.9），數值偏激進，僅是為了貼近照片寬度 profile 的低可信度 VISUAL_PRIOR，不是 120D 針織布的實測 stretch、stress 或 constitutive coefficient。為讓此候選可載入，tests/regarment.c 的 recovery-only CLI course lambda guard 從 2.0 擴至 3.5；wale guard 仍為 2.0。這個 3.5 只是 parser/search guard，不是材料物理上限；不影響 production app。

用 candidate_02 run01 的逐列 POM，以 C_worn(row)=C_rest(row)×lambda_course,old(row) 回推同一列 worn circumference，再用新六區 course interpolation 估算 candidate_03 寬度。第一階結果：

| 指標（candidate_03 預估，非 CLI 輸出） | left | right |
|---|---:|---:|
| Flat-width max／min | 1.198 | 1.181 |
| Mean flat width（model units） | 0.509019 | 0.511449 |
| Ordinary-leg proxy（沿用 run01 axial mean） | 0.169822 | 0.169473 |

此估算假設 row-mean lambda 可代表每一完整 U ring，精確值仍以 candidate_03 實際 CLI 輸出為準。target PNG 尚未做 pixel segmentation、尺寸標定或 contour extraction；完整 panty／seat／gusset／rise 也尚未建立可用的完整 panel atlas。candidate_03 只是下一輪普通腿筒視覺試驗，不代表整件褲襪已匹配。

在 MSYS2 UCRT64 執行下列命令，結果寫入新的目錄；不要覆寫 candidate_01／candidate_02：

```sh
REGARMENT_ARGS='--preset tests/regarment/target_8447658270157-1_candidate_03.csv --out tests/regarment/target_8447658270157-1_candidate_03_run01' bash scripts/build.sh recover
```

candidate_03 尚未在本環境 build／run；目前不存在其 report、CSV 或 SVG。下一次回饋須核對 preset hash、逐列 POM、axial POM、invalid metric、atlas edge residual／inversions，再判斷是否保留 2.90。
## 5. Camera、pointer 與既有互動契約

Diagnostic app 必須使用同一份 `SilkCamera` 與既有 Win32 pointer path，不得自建 camera math 或改寫滑鼠事件語意。視圖切換、zone 調整、atlas 顯示與 preset 載入均不得重新初始化或重置 camera。

必須維持：

- 空白區左鍵拖曳：yaw／pitch 旋轉，兩者均可自由調整；不得加入 HTML 式狹窄 pitch clamp。
- 右鍵拖曳：沿 camera screen-right／screen-up 平移，不是固定 world X/Y 平移或 orbit。
- 滾輪：orthographic zoom，`zoom_factor` 限制 1–8，並保持游標下 view-plane anchor；不得改變 eye-focus radius。
- zoom 後 pan、viewport resize、pointer 位於 non-client 區域時的既有處理。
- capture loss、focus loss、cancel mode、window close 與 resize 時的 pointer-owner cleanup。
- 左鍵 hosiery drag 與 outer-skirt drag 若在 diagnostic mode 保留，仍沿用各自既有 owner；不可把它們併入 camera state 或 recovery solver state。

Recovery view 不得透過攔截／吞掉既有 mouse messages 來簡化渲染。任何新增 hotkey 只處理視圖／preset，不可改變上述相機操作。

## 6. 實作順序

### R0 — 凍結輸入與幾何檢查

- 由既有 scene builder 建立 bind/support geometry。
- 對兩側 stocking charts 計算 geometry／topology hash、有效 triangle count、degenerate／non-positive metric count。
- 對照 rise graph 的 copies、adjacency、faces 與 chart indices。
- 以 `rest_positions` 作固定 inverse input；current `positions` 只供互動畫面顯示。

完成條件：相同 source／preset 下輸入 hash 與 diagnostics 可重複；不更動原始 scene mesh。

### R1 — Zone prior 與 POM recovery

- 加入上述六個 zone anchors 與 lambda ranges。
- 逐 element／segment 插值 `lambda_course`、`lambda_wale`。
- 先對普通 leg rows 計算 worn circumference、estimated relaxed circumference 與 per-column axial lengths。
- 對 saddle／rise 不套用完整圓環假設；輸出未涵蓋區域與拓樸警告。

完成條件：每個 POM 都能追溯到 vertex／edge range、zone interpolation、lambda、單位與 provenance。

### R2 — Per-element intrinsic metric

- 實作 §3.1 的 body/rest metric。
- 驗證有限值、正定性、尺度相對 determinant、triangle area 與 UV／support triangle quality。
- 保存 invalid reason 與 element-level diagnostics，不自動修正 input geometry。

完成條件：所有有效 element metric 可重建；invalid elements 有明確分類與定位，無 NaN 被寫入可用 atlas。

### R3 — 2D rest atlas

- 先建左右 ordinary leg charts 的 metric-based 2D unfolding。
- 以 shared-edge lengths、seam correspondence 與 anchor constraints 最小化 metric residual。
- 產生 per-element residual heatmap；rise／panty panel 先保持獨立與未完成標示。
- 將展開面積、周長、軸向尺寸與 POM 統計輸出到 preset report。

完成條件：同一輸入 deterministic；所有近似失真都有數值，不以圖看起來平順代替幾何檢查。

### R4 — D3D11 visual diagnostic

- Worn target 直接使用既有 hosiery renderer／shader。
- Rest atlas 使用獨立 debug geometry path。
- 加入 Worn／Rest／Compare／Metric display modes 與 test-only hotkeys。
- 不修改正式材質模型、不改 camera／input ownership。

完成條件：同一 camera state 可切換視圖；既有 camera／pointer contract regression 全部保留。

### R5 — Visual calibration loop

固定 body pose、camera、light、background、exposure 與 view，逐一調整 zone lambda。每次保存 preset 與 geometry hash，至少比較：

- front、side、back、3/4 views 的穿著輪廓。
- ankle、calf、knee、upper thigh、seat/rise、waist transitions。
- rest atlas 的區域周長、縱向長度、panel continuity 與 edge residual。
- axis swap、zone range endpoints、zone midpoint 三種 sensitivity cases。

視覺相似只代表目前場景與 rendering 條件下的 appearance fit；沒有實物 POM／力學資料時，不得宣稱找到唯一真實版型或材料參數。

## 7. 驗證與驗收

### Geometry／metric

- Geometry hash、vertex／index counts、rise graph counts 在固定 source 下穩定。
- 所有輸出 finite；每個有效 element 的 rest metric positive-definite。
- 對 UV seam duplicate、zone boundaries、saddle cut、reserved vertices、rise copies／faces 作獨立測試。
- Invalid triangle 不得被 abs determinant、隨意位置 offset 或 tolerance 放寬掩蓋。
- Atlas edge-length residual、area distortion、POM error 以數值報告；保留每種 metric 的單位與定義。

### Rendering

- Worn target 使用原有 hosiery mesh、vertex attributes、HLSL、CSO、blend/depth/cull/shadow path。
- 對照 build 前後相同 body pose／camera／lighting 的 worn-target image；任何差異都須能歸因於 diagnostic render path，不得把改過的 shader 畫面當成相同 baseline。
- Rest atlas 以獨立 debug pass 顯示；不得覆蓋原 mesh positions 或其 shader attributes。

### Camera／interaction

- 回歸 yaw、pitch、right-button pan、wheel zoom 1–8、cursor anchor、zoom 後 pan、resize、non-client pointer handling。
- 回歸 pointer capture／focus cancellation／window close。
- 測試模式切換與 preset 調整前後 camera state 不變。
- 如果保留 hosiery／skirt drag，確認兩者仍各自使用既有 drag owner，且 drag 不改變 inverse input 的 immutable support geometry。

### Platform

- 以 `scripts/build.sh recover` 在 MSYS2 UCRT64 建置 diagnostic executable 與所需 CSO／textures。
- 另由 `scripts/build.sh debug` 執行正式完整 regression／package／verify；兩個結果分別記錄，不以 recovery app 成功啟動代替 regression PASS。
- 在目標 Windows／D3D11.1 runtime 做實機視覺檢查；目前對話工作環境沒有執行該 build、app 或 GPU capture，因此本文不宣稱任何 target-side PASS。

## 8. 明確不做的事

- 不把 `SilkStockingMesh.rest_positions` 改名或重新解讀成真正 relaxed garment geometry。
- 不把 body-support offset 當布料厚度。
- 不將目前 P2 `intrinsic_rest_v1.bin` 當成必定可用的 input；目前 production rise-bridge metric 有已知失敗。
- 不刪除／重排 rise triangles，不修 mesh／UV／topology 來迎合 inverse solver。
- 不建立未經材料資料支撐的 bending、tensile、friction、mass、thickness 或 viscoelastic constants。
- 不用單一 scalar stretch 驅動 strain、stress、opacity、porosity 與 reflection。
- 不做全局 quasi-static dressing solve 或 runtime physical garment solver；那屬於後續 P3/P4 工作。
- 不新增正式產品 UI、材質選單、額外衣物或改動短裙／場景 scope。
- 不改既有 camera／pointer 互動，不複製第二套相機實作。

## 9. 目前狀態與下一步

截至 2026-12-22，本分支具備 R0–R3 CPU inverse-fit diagnostic source；repository 已保存 candidate_01/run01 與 candidate_02/run01 的實際輸出，並新增 candidate_03 輸入候選。這些狀態不代表 R0–R3 已通過完整驗收。

- R0–R3：既有 profile／stocking／rise builders、六區 lambda、per-triangle metric、POM 與 ordinary-leg 2D atlas source 已存在。診斷會保留 invalid element，不修補或刪除 source geometry。
- candidate_02/run01 的實際 ordinary-leg proxy 為 left/right 0.178216807／0.177597318；逐列 flat-width max/min 為 1.575／1.554。metric valid／total 為 34,962／34,976 與 34,961／34,976；invalid rise-bridge elements 為 14／15；atlas inverted triangles 為 1／0；max edge residual 約 25.510%／25.346%。局部 atlas 失真仍大。
- tests/regarment/target_8447658270157-1_candidate_03.csv 只把 seat_rise.lambda_course 改為 2.90；以 candidate_02/run01 的 row POM 作第一階估算，flat-width max/min 約 1.198／1.181、proxy 約 0.169822／0.169473。這些是 pre-run estimates，尚非 CLI 數據。
- Recovery-only tests/regarment.c 已把 course lambda 的 parser guard 從 2.0 放寬至 3.5，wale guard 維持 2.0；此上限只供 visual-prior 試驗，不是實際材料限制。沒有改 production C/HLSL、geometry、UV、indices、rise topology、intrinsic asset、solver、renderer 或 runtime。
- POM 的完整 U rings 與 V columns 均只計到 saddle start row 以下；panty／seat／rise 尚未展開。因此任何 ordinary-leg proxy 都不能代表完整褲襪平放輪廓。
- 本對話環境沒有 MSYS2 UCRT64／MinGW-w64／Windows runtime，未執行 source compile、scripts/build.sh recover、candidate_03 CLI 或新 SVG 生成。candidate_03_run01 目前不存在，不能宣稱 build／run／preset round-trip 或 visual acceptance PASS。
- tests/debug.log 是 0 bytes；tests/compile.log 是既有 Debug／Release build/regression/shader/PE audit 記錄，不包含 recover。兩份人工 log 均未修改，也不能作為本次 recovery source 修改的驗收證據。
- R4 D3D11 diagnostic UI、完整 panty／rise atlas、P3 quasi-static dressing、worn-equilibrium asset／runtime loader，以及像素分割／尺寸標定仍未完成。P2 intrinsic asset 的 rise-bridge degeneracy 也未被本輪處理。

下一步在 MSYS2 UCRT64 執行 §4.7 的 candidate_03 命令，檢查實際 report／POM／axial POM／metrics／SVG，再決定下一輪參數；不要以本輪預估值替代實際輸出。
## 10. Source references

### Peer-reviewed knitted-textile mechanics literature

- Tea Jovanović, Željko Penava, Zlatko Vrljičak, “Impact of the Elastane Percentage on the Elastic Properties of Knitted Fabrics under Cyclic Loading,” Materials, 15(19), 6512 (2022), published 2022-09-20. DOI: https://doi.org/10.3390/ma15196512. Supports direction-aware and cyclic loading/recovery diagnostics; not a coefficient source for this product.
- Emine Tekerek, Dani Liu, Brian Wisner, Melvin Mathew, Nestor Castaneda, Mustafa Oncul, Antonios Kontsos, “Experimental investigation of the multiscale mechanical behavior of knitted textiles,” Material Design & Processing Communications, 2(1), e106 (2020; first published 2019-09-03). DOI: https://doi.org/10.1002/mdp2.106. Supports multiscale experimental characterization of knitted textile mechanics.
- Jawairia Umar, Tanveer Hussain, Muhammad Maqsood, “Modeling the mechanical and compression properties of polyamide/elastane knitted fabrics used in compression sportswear,” Journal of the Textile Institute, 107(10), 1240–1252 (2016; first published online 2015-10-15). DOI: https://doi.org/10.1080/00405000.2015.1100805. Relevant to polyamide/elastane knitted compression fabrics; not the same verified product or construction.
- Cosima du Pasquier, Sehui Jeong, Pan Liu, Susan Williams, Nour Mnejja, Allison M. Okamura, Skylar Tibbits, Tian Chen, “Multi-level mechanical modeling and computational design framework for weft knitted fabrics,” Extreme Mechanics Letters, 82, 102423 (2026). DOI: https://doi.org/10.1016/j.eml.2025.102423. Supports experimental and multilevel mechanical-modeling approaches for weft-knitted structures.

### Measurement standard

- ISO 20932-1:2018 — Textiles — Determination of the elasticity of fabrics — Part 1: Strip tests. Official standard: https://www.iso.org/standard/69489.html. A strip test is a starting point and does not by itself characterize biaxial tension, in-plane shear or bending.

以下均為本 branch `native-d3d11-dev` 的 repository source／design references；它們用於確認本專案目前的資料與互動契約，不是學術研究，也不代表設計中的 recovery app 已存在。

- [WORK_PROMPT.txt — 固定 scope、建置與 camera／pointer 契約](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/WORK_PROMPT.txt)
- [geometry.h — SilkStockingMesh 與 SilkRiseStitchGraph](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/geometry.h#L366-L434)
- [geometry.c — stocking chart construction、support positions、UV 與 rise bridge](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/geometry.c#L6140-L6379)
- [geometry.c — tights support surface sampling](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/geometry.c#L2312-L2465)
- [scene.c — shared scene geometry build order](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/scene.c#L783-L878)
- [hosiery_intrinsic.c — six-zone priors and intrinsic metric construction](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/hosiery_intrinsic.c#L275-L681)
- [TIGHTS_SHADER_TO_REAL.md — intrinsic rest／worn equilibrium separation and visual-prior POM inference](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/TIGHTS_SHADER_TO_REAL.md)
- [HOSIERY_PHYSICS_ROADMAP.md — P0–P8 stages and current P2/P3 boundary](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/HOSIERY_PHYSICS_ROADMAP.md)
- [IMPLEMENT_PLAN.md — target architecture, ownership and validation policy](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/IMPLEMENT_PLAN.md)
- [camera.c — rotation, cursor-anchored zoom, camera-basis pan and orthographic projection](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/camera.c#L120-L426)
- [win32_app.c — existing Win32 pointer dispatch, capture and resize lifecycle](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/win32_app.c#L241-L780)
- [renderer.c — existing renderer initialization, hosiery attributes and draw path](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/src/renderer.c)
- [hosiery.hlsl — existing hosiery shader input and rendering path](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/shaders/hosiery.hlsl)
