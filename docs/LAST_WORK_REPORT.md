# LAST WORK REPORT

日期：2026-12-19
分支：native-d3d11-dev
本輪起始 HEAD：d3299364acef1a4e30f928c4fb81d3da18177c56

## 1. 任務與基線

先讀取 docs/WORK_PROMPT.txt、先前工作狀態／報告與人工 tests/debug.log、tests/compile.log，再依序核對 IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF、NAMING_CONVENTIONS、GITHUB_MARKDOWN_LATEX_RULES 及本分支 silk.html。另比對 native-d3d11-foundation 的相關裙身／renderer 方向；沒有大段複製該分支原始碼。

本輪實機截圖 tests/test_stocking_debug1.png 與 tests/test_stocking_release1.png 均在 native-d3d11-dev 存在，並已開啟。兩張圖均能確認 app window 成功啟動。它們不能驗證本輪新編譯的程式或 skirt deformation。

## 2. 已完成的程式修改

### src/skirt.h

- 加入 192-bin edge-shadow profile 常數與 RGBA byte count。
- SilkSkirtSimulation 新增獨立擁有的 render_mesh、hem_facing_mesh、edge_shadow_rgba。
- 公開 silk_skirt_flush_render_mesh(simulation, hull) API。

### src/skirt.c

- 將 hem-facing 建置拆成 allocate/build wrapper 與既有 mesh update 函式；simulation 可以重用預先配置的 hem-facing mesh，不必每次 flush 重新配置 topology。
- 新增 geometry mesh 深拷貝，simulation 不會 alias／改寫 immutable SilkSkirtRestGeometry。
- 初始化 simulation-owned outer／hem meshes 與 192-bin RGBA edge profile；destroy 時釋放所有新增 owner。
- 新增 dirty-only flush：以 render-to-simulation 四個 node IDs／weights 將 solver displacement 映射到 render rest positions，並驗證 mapping index、weight、current/rest vectors。
- 依 silk.html separatePanels 語意處理 waist seam restore、六輪相鄰 hem panel separation、wrap ordering、逐列 y ceiling／twist 與 hull collision。
- 更新 outer normals、periodic normal seam、bounds、hem-facing mesh 與 192-bin CPU edge profile；所有步驟成功後才清除 dirty。
- Edge profile byte layout 對應來源 R=height、G=radius、B=0、A=255。尚未建立 D3D texture 或 shader consumer。

### src/scene.c

- Scene validation 現會檢查 simulation-owned outer／hem meshes 的 vertex/index counts、mesh arrays 與 edge profile pointer。既有 scene destruction 仍由 skirt simulation destroy 釋放這些 owners，再釋放 rest geometry。

### src/renderer.h / src/renderer.c

- 為 outer、hem-facing、waistband mesh slots 加上具名 constants（8、9、10）。
- 初始上傳時 slot 8／9 改讀 simulation-owned dynamic meshes，以 dynamic vertex buffer 建立；slot 10 waistband 仍從 immutable rest geometry 上傳。
- 新增 skirt dynamic VB update helper，檢查 positions／normals finite，使用 D3D11_MAP_WRITE_DISCARD 寫入 vertex buffer，並配對 Unmap。
- 新增 silk_renderer_update_skirt_meshes；index buffers 仍 immutable。renderer 不取得 CPU mesh owner。
- 更新 debug upload 訊息為 7 static + 4 dynamic vertex streams；11 組 index streams 均 immutable。

### src/main.c

- 所有 1/90 s fixed substeps 完成後，只有 skirt simulation dirty 才呼叫一次 flush。
- Flush 成功後更新 outer／hem-facing dynamic VBs；任一失敗會記錄錯誤、中止該 frame，不繼續 draw 半更新的 skirt。
- flush 在 stocking derived-data update 與 draw 之前；stocking solver／contact／release-settling 的既有順序未改。

### tests/math_test.c

新增 regression source：
- simulation-owned meshes 與 rest geometry 不 alias。
- Outer／hem outputs 初始化並有正確 counts。
- Flush 將 dirty 清除；positions／normals finite，bounds 包含每個 outer vertex。
- waist seam 完全回到 rest positions；normal seam 週期兩端一致。
- hem-facing positions／normals finite。
- edge profile 的 B／A channels 固定為 0／255。
- clean flush 不重複改動 mesh position。

