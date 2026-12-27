# Android 12 / AArch64 移植工作狀態

文件職責：記錄 native-armv8-dev 的 Android 移植規畫、native scaffold、已完成工作、未完成項目與驗證證據。現有程式已具備 Vulkan scene renderer 與基本互動；texture/material/shadow/color-management 與完整驗收仍未完成。本文不記錄 Windows branch 的日常進度。

- 目標 branch：native-armv8-dev
- 規畫起點：native-d3d11-stable-0.0
- 起始 commit：cb28dc3794276cbf51f3bd3097770eae7a1afab1
- 起始 tree：32361aa8251e7d68b3bc4cc769d7b7a3b80a6978
- 規畫日期：2026-12-24
- 目標平台：Android 12 / API 31 / arm64-v8a / AArch64（Armv8-A baseline）
- 預定 native graphics API：Vulkan 1.1 minimum；實際以 runtime capability query 為準
- 核心文件：本目錄的 IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md 與本文

## 1. 狀態摘要

> **使用者實機回報（2026-12-26）**：既有畫面功能正常；本輪未要求新增截圖，因此沒有新增截圖。此為使用者回報，不冒稱為助手本輪重新執行的測試。
>
> **最新 build evidence：**`tests/compile.log` 78 行，source revision `134eebb12b730ae1beeea6195fc7ea92ed62992e`、checker schema 10、NDK r30 revision 30.0.16248370、SDK Platform 31、Build-Tools 37.0.0、arm64-v8a。記錄 SPIR-V 1.3 ABI validation、NDK native compile/link、Debug APK packaging、ZIP alignment、v3 signing 與 APK/ELF audit 成功。
>
> **最新 device evidence：**`tests/debug.log` 429 行，embedded source revision 與 compile log 相同。目標裝置 Xiaomi 22041219NY／Android 12 API 31／Mali-G57 MC2／Vulkan 1.1.177。記錄兩次 in-memory `TEXTURE_UPLOAD_SMOKE status=success`、兩次 `TEXTURE_ASSET_UPLOAD_SMOKE status=success`（`channel_order=rgba`、`row_stride=8`），以及 renderer/swapchain resize、HOSIERY／SKIRT drag、two-finger camera takeover。
>
> **Session 結尾**：log 記錄 `APP_CMD_PAUSE`、`APP_CMD_STOP`、`APP_CMD_DESTROY`，以及 Vulkan destroy 呼叫返回、jobs shutdown block 返回；檔案最後停在 jobs marker，沒有 `core_destroy_block` marker 或 `SESSION_END`。使用者說明本次以回車及工作列滑掉 app；缺少 `SESSION_END` 不單獨判定 crash，也不宣稱完整 cleanup 已被 log 證明。
>
> **目前已驗證範圍**：schema-10 build 與 Debug APK package/audit 成功；AAsset→AImageDecoder→RGBA8 Vulkan image upload diagnostic 在該裝置成功。該 fixture 仍只是 2×2 合成診斷圖，不是 hosiery/material texture；device log 只觀察到 RGBA 分支，不能據此宣稱 BGRA 實機分支已驗證。

### 最新保存的 build/device evidence

- `tests/compile.log`：78 行；source revision `134eebb12b730ae1beeea6195fc7ea92ed62992e`、working tree dirty、checker schema 10、Windows host、NDK r30 revision 30.0.16248370、SDK Platform 31、Build-Tools 37.0.0、arm64-v8a。記錄 SPIR-V ABI validation、NDK native compile/link、Debug APK packaging、alignment、v3 signing 與 APK/ELF audit 成功。此 log 是 Debug build evidence，不是 Release build evidence。
- `tests/debug.log`：429 行；同一 embedded source revision。裝置為 Xiaomi 22041219NY／Android 12／API 31／Mali-G57 MC2，Vulkan 1.1.177。兩次 in-memory padded-row upload smoke 與兩次 AAsset decode/upload smoke 均記錄 success；AAsset smoke 的 observed byte order 為 RGBA、dataspace 數值為 142671872、row stride 為 8 bytes。
- AAsset smoke success 表示 bounded decode、pixel-layout classification、同步 image upload、image view/layout 檢查及暫存 texture cleanup 路徑完成；不代表 texture 被 sampler/descriptor 綁定、被 shader sampling、readback 或 draw。
- swapchain log 兩次記錄 `format=43 color_space=0`。device event 還記錄 renderer 初始化／resize recreation、HOSIERY／SKIRT drag 與 stocking/skirt drag 轉交 two-finger camera gesture。
- session 最後有 pause/lost-focus/term-window/stop/destroy 事件；cleanup trace 僅到 `returned=jobs_shutdown_block`。使用者表示以回車加工作列滑掉 app；未留下 `SESSION_END` 時不得單憑此事判斷 crash、force-stop、LMK 或 cleanup 完成。
- `tests/compile.log` 與 `tests/debug.log` 均由使用者提供並已完整讀取；不得改寫、補寫或以本報告代替原始 logs。

| 工作項目 | 狀態 | 說明 |
|---|---|---|
| 工作提示／Plan／Detail／Status | 已讀取 | 依本 branch 固定 scope、Android/Vulkan 架構及文件順序工作 |
| Debug build／APK | 有成功紀錄 | schema 10；NDK compile/link、Debug package、v3 signing、alignment、APK/ELF audit 成功 |
| Vulkan in-memory upload smoke | 實機成功 | 兩次 padded-row RGBA8 upload success |
| AAsset／AImageDecoder／Vulkan upload smoke | 實機成功 | 兩次 asset-backed upload success；觀察到 RGBA byte order |
| BGRA asset-upload branch | 尚未實機驗證 | source/checker 支援雙 layout；目前 device log 沒有 BGRA event |
| Texture/material integration | 未完成 | 無正式 hosiery texture/manifest、sampler、material descriptor/binding、sampling/draw |
| Visual/physical acceptance | 未完成 | skin/yarn shadows、實測 coverage/transmission、完整色彩管理與受控 near/mid/far 比較仍缺 |
| Release build／package | 未驗證 | 本次 compile.log 是 Debug APK |
| Lifecycle teardown | 部分事件可觀察 | log 有 pause/stop/destroy 及 Vulkan/jobs marker；無 core-destroy marker／SESSION_END，不宣稱完整結束 |
| Phase 4 | 未結案 | diagnostic upload 已有實機成功證據；production asset/material/render integration 仍待實作 |
| Input／simulation | 本輪未修改 | 使用者回報畫面功能正常；log 有 HOSIERY／SKIRT drag 與 camera takeover events |
| Shader／scene ABI | 本輪未修改 | 不改 GLSL/SPIR-V、scene ABI v3、48-byte vertex、176-byte frame UBO、32-byte push constants |

## 2. 起始 source baseline

起點不是抽象的跨平台 C engine，而是具有 Windows 平台依賴的 D3D11.1 應用程式。不能將整個既有 src/ 直接交給 Android NDK 編譯。

### 2.1 可優先保留的核心候選

以下模組在本次 include／API 盤點中未見直接 Win32 或 D3D11 API 使用，可先視為 Android core 移植候選；實際納入時仍須以編譯器和 include closure 驗證：

- math.c、profile.c、geometry.c、scene.c
- body_pose.c、stocking.c、skirt.c
- camera.c、renderer_pick.c
- wool.c

其中 stocking.c、skirt.c 使用 debug/job interfaces；它們的演算法可保留，不代表目前 debug/job implementation 可直接使用。

### 2.2 必須替換或切開的平台模組

| 現有模組 | 已確認的平台耦合 | Android 方向 |
|---|---|---|
| main.c | WinMain、QPC、Win32 message wait、D3D 初始化 | 新增 Android entry／frame loop，不移植 WinMain |
| app.h | windows.h、HINSTANCE、HWND、D3D renderer type | 抽出平台中立 app/core state；平台 window 與 renderer 分離 |
| win32_app.c | HWND、window procedure、mouse capture、Win32 message | 新增 Android lifecycle／touch input adapter |
| renderer.h/.c | ID3D11*、DXGI、HRESULT、D3D11 resource/state/context | 新建 Vulkan renderer；不把 D3D11 header 塞進 Android build |
| resources.c | WIC、COM、D3D11 texture creation、Windows executable path | 分離 CPU image decode／asset loading 與 GPU image upload |
| debug.c | SRWLOCK、QPC、OutputDebugString、Win32 error types | Android logcat／monotonic clock／platform-neutral error interface |
| jobs.c | Windows CRITICAL_SECTION、HANDLE、WaitForSingleObject | POSIX pthread backend，保留同步 join／range/barrier semantics |
| renderer_pick.c | 本次盤點未見 Win32／D3D11 API | 保留為 CPU-side hit test；確認 public headers 不反向依賴 renderer |
| pointer_state.h | 本次確認 enums／inline state helpers 本身沒有 Win32 型別 | 保留為 core input-state 起點；另由 Android adapter 管理 pointer ID 與 multi-touch gesture |
| Makefile、scripts/build.sh | Makefile 保持 Windows path | scripts/build.sh 改為直接調用 NDK ndk-build 並手動封裝 APK；Windows Makefile 不變 |

**重要邊界**：目前 renderer_pick.c 是 CPU 幾何 picking，不等於 Android Vulkan renderer。Android touch hit testing 可以先重用 CPU picker；是否導入 GPU ID-buffer picking，必須經 profiling 證明有必要。

## 3. 已固定的 Android 移植基線

1. **ABI**：只產生 arm64-v8a。NDK ABI 文件列出的此 ABI 指令集基準是 Armv8.0；不能把特定 SoC 才有的 Armv8.2、Dot Product、FP16 或其他 optional extension 當成普遍可用。
2. **API level**：移植測試基準為 Android 12 / API 31；目前 skeleton 的 minSdk／targetSdk 與 ndk-build APP_PLATFORM 均採 API 31。發行前如需提高 targetSdk，須更新 manifest/package flags 並重新驗證。
3. **Language/runtime**：專案 application logic 以 C11 為主，使用 NDK Clang 與 Android Bionic；不導入 STL、Unity、Unreal、WebView 或 Java-side simulation。
4. **Activity strategy**：目前保留 NativeActivity + NDK android_native_app_glue，不啟動 GameActivity migration。理由是現有 scope 沒有 Android overlay UI、Jetpack 或 text input 需求，NativeActivity 可維持 no-Java/no-Dex packaging。GameActivity 官方優勢與 NDK sample 的架構警告均已整理於 `docs/android/ACTIVITY_DECISION.md`；這是暫行工程選擇，不宣稱 NativeActivity 普遍較優。
5. **Native packaging**：目標是一個主要 libsilk_android.so，C core 靜態編入其中；APK/AAB 仍須有 manifest、Activity framework component、native library、SPIR-V shaders 與必要 assets。APK 不可能只剩 C source 或完全沒有 Android framework packaging。
6. **Rendering**：Vulkan 是 graphics/compute API，不是 shader language。預定使用 GLSL（Vulkan GLSL）於 build time 編譯為 SPIR-V；runtime 載入 SPIR-V module。
7. **Vulkan baseline**：規畫以 Vulkan 1.1 作最低 renderer target；啟動時仍須查詢 instance/device API version、extensions、features、queue families、surface formats、present modes、limits 與必要 format support。Android 12 CDD 對 Vulkan 1.1 使用 SHOULD，而不是所有裝置均無條件 MUST；不可只看 Android 版本或 ABI 就宣稱支援。
8. **Simulation ownership**：第一階段保留 CPU authoritative simulation。Vulkan 首先負責 render、shadow、GPU resource lifecycle。Compute solver 是後續可量測的整體遷移候選，不允許局部 GPU solve 再逐粒子 readback。
9. **Clock**：保留來源 fixed-step 1/90 s 與每 display frame 的 pre-step／post-step 語意；顯示 refresh 不硬編為 60 Hz。以 Android monotonic/vsync timestamp 驅動 display frame，背景期間暫停渲染並 reset/resume clock accumulator。
10. **Input**：單指保留原左鍵操作語意；雙指引入明確的 pan/pinch 手勢映射。每個 gesture 有固定 owner，ACTION_CANCEL、focus loss、pause、surface teardown 都會取消 active interaction。
11. **No false equivalence**：Windows D3D11 screenshot、GPU timestamp、FPS 或 compile pass 不可作 Android Vulkan 的測試結果；Android device 的視覺、效能、power/thermal 必須獨立驗收。

## 4. Windows baseline evidence 的使用界線

本次讀取的原 branch tests/compile.log 與 tests/debug.log 是 Windows／MinGW／D3D11 執行紀錄，只作為 source baseline 與既有測試設計參考。

- compile.log 記錄過 math/profile/geometry/skirt 等測試共 3,388,966 assertions、113 fixed-step serial/parallel stocking-to-skirt trajectory comparison、jobs/wool tests、Win32 input 17/17、Debug/Release build 與 19 個 SM5.0 shader entry compile。
- debug.log 記錄過 D3D11 Feature Level 11_1、3,761 frames、CPU/GPU diagnostic scopes、GPU query 與正常 shutdown。其 CPU/GPU scope 不是 Android frame time，也不是跨平台 FPS。
- 最新文件記錄中的 hosiery visual tuning 尚有待目標環境 build／視覺驗證的項目；不能把舊 compile.log 當成最新 HLSL 已驗證的證據。
- 上述所有數字都不得移植成 Android PASS status；新的 Android test logs 必須由 Android target build／實機重新產生。

## 5. 本 branch 的範圍界線

本 branch 現階段只制定 Android 12／AArch64 移植方向。不得把以下項目寫成已完成：

- Android NDK compilation、CMake project、Gradle configuration、APK/AAB packaging。
- Android input/lifecycle integration、Vulkan surface/swapchain、GPU pipeline。
- Android assets decode、logcat diagnostics、pthread jobs backend。
- AArch64 SIMD intrinsics、NEON optimization 或 CPU/GPU benchmark。
- Vulkan compute simulation、GPU-side picking、GPU-driven rendering。
- Android device visual equivalence、thermal sustainability、memory budget、battery/power test。

## 6. 待實作前仍需確定的外部條件

| 項目 | 目前處理方式 |
|---|---|
| 實際測試裝置型號／SoC／GPU／driver | 尚未提供；必須在實機測試前記錄 |
| 最低 Vulkan device feature／extension set | 以 Vulkan 1.1 core + 真正需要的 extensions 定義；不得先堆 optional features |
| NDK／AGP／Gradle 版本 | 在首次可重現 build 時固定並記錄，不虛構版本 |
| GameActivity 重新評估 | 只有新增 Jetpack/UI/text input 需求，或 NativeActivity 有可重現 input/lifecycle 缺陷時才啟動；不屬目前工作項目 |
| 發行通路與 targetSdk | 尚未指定；與 minSdk/API 31 分開處理 |
| 畫面色彩／螢幕 profile | 實機量測時記錄 display mode、color space、brightness，不能以截圖 RGB 當物理顏色量測 |
| 目標 frame rate | 先記錄裝置 refresh rate，之後由 CPU/GPU budget、熱降頻和可接受 frame pacing 決定 |

## 7. 新增檔案

本次新增：

- docs/android/WORK_STATUS.md：本文件。
- docs/android/IMPLEMENT_PLAN.md：Android 系統目標、架構、階段與驗收閘門。
- docs/android/IMPLEMENT_DETAIL.md：Android entry、lifecycle、input、jobs、assets、Vulkan resources/pipeline、synchronization 與逐模組實作契約。

Windows branch 原有 docs/WORK_STATUS.md、docs/IMPLEMENT_PLAN.md、docs/IMPLEMENT_DETAIL.md、WORK_LOG.md、LAST_WORK_REPORT.md、tests/compile.log 與 tests/debug.log 均不在本次修改範圍。

## 8. 下一個允許的工作

Activity 架構依 `docs/android/ACTIVITY_DECISION.md` 暫採 NativeActivity；先修正並驗證 no-Java manifest／native entry／ndk-build packaging contract，再建立可重現的最小 NDK arm64-v8a Vulkan hello-surface build，證明 manifest、entry、native library、Vulkan loader、Android surface 與 swapchain 的 lifecycle 可正常運作。完成這個平台 smoke test 前，不移植全部 scene／simulation，也不以任何 GPU optimization 假說取代端到端 profiling。


## 3. 2026-12-24 Vulkan／GLSL 規畫深化

| 工作項目 | 狀態 | 說明 |
|---|---|---|
| 重新核對起始 branch WORK_PROMPT | 完成 | 讀取 native-d3d11-stable-0.0/docs/WORK_PROMPT.txt |
| 重新讀取本 branch Plan／Detail／logs | 完成 | Plan／Detail 全文與 Windows baseline logs；logs 不代表 Android 測試 |
| Android 12 Vulkan 1.1 CDD 強度核對 | 完成 | SHOULD，不是每台裝置無條件 MUST；保留 runtime capability gate |
| NativeActivity／GameActivity 官方文件比較 | 完成 | AGDK 建議 GameActivity；NDK sample 對 polling-loop architecture 有保留；依目前 scope 暫採 NativeActivity，未啟動 migration |
| Vulkan 1.1 synchronization／render-pass 規畫 | 完成 | 補入 stage/access、layout、semaphore/fence、frame slot lifetime 與版本界線 |
| GLSL／SPIR-V toolchain 與 ABI 規畫 | 完成 | 補入 target-env、SPIR-V validation/reflection、descriptor/push constant/layout contract |
| Mobile GPU 優化規畫 | 完成 | 補入 tile-based 候選、DRAM traffic、load/store、透明 overdraw、thermal sustained performance |
| docs/WORK_PROMPT.txt | 完成 | 由 D3D11 Windows 提示改為 Android Vulkan branch 提示 |
| docs/VULKAN_GL_OPT_GUIDE | 完成 | 新增 Vulkan／GLSL 快速索引 |
| docs/D3D_11_1_OPT_GUIDE | 完成 | 已刪除，避免 Android branch 沿用 D3D11 shader guide |
| Android NDK build／SPIR-V validation／APK | 未執行 | 本輪只修改規畫文件與指引 |
| Vulkan GPU／Android 12 實機測試 | 未執行 | 未取得指定 Android 裝置與 GPU/driver |

本輪沒有修改 src/、shaders/、textures/、tests/、Gradle/CMake build files 或 Android runtime implementation。既有 tests/compile.log、tests/debug.log 僅為 Windows D3D11 人工 baseline。


## 4. 2026-12-24 MSYS2／NDK／Gradle build automation planning（歷史方案，已由 §5 取代）

| 工作項目 | 狀態 | 說明 |
|---|---|---|
| 依 WORK_PROMPT／Plan／Detail／既有報告與 logs 檢查 | 完成 | 確認 Android target、CMake + Gradle externalNativeBuild、Debug instrumentation contract；舊 logs 僅為 Windows baseline |
| scripts/check_android_env.sh | 已新增 | 檢查 MSYS2 UCRT64、NDK_ROOT、Android SDK/API 31、Build-Tools、CMake/Ninja、JDK；有 GLSL source 時才要求 glslc／spirv-val |
| scripts/build.sh | 已修改 | 保留 debug/release/clean；debug/release 改由 Gradle Wrapper orchestration，clean 不要求 toolchain |
| docs/android/BUILD_ENVIRONMENT.md | 已新增 | 環境變數、工具版本、CMake/Ninja 原因、Gradle task/property contract 與 Debug macro 規則 |
| IMPLEMENT_PLAN／IMPLEMENT_DETAIL | 已更新 | 加入 scripts、Gradle verification task 與 compile-time instrumentation contract |
| Android Gradle project／Wrapper／CMakeLists | 尚不存在 | checker 的 --build 模式會明確停止；尚不能產生 APK |
| Android source／diagnostics backend | 未開始 | src/debug.h 仍依賴 windows.h、HRESULT、DWORD；Android neutral diagnostics 尚待實作 |
| MSYS2 environment check／Gradle build／APK | 未執行 | 本次執行環境無法代表使用者 MSYS2 UCRT64／NDK／JDK 安裝狀態；未宣稱 PASS |

### 本輪邊界

- 未修改 src/、Makefile、shaders/、tests/compile.log 或 tests/debug.log。
- 未修改 docs/WORK_PROMPT.txt；既有 Windows build evidence 保留原樣。
- build.sh 的 Gradle task contract 要求未來 app module 提供 :app:verifyDebugNative 與 :app:verifyReleasePackage；Gradle project 建立時必須實作，不可只留下未使用 task 名稱。
- CMake + Gradle externalNativeBuild 是 WORK_PROMPT 已定的路徑；SDK CMake package 所附 Ninja 由 Gradle 間接呼叫，不另要求 MSYS2 standalone CMake/Ninja。

- Scripts static syntax check: `bash -n` for `check_android_env.sh` and `build.sh` passed in the available shell runtime; this is not an MSYS2 execution or Android build test.

- CMake/Ninja rationale refined against Android official documentation: AGP supports both CMake and ndk-build; ndk-build can avoid CMake/Ninja, but current WORK_PROMPT explicitly selects CMake + externalNativeBuild, so this round preserves that path. Switching requires an explicit architecture/document update.


## 5. 2026-12-24 ndk-build 與手動 APK packaging

本節取代第 4 節當中先前「Gradle／CMake」方案的現行效力；第 4 節保留作為此前工作紀錄。

| 工作項目 | 狀態 | 證據／限制 |
|---|---|---|
| 重新確認 WORK_PROMPT、Plan、Detail、舊 status/report/logs | 完成 | 原 WORK_PROMPT 明訂 CMake + Gradle externalNativeBuild；本輪依使用者新指示正式改寫核心 build policy |
| NDK build backend | scaffold 完成 | 新增 Android.mk/Application.mk；目前僅編譯 Android lifecycle smoke entry，不包含 portable core |
| NativeActivity bootstrap | source scaffold 完成 | Manifest 宣告 framework NativeActivity、hasCode=false；NDK android_native_app_glue 的 android_main 只處理 lifecycle log，不是完整 app |
| Build orchestration | 已修改 | build.sh 直接調用 Linux ndk-build 或 MSYS2 PowerShell → ndk-build.cmd；Debug/Release 分離 NDK outputs |
| APK packaging | script scaffold 完成 | aapt2 compile/link → zip native library → `zipalign -P 16` → apksigner → ZIP/ELF checks；Release 必須提供 key |
| Environment checker | 已修改 | 支援 Linux x86_64 與 MSYS2 UCRT64；檢查 NDK revision、SDK Platform 31、Build-Tools、JDK/keytool、zip/unzip |
| Gradle/CMake/Ninja | 不再需要 | 本輪 native build 與 NativeActivity no-Dex package path 移除這些依賴；未建立 Gradle files |
| Android portable core/tests/Vulkan renderer | 未開始 | Android.mk 只列 smoke entry；`SILK_BUILD_TESTS=1` 明確拒絕 |
| Linux NDK build／MSYS2 build／APK install | 未執行 | 此執行環境沒有可用 Android NDK/SDK；mock orchestration test 不等於真實 NDK/APK |
| Android device/runtime | 未執行 | 無裝置安裝、NativeActivity lifecycle 真機驗證、Vulkan surface/swapchain 或視覺/效能測試 |

### 本輪架構與風險

- ndk-build 的官方模型使用 Android.mk/Application.mk；NDK 自帶 GNU Make build driver。Linux 與 MSYS2 Windows 分別使用 ndk-build shell entry 與 ndk-build.cmd，避免 CMake/Ninja/Gradle 管理 native graph。
- NativeActivity + NDK android_native_app_glue 是目前 no-Java/no-Dex skeleton 的選擇。此決策不宣稱 NativeActivity 有較佳效能或 input latency；完整 input/lifecycle 仍須實機驗證。GameActivity 的功能優勢、maintenance trade-off 與重新評估條件見 `docs/android/ACTIVITY_DECISION.md`。
- 手動 AAPT2/APK assembly 僅適用目前 no-Dex NativeActivity skeleton；未來若採 GameActivity/AAR、Java/Kotlin 或 AAB，需明確增加 DEX/build-bundle tooling。不可把此 script 誤稱為通用 Java Android app builder。
- Release keystore/password 不存入 repository；debug keystore 置於 ignored build directory。Package id `com.github.einekuhmachtmuh.silk` 是暫定值，正式發行前需確認 applicationId ownership/unique policy。
- 本輪仍未修改 `src/debug.*`、Windows Makefile、HLSL、`tests/compile.log` 或 `tests/debug.log`；舊 logs 保持 Windows D3D11 baseline。

### 驗證界線

本輪應區分 shell/mock 驗證與真正 Android build。僅當實際 host 有可匹配的 NDK、SDK Platform 31、Build-Tools、JDK 與 signing inputs 時，才可宣稱 NDK/APK gate PASS。Linux bash syntax、C stub syntax、GNU Make stub parse、mock NDK driver、mock aapt2/apksigner 或文件一致性檢查都不能替代真實 compiler、Android APK verifier、16 KiB page alignment 或裝置 launch test。


## 6. 2026-12-24 package metadata 與 runtime asset staging

| 工作項目 | 狀態 | 證據／限制 |
|---|---|---|
| `android/package.properties` | 已建立 | 集中記錄暫定 applicationId、arm64-v8a、min/target SDK 31 與 package version；checker 與 Manifest／Application.mk 交叉比對 |
| Android runtime asset tree | 已建立 | `android/assets/shaders/`、`textures/`、`data/` 目前只有 .gitkeep，不代表已有 SPIR-V 或 texture/data payload |
| Vulkan／Android test source directories | 已建立並部分實作 | 當時 `shaders/vulkan/` 僅有 .gitkeep；`src/renderer/vulkan/` 後續新增 isolated smoke source；`tests/android/` 後續新增 host-only jobs regression。現況不代表 GLSL pipeline、完整 Vulkan renderer 或 Android/Bionic tests 已實作 |
| `android/ASSETS.md` | 已建立 | 區分 GLSL source、SPIR-V runtime asset、texture/data payload 與 AAssetManager 相對路徑 |
| `scripts/build.sh` | 已更新 | 讀取 package properties；將 assets 一般檔案遞迴 staging／封裝，保留相對路徑，排除 .gitkeep；逐項檢查預期 APK archive entries |
| `scripts/check_android_env.sh` | 已更新 | 驗證 package properties 格式、SDK／ABI policy、Manifest／Application.mk 一致性與 runtime asset directories |
| WORK_PROMPT／BUILD_ENVIRONMENT／IMPLEMENT_PLAN／IMPLEMENT_DETAIL | 已更新 | 同步 package config、asset layout 與 packaging ownership |
| 真實 NDK／AAPT2／APK 驗證 | 未執行 | 本工作環境未提供已確認的 NDK、SDK Platform 31、Build-Tools 與 signing inputs |
| NativeActivity／AAssetManager runtime | 未執行 | 無 Android device；尚無 runtime asset loader，也沒有 Vulkan renderer/SPIR-V binaries |
| 靜態腳本／mock fixture 驗證 | 已執行 | 兩支 script 的 bash -n 通過；mock checker 正向／ABI mismatch 測試通過；mock APK staging 驗證 nested/space-path assets 封裝、.gitkeep 排除；mock tools 不代表真實 build |

本輪沒有修改 simulation、Windows renderer、HLSL、原始 texture 素材、`tests/compile.log` 或 `tests/debug.log`。Runtime asset packaging 只建立檔案路徑契約，不代表 shader compilation、texture decoding、AAssetManager loading 或 APK install/launch 已完成。bash -n、checker fixture 與 mock APK orchestration 不構成真實 NDK compiler、AAPT2、zipalign、apksigner 或裝置驗收。


## 7. 2026-12-24 README：Android 建置流程說明重寫

| 工作項目 | 狀態 | 說明 |
|---|---|---|
| README 舊內容盤點 | 完成 | 確認原文件仍描述 Windows／D3D11、GCC、舊 branch、EXE 與滑鼠操作，與本 branch 不一致 |
| README Android build guide | 已更新 | 改寫為 Android 12/API 31/arm64-v8a、NativeActivity、ndk-build、手動 APK packaging |
| Environment/setup 指引 | 已更新 | 記錄 Linux x86_64／MSYS2 UCRT64、NDK/SDK/JDK、版本 pinning 與環境檢查 |
| Debug／Release／clean 指令 | 已更新 | 依 build.sh 實際參數、signing variables 與 output paths 撰寫 |
| Package／assets／目錄說明 | 已更新 | 對照 package.properties、Manifest、Application.mk、Android.mk、asset path contract |
| 功能與驗收界線 | 已更新 | 明確說明目前只有 lifecycle logging scaffold；無 Vulkan renderer、scene、input、asset loader 或實機驗收 |
| 原始 Windows build logs | 未修改 | compile.log/debug.log 仍是 Windows D3D11 historical baseline |

README 只更新文件，不修改 source、Android build scripts、Manifest、package properties、Windows Makefile、HLSL、textures 或歷史 tests logs。其命令、變數、輸出路徑及 feature status 已按目前分支檔案核對。


## 9. 2026-12-24 build log review：AAPT2 resource path 與 host path normalization

### 本輪讀取證據

- `tests/compile.log`：
  - host 為 Windows；NDK revision 記錄為 `30.0.16248370`。
  - Android SDK Platform 為 31；Build-Tools 為 `37.0.0`；Java runtime 為 `17.0.12`。
  - environment checker 回報 NDK project prerequisites found。
  - `ndk-build` 的 make 區段正常結束，並輸出 `[arm64-v8a] Install : libsilk_android.so` 訊息；log 未包含可獨立確認 fresh Clang compilation 的完整 compiler command。
  - 其後 AAPT2 對 `android/res/values/strings.xml` 回報 `bad resource path`，所以本次完整 APK pipeline 未通過。
  - NDK output path 顯示 Windows backslash prefix 與 `/arm64-v8a` suffix 混用。
- `tests/debug.log`：檔案為空（0 bytes），沒有 debug／runtime execution evidence。

### 已修改

| 檔案 | 修改 |
|---|---|
| `scripts/build.sh` | Windows batch／PowerShell wrapper 的路徑轉換改用 `cygpath -m`，維持 drive-qualified forward-slash path，避免 NDK output path 混合分隔符。 |
| `scripts/build.sh` | 清除舊的 AAPT2 intermediate directory，避免已刪除資源留下 stale `.flat`。 |
| `scripts/build.sh` | AAPT2 改用 `compile --dir <repo>/android/res` 從 resource root 枚舉資源；收集全部 `.flat` 檔案，作為普通 link input-file arguments，而非單一 overlay `-R`。 |
| `docs/WORK_PROMPT.txt` | 新增 Linux/POSIX 路徑與正斜線規則；新增除非使用者明確要求／提示略過，否則工作前必讀兩份 build/debug logs 的規定；更新 log 證據判讀方式。 |
| `docs/android/BUILD_ENVIRONMENT.md` | 記錄 shell path 與 Windows process boundary 的轉換規則，以及新的 AAPT2 compile/link 流程。 |
| `README.md` | 同步更新路徑規則、AAPT2 pipeline 與目前 log 的實際狀態。 |

### 驗證界線

- 已根據目前 log 定位建置停點；沒有修改 `tests/compile.log` 或 `tests/debug.log`。
- 本輪尚未在使用者的 MSYS2 UCRT64／NDK／SDK／Build-Tools 環境重新執行 Debug／Release build。
- 因此 AAPT2 path failure 的修正仍待同一 Windows host 重新建置驗證；不得宣稱 APK build、signing、ZIP alignment 或 device launch 已 PASS。
- 本輪沒有修改 C simulation、Android lifecycle source、Vulkan renderer、shader 或 tests；在 package pipeline 重新通過前，不把更高層 Android runtime implementation 標成可建置。

### 下一個驗收步驟

在原 Windows MSYS2 UCRT64 環境重新執行 `bash scripts/build.sh debug`，確認 NDK output path 無混合分隔符、AAPT2 能產生預期 `.flat`，並完成 link、zipalign、apksigner、APK entry 與 ELF checks。若仍失敗，保留完整 stderr／stdout 並依新的第一個錯誤繼續追查。


## 10. 2026-12-24 Debug-only Android system diagnostics

| 工作項目 | 狀態 | 證據／限制 |
|---|---|---|
| Previous APK package baseline | 已確認 | `tests/compile.log` 記錄 AAPT2、ZIP alignment、apksigner 與 ELF/package checks 成功；NDK make/install 訊息沒有完整 Clang compile command |
| Previous device launch | 使用者回報成功 | 使用者表示上一版 APK 已在實際手機安裝並啟動，顯示正常黑畫面；本輪未能獨立連接該手機重測 |
| `tests/debug.log` | 空白 | 0 bytes；尚無本輪新增程式產生的裝置診斷資料 |
| Debug storage access | source/build 已實作 | Debug manifest 產物才加入 `MANAGE_EXTERNAL_STORAGE`；未授權時開啟 app-specific Settings；Release manifest 不帶此 permission |
| Debug log writer | source 已實作 | orderly `android_main` event-loop exit rechecks permission and overwrites `/storage/emulated/0/debug.log` |
| CPU/system data | source 已實作 | Android Build identity/version、kernel、CPU counts/page size 與 selected `/proc/cpuinfo` fields |
| GPU data | source 已實作 | Vulkan loader/physical-device identity, API/driver versions, selected limits/features, memory heaps, queue families and swapchain extension |
| Release isolation | source/build rule 已實作 | `SILK_DEBUG` gates call sites and source inclusion; diagnostics-only `-lvulkan` dependency is inside Debug block |
| Manifest generation fixture | 已執行 | 本機 sed fixture 確認 Debug manifest 注入 permission、Release manifest 不含 permission，debuggable 值正確；不是 AAPT2/APK build |
| Android NDK compile／Debug APK／Release APK | 未執行 | 本執行環境沒有 Android NDK、SDK Build-Tools 或 adb；既有 compile.log 不能驗證本輪新增 source |
| Settings permission grant／檔案輸出 | 未執行 | 需要安裝新 Debug APK、在真機授權並正常退出 app |
| Shutdown coverage | 有限制 | 只涵蓋 orderly NativeActivity native event-loop exit；crash/force-stop/OS kill 不保證呼叫 logger |

### Implementation boundary

- 不加入 `WRITE_EXTERNAL_STORAGE` 或 `requestLegacyExternalStorage`；它們不能取代本目標 Android 12 shared-storage root path 所需的廣泛存取權。
- `MANAGE_EXTERNAL_STORAGE` 是特殊且廣泛的檔案存取權；本實作只把它放進 sideloaded Debug package。不得將 Debug manifest 權限直接帶入 production/Play Release。
- Vulkan probe 僅作裝置資訊收集，不代表 Vulkan 1.1 surface/swapchain renderer 已實作或通過。
- `tests/compile.log`、`tests/debug.log` 均未修改。前者保留上一版 package-build evidence；後者仍為空白，等待真機產生資料。
- 下一個 implementation gate：在原 MSYS2 UCRT64 + pinned NDK/SDK 環境建置 Debug 與 Release APK；確認 manifest/ELF 差異；安裝 Debug APK、授權 all-files access、正常退出並檢查 log。其後依本文件既定順序實作最小 Vulkan Android surface/swapchain smoke path，再移植 CPU core。

## 11. 2026-12-24 `debug.log` 作為主要 Android 實機偵錯資料來源

| 工作項目 | 狀態 | 說明 |
|---|---|---|
| Debug APK 的裝置輸出路徑 | source 已實作、待真機驗證 | 正常結束 NativeActivity native event loop 時嘗試覆寫 `/storage/emulated/0/debug.log` |
| `tests/debug.log` handoff | 已定義文件流程 | 每次實機測試後，由使用者手動複製裝置檔案並取代 repository `tests/debug.log`；後續工作以該檔作為主要 Android runtime evidence |
| `tests/debug.log` 目前內容 | 空白（0 bytes） | 本輪開始時讀取仍為空；使用者尚未執行上一輪要求的 Debug APK 安裝／授權／正常關閉驗證 |
| assistant 對實機 log 的操作 | 禁止代寫 | 不生成、不補寫、不清空、不覆寫 `tests/debug.log`；缺失、空白、舊檔或截斷均明確標示 |
| `tests/compile.log` 職責 | build/package evidence | 保留 build command/toolchain/package output；不取代實機 runtime log |

### 操作契約

1. 使用者安裝 Debug APK；首次使用時在 app-specific Settings 頁面手動授予 `MANAGE_EXTERNAL_STORAGE`。
2. 完成測試後正常關閉 APK，使 native event loop 有機會執行 logger。
3. 使用者手動將裝置 `/storage/emulated/0/debug.log` 複製到 repository，取代 `tests/debug.log`，保留原始內容。
4. 後續工作依 `docs/WORK_PROMPT.txt` 先讀取完整 `tests/debug.log`，分析裝置、OS、CPU、GPU／driver 與錯誤資料，再決定下一步。

Crash、force-stop、斷電或 OS kill 不保證執行 logger；權限未授予或寫檔失敗時須另查 logcat。檔案未更新時不能假定它是最新一次執行的紀錄。

### 本輪證據與限制

- `tests/compile.log` 現有內容記錄 Windows host、NDK revision 30.0.16248370、SDK Platform 31、Build-Tools 37.0.0、JDK 17.0.12；包含 `libsilk_android.so` install 訊息及 AAPT2、ZIP alignment、apksigner、APK／ELF package checks 成功訊息。由於沒有完整 Clang compile invocation，不能獨立確認上一輪新增 diagnostics C source 的 fresh compilation。
- `tests/debug.log` 為 0 bytes；沒有本輪 logger 的實機輸出。
- 使用者明確表示尚未執行上一輪要求的工作，因此本輪只更新文件流程，沒有 Android build、安裝、授權或真機測試。
- 沒有修改 `tests/compile.log`、`tests/debug.log`、source、build scripts 或 manifest。


## 12. 2026-12-24 持續式 Android Debug logger 與退出事件

| 工作項目 | 狀態 | 證據／限制 |
|---|---|---|
| Logger session start | source 已修改 | 成功取得 all-files access 後，以 `O_TRUNC` 開啟 `/storage/emulated/0/debug.log`，每個 NativeActivity native session 都完整 truncate 一次；pause/resume 不會 truncate |
| System snapshot | source 已修改 | logger 啟動時寫入 Android Build、kernel、CPU 與 Vulkan physical-device diagnostics，並 flush/fsync |
| 離開 Silk 畫面 | source 已修改 | `APP_CMD_PAUSE`／`APP_CMD_STOP` 事件即時寫入並 flush/fsync |
| Activity／event-loop exit | source 已修改 | 記錄 `APP_CMD_DESTROY`、`ALOOPER_POLL_ERROR` 與 event-loop exit reason |
| Abnormal exit indication | source 已修改、待 compiler/device 驗證 | `SESSION_BEGIN`／`SESSION_END` 標記 session；未寫入 `SESSION_END` 表示沒有 orderly finish marker，須搭配 tombstone/logcat 判讀，不能單靠缺少 marker 判斷原因 |
| Full overwrite | source 已修改、待實機驗證 | `O_TRUNC` 會清除上一輪檔案的舊尾端；權限不足或 open 失敗時不會假稱完成覆蓋 |
| Release isolation | source/build policy 保持 | logger API 與 call sites 仍受 `SILK_DEBUG` 控制；Release 不編入 logger translation unit |
| `tests/compile.log` | 已讀取、未修改 | 最新既有 log 有兩個 C source 的 `[arm64-v8a] Compile`、shared-library install、AAPT2／zipalign／apksigner／APK package checks；證據只涵蓋本次 logger source 修改之前的版本 |
| `tests/debug.log` | 空白（0 bytes）、未修改 | 沒有本輪真機 runtime evidence；依規定不得代寫或覆蓋 |

### 實作邊界

- Logger 不再等到 native event loop 結束才第一次輸出；系統快照於啟動時寫入，lifecycle event 發生時即時持久化。
- `APP_CMD_PAUSE` 對應離開前景，不等同 process 終止；使用者按 Home、切換 App 或返回 launcher 時，只要 Activity 收到 pause，便會記錄事件。
- 不安裝自訂 fatal-signal handler，以免覆蓋 Android debuggerd。Logger 透過啟動快照與逐事件 flush 保留異常終止前的資料；Android crash signal／stack trace 由系統 tombstone/logcat 提供。
- 每個新的 NativeActivity native session 都會在權限確認後 truncate 舊檔；若同一 process 重建 Activity，使用既有 descriptor 的 `ftruncate`。若權限檢查或 truncate 失敗，logger 會停用該 session 的寫入，舊檔不可當成新紀錄。
- `tests/compile.log`、`tests/debug.log` 均未修改；本輪 source 尚未重新編譯，也未執行 Debug/Release APK build、安裝或實機 lifecycle/crash 測試。
- Phase 2 Vulkan Android surface/swapchain smoke source 已接入；下一個 gate 是重新執行 Debug/Release NDK build 與 Android 實機驗證，尚未宣稱 Phase 2 PASS 或 SILK renderer 已完成。


## 13. 2026-12-24 Vulkan 1.1 Android surface/swapchain smoke implementation

| 工作項目 | 狀態 | 證據／限制 |
|---|---|---|
| Vulkan smoke source/header | 已新增 | `src/renderer/vulkan/android_vulkan_smoke.c/.h`；建立 instance、Android surface、physical device、graphics/present queue、swapchain、image views、clear render pass/framebuffers、command buffer、semaphore/fence |
| NativeActivity lifecycle integration | source 已修改 | INIT_WINDOW 建立並執行 one-shot clear/present；TERM_WINDOW／DESTROY／event-loop exit teardown；WINDOW_RESIZED／CONFIG_CHANGED recreate |
| Queue-family handling | source 已實作、待驗證 | 支援同一 graphics/present queue family；不同 family 使用 concurrent swapchain sharing，避免未實作 queue ownership transfer |
| Swapchain status handling | source 已實作、待驗證 | acquire/present 的 OUT_OF_DATE／SUBOPTIMAL／SURFACE_LOST 最多完整重建一次；device lost 不走 swapchain retry |
| Vulkan 1.1 gate | source 已實作、待驗證 | query loader version、physical-device API version、surface extensions、VK_KHR_swapchain、surface capabilities/formats/present modes、color-attachment usage；不啟用 optional 1.2/1.3 feature |
| Android.mk | 已修改 | Debug/Release 都編譯 Vulkan smoke source 並 link `-lvulkan`；Debug-only logger 仍由 SILK_DEBUG gate |
| scripts/check_android_env.sh | 已修改 | build checker 現在檢查 smoke source/header、Android.mk source inclusion 與 Vulkan loader link |
| NDK Debug/Release build | 未執行 | 本輪沒有重新執行使用者 MSYS2 UCRT64 + pinned NDK/SDK build；舊 `tests/compile.log` 不涵蓋本輪 source |
| Android device Vulkan test | 未執行 | 沒有安裝本輪 APK 或實機 surface/swapchain evidence；`tests/debug.log` 仍 0 bytes 且未修改 |

### 實作限制

- 目前只在每次 window create/resize/configuration change 執行一次 clear/present；沒有持續 render loop、frame pacing、depth attachment、shader/pipeline、scene geometry、texture 或 SILK content。
- `vkQueueWaitIdle` 僅用於 one-shot smoke present 完成後的低頻同步與 teardown；不得直接複製到未來 steady-state frame loop。
- Vulkan source 目前只完成靜態整合與 code inspection，尚未經 NDK compiler、validation layer、Android loader/driver 或實機測試。不得標記 Phase 2 PASS。
- 新增 source 只在 Android.mk 加入；portable core、Windows D3D11 target、HLSL、assets 與 simulation source 未修改。


### Android debuggerd compatibility correction

- 本輪 code review 發現自行安裝 SIGABRT／SIGSEGV 等 handler 會覆蓋 Android debuggerd 已安裝的 handler，可能影響系統 tombstone/crash dump。已移除自訂 signal handler。
- 現行方式是啟動時寫 `SESSION_BEGIN`、逐事件 flush/fsync、正常／event-loop-error 離開時寫 `SESSION_END`。異常終止前已 flush 的資料保留；缺少結束標記本身不是 crash 的充分證據，須配合 logcat/tombstone 與是否仍在背景判讀。


## 14. 2026-12-24 Debug APK／Vulkan smoke 實機證據更新

本節以 repository 現行 tests logs 為準，修正 §1、§9–§13 中在新 logs 交付前所記錄的歷史狀態；舊段落保留作工作歷程，不再代表目前狀態。

### Build／package evidence（tests/compile.log）

- Host：Windows／MSYS2 shell。
- NDK revision：30.0.16248370；SDK Platform：31；Build-Tools：37.0.0；Java：17.0.12。
- NDK 明確記錄編譯 android_entry.c、android_debug_log.c、android_vulkan_smoke.c，並成功 link／install arm64-v8a libsilk_android.so。
- AAPT2、ZIP alignment、APK package／ELF checks 成功；apksigner verification 顯示 v3.0 signature=true、signer count=1。
- 此份 log 是 Debug build evidence；不代表 Release build 已通過。
- 這份 log 產生於本節新增 android_jobs.c 之前，沒有該 backend 的編譯紀錄，不能拿來證明最新 commit 已完成 NDK build。

### Device runtime evidence（tests/debug.log）

- Session timestamp：2026-12-24T10:41:03Z。
- Device：Xiaomi 22041219NY；Android 12／API 31；AArch64；8 online CPUs。
- Vulkan loader 1.1.0；physical device API 1.1.177；GPU Mali-G57 MC2；VK_KHR_swapchain=yes。
- APP_CMD_INIT_WINDOW 後，Vulkan surface/swapchain 建立成功，one-shot clear/present 完成。
- APP_CMD_WINDOW_RESIZED 後，surface/swapchain recreation 成功。
- 後續記錄 APP_CMD_PAUSE、APP_CMD_LOST_FOCUS、APP_CMD_TERM_WINDOW、APP_CMD_STOP。
- 檔案沒有 SESSION_END／APP_CMD_DESTROY。這只代表該 log 未包含 orderly finish marker；不能單靠缺少 marker 推論 crash，亦可能是測試複製時 app 仍在背景。Pause/stop lifecycle 有 evidence，但 resume-after-pause 尚未驗證。

### Phase 2 status

Vulkan 1.1 capability、surface/swapchain creation、one-shot clear/present 與 resize recreation 的實機 happy path 已通過。Pause/stop event 已記錄。仍待 resume-after-pause、orientation/configuration change、surface lost／out-of-date／suboptimal error paths、完整 destroy/recreate，以及 validation-layer/device-loss paths。故 Phase 2 尚未整體結案；目前也沒有 SILK scene rendering。

## 15. 2026-12-24 Android multithreading decision 與 POSIX jobs backend

### 官方建議與專案決策

- Android Developers 的遊戲效能文件建議典型 Game Thread + Render Thread，並視工作負載使用 worker threads；thread scheduling 文件建議平行化可獨立執行的工作。
- 因此本專案保留多執行緒；不因 Windows D3D11.1 歷史限制而將 Android 改為全面單執行緒。
- 這些官方文件不代表執行緒越多越快，也沒有為本專案提供固定 worker 數、pthread pool 大小或 GPU command recording 效能數字。
- Android 官方文件亦指出 Vulkan 可由多個 render threads 平行準備 graphics commands；這與本輪 CPU jobs pool 分離。若未來 profiling 證明 command recording 是 bottleneck，需另建 render-command worker/command-pool ownership，不把現有 CPU jobs callback 直接改成 Vulkan calls。
- Android 官方文件沒有規定必須使用 pthread；本專案因 native C11 target 而選用 NDK/Bionic POSIX pthread 作為 jobs backend（pthread API 由 libc 提供，不需額外 libpthread）。不引入 JNI worker。Game Thread／Render Thread 的分離仍待 renderer integration 實作，現行 NativeActivity smoke loop 仍未建立獨立 Render Thread。

官方來源：
- Android Developers, Configure system tracing：https://developer.android.com/games/optimize
- Android Developers, Analyze thread scheduling：https://developer.android.com/agi/sys-trace/threads-scheduling
- Android Developers, Better performance through threading：https://developer.android.com/topic/performance/threads
- Android Developers, Optimize thermal and CPU performance with ADPF：https://developer.android.com/games/optimize/adpf
- Android NDK, JNI tips：https://developer.android.com/ndk/guides/jni-tips
- Android NDK, Native APIs：https://developer.android.com/ndk/guides/stable_apis

### Source changes

- 新增 src/platform/android/android_jobs.c，實作 pthread worker pool、bounded queue、caller participation、synchronous batch completion、failure propagation、wait 與 join-based shutdown。
- Android.mk 加入 android_jobs.c，並加入 src include directory。
- scripts/check_android_env.sh 現在檢查 android_jobs.c 檔案存在且已列入 Android.mk，避免 source list 漏接。
- jobs.h public API 未修改；Windows src/jobs.c 未修改。
- Android worker 上限初始為 4；worker_count=0 時以 online CPU count 減去兩個 owner slots 作為初始 worker count，再受上限限制。這是暫行 oversubscription guard，非效能最佳值。worker creation 部分失敗時保留成功 workers；零 workers 時使用 caller-thread fallback。
- Worker 僅處理 CPU ranges，不呼叫 JNI、Android framework、Vulkan 或 present。
- 目前 Android entry 尚未呼叫 silk_jobs_init；backend 已加入 target source list，但尚未與 portable core source integration。

### Host verification

- 使用 GCC 與 Clang 17，以 C11、-Wall、-Wextra、-Wpedantic、-Werror、pthread 編譯 android_jobs.c；兩者均通過。
- 以目前 repository 的 tests/jobs_test.c 測試邏輯（取自當前 branch）編譯執行，通過 uninitialized/post-shutdown serial fallback、exact-once range coverage、remainder partition、callback failure barrier。
- 額外以 AddressSanitizer + UndefinedBehaviorSanitizer 執行 8 concurrent callers × 100 batches stress test，以及 500 次 automatic worker sizing／init／dispatch／shutdown cycles；所有 index 覆蓋次數正確，無 sanitizer error。
- 此為 host POSIX pthread test，不是 Android NDK build、Bionic runtime test、Android target test 或效能 benchmark。

### Not yet verified

- 新增 android_jobs.c 尚未由 Android NDK compiler 編譯；必須重新執行 Debug／Release build。
- 尚未將 tests/jobs_test.c 納入正式 Android/host test target；thread creation failure injection、TSAN 與 Android device stress 尚未執行。Host concurrent stress 已在 ASAN/UBSAN 下通過。
- 尚未啟動 worker pool、建立 Game/Render thread split，亦未做 Perfetto、CPU frequency、thermal 或 sustained performance measurement。
- tests/compile.log、tests/debug.log 均由使用者提供的既有測試產生；本工作未修改或重建兩份 logs。


## 16. 2026-12-24 Android jobs 可重複 host regression harness

### Source changes

- 新增 `tests/android/android_jobs_test.c`，以 `src/jobs.h` 的既有 public API 測試 Android POSIX jobs backend。
- 新增 `scripts/test_android_jobs.sh`，在 POSIX host 直接編譯 repository 中的 `src/platform/android/android_jobs.c` 和測試檔；不依賴 NDK／SDK，不改變 Android.mk 的 `SILK_BUILD_TESTS=1` guard。
- 未修改 `android_jobs.c`、`jobs.h`、Windows `src/jobs.c`、Android.mk／Application.mk 或兩份人工 logs。
- 同步修正文檔中 `tests/android/` 仍只有 `.gitkeep` 的過時敘述；明確區分 Vulkan smoke、host jobs test 與完整 Android renderer/test target。

### Host verification

- `bash scripts/test_android_jobs.sh`：GCC 14.2.0，通過。
- `CC=clang bash scripts/test_android_jobs.sh`：Clang 17，通過。
- `SILK_TEST_SANITIZERS=1 bash scripts/test_android_jobs.sh`：GCC 14.2.0，AddressSanitizer + UndefinedBehaviorSanitizer，通過，沒有 sanitizer diagnostics。
- 覆蓋 9 組 partition／grain 邊界（含 0 item、single range、remainder、minimum_grain=0）、exact-once index coverage、callback failure completion barrier、16 個 concurrent callers × 24 batches、wait／idempotent shutdown、32 次 init／dispatch／shutdown cycle 及 automatic worker sizing。
- 測試時確認 `android_jobs.c` 的 blob SHA 為 `fcb03a556e6a2e42e7ca7ba6a357ecd7f7de48ce`，`jobs.h` 為 `cf571883b0a8bc1f8c807ee177a98ca58fb5444a`；host test 使用的 backend/header 與 branch 當前檔案相同。

### Not yet verified

- 本輪環境沒有 Android NDK、Android SDK、Build-Tools 或 adb；無法執行 API 31 arm64-v8a 的 NDK Debug／Release build，也無法執行 Bionic 或手機測試。
- `tests/compile.log` 仍早於 `android_jobs.c` 加入；不可當成新 backend 的 NDK build evidence。
- `tests/debug.log` 仍是既有 2026-12-24 Vulkan smoke 記錄；本輪未安裝 APK、未啟動 app，也未取得新的實機 log。
- 尚未建立 portable core Android test target、thread-creation failure injection、TSAN、Android device stress、Game/Render thread split 或性能／thermal measurement。
- 未修改或重建 `tests/compile.log`、`tests/debug.log`。

### Next gate

在使用者原本的 pinned MSYS2 UCRT64 + NDK／SDK 環境，重新執行 `bash scripts/build.sh debug` 與 `bash scripts/build.sh release`，確認 Bionic pthread compile/link、ELF dependency 與 APK packaging。通過後才接入 portable core，並由使用者以新 APK 實機測試、手動更新 `tests/debug.log`。

## 17. 2026-12-24 Android finger camera gesture integration

### Source changes

- 新增 src/touch_gesture.c/.h：平台中立 C11 state machine，明確保存 pointer ID；單指 yaw/pitch；雙指以 Centroid delta、distance ratio、atan2 angle delta 同時更新 Pan／orthographic Zoom／Roll；pointer reorder、第三指、pointer loss、no-promotion、UP/CANCEL 都有明確狀態。
- 新增 src/platform/android/android_input.c/.h：NativeActivity finger-only AInputEvent adapter；從 ANativeWindow 取得 pixel viewport，拒絕 mouse/stylus；不將 Android headers 帶進 core。
- android_entry.c 註冊 onInputEvent，並在 focus/pause/resume/stop/window init/resize/config/term/destroy 清除 active gesture。Input callback 不呼叫 Vulkan。
- camera.c/.h 新增 quaternion Roll、Centroid-pivot Roll，以及 exact distance-ratio anchor Zoom API；既有 yaw/pitch、Pan、wheel Zoom API 保持可用。
- Android.mk 將 android input adapter、math/camera/touch gesture core 納入 target，增加 -lm。
- 新增 tests/android/android_touch_gesture_test.c 與 scripts/test_android_touch.sh，提供可重複 host runner；check_android_env.sh 增加新 source／Android.mk／libm 靜態檢查。
- 更新 Plan／Detail／WORK_PROMPT／README／BUILD_ENVIRONMENT，說明手勢、pointer/lifecycle contract 與 orthographic Zoom／Dolly 的區別。
- 未修改 tests/compile.log、tests/debug.log；未修改 Windows renderer、HLSL、physics／simulation solver、assets 或 shader pipeline。

### 實作語意與邊界

- 雙指每個 MOVE 先以**前一幀 Centroid**作 Zoom／Roll pivot，再依 Centroid delta Pan；Camera candidate 全部變換成功後才提交，避免單幀半套更新。
- 現有 camera 是 orthographic projection。Pinch 改變 zoom factor（[1, 8]）且保留 anchor，不改變 camera distance；尚未做 perspective Dolly。
- 目前 Android target 尚無 scene picker／renderer；單指暫時一律更新 camera state，無法在 black-screen smoke APK 看見變化。hosiery/skirt drag owner 尚未接入。第二指切換的 future cloth-release policy 已在 Plan／Detail 固定為明確 release/settle 後才交給 camera。
- 原始 silk.html 使用雙指 Centroid + anchor zoom，沒有 Roll；Roll 是依使用者本輪指定新增的功能。

### Verification and evidence

- 本輪尚未執行 touch host test runner、Android NDK Debug／Release build、APK 安裝或 Android device touch test。新 runner 是可執行測試 source，不是 PASS evidence。
- 執行環境有 host GCC／Clang，但沒有本機 repository checkout；NDK build driver、Android SDK／Build-Tools 與 adb 不存在。GitHub source changes 以 connector 建立 blob/tree/commit。
- 當前 tests/compile.log 記錄既有 Debug .so install、APK ZIP alignment 與 v3 signing/package checks；它早於本輪 touch source，不能證明新增 C files 編譯成功。
- 當前 tests/debug.log 的 Vulkan probe 區段只作 physical-device diagnostics；後續 event 明確記錄 surface/swapchain smoke、one-shot clear/present 與 resize recreation 成功。這是既有 smoke evidence，不含本輪 input source 或手勢事件。
- 使用者先前回報 Debug APK 可在實機安裝並以正常黑畫面啟動；這不等於本輪程式碼已 NDK build 或觸控功能通過。
- 下個 gate：在原 pinned MSYS2 UCRT64 + NDK／SDK 環境執行 Debug／Release build；先執行 bash scripts/test_android_touch.sh（GCC、Clang、ASan／UBSan），再安裝 APK 檢查 input dispatch／lifecycle；有 scene renderer 後才可驗證畫面互動。
- Git commits：`87d9cc676f5786604123db1d1bf501d17164c5d2`（source integration）、`5c1cf8bdb733491bae54f63c02f8c221bb25c4d7`（test fixture anchor assertions／字串修正）。

### Files modified

新增：
- src/touch_gesture.h
- src/touch_gesture.c
- src/platform/android/android_input.h
- src/platform/android/android_input.c
- tests/android/android_touch_gesture_test.c
- scripts/test_android_touch.sh

修改：
- src/camera.c
- src/camera.h
- src/platform/android/android_entry.c
- android/jni/Android.mk
- scripts/check_android_env.sh
- docs/WORK_PROMPT.txt
- docs/android/IMPLEMENT_PLAN.md
- docs/android/IMPLEMENT_DETAIL.md
- docs/android/BUILD_ENVIRONMENT.md
- docs/android/WORK_STATUS.md
- README.md
- docs/LAST_WORK_REPORT.md



## 18. 2026-12-24 Portable CPU scene core integration

### Source changes

- 新增 `src/core_app.h/.c`：`SilkCoreApp` 擁有 `SilkSceneGeometry`、`SilkCamera` 與 body transform；提供 transactional initialize、validate、CPU pick 與 destroy。
- Initialize 先在 local temporary aggregate 建立 camera/scene；成功後移動到最終 owner，重新設定 `skirt_simulation.rest_geometry` borrowed pointer，避免其繼續指向 stack temporary。
- `android_entry.c` 由 NativeActivity platform owner 啟動一個 POSIX worker，再建立 CPU scene；input adapter 使用 core-owned camera。event loop exit 時先停止／join workers，再釋放 core scene。
- `Android.mk` 明確加入 profile、geometry、scene、skirt、renderer_pick 與 core app source；沒有遞迴納入整個 `src/`。
- 新增 Android Debug-only logcat／`CLOCK_MONOTONIC` instrumentation adapter，讓 `skirt.c` 在 Android 不引入 Win32 `debug.h`；Windows Debug backend 未修改，Release 不編入 Android scope source。
- 新增 `scripts/test_android_core.sh` 與 `tests/android/android_core_app_test.c`，檢查 core init/validate、必要 CPU mesh presence、CPU picker、invalid viewport transactionality、重複 initialize rejection、teardown 與 POSIX jobs lifecycle。

### Scope and runtime boundary

- CPU scene／picker 已接入 source graph，但本輪未通過 NDK compile/link；新增 host runner 也未執行。不得宣稱本輪 source build 或 regression test PASS。
- Vulkan renderer 仍只做 one-shot clear/present；尚未建立正式 vertex/index GPU upload、graphics pipelines、materials/shaders 或持續 frame loop。畫面保持正常黑畫面仍符合目前功能。
- `silk_core_app_pick` 只是可呼叫的 CPU API；尚未接入 gesture owner，hosiery/skirt drag 未完成。
- 本輪未修改 `tests/compile.log` 或 `tests/debug.log`。既有 logs 只提供先前 Vulkan smoke evidence，不能證明本輪 core source 已編譯或執行。

### Verification and evidence

- Source commit 已建立；host shell runners、Android NDK Debug／Release build、ELF audit、APK package/install 與 Android device test 均未在本輪執行。無本機 repository checkout／NDK/SDK/adb 環境，且 GitHub clone 網域在執行環境無法解析；source 透過授權 GitHub repository API 更新。
- 使用者回報先前 Debug APK 可在實機安裝、啟動並呈現正常黑畫面；這是舊 APK 的使用者回報，不是本輪 source 的 runtime evidence。
- `tests/compile.log` 仍是既有 build/package 紀錄；`tests/debug.log` 仍是既有 Vulkan surface/swapchain clear/present 與 resize happy path 紀錄。兩檔均未改寫。

### Next gate

1. 在 POSIX host 執行 `bash scripts/test_android_core.sh`，再以 `CC=clang`、`SILK_TEST_SANITIZERS=1` 重複；另重跑 jobs/touch suites。
2. 在原 pinned NDK／SDK 環境執行 Debug 與 Release build，檢查 Bionic declarations、undefined symbols、DT_NEEDED、APK alignment/signature。
3. 安裝新 Debug APK，檢查 core scene init logs、startup cost、worker shutdown 與 NativeActivity lifecycle；正常黑畫面仍是預期。
4. 將 CPU picker 接入 gesture owner state machine，再驗證 hosiery ordinary/rise patch、skirt、blocked surfaces 與 background 的 input ownership。


## 19. 2026-12-24 Debug core build／device evidence reconciliation and renderer profiling gate

本節依目前 repository 中的 tests/compile.log 與 tests/debug.log 修正 §1、§16–§18 在較早時間點記錄的未驗證狀態。舊節保留歷史脈絡；現況以本節與兩份原始 logs 為準。本輪沒有修改或代寫任何 test log。

### Build/package evidence（tests/compile.log）

- Host：Windows／MSYS2；NDK revision 30.0.16248370；Android SDK Platform 31；Build-Tools 37.0.0；Java 17.0.12。
- Log 明確列出 arm64-v8a Debug compilation：android_entry.c、android_input.c、math.c、camera.c、touch_gesture.c、core_app.c、profile.c、geometry.c、scene.c、skirt.c、renderer_pick.c、android_jobs.c、android_vulkan_smoke.c、android_debug_scope.c、android_debug_log.c。
- Shared library link/install、AAPT2、ZIP alignment、APK package／ELF checks 與 apksigner v3 verification 均有成功輸出。
- 此為該 log 所代表 source snapshot 的 Debug build/package evidence；沒有 Release build evidence，也不自動涵蓋本節之後新增的修改。

### Device runtime evidence（tests/debug.log）

- Timestamp UTC：2026-12-24T13:53:00Z。Device：Xiaomi 22041219NY；Android 12／API 31；AArch64；8 online CPUs；GPU Mali-G57 MC2；Vulkan loader API 1.1.0、physical-device API 1.1.177。
- CPU core scene initialize started／completed-and-validated events 均存在。以兩個 monotonic event timestamp 相減，間隔約 3.408 s；這是涵蓋 scene initialize call 的粗略 wall-clock interval，不是 scope profiler measurement，也不是純 CPU execution time。
- APP_CMD_INIT_WINDOW 後 Vulkan surface/swapchain smoke one-shot clear/present 成功；APP_CMD_WINDOW_RESIZED 後 recreation 成功。Pause、lost-focus、term-window、stop、destroy events 已記錄。
- GPU capability snapshot 記錄 queue timestampValidBits=64 與 timestampPeriod=76.923080 ns；這只表示診斷快照所見 queue/device timing properties，不代表本專案已執行任何 GPU timestamp query 或取得 GPU performance result。
- Log 沒有 SESSION_END。雖有 APP_CMD_DESTROY，仍不能只憑缺少 finish marker 判斷 app crash、force-stop 或正常結束。

### Current implementation boundary

- CPU core scene build、validation、CPU picker API、Android Debug source compile 與上述裝置 startup 已有 evidence。
- 本節撰寫時 picker 尚未接入 touch gesture owner；後續 source integration 的現況見 §20。stocking.c／body_pose.c 尚未完整納入 Android runtime graph，hosiery ordinary/rise patch drag、skirt drag、fixed-step app frame integration 仍未完成。
- Vulkan 仍是 one-shot clear/present smoke。沒有 CPU mesh upload、GLSL/SPIR-V pipeline、graphics pipeline、material pass、continuous frame loop 或 SILK scene rendering；正常黑畫面符合目前狀態。
- Host core/jobs/touch tests 本輪未執行；Release NDK build 未驗證；沒有新一輪 gesture/visual/performance acceptance。

### CPU/GPU performance measurement rule

- 已把同批量測要求加入 docs/WORK_PROMPT.txt、Plan、Detail、Vulkan optimization guide 與 Build Environment。
- 任何首次實作 CPU frame preparation／render submission 或 Vulkan draw pass 的 source change，都必須同批加入 Debug compile-time CPU scope 與 GPU timestamp instrumentation。
- GPU timestamp 需查實際 queue 的 valid bits／stage support，以 timestamp period 換算、處理 wrap，並在 frame fence 後讀 query ring；Release 必須 compile out query pool 與 profiler state。
- 現有 android_debug_scope.c CPU API 是每次 scope 直接輸出 logcat，尚無 bounded aggregation；不得直接把這種逐筆 logging 擴大到 frame-frequency hot path。正式 renderer profiling 前要先有 bounded samples、低頻 percentile summary 與 instrumentation-overhead 控制。


## 20. 2026-12-24 CPU nearest-hit touch owner integration

> Historical initial policy: this section predates §46's explicit active STOCKING/SKIRT drag second-finger camera handoff. The one-pick ACTION_DOWN and BLOCKED/INVALID fail-closed rules remain current.

### Source changes

- `SilkCoreInputOwner` 與 `silk_core_app_classify_pick_owner()` 將 nearest-hit pick 分為 CAMERA、STOCKING_DRAG、SKIRT_DRAG、BLOCKED、INVALID。只有外裙 surface 可取得 SKIRT_DRAG；waistband／hem-facing、torso、skin、saddle、briefs 仍是 blocker。
- `SilkAndroidInputState` 保存 gesture、owner 與 ACTION_DOWN 的初始 `SilkRendererPick`。NativeActivity adapter 只在 DOWN 呼叫 `silk_core_app_pick`；後續 MOVE／pointer changes 不重 pick。
- CAMERA owner 才更新 camera。STOCKING／SKIRT／BLOCKED／INVALID 轉為 `SURFACE_OWNED_UNTIL_UP`，第二指不會搶走 surface owner，所有事件 consume 至 final UP/CANCEL。
- 加入 Debug-only `input.pick_surface` CPU timer scope，並在每個 ACTION_DOWN 將 owner、surface、pointer ID 與座標寫入 debug.log；這是低頻 gesture-start diagnostic，不是 frame profiler。
- 加入 core owner classification fixtures、surface gesture capture fixtures，並擴充 `scripts/check_android_env.sh` 的 source contract checks。

### Ownership and functional boundary

- CPU picker result 只在 ACTION_DOWN 擷取一次並保留；沒有用 pointer MOVE 重新 hit-test，故初始 surface 不會在同一段 gesture 中途被偷換。
- Background camera orbit／two-finger pan/roll/zoom 保留既有 portable state machine。Stocking ordinary/rise hit 會建立對應 patch，outer-skirt hit 會建立 weighted pins；MOVE 依 captured pointer 更新 drag target，不重新 pick。UP/CANCEL 釋放 target 並保留 hosiery patch 進入 release settling；固定 1/90 s CoreApp frame driver 維持 stocking contact/deposit 在 skirt solver 前的順序。
- Body／briefs／waistband／hem-facing 與 invalid pick 不會讓 camera 穿透。Touch 開始時 window 不存在或 viewport 無效也 fail-closed。
- ACTION_CANCEL、focus/pause/resume/stop、window init/resize/config/term/destroy 沿用 NativeActivity cancellation hook，現在也清除 captured hit。

### Verification and evidence

- 本輪修改了 core owner classifier、portable gesture state、Android input state/adapter、NativeActivity entry、兩個 host fixtures 與 environment checker。
- 尚未執行 GCC／Clang host runners、ASan／UBSan、Android NDK Debug/Release build、APK install 或 device touch test。這次工作環境無法解析 github.com，無 repository checkout；因此所有新增 source/tests 都仍待實際 compiler 驗證。
- 保存的 `tests/compile.log` source list 包含 `android_input.c`、`core_app.c`、`stocking.c`、`skirt.c` 與 `renderer_pick.c`，並有 arm64-v8a Debug package／ELF audit 輸出；該 log 未包含後續加入的 `renderer_scene.c`。
- `tests/debug.log` 有 CAMERA、STOCKING_DRAG、SKIRT_DRAG、BLOCKED owner 及 DRAG_END events；它能支持已記錄的 owner-event smoke，但不是本輪 inventory runtime test，也沒有 SESSION_END。

### Next gate

1. 在完整 checkout 執行 POSIX core/touch/jobs runners（GCC、Clang、ASan／UBSan），建立可重複 host regression 證據。
2. 使用 pinned NDK／SDK 重建 Debug／Release，確認目前 source graph 與 APK／ELF package checks。
3. 實機重驗背景／絲襪／外裙／blocker owner、pointer cancellation、body pose／solver 與 pause/resume；新 debug.log 必須由裝置產生。
4. 後續 Vulkan work 先完成 shader toolchain 與 ABI contract，再引入可見 geometry draw；input／solver integration 不代表已有 render output.


## 21. 2026-12-24 Stocking/skirt drag backend 與 CPU fixed-step frame integration

Implementation commit: ea610bb04847168fa7ccfd16d2b990bf1989bfda — https://github.com/einekuhmachtmuh/silk/commit/ea610bb04847168fa7ccfd16d2b990bf1989bfda

### Source changes

- src/core_app.h/.c：CoreApp 增加 ordinary/rise stocking patch、stocking drag、skirt pins、active owner 與 fixed-step accumulator。實作 captured-hit begin/update/end、release settling、跨 garment drag 前 park patch、固定 1/90 s substeps、stocking-contact-before-skirt solver order，以及每 display frame 一次 derived-data/dirty mesh update。Initialization 維持 temporary aggregate + borrowed rest-geometry pointer rebase。
- src/platform/android/android_input.h/.c：DOWN 成功建立對應 solver backend 才取得 drag owner；保存原 pointer ID；MOVE 依 ID 更新 target、不重 pick；原 pointer up 釋放 target，但 owner 保留到 final UP/CANCEL；CANCEL/lifecycle 清理 drag。
- src/platform/android/android_entry.c：新增 AChoreographer callback frame scheduling；以 monotonic frame timestamp 計算 display delta；pause/stop/focus/window transitions 停止或重啟排程並 reset accumulator。每 frame 推進 CPU solver/derived data；尚無 Vulkan draw/present。
- src/stocking.c/.h：Android/host-core-test 使用 Android Debug scope header，Windows 保留原 debug.h；公開 rise threshold 供 CoreApp ordinary/rise 分流。
- android/jni/Android.mk、scripts/test_android_core.sh、scripts/check_android_env.sh：納入 stocking.c 並增加 source/build contract checks。
- tests/android/android_core_app_test.c：加入普通 hosiery patch、drag target、fixed-step 半步累積、release settling、skirt pins、patch parking、solver/mesh flush 與 post-release settling fixtures。
- docs/android/IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md、本文同步更新階段狀態、owner/lifecycle/frame contract 與驗證界線。

### Functional boundary

- Stocking ordinary/rise patch 依既有 SILK_STOCKING_RISE_THRESHOLD_Y 選擇；外裙只接受可見 outer-skirt surface。Waistband、hem-facing、body、skin、saddle 與 briefs 仍為 blocker。
- Stocking release 後 patch 保留以繼續 solver settling；新的外裙 drag 開始前 park 舊 patch。Skirt release 會釋放 weighted pins，之後 solver 自然回復。
- Choreographer callback 目前只執行 CPU simulation 和 derived-data flush，不提交 Vulkan scene rendering；畫面仍可保持原本正常黑畫面。未建立 shader/pipeline、GPU mesh upload 或 material passes。

### Verification and evidence

- 當前執行環境沒有 repository checkout／NDK／SDK／adb，故沒有在本環境執行 GCC／Clang host tests、ASan／UBSan、Debug/Release NDK build、APK install 或實機 drag test。新增 fixtures 仍未執行，不能標示 PASS。
- 保存的 `tests/compile.log` 包含 `body_pose.c`、`android_input.c`、`core_app.c`、`stocking.c`、`skirt.c` 等 source 與 arm64-v8a Debug package/ELF evidence；它沒有後續加入的 `renderer_scene.c`。`tests/debug.log` 有 scene startup、Vulkan smoke/resize、owner/drag events，但無 SESSION_END 或 scene draw evidence。
- 兩份 user evidence logs 均未由本輪修改；既有 log 只能證明其實際記錄的 snapshot/事件，不能代替新增 renderer inventory 的 compile/runtime proof.

### Next gate

1. 在完整 checkout 執行 core/jobs/touch host suites（GCC、Clang、ASan／UBSan），確認 solver 與 input regressions。
2. 重建 pinned NDK Debug／Release，確認 `body_pose.c` 及目前 renderer source graph 均成功編譯，完成 APK／ELF audit。
3. 在實機重驗 drag target、ordinary/rise patch、skirt pins、release settling、body pose/reflex/swing 與 lifecycle；由裝置產生新的 debug.log。
4. Renderer 仍須先完成 ABI/shader gates、GPU upload、draw pass 與 profiling；不可把 CPU frame update 當成畫面已恢復.

## 22. 2026-12-24 Bilateral body pose／reflex／swing integration

Implementation commit: e523015cc6ac2625e853a55c7845c34edd6d63ae — https://github.com/einekuhmachtmuh/silk/commit/e523015cc6ac2625e853a55c7845c34edd6d63ae

### Source changes

- `src/core_app.h/.c`：CoreApp 增加 `SilkBodyPose`、`SilkBodySwing` 與 visible animation clock；初始化時從完成的 CPU scene 建立 pose owner，失敗路徑與 teardown 在 scene destruction 前釋放 pose state。
- Display-frame path 依 clamped display delta 推進 reflex，並在 fixed substeps 前呼叫 bilateral pose transaction。該 transaction 更新雙側 leg skin／hosiery、rise anchors/normals、rest wale、bounds 與 radial colliders；active ordinary/rise patch 的 displacement 和 cached rest frame 依 body_pose.c 的契約保留／rebase。
- 每個 1/90 s substep 在 stocking solver 前更新 body swing/tension；所有 substeps 完成後再計算 body transform。既有 stocking/contact/skirt solver 次序沒有互換。
- `android/jni/Android.mk` 與 `scripts/test_android_core.sh` 增加 `body_pose.c`；`scripts/check_android_env.sh` 加入 source graph 與 CoreApp integration assertions。
- `tests/android/android_core_app_test.c` 增加 held/released body-swing response、reflex bilateral balance 與 pose/collider transaction fixtures。

### Functional boundary

- 此次接入的是既有 legacy pose/reflex/swing heuristic，不是新建人體力學、絲襪 constitutive model 或光學模型；120D 與 elastic 設定的物理解釋仍依 hosiery roadmap。
- Display-clock reflex 在每個 display frame 更新；swing 僅在固定 1/90 s substep 更新。Resume/frame-clock reset 不會把背景時間灌入 animation 或 physics。
- Body transform 會在 substeps 後發布，供後續 picking／rendering 使用。仍沒有 Vulkan scene pipeline、dynamic mesh upload 或 garment draw pass。

### Verification and evidence

- Source commit 已推送至 `native-armv8-dev`。本次執行環境有系統 GCC／Clang，但沒有 repository checkout；對 github.com 的本機 Git 連線因 DNS resolution failure 無法取得 checkout。因此沒有執行 host test runner、GCC／Clang compile 或 sanitizer tests。NDK／SDK／Build-Tools／adb 不存在於本次執行環境，也沒有在此重新 build／install／launch。
- `tests/compile.log` 的 arm64-v8a Debug compile source list 明確包含 `body_pose.c`、`android_input.c`、`core_app.c` 及既有 CPU simulation modules，並有 shared-library link/install、APK alignment、v3 signature、ELF/package audit 成功輸出。這是保存 snapshot 的 build evidence；不含後續新增的 `renderer_scene.c`，也沒有 Release build evidence。
- `tests/debug.log` 有實機 scene startup、Vulkan clear/present/resize、stocking/skirt owner event 與 drag end；最後事件是 `APP_CMD_STOP`，沒有 `SESSION_END status=normal`。它不包含 body-pose-specific runtime assertion 或可視 garment draw，不能聲稱 body pose 的實機視覺驗收。
- `tests/compile.log`、`tests/debug.log` 均未修改；本次 host fixtures 尚未執行，不能標示 PASS。

### Next gate

1. 在實際 checkout 執行 `bash scripts/test_android_core.sh`（GCC、Clang、ASan／UBSan），並重跑 jobs/touch suites；確認新增 inventory regression assertions 通過。
2. 使用 pinned NDK 30.0.16248370、SDK Platform 31、Build-Tools 37.0.0 重建 Debug／Release；確認 `body_pose.c` 與 `renderer_scene.c` 均出現在 arm64-v8a compile source list，完成 APK／ELF audit。
3. 安裝新 APK，實機重驗 lifecycle、input-owner、body pose／solver；本輪尚未接入 renderer draw，因此畫面仍應維持現有 clear-only 行為。
4. 後續先完成 reproducible GLSL/SPIR-V toolchain 與 C/GLSL/SPIR-V ABI manifest，再做 static/dynamic buffer upload、frame-slot synchronization、可見 geometry pass 及同批 CPU/GPU profiling。


## 23. CPU renderer scene geometry inventory（2026-12-24）

### Source integration

- 新增 `src/renderer_scene.h/.c`：固定 11 個 mesh roles 的 non-owning `SilkRendererSceneGeometry`。涵蓋 torso yoke／abdomen、bilateral leg skin、pelvic saddle、briefs、skirt outer／hem-facing／waistband 與 bilateral hosiery。
- 每個 view 保留 position／normal／UV／index streams、counts、bounds、side、material key、vertex-layout key；abdomen 額外保留 `height_above_band`，hosiery 保留 rest positions／normals、rest wale、stretch。
- Leg skin、skirt outer／hem-facing、hosiery 標示 dynamic streams／bounds；hosiery 標示 transparent、double-sided、depth-write-disabled。Inventory order 不是 draw order，也未實作 far/near 或 back/front passes。
- Builder 採 temporary + commit；輸入無效時不覆蓋既有 output。Inventory 不擁有、不複製、不釋放來源 arrays；dirty skirt flush 可能重新建立 hem-facing mesh，因此未來每次 draw preparation 必須在 derived-data flush 後重新取得 views。
- `android/jni/Android.mk` 與 `scripts/test_android_core.sh` 已加入 `renderer_scene.c`；`scripts/check_android_env.sh` 加入 source／build／test graph assertions；`tests/android/android_core_app_test.c` 加入 mesh mapping、stream ownership、side／flags 與 fail-atomic assertions。

### 已保存的 build/device evidence（更正）

- `tests/compile.log` 目前為 105 lines，記錄 Windows/MSYS2 host、NDK 30.0.16248370、SDK Platform 31、Build-Tools 37.0.0。arm64-v8a Debug compile list **包含 `renderer_scene.c`**；後續有 shared-library link/install、APK ZIP alignment、apksigner v3 signature verification、package 與 ELF dynamic-section checks。此 log 不證明 Release build。
- `tests/debug.log` 目前為 135 lines，時間為 UTC 2026-12-24T15:54:17Z，裝置為 Xiaomi 22041219NY／Android 12 API 31／AArch64／Mali-G57 MC2，GPU driver 對應 Vulkan 1.1.177。Log 記錄 CPU scene initialization/validation、NativeActivity resume、Vulkan surface/swapchain smoke 與 resize recreation、CAMERA／STOCKING_DRAG／SKIRT_DRAG owner events，以及 pause／focus loss／window termination；最後有 `APP_CMD_DESTROY` 與 `SESSION_END status=normal reason=activity-destroyed`。
- 上述 log 確認 renderer inventory source 已納入所保存的 Debug compile/package snapshot，且一個裝置 session 正常結束。它們沒有 scene geometry draw、Vulkan material pipeline 或可視衣料變形證據。
- 本節未修改 `tests/compile.log`、`tests/debug.log`，亦未修改 `silk.html`、legacy reference、HLSL 或 Windows D3D11 source。

### Renderer boundary

沒有 shader／SPIR-V、GPU buffers、Vulkan graphics pipeline、draw command 或持續 render loop。CPU fixed-step callback 仍不呼叫 Vulkan draw/present；黑畫面仍由 clear-only smoke 解釋。

## 24. Vulkan GLSL toolchain 與 scene ABI v1（2026-12-25）

### Source changes

- 新增 `shaders/vulkan/scene.vert`、`scene.frag`：最小 directional-lit vertex/fragment ABI probe，使用 location 0/1 position／normal、set 0 binding 0 std140 frame UBO、fragment push constants。
- 新增 `src/renderer/vulkan/scene_abi.h/.c`：C11 static assertions 固定 interleaved vertex 24 bytes、frame UBO 160 bytes 與 material push constants 32 bytes；明確標示 row-major camera MVP 必須轉置後再寫入 column-major UBO。
- 新增 `scripts/build_vulkan_shaders.sh`：依 pinned NDK revision 與 host 選擇 shader-tools；以 Vulkan 1.1 target compile，要求 SPIR-V 1.3；執行 `spirv-val`，保留完整工具版本輸出供 manifest 正規化。
- 新增 `scripts/check_vulkan_shader_abi.py`：解析 SPIR-V binary instruction/decorations，核對 entry points、stage IO locations、descriptor binding、uniform block offsets/matrix layout 與 push-constant offsets，輸出 toolchain/source/binary hash manifest。
- `scripts/build.sh` 將生成 SPIR-V 放在 build directory，stage 至 APK `assets/shaders/`；拒絕與現有 curated runtime assets 衝突。
- `scripts/check_android_env.sh` 加入 NDK glslc／spirv-val、Python 3、shader source/script、ABI source graph checks；`android/jni/Android.mk` 編譯 `scene_abi.c`。
- 更新 `android/ASSETS.md`、`docs/android/BUILD_ENVIRONMENT.md`、`IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md` 與本文件；更正前一節過時的 logs 描述。

### ABI contract

- Vertex: stride 24, location 0 position vec3 offset 0, location 1 normal vec3 offset 12。
- Frame UBO: set 0/binding 0, std140, size 160, mat4 offsets 0/64 and vec4 offsets 128/144; matrices column-major, matrix stride 16。
- Fragment push constants: std430, two vec4 offsets 0/16, total size 32。
- CPU geometry streams remain authoritative SoA arrays; future preparation must pack into explicit vertex ABI rather than casting borrowed scene pointers.

### Verification boundary

- `tests/compile.log` 目前包含 NDK 30.0.16248370／SDK Platform 31／Build-Tools 37.0.0 的 arm64-v8a Debug compile/link、`scene_abi.c`、Vulkan 1.1 GLSL→SPIR-V 1.3 build/reflection、APK 中兩個 shader assets、ZIP alignment、v3 signature 與 package/ELF checks；這份 log 仍早於本節後續的 runtime loader source。
- `tests/debug.log` 為 2026-12-25T01:27:14Z 的 Xiaomi 22041219NY／Android 12／Mali-G57 MC2 session，記錄 Vulkan 1.1.177、CPU scene initialization、surface/swapchain 與 resize smoke 成功、CAMERA／STOCKING_DRAG input events，以及正常 `SESSION_END`。沒有 shader-module 或 scene-draw evidence。
- 上述 logs 僅證明其實際記錄的舊 snapshot 與事件；未執行本輪新增 loader 的 host/NDK build、APK packaging 或實機測試。這個工作環境沒有 repository checkout、Android NDK／SDK／Build-Tools 或 adb；兩份 user evidence logs 未修改。
- 當時 shader pair 尚未載入；本節第 25 節記錄其後新增的 runtime loader，仍沒有 descriptor/pipeline、GPU buffer、draw/present 或可見 scene。黑畫面仍是預期結果。

### Next gate

1. 在 pinned MSYS2 UCRT64／NDK 環境執行 `bash scripts/check_android_env.sh --build` 與 `bash scripts/build.sh debug`，確認新增 `scene_shader_modules.c`、AAssetManager/Vulkan headers 與 APK asset lookup 整合可編譯並成功封裝。
2. 以同一工具鏈執行 Release build，確認 loader 不引入 Debug-only dependencies。
3. 將新 Debug APK 安裝至實機，核對兩個 `vkCreateShaderModule` 成功事件、surface resize recreation、pause/resume 與正常結束；由裝置產生新的 `debug.log`。
4. 下一階段建立 descriptor/pipeline layouts、經 ABI pack 的 GPU geometry buffers 及明確 frame/resource synchronization；首次 frame preparation/draw 必須同批加入 bounded CPU scopes 與 fence-protected GPU timestamp ring。

## 25. Android AAssetManager SPIR-V runtime loader（2026-12-25）

Implementation commit: e6899a8c9e9e251dee40d8e0a1a7a2df6152fd79 — https://github.com/einekuhmachtmuh/silk/commit/e6899a8c9e9e251dee40d8e0a1a7a2df6152fd79

### Source changes

- 新增 `src/renderer/vulkan/scene_shader_modules.h/.c`，將 APK `assets/shaders/scene.vert.spv`、`scene.frag.spv` 讀取與 `VkShaderModule` 建立獨立封裝。
- Loader 使用 `AAssetManager_open`／`AAsset_getLength64`／`AAsset_read`；拒絕空檔、非 4-byte alignment、超過 16 MiB、錯誤 SPIR-V magic/version、零 ID bound 或非零 schema word。此 runtime header guard 不替代 build-time `spirv-val` 與 binary ABI reflection。
- Vertex module 先建立；fragment module 建立失敗會立即銷毀暫存 vertex module，避免部分成功洩漏。成功後將兩個 device-owned handles 交給 `SilkAndroidVulkanSmoke`，並在 `vkDestroyDevice` 前銷毀；CPU bytes 在 `vkCreateShaderModule` 後釋放。
- `android_vulkan_smoke_create()` 新增 `AAssetManager` 參數；NativeActivity 從 `app->activity->assetManager` 傳入，bounded swapchain retry 同樣傳遞 manager。Device rebuild 時重新讀取 SPIR-V 並建立新 modules。
- `android/jni/Android.mk` 納入新 C source；`scripts/check_android_env.sh` 加入 loader source、Android.mk、AAssetManager 與 `vkCreateShaderModule` integration checks。
- 更新 `android/ASSETS.md`、`IMPLEMENT_DETAIL.md`、`IMPLEMENT_PLAN.md`、`BUILD_ENVIRONMENT.md` 與本文件；未修改 `tests/compile.log`、`tests/debug.log`、`silk.html`、legacy reference、HLSL 或 Windows D3D11 source。

### Scope boundary

- 這一步只建立兩個 `VkShaderModule`。沒有 `VkDescriptorSetLayout`／descriptor sets、`VkPipelineLayout`、graphics pipeline、vertex/index GPU buffers、draw commands、per-frame renderer 或 visible scene。
- `vkCreateShaderModule` 成功不等於 shader 已完成 pipeline compilation/link validation；pipeline creation 與 shader interface validation 仍待實作。
- 既有 one-shot clear/present smoke 保持不變；frame callback 仍只更新 CPU simulation，黑畫面仍為預期狀態。

### Verification

- 已對 source call graph 作靜態串接：NativeActivity asset manager → smoke API → retry path → asset loader → `vkCreateShaderModule`；device teardown → module destroy → device destroy。
- 已檢查 partial creation failure cleanup、asset length/read bounds、SPIR-V word alignment/header checks，以及 `Android.mk`／static environment checker integration。
- 本工作執行環境沒有 repository checkout、Android NDK／SDK／Build-Tools 或 adb，故未執行 shell/static checker、GCC/Clang、NDK Debug／Release build、APK packaging、install/launch 或實機測試。既有 `tests/compile.log` 與 `tests/debug.log` 是上一版程式碼的證據，不能當作本輪 loader 通過的證明；兩份 logs 未修改。
- `tests/compile.log` 與 `tests/debug.log` 的既有內容可分別證明上一版 shader ABI/SPIR-V APK packaging，以及 Xiaomi Android 12 的 surface/swapchain/resize smoke 正常完成；不能推導本輪兩個 `VkShaderModule` 已在實機成功建立。

### Next gate

1. 在 pinned NDK／SDK 環境執行 `bash scripts/check_android_env.sh --build` 與 `bash scripts/build.sh debug`，確認新增 source 無 warning/error，且 APK 仍包含兩個 SPIR-V entries。
2. 重新安裝 Debug APK，確認 logcat 有 vertex/fragment `VkShaderModule` 建立訊息，且 surface resize、pause/resume、shutdown cleanup 正常。
3. 再建立 descriptor/pipeline layouts；之後才 pack/upload static scene vertex/index data。第一個 frame-preparation/draw commit 必須同批加入 Debug CPU scopes 與 GPU timestamp ring。


## 26. Vulkan scene ABI graphics pipeline initialization（2026-12-25）

Implementation source commit: [61ce40eb59f69555abbf50af78190392cc01a248](https://github.com/einekuhmachtmuh/silk/commit/61ce40eb59f69555abbf50af78190392cc01a248)

### Source changes

- 新增 `src/renderer/vulkan/scene_graphics_pipeline.c/.h`，依既有兩個 shader modules、v1 pipeline layout 與 swapchain render pass 建立一個 `VkPipeline`。
- Vertex ABI 與 `scene_abi.h` 一致：binding 0 stride 24 bytes；location 0/1 均為 `VK_FORMAT_R32G32B32_SFLOAT`，offset 由 `offsetof(SilkVkSceneVertex, position/normal)` 取得。建立前 query device vertex-input limits 與該 format 的 vertex-buffer feature。
- Fixed-function state 僅作 ABI probe：triangle list、fill/no cull、single sample、無 depth attachment 的 depth test/write disabled、blend disabled、dynamic viewport/scissor。不是透明 HOSIERY 或最終材質 pipeline。
- `android_vulkan_smoke.c` 在 swapchain render pass 建立後創建 pipeline；teardown 在 pipeline layout、shader modules 與 render pass 前銷毀。bounded full-device recreation 會重新建置。
- 更新 Android.mk source graph、environment checker、BUILD_ENVIRONMENT、IMPLEMENT_PLAN、IMPLEMENT_DETAIL 與本文件。當時 O3 仍在 Android.mk 的 `LOCAL_CFLAGS`；後續 §27 已將其移至 Application.mk `APP_CONLYFLAGS`，本節僅保留該歷史版本紀錄。

### Optimization level assessment

- NDK 官方 `ndk-build` 文件明載：`NDK_DEBUG=1` 編譯 mode default 為 `-O0`；`NDK_DEBUG=0` 的 mode default 為 `-O2`。這些是未加入 project-level optimization override 時的預設值。
- 本節當時採用 Android.mk 的 `LOCAL_CFLAGS += -O3`；本輪依官方 Android.mk 建議，改為 Application.mk 的 `APP_CONLYFLAGS += -O3`。NDK r30 `definitions.mk` 的 C compile flag order 證實 `NDK_APP_CONLYFLAGS` 在 `TARGET_CFLAGS` 之後、`LOCAL_CFLAGS`／`LOCAL_CONLYFLAGS` 之前；本專案沒有在後兩者追加 optimization level，因此 O3 保留為最終 C optimization selection。
- 既有 `tests/compile.log` 沒有 `V=1` 的完整 Clang command line；因此不能從該 log 實證歷史 build 的最終 compiler invocation。下一次以 `SILK_NDK_VERBOSE=1` 執行 Debug／Release builds，核對每個 C compile command 最後的 `-O` option。未修改或補寫舊 log。

### Verification boundary

- 已檢查 source integration、render-pass/pipeline creation order、teardown order、vertex ABI、device format/limit query、Android.mk 與 static environment checker wiring。
- 本執行環境沒有 repository checkout、NDK／SDK／Build-Tools、shell runner 或 adb；未執行 checker、NDK Debug／Release build、APK packaging、install/launch 或 Android runtime pipeline test。
- `tests/compile.log`（132 lines）包含 runtime shader loader，但不包含 `scene_pipeline_layout.c` 或本節 graphics-pipeline source；`tests/debug.log`（2026-12-25T01:43:32Z）只驗證其實際記錄的舊版 surface/swapchain/resize/session events。兩者均不證明本輪 pipeline 建立成功，也未修改兩份 logs。
- Pipeline source 建立只會使 device 在初始化期建立 graphics-pipeline object；command buffer 仍只 clear/present，沒有 pipeline bind、descriptor set、vertex/index GPU buffers、draw call 或可見 scene。黑畫面仍是預期輸出。

### Next gate

1. 在 pinned MSYS2 UCRT64／NDK 30.0.16248370／SDK Platform 31 環境執行 `bash scripts/check_android_env.sh --build`，再以 `SILK_NDK_VERBOSE=1 bash scripts/build.sh debug` 和 Release build 核對 Clang command line 最後的 optimization option。
2. 安裝新 Debug APK，確認 runtime log 出現 scene ABI graphics-pipeline creation success，並重驗 surface resize、pause/resume 與正常 teardown；使用者須手動以裝置 log 取代 `tests/debug.log`。
3. 下一個 source slice 才進行 CPU SoA → `SilkVkSceneVertex` packing、static index/vertex staging upload、descriptor pool/set 與 UBO allocation/alignment；開始 frame preparation/draw 時必須同批加入 bounded Debug CPU scopes 與 fence-protected GPU timestamp query ring。

## 27. NDK C optimization policy relocation（2026-12-25）

### Decision and source changes

- 保留 Debug／Release 的 C `-O3`，但從 `android/jni/Android.mk` 移除 `LOCAL_CFLAGS += -O3`；改在 `android/jni/Application.mk` 設定 `APP_CONLYFLAGS += -O3`。
- `APP_CONLYFLAGS` 是 NDK 的 project-wide C-only flag，不影響 C++ compilation。NDK r30 的 `setup-app.mk` 會把 `NDK_APP_VARS` 中的 `APP_*` 設定映射為 `NDK_APP_*`；`definitions.mk` 將 `APP_CONLYFLAGS` 列入該清單，並把 `NDK_APP_CONLYFLAGS` 放在 `TARGET_CFLAGS` 之後、`LOCAL_CFLAGS`／`LOCAL_CONLYFLAGS` 之前。本專案沒有後置的 module optimization override，所以 C compile 的 mode default 由 APP_CONLYFLAGS 的 O3 覆蓋。
- 保留 `NDK_DEBUG=1`／`0` 與 Manifest debuggable state：Debug／Release selection、symbols 與 debuggability 不靠 `-O0`／`-O2` 文字硬編碼；`APP_OPTIM` 不設定，避免把兩種 mode 合併。
- `scripts/build.sh` 的 build config 現在記錄 `NDK_C_OPTIMIZATION=-O3` 及 `NDK_C_OPTIMIZATION_SOURCE=Application.mk:APP_CONLYFLAGS`；verbose mode 仍可輸出實際 compiler commands。
- `scripts/check_android_env.sh` 改為要求 Application.mk 明確設定 C-only O3、禁止硬編 `APP_OPTIM`，並移除 Android.mk 註解後才掃描是否殘留 module-level optimization flags；不再以整份檔案的註解字串誤判。
- 未修改 `tests/compile.log`、`tests/debug.log`；兩份既有證據均早於本輪設定搬移，不能當成新 flag ordering 的實際 compiler／device proof。

### Official documentation and exact source text

Android Developers, **Android.mk** — https://developer.android.com/ndk/guides/android_mk.html

> “Try not to change the optimization/debugging level in your `Android.mk` file. The build system can handle this setting automatically for you, using the relevant information in the `Application.mk` file. Doing it this way allows the build system to generate useful data files used during debugging.”

翻譯：盡量不要在 `Android.mk` 檔案中變更最佳化／除錯等級。Build system 可以依據 `Application.mk` 中的相關資訊自動處理這項設定；這樣做能讓 build system 產生除錯時有用的資料檔案。

Android Developers, **Application.mk** — https://developer.android.com/ndk/guides/application_mk

> “Flags to be passed for all C compiles in the project. These flags will not be used for C++ code.”

翻譯：這些旗標會傳給專案中所有 C compilation，但不會用於 C++ 程式碼。

The same official page defines `APP_OPTIM` as either `release` or `debug`; it is not a numeric optimization-level setting. The **The ndk-build script** page documents the unmodified NDK mode defaults: `NDK_DEBUG=1` compiles with `-O0`, while `NDK_DEBUG=0` compiles with `-O2`.

Android Developers, **The ndk-build script** — https://developer.android.com/ndk/guides/ndk-build

> “Note: `NDK_DEBUG=0` is the equivalent of `APP_OPTIM=release`, and compiles with `-O2`. `NDK_DEBUG=1` is the equivalent of `APP_OPTIM=debug` in `Application.mk`, and compiles with `-O0`.”

翻譯：`NDK_DEBUG=0` 等同於 `APP_OPTIM=release`，並以 `-O2` 編譯。`NDK_DEBUG=1` 等同於 `Application.mk` 的 `APP_OPTIM=debug`，並以 `-O0` 編譯。

NDK r30 source, **build/core/definitions.mk** — https://android.googlesource.com/toolchain/prebuilts/ndk/r30/+/refs/heads/androidx-lifecycle-release/build/core/definitions.mk

The `ev-compile-c-source` template composes flags in this order: `GLOBAL_CFLAGS`, `TARGET_CFLAGS`, per-source target flags, include flags, `NDK_APP_CFLAGS`, `NDK_APP_CONLYFLAGS`, `LOCAL_CFLAGS`, then `LOCAL_CONLYFLAGS`. This source-level order is the basis for moving O3 to the C-only Application.mk setting while ensuring Android.mk adds no later optimization override.

### Verification boundary

- Static content inspection confirms the intended Application.mk flag, removes the module-level O3 setting, and updates the checker and build metadata.
- A local shell/NDK run is unavailable in this execution environment: no repository checkout, Android NDK, SDK/Build-Tools or adb is mounted. The checker, Debug/Release builds, APK packaging, installation and device test were not executed.
- The previous `tests/compile.log` is a 132-line Debug build/package log without `V=1` compiler invocations; the previous `tests/debug.log` is the 2026-12-25T01:43:32Z Xiaomi Android 12 / Mali-G57 MC2 session. Neither validates this source change. Both logs remain untouched.

### Next verification

Run `bash scripts/check_android_env.sh --build`, then Debug and Release builds with `SILK_NDK_VERBOSE=1`; inspect the final `-O` option on each C compiler command and confirm it is `-O3`. Install the resulting Debug APK and generate a fresh device log after runtime verification.

## 28. CPU scene geometry packing into Vulkan ABI v1（2026-12-25）

> Historical ABI-v1 milestone; §47 supersedes the current vertex-payload description with ABI-v2. The ownership and mesh-local index-range rules below remain valid.

### Source changes

- 新增 src/renderer/vulkan/scene_geometry_pack.c/.h，把 11-mesh non-owning CPU inventory 明確複製成 SilkVkSceneVertex 的 position/normal interleaved ABI；沒有將 SoA pointer cast 成 vertex struct。
- 將各 mesh 的 index stream 串接至單一 CPU-owned index array，但保留 local indices；每個 range 記錄 first_index 與 signed vertex_offset，並保留 mesh role/material/layout/side/bounds/flags。Vulkan indexed draw 可用對應的 firstIndex/vertexOffset 語意消費這些 ranges。
- 建立前檢查 source inventory、signed/unsigned draw limits、allocation-size overflow；packing 時驗證所有 consumed position/normal 元件均 finite、每個 local index 均在其 mesh vertex range 內。以 temporary owner 建構，驗證完成才發布；失敗釋放暫存並保持 destination 不變。
- android/jni/Android.mk 與 scripts/test_android_core.sh 納入新 source；scripts/check_android_env.sh 檢查 source graph/test wiring；portable host fixture 加入 ABI mapping、mesh range、index bound、non-finite data、failure atomicity 與 destroy checks。
- Implementation source commit: c91056d990d407e2ce7928e3f66842e84a674950. 更新 Plan、Detail 與本狀態文件。沒有修改 silk.html、legacy reference、Windows D3D11 source 或兩份 user evidence logs。

### Scope and ownership

- Packer 只讀取當前 inventory，產生獨立擁有的 CPU snapshot；它不建立 Vulkan buffer/device memory，不配置 descriptor，不提交 command buffer，也沒有連接 Android frame callback。
- UV、abdomen height、hosiery rest/wale/stretch 等非 ABI-v1 attributes 仍保留在 authoritative CPU scene，沒有被刪除或丟棄；未來材質/透明 pipeline 必須依明確 ABI extension 再映射。
- 必須在 CoreApp derived-data flush 後建立 inventory/packed snapshot。對 skirt hem-facing allocation replacement 等操作不可沿用舊 inventory；對 dynamic streams，每次 relevant CPU update 後必須重新 pack 才能供後續 upload。

### Existing Debug build / device evidence

- tests/compile.log 記錄 Windows host、NDK 30.0.16248370、SDK Platform 31、Build-Tools 37.0.0、JDK 17.0.12 與 arm64-v8a；build script 記錄 C optimization 設定為 -O3 via Application.mk APP_CONLYFLAGS。
- 同一 log 記錄 SPIR-V 1.3 ABI validation、libsilk_android.so、scene.vert.spv/scene.frag.spv、APK ZIP alignment、APK Signature Scheme v3 與 ELF dynamic section checks 成功。
- tests/debug.log timestamp 為 2026-12-25T03:13:21Z；記錄 Xiaomi 22041219NY / Android 12 / AArch64 / Mali-G57 MC2、Vulkan 1.1.177、surface/swapchain 建立與 resize recreation、camera/stocking/skirt input-owner events，以及 SESSION_END status=normal。使用者回報該 APK 已安裝並在實機正常啟動，畫面為預期 clear-only 黑畫面。
- 這兩份 log 均早於本次 packing source commit；不代表新 packer 已被編譯或在手機上執行。compile.log 沒有 V=1 Clang command lines，因此可以確認建置設定和 package success，但不能從該 log 直接核實每個 C translation unit 最後實際生效的 -O flag。Release build 也沒有 evidence。

### Verification boundary

- 本次透過 GitHub source API 完成 source change、Android.mk/test/checker wiring 與文件更新；目前執行環境沒有本地 checkout、Android NDK/SDK、MSYS2 shell 或 adb。
- 新增 host tests、environment checker 與 NDK source graph尚未實際執行；沒有把本次 source commit 標示為 compile/test PASS。tests/compile.log 與 tests/debug.log 沒有修改。
- O3 設定仍為 Application.mk: APP_CONLYFLAGS += -O3；要核實實際 compiler 命令，下一次 build 必須保留 V=1 output 並逐一檢查每個 C compile invocation 的最終有效 optimization flag。

### Next gate

1. 執行 bash scripts/test_android_core.sh，再以 SILK_TEST_SANITIZERS=1 bash scripts/test_android_core.sh 執行 ASan/UBSan fixtures。
2. 使用 pinned NDK/SDK 執行 bash scripts/check_android_env.sh --build 及 SILK_NDK_VERBOSE=1 bash scripts/build.sh debug；確認新 source 進入 arm64-v8a target，並檢查各 C compiler command 的最終 optimization level 為 -O3。
3. 新 APK 安裝至實機後，保存新的 device log。下一階段再設計 static staging upload 與 frame-slot-fenced dynamic ranges，處理 transfer-to-vertex/index barriers、UBO alignment、descriptor lifetime 與 bounded Debug CPU/GPU profiling；不得把 CPU packing 測試等同於 GPU draw 或可視驗收。

## 29. 2026-12-25 Vulkan bootstrap scene GPU buffer upload

### Implementation

- Added src/renderer/vulkan/scene_gpu_geometry.c/.h: a device-lifetime combined vertex/index buffer owner for the ABI-v1 packed snapshot. It queries buffer memory requirements and memory properties, requires a compatible HOST_VISIBLE type, prefers HOST_COHERENT and DEVICE_LOCAL, maps/copies the packed streams, and flushes the full mapped allocation when memory is non-coherent.
- Wired the resource into android_vulkan_smoke.c. The smoke now receives the current non-owning 11-mesh inventory, packs it, uploads the snapshot after Vulkan device creation, frees the temporary CPU pack, and destroys the GPU buffer before device destruction.
- android_entry.c rebuilds the renderer inventory from the authoritative SilkCoreApp.scene on each surface recreation. The inventory and its borrowed pointers are consumed synchronously; they are not retained.
- The GPU owner also retains the complete 11-entry per-mesh draw-range table, including first-index/vertex-offset and material/side/render flags; it does not borrow the temporary CPU pack.
- Added Android.mk source inclusion and environment-checker assertions for the module, memory selection/flush contract and creation/destruction wiring.
- This is an initialization upload smoke only. There is no transfer queue submission, buffer barrier, descriptor set, UBO, pipeline binding, draw call or frame-loop geometry update. CPU simulation continues changing authoritative geometry, so the uploaded snapshot is not a live render representation. The screen remains clear-only/black by design.

### Existing saved evidence: correction to previous report

- tests/compile.log is 142 lines and includes renderer_scene.c, scene_pipeline_layout.c, scene_graphics_pipeline.c and scene_geometry_pack.c in its NDK compile list. It therefore does NOT predate the CPU packer or the initial pipeline/layout sources, contrary to the previous docs/LAST_WORK_REPORT.md wording. It does not include the new scene_gpu_geometry.c, so it cannot verify this upload module.
- The compile log records Windows host, NDK 30.0.16248370, Android SDK Platform 31, Build-Tools 37.0.0, JDK 17.0.12, arm64-v8a, SPIR-V 1.3 ABI validation, native library packaging, ZIP alignment, v3 APK signature and ELF dynamic-section checks. It states -O3 via Application.mk:APP_CONLYFLAGS, but contains no verbose per-translation-unit Clang command lines. It is not proof of the final effective optimization flag for each C compilation.
- tests/debug.log timestamp is 2026-12-25T03:33:34Z, not 03:13:21Z as the previous report stated. Its header says the Vulkan probe was physical-device diagnostics only and had no surface/swapchain, but subsequent events explicitly record surface/swapchain creation and resize recreation. This internal header/event contradiction is preserved as-is; the log is not edited and the header is not treated as authoritative over its later event records.
- The same debug log records Xiaomi 22041219NY / Android 12 / AArch64 / Mali-G57 MC2 / Vulkan 1.1.177, input-owner events, and SESSION_END status=normal. It contains no scene GPU upload or draw evidence. The user's report that the preceding APK launches to the expected clear-only black screen is consistent with the source's no-draw path, but is not evidence for this new upload source.
- These corrections supersede stale statements in earlier status/report sections where they conflict with the actual saved log contents. The original logs remain unchanged.

### Verification boundary

- Source and documentation changes were made through GitHub's repository API. This environment has no local checkout, Android NDK/SDK, MSYS2 shell or adb; the host runners, sanitizers, environment checker, Debug/Release builds, APK installation and physical-device upload test were not run.
- The new source is not marked build/test/device PASS. Static call-site and ownership wiring were inspected. tests/compile.log and tests/debug.log were not modified.

### Next gate

1. Run bash scripts/check_android_env.sh --build, bash scripts/test_android_core.sh, and SILK_TEST_SANITIZERS=1 bash scripts/test_android_core.sh in the pinned host environment.
2. Run SILK_NDK_VERBOSE=1 bash scripts/build.sh debug; verify the new scene_gpu_geometry.c translation unit and inspect effective C flags. Then run a Release build separately.
3. Install the new Debug APK and verify a fresh device log contains the SilkVkSceneGpuGeometry upload record, followed by normal surface resize/teardown. Keep the black-screen result as expected until descriptors, per-frame dynamic geometry, draw commands and material passes are implemented.
4. The next rendering slice must solve dynamic geometry ownership/fence reuse, descriptor pool/set and UBO alignment, actual per-frame rendering, and same-change bounded Debug CPU scopes plus GPU timestamp query-ring profiling. It must preserve the transparent HOSIERY per-leg far/near and back/front pass contract.

## 30. MSYS2 UCRT64 host-test build: Android jobs CPU-count query compatibility（2026-12-25）

### Root cause

- The user-reported failure is from compiling `src/platform/android/android_jobs.c` as a host regression fixture under MSYS2 UCRT64. The failing expression is `sysconf(_SC_NPROCESSORS_ONLN)`.
- `scripts/test_android_core.sh` already passes `-D_POSIX_C_SOURCE=200809L`; therefore the failure is not fixed by adding the POSIX feature-test macro. The UCRT64 Windows CRT/toolchain does not declare the POSIX `sysconf` API used by the Android/Bionic implementation.
- The saved branch `tests/compile.log` was read in full: its 142 lines describe a previous Android NDK arm64-v8a build/package, including successful compilation of `android_jobs.c`; it is not the failing host regression command. The saved `tests/debug.log` was also read in full and is unrelated to this compile-time host issue.
- Legacy source audit §8.3 records that `silk.html` runs its simulation on the JavaScript main thread and has no Web Worker; the native worker pool is a native-side mechanism for independent CPU work. No legacy simulation order or numerical algorithm needs changing for this host-compile fix.

### Source and build-system changes

- `src/platform/android/android_jobs.c`: guard both the `unistd.h` include and online-CPU `sysconf` sizing code with `#if !defined(_WIN32)`. Android/Bionic and Linux retain the query and subtract the two app/Game and Render owner slots. Windows/UCRT host builds leave an implicit `worker_count=0` unchanged, selecting the existing caller-thread serial fallback; no Win32 API was added to the Android backend.
- Explicit worker counts remain unchanged. The Android NativeActivity entry currently calls `silk_jobs_init(1u)` before core scene initialization, and `src/scene.c` uses the synchronous `silk_jobs_parallel_for` contract. Shutdown and join behavior were not changed.
- `scripts/check_android_env.sh`: add static checks for the Windows guard, retained POSIX query, and `_POSIX_C_SOURCE=200809L` in both host runners.
- `scripts/test_android_core.sh`, `scripts/test_android_jobs.sh`, `src/jobs.h`, `src/jobs.c`, Android.mk, Android app call sites, and test fixtures are unchanged. The existing jobs fixture already exercises explicit worker counts and automatic `silk_jobs_init(0u)`; its expectations permit the documented zero-worker serial fallback.

### Recursive impact review

- Include closure: UCRT64 no longer includes `unistd.h` or parses `sysconf); Android/Linux keep both. `pthread.h`, queue synchronization, callbacks, batch barriers, and ownership are unchanged.
- Callers: Android entry supplies one explicit worker; portable scene construction uses synchronous range dispatch. No caller signature or range partition contract changed.
- Tests/build: both host runners already set the POSIX feature-test macro. The jobs fixture's explicit worker cases still compile/run through the host pthread provider; its automatic-size case accepts either a detected pool or the serial fallback. The NDK Android.mk source graph and Bionic path are unchanged.
- Windows/D3D11 `src/jobs.c` remains untouched and is not compiled into the Android target. No shader, Vulkan, asset, geometry ABI, physics, or APK packaging contract changed.

### Verification boundary

- Static source and call-site inspection completed; the source guard and checker assertions were reviewed after editing.
- This environment has no local repository checkout, MSYS2 UCRT64 shell/compiler, Android NDK/SDK, or adb. Therefore `test_android_core.sh`, `test_android_jobs.sh`, ASan/UBSan, `check_android_env.sh`, Debug/Release NDK builds, APK packaging, and device tests were not executed. This change is not marked compile or test PASS.
- The GitHub branch copies of `tests/compile.log` and `tests/debug.log` were not modified. The host compiler error is recorded here from the user's supplied output; the local tee file was not accessible for independent inspection.

### Next verification

```bash
./scripts/test_android_core.sh
./scripts/test_android_jobs.sh
SILK_TEST_SANITIZERS=1 ./scripts/test_android_core.sh
SILK_TEST_SANITIZERS=1 ./scripts/test_android_jobs.sh
bash scripts/check_android_env.sh --build
SILK_NDK_VERBOSE=1 bash scripts/build.sh debug
SILK_NDK_VERBOSE=1 bash scripts/build.sh release
```

Confirm that UCRT64 host tests compile without the prior `sysconf` diagnostic, that explicit pthread tests still exercise parallel execution, and that Android NDK builds retain the Bionic CPU-query branch.
## 31. MSYS2 CLANG64 ASan/UBSan host-test toolchain（2026-12-25）

### Root cause and package contract

- The user-supplied linker output is from the host sanitizer build, not the Android NDK build: the selected UCRT64 GCC linker cannot find its expected `-lasan` and `-lubsan` libraries in the installed host toolchain.
- MSYS2 documents UCRT64 as the GCC environment at `/ucrt64`, while CLANG64 is the LLVM/Clang environment at `/clang64`; both use UCRT, but the toolchains and prefixes are separate. MSYS2 documents ASan support under its LLVM/Clang environments.
- The requested package `mingw-w64-clang-x86_64-clang` belongs to the CLANG64 repository and declares a matching `mingw-w64-clang-x86_64-compiler-rt` dependency. The package file index currently lists the x86_64 Windows ASan import library, `libclang_rt.asan_dynamic-x86_64.dll`, the MinGW driver’s `libclang_rt.asan_dynamic_runtime_thunk-x86_64.a`, and `libclang_rt.ubsan_standalone-x86_64.a`. The helper verifies all four files through the selected Clang driver/prefix; do not manually append GCC-style `-lasan`/`-lubsan`.
- The UCRT64 shell's normal PATH starts with `/ucrt64/bin`, not `/clang64/bin`. The shared runner therefore explicitly finds `/clang64/bin/clang.exe` when running under MSYS2, prepends the CLANG64 binary directory to PATH for ASan DLL and toolchain DLL loading, and verifies both compile/link runtimes before invoking the tests.

### Source and script changes

- Added `scripts/test_host_common.sh` to centralize compiler selection, sanitizer flags, runtime validation and Clang64 runtime PATH setup.
- Updated `scripts/test_android_core.sh`, `scripts/test_android_jobs.sh`, and `scripts/test_android_touch.sh` to use the common setup. Non-sanitized runs continue to use `CC` (default `cc`). With `SILK_TEST_SANITIZERS=1`, the runners require Clang and select `SILK_SANITIZER_CC` when set; otherwise they prefer the installed MSYS2 CLANG64 Clang binary, then a Clang found on PATH.
- On MSYS2/MinGW hosts, the helper requires target triple `x86_64-w64-windows-gnu`, checks the compiler-resolved ASan import library, ASan runtime-thunk archive and UBSan standalone archive, checks the CLANG64 ASan DLL, and exports the CLANG64 `bin` path for program execution.
- Sanitized compilation now uses `-g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer`. The non-recovering UBSan mode ensures a reported undefined-behavior finding fails the test process rather than only printing a diagnostic.
- Updated `scripts/check_android_env.sh` to require the common helper and all three runners, and to verify that each runner uses the shared sanitizer flags and the expected compiler-rt artifacts, including the MinGW ASan runtime thunk.
- Updated `docs/WORK_PROMPT.txt`, `docs/android/IMPLEMENT_PLAN.md`, and `docs/android/IMPLEMENT_DETAIL.md` to specify the CLANG64 sanitizer path and distinguish host sanitizer evidence from Android/Bionic validation.

### Recursive impact review

- Non-sanitized compiler selection and test source lists are unchanged; each runner still uses `CC` (or `cc`) when `SILK_TEST_SANITIZERS=0`.
- Sanitized mode deliberately does not fall back to GCC. It uses Clang's driver so compiler-rt selection and MinGW ASan dynamic runtime linking follow the selected Clang toolchain.
- On Windows, `/clang64/bin` is added to runtime PATH so both the ASan DLL and the Clang64 toolchain's dependent DLLs can be located when the test executable starts.
- The core/jobs runners retain `-D_POSIX_C_SOURCE=200809L`; the earlier `_WIN32` guard around `unistd.h` and `sysconf` remains unchanged. The touch test retains its existing source/test list and does not acquire a pthread dependency.
- No Android.mk/Application.mk, NDK compiler flags, Bionic runtime, Android source, C API, simulation order, scene ABI, Vulkan resource, shader, APK or device-debug contract changed. The sanitizer tests remain POSIX host-only.
- `tests/android/*.c`, `tests/compile.log` and `tests/debug.log` were not modified. The current GitHub branch copy of `tests/compile.log` is still the previous 142-line Android NDK build log; the newly reported `cannot find -lasan/-lubsan` output was supplied in chat and is not present in that saved branch copy. The 155-line device log is unchanged and does not evidence sanitizer execution.

### Verification boundary

- Repository-level static review confirmed that all three runners source the shared helper, append the shared sanitizer flags, and preserve their existing source/test lists. The environment checker assertions and document updates were reviewed.
- `bash -n` passed for a temporary copy of the latest `scripts/test_host_common.sh` and the three updated host runners using Linux Bash. The latest helper was also sourced on Linux with `SILK_TEST_SANITIZERS=1`; it selected the installed Clang and produced the expected ASan/UBSan flags. These checks do not validate MSYS2 path handling, MinGW linking, or Windows DLL loading.
- This execution environment has no local repository checkout, MSYS2 shell, CLANG64 compiler, linker, compiler-rt runtime or Windows executable loader. Therefore no host regression test, ASan/UBSan execution, environment checker, Android NDK build, or device test was run. This change is not marked compile/test PASS.
- The package metadata was checked against the live MSYS2 package index on 2026-12-25; the package pages can change as MSYS2 rolls forward.

### Next verification

```bash
SILK_TEST_SANITIZERS=1 ./scripts/test_android_core.sh
SILK_TEST_SANITIZERS=1 ./scripts/test_android_jobs.sh
SILK_TEST_SANITIZERS=1 ./scripts/test_android_touch.sh
bash scripts/check_android_env.sh --build
```

In UCRT64, the scripts should select `/clang64/bin/clang.exe` automatically when the CLANG64 package is installed. To select it explicitly, set `SILK_SANITIZER_CC=/clang64/bin/clang.exe`. Verify that each test executable can load `libclang_rt.asan_dynamic-x86_64.dll`; no GCC `-lasan` or `-lubsan` link attempt should occur.


## 32. 2026-12-25 MSYS2 host environment migration to CLANG64

- All active scripts that select or validate an MSYS2 host now require `MSYSTEM=CLANG64`; `scripts/check_android_env.sh` checks the CLANG64 Clang/Clang++ binaries, and `scripts/build_vulkan_shaders.sh` rejects other MSYS2 shells even when called directly.
- `scripts/test_host_common.sh` now prepends the CLANG64 binary directory for MSYS2 runs, defaults normal host tests to `/clang64/bin/clang.exe`, and verifies the x86_64 MinGW Clang target. Sanitizer mode continues to validate the ASan import library, MinGW ASan runtime thunk, UBSan archive and runtime DLL. Explicit compiler overrides must still select the CLANG64 Clang target.
- The Android NDK toolchain is unchanged: Windows host NDK executables remain under the NDK's `windows-x86_64` host prebuilt directory and target `aarch64-none-linux-android31`. CLANG64 is the host shell/compiler for POSIX host tests, not the Android target compiler.
- Updated core and operational documents: `docs/WORK_PROMPT.txt`, `docs/android/BUILD_ENVIRONMENT.md`, `docs/android/IMPLEMENT_PLAN.md`, `docs/android/IMPLEMENT_DETAIL.md`, and this status file. Historical UCRT64 entries in earlier sections are retained as historical records; current setup is CLANG64 only.
- No MSYS2 shell is available here. The scripts, host runners, environment checker and NDK build were not executed after the migration.

## 33. 2026-12-25 topology-checked dynamic geometry update

- Added `silk_vk_scene_gpu_geometry_update()` to `scene_gpu_geometry.c/.h`. It validates packed source geometry, requires matching mesh topology/counts and an existing host-visible allocation, rewrites vertex/index data, flushes non-coherent memory, and updates the owner-side mesh range metadata only after a successful upload.
- Caller synchronization contract: all submissions reading this buffer must have completed (normally by waiting for the frame-slot fence) before host update; later device reads must be submitted after the host write/flush. The function deliberately does not perform hidden queue waits or submission.
- This API is not yet wired into NativeActivity or the render loop. No descriptor set, UBO, buffer binding, draw call, frame-slot ring or GPU timestamp query ring is added. Existing Debug logs predate this function and do not verify it.
- No source tests, NDK build, APK package, or device test were run after this source change. The previous saved logs remain unmodified and are evidence only for their exact earlier snapshot.


## 34. 2026-12-25 Vulkan frame-slot synchronization owner

- Added `src/renderer/vulkan/scene_frame_slots.c/.h`, with two frame slots. Each slot owns a command pool/primary command buffer, image-acquired binary semaphore and initially signaled fence.
- The owner creates presentation-completion semaphores per swapchain image (rather than per frame slot) and tracks each image's most recently submitted frame fence. The one-shot smoke path waits the current slot fence before acquisition, waits the acquired image's previous fence, resets only the completed slot's command pool, resets its fence immediately before queue submission, and records the image/fence association only after a successful submit.
- Updated `android_vulkan_smoke.c` to use the owner. The clear render pass and one-shot present behavior are unchanged; the existing queue-idle wait remains smoke-only. No scene buffer binding, descriptor-set allocation, dynamic geometry update, draw call or persistent Vulkan render loop was added.
- Updated `android/jni/Android.mk` and `scripts/check_android_env.sh` to include and statically check the new owner and its synchronization contract. Updated `IMPLEMENT_DETAIL.md` §22.8–§22.9 with the API connection boundary and resource lifecycle.
- Recursive impact review: CPU scene/core/solver order, input ownership, scene ABI, descriptor/pipeline layouts, shader sources/assets, package metadata, Windows/D3D11 code, and historical build/device logs are unchanged. Frame-slot resources are recreated with the existing full smoke/surface teardown; the per-image fence associations therefore do not survive the swapchain/fence owner they reference.
- The owner and smoke integration are source-only at this point. `tests/compile.log` and `tests/debug.log` are older evidence and were deliberately not edited. No NDK compile, APK packaging, Vulkan validation-layer run, host regression, installation or device run was performed for this change. The saved device log proves only the earlier clear/swapchain/geometry-upload smoke and normal Activity exit; it has no scene draw evidence.
- The one-shot smoke still calls `vkQueueWaitIdle` after presentation. This is not approved for a future steady-state render loop. The first actual frame-preparation/draw implementation must satisfy IMPLEMENT_DETAIL §18.4 in the same change: bounded Debug CPU scopes and a fence-protected GPU timestamp-query ring, fully compiled out of Release.

- Implementation commit: `4e5c3bb0b68d96006561996d168afd19ea59f0e2` (parent: `fbd561e9702b3b2673110b4ee3f4b66d5f4585c9`).


## 35. Debug build 提前終止診斷（2026-12-25）

- 使用者指出 `tests/compile.log` 的 Debug build 在進入編譯前異常終止；本輪重新讀取該檔，現有內容止於 Android environment summary（Host、NDK、SDK Platform／Build-Tools、Java／keytool、NDK shader tools），沒有 shader compiler、`ndk-build`、C compiler、linker 或 APK packaging 輸出。
- 根因已由 source 對照確認：checker 搜尋已不存在的 `silk_android_vulkan_create_frame_commands()`，而目前 smoke 已改為 `silk_android_vulkan_create_frame_slots()`。舊搜尋位於 `grep | tail | cut` command substitution；在 `set -euo pipefail` 下 grep 無匹配會令 assignment 直接以非零狀態結束，早於其後的空值檢查，因此不輸出預期 `ERROR`。舊 `tests/debug.log` 未用作現況證據；兩份 log 均未由本輪修改。
- `scripts/build.sh` 現在使用繼承式 ERR trap，記錄 build phase、exit status、script／line、失敗 command 與 call stack；並在 preflight、shader／SPIR-V、NDK compile/link、manifest/package、alignment、signing、final verification 階段輸出階段標記。
- `scripts/check_android_env.sh` 加入同類錯誤診斷及 host、NDK、SDK、Java、shader tools、package metadata、source consistency 階段標記；修正 stale frame-command 名稱為 frame-slot 名稱，並讓 grep line lookup 的無匹配狀態安全落入後續明確檢查。明確 validation failure 會包含 phase；未預期的 shell command failure 由 ERR trap 補充定位資訊。父層 build script 亦會報告子 script 的失敗狀態。
- `docs/WORK_PROMPT.txt` 新增 build diagnostics 規則：不得吞掉 stdout／stderr 或 exit status；錯誤報告不得洩漏 signing secrets；compile.log 只能保存實際執行輸出。
- 已完成 GitHub source-level 對照：舊名稱在 smoke source 不存在，新 frame-slot 名稱存在，且 swapchain → graphics pipeline → frame-slot setup 的呼叫次序符合 checker 的比較條件。原始提前退出的靜態根因已修正；但本輪執行環境沒有 repository checkout、MSYS2 CLANG64、Android SDK／NDK 或 PowerShell，無法執行 `bash -n`、environment checker、shader compile、NDK build 或 APK packaging。因此不能宣稱修正已通過 Bash/runtime 驗證，也不能宣稱 Debug APK 已成功重建。需在原 MSYS2 CLANG64 環境重跑並提交新 `tests/compile.log`。

## 36. 2026-12-25 CPU frame-uniform ABI preparation and build/device evidence audit

- Added src/renderer/vulkan/scene_frame_uniform.c/.h with the pure-C silk_vk_scene_frame_uniform_build() API. It constructs the existing 160-byte std140 frame block from camera state, aspect ratio and caller-provided directional-light/intensity inputs; rejects invalid/non-finite inputs and preserves the output object on failure. body_model is built from the separate SilkBodyTransform (Z rotation plus world-X translation). Recursive source audit confirmed renderer_scene_build_geometry only borrows mesh streams and does not bake in this body-group transform, while CPU picking applies its inverse to world-space rays.
- Matrix convention is explicit: camera produces row-major bytes for row-vector multiplication; GLSL interprets those same bytes as column-major storage and therefore reads the mathematical transpose for column-vector multiplication. The helper does not reorder elements. The new host regression compares CPU row-vector and GLSL column-vector camera transforms, checks the source body-group matrix against its forward rigid transform on a non-symmetric point, and checks lighting fields plus failure atomicity.
- Integrated the helper into android/jni/Android.mk, scripts/test_android_core.sh, and tests/android/android_core_app_test.c. scripts/check_android_env.sh now requires both source/header files, both build/test source-list entries, and the matrix-equivalence regression; it also rejects Vulkan runtime header dependencies in this CPU-only module.
- Updated docs/android/IMPLEMENT_PLAN.md §20 and docs/android/IMPLEMENT_DETAIL.md §22.10. Corrected §22.2's matrix wording so future descriptor/UBO code cannot accidentally transpose the matrix twice.
- Recursive impact review: the helper uses existing SilkCamera and SilkVkFrameUniform ABI definitions; no struct layout, GLSL declarations, SPIR-V reflection contract, shader assets, GPU buffer owner, descriptor/pipeline layout, frame-slot API, Android lifecycle, simulation order, touch ownership, packaging metadata, or Windows/D3D11 code was changed. It is not called by the Android frame loop and does not alter the current clear-only black-screen behavior. It allocates no Vulkan object, writes no mapped GPU memory, submits no command buffer, and issues no draw.
- Existing repository evidence was re-read rather than inferred from the stale §35 report: tests/compile.log is now 223 lines and records CLANG64 host regression/ASan/UBSan passes, Vulkan SPIR-V 1.3 ABI validation, 25 AArch64 NDK C translation units, shared-library linking, APK alignment and v3 signing checks. Its blob SHA is 27aa66d22e0cf68058dd7de7b690954c95e38e9b. This is evidence for the source snapshot represented by that log, not for the new frame-uniform commits made afterward.
- Existing tests/debug.log is 143 lines and records a Xiaomi 22041219NY running Android 12/API 31, AArch64, Mali-G57 MC2 and Vulkan 1.1.177; NativeActivity resume/window setup, Vulkan surface/swapchain creation, geometry-upload smoke, resize recreation and a later destroy event are present. Its blob SHA is 19a87ffeece1aec32df437653960f79139c22007. It does not contain a scene draw or visible-render result, and it ends at APP_CMD_DESTROY without SESSION_END. Thus the captured device run is consistent with the expected black clear, but does not establish a cleanly finalized session or a rendered model. The saved logs do not include the new frame-uniform files.
- An isolated host Clang harness compiled the new frame-uniform translation unit with -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined and executed the matrix/validation checks successfully. The harness used minimal stub camera/ABI definitions; it is not the repository host regression runner and does not compile the full project.
- No new build/test/device result is claimed for this change. The current execution environment has no local checkout, adb, Android SDK or NDK; cloning also failed because this environment could not resolve github.com. Consequently the new host regression, Bash syntax/preflight, Debug/Release NDK build, APK install and physical-device launch have not been rerun after these commits. The previously saved compile/device logs are preserved unchanged.
- Before enabling the helper in the frame loop, add the required bounded Debug CPU scopes and per-frame-slot GPU timestamp-query ring in that same rendering integration; compile all such profiler code out of Release. The next steps remain per-slot/fence-owned dynamic geometry and UBO resources, descriptor sets, host-write visibility, depth/material pass setup and indexed draws. The ABI-probe shader must not be presented as final skin/hosiery/skirt shading.




## 37. 2026-12-25 Per-frame Vulkan UBO／descriptor resource owner

- 新增 `src/renderer/vulkan/scene_frame_resources.h/.c`。以現有
  `SILK_VK_FRAME_SLOT_COUNT=2` 為數量，每個 slot 擁有一個
  160-byte `SilkVkFrameUniform` uniform buffer、一段 persistently mapped
  `VkDeviceMemory` 與一個 set-0/binding-0 descriptor set。
- Memory type 必須為 `HOST_VISIBLE`；selection score 優先
  `HOST_COHERENT`，其次 `DEVICE_LOCAL`。整個 allocation 從 offset 0
  映射一次。Update 逐一驗證四個 ABI arrays 中的全部 float 都有限，再複製
  160 bytes；non-coherent memory 以 offset 0、`VK_WHOLE_SIZE` flush。
  這是固定 offset 的 per-slot buffer，不是 dynamic UBO/ring；descriptor
  range 為 160 bytes，現有 pipeline-layout owner 已檢查
  `maxUniformBufferRange`。
- 每個 slot 的 update 契約要求 caller 先確認其 fence 已 signaled，且
  update/flush 成功前不得提交讀取該 slot UBO 的 command。模組不會自行等待、
  reset fence、queue submit 或同步其他 slot。Descriptor getter 回傳由 owner
  持有的 borrowed handle。
- 建立流程先以 temporary owner 配置兩個 buffer/mapping，再配置容量為兩個
  uniform descriptors 的 pool，最後配置並更新兩個 descriptor sets；任何
  中途失敗都會清理已建立的 pool、mapping、buffer 與 memory，成功前不發布
  output。銷毀先清 descriptor pool，再 unmap、destroy buffer、free memory。
- 整合 `android_vulkan_smoke.c`：建立在既有 pipeline layout 和 frame slots
  完成後、初次 clear/present 前；teardown 在既有 device-idle gate 後，
  並且先於 pipeline layout destroy。更新 `android/jni/Android.mk` 編譯來源。
- 更新 `scripts/check_android_env.sh`：檢查新 source/header、Android.mk
  source list、UBO usage、mapping/non-coherent flush、descriptor pool/set
  allocation/update、update API，以及 smoke resource create/destroy 相對於
  frame-slot／initial present／descriptor layout 的順序。這些是靜態 source
  contract checks，本輪沒有執行該腳本。
- C source review 修正 float validation：不再將整個 struct cast 成
  `float *` 跨越不同 member 做 pointer arithmetic，而是逐一走訪
  `view_projection`、`body_model`、`light_direction`、`lighting`
  各自的陣列，避免依賴不成立的跨-member 指標運算。
- Recursive impact review：本輪只增設 UBO／descriptor resource owner 與
  smoke lifecycle；未改變 `SilkVkFrameUniform`／vertex／push-constant ABI、
  SPIR-V reflection contract、GLSL source、scene geometry pack/GPU buffer
  topology、frame-slot semaphore/fence logic、CPU simulation、body transform、
  picking、touch/input ownership、NativeActivity frame scheduler、asset/package
  metadata、Release/Debug optimization policy 或 Windows/D3D11 source。
  Resource object 目前只配置／銷毀；沒有呼叫 update、沒有 bind descriptor、
  沒有更新 dynamic geometry、沒有加 render pass/draw，原 clear-only 黑畫面不變。
- 既有 build/device evidence 已重新讀取：`tests/compile.log` 為 226 lines，
  blob SHA `e0045212995d88599fa833238365ec8cf65a37d1`；記錄 CLANG64、
  NDK 30.0.16248370、Vulkan SPIR-V 1.3 ABI validation、25 個 AArch64 NDK C
  translation units、native library link、APK ZIP alignment 與 v3 signing。
  這份 log 的 Android.mk source list 不含本節新增的
  `scene_frame_resources.c`，故不能作為本節 source 的 build evidence。
- `tests/debug.log` 為 147 lines，blob SHA
  `e374c153c775d16b2a712af6d05095b37666482e`，timestamp
  `2026-12-25T07:46:31Z`；記錄 Xiaomi `22041219NY`、Android 12/API 31、
  AArch64、Mali-G57 MC2、Vulkan 1.1.177，以及 NativeActivity resume/window、
  Vulkan surface/swapchain、scene geometry upload smoke、resize 和 input/drag
  event。Log 以 `APP_CMD_DESTROY` 結尾，沒有 `SESSION_END`，也沒有 scene
  draw 或可見模型渲染事件。使用者另回報 APK 已在實機安裝並成功啟動、畫面正常
  為黑畫面；該回報不等同本輪新 source 已經過重建或實機測試。
- 本執行環境沒有 repository checkout、MSYS2 CLANG64、Android SDK/NDK 或
  adb；因此沒有執行 Bash syntax/checker、host regression、Debug/Release NDK
  build、APK packaging/signature、install、Vulkan validation layer 或實機 run。
  不宣稱本節新增 source 已 compile/test/device PASS；以上兩份舊 log 保持原樣。
- 下一階段仍須在同一個實作變更中完成 per-slot fence-protected UBO update、
  dynamic geometry update、descriptor binding、正確 attachment/depth/material
  pass 與 indexed draw，並先完成 IMPLEMENT_DETAIL §18.4 要求的 bounded Debug
  CPU scopes 與 per-slot GPU timestamp-query ring；Release 必須完全編譯移除
  profiling state/commands。不得以目前 opaque ABI probe 當成 HOSIERY 最終 shader。



## 38. 2026-12-25 NDK geometry.c build-failure investigation and diagnostics

- 使用者提供的失敗片段顯示 NDK `geometry.c` Compile target、
  NDK Clang invocation、`make: Leaving directory`，以及
  `scripts/build.sh` ERR trap 在 PowerShell/ndk-build 呼叫處
  收到 status 2；片段沒有 Clang `error:`／`fatal error:`、`make: ***` 目標、
  compiler signal 或失敗 translation unit 診斷。故僅能確定 ndk-build 子程序
  非零退出，不能僅依最後顯示的 `geometry.c` 就斷言它是根因。
- 重新讀取完整 `tests/compile.log`：226 lines，
  blob SHA `e0045212995d88599fa833238365ec8cf65a37d1`。
  在 line 168–170，`geometry.c` 的同一類 NDK Clang compile
  command 後接續進入 `[arm64-v8a] SharedLibrary : libsilk_android.so`，
  再完成 shared-library link、APK alignment、v3 signing。此 log 不是本輪新
  build，也不是新 `scene_frame_resources.c` 的 build evidence。
- 以 GitHub contents API 比較 `src/geometry.c` 在
  `13f2256ce0759540495baf5bccbf00b9ca3d2a6e`（既有成功
  build log 所屬的 branch snapshot）與目前 branch 的 blob SHA：兩者完全相同，
  均為 `2c22ce44fc2dedfec59f5eae73e5ebceedc3d15c`，
  7,612 lines。本輪沒有修改 `geometry.c`，因目前沒有
  可重現 source diagnostic 支持任意修改該檔。
- 使用者所貼 compiler command 中的 `-O0` 在前、
  `-O3` 在後；按 compiler option order，後者才是該
  translation unit 最後生效的 optimization level。`-O3`
  是既有 `Application.mk:APP_CONLYFLAGS` policy，未據此
  推論為編譯失敗原因。`-std=c11 -Wall -Wextra -Wpedantic`
  則同時由 APP_CFLAGS 和 LOCAL_CFLAGS 重複傳入；已移除 Android.mk 的重複部分。
- `scripts/build.sh` 現改為 `SILK_BUILD_JOBS`
  預設 1，接受正整數 override，並將值寫入
  `build/package/<mode>/build-config.txt`。Serial default
  用來限制 Debug `-O3 -g` 下同時執行的 compiler 數量，
  亦使第一個失敗 translation unit 更容易識別；這是資源／診斷保守設定，
  不代表已證明先前是 OOM。
- Linux `ndk-build` 與 Windows PowerShell／
  `ndk-build.cmd` 現在都把 stdout/stderr 合併交由 `tee` 同步顯示並保存至
  `build/android/<mode>/ndk/ndk-build.log`。失敗時讀取
  `PIPESTATUS` 第一項保留 NDK 原始 exit status；若 NDK
  成功但 tee 失敗，則回報 tee 的 status。此 log 是 build output artifact，
  不自動改寫 repository 的 `tests/compile.log`。
- `android/jni/Android.mk` 將 `LOCAL_CFLAGS`
  縮為 module-specific `-DSILK_BUILD_TESTS=0`；C11 和
  warning flags 維持由 `Application.mk:APP_CFLAGS` 單一
  來源提供。Debug／Release macro、NDK optimization policy、ABI、API 與
  linker flags 不變。
- `scripts/check_android_env.sh` 新增靜態檢查：serial default、
  job count recording、NDK log capture、exit-status preservation、Application.mk
  C11/warning flags 存在以及 Android.mk 不重複定義它們。
- Recursive impact review：`geometry.c`、headers、CPU geometry
  API、profile/scene/stocking/skirt、CPU jobs/threading、renderer ABI、Vulkan
  object lifetime、shader source/SPIR-V contract、Android asset/package metadata、
  Debug/Release macro semantics、Windows/D3D11 source 均未改動。Build graph 的
  module-specific flags 去重與 logging/job policy 已由 checker 覆蓋；既有
  `tests/compile.log`、`tests/debug.log`
  保持原樣。
- 本執行環境沒有 MSYS2 CLANG64、PowerShell、Android SDK/NDK 或 adb；GitHub
  repository source 可讀，但本機 `git ls-remote` 亦因
  DNS 無法解析 `github.com` 而失敗。因此沒有執行
  `bash -n`、environment checker、host regression、NDK
  Debug/Release build、APK packaging 或實機安裝。本輪只完成 source-level 修正
  與 review；不能宣稱原始 compile failure 已經在實際 NDK 上消失。
- 下一次在 MSYS2 CLANG64 執行 `bash scripts/build.sh debug`；
  預設即為 `SILK_BUILD_JOBS=1`。若仍失敗，先檢視
  `build/android/debug/ndk/ndk-build.log` 中第一個
  `error:`／`fatal error:` 及其
  translation unit；再依該 diagnostic 修正實際 source。可在確認 host 記憶體
  足夠後以 `SILK_BUILD_JOBS=4` 重新啟用平行編譯。


## 39. 2026-12-25 Vulkan descriptor-set allocation compile error

- The supplied NDK Clang diagnostic identifies the exact failing source and
  expression: `src/renderer/vulkan/scene_frame_resources.c:260`,
  `allocation_info.pDescriptorSets = descriptor_sets;`. This is a direct C
  type/member error, not a parallel-build/OOM inference: `VkDescriptorSetAllocateInfo`
  has no `pDescriptorSets` member. Its members include `descriptorPool`,
  `descriptorSetCount` and `pSetLayouts`.
- Vulkan returns allocated handles through the third parameter of
  `vkAllocateDescriptorSets`. The existing call already passes
  `descriptor_sets` in that position, so the invalid assignment was redundant
  and incorrect. It was removed; the `pSetLayouts = layouts` input and the
  output-array function argument remain intact.
- Recursive resource review: the two per-slot buffers are created/mapped
  before pool allocation; the pool reserves two sets and two uniform-buffer
  descriptors; the repeated layout array matches `descriptorSetCount`; each
  returned set is copied to its owning slot and updated for binding 0. The
  temporary owner and failure path release partially created buffers/mappings
  and destroy the pool. Smoke teardown destroys frame resources before the
  descriptor-set layout and logical device. No change was needed to the header,
  frame-slot owner, pipeline-layout owner, smoke caller, Android.mk, shader ABI,
  CPU simulation, geometry, touch/input, NativeActivity lifecycle or assets.
- `scripts/check_android_env.sh` now asserts that `pSetLayouts` is assigned,
  that `descriptor_sets` is supplied as the third argument to
  `vkAllocateDescriptorSets`, and that no `allocation_info.pDescriptorSets`
  assignment is present.
- `tests/compile.log` (226 lines, blob
  `e0045212995d88599fa833238365ec8cf65a37d1`) predates this resource source and
  was not changed. `tests/debug.log` (147 lines, blob
  `e374c153c775d16b2a712af6d05095b37666482e`) is the previously supplied
  device session and was not changed. Neither is evidence for this correction.
- This execution environment has no MSYS2 CLANG64, Android SDK/NDK, PowerShell
  or adb. No NDK compile, APK package, device install/run, Vulkan validation
  layer, host regression or full environment checker was executed. The
  correction is source-reviewed and will need a real Debug NDK rebuild to
  establish that the reported diagnostic is gone.

- 補充的 host-only C syntax reproduction：使用 Clang 17 與 Vulkan 規範所列的
  `VkDescriptorSetAllocateInfo` 欄位及 `vkAllocateDescriptorSets` 函式簽章，
  修正後的 `pSetLayouts`＋第三參數輸出陣列模式通過 `-std=c11 -Wall -Wextra
  -Wpedantic -Werror -fsyntax-only`；負向測試則如預期拒絕不存在的
  `pDescriptorSets` member。這是對 API 用法的最小語法驗證，不是實際 NDK header、
  完整 Android source、Bionic 或 APK build 驗證。

## 40. 2026-12-25 depth-tested opaque Vulkan frame integration

- `src/renderer/vulkan/android_vulkan_smoke.c` now owns one depth image, memory
  allocation and depth view per swapchain image. It selects a depth format from
  D32_SFLOAT, D24_UNORM_S8_UINT or D16_UNORM by querying the optimal-tiling
  depth-attachment feature; framebuffers and the render pass both bind color
  plus depth. The graphics pipeline enables depth test/write.
- Each of the two frame slots owns a distinct combined vertex/index buffer and
  UBO/descriptor set. The frame callback waits the current slot fence and the
  acquired image's prior fence before updating those resources. The recorded
  command buffer publishes host writes with buffer barriers, binds pipeline,
  per-slot descriptor, vertex/index buffers and push constants, then calls
  `vkCmdDrawIndexed()` for each non-transparent mesh range.
- `android_entry.c` invokes this renderer only after fixed-step simulation and
  `silk_core_app_update_derived_data()` succeed. NativeActivity's frame scheduler
  is gated on Vulkan readiness. Out-of-date/suboptimal acquire or present stops
  scheduling, recreates the full surface/swapchain renderer and resumes only
  after successful creation.
- The opaque pass is deliberately provisional: all opaque ranges currently
  use one ABI-v1 push-constant material; transparent HOSIERY ranges are skipped.
  The pass does not yet implement the project's 120D alpha/transmission/yarn
  appearance, material textures, or final material-specific sorting/blending.
- Debug profiling is part of the same integration. Bounded 120-frame CPU
  samples cover simulation, derived data, upload preparation, command recording,
  queue submission, fence wait, acquire and present; valid sample counts are
  independent and p50/p95/p99 are logged periodically. GPU timestamp pools have
  two queries per frame slot, gate creation on graphics-queue timestamp support,
  mask wraparound using timestampValidBits and are read only after that slot's
  fence signals. Unsupported query timing is not represented as zero.
- The timing data structure/parameter and profiler state/commands are inside
  `SILK_DEBUG` guards. Release uses the renderer API without a timing object;
  its profiler/query state and timestamp command path are preprocessed out.
- `scripts/check_android_env.sh` now contains static assertions for depth
  resources, depth pipeline state, per-slot geometry/UBO update, descriptor and
  buffer binding, indexed draw, transparent-mesh exclusion, derived-data-before-
  render ordering, timestamp capability checks, bounded sample aggregation and
  absence of queue/device idle waits in the steady-state frame function. These
  assertions have not been executed in this environment.
- Recursive source review: frame-slot/fence ownership, image-indexed semaphore
  associations, UBO descriptor layout, matrix ABI convention, local mesh index
  ranges, NativeActivity lifecycle/recreate path, partial depth-resource cleanup
  and Debug/Release compile gates were reviewed. CPU simulation equations,
  picking, touch ownership, geometry topology, shader ABI-v1, shader sources,
  Android package metadata and Windows/D3D11 code were not changed. The current
  shader/renderer remains a bootstrap stage rather than a final material path.
- Current historical evidence was re-read. `tests/compile.log` is 82 lines
  (blob `b2873bd09cdac53d8ccff781495b6d89ed5d4a7f`) and records an earlier
  Debug build/package: NDK 30.0.16248370, SDK 31, ARM64 shared-library link,
  SPIR-V ABI validation, APK alignment and v3 signing. `tests/debug.log` is 167
  lines (blob `10c562792a5a0c6d35468597ef32928fdd8fc251`) and records Xiaomi
  22041219NY / Android 12 / Mali-G57 MC2 / Vulkan 1.1.177, plus earlier
  NativeActivity surface/swapchain and geometry-upload smoke events. Both logs
  predate this source integration; neither is current build or draw evidence.
- Environment limitation: this execution has no checked-out repository, NDK,
  SDK, MSYS2 CLANG64, PowerShell or `adb`. Therefore the new checker and Bash
  syntax, host tests, Debug/Release NDK builds, APK packaging/signature,
  install/launch, Vulkan validation layers and physical-device rendering were
  not run. Do not mark the current source as build- or device-PASS until the
  exact branch revision is rebuilt and that APK is tested on the phone.

Source commits:
- `1141cb63be4e6b25986c85c188ed171a9ed8ae11` — enable depth test/write.
- `4bd7ea6e1708adfb292eedbcbed8f8a355dad205` — per-image depth attachments.
- `eb1a5ecf63210cbd337799303e6e6eeb0441ad40` — per-slot geometry and Debug
  GPU timestamp query owner.
- `e454288c91299363e022fc0b7d220653063b55ac` — frame draw/present path.
- `effbe307ff9f25598ad7416ed32a64253542bdb8` — NativeActivity render callback.
- `c9f9f64bf70c2c621f411741864478dd44bbeec6`,
  `0f6e3cd5ef3eed348ed5a71701f9b61569595b1e` and
  `c88c4e06801235a6f8a29c30ccf089f6198daa7c` — Debug-only timing API and
  Release call-site guards.
- `a83c7e33fe54da7bfd710ef3401679547ffe472d` — renderer/profiling environment
  checker assertions; `5aa226b340fa0f8a43ee5e3ec6955b6997bfc658` — repair the
  Debug-guard assertions after readback.
- The newly added checker assertion block was separately parsed with `bash -n`
  and passed. The complete environment checker and actual prerequisite checks
  were not run.

Documentation commits:
- `4e79fff4aebf3ec6d273305ec7424ff949264ede` — implementation detail.
- `f7afa58d697ccfa392013a7cb4199265a184d420` — implementation plan.

## 41. Ordered transparent HOSIERY renderer bootstrap (2026-12-25)

> Historical ABI-v1 snapshot; §47 records the later ABI-v2 vertex data path. The transparent draw-order, blend/depth and per-leg pipeline rules below remain current.

### Source changes

- Added `silk_renderer_scene_hosiery_order()` as a pure CPU helper. It consumes the explicit world-up yaw accumulator in SilkCamera (updated by yaw input and independent of pitch/roll) and preserves the legacy rule `0.78 * sin(yaw) + 0.10 * cos(yaw) > 0`; its outputs are the left/right mesh roles in far-to-near order. Host fixtures cover default yaw, quarter yaw, half-turn swap, roll invariance and near-vertical pitch.
- Generalized the Vulkan graphics-pipeline factory without changing the opaque pipeline state. The opaque bootstrap remains no-cull, blend-disabled, depth-test enabled and depth-write enabled. HOSIERY owns a pair of pipelines: back-face pass culls front faces; front-face pass culls back faces. Both enable source-alpha blending, depth test and LESS_OR_EQUAL, while disabling depth writes.
- The frame command buffer records all opaque meshes first. It then validates each HOSIERY role, material, side mapping and required mesh flags before issuing per-leg back-face then front-face indexed draws in far-to-near order. The shader uses the existing push-constant spare component to flip normals for back-facing fragments; the C/GLSL push-constant ABI and vertex layout are unchanged.
- The current material values are bootstrap-only: legacy dark RGB and `SILK_ANDROID_VULKAN_HOSIERY_PREVIEW_OPACITY=0.50`. This alpha is not derived from 120D, coverage, porosity, fiber diameter, fabric thickness or measured transmission.
- Debug profiling now separates opaque and HOSIERY GPU timestamp scopes and tracks HOSIERY CPU command-recording time. Samples remain bounded to 120 observations and report p50/p95/p99. All timing fields, query pools and commands remain under `SILK_DEBUG`.
- `scripts/check_android_env.sh` gained source assertions for the sort expression, host regression, material/side validation, two face pipelines, source-over blend, no transparent depth writes, shader back-face correction and per-pass timing.

### Recursive impact review

- The authoritative scene, simulation, skirt/stocking solvers, CPU picker, NativeActivity touch ownership and fixed-step ordering were not changed. Quaternion camera control remains behaviorally unchanged; SilkCamera now additionally tracks world-up yaw so sorting remains defined at a pitch pole.
- The geometry packer and GPU buffer ABI remain the existing position/normal-only ABI-v1. No new translation unit or Android.mk entry was added.
- The original opaque pipeline keeps depth writes enabled. The projection matrix keeps positive Y scale while the renderer uses a negative-height Vulkan viewport; transparent HOSIERY variants therefore set `frontFace=VK_FRONT_FACE_CLOCKWISE` to preserve the generated mesh winding after the framebuffer Y flip. Opaque rendering has culling disabled. The transparent pipeline pair is separately owned, created after the render pass and destroyed before the pipeline layout, shader modules and render pass. Partial pair creation destroys the first pipeline if the second fails.
- The per-frame path does not add queue/device idle waits. Per-slot timestamp query pools are reset and collected only after the corresponding frame-slot fence has completed.
- `vkCmdWriteTimestamp` is recorded inside the render-pass instance; Vulkan reference documentation identifies its render-pass scope as Both: https://docs.vulkan.org/refpages/latest/refpages/source/vkCmdWriteTimestamp.html.

### Verification boundary

- Existing `tests/compile.log`, `tests/debug.log` and `tests/test_draw_debug1.jpg` were read and left unchanged. They document the user's prior Debug build/device run, not the transparent-pass source now at HEAD.
- The user reports that the prior APK installed/launched and that skirt dragging plus yaw/pitch/roll/zoom worked. The screenshot shows visible garment/leg geometry. The log contains drag events and a normal session-end marker.
- This execution did not have NDK/SDK, MSYS2 CLANG64, adb or a connected phone. The new host regression, full checker, Debug/Release NDK build, APK signing/package, installation, validation layers and real-device screenshot were not run. Current HEAD is therefore source-integrated, not build-PASS or device-PASS.
- Final 120D hosiery rendering remains incomplete: the current ABI has no UV/wale/stretch vertex streams, texture sampling, yarn/fiber response, calibrated alpha/transmission, skin/yarn shadow pass, color-space validation or reference-image metrics.

### Commits

- `37cc03aec0f7879bcf13799f608933b148887ecc` — camera-relative HOSIERY ordering and host regression.
- `3201d69024a16fef29b555bf909ddde875c605f1` — transparent double-sided pipeline variants.
- `da5e53745b1f3955d7fcb0074569a2b28f059ba4` — ordered transparent draw integration.
- `11334b4db928529bb037527c7557331f29bd7a1b` — per-pass GPU and CPU profiling.
- `f99356736aa2a9a7f7ce83d93c2393efa3c6cbea` and `2d482a7c98d1ecd0243a733aa91a850eba8ab3d8` — query-scope correction and mesh identity/side checks.
- `eda6c52a7a8878db94bde7d98c1750fb5044a5ce` — explicitly track camera world-up yaw and test pitch-pole sorting.
- `21bcfdb8bc1cc8bf1b3ffa26a80b286f83a08b10` — restore and update the renderer detail and work-plan documentation.
- `44dca459039bde4082c0d2322624a37133ef03c6` — match transparent front-face classification to the negative-height Vulkan viewport.
## 42. 2026-12-25 Android environment checker: HOSIERY source assertion false negative

### Root cause

- `scripts/check_android_env.sh:435` previously used `grep -q` (basic regular expressions) for a literal C expression containing the addition operator.
- The old pattern escaped the plus as `\\+`. GNU grep treats `\\+` in BRE mode as a one-or-more repetition operator, not a literal plus, so the assertion rejected the correct source line.
- The multiplication escape was not the failing part: with the plus left literal the old BRE pattern matches. The complete expression is now checked as fixed text, avoiding regex interpretation of either operator.
- The legacy comparison is unchanged: `silk.html:41761` uses `.78 * Math.sin(angle) + .10 * Math.cos(angle) > 0`. `docs/android/legacy/SILK_REF.md` §4.4 records the side=-1/side=+1 mapping; the current C helper uses the same coefficients and near/far role mapping. Existing host tests cover default yaw, quarter-turn, half-turn, roll invariance and near-vertical pitch.
- The other escaped-plus occurrence at the `APP_CONLYFLAGS` assertion uses `grep -E`; it is an ERE literal plus and was separately reproduced successfully. No other matching BRE escaped-plus issue was found in this checker.
- `scripts/build.sh:42` only invokes `bash scripts/check_android_env.sh --build`; its diagnostic correctly propagates the checker failure and is not the cause.

### Change

- Replaced the source assertion with `grep -Fq -- 'right_near_score = 0.78 * sin(yaw) + 0.10 * cos(yaw)'`.
- Added a comment explaining why the check uses fixed-string mode.
- No renderer, camera, simulation, shader, asset, Android.mk or package source was changed.

### Verification boundary

- Reproduced the old assertion's false negative and verified the fixed-string assertion against the exact C expression read from the current branch using GNU grep 3.11.
- Verified the separate `APP_CONLYFLAGS += -O3` ERE assertion still matches.
- Parsed the edited Bash assertion with `bash -n`. The complete checker and `scripts/build.sh` were not executed in this environment because the pinned NDK/SDK build environment and a local repository checkout are unavailable.
- Read `tests/compile.log` (114 lines) and `tests/debug.log` (187 lines); left both untouched. They record the earlier Windows NDK/APK build and Xiaomi Android 12 session, not a run of this checker correction.
- No current Debug/Release build, APK install or device PASS is claimed.

### Source commit

- `95810a1530ee7aca7fcbe0db22ef6fc5605236d5` — fix HOSIERY source assertion grep mode.



## 43. 2026-12-25 HOSIERY back-face pipeline preflight assertion false negative

### Root cause

- The reported diagnostic came from the first back-face assertion in
  `scripts/check_android_env.sh`. It still searched for the exact text
  `VK_CULL_MODE_FRONT_BIT, VK_TRUE, VK_FALSE`.
- The actual factory signature is ordered as
  `cull_mode, front_face, blend_enabled, depth_write_enabled`. Commit
  `44dca459039bde4082c0d2322624a37133ef03c6` added the
  `VkFrontFace front_face` parameter and passed
  `VK_FRONT_FACE_CLOCKWISE` between the cull and blend arguments, but the
  original back-face assertion was not updated. Fixed-string grep therefore
  rejected the valid four-argument sequence.
- The Vulkan state mapping is correct in
  `src/renderer/vulkan/scene_graphics_pipeline.c`:
  `color_blend_attachment.blendEnable = blend_enabled` and
  `depth_stencil_info.depthWriteEnable = depth_write_enabled`. Both HOSIERY
  factory calls pass `VK_TRUE` for blending and `VK_FALSE` for depth writes.
  This was a stale checker predicate, not evidence of an incorrect pipeline.
- `scripts/build.sh:42` only invokes the environment checker and propagates
  its nonzero status; it is not the cause.

### Change

- Updated the back-face assertion to match the current full argument sequence,
  including `VK_FRONT_FACE_CLOCKWISE`; removed the now-duplicate stale/new
  back-face assertion.
- Added a static assertion that the factory applies `blend_enabled` to
  `color_blend_attachment.blendEnable`. The existing depth-write mapping
  assertion remains.
- Left Vulkan renderer code, pipeline behavior, shader sources/ABI, Android
  build graph, simulation, input, assets and package metadata unchanged.

Source commit:
- `db251a604a7bc3d4394f16048d3ec8143bcb7108` — fix stale HOSIERY back-face
  pipeline assertion.

### Recursive impact review

- Rechecked both pipeline factory calls and the generic state assignments:
  the back-face pass culls front faces; the front-face pass culls back faces;
  both use clockwise front-face classification for the negative-height
  viewport, enable source-alpha blending, depth-test, and disable depth writes.
- Rechecked the renderer call/lifetime path: the pipeline pair is created
  against the current render pass after its layout and shader modules exist;
  partial creation destroys the first handle if the second creation fails.
  Teardown destroys the HOSIERY pair before the shared pipeline layout, shader
  modules and render pass. No ownership or synchronization path was changed.
- `scripts/build.sh:42`, `src/renderer/vulkan/scene_graphics_pipeline.c/.h`,
  `src/renderer/vulkan/android_vulkan_smoke.c`, `android/jni/Android.mk`,
  shaders, CPU simulation, scene geometry, touch/input, assets and package
  metadata were not modified.
- Read `tests/compile.log` (114 lines) and `tests/debug.log` (187 lines);
  both remain unchanged and are historical evidence for earlier source
  snapshots, not verification of this checker correction.

### Verification boundary

- Reproduced the old fixed-string assertion returning status 1 against the
  current factory-call signature.
- Verified that the corrected back-face and existing front-face assertions
  match the current source, and that the blend/depth-write parameter mappings
  are present.
- Ran `bash -n` on the modified assertion block successfully and read back the
  committed checker from GitHub.
- The complete `scripts/check_android_env.sh --build`, full-script
  `bash -n`, NDK Debug/Release build, APK packaging/install, Vulkan validation
  layer and physical-device test were not run here. This execution has no local
  repository checkout or pinned MSYS2 CLANG64 / Android NDK / SDK environment.
  Do not mark the complete preflight, current build or device rendering as
  PASS based on the focused assertion test.


## 44. 2026-12-25 修正 HOSIERY pipeline 的 VkPhysicalDevice handle 傳遞錯誤

### Root cause

- 本輪開始時 branch HEAD 為 `5f014cd80f48240f981e5be6f0e5e63b2ff4fb4c`。
- `tests/compile.log` 為 139 lines，SHA `f0d9ee783c58cb8622a3e006f19c1ec123443d89`。NDK arm64-v8a Debug compile/link 與 APK packaging 完成，但 Clang 在 `android_vulkan_smoke.c:2600` 報告 `-Wincompatible-pointer-types`：呼叫端傳入 `VkPhysicalDevice *`，函式參數要求 `VkPhysicalDevice`。因此該次 build/package completion 不能視為 renderer initialization 正確。
- `silk_vk_scene_hosiery_pipelines_create` 在 header 與 implementation 都以 `VkPhysicalDevice physical_device` 接收 dispatchable handle 值。其 factory 內接著呼叫 `vkGetPhysicalDeviceProperties(physical_device, ...)`。但 smoke owner 在建立 opaque pipeline 後，建立透明 HOSIERY pipeline 時傳入 `&silk_android_vulkan_smoke.physical_device`。這把 handle 的位址（pointer-to-handle）誤當成 handle；錯誤發生於第一個 HOSIERY pipeline creation，早於 frame-slot setup、command recording 與任何 indexed draw。
- 引入錯誤的 source change 是 `da5e53745b1f3955d7fcb0074569a2b28f059ba4`（Render HOSIERY through ordered transparent face passes）。
- `tests/debug.log` 為 55 lines，SHA `e4dc8aa5e42f0294516bad15fa3c85f11ed7d25b`，裝置為 Xiaomi 22041219NY / Android 12 API 31 / Mali-G57 MC2 / Vulkan 1.1.177。記錄最後停在 `window initialized`，沒有 pipeline-creation／frame／draw 診斷，也沒有 `SESSION_END`。這與初始化階段 failure 相符，但沒有 tombstone／signal stack，不能單靠此 log 證明實際 fatal instruction 或唯一故障原因。

### Changes

- `src/renderer/vulkan/android_vulkan_smoke.c`: 將 HOSIERY pipeline call 改為傳入 `silk_android_vulkan_smoke.physical_device`，與函式宣告、definition、opaque pipeline call 及其餘 device-level calls 一致。
  - Commit `b3d98153c29570d6422037721945226f11269178` — Fix Vulkan physical-device handle passed to HOSIERY pipeline.
- `android/jni/Android.mk`: 加入 `-Werror=incompatible-pointer-types`，使 Android native target 不會把這類 pointer-depth mismatch 留作可繼續 link 的 warning。
  - Commit `4a907661ff857be50767d584e6ec04cc1e1e3ea7` — Fail Android builds on incompatible pointer types.
- `scripts/check_android_env.sh`: 加入明確 assertion，確保 Android.mk 保留上述 compiler guard。
  - Commit `a29e96f77ad1078cb38bd2e922e20aeb0ebf7982` — Check Android pointer-type warning policy.

### Recursive impact review

- 重新核對 `VkPhysicalDevice` 的選取／儲存、device creation、surface capability queries、GPU geometry、pipeline layout、opaque graphics pipeline、HOSIERY pipeline、per-frame resources 與相關 call sites；修正後所有已檢查呼叫均以 handle value 傳遞，未發現第二個相同 pointer-to-handle 誤用。
- 核對 pipeline factory 的參數檢查與第一個 physical-device query，確認修正消除傳入錯誤型別的來源；不是調整 Vulkan API signature，也沒有把 handle 改成 pointer parameter。
- 核對 teardown：GPU geometry、HOSIERY／opaque pipelines、frame resources、query pools、pipeline layout、shader modules、frame slots、framebuffers、render pass、swapchain、device、surface 與 instance 的 cleanup path。此次未改變任何 object owner、creation/destruction order、in-flight synchronization 或 partial-failure cleanup。
- 未改變 render-pass／pipeline state、opaque/HOSIERY draw order、per-leg far-to-near selection、back-face/front-face passes、blend/depth state、shader/SPIR-V ABI、geometry packing/upload、CPU simulation、input/lifecycle、assets 或 package metadata；只新增 Android C compiler pointer-type error policy。
- 依 `docs/android/legacy/SILK_REF.md` §4.4 與 `silk.html` 的 camera-relative stocking render-order expression 核對，這次沒有改動 legacy-observable transparency ordering／material intent。未將舊 D3D11 implementation 當成 Android Vulkan evidence。

### Verification and limitations

- 已讀取本文件規定的 `WORK_PROMPT.txt`、`LAST_WORK_REPORT.md`、`WORK_STATUS.md`、`tests/compile.log` 與 `tests/debug.log`；兩份 test logs 均保持原樣，沒有人工追加或覆寫。
- 已讀取相關 legacy reference、`silk.html` 對應段落、Vulkan guide、implementation plan/detail、pipeline header/implementation、smoke initialization/teardown 與 Android.mk/checker。
- 已從 GitHub 讀回修正後 source、Android.mk 與 checker，確認呼叫端傳值且兩個 compile-time guard 存在。
- 已以本機 Clang 最小 C typedef fixture 驗證：正確傳入 `VkPhysicalDevice` 可通過；傳入 `&VkPhysicalDevice` 在 `-Werror=incompatible-pointer-types` 下會成為 compile error。這是 compiler-flag／型別規則測試，不是本專案 NDK build。
- 此執行環境沒有 local repository checkout、pinned Android NDK／SDK、MSYS2 CLANG64、PowerShell 或 adb；完整 `bash -n`、`scripts/check_android_env.sh --build`、NDK Debug／Release build、APK package/signature audit、install/launch、Vulkan validation layers 與實機測試均未執行。不得將修正後 source 標示為 build-PASS 或 device-PASS。
- 現存 `tests/compile.log` 是修正前 build，仍保留其 warning；`tests/debug.log` 是本輪問題發生時提供的裝置紀錄，結尾沒有 SESSION_END。必須以修正後的 exact branch HEAD 重新建置、安裝並收集新的 device log；若仍退出，需同時取得 Android tombstone／logcat fatal-signal stack，才能繼續定位。


## 45. 2026-12-25 移除 NativeActivity deprecated app_dummy 用法與 NDK header warning

> 歷史記錄註記：本節撰寫時引用的 139-line compile log／55-line debug log 已由後續使用者提供的 snapshot 取代；目前檔案分別為 102／410 lines。此節保留當時的證據與結論，不再代表最新 log 狀態。

### Root cause and official NDK contract

- `tests/compile.log` 為 139 lines，NDK revision `30.0.16248370`。`android_entry.c` 的 `app_dummy();` 呼叫產生 `-Wdeprecated-declarations`；同一個 NDK header 中 `void app_dummy();` 的舊式非 prototype declaration 另產生 `-Wstrict-prototypes`。第二個 warning 來自 NDK header，不是 project 自有 function declaration。
- Pinned NDK r30 的 `sources/android/native_app_glue/Android.mk` 已匯出 `LOCAL_EXPORT_LDFLAGS := -u ANativeActivity_onCreate`，藉 linker undefined-symbol option 保留 NativeActivity glue entry。現有 app `Android.mk` 已用 `LOCAL_STATIC_LIBRARIES := android_native_app_glue` 並 import 此 module，因此不需要再呼叫 `app_dummy()` 來 anchor static library。
- NDK r30 header deprecated attribute 的原文：`Calls to app_dummy are no longer necessary.`
  - 核實翻譯：不再需要呼叫 `app_dummy()`。
  - Official header: https://android.googlesource.com/toolchain/prebuilts/ndk/r30/+/refs/heads/androidx-lifecycle-release/sources/android/native_app_glue/android_native_app_glue.h
- Clang Compiler User's Manual 的 **Controlling Diagnostics via Pragmas** 說明 diagnostic pragma 可限制 warning policy 到局部區段，push/pop 會保存並還原先前 diagnostic state。URL: https://clang.llvm.org/docs/UsersManual.html#controlling-diagnostics-via-pragmas
- NDK r30 module 的原始 build flag：`LOCAL_EXPORT_LDFLAGS := -u ANativeActivity_onCreate`
  - 意義：向 consuming target 匯出 linker 的 `-u` 選項，要求保留 `ANativeActivity_onCreate` symbol。
  - Official module Android.mk: https://android.googlesource.com/toolchain/prebuilts/ndk/r30/+/refs/heads/androidx-lifecycle-release/sources/android/native_app_glue/Android.mk

### Changes

- `src/platform/android/android_entry.c`
  - 移除 `android_main()` 中唯一的 `app_dummy();` 呼叫。
  - NDK header include 前後使用 Clang diagnostic push/pop，只在該 include scope 忽略 `-Wstrict-prototypes`，處理 NDK r30 header 自身的舊式 prototype。沒有全域關閉 warning，也沒有忽略 deprecated warning。
  - Commits `d8c8d935843837a878a566a4fe1988be5673cc78`、`39faef1e0abbe73327961c47f7dc31c94ed585fc`（補充 pragma scope 註解）。
- `scripts/check_android_env.sh`
  - 確認 NDK `android_native_app_glue/Android.mk` 存在且匯出 `-u ANativeActivity_onCreate`。
  - 確認 app target 繼續 link/import `android_native_app_glue`、header-local pragma 存在，且 `android_entry.c` 不再呼叫 `app_dummy()`。
  - Commits `8c6ad09bfd220358f87411e1fce53372a69c484a`、`fdea9aae049dfefddb0a889f96c46e8e1444b7b7`、`fc704f5bbfa72e5e876318fc3378619d864872f2`。
- `docs/android/IMPLEMENT_DETAIL.md`: 補充 NDK linker retention 及 warning scope 規則。Commit `17e67db0227ae7efb78cacc600e6412fa4465845`.
- `docs/android/IMPLEMENT_PLAN.md`: 補充 NativeActivity entry 的 NDK r30 linker retention contract，並將 entry 語意更正為 NativeActivity 而非 JNI。Commits `e3efda98d3afac705916fbdea8d27b9907d7fafe`、`66c0e70e918e11c045bd2b46f922187e154a0d11`.
- `android/jni/Android.mk`、`android/jni/Application.mk` 不需修改：既有 static glue import 與 NDK toolchain 設定已正確；此次加入 checker 防止未來意外移除。

### Recursive impact review

- 確認 `android_main(struct android_app *)`、NativeActivity callback fields、poll loop、command/input handlers 與所有 lifecycle owner 不依賴 `app_dummy()` 的執行副作用；它只是舊 linker anchor。
- 確認 app target 保持 `LOCAL_STATIC_LIBRARIES := android_native_app_glue` 及 `$(call import-module,android/native_app_glue)`；NDK r30 module 自身的 exported linker flag 保留 `ANativeActivity_onCreate`，沒有改用 `LOCAL_WHOLE_STATIC_LIBRARIES`、複製 glue source 或修改 NDK 安裝內容。
- 確認 `-Wstrict-prototypes` 只在 `android_native_app_glue.h` include 範圍局部忽略；專案自有 C files 的 `-Wall -Wextra -Wpedantic` 與 warning policy 不變。沒有加入 `-Wno-deprecated-declarations` 或全域 `-Wno-strict-prototypes`。
- 檢查 NativeActivity manifest/library name、Android.mk source graph、Application.mk C11/ABI/optimization flags；沒有修改 app entry symbol、ELF export configuration、runtime dependencies、lifecycle/input、Vulkan renderer、CPU simulation 或資產。
- `tests/compile.log`、`tests/debug.log` 均保持原樣；沒有用舊 log 冒充修正後 NDK/device evidence。

### Verification and limitations

- 已讀取完整 `tests/compile.log`（139 lines）與 `tests/debug.log`（55 lines），以及既有工作報告、工作狀態、WORK_PROMPT、Android implementation plan/detail。
- 已核實官方 NDK r30 header 的 deprecated attribute，及同版 `android_native_app_glue/Android.mk` 的 exported linker flag；來源網址如上。
- 已以本機 Clang 最小 C fixture 測試：局部 pragma 可抑制 NDK header 的 `-Wstrict-prototypes`；若保留 deprecated call，`-Werror=deprecated-declarations` 仍會使 compilation 失敗。這不是本專案 NDK compilation。
- 已從 GitHub 讀回修改後的 entry source、environment checker 及文件；source 不再包含 app-side `app_dummy()` 呼叫，linker anchor 與 static-module assertions 已加入 checker。
- 完整 `bash -n scripts/check_android_env.sh`、`scripts/check_android_env.sh --build`、NDK Debug/Release build、APK packaging/link-symbol audit、實機 install/launch 均未執行。此環境沒有 repository checkout、NDK/SDK、MSYS2 CLANG64 或 adb；因此不能聲稱 warnings 已由本專案完整 NDK build 驗證為零。
- 下一次在 pinned NDK r30 host 執行 environment checker 及 Debug/Release rebuild；檢查 `android_entry.c` 不再出現這兩項 warnings，並確認 final shared library 仍匯出 `ANativeActivity_onCreate`。不要覆寫舊 `tests/compile.log`，須由真實新 build 產生新 log。



## 46. 2026-12-25 修正 garment drag 的第二指 camera handoff 與移除 zoom factor 政策界限

### Root cause

- NativeActivity 在 ACTION_DOWN 以 CPU nearest-surface picker 決定 owner，之後固定 pointer stream owner；STOCKING／SKIRT drag 會把 gesture state 設成 `SURFACE_OWNED_UNTIL_UP`。原 `silk_touch_gesture_handle(POINTER_DOWN)` 對該 mode 直接 consume，因此使用者在裙子／絲襪上拉扯時加入第二指，camera pinch 永遠不會啟動。
- Legacy `silk.html` 的 capture-phase `pointerdown` 在第二個 touch contact 加入時，先 release active garment drag，再建立兩指 camera gesture。這證實應採用明確的 gesture handoff，而不是 MOVE 時重新 picking。
- Camera core 在 zoom、pan、roll-anchor 及 orthographic MVP 中以 `SILK_CAMERA_MIN_ZOOM_FACTOR=1`、`SILK_CAMERA_MAX_ZOOM_FACTOR=8` 驗證倍率，因此預設倍率 1 無法再 zoom-out，且累積縮放被固定範圍限制。

### Changes

- `src/touch_gesture.h/.c`：新增 `silk_touch_gesture_take_over_surface_with_camera_pair`。只接受 SURFACE_OWNED stream、恰好兩個有效 pointer、原 captured pointer ID 仍存在且符合 DOWN 保存的 ID；使用當前 event 座標建立 TWO_POINTER state，錯誤輸入 failure-atomic。
- `src/platform/android/android_input.c`：只有 active STOCKING_DRAG／SKIRT_DRAG 的 ACTION_POINTER_DOWN 且 pointer_count 恰為 2 才嘗試 handoff。先驗證 pair，再呼叫 `silk_core_app_end_drag`；成功後才清除 captured pick／drag pointer 並切換 CAMERA owner。Handoff event 不重新 pick、不重複 dispatch、不同時更新 garment target 與 camera。BLOCKED／INVALID 不會進入此路徑；end-drag failure 會還原 gesture state。Debug 新增 `CAMERA_GESTURE_TAKEOVER` 與對應 DRAG_END reason。
- `src/camera.h/.c`：移除 [1,8] policy constants。zoom 計算在 double 中進行，僅接受正有限 float 倍率；候選倍率需保持 orthographic projection scales 與目前 viewport 下的完整 MVP 可表示，並且焦點保持有限。不能表示的候選狀態以 failure-atomic 方式拒絕，不設定任意的最小／最大倍率。Wheel 每事件 delta 的 ±500 guard 保留，因它限制單一 event 的指數增量，不是累積 zoom factor 上限。
- `tests/android/android_touch_gesture_test.c`：加入低於 1 及高於 8 的 pinch、anchor preservation、garment owner handoff、pointer ID reorder、錯誤 captured ID rejection、POINTER_UP no-promotion，以及 projection underflow／overflow 的 atomic rejection fixtures。
- `scripts/check_android_env.sh`：加入 handoff API／adapter／test／Debug diagnostic 的靜態 contract assertions，並禁止重新引入舊 zoom policy constants。
- `docs/WORK_PROMPT.txt`、`docs/android/IMPLEMENT_DETAIL.md`、`docs/android/IMPLEMENT_PLAN.md`：同步 owner handoff 條件、遮擋 fail-closed、pointer lifecycle 與無任意 zoom factor bounds 的數值規格。
- 原始 `tests/compile.log`、`tests/debug.log`、`tests/test_draw_debug2.jpg` 均未修改。

### Commits

- [fbc0af41c09cfec279622e3eb6b590a0ed56a837](https://github.com/einekuhmachtmuh/silk/commit/fbc0af41c09cfec279622e3eb6b590a0ed56a837)：handoff、camera zoom range removal、portable tests 與 static checker。
- [db34c3c2998d3754d1b89c872d650ffae0c061ec](https://github.com/einekuhmachtmuh/silk/commit/db34c3c2998d3754d1b89c872d650ffae0c061ec)：保留舊倍率計算 anchor，並在完成焦點計算後才發布新 zoom factor。
- [a862f107757c8ca84accbde1d6ff461e2504f26b](https://github.com/einekuhmachtmuh/silk/commit/a862f107757c8ca84accbde1d6ff461e2504f26b)：增加完整 orthographic MVP 可表示性驗證，並調整極端值 regression fixtures。

### Recursive impact review

- **Input owner:** 每段 pointer stream 仍只有 ACTION_DOWN 一次 CPU pick；ACTION_MOVE 不 re-pick。新增交接僅作用於已成功建立 backend 且仍有 active drag pointer 的 STOCKING／SKIRT owner；背景 CAMERA 仍走原雙指路徑。BLOCKED／INVALID、viewport invalid、pointer ID 不一致、第三指及 non-finger event 不會取得 camera owner。
- **Pointer ordering/lifecycle:** takeover 依 pointer ID 而非 event index 驗證，pair 初始化後 MOVE 仍以 ID 重排。Camera pair 的 POINTER_UP 進入 IGNORE_UNTIL_UP，不將剩餘 pointer promotion 為單指；ACTION_CANCEL、focus loss、pause/resume/stop、window teardown 沿用原 cancellation path。
- **Solver lifecycle:** takeover 成功前不清除 active drag；`silk_core_app_end_drag` 成功才清除 adapter drag pointer。Stocking patch 保留既有 release-settling semantics，skirt drag 正常釋放 weighted pins。切換完成後不再更新 garment drag target。
- **Camera math:** 保留 orthographic projection、cursor/centroid anchor preservation、screen-right/up pan、yaw/pitch/roll、camera.distance 不變。舊 [1,8] policy bounds 移除；wheel delta ±500 為 event-size guard。超出 positive finite float、projection scale、完整 MVP 或焦點可表示範圍時拒絕該次 candidate，不發布部分 camera state。
- **Renderer/scene:** 未改 scene geometry、surface pick precedence、occlusion classification、drag plane、solver internals、Vulkan resources、shader ABI、draw ordering 或 Android.mk source graph。MVP now rejects orthographic scale underflow/overflow before producing a degenerate transform.
- **Documentation/tests:** 更新工作合約、plan/detail/status；兩份保存 log 與實機圖保持原樣。新增 regression fixtures 目前只是 source，沒有標為 PASS。

### Verification boundary

- 已從 GitHub 讀取指定分支的 `WORK_PROMPT.txt`、工作狀態、implementation plan/detail、legacy `SILK_REF.md`、`silk.html` 對應 pointerdown／zoom 段落、修改前後 source、touch tests、environment checker 與兩份 logs。
- `tests/compile.log` 為 156 lines，記錄 NDK r30／API 31／arm64-v8a Debug compile/link、SPIR-V 1.3 validation、APK alignment、v3 signing 及 ELF/payload checks；本次檢視未發現 warning/error/failure 字串。它是本輪 source commits 之前的 snapshot，不能證明目前 code 已建置。
- `tests/debug.log` 為 171 lines，記錄 Mali-G57 MC2 上 renderer initialization 及 CAMERA／STOCKING_DRAG／SKIRT_DRAG／BLOCKED owner events；沒有 pinch zoom、second-pointer takeover 或新 diagnostic 的記錄。使用者另行回報 camera rotation、stocking drag、skirt drag 原操作正常；`tests/test_draw_debug2.jpg` 顯示近距離裁切，支持需要預設 zoom-out 能力。
- 此環境沒有 branch checkout，container 對 GitHub 的 DNS lookup 失敗，因此未執行 `scripts/test_android_touch.sh`、`scripts/test_android_core.sh`、`scripts/check_android_env.sh`、ASan／UBSan、NDK Debug/Release build、APK install／launch 或本輪實機互動測試。Branch tree 目前也沒有 `.github/workflows/` workflow 可供自動 CI 驗證。
- 所有新增 regression fixtures 都尚未執行，不標示 PASS；build/debug logs 是本輪 source change 前的 baseline，沒有被偽裝成新驗證結果。
- 後續需在使用者的 pinned NDK r30 host 重新執行 host touch/core runners 與 environment checker、重建 exact branch HEAD 的 Debug APK，再在裝置測試：背景雙指、裙子 drag 中加入第二指、絲襪 ordinary/rise drag 中加入第二指、遮擋區不可 camera takeover、pointer-up 不 promotion、zoom_factor <1 與 >8、極端倍率 rejection 及 anchor continuity。新 Debug log 應能觀察 `CAMERA_GESTURE_TAKEOVER`。

## 47. 2026-12-25 Vulkan scene vertex ABI-v2 data plumbing

### Implementation

- `src/renderer/vulkan/scene_abi.h` advances `SILK_VK_SCENE_ABI_VERSION`
  to 2 and defines a 48-byte interleaved vertex: position vec3 @0,
  normal vec3 @12, UV vec2 @24, layout auxiliary vec4 @32. Frame UBO and
  material push-constant layouts remain 160 and 32 bytes.
- `scene_geometry_pack.c` copies UV for all meshes, maps
  ABDOMEN_HEIGHT `height_above_band` to auxiliary.x, maps HOSIERY
  `rest_wale` to xyz and `stretch` to w, and zeroes other auxiliary data.
  Construction and packed validation reject non-finite new fields.
- `scene_graphics_pipeline.c` declares four attributes and queries vertex
  input limits plus R32G32B32, R32G32 and R32G32B32A32 vertex-buffer format
  support. `scene_gpu_geometry.c` derives allocation/copy sizes from
  `sizeof(*vertices)`, so per-slot allocations and dynamic updates follow
  the new stride without hard-coded byte changes.
- `tests/android/android_core_app_test.c` adds mapping checks for UV,
  abdomen-height, HOSIERY rest-wale/stretch, runtime ABI version query and
  failure-atomic rejection of non-finite UV/height/stretch. The core host
  runner now links `scene_abi.c` so the runtime query is tested.
- `scripts/check_vulkan_shader_abi.py` emits manifest schema v2 and
  distinguishes the current shader's reflected inputs (locations 0/1) from
  the pipeline's four supplied vertex attributes (locations 0–3).
  `scripts/check_android_env.sh` asserts the C layout, formats, pipeline
  attributes, manifest distinction, runtime ABI query and malformed-data test.
- No GLSL source, texture, push-constant, frame UBO, Vulkan synchronization,
  render-pass, depth/blend/cull state or material parameter changed. The
  current shader still consumes only position/normal; this is data plumbing,
  not visible HOSIERY material/shading implementation.

### Recursive impact review

- **CPU scene ownership:** source mesh arrays remain authoritative and
  non-owning in the inventory. The packer creates an owned snapshot and does
  not retain CPU pointers. Existing topology/layout keys and mesh-local
  index ranges are unchanged.
- **Attribute semantics:** auxiliary meaning is selected by existing
  vertex_layout. Abdomen and HOSIERY data are not conflated; zeroing occurs
  before the layout-specific write. Finite checks cover all new fields in
  construction and packed validation.
- **GPU upload:** combined vertex/index buffer uses sizeof-based byte counts
  for initial allocation, per-slot copies and dynamic updates. Index offsets
  are recalculated from vertex_count × 48 bytes. Index data, index type,
  per-mesh first-index/vertex-offset and draw order remain unchanged.
- **Pipeline/shader interface:** locations 0/1 retain their original formats
  and offsets; new formats/locations 2/3 are declared as pipeline inputs.
  Current SPIR-V still reflects only locations 0/1; manifest schema v2 records
  these separately so pipeline layout is not misreported as shader interface.
  Device format support is queried before pipeline creation.
- **Memory/performance:** vertex payload increases 2× from 24 to 48 bytes,
  including non-HOSIERY vertices. No speedup is claimed. Measure memory
  footprint, upload bytes/duration and target-device sustained rendering
  before deciding whether a split stream is warranted.
- **Visual/material:** shaders and draw state are unchanged; no screen
  appearance change is intended. UV/wale/stretch are not consumed by shader,
  and no 120D optical parameters are inferred or fabricated.
- **Build/test graph:** no new translation unit or Android.mk entry was
  added; shader manifest/checker and core host fixture changed. Saved logs
  and real-device images remain untouched.

### Verification boundary

- Source:
  [5375c205268f05259f6e1f2467a9f9186f92d335](https://github.com/einekuhmachtmuh/silk/commit/5375c205268f05259f6e1f2467a9f9186f92d335)
  — ABI-v2 layout, packer and Vulkan pipeline attributes.
- Regressions:
  [8aedd7376d7da4aeb071ba324b75037c64fee595](https://github.com/einekuhmachtmuh/silk/commit/8aedd7376d7da4aeb071ba324b75037c64fee595)
  — host packing tests, malformed-data rejection, shader manifest and
  environment assertions.
- Manifest clarification:
  [14bbc1177f555627bd3d6d3a0198c1ab42ea1572](https://github.com/einekuhmachtmuh/silk/commit/14bbc1177f555627bd3d6d3a0198c1ab42ea1572)
  — schema v2 separates active shader inputs from pipeline vertex attributes.
- Existing `tests/compile.log` (156 lines) and `tests/debug.log`
  (171 lines) predate ABI-v2; neither verifies current ABI-v2 build, upload or
  rendering. This environment has no checkout/NDK/SDK/MSYS2 CLANG64/adb and
  branch has no `.github/workflows/`; therefore host tests, checker, shader
  build/reflection, NDK Debug/Release builds, APK packaging, validation layers
  and Mali-device tests were not run. No PASS is claimed.

- Host-runner contract follow-up:
  [877e661b7cf9e1077c4ad7808df75cf8acd6571c](https://github.com/einekuhmachtmuh/silk/commit/877e661b7cf9e1077c4ad7808df75cf8acd6571c)
  — `test_android_core.sh` now compiles `scene_abi.c`; host fixture verifies
  `silk_vk_scene_abi_contract_version()` equals the declared ABI macro.
  Zoom numeric-boundary fixtures now set explicit overview heights so both
  projection underflow and overflow cases deterministically hit the relevant
  representability boundaries.

## 48. 2026-12-25 修正 renderer_pick.c 的舊 zoom 常數引用

### Root cause

- 前一輪移除 `SILK_CAMERA_MIN_ZOOM_FACTOR` 與
  `SILK_CAMERA_MAX_ZOOM_FACTOR`，改以正有限倍率及 orthographic MVP
  representability 管理 zoom。
- `src/renderer_pick.c` 的
  `silk_renderer_build_pointer_ray` 仍引用兩個已刪除的 macro，
  因此該獨立 translation unit 在 NDK compile 時出現
  `use of undeclared identifier`。這是 source consistency 漏改，
  不是 NDK／Clang 不支援該語法，也不是應重新定義舊 macro。
- 該 ray builder 已先檢查 `zoom_factor` finite；修正為再檢查
  `zoom_factor > 0`，與 camera core 的數值契約一致。Ray 的
  orthographic height 仍為 `overview_height / zoom_factor`。

### Changes

- `src/renderer_pick.c`：以 `camera->zoom_factor <= 0.0f` 取代
  已刪除的 min/max macro 檢查；前面的 `isfinite` guard 保留。
- `tests/android/android_core_app_test.c`：新增
  `silk_test_pointer_ray_zoom_range`，檢查 zoom factor 0.5 與 10
  都可建立 pointer ray，且 ray origin 的橫向位移符合目前
  orthographic view height；zero factor 被拒絕且不修改輸出 ray。
- `scripts/check_android_env.sh`：將舊 macro consistency check
  擴大至整個 `src/` 下所有 C/H 檔，並檢查 pointer-ray regression
  已納入 core host test。
- 本輪未修改 camera zoom API、zoom range、gesture owner、scene、
  renderer ABI、shader、Android.mk、APK packaging 或原始 logs。

### Verification boundary

- 已讀取 `docs/WORK_PROMPT.txt`、`docs/LAST_WORK_REPORT.md`、
  `docs/android/WORK_STATUS.md`、完整 102-line
  `tests/compile.log` 與 410-line `tests/debug.log`，並查閱
  `docs/android/legacy/SILK_REF.md` 的 orthographic zoom／ray
  語意及 `silk.html` 的 `zoomAt`／`placeZoom` 實際程式。
- Repository 的既有 `tests/compile.log` 是 NDK r30／API 31／
  arm64-v8a Debug build/package 成功的先前 snapshot，包含
  `renderer_pick.c` compile line，但沒有本次回報的錯誤；使用者
  貼出的錯誤尚未寫入 repository log。該舊 log 不驗證本次修正。
- 新增 regression 與全 source checker assertion 尚未執行。
  目前執行環境沒有 repository checkout、NDK／SDK、MSYS2 CLANG64
  或 adb，故未執行 POSIX host core runner、environment checker、
  NDK Debug/Release build、APK packaging 或實機測試；不標示 PASS。
- 下次在 pinned host 執行 `scripts/test_android_core.sh`、
  `scripts/check_android_env.sh`，再重跑 NDK Debug build。若 build
  成功，需以新的實際輸出取代 `tests/compile.log`，不可沿用舊
  successful snapshot。


## 49. 2026-12-25 修正 Android preflight 偵測到的 Win32 舊 zoom macro 引用

### Root cause

- 使用者貼出的失敗發生於 `scripts/build.sh` 呼叫 environment preflight 的第 42 行；真正失敗階段是 checker 的 repository source consistency check，不是 NDK／Clang 語法解析。
- 上一輪已修正 Android picker 的 `src/renderer_pick.c`，但全樹 C/H 掃描也會涵蓋未納入 Android target 的 `src/win32_app.c`。
- 該檔 `silk_win32_run_input_integration_tests()` 的 wheel regression assertion 仍比較已移除的 `SILK_CAMERA_MIN_ZOOM_FACTOR` 與 `SILK_CAMERA_MAX_ZOOM_FACTOR`。這是唯一剩餘的 tracked `src/**/*.c`／`src/**/*.h` 命中。
- `android/jni/Android.mk` 沒有編譯 `win32_app.c`；它不會造成 Android translation unit 的 undeclared-identifier error，但 checker 的全 source contract 會正確拒絕殘留引用。不能藉由縮小掃描範圍或重新定義舊 macro 來掩蓋它。

### Changes

- `src/win32_app.c`：加入 `silk_math.h`，將 Debug mouse-wheel integration assertion 改為檢查 zoom factor finite、positive，且正向 wheel event 後倍率確實增加。這驗證 shared camera contract 與事件效果，不再假設累積 zoom factor 有固定上限。
- `scripts/check_android_env.sh`：保留整個 `src/` 的 C/H 掃描；改為輸出 grep 命中的檔案與行號，並區分「沒有命中」與 grep 掃描錯誤，避免把掃描失敗當成通過。
- 更新本節狀態及本報告。沒有修改 camera API／數值政策、Android.mk source graph、touch ownership、renderer、Vulkan ABI、shader、assets 或 saved logs。

### Recursive impact review

- **Camera contract:** `camera.c` 的 zoom 驗證仍是正有限 float，zoom wheel 的單次 event delta guard 仍獨立限制每次輸入；本次沒有增加累積 zoom min/max。
- **Win32 adapter:** 修改位於 Debug-only input integration test，不改 WM_MOUSEWHEEL routing、ScreenToClient、client bounds、pointer ownership 或 camera update implementation。新 assertion 以 wheel 前倍率作比較，正向 delta 的預期增加與 `silk_camera_zoom_at()` 的正指數方向一致。
- **Android build graph:** Android.mk 仍不編譯 `win32_app.c`；Android source list、NDK flags、link dependencies、APK packaging 與 runtime assets 不變。全 source scan 仍涵蓋此 adapter，確保共用 camera header 移除舊識別符後所有 C/H source 一致。
- **Tests/checker:** Android core regression 原有 0.5／10 ray test 未更動；新 Win32 assertion 不等於已執行 Win32 integration test。checker 新增路徑／行號診斷，不放寬舊 macro prohibition。
- **Legacy reference:** `silk.html` 的原始 UI 仍 clamp zoom 到 [1,8]；本 branch 的 WORK_PROMPT 明確要求 native zoom 不設累積倍率界限，因此 native Win32 regression 應驗證 positive finite contract，而不是複製舊 HTML policy。

### Evidence and verification boundary

- 已重新讀取 `docs/WORK_PROMPT.txt`、前一版 `docs/LAST_WORK_REPORT.md`、`docs/android/WORK_STATUS.md)，以及完整 `tests/compile.log`（102 lines）與 `tests/debug.log`（410 lines）。
- 已檢查 `src/` 下全部 67 個 tracked C/H files：修改前唯一仍引用舊 zoom identifiers 的檔案是 `src/win32_app.c`，位置在 wheel integration test；`renderer_pick.c`、camera core 及其餘 source 均沒有此引用。
- 已讀取 `android/jni/Android.mk`、`scripts/test_android_core.sh`、`camera.c`、`silk_math.h)、`SILK_REF.md` 的 orthographic camera／ray sections，以及 `silk.html` 的 `placeZoom`／`zoomAt`／wheel implementation。
- `tests/compile.log` 是先前 NDK r30／API 31／arm64-v8a Debug build、SPIR-V validation、APK alignment/signature verification 的成功 snapshot；不包含這次 preflight failure，也不驗證本次修正。 `tests/debug.log` 是舊裝置 session，沒有本次程式變更的 runtime evidence。兩份 log 均未修改。
- 目前執行環境沒有 repository checkout、pinned NDK／SDK、MSYS2 CLANG64 或 adb。因此未執行 `bash -n`、`scripts/check_android_env.sh`、POSIX host tests、NDK Debug／Release build、APK packaging 或實機測試；不宣稱 PASS。GitHub source read-back 與檔案差異檢視只屬 source-level verification。
- 後續應在 pinned MSYS2 CLANG64 + NDK r30 環境執行 `bash -n scripts/check_android_env.sh`、`bash scripts/check_android_env.sh --build`，再重跑 Debug build。成功 build 後才以真實輸出更新 `tests/compile.log`；不得人工修改 log。

Commit: 本報告、工作狀態、source 與 checker 一併納入本次 branch commit。

## 50. 2026-12-25 ABI-v3 camera UBO 與 HOSIERY anisotropic dielectric shader

### 已完成 source changes

- `shaders/vulkan/scene.vert`：新增 ABI-v3 frame camera-forward direction；將 world normal 與 vertex auxiliary 的 rest-wale direction 傳到 fragment stage。UV attribute 仍由 pipeline 綁定，但 shader 尚未消費。
- `shaders/vulkan/scene.frag`：新增 HOSIERY 專用 anisotropic GGX NDF、height-correlated Smith masking-shadowing 與 Schlick Fresnel；以 normalized `-camera.forward` 作 constant orthographic view direction，以 rest-wale tangent 建立 wale/course frame。Opaque material 保留原 Lambert 路徑。
- `scene_abi.h`／`scene_frame_uniform.c/.h`：整體 scene ABI 升至 v3；vertex ABI 保持 48 bytes，frame UBO 由 160 bytes 擴為 176 bytes，新增 offset 160 的 camera_forward vec4。CPU builder 直接傳遞 normalized `camera.forward`，shader 使用其負向作 orthographic view direction，並保留 failure-atomic output。
- `android_vulkan_smoke.c`：把 provisional wale/course roughness 0.34/0.48 明確送入原有 push constants；preview opacity 0.50 與雙面 flag 不變。
- `check_vulkan_shader_abi.py`：manifest schema 3，檢查五個 UBO members、offsets、active vertex inputs 0/1/3、vertex-fragment varyings 1/2 及 176-byte frame block。
- `check_android_env.sh`：加入 ABI-v3 size/offset、camera-forward direction、anisotropic shader 與 rest-wale consumption 的 source checks。
- `android_core_app_test.c`：新增 normalized camera-forward direction regression，以及 non-unit vector failure-atomic rejection assertion。

### 影響與未變更項目

- Vertex payload、index topology、GPU geometry allocation、descriptor count、frame-slot ownership、fence lifecycle、pipeline count、render pass、draw order、alpha blend、cull mode、depth test/write、per-leg far/near ordering 均未改變。
- UBO range 使用 `sizeof(SilkVkFrameUniform)`，所以 frame slot 會依新 struct size 自動擴充；未發現需要手動改寫的 160-byte hard-coded allocation。
- 新 shader 沒有讀取 UV 或 stretch.w，沒有新增 texture、sampler、shadow resource、LUT、transmission/pore model 或新的 GPU pass。
- `F0=(0.04,0.04,0.04)`、roughness=(0.34,0.48) 均是 provisional uncalibrated appearance values，不代表黑色 120D hosiery 的實測物性。Preview alpha 仍不是孔隙率或透射率。
- 相機、絲襪、裙子操作邏輯沒有修改；使用者確認的 camera rotation、stocking drag、skirt drag 與 zoom 行為不受本次 shader source slice 改動。

### Verification boundary

- 已讀取 ABI-v2 source、frame UBO producer/consumer、pipeline layout、draw recording、shader ABI checker、Android environment checker、host core fixture、`IMPLEMENT_DETAIL.md`、`IMPLEMENT_PLAN.md`、hosiery rendering research、`WORK_PROMPT.txt`、`WORK_STATUS.md` 與上一份報告。
- 已檢視 `tests/test_draw_debug3.jpg`；它呈現 Android 實機 scene screenshot。使用者另確認相機旋轉、絲襪拉扯、裙子拉扯及解除縮放限制正常。最新 `tests/debug.log` 記錄 CAMERA、STOCKING_DRAG、SKIRT_DRAG、gesture takeover 與 pause/resume surface recreation。
- `tests/compile.log` 的 102-line NDK r30 Debug build/package 成功紀錄及 `tests/debug.log` 的 410-line runtime log 均早於本節 ABI-v3 shader source；它們不能驗證本節新增程式。
- 本環境沒有本地 repo checkout、pinned NDK/SDK、MSYS2 CLANG64 或 adb；未執行 `bash -n`、`check_android_env.sh`、`glslc`、`spirv-val`、ABI reflection、host tests、Debug/Release NDK build、APK package、Vulkan validation layers 或新實機 shader capture。沒有把 source commit 描述成 build/runtime PASS。
- 下一個實際驗證步驟是在 pinned MSYS2 CLANG64／NDK r30 執行 source checker、host core tests、Debug/Release shader compile + SPIR-V validation + ABI reflection，重新 package 並在 Android 12 裝置比較固定 light/camera/pose 的 HOSIERY near/mid/far captures。

Source commit sequence：`70629a0`（vertex shader）、`009a168`（fragment shader）、`dfc3bc3`／`d10b674`（scene ABI）、`e079159`（frame UBO builder）、`c6bf9ce`（material inputs）、`a67946e`（SPIR-V ABI checker）、`70e41bb`（host test）、`ecb1195`（environment checker）；文件與本節文件 commits 隨後加入。


## 51. 2026-12-25 current rollback baseline and UV knit-footprint implementation

### Accepted starting state

- This work resumes from the actual `native-armv8-dev` branch head
  `45078f613d3222c3d65774e7761b32fc904cf346` (`test log`). This is the
  selected post-rollback baseline; no later state is assumed.
- The latest accepted real-device image is
  `tests/test_shader_debug1.jpg` (blob
  `b40b8da9f16f87e415664deb17085b19fcd63bb9`). It visibly contains
  directional HOSIERY highlights. The user's acceptance that hosiery
  reflection rendering succeeds is retained. The close-up is not evidence of
  calibrated BRDF/BTDF, all camera angles, every distance, or every device.
- At that baseline, `tests/compile.log` is 99 lines (blob
  `3c337dcf46cd16588850c954378114e828b2df66`). It records Vulkan GLSL
  compilation, SPIR-V 1.3 validation/reflection, ARM64 NDK Debug compilation
  and linking, APK packaging, zip alignment and v3 signature verification.
  It does not validate the source changes in this section.
- At that baseline, `tests/debug.log` is 285 lines (blob
  `3acbee7e914cbcc15cbab2f786f5af57556adf3a`). It records Xiaomi
  22041219NY / Android 12 API 31 / Mali-G57 MC2 / Vulkan 1.1.177,
  renderer initialization, surface recreation, lifecycle and input-owner
  events, and a normal session end. It predates this source change.
- Both evidence files and the accepted image are read-only in this work slice.
  No log or image was rewritten.

### Implementation

- Activated the existing UV attribute (location 2, byte offset 24) in
  `scene.vert`, forwarding it as location 3 to `scene.frag`. No C vertex
  layout change was required: the 48-byte ABI-v2 vertex stream and C scene
  ABI version 3 already carried and bound UV.
- Added two HOSIERY-only periodic lanes based on the existing chart:
  course/loop phase `v*660 + 0.24*cos(2π*u*242)`, and wale/rib phase
  `u*189 + 0.13*cos(2π*v*82)`. Here u is circumferential and v is axial.
  Frequencies are legacy visual priors, explicitly uncalibrated and not
  inferred from 120D.
- Each lane uses fragment `fwidth` and separate fundamental/second-harmonic
  attenuation to estimate a mean and non-negative variance proxy. A small
  weighted mean modulates base colour; each lane's variance broadens its own
  provisional roughness axis. The variance model is a low-order analytic
  approximation, not exact integration of the legacy bands.
- Preserved the existing anisotropic GGX/Smith/Schlick reflection structure,
  provisional F0, opaque Lambert path, preview alpha output, source-over
  blend, depth contract, leg far/near ordering, two face passes and current
  Debug CPU/GPU profiling.
- Updated `scripts/check_vulkan_shader_abi.py` to reflect active UV input
  and varying locations. Its manifest schema is now 4; the C scene ABI
  remains 3. Updated `scripts/check_android_env.sh` to require the UV
  forwarding and periodic moment path.
- Updated `IMPLEMENT_PLAN.md`, `IMPLEMENT_DETAIL.md`, this status file,
  `HOSIERY_DENIER_AND_RENDERING.md` and the fully rewritten
  `docs/LAST_WORK_REPORT.md`.

### Recursive impact review

- Geometry producer: the stocking chart already writes normalized u/v
  coordinates; adjacent rows define rest-wale orientation. No geometry
  generation, UV seam, stretch simulation or topology change.
- CPU/GPU data: the packer already copies UV into `SilkVkSceneVertex`;
  location 2 was already described as `R32G32_SFLOAT` by the pipeline.
  No C ABI, upload buffer, memory allocation or vertex stride change.
- Shader/pipeline: only the active stage interface and HOSIERY fragment
  response change. Opaque Lambert does not consume UV. UBO, descriptor,
  push constants, pipeline count, blend/depth/cull state, render-pass
  attachments and transparent draw ordering remain unchanged.
- Runtime: no frame-slot, fence, semaphore, swapchain, lifecycle,
  simulation order, derived-data, input owner, picking or skirt interaction
  changes. No new draw pass, texture, descriptor, image or APK asset.
- Research/claim boundary: UV frequencies and response gains are provisional
  appearance controls. No physical yarn construction, knit gauge, 120D
  opacity, pore fraction or transmission is inferred. The single accepted
  image establishes visible reflection only in that capture.

### Verification boundary

- This execution used GitHub repository file access and Git object APIs.
  No local checkout, pinned NDK `glslc`, `spirv-val`, MSYS2 CLANG64,
  Android SDK/Build-Tools, PowerShell or adb was available.
- Text-level source assertions were evaluated while preparing the edits.
  The modified environment checker and reflection checker themselves were
  not executed; Bash syntax, GLSL compilation, SPIR-V validation/reflection,
  host regression, full environment checks, Debug/Release APK builds,
  validation layers and physical-device capture were not run.
- The baseline `compile.log`, `debug.log` and
  `test_shader_debug1.jpg` remain unchanged and are not presented as
  evidence for the new shader source. Do not mark this commit build-PASS or
  device-PASS until the pinned build and a new Android capture succeed.
- Next verification: run the full CLANG64 host regression and
  `bash scripts/check_android_env.sh --build`, then the pinned NDK Debug
  and Release builds. Install the resulting Debug APK and capture matched
  near/mid/far HOSIERY views with fixed camera, lighting, pose, exposure,
  background and stretch.

- Source implementation commit: `8840a01f54a37483b6388b6b33a1e348b5f30edc` — UV periodic HOSIERY knit-footprint aggregation; report link is recorded in `docs/LAST_WORK_REPORT.md`.


## 52. 2026-12-25 NDK native_app_glue warning-scope correction

- Read WORK_PROMPT, prior LAST_WORK_REPORT, WORK_STATUS, complete
  tests/compile.log (282 lines) and tests/debug.log (285 lines). Both saved
  logs remain unchanged.
- compile.log records NDK r30.0.16248370, Windows/MSYS2 host, arm64-v8a,
  API 31 Debug. It has 26 NDK glue warnings: 2 strict-prototypes,
  2 unused-parameter, 22 format-pedantic. The glue archive and application
  shared library are built; APK alignment, v3 signing and final verification
  succeed. No compiler error or make failure is recorded.
- Application.mk: remove global APP_CFLAGS. Android.mk: scope
  -std=c11 -Wall -Wextra -Wpedantic to silk_android LOCAL_CFLAGS. Keep
  APP_CONLYFLAGS += -O3 and glue linkage/retention unchanged.
- check_android_env.sh: reject global APP_CFLAGS and require the local flags.
- Updated Plan §28, Detail §22.18, this status and the full work report.
- Recursive review found no change to C source, NDK source, entry point,
  static glue linkage, linker flags, ABI, runtime lifecycle, Vulkan,
  assets or APK packaging.
- GitHub source-level checks only. Bash, NDK Debug/Release and device
  verification were not run. Fresh compile.log must be produced by the
  pinned build; do not claim warnings eliminated until verified.

## 53. 2026-12-25 HOSIERY stretch-driven periodic lane weighting

- Source changes: `shaders/vulkan/scene.vert` forwards the existing
  HOSIERY `auxiliary.w` scalar as location 4; `scene.frag` receives the
  matching float and uses it only to blend the footprint-filtered periodic
  course/wale mean toward the wale/rib mean.
- The transition uses the legacy `silk.html` visual weighting shape
  `0.55 * smoothstep(0.65, 1.8, pull)`, with the native input clamped to
  [0, 5]. It does not copy the legacy band function. Only the small periodic
  base-colour modulation changes; roughness, F0, alpha/opacity, blend/depth,
  leg ordering and back/front passes remain unchanged.
- `scripts/check_vulkan_shader_abi.py`: scalar 32-bit float reflection at
  vertex output / fragment input location 4; manifest schema 5 identifies
  the varying source. `scripts/check_android_env.sh` enforces the new
  source/reflection/manifest contract.
- Scene ABI remains v3; vertex stride remains 48 bytes. No C source, CPU
  solver, GPU buffer layout, descriptor/UBO, frame-slot synchronization,
  lifecycle, touch, picking, runtime asset or build-toolchain source changed.
- Recursive audit covered stocking derived-data publication, renderer scene
  view, geometry packer, per-frame frame-slot fence/update path, Vulkan vertex
  input, shader stage interface, HOSIERY material branch, transparent pass
  ordering, build/reflection checks and corresponding plan/detail/physics/
  optical/performance documents.
- Verification boundary: parent `tests/compile.log` (162 lines; blob
  `7205d2b897f260264e381403c06f6b9e0744260c`) validates the prior UV-filter
  shader and Debug APK only. Parent `tests/debug.log` (189 lines; blob
  `89fd9bf870839b28d4cff42ac8e04ae38f0ff6db`) records the previous renderer
  and input/lifecycle events; it has no `SESSION_END status=normal`. The user
  reports existing UI functions normal on that prior build. Neither log
  validates this new varying. No test log was modified or synthesized.
- Not run after this source change: environment checker, Python SPIR-V
  reflection against newly compiled modules, NDK glslc/spirv-val, host
  regressions, Android Debug/Release package, validation layers, device
  runtime or matched near/mid/far visual capture. See `docs/LAST_WORK_REPORT.md`
  for the source commit and exact next verification commands.


## 54. 2026-12-26 Vulkan swapchain sRGB output／blend capability contract

### Source changes

- src/renderer/vulkan/android_vulkan_smoke.c 的 surface-format selector 現在只接受 VK_COLOR_SPACE_SRGB_NONLINEAR_KHR，並按優先順序選擇 VK_FORMAT_B8G8R8A8_SRGB、VK_FORMAT_R8G8B8A8_SRGB。
- 對候選格式呼叫 vkGetPhysicalDeviceFormatProperties，且要求 optimalTilingFeatures 同時包含 VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT 與 VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT；後者對目前 straight-alpha HOSIERY pipeline 是必要能力。
- 移除任意 formats[0] fallback。若 surface 沒有符合條件的組合，swapchain creation 會明確失敗，不把未知 transfer/color-space 行為當成正常輸出。
- 對歷史單筆 VK_FORMAT_UNDEFINED 回傳僅保留防禦性相容：只有唯一 pair 且 colorspace 為 sRGB nonlinear 才視為未指定格式；仍需查詢並選出真正可用的 sRGB blendable attachment。Khronos Vulkan-Docs issue #207 記錄此規格問題於 Vulkan 1.1.111 update 修正；當前規格 refpage 明確禁止 surface-format 回傳 VK_FORMAT_UNDEFINED。
- 保存 VkColorSpaceKHR 至 renderer owner 並於 Debug log 輸出實際 format/colorSpace。scripts/check_android_env.sh 新增 source-level assertions，阻止任意 fallback 或漏掉 blending capability query。

### Recursive impact review

Surface-format selection 在建立 swapchain、image views、render pass 與 framebuffers 前完成。selected VkFormat 仍是 image view/render pass attachment 的共同格式；selected VkColorSpaceKHR 傳入 VkSwapchainCreateInfoKHR::imageColorSpace，並保存在 renderer state。若選擇失敗，沿既有 swapchain-create failure／bounded initialization retry path 回報，不會建立半套 render-pass/pipeline state。此改動沒有新增 Vulkan extension/feature、resource、allocation、queue、semaphore、fence、barrier、frame-slot 或 lifetime。

透明 pipeline 已啟用 blending；現在在格式選擇階段確認 optimal-tiling color-attachment/blend features。sRGB attachment 的 RGB destination 在 blending 前轉為 linear，blend result 寫回 attachment 時編碼成 sRGB；alpha channel 維持 linear。這個 output contract 不代表 texture decode/profile、tone mapping、HDR、transmission 或完整色彩管理已完成。

CPU scene、solver、derived data、input/picking、camera、C/GLSL/SPIR-V ABI、48-byte vertex stride、176-byte frame UBO、location-4 stretch varying、shader logic、render-pass ordering 與 Windows/D3D11 source 均未修改。

### Verification boundary

- Parent revision 840de426d1c7dc9296e113849070803f11d277b7（其後 304723c7962304f45b395ba301764e5f04a8ac38 只更新兩份 test logs）的 tests/compile.log 為 69 行，記錄 schema-5 SPIR-V 1.3 reflection、NDK arm64-v8a Debug build/link、APK alignment、v3 signing 與 ELF/payload audit 成功。
- Parent tests/debug.log 為 180 行，裝置 Xiaomi 22041219NY／Android 12 API 31／Mali-G57 MC2／Vulkan 1.1.177，記錄 depth-tested scene renderer 初始化、resize recreation、stocking/skirt drag、two-finger camera takeover，並正常 SESSION_END status=normal。
- 兩份 log 沒有記錄實際 swapchain format/colorSpace；亦早於本節 source selector 修改。它們可驗證先前 location-4 shader checkpoint 與既有交互，不可當成此 sRGB selector 的 build/device evidence。
- 本輪只有 GitHub source/document update；未執行 environment checker、host runners、NDK Debug/Release build、APK package/install、Vulkan validation layer、實機 runtime 或畫面擷取。下一個驗收仍須先 rebuild，從新增 log 確認選擇值，再做 matched near/mid/far image comparison。

## 55. 2026-12-26 Debug WSI output evidence 與 NativeActivity teardown 可觀測性

### 現況與缺口

- 現存 `tests/compile.log` 為 71 行，blob SHA `109c1473af8beb8c29058d979a69205e936252d2`；記錄 NDK r30／API 31／arm64-v8a、`android_vulkan_smoke.c` native compile、shared-library link、Debug APK alignment、v3 signature 與 ELF/payload audit 成功。該 log 提交晚於 WSI sRGB selector source series，但沒有記錄精確 source hash。
- 現存 `tests/debug.log` 為 271 行，blob SHA `17128512827c419dfae7f7e329b0dfb5431d0e4a`；記錄 Xiaomi 22041219NY／Android 12 API 31／Mali-G57 MC2／Vulkan 1.1.177、renderer initialization、resize recreation、stocking/skirt drag、two-finger camera takeover 與 pause/stop/destroy。使用者回報 Debug build 與手機上既有畫面功能正常。
- WSI source 原先把 numeric format/colorSpace 只輸出至 Android logcat；專案回傳的 `tests/debug.log` 因此無法確認該 pair。log 最後停在 `APP_CMD_DESTROY`，沒有 `SESSION_END`；單憑此截斷不能判定 process crash、cleanup hang 或正常退出。
- 本次 source 增加 Debug-only `SWAPCHAIN_OUTPUT_CONTRACT` app-owned log，並在 NativeActivity exit cleanup 的 Vulkan、jobs、core 三個階段後寫入 marker。marker 表示相應呼叫區塊已返回，不代表其中每個 Vulkan／pthread destroy API 均成功；API failure 仍應以相應 error log 判讀。

### Source／checker changes

- `src/renderer/vulkan/android_vulkan_smoke.c` 在 swapchain 建立且 selected format/colorSpace 已保存後，使用 `silk_android_debug_log_event` 將兩個 numeric enum 值寫入 `/storage/emulated/0/debug.log`。輸出只在 `SILK_DEBUG` 編譯，不進入 Release。
- `src/platform/android/android_entry.c` 在 event loop exit 時記錄 cleanup reason，並於 Vulkan destroy、jobs shutdown block、core destroy block 後分別記錄 return marker；原本 `SESSION_END` 仍在所有 cleanup block 之後。
- `scripts/check_android_env.sh` 驗證 output logger、cleanup markers 存在且順序符合實際 teardown order。
- 本次不更改 renderer format selection、Vulkan resource owner、queue/fence/semaphore、render pass、shader、GPU/CPU frame work、input ownership、simulation、C/GLSL/SPIR-V ABI、asset 或 Windows/D3D11 source。

### Recursive impact review

- Renderer log helper 在 successful `vkCreateSwapchainKHR`、selected format/colorSpace 寫入 state 之後呼叫；resize/config recreation 會沿現有流程重新建立 swapchain，因此每個成功的 swapchain generation 都會記錄一次。
- Helper 僅在 Debug 編譯，透過既有 Android debug logger 寫檔；不是 per-frame 路徑，不新增 Vulkan call、allocation、synchronization 或 GPU work。Release 的 Android.mk 不編入 debug logger，且 include/call 受 `SILK_DEBUG` guard 保護。
- Exit markers 位於 `android_main` 主執行緒的既有 cleanup call 前後，沒有改動 cleanup 順序或 lifecycle state transition；沒有把 marker 寫到 Vulkan teardown 之前，亦沒有提早關閉 logger。
- `snprintf` buffer 寫入後以回傳長度檢查截斷；log function 原有 null/session-ready guard 仍負責 logger 未啟動時 no-op。
- Checker 增加靜態 source/order assertions；它們只檢查 source contract，不取代 Bash 執行、NDK compile、runtime log 或 Vulkan validation。

### Verification boundary

- 此對話環境沒有 repository working tree、指定 MSYS2 CLANG64／pinned NDK+SDK，亦沒有連接 adb device；因此沒有執行 environment checker、host regressions、NDK Debug/Release build、APK install 或實機測試。
- 目前保存的 71-line compile log 與 271-line device log 是本次 Debug-only logger patch 之前的 evidence；不將它們冒充為新 diagnostic code 的驗證。
- 沒有改寫 `tests/compile.log`、`tests/debug.log` 或實機圖片。下一次手機驗證應檢查 `SWAPCHAIN_OUTPUT_CONTRACT format=... color_space=...`、三個 cleanup markers 與最後的 `SESSION_END`；若缺少其中一段，再依最後一個 marker 縮小調查範圍。

## 22.22 Debug APK source revision and working-tree provenance (2026-12-26)

### Change

- `scripts/build.sh` now reads the exact 40-hex Git `HEAD` commit before the build and checks `git status --porcelain --untracked-files=all`. It records the source revision plus a `clean`／`dirty` working-tree state; it does not copy changed-file names or local content into the APK.
- Both Windows/MSYS2 and Linux `ndk-build` paths receive `SILK_BUILD_REVISION` and `SILK_BUILD_TREE_STATE`. Per-variant `build-config.txt` records both values so the package build record and APK diagnostics agree.
- `android/jni/Android.mk` passes these values as C string macros only in the Debug target. Release omits the Debug logger and does not acquire these metadata strings.
- `src/platform/android/android_debug_log.c` writes `Build revision=` and `Build tree state=` into the app-owned log header before `SESSION_BEGIN`. Direct/manual ndk-build invocation without the variables reports `unknown`.
- `scripts/check_android_env.sh` statically requires source capture, both ndk-build arguments, build-config fields, Debug compile definitions and device-log fields.

### Recursive impact review

- Revision capture occurs after the `clean` early exit and before Android environment preflight. It therefore applies to actual Debug／Release builds, not cleanup.
- The tree state is sampled once and passed unchanged through both host-specific ndk-build branches. It does not alter source selection, compiler optimization, ABI, API level, shader compilation, native link inputs, package metadata, assets, signing or output paths.
- Only the Debug logger translation unit consumes the macros. The Release branch still defines `SILK_DEBUG=0`, excludes `android_debug_log.c`, and gains no Debug logger dependency.
- The app-owned log format adds two `%s` fields with corresponding arguments in the same `fprintf`; no new file, Android permission, JNI call, runtime allocation, synchronization or per-frame operation is introduced.
- The checker additions are static source assertions, not proof that Git, ndk-build or the APK works at runtime.

### Verification boundary

The preceding 72-line `tests/compile.log` and 225-line `tests/debug.log` verify the earlier WSI／teardown-diagnostic source snapshot, not this provenance patch. They remain unchanged. This GitHub editing environment has no checked-out working tree, pinned MSYS2 CLANG64／NDK／SDK or connected adb device. The provenance patch has therefore **not** had `bash -n`, `scripts/check_android_env.sh`, host regression, NDK Debug／Release, APK install or device verification here. Do not mark it PASS until a build is rerun from the new commit and the new app-owned log header is inspected.

## 56. HOSIERY preview coverage／yarn-transmission proxy separation (2026-12-26)

### Source changes

- `shaders/vulkan/scene.frag`：HOSIERY 的 `parameters.x` 改作 `preview_coverage_proxy`，`base_color.a` 改作 `yarn_transmission_preview_proxy`；有效 preview alpha 為 `clamp(Cp) * (1 - clamp(Tp))`。Opaque material branch 保留原本 `clamp(base_color.a) * clamp(parameters.x)`。
- `src/renderer/vulkan/android_vulkan_smoke.c`：預設值為 coverage proxy 0.50、transmission preview proxy 0.0。前者沿用舊 preview opacity，後者為零，因此預設 alpha 仍為 0.50；沒有預期的 default compositing change。
- `src/renderer/vulkan/scene_abi.h`：只更新欄位語意註解，未更改 C struct。Push constants 仍為 32 bytes；scene ABI 仍為 v3，48-byte vertex 與 176-byte frame UBO 不變。
- `scripts/check_vulkan_shader_abi.py`：manifest schema 5 → 6，記錄新語意；SPIR-V locations、push-constant offsets/size 與 frame UBO 未變。
- `scripts/check_android_env.sh`：要求新 proxy 常數、manifest 語意與 alpha 組合式存在。
- 更新 IMPLEMENT_DETAIL、IMPLEMENT_PLAN、HOSIERY_DENIER_AND_RENDERING、WORK_STATUS 與 LAST_WORK_REPORT；沒有改寫兩份人工 test logs。

### Recursive impact review

- HOSIERY selector 仍是既有 per-draw push constant `parameters.y`；新的 alpha path 只在 HOSIERY uniform branch 中讀取兩個既有 vec4 channel。Opaque material 的 RGB 與 alpha path 保持不變。
- 新公式只改輸出 alpha 的來源分解；shader color/lighting、GGX/Smith/Schlick、UV derivatives、stretch varying、vertex input、descriptor/pipeline layout、straight-alpha blend factors、depth-write、雙面 back/front passes、far-to-near leg sorting 與 render-pass ordering 均不變。
- C push-constant storage、static asserts、pipeline range、frame-slot resources、scene/vertex/frame ABI、CPU simulation、geometry、touch/picking、NativeActivity lifecycle、WSI、assets、Android permissions、Windows/D3D11 source 均未改。
- 以目前 smoke defaults 可直接代數核對：舊 alpha=`1.0 × 0.50=0.50`；新 alpha=`0.50 × (1−0.0)=0.50`。這是 default scalar equivalence，不是 runtime／pixel equivalence 的實測證明。
- 兩個參數都只是 rendering preview controls。Coverage proxy 不是孔隙率／量測覆蓋率；transmission proxy 不是量測 BTDF／光譜透射率，也不代表纖維散射。沒有把 120D 轉換成任何 optical quantity。

### Verification boundary

目前保存的 98-line compile log 與 138-line device log 對應 parent build revision `fad39d3155ad9c80532730195438d096969b00de`、working tree state `dirty`；其 shader manifest 為 schema 5。它們記錄 parent Debug compile/link/package 及 Xiaomi Android 12／Mali-G57 renderer、resize、輸入與正常 teardown，但**不驗證本節 schema-6 source**。本輪沒有可用的 repository working tree、指定 MSYS2 CLANG64／NDK／SDK 或 adb 裝置，因此未執行 environment checker、host regression、glslc、spirv-val/reflection、NDK Debug／Release、APK packaging/install 或手機視覺比較。保留既有 `tests/compile.log` 與 `tests/debug.log` 原樣；本節不得標為 build/device PASS。


## 57. 2026-12-26 HOSIERY footprint-filtered micro-normal

Implementation commit: `157f59e6029e537b650949ca46405a65a41b9f23`.

### Source changes

- `shaders/vulkan/scene.vert` adds location-5 `out_world_position` from the existing `body_model * position` result; `scene.frag` receives the matching `vec3` input.
- `scene.frag` derives the filtered periodic height gradient analytically from course/wale phase derivatives and the smooth stretch blend. The Gaussian footprint attenuation is held constant over the local derivative quad; no derivative is taken of `fwidth()` output.
- A screen-space cotangent construction combines the scalar gradient with world-position derivatives, guards near-zero projected area and non-finite slope length, and applies the legacy provisional `0.0014` / `0.0035` slope bound before perturbing the HOSIERY shading normal.
- `scripts/check_vulkan_shader_abi.py` advances manifest schema 6 → 7 and requires location-5 `vec3` on vertex output/fragment input. `scripts/check_android_env.sh` checks the source, gradient and reflection-manifest contract.
- Update IMPLEMENT_DETAIL §22.24, IMPLEMENT_PLAN §33, HOSIERY_DENIER_AND_RENDERING checkpoint, and VULKAN_GL_OPT_GUIDE derivative note. `LAST_WORK_REPORT.md` records this round.

### Recursive impact review

- Stocking UVs are generated as normalized circumferential/axial grid coordinates, copied by `renderer_scene.c` and `scene_geometry_pack.c`, uploaded by the existing fence-owned vertex buffer, and consumed by the existing location-2/3 UV path. No UV producer or geometry topology is changed.
- World position is computed by the same vertex-stage `body_model * position` transform already used for `gl_Position`; only a new varying is added. No C vertex field, stride, vertex input attribute, scene ABI v3, 176-byte UBO, 32-byte push constants, descriptor, pipeline layout, draw count, frame slot, synchronization, blend/depth state, far/near sort, back/front pipeline or lifecycle changes.
- Derivative bump calculations execute only in the uniform HOSIERY branch. The location-5 varying is part of the shared shader interface and may still be interpolated for opaque draws; its Mali-G57 cost remains unmeasured. Opaque Lambert shading does not consume the value. Geometric vertex positions, normals, CPU simulation, contact, picker, drag and skirt are unchanged.
- The coefficient pair is copied from the audited legacy shader's filtered yarn relief path as a visual prior; it is not a measured physical yarn height or normal distribution. No calibrated optical or mechanical claim is made.

### Verification boundary

- The current 80-line `tests/compile.log` proves schema-6 GLSL/SPIR-V reflection, arm64-v8a native compile/link, Debug APK signing/alignment and ELF/payload audit at source revision `78a1e69708cd203079452e7a0a26e37dbde32ccc`.
- The 303-line `tests/debug.log` header reports `fad39d3155ad9c80532730195438d096969b00de`; it is not provenance-matched to that build. It records the Xiaomi Vulkan renderer, HOSIERY drag and camera takeover. It ends after `call_returned=vulkan_destroy`; the user states the APK is removed with Back plus task-switcher swipe, so missing `SESSION_END` is not independently classified as a crash.
- `tests/test_shader_debug2.jpg` is a single close-up and does not supply controlled near/mid/far, fixed-light or matched-pose comparisons.
- This execution environment has GitHub source access but no checked-out worktree, pinned MSYS2 CLANG64/NDK/SDK or adb device. No schema-7 GLSL compile, SPIR-V validation/reflection, environment checker, host regression, Debug/Release build, APK installation or device capture was executed. Existing logs/images are preserved unchanged.

## 58. 2026-12-26 修正 schema-7 SPIR-V reflection preflight stale assertions

### Root cause

- Branch source commit `157f59e6029e537b650949ca46405a65a41b9f23` 將 shader-interface manifest 升至 schema 7，並新增 location-5 `vec3` world-position varying；location 4 的 HOSIERY stretch `float` 仍保留。
- `scripts/check_vulkan_shader_abi.py` 的 vertex-output 與 fragment-input reflection calls 已分別要求 `{1: 3, 2: 3, 3: 2, 4: 1, 5: 3}`。
- `scripts/check_android_env.sh` 卻仍以固定字串檢查舊集合 `{1: 3, 2: 3, 3: 2, 4: 1}`。因此第一個 `grep -Fq` 找不到已更新的 reflection call，觸發明確的 repository source consistency failure；錯誤發生於 GLSL compilation、SPIR-V binary validation/reflection 與 NDK compilation 之前。這不是 NDK／SDK／Java 安裝問題，也不是已觀察到的 shader compiler diagnostic。

### Change

- `scripts/check_android_env.sh`：vertex-output 與 fragment-input 兩項 expected-location assertions 均加入 location 5 `vec3`，同時保留 location 4 scalar stretch；兩項錯誤訊息改為明示 stretch 與 world-position varying。
- 沒有刪除 assertion、放寬 location set、改動 `scripts/check_vulkan_shader_abi.py` 的 parser，或更改 GLSL shader／C ABI。
- Source fix commit: `130e35ee05003e4a1116052632b58bc847768fd1`。

### Recursive impact review

- 已逐項對照 `scene.vert` 的 location 4 `float`／location 5 `vec3` outputs、`scene.frag` 的 matching inputs、schema-7 manifest labels，以及 `Module.locations()` 的 exact location-set 和 scalar/vector type checks。
- C scene ABI v3、48-byte vertex stride、176-byte frame UBO、32-byte push constants、vertex-input locations 0–3、descriptor/pipeline layout、GPU buffers、frame-slot fences、draw ordering、blend/depth/cull state、CPU simulation、input/picking、NativeActivity lifecycle、assets、Android.mk 與 Windows/D3D11 source 均未修改。
- `tests/compile.log`、`tests/debug.log` 與實機圖片保持原樣；不將舊 snapshots 當成本次驗證。

### Verification boundary

- GitHub read-back 確認兩個 stale patterns 不再存在，更新後的兩個 assertions 與 schema-7 reflection calls 的 location maps 相同。
- 本環境沒有 checked-out working tree、MSYS2 CLANG64、pinned NDK／SDK 或 adb；未執行完整 `bash -n`、`scripts/check_android_env.sh --build`、host regressions、GLSL compilation、`spirv-val`、schema-7 binary reflection、Debug／Release NDK build、APK packaging/install 或實機測試。
- 不宣稱 preflight、SPIR-V、NDK build 或 device runtime PASS。須在原 pinned Windows/MSYS2 CLANG64 環境重新執行 build，並以新產生的 log 驗證 schema 7；不得以舊的 schema-6 `tests/compile.log` 代替。


## 59. 2026-12-26 HOSIERY conservative phase-footprint filtering and bounded micro-normal

Implementation commit: `9af886f50bbb2e24ea29cd4b4b371487f8716a53`.

### Image review and problem statement

- Reviewed `tests/test_hosiery_debug1_close.jpg`, `tests/test_hosiery_debug1_middle.jpg.jpg` and `tests/test_hosiery_debug1_far.jpg` directly from the branch. The close view shows high-contrast regular knit detail; the middle/far views retain larger undulating pattern bands. They are qualitative observations, not calibrated or controlled captures.
- The current periodic phases include cross-axis cosine modulation. A local `fwidth(phase)` can underestimate the phase footprint when the modulated phase derivative partially cancels. The existing cotangent bump gain was also copied from the legacy patterned `openCoverage` texture path, while this fixed plain-black HOSIERY path uses an unpatterned periodic signal; the inputs are not equivalent.

### Source changes

- `shaders/vulkan/scene.frag`: derive `uv_dx/dy` with fragment derivatives; calculate conservative L1 upper bounds for course/wale phase footprints using base and modulation frequencies; analytically differentiate the two phases by the UV chain rule; use `SILK_HOSIERY_FILTER_EXPONENT=4.9348022` for the fundamental Gaussian attenuation and four times the exponent for the second harmonic. The bound is intentionally conservative and may filter detail earlier than the exact local phase derivative.
- Replace the legacy `0.0014/0.0035` micro-slope expression with explicit uncalibrated controls `SILK_HOSIERY_MICRO_HEIGHT_SCALE=0.00035` and `SILK_HOSIERY_MICRO_SLOPE_LIMIT=0.20`. This only bounds the shading-normal perturbation; it does not modify mesh geometry or claim yarn-scale physical dimensions.
- `scripts/check_android_env.sh`: replace stale exact-string assertions for `fwidth(course_phase/wale_phase)` with assertions for UV screen derivatives, conservative footprints, filter exponent and micro-normal limits. Existing schema-7 location reflection checks remain.
- Updated `docs/android/IMPLEMENT_DETAIL.md` §22.24, `IMPLEMENT_PLAN.md` §33, `HOSIERY_DENIER_AND_RENDERING.md` latest checkpoint and `VULKAN_GL_OPT_GUIDE` derivative guidance. No change to the scene ABI reflection manifest schema 7.

### Recursive impact review

- The existing UV data path remains unchanged: stocking mesh UVs → renderer scene inventory → geometry packer → fence-owned per-frame vertex snapshot → vertex location 2 → fragment location 3. Existing stretch still flows through auxiliary.w/location 4. World-position still uses the existing `body_model * position` transform and location-5 varying.
- No change to C scene ABI v3, 48-byte vertex, 176-byte frame UBO, 32-byte push constants, vertex input locations, descriptor or pipeline layout, frame slots/fences, shader module count, geometry topology, renderer pipeline creation, alpha output, straight-alpha blend, depth state, per-leg far/near sort, back/front passes, lighting/F0/roughness defaults, simulation, contact, picking, touch, skirt interaction, NativeActivity lifecycle, assets, Android permissions or Windows/D3D11 branch.
- Both new `dFdx/dFdy(in_uv)` calls and the subsequent phase-gradient calculations stay inside the existing draw-uniform HOSIERY branch. No derivative is applied to the footprint itself. The existing location-5 varying remains shared and may be interpolated in opaque draws; performance on Mali-G57 remains unmeasured.
- Static source read-back confirms the new required checker strings are present and the two old `fwidth(phase)` assertions are absent. This is not an execution of the checker or a shader compiler.

### Verification boundary

- At investigation time, `tests/compile.log` was 71 lines and reported schema 7, NDK r30 `30.0.16248370`, API 31, arm64-v8a and APK signing/alignment/ELF audit at source revision `327517eae1c146d5dde7918669283a77cdf46323` (working tree dirty). It predates implementation commit `9af886f...` and does not build this shader.
- `tests/debug.log` was 211 lines; its header reports source revision `fad39d3155ad9c80532730195438d096969b00de`, not the compile-log revision. It records Xiaomi 22041219NY / Android 12 / Mali-G57 MC2 / Vulkan 1.1.177, HOSIERY drag and cleanup returning from `vulkan_destroy`. It is not provenance-matched to the build log or this commit. It ends without `SESSION_END`; the user's documented Back-plus-task-switcher force-swipe exit means this absence is not classified as a crash.
- No checked-out repository worktree, pinned MSYS2 CLANG64/NDK/SDK, shader tools or adb device is exposed in this execution environment. Therefore `bash -n`, `scripts/check_android_env.sh`, host regressions, `glslc`, `spirv-val`, SPIR-V reflection, Debug/Release NDK builds, APK packaging/installation, GPU profiling and new device captures were not run. No build or device PASS is claimed. Preserve the submitted logs and images unchanged.
- Next acceptance requires a fresh build from this implementation commit and new near/middle/far captures under matched pose, stretch, camera, light, exposure and background. The current parameter values remain visual priors; physical optical calibration requires measured sample data.


## 60. 2026-12-26 Curvature-aware HOSIERY phase-footprint refinement

Implementation commit: `9c590dd577388330cd2afe3b2465ef15424cf560`.

### Latest image review and evidence

- Read the three current branch images: `tests/test_hosiery_debug2_close.jpg`, `tests/test_hosuery_debug2_middle.jpg`, and `tests/test_hosiery_debug2_far.jpg`. Close retains fine periodic detail; middle shows concentrated curved/wavy bands; far shows broad longitudinal banding. These are visual observations only, not controlled captures or proof of the new shader's output.
- The filename in the repository is `test_hosuery_debug2_middle.jpg` (the spelling contains `hosuery`); do not silently normalize or rename it.
- `tests/compile.log` is 71 lines (blob `51e4e3a9403ca8241dfdf79d8206cd437b5616e7`) and reports source revision `301ca88a565b45601f5526a2bf7e1ddb8546219c`, NDK r30 `30.0.16248370`, API 31, arm64-v8a, SPIR-V 1.3/schema-7 reflection, native link, APK alignment/signing and payload/ELF audit. It predates this implementation commit.
- `tests/debug.log` is 249 lines (blob `52760f98cc2e50eb1fef15adf1f1a9c222712e4a`) and reports device build revision `fad39d3155ad9c80532730195438d096969b00de`, Xiaomi 22041219NY / Android 12 / Mali-G57 MC2 / Vulkan 1.1.177. It records HOSIERY drag, camera takeover and cleanup through `returned=jobs_shutdown_block`. Its build revision differs from the compile log and is not matched to this source commit.
- The device log has no `SESSION_END`. The user explicitly described Back/Enter followed by force-swiping the app from the task switcher; this absence is not treated as evidence of a crash. The user reports that existing screen interactions work normally; this report does not claim to have reproduced them on the phone.
- The screenshot files do not provide verifiable build-revision provenance or matched pose, stretch, camera, light and exposure.

### Source changes

- `shaders/vulkan/scene.frag`: reuse analytic UV-chain-rule phase gradients, add a half-pixel second-derivative allowance for each cross-axis cosine modulation, cap each screen component by the global base-plus-modulation amplitude bound, and take the Euclidean norm as the isotropic Gaussian footprint. This replaces the previous unconditional L1 sum. The filtered attenuation remains fixed while the periodic signal gradient is evaluated; no derivative is taken of the footprint.
- `scripts/check_android_env.sh`: replace prior footprint assertions with checks for curvature allowance, componentwise upper bounds and Euclidean footprint.
- `docs/android/IMPLEMENT_DETAIL.md` §22.24: record the formulas, locally-affine UV assumption, limits and non-calibration status.
- `docs/android/IMPLEMENT_PLAN.md` §33 and `docs/android/VULKAN_GL_OPT_GUIDE`: update the implementation/optimization contract.
- `docs/android/HOSIERY_DENIER_AND_RENDERING.md`: record the new algorithm, exact screenshot filenames and evidence boundary.

### Recursive impact review

- UV producer, vertex UV stream, fragment locations 3/4/5, current stretch cue, world-position varying, periodic frequencies, Gaussian transfer exponent, micro-normal scale/limit and BRDF inputs remain as defined by the prior source. Only footprint estimation and reuse of the analytic phase gradients changed.
- No C source, scene/vertex/frame ABI, 48-byte vertex stride, 176-byte frame UBO, 32-byte push constants, SPIR-V manifest schema 7, descriptor/pipeline layout, shader module count, geometry topology, render pass, blend/depth/cull state, leg ordering, GPU resource owner, frame-slot fence, simulation, contact, picker, touch, skirt interaction, NativeActivity lifecycle, asset packaging, Android.mk or Windows/D3D11 source changed.
- The half-pixel curvature allowance is valid under the documented locally affine UV assumption. It does not bound perspective-induced variation of UV derivatives across a primitive and is not exact pixel integration. Device comparison remains mandatory.

### Verification boundary

- GitHub read-back confirms the committed shader contains the new local-gradient, curvature-allowance, component-bound and Euclidean-norm expressions; the old unconditional L1 expression is absent. Checker assertions and updated documentation match the source contract.
- A separate deterministic numerical sanity check sampled five UV-derivative configurations for both course and wale phases (10 cases; 121×121 subpixel offsets per case). No sampled component exceeded the implemented bound. This validates only the local-affine mathematical estimate for those sampled inputs; it is not a repository automated test, shader compilation, proof for perspective-varying UV derivatives, or GPU validation.
- This environment has no checked-out worktree, pinned MSYS2 CLANG64/NDK/SDK, local GLSL/SPIR-V toolchain or adb-connected phone. Therefore `bash -n`, `scripts/check_android_env.sh`, host regression suites, `glslc`, `spirv-val`, SPIR-V reflection, Debug/Release NDK build, APK packaging/install, runtime interaction, GPU profiling and new captures were not executed against `9c590dd...`.
- The logs and submitted images were not modified. No current-commit build/device PASS, visual acceptance or physical optical calibration is claimed.
- Next gate: build/install from `9c590dd...`, run the complete checker and host regressions, and capture near/middle/far views with fixed pose, stretch, camera, light, exposure and background on the target Mali-G57 device.

## 61. 2026-12-26 `ref/` 褲襪研究論文與實物圖片參考規則

Documentation commit: `27d7bb950a9cbd24adb67a7300244a242482cd84`.

### Reference inventory checked

GitHub tree read-back at the branch head confirmed the current `ref/` directory contains three tracked files:

- `ref/morooka1999.pdf`
- `ref/FZKcu4DaMAg3ag6_M.png`
- `ref/ashy_black_tights.jpg`

The directory inventory confirms one PDF, one PNG and one JPG. This task did not inspect the PDF's pages or the image contents; the classification as hosiery physical-simulation literature and real hosiery photographs follows the user's stated repository convention. No claim is made here about the individual paper's conclusions or the photographs' calibration metadata.

### Documentation changes

- `docs/WORK_PROMPT.txt`: add `ref/` to the research/reference priority and state that the relevant papers/photos may be consulted at any development stage. Require recording exact paths and paper pages/figures; distinguish sample-dependent paper evidence from uncalibrated photo appearance; keep source assets unchanged and out of APK runtime assets unless separately designed.
- `docs/android/IMPLEMENT_PLAN.md`: add the reference collection to the optical/appearance acceptance context.
- `docs/android/HOSIERY_DENIER_AND_RENDERING.md`: add a `ref/` usage section under the material/rendering phases, including paper provenance, sample conditions and visual-only limits for uncontrolled photographs.
- `docs/android/HOSIERY_PHYSICS_ROADMAP.md`: index the shared reference collection and clarify that papers do not replace project-specific measurements.
- `docs/android/WORK_STATUS.md`: record this documentation-only update.
- `docs/LAST_WORK_REPORT.md`: replace the previous report with this task's report.

The Android copies under `docs/android/` are the authoritative files per `docs/android/DOCS_MIGRATION.md`; same-named root relocation notices were not edited.

### Recursive impact and verification boundary

- The rule affects research discovery, interpretation and reporting only. No shader/source code, C ABI, runtime asset, build script, APK packaging, simulation, input, renderer resource ownership or test code changed.
- Confirmed the rule is present in the core work prompt and consistent with the material/rendering guide, physics roadmap and implementation plan. This is GitHub content/tree read-back, not a test or validation of the referenced papers/images themselves.
- The original `ref/` files were not modified, copied or packaged. `tests/compile.log` and `tests/debug.log` were not modified.
- No build, shader compile, automated test, APK install or device test was required or executed for this documentation-only task.


## 62. 2026-12-26 Two-sided HOSIERY micro-normal orientation

Implementation commit: `ee37fc4f1f1f148696646b26390e746a432dd724`.

### Evidence reviewed

- Read all three current `debug3` images: `tests/test_hosiery_debug3_close.jpg`, `tests/test_hosiery_debug3_middle.jpg`, and `tests/test_hosiery_debug3_far.jpg`. The actual middle filename uses `hosiery`; the user-message spelling `hosuery` is not present in the branch.
- Compared the saved `debug2` close/middle/far images from commit `9c590dd577388330cd2afe3b2465ef15424cf560`. `debug3` far appears to suppress the broad vertical banding seen in `debug2` far; `debug3` close retains obvious fine periodic relief, and `debug3` middle still shows local wavy bands. The framing and capture conditions differ, so these are qualitative observations, not a controlled A/B test.
- Inspected `ref/ashy_black_tights.jpg` as a qualitative material reference. Its visible hosiery texture is fine and low contrast. No physical or optical coefficients were inferred; the image lacks calibrated scale, illumination, camera response and stretch metadata. The PDF and the other PNG reference were not needed for this normal-orientation correction and were not used as evidence.
- Current `tests/compile.log` is 71 lines, blob `f9410cdd427274d7e303d49afe58c02e8bc62125`, and records Debug build revision `f7c570b41098de0e69cb74275b1fe35ae7b2950b`, SPIR-V schema-7 verification, NDK link/install, APK alignment, v3 signing and package/ELF checks. Its NDK output contains an install line but no per-translation-unit compile listing, so it is not proof of a clean full native rebuild.
- Current `tests/debug.log` is 205 lines, blob `69da3d9b3e046e67e229c4d07bff1031eeabd575`; its device header reports revision `fad39d3155ad9c80532730195438d096969b00de`, different from the compile log. It records Xiaomi 22041219NY / Android 12 / Mali-G57 MC2 / Vulkan 1.1.177, swapchain creation/resize and stocking, skirt and camera-takeover events. It ends at `EXIT_CLEANUP_BEGIN`; given the user's documented force-swipe exit, the absent final marker is not treated as a crash, but the log is not a build-matched runtime proof.

### Source correction

- `shaders/vulkan/scene.frag`: remove the early geometric-normal flip. Construct the cotangent micro-normal from the interpolated geometric normal, then negate the complete `shading_normal` on back faces before calling the HOSIERY dielectric-lighting function.
- `scripts/check_android_env.sh`: assert that the old early flip is absent, the complete shading-normal flip exists, and its source order is after micro-normal construction but before the HOSIERY lighting call.
- `docs/android/IMPLEMENT_DETAIL.md` §22.24, `IMPLEMENT_PLAN.md` §33, `HOSIERY_DENIER_AND_RENDERING.md` and `VULKAN_GL_OPT_GUIDE`: document the sign derivation and preserve the two-sided render contract.

### Recursive impact review

- The cotangent gradient uses `across = cross(position_dy, normal)`, `along = cross(normal, position_dx)` and `area = dot(position_dx, across)`. Under `normal -> -normal`, `across`, `along` and `area` all change sign; multiplication by `sign(area)` leaves the resulting `micro_slope` unchanged. Therefore the back-face result must negate the complete front-face perturbed normal, not only its unperturbed component.
- No change to UV/phase or footprint equations, Gaussian moments, stretch weighting, micro-height/slope limits, anisotropic BRDF/F0/roughness, alpha preview proxies, mesh data, C/GLSL ABI, SPIR-V manifest schema, pipeline layouts, shader descriptors, leg sorting, transparent blend, depth, cull, pass order, Vulkan resources/synchronization, CPU simulation, contact, picking, touch/input, skirt interaction, NativeActivity lifecycle, assets or Windows/D3D11 source.
- `tests/compile.log`, `tests/debug.log` and all screenshots/reference assets remain unmodified. This change does not claim physical yarn relief or calibrated optical properties.

### Verification boundary

- GitHub source read-back and formula inspection establish the source-level correction and its call ordering. The updated static checker assertion was authored but not executed as a repository script.
- This environment has no checked-out working tree, pinned MSYS2 CLANG64/NDK/SDK, PowerShell or adb device. No `bash -n`, environment checker, host regression, `glslc`, `spirv-val`, SPIR-V reflection, Debug/Release NDK build, APK install or new device run was executed after this correction. Do not mark this commit build-PASS or device-PASS.
- Next verification is a pinned build of the exact source commit, full checker and host tests, then a fresh target-device run that compares both face passes under matched near/middle/far conditions. Keep the user's force-swipe shutdown convention when interpreting a missing end marker.


## 63. 2026-12-26 Deformation-following HOSIERY anisotropy tangent

### Evidence reviewed

- Read the three new user captures: tests/test_hosiery_debug4_close.jpg, tests/test_hosiery_debug4_middle.jpg, and tests/test_hosiery_debug4_far.jpg. The close image resolves fine periodic relief and several localized bright glints; the middle image retains lower-contrast knit detail with broad directional highlights; the far image suppresses the finest detail while preserving large-scale leg shading. The images face a light source as the user specified, so the highlights are not classified as rendering defects. These captures do not provide matched pose, light direction/size, camera, exposure or source-build metadata and are qualitative evidence only.
- Inspected ref/ashy_black_tights.jpg as an appearance reference. Its visible knit texture is fine and relatively low contrast, but its scale, illumination, camera response and stretch state are not calibrated. No roughness, F0, yarn diameter, transmission or coverage parameter is inferred from it.
- Audited the corresponding legacy implementation in silk.html and shaders/hosiery.hlsl: both reconstruct a current UV-chart tangent from screen derivatives of position and UV before building the anisotropic direction frame. The active Android Vulkan fragment shader previously passed only the interpolated rest-wale direction to its anisotropic BRDF.
- Traced the source data: src/geometry.c writes UV.y from the stocking grid row and builds rest_wale from adjacent rest-position rows; src/renderer/vulkan/scene_geometry_pack.c packs that vector into the existing auxiliary stream. Stocking interaction changes current positions/normals but does not advect this rest-wale array.

### Implementation

- shaders/vulkan/scene.frag: reuse the existing dFdx/dFdy(in_world_position) and dFdx/dFdy(in_uv) values to recover the current tangent along increasing UV.y. The UV-Jacobian determinant supplies its orientation; the vector is projected against the interpolated geometric normal and normalized before use by the anisotropic GGX/Smith BRDF.
- Keep in_world_wale as a guarded fallback when the UV determinant or tangent length is degenerate/non-finite. The existing BRDF still performs its normal projection. No new varying, vertex attribute, descriptor, C ABI, UBO, push constant or manifest schema is added.
- scripts/check_android_env.sh: add static assertions for the derivative reconstruction, determinant sign, normalization and rest-wale fallback.
- docs/android/IMPLEMENT_DETAIL.md §22.25, IMPLEMENT_PLAN.md §34 and VULKAN_GL_OPT_GUIDE: document the chart mapping, determinant identity, fallback, scope and validation gate.
- This tangent update is a source-derived shading correction, not physical yarn/optical calibration. No material constants or light intensities were tuned.

### Recursive impact review

- Verified the chart mapping from the mesh generator: row progression is UV.y; the rest-wale stream is adjacent-row direction. For the screen Jacobian, let P_x = P_u u_x + P_v v_x and P_y = P_u u_y + P_v v_y. Then u_x P_y - u_y P_x = (u_x v_y - u_y v_x) P_v; multiplying by the determinant sign therefore recovers the direction of increasing v when the determinant is nonzero.
- The new path runs only in the existing HOSIERY fragment-material branch and reuses derivatives already calculated for the micro-normal. The stage interface and SPIR-V manifest remain unchanged. Normal face-forward order, two-sided pipelines, leg far/near order, alpha/blend/depth policy, frame resources, synchronization, CPU mesh buffers, simulation, contact, picking, input ownership, skirt interaction and NativeActivity lifecycle are untouched.
- The rest-wale fallback protects singular UV projections; the existing BRDF tangent projection remains the final guard. The derivative inversion is local, not exact pixel integration, and may need device-specific threshold tuning only if matched captures demonstrate a failure. No performance conclusion is made without Mali-G57 measurements.
- The source images and tests/compile.log / tests/debug.log were not modified. Per the user's explicit clarification, the two logs are treated as records for the same APK; their embedded revision text is not used to infer two different APKs. The differing revision fields remain an unresolved metadata discrepancy, not evidence against the user's artifact identification.

### Verification boundary

- GitHub source inspection and the UV-Jacobian identity support the implementation. The checker assertions were updated but not executed as a script in this environment.
- The existing compile log records a successful Debug build/package sequence and the existing device log records normal startup, tested UI interactions and lifecycle cleanup for the APK identified by the user. They predate this shader edit and do not validate this new tangent reconstruction.
- This environment has no checked-out worktree, pinned MSYS2/NDK/SDK toolchain, PowerShell, Vulkan shader tools or connected Android device. No bash -n, environment checker, host tests, glslc, spirv-val, SPIR-V reflection, APK rebuild/install, target-device test or new capture was performed. Do not mark this change build-PASS or device-PASS.
- Acceptance remains a fresh pinned Debug build with SPIR-V validation, full checker and host tests, then matched rest-pose/dragged and near/middle/far captures on the target Mali-G57 device, using the same pose, camera, light and exposure when comparing highlight orientation.

## 64. 2026-12-26 修正 HOSIERY deformed-wale source preflight false negative

### 問題與根因

使用者回報 scripts/build.sh 在 Android preflight 階段因下列檢查失敗而停止：

HOSIERY anisotropy must normalize the finite deformed wale tangent.

已核對 branch HEAD 的 shaders/vulkan/scene.frag。實際 GLSL 是合法的跨行 assignment：

    anisotropy_wale =
        deformed_wale * inversesqrt(deformed_wale_length_squared);

但 scripts/check_android_env.sh 原本以 grep -Fq 搜尋完整單行字串。一般 grep 逐行比對，該字串跨越兩行，因此 source 存在且語義符合預期仍回報不存在。這是 preflight assertion 的 false negative，不是 glslc／SPIR-V 編譯錯誤。

scripts/build.sh 第 62 行先執行 check_android_env.sh --build，第 272 行才呼叫 build_vulkan_shaders.sh；故失敗發生在 GLSL compiler 執行前。已把 checker 斷言改為先以 POSIX awk 將 fragment source whitespace-normalize，再比對 expression token sequence；保留 shader 原本的可讀多行排版。

### Build graph 遞迴檢查

- scripts/build.sh：確認 preflight 在 shader compile 前執行，phase 順序正確；本次無需修改。
- scripts/check_android_env.sh：修正跨行 expression assertion；其餘 scene.frag 的 shader assertions 逐條檢查，唯一其他未命中的字串是刻意要求舊錯誤 back-face form 不存在的 negative assertion，並非缺陷。
- scripts/build_vulkan_shaders.sh：確認使用 pinned NDK glslc --target-env=vulkan1.1，接續執行兩個 stage 的 spirv-val 與 ABI checker；本次沒有改變 shader compiler target／outputs，無需修改。
- scripts/check_vulkan_shader_abi.py：確認它驗證 SPIR-V binary reflection／manifest contract，不負責 GLSL source formatting 或材料語義；本次 ABI／stage interface 未變，無需修改。
- APK shader asset staging：確認由 build/package flow 封裝生成的 SPIR-V；沒有改動 runtime asset layout。
- Tests：本輪新增 checker whitespace-normalized expression assertion，並將需檢查的 build-graph policy 寫入核心文件；未新增 binary ABI 或 runtime behavior。

### 核心規則更新

- docs/WORK_PROMPT.txt：新增 shader source 變更時必須同段檢查完整 shader-to-APK build graph 的規則。
- docs/android/IMPLEMENT_DETAIL.md §9.6：定義各 build/check script 的責任、正確順序及 multi-line assertion 要求。
- docs/android/IMPLEMENT_PLAN.md：將 shader/source/build-script consistency 加入硬性 gate。
- docs/android/VULKAN_GL_OPT_GUIDE：加入精簡索引規則。
- 本文記錄根因、影響與驗收限制；docs/LAST_WORK_REPORT.md 更新本次工作報告。

### 驗證範圍與限制

- 已以 GitHub source read-back 核對 shader、checker 與 build graph；逐條比對 45 條 scene.frag grep checks：43 條正向檢查命中，1 條正向檢查因跨行而失敗，另 1 條是刻意的 negative assertion。
- 已確認新 checker 的 whitespace normalization 規則會將 shader 實際兩行 assignment 正規化為可比對的單一空白序列；這是 source-level/static review，不等同於執行 Bash checker。
- 此環境沒有 repository worktree、Bash execution、NDK、pinned shader tools 或 adb。沒有執行 bash -n、scripts/check_android_env.sh --build、glslc、spirv-val、SPIR-V reflection、APK rebuild/install 或 device test；不得標記為 PASS。
- tests/compile.log 與 tests/debug.log 均未修改；它們是既有同一版 APK 的證據紀錄，但不包含本次修正的執行結果。
- 完成驗收需在 pinned MSYS2 CLANG64／NDK r30 環境，依序執行 shell syntax check、完整 Android preflight、GLSL/SPIR-V build、ABI reflection、Debug APK package；之後才可安裝並進行 target-device 驗證。

## 65. 2026-12-26 修正 whitespace normalizer 的重複分隔空格

修正 commit：`aa14df60faa584cfc3505726b4a22ad509785620`。

### 根因

使用者再次回報相同的 normalization assertion。逐字檢查 branch HEAD 的 checker 發現，上一版 AWK 在每筆 record 內執行 gsub(/[[:space:]]+/, " ")，隨後 printf "%s ", $0 額外追加一個分隔空格。跨行 assignment 的下一筆 record 本身又以縮排空白開頭，兩者合併後形成兩個空格；grep -Fq 搜尋的字串只有一個空格，因此上一版修正仍會 false-negative。

此缺陷已以最小 fixture 重現：舊算法不匹配；新算法將 records 先串接，再對整個 source buffer 執行一次 whitespace collapse，能匹配跨行 assignment。測試包含換行與 tab indentation。

### 修正

- scripts/check_android_env.sh：以 AWK 累積完整 source buffer，於 END 階段全域 collapse whitespace，再使用 POSIX index() 比對預期 expression；不再透過逐行輸出及 here-string grep。Checker schema 升至 3，啟動時印出 schema 與 mode，失敗訊息帶 schema 編號，方便識別實際執行版本。
- docs/WORK_PROMPT.txt：補充 normalization 順序與 newline/tab/blank-line/CRLF checker regression fixtures 規則。
- docs/android/IMPLEMENT_DETAIL.md §9.6：記錄全檔正規化方式、per-line delimiter 的失敗模式及必要 fixtures。
- docs/android/IMPLEMENT_PLAN.md 與 docs/android/VULKAN_GL_OPT_GUIDE：同步加入同一約束。
- docs/LAST_WORK_REPORT.md：完整更新本輪結果與限制。

### Build graph 與影響

- scripts/build.sh：仍由 line 62 呼叫 preflight，line 272 才進入 shader build；流程無需修改。其來源 revision 已會在 preflight 前輸出；checker 另印 schema=3 以辨識實際執行檔。
- scripts/build_vulkan_shaders.sh：NDK-pinned glslc、vulkan1.1 target、兩個 spirv-val 與 ABI checker 呼叫不變。
- scripts/check_vulkan_shader_abi.py、SPIR-V manifest、shader stage interface、C ABI、runtime asset staging、APK package graph：本輪 shader source 與 binary interface 不變，無需修改。
- tests/compile.log 與 tests/debug.log：只讀，未覆寫或補寫測試結果。

### 驗證狀態

- 已在本機 Linux Bash/AWK fixture 重現舊 algorithm 的 false negative，並確認全檔正規化的新 algorithm 可通過跨行 assignment 比對。
- 已以 GitHub read-back 確認 checker schema、AWK 邏輯與文件內容已提交。這不是 MSYS2 CLANG64 實際執行結果。
- 沒有可用的目標 MSYS2/NDK/PowerShell/adb 環境；未執行完整 check_android_env.sh、glslc、spirv-val、SPIR-V reflection、APK rebuild/install 或手機測試。不得標記 preflight/build/device PASS。
- 本輪尚須在使用者的 MSYS2 CLANG64 環境確認輸出包含 `checker schema=3`。若仍出現 schema 2 前一版的原錯誤文字，即可證明本機執行的不是最新 checker；若 schema 3 仍失敗，新的錯誤訊息會明確指出全域正規化後 expression 未找到，應再檢查該 checkout 的 shader source 與工作目錄。


## 66. 2026-12-26 HOSIERY debug5 近／中／遠景紋理審查

### 影像與觀察

- `tests/test_hosiery_debug5_close.jpg`（blob `f2740e998038612cf2a611c3c2c3d94099611172`）：近景可清楚辨識密集、連續的針織微紋理；重複單元清楚，但主要呈現規則 knit relief，不是逐根建模的 filament。
- `tests/test_hosiery_debug5_middle.jpg`（blob `1497fa3aa3d8f06f1498a617c82e9d18223e98d3`）：受光區仍可見細節，曲面和陰影區的對比自然降低，沒有足夠證據顯示存在需要提高頻率的粗糙紋理缺口。
- `tests/test_hosiery_debug5_far.jpg`（blob `98ae6539ca7f069d7f7c7df00492764bcf4cf996`）：最細微週期大多被距離／footprint 衰減，整體表面明暗仍保留。寬廣亮帶須與照明方向和曲率分開判讀。
- 對照 `ref/ashy_black_tights.jpg`（blob `a67af612f561345dd45d1bf97254f09739378e63`）：實物照片的表面 grain 細且低對比。兩者缺少共同的尺度、相機、姿勢、光源、曝光、色彩響應及伸長條件，僅作定性參考；不得由照片反推 yarn／fiber 直徑或 shader 參數。

### 決策

目前近／中景的紋理細節已足以支持柔軟的褲襪視感，遠景的細節淡化也合理。本輪不提高 UV 頻率、不新增第二層程序式纖維、不更改 roughness／F0，也不調整 micro-normal scale：保留 `SILK_HOSIERY_MICRO_HEIGHT_SCALE=0.00035`、`SILK_HOSIERY_MICRO_SLOPE_LIMIT=0.20` 與現有 phase/filter 設定。正面光源產生的局部 glints 依拍攝條件個別看待，不作為單獨缺陷。

此結論只評估現有 knit-scale signal 的視覺細緻度，不表示 shader 已建模 individual fiber 或完成 yarn/fiber multiple-scattering、BRDF/BTDF、coverage/transmission 校準。後續若要加 fiber-scale model，必須獨立定義、做 footprint filtering，並以固定 pose/stretch/camera/light/exposure 的 matched captures 證明必要性。

### Build／device evidence

- `tests/compile.log` 為 71 行（blob `1bf5b98d65b6b78e9f828b43914ede470401b5d5`），記錄 checker schema=3、NDK r30、API 31、arm64-v8a、SPIR-V 1.3 validation/reflection、NDK link、APK alignment、v3 signing 及 payload／ELF audit 成功。
- `tests/debug.log` 為 252 行（blob `b9a60842350697a6245a63cf8f3b9bbca13cfd13`），記錄 Xiaomi 22041219NY／Android 12／Mali-G57 MC2／Vulkan 1.1.177、swapchain、HOSIERY／SKIRT interaction 與 lifecycle events。依使用者本輪說明，兩份 log 視為同一 APK；其 revision 欄位差異不作為不同 APK 的判據。log 結尾停在 `EXIT_CLEANUP_BEGIN`，沒有 `SESSION_END`；使用者已說明其強制滑除退出方式，故不把缺少結束標記判成 crash。
- 使用者回報 Debug build 成功且既有畫面功能正常。這些 log／圖像只作本輪既有 APK 的 evidence，不表示本輪文件 commit 重新 build 或重新上機。

### 影響與驗證界線

本輪未修改 GLSL、C source、shader ABI、SPIR-V manifest、render pipeline、assets、simulation、input、lifecycle 或 Windows/D3D11 source。故不需改變 shader-to-APK build graph；`scripts/check_android_env.sh` 的 schema-3 assertion 仍與目前 `scene.frag` 的 0.00035 micro-height constant 一致。沒有重新執行 environment checker、GLSL compiler、spirv-val、host regression、APK rebuild/install 或手機測試；本輪是影像審查與文件更新，不標記新增 build/device PASS。原始 log、debug5 captures 與 reference assets 均未修改。


## 67. 2026-12-26 HOSIERY debug6 近／中／遠景紋理審查

### 證據與影像觀察

- tests/test_hosiery_debug6_close.jpg（blob 72b138cb409bca5b685ebbaa402a0e243c09dc31）：近景可辨識密集、細小且連續的週期性針織 relief；局部反射使 wale／course 紋路更清楚，但不能將亮帶直接視為表面粗糙度缺陷。它不是逐根建模的 filament。
- tests/test_hosiery_debug6_middle.jpg（blob 2b869fc3eb87d0de6055898751d771a742c9c93e）：中景大部分表面仍平順，紋路主要在局部受光／反射區顯現；沒有看到需要單靠提高頻率補救的粗大格紋。
- tests/test_hosiery_debug6_far.jpg（blob 8e80787a94c190b65240891ff53bb97b97bf7dfa）：近距離 micro-pattern 隨距離衰減，遠景保留較大尺度的表面明暗。此圖不適合推斷單根纖維尺度。
- 定性對照 ref/ashy_black_tights.jpg（blob a67af612f561345dd45d1bf97254f09739378e63）：實物照片呈現細且低對比的 grain。圖片與實機截圖沒有共同的尺度、camera、pose、stretch、light size／direction、exposure 或 color response；不由其推導 yarn／fiber 直徑、roughness、F0、micro-height 或 transmission。

### 決策

近景細節已足夠細密，能形成柔軟、細緻的 hosiery 表面感；中景沒有呈現粗糙的孤立網格，遠景 footprint filtering 的細節衰減亦合理。可將本輪視覺 gate 記為「現有 knit-scale signal 的定性外觀可接受」，但不可稱為 individual-fiber rendering 或物理光學驗證。

維持 SILK_HOSIERY_MICRO_HEIGHT_SCALE=0.00035、SILK_HOSIERY_MICRO_SLOPE_LIMIT=0.20、現有 UV phase、Gaussian footprint filtering、anisotropic BRDF、F0／roughness defaults。沒有證據支持增加 UV frequency、加第二層未校準 fiber noise、或改 roughness／F0／micro-normal。之後若要處理纖維尺度，須先形成獨立的 footprint-filtered model，再用固定 pose／stretch／camera／light／exposure 的 matched captures 驗證，不可只用未配對圖片調參。

### Build／device evidence

- tests/compile.log：72 行，blob 0c29a8cdd5d3e5d2acaf149c4681e819591436f4；記錄 Windows host、NDK r30 30.0.16248370、API 31、arm64-v8a、Vulkan 1.1／SPIR-V 1.3、native link、APK ZIP alignment、v3 signing、兩項 runtime assets 及 APK／ELF audit 成功。
- tests/debug.log：169 行，blob f727f1501f8545b79f2690c09089b385c9004ba7；記錄 Xiaomi 22041219NY／Android 12／Mali-G57 MC2／Vulkan 1.1.177、surface／swapchain／scene renderer 初始化、HOSIERY／SKIRT drag、雙指 camera takeover 與 Activity cleanup。依使用者明確說明，與 compile.log 視為同一 APK；log 的 revision 欄位差異不作為 APK 不同的判據。末尾沒有 SESSION_END，而是 EXIT_CLEANUP_STAGE call_returned=vulkan_destroy；依使用者說明的退出方式，不判定為 crash。
- 使用者回報 Debug build 成功且既有畫面功能正常；本輪沒有重新 build、install 或操作手機。

### 影響與驗證界線

從 df1284a62839a8867c8ca17cfeec31e7585d1d44 比較至本輪 HEAD 53518528574aa2507db67a0d9c1eb57d5bdf76ee，唯一提交只變更兩份 log 並以 debug6 三張圖取代 debug5 三張圖；沒有 C／GLSL／ABI／pipeline／asset source 變更。已讀取目前 shaders/vulkan/scene.frag，其 micro-normal 與 filtering 設定保持上述值。故本輪不改 source，也沒有 shader-to-APK build graph 變更。

本輪在 GitHub 上完成文件與影像檢視，沒有可用的本地 repository worktree、pinned NDK／SDK／MSYS2 toolchain、Bash／GLSL／SPIR-V toolchain 或連線 Android device；沒有執行 checker、host regression、GLSL compile、spirv-val、APK rebuild/install 或新的 device test。compile.log／debug.log 是使用者提供的既有同一版 APK 證據，不是本輪文件更新後的新測試結果。沒有實物樣本校準、matched capture A/B、fiber geometry 或 yarn/fiber multiple-scattering 實作。


## 68. 2026-12-26 Android AImageDecoder bounded CPU image decode source slice

### 需求與依據

Plan Phase 4／Detail §10.2 要求先完成 AAsset-backed CPU image decode，再獨立設計 Vulkan image upload。現有 android/assets/textures/ 僅有 .gitkeep，沒有可供整合的 texture payload；Windows src/resources.c 依賴 WIC／D3D11，不可加入 Android.mk。Android API 31 可使用 API 30 起提供的 NDK AImageDecoder。

### Source changes

- 新增 src/platform/android/android_image_decode.h／.c：silk_android_image_decode_asset 接收呼叫者已開啟且符合 runtime manifest policy 的 AAsset，以及明確的 encoded bytes／width／height／decoded bytes limits；silk_android_image_release 釋放 CPU pixels 並重設 metadata。
- Decoder 僅接受靜態圖片；先檢查 AAsset 長度，再建立 decoder，拒絕動畫，驗證寬高與上限，指定 RGBA_8888，取得 minimum row stride，檢查乘法溢位及 decoded byte ceiling，最後才配置與解碼。輸出 struct 必須先零初始化，且不可覆寫仍持有 pixels 的 struct；失敗路徑會刪除 decoder、釋放暫存 memory，且不發布半成品 output。
- 保存 source ADataSpace（包含可能的 ADATASPACE_UNKNOWN），不要求顏色轉換；AImageDecoder 不提供任意 embedded ICC profile bytes，Unknown 必須保持 unknown，不可猜成 sRGB 或 linear。記錄 source alpha presence，並要求 unpremultiplied／straight-alpha output。輸出的 CPU buffer 不等於 Vulkan image。
- android/jni/Android.mk 將新 module 加入 LOCAL_SRC_FILES，並加入 public NDK -ljnigraphics dependency。Minimum SDK 31 高於 AImageDecoder API 30 availability floor。
- scripts/check_android_env.sh schema 3→4：新增 source/header、Android.mk source/link、AAsset length、AImageDecoder static/format/alpha/dataspace/stride/decode/delete 與避免覆寫既有 output pixels 的 static assertions。
- Source commits：header `d1a08295d57d1789b417976753850c1c2d14cc54`；C implementation `72bc126959adc8aaed156d595fb8fe2711fc3269`；Android.mk `cc9d8b2af57d2cf0c5779eab7b0bf9d90fec2a88`；checker schema／contract `350b6d61c58df912c04a68d424e69ddb421a19ad`。

### Recursive impact review

- NativeActivity 已有的 Activity／assetManager ownership 不變；本 helper 由未來 asset/material owner 在 allowlisted asset 打開後呼叫，沒有把任意路徑讀取塞入 platform entry，也沒有改動現有 shader AAsset loader。
- scripts/build.sh 仍先呼叫 environment checker，再透過 ndk-build 讀取 Android.mk；因此新 source/link 透過既有 build graph 傳遞。沒有修改 Application.mk、build.sh、manifest、package.properties、asset-staging script 或 APK resource layout。
- libjnigraphics.so 是新增的 Android public NDK shared-library dependency；下一次 native link／APK ELF audit 必須確認其 DT_NEEDED。Checker 已檢查 link intent，靜態 assertion 不代表實際 link closure。
- 不改 src/resources.c、D3D11/WIC/COM、portable core、scene ABI-v3、vertex/frame/push-constant layouts、Vulkan renderer/resource owners、descriptor/pipeline、GLSL/SPIR-V manifest、shader build graph、simulation、input 或 lifecycle。
- android/assets/textures/ 仍沒有 texture；沒有 VkImage、staging buffer、image view、sampler、descriptor、material bind 或 draw path。Vulkan upload 是後續獨立切片。沒有對 silk.html 或 ref/ 中的素材自動匯入或轉換。

### Verification boundary

本輪依使用者要求沒有執行 environment checker、Bash syntax check、NDK compile/link、host tests、APK package/ELF audit、AImageDecoder runtime decode 或手機測試。現存 compile.log 記錄 checker schema 3，且產生於本次 source/link 變更前；debug.log 亦不是本輪新 build 的 runtime evidence。不得把舊 log 標記為本次功能 PASS。下一次驗收須在 pinned NDK/API31 環境跑 schema-4 checker、Debug／Release native build 與 APK DT_NEEDED audit，再以實際 PNG/JPEG 等 assets 驗證尺寸／stride／dataspace／alpha／error cleanup；之後另做 Vulkan image/staging upload 及資源生命週期設計。


## 69. 2026-12-26 靜態 Vulkan RGBA8 image upload source slice

### 實作

- 新增 `src/renderer/vulkan/scene_texture_upload.h/.c`，定義 `SilkVkSceneTexturePixels`、`SilkVkSceneTexture`、`silk_vk_scene_texture_create` 與 `silk_vk_scene_texture_destroy`。`SilkVkSceneTexture` 是 unique owner；不得 shallow-copy 或重複 destroy 同一組 handles。
- 只接受 caller 明確指定的 `VK_FORMAT_R8G8B8A8_UNORM` 或 `VK_FORMAT_R8G8B8A8_SRGB`。不從 ADataSpace 推測色域，不做 color conversion，不將 `ADATASPACE_UNKNOWN` 當成 sRGB/linear。
- 查詢 optimal-tiling sampled-image／transfer-destination format features 與 exact image-format usage properties；驗證 extent、sample count 與 CPU row-stride／size arithmetic。
- 使用 host-visible staging buffer，優先 coherent；non-coherent 時 flush whole allocation。將可能有 padding 的 CPU rows 緊密 copy 到 staging data，再以 one-time command buffer 執行 `UNDEFINED → TRANSFER_DST_OPTIMAL → SHADER_READ_ONLY_OPTIMAL`，最後建立 image view。
- 使用獨立 transient command pool 與 fence，不重用 per-frame command pool。upload 僅為初始化／低頻同步路徑；不加入 steady-state frame loop，不做 cross-queue ownership transfer。
- fence wait 失敗不直接釋放可能仍在使用的 staging/image；嘗試 queue-idle recovery，仍無法證明完成時將提交中的 GPU objects 保留為 pending-cleanup owner，交由 destroy 重試，且不得 sample/bind。

### Build graph 與遞迴影響檢查

- `android/jni/Android.mk` 加入 `scene_texture_upload.c`。
- `scripts/check_android_env.sh` schema 4→5：加入 source/header、Android.mk source、format feature、image usage、copy/layout transition、non-coherent flush、fragment read dependency、fence wait 與 pending-cleanup assertions。
- `scripts/build.sh` 已先執行 environment checker 再交由 ndk-build 使用 Android.mk；沒有改 build orchestration。未改 `Application.mk`、manifest、package properties、shader staging 或 asset staging。
- 更新 `IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`、`android/ASSETS.md`、本文件及 `docs/LAST_WORK_REPORT.md`。Plan Phase 4 仍未結案。
- 不改 AImageDecoder helper、Windows WIC/D3D11 resource path、portable core、scene ABI、vertex/frame/push-constant layout、GLSL/SPIR-V、descriptor/pipeline、renderer frame loop、simulation、input、lifecycle 或現有 assets/logs。
- `android/assets/textures/` 仍空；沒有 asset payload、manifest loader call site、sampler、descriptor、material bind 或 visible draw path。新 source helper 不會改變目前畫面。

### 驗證界線

- 已以 GitHub read-back 檢查新增 source、Android.mk、checker 及受影響文件；已做靜態 source/ownership/build-graph review。
- 本輪沒有可用的 NDK、Android/Vulkan development headers、Bash target shell 或 connected Android device。未執行 checker schema 5、Bash syntax check、NDK compile/link、host regression、APK／ELF audit、PNG/JPEG decode、Vulkan validation、texture upload 或 device test。
- 保存的 `tests/compile.log` 是 checker schema 4 且早於新 uploader；保存的 `tests/debug.log` 沒有 decode/upload event。兩份 log 均不驗證此 uploader。
- 沒有新增或替換實機截圖；本輪不報告任何新視覺結果。



## 70. 2026-12-26 Android README 使用者說明更新

### 修改範圍

- 依本 branch docs/WORK_PROMPT.txt，重讀 README、最近工作報告、WORK_STATUS、Plan／Detail、android/ASSETS.md、package.properties、Manifest、Application.mk、Android.mk、build/checker/shader/test scripts，以及完整 tests/compile.log、tests/debug.log。
- 重整 README.md 的 Android 平台狀態、目前功能範圍、host/toolchain prerequisite、NDK／SDK pinning、Linux／MSYS2 CLANG64 環境變數、preflight、Debug／Release／clean、shader/SPIR-V build、APK staging/signing/audit、host tests、實機 log 收集與驗證界線。
- 修正原 README 的過期資訊：Windows host 從 UCRT64 改為 CLANG64；補回正式 GLSL→SPIR-V compile／spirv-val／ABI reflection pipeline；SILK_BUILD_JOBS 預設值改為 1；更新目前 scene graphics pipeline／indexed draw／touch owner source 狀態；區分 AImageDecoder 已在舊 Debug build 編譯與 runtime decode 尚未驗證；區分新 scene_texture_upload source 已加入 Android.mk、但不在保存的 compile log 且沒有 runtime call site。
- 明確記錄現有 textures payload、decode-to-upload path、sampler/material descriptor binding、完整色彩管理、物理／視覺校準仍未完成。

### 影響檢查

- 使用者可見文件變更只在 README.md。另依工作規範新增本節並完整覆寫 docs/LAST_WORK_REPORT.md。
- 沒有修改 C／header、Android.mk／Application.mk、Bash/Python scripts、GLSL/SPIR-V、Android manifest/package properties、asset payload、test source 或 tests/compile.log／tests/debug.log。
- README 所述 build 命令、工具名稱、host 約束、環境變數、APK 路徑與 staging 行為均回查目前 branch scripts／設定檔；沒有將 README 文句當作 source/runtime 驗證證據。

### Evidence 與限制

- README 對保存證據採實際範圍：compile.log 101 行、debug.log 183 行，兩者 source revision 均為 545bc5f60db515b66e37078ff1ccf782d321bf51。compile log 為 checker schema 4，含 NDK r30／API 31／arm64-v8a、SPIR-V 1.3 validation/reflection、NDK compile/link、APK alignment/signing/audit；其 compile list 不含後來新增的 scene_texture_upload.c。
- debug log 記錄 Xiaomi 22041219NY／Android 12／Mali-G57 MC2／Vulkan 1.1.177 的 renderer/swapchain init／resize、STOCKING／SKIRT owner events、camera takeover 與 cleanup 至 call_returned=vulkan_destroy；沒有 AImageDecoder decode／texture upload event，也沒有 SESSION_END。README 沒有把它解讀為完整正常結束或 crash 證據。
- 本輪為 documentation-only，未執行 checker、Bash syntax、host regression、NDK build、APK package、install 或 device test；沒有新增實機圖片。未以舊 logs 宣稱最新 HEAD 已 build。

### Commit

- README 使用者說明：6b423a1ecd6908ba6509fbae1f34d68a9b4f5353。


## 71. 2026-12-26 Debug-only Vulkan texture upload smoke

- Source/checker implementation commit: `769b4427977b2f039a19a01740121b614a1da3a4`。
- 新增 Debug-only 2×2 RGBA8 UNORM in-memory upload/create/destroy smoke，使用 12-byte row stride 與 20-byte source buffer，測試 uploader 對 padded rows 的重排處理。
- 呼叫點位於 graphics device/queue 建立後、scene geometry upload 前；使用既有 graphics queue，位於 frame loop 啟動前。成功時檢查 image view 與 shader-read-only layout 並立即銷毀；失敗不改變既有 renderer 啟動行為。
- pending owner 若無法清除會留在 Debug renderer state，teardown 在 `vkDestroyDevice` 前重試；仍失敗時保留 device state，下一次 create 不可覆寫。此為 GPU resource lifetime 保護，不代表 device cleanup 已在實機驗證。
- checker schema 5→6，新增 Debug-only source/guard/order/padded-row/cleanup assertions。同步更新 README、ASSETS、Plan、Detail；`WORK_PROMPT.txt`、Android.mk、build.sh、Application.mk、GLSL/SPIR-V、scene ABI、descriptor/pipeline layout、frame loop、simulation、input/lifecycle、Windows source 與兩份 logs 均未修改。
- 保存的 build log revision `a6a2359` 已編譯/link uploader helper；device log 同 revision 尚無 smoke event，且不含 core-destroy／SESSION_END。新 smoke caller 是其後的 source change，尚未 build/device verified。
- 由 GitHub read-back 做 source/document consistency inspection；本機有通用 Bash／Clang／git，但沒有 checkout repo、MSYS2 CLANG64、pinned Android NDK／SDK 或 adb device，未執行 schema-6 checker、Bash syntax、host tests、NDK/Release build、APK audit 或 device smoke。Phase 4 保持未結案。

## 72. 2026-12-26 NDK incremental build provenance dependency correction

- Current branch evidence was rechecked after the user supplied the new logs. tests/compile.log records source revision 2abb8ce22a45e3cbe21d6a3e5500303a907c84aa, checker schema 6, compilation of android_vulkan_smoke.c, shared-library relink and successful APK alignment/signing/audit. This is incremental build evidence; only the smoke translation unit appears in the NDK compile output.
- tests/debug.log records two TEXTURE_UPLOAD_SMOKE status=success events for the 2×2 RGBA8 UNORM padded-row fixture and normal renderer/input/lifecycle events. Its logger header still says revision a6a23595d0d4d3ef7804e8ea397db3a05bead1e3, which differs from the build log. The smoke events establish execution of the diagnostic path; the stale header prevents treating its revision field as source provenance. The final log contains no SESSION_END or core-destroy marker.
- Root cause: passing revision/tree-state only as LOCAL_CFLAGS values did not make the existing Debug logger object depend on those changing values. An incremental NDK build could relink the newly compiled smoke caller with an old logger object.
- scripts/build.sh now writes silk_build_provenance.h under each variant's NDK_OUT/generated directory before invoking ndk-build. The header is replaced atomically only when its contents differ. Android.mk adds that directory to the include path; android_debug_log.c conditionally includes the header and keeps unknown fallbacks for direct/manual ndk-build use. The compiler-generated dependency file should then cause the Debug logger translation unit to rebuild when the revision or tree state changes.
- scripts/check_android_env.sh advances source checker schema 6→7 and checks generated-header creation/replacement, include wiring, logger include and fallback macros. Release still excludes android_debug_log.c; no Release source, shader, ABI, rendering or runtime path was changed.
- Updated README, ASSETS, Plan, Detail and this status/report pair. The saved tests/compile.log and tests/debug.log were not edited.
- Verification boundary: GitHub source read-back and static source/document consistency only. No local checkout, MSYS2 CLANG64, pinned NDK/SDK or adb device was available in this execution; schema-7 checker, Bash syntax, clean Debug build, incremental provenance rebuild, Release build, APK audit and device run were not executed. The provenance correction must not be called verified until a fresh build log and device log contain the same revision/tree-state values.


## 73. 2026-12-26 Debug-only AAsset decode-to-Vulkan upload smoke

- Read `docs/WORK_PROMPT.txt`, Android Phase 4 plan/detail, `docs/android/legacy/SILK_REF.md` and the corresponding legacy `silk.html` texture/shader sections. The HTML procedural yarn tile is descriptive reference only; this implementation adds a byte-pattern diagnostic fixture, not a transferred material.
- Add `android/assets/textures/rgba8_upload_probe.png`, a 2×2 8-bit RGB image whose expected decoded RGBA pixels are fixed. The Debug-only Vulkan initialization smoke opens this source-controlled path through the Activity `AAssetManager`, uses bounded AImageDecoder output, validates dimensions/alpha/stride/byte extent and exact pixel rows, then submits the decoded buffer through the synchronous `silk_vk_scene_texture_create` API.
- Ownership order: close AAsset immediately after decode returns; release decoded CPU memory only after synchronous upload returns; destroy the temporary image/view immediately; if cleanup is unresolved, transfer the owner into the existing Debug pending-texture slot before device teardown. The smoke creates no sampler/descriptor, samples/readbacks no pixels and issues no draw.
- Select `VK_FORMAT_R8G8B8A8_UNORM` only as a raw diagnostic byte format; preserve/log decoder dataspace without guessing or converting it. The fixture has no alpha channel or embedded profile and is not an optical calibration input.
- Update `scripts/build.sh` to exclude this exact probe from Release APK staging. Advance `scripts/check_android_env.sh` to schema 8 with PNG signature/chunk/CRC/inflated-pixel checks and source/owner/order/Debug-only/Release-filter assertions. Android.mk is unchanged because decoder/uploader modules were already included.
- Update README, Android asset inventory, implementation plan/detail, current work-status summary and this report. Do not modify supplied build/runtime logs.
- Verification boundary: GitHub source edits/read-back only. No shell checker, host tests, compiler, NDK build, APK package/signature/ELF audit, install or device run was executed after this source change. Existing logs are 102/217 lines and both identify source revision `fb7dc7894443451045466d9b8f5661713bb538d6`; they prove only the previous build and four in-memory `TEXTURE_UPLOAD_SMOKE` successes. No `TEXTURE_ASSET_UPLOAD_SMOKE` event exists yet. Phase 4 remains open.


## 22.32 AImageDecoder N32 channel-order-aware diagnostic upload (2026-12-26)

The saved Debug build/device evidence belongs to source revision 19e7d6dd30ed77e426971f1d0fad6e47f5b35b14. The 78-line compile log records checker schema 8 and successful NDK native compile/link, Debug APK packaging, v3 signing, ZIP alignment and APK/ELF audit. The 279-line device log embeds the same source revision. It records two successful in-memory TEXTURE_UPLOAD_SMOKE events and two AAsset smoke failures at decoded-pixel-values, with decode=0, decoder=0, upload_attempted=0. The decoder succeeded and dimensions/alpha/stride checks passed; the fixed RGBA byte comparison did not. The vk=-3 field is the initial placeholder because upload was not attempted, not a Vulkan failure. No SESSION_END was written.

The earlier test assumed ANDROID_BITMAP_FORMAT_RGBA_8888 always yields canonical RGBA bytes. The inspected AOSP ImageDecoder implementation maps the request to Skia kN32_SkColorType; Skia defines kN32 as a native 32-bit color type that can be BGRA or RGBA depending on build configuration. The observed device byte order itself was not preserved in the old log, so it must not be asserted retrospectively.

The Debug smoke now compares the complete 2×2 red/green/black/white fixture against both RGBA and BGRA layouts. Exactly one match chooses VK_FORMAT_R8G8B8A8_UNORM or VK_FORMAT_B8G8R8A8_UNORM. Non-matching or ambiguous bytes remain a failure; the first decoded pixel bytes are copied locally and emitted in the failure event before CPU pixels are released. The uploader now accepts matching RGBA/BGRA bytes in UNORM/SRGB variants and retains its runtime format capability queries. The checker advances to schema 9 and asserts the two layouts, unique classifier, matching VkFormat selection, unknown-byte diagnostic and uploader format list.

Recursive impact: the Debug smoke, generic uploader format allow-list, their header contracts and checker were changed. AImageDecoder allocation and cleanup, AAsset ownership, CPU pixel release, Vulkan staging/copy/barriers/fence/pending owner, Android.mk, Release asset exclusion, C/GLSL ABI, SPIR-V, draw pipeline, frame loop, simulation, input, lifecycle and Windows/WIC/D3D11 code remain unchanged. The temporary diagnostic image is not sampled, bound, read back or drawn.

Verification boundary: no schema-9 checker, host regression, NDK build, APK audit, install or physical-device run has been performed after this modification. Existing logs describe the earlier source revision and cannot prove the correction. Phase 4 remains open.


## 74. 2026-12-26 AAsset smoke fixture-byte correction

- Read docs/WORK_PROMPT.txt, current plan/detail/status/report, Android asset contract, decoder/uploader source, source checker, build staging logic, and the complete saved build/device logs before editing.
- The saved 79-line tests/compile.log and 229-line tests/debug.log both identify source revision b61a64cacaa68fb785a5f5ac1acbd6819da0770a. The build completed schema-9 preflight, SPIR-V ABI validation, NDK compile/link, Debug APK packaging, alignment, v3 signing and APK/ELF audit. Four device AAsset smoke attempts decoded successfully but failed at decoded-pixel-values, with upload_attempted=0; the log ends at APP_CMD_DESTROY without SESSION_END.
- Parsed the 74-byte 2×2 RGB PNG and compared its inflated scanlines with the embedded schema-9 PNG checker. The texels are red, green, black and white. The smoke's RGBA and BGRA arrays incorrectly represented the third texel as blue; therefore both complete layout comparisons failed before Vulkan upload. No decoder or uploader defect is established by those events.
- Corrected both C arrays in src/renderer/vulkan/android_vulkan_smoke.c. Added schema-10 checker logic that parses PNG chunks/CRC/IHDR/inflated scanlines and derives expected RGBA and BGRA byte arrays from those same pixels before comparing against the C initializers. This prevents the source fixture and packaged diagnostic PNG from drifting independently.
- Updated the uploader format contract in IMPLEMENT_DETAIL, corrected fixture descriptions and current build/device evidence in README, ASSETS, IMPLEMENT_PLAN and WORK_STATUS, and replaced LAST_WORK_REPORT. No changes to the PNG payload, decoder, Vulkan upload implementation, Android.mk, Release exclusion, shader/SPIR-V, scene ABI, visible draw pipeline, simulation, input, lifecycle, Windows/WIC/D3D11 source, or either saved test log.
- Recursive ownership review: AAsset still closes immediately after decode returns; decoded CPU pixels remain valid through the synchronous upload call and are released afterward; any unresolved Vulkan owner remains retained for cleanup before device destruction. The diagnostic remains Debug-only and performs no sampler/descriptor creation, sampling, readback or draw.
- Verification boundary: GitHub read-back and static byte/content inspection only. No schema-10 checker execution, Bash syntax check, host regression, NDK compile/link, APK audit, install or physical-device test was run after the edits. The schema-9 build and failed device events are historical evidence only; Phase 4 remains open.


## 75. 2026-12-26 Hosiery reference-texture research (research only)

### Search basis and repository state

- 依 `docs/WORK_PROMPT.txt` 完成 texture 搜尋；本輪讀取 `docs/LAST_WORK_REPORT.md`、本文件、`tests/compile.log`（78 行）與 `tests/debug.log`（429 行），並核對 hosiery roadmap、denier/rendering research 與 `android/ASSETS.md`。
- Branch 起始 HEAD：`fb804fcfbb0d299d9ca26f883eec8b60309b8445`。
- 原有參考：`ref/ashy_black_tights.jpg`、`ref/FZKcu4DaMAg3ag6_M.png`、`ref/morooka1999.pdf`。原檔均未改動。
- `android/assets/textures/` 仍只有合成 2×2 `rgba8_upload_probe.png`，不是 hosiery/material texture。

### 已核實的公開影像候選

1. **Alexander Klepnev 的 nylon hosiery microscopy series**（Wikimedia Commons，CC BY 4.0；各頁均列明作者、日期、原圖尺寸與授權）：
   - `Плетение нейлоновых чулок.jpg`：10,498 × 6,999 px；20.67 MB；2021-04-13；頁面 caption 明示 crossed polarizers + retarder。這是由兩張指定照片線索找到的另一張高解析偏光顯微圖。
   - `Черные чулки.jpg`：7,035 × 4,690 px；40 denier；2021-04-15。作者頁明示為顯微鏡下 40D nylon stockings。
   - `Плетение нейлоновых чулок плотностью 12 ден.tif`：5,429 × 3,620 px；149.97 MB；12D；頁面 caption 明示 crossed polarizers + retarder。
   - `Плетение нейлоновых чулок плотностью 20 ден.tif`：6,448 × 4,298 px；158.61 MB；20D；同樣明示 crossed polarizers + retarder。
   - `Чулки 30 ден.tif`：5,007 × 3,338 px；127.54 MB；30D；同樣明示 crossed polarizers + retarder。
   - `Плетение нейлоновых чулок плотностью 40 ден.tif`：7,060 × 4,707 px；190.18 MB；40D；同樣明示 crossed polarizers + retarder。
   - `Плетение нейлоновых чулок плотностью 40 ден 1.tif`、`...40 ден 2.tif`：各 5,419 × 3,613 px、112.06 MB；40D；各頁作者均為 Alexander Klepnev，CC BY 4.0。兩張 caption 沒有明示偏光器，不能在未核查原圖前假定光學條件相同。
   - 精確來源頁：  
     `https://commons.wikimedia.org/wiki/File:%D0%A7%D0%B5%D1%80%D0%BD%D1%8B%D0%B5_%D1%87%D1%83%D0%BB%D0%BA%D0%B8.jpg`  
     `https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA_%D0%BF%D0%BB%D0%BE%D1%82%D0%BD%D0%BE%D1%81%D1%82%D1%8C%D1%8E_12_%D0%B4%D0%B5%D0%BD.tif`  
     `https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA_%D0%BF%D0%BB%D0%BE%D1%82%D0%BD%D0%BE%D1%81%D1%82%D1%8C%D1%8E_20_%D0%B4%D0%B5%D0%BD.tif`  
     `https://commons.wikimedia.org/wiki/File:%D0%A7%D1%83%D0%BB%D0%BA%D0%B8_30_%D0%B4%D0%B5%D0%BD.tif`  
     `https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA_%D0%BF%D0%BB%D0%BE%D1%82%D0%BD%D0%BE%D1%81%D1%82%D1%8C%D1%8E_40_%D0%B4%D0%B5%D0%BD.tif`  
     `https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA_%D0%BF%D0%BB%D0%BE%D1%82%D0%BD%D0%BE%D1%81%D1%82%D1%8C%D1%8E_40_%D0%B4%D0%B5%D0%BD_1.tif`  
     `https://commons.wikimedia.org/wiki/File:%D0%9F%D0%BB%D0%B5%D1%82%D0%B5%D0%BD%D0%B8%D0%B5_%D0%BD%D0%B5%D0%B9%D0%BB%D0%BE%D0%BD%D0%BE%D0%B2%D1%8B%D1%85_%D1%87%D1%83%D0%BB%D0%BE%D0%BA_%D0%BF%D0%BB%D0%BE%D1%82%D0%BD%D0%BE%D1%81%D1%82%D1%8C%D1%8E_40_%D0%B4%D0%B5%D0%BD_2.tif`
2. **偏光顯微影像的解讀限制**：12D／20D／30D／部分 40D caption 明確為 crossed polarizers + retarder（交叉偏光片及補償片）。這些影像可用於辨識 loop、yarn bundle 與結構差異；其干涉色彩不是自然光下的黑色 hosiery albedo、BRDF 或 roughness 證據。
3. **Vigorini，`Particolare di calza di nylon.jpg`**：4,288 × 3,216 px；CC BY 4.0。頁面 caption 記載 extension tube、reversed 50 mm lens 及 flash；但 EXIF 將 flash 記為未閃光，故光源資訊內部不一致。沒有實物比例尺，適合作較大尺度孔隙／紗線束視覺參照，不作定量尺度依據。  
   `https://commons.wikimedia.org/wiki/File:Particolare_di_calza_di_nylon.jpg`
4. **MUSE，`Women nylon stockings 500x - SEM MUSE.tif`**：2,048 × 1,536 px；作者／機構欄為 Nicola Angeli/MUSE；CC BY-SA 3.0。500× SEM 與影像 20 μm scale bar 可提供纖維束尺度線索；SEM 灰階形貌不是布面 albedo/normal map。  
   `https://commons.wikimedia.org/wiki/File:Women_nylon_stockings_500x_-_SEM_MUSE.tif`
5. **Opaquetights99，`40 denier black tights.jpg`**：3,648 × 5,472 px；CC BY-SA 4.0；Canon EOS 6D。這是穿著狀態下的成品外觀參考，不是微結構貼圖。  
   `https://commons.wikimedia.org/wiki/File:40_denier_black_tights.jpg`
6. **Estelle Puleston（2025），`Lingerie & Hosiery Fabrics Under the Microscope`**：文章展示 5D nylon 與 20D polyamide 顯微影像，作者表示使用最高約 200× 的玩具顯微鏡。適合定性比較細絲／紗束／孔隙，但未核實到允許衍生及再散布的圖片授權，故不列為可直接採用資產。  
   `https://estylingerie.com/2025/05/04/lingerie-hosiery-fabrics-under-the-microscope/`

### 學術交叉驗證

- Elena Tomovska、Lubod Hes、Koleta Zafirova（2023），“Water vapour permeability of nylon pantyhose,” `Hemijska Industrija`, 77(3), 203–210, DOI: `10.2298/HEMIND230103019T`。出版社文章頁與 Vol. 77 No. 3 目錄均列作者為 `Lubod Hes`，並依官方作者 metadata 引用；先前讀取紀錄曾指出 PDF 標題頁可能拼作 `Lubos Hes`，本輪 PDF endpoint 無法開啟／截圖，故仍將其記為未獨立復核的 metadata mismatch。期刊政策明示所有投稿均經 peer review。來源：https://www.ache-pub.org.rs/index.php/HemInd/en/article/view/1089；https://www.ache-pub.org.rs/index.php/HemInd/en/issue/view/54；https://www.ache-pub.org.rs/index.php/HemInd/en/about。
- 論文 Figures 2–3：Olympus BX51、5×，22 dtex 與 78 dtex single-jersey sample 在 0%、100%、121%、144% biaxial extension 的顯微比較，每張圖有 0.2 mm scale bar；作者觀察伸長增加時 loop gaps 增大。這提供伸長依賴的結構對照，但樣本細度低於本專案 120D 標稱值，不能將圖內數值直接外插成 120D 材料參數。
- 文章網址：`https://www.ache-pub.org.rs/index.php/HemInd/en/article/view/1089`；DOI：`https://doi.org/10.2298/HEMIND230103019T`；PDF：`https://doiserbia.nb.rs/img/doi/0367-598X/2023/0367-598X2300019T.pdf`。

### 候選用途與決策

- **優先微結構參照**：Klepnev 40D 顯微系列；其中未明示偏光條件的兩張 40D 版本可先作一般顯微外觀候選，仍需取得原檔後核對拍攝／色彩資訊。
- **結構密度對照**：Klepnev 12D／20D／30D／40D 偏光系列。它們適合觀察不同名目 denier 下可見結構差異，但不能單獨證明同一紗線、針織規格或受控實驗下 denier 的因果效果。
- **纖維尺度參照**：MUSE 500× SEM；只供 fiber/bundle 尺度分析。
- **成品視覺參照**：原有 `ref/ashy_black_tights.jpg` 與 Opaquetights99 40D 黑色穿著照片；不能取代有尺度的顯微影像。
- **120D 線索**：Bellissima FAP 官方 `Micro 120` 頁標示 88% polyamide、10% elastane、2% cotton，且文字稱 cotton gusset；該組成不能直接當成絲襪腿部紗線組成。產品頁不是 texture asset。  
  `https://www.bellissimafap.it/en/products/micro-120`
- 本次**未找到**經核實可直接採用的 seamless/tileable hosiery PBR pack（albedo/base color、normal、roughness、height 等成套 map）。一般 nylon/woven-fabric PBR 不因名稱含 nylon 就視為 hosiery knit。

### 驗證限制與影響範圍

- 已核對公開檔案頁上的作者、尺寸、日期、授權及 caption；Klepnev 大型 TIFF 原圖約 112–190 MB，本輪沒有下載到本地並完成原始檔 pixel-level、ICC/profile、seam/tileability 或實際尺度校驗。不可把頁面預覽檢視說成原始 TIFF 完整 QC。
- Tomovska et al. PDF 的網頁文字與圖說可讀；本輪 PDF screenshot 工具回傳錯誤，未完成原始 PDF 頁面截圖檢查。
- 僅更新研究文件；沒有更改 source/header、GLSL/SPIR-V、build scripts/checker、Android.mk、runtime assets、測試原始檔或 Windows/D3D11 code；沒有把任何候選直接匯入 APK。
- 沒有執行 build、checker、host tests、APK audit、install 或 Android device test。既有 compile/debug logs 是舊有 evidence，不是本輪 texture 驗證。


## 76. 2026-12-26 Texture catalogue expansion and physical hosiery appearance model research

### Repository baseline and evidence reread

- 起始 branch HEAD：`b579947956bf7d23faa89e6b156a462f13c13001`；起始 WORK_STATUS blob：`8f22cb03357e280a4a0c984dc3a5e10290597789`。
- 依本文件與 `docs/WORK_PROMPT.txt` 順序重讀 `docs/LAST_WORK_REPORT.md`、本文件、`tests/compile.log`（78 行）及 `tests/debug.log`（429 行）；另核對 `docs/android/HOSIERY_PHYSICS_ROADMAP.md`、`docs/android/HOSIERY_DENIER_AND_RENDERING.md`、`android/ASSETS.md` 與目前 `shaders/vulkan/scene.frag`。
- Existing build/device evidence remains the prior snapshot: source revision `134eebb12b730ae1beeea6195fc7ea92ed62992e`; Debug build/package/SPIR-V validation/audit recorded success; target Xiaomi 22041219NY / Android 12 / Mali-G57 MC2 / Vulkan 1.1.177 records two synthetic 2×2 image upload successes and two AAsset decode/upload successes (RGBA). No production hosiery texture sampling/draw, Release validation, new device run or complete session-end evidence is added by this work.
- Repository still has only `ref/ashy_black_tights.jpg`, `ref/FZKcu4DaMAg3ag6_M.png`, `ref/morooka1999.pdf` as pre-existing `ref/` assets; `android/assets/textures/` still contains only the 2×2 diagnostic probe.

### Texture source index

- Created and then expanded `ref/TEXTURES_SEARCH.md`. It separates actual hosiery microscopy, SEM, worn appearance photographs, garment construction diagrams, commercial product appearance/specification pages and generic nylon PBR texture packs.
- Included Alexander Klepnev's 12D/20D/30D/40D nylon stocking microscopy series (CC BY 4.0 by per-file Commons page); Vigorini's nylon stocking macro; MUSE nylon-stockings SEM (CC BY-SA 3.0); DrHughManning's silver-plated nylon conductive-knit SEM (CC BY-SA 4.0, morphology only); Opaquetights99 40D black tights photo (CC BY-SA 4.0); Antique Rose nylon stockings photo; Erik Liljeroth/Nordiska museet 1954 inspection photograph (CC BY 4.0); Mary Mark Ockerbloom / Science History Institute Du Pont Nylon packaging photo (CC BY-SA 3.0); fully-fashioned stocking photos/diagrams; Science Museum Group Enkalon micromesh object photo (CC BY-NC-SA 4.0).
- Included product observation pages for Wolford 15D, FALKE 30D, Calzedonia 100D, 40D retail hosiery, Bellissima Micro 120 and Fiore 120D; commercial page imagery is not treated as reusable source texture.
- Included 3DTextures generic nylon PBR maps (Diffuse/Normal/Displacement/Roughness/AO and one Opacity variant) with the site's CC0 statement. They are woven/synthetic fabric, not hosiery knit, and their opacity map is not hosiery pore-fraction data.
- Added Commons search-category indices for nylon stockings, textile fibre microscopy, MUSE SEM, tights construction/detail and pantyhose.
- Explicitly distinguish file-page licenses (CC BY, CC BY-SA, CC BY-NC-SA) from museum catalogue metadata licenses. A file's reuse permission must not be inferred from a category page or adjacent descriptive text.

### Physical appearance model investigation

- Literature cross-checks: Morooka et al. (1999) measured incidence/view-angle and yarn-structure dependent reflection-point distributions in pantyhose leg knit; Aliaga et al. (2017) modelled individual textile-fiber scattering from optical/geometric/fabrication parameters and matched measured yarn scattering; Zhu et al. (2023) analytically aggregates fiber-level light transport into ply/yarn shading; Khattar et al. (2026) represents knitted stitches parametrically and aggregates microgeometry/visibility over the pixel footprint. The 2026 “texture-free” method is not literally zero-texture: it retains small 1D ply/fiber microgeometry data and a knit-pattern representation.
- Current `shaders/vulkan/scene.frag` was read. It already contains an anisotropic dielectric microfacet approximation (GGX-like distribution, Smith-style masking-shadowing term and Schlick Fresnel), procedural course/wale periodic signals, screen-footprint filtering, an analytic micro-normal perturbation and a deformation-following anisotropy tangent. However:
  - base RGB is an appearance input, not wavelength-resolved dye/fiber absorption;
  - roughness, micro-height and UV periodic frequencies are provisional visual controls, not measured sample parameters;
  - `in_visual_stretch` is a legacy-derived visual scalar, not a calibrated deformation/strain measure;
  - HOSIERY alpha is explicitly a preview coverage proxy multiplied by one minus a yarn-transmission preview proxy; it is not measured pore fraction or BTDF;
  - the shader does not yet represent separate fiber-body transmission, open-loop/pore transmission, spectral absorption, yarn/fiber multiple scattering, or calibrated directional BTDF.
- Therefore the proposed target is not just an RGB “physical color” constant. It is a **spectral, bidirectional, deformation-dependent appearance model for a thin open-knit fibrous sheet**, with separate reflected and transmitted radiance, body/backing contribution through pores, and multi-scale aggregation.
- The working equation is the two-sided spectral rendering relation:
  `L_o^+(λ,ω_o) = ∫_{Ω+} f_r^{++}(λ,ω_i,ω_o) L_i^+(λ,ω_i) |n·ω_i| dω_i + ∫_{Ω-} f_t^{-+}(λ,ω_i,ω_o) L_i^-(λ,ω_i) |n·ω_i| dω_i`.
  `f_r` is the same-side spectral BSDF and `f_t` is the opposite-side BTDF. The visible color is produced only after spectral radiance is mapped through CIE color-matching functions and a display/color-management transform.
- At the fiber level, use wavelength-dependent complex refractive index / absorption and fiber cross-section/orientation; for a homogeneous absorbing dielectric, `μ_a(λ)=4πκ(λ)/λ` is the absorption coefficient implied by the extinction coefficient `κ`, but this is only a component of a fiber-scattering model, not a complete knit model.
- At yarn/knit level, aggregate filaments into plies/yarns; represent stitch loops parametrically and derive course/wale geometry and projected opening fraction from the deformed fabric state. A first-order area mixture `L_o ≈ φ_open L_behind + (1-φ_open)L_yarn` is only an approximation: `φ_open` depends on deformation and viewing/lighting geometry, and the covered-yarn term must still account for reflection, absorption, transmission, self-shadowing and multiple scattering.
- At far-field scale, integrate loop/yarn geometry, visibility and scattering statistics over the pixel footprint rather than merely increasing a high-frequency texture. Retain low-frequency spatial variation or procedural stochastic fields for dye variation, yarn irregularity, stitch variation, seams and imperfections; a uniform physical model cannot invent missing spatial information.
- Physical color/appearance cannot be uniquely recovered from an uncontrolled RGB photo: illumination spectrum, exposure, camera spectral sensitivities, geometry, angle, backing, stretch and color processing are confounded. Use controlled samples and spectral/angle measurements to identify parameters rather than fitting a screenshot alone.
- `120D` constrains nominal yarn linear mass density only (`120 g / 9000 m = 1.333…×10^-5 kg/m`); it does not determine filament count/DPF, yarn construction, knit gauge, stitch length, area density, thickness, pore fraction or optical coefficients. The existing `elastic=65` remains a legacy setting, not an established constitutive parameter.

### Proposed research gates (not an implementation authorization)

1. Acquire a documented hosiery sample and record yarn composition/covering, total and component linear densities, filament count/DPF, course/wale density, stitch length, thickness, areal mass, relaxed dimensions and controlled biaxial extension.
2. Obtain calibrated microscopy with scale bars in relaxed and stretched states, and quantify loop geometry/opening fraction without inferring physical scale from uncalibrated product photos.
3. Measure spectral reflectance and transmittance / directional BRDF-BTDF under known illumination, incidence/view angles, backing and stretch. Separate yarn reflection, yarn-body transmission and pore transmission as far as measurement permits.
4. Fit and validate fiber/yarn scattering parameters against measured samples; derive an effective knit-level model; couple geometry and pore visibility to the physical deformation gradient, not the legacy visual-stretch scalar.
5. Compare close/middle/far renderings under matched camera, pose, stretch, light, exposure and backing; aggregate microstructure over pixel footprints and retain only the maps/procedural variation still needed.
6. State calibration domain and uncertainty. A model calibrated on a 40D sample must not automatically be described as calibrated for 120D tights.

### Files, commits and verification boundary

- `ref/TEXTURES_SEARCH.md`: created at `f6e6b98058bdcb09bcb93c7d96e31651581b3833`, subsequently expanded at `e29f1f56e411366f55e5b2351db6186b8488a596`.
- This status section is documentation-only. No source, shader, runtime asset, build script, checker, test source, `tests/compile.log`, `tests/debug.log` or existing `ref/` image/PDF was modified.
- No original candidate image bytes were fully downloaded/checked for ICC profile, pixel statistics, scale calibration or tileability; the existing unknown PNG `ref/FZKcu4DaMAg3ag6_M.png` remains unknown.
- No build, checker, host regression, Release build, APK audit, install, device test or image-render comparison was run.
- The appearance-model equations and stages are a research proposal, not an accepted or calibrated material specification. Any future source change must separately pass the implementation plan's ownership, ABI, shader/build graph and controlled visual/material-measurement gates.


## 77. 2026-12-26 Texture catalogue metadata reconciliation

- Re-read `ref/TEXTURES_SEARCH.md` after creation and caught duplicate Du Pont packaging-photo row and a duplicated §6.1 Commons category block. Both duplicates were removed; only one file row and one category index remain.
- The publisher's article page and Vol. 77 No. 3 contents both list the second author of “Water vapour permeability of nylon pantyhose” as **Lubod Hes**. The journal's official About page states that all contributions are peer reviewed. Current catalogue uses the publisher's bibliographic spelling and links the peer-review policy.
- A separate PDF copy could not be opened by the web PDF endpoint in this turn, so the earlier note that its title page may read “Lubos Hes” could not be independently rechecked. Do not silently replace the publisher's official metadata with the unverified alternative.
- Latest `ref/TEXTURES_SEARCH.md` catalogue correction commit: `6f5fdacc3ee5860e561a66f1c20c5245d4f3fcf4`. This is documentation-only; no texture bytes were downloaded or added.
- No source, shader, runtime asset, build/checker, test source/log, or device behavior changed. No build, host test, APK audit, install, or device test was run.


## 78. 2026-12-26 Hierarchical yarn shading paper author verification

- Checked the publisher's abbreviated author listing against NVIDIA Real-Time Graphics Research's project page for “A Practical and Hierarchical Yarn-based Shading Model for Cloth.” The latter spells the third author **Julien Aubry**; the catalogue and this report now use that name. Do not conflate it with Jean-Marie Aubry, who is an author of the separate Khattar et al. 2026 knitted-fabric paper.
- Source: https://research.nvidia.com/labs/rtr/publication/weidlich2023hierarchical/ ; publisher DOI: https://doi.org/10.1111/cgf.14894 .
- `ref/TEXTURES_SEARCH.md` bibliographic correction commit: `8ffa2066525aeb5fcaec4ea5bb35d0ee098eacef`. Documentation-only; no source, shader, asset or test changes.


## 79. 2026-12-26 Second-pass hosiery texture research and physical color model

### Scope

- Re-read docs/WORK_PROMPT.txt, ref/TEXTURES_SEARCH.md, current docs/LAST_WORK_REPORT.md, docs/android/WORK_STATUS.md, tests/compile.log (78 lines) and tests/debug.log (429 lines), plus hosiery physics roadmap, denier/rendering research, implementation plan/detail and Android asset contract.
- Branch starting HEAD: 6bab28179e91bbdc7f02063cd389d0ac9d6090fb.
- Work remained research-only; no implementation.

### New sources integrated into ref/TEXTURES_SEARCH.md

- Tobias ToMar Maier: three Wolford Cotton Velvet Rib tights images (two full-length product photos and one panty-section close-up), CC BY-SA 3.0; product described as 54% polyamide/nylon, 35% cotton, 11% elastane. These are ribbed/opaque garment references, not smooth black hosiery maps.
- Dgs525: Donna con collant di nylon trasparenti sulle gambe.jpg, 1,600 × 1,160, CC BY 4.0; transparent tights on legs, uncontrolled photographic reference only.
- Bevaringstenestene / Museumssenteret i Hordaland: Jana nylon stockings in packaging.jpg, 1,200 × 947, CC BY-SA 4.0; museum product-history record for seamless Jana stockings from Janusfabrikken.
- Nylon 40x.JPG: Commons infers Edward Dowlman as author from the copyright claim (not machine-readable author metadata); EXIF date 2005-10-12; 1,024 × 768; 532 KB; Public Domain; categorized as textile-fibre microscopy, not hosiery.
- Черные чулки.jpg Commons metadata adds ASCII Kolor stitching | 4 pictures, LDR, sRGB. This is a four-image stitched micrograph, not a calibrated seamless tile; no scale bar/magnification calibration.
- Added peer-reviewed studies:
  - Miloš Lozo, Ivo Lovričević, Željka Pavlović, Zlatko Vrljičak (2021), “Designing compression of preventive compression stockings,” Journal of Engineered Fibers and Fabrics, 16, DOI 10.1177/15589250211060406. SAGE confirms double-anonymized peer review and CC BY 4.0. PA 40/60 dtex f40/f60 plus elastane 22/17 dtex f7, E32 hosiery machine; Figures 3/4 give knit structures and force–elongation.
  - Miloš Lozo, Željko Penava, Ivo Lovričević, Zlatko Vrljičak (2022), “The Structure and Compression of Medical Compression Stockings,” Materials, 15(1), 353, DOI 10.3390/ma15010353. PubMed author metadata verified; Materials peer-review policy and CC BY 4.0 verified.
- The full source links, dimensions, authors, license and limitations are in ref/TEXTURES_SEARCH.md §10.

### Physical color/appearance model research

- Refined the model distinction: Khattar et al. 2026 is a multi-scale knitted-fabric appearance/geometry model, not a calibrated spectral color model.
- “Texture-free” means no large conventional precomputed 2D knit maps or explicit complete yarn/fiber geometry; the paper still uses knit-pattern representation and about 0.02 MB of 1D yarn microgeometry textures. The reported 99.5% memory and 1.2–1.4× speed results apply only to the paper's baseline/test scenes.
- Added a spectral radiance → BSDF/BTDF → pixel-footprint integration → CIE XYZ → display RGB model outline, a two-path pore/yarn transmission approximation, parameter hierarchy (fiber/yarn/knit/deformation/optics), and inverse-problem identifiability constraints to docs/LAST_WORK_REPORT.md.
- Corrected previously malformed LaTeX escape characters in the report's radiative-transfer, Beer–Lambert, CIE XYZ and denier equations.

### Verification boundaries

- Browser displayed the original Klepnev JPEG, and Commons page metadata was inspected. Local download failed due DNS resolution; no local byte/hash, ICC profile, pixel statistics, seam or tileability QC was performed.
- No new images were added to ref/ or runtime assets. No C/header, shader, build script/checker, tests, logs or Windows/D3D11 files were changed.
- No build, host test, APK audit, install or Android device test was run. Existing logs remain older evidence for revision 134eebb12b730ae1beeea6195fc7ea92ed62992e.
- No source implementation or texture import was authorized by this research update.


## 80. 2026-12-27 HOSIERY_PHY_MODEL 物理推導澄清

### 範圍與依據
- 依 docs/WORK_PROMPT.txt 先讀取本文件、docs/LAST_WORK_REPORT.md、本狀態文件、tests/compile.log（78 行）及 tests/debug.log（429 行）；另讀取 hosiery physics roadmap、denier/rendering 文件、GitHub LaTeX 規則及 main/silk.html。
- 本輪目標文件是 main:docs/HOSIERY_PHY_MODEL.md；以原有 11 個主章節為骨架，補強章內推導，沒有重新安排主章節。
- main/silk.html 檢查基準 blob：a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57。HTML 只作 legacy reference，不作物理真值。

### 物理／數學澄清
- 從無源 Maxwell equations、線性均勻非磁性介質與時間因子 convention，推導複數折射率平面波衰減及 mu_a = 4 pi kappa / lambda_0；明確區分材料內吸收與紗線／布面有效傳輸。
- 補入纖維界面 Maxwell boundary conditions、Fresnel s-polarization amplitude coefficient、Poynting-flux transmission 定義，以及局部平面近似的曲率限制。
- 修正並明確定義兩側 rendering equation 的法線、入射／出射方向、半球及 BTDF radiance convention。
- 將開孔混合式從 pixel-footprint weighted integral 推出；使用 L_pore 與 L_covered，避免將紗線覆蓋區錯誤簡化為純 yarn-only radiance。
- 補充 energy conservation 與跨介質 generalized reciprocity 的 convention 限制，並將被動性（能量不增益）與互易性（constitutive reciprocal symmetry）分開陳述。
- 由 surface deformation gradient 推導 wale/course tangent 更新與面積倍率，並明確指出面積倍率不等於 pore fraction。
- 說明 radiative-transfer equation 的微分事件平衡假設、散射係數與 phase-function 單位；區分 Maxwell coherent field、radiative transfer、Monte Carlo radiance sampling 與 QED。
- 釐清 CIE XYZ 是光譜 radiance 的標準觀察者加權積分，不能由 XYZ 唯一反推材料光譜。
- 依前次文獻核對紀錄，將 Zhu et al. 2023 第三作者更正為 Julien Aubry；為避免只列非中文題名，替文內引用論文與 CIE dataset 題名補上繁體中文譯名。

### 變更與驗證界線
- main:docs/HOSIERY_PHY_MODEL.md 更新 commits：c6b6ff7cb7f0b6d56beda398d923e5449a5ab03e、e905f3e20cea3cdf11366d6794423986987ff023、8ba81e5ceed35a52f659da9cba5c9357b5a7473c、4a48fec538e9803e97b95ffd1b466d36116239c、e6b1105961c60e009b207d83629682b299101526。
- 本文件的 display-math 檢查：所有 $$...$$ 均在單一實體行；沒有 \\operatorname；開孔混合式已改為 footprint 推導版本。
- 本輪只修改研究文件及本工作紀錄；沒有修改 C/header、shader、build scripts/checker、tests source、runtime assets 或兩份測試 log。
- 未執行 build、host tests、SPIR-V validation、APK audit、install、Android 實機測試或圖像比較。既有 logs 仍只代表其記載的 2026-12-26 舊 revision 與診斷範圍，不是本輪驗證。
- 公式與參數是模型推導／研究設計，不代表已取得目標 120D 實物的 n(λ)、κ(λ)、BRDF／BTDF 或 pore geometry 校準值。

## 81. 2026-12-27 HOSIERY_PHY_MODEL GitHub Markdown／LaTeX 語法校正

### 範圍與依據
- 依 `docs/WORK_PROMPT.txt` 的順序，完整讀取前一份 `docs/LAST_WORK_REPORT.md`、本狀態文件、`tests/compile.log`（78 行）及 `tests/debug.log`（429 行）。
- 目標為 `main:docs/HOSIERY_PHY_MODEL.md`。專案規則 `docs/GITHUB_MARKDOWN_LATEX_RULES.txt` 存在於 `native-armv8-dev`，從該 branch 讀取；在 `main` 查找同一路徑得到 404，故未假定 main 具有此規則檔。
- GitHub 官方文件交叉核對：Writing mathematical expressions、Basic writing and formatting syntax、Organizing information with tables。依據包括 inline/display math delimiter、code span、table pipe 與 table cell inline formatting 規則。

### main 文件修訂
- 將原有 92 處行內公式統一改為專案指定的 `$\`...`$` 語法；另將表格中的 `n(λ)` 與 `κ(λ)` 標為數學式，行內公式共 94 處。
- 將獨立成行的 Fresnel `r_s,t_s` 公式及 deformation area ratio `J_s` 公式改為單行 `$$...$$` display math；原有 13 個 display blocks 加上兩個轉換後共 15 個。
- 將雙側 rendering equation 的半球記號由 `\Omega^+`／`\Omega^-` 統一為正文已定義的 `\Omega_+`／`\Omega_-`。
- 將 §6 Radiative transfer 條目中的公式及說明段落縮排到有序清單第 2 項，避免後續第 3、4 項的清單結構中斷。
- 將 §9 現況審計表中的函式、屬性及程式識別符改用 Markdown code spans；清除 §4.1 後多餘的連續空行。未改寫物理推導、公式值、章節次序或資料主張。

### 靜態檢查
- 目標文件回讀：272 行；11 個 H2 主章節及 12 個 H3 子章節仍保留。
- 94 個 inline math 均使用專案格式；15 個 display-math block 各自完整位於單一實體行，且前後保留空行。
- 無 `\\operatorname`；原有 `\Omega^+`／`\Omega^-` 用法已消除。
- 兩個 Markdown table 共 16 行（含標題與分隔列），每列維持三欄；程式識別符已用 code spans 標示。
- §6 的 radiative-transfer 公式及說明仍隸屬有序清單第 2 項，後續第 3、4 項編號連續。
- main 從本輪起點 `e6b1105961c60e009b207d83629682b299101526` 比對至本輪結果，只有 `docs/HOSIERY_PHY_MODEL.md` 一個檔案變更；兩個 main commits：`1e2c65d79aa66eb294baec5e73ac62018715e00a`、`61eeae370b384cd8b82460c9190dd0f63d1de0c8`。
- `docs/LAST_WORK_REPORT.md` 本輪完整覆寫 commit：`11fb031e20c0046143a054da93d08384e808af04`。

### 驗證限制
- 本輪按 GitHub 官方語法及 repository 靜態規則檢查檔案內容，並以 GitHub API 回讀 commit diff；無法直接檢視 GitHub 網頁最終渲染畫面，因此不宣稱已完成 live-render visual inspection。
- 未執行 build、host regression、SPIR-V validation、APK audit、install 或 Android 實機測試。既有 compile/debug logs 是 2026-12-26 舊 revision 的證據，不是本輪測試。
- 僅修改 main Markdown 文件與本 branch 工作紀錄；沒有修改 source/header、GLSL/SPIR-V、build scripts/checker、tests source/log、runtime assets 或 ref binary files。


## 82. 2026-12-27 Split hosiery optical and mechanical models on main

### Scope and source audit

- Followed docs/WORK_PROMPT.txt; read the prior docs/LAST_WORK_REPORT.md, current docs/android/WORK_STATUS.md, tests/compile.log (78 lines) and tests/debug.log (429 lines) before changes.
- Also read the Android hosiery physics roadmap, denier/rendering research, GitHub Markdown/LaTeX rules, relevant implementation-plan/detail sections and docs/android/legacy/SILK_REF.md sections covering stocking drag, collision, strain and skirt drape.
- ref/ contains two hosiery images, TEXTURES_SEARCH.md and morooka1999.pdf. The PDF is a pantyhose optical-reflection study, not a mechanical constitutive reference; it was not used as mechanical evidence. No reference binary was changed.
- Audited main/silk.html at blob a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57. Main HTML defaults are fabric.denier=20 and elastic=65; native Android scope's 120D is a separate fixed target. They must not be conflated.

### Main branch changes

- Renamed docs/HOSIERY_PHY_MODEL.md to docs/HOSIERY_PHY_OPTICS_MODEL.md; changed its title and added an explicit warning that it covers optical appearance only, not material mechanics or garment dynamics.
- Added docs/HOSIERY_PHY_MECH_MODEL.md, separating finite surface kinematics, wale/course stretch and shear, orthotropic nonlinear membrane energy, local shell bending energy, areal inertia, rate dependence/hysteresis, dressing pre-strain, boundary conditions, contact pressure, unilateral contact, friction, self-/cross-leg collision, collision proxies and render/simulation mesh separation.
- Added a source audit of the existing silk.html hosiery patch solver, radial body collider, face correction, visual strain proxy, contact-skin relief, pose deformation and skirt-only PBD drape. The document explicitly distinguishes heuristic/visual state from calibrated stress or strain.
- Added six peer-reviewed journal references, with original English titles, Traditional-Chinese translations, bibliographic details and DOI/publisher links. The papers' sample/material limitations are stated; no paper's coefficients are transferred to the target hosiery.
- The new model does not assign unmeasured material constants. It states that 120D is yarn linear density and that elastic=65 is not a constitutive coefficient.
- Main silk.html and all runtime/source/build/test assets remain unchanged.

### Main commits and read-back

- 8c4ac2bfedc43f86c95a7fe0fbfb18b455245df7: initial atomic optical/mechanical document split and rename.
- An intermediate document patch was found by GitHub API read-back to have duplicated content; it was superseded rather than treated as valid.
- 7b74d9e3942bc0568086274c297011003bfe5c8c: final corrected main HEAD. Final mechanics document blob 1a008e788bd531b1c98ba44e5d12ecbff4edf7c3; optics document blob 81d84cd65fe87c77b5383a0703355ee39398c7d2.
- Verified old docs/HOSIERY_PHY_MODEL.md returns NOT_FOUND; both new paths resolve on main. silk.html remains at its original blob SHA.

### Static document checks

- Final mechanics document: 280 lines, 15 single-line display-math blocks, 79 inline math spans, no \operatorname; every display formula has blank lines before and after.
- The optical document retains its original body apart from the new filename/title and scope notice.
- Local cross-link filenames resolve to the two new main-branch documents.
- Static source/Markdown inspection only. GitHub's final rendered page was not visually inspected in a browser.

### Verification limits

- No material sample, biaxial tensile data, bending test, leg-form pressure measurement or calibrated contact/friction data was available; the new file is a research model and implementation review, not a calibrated material specification.
- No build, host regression, SPIR-V validation, APK audit, install, Android device test, screenshot comparison or performance test was run.
- Existing compile/debug logs were read but not modified; they are historical evidence, not this task's verification.
- No source/header, shader, runtime asset, build script/checker, test source/log or ref/ binary was modified.


## 83. 2026-12-27 HOSIERY_PHY_MECH_MODEL 物理推導與 GitHub Markdown 澄清

### 範圍與依據

- 依 `docs/WORK_PROMPT.txt` 先完整讀取前一份 `docs/LAST_WORK_REPORT.md`、本狀態文件、`tests/compile.log`（78 行）及 `tests/debug.log`（429 行）；另讀取 GitHub LaTeX 規則、hosiery physics roadmap、denier/rendering research、legacy source audit 及 main `silk.html` 相關實作。
- main 目標文件起始 blob：`1a008e788bd531b1c98ba44e5d12ecbff4edf7c3`；`silk.html` 參考 blob：`a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57`。
- 本輪依 branch policy 只修改 main 的 `docs/HOSIERY_PHY_MECH_MODEL.md`；本狀態與報告只更新於 `native-armv8-dev`。沒有把文件研究描述成 Android implementation。

### 物理內容澄清

- 收斂 homogenization 適用條件：求解尺度須大於 stitch pitch；若 loop rotation、yarn contact／sliding 主導局部行為，則需回到 meso-scale model。
- 統一 surface kinematics：以 `F_s` 映射 wale/course tangent，從 tangent length ratio 得到方向伸長；shear 明確定義為同一法線慣例下有向夾角變化 `gamma = theta - theta_0`，不再把 cosine 誤稱為 shear angle。面積倍率 `J_s` 僅為中面面積比，不等同 pore fraction 或厚度變化。
- 定義 membrane energy 為單位參考面積能量（J/m² = N/m），說明無應力參考構形、局部二次近似及其穩定條件；bending energy 獨立於 membrane energy，並標明係數須實測校準。
- 修正構形混用：分開 reference first-Piola stress resultant `P_s` 與 current membrane resultant `N_s = J_s^{-1} P_s F_s^T`；動量平衡改用 `Div_{S_0} P_s` 與每單位參考面積外力，並補入 shell bending variation 的等效面力。逐項標明單位，沒有把 N/m 的膜內力合力稱作 Pa 的三維 Cauchy stress。
- rate dependence 以耗散勢表示時，限縮其適用條件；permanent set、stress relaxation、cyclic softening 等歷史效應需 internal variables，不能由單一 scalar damping 推出。
- 穿著平衡補上 frictionless quasi-static potential energy 及一階變分條件，區分 stationary solution 與穩定局部 minimum；幾何投影到腿面不等於已求得材料平衡。
- 由微小曲面面片兩側 tension 方向隨曲率轉動的法向合力，推導 `p ≈ N_1 kappa_1 + N_2 kappa_2`；再說明 wale/course 對齊的特例、含 shear 的 tensor-curvature contraction、量綱及圓柱／球面 sanity check。明確限定忽略局部 bending force 的薄膜近似與有號曲率慣例。
- contact 部分區分 complementarity、求解方式及材料本構；normal projection 改為一般 implicit function 的 gradient-normal Newton step，精確 signed-distance 情況才有 unit-gradient 簡化；friction 區分 static／kinetic coefficient 及 slip direction。
- §7 重新對照目前 main `silk.html` 實際的 local drag patch、radial collider、face samples、visual strain proxy、contact-skin relief、pose deformation 與 skirt-only PBD，並維持 legacy heuristic 不等同實測材料力學的界線。
- 保留原有 10 個主章節及章節先後；調整章內推導順序與必要的定義，沒有將文件改寫成新的章節架構。

### 引用、文件格式與靜態驗證

- 保留六篇同行評審期刊論文，核對作者、原文標題、出版資料及 DOI／出版社紀錄；英文題名附本文繁體中文譯名。樣本為 compression hosiery、medical stocking、knitted implant、reinforced knit 或一般 cloth solver，文件明示不可直接移植其材料係數到目標黑色褲襪。
- 對照 `docs/GITHUB_MARKDOWN_LATEX_RULES.txt` 與 GitHub 官方 mathematical expressions、Markdown formatting 及 table 指引。
- 最終 main 文件回讀 blob：`3188420ac83121abaadf5fc2939fff1c81887ac0`；348 行、10 個 H2 主章節、18 個 H3 子章節、27 個單行 display-math blocks、149 個 repository-format inline-math spans。
- 靜態檢查：26 個 display blocks 都只佔一個實體行，且前後有空行；沒有 `\\operatorname`、未配對／未包裹的美元符號或 fenced code block；H1 唯一；表格保留三欄結構，程式識別符以 Markdown code spans 標示；相對連結目標仍存在。
- 曾在一次中間小修訂的 GitHub 回讀中發現 JavaScript replacement token 將文件前綴插入能量段落；該中間狀態未視為成果，已於後續 commit 修復。最終回讀確認重複標題與重複內容均已消失。
- 另補足推導鏈：以 `δF_s = ∇_{S_0}δχ` 和 `δW_m = P_s : ∇_{S_0}δχ` 說明面內虛功，再由 surface integration by parts 得出 reference surface divergence 與邊界 traction；定義 bending energy variation 所對應的等效面力；把 current-area contact traction 轉成 reference-area density 時乘上 `J_s`；normal projection 由 signed-distance function 的一階線性化推出。
- 另針對單邊接觸補正受約束平衡：無 active contact 區域使用 stationarity；active contact 以 KKT multiplier、`g ≥ 0`、`p ≥ 0`、`pg = 0` 表示，虛功積分採 reference area 並乘 `J_s` 推前 current pressure。對未 distance-normalize 的 implicit field，明確區分 level-set multiplier 與物理壓力 `p_phys = lambda_phi * |grad(phi_b)|`。
- main 比較起始 commit `7b74d9e3942bc0568086274c297011003bfe5c8c` 至最終 commit `066eccbfcedbabba13928744311486abd60df3c0`：唯一變更檔案為 `docs/HOSIERY_PHY_MECH_MODEL.md`（116 additions／48 deletions）。最終 target blob 如上。

### 驗證界線與影響

- 本輪完成 GitHub API read-back、來源程式碼檢視及 Markdown／LaTeX 靜態檢查；沒有在瀏覽器直接查看 GitHub 最終 rendered page，因此不宣稱 live-render visual inspection 已通過。
- 沒有目標褲襪實物、biaxial／cyclic／shear／bending 測試、leg-form 壓力量測或已校準 friction data；文件仍是研究模型與 legacy source review，並非已校準材料規格。
- 沒有執行 build、host regression、SPIR-V validation、APK audit、install、Android 實機測試、性能測試或 image comparison。既有 compile/debug logs 只作為先前歷史紀錄；兩份 log 未修改，也不能證明本輪文件內容或物理模型。
- 沒有修改 C／header、GLSL／SPIR-V、renderer／simulation source、build script／checker、tests source/log、runtime assets、`silk.html` 或 `ref/` binary。


## 84. 2026-12-27 HOSIERY_PHY_MECH_MODEL 泛函分析與變分正規化

### 範圍與讀取證據

- 依 `docs/WORK_PROMPT.txt` 的要求，讀取該工作提示、上一份 `docs/LAST_WORK_REPORT.md`、本狀態文件、`tests/compile.log`（78 行）及 `tests/debug.log`（429 行），再讀取目標 main 文件與 `docs/GITHUB_MARKDOWN_LATEX_RULES.txt`。
- compile log 的記錄 revision 是 `134eebb12b730ae1beeea6195fc7ea92ed62992e`、Windows host 的 Android build；debug log 是同一 revision 的 Xiaomi 22041219NY NativeActivity session（2026-12-26）。兩份 log 都是舊 revision 證據，並非本輪文件修改的測試。
- main 修改前基準 commit：`066eccbfcedbabba13928744311486abd60df3c0`；基準文件 blob：`3188420ac83121abaadf5fc2939fff1c81887ac0`。

### 泛函分析正規化

- 在原有 10 個 H2 主章節及其順序內，新增 §3.2.1 函數空間與可微性說明；沒有改變主章節架構。
- membrane deformation 使用二維曲面上的 `W^{1,q}(S_0; R^3)`、`q > 2`；說明 Sobolev embedding 給出連續代表，使 gap constraint 可逐點定義。另定義 Dirichlet trace 的虛位移空間、admissible set、rank/non-degeneracy 與有限能量條件。
- shell bending 另使用 `H^2(S_0; R^3)`，明確區分 membrane 與 shell 的正則性要求。
- 將 membrane energy 寫成定義於開鄰域的實值泛函，列出能量與導數的 growth bound，說明何時可假設積分泛函為 `C^1`，並定義 Fréchet derivative 為作用於虛位移空間的有界線性泛函。
- 由 `D F_s[chi](eta) = grad_{S0} eta` 與 chain rule 得到膜能量的一階弱變分；再明列 `P_s in H(Div_{S0})` 的額外條件，才使用 surface integration by parts。補上 conormal trace、對偶邊界配對、Dirichlet 邊界項消失及自然 traction 的解讀；不具 divergence regularity 時保留弱式，不宣稱逐點強式。
- bending energy 先以 `H^2` 上的 `C^1` 泛函及其弱導數定義；只有具額外 regularity 且可合法再次分部積分時，才定義 pointwise bending force density。避免預設高階導數必然是普通函數。
- 將總勢能寫成 Fréchet derivative 的組合；區分無 active contact 的一階必要 stationary condition 與局部極小的充分條件。
- 對 body non-penetration 先寫局部 variational inequality；再說明需 gap mapping differentiability 與 constraint qualification 才能引入 KKT multiplier。當 gap 值域取 `C(S0)` 時，dual multiplier 一般可為非負 Radon measure；只有其對參考面積絕對連續時，才可寫成 `J_s p dA_0` 的 current-pressure density。明確區分 measure multiplier 與 pointwise pressure function，並說明 multiplier 在 stationarity 導數中固定。
- 沒有將材料參數、壓力值或 solver 行為假裝成已量測／已實作結果。

### 最終 main diff 與靜態檢查

- 最終 main commit：`a3960d5db5956d7bdf44d5c7c0b1e77ad3111e07`。
- 最終文件 blob：`5f1b15efeab3f51d4a0cbbcf5076851e6ab8a6a5`。
- 與基準 commit `066eccbfcedbabba13928744311486abd60df3c0` 比較，唯一變更檔案為 `docs/HOSIERY_PHY_MECH_MODEL.md`，net diff 為 48 additions／14 deletions。
- 最終文件 382 行、1 個 H1、10 個 H2、19 個 H3、33 個單行 display-math、212 個 repository-format inline-math。
- 所有 display-math 均在單一實體行且前後留空行；沒有未配對美元符號、`\\operatorname` 或 fenced code block；相對連結仍在；沒有改動既有表格。
- 編輯過程曾有中間更新產生格式錯誤的暫存版本；已從乾淨基準 commit 還原內容並重新套用修改。最終 compare 已核實淨變更只有目標 MD；中間版本不作為成果。

### GitHub Markdown 與驗證限制

- 專案格式依據 `docs/GITHUB_MARKDOWN_LATEX_RULES.txt`；GitHub 官方資料：
  - https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/writing-mathematical-expressions
  - https://docs.github.com/en/get-started/writing-on-github/getting-started-with-writing-and-formatting-on-github/basic-writing-and-formatting-syntax
  - https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/organizing-information-with-tables
- 嘗試直接開啟 GitHub 最終 blob 頁面，但本次 web page fetch 回傳 inaccessible/internal error；因此只能確認 GitHub API 回讀與 Markdown／LaTeX 靜態規則，不能宣稱已目視確認最終網頁渲染。
- 未執行 build、host regression、SPIR-V validation、APK audit、install 或 Android 實機測試；未修改 source、shader、build、test 或 runtime asset。既有 compile/debug logs 不是本輪測試結果。

## 85. 2026-12-27 HOSIERY_PHY_MECH_MODEL GitHub Markdown／LaTeX 嚴格查核

### 範圍與修改前證據

- 依 WORK_PROMPT 規定，重新讀取工作提示、上一份 LAST_WORK_REPORT、WORK_STATUS、compile.log、debug.log、GitHub Markdown／LaTeX 專案規則及 main 目標文件。
- 工作提示 blob：bd5e9bbde0ed3d4c3cac402145f98a5948e7f345；專案 LaTeX 規則 blob：b4e8c23da71dbcc5c6f57e6d749809e4b72a0b15。
- compile.log 為 78 行，blob 5d4fff7b5ac2ded5fa62b71dc6ed691e08f9ce9a；debug.log 為 429 行，blob 6d965c3c69b802045a7b2c2b39706035886f2974。兩份 log 均屬 revision 134eebb12b730ae1beeea6195fc7ea92ed62992e 的舊 build／device evidence，沒有修改，也不是本輪 Markdown 測試。
- main 目標文件起始 commit：a3960d5db5956d7bdf44d5c7c0b1e77ad3111e07；起始 blob：5f1b15efeab3f51d4a0cbbcf5076851e6ab8a6a5。

### 查核與修正

- 對照 docs/GITHUB_MARKDOWN_LATEX_RULES.txt，檢查全部 inline/display math、delimiter 配對、單行 display 限制、公式前後空行、禁止的 operatorname、數學環境及專案的向量／運算記號慣例。
- 發現 §3.2.1 heading 原為 H3，與父節 §3.2 同層；修正為 H4，令章節樹為 §3.2（H3）→ §3.2.1（H4），保留所有 10 個 H2 主章節及原有次序。
- 首次出現的 Tr 與 rank 記號補上文字定義：Tr 為 Sobolev trace operator；rank 為線性映射的 rank。Div 的弱 surface-divergence 意義在 H(Div) 說明段落中已有定義。
- 沒有更改公式的分隔語法；行內仍採 repository 指定的 $`...`$，區塊仍採單一實體行的 $$...$$。

### 最終靜態結果

- 最終 main 文件：382 行、1 個 H1、10 個 H2、18 個 H3、1 個 H4。
- 33 個 display-math blocks，全部完整位於單一實體行，且前後均有空行；214 個 inline-math spans，全部採 repository 格式。
- 全部公式的花括號配對及 left/right 配對檢查通過；沒有未配對／未包裹美元符號、未配對 inline code backticks、operatorname、matrix／array environment 或 fenced code block。
- 唯一 Markdown table 位於第 305–316 行，共 12 列；每列均有三欄，header separator 為三欄且每欄至少三個 hyphens，前方保留空行。表格內 inline math 與 code spans 的分隔符均配對。
- 兩個相對連結均已實際確認目標存在：docs/HOSIERY_PHY_OPTICS_MODEL.md（blob 81d84cd65fe87c77b5383a0703355ee39398c7d2）及 ../silk.html（blob a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57）。外部連結語法有效；本輪沒有對全部外部學術連結逐一作 HTTP 可用性重驗。
- 對照 GitHub 官方文件：Writing mathematical expressions、Basic writing and formatting syntax、Organizing information with tables。

### 最終 diff 與限制

- 最終 main commit：35cd85bc639e3c64d73f0d05ce33dac1c52d7e67；最終 blob：16176c049968439ed8d2f4e5c4b5e7907be193b0。
- 與起始 commit a3960d5db5956d7bdf44d5c7c0b1e77ad3111e07 比較，唯一變更檔案為 docs/HOSIERY_PHY_MECH_MODEL.md，2 additions／2 deletions。
- 中間曾有一次 JavaScript replacement 將 $` delimiter 誤作 replacement token，導致暫時性文件膨脹；GitHub API read-back 即時發現後，已從乾淨起始 blob 重建並重新更新。中間損壞版不作為最終成果；最終 API read-back 與 compare diff 已確認淨變更只有上述兩處修正。
- GitHub 官方 Markdown 頁面的數學表達式、表格及基本格式規則已核對；但本次 GitHub page fetch 對最終 blob 回傳 inaccessible/internal error，故沒有瀏覽器目視渲染驗證，不能宣稱 live rendered page PASS。
- 未執行 build、host regression、SPIR-V validation、APK audit、install 或 Android 實機測試；此工作只修改 Markdown 文件及工作紀錄。

## 86. 2026-12-27 HOSIERY_PHY_MECH_MODEL 嚴格模型與 Markdown／LaTeX 查核

### 依據、分支及修改範圍

- 依 native-armv8-dev/docs/WORK_PROMPT.txt（blob bd5e9bbde0ed3d4c3cac402145f98a5948e7f345）及上一份 LAST_WORK_REPORT、WORK_STATUS、tests/compile.log、tests/debug.log 工作；工作文件依既有 branch policy 維持 main 目標文件、native-armv8-dev 工作紀錄。
- 完整對照 native-armv8-dev/docs/android/HOSIERY_PHYSICS_ROADMAP.md（blob 81d3da94bcb1f0fcf5668e6eb2ff9f8062dcdbc2）及 docs/android/HOSIERY_DENIER_AND_RENDERING.md（blob 3e8249fe183352525fc939a06ce44c44d60c253e）；兩者均要求區分物理模型與 legacy HTML heuristic、120D 僅為 yarn linear density、elastic 65 不可當作 constitutive coefficient，且未有量測時不得宣稱已校準。
- 原始 main 模型基準為 2026-12-27 截圖提交後的 HEAD（base 60145ad0d601bb9657e5fe2e366c516fa4ba9f89）；最終 main commit 為 93f0594ac2cc967059ecea91b5dfd7469259492e，blob 8b735d28e2e07576bfbd44abbf28cd33f55ba6ab。與該基準比較，唯一變更檔案為 docs/HOSIERY_PHY_MECH_MODEL.md，7 additions／5 deletions。
- docs/GITHUB_MARKDOWN_LATEX_RULES.txt 僅存在於 native-armv8-dev，本輪在該 branch 修改；最終 commit 176d21d022555a135d11e3fc0dddee23754f8a37，blob be6bdde1f66d62bce9bc297fabcecc071124198d。

### 模型內容查核與修正

- 對照 physics roadmap、denier/rendering 文件及 main silk.html（blob a9f6f1001a1ac4b55e7a4ee8491c2eba33015a57）。模型維持 10 個主章節、mechanics／optics 分工、120D／elastic 65 的正確解讀，且未新增未量測的材料常數；第 7 節 legacy solver／PBD／contact heuristic 的界線未改變。
- 修正 §3.2.1 的變分域敘述：將開鄰域上的 C1 energy extension 與物理 admissible set（rank、trace、contact 等限制）分開；Frechet derivative 由開鄰域上的延拓定義，再限制至 virtual displacement space。變分路徑只需留在 extension domain，不再錯誤要求每一點均須屬 admissible set 或保持 immersion。
- 進一步澄清 shell 的 H2 regularity 不會自動使 immersion／metric non-degeneracy set 成為 H2-open；若採較強 W2p（p>2）拓撲，須一致非退化並同步重定義 Xb/Vb；否則須明確構造 H2-open C1 extension。
- 明定 Wb 是每單位 reference area 的 bending energy density，與總勢能積分 dA0 一致；若採 current-area density，換算時須乘 Js。
- 修正截圖標示的 Fréchet directional-derivative 公式，將 boldsymbol 參數明確加括號，並將 h→0 寫為 h→ 0；未改動原有章節順序及 10 個 H2 主章節。

### 截圖問題的判讀

- md_form_error1.png 的清單源碼為標準有序清單，項目採一致編號、縮排，前後有空行，粗體 ** delimiters 成對。截圖同時可見 1. 與 ** 標記，較符合 raw/source view；這些標記在原始碼中可見本身不是 Markdown parser error。未取得該截圖所對應的 GitHub rendered preview，故不把它宣稱為已確認的渲染缺陷，也沒有為消除 source marker 而破壞有效清單。
- Latex_form_error1.png 指向 §3.2.1 的方向導數行。已作穩健的參數分組與空格修正；但因 GitHub rendered page fetch 不可用，不能確認其最初失敗是由未加括號的 boldsymbol、parser context 或檢視模式所致，亦不能宣稱 live rendering 已通過。

### Markdown／LaTeX 規則更新與靜態驗證

- 在 GITHUB_MARKDOWN_LATEX_RULES.txt 新增第九節：區分 raw/source view 與 rendered preview；規定清單 marker／縮排／空行及 emphasis 配對；display math 不放入 list/table/blockquote/code context；新增／修改的 boldsymbol 使用明確參數分組；單一公式異常先隔離最小 TeX source。
- 最終 main 模型 384 行；heading count 為 H1=1、H2=10、H3=18、H4=1；33 個 display-math blocks 均完整位於單行，前後有空行；inline-math delimiters 數量相等且逐行配對；無 fenced code block、tab 或 operatorname。
- 原有 Markdown table 為 12 行、每列三欄；§1 五項清單維持一致有序清單語法。兩個相對連結仍解析至 main 上存在的 HOSIERY_PHY_OPTICS_MODEL.md 與 silk.html。
- main 最終 commit 與基準比較僅改動 HOSIERY_PHY_MECH_MODEL.md；沒有改動 screenshots、silk.html、source、shader、runtime、build 或 tests。

### 驗證限制

- 已由 GitHub API 回讀兩個修改檔案並執行 delimiter／heading／table／link-source 靜態檢查；無法取得 GitHub 最終 rendered page，因此未完成瀏覽器視覺渲染驗證。
- tests/compile.log（78 行）及 tests/debug.log（429 行）皆屬 source revision 134eebb12b730ae1beeea6195fc7ea92ed62992e 的既有 Android build／device 記錄；兩者未修改，不是本輪文件驗證證據。
- 未執行 build、host regression、SPIR-V validation、APK audit、install 或 Android 實機測試；本輪僅為物理模型文件與 Markdown／LaTeX 規則文件的查核與修正。

## 87. 2026-12-27 修正 HOSIERY_PHY_MECH_MODEL 的 GFM emphasis／math-link 解析衝突

### 根因核實

- 更正 §86 的錯誤判讀：兩張使用者截圖顯示的是 GitHub rendered result 中粗體星號及公式 delimiter／括號未正常呈現，不能再歸因為 raw/source view。
- GFM spec 的 right-flanking delimiter 規則要求 closing `**` 不得在前一字是 Unicode punctuation、後一字又是非空白且非標點字元時使用。文件中的全形冒號 U+FF1A 是 Unicode punctuation（Po），其後「以／目」為 CJK letter（Lo）；所以 `**材料層：**以`、`**重要限制：**目前` 等結尾 `**` 不能關閉 strong emphasis。
- GFM inline-link grammar 將緊接 `(` 的 matched square-bracket text 視為 inline link。公式 `DE_m[\boldsymbol{\chi}](\boldsymbol{\eta})`、`D\Pi[\boldsymbol{\chi}](\boldsymbol{\eta})` 等都含有 `](...)`，會與連結語法衝突；原圖公式失效的現象與此一致。
- 注意：`\left[...\right](...)` 仍包含原始字元序列 `](`，不是安全修法；`\lbrack...\rbrack(...)` 或在 `]` 與 `(` 間插入空白才會打斷連結 token。

### 修改

- main `docs/HOSIERY_PHY_MECH_MODEL.md`：將 15 個 `**label：**文字` 改成 `**label**：文字`，覆蓋 §1 的五層架構與重要限制，以及 §6 的 radial profile、primitive、body mesh、SDF、simulation/render/collision mesh、microgeometry、LOD 標籤。
- 同文件修正 15 個導數／方向導數表示，在 `]` 與 `(` 間加入一個 source whitespace（例如 `DE_m[\boldsymbol{\chi}] (\boldsymbol{\eta})`）。TeX math mode 忽略一般 source whitespace，因此保留原本數學結構及視覺間距。
- native-armv8-dev `docs/GITHUB_MARKDOWN_LATEX_RULES.txt`：移除上次新增的整段泛用 raw/source-preview 規則，改以精簡第九節只記錄本次確認的兩個 parser edge cases；補上 CommonMark、GFM、GitHub math docs 與 LaTeX spacing reference。文件由 139 行縮至 121 行。

### 驗證

- Unicode category check：`：` U+FF1A = Po；`以` U+4EE5、`目` U+76EE = Lo。
- Pandoc 3.1.11.1 GFM parser regression：`**材料層：**以` 未形成 strong，`**材料層**：以` 轉成 `<strong>材料層</strong>`；其餘 15 種標籤的同型修正亦在同一 fixture 中全部產生 strong element。
- GFM link regression：`D[\chi](\eta)` 被解析為 `<a href="\eta">\chi</a>`；`D[\chi] (\eta)` 不再形成 link。以 `gfm+tex_math_dollars` 渲染 `$$D[\boldsymbol{\chi}] (\boldsymbol{\eta})=0.$$` 時，數學表達式保持方括號／函數參數，空白不改變 TeX math spacing。
- main 模型回讀：384 行；H1/H2/H3/H4 = 1/10/18/1；33 個 display-math 全部單行且前後留空行；240 組 inline math delimiter 開閉數相等；公式內沒有 `](`；15 個 `] (` 安全分隔；沒有 CJK 標點後緊接一般文字的 strong closer；18 個 HTTPS Markdown links；12 行三欄表格；無 fenced code block、tab 或 `\operatorname`。
- 原有兩個相對連結仍解析至 main 上存在的 `HOSIERY_PHY_OPTICS_MODEL.md` 與 `silk.html`。沒有修改其他模型章節、研究引用、表格、`silk.html`、source、shader、build、tests 或 runtime assets。

### 提交與限制

- main 最終 commit：`02f8d183848e1c6c7b46271320a0cad42d4a7c17`；目標 blob：`2a242ad9b4cfadce46eaf7e9b6e39bbcc8403bfc`。與本輪基準 `93f0594ac2cc967059ecea91b5dfd7469259492e` 比較，僅 `docs/HOSIERY_PHY_MECH_MODEL.md` 有變更（26 additions／26 deletions）。
- native-armv8-dev rules 最終 commit：`a745cfcb09806bfbedf006c9744bc71d2dea9e71`；blob：`8192623cc34f3ade743a52ab571293140bd4ad75`。與前一工作紀錄 commit `56539a701056cc65d5721c75f6bc14e919b5b912` 比較，僅 `docs/GITHUB_MARKDOWN_LATEX_RULES.txt` 有變更（6 additions／24 deletions）。
- GitHub connector 可回讀 Markdown source，但未提供可目視判定的 live rendered HTML；故本輪未宣稱 GitHub browser preview PASS。Pandoc GFM regression 是 parser-level test，不冒稱完全等同 GitHub production renderer。
- `tests/compile.log`（78 行）與 `tests/debug.log`（429 行）記錄舊 source revision `134eebb12b730ae1beeea6195fc7ea92ed62992e` 的 Android build/device session，不是本輪 Markdown 驗證。本輪未執行 build、host regression suite、SPIR-V validation、APK audit、install 或 Android 實機測試。


## 88. 2026-12-27 全 branches Markdown 語法衝突掃描與修正

### 範圍與方法

- 依 docs/WORK_PROMPT.txt 先讀工作提示、前次報告、狀態與 tests/compile.log／tests/debug.log；兩份 log 保持不變，且不是本輪 Markdown parser 測試證據。
- 由 GitHub branches API 列舉並逐一盤點 8 個 branches：main、native-armv8-dev、native-d3d11-dev、native-d3d11-foundation、native-d3d11-stable-0.0、native-d3d12-rtx4060-dev、perf/device-result-optimization-2026-12-23-rebased、perf/device-result-optimization-2026-12-23。各 branch 的 docs/ recursive tree 均回報 truncated=false。
- 掃描文件中的 CommonMark/GFM strong-emphasis closing delimiter：先排除 inline code，再檢查粗體閉合符前為 Unicode punctuation、後接非空白非標點字元的情形。數學掃描涵蓋單行 display math 及 repository inline-math 格式，檢查原始 ]( token。
- WORK_LOG.md 等 append-only 歷史紀錄不作語義改寫；工作紀錄中的原始語法示例也不當作文件正文修正對象。未因規則掃描而改動 source、HTML、shader、tests 或 runtime assets。

### 規則文件

- 7 個非 main branches 均有 docs/GITHUB_MARKDOWN_LATEX_RULES.txt；確認並同步加入／保留精簡的 Markdown 解析衝突條目：closing ** 的 right-flanking 條件，以及數學內容 ](...) 與 GFM inline-link 的衝突。main 沒有此規則檔，依既有 branch policy 不另建立副本。
- 規則只記錄已確認的兩種衝突，沒有重複既有 inline/display math、單行 display、operatorname 或其他數學規範。

### 文件修正

- main/docs/HOSIERY_PHY_OPTICS_MODEL.md：修正 4 個標籤，將標點移出粗體範圍。
- native-d3d11-dev：修正 FEET_RECONSTR.md、HOSIERY_DENIER_AND_RENDERING.md、HOSIERY_PHYSICS_ROADMAP.md、IMPLEMENT_DETAIL.md、IMPLEMENT_PLAN.md、SILK_REF.md、WORK_STATUS.md、TIGHTS_SHADER_TO_REAL.md、GARMENT_RECOVER.md 中的同型強調標記。
- native-d3d11-stable-0.0：修正 FEET_RECONSTR.md、HOSIERY_DENIER_AND_RENDERING.md、HOSIERY_PHYSICS_ROADMAP.md、IMPLEMENT_DETAIL.md、IMPLEMENT_PLAN.md、SILK_REF.md、WORK_STATUS.md。
- native-d3d11-foundation：修正 HOSIERY_DENIER_AND_RENDERING.md。
- native-armv8-dev：掃描並修正 Android 文件中符合條件的強調標記；重新掃描選定的 Android normative docs 未再發現命中。
- 兩個 perf branches：修正掃描命中的 HOSIERY／implementation／SILK_REF／WORK_STATUS 文件。native-d3d12-rtx4060-dev 所檢查的文件未發現需修正的命中。
- HOSIERY_PHY_MECH_MODEL.md 的先前 ] ( 修正保持不變；本輪在已掃描的數學區段未發現新的 ]( 命中。這不代表所有未逐一列出的歷史文本或 code sample 均已做完整 browser rendering 驗證。

### 驗證限制

- 修改採用保守的行內文字替換：只在 Markdown 正文中把標點移出 strong emphasis；inline code 內的字面範例不改。每個變更檔均由 GitHub Contents API 依當前 blob SHA 更新。
- 未取得 GitHub rendered HTML／瀏覽器預覽，故不宣稱 production renderer 的目視驗收 PASS；未執行 Android／Windows build、host tests、shader validation 或實機測試。
- 本輪沒有修改 tests/compile.log、tests/debug.log，也沒有把舊 log 當成本輪驗證結果。

## 89. 2026-12-27 HOSIERY_PHY_MECH_MODEL 物理內容核對與推導補強

### 範圍與依據

- 依 native-armv8-dev 的 docs/WORK_PROMPT.txt 執行；先讀取工作提示、前次報告、WORK_STATUS、docs/GITHUB_MARKDOWN_LATEX_RULES.txt，以及 tests/compile.log、tests/debug.log。規範與工作紀錄位於 native-armv8-dev；目標模型位於 main。
- 主要修改只發生於 main 的 docs/HOSIERY_PHY_MECH_MODEL.md；沒有改寫 silk.html、solver、shader、build、tests 或 runtime assets。
- main 目標檔由 384 行變為 470 行。原有 10 個 H2 主要章節、18 個 H3、1 個 H4 及 H1 保持不變。

### 物理核對與修改

1. 補上 RVE 尺度分離與 homogenization 的代表性條件，並明確指出 knit loop 幾何、紗線非線性、接觸／滑移主導時不可用宏觀 stiffness 任意補償。
2. 釐清 wale/course 夾角、有限伸長、Green–Lagrange directional components、mixed shear component、面積倍率及 material objectivity。更正 Green–Lagrange strain 是有限應變度量；只有以伸長量代替它的線性近似需要小應變條件。
3. 由方向長度及夾角的微分推導 W_m 對 F_s 的 chain rule，說明 P_s^e 是儲存能的功共軛導數，並指出 wale/course 退化時角度導數會病態。
4. 將 membrane、bending、membrane–bending coupling 的厚度降階關係寫明；補充 coupling 不可先驗視為零，E_b 與 f_b^0 的定義包含 W_b 及 W_mb 的弱變分貢獻。
5. 區分彈性 resultant、以 C_s 與 Cdot_s 表示的客觀 rate-dependent viscous resultant，以及動量平衡使用的總 resultant；保留歷史依賴材料需要 internal variables 的限制。
6. 補充穿著 course 周長比只能在閉合、拉緊且無滑移等條件下解讀為平均 course stretch；區分鬆弛參考構形、穿著預應變及相對穿著狀態的增量伸長。
7. 從 surface divergence 推導曲率引起的法向力，列出包含法向慣性與其他外力的平衡式；補上圓柱／球面 sanity check，並指出負的支撐壓力意味著該處須解除接觸並重新求解。
8. 與 §5.1 的 contact multiplier 換算銜接：非距離正規化 implicit field 的物理壓力為 lambda_phi |grad phi_b|，不能把未換算 multiplier 直接當 Pa。補充 Coulomb slip 的非正功率與 stick friction cone。
9. 更新實作次序與驗收條件，將 shell bending／coupling 量測、客觀黏性耗散及摩擦耗散分別列入；沒有目標材料數據時不宣稱係數已校準。

### 新增／補充學術依據

- 新增 [7]–[13] 共七篇期刊論文書目：針織單元胞、plain-knit fabric mechanics、圓柱上 pantyhose stitch geometry、shell 厚度降階、finite-strain shell theory，以及 tension-field wrinkling 的理論與實驗比較。
- 逐項核對新增項目的題名、作者、期刊資訊及 DOI；各文獻研究樣本並非全部為一般褲襪，文件已明示不得直接移植其材料係數。未引用非同行評審的材料本構研究作為本構證據。
- 研究連結與 DOI 已放入 main 文件參考文獻 [7]–[13]；沒有長段直接引文。

### 靜態檢查及提交

- main 最終 commit：4a86c271d974031401a0fbd299f2591e907b2226；目標 blob：f5073a1bf067aefe50a9c625db638b1df76e8f96。
- 回讀 main 文件後，標題層級仍為 H1/H2/H3/H4 = 1/10/18/1；413 個 inline/display math expression 的 TeX curly-brace group 全部平衡；47 個 display-math block 均各自位於單一實體行；366 組 inline-math delimiter 開閉數相等；沒有 malformed display block、\operatorname 或 display-math raw ]( link conflict；參考文獻共 13 項。
- 已明確區分物理推導、待量測本構假設及尺度近似。上述檢查是 source-level 靜態檢查，不代表 GitHub production renderer 或 TeX engine 已執行。

### 限制與未執行項目

- 尚無目標褲襪的 yarn composition、filament count／diameter、loop geometry、wale/course biaxial/shear tests、bending tests 或 cyclic rate data；因此本文件不提供或宣稱已校準任何目標材料係數。120D 仍只代表線密度，不可由此推得厚度、孔隙率或彎曲剛性。
- tension-field 是大尺度鬆弛應變／平均拉力近似，不會解析真實皺褶波長或局部表面形貌；需解析皺褶時須使用具 bending regularization 的 shell。
- 未執行 TeX engine、GitHub browser rendered preview、build、host tests、SPIR-V validation、APK audit、install 或 Android 實機測試。
- tests/compile.log 與 tests/debug.log 已依工作提示讀取但沒有修改；其內容是先前 source revision 的歷史 build/device 記錄，不是本輪物理模型或 renderer 驗證結果。

## 90. 2026-12-27 HOSIERY_PHY_OPTICS_MODEL 物理查核與推導補強

### 範圍、分支與影響檢查

- 依 native-armv8-dev/docs/WORK_PROMPT.txt、docs/GITHUB_MARKDOWN_LATEX_RULES.txt、上一份 LAST_WORK_REPORT.md、WORK_STATUS.md 及兩份測試歷史 logs 執行。工作指引／報告／測試紀錄依既有分支規則留在 native-armv8-dev；目標模型只修改 main。
- main 起始 HEAD：4a86c271d974031401a0fbd299f2591e907b2226。最終 main commit：40bc27035fdc76c4378cc7e20344392f5b41900b；目標 blob：0f0a00588a862cae966479b1891cc3a617d455d7。過程包含首輪模型修訂 commit 6280c6a3205f78f3e65810eccf606aed05014ea8 及後續推導順序／文字修正 commit 40bc27035fdc76c4378cc7e20344392f5b41900b。
- 比較起始與最終 main commits，唯一變更檔案為 docs/HOSIERY_PHY_OPTICS_MODEL.md（兩次 commit 合計 63 additions／37 deletions）。silk.html、HOSIERY_PHY_MECH_MODEL.md、shader、source、assets、build 與 tests 均未修改。
- 已檢查文件相互連結：optics 文件仍連至 HOSIERY_PHY_MECH_MODEL.md，mechanics 文件反向連至 optics 文件；兩者的範圍分工仍一致。對 mechanics 文件只作相依性讀取，沒有修改。

### 物理核對與修改

1. **複數介電響應與纖維本體吸收**：從線性 polarization／complex susceptibility 導出複數 permittivity 與 complex refractive index；在指定時間因子下由波振幅衰減平方導出 mu_a,f = 4 pi kappa/lambda_0，並以吸收功率密度說明它是纖維本體 bulk coefficient，而非紗線衰減或有限纖維吸收截面。
2. **單纖維邊界與 Fresnel transmission**：由 Maxwell tangential boundary conditions 得到 s-polarization 的 Fresnel amplitude coefficients；進一步由 time-averaged Poynting flux 法向分量推導 T_s，避免把 |t_s|^2 當成透射功率率。明列局部平面、非磁性、入射側無吸收等限制。
3. **纖維散射量與尺度轉換**：分開 finite-fiber cross-sections（m²）、長圓柱 per-unit-length cross-sections（m）與 yarn bulk transport coefficients（m⁻¹）。補上纖維 orientation dependence，避免將單纖維 mu_a,f 直接套用整根紗線。
4. **雙側 BSDF／BTDF 與 pixel aperture average**：由入射微分光譜功率導出雙側 radiance equation；明確限定 elastic／polarization-averaged convention，避免 BTDF 折射率／方向 Jacobian 混用。將孔隙／覆蓋的 pixel blend 改為互斥 footprint regions 的 weighted integral partition，補上兩區 weighted mean 及零開孔／全開孔邊界條件。
5. **被動性與互易性**：由 hemispherical outgoing power 導出反射＋透射功率不大於入射功率的條件；明確區分背側入射到正側出射與正側入射到背側出射的 transmission kernels，並區分 passivity 與 reciprocity。
6. **變形幾何至光學方向**：以 surface deformation gradient 的 right Cauchy–Green metric 推導 wale／course stretch 及當前夾角；說明 surface area ratio 只代表面積倍率，不直接等於孔隙率、紗線直徑或厚度改變。將「先更新 loop geometry、再作 view-ray visibility、最後 pixel integration」的依賴順序寫明。
7. **Radiative transfer 降階**：以纖維中心線長度密度乘上 per-unit-length cross-sections，推導 yarn effective absorption／scattering coefficients；加入 orientation distribution 與方向相關 RTE，並明示 independent-scattering、弱 near-field coupling 及相關性忽略的條件。密集接觸紗束不符合該假設時，要求使用 yarn-level solve 或量測校準。
8. **光譜到 CIE XYZ**：分開絕對 photopic luminance normalization 與共同 reference-white 相對 normalization；寫明 1 nm／nm spectral-density 積分的一致性，以及 XYZ、linear RGB、tone mapping、display encoding 的處理次序。
9. **實作及現況審計**：pipeline 分離 yarn transport homogenization 與 yarn shading aggregation；說明 integrating sphere 只提供 hemispherical quantity，角度 lobe 仍需 gonioreflectometer。silk.html 審計維持為 heuristic renderer 的事實描述，明確區分 fragment alpha、孔隙幾何及光譜 BTDF。

### 文獻與來源核對

- [1] Hideo Morooka, Kiyohito Wakashima, Yoichi Matsumoto, Harumi Morooka (1999), “Reflective Properties of Pantyhose Cloth as Analyzed by an Image Analysis System,” Textile Research Journal 69(1), 68–74, DOI 10.1177/004051759906900111。SAGE publisher metadata／abstract 確認題名、作者序列、卷期頁碼及褲襪反射研究對象；SAGE 官方 TRJ peer-review policy 明列 double-anonymized review 及兩份獨立審查要求（Letters to the Editor 例外）。論文 publisher page 的直接 open 在本次工具回傳 inaccessible，未讀取全文或圖表。
- [2] Jun Yamada, Yasuo Kurosaki (1993), “Radiation Transfer in Fibrous Media with Large Size Parameters,” Transactions of the Japan Society of Mechanical Engineers Series B 59(566), 3187–3194, DOI 10.1299/kikaib.59.3187。J-STAGE article page 核對作者、題名、卷期、頁碼與摘要；J-STAGE 期刊資訊明列 JOURNAL PEER REVIEWED。論文中的 size parameter > 50 及 absorption index > 0.1 只屬該近似與 comparison 的適用條件，文件已明示不是所有絲襪纖維的通用 solver 門檻。
- [3] Carlos Aliaga, Carlos Castillo, Diego Gutierrez, Miguel A. Otaduy, Jorge Lopez-Moreno, Adrian Jarabo (2017), “An Appearance Model for Textile Fibers,” Computer Graphics Forum 36(4), 35–45, DOI 10.1111/cgf.13222。Wiley publisher metadata 核對題名、作者、卷期頁碼與摘要。
- [4] Junqiu Zhu, Zahra Montazeri, Julien Aubry, Ling-Qi Yan, Andrea Weidlich (2023), “A Practical and Hierarchical Yarn-based Shading Model for Cloth,” Computer Graphics Forum 42(4), e14894, DOI 10.1111/cgf.14894。Wiley／Eurographics metadata 核對完整作者及文章資料；摘要描述由 fiber-level light simulation 聚合到 ply／yarn shading。
- [5] Apoorv Khattar, Jean-Marie Aubry, Ling-Qi Yan, Zahra Montazeri (2026), “A Texture-Free Multi-Scale Model for Surface-Based Rendering of Knitted Fabrics,” Computer Graphics Forum 45(2), e70356, DOI 10.1111/cgf.70356。Eurographics Digital Library record 核對題名、作者、年份及摘要。它支持 parametric stitch／multi-scale knitted-fabric rendering 的表示方式，不代表絲襪光譜參數已校準。
- [6] CIE (2019), “Colour-matching functions of CIE 1931 standard colorimetric observer,” DOI 10.25039/CIE.DS.xvudnb9b。CIE 官方資料集確認 2° observer、x_bar/y_bar/z_bar 及 1 nm wavelength steps；這是官方標準資料集，不冒稱為 peer-reviewed journal article。
- 期刊審查政策另由 SAGE TRJ 官方 peer-review policy、J-STAGE Series B journal information、Eurographics CGF Review and Decision 及 Wiley CGF Author Guidelines 核實。全文沒有新增長段直接引文；故沒有需要逐字翻譯的外文引文。
- 本輪確認 repository ref/morooka1999.pdf 路徑存在，但未解析 PDF 頁面／圖表；沒有從該 PDF 圖表推定數值，也沒有把 PDF 未讀內容當成證據。書目與研究摘要依 SAGE publisher record 核對。

### Markdown／LaTeX 靜態驗證與提交

- 最終 main 文件：299 行；heading counts 為 H1/H2/H3/H4 = 1/11/12/0；原有 11 個 H2 主章節標題及順序保持不變。
- 20 個 display-math blocks 均為單一實體行且前後有空行；129 個 repository inline-math delimiters 開啟／關閉數相等；TeX curly braces 全數平衡。
- 沒有 heading gap、display-math delimiter 錯誤、raw ]( math-link conflict 或 operatorname；16 個 HTTPS Markdown links 保留可解析 source form。
- 最終 GitHub Contents API read-back 與提交內容逐字一致；main HEAD 與最終 commit SHA 相同。

### 限制與未執行項目

- 沒有目標褲襪的複數折射率／吸收光譜、纖維直徑與截面、紗線 packing、方向分布、針織 loop geometry、伸長狀態或角度解析 BRDF／BTDF 實測；故未提供或宣稱任何目標絲襪材料參數已校準。
- 本輪為文件模型與來源查核；未修改 renderer／shader／solver，也未執行 Maxwell simulation、TeX engine、GitHub live rendered-page 視覺檢查、build、host regression、SPIR-V validation、APK audit、install 或 Android 實機測試。
- tests/compile.log 與 tests/debug.log 已依工作指引讀取，但屬先前 source revision 134eebb12b730ae1beeea6195fc7ea92ed62992e 的歷史 build/device 記錄；未修改，亦不是本輪測試 PASS 證據。


## 91. 2026-12-27 HOSIERY_PHY_OPTICS_MODEL 各向異性 Maxwell 模型重整與 LaTeX 規則補強

### 工作範圍與依據

- 依 native-armv8-dev/docs/WORK_PROMPT.txt 執行；修改前已讀取 WORK_PROMPT、docs/LAST_WORK_REPORT.md、docs/android/WORK_STATUS.md、docs/GITHUB_MARKDOWN_LATEX_RULES.txt、tests/compile.log 及 tests/debug.log。
- LaTeX 規則與工作紀錄留在 native-armv8-dev；光學模型只修改 main/docs/HOSIERY_PHY_OPTICS_MODEL.md。
- main 起始模型 revision 為 40bc27035fdc76c4378cc7e20344392f5b41900b；最終 commit 為 ec072aa790ad49bbbcd153b96223abee31f71ace，最終 blob 為 6e9368e8334b5eb6f92eb873c8fbaeb297b5c4a0。
- native-armv8-dev 的 docs/GITHUB_MARKDOWN_LATEX_RULES.txt 新增第九節，最終 rule commit 為 a77190276444182859635714e415e27cdd554bee，blob 為 852e0cbc6c8f84d20097aa7d54cab83a4efef40b。

### LaTeX／Markdown 規則

- 新增禁止在 LaTeX 公式內用 ⟪...⟫、⟨...⟩、〈...〉作為公式外框的 repository rule；有真正角括號數學意義時改用 \langle 與 \rangle。
- 新增針對 GFM／CommonMark 衝突片段的明確規則：公式內避免 raw ](、表格數學式 raw |、Markdown emphasis 標記 **／__ 及巢狀反引號；列出相應 LaTeX 替代表示。
- 明確區分 GitHub 官方支援的數學分隔語法與本 repository 的額外 source-safety convention；不宣稱 GitHub 官方文件明文禁止上述 Unicode 字元。官方說明：https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/writing-mathematical-expressions

### 光學模型重整

- main/docs/HOSIERY_PHY_OPTICS_MODEL.md 重寫為 437 lines、11 個 H2 主章節與 12 個 H3 小節；原有光譜、纖維／紗線／針織、pixel footprint、XYZ、RTE、校準、silk.html audit 內容重組並補上推導。
- 將原本 isotropic scalar complex refractive index 與 Fresnel 推導改為複數介電張量 \varepsilon_{ij} 的各向異性單色 Maxwell 解；逐項列出無源 Maxwell 分量式、平面波代入、消去磁場所得 wave equation、三條齊次場分量方程及展開的六項 scalar dispersion condition，未使用矩陣或 determinant notation。
- 補充兩個非退化 eigenmodes、主軸例子、複數波數的衰減分支、模式疊加與干涉；明確指出任意偏振總場一般不服從單一 Beer–Lambert exponential。
- 從 polarization current 推導 Hermitian dissipative part 與局部吸收功率密度；以 Poynting vector 及單一 eigenmode 衰減推導 mode-specific attenuation coefficient，禁止將其當成所有偏振共用的 scalar coefficient。
- 將 isotropic Fresnel amplitude 改為各向異性介質的相位匹配、切向 E／H continuity、四條 scalar mode-amplitude boundary equations，並用 Poynting flux 定義功率反射／透射。
- 將 BSDF／BTDF 擴展至 Stokes components 與 Mueller kernel elements 的求和表示；說明何種偏振平均條件才容許 scalar rendering reduction，並補充兩側功率通量的 passivity bound 與 reciprocity 假設。
- 由 deformation gradient 更新 wale／course 方向、正交化 optical frame 及介電張量座標；分開幾何主軸與聚合物本徵 optical principal axes，並明示 strain-optic coefficient 必須量測。
- 更新 pixel footprint、方向分布 homogenization、anisotropic RTE、光譜 XYZ、離線／執行期 pipeline、校準資料與 denier 限制；120D 仍只代表線質量密度，elastic=65 仍只是舊 UI 設定。
- silk.html 審計確認 knitDetail、fiberRetention、openCoverage、stripReflection 及 yarnShadows 的 heuristic／procedural 特性；沒有將現有方向性反光誤稱為 Maxwell 或偏振解析求解。

### 文獻核對

新增四篇同行評審光學／材料論文，並在模型 references [7]–[10] 記錄 DOI 與 bibliographic URL：

- B. K. P. Scaife、J. K. Vij (2005)，The Journal of Chemical Physics 122(17), 174901，DOI 10.1063/1.1874833；複數二階介電張量的吸收各向異性傳播理論。AIP JCP editorial policy：https://pubs.aip.org/aip/jcp/pages/policies
- J. M. Diñeiro、M. Berrogui、S. Alfonso、C. Alberdi、B. Hernández、C. Sáenz (2007)，JOSA A 24(6), 1767–1775，DOI 10.1364/JOSAA.24.001767；吸收單軸介質中的複數傳播方向與偏振。Optica JOSA A peer-reviewed journal information：https://opg.optica.org/content/journal/about/item/josaa/about
- Afaf M. Ali (2019)，Microscopy Research and Technique 82(11), 1922–1927，DOI 10.1002/jemt.23360；nylon 66 cold drawing、鏈段取向與 birefringence。Wiley journal author guidelines：https://analyticalsciencejournals.onlinelibrary.wiley.com/hub/journal/10970029/homepage/forauthors.html
- Chris Sturm、Marius Grundmann (2025)，physica status solidi (RRL) 19(11), 2400402，DOI 10.1002/pssr.202400402；兩 eigenmodes 的相位、消光、干涉與 Stokes polarization 演化。Wiley RRL peer-review policy：https://onlinelibrary.wiley.com/page/journal/18626270/homepage/author-guidelines

- 以上各篇 title、authors、journal metadata、DOI 及主要摘要論點已對照 publisher／PubMed／Optica／Eurographics bibliographic pages；相關期刊審查政策亦以 publisher／society 官方頁核對。原 references [1]–[5] 的 hosiery、纖維及 textile shading 文獻保留；[6] CIE 是官方標準資料集，不冒稱同行評審期刊論文。
- native-armv8-dev/ref/morooka1999.pdf 檔案存在，但本輪 PDF 讀取端點無法取得頁面內容；沒有讀取或推論其圖表數值，也沒有把它列作本輪已使用的全文證據。

### 影響檢查與驗證

- GitHub compare main 起始至最終 revision 顯示唯一變更檔案是 docs/HOSIERY_PHY_OPTICS_MODEL.md：282 additions、144 deletions。HOSIERY_PHY_MECH_MODEL.md、silk.html、shader、source、assets、build、tests 均未修改。
- 最終模型 source-level 靜態檢查：437 lines；H1/H2/H3/H4 = 1/11/12/0；169 組 inline-math delimiters 開啟／關閉數相等；39 個 display-math blocks 均各自位於單一實體行；inline／display math 的花括號平衡；無 ⟪／⟫、⟨／⟩、〈／〉、raw ](、inline raw |、operatorname、matrix environment 或未閉合 math block。
- GitHub rendered-page 讀取端點不可用，因此未宣稱 production MathJax rendered preview PASS。這些數值是 source-level parser-oriented static checks，不是 TeX engine compilation。
- tests/compile.log 與 tests/debug.log 已讀取但未改動。前者是先前 Android APK package/signature 檢查紀錄；後者記錄 2026-12-26 的 Android 12、AArch64、Vulkan 1.1 session，最後有 cleanup events 但沒有 SESSION_END。兩者都不是本輪測試證據。

### 限制與未執行項目

- 缺少目標褲襪的 polymer／dye composition、complex permittivity tensor、fiber cross-section、filament count／DPF、yarn packing／orientation distribution、loop geometry、伸長狀態及偏振／角度解析 BRDF／BTDF 實測；故模型仍為研究框架與校準計畫，沒有捏造任何材料係數。
- 未執行 Maxwell numerical solve、TeX engine、GitHub live rendered-page visual inspection、renderer／shader build、host regression、SPIR-V validation、APK audit、install 或 Android 實機測試。


## 92. 2026-12-27 光學文件數學公式禁止原始星號

### 工作範圍與分支

- 依 native-armv8-dev/docs/WORK_PROMPT.txt 執行；已完整讀取 WORK_PROMPT、LAST_WORK_REPORT、WORK_STATUS、GITHUB_MARKDOWN_LATEX_RULES、tests/compile.log、tests/debug.log，並完整掃描 main 光學模型的 inline／display math。
- native-armv8-dev 規則檔最終 commit：e9165cbb19ec758dbd9f3906feabad41ffb80c63；blob：3556dc3606716eb303ff9e493e1b353edbaeab56。
- main 光學模型最終 commit：5809a6c5574803cafaf8ef90c45b6a96d89f49a3；blob：193a52fab0d51ce4b6180f7d61e57914712de9f0。

### 規則整併

- 在 LaTeX／Markdown source-safety section 新增規則：所有數學公式禁止原始半形星號 *。
- 複數共軛使用 ^{\ast}；乘法使用 \cdot 或 \times。規則提供 E^{\ast}、a\cdot b 範例；公式外 Markdown emphasis／普通文字不受此公式限制。
- 將既有第二個「九、LaTeX source 與 Markdown parser 的符號安全」改為「十、…」，避免與前一個「九、Markdown 解析衝突」重號；新增 checklist item 12。
- GitHub 官方數學文件仍只作分隔符／MathJax 支援依據；原始星號禁令明確是 repository style rule，不冒稱 GitHub 官方禁用規則。

### main 模型檢查與修正

- 修改前以 inline／display math delimiter 狀態掃描整份 437-line 文件，共定位 7 個公式內原始星號；逐一核實全數緊接於上標符號 ^，分別用於 E_i^*、\varepsilon_{ji}^*、\mathbf H^*、E_1E_2^* 等複數共軛，沒有找到以星號表示乘法的公式。
- 將 7 處全部改為 ^{\ast}；沒有改變物理公式、變數或公式間的推導關係，也沒有將原本的隱式乘法改成顯式乘法。
- GitHub compare（base ec072aa790ad49bbbcd153b96223abee31f71ace 至 head 5809a6c5574803cafaf8ef90c45b6a96d89f49a3）確認 main 只有 docs/HOSIERY_PHY_OPTICS_MODEL.md 一個檔案變更：6 additions、6 deletions。其餘文件、source、shader、assets、build、tests 未修改。

### 靜態檢查

- 最終文件：437 lines；H1/H2/H3/H4 = 1/11/12/0。
- 原始星號：所有 inline／display math 共 0 處；複數共軛 ^{\ast} 共 7 處。
- Inline math delimiter：169 個開啟、169 個關閉。
- Display math：39 個，全部完整位於單一實體行。
- Inline／display math 花括號平衡；無未關閉 math block。
- 既有檢查仍通過：無 Unicode 裝飾括弧、raw ](、inline raw |、巢狀反引號、\operatorname 或 matrix／array 環境。
- 規則檔 read-back 確認 ^{\ast}、\cdot、\times 的寫法與 checklist 均存在，並以 inline code 顯示星號範例，避免規則敘述自身產生 Markdown ambiguity。
- 以上均為 GitHub source-level 靜態檢查；未執行 TeX engine 或 GitHub production MathJax rendered-page visual check。

### 歷史 logs 與未執行項目

- tests/compile.log 完整讀取：它記錄 Windows host、NDK 30.0.16248370、Android SDK Platform 31、Vulkan 1.1／SPIR-V 1.3 pipeline 與舊 revision 134eebb12b730ae1beeea6195fc7ea92ed62992e 的 APK alignment/signature/payload/ELF checks。這是歷史 build evidence，不是本輪測試。
- tests/debug.log 完整讀取：時間為 2026-12-26 UTC，裝置為 Xiaomi Android 12／SDK 31、AArch64，GPU 為 Mali-G57 MC2、Vulkan 1.1.177。紀錄包含舊版 surface／swapchain initialization、texture upload、scene renderer initialization 及 stocking/skirt/camera interactions；尾端只有 cleanup stages，沒有 SESSION_END。不可單獨由此判定 crash 或正常結束，也不是本輪測試證據。
- 兩份 log 均未修改；沒有執行 TeX engine、GitHub rendered-page 測試、build、host regression、SPIR-V validation、APK audit 或 Android 實機測試。

## 93. 2026-12-27 LaTeX ASCII 標點型 control symbol 規則與光學模型修正

### 工作範圍與分支

- 依 native-armv8-dev/docs/WORK_PROMPT.txt 執行；修改前已完整讀取 WORK_PROMPT、LAST_WORK_REPORT、WORK_STATUS、GITHUB_MARKDOWN_LATEX_RULES、tests/compile.log 與 tests/debug.log。
- 規則檔位於 native-armv8-dev；光學模型位於 main。未修改 source、shader、assets、build、tests 或 runtime。
- native-armv8-dev 規則檔 commit：0fdea34064cfacd6b7a27248f9a4a79b66c2e1dd；blob：76164804101b616b43872ddf91cd470b34771fa7。
- main 光學模型 commit：674442e36a08484c183f08396adcf51769acfdfe；blob：af27d6e9dedf3d1ebbb74eccccc48171d7d9cfb8。

### LaTeX／Markdown 規則

- 在第十節新增禁令：數學公式內不得使用反斜線直接接 ASCII 標點的 LaTeX control symbol，以免 Markdown backslash escape 在 MathJax 前移除反斜線。
- 列出細空格 \,、中／粗空格 \:／\;、集合括號 \{／\}、雙豎線範數 \| 的命名命令替代：\thinspace、\medspace／\thickspace、\lbrace／\rbrace、\lVert／\rVert。
- 說明命令後接字母時須以空格或空群組終止 command name；新增 checklist item 13。原 item 5 順延為 item 6，其他章節不變。
- 這是 repository source-safety rule，不宣稱為 GitHub 官方 LaTeX 禁用清單。

### main 光學模型檢查與修正

- 修改前掃描整份 437-line 文件的 inline／display math，找到 32 個反斜線緊接 ASCII 標點的序列：30 個 \,，以及各 1 個 \{、\}；全部位於數學區域。沒有發現 \;、\: 或 \|。
- 將 30 個細空格改成 \thinspace，並在後續字母前保留分隔空格；集合括號改成 \lbrace 與 \rbrace，亦保留命令字與後續字母的分隔。沒有改動數學變數、算子、物理假設或推導關係。
- main compare（base 5809a6c5574803cafaf8ef90c45b6a96d89f49a3；head 674442e36a08484c183f08396adcf51769acfdfe）只有 docs/HOSIERY_PHY_OPTICS_MODEL.md 一個檔案變更：18 additions、18 deletions。
- 遞迴檢查 HOSIERY_PHY_MECH_MODEL.md 的 reciprocal link 與光學／力學範圍聲明；連結仍指向本模型，僅更改 LaTeX source spelling，不需同步更動相依文件。未發現需要修改 source、shader、build 或 tests 的影響。

### 靜態驗證

- 最終模型 read-back：437 lines；H1/H2/H3/H4 = 1/11/12/0。
- Inline math 169 組、display math 39 組；所有公式的 TeX brace groups 平衡，未出現未閉合 math delimiter。
- 數學區域反斜線緊接 ASCII 標點序列：0；\,、\{、\}：0；\thinspace：30；\lbrace／\rbrace：各 1。
- 既有檢查保持：數學區域 raw asterisk 0、^{\ast} 7、raw ]( 0；公式括號平衡。
- 規則檔 read-back 確認新增規則、替代命令及 checklist item 13；第十節標題無重複。
- 以上均為 GitHub source-level 靜態檢查。未執行 TeX engine compilation 或 GitHub production MathJax rendered-page visual check。

### 歷史 logs 與未執行項目

- tests/compile.log Git blob SHA：5d4fff7b5ac2ded5fa62b71dc6ed691e08f9ce9a；完整讀取，未修改。內容是 Windows host、NDK 30.0.16248370、Android SDK Platform 31、Vulkan 1.1／SPIR-V 1.3 與舊 revision 134eebb12b730ae1beeea6195fc7ea92ed62992e 的 APK alignment／signature／payload／ELF 驗證紀錄，不是本輪 build。
- tests/debug.log blob SHA：6d965c3c69b802045a7b2c2b39706035886f2974；完整讀取，未修改。內容記錄 2026-12-26 UTC 的 Xiaomi Android 12／SDK 31、AArch64、Mali-G57 MC2、Vulkan 1.1.177 session；末尾有 cleanup stages，沒有 SESSION_END，不能單獨判定 crash 或正常結束，也不是本輪實機測試。
- 未執行 TeX engine、GitHub rendered-page 視覺檢查、Maxwell simulation、renderer／shader build、host regression、SPIR-V validation、APK audit／install 或 Android 實機測試；不得將靜態掃描視為上述測試 PASS。

## 94. 2026-12-27 全 branches 非核心 docs LaTeX／Markdown 規則稽核

- 依 docs/WORK_PROMPT.txt 及 docs/GITHUB_MARKDOWN_LATEX_RULES.txt 執行。已盤點 repository 全部 8 個 branches；各 branch recursive Git tree 均完整（truncated=false）。排除核心工作文件、規則索引、SILK_REF、平台最佳化指南及二進位圖片後，逐 branch 掃描 40 份 Markdown／文字文件。
- 本 branch 唯一需修正文件：docs/android/HOSIERY_DENIER_AND_RENDERING.md。將 7 個數學區塊中的一般 inline math 改成 repository 反引號分隔形式，並將 1 個反斜線細空格改為 thinspace；commit：30b9b27591375aadb29d16d1db779851b07fadf2；blob：4d03fcb9d41cae9b2d5d7bc40d9164e48f123e69。
- 最終 read-back：本文件共 15 個數學區塊，無 ASCII 標點型 control symbol、原始星號、plain inline delimiter、multiline display、brace imbalance 或既有 Markdown math 衝突。
- 其他 branch 修改摘要及完整驗證結果記錄於本輪 docs/LAST_WORK_REPORT.md。未修改 source、shader、assets、build、tests 或 runtime。人工 tests/compile.log／tests/debug.log 均未更動；沒有執行 TeX engine、GitHub production renderer、build、regression 或實機測試。
