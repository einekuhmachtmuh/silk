# LAST_WORK_REPORT

工作日期：2026-12-16（Asia/Taipei）
目標 repository／branch：einekuhmachtmuh/silk／native-d3d12-rtx4060-dev

## 1. 本次工作範圍與結論

本次完成一個可重複驗證的工作單位：為目標分支建立 Windows MSYS2 UCRT64 CI，實際編譯／連結目前 D3D12 bootstrap，依 CI 暴露的兩項 MinGW-w64 編譯問題修正 source，並同步更新計畫、實作細節與工作狀態文件。

已通過：最新 workflow revision 的 Windows UCRT64 build、link、MinGW／MSYS2 runtime DLL import check、portable package layout check 與 artifact upload。GitHub Actions run 49728898504（run #789）所有步驟均成功。

尚未通過／尚未執行：沒有在 MSYS2 外實際啟動 GUI executable；沒有 RTX 4060 Windows 主機，因此沒有真實 adapter selection、D3D12 device creation、Feature Level 12_2、Shader Model 6.5、畫面正確性或效能數據。CI 通過不可解讀為 D3D12 runtime 或 GPU 驗收通過。

## 2. 工作前文件與分支檢查

工作開始前先讀取原有 docs/LAST_WORK_REPORT.md，並核對：

- docs/IMPLEMENT_PLAN.md
- docs/IMPLEMENT_DETAIL.md
- docs/SILK_REF.md
- docs/TEMP_WORK_STATUS.txt
- docs/NAMING_CONVENTIONS.md
- docs/GITHUB_MARKDOWN_LATEX_RULES.txt
- scripts/build.sh、Makefile 與目前 src/ 實作

目標分支原本只有 Win32／D3D12 啟動及 clear／Present 骨架、UCRT64 build script 和 Makefile；沒有場景、HLSL／DXIL、geometry、texture asset、stocking simulation、skirt simulation、Picking 或 CI。沒有把 D3D11 foundation 的 renderer 或 shader 當成目標分支既有成果。

## 3. silk.html 流程閱讀與語意約束

依 SILK_REF.md 定位，閱讀 silk.html 的入口 UI 與 application-owned implementation（約第 38,342–43,937 行）。Three.js r174 第三方 bundle（約第 1,401–38,341 行）作為外部函式庫，不把它誤認為專案自有演算法；本次沒有逐行審計該第三方 bundle。

核對的主要資料與更新流程：

1. 幾何／材質建立：由 shape-preserving Hermite profile 形成身體與腿部表面；絲襪腿部網格使用固定規則 grid（HTML 的 128 × 140），有獨立 UV chart、縫合 seam 與 rise chart。絲襪的紋理／針織 shading 並非單純一張平面顏色貼圖。
2. Rise topology：透過跨 UV chart 的 shared stitch identity／adjacency 建立連續 patch。Rise pull 必須保留代表節點、複本同步與上邊界的 traversal 語意。
3. 互動拉扯：從當前可見表面求 ray／triangle hit，保留 triangle、UV、barycentric 等 anchor 資訊，再建立局部 regular patch 或 rise patch；物理更新會處理自身腿與對側腿等 collider。
4. Strain descriptor：HTML 的 regular-patch updateMeshStrain 使用 tangent-frame area ratio、axial ratio、load weight；rise patch 有獨立的 extension/load 規則。D3D12 不可只因較簡單就以單一 stretch ratio 取代，除非逐點與畫面驗證同等。
5. Skirt dependency：每個 1/90 s fixed substep 先清除 dressHull contact，再執行 stocking physics／碰撞與實際移動節點的 contact deposit，之後才執行 skirt drape step。所有 substeps 結束後才 flush skirt mesh，然後更新 skin／strain／normal／yarn shadow 等 render data。此更新次序是跨系統 correctness 條件。
6. Skirt solver：原始流程採 fixed-step Verlet 與有序 PBD constraint projection。若在 GPU 平行化，必須維持共享端點 constraint 的依賴順序；不能默默換成 Jacobi snapshot solver。
7. 相機與輸入：原 HTML 的右鍵操作是 orbit，pitch 也有限制；這兩點與本專案要求不同。本專案要求右鍵沿 camera screen-right／screen-up 平移，yaw／pitch 應盡可能自由，因此應遵從本專案要求而非照搬原始 handler。
8. 範圍排除：不實作背景音樂／音效、手模型、撕裂／破洞／修補與設定列表。材質固定墨黑 120D，彈性與短裙採指定預設，不新增使用者選項。

這次沒有新增任何 scene 或 shader，以上內容用來界定後續實作的語意和測試基準，而非宣稱目前 D3D12 已具備上述功能。

## 4. native-d3d11-foundation 參考實作比較

閱讀並抽查 foundation 的 geometry、stitch、skirt、picking、scene、worker pool、renderer draw 與 HLSL。參考分支對規劃有價值，但存在需修正的語意落差，不能不經核實照搬：

