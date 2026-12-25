# Last Work Report — native-armv8-dev

Date: 2026-12-25

## Work target

在使用者重新建置／實機測試前，依 pinned Android NDK r30 的實際實作移除 NativeActivity deprecated `app_dummy()` 用法，並處理附帶的 `-Wstrict-prototypes` header warning。

Branch: `native-armv8-dev`

## Evidence read

- 依 `docs/WORK_PROMPT.txt` 順序閱讀既有 `docs/LAST_WORK_REPORT.md`、`docs/android/WORK_STATUS.md`、完整 `tests/compile.log` 與 `tests/debug.log`，再讀取 implementation plan/detail、Android entry、Android.mk、Application.mk 與 environment checker。
- `tests/compile.log`：139 lines，NDK 30.0.16248370、SDK Platform 31、arm64-v8a Debug compile/link/package snapshot。它記錄兩項本工作目標 warnings：
  1. NDK `android_native_app_glue.h:342` 的 `void app_dummy();` 舊式 non-prototype declaration，觸發 `-Wstrict-prototypes`。
  2. `android_entry.c:643` 的 `app_dummy();` call，觸發 `-Wdeprecated-declarations`。
  該 log 另保留前次已修正的 Vulkan physical-device pointer mismatch warning；它是舊 snapshot，不能當成本輪 source/build 驗證。
- `tests/debug.log`：55 lines，Xiaomi 22041219NY / Android 12 API 31 / Mali-G57 MC2 / Vulkan 1.1.177；最後事件為 `window initialized`，沒有 `SESSION_END`。它與本輪 NativeActivity glue warning 修正無直接 runtime 關係。
- 兩份 test logs 均保持原樣。

## Findings and official NDK guidance

- Deprecated warning 來自 app code 仍呼叫 `app_dummy()`。
- Strict-prototype warning 則來自 NDK header 自己仍宣告舊式 `void app_dummy();`；不應為了這一個 upstream header warning 全域關閉 `-Wstrict-prototypes`。
- AOSP NDK r30 header 對該函式的 deprecated text 原文為：
  > “Calls to app_dummy are no longer necessary.”
  
  核實翻譯：不再需要呼叫 `app_dummy()`。
  
  Source title: **sources/android/native_app_glue/android_native_app_glue.h** (Android Open Source Project, NDK r30; no individual author identified on the source file). URL:
  https://android.googlesource.com/toolchain/prebuilts/ndk/r30/+/refs/heads/androidx-lifecycle-release/sources/android/native_app_glue/android_native_app_glue.h
- Clang Compiler User's Manual, **Controlling Diagnostics via Pragmas**（LLVM Project）說明 diagnostic pragmas 可將 warning suppression 限制在 push/pop 區段，並在 pop 時還原原診斷狀態。URL: https://clang.llvm.org/docs/UsersManual.html#controlling-diagnostics-via-pragmas
- 同一 NDK r30 glue module 的 `Android.mk` 匯出：
  `LOCAL_EXPORT_LDFLAGS := -u ANativeActivity_onCreate`
  
  意義：向 consumer target 匯出 linker `-u` 選項，以要求 linker 保留 `ANativeActivity_onCreate` symbol。這是目前 app target 不再需要 app-side dummy call 的 linker retention mechanism。
  
  Source title: **sources/android/native_app_glue/Android.mk** (Android Open Source Project, NDK r30; no individual author identified on the source file). URL:
  https://android.googlesource.com/toolchain/prebuilts/ndk/r30/+/refs/heads/androidx-lifecycle-release/sources/android/native_app_glue/Android.mk
- Android Developers 的 NativeActivity sample page 仍展示 `app_dummy()` sample call；這與 pinned NDK r30 header 的 deprecation 及同版本 glue module 的 exported linker flag 不一致。此工作以實際使用中的 pinned NDK r30 header/module source 為準，而非照搬舊 sample snippet。Sample title: **範例：native-activity** (Android Developers). URL:
  https://developer.android.com/ndk/samples/sample_na

## Changes

1. `src/platform/android/android_entry.c`
   - 移除 `android_main()` 中唯一的 `app_dummy();` call。
   - 在 `#include <android_native_app_glue.h>` 前後加上 Clang diagnostic push/pop；只在這個 NDK header include scope 忽略 `-Wstrict-prototypes`，避免 upstream 舊式 declaration 警告。Project source 的 `-Wall -Wextra -Wpedantic` 與 strict-prototype checking 仍保留。
   - Commits `d8c8d935843837a878a566a4fe1988be5673cc78`、`39faef1e0abbe73327961c47f7dc31c94ed585fc`（補充 diagnostic-scope 註解）。

