# Android ndk-build／手動 APK 建置環境

本文定義 native-armv8-dev 的跨 host 建置方式。native library 由 NDK `ndk-build` 直接編譯；scripts 再使用 Android SDK Build-Tools 封裝與簽署 APK。不使用 Gradle、AGP、CMake 或 Ninja 管理 native build graph。

## Repository path convention

- Repository-relative paths、Bash variables、script arguments 與文件指令一律使用 POSIX/Linux path convention，以 `/` 分隔；不可使用 Windows backslash 或混合分隔符。
- Linux 與 MSYS2 CLANG64 的 shell 內部都保留 POSIX path。外部環境變數若提供 Windows path，先用 `cygpath -u` 正規化。
- 只有呼叫 Windows 原生 `.cmd`／`.bat` 或 PowerShell 時，才在 wrapper 邊界用 `cygpath -m` 轉成 drive-qualified、forward-slash path；不得在一般 script logic 中手動拼接 Windows path。
- NDK 的輸出目錄參數也經同一 wrapper 轉換，避免 Windows backslash prefix 與後續 `/arm64-v8a` suffix 形成混合分隔符。


## 1. Host 與版本 pinning

支援：
- Linux x86_64：直接執行 NDK `ndk-build`。
- Windows：使用 MSYS2 CLANG64 Bash 與其 `/clang64` LLVM toolchain，透過 PowerShell 執行 NDK `ndk-build.cmd`。

必要環境變數：

```bash
export NDK_ROOT='/path/to/android-ndk'
export SILK_NDK_REVISION='<exact Pkg.Revision from source.properties>'
export ANDROID_SDK_ROOT='/path/to/android-sdk'
export SILK_BUILD_TOOLS_VERSION='<exact installed Build-Tools version>'
export JAVA_HOME='/path/to/jdk' # optional when java/keytool are on PATH

bash scripts/check_android_env.sh --environment-only # also checks host glslc/spirv-val and python3
```

MSYS2 CLANG64 範例使用 POSIX/MSYS path，例如 `/c/Android/Sdk/ndk/<version>`。所有 Bash 內部路徑都維持 `/`；外部 Windows path 先以 `cygpath -u` 正規化，只有 `.cmd/.bat`／PowerShell 呼叫邊界才以 `cygpath -m` 轉換。不得把 `NDK_ROOT` 設成 SDK 根目錄或 NDK parent directory。

`SILK_NDK_REVISION` 必須與 `NDK_ROOT/source.properties` 的 `Pkg.Revision` 完全相同；`SILK_BUILD_TOOLS_VERSION` 必須是 SDK 中存在的目錄名稱。兩者都不會由 script 自動選取「最新版」。首次實際成功 build 後，應將這兩個值記錄在 build report，未確認前不可填造版本。

## 2. Required tools

NDK：
- `ndk-build`（Linux）或 `ndk-build.cmd`（Windows）。
- host-specific NDK LLVM tools：clang、clang++、llvm-ar、llvm-strip、llvm-readelf。
- `source.properties` 必須可讀。

Android SDK：
- `platforms/android-31/android.jar`。
- 指定支援 `zipalign -P 16` 的 Build-Tools directory，含 `aapt2`、`zipalign`、`apksigner`。
- Host `zip` 與 `unzip`。

JDK：
- `java` 與 `keytool`。NativeActivity bootstrap 沒有 Java source，因此不需要 javac 或 d8；apksigner 的 Windows batch wrapper 仍須可找到 Java runtime。
- 若設定 `JAVA_HOME`，應指向完整 JDK root。

MSYS2 host regression tests and Android build scripts require the CLANG64 shell; the default host C compiler is `/clang64/bin/clang.exe` (an explicit `CC` override must still be CLANG64 Clang). UCRT64 is not a supported host environment. Android application code continues to use the pinned Android NDK Clang targeting AArch64/Bionic; CLANG64 is only the Windows host toolchain.\n\nBuild-time shader ABI reflection also requires `python3` on PATH. This is a host-only tool; Python is not packaged into the APK.

