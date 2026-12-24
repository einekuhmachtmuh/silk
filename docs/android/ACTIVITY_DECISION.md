# Android Activity 架構評估：NativeActivity 與 GameActivity

## 1. 本次決策範圍

目前保留 **NativeActivity + NDK android_native_app_glue**，不啟動 GameActivity migration，也不把 GameActivity 設為正式 app 的預設方向。這是依目前已定義的 app scope、no-Java/no-Dex 手動 APK pipeline 與現有 native C scaffold 作出的暫行工程決策；不是宣稱 NativeActivity 在所有方面優於 GameActivity。

GameActivity 保留為有明確需求時才重新評估的替代方案。重新評估必須提出可驗證的功能需求與 prototype evidence，不能只因官方推薦句子就更換。

本評估依據 Android Developers／Android NDK 官方文件。沒有實機 input latency、frame time、APK size 或 lifecycle benchmark，因此不對兩者作性能優劣宣稱。

## 2. 專案相關條件

目前已固定或已可從 branch source 確認的條件：

- app logic 與 simulation core 以 C11 為主；不以 Java/Kotlin 重寫 scene、physics、picking 或 renderer。
- renderer 目標為 Vulkan 1.1；主要畫面由 native renderer 使用 Android window/surface。
- 使用者互動以 touch picking、hosiery/skirt drag、camera orbit/pan/zoom 為主；沒有已定義的文字輸入需求。
- 沒有已定義的 ActionBar、Fragment、Jetpack UI、WebView、廣告或其他 Android overlay UI 需求。
- build policy 是 ndk-build + scripts + SDK Build-Tools 手動 APK packaging；目前不使用 Gradle/AGP。
- 目前 native scaffold 使用 NDK android_native_app_glue，並以單一主要 `libsilk_android.so` 為目標。
- 專案尚未完成 Android input/lifecycle/Vulkan renderer，因此不能以現有 scaffold 宣稱任一 Activity 已通過實機驗收。

這些條件使「零自訂 Java Activity／DEX」有直接價值；GameActivity 的 UI、text-input 與 Jetpack 優勢目前沒有對應的既定需求。

## 3. 官方文件所述差異

| 面向 | NativeActivity | GameActivity | 對本專案的含意 |
|---|---|---|---|
| Activity／Java 層 | Android framework 內建 `android.app.NativeActivity`；manifest 宣告即可使用，不必自行 subclass。 | Jetpack library；需在 manifest 指向一個繼承 `com.google.androidgamesdk.GameActivity` 的 Java Activity class。 | NativeActivity 不需本專案 Java class；GameActivity 會增加 Java class、DEX 與 AAR dependency。 |
| JNI／native bridge | NativeActivity 的 framework JNI 部分由 Android OS 提供；app 將 NDK `native_app_glue` 與自己的 native code 編入 app library。若真的需要 Java API，仍可自行使用 JNI。 | GameActivity 的 Java component、JNI bridge、GameActivity native code／native_app_glue 與 app native code 必須整合；官方要求三部分 native code 建構在同一 library。 | GameActivity 將 JNI bridge 的工作封裝好，但不是「沒有 JNI」；NativeActivity 對目前無 Java API 需求的 scope 更直接。 |
| C/C++ build | NDK `android_native_app_glue` 可由 ndk-build import，與 app native code 一起連結。 | AAR 含 Java component 與 C/C++ native implementation；1.2.2 以上提供官方建議的 static library，也可取得 source。Native glue 必須換成 GameActivity 版本，不可同時保留 NDK 版。 | 不必因 GameActivity 必然導入 Gradle；官方 migration guide 明確要求 ndk-build 使用者對應成 ndk-build 步驟。但目前 scripts 仍須新增 AAR 解包、Java/DEX、native library integration 與依賴處理。 |
| 輸入 | NativeActivity 使用 `InputQueue`／NDK `AInputEvent` 路徑。 | 使用 `android_input_buffer`；透過 `android_app_swap_input_buffers()` 取得自上次 polling 後的事件。 | 兩者 API 不同，不能把現有 InputQueue code 原封不動搬過去。GameActivity 的 buffer API 是另一套事件交付方式，不是已證明較低 latency 或較適合本專案 gesture semantics。 |
| 預設 input filter | 依 NativeActivity／NDK input queue 處理裝置事件。 | GameActivity 的 native_app_glue 預設只接受 touchscreen motion events；若需其他來源須設定 filter。 | 目前 touch-first scope 不構成切換理由；若將來支援 mouse/stylus/game controller，兩邊都要明確驗證來源與事件語意。 |
| Window／UI composition | framework NativeActivity window；native code 取得 ANativeWindow。 | 以 SurfaceView render，官方指出較容易與其他 Android UI 元件整合。 | 兩者均可作 Vulkan Android surface 的 native window source。專案目前沒有 overlay UI，因此 SurfaceView 的整合優勢尚未被使用。 |
| Text input | 沒有 GameActivity 內建的 GameTextInput integration；若有需求須自行接 public Android API／JNI 或 UI bridge。 | 整合 GameTextInput，簡化 soft keyboard/text input。 | 專案目前沒有文字輸入控制，因此不是當前必要功能。 |
| Jetpack | NativeActivity 本身不是 AppCompatActivity。若需 Android UI／Jetpack，可另加 Java/Kotlin 層。 | 繼承 AppCompatActivity，可使用 ActionBar、Fragment 等 Jetpack 元件。 | 目前沒有 Jetpack UI scope；若未來加入設定頁、檔案選擇或其他 native 畫面外 UI，應重新評估。 |
| Release／maintenance | Android framework API，跟隨 Android framework release cycle；官方 GameActivity 說明以通常約每年一次作對比。 | Jetpack library，更新頻率較高；官方說明以通常約每兩週一次作對比。 | GameActivity 有較快取得功能與修正的優勢；同時 app 需自行 pin／更新 AAR 與整合版本。不能只把更新頻率視為純收益。 |
| Event-loop threading | NDK `android_native_app_glue` 將 callbacks/input 移至自己的 native thread 與 looper，避免 callback 阻塞 UI main thread。 | GameActivity 也使用其 native_app_glue；官方架構說明指出 native side 主要在獨立 native thread polling。 | 兩者都不是「Activity lifecycle 自動等於 app 自己的 main loop」；必須定義 thread ownership、command handoff、shutdown 與 renderer thread。 |

