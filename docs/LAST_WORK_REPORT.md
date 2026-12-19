# 本次工作報告（2026-12-19）

## 1. Repository 與檢查基線

- Repository：einekuhmachtmuh/silk
- Branch：native-d3d11-dev
- 本輪開始 HEAD：637ce280c276afb65b6dfd9897635c0ac6b654d6
- 修改前先閱讀 docs/WORK_PROMPT.txt、既有 docs/LAST_WORK_REPORT.md、docs/WORK_STATUS.md、tests/debug.log、tests/compile.log；再依要求閱讀 docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、docs/SILK_REF.md、docs/NAMING_CONVENTIONS.md、docs/GITHUB_MARKDOWN_LATEX_RULES.txt，並查核 src/stocking.c、src/stocking.h、tests/math_test.c、scene／collider 定義與 silk.html 原始碼。
- HTML 語意核對重點：rise graph 在建 stitch key 時對 rest position 分量乘 1e5 後 round；risePatch 以 stitch.copies[0] 作 canonical representative；physics 最後將 representative current position 複製至全部 chart copies。碰撞流程按 clearLegSurface、clearPatchFaces、physics 的實際順序實作。
- 本輪沒有大段採用 native-d3d11-foundation 程式；以 native-d3d11-dev 規格與 silk.html 語意為主，沒有將 foundation 分支內容當成可直接移植的實作。

## 2. 使用者提供的失敗輸出與根因

使用者提供的 Debug build 輸出顯示：
- math_test.c 與 shader_checker.c 的 GCC compile 均成功。
- solid_vs_main（vs_5_0）及 solid_ps_main（ps_5_0）均成功產生 CSO。
- 執行 math_test 時，silk_test_stocking_cpu_reference_step 在 rise chart-copy 的 position.z equality assertion 失敗，隨後該 test function 回傳失敗。這不是 GCC compile error；是 solver regression 的數值斷言失敗。

根因已由本分支 silk.html 對照確認：canonical stitch 是依量化 key 合併，copies 的 rest positions 可能存在小於量化格尺度的差異。HTML 每個 stitch 只以第一個 copy 的 rest/current state 建立 canonical position，並將相同 current position 寫給所有 copies。修改前 C solver 對每個 copy 各自計算 rest_position + displacement，因此即使 displacement 相同，不同 rest positions 仍會使 current z 不同。

## 3. 本輪程式修改

### 3.1 src/stocking.h

- SilkStockingPatchNode 與 SilkStockingRisePatchNode 增加 previous_position，保存本次 fixed step 積分前的 current position，供 peer collision fallback 與 collision-induced velocity reconciliation 使用。
- silk_stocking_step_cpu_reference 增加 const SilkLegColliders *colliders 參數，明確由 scene owner 提供已建置的雙腿 collider。
- 更新 API contract，列出 own／peer radial projection 與 ordinary face correction。

### 3.2 src/stocking.c

- 加入 collider metadata validation；solver 要求兩條腿均已初始化、side 正確、rows 非空且 row_count 符合既有 257-row contract。
- 加入 radial projection helper：使用既有 silk_geometry_sample_leg_collider，保留 own／peer padding、peer previous radial direction fallback、zero-distance fallback 與 source broadphase bound。
- Ordinary patch 在 integration／one-sided rest-normal constraint 後，按 source 順序先投影 own collider，再於 y<3.23 投影 peer collider。
- 加入 ordinary quad face correction：以 peer collider row bound+0.13 做 broadphase；每 quad 依 AB、AC、AD、ABD、ACD 順序檢查；發現 penetration 時把相同 x/z correction 分配給 sample 參與頂點；最多三輪，未觸碰時提前結束，每輪有修改後重新投影全部 patch nodes。
- collision correction 後依 source 0.00001 threshold 修正 x/z displacement 與 velocity，velocity 分量限制在 [-4,4]；ordinary U seam 在所有 face correction 後才同步。
- Rise patch 以 node.chart_index／node.vertex_index 的 canonical representative 計算 rest+displacement；lower-rise（representative rest y<=3.00）執行 own／peer projection，再把同一 current position 逐分量寫給該 node 的每個 chart copy。不得再對各 copy 各自計算 rest_position+displacement。
- 沒有接入 main fixed-step loop、Win32 release lifecycle、contact producer、skirt solver、derived normals、bounds 或 renderer upload。

### 3.3 tests/math_test.c

- 更新全部六處 silk_stocking_step_cpu_reference 呼叫，傳入 scene->leg_colliders；包括 invalid dt rejection case。
- Rise-copy regression 先確認 fixture 中確實存在 rest position 不相同的 joined copies，再對所有 current copies 與 canonical representative 的 x/y/z 使用 exact equality。這比舊 1e-7 tolerance 更直接地鎖定 HTML 的 copy synchronization contract。
- 本輪沒有新增獨立的 radial penetration、peer fallback、face sample order 或 three-round convergence fixture；這些仍須在目標平台驗證階段補足。

