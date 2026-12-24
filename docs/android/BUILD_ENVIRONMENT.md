# MSYS2／Android NDK 建置環境與腳本契約

本文定義 native-armv8-dev 在 Windows host／MSYS2 UCRT64 下的 Android build 前置檢查、Gradle orchestration 與 Debug／Release 差異。它是 build-system contract，不代表 Android project 或 APK 已經存在。

## 1. Host environment

在 MSYS2 UCRT64 terminal 執行：

```bash
export NDK_ROOT='/c/Android/Sdk/ndk/<installed-version>'
export ANDROID_SDK_ROOT='/c/Android/Sdk'
export JAVA_HOME='/c/Program Files/Java/<supported-jdk>'
export SILK_CMAKE_VERSION='<exact-sdk-cmake-version>'

bash scripts/check_android_env.sh --environment-only
```

路徑可使用 MSYS2 path 或 Windows path；腳本會透過 `cygpath` 正規化。不得把 `NDK_ROOT` 設成 Android SDK 根目錄或 NDK 的 parent directory。

| Variable | Required | Meaning |
|---|---:|---|
| `NDK_ROOT` | Yes | NDK root；必須含 `source.properties` 與 `toolchains/llvm/prebuilt/windows-x86_64` |
| `ANDROID_SDK_ROOT` | Yes | Android SDK root；`ANDROID_HOME` 可作 fallback |
| `JAVA_HOME` | Recommended | 指向 JDK root；若未設定，`java` 與 `javac` 都必須在 PATH |
| `SILK_CMAKE_VERSION` | Build required | Android SDK `cmake/<version>` 的精確版本，並由 Gradle externalNativeBuild 使用 |
| `VULKAN_SDK` | Conditional | 當 GLSL sources 存在且 `spirv-val` 不在 PATH 時，供 checker 尋找 SPIRV-Tools |

JDK major version 不在腳本內硬編碼。它必須與 repo 所鎖定的 Gradle Wrapper、Android Gradle Plugin（AGP）版本相容；`gradlew` 啟動與 build task 才是最後相容性檢查。只安裝 JRE 不足以編譯 Android project。

## 2. Required packages and checks

`scripts/check_android_env.sh` 會檢查：

1. Host 是 MSYS2 UCRT64，並具備 `cygpath`、`find`、`grep`、`sed`、`head`、`wc`、`tr` 等基本工具。
2. `NDK_ROOT/source.properties`、NDK revision，以及 Windows host 的 NDK Clang、LLVM archiver、strip、readelf。
3. Android SDK Platform 31、至少一個 Build-Tools package（`aapt2.exe`）。
4. Android SDK 內指定版本的 CMake package，且該 package 同時包含 `ninja.exe`。
5. JDK runtime 與 compiler（`java`、`javac`）。
6. 若 repo 已有 Vulkan GLSL source，則額外要求 `glslc` 與 `spirv-val`；目前只有 legacy HLSL，不會因 GLSL tools 尚未安裝而誤報失敗。
7. `--build` 模式額外檢查 Gradle Wrapper、app module、CMakeLists、`externalNativeBuild`、NDK_ROOT／CMake version／ABI／API 31／Debug macro／test flag 傳遞，以及 Debug native-test／Release package-audit Gradle tasks。

腳本只檢查，不會自行下載或安裝 SDK、NDK、JDK、CMake、Ninja、Gradle plugin 或 Vulkan SDK；避免未經確認變更使用者開發環境。

## 3. CMake and Ninja decision

本 branch 的 `docs/WORK_PROMPT.txt` 與 IMPLEMENT_PLAN 已指定 **CMake + Gradle externalNativeBuild**。因此本次腳本依既定決策檢查 CMake。

這不是 Android NDK 或 Gradle 的普遍硬性要求：Android Gradle Plugin 的 `externalNativeBuild` 官方支援 CMake 與 `ndkBuild` 兩種 backend；Android 官方也明確指出，只使用 `ndk-build` 時不需要安裝 CMake。若改採 `ndk-build`，可使用 NDK 內的 `ndk-build.cmd`／`Android.mk`，避開 CMake 與 Ninja，但必須先同步修改 WORK_PROMPT、Plan、Detail、CMakeLists 檢查及 Gradle wiring，不能只在 build.sh 偷換 backend。

目前既定的 CMake 路徑由 Gradle Wrapper 管理 CMake configure/build 與 NDK Clang；AGP 的 CMake build command 使用 Ninja generator，Android SDK CMake package 內含相應 Ninja executable。故本 branch 現階段需安裝指定 SDK CMake package 與其 Ninja；不需要另外從 MSYS2 安裝另一套 CMake/Ninja，也不由 shell script 自行維護第二套 build graph。

