# Android 12 / AArch64 移植計畫

文件職責：定義 native-armv8-dev 的 Android 平台目標、系統架構、移植範圍、侵略式最佳化策略、實作先後與驗收閘門。本文是規畫，不代表所列模組已實作或通過測試。

- 目標 branch：native-armv8-dev
- 起始 branch：native-d3d11-stable-0.0
- 起始 commit：cb28dc3794276cbf51f3bd3097770eae7a1afab1
- 平台：Android 12 / API 31 / arm64-v8a / AArch64
- Graphics API：Vulkan 1.1 minimum；所有 device capability 均需 runtime query
- Shader：Vulkan GLSL → SPIR-V（build-time compilation）
- 主要語言：C11；Android platform adapter 以 NDK native API 實作
- 詳細資料契約：docs/android/IMPLEMENT_DETAIL.md
- 當前實際狀態：docs/android/WORK_STATUS.md

## 1. 目的與驗收定義

把目前以純 C 模擬核心、Windows/D3D11 renderer 與 silk.html 場景參考構成的專案，移植至 Android 12 AArch64 裝置。預期成果不是包一層 WebView 或把 Windows executable 包進 APK，而是以 NDK 建置原生 ARM64 shared library，使用 Android native lifecycle/input/assets API，並以 Vulkan 重建 GPU backend。

「以本專案的效果為目標」必須拆成不同驗收軌道，不可互相冒充：

1. **Scene／geometry：**保留指定的 body、legs、pelvic saddle、briefs、120D black hosiery、預設 skirt、wool/pile、hem/waist support 及各自必要的幾何、UV、normal、seam、collision proxy。以 silk.html、現有 native source 與固定的 camera/light/pose 作 scene reference。
2. **Interaction：**保留 nearest-visible-surface picking、絲襪普通 patch／rise patch drag、外裙局部 drag、camera orbit/pan/zoom 的語意。Android touch 的手勢映射可不同於滑鼠，但狀態 owner、遮擋、取消、拖拉與回復的可觀測結果必須明確。
3. **Mechanical correctness：**保留並逐步提升 target model 的數值正確性、contact、seam continuity、release recovery 與穩定性。HTML solver trajectory 只屬 legacy behavior reference，不能當成真實材料真值。
4. **Optical／appearance：**在固定照明、background、camera、pose、伸長、screen resolution、color space 與 texture set 下，比較 skin／hosiery／wool 的 coverage、transmission、reflection、yarn relief、shadow、transparency sorting 與 minification。120D 不可直接推導真實 opacity/porosity。
   `ref/` 內的褲襪物理模擬論文（PDF）與真實褲襪圖片（PNG/JPG）可在任何階段依需求查閱，作為模型假設、材質／針織結構及渲染擬真的研究或視覺參考；論文結果須核對樣本與實驗條件，照片在缺少受控拍攝／量測資訊時只作定性參照。
5. **Numerical consistency：**fixed-step、有限值、geometry invariant、collision containment、serial/parallel 結果、CPU solver reference 與 GPU-derived rendering data 必須可重現。
6. **Android lifecycle：**pause/resume、window/surface create/destroy/resize、focus loss、orientation/config changes、low memory、process recreation 與 Vulkan device/surface loss 不得使資源重用、input owner 或時間累積失去一致性。
7. **Performance／power：**在指定 Android 12 device、SoC、GPU、driver、refresh rate、畫質、輸入 trajectory 和 thermal condition 下量測 end-to-end CPU/GPU frame time、simulation substeps、upload/sync、memory 與長時間表現。不能以單個 shader/kernel 更快、平均 FPS 或「改用 Vulkan」直接宣稱成功。
8. **Packaging：**目前手動封裝 APK 只包含 manifest／必要 Activity glue、單一主要 ARM64 native library，以及必要 SPIR-V 與 texture/data assets；runtime payload 以 `android/assets/{shaders,textures,data}/` 為來源並映射到 APK `assets/`。不得攜帶 Windows EXE、DXBC、D3D runtime、MinGW runtime 或不使用的資產。applicationId、ABI、min/target SDK 與 version 由 `android/package.properties` 管理，並由 build checker 與 Manifest／Application.mk 交叉驗證。

完成定義是 Android 實機上具備指定互動、畫面與持續效能，且所有平台／數值／視覺測試通過；成功編譯或出現一個畫面不等於移植完成。

## 2. 權威來源與衝突處理

來源優先序：

1. 使用者固定的 scope、Android 12/AArch64 目標、盡量減少 APK wrapper、侵略式最佳化與視覺目標。
2. docs/android/HOSIERY_PHYSICS_ROADMAP.md、docs/android/HOSIERY_DENIER_AND_RENDERING.md：材料物理與光學模型、量測與校準邊界。
3. 本 branch 起始 source 的實際行為與資料契約：src/、shaders/、textures/、tests/。
4. silk.html 與 docs/android/legacy/SILK_REF.md：預設場景、幾何、legacy solver/shader、相機、picking、互動及時間順序的可追溯 reference；不是新物理模型的權威。
5. Android NDK、Android 12 CDD、GameActivity、Bionic/linker、Binder、Android security、Vulkan、Khronos SPIR-V 與相關 Android 官方文件：作為 app-facing API／ABI／security boundary 依據。官方文件描述 API 能力，不替代本專案實際 ELF／APK audit 與實機測試。
6. 本文件定義系統架構與順序；IMPLEMENT_DETAIL.md 定義函式、owner、錯誤處理、同步與驗收契約；WORK_STATUS.md 是本 branch 當前狀態摘要。

每個偏離 Windows/native baseline 的修改，都必須標示為「Android 平台差異」、「Vulkan backend 差異」、「效能最佳化」、「視覺模型改進」或「物理模型改進」，說明可觀測效果、資料 owner、回歸測試與風險。不得把 API 不同誤稱為功能差異，也不得以功能相同宣稱數值相同。

### 2.1 Vulkan version 的事實界線

Android 12 CDD §7.1.4.2 對具 screen/video output 的裝置列出 Vulkan 1.1 的 SHOULD 支援要求，而不是沒有條件的 MUST。Android 版本與 arm64-v8a ABI 本身不能證明個別裝置的 Vulkan version、extensions、features 或 limits。

因此：

- Vulkan 1.1 是本專案擬定的最低 renderer API baseline。
- App 啟動時必須列舉 loader、physical devices、device API version、extensions、features、queue families、surface formats/present modes 與必要 formats。
- Manifest feature declaration 可用於安裝條件篩選，但 runtime query 仍是最後的能力判斷。
- 不支援最低需求時，必須輸出可定位診斷並停止 renderer initialization；不能偷偷切換到 Vulkan 1.0，也不能假稱 Vulkan feature 可用。
- 若日後希望支援 Vulkan 1.0 或 OpenGL ES fallback，須另立明確的 renderer capability tier、shader build target、視覺差異和驗收矩陣；本規畫不預設雙 backend。

## 3. 固定 scope 與相容性界線

### 3.1 必須保留的內容

- 預設人體與腿部、skin、pelvic saddle、briefs、stockings、rise bridge、預設短裙、skirt hull、hem／waist support。
- 單色黑色 120D HOSIERY、固定 elastic 65、預設 skirt style；不得由 120D 單獨推算真實透光率、孔隙率、纖維直徑或 knit density。
- HOSIERY ordinary leg patch 與 rise patch 的 picking、drag、stretch、contact、release settling／recovery。
- 外裙可抓取區的獨立 drag state；waistband／hem-facing 不可抓取；skirt drag 不得與 hosiery patch owner 或 solver state 共用。
- 左鍵以外的 Android touch 操作要明確定義；保留 camera yaw/pitch、camera-plane pan、anchor zoom 的數學行為。
- 透明絲襪 per-leg far/near 排序與 each-leg back/front two-sided passes、alpha blending、depth test、disable depth write、skin/yarn shadow、sRGB/color-space 正確處理。
- 每 frame 的 display pre-step、固定時間 simulation、post-substep derived-data update 與 render 的順序。
- 原有不用於目標的 wardrobe/tearing/hole/fray/menu/music 等排除項不因 Android 移植被帶回。

### 3.2 明確不做

- WebView 內嵌 silk.html 作為正式 renderer。
- 將 HTML/JavaScript/Three.js runtime 一同打包，然後只包一層 native shell。
- Unity、Unreal 或第三方完整 engine 替代本專案 C core。
- 以 Java/Kotlin 重寫 geometry、solver、render command、材質或 texture pipeline。
- 使用只有單一廠商／單一 SoC 才有的 GPU feature，卻沒有 runtime detection 和 fallback/拒絕策略。
- 無證據地增加 thread 數、使用 GPU compute、提高 render resolution、過度 precompute 或固定 affinity。
- 把 partial GPU simulation + per-frame/per-particle readback 當作 GPU migration。
- 以沒有實機 evidence 的 benchmark 或模擬器結果宣稱完成性能、光學或熱穩定驗收。

## 4. Android platform baseline

### 4.1 ABI、API 與 toolchain

- Android app minSdkVersion=31；Android 12 是最低執行平台。
- ndk-build 以 Application.mk 固定 APP_ABI=arm64-v8a、APP_PLATFORM=android-31；NDK Clang 使用 NDK sysroot 對應 API 31。
- ABI 文件標示 arm64-v8a 為 AArch64、Armv8.0 instruction-set baseline。預設只依賴這個 baseline；NEON/Advanced SIMD 可作基線優化候選，但其他 optional ISA 需 runtime feature detection 和分派。
- 使用 NDK Clang、Bionic、C11。不得使用 Windows MinGW、MSVC、Win32 CRT 或 D3D import library。
- ndk-build + Android.mk/Application.mk 是 native build path；scripts 直接調用 NDK driver。APK skeleton 以 SDK Build-Tools command line 封裝；不建立 Gradle/AGP/CMake/Ninja dependency。NDK revision 與 Build-Tools version 在 build 時由環境變數精確 pin；shader compiler 於 GLSL source 加入後再 pin。
- compileSdk、minSdk、targetSdk 是不同設定；本次只先固定測試最低平台/API 31，target/compile 設定依實際 release policy 確定。
- 不設全域 -mcpu=native；不能讓編譯器把非 Armv8.0 feature 當成所有目標裝置必備。對特定 SoC 的 microarchitecture tuning 用獨立測量和 runtime dispatch。

### 4.2 Activity／APK wrapper 決策

目前採用 **NativeActivity + NDK android_native_app_glue**，不啟動 GameActivity migration。理由與官方文件的完整比較見 `docs/android/ACTIVITY_DECISION.md`：現有 app scope 沒有 Android overlay UI、Jetpack 或 text input 需求，NativeActivity 可沿用 framework Activity 與 NDK native glue，維持 no-Java/no-Dex 手動 packaging。此為目前 scope 下的暫行工程決策，不宣稱 NativeActivity 普遍優於 GameActivity；只有新增明確 UI/text-input 需求，或實測發現 input/lifecycle 問題時才重新評估。

- Manifest 宣告 Android framework 的 `android.app.NativeActivity`，透過 `android.app.lib_name=silk_android` 載入單一 `libsilk_android.so`。
- Native entry 使用 NDK `android_native_app_glue`，由 `android_main(struct android_app *)` 接收 lifecycle/window command；glue source 由 NDK 的 ndk-build module import 靜態編入主 shared library。Pinned NDK r30 的 glue module 以 `-u ANativeActivity_onCreate` 保留 NativeActivity entry，因此 app 不呼叫 deprecated `app_dummy()`；NDK header 的舊式 declaration warning 僅在該 header include scope 局部抑制。
- NativeActivity 是 Android framework Activity；`android_native_app_glue` 是 NDK 提供的 native helper，不等於沒有 manifest、Activity 或 framework package。
- 初始 skeleton 設 `android:hasCode="false"`，不包含 Java/Kotlin component，因此不需要 javac、d8 或 DEX packaging。
- NativeActivity 已由 Choreographer frame callback 驅動 CPU fixed-step／derived-data，再呼叫 Vulkan frame renderer；renderer 會在對應 frame-slot fence 完成後更新動態 geometry snapshot，執行 depth-tested opaque indexed draw 與 per-leg far/near、back/front transparent HOSIERY draws。保存的 NDK/APK log 與裝置 log 證明其前一 source revision 的 shader build/package 與已記錄 runtime 事件；本輪新增的 stretch varying 尚未 build 或上機。Orientation/config、完整 surface/device-loss recovery、validation-layer 與受控視覺驗收仍待完成。
- NativeActivity／GameActivity 的官方文件比較已記錄於 `docs/android/ACTIVITY_DECISION.md`；仍須完成 NativeActivity lifecycle/input 的實機驗證。不得把目前暫行選擇描述成性能或 latency 優勢。

APK 仍必須包含 manifest、必要 resources、ARM64 native library 與 assets。手動封裝不代表 APK 可省略 Android package metadata；若後續需要 GameActivity/AAR、Java framework bridge、AAB、複雜 resource processing 或 Play release tooling，才重新評估是否引入 Gradle/AGP，而不是預先把它們當作 NDK build dependency。

### 4.3 Android lifecycle 與 window

- Android window 是 ANativeWindow；surface 透過 Android Vulkan surface extension 建立 VkSurfaceKHR。
- Window created/resized/terminated 都是明確 state transition。Surface teardown 時銷毀 swapchain 與其 dependent objects；不可繼續 present 到已失效的 window。
- Pause/background/stop 時取消所有 input owners、停止持續 render、停止累積隱藏時間；resume 時重新取樣 clock，依 window/surface 狀態重建必要資源。
- Vulkan device 可在 window teardown 後保留；surface/swapchain 資源不可無效重用。Device loss 要完整 recreate device-level resources。
- 不得在 callback/command handler 內阻塞地等待大量 GPU work；每個 callback 僅更新 state 或排入可安全執行的工作。


### 4.4 APK → public system library → IPC／kernel 的介面追蹤