## 4. 跨語言成本分析

### NativeActivity

- 專案不必建立自有 Java/Kotlin Activity class，也不必為此產生 app DEX；這不代表 app process 不經 ART 或完全沒有 Java framework code。Android NDK 文件明確指出 NativeActivity app 仍在 VM 中執行。
- Android framework 的 NativeActivity 已負責 Activity 與 native entry 的 framework bridge；framework 內部 JNI 不需由 app 再打包一份。
- 使用 NDK `android_native_app_glue` 時，NDK 提供的 C helper 會把 lifecycle/input callback 轉成 native event loop；目前的 `android_main(struct android_app *)` 正是此模型。
- 如果日後需要 Android public Java API，仍可在 native code 使用 JNI，或增加極薄 Java/Kotlin helper；NativeActivity 並沒有禁止 JNI。
- 代價是自行維護 native event loop 與 input/lifecycle adapter；未來若 UI 需求變多，可能需要增加 Java/Kotlin Activity/UI 層，並重新整理 ownership，而不是把 desktop-style loop 當成完整 Android app architecture。

### GameActivity

- GameActivity 讓 app 不必自行從零撰寫 Activity-to-native JNI event bridge；這是它降低 JNI 維護成本的主要價值。
- 但它本身仍有 Java Activity class、AAR Java code 與 JNI/native glue；其 native component 必須與 app native code 一起建構。
- 對 C11 專案而言，app core 不必改寫成 C++，但需要整合官方 C/C++ bridge/static library 或 source；native link driver、C/C++ ABI boundary、C++ runtime dependency（若最終 ELF 需要）都必須 audit。
- AAR 的 Java component 必須進入 DEX。現行 pipeline 只有 AAPT2 resource/manifest、NDK .so、zipalign、apksigner，沒有 Java compilation、D8/desugaring、AAR dependency resolution 或 AAB tooling。若不引入 Gradle/AGP，就必須由 scripts 明確管理 AAR 解包、Java/DEX、manifest/resources、transitive dependencies、版本 pin 與 license/package audit。
- 因此 GameActivity 的主要成本不是每次 C function call 必然很慢，而是增加跨語言 integration/build/package/version surface。官方文件沒有提供可直接套用於本專案的 JNI overhead 或 frame-time 數字；不可據此推斷性能差異。

## 5. 官方建議為何看似不同

Android Game Development Kit 的 GameActivity 文件明確建議新遊戲與 C/C++ intensive applications 使用 GameActivity，理由是它提供更現代的 SurfaceView、input buffer、GameTextInput、Jetpack/AppCompatActivity 整合，以及比 framework NativeActivity 更快的 library release cycle。

