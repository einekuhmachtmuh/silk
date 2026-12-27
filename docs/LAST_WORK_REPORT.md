# Last Work Report

日期：2026-12-27
Repository：einekuhmachtmuh/silk
目標文件 branch：main
規則與工作紀錄 branch：native-armv8-dev

## 1. 工作範圍

依 `native-armv8-dev/docs/WORK_PROMPT.txt` 重新檢查 `main/docs/HOSIERY_PHY_MECH_MODEL.md` 的 Markdown／LaTeX 問題；調查使用者提供的 `docs/Latex_form_error1.png` 與 `docs/md_form_error1.png`；撤回上一輪加入 `docs/GITHUB_MARKDOWN_LATEX_RULES.txt` 的冗長通則，並以已核實的解析邊界建立精簡規則。

依既有 branch policy，mechanics model 留在 main；規則檔與工作紀錄留在 native-armv8-dev。

## 2. 讀取的專案依據

- `docs/WORK_PROMPT.txt`：blob `bd5e9bbde0ed3d4c3cac402145f98a5948e7f345`。
- 原 `docs/LAST_WORK_REPORT.md`：blob `f3b226ae602d7f2f10bc614081eb817badbce617`；原 `docs/android/WORK_STATUS.md`：blob `3de0e78f484caed1b95ae793f2267673965cb8f7`。
- `tests/compile.log`：78 行，blob `5d4fff7b5ac2ded5fa62b71dc6ed691e08f9ce9a`；`tests/debug.log`：429 行，blob `6d965c3c69b802045a7b2c2b39706035886f2974`。兩者均記錄舊 source revision `134eebb12b730ae1beeea6195fc7ea92ed62992e`，不是本輪 Markdown 驗證資料。
- 對照 `docs/android/HOSIERY_PHYSICS_ROADMAP.md`（blob `81d3da94bcb1f0fcf5668e6eb2ff9f8062dcdbc2`）、`docs/android/HOSIERY_DENIER_AND_RENDERING.md`（blob `3e8249fe183352525fc939a06ce44c44d60c253e`）、`docs/HOSIERY_PHY_OPTICS_MODEL.md`（blob `81d84cd65fe87c77b5383a0703355ee39398c7d2`）及 `silk.html`（blob `a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`）。

## 3. 根因與規範核實

### 3.1 CJK 粗體失效

GFM spec v0.29-gfm §6.4 定義 right-flanking delimiter run；`**` 要作為 strong-emphasis closing delimiter，必須符合該條件。原始 `**材料層：**以` 中，`**` 前的 `：` 為 Unicode punctuation，後面的 `以` 為非空白、非標點的 CJK letter，因此該 delimiter 不能關閉 strong emphasis。其他同型標籤也有相同問題。

以 Unicode Character Database 核對：`：` U+FF1A category `Po`；`以` U+4EE5 與 `目` U+76EE category `Lo`。因此使用者對此根因的解釋成立。

### 3.2 公式被解析成 Markdown link

GFM spec §6.6 定義 inline link 為 link text 後面立即接 `(`。原式 `DE_m[\boldsymbol{\chi}](\boldsymbol{\eta})` 中的 `[...](` 符合該模式；link text 與 destination 因而會吃掉原本想交給數學渲染器的方括號及函數參數。截圖所見方括號／括號消失、公式退回 source-like rendering，與此原因吻合。

使用者提出的 `\left[...\right](...)` 仍保留原始 `](`，所以不是安全修法。`\lbrack...\rbrack(...)` 或在 `]` 與 `(` 間插入空白才會解除 Markdown link pattern。

### 3.3 核對來源

1. John MacFarlane, *CommonMark Spec*, version 0.31.2 (2024-01-28), §§6.2–6.3: https://spec.commonmark.org/0.31.2/
2. GitHub, *GitHub Flavored Markdown Spec*, version 0.29-gfm (2019-04-06), §§6.4、6.6: https://github.github.com/gfm/
3. GitHub Docs, *Writing mathematical expressions*（頁面未署個人作者）: https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/writing-mathematical-expressions
4. *LaTeX2e: An unofficial reference manual*, June 2026（未署名；文件明示非官方且未經 LaTeX maintainers review）, §16.6: https://ctan.math.illinois.edu/info/latex2e-help-texinfo/latex2e.html#spacing-in-math-mode

## 4. 修正內容

### 4.1 main model

