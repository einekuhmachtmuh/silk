# LAST WORK REPORT

Date: 2026-12-15
Branch: native-d3d11-foundation

## 1. 本次任務與基準

本次任務：依指定 branch 的程式碼執行流程，逐函式分析除 `tools/`、測試程式碼及 `silk.html` 以外的 native 實作，說明底層數學與 CPU/GPU 資料路徑，新增 `docs/IMPLEMENT_DETAIL.md`，並完整取代本報告。

- 工作開始時 branch HEAD（本次程式碼基準）：`b4aa55b0680a032ae6c854779bfd63121057b08d`。
- 本次最後文件 commit（IMPLEMENT_DETAIL）：`188ae63a6ab3044b6aa9347dcc65fb6b27511269`。
- IMPLEMENT_DETAIL blob：`52262d636823e1c2cfb98b42c01c1f763ed8db7c`。
- branch 在寫入本報告前的 HEAD：`188ae63a6ab3044b6aa9347dcc65fb6b27511269`。
- 工作開始前已讀取舊版 LAST_WORK_REPORT（blob `ac3d327db44cb3abcb0afeeb22fb1c5d64292325`）；本次覆寫時再次讀取舊檔，並非沿用舊報告內容。

程式碼分析固定在 `b4aa55b0680a032ae6c854779bfd63121057b08d`。後續 commit 只加入文件，沒有變更 C、HLSL 或 Makefile，因此文件描述的程式碼基準不變。

## 2. 閱讀與排除範圍

已讀取並核對：

- `docs/LAST_WORK_REPORT.md`：工作開始前及本次覆寫前的版本。
- `docs/NAMING_CONVENTIONS.md`：命名與 Allman style 約束。
- `docs/GITHUB_MARKDOWN_LATEX_RULES.txt`：GitHub inline LaTeX 格式，採用 `$` + 反引號 + LaTeX + 反引號 + `$`。
- `docs/SILK_REF.md`：用函式契約對照 native 已實作、替代實作與未找到的功能。
- 根目錄 `Makefile`。
- `src/` 中執行時相關 C/header，以及 `shaders/` 中的 HLSL；包括 main、Win32、scene/jobs、geometry、stitch、skirt、renderer/draw/pick、resources、wool、資料結構與介面 header。

明確排除且未讀取：

- `tools/`。
- 測試程式碼／`tests/`。
- `silk.html`。

本次範圍是指定 branch 的 native 實作，不是重新審查 HTML，也不是測試程式或工具程式分析。

## 3. 新增文件內容

新增 `docs/IMPLEMENT_DETAIL.md`，以 14 個主章節整理：

1. `WinMain` 啟動順序、scene build dependency 與每 frame 執行順序。
2. CPU/GPU 資料結構、固定網格尺寸、buffer ownership。
3. Win32 input、scene lifecycle、CPU job pool。
4. `geometry.c` 的曲面、profile/Hermite、arch correction、tights/rise、saddle、briefs、裙裝 hull、mesh build 與 normals。
5. `stitch.c` 的量化 identity、shared representative、CSR adjacency、BFS patch 與 shared face normals。
6. `skirt.c` 的 fixed-step Verlet-like integration、風場、constraints、PBD、collision、pin、panel separation、render-map、hem/waistband flush。
7. `renderer.c` 的 D3D11 resource construction、camera、orthographic projection、right/up pan、resize/destroy，以及 `renderer_pick.c` 的逐三角形 ray picking、barycentric mapping、drag target。
8. `renderer_draw.c` 的 GPU compute ping-pong、dispatch、dirty upload、draw order、Present。
9. `cloth_cs.hlsl` 的 patch weight、own/peer radial collision、face correction、rise stitch 與 particle update。
10. `stocking.hlsl`、`solid.hlsl`、`skirt.hlsl` 的逐函式材質／光照實作。
11. WIC skin texture loader、未啟用的 archived resource payload、CPU procedural wool generator。
12. 依 `SILK_REF.md` `14` 函式契約建立 native mapping 表，逐項標記有對應、部分替代、未見實作與定位。
13. 尚未被靜態分析證明的 runtime、視覺、數值等價與效能事項。
14. 固定至程式碼基準 commit 的 source index。

逐函式盤點亦補列 `silk_geometry_build_skirt_liners()`；此 helper 從 stocking 與 briefs rest triangles 建立 skirt liner field，不能只以 skirt hull 名稱概括。

## 4. 本次確認的重要實作事實與差異

### 4.1 執行順序與 CPU/GPU 邊界

- `WinMain` 每 frame 先呼叫 CPU `silk_skirt_update()`，再呼叫 `silk_renderer_draw()` 執行 GPU stocking compute 與 draw。
- Stocking particle state 在 GPU 使用兩組 structured buffers 做 SRV/UAV ping-pong；compute shader 每 group 64 threads。
- Skirt 是 CPU fixed-step solver，步長 1/90 秒；3,078 個 simulation nodes 映射至 21,349 個 render vertices。
- scene build 以 CPU worker pool 併行 body 與 stockings，最多 8 workers；這不是 D3D deferred-context 或 command-list multithreading。

### 4.2 Skirt contact 的替代實作

