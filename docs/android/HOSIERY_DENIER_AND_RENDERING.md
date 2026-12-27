# 褲襪丹尼數、紡織測量與即時渲染模型研究報告

> **Android branch 適用設定：固定黑色 120D、elastic 65。** 原始文件中其他 branch 的 temporary denier override 僅屬歷史比較測試，不適用於 `native-armv8-dev`。120D 作為產品／紗線標稱值保留；若進入 SI 物理模型，應轉成線質量密度 λ=1.333333×10⁻⁵ kg/m，不能將數字 120 直接當成直徑、孔隙率或 shader alpha。
>
> **平台界線**：本文件的材料／紡織研究可供 Android target 使用；§6.2–6.3、舊 native shader checkpoint、Windows screenshots／logs 與 HLSL／D3D11 source 描述均為 legacy evidence，不是 Android source state、Vulkan implementation 或 Android 驗收結果。Android renderer 的 host API 為 Vulkan 1.1，shader source 為 GLSL for Vulkan，runtime shader module 使用 SPIR-V。

- 日期：2026-12-18
- 原始研究分支：`native-d3d11-foundation`（歷史來源）
- 原始分析基準：`b12ee7e63a6dff1fb8c3b9e05eb720fb6f00eaf1`
- 目前目標 branch：`native-armv8-dev`；Android 12／API 31／arm64-v8a，固定設定為黑色 120D、elastic 65、default skirt。
- 範圍：丹尼數的定義與測量、褲襪結構研究、紡織品外觀模型、原始 `silk.html` 與 foundation branch 當時 native 實作的差異。
- 本文件是研究與實作規劃，不包含程式碼修改或材質參數定案。它的 §6.2–6.3 是 foundation branch 的歷史 native shader／source audit；那些 audit findings 只描述舊 D3D11 branch 的 C/HLSL source；`native-armv8-dev` 尚未完成 Android source integration，不能把它們當成 Android runtime 現況。

## 1. 結論摘要

1. **Denier（丹尼數，D）是線密度，不是布料厚度、透明度或不透明度。** 1 denier 表示 9,000 m 線狀材料的質量為 1 g。120D 換算為 13.333 tex、133.333 dtex，也就是每公里紗線 13.333 g。
2. 120D 不能單獨推導出單絲直徑、單位面積紗線數、針織線圈大小、孔隙率、表面粗糙度或透射率。至少還需要總絲數／單絲丹尼數、纖維材料密度與截面、紗線結構、針織機規格、線圈長度、針距／線圈密度、整理方式及穿著伸長狀態。
3. **廠商標示值、紗線供應商規格值、實驗室實測值、成品褲襪的外觀表現是不同層次的資料。** ISO 2060:1994 是包裝紗線線密度的絞紗法標準；WHO 的製品驗證指引採它作為紗線 denier 驗證參考。對從成品織物拆取的短紗段，ASTM D1059 明確將結果定位為近似值，並提醒織造／針織、後整理及拆紗過程會改變測得值。
4. 目前原生 shader 將 120D 直接代入經驗式 `base = 0.246 + 0.0060 * DENIER`，得到 `base = 0.966`。這是程式自行定義的覆蓋率映射，不是 ISO 或紡織學定義。120D 的物理意義並不支持這個 alpha 數值。
5. 現有「環狀棉質」觀感主要應從**程序式線圈訊號對顏色／alpha 的影響、反射模型、尺度過濾、紗線／針織結構參數**共同處理；不能只降低紋理對比或把 120D 當作增加透明度／密度的旋鈕。
6. Morooka 等人（1999）的直接褲襪反射實驗顯示，covered yarn 與 regular multifilament yarn 樣本具有不同的反射點數量／面積分布，且反射表現隨入射角及樣本方向改變；但三種樣本的 stitch density 與 elongation characteristics 也不同，不能把差異單獨歸因於 yarn construction。Ishizawa 等人（2004）另直接研究 pantyhose 的 single-covered yarn，指出 covering level 會顯著影響 sheerness 與視覺印象；因此總 denier 相同也不保證外觀相同。
7. Laplanche 等人（2014）直接測量五款黑色聚醯胺／彈性纖維壓力襪，提供穿著伸長、紗線線密度及黑／白背條色度比值的可重複比較方法；研究樣本不是本專案的時尚 120D 褲襪，且其 T_v 是反射色度比值，不是光譜透射率或 shader alpha。
8. 最適合專案的方向是：保留單層可變形褲襪表面與 GPU 即時運算，採用纖維／紗線光學的解析近似、各向異性介電反射、針織孔隙／覆蓋率模型及多尺度抗混疊。先不要建立數百萬根實體纖維，也不要照搬厚針織毛衣的深線圈與視差外觀。

## 2. 丹尼數的正式定義與單位換算

### 2.1 線密度定義

Denier 是直接式紗線編號系統中的線密度單位：

$$D = \frac{m_{9000}}{1\ \mathrm{g}}$$

其中 (m_{9000}) 是 9,000 m 紗線（或標準所指線狀纖維材料）的質量，以克表示。因此：

- 1D = 1 g / 9,000 m；
- 1D = 1/9 tex；
- 1D = 10/9 dtex；
- 120D = 13.333 tex = 133.333 dtex；
- 120D 紗線每公里的質量為 13.333 g；
- 若以 SI 質量線密度表示，λ = m/L = 120 g / 9,000 m = 0.0133333 g/m = 1.333333×10⁻⁵ kg/m。

ISO 1144:2016 的換算表將 denier 的質量／長度單位列為 g／9,000 m，並給出換算至 tex 的係數 0.1111。tex 定義為 g/km；dtex 則為 g/10 km。ISO 1144 的適用對象涵蓋紡織纖維、紗線及相關中間材料。

### 2.2 D、dtex、tex、DPF 不可混為一談

| 名稱 | 意義 | 120D 的例子 |
|---|---|---:|
| Denier（D） | 每 9,000 m 的克數 | 120D |
| Tex | 每 1,000 m 的克數 | 13.333 tex |
| dtex | 每 10,000 m 的克數 | 133.333 dtex |
| DPF（denier per filament） | 每一根單絲的 denier | 取決於總絲數 |
| Filament count | 一束長絲中的單絲根數 | 必須由規格或測量取得 |

若規格為 120D/24F，則平均 DPF = 120/24 = 5D。這與「每一根單絲都是 120D」完全不同。多股、包覆紗、芯鞘紗或含彈性纖維的結構，還必須分辨總紗線線密度、各組分線密度及包覆方式。僅有「120D」標示，不能假定它描述的是尼龍單絲本身，也不能假定它包含或不包含彈性芯紗。

### 2.3 丹尼數不能直接換算纖維直徑

線密度是質量／長度；直徑還取決於材料密度、截面形狀、單絲根數與紗線內部空隙。

若僅為說明而假設一根均質、實心、圓形、密度為 $`\rho`$ 的單絲，則：

$$d = \sqrt{\frac{4\lambda}{\pi\rho}}$$

其中 $`\lambda`$ 是該單絲的質量線密度。若 120D 是 24 根相同單絲的總線密度，則每根單絲的線密度是總值的 1/24，直徑在上述理想假設下是單絲總量假設直徑的 $`1/\sqrt{24}`$。真實紡織纖維可能具有非圓形截面、捲曲、表面紋理、複絲間空隙及加工變形，因此這個公式不能直接拿來設定 shader 的法線幅度或幾何半徑。

## 3. 廠商規格與實際測量方法

### 3.1 供應鏈中不同的「120D」

實務上至少應區分四種數值：

1. **產品標示／名目 denier**：品牌用來描述商品等級的標示。它可能未完整揭露尼龍紗、彈性紗及其包覆組成。
2. **紗線供應商規格**：紗線型號、名目線密度、單絲數、DPF、材料組成、捻度／加工方式及允收公差。
3. **品質檢驗實測**：依標準方法取樣、調濕、定長、稱重，並記錄批次與變異。
4. **成品織物測量**：從褲襪拆取紗線、顯微觀察、量測單位面積質量、厚度、線圈密度、孔隙率與伸長後覆蓋率。這些量測回答的不是同一個問題，不能互相取代。

WHO 2023 年的網布產品驗證指引要求對紗線 denier 作驗證，指定 ISO 2060:1994 為參考方法；自製紗線要提供批次代表資料，外購紗線或預織物則要有分析證明（certificate of analysis）及進料驗收準則。該文件不是褲襪產品標準，但它是可靠的製造品質驗證實例，能說明「廠商宣稱值」不應被當成「已實測值」。

### 3.2 ISO 2060:1994：包裝紗線絞紗法

ISO 2060:1994 的正式標題為 *Textiles — Yarn from packages — Determination of linear density (mass per unit length) by the skein method*。標準適用於包裝形式的單紗、股線及纜線，規定多種試樣調濕與製備程序。

概念流程如下：

1. 依指定標準大氣條件預調濕、調濕至質量平衡，或依標準選用其他程序。
2. 從紗筒取樣，使用絞紗框及規定的捲繞張力，製備已知長度的試樣。
3. 依程序處理並稱量試樣。
4. 以質量除以長度計算 tex，再依 ISO 1144 換算至 denier。
5. 報告所用程序、試樣長度、調濕／乾燥基準、試樣數與結果。

ISO 2060 有不同調濕／製備選項，不同選項可能得到不同數值；因此報告不能只寫「依 ISO 2060 測得 120D」，還應記錄使用哪一個選項與試驗條件。標準全文需付費取得；本報告只依 ISO 公開摘要及可公開核對的標準預覽整理，不聲稱已核對付費全文的每一條款。

### 3.3 ASTM D1059：成品織物短紗段的近似測定

ASTM D1059-17(2022) 的標題為 *Standard Test Method for Yarn Number Based on Short-Length Specimens*。它允許對紗筒或可完整拆取的成品織物短紗段估計紗線號數，但標準明確將短試樣結果定位為近似值，且指出更精確程序可參考 ASTM D1907。

尤其重要的是，ASTM D1059 的說明指出：成品布料中的紗線號數可能與原先使用的名目紗線號數不一致，原因包含針織／織造操作、後整理及拆取操作所造成的變化。因此：

- 不能用成品褲襪的總重量除以腿部長度，就宣稱測得其紗線 denier。
- 不能把從成品拆出的少量紗段視為原始供應紗線的無偏精確值。
- 如果目標是確認原料紗線規格，優先向製造商取得供應商規格及批次 COA，再以 ISO 2060 類方法驗證。
- 如果目標是重建成品褲襪，應另外測量成品的面密度、厚度、線圈密度、孔隙率與伸長後覆蓋率。

### 3.4 廠商應提供的最小資料集

若未來要把「120D」轉成可校準的 3D 材質，建議向製造商／紗線供應商索取：

- 120D 指的是尼龍紗總線密度、彈性芯紗、包覆紗，還是整體紗線系統；
- 尼龍／聚醯胺與彈性纖維（例如 elastane）的組成比例；
- 總單絲數、DPF、單絲截面或顯微照片；
- 紗線結構（單絲／複絲、包覆、假撚、合股等）；
- denier 名目值、實測平均值、允收公差及批次變異；
- 針織機 gauge、針數、course/wale 密度、stitch length；
- 成品單位面積質量、厚度、顯微影像、孔隙率；
- 放鬆狀態與指定雙軸伸長狀態下的覆蓋率／透射影像。

若廠商只提供商品頁的「120D」，則在報告中應將它標為**產品名目規格**，不可宣稱已取得紗線實測物理參數。

## 4. 褲襪研究：哪些量真正控制外觀

### 4.1 直接相關的褲襪實驗

Tomovska、Hes、Zafirova（2023）的 *Water vapour permeability of nylon pantyhose* 直接研究尼龍褲襪。研究使用工業圓編機製作樣本，包含純聚醯胺、微纖維聚醯胺及聚醯胺包覆彈性纖維等結構；樣本線密度涵蓋 17–88 dtex，並測量線圈密度、單位面積質量、厚度、密度、透氣與理論孔隙率。研究也在放鬆狀態及模擬穿著的雙軸伸長狀態下測試。

這個研究對本專案最重要的訊息是：**即使在相同「褲襪」類別中，紗線細度、纖維成分、單絲數、針織結構及伸長狀態都會改變成品性質。** 其樣本表中，17 dtex 與 88 dtex 樣本的線圈密度、面密度、厚度及孔隙率均不同；聚醯胺與包覆彈性纖維的結構也不相同。

120D 換算為 133.33 dtex，高於該研究 17–88 dtex 的樣本範圍。故這篇論文可支持「不能只用線密度推導成品外觀」的判斷，但不能直接拿它的數值外插成 120D 褲襪的孔隙率或透明度。

### 4.2 細女襪的結構與伸長

Lozo 與 Vrljicak（2016）的 *Structure and Elongation of fine Ladies’ Hosiery* 使用不同細度聚醯胺長絲與不同線圈沉降深度製作女襪樣本，分析紗線結構及針織物伸長性。其結果指出，紗線細度與線圈沉降深度都會影響襪料的伸長特性。

此研究的價值在於把 yarn fineness 與 loop geometry 分開測試：即使紗線線密度相同，線圈形成方式不同，成品的伸長行為仍可能不同。它是 IOP Conference Series: Materials Science and Engineering 的會議論文；本報告將它視為補充實驗資料，不把它當作褲襪光學 BSDF 的直接證據。

