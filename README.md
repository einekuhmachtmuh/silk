# SILK — Android Native Port

**目前分支：** native-armv8-dev  
**平台目標：** Android 12 / API 31 / arm64-v8a / AArch64  
**Native 語言：** C11  
**目前 Activity：** Android framework NativeActivity + NDK android_native_app_glue  
**Graphics API：** Vulkan 1.1 minimum

> **目前狀態：CPU scene／picker 已有先前 Debug build 與實機 startup evidence；本輪新增的 CPU pick-based touch owner routing 尚未 NDK rebuild 或實機驗證。**  
> Vulkan smoke 仍只建立 instance、Android surface、device/queue、swapchain，並 clear/present 一個畫面；CPU scene 尚未上傳 GPU 或繪製，因此正常黑畫面仍是預期結果。正式 Vulkan pipeline、materials、touch-to-garment ownership、asset loader 與視覺／效能驗收仍未完成。

本 README 只描述 native-armv8-dev 分支目前採用的 Android 建置方式。原有 Windows／Direct3D 11 開發流程不是這個分支的建置流程。

---

## 1. 專案目標與目前範圍

本分支以既有 SILK native C 專案及 silk.html 的場景、幾何、互動與視覺行為作為參考，目標是建立 Android 12 AArch64 原生應用，而不是包裝 Windows executable、WebView 或 Java-side simulation。

目前固定的方向：

- C11、Android NDK、Bionic、arm64-v8a。
- 初始 minSdkVersion=31、targetSdkVersion=31，使用 Android SDK Platform 31。
- NativeActivity 與 NDK android_native_app_glue；目前不引入自訂 Java/Kotlin Activity、DEX、GameActivity AAR 或 Jetpack UI。
- 以 NDK ndk-build、Android.mk、Application.mk 建置 native library。
- 由 scripts 呼叫 SDK Build-Tools 的 AAPT2、zipalign、apksigner，手動封裝 APK。
- 主要 native library 名稱為 libsilk_android.so。
- Vulkan 1.1 是預定 renderer 的最低 API baseline；Android 版本與 ABI 本身不能代替未來的 Vulkan runtime capability query。
- 第一階段預定保留 CPU authoritative simulation；GPU compute、NEON/SIMD 與其他最佳化都必須由量測及回歸測試支持。

這是目前的工程選擇，不表示 NativeActivity 在所有應用程式中都優於 GameActivity，也不表示 Vulkan 1.1 在每台 Android 12 裝置上都可用。Activity 的選擇理由及重新評估條件見 [Activity 架構評估](docs/android/ACTIVITY_DECISION.md)。

## 2. 目前實際完成的功能

目前 Android native target 由 android/jni/Android.mk 明確列出：

- `src/platform/android/android_entry.c`：NativeActivity glue、CoreApp 初始化及 Android input-state owner；本輪 input-state wiring 尚待 NDK rebuild。
- `src/platform/android/android_input.c/.h`：finger AInputEvent adapter；目前 ACTION_DOWN 使用 CPU nearest-hit picker 一次，保存 captured hit 並分類 gesture owner；本輪版本尚未編譯／上機驗證。
- `src/platform/android/android_jobs.c`：NativeActivity owner 管理 POSIX worker pool；先前 Debug build 已記錄。
- `src/core_app.c`、`src/profile.c`、`src/geometry.c`、`src/scene.c`、`src/skirt.c`、`src/renderer_pick.c`：CPU scene／picker；先前 Debug compile/package 及實機 scene initialization/validation 已有 logs evidence。
- `src/math.c`、`src/camera.c`：portable math/camera；先前 Debug build 已記錄。
- `src/touch_gesture.c/.h`：single/two-pointer camera gesture；本輪新增 surface-owned-until-UP state，尚待重新 build。
- `src/renderer/vulkan/android_vulkan_smoke.c`：仍為 one-shot clear/present smoke。
- Debug only：`src/platform/android/android_debug_log.c`、`android_debug_scope.c`；本輪 picker scope 與 ACTION_DOWN owner event 尚待新 APK 實機確認。

