# 工作報告

日期：2026-12-18  
Repository：einekuhmachtmuh/silk  
Branch：native-d3d11-dev  
工作起始 HEAD：1ed8215a5e43beb7fd69ba1b7d4369431bb16dd8

## 完成項目

已完整研讀使用者新上傳的 `morooka1999.pdf` 七頁全文，並逐頁檢查 render images、Table I、Figures 1–9；以 pdftotext -layout 輔助搜尋，沒有用摘要替代正文。檔案大小 598,405 bytes，Git blob SHA-1 `5804be6fb61593af29cec1d1a0a792d626eb0c9e`，與 repository `ref/morooka1999.pdf` 完全相同。

書目核對：
- Hideo Morooka、Kiyohito Wakashima、Yoichi Matsumoto、Harumi Morooka。
- *Reflective Properties of Pantyhose Cloth as Analyzed by an Image Analysis System*（以影像分析系統分析褲襪布料的反射性質）。
- Textile Research Journal, 69(1), 68–74，January 1999。
- DOI：https://doi.org/10.1177/004051759906900111
- SAGE 出版者紀錄：https://journals.sagepub.com/doi/10.1177/004051759906900111
- 期刊 peer-review policy：https://journals.sagepub.com/author-instructions/TRJ

## 全文研究重點

樣本包括 Zokki（Pu17d/N8d-5f、全 SCY）、Kohhen（Pu20d/N10d-5f × N15d-3f、SCY/RFY 每隔 course 交替）及 Sheer（N13d-2f、全 RFY）。這些紗線組分規格不可當成成品褲襪商品 denier，也不能代替本專案 120D 材料資料。作者指出樣本的 stitch density 與 elongation characteristics 也有差異，不能只把反射差異歸因於 yarn construction。

實驗使用 3100 K tungsten-halogen lamp、可調入射／接收角、monochrome zoom camera 與 image analyzer。高倍率影像 0.005 mm/pixel（1.6×1.2 mm），低倍率 0.0375 mm/pixel（12×9 mm）。step-illumination 是 256 級影像灰階，校正式為 `E_lux=-19.3411+2.85358S`；它不是 wavelength-resolved reflectance 或 BRDF。

Figure 4 在 receptor angle 45° 下測 incident angle 0–75°；Sheer 最低，Zokki／Kohhen 約為 Sheer 的兩倍，且 Zokki/Kohhen 排序在約 45° 附近交替。Figures 5–7 顯示三種樣本在不同空間尺度、longitudinal／lateral 方向及 incident angle 下，有不同反射點數、面積與分布。作者提出 covered yarn 的 winding 方向可能讓局部入射角在一個 winding 週期內改變 360°，因而出現不同位置的 specular reflection；文件已明確標示這是作者針對樣本的機理解釋。

Figure 9 定量數據：

| Step bin | Zokki 面積 mm² | Zokki 點數 | Sheer 面積 mm² | Sheer 點數 |
|---|---:|---:|---:|---:|
| 100–150 | 6.36 | 704 | 3.26 | 692 |
| 150–200 | 2.85 | 769 | 1.25 | 497 |
| 200–255 | 0.945 | 355 | 0.94 | 204 |

結果顯示反射點數、總面積及亮度門檻不可互相取代。文件也記錄原文正文稱高亮點數約 1.5 倍、表列數值相除則約 1.74 倍，以及 Figure 9 軸標 mm²、p.74 正文卻以 cm² 描述單點 rank-width 的單位不一致；所以保留表列總面積與點數，不採用該寬度門檻作 calibration。

## 文件修改

已修改 `docs/HOSIERY_DENIER_AND_RENDERING.md`：
- §1 摘要新增 Morooka 直接褲襪反射研究及樣本混淆因子。
- §6.4 新增完整實驗方法、三種 yarn construction、角度／方向、step-illumination 校正、Figure 4–9 定量結果及適用限制。
- §6.6 移除過時的 PDF 未能讀取聲明；§6.7 修正 JPG／foundation 的反射解讀，不再把所有局部 specular 當成不應存在的 artifact；§6.8 改為全文核讀紀錄與頁面索引。
- §6.9 保留另一篇視感／透射論文，並明確區分其量測量與本篇反射點 step-illumination。
- Phase 1／3／4 加入 yarn construction、covering winding orientation、反射點 density／area distribution 及 multiscale 驗證方向。
- 更新參考資料 [18] 的全文狀態、補充 DOI 與 repository PDF URL，並整理 [18]–[21] 的文獻位置。

文件驗證：保留原有主要分段與 §6.1–§6.9／Phase 0–5；確認 section order、sample table、Figure 9 數值、DOI／PDF／peer-review links、單行 display math、無 `operatorname`，並確認沒有殘留 PDF 未核讀的過時陳述。

## 未執行項目與測試基線

本輪沒有修改 C／HLSL 或 runtime source，因此未執行 build、CPU tests、package、PE audit 或 D3D11 runtime。沒有修改 `tests/compile.log`、`tests/debug.log` 或 screenshots。現有人工基線仍記錄 2,644,053 assertions、Debug／Release build/package/PE audit，以及 D3D11 FL 11_1、993 frames、正常 shutdown；`renderer.static_geometry` mean 16.2390 ms 仍是局部 CPU scope，不是 GPU frame time 或 FPS。

本輪研究工作已完成；Morooka (1999) 的直接褲襪反射全文不再是待核讀項目。