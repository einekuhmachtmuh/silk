# Last Work Report

日期：2026-12-26  
Repository：einekuhmachtmuh/silk  
Branch：native-armv8-dev  
起始 HEAD：`fb804fcfbb0d299d9ca26f883eec8b60309b8445`

## 本輪工作

依 `docs/WORK_PROMPT.txt` 執行研究型工作：以 `Черные чулки.jpg`（Alexander Klepnev，40D nylon stockings microscope）及 `Particolare di calza di nylon.jpg`（Vigorini，nylon stocking detail）為線索，擴展搜尋真實 hosiery micrographs、SEM、成品外觀圖與可交叉驗證的 hosiery textile research。

本輪不是實作工作。已讀取工作提示、前次工作報告、WORK_STATUS、完整 `tests/compile.log`（78 行）與 `tests/debug.log`（429 行）、HOSIERY physics roadmap、denier/rendering research 及 Android asset contract。

## 研究結果

### A. 可再利用的 hosiery microscopy

1. **Alexander Klepnev — `Плетение нейлоновых чулок.jpg`**  
   10,498 × 6,999 px；20.67 MB；2021-04-13；CC BY 4.0。頁面 caption 明示偏光觀察。  
   原文：“Weave nylon stockings. Polarization, crossed polarizers + retarder”  
   翻譯：「尼龍長襪針織結構；使用交叉偏光片與補償片觀察。」  
   URL: https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA.jpg

2. **Alexander Klepnev — `Черные чулки.jpg`**  
   40D nylon stockings under a microscope；7,035 × 4,690 px；2021-04-15；CC BY 4.0。  
   URL: https://commons.wikimedia.org/wiki/File:%D0%A7%D0%B5%D1%80%D0%BD%D1%8B%D0%B5_%D1%87%D1%83%D0%BB%D0%BA%D0%B8.jpg

2. **Alexander Klepnev — `Плетение нейлоновых чулок плотностью 12 ден.tif`**  
   12D；5,429 × 3,620 px；149.97 MB；CC BY 4.0。頁面 caption：  
   “Weave 12 denier nylon stockings. Polarization, crossed polarizers + retarder”  
   翻譯：「12D 尼龍長襪針織結構；使用交叉偏光片與補償片觀察。」  
   URL: https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA_%D0%BF%D0%BB%D0%BE%D1%82%D0%BD%D0%BE%D1%81%D1%82%D1%8C%D1%8E_12_%D0%B4%D0%B5%D0%BD.tif

4. **Alexander Klepnev — `Плетение нейлоновых чулок плотностью 20 ден.tif`**  
   20D；6,448 × 4,298 px；158.61 MB；CC BY 4.0；同樣使用 crossed polarizers + retarder。  
   URL: https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA_%D0%BF%D0%BB%D0%BE%D1%82%D0%BD%D0%BE%D1%81%D1%82%D1%8C%D1%8E_20_%D0%B4%D0%B5%D0%BD.tif

5. **Alexander Klepnev — `Чулки 30 ден.tif`**  
   30D；5,007 × 3,338 px；127.54 MB；CC BY 4.0；caption 明示 crossed polarizers + retarder。  
   URL: https://commons.wikimedia.org/wiki/File:%D0%A7%D1%83%D0%BB%D0%BA%D0%B8_30_%D0%B4%D0%B5%D0%BD.tif

6. **Alexander Klepnev — 40D 系列其他版本**  
   `Плетение нейлоновых чулок плотностью 40 ден.tif`：7,060 × 4,707 px；190.18 MB；CC BY 4.0；頁面 caption 明示 crossed polarizers + retarder。  
   `Плетение нейлоновых чулок плотностью 40 ден 1.tif`、`...40 ден 2.tif`：各 5,419 × 3,613 px；112.06 MB；CC BY 4.0；caption 只稱顯微鏡下 40D 長襪，未明示偏光條件。  
   URLs:  
   https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA_%D0%BF%D0%BB%D0%BE%D1%82%D0%BD%D0%BE%D1%81%D1%82%D1%8C%D1%8E_40_%D0%B4%D0%B5%D0%BD.tif  
   https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA_%D0%BF%D0%BB%D0%BE%D1%82%D0%BD%D0%BE%D1%81%D1%82%D1%8C%D1%8E_40_%D0%B4%D0%B5%D0%BD_1.tif  
   https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA_%D0%BF%D0%BB%D0%BE%D1%82%D0%BD%D0%BE%D1%81%D1%82%D1%8C%D1%8E_40_%D0%B4%D0%B5%D0%BD_2.tif

Klepnev captions 原文所述的 crossed polarizers + retarder 為「交叉偏光片與補償片」。偏光干涉色不能視為自然光下黑色褲襪的 albedo、BRDF、roughness 或 transmission。這組資料適合比較可見 loop/yarn bundle 結構，不是未經處理即可使用的黑色貼圖。

### B. 其他 scale／外觀參考