本節盤點的是 **本專案預定使用的 APK 系統介面及其間接邊界**，不是列舉 Android 全部 SDK／system service。Android 沒有一個可涵蓋所有 APK 行為的「核心 system .so」；每個 API 的 implementation path 依介面而異，且 OEM／device image 可替換 HAL 與 driver。

**啟動與連結鏈：**

APK／Manifest → Package Manager 安裝、解析 ABI 與權限 → Android framework 啟動 `android.app.NativeActivity` → framework NativeActivity bridge → NDK `android_native_app_glue` → `libsilk_android.so` → Android dynamic linker（AArch64：linker64）依 ELF DT_NEEDED 與 app linker namespace 解析 NDK public libraries。NativeActivity 的 framework bridge 不需由 app 再打包一份；native glue 則由 NDK 靜態編入 app library。

| 專案功能／呼叫 | App-facing API | 預定可連結的 library／component | 後續邊界與限制 |
|---|---|---|---|
| C runtime、allocation、file descriptor、clock、thread／sync | C11/POSIX、clock_gettime、pthread_*、mmap 等 | Bionic libc.so；數學函式由 libm.so 提供 | Bionic 再進入 Linux kernel syscall；Android 沒有獨立的 libpthread.so／librt.so 需求，pthread 功能由 libc 提供。 |
| 可選動態載入 | dlopen、dlsym、dlclose | libdl.so | 僅載入 app linker namespace 可見且具有 app-compatible ABI 的 library；不能用絕對路徑繞過 namespace。Vulkan entry points 優先用 Vulkan 自己的 proc-address API。 |
| Native Activity／event loop／input／asset／基本 window／Choreographer | framework NativeActivity、NDK `android_native_app_glue`、ALooper、AInputEvent、AAssetManager、ANativeWindow、AChoreographer | framework NativeActivity + NDK native glue；NDK native application APIs 主要由 libandroid.so 提供 | framework 管理 Activity/window/input；ANativeWindow 作為圖形 buffer producer interface，BufferQueue 以 Binder IPC 在 process 間傳遞 buffer handle（不是經 Binder 複製像素內容），由 SurfaceFlinger 消費並交給 Hardware Composer／display HAL 合成。
| 較新的 Native Window API（若實際選用） | 對應 NDK android/native_window.h 函式 | libnativewindow.so | 只連結實際使用且 API level 允許的符號；基本 native application API 不應因此一律額外依賴此 library。 |
| 圖片解碼 | AImageDecoder_*（API 30 起；本目標 API 31） | libjnigraphics.so | 由 AAsset／fd／buffer 解碼到 app 提供的 CPU memory；之後由 app 自己轉為 Vulkan image。AImageDecoder 不應誤歸到 libandroid.so。 |
| Logcat diagnostics | __android_log_write／__android_log_print | liblog.so | 僅用於 log API；不以開啟系統 log device 節點替代。 |
| Vulkan renderer | Vulkan 1.1 API、VK_KHR_android_surface、swapchain | Android NDK stub 對應的 public libvulkan.so；執行時由 Android Vulkan loader 提供 | loader 經 Vulkan HAL 載入 vendor driver，再由 driver 與 kernel GPU driver 溝通。app 不直接 link／dlopen /vendor/lib64/hw/vulkan.*.so。可用 vkGetInstanceProcAddr／vkGetDeviceProcAddr 建立 dispatch table。 |
| Java framework 功能（只有 NDK 無等價 API 時） | Android public SDK API + 最小 JNI bridge | ART／framework 由平台管理；不是 app 可直接 link 的 libart.so／libandroid_runtime.so | framework service 通常經 Binder IPC 到另一個 process；能否呼叫由 public API、permission、app identity 與 service policy 決定，不是找到 Binder driver 就能任意呼叫。 |
| 特定 Binder interface（目前沒有 project requirement） | 經核准、可供 app 使用的 stable AIDL NDK interface | 條件式 libbinder_ndk.so | libbinder_ndk 的 API surface 穩定不代表每一個 service-manager／system-service API 都開放 app；本 project 不為了「直接摸 system」而增加 Binder dependency。 |

**圖形與 kernel 的實際路徑：**

- Window：NativeActivity／framework window 提供 ANativeWindow；Vulkan 以 Android surface extension 對接。BufferQueue 以 Binder 傳遞 buffer 給 SurfaceFlinger，最終由 SurfaceFlinger／Hardware Composer／display HAL 完成顯示。
- GPU：app → Vulkan API → Android libvulkan.so loader → loader 選擇的 vendor Vulkan HAL／driver .so → kernel GPU driver。vendor driver 是裝置映像的一部分，不是 app ABI；不得硬編路徑、複製 driver 或繞過 loader。
- Java framework：app public SDK → ART／framework → Binder proxy／kernel Binder driver → system service process → 視服務而定的 HAL／vendor library／kernel driver。這條路徑不是「app 的每個 Java API 都對應到一個可由 native app 直接 link 的 .so」。
- Native syscall：app-facing Bionic／NDK library → Linux syscall ABI → kernel。raw syscall 不會取得更高權限，也不會繞過 app UID、SELinux、seccomp、filesystem namespace 或 device-node policy。

**直接呼叫策略：**

1. ndk-build 使用 NDK sysroot 中、對應 API 31 的 public stub libraries；透過 NDK headers／symbol annotations 決定 API level。不要硬編 /system/lib64、/vendor/lib64 或裝置路徑。
2. 以 ELF DT_NEEDED、undefined dynamic symbols、APK lib/arm64-v8a/ 及 transitive dependencies 建立可重現 link-closure ledger。每個 undefined external symbol 必須能歸屬於 app 自有 object、隨 APK 打包的第三方 runtime，或 Android public NDK library。
3. 對 API 31 baseline，預期需要評估的 public soname 是 libc.so、libm.so、libdl.so（僅使用 dl API 時）、libandroid.so、libnativewindow.so（僅使用其額外 API 時）、libjnigraphics.so、liblog.so、libvulkan.so。最終清單以 source symbol usage 與 NDK link audit 為準，不得為了湊齊清單而連結未使用 library。
4. libbinder_ndk.so 只在確有 app-authorized stable AIDL contract 時加入。沒有對應需求時不連結；不得連結 platform-private libbinder.so。
5. 不把 libart.so、libandroid_runtime.so、libgui.so、libutils.so、libcutils.so、libhardware.so、private HAL libraries 或 vendor driver 當成 app dependency。若某項功能沒有 public NDK API，先找 public Java SDK；仍不可用才重新評估需求，不以 private symbol 代替。
6. 不以 inline assembly/raw syscall 取代 libc／NDK 呼叫來追求效能。除非另有可量測且經安全／ABI 審核的極特殊需求，syscall 不屬一般 app optimization interface。

此 mapping 是設計基線；完成最小 APK skeleton 後，必須用實際 .so、AAR、APK、NDK revision 與 readelf 結果逐符號更新，不得只依文件推定 dependency closure 已驗證。

## 5. 系統架構

架構切分 platform adapter、app orchestration、portable core、Vulkan backend、asset/debug/build 五個責任域。依資料 owner 與相依方向切分，不以過多 wrapper 增加成本。

