# 本輪工作報告：stocking derived-data lifecycle 與 regression（2026-12-19）

## 1. 工作範圍與起始狀態

- Repository：`einekuhmachtmuh/silk`；branch：`native-d3d11-dev`。
- 本輪開始時實際 HEAD：`6b1437374a6f9e27167abc981e61567e323dbc7f`。
- 已先讀取 `docs/WORK_PROMPT.txt`、前次 `docs/LAST_WORK_REPORT.md`、`docs/WORK_STATUS.md`、人工 `tests/compile.log`／`tests/debug.log`，再依序核對 `docs/IMPLEMENT_PLAN.md`、`docs/IMPLEMENT_DETAIL.md`、`docs/SILK_REF.md` 與 `docs/NAMING_CONVENTIONS.md`。原始語意依本 branch `silk.html`；foundation branch 僅作 reference，未複製其 native source。
- 本輪沒有要求實機圖片：處理範圍是 CPU source、bounds lifecycle 與 regression source，且尚未到必須靠實機畫面判斷的階段。

## 2. 斷線前 commit 核對

前次 `LAST_WORK_REPORT.md` 記錄的最後 HEAD 是 `36f7a1b6b8d0cc454110efbb964f62888984af78`。實際 branch history 在其後還包含：

1. `4ac71a81c9ac0b48f894e3c78ce050e9d813740f`：人工 log 更新 commit。其測試數字屬於這個舊 source snapshot，不能當作後續 derived-data commit 的驗證。
2. `46e69c5909012da99d7ffab553086d049e7ecc99`：加入 current stocking normals／bounds rebuild。
3. `116f69dbab2fffdc6d28bd9ee50a3bc995fad52a`：公開 stocking geometry derived-data rebuild API。
4. `98ed38d668ecac887317f64b6775e434f2f6e4f0`：加入 ordinary／rise strain 與兩 chart derived-data transaction。
5. `6b1437374a6f9e27167abc981e61567e323dbc7f`：公開 `silk_stocking_update_derived_data` API。

已核對以上 commit 的 metadata、parent chain 與 diff；均是 `native-d3d11-dev` 上連續提交，前次 report/status 沒有記載這四個 source commits。這次把它們納入狀態與規格文件，不把它們誤報成本輪新寫的功能。

## 3. 本輪程式修改

### 3.1 修正 current bounds 與 release park 不一致

Derived-data API 更新 current chart bounds；但舊的 `silk_stocking_park_cpu_patch` 只將 positions／normals 還原 rest 並清零 stretch，沒有恢復 bounds。這會留下「positions 已是 rest pose、bounds 卻仍是最後 deformed pose」的生命週期不一致。

本輪修改：

- `src/geometry.h`：`SilkStockingMesh` 增加 `rest_bounds_center` 與 `rest_bounds_radius`，保存當前 rest-geometry epoch 的 bounding sphere；fixed-step solver 期間保持穩定，rest geometry 改變時由 pose update 同步刷新；既有 `bounds_center/bounds_radius` 保持 mutable current-state bounds。
- `src/geometry.c`：mesh builder 在初始 rest bounds 計算完成後，同步初始化 rest bounds；empty-owner validation 與 derived-data input validation 納入新欄位。
- `src/scene.c`：scene empty-owner 與 stocking validation 納入 rest bounds finite／nonnegative checks。
- `src/stocking.c`：solver mesh validation 納入 current／rest bounds；ordinary 與 rise release park 在還原 positions／normals、清除 stretch 時，同步還原 current bounds 至當前 rest-geometry epoch 的 rest bounds。

### 3.2 新增 derived-data regression source

`tests/math_test.c` 增加：

- Stocking mesh builder 的 rest bounds 初始化，以及 failed build 後 empty owner 仍為全零的檢查。
- Ordinary patch：呼叫 `silk_stocking_update_derived_data` 後，檢查 current positions／normals／stretch finite、current bounds 包住 chart vertices、U seam normals 相等，以及 active patch 有非零 strain。
- Rise patch：檢查同一 canonical stitch 的 chart copies 取得相同 stretch 與 joined normal，並確認有非零 strain。
- Failure atomicity：先複製兩個 charts 的 normals／stretch／bounds，再把一個 current position 暫時設成 NaN，要求 derived-data transaction 失敗；恢復輸入後確認兩個 charts 的 outputs 均維持原值。
- Ordinary 與 rise release park：檢查 current positions／normals／stretch／bounds 恢復 rest state。

