# SILK — Android Native Port

**Branch:** native-armv8-dev  
**Target:** Android 12 / API 31 / arm64-v8a / AArch64  
**Language:** C11 / Android NDK / Bionic  
**Activity:** framework NativeActivity + NDK android_native_app_glue  
**Graphics:** Vulkan 1.1 minimum; GLSL source compiled to SPIR-V 1.3

本 README 說明此 Android 分支目前的功能範圍、建置環境、APK 產生方式及測試方法。它不是 Windows／Direct3D 11 分支的建置指南，也不是完整產品功能承諾。

## 目前狀態（2026-12-26）

此分支已有 CPU scene、camera/input adapter、Vulkan scene graphics pipeline、GPU geometry、per-frame resources，以及 HOSIERY 透明繪製路徑。使用者回報既有實機畫面功能正常；本輪沒有新增實機截圖。最新保存的 schema-9 Debug build 在 source revision `b61a64cacaa68fb785a5f5ac1acbd6819da0770a` 完成 NDK compile/link 與 APK audit；device log 中四次 AAsset smoke 均解碼成功，但在 pixel comparison 階段停止。已確認診斷 PNG 第三個像素是黑色，而 C expected arrays 當時誤設為藍色；目前 source arrays 已修正並由 schema-10 checker 交叉驗證，尚待重新 build/device test。

| 項目 | 目前狀態 |
|---|---|
| Android platform | NativeActivity、NDK C11、arm64-v8a、API 31 |
| CPU scene | body pose、geometry、stocking、skirt、camera、CPU picker 與 CoreApp |
| Touch/input | ACTION_DOWN nearest-surface pick、captured owner、stocking/skirt drag routing、camera single/two-pointer gestures；保存的 device log 有 drag 與 camera takeover 事件 |
| Vulkan scene renderer | Vulkan 1.1 surface/swapchain、depth attachment、GLSL/SPIR-V shader modules、graphics pipeline、per-frame UBO/descriptors、frame slots、GPU geometry 與 indexed draw source |
| HOSIERY rendering | opaque scene draws 及排序的 back/front transparent passes；仍有未校準的 rendering controls |
| AImageDecoder | bounded AAsset decoder；ANDROID_BITMAP_FORMAT_RGBA_8888 請求對應 framework-native N32 byte layout，可能是 RGBA 或 BGRA，helper 不會轉成 canonical RGBA |
| Vulkan texture upload | 同步 upload owner 已支援 RGBA/BGRA UNORM/SRGB；caller 必須傳入與 source byte order 和 color-space semantics 相符的 VkFormat；本輪 source 尚未 build/device test |
| Diagnostic asset | 2×2 red/green/black/white RGB fixture；Debug-only AAsset→decode→upload smoke，Release staging 排除；不是 hosiery/material texture |
| Texture/material integration | 尚未完成：無產品褲襪 texture、正式 runtime asset manifest、sampler、material descriptor/binding、sampling/draw 或完整色彩管理 |
| Visual/physical acceptance | 尚未完成：skin/yarn shadows、實測 coverage/transmission、matched captures 與物理校準 |

**已保存的 build/device evidence：**tests/compile.log（79 行，blob `07a52dcc817dcc482598435a8da65759ea1b616a`）記錄 source revision `b61a64cacaa68fb785a5f5ac1acbd6819da0770a`、checker schema 9、NDK native compile/link、Debug APK 封裝、v3 signing、alignment 與 APK/ELF audit 成功。tests/debug.log（229 行，blob `ef12a044d245d6a9d0e1f2fc6bf4cb0b625c94fb`）記錄同一 revision、in-memory TEXTURE_UPLOAD_SMOKE success，以及四筆 TEXTURE_ASSET_UPLOAD_SMOKE 在 `decoded-pixel-values` 失敗；四次 decode/decoder 均成功、`upload_attempted=0`，`pixel0=ff0000ff`。PNG 解壓後四個像素為 red/green/black/white，而當時 C expected arrays 將第三像素錯寫成 blue。這不是 Vulkan upload failure；upload 根本未呼叫。現有 arrays 已修正，checker schema10 新增 PNG/C fixture 交叉檢查，但這些新修改尚未 build/device 驗證。device log 無 `SESSION_END`，不推斷完整正常退出。

