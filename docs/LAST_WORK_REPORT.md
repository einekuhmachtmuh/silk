# LAST WORK REPORT

日期：2026-12-14  
專案分支：`native-d3d11-foundation`  
本次工作基準 HEAD：`b7f3f3d015b852175f86874d49a67b0b57bb6b9c`  
本次程式碼最終 HEAD（工作報告更新前）：`97bc28d9215da5599a722ef043eae9ea2753a0e5`

## 1. 工作前檢查與輸入版本

工作開始前取得本報告與 `docs/NAMING_CONVENTIONS.md`，並取得目前 branch 的完整 `silk.html`。但首輪工具回應未完整展開前一份報告；我是在本次程式修改後、覆寫本報告之前，才重新完整讀取前一份報告。因此「每次工作開始前先完整閱讀 LAST_WORK_REPORT.md」的時序要求本次沒有完全達成，特此記錄，不將它描述成已完全遵守。本次取得的原始頁面全文為 43,937 lines，blob SHA：

`3d303ec2fd11c47990f9ad715b72a2d09ec246ec`

同時讀取 `tests/result/test8.png`；PNG blob SHA 為 `404ada02ab9e906571a35b4e55503089bbdf5247`。開始時 branch HEAD 為 `b7f3f3d015b852175f86874d49a67b0b57bb6b9c`，相較前一份報告記錄的程式碼 HEAD `27851331b746d9aa5afb0eb78e4ee597d47b950d` 多了三個 commits；這些差異只有工作報告與 `test8.png`，沒有新增幾何程式碼。

本次遵循 `docs/NAMING_CONVENTIONS.md` 的 C/HLSL 命名與 Allman 排版規則。沒有改變專案已排除的項目：背景音樂、tear/hole/repair、獨立拉絲襪手模型、設置列表或新增裙款選項。

## 2. test8.png 的現象與根因

截圖中紅框位置仍可看到局部皮膚露出，但先前的彩條已消失。僅憑該截圖不能把問題簡化為絲襪透明度；本次對照原始 `silk.html` 與 native C 的幾何建立、取樣及繪製順序後，定位到 body leg charts 與 briefs sampler 的座標／拓撲不一致。

### 原始 silk.html 的流程

- `createLeg()` 建立左右皮膚 chart 時，使用每一個 U column 對應的 `courseOffset(legAzimuth(u, side))`，並以 `courseHeight(v * torsoHeight, offset)` 轉換實際高度。
- 原始 `grid(U, V, point, side)` 在 `j >= saddleStartRow` 後，依 `side * sin(chartAngle) < -Math.SQRT1_2` 刪除內側不需要的 cells；缺少的內側區域由獨立的 `pelvicSaddle` skin chart 接合。
- `modalBriefs.surface()` 在取樣大腿 skin triangles 時使用 `courseAtHeight()` 反解高度。這項取樣預設 skin chart 本身已經套用相同的 `courseHeight` 映射。
- 襠部 transverse joins 與 gusset/saddle 接合仍由原始 briefs 裁片流程完成。

### 原生 C 版原先的差異

- `silk_geometry_sample_body_point()` 先前直接把原始 `v` 傳給 `silk_geometry_sample_leg_point()`，沒有套用 `courseHeight`。
- `silk_geometry_append_mesh()` 對左右大腿 skin charts 無條件建立完整 grid，沒有依原始 `grid()` 規則裁掉 medial cells。
- 但 `silk_geometry_sample_brief_surface()` 已使用 `course_at_height()` 反解座標，故 briefs sampler 所假定的 body chart 與實際 body mesh 並非同一套映射；完整內側 skin cells 亦會保留原始流程刻意移除的重疊面。

這是可由程式碼直接確認的幾何實作差異，足以造成 briefs、皮膚及 pelvic saddle 的相對位置／遮蔽不一致，與紅框的殘留裸露相符。原本的 opaque draw order（body、briefs、skirt，之後才是透明 hosiery）並無證據需要改動；單純調整絲襪 alpha 或 50D/120D 也不能修復這個幾何座標不一致。

## 3. 本次程式修改

### `src/geometry.c`

1. `silk_geometry_sample_body_point()` 對左右 leg charts 改為：
   - 由 `silk_geometry_calculate_leg_azimuth(u, side)` 求出每欄角度；
   - 用 `silk_geometry_calculate_course_offset()` 取得 offset；
   - 將 `v * SILK_GEOMETRY_TORSO_HEIGHT` 經 `silk_geometry_calculate_course_height()` 映射後，再取樣 leg surface。

   這與原始 `createLeg()` 的 per-column height mapping 相符。

2. `silk_geometry_append_mesh()` 增加 `leg_side` 參數。左右大腿 skin chart 分別傳入 `-1`、`+1`，並依原始 `grid()` 的 `saddleStartRow` 與 medial-cell 判斷略過 triangles；yoke、abdomen、pelvic saddle 及 skirt 傳入 `0`，保持原本完整 grid。
3. index buffer 仍按最壞情況配置容量，但 `mesh->index_count` 僅增加實際寫入的 index 數量，避免把已裁切的 cells 計入 draw range。

### `tests/geometry_test.c`

新增 body leg-chart regression checks：

- 逐 cell 比對左右兩張 skin chart 的 index stream，確認裁切條件及 triangle winding 與原始 source grid 一致。
- 比對左右 leg chart 在 saddle 起始接縫的頂點，確認與 pelvic saddle 對應端點重合。
- mesh validation 仍檢查所有頂點位置／attributes 的有限性；normal 長度要求套用於實際被 index 引用的頂點。未被任何 triangle 引用的裁切區頂點不參與 rasterization，不能把它們的零法線誤判成可見表面錯誤。

