# LAST_WORK_REPORT

工作日期：2026-12-18（Asia/Taipei）
Repository／branch：einekuhmachtmuh/silk／native-d3d12-rtx4060-dev
Base commit：b230af24d02e87c7036678472af86cf5beccd447
Guide creation commit：486f7aab05c396b776368802c014369baa1ed192
Guide source-list follow-up commit：30a7dbd99dff32e1f8624e268b61b73e14ff9ed0

## 1. 本次工作範圍

- 完整讀取本檔原有工作報告，再檢查 docs/SILK_REF.md、docs/NAMING_CONVENTIONS.md、docs/GITHUB_MARKDOWN_LATEX_RULES.txt、docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、scripts/build.sh、Makefile 與 src/renderer.c。
- 比照 native-d3d11-dev/docs/D3D_11_1_OPT_GUIDE 的純文字分組、項目化風險說明及末尾來源清單，建立 docs/D3D_12_RTX4060_OPT_GUIDE（無副檔名）。
- 完整覆寫本 docs/LAST_WORK_REPORT.md；本次只變更上述兩份文件，沒有修改 C、HLSL、測試程式、build script、Makefile 或 runtime log。

## 2. 新增指南範圍

指南包含：
- Feature Level／Shader Model／optional capability 的執行期查詢與支援邊界。
- Command allocator／command list、CPU 多執行緒、Direct／Compute／Copy queue、fence 與跨 queue synchronization。
- Resource state、transition／UAV／aliasing／split barriers 與 Enhanced Barriers。
- DEFAULT／UPLOAD／READBACK heap、suballocation、copy footprint、residency 與 video-memory budget。
- Descriptor heap／descriptor lifetime、root signature、resource binding、PSO／DXIL／DXC 與 Pipeline Library。
- HLSL 浮點語意、precision、register pressure、loop unrolling、branch divergence、interpolants、texture sampling。
- Compute group、Wave Operations、groupshared、barrier、atomic、raster／depth／blend、texture／yarn shadow、swapchain／Present 及 PIX／GPU validation。
- Optional hardware feature 的導入門檻與本專案建議實作順序。

## 3. 與本分支及 silk.html 的對應

- 本分支目前 Renderer 已建立 NVIDIA device、Direct queue、雙 buffer flip-discard swapchain、RTV、command allocator／list 與 fence；frame path 目前仍以 backbuffer transition、clear、Present 為主。尚未完成 graphics／compute PSO、root signature、shader、mesh、texture upload、simulation 或 draw calls。指南明確把尚未實作的項目列為後續候選，沒有把規劃寫成現況。
- 依 SILK_REF 的 CPU／GPU 分工與固定 substep dependency，指南要求保留 stocking update → contact deposit → skirt update 的順序；將獨立初始化工作與 GPU-owned simulation state 分開，避免每 frame 全量 readback。
- 依材質與 render reference，指南保留 120D 近距離 knit detail、透明絲襪 draw order／雙面 pass 與 intact yarn shadow；排除 tear／hole 不作為刪除完整 yarn shadow 的理由。
- D3D12 的 DXIL、DXC build-time compilation 與執行期 sibling shader/ 路徑，沒有沿用 D3D11 branch 的 DXBC／SM5 .cso。
- Feature Level 不作為效能指標；FL12_2／SM6.5 及 optional features 均要求 runtime query。Microsoft Hardware Feature Levels 頁面的能力表列示範圍到 12_1，指南沒有用該頁單獨推定 FL12_2 的全部能力。
- 按官方記憶體預算 API 說明，指南已補列 IDXGIAdapter3::QueryVideoMemoryInfo 與 DXGI_QUERY_VIDEO_MEMORY_INFO 的直接 Microsoft Learn 來源。

## 4. 來源與研究

- Microsoft Learn 官方文件按頁面標題核對；未標示個人作者的頁面記為未標示個人作者，發布者列為 Microsoft Learn。文件引用的是 API／HLSL 功能描述，沒有複製長段原文。
- 收錄三篇 peer-reviewed graphics shader／compiler 相關研究：Crawford 與 O'Boyle（ISPASS 2018）、You 與 Chen（ACM TECS 2016）、He、Foley 與 Fatahalian（ACM TOG／SIGGRAPH 2016），並附 DOI。
- 已明確說明上述研究屬 graphics shader／compiler 層級，不是 HLSL language specification，也不構成 RTX 4060／DXC 的最佳參數保證。實際語意仍以 Microsoft 文件為準，效能需在目標硬體量測。

## 5. 驗證結果與限制

- 新指南建立後已由 GitHub 讀回；核對標題、文件尾段、文件大小及來源清單。指南目前為 35,666 characters、339 lines；blob SHA：fa75a5668332e9bbaaeea54137163a32aa27388f。
- 新檔路徑：docs/D3D_12_RTX4060_OPT_GUIDE；無副檔名，純文字。
- 本次是 docs-only 工作，沒有執行 scripts/build.sh、人工啟動 executable、GPU benchmark 或 PIX capture；沒有產生新 tests/debug.log，也沒有修改既有 tests/debug.log。不得把文件建立成功解讀成 build、runtime、visual-equivalence 或效能驗收成功。
- 文件中的 optimization items 是索引與候選條件，不是宣稱已採用或已驗證的專案實作。

## 6. 後續建議

先完成並記錄 FL12_2／SM6.5／optional capability report；再建立 resource-state tracking、per-frame allocator／fence、descriptor／upload lifetime 與 DXC／PSO pipeline。之後依 SILK_REF／IMPLEMENT_PLAN 的 dependency order 建構 compute／graphics passes，以 CPU oracle、PIX GPU timing 及畫面對照逐項驗證。未經目標 RTX 4060 實測的 shader／queue／barrier 微優化，不應標示為已確認提升。
