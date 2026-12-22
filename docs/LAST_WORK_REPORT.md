# 本輪工作報告（2026-12-22）

## 範圍

依使用者要求，本輪只做深入討論用研究文件，不作任何實作修改。已閱讀 `docs/WORK_PROMPT.txt`、`docs/LAST_WORK_REPORT.md`、`docs/WORK_STATUS.md`、`tests/debug.log`、`tests/compile.log`，再參照 `IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`、`SILK_REF.md`、`HOSIERY_PHYSICS_ROADMAP.md`、`HOSIERY_DENIER_AND_RENDERING.md` 與 historical HLSL snapshot。

## 產出

- 新增 [`docs/TIGHTS_SHADER_TO_REAL.md`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/docs/TIGHTS_SHADER_TO_REAL.md)。
- 新文件逐函式整理 release1 pre-fix snapshot 的 `hosiery_vs_main`、`silkBand`、`silkHash`、`silkNoise`、`silkKnitDetail`、hem／seat helpers、tangent frame、`silkAnisotropicLambda`、`silkAnisotropicGGX`、`hosiery_ps_main`，以及 CPU geometry／solver／renderer upload／shadow pass 的資料流。
- 明列 `textures/skin_photo.png`、`textures/skin_dermis.jpg`、`textures/skin_grain.png`、192×1 `edgeShadowTexture`、每腿 1024×1024 yarn-shadow depth／coverage targets 的用途；確認 HOSIERY PS 沒有外部 hosiery bitmap texture，舊 knit／filament 細節是 UV procedural surface shading。
- 對照 peer-reviewed hosiery geometry／reflectance、knit goniophotometry、knitted fabric mechanics 與 textile fiber scattering 研究，說明 legacy formulas 的物理意義、優點、模型邊界及未量測參數。

## 主要研究判斷

舊 shader 沒有建立單根 filament 的三維位置、截面、曲率、遮蔽或 fiber-level scattering；Gaussian filament lane 與 knit/slub/wale/rib 都是 UV 上的 surface signals。故即使它們在畫面中形成可見細線，仍容易像貼在表面的裝飾。這是模型層級的限制，不應只靠提高 color amplitude 解決。

另將 release1 periodic color pattern、release2 stretch-derived patch alpha、後續 microstructure reintroduction/removal 分開追蹤，避免混淆 commits。`stretch` 是 solver-derived scalar，並非實測 biaxial strain、stress 或 pore ratio；120D 是 yarn linear density，不能單獨推出 filament diameter／count 或 optical constants。

## 變更與驗證界線

- 本輪只新增 `docs/TIGHTS_SHADER_TO_REAL.md`，並更新 `WORK_STATUS.md`、覆寫本報告。未修改 C/HLSL、shader、textures、renderer、build scripts、測試 logs 或參數。
- 文件 commit：`783aa20c29a9705383ecc19b8453091ff1fc6e32`；公式校正 commit：`0faf109c664b2ec3213b3473d16bfb33e09698c7`。
- 已 read-back 確認研究文件與工作狀態更新。
- `tests/compile.log`（238 lines）記錄 Debug／Release compile、SM5.0 shader compilation、package／PE audit；`tests/debug.log`（155 lines）記錄 FL 11_1 runtime、1065 frames 與 GPU scene/yarn-shadow metrics。本輪為文件工作，沒有重新執行 build／regression／runtime，也沒有更動這兩份人工紀錄。
- 沒有目標 120D 實物的 yarn construction、filament microscopy、course/wale/stitch measurements、spectral reflectance/transmittance 或 BRDF/BCSDF。故新文件是 source-to-science analysis，不是物理校準，也沒有宣稱已選定或實作新的 fiber model。

## 來源

學術著作的作者、標題、期刊、卷頁與 DOI／來源 URL 列於 `TIGHTS_SHADER_TO_REAL.md` §9；repository source anchors 列於 §10。非中文標題均附中文暫譯。本文以可核實摘要與書目資料轉述，沒有未核實的逐字引文。