這些 regression 只已加入 source，未執行，不可標為 PASS。

## 3. 原始碼語意與分支範圍

flush 流程依本分支 silk.html 的 drape.flush、separatePanels、updateHemFacing、updateEdgeShadow 重新整理，並按 native-d3d11-dev 的 SilkGeometryMesh／SilkSkirtSimulation／SceneGeometry ownership 實作。foundation branch 只作方向比較，沒有直接搬移其大量 native implementation。

Waistband 維持 static 的原因是來源流程將 render waist seam 固定還原至 rest edge；本輪只更新 outer skirt 與 hem-facing surface。這是 diagnostic renderer 的 dynamic geometry update，不是完整 skirt material pass。

## 4. 遞迴影響檢查

已核對以下依賴：

- Simulation init／empty／valid／reset／destroy：新增 mesh owners 的初始化、有效性檢查及釋放。
- Scene build／validation／destroy：動態 meshes 受 scene validation 覆核，生命週期跟隨 skirt simulation owner。
- Main fixed-step loop：flush 位於所有 substeps 後，一個 display frame 至多一次；未 dirty 不 upload。
- Renderer initial upload／dynamic buffer update／draw：slot 8／9 動態、slot 10 靜態；Map／Unmap 配對；index buffer 不改。
- Test source：覆蓋初始 ownership、flush output、seam、bounds、hem 與 edge-profile 基本 invariants。
- 未修改 camera／Win32 pointer／stocking solver／contact deposit／HLSL／CSO／Makefile／scripts/build.sh，也未修改人工 tests/compile.log、tests/debug.log。

已知後續工作：
- picker 的 skirt／hem blocker 目前仍讀 rest geometry，尚未改為 simulation-owned dynamic meshes；動態裙身啟用後必須同步 picker。
- edge-shadow RGBA 目前只存在 CPU；尚無 GPU texture／shader consumer。
- body pull-swing、reflex／pose、world transform、正式材質／透明排序及 intact yarn shadow 均未完成。

## 5. 本輪可確認的驗證與限制

修改前既有 tests/compile.log：
- UCRT64 Debug／Release build 有完成紀錄。
- math_test 各 2,973,559 assertions。
- skirt rows 30–36 共 35,719 samples，35,719 hits、0 misses。
- minimum clearance 0.00567703593、maximum penetration 0、maximum hull underestimate 0。
- app PE import audit 記錄正式 app 沒有 D3DCompiler runtime dependency，也沒有 MSYS2／MinGW runtime DLL imports。

修改前既有 tests/debug.log：
- D3D11 Feature Level 11_1。
- 四次 stocking selection／release settling。
- shutdown summary frames=4092；正常 renderer／CPU scene cleanup。
- renderer.diagnostic_pass mean 4.6669 ms 是包含 draw submission／Present 的局部 CPU scope，不是 GPU time／FPS。

本輪沒有在目標 UCRT64 執行 Debug／Release build 或 math_test，也沒有在 Windows D3D11.1 實機執行新 binary。當前工具環境不能連線完成本機 clone；repository 沒有可用 GitHub Actions workflow。故本輪新增 source／regressions 的 compile、test、runtime、visible deformation 均為未驗證。不得以修改前 log 或 app-launch screenshots 推定新 source PASS。

## 6. 文件更新

- docs/IMPLEMENT_DETAIL.md：更新 skirt flush owner／演算法／error semantics、dynamic mesh buffer layout、post-substep render order、current picker mismatch 與既有測試基線。
- docs/IMPLEMENT_PLAN.md：更新 Stage 3A／3B vertex/index buffer 狀態、Stage 4 flush／dynamic VB 子階段及下一驗證閘門。
- docs/SILK_REF.md：更新 14.13 readiness、14.15 source mapping、14.16 本輪工作與 15 驗證限制。
- docs/WORK_STATUS.md：重建目前狀態與恢復點。
- docs/LAST_WORK_REPORT.md：本報告。

## 7. 下一步

先由目標 Windows／MSYS2 UCRT64 執行 scripts/build.sh debug、release 與 math_test，處理 compiler diagnostics／regression failures。通過後以 D3D11.1 實機檢查 skirt movement、waist seam／hem-facing、ordinary／rise drag、release settling、resize 與 shutdown；重新產生並記錄本輪專用截圖與 logs。完成這一 gate 前，不進入 GPU solver 或 shader optimization。