Build/device logs 的 embedded revision 相同且 working tree 為 dirty；修正前、source correction 的直接前置 log-only commit 為 9457d95f2b36c554ab72e39b8dc6c0bb23f8e834。device log 沒有 SESSION_END，不推斷 crash 或完整正常退出。每次新的 build/device test 都應依真實輸出更新相應 logs；不要手動補寫結果。
---

## 1. Android package 與平台設定

目前集中管理的設定位於 android/package.properties：

| Key | Value |
|---|---|
| applicationId | com.github.einekuhmachtmuh.silk |
| abi | arm64-v8a |
| minSdkVersion | 31 |
| targetSdkVersion | 31 |
| versionCode | 1 |
| versionName | 0.1.0-dev |

NDK project settings 位於 android/jni/Application.mk：APP_ABI := arm64-v8a、APP_PLATFORM := android-31、APP_STL := none。Native library module 位於 android/jni/Android.mk，輸出名稱為 libsilk_android.so。

目前採用 NativeActivity／no app-owned Java or Kotlin code／no DEX 的原生 package。這是此分支依現有 scope 選擇的架構，不代表 NativeActivity 對所有 Android app 都比 GameActivity 合適；重新評估條件見 [Activity 架構評估](docs/android/ACTIVITY_DECISION.md)。

Vulkan 1.1 是本專案的最低 renderer baseline，不是 Android 12 裝置能力保證。Renderer 會依實際 Vulkan loader/device/surface capability 選擇資源及輸出格式；不能只根據 Android 版本或 ABI 假定 GPU 支援。

---

## 2. 建置主機與必要工具

### 支援的 host

| Host | 要求 |
|---|---|
| Linux | x86_64 |
| Windows | MSYS2 **CLANG64** Bash（MSYSTEM=CLANG64），並具備 /clang64/bin/clang.exe 與 clang++.exe |

Windows build 不使用 UCRT64。MSYS2 CLANG64 環境需要 cygpath、powershell.exe 及可用的 Bash host utilities。

### Android toolchain

必須安裝並明確指定：

- Android NDK：完整 NDK root，包含 source.properties、ndk-build（Windows 為 ndk-build.cmd）及 host LLVM tools（clang、clang++、llvm-ar、llvm-strip、llvm-readelf）。
- Android SDK Platform 31：platforms/android-31/android.jar。
- SDK Build-Tools：指定版本目錄內需有 aapt2、zipalign、apksigner。
- NDK shader tools：對應 host 的 shader-tools/<host>/glslc 與 spirv-val。
- Python 3：供 SPIR-V ABI reflection checker 使用。
- Java runtime 與 keytool：供 APK signing 使用。
- Host utilities：git、find、grep、sed、sort、head、zip、unzip。

不需要 Android Studio IDE、CMake、Ninja、Gradle 或 Android Gradle Plugin。Native build 使用 NDK ndk-build；APK resource/package/signing 由 SDK command-line tools 與 repository scripts 完成。

NDK revision 與 SDK Build-Tools version 必須由實際安裝內容讀取，不要猜測或自動選用「最新版」：

- SILK_NDK_REVISION 必須與 $NDK_ROOT/source.properties 的 Pkg.Revision 完全一致。
- SILK_BUILD_TOOLS_VERSION 必須是 $ANDROID_SDK_ROOT/build-tools/ 下實際存在的目錄名稱。

---

## 3. 取得原始碼

請明確 clone Android 分支：

~~~bash
git clone --single-branch --branch native-armv8-dev https://github.com/einekuhmachtmuh/silk.git
cd silk
~~~