- **Vigorini, `Particolare di calza di nylon.jpg`**：4,288 × 3,216 px，CC BY 4.0。來源頁 caption 描述 extension tube + reversed 50 mm lens + flash，但 EXIF 記錄 flash did not fire；光照資訊有內部不一致。無物理比例尺。  
  https://commons.wikimedia.org/wiki/File:Particolare_di_calza_di_nylon.jpg
- **Nicola Angeli/MUSE, `Women nylon stockings 500x - SEM MUSE.tif`**：2,048 × 1,536 px；500× SEM；CC BY-SA 3.0。圖中 20 μm scale bar 可供 fiber/bundle 尺度參考，但不是布面 albedo/normal map。  
  https://commons.wikimedia.org/wiki/File:Women_nylon_stockings_500x_-_SEM_MUSE.tif
- **Opaquetights99, `40 denier black tights.jpg`**：3,648 × 5,472 px；CC BY-SA 4.0；Canon EOS 6D；成品穿著外觀而非微結構。  
  https://commons.wikimedia.org/wiki/File:40_denier_black_tights.jpg
- **Estelle Puleston (2025), `Lingerie & Hosiery Fabrics Under the Microscope`**：呈現 5D nylon 和 20D polyamide 的顯微影像，最大約 200×；適合作定性對照，但沒有核實到衍生／再散布授權，故不作資產候選。  
  https://estylingerie.com/2025/05/04/lingerie-hosiery-fabrics-under-the-microscope/

### C. 同儕審查研究交叉檢查

Elena Tomovska、Lubos Hes、Koleta Zafirova（2023），“Water vapour permeability of nylon pantyhose,” *Hemijska Industrija*, 77(3), 203–210, DOI 10.2298/HEMIND230103019T。期刊 About 頁明示所有投稿均須 peer reviewed。出版頁 HTML 將第二作者拼作 “Lubod Hes”，PDF 題名頁則為 “Lubos Hes”；本報告採 PDF 題名頁拼法並保留來源 metadata mismatch。

論文 Figure 2／3 使用 Olympus BX51、5× 拍攝 22 dtex、78 dtex single-jersey hosiery samples，在 0%、100%、121%、144% biaxial extension 下的影像，帶 0.2 mm scale bar。作者指出伸長增加時 loop gaps 增大。這提供伸長與孔隙變化的直接實驗依據，但樣本細度不等同本專案 120D；不得外插為 120D 材料數值。
- Article: https://www.ache-pub.org.rs/index.php/HemInd/en/article/view/1089
- DOI: https://doi.org/10.2298/HEMIND230103019T
- PDF: https://doiserbia.nb.rs/img/doi/0367-598X/2023/0367-598X2300019T.pdf

### D. 120D 產品線索

Bellissima FAP 官方 `Micro 120` 頁標示 88% polyamide、10% elastane、2% cotton；頁面說明 cotton 用於 gusset，因此此配比不宜當作腿部紗線完整組成。這是產品規格線索，沒有提供可下載/再利用的 hosiery texture。
https://www.bellissimafap.it/en/products/micro-120

## 材質候選分級與結論

- 第一優先：Klepnev 40D 未明示偏光條件的顯微版本，取得原始 TIFF 後作結構檢查；交叉偏光 12/20/30/40D 系列用於不同 denier 的微結構比較。
- 次要：MUSE 500× SEM 作纖維束尺度參考；Vigorini 圖作大尺度開孔結構參考。
- 成品外觀：原有 `ref/ashy_black_tights.jpg` 與 Opaquetights99 40D tights 圖。
- 不建議將通用 woven nylon PBR 或偏光干涉色直接拿來作黑色 hosiery material maps。
- 尚未找到具清楚再利用授權且經驗證可 tile 的 hosiery albedo/normal/roughness/height 成套 PBR maps。

## Repo 與驗證界線

- `WORK_STATUS.md` 新增 §75；本文件為完整覆寫。
- 原有 `ref/ashy_black_tights.jpg`、`ref/FZKcu4DaMAg3ag6_M.png`、`ref/morooka1999.pdf` 未更動。Android `textures/` 仍只有 2×2 diagnostic probe。
- 未下載並完成大型 TIFF 原始位元組／ICC／pixel-level／seam/tileability QC；頁面預覽及 metadata 不能取代原圖驗證。
- PDF 文字／Figure caption 可讀，但本輪 PDF screenshot 工具回傳錯誤，未完成頁面影像審查。
- 只有研究文件更新；沒有修改 C／header、GLSL/SPIR-V、Android.mk、build scripts/checker、runtime assets、test sources 或 logs。
- 未執行 checker、host tests、NDK build、APK audit、install 或 Android device test。保存的 78-line build log／429-line device log 是先前證據，不驗證本輪 texture 研究結果。

## 下一步

若續作，先取得並檢查 Klepnev 原始 TIFF（優先 40D 兩張未明示偏光的版本及 40D 偏光版本）和 MUSE SEM 原檔；核對原始位元組、ICC/profile、實際可見尺度、拍攝照明、是否存在接縫／重複週期，再決定哪些只能作 research refs，哪些可用於後續離線生成測試素材。此階段仍不把原圖直接放進 APK。
