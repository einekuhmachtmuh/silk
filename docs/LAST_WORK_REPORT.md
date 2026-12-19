# Native D3D11 工作報告

Repository：einekuhmachtmuh/silk  
Branch：native-d3d11-dev  
本次 source HEAD（文件更新前）：`66febd401592b58947b574407b027aa197e75ae7`  
本次範圍：修復 math_test 編譯語法錯誤；完成 Stage 3B 第一個 app-owned static patch-selection lifecycle 切片；同步計畫、函式規格、原始碼索引及工作狀態。

## 0. 結論

- **已修正明確的 C 語法錯誤。**`tests/math_test.c` 第 5418 行 skirt-clearance 診斷輸出字串缺少結束雙引號，下一行才出現 `",`。已改為完整的單一 format string，以 `\\n",` 結尾（commit `05b771d8a03bc5a2f8e0b2a6390c95a3cb031835`）。
- **未逐一修改連鎖 warnings。**未終止字串使 parser 無法正確辨識後續函式與 `SILK_TEST_CHECK` macro argument，故使用者輸出中的 macro／unused-function 錯誤是該語法錯誤後的連鎖診斷。已核對 scene-owner test 仍呼叫 ordinary／rise patch tests，main runner 仍呼叫 scene-owner test。
- **Stage 3B 有一個有限切片完成 source integration。**Win32 static stocking hit 現可依 y 範圍建立 ordinary leg patch 或 canonical rise patch；`SilkApp` 持有 pick 與 patch owner，並在 pointer release、capture／focus loss、cancel、application deactivation、window close／destroy 及 main shutdown 時釋放 patch。
- **這不是可拖拉的絲襪。**Selection capture 期間 mouse move 只更新 pointer 座標；沒有 drag plane／target、deformed-position picking、vertex update、CPU solver、rise-copy synchronization 或 release settling。
- **本輪沒有執行 UCRT64 build／test，也沒有 D3D11 實機驗收。**因此不能宣稱語法修正或新 Win32 lifecycle 已由 compiler／runtime 驗證。沒有更新 `tests/compile.log`、`tests/debug.log` 或 screenshots。

## 1. 編譯錯誤修正

修改檔案：`tests/math_test.c`

原始程式的 format string 跨行時遺漏結束引號：

```c
		"sample=%s:%u point=(%.7g,%.7g,%.7g) underlay=%s triangle=%zu
		",
```

修正後：

```c
		"sample=%s:%u point=(%.7g,%.7g,%.7g) underlay=%s triangle=%zu\\n",
```

遞迴檢查結果：

- `silk_test_scene_geometry_owner()` 仍呼叫 `silk_test_stocking_leg_patch()` 與 `silk_test_stocking_rise_patch()`；main test runner 仍呼叫 `silk_test_scene_geometry_owner()`。
- 沒有移除或改寫任何 assertions、測試函式、macro 或 runner 順序。
- 沒有改動 skirt diagnostic 的計算、35,719 samples 規劃、128 y-bucket index 或 70-ray exhaustive reference check。
- 此修正只處理 C string literal 結構；format placeholders 與後續 variadic arguments 保持原樣。

因此，使用者所見由第 5418 行開始的 parser／macro／unused-function diagnostics 有明確的單一根因；仍需以目標 GCC 實際重新編譯確認，不將 source review 當成 build PASS。

## 2. Stage 3B：app-owned static patch selection

### 2.1 App state

修改 `src/app.h`：

- 引入 `stocking.h`。
- 新增 `SilkStockingInteractionKind`：NONE、LEG_PATCH、RISE_PATCH。
- 新增 `SilkStockingInteraction`，保存原始 `SilkRendererPick`、`SilkStockingPatch` 與 `SilkStockingRisePatch`。
- `SilkApp` 增加 `stocking_interaction` owner。
- 宣告 `silk_win32_cancel_pointer_interaction()`，供視窗事件及 main shutdown 共用。

### 2.2 Win32 selection path

修改 `src/win32_app.c`：

