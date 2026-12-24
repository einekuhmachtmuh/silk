# 本輪工作報告（2026-12-24：Android evidence reconciliation 與 renderer profiling gate）

## 結論

本輪先核對 branch native-armv8-dev 的工作提示、最新 source、兩份實機／建置 logs 與 Android renderer 文件。確認舊 LAST_WORK_REPORT.md、WORK_STATUS.md、BUILD_ENVIRONMENT.md 的「core source 尚未 build／實機執行」描述已被後續提交的 logs 取代。

現有證據可確認 CPU scene/core source 已完成一次 Debug NDK build/package，並在 Xiaomi 22041219NY／Android 12／Mali-G57 MC2 上完成 CPU scene initialize/validate、Vulkan surface/swapchain one-shot clear/present 與 resize recreation。這不代表 Release、touch picking/drag、SILK scene rendering 或持續 frame loop 已完成。

本輪沒有開始正式 CPU/GPU scene renderer。原因是 GLSL→SPIR-V reproducible toolchain、pipeline ABI manifest、GPU resource upload/draw path 與 visual regression gate 均尚未建立；提前加入 draw code 會跨越尚未封閉的依賴。已先把「render implementation 與 CPU/GPU profiling 同批完成」寫成硬性規則，供下一個 renderer source change 執行。

## 本輪讀取與核對

- 完整讀取 docs/WORK_PROMPT.txt、docs/LAST_WORK_REPORT.md、docs/android/WORK_STATUS.md、tests/compile.log、tests/debug.log。
- 依工作範圍讀取 docs/android/IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md、VULKAN_GL_OPT_GUIDE、BUILD_ENVIRONMENT.md、ACTIVITY_DECISION.md、docs/android/legacy/SILK_REF.md 的初始化、frame scheduling、picker/input、CPU/GPU 分工部分，以及 Android entry/core/scene/picker/gesture/debug-scope 目前 source。
- 比較 branch logs、HEAD commits 與文檔狀態；未把較早的歷史工作表格視作最新 runtime evidence。

## 已核實 evidence

### Debug build/package

tests/compile.log 記錄 Windows／MSYS2 host、NDK 30.0.16248370、SDK Platform 31、Build-Tools 37.0.0、JDK 17.0.12。Log 明確包含目前 Android source graph 中的 core_app、profile、geometry、scene、skirt、renderer_pick、android_debug_scope，以及 entry/input/jobs/Vulkan smoke/debug logger 的 arm64-v8a compilation；shared library link/install、AAPT2、ZIP alignment、APK package/ELF checks 與 apksigner v3 verification 成功。

這是 Debug build/package evidence。沒有 Release build evidence，亦不代表本輪新增文件要求已由新 APK 驗證。

### Android device runtime

tests/debug.log 記錄 Xiaomi 22041219NY、Android 12/API 31、AArch64、8 online CPUs、Mali-G57 MC2。CPU scene initialization 與 validation 成功；Vulkan surface/swapchain one-shot clear/present 及 resize recreation 成功。Pause、lost-focus、term-window、stop、destroy events 有記錄。

Scene init started/completed 兩個 monotonic event timestamp 相差約 3.408 秒。這是 log event markers 之間的 wall-clock 區間，不是 CPU profiler scope result，也不是 frame/GPU benchmark。GPU snapshot 的 timestamp period/valid bits 是 capability data，不是已測得的 GPU elapsed time。

SESSION_END 缺失；不能從缺少 marker 單獨推論 crash 或正常結束。

## 文件修改

- docs/WORK_PROMPT.txt：加入 CPU/GPU renderer profiling 必須與首次相關 source implementation 同批提交的規則。
- docs/android/IMPLEMENT_PLAN.md：明確規定 Debug compile-time scopes、GPU timestamp feature checks、fence-based query readback 與 Release compile-out；修正 core source graph／Phase 3 狀態。
- docs/android/IMPLEMENT_DETAIL.md：新增 §18.4 profiler implementation contract，記錄目前 CPU scope 每筆輸出 logcat、尚無 bounded aggregation 與 GPU timestamp profiler。
- docs/android/VULKAN_GL_OPT_GUIDE：補充 hot-frame sampling、query ring、timestamp validity 與 Release isolation 原則。
- docs/android/BUILD_ENVIRONMENT.md：同步 Debug profiling gate 與當前 build/runtime evidence，修正舊 scaffold limitation。
- docs/android/WORK_STATUS.md：修正狀態摘要並新增 §19，保留舊節作歷史紀錄。
- docs/LAST_WORK_REPORT.md：完整更新成本輪工作報告。

## 未執行項目與限制

- 本輪沒有修改 C source、Android.mk、shaders、assets 或兩份 test logs。
- 沒有執行 host core/jobs/touch runners、GCC/Clang variants、ASan/UBSan。
- 沒有重新執行 Android Debug／Release NDK build、APK signing/install 或新一輪實機測試。
- 本工作環境無可用的 repo checkout；GitHub clone 解析失敗，且沒有使用者指定的 NDK/SDK/adb host setup。文件修改只能做 GitHub tree/commit 更新，不能聲稱編譯或 runtime PASS。
- 現有 android_debug_scope.c 的 CPU scope 每筆直接寫 logcat，沒有 bounded aggregation；不適合直接擴大成高頻 frame profiler。GPU timestamp query／GPU profiling macros 尚不存在。
- 沒有修改 tests/compile.log 或 tests/debug.log；保留使用者交付的原始證據。

## 下一個實作 gate

1. 先接通 CPU picker 與 gesture owner，完成 ordinary/rise stocking patch、skirt、blocked surface、background 的分流與 owner lifetime；將 stocking.c／必要 body-pose source 的依賴閉包、build/test graph 一併確認。
2. 完成可重現 GLSL→SPIR-V compiler/validation/reflection pipeline 與 C/GLSL ABI manifest。
3. 開始第一個正式 Vulkan scene draw path 時，同批建置 bounded Debug CPU profiler 與 per-frame GPU timestamp query ring；Release compile out，並在實機以 GPU timestamps／CPU scopes 建立可比較 baseline。
4. 依工作提示在使用者原有 pinned MSYS2 UCRT64 + NDK/SDK 環境重建 Debug/Release、執行 host tests、安裝 Debug APK，收集新的原始 tests/debug.log。不得以本輪舊 logs 代替新 source 的驗證。

## 本輪沒有變更的實機／build logs

tests/compile.log、tests/debug.log 均未修改。
