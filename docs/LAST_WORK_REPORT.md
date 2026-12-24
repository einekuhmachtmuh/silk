# 本輪工作報告（2026-12-24：Vulkan smoke 證據更新與 Android jobs backend）

## 結論

本輪完成：

1. 依最新 tests/compile.log 與 tests/debug.log 更新平台驗收狀態：Debug APK build/package 通過；Mali-G57 MC2 實機 Vulkan 1.1 surface/swapchain、one-shot clear/present、resize recreation 成功。
2. 查核 Android Developers 官方多執行緒建議，決定保留 Game/Render/worker threading 架構；不將 D3D11.1 的歷史限制直接套用至 Vulkan/Android。
3. 新增 Android Bionic pthread jobs backend，維持 src/jobs.h public API，並加入 Android.mk。
4. 更新 WORK_PROMPT、IMPLEMENT_PLAN、IMPLEMENT_DETAIL、WORK_STATUS。

**限制：本輪新增 android_jobs.c 尚未經 Android NDK build；既有 tests/compile.log 產生於該檔案加入前。新 backend 只通過 host POSIX pthread harness，尚未在 Android device 執行。沒有開始完整 SILK core／scene／shader renderer integration。**

## 開始前讀取

依 docs/WORK_PROMPT.txt 讀取：
- docs/WORK_PROMPT.txt
- docs/LAST_WORK_REPORT.md
- docs/android/WORK_STATUS.md
- tests/compile.log
- tests/debug.log
- docs/android/IMPLEMENT_PLAN.md
- docs/android/IMPLEMENT_DETAIL.md
- docs/android/ACTIVITY_DECISION.md
- docs/android/NAMING_CONVENTIONS.md
- docs/android/VULKAN_GL_OPT_GUIDE
- README.md
- docs/android/BUILD_ENVIRONMENT.md

並檢查 Android.mk、Application.mk、Manifest、android_entry.c、android_debug_log.c/.h、android_vulkan_smoke.c/.h、jobs.h、Windows jobs.c、stocking/skirt/geometry/scene dependency use 與 tests/jobs_test.c。

## 現有 build evidence

tests/compile.log 記錄：
- Windows host；NDK revision 30.0.16248370；Android SDK Platform 31；Build-Tools 37.0.0；Java 17.0.12。
- NDK 編譯 android_entry.c、android_debug_log.c、android_vulkan_smoke.c，並成功 link/install arm64-v8a libsilk_android.so。
- AAPT2、APK ZIP alignment、package／ELF checks 成功。
- apksigner verification 顯示 v3.0 signature verified，one signer。
- 此為 Debug build evidence；不宣稱 Release build 已通過。
- 該 log 早於本輪 android_jobs.c 的新增，不能證明最新 branch source 已重新 build。

## 現有 device evidence

tests/debug.log 記錄：
- 2026-12-24T10:41:03Z；Xiaomi 22041219NY；Android 12／API 31；AArch64；8 online CPUs。
- Vulkan loader 1.1.0；GPU Mali-G57 MC2；device API 1.1.177；VK_KHR_swapchain=yes。
- APP_CMD_INIT_WINDOW 後 surface/swapchain 建立成功，one-shot clear/present 完成。
- APP_CMD_WINDOW_RESIZED 後 surface/swapchain recreation 成功。
- 記錄 APP_CMD_PAUSE、APP_CMD_LOST_FOCUS、APP_CMD_TERM_WINDOW、APP_CMD_STOP。
- 沒有 APP_CMD_DESTROY／SESSION_END；缺少結束 marker 不能單獨判斷 crash，也可能是複製 log 時 app 仍在背景。
- 以上證明 Vulkan smoke happy path，不代表 SILK scene、shader、pipeline、持續 frame loop 或視覺/效能驗收。

## Android multithreading policy

查核 Android Developers 官方文件：
- Configure system tracing：https://developer.android.com/games/optimize
- Analyze thread scheduling：https://developer.android.com/agi/sys-trace/threads-scheduling
- Better performance through threading：https://developer.android.com/topic/performance/threads
- Optimize thermal and CPU performance with ADPF：https://developer.android.com/games/optimize/adpf
- Android NDK JNI tips：https://developer.android.com/ndk/guides/jni-tips
- Android NDK Native APIs：https://developer.android.com/ndk/guides/stable_apis