- 保留既有 nearest-hit picker、viewport／resize gate、BLOCKED surface precedence，以及只有 NONE 才開始背景 orbit 的規則。
- 命中左／右 stocking chart 後，先依 side 選擇 scene chart：side=-1 使用 `scene.stockings[0]`，side=+1 使用 `scene.stockings[1]`。
- `0.02 <= pick.position.y <= 2.72` 呼叫 `silk_stocking_build_leg_patch()`；`y > 2.72` 呼叫 `silk_stocking_build_rise_patch()`。低於 ordinary patch 範圍或 builder 拒絕的 hit 仍被消耗，不降級成背景 orbit。
- 成功後將 pick／patch 留在 `SilkApp.stocking_interaction`，取得 mouse capture。Selection 期間 `WM_MOUSEMOVE` 只記錄 pointer pixel position 並保持 hand cursor，不改動 mesh 或 patch particles。
- Button up、`WM_CAPTURECHANGED`、`WM_CANCELMODE`、`WM_KILLFOCUS`、application deactivation、`WM_CLOSE`、`WM_DESTROY` 共用清理函式。Camera gesture 與 stocking selection 不能同時開始；stocking selection 期間 wheel zoom 亦不執行。
- Shared cleanup 會 idempotently destroy 兩種 patch、清空 interaction state，並適時釋放 capture。

### 2.3 Shutdown ownership

修改 `src/main.c`：

- 在 renderer／scene cleanup 前呼叫 `silk_win32_cancel_pointer_interaction()`。
- 因此 patch arrays 先於 renderer 與 scene owner 釋放；scene geometry 的建置／reverse-destruction 次序未更動。

### 2.4 功能界線

目前實作是 rest-pose static mesh hit → topology builder → app-owned patch selection → pointer capture／cleanup。它沒有：

- deformed/current-position picking 或 BVH/refit；
- camera-facing drag plane、bounded drag target 或 body-local displacement；
- patch node position／normal 更新；
- CPU stocking physics、peer collision、face correction 或 rise-copy synchronization；
- release velocity、settling／rebound、pose/reflex 或 stocking-to-skirt contact。

所以不可將這次變更描述為「已可拖動絲襪」或「已完成 Stage 3B」。

## 3. 遞迴影響檢查

已覆核的 dependency／ownership：

- `SilkApp` 是 Win32 application owner；新增的 patch arrays 由現有 `silk_stocking_destroy_patch()`／`silk_stocking_destroy_rise_patch()` 釋放，沒有改動 `SilkSceneGeometry` 的 owner layout。
- Win32 WndProc 只負責 hit selection、pointer state、capture 與 cleanup；不在 WndProc 建立 production mesh、不執行 solver、不提交 D3D draw。
- `stocking.h` 已依賴 `renderer_pick.h`／scene geometry 型別；`app.h` 使用完整 stocking patch types，沒有增加另一套平行 patch representation。
- `src/stocking.c` 已列在既有 math-test／application build graph；本輪未改 Makefile、build script、shader compiler、CSO、runtime DLL 或 PE packaging。
- Button up／capture loss 的 cleanup 在清除 owner state 後才 release capture；重入的 capture-change cleanup 可再次呼叫 destroy，destroy API 本身為可重複呼叫。
- `main.c` 在 renderer 與 scene teardown 前清除 app-owned patch owner，未讓 patch arrays 借用的 scene graph 先被銷毀。
- Camera rotation、pan、wheel zoom 的計算路徑未更動。現有相機實機驗收仍需在後續修改中維持。

本輪未從 `native-d3d11-foundation` 複製任何程式碼；只依本 branch 的 `IMPLEMENT_PLAN`、`IMPLEMENT_DETAIL`、`SILK_REF` 與既有 builder contract 完成整合。

## 4. 文件同步

已更新：

- `docs/IMPLEMENT_PLAN.md`：將 Stage 3B 狀態改為 static patch selection lifecycle 已接入，但未經本輪 UCRT64 驗證；明列 deformed picker／drag solver 仍未完成。
- `docs/IMPLEMENT_DETAIL.md`：更新 §4 picker／leg patch／rise patch、§6.4 pointer state、§8.2.3 runtime pointer flow；保留 static rest-pose 與無 solver 的界線。
- `docs/SILK_REF.md`：更新 readiness、native source mapping、current HEAD 及既有 hardware log 適用範圍。
- `docs/WORK_STATUS.md`：記錄 format-string source fix、app-owned patch lifecycle、歷史 log 限制及新的恢復點。
- `docs/LAST_WORK_REPORT.md`：本次完整覆寫。

沒有修改 `docs/WORK_PROMPT.txt`、`tests/compile.log`、`tests/debug.log`、實機 screenshots、`silk.html`、production geometry、renderer 或 HLSL。

## 5. 驗證狀態與限制

### 本輪 source-level checks

