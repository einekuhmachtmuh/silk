# 本輪工作報告（2026-12-24：Android portable CPU scene core integration）

## 結論

本輪已將既有 C11 CPU scene builder 與 CPU surface picker 接入 Android source graph，並建立最小 `SilkCoreApp` owner。這是 source-level integration，不是本輪 NDK build、APK 安裝或 Android runtime PASS。

Vulkan 目前仍是 surface/swapchain one-shot clear/present smoke；本輪沒有建立 GPU buffers／pipelines，也沒有將 CPU meshes upload 或 draw。因此正常黑畫面仍符合目前 renderer 功能。

## 實作內容

- 新增 `src/core_app.h/.c`：Core owner 持有 scene、camera 與 body transform，提供 transactional initialize、validate、CPU surface picking 與 destroy。
- 初始化在 local temporary aggregate 內進行；成功移交至最終 owner 後，重新綁定 `skirt_simulation.rest_geometry` borrowed pointer。這個 rebase 避免 pointer 指向已離開 scope 的 stack temporary。
- `android_entry.c` 由 platform owner 啟動一個 pthread worker，再初始化 CPU scene；既有 finger adapter 改用 core-owned camera。NativeActivity event loop 結束後先 join workers，再釋放 scene。
- `Android.mk` 加入 `profile.c`、`geometry.c`、`scene.c`、`skirt.c`、`renderer_pick.c` 與 `core_app.c`，保持 explicit source list。
- 新增 Android Debug-only logcat／`CLOCK_MONOTONIC` scope adapter；`skirt.c` 在 Android 使用此 adapter，Windows Debug backend 不變，Release 不編入 adapter。
- 新增 `scripts/test_android_core.sh` 與 `tests/android/android_core_app_test.c`，覆蓋 core init/validation、CPU scene mesh presence、picker contract、invalid viewport output transactionality、duplicate init rejection、teardown 與 POSIX jobs integration。
- 更新 Android build checker、Plan、Detail、BUILD_ENVIRONMENT、WORK_STATUS、WORK_PROMPT、README 與本報告。

## Ownership 與生命週期

`SilkCoreApp` 不持有 `ANativeWindow`、Vulkan objects 或 pthread pool。NativeActivity platform owner 管理 jobs pool：初始化後供 scene builder 同步 fork-join；scene build 返回後沒有 outstanding ranges。退出時先停止並 join workers，才釋放 core scene。

`silk_scene_build_geometry()` 內部建立 skirt simulation 對 rest geometry 的 borrowed reference。由於 CoreApp 將完整 scene aggregate 從 temporary 移到最終位置，`silk_core_app_initialize()` 必須在移交後重新設定該 pointer；否則後續 validation／simulation 可能讀取失效位址。

## 驗證與限制

本輪執行環境沒有可用的本機 repository checkout，且無法解析 GitHub clone 網域；因此本輪未執行以下項目：

- `bash scripts/test_android_core.sh`，GCC／Clang variants，ASan／UBSan。
- 既有 `scripts/test_android_jobs.sh` 與 `scripts/test_android_touch.sh` rerun。
- Android NDK Debug／Release build、ELF dependency audit、APK packaging/signing。
- 新 APK 安裝、CPU scene startup timing、Android lifecycle/input/device test。

Source commits 與文件提交透過授權 GitHub repository API 建立；這不等於編譯器或裝置執行驗證。使用者回報先前 Debug APK 可正常安裝、啟動並呈現黑畫面；該回報及既有 logs 都不證明本輪新增 core source 已編譯或執行。`tests/compile.log` 記錄前一版 arm64-v8a build 編譯 android_entry/input、math、camera、touch_gesture、jobs、Vulkan smoke 與 Debug logger，並通過 `.so` install、APK alignment 與 v3 signing；不含本輪新增 core/geometry/picker/debug-scope sources。`tests/debug.log` 仍是既有 Vulkan surface/swapchain clear/present 與 resize happy path 紀錄。本輪未修改這兩份 log。

## 目前功能界線

- Core source now includes profile、torso、雙腿 skin/stocking、rise stitch、pelvic saddle、briefs、skirt collision/rest geometry、初始 skirt simulation 與 leg colliders 的 scene build path；尚待 NDK build 與 host regression 確認。
- CPU picker 已有 CoreApp API，但尚未接入 touch gesture ownership；hosiery/skirt drag 尚未恢復。
- Vulkan 尚無 scene vertex/index buffers、pipeline、material/shader、持續 render loop 或 CPU-to-GPU upload；黑畫面仍是預期狀態。
- 本輪不宣稱數值模擬、碰撞、視覺、效能、Android/Bionic 或實機 touch acceptance 通過。

## Files changed

新增：
- `src/core_app.h`
- `src/core_app.c`
- `src/platform/android/android_debug_scope.h`
- `src/platform/android/android_debug_scope.c`
- `tests/android/android_core_app_test.c`
- `scripts/test_android_core.sh`

修改：
- `src/platform/android/android_entry.c`
- `android/jni/Android.mk`
- `src/skirt.c`
- `scripts/check_android_env.sh`
- `docs/android/IMPLEMENT_PLAN.md`
- `docs/android/IMPLEMENT_DETAIL.md`
- `docs/android/BUILD_ENVIRONMENT.md`
- `docs/android/WORK_STATUS.md`
- `docs/WORK_PROMPT.txt`
- `README.md`
- `docs/LAST_WORK_REPORT.md`

## Source commits

- Core integration: [71b76f4b1c28064b8c2a6c29208a22d1ddef895c](https://github.com/einekuhmachtmuh/silk/commit/71b76f4b1c28064b8c2a6c29208a22d1ddef895c)
- Host test assertion refinement: [dca62b898325039b18c6f1cac60721f5df0b91f2](https://github.com/einekuhmachtmuh/silk/commit/dca62b898325039b18c6f1cac60721f5df0b91f2)

## Next gate

1. 在 POSIX host 執行 core/jobs/touch regression runners（GCC、Clang、ASan／UBSan）。
2. 在原 pinned NDK／SDK 環境執行 Debug／Release build 並完成 ELF/APK audit。
3. 安裝新 Debug APK，取得新的 `tests/debug.log`，檢查 scene initialization、startup latency、worker shutdown 與 lifecycle。
4. 將 picker 接到 gesture owner，再做 ordinary/rise hosiery patch、skirt、blocked surface 與 background interaction acceptance。