## 4. 文件修改

- docs/IMPLEMENT_DETAIL.md：重寫 §§4.6–4.7，記錄已實作 integration／collision slice、source 次序、canonical-copy 語意與未完成項目，並明確標示尚未通過目標平台驗證。
- docs/IMPLEMENT_PLAN.md：更新 Stage 3B 的交付內容與驗收狀態，沒有把未測試程式列為 PASS。
- docs/WORK_STATUS.md：更新目前完成／未完成項目、下一步與本輪恢復資訊。
- docs/LAST_WORK_REPORT.md：本文件取代上一輪報告。
- 未修改 tests/compile.log、tests/debug.log、HLSL、Makefile、build scripts、main.c 或 renderer。

## 5. 遞迴影響檢查

- **API consumers：**本輪搜尋並更新 tests/math_test.c 的六個 solver 呼叫點；main.c 目前沒有呼叫 silk_stocking_step_cpu_reference，因此 runtime 尚未受此 API 接線影響。之後若接 main loop，必須傳入同一 scene-owned colliders。
- **Struct layout：**兩個 patch node struct 增加 SilkVec3 欄位，會改變內部 C struct size/layout。它們由本專案 builder／allocation 管理，未作為外部 binary ABI；目標 Makefile build 必須重新編譯所有 header consumers。
- **Ownership／lifetime：**沒有新增 heap ownership；colliders 為 const borrowed input，必須比本次 step 活得久。previous_position 屬 patch node 狀態。collision helper 不持有 scene／mesh／collider 指標。
- **Mesh state：**solver 讀 rest positions／rest normals，寫 current positions；碰撞造成的 x/z 變化回寫 displacement／velocity。Rise copy position 由 canonical representative 統一提供。
- **Topology／seam：**沒有改變 graph topology、copy order、ordinary patch face offsets 或 U seam 布局。face offset 依 xyz component offset 解碼並檢查對齊與 vertex range。
- **Failure semantics：**API 在 metadata、finite-value 或 sampler validation 失敗時回傳 0；本 solver 不是 transaction／rollback implementation。若執行中途遇到異常 collider row，先前已完成的 node writes 不會自動回滾；此點須在將 solver 接入 runtime 前重新評估。
- **Collision model：**face correction 是來源的最多三輪離散 sample correction，不是 continuous collision detection，也不等於已證明所有面內位置無穿透。
- **Build／render：**未變更 Makefile source list、D3D11 resource layout、HLSL 或 GPU code。renderer 仍繪製 immutable rest meshes，所以目前沒有 visible deformation。

## 6. 驗證狀態與限制

- 使用者提供的 build failure 是本輪修改前的結果；它只證明當時 math_test 的 rise-copy z assertion 失敗，不能作為本輪修正後的結果。
- 本輪沒有在目標 MSYS2 UCRT64 執行 ./scripts/build.sh debug 或 ./scripts/build.sh release，也沒有執行修改後 math_test、radial collision fixtures、face correction fixtures 或 Windows D3D11 runtime。
- 當前執行容器只有 Linux GCC／Clang，沒有 x86_64-w64-mingw32-gcc、Wine 或 MSYS2 UCRT64。嘗試從 GitHub clone repository 亦因執行容器無法解析 github.com 而失敗；因此不能在這個環境代替目標平台 build。
- GitHub source updates 已寫入 native-d3d11-dev；但沒有因此宣稱 CI 或目標平台測試成功。
- 依使用者本輪要求，沒有更新人工 compile/debug logs。既有 2,805,347 assertions 及舊 runtime baseline 早於本輪 source/test 修改，不適用於本輪。
- 沒有索取或分析實機圖片；沒有聲稱完成 drag deformation、collision visual acceptance 或 runtime integration。

## 7. 下一步

1. 在目標 MSYS2 UCRT64 執行 ./scripts/build.sh debug 與 ./scripts/build.sh release；先修正任何 compile／math_test failure。
2. 補充並執行 radial projection tests：own/peer padding、peer previous-direction fallback、near-zero distance fallback、height/angular interpolation 邊界。
3. 補充並執行 face correction tests：AB／AC／AD／ABD／ACD sample order、participant displacement distribution、三輪上限與 early exit。
4. 通過後實作同一 fixed substep 的 stocking contact deposit；再做 strain、current normals／seams／joined rise normals 與 bounds。
5. 接 Win32 release/capture-loss lifecycle、main display clock／1/90 accumulator、stocking contact → skirt step → post-substep flush；之後才處理 dynamic renderer upload 與實機 visual verification。

---

本輪交付是已寫入 source 的 CPU stocking integration／collision slice，以及修正 canonical rise-copy synchronization 的 regression；不是已驗證的 physics solver、不是 runtime-integrated solver，也不是 visible deformation acceptance。