### 4.3 針織孔隙率

Imrith、Unmar、Rosunee（2016）的 *Determination of Knitted Fabric Porosity Using Digital Imaging Techniques* 研究以影像二值化分析針織物孔隙率，並指出孔隙率與線圈長度、針織結構及線圈密度相關。文中整理的孔隙因素包括：單一孔隙截面積、孔隙深度／布料厚度，以及單位面積內孔隙數量（course/wale 密度）。

這對渲染有直接啟示：alpha 不應由 denier 單獨決定。至少應有一個與線圈結構及伸長相關的有效孔隙／覆蓋率模型。影像二值化可用於取得參考值，但應控制顯微倍率、照明、背板、閾值及伸長狀態；一般商品照不能直接用來估計孔隙率。

## 5. 3D 紡織外觀研究與開源渲染器

### 5.1 纖維層級散射：Aliaga 等人（2017）

*An Appearance Model for Textile Fibers* 研究單根紡織纖維的光散射，將纖維幾何與光學／製造參數連結，並以實際紗線散射量測驗證。它提醒我們，布料外觀不是只由一張平面顏色圖與粗糙度決定；纖維截面、材料與微觀散射會影響整體外觀。

對本專案的適用方式：不必逐根建立纖維幾何，可以先以纖維散射的解析近似或預計算查找表，將微觀纖維效應整合到像素著色。但在沒有真實尼龍／聚醯胺樣本量測前，不應宣稱某組散射參數就是物理正確的褲襪參數。

### 5.2 分層紗線著色：Zhu 等人（2023）

*A Practical and Hierarchical Yarn-based Shading Model for Cloth* 將纖維、纖維束／ply、紗線與織物視為分層結構，使用 dual-scattering 理論解析聚合低層級光照，以較低計算與記憶體成本近似纖維層級著色。

這是專案最值得借鑑的架構之一：保留表面網格與即時 GPU shader，把細節聚合成紗線方向、纖維散射、反射分布等可控參數。它比每根纖維都生成曲線或三角形更符合即時效能需求。

### 5.3 針織物多尺度模型：Khattar 等人（2026）

*A Texture-Free Multi-Scale Model for Surface-Based Rendering of Knitted Fabrics* 提出以參數化曲線表示針織線圈，直接映射至表面網格；另以 curvature-aware parallax mapping 處理斜視角下的線圈深度與輪廓，並以多尺度模型聚合 texture footprint 內的幾何與可見性、調整粗糙度，使遠景保持穩定。

它對目前 shader 的價值很高：現在的 `fwidth` 已經用來降低高頻訊號，但並不代表整個線圈的顏色、alpha、反光與法線都已一致地做尺度聚合。可借鑑的是「依螢幕 footprint 聚合線圈幾何／可見性與粗糙度」，不是直接照搬厚針織毛衣的深線圈、parallax 或輪廓起伏。細薄褲襪的線圈深度與纖維尺寸應顯著不同，必須用實物影像校準。

### 5.4 梭織反射研究：Irawan 與 Marschner（2012）

*Specular Reflection from Woven Cloth* 以纖維鏡面反射分析梭織布料的反射與紋理，提出由纖維特性、紗線幾何與織法參數控制的程序式散射模型。它不是針織褲襪模型，但可作為紗線方向與纖維反射如何形成布料高光的理論參考。

### 5.5 Filament 與 Mitsuba 3 的使用界線

- **Google Filament**：其 cloth BRDF 使用 cloth-specific distribution／visibility，文件展示的材質取向包含 velvet-like 外觀。可參考其微表面 BRDF 的程式組織與能量處理，但不能把 cloth sheen 當成尼龍褲襪的完整材質模型。對褲襪而言，應先以非金屬介電反射為基礎，再依紗線方向加入有限度的各向異性。
- **Mitsuba 3：**`principledthin` 將薄型半透明材質的反射、透射、粗糙度與各向異性分開，是檢查薄層 BSDF 概念的好參考；但它不是專門為開孔針織物設計的模型。褲襪的透光必須區分纖維本體透射與針織間隙透射，不能將兩者都簡化成單一薄片 transmission。
- 兩者都應作為離線對照與數學實作參考，不應成為本專案的執行期依賴。Android target 改以 NDK C11／Bionic／Vulkan 1.1／GLSL for Vulkan／SPIR-V 為目標；Filament 與 Mitsuba 仍只作離線研究參考，不成為 runtime dependency。

## 6. 對 silk.html 與 native 分支的核對

> **分支範圍提醒：**§6.1 的 HTML shader 記錄可供 Android branch 重建 legacy 材質語意；§6.2–6.3 所述 native shader、`docs/PORTING.md` 與 foundation C/HLSL 路徑只屬 `native-d3d11-foundation` 的歷史審計。它們不是 Android branch 已存在的 Vulkan shader、GPU solver 或 runtime capability。

### 6.1 原始 HTML 的實際材質設計

本次核對的 `silk.html` 版本 blob 為 `3d303ec2fd11c47990f9ad715b72a2d09ec246ec`，共 43,937 行。原始應用程式的絲襪 shader 已使用程序式 knit pattern、filament loop、slub noise、wale band、螢幕導數過濾、伸長後纖維保留率、方向性長條高光、grazing transmission 及 edge/rim lighting。

原始頁面 UI 中 denier 滑桿的 HTML 初始值是 20，最大值是 120；專案要求固定 120D，因此 native 將 120 寫成 shader 常數，是專案設定覆蓋原始 UI 預設值，不是原始頁面一開始就以 120D 啟動。

原始 HTML 的主要程序式線圈參數包括：
- `uv * vec2(242, 660)` 的線圈頻率；
- 兩組週期 band 合成 knit 訊號；
- filament path 及 Gaussian 形狀的 filament 訊號；
- slub noise 與 wale band；
- 以 `fwidth` 形成的 resolved／footprint 權重。

這些訊號會進一步參與覆蓋率、顏色、高光與拉伸表現。因此當線圈訊號在可見距離仍然具有強烈週期性時，視覺上容易形成一環一環的線圈，而不是遠看均勻、近看才見纖維的細薄褲襪。

### 6.2 Native shader 的可確認問題

目前 `shaders/stocking.hlsl` 與原始 HTML 的主要程序式線圈常數及反射結構相近。Native 並非完全另創一套材質；它大致延續了原始程序式外觀模型。

目前 native 有以下明確問題：

1. **Denier 到 alpha 的映射沒有物理校準。** `base = 0.246 + 0.0060 * DENIER` 在 120D 得到 0.966。後續又用視角函數、knit、loops、slub、retained 等項目改變 density。這只是經驗式，不能被解讀為 120D 對應 96.6% 覆蓋率，也不是由線密度定義推導出來。
2. **週期性訊號同時影響多個外觀通道。** knit、loops、slub、wale 不只表達微觀結構，也直接增加顏色或 alpha，並進入 glints。這會把線圈圖案放大成肉眼可見的亮暗環。
3. **反射仍是手工方向性高光函數。** `stripReflection` 以指定光向、視線、法線與 wale/course 方向產生 Gaussian strip。其結果可形成漂亮的展示光帶，但不是完整的能量一致介電微表面 BRDF，也沒有從尼龍纖維量測校準。
4. **材質顏色與 alpha 資料路徑不完整。** `silk_renderer_draw()` 傳入 `hosiery_tint`，但 `stocking.hlsl` 的 PSMain 並未讀取 `gTint`；因此這個 tint 的 RGB／alpha 不會依一般預期控制絲襪輸出。PSMain 自行計算 density 並輸出 alpha。
5. **GPU/CPU 分工是待 Android target 重新建立的架構決策。** 舊 D3D11 compute／vertex／pixel shader 路徑只作歷史參考；Android 以 Vulkan／GLSL／SPIR-V 重建 renderer。是否把材質計算留在 fragment shader、是否使用 LUT／texture，以及是否使用 compute，均須依 Vulkan 1.1 feature baseline、shader ABI、GPU profile 與端到端成本決定，不能直接移植 HLSL 或假定舊 GPU 分工適用。

### 6.3 Native 目前缺少的關鍵校準資料

`docs/PORTING.md` 已指出 native 只移植原始絲襪的核心黑色 120D 路徑，尚未完整移植原始 integrity、撕裂、frayed yarn、patterned yarn、projected yarn shadow、CPU strain 等流程。這些未移植項目與本次目標（不做撕裂、破洞及修補）相容，不需要為了本次材質改善而補回。

真正缺少的是實際褲襪的：
- 紗線成分、總 denier、DPF 與單絲數；
- 針織 gauge、course/wale、stitch length；
- 放鬆及伸長狀態的孔隙率／覆蓋率；
- 顯微影像與標準化反射影像；
- 在已知光源、相機與色彩管理下的參考照片。



### 6.4 直接針對褲襪與針織布反射的實驗證據

Morooka、Wakashima、Matsumoto 與 Morooka（1999）直接量測市售 pantyhose 腿部細針織布的反射點分布與強度 [18]。本輪已閱讀使用者上傳的七頁全文；作者、標題、期刊、卷期、頁碼與 DOI 均與 SAGE 出版者紀錄相符。該文刊於 *Textile Research Journal*, 69(1), 68–74（1999），屬 Research Article。SAGE 的期刊審查政策記載此刊採 double-anonymized peer review，且一般稿件接受或進入 revise 決策前須取得兩份 independent reviews（Letters to the Editor 例外）。

**樣本結構（原文 Table I，期刊頁 69）：**

| 樣本 | 表列紗線結構 | 針織組成 |
|---|---|---|
| Zokki | `Pu17d/N8d-5f` | 全部為 SCY |
| Kohhen | `Pu20d/N10d-5f × N15d-3f` | SCY 與 RFY 每隔一個 course 交替 |
| Sheer | `N13d-2f` | 全部為 RFY |

表中 `Pu` 是 polyurethane、`N` 是 nylon、`d` 是 denier、`f` 是 filament；SCY 是 single covered yarn，RFY 是 regular multifilament yarn。這些數值是樣本內不同紗線組分的規格，不是成品褲襪的 120D 商品標示，也不是本專案黑色 120D 的材料規格。作者明確指出三種褲襪的 stitch density 與 elongation characteristics 不同；所以這組比較雖能顯示三種實際 yarn／knit constructions 的反射差異，卻不是只改變單一紗線變數的 controlled experiment。

**量測裝置與影像尺度（期刊頁 68–69，Figures 1–3）**：樣本穿在依日本成年女性標準體型製作的下半身 mannequin 上；研究者將黑色紙質 mount 放在大腿前側、褲襪與 mannequin 之間，再固定周圍布料並裁開量測區域。黑紙的色度記錄為 `Y=4.3`、`x=0.31`、`y=0.324`。光源為白色 tungsten-halogen lamp，色溫 3100 K；裝置可分別調整 projector 的 incident angle 與 receptor angle，並以 zoom videocamera 拍攝 monochrome images，再交由 Mac Scope 2.1 image analyzer 分析。

影像有兩種倍率：高倍率為 0.005 mm/pixel、實際視野 1.6 × 1.2 mm；低倍率為 0.0375 mm/pixel、實際視野 12 × 9 mm。作者將接收影像轉為 256 級灰階，稱為 step-illumination；它是影像灰階級數，不是原生 radiometric reflectance。作者以該裝置的校正資料建立灰階值 `S` 與照度 `E_lux` 的線性關係：

$$E_{lux}=-19.3411+2.85358S$$

這個轉換式只對應該研究的攝影／校正裝置及其設定；Figure 9 的門檻分類仍以 step-illumination 灰階值 `S` 表示。作者另將樣本位置分為 longitudinal（入射方向垂直於 wale）與 lateral（入射方向平行於 wale），不可把兩種方向視為相同的光學條件。

**角度與反射點結果：**

1. **平均 step-illumination（Figure 4，期刊頁 70）**：receptor angle 固定 45°，incident angle 從 0° 變至 75°。Sheer 在各入射角下均最低；扣除黑紙 mount 的基準後約為 18 個 step levels。Zokki 與 Kohhen 的平均值約為 Sheer 的兩倍。入射角不大於 45° 時 Kohhen 略高於 Zokki；大於 45° 時則 Zokki 略高於 Kohhen。這表示整體平均亮度排序會隨角度改變。
2. **低倍率整體分布（Figure 5，期刊頁 70）**：在 horizontal angle 0°、elevation 80°、incident angle 30°、receptor angle 0° 的條件下，Zokki 有較多但集中於較小區域的 reflection points；Sheer 的點較少、分布面積較大；Kohhen 的點數少於 Zokki，分布區域相近。作者同時提醒三種面料的 stitch density 與伸長特性不同，即使比較相同影像面積，reflection point 數目仍不同。
3. **線圈高倍率與方向（Figure 6，期刊頁 71）**：在 incident angle 30°、receptor angle 0°、elevation 50° 下，分別比較 longitudinal 與 lateral 放置。Zokki 在整個 loop 上呈現相對較多反射點；Sheer 在較大及較小觀察區域內都相對較少；Kohhen 的反射點較集中於 covered-yarn 區域。作者提出的機理解釋是：covered yarn 的 covering yarn 繞 core yarn 纏繞，其局部入射方向沿繞線位置改變，單一 winding 周期可遍歷 360°，因而在 covering yarn 的不同位置產生 specular reflection。對 Sheer 的 regular multifilament，作者則描述為反射點較少但亮度較高、分布區域較大。這是作者對該三種樣本的解釋，不應直接泛化為所有 covered yarn／multifilament 的普遍定律。
4. **改變入射角（Figure 7，期刊頁 72）**：在 receptor angle 0° 下比較 30°、45°、60° 入射。Zokki 的整體反射傾向大致穩定，反射點數隨角度增加略減；Sheer 在約 45° 入射時呈現較少的高 step-illumination 反射點，但其反射區域較大。此結果再次表明點數、單點面積與亮度門檻必須分開描述。

