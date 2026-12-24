# 本輪工作報告（2026-12-24：Android Vulkan／GLSL 規畫深化）

## 結論

已重新閱讀 native-d3d11-stable-0.0/docs/WORK_PROMPT.txt、native-armv8-dev 的 Android Plan／Detail、工作狀態、既有報告及兩份 Windows baseline logs；重新核對 Android 12 CDD、GameActivity、Vulkan synchronization/render pass、mobile GPU best practices 與 Khronos GLSL for Vulkan 資料。

已更新：
- docs/android/IMPLEMENT_PLAN.md：補入 mobile GPU optimization policy、tile-based memory traffic、thermal sustained performance、renderer resource lifetime 與 build/profiling gates。
- docs/android/IMPLEMENT_DETAIL.md：補入 Vulkan 1.1 synchronization contracts、binary semaphore/fence lifecycle、non-coherent memory、image layout、SPIR-V/GLSL compilation、ABI/reflection、derivatives、subgroup 與 feature gates。
- docs/WORK_PROMPT.txt：改寫為 Android 12 AArch64 Vulkan／GLSL branch 提示，移除 Windows D3D11 build／HLSL workflow 作為本 branch 規範，並明確區分舊 logs。
- docs/VULKAN_GL_OPT_GUIDE：新增快速優化指引。
- docs/D3D_11_1_OPT_GUIDE：刪除，避免與新 branch graphics target 混淆。
- docs/android/WORK_STATUS.md：記錄本輪規畫工作與未執行驗證。

## 查證後的決策修正

1. Android 12 CDD §7.1.4.2 對有 screen/video output 的裝置使用 SHOULD 支援 Vulkan 1.1；不是 unconditional MUST。因此 Vulkan 1.1 是本專案選定的最低 renderer baseline，啟動仍必須 query device API version、extensions、features、limits、queue、surface 與 formats。
2. GameActivity 是 Android 官方建議的新 C/C++ intensive app 選項，但包含 Java-side component／native glue；「減少 wrapper」不能解讀為 APK 無 framework wrapper。
3. Vulkan 1.1 baseline 不可未經 extension/core-version gate 使用 Synchronization2、timeline semaphore、dynamic rendering 等較新功能。baseline synchronization 使用 pipeline barriers、binary semaphores 與 fences。
4. Mobile GPU optimization 不可假設所有 Android GPU 都是 tile-based；必須按 render graph 驗證 load/store、transient attachments、DRAM traffic、transparent overdraw、thermal state 與 sustained performance。
5. GLSL 是 shader source language，SPIR-V 是 intermediate representation，Vulkan 是 host API；GLSL #version 不能單獨決定 Vulkan target environment。建置須明確 target Vulkan 1.1，並驗證 SPIR-V capabilities、descriptor/push-constant/vertex/storage ABI。

## 既有測試紀錄的適用範圍

tests/compile.log 與 tests/debug.log 保留為 Windows D3D11 baseline。它們可描述舊 branch 的編譯、regression、D3D11 FL 11_1 runtime 與 profiler scopes；不能證明 Android NDK build、SPIR-V validity、Vulkan pipeline creation、APK packaging、Android lifecycle 或任何 Android GPU performance。

## 遞迴影響與未執行項目

本輪只修改規畫文件／工作提示／快速指引，未修改 C source、HLSL、assets、Windows tests、Android build files 或 runtime code。未執行 Android NDK/CMake/Gradle build、glslc／spirv-val、APK/AAB audit、Vulkan validation layer、Android 12 實機、視覺比較或性能測試。故本輪沒有 source/build/runtime PASS 可報告。

下一步應先指定實際 Android 12 arm64 device（GPU vendor/model/driver），鎖定 NDK／AGP／GameActivity／shader compiler 版本，建立最小 CMake/Gradle target 與 Vulkan capability probe，再進入 core compile closure 和 shader ABI manifest。