結論：保留多執行緒。官方遊戲效能文件建議典型 Game Thread／Render Thread 分工，並視 workload 使用 worker threads；可獨立 CPU 工作可平行化。這不是固定 thread count 或性能保證。官方文件沒有規定必須用 pthread；本專案因 native C11 target 選擇 NDK/Bionic POSIX pthread（pthread 由 libc 提供）。Android 官方文件亦指出 Vulkan 可用多個 render threads 平行準備 graphics commands，但這與 CPU jobs pool 是不同工作域；若未來 profiling 證明 command recording 是 bottleneck，才另建 render-command workers/command-pool ownership。不把 Java Thread/JNI 引入 native worker。Game/Render thread split 尚未實作。

## Source implementation

新增：
- src/platform/android/android_jobs.c

修改：
- android/jni/Android.mk
- scripts/check_android_env.sh

Backend features:
- pthread worker threads、mutex/condition variables、bounded queue（128 jobs）。
- parallel_for disjoint half-open ranges、caller participation、synchronous batch barrier。
- callback failure propagation；所有 ranges 完成後才 return。
- worker creation partial failure fallback、zero-worker caller fallback。
- wait 與 join-based shutdown；不使用 detached threads。
- Android worker 上限暫設 4；worker_count=0 以 online CPU count - 2 作為初始值並受上限限制。此為保守 oversubscription guard，非實機最佳化結論。
- Workers 不呼叫 JNI、Android Activity API、Vulkan queue 或 presentation。
- src/jobs.h unchanged；Windows src/jobs.c unchanged。
- Android.mk 已把 android_jobs.c 加入 source list，並加入 src include directory；scripts/check_android_env.sh 也檢查該檔案存在且已列入 Android.mk。
- android_entry.c 尚未呼叫 silk_jobs_init；worker pool 尚未啟動。

## Host test

以 host C compiler 編譯 backend：
`cc -std=c11 -Wall -Wextra -Wpedantic -Werror -pthread`

以目前 repository 的 tests/jobs_test.c 測試邏輯（取自 branch）編譯執行，通過：
- 未初始化 pool 與 shutdown 後的 serial fallback。
- 每個 index exactly once、remainder partition 與 callback failure completion barrier。
- GCC 與 Clang 17 均以 -Wall -Wextra -Wpedantic -Werror 編譯通過。
- 額外 8 concurrent callers × 100 batches，以及 500 次 automatic worker sizing／init／dispatch／shutdown cycles，在 AddressSanitizer + UndefinedBehaviorSanitizer 下通過，無錯誤報告。

這不是 Android NDK/Bionic build、Android device test、正式 tests/jobs_test.c target integration、TSAN 或性能 benchmark。

## 修改文件

- docs/WORK_PROMPT.txt：補入 Android 官方 threading recommendation 與本專案決策。
- docs/android/IMPLEMENT_PLAN.md：補入 Game/Render/Worker policy、threading evidence，更新 Phase 2/3 status。
- docs/android/IMPLEMENT_DETAIL.md：更新 jobs backend implementation contract。
- docs/android/WORK_STATUS.md：更新 build/device evidence、Phase 2 partial status 與 jobs backend。
- docs/android/BUILD_ENVIRONMENT.md：更新 source list、Bionic pthread linkage 與目前驗證界線。
- README.md：更新 smoke/device evidence、jobs backend 尚待 NDK build/core integration 的限制。
- scripts/check_android_env.sh：加入 Android jobs backend source presence/source-list checks。
- docs/LAST_WORK_REPORT.md：本報告。

## 未修改／未執行

- 未修改 tests/compile.log 或 tests/debug.log；未虛構任何實機紀錄。
- 未執行 Android NDK Debug/Release build after adding android_jobs.c。
- 未執行 Android device jobs stress、Game/Render thread split、Perfetto trace、CPU/GPU benchmark、thermal sustained test。
- 未整合 portable core、scene geometry、touch input、GLSL/SPIR-V、Vulkan render pipeline 或 Silk materials。
- 未執行 shader compilation、Vulkan validation layers、surface lost/out-of-date recovery、resume-after-pause、orientation/configuration test。

## 下一步

先在原 MSYS2 UCRT64 + pinned NDK/SDK 環境重新執行 Debug 與 Release build，確認 android_jobs.c 的 Bionic pthread compile/link 與 APK/ELF dependency。通過後，建立 Android portable-core test target，抽離 debug.h 的 Windows-only types，再按完整 dependency closure 接入 math/profile/geometry/scene/stocking/skirt/body_pose/camera/picking。不要在 core regression 未通過前啟動正式 scene renderer；Game/Render thread split 需在 renderer ownership contract 固定後實作。
