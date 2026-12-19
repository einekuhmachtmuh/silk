# Native D3D11 專案工作狀態

更新日期：2026-12-19  
目標 branch：native-d3d11-dev  
行為基準：本 branch 的 silk.html；函式／數學索引：docs/SILK_REF.md。本檔保留目前實作與驗證狀態；完整規格及研究分別維護於 IMPLEMENT_PLAN、IMPLEMENT_DETAIL 與 HOSIERY_DENIER_AND_RENDERING。

## 目前已落地

- **CPU geometry／scene owners：**profile／lookup、cropped torso yoke／abdomen、左右 leg skin／hosiery rest charts、canonical rise stitch graph、pelvic saddle、briefs、skirt collision hull／rest geometry／CPU simulation、waistband／hem-facing rest meshes、雙腿 radial colliders。由 caller-thread serial SilkSceneGeometry aggregate 管理、validation 及 reverse destruction。
- **Static diagnostic renderer：**11 組 immutable rest-mesh VB／IB，使用 build-time D3DCompile 產生的 solid.hlsl VS／PS CSO，opaque/no-blend、depth-write enabled、white diagnostic background。這不是正式透明 hosiery/material renderer。
- **Camera rotation／pan：**src/camera.h、src/camera.c 提供 SilkCamera、unit quaternion orientation、world-up yaw、camera-local-right pitch、right/up/forward basis、orthographic MVP 與 right/up pan。Renderer 每 frame 使用同一份 camera state。Win32 已接左鍵 nearest-hit gate（只有 NONE 才 orbit）、右鍵拖曳 pan、mouse-capture／capture-loss／cancel／focus-loss／application-deactivation cleanup、context-menu suppression 與 Escape close。
- **Camera wheel zoom：**`overview_height`、`zoom_factor`（1–8）及 `silk_camera_zoom_at` 已接入 `WM_MOUSEWHEEL`；以游標下、穿過 camera focus 的 view-plane point 作 anchor，zoom 不改變 orientation 或 eye-focus distance=7，pan 的 H/P 與 MVP 使用 zoom 後的 view height。這是 WORK_PROMPT 對 HTML scene-hit zoom anchor 的明確專案覆寫；static picker 不參與 zoom anchor。**實機驗收 PASS（依使用者 2026-12-18 確認）：**wheel up/down、倍率 1–8、游標 anchor、zoom 後 pan、viewport resize、pointer 在非 client 區域時的處理；後續工作只需維持此行為，不重做驗收。
- **Static nearest-hit picker：**`src/renderer_pick.h`／`.c` 以相同 orthographic camera／zoom span 建立 ray，逐 triangle 掃描 renderer 繪製的 11 組 rest meshes，回傳 nearest `NONE`／`BLOCKED`／`STOCKING` 與 triangle、barycentric、UV、position、normal。左鍵只有 no-hit 才 orbit；前景 surface 阻擋；stocking hit 現依 y 範圍進入 ordinary／rise patch selection。Picker 是 unaccelerated rest-pose reference，不支援 deformed positions。
- **Skirt fitted-pleat correction：**silk_skirt_sample_fitted_pleat_internal 現使用 HTML 同義的 (sample + 0.109) / 0.144 foldDepth normalization。最新 tests/compile.log 已在 Debug／Release 中執行包含雙 landmark regression 的 math_test，各通過 2,805,269 assertions。這項修正保留；先前 UCRT64 log 已覆核 foldDepth landmark regression，但在腰口 v=1 時 pleating(1)=0 且 drop=0，不會移動 row 36 cut edge，因此不能視為裙腰細縫修正。
- **App-owned patch selection lifecycle（Stage 3B 部分完成）：**Win32 static picker hit ordinary leg segment（`0.02 <= y <= 2.72`）時呼叫 `silk_stocking_build_leg_patch`；`y > 2.72` 時呼叫 `silk_stocking_build_rise_patch`。`SilkApp.stocking_interaction` 持有原始 pick 與 patch owner。Button up、capture loss、cancel／focus loss、application deactivation、close／destroy，以及 main shutdown 都經共同 cleanup 釋放兩類 patch arrays；camera gesture 與 stocking selection 互斥，selection move 目前只記錄 pointer 座標，不改 mesh。這只完成 static rest-pose topology selection／capture lifecycle，不是 drag。既有 UCRT64 Debug／Release math_test 各 2,805,269 assertions PASS，包含 topology builder regression；這些歷史 logs 不涵蓋本次新增的 Win32／app lifecycle，也不涵蓋裙腰 multi-row diagnostic。仍無 deformed-position picking、drag plane／target、rise-copy dynamic synchronization、stocking solver 或 release settling。
- **較早的獨立字串語法修正（commit `05b771d8a03bc5a2f8e0b2a6390c95a3cb031835`）：**`tests/math_test.c` 第 5418 行 skirt-clearance diagnostic 的 `printf` format string 缺少結束雙引號，已修正。這是先前一個獨立錯誤，並非本次使用者回報的第 4384 行 macro truncation。
- **本次 rise-patch regression 語法修正（source-only，尚待 UCRT64 build）：**目前 `silk_test_stocking_rise_patch()` 在第 4384 行開始的最後一個 `SILK_TEST_CHECK` 被截斷於 `patch.copy_count ==`，其後緊接的 `#define` 文字未能形成獨立的 top-level directive line。已恢復 `== 0u);`、`return 1;` 與函式結尾 `}`。這符合 `silk_stocking_destroy_rise_patch()` 對非 NULL owner 執行 `free` 後以 `memset` 清零的實際 postcondition。`silk_test_scene_geometry_owner()` 仍呼叫 ordinary／rise patch regression，`main()` 仍呼叫 scene-owner test；未刪除或個別修改後續 unused-function warnings。這些 warnings 應在 parser 恢復後重新判讀。**本次沒有目標 UCRT64 compiler，修正尚未經實際 build/test 驗證。**
- **先前 UCRT64 硬體驗證紀錄（source/test baseline 3bfaf84627afa08aeab1d182072936db513186ad）：**tests/compile.log 記錄 Debug／Release `./scripts/build.sh` 均成功；兩次 math_test 各為 2,805,269 assertions PASS，舊 skirt radial diagnostic 為 samples=1153、hits=1153、misses=0、candidate_triangles=1012294、min_clearance=0.00614155315（column=261、t=0.50、stocking_right triangle=33624）、max_penetration=0、max_hull_underestimate=0。PE import audit 確認正式 app 無 D3DCompiler／MSYS2/MinGW runtime import，shader checker 僅作 build-time dependency 且未 package。這些是 repo 中目標 UCRT64 主機提交的人工紀錄；它們早於本次 tests/math_test.c 擴充，不能作為新 diagnostic 的 PASS。
- **最新實機 Debug log：**tests/debug.log 記錄 D3D11 Feature Level 11_1、3,606 frames、正常 renderer／CPU scene cleanup。renderer.static_geometry mean 16.3305 ms 包含 draw submission／Present，是局部 CPU scope，不是 GPU time、完整 frame time 或 FPS。
- **裙腰／短裙交界視覺缺陷（2026-12-19，仍未解決）：**目前 `src/renderer.c` 的 opaque diagnostic draw order 已是 skirt → hem-facing → waistband，且符合 `silk.html` 的 object order；兩張實機圖 `tests/test_scene_debug1.png`、`tests/test_scene_release1.png` 仍在裙面上緣顯示兩處黑色細縫。先前 1,153-point triangle-ray test 僅取樣 render_mesh row 36，不能排除更低的裙面 rows、triangle interior、raster coverage 或 depth overlap；畫面也不能單獨確證黑縫材質必為 tights。`tests/math_test.c` 現已擴充至 rows 30–36 的 vertices／horizontal edge midpoints，以及每個上緣 render triangle 的 centroid／三個內部 barycentric points，預期 35,719 samples；底層八組 indexed meshes 以 128 個 y buckets 加速候選查詢，另以 70 條固定 reference rays 將 bucket 結果與 exhaustive scan 的 candidate count／support radius／mesh／triangle identity 交叉比對，並輸出 skirt row／column／triangle、sample kind／point 與 underlay mesh／triangle。**新 diagnostic 尚未在目標 UCRT64 執行，`tests/compile.log` 仍是舊版 1,153 samples 的紀錄；因此本次不能聲稱幾何定位完成或視覺缺陷已修正。**foldDepth correction 在 v=1 不影響 cut edge；不先盲改 hull、seam offset 或 render state。

