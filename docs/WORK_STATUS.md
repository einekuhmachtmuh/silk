# Native D3D11 專案工作狀態

本檔是短版恢復索引；source／數值契約以 docs/IMPLEMENT_DETAIL.md 為準，執行順序以 docs/IMPLEMENT_PLAN.md 為準，原始 HTML 函式索引以 docs/SILK_REF.md 為準。

## 目前已落地

- **CPU geometry／scene owners：**profile／lookup、torso、左右 leg skin／hosiery rest charts、canonical rise stitch graph、pelvic saddle、briefs、skirt hull／rest geometry／CPU simulation、waistband／hem-facing meshes 與雙腿 radial colliders；由 serial SilkSceneGeometry aggregate 管理、驗證及 reverse destruction。
- **Static diagnostic renderer：**11 組 immutable rest-mesh VB／IB，opaque/no-blend、depth-write enabled、white diagnostic background；正式透明 hosiery／material renderer 尚未完成。
- **Camera：**quaternion free yaw/pitch、orthographic MVP、right-button screen-space pan、cursor-anchored wheel zoom（1–8）已接入；既有 wheel／pan／orbit／resize 等實機驗收維持 PASS。
- **Picker／current-state ownership：**stocking mesh 現有 immutable rest_positions／rest_normals 及 mutable positions／normals；builder 配置 current buffers 並複製 rest state，scene 在 rise graph 完成後同步 current rise-copy normals。nearest-hit picker 對 hosiery 使用 current buffers；blocking geometry 維持各 mesh 自身 arrays。
- **Stocking input／CPU reference：**ordinary／rise patches、app-owned drag lifecycle、camera-facing plane、0.918 no-tear target 與 pointer capture 已接通。CPU solver source 包含 90 Hz integration、own／peer radial collision、ordinary five-sample face correction、velocity reconciliation、U seam、rise canonical-copy exact fan-out、release park 與 y>2.54 contact deposit。`silk_stocking_update_derived_data` 也已實作 ordinary tangent-frame／rise graph edge strain、current chart normals／U／saddle seams、joined rise normals 與 current bounds；兩 chart outputs 經 staging／finite checks 後 atomic commit。`SilkStockingMesh` 新增 pose-epoch rest bounds，fixed-step 期間保持穩定，pose update 若改動 rest geometry 必須同步重算，park 時恢復 current bounds。新增 collision／derived-data regression source 均尚未在目標平台 build／run。**使用者先前回報的互動 PASS 僅限** hosiery hand cursor／release restore 及非 hosiery move cursor／background pan，不代表 solver 或可見形變 PASS。
- **裙腰幾何：**35,719-point upper-skirt diagnostic、70-ray bucket／exhaustive cross-check 與裙腰交界視覺 gate 已通過；詳見既有 compile log／已歸檔圖片。

## 目前尚未完成

- `silk_stocking_step_cpu_reference` 與 `silk_stocking_update_derived_data` 都已有 CPU source，可由 C regression 呼叫；但尚未接入 Win32／main fixed-step loop。
- Stocking contact producer 已實作 source，但 main loop 尚未每個 fixed substep 執行 clear → stocking solver/contact deposit → skirt solver；post-substep derived-data helper 也尚未由 frame loop 呼叫。
- Dynamic renderer upload、current-state GPU buffer、BVH/refit、main fixed-step transaction、dynamic skirt flush／hem-facing regeneration 尚未接通。
- 正式 HTML-faithful skin／hosiery／skirt material、textures、transparent hosiery blend、far／near leg ordering、per-leg back/front passes 與 intact-yarn shadow 未完成。
- 最新人工 `tests/compile.log`（commit `4ac71a8`）的 Debug／Release `math_test` baseline 各為 **2,821,477 assertions**；`tests/debug.log` 記錄 **345 frames**。兩者均早於 derived-data source commits 及本輪 regression，不能宣稱本輪 PASS。人工 logs 不由助理改寫。

## 材料研究決策

