# 本輪工作報告（2026-12-24：CPU nearest-hit touch owner integration）

## 結論

已將 Android touch 的初始 owner 判定接到現有 CPU nearest-surface picker。現在每段 pointer stream 在 ACTION_DOWN 只 hit-test 一次，保留初始 pick，並鎖定 CAMERA／STOCKING_DRAG／SKIRT_DRAG／BLOCKED／INVALID owner。Camera 只接收從 background 開始的 pointer stream；其他 surface 不會在 MOVE 或第二指加入時突然轉成 camera gesture。

本輪實作的是 interaction ownership，不是已完成 hosiery/skirt dragging。STOCKING／SKIRT owner 目前保存 hit 並 consume 到 UP/CANCEL，尚未建立 patch、drag target、solver step 或 release/settle。

## 實作內容

- `src/core_app.h/.c`：新增 `SilkCoreInputOwner` 與 `silk_core_app_classify_pick_owner()`。區分 background camera、stocking、outer skirt、blocked surfaces 與 invalid hit。只有 `SILK_RENDERER_PICK_SURFACE_SKIRT` 可成為 skirt drag owner；waistband／hem-facing 保持 blocked。
- `src/touch_gesture.h/.c`：新增 `SURFACE_OWNED_UNTIL_UP` 與 `silk_touch_gesture_capture_until_up()`。這個 mode consume MOVE／POINTER_DOWN／POINTER_UP，只有 final UP/CANCEL 才釋放，不會讓第二指接管 camera。
- `src/platform/android/android_input.h/.c`：新增 `SilkAndroidInputState`，保存 gesture、owner、captured pick。ACTION_DOWN 呼叫 core picker 一次；只對 CAMERA owner 執行 camera gesture。加上 Debug-only `input.pick_surface` CPU timer scope，並在 debug.log 記錄低頻 ACTION_DOWN owner/surface/pointer/座標。
- `src/platform/android/android_entry.c`：NativeActivity 改持有完整 Android input state，callback 傳入 `SilkCoreApp`；既有 focus/pause/resume/stop/window/lifecycle cleanup 改為同時清除 captured pick。
- `tests/android/android_core_app_test.c`：新增分類 fixture，覆蓋 null／background／stocking／outer skirt／waistband／hem-facing／briefs／不一致 hit。
- `tests/android/android_touch_gesture_test.c`：新增 surface owner fixture，覆蓋第二指、MOVE、pointer-up、禁止 promotion、final UP/CANCEL 與 camera state 不變。
- `scripts/check_android_env.sh`：檢查 Android input 真的呼叫 picker/classifier，並具有 surface-owned-until-up state。

## 驗證界線

- 本輪沒有修改 Android.mk、shaders、assets、simulation solver 或兩份人工 logs。
- 本輪沒有成功執行 host test runner、GCC／Clang、ASan／UBSan、NDK Debug／Release build、APK package/install 或實機測試。嘗試 clone repository 時，執行環境 DNS 無法解析 github.com；因此所有新增 source/tests 都仍待實際 compiler 驗證。
- 既有 `tests/compile.log` 只證明先前 Debug APK source graph build/package；不含本輪 android_input signature/owner changes。
- 既有 `tests/debug.log` 仍是先前 CPU scene initialization 與 Vulkan clear/present smoke 記錄；沒有本輪 INPUT_DOWN owner events。沒有修改或補寫這兩份檔案。
- 不宣稱本輪新增程式已編譯、已上機、touch route 已實機通過，或 hosiery/skirt drag 已完成。

## 下一步

1. 執行 `bash scripts/test_android_core.sh`、`bash scripts/test_android_touch.sh`、`bash scripts/test_android_jobs.sh`，並以 GCC、Clang、ASan／UBSan 重跑。
2. 在使用者 pinned MSYS2 UCRT64 + NDK／SDK 重建 Debug／Release；確認 Android header/API、Debug input log 與 Release compile-out。
3. 實機驗證背景／絲襪／外裙／腰頭／內 hem-facing／skin／briefs 命中及所有 lifecycle cancellation。
4. 接續完成 stocking ordinary/rise patch、skirt drag pin/target、fixed-step solver frame 與 release/settle ownership；之後才進入可見 renderer。

## 本輪未修改

`tests/compile.log`、`tests/debug.log` 均保留原狀。