Native entry 使用 NDK android_native_app_glue 與 ALooper_pollOnce。Vulkan smoke 在有效 NativeActivity window 出現時，建立 Vulkan 1.1 instance、Android surface、支援 VK_KHR_swapchain 的 physical device、graphics/present queue、swapchain、image views、render pass、framebuffers 與同步物件；提交一次 clear command 並 present。Resize/configuration change 會完整重建 smoke renderer；acquire/present 遇到 OUT_OF_DATE／SUBOPTIMAL／SURFACE_LOST 時最多進行一次完整重建。這是單次 clear/present 平台驗證，不是持續 render loop 或 SILK 畫面。

CPU pick-based input ownership 已接線：BACKGROUND 才能取得 CAMERA owner；STOCKING 與 outer SKIRT 擷取初始 hit 並預留各自 owner；waistband、hem-facing、skin、briefs 等表面阻擋 camera；invalid pick fail-closed。MOVE 不重新 hit-test，non-camera owner 持有至 UP/CANCEL。這只是 owner reservation，尚未執行 stocking ordinary/rise patch、skirt drag target、fixed-step solver 或 release/settle，因此不能稱為 garment dragging 已恢復。

Debug logger 會在權限允許時 truncate 舊檔，持續寫入 lifecycle events，並以 SESSION_BEGIN／SESSION_END 標記 native session；不覆蓋 Android debuggerd 的 fatal-signal handlers。

目前**尚未**實作：

- Vulkan scene rendering、GPU geometry upload、material/shader pipeline 與可見 body／garment rendering；先前 CPU scene initialize/validate 已有實機 evidence，但尚未上傳或繪製 SILK scene。
- Hosiery ordinary/rise patch 建立、skirt drag pins/target、fixed-step app frame、solver contact 與 release/settle。
- Android AAssetManager runtime loader、texture decoder 或資產生命週期管理。
- GLSL 編譯、SPIR-V validation/reflection 或 shader ABI 驗證。
- 持續 frame loop、frame pacing、Game/Render thread split、GPU resource owner、GPU timestamp profiler 或完整 device-loss recovery。
- Android/Bionic native test targets；現有 core/jobs/touch tests 仍是 POSIX host fixtures，且本輪尚未執行。
- 本輪 owner-routing source 的 NDK Debug／Release rebuild、APK install 與實機 touch acceptance。
- Android 實機視覺、效能、功耗與 thermal 驗收。

現有 `tests/compile.log` 證明先前 core source graph 的 arm64-v8a Debug compile/package；它不包含本輪 Android input owner routing 與 surface-owned gesture state。現有 `tests/debug.log` 證明先前實機 CPU scene initialization 與 Vulkan clear/present/resize smoke，但沒有本輪 INPUT_DOWN owner events。兩份 logs 均未由本輪修改。

## 3. Android package 與 build 設定

目前集中管理 package metadata 的檔案為 android/package.properties：

| Key | 目前值 | 用途 |
|---|---|---|
| applicationId | com.github.einekuhmachtmuh.silk | Android package identity；目前仍是暫定值 |
| abi | arm64-v8a | 唯一允許的輸出 ABI |
| minSdkVersion | 31 | 最低 Android API level |
| targetSdkVersion | 31 | APK target API level |
| versionCode | 1 | 預設 APK version code |
| versionName | 0.1.0-dev | 預設 APK version name |

其他必要設定仍使用 Android 原生檔案：

- android/AndroidManifest.xml：宣告 framework android.app.NativeActivity、launcher intent、native library name、framework theme，以及 android:hasCode="false"。
- android/jni/Application.mk：APP_ABI := arm64-v8a、APP_PLATFORM := android-31、APP_STL := none 與 C11 compiler flags。
- android/jni/Android.mk：定義 silk_android shared-library module、entry source、Debug/Release flags 與 NDK native app glue。
- android/res/values/strings.xml：目前只提供 app label Silk。