- 固定需求仍是黑色 120D、elastic 65、HTML 預設短裙。HTML 的 0.246 + 0.0060 × 120 = 0.966 是 source shader visual heuristic，不是實測 coverage／opacity／transmission。
- Denier 是 yarn linear density；120D = 13.333 tex = 133.333 dtex = **1.333333×10⁻⁵ kg/m**。保留 declared_yarn_denier=120 作產品／供應鏈標籤；yarn-level physics 使用 yarn_linear_density_kg_per_m，shell／patch physics 另需 kg/m² 面密度及針織幾何，不能由 120D 單獨推算。
- Morooka et al. (1998) 的褲襪腿部圓筒線圈幾何模型指出 loop geometry 依腿部半徑、yarn diameter、course／wale、covered height 與 course yarn length 等量變化；Cherradi et al. (2022) 示範以實驗紗線力學與 loop geometry 建立 nonlinear 3D beam knit model，並以 tensile test 驗證。Ishizawa et al. (2004) 研究 pantyhose single-covered yarn，指出 covering level 會影響 sheerness，並以 knee-to-ankle lightness-difference mean／standard deviation 評估視覺印象。以上研究支持保留 yarn construction／covering level、針織幾何及獨立光學量測，不提供本專案黑色 120D 的 IOR、F0、roughness 或 transmission 常數。
- ISO 1144:2016 是 Tex System 官方線密度換算標準，ISO 公開頁面記載 2021 review 後確認仍為 current。
- Laplanche et al. (2014) 是五款黑色 class II compression stockings 的反射色度方法；T_v=L_b*/L_w* 不是 spectral transmittance／BTDF／porosity／shader alpha。Lozo et al. (2022) 的 120 dtex=108D，不能誤當本專案 120D=133.333dtex。文獻外推限制、期刊審查資訊及引用 URL 已列入 HOSIERY_DENIER_AND_RENDERING.md §§6.10–6.13、Phase 1 與 References [22]–[27]。
- **HOSIERY_DENIER_AND_RENDERING.md 完整性覆核：**本次重新讀取該檔，檔案存在且結尾、章節與 References [22]–[27] 均連貫，未見截斷或未完成段落；本次不需重寫該文件。Denier／紡織參數與渲染光學量的限制仍依該檔。

## 後續工作順序

1. 先在目標 MSYS2 UCRT64 執行 `./scripts/build.sh debug`、`./scripts/build.sh release` 並執行 `math_test`，檢查 collision 與 derived-data 新增 assertions；若失敗，依實際 compiler／assertion 結果修正。人工 logs 保持原樣，新的結果由使用者依既定流程更新。
2. 驗證 bounds builder／scene owner／solver validation／ordinary-release park／rise-release park 的新欄位生命週期；目前 source 已包含對應 assertions，尚未執行。
3. 接入 main frame loop：display dt、1/90 accumulator、每步 contact clear → stocking CPU solver/deposit → skirt CPU solver，以及 all-substeps 後一次 `silk_stocking_update_derived_data`。保留 display-frame reflex 與 fixed-step physics 的時間邊界。
4. 再實作 pose/reflex、Win32 release／capture-loss settling lifecycle、dynamic stocking/skirt renderer upload、current-state picker／bounds coherence 與 skirt render flush；完成後才能進 visible deformation 驗收。
5. 凍結 CPU correctness baseline 後才評估 BVH/refit、CPU parallelism 或 GPU simulation；shader 工作先讀 docs/D3D_11_1_OPT_GUIDE 並回查 Microsoft 官方文件。

## 不可變更的工作限制

- 黑色 120D、elastic 65、default skirt；no hand/glove、no tears/holes/repair；保留完整 hosiery coverage 與 garment/skin contact。
- 白色 diagnostic clear color 暫時保留，移除時機由使用者決定；它不能作透明材質校準背景。
- Build 唯一入口 scripts/build.sh；UCRT64／D3D11.1 FL 11_1；runtime 不讀 HLSL source，正式 app 不連結 D3DCompiler，不匯入 MSYS2 runtime。
- 人工 logs 的結果只適用於其實際涵蓋的 source／tests；後續 source/test 變更不可沿用舊 PASS。
- 既有程式修改須遞迴檢查 consumer、ownership、ABI、cleanup、build graph 與文件。foundation branch 僅供比較，先按本專案 scope、HTML 語意與本分支規格過濾，禁止大段照抄。

## 本次工作恢復點

