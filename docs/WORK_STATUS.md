# Native D3D11 專案工作狀態

更新日期：2026-12-19  
目標 branch：native-d3d11-dev  
行為基準：本 branch 的 silk.html；函式／數學索引：docs/SILK_REF.md。本檔保留目前實作與驗證狀態；完整規格及研究分別維護於 IMPLEMENT_PLAN、IMPLEMENT_DETAIL 與 HOSIERY_DENIER_AND_RENDERING。

## 目前已落地

- **CPU geometry／scene owners：**profile／lookup、cropped torso yoke／abdomen、左右 leg skin／hosiery rest charts、canonical rise stitch graph、pelvic saddle、briefs、skirt collision hull／rest geometry／CPU simulation、waistband／hem-facing rest meshes、雙腿 radial colliders。由 caller-thread serial SilkSceneGeometry aggregate 管理、validation 及 reverse destruction。
- **Static diagnostic renderer：**11 組 immutable rest-mesh VB／IB，使用 build-time D3DCompile 產生的 solid.hlsl VS／PS CSO，opaque/no-blend、depth-write enabled、white diagnostic background。這不是正式透明 hosiery/material renderer。
- **Camera rotation／pan：**src/camera.h、src/camera.c 提供 SilkCamera、unit quaternion orientation、world-up yaw、camera-local-right pitch、right/up/forward basis、orthographic MVP 與 right/up pan。Renderer 每 frame 使用同一份 camera state。Win32 已接左鍵 nearest-hit gate（只有 NONE 才 orbit）、右鍵拖曳 pan、mouse-capture／capture-loss／cancel／focus-loss／application-deactivation cleanup、context-menu suppression 與 Escape close。
- **Camera wheel zoom：**`overview_height`、`zoom_factor`（1–8）及 `silk_camera_zoom_at` 已接入 `WM_MOUSEWHEEL`；以游標下、穿過 camera focus 的 view-plane point 作 anchor，zoom 不改變 orientation 或 eye-focus distance=7，pan 的 H/P 與 MVP 使用 zoom 後的 view height。這是 WORK_PROMPT 對 HTML scene-hit zoom anchor 的明確專案覆寫；static picker 不參與 zoom anchor。**實機驗收 PASS（依使用者 2026-12-18 確認）：**wheel up/down、倍率 1–8、游標 anchor、zoom 後 pan、viewport resize、pointer 在非 client 區域時的處理；後續工作只需維持此行為，不重做驗收。
- **Static nearest-hit picker：**src/renderer_pick.h／.c 逐 triangle 掃描 renderer 繪製的 11 組 rest meshes，回傳 nearest NONE／BLOCKED／STOCKING 與 triangle、barycentric、UV、position、normal。新公開的 silk_renderer_build_pointer_ray／silk_renderer_intersect_ray_plane 讓 picker 與 drag input 共用 orthographic mapping；picker 仍是 unaccelerated rest-pose reference，不支援 deformed positions。
- **Skirt fitted-pleat correction：**silk_skirt_sample_fitted_pleat_internal 現使用 HTML 同義的 (sample + 0.109) / 0.144 foldDepth normalization。最新 tests/compile.log 已在 Debug／Release 中執行包含雙 landmark regression 的 math_test，各通過 2,805,269 assertions。這項修正保留；先前 UCRT64 log 已覆核 foldDepth landmark regression，但在腰口 v=1 時 pleating(1)=0 且 drop=0，不會移動 row 36 cut edge，因此不能視為裙腰細縫修正。
- **App-owned stocking input（Stage 3B 部分完成）：**static pick hit ordinary leg／rise 時建立 topology patch；SilkApp.stocking_interaction 同時持有原 pick、patch 與 SilkStockingDrag。button-down 固定 camera-facing plane；mouse move 計算 raw／bounded delta、raw tension、depth offset 與 body-local target，no-tear limit 為 0.918。captured pointer 可移出 client area；resize pending／尺寸不符或輸入無效時保留舊 target。既有 button-up、capture loss、cancel／focus loss、deactivation、close／destroy 與 main shutdown 共同 cleanup 不變。**Target 尚未接 solver，不會改變 mesh；body orientation 目前是 identity。**本次 source/tests 尚待 UCRT64 build，不能沿用既有 compile.log 宣稱通過。
- **較早的獨立字串語法修正（commit `05b771d8a03bc5a2f8e0b2a6390c95a3cb031835`）：**`tests/math_test.c` 第 5418 行 skirt-clearance diagnostic 的 `printf` format string 缺少結束雙引號，已修正。這是先前一個獨立錯誤，並非本次使用者回報的第 4384 行 macro truncation。
- **先前 UCRT64 硬體驗證紀錄（source/test baseline 3bfaf84627afa08aeab1d182072936db513186ad）：**tests/compile.log 記錄 Debug／Release `./scripts/build.sh` 均成功；兩次 math_test 各為 2,805,269 assertions PASS，舊 skirt radial diagnostic 為 samples=1153、hits=1153、misses=0、candidate_triangles=1012294、min_clearance=0.00614155315（column=261、t=0.50、stocking_right triangle=33624）、max_penetration=0、max_hull_underestimate=0。PE import audit 確認正式 app 無 D3DCompiler／MSYS2/MinGW runtime import，shader checker 僅作 build-time dependency 且未 package。這些是 repo 中目標 UCRT64 主機提交的人工紀錄；它們早於本次 tests/math_test.c 擴充，不能作為新 diagnostic 的 PASS。
- **最新實機 Debug log：**tests/debug.log 記錄 D3D11 Feature Level 11_1、4,197 frames、正常 renderer／CPU scene cleanup。renderer.static_geometry mean 16.5204 ms 包含 draw submission／Present，是局部 CPU scope，不是 GPU time、完整 frame time 或 FPS。
- **裙腰／短裙交界視覺缺陷（2026-12-19，已解決）：**最新 tests/test_scene_debug2.png 與 tests/test_scene_release2.png 均已檢視；裙腰交界連續，未再看到先前縫隙露出褲襪。最新 tests/compile.log 的 Debug／Release math_test 各通過 2,805,273 assertions；35,719／35,719 upper-skirt samples 命中、0 misses，70-ray bucket／exhaustive reference check 通過，minimum clearance 0.00567703593、maximum penetration 0、maximum hull underestimate 0。這確認的是本次幾何修正與 diagnostic scene 的裙縫 gate，不代表整個 Stage 3A 正式 renderer／材質已完成。