目前建置已要求 pinned NDK 內的 `shader-tools/<host>/glslc` 與 `spirv-val`，並要求 Python 3 執行 SPIR-V ABI reflection。工具路徑依 Linux x86_64 或 MSYS2 CLANG64 host 選取；NDK revision 必須與 `SILK_NDK_REVISION` 完全相同。

## 3. Build layout and commands

Native build files：
- `android/jni/Application.mk`：`APP_ABI=arm64-v8a`、`APP_PLATFORM=android-31`、`APP_STL=none`，以及 C-only project flag `APP_CONLYFLAGS += -O3`。
- `android/jni/Android.mk`：single `silk_android` shared library、explicit Android entry／pthread jobs／CPU scene／Vulkan smoke／scene ABI／shader-module／pipeline-layout／graphics-pipeline source list、Debug-only diagnostics source、NDK `android_native_app_glue` 與 `-lvulkan` loader link；`src/` 會加入 include path。Android Bionic pthread 由 `libc.so` 提供，不額外 link `-lpthread`。
- `scripts/check_android_env.sh` 檢查 Android jobs／scene ABI source graph、GLSL sources、shader scripts，以及 pinned NDK 的 `glslc`／`spirv-val`；此靜態檢查不代替實際 shader compile 或 NDK compiler build。
- `android/AndroidManifest.xml`：NativeActivity、native library name、minSdk baseline。
- `android/package.properties`：applicationId、ABI、min/target SDK 與 package version；checker 會比對 Manifest／Application.mk。
- `android/assets/shaders/`、`android/assets/textures/`、`android/assets/data/`：APK runtime asset root；目前只有目錄 placeholders，尚無 Vulkan SPIR-V 或 Android-ready texture/data payload。
- `android/ASSETS.md`：asset source／runtime layout 與 package path contract。
- `android/res/values/strings.xml`：minimal AAPT2 resource input。

執行：

```bash
bash scripts/check_android_env.sh --environment-only
bash scripts/build.sh debug
bash scripts/build.sh release
bash scripts/build.sh clean
```

Debug 設 `NDK_DEBUG=1`、`SILK_DEBUG=1`、`SILK_BUILD_TESTS=0`，產生 debuggable APK。Release 設 `NDK_DEBUG=0`、`SILK_DEBUG=0`，且必須提供 release signing variables。兩種模式使用不同 `build/android/{debug,release}/ndk/{obj,libs}`，避免 build flag 變更沿用舊 object files。

### Native C optimization contract

- Debug／Release 均以 `APP_CONLYFLAGS += -O3` 設定 C translation units 的 optimization level；此 project-wide flag 放在 `android/jni/Application.mk`，不放在 `Android.mk`。`scripts/build.sh` 的 `build-config.txt` 記錄 `NDK_C_OPTIMIZATION=-O3` 及其設定來源。
- NDK 的 mode defaults 本身不是 O3：官方 `ndk-build` 文件說明 `NDK_DEBUG=1` 對應 `-O0`、`NDK_DEBUG=0` 對應 `-O2`。官方 `Android.mk` 文件建議不要在該檔修改 optimization/debugging level；`APP_OPTIM` 只接受 `debug` 或 `release`，不能指定數值等級。
- NDK r30 的 `build/core/setup-app.mk` 會把 `NDK_APP_VARS` 中的 `APP_*` 設定映射為 `NDK_APP_*`；`definitions.mk` 將 `APP_CONLYFLAGS` 列入該清單。其 C compile flags 順序是 `TARGET_CFLAGS` → `NDK_APP_CFLAGS` → `NDK_APP_CONLYFLAGS` → `LOCAL_CFLAGS` → `LOCAL_CONLYFLAGS`。本專案目前未在後兩個 module-specific flag 中設定另一個 optimization level，因此 `APP_CONLYFLAGS += -O3` 覆蓋 mode default；Debug 的 `NDK_DEBUG=1`、`SILK_DEBUG=1`、debug symbols 與 debuggable APK 設定仍獨立保留。這不代表 Debug binary 仍是未最佳化的 `-O0`。
- `scripts/check_android_env.sh` 驗證 O3 只在 `Application.mk` 設定，並先移除 `Android.mk` 的註解再檢查是否有 module-level optimization override，避免註解文字誤觸發。NDK r30 source-order 判讀以本專案 pin 的 NDK revision `30.0.16248370` 為基準。
- `SILK_NDK_VERBOSE=1` 會將 `V=1` 傳給 ndk-build。下一次 Debug／Release build 應檢查每個 C compile command：其最後一個 `-O` option 預期為 `-O3`。保存的 `tests/compile.log` 沒有 verbose compiler commands，不能用它反推先前 APK 的實際 optimization level。