- Repository：einekuhmachtmuh/silk；branch：native-d3d11-dev。
- 本次開始 HEAD：d9b2a63874cee8deb2e209ea449f1a8e53d282d5。本輪加入 SilkStockingMesh.positions／normals mutable CPU buffers，current rise-copy normal initialization 與 current-state picker path；新增對應 regression tests。
- 當時 source／tests 未在 UCRT64 編譯或實機執行；該時點 tests/compile.log 記錄 2,805,324 assertions。後續人工更新的最新 log 為 2,805,347 assertions；本輪新增 solver source／tests 仍未由該 log 覆蓋。

## 2026-12-19 最新工作狀態

- **最新人工 UCRT64 build baseline：**`tests/compile.log` 的 Debug／Release `math_test` 各通過 2,821,477 assertions；35,719／35,719 skirt samples hit、0 misses，70-ray bucket／exhaustive cross-check 通過，minimum clearance 0.00567703593、maximum penetration 0、maximum hull underestimate 0。這份 log 來自 commit `4ac71a8`，早於後續 derived-data production commits 與本輪 derived-data tests，不能代表目前 HEAD。
- **最新人工 Debug runtime baseline：**`tests/debug.log` 記錄 Feature Level 11_1、345 frames、正常 shutdown；`app.message_pump` mean 1.2060 ms、`renderer.static_geometry` mean 15.6862 ms，均為局部 CPU timing scope，不是 GPU time／完整 frame time／FPS。這份 log 同樣早於 derived-data source。
- **Source implementation：**rest/current arrays 分離、current-state picker、ordinary／rise CPU fixed-step solver、own／peer radial projection、face correction、rise canonical-copy exact fan-out、release settling／park、stocking-to-skirt contact producer，以及 `silk_stocking_update_derived_data`（ordinary／rise strain、current normals／seams、joined rise normals、current bounds）均已有 source。`rest_bounds_center/rest_bounds_radius` 保存 pose-epoch rest bounds；fixed-step 期間保持穩定，rest geometry 改變時須由 pose update 重算，release park 會同步恢復 current bounds。
- **Regression source：**collision regression 及 derived-data ordinary／rise、bounds containment、normal／stretch seam propagation、failure atomicity、release bounds restore tests 均在 `tests/math_test.c`；derived-data 新 assertions 尚未在目標 UCRT64 執行。
- **Runtime 尚未接線：**main accumulator、每 substep contact clear → stocking solver/deposit → skirt solver、post-substep derived-data call、pose/reflex、Win32 release settling lifecycle、dynamic stocking/skirt renderer upload、skirt render flush 均未完成；renderer 仍畫 immutable rest meshes，沒有 visible hosiery deformation。
- **實機互動：**Debug／Release hosiery hand cursor／release restore 及非 hosiery move cursor／background pan PASS 是使用者先前回報，未由本輪重新測試，亦非 cloth deformation 驗收。
- **下一步：**先在目標 MSYS2 UCRT64 執行 Debug／Release build 與 `math_test`，依新 regression 的實際結果修正；其後才接 main fixed-step transaction 與 post-substep derived data。人工 logs 不由助理改寫。
## 2026-12-19 本輪 CPU integration slice

- 本輪開始 HEAD：afbe17f739636cd4d389103c0361da304ea3a5b1；程式碼／regression source commits：ad378e40、f7ec6401、5646f0df、f78d6f8d、c21b6a78、af0d038c、a042aaa2（均在 native-d3d11-dev）。
- src/stocking.h/.c：新增 drag solver state、silk_stocking_step_cpu_reference 與 silk_stocking_end_drag。範圍限於 ordinary／rise integration、one-sided rest-normal restriction、ordinary U seam／rise copy synchronization，以及 release park。
- tests/math_test.c：新增 ordinary／rise step、rise copy equality、invalid dt rejection、release park／rest restore 的 regression source；已納入 silk_test_scene_geometry_owner。本輪未實際執行。
- 最後人工測試 baseline（修改 solver source/tests 以前）：tests/compile.log 的 Debug／Release math_test 各通過 2,805,347 assertions；35,719／35,719 samples hit、0 misses，70-ray bucket／exhaustive cross-check 通過，minimum clearance 0.00567703593、maximum penetration 0、maximum hull underestimate 0。不得把此數字當成本輪新增 tests 的結果。
- 最後人工 runtime baseline：tests/debug.log 記錄 Feature Level 11_1、701 frames、正常 shutdown；app.message_pump mean 1.0710 ms、renderer.static_geometry mean 15.6407 ms，均是局部 CPU timing scopes，不是 GPU time／完整 frame time／FPS。
- GitHub push workflow run 與 commit status 查詢均無結果；本輪沒有 CI build。當前執行環境沒有 MSYS2 UCRT64／Windows D3D11.1 runtime，故無法替本輪程式碼完成目標平台 build。
- 沒有索取或分析實機圖片；舊有 pointer cursor／pan PASS 仍僅為使用者先前回報，不是本輪 solver／visible deformation 驗收。
- 下一步先在目標 UCRT64 執行 Debug／Release build；發現任何 compile/test failure 先修正，再進入 radial／face collision。

