# 本輪工作報告（2026-12-24：持續式 Debug log 與 Vulkan surface smoke）

## 結論

已完成兩項 source-level 工作：

1. Debug APK 不再等到 native event loop 結束才第一次寫檔。每個 NativeActivity session 啟動時完整覆蓋舊 log，持續寫入 lifecycle／Vulkan smoke events，並在每次事件後 flush/fsync。離開 Silk 畫面時由 APP_CMD_PAUSE／APP_CMD_STOP 即時留下紀錄。
2. 將 Vulkan 1.1 Android surface/swapchain one-shot clear/present smoke source 接入 NativeActivity lifecycle，並加入 resize/configuration recreation 與 bounded retry。

**但本輪沒有 NDK target build 或 Android 實機測試；新增 C source 尚未經 Android NDK compiler 驗證。不得將 source integration 宣稱為 build、Vulkan 或 runtime PASS。**

## 開始前讀取

依 docs/WORK_PROMPT.txt 讀取並核對：

- docs/WORK_PROMPT.txt
- docs/LAST_WORK_REPORT.md
- docs/android/WORK_STATUS.md
- tests/compile.log
- tests/debug.log
- docs/android/IMPLEMENT_PLAN.md
- docs/android/IMPLEMENT_DETAIL.md
- README.md
- docs/android/BUILD_ENVIRONMENT.md

另檢查 Android entry、Debug logger/header、Vulkan smoke source/header、android/jni/Android.mk、Application.mk、Manifest、package properties、scripts/build.sh、scripts/check_android_env.sh 及 Android tests 目錄。

## Debug logger 實作

- 首次開啟使用 open(..., O_TRUNC, ...)；同一 process 內新 NativeActivity session 使用 fflush、ftruncate(fd, 0)、fseek(..., 0, SEEK_SET)，確保清除舊檔尾端。
- 權限確認或 truncate 失敗時停用該 session 的 log writes，不向舊 session 追加；錯誤記錄在 logcat。
- 每個 session 寫入 SESSION_BEGIN 與系統快照；每個 lifecycle／Vulkan smoke event 都 flush/fsync。
- APP_CMD_PAUSE、APP_CMD_STOP、APP_CMD_TERM_WINDOW、APP_CMD_LOST_FOCUS、APP_CMD_RESUME、APP_CMD_DESTROY 及 Vulkan window/swapchain 初始化、resize、configuration-change 結果會寫入 Debug log。
- NativeActivity 正常銷毀時寫入 SESSION_END status=normal；ALOOPER_POLL_ERROR 寫入 abnormal exit event，event loop 結束時寫入 SESSION_END status=abnormal。
- 若 process crash／被強制終止而未執行 finish，已 flush 的資料仍留在檔案，但不會有 SESSION_END。若 app 只是 pause/background，也可能沒有 SESSION_END；因此缺少 marker 不是 crash 的充分證據，必須搭配目前是否仍在背景、Android tombstone 與 logcat 判讀。
- **移除自訂 fatal-signal handler。** AOSP debuggerd 會為 fatal signals 註冊自己的 handler，並透過該 handler 啟動 crash dump；自訂覆蓋可能破壞系統 crash reporting。現行 logger 不覆蓋 debuggerd，signal／stack details 由 Android tombstone/logcat 提供。

## Vulkan surface/swapchain smoke 實作

