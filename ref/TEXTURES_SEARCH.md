# Hosiery / Nylon Textile Texture Search

日期：2026-12-26  
目標 branch：`native-armv8-dev`  
用途：集中記錄可追溯的 hosiery 圖片、顯微影像、SEM、產品外觀參考、通用 nylon PBR maps 及相關學術資料。**本文件是研究索引，不代表已取得原始檔、完成 pixel-level QC、獲准用於任何特定商業產品，或已整合至 runtime。**

## 0. 使用與證據規則

- 以「是否真實 hosiery」「是否可辨識 knit/loop/yarn」「是否有尺度／拍攝條件」「是否有清楚授權」「是否可重複平鋪」分開評估。高解析度不等於適合做 texture。
- Wikimedia Commons 檔案頁的授權只適用該頁所列的特定檔案；衍生、裁切、重製或散布時仍須逐檔履行 attribution／ShareAlike／NonCommercial 條件。不要只引用分類頁授權。
- 商品頁與 Getty 等商業影像可用作外觀觀察或尋找實物產品，不代表獲得下載、重製、訓練或散布圖片的權利。
- 偏光顯微圖（crossed polarizers + retarder）的干涉顏色不等於自然光下黑色絲襪的 albedo、reflectance、roughness 或 transmission；SEM 灰階也不等於光學反射貼圖。
- 沒有 scale bar、顯微倍率校正或樣本尺寸時，不可由像素推算實際 yarn／fiber diameter。沒有控制伸長、入射／觀察角、光源光譜、曝光及相機響應時，不可由照片推導定量 BRDF／BTDF。
- 所有原始參考圖均應留在研究資料層；除非另有明確決策，不得直接放入 APK runtime assets。

## 1. 優先：真實 hosiery 顯微影像

### 1.1 Alexander Klepnev — nylon stockings microscopy series

作者、日期、原圖尺寸及授權以各檔 Commons 頁面為準。下列檔案頁均標示 CC BY 4.0；原始 TIFF 有些非常大，先取得較小 JPEG／預覽作辨識，不代表已完成原始 TIFF QC。