以上是新增的 regression source，不是已執行的測試結果。

Pose lifecycle note：目前尚未實作的 `silk_body_apply_leg_pose` 會更新 rest chart geometry；未來若它改動 rest positions，必須同步重算 `rest_bounds_center/rest_bounds_radius`，並與 rest/current geometry 一起發布。Rest bounds 只在同一 pose epoch 的 fixed-step solver 期間保持不變，不能跨 pose epoch 沿用。
## 4. 遞迴影響檢查

已檢查 `SilkStockingMesh` 的建立、擁有、驗證、讀取及釋放路徑：

- `src/geometry.h`、`src/geometry.c)：struct layout、builder、empty-owner validator、destroy（以 memset 清空）、derived-data rebuild。
- `src/scene.h`、`src/scene.c)：scene owner、empty-owner validator、mesh finite／bounds validation。
- `src/stocking.h`、`src/stocking.c)：solver mesh validation、ordinary／rise release park、derived-data transaction。
- `src/renderer_pick.c)、`src/renderer.c)：均只透過 mesh pointers 讀取對應資料；沒有新增 positional initializer 或改變這些 consumer 的 interface。
- `src/main.c`、`src/win32_app.c)、`src/app.h)：本輪未接 main loop；未發現對該 struct 的 positional initializer 或需同步修改的 field consumer。
- `tests/math_test.c)：新增測試使用既有 scene-owned meshes，另以 malloc 保存比較用 outputs，且 cleanup 路徑釋放 allocation、恢復暫時注入的 NaN。

未發現 external ABI boundary。未修改 HLSL、Makefile、build scripts、main loop、renderer implementation 或人工 logs。由於新增 struct fields 改變內部 struct size，以上 source consumers 與 validation 路徑均已逐一核對；仍須以目標 compiler 完成實際 build 才能排除 ABI／compile 層問題。

## 5. 文件同步

已更新：

- `docs/IMPLEMENT_PLAN.md`：Stage 2／3A／3B／4、post-substep flow 與 §13 acceptance matrix；flow node 使用實際 API 名稱 `silk_stocking_update_derived_data`。
- `docs/IMPLEMENT_DETAIL.md`：§§4.6–4.8、4.11、8.2.3／8.2.5／8.2.6；明確區分 CPU source 已實作、main loop 尚未接線及 regression 尚未驗證。
- `docs/SILK_REF.md`：§12.2 native source quick index；補充 derived-data、rest bounds、park reset 及測試狀態。
- `docs/WORK_STATUS.md`：更新目前狀態、人工 baseline、後續工作順序及斷線 commit 恢復點。
- 本文件：取代前次報告，完整記錄本輪工作。

沒有修改 `tests/compile.log` 或 `tests/debug.log`。

## 6. 驗證結果與限制

**本輪沒有執行 build 或 math_test。**本次執行環境沒有目標 MSYS2 UCRT64 toolchain／Windows D3D11.1 runtime，無法執行專案要求的 `./scripts/build.sh debug`、`./scripts/build.sh release)、`math_test) 或實機 runtime。

可核實的舊人工基線：

