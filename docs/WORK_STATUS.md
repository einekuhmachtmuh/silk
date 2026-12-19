# Native D3D11 專案工作狀態

本檔是短版恢復索引；source／數值契約以 docs/IMPLEMENT_DETAIL.md 為準，執行順序以 docs/IMPLEMENT_PLAN.md 為準，原始 HTML 函式索引以 docs/SILK_REF.md 為準。

## 目前已落地

- **CPU geometry／scene owners：**profile／lookup、torso、左右 leg skin／hosiery rest charts、canonical rise stitch graph、pelvic saddle、briefs、skirt hull／rest geometry／CPU simulation、waistband／hem-facing meshes 與雙腿 radial colliders；由 serial SilkSceneGeometry aggregate 管理、驗證及 reverse destruction。
- **Static diagnostic renderer：**11 組 immutable rest-mesh VB／IB，opaque/no-blend、depth-write enabled、white diagnostic background；正式透明 hosiery／material renderer 尚未完成。
- **Camera：**quaternion free yaw/pitch、orthographic MVP、right-button screen-space pan、cursor-anchored wheel zoom（1–8）已接入；既有 wheel／pan／orbit／resize 等實機驗收維持 PASS。
- **Picker／current-state ownership：**stocking mesh 現有 immutable rest_positions／rest_normals 及 mutable positions／normals；builder 配置 current buffers 並複製 rest state，scene 在 rise graph 完成後同步 current rise-copy normals。nearest-hit picker 對 hosiery 使用 current buffers；blocking geometry 維持各 mesh 自身 arrays。
- **Stocking input／CPU reference：**ordinary／rise topology patches、app-owned drag lifecycle、固定 camera-facing plane、0.918 no-tear bounded body-local target、pointer capture 與 target update 已接通。CPU silk_stocking_step_cpu_reference 現已包含 90 Hz spring/damping integration、own／peer radial projection、ordinary five-sample face correction、collision velocity reconciliation、U seam 與 rise canonical-copy exact fan-out、release park；目標平台測試尚未執行。**使用者回報 Debug／Release 實機 PASS：**左鍵按住褲襪時游標變手型，放開恢復；褲襪外按住左鍵時游標變 move cursor，且可正常平移。
- **裙腰幾何：**35,719-point upper-skirt diagnostic、70-ray bucket／exhaustive cross-check 與裙腰交界視覺 gate 已通過；詳見既有 compile log／已歸檔圖片。

## 目前尚未完成

- silk_stocking_step_cpu_reference 現已在 source 實作 90 Hz ordinary／rise integration、one-sided rest-normal constraint、own／peer radial collision、ordinary five-sample face correction、collision velocity reconciliation、ordinary U seam 與 rise canonical-copy exact fan-out；release 約 0.98 s 後 park 至 rest。此 API 目前只在 regression source 中呼叫，尚未接入 Win32／main fixed-step loop；本輪修改後尚未 build／run。
- Stocking-to-skirt contact deposit、ordinary／rise strain、current normals／normal seams／joined rise normals、bounds refresh、pose/reflex、dynamic renderer upload 與 skirt fixed-step coupling 尚未完成；renderer 仍繪製 static rest meshes，故尚無 visible hosiery deformation。
- dynamic renderer upload、current bounds／BVH/refit、stocking contact deposition、同一 fixed substep 的 skirt coupling、dynamic skirt render flush／hem-facing regeneration 未接通。
- 正式 HTML-faithful skin／hosiery／skirt material、textures、transparent hosiery blend、far／near leg ordering、per-leg back/front passes 與 intact-yarn shadow 未完成。
- 目前 compile/debug logs 是使用者最後一次人工 UCRT64／runtime baseline，math_test assertion count 為 2,805,347；logs 未涵蓋本輪 collision solver／canonical-copy regression 修改，必須重新 build／執行後才能宣稱本輪 PASS。依本次要求，這次沒有修改 tests/compile.log 或 tests/debug.log。

## 材料研究決策

