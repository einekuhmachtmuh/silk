# 工作報告：Vulkan RGBA8 image/staging upload source slice

日期：2026-12-26  
分支：native-armv8-dev  
起始 HEAD：4b9820002dd85bbb64725dc0814fca296398988f  
build/runtime evidence source revision：545bc5f60db515b66e37078ff1ccf782d321bf51

## 結論

依 `docs/android/IMPLEMENT_PLAN.md` Phase 4 與 `docs/android/IMPLEMENT_DETAIL.md` §8／§10，新增獨立的 Vulkan RGBA8 image/staging upload source owner。這是 CPU decode 之後的下一個資源生命週期切片，不是完整 asset/material integration；沒有新增 texture payload、sampler、descriptor、material binding 或 draw call。

既有 `tests/compile.log`（101 行；blob `6ee76d3d004e40df6fd306684976ae15715c9e59`）記錄 checker schema 4、NDK r30／API 31／arm64-v8a、`android_image_decode.c` compile、native link、APK alignment、v3 signing 與 APK／ELF audit。既有 `tests/debug.log`（183 行；blob `b1acefc4667011f2d54e97ada47dea497313012e`）記錄 Xiaomi 22041219NY／Android 12／Mali-G57 MC2／Vulkan 1.1.177 的 renderer、gesture 與 Activity lifecycle。兩份 log 是本輪 uploader 之前的 build/runtime evidence；debug log 沒有 decode/upload event。本輪沒有重新建置或上機。

## 實作內容

新增：

- `src/renderer/vulkan/scene_texture_upload.h`
- `src/renderer/vulkan/scene_texture_upload.c`

API／資源契約：

- `SilkVkSceneTexturePixels` 由 caller 提供 CPU pixels、byte size、row stride、extent 及明確 VkFormat；`SilkVkSceneTexture` 是 unique owner，不可 shallow-copy 或重複 destroy。
- 僅接受 `VK_FORMAT_R8G8B8A8_UNORM` 和 `VK_FORMAT_R8G8B8A8_SRGB`。Caller 必須根據已知來源色彩語意選擇格式；helper 不依 ADataSpace 推測 sRGB 或 linear、不轉換 pixels、不宣稱處理 arbitrary embedded ICC profiles。
- 驗證寬高、stride、required byte range、size overflow；查詢 optimal tiling sampled-image／transfer-destination format features，並呼叫 `vkGetPhysicalDeviceImageFormatProperties` 驗證實際 2D image usage／extent／sample-count 組合。
- Staging buffer 要求 HOST_VISIBLE、優先 HOST_COHERENT；CPU rows 從 decoder row stride 複製為 tightly packed rows。Non-coherent memory 在 unmap 前 flush offset 0／VK_WHOLE_SIZE。Image 使用 optimal tiling、TRANSFER_DST | SAMPLED，DEVICE_LOCAL 僅作 preferred flag。
- Dedicated transient command pool 建立 one-time primary command buffer；barriers 為 UNDEFINED→TRANSFER_DST_OPTIMAL、copy buffer-to-image、TRANSFER_DST_OPTIMAL→SHADER_READ_ONLY_OPTIMAL。最後一個 dependency 明確對應 transfer write → fragment shader read。Queue family 使用 IGNORED，要求 caller 傳入後續取樣會用到的 graphics queue；host queue access 由 caller externally synchronize。
- Dedicated fence 等待 upload submission 完成後才釋放 staging resources。Fence wait 錯誤時嘗試 queue-idle recovery；若仍不能證明完成，output 保留 pending cleanup handles，禁止 sample/bind，destroy API 可重試且在 completion proof 缺失時保留 handles，不直接 free 可能仍被 GPU 使用的物件。
- 成功輸出持有 VkImage、VkDeviceMemory、VkImageView、extent、format 與 SHADER_READ_ONLY_OPTIMAL layout。沒有 mipmap、sampler、descriptor、manifest entry 或 material binding。

## Build graph 與遞迴影響檢查

- `android/jni/Android.mk` 加入新 C source。
- `scripts/check_android_env.sh` schema 4→5，新增檔案存在、Android.mk 編譯來源、format feature、image format properties、copy、layout、flush、fragment read synchronization、fence wait 與 pending cleanup assertions。
- `scripts/build.sh` 已先執行 checker，再由 ndk-build 使用 Android.mk；build orchestration 不需修改。
- 更新 `docs/android/IMPLEMENT_PLAN.md` Phase 4、`IMPLEMENT_DETAIL.md` §10.2.1／§22.28、`android/ASSETS.md`、`docs/android/WORK_STATUS.md` 與本報告。
- 未改動 AImageDecoder source、Android lifecycle、scene ABI、vertex/frame/push-constant ABI、GLSL/SPIR-V、descriptor/pipeline layouts、renderer frame loop、simulation、input、Windows WIC/D3D11 或原始 build/debug logs。Textures directory 仍無 payload，沒有 live call site，因此沒有可見畫面變更。

## 驗證與限制

已以 GitHub source read-back 檢查新 source、Android.mk、checker 與受影響文件；已做靜態 source、resource lifetime、failure cleanup 與 build-graph review。**未執行** checker schema 5、Bash syntax check、NDK compile/link、host tests、APK package/ELF audit、Vulkan validation、實際 PNG/JPEG decode、GPU upload 或 Android device test。此環境沒有 NDK／Android Vulkan headers／目標 Bash shell／connected device；不得將 source review 說成 compiler 或 runtime PASS。

保存的 compile log 為 schema 4，且其 compile list 不含本輪 `scene_texture_upload.c`；保存的 device log 也沒有 decode/upload events。兩份 log 只能佐證前一 source snapshot 的 AImageDecoder compilation、APK packaging、renderer 與互動行為。沒有新增或替換 device screenshots。

## Vulkan 官方規格依據

以下為 Vulkan Documentation Project 維護的 Vulkan Specification／refpages，機構來源為 Khronos Vulkan Working Group；它們定義 API 規則，不證明本專案在實際 driver 上已通過驗證：

- **VkFormatFeatureFlagBits**：https://docs.vulkan.org/refpages/latest/refpages/source/VkFormatFeatureFlagBits.html
- **vkGetPhysicalDeviceImageFormatProperties**：https://docs.vulkan.org/refpages/latest/refpages/source/vkGetPhysicalDeviceImageFormatProperties.html
- **Copy Commands**：https://docs.vulkan.org/spec/latest/chapters/copies.html
- **Synchronization and Cache Control**：https://docs.vulkan.org/spec/latest/chapters/synchronization.html
- **vkWaitForFences**：https://docs.vulkan.org/refpages/latest/refpages/source/vkWaitForFences.html