## 2026-12-19 CPU collision continuation

- 本輪開始 HEAD：637ce280c276afb65b6dfd9897635c0ac6b654d6；目前修改位於 native-d3d11-dev。
- 使用者提供的失敗：Debug math_test 編譯與兩個 solid.hlsl shader compile 已成功，但 silk_test_stocking_cpu_reference_step 在 rise chart-copy 的 position.z equality assertion 失敗。該輸出是修改前的結果，不能代表本輪修正後狀態。
- 根因：silk.html 的 rise stitch key 將每個 rest coordinate 乘 1e5 後 round，copies 可有細微不同 rest positions；HTML 以第一個 copy 作 canonical representative，所有 chart copies 複製該 representative 的 exact current position。舊 C solver 卻逐 copy 計算各自的 rest_position + displacement，造成不同 z。
- 程式修改：src/stocking.h 增加 ordinary／rise node 的 previous_position，並讓 CPU reference 明確接收 const SilkLegColliders *；src/stocking.c 實作 own／peer radial projection、peer previous-direction 與 zero-distance fallback、ordinary quad 的 AB／AC／AD／ABD／ACD face samples、最多三輪 face correction、每輪重新投影 nodes、collision displacement／velocity reconciliation，以及 canonical rise representative exact fan-out。沒有接 main frame loop 或 GPU solver。
- Regression 修改：tests/math_test.c 六處 solver call 均傳入 scene colliders；rise copy test 會確認 fixture 含不同 rest copy，並逐分量要求各 current copy 與 representative exact equality。
- 文件修改：更新 docs/IMPLEMENT_DETAIL.md §§4.6–4.7、docs/IMPLEMENT_PLAN.md Stage 3B、src/stocking.h API contract；本狀態檔新增本節。
- 未修改：tests/compile.log、tests/debug.log、HLSL、Makefile、build scripts、renderer、main frame loop。沒有依賴 native-d3d11-foundation 大段移植程式；本輪按本分支 silk.html 與專案規格實作。
- 驗證限制：本輪未執行目標 MSYS2 UCRT64 Debug／Release build，也未執行修改後 math_test 或碰撞 fixtures；因此目前只能標示為 source implemented／not yet verified。先前使用者提供的 build failure 是修改前結果，不可用作修改後 PASS。
- 未完成：contact deposit、strain、normals／seams／bounds、pose/reflex、release lifecycle 接線、main fixed-step loop、dynamic renderer upload 與 skirt coupling；目前仍沒有可見 hosiery deformation。

## 2026-12-19 CPU stocking-to-skirt contact bridge