scripts/check_android_env.sh --build 會核對 package properties、Manifest、Application.mk、native entry 及預留目錄的必要條件。若要調整 package identity 或 API level，必須同步修改相關設定並通過 checker；不可只改其中一份檔案。

目前只支援 arm64-v8a。不得自行把 ABI 改成 armeabi-v7a、x86 或其他 ABI，也不得使用 -mcpu=native 或假設 optional Arm ISA 可用。

正式發行前仍須確認暫定 applicationId 的歸屬與唯一性。

## 4. 建置主機與必要工具

建置 scripts 支援以下 host：

| Host | 要求 |
|---|---|
| Linux | x86_64 |
| Windows | MSYS2 **UCRT64** Bash；需有 MSYSTEM=UCRT64、cygpath 與 powershell.exe |

不要求 Android Studio IDE，但必須安裝相符的 Android command-line toolchain。

### 4.1 Android NDK

必須提供完整的 NDK root directory，且其下有：

- source.properties
- Linux：ndk-build
- Windows：ndk-build.cmd
- 對應 host 的 LLVM toolchain：clang、clang++、llvm-ar、llvm-strip、llvm-readelf

NDK revision 必須透過 SILK_NDK_REVISION 明確指定，且與 NDK_ROOT/source.properties 的 Pkg.Revision 完全一致。專案不會自動選取或假定使用最新版。

### 4.2 Android SDK

必須安裝：

- SDK Platform 31：platforms/android-31/android.jar。
- 一個明確指定的 SDK Build-Tools 版本，且該目錄包含 AAPT2、zipalign、apksigner。
- Host 的 zip 與 unzip。

透過 SILK_BUILD_TOOLS_VERSION 指定已安裝的 Build-Tools 目錄名稱。scripts 不會自動選擇最新版；該版本也必須支援目前使用的 zipalign -P 16 參數。

### 4.3 JDK 與 Host utilities

需要：

- java
- keytool
- find、grep、sed、sort、head
- zip、unzip

若 java 和 keytool 已在 PATH，可不設定 JAVA_HOME；否則將 JAVA_HOME 指向完整 JDK root。Windows 的 apksigner batch wrapper 仍需要可用的 Java runtime。

目前不需要另外安裝 MinGW GCC、CMake、Ninja、Gradle 或 Android Gradle Plugin。native C compiler 由 Android NDK 提供；目前 NativeActivity package 沒有 Java source，所以不需要 javac 或 D8。

目前 build scripts 不會編譯 GLSL，也不會執行 SPIR-V validation。即使 repository 已預留 shader 目錄，也不代表這些工具鏈階段已存在。

---

## 5. 取得原始碼

請明確 clone Android 分支，不要使用原本 Windows D3D11 分支：

~~~bash
git clone --single-branch --branch native-armv8-dev https://github.com/einekuhmachtmuh/silk.git
cd silk
~~~

以下指令均假定在 repository root 執行。

## 6. 設定環境變數

### 6.1 Linux x86_64 範例

依實際安裝路徑設定：

~~~bash
export NDK_ROOT="/path/to/android-ndk"
export ANDROID_SDK_ROOT="/path/to/android-sdk"

# Optional: set this when java/keytool are not already on PATH.
export JAVA_HOME="/path/to/jdk"

# Read these values from the installed toolchain; do not guess them.
grep '^Pkg.Revision' "$NDK_ROOT/source.properties"
ls "$ANDROID_SDK_ROOT/build-tools"

# Copy the exact values reported by the installed directories/files.
export SILK_NDK_REVISION="<exact Pkg.Revision>"
export SILK_BUILD_TOOLS_VERSION="<exact Build-Tools directory name>"
~~~