2. `scripts/check_android_env.sh`
   - 確認 NDK root 的 `sources/android/native_app_glue/Android.mk` 存在，且含 `LOCAL_EXPORT_LDFLAGS := -u ANativeActivity_onCreate`。
   - 確認 app target 仍以 `LOCAL_STATIC_LIBRARIES := android_native_app_glue` 和 `import-module` 引入 NDK glue。
   - 確認 entry source 的 header diagnostic scope 存在，且沒有 app-side `app_dummy()` call。
   - Commits:
     - `8c6ad09bfd220358f87411e1fce53372a69c484a`
     - `fdea9aae049dfefddb0a889f96c46e8e1444b7b7`
     - `fc704f5bbfa72e5e876318fc3378619d864872f2`

3. `docs/android/IMPLEMENT_DETAIL.md`
   - 記錄 NDK r30 linker retention contract、app_dummy removal 與局部 header-warning suppression rule。
   - Commit `17e67db0227ae7efb78cacc600e6412fa4465845`.

4. `docs/android/IMPLEMENT_PLAN.md`
   - 補充 NativeActivity entry 的 NDK r30 linker retention contract，並將 entry 語意更正為 NativeActivity 而非 JNI。
   - Commits `e3efda98d3afac705916fbdea8d27b9907d7fafe`、`66c0e70e918e11c045bd2b46f922187e154a0d11`.

5. `docs/android/WORK_STATUS.md`
   - 加入 NativeActivity glue warning cleanup status 與 §45 根因、來源、修改、impact review、驗證限制。
   - Commits `c5600d75a219ec31f47d32729c09b1630acf2cd5`、`ed122d0d465a7d013ff3b37a181e20a9ba2a9faf`、`645aac10230b08d1fb0db818582c83da3a80f00a`、`db83dbb68210f283b2335bb837955f1781c93f8a`。

6. `docs/LAST_WORK_REPORT.md`
   - 依工作原則完整替換為本輪報告。

`android/jni/Android.mk` 與 `android/jni/Application.mk` 不需修改：既有 static glue import、NDK target 與 warning flags 已正確。此次在 environment checker 加入 assertions，避免未來不慎移除 linker retention 或 static module import。

## Recursive impact review

- 檢查 `android_main(struct android_app *)`、app callback fields、NativeActivity event/poll loop、command/input handlers 與 lifecycle owners；沒有任何 app-side code 依賴 `app_dummy()` 的 runtime side effect，它只曾作為舊式 linker anchor。
- 核對 NDK r30 glue module exported `-u ANativeActivity_onCreate`、app `LOCAL_STATIC_LIBRARIES` 及 `import-module`；沒有切換至 `LOCAL_WHOLE_STATIC_LIBRARIES`、複製 NDK glue source 或修改 NDK 安裝目錄。
- `-Wstrict-prototypes` 只在 NDK glue header include scope 局部忽略；沒有使用 `-Wno-strict-prototypes` global flag，也沒有關閉 `-Wdeprecated-declarations`。
- 未改變 Activity manifest、application library name、ABI/API level、ELF export policy、runtime dependencies、Vulkan renderer、CPU simulation、input、lifecycle behavior 或 asset packaging。
- `tests/compile.log`、`tests/debug.log` 未修改；不以舊 build log 推論本輪 warning 已消失。

## Verification

Executed:

- 讀取完整 compile/debug logs 並核對兩個 warning 的來源位置。
- 核實 Android Open Source Project NDK r30 header 的 deprecation attribute，以及同版 glue module Android.mk 的 exported linker flag。
- Local Clang fixture：包住 NDK header include 的 diagnostic pragma 可消除 `-Wstrict-prototypes`；若保留 deprecated call，`-Werror=deprecated-declarations` 仍會使 compilation 失敗。這只驗證 Clang diagnostic scope，不是 Android NDK target build。
- Local Bash snippet：驗證新增的 deprecated-call grep pattern 與 NDK linker-flag assertion 的 shell syntax/behavior。
- 從 GitHub 讀回修改後的 entry source、checker、Android.mk、Application.mk 與相關文件；確認 app-side deprecated call 已移除，static glue import 未改動。
- Branch HEAD 在本報告 commit 前為 `db83dbb68210f283b2335bb837955f1781c93f8a`。

Not executed:

- 完整 `bash -n scripts/check_android_env.sh`；此執行環境沒有 local repository checkout，container 亦無法解析 GitHub raw host，故只對新增 shell snippet 做語法/行為測試。
- `bash scripts/check_android_env.sh --build`。
- NDK Debug/Release build、APK link/export audit、package/signature verification、device install/launch 或實機 log collection。

本輪不能宣稱兩項 warning 已由完整 NDK build 證明消失。下一次使用 pinned NDK 30.0.16248370 執行完整 environment checker 及 Debug/Release build，確認 `android_entry.c` compilation 不再出現這兩項 warnings，並從新建置的 `libsilk_android.so` 確認 `ANativeActivity_onCreate` 仍被匯出。舊 `tests/compile.log` 保持原樣，須由真實建置生成新 log。
