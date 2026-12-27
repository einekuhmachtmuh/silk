# 褲襪丹尼數、紡織測量與即時渲染模型研究報告

> **本 branch 適用設定：固定 120D。** 原始文件的 50D temporary runtime override 僅屬於 `native-d3d11-foundation` 在 2026-12-14 的比較測試，不適用於 `native-d3d11-dev`；本 branch 依專案要求固定採用黑色 120D、elastic 65。120D 作為產品／紗線標稱值保留；若進入 SI 物理模型，應轉成線質量密度 λ=1.333333×10⁻⁵ kg/m，不能將數字 120 直接當成直徑、孔隙率或 shader alpha。

- 日期：2026-12-18
- 原始研究分支：`native-d3d11-foundation`
- 原始分析基準：`b12ee7e63a6dff1fb8c3b9e05eb720fb6f00eaf1`
- 本 branch：`native-d3d11-dev`；專案固定設定為黑色 120D、elastic 65、default skirt。
- 範圍：丹尼數的定義與測量、褲襪結構研究、紡織品外觀模型、原始 `silk.html` 與 foundation branch 當時 native 實作的差異。
- 本文件是研究與實作規劃，不包含程式碼修改或材質參數定案。它的 §6.2–6.3 是 foundation branch 的歷史 native shader／source audit；`native-d3d11-dev` 目前沒有該 branch 的 C/HLSL source，不能把那些 audit findings 當成此 branch 的現況。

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
- 兩者都應作為離線對照與數學實作參考，不應成為本專案的執行期依賴。原生專案仍以 MinGW UCRT 純 C、D3D11/HLSL 為目標。

## 6. 對 silk.html 與 native 分支的核對

> **分支範圍提醒**：本節 §6.1 的 HTML shader 記錄可供本 branch 重建原始材質；§6.2–6.3 所述的 native shader、`docs/PORTING.md` 與 foundation C/HLSL 路徑，僅是 `native-d3d11-foundation` 在撰寫當時的歷史審計。這些程式檔未隨本文件複製到 `native-d3d11-dev`，因此不能據此宣稱本 branch 已存在相同 shader、bug 或 GPU solver。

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
5. **GPU/CPU 分工已有良好基礎。** 幾何屬性由 CPU 建立並上傳，粒子／布料更新由 D3D11 compute shader 執行，絲襪 vertex shader 讀取 GPU 粒子與 stitch 資料。新材質模型應盡可能留在 pixel shader，必要的預計算資料以小型 LUT／紋理上傳，不應為了纖維細節把大量幾何交回 CPU。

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

截至目前 `native-d3d11-dev` 只有 static opaque diagnostic renderer：11 組 mesh 的 debug vertex 只包含 position/normal，`solid.hlsl` 也沒有 UV、rest-wale、stretch、hosiery texture、coverage 或 anisotropic reflection 輸入；renderer 使用 opaque/no-blend 與 depth-write enabled。故不能在這個 pass 中把泛用 highlight 調整宣稱為褲襪反射，也不應把 foundation 的 `stocking.hlsl` 大段移植過來。正式 hosiery pass 至少要先建立相符的 UV／wale／stretch／rise attributes、材質 constant/resource ABI、透明 blend/depth state、far/near leg ordering、每腿 back/front passes，並保留 intact-yarn skin shadow 的資料相依。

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

### Phase 0：建立可重複的視覺推估／渲染基準（先推估，不以量測作開始 gate）

先固定相機、曝光、色彩空間、光源方向及光源尺寸。建立同一 body pose、同一放大倍率、同一背景的近／中／遠距離 runtime 畫面；另保存正面、側面、背面、3/4 view 及 drag/release checkpoints。第一輪優先使用現有 body geometry、Tomovska 等褲襪研究的微結構先驗，以及 docs/TIGHTS_SHADER_TO_REAL.md §10 的 VISUAL_PRIOR parameter ranges 推估 fit、coverage、shear、recovery 與 reflection。取得實物、tech pack 或實驗室量測不是開始工作的必要條件；若目前沒有可用的新 runtime screenshot，明確記錄視覺校準尚未執行，不得宣稱已完成擬合。