**Figure 9 的定量結果（期刊頁 73–74）**：Figure 8 先顯示黑紙 mount 的主要 step-illumination 分布在 100 以下，因此作者只將 100–255 分成三個亮度區間。Figure 9 以高倍率影像統計 Zokki 與 Sheer 在各門檻下的反射總面積及 reflection point 數量：

| step-illumination 門檻 `S` | Zokki 總反射面積 (mm²) | Zokki 點數 | Sheer 總反射面積 (mm²) | Sheer 點數 |
|---|---:|---:|---:|---:|
| `100 ≤ S < 150` | 6.36 | 704 | 3.26 | 692 |
| `150 ≤ S < 200` | 2.85 | 769 | 1.25 | 497 |
| `200 ≤ S ≤ 255` | 0.945 | 355 | 0.94 | 204 |

低與中亮度區間的 Zokki 反射總面積分別約為 Sheer 的 1.95 倍及 2.28 倍；高亮度區間兩者總面積幾乎相同，但 Zokki 的反射點數較多（355 對 204）。這表示高亮區的點數與總面積並非同一個量，反射點較多不等於總反射面積同比增加。作者正文將高亮區點數差概述為約 1.5 倍，但 Figure 9 表列數字直接相除約為 1.74；文件保留原始表列數字，不以正文近似值取代。另 Figure 9 的橫軸以 mm² 標示單一 reflection-point area rank width，而期刊頁 74 的文字在描述相關寬度門檻時使用 cm²，存在單位表述不一致；因此此處只採 Figure 9 明列的總面積與點數，不引用該段單點寬度門檻作校準值。

**對渲染研究的解讀**：此研究不能支持「褲襪沒有局部 specular reflection」；相反地，它觀察到反射點會隨 yarn construction、loop orientation 與 incident/receptor angle 改變。較重要的結果是反射點的數量、面積、亮度等級可以彼此不同：covered-yarn 樣本在中低亮度區域可能有較大的反射總面積，而高亮度區的點數增加未必伴隨總面積增加。因而不能用單一 gloss scalar、固定 anisotropic width 或一張平均亮度圖取代整個反射分布。

但該文不是黑色 120D 樣本的 BRDF measurement：量測對象是三種特定市售褲襪腿部布料，光源是 3100 K tungsten-halogen，影像為 monochrome，角度只涵蓋文中所列離散條件；step-illumination 是依裝置校準的影像值，而非波長解析的反射率／BRDF。再加上 stitch density 與 elongation characteristics 同時不同，數據只能作為紗線結構敏感性、角度反應及反射點統計的實驗證據，不可用來指定本專案的 `F0`、IOR、roughness、anisotropy ratio、alpha 或 coverage。

### 6.5 `silk.html` 的 strip reflection 與環狀高光風險

本 branch 的 `silk.html` 在 L38979 定義 `stripReflection`：先建立 half vector `H=normalize(L+V)`，再把 H 投影到 course/wale tangent basis，以兩個 width 形成 Gaussian-like lobe，並乘上 `N·L`、`N·H` 的 smoothstep gate。L39034–39081 對同一組方向框架計算 `soft`、`silk`、`rim` 三個 lobe；其參數分別為 (0.48, 0.86)、(0.215, 0.72)、(0.24, 0.76)，最後以固定 RGB 係數加總。黑色 plain hosiery 下 `gloss` 為 1；反射還會乘上 `glints=clamp(1+0.40·knit+0.85·loops+0.34·slub,0.52,1.55)`。因此這不是從量測資料擬合的完整 dielectric BRDF，而是沿針織方向設計的 stylized anisotropic strip highlight。

其環狀／條帶外觀風險不是 denier 單一造成，而是數個項目相乘的結果：

- `knitDetail` 使用 UV frequency (242,660)，並另外產生 filament loop、slub、wale；`rib` 另使用 189 與 82 的週期訊號。
- 這些訊號除表達 knit microstructure 外，也參與 density／alpha、base color、stretched-knit contribution 與 `glints`。雖然部分頻率已用 `fwidth` 或 footprint 估計衰減，但這不等於對 coverage、color、normal、roughness、specular 作一致的多尺度 footprint integration。
- `soft`、`silk` 與 `rim` 是三條分開調整的手工反射帶；它們共同疊加後可能形成可辨識的週期亮暗條紋。若 wale/tangent frame 在 UV seam、姿勢或伸長中不連續，反射帶亦可能跳動或轉向。
- 固定方向光與 RGB rim term 不等同實際 softbox 的面積、形狀及光譜；單純提高 strip intensity 或增加更多 lobe，可能讓褲襪看起來像有規律反光紋路的褲料，而不是由腿部曲率形成的柔和整體光澤。

因此，foundation screenshot 中可見的亮帶能證明該 shader 產生了可見的方向性反光，卻不能證明它符合實物褲襪的反射分布。Morooka 等人的褲襪實驗要求至少把入射角、觀測角與紗線結構列入比較；Sirikasemlert 與 Tao 的針織反射研究則支持以角度分布而不是單張畫面來評估 specular lobe [18][19]。本項分析是對程式結構的風險定位，不是聲稱已從受限全文取得數值證明。

### 6.6 本 branch 的實際實作邊界與影像證據

Android branch 尚無已完成的 Vulkan renderer 或正式 hosiery pass；繼承的 Windows/D3D11 source 不能代表 Android runtime。正式 Vulkan hosiery pass 至少要先定義 UV／wale／stretch／rise attributes、descriptor set／binding／push-constant ABI、SPIR-V reflection manifest、透明 blend／depth contract、far/near leg ordering、每腿 back/front passes，並保留 intact-yarn skin shadow 的資料相依。這些均屬規畫要求，尚未實作或驗收。

本次直接檢視 `tests/foundation_branch_test2.png`，可見多條高對比、近似水平環繞的細長反光帶及偏青色邊緣光；這只確認該 foundation shader 會產生此視覺型態。`tests/test_scene_debug4.png` 與 `tests/test_scene_release4.png` 是 opaque diagnostic meshes，腿部與深色背景對比不足，不能用來評價 hosiery BRDF。

`tests/ashy_black_tights.jpg` 已成功讀取，blob SHA `a67af612f561345dd45d1bf97254f09739378e63`；其外觀比較與證據限制集中於 §6.7。`ref/morooka1999.pdf` 已完成全文核讀，PDF 身分與頁面索引集中於 §6.8。這兩類證據都不能取代固定光源、角度、背景及伸長狀態下的受控 material A/B。

### 6.7 實物 JPG 與 foundation renderer 的定性比較

`tests/ashy_black_tights.jpg` 是目前可讀取的實物視覺參考；`tests/foundation_branch_test2.png` 是 foundation branch 的 renderer 輸出。兩張影像的相機、姿勢、光源、曝光、色彩空間、背景及後製均未證明相同，因此不能把兩者的 pixel value 直接相減，也不能把亮度差解讀成材料反射率差。

可直接觀察到的形態差異：

| 比較項目 | JPG 實物參考 | foundation renderer |
|---|---|---|
| 高光尺度 | 寬廣、低對比的曲率明暗漸層；局部反光柔和 | 多條窄而明顯、沿腿部橫向重複的亮帶 |
| 週期性 | 可見細密微紋理，但沒有同等強度的規律環帶 | course／wale 類週期訊號在畫面尺度上可辨識 |
| 邊緣色 | 未見明顯青色 rim | 腿部邊緣有偏青色輪廓光 |
| 整體觀感 | 灰黑、細密、較均勻，亮度主要隨腿部形狀緩慢變化 | 反光更戲劇化，呈現強烈方向性與條帶感 |

Morooka 的反射實驗補上一個重要限制：不能因 JPG 沒有清楚可見的環帶，就推論真實褲襪不存在局部 specular points；其 Figure 5–9 顯示不同 yarn constructions 可形成數量、面積及亮度等級不同的局部反射點。應比較的是點／斑的空間分布與角度反應，而不只是整體高光強度。另一方面，foundation 畫面中連續且規律的橫向亮帶，也不能只憑 Morooka 的局部反射點結果就視為物理正確；兩者的光源、角度、材料結構及影像尺度並未匹配。

這項比較支持優先檢查「可見尺度的週期亮暗調制」，但不支持一律消除 specular。實作上應分開檢查：
1. `stripReflection` 的三個 lobe 是否疊加成連續、重複的腿部環帶；
2. knit／loops／slub 對 base color、coverage 與 `glints` 的耦合是否放大週期訊號；
3. tangent frame 是否在 UV seam、腿部彎曲及伸長時保持連續；
4. 真實 yarn construction 是 covered yarn、regular multifilament，或混合 courses；不能未取得產品資料就假定其中一種；
5. mip／footprint 聚合是否同時穩定 coverage、normal distribution、roughness、specular energy，以及局部反射點的 density／area distribution。

不應只將三條 lobe 的係數一律縮小：若條帶主要由 `glints` 的週期調制造成，單純降低 specular 可能令材質失去柔和光澤，卻仍保留暗亮環紋。建議保留 HTML shader 為 baseline，將 lobe、microstructure modulation、yarn-construction response 分開切換；固定光源與相機後逐項比較。JPG 只作定性 appearance target；Morooka 的 Figure 4–9 可作角度反應與反射點統計的實驗參照，但不能直接 fit 成本專案 120D 的 BRDF。


### 6.8 Morooka (1999) 全文核讀紀錄

本輪已逐頁讀取使用者新上傳的 `morooka1999.pdf`，共 7 頁（期刊頁碼 68–74），並以 PDF render images 核對標題頁、Table I、Figures 1–9 及 Figure 9 的表列數值。上傳檔案 598,405 bytes；計算所得 Git blob SHA-1 為 `5804be6fb61593af29cec1d1a0a792d626eb0c9e`，與 repository 的 `ref/morooka1999.pdf` blob 完全一致，故 repository 版本就是本輪已讀取的同一份 PDF。

書目資料為 Hideo Morooka、Kiyohito Wakashima、Yoichi Matsumoto、Harumi Morooka，*Reflective Properties of Pantyhose Cloth as Analyzed by an Image Analysis System*（以影像分析系統分析褲襪布料的反射性質），*Textile Research Journal*, 69(1), 68–74（January 1999），DOI 10.1177/004051759906900111。SAGE 出版者頁面確認作者、標題、卷期、頁碼及摘要；期刊的官方 peer-review policy 確認 double-anonymized review 與一般稿件的兩份 independent reviews 要求。該文全文現已完成核讀，不再是待取 PDF 狀態。

頁面索引：期刊頁 68 為標題、作者、摘要與設備概述；頁 69 為裝置與樣本 Figure 1–2、Table I、step-illumination 校正 Figure 3；頁 70 為入射角平均值 Figure 4 與低倍率空間分布 Figure 5；頁 71 為 longitudinal／lateral 高倍率分布 Figure 6；頁 72 為不同入射角 Figure 7 與亮度分布 Figure 8；頁 73–74 為反射點面積／數量 Figure 9 及結論。

研究結果的可用範圍與限制已整合於 §6.4；這裡保留來源核對及頁面索引，以便日後追溯，不重複抄錄表格。特別注意：論文使用 monochrome image step-illumination 與有限角度條件，並非可直接用於 shader 的完整 spectral BRDF；樣本間 yarn structure、stitch density 及 elongation characteristics 同時變化。

### 6.9 可直接讀取的褲襪透射與視感研究：Morooka et al. (1999)

與 §6.4 的反射研究同一研究團隊，另有一篇 J-STAGE 免費全文論文 *Visual Impression and Optical Properties of Pantyhose and Tights* [20]。本次已讀取其 PDF 全文（9 頁），可核對樣本、量測方法與結果。期刊 J-STAGE 頁面標示該刊為 peer-reviewed；論文頁面記載 1998-10-21 收稿、1999-07-16 接受，1999 年刊於 *Sen'i Kikai Gakkaishi*, 52(9), T186–T194。

該研究的樣本不是本專案的黑色 120D，而是三種米色 pantyhose：sheer (S)、kohhen (K)、zokki (Z)，以及 50D、60D、80D tights。表 1 顯示它們的 yarn construction 並不相同，例如 S 是 nylon 13d/2f regular multifilament yarn；K、Z 與 tights 則包含 polyurethane core／nylon covered yarn 的不同組合。研究以 30 名觀察者評估視感；光學量測包括色彩、透射率與穿著腿部的灰階亮度分布。觀察室使用 D65 光源，腿部前方照度約 1,500 lux，觀察距離 2.5 m；透射率試樣則以 D65 標準光源及照度計測量。