以下指令均假定在 repository root 執行。

---

## 4. 設定環境變數

### Linux x86_64

依實際安裝路徑設定：

~~~bash
export NDK_ROOT="/path/to/android-ndk"
export ANDROID_SDK_ROOT="/path/to/android-sdk"

# Optional：只有 java/keytool 不在 PATH 時才需要。
export JAVA_HOME="/path/to/jdk"

# 從實際安裝檔案讀取版本，不要猜測。
grep '^Pkg.Revision' "$NDK_ROOT/source.properties"
ls "$ANDROID_SDK_ROOT/build-tools"

export SILK_NDK_REVISION="<exact Pkg.Revision>"
export SILK_BUILD_TOOLS_VERSION="<exact Build-Tools directory name>"
~~~

### Windows / MSYS2 CLANG64

請從 MSYS2 **CLANG64** terminal 執行 Bash：

~~~bash
export NDK_ROOT="/c/Users/<user>/AppData/Local/Android/Sdk/ndk/<ndk-directory>"
export ANDROID_SDK_ROOT="/c/Users/<user>/AppData/Local/Android/Sdk"

# Optional：只有 java/keytool 不在 PATH 時才需要。
export JAVA_HOME="/c/Program Files/<jdk-directory>"

grep '^Pkg.Revision' "$NDK_ROOT/source.properties"
ls "$ANDROID_SDK_ROOT/build-tools"

export SILK_NDK_REVISION="<exact Pkg.Revision>"
export SILK_BUILD_TOOLS_VERSION="<exact Build-Tools directory name>"
~~~

Repository path 與 Bash 內部路徑一律採 POSIX 正斜線。MSYS2 使用 /c/... 形式；不要在 scripts 或 command arguments 中手動混用 Windows backslash。Windows path 轉換只在呼叫 .cmd／.bat 或 PowerShell 的 wrapper 邊界處理。

### 環境檢查

先檢查 host/toolchain：

~~~bash
bash scripts/check_android_env.sh --environment-only
~~~

此模式只檢查 host、NDK、SDK Platform、Build-Tools、Java/keytool 及 shader tools 等 prerequisite。它**不會**檢查完整 Android project contract，也不會編譯或產生 APK。

可單獨執行完整 project preflight：

~~~bash
bash scripts/check_android_env.sh --build
~~~

正式 build 會自動執行同一個嚴格的 --build preflight。此分支目前 checker schema 為 10；schema assertion 是 source contract check，不可取代實際 compiler 或 device test。

---

## 5. 建置 APK

### Debug APK

~~~bash
bash scripts/build.sh debug
~~~

Debug build 會設定 NDK_DEBUG=1、SILK_DEBUG=1、SILK_BUILD_TESTS=0，並產生 android:debuggable="true" 的 package manifest。若本機沒有 Debug keystore，script 會在 build/android/debug.keystore 建立本機測試用 key；它不是 Release signing key。

Debug manifest 另會加入 MANAGE_EXTERNAL_STORAGE permission，以供 app-owned debug log 寫入指定位置。首次使用時須在 Android 系統設定中授予相應的「Manage all files」特殊存取權；Release manifest 不要求此 Debug-only permission。

### Release APK

~~~bash
bash scripts/build.sh release
~~~

Release build 會設定 NDK_DEBUG=0、SILK_DEBUG=0、SILK_BUILD_TESTS=0、-DNDEBUG，並產生 android:debuggable="false" 的 package manifest。必須提供既有 Release keystore：

| Environment variable | 意義 |
|---|---|
| SILK_RELEASE_KEYSTORE | Release keystore 路徑 |
| SILK_RELEASE_KEY_ALIAS | Key alias |
| SILK_RELEASE_STORE_PASSWORD | Keystore password |
| SILK_RELEASE_KEY_PASSWORD | Private key password |