另一方面，Android NDK 官方 sample 的 README 警告：NativeActivity 與 GameActivity 都把 Android Activity lifecycle 轉成類似 desktop `main()` + polling event loop 的模型；對多數 app，建議使用 Java/Kotlin AppCompatActivity，再以 JNI 連接 native code，避免 app 成熟後又把 glue loop 重新轉譯回 Activity 模型。該 README 也指出 GameActivity 相較 NativeActivity 更容易日後加入 Java code，且對既有 native glue 有 source-compatibility 方向。

這兩種建議不是可互相抵銷的性能結論：
- AGDK 文件聚焦 C/C++ intensive game／real-time app 的整合便利性。
- NDK sample README 聚焦一般 Android app architecture、UI/framework integration 與長期 Activity model。
- 本專案確實是 C-heavy、real-time、single native renderer app；但目前沒有 Android UI、text input、Jetpack 或 Java API 功能需求。因此 GameActivity 的官方優勢存在，卻尚不足以抵銷目前增加的 AAR/DEX/native integration 成本。
- 若未來 Silk 轉為需要大量 Android UI/framework integration，NDK sample 所建議的 AppCompatActivity + JNI 也應列入比較；選擇不必限定為 NativeActivity vs GameActivity 二選一。

## 6. 專案適配結論

**目前保留 NativeActivity。** 理由是：

1. 與目前 C11-only app logic、touch-first input、single Vulkan surface、無文字輸入／overlay UI 的 scope 相符。
2. 已有 NDK `android_native_app_glue` scaffold；不必為未使用的 UI/text/Jetpack 功能引入 AAR 與 Java/DEX packaging。
3. 符合目前 ndk-build + manual SDK packaging 的工具策略；不需要把「不使用 Gradle」當成永遠不能用 GameActivity 的理由，因官方文件允許 ndk-build 對應整合，但需增加 scripts 與 dependency audit。
4. 沒有官方證據顯示 GameActivity 能改善本專案 Vulkan rendering throughput、JNI event latency、touch drag precision 或 sustained performance；這些必須以相同裝置、相同 input trace、相同 renderer build 做實測。
5. 保留 platform adapter boundary，避免將 `android_app`、`AInputEvent` 或 NativeActivity types 洩漏到 simulation/core；如此未來切換 Activity 只需替換 adapter/build/package layer。

此決策是「目前不遷移」，不是「永遠不使用 GameActivity」。重新評估的明確觸發條件：
- 需要與原生 Android UI／Jetpack components 共存；
- 需要內建 GameTextInput／soft keyboard flow；
- NativeActivity input queue 在實機上有可重現、可量測且 GameActivity buffer 能解決的缺陷；
- framework NativeActivity 的 lifecycle/input limitation 造成可重現的維護或功能問題；
- GameActivity 的更新修正對實際使用 API 有直接價值，且其 AAR/DEX/native dependency cost 已完成 audit。

## 7. 後續實作要求

- 現階段 manifest 必須宣告 `android.app.NativeActivity`，`android:hasCode="false"`；`android.app.lib_name` 必須對應 `libsilk_android.so`。
- native entry 使用 NDK `android_native_app_glue`；不得混入 GameActivity 的 glue/header/source。
- 把 input events 轉成平台中立的 pointer/gesture records；core 不依賴 `AInputEvent` 或 `android_app`。
- 把 lifecycle/window command 轉成 platform-neutral state transitions；Vulkan surface 僅由有效 ANativeWindow 建立。
- 任何未來 Activity migration 都必須更新 manifest、Java/DEX/AAR package flow、native glue、Android.mk、ELF dependencies、input/lifecycle tests 與本文件；不可只改 manifest class name。

## 8. 官方來源

1. Android Developers, **GameActivity**：https://developer.android.com/games/agdk/game-activity
2. Android Developers, **Get started with GameActivity**：https://developer.android.com/games/agdk/game-activity/get-started
3. Android Developers, **Migrate from NativeActivity**：https://developer.android.com/games/agdk/game-activity/migrate-native-activity
4. Android Developers, **Android NDK: Concepts**：https://developer.android.com/ndk/guides/concepts
5. Android Developers, **NativeActivity API reference**：https://developer.android.com/reference/android/app/NativeActivity
6. Android NDK Samples, **native-activity/README.md**：https://github.com/android/ndk-samples/blob/main/native-activity/README.md
7. Android Developers, **R.style**（Theme_Material_NoActionBar，API 21 起）：https://developer.android.com/reference/android/R.style