表 2 報告的平均透射率為 S 93.30%、K 93.77%、Z 92.54%、T(50) 75.88%、T(60) 62.85%、T(80) 56.92%。這些數字是該研究指定的米色紗線／針織樣本，在其特定試樣與光源程序下的測量結果；不是黑色染色、120D、穿著雙軸伸長狀態下的通用參數。不得把 56.92% 或其他數值直接當成本專案 120D shader alpha、孔隙率或透射係數。

研究的視感評估指出，單穿三種 pantyhose 的整體評價高於該研究的 tights；三種 pantyhose 中 sheer 的「not wearing」感受評價最高。對 80D tights 疊穿時，zokki pantyhose 在 glossy 一項的評價改善到接近單穿 pantyhose；對 50D tights 疊穿則未出現相同結果。研究作者亦報告 hosiery 穿著會改變腿部灰階亮度分布，tights 的亮度分布與 bare leg／pantyhose 有明顯差異。這說明「glossy」是觀察者對整體影像的視感評價，會受 yarn construction、透射、色彩及 leg-level luminance distribution 共同影響，不能單以 shader specular peak 判定。

對本專案可採用的結論限於：
- yarn count 不是 sheerness 的充分描述；covering level、yarn construction 與 fabric extension 同樣重要。
- transmission measurement、灰階亮度分布及主觀 gloss 評價是不同量，shader 應分別建模與驗證。
- 真實褲襪的視覺目標不等於高強度窄 specular stripes；應在固定光照下比較整體腿部 luminance profile，而不只比較最大高光值。
- 此研究的米色 50D–80D 數值不能直接指定本專案黑色 120D 的材質參數。

這篇視感／透射研究與 §6.4 的反射研究是兩篇不同論文，測量對象與量不同；其透射率與主觀 gloss 結果不可與反射點 step-illumination 直接合併。

### 6.10 直接黑色褲襪樣本的透明外觀測量：Laplanche et al. (2014)

Laplanche、Drean、Convert 與 Schacher 的研究 *New method to measure compression stockings transparency*，刊於 *Journal of Industrial Textiles*, 43(4), 577–592（2014）；線上先行發表日期為 2013-01-28，DOI 10.1177/1528083712471695。期刊官方作者指南將該刊標示為 peer-reviewed，並採 double-anonymized review。作者、題名、卷期、頁碼及日期均依出版者頁面核對。

此研究是本文件目前找到的直接黑色襪品量測資料，但適用範圍必須嚴格限定：五款商業黑色 compression stockings，均屬 compression class II，由 polyamide／elastane filaments 製成；每款重複測量五次。研究沒有把樣本標示為本專案所需的 120D 時尚褲襪，也沒有提供可將樣本換算成 120D 的資訊。

研究同時記錄 stitch yarn、inlaid yarn、針數、每公分紗線數及穿著伸長前後的結構變化：

| 結構參數 | A | B | C | D | E |
|---|---:|---:|---:|---:|---:|
| 針數 | 360 | 360 | 394 | 420 | 420 |
| Stitch yarn count (tex) | 4.8 | 4.8 | 3.9 | 4.6 | 5.6 |
| Inlaid yarn count (tex) | 36.3 | 36.3 | 36.4 | 57.4 | 62.4 |
| Inlaid yarn / cm（放鬆） | 25.5 | 25.5 | 27.5 | 22.0 | 21.5 |
| Length elongation (%) | 106.4 | 90.5 | 124.1 | 66.7 | 46.1 |
| Inlaid yarn / cm（長向伸長後） | 12.4 | 13.4 | 12.3 | 13.2 | 13.1 |
| Stitch yarn / cm（放鬆） | 17.0 | 17.0 | 19.7 | 18.0 | 16.8 |
| Width elongation (%) | 69.8 | 69.8 | 80.0 | 66.7 | 56.0 |
| Stitch yarn / cm（寬向伸長後） | 10.0 | 10.0 | 11.0 | 10.8 | 10.8 |

量測採 Datacolor Microflash V4.0 spectrocolorimeter、D65 illuminant 與 specular-included 設定；研究把襪品穿在 Hohenstein wooden leg 上，在小腿後側分別以黑色背條及白色背條作反射色度量測，以降低腿部底色對比較的干擾。定義 T_v=L_b*/L_w*，其中 L_b*、L_w* 分別是黑／白背條條件下襪品量得的 CIE L*。該研究中 T_v 越小，代表以其方法判定的視覺透明度越高。

| 樣本 | A | B | C | D | E |
|---|---:|---:|---:|---:|---:|
| T_v (%) | 21.5 | 23.0 | 26.7 | 28.8 | 34.3 |
| CV (%) | 1.3 | 1.7 | 0.9 | 1.0 | 1.5 |

五款樣本的專家視覺排序與此 T_v 排序一致。這支持把穿著伸長、紗線結構及底層腿部的綜合色度共同納入評估，而不是只調整 denier 或單一高光係數。

**不能把 T_v 當成物理透射率。** 這個程序量到的是特定腿模、背條、照明及儀器幾何下的反射色度比值；它不是穿過織物的光譜 transmitted flux、BTDF、孔隙率、coverage fraction 或 shader alpha。論文本身也區分另一種以拉伸試樣及 spectrophotometer 量測 transmitted luminous flux 的方法。兩者回答的問題不同，不應合併為單一參數。

對本專案的可用結論只有：
- 可把黑／白背條、固定 D65 與 specular-included 條件、穿著式腿模及重複量測，列為日後取得黑色 120D 實物時的**外觀比較 protocol 候選**。
- 應記錄 stitch／inlaid yarn count、needle count、course／wale density、縱橫伸長及樣本位置；不要只記產品包裝上的 denier。
- 五款 class II 壓力襪的結構數據與 T_v 只可作量測方法及變因範例；不得直接指定本專案的 alpha、透射率、孔隙率、DPF、IOR 或 roughness。
- 若需要 shader 的物理透射參數，仍須對目標黑色 120D 褲襪另作光譜透射／反射量測，並記錄伸長、光源、觀測角及底層材料。

### 6.11 壓力襪紗線結構與伸長力學：Lozo et al. (2022)

Lozo、Penava、Lovričević 與 Vrljičak 的研究 *The Structure and Compression of Medical Compression Stockings*，刊於 *Materials*, 15(1), 353（2022-01-04），DOI 10.3390/ma15010353。出版者頁面列出作者、日期、卷期及文章編號；*Materials* 官方 Instructions for Authors 的「Editorial Process and Peer Review」明確說明該刊投稿均由領域專家 peer-review，並規定進入審查的稿件至少收集兩份 review reports。本文依該期刊政策列為 peer-reviewed 研究。

此研究比較醫療用 moderate- 與 high-compression pantyhose，重點是針織結構、紗線伸長／斷裂及穿著在木製腿模時的壓縮。論文沒有明確報告褲襪顏色，也不是本專案的時尚黑色 120D 樣本；因此只能作為可量測的 yarn／knit mechanics 參考，不能作為黑色光學材質證據。

對 moderate-compression pantyhose，作者描述 420-needle hosiery machine 與 1+1 plain inlaid structure。兩種 double-covered elastane yarn 的名目線密度分別為：
- **52 dtex ground yarn**：形成每針線圈；無 preload 的斷裂伸長為 364 ± 43%，可恢復／彈性變形區間為 140%。
- **232 dtex inlaid yarn**：不形成線圈，而以彎折 weft 路徑跨越相鄰 loop；無 preload 的斷裂伸長為 251 ± 28%，彈性變形區間為 120%。

作者指出 double-covered yarn 的 core 為 elastane、cover 為 nylon PA 6.6；文中所述該類紗線比例約為 70% elastane／30% PA 6.6。該 moderate-compression 褲襪腿部上方的 knitted fabric 在不同腿模與腿段的伸長也不同；例如 M7 木製腿模由踝部至 crotch 的伸長約 47% 至 127%，M9 約 60% 至 145%，M11 約 73% 至 164%。這些是該醫療襪及指定腿模的條件值，不是可直接套用於本專案的伸長分布。

該研究另分析 high-compression pantyhose：以 **120 dtex** ground yarn 形成每一 course 的 loop，並以 **700 dtex** double-covered yarn 作 inlaid weft；420 needles、E28 circular knitting construction。請特別注意：120 dtex = 108 denier，而本專案 120D = 133.333 dtex。兩者不可因數字同為 120 而視為相同線密度。此 high-compression sample 的結構也不等同於 120D fashion tights。

對本專案的可用結論：
- 材質資料結構應分開保存 ground／stitch yarn 與 inlaid yarn 的 linear density、construction、filament material、knit gauge、course／wale density 與穿著伸長；不能把整件褲襪壓成單一 denier 參數。
- Yarn tensile elongation、knitted-fabric elongation 與 hosiery-on-leg elongation 是不同量；不能互相替代，也不能把斷裂伸長當成日常穿著伸長。
- 52／232 dtex 與 120／700 dtex 是醫療壓力襪的研究樣本數據，不應直接填入黑色 120D 專案設定。它們可以作為日後索取供應商規格、拆紗測量與 tensile testing 時的欄位／方法參照。
- 本研究未提供黑色樣品的光譜反射、可見光透射、黑色染料吸收或 BRDF／BTDF；它不能補足黑色 120D 的光學參數缺口。

### 6.12 褲襪線圈幾何與紗線層級力學模型

Hideo Morooka、Yo-ichi Matsumoto 與 Harumi Morooka（1998）的 *A Geometric Analysis of the Stitch Form of a Circular Plain Knit Fabric Inserted Over a Cylinder*，刊於 *Textile Research Journal*, 68(12)，DOI 10.1177/004051759806801208。出版者紀錄列出三位作者、題名、卷期與 1998 年 12 月首次出版；摘要直接針對褲襪腿部 circular plain-knit stitch，指出 loop length 的幾何計算會依 cylinder radius、yarn diameter、courses、wales、covered height 及 each-course yarn length 等量變化。這支持將穿著腿部半徑、紗線截面、course／wale 與 stitch length 納入幾何輸入，而非只用 denier 決定 loop frequency。該文是幾何模型，不提供本專案 120D 紗線或黑色 hosiery 的實測光學常數。

Cherradi、Kebir、Boukhriss、Ennamiri 與 Benyoucef（2022）的 *Mechanical behaviour of 3D monofilament knitted fabrics: Modeling, simulation and validation*，刊於 *Journal of Industrial Textiles*, 51(4S), 5774S–5793S，DOI 10.1177/15280837221091578。出版者 PDF 首頁核對作者與卷頁；論文採 yarn-level model，將 yarn 離散為 nonlinear 3D beams，機械特性及 loop 幾何以實驗取得，再用 wale-wise tensile test 對模型驗證。這支持「線密度、幾何、機械曲線與接觸」需分開作輸入，以及 yarn-level simulation 必須由實測材料特性驗證；研究對象是工程用 3D monofilament knitted textile，不能把它的參數直接移植到細薄 fashion pantyhose。

*Journal of Industrial Textiles* 官方投稿政策將期刊列為 peer-reviewed，且採 double-anonymized review。這是期刊層級的審查政策核實，不表示不同紡織結構的參數可互相外推。

**對本專案的用途限制**：Morooka 1998 可補強 leg cylinder／loop geometry 的輸入欄位；Cherradi 2022 可補強紗線層級力學模型與實驗驗證方法。兩者都不能提供本專案黑色 120D 的纖維直徑、F0、IOR、roughness、透射率、孔隙率或彈性常數。

### 6.13 褲襪 covering level 與視覺 sheerness

Ishizawa、Wakako、Kanai、Shinohara、Nishimatsu、Shirai、Matsumoto 與 Morooka（2004）的 *Control of Sheerness in Pantyhose Fabric*，刊於 *Journal of Textile Engineering*, 50(1), 12–16，DOI 10.4188/jte.50.12。J-STAGE 出版者紀錄列出八位作者、2004 年卷期頁碼及摘要；摘要指出研究以 single-covered yarn 製成 circular plain-knitted pantyhose，比較不同 covering levels，並發現 covering level 會顯著影響腿部 sheerness 與視覺印象。研究亦指出，膝至踝小腿區域穿著／未穿著褲襪時的 lightness difference，其 mean 與 standard deviation 是重要評估量。

J-STAGE 的期刊介紹頁明確將 *Journal of Textile Engineering* 標示為 peer-reviewed journal；本篇在同刊中標示為 Original Paper。本文因此作為受同儕審查的直接褲襪研究使用。此證據支持：**denier 不是完整的 hosiery material descriptor**；即使總線密度相同，covered yarn 組成與 covering level 仍會影響外觀。不能把單一 120D 值當成唯一的 knit／optical input。