官方依據：
- Android Developers, **Link Gradle to your native library** — https://developer.android.com/studio/projects/gradle-external-native-builds.html
- Android NDK, **CMake** — https://developer.android.com/ndk/guides/cmake.html
- Android Developers, **Install and configure the NDK and CMake** — https://developer.android.com/studio/projects/install-ndk

若要完全排除 CMake/Ninja，下一步應先批准改採 `ndk-build`，再一起更新上述架構文件與 scripts；本次不自行偏離 WORK_PROMPT。

## 4. Gradle project contract

Android project 建立時，Gradle configuration 必須：

- 使用 repo 內 Gradle Wrapper；不得依賴開發機未鎖版本的 global Gradle。
- 將 `-PsilkNdkRoot` 指向的絕對 NDK path 設為 AGP 的 `ndkPath`，來源由 `NDK_ROOT` 傳入。
- 將 `-PsilkCmakeVersion` 設為 AGP `externalNativeBuild.cmake.version`；此值必須與 `SILK_CMAKE_VERSION` 相同。
- 限定 `arm64-v8a`，native target 使用 `ANDROID_PLATFORM=android-31`。
- 提供 `:app:verifyDebugNative` 與 `:app:verifyReleasePackage` tasks；前者負責 Debug native regression gate，後者負責 Release APK／ELF／ABI/package audit。
- 以 `silkDebugInstrumentation` property 控制 CMake 的 `SILK_DEBUG`，以 `silkBuildTests` 控制 native test targets；不可只依賴 Gradle variant 名稱而未驗證 C compiler definitions。

Gradle Wrapper 與 AGP 的版本必須在首次可重現 build 前一起固定，並在工作報告記錄；不要在尚未建立 project 時猜測版本。

## 5. Build modes

`bash scripts/build.sh <mode>` 保留三種模式：

| Mode | Gradle tasks | Native flags / policy |
|---|---|---|
| `debug` | `:app:assembleDebug`, `:app:testDebugUnitTest`, `:app:verifyDebugNative` | `SILK_DEBUG=1`、Debug symbols、compile-time CPU/GPU diagnostics、native test targets enabled |
| `release` | `:app:assembleRelease`, `:app:verifyReleasePackage` | `SILK_DEBUG=0`、native test targets disabled、no high-volume profiler/query instrumentation |
| `clean` | 若 Wrapper 存在則執行 `clean` | 清除 `build/`、`dist/`、`app/build/`、`app/.cxx/`；不要求 NDK/JDK/SDK 環境變數 |

### Debug macro contract

Debug-only measurement/test code 必須有 compile-time boundary：

- CPU timing、GPU timestamp query、per-frame profiler、verbose diagnostic 與 debug-only assertions 由 `#ifdef SILK_DEBUG` 或 `SILK_DEBUG_*` macros 控制。
- Release macro expansion 必須是 no-op，且不可評估 macro arguments、建立 timer/query object 或留下高頻量測成本。
- Native regression test source／targets 由獨立的 `SILK_BUILD_TESTS` 控制；不能只靠 runtime flag 隱藏測試。
- Release 保留必要 fatal-error diagnostics，但不建立 Debug profiler/query infrastructure。
- 測試程式碼與測量程式碼不是同一件事：測試 targets 由 `SILK_BUILD_TESTS` 控制；production code 的 instrumentation 由 `SILK_DEBUG` 控制。

目前 `src/debug.h` 的 `SILK_DEBUG_CPU_BEGIN/END` 等 macros 是既有 Windows baseline 的參考；該 header 仍 include `windows.h` 並暴露 HRESULT/DWORD，因此不能直接納入 Android target。Android port 必須依 IMPLEMENT_DETAIL §13.2 先建立 platform-neutral diagnostics interface，再提供 Android backend。

## 6. Current repository blockers

截至本文件建立時，branch 尚無：

- `gradlew`、`gradle/wrapper/`、`settings.gradle(.kts)`；
- `app/build.gradle(.kts)`、Android manifest／Activity；
- Android CMakeLists／native Android entry；
- Vulkan GLSL source 與 SPIR-V validation pipeline。

因此 `scripts/check_android_env.sh --environment-only` 只能在使用者實際 MSYS2 環境中檢查已安裝套件；`--build` 會在缺少 project prerequisites 時明確停止。Debug／Release APK build 尚不能執行，也不得把 legacy Windows Makefile、HLSL 或 tests/compile.log 當作 Android build evidence。
