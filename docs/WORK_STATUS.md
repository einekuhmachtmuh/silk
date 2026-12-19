# Native D3D11 專案工作狀態

本檔是短版恢復索引。執行順序以 [IMPLEMENT_PLAN.md](IMPLEMENT_PLAN.md) 為準；演算法、資料契約與執行順序以 [IMPLEMENT_DETAIL.md](IMPLEMENT_DETAIL.md) 為準；silk.html 原始碼函式定位以 [SILK_REF.md](SILK_REF.md) 為準。

## 目前已落地

- **CPU scene／geometry owners：**profile、torso、左右 leg skin／hosiery rest charts、rise stitch graph、pelvic saddle、briefs、skirt collision hull／rest geometry／CPU simulation、waistband／hem-facing rest meshes 與 bilateral radial colliders；serial SilkSceneGeometry 負責建立、驗證及 reverse destruction。
- **Camera／picker／input：**quaternion yaw/pitch、orthographic MVP、right-button pan、cursor-anchored wheel zoom（1–8）、nearest-hit NONE／BLOCKED／STOCKING picker、ordinary／rise patches、camera-facing drag plane 與 bounded no-tear target 已接線。既有 camera／cursor 操作的 PASS 是使用者歷史回報，非本輪重測。
- **Stocking CPU solver：**1/90 s spring／damping、one-sided rest-normal constraint、own／peer radial collision、ordinary face correction、U seam、rise canonical-copy exact fan-out、collision velocity reconciliation、release settling／park、y>2.54 contact deposit 已有 source；post-substep strain／current normals／seams／bounds transaction 也已實作。
- **Main fixed-step integration（本輪新接線）：**display dt clamp 0.055 s、1/90 s accumulator；每個實際 substep 依序 clear transient contact → active stocking solver／deposit → skirt CPU solver。Pointer-up、capture/focus loss 與 cancel 會釋放 held 狀態、保留 patch／velocity 進入 release settling；solver park 後才清除 app interaction。所有 substeps 完成後，若 patch 仍 active，呼叫一次 silk_stocking_update_derived_data。
- **Stocking diagnostic GPU streams（本輪新接線）：**左右 stocking 使用 DYNAMIC／CPU_WRITE vertex buffers，其餘 9 組 scene vertex buffers 仍 immutable；11 組 index buffers 皆 immutable。兩側 stocking buffers 從 current positions／normals 初始化；stocking solver 在該 display frame 有執行時，全部 fixed substeps／derived-data 後以 D3D11_MAP_WRITE_DISCARD 同步 current state，令 renderer 與 current-state picker 使用同一份 hosiery positions／normals。
- **Diagnostic renderer：**目前仍是白色 clear color、opaque／depth-write diagnostic pass；沒有正式 skin／hosiery／skirt material、透明排序或 yarn-shadow pass。

## 尚未完成

- silk_body_update_pull_swing 每 substep 更新、display-frame reflex／pose、collider row-center／body transform／world matrix 尚未實作或接線。
- silk_skirt_flush_render_mesh 尚無 source：skirt low-resolution simulation state 雖已每 fixed step 推進，但 outer skirt／waistband／hem-facing render meshes 與 GPU buffers 仍保持 rest pose；hem-facing／edge-shadow regeneration 未完成。
- 正式 HTML-faithful materials／textures、transparent hosiery blend 與 far／near leg/backface ordering、intact-yarn shadow 尚未完成。
- BVH/refit、CPU parallelism、GPU simulation 與 profiling-driven optimization 尚未進入；必須先凍結並驗證 CPU reference baseline。

## 驗證狀態

- **本輪新增 source 尚未驗證：**沒有在目標 MSYS2 UCRT64 執行 Debug／Release build、math_test，亦沒有 Windows D3D11.1 runtime／ordinary／rise drag／release-settling 實機測試。
- tests/compile.log 最近的人工 baseline：Debug／Release math_test 各 **2,973,559 assertions**；35,719／35,719 skirt samples hit、0 misses；minimum clearance 0.00567703593、maximum penetration 0、maximum hull underestimate 0；70-ray bucket／exhaustive cross-check PASS。此紀錄來自本輪開始時 HEAD 560fcfe 的 source snapshot，早於本輪 main／Win32／renderer 修改，不能視為目前 HEAD 的 PASS。
- tests/debug.log 最近的人工 runtime baseline：D3D11 Feature Level 11_1、444 frames、正常 shutdown。app.message_pump 與 renderer.static_geometry 是舊 log 中的 local CPU timing scopes，不是 GPU time、完整 frame time 或 FPS；該 log 亦早於本輪修改。
- GitHub push workflow runs 與本輪 source commit combined status 未回傳 records；沒有 CI 結果。人工 logs 由使用者維護，本輪沒有修改 tests/compile.log／tests/debug.log。
- 本輪沒有要求實機圖片，也沒有取得或分析本輪實機截圖；不宣稱 visible stocking deformation 或 skirt visual acceptance PASS。

## 下一步

1. **先驗證本輪 source：**在目標 MSYS2 UCRT64 執行 ./scripts/build.sh debug、./scripts/build.sh release 並執行 math_test；對 compile／assertion failures 依實際結果修正。不要沿用上述舊 log 數字作本輪 PASS。
2. 在 Windows D3D11.1 驗證 ordinary／rise drag、same-substep skirt contact、release settling、capture-loss／focus-loss、dynamic stocking VB 與 current-state picker／render coherence。
3. 實作 pull-swing、display-frame reflex／pose 及 pose-epoch rest bounds 更新，再接 body transform／collider rows。
4. 實作 skirt simulation-to-render flush、outer／waistband／hem-facing dynamic update 與相關 regression，完成裙身動態驗收。
5. 最後才進正式 materials／transparency／yarn shadow；CPU baseline 通過且 profiling 定位瓶頸後才評估 BVH、jobs 或 GPU candidate。

## 不可變更的工作限制

- 黑色 120D／elastic 65、default skirt；不加入 hands/gloves、tears/holes/damage/repair/undo 或不必要 UI；維持 hosiery coverage 與必要 contact shading。
- 白色 diagnostic clear color 暫時保留，移除時機由使用者決定。
- Build 唯一入口 scripts/build.sh；UCRT64／D3D11.1 FL 11_1；runtime 不讀 HLSL source、不連結 D3DCompiler、不匯入 MSYS2 runtime。
- 人工 logs 的結果只適用於其實際涵蓋的 source／tests；後續 source/test 變更不可沿用舊 PASS。
- 既有程式修改須遞迴檢查所有 consumers、ownership、cleanup、ABI、build graph 與文件。Foundation branch 僅供比較；必須先按本分支 silk.html、WORK_PROMPT 與詳細規格過濾，禁止大段照抄。

## 本輪恢復點

- Repository：einekuhmachtmuh/silk；branch：native-d3d11-dev。
- 本輪起始 HEAD：560fcfe6666bb5f4e0d0a46e395b19f7d8eedffc。
- 本輪程式與文件 commits、未完成工作及驗證限制見 docs/LAST_WORK_REPORT.md。
