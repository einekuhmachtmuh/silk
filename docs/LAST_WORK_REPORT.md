# LAST WORK REPORT — 2026-12-18

## 工作範圍

Branch：`native-d3d11-dev`。本輪依本 branch 的 `silk.html` 補上 cropped torso yoke／abdomen CPU geometry owner，納入既有 `SilkSceneGeometry` build／validation／destroy dependency graph，新增 regression fixtures，並同步更新 Plan、Detail、SILK_REF、WORK_STATUS。沒有修改 HLSL／CSO、renderer、WinMain、Makefile、build scripts 或人工測試 logs。

## 開工基線

- 開工 HEAD：`2f26d1dc7af93507c172b96600524e8f116dce0c`（`native-d3d11-dev`）。
- 依 `docs/WORK_PROMPT.txt` 的順序完整讀取 WORK_PROMPT、`docs/LAST_WORK_REPORT.md`、`docs/WORK_STATUS.md`、`tests/debug.log`、`tests/compile.log`，再檢查 `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md`、命名／LaTeX 規範、相關 C API／builders／tests 及 HTML source。
- 實際文件路徑是 `docs/IMPLEMENT_PLAN.md`；沒有假設使用者訊息中省略副檔名的 `docs/IMPLEMENT_PLAN` 是另一個檔案。
- `docs/IMPLEMENT_DETAIL.md` §2.5 將 torso／body skin 列在 Body／skin job 的建置責任；本 branch 的實際 scene builder 仍是 caller-thread serial implementation，沒有把文件中的 worker DAG 當成已存在功能。
- 本輪不需要參考 `native-d3d11-foundation`：dev branch 的 HTML source、profile／pelvic evaluators 與 mesh helpers 已足以定義此切片。沒有複製 foundation code。

## 原始 HTML 對照