所有材質比較使用同一組場景條件。現階段的純白 clear color 僅供 opaque diagnostic geometry 檢查 silhouette；它不是透明絲襪的校準背景，亦不能代替固定的皮膚／背景透射場景。透明材質 A/B 必須另外記錄背景顏色、底層物件、曝光與 alpha blend convention。實物測量可在之後取得時用來縮窄／替換先驗；不是 P0/P1 前置 blocker。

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

在未取得供應商 COA、紗線拆解／截面影像及受控 tensile／knit measurements 前，以上項目仍標示為 unknown／uncalibrated；不過第一輪可依 docs/TIGHTS_SHADER_TO_REAL.md §10 的研究先驗與畫面搜尋範圍先行猜測，不必等待量測。猜測值必須附 provenance、範圍及可信度，不得填成貌似精確的實測常數。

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

優先採用 pixel shader 解析模型及小型 1D／2D LUT。只有在固定條件 visual A/B 或可取得的樣本證據顯示必要時，才考慮更高成本的 parallax 或顯式曲線；不可把未能立即量測當成延後 prototype 的理由。測試項目：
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
16. Native HLSL: `shaders/stocking.hlsl`.  
    https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/stocking.hlsl
17. Porting status: `docs/PORTING.md`.  
    https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/PORTING.md

### 補充之褲襪反射與透射研究

18. Morooka, H., Wakashima, K., Matsumoto, Y., & Morooka, H. (1999). *Reflective Properties of Pantyhose Cloth as Analyzed by an Image Analysis System*（以影像分析系統分析褲襪布料的反射性質）. Textile Research Journal, 69(1), 68–74. DOI: 10.1177/004051759906900111.（直接褲襪反射實驗；已核讀七頁全文。）  
   https://doi.org/10.1177/004051759906900111  
   https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/ref/morooka1999.pdf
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


## 前一版 native shader checkpoint（2026-12-22；已由下方 microstructure follow-up supersede）

本 branch 的 shaders/hosiery.hlsl 已從三條手工 Gaussian strip highlight 改為 provisional anisotropic GGX dielectric microfacet highlight。反射項使用 tangent-space wale/course axes、GGX normal-distribution term、Smith masking-shadowing 的 separable lambda form，以及 Schlick Fresnel；目前兩組 directional highlight 仍是 scene lighting approximation，並非積分過的 area-light transport。

目前 shader 初始值為 F0=(0.04,0.04,0.04)、wale/course roughness=(0.34,0.48)。這些數字沒有來自本專案 hosiery 樣本的 IOR、反射率、roughness 或 BRDF measurement，必須標記為 uncalibrated。此改動只提升 reflection lobe 的模型結構，不代表已完成 yarn/fiber multi-scattering、knit pore transmission、spectral absorption、measured Fresnel 或整體 optical calibration。既有 baseDensity=0.966、view-angle coverage 與 knit-related density terms 仍屬 legacy empirical appearance heuristic；120D 本身不支持把它們解讀為實測 opacity。

前一 checkpoint 曾將 silkKnitDetail 的 footprint resolve 套用於 knit、filament、slub、wale 四個輸出 lane。這只解決訊號 minification 時的 aliasing；近距放大時圖樣仍會完整顯現。該整條週期圖樣路徑已由 2026-12-22 follow-up 從 native black 120D shader 移除。歷史 HLSL derivative stage 限制仍見 Microsoft 文件：
https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/dx-graphics-hlsl-fwidth

各向異性 microfacet masking-shadowing 的理論背景可參考 Eric Heitz，〈Understanding the Masking-Shadowing Function in Microfacet-Based BRDFs〉，Journal of Computer Graphics Techniques 3(2), 2014, pp. 48–107：
https://jcgt.org/published/0003/02/03/

下一個 optical acceptance gate 仍是固定光源、曝光、背景、相機與樣本 stretch／orientation，取得可追溯實物 hosiery sample，量測 directional reflectance／transmission，再 fit F0、roughness axes、coverage 與 pore terms。此候選尚未通過 HLSL SM5 compile、D3D11.1 runtime、GPU pixel comparison、sampling/aliasing review 或 material calibration。


