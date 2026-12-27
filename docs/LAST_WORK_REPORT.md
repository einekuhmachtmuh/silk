# LAST_WORK_REPORT — 2026-12-27

## 1. 任務與執行範圍

完成本輪文件工作：

1. 在 native-armv8-dev 的 docs/GITHUB_MARKDOWN_LATEX_RULES.txt 增補 LaTeX source 與 GitHub Markdown parser 衝突規則。
2. 依規則重整 main 的 docs/HOSIERY_PHY_OPTICS_MODEL.md，將 isotropic monochromatic Maxwell 部分改成 anisotropic monochromatic field model，並重寫材料、紗線、針織、偏振、pixel、光譜與校準各節。
3. 檢查段落間的物理依賴、引用 metadata、分支差異及文件 source-level 格式。

沒有修改 renderer、shader、source code、assets、mechanics model、build 設定或 tests。

## 2. 分支、commit 與檔案範圍

### main

- 起始 revision：40bc27035fdc76c4378cc7e20344392f5b41900b
- 最終 revision：ec072aa790ad49bbbcd153b96223abee31f71ace
- 最終模型 blob：6e9368e8334b5eb6f92eb873c8fbaeb297b5c4a0
- Compare 結果：9 commits ahead、0 behind；唯一變更檔案為 docs/HOSIERY_PHY_OPTICS_MODEL.md，282 additions、144 deletions。
- 最終文件：437 lines、35,472 characters；H1/H2/H3/H4 = 1/11/12/0。

### native-armv8-dev

- docs/GITHUB_MARKDOWN_LATEX_RULES.txt 最終內容 blob：852e0cbc6c8f84d20097aa7d54cab83a4efef40b。最後修正文句中的 LaTeX command examples，均為單一反斜線。
- docs/android/WORK_STATUS.md 已追加第 91 節；最終內容 blob：32cf57c9f090951b6dd7fc4abb8599f33cd4dcde。
- 本報告將依工作提示完整覆寫，不保留上一輪報告內容作為本輪工作結果。

main 的 compare 已確認只有光學模型文件被修改；native-armv8-dev 的文件紀錄不改變 main 的變更範圍。

## 3. LaTeX／Markdown 安全規則

新增第九節，將下列條件列為 repository source-safety convention：