**對本專案的實作意義：**
- 保留 `declared_yarn_denier=120` 作為固定產品／供應鏈規格；同時確認它描述的是總紗線、ground/core yarn、cover yarn 或成品標稱值。
- 若樣本使用 covered yarn，將 covering construction／covering level 納入樣本 metadata；不得在沒有紗線規格或實驗資料時，推定包覆圈數或 covering ratio。
- 在固定腿模曲率與伸長率下，記錄 knee-to-ankle 分區的穿著／未穿著 lightness difference mean／standard deviation，作為外觀比對量；它不能替代光譜透射率。
- 將反射外觀、光譜透射、布面孔隙與紗線／線圈幾何分開量測。Ishizawa 2004 的 sheerness 結果不提供本專案黑色 120D 的 IOR、F0、roughness、DPF 或 shader alpha。


## 7. 建議的材質模型與分階段實作

### Phase 0：建立可重複的量測／渲染基準

先固定相機、曝光、色彩空間、光源方向及光源尺寸。建立同一腿部姿勢、同一放大倍率、同一背景的近／中／遠距離測試畫面。所有材質比較都使用同一組場景條件。現階段的純白 clear color 僅供 opaque diagnostic geometry 檢查 silhouette；它不是透明絲襪的校準背景，亦不能代替固定的皮膚／背景透射場景。透明材質 A/B 必須另外記錄背景顏色、底層物件、曝光與 alpha blend convention。

若有實物樣本，拍攝：
- 正面與斜視角；
- 大面積柔光與較小光源；
- 放鬆狀態與可控伸長狀態；
- 顯微／近攝影像及一般觀看距離影像。

商品照片只能當視覺目標，不是校準過的 BRDF／BTDF 測量。Pantyhose 實物測試還應記錄 yarn construction 與 covering level。Ishizawa 等人（2004）指出 single-covered yarn 的 covering level 會影響腿部 sheerness；研究亦將 knee-to-ankle 區域穿著／未穿著褲襪時的 lightness difference mean 與 standard deviation 作為外觀評估量。這些是 colorimetric／appearance metrics，不是 spectral transmittance；若渲染模型需要 transmission／BTDF，必須另作光譜及角度透射量測，不能由 ΔL* 或 covering level 代替。

對可取得的黑色實物樣本，可另採用 Laplanche 等人的穿著式色度比較程序：在固定腿模與位置分別使用黑／白背條、D65 illuminant、specular-included 測量，並保留樣本伸長狀態與重複量測紀錄。其 T_v=L_b*/L_w* 是相對反射式 CIE L* 指標，適合樣本排序及校準流程參考，不是光譜透射率、孔隙率或 alpha；若需要實際光譜透射，必須另行使用透射量測並固定拉伸條件。

### Phase 1：把 denier 從「alpha 旋鈕」改成物理輸入

固定產品標示 120D、elastic 65，但將「產品規格標籤」、「紗線線質量密度」、「針織結構」及「渲染光學參數」分開保存。120D 本身不需改名或從產品設定移除；它只是不適合直接充當 SI 物理 solver 的基礎數值。

**若 solver 以 yarn segment／beam 為物理單位，主線密度應使用 SI：**

$$\lambda = \frac{D\times10^{-3}\ \mathrm{kg}}{9{,}000\ \mathrm{m}} = \frac{D}{9{,}000{,}000}\ \mathrm{kg/m}$$

因此 120D 對應 $`\lambda=1.333333\times10^{-5}\ \mathrm{kg/m}`$。單一離散 yarn element 的質量可由 $`m_e=\lambda\thinspace \Delta s`$ 得到，其中 $`\Delta s`$ 是該 element 的實際 rest/current yarn arc length（依求解器所定義的質量更新方式而定）。使用 kg、m、s 可與重力、慣性、力、應力及時間步長保持一致量綱；D／tex／dtex 則保留作供應鏈和紡織規格交換欄位。

**若 solver 仍以整片 hosiery shell／patch 為單位，不能把 λ 直接當成面密度。** 需要每單位布面積內的紗線總長 $`L_y/A`$，才可計算理想化面密度 $`\mu_A=\lambda(L_y/A)`$。$`L_y/A`$ 又取決於 stitch length、course／wale density、局部腿圍與穿著伸長狀態；不能只用 120D 推得。對即時 shell solver，可優先使用實測或校準所得的面密度（kg/m²）及有效 membrane／bending constitutive response；yarn-beam 模型可先作離線 reference，不必預設逐根紗線即時求解。

至少應分開保存：
- `declared_yarn_denier`、`yarn_linear_density_tex`、`yarn_linear_density_kg_per_m`：標稱及換算後的線密度，並註明標稱值描述總紗線、ground yarn、cover yarn 或其他組分。
- `yarn_construction`、`covering_level`（若為 single-covered／double-covered yarn）、covering yarn 與 ground/core yarn 的線密度及其規格來源；不能只存一個 120D scalar。
- `filament_count`／`dpf`、`fiber_material`、各組分 linear density、`yarn_construction`（covered yarn／regular multifilament／core／cover／inlaid yarn）與 covering configuration。
- `yarn_cross_section`、等效截面面積／形狀、`knit_stitch_length`、局部腿部半徑、`course_density`、`wale_density`、`yarn_length_per_fabric_area`。
- yarn tensile stress–strain、彎曲／扭轉剛度、紗線間摩擦與接觸參數；布面放鬆／伸長狀態的面密度及 biaxial／shear response。
- `relaxed_coverage`、`stretched_coverage`、孔隙分布及其量測影像／方法；另存 rendering-only `F0`、roughness、absorption、reflection 與 effective transmission／coverage parameters。

線密度只能直接提供每單位長度的質量。只有在材料密度已知、截面均勻且視作實心圓形單絲的理想模型下，才可由 $`\lambda=\rho A`$ 推得直徑；複絲、包覆紗、彈性芯紗、非圓截面及內部空隙都會破壞這個簡化假設。請勿把 120D 推成纖維半徑、針織頻率、孔隙率、布面厚度或 alpha。

在未取得供應商 COA、紗線拆解／截面影像及受控 tensile／knit measurements 前，以上未量得項目全部標示為待校準，不得填入看似精確的常數。

### 專案參考資料夾 `ref/`

`ref/` 收錄與褲襪物理模擬相關的論文 PDF，以及真實褲襪圖片 PNG/JPG。渲染、材質、針織微結構、shader、尺度過濾、外觀比對或驗收工作都可在任何階段按需求查閱；它是持續可用的研究／視覺參考來源，不限於某一實作階段。

- 論文可用於理解模型、實驗方法、材料／紗線結構及可觀察現象。引用時記錄作者、題名、出版資訊、樣本與測量條件，以及實際使用的頁碼／圖表；不同紗線結構、產品、伸長狀態或照明條件下的係數不得直接當成本專案的校準值。
- 真實圖片可用於比較黑色調性、紋理尺度、方向性、高光分布及不同觀看距離的外觀。除非影像附有可追溯的尺度、相機、光源、曝光、樣本與伸長資訊，否則只作定性視覺參照，不可從單張照片反推出 IOR、F0、roughness、coverage、porosity 或 transmission。
- 工作紀錄列出實際參考的 `ref/...` 檔案及論文頁碼／圖表，並說明它支持的是模型假設、視覺方向還是量測方法。參考檔保持原樣，不自動複製到 runtime assets。

### Phase 2：分離纖維反射、紗線結構與孔隙透射

將原本單一 density 拆成概念上不同的項目：

1. **纖維本體**：黑色染色尼龍／聚醯胺的吸收與介電反射。
2. **纖維束／紗線**：紗線方向、纖維微表面粗糙度與有限度的各向異性。
3. **針織幾何**：線圈覆蓋率、紗線遮蔽與孔隙分布。
4. **薄層透射**：纖維材料本身的透射（若有足夠量測資料）與孔隙透光分開處理。

並將 reflection、coverage 與 transmission 作獨立輸出／參數：纖維本體的 dielectric reflection 不應被 denier coverage 直接當作亮度旋鈕；未解析孔隙的 coverage mixture 應在 compositing 時只套用一次，避免把 alpha 預乘後又使用 straight-alpha blend 而重複衰減。所有 `F0`、roughness 與孔隙參數在實物量測前標記為 uncalibrated。

alpha blending 可以作為即時近似，但不能把 alpha 數值直接宣稱為真實孔隙率。若採 coverage／transmittance 混合，需明確定義它代表的是像素覆蓋率、有效透射率還是混合權重，並避免重複計入。

### Phase 3：替換手工高光為介電微表面模型

以非金屬介電反射為基礎，使用 Fresnel、微表面法線分布、visibility／masking-shadowing 及能量一致的漫反射／透射分配。再以紗線方向建立切線框架，控制各向異性粗糙度。

先做 isotropic dielectric baseline，再逐步加入 anisotropy。不要一開始加入 velvet cloth sheen、固定青藍 rim 或多條人造亮帶。反光的形狀應主要由材質參數與實際光源共同決定。Morooka et al. [18] 的 covered-yarn 與 regular-multifilament 樣本顯示，反射點分布可能與紗線包覆幾何及纖維表面方向有關；故在選擇單一各向異性 NDF 前，應先確認實物屬於哪種 yarn construction。若為 covered yarn，可把 covering-yarn winding orientation 導出的局部法線／方向分布列為候選；若是 regular multifilament，則須以其實際纖維截面及排列另行判斷。這是由該研究提出的機制形成的建模假設，不是已驗證的本專案 shader 解法。

在 tangent frame 穩定且測試條件固定後，可將 anisotropic GGX 作為待驗證候選，而不是未經校準的預設替代品。令 W 為 wale 方向、T 為其切平面正交方向，H 為 normalized half vector，則候選 NDF 可寫成：

$$D_{anisoGGX}(H)=\frac{1}{\pi\alpha_W\alpha_T\left[\left(\frac{H\cdot W}{\alpha_W}\right)^2+\left(\frac{H\cdot T}{\alpha_T}\right)^2+(H\cdot N)^2\right]^2}$$

並以 `f_s = D G F / (4 max(N·L,ε) max(N·V,ε))` 組成 microfacet specular term；`F`、`G` 分別代表 Fresnel 與 masking-shadowing。此式只定義候選數學結構，並未指定任何未量測的 nylon `F0` 或兩軸 roughness。比較時應保留 HTML strip model 作 A/B baseline，逐一隔離 lobe、microstructure modulation 與 light-source size；不能同時更改幾何、alpha、光照及 shader 係數後再把差異歸因於 BRDF。

### Phase 4：多尺度針織訊號聚合

以螢幕空間 texture footprint 決定可解析程度：
- 遠距離：聚合線圈覆蓋率、平均法線分布與粗糙度，抑制單個線圈的週期明暗；
- 中距離：保留低對比的 course/wale 結構；
- 近距離：才逐漸顯示纖維／紗線細節。

目前已有 `fwidth` 過濾，但必須檢查所有輸出通道是否一致使用 footprint；不能只過濾某一個訊號，卻讓同一訊號透過另一個 alpha／glints 分支重新出現。
此外，遠景聚合要同時穩定 coverage、mean normal distribution、roughness、specular energy，以及反射點的有效 density／area distribution；不能只把週期圖案降對比，卻保留高頻訊號對 `glints` 的放大。Morooka Figure 9 的門檻統計可作為局部反射點面積與數量必須分開觀察的依據，但其數值只屬於該文樣本與量測尺度，不可直接當成本專案的 texture target。細薄褲襪不應套用厚針織物的明顯 loop parallax／silhouette displacement；2026 的 surface-based knitted-fabric multi-scale 研究可借用 footprint aggregation 與 roughness adaptation 原理，但其 thick-stitch geometry 不應直接移植到 pantyhose [10]。

### Phase 5：GPU 成本與品質驗證

優先採用 pixel shader 解析模型及小型 1D／2D LUT。只有在量測與視覺測試證明必要時才考慮更高成本的 parallax 或顯式曲線。測試項目：
- 1080p、1440p、4K；
- 近／中／遠距離；
- 靜止與拖拉時；
- GPU timestamp 與 CPU frame time；
- 不同 GPU 的 shader 編譯及輸出一致性；
- alpha 排序、深度狀態及與皮膚的交界。

不可只以 FPS 判斷改善；也要比較相同像素條件下的高光形狀、遠景閃爍、線圈 aliasing、黑色均勻度及孔隙感。

## 8. 研究結論與限制

目前證據支持以下判斷：

- 120D 是紗線線密度，不是布料厚度或透明度；產品標示可保留 D，但 yarn-level SI dynamics 應使用 λ（kg/m），shell-level dynamics 應另行取得 μ_A（kg/m²）。120D 換算得 λ=1.333333×10⁻⁵ kg/m，不能直接當成布面密度。
- 褲襪外觀與力學同時受紗線線密度、單絲數／DPF、紗線截面與組成、loop length、course／wale density、腿部曲率、紗線間接觸、伸長及表面整理影響；denier 只提供線質量密度的一個維度。
- Laplanche 等人提供直接黑色襪品的穿著式色度比較方法，但只涵蓋五款 class II 壓力襪，並未提供 120D 時尚褲襪的物理參數。
- 現有 shader 把 denier 直接帶入 alpha 經驗式，且讓線圈訊號影響顏色、alpha 與高光，確實有結構性理由造成「環狀棉質」視覺。
- 多尺度針織聚合、纖維／紗線分層散射與介電各向異性反射是有文獻根據的方向，但目前沒有證據足以給出 120D 黑色褲襪的精確 IOR、粗糙度、孔隙率或 DPF。
- 2026 年多尺度針織論文主要面向具有明顯立體線圈的針織物，不能不加區別地套用到細薄褲襪；其多尺度聚合原理比其線圈幾何本身更適合借鑑。
- 沒有取得實際產品的紗線 COA、顯微照片及受控光學量測前，任何「精確 120D 物理材質」的數值都只能是待驗證估計。

