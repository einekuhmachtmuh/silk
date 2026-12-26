# Android 12 / AArch64 逐函式與資源實作規格

文件職責：定義 native-armv8-dev 的 Android application entry、platform lifecycle/input、core integration、jobs、assets、Vulkan objects、resource ownership、synchronization、error handling 與 test contracts。此文件是實作前規格；簽名是預定 interface，不表示函式已存在。

- 目標 branch：native-armv8-dev
- 起始 source：native-d3d11-stable-0.0 @ cb28dc3794276cbf51f3bd3097770eae7a1afab1
- 高層系統計畫：IMPLEMENT_PLAN.md
- 當前狀態：WORK_STATUS.md
- legacy scene／HTML semantics：../SILK_REF.md 與 ../../silk.html
- Vulkan／GLSL optimization index：VULKAN_GL_OPT_GUIDE
- 專案規則：../WORK_PROMPT.txt、../NAMING_CONVENTIONS.md

## 0. 共通契約

### 0.1 目標與 source authority

1. 使用者指定的 Android 12/AArch64、視覺/互動效果、native C 優先、Vulkan 與侵略式優化目標，優先於 Windows platform implementation details。
2. HOSIERY_PHYSICS_ROADMAP.md 與 HOSIERY_DENIER_AND_RENDERING.md 是材料／物理／光學目標的權威來源；沒有量測的參數仍標示 empirical/uncalibrated。
3. silk.html 與 SILK_REF.md 用於場景、幾何、topology、互動、時間順序、legacy solver/shader 及 reference image 語意；不定義新 constitutive model 的物理真值。
4. 起始 Windows native source 是實際可移植演算法與現有 owner 的證據；其 Win32/D3D11/WIC/COM code 不因搬到 Android branch 就變成 portable core。
5. Android NDK / GameActivity / Vulkan / Khronos docs 定義 API contract；實際功能、效能、色彩與 driver 行為仍以目標裝置實測為準。

### 0.2 ABI、型別與數值

- C application target：C11、arm64-v8a、AArch64，minSdk=31。
- arm64-v8a baseline 以 Android NDK ABI 文件列出的 Armv8.0 指令集為界；NEON/Advanced SIMD 可用，其他 optional ISA 必須 compiler/runtime feature gate。
- Core numeric types 必須固定 width；GPU ABI types 使用明確 alignment/offset/stride；每個 C/GPU shared struct 需 _Static_assert 與 reflection-based ABI test。
- Core world/model coordinate 與 Android physical pixels、dp、window inset、Vulkan framebuffer extent 是不同單位；轉換只能在 platform/input/render boundary 做一次。
- Solver unit 目前承襲 existing model-space legacy values，除非 HOSIERY_PHYSICS_ROADMAP 定義 SI conversion；不能在 Android port 偷做縮放。
- 所有外部 clock、input coordinate、asset dimensions、file length、Vulkan limits/format、mapped range、allocation size 均做 overflow/range/finite validation。
- 不可假設 AArch64 的 long double、pointer width、structure packing 或 Windows MSVC ABI 與 desktop build 相同；GPU ABI 由顯式欄位與 offset 定義。
- 所有新 C functions 用 silk_<module>_<verb>_<object>；types 用 SilkPascalCase；local/member 用 lower_snake_case；macros/enum constants 用 SILK_UPPER_SNAKE_CASE。Android/Vulkan external identifiers 維持官方 spelling。

### 0.3 時間與 solver contract

| 項目 | 初始 contract |
|---|---|
| Display clock | monotonic nanoseconds / vsync callback timestamp |
| Fixed solver step | 1/90 s，除非 target-model decision 明確更新 |
| Display dt clamp | 初始延續 existing 0.055 s；Android long pause/resume 必須先 reset clock |
| Pose/reflex | 依原 frame semantics 位於 fixed-step accumulator 前 |
| Fixed-step order | clear transient skirt contact → body swing/tension → stocking solve/collision correction → contact deposit → skirt step |
| Post-substep | skirt/hosiery derived-data dirty update、body transform、camera/render input |
| Background | 不 render、不補算無限背景時間、不保留 active touch owner |

### 0.4 Ownership rule

- 每份 authoritative simulation state 只有一個 owner；初始為 CPU app/core thread。
- Core C modules 不建立 VkObjects 或持有 Android framework handles。
- Vulkan objects 由 renderer owner 管理；其 destroy 必須在所有 in-flight submission 完成/被安全回收後執行。
- NativeActivity 的 ANativeWindow owner 由 platform/lifecycle adapter 持有；Vulkan surface/swapchain lifetime 受其約束。
- Worker thread 只處理 CPU memory 的 disjoint ranges，不呼叫 Vulkan queue、command buffer recording、Android UI/activity APIs 或 present。
- AAsset、AImageDecoder、CPU pixel buffers、VkBuffer/VkImage 與 GPU allocations 有明確且分離的 lifetime；decode 完成不代表 GPU upload 完成，asset close 不可早於尚未完成的同步讀取。

## 1. Proposed source layout 與既有模組映射

### 1.1 Android-only additions（規畫目標）

目前已建立的 Android native scaffold：

- `android/AndroidManifest.xml`：NativeActivity manifest，debuggable 由 build script 產生 variant。
- `android/res/values/strings.xml`：最小 package resource。
- `android/package.properties`：applicationId、ABI、min/target SDK 與 package version；由 environment checker 比對 Manifest／Application.mk。
- `android/assets/{shaders,textures,data}/`：APK runtime asset root；scripts 將一般檔案保留相對路徑封裝至 APK `assets/`，略過 `.gitkeep`。
- `android/ASSETS.md`：定義 source/runtime asset 分層與 AAssetManager path contract。
- `android/jni/Android.mk`、`android/jni/Application.mk`：ndk-build shared-library target 與 arm64-v8a/API 31 設定。
- src/platform/android/android_entry.c：android_main／android_native_app_glue entry；註冊 onInputEvent，並在 focus/pause/window/resize/config lifecycle 中 cancel 手勢；INIT_WINDOW 會初始化目前的 Vulkan scene renderer，包含 depth-tested scene draw 與透明 HOSIERY pipelines；完整 asset/material renderer 與所有 lifecycle failure paths 仍待完成。
- src/platform/android/android_input.c/.h：NativeActivity AInputEvent finger-event adapter；以 ANativeWindow pixel dimensions 呼叫 portable gesture core。
- src/touch_gesture.c/.h：平台中立 pointer-ID gesture state machine；單指 yaw/pitch，雙指 Centroid pan、angle roll、distance-ratio zoom，處理第三指／pointer loss／cancel。
- src/camera.c/.h：新增 camera roll、roll-at-centroid 與 ratio-based anchor zoom API；保留原 yaw/pitch、pan、wheel zoom API。
- src/platform/android/android_jobs.c：Bionic pthread worker pool 已加入 Android.mk；`android_entry.c` 在 core scene build 前以明確的 `worker_count=1` 初始化，`scene.c` 透過 synchronous `silk_jobs_parallel_for` 使用 disjoint CPU ranges。`sysconf(_SC_NPROCESSORS_ONLN)` 僅在非 Windows POSIX 編譯分支使用；MSYS2 CLANG64 host fixture 排除 `unistd.h`／`sysconf`，自動 sizing 保留零 worker 的 caller-thread fallback，明確 worker count 與 pthread concurrency tests 不變。
- `scripts/build.sh`、`scripts/check_android_env.sh`：host checks、直接 NDK build 與 SDK command-line APK package flow。
- `build/`、`dist/`：generated build/package artifacts，禁止 commit。

後續仍待新增／擴充：


- 後續仍需新增／擴充 `android_assets.c`、`android_clock.c` 與更完整的 neutral diagnostics backend；目前已有 bounded AImageDecoder、static Vulkan texture uploader，以及 Debug-only AAsset→decode→upload smoke。這仍不是正式 runtime manifest／sampler／material descriptor/binding/sampling/draw pipeline。input adapter、CPU picker、stocking/skirt drag owner 與 camera takeover 已進入 source 並有實機 event log。
- `src/renderer/vulkan/`：`android_vulkan_smoke.c/.h` 保留歷史命名，但目前已負責 Vulkan 1.1 surface/swapchain、depth-tested scene render pass、GPU geometry/frame resources 與 opaque／transparent HOSIERY draw path；完整 texture/shadow/material renderer 仍待完成。
- `shaders/vulkan/`：已包含 scene.vert/scene.frag；由 NDK glslc 編譯成 SPIR-V 1.3，build stage 執行 spirv-val 與 schema-5 reflection。
- `android/assets/textures/` 與 `android/assets/data/` 保留經選定及版本化的 runtime payload；目前尚無完整 HOSIERY/skin/skirt texture decode/upload pipeline。
- `tests/android/`：含 core/jobs/touch host fixtures，分別由 scripts/test_android_core.sh、scripts/test_android_jobs.sh、scripts/test_android_touch.sh 執行；它們不是 Android NDK/Bionic tests。當前保存的 Debug build/device logs 已涵蓋 Vulkan scene renderer init 與部分互動，但 POSIX runners、Release build、完整 lifecycle／asset／visual regression 仍待執行。

本 branch 不預建 Gradle Wrapper、AGP project、CMakeLists 或 Ninja dependency。目前 NativeActivity/no-Dex skeleton 不需要 Java/Dex tooling。若未來因明確 UI/text-input 需求改用 GameActivity 或自訂 Java/Kotlin Activity，必須先實作 AAR／Java／DEX 與 dependency packaging；是否採 Gradle/AGP 另按實際依賴決定，native compiler/build graph 仍可由 ndk-build 控制。

### 1.2 Existing module classification