- 本輪開始 HEAD：fa015a1ed3cbed222e92b8a142a27efaa04dee8c（native-d3d11-dev）；以本分支 silk.html、docs/SILK_REF.md §§5.4／14.7.4、docs/IMPLEMENT_DETAIL.md §§4.11／5.4 為語意依據，未從 foundation branch 搬入程式。
- src/stocking.h：silk_stocking_step_cpu_reference 增加 borrowed mutable struct SilkSkirtCollisionHull *contact_hull 參數；forward declaration 避免將 skirt implementation header 引入 public stocking header。
- src/stocking.c：include skirt.h；step 開始即驗證 contact owner、arrays、sample_count 與 finite center_z；ordinary patch 每個 node 取 correction 後 current position，rise patch 每個 canonical representative 取 position，只有 y>2.54 時呼叫 silk_skirt_deposit_collision_contact。執行點在 radial／face correction、ordinary U seam／rise exact-copy fan-out 之後，release age／park 之前。Solver 不清除、不擁有 hull，也沒有額外 runtime allocation。
- tests/math_test.c：六個既有 solver call sites 全數傳入 contact hull；測試使用 scene hull 的 shallow view，借用原 hanging array，以本地 zero-radius／contact arrays 形成 deterministic deposit fixture；ordinary／rise 各驗證 deposit 非空，且每個 1/90 s substep 先 clear 再 step；另驗證 null contact hull 在 solver state 初始化前即被拒絕。這些 assertions 是 source-only，未在本輪執行。
- 文件：更新 IMPLEMENT_DETAIL §§4.6／4.11／5.4、IMPLEMENT_PLAN Stage 3B／4、SILK_REF §12.2、WORK_STATUS 與本報告。未改 tests/compile.log、tests/debug.log、HLSL、Makefile、build scripts、scene builder、main loop 或 renderer。
- 影響檢查：repository 目前六個 solver consumers 均在 tests/math_test.c 並已更新；src/main.c 尚未呼叫此 API。Struct layout 未變，API function signature 改變且所有已知呼叫點更新。Hull storage 由 scene／caller 管理，必須存活至 step 返回；tests 的 shallow view 不呼叫 destroy。Deposit 在 park 前執行，因此 release 最後一個 substep 可更新 contact field；rise chart copies 只 deposit canonical representative 一次。
- 驗證限制：HEAD fa015a1 的人工 logs 是本輪修改前 baseline（Debug／Release math_test 各 2,818,066 assertions）；不能用來宣稱本輪 source／tests PASS。當前環境無 MSYS2 UCRT64／Windows D3D11.1，未執行本輪 build、math_test 或 runtime。沒有要求實機圖片；本輪只新增 CPU contact path，尚無 visible deformation。
- 下一步：目標平台 Debug／Release build；radial／face numerical fixtures；strain／current normals／seams／bounds；最後才接 main fixed-step loop、skirt step 與 post-substep flush。

## 2026-12-19 stocking radial／face regression source slice

- 本輪開始 HEAD：36f7a1b6b8d0cc454110efbb964f62888984af78（native-d3d11-dev）。新增測試 source 位於 tests/math_test.c；helper silk_test_stocking_cpu_collision_regressions 已納入 silk_test_scene_geometry_owner。
- 新增 fixture：own radial +0.005 padding；peer +0.010 padding；非均勻 angular profile 下的 previous-direction re-sampling；current／previous direction near-zero 與 deterministic fallback；AB、AC、AD、ABD、ACD 五種 sample 的參與頂點共同修正；AB→AC in-place 次序與三輪上限；無 sample 觸碰時 early exit。
- Fixture 隔離：兩份 mesh current positions、左右 collider row arrays 與 hull radius/contact arrays 均為 test-owned allocation；只借用 scene rest positions、其他 immutable geometry 與 hull hanging pointer。測試清理 patch 與所有 private allocations，不修改 scene-owned mesh、colliders 或 contact hull。沒有改 production src／public headers／ABI／build scripts／main loop／renderer。
- 文件同步：IMPLEMENT_PLAN §12–13、IMPLEMENT_DETAIL §§4.6–4.7、SILK_REF §12.2、LAST_WORK_REPORT 已更新；tests/compile.log 與 tests/debug.log 保持原樣。
- 參考本分支 silk.html／SILK_REF 與目前 CPU solver，未從 native-d3d11-foundation 複製程式碼。Height-row／angular interpolation 仍由既有 silk_test_geometry_leg_colliders 覆核；新增 solver fixtures 著重 padding／fallback／face correction。
- **驗證限制：**新 fixtures 僅已寫入 source，尚未在 UCRT64 編譯或執行。查詢此 commit 的 GitHub push workflow runs 未找到 run；目前不能宣稱 compile／test PASS。最新人工 compile baseline 仍是 Debug／Release 各 2,818,258 assertions；runtime log 為 306 frames，兩者均早於本輪測試。
- **恢復位置：**先在目標 MSYS2 UCRT64 執行 ./scripts/build.sh debug、./scripts/build.sh release 並執行 math_test。若數值 fixture 失敗，先確認 source expectation 與 actual collider sample，再修正；通過後實作 strain、current normals／seams／bounds，之後才接 main fixed-step／skirt coupling。


## 2026-12-19 斷線提交核對與 derived-data 收尾（本輪最新）