## 目前尚未完成

- **相機左鍵／stocking selection 仍是診斷切片：**static rest-mesh nearest-hit 已接上 ordinary／rise topology patch builder，並有 app-owned pick／patch owner 與 pointer capture cleanup；但新 Win32 lifecycle 尚未編譯或實機驗收。仍無 deformed-position picking、BVH/refit、drag plane／target、stocking dynamic solver、contact producer、copy synchronization 或 release settling。
- Wheel zoom 暫以通過 camera focus 的 view plane 錨定，這是 WORK_PROMPT 的 project override，不是 HTML scene-hit anchor。相機六項實機操作已由使用者驗收 PASS，未來只維持相容；picker 仍是逐 triangle static rest-pose scan，尚無 benchmark。先前 compile.log 已涵蓋 rise-patch builder 與舊版 row-36 triangle-ray diagnostic；不涵蓋目前新增的 35,719-point diagnostic／70-ray exhaustive bucket cross-check，也不涵蓋正式材質 renderer、dynamic pose 或 skirt runtime integration。
- 尚非完整 full-body skin；pose/reflex runtime、display/fixed-step loop、stocking contact producer、同 substep skirt coupling、dynamic skirt render flush／hem-facing regeneration 未接通。
- Renderer 未上傳 UV／rest wale／stretch／dynamic positions；尚無 HTML-faithful skin／hosiery／skirt shaders、textures、正式 C/HLSL material ABI／reflection manifest、transparent hosiery blend、far/near leg ordering、per-leg back/front passes、intact-yarn shadow、hem／waistband material passes。
- 尚無可支持黑色 120D 褲襪精確 IOR、DPF、fibre diameter、roughness、孔隙率或 transmission 的直接量測；不得把醫療壓力襪、一般 knitted textile 或其他 denier 數值直接外插。