因此，120D **不必從產品設定中移除**，但不應是物理 solver 內部唯一或主要的原始變數：保留 declared denier，轉成 SI 線質量密度 λ（kg/m）；若使用 shell／patch solver，則另由可量測的 yarn length per fabric area 求／校準面密度 μ_A（kg/m²），並取得 tensile、bending、shear、friction 與 knit geometry。沒有這些資料前，不能由 120D 宣稱得到物理厚度、直徑、孔隙率或光學 alpha**。不可把 120D 直接換算成 shader alpha、纖維直徑或固定的線圈頻率。**

## 9. 參考資料

### 標準與可靠公開技術資料

1. International Organization for Standardization. (2016). *ISO 1144:2016 — Textiles — Universal system for designating linear density (Tex System).*  
   https://www.iso.org/standard/70774.html
2. International Organization for Standardization. (1994). *ISO 2060:1994 — Textiles — Yarn from packages — Determination of linear density (mass per unit length) by the skein method.* ISO 公開頁面於 2025 年確認仍為現行版本。  
   https://www.iso.org/standard/6837.html
3. ASTM International. *ASTM D1059-17(2022) — Standard Test Method for Yarn Number Based on Short-Length Specimens.*  
   https://store.astm.org/standards/d1059
4. World Health Organization. (2023). *Implementation guidance (Module 3): Phys/Chem tests for ITNs — Verification of denier and tensile strength.*  
   https://extranet.who.int/prequal/sites/default/files/document_files/IG_Denier%20and%20tensile%20strength_v1.0_Nov_2023.pdf

### 褲襪與針織物實驗研究

5. Tomovska, E., Hes, L., & Zafirova, K. (2023). *Water vapour permeability of nylon pantyhose.* Hemijska Industrija, 77(3), 203–210. DOI: 10.2298/HEMIND230103019T.  
   https://doi.org/10.2298/HEMIND230103019T
6. Lozo, M., & Vrljicak, Z. (2016). *Structure and Elongation of fine Ladies’ Hosiery.* IOP Conference Series: Materials Science and Engineering, 141, 012017. DOI: 10.1088/1757-899X/141/1/012017.（會議論文，作補充實驗資料。）  
   https://doi.org/10.1088/1757-899X/141/1/012017
7. Imrith, M. K., Unmar, R., & Rosunee, S. (2016). *Determination of Knitted Fabric Porosity Using Digital Imaging Techniques.* Advances in Materials Science and Engineering, 2016, 6470351. DOI: 10.1155/2016/6470351.  
   https://doi.org/10.1155/2016/6470351

### 電腦圖學／紡織外觀模型

8. Aliaga, C., Castillo, C., Gutierrez, D., Otaduy, M. A., Lopez-Moreno, J., & Jarabo, A. (2017). *An Appearance Model for Textile Fibers.* Computer Graphics Forum, 36(4), 35–45. DOI: 10.1111/cgf.13222.  
   https://doi.org/10.1111/cgf.13222
9. Zhu, J., Montazeri, Z., Aubry, J., Yan, L., & Weidlich, A. (2023). *A Practical and Hierarchical Yarn-based Shading Model for Cloth.* Computer Graphics Forum, 42(4), e14894. DOI: 10.1111/cgf.14894.  
   https://doi.org/10.1111/cgf.14894
10. Khattar, A., Aubry, J.-M., Yan, L.-Q., & Montazeri, Z. (2026). *A Texture-Free Multi-Scale Model for Surface-Based Rendering of Knitted Fabrics.* Computer Graphics Forum, e70356. DOI: 10.1111/cgf.70356.  
    https://doi.org/10.1111/cgf.70356
11. Irawan, P., & Marschner, S. (2012). *Specular Reflection from Woven Cloth.* ACM Transactions on Graphics, 31(1). DOI: 10.1145/2077341.2077352.  
    https://doi.org/10.1145/2077341.2077352

### 開源渲染器文件與程式碼

12. Google Filament, *Material Models / Cloth BRDF documentation and implementation.*  
    https://github.com/google/filament/blob/main/docs/Filament.md.html
13. Mitsuba 3, *BSDF plugins — The Thin Principled BSDF (principledthin).*  
    https://mitsuba.readthedocs.io/en/v3.7.0/src/generated/plugins_bsdfs.html
14. Mitsuba 3 source, *principled.cpp.*  
    https://github.com/mitsuba-renderer/mitsuba3/blob/master/src/bsdfs/principled.cpp

### 專案內部依據

15. Native source page: `silk.html`（本次核對 blob：`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`）。  
    https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
16. Historical native HLSL source: `shaders/stocking.hlsl`（D3D11 legacy only; not an Android shader input）.  
    https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/stocking.hlsl
17. Porting status: `docs/PORTING.md`.  
    https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/PORTING.md

### 補充之褲襪反射與透射研究

18. Morooka, H., Wakashima, K., Matsumoto, Y., & Morooka, H. (1999). *Reflective Properties of Pantyhose Cloth as Analyzed by an Image Analysis System*（以影像分析系統分析褲襪布料的反射性質）. Textile Research Journal, 69(1), 68–74. DOI: 10.1177/004051759906900111.（直接褲襪反射實驗；已核讀七頁全文。）  
   https://doi.org/10.1177/004051759906900111  
   https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/ref/morooka1999.pdf
19. Sirikasemlert, A., & Tao, X. (1999). *Effects of Fabric Parameters on Specular Reflection of Single-Jersey Knitted Fabrics.* Textile Research Journal, 69(9), 663–675. DOI: 10.1177/004051759906900907.（單面針織布反射研究，作為纖維／紗線光學方法參考，不直接等同褲襪。）  
   https://doi.org/10.1177/004051759906900907

審查制度核實：SAGE 公開的 Textile Research Journal peer-review policy 說明該刊採 double-anonymized review；一般稿件在 revise／accept 決策前須有兩份 independent reviews，Letters to the Editor 例外。此為期刊審查政策，與本篇上傳 PDF 是否可公開下載是不同問題。  
https://journals.sagepub.com/author-instructions/TRJ  
論文出版者紀錄（作者、標題、卷期、頁碼及摘要）：https://journals.sagepub.com/doi/10.1177/004051759906900111

同卷 IOP Conference Series: Materials Science and Engineering, 141 的 publisher peer-review statement 確認該卷論文經 proceedings editors 管理的 expert-referee review；因此 [6] 可作為經同行審查的會議論文，但仍僅作伸長結構的輔助證據，不作褲襪光學數值。  
https://doi.org/10.1088/1757-899X/141/1/011002

Hemijska Industrija 官方期刊頁面明載所有投稿均經 peer review；Wiley 對 Advances in Materials Science and Engineering 的 author guidelines 亦確認其原創研究稿採 single-anonymized peer review。  
https://www.ache-pub.org.rs/index.php/HemInd/en/about  
https://onlinelibrary.wiley.com/page/journal/5928/homepage/author-guidelines

20. Morooka, H., Wakashima, K., Azuma, Y., Matsumoto, Y., & Morooka, H. (1999). *Visual Impression and Optical Properties of Pantyhose and Tights.* Sen'i Kikai Gakkaishi (Journal of the Textile Machinery Society of Japan), 52(9), T186–T194. DOI: 10.4188/transjtmsj.52.9_T186.（J-STAGE 免費全文；該刊標示 peer-reviewed。）
   https://doi.org/10.4188/transjtmsj.52.9_T186
   https://www.jstage.jst.go.jp/article/transjtmsj1972/52/9/52_9_T186/_article/-char/en

21. Matsumoto, Y., Shinohara, K., Takatera, M., Azuma, Y., & Morooka, H. (1999). *Light Transmittivity of an Extended Circular Plain Knitted Fabric.* Textile Research Journal, 69(9), 641–647. DOI: 10.1177/004051759906900904.（透射率、covered-yarn covering level 與針織伸長的關係；出版者公開摘要。）
   https://doi.org/10.1177/004051759906900904

22. Laplanche, M.-A., Drean, E., Convert, R., & Schacher, L. (2014). *New method to measure compression stockings transparency.* Journal of Industrial Textiles, 43(4), 577–592. DOI: 10.1177/1528083712471695.（五款黑色 class II 聚醯胺／彈性纖維壓力襪；提供結構參數與穿著式反射色度比較方法，不是 120D 時尚褲襪的透射率數據。）
    https://doi.org/10.1177/1528083712471695

23. Lozo, M., Penava, Ž., Lovričević, I., & Vrljičak, Z. (2022). *The Structure and Compression of Medical Compression Stockings.* Materials, 15(1), 353. DOI: 10.3390/ma15010353.（醫療壓力褲襪的 ground／inlaid yarn、針織結構、紗線伸長與木製腿模量測；未提供黑色材料的光學參數。）
    https://doi.org/10.3390/ma15010353

24. Morooka, Hideo; Matsumoto, Yo-ichi; & Morooka, Harumi. (1998). *A Geometric Analysis of the Stitch Form of a Circular Plain Knit Fabric Inserted Over a Cylinder.* Textile Research Journal, 68(12), 930–936. DOI: 10.1177/004051759806801208.（直接針對褲襪腿部圓筒上的 circular plain-knit loop geometry；出版者摘要所列幾何變數包括腿部圓筒半徑、紗線直徑、courses／wales、covered height 與每 course 紗長。SAGE 的期刊審查政策說明 Textile Research Journal 採 double-anonymized peer review。）  
    https://doi.org/10.1177/004051759806801208  
    https://journals.sagepub.com/author-instructions/TRJ

25. Cherradi, Y., Kebir, H., Boukhriss, A., Ennamiri, H., & Benyoucef, M. (2022). *Mechanical behaviour of 3D monofilament knitted fabrics: Modeling, simulation and validation.* Journal of Industrial Textiles, 51(4S), 5774S–5793S. DOI: 10.1177/15280837221091578.（紗線以 nonlinear 3D beams 表示，紗線力學特性與 loop 幾何由實驗取得，並以 wale-wise tensile test 驗證；其研究對象並非細薄 fashion hosiery，僅作模型結構／驗證方法參考。）  
    https://doi.org/10.1177/15280837221091578