密碼只應在目前 shell session 安全輸入，不要寫入 README、tracked file、script 或提交紀錄。缺少 signing input 或 keystore 不存在時，Release build 會停止。

### Clean

~~~bash
bash scripts/build.sh clean
~~~

Clean 會移除 build/、dist/、android/obj/ 與 android/libs/；不需要 NDK／SDK／JDK。位於 build/ 的本機 Debug keystore 也會一併刪除。

### Build variables

| Variable | 要求／預設 | 用途 |
|---|---|---|
| NDK_ROOT | 必填 | Android NDK root |
| SILK_NDK_REVISION | Build 必填 | 精確 pin NDK revision |
| ANDROID_SDK_ROOT | 必填；ANDROID_HOME 可作 fallback | Android SDK root |
| SILK_BUILD_TOOLS_VERSION | 必填 | SDK Build-Tools directory |
| JAVA_HOME | 選填 | JDK root；若 java／keytool 已在 PATH 可省略 |
| SILK_BUILD_JOBS | 預設 1 | NDK parallel jobs；需為正整數 |
| SILK_NDK_VERBOSE | 預設 0 | 設為 1 顯示 NDK compiler command lines |
| SILK_VERSION_CODE | 預設 1 | 覆寫 package versionCode |
| SILK_VERSION_NAME | 預設 0.1.0-dev | 覆寫 package versionName |

ABI、applicationId 與 SDK baseline 由 android/package.properties 管理，不透過環境變數任意覆寫。C translation units 的 -O3 由 Application.mk 的 APP_CONLYFLAGS 管理。

---

## 6. Build pipeline 與 APK contents

scripts/build.sh 的主要流程如下：

1. 取得 Git source revision／working-tree state，執行 check_android_env.sh --build。
2. 呼叫 scripts/build_vulkan_shaders.sh：使用 NDK 提供的 glslc 編譯 shaders/vulkan/ 內的 GLSL，target 為 Vulkan 1.1、輸出 SPIR-V 1.3；再執行 spirv-val 與 scripts/check_vulkan_shader_abi.py reflection/ABI checks。
3. 呼叫 NDK ndk-build，依 Android.mk／Application.mk 編譯並連結 libsilk_android.so。NDK 原始 stdout/stderr 保存於該 build variant 的 build/android/<mode>/ndk/ndk-build.log。
4. 從 tracked Manifest 產生 Debug／Release variant Manifest；不直接改寫 android/AndroidManifest.xml。AAPT2 編譯 android/res/ 並 link Manifest、resources 與 API 31 android.jar。
5. 將 libsilk_android.so 以 uncompressed native library 方式加入 APK；把 android/assets/ 內一般檔案遞迴加入 assets/。另外把本次編譯的 scene.vert.spv、scene.frag.spv staged 至 assets/shaders/。
6. 執行 zipalign -P 16，再由 apksigner 簽署。
7. 簽署後再次檢查 ZIP alignment、signature、APK entries，並以 NDK llvm-readelf 擷取 native library dynamic section。

APK 不包含 app-owned Java/Kotlin code 或 DEX。這是目前 NativeActivity/no-Dex package pipeline，不是通用 Java Android application 或 AAB builder。

### Runtime assets

Source assets 位於：

~~~text
android/assets/
  shaders/
  textures/
  data/
~~~

- shaders/vulkan/：GLSL authoring source；由 build script 編譯。
- APK assets/shaders/：build script 從 build/android/<mode>/shaders/ 產生並封裝的 SPIR-V runtime modules；不需將 generated binaries 提交至 android/assets/。
- android/assets/textures/：預留給 texture payload；目前沒有已整合的 texture payload。
- android/assets/data/：預留給版本化 scene/material/configuration data。

Asset staging 只複製 android/assets/ 下的 regular files；.gitkeep、空目錄與 symlink 不會封裝。Build script 不會自行產生缺少的 texture/material data，也不會自動將 ref/ 論文或照片匯入 APK。