Release signing variables：
- `SILK_RELEASE_KEYSTORE`
- `SILK_RELEASE_KEY_ALIAS`
- `SILK_RELEASE_STORE_PASSWORD`
- `SILK_RELEASE_KEY_PASSWORD`

密碼以 environment variables 傳入 apksigner，禁止寫入 tracked files。Debug keystore 只在 `build/android/debug.keystore` 自動產生（檔案被 .gitignore 排除），其測試密碼不得用於正式發行。

Optional：
- `SILK_BUILD_JOBS`：ndk-build parallel jobs，預設 4。
- `SILK_VERSION_CODE`：覆寫 package.properties 的 APK version code（預設 1）。
- `SILK_VERSION_NAME`：覆寫 package.properties 的 APK version name（預設 0.1.0-dev）。
- `SILK_NDK_VERBOSE=1`：以 ndk-build `V=1` 顯示實際 compiler/linker command lines；預設為 0。

輸出：
- Native: `build/android/debug/ndk/libs/arm64-v8a/libsilk_android.so`、`build/android/release/ndk/libs/arm64-v8a/libsilk_android.so`。
- APK: `dist/silk-debug.apk`、`dist/silk-release.apk`。
- intermediate package、build config 與 ELF dynamic-section record 留在 `build/`。

## 4. Manual APK packaging pipeline

1. 從 repository root 執行 `aapt2 compile --dir android/res -o <compiled-resources>`，讓 AAPT2 由 resource root 枚舉資源檔；此方式會重編該目錄內所有資源，適合目前規模很小的 scaffold。
2. 將輸出的所有 `.flat` 檔案作為一般 input-file arguments 傳給 `aapt2 link`（不是 overlay-only 的 `-R` 參數），與 manifest、SDK Platform 31 的 `android.jar` 一起建立 unsigned base APK。
3. zip 將未壓縮的 `lib/arm64-v8a/libsilk_android.so` 加入 package；`android/assets/` 的一般檔案遞迴加入 APK `assets/`，保留相對路徑並使用 ZIP compression；空目錄與 `.gitkeep` 不入包。
4. `zipalign -P 16` 將未壓縮 `.so` 對齊 16 KiB page boundary，且必須在簽署前執行；apksigner sign 簽署；再執行 `zipalign -c -P 16`、apksigner verify、unzip entry check 及 llvm-readelf。
5. `scripts/build_vulkan_shaders.sh` 以 pinned NDK 的 `glslc --target-env=vulkan1.1` 產生 SPIR-V 1.3，執行 `spirv-val --target-env vulkan1.1`，再由 host `python3` reflection checker 驗證 stage、vertex locations、descriptor set/binding、std140 member offsets、column-major matrix stride 與 push-constant offsets。輸出及 tool/source/binary hash manifest 留在 `build/android/{debug,release}/shaders/`。
6. Release APK 使用明確提供的 signing key；沒有 key 時 build fail-fast，不輸出假裝可發布的 unsigned release APK。

