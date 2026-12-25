# 本輪工作報告（2026-12-25：Android SPIR-V runtime loader）

分支：`native-armv8-dev`

Implementation commit：e6899a8c9e9e251dee40d8e0a1a7a2df6152fd79  
https://github.com/einekuhmachtmuh/silk/commit/e6899a8c9e9e251dee40d8e0a1a7a2df6152fd79

## 結論

已把初始 scene shader ABI probe 的兩個 SPIR-V assets 接入 Android runtime：NativeActivity 將 `AAssetManager` 傳給 Vulkan smoke owner，loader 讀取 vertex／fragment modules 並呼叫 `vkCreateShaderModule`，模組由目前 `VkDevice` owner 管理，且於 device teardown 前銷毀。

**這不是 scene renderer，也不會恢復可視畫面。** 沒有 descriptor、pipeline、GPU geometry buffers、draw commands 或 per-frame render loop；目前畫面仍預期為 clear-only black screen。

## Source changes

- 新增 `src/renderer/vulkan/scene_shader_modules.h/.c`：使用 `AAssetManager_open` 讀取 `shaders/scene.vert.spv` 與 `shaders/scene.frag.spv`；檢查 asset size 上限、4-byte word boundary、SPIR-V magic、版本 1.3、ID bound 與 schema word，再呼叫 `vkCreateShaderModule`。
- Module pair 以 temporary state 建立；fragment module 建立失敗時銷毀已建立的 vertex module。CPU bytes 在建立 Vulkan object 後釋放。
- 修改 `android_vulkan_smoke.h/.c`：將 modules 納入 device owner；device 建立後載入；teardown 在 `vkDestroyDevice` 前銷毀；bounded surface/swapchain retry 傳遞同一個 asset manager 並為新 device 重新載入。
- 修改 `android_entry.c`：將 NativeActivity 的 `activity->assetManager` 傳入 smoke API，並檢查 activity/asset manager 可用性。
- 修改 `android/jni/Android.mk`：加入新 loader source。
- 修改 `scripts/check_android_env.sh`：檢查 loader files、Android.mk source registration、AAssetManager loading、VkShaderModule creation 及 NativeActivity call site。

## 影響範圍與資源生命週期

- 新增 source 只依賴 Android NDK Asset API、Android log 與 Vulkan API；沒有更動 portable CPU simulation、input ownership、scene geometry ownership 或 shader ABI layout。
- Asset manager 不被長期保留；load 是同步操作，manager 生命週期仍由 NativeActivity 控制。
- SPIR-V 資產在 APK 中既有的 `assets/shaders/` path 不變，未修改 build shader compiler/package scripts。
- Module handles 是 device children，device owner 在 device teardown 前釋放；partial create failure 不會留下單一 module。
- Surface recreation 目前會重建完整 device，因此 modules 隨 device 重建；沒有新增長生命週期 cache。

## 文件更新

- `android/ASSETS.md`：記錄 runtime asset path 與 loader 狀態。
- `docs/android/IMPLEMENT_DETAIL.md`：新增 §22.4，記錄檔案檢查、module ownership、retry 與 pipeline validation 邊界。
- `docs/android/IMPLEMENT_PLAN.md`：更新 Phase 4 的完成範圍與剩餘工作。
- `docs/android/BUILD_ENVIRONMENT.md`：更新目前 logs 的實際內容，區分 shader ABI build evidence 與本輪 loader 尚未驗證的事實。
- `docs/android/WORK_STATUS.md`：更新摘要與 §25 工作紀錄。
- `docs/LAST_WORK_REPORT.md`：本文件完整覆寫。

## Evidence and verification

- 已讀取 `docs/WORK_PROMPT.txt`、Android Plan/Detail、Vulkan optimization guide、legacy `SILK_REF.md)、實際 `silk.html` 相關 app source、現有 loader caller/owner/source graph，以及完整 `tests/compile.log` 和 `tests/debug.log`。
- 保存的 `tests/compile.log` 記錄 NDK 30.0.16248370、SDK Platform 31、Build-Tools 37.0.0；arm64-v8a Debug compile list 包含 `renderer_scene.c` 與 `scene_abi.c`，GLSL→SPIR-V 1.3／ABI reflection、兩個 APK SPIR-V assets、APK alignment、v3 signature 與 package/ELF checks 均有紀錄。它不包含本輪新增的 `scene_shader_modules.c`。
- 保存的 `tests/debug.log` 時間為 2026-12-25T01:27:14Z，記錄 Xiaomi 22041219NY／Android 12／Mali-G57 MC2／Vulkan 1.1.177、CPU scene startup、surface/swapchain smoke 與 resize recreation 成功、部分 input events，以及正常 `SESSION_END`。它沒有 shader-module creation 或 scene draw evidence。
- 本工作執行環境沒有 repository checkout、Android NDK／SDK／Build-Tools 或 adb。因此沒有執行本輪 shell checker、GCC/Clang、NDK Debug／Release build、APK packaging、install/launch 或 physical-device test。靜態 source review 不能替代編譯或實機驗證。
- `tests/compile.log` 與 `tests/debug.log` 均未修改；不得用其既有結果宣稱本輪 loader 已通過。

## Next gate

1. 在 pinned MSYS2 UCRT64／NDK 環境執行 `bash scripts/check_android_env.sh --build` 與 `bash scripts/build.sh debug`，確認新增 C source 可編譯並維持 APK SPIR-V entries。
2. 實機安裝 Debug APK，確認 vertex／fragment 的 `vkCreateShaderModule` log、resize recreate、pause/resume 與正常 teardown。
3. 接著建立 descriptor／pipeline layouts；再 pack/upload scene vertex/index buffers。第一個 frame preparation/draw change 必須同批加入 bounded Debug CPU scopes 與 fence-protected GPU timestamp ring。