| 現有 source | 預定處理 |
|---|---|
| math.c、profile.c | 優先原樣重用；補 AArch64 numerical regression |
| geometry.c、scene.c | 優先重用；替換 jobs backend linkage，不更動幾何數學 |
| body_pose.c | 優先重用；時間來源由 app/core clock 注入 |
| stocking.c、skirt.c | 演算法先保留；把 debug/job API 從 Windows header 解耦 |
| camera.c、renderer_pick.c | 優先重用；viewport/gesture units 轉換在 Android adapter 前完成 |
| wool.c | CPU procedural generation 可優先重用；texture upload 移交 Vulkan resources |
| jobs.c | Windows CRITICAL_SECTION/HANDLE implementation 不編進 Android；新增 pthread backend，保留 range/barrier semantics |
| debug.c | Windows SRWLOCK/QPC/OutputDebugString 不編進 Android；新增 logcat + monotonic backend，neutralize shared header |
| main.c、win32_app.c | 不編進 Android target；新增 Android entry/lifecycle/input path |
| app.h | 拆除 HWND/HINSTANCE/D3D renderer coupling；建立 core state contract |
| renderer.h/.c | D3D11 object graph 不編進 Android；Vulkan backend 獨立建立 |
| resources.c | WIC/COM/D3D11 texture factory 不編進 Android；asset decode 與 VkImage upload 分開 |
| shaders/*.hlsl | 保留為 D3D11 baseline；Android 使用 Vulkan GLSL/SPIR-V source，不直接載入 DXBC |
| tests/math_test.c | 先檢查 Windows-only test setup，抽離 portable core tests |
| tests/jobs_test.c | 加入 pthread backend test 與 concurrency sanitizer/target stress |
| tests/win32_input_test.c | 保留 Windows-only；Android 用 motion-event state-machine fixture 取代相同層級測試 |

禁止將 renderer.h 中的 D3D COM pointer 轉成 void pointer，然後在同一個巨大 header 裡混合 Vulkan handles。兩套 backend 必須有明確而最小的 app-facing renderer interface。

## 2. Android build／package entry

### 2.1 ndk-build native target

- NDK native build 由 `scripts/build.sh` 直接呼叫 `ndk-build`（Linux）或 `ndk-build.cmd`（MSYS2 CLANG64）；不經 Gradle `externalNativeBuild`。
- `android/jni/Application.mk` 固定 `APP_ABI := arm64-v8a`、`APP_PLATFORM := android-31`、`APP_STL := none`；以 `APP_CONLYFLAGS += -O3` 對所有 C translation units 設定 project-wide optimization level。NDK r30 的 `setup-app.mk` 將 `APP_CONLYFLAGS` 映射為 `NDK_APP_CONLYFLAGS`，`definitions.mk` 再把它放在 target defaults 之後、module-specific flags 之前；本專案沒有後置的 module optimization override。不設定 `APP_OPTIM`，Debug／Release 選擇仍由 `NDK_DEBUG` 與 manifest 決定。目前 project 是 C11，不連結 libc++ runtime。
- `android/jni/Android.mk` 只建 `silk_android` shared library，使用 explicit source list；目前納入 Android entry/input、math/camera/touch、`core_app.c`、profile/geometry/scene/skirt/renderer_pick、Android pthread jobs 與 Vulkan surface smoke，排除 Windows main、Win32 app、D3D11 renderer/resources 與 Windows test executables。新增 source graph 尚待本輪 NDK compile/link 驗證。
- `android_native_app_glue` 由 NDK `import-module` 引入並靜態編入主 shared library；不得把 NDK helper 當成 app 自己重寫的 framework runtime。
- Pinned NDK r30 的 `sources/android/native_app_glue/Android.mk` 透過 `LOCAL_EXPORT_LDFLAGS := -u ANativeActivity_onCreate` 保留 NativeActivity glue entry；application code 不再呼叫已 deprecated 的 `app_dummy()`。NDK header 本身仍宣告舊式 `void app_dummy();`，故 `android_entry.c` 只在 include 此 header 的小範圍以 Clang diagnostic pragma 忽略 `-Wstrict-prototypes`；其餘 project source 的 strict-prototype warnings 保持啟用。Environment checker 必須同時驗證 NDK linker flag、static-library import、header-local diagnostic scope 與不存在 app-side deprecated call。
- Debug 傳入 `NDK_DEBUG=1 SILK_DEBUG=1 SILK_BUILD_TESTS=0`；Release 傳入 `NDK_DEBUG=0 SILK_DEBUG=0 SILK_BUILD_TESTS=0`。Debug/Release 使用獨立 `NDK_OUT` 與 `NDK_LIBS_OUT`，避免因 flags 變更而誤用舊 object files。
- `SILK_BUILD_TESTS=1` 暫時明確 fail；`scripts/test_android_core.sh`、`scripts/test_android_jobs.sh` 與 `scripts/test_android_touch.sh` 是 POSIX host runners，不是 Android/Bionic target tests；仍未建立 Android/Bionic test target 與完整 regression matrix，因此不得開放。
- NDK revision 由 `SILK_NDK_REVISION` 對照 `source.properties` pin；Build-Tools 由 `SILK_BUILD_TOOLS_VERSION` pin。Android platform/min/target SDK skeleton baseline 是 31。
- 不設定 `-mcpu=native`，不改寫 NDK default AArch64 baseline；不把 optional ISA 當成所有 arm64-v8a devices 的必要指令。
- 需要的 public system libraries 依實際 symbol usage 加入 `LOCAL_LDLIBS`；NativeActivity／debug logging 使用 `libandroid.so` 與 `liblog.so`，現有 Vulkan surface/swapchain smoke 亦需要 `libvulkan.so`。不要在實際 source 使用前引入其他無用 library。

Android.mk source list 由 source dependency/owner audit 逐步擴充；不複製 core source，也不把整個 `src/` 遞迴加入 Android target。

### 2.2 NativeActivity bootstrap / entry function

目前 bootstrap Manifest 宣告 `android.app.NativeActivity`，meta-data `android.app.lib_name=silk_android`。NDK `android_native_app_glue` 提供 `ANativeActivity_onCreate` glue，將 native event loop 交給 `android_main(struct android_app *)`。`android_main` 設置 `onAppCmd` handler，消費 `ALooper_pollOnce` events；啟動時由 platform owner 建立一個 POSIX worker，再初始化 `SilkCoreApp` CPU scene。Input adapter 將 gesture camera 更新至 core-owned camera；callback 不直接呼叫 Vulkan。

`src/platform/android/android_entry.c` 目前處理 INIT_WINDOW、TERM_WINDOW、WINDOW_RESIZED、CONFIG_CHANGED、GAINED/LOST_FOCUS、PAUSE、RESUME、STOP、DESTROY。INIT_WINDOW 會呼叫歷史命名的 `silk_android_vulkan_smoke_create()`；TERM_WINDOW／DESTROY／event-loop exit 會 destroy；resize/config 會完整 teardown/recreate。目前該 owner 已建立 surface/swapchain、depth-tested render pass、scene pipeline、frame-slot resources 並執行 scene draw；CPU SilkCoreApp、picker、stocking/skirt drag owner 與 gesture takeover 已進入 runtime path。這不代表所有 surface/device-loss error path、texture/material/shadow pipeline、long-run frame orchestration 或視覺校準已完成。

NativeActivity 不需要專案自有 Java/Kotlin Activity source；Manifest 設 `android:hasCode="false"`，所以這個 skeleton 不需要 javac/d8/DEX。此 Activity 選擇依目前 scope 暫行採用；不啟動 GameActivity migration。官方文件比較、優缺點與未來重新評估條件見 `docs/android/ACTIVITY_DECISION.md`。

### 2.3 Link dependencies

**只依賴 app 可連結的 NDK public API／library；不得直接依賴 platform-private shared library。** ndk-build 使用 NDK sysroot 對應 API 31 的 stub library 和 headers。這些 stub 是 link-time symbol/interface contract，不是要複製進 APK 的 runtime implementation；連結後以 ELF DT_NEEDED 記錄依賴，由裝置上的 Android dynamic linker 從 app 可見 namespace 載入對應 system library。這才是 app 對 public system .so 的正常直接呼叫方式：透過 NDK header／stub 建立標準 ELF dynamic link，而不是硬編 library address、ELF offset 或 system path。不寫入 /system/lib64、/vendor/lib64 等絕對路徑，也不手動複製系統 .so 到 APK。

| Project API／symbols | API provider | Link／package rule |
|---|---|---|
| C11、malloc/free、POSIX file descriptor／mmap、clock_gettime、pthread_create／mutex／condition／join | Bionic libc.so | NDK toolchain 自動連結 C runtime；Android 沒有獨立 libpthread.so 或 librt.so，pthread 功能由 libc 提供，不可把 -lpthread 當作必需 library。 |
| sqrt／sin／cos 等 math symbols | libm.so | NDK toolchain 通常自動連結；只有 link command 確有需要時才顯式列入。 |
| dlopen／dlsym／dlclose | libdl.so | 只有程式碼實際使用 dynamic loader API 時連結。不得以它載入 private framework／HAL／vendor driver library。 |
| __android_log_* | liblog.so | Android debug/error logging；不直接操作 log device node。 |
| ALooper、AInputEvent、AAssetManager、ANativeActivity、基本 ANativeWindow、AChoreographer、native configuration 等 | libandroid.so | 由 NDK native application API 提供；GameActivity 若未來採用，則另按 AAR/Prefab integration 引入。 |
| NDK 較新的 Native Window symbols（若選用） | libnativewindow.so | 只對實際使用的 function link。不得因為使用基本 ANativeWindow 就不加區分地引入整個 library。 |
| AImageDecoder_*／AImageDecoderHeaderInfo_* | libjnigraphics.so | API 30 起；本專案 API 31 baseline 可用。該 API 直接輸出到 caller-owned CPU buffer；解碼器本身不 thread-safe，每個 decoder 不跨 worker 共享。 |
| Vulkan core／Android WSI symbols | libvulkan.so loader | API 24 起提供；本專案 API 31 baseline 對 library existence 的最低條件成立，但 GPU／feature support 仍須 runtime query。Vulkan API calls 以 loader proc-address table 管理。 |
| 取得經授權的 stable AIDL NDK interface（目前未要求） | 條件式 libbinder_ndk.so | 只有 app 可用的特定 interface 確實需要時才連結；此 library 的穩定性不會擴張 service permission 或公開 service surface。 |
| EGL／GLES、camera、media、sync 等未納入目前方案的功能 | 各自對應 public NDK library | 不因 Android API「可能用得到」而預先連結；未進 scope 不新增 dependency。 |

GameActivity AAR 包含 Java component 與連接 Java/native 的 bridge code；官方常見的 Gradle/AGP Prefab integration 會把 native component link 進 app target，但這不是目前 ndk-build/NativeActivity package path 的依賴，也不代表系統提供一個可任意直連的 libgameactivity.so。未來若改用 GameActivity，必須先決定以明確的 AAR/Prefab extraction-and-link steps 擴充 ndk-build scripts，或額外引入 Gradle/AGP；不得在未實作前假定兩種方式可直接互換。Project core 保持 C11；若 bridge 或其他依賴引入 C++ object，必須檢查最終 runtime 是否需要 libc++_shared.so。若需要，該 runtime 必須作為 APK packaged dependency 納入 ABI／版本／license／size audit；不得仍宣稱 APK 只有一個 .so。選擇 static C++ runtime 也必須檢查重複 runtime、binary size、exceptions/RTTI 與 ABI 邊界，不得僅為少一個檔案而決定。

**Vulkan 的「直接呼叫」特例：**Android Vulkan loader 位於 public libvulkan.so。可在 instance/device 建立後使用 vkGetInstanceProcAddr／vkGetDeviceProcAddr 取得所需 function pointers，建立明確且版本／extension-aware 的 dispatch table；依 Android Vulkan loader 文件，經 proc-address 得到的指標可避免部分 exported trampoline／dispatch 成本。這只是在 Vulkan loader 所管理的正式路徑內減少呼叫層，不是繞過 loader、HAL 或 driver，也不是直接 link vendor driver。Extension function 必須先確認 extension 已枚舉並 enable，取得非 NULL function pointer 後才能呼叫。禁止手動 dlopen vendor Vulkan driver。

Release package 不能包含：debug symbols、shader compiler、GLSL source（除非明確開發 build）、Vulkan validation layers、test fixtures、Windows .cso、EXE、MinGW DLL 或不使用 texture。Debug package 可帶診斷資訊，但不應把 validation-layer dependency 帶進 production.

### 2.4 ELF dependency closure 與 linker namespace

每個正式 native target 都要建立可重現的 library/symbol ledger，不能只看 Android.mk 的 LOCAL_LDLIBS 或 linker 成功：

1. llvm-readelf -h -d -Ws --dyn-syms libsilk_android.so：驗證 ELF64、AArch64、SONAME、DT_NEEDED、RPATH/RUNPATH、undefined dynamic symbols 與 exported symbols。
2. llvm-nm -D --undefined-only：列出未定義 external symbols；逐一歸屬於 app 自有 object、明確隨 APK 打包的 third-party runtime，或 API 31 可用的 NDK public system library。
3. 解析所有 packaged .so 的 transitive DT_NEEDED，不能只檢查主 libsilk_android.so；若未來加入 GameActivity 或其他 C++ native dependency，必須將其 runtime 一併納入 audit。
4. apkanalyzer／unzip -l 檢查實際 APK 的 lib/arm64-v8a/、DEX、assets、重複／未使用 .so 與 package size；AAB 的 split APK 也要檢查最終交付 ABI。
5. 將所有 DT_NEEDED 分類成 NDK public system library 或 APK-packaged dependency；任何 libart.so、libandroid_runtime.so、libbinder.so、libgui.so、libutils.so、libcutils.so、libhardware.so、private HAL／vendor GPU driver dependency 都是 FAIL，除非 Android 官方 NDK 對 app 明確公開且該 API 被本專案採用（不得只憑裝置上存在該檔案通過）。
6. 實際 app process 的 linker namespace 可能允許 system implementation library 作為 dependency，也可能拒絕 private library；dlopen 不會解除 namespace 限制。不得以 LD_LIBRARY_PATH、絕對路徑、copy system .so 或符號猜測規避限制。
7. 保留工具版本、完整命令、stdout/stderr、APK hash、主 ELF hash、NDK revision、compileSdk/minSdk、每個 dependency 的 provider／API level／用途。遇到 unresolved symbol、namespace denial 或 UnsatisfiedLinkError，先修正 API/provider，不得以忽略錯誤繼續打包。

Android public library 的穩定性以 NDK API contract 為準；system image 中的實際 path、檔案存在與符號表只能用於診斷，不會自動把 private library 變成公開 ABI。

### 2.5 Native API 到 kernel 的權限邊界

- 一般 runtime 路徑採 NDK API → Bionic libc／public library → kernel syscall。例如 pthread synchronization 最終可能使用 futex，clock 透過 kernel timekeeping，file descriptor operation 透過 VFS；這些內部實作不構成本專案可直接依賴的 stable syscall ABI。
- Android app process 受 package UID／filesystem permission、SELinux app domain 與 seccomp-bpf syscall filter 約束。直接執行 AArch64 svc 或呼叫 generic syscall() 不會取得更高權限、不會繞過 filter／SELinux，也不會讓 app 得以任意開啟 /dev、Binder、GPU 或 vendor device node。
- 不直接操作 undocumented ioctl、Binder driver protocol、Gralloc／SurfaceFlinger private structs 或 GPU device node。需要系統功能時，使用該功能的 public SDK/NDK API，由 framework／HAL／driver 負責權限檢查與硬體協作。
- 若某個 public NDK API 內部使用 Binder 或其他 IPC，app 只依賴其 public contract；不將 implementation 中的 libbinder.so、libgui.so 等轉成自身 link dependency。
- Window／Vulkan presentation 的間接路徑是 ANativeWindow producer → BufferQueue → SurfaceFlinger → Hardware Composer／display HAL。BufferQueue 會透過 Binder IPC 傳遞 graphics-buffer handle；像素內容不是由 Binder 複製，buffer allocation／sharing 由 Gralloc／native buffer handle 與 synchronization contract 管理。App 不直接呼叫 BufferQueue、Gralloc、SurfaceFlinger private interface。
- 本專案目前只需要 window/input/assets/logging/Vulkan/thread/time/file APIs；不預設直接 Binder service、camera、media、sensor、networking 或其他 system service integration。未來新增時須建立新的 API/provider/permission/runtime test entry。

## 3. Android lifecycle／window

### 3.1 silk_android_handle_command

輸入：NativeActivity／NDK native_app_glue command、platform state。輸出：更新 lifecycle state 與 deferred renderer actions；不在 callback 裡長時間等待 GPU。

必須處理的類型至少包含：
- window init / term / resize / redraw request；
- activity resume / pause / stop；
- gained/lost focus；
- low memory；
- configuration/orientation change；
- destroy/final cleanup。

規則：
- INIT_WINDOW：取得並 retain ANativeWindow reference；確認 width/height/format；標記 surface create/recreate。
- TERM_WINDOW：取消 active input gesture；停止提交新 frame；在 render owner thread 收回 swapchain/surface-dependent objects；釋放 app 自己 acquired 的 window reference。
- RESIZE/CONFIG：更新 content extent/insets/density；標記 swapchain dirty；不要在 event callback 裡直接破壞正在使用的 framebuffer。
- PAUSE/STOP/LOST_FOCUS：停止 continuous frame scheduling；清理 pointer owners；暫停 background time accumulation；保留仍可用的 device-level resources。
- RESUME/GAINED_FOCUS：等待 valid window/surface；重新取得 display/clock timestamp；resume only when surface and renderer are ready。
- LOW_MEMORY：釋放可重建 cache、decoded staging copies、非必要 CPU/GPU transient resources；不要釋放 authoritative simulation state，除非上層明確決定。
- DESTROY：置 shutdown request、禁止新 jobs/frame、完成 render-thread cleanup、join workers、釋放 scene/core/platform objects。callback 不可 double destroy。

### 3.2 silk_android_surface_create / silk_android_surface_destroy

silk_android_surface_create：
- 需要已有效的 ANativeWindow *。
- 建立/取得 VkSurfaceKHR（Android surface extension）。
- 查 surface capabilities/formats/present modes；選擇支援的 format/color space、present mode、extent、image count。
- 驗證 graphics queue 可提交，且有 queue 能 present 至此 surface；如果 queue family 不同，才建立第二 queue 並處理 ownership transfer。
- 回傳完整錯誤碼，不可只回傳 false。

silk_android_surface_destroy：
- 停止 acquire/present。
- swapchain/framebuffers/image views/depth attachments 全部依依賴順序清理。
- 確保已提交且引用舊 swapchain images 的 work 安全完成或由已完成 fences 保證不再被使用。
- 最後 destroy VkSurfaceKHR，再 release ANativeWindow reference。
- 不以 vkDeviceWaitIdle 作普通 resize path；只有必要 teardown/recovery 才可用，並記錄其 stall 成本。

### 3.3 silk_android_recreate_swapchain

輸入：current surface、target extent、renderer/device state。輸出：新的 swapchain bundle 或 error.

必須涵蓋：
- VK_ERROR_OUT_OF_DATE_KHR：停止以舊 swapchain submit/present，取得新 capabilities 並 recreate。
- VK_SUBOPTIMAL_KHR：目前可繼續使用，但將 swapchain 標成 dirty，於安全 boundary recreate。
- VK_ERROR_SURFACE_LOST_KHR：surface object 已失效；重走 Android surface creation。
- 0 width/height 或 app minimized/inactive：不建立零尺寸 swapchain、不忙迴圈。
- 新舊 swapchain overlap 時，確認所有 image/framebuffer owner；oldSwapchain 只在 Vulkan rules 允許時作 optimization。
- Format/color-space 改變時，相關 render pass/pipeline compatibility、attachment format、sRGB conversion 都重新驗證。

## 4. Android input／gesture

### 4.1 silk_android_input_handle_event

- `android_entry.c` 註冊 NativeActivity onInputEvent callback；`android_input.c` 只依賴 NDK AInputEvent／ANativeWindow 與 portable core API，不得把 Android headers 帶入 touch_gesture.c 或 camera core。
- `SilkAndroidInputState` 持有 portable gesture state、單段 stream 的 `SilkCoreInputOwner`、初始 `SilkRendererPick` 與 captured-pick flag；不持有 mesh／solver memory，也不擁有 CoreApp 或 NativeWindow。
- Adapter 只接受 pointer-class 的 finger motion events；key、mouse、stylus、hover、scroll 暫不消費。依 AMotionEvent_getAction() & AMOTION_EVENT_ACTION_MASK 對應 DOWN／POINTER_DOWN／MOVE／POINTER_UP／UP／CANCEL。
- AMotionEvent_getPointerId() 是 gesture 中保存的 identity；pointer index 只用於讀取當前 event array，MOVE 時必須依 ID 搜尋，不能假設 pointer order 穩定。
- Adapter 最多複製兩筆 SilkTouchPointer；pointer count 大於二時交由 state machine 處理，不得寫入固定長度陣列之外。
- ACTION_DOWN 先建立單指 state，再以 surface pixel viewport 呼叫 `silk_core_app_pick` 一次，並用 `silk_core_app_classify_pick_owner` 分流。有效 hit 原樣保存在 `captured_pick`，直到 final UP/CANCEL；pick 失敗或 viewport 無效設定 INVALID owner，採 fail-closed，不可改用 camera。
- Owner mapping：BACKGROUND → CAMERA；STOCKING → STOCKING_DRAG；只有 `SILK_RENDERER_PICK_SURFACE_SKIRT` → SKIRT_DRAG；waistband／hem-facing（雖被分類為 skirt region）、torso／skin／saddle／briefs → BLOCKED；不一致 hit → INVALID。
- CAMERA owner 把後續 event 交給 camera gesture state machine。STOCKING／SKIRT／BLOCKED／INVALID 初始進入 `SURFACE_OWNED_UNTIL_UP` 並 consume MOVE、不再次 pick。例外僅限仍有 active drag pointer 的 STOCKING／SKIRT owner 在恰好第二指加入時：先以原 captured ID 驗證 pair，再建立 camera pair state；只有 `silk_core_app_end_drag` 成功才清除 captured pick／drag pointer 並改為 CAMERA owner。失敗時復原 gesture state。BLOCKED／INVALID／第三指／失效 pointer 不得轉交。
- STOCKING_DRAG／SKIRT_DRAG 在 ACTION_DOWN 成功建立 CoreApp backend 後才取得 active drag owner：stocking 依 hit 的 body-local Y 分流 ordinary leg patch 或 rise stitch patch；外裙建立獨立 weighted pins。建立失敗時降為 INVALID 並 consume，不得改成 camera。MOVE 依原 pointer ID 更新既有 drag plane target，不重新 pick；原 drag pointer 抬起時釋放物理 drag，但 owner 仍保持至 final UP/CANCEL。
- ACTION_CANCEL、focus loss、pause/resume/stop、window create/resize/config/term 都重設 gesture owner 與 captured hit。窗口不存在或尺寸改變時取消當前 gesture。
- AInputEvent callback 與 native glue event loop 在同一 NativeActivity thread 處理 input／camera state；不得從 input callback 呼叫 Vulkan 或直接修改 geometry／solver state。

### 4.2 silk_touch_gesture_handle

核心資料型別是 SilkTouchPointer（stable ID + x/y pixels）、SilkTouchGestureState（mode、兩個 IDs 與前一幀座標）。狀態為 IDLE、SINGLE_POINTER、TWO_POINTER、IGNORE_UNTIL_UP、SURFACE_OWNED_UNTIL_UP。

- DOWN 僅接受一個 pointer，保存 ID／座標；初始 hit 若不是 BACKGROUND，platform adapter 以 `silk_touch_gesture_capture_until_up` 將目前 stream 轉移至 SURFACE_OWNED_UNTIL_UP。
- SINGLE_POINTER MOVE 依同一 ID 算 delta，呼叫 silk_camera_rotate_by_pointer_delta。
- POINTER_DOWN：一般路徑只有 CAMERA owner 且現有模式為 SINGLE_POINTER、pointer count 恰為二時才建立雙指 gesture；active STOCKING／SKIRT drag 的例外交接由 Android adapter 在原 captured ID 仍存在時呼叫 `silk_touch_gesture_take_over_surface_with_camera_pair`。該 helper failure-atomic，使用當前兩筆 pointer positions 建立 pair；adapter 接著結束 garment drag，成功後才將 owner 設為 CAMERA。pointer ID 重複、count 不符或第三指加入則進入 IGNORE_UNTIL_UP。
- TWO_POINTER MOVE 依保存 ID 重排當前兩筆 pointer；計算上一幀／本幀 Centroid、距離與 atan2(y_1-y_0, x_1-x_0) 角度。角度差以 remainder(delta, 2π) wrap，避免跨 ±π 時出現整圈跳動。
- 雙指變換以 local SilkCamera candidate 計算，全部成功才提交：先以前一幀 Centroid 執行 ratio anchor Zoom，再以同一 pivot 執行 Roll，最後以 Centroid delta 執行 screen-right/up Pan。
- POINTER_UP 使 CAMERA gesture 進入 IGNORE_UNTIL_UP；不得將剩餘 pointer promotion 為單指。SURFACE_OWNED_UNTIL_UP 不會自行轉移 owner；只有上述明確的 active garment-drag takeover 可以轉交，其他 surface owner 只在 final UP／CANCEL 重設。
- 核心不保留動態 memory、不持有 NativeWindow、不呼叫 Android API。輸入座標無效或 camera transform 失敗時不提交半套相機狀態。

### 4.3 Camera mapping

- 單指 yaw/pitch 由 silk_camera_rotate_by_pointer_delta 處理；沿用既有 viewport-width mapping，觸控 sensitivity 仍需實機校正。
- 雙指 Pan 以 Centroid delta pixels 呼叫 silk_camera_pan，方向及尺度遵守 camera screen-right/up plane。
- Pinch 使用 current_distance / previous_distance 作比例，呼叫 `silk_camera_zoom_by_factor_at`，並在前一 Centroid 保持 orthographic world anchor。zoom_factor 不設任意倍率上下限；候選值先以 double 計算，再驗證可表示為正有限 float，且以目前 viewport aspect 能產生有限、非退化 orthographic MVP，才提交相機狀態。焦點／投影不可表示時 failure-atomic 拒絕。Wheel 單次 delta 的 ±500 guard 只限制單一事件幅度，不限制累積 zoom。
- Roll 使用兩指向量的 atan2 角度差，呼叫 silk_camera_roll_at；正角定義為 Android screen Y-down 座標中的順時針，並以 Centroid 作 pivot。
- Zoom 與 Roll 都不改變 camera.distance。現有相機為 orthographic projection；此處的 Pinch 是 orthographic Zoom，尚不是改變 eye/focus distance 的 perspective Dolly。

## 5. silk_android_frame 與 app/core split

### 5.1 App state split

不再以現有 app.h 混合 HINSTANCE、HWND、D3D renderer、scene、camera 與 pointer state。建立三個 owner：

- SilkCoreApp：scene geometry、camera、simulation state、pointer/gesture owner、fixed-step accumulator、render-facing derived data。
- SilkAndroidPlatform：NativeActivity/native_app_glue context、ANativeWindow、AAssetManager、clock callback、input queue、Android lifecycle state。
- SilkVulkanRenderer：Vulkan instance/device/surface/swapchain/resource/pipeline/queue/frame state。

Core 不持有 platform object；platform 不直接修改 geometry node；renderer 不持有 authoritative solver state。

### 5.1.1 silk_core_app_initialize / validate / pick / destroy

`SilkCoreApp` 是 portable CPU owner，不是 platform app 或 renderer wrapper。呼叫端須先將目的物件 zero-initialize。

- `silk_core_app_initialize` 先在 local temporary aggregate 初始化 camera 與 `silk_scene_build_geometry`，再以該 scene 初始化 `SilkBodyPose`；任一步驟失敗都銷毀已取得的 pose／scene owners，不發布半成品。成功移動 aggregate 後，必須把 `skirt_simulation.rest_geometry` 重新指向目的物件內的 `skirt_rest_geometry`；`SilkBodyPose` 僅保存自己配置的 bind/staging arrays，不借用 temporary scene 的位址。
- `SilkSceneGeometry` 建立 profile、torso、雙側 leg skin／stocking、rise stitch graph、pelvic saddle、briefs、skirt collision hull、rest geometry、初始 skirt simulation 與 leg colliders。兩側 skin／stocking build 透過 synchronous `silk_jobs_parallel_for` 執行；Android platform owner 在進入 core initializer 前啟動 worker pool。
- `silk_core_app_validate` 驗證 scene graph、simulation borrowed pointer、`SilkBodyPose` owner、reflex balance、body swing／animation clock、body transform 與 camera ray preconditions；它是 initialization／diagnostic gate，不應在每個 render frame 無條件重跑全場景掃描。
- `silk_core_app_pick` 將 pixel viewport 輸入交給既有 `silk_renderer_pick_surface`；只有 scene owner 已初始化才允許呼叫。
- silk_core_app_classify_pick_owner 將有效 hit 分成 CAMERA／STOCKING_DRAG／SKIRT_DRAG／BLOCKED；只有精確 outer-skirt surface 可進 SKIRT_DRAG，waistband／hem-facing 維持 blocked。silk_core_app_begin_drag 對 captured hit 建立 ordinary/rise stocking patch 或 skirt weighted pins；只有成功後才發布 active owner。silk_core_app_update_drag_target 使用 camera-facing captured plane，不重新 pick；silk_core_app_end_drag 釋放 held target，stocking patch 留給 solver settling。
- silk_core_app_advance_frame 將 display delta clamp 至 0.055 s，累加可見期間的 animation clock，先執行 display-clock `silk_body_pose_advance_reflex`，再以 `silk_body_pose_apply` 更新雙側 leg skin／hosiery rest-current data、normals、bounds、rise anchors 與 radial colliders；active ordinary/rise patch 的 displacement 由 pose transaction 保留並 rebase。其後以 1/90 s accumulator 執行 fixed steps；每步依序 clear transient skirt contact → `silk_body_swing_step` → stocking solver/collision/contact deposit → skirt solver。所有 substeps 完成後計算 `silk_body_pose_evaluate_body_transform`，更新 body transform；`silk_core_app_update_derived_data` 再於每個 display frame 最多刷新一次 active hosiery derived data 與 dirty skirt render mesh。
- silk_core_app_destroy 釋放 CPU scene 並歸零 owner。Platform shutdown 順序是停止新 dispatch、join/stop jobs workers，再釋放 core scene；未來 Render Thread 加入後，必須先確保沒有 GPU upload／command recording 再釋放 scene buffers。

`skirt.c` 的 Windows Debug backend 仍保留；Android 使用 `platform/android/android_debug_scope.h/.c` 提供 logcat 與 `CLOCK_MONOTONIC` CPU scopes，不引入 Win32 `debug.h`。該 adapter 只在 Debug target 編譯；Release 將高頻 scope/log calls compile out。

### 5.2 silk_android_frame

順序：

1. Validate surface_ready && app_active && renderer_ready；otherwise return without rendering.
2. Consume queued lifecycle/input events; cancel stale gestures before simulation update.
3. Convert frame timestamp from monotonic nanoseconds to seconds; validate increasing timestamp.
4. Clamp abnormal display dt; after resume/surface recreation reset previous timestamp and accumulator policy as defined, instead of simulating background gap.
5. Apply input/camera and display-clock reflex/pose pre-step in source order.
6. Accumulate display dt; execute zero or more 1/90 s solver substeps in order:
   - clear transient skirt collision contact;
   - body swing/tension;
   - stocking solver/collision;
   - stocking contact deposit;
   - skirt step;
   - subtract fixed step.
7. If any simulation/render-relevant state is dirty, update only corresponding derived arrays/bounds/normal/seam/shadow version.
8. Prepare dynamic CPU render streams; no Vulkan calls from simulation jobs.
9. Call Vulkan renderer frame path; ensure acquire/present/swapchain statuses are handled.
10. Update CPU metrics and next frame scheduling; never spin if no surface or paused.

The 1/90 s simulation frequency is a model decision inherited from existing baseline, not a promise of fixed 90 FPS. Vsync 60/90/120 Hz can produce zero/multiple substeps per display frame.

### 5.3 Frame pacing

- Android adapter 使用 AChoreographer_postFrameCallback64 排程 display callbacks，並使用 callback 的 monotonic nanosecond timestamp 計算 display delta；API level 由 minSdk 31 提供。
- 目前 callback 只呼叫 CoreApp CPU simulation 與 post-step derived-data update；尚未提交 Vulkan scene draw／present，因此不可稱為完整 render loop，也不會改變目前 black-screen smoke output。
- Use Android vsync/frame callback mechanism for display scheduling; use callback timestamp as monotonic time input.
- Start with Vulkan FIFO present mode, which is the baseline guaranteed presentation mode in Vulkan environments; other present modes only after querying availability and frame-pacing comparison.
- Never sleep a guessed fixed 16.67 ms when display refresh changes.
- No busy-loop; no render while paused/without surface.
- Track app frame deadline misses and queue backpressure. Avoid unbounded frames in flight.
- AGDK Frame Pacing/Swappy may be evaluated if native Choreographer + FIFO is insufficient; additional dependency must demonstrate improved p95/p99 frame pacing or power without breaking native C ownership/minimal package target.

## 6. Android jobs backend

### 6.1 silk_jobs_init / silk_jobs_parallel_for / silk_jobs_wait / silk_jobs_shutdown

**Threading decision:**保留多執行緒。Android Developers 的遊戲效能指引建議 Game Thread 與 Render Thread 分工，並視 workload 使用 worker threads；這是架構建議，不是執行緒數量或性能提升的保證。NativeActivity glue/event loop、Game Thread、Vulkan Render Thread 與 CPU workers 必須各自有明確 owner。現行 NativeActivity smoke entry 尚未建立獨立 Render Thread；platform owner 現在以一個 worker 啟動 `silk_jobs_init(1u)`，供 CPU scene build 同步 fork-join。此數量僅為初始 bring-up 設定，並非經實機 profiling 選出的最佳值。

Android 官方遊戲 threading 文件建議 Game Thread／Render Thread 與 worker 分工，但不指定 native app 必須使用 pthread。因本專案採 native C11，backend 選用 NDK/Bionic 的 POSIX pthread primitives（pthread_create、mutex、condition variable、join），不使用 Windows HANDLE／CRITICAL_SECTION。NDK stable APIs 文件指出 pthread 功能由 libc 提供，不需額外 link libpthread。src/platform/android/android_jobs.c 已建立並加入 Android.mk；src/jobs.h 的 public API 保持不變。

- parallel_for(N, grain, callback, context) 覆蓋每個 index exactly once，使用不重疊 half-open ranges。
- Caller 參與其中一個 range；pool 未初始化、worker count 為零、queue enqueue 失敗或 batch synchronization primitive 初始化失敗時，使用 caller-thread fallback。
- Return 必須等所有已提交 ranges 完成，即使 callback 回報 failure；stack context 在所有 worker references 結束前不得釋放。
- Queue capacity 固定 128；Android worker 上限初始設為 4。worker_count=0 以 online CPU count 減去兩個 owner slots 作為初始值，再受上限限制；CPU count 不可用或不足時採 serial fallback。這只是保守初始 policy，非經實機 profiling 得出的最佳配置。
- Worker creation 部分失敗時保留已成功建立的 workers；零 worker 時仍提供 serial fallback。Worker 不 detached。
- Nested dispatch/wait/shutdown from workers 禁止，除非未來有經證明的 work-stealing 設計。
- Workers 只存取 CPU memory 的 disjoint ranges；不呼叫 JNI、Android Activity APIs、Vulkan queue、command buffer recording 或 present。
- App owner 必須先停止新 dispatch，再呼叫 shutdown；shutdown join 全部 workers 後才可釋放 scene/scratch owners。
- 不預設 CPU affinity 或 priority；worker 數量及 Game/Render/Worker overlap 需由 Perfetto/system trace、frame deadline 與 sustained thermal profile 決定。

Android 官方依據：
- Android Developers, **Configure system tracing**（Multithreading）：https://developer.android.com/games/optimize
- Android Developers, **Analyze thread scheduling**：https://developer.android.com/agi/sys-trace/threads-scheduling
- Android Developers, **Better performance through threading**：https://developer.android.com/topic/performance/threads
- Android Developers, **Optimize thermal and CPU performance with ADPF**：https://developer.android.com/games/optimize/adpf
- Android NDK, **JNI tips**（native-created thread attachment）：https://developer.android.com/ndk/guides/jni-tips
- Android NDK, **Native APIs**（pthread is part of libc）：https://developer.android.com/ndk/guides/stable_apis

### 6.2 Determinism/barrier tests

Retain existing jobs tests:
- no initialized pool → serial fallback;
- partition remainder and exact-once coverage;
- callback failure still joins all other ranges;
- no write-after-owner-release;
- post-shutdown fallback;
- serial vs parallel core trajectory identical within the existing defined tolerance.

Add Android stress:
- create/destroy repeatedly;
- worker creation failure injection;
- low-memory and shutdown while idle;
- maximum queued ranges and caller participation;
- thread sanitizer/ASAN where supported by build target;
- no worker calls Vulkan or Android framework callback.

## 7. Vulkan renderer object graph

### 7.1 silk_vk_instance_create

Responsibilities:
- Query loader/instance API version and select application API version 1.1 or fail with explicit diagnostics.
- Enumerate available instance extensions and enable only required extensions for Android surface and any selected diagnostics.
- Create VkInstance with stable application/engine metadata; debug messenger only in Debug and only if extension/layer exists.
- Do not assume validation layer ships on target device; developer test environment can install/use it.
- Store instance owner in SilkVulkanRenderer; cleanup is idempotent.

### 7.2 silk_vk_physical_device_select

For each device, query:
- apiVersion and driverVersion;
- vendorID/deviceID/deviceName;
- queue-family flags and surface present support;
- required device extensions such as swapchain;
- required core features and format properties;
- max image dimensions, descriptor limits, uniform/storage buffer limits, timestamp period/valid bits and memory heaps/types;
- required color/depth formats, image usage and sample support.

Selection score can prefer discrete/integrated/mobile GPU characteristics only where applicable; do not hardcode vendor IDs or assume one device order. Unsupported required capability causes a clear failure; optional features are recorded and used only through explicit feature gates.

### 7.3 silk_vk_device_create

- Create queue(s) required by renderer.
- Enable only queried/required features and device extensions.
- Create command pools per thread/queue family only if parallel command recording is actually used.
- Create pipeline cache (persisted only if cache format/driver identity is validated; corrupt cache is discardable).
- Create descriptor pool/layout infrastructure with bounded/resettable allocation strategy.
- Do not enable timeline semaphore, synchronization2, dynamic rendering, descriptor indexing, buffer device address, subgroup operations or vendor extensions unless the selected API/extension/feature is queried and justified. Vulkan 1.1 baseline must function without Vulkan 1.2/1.3-only core features.
- Preserve VkResult and operation in errors.

### 7.4 silk_vk_surface_create / silk_vk_swapchain_create

Surface:
- Require valid acquired ANativeWindow.
- Use Android surface extension; verify queue can present.
- Select VkSurfaceFormatKHR and VkColorSpaceKHR from enumerated options.
- Prefer an explicitly validated sRGB attachment/output strategy. For the current transparent HOSIERY pipeline, require a surface pair with VK_COLOR_SPACE_SRGB_NONLINEAR_KHR and an sRGB format whose optimal tiling supports both color attachment and color-attachment blending; do not assume Android display color space equals Windows backbuffer behavior.

Swapchain:
- Query min/max image counts and extents; clamp to legal range.
- Handle currentExtent vs variableExtent correctly.
- Query supported composite alpha, transform, usage and present modes.
- Use FIFO baseline; optional mode only if supported and measured.
- Match depth attachment format/sample count and render compatibility.
- Create swapchain image views and framebuffer/render targets only after swapchain images exist.
- Each image index has in-flight tracking; do not reuse per-image resources before its prior fence/submission completes.
- Recreate with safe old/new swapchain lifetime; no present against stale surface.

### 7.5 silk_vk_frame_begin / silk_vk_frame_submit / silk_vk_frame_present

Frame slot:
- Wait only the selected frame-slot fence, not all device work.
- Acquire next image; handle OUT_OF_DATE/SUBOPTIMAL/SURFACE_LOST before recording commands that depend on it.
- Reset fence only immediately before a submission that will signal it; avoid leaving unsignaled fence after failed acquire.
- Reset/reuse command buffer and transient descriptor/upload allocations only when prior slot is complete.
- Record transfer/graphics commands and explicit dependencies.
- Submit with acquire/present semaphores and frame fence; present on selected present queue.
- Handle device lost distinctly from swapchain changes.
- No vkQueueWaitIdle in normal frame loop.
- Frame-in-flight count initial candidate 2, not immutable; measure latency, queue depth, memory and frame pacing before changing.

### 7.6 silk_vk_renderer_destroy

Cleanup in reverse dependency order:
1. stop new submissions and frame callbacks;
2. complete/cancel in-flight work through valid fences/queue-safe teardown;
3. destroy framebuffers and graphics/compute pipelines that reference their render passes/layouts;
4. destroy render passes, image views, swapchain and surface-level objects;
5. destroy descriptor sets/pools, pipeline layouts, samplers and shader modules after their pipelines are gone;
6. free buffers/images and VkDeviceMemory using the allocator owner;
7. destroy command pools, query pools, semaphores/fences;
8. destroy VkDevice, debug messenger, VkInstance;
9. release ANativeWindow reference/platform renderer state.

A failed partial initialization must use the same destroy path. All handles are zero/null after release. Device-lost cleanup must not submit new GPU work or wait on fences that cannot signal; use the Vulkan-defined lost-device teardown path.

### 7.7 silk_renderer_scene_build_geometry

`silk_renderer_scene_build_geometry()` 定義 authoritative `SilkSceneGeometry` 到 renderer preparation 的 CPU-side boundary。它建立固定容量、non-owning 的 geometry inventory；不是 Vulkan renderer，也不配置 GPU resources。

Inventory 固定包含 11 個 semantic mesh roles：

1. torso yoke、abdomen；
2. left/right leg skin；
3. pelvic saddle、briefs；
4. skirt outer、hem-facing、waistband；
5. left/right hosiery。

每個 view 保存 role、material key、vertex-layout key、position／normal／UV／index pointers、vertex/index counts、bounds 與 side。Abdomen 額外保存 `height_above_band`；hosiery 額外保存 rest positions、rest normals、rest wale 與 stretch。這些 vertex-layout enum 目前只是 CPU-side contract，不等於 C/GLSL/SPIR-V ABI manifest；Vulkan vertex formats、offsets／strides、descriptor bindings、push constants 與 SPIR-V reflection 仍是獨立 hard gate。

Dynamic flags 標示既有 CPU owner 會更新的 streams/bounds：bilateral leg skin、skirt outer／hem-facing、hosiery。Waistband 仍指向 immutable rest geometry。只有 hosiery 標示 transparent、double-sided 與 depth-write-disabled。這些 flags 表達 render-state requirement，不會執行每腿 far/near 排序或 back/front passes；inventory 的固定順序也不是 draw order。

**所有 pointers 都是 borrowed。** Inventory 不擁有、不複製、不釋放任何 source arrays。每次可能替換 source mesh allocation 的操作後都必須重建 view；特別是 dirty skirt flush 會重新產生 hem-facing mesh。Frame preparation 應在 CPU derived-data flush 完成後取得新 inventory，不能跨越可能改變 allocation 的操作保留舊 view。CPU scene 繼續是所有 geometry memory 的唯一 owner。

Builder 先建立 temporary inventory，只有 11 個 roles、layouts、sides、counts、bounds 與 flags 全部通過 structural validation 才提交給 caller；輸入失效時 caller 原有 output 保持不變。此 validator 不逐頂點掃描 finite values，也不逐 index 驗證範圍；這些拓撲與數值條件仍由 authoritative geometry builders／scene validator 負責，不能把 view validation 當成完整 scene validation。

本模組目前尚未接入 Android display callback，也不產生 per-frame CPU work、Vulkan buffer upload、command recording、draw/present call、shader asset 或 material implementation。真正接上 frame preparation／draw pass 時，必須同批加入 §10 規定的 Debug-only CPU scopes 與 GPU timestamp ring。Future renderer 亦須接收 CoreApp 的 body transform，並保留既有 row-vector camera MVP convention。

## 8. Vulkan resource memory／upload／synchronization

### 8.1 Static geometry

- Immutable vertex/index buffers are created once in device-local memory.
- Static data uses staging upload during initialization; copy command and transfer-to-vertex/index-read barrier are explicit.
- Avoid storing duplicate full scene geometry in CPU and GPU indefinitely unless CPU picking/collision needs the source. Decide data retention per owner and actual picking path.
- Use exact stride/offset/format contracts; validate against C struct _Static_assert plus SPIR-V reflection manifest.
- Index type selection based on actual vertex count; no truncation from 32-bit to 16-bit without bounds proof.

### 8.2 Dynamic geometry

For hosiery/skirt/pose streams:
- Profile actual bytes/frame before selection.
- Candidate A: host-visible mapped ring buffer, directly consumed if memory type/cache behavior performs well.
- Candidate B: staging ring to device-local buffer, with transfer barriers and fences.
- Avoid allocate/free per frame.
- Each ring range has frame slot and completion fence/timeline owner; range is not overwritten before GPU is finished.
- For non-coherent memory, flush mapped ranges aligned to nonCoherentAtomSize; invalidate only for CPU readback ranges and only after required completion.
- Transfer queue ownership transfers required only when queue families differ.
- Prefer separate static index topology plus dynamic vertex stream updates; update only changed regions when CPU data/driver behavior supports it.
- No simulation worker writes mapped GPU memory. CPU data owner hands an immutable snapshot/range to renderer owner after join barrier.

### 8.3 GPU/CPU synchronization

Vulkan 1.1 baseline rules:

- Host write → device read：HOST_COHERENT memory 不需 flush，但仍須遵守 map/unmap 與 submission lifetime；non-coherent memory 依 nonCoherentAtomSize 對齊 flush range。Device write → host read 則須等待完成並依 non-coherent 規則 invalidate。
- Transfer write → vertex/index/uniform/storage/shader read：使用 VkBufferMemoryBarrier／vkCmdPipelineBarrier，指定實際 producer/consumer stage 與 access masks；queue submit 本身不是 memory dependency。
- Image upload：依每個 subresource 的實際 layout 執行 transfer-destination 到 shader-read layout transition；image barrier 必須涵蓋正確 mip/layer range，layout 由單一明確 owner 追蹤。
- Render pass attachment dependency 優先用 render-pass/subpass dependency 表達；render pass 外部或 compute/transfer 交接才使用對應 pipeline barrier。避免把 ALL_COMMANDS + MEMORY_READ/WRITE 當成未分析的萬用修補。
- Queue-to-queue dependency 使用 semaphore；CPU reuse/destroy resource 以 fence 或明確 completion tracking 證明 GPU 已完成。Semaphore 不等於 host fence；pipeline barrier 不替代跨 queue semaphore。
- Swapchain acquire semaphore 由 acquire signal，submit wait 在第一個使用 swapchain image 的 stage；render-finished semaphore signal 後交給 present wait。Binary semaphore 依 signal/wait lifecycle 重用，不可在前一 signal 尚未消耗時再次 signal。
- 每個 frame slot 的 command buffer、descriptor sets、upload slice、query slot 與 fence 有同一可追蹤 lifetime；先 wait 該 slot fence，再 reset command pool／覆寫資料／回收 descriptor。
- vkQueueWaitIdle／vkDeviceWaitIdle 僅用於初始化、低頻重建或 shutdown 等明確同步點，不得置於 steady-state frame loop。
- Vulkan 1.1 baseline 使用 vkCmdPipelineBarrier、binary semaphore、fence；Synchronization2、timeline semaphore 若未確認 core version/extension 並 enable feature，不得呼叫。
- Timestamp query 僅在 queue family timestampValidBits > 0 時使用；依 timestampPeriod 換算，處理 valid bits wrap。unsupported 必須標示 unavailable，不可偽造為 0 ms。

### 8.4 Memory budget

- 記錄 VkPhysicalDeviceMemoryProperties、heap size、memory type flags，以及 VK_EXT_memory_budget（若支援）的 budget/usage；不可把 DEVICE_LOCAL 當成獨立 heap 或保證最快。
- Asset decode staging、persistent CPU geometry、GPU static geometry、dynamic rings、shadow targets、depth/color attachments、descriptor allocations 與 pipeline cache 分開記帳。
- Suballocation 須符合 VkMemoryRequirements、alignment、minMemoryMapAlignment、nonCoherentAtomSize 與 dedicated allocation requirements。VMA 可作候選但不是 Vulkan API requirement；需固定版本並記錄 allocation policy。
- 優先重用 allocations/arenas；除非 fragmentation 或 driver allocation overhead 有證據，不先自製複雜 allocator。
- Allocation failure 診斷需列 requested size/type/usage 與可用 heap；不得無限重試。
- Android low-memory event 可丟棄可重建 caches／decoded copies，並標記 assets 待重新載入；保留最低必要 working set。

## 9. Vulkan pipeline／shader contract

### 9.1 Source language and SPIR-V

Vulkan is the rendering/compute API, not the shader language. Android target uses Vulkan GLSL source with offline glslc compilation to SPIR-V. Current HLSL/DXBC are retained as D3D11 baseline and are not runtime assets for this backend.

- Each vertex/fragment/compute entry has declared stage, name, target Vulkan environment and SPIR-V version.
- Compile at build time; run SPIR-V validation and reflection.
- No runtime GLSL compile or shaderc library dependency is needed if all SPIR-V is precompiled.
- SPIR-V is a binary shader intermediate module, not GPU vendor native machine code; driver still performs hardware-specific compilation.
- Shader compiler tools stay on build/CI host, not APK.
- If HLSL cross-compilation to SPIR-V is later evaluated, use an explicit DXC/SPIR-V toolchain and shader-specific ABI tests; do not assume existing SM5.0 DXBC bytecode can be loaded by Vulkan.

### 9.2 Pipeline ABI manifest

Every shader pipeline manifest records:
- pipeline/material ID and version;
- vertex/fragment (optional compute) SPIR-V file hash;
- stage/entry point;
- input attributes: location, format, offset, stride;
- descriptor set/binding/type/count and stage visibility;
- UBO/SSBO field offsets, array strides, alignment, declared size;
- push constant byte ranges/stages;
- specialization constants;
- color/depth formats, sample count, blend/depth/cull state compatibility;
- required Vulkan API/extensions/features.

Build gate: SPIR-V validation + reflection against generated C headers/manifest + runtime manifest version/hash validation. A pipeline must not be created with mismatched C/GPU structs.

### 9.3 Pipeline cache and variants

- Cache only stable variants keyed by GPU vendor/device/driver UUID, pipeline cache UUID and app shader version.
- Cache corruption/incompatibility is non-fatal: discard and rebuild.
- Do not build a combinatorial variant for every material parameter; use specialization constants only when it reduces runtime cost and keeps cache size reasonable.
- Build baseline variants first; optimize variant count after pipeline-creation profile.

### 9.4 Visual pipeline requirements

Materials must preserve:
- skin photo/dermis/grain input roles and their color-space semantics;
- 120D black hosiery base, stretch-aware knit/yarn structure and independent per-leg shadow maps;
- skirt wool/pile, hem and waistband material separation;
- opaque geometry before hosiery transparency, far leg before near leg, per-leg back/front passes;
- sRGB output / linear-light blend contracts;
- depth test semantics and no depth write for transparent hosiery;
- correct two-sided winding/cull behavior.

No material is declared calibrated solely because GLSL reproduces the HLSL constants. Existing HLSL is only a legacy renderer baseline; optical calibration requires sample/measurement evidence.


### 9.5 Vulkan GLSL 語意與 SPIR-V 編譯契約

- Vulkan 是 host-side API；GLSL for Vulkan 是 shader source language；SPIR-V 是 Vulkan shader module 使用的 intermediate representation。不得將 Vulkan 稱為 shader language，也不得將 SPIR-V 稱為最終 GPU ISA。
- build target 明確指定 Vulkan environment（初始 --target-env=vulkan1.1）與 SPIR-V version；不得只指定一般 OpenGL GLSL compilation。記錄 compiler binary/version、flags、include paths、macro definitions、entry point、stage 與 source hash。
- 每個 stage 明確宣告 GLSL version；#version 450 可作候選，但實際 feature 必須落在 Vulkan 1.1 shader environment 支援範圍。GLSL #version 單獨不能選定 Vulkan target。
- Shader module 建立前，build-time validation 檢查 SPIR-V validity、entry point/stage、capabilities/extensions、descriptor set/binding、push constant range、specialization constants 與 ABI manifest。可用 SPIRV-Tools spirv-val 對應 target environment 驗證；reflection 產物須與 C header manifest 比對。
- GLSL layout(set,binding)、std140/std430、explicit offsets、array stride、matrix stride、row/column major 與 C struct alignment 不可憑欄位名稱猜測。共用 struct 使用 C _Static_assert(sizeof/offsetof) 加 SPIR-V reflection；明確記錄 padding 與 stride。vec3 不等於可無條件塞入 12-byte C struct slot。
- Descriptor set layout、pipeline layout、push constant range 是 pipeline ABI。按更新頻率分組 set 僅作候選；先量測 descriptor update/bind cost 與 lifetime。descriptor set 在 GPU 尚在使用時不可任意更新/free；使用 per-frame copies 或更新前等待該 frame fence。
- Vertex input 使用明確 VkVertexInputBindingDescription／VkVertexInputAttributeDescription，對 VkFormat、offset、stride、binding rate 與 C vertex layout 作 static/runtime assertion。
- Fragment derivatives dFdx/dFdy/fwidth 依 fragment shader derivative semantics 使用；不可照搬 HLSL ddx/ddy 命名或將 fragment derivatives 移入 vertex/compute shader。Non-uniform control flow 與 helper invocation 按 GLSL/Vulkan 規範處理。Compute derivatives extension 不是 Vulkan 1.1 baseline。
- GLSL precision qualifiers 不保證實際使用 FP16；若要使用 16-bit arithmetic/storage，需查 Vulkan feature／extension、啟用 device feature、選擇合法 shader capability，並建立精度誤差與效能測試。mediump 不能代替 feature query。
- GLSL memory qualifiers（coherent、volatile、restrict、readonly/writeonly）不是跨 invocation barrier。跨 invocation/stage/queue 的 execution and memory dependency 必須由正確 Vulkan synchronization primitive 建立；shader barrier() 僅提供規範定義的 workgroup scope，不是全 GPU global barrier。
- Subgroup operation 的 lane count、operation 與 stage 必須 query；不可假設 warp/wave 固定寬度。Vulkan 1.1 subgroup 支援仍需檢查 VkPhysicalDeviceSubgroupProperties 的 supportedOperations 與 supportedStages。
- Alpha blending、depth compare/write、front-face winding、cull mode、viewport Y convention、sRGB attachment 與 color-space conversion 全部屬 pipeline/render target contract。shader port 編譯成功不等於畫面等價。


### 9.6 Shader source／build-script consistency gate

The shader-to-APK build graph is a single contract and must be audited whenever a Vulkan GLSL source is added, changed or removed:

1. scripts/build.sh captures source provenance and runs scripts/check_android_env.sh --build before the shader build phase.
2. scripts/check_android_env.sh checks source/build-graph consistency and shader-specific source invariants; it is a preflight checker, not a GLSL compiler.
3. scripts/build_vulkan_shaders.sh invokes the pinned NDK glslc for the declared Vulkan target, validates both SPIR-V modules with spirv-val, then invokes scripts/check_vulkan_shader_abi.py.
4. The ABI checker verifies reflected binary interface/manifest contracts; it does not replace source-semantic checks or device rendering tests.
5. The resulting SPIR-V outputs are staged into APK runtime shader assets by the package flow; source GLSL and compiler tools are not runtime assets.

For every shader edit, inspect all five layers plus affected tests and update only the scripts/contracts whose inputs or expectations changed. A source assertion must tolerate legal whitespace and line wrapping unless single-line formatting is an intentional, separately documented contract. For multi-line GLSL expressions, concatenate the complete source records first and collapse whitespace over the resulting whole-source buffer before literal comparison, or use a structure-aware check; never make grep -Fq search a multi-line expression as if it were one physical line. Do not collapse each line and then append a delimiter independently: indentation on the next line can create duplicate spaces and reproduce a false negative. Add regression fixtures for a statement split after the assignment operator, tab indentation, blank lines, and CRLF input. Preserve negative assertions that guard against known-bad source forms.

The required verification order is source/preflight checks, pinned GLSL compilation, SPIR-V validation, ABI reflection/manifest checks, then APK packaging. A successful preflight does not prove shader compilation; a successful SPIR-V ABI check does not prove optical correctness or target-device rendering. Record the exact commands and distinguish unexecuted checks from PASS.

## 10. Textures／asset decode

### 10.1 silk_android_asset_open

- Uses AAssetManager handle from Activity/native context.
- Opens only manifest-listed runtime assets.
- Validates asset length, read length, checksum/version, and maximum decoded allocation.
- Uses memory or streaming mode based on size; never assumes file descriptor availability for compressed APK asset.
- AAsset owner closes only after bytes are copied/mapped and all consumers are done.
- Shader SPIR-V is read as binary 32-bit-word aligned data; validate byte size multiple of 4 and SPIR-V header/magic/version before shader module creation.

### 10.2 silk_android_image_decode

Implemented source slice: `src/platform/android/android_image_decode.c/.h`.

- The caller opens only a manifest-approved asset through `AAssetManager` and passes its live `AAsset*` to `silk_android_image_decode_asset`. The helper does not open arbitrary paths or take ownership of the asset; the caller may close it after the helper returns. The AImageDecoder is always deleted before return.
- The helper accepts explicit maximum encoded bytes, width, height and decoded bytes. It checks `AAsset_getLength64`, positive dimensions, configured dimension limits, RGBA row stride and all size multiplications before allocation. It rejects animated input rather than silently treating only its first frame as a static material texture.
- Output is explicitly `ANDROID_BITMAP_FORMAT_RGBA_8888`. `AImageDecoder_getMinimumStride` supplies the row stride; the returned `SilkAndroidDecodedImage` records width, height, row stride, total pixel bytes and owns the allocated CPU pixel buffer until `silk_android_image_release`. The caller must zero-initialize the output object (`SilkAndroidDecodedImage image = {0};`) and release it before reuse; decode refuses to overwrite an existing non-NULL pixel buffer.
- The source `ADataSpace` is captured from `AImageDecoderHeaderInfo_getDataSpace` and retained verbatim; it may be `ADATASPACE_UNKNOWN`. No dataspace override or color conversion is requested. This API does not provide a general embedded ICC-profile byte stream; when dataspace is unknown, the code must preserve that uncertainty rather than assume sRGB or linear values. Full color management remains open, and a future asset requirement needing arbitrary ICC metadata needs a separately justified metadata/decoder path.
- The source alpha-presence flag is retained separately. The helper requests unpremultiplied output with `AImageDecoder_setUnpremultipliedRequired(true)`, so the returned RGBA pixels have straight alpha; downstream blend/upload code must preserve that contract.
- A failure leaves the caller's output object unchanged, frees temporary pixels and deletes the decoder. The optional decoder-status output preserves the raw NDK result for API failures.
- `AImageDecoder` is not thread-safe; one decoder instance is local to one call and must not be shared concurrently.

This helper is CPU decode only: it does not itself create a `VkImage`, staging buffer, image view, sampler, descriptor or material binding. `android/assets/textures/` currently contains only the synthetic `rgba8_upload_probe.png` diagnostic fixture; the separate Debug-only smoke invokes the Vulkan uploader, but the fixture is excluded from Release staging and is not a production material. Vulkan upload remains a separate stage with its own format/tiling/usage, memory, queue synchronization, ownership and color-space decisions. No WIC or legacy D3D11 resource code is included in the Android target. The implementation uses the API 30+ NDK interface; the project API 31 baseline satisfies that level. See [Android Image Decoder NDK reference](https://developer.android.com/ndk/reference/group/image-decoder) and [Image decoder guide](https://developer.android.com/ndk/guides/image-decoder).

### 10.2.1 silk_vk_scene_texture_create

Implemented source slice: `src/renderer/vulkan/scene_texture_upload.c/.h`. This is a device-owned Vulkan image upload primitive, not an asset manager or material system.

- The caller supplies decoded CPU pixels, byte length, row stride, extent and an explicit `VkFormat`. The helper accepts `VK_FORMAT_R8G8B8A8_UNORM`, `VK_FORMAT_R8G8B8A8_SRGB`, `VK_FORMAT_B8G8R8A8_UNORM` and `VK_FORMAT_B8G8R8A8_SRGB`; the selected format must match the actual source-memory channel byte order and the caller's independently established color-space semantics. The helper does not infer color space from `ADataSpace`, assume `ADATASPACE_UNKNOWN` means sRGB/linear, transform pixels or interpret embedded ICC metadata.
- Before allocating, the helper checks pointer/extent/format, row-stride and byte-range arithmetic, and confirms sampled-image plus transfer-destination support for optimal tiling. It also calls `vkGetPhysicalDeviceImageFormatProperties` for the exact 2D format/tiling/usage/sample-count combination and checks the returned extent limits.
- CPU rows are copied into a tightly packed staging buffer; row padding from AImageDecoder is not passed to `vkCmdCopyBufferToImage`. Staging memory requires `HOST_VISIBLE` and prefers `HOST_COHERENT`; non-coherent memory is flushed from offset zero through `VK_WHOLE_SIZE` before unmapping. Optimal-tiled image memory prefers `DEVICE_LOCAL` but does not require it.
- The image has one mip level and one array layer, `TRANSFER_DST | SAMPLED` usage and an optimal tiling. A one-time primary command buffer records `UNDEFINED → TRANSFER_DST_OPTIMAL`, buffer-to-image copy, then `TRANSFER_DST_OPTIMAL → SHADER_READ_ONLY_OPTIMAL`. The second barrier scopes transfer writes to fragment-shader reads for the graphics sampling path. Queue-family indices are `IGNORED`: the supplied queue must be the graphics queue family that later samples the image; no cross-family ownership transfer is implemented.
- A dedicated transient command pool and fence isolate startup upload from the per-frame command pools. The helper waits for completion before releasing staging memory and returning an image/view. Callers must externally synchronize host access to the queue and keep the VkDevice/VkQueue alive until the texture owner has been destroyed; pending-cleanup destruction may wait on the retained upload queue. This synchronous path is for initialization/low-frequency asset creation only, never per-frame upload.
- Normal failure paths release only objects whose submission is known not to be pending or has completed. If fence wait and queue-idle recovery both fail, the output receives an explicit `upload_pending` cleanup state retaining the submitted command pool, fence, staging buffer/memory and image/memory; it must not be sampled or bound. `silk_vk_scene_texture_destroy` retries completion and retains handles on a repeated failure rather than freeing potentially in-flight objects. Device-loss teardown remains the device owner's responsibility.
- On success the returned unique owner holds `VkImage`, `VkDeviceMemory`, `VkImageView`, extent, explicit format and `SHADER_READ_ONLY_OPTIMAL` layout. Treat `SilkVkSceneTexture` as move-only: do not shallow-copy it or destroy the same handles twice. It does not create a sampler, descriptor, mip chain, runtime manifest entry, material binding or draw call. The caller must not destroy it until all submitted GPU work that references its view/image has completed.

`Android.mk` includes the decoder and uploader. The schema-10 Debug build at source revision `134eebb12b730ae1beeea6195fc7ea92ed62992e` records their NDK compile/link and APK audit success. The 429-line device log at the same revision records two successful in-memory padded-row uploads and two successful AAsset→AImageDecoder→Vulkan upload smoke events on Xiaomi 22041219NY / Android 12 / Mali-G57 MC2; both asset events observed RGBA byte order. This validates only the Debug diagnostic upload/create/destroy path. The probe is not sampled, read back, bound to a descriptor or drawn; no production texture/manifest, sampler/material descriptor/bind or material draw path exists. The implementation does not change scene ABI, descriptor/pipeline layouts, shaders, alpha semantics or renderer frame loop. API baseline is Vulkan 1.1; the image format transfer-destination feature is core at this baseline. See the Vulkan Specification's [format features](https://docs.vulkan.org/refpages/latest/refpages/source/VkFormatFeatureFlagBits.html), [image format properties query](https://docs.vulkan.org/refpages/latest/refpages/source/vkGetPhysicalDeviceImageFormatProperties.html), [copy commands](https://docs.vulkan.org/spec/latest/chapters/copies.html) and [synchronization and cache control](https://docs.vulkan.org/spec/latest/chapters/synchronization.html).

### 10.3 Procedural wool

wool.c is CPU procedural generation candidate; preserve deterministic seed/512² RGBA8 tile contract initially. Validate exact bytes/hash across host and Android. Any NEON implementation must produce equivalent output under defined integer/rounding contract, or explicit tolerance if mathematically justified. Upload generated tile once unless its parameters/version changes.

## 11. Camera/picking/geometry integration

- Reuse pure camera.c quaternion/orientation/pan/zoom math.
- Reuse renderer_pick.c only after public header does not include D3D renderer types. Rename only when needed to reflect it is CPU-side picking.
- Picking ray originates from camera and viewport transform; screen px→NDC→world/body local transform must share the same renderer matrix contract.
- Nearest hit is a visible geometry classification, not a ray query that ignores foreground blockers.
- GPU ID picking is an optional candidate; CPU picker remains reference until profiling demonstrates hit-test cost is material on device. If GPU picking introduced, readback must be asynchronous and not stall frame.
- Geometry rest/current/render attributes, normal/seam/bounds and solver state remain separate. Android resize or screen density must not modify model-space geometry.

## 12. CPU simulation / NEON optimization

### 12.1 First port: semantics before performance

Keep initial CPU path and current frame/substep order. Add tests for:
- body pose/reflex clock integration;
- stocking ordinary/rise patch target, drag, collision, release settling;
- skirt contact deposit and PBD step;
- camera and picker;
- render-derived geometry after solver substeps;
- serial/parallel job outputs.

Any behavior change required for touch interaction or thermal scheduling must be marked and separately tested.

### 12.2 NEON/Clang optimization sequence

1. Generate Android compiler optimization reports for identified hot translation units.
2. Check vectorization blockers: data aliasing, branch divergence, stride, alignment, scalar dependency chains, reductions, function boundaries.
3. Improve contiguous data layout/reuse before hand-written SIMD.
4. Use arm_neon.h only for measured hotspots and maintain scalar reference.
5. Verify exact/tolerance semantics, FMA/rounding sensitivity, denormal handling, integer overflow and finite checks.
6. Runtime-dispatch optional microarchitecture-specific code only after feature detection; Armv8.0 baseline path must remain valid.
7. Benchmark on selected device with thermally stabilized and repeatable states; compare end-to-end CPU solver time and whole frame, not isolated instruction count.

### 12.3 Android sustained performance

- Avoid fixed high-priority/affinity assumptions; CPU governor, big.LITTLE scheduler, thermal policies vary by device.
- Reduce CPU/GPU work when app not visible; resume without background backlog.
- Record frame time distribution, CPU cluster frequency if accessible, thermal status, battery state and device temperature proxies.
- A short cool-run benchmark is not sustained performance acceptance.
- Choose render quality/target FPS only after measuring the target SoC/GPU and thermal envelope.

## 13. Diagnostics／error／failure atomicity

Vulkan result handling 不得只用 VK_CHECK 後 abort：每個建立階段回傳可定位 error category、VkResult、object label/name、device/queue context 與 cleanup outcome。VK_ERROR_OUT_OF_DATE_KHR／VK_SUBOPTIMAL_KHR 屬 swapchain 狀態處理，不可一概當 device loss；VK_ERROR_DEVICE_LOST 需進入 device-loss recovery/recreate policy，不能重用舊 device-owned objects。Validation layer 僅開發 build 選用，不能成為正式 app 啟動條件。

### 13.1 silk_android_debug_log

- Uses Android log API/logcat; stable tag per module.
- Every failure includes operation, stage, VkResult/errno/pthread error/Android command as applicable, plus device/surface context.
- Timestamp uses monotonic clock; no wall-clock dependency for frame intervals.
- Debug logs are rate-limited for repeated non-fatal events; do not emit per-node logs in hot loops.
- Release removes high-volume profiler and assert instrumentation but retains minimal fatal error diagnostics.

### 13.2 silk_debug_report_failure neutral interface

Existing debug header uses Windows types (HRESULT/DWORD) and implementation uses SRWLOCK/QPC/OutputDebugString. Refactor to platform-neutral code/enum:
- operation string;
- generic platform API family;
- signed/native status code width;
- optional secondary error code;
- severity/fatal flag.

Windows backend wraps HRESULT/Win32 codes; Android backend wraps VkResult/errno/pthread/NDK codes. Do not leak Windows typedefs into portable core. The old Windows backend must continue compiling in its own target after the split.

### 13.3 Vulkan error categories

Separate:
- initialization/device selection failures;
- surface/swapchain outdated/suboptimal/surface lost;
- out-of-host/device memory;
- unsupported format/feature/extension;
- invalid shader/SPIR-V/pipeline layout;
- synchronization/command submission failures;
- device lost;
- asset decode/read failure;
- Activity/window/lifecycle cancellation.

Device lost must not be treated as ordinary resize. Memory failure must not loop retry. Surface lost does not necessarily mean device lost.

## 14. Testing／acceptance details

新增 shader/toolchain tests：每個 GLSL stage 由固定 compiler 產生 SPIR-V；執行 spirv-val --target-env vulkan1.1；反射 descriptor、push constants、vertex attributes、storage layout；比對 manifest 與 C _Static_assert；negative fixtures 驗證缺少 extension/capability、錯誤 binding、錯誤 offset 會在 build gate 失敗。Host tests 不取代 Android GPU driver shader module/pipeline creation。

### 14.1 Host portable-core suite

Build the selected portable modules using the host compiler and Android NDK toolchain where possible. Include `bash scripts/test_android_core.sh` for scene owner/validation/picking/borrowed-pointer lifetime and pick-to-input-owner classification, `bash scripts/test_android_touch.sh` for camera/gesture state transitions plus surface-owned-until-UP behavior, and `bash scripts/test_android_jobs.sh` for POSIX jobs/barrier behavior. Normal Linux host runs use `CC` (default `cc`); MSYS2 CLANG64 defaults to `/clang64/bin/clang.exe` and requires the CLANG64 MinGW target; `SILK_TEST_SANITIZERS=1` selects Clang and ASan+UBSan, with optional `SILK_SANITIZER_CC` override. Under MSYS2 CLANG64 the scripts use `/clang64/bin/clang.exe` by default, verify the package's ASan import library/runtime DLL and UBSan archive, add `/clang64/bin` to runtime `PATH`, and use non-recovering UBSan checks. Install with `pacman -S mingw-w64-clang-x86_64-clang`; that package depends on the matching `mingw-w64-clang-x86_64-compiler-rt`. These host runners do not establish Android/Bionic or device correctness. Compare:
- math/profile/geometry outputs;
- vertex/index/topology ranges;
- rest/current transforms;
- skirt/hosiery deterministic trajectories;
- contact and patch release;
- procedural wool hash;
- serial/parallel regression.

Do not require desktop floating point bit-identical if compiler target legitimately changes rounding/FMA; define exact vs tolerance comparisons per test. All tolerances require reason and bound.

### 14.2 Android target suite

- Install/launch/exit and repeated Activity recreation.
- Lifecycle sequences: pause→resume, focus loss→gain, window resize, surface terminate/recreate, rotation/config, low memory, process death/restart.
- Vulkan: API/extension/feature gate, queue present support, swapchain format/mode, shader-module loading, graphics-pipeline stage/interface and render-pass compatibility, frame fence reuse, image transitions, validation layers, device lost handling where test harness permits.
- Input: all single/multi touch transitions, ACTION_CANCEL, pointer ID order/reuse, third pointer, no pointer promotion, simultaneous Pan/Roll/Zoom, surface/lifecycle cancellation, touch edge/insets, mouse/stylus events if available. The current host fixture does not replace Android NDK/device dispatch tests.
- Asset: missing/corrupted/truncated asset, decode dimensions overflow, bad SPIR-V, unsupported texture format, partial initialization cleanup.
- Render: shadow/skin/brief/skirt/hosiery pass order, alpha/depth, back/front winding, sRGB, resize, texture minification.
- Numeric: fixed-step schedule, solver stability, target CPU reference, contact penetration, seam, residual recovery, sensitivity/convergence.
- Sustained run: thermal/power/frame time/memory over a duration recorded in test report.

### 14.3 Visual comparison protocol

Compare at same:
- model pose and solver state;
- camera transform/projection;
- light transform/intensity;
- render resolution and viewport aspect;
- background/color space/output format;
- texture hashes and material parameter version;
- frame/substep index.

Keep Windows D3D11 screenshot as historical A/B reference, not exact ground truth. Same scene but different GPU/display output can differ due precision, filtering and color management; quantify image differences and explain tolerances. For calibrated hosiery optics use actual reference sample images/measurements and fixed capture pipeline; do not infer truth from one screenshot.

### 14.4 Performance report schema

Every device benchmark must report:
- commit/build hash, Debug/Release, NDK revision, SDK Build-Tools version;
- model/device code, SoC, GPU, driver version, Android build/API;
- display resolution, refresh rate, output format/color mode;
- scene/pose/input trajectory/material settings;
- p50/p95/p99 frame interval and deadline misses;
- CPU scopes/substeps/thread count and job distribution;
- GPU pass timestamps or explicit unsupported reason;
- upload/readback bytes, synchronization waits, memory/asset footprint;
- thermal state/temp proxy, battery/power state and run duration.

Do not claim an Android test PASS without the corresponding artifact/log or reproducible run. Never copy Windows log numbers into Android report.

## 15. Not-yet-decided details

- 若未來因 UI/text-input 或實測 input/lifecycle 問題而重新評估 GameActivity，才 pin AAR/Prefab version，audit native glue、DEX/transitive dependencies、package size 與最終 ELF 是否需要 libc++_shared.so。
- Activity orientation/config behavior and whether app supports all rotations or fixed landscape/portrait.
- Actual Android test device(s), Vulkan 1.1 capability, GPU/driver, thermal policy.
- Exact swapchain color format/color space and whether HDR is out of scope.
- Whether existing renderer's two 1024×1024 hosiery shadow maps remain fixed or need per-device resolution tiers.
- Texture compression target (ASTC/ETC2/RGBA) based on device support, quality and decode cost.
- CPU worker count and optional affinity policy.
- Dynamic upload ring strategy (mapped host-visible vs staging+device-local).
- Whether GPU timestamp/counter extension available on target device.
- Whether future GPU compute simulation offers end-to-end improvement.
- Final API 31 ELF dependency closure after the first actual ndk-build/APK build, including whether newer Native Window functions require libnativewindow.so, the exact AImageDecoder symbol set from libjnigraphics.so, and any third-party shared runtime.
- Whether any later feature actually requires app-authorized stable AIDL through libbinder_ndk.so; none is required by the current project scope.

These are decisions for evidence-based implementation; this planning document does not fill them with guessed values.

## 16. External references

The following official references were checked for planning; no long verbatim quotations are used:

1. Android NDK, **Concepts** — https://developer.android.com/ndk/guides/concepts
2. Android Developers, **GameActivity** — https://developer.android.com/games/agdk/game-activity
3. Android Developers, **Get started with GameActivity** — https://developer.android.com/games/agdk/game-activity/get-started
4. Android NDK, **Android ABIs** — https://developer.android.com/ndk/guides/abis
5. Android NDK, **The ndk-build script** — https://developer.android.com/ndk/guides/ndk-build
6. Android NDK, **Get started with Vulkan** — https://developer.android.com/ndk/guides/graphics/getting-started
7. Android Open Source Project, **Android 12 Compatibility Definition** — https://source.android.com/docs/compatibility/12/android-12-cdd
8. Android NDK, **Vulkan shader compilers on Android** — https://developer.android.com/ndk/guides/graphics/shader-compilers
9. Khronos Vulkan Documentation Project, **What is SPIR-V** — https://docs.vulkan.org/guide/latest/what_is_spirv.html
10. Android NDK, **Image decoder** — https://developer.android.com/ndk/guides/image-decoder
11. Android NDK, **Asset** — https://developer.android.com/ndk/reference/group/asset
12. Android NDK, **Input** — https://developer.android.com/ndk/reference/group/input
13. Android NDK, **Choreographer** — https://developer.android.com/ndk/reference/group/choreographer
14. Android Game Development Kit, **Frame Pacing library** — https://developer.android.com/games/sdk/frame-pacing
15. Khronos Vulkan Working Group, **Vulkan Specification** — https://docs.vulkan.org/spec/latest/chapters/introduction.html
16. Khronos Group, **The OpenGL Shading Language, Version 4.60.8** — Graeme Leese (Editor), John Kessenich (Author), Dave Baldwin and Randi Rost (Version 1.1 Authors) — https://registry.khronos.org/OpenGL/specs/gl/GLSLangSpec.4.60.html
17. Khronos Group, **GL_KHR_vulkan_glsl** — https://github.com/KhronosGroup/GLSL/blob/main/extensions/khr/GL_KHR_vulkan_glsl.txt
18. Khronos SPIR Working Group, **SPIR-V Specification** — https://registry.khronos.org/SPIR-V/specs/unified1/SPIRV.html

19. Android NDK, **Native APIs** — public native API categories and provider libraries — https://developer.android.com/ndk/guides/stable_apis
20. Android Open Source Project, **Linker namespace** — app/system linker isolation — https://source.android.com/docs/core/architecture/vndk/linker-namespace
21. Android Open Source Project, **Android architecture overview** — ART/framework/native libraries/HAL/kernel — https://source.android.com/docs/core/architecture
22. Android Open Source Project, **Binder overview** — IPC model and process boundaries — https://source.android.com/docs/core/architecture/ipc/binder-overview
23. Android Open Source Project, **AIDL backends** — stable NDK backend vs unstable CPP backend and app restrictions — https://source.android.com/docs/core/architecture/aidl/aidl-backends
24. Android Open Source Project, **Application Sandbox** — app UID isolation and seccomp-bpf — https://source.android.com/docs/security/app-sandbox
25. Android Open Source Project, **Security-Enhanced Linux in Android** — SELinux enforcement — https://source.android.com/docs/security/features/selinux
26. Android Open Source Project, **Implement Vulkan** — Android loader, proc-address dispatch and vendor driver loading — https://source.android.com/docs/core/graphics/implement-vulkan
27. Android Open Source Project, **Vulkan architecture** — runtime/driver/kernel boundary — https://source.android.com/docs/core/graphics/arch-vulkan
28. Android Open Source Project, **libjnigraphics.map.txt** — AImageDecoder exported symbols and API-introduction annotations — https://android.googlesource.com/platform/frameworks/base/+/refs/heads/main/native/graphics/jni/libjnigraphics.map.txt
29. Android NDK, **Using newer APIs** — symbol availability and dynamic/weak references — https://developer.android.com/ndk/guides/using-newer-apis
30. Android Open Source Project, **BufferQueue and Gralloc** — producer/consumer model, Binder handle passing and graphics-buffer ownership — https://source.android.com/docs/core/graphics/arch-bq-gralloc
31. Android NDK, **Android.mk** — https://developer.android.com/ndk/guides/android_mk
32. Android NDK, **Application.mk** — https://developer.android.com/ndk/guides/application_mk
33. Android Developers, **AAPT2** — https://developer.android.com/tools/aapt2
34. Android Developers, **zipalign** — https://developer.android.com/tools/zipalign
35. Android Developers, **apksigner** — https://developer.android.com/tools/apksigner

## 17. 本文件不宣稱的事項

- 不宣稱 Android native project 已建立或可 build。
- 不宣稱 Vulkan instance/device/surface/swapchain 已建立。
- 不宣稱某一 Android 12 AArch64 device 必然支援 Vulkan 1.1 或任何 optional extension。
- 不宣稱 GameActivity 已整合，或 APK wrapper 已最小化。
- 不宣稱 NEON / Vulkan / compute migration 已帶來任何 performance gain。
- 不宣稱 existing D3D11 HLSL 可直接當作 Vulkan shader module。
- 不宣稱 Android 畫面已達到 silk.html 或 Windows native output 的視覺一致性。


## 18. Cross-host ndk-build scripts and compile-time instrumentation

### 18.1 Host scripts and NDK build

- `scripts/check_android_env.sh` 支援 Linux x86_64 與 MSYS2 CLANG64；檢查 `NDK_ROOT`、`SILK_NDK_REVISION`、Android SDK Platform 31、精確 `SILK_BUILD_TOOLS_VERSION`、aapt2/zipalign/apksigner、JDK keytool 與 zip/unzip。
- Linux 直接執行 `$NDK_ROOT/ndk-build`；MSYS2 透過 PowerShell 執行 Windows NDK `ndk-build.cmd`。不要求 CMake、Ninja、Gradle 或 AGP。
- `Android.mk` 定義 `libsilk_android.so`；`Application.mk` 固定 arm64-v8a、android-31 與 `APP_STL := none`。
- `scripts/build.sh` 僅接受 `debug`、`release`、`clean`。Debug/Release 使用獨立 NDK object/library roots，之後透過 aapt2、zip、zipalign、apksigner 手動產生與檢查 APK。
- NativeActivity manifest + NDK android_native_app_glue 讓目前 skeleton 不需 Java source 或 DEX；只有在未來明確決定採用 GameActivity/AAR 或自訂 Java bridge 時，才增加必要的 Java/DEX/AAR packaging。是否需要 Gradle/AGP 依 dependency graph 決定，native compiler 仍由 ndk-build 控制。
- Release 必須提供 `SILK_RELEASE_KEYSTORE`、`SILK_RELEASE_KEY_ALIAS`、`SILK_RELEASE_STORE_PASSWORD`、`SILK_RELEASE_KEY_PASSWORD`；密碼只以 environment variables 傳給 apksigner，不寫進 repository。
- Debug key 只為本機開發自動產生於 ignored build directory，固定測試密碼不可用於正式發行。
- bash scripts/test_android_jobs.sh 是獨立的 host POSIX regression runner，覆蓋 Android jobs backend 的 range、failure barrier、concurrent caller 與 pool lifecycle。
- bash scripts/test_android_touch.sh 是獨立的 host C11 runner，編譯 math.c、camera.c、touch_gesture.c 與 touch fixture，覆蓋單指 orbit、雙指 Pan/Roll/Zoom、pointer identity 與 cancellation；core／jobs／touch 三個 runners 共用 `scripts/test_host_common.sh`。一般測試以 `CC` 選 compiler；`SILK_TEST_SANITIZERS=1` 以 Clang + compiler-rt 建置並執行 ASan／UBSan，`SILK_SANITIZER_CC` 可指定 Clang。MSYS2 使用 CLANG64 compiler-rt package 的 ASan import library、ASan dynamic DLL、MinGW ASan runtime-thunk archive 與 UBSan standalone archive；腳本會先檢查這些 runtime，並把 CLANG64 `bin` 加入執行期 PATH。這些是 POSIX host tests，不使用 NDK，不能證明 Bionic 或 Android target behavior。
- MSYS2 toolchain references: [Environments](https://www.msys2.org/docs/environments/) documents CLANG64 versus CLANG64 compiler/prefix separation; [mingw-w64-clang-x86_64-clang](https://packages.msys2.org/packages/mingw-w64-clang-x86_64-clang?repo=clang64) declares the matching compiler-rt dependency; [mingw-w64-clang-x86_64-compiler-rt](https://packages.msys2.org/packages/mingw-w64-clang-x86_64-compiler-rt?repo=clang64) lists the ASan DLL/import library, MinGW ASan runtime-thunk archive and UBSan standalone archive. Clang [AddressSanitizer](https://clang.llvm.org/docs/AddressSanitizer.html) and [UndefinedBehaviorSanitizer](https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html) documents define the sanitizer behavior and non-recovering UBSan flag.
- `SILK_BUILD_TESTS=1` 仍會明確中止；Android portable test targets 尚未建立，不能把 host jobs test、debug package 或 Windows log當成 Android regression PASS。

### 18.2 APK package stages

1. aapt2 compile/link 產生 resources 與 binary manifest 的 unsigned base APK。
2. zip 將未壓縮的 `lib/arm64-v8a/libsilk_android.so` 與 `android/assets/` 內的 runtime payload 加入 package；assets 保留相對路徑，`.gitkeep` 不入包。
3. zipalign 使用 `-P 16` 將未壓縮 `.so` 對齊 16 KiB page boundary，且必須在簽署前執行；之後以 `zipalign -c -P 16` 驗證。
4. apksigner 對 Debug／Release APK 簽署，再用 `apksigner verify` 驗證。
5. unzip 檢查 native entry path；llvm-readelf 保存主 ELF dynamic section。device install/launch 和 Android runtime 測試仍須獨立執行。

此手動 pipeline 以 NativeActivity/no-Dex skeleton 為前提；若新增 Java/Kotlin source，單靠 aapt2 不會產生 DEX，必須明確加入 d8/desugar dependency 或採用 Gradle packaging。不得將目前 APK pipeline 誤稱為通用 Java Android app builder。

### 18.3 Debug／Release compile-time contract

Android.mk 應只對 Debug target 加入 `-DSILK_DEBUG=1`；Release 加入 `-DSILK_DEBUG=0 -DNDEBUG`。Debug build 必須保留 CPU timing、GPU timestamp、frame/substep counters、diagnostic scopes 與必要 assertions；Release 必須在 preprocessing/compile stage 移除高頻 instrumentation，不可只在 runtime 將 profiler 關閉。

目前 `SILK_BUILD_TESTS` 僅以 build-time guard 拒絕未實作的 Android test build；獨立 host jobs harness 不會設定或解除此 guard。待 portable core 與 Android/Bionic test targets 真正完成後才允許 opt-in。測試程式碼與測量程式碼不是同一件事：tests 由 `SILK_BUILD_TESTS` 控制；production instrumentation 由 `SILK_DEBUG` 控制。

Windows `src/debug.h` 仍為 Windows-specific，且本輪未修改其 backend。為使 `skirt.c` 可進入 Android source graph，該檔在 `__ANDROID__` 或 `SILK_ANDROID_CORE_HOST_TEST` 下改用 `android_debug_scope.h`；Android Debug target 由 `android_debug_scope.c` 提供 logcat／monotonic timing，Release macros 為 no-op 並省略該 translation unit。這只隔離 skirt instrumentation，其他 shared diagnostics API 仍待後續處理。




### 18.4 CPU/GPU rendering performance instrumentation

This is a hard implementation gate, not optional follow-up work. The first source change that adds CPU frame preparation, GPU upload/command recording, or a Vulkan draw pass must include the corresponding Debug-only measurement in the same change set.

- CPU scopes: use SILK_DEBUG_CPU_BEGIN/END (or an equivalent platform-neutral scope API) around named scene/simulation, post-substep derived-data, upload preparation, command-recording and queue-submit stages. CPU duration for queue submission is not GPU execution time; fence wait, queue wait, present and frame pacing remain separate measurements.
- GPU scopes: use Vulkan timestamp queries around actual command-buffer passes. Query availability and timestamp support on the queue that executes the commands; require timestampValidBits > 0, check timestampComputeAndGraphics and the stage support relevant to the queue, and convert ticks using that physical device's timestampPeriod. Mask/subtract timestamps using the queue family's valid-bit width so counter wrap is handled.
- Query lifetime: allocate a bounded query ring per frame slot. Read a slot only after its submission fence signals; never busy-wait on query availability and never add vkQueueWaitIdle/vkDeviceWaitIdle to the steady-state frame path for profiling. Record unavailable, not zero, when the selected queue cannot provide the requested timestamp.
- Sampling overhead: the current android_debug_scope.c CPU adapter emits one logcat line per completed scope and has no bounded aggregation. Do not extend this per-scope logging pattern to frame-frequency scopes: first add bounded sample retention/aggregation and low-frequency summaries (including dropped samples), and ensure measurement output does not synchronously fsync each frame. Report p50/p95/p99 and distinguish cold startup, warm operation and thermal steady state.
- Release isolation: SILK_DEBUG=0 must preprocess away scope calls and omit GPU query-pool creation, timestamp commands, CPU sample storage and summary paths. Verify this at source/build level; a runtime-disabled profiler is not sufficient.
- Evidence: record commit/build hash, Debug flags, device/GPU/driver, queue family, valid bits, timestamp period, frame slot, sample count/dropped count and unsupported reason. CPU/GPU pass durations do not equal end-to-end frame time; keep frame interval, deadlines, queue/present waits, upload bytes, synchronization and thermal status separately.

At the time of this document update, the existing CPU macro adapter is Debug-only but logs each sample directly to logcat; there is no GPU timestamp profiler or complete render frame loop. These facts are not evidence of renderer profiling or a performance benchmark.

## 11. Debug-only Android system diagnostics

- `SILK_DEBUG=1` builds include `android_debug_log.c`; `SILK_DEBUG=0` builds omit that translation unit and compile out its call sites. The generated Debug manifest alone declares `MANAGE_EXTERNAL_STORAGE`; both Debug and Release link `-lvulkan` because the Android surface/swapchain smoke source is part of the common target.
- At startup, the Debug path checks `Environment.isExternalStorageManager()`. If access is absent, the NativeActivity opens the app-specific `ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION` Settings page with the current package URI. The user must explicitly enable “Allow access to manage all files”; this is special app access, not a normal runtime permission dialog.
- When all-files access is available, logger startup opens `/storage/emulated/0/debug.log` with `O_TRUNC` for the first logger session, or `ftruncate` for each subsequent NativeActivity session, writes Android build identity/version, kernel, CPU count/page size and selected `/proc/cpuinfo` fields, then flushes/fsyncs. It keeps the descriptor open and records lifecycle events during the process lifetime.
- The GPU probe uses the Vulkan loader to create a temporary Vulkan 1.0 instance and query physical-device names/types/vendor/device/API/driver versions, selected limits/features, memory heaps, queue families and `VK_KHR_swapchain`. It does not create an Android surface/swapchain, submit GPU work, or establish the project's Vulkan 1.1 renderer capability gate.
- JNI calls run on the native glue thread only after attaching it to the Activity's `JavaVM`; the implementation clears pending JNI exceptions and detaches only when it attached the thread itself.
- If the user denies access, Settings cannot be opened, the path is unavailable, or JNI/Vulkan probing fails, errors are reported through logcat; the logger does not silently write to another path.
- `APP_CMD_PAUSE`／`APP_CMD_STOP` record leaving the foreground/visible screen; `APP_CMD_DESTROY` and `ALOOPER_POLL_ERROR` record orderly/abnormal event-loop termination. Logger writes `SESSION_BEGIN` after the startup snapshot and writes `SESSION_END status=normal|abnormal` when the native event loop exits. If the process crashes or is killed before `SESSION_END`, all previously flushed events remain available; absence of the marker means no orderly finish was recorded, but cannot by itself distinguish a crash from an app that remains paused/backgrounded. Use Android tombstone/logcat for signal and stack details. Do not install custom fatal-signal handlers over Android debuggerd's handlers; AOSP registers handlers for SIGABRT/SIGBUS/SIGFPE/SIGILL/SIGSEGV and uses them to generate crash reports (https://android.googlesource.com/platform/system/core/+/master/debuggerd/include/debuggerd/handler.h; https://android.googlesource.com/platform/system/core/+/master/debuggerd/handler/debuggerd_handler.cpp).
- **Primary runtime evidence handoff:** after each device run, the user manually copies `/storage/emulated/0/debug.log` from the device and replaces repository `tests/debug.log` without editing it. Subsequent implementation/debug sessions must read and analyze that repository file first; `tests/compile.log` remains build/package evidence and is not a substitute.
- The assistant must never create, synthesize, clear or overwrite `tests/debug.log` on the user's behalf. Missing, empty, stale, truncated or malformed content is recorded as such and cannot be treated as a successful device test. A new run is only evidenced after the user supplies the newly collected file.
- Each new NativeActivity native session truncates the previous device log only after permission is confirmed. A pause/resume within the same Activity does not truncate. If a new session cannot confirm permission or complete truncation, logging is disabled for that session; check logcat and never treat the stale file as the current run.


## 19. Android Vulkan surface/swapchain smoke source

本節描述早期 clear/present bootstrap 的歷史設計，不再代表目前 renderer 的完整狀態；後續場景 draw、ABI、pipeline、HOSIERY 與 swapchain output contract 依 §22.11 起的增量章節為準。

- `src/renderer/vulkan/android_vulkan_smoke.c` is a renderer-owned, isolated platform smoke path; it does not read or modify SilkCoreApp/simulation state and does not include legacy D3D11 renderer code.
- Requires Vulkan loader/physical-device API >= 1.1, `VK_KHR_surface`, `VK_KHR_android_surface`, `VK_KHR_swapchain`, a graphics queue and a present-capable queue. Graphics and present families may differ; swapchain images use concurrent sharing in that case. No optional Vulkan 1.2/1.3 features are enabled.
- Creates an Android surface from an acquired `ANativeWindow`, queries surface capabilities/formats/present modes, requires color-attachment usage and FIFO present, clamps variable extent, creates swapchain image views, one clear-only render pass/framebuffers, one command buffer, acquire/render semaphores and a signaled fence.
- Submits exactly one clear/present operation per INIT_WINDOW or resize/configuration rebuild. It uses queue idle only in this one-shot smoke path to ensure the presentation wait has consumed the binary semaphore before teardown/reuse; this is not a steady-state frame loop design.
- OUT_OF_DATE/SUBOPTIMAL/SURFACE_LOST during acquire/present triggers at most one complete surface/device/swapchain rebuild. A second failure is reported and returned; device loss is not retried as a swapchain-only error. TERM_WINDOW/DESTROY tears down in reverse dependency order and releases the acquired ANativeWindow reference.
- This source has not yet been compiled by the current NDK build or run on an Android device. It is not evidence of target GPU compatibility, visual output, sustained rendering, full device-loss recovery, or final Vulkan renderer correctness.


## 20. Stocking/skirt drag backend 與 CPU frame loop integration

### 20.1 CoreApp ownership

- SilkCoreApp 新增 SilkStockingPatch、SilkStockingRisePatch、SilkStockingDrag、SilkSkirtDrag、active_drag_owner 與 90 Hz accumulator；所有 solver state 仍由單一 CoreApp thread 擁有。Android input state 只保存 captured pick、owner 與 pointer ID，不持有 patch/pin allocations。
- Stocking hit 依 body-local position.y 與既有 2.72 分界建立 ordinary leg patch 或 rise stitch patch；skirt hit 僅允許 SILK_RENDERER_PICK_SURFACE_SKIRT，由現有 skirt API 建立 weighted pins。Starting a new garment drag follows legacy parkPatch() ordering：先 park 已 release 的 hosiery patch，再建立另一種 owner，避免兩個 drag solver state 疊加。
- Stocking UP/CANCEL 釋放 target，但保留 patch 與 solver state 以完成 release settling；開始外裙 drag 時才 park 該 patch。外裙 UP/CANCEL 釋放 pins，之後 skirt solver 自行 settle。Waistband、hem-facing、body、skin、saddle、briefs 不會取得 drag backend。

### 20.2 Android pointer/lifecycle integration

- ACTION_DOWN 仍只做一次 nearest-hit pick；成功的 stocking/skirt owner 呼叫 silk_core_app_begin_drag，並保存該 pointer ID。MOVE 以 pointer ID 搜尋 event index，再呼叫 silk_core_app_update_drag_target；不可重新 pick。
- 原 drag pointer 的 POINTER_UP 會先 end drag，但 surface owner 仍 consume 後續事件直至 final UP/CANCEL；若第二指先加入，則依 §4.1 明確交接到 camera。handoff 成功後 camera pair 的 POINTER_UP 進入 IGNORE_UNTIL_UP，不提升剩餘手指。若 pointer 遺失、viewport invalid、tool type 不符合、end-drag failure 或 ACTION_CANCEL，依 adapter 的 failure/cancellation 路徑處理。
- Window init/resize/config/term、focus loss、pause/resume/stop/destroy 都取消 active drag；NativeActivity teardown 再停止 frame scheduling、釋放 Vulkan smoke、join jobs、destroy CoreApp。

### 20.3 Fixed-step frame driver and diagnostics

- AChoreographer_postFrameCallback64 以 display-vsync callback 驅動；CoreApp clamp display delta 至 0.055 s。每個 display frame 先執行 reflex／bilateral pose transaction；1/90 s fixed substep 依序清 skirt transient contact、更新 body swing/tension、stocking solve/contact deposit、skirt solve。所有 substeps 完成後更新 body transform，再 flush active hosiery derived data 與 dirty skirt render mesh。
- Pause/stop/focus loss/window loss reset accumulator，不追趕背景時間。Choreographer callback 不會假定螢幕 refresh 固定為 60 Hz。
- Debug build 使用有界 120-frame aggregation，低頻輸出 simulation/derived-data 平均與最大 CPU 時間及 substep 數；Release 以 SILK_DEBUG=0 compile out metrics。這不是 GPU profiling，也不包含 Vulkan pass timestamp，因目前沒有 scene submission。

### 20.4 Source/build/test integration

- stocking.c 先前直接 include Windows debug.h；現改為 Android／host-core-test macro 時 include android_debug_scope.h，Windows build 仍走原 debug.h。Rise threshold 移至 stocking.h 供 CoreApp 使用。
- Android.mk 與 scripts/test_android_core.sh 加入 stocking.c、body_pose.c；scripts/check_android_env.sh 檢查 pose source graph、CoreApp reflex/apply/swing/transform calls、input drag calls、Choreographer frame calls 與 host regression fixture。
- tests/android/android_core_app_test.c 增加 body swing held/release response、display-clock reflex、bilateral pose/collider application，以及普通 hosiery patch、target update、半步 accumulator、release settling、外裙 pins、patch parking、skirt solver、derived mesh flush 與 post-release settling fixtures。Fixtures 已寫入 source，但尚未執行，不能標示 PASS。

### 20.5 Verification boundary

- 本節 source 已接入 Android.mk、CoreApp host runner 與 NativeActivity adapter；保存的 `tests/compile.log` 已包含 `android_input.c`、`core_app.c`、`stocking.c`、`skirt.c` 等相關 source，`tests/debug.log` 亦有 CAMERA／STOCKING_DRAG／SKIRT_DRAG／BLOCKED owner events 與 DRAG_END。這些是已保存 snapshot 的 build/device smoke evidence，不等於本環境重新執行了 host regression、ASan／UBSan 或全套 drag correctness tests。
- 本節之後新增的 body-pose source 已出現在同一份 compile source list；最新 renderer inventory source 尚未出現在該 log。兩份 log 都未由本輪人工修改。
- Vulkan backend 仍只有既有 one-shot surface/swapchain clear/present smoke；CPU frame callback 沒有 draw/present。正常黑畫面仍是目前預期，實際衣料變形尚不可視覺驗收。


## 21. Bilateral body pose／reflex 與 CoreApp frame integration

### 21.1 Ownership and lifetime

- `SilkCoreApp` owns one `SilkBodyPose` and one `SilkBodySwing`. The pose owner is initialized from the completed `SilkSceneGeometry`; its bind/staging buffers are independently allocated. On teardown, destroy `SilkBodyPose` before destroying the scene whose geometry it updates.
- Initialization remains transactional: camera, scene and pose are built in a zeroed temporary aggregate. If pose allocation fails, release pose state and scene; after moving the aggregate, rebase only the scene's borrowed `skirt_simulation.rest_geometry` pointer. The pose state does not borrow the temporary aggregate address.
- `silk_core_app_validate` checks pose ownership/reflex readback and finite body-swing/animation-clock state. Do not call the full-scene validator on every display frame because it scans scene geometry.

### 21.2 Display-frame and fixed-step order

- The clamped display delta advances the visible animation clock and `silk_body_pose_advance_reflex`; stocking hold/tension and active patch side supply the legacy reflex input. A released stocking patch still participates in pose rebase while its reflex relaxes.
- `silk_body_pose_apply` runs before solver substeps. It transactionally updates both leg charts, skin/hosiery normals and bounds, rest wale, rise graph anchors/normals and radial collider rows; when an ordinary/rise patch is active it preserves current displacement and rebases its cached rest frame.
- Each 1/90 s substep updates `SilkBodySwing` from the held stocking target/tension before the stocking solver, contact deposit and skirt solver. A skirt drag does not become the stocking/body-swing owner.
- After all substeps, `silk_body_pose_evaluate_body_transform` publishes the swing/reflex/elapsed-time transform for subsequent picking and rendering. This matches the legacy source ordering: display-clock reflex before fixed physics, body transform after the accumulated fixed steps.
- These functions preserve the existing legacy animation heuristic; they do not constitute a calibrated body mechanics or hosiery constitutive model. `HOSIERY_PHYSICS_ROADMAP.md` remains the authority for future physical-model replacement.

### 21.3 Build and verification boundary

- `src/body_pose.c` is now included in Android.mk and the portable CoreApp host runner. The environment checker asserts both source inclusion and CoreApp integration calls.
- The new host fixtures cover fixed-step swing response/release decay and reflex-driven bilateral geometry/collider application. They have not been executed in this environment.
- The checked-in `tests/compile.log` source list does contain `body_pose.c` and the relevant CoreApp/input modules; it is Debug compile/package evidence for that saved source snapshot, but it does not include the later `renderer_scene.c` inventory module. `tests/debug.log` demonstrates CPU scene startup, Vulkan smoke/resize and input-owner events; it contains no dedicated body-pose/reflex/swing assertion or visible geometry output, and ends at `APP_CMD_STOP` without `SESSION_END`. Do not infer pose visual correctness or normal session completion from it. No Vulkan scene draw pass is added here; black-screen behavior remains expected.


## 22. Vulkan GLSL build 與第一版 scene ABI

### 22.1 Toolchain contract

- `scripts/build_vulkan_shaders.sh` uses the pinned NDK's `shader-tools/<host>/glslc` and `spirv-val`; host selection is Linux x86_64 or MSYS2 CLANG64. The installed NDK revision must exactly match `SILK_NDK_REVISION`.
- Compile `shaders/vulkan/scene.vert` and `scene.frag` with `--target-env=vulkan1.1`. The generated module is expected to be SPIR-V 1.3; the ABI checker rejects a different version. Each module is then validated by `spirv-val --target-env vulkan1.1`.
- Python reflection checks actual binary instructions/decorations, not only GLSL source text: entry-point execution models/name, stage locations and scalar/vector types, descriptor set/binding, Block structures, member offsets, ColMajor/MatrixStride, and push-constant offsets.
- The build-only `scene-abi-manifest.txt` records NDK/compiler/validator versions and SHA-256 hashes for source and SPIR-V. No compiler, validator, Python runtime or source GLSL is copied into the APK.
- `scripts/build.sh` places generated modules under `build/android/{debug,release}/shaders/`, then stages only `scene.vert.spv` and `scene.frag.spv` as APK assets. Existing curated assets with the same paths are rejected instead of overwritten.

### 22.2 C / GLSL ABI version 1 (historical baseline; vertex stream superseded by §22.15)

| Object | Host layout | GLSL/SPIR-V contract |
|---|---|---|
| `SilkVkSceneVertex` | 24 bytes; position[3] offset 0; normal[3] offset 12 | binding 0 stride 24; locations 0/1 are R32G32B32_SFLOAT at offsets 0/12 |
| `SilkVkFrameUniform` | 160 bytes; members at 0/64/128/144 | set 0 binding 0; std140; mat4, mat4, vec4, vec4; matrices column-major with MatrixStride 16 |
| `SilkVkMaterialPushConstants` | 32 bytes; vec4 members at 0/16 | fragment push-constant block; std430; two vec4 members |

- C layouts are enforced by C11 `_Static_assert` in `scene_abi.h` and compiled into the Android native target through `scene_abi.c`.
- Existing CPU scene data is SoA/non-interleaved. A future preparation stage must explicitly pack positions/normals into `SilkVkSceneVertex`; it must not cast or reinterpret borrowed CPU arrays as this struct.
- `silk_camera_build_orthographic_mvp` emits a row-major matrix for row-vector multiplication. `silk_vk_scene_frame_uniform_build` copies the 16 elements without reordering: when those bytes are interpreted as GLSL column-major storage, GLSL reads the mathematical transpose required for column-vector multiplication. Do not perform a second element-wise transpose. The portable regression compares both transforms on a non-symmetric sample point.
- The frame UBO's base/ring offset must satisfy queried `minUniformBufferOffsetAlignment`; the C struct's natural alignment does not establish Vulkan descriptor-offset alignment. Push-constant range must be checked against `maxPushConstantsSize` before pipeline creation.

### 22.3 Renderer boundary (historical ABI-probe snapshot; later draw integration supersedes this state)

The shader pair is a minimal directional-lit ABI probe with linear RGBA material input and one opacity multiplier. It is not the final HOSIERY optical/material shader, does not sample textures, and does not implement per-leg far/near ordering, back/front passes, shadowing, skin receiver behavior, transparent alpha blending or calibrated color management. Runtime source creates a frame descriptor-set layout, pipeline layout and one opaque ABI-probe graphics pipeline, and now owns an initialization-only host-visible combined vertex/index buffer snapshot. It still has no allocated descriptor set, buffer binding, dynamic per-frame geometry update, draw command or continuous scene render loop. The expected display therefore remains the existing one-shot clear-only Vulkan smoke.

### 22.4 Runtime SPIR-V module loading

- `src/renderer/vulkan/scene_shader_modules.c/.h` reads the two packaged assets with `AAssetManager_open`: `shaders/scene.vert.spv` and `shaders/scene.frag.spv`.
- The loader bounds each asset to 16 MiB, requires a byte count divisible by four, checks the SPIR-V magic, exact version 1.3, nonzero ID bound and zero schema word, then passes the aligned word buffer to `vkCreateShaderModule`. Full instruction and interface validation remains the build-time responsibility of `spirv-val` and `check_vulkan_shader_abi.py`; the runtime header check is not a substitute.
- The temporary vertex module is destroyed if fragment-module creation fails. On success the pair is transferred to the current Vulkan device owner in `android_vulkan_smoke.c` and destroyed before `vkDestroyDevice`; CPU asset buffers are freed immediately after the Vulkan calls. The `AAssetManager` itself remains owned by `ANativeActivity` and is not retained.
- Surface recreation passes the same activity asset manager through the bounded retry path. The current smoke rebuilds its device as well as surface resources, so the shader modules are reloaded for the replacement device.
- A successful `vkCreateShaderModule` establishes only that the module object was created. The current graphics-pipeline creation call is the first runtime step that asks the selected driver to link the vertex/fragment stages against the declared vertex ABI, descriptor/push-constant pipeline layout and swapchain render pass. A successful `vkCreateGraphicsPipelines` still does not prove descriptor-set allocation, buffer upload, command binding, draw execution or visual correctness.

This initialization-time pipeline step does not add frame preparation or command-recording hot-path work. The first future frame-preparation/draw change must add bounded Debug CPU scopes and a fence-protected GPU timestamp query ring in the same implementation chunk, as required by §18.4.


### 22.5 Initial ABI-v1 ABI-probe graphics pipeline (historical; current pipeline is described in §§22.11 and 22.15)

- `src/renderer/vulkan/scene_graphics_pipeline.c/.h` creates one `VkPipeline` from the runtime vertex/fragment modules, the v1 `VkPipelineLayout`, and the swapchain's single-color-attachment render pass.
- Before creation it queries physical-device limits for one vertex binding, two attributes, the 24-byte binding stride and normal attribute offset; it also queries `VK_FORMAT_R32G32B32_SFLOAT` and requires `VK_FORMAT_FEATURE_VERTEX_BUFFER_BIT`.
- Vertex binding 0 uses `sizeof(SilkVkSceneVertex)`; locations 0/1 use `R32G32B32_SFLOAT` at the C `offsetof` values for position/normal. The input assembler is triangle-list; rasterization is fill/no-cull; samples=1; depth test/write and blending are disabled because the current smoke render pass has no depth attachment and this is not the transparent material pipeline. Viewport and scissor are dynamic.
- The smoke owner creates this pipeline only after `silk_android_vulkan_create_swapchain()` has created the render pass. Teardown destroys it before the pipeline layout, shader modules and render pass. The bounded recreation path rebuilds it with the replacement device/render pass.
- Pipeline creation is initialization-time only. The current command buffer still records only `vkCmdBeginRenderPass` / `vkCmdEndRenderPass`; it does not bind this pipeline or issue `vkCmdDraw*`. No descriptor set or GPU geometry buffer exists yet, and the screen remains the dark clear color.
- The saved compile log includes both layout and graphics-pipeline source in its NDK compile list, but does not contain verbose per-translation-unit compiler commands. The saved device log's opening probe description conflicts with later surface/swapchain smoke-success events and has no explicit pipeline diagnostic; do not treat it as unambiguous pipeline-specific evidence. The newly added GPU geometry upload source is not present in either saved log. A fresh build and device log are required for the current source snapshot.


### 22.6 CPU scene geometry packing

src/renderer/vulkan/scene_geometry_pack.c/.h is the CPU-only bridge from the non-owning SilkRendererSceneGeometry inventory to the current Vulkan vertex ABI-v2. It does not include Vulkan headers and does not own or mutate the source scene.

- silk_vk_scene_pack_geometry() requires a validated 11-mesh inventory and a zero-initialized empty destination. It checks aggregate vertex counts against signed vertexOffset range, aggregate index counts against 32-bit draw limits, and allocation byte arithmetic before allocating one vertex array and one index array.
- Position and normal are copied explicitly, followed by UV. The 48-byte ABI-v2 auxiliary vec4 is zero-initialized for every vertex, then ABDOMEN_HEIGHT writes height_above_band to x and HOSIERY writes rest_wale to xyz plus stretch to w. No CPU stream is pointer-cast to the interleaved ABI.
- Per-mesh index values remain local to that mesh's vertex block. first_index selects its concatenated index range and vertex_offset selects its vertex base, matching Vulkan indexed-draw semantics. This preserves the source index values and winding while allowing one packed buffer pair.
- Each range preserves mesh role, material/layout key, counts, side, bounds and dynamic/transparent flags. The packer checks all consumed position/normal components for finiteness and every index against its own mesh vertex count. silk_vk_scene_validate_geometry() repeats the packed layout, contiguous-range, finite-data and local-index checks before publication.
- Construction uses a temporary owner. Allocation, source-data, index or final-validation failure frees temporary arrays and leaves the caller's empty destination unchanged. On success, the caller owns both arrays and must call silk_vk_scene_destroy_geometry(); destroy frees and zeroes the object.
- This is a point-in-time CPU snapshot, not a persistent alias. Rebuild the source inventory after any allocation-replacing operation and pack after CoreApp derived-data flush. Repack dynamic streams after the relevant simulation/pose update; never let a renderer consume a partially updated or stale snapshot.
- The portable core host fixture covers ABI-v2 component mapping (including UV and layout auxiliary fields), runtime ABI version query, contiguous range metadata, separate ownership, invalid local indices, non-finite consumed data, failure atomicity and destruction. Both Android.mk and scripts/test_android_core.sh compile scene_abi.c; passing tests or NDK compilation must be recorded only after actually running them.

No Vulkan buffer, allocation, descriptor set, upload, barrier, command submission, draw call or frame-loop integration is added in this section. Those remain separate resource/synchronization work and are not implied by a successful CPU packing test.

## 22.7 Vulkan bootstrap GPU geometry buffer

`src/renderer/vulkan/scene_gpu_geometry.c/.h` owns the combined ABI-v2
vertex/index buffer and per-mesh range table. The swapchain-independent
geometry owner is now instantiated once per `SilkVkFrameSlot`, not shared
between in-flight frames.

- Each slot buffer is created from a validated packed CPU snapshot. The owner
  checks size arithmetic, uses a compatible HOST_VISIBLE memory type, prefers
  HOST_COHERENT, maps the allocation once, and flushes the whole allocation
  after writes when memory is non-coherent.
- Vertex bytes begin at offset zero. The index byte offset is
  `vertex_count * sizeof(SilkVkSceneVertex)`; the 48-byte ABI-v2 vertex stride
  and 32-bit index type satisfy the current alignment contract. Mesh ranges
  retain local first-index and signed vertex-offset values.
- `silk_vk_scene_gpu_geometry_update()` checks the incoming snapshot against
  the existing vertex/index counts and per-mesh topology/layout keys before
  updating the slot-owned buffer. A topology change is rejected rather than
  overrunning or silently reallocating an in-flight buffer.
- The current frame path rebuilds the 11-mesh CPU inventory, packs it, updates
  the selected slot after its fence has completed, then destroys the temporary
  CPU pack. No CPU pointer survives the synchronous update.
- Per-frame success is not logged to logcat. Debug profiling aggregates the
  surrounding upload-preparation duration; Release has no per-frame log output.

### 22.8 Frame-slot and swapchain-image synchronization

`src/renderer/vulkan/scene_frame_slots.c/.h` continues to own exactly two
frame slots. Each slot owns a command pool/buffer, image-acquired semaphore
and initially signaled fence. Each swapchain image owns its render-finished
semaphore and a non-owning association to the fence of its last submission.

The steady-state order is:

1. Wait for the current slot fence; collect that slot's completed timestamp
   query results in Debug, if supported.
2. Acquire a swapchain image using that slot's acquire semaphore.
3. Wait for the acquired image's prior in-flight fence, if any.
4. Update only the current slot's geometry buffer and UBO.
5. Reset the completed slot command pool, record barriers/render pass/draws,
   then reset the slot fence immediately before queue submission.
6. Submit while waiting on the acquire semaphore and signal the acquired
   image's render-finished semaphore; associate the image with the slot fence.
7. Present while waiting on the image's semaphore, then advance the slot.

The steady-state frame function does not call `vkQueueWaitIdle` or
`vkDeviceWaitIdle`. The initial one-shot clear/present used during renderer
creation may retain its setup-time queue wait; teardown uses the device-idle
gate before destroying resources, except when the device is lost. Swapchain
recreation destroys the complete owner so image-indexed semaphore/fence
associations cannot outlive their swapchain or frame-slot fences.

### 22.9 CPU frame-uniform construction and matrix convention

`src/renderer/vulkan/scene_frame_uniform.c/.h` supplies the pure-C
`silk_vk_scene_frame_uniform_build()` function. It builds the 160-byte
`SilkVkFrameUniform` without Vulkan runtime headers or GPU ownership.

- The camera builder returns row-major bytes for row-vector multiplication.
  GLSL interprets the same bytes as column-major, yielding the mathematical
  transpose and the same point transform with a column vector. The builder
  intentionally does not transpose the bytes a second time.
- `body_model` encodes the current `SilkBodyTransform`: Z rotation followed
  by world-X translation. The CPU mesh inventory remains in its local body
  coordinate system; the shader applies this separate model transform.
- The builder validates pointers, aspect ratio, light vector, intensities and
  body transform before publishing its temporary result. Existing host
  fixtures compare CPU and GLSL matrix semantics and verify failure atomicity.
- During each frame, the renderer builds the uniform from the current camera
  and body transform, then updates only the current slot's mapped UBO after
  waiting for that slot fence. Non-coherent memory is flushed by the resource
  owner. A buffer memory barrier publishes host writes before vertex-shader
  and fragment-shader uniform reads.

### 22.10 Per-frame UBO and descriptor resource owner

`src/renderer/vulkan/scene_frame_resources.c/.h` allocates one independent
uniform buffer and descriptor set per frame slot. The two-set pool uses the
existing set-0 layout and binding 0; each descriptor covers exactly
`sizeof(SilkVkFrameUniform)` (160 bytes).

The frame function obtains the descriptor set for the selected slot and binds
it through the current pipeline layout before drawing. The slot UBO update is
performed only after its fence wait. Construction uses a temporary owner and
failure cleanup; teardown destroys the pool/buffers/mappings before the
descriptor-set layout and device.

### 22.11 Current renderer boundary: ordered transparent HOSIERY bootstrap

The NativeActivity Choreographer callback calls
`silk_android_vulkan_smoke_render_frame()` only after
`silk_core_app_advance_frame()` and
`silk_core_app_update_derived_data()` succeed.

- The swapchain owns one depth image/memory/view per swapchain image. The
  render pass and framebuffers bind color plus depth. The opaque bootstrap
  pipeline keeps depth test/write enabled with LESS_OR_EQUAL.
- ABI-v2 geometry keeps position/normal plus UV and layout auxiliary data in
  per-slot geometry buffers, with per-slot frame UBO/descriptor sets. The
  current vertex shader still consumes only position/normal locations 0/1;
  UV/auxiliary locations 2/3 are bound but not yet used in shader calculations.
  Host-write barriers publish vertex/index/uniform writes before draw.
- `silk_renderer_scene_hosiery_order()` consumes `SilkCamera.yaw_radians`,
  an explicit world-up yaw accumulator updated by `silk_camera_rotate()`.
  Pitch and roll do not modify it. This avoids reconstructing yaw from the
  camera forward vector, whose horizontal projection becomes singular at a
  pitch pole. The helper preserves the legacy
  `0.78 * sin(yaw) + 0.10 * cos(yaw) > 0` decision and the left/right
  near/far mapping. Host fixtures cover default yaw, quarter-turn, half-turn,
  roll invariance and near-vertical pitch.
- The opaque mesh loop skips transparent-flagged ranges. After opaque draws,
  each HOSIERY range is checked for role, material, side mapping and the
  `TRANSPARENT | DOUBLE_SIDED | DEPTH_WRITE_DISABLED` flags. The renderer
  records legs far-to-near, then draws each leg's back faces before front faces.
- The render viewport uses a negative height to flip framebuffer Y. The
  transparent pipelines therefore use `VK_FRONT_FACE_CLOCKWISE` so Vulkan's
  front/back classification still matches the mesh winding. The back-face
  pass culls front faces; the front-face pass culls back faces. Both enable
  source-alpha blending and depth testing with LESS_OR_EQUAL, while disabling
  depth writes.
  The fragment shader flips the interpolated normal on back-facing fragments
  when push-constant `parameters.y` enables the two-sided HOSIERY variant.
- Preview RGB retains the legacy dark HOSIERY value and
  `SILK_ANDROID_VULKAN_HOSIERY_PREVIEW_COVERAGE_PROXY` remains an explicitly
  uncalibrated 0.50. It is not inferred from 120D, denier, coverage, porosity,
  fiber diameter, fabric thickness or measured transmission.
- ABI-v2 carries UV and HOSIERY rest-wale/stretch as data, but the active shader
  still does not consume them. Knit/yarn textures, fiber response, measured
  transmission, HOSIERY-specific skin/yarn shadow pass and validated
  color-space path remain absent.
- Debug profiling owns four timestamp queries per frame slot (opaque begin/end,
  HOSIERY begin/end), collected only after the associated frame-slot fence.
  Bounded per-scope samples report p50/p95/p99; HOSIERY CPU command-record
  time is separately exposed through a SILK_DEBUG-only field.
- `vkCmdWriteTimestamp` is recorded inside the render-pass instance; the
  Vulkan Reference Page documents render-pass scope as Both:
  https://docs.vulkan.org/refpages/latest/refpages/source/vkCmdWriteTimestamp.html.
- Pipeline handles are renderer-owned. Partial two-pipeline creation rolls
  back the first handle; teardown destroys both transparent pipelines before
  the shared layout, shader modules and render pass. No steady-state
  queue/device idle wait was introduced.

This is a source-integrated transparent draw bootstrap, not final visual
acceptance. The saved pre-fix `tests/compile.log` includes the transparent
pipeline/frame source and APK packaging, but records that the HOSIERY pipeline
call passed `VkPhysicalDevice *` where `VkPhysicalDevice` was required. The
saved 55-line `tests/debug.log` ends after the surface is initialized; it has
no pipeline-creation, frame, draw or `SESSION_END` record. The call-site fix
and `-Werror=incompatible-pointer-types` guard are recorded in
`docs/android/WORK_STATUS.md` §44. This corrected source has not yet been
rebuilt or run on the device. Earlier user-reported skirt dragging and camera
controls remain historical tests, not evidence for the corrected renderer.
No host regressions, complete checker, Debug/Release rebuild, APK
repackaging/install, validation-layer run or new device render was executed
in this environment; current HEAD is not build-PASS or device-PASS.

### 22.12 NDK failure isolation and complete compiler-output retention

The previous Debug failure excerpt identified the Bash call site invoking
PowerShell/ndk-build and showed the last visible translation unit as
\`geometry.c\`, but it contained no Clang diagnostic or \`make: ***\` target
failure. The source evidence does not justify attributing the failure to
\`geometry.c\`: its current blob is identical to the source at the earlier
successful build snapshot, and that snapshot's \`tests/compile.log\` proceeds
from the \`geometry.c\` compile command to \`SharedLibrary\`.

- \`scripts/build.sh\` now defaults \`SILK_BUILD_JOBS\` to 1. An explicit positive
  integer still enables parallel builds. The selected value is validated
  before shader/NDK work and recorded as \`NDK_BUILD_JOBS\` in
  \`build/package/<mode>/build-config.txt\`. Serial default reduces simultaneous
  compiler memory pressure and makes the first failing translation unit
  unambiguous; it is a diagnostic/resource-safety policy, not proof that the
  previous failure was an out-of-memory condition.
- Both Linux \`ndk-build\` and the Windows PowerShell/\`ndk-build.cmd\` path now
  pipe combined stdout/stderr through \`tee\` into
  \`build/android/<mode>/ndk/ndk-build.log\`. The same output remains visible
  in the terminal. The wrapper captures \`PIPESTATUS\` before running another
  command and returns the NDK process's original exit status; a failed \`tee\`
  is also reported when the NDK command itself succeeded.
- \`Android.mk\` no longer repeats \`-std=c11 -Wall -Wextra -Wpedantic\` already
  supplied globally by \`Application.mk:APP_CFLAGS\`. The module-local flags
  retain \`SILK_BUILD_TESTS=0\` and the Debug/Release definitions. This removes
  duplicate command-line options without changing the selected language
  standard, warning set, or optimization policy.
- The NDK Debug command contains NDK's \`-O0\` followed later by
  \`APP_CONLYFLAGS: -O3\`; the later optimization option is the effective one.
  This ordering predates the reported failure and is intentional under the
  current build policy. It has not been changed as a speculative fix.
- \`scripts/check_android_env.sh\` now checks the serial default, build-config
  recording, retained NDK log, exit-status preservation, and single source of
  global C11/warning flags.
- The saved \`tests/compile.log\` was read in full and remains unchanged. Its
  earlier successful \`geometry.c\` compile does not prove that the new
  \`scene_frame_resources.c\` or the present working tree builds. The user's
  pasted excerpt omits the diagnostic needed to determine whether the observed
  failure was a geometry source error, a concurrently failing translation
  unit, or compiler resource exhaustion. The new serial/logging path is
  intended to preserve that decisive evidence on the next real build.

No NDK build, Bash execution, APK package, or device run was possible in this
environment. Therefore the build-system changes are source-reviewed but not
runtime-validated, and the actual compilation failure is not claimed resolved
until a full NDK rerun succeeds.


### 22.13 Descriptor-set allocation structure versus output parameter

The NDK compiler diagnostic at `scene_frame_resources.c:260` was caused by
assigning `allocation_info.pDescriptorSets`. That member does not exist in
`VkDescriptorSetAllocateInfo`. The Vulkan structure contains the allocation
inputs (`descriptorPool`, `descriptorSetCount`, and `pSetLayouts`); the
`VkDescriptorSet` handles are returned separately by the third parameter of
`vkAllocateDescriptorSets(device, &allocation_info, descriptor_sets)`.

The corrected implementation therefore keeps `allocation_info.pSetLayouts =
layouts` and removes the invalid member assignment. The existing
`descriptor_sets` local array remains the function's output parameter. After a
successful allocation, each returned handle is copied into the corresponding
frame-slot owner and used as `VkWriteDescriptorSet::dstSet`. No output handle is
read after an unsuccessful allocation.

The surrounding allocation contract was reviewed and remains unchanged:

- `layouts` contains one copy of the same live set-0 layout per frame slot;
  its count equals `descriptorSetCount`.
- The descriptor pool's `maxSets` and uniform-buffer descriptor capacity both
  equal `SILK_VK_FRAME_SLOT_COUNT`; each set layout declares one binding-0
  uniform-buffer descriptor.
- The third argument points to a local output array that remains alive for the
  duration of the call. The returned handles are copied into persistent slot
  ownership before the function returns.
- The resource constructor builds into a temporary owner. If buffer creation,
  memory allocation/mapping, pool creation, or descriptor allocation fails,
  the failure path destroys the pool (which owns its sets) and releases every
  partially constructed UBO resource. Normal teardown destroys the pool before
  the descriptor-set layout and destroys all Vulkan resources before the
  logical device.
- The checker now requires `pSetLayouts`, verifies that the output array is
  passed as the third function argument, and rejects the invalid struct-member
  assignment.

This correction does not add descriptor binding, UBO updates, command
recording, or draw calls. The renderer remains at the existing allocation-only
stage; the one-shot clear/present and expected black screen are unchanged.

Normative API references (Vulkan 1.0 core, retained by the project's Vulkan
1.1 baseline):

- `VkDescriptorSetAllocateInfo` structure definition and member descriptions:
  <https://docs.vulkan.org/refpages/latest/refpages/source/VkDescriptorSetAllocateInfo.html>
- `vkAllocateDescriptorSets` C signature and output-parameter description:
  <https://docs.vulkan.org/refpages/latest/refpages/source/vkAllocateDescriptorSets.html>



### 22.14 First depth-tested opaque scene draw and Debug profiling

The current bootstrap renderer connects the CPU scene to a Vulkan draw
submission. Its frame-slot ownership, depth resources, UBO descriptors,
dynamic geometry update, command recording and presentation are described in
§§22.7–22.11 above. The first opaque-draw milestone used ABI-v1 and skipped transparent HOSIERY.
That historical state was superseded by §22.11's ordered transparent HOSIERY
bootstrap and §22.15's ABI-v2 data path. Current draw integration includes
opaque ABI-v2 meshes plus the existing two-pass HOSIERY bootstrap; it remains
materially provisional and not final optical acceptance.

Debug profiling is part of this same frame integration:

- CPU uses bounded 120-frame sample arrays for fixed-step simulation, derived
  data, upload preparation, command recording, queue submission, fence waits,
  acquire and present. Each metric has an independent valid-sample count and
  periodic p50/p95/p99 aggregation; queue wait, acquire and present are not
  merged into a single duration.
- GPU uses two timestamp queries per frame slot. Creation checks the selected
  graphics queue's `timestampValidBits`, `timestampComputeAndGraphics` and
  `timestampPeriod`; elapsed ticks are masked for counter wraparound.
  Results are read only after the owning slot fence signals. Unavailable
  timestamp support is reported as unavailable, not as a zero-duration pass.
- The frame timing type, API parameter, CPU profiler state, query pools and
  timestamp commands are guarded by `SILK_DEBUG`. Release calls the same
  renderer without a timing object and compiles the profiling state/commands
  out.
- `scripts/check_android_env.sh` now checks depth attachment and pipeline
  state, per-frame UBO/geometry binding and indexed drawing, transparent-mesh
  exclusion, NativeActivity simulation-before-render order, timestamp
  capability gating, bounded percentile aggregation and absence of queue/device
  idle waits in the steady-state frame function.

No Bash checker, host regression, NDK Debug/Release build, APK packaging,
Vulkan validation-layer run or physical-device test has been executed for this
source snapshot in the current environment. Source inspection is not a
substitute for these validations. The previously saved build/debug logs are
historical evidence for earlier source revisions only.

### 22.15 Current Vulkan scene vertex ABI-v2

`src/renderer/vulkan/scene_abi.h` retains
`sizeof(SilkVkSceneVertex)=48` and static offsets 0/12/24/32 for
position/normal/UV/auxiliary. The full scene ABI is now version 3 because the
frame UBO has gained orthographic camera-forward direction. The std140 UBO is 176 bytes with
member offsets 0/64/128/144/160; material push constants remain 32 bytes.

| Pipeline location | C field | Format | Offset | Meaning |
|---|---|---|---:|---|
| 0 | position[3] | R32G32B32_SFLOAT | 0 | object-local position |
| 1 | normal[3] | R32G32B32_SFLOAT | 12 | object-local normal |
| 2 | uv[2] | R32G32_SFLOAT | 24 | scene UV; bound but not yet consumed by GLSL |
| 3 | auxiliary[4] | R32G32B32A32_SFLOAT | 32 | layout-specific extra stream |

Auxiliary interpretation follows the existing `vertex_layout`: ABDOMEN_HEIGHT
maps `height_above_band` to x; HOSIERY maps `rest_wale` to xyz and
`stretch` to w; all other layouts carry zero. The packer rejects non-finite
UV/height/rest-wale/stretch during construction and packed validation.

The vertex shader consumes locations 0, 1 and 3. It emits world normal and the
body-model-transformed rest-wale direction. Location 2 remains a bound vertex
attribute but is deliberately not part of active SPIR-V inputs until the
knit-footprint stage consumes UVs. The fragment shader receives only the
interpolated world normal/wale direction; no world-position varying is needed
because the camera projection is orthographic. The pipeline still binds all
four ABI-v2 vertex attributes.

The frame UBO adds `camera_forward[4]` at byte 160. The CPU builder validates and copies the normalized world-space camera-forward direction; the fragment shader uses its negation as the constant orthographic view direction. The CPU builder writes homogeneous w=0. The GLSL frame block
matches the 176-byte C std140 layout. The SPIR-V checker verifies five frame
members and offsets 0/64/128/144/160, active vertex inputs 0/1/3, and vertex to
fragment varying locations 1/2. Manifest schema and scene ABI version are 3.

Material push constants keep their 32-byte layout:
`parameters.x` is the opacity multiplier, `parameters.y` selects the HOSIERY/two-sided shading branch and back-face
normal correction, and `parameters.zw` are provisional wale/course roughness inputs
for HOSIERY. Opaque material retains its original Lambert path.

**Resource/performance impact:** vertex payload remains 48 bytes; the added
camera-forward vector costs 16 bytes per frame-slot UBO. No new descriptor, texture,
image, render pass, pipeline count or GPU resource owner is introduced. No
performance improvement is claimed.

### 22.16 Provisional Vulkan HOSIERY anisotropic dielectric shader

The Vulkan fragment shader now uses the ABI-v3 world normal and rest-wale
direction for a provisional anisotropic GGX dielectric reflection:

- The view vector is the negated normalized camera.forward direction. This is constant across the image, as required by the orthographic projection.
- The interpolated rest-wale vector is projected onto the fragment tangent
  plane. A deterministic fallback axis handles a degenerate projection.
- The course axis is the normalized cross product of the normal and wale axis.
- The NDF uses anisotropic GGX; the geometry term uses the height-correlated
  Smith form; Fresnel uses Schlick with `F0=(0.04,0.04,0.04)`.
- Wale/course roughness defaults are 0.34/0.48, passed through the existing
  material push constants. Both values and F0 are explicitly uncalibrated
  starting points, not measurements of the project's black 120D hosiery.
- Opaque meshes retain their previous Lambert shader path. HOSIERY still uses
  the same straight-alpha preview opacity, far-to-near leg order, back/front
  pipelines, two-sided normal correction and depth-write-disabled state.

This slice does not yet consume UV, stretch.w, loop/course periodic signals,
fiber/yarn microstructure, pore coverage, spectral absorption, transmission,
skin/yarn shadows or calibrated material measurements. The preview opacity is
not pore fraction or physical transmission. The new shader therefore improves
the reflection model structure but is not final material rendering.

**Recursive impact review:** the only C-side UBO producer is
`silk_vk_scene_frame_uniform_build`; its host fixture now checks the camera
position. Per-frame UBO allocation/range/update uses `sizeof(SilkVkFrameUniform)`,
so it follows the 176-byte size without hard-coded range changes. Descriptor
set count, per-frame ownership, fence lifetime, shader module loading and
pipeline count remain unchanged. The ABI reflection script and Android source
checker were updated together. The vertex layout and GPU geometry allocation
remain unchanged. The shader still outputs the same straight-alpha contract;
no blend/depth/cull state changed.

The new C/GLSL ABI-v3 and shader source have been committed but have not yet
been compiled by the pinned NDK `glslc`, checked by `spirv-val`, exercised by
the ABI reflection script, run through host regressions, packaged or tested on
the physical device in this environment. The successful Debug build and
device interaction evidence recorded in `WORK_STATUS.md` predate this ABI-v3
shader change and cannot validate it.


### 22.17 UV-based periodic HOSIERY footprint moments

The existing vertex ABI already carries a two-component UV at byte offset 24 and
the graphics pipeline already binds it at location 2. This slice activates that
input without changing `SilkVkSceneVertex`, its 48-byte stride, the 176-byte
frame UBO, the 32-byte material push constants, or C scene ABI version 3.

The vertex shader forwards the original stocking chart UV at varying location 3.
The fragment shader evaluates two independent periodic lanes only for the
HOSIERY material:

- Course/loop phase: `v * 660 + 0.24 * cos(2π * u * 242)`.
- Wale/rib phase: `u * 189 + 0.13 * cos(2π * v * 82)`.

Here `u` is the circumferential chart coordinate and `v` is the axial chart
coordinate. The axial direction is consistent with the existing rest-wale
construction from adjacent rows. The frequencies are provisional visual
priors taken from the audited legacy chart, not a physical inference from
120D, filament diameter, gauge, course density or measured yarn construction.

For each lane, the shader evaluates `fwidth(phase)` in fragment stage and
attenuates its first and second cosine harmonics with the existing documented
Gaussian footprint coefficient family (3.2 for the fundamental; 12.8 for the
second harmonic). It derives a low-order mean and non-negative variance proxy.
This is a compact analytic approximation for periodic signals; it is not an
exact integral of the legacy band/loop waveform or a measurement of actual
knit geometry.

The weighted mean makes a deliberately small base-colour adjustment. Each
lane's variance broadens its corresponding provisional roughness axis before
the existing anisotropic GGX distribution is evaluated. The NDF, Smith
geometry term, Schlick Fresnel, provisional F0, view vector, and back-face
normal correction remain structurally unchanged. The opacity output remains
the existing preview multiplier and is not reinterpreted as pore fraction or
physical transmission.

The derivative calls are inside the HOSIERY selector branch. That selector is
read from a per-draw push constant, so it is dynamically uniform for the
fragment invocations of that draw; the derivative operations remain in the
fragment shader. The shader-interface reflection checker now expects vertex
inputs 0/1/2/3, vertex outputs 1/2/3, and fragment inputs 1/2/3. Manifest
schema version is 4 to describe this interface revision; C scene ABI remains
version 3.

**Recursive impact review:** the C vertex struct and packer already copy UV;
the Vulkan vertex-input description already binds location 2 as
`R32G32_SFLOAT`; geometry generation, mesh topology, GPU vertex/index buffers,
descriptor sets, frame UBO, pipeline layout, material push constants,
transparent blending, depth-write-disabled HOSIERY pipelines, leg ordering,
per-frame fences, Debug CPU/GPU profiling, NativeActivity scheduling and
surface recreation are not changed. Opaque Lambert shading does not consume
the UV varying. No new descriptor, texture, image, render pass, draw call,
CPU frame-preparation work or resource owner is introduced.

The coefficients for UV phase, mean weighting, colour gain and roughness gain
are provisional visual controls. This is a first footprint-filtering step;
it does not implement yarn/fiber multi-scattering, pore coverage/transmission,
spectral absorption, yarn shadows, stretch-dependent optical response or
sample-calibrated material properties.

No NDK shader compilation, SPIR-V validation/reflection, host regression,
environment checker, APK build/package, validation-layer run or real-device
render was run in this execution environment. Those checks remain required for
this source snapshot.


### 22.18 Isolate project warning flags from NDK native_app_glue

The complete tests/compile.log has 282 lines and records NDK r30,
Windows/MSYS2 host, arm64-v8a, Android API 31 Debug. The native glue compile
command contains -Wall -Wextra -Wpedantic because those options were set in
global Application.mk:APP_CFLAGS.

The 26 diagnostics are warnings:
- 2 -Wstrict-prototypes: android_native_app_glue.h:342 and
  android_native_app_glue.c:164;
- 2 -Wunused-parameter: unused source parameters at source lines 181 and 194;
- 22 -Wformat-pedantic: NDK glue passes ANativeActivity *, ANativeWindow *,
  and AInputQueue * directly to %p in log messages.

The same log then reports 26 warnings generated, creates
libandroid_native_app_glue.a, links and installs libsilk_android.so, packages
the Debug APK, verifies ZIP alignment and verifies v3 signing. No compiler
error:, make target failure or failed ndk-build exit is recorded. The
warnings are real, but the user's characterization as compile errors is not
supported by the saved evidence.

Correction: remove global APP_CFLAGS and move -std=c11 -Wall -Wextra
-Wpedantic to silk_android's LOCAL_CFLAGS. Keep APP_CONLYFLAGS += -O3 global.
This retains the same language standard and warning policy for project C
sources while leaving imported NDK glue on NDK defaults. No NDK-owned source
is edited. The diagnostic pragma around the NDK header in android_entry.c
remains required for the app module's own strict-prototype warning policy.

Recursive impact: only compile-option scope changes. App source list,
module C standard/warnings, -Werror=incompatible-pointer-types, -O3,
Debug/Release defines, glue import/static linkage, -u ANativeActivity_onCreate,
link libraries, ABI, runtime, Vulkan, assets and APK packaging remain intact.
tests/compile.log and tests/debug.log remain untouched.

Verification boundary: source/configuration and checker text reviewed only.
No local MSYS2 CLANG64, pinned NDK or Android SDK is available here. Bash
syntax, environment checker, NDK Debug/Release and fresh compile log remain
unrun. Warning elimination is expected from the flag-scope correction but
not yet observed.

### 22.19 Forward the existing HOSIERY stretch cue to the fragment shader

The C-side data path already existed and was audited before this change:
`silk_stocking_update_derived_data` publishes the scalar on each stocking
mesh; `scene_geometry_pack.c` writes it to `SilkVkSceneVertex::auxiliary.w`
for HOSIERY vertices; the NativeActivity frame callback updates CPU
derived-data before rendering; and the Vulkan frame owner waits for the
selected frame-slot fence before rebuilding, packing and updating that slot's
mapped geometry snapshot. The 48-byte vertex stride and auxiliary offset 32
are unchanged.

The vertex shader now forwards `in_auxiliary.w` as a smooth scalar varying at
location 4. The fragment shader declares the matching location 4 float and
uses it only in the draw-uniform HOSIERY branch. It clamps the visual cue to
[0, 5] and computes
`0.55 * smoothstep(0.65, 1.8, visual_stretch)`; the periodic lane mean moves
from a 0.53 course / 0.47 wale blend toward the filtered wale/rib mean. This
matches the legacy `silk.html` `stretchedKnit` transition semantics but uses
the native shader's filtered periodic moments, not the old band function.

This scalar remains legacy-derived and uncalibrated. It is not a physical
strain/stress measurement, does not have a declared SI unit and must not be
used as a constitutive coefficient. The change affects only the small
base-colour periodic mean term. It does not change periodic variance inputs
to roughness, F0, lighting, opacity/alpha, blend state, depth test/write,
transparent ordering, two-sided passes or skin/shadow handling.

The shader interface manifest advances from schema 4 to schema 5 to record
vertex output/fragment input location 4 as a 32-bit float and identify its
source as `vertex-auxiliary.w`. The reflection checker explicitly checks
the scalar type; the environment checker checks both declarations, forwarding,
weighting expression and manifest. The scene ABI version remains 3 because
no C-visible layout changed.

Recursive impact review: no change to stocking solver ownership, CPU derived
data, renderer scene inventory, vertex packing, GPU buffer allocation/update,
frame-slot fences, descriptor/UBO resources, command recording, draw count,
pipeline state, lifecycle, touch/picking, build flags, APK assets or Vulkan
feature requirements. No new derivative or resource synchronization was
introduced. This is a source-only review; no compiler, SPIR-V, host fixture,
APK or device test was run after the edit.


## 22.20 Vulkan WSI sRGB output and transparent-blend format selection (2026-12-26)

### Surface-pair selection

silk_android_vulkan_choose_surface_format receives the selected VkPhysicalDevice and queried surface pairs. The accepted presentation colorspace is exactly VK_COLOR_SPACE_SRGB_NONLINEAR_KHR. Candidate priority is:

1. VK_FORMAT_B8G8R8A8_SRGB.
2. VK_FORMAT_R8G8B8A8_SRGB.

A candidate must appear as a compatible surface pair (or the sole historical VK_FORMAT_UNDEFINED wildcard described below). The renderer then calls vkGetPhysicalDeviceFormatProperties and checks optimalTilingFeatures for both VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT and VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT. It does not infer feature support from Android version, GPU vendor, surface format names or a previous device's result.

The VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT flag identifies a format feature for use as a framebuffer color attachment; VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT specifically identifies color-attachment blending support. The query uses optimalTilingFeatures because swapchain images use the platform's optimal tiling. The existing HOSIERY pipelines enable straight-alpha blending, so a format without the blend feature cannot be silently accepted.

### Legacy undefined sentinel

Vulkan-Docs issue #207 records the old ambiguity around a single VK_FORMAT_UNDEFINED surface-format result and notes that the specification was corrected in version 1.1.111. Current vkGetPhysicalDeviceSurfaceFormatsKHR reference text states that returned pSurfaceFormats must not contain VK_FORMAT_UNDEFINED. The source nevertheless handles the historical one-entry sentinel defensively for older implementations: only when it is the sole pair and its colorSpace is sRGB nonlinear may it act as an unspecified-format wildcard. The code still selects a concrete sRGB format and queries its color-attachment/blending features. It never maps that sentinel to UNORM.

### Blend and output semantics

VkSwapchainCreateInfoKHR::imageFormat receives the selected concrete sRGB format and imageColorSpace receives VK_COLOR_SPACE_SRGB_NONLINEAR_KHR. The renderer state retains both values; Debug logging prints the chosen format and colorspace after successful swapchain creation.

For an sRGB-encoded color attachment, Vulkan blending treats destination RGB values as sRGB-encoded, linearizes them before the blend operation, and converts the resulting RGB values back to nonlinear sRGB before writing the attachment. Alpha is not sRGB encoded and remains linear. This matters for the existing transparent HOSIERY source-over blend; a UNORM attachment paired with an sRGB presentation colorspace does not perform the format-driven attachment conversion.

This is an explicitly bounded output/blending baseline, not full color management. Source texture decode/profile handling, tone mapping, HDR, display calibration, physically calibrated fabric reflectance and transmission remain separate work.

### Failure and lifecycle behavior

If no advertised/legacy-wildcard candidate is both sRGB nonlinear and format-feature capable, selection logs a specific error and returns failure before swapchain images, views, render pass, framebuffers or dependent pipelines are created. The existing bounded renderer-initialization retry/failure path owns recovery. No new Vulkan extension, feature enable, allocation, synchronization primitive, queue operation or resource lifetime was introduced.

The selected surface format/colorSpace pair is fixed for one swapchain generation. Existing resize/configuration recreation repeats the query and selection; if the new surface reports a different supported pair, the corresponding render pass and pipelines are rebuilt by the existing teardown/recreate path.

### Verification boundary and official references

The previous parent logs validate the prior source snapshot, not this new selector. tests/compile.log records Vulkan 1.1 GLSL/SPIR-V 1.3 and schema-5 shader-interface reflection, NDK Debug build/link and APK audit; tests/debug.log records the Mali-G57 device session, renderer initialization, resize and input/lifecycle events ending in SESSION_END status=normal. Neither log records the selected swapchain format/colorSpace. The selector change still needs a fresh NDK build and device log; the saved artifacts must not be rewritten by source edits.

Normative/primary references:

- Khronos Vulkan Specification, vkGetPhysicalDeviceSurfaceFormatsKHR: https://docs.vulkan.org/refpages/latest/refpages/source/vkGetPhysicalDeviceSurfaceFormatsKHR.html
- Khronos Vulkan Specification, VkColorSpaceKHR: https://docs.vulkan.org/refpages/latest/refpages/source/VkColorSpaceKHR.html
- Khronos Vulkan Specification, Formats chapter (VkFormatProperties / color attachment format features): https://docs.vulkan.org/spec/latest/chapters/formats.html
- Khronos Vulkan Specification, Framebuffer chapter (sRGB conversion for blending): https://docs.vulkan.org/spec/latest/chapters/framebuffer.html
- KhronosGroup/Vulkan-Docs issue #207, "Can the supported formats of a surface be VK_FORMAT_UNDEFINED?" (opened by tomaka; specification-maintainer comment by oddhack, 2019-06-11): https://github.com/KhronosGroup/Vulkan-Docs/issues/207

## 22.21 Debug WSI output and NativeActivity teardown diagnostics (2026-12-26)

### Selected swapchain output in the app-owned log

`src/renderer/vulkan/android_vulkan_smoke.c` now has a small helper,
`silk_android_vulkan_log_output_contract`, compiled only when
`SILK_DEBUG` is enabled. After `vkCreateSwapchainKHR` succeeds and the
selected `VkFormat` / `VkColorSpaceKHR` values are stored in renderer state,
the helper formats the numeric pair and sends it through the existing
`silk_android_debug_log_event` path:

`SWAPCHAIN_OUTPUT_CONTRACT format=<enum> color_space=<enum>`

The existing Android logcat message remains unchanged. The app-owned file
entry is emitted once for each successful swapchain generation, including
the existing resize/configuration recreation path. It is not written every
frame. The enum values identify the Vulkan selection; interpretation must
still be checked against the source candidate order and Vulkan definitions.

### Ordered exit cleanup markers

`android_main` writes `EXIT_CLEANUP_BEGIN reason=...` after the event loop
has ended and before cleanup begins. It then records these Debug-only markers
after their corresponding existing cleanup call/block returns:

- `EXIT_CLEANUP_STAGE call_returned=vulkan_destroy`
- `EXIT_CLEANUP_STAGE returned=jobs_shutdown_block`
- `EXIT_CLEANUP_STAGE returned=core_destroy_block`

The pre-existing `silk_android_debug_log_finish(exit_reason)` remains after
all three stages and writes the final `SESSION_END` record. A missing marker
narrows the last observed cleanup boundary; it does not by itself prove a
deadlock, crash, or Vulkan driver failure. A returned marker also does not
assert every internal destroy/join operation succeeded: the existing
operation-level error logs remain authoritative for those results.

### Build and ownership impact

- The renderer includes `android_debug_log.h` and calls the logger only under
  `#if SILK_DEBUG`. `android/jni/Android.mk` already adds
  `android_debug_log.c` to the Debug target and omits it from Release.
  The Release renderer therefore acquires no debug-logger symbol dependency.
- `snprintf` uses a fixed-size local buffer and its return value is checked
  before logging. The logger retains its existing session-ready/null guard
  and file synchronization policy.
- The exit markers run on the existing NativeActivity main thread. They do
  not alter the event loop, exit reason, cleanup order, input cancellation,
  worker shutdown policy, Vulkan device-idle policy or logger finish order.
- No change is made to WSI candidate selection, Vulkan handles or resource
  owners, image layouts, queues, semaphores, fences, render passes, pipeline
  state, shader stages, scene ABI, frame UBO, geometry data, CPU simulation,
  touch/picking, assets, or Windows/D3D11 sources.
- `scripts/check_android_env.sh` checks the app-owned WSI logger and the
  presence/order of cleanup markers. These are source-contract checks only;
  they do not execute Bash, compile the app, or prove runtime behavior.

### Verification boundary

The saved 71-line `tests/compile.log` and 271-line
`tests/debug.log` predate this diagnostic patch. They provide evidence for
the preceding WSI source build/device session, but not this added logger code.
This environment has no target MSYS2 CLANG64/NDK/SDK checkout or connected
Android device, so the updated checker, host regressions, Debug/Release APKs
and device logger output have not been executed here. Preserve the saved test
logs until new build and device runs actually produce replacement evidence.

## 22.22 Debug build source provenance

### Build capture and dependency propagation

scripts/build.sh performs the following before Android environment validation:

1. Require git and obtain git rev-parse --verify 'HEAD^{commit}'; accept only a 40-character lowercase hexadecimal commit ID.
2. Read git status --porcelain --untracked-files=all; retain only clean or dirty, not the status output itself.
3. Write source_revision and source_tree_state into the per-variant build-config.txt.
4. Before invoking ndk-build, write silk_build_provenance.h under that variant's NDK_OUT/generated/ directory. The header contains the exact revision and clean|dirty state. Write to a temporary file, compare with the existing header, and atomically replace it only when contents differ; this avoids needlessly changing the dependency timestamp.
5. Android.mk adds $(NDK_OUT)/generated to LOCAL_C_INCLUDES. The Debug-only android_debug_log.c conditionally includes the generated header. Its compiler-generated dependency file should therefore record the header, so a changed revision/tree-state header causes that translation unit to rebuild during an incremental NDK build.

The logger retains unknown fallback macros when the header is absent, for direct/manual ndk-build invocations that bypass scripts/build.sh. Such invocations do not have reproducible Git provenance and must not be reported as equivalent to the scripted build. Release does not compile android_debug_log.c and has no runtime logger dependency.

### Device log contract

The Debug logger adds the following header fields:

- Build revision=<40-hex Git commit>
- Build tree state=clean|dirty|unknown

They are written by silk_android_debug_write_system_info before the existing SESSION_BEGIN event. No local diff, changed-path list, secret or credential is written. A dirty marker warns that the commit alone is insufficient to reproduce the exact source; it is not a substitute for preserving the user's working tree.

### Failure and test contract

A missing Git executable, unresolved HEAD, malformed commit ID, or failed git status aborts the build with a phase-specific error before compilation. The environment checker verifies header generation/replacement, include wiring, logger include and fallback macros. Static assertions cannot validate make/Clang dependency behavior: the next NDK incremental build must demonstrate that changing the generated header recompiles android_debug_log.c, and the device log must report the same revision/tree-state pair as build-config.txt and compile.log. Release build must also be checked to ensure the Debug-only source remains excluded.

This provenance correction does not alter NativeActivity lifecycle, event-loop teardown, Vulkan ownership/synchronization, scene ABI, GLSL/SPIR-V interfaces, CPU simulation, touch ownership, assets or renderer execution. The saved device/build logs from before the correction are not verification for it.

## 22.23 HOSIERY preview coverage／transmission parameter separation (2026-12-26)

### Current shader contract

The fragment push-constant layout remains two `vec4` members and 32 bytes:

- `parameters.x`: `preview_coverage_proxy` for HOSIERY, clamped to [0,1]; it remains the existing opacity multiplier for opaque materials.
- `parameters.y`: existing HOSIERY/two-sided shading selector; unchanged.
- `parameters.z/w`: existing provisional wale/course roughness; unchanged.
- `base_color.rgb`: existing linear HOSIERY tint.
- `base_color.a`: `yarn_transmission_preview_proxy` for HOSIERY; for opaque materials it remains the ordinary material alpha.

For HOSIERY only, the shader computes:

`alpha_preview = clamp(preview_coverage_proxy) * (1 - clamp(yarn_transmission_preview_proxy))`.

The opaque-material branch preserves its original `clamp(base_color.a) * clamp(parameters.x)` output; it does not consume the HOSIERY transmission/coverage interpretation. The back/front transparent pipeline variants, straight-alpha blend factors, per-leg far-to-near ordering, depth-write policy, descriptor layout, frame UBO, vertex ABI and render-pass order are unchanged.

### Default equivalence and limits

The current starting values are `preview_coverage_proxy=0.50` and `yarn_transmission_preview_proxy=0.0`. The previous alpha was `base_color.a(1.0) * preview_opacity(0.50) = 0.50`; the new expression is `0.50 * (1 - 0.0) = 0.50`. Thus this source change is intended to preserve the existing default compositing result; it does not claim a visual improvement.

Both values are rendering controls only. The coverage proxy is not measured fabric coverage or pore fraction; the transmission proxy is not measured spectral/angular transmittance, BTDF, yarn transparency or a physical constitutive parameter. The scalar source-alpha blend also does not model wavelength-dependent absorption, multiple scattering, yarn/skin shadows or separate reflected and transmitted radiance. Neither value is derived from 120D.

### ABI and validation

No push-constant field, offset, size, descriptor, vertex varying or C scene ABI version changes. The C/GLSL push-constant block remains 32 bytes and scene ABI remains v3. The generated shader-interface manifest advances to schema 6 to record the HOSIERY proxy semantics and unchanged opaque alpha rule; `scripts/check_android_env.sh` checks both paths.

The saved schema-5 build/device logs predate this source change. Static checker edits are not evidence of GLSL compilation, SPIR-V reflection, APK packaging or runtime correctness. A new Debug build and target-device run are still required before accepting this checkpoint.


## 22.24 Curvature-aware HOSIERY phase filtering and micro-normal response

The HOSIERY fragment path reuses the course/wale periodic signal as a small height-like shading cue. The vertex shader forwards `body_model * position` at location 5; the fragment shader combines the filtered periodic gradient with `dFdx/dFdy(world_position)` to perturb only the shading normal. Geometry, vertex positions and geometric normals remain unchanged.

### Phase footprint

Let (u=UV_x), (v=UV_y), (k_c=2\pi\cdot242), (k_w=2\pi\cdot82), (a_c=0.24), and (a_w=0.13):

- `course_phase = 660 v + a_c cos(k_c u)`
- `wale_phase = 189 u + a_w cos(k_w v)`

The screen-space phase gradients are evaluated analytically through the UV chain rule. For example, the course gradient is (g_c=660\nabla_s v-a_c k_c\sin(k_cu)\nabla_s u), where (
abla_s) denotes derivatives with respect to screen-pixel x/y. The wale gradient is defined analogously.

A purely local gradient can become small where the cosine term cancels the base derivative. The filter therefore adds a half-pixel curvature allowance to each gradient component. Under a locally affine UV chart, the course allowance for screen component (i\in\{x,y\}) is (b_{c,i}=\tfrac12 a_c k_c^2 |u_i|(|u_x|+|u_y|)); the wale allowance substitutes (a_w,k_w,v_i). Each component is then bounded by the smaller of (|g_i|+b_i) and the global amplitude bound (|g_{base,i}|+a k|UV_i|). The final footprint is the Euclidean norm of the two bounded screen components. This preserves a valid component bound under the local-affine assumption while avoiding the previous unconditional L1 sum, which can over-filter diagonal footprints.

This is not exact pixel integration and does not bound perspective-induced variation of the UV derivatives across a primitive; those effects still require target-device visual validation. The attenuation is held fixed while differentiating the filtered signal; no derivative is taken of the footprint itself.

The periodic fundamental and second harmonic use a Gaussian prefilter with `sigma=0.5` screen pixels. Its transfer factor is `exp(-2π² sigma² footprint²)`, hence the source constant `4.9348022`; the second harmonic uses four times that exponent.

### Bounded micro-normal

The cotangent construction still guards near-zero projected area and non-finite slope length. The previous `0.0014` / `0.0035` gain pair was copied from the legacy `silk.html` patterned-yarn branch, where the input is a sampled `openCoverage` yarn texture. The project's fixed plain-black HOSIERY uses the unpatterned periodic signal instead; those inputs are not equivalent, so the coefficients are not treated as a justified transfer. The explicit controls remain `SILK_HOSIERY_MICRO_HEIGHT_SCALE=0.00035` model-space units and `SILK_HOSIERY_MICRO_SLOPE_LIMIT=0.20`. Both are uncalibrated visual controls, not yarn relief, fiber diameter, a material constant or a value derived from 120D.

### Two-sided normal orientation

Construct the cotangent micro-normal from the original interpolated geometric normal for both rasterized face orientations. Only after `normalize(normal - micro_slope)` is complete, negate the entire `shading_normal` when `!gl_FrontFacing`. Do not negate the geometric normal before the cotangent construction: under `normal -> -normal`, `across`, `along` and `area` each change sign, so the `sign(area)`-corrected cotangent slope itself is unchanged. Flipping only the base normal therefore produces `normalize(-normal - micro_slope)`, whereas the back-face equivalent of the front result is `-normalize(normal - micro_slope)` (equivalently `normalize(-normal + micro_slope)`). The shader now face-forwards the complete perturbed normal before dielectric lighting. This changes shading only; it does not alter mesh winding, geometric normals, culling, the two face passes or their ordering.

Only the HOSIERY shading normal changes. Periodic phase frequencies, base color, anisotropic GGX/Smith/Schlick inputs, F0, roughness defaults, preview coverage/transmission alpha, straight-alpha blend, per-leg far/near order, back/front passes and depth policy remain unchanged. The location-5 varying remains a shared shader interface and may be interpolated for opaque draws; Mali-G57 cost is still to be measured. C/GLSL ABI remains scene ABI v3, 48-byte vertex, 176-byte frame UBO and 32-byte push constants; the shader-interface manifest remains schema 7.



## 22.25 Deformed wale tangent for anisotropic HOSIERY lighting

The leg chart uses u = UV.x across columns and v = UV.y along rows. The stocking mesh generator writes UV.y from row_index / LEG_GRID_ROWS; it constructs each rest_wale vector from the difference between adjacent row positions. The packed Vulkan vertex carries that rest-space vector through the existing auxiliary stream and location-2 varying. It is therefore a rest-pose material direction, not a direction advected by the current stocking deformation.

For screen derivatives, write P_x = dP/dx_s, P_y = dP/dy_s, u_x = du/dx_s, u_y = du/dy_s, v_x = dv/dx_s, and v_y = dv/dy_s. Locally,

P_x = P_u u_x + P_v v_x, and P_y = P_u u_y + P_v v_y.

Consequently,

u_x P_y - u_y P_x = (u_x v_y - u_y v_x) P_v.

The fragment shader multiplies this vector by the sign of the UV screen-Jacobian determinant, projects it onto the interpolated geometric tangent plane, and normalizes it. When the determinant or projected vector is non-finite or too small, it keeps in_world_wale as a fallback; the existing BRDF then projects and normalizes that fallback against the final shading normal. This is the same screen-derivative construction used by the legacy silk.html HOSIERY shader and shaders/hosiery.hlsl, but now the Android Vulkan BRDF receives the current deformed chart direction rather than always receiving the rest-pose direction.

This only changes the anisotropic GGX/Smith tangent frame where the screen-space UV Jacobian is valid. The course axis remains cross(shading_normal, tangent_wale). Phase functions, footprint/filtering, micro-normal scale and limit, F0, roughness inputs, base color, alpha proxies, geometry, simulation, and lighting intensities are unchanged. No new varying, vertex attribute, descriptor, resource, C ABI field, UBO field, push constant or shader-manifest entry is introduced; the existing world-position and UV derivatives are reused. The derivative inversion is a local chart reconstruction, not exact pixel integration; it is explicitly guarded near degenerate UV projections and requires target-device verification after deformation.
 

### 22.26 HOSIERY debug5 knit-detail visual review (2026-12-26)

The current close/middle/far device captures show sufficiently fine knit-scale detail for a soft hosiery appearance at close and middle framing. The far capture suppresses the finest pattern while retaining broad leg shading. Direct-light glints are considered separately from microstructure because the captures face the light source.

No shader change is justified by these images: keep `SILK_HOSIERY_MICRO_HEIGHT_SCALE=0.00035`, `SILK_HOSIERY_MICRO_SLOPE_LIMIT=0.20`, the existing UV phase frequencies, Gaussian footprint filter, anisotropic GGX/Smith/Schlick response and roughness inputs. The current periodic signal represents knit-scale relief, not explicit individual-filament geometry or fiber multiple-scattering. Do not add another arbitrary high-frequency layer merely to make the close crop busier.

Evidence is qualitative only. `ref/ashy_black_tights.jpg` has a fine, low-contrast surface grain, but its scale and illumination are not calibrated against the device captures. No micro-height, yarn diameter, fiber diameter, roughness, F0, coverage or transmission value is inferred. Retain the current rendering until a matched pose/stretch/camera/light/exposure comparison demonstrates a specific defect or material measurements justify a new model.


## 22.27 Bounded Android AImageDecoder CPU image decode (2026-12-26)

The Android target now contains a narrow static-image decode owner:

- `src/platform/android/android_image_decode.h` declares the result, explicit decode limits and CPU image metadata. `src/platform/android/android_image_decode.c` implements `silk_android_image_decode_asset` and `silk_android_image_release`.
- The caller owns and opens the `AAsset`; the decoder helper does not resolve a path or bypass the manifest/runtime-asset inventory. It checks encoded asset length before creating the decoder, rejects animated assets, validates dimensions against caller limits, explicitly chooses RGBA_8888, queries the decoder's minimum stride and overflow-checks the total CPU allocation against the caller's byte limit.
- The output preserves the decoder's default `ADataSpace` (including `ADATASPACE_UNKNOWN`), does not request color conversion, records source alpha presence and requests unpremultiplied/straight-alpha pixels. The requested `ANDROID_BITMAP_FORMAT_RGBA_8888` maps in the inspected AOSP ImageDecoder implementation to Skia `kN32_SkColorType`; the resulting memory byte order is platform-configured (RGBA or BGRA), not normalized by this helper. The caller owns the decoded pixels after success and releases them through `silk_android_image_release`. On failure, temporary memory and the decoder are released and the output object is not published.
- `android/jni/Android.mk` now compiles the module and links public NDK `libjnigraphics.so` via `-ljnigraphics`; the project minimum API 31 is above the AImageDecoder API 30 availability floor. `scripts/check_android_env.sh` schema 4 checks the source/header, Android.mk source/link entries and the core decode/ownership contracts.

Recursive impact review: this is an additive Android platform module. It does not modify portable core state, Windows `src/resources.c`/WIC, C scene ABI, vertex/frame/push-constant layouts, Vulkan descriptors/pipelines, shader sources/manifest, simulation, input, lifecycle or the shader-to-APK build graph. The new public shared-library dependency must appear in the next APK ELF/DT_NEEDED audit; `scripts/build.sh` already delegates the native source/link list to `Android.mk`, so it needs no source change. `Application.mk`, the asset-staging algorithm and tests are unchanged. No texture file was added; AImageDecoder output is not uploaded to Vulkan yet.

Verification boundary: source and dependency wiring were reviewed through GitHub read-back only. Per the user request, no environment checker, compiler, host test, APK build/package, install or device test was run. The saved compile/debug logs predate this source change and cannot validate the new API calls or `libjnigraphics.so` dependency.

## 22.28 Static Vulkan RGBA8 image upload source slice (2026-12-26)

The Android Vulkan backend now has an independent, unique `SilkVkSceneTexture` owner in `src/renderer/vulkan/scene_texture_upload.c/.h`; callers must not shallow-copy the handle owner. It accepts caller-owned four-channel 8-bit RGBA or BGRA pixels with an explicit matching UNORM or sRGB format, verifies format/image usage support, stages row-strided CPU pixels into a tightly packed host-visible buffer, and records a one-time copy into a one-mip optimal image. The recorded barriers transition the image from undefined to transfer destination and then to shader-read-only layout; the final dependency targets fragment-shader reads. A dedicated transient command pool/fence keeps this initialization path separate from the frame-slot command pools.

The helper is synchronous on the supplied graphics queue and does not add queue-family ownership transfer. It prefers coherent staging memory and device-local image memory, flushes non-coherent staging memory, and exposes an explicit cleanup owner. A failed fence wait is not treated as proof that work completed: queue-idle recovery is attempted, and when completion still cannot be established the output retains pending GPU objects for retry through `silk_vk_scene_texture_destroy`. No per-frame upload is introduced.

The implementation does not guess color space from decoder dataspace, convert pixels, generate mipmaps, create sampler/descriptors, register a runtime asset, or bind a material. No texture payload or call site exists; therefore no visible scene behavior changes. `Android.mk` compiles the new source, and `scripts/check_android_env.sh` is advanced to schema 5 with source/build-graph/format/copy/layout/synchronization/cleanup assertions. The saved compile log uses schema 4 and predates this source; it cannot validate this uploader. No checker, NDK build, host tests, APK audit, image decode/upload or device test was run in this round.

Official API references (Vulkan Documentation Project / Khronos Vulkan Specification): [VkFormatFeatureFlagBits](https://docs.vulkan.org/refpages/latest/refpages/source/VkFormatFeatureFlagBits.html), [vkGetPhysicalDeviceImageFormatProperties](https://docs.vulkan.org/refpages/latest/refpages/source/vkGetPhysicalDeviceImageFormatProperties.html), [Copy Commands](https://docs.vulkan.org/spec/latest/chapters/copies.html), [Synchronization and Cache Control](https://docs.vulkan.org/spec/latest/chapters/synchronization.html), and [vkWaitForFences](https://docs.vulkan.org/refpages/latest/refpages/source/vkWaitForFences.html).


## 22.29 Debug-only Vulkan texture upload execution smoke (2026-12-26)

`src/renderer/vulkan/android_vulkan_smoke.c` now includes a Debug-only `silk_android_vulkan_texture_upload_smoke` diagnostic. After `vkCreateDevice` and graphics queue selection complete, and before scene geometry uploads, it submits a 2×2 `VK_FORMAT_R8G8B8A8_UNORM` image through the real `silk_vk_scene_texture_create` API. The static fixture is 20 bytes: two 8-byte RGBA rows with a 4-byte padding gap after the first row (`row_stride_bytes=12`). This exercises the helper’s row-stride repack path rather than assuming tightly packed CPU pixels.

The helper’s synchronous submission runs on the renderer graphics queue during NativeActivity initialization, before the frame loop can use that queue concurrently. After fence completion, the smoke checks that a non-null image view and `VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL` were returned, then immediately calls `silk_vk_scene_texture_destroy`. No descriptor, sampler, shader sampling, GPU readback or draw is created; the fixture cannot affect the rendered scene. The diagnostic is optional: unsupported format, allocation or upload failure is logged and does not by itself fail the existing renderer startup.

Ownership failure is not discarded. If creation/destruction returns an object that still owns a Vulkan device handle, it is moved into `SilkAndroidVulkanSmoke.pending_texture_upload`. Renderer teardown tries to resolve/destroy this owner after the device-idle attempt and before `vkDestroyDevice`; if cleanup still fails, teardown returns early with the device and its dependencies retained. A subsequent create attempt checks that old device/instance/window state was actually released and refuses to overwrite it. The pending owner remains Debug-only because only the diagnostic creates it.

`tests/debug.log` receives one of `TEXTURE_UPLOAD_SMOKE status=success`, `status=failed ...`, `status=blocked ...`, and pending-cleanup events. These are uploader lifecycle events, not proof of texel sampling or visible output. The saved parent `tests/compile.log` at revision `a6a23595d0d4d3ef7804e8ea397db3a05bead1e3` includes compilation/linking of `scene_texture_upload.c`, but predates this new smoke caller; the saved parent `tests/debug.log` has no such event. A fresh schema-6 Debug build and device run are still required to establish that this caller compiles and executes.

Recursive impact: only Debug Vulkan initialization/teardown diagnostics and static source preflight are changed. Release compiles no smoke caller/state; no additional per-frame work, queue operation, image asset, file I/O, Android permission, shader/descriptor/scene ABI change, frame-loop change, simulation/input change, Windows/D3D11 change or screenshot requirement is introduced. Phase 4 remains open.

## 22.30 NDK incremental build provenance dependency correction (2026-12-26)

The latest supplied build log reports source revision 2abb8ce22a45e3cbe21d6a3e5500303a907c84aa, while the latest device log's embedded logger header reports a6a23595d0d4d3ef7804e8ea397db3a05bead1e3. The same device log contains two successful Debug texture-upload smoke events. Because the build output lists only android_vulkan_smoke.c as newly compiled before relinking, the stale revision is consistent with the logger object not being rebuilt after the old CFLAGS macro values changed. This does not invalidate the recorded smoke events, but it prevents trusting the device header as a source fingerprint.

The build now materializes a per-variant generated header before ndk-build, and the Debug logger includes it through the generated include directory. Unchanged contents preserve the existing timestamp; changed revision/tree-state contents replace the header so the compiler's generated dependency should rebuild the logger object. Manual ndk-build retains an explicit unknown fallback. The source checker advances to schema 7 and statically checks the contract.

Recursive impact: this changes only build metadata propagation and Debug logging compilation dependencies. It does not change Android runtime APIs, public shared-library linkage, APK payload, Release compilation path, C/GLSL ABI, shader source/SPIR-V, Vulkan objects, descriptor/pipeline layouts, frame loop, simulation, input, lifecycle, Windows/D3D11 target or visible rendering. The generated header lives under the per-variant NDK output tree and is not an APK asset.

Verification boundary: the current saved compile/device logs predate this correction. GitHub source read-back does not prove the NDK make dependency file includes the generated header. A fresh incremental build must show android_debug_log.c recompilation when the header changes, and the resulting device log must match the same revision/tree-state pair. No such build/device test was run in this work.


## 22.31 Debug-only AAsset decode-to-Vulkan upload execution smoke (2026-12-26)

`src/renderer/vulkan/android_vulkan_smoke.c` now contains `silk_android_vulkan_texture_asset_upload_smoke`, compiled and invoked only under `SILK_DEBUG`. This entry supersedes the earlier log-status descriptions in §§22.29–22.30: the currently saved logs are from source revision `fb7dc7894443451045466d9b8f5661713bb538d6`, not the older revisions described at those checkpoints. It uses the Activity-owned `AAssetManager` supplied to `silk_android_vulkan_smoke_create` and opens one fixed source-controlled diagnostic path, `textures/rgba8_upload_probe.png`. This is a narrow initialization probe, not a general asset manager or dynamic manifest implementation.

The 74-byte PNG is 2×2, 8-bit RGB (no alpha channel or embedded profile chunks) with four known pixel values: red, green, black and white. The source checker parses PNG chunks, verifies CRCs and inflates the exact scanline bytes. The smoke passes explicit decode limits (4096 encoded bytes, 2×2 maximum dimensions, 64 decoded bytes), then validates dimensions, opaque source alpha, the helper's straight-alpha output flag, minimum RGBA row stride, allocation extent and both decoded rows. It does not assume the decoder's row stride equals eight bytes.

The caller owns `AAsset`: it closes the asset after `silk_android_image_decode_asset` returns and also has a cleanup close for early exit. The decoded `SilkAndroidDecodedImage` remains caller-owned. Its metadata is captured for diagnostics, the source uses the decoder's actual row stride, and `silk_android_image_release` runs only after `silk_vk_scene_texture_create` returns. That upload helper is synchronous on the renderer graphics queue. The diagnostic explicitly chooses `VK_FORMAT_R8G8B8A8_UNORM` as a raw byte-test format; it logs but does not infer or convert the decoder's `ADataSpace`.

After upload, the smoke requires a non-null device/view and `VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL`, then destroys the temporary `SilkVkSceneTexture` immediately. It adds no sampler, descriptor, shader sampling, readback, material bind or draw. A decode/open/format/upload failure is logged as `TEXTURE_ASSET_UPLOAD_SMOKE status=failed` and does not block existing renderer startup. If upload cleanup cannot establish completion, the same Debug `pending_texture_upload` owner is retained so teardown can retry before `vkDestroyDevice`; a subsequent smoke refuses to replace a pending owner.

`scripts/build.sh` omits this exact probe file from Release asset staging; the native function and its image-decoder include are also Debug-only. `scripts/check_android_env.sh` advances to schema 8 and checks fixture structure/content, staging exclusion, Debug guard, decode bounds, AAsset close, CPU release, pixel check, explicit UNORM upload, temporary texture cleanup, pending-owner retention, no sampler/descriptor/draw calls, and device-create → in-memory smoke → AAsset smoke → geometry-upload order. `android/jni/Android.mk` is unchanged because `android_image_decode.c` and `scene_texture_upload.c` were already in its source list.

Recursive impact: no changes to portable core, Windows/WIC/D3D11 assets, scene geometry, CPU simulation, pointer ownership, camera/gesture routing, frame loop, lifecycle, renderer draw passes, C/GLSL ABI, SPIR-V or shader assets. The Debug-only image is never sampled or drawn and cannot affect rendered pixels. Release APK staging excludes the file.

Verification boundary: source and documents are updated, but no checker execution, compiler, NDK build, APK asset/signature/ELF audit, install or device test was run after this change. The currently saved logs (compile: 102 lines; device: 217 lines) match source revision `fb7dc7894443451045466d9b8f5661713bb538d6` and record four successes of the older in-memory `TEXTURE_UPLOAD_SMOKE` only. They predate this asset-backed path. Do not claim `TEXTURE_ASSET_UPLOAD_SMOKE` success until a new Debug APK and device log show it. Phase 4 remains open.


## 22.32 AImageDecoder N32 channel-order-aware diagnostic upload (2026-12-26)

The saved Debug build/device evidence was examined before modifying the new asset-backed smoke:

- tests/compile.log has 78 lines and records source revision 19e7d6dd30ed77e426971f1d0fad6e47f5b35b14, checker schema 8, SPIR-V ABI validation, NDK native compile/link, Debug APK packaging, v3 signing, APK alignment and APK/ELF audit success.
- tests/debug.log has 279 lines and embeds the same source revision. It records two successful in-memory TEXTURE_UPLOAD_SMOKE events and two TEXTURE_ASSET_UPLOAD_SMOKE failures at decoded-pixel-values; both have decode=0, decoder=0 and upload_attempted=0. Thus the asset decoder returned success and the earlier dimensions/alpha/stride checks passed, while the old exact RGBA byte comparison failed. The logged vk=-3 is the preinitialized result because upload was not attempted; it is not a Vulkan API failure. The device log has no SESSION_END, so normal session completion is not established.

The fixed-RGBA byte assumption was not justified. The inspected AOSP ImageDecoder implementation maps ANDROID_BITMAP_FORMAT_RGBA_8888 to Skia kN32_SkColorType; Skia defines kN32 as a native 32-bit color type whose channel byte order may be BGRA or RGBA depending on build configuration. The public Android bitmap enum's component description does not establish the exact host-memory byte order for this caller.

The Debug asset smoke now compares the complete 2×2 red/green/black/white fixture against both expected RGBA and BGRA byte layouts. Exactly one match selects VK_FORMAT_R8G8B8A8_UNORM or VK_FORMAT_B8G8R8A8_UNORM. A non-match or ambiguous match remains a failure; the first decoded pixel bytes are copied into local storage and included in the failure event before decoded memory is released. The smoke selects a byte-layout-compatible Vulkan format and does not swizzle pixels or infer/convert color space.

The uploader's accepted format set is expanded symmetrically to R8G8B8A8/B8G8R8A8 in UNORM/SRGB variants. Vulkan's format reference defines B8G8R8A8 as B in byte 0, G in byte 1, R in byte 2 and A in byte 3, matching the BGRA fixture comparison. The existing physical-device format-feature and image-format-property queries remain authoritative for actual device support. The public decoder and uploader headers now state the N32 byte-order and consumer-format contracts. scripts/check_android_env.sh advances to schema 9 and asserts both fixture layouts, the unique classifier, matching UNORM selections, unknown-byte diagnostics and the uploader's BGRA format acceptance.

Recursive impact: only the Debug asset smoke, static texture uploader accepted-format list and their API comments/checker changed. AImageDecoder allocation and error cleanup, AAsset close timing, CPU pixel ownership, Vulkan staging/copy/barriers/fence/pending-cleanup lifecycle, Android.mk, APK Release exclusion, runtime shader assets, C/GLSL ABI, SPIR-V, renderer passes, per-frame work, simulation, input, NativeActivity lifecycle and Windows/WIC/D3D11 code remain unchanged. The temporary diagnostic image is still never sampled, bound, read back or drawn.

Verification boundary: the patch was applied through GitHub source operations and read-back only. No schema-9 checker, host regression, NDK compile/link, APK audit, install or physical-device test has been run after this change. The previous logs describe the earlier fixed-RGBA source snapshot and cannot validate the correction. Phase 4 remains open.

References:
- Android Developers, Bitmap — Android NDK: https://developer.android.com/ndk/reference/group/bitmap
- Android Open Source Project, native/graphics/jni/imagedecoder.cpp: https://android.googlesource.com/platform/frameworks/base/+/adb9ce4ffe87c91cd0cc35ac1d30bc17ce316661/native/graphics/jni/imagedecoder.cpp
- Skia, SkColorType.h: https://android.googlesource.com/platform/external/skia/+/5f5b6196c31388392f62f99d20eaf1f7a83c9a17/include/core/SkColorType.h
- Khronos Vulkan Documentation Project, Formats: https://docs.vulkan.org/spec/latest/chapters/formats.html


## 22.33 AAsset smoke fixture-byte correction and checker cross-validation (2026-12-26)

The latest saved `tests/compile.log` (79 lines) and `tests/debug.log` (229 lines) identify source revision `b61a64cacaa68fb785a5f5ac1acbd6819da0770a`. The Debug build completed schema-9 preflight, NDK compile/link, APK packaging, alignment, v3 signing and APK/ELF audit. The device log records four `TEXTURE_ASSET_UPLOAD_SMOKE` failures at `decoded-pixel-values`; each decoder result is success, but `upload_attempted=0`. The log records `pixel0=ff0000ff`. It has no `SESSION_END`, so no conclusion is drawn about complete Activity shutdown.

A byte-level review of the 74-byte PNG and the checker inflated scanlines established the actual four RGB texels as red, green, black and white. The C smoke's RGBA and BGRA fixtures had mistakenly encoded the third texel as blue. This mismatch makes both complete-row comparisons fail regardless of the N32 channel-order branch; it is not evidence of a Vulkan upload error. The first-pixel diagnostic corresponds to the RGBA representation of the red texel, but the smoke did not report a successful whole-fixture classification.

The source arrays are corrected to red/green/black/white in both RGBA and BGRA memory layouts. `scripts/check_android_env.sh` advances from schema 9 to 10: in addition to PNG signature, chunk CRC, IHDR and exact inflated-scanline checks, its embedded Python now parses the two C arrays and derives both expected layouts from those same PNG pixels. Thus changing the asset or either expected array independently causes preflight failure.

Recursive impact: only the Debug smoke's expected diagnostic bytes, the static Android preflight, and the current-state documentation change. AImageDecoder's output contract and ownership, AAsset closure, decoded CPU lifetime, uploader formats and feature queries, staging/copy/barriers/fence/pending-owner cleanup, Android.mk, Release exclusion, shader/SPIR-V, scene ABI, draw pipeline, frame loop, simulation, input, lifecycle and Windows/WIC/D3D11 code remain unchanged. The diagnostic remains Debug-only, creates no sampler/descriptor, samples/readbacks no pixels and issues no draw; it cannot change visible output.

Verification boundary: GitHub source read-back confirms the source arrays and checker edit. No schema-10 checker, Bash syntax check, host regression, NDK build, APK audit, install or physical-device test was run after this correction. The schema-9 build log and its four failed device events predate this change. Phase 4 remains open.


## 22.34 AAsset-to-Vulkan upload smoke device success (2026-12-26)

The latest supplied `tests/compile.log` (78 lines) and `tests/debug.log` (429 lines) both identify source revision `134eebb12b730ae1beeea6195fc7ea92ed62992e`. The build log records checker schema 10, SPIR-V 1.3 ABI validation, NDK r30/API 31/arm64-v8a native compile/link, Debug APK packaging, ZIP alignment, v3 signing and APK/ELF audit success.

The device log identifies Xiaomi 22041219NY, Android 12/API 31, Mali-G57 MC2 and Vulkan 1.1.177. It contains two successful in-memory padded-row upload events and two successful `TEXTURE_ASSET_UPLOAD_SMOKE` events. The asset path reports `channel_order=rgba`, `row_stride=8`, extent 2×2 and Vulkan format 37. The selected swapchain output is logged twice as format 43 / color space 0. The log also contains renderer/swapchain initialization and resize recreation, HOSIERY and SKIRT drag events, and two-finger camera takeover events.

This establishes the Debug diagnostic path through AAsset open, bounded AImageDecoder decode, full fixture pixel-layout classification, synchronous Vulkan image upload, image-view/layout validation and temporary texture cleanup for the observed RGBA path on this device. It does not establish the BGRA device path, Release packaging, a production asset manifest, sampler/descriptor binding, shader sampling, readback, material draw, color management, shadows or calibrated optical behavior. The 2×2 red/green/black/white image remains a synthetic diagnostic fixture, not a hosiery texture.

The device log ends after `EXIT_CLEANUP_STAGE returned=jobs_shutdown_block`; it has no subsequent core-destroy marker or `SESSION_END`. The user reports closing the app with Enter and the taskbar swipe. Preserve the log as supplied; absence of `SESSION_END` alone does not establish a crash, force-stop, LMK event or complete teardown.

No source code or runtime behavior is changed by this evidence update. The next Phase 4 implementation must add the production texture/material path in separately reviewable ownership and ABI slices; it must not reuse the diagnostic PNG as product material or infer physical parameters from it.