APK runtime asset path 以 `AAssetManager` root-relative path 表示，例如 `shaders/<name>.spv`、`textures/<name>`、`data/<name>`。scripts 只負責封裝已存在 payload，不負責編譯 GLSL、驗證 SPIR-V 或轉換 texture。

目前 manifest 使用 Android framework NativeActivity，`android:hasCode=false`，不含 Java/Kotlin component，因此 AAPT2 output 無需 DEX。若將來改用 GameActivity、增加 Java/Kotlin bridge，或要產生 AAB，必須把 DEX/Gradle/Bundletool 等新增流程明確納入，不能沿用此 no-Dex pipeline 假裝支援。

## 5. Debug／Release and tests

- Debug：`SILK_DEBUG=1`、`NDK_DEBUG=1`，產生 symbols 與 instrumentation build。
- Release：`SILK_DEBUG=0`、`NDK_DEBUG=0`，compile-time 移除高頻 profiling/test instrumentation，保留必要 fatal diagnostics。
- CPU/GPU renderer profiling 的硬性 gate：首次加入 frame preparation／draw pass 時，同一批加入 SILK_DEBUG compile-time-gated CPU scopes 與 GPU timestamps；Release 不建立 query pools 或 sample state。GPU query 依實際 queue timestamp support／valid bits 與 timestamp period，fence 完成後讀取，不 busy-wait；CPU submit、GPU pass、queue wait、present 分開記錄。不得逐 frame 同步寫檔。
- Host-only jobs regression：bash scripts/test_android_jobs.sh；直接編譯 android_jobs.c 與 android_jobs_test.c。
- Host-only CPU core regression：`bash scripts/test_android_core.sh`；編譯 body_pose、core_app、profile／geometry／scene、stocking／skirt、renderer_pick／renderer_scene 與 Android POSIX pthread jobs backend，覆蓋 scene initialization/ownership、borrowed-pointer rebase、picker transaction、renderer 11-mesh inventory／stream ownership／fail-atomic behavior 與 teardown。這是 POSIX host test，不是 Android/Bionic test；新增 fixture 在執行前仍只是待測，不代表 PASS。
- Host-only touch regression：bash scripts/test_android_touch.sh；編譯 math.c、camera.c、touch_gesture.c 與 android_touch_gesture_test.c，覆蓋 yaw/pitch、Centroid pan、atan2 roll、ratio zoom、pointer reorder/third-pointer/no-promotion。這些 host runners 均可用 CC=clang 切換 compiler，或設定 SILK_TEST_SANITIZERS=1 啟用 AddressSanitizer／UndefinedBehaviorSanitizer；不使用 NDK，也不驗證 Bionic。
- SILK_BUILD_TESTS=1 仍由 Android.mk 拒絕；尚無 Android/Bionic device test target。Host regression runner 不代表 Android regression suite PASS，Debug build 也不是 native regression suite PASS。
- `scripts/build.sh` 會檢查 NDK output、shader compile／SPIR-V validation／ABI reflection、APK signature、ZIP alignment、native library 與 generated SPIR-V entries、ELF dynamic section；這些只是 build/package gate，不代表 APK 已在 Android device 安裝、啟動或通過 Vulkan runtime test。
- `tests/compile.log` 保存 build／package command output；`tests/debug.log` 是 Android 實機 runtime diagnostics 的主要證據檔。兩者均須按內容中的 host／command／toolchain／target 判讀，不可依檔名假定平台。

### Android debug.log handoff

1. 安裝本次 Debug APK，首次啟動時依 app-specific Settings 頁面手動授予 `MANAGE_EXTERNAL_STORAGE`。
2. Logger 成功啟動時立即以 `O_TRUNC` 完整覆蓋裝置 `/storage/emulated/0/debug.log`，寫入系統快照；其後持續記錄 lifecycle events。離開 Silk 畫面時，`APP_CMD_PAUSE`／`APP_CMD_STOP` 會即時 flush/fsync；Activity destroy 與 event-loop error 也會記錄。
3. 使用者手動將裝置上的檔案複製到 repository，取代 `tests/debug.log`；保留原始內容，不做人工補寫、合併或修飾。
4. 後續每次工作依 `WORK_PROMPT.txt` 先讀取完整 `tests/debug.log`，以其內容作為主要 Android runtime evidence，並將 build evidence 與之分開判讀。

