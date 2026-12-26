# Last Work Report

日期：2026-12-26
Repository：einekuhmachtmuh/silk
Branch：native-armv8-dev

## 本輪工作

依 `docs/WORK_PROMPT.txt`、`docs/android/IMPLEMENT_PLAN.md`、`docs/android/IMPLEMENT_DETAIL.md` 與 `docs/android/WORK_STATUS.md` 繼續 Phase 4。讀取 Android legacy `SILK_REF.md` 與目前 `silk.html` 的相關 texture/shader 區段後，確認 legacy yarn tile 是描述性參考，不能冒充現有 Android material 或實測褲襪紋理。

完成以下 source/documentation 修改：

1. 在 `src/renderer/vulkan/android_vulkan_smoke.c` 加入 Debug-only `silk_android_vulkan_texture_asset_upload_smoke`。它透過 Activity `AAssetManager` 開啟固定路徑 `textures/rgba8_upload_probe.png`，以既有 bounded AImageDecoder helper 解碼，檢查 2×2 尺寸、opaque/straight-alpha contract、row stride、pixel buffer extent 與預期 RGBA bytes，再呼叫既有同步 `silk_vk_scene_texture_create`。
2. 解碼 helper 返回後關閉 AAsset；Vulkan synchronous upload 返回後釋放 CPU pixels；暫存 VkImage/view 隨即 destroy。若 cleanup 未能證明完成，沿用既有 pending texture owner，讓 teardown 在 `vkDestroyDevice` 前重試。診斷流程沒有 sampler、descriptor、sampling、readback 或 draw。
3. 新增 74-byte、2×2、8-bit RGB 診斷 PNG；選用 UNORM 是 byte-pattern upload test，不是 dataspace／材料色彩空間推斷。`scripts/build.sh` 將此單一資產從 Release staging 排除。
4. `scripts/check_android_env.sh` 升至 schema 8，增加 PNG chunk/CRC/scanline validation，以及 Debug guard、decode limits、AAsset close、CPU buffer release、Vulkan owner、call order、no-draw 與 Release exclusion 檢查。
5. 更新 `android/ASSETS.md`、README、IMPLEMENT_PLAN、IMPLEMENT_DETAIL、WORK_STATUS 與本報告。`Android.mk` 無需修改，因 decoder/uploader translation units 已列入 source list。未修改 `tests/compile.log` 或 `tests/debug.log`。

## 最新既有證據（早於本輪 source change）

- `tests/compile.log`：102 行，blob `d8686dd16716319d167ddeccc3be6d3631fd1022`；記錄 source revision `fb7dc7894443451045466d9b8f5661713bb538d6`、working tree dirty、checker schema 7、NDK r30／API 31／arm64-v8a、SPIR-V ABI validation、NDK native compile/link、APK alignment/signing 與 APK/ELF audit 成功。
- `tests/debug.log`：217 行，blob `5d58e686f7320b34ebb991fa6af105ed52d5bae7`；Build revision 同為 `fb7dc7894443451045466d9b8f5661713bb538d6`，共 4 筆舊版 `TEXTURE_UPLOAD_SMOKE status=success`。另有 renderer/swapchain、touch/camera takeover 與 lifecycle events。
- 兩份 log 的 source revision 現在一致；device log 沒有 `SESSION_END` 或 core-destroy marker。最後清理事件不足以判斷 crash，也不足以宣稱完整正常退出。
- 使用者回報最新既有畫面功能正常；本輪未新增實機截圖。

## 驗證界線與未完成事項

本輪只進行 GitHub source/documentation edits 與 read-back。沒有在目前工作環境執行 schema-8 checker、host tests、Clang/NDK compile/link、APK staging/signature/ELF audit、install 或 device test。故不能宣稱新 AAsset decode/upload smoke 已編譯或成功執行；現有 logs 僅涵蓋上一版 in-memory upload smoke。

本輪仍未完成 Phase 4：沒有 hosiery/product texture、正式 asset manifest、sampler、material descriptor/binding、shader sampling/draw、skin/yarn shadows、完整色彩管理或光學/物理校準。新 diagnostic PNG 不代表材料資產或可見畫面改變。
