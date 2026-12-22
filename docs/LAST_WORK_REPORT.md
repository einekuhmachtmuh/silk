# 本輪工作報告（2026-12-22）

## 範圍

依使用者要求，本輪只進行參考文件的深入複核與整理，不作任何程式實作修改。再次閱讀 `docs/WORK_PROMPT.txt`，並核對目標文件、專案設計文件、legacy reference、CPU source、renderer、目前／歷史 HLSL、texture/resource ownership 及既有測試紀錄。

## 產出

- 更新 [ `docs/TIGHTS_SHADER_TO_REAL.md` ](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/TIGHTS_SHADER_TO_REAL.md)，由概念性物理分析補強成可供後續程式實作的 reference specification。
- 文件清楚區分 release1 pre-fix historical snapshot 與目前 `native-d3d11-dev` shader；歷史部分逐項記錄 `silkHash`、`silkNoise`、`silkBell`、`silkKnitDetail`、四通道 knit／filament／slub／wale／rib、stretch-alpha retention 及 color contribution。
- 目前 HLSL 部分記錄 `hosiery_vs_main`、`silkBand`、`silkKnitMicrostructure`、`silkAnisotropicLambda`、`silkAnisotropicGGX`、`hosiery_ps_main`、`hosiery_shadow_vs_main`、`hosiery_shadow_ps_main`、hem／seat helpers 的輸入、輸出、公式、物理意義及限制；另補足 tangent W/T frame 的導數建構和 rest-wale blending。
- CPU 部分補足 geometry chart、leg/rise patch selection、rise stitch-graph BFS、patch weights、stretch scalar 的具體計算、drag target、solver velocity/position integration、collision/reconciliation、release settling、derived-data update。
- GPU／resource 部分明列 per-vertex streams、HOSIERY PS SRV、edge profile、skin maps、per-leg shadow coverage/depth targets 的尺寸、格式、owner 和讀寫用途。
- 新增材料資料 schema、單位與 provenance status、120D 換算、knit unit-cell/yarn graph、triangle+barycentric binding、parallel-transport frame、yarn tube 更新、shell/yarn mechanics 候選、optical compositing、階段化資料流程、ownership 與驗收矩陣。
- 研究引用保留 8 篇期刊研究，列作者、原題名、中文暫譯、年份、期刊卷頁、DOI 和 publisher/source URL；另列期刊 peer-review policies 的來源 URL。沒有使用逐字非中文引文。

## 主要結論與限制

Release1 的 filament lane、slub、wale、knit、rib 都是 UV procedural scalar signals，沒有建立 filament 的 3D path、cross-section、silhouette/parallax、self-occlusion 或 fiber-level scattering；這是它容易呈現為表面裝飾的模型層級原因之一，但單張 screenshot 不能唯一識別所有畫面 artifact 的根因。

目前 branch 的 `silkKnitMicrostructure` 仍是 diffuse surface modulation；目前 anisotropic GGX 使用 fabric W/T tangent frame，不是 filament tangent；stretch 不再驅動 hosiery surface alpha，但仍用於 tangent-frame relaxation，且另一條 `hosiery_shadow.hlsl` 仍將 stretch 映射成 skin-side shadow coverage proxy。這些數量均不是已測量的目標商品材料參數。

120D 只決定 yarn linear density（120 g/9000 m）；不能單獨推出 yarn/fiber diameter、filament count、cross-section、porosity、reflectance 或 transmittance。目標商品所需的 yarn construction、filament microscopy、course/wale/stitch dimensions、mechanical curves 與 optical measurements 仍未取得，因此文內候選值沒有宣稱已校準或已作最終模型選擇。

## 變更與驗證界線

- 本輪修改的 repository files 僅為 `docs/TIGHTS_SHADER_TO_REAL.md`、`docs/WORK_STATUS.md`、`docs/LAST_WORK_REPORT.md`。
- 沒有修改 C/HLSL、shader source、textures、renderer、build scripts、tests、test logs、runtime settings 或 material constants。
- 讀取了既有 `tests/compile.log`（238 lines）與 `tests/debug.log`（155 lines）；沒有重跑 build、shader compile、unit tests、runtime、GPU capture 或 image A/B。故本輪沒有新的 build/test/runtime PASS 可報告。
- 文件完成 GitHub read-back 和公式／引用／來源連結格式檢查；文件中所列演算法及資料契約是後續實作規格，不代表已完成程式或產品實物校準。