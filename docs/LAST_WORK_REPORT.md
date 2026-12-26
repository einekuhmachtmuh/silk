# Last Work Report

日期：2026-12-26
Repository：einekuhmachtmuh/silk
Branch：native-armv8-dev

## 本輪工作

依 docs/WORK_PROMPT.txt 恢復工作狀態，檢查 IMPLEMENT_PLAN／IMPLEMENT_DETAIL／WORK_STATUS、README、Android asset contract、AImageDecoder、Vulkan texture uploader、Debug smoke、source checker、Release asset staging，並完整讀取現存 tests/compile.log 與 tests/debug.log。使用者回報既有實機畫面功能正常；本輪沒有新增截圖，也未將該回報當成本輪 source change 的驗證。

### 既有 build/device evidence

- tests/compile.log：79 行，blob 07a52dcc817dcc482598435a8da65759ea1b616a。source revision b61a64cacaa68fb785a5f5ac1acbd6819da0770a、checker schema 9、NDK r30／API 31／arm64-v8a。記錄 SPIR-V ABI validation、NDK C compile/link、Debug APK packaging、alignment、v3 signing 與 APK/ELF audit 成功。
- tests/debug.log：229 行，blob ef12a044d245d6a9d0e1f2fc6bf4cb0b625c94fb。同一 embedded revision，目標裝置 Xiaomi 22041219NY／Android 12 API 31／Mali-G57 MC2／Vulkan 1.1.177。記錄 in-memory padded-row upload smoke success，以及四次 TEXTURE_ASSET_UPLOAD_SMOKE 失敗於 decoded-pixel-values；每次 decoder success、upload_attempted=0、首像素 ff0000ff。Log 最後為 APP_CMD_DESTROY，沒有 SESSION_END。
- 因 upload_attempted=0，事件中的 vk=-3 是 uploader 尚未呼叫時的初始化值，不是 Vulkan upload error。沒有從缺少 SESSION_END 推斷 crash 或完整正常退出。

### 根因與實作

- 直接解析 74-byte PNG 並比對 checker 解壓後 scanlines，確認 texels 為 red、green、black、white。當時 android_vulkan_smoke.c 的 RGBA 和 BGRA expected arrays 把第三個 texel寫成 blue，令兩種完整像素 layout 比對都失敗；錯誤不在 AImageDecoder 解碼或 Vulkan uploader。
- 修正 src/renderer/vulkan/android_vulkan_smoke.c 兩組 expected arrays，現在 red／green／black／white 像素分別有 RGBA 與 BGRA 對應。
- scripts/check_android_env.sh checker schema 9→10：保留 PNG signature、chunk CRC、IHDR 與 exact inflated-scanline 驗證，新增 Python source parser，從 PNG RGB scanlines 推導 RGBA/BGRA bytes，並逐一比對 C arrays。PNG 和 source fixture 任一端單獨改動都會令 preflight fail。
- 更新 docs/android/IMPLEMENT_DETAIL.md uploader format contract，明確列出 RGBA/BGRA UNORM/SRGB 並要求 caller 同時符合 byte order 與 color-space semantics；同步更新 README、ASSETS、IMPLEMENT_PLAN、WORK_STATUS 與本報告。

### 遞迴影響檢查

- 不改 PNG 本身、AImageDecoder API／allocation／dataspace／alpha／stride／cleanup、AAsset owner/close timing。
- 不改 Vulkan uploader 的 RGBA/BGRA UNORM/SRGB 支援、device format-feature 與 image-format-properties queries、staging repack、copy/layout barrier/fence、pending cleanup ownership。
- 不改 Android.mk、Release staging exclusion、manifest/package metadata、shader/SPIR-V、scene C/GLSL ABI、descriptor/pipeline、visible draw/frame loop、simulation、input、NativeActivity lifecycle 或 Windows WIC/D3D11 code。
- Smoke 仍是 Debug-only initialization diagnostic：沒有 sampler/descriptor、shader sampling、readback 或 draw；不影響既有畫面。
- AAsset 仍於 decoder helper 回傳後關閉；decoded CPU pixels 仍於 synchronous upload return 後釋放；未完成的 Vulkan owner 仍保留到可安全 cleanup，不能在 GPU work 可能 pending 時釋放。

## Commit 與驗證界線

- Source fixture correction：b173c19765cf16d1acc246b44d7cccdc5eb2fd63。
- Checker schema/PNG-to-C consistency check 最終修正：a7624ccf7ccc93b7e2bed36e72d924048195e100（前一個 schema-10 commit 為 825689204ea9a77d0ac7f4807451fa9a248ad70c）。
- 文件更新 commit：IMPLEMENT_DETAIL 28dadfcff900bc36603411175f250b284264e899；IMPLEMENT_PLAN 380fe4cfcd1fb63a74293bb8189c5efca7c1e50e；README c7f49f375086bbe29c346e6c806acd4d5f2af0a0；ASSETS ba28bce4e521a7a8125ce5276fd1ada557fbecf8；WORK_STATUS 465bc47927a99117bc0e9733f8c6feceb767a207。

本輪執行環境沒有 repository checkout、MSYS2 CLANG64、pinned Android NDK／SDK 或 adb device。故未執行 schema-10 checker、Bash syntax check、host regression、NDK Debug/Release build、APK package/ELF audit、install 或實機測試。既有 schema-9 build log 和四筆 runtime failure 均早於此修改，不可作為本次 arrays/checker correction 的 PASS。Phase 4 仍未結案。