| 責任 | 預定 Android 模組 | 主要工作 |
|---|---|---|
| Activity/native entry | framework NativeActivity、src/platform/android/android_entry.c | NDK native_app_glue、native entry、event loop |
| Lifecycle/window | src/platform/android/android_lifecycle.c | ANativeWindow、surface create/destroy、pause/resume、resize、low memory |
| Touch/input | src/platform/android/android_input.c | NDK AInputEvent、pointer ID、gesture owner、touch/mouse |
| App/core state | src/core_app.c、src/core_app.h | CPU scene、camera、body transform、surface picking；不持有 Android/Vulkan handles |
| Portable math/geometry | 現有 math.c、profile.c、geometry.c、scene.c | 幾何建置、profile、場景 owner |
| Physics/simulation | 現有 body_pose.c、stocking.c、skirt.c | CPU authoritative simulation、contact、fixed-step |
| Camera/picking | 現有 camera.c、renderer_pick.c | quaternion camera、nearest-visible hit |
| Job system | src/platform/android/android_jobs.c + neutral job header | pthread worker pool、synchronous fork-join |
| Renderer | src/renderer/vulkan/vulkan_renderer.c、vulkan_resources.c | VkInstance/device/surface/swapchain、pipelines、buffers、textures、passes |
| Shader build | shaders/vulkan/*、glslc | GLSL source、SPIR-V build、reflection/ABI validation |
| Asset loading | src/platform/android/android_assets.c | AAssetManager、AImageDecoder、CPU pixel buffers |
| Diagnostics | src/platform/android/android_debug.c + neutral debug API | logcat、monotonic timer、CPU/GPU metrics、fatal cleanup |
| Build/package | android/jni/Android.mk、Application.mk、android/AndroidManifest.xml、android/res/、scripts/build.sh | ndk-build native compile、SDK command-line APK packaging、ABI／ELF／signature audit |
| Tests | host core tests + Android device tests | numerical regression、lifecycle/input、Vulkan runtime、performance |

此為預定目錄與責任，不代表所有 platform/runtime 模組已建立。ndk-build 的 source list 由 Android.mk 明確維護；只編譯已完成 dependency audit 的 source，不可因為檔案存在就把 Windows core 全部加入 Android target。

### 5.1 Portable core 與 platform adapter

目前已建立 `SilkCoreApp`（`src/core_app.h/.c`）作為 authoritative CPU scene owner：transactional build 現有 `SilkSceneGeometry`、初始化 camera、保存 body transform，並提供 CPU surface-picker。Android entry 由 platform owner 啟動 pthread worker，再同步建立 core scene；Core 不持有 NativeActivity、ANativeWindow、Vulkan handles 或 pthread objects。每個顯示 frame 在 CPU simulation／derived-data 完成後，renderer 會 pack scene geometry，於 frame-slot fence 完成後更新該 slot 的 vertex/index snapshot，再執行 opaque 與 ordered transparent HOSIERY indexed draws。此為已 source-integrated 的 Vulkan scene path；最新保存 build log 驗證前一 shader revision，本輪 location 4 stretch varying 仍待重建。


- src/ 應只保留 platform-neutral C interfaces 和演算法；不得從 core headers 直接 include windows.h、d3d11_1.h、dxgi1_2.h、WIC/COM headers 或 Android headers。
- Win32 app/renderer 和 Android app/renderer 各自提供 backend；同一 core 由不同 target source list 編譯。
- Core 不持有 HWND、ANativeWindow、COM object、VkDevice 或 platform mutex/thread object。
- Core 藉由狹窄 interface 接收 clock、job dispatch、asset bytes、log/error 與 render upload requests；GPU renderer 不回寫 simulation authoritative state。
- 需要拆的第一組 coupling 是 app.h 混合 Win32 window 與 D3D renderer state；第二組是 debug/jobs/resource interfaces 的 OS-specific types；第三組是 renderer header 直接暴露 D3D types。
- 不為「跨平台」抽象每個 Vulkan call；只在兩個 backend 真正共用的 app/core contract 上抽象，避免雙層 driver wrapper。

## 6. Frame、simulation 與資料流

保留 source legacy frame semantics，除非物理模型規格明確批准時間語意變更。顯示 refresh 與 fixed simulation step 必須分離：

1. **Frame callback / display pre-step。**使用單調 clock 或 vsync callback timestamp 計算 display dt；檢查時間有效性，clamp 長時間 stall。處理 input queue 與 camera target；依既有順序執行 display-clock reflex/body pose。
2. **Fixed-step accumulator。**每次以 1/90 s 執行零次或多次 fixed step；一個 substep 依序執行 transient skirt contact clear → body swing/tension update → stocking solver/collision correction → contact deposit → skirt solver。不同 solver state 的 owner 不得因 Android render thread 改變。
3. **Post-substep。**所有 fixed steps 完成後才執行 dirty skirt render mapping/hem/panel separation/normal/bounds、active hosiery derived data、pose/world transform、camera matrices 與 shadow invalidation。每個 display frame 不可重複 flush 多次同一個 dirty render mesh。
4. **Vulkan submission。**只由 Vulkan renderer owner thread/queue submit command buffers。將 CPU-ready geometry 透過 upload ring 或 staging 更新 GPU resources，明確同步 transfer → graphics/shader reads；draw opaque materials、shadow consumers、transparent hosiery passes，最後 present。
5. **No surface / paused state。**不 render、不累積背景時間、不排隊無限 frame。resume 後 reset clock baseline 並維護 solver state；不可將背景時間一次灌進固定步進。

Android 不硬編 refresh rate。60/90/120Hz 只作可能裝置狀態；由實際 display timing 與 frame pacing 驅動 render，simulation 仍固定 90Hz。當 display rate 和 simulation rate 不整除時，必須保持 accumulator semantics，不得丟失或重複 solver step。

## 7. CPU／GPU 分工與侵略性最佳化政策

### 7.1 CPU core：先保留 authoritative simulation

第一階段把 geometry、stocking、skirt、body pose、contact、picking proxy 留在 CPU，先完成正確的 Android C port。這不等於放棄 GPU compute；它是避免同時更換 OS、render API、shader language、solver ownership 和數值演算法，使每個回歸都無法定位。

CPU 最佳化優先序：

1. **Profile before tune：**在 Android device 量測每個 fixed-step function、geometry flush、normal/seam、collision/contact、input、render prepare、asset decode、upload 與 thread scheduling。記錄 p50/p95/p99、frame deadline misses、frequency/thermal 狀態。
2. **Data locality：**依實際 hot loop 評估 SoA/AoSoA、contiguous ranges、working-set、cache-friendly adjacency、scratch reuse、避免 heap churn、temporary allocation pooling。
3. **AArch64 compiler vectorization：**先確認 Clang optimization report、alignment、alias contract、loop dependencies；再評估 NEON intrinsics。不得假設手寫 SIMD 一定快，也不得用未對齊／違反 aliasing 的方式交換 correctness。
4. **Parallel ranges：**Android 官方遊戲效能指引建議 Game Thread／Render Thread 分工，並視 workload 使用 worker threads；本專案保留多執行緒，但 worker 只處理 disjoint CPU ranges 並以 join barrier 發布結果。Bionic pthread 是目前 native jobs backend，不代表固定 worker 數就是最佳值。Worker 數扣除 Game／Render owner，限制 oversubscription；不預設 affinity pinning，不假設所有 Android big.LITTLE topology 相同。以 Perfetto／system trace、frame deadline 與 sustained thermal 結果調整。
5. **Algorithmic reduction：**優先消除重複 derived data、只重建 dirty region、減少不必要的 collision candidates、reuse sparse contact/normal buffers；每一項需有相同輸入 regression 和端到端收益。


### 7.6 Android multithreading policy

Android Developers 的遊戲效能文件建議典型架構分離 Game Thread 與 Render Thread，並依工作負載使用 worker threads；thread scheduling 文件也建議平行化可獨立執行的工作。這支持保留本專案的多執行緒設計，但不是「執行緒越多越快」或「Vulkan 自動平行化」的證明。

- NativeActivity glue/event loop、Game Thread、Vulkan Render Thread 與 CPU worker 是不同責任；不得把 lifecycle callback、simulation state owner 與 Vulkan queue owner 混為一談。
- CPU worker 只執行 disjoint ranges；不得呼叫 JNI、Android framework callback、Vulkan queue、command buffer recording 或 present。
- Android 的 Vulkan threading guidance 另指出可由多個 render threads 平行準備 graphics commands；這與 CPU simulation/job pool 是不同工作域。未來若量測證明 command recording 是 bottleneck，才建立獨立 render-command workers，並按 thread/queue-family 管理 command pools 與同步；現行 android_jobs.c 不負責 Vulkan command recording。
- Android 官方 threading guidance 並未規定 app 必須使用 pthread；本專案因為是 native C11 target，選擇 NDK/Bionic 提供的 POSIX pthread 作為 jobs backend。NDK stable APIs 文件明確指出 Android 沒有獨立 libpthread／librt，相關功能包含在 libc，不需額外 link。
- 現行 android_jobs.c worker 上限為 4；Android/Bionic 與 Linux host 的 `worker_count=0` 以 `sysconf(_SC_NPROCESSORS_ONLN)` 取得 online CPU 數，再扣除 app/Game 與 Render 兩個 owner slots，最後受上限限制。MSYS2 CLANG64 是 Windows/UCRT host，不提供此 POSIX `sysconf` API；`_WIN32` compile-time guard 會排除該 query，讓 `worker_count=0` 保留零個 worker 並走既有 caller-thread fallback。明確指定的 worker_count 不受影響。這是保守的初始 oversubscription guard，不是已量測的最佳配置；CPU 數低於三個或 POSIX query 失敗時也使用 caller-thread fallback。
- 不設定 CPU affinity；不假設 online CPU count 等於同質高效能核心數。worker 數、priority 與 render/game overlap 需在實機以 Perfetto/system trace、p50/p95/p99 frame time、missed deadlines 及 sustained thermal profile 驗證。
- Native worker 不呼叫 Java 時不需要 JNI attach；若未來 worker 要呼叫 Java，須另依 Android NDK JNI threading rules 審核 attach/detach 與 ClassLoader。

官方依據：
- Android Developers, **Configure system tracing**（Multithreading）：https://developer.android.com/games/optimize
- Android Developers, **Analyze thread scheduling**：https://developer.android.com/agi/sys-trace/threads-scheduling
- Android Developers, **Better performance through threading**：https://developer.android.com/topic/performance/threads
- Android Developers, **Optimize thermal and CPU performance with ADPF**：https://developer.android.com/games/optimize/adpf
- Android NDK, **JNI tips**（Threads）：https://developer.android.com/ndk/guides/jni-tips
- Android NDK, **Native APIs**（Core C/C++ library）：https://developer.android.com/ndk/guides/stable_apis

### 7.2 Vulkan renderer：明確控制 GPU work

Vulkan 的優勢在於明確資源與 command submission control，並不表示 app 能越過 GPU driver 直接操縱硬體。Driver 仍負責將 Vulkan command、shader module 與 resource state 轉成裝置執行。所有「硬體層級」最佳化都要表述為可量測的 explicit-API/resource/shader scheduling，而不是直接呼叫 GPU ISA 的保證。

第一輪 renderer baseline：

- Vulkan 1.1 core；必要 extensions 僅包含 Android surface、swapchain 與經明確需求證明的項目。
- One graphics/present queue 起步；若 transfer/compute queue 確有獨立且可量測收益，再增加 queue ownership transfer。
- 靜態 geometry 使用 device-local vertex/index buffers；動態 stocking/skirt/pose stream 採 host-visible mapped upload ring 或 staging-to-device-local，按帶寬與同步成本實測選擇。
- 明確 descriptor set/layout、pipeline layout、vertex input、blend/depth/raster state、sampler、format、barrier 與 ownership。
- 先採固定 frames-in-flight 數量（初始候選 2）；所有 per-frame command buffer、fence、semaphore、descriptor/update arena、mapped range 的重用需等其 fence 完成。
- 只上傳 dirty buffers/textures。避免全量 scene buffer 重傳及每 frame descriptor/pipeline 重建。
- 以傳統 Vulkan 1.1 render pass/framebuffer 路徑作相容 baseline；dynamic rendering、descriptor indexing、buffer device address、subgroup 或 vendor extensions 只在 query 與實測後使用。
- vkQueueWaitIdle／vkDeviceWaitIdle 僅用於明確 teardown 或極少數恢復流程，不得作 frame loop synchronization。

截至 2026-12-25，source 已接入透明 HOSIERY bootstrap：CPU 讀取 SilkCamera 明確維護的 world-up yaw（不由 pitch pole 附近可能奇異的 forward 投影反推），依 legacy camera-yaw rule 將兩腿 far-to-near 排序；每腿 back-face pass 後接 front-face pass；因 Vulkan viewport 使用 negative height，transparent pipelines 設為 `VK_FRONT_FACE_CLOCKWISE`，opaque pipeline 的 no-cull state 不變；兩者均 alpha blend、depth-test on、depth-write off。Debug CPU command-record 與 GPU timestamp scopes 已獨立。ABI-v2 vertex stream 將 UV 與 HOSIERY rest-wale/stretch 傳入 pipeline；ABI-v3 frame UBO 加入 orthographic camera-forward direction，GLSL 已使用 rest-wale tangent 建立 provisional anisotropic GGX dielectric reflection，並已加入 UV periodic knit footprint moments。最新 source checkpoint 另將 auxiliary `.w` 經 vertex location 4 傳入 fragment，依 legacy-derived stretch cue 將 filtered course/wale periodic mean 平滑偏向 wale/rib lane；此切片尚待 SPIR-V／NDK build 與實機影像驗收。Texture/yarn、transmission model、shadow integration、sRGB/color management 與 optical reference-image acceptance 仍不存在。F0/roughness、preview alpha、periodic frequencies 與 stretch-response gain 均未校準。

Vulkan pipeline 和 shader 先以 deterministic correctness 為主。之後再逐步評估 command buffer batching、state/pipeline sorting、instancing、render-target bandwidth、overdraw、early depth、shadow map resolution/filtering、texture format/ASTC、dynamic buffer strategy、descriptor update 和 transient attachment reuse。每次只改一組可量測變因。

### 7.3 Transparent HOSIERY 和 GPU cost

必須保留 per-leg far-to-near rendering 與 each-leg back/front two-sided passes，depth testing enabled、depth write disabled、alpha blend 與與皮膚一致的 shader coordinate/color contract。不可直接將所有絲襪 triangles 併成不排序的單 draw 或改用任意 approximation。

候選最佳化包含：

- 預先建立 per-leg static index topology、per-material pipeline 與 descriptor layouts。
- 由 CPU pose/camera 算出 leg ordering，避免 GPU/CPU 每 frame round-trip。
- 將可重用的 skin/yarn shadows 更新依 geometry/light dirty version，而非每 frame unconditional redraw。
- 針對透明 pass 的 overdraw、fragment workload、texture bandwidth、sampling/filtering、precision 與 render target size 使用 GPU capture / timestamp / counters；支援時才採用 vendor tool。
- 若考慮 OIT、per-pixel linked list、weighted blended OIT 或其他透明方案，先在固定姿勢／重疊情境對照原本 far/near order 的顏色誤差、memory footprint、bandwidth 與裝置支援；不能預先當成等價替代。

### 7.4 GPU compute simulation migration gate

只有以下條件同時成立時，才開始 GPU authoritative simulation prototype：

1. Android profiling 證明 CPU solver 是 end-to-end bottleneck，而不是 driver submission、fragment overdraw、upload 或 thermal throttle。
2. 選定的 constitutive model、state layout、precision tolerance、contact law 與 numerical tests 已固定。
3. Stocking nodes、rise seam、contact reduction、skirt PBD/constraints、derived normals/strain、picking proxy 與 rendering data 有完整 GPU ownership 設計。
4. 每個 substep 都能在 GPU 上完成必要的依賴工作；沒有 per-node/per-particle同步 readback 回 CPU。
5. 只在 interaction/event boundary 讀回最少必要摘要；readback 不位於 hot frame path。
6. 有 target-model CPU reference，以同樣 parameters/input 對照 residual、penetration、energy/stability、strain、release recovery 和 geometry errors。
7. GPU memory、dispatch cost、barriers、queue submissions、thermal impact 與 end-to-end frame budget 有完整數據。

未通過上述 gate，不得把單一 compute kernel benchmark 當成整套模擬 GPU 化的理由。


### 7.5 Mobile GPU 優化：以資料流與持續效能為中心

Vulkan 的低階控制能力不等於自動更快。Android GPU 可能採 tile-based deferred rendering，也可能採其他架構；不得由 Android、Arm 或 Vulkan 版本推斷特定 GPU 結構。優化順序如下：

1. **先量測 end-to-end frame**：分開記錄 CPU simulation、derived data、command recording、queue submit、GPU pass、present/frame pacing、等待與 thermal state。GPU timestamp 只涵蓋實際 query scope；不可把多個互相重疊的 scope 相加，也不可把單一 pass 時間稱為 frame time。
2. **降低 external-memory traffic**：審核 attachment 的 loadOp/storeOp、transient attachment、depth/stencil 是否真的需要跨 render pass 保存、texture format/mip/sampling、dynamic geometry upload 與不必要的 full-resolution intermediate。DONT_CARE 只能用於後續不讀取的內容。
3. **控制透明成本**：現有 hosiery 的 per-leg far/near ordering、back/front passes、blend 與 depth contract 是視覺基線。透明排序不能只因減少 draw call 而合併；先量測 overdraw、fragment cost、排序與畫面差異。若需 OIT，另立視覺／記憶體成本比較。
4. **CPU submit 與 draw organization**：先消除重複 state／descriptor 更新、無效 draw、過量 command buffer submit；再測試 batching／instancing。避免將不同透明排序、不同 pipeline state 或不同 resource lifetime 的 pass 強行合併。
5. **精度與格式**：GLSL mediump/lowp、16-bit arithmetic/storage、FP16 vertex/texture format 均是候選，不保證硬體採用較低精度或加速。每項變更須有 capability gate、numeric error bound、visual regression 與跨 GPU 實測。C11 solver 權威數值路徑不得為 shader precision hint 降精度。
6. **Thermal／power**：記錄冷機與熱穩態 frame-time 分布、thermal status、CPU/GPU frequency（若可取得）與長時間表現。短時間 peak FPS 不能代表可持續效能；必要時評估 resolution scaling 或 quality tier，但不得默默改變固定 simulation step。
7. **Vendor-specific path**：只有在 device/driver identity、extension/feature 與實機 profiler 證明收益後才允許；通用 Vulkan path 必須保持正確。不得以固定 subgroup size、tile size、cache line、bank count 或 occupancy 假設寫入通用演算法。


## 8. Rendering／resource lifecycle

Android renderer 的 resource lifetime 以 surface epoch 與 device lifetime 分開管理。Activity pause 不等於 Vulkan device destroyed；surface destroyed 不等於所有 device resource 必須重建。Swapchain 與其 image views/framebuffers 隨 surface extent、format 或 present mode 變更重建；device-local geometry、shader modules、pipeline cache 等只在 device lost 或相依 capability 改變時重建。任何持有舊 swapchain image、view、framebuffer 或 acquire semaphore 的 frame slot，在 GPU use 完成前不得回收。

Renderer 將 Device-level resources 與 Surface/swapchain-dependent resources 分開：

- **Device-level：**VkInstance、VkPhysicalDevice selection result、VkDevice、queue、command pool、pipeline cache、shader modules/pipelines、descriptor layouts、static buffers/textures、samplers、device allocator state。
- **Surface-level：**VkSurfaceKHR、surface capabilities/formats、swapchain、swapchain images/views、depth target、framebuffers/render targets、viewport/scissor、per-image synchronization state。
- **Per-frame：**command buffer、acquire/present semaphores、fence、dynamic upload ranges、frame descriptor arena、timestamp query slot、transient data。

NativeActivity window／ANativeWindow 更換時，surface/swapchain objects 必須依 ownership 順序重建；device-level immutable resources 盡量保留。若 VK_ERROR_DEVICE_LOST，device-level 和所有依賴它的資源都視為失效，不能沿用舊 handle。

Texture source 透過 AAssetManager 取得 bytes；Android NDK AImageDecoder 可作 API 30+ native decode candidate，轉為明確的 RGBA8/RGBA16F 等 CPU staging representation；Vulkan texture upload 另行建立 image/memory/view/sampler。不可把 Windows WIC decoder 或 D3D11 texture creation 帶到 Android target。

## 9. Camera/input 與 touch mapping

原有 camera core 不依賴 Win32 mouse messages。NativeActivity adapter 將 finger AInputEvent 轉成平台中立 SilkTouchPointer records；目前已由 `android_input.c` 使用 `SilkCoreApp` 的 CPU nearest-hit picker，沒有引入 Java/Kotlin GestureDetector。

- ACTION_DOWN：先建立穩定 pointer ID／surface-pixel state，再呼叫 `silk_core_app_pick` 一次；透過 `silk_core_app_classify_pick_owner` 分流。BACKGROUND → CAMERA；STOCKING → STOCKING_DRAG；只有外 skirt surface → SKIRT_DRAG；waistband、hem-facing、torso、skin、saddle、briefs → BLOCKED；pick failure／不一致 hit → INVALID。
- Android input state 保存初始 `SilkRendererPick`、owner 與 gesture pointer IDs。MOVE 不重新 hit-test、不改寫 captured hit；相機只在 CAMERA owner 更新。Surface／BLOCKED／INVALID stream 進入 `SURFACE_OWNED_UNTIL_UP`，所有 pointer transition 都被消費至 final UP/CANCEL。
- 第二指一般只對 CAMERA owner 啟用雙指 gesture；若 active STOCKING／SKIRT drag 遇到第二指，先以原 captured pointer ID 驗證 pair，依 HTML release/settle 語意結束 drag，再將同一 pointer stream 明確轉交 camera；不得重新 pick，也不得同時更新 drag target 和 camera。BLOCKED／INVALID 不可轉交。
- 單指 CAMERA MOVE 呼叫 `silk_camera_rotate_by_pointer_delta`；未來 hosiery/skirt owner 只更新各自 drag target，不可在 move 時重新 hit-test 或偷換 owner。
- 雙指 CAMERA MOVE 同時處理三個獨立分量：Centroid 位移映射 camera screen-right/up Pan；兩指距離比映射 anchor-preserving orthographic Zoom；兩指連線的 atan2 角度差（以 remainder wrap 到最短角）映射 camera Roll。Roll 與 Zoom 都以該幀前一個 Centroid 作 pivot，再套用 Centroid 位移，避免平移時錨點跳動。
- 本專案現有投影是 orthographic：Pinch 改變 zoom_factor 及 anchor focus，不改變 camera.distance；不設任意最低／最高倍率，只有正有限 float、focus 與目前 viewport 下的 orthographic MVP 可表示性限制，無法表示時以 failure-atomic 方式拒絕。因此使用者介面上的 Zoom/Dolly 手勢目前實作為 orthographic Zoom，不宣稱已實作 perspective dolly。
- ACTION_POINTER_UP 後 CAMERA gesture 進入 ignore-until-final-up；剩餘手指不得自動升格為單指 gesture。第三指加入、pointer ID 遺失或 pointer 數量不符會取消 camera gesture，直到所有手指抬起或收到 cancel。Surface owner 則保持其 owner 至 final UP/CANCEL。
- ACTION_CANCEL、focus loss、activity pause/resume/stop、window create/resize/config/termination 都取消 active gesture 與 captured hit。
- 目前 adapter 僅接收 touchscreen finger；mouse/stylus/scroll 仍待獨立映射，不以未實作功能宣稱通過。
- MotionEvent 的 x/y 與 ANativeWindow_getWidth/Height 以 surface pixel 比對；viewport 改變時取消既有 gesture。未來加入 content insets 或 renderer viewport 時，須明確加入座標轉換，禁止將 dp 當 framebuffer pixel。

## 10. Debug、profiling 與 diagnostics

Vulkan validation layers 是開發期可選診斷，不是正式 APK runtime dependency。Debug build 可啟用 Khronos validation／synchronization validation（若環境提供），release path 不可因 layer 缺失而失敗。每次報告記錄 loader/driver/API version、GPU vendor/device ID、queue family、surface format/color space、swapchain mode、enabled extensions/features、shader compiler/version 與 build flags。

Debug instrumentation 必須以 SILK_DEBUG compile-time switch 限定；Release 在 preprocessing／compile 階段移除 CPU profiler calls、GPU timestamp query pool／commands 與 profiler state，不得只用 runtime flag 關閉。開始任何 CPU frame preparation、render submission 或 Vulkan draw pass 的同一批 source change，必須加入 CPU scope 與 GPU pass timestamp，並同步更新測試／報告格式。CPU scope 分開量 scene／simulation、derived-data、upload preparation、command recording、queue submit；GPU timestamp 分開 shadow、opaque、hosiery、post／resolve 等實際 pass，queue wait、present／frame pacing 不得混算。GPU timestamp 需檢查實際 queue family 的 timestampValidBits 與 timestampComputeAndGraphics／stage 支援，以 timestampPeriod 換算並處理 valid-bit wrap；只在對應 frame fence signal 後讀取 query ring，不 busy-wait，不為量測呼叫 steady-state vkQueueWaitIdle。Unsupported 記錄為 unavailable。不得以逐 frame synchronous log／fsync 方式收集 hot-path samples；使用 bounded sample storage 與低頻摘要，並量化 instrumentation overhead。

最低診斷能力：

- Android logcat 的 module/event/monotonic timestamp/thread id/error code。
- Clock/frame/substep counters；fixed-step backlog、dropped frame、surface recreation、input cancellation。
- CPU scope：scene build、stocking solver、skirt solver、contact、derived data、upload staging、command recording。
- GPU scope：shadow passes、opaque passes、hosiery passes、post/resolve（若有）、timestamp valid bits/time period；不支援 timestamp 時明確標示 unavailable。
- Vulkan errors：result code、operation、device/driver identifiers、queue/surface state、device lost reason（可取得範圍內）。
- Memory: native heap、asset decode/staging、GPU allocations/committed/available budgets（若 extension 支援）；不可將 unsupported extension 的零值當成真實零使用量。
- Benchmark：p50/p95/p99 frame interval、GPU/CPU cost、upload bytes、synchronization waits、thermal state、refresh mode、resolution、quality settings、build hash、firmware/driver。

Perfetto/AGI/vendor GPU tools 是 diagnostics 工具，不是 app runtime dependency；device 是否支援某一 counters/profile extension 必須查詢。Android emulator/CI 只能先作 build/lifecycle smoke；最後 graphics/performance acceptance 必須在目標 physical GPU。

## 11. Build、assets 與 packaging

Shader pipeline 固定 glslc（NDK Vulkan shader compiler）或明確鎖定的 glslangValidator 版本及 target environment；產物為 Vulkan-compatible SPIR-V，不是 GLSL source、DXBC 或 GPU machine code。每個 shader 記錄 source hash、entry point、stage、SPIR-V target version、required capabilities/extensions、descriptor/push-constant ABI 與 compiler flags。APK 不攜帶 shader compiler。

- 用單一 ndk-build shared-library module 建置主要 libsilk_android.so；Android.mk 明確列出已通過 dependency audit 的 source，並以 import-module 引入 NDK android_native_app_glue。
- scripts 直接調用 ndk-build／ndk-build.cmd，為 Debug／Release 分離 NDK_OUT 與 NDK_LIBS_OUT，避免 build flag 變更沿用錯誤 object files。
- aapt2 compile/link 產生 manifest/resource base APK；scripts 將 libsilk_android.so 與 assets 加入 APK，再用 zipalign `-P 16` 對齊未壓縮 native library、apksigner 簽署與驗證。此路徑不需要 Gradle、AGP、CMake、Ninja。
- 不把整個 repository 的 Windows source 加入 Android.mk；目前 Android.mk 明確列入 Android entry、pthread jobs backend、Vulkan surface smoke 與 profile／geometry／scene／stocking／skirt／picker／core_app 等 portable CPU scene source。tests/compile.log 已包含這批 core source 的 Debug NDK compile/package evidence；tests/debug.log 已包含 CPU scene initialization 與 Vulkan smoke runtime evidence。
- Build-time glslc 產生 Vulkan-targeted SPIR-V；shader compiler 及 validation tools 不隨 APK 打包。
- Runtime 從 assets 讀取 *.spv 與 textures；resource manifest 對 shader stage、entry point、descriptor bindings、vertex attributes、push/UBO layout、texture formats、version/hash 做一致性檢查。
- 不執行 runtime GLSL compile；不攜帶 DXBC .cso、HLSL compiler、D3DCompiler 或 Windows .exe。
- Texture inventory 應從本專案 source/renderer 實際使用清單產生；不把整個 silk.html 及不使用的 Data URI 全部打包。
- 以 llvm-readelf／llvm-nm、aapt2 dump badging、unzip、zipalign、apksigner 檢查 ABI、ELF dependencies、manifest、APK entries、signature、alignment、package size 與 assets；不能只看 ndk-build 成功就宣稱 APK 可安裝或 runtime 正常。
- AAB/APK release variant 必須確認 native library 只包含 arm64-v8a，除非以後另行批准 ABI matrix。

## 12. Implementation phases 與完成閘門

新增硬性 gate：renderer phase 前完成 GLSL/SPIR-V toolchain reproducibility；pipeline phase 前完成 C/GLSL descriptor、push constant、vertex input 與 storage layout ABI manifest；GPU optimization phase 前完成 baseline frame capture、GPU timestamp scope、CPU trace 與 thermal protocol。每個 gate 都須由自動測試或可重現實機紀錄驗證。
Shader source/build-script consistency 也是同一個硬性 gate：每次 shader source 變更，必須在同一 implementation chunk 檢查 build.sh → check_android_env.sh → build_vulkan_shaders.sh → glslc → spirv-val → check_vulkan_shader_abi.py → APK shader asset staging，並檢查受影響的 tests。逐一記錄各 scripts 是否需要修改；source checker 的表達式檢查必須容忍合法換行／空白，不得因格式差異誤報缺少 shader logic；whitespace normalizer 必須先串接 records 再全域 collapse，並用換行、tab、空白行及 CRLF fixtures 回歸測試。

本計畫按風險分層：先把 platform skeleton 跑通，再建立 Vulkan renderer，然後接回 core scene，最後優化。不得同時搬動整個 solver 與 GPU ownership。

| 階段 | 交付 | 完成閘門 |
|---|---|---|
| 0. Source／platform audit | source dependency graph、portable header、NativeActivity lifecycle/input contract、Android API/ABI matrix、API → public .so → IPC/syscall traceability ledger、asset inventory | 所有 Windows/D3D/COM/WIC/thread/clock dependency 有 owner 和替代方案；每個 external symbol 有 library/provider；沒有未識別 Win32 type leakage 或 private system-library dependency |
| 1. NDK／APK skeleton | ndk-build + Android.mk/Application.mk、API31 arm64-v8a、NativeActivity smoke entry、SDK CLI package、logcat、ELF/APK dependency audit、Debug runtime diagnostics | Linux/MSYS2 clean build、APK signature/alignment/manifest/native library audit；Debug logger 啟動時 O_TRUNC／ftruncate 覆蓋 log，持續 flush lifecycle 與畫面離開事件，並以 SESSION_BEGIN／SESSION_END 標示 session；保留 Android debuggerd handlers；實機驗證仍須收集 `/storage/emulated/0/debug.log` 並由使用者手動取代 `tests/debug.log`；APK contains no Win32/D3D binary；DT_NEEDED closure 僅含核准 public NDK 或明確隨 APK 打包的 runtime |
| 2. Vulkan surface smoke | Vulkan 1.1 instance/device/graphics+present queue selection、Android surface、swapchain、depth-tested scene renderer init、resize/config recreation、bounded OUT_OF_DATE/SUBOPTIMAL/SURFACE_LOST retry | 保存的 `tests/compile.log`（98 行；blob `a423f30a9f4a8233154dd4bcf471ef084078fa11`）記錄 NDK r30／API 31／arm64-v8a、SPIR-V 1.3 reflection、native compile/link、APK alignment、v3 signing 與 ELF/payload audit；`tests/debug.log`（138 行；blob `0f7275344d5378c4a625bb076776c0ad7c68f306`）記錄 Xiaomi 22041219NY／Android 12／Mali-G57 MC2、renderer init 與 resize、兩代 swapchain 的 `format=43 color_space=0`、HOSIERY drag、two-finger camera takeover、三個 cleanup markers 與 `SESSION_END status=normal`。兩份 log 的 build revision 為 `fad39d3155ad9c80532730195438d096969b00de`、tree state 為 dirty；它們不能驗證本輪 schema-6 shader 修改。使用者回報既有畫面功能正常。Orientation/config-change 與 surface-lost/out-of-date error paths 仍待實測；Phase 2 未結案 |
| 3. Portable core port | math/profile/geometry/scene/body/stocking/skirt/camera/picking、Android pthread jobs、neutral diagnostics | SilkCoreApp、profile/geometry/scene/skirt/picker、bilateral body pose/reflex/swing、renderer scene inventory 與 Android input-owner routing 已進入 source；保存的 Debug build log 包含 body_pose.c、renderer_scene.c 與 input adapter。Host core/jobs/touch runners、Release build、Bionic numerical parity 與 branch regression fixture 仍待重新執行；sanitizer host runs 由 Clang/CLANG64 compiler-rt 提供，不代表 Android NDK/Bionic sanitizer build；未結案 |
| 4. Scene／asset integration | AAssetManager、AImageDecoder、CPU pixel buffers、Vulkan textures/buffers、body/garment scene | 11-mesh inventory、48-byte ABI-v2 vertex、ABI-v3 176-byte frame UBO、per-slot UBO/descriptors、depth-tested opaque draws 與 ordered transparent HOSIERY back/front passes 已進入 source。最新保存的 79-line compile log（source revision `b61a64cacaa68fb785a5f5ac1acbd6819da0770a`、checker schema 9）記錄 SPIR-V ABI validation、NDK compile/link、Debug APK packaging/signing/ELF audit 成功；229-line device log 同 revision 有 in-memory upload smoke success，但四次 AAsset decode smoke 均在完整 pixel comparison 失敗，decode 成功、`upload_attempted=0`。根因是 PNG 實際第三個像素為黑色，而 RGBA/BGRA C fixtures 錯寫為藍色；當前 source 已修正兩組 arrays，schema-10 checker 也會由 PNG scanlines 交叉驗證 C fixtures。這項修正尚未 build/device 驗證。仍缺 production texture/manifest、sampler、material descriptor/binding、sampling/draw、skin/yarn shadows、measured transmission/coverage、完整色彩管理與固定條件畫面驗收。Phase 4 未結案。 |
| 5. Input／simulation integration | touch owner、stocking ordinary/rise patch、outer-skirt pins、fixed-step 與 release/settle | DOWN 單次 pick、captured-owner MOVE、UP/CANCEL/lifecycle release 與 1/90 s Choreographer fixed-step source 保持不變。最新 tests/debug.log（217 行，source revision fb7dc7894443451045466d9b8f5661713bb538d6）記錄 HOSIERY／SKIRT drag、two-finger camera takeover 與 Activity pause/stop/term-window/destroy，另有 4 筆舊版 in-memory TEXTURE_UPLOAD_SMOKE success；log 沒有 SESSION_END 或 core-destroy marker，不推斷完整正常結束。使用者另回報本次既有實機畫面功能正常；這是使用者回報，不是新增截圖或逐項驗收。本輪不更動 input state machine。Mouse/stylus、更多 orientation/config/lifecycle error cases 仍待驗收；Phase 5 未結案 |
| 6. Vulkan material renderer | skin/brief/skirt/hosiery pipelines、shadows、transparent order、sRGB/color management | Opaque + HOSIERY back/front transparent pipeline variants、per-leg far-to-near order、provisional anisotropic GGX/Smith/Schlick、UV periodic moments 與 stretch-driven lane weighting 已進入 source。最新 build log 的 Vulkan GLSL/SPIR-V 階段記錄 SPIR-V 1.3 ABI verified；NDK native build 為 incremental，未列出 shader translation unit 的重新編譯，且這不構成 shader optical correctness 或畫面校準。HOSIERY preview coverage／yarn-transmission preview proxies 保持預設 alpha=0.50，語意仍是 preview controls。Texture/yarn response、skin/yarn shadows、完整色彩管理、measured transmission/coverage 與 fixed-scene near/mid/far image comparison 仍缺；F0=0.04、roughness=(0.34,0.48) 與兩項 preview proxies 均 uncalibrated。未結案 |
| 7. Numerical／visual acceptance | mechanical/contact/optical/geometry regression、target-model calibration | separate mechanical/optical/legacy/interaction acceptance; uncalibrated constants explicitly marked |
| 8. CPU/GPU profiling | Android traces, memory/thermal benchmark, hot-path attribution | reproducible p50/p95/p99; demonstrated bottleneck; change has end-to-end benefit and no quality regression |
| 9. Aggressive optimization | NEON, cache/data layout, threading, Vulkan upload/descriptor/pass/shader and optional compute candidates | each candidate compared with baseline and CPU reference; hardware/driver feature gated; regression/thermal/performance evidence |
| 10. Release hardening | clean release APK/AAB, lifecycle/device loss/resource failure, long-run thermal/memory | clean device install, no debug dependency, stable sustained performance, package audit, repeatable results |

Phase 2 must not wait on the full simulation port. Phase 3 may proceed in parallel with renderer skeleton only after interface contracts are fixed. Phase 6 depends on scene and asset data; Phase 9 cannot precede profiling. Each phase records commit, build toolchain, device model, API, GPU driver, source/build hashes and exact test commands.

CPU geometry inventory 仍是 scene owner 到 renderer 的資料契約。GLSL/SPIR-V build stage 與 C/GLSL ABI contract 已建立；scene ABI-v3 保留 48-byte vertex stream 與 176-byte frame UBO。最新保存的 tests/compile.log（79 行）與 tests/debug.log（229 行）標記 source revision `b61a64cacaa68fb785a5f5ac1acbd6819da0770a`；compile log 使用 checker schema 9，記錄 SPIR-V ABI validation、NDK native compile/link、Debug APK alignment/signing/ELF audit 成功。device log 有 in-memory TEXTURE_UPLOAD_SMOKE success，另有四筆 AAsset smoke 在 `decoded-pixel-values` 失敗；AImageDecoder 成功但 `upload_attempted=0`，因 PNG 第三像素為黑色、當時 C expected arrays 卻設為藍色。當前 source 已修正 arrays，schema 10 preflight 會直接比對 PNG 與 RGBA/BGRA arrays；此修改尚未重新 build/device 驗證。device log 無 SESSION_END，不據最後 APP_CMD_DESTROY 推斷完整退出。Production texture、runtime manifest、sampler/material descriptors、sampling/draw、skin/yarn shadows、實測透射與覆蓋、完整色彩管理及 fixed-pose near/mid/far comparison 仍未完成，未接受視覺或物理校準。

## 13. Acceptance matrix

- **Build/ABI:** API 31+ install, arm64-v8a ELF, correct NDK libc/runtime dependencies, no accidental Win32/D3D/MinGW objects, deterministic shader build.
- **Lifecycle:** create/term window, pause/resume, focus, resize, orientation/config, low memory, process recreation, surface lost, swapchain out-of-date/suboptimal, device lost.
- **CPU core:** math/profile/geometry/scene/stocking/skirt/body/camera/picking tests; finite values; valid topology/indices; contact and seam regression; serial/parallel parity.
- **Input:** ACTION_DOWN 單次 nearest-hit pick，分流 camera、stocking ordinary/rise、outer-skirt、blocked、invalid owner；MOVE 依 captured pointer ID 更新既有 drag target、不重新 pick；UP/CANCEL 與 lifecycle 中斷釋放／settle。Camera owner 支援 single-finger yaw/pitch 與 two-finger Centroid pan、atan2 roll、pinch zoom。仍有 active backend 的 STOCKING／SKIRT drag 收到恰好第二指時可先 end drag，再依原 captured pointer ID 明確 handoff 到 camera；BLOCKED／INVALID 不得轉交、不重新 pick，pointer ID reorder／third pointer／POINTER_UP no-promotion 必須維持；mouse/stylus/scroll 與 orientation/insets 仍待驗收。
- **Rendering:** shader SPIR-V validation, descriptor/pipeline ABI, texture format/color space, depth/blend/cull, transparent two-leg ordering, shadow pass, resize and format changes.
- **Appearance:** fixed pose/camera/light/background and output surface; compare rendered image plus sampled color/coverage/reflection/shadow metrics; maintain independent optical measurement evidence.
- **Numerical:** fixed-step schedule, solver stability, target CPU reference, contact penetration, seam, residual recovery, sensitivity/convergence; do not rely only on visual plausibility.
- **Performance/power:** end-to-end frame times p50/p95/p99, missed deadlines, CPU/GPU, upload bytes, synchronization, native/GPU memory, thermal drift, sustained performance, battery/power proxies if available.
- **Packaging:** APK/AAB size, only selected ABI, required assets only, no source shaders/compiler, no validation layers, no unused libraries.

No test passes unless the target environment actually executes it. Emulator/CI and desktop Vulkan are useful for separate layers, not a substitute for the target Android 12 AArch64 physical GPU.

## 14. Source／document index

### Repository source baseline

- silk.html：[current stable branch source](https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/silk.html)
- [Profile/body/leg/tights geometry](https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/silk.html#L39104-L39886)
- [Briefs/skirt rest geometry/hull](https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/silk.html#L39887-L40920)
- [Skirt drape solver](https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/silk.html#L40922-L41348)
- [Camera/picking/drag input](https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/silk.html#L41749-L42783)
- [Collision/stocking physics](https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/silk.html#L43033-L43324)
- [Pose/strain/animation order](https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/silk.html#L43325-L43895)
- src/：起始 C implementation；以本 branch source 為準，不假設所有目標模組可直接重用。

### Existing project documents

- ../WORK_PROMPT.txt：專案工作規則。
- ../SILK_REF.md：HTML source audit、runtime semantics、geometry/physics/render mapping。
- ../IMPLEMENT_PLAN.md、../IMPLEMENT_DETAIL.md：Windows D3D11 branch baseline，僅供對照。
- ../HOSIERY_PHYSICS_ROADMAP.md、../HOSIERY_DENIER_AND_RENDERING.md：材料／物理／光學的 authority。
- ../NAMING_CONVENTIONS.md：C naming rules。
- ../VULKAN_GL_OPT_GUIDE：Vulkan／GLSL optimization risk index；API semantics 仍以官方規範為準。
- 本資料夾 IMPLEMENT_DETAIL.md：Android 函式、resource owner、同步與 test 契約。

### 官方平台／API references

1. Android NDK, **Concepts** — native libraries、ABI、NativeActivity 與 native app glue。<https://developer.android.com/ndk/guides/concepts>
2. Android Developers, **GameActivity** — lifecycle/input/native glue 與官方建議；本專案適配評估見 `docs/android/ACTIVITY_DECISION.md`。<https://developer.android.com/games/agdk/game-activity>
3. Android Developers, **Get started with GameActivity** — AAR、C/C++ static library 與官方 integration；其 Gradle/AGP/Prefab 範例並非目前採用的 build path。<https://developer.android.com/games/agdk/game-activity/get-started>
4. Android NDK, **Android ABIs** — arm64-v8a / AArch64 / Armv8.0 baseline。<https://developer.android.com/ndk/guides/abis>
5. Android NDK, **The ndk-build script** — Android.mk/Application.mk 與 command-line native build。<https://developer.android.com/ndk/guides/ndk-build>
6. Android NDK, **Get started with Vulkan** — Android Vulkan prerequisites/setup。<https://developer.android.com/ndk/guides/graphics/getting-started>
7. Android Open Source Project, **Android 12 Compatibility Definition** §7.1.4.2 — Vulkan 1.1 device requirements and recommendation strength。<https://source.android.com/docs/compatibility/12/android-12-cdd>
8. Android NDK, **Vulkan shader compilers on Android** — glslc and SPIR-V build pipeline。<https://developer.android.com/ndk/guides/graphics/shader-compilers>
9. Khronos Vulkan Documentation Project, **What is SPIR-V** — shader intermediate representation/compiler options。<https://docs.vulkan.org/guide/latest/what_is_spirv.html>
10. Android NDK, **Image decoder** — NDK AImageDecoder native image decoding。<https://developer.android.com/ndk/guides/image-decoder>
11. Android NDK, **Asset** — AAssetManager and asset lifetime APIs。<https://developer.android.com/ndk/reference/group/asset>
12. Android NDK, **Input** — motion event and multi-pointer action definitions。<https://developer.android.com/ndk/reference/group/input>
13. Android NDK, **Choreographer** — frame callback timestamps in monotonic time base。<https://developer.android.com/ndk/reference/group/choreographer>
14. Android Game Development Kit, **Frame Pacing library** — Android frame pacing considerations。<https://developer.android.com/games/sdk/frame-pacing>
15. Khronos Vulkan Working Group, **Vulkan Specification** — Vulkan API normative specification。<https://docs.vulkan.org/spec/latest/chapters/introduction.html>
16. Khronos Group, **The OpenGL Shading Language, Version 4.60.8** — GLSL language specification。<https://registry.khronos.org/OpenGL/specs/gl/GLSLangSpec.4.60.html>
17. Khronos Group, **GL_KHR_vulkan_glsl** — GLSL-to-SPIR-V Vulkan language mapping。<https://github.com/KhronosGroup/GLSL/blob/main/extensions/khr/GL_KHR_vulkan_glsl.txt>
18. Khronos SPIR Working Group, **SPIR-V Specification** — SPIR-V intermediate representation。<https://registry.khronos.org/SPIR-V/specs/unified1/SPIRV.html>
19. Android NDK, **Native APIs** — public native API categories and provider libraries（libandroid、libnativewindow、libbinder_ndk）。<https://developer.android.com/ndk/guides/stable_apis>
20. Android Open Source Project, **Linker namespace** — dynamic linker namespace isolation and exported libraries。<https://source.android.com/docs/core/architecture/vndk/linker-namespace>
21. Android Open Source Project, **Android architecture overview** — ART、framework、native libraries、HAL 與 kernel layering。<https://source.android.com/docs/core/architecture>
22. Android Open Source Project, **Binder overview** — Binder client/server IPC boundary。<https://source.android.com/docs/core/architecture/ipc/binder-overview>
23. Android Open Source Project, **AIDL backends** — NDK libbinder_ndk vs unstable CPP libbinder and app-access limitations。<https://source.android.com/docs/core/architecture/aidl/aidl-backends>
24. Android Open Source Project, **Application Sandbox** — app UID isolation and seccomp-bpf syscall restrictions。<https://source.android.com/docs/security/app-sandbox>
25. Android Open Source Project, **Security-Enhanced Linux in Android** — SELinux mandatory access control。<https://source.android.com/docs/security/features/selinux>
26. Android Open Source Project, **Implement Vulkan** — Android Vulkan loader、proc-address dispatch 與 vendor driver discovery。<https://source.android.com/docs/core/graphics/implement-vulkan>
27. Android Open Source Project, **Vulkan architecture** — Vulkan runtime、vendor driver 與 kernel graphics driver roles。<https://source.android.com/docs/core/graphics/arch-vulkan>
28. Android NDK, **Image Decoder API reference** — AImageDecoder declarations, API-level availability and decoding contract。<https://developer.android.com/ndk/reference/group/image-decoder>
29. Android NDK, **Using newer APIs** — strong/weak symbol references and runtime API guards。<https://developer.android.com/ndk/guides/using-newer-apis>
30. Android Open Source Project, **libjnigraphics.map.txt** — AImageDecoder symbols exported by the libjnigraphics NDK library; introduction API levels are annotated in the symbol map。<https://android.googlesource.com/platform/frameworks/base/%2B/refs/heads/main/native/graphics/jni/libjnigraphics.map.txt>
31. Android Open Source Project, **BufferQueue and Gralloc** — BufferQueue producer/consumer, Binder handle passing and gralloc buffer ownership。<https://source.android.com/docs/core/graphics/arch-bq-gralloc>


## 15. Plan／Detail 的責任分配

本文件只回答「Android 要建什麼、為何如此分層、實作順序、優化進入條件與各階段驗收」。逐函式參數、Android callback、resource ownership、Vulkan object lifecycle、buffer synchronization、error handling 與 regression fixtures 只寫在 docs/android/IMPLEMENT_DETAIL.md。當前完成狀態與實際測試證據只寫在 docs/android/WORK_STATUS.md。

Plan 中列出的 candidate/phase 不代表已批准實作、不代表 source integration，也不代表 test PASS。


## 13. Cross-host NDK build orchestration

本 branch 支援 Linux x86_64 與 Windows host 的 MSYS2 CLANG64；MSYS2 host scripts 僅接受 `MSYSTEM=CLANG64`，不再接受 UCRT64。兩者都從同一組 Bash scripts 進入；Linux 呼叫 NDK 的 `ndk-build`，MSYS2 透過 PowerShell 執行 Windows NDK 的 `ndk-build.cmd`。NDK root 由 `NDK_ROOT` 指定，Android SDK root 由 `ANDROID_SDK_ROOT`（或 `ANDROID_HOME`）指定。工具與變數細節見 [BUILD_ENVIRONMENT.md](BUILD_ENVIRONMENT.md)。

- `SILK_NDK_REVISION` 必須與 `NDK_ROOT/source.properties` 的 `Pkg.Revision` 完全相同；`SILK_BUILD_TOOLS_VERSION` 必須指定 SDK 中實際安裝的 Build-Tools version。Build 不猜測版本。
- `scripts/check_android_env.sh --environment-only` 檢查 host、NDK root/revision/host tools、SDK Platform 31、Build-Tools（aapt2／zipalign／apksigner）、JDK keytool 與 zip/unzip。
- `scripts/check_android_env.sh --build` 另外檢查 Android.mk、Application.mk、NativeActivity manifest、native entry source 及 ABI/API/debug/test flags contract。
- `scripts/build.sh debug|release|clean` 直接調用 NDK ndk-build，完成 native library 後以 aapt2、zip、zipalign、apksigner 手動封裝 APK；不呼叫 Gradle、AGP、CMake 或 Ninja。
- Debug 設 `NDK_DEBUG=1`、`SILK_DEBUG=1`，產生 debuggable APK；Release 設 `NDK_DEBUG=0`、`SILK_DEBUG=0`，需提供 release keystore 才產生 signed APK。兩種 mode 使用分離 object/library output roots。
- `SILK_BUILD_TESTS=1` 目前會被 Android.mk 明確拒絕，因 portable Android test targets 尚未建立；Debug smoke build 不冒稱已執行 native regression suite。
- `clean` 清除 `build/` 與 `dist/`，不要求 NDK／SDK／JDK。
- 初始 compileSdk/minSdk/targetSdk 均以 API 31 為 skeleton baseline；發行時如需提高 targetSdk，應更新 manifest/package flags 並重新驗證權限、lifecycle、APK install 與 policy。

ndk-build 的 Make-based model 與 Android.mk/Application.mk 是 NDK 原生支援的 build interface；APK packaging 則是獨立階段。此拆分讓 NDK native compilation 不依賴 Gradle/AGP/CMake，而非宣稱整個 Android release pipeline 不需要 SDK tools。當未來需要 Java/Kotlin、AAR、GameActivity 或 AAB 時，才基於實際功能引入對應 build tooling。


## 16. 2026-12-25 初始 Vulkan shader toolchain／scene ABI

本輪以 pinned NDK 的 `shader-tools/<host>/glslc` 與 `spirv-val` 作為離線 build tools，不加入 Vulkan runtime shader compiler。Build 對 `scene.vert`／`scene.frag` 指定 `--target-env=vulkan1.1`，要求輸出 SPIR-V 1.3，再執行 validator 與 Python SPIR-V reflection。工具版本、NDK revision、source／binary SHA-256 與 ABI 摘要寫入 build-only manifest；generated modules 只由 build script 複製至 APK `assets/shaders/`，不提交到 source tree。

第一版 ABI 固定 interleaved vertex stride 24（position vec3 offset 0、normal vec3 offset 12）、set 0/binding 0 std140 frame block size 160（mat4 offsets 0/64、vec4 offsets 128/144，matrices column-major、stride 16），以及 fragment push-constant size 32（兩個 vec4 offsets 0/16）。C11 `_Static_assert` 與 SPIR-V decorations 交叉核對。Camera source 產生的 row-major MVP 在未來寫入 frame uniform 前必須轉成 column-major；upload base/ring offset alignment 仍依實際 Vulkan device limit 查詢。此節記錄 ABI-v1 歷史；目前 vertex ABI-v2 見 §25，frame UBO 已由 ABI-v3 擴充至 176 bytes，詳見 §26；material push constants 仍為 32 bytes。

本輪 shader 僅為明確 ABI probe；不使用 textures、沒有 HOSIERY-specific yarn/coverage/transmission/reflection model，也不建立 Vulkan object 或 draw pass。此工作不改動 CPU simulation、mesh owners、picker、input、Vulkan smoke lifecycle 或 legacy D3D11 source。


## 17. 2026-12-25 scene ABI graphics pipeline creation

The initial runtime pipeline milestone used shader locations 0/1 and the 24-byte ABI-v1 `SilkVkSceneVertex`. Current pipeline inputs are ABI-v2 locations 0–3 (48-byte stride) as specified in §25; ABI-v3 GLSL consumes locations 0/1/3 while location 2 UV remains bound but inactive. The triangle-list input assembler, single-sample rasterization, one color attachment and dynamic viewport/scissor state remain unchanged.

The smoke owner destroys this pipeline before its pipeline layout, shader modules and render pass. It is recreated after every full device/swapchain smoke rebuild. This step intentionally does not create descriptor sets, allocate/upload vertex or index buffers, bind the pipeline, record a draw, or change the one-shot clear/present output. The ABI probe also does not establish final transparent HOSIERY blend/depth/cull/material state.

The saved `tests/compile.log` includes the current transparent-pipeline and frame-resource source files in its NDK compile/link list and records APK alignment/signing, but it also records an incompatible-pointer warning at the HOSIERY pipeline call (`VkPhysicalDevice *` passed as `VkPhysicalDevice`). Thus it is evidence that the pre-fix source snapshot compiled and packaged with a warning, not that renderer initialization is valid. The saved `tests/debug.log` has a physical-device-only probe description followed by surface-initialization events; it ends after `window initialized`, with no pipeline-creation, frame, draw or `SESSION_END` record. The pointer argument is corrected and guarded by `-Werror=incompatible-pointer-types` in the current source; that revision still requires a fresh checker run, Debug/Release NDK builds and an on-device log. The GPU geometry upload has compile evidence in the old log but no runtime-use evidence in the supplied device log. The first frame-preparation/draw implementation remains gated on same-change bounded Debug CPU scopes and a fence-protected GPU timestamp query ring.


## 18. CPU scene geometry packing before GPU upload

The first packing milestone converted the 11-mesh inventory into ABI-v1 position/normal 24-byte interleaved vertices and concatenated the per-mesh index streams without rebasing local indices. This historical layout is superseded by ABI-v2 in §25, which also carries UV and layout-specific auxiliary data. Each mesh range records firstIndex, signed vertexOffset, counts, semantic role/material/layout, side, bounds and dynamic/render-state flags; this maps directly to the indexed-draw range contract without changing the authoritative CPU mesh topology.

The pack operation validates the source inventory, checks aggregate Vulkan draw-range limits and allocation-size arithmetic, rejects non-finite position/normal components and out-of-range local indices, and publishes both owned arrays only after the complete snapshot validates. It is a CPU-only preparation primitive: it creates no VkBuffer, allocates no Vulkan memory, records no command buffer and is not called by the Android frame loop.

The snapshot must be produced after silk_core_app_update_derived_data(), because the skirt hem-facing mesh and other derived streams can change. A snapshot does not borrow source pointers, but it is still a point-in-time copy; dynamic mesh content must be repacked after each relevant CPU update before any future upload. Do not retain inventory views across operations that may replace their source allocation.

The next renderer slice remains separate: decide static device-local staging versus fence-owned dynamic upload ranges, create descriptor resources, and establish transfer-to-vertex/index-read dependencies. Any first frame-preparation or draw integration must add bounded Debug CPU scopes and a fence-protected GPU timestamp ring in the same change. The ABI-probe pipeline and one-shot clear/present smoke remain non-drawing at this stage.

## 19. 2026-12-25 Vulkan bootstrap scene-buffer upload

The initial ABI-v1 packer fed a one-time Vulkan buffer upload during surface/device initialization. Current ABI-v2 vertex stride is 48 bytes; the existing GPU buffer owner derives upload byte counts from sizeof(SilkVkSceneVertex), so allocation/copy arithmetic follows the new layout. The upload module creates one combined vertex/index VkBuffer, keeps mesh-local index values and the packed index offset, selects a compatible HOST_VISIBLE memory type (preferring coherent and device-local properties), maps and copies the packed snapshot, and flushes the mapped allocation when the selected type is non-coherent.

This is deliberately an initialization smoke, not the final dynamic-geometry path. It does not issue a queue submission, create descriptors, bind the buffer, draw meshes or update the snapshot after CPU simulation changes. The current black clear remains expected. Before the first draw integration, the renderer must introduce fence-owned dynamic geometry updates, descriptor/UBO resources with queried alignment, correct host/transfer-to-vertex/index visibility, and the complete render-pass/material ordering. That first frame-preparation/draw change must include bounded Debug CPU scopes and a fence-protected GPU timestamp query ring in the same change.

The GPU owner also retains the complete per-mesh draw-range table, including role/material/layout, first-index, signed vertex offset, counts, side, bounds and render flags; it does not retain CPU scene pointers. The smoke owner destroys the geometry buffer before destroying the Vulkan device and after its existing device-idle teardown gate. Surface/device recreation rebuilds the CPU snapshot and GPU buffer from the current authoritative scene inventory. This bootstrap path has not yet been built or executed on a device; no runtime success is claimed.

## 20. CPU frame-uniform ABI preparation

The new pure-C `scene_frame_uniform.c/.h` module builds the existing 160-byte
std140 `SilkVkFrameUniform` from the authoritative `SilkCamera` and
`SilkBodyTransform` state, an aspect ratio, a caller-selected directional
light and validated ambient / diffuse intensities. The `body_model` matrix
encodes the source body's Z rotation and world-X translation; the CPU scene
mesh inventory does not bake in this separate group transform. This preserves
the same local/world mapping used by the CPU picker.

This helper is an ABI preparation layer only. It is included in Android.mk and
the portable CPU regression source list; the environment checker verifies
both integrations. The regression checks row-vector/column-vector transform
equivalence and failure-atomic validation. It does not create a VkBuffer,
descriptor pool/set, or command buffer, and it is not yet called by the frame
loop. No change to the expected black clear or current Android runtime behavior
is intended.

The next renderer integration still requires fence-owned per-frame geometry,
UBO storage satisfying queried alignment, descriptor allocation/update,
correct host-write visibility, and actual frame preparation/draw. The first
per-frame use must introduce bounded Debug CPU scopes and a fence-protected GPU
timestamp ring in the same change, with all profiling paths compiled out of
Release. ABI preparation alone does not close the renderer or profiling gates.



## 21. Per-frame uniform-buffer and descriptor resource ownership

The Vulkan renderer now has a separate per-frame resource owner,
`scene_frame_resources.c/.h`. It allocates one 160-byte std140 uniform buffer
and one set-0/binding-0 descriptor set per existing frame slot. Each buffer is
persistently mapped from offset 0; compatible memory must be host-visible,
with coherent memory preferred. Non-coherent updates flush the full mapped
allocation. The descriptor pool, buffer allocations and descriptor sets are
owned by the same two-slot object and are destroyed before the descriptor-set
layout/device they depend on.

This is resource allocation only. The current one-shot clear/present does not
write a frame uniform, bind a descriptor set or issue a draw. The expected
black screen is unchanged; no rendering-success claim follows from creating
these descriptors. The next integration must use only a fence-completed slot
for UBO and dynamic geometry updates, then record the actual render work. It
must preserve the CPU body's separate group transform, the mesh index/range
contract, transparent HOSIERY far/near and back/front ordering, and establish
the needed depth/attachment/material pipeline state rather than reusing the
opaque ABI-probe pipeline as a final renderer.

That first per-frame update/command-recording/draw change remains subject to
IMPLEMENT_DETAIL §18.4: bounded Debug CPU aggregation and a frame-slot-owned
GPU timestamp query ring, read only after the corresponding fence, with every
profiling state/object/command compiled out of Release. This resource owner
does not satisfy that gate by itself.



## 22. NDK compile-failure isolation

\`scripts/build.sh\` now uses a serial NDK build by default
(\`SILK_BUILD_JOBS=1\`) to limit simultaneous compiler memory demand and avoid
ambiguous parallel-build failure attribution. A positive integer override
enables parallel NDK compilation when the host has adequate memory. The
selected job count is saved in the per-mode build configuration.

Combined NDK stdout/stderr is displayed and retained at
\`build/android/<mode>/ndk/ndk-build.log\` on both Linux and MSYS2 CLANG64.
The Bash wrapper preserves the NDK process exit code across the \`tee\`
pipeline. This log, rather than the final Bash ERR-trap line, must be used to
identify the first Clang diagnostic and the failed translation unit.
\`Android.mk\` no longer repeats the C11/warning flags already supplied by
\`Application.mk:APP_CFLAGS\`; the effective C optimization remains \`-O3\`
through \`APP_CONLYFLAGS\`.

The reported excerpt does not include a Clang diagnostic, so it does not
establish that \`geometry.c\` itself failed. Its current source blob matches the
earlier successful build snapshot. The serial/logging change improves
isolation and evidence capture but is not represented as a confirmed source
fix. Actual Debug/Release NDK build and APK tests remain required.


## 23. Vulkan descriptor-set allocation API correction

The per-frame resource owner now follows the Vulkan C API boundary exactly:
`VkDescriptorSetAllocateInfo` supplies the descriptor pool, set count and
layout array; `vkAllocateDescriptorSets` writes the resulting handles through
its third argument. The correction removes an invalid structure-member access
without changing the two-slot pool/layout/UBO design or renderer behavior.

The source checker covers both sides of this contract. This remains resource
allocation only; descriptor binding, per-frame writes, draw submission and
visual acceptance are later stages.

## 24. 2026-12-25 first depth-tested opaque scene draw

This stage supersedes the previous §§18–23 descriptions that said the renderer
had no continuous frame loop, descriptor binding or indexed draw. The source
now connects the NativeActivity Choreographer callback to the Vulkan renderer
after CPU fixed-step and derived-data updates. It uses two fence-owned geometry
buffers and UBOs, per-image depth attachments, a depth-tested opaque graphics
pipeline, per-slot descriptor binding, buffer barriers and indexed mesh draws.
Swapchain acquire/present errors trigger a bounded full surface/swapchain
recreation path.

The first pass at this milestone intentionally skipped transparent mesh ranges,
including HOSIERY. Subsequent §22.11/§25 work added ordered transparent
bootstrap draws and advanced the vertex data path to ABI-v2. The active shader
still has no UV/wale/stretch use, yarn/alpha/transmission response or material
texture path; the material remains bootstrap-only, not final project acceptance.

The same implementation adds bounded Debug CPU percentile aggregation and
frame-slot-owned GPU timestamp queries. Query creation is capability-gated;
query results are read only after the owning slot fence; unsupported timing is
not reported as zero. The timing type/parameter and profiling state/commands
are conditional on SILK_DEBUG, leaving the Release frame API without a
profiling object.

scripts/check_android_env.sh has static assertions for the new frame-render
contracts, depth resources, indexed draw, transparent-mesh exclusion,
NativeActivity update-before-render order, timing capability checks and the
absence of queue/device idle waits in the steady-state frame function.

**Validation status:** none of the updated checker, host regression, Android
NDK Debug/Release builds, APK packaging, Vulkan validation layers or physical
device execution has been run for this source snapshot in this environment.
The saved tests/compile.log and tests/debug.log only document an earlier
renderer snapshot. The next validation must rebuild Debug, install that exact
APK on the Android 12 device, capture a fresh log and verify a visible opaque
scene; HOSIERY visual acceptance remains a separate later milestone.

## 25. 2026-12-25 Vulkan scene vertex ABI-v2 data path

### Source contract

- `SILK_VK_SCENE_ABI_VERSION=2`; `SilkVkSceneVertex` is 48 bytes:
  location 0 position vec3 @0; location 1 normal vec3 @12; location 2 UV vec2
  @24; location 3 layout auxiliary vec4 @32.
- Auxiliary mapping follows the existing mesh layout: ABDOMEN_HEIGHT uses
  x for `height_above_band`; HOSIERY uses xyz for `rest_wale` and w for
  `stretch`; all other layouts are zeroed.
- The packer copies each stream into an owned interleaved snapshot. Construction
  and packed validation reject non-finite position/normal/UV/auxiliary values.
- The Vulkan pipeline declares four attributes and queries vertex-input count,
  stride/offset limits and R32G32B32, R32G32 and R32G32B32A32 float vertex
  format support. The GPU buffer owner derives byte counts from
  `sizeof(SilkVkSceneVertex)`; allocations and dynamic updates inherit the
  48-byte stride without hard-coded v1 byte counts.
- The active GLSL shader still reflects only input locations 0/1. ABI manifest
  schema v2 separately records reflected shader inputs and pipeline attributes
  0–3; locations 2/3 are data channels not yet consumed by GLSL.
- Frame UBO (160 bytes), material push constants (32 bytes), descriptor
  layout, shader source, push-constant semantics, mesh topology/index winding,
  draw ordering, depth/blend/cull state and renderer resource ownership are
  unchanged.

### Impact and validation

- Vertex storage increases from 24 to 48 bytes per mesh vertex. This doubles
  packed vertex payload and upload traffic for the same inventory; no
  performance benefit is claimed. Measure memory and upload duration on target
  Mali hardware before considering split streams or further packing.
- Current GLSL does not sample UV or consume rest-wale/stretch, and this change
  does not establish any visual material response. No denier-derived opacity,
  pore size, yarn diameter, transmission, IOR or roughness is inferred.
- Host fixtures cover UV/height/wale/stretch mapping, runtime ABI version
  query and failure-atomic rejection of non-finite UV/height/stretch. The
  core host runner links `scene_abi.c`; the complete tests/checker/build still
  must be run for the current branch.

## 26. 2026-12-25 Vulkan scene ABI-v3 and provisional HOSIERY reflection

The 48-byte ABI-v2 vertex stream is unchanged. The overall scene ABI is v3
because the std140 frame UBO now contains normalized camera-forward direction at byte 160 and
has a total size of 176 bytes. The CPU builder copies the normalized camera forward direction; the GLSL
fragment shader negates it for the constant orthographic view vector. The
vertex/fragment blocks use the same five-member layout. Material push constants remain 32 bytes.

The vertex shader consumes position, normal and layout auxiliary locations
0/1/3; UV location 2 remains bound but is not yet consumed. The vertex stage
passes world normal and rest-wale direction. The HOSIERY
fragment branch uses the orthographic camera-forward direction, a wale/course tangent frame, anisotropic
GGX distribution, height-correlated Smith geometry and Schlick Fresnel.
Opaque materials retain Lambert shading.

The current F0 and wale/course roughness inputs are provisional uncalibrated
appearance values. This stage does not implement knit-footprint filtering,
stretch-driven material response, yarn/fiber microstructure, pore transmission,
spectral absorption, shadow integration or calibrated 120D optical properties.
The alpha value remains a preview multiplier.

The successful saved Debug build/device logs predate ABI-v3. The new source must
pass the pinned NDK GLSL compiler, SPIR-V 1.3 validator, reflection checker,
host tests, Debug/Release build and physical-device image comparison before
being accepted. Detailed layout and ownership contracts are in
`docs/android/IMPLEMENT_DETAIL.md` §22.15–22.16; actual evidence is in
`docs/android/WORK_STATUS.md`.


## 27. 2026-12-25 UV-based HOSIERY knit-footprint aggregation

- Activate the existing 48-byte scene vertex ABI's UV attribute at location 2; the vertex stage forwards it at varying location 3. The C vertex layout, vertex-pipeline attribute descriptions, frame UBO and material push-constant layout are unchanged. Scene ABI remains v3; the SPIR-V stage-interface manifest schema becomes v4.
- The HOSIERY fragment branch derives two provisional periodic phases from the existing leg UV chart: course/loop uses the legacy chart frequencies 242/660; wale/rib uses 189/82. These values are visual starting priors copied from the legacy chart audit, not values inferred from 120D or measured yarn construction.
- Fragment-space `fwidth` attenuates the fundamental and second harmonic independently. The resulting per-lane mean and variance proxies feed a subtle base-color modulation and separate wale/course roughness broadening. The variance is an analytic low-order footprint estimate, not exact integration of the original discontinuous legacy bands.
- The existing anisotropic GGX/Smith/Schlick reflection structure and provisional F0 remain; alpha/straight-alpha blend, preview opacity, far/near leg order, back/front passes, depth state and frame profiling are unchanged. No pore fraction, physical transmission, fiber scattering, yarn shadow or stretch-driven optical response is claimed.
- Updated SPIR-V interface reflection and the Android source checker to require the active UV path and the new footprint moment calculations.
- Recursive impact review found no C ABI, geometry generation, GPU upload, descriptor, pipeline-layout, render-pass, synchronization, frame-slot, CPU simulation, touch/picking, asset-package or Windows/D3D11 change.
- Validation boundary: source and documentation updated only. The pinned NDK `glslc`, `spirv-val`, SPIR-V reflection, host tests, environment checker, Debug/Release APK builds and real-device captures must be run against this commit; the existing logs/image describe the pre-change baseline.


## 28. 2026-12-25 isolate project warnings from NDK native_app_glue

- tests/compile.log contains 26 Clang warnings, not compilation errors: two legacy no-prototype declarations, two unused source parameters, and 22 pointer-to-%p format-pedantic diagnostics in the NDK-owned glue source/header.
- The glue compile command inherited -Wall -Wextra -Wpedantic from global Application.mk:APP_CFLAGS. The same log records successful glue archive creation, libsilk_android.so link/install, APK ZIP alignment, v3 signing and final verification. No error:, make: *** or failed build status occurs.
- Remove global APP_CFLAGS. Put -std=c11 -Wall -Wextra -Wpedantic on silk_android's LOCAL_CFLAGS; keep APP_CONLYFLAGS += -O3 global. Project warnings remain enabled without imposing them on imported NDK glue.
- Environment checker rejects global APP_CFLAGS and requires the C11/warning flags on the app module's LOCAL_CFLAGS.
- No NDK source, app entry source, glue symbol retention, static linkage, linker flag or APK packaging logic is changed. Actual NDK rerun remains required to verify the warning-free result.

## 29. 2026-12-25 HOSIERY stretch-driven periodic lane weighting

The existing 48-byte ABI-v2 vertex stream already stores HOSIERY's legacy-derived
scalar in `auxiliary.w` alongside rest-wale xyz. CPU post-substep derived-data,
scene packing and fence-owned per-frame GPU geometry updates were audited; this
slice therefore adds no C field, buffer, descriptor, UBO or synchronization
change. The vertex shader forwards `auxiliary.w` through scalar location 4;
the fragment shader consumes it only in the draw-uniform HOSIERY branch.

The fragment value is clamped to [0, 5] for this appearance response. The
periodic mean starts from a 0.53 course / 0.47 wale blend and moves toward the
wale/rib mean by `0.55 * smoothstep(0.65, 1.8, visual_stretch)`. This transition
is audited against the legacy `silk.html` `stretchedKnit` expression, while
using the current footprint-filtered lane means rather than the legacy band
function. The value is not a measured strain, stress, constitutive parameter
or calibrated material property; no SI-unit interpretation is assigned.

Only the small periodic base-colour modulation receives the reweighted mean.
Roughness variance, F0, light, alpha/preview opacity, blend/depth state,
per-leg sorting and back/front passes are unchanged. Scene ABI remains v3 and
the vertex remains 48 bytes. The SPIR-V stage-interface manifest is schema 5;
the reflection checker now verifies location 4 as a 32-bit float scalar in
both vertex output and fragment input. The Android environment checker
requires these source and manifest contracts.

This is a source-level checkpoint only. The parent `tests/compile.log` and
`tests/debug.log` predate this varying. Re-run the pinned Vulkan shader
compiler/reflection, environment checks, host regressions, Debug/Release
APK builds, then compare matched near/mid/far device captures before treating
the response as visually accepted. No physical material claim is made.


## 30. 2026-12-26 Vulkan swapchain sRGB output and transparent-blend format gate

- The swapchain selector accepts only surface pairs in VK_COLOR_SPACE_SRGB_NONLINEAR_KHR and chooses VK_FORMAT_B8G8R8A8_SRGB before VK_FORMAT_R8G8B8A8_SRGB.
- Before accepting a candidate, query vkGetPhysicalDeviceFormatProperties and require optimal-tiling VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT plus VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT. The second bit is required by the existing transparent HOSIERY pipelines.
- Do not fall back to the first surface pair or silently choose UNORM with an sRGB nonlinear presentation colorspace. If no matching, blend-capable sRGB attachment is available, fail swapchain creation with an explicit diagnostic.
- Handle a single legacy VK_FORMAT_UNDEFINED entry only as a historical one-format wildcard with sRGB nonlinear colorspace; still choose/query a concrete sRGB attachment. Khronos records that this ambiguity was corrected in the Vulkan 1.1.111 specification update.
- Retain selected VkColorSpaceKHR in renderer state and log the actual format/colorspace. The Android source checker requires these contracts.
- sRGB attachment blending linearizes RGB destination values before blending and stores the result in sRGB encoding; alpha remains linear. This defines the current swapchain/output baseline only. It does not implement texture color-profile decode, tone mapping, HDR, transmission or complete color management.
- Recursive impact: swapchain selection precedes image-view/render-pass/framebuffer creation; the selected VkFormat remains the attachment format and VkColorSpaceKHR is passed into swapchain creation. No change to simulation, input, C scene ABI, shaders, descriptor/UBO, frame-slot synchronization, queue lifecycle or Windows/D3D11 code.
- Verification boundary: the saved 69-line compile log and 181-line device log predate this selector change. The previous shader checkpoint is build/device evidenced, but this WSI change itself still requires the pinned environment checker, Debug/Release builds, device run, selected-format log inspection and matched visual comparison.

## 31. 2026-12-26 Debug WSI output and NativeActivity teardown evidence

The saved 71-line `tests/compile.log` is later than the WSI sRGB selector source series and records `android_vulkan_smoke.c` compilation, native link, Debug APK alignment, v3 signing and ELF/payload audit success. The 271-line `tests/debug.log` records the target Mali-G57 device, Vulkan renderer initialization on window creation and resize recreation, stocking/skirt drag, two-finger camera takeover, and pause/stop/destroy events. The user reports that the Debug build succeeded and existing phone UI functions operate normally.

Two observability gaps remain in that saved session: the numeric swapchain format/colorSpace was emitted only to Android logcat rather than the app-owned debug file, and the file ends after `APP_CMD_DESTROY` without `SESSION_END`. The latter is not enough to infer a crash or teardown hang.

The next Debug-only diagnostic slice writes `SWAPCHAIN_OUTPUT_CONTRACT format=... color_space=...` to the app-owned log after successful swapchain creation. It also records the exit reason and markers after the Vulkan destroy call, jobs-shutdown block and core-destroy block, leaving the existing `SESSION_END` call last. The markers indicate that each call/block returned; they do not assert that every underlying destroy operation succeeded. The environment checker validates the logger and marker ordering.

This diagnostic-only source update does not change Vulkan selection, resource ownership, frame synchronization, rendering, shader code, ABI, simulation, touch input or Release behavior. Its own Debug/Release build and device verification are still pending; the currently saved logs predate this new diagnostic source. Keep the existing logs unchanged until actual new runs are captured.

## 32. Debug build source provenance

Every Debug／Release build must identify the source snapshot separately from toolchain and package settings. `scripts/build.sh` captures the exact Git `HEAD` commit and whether the working tree is `clean` or `dirty` before starting the build. The same values are written to `build-config.txt`; Debug ndk-build receives them as compile-time string macros, and the app-owned `debug.log` header records them before `SESSION_BEGIN`. If a direct ndk-build call omits the variables, the logger reports `unknown`.

The working-tree marker is deliberately coarse: `clean` means no tracked or untracked changes were reported by `git status --porcelain --untracked-files=all` at the capture point; `dirty` means one or more were present. It does not serialize the diff or claim that a dirty build can be reconstructed from the commit alone. This metadata is diagnostic provenance, not a build cache key or source-integrity guarantee.

The source-provenance addition does not change the NDK target, ABI, Android API level, optimization flags, shader pipeline, APK package/signing flow or Release runtime. Static checker assertions are necessary but do not substitute for a fresh Debug／Release build and device-log inspection.


## 33. 2026-12-26 Curvature-aware HOSIERY phase footprint and micro-normal

- Keep the existing course/wale periodic means and stretch blend. Derive each phase gradient analytically from `dFdx/dFdy(in_uv)) and the cosine-modulation chain rule.
- Estimate each screen-component footprint with the local phase-gradient magnitude plus a half-pixel second-derivative allowance for the cross-axis cosine. Bound each component by the smaller of that local curvature estimate and the global `|base derivative| + modulation-frequency × |UV derivative|` amplitude bound; take the Euclidean norm for the isotropic Gaussian filter. This avoids the unconditional L1 sum while retaining protection against local derivative cancellation.
- The curvature allowance assumes UV is locally affine over the fragment derivative quad. It does not bound perspective-induced variation of UV derivatives or perform exact pixel integration; retain matched target-device near/middle/far validation as the acceptance gate.
- Apply the existing Gaussian prefilter with `sigma=0.5` pixels: fundamental attenuation `exp(-2π² sigma² footprint²)`, and four times the exponent for the second harmonic. Keep attenuation fixed when differentiating the filtered signal; do not differentiate the footprint.
- Keep the location-5 world-position varying and cotangent screen-space slope construction. Guard degenerate projected area and non-finite slope length; retain provisional controls `SILK_HOSIERY_MICRO_HEIGHT_SCALE=0.00035` and `SILK_HOSIERY_MICRO_SLOPE_LIMIT=0.20`.
- For two-sided HOSIERY, construct the cotangent perturbation from the unflipped geometric normal, then negate the complete perturbed shading normal for `!gl_FrontFacing`. The cotangent slope is invariant under geometric-normal sign reversal; flipping only the base normal before applying that slope reverses the back-face yarn relief. Keep the existing back/front pipelines and draw order unchanged.
- Preserve geometric mesh, C vertex/frame ABI, scene ABI v3, descriptors, render passes, alpha/blend/depth state, simulation, input and resource ownership. Stage interface and manifest remain schema 7; no ABI version bump is needed. Measure the shared location-5 varying cost on Mali-G57.
- Acceptance requires fresh pinned SPIR-V 1.3 validation/reflection, Debug build/package and matched near/mid/far captures under fixed pose, stretch, camera, light, exposure and background. Screenshots without source provenance or controlled capture settings remain qualitative only; no physical optical calibration is claimed.


## 34. 2026-12-26 Deformation-following HOSIERY anisotropy axis

- UV.y is the leg chart's row/wale parameter: geometry generation stores UV.y = row_index / LEG_GRID_ROWS, and rest_wale is generated from adjacent rest-position rows. Do not treat this interpolated rest-space axis as the current deformed tangent during stocking interaction.
- Reuse the existing fragment derivatives of world position and UV to recover the tangent along increasing UV.y: sign(det) * (dUV.x/dx * dP/dy - dUV.x/dy * dP/dx), where det = dUV.x/dx * dUV.y/dy - dUV.y/dx * dUV.x/dy. Project against the geometric normal and normalize.
- Require finite, non-degenerate determinant and tangent length. Fall back to the existing location-2 rest-wale varying when the local UV Jacobian is degenerate; let the BRDF perform its existing projection against the final shading normal.
- Feed the recovered direction to the existing anisotropic GGX/Smith frame. Do not alter UV frequencies, phase filtering, micro-normal parameters, F0/roughness, alpha, BRDF energy terms, geometry, C/GLSL ABI, stage locations, descriptor/pipeline layout, render passes, transparency ordering, simulation, input or resource ownership.
- This is a local derivative-based material-coordinate reconstruction, not a yarn measurement or physical optical calibration. Acceptance requires a Debug build with SPIR-V validation plus matched rest-pose and dragged HOSIERY captures under the same camera, pose, light and exposure; compare highlight orientation as well as knit detail at near/middle/far distances. Measure Mali-G57 cost before retaining any performance-sensitive extension.
 

## 35. 2026-12-26 HOSIERY debug5 texture review

- Review `tests/test_hosiery_debug5_close.jpg`, `middle.jpg` and `far.jpg`: close and middle retain sufficiently fine knit-scale detail for a soft surface impression; the far view attenuates the finest pattern while retaining broad shading.
- Separate direct-light specular glints from the perceived fiber/knit texture. Do not classify bright highlights as defects without matching the light source and viewing geometry.
- Keep the current periodic UV frequencies, half-pixel Gaussian footprint filtering, micro-height scale `0.00035`, slope limit `0.20`, F0 and roughness unchanged. The available captures do not justify another frequency, an extra procedural fiber layer or a roughness adjustment.
- This is qualitative appearance review only. The reference JPG has no calibrated scale or capture metadata; no physical fiber/yarn dimensions or optical coefficients are derived. Individual filament geometry/scattering remains outside the current shader model.
- Future tuning requires matched pose, stretch, camera, light size/direction, exposure and background. A separate fiber-scale model must be footprint-filtered and justified independently of the existing knit-scale normal signal.


## 36. 2026-12-26 Bounded Android AImageDecoder CPU decode source slice

- Add an Android-only helper that decodes a caller-opened, manifest-approved `AAsset` into caller-owned `ANDROID_BITMAP_FORMAT_RGBA_8888` CPU memory. The helper does not own or close the `AAsset`; the caller closes it after the decoder has been deleted.
- Require explicit non-zero maximum encoded bytes, width, height and decoded bytes. Check the AAsset length before decoder creation, reject animated images, validate positive dimensions and dimension limits, query the decoder's minimum row stride, and overflow-check the final allocation before `malloc`.
- Preserve `AImageDecoderHeaderInfo_getDataSpace` exactly; it may be `ADATASPACE_UNKNOWN`. Do not request a dataspace conversion. This API does not expose arbitrary embedded ICC profile bytes; unknown dataspace must remain unknown, not be guessed as sRGB/linear. Record whether the source may contain alpha and request unpremultiplied output so the returned CPU buffer uses straight alpha.
- The caller zero-initializes `SilkAndroidDecodedImage` and releases it before reuse; the helper rejects an output still holding pixels. It publishes the output only after a complete decode; on failure it deletes the decoder and frees temporary memory. `silk_android_image_release` owns only the decoded CPU allocation and resets metadata.
- `android/jni/Android.mk` includes the new source and links the API 30+ public NDK `libjnigraphics.so`; the project minSdk 31 meets the API floor. `scripts/check_android_env.sh` schema advances from 3 to 4 and statically checks the source/header, compile/link entries, decoder cleanup, decode metadata/format/alpha/stride calls and output ownership guard.
- Recursive impact: no change to `src/resources.c` (Windows WIC/D3D11), portable core, scene ABI, Vulkan renderer/resource owners, shader/build graph, simulation, input, lifecycle, release/debug flags or asset-staging algorithm. No actual texture payload is added; `android/assets/textures/` remains empty. CPU decode is not Vulkan upload.
- This is source-only. The user requested no build or tests; checker, NDK compile/link, APK ELF audit and device decode are not run. The previous compile.log records checker schema 3 and cannot validate schema 4 or the new `libjnigraphics.so` DT_NEEDED entry. Phase 4 remains open until a new build/package and device run verify it, followed by separate Vulkan image upload and material integration.


## 37. 2026-12-26 Debug-only Vulkan texture-upload smoke

- Add a Debug-only device-initialization diagnostic that calls `silk_vk_scene_texture_create` with a 2×2 in-memory `VK_FORMAT_R8G8B8A8_UNORM` fixture. Its first row includes four padding bytes (`row_stride_bytes=12`, `pixel_size_bytes=20`) so the upload helper must repack rows before `vkCmdCopyBufferToImage`.
- Run only after the graphics device/queue exists and before scene GPU geometry initialization. The upload uses the existing graphics queue on the NativeActivity initialization thread, before the frame loop begins; it is not a per-frame operation and adds no queue concurrency.
- Verify the returned image view and `SHADER_READ_ONLY_OPTIMAL` layout, then destroy the unique owner immediately. If completion cannot be established, retain the owner in renderer state; retry destruction before destroying the device, and refuse to overwrite a renderer state whose device resources remain owned.
- Emit `TEXTURE_UPLOAD_SMOKE` success/failure/cleanup events only to the app-owned Debug log. A format/memory/upload failure is diagnostic and does not prevent the existing renderer from starting, unless unresolved ownership later prevents safe renderer recreation or teardown.
- This is an in-memory upload/create/destroy smoke only. It performs no AAsset open, AImageDecoder call, sampler/descriptor creation, shader sampling, readback, material binding, draw or visible change. It does not complete Phase 4.
- Recursive impact: no changes to `Android.mk` (the uploader translation unit is already present), `Application.mk`, build orchestration, asset staging/payload, scene ABI, shader/SPIR-V manifest, descriptor/pipeline layout, frame loop, simulation, touch/lifecycle state machine or Windows/D3D11 sources. `scripts/check_android_env.sh` advances to schema 6 to assert the Debug guard, in-memory padded-row fixture, create/destroy calls, invocation order and pending-owner cleanup before `vkDestroyDevice`.
- Source/checker implementation commit: `769b4427977b2f039a19a01740121b614a1da3a4`. The saved compile/device logs are from parent source revision `a6a23595d0d4d3ef7804e8ea397db3a05bead1e3`: the compile log proves the uploader translation unit was compiled/linked, but predates this smoke caller; the device log has no `TEXTURE_UPLOAD_SMOKE` event. This section remains unverified until a new schema-6 Debug build and device log are produced.


## 38. 2026-12-26 Debug-only AAsset decode-to-Vulkan upload smoke

- Extend the existing Vulkan initialization diagnostics with a Debug-only call that opens the fixed `textures/rgba8_upload_probe.png` asset through the Activity-owned `AAssetManager`, invokes the bounded `silk_android_image_decode_asset` helper, checks the 2×2 dimensions, opaque/straight-alpha contract and all expected RGBA pixel bytes, then passes the decoded row stride and CPU buffer to `silk_vk_scene_texture_create`.
- The diagnostic fixture is a 74-byte, 8-bit RGB PNG with no alpha channel or embedded color-profile chunks. Its pixels are a deterministic red/green/black/white byte pattern; it is not sampled or treated as HOSIERY material. The smoke chooses `VK_FORMAT_R8G8B8A8_UNORM` only as a byte-preserving upload test and logs the decoder dataspace without guessing or converting it.
- Decode limits are explicit: 4096 encoded bytes, 2×2 maximum dimensions and 64 decoded bytes. The caller closes the `AAsset` immediately after the decoder helper returns. The synchronous Vulkan upload completes before `silk_android_image_release`; the temporary image/view is destroyed immediately. If destruction cannot prove completion, the existing Debug pending-owner path retains the resource before device teardown.
- `scripts/build.sh` excludes this exact diagnostic asset from Release APK staging. `scripts/check_android_env.sh` advances to schema 8 and validates PNG signature/chunks/CRC/expected scanlines, Debug-only guards, limits, asset close, CPU-buffer release, upload/destroy/owner retention, no sampler/descriptor/draw calls, call order and Release exclusion.
- Recursive impact: `Android.mk` needs no change because decoder and uploader translation units are already linked. No shader, SPIR-V, scene ABI, vertex/frame/push-constant layout, descriptor/pipeline layout, simulation, geometry, input, frame loop, lifecycle or Windows/D3D11 source changes. Release native code remains free of the diagnostic function and the probe asset is not staged into Release APKs. `android/ASSETS.md`, README, IMPLEMENT_PLAN, IMPLEMENT_DETAIL, WORK_STATUS and LAST_WORK_REPORT are updated.
- Verification boundary: this is source/documentation only. The saved compile/device logs end at source revision `fb7dc7894443451045466d9b8f5661713bb538d6` and predate this call site, asset, checker schema 8 and Release filter. No checker, compiler, NDK build, APK package audit, install or device run was executed after the change; `TEXTURE_ASSET_UPLOAD_SMOKE` is not yet an observed device event. Phase 4 remains open.


## 39. 2026-12-26 AAsset diagnostic byte-fixture correction

- The saved schema-9 Debug build log (79 lines) and device log (229 lines) both identify source revision `b61a64cacaa68fb785a5f5ac1acbd6819da0770a`. Build, APK signing/alignment/audit and native compile/link succeeded for that snapshot. Four AAsset smoke attempts reached successful decode but failed at `decoded-pixel-values`; `upload_attempted=0`. The device log ends at `APP_CMD_DESTROY` without `SESSION_END`.
- The 2×2 RGB PNG contains red, green, black and white pixels. The RGBA/BGRA expected arrays in the smoke incorrectly used blue for the third pixel. Correct both arrays; do not alter the PNG, decoder, uploader or N32 byte-order handling.
- Advance the checker to schema 10 and derive both C expected layouts from PNG-inflated RGB scanlines, in addition to existing PNG chunk/CRC/format checks. A mismatch between asset and either C array must fail preflight.
- Recursive impact: Debug diagnostic fixture and static preflight only; the texture upload ownership path, Release asset exclusion, Android.mk, shader/SPIR-V, renderer ABI/draw/frame path, simulation, touch/lifecycle and Windows/D3D11 sources remain unchanged. No visible rendering behavior is changed.
- GitHub read-back verifies source/checker/doc content only. Schema-10 checker, Bash syntax, host tests, NDK build, APK audit and device upload smoke have not been run. Phase 4 remains open.
