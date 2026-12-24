# 本輪工作報告（2026-12-24：MSYS2／NDK／Gradle build automation）

## 結論

已依 `docs/WORK_PROMPT.txt`、Android IMPLEMENT_PLAN／IMPLEMENT_DETAIL、既有工作報告與 Windows baseline logs，規劃並建立 MSYS2 UCRT64 下的 Android build environment checker 與 Gradle build driver。保留 `debug`、`release`、`clean` 三種介面。

本輪只完成 build automation scripts 與文件契約；**沒有完成 Android project scaffold，也沒有執行 Android build 或產生 APK**。

## 修改檔案

- `scripts/check_android_env.sh`（新增）：檢查 MSYS2 UCRT64、`NDK_ROOT`、NDK host tools、Android SDK Platform 31、Build-Tools、指定版本的 SDK CMake/Ninja package、JDK（java + javac）；並檢查 Gradle/CMake 的 NDK、CMake version、arm64-v8a、API 31、Debug macro 與 test flag contract；repo 有 GLSL source 時才要求 `glslc` 與 `spirv-val`；提供 `--environment-only` 與 `--build`。
- `scripts/build.sh`（修改）：保留三種模式。Debug 透過 Gradle Wrapper 建置 Debug APK、執行 unit/native verification tasks；Release 建置 Release APK 並執行 package audit；clean 執行 Gradle clean（若 Wrapper 存在）並清除 build/dist/Android intermediate outputs。
- `docs/android/BUILD_ENVIRONMENT.md`（新增）：記錄環境變數、工具檢查、Gradle property/task contract、Debug macro policy 與目前阻礙。
- `docs/android/IMPLEMENT_PLAN.md`（更新）：新增 MSYS2 build orchestration 規畫。
- `docs/android/IMPLEMENT_DETAIL.md`（更新）：新增 scripts、Gradle tasks、CMake flags 與 Debug／Release compile-time instrumentation contract。
- `docs/android/WORK_STATUS.md`（更新）：記錄本輪狀態與未執行項目。
- `docs/LAST_WORK_REPORT.md`（本文件）：完整覆寫本輪報告。

## 工具鏈決策

1. NDK root 僅由 `NDK_ROOT` 指定；SDK root 由 `ANDROID_SDK_ROOT`（或 `ANDROID_HOME`）指定。
2. Gradle Wrapper 是唯一 Gradle entry point；JDK major version 不硬編碼，需與未來鎖定的 Wrapper／AGP 相容。
3. `SILK_CMAKE_VERSION` 指定 Android SDK 中實際安裝且 Gradle 將使用的精確 CMake package；同 package 必須有 Ninja。
4. CMake/Ninja 不是 Android NDK/Gradle 的普遍硬性需求：AGP externalNativeBuild 也支援 ndk-build，官方文件指出只用 ndk-build 不需 CMake。但 WORK_PROMPT 明定 CMake + Gradle externalNativeBuild；本輪依此保留 CMake 路徑，並檢查 SDK CMake package 及其 Ninja generator。若要改成 ndk-build，需先正式修改 WORK_PROMPT／Plan／Detail，再同步改 scripts；不應只在 build.sh 偷換 backend。
5. Debug 以 `SILK_DEBUG` compile-time macro 開啟 profiling／diagnostics，並以獨立 test-build flag 控制 native tests；Release 移除高頻 instrumentation/test targets，但保留 fatal diagnostics。

## 已確認的阻礙與限制

目前 branch 尚無 `gradlew`、`gradle/wrapper`、`settings.gradle(.kts)`、`app/build.gradle(.kts)`、Android manifest／Activity、CMakeLists 或 Android native entry。故 `scripts/check_android_env.sh --build` 會在缺少 project prerequisites 時停止；這是預期的 fail-fast 行為，不是 build failure 的測試結果。

現有 `src/debug.h` 雖有 `SILK_DEBUG_*` compile-time macros，但 include `windows.h` 並公開 HRESULT／DWORD；`src/debug.c` 也依賴 Win32 lock、QPC、OutputDebugString。這些程式碼不能直接納入 Android target，必須先按 IMPLEMENT_DETAIL §13.2 抽離 platform-neutral diagnostics，再建立 Android backend。這次沒有修改 source。

## 驗證與未執行項目

- 已透過 GitHub repository contents/tree 確認目前沒有 Gradle Wrapper、Android app module 或 CMakeLists。
- 對 `scripts/check_android_env.sh` 與 `scripts/build.sh` 執行 `bash -n`，兩者語法檢查 PASS；這不等於在 MSYS2 UCRT64 執行，也不代表 Android build PASS。
- 已檢查既有 Makefile：它是 MinGW／Win32／D3D11／HLSL build，不能作為 Android build driver。
- 已檢查既有 debug macros：CPU profiling call sites 受 compile-time macros 控制；但 Windows backend 尚未跨平台化。
- 已核對 Android 官方文件：AGP externalNativeBuild 可選 CMake 或 ndk-build；CMake route 的 Gradle build command 使用 Ninja generator。來源列於 `docs/android/BUILD_ENVIRONMENT.md`。
- 未在使用者的 MSYS2 UCRT64 環境執行 `check_android_env.sh`；本輪無法讀取使用者本機的 `NDK_ROOT`、SDK、JDK 安裝。
- 未執行 Gradle Wrapper、CMake configure、Ninja、NDK Clang、glslc、spirv-val、native tests、APK/AAB packaging、ELF/APK audit 或 Android device test。
- 未修改 `tests/compile.log`、`tests/debug.log`；它們仍是 Windows D3D11 baseline，不能作為 Android 證據。
- 因尚無 Android Gradle project，本輪沒有 build PASS／APK／runtime PASS 可報告。

## 下一步必要工作

建立最小 Android Gradle project、Wrapper 與 CMake shared-library target；將 `silkNdkRoot`、`silkCmakeVersion`、`SILK_DEBUG`、native test flags 實際接入 AGP/CMake；實作 `:app:verifyDebugNative` 與 `:app:verifyReleasePackage`。之後才可在使用者 MSYS2 環境執行 environment check、Gradle build、SPIR-V validation、APK/ELF audit，並逐步加入 Android source。
