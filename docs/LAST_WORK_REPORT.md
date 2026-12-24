# 本輪工作報告（2026-12-24：CPU renderer scene geometry inventory）

分支：`native-armv8-dev`。

## 結論

新增 CPU-side renderer geometry inventory，固定既有 `SilkSceneGeometry` 到未來 Vulkan uploader 所需的 11 個 mesh roles／stream views，並接入 Android NDK source graph、portable host core runner、environment checker 與 regression fixture。這是 renderer 的資料契約層，不是 Vulkan scene renderer；本輪沒有加入 shader、GPU buffer、pipeline、draw command 或 render loop。黑畫面仍符合目前 clear-only Vulkan smoke 的限制。

## Source changes

- `src/renderer_scene.h/.c`：新增 `SilkRendererSceneGeometry`、mesh role/material/layout enums、stream flags、non-owning views、structural validator 與 transactional builder。涵蓋 torso yoke／abdomen、bilateral leg skin、pelvic saddle、briefs、skirt outer／hem-facing／waistband、bilateral hosiery。
- `tests/android/android_core_app_test.c`：新增 inventory regression，核對 11 個 mesh roles、來源 pointers、左右 side、dynamic flags、hosiery rest/current streams、透明雙面狀態，以及來源資料缺失時 output 不被覆蓋。
- `android/jni/Android.mk`、`scripts/test_android_core.sh`：把 `renderer_scene.c` 加入 Android NDK 與 POSIX host core test source lists。
- `scripts/check_android_env.sh`：加入 renderer scene source/header、Android.mk source list、host test runner wiring checks。

## Ownership／影響分析

Inventory 僅借用 source mesh arrays，不配置、不複製、不釋放 CPU geometry；CoreApp／Scene 仍是唯一 owner。Abdomen 的 `height_above_band` 另外保留 count；hosiery 保留 rest positions／normals、rest wale、stretch。Leg skin、skirt outer／hem-facing、hosiery 標示 dynamic streams/bounds；hosiery 才標示 transparent、double-sided、depth-write-disabled。

`silk_skirt_flush_render_mesh()` 會更新 skirt outer mesh，並重新產生 hem-facing mesh；後者的 backing allocation 可能改變。因此 inventory 不可長期跨過 derived-data flush 使用，未來 frame preparation 必須在 flush 完成後重新取得 view。Inventory 的固定角色順序不是 draw order，也沒有執行 hosiery 每腿 far/near 或 back/front transparent passes。Structural validator 核對 pointers、counts、layout、bounds、side、flags；不逐一掃描每個 vertex/index 值，完整 topology/numeric validation 仍由原本 geometry builders／scene validator 負責。

本輪沒有修改 CoreApp simulation、picker／drag semantics、Vulkan smoke lifecycle、camera transform 或既有 geometry builders；沒有新增 per-frame inventory call，因此不新增 frame hot-path work。沒有修改 `tests/compile.log`、`tests/debug.log`、`silk.html`、legacy reference、HLSL 或 Windows D3D11 source。

## 文件更新

- `docs/android/IMPLEMENT_DETAIL.md`：新增 §7.7，定義 inventory mapping、borrowed pointer lifetime、transaction、validation scope 與 Vulkan integration boundary。
- `docs/android/IMPLEMENT_PLAN.md`：更新 Phase 3／4 狀態，明確區分 source-level inventory 與尚未完成的 asset/GPU upload/draw。
- `docs/android/WORK_STATUS.md`：新增 §23，更新階段狀態、next gate，並更正舊 log 描述。
- `docs/android/BUILD_ENVIRONMENT.md`：更新 host test source list 與 compile/device evidence handoff。
- `docs/LAST_WORK_REPORT.md`：更新為本輪完整工作與驗證報告。

## Existing evidence reconciliation

- `tests/compile.log`（102 lines）顯示 NDK 30.0.16248370／SDK Platform 31／Build-Tools 37.0.0；arm64-v8a Debug source list 包含 `body_pose.c`、`android_input.c` 與既有 CPU core／Vulkan smoke modules，並有 shared-library link/install、ZIP alignment、apksigner v3 與 ELF/package checks 成功輸出。該 log 不含本輪新增 `renderer_scene.c`，不構成本輪 module 的 build proof；它亦未證明 Release build。
- `tests/debug.log`（139 lines，UTC 2026-12-24T15:34:15Z）記錄 Xiaomi 22041219NY／Android 12／API 31／Mali-G57 MC2、Vulkan 1.1.177、CPU scene init、surface/swapchain smoke resize，以及 CAMERA／STOCKING_DRAG／SKIRT_DRAG／BLOCKED owner events。最後是 `APP_CMD_STOP`，沒有 `SESSION_END`；故只能證明該 session 曾啟動並進入 STOP，不能宣稱正常結束或本輪新增程式已在手機執行。

## 本輪驗證狀態

- 已完成 GitHub source graph 與文件寫入，並重新讀取比對主要新增 source、test fixture、Android.mk、host runner 與 environment checker。
- **未執行 host tests、GCC／Clang compile、ASan／UBSan。** 本次工作環境沒有 repository checkout，因此無法呼叫 repository scripts；系統上雖有 GCC／Clang，不能將其當成已執行測試。
- **未執行 Android NDK Debug／Release build、APK package/install/launch 或手機實測。** 本次工作環境沒有 NDK、Android SDK／Build-Tools 或 adb。
- `tests/compile.log`、`tests/debug.log` 保持原樣；不能以既有舊 snapshot log 代替本輪新 module 的編譯與實機證據。

## Next gate

1. 在完整 checkout 執行 `bash scripts/test_android_core.sh`（GCC、Clang、ASan／UBSan），並重跑 jobs/touch suites。
2. 使用 pinned NDK 30.0.16248370、SDK Platform 31、Build-Tools 37.0.0 重建 Debug／Release；確認 `renderer_scene.c` 出現在 arm64-v8a compile list，完成 APK／ELF checks。
3. 安裝新 Debug APK，實機回歸 startup、pause/resume、resize、touch owner、body pose／stocking／skirt solver；新 log 必須由裝置產生，不得人工補寫。
4. 再建立 reproducible GLSL/SPIR-V toolchain 與 C/GLSL/SPIR-V ABI manifest，之後才實作 static/dynamic geometry upload、frame-slot synchronization、可見 draw pass 與同批 CPU/GPU profiling。