- 公式內不得以 Unicode 裝飾性角括號作公式外框，包括 ⟪...⟫、⟨...⟩、〈...〉。若數學意義確實需要角括號，使用 LaTeX 的 \langle 與 \rangle。
- 避免公式 source 形成 GFM／CommonMark 可識別的原始 Markdown 片段，尤其是 ](、表格數學式中的 raw |、Markdown emphasis 標記 **／__ 及巢狀反引號。
- 明確說明花括號、上／下標及 LaTeX 反斜線命令本身不構成禁用符號；應由正確 math delimiter 包住。
- 明確區分 GitHub 官方規格與專案額外約束：GitHub Docs 說明支援的 inline／display math delimiter 及 MathJax，但沒有提供完整 Unicode forbidden-character list。因此本 repository 禁止裝飾括號外框，不應描述成 GitHub 官方逐字列出的禁令。

官方來源：GitHub Docs, “Writing mathematical expressions”
https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/writing-mathematical-expressions

## 4. 各向異性光學模型重整

### 4.1 物理層級的區分

將褲襪方向性拆成三種來源，避免把整件針織物當成均勻 anisotropic bulk：

1. 纖維材料本徵光學異向性：聚合物鏈段／結晶取向及染色狀態影響複數介電張量。
2. 纖維與紗線結構異向性：filament packing、紗線捻度、包覆、截面及纖維方向分布控制散射與遮蔽。
3. 針織拓樸異向性：wale/course、loop geometry、孔隙及變形控制 view-dependent visibility。

介電張量只描述適當 homogenization 尺度的局部材料響應，不會自動描述線圈孔隙或紗線接觸。

### 4.2 Maxwell／偏振推導

- 採 e^{-iωt} convention、線性／局部／均勻／非磁性／無源假設，使用複數相對介電張量 ε_ij(ω)。
- 以 Levi-Civita component sums 寫出 Maxwell curl equations；代入複數平面波後消去 H，導出 wave equation 的逐分量形式。
- 將三條齊次場分量方程的非零解條件展開成六項 scalar polynomial，未使用 matrix 或 determinant notation。
- 說明 Gauss constraint 是 k·D=0；一般 anisotropic dielectric 不能預設 E 與 k 正交。
- 以主軸例子導出兩個 eigenmodes 的複數波數；補充 outgoing／decaying branch selection、mode degeneracy、相干模式疊加及干涉。
- 由 polarization current 推導吸收功率密度 q_abs = (ωε0/2) E*ηE，其中 η 是介電張量的 Hermitian dissipative part；對被動介質要求 positive semidefinite。
- 只對單一均勻 eigenmode 定義 α_m=2 Im(q_m)；不再將各向同性 scalar Beer–Lambert law 當成任意偏振總場的普遍結果。

### 4.3 Interface、transport 與 rendering

- anisotropic interface 以切向 E／H continuity、切向相位匹配及兩個透射 eigenmodes 建立四條 scalar boundary equations；反射／透射功率以總場 Poynting flux 求得。
- fiber cross-section、per-unit-length cross-section、effective yarn extinction coefficients 分別定義並維持量綱一致。
- BSDF／BTDF 由 scalar form 擴充到 Stokes components 與 Mueller kernel elements 的明確求和；說明只有在指定偏振平均與 detector condition 下才可降階成 scalar radiance。
- 加入兩側 cosine-weighted hemispherical flux passivity bound，分清 passivity 與 reciprocity。
- 以 deformation gradient 更新 wale/course tangent、正交化 local optical frame 及介電張量座標；明示 polymer optical principal axes 未必與 wale/course 對齊，strain-optic response 必須量測。
- 更新 pixel footprint weighted partition、方向分布纖維 homogenization 及 anisotropic RTE；對 independent-scattering、coherence averaging、near-field coupling 等前提逐項加上限制。
- 更新 CIE XYZ、光譜 basis、離線 lookup／執行期 rendering pipeline、校準方案與 denier 限制。
- silk.html audit 保留現有 knitDetail、fiberRetention、openCoverage、stripReflection、yarnShadows 的真實 source 說明，並明確區分 shader heuristic 與未實作的 Maxwell／polarization solver。

## 5. 引用核對

新增四篇經同行評審的光學／材料論文，並在模型 references [7]–[10] 記錄 title、authors、journal、pages／article number、DOI 與 URL：

7. B. K. P. Scaife、J. K. Vij (2005), “Propagation of an electromagnetic wave in an absorbing anisotropic medium and infrared transmission spectroscopy of liquid crystals,” The Journal of Chemical Physics 122(17), 174901, DOI 10.1063/1.1874833.
   - Bibliographic record: https://pubmed.ncbi.nlm.nih.gov/15910063/
   - AIP JCP editorial policy／refereeing: https://pubs.aip.org/aip/jcp/pages/policies

8. J. M. Diñeiro、M. Berrogui、S. Alfonso、C. Alberdi、B. Hernández、C. Sáenz (2007), “Complex unitary vectors for the direction of propagation and for the polarization of electromagnetic waves in uniaxial and absorbing dielectric media,” Journal of the Optical Society of America A 24(6), 1767–1775, DOI 10.1364/JOSAA.24.001767.
   - Optica publisher record: https://opg.optica.org/josaa/abstract.cfm?uri=josaa-24-6-1767
   - JOSA A peer-reviewed journal information: https://opg.optica.org/content/journal/about/item/josaa/about

9. Afaf M. Ali (2019), “The impact of processing conditions on the structural and optical properties of the as-spun polyamides fibers,” Microscopy Research and Technique 82(11), 1922–1927, DOI 10.1002/jemt.23360.
   - Wiley publisher record: https://onlinelibrary.wiley.com/doi/abs/10.1002/jemt.23360
   - PubMed record: https://pubmed.ncbi.nlm.nih.gov/31407835/
   - Wiley peer-review guideline: https://analyticalsciencejournals.onlinelibrary.wiley.com/hub/journal/10970029/homepage/forauthors.html

10. Chris Sturm、Marius Grundmann (2025), “Propagation of Electromagnetic Waves in Optically Anisotropic Materials: Polarization and Intensity Behavior,” physica status solidi (RRL) – Rapid Research Letters 19(11), 2400402, DOI 10.1002/pssr.202400402.
    - Wiley publisher record: https://onlinelibrary.wiley.com/doi/10.1002/pssr.202400402
    - Wiley RRL peer-review policy: https://onlinelibrary.wiley.com/page/journal/18626270/homepage/author-guidelines

本輪另覆核原 bibliography 的重要 metadata：
- Morooka et al. 1999, Textile Research Journal 69(1), 68–74, DOI 10.1177/004051759906900111；publisher record 確認題名、作者及研究為褲襪腿部細針織布角度反射量測：https://journals.sagepub.com/doi/10.1177/004051759906900111
- Yamada & Kurosaki 1993, Transactions of the Japan Society of Mechanical Engineers Series B 59(566), 3187–3194, DOI 10.1299/kikaib.59.3187；J-STAGE 同時標示期刊 peer-reviewed 並記錄 size parameter >50 與 absorption index >0.1 是該研究近似模型的適用條件：https://www.jstage.jst.go.jp/article/kikaib1979/59/566/59_566_3187/_article/-char/en
- Aliaga et al. 2017, Computer Graphics Forum 36(4), 35–45, DOI 10.1111/cgf.13222；publisher record：https://onlinelibrary.wiley.com/doi/10.1111/cgf.13222
- Zhu et al. 2023, Computer Graphics Forum 42(4), e14894, DOI 10.1111/cgf.14894；作者名已按 publisher／Eurographics source 校正為 Jean-Marie Aubry：https://diglib.eg.org/items/9d4215f2-6395-4679-a411-bc81df88ab24
- CGF peer-review process：https://www.eg.org/wp/eurographics-publications/cgf/computer-graphics-forum-faq/review-and-decision/
- CIE 1931 2° colour-matching functions 為 CIE 官方標準資料集，不列為 peer-reviewed journal article：https://www.cie.co.at/datatable/cie-1931-colour-matching-functions-2-degree-observer

以上新增論文的 title／author／publication metadata 均以期刊出版社、學術資料庫或 Eurographics bibliographic record 交叉核對；peer-review status 另以期刊／出版社／學會政策核對。沒有加入未經同行評審的學術文章，也沒有新增逐字外文引句，因此不涉及未核實的外文引句翻譯。

native-armv8-dev/ref/morooka1999.pdf 確認存在，但 PDF 讀取端點未能提供其頁面內容；本輪沒有聲稱已讀取其全文、圖表或抽取其數據。文件中對 Morooka 研究的概述僅依 publisher metadata／abstract，不引用該 PDF 未檢視的數值。

## 6. 靜態檢查結果

最終 main blob read-back 後檢查：

- 437 lines；H1/H2/H3/H4 = 1/11/12/0。
- inline math delimiter 169 組，開啟及關閉數均為 169。
- 39 個 display-math blocks，每個公式都在單一實體行內完成 delimiter pair。
- inline／display math 的花括號平衡；沒有未關閉 math block。
- 沒有 ⟪／⟫、⟨／⟩、〈／〉、raw ](、inline raw |、巢狀 raw backtick、operatorname、matrix／pmatrix／bmatrix／array 等環境。
- bibliography [4] 最後 read-back 確認為 Jean-Marie Aubry，而非 Julien Aubry。
- docs/GITHUB_MARKDOWN_LATEX_RULES.txt read-back 確認新增 LaTeX command examples 使用單一反斜線。

這些是 source-level static checks；不等同 MathJax renderer 或 TeX engine 的實際排版驗收。

## 7. 測試、影響與未執行項目

- 本輪限於 documentation。沒有執行 Maxwell numerical simulation、TeX engine、GitHub production rendered-page visual inspection、renderer／shader build、host regression、SPIR-V validation、APK audit、install 或 Android 實機測試。
- 嘗試讀取 GitHub rendered Markdown page 時，該讀取端點無法存取；因此沒有宣稱 production MathJax render PASS。
- tests/compile.log 與 tests/debug.log 已按 WORK_PROMPT 閱讀，但沒有修改。它們對應舊 revision 134eebb12b730ae1beeea6195fc7ea92ed62992e 的歷史 build/device 記錄，不是本輪測試證據。debug log 包含 cleanup events，但無 SESSION_END marker；不能因此單獨推斷 crash，也不能推斷正常測試完成。
- 沒有目標褲襪的複數介電張量、光譜吸收、纖維截面、filament count／DPF、紗線 packing／方向分布、loop geometry、伸長狀態及偏振／角度解析 BRDF／BTDF 實測。因此文件仍是可檢驗的研究模型及 calibration plan，沒有虛構任何目標褲襪 material coefficient。
- docs/HOSIERY_PHY_MECH_MODEL.md 與 silk.html 僅讀取核對；均未修改。source、shader、assets、build、tests 也均未修改。