NDK_ROOT 必須直接指向 NDK root，而不是 Android SDK root 或 NDK parent directory。若使用 ANDROID_HOME 而不是 ANDROID_SDK_ROOT，checker 也會接受；建議本分支統一使用 ANDROID_SDK_ROOT。

### 6.2 Windows / MSYS2 UCRT64 範例

請從 MSYS2 的 **UCRT64** terminal 執行 Bash，不要使用 MSYS、MINGW64 或一般 CMD 直接執行 scripts。

~~~bash
export NDK_ROOT="/c/Users/<user>/AppData/Local/Android/Sdk/ndk/<ndk-directory>"
export ANDROID_SDK_ROOT="/c/Users/<user>/AppData/Local/Android/Sdk"

# Optional when Java is not already on PATH.
export JAVA_HOME="/c/Program Files/<jdk-directory>"

grep '^Pkg.Revision' "$NDK_ROOT/source.properties"
ls "$ANDROID_SDK_ROOT/build-tools"

export SILK_NDK_REVISION="<exact Pkg.Revision>"
export SILK_BUILD_TOOLS_VERSION="<exact Build-Tools directory name>"
~~~

Repository path 與 Bash 內部路徑一律使用 Linux/POSIX 格式，以正斜線 `/` 分隔；即使在 Windows/MSYS2 也不可在 script 中混入 Windows backslash。MSYS2 範例使用 `/c/...`。外部 Windows path 先用 `cygpath -u` 正規化，只有呼叫 `.cmd`／`.bat` 或 PowerShell 的邊界才由 wrapper 使用 `cygpath -m` 轉換；NDK output path 也遵守相同規則。

若 UCRT64 環境缺少 git、zip 或 unzip，請使用 MSYS2 package manager 安裝相應工具；其餘必要的 shell utilities、cygpath 與 PowerShell 也必須能從目前環境找到。

### 6.3 環境檢查

先執行：

~~~bash
bash scripts/check_android_env.sh --environment-only
~~~

這個模式檢查 host 類型、NDK root／host tools、SDK Platform 31、指定 Build-Tools、Java、keytool 及 host utilities。若未設定 SILK_NDK_REVISION，此模式只會警告 NDK 尚未 pin，不會因此宣稱版本可重現。

**注意：**--environment-only 會在檢查 host/toolchain 後結束，不會驗證 package properties、Manifest、Application.mk 或 native project contract，也不會執行 compiler 或 APK packaging。正式 build 會自動執行嚴格的 --build 檢查，並要求明確設定 SILK_NDK_REVISION。

---

## 7. 建置命令

scripts/build.sh 只接受三種參數：

### Debug APK

~~~bash
bash scripts/build.sh debug
~~~

Debug build 會設定：

- NDK_DEBUG=1
- SILK_DEBUG=1
- SILK_BUILD_TESTS=0
- generated Manifest 的 android:debuggable="true"

若本機尚無 debug keystore，script 會用 keytool 建立測試用 PKCS12 keystore：

- Path：build/android/debug.keystore
- Alias：androiddebugkey
- 測試密碼：android

這組 keystore/password 只用於本機 Debug package，不可用於正式發行。

#### 實機偵錯紀錄（主要取得方式）

Debug APK 在首次取得「Allow access to manage all files」特殊存取權後，會於 logger 啟動時以 `O_TRUNC` 開啟 `/storage/emulated/0/debug.log`，完整覆蓋上一輪檔案，再寫入本次裝置／系統快照。執行期間持續記錄 lifecycle events，並在每次事件後 flush/fsync。離開 Silk 畫面（`APP_CMD_PAUSE`／`APP_CMD_STOP`）、Activity destroy、event-loop error 都會留下事件；正常／event-loop-error 結束會寫入 `SESSION_END`。若 process 在寫入 `SESSION_END` 前 crash 或被終止，已持久化的 log 仍保留，但不會有結束標記；應以 Android tombstone／logcat 查明原因。Logger 不自行覆蓋 Android debuggerd 的 fatal-signal handlers，以免破壞系統 crash reporting。若未授予權限或開檔失敗，錯誤會記錄在 logcat。