- CPU startup workers：src/jobs.c 使用 bounded queue（128 jobs）、最多 8 workers，預設以 processor count 減一；src/scene.c 將 body 與 hosiery geometry build 分成兩個工作並行，完成後才建 briefs／skirt 等資料。這是場景建立的 CPU 平行化，不代表 runtime simulation 自動獲益，也不構成固定使用 8 個 worker 的理由。
- Rise BFS：src/stitch.c 對超過 rise 上界的 node 設零權重，但仍繼續走訪其 adjacency；HTML 在上界停止該 node 的 traversal。若照搬會擴張錯誤的 patch 範圍。
- Skirt contact 與更新順序：src/main.c 在呼叫 silk_renderer_draw 前呼叫 silk_skirt_update，而 stocking compute dispatch 發生在 renderer draw 內；因此 skirt 在 stocking update 前執行。參考 skirt code 每個 step 只沿 origin-target segment 取五個 contact samples。HTML 要求每個 fixed substep 由 stocking update 產生實際 moved-node contacts，再由 skirt 消費。
- Picking：src/renderer_pick.c 線性掃描 CPU triangles；絲襪 triangle 使用 particle.rest 而不是變形後的 live GPU positions，最後選最大 barycentric 權重的角點作為 particle anchor。這不等價於以 live surface hit 並保存完整 barycentric anchor。
- Strain：shaders/stocking.hlsl 以 max(stretch_u, stretch_v) 作 elongation；HTML regular patch 使用 tangent-frame area ratio、axial ratio 與 load-weighted response，rise patch 亦有自己的規則。
- Geometry finite difference：foundation tights support 的 angular／height finite-difference step 都是 .002f；本專案的 HTML-derived plan 要求 angular .002、vertical .001，不可混為同一參數。
- GPU correction／barrier：D3D11 cloth renderer 有 ping-pong dispatch，特定條件下做三輪 face/projection correction；HLSL group barrier 只處理 thread group 內同步，不可當成跨 thread groups 的 global barrier。
- Shader format：foundation .cso 是 D3D11／DXBC，不能直接作為 D3D12 DXIL。目標分支需建立 build-time DXC pipeline、DXIL validation、reflection 與 C/HLSL ABI check。

這些差異已記錄於 docs/IMPLEMENT_PLAN.md 的 correctness comparison 與 D3D12 execution architecture，以及 docs/IMPLEMENT_DETAIL.md §20.5。本次沒有把 D3D11 renderer／HLSL／DXBC 搬到目標分支。

## 5. 本次程式與 CI 修改

### 5.1 新增 Windows UCRT64 CI

新增 .github/workflows/windows-ucrt.yml：