## 歷史 native hosiery shader follow-up（2026-12-22；移除 microstructure 的方案已由下方 follow-up supersede）

### 證據與根因

本輪檢視 branch 中的實機圖：

- tests/test_tightsReflex_release1.png（blob 0c52b389b97fb023e9a288fb91c1e781e8f32c80）：近距 hosiery surface 出現高頻、週期性且方向一致的亮暗變化。
- tests/test_tightsReflex_release2.png（blob 5ed230dd20b0e42805b909e34821281554197ced）：使用者指出兩側 tights 有矩形露膚／細縫，畫面主要看得到右側，左側受視角遮擋。

第一張與 shader source 可直接對應：舊 native PS 在 silkKnitDetail 中使用 U×242、V×660 的週期 knit／filament，另有 slub noise 與 U×157 wale band；顏色再加上這些 lane，並另以 U×189、V×82 的 rib 再次調制。pixel-footprint resolve 只會在高頻訊號超出 pixel footprint 時衰減；近距放大時 resolved 接近 1，週期訊號自然重新變得明顯。這些頻率與幅度來自 legacy appearance heuristic，並非由本專案黑色 120D hosiery 樣本量測。

第二張最符合的 source path 是 stretch-to-coverage：silk_stocking_update_*_strain 只在 active patch 節點寫入 mesh->stretch；renderer 將此局部值傳至 hosiery PS。舊 PS 以 R(e)=1/(1+2.65e) 計算 stretch retention，再以 1-(1-rho_0)^R(e) 降低 coverage，另加 stretched-knit term。對 facing=1、baseDensity=0.966，忽略 K term 時：

| solver stretch e | legacy retention R(e) | legacy sheet coverage |
|---:|---:|---:|
| 0 | 1.000 | 0.966 |
| 0.25 | 0.602 | 0.869 |
| 0.5 | 0.430 | 0.766 |
| 1.0 | 0.274 | 0.604 |

這是 shader formula 的數學結果，不是對 screenshot alpha 的量測。active patch 的局部 stretch 分布會因此直接成為局部透明度分布；其形狀可能被看成矩形露膚／縫隙。這比修改 leg chart topology 更符合 patch-shaped 症狀，但它有明確的時間條件：main loop 在 stocking patch 尚存時（包括 pointer-up 後 release-settling）仍會更新 strain／stretch；patch 完全 park 並清除後，stretch 歸零。單純 body reflex、若沒有 active/releasing stocking patch，並不會自行產生此 stretch。檔名中的 release 可能指 Release build，不能據此判定截圖發生於 release-settling。故此為 source-supported conditional hypothesis，仍需新實機圖驗證；若修正後仍有同位置幾何露膚，下一階段應以 wireframe、skin-only／hosiery-only、depth／coverage diagnostic 分離 mesh coverage 與 depth occlusion，不應再盲目調 alpha。

另外檢查了 leg skin／stocking 的上段分區、saddle chart cut、rise bridge reserved vertices、body-pose 同步位移及 renderer 的 front/back transparent passes。rise bridge 使用刻意保留的 medial chart region，原 C topology 與 HTML baseline 的映射一致；本輪沒有足夠證據把兩側 patch 狀露膚歸因於 topology，也不以改 mesh offset 掩蓋材質 alpha 問題。因此未更動 geometry、body pose、renderer pass、fixed-step 或裙料拖拉路徑。

### Native 修正

shaders/hosiery.hlsl 現在：

1. 移除 silkKnitDetail、silkBand、silkHash、silkNoise、filament／slub／wale periodic lanes 及獨立 189×82 rib；它們不再調制 black 120D 的 color 或 coverage。
2. 移除 R(e)、thin-sheet stretch retention 與 stretched-knit alpha contribution。alpha 只保留既有 view-angle empirical baseline baseDensity=0.966；因此相同 view direction 下，active patch 不會只因 solver stretch 而變透明。
3. 移除 stretch 驅動的週期顏色 tint。stretch 仍保留在 wale-frame blend，使拉伸 geometry 的 tangent 變化仍可反映在 anisotropic GGX direction；沒有新增未量測的 roughness／IOR／透射參數。
4. 保留目前 provisional anisotropic GGX、兩組 directional-light approximation、hem light、seat contact、constant-buffer layout、VS／PS entrypoints、vertex input layout、雙面 draw state 與 C-side stretch stream。沒有改動裙子 drag、stocking solver、mesh topology 或 pointer/camera 行為。