每次實機測試後，請從裝置手動將 `/storage/emulated/0/debug.log` 複製到 repository，**取代 `tests/debug.log`**，並保留原始內容。每個新的 NativeActivity native session 都會在權限確認後完整 truncate（既有 logger descriptor 使用 `ftruncate`，首次啟動使用 `O_TRUNC`）；同一個 Activity 的 pause/resume 不會清空 log。若新 session 無法確認權限或 truncate，logger 會停止寫入舊 session，並將原因記錄在 logcat。`SIGKILL`、LMK/process reclamation、force-stop、斷電、寫檔權限／儲存失敗，或 logger 啟動前發生的 crash，仍可能無法留下本次紀錄；不能保證捕捉所有異常終止。`tests/compile.log` 仍專門保存 build 輸出，兩者不可互相替代。

### Release APK

~~~bash
bash scripts/build.sh release
~~~

Release build 會設定：

- NDK_DEBUG=0
- SILK_DEBUG=0
- SILK_BUILD_TESTS=0
- 由 Android.mk 加入 -DNDEBUG
- generated Manifest 的 android:debuggable="false"

Release 必須提供既有 signing key 與下列環境變數：

| Environment variable | 意義 |
|---|---|
| SILK_RELEASE_KEYSTORE | Release keystore 路徑 |
| SILK_RELEASE_KEY_ALIAS | Keystore 中的 key alias |
| SILK_RELEASE_STORE_PASSWORD | Keystore password |
| SILK_RELEASE_KEY_PASSWORD | Private key password |

範例（請在目前 shell session 中安全地設定密碼，不要把密碼寫進 repository 或提交到 shell script）：

~~~bash
export SILK_RELEASE_KEYSTORE="/secure/path/release-key.jks"
export SILK_RELEASE_KEY_ALIAS="your-key-alias"

read -r -s -p "Keystore password: " SILK_RELEASE_STORE_PASSWORD
printf '\n'
export SILK_RELEASE_STORE_PASSWORD

read -r -s -p "Private key password: " SILK_RELEASE_KEY_PASSWORD
printf '\n'
export SILK_RELEASE_KEY_PASSWORD

bash scripts/build.sh release

unset SILK_RELEASE_STORE_PASSWORD SILK_RELEASE_KEY_PASSWORD
~~~

缺少任一必要 signing variable 或 keystore 檔案不存在時，Release build 會停止，不會把 unsigned APK 當成 Release 產物。

### Clean

~~~bash
bash scripts/build.sh clean
~~~

Clean 會刪除 build/、dist/、android/obj/ 與 android/libs/。這個模式在檢查參數後直接清理，不要求 NDK、SDK 或 JDK 環境。位於 build/ 下的本機 Debug keystore 也會被刪除；下一次 Debug build 會重新產生。

---

## 8. 可調整的 build variables

| Variable | 預設／要求 | 說明 |
|---|---|---|
| NDK_ROOT | 必填 | 完整 Android NDK root |
| SILK_NDK_REVISION | Build 必填 | 與 NDK source.properties 的 Pkg.Revision 完全一致 |
| ANDROID_SDK_ROOT | 必填 | Android SDK root；可用 ANDROID_HOME 替代 |
| SILK_BUILD_TOOLS_VERSION | 必填 | SDK build-tools/<version> 的實際目錄名稱 |
| JAVA_HOME | 選填 | JDK root；若 java/keytool 已在 PATH 則可省略 |
| SILK_BUILD_JOBS | 預設 4 | 傳給 ndk-build 的平行工作數 |
| SILK_VERSION_CODE | 預設 1 | 覆寫 android/package.properties 的 versionCode；必須是正整數 |
| SILK_VERSION_NAME | 預設 0.1.0-dev | 覆寫 package versionName；不可為空字串 |

