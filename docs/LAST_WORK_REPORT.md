# 本輪工作報告（2026-12-24：改採 ndk-build 與手動 APK packaging）

## 結論

已依使用者新指示，正式撤銷原本 `docs/WORK_PROMPT.txt` 的 CMake + Gradle `externalNativeBuild` 決策，改採：

1. `scripts/build.sh` 直接調用 NDK `ndk-build`（Linux）或 `ndk-build.cmd`（MSYS2 UCRT64）。
2. `android/jni/Android.mk` 與 `Application.mk` 定義 native target、ABI 與 API level。
3. 使用 Android SDK Build-Tools 的 `aapt2`、`zipalign -P 16`、`apksigner` 手動建立與簽署 APK，對未壓縮 `.so` 做 16 KiB page alignment；不使用 Gradle、AGP、CMake、Ninja 管理 native build graph。
4. 初始 APK scaffold 使用 NativeActivity + NDK `android_native_app_glue`，因此不需要 Java source 或 DEX。

**目前建立的是 build／package smoke scaffold，不是已完成的 Android application port。** Native target 只編譯 lifecycle logging entry；portable simulation core、touch input、asset loader、Vulkan renderer、SPIR-V pipeline 均未納入。

## 修改與新增檔案

- `docs/WORK_PROMPT.txt`：將 native build architecture 改為 ndk-build + scripts + manual SDK package；記錄 NativeActivity 暫行 smoke harness、GameActivity 最終評估仍未決。
- `docs/android/IMPLEMENT_PLAN.md`：更新 toolchain、Activity/APK、source layout、phase 1、build scripts 與 acceptance gates。
- `docs/android/IMPLEMENT_DETAIL.md`：改寫 Android build entry、Android.mk/Application.mk、NativeActivity entry、cross-host scripts、APK package stages 與 Debug/Release flags。
- `docs/android/BUILD_ENVIRONMENT.md`：重寫 Linux/MSYS2 requirements、revision pinning、signing variables、manual package pipeline 與限制。
- `docs/android/WORK_STATUS.md`：保留先前工作紀錄，追加本輪架構轉換、檔案與驗證界線。
- `scripts/check_android_env.sh`：檢查 Linux x86_64/MSYS2 UCRT64、NDK revision/host tools、SDK Platform 31、Build-Tools、JDK/keytool、zip/unzip 與 makefile/manifest contract。
- `scripts/build.sh`：直接調用 ndk-build，分離 Debug/Release NDK outputs；透過 aapt2、zip、zipalign、apksigner 封裝與驗證 APK；Release 要求明確 keystore inputs。
- `android/jni/Android.mk`、`android/jni/Application.mk`：新增 single shared-library module，限制 arm64-v8a/API 31，使用 NDK native app glue。
- `android/AndroidManifest.xml`、`android/res/values/strings.xml`：新增 NativeActivity no-Dex package skeleton。
- `src/platform/android/android_entry.c`：新增最小 `android_main` lifecycle logging smoke entry。
- `.gitignore`：排除 build/dist、NDK outputs、APK 與 local keystores。

## 建置決策

- 原 WORK_PROMPT 的 CMake 指示已被本輪新需求取代；沒有保留兩套互相矛盾的 native build graph。
- NDK revision 用 `SILK_NDK_REVISION` 對照 `source.properties`；SDK Build-Tools 使用精確 `SILK_BUILD_TOOLS_VERSION`。版本由實際安裝環境提供，沒有猜測或 pin 未驗證版本。
- Manifest 的暫定 applicationId 為 `com.github.einekuhmachtmuh.silk`；正式發行前仍需確認唯一性與歸屬。
- NativeActivity 目前是避免 GameActivity AAR／Java/Dex dependency 的 smoke choice；沒有實測足以證明它是正式 app 最佳方案。GameActivity 仍保留為後續候選。
- Debug 使用 `NDK_DEBUG=1`、`SILK_DEBUG=1`；Release 使用 `NDK_DEBUG=0`、`SILK_DEBUG=0`。目前 `SILK_BUILD_TESTS=1` 明確拒絕，避免把未移植的 Windows tests 假裝成 Android native tests。

## 驗證與未執行項目