這是針對 120D 顯示的暫時 conservative fallback，不表示真實 120D 布料不會隨伸長而改變透射率，也不表示布面沒有 knit microstructure。日後只有在取得目標產品的 covering construction、course／wale density、fabric extension 及同條件透射／反射量測後，才恢復可量測的 yarn／pore appearance。

### 驗證狀態與後續門檻

- 已從 branch read-back 確認 HLSL source 中不再含 silkBand、silkHash、silkNoise、silkKnitDetail、stretch-retention、thin-sheet 或 stretched-knit output path；ddx／ddy 仍各用於 UV tangent frame，GGX 呼叫與既有 CB／entrypoint 保留。
- 以數值計算重現舊 stretch-retention coverage 隨 e 下降的幅度，並以 source inspection 確認 stretch 僅由 active patch strain 更新。這是 source／formula check，不等同 shader compile 或 pixel test。
- **本環境沒有 Windows／UCRT64 toolchain、D3DCompiler、D3D11.1 runtime 或使用者 GPU，未執行 Debug／Release build、SM5 compile、CSO generation、regression、GPU pixel compare 或 real-hardware screenshot。** tests/compile.log／tests/debug.log 未修改，舊 PASS 不涵蓋此 HLSL commit。
- 使用者需以新 source 重新建立 Release，重拍相同 zoom／view／lighting／pose；特別比較兩側原矩形縫隙是否消失及 GGX sheen 是否仍自然。若皮膚仍以相同矩形位置透出，請保留同角度圖，改用 geometry/depth diagnostic 定位，不再先改 coverage。



## Native hosiery microstructure follow-up（2026-12-22：保留紗線紋理並降低近距色彩起伏）

### Screenshot/source diagnosis

- release1 的近距畫面可見密集且方向一致的針織細節。這類結構本身不應全部移除；問題在於舊 shader 把多個週期訊號以較高振幅直接疊加到 diffuse color，並另加 rib lane，形成可辨識的規律明暗。舊 footprint attenuation 主要在 minification 時降低頻率能量；近距細節可解析時，訊號自然保留，因此不能期待它消除週期色帶。
- 上一輪移除 knit／filament／slub／wale／rib 的作法雖降低了週期對比，卻同時移除了 yarn／loop 的視覺資訊，造成擬真度下降。這是過度修正，不應保留為最終材質策略。
- 新 native path 恢復低振幅 knit／filament／wale diffuse modulation；不恢復 slub noise、額外 rib lane 或任何 stretch-to-alpha。microstructure 只改變 diffuse dye 的小幅局部值，不改 coverage、solver state、normal 或 GGX distribution。GGX 仍負責寬頻方向性 sheen。

### 其他可能原因與診斷分離

- **週期訊號疊加／beat pattern：** knit、filament、wale 與舊 rib lane 的頻率不同，投影到曲面後會產生局部 beat／moire；UV scale 隨曲率、三角形密度與 chart mapping 改變，固定 UV frequency 不等於固定 world-space yarn density。高振幅使這些差異直接表現在 diffuse color。
- **UV／chart seam：** ordinary UV 與 rise chart 的尺度、方向不一定連續。現有 shader 對 microstructure 使用兩套 chart blending，但 anisotropic tangent frame 仍由 ordinary UV derivatives 建立；rise transition 附近若出現方向／尺度不連續，可能影響 specular lobe。需以 tangent／wale debug output 檢查，不能只調 diffuse amplitude。
- **Normal／GGX：** black dye 下 diffuse 本來很暗，provisional GGX F0=0.04、roughnessW/T=0.34/0.48 的 directional lobe 可能讓細小 normal 或 tangent variation 變成明顯亮暗差；這與 yarn color microstructure 是不同訊號。
- **Coverage／stretch：** 前一版 shader 曾把 solver stretch 經 retention function 轉成 alpha，可能讓 active／release-settling patch 的局部 mesh 顯示成矩形半透明區。上一輪同時移除了這條 stretch-to-alpha 路徑及所有 microstructure，因此 release2 若看似改善，不能歸因於紋理移除；現行 shader 保留 view-angle baseline、alpha 不讀 stretch，故該改善若來自 coverage 修正應可保留。
- **Contact／transparency／shadow：** seatContact、hemLight、per-leg front/back passes、skin occlusion 與 yarn-shadow texture 亦會產生局部 tone variation。若局部變化與 body contact 或腿部遮擋重合，不能當作 hosiery diffuse texture 的問題。