Package identity、ABI 與 SDK baseline 由 android/package.properties 管理，不使用環境變數覆寫。ABI 目前被限制為 arm64-v8a。

---

## 9. APK 如何產生

Debug 與 Release 都使用同一個手動 packaging pipeline；差異主要在 NDK flags、generated Manifest debuggable attribute 與 signing key。

1. 使用 NDK ndk-build，透過 android/jni/Android.mk 和 Application.mk 產生 libsilk_android.so。
2. 從來源 Manifest 產生 build variant Manifest；不直接改寫 tracked android/AndroidManifest.xml。
3. 使用 `aapt2 compile --dir android/res` 從 resource root 編譯資源，並將所有產生的 `.flat` 檔案作為一般 input-file arguments 傳給 AAPT2 link；再加入 Manifest 與 SDK Platform 31 的 `android.jar`，產生 unsigned base APK。
4. 把 libsilk_android.so 以未壓縮方式加入 lib/arm64-v8a/；把 android/assets/ 內的普通檔案遞迴加入 APK assets/，保留相對路徑並使用 ZIP compression。
5. 使用 zipalign -P 16 對齊未壓縮 native library；此步驟在 APK signing 前執行。
6. Debug 使用本機 debug keystore；Release 使用明確提供的 release keystore，由 apksigner 簽署。
7. 簽署後再執行 zipalign check、apksigner verify、APK entry path check，並以 NDK llvm-readelf 將 native library dynamic section 記錄到 build output。

目前 manifest 使用 framework NativeActivity，android:hasCode="false"，沒有 app 自有 Java/Kotlin code，因此此 pipeline 不產生 DEX。這是目前 no-Dex smoke package 的專用流程，不是通用 Java Android app 或 AAB builder。

### Runtime assets

Asset source directory：

~~~text
android/assets/
  shaders/
  textures/
  data/
~~~

Build script 將這些目錄內的普通檔案複製到 APK assets/，保留相對路徑；空目錄、.gitkeep 與 symlink 不會被封裝。

預定分工：

- shaders/vulkan/：Vulkan GLSL authoring source。
- android/assets/shaders/：未來放置編譯後的 SPIR-V runtime modules。
- android/assets/textures/：未來放置 Android renderer 所需的 texture payload。
- android/assets/data/：未來放置版本化 scene/material/configuration data。

目前這些 runtime asset 目錄只有 placeholder，沒有已驗證的 SPIR-V、texture 或 scene data。Build script 只負責封裝現有檔案，不會編譯 GLSL、執行 spirv-val、做 reflection、轉換圖片或產生缺少的 asset。Native asset access/loader 也尚未實作。

更完整的 asset path 契約見 [Android runtime assets](android/ASSETS.md)。

---

## 10. 建置產物

成功完成相應的實際工具鏈流程後，預期產物如下：

~~~text
dist/
  silk-debug.apk
  silk-release.apk

build/
  android/
    debug/
      debug.keystore
      ndk/
        obj/
        libs/
          arm64-v8a/
            libsilk_android.so
    release/
      ndk/
        obj/
        libs/
          arm64-v8a/
            libsilk_android.so
  package/
    debug/
      AndroidManifest.xml
      build-config.txt
      compiled-resources/
      base.apk
      staging/
      native-dynamic-section.txt
    release/
      ...
~~~

實際中間檔會依 AAPT2、ndk-build 與 scripts 的執行結果增加。這些輸出目錄均屬 generated artifacts，不應提交到 repository。

目前 .gitignore 已排除 build/、dist/、Android ndk-build output、APK/AAB 與常見 keystore 檔案。

---

## 11. 目錄結構

與 Android 建置直接相關的檔案：