- 固定需求仍是黑色 120D、elastic 65、HTML 預設短裙。HTML 的 0.246 + 0.0060 × 120 = 0.966 是 source shader visual heuristic，不是實測 coverage／opacity／transmission。
- Denier 是 yarn linear density；120D = 13.333 tex = 133.333 dtex = **1.333333×10⁻⁵ kg/m**。保留 declared_yarn_denier=120 作產品／供應鏈標籤；yarn-level physics 使用 yarn_linear_density_kg_per_m，shell／patch physics 另需 kg/m² 面密度及針織幾何，不能由 120D 單獨推算。
- Morooka et al. (1998) 的褲襪腿部圓筒線圈幾何模型指出 loop geometry 依腿部半徑、yarn diameter、course／wale、covered height 與 course yarn length 等量變化；Cherradi et al. (2022) 示範以實驗紗線力學與 loop geometry 建立 nonlinear 3D beam knit model，並以 tensile test 驗證。Ishizawa et al. (2004) 研究 pantyhose single-covered yarn，指出 covering level 會影響 sheerness，並以 knee-to-ankle lightness-difference mean／standard deviation 評估視覺印象。以上研究支持保留 yarn construction／covering level、針織幾何及獨立光學量測，不提供本專案黑色 120D 的 IOR、F0、roughness 或 transmission 常數。
- ISO 1144:2016 是 Tex System 官方線密度換算標準，ISO 公開頁面記載 2021 review 後確認仍為 current。
- Laplanche et al. (2014) 是五款黑色 class II compression stockings 的反射色度方法；T_v=L_b*/L_w* 不是 spectral transmittance／BTDF／porosity／shader alpha。Lozo et al. (2022) 的 120 dtex=108D，不能誤當本專案 120D=133.333dtex。文獻外推限制、期刊審查資訊及引用 URL 已列入 HOSIERY_DENIER_AND_RENDERING.md §§6.10–6.13、Phase 1 與 References [22]–[27]。
- **HOSIERY_DENIER_AND_RENDERING.md 完整性覆核：**本次重新讀取該檔，檔案存在且結尾、章節與 References [22]–[27] 均連貫，未見截斷或未完成段落；本次不需重寫該文件。Denier／紡織參數與渲染光學量的限制仍依該檔。

## 後續工作順序

1. 在目標 MSYS2 UCRT64 執行 ./scripts/build.sh debug 與 ./scripts/build.sh release；先處理本輪 canonical-copy regression 與新碰撞程式的 compiler/test failures，再以碰撞邊界 fixtures 驗證 own／peer projection、peer fallback、face sample order 與 three-round convergence。依使用者要求，本次不自動修改人工 logs。
2. 加入 stocking-to-skirt contact deposit、ordinary／rise strain、current normals／normal seam／joined rise normals 與 bounds 更新；確認 copy normals 並將 release／park API 接入 Win32 lifecycle。
3. 在 main frame loop 接 display clock／1/90 accumulator，再接同一 substep 的 stocking contact → skirt simulation transaction；之後才做 dynamic renderer upload、pose/reflex 與 dynamic skirt flush。
4. 在 main frame loop 接入 display clock／1/90 accumulator，再接同一 substep 的 stocking contact → skirt simulation transaction；之後才做 dynamic renderer upload、pose/reflex 與 dynamic skirt flush。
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

- **最後人工 UCRT64 build baseline（solver 修改前）：**Debug／Release 均成功，math_test 各通過 2,805,347 assertions；35,719／35,719 skirt samples hit、0 misses，70-ray bucket／exhaustive cross-check 通過，minimum clearance 0.00567703593、maximum penetration 0、maximum hull underestimate 0。這份 log 不涵蓋本輪新增 solver source／tests。
- **最後人工 Debug runtime baseline：**Feature Level 11_1、701 frames、正常 shutdown；app.message_pump mean 1.0710 ms、renderer.static_geometry mean 15.6407 ms，均為局部 CPU timing scope，不是 GPU time／完整 frame time／FPS。
- **實機互動：**依使用者先前回報，Debug／Release 左鍵 hosiery hand cursor／release restore，以及非 hosiery move cursor／background pan 均 PASS；未由本輪 assistant 重做。
- **Current-state／CPU slice：**rest/current arrays 分離、picker 讀 current arrays。CPU step source 現已含 ordinary／rise spring-coupling、one-sided rest-normal、own／peer radial projection、ordinary five-sample face correction、collision velocity reconciliation、ordinary U seam、rise canonical-copy exact fan-out 與 release park。solver regression source 已更新，但本輪修改後尚未 build／run。Win32 release lifecycle 與 main fixed-step loop 尚未接入，renderer 仍畫 rest meshes。
- **仍待完成：**collision-specific numerical fixtures、stocking-to-skirt contact deposit、strain、current normals／normal seams／joined rise normals、bounds、pose/reflex、main accumulator、Win32 release lifecycle、dynamic stocking／skirt renderer 與 skirt coupling。不可將 input cursor／pan PASS 當成 cloth deformation PASS。
- **下一步：**先在目標 UCRT64 執行 Debug／Release build 並修正 compiler／regression failures，再以獨立 fixtures 驗證 radial／peer fallback、face sample order 與 three-round convergence。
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