- 本工作執行環境為 Linux x86_64，但沒有可用的 Android NDK/SDK Platform 31/Build-Tools。故沒有真正執行 ndk-build、AAPT2、zipalign、apksigner、APK installation 或 Android device launch。
- `bash -n` 已通過 `scripts/build.sh` 與 `scripts/check_android_env.sh`。
- `clang -std=c11 -Wall -Wextra -Wpedantic -Werror -fsyntax-only` 對 entry source 使用臨時 Android API declarations 通過；這不是 Android NDK sysroot/ABI build。
- GNU Make stub harness 通過 Android.mk 的正常 module parse，且證實 `SILK_BUILD_TESTS=1` 會以預期診斷 fail-fast；此測試沒有執行 NDK 自帶 Makefile/import module。
- Mock SDK/NDK harness 執行 `check_android_env.sh --environment-only`、Debug、Release 與 clean orchestration 均通過；mock ndk-build、aapt2、zipalign、apksigner 只驗證命令編排，不驗證真實 compiler、APK signing 或 APK parser。Mock aligner 只模擬工具介面，沒有證明真實 16 KiB alignment。
- 實際 script 使用 `zipalign -P 16`，並在簽署前處理、簽署後再次檢查；真實 Build-Tools 是否支援該旗標及 APK 是否符合 16 KiB page alignment，仍須在 Android SDK 環境驗證。
- 沒有執行 MSYS2 UCRT64／Windows `ndk-build.cmd` 路徑；PowerShell quoting 與 Windows executable invocation 仍需使用者 host 實測。
- 沒有建立完整 portable core test targets、Android lifecycle/input automated tests、Vulkan renderer/surface/swapchain、GLSL/SPIR-V assets 或 APK/runtime visual/performance acceptance。
- 沒有修改 `tests/compile.log`、`tests/debug.log`；兩者仍是 Windows D3D11 historical baseline。
- 沒有修改既有 Windows `Makefile`、`src/debug.c`、`src/debug.h`、HLSL 或 legacy renderer source。

## Git commits

- Initial ndk-build／APK scaffold and policy switch: https://github.com/einekuhmachtmuh/silk/commit/0e1a0feadb325a7b4d370e959497e03be1a43985
- Windows batch exit-code propagation fix: https://github.com/einekuhmachtmuh/silk/commit/803ab3bdf18f019d9d4439a5152a2b010633306f
- 16 KiB native-library APK alignment and build/documentation update: https://github.com/einekuhmachtmuh/silk/commit/a438a07ce5ec8c19906f02b6e9c2d7a5344c8fe3

## 官方技術依據

- Android NDK, **The ndk-build script**：https://developer.android.com/ndk/guides/ndk-build
- Android NDK, **Android.mk**：https://developer.android.com/ndk/guides/android_mk
- Android NDK, **Application.mk**：https://developer.android.com/ndk/guides/application_mk
- Android NDK, **Concepts**：https://developer.android.com/ndk/guides/concepts
- Android Developers, **AAPT2**：https://developer.android.com/tools/aapt2
- Android Developers, **Command-line tools**：https://developer.android.com/tools
- Android Developers, **zipalign**（16 KiB `.so` page alignment）：https://developer.android.com/tools/zipalign
- Android Developers, **apksigner**：https://developer.android.com/tools/apksigner

## 2026-12-24 Activity decision correction

- 依使用者要求撤回「GameActivity 優先／預設遷移」方向；新增 `docs/android/ACTIVITY_DECISION.md`，比較 NativeActivity、GameActivity 與一般 AppCompatActivity + JNI 的官方文件、跨語言/build/package 成本、input/window/lifecycle、maintenance 與專案適配。
- 暫時保留 NativeActivity + NDK `android_native_app_glue`；GameActivity 只在明確 UI/Jetpack/text-input 需求或可重現 input/lifecycle 問題時重新評估。沒有宣稱 NativeActivity 在效能或 latency 上較優。
- 發現並修正原 manifest 與 no-Dex pipeline 不一致：原本 activity 指向 repository 中不存在的 `SilkGameActivity` class，且 `android:hasCode=true`；另引用未建立的 `@style/AppTheme`。現在改為 `android.app.NativeActivity`、`android:hasCode=false`、framework `Theme.Material.NoActionBar`，並由 checker 驗證 Activity／hasCode／theme 契約。NDK entry、Android.mk native_app_glue、manual AAPT2 packaging 因而重新對齊。
- 修改 `docs/WORK_PROMPT.txt`、IMPLEMENT_PLAN、IMPLEMENT_DETAIL、WORK_STATUS，讓現行 policy、boot chain、input source、build path 與 future migration trigger 一致；舊 Activity 偏好敘述以本節更正。
- 驗證界線：檢查 repository tree 確認沒有 Java/Kotlin source；manifest XML parse 與 Activity／hasCode／native library metadata 靜態檢查通過；checker 的 no-Dex manifest assertions 已加入。尚未有 Android SDK/NDK/device，未執行真實 AAPT2 link、NDK build、APK install/launch 或 NativeActivity lifecycle 測試。不能宣稱 runtime PASS。

官方依據：
- Android Developers, GameActivity: https://developer.android.com/games/agdk/game-activity
- Android Developers, Get started with GameActivity: https://developer.android.com/games/agdk/game-activity/get-started
- Android Developers, Migrate from NativeActivity: https://developer.android.com/games/agdk/game-activity/migrate-native-activity
- Android NDK, Concepts: https://developer.android.com/ndk/guides/concepts
- Android NDK Samples, native-activity README: https://github.com/android/ndk-samples/blob/main/native-activity/README.md
- Android Developers, R.style (Theme_Material_NoActionBar): https://developer.android.com/reference/android/R.style

Activity decision rollback commit: https://github.com/einekuhmachtmuh/silk/commit/6092ce80375ca38f72a8c3ce510998fd184c68fa