更完整的 ownership/path 契約見 [Android runtime assets](android/ASSETS.md)。

---

## 7. 安裝、操作與 Debug log

Build 完成後的 APK 路徑：

- Debug：dist/silk-debug.apk
- Release：dist/silk-release.apk

若已安裝 Android platform-tools／ADB，可使用：

~~~bash
adb install -r dist/silk-debug.apk
~~~

也可將 APK 傳送至裝置後手動安裝。裝置若不符合 Vulkan 1.1 或所需 surface/format capability，renderer 會依 runtime capability checks 回報失敗；Android 版本本身不能保證 GPU 支援。

### Debug log 收集

Debug logger 在特殊存取權授予且 logger 啟動成功後，會將 app-owned log 寫至：

~~~text
/storage/emulated/0/debug.log
~~~

每個新的 NativeActivity native session 會在確認權限後 truncate 舊 log（首次使用 O_TRUNC，same-process 新 session 使用 ftruncate），再寫入裝置資訊與 SESSION_BEGIN。Pause/stop、window teardown、Activity destroy 與 event-loop error 會記錄對應事件；正常結束或 event-loop error 的結束路徑會寫入 SESSION_END。同一 Activity 的 pause/resume 不會重新清空 log。

每次實機測試後，請手動將裝置上的 debug.log 複製並取代 repository 的 tests/debug.log，保留原始內容。不要人工補寫事件或結束標記。若缺少 SESSION_END，只代表沒有留下正常結束紀錄；須搭配 logcat／tombstone 判讀，不能單憑此點判定 crash、force-stop 或 LMK。Logger 不安裝會覆蓋 Android debuggerd 的 fatal-signal handler。

tests/compile.log 專門保存實際 build output；tests/debug.log 專門保存裝置 runtime log，兩者不可互相替代。

---

## 8. Host regression tests

以下測試由 host compiler 編譯 POSIX fixtures，不是 Android NDK/Bionic test target，也不能取代 APK/device testing：

~~~bash
bash scripts/test_android_core.sh
bash scripts/test_android_jobs.sh
bash scripts/test_android_touch.sh
~~~

可選擇在支援的 Clang host 環境啟用 ASan／UBSan：

~~~bash
SILK_TEST_SANITIZERS=1 bash scripts/test_android_core.sh
SILK_TEST_SANITIZERS=1 bash scripts/test_android_jobs.sh
SILK_TEST_SANITIZERS=1 bash scripts/test_android_touch.sh
~~~

Sanitizer 測試需要可用的 Clang compiler/runtime；需要時可用 SILK_SANITIZER_CC 指定 Clang。Host tests 通過只代表該 host fixture 的結果，不代表 Android NDK build、Bionic runtime 或實機已通過。

---

## 9. 驗證結果應如何解讀

| 驗證 | 能證明 | 不能證明 |
|---|---|---|
| check_android_env.sh --environment-only | Host／NDK／SDK／Build-Tools prerequisites 存在 | Project contract、compile 或 APK 可用 |
| check_android_env.sh --build | Package、Manifest、source/build-graph 等靜態契約符合 checker | Compiler 一定成功、runtime 正常 |
| bash -n | Bash syntax 可解析 | 外部工具執行或工具輸出正確 |
| GLSL／SPIR-V build + reflection | 該次 shader 編譯、validator 與 ABI reflection 結果 | Android native library／APK／GPU runtime 已通過 |
| NDK compile/link + APK audit | 該 source snapshot 的 native build、package、alignment、signature 與檢查項目 | 實機 lifecycle、畫面、touch、效能或其他 GPU/driver |
| Android device test | 指定裝置／OS／GPU／driver 的實際記錄 | 未測裝置的相同結果 |
| POSIX host regression | 對應 host fixture 的測試結果 | Android/Bionic 執行結果 |