- 已由 GitHub branch 讀取並核對修改前後檔案、commit diff 與最新 branch HEAD。
- 已核對 format string 修正前後的行內容與該 commit diff。
- 已核對 app owner、Win32 pointer path、main shutdown 的變更 diff。
- GitHub branch 查無本次 commit 對應的 push workflow run；repository 亦未讀到 `.github/workflows` 目錄，因此沒有可報告的 CI build/test 結果。

### 歷史 UCRT64 evidence（不可外推）

repository 內現存 `tests/compile.log` 是舊 source/test baseline `3bfaf84627afa08aeab1d182072936db513186ad` 的人工紀錄：Debug／Release build 曾成功，各跑過 2,805,269 assertions；舊 row-36 radial diagnostic 為 1,153／1,153 hits、0 misses、min clearance 0.00614155315、max penetration／hull underestimate=0。此記錄包含當時已有的 patch topology regression，但不涵蓋：

1. `tests/math_test.c` 後來增加的 rows 30–36／triangle-interior 35,719-point diagnostic 與 70-ray bucket cross-check；
2. 本輪修正後的最新 test source；
3. 本輪新增的 `app.h`／`win32_app.c`／`main.c` lifecycle changes。

`tests/debug.log` 是舊實機記錄：D3D11 Feature Level 11_1、3,606 frames、正常 cleanup；`renderer.static_geometry` mean 16.3305 ms 只是局部 CPU scope，不能當成 GPU timing、完整 frame time 或 FPS。

### 本輪未執行

目前環境沒有可用的 MSYS2 UCRT64／MinGW target toolchain，也沒有 Windows D3D11 runtime；嘗試取得本地 clone 時網路 DNS 不可用。因此本輪沒有執行：

- `./scripts/build.sh debug`；
- `./scripts/build.sh release`；
- `math_test.exe`、package、PE import audit；
- Windows pointer/capture 實機操作或 D3D11 rendering。

沒有新 log、screenshots 或 runtime result。上述限制不可用舊 log 的 PASS 取代。

## 6. 未解決項目與下一步

1. 在目標 MSYS2 UCRT64 主機先執行 `./scripts/build.sh debug`，確認 format-string parser error 與 macro cascade 消失，並檢查新 lifecycle 的 warnings／errors。
2. 再執行 `./scripts/build.sh release`。兩者都成功後才更新 `tests/compile.log`，並確認 expanded skirt diagnostic 的主要 sample count 為 35,719、70-ray bucket／exhaustive cross-check 成功。
3. 在實機用 static scene 驗證普通腿段／rise hit、BLOCKED surface、background orbit、patch capture／release、capture loss／focus loss／cancel／close cleanup；同時回歸 wheel zoom、pan 與 orbit。此步只驗收 topology selection／lifecycle，不驗收拖拉。
4. 按 Stage 3B 後續規格加入 current/deformed-position picker，與逐 triangle reference 比較 hit distance、surface、triangle 與 barycentric，再考慮 BVH/refit。
5. 建立固定 camera-facing drag plane 與 bounded target，之後實作 CPU reference solver、collision／face correction、rise-copy synchronization、release settling、pose/reflex 及同 substep stocking-contact → skirt transaction。
6. Stage 3A 的裙腰細縫仍未定位。先讀取新 35,719-point diagnostic 的 clearance／penetration／hull-underestimate 與 underlay triangle 結果；若 CPU samples 無異常，才進一步隔離 raster／depth coverage。未取得證據前不調整 collision hull、seam offset 或 draw state。

## 7. 本次 commits

- `05b771d8a03bc5a2f8e0b2a6390c95a3cb031835` — 修復 skirt diagnostic format string。
- `6d120c5930991d2ab477f045ed98db160c647c05` — 新增 app-owned stocking interaction state。
- `c46d5b35d836b4706267cf1e194ab59d65b10256` — 接入 Win32 ordinary／rise patch selection 與 lifecycle cleanup。
- `5ee1ea9e216a33ef9a42a1936a627936797f60ae` — main shutdown 前清理 app-owned pointer／patch state。
- `30d25428c6ae261ba1490fdfff6e872fdd04bb58`、`620a736c418d08ea5b5907c5bf3b7067399d645d`、`da72a2603520084c83119dc6b5023efd0534ff2e`、`66febd401592b58947b574407b027aa197e75ae` — 同步計畫、實作細節、來源索引與工作狀態。