~~~text
android/
  AndroidManifest.xml
  package.properties
  ASSETS.md
  jni/
    Android.mk
    Application.mk
  res/
    values/
      strings.xml
  assets/
    shaders/
    textures/
    data/

scripts/
  build.sh
  check_android_env.sh

src/
  platform/
    android/
      android_entry.c
  renderer/
    vulkan/       # isolated Android surface/swapchain smoke; not a complete renderer

shaders/
  vulkan/         # reserved GLSL source directory

tests/
  android/        # POSIX host jobs + touch gesture regression harness; Android device tests pending

docs/
  WORK_PROMPT.txt
  LAST_WORK_REPORT.md
  android/
    ACTIVITY_DECISION.md
    BUILD_ENVIRONMENT.md
    IMPLEMENT_PLAN.md
    IMPLEMENT_DETAIL.md
    WORK_STATUS.md
~~~

src/renderer/vulkan/ 仍只有獨立的 Android Vulkan surface/swapchain smoke source；shaders/vulkan/ 尚無 GLSL/SPIR-V pipeline。tests/android/ 現含 jobs 與 touch gesture 的 POSIX host regression harness；兩者不代表 Android NDK/Bionic test target 已建立。NativeActivity 的 finger input 與 camera state core 已接入 Android.mk，但新 source 尚待 NDK build；由於沒有 scene renderer／picker，沒有可見 camera gesture 或物件 drag 驗收。

---

## 12. 驗證界線

建置訊息必須區分環境檢查、mock script test、真實 compiler/package 與實機驗收：

| 驗證項目 | 能證明什麼 | 不能證明什麼 |
|---|---|---|
| check_android_env.sh --environment-only | Host、NDK、SDK、Build-Tools、Java/keytool prerequisites 存在 | Project manifest/package contract、native compilation 或 APK 可用 |
| check_android_env.sh --build | Build 必要的 package properties、Manifest、Application.mk、entry 與目錄契約一致 | Compiler 一定成功、APK 一定可安裝或執行 |
| bash -n | Bash scripts 語法可解析 | 外部工具可執行或其輸出正確 |
| Mock NDK/SDK tool harness | scripts 命令編排與部分 staging 行為 | 真正 Android ELF、AAPT2 output、APK signature 或 page alignment |
| 真實 NDK／AAPT2／zipalign／apksigner | 對應 host 上的 native build 與 APK package gates | 實機 NativeActivity lifecycle、Vulkan、視覺或效能 |
| Android 實機測試 | 指定 device／OS／GPU／driver 的實際行為 | 未測裝置或其他 GPU 的相同結果 |

目前 `tests/compile.log` 記錄 Windows host、NDK revision 30.0.16248370、SDK Platform 31、Build-Tools 37.0.0 與 JDK 17.0.12；包含 `android_entry.c`、`android_debug_log.c`、`android_vulkan_smoke.c` 的 `[arm64-v8a] Compile`、shared-library link/install，以及 AAPT2、ZIP alignment、apksigner v3、APK entry／ELF package checks 成功輸出。`tests/debug.log` 記錄 Xiaomi 22041219NY／Android 12／Mali-G57 MC2 的 Vulkan 1.1 surface/swapchain clear-present 與 resize recreation 成功；沒有 SESSION_END marker，不能推論 crash。兩份 logs 都早於本輪新增 android_jobs.c，不能證明該 backend 已經 NDK build。其他歷史 Windows D3D11 assertions、GPU timings、FPS 或 shader compile 結果仍不得複製成 Android PASS.

目前 SILK_BUILD_TESTS=1 仍由 Android.mk 明確拒絕，因為 portable Android test targets 尚未建立。可執行 bash scripts/test_android_jobs.sh 以 GCC／Clang 和可選 ASan／UBSan 重複測試 jobs backend；這是 host POSIX test，不等於 Android regression suite 或 Bionic runtime 已通過。

---

## 13. 常見問題

