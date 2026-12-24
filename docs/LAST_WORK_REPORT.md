# 本輪工作報告（2026-12-24：NativeActivity build scripts 與專案骨架）

## 結論

延續既有 NativeActivity／ndk-build／手動 APK packaging scaffold，完成 package config、runtime asset staging 和 Android/Vulkan 專用目錄骨架。沒有引入 Gradle、AGP、CMake、Ninja 或另一層 Activity wrapper。當前 native target 仍只編譯 lifecycle logging entry；portable simulation core、touch input、asset loader、Vulkan renderer、SPIR-V pipeline 尚未納入。

## 修改與新增檔案

- android/package.properties：集中記錄暫定 applicationId、arm64-v8a、min/target SDK 31、versionCode 與 versionName。
- android/ASSETS.md：定義 GLSL source／SPIR-V runtime payload 分離、texture/data ownership、APK 相對路徑；目前沒有實際 SPIR-V、texture 或 data payload。
- android/assets/shaders/.gitkeep、android/assets/textures/.gitkeep、android/assets/data/.gitkeep：建立 runtime asset 分層目錄。
- shaders/vulkan/.gitkeep、src/renderer/vulkan/.gitkeep、tests/android/.gitkeep：建立 GLSL source、Vulkan backend 與 Android tests 的空目錄骨架；尚無實作程式。
- scripts/check_android_env.sh：驗證 package properties、applicationId／ABI／SDK levels／version，交叉核對 Manifest 與 Application.mk，並檢查 runtime asset 及 Vulkan/test source directories。
- scripts/build.sh：由 package properties 取得 ABI、SDK levels 與版本預設值；保留 version environment overrides；遞迴 staging android/assets/ 一般檔案並加入 APK assets/，排除 .gitkeep，逐項檢查預期 archive entries。
- docs/WORK_PROMPT.txt、docs/android/BUILD_ENVIRONMENT.md、docs/android/IMPLEMENT_PLAN.md、docs/android/IMPLEMENT_DETAIL.md、docs/android/WORK_STATUS.md：記錄 package config、asset hierarchy、保留目錄及驗收界線。
- docs/LAST_WORK_REPORT.md：完整更新本輪工作紀錄。

## 設計界線

- android/package.properties 是 package identity／版本與初始平台 baseline；NDK Application.mk 和 Manifest 保留各自必要的原生格式。Environment checker 比對三者，避免 applicationId、ABI 或 SDK levels 漂移。
- android/assets/ 是 APK runtime asset source tree；shaders/vulkan/ 是 GLSL authoring source；編譯後 SPIR-V 才進入 android/assets/shaders/。legacy HLSL／DXBC 不屬於 Vulkan runtime assets。
- src/renderer/vulkan/ 與 tests/android/ 目前只有 .gitkeep；資料夾存在不代表 backend 或 test targets 已完成。
- Build script 只封裝已存在的普通檔案，不會猜測或轉換 texture，也不會自行編譯 GLSL 或驗證 SPIR-V。
- Release key/password 不寫入 repository；applicationId 仍為暫定值，正式發行前須確認 ownership／uniqueness。

## 驗證

- 已對從目前分支讀取的兩支 committed script 執行 bash -n：scripts/build.sh 與 scripts/check_android_env.sh 均通過。
- 以 isolated mock NDK/SDK/JDK fixture 執行 environment checker：合法 package config 通過；將 Application.mk ABI 改為 x86_64 後，checker 依預期拒絕；移除必需的 tests/android 目錄也會被拒絕。
- 以測試 asset tree 驗證封裝：3 個 asset file（含 nested directory／空格檔名）可保留相對路徑，.gitkeep 不入 APK。
- 以 mock ndk-build、aapt2、zipalign、apksigner、keytool、llvm-readelf 執行完整 build.sh Debug orchestration；輸出的 mock APK 具有 native library 和 2 個 runtime assets，archive entry checks 通過。此測試只驗證命令編排與 ZIP staging，不是實際 APK。
- 沒有已確認的真實 Android NDK／SDK Platform 31／Build-Tools；未執行真實 NDK compilation、AAPT2、16 KiB zip alignment、APK signature verification、ELF ABI/dependency audit 或 APK installation。
- 未執行 MSYS2 UCRT64／PowerShell／ndk-build.cmd 路徑，也沒有 Android device；NativeActivity lifecycle、AAssetManager、Vulkan surface/swapchain、input、visual、performance／thermal tests 均未執行。
- tests/compile.log 與 tests/debug.log 沒有修改；仍是 Windows D3D11 historical baseline。

## Git commits

- Package metadata／runtime asset scripts: https://github.com/einekuhmachtmuh/silk/commit/82d4ac8918b2ad2b28621d29e60e688d87844c2a
- Documentation synchronization: https://github.com/einekuhmachtmuh/silk/commit/6e1a51792944a3b6b15373af131979e94693a7d0
- Vulkan/test source directory reservations and checker gate: https://github.com/einekuhmachtmuh/silk/commit/11da63aceffae8cd91d21f0f49580adbc4bc4498