下一輪固定 camera／pose／exposure／lighting，依序比較 microstructure-only diffuse、GGX-only、normal／wale tangent、alpha-only、skin/contact／yarn-shadow disabled，並拍 close-up／mid-distance。若只有 microstructure-only 出現週期色帶，調頻率／amplitude／footprint；若 GGX-only 出現，檢查 tangent／normal 與 roughness；若 alpha-only 出現矩形區，檢查 coverage；若只在 shadow/contact pass 出現，沿 occlusion／depth 路徑追查。這些是待執行的診斷，不代表本輪已完成該組 GPU A/B。

### Source change

- `shaders/hosiery.hlsl` 新增 pixel-shader-only `silkBand` 與 `silkKnitMicrostructure`；頻率暫沿用 HTML-derived U×242／V×660 knit basis 與 U×157 wale basis，以便保留可辨識的 stitch-scale texture，但 diffuse modulation 限制為 1.0%、0.6%、0.4% 三個小振幅項。
- `fwidth` 只在 pixel shader 估計 footprint，未移入 VS／CS；unresolved frequencies 會衰減。Rise chart 仍混合到共同 chart UV；兩套 chart UV 先 lerp 成單一 microUv，再計算一次 fwidth-based microstructure；避免 derivative 位於 non-uniform branch，也避免 phase-offset pattern 混合。
- Microstructure 不影響 alpha；alpha 仍只由 view-angle empirical baseline 決定。solver stretch 仍只影響 rest-wale／UV tangent frame blend。Specular GGX、F0／roughness placeholders、CB、VS／PS ABI、texture slots、renderer blend/depth/cull state 均未改。
- 新振幅是降低週期顏色不均的視覺候選，不是由黑色 120D 樣本量測得出；不得宣稱已校準或已解決所有 moiré。需要以相同 camera／lighting／background 比較 close-up、mid-distance、minified views，確認紋理可辨識但不形成高對比色帶。

### Validation boundary

- 已完成 source-level review，確認 microstructure 僅由 PS 呼叫，所有 `fwidth` 都留在 pixel stage；未改變 alpha expression、stretch-to-coverage、constant-buffer／vertex ABI 或 renderer state。
- 本環境沒有 Windows／UCRT64、D3DCompiler、D3D11.1 runtime 或 GPU；本次沒有執行 SM5 compile、CSO generation、Debug／Release build、GPU pixel comparison 或新的實機 capture。新 source 尚未驗收。

## Native hosiery microstructure correction（2026-12-22）

### Root cause from source and reference image

- `tests/test_tightsReflex_release1.png` 是本輪可讀取的既有 close-up reference；畫面顯示細密 loop texture 同時帶有較大尺度的規律 tone variation。它能支持「周期紋理／色調變化仍可見」的定性判斷，但不能單靠一張 screenshot 區分 diffuse microstructure、GGX、geometry normal、alpha blending 或 contact／shadow 的各自貢獻。
- 對照 `silk.html` 的原始 `knitDetail`（[source lines 38985–38995](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L38985-L38995)）與 native `shaders/hosiery.hlsl`，確認兩個直接的 shader-level 問題：第一，HTML 的 `resolved` 只乘 filament lane；native 舊版卻把同一雙軸 gate 乘到 knit／filament／wale 全部 channels。Microsoft Learn 的 `fwidth(x)=abs(ddx(x))+abs(ddy(x))` 定義與 pixel-shader 限制見 https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/dx-graphics-hlsl-fwidth；因此其中任一軸欠取樣時，舊版 gate 會使其他仍可能可解析的 pattern 也一起衰減。第二，native 舊版在 knit／filament 之外再加 U×157 的獨立 wale harmonic；它與 U×242／V×660 loop basis 不共享相位，投影到曲面後可能形成拍頻／moire。
- 這些是從 shader 程式可確認的設計缺陷與合理 artifact 機制；未執行 GPU A/B，故不能宣稱已證實 screenshot 中每一條 tone band 都由它們造成。剩餘 tone variation 仍可能來自 GGX、normal／tangent frame、曲率造成的 UV metric 變化、hemLight／seatContact、透明 pass 或 shadow。