Logger 不等到 shutdown 才第一次寫檔：啟動時寫入 `SESSION_BEGIN` 與系統快照，每個 lifecycle event 都 flush/fsync；`APP_CMD_PAUSE`／`APP_CMD_STOP` 會在離開畫面時留下可立即複製的紀錄。正常銷毀或 event-loop error 會寫入 `SESSION_END`。Crash／force-stop／LMK 等若未執行 finish，最後已 flush 的資料仍在但沒有結束標記；這不會指出確切原因，需查 Android tombstone／logcat。為保留 Android debuggerd，本 logger 不安裝會覆蓋系統 fatal-signal handlers 的自訂 handler。若 `tests/debug.log` 缺失、0 bytes、仍是舊檔或內容不完整，必須如實記錄，不能視為 PASS。助手不得代替使用者覆寫或生成這份實機紀錄。

## 6. Current scaffold and evidence boundary

The current saved `tests/compile.log` (132 lines) records Windows/MSYS2 CLANG64, NDK 30.0.16248370, SDK Platform 31 and Build-Tools 37.0.0. It includes `scene_shader_modules.c`, but does not include the later `scene_pipeline_layout.c` or `scene_graphics_pipeline.c`; it therefore cannot prove the current Vulkan layout/pipeline sources compile. The log does not contain `V=1` compiler invocations, so it cannot independently show the effective final `-O` option. It records Vulkan GLSL/SPIR-V build/reflection, APK packaging, ZIP alignment, apksigner v3 verification and package/ELF checks. It does not prove a Release build.

The current saved `tests/debug.log` is 2026-12-25T01:43:32Z (UTC), for Xiaomi 22041219NY / Android 12 / API 31 / AArch64 / Mali-G57 MC2 / Vulkan 1.1.177. It records successful CPU scene initialization, NativeActivity window initialization, Vulkan surface/swapchain smoke recreation, resize recreation, camera/stocking/skirt input events and `SESSION_END status=normal reason=activity-destroyed`. This snapshot predates `scene_pipeline_layout.c` and `scene_graphics_pipeline.c`; it contains no successful graphics-pipeline creation or scene draw evidence.

The runtime loader and descriptor/pipeline-layout modules now have source integration; this work adds the first `vkCreateGraphicsPipelines` call after swapchain render-pass creation. No saved build or device log verifies these latest modules. No descriptor sets, vertex/index GPU buffers, draw command or continuous scene-render loop exist; the CPU Choreographer callback still updates simulation only, while Vulkan performs the one-shot clear/present smoke. A black screen is therefore still expected.

This execution environment has no checked-out repository, Android NDK, SDK/Build-Tools or adb. No new shell checker, NDK Debug/Release build, APK package, install/launch or device test was executed here. Existing `tests/compile.log` and `tests/debug.log` were read but not modified; do not treat them as evidence for the layout or graphics-pipeline additions.

官方參考：
- Android NDK, **The ndk-build script** — https://developer.android.com/ndk/guides/ndk-build
- Android NDK, **Android.mk** — https://developer.android.com/ndk/guides/android_mk
- Android NDK, **Application.mk** — https://developer.android.com/ndk/guides/application_mk
- Android NDK, **Concepts** — https://developer.android.com/ndk/guides/concepts
- Android Developers, **AAPT2** — https://developer.android.com/tools/aapt2
- Android Developers, **Command-line tools** — https://developer.android.com/tools
- Android Developers, **zipalign** — https://developer.android.com/tools/zipalign
- Android Developers, **apksigner** — https://developer.android.com/tools/apksigner
- Cygwin User's Guide, **cygpath** — https://cygwin.com/cygwin/cygwin-ug-net/cygpath.html