- 15 個 CJK／英文標籤的粗體標點移出強調範圍，例如 `**材料層：**以` → `**材料層**：以`。除截圖中的 6 個項目外，同時修正 §6 中 Swept radial profiles、Capsule／ellipsoid chain、Low-resolution body triangle mesh、Signed-distance field、Simulation mesh、Render mesh、Collision mesh、Microgeometry、LOD 等 9 個同型項目。
- 修正 15 個在數學式內使用 `](...)` 的導數／方向導數 notation，改成 `] (...)`，例如 `DE_m[\boldsymbol{\chi}] (\boldsymbol{\eta})`。LaTeX math mode 忽略一般 source whitespace，因此不改變公式的排版間距；該 whitespace 只用來阻止 Markdown inline-link recognition。
- 沒有把 `$$...$$` 改為 math fence；維持本專案既有單行 display-math 規則及原分段。

### 4.2 rules

- 完整移除上一輪新增的長篇「raw/source view、preview、清單空行、一般局部公式除錯」規則；它們沒有處理本次的真實根因，且增加冗餘。
- 以兩條精簡規則取代：CJK punctuation 與 strong-emphasis closing delimiter；數學內容中 `[...](` 與 GFM inline-link 衝突。指出 `\left[...\right](...)` 仍不安全。

## 5. Parser regression 與文件靜態檢查

- 使用 Pandoc 3.1.11.1 GFM parser 建立 regression fixture。原始 `**材料層：**以` 不形成 strong element；修正的 `**材料層**：以` 產生 `<strong>材料層</strong>`。同一 fixture 包含全部 15 個修正標籤，均正常產生 strong element。
- GFM parser 將 `D[\chi](\eta)` 解析為 hyperlink；`D[\chi] (\eta)` 不再解析成 link。使用 `gfm+tex_math_dollars` 渲染 `$$D[\boldsymbol{\chi}] (\boldsymbol{\eta})=0.$$`，TeX Math output 保留 bracket/function-argument 結構；空格不改變公式顯示。
- GitHub API 回讀最終 model：384 行；H1/H2/H3/H4 = 1/10/18/1；33 個 display-math 全部單行、前後留空行；inline-math delimiter 240 組開／240 組閉；15 個安全的 `] (`；公式內無剩餘 `](`；沒有仍不符合 right-flanking 的 `**` closing；18 個 HTTPS Markdown links；12 行三欄 table；無 fenced code、tab 或 `\operatorname`。
- `HOSIERY_PHY_OPTICS_MODEL.md` 與 `../silk.html` 兩個相對連結的 target 仍存在。原本的研究引用、表格結構、標題階層及 10 個 H2 主章節沒有改動。

## 6. 最終提交與 diff

- main 最終 commit：`02f8d183848e1c6c7b46271320a0cad42d4a7c17`；blob：`2a242ad9b4cfadce46eaf7e9b6e39bbcc8403bfc`。與本輪起始 `93f0594ac2cc967059ecea91b5dfd7469259492e` 比較，唯一變更檔案為 `docs/HOSIERY_PHY_MECH_MODEL.md`，26 additions／26 deletions。
- native-armv8-dev rules commit：`a745cfcb09806bfbedf006c9744bc71d2dea9e71`；blob：`8192623cc34f3ade743a52ab571293140bd4ad75`。與上一輪 report commit `56539a701056cc65d5721c75f6bc14e919b5b912` 比較，唯一變更檔案為 `docs/GITHUB_MARKDOWN_LATEX_RULES.txt`，6 additions／24 deletions。
- 本輪 `WORK_STATUS.md` 新增 §87；本報告完整覆寫。

## 7. 未完成與限制

- GitHub connector 可讀取目前 Markdown source，但沒有提供可視作 browser rendered HTML 的結果；故不能宣稱已完成 GitHub production renderer 的 live visual verification。Pandoc GFM regression 驗證 CommonMark/GFM parsing semantics，不等同 GitHub production rendering。
- 未執行 Android build、host regression suite、SPIR-V validation、APK audit、APK install 或實機測試；本輪只修改 Markdown model 與 Markdown/LaTeX rules。
- `compile.log` 與 `debug.log` 均未修改，舊紀錄不作為本輪測試通過證據。沒有修改 C/GLSL source、shader、renderer、simulation、build scripts、test files、runtime assets、`silk.html` 或 binary reference files。