### Real-world relationship and model boundary

- Hideo Morooka、Yoichi Matsumoto、Harumi Morooka（1998），*A Geometric Analysis of the Stitch Form of a Circular Plain Knit Fabric Inserted Over a Cylinder*（中文暫譯：圓筒上圓形平針織物線圈形態的幾何分析），*Textile Research Journal* 68(12)，DOI https://doi.org/10.1177/004051759806801208。期刊採 double-anonymous peer review，研究指出絲襪腿部的圓筒 plain-knit stitch geometry 取決於 cylinder radius、yarn diameter、courses、wales、covered height 與 course yarn length；因此固定 UV frequency 不等於全腿固定的實際 loop 尺寸。此研究只支持幾何依賴，不提供本專案 120D 商品的參數。期刊審查政策：https://journals.sagepub.com/author-instructions/TRJ。
- 120D 是 yarn linear density，不能單獨決定 yarn diameter、filament count、covering level、loop geometry、course／wale density 或 optical opacity。本輪不假造這些數據，也不把 legacy 0.966 alpha base 改稱 porosity／transmission。
- Native `silkBand(phase)` 的 phase derivative filtering 是 screen-space anti-aliasing heuristic，不是 physical yarn model；GGX F0／roughness 與微結構振幅仍未經實物校準。

### Source correction

- `silkKnitMicrostructure` 現回傳兩個 channels：相干的 knit／loop harmonics 與 filament lane。每個 knit harmonic 透過自己的 `silkBand(phase)` 計算 phase-specific `fwidth`；雙軸 `filament_resolved` 只用於 filament，避免任一軸的 footprint gate 抹除所有細節。
- 移除 U×157 獨立 wale color harmonic。保留 rest-wale 作 GGX orientation input；幾何 tangent／rest wale ABI 不變。
- Filament profile 回到 HTML 的 0.090 normalized-UV width，不再用 view-dependent `fwidth(needle)` 擴張輪廓。
- Microcontrast 使用暫定 5.5% knit、3.5% filament modulation，僅作用於 black dye diffuse base；不再調制 GGX、grazing 或 edge-light contribution。這是低振幅視覺候選，不是已測得的 BRDF 係數。
- Coverage alpha、0.966 legacy base、VS／PS entrypoints、constant buffer、vertex layout、texture slots、blend／depth／cull state、shadow／contact、solver stretch 與 geometry 全部不變。

### Validation boundary

- 已完成原始 HTML → geometry UV/rest-wale → HLSL microstructure／GGX → renderer alpha／draw order 的 source review，並在 branch 讀回確認 shader 與文件更新。
- 本環境沒有 Windows/UCRT64 compiler、D3DCompiler、D3D11.1 runtime 或 GPU；沒有執行 SM5 compile、Debug／Release build、CPU regression、runtime replay 或 GPU pixel A/B。本輪沒有新實機圖，舊 `tests/compile.log`／`tests/debug.log` 亦早於 source commit，不可當作本輪 PASS。
- 由於尚無新 GPU comparison，這次僅可稱為 source-level root-cause correction 與 shader restructuring；不能聲稱規律色差已完全消失或實物擬真已驗收。下一個驗收需以同 camera／pose／exposure／lighting 比較 close-up、mid-distance 與 minified views，確認 loop detail、GGX sheen 與 tone uniformity。