- `tests/compile.log`：Debug／Release `math_test` 各 2,821,477 assertions；35,719／35,719 upper-skirt samples hit、0 misses；70-ray bucket／exhaustive cross-check 通過；minimum clearance 0.00567703593、maximum penetration 0、maximum hull underestimate 0。該 log 的 source snapshot 截止於 `4ac71a8`，早於其後四個 derived-data source commits 與本輪 regression source。
- `tests/debug.log)：D3D11 Feature Level 11_1、345 frames、正常 shutdown；`app.message_pump` mean 1.2060 ms、`renderer.static_geometry` mean 15.6862 ms。這些是局部 CPU timing scopes，不是 GPU time、完整 frame time 或 FPS；該 log 同樣早於 derived-data source。
- 查詢 branch HEAD `6b1437374a6f9e27167abc981e61567e323dbc7f` 的 GitHub push workflow runs 與 combined commit status，均沒有回傳 workflow／status records。

因此，新 bounds lifecycle code 及 derived-data regression 只能標示為 **source implemented／not yet verified**。不宣稱本輪 Debug／Release build、math_test、runtime 或 visible deformation PASS。

## 7. 當前狀態與恢復順序

已落地的 CPU source：ordinary／rise fixed-step stocking solver、own／peer radial collision、ordinary face correction、rise canonical-copy synchronization、stocking-to-skirt contact producer，以及 post-substep ordinary／rise strain、current normals／seams、joined rise normals 與 bounds transaction。

仍未完成：main fixed-step accumulator 與同 substep contact clear → stocking solver/deposit → skirt solver call；all-substeps 後 derived-data call；display-frame pose/reflex；Win32 release／capture-loss settling lifecycle；dynamic stocking／skirt renderer upload、skirt render flush／hem-facing regeneration；正式 material／transparent hosiery／yarn shadow。Renderer 仍繪製 immutable rest meshes，故目前沒有 visible hosiery deformation。

下一步應先在目標 MSYS2 UCRT64 執行 Debug／Release build 及 `math_test`，依實際 compile／assertion failures 修正；通過後才接 main loop 的 fixed-step transaction 與 post-substep derived-data。人工 logs 仍由使用者維護。

## 8. 本輪新增 commits

- `71641546bcf0152af6c562db12c268aa5c22caa1` — add immutable stocking rest bounds to mesh owner.
- `e9729978594fc372910c0b9e6568f929e54daeb8` — initialize／validate rest bounds in geometry.
- `c3f8d2d14f8afa7427bd5a207716343c1d24348b` — validate rest bounds in scene owner.
- `111b32286177328ce793738fb254057e09210f05` — restore rest bounds on ordinary／rise park.
- `37ae9f83666faa5f63358730ee717acc8f4be975` — clarify stocking derived-data call contract.
- `6cc46ee7387a63752c2bf658c4912ee338bd14f8` — add derived-data／park regression source.
- `df215bedbeef04a5fb1631651127e851c3d221cd` — clarify solver bounds predicates.
- `4042ea538f754027c09b716d7c9fed42bca0186c` — update implementation plan.
- `6fa2b69fe7582d7b6f98a7d42f101bf05b6b84e0` — update implementation detail.
- `fd14b56b26cbef8447aa91d5b722ac072c0c76e0` — align plan flow API name.
- `058b66e20ae48b4814cb77fb6a837e83e3cc8723` — update SILK_REF quick index.
- `d4e5afc6dd5007524a232e1a860133e11631db36`、`c874998f3b988b963563eaf553adeacda4d17dcf` — update work status and recovery summary.
未來 pose integration 注意事項：`silk_body_apply_leg_pose` 依 Detail §4.9 會改動 pose-dependent rest chart positions；實作時必須同步重算 rest bounds，並與 rest/current geometry 一起發布，不能只在 mesh builder 設定一次。

- `3a22ec38caf4465af4a3962b0304dbe06e446395` — clarify pose-epoch rest bounds in geometry type contract.
- `b12fbe9d52d67691f36571c41f691f79c3d94995` — specify pose-epoch rest bounds in implementation detail.
- `9e514880f513e51abfca1b3a480e3f1a1fae7c46` — correct report references and document pose lifecycle.
- `0f1a4ca0383a7acb45d4b3000f2544e43abcc95e` — qualify plan rest bounds by pose epoch.
- `84b3639761e15afd25df10cfefececebc8703594` — clarify pose-epoch rest bounds in SILK_REF.
- `6cc5b98f4319492da86355618e4d1979cc7191d3` — update current status terminology.
- `cd04be6ddecb4a5220519f6497287283bf72b8c6` — expand pose-epoch lifecycle report.
- `6e7a667de94f25780b83e17fa251ce047a5703df` — synchronize work status with pose-epoch bounds.