### 找不到 NDK 或 source.properties

確認 NDK_ROOT 指向包含 source.properties 的實際 NDK root，而不是 SDK root。接著確認 SILK_NDK_REVISION 與 Pkg.Revision 完全一致。

### 找不到 SDK Platform 31

確認 ANDROID_SDK_ROOT/platforms/android-31/android.jar 存在。只設定較新的 Android platform 不會自動滿足目前 scripts 的 API 31 prerequisite。

### 找不到 Build-Tools executable

確認 SILK_BUILD_TOOLS_VERSION 是實際安裝目錄名稱，並確認該目錄有目前 host 所需的 aapt2、zipalign、apksigner。不要把 NDK revision 填進 Build-Tools variable。

### Manifest 與 package properties 不一致

以 android/package.properties 作為 package metadata 的集中管理起點，並同步檢查：

- Manifest 的 package 與 minSdk。
- Application.mk 的 ABI 與 APP_PLATFORM。
- Package version code/name 是否有效。

目前 checker 只允許 arm64-v8a，且要求 minSdk 不低於 31。

### Release build 因 signing inputs 停止

確認四個 SILK_RELEASE_* variables 均已設定，keystore 路徑存在，alias/password 正確。不要將密碼寫入 tracked files；也不要使用預設 Debug keystore 作為 release key。

### APK 已產生，但沒有 SILK 畫面或互動

目前 native entry 的 source 已整合 CPU `SilkCoreApp`、scene geometry 與 CPU picker；但 Vulkan path 仍是 one-shot clear/present smoke，尚未上傳或繪製 CPU meshes，因此正常黑畫面仍是預期結果。新增 source 的 NDK rebuild、實機 scene startup cost 與 touch owner integration 尚待驗證。可先執行 `bash scripts/test_android_core.sh`（POSIX host only），但它不能取代 Android/Bionic build 或 device test。

---

## 14. 專案文件

- [工作提示與固定移植要求](docs/WORK_PROMPT.txt)
- [Android 工作狀態與證據](docs/android/WORK_STATUS.md)
- [Android 移植計畫](docs/android/IMPLEMENT_PLAN.md)
- [逐函式、資源 ownership 與同步規格](docs/android/IMPLEMENT_DETAIL.md)
- [建置環境與 packaging pipeline](docs/android/BUILD_ENVIRONMENT.md)
- [NativeActivity／GameActivity 架構評估](docs/android/ACTIVITY_DECISION.md)
- [Runtime asset layout](android/ASSETS.md)
- [最近一次工作報告](docs/LAST_WORK_REPORT.md)

## 15. 官方技術文件

以下官方文件用於核對 NDK build、Android package tools 與 NativeActivity API；實際專案設定仍以本分支 scripts 和 Android build files 為準。

- Android NDK — [The ndk-build script（ndk-build 建置腳本）](https://developer.android.com/ndk/guides/ndk-build)
- Android NDK — [Android.mk（Android.mk build module 設定檔）](https://developer.android.com/ndk/guides/android_mk)
- Android NDK — [Application.mk（ndk-build 專案層級設定檔）](https://developer.android.com/ndk/guides/application_mk)
- Android NDK — [Concepts（NDK 架構概念）](https://developer.android.com/ndk/guides/concepts)
- Android Developers — [NativeActivity API reference（NativeActivity API 參考）](https://developer.android.com/reference/android/app/NativeActivity)
- Android Developers — [AAPT2（Android 資源封裝工具）](https://developer.android.com/tools/aapt2)
- Android Developers — [zipalign（APK ZIP alignment 工具）](https://developer.android.com/tools/zipalign)
- Android Developers — [apksigner（APK 簽署與驗證工具）](https://developer.android.com/tools/apksigner)
- Cygwin Project — [cygpath（Unix 與 Windows 路徑格式轉換工具）](https://cygwin.com/cygwin/cygwin-ug-net/cygpath.html)