## 材料研究決策

- 固定需求仍是黑色 120D、elastic 65、HTML 預設短裙。HTML 的 0.246 + 0.0060 × 120 = 0.966 是 source shader visual heuristic，不是實測 coverage／opacity／transmission。
- Denier 是 yarn linear density；120D = 13.333 tex = 133.333 dtex = **1.333333×10⁻⁵ kg/m**。保留 declared_yarn_denier=120 作產品／供應鏈標籤；yarn-level physics 使用 yarn_linear_density_kg_per_m，shell／patch physics 另需 kg/m² 面密度及針織幾何，不能由 120D 單獨推算。
- Morooka et al. (1998) 的褲襪腿部圓筒線圈幾何模型指出 loop geometry 依腿部半徑、yarn diameter、course／wale、covered height 與 course yarn length 等量變化；Cherradi et al. (2022) 示範以實驗紗線力學與 loop geometry 建立 nonlinear 3D beam knit model，並以 tensile test 驗證。Ishizawa et al. (2004) 研究 pantyhose single-covered yarn，指出 covering level 會影響 sheerness，並以 knee-to-ankle lightness-difference mean／standard deviation 評估視覺印象。以上研究支持保留 yarn construction／covering level、針織幾何及獨立光學量測，不提供本專案黑色 120D 的 IOR、F0、roughness 或 transmission 常數。
- ISO 1144:2016 是 Tex System 官方線密度換算標準，ISO 公開頁面記載 2021 review 後確認仍為 current。
- Laplanche et al. (2014) 是五款黑色 class II compression stockings 的反射色度方法；T_v=L_b*/L_w* 不是 spectral transmittance／BTDF／porosity／shader alpha。Lozo et al. (2022) 的 120 dtex=108D，不能誤當本專案 120D=133.333dtex。文獻外推限制、期刊審查資訊及引用 URL 已列入 HOSIERY_DENIER_AND_RENDERING.md §§6.10–6.13、Phase 1 與 References [22]–[27]。
- **HOSIERY_DENIER_AND_RENDERING.md 完整性覆核：**本次重新讀取該檔，檔案存在且結尾、章節與 References [22]–[27] 均連貫，未見截斷或未完成段落；本次不需重寫該文件。Denier／紡織參數與渲染光學量的限制仍依該檔。

## 後續工作順序

1. **裙腰細縫定位（Stage 3A visual gate）：**先在目標 UCRT64 對最新 `tests/math_test.c` 執行 `./scripts/build.sh debug` 與 `./scripts/build.sh release`，更新 `tests/compile.log`。新診斷預期輸出 35,719 samples，含 rows 30–36 的 vertices／horizontal edge midpoints 與上緣 indexed triangles 的四個 interior samples；舊 log 的 1,153-point PASS 不涵蓋新程式。依最小 clearance、最大 penetration／hull underestimate 與 row／column／underlay triangle 定位後才決定是否調整 skirt surface／hull；若 CPU geometry samples 無異常但實機縫隙仍在，再隔離 raster/depth coverage。
2. **Stage 3B dynamic picking／drag：**app-owned static patch selection／capture lifecycle 已 source-integrated；先在目標 UCRT64 對最新 HEAD 驗證 Debug／Release build。其後把 picker 改為讀取當前 renderer deformed positions，建立固定 camera-facing drag plane／bounded body-local target，再實作 CPU reference solver、rise-copy synchronization、release settling 與 contact state；維持已驗收 camera controls。
3. 建立 deformed-position picking，與逐 triangle rest/reference path 比較 hit distance、surface、triangle、barycentric；再評估 BVH/refit。
4. 接入 CPU stocking solver、pose/reflex、fixed-step stocking contact → skirt transaction 與 dynamic skirt render flush。
5. 依 silk.html baseline 建立正式 hosiery vertex/resource ABI、transparent blend／depth-write、far/near per-leg order、back/front passes、intact-yarn shadow 及 skin/skirt materials；以實物紗線 COA、幾何、力學與光學量測校準物理／渲染值。
6. 任何 shader optimization 先遵守 docs/D3D_11_1_OPT_GUIDE；沒有 pass/state 等價性與效能證據前，不將候選近似標為已採納。