- `silk.html` 的 `abdomenAzimuth` 與 yoke 位於 [lines 39,887–39,960](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L39887-L39960)。Yoke 由 `grid(168, 22, ...)` 建立；y 從 `torsoHeight=3.92` 插值到 `lowerAbdomenY=4.004)，角度從完整周向過渡至 `abdomenAzimuth(u)`，UV.x 再映射為 `0.5 + a / TAU`。
- `abdomenChart`／abdomen grid 與 relief 位於 [lines 40,846–40,905](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L40846-L40905)。網格是 U=168、V=100；y 分三段集中 navel 附近的列，保留 abdomen relief、navel hollow／hood／fold 與 source winding。
- HTML 的 `heightAboveBand` vertex attribute 使用 `dressCenterZ=-0.048`、`waistbandTop(nx,nz)` 與 vertex position 計算；`waistbandTop` 定義見 [lines 40,604 之後](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L40604-L40620)，attribute 寫入與 shader consumption 見 [lines 40,887–40,940](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/silk.html#L40887-L40940)。
- HTML 的共用 `grid()` 以每個 cell 的兩個三角形 `(a,a+1,b+1)`、`(a,b+1,b)` 建 index，接著計算法線、關閉週期 normal seam 並計算 bounds；native builder 使用相同 winding 與本 branch 的 grid-normal／bounds helpers。

## 實作內容

- `src/geometry.h` 新增 `SilkTorsoGeometry`、yoke／abdomen grid constants、頂點／索引計數及 `silk_geometry_build_torso_geometry`／`silk_geometry_destroy_torso_geometry` API。
- `src/geometry.c` 新增 cropped torso mesh generation：
  - Yoke：U=168、V=22，3,887 vertices、22,176 indices，範圍 y=3.92…4.004。
  - Abdomen：U=168、V=100，17,069 vertices、100,800 indices，範圍 y=4.004…4.395。
  - 保留 `abdomenAzimuth`、yoke angular interpolation、torso-section ellipse、腹部 relief／navel fields、UV mapping、source triangle winding、periodic normal seam、area-weighted normals 與 bounding sphere。
  - Abdomen 額外配置每 vertex 一個 `height_above_band` float，依 float-rounded mesh position、`dressCenterZ` 與 `waistbandTop` 建立，對應 HTML 的 `heightAboveBand` attribute。它不是 UV 或 collision cache。
  - Build 使用 temporary owners；allocation／sampling／finalization failure 會釋放 partial allocations 並保持 caller output 不變。Destroy 釋放兩 mesh 與 attribute，可重複呼叫。
- `src/scene.h`／`src/scene.c` 將 torso owner 加入 `SilkSceneGeometry`。Build 順序為 profile／arch／course lookup → torso → 左右 leg skin／hosiery → rise graph → pelvic saddle → briefs → skirt hull／rest／simulation → leg colliders。Validator 檢查固定 counts、mesh arrays、有限 positions／normals／UV、index ranges、attribute count／finite values。Destroy 按相反依賴順序回收。
- 此切片只移植 HTML 裁切範圍內的 yoke／abdomen skin；不是完整 upper-body／full-body skin，也未建立肩、頸、頭、手臂、pose/reflex runtime state 或 torso renderer／picking resources。
- `tests/math_test.c` 新增並註冊 `silk_test_geometry_torso_geometry`，檢查 counts、yoke／abdomen cut continuity、UV cut、waistband-top attribute、triangle winding、finite position／normal／UV、zero-or-unit normal semantics、bounds、indices、invalid profile／occupied output 與 destroy。Scene regression 增加 torso owner／count 與 malformed abdomen index-count rejection。
- 由於新增程式都位於既有 `geometry.c`／`scene.c` translation units，且 regression 已加到既有 test runner，不需修改 Makefile source list 或 header dependencies。

## 文件同步

- `docs/IMPLEMENT_DETAIL.md`：更新 §2.5 實際 serial scene build／validator／runtime boundary；§3.3 記錄 torso API、source dimensions、資料語意、attribute 與 ownership；§3.7 改用現有 `silk_scene_build_geometry`／`silk_scene_destroy_geometry` 實際依賴順序；更新幾何區域責任表。
- `docs/IMPLEMENT_PLAN.md`：更新 Stage 2／4 的交付項目與驗收 gate；明確記錄 2,399,189 是本輪變更前的人工 baseline、torso fixtures 尚未重跑，且最新場景 PNG 不是 visual acceptance。
- `docs/SILK_REF.md`：更新 geometry API／implementation／scene aggregate／test index，加入 HTML source anchors，修正 log timing 的解讀，並記錄兩張 clear-only screenshots。
- `docs/WORK_STATUS.md`：追加本輪恢復資訊，保留歷史紀錄。
- 本文件全檔覆寫，不沿用上一份報告的完成狀態。

## 影響檢查

檢查 `geometry.h` data layout／API、torso source formulas、yoke 與 abdomen UV、共用 grid topology／normal seam／bounds helpers、temporary allocation／failure cleanup、scene build dependency order、validator 對新 owner 的固定 count／finite／index 檢查、destroy order、test runner registration、既有 Makefile inclusion，以及 Plan／Detail／SILK_REF／WORK_STATUS 的狀態一致性。沒有改動既有 leg／hosiery／briefs／skirt algorithms，也沒有引入新的 owner borrowing relationship。

## 驗證結果與限制

- 分支原有人工 `tests/compile.log` 記錄 `make clean test`、Debug／Release regression 通過 **2,399,189 assertions**，Debug／Release package、PE import audit（無 MSYS2／MinGW runtime DLL imports）及 clean 成功。這是最新人工 log 的實際紀錄，但早於本輪 torso source／test changes；不能用來宣稱新增 torso assertions 已通過。
- 分支原有人工 `tests/debug.log` 記錄 D3D11 Feature Level 11_1 與正常 renderer／window shutdown。唯一 renderer timing scope 為 `renderer.clear_present`，mean 16.4018 ms；這不是完整 frame time，也不能推導 FPS。
- 已檢視 [`tests/test_scene_debug1.png`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/test_scene_debug1.png) 與 [`tests/test_scene_release1.png`](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-dev/tests/test_scene_release1.png)：兩者均只有黑色 clear-only window，沒有可見 mesh。這與目前 renderer 只做 clear／Present 的程式狀態一致。
- 本環境沒有本機 checkout、MinGW UCRT64 compiler 或 Windows D3D11 runtime；因此沒有執行本輪新增後的 `make clean test`、Debug／Release／clean、PE import audit 或 runtime。新增 regression 已寫入 branch，但尚未驗證通過。
- 沒有修改 HLSL／CSO 或進行 shader optimization，因此未觸發 D3D 11.1 optimization guide gate。

## 下一步

先由目標 UCRT64 環境執行 `make clean test`、`scripts/build.sh debug`、`release`、`clean` 與 PE import audit；先修正新 regression 或 build 發現的問題，再進入 Plan Stage 3A 的 static draw／renderer resource integration。不要把 CPU geometry owner 的存在當成場景已經可見繪製。