| 檔案／樣本 | 尺寸／大小 | 已知條件與用途 | 來源 |
|---|---:|---|---|
| `Черные чулки.jpg` — 40D 黑色尼龍絲襪 | 7,035 × 4,690；5.79 MB | 2021-04-15；顯微鏡下 40D nylon stockings；黑白／低彩度顯微對比，優先作 loop 與 yarn bundle 結構參考。另有 7,035 × 4,690、約 188.82 MB 的原始 TIFF 版本。 | [JPEG 檔案頁](https://commons.wikimedia.org/wiki/File:%D0%A7%D0%B5%D1%80%D0%BD%D1%8B%D0%B5_%D1%87%D1%83%D0%BB%D0%BA%D0%B8.jpg) · [TIFF 檔案頁](https://commons.wikimedia.org/wiki/File:%D0%A7%D0%B5%D1%80%D0%BD%D1%8B%D0%B5_%D1%87%D1%83%D0%BB%D0%BA%D0%B8.tif) |
| `Плетение нейлоновых чулок.jpg` | 10,498 × 6,999；20.67 MB | 2021-04-13；偏光顯微圖。頁面英文 caption 原文：**“Weave nylon stockings. Polarization, crossed polarizers + retarder”**；譯：「尼龍長襪針織結構；使用交叉偏光片與補償片觀察。」 | [檔案頁](https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA.jpg) |
| `Плетение нейлоновых чулок плотностью 12 ден.tif` — 12D | 5,429 × 3,620；149.97 MB | 偏光顯微圖；可作較細規格的 loop／束狀結構比較，不代表本專案目標布料。 | [檔案頁](https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA_%D0%BF%D0%BB%D0%BE%D1%82%D0%BD%D0%BE%D1%81%D1%82%D1%8C%D1%8E_12_%D0%B4%D0%B5%D0%BD.tif) |
| `Плетение нейлоновых чулок плотностью 20 ден.tif` — 20D | 6,448 × 4,298；158.61 MB | 偏光顯微圖；可作密度與 loop 外觀比較。 | [檔案頁](https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA_%D0%BF%D0%BB%D0%BE%D1%82%D0%BD%D0%BE%D1%81%D1%82%D1%8C%D1%8E_20_%D0%B4%D0%B5%D0%BD.tif) |
| `Чулки 30 ден.tif` — 30D | 5,007 × 3,338；127.54 MB | 偏光顯微圖；可作中間細度的結構比較。 | [檔案頁](https://commons.wikimedia.org/wiki/File:%D0%A7%D1%83%D0%BB%D0%BA%D0%B8_30_%D0%B4%D0%B5%D0%BD.tif) |
| `Плетение нейлоновых чулок плотностью 40 ден.tif` — 40D | 7,060 × 4,707；190.18 MB | 偏光顯微圖；頁面註明 crossed polarizers + retarder。 | [檔案頁](https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA_%D0%BF%D0%BB%D0%BE%D1%82%D0%BD%D0%BE%D1%81%D1%82%D1%8C%D1%8E_40_%D0%B4%D0%B5%D0%BD.tif) |
| `Плетение нейлоновых чулок плотностью 40 ден 1.tif` — 40D | 5,419 × 3,613；112.06 MB | 顯微圖；頁面 caption 未明示偏光條件，不能假定與上述偏光系列相同。 | [檔案頁](https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA_%D0%BF%D0%BB%D0%BE%D1%82%D0%BD%D0%BE%D1%81%D1%82%D1%8C%D1%8E_40_%D0%B4%D0%B5%D0%BD_1.tif) |
| `Плетение нейлоновых чулок плотностью 40 ден 2.tif` — 40D | 5,419 × 3,613；112.06 MB | 另一張 40D 顯微圖；頁面 caption 未明示偏光條件。 | [檔案頁](https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA_%D0%BF%D0%BB%D0%BE%D1%82%D0%BD%D0%BE%D1%81%D1%82%D1%8C%D1%8E_40_%D0%B4%D0%B5%D0%BD_2.tif) |

**整組判讀限制：**denier 不同的照片不是已知其他條件均相同的受控實驗；紗線 construction、filament count、knit gauge、stretch、染色、倍率、照明和偏光設定仍可能不同。不可單獨把影像差異歸因於 denier。偏光圖的顏色／亮度不作 natural black hosiery color、BRDF 或 BTDF 校準值。

## 2. 其他真實 hosiery／nylon knit 顯微與近攝影像

| 素材 | 作者／日期 | 尺寸／授權 | 可用觀察項目與限制 | 來源 |
|---|---|---:|---|---|
| `Particolare di calza di nylon.jpg` | Vigorini；2017-11-14 | 4,288 × 3,216；4.58 MB；CC BY 4.0 | 尼龍長襪局部近攝，能看較大孔隙及紗線束。頁面 caption 提到 extension tube、reversed 50 mm lens、flash，但 EXIF 的 `Flash` 為 did not fire、`Light source` 為 unknown；光源資訊不一致，無實際尺度。 | [Commons 檔案頁](https://commons.wikimedia.org/wiki/File:Particolare_di_calza_di_nylon.jpg) |
| `Women nylon stockings 500x - SEM MUSE.tif` | Nicola Angeli／MUSE | 2,048 × 1,536；約 3 MB；CC BY-SA 3.0 | 500× scanning electron micrograph；圖中有 20 μm scale bar，可作 fiber／bundle 尺度參考。SEM 形貌與二次電子灰階不可直接當成可見光 albedo／normal map。 | [Commons 檔案頁](https://commons.wikimedia.org/wiki/File:Women_nylon_stockings_500x_-_SEM_MUSE.tif) |
| `Conductive Silver material.jpg` | DrHughManning；2018-12-06 | 4,942 × 3,249；9.2 MB；CC BY-SA 4.0 | Zeiss Supra SEM 下的銀鍍 nylon conductive knit；Medtex 180 Ag Nylon，單方向伸展。是 nylon knit 形貌旁證，不是 hosiery，也不是黑色聚醯胺光學樣本。 | [Commons 檔案頁](https://commons.wikimedia.org/wiki/File:Conductive_Silver_material.jpg) |
| `40 denier black tights.jpg` | Opaquetights99 | 3,648 × 5,472；CC BY-SA 4.0 | 黑色 40D 褲襪穿著狀態照片，可比較腿部覆蓋、光影和整體外觀；不是 microtexture。 | [Commons 檔案頁](https://commons.wikimedia.org/wiki/File:40_denier_black_tights.jpg) |
| `Nylonstockings.jpg` | Antique Rose；2006-06-25 | 1,232 × 1,632；1.05 MB；CC BY 2.5 或 GFDL 1.2+ | 一雙尼龍絲襪的產品／外觀參考，非顯微照片。 | [Commons 檔案頁](https://commons.wikimedia.org/wiki/File:Nylonstockings.jpg) |
| `Stockings knit of Du Pont Nylon original packaging DSCF2245.jpg` | 攝影：Mary Mark Ockerbloom；2017-05-13；Science History Institute | 3,240 × 4,192；5.97 MB；CC BY-SA 3.0 | 杜邦尼龍絲襪原包裝／展覽照片，適合作歷史產品及包裝參照，不是布面 microtexture。 | [Commons 檔案頁](https://commons.wikimedia.org/wiki/File:Stockings_knit_of_Du_Pont_Nylon_original_packaging_DSCF2245.jpg) |
| `NMA.0028271, Fashion Photo by Erik Liljeroth 1954.jpg` | 攝影師 Erik Liljeroth；1954；Nordiska museet | 2,932 × 3,650；744 KB；CC BY 4.0 | Malmö Strumpfabrik 品質檢查照片；人物將絲襪舉向光源檢視。可作 transmission／against-light 的歷史情境參考，不能量化透射率。 | [Commons 檔案頁](https://commons.wikimedia.org/wiki/File:NMA.0028271,_Fashion_Photo_by_Erik_Liljeroth_1954.jpg) |
| `Stockings knit of Du Pont Nylon original packaging DSCF2245.jpg` | 攝影：Mary Mark Ockerbloom；2017-05-13；Science History Institute | 3,240 × 4,192；5.97 MB；CC BY-SA 3.0 | 杜邦尼龍絲襪原包裝的館藏／展覽照片；適合作歷史產品包裝、成品形態與品牌材料語境參考，不是顯微 texture。 | [Commons 檔案頁](https://commons.wikimedia.org/wiki/File:Stockings_knit_of_Du_Pont_Nylon_original_packaging_DSCF2245.jpg) |

## 3. 結構、款式與產品局部參考（不是布面 microtexture）

| 素材 | 作者／日期 | 尺寸／授權 | 用途／限制 | 來源 |
|---|---|---:|---|---|
| `Fully fashioned seamed.jpg` | AG Nahtstrumpf | 980 × 1,504；377 KB；CC BY-SA 4.0 | Fully-fashioned nylon stockings；頁面標記 45 den／45 gauge，point heel、keyhole 及後縫線。作 garment construction 參照，不是近攝貼圖。 | [Commons 檔案頁](https://commons.wikimedia.org/wiki/File:Fully_fashioned_seamed.jpg) |
| `Fully fashioned stockings.png` | Inapond；2020-09-26 | 812 × 1,409；248 KB；CC BY-SA 4.0 | Flat-knitted fully-fashioned stockings 的部位標示圖，用於理解 garment geometry，不是 texture。 | [Commons 檔案頁](https://commons.wikimedia.org/wiki/File:Fully_fashioned_stockings.png) |
| `Tights (hosiery) panty overview.jpg` | Tobias Maier；2014-02-18 | 4,595 × 4,961；13.87 MB；CC BY-SA 3.0 | 標示多種 panty section、gusset、reinforcement、microfibre/basket-weave 區域；用於結構與材料分區研究。不是腿部細紋貼圖。 | [Commons 檔案頁](https://commons.wikimedia.org/wiki/File:Tights_(hosiery)_panty_overview.jpg) |
| `Tights not for resizing transparent.png` | Tobias Maier／GMLSX；2012-01-01 | 156 × 340；18 KB；CC BY-SA 3.0 | 簡化 tights／pantyhose 結構示意，標示 waistband、gusset、reinforced panty、heel、toe。解析度低，僅作結構索引。 | [Commons 檔案頁](https://commons.wikimedia.org/wiki/File:Tights_not_for_resizing_transparent.png) |
| Science Museum Group：`Pair of nylon (Enkalon) micromesh stockings by Lewis Separates` | Science Museum Group；1950–1959；UK | 影像 CC BY-NC-SA 4.0；實物編號 1991-266 | 真實 Enkalon micromesh nylon stockings 藏品。可作歷史材料／mesh 類型參照；圖片授權含 NonCommercial 限制，不作商用素材。 | [館藏頁](https://collection.sciencemuseumgroup.org.uk/objects/co10953/pair-of-nylon-enkalon-micromesh-stockings-by-lewis-separates) |

## 4. 商業產品近攝／商品圖：只作外觀與規格參照

以下頁面可作為實際產品外觀、品牌使用的 knit descriptor、denier／組成線索；除非另行取得授權，**不要把商品圖片下載、改作或打包進專案**。

| 產品／品牌 | 頁面提供的資訊 | 用途與限制 | 來源 |
|---|---|---|---|
| FALKE Matt Deluxe 30 DEN | 官方產品頁標示 30 den、matte、transparent、smooth mesh structure，並說明使用 3D knitting、smooth loop structure。 | 這是與薄型 hosiery knit 較接近的產品線索；官方圖像不是開放授權貼圖。 | [FALKE 官方產品頁](https://www.falke.com/de_de/p/matt-deluxe-30-den-damen-strumpfhose/40630_3009/) |
| Wolford Fatal 15 Tights | 官方產品頁：黑色 sheer tights、high elasticity、seamless；搜尋到的零售產品近攝展示細密 oval knit。 | 15D sheer 產品，可作細密針織外觀參照；商品圖無再利用授權。 | [Wolford 官方產品頁](https://us.wolford.com/en-us/fatal-15-tights-18076.7005.html) |
| Calzedonia Matt 100 deniers | 官方產品頁：100D opaque microfiber tights、soft hand、94% polyamide／6% elastane；商品照呈現較密實表面。 | 可作高 denier opaque 外觀比較；不能將商品照片視為 PBR map。 | [Calzedonia 官方產品頁](https://www.calzedonia.com/fr/product/collant_opaque_matt_100_deniers-MIC051.html?dwvar_MIC051_Z_COL_COLLD=019) |
| John Lewis ANYDAY 40D opaque | 商品規格為 40D、89% nylon／11% elastane；可見黑色表面近攝。 | 零售商品圖，沒有開放再利用授權；只作觀察參照。 | [John Lewis 商品頁](https://www.johnlewis.com/john-lewis-anyday-40-denier-opaque-tights-pack-of-3/black/p114018585) |
| La Redoute 40D semi-opaque | 40D semi-opaque tights 商品頁，列 93% polyamide／7% elastane。 | 商品圖可用於外觀比較，不是可再散布貼圖。 | [La Redoute 商品頁](https://www.laredoute.co.uk/ppdp/prod-350252610.aspx) |
| Wolford Aurora 70 | 零售商品近攝，70D 黑色 hosiery 外觀。 | 商業圖像，不可預設可再利用。 | [Beauty Fresh 商品頁](https://beautyfresh.co.uk/products/wolford-aurora-70-tights-black) |
| Bellissima FAP Micro 120 | 品牌官方頁標示 88% polyamide、10% elastane、2% cotton。 | 120D 目標產品線索；頁面 cotton 是 gusset 成分，不能直接當作腿部紗線完整組成。沒有可下載貼圖。 | [Bellissima FAP 官方頁](https://www.bellissimafap.it/en/products/micro-120) |
| Fiore 120D microfiber tights | 零售頁標示 81% polyamide、18% elastane、1% cotton，並描述 matte／opaque／covered yarn。 | 120D 產品線索，但目前只核實到零售商頁面，組成應再向製造商交叉確認；無開放貼圖權利。 | [Fiore 零售商品頁](https://www.tightsstore.co.uk/brands/fiore/elite/fiore-opaque-microfiber-tights-120-den.html) |

## 5. 通用 nylon PBR textures：有 map，但 knit 類型不符合 hosiery

3DTextures 的 FAQ 表示該網站貼圖採 CC0；仍須逐個素材頁確認實際檔案、map 通道及內容。下列材質為一般 woven／synthetic fabric，**不是 pantyhose knit**。

| 素材 | Map／解析度 | 授權 | 判斷 | 來源 |
|---|---|---|---|---|
| Fabric Nylon 001 | 1024 × 1024；Diffuse、Normal、Displacement、Roughness、AO | 網站 FAQ：CC0 | 一般 nylon fabric，不是 hosiery loop topology；可當作通用材料／shader pipeline 對照，不可直接作絲襪主貼圖。 | [素材頁](https://3dtextures.me/2021/04/02/fabric-nylon-001/) |
| Nylon Weave 001 | 1024 × 1024；Diffuse、Normal、Displacement、Roughness、AO | 網站 FAQ：CC0 | Woven nylon；織法、孔隙與表面形貌不是絲襪針織。 | [素材頁](https://3dtextures.me/2021/05/21/nylon-weave-001/) |
| Fabric Nylon Weave 001 | 1024 × 1024；Diffuse、Normal、Displacement、Roughness、AO、Opacity | 網站 FAQ：CC0 | 有 opacity map，但其 weave 結構仍非 hosiery knit；不可把 opacity map 當實際絲襪 pore fraction。 | [素材頁](https://3dtextures.me/2020/06/11/fabric-nylon-weave-001/) |
| 3DTextures license statement | — | 網站聲稱網站貼圖皆 CC0 | 授權聲明頁；逐項確認素材是否仍在該網站範圍及檔案下載條款。 | [Textures license FAQ](https://3dtextures.me/about/) |

## 6. 不列為可用貼圖的搜尋結果與未決項

- Getty 搜尋曾出現 Joeri Mostmans 的 “Black Nylon Pantyhose Thread Texture”／類似 macro 圖；目前搜尋結果導向 Getty 一般入口，沒有穩定的確切作品頁、asset ID、作者授權條款及可下載許可。未取得具體作品頁之前，不列為可用資產。
- Estelle Puleston（2025），`Lingerie & Hosiery Fabrics Under the Microscope`，展示 5D nylon 與 20D polyamide 顯微照片，文章稱使用約 200× 玩具顯微鏡。可作定性觀察線索，但沒有核實到圖片可衍生／再散布授權。  
  [文章頁](https://estylingerie.com/2025/05/04/lingerie-hosiery-fabrics-under-the-microscope/)
- `ref/FZKcu4DaMAg3ag6_M.png` 已存在於 repository，但本輪 GitHub connector 無法取得該 PNG 的 base64 payload，故其實際圖像內容尚未由本輪直接檢視；不要猜測它的材質或用途。
- `ref/ashy_black_tights.jpg` 是現有黑色褲襪低對比外觀參考；未見可追溯尺度、受控光源、伸長狀態及相機響應，因此只作 qualitative appearance reference。
- 本輪嘗試用下載工具取得 `Черные чулки.jpg` 原始 JPEG 時失敗。頁面預覽可讀，原始檔的 bytes、ICC profile、色彩編碼、壓縮 artifact、tile seam 及 pixel-level statistics 尚未完成檢查。
- Klepnev 的 112–190 MB TIFF 原檔並未逐一下載、解析或檢查。頁面上所列尺寸／檔案大小不是對 TIFF 像素、色彩或 seam 的獨立 QC。
- 沒有找到可核實授權、且確實為 hosiery knit 的成套 seamless PBR pack（albedo/base color、normal、roughness、height、coverage/transmission maps）。

## 6.1 可繼續挖掘的 hosiery 圖片分類

以下是分類索引，不代表分類內每個檔案都已完成授權、作者或內容檢查。找到具體檔案後，仍須進入該檔頁面逐一核實。

- [Nylon stockings](https://commons.wikimedia.org/wiki/Category:Nylon_stockings)：尼龍絲襪、歷史照片、Klepnev 顯微系列及 MUSE SEM 的入口。
- [Microscopic images of textile fibres](https://commons.wikimedia.org/wiki/Category:Microscopic_images_of_textile_fibres)：紡織纖維顯微圖入口；需要再篩出 nylon/polyamide 與 hosiery samples。
- [SEM images from MUSE - Science Museum](https://commons.wikimedia.org/wiki/Category:SEM_images_from_MUSE_-_Science_Museum)：包含 MUSE 的 nylon stockings SEM；其他纖維／聚合物 SEM 只可作形貌方法參考。
- [Tights construction and detail](https://commons.wikimedia.org/wiki/Category:Tights_construction_and_detail)：gusset、panty-to-leg transition、seam、reinforced sections 等細節；其中不少照片是商品／穿著攝影，不應當作布面 microtexture。
- [Pantyhose](https://commons.wikimedia.org/wiki/Category:Pantyhose)：較廣的連褲襪照片集合，需逐檔辨識款式、樣本、授權與拍攝條件。

## 6.1 可繼續挖掘的 hosiery 圖片分類

以下是分類索引，不代表分類內每個檔案都已完成授權、作者或內容檢查。找到具體檔案後，仍須進入該檔頁面逐一核實。

- [Nylon stockings](https://commons.wikimedia.org/wiki/Category:Nylon_stockings)：尼龍絲襪、歷史照片、Klepnev 顯微系列及 MUSE SEM 的入口。
- [Microscopic images of textile fibres](https://commons.wikimedia.org/wiki/Category:Microscopic_images_of_textile_fibres)：紡織纖維顯微圖入口；需要再篩出 nylon/polyamide 與 hosiery samples。
- [SEM images from MUSE - Science Museum](https://commons.wikimedia.org/wiki/Category:SEM_images_from_MUSE_-_Science_Museum)：包含 MUSE 的 nylon stockings SEM；其他纖維／聚合物 SEM 只可作形貌方法參考。
- [Tights construction and detail](https://commons.wikimedia.org/wiki/Category:Tights_construction_and_detail)：gusset、panty-to-leg transition、seam、reinforced sections 等細節；其中不少照片是商品／穿著攝影，不應當作布面 microtexture。
- [Pantyhose](https://commons.wikimedia.org/wiki/Category:Pantyhose)：較廣的連褲襪照片集合，需逐檔辨識款式、樣本、授權與拍攝條件。

## 7. 相關同儕審查研究（不是 texture 檔，但支援後續 appearance model）

1. **Hideo Morooka, Kiyohito Wakashima, Yoichi Matsumoto, Harumi Morooka (1999)**, “Reflective Properties of Pantyhose Cloth as Analyzed by an Image Analysis System,” *Textile Research Journal*, DOI [10.1177/004051759906900111](https://doi.org/10.1177/004051759906900111). 直接研究三種 pantyhose knit 的反射點分布及入射／觀察條件；適合支持 hosiery 反射具結構與方向性，不提供本專案 120D 的校準值。 [出版者頁](https://journals.sagepub.com/doi/10.1177/004051759906900111)
2. **Hideo Morooka, Kiyohito Wakashima, Yoshiaki Azuma, Yoichi Matsumoto, Harumi Morooka (1999)**, “Visual Impression and Optical Properties of Pantyhose and Tights,” *Sen'i Kikai Gakkaishi*, 52(9), T186–T194, DOI [10.4188/transjtmsj.52.9_T186](https://doi.org/10.4188/transjtmsj.52.9_T186). 直接測試不同 yarn structure／thickness hosiery 的 color、transparency 及 step-luminance distributions。 [J-STAGE](https://www.jstage.jst.go.jp/article/transjtmsj1972/52/9/52_9_T186/_article/-char/en)
3. **Elena Tomovska, Lubod Hes, Koleta Zafirova (2023)**, “Water vapour permeability of nylon pantyhose,” *Hemijska Industrija*, 77(3), 203–210, DOI [10.2298/HEMIND230103019T](https://doi.org/10.2298/HEMIND230103019T). 研究 nylon pantyhose relaxed 與 biaxially extended 狀態的性質；Figure 2–3 的 22／78 dtex sample microscopy images 可用於理解 loop gaps 隨伸長變化。研究樣本不是本專案 120D；論文授權為 CC BY-NC-ND 4.0，不要把論文圖像直接改作 texture。 [期刊頁](https://www.ache-pub.org.rs/index.php/HemInd/en/article/view/1089)
4. **Carlos Aliaga, Carlos Castillo, Diego Gutierrez, Miguel A. Otaduy, Jorge Lopez-Moreno, Adrian Jarabo (2017)**, “An Appearance Model for Textile Fibers,” *Computer Graphics Forum*, 36(4), 35–45, DOI [10.1111/cgf.13222](https://doi.org/10.1111/cgf.13222). Fiber scattering model links fiber optical/geometric parameters to measured yarn scattering; supports bottom-up fiber/yarn appearance, but not hosiery-specific parameter transfer. [Wiley](https://onlinelibrary.wiley.com/doi/10.1111/cgf.13222)
5. **Junqiu Zhu, Zahra Montazeri, Jean-Marie Aubry, Ling-Qi Yan, Andrea Weidlich (2023)**, “A Practical and Hierarchical Yarn-based Shading Model for Cloth,” *Computer Graphics Forum*, 42(4), e14894, DOI [10.1111/cgf.14894](https://doi.org/10.1111/cgf.14894). 用 dual-scattering 聚合 fiber／ply 到 yarn 的 shading；可作即時 yarn-level appearance 架構參考。 [Eurographics Digital Library](https://diglib.eg.org/items/9d4215f2-6395-4679-a411-bc81df88ab24)
6. **Apoorv Khattar, Jean-Marie Aubry, Ling-Qi Yan, Zahra Montazeri (2026)**, “A Texture-Free Multi-Scale Model for Surface-Based Rendering of Knitted Fabrics,” *Computer Graphics Forum*, 45(2), e70356, DOI [10.1111/cgf.70356](https://doi.org/10.1111/cgf.70356). 以 parameterized stitch curves／surface representation、curvature-aware parallax 與 multi-scale footprint aggregation 取代大型預烘焙 knit texture maps。標題的 texture-free 不是完全零 texture：論文仍使用約 0.02 MB 的 1D ply/fiber textures 及 knit-pattern matrix。這是 knitted fabric 通用模型，不是 hosiery 的專用校準。 [Wiley](https://onlinelibrary.wiley.com/doi/10.1111/cgf.70356) · [Eurographics Digital Library](https://diglib.eg.org/items/0be71589-7d03-4135-b6e3-359634627d99)
7. **Piti Irawan, Steve Marschner (2012)**, “Specular Reflection from Woven Cloth,” *ACM Transactions on Graphics*, 31(1). 以 fiber specular reflection、yarn geometry 及 weave parameters 建立 procedural reflectance，不需要 image data；對象是 woven cloth，不應直接當作 hosiery knit 模型。 [Cornell author page](https://www.cs.cornell.edu/~srm/publications/TOG12-cloth.html)

## 8. 初步取材建議

1. 先取得 Klepnev 40D 的 JPEG／TIFF 與未明示偏光的兩張 40D TIFF，逐一核對原始 bytes、ICC/profile、曝光／光源、倍率與是否有 scale bar；不要先把偏光系列用作黑色 albedo。
2. 以 Tomovska et al. 的顯微伸長圖作結構變化的次級參考；它不能替代本專案樣本的規格與實測。
3. 用 MUSE SEM 及 conductive nylon knit SEM 了解 fiber／bundle 層級形貌，不將 SEM 強度轉成 visible color。
4. 以 FALKE 30D、Wolford 15D、Calzedonia 100D、Bellissima 120D 的官方頁建立低／中／高 denier 成品外觀範圍；若要作受控 A/B，應採購實物樣本並在固定相機／光源／伸長條件下自行拍攝。
5. PBR generic nylon map 只作 pipeline／通道實驗，不作 hosiery target material。真正可減少高解析貼圖的方向是以 procedural stitch/yarn geometry、fiber/yarn scattering 與多尺度 footprint aggregation 形成 appearance model；仍須保留少量 lookup／random variation data，並由實物量測校準。

## 9. Repository 與驗證狀態

- 本文件為來源索引；不代表任何影像已被下載或納入 `ref/`，亦不代表已取得額外衍生授權。
- 本次仍未能取得 `Черные чулки.jpg` 原始 JPEG 到本地；Klepnev 大型 TIFF、MUSE SEM、其他影像的原始 bytes／ICC／pixel-level／seam/tileability 均未逐一 QC。
- `ref/FZKcu4DaMAg3ag6_M.png` 的內容本輪無法由 GitHub connector 直接取得，維持 unknown。
- 本輪不修改 source/header、GLSL/SPIR-V、Android.mk、build scripts/checker、runtime assets、Windows/D3D11 code 或 tests logs；沒有執行 build、host tests、APK audit、install 或 device tests。
- 每個 Commons 頁面上的當前 author/license/size 應在實際下載前再確認一次；大型影像若後續用於衍生資產，須另記 attribution、source URL、原始檔 hash、色彩轉換、裁切／修正歷程及衍生檔授權。