原始 frame order 中 CPU skirt update 發生於本 frame GPU stocking compute 之前。Native skirt contact field 因而以抓取點至 drag delta 的 5 個等距樣本近似沉積，而不是從本 substep 已更新的 GPU particle positions 逐點取得。這避免 GPU readback／同步，但不能視為原始 contact pipeline 的逐步等價實作。release settling 期間仍保持 stocking_active，但 stocking_held force 已停止。

### 4.3 Picking 與拖曳

- Picking 是 CPU Möller–Trumbore ray/triangle intersection，逐一掃描 body、briefs、hem-facing、skirt、stocking，未使用 BVH 或 GPU ID buffer。
- Stocking picking 使用 `SilkParticle.rest`，不是 GPU 當前 particle positions；拖動後的即時皺褶不會反映在下一次 stocking pick 的 triangle geometry。
- Hem-facing hit 會經 UV 與 barycentric mapping 對應回 skirt outer mesh。
- Stocking drag target 與 skirt drag delta 都以 pixel displacement 轉 camera basis/world displacement，再加 depth heuristic；沒有使用 ray-plane intersection。

### 4.4 Camera 與顯示

- 右鍵平移沿 camera right/up basis；符合專案指定的 camera-relative horizontal/vertical pan。
- yaw 累積不設週期限制，但 pitch 仍 clamp 在 ±0.58 rad；與「pitch 盡可能自由」的要求尚非完全一致。
- Stocking 用 alpha blend、LESS_EQUAL depth test、depth write disabled；draw order 固定，沒有依 yaw 動態排序左右腿透明繪製。
- 固定 shader denier 為 120；但 elongation 是 shader 由 across/up neighbor length ratio 即時求取，不是 reference 所列 strain state 的完整公式。

### 4.5 資源部署與錯誤處理

- 執行檔啟動時要求執行檔同目錄下有 `shader/` 與 `textures/`。
- Makefile 將 repo `shaders/` stage 成 runtime `shader/`；compute shader 從 `shader/cloth_cs.cso` 載入，其他 VS/PS 以 `D3DCompileFromFile` 編譯 HLSL。
- `src/resource.h` 是 archived Base64 payload；`resources.c` 的 decoder 在註解內，現行 skin maps 由 WIC 載入外部檔案。
- D3D/WIC 初始化有 HRESULT、compiler diagnostics 與錯誤訊息路徑；但 geometry 局部失敗回報、Win32 API 的 GetLastError 細節、全面 index/value validation 仍有缺口。
- Makefile 的 `CC=gcc` 與 static flags 不能證明實際採用 UCRT；需要實際 build/import inspection 才能確認獨立於 MSYS2 的部署條件。

## 5. 檔案變更

本次實際修改：

1. 新增 `docs/IMPLEMENT_DETAIL.md`。
2. 完整覆寫 `docs/LAST_WORK_REPORT.md`（本次本檔），沒有 append 舊報告。

本次未修改：

- 任何 C source/header。
- 任何 HLSL/shader source。
- `Makefile`。
- `docs/SILK_REF.md`。
- `docs/NAMING_CONVENTIONS.md`。
- `docs/GITHUB_MARKDOWN_LATEX_RULES.txt`。
- `tools/`、測試程式、assets 或 `silk.html`。

因沒有改動原始碼，所以不需要同步改寫以原始碼為依據的其他文件；`IMPLEMENT_DETAIL.md` 是新增的原始碼說明文件。後續若更動相關函式、資料布局、呼叫順序或 shader contract，必須同步更新它。

## 6. 文件檢查

已對最終 `IMPLEMENT_DETAIL.md` 回讀檢查：

- 600 lines。
- 14 個主章節，各只出現一次。
- 10 個 inline LaTeX expressions；20 個 dollar delimiters 成對。
- 每行 Markdown backtick 數量成對，沒有殘留 `` 臨時標記。
- `SILK_REF` mapping table 保留 28 個功能對照列。
- `renderer_pick.c` 位於 renderer 章節，`silk_geometry_build_skirt_liners()` 已列入 geometry 函式表。
- Source index 連結固定到 code baseline commit，避免 branch 往後移動後指向不同內容。

## 7. 未執行及不能宣稱完成的驗證

本次只作靜態程式碼閱讀和文件撰寫，沒有執行：

- MinGW UCRT build、Makefile verify/package。
- 單元測試、測試程式或 shadercheck。
- D3D11 runtime、GPU compute、frame capture。
- CPU/GPU profiler、GPU timestamp、benchmark。
- 以 reference 與 native 做逐 substep particle/velocity/contact/normal/render-vertex 數值比較。
- 多 yaw/pitch 角度的透明排序、120D coverage、貼圖近距離細節、skirt fabric/pile/hem shadow 視覺比對。

因此本次不能宣稱 build/test 通過、UCRT/獨立部署已驗證、runtime 效果等價或效能已最大化。IMPLEMENT_DETAIL 的結論是靜態 code-path analysis；任何理論上可能等價的替代 solver 或材質模型，仍需後續數值或畫面驗證。

## 8. 來源連結

- Branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- 程式碼基準 commit：https://github.com/einekuhmachtmuh/silk/commit/b4aa55b0680a032ae6c854779bfd63121057b08d
- IMPLEMENT_DETAIL：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/IMPLEMENT_DETAIL.md
- SILK_REF：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/SILK_REF.md
- NAMING_CONVENTIONS：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md
- GITHUB_MARKDOWN_LATEX_RULES：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/GITHUB_MARKDOWN_LATEX_RULES.txt