目前保存的 `tests/compile.log`（79 行）與 `tests/debug.log`（229 行）標記 source revision `b61a64cacaa68fb785a5f5ac1acbd6819da0770a`；build log 記錄 checker schema 9 的 Debug NDK compile/link、APK signing/alignment/audit；device log 記錄四筆 AAsset smoke 在完整像素比對失敗，沒有呼叫 Vulkan upload。它們早於目前修正 expected arrays 與 schema-10 PNG/C fixture cross-check。不要把舊 logs 當成最新 source 的完整驗收。每次修改後只記錄實際執行的命令與結果。

---

## 10. 常見問題

### Preflight 顯示 NDK revision 不一致

確認 NDK_ROOT 指向含 source.properties 的 NDK root，並將 SILK_NDK_REVISION 設為該檔案實際的 Pkg.Revision。不要用資料夾名稱猜測 revision。

### 找不到 shader tools

確認 pinned NDK 具有對應 host 的 shader-tools/<host>/glslc 與 spirv-val。目前 shader build 是正式 build pipeline 的一部分，不再只是預留目錄。

### Windows host preflight 失敗

確認 terminal 是 MSYS2 CLANG64（MSYSTEM=CLANG64），且 /clang64/bin/clang.exe、clang++.exe、cygpath、powershell.exe 可用。UCRT64 不受此分支 build checker 支援。

### Release build 因 signing inputs 停止

確認四個 SILK_RELEASE_* variables 均已設定，keystore 路徑存在，alias/password 正確。不要使用本機 Debug key 作為 Release signing key。

### APK 已安裝，但某項材質或貼圖未出現

目前仍缺少已整合的 texture payload、manifest loader call site、decode-to-upload path、sampler、descriptor 與 material binding。新增 CPU decoder 或 Vulkan upload source 不代表材質已接通。請先核對 [Android runtime assets](android/ASSETS.md) 與 [Android 工作狀態](docs/android/WORK_STATUS.md)。

### 如何確認實機 gesture／lifecycle 問題

先收集最新 /storage/emulated/0/debug.log，手動取代 tests/debug.log，必要時另取 logcat／tombstone。不要只依缺少 SESSION_END 推斷 crash，也不要將舊 log 當成本次執行。

---

## 11. 專案文件與官方參考

### 專案文件

- [工作提示與固定移植要求](docs/WORK_PROMPT.txt)
- [Android 工作狀態與測試證據](docs/android/WORK_STATUS.md)
- [Android 移植計畫](docs/android/IMPLEMENT_PLAN.md)
- [逐函式、資源 ownership 與 synchronization 規格](docs/android/IMPLEMENT_DETAIL.md)
- [建置環境與 packaging pipeline](docs/android/BUILD_ENVIRONMENT.md)
- [NativeActivity／GameActivity 架構評估](docs/android/ACTIVITY_DECISION.md)
- [Runtime asset layout](android/ASSETS.md)
- [Vulkan／GLSL optimization guide](docs/VULKAN_GL_OPT_GUIDE)
- [最近一次工作報告](docs/LAST_WORK_REPORT.md)

### 官方技術文件

- Android NDK — [The ndk-build script](https://developer.android.com/ndk/guides/ndk-build)
- Android NDK — [Android.mk](https://developer.android.com/ndk/guides/android_mk)
- Android NDK — [Application.mk](https://developer.android.com/ndk/guides/application_mk)
- Android Developers — [NativeActivity API reference](https://developer.android.com/reference/android/app/NativeActivity)
- Android Developers — [AAPT2](https://developer.android.com/tools/aapt2)
- Android Developers — [zipalign](https://developer.android.com/tools/zipalign)
- Android Developers — [apksigner](https://developer.android.com/tools/apksigner)
- Khronos — [Vulkan Documentation](https://docs.vulkan.org/)
- Cygwin — [cygpath](https://cygwin.com/cygwin/cygwin-ug-net/cygpath.html)