### 50D 暫時比較值

`shaders/stocking.hlsl` 的 `denier` 常數由 `120.0` 改為 `50.0`，shader 仍以原有 coverage／lighting 方程運作，沒有另加透明度補丁。這是使用者要求的暫時視覺比較設定，**必須保持 50D，直到使用者明確要求取消**；專案原定材質仍是黑色 120D，並未永久改變。

`docs/PORTING.md` 已記錄 body leg-chart 對齊要求；`docs/HOSIERY_DENIER_AND_RENDERING.md` 已註明暫時 50D override 及 120D 原定目標。

## 4. 驗證結果

程式與測試修改 commits：

- `535a523edf62a14af96c7ef646c579cfb1def1f1` — Align native body and brief chart registration
- `6126d34375e1af1d84a5a4e65cf3202940126987` — Validate referenced normals for clipped body charts
- `97bc28d9215da5599a722ef043eae9ea2753a0e5` — workflow 自動套用 Allman formatting；相較前一 commit 只改動 `src/geometry.c` 的排版，沒有幾何邏輯變更。

兩個 Windows UCRT64 push workflows 均成功：

- [Run 49309162440](https://github.com/einekuhmachtmuh/silk/actions/runs/49309162440)
- [Run 49309486377](https://github.com/einekuhmachtmuh/silk/actions/runs/49309486377)

成功項目包含：

- MSYS2 UCRT64 Release C build，使用 `-std=c11 -O3 -Wall -Wextra -Werror`，編譯及連結通過。
- clang-format／HTML formatting、shell syntax 及 `git diff --check` 通過。
- solid、stocking（包含 50D 參數）、cloth compute、skirt 等 HLSL entry points 編譯檢查通過。
- `stitch_test`：`shared stocking topology tests passed`。
- `wool_test`：`512x512 brushed wool texture test passed`。
- `resource_test`：外部 skin textures 載入測試通過。
- `geometry_test`：`native scene geometry tests passed: body=58201 briefs=43937 stocking=36378/209856 skirt=21349`。
- PE import audit 通過，沒有 MinGW/MSYS2 runtime DLL imports。
- portable package 上傳成功。Run 49309486377 的 artifact：`silk-native-windows-ucrt64`，ID `16760894573`，大小 510,759 bytes。

以上是 Windows CI 的實際結果；沒有把它描述成實體 GPU 視覺測試。

## 5. 既有專案狀態（保留）

本次沒有回退前次已完成的實作：

- 原始褲襪兩側 128 × 140 leg charts 與八層 rise bands 仍使用預留頂點構成連續 rise；pelvic saddle 仍是 body skin mesh，不是第三片絲襪 mesh。
- 上襠裁切區 referenced particles 的 incident-face area-weighted normals、shared stitch topology 與下腿 regular-grid fast path 保持不變。
- briefs 仍是靜態 opaque mesh，沒有加入獨立 cloth simulation；裙子的 collision-envelope liner 仍取用 briefs 與 hosiery 幾何。
- C runtime、D3D11 renderer、shader/textures 相鄰目錄部署、靜態 MinGW runtime link 及 portable package 流程均未改變。

上一份報告中記錄的先前驗證仍作為歷史紀錄保留：Windows UCRT64 runs `49303759563`、`49303773206` 曾通過；當時 artifact SHA-256 為 `9c50a75984756876ec4c67b9cc46ef460331429cac328935d9b7fe6143faa5eb`。該歷史 artifact 不應與本次新 artifact 混為一談。

## 6. 尚未驗證及限制

1. **尚未在實體 Direct3D 11 GPU 上執行新 build 並擷取同視角畫面。** CI 成功只能證明 Windows UCRT64 build、shader compilation、CPU geometry regression tests 與 package 流程通過，不能單獨證明紅框裸露已在畫面上消失。
2. 本次沒有 GPU frame-time／CPU frame-time benchmark；雖然增加的是場景初始化時的 chart mapping/culling，不能據此宣稱量測到效能改善。
3. 因此目前可確定的是原始 source/native 的幾何映射和裁切差異已修正，且程式測試通過；「畫面問題已完全消失」仍須由目前 branch 的 executable 在目標 GPU 重新截圖確認。若新圖仍有殘留，下一步應檢查 briefs 與 body 在紅框位置的實際 world-space depth/triangle coverage，而不是先用顏色或透明度遮掩。

## 7. 相關來源

- 原始完整頁面：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/silk.html
- 本次使用者截圖：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/result/test8.png
- 命名規範：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/NAMING_CONVENTIONS.md
- 幾何修改：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/src/geometry.c
- 幾何回歸測試：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/tests/geometry_test.c
- 50D shader 設定：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/shaders/stocking.hlsl
- 移植差異紀錄：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/PORTING.md
- denier 研究與暫時 override 註記：https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-foundation/docs/HOSIERY_DENIER_AND_RENDERING.md
- 幾何修正 commit：https://github.com/einekuhmachtmuh/silk/commit/535a523edf62a14af96c7ef646c579cfb1def1f1
- regression test commit：https://github.com/einekuhmachtmuh/silk/commit/6126d34375e1af1d84a5a4e65cf3202940126987
- 最終程式碼 formatting commit：https://github.com/einekuhmachtmuh/silk/commit/97bc28d9215da5599a722ef043eae9ea2753a0e5