- 新增 src/renderer/vulkan/android_vulkan_smoke.c/.h。
- 要求 Vulkan loader 與 physical device API >= 1.1，並檢查 VK_KHR_surface、VK_KHR_android_surface、VK_KHR_swapchain。
- 選擇 graphics queue 與 present-capable queue；支援兩者位於不同 queue families，該情況使用 concurrent swapchain sharing。
- 建立 Android surface、swapchain、image views、clear-only render pass/framebuffers、command buffer、semaphores 與 fence；提交並 present 一次 clear frame。
- APP_CMD_INIT_WINDOW 建立 smoke renderer；APP_CMD_TERM_WINDOW／APP_CMD_DESTROY／event-loop exit teardown；resize/configuration change 完整重建。
- acquire/present 遇到 OUT_OF_DATE／SUBOPTIMAL／SURFACE_LOST 時最多完整重建一次；第二次仍失敗即回報失敗。
- vkQueueWaitIdle 只用於 one-shot smoke，不代表未來 steady-state renderer 的 frame synchronization 設計。
- 目前沒有持續 frame loop、SILK geometry、shader/pipeline、texture、depth buffer 或實際 scene rendering。

## 修改檔案

Source/build：
- src/platform/android/android_entry.c
- src/platform/android/android_debug_log.c
- src/platform/android/android_debug_log.h
- src/renderer/vulkan/android_vulkan_smoke.c
- src/renderer/vulkan/android_vulkan_smoke.h
- android/jni/Android.mk
- scripts/check_android_env.sh

文件：
- README.md
- docs/WORK_PROMPT.txt
- docs/android/BUILD_ENVIRONMENT.md
- docs/android/IMPLEMENT_PLAN.md
- docs/android/IMPLEMENT_DETAIL.md
- docs/android/WORK_STATUS.md
- docs/LAST_WORK_REPORT.md

未修改 scripts/build.sh、Application.mk、Android Manifest、tests/compile.log、tests/debug.log、portable core、Windows D3D11 source、legacy assets 或 shader assets。

## 驗證與限制

已完成：
- 檢查 source/header declarations、Android.mk source inclusion、-lvulkan link、build checker contracts。
- 對三個 C source 做 delimiter balance 與 tab-indentation 靜態檢查；檢查 logger overwrite/session marker/lifecycle contracts 與 Vulkan split-queue/bounded-retry source contracts。
- 確認自訂 sigaction handler 已從 logger 移除。
- 確認 tests/debug.log 仍為 0 bytes；tests/compile.log 未修改。

未執行：
- scripts/check_android_env.sh、scripts/build.sh 或 ndk-build。
- Debug／Release APK fresh build、APK signature/package audit。
- Android device install、all-files permission grant、screen-leave logging test。
- Vulkan loader／driver、surface、swapchain、clear/present 或 resize runtime test。
- C compiler／linker test。

本執行環境有 host clang，但沒有 Android ndk-build、adb 或 Android/Vulkan NDK headers，故無法執行目標編譯或實機測試。既有 tests/compile.log 是本輪修改前版本的 build/package evidence，不能證明目前 source 可編譯。tests/debug.log 為空，沒有本輪 runtime evidence。

## Android debuggerd 技術依據

- Android Open Source Project (AOSP), debuggerd/include/debuggerd/handler.h：debuggerd_register_handlers 註冊 SIGABRT、SIGBUS、SIGFPE、SIGILL、SIGSEGV 等 handler。
  https://android.googlesource.com/platform/system/core/+/master/debuggerd/include/debuggerd/handler.h
- Android Open Source Project (AOSP), debuggerd/handler/debuggerd_handler.cpp：debuggerd_init 建立 debuggerd_signal_handler 並呼叫 debuggerd_register_handlers；handler 會派送 crash dump。
  https://android.googlesource.com/platform/system/core/+/master/debuggerd/handler/debuggerd_handler.cpp

## 下一步

先在原 MSYS2 UCRT64 + pinned NDK／SDK 環境執行 Debug 與 Release build，檢查 fresh compile log、APK package 與 ELF dependency。通過後再安裝 Debug APK、授予 all-files access，驗證 SESSION_BEGIN、APP_CMD_PAUSE、APP_CMD_STOP 與 SESSION_END；若發生 crash，應在重新啟動 app（下一個 session 會 truncate 舊 log）前先複製 debug.log，並一併保存 tombstone/logcat。只有這個 gate 有實際證據後，才繼續 SILK renderer／core integration。
