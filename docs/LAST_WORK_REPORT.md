# LAST_WORK_REPORT

工作日期：2026-12-16  
分支：native-d3d12-rtx4060-dev  
本次工作：以 foundation 的 silk.html 作為 canonical baseline，覆蓋目標分支，深化 IMPLEMENT_PLAN／IMPLEMENT_DETAIL。

## 1. Canonical HTML

已將 native-d3d11-foundation 的 silk.html 直接複製覆蓋目標分支 silk.html。經重新取得兩個 branch 的完整檔案並比較內容與 blob SHA，結果完全相同：

- Blob SHA：3d303ec2fd11c47990f9ad715b72a2d09ec246ec
- 長度：1,935,711 字元
- 行數：43,937
- source／target 內容比較：identical=true

這是原始 Git blob 複製，不是重新格式化或重新產生 HTML。

## 2. 規劃文件

- docs/IMPLEMENT_PLAN.md：已重寫為侵略性最佳化計畫，305 行、17,791 字元。內容聚焦專案固定規格、canonical HTML 與 repository 現況、主要 HTML／Native 落差、D3D12 ownership／fixed-substep graph、合法平行化、RTX 4060 capability、shader／render correctness、resource lifetime、diagnostics、實作 phases 及驗收 Gate。
- docs/IMPLEMENT_DETAIL.md：由空白檔建立為函式級實作文件，694 行、37,319 字元。內容包括座標與時間狀態、HTML initial/frame flow、profile/Hermite、leg／rise／brief／skirt geometry、stitch topology、stocking spring／collision／strain、dressHull、Verlet/PBD、shader coverage、intact yarn shadow、Picking/barycentric/drag plane、RMB camera pan、D3D12 memory/dispatch、HTML-to-Native function index 及 test fixtures。
- 本次未修改 docs/SILK_REF.md；它本來就是以 native-d3d11-foundation 的 silk.html 為基準，現在目標分支 HTML 已與該基準完全相同。

## 3. 已閱讀及核對的實作

已閱讀 canonical silk.html 的應用程式流程與主要幾何、材質、physics、collider、skirt、camera、Picking、reflex、strain、shadow、animate 區域；另讀取 foundation 的下列 C/HLSL implementation：
- geometry.c、scene.c、stitch.c、skirt.c；
- renderer.c、renderer_draw.c、renderer_pick.c、renderer.h；
- win32_app.c、main.c、resources.c、wool.c、jobs.c、silk_types.h；
- cloth_cs.hlsl、stocking.hlsl、skirt.hlsl、solid.hlsl；
- scripts/build.sh、Makefile、.clang-format。

## 4. 已確認的重要 correctness 差異

1. **Substep ordering／dressHull contact**：HTML 在同一 1/90 s step 內 clear hull、更新 stocking physics、逐有效 node deposit，再執行 skirt step。Native 先執行 CPU skirt update，以 drag segment 上 5 個點近似 contact，之後 renderer draw 才 dispatch GPU stocking。這不是相同資料流。
2. **Strain descriptor**：HTML 普通 patch 以 tangent-frame area ratio、axial ratio、anchor load 組合；rise patch 以 adjacency edge extension 與 load weighting 組合。Native vertex shader 的 max(stretch_u,stretch_v) 不等價。
3. **Rise BFS boundary**：HTML node 到達 tightsTop-.012 時停止該節點後續 traversal；Native 目前只清除該 node weight，仍可能沿 adjacency 繼續擴張。
4. **Tights support finite differences**：HTML across tangent 使用 theta±.002，up tangent 使用 y±.001；Native 目前兩方向都採 .002。
5. **Picking**：HTML hit test 針對目前 render geometry，保留 nearest blocker、triangle、UV、barycentric。Native CPU picker 對 stocking 使用 particle.rest，並以最大 barycentric corner 選 particle，不能保證命中目前 GPU deform surface。
6. **Intact yarn shadow**：HTML 每腿有獨立 1024² yarn depth／coverage shadow，即使無 tear 仍輸出 intact yarn coverage。Native D3D11 只有 192×1 skirt edge-shadow texture，沒有此 per-leg shadow pass。
7. **Pose/reflex**：HTML 有 poseTravel、setLegPose、tickReflex 的正常 load-driven pose／collider response；Native 沒有完整對應。只移除 tear pulse，不應刪除正常 reflex。
8. **Orthographic lighting**：HTML sight line 沿相機方向，softbox light phase 隨時間變化；Native hosiery shader 使用 camera-position-to-fragment 向量且 softbox 固定。
9. **Simulation ownership split**：Native skirt 與 stocking 各自有 accumulator，分處 WinMain／renderer draw。應改為單一 fixed-step scheduler，保持 HTML 跨系統順序。

以上都列入 IMPLEMENT_PLAN 的 correctness phases，公式與函式對照放入 IMPLEMENT_DETAIL。沒有用未經驗證的畫面相似宣稱已等價。

## 5. 侵略性優化的技術判斷

- 保留 stocking source/destination ping-pong；每個 particle 由一個 thread 擁有 destination write。
- 保留 stitch representative／CSR adjacency／chart copies，rise patch 不可退化成一般 UV rectangle。
- Face correction 保留 shared-vertex wavefront order；group barrier 不是 global dispatch barrier。
- Skirt PBD 是 ordered in-place update；只可對端點不相交的 links 平行，或以 dependency DAG 保留 shared endpoint 順序。Jacobi snapshot 不是無條件等價替代。
- Contact deposit 的 max semantics 可用 atomic max 或 deterministic reduction；不得以無同步 load/store 讓多 threads 覆寫同一 cell。
- Intact yarn shadow 必須新增；damage/fray/repair path 才能刪除。
- Mesh shader、DXR、VRS、Sampler Feedback、Tensor cores、Async Compute 不為使用而使用；每項須以 PIX／timestamp 和 visual regression 證明總效益。
- FL12_2 必須由 driver 明確回報；Shader Model 6.5 是正式最低 profile。未回報 12_2 不可當作 RTX 4060 正式 target pass。

## 6. 尚未執行與限制

本次只改動 silk.html 及兩份 Markdown 文件，沒有修改任何 C／HLSL source，也沒有將 foundation src tree 恢復至目標分支。

沒有執行 scripts/build.sh、DXC、DXIL validation、WARP regression、D3D12 device creation、shader dispatch、PIX capture、GPU timestamp、RTX 4060 實機 benchmark 或 visual regression。因此目前不能宣稱 D3D12 已編譯、畫面已等價或效能已提升。

下一階段應先恢復 foundation Native D3D11 source/build/test baseline，再依 IMPLEMENT_PLAN Phase 1 建立 HTML ↔ Native function fixtures，先修正同 substep contact、strain、rise BFS、support tangent、live Picking、intact yarn shadow、pose response 與 orthographic lighting，再開始 D3D12 port。
