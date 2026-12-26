# Last Work Report

日期：2026-12-26
Repository：einekuhmachtmuh/silk
Branch：native-armv8-dev

## 本輪工作

先讀取 docs/WORK_PROMPT.txt，再核對 docs/LAST_WORK_REPORT.md、docs/android/WORK_STATUS.md、docs/android/IMPLEMENT_PLAN.md、docs/android/IMPLEMENT_DETAIL.md、tests/compile.log 與 tests/debug.log。另讀取目前 Android decoder、Vulkan texture uploader、asset contract/build staging/checker，以及 docs/android/legacy/SILK_REF.md 與 silk.html 中相關 yarn/texture/shader 區段。Legacy Data URI/procedural textures 僅作行為參考，沒有冒充現有 Android product asset。

### 先前實作的實際結果

- tests/compile.log：78 行，blob 1bbc314d687477e6011ab10cf6190ec33c32d986；記錄 source revision 19e7d6dd30ed77e426971f1d0fad6e47f5b35b14、checker schema 8、NDK r30／API 31／arm64-v8a、SPIR-V ABI validation、NDK native compile/link、Debug APK package、alignment、v3 signing 與 APK/ELF audit 成功。
- tests/debug.log：279 行，blob c5a290bd44fd0b6ae20e287f0bcef0c2e139848e；embedded source revision 與 compile log 一致。記錄 2 筆舊版 in-memory TEXTURE_UPLOAD_SMOKE success，另有 2 筆 TEXTURE_ASSET_UPLOAD_SMOKE 在 decoded-pixel-values 失敗，兩筆皆 decode=0、decoder=0、upload_attempted=0。
- 這些 log 表明 AAsset/AImageDecoder 已成功完成，dimensions/alpha/stride checks 已通過；舊版固定 RGBA byte comparison 失敗，Vulkan upload 並未呼叫。事件的 vk=-3 是 upload result 初始值，不能解讀為 Vulkan operation failure。
- device log 無 SESSION_END；只留下 EXIT_CLEANUP_BEGIN 與 Vulkan destroy call returned，故不推斷 crash 或完整正常結束。使用者回報既有實機畫面功能正常；本輪沒有新增實機圖。

### Source 修正

1. src/renderer/vulkan/android_vulkan_smoke.c：將診斷 fixture 的預期輸出拆成完整 RGBA 與 BGRA 兩種排列；只有唯一排列匹配時才選擇 R8G8B8A8_UNORM 或 B8G8R8A8_UNORM。非匹配或 ambiguous output 仍失敗，會先複製並記錄第一個 pixel 的實際 bytes，再釋放 decoded CPU pixels。
2. src/renderer/vulkan/scene_texture_upload.c/.h：accepted format 擴充為 R8G8B8A8 與 B8G8R8A8 的 UNORM/SRGB；既有 format-feature/image-format-property checks、staging、copy、barrier、fence 與 cleanup ownership 不變。Caller 必須使 VkFormat 同時符合 source byte order 與 color-space semantics；helper 不 swizzle、不轉色。
3. src/platform/android/android_image_decode.h：明確記錄 ANDROID_BITMAP_FORMAT_RGBA_8888 請求不代表 helper 會產生 canonical RGBA byte order；Android framework-native N32 memory 可能是 RGBA 或 BGRA。
4. scripts/check_android_env.sh：checker schema 8→9；新增 RGBA/BGRA fixtures、分類、相應 UNORM format selection、未知 byte diagnostic 及 B-format accepted-list checks。
5. 更新 android/ASSETS.md、README.md、docs/android/IMPLEMENT_PLAN.md、docs/android/IMPLEMENT_DETAIL.md、docs/android/WORK_STATUS.md 與本報告。未修改 tests/compile.log 或 tests/debug.log。

### 根因所依據的技術文件

檢視的 AOSP ImageDecoder implementation 將 ANDROID_BITMAP_FORMAT_RGBA_8888 映射至 Skia kN32_SkColorType；Skia 文件將 kN32 描述為依目前 build configuration 選取的 native 32-bit ARGB color type，可能對應 BGRA 或 RGBA。因此原始 caller 把 enum 名稱直接當成固定記憶體 byte order 的前提不成立。舊 debug log 沒保存首像素 bytes，所以不能宣稱測試裝置實際是哪一種排列；新 smoke 會以 fixture 比對後直接記錄。

## 遞迴影響檢查

- AImageDecoder allocation/error cleanup、AAsset close 時機、CPU decoded pixel ownership 與 dataspace preservation 均未變更。
- Vulkan uploader 只擴充可接受格式，仍依 device format feature 與 image format properties 判斷可用性；staging/copy/barrier/fence/pending-cleanup ownership 未改。
- Debug diagnostic 仍於初始化路徑執行，成功後立即 destroy temporary VkImage；不建立 sampler/descriptor、不 sample/readback/draw。
- Release asset exclusion、Android.mk、shader build/staging、scene C/GLSL ABI、SPIR-V、draw pass、frame loop、simulation、camera/touch input、NativeActivity lifecycle 均未變更。
- Windows WIC/D3D11 resources、portable core 與其他 platform code 未變更。
- Production texture、runtime asset manifest、sampler/material descriptor/binding、sampling/draw、skin/yarn shadows、完整 color management 與 visual/physical acceptance 仍未完成。

## Commit 與驗證界線

Source correction commit: e874c416a57cae70b6b1b8f745015b916741be0b

本輪只使用 GitHub source edit/read-back；沒有在本環境執行 schema-9 checker、host regression、Clang/NDK compile/link、APK audit、install 或 Android device test。現有 build/device logs 都早於此 correction，不得當成本輪新程式的 build/runtime PASS。Phase 4 仍未結案。

## 來源

- Android Developers, Bitmap — Android NDK: https://developer.android.com/ndk/reference/group/bitmap
- Android Open Source Project, native/graphics/jni/imagedecoder.cpp: https://android.googlesource.com/platform/frameworks/base/+/adb9ce4ffe87c91cd0cc35ac1d30bc17ce316661/native/graphics/jni/imagedecoder.cpp
- Skia, SkColorType.h: https://android.googlesource.com/platform/external/skia/+/5f5b6196c31388392f62f99d20eaf1f7a83c9a17/include/core/SkColorType.h
- Khronos Vulkan Documentation Project, Formats: https://docs.vulkan.org/spec/latest/chapters/formats.html