*Journal of Industrial Textiles* peer-review policy 核實：[SAGE Submission Guidelines](https://journals.sagepub.com/author-instructions/jit) 將該刊明確標示為 peer-reviewed，並列出 double-anonymized review。此為期刊層級審查政策，不支持將 3D monofilament knitted textiles 的物理數值外推到 hosiery。


26. Ishizawa, H., Wakako, L., Kanai, H., Shinohara, K., Nishimatsu, T., Shirai, H., Matsumoto, Y., & Morooka, H. (2004). *Control of Sheerness in Pantyhose Fabric.* Journal of Textile Engineering, 50(1), 12–16. DOI: 10.4188/jte.50.12.（直接研究 pantyhose single-covered yarn 的 covering level 與 sheerness；J-STAGE 出版者頁核對作者、題名、摘要及卷頁；大學研究者資料庫標示為 peer-reviewed／refereed。）  
    https://doi.org/10.4188/jte.50.12  
    https://www.jstage.jst.go.jp/article/jte/50/1/50_1_12/_article/-char/en  
    https://www.jstage.jst.go.jp/browse/jte/-char/en

27. ISO 1144:2016. *Textiles — Universal system for designating linear density (Tex System).* International Organization for Standardization.（官方頁面說明 Tex System 用於表示線密度並包含不同編號系統間的換算表；頁面記載 2021 年 review 後 confirmed，仍為 current。）  
    https://www.iso.org/standard/70774.html

期刊審查制度核實：[Materials — Instructions for Authors](https://www.mdpi.com/journal/materials/instructions) 的「Editorial Process and Peer Review」明載該刊投稿由領域專家 peer-review，進入審查的稿件至少取得兩份 review reports；本文刊於 *Materials* 正式期刊，而非 MDPI Proceedings Series。

期刊審查制度核實：[Journal of Industrial Textiles — Submission Guidelines](https://journals.sagepub.com/author-instructions/JIT) 明確將該刊標示為 peer-reviewed，並列出 double-anonymized review；此為期刊層級審查政策，不表示研究樣本或測量方法因此可直接外推到其他 hosiery 類型。


---

## 附註：引用與可核實範圍

本報告未使用未經核實的逐字外文引文；非中文文獻均以中文轉述其研究方法與結論，並列出原始出版者或標準機構網址。ISO／ASTM 標準全文部分需付費取得；因此對標準程序只採用官方公開摘要、公開預覽及 WHO 指引中明確引用的規範，不宣稱已取得或逐條核對付費全文。學術研究的作者、標題、年份、期刊／會議資訊及 DOI 已依出版者頁面或論文首頁核對。對 2016 IOP 會議論文，已明確標示其會議論文性質，不將其當作期刊論文證據。


## Native shader checkpoint（2026-12-22）

本 branch 的 shaders/hosiery.hlsl 已從三條手工 Gaussian strip highlight 改為 provisional anisotropic GGX dielectric microfacet highlight。反射項使用 tangent-space wale/course axes、GGX normal-distribution term、Smith masking-shadowing 的 separable lambda form，以及 Schlick Fresnel；目前兩組 directional highlight 仍是 scene lighting approximation，並非積分過的 area-light transport。

目前 shader 初始值為 F0=(0.04,0.04,0.04)、wale/course roughness=(0.34,0.48)。這些數字沒有來自本專案 hosiery 樣本的 IOR、反射率、roughness 或 BRDF measurement，必須標記為 uncalibrated。此改動只提升 reflection lobe 的模型結構，不代表已完成 yarn/fiber multi-scattering、knit pore transmission、spectral absorption、measured Fresnel 或整體 optical calibration。既有 baseDensity=0.966、view-angle coverage 與 knit-related density terms 仍屬 legacy empirical appearance heuristic；120D 本身不支持把它們解讀為實測 opacity。

舊 HLSL 的 silkKnitDetail footprint resolve 將 knit、filament、slub、wale 四個 lane 一併過濾；這是 D3D11 historical implementation。Android GLSL port 必須依 GLSL for Vulkan 與 Vulkan derivative execution rules，僅在合法 fragment-shader derivative context 使用 dFdx／dFdy／fwidth；不可將 HLSL intrinsic 或其 compiler assumptions 直接複製。
https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/dx-graphics-hlsl-fwidth

各向異性 microfacet masking-shadowing 的理論背景可參考 Eric Heitz，〈Understanding the Masking-Shadowing Function in Microfacet-Based BRDFs〉，Journal of Computer Graphics Techniques 3(2), 2014, pp. 48–107：
https://jcgt.org/published/0003/02/03/

下一個 optical acceptance gate 仍是固定光源、曝光、背景、相機與樣本 stretch／orientation，取得可追溯實物 hosiery sample，量測 directional reflectance／transmission，再 fit F0、roughness axes、coverage 與 pore terms。此歷史候選的 HLSL SM5／D3D11.1 測試不能作為 Android 驗收。Android port 尚待 glslc／SPIR-V validation、Vulkan pipeline／GPU comparison、sampling/aliasing review 與 material calibration。


## Native shader visual-fit checkpoint（2026-12-23）

本次直接比較 `ref/FZKcu4DaMAg3ag6_M.png`（2143×2325、RGBA8、sRGB）與 `tests/test_general_debug1.png`（近距離）及 `tests/test_general_debug2.png`（遠距離）。目標圖呈深藍黑、低光澤、細節低對比；近景實機圖的規律 knit 細節對比偏強，遠景實機圖的布面則較灰、偏中性。這是不同拍攝／渲染條件下的定性比較，不是 pixel-match 或受控光學量測。

`shaders/hosiery.hlsl` 本次只調整現有模型的視覺響應：
- 基底黑色染料係數由 legacy `(0.092,0.091,0.098)` 改為冷藍黑 `(0.028,0.033,0.050)`；這是未校準的 shader 外觀係數，不代表染料光譜或實物反射率。
- 新增 `silkDetailCoverageGain=0.60` 與 `silkDetailColorGain=0.48`，分別縮放現有 knit／filament／slub／wale 紋理對 coverage 與顏色的貢獻，也縮放 stretched-knit 的對應項；保留原始頻率、`fwidth`、footprint thresholds 及各 lane 的生成方式。

未改動 `baseDensity=0.966`、view-angle／stretch retention、F0、roughness axes、GGX／Smith／Schlick 反射結構、光源方向與 phase、hem／seat response、alpha output、透明 blend／depth／leg ordering、yarn-shadow resources／skin receiver、C/GLSL-to-SPIR-V ABI 或 runtime resource 數量。沒有新增 panel mask、knee transmission 或其他由照片無法證實的材料機制。

這些改動只屬 visually guided、uncalibrated appearance tuning。比較圖沒有統一曝光、相機響應、光源幾何與腿部姿勢，故不能宣稱已匹配實物或完成 120D 光學校準。Android NDK／Gradle build、glslc／spirv-val、Vulkan 1.1 runtime 與固定條件近／遠距 capture 尚待目標 Android 12 AArch64 裝置驗收。

## Native hosiery visual review（2026-12-23：第二輪實機圖）

本輪新圖 tests/test_general_debug3.png／tests/test_general_debug4.png 顯示：上一輪 global gains 後近景仍有規律的高頻 knit pattern；遠景則已平滑化為深灰布面，膝部有局部亮區。這些圖使用白色 diagnostic background，且未提供與目標照片相同的相機、曝光、光源與姿勢，故只作 qualitative runtime evidence。

下一階段不應繼續盲目降低全域 detail gain。應分開 loop/course periodic signal、wale directionality 與 slub variation，對 periodic lane 建立 footprint-dependent mean/variance aggregation，使細節在低於 pixel resolution 時收斂到穩定平均 coverage/color，而不是共同乘上 fade-to-zero scalar。Reflection 仍以 anisotropic GGX 作 baseline；在受控 lighting 前不改 F0／roughness，也不新增 LTC sheen。Coverage alpha 仍不得當成 pore fraction；膝部亮區亦不能單獨證明 transmission。


## Android Vulkan shader checkpoint（2026-12-25）

`native-armv8-dev` 的 Vulkan GLSL 已開始使用 hosiery-specific shading：
vertex stage 傳遞 world normal 與由 `rest_wale` 轉換的 wale direction；fragment stage 以 normalized `-camera.forward` 建立 constant orthographic view vector，
並採用 provisional anisotropic GGX dielectric reflection、height-correlated
Smith geometry term 與 Schlick Fresnel。

目前 `F0=(0.04,0.04,0.04)`、wale/course roughness=(0.34,0.48) 只是
未校準的 shader 起始值，並非由本專案黑色 120D 樣本的 IOR、方向反射率或
BRDF measurement 擬合。它們不可被描述成實物材料常數。既有 0.50 preview
opacity 仍是 rendering preview multiplier，不是 pore fraction、光譜
transmission 或實測 coverage。

本切片尚未消費 UV／stretch.w，也未實作 periodic loop/course footprint
aggregation、fiber/yarn multi-scattering、pore transmission、spectral
absorption、skin/yarn shadow 或實物 calibration。下一個 shader slice 應先
建立固定光源／相機／pose／伸長的近中遠景 capture protocol，再獨立實作
periodic knit lane 的 footprint-dependent mean/variance aggregation；不可
同時任意調整 roughness、coverage 與 lighting。

此為 source-level implementation checkpoint。ABI-v3 的 glslc／SPIR-V
validation、C ABI reflection、Debug／Release NDK build、Vulkan runtime
及實機視覺比較仍待執行；ABI-v2 前的成功 build log 不適用於此版本。


## Android Vulkan shader checkpoint: UV periodic knit footprint filtering (2026-12-25)

The latest accepted Android real-device image is
`tests/test_shader_debug1.jpg`. It is the current visual baseline and shows
visible directional hosiery reflection; this is accepted as evidence that
reflection rendering succeeds in the captured setup. A single close-up does
not establish physical calibration, angle independence, near/mid/far stability
or device-wide correctness.

The next source slice activates the existing UV vertex attribute and forwards
the stocking UV chart to the fragment stage. It separates a course/loop phase
and a wale/rib phase, then applies fragment-footprint attenuation to the first
and second harmonics. Per-lane mean and variance proxies are used for slight
base-colour modulation and independent roughness broadening. The calculation
is analytical and inexpensive, but does not exactly integrate the legacy
non-sinusoidal band functions.

The 242/660 and 189/82 periodic frequencies are provisional visual priors
audited from the legacy `silk.html` shader. They are not derived from 120D,
and do not identify the physical yarn construction, course/wale density or
stitch length of the target garment. The moment weights and response gains
also remain uncalibrated.

The anisotropic GGX/Smith/Schlick reflection structure, provisional F0,
transparent opacity output, blend state, far/near leg order and back/front
passes remain in place. The alpha value remains a preview multiplier, not a
measurement of pore fraction or transmission. No stretch-driven optical
response, fiber/yarn multiple scattering, pore transmission, spectral
absorption or yarn/skin shadow is added by this slice.

The next acceptance capture must compare this commit under the same controlled
camera, lighting, pose, exposure, background and stretch setup at near, middle
and far distances. NDK GLSL compilation, SPIR-V 1.3 validation/reflection,
host regression, full environment checks, Debug/Release builds and Android
device comparison are still required; the accepted screenshot and saved logs
predate this source change.

## Android Vulkan shader checkpoint: legacy-derived stretch cue for periodic lane weighting (2026-12-25)

The existing per-vertex `stretch` stream is now forwarded from
`auxiliary.w` through vertex location 4 to a scalar fragment varying. In the
HOSIERY-only fragment branch it controls a smooth transition from a
0.53 course / 0.47 wale filtered periodic mean toward the wale/rib mean:
`0.55 * smoothstep(0.65, 1.8, clamp(stretch, 0, 5))`.

The transition follows the visual weighting shape used by legacy
`silk.html` `stretchedKnit`; it does not reproduce the legacy band function,
and it changes only the small periodic base-colour mean modulation. Roughness
moments, reflection inputs, alpha/preview opacity and transparent pass state
are unchanged.

The CPU scalar is inherited from the legacy-derived solver path. It has no
validated SI-unit interpretation and is not measured fabric strain, stress,
porosity, yarn extension data or a constitutive parameter. The new response
gain and thresholds remain uncalibrated visual controls. This source change
has not yet been built or compared on the target device; matched near/mid/far
captures under fixed pose, stretch, camera, lighting, exposure and background
remain the next visual gate.


## Verification reconciliation — 2026-12-26

The current saved `tests/compile.log` is 98 lines (blob `a423f30a9f4a8233154dd4bcf471ef084078fa11`). It records NDK r30 / API 31 / arm64-v8a, schema-5 SPIR-V 1.3 reflection, native compilation/link, APK ZIP alignment, v3 signing and payload/ELF audit.

The associated `tests/debug.log` is 138 lines (blob `0f7275344d5378c4a625bb076776c0ad7c68f306`). It records Xiaomi 22041219NY / Android 12 / Mali-G57 MC2 / Vulkan 1.1.177, renderer initialization on window creation and resize, `format=43 color_space=0` for both swapchain generations, HOSIERY drag, two-finger camera takeover, cleanup return markers and `SESSION_END status=normal`.

Both logs report build revision `fad39d3155ad9c80532730195438d096969b00de` and working-tree state `dirty`. They provide build/device evidence for that parent snapshot and supersede the earlier statements that the WSI format pair and normal session end were absent. They do not validate the later schema-6 preview-alpha source change.

The saved evidence covers the stretch-driven periodic lane-weighting source checkpoint and the parent WSI sRGB/blendable-output and teardown diagnostics. It does not constitute a controlled visual comparison, establish calibrated hosiery optics or validate physical transmission. The current schema-6 proxy-separation source must be rebuilt and run separately. Fixed near/middle/far captures under identical pose, stretch, camera, lighting, exposure and background remain the visual acceptance gate; measured reflectance/transmission evidence remains necessary for optical calibration.

## Android Vulkan checkpoint: preview coverage／yarn-transmission proxy separation (2026-12-26)

The HOSIERY fragment path now keeps two rendering controls separate:

- `parameters.x` is `preview_coverage_proxy` for HOSIERY; opaque materials retain the existing opacity-multiplier meaning.
- `base_color.a` is `yarn_transmission_preview_proxy` for HOSIERY. Opaque materials continue to use `base_color.a` as ordinary alpha.

The current straight-alpha preview output is:

`alpha_preview = clamp(preview_coverage_proxy) * (1 - clamp(yarn_transmission_preview_proxy))`.

The smoke-scene defaults are 0.50 and 0.0. The old output was `base_color.a(1.0) * preview_opacity(0.50)`; the new output is `0.50 * (1 - 0.0)`. The default scalar alpha is therefore unchanged by construction. This is channel separation for future controlled appearance experiments, not evidence of an optical improvement.

Neither control is a measured fabric coverage, pore fraction, yarn transmission, spectral transmittance or BTDF. The scalar source-alpha blend does not solve wavelength-dependent absorption, angular transmission, fiber/yarn multiple scattering, or separate reflected/transmitted radiance. No value is derived from denier. The change does not add textures, AImageDecoder upload, skin/yarn shadows or measured material data. The C push-constant block remains 32 bytes and scene ABI remains v3; the shader-interface manifest schema advances to 6 to describe the semantic contract.

The saved `tests/compile.log` and `tests/debug.log` are from the parent schema-5 source snapshot and do not validate this schema-6 source. GLSL/SPIR-V validation, Debug/Release build, APK package audit, host regressions and target-device rendering still require a new run. Fixed-condition near/middle/far comparisons and actual hosiery reflectance/transmission measurements remain the optical acceptance gate.


## Android Vulkan shader checkpoint: footprint-filtered periodic micro-normal (2026-12-26)

The HOSIERY fragment shader retains the existing course/wale periodic signal and stretch blend, but now computes a conservative screen-space phase footprint from the UV derivatives. For the cross-axis cosine modulation, the bound uses the triangle inequality on the UV screen-x/screen-y derivatives instead of relying only on the local derivative of the modulated phase; this avoids under-filtering when local phase derivatives partially cancel. Fundamental and second-harmonic moments use a Gaussian prefilter corresponding to `sigma=0.5` screen pixels (`exp(-2π² sigma² footprint²)`), with the second harmonic attenuated using four times the exponent. The analytic gradient uses the same fixed footprint attenuation and the UV-chain-rule phase derivatives, without differentiating `fwidth` output.

The cotangent construction combines that gradient with the location-5 world-position varying and perturbs only the shading normal. It guards degenerate projected area and non-finite slope length. The legacy `silk.html` `0.0014/0.0035` coefficients came from the separate patterned-yarn `openCoverage` texture branch; the plain black hosiery periodic signal is a different input. The shader therefore replaces that unverified transfer with explicit provisional controls `SILK_HOSIERY_MICRO_HEIGHT_SCALE=0.00035` and `SILK_HOSIERY_MICRO_SLOPE_LIMIT=0.20`. These are uncalibrated model-space appearance controls, not measured yarn/fiber geometry, relief or a value derived from 120D.

The close/middle/far captures now stored as `tests/test_hosiery_debug1_close.jpg`, `tests/test_hosiery_debug1_middle.jpg.jpg` and `tests/test_hosiery_debug1_far.jpg` show strong regular detail at close range and broader undulating patterning at middle/far range. The captures are qualitative: they do not document fixed, matched pose, light, exposure and camera conditions, nor do they prove the displayed APK's source revision. This update is intended to reduce phase under-filtering and excessive micro-normal response; it is not yet visually accepted.

The anisotropic GGX/Smith/Schlick BRDF, F0/roughness defaults, base colour, alpha preview proxies, straight-alpha blend, far/near ordering, back/front passes and depth policy are unchanged. No new texture, descriptor, image, render pass, C ABI field, simulation state or material measurement is introduced. C scene ABI remains v3, vertex stride 48 bytes, frame UBO 176 bytes, push constants 32 bytes and shader-interface manifest schema 7. The shared location-5 varying may still be interpolated by opaque draws; measure its Mali-G57 cost.

The current 71-line `tests/compile.log` reports source revision `327517eae1c146d5dde7918669283a77cdf46323` and SPIR-V schema-7 build/package checks; the 211-line `tests/debug.log` header reports older revision `fad39d3155ad9c80532730195438d096969b00de`. These logs are not source-provenance matched. The latter ends after `call_returned=vulkan_destroy`; per the user's documented Back-plus-task-switcher exit, missing `SESSION_END` is not itself a crash diagnosis. Neither log verifies this filtering update. The pinned NDK build, SPIR-V validation/reflection, host tests, Debug/Release build, APK installation, target-GPU profiling and matched near/middle/far captures remain required. No physical optical calibration is claimed.


## Android Vulkan checkpoint: curvature-aware periodic phase footprint (2026-12-26)

The latest implementation replaces the unconditional L1 sum of screen-x and screen-y phase derivatives with a componentwise-bounded local estimate. It evaluates the analytic UV-chain-rule phase gradient, adds a half-pixel curvature allowance for the cross-axis cosine modulation, and takes the smaller of that local estimate and the global base-plus-modulation amplitude bound for each screen component. The Euclidean norm of the two components is used by the existing isotropic Gaussian prefilter (`sigma=0.5` pixels). The same resulting attenuation continues to drive the analytic filtered-height gradient; no derivative is taken of the footprint.

The local curvature allowance assumes a locally affine UV chart over the fragment derivative quad. It does not bound perspective-induced variation of UV derivatives and is not exact pixel integration. It is intended to avoid the previous L1 overestimate while retaining protection against a local derivative cancellation; its visual effect remains unverified until a matched device comparison.

The latest stored images are `tests/test_hosiery_debug2_close.jpg`, `tests/test_hosuery_debug2_middle.jpg` (the repository filename contains this spelling), and `tests/test_hosiery_debug2_far.jpg`. Qualitatively, the close crop retains fine periodic detail; the middle view shows concentrated curved/wavy bands, and the far view shows conspicuous broad vertical banding across the legs. This is not enough to attribute the pattern to one shader term because camera, pose, stretch, lighting and exposure are not controlled. The device debug log was updated at approximately the same local time but reports build revision `fad39d3155ad9c80532730195438d096969b00de`, while the latest compile log reports source revision `301ca88a565b45601f5526a2bf7e1ddb8546219c`; the images have no embedded source revision. They therefore remain qualitative evidence, not a matched validation of the compiled shader.

The 71-line compile log reports NDK r30 `30.0.16248370`, API 31, arm64-v8a, SPIR-V 1.3/schema-7 verification, native link, APK ZIP alignment, v3 signing and payload/ELF checks for source revision `301ca88a565b45601f5526a2bf7e1ddb8546219c`. The 249-line device log records Xiaomi 22041219NY / Android 12 / Mali-G57 MC2 / Vulkan 1.1.177, HOSIERY drag and camera takeover, and lifecycle cleanup through the jobs-shutdown stage; it has no `SESSION_END`. Given the documented Back-plus-task-switcher force-swipe exit, that absence is not classified as a crash. The two logs do not establish the same build on the device.

The shader change does not alter phase frequencies, stretch weights, BRDF, F0/roughness, coverage/transmission preview proxies, geometry, shading-normal scale/limit, C scene ABI v3, 48-byte vertex, 176-byte frame UBO, 32-byte push constants, SPIR-V manifest schema 7, descriptor/pipeline layout, alpha/blend/depth state, leg ordering, passes, simulation, interaction or resource ownership. No new texture, render pass or physical parameter is introduced. The new shader source has not yet been built or run in this execution environment; no visual improvement or physical optical calibration is claimed.


## Android Vulkan checkpoint: two-sided filtered micro-normal orientation (2026-12-26)

Review of the current `debug3` images shows fine periodic detail in the close view, localized wavy patterning in the middle view, and substantial suppression of fine detail in the far view. Relative to the stored `debug2` far image, the `debug3` far image appears to have less conspicuous broad vertical banding. These screenshots are not matched for pose, stretch, camera, lighting or exposure, and do not prove that the curvature-footprint change alone caused the visual difference. The middle filename in the current branch is `tests/test_hosiery_debug3_middle.jpg` (not `test_hosuery_debug3_middle.jpg`).

The qualitative `ref/ashy_black_tights.jpg` photograph shows a fine, low-contrast hosiery surface texture. It is useful as an appearance reference only: the repository file does not provide traceable scale, calibrated illumination, camera response or sample-stretch metadata, so no yarn density, micro-height, roughness, reflectance or transmission value is inferred from it.

A source-level review found a two-sided micro-normal sign error. The shader previously negated the geometric normal before constructing the cotangent slope, but the `sign(area)`-corrected slope is invariant when the geometric normal changes sign. That yielded `normalize(-normal - micro_slope)` on back faces instead of the face-forward counterpart `-normalize(normal - micro_slope)`. The shader now computes the perturbed normal using the original interpolated geometric normal, then negates the complete perturbed result for `!gl_FrontFacing`, before the HOSIERY dielectric BRDF is evaluated.

This is a shading-only correction. Phase functions and footprint bounds, Gaussian filtering, micro-height/slope controls, BRDF inputs, preview alpha proxies, vertex/frame ABI, shader-interface manifest schema 7, draw order, transparent blending, depth policy, culling, simulation, picking, touch ownership and NativeActivity lifecycle are unchanged. No physical material calibration is claimed.

The source and checker changes are not validated by the existing `tests/compile.log` or `tests/debug.log`: the compile log reports build revision `f7c570b41098de0e69cb74275b1fe35ae7b2950b`, while the debug log reports device revision `fad39d3155ad9c80532730195438d096969b00de`; neither log builds this two-sided correction. The debug log's missing final session marker is consistent with the user's documented Back/Enter plus task-switcher force-swipe exit and is not classified as a crash. Rebuild the exact implementation commit, validate SPIR-V and run the host/environment checks, then capture matched back/front and near/middle/far views on the target device.

## Android Vulkan checkpoint: HOSIERY debug5 texture review (2026-12-26)

### Captures and visual observations

Reviewed the latest device captures:

- `tests/test_hosiery_debug5_close.jpg` (blob `f2740e998038612cf2a611c3c2c3d94099611172`): the close crop resolves a dense, continuous knit-scale micro-pattern. Repeated units are clear and fine, but they read as knit relief rather than individually modelled filaments.
- `tests/test_hosiery_debug5_middle.jpg` (blob `1497fa3aa3d8f06f1498a617c82e9d18223e98d3`): the texture remains visible on the illuminated surface without reading as a coarse isolated grid; contrast naturally falls across curved and shaded regions.
- `tests/test_hosiery_debug5_far.jpg` (blob `98ae6539ca7f069d7f7c7df00492764bcf4cf996`): the finest pattern is mostly suppressed at distance while broader surface shading remains. The broad bright regions are assessed separately from the knit detail.

Compared qualitatively with `ref/ashy_black_tights.jpg` (blob `a67af612f561345dd45d1bf97254f09739378e63`), whose visible surface grain is fine and low contrast. The captures do not share calibrated scale, camera, pose, light size/direction, exposure, color response or stretch state. The debug5 captures face the light source as the user specified; bright glints are therefore not, by themselves, classified as texture defects.

### Decision and limits

The existing knit-scale texture is sufficiently fine at close and middle framing to suggest a soft hosiery surface. Far-view attenuation is also reasonable. These uncontrolled captures do not justify increasing the UV frequencies, adding a second procedural fiber layer, changing roughness/F0, or changing the micro-normal amplitude. Keep the current provisional controls unchanged.

This is a visual judgement of the existing knit-scale signal, not evidence of individually resolved fibers, measured yarn geometry, BRDF/BTDF calibration or physical validation. The current shader does not explicitly model individual filaments or their multiple scattering. Any future fiber-scale layer must be a separately justified, footprint-filtered model and evaluated with matched device captures rather than added as an uncalibrated high-frequency pattern.


## Android Vulkan checkpoint: HOSIERY debug6 texture review (2026-12-26)

The latest debug6 captures were reviewed against the repository's qualitative ref/ashy_black_tights.jpg appearance reference:

- tests/test_hosiery_debug6_close.jpg (blob 72b138cb409bca5b685ebbaa402a0e243c09dc31) resolves a dense, fine, continuous periodic knit relief. The reflected bands make the wale/course pattern more visible in places; they are not treated as a roughness defect merely because they are bright. The signal is still knit-scale relief, not individually modelled filaments.
- tests/test_hosiery_debug6_middle.jpg (blob 2b869fc3eb87d0de6055898751d771a742c9c93e) remains mostly smooth, with the repeated detail concentrated in locally illuminated/reflected regions rather than reading as a coarse isolated grid.
- tests/test_hosiery_debug6_far.jpg (blob 8e80787a94c190b65240891ff53bb97b97bf7dfa) suppresses the finest repeated detail with distance while retaining larger-scale surface shading.

The reference photograph has fine, low-contrast surface grain. It is only a qualitative comparison: the photo and device captures do not share calibrated scale, pose, stretch, camera, light size/direction, exposure or color response. No yarn/fiber diameter, roughness, F0, micro-height or transmission parameter is inferred from it.

**Decision:** at the supplied close/middle/far framings, the existing knit-scale signal is sufficiently fine to suggest a soft, fine hosiery surface. This does not establish an individual-fiber model or calibrated optical response. Retain SILK_HOSIERY_MICRO_HEIGHT_SCALE=0.00035, SILK_HOSIERY_MICRO_SLOPE_LIMIT=0.20, current UV phases, Gaussian footprint filter and anisotropic BRDF. The images do not justify raising UV frequency, adding an uncalibrated procedural fiber layer, or changing roughness/F0/micro-normal amplitude. A future fiber-scale layer must be separately modelled, footprint-filtered and tested with matched pose/stretch/camera/light/exposure captures.

The associated tests/compile.log is 72 lines (blob 0c29a8cdd5d3e5d2acaf149c4681e819591436f4) and records NDK r30 30.0.16248370, API 31, arm64-v8a, Vulkan 1.1/SPIR-V 1.3 validation, native link, APK alignment, v3 signing and payload/ELF checks. tests/debug.log is 169 lines (blob f727f1501f8545b79f2690c09089b385c9004ba7) and records Xiaomi 22041219NY / Android 12 / Mali-G57 MC2 / Vulkan 1.1.177, renderer initialization, HOSIERY/SKIRT drag, camera takeover and lifecycle cleanup. Per the user's explicit clarification, the two logs are treated as evidence for the same APK despite differing embedded revision strings. The device log ends after vulkan_destroy returned and has no SESSION_END; this is not classified as a crash given the described exit procedure.

No shader/source change was warranted by these unmatched visual captures. The comparison from df1284a62839a8867c8ca17cfeec31e7585d1d44 to HEAD 53518528574aa2507db67a0d9c1eb57d5bdf76ee contains only the updated logs and replacement debug6 captures, with no implementation-source delta. No new build, host tests, SPIR-V validation, APK installation or target-device run was performed in this review. These images provide a qualitative visual checkpoint only, not physical hosiery optical calibration.