- Repository：`einekuhmachtmuh/silk`；working branch：`native-d3d11-dev`。
- **斷線前狀態核對：**上一份 `LAST_WORK_REPORT.md` 記載 HEAD `36f7a1b6b8d0cc454110efbb964f62888984af78`；實際分支之後還有人工 log commit `4ac71a81c9ac0b48f894e3c78ce050e9d813740f`，以及四個連續 source commits：`46e69c5909012da99d7ffab553086d049e7ecc99`（current normals／bounds rebuild）、`116f69dbab2fffdc6d28bd9ee50a3bc995fad52a`（公開 geometry API）、`98ed38d668ecac887317f64b6775e434f2f6e4f0`（ordinary／rise strain 與 derived-data transaction）、`6b1437374a6f9e27167abc981e61567e323dbc7f`（公開 stocking derived-data API）。這些提交均已存在於本分支，但舊 report／status／plan 尚未記載；已逐一讀取 commit diff 及 parent chain。`native-d3d11-foundation` 僅作參照，本輪沒有從該分支複製程式碼。
- **本輪 source 修正：**`SilkStockingMesh` 新增 pose-epoch `rest_bounds_center/rest_bounds_radius`；builder 初始化、geometry empty validation、scene empty／validation、solver input validation 均同步更新。普通與 rise release park 在還原 positions／normals、清零 stretch 時，也同步將 current bounds 還原至當前 rest bounds。未來 pose update 若移動 rest chart positions，必須同步重算 rest bounds。這修正了 derived-data 已更新 bounds、但 park 未還原 bounds 的 lifecycle mismatch。
- **本輪 regression source：**`tests/math_test.c` 新增 ordinary／rise strain、current normals／U seam、joined rise-copy normal／stretch equality、current bounds containment、NaN input failure atomicity，以及普通／rise park bounds restore assertions；stocking mesh builder 另測 rest bounds 初始化與 failure-empty state。所有新 assertions 尚未執行。
- **遞迴影響檢查：**已檢查 `geometry.h/c`、`scene.h/c`、`stocking.h/c`、`renderer_pick.c/h`、`renderer.c/h`、`main.c`、`win32_app.c`、`app.h` 與 `tests/math_test.c` 的 `SilkStockingMesh` consumers／field access。空 owner、builder／destroy、scene validation、solver validation、release park 及 regression fixture 均已更新；renderer／picker 只讀 mesh pointers，app/main 無 positional struct initializer，未發現 external ABI boundary。未修改 HLSL、Makefile、build scripts、main loop、renderer implementation 或使用者人工 logs。
- **文件已同步：**`IMPLEMENT_PLAN.md` Stage 2／3A／3B／4、post-substep flow 與 §13；`IMPLEMENT_DETAIL.md` §§4.6–4.8、4.11、8.2.3／8.2.5／8.2.6；`SILK_REF.md` §12.2 native code quick index。此檔與 `LAST_WORK_REPORT.md` 記錄最新恢復狀態。
- **驗證邊界：**最新人工 `tests/compile.log` 記錄 Debug／Release 各 2,821,477 assertions、35,719／35,719 skirt samples hit、0 misses、70-ray bucket／exhaustive cross-check PASS；它來自 commit `4ac71a8`，早於 derived-data implementation commits 與本輪新增 tests。最新人工 `tests/debug.log` 記錄 D3D11 FL 11_1、345 frames、正常 shutdown；同樣早於本輪 source。GitHub push workflow run／commit status 查詢沒有結果。本環境沒有 MSYS2 UCRT64／Windows D3D11.1 runtime，因此未執行本輪 Debug／Release build、math_test 或實機 runtime；不能宣稱新增功能 PASS。
- **當前缺口：**main fixed-step／contact-to-skirt same-substep 呼叫、post-substep derived-data call、pose/reflex、Win32 release settling lifecycle、dynamic stocking／skirt renderer upload、hem-facing regeneration、正式 materials／transparent hosiery／yarn shadow 均未完成；目前仍沒有可見 hosiery deformation。本輪沒有索取或分析實機圖片。
- **恢復順序：**先於目標 UCRT64 執行 Debug／Release build 與 `math_test`；依結果修正，再把 fixed-step transaction 接進 main loop，並只在所有 substeps 後更新 derived data；接著處理 pose／release lifecycle 與 dynamic uploads／flush。`tests/compile.log`、`tests/debug.log` 仍由使用者人工維護。