- 使用 windows-latest 與 msys2/setup-msys2@v2，建立 MSYS2 UCRT64，安裝 GCC、binutils、make。
- 執行 bash -n scripts/build.sh。
- 執行 bash scripts/build.sh release。
- 執行 bash scripts/build.sh verify，透過 MinGW objdump 檢查 imported DLL。
- 檢查 dist/silk_native.exe 非空，且 executable sibling 的 shader/、textures/ 存在。
- 將 dist/ 上傳為 Actions artifact。
- Push／pull_request 僅在 workflow、Makefile、build script、src/** 變更時觸發；branch-scoped concurrency 會取消過時 run，避免文件提交重複啟動 Windows build。Token 權限只有 contents: read。

### 5.2 由實際 CI 找出的兩項 MinGW 編譯問題

1. 重複 preprocessor definitions：初次 run 49728320031 在 -Werror 下因 Makefile CPPFLAGS 與 C source 都定義 COBJMACROS／WIN32_LEAN_AND_MEAN 而失敗。已從 Makefile CPPFLAGS 移除兩個重複 -D；仍由 source/header 在 Windows／D3D12 include 前定義。
2. Aggregate-return COM wrappers：第二次 run 49728538328 成功編譯 main.c，但在 renderer.c 呼叫 ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart 失敗。核對 MinGW-w64 upstream d3d12.h 後，確認 COBJMACROS 對 aggregate-return methods 需要 WIDL_C_INLINE_WRAPPERS 才會產生 static inline C wrappers。已在 src/main.c、src/renderer.c、src/renderer.h 的 Windows／D3D12 headers 前加入 define。這保留原有 C COM method call 形式，沒有改動 D3D12 resource ownership 或 renderer call order。

### 5.3 相關 commits

- CI 首次建立：eeaf44483c496544a92311515b96dc21d0e9f883
- Makefile 去除重複 macros：736d687e541edf4f5c7f038b3e3fb74240fddc06
- src/main.c 啟用 WIDL inline wrappers：3ccc354dcb31ebca3b6e229c7d3933fb92792c2d
- src/renderer.c 啟用 WIDL inline wrappers：d1c6f3ccd2ab201d10aa0d010e6a27cc8617c1f1
- src/renderer.h 啟用 WIDL inline wrappers：80c1705a950a03ee7d59956e7509054f33bb26ad
- CI path filter／concurrency：abc7c26e5ce82231bfda88af1bddc58390e46a1f

## 6. 實際 CI 結果

最新 workflow revision commit abc7c26e5ce82231bfda88af1bddc58390e46a1f 對應 GitHub Actions run：

https://github.com/einekuhmachtmuh/silk/actions/runs/49728898504

Run #789、job build 的所有 steps 均為 success，包含 MSYS2 setup、shell syntax、compile、link、DLL import check、package layout 與 artifact upload。

Build log 明確執行：

- 編譯 src/main.c 與 src/renderer.c，旗標包含 C11、O3、Wall、Wextra、Werror。
- 以 -ld3d12 -ldxgi -lole32 -luser32 -lgdi32 -lkernel32 -ldxguid -luuid 連結 build/silk_native.exe。
- objdump 檢查 imported DLL；包含 d3d12.dll、dxgi.dll、Windows system DLL 與 Windows UCRT API-set。log 顯示 No MinGW/MSYS2 runtime DLL imports detected.
- 檢查 dist/silk_native.exe、dist/shader/、dist/textures/ 存在。

Artifact：

- Name：silk-native-d3d12-ucrt64
- ID：16966538430
- Size：31,498 bytes
- SHA-256：044a72b7ef71755a4278d21aa556bee5e77ace79bc9fffc3caf4720c4c1eca96

本次 package 的 shader/ 與 textures/ 只是存在的空目錄，沒有預編譯 DXIL 或貼圖。DLL import check 只排除 MinGW／MSYS2 runtime，不代表 executable 沒有 Windows system dependencies；D3D12、DXGI、Windows API 與 UCRT API-set 仍由 Windows 提供。

## 7. 文件更新

- docs/IMPLEMENT_PLAN.md：把 UCRT64 build gate 標記為已通過；另保留 MSYS2 外啟動與 RTX 4060 device gate 為未完成。§10 記錄兩次編譯失敗、根因、修正與最終 CI 結果。
- docs/IMPLEMENT_DETAIL.md：更新 §20.1 source ownership／MinGW wrapper、§20.3 未驗證風險、§20.4 UCRT64 CI contract，並新增 §20.5 D3D11 reference audit，包含具體 source blob SHA 與不可照搬的 correctness gaps。
- docs/TEMP_WORK_STATUS.txt：依每個小工作單位追加純文字狀態，記錄 commits、CI run、兩次失敗根因、source comparison 與待驗證 gate。
- 本文件：完整取代舊版 docs/LAST_WORK_REPORT.md。

## 8. 未完成項目與下一步

目前 D3D12 target branch 仍是 clear-only bootstrap，尚未新增：

- DXC build integration、預編譯 DXIL、root signature、PSO、reflection／C-HLSL ABI checks。
- Body／leg／brief／tights／skirt geometry 與 scene resources。
- 120D 黑色絲襪 shader、knit yarn／anisotropy、skin contact、完整 tights shadow。
- Stocking particle simulation、rise stitch、雙腿 collision、strain、contact hull deposit。
- Skirt Verlet／有序 PBD、waistband／hem rendering。
- Live-surface Picking、mouse pull、RMB camera-axis pan、free yaw/pitch。
- GPU timestamp、DRED、PIX capture、automated geometry／simulation regression tests 與效能 benchmark。

建議下一個實作 gate：

1. 在 Windows 目標機解壓 CI artifact，離開 MSYS2 terminal 直接啟動，確認 executable-adjacent directories 與錯誤訊息。
2. 在 RTX 4060 主機確認實際選中的 DXGI adapter、driver、Feature Level 12_2、Shader Model 6.5，並保留 D3D12 device initialization log。
3. 通過後建立 DXC／DXIL build pipeline 與 C/HLSL ABI validation，再建 canonical HTML fixtures。
4. 按 HTML dependency graph 建立 D3D12 scene／geometry，再逐項實作 shader、GPU simulation、Picking 與相機控制；每個 fixed substep 保留 stocking → moved-node contact deposit → skirt 的順序。
5. 最後使用 PIX／GPU timestamps 及固定輸入測量 p50／p95／p99 frame time；未量測前不宣稱效能最大化。

## 9. 本次核對的 repository／技術來源

- Target branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d12-rtx4060-dev
- Canonical HTML：https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/silk.html
- D3D11 reference branch：https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-foundation
- Windows UCRT64 workflow：https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/.github/workflows/windows-ucrt.yml
- Final successful CI run：https://github.com/einekuhmachtmuh/silk/actions/runs/49728898504
- MinGW-w64 header source used to verify aggregate-return wrapper semantics：https://github.com/mingw-w64/mingw-w64/blob/6bbf64ca2c67b4571e8bd46024f6cdfe2f9c4875/mingw-w64-headers/include/d3d12.h

本報告刻意區分 source implementation、Windows CI 的 build/package 結果與尚未取得的 GUI／GPU runtime 結果；沒有把 D3D11 foundation 的能力算成本分支成果，也沒有虛構 RTX 4060 測試或效能數據。