## 不可變更的工作限制

- 黑色 120D、elastic 65、default skirt；no hand/glove、no tears/holes/repair；保留完整 hosiery coverage 與 garment/skin contact。
- 白色 diagnostic clear color 暫時保留，移除時機由使用者決定；它不能作透明材質校準背景。
- Build 唯一入口 scripts/build.sh；UCRT64／D3D11.1 FL 11_1；runtime 不讀 HLSL source，正式 app 不連結 D3DCompiler，不匯入 MSYS2 runtime。
- 人工 logs 的結果只適用於其實際涵蓋的 source／tests；後續 source/test 變更不可沿用舊 PASS。
- 既有程式修改須遞迴檢查 consumer、ownership、ABI、cleanup、build graph 與文件。foundation branch 僅供比較，先按本專案 scope、HTML 語意與本分支規格過濾，禁止大段照抄。

## 本次工作恢復點

- 2026-12-19：裙腰 diagnostic source 為 `634ba47a473cabf43d83f561546dcd76978f3b3c`；本輪修正 format-string build blocker（`05b771d8a03bc5a2f8e0b2a6390c95a3cb031835`），並完成 app-owned ordinary／rise patch selection lifecycle（`6d120c5930991d2ab477f045ed98db160c647c05`、`c46d5b35d836b4706267cf1e194ab59d65b10256`、`5ee1ea9e216a33ef9a42a1936a627936797f60ae`）。已同步 IMPLEMENT_PLAN、IMPLEMENT_DETAIL、SILK_REF。**本輪沒有目標 UCRT64 build／test，未更新 compile.log、debug.log 或 screenshots。**本次另修復 `silk_test_stocking_rise_patch()` 第 4384 行被截斷的 `SILK_TEST_CHECK`、測試函式回傳與結尾；該錯誤與較早的第 5418 行 format-string 修正是不同問題。此修正仍待目標 UCRT64 build/test。下一步在目標主機先執行 `./scripts/build.sh debug` 與 `./scripts/build.sh release`，確認兩處語法及新 Win32 lifecycle，再讀取 35,719-point skirt diagnostic／70-ray cross-check；若無法通過，先修正 build/test regression，不改 production geometry。
## 2026-12-19 最新工作狀態

- 最新已提交人工 tests/compile.log：UCRT64 Debug／Release build 均成功，math_test 各 2,805,270 assertions；35,719/35,719 skirt upper-band samples 命中 underlay、0 misses，70-ray bucket／exhaustive reference check 通過。但 minimum clearance -0.000273275128、maximum hull underestimate 0.00264084316，定位於 row 33／column 235、skirt triangle 38486、stocking_right triangle 33025。
- 最新 tests/debug.log：D3D11 Feature Level 11_1、1,379 frames、正常 shutdown；renderer.static_geometry mean 16.1607 ms 是局部 CPU scope，不是 GPU／完整 frame time。repository 兩張 Debug／Release 圖已檢視，裙面上緣仍有相同兩處黑縫。
- 本輪修改 src/skirt.h／src/skirt.c，加入 SILK_SKIRT_HULL_NATIVE_WAIST_MARGIN=0.006，僅乘 waistFit(y) 額外加入 native hull padding；HTML 原始 padding 公式不變。tests/math_test.c 新增 zero-miss、minimum-clearance ≥ -1e-5、maximum-hull-underestimate ≤ 1e-5 的 regression gates。
- 新 margin 會傳遞影響 hanging support、fittedPleat、outer skirt rest mesh、simulation rest positions、render mapping、waistband／hem-facing；相關 owner／API／ABI 未改，camera、renderer state、build graph、shader 未改。以上新 source/test 尚未由目標 UCRT64 執行；不要引用現有 compile.log 宣稱修正已通過。
- 下一步：在目標 UCRT64 執行 ./scripts/build.sh debug、./scripts/build.sh release，確認新的 clearance gates 與既有 70-ray cross-check；若通過，再用相同構圖擷取修正後的 Debug／Release 實機圖。Stage 3A 仍未完成；Stage 3B 仍只有 static patch selection lifecycle，沒有 deformed picking／drag solver。
