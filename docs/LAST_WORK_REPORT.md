# 本輪工作報告（2026-12-24：Android package metadata 與 runtime asset staging）

## 結論

在既有 NativeActivity／ndk-build smoke scaffold 上，補足 package configuration 與 runtime asset packaging contract。這輪沒有擴大 Activity framework，也沒有引入 Gradle、AGP、CMake 或 Ninja。Android target 仍只編譯 lifecycle logging entry；portable simulation core、touch input、asset loader、Vulkan renderer、SPIR-V pipeline 尚未納入。

## 修改與新增檔案

- `android/package.properties`：集中記錄暫定 applicationId、arm64-v8a、min/target SDK 31、versionCode 與 versionName。
- `android/assets/shaders/.gitkeep`、`android/assets/textures/.gitkeep`、`android/assets/data/.gitkeep`：建立 runtime asset 分層目錄。
- `android/ASSETS.md`：說明 GLSL source 與 SPIR-V runtime payload 分離、texture/data ownership、APK 相對路徑及目前尚無 payload 的限制。
- `scripts/check_android_env.sh`：讀取 package properties，驗證 applicationId／ABI／SDK levels／version，並比對 Android Manifest 與 Application.mk；同時檢查 asset tree。
- `scripts/build.sh`：由 package properties 取得 ABI、SDK levels 與版本預設值；保留 version environment overrides；遞迴 staging `android/assets/` 一般檔案並加入 APK `assets/`，排除 .gitkeep，最後逐項檢查 archive entries。
- `docs/WORK_PROMPT.txt`、`docs/android/BUILD_ENVIRONMENT.md`、`docs/android/IMPLEMENT_PLAN.md`、`docs/android/IMPLEMENT_DETAIL.md`、`docs/android/WORK_STATUS.md`：同步 package config、source/runtime asset 分層與 packaging contract。
- `docs/LAST_WORK_REPORT.md`：完整更新本輪工作紀錄。

## 設計界線

- `android/package.properties` 是 package identity／版本與初始平台 baseline；NDK Application.mk 和 Manifest 仍保留各自必要的 Android 原生格式。Environment checker 透過明確比對防止三者漂移。
- `android/assets/` 是 APK runtime asset source tree；`shaders/vulkan/` 是未來 GLSL source 目錄。SPIR-V 只有在 compiler、target environment、reflection/validation gate 建立後才會進入 runtime asset tree。
- Build script 只封裝已存在的普通檔案，不會猜測或轉換 texture，不會把 legacy HLSL／DXBC 複製進 Android package。
- Asset entry 使用 AAssetManager root-relative path；`.gitkeep` 只供 Git 保留目錄，不會成為 APK payload。
- applicationId 目前仍是暫定值，正式發行前須確認命名空間唯一性與 ownership。

## 驗證與未執行項目

- 本輪沒有 Android NDK／SDK Platform 31／Build-Tools 可供真實 native compile 或 APK package。
- 沒有 release keystore，也沒有執行 AAPT2、zipalign、apksigner、ELF inspection、APK install 或 device launch。
- 未執行 MSYS2 UCRT64／PowerShell／`ndk-build.cmd` 路徑；跨 host quoting 仍待 Windows host 驗證。
- 未執行 Android NDK `ndk-build`，沒有 Android compiler／ABI build PASS。
- 本次改動尚未執行 `bash -n` 或 mock SDK/NDK orchestration harness；不能宣稱腳本 syntax／命令編排已通過。
- `tests/compile.log` 與 `tests/debug.log` 沒有修改；它們仍是 Windows D3D11 historical baseline。

## 尚未完成

- Vulkan GLSL compiler pinning、SPIR-V validation/reflection、shader ABI manifest。
- Android texture decode/format selection、AAssetManager loader、runtime lifetime/error path。
- Portable core、pthread jobs backend、touch/lifecycle state machine、Vulkan surface/swapchain/renderer。
- Android 12 AArch64 實機 launch、input／visual／performance／thermal tests。

## Git

Implementation commit: https://github.com/einekuhmachtmuh/silk/commit/82d4ac8918b2ad2b28621d29e60e688d87844c2a