## 目前尚未完成

- **相機左鍵／stocking interaction 仍是診斷切片：**static rest-mesh nearest-hit、ordinary／rise patch、fixed camera-facing drag plane 與 bounded body-local target input 已 source-integrated，但本次 source 尚待 UCRT64 build／實機拖拉。仍無 deformed-position picking、BVH/refit、stocking solver、contact producer、rise-copy synchronization 或 release settling。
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

1. **Stage 3B input-target build gate：**在目標 MSYS2 UCRT64 執行 ./scripts/build.sh debug 與 ./scripts/build.sh release，確認新增 ray-plane／drag-target tests、既有 35,719-point skirt diagnostic、70-ray exhaustive cross-check 與 package／PE import audit；更新 tests/compile.log。目前 log 的 2,805,273 assertions 與 debug2/release2 screenshots 不涵蓋本次 drag-input source。
2. **Stage 3B dynamic state：**build 通過後，先以同一 interaction trajectory 驗證 plane 固定、viewport 外 pointer capture、0.918 no-tear clamp、raw tension 診斷及 invalid-input transactionality；再建立 current/deformed-position picking、CPU stocking reference solver、rise-copy／normal synchronization、release settling 與 contact producer。維持既有 camera hardware acceptance。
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

- 本輪開始時 branch HEAD 為 6e193037dd6f284e3c4b0eb45fddc3f986521859；input-target source 已提交至 commit c1568c90c8ac8ee29cf94440b1f74601b32ceab6。新 source 尚待目標 UCRT64 Debug／Release build；目前最新 skirt logs／screenshots 僅涵蓋該 drag-input revision 之前的狀態。

## 2026-12-19 最新工作狀態

- **Stage 3A skirt geometry gate：**UCRT64 Debug／Release build 均成功，math_test 各通過 2,805,273 assertions；35,719 samples 全部 hit、0 misses，minimum clearance 0.00567703593、maximum penetration 0、maximum hull underestimate 0；70-ray bucket／exhaustive reference check 通過。最新 Debug／Release 實機圖為 tests/test_scene_debug2.png、tests/test_scene_release2.png，裙腰／短裙交界視覺缺陷已解決。
- **最新 Debug runtime：**Feature Level 11_1、4,197 frames、正常 shutdown；renderer.static_geometry mean 16.5204 ms 僅為局部 CPU scope，不是 GPU time／完整 frame time／FPS。
- **本次 Stage 3B source slice：**新增共用 pointer ray／ray-plane API、fixed camera-facing drag plane、0.918 no-tear bounded body-local target、Win32 mouse-move target update 與兩組 regression tests。這些新 source/tests 尚未由目標 UCRT64 build 或實機拖拉驗收；上述既有 logs 不涵蓋它們。SilkApp.body_orientation 暫為 identity，target 尚無 solver consumer，不會改 mesh。
- **下一步：**先在 MSYS2 UCRT64 執行 ./scripts/build.sh debug、./scripts/build.sh release，確認新 regression 與既有 geometry gates；再實測 pointer capture／drag target，之後才接 current-position picking、CPU solver、rise-copy synchronization、contact 與 release settling。
