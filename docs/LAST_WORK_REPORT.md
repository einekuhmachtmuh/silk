# 工作報告：Android AImageDecoder bounded CPU image decode

日期：2026-12-26  
分支：native-armv8-dev  
起始 HEAD：2276b121fe821d46b9ff6202440d108fd5f9b7d0  
本報告寫入前 HEAD：a9ac55684cc95ab003ab48edd44745b2dc3dfdae

## 結論

依 Plan Phase 4／Detail §10.2，完成一個可獨立使用的 Android NDK 靜態圖片解碼 source slice：由 caller 提供已開啟的 AAsset，經 AImageDecoder 解碼為 caller-owned RGBA_8888 CPU buffer。這不是完整 asset manager，也沒有接入任何材質 draw call；實際 texture payload、Vulkan image upload、sampler／descriptor 與 material integration 均仍未完成。

本輪沒有建置或執行測試，遵守使用者明確要求。所有驗證僅限 GitHub source read-back、結構／字串契約核對及依賴關係審查，沒有 compiler／Bash checker／host runner／APK／device PASS。

## 實作內容

新增：

- `src/platform/android/android_image_decode.h`
- `src/platform/android/android_image_decode.c`

Public contract：

- `SilkAndroidImageDecodeLimits` 由 caller 明確提供 encoded asset byte limit、最大寬高及 decoded allocation byte limit；所有限制必須非零。
- `silk_android_image_decode_asset` 接收已開啟的 `AAsset*`。先檢查 `AAsset_getLength64`，建立 decoder 後拒絕 animated input，再驗證 positive dimensions／dimension limits，指定 `ANDROID_BITMAP_FORMAT_RGBA_8888`，取得 decoder minimum stride，檢查 row／total-size overflow 及 decoded allocation ceiling，最後才配置及解碼。
- Caller 保留 AAsset ownership；decoder 在 helper 返回前刪除。Caller 必須先將 `SilkAndroidDecodedImage` 零初始化（例如 `SilkAndroidDecodedImage image = {0};`），並在重用前呼叫 `silk_android_image_release`。Helper 拒絕覆寫仍持有 pixels 的 output。
- Output records width、height、row stride、pixel byte size、source alpha presence、ADataSpace、straight-alpha state 及 CPU pixels owner。source alpha-bearing data 透過 `AImageDecoder_setUnpremultipliedRequired(true)` 請求 unpremultiplied output。
- Failure path 不發布部分 output，會刪除 decoder 並釋放暫存 pixels；optional `decoder_status` 保留 NDK API failure code。

## 色彩及 alpha 限制

`AImageDecoderHeaderInfo_getDataSpace` 的值原樣保存；官方 API 說明預設 decode 不做 color conversion，而且可對沒有對應 ADataSpace 的 named color space 回傳 `ADATASPACE_UNKNOWN`。因此本實作不猜測 unknown 為 sRGB 或 linear，也沒有聲稱可完整保存任意 embedded ICC profile。若未來選用的貼圖要求任意 ICC profile 的精確還原，須另行研究 metadata/decoder path；完整 color management 仍未完成。

AImageDecoder header alpha flags 只用來記錄 source 是否可能含 alpha；實際 output 明確要求 straight alpha。這項選擇不代表已建立 Vulkan blend/material contract；後續 upload／shader integration 仍須維持同一 alpha semantics。

## Build graph 與遞迴影響檢查

- `android/jni/Android.mk` 加入 `android_image_decode.c`，並於 `LOCAL_LDLIBS` 加入 public NDK `-ljnigraphics`。
- 官方 NDK ImageDecoder guide 將 `libjnigraphics.so` 列為 API implementation library。專案 `minSdkVersion=31`、`APP_PLATFORM=android-31`，而 API 自 Android 11／API 30 起提供；現有 `check_android_env.sh` 已要求 minSdk 至少 31，平台基線不需降低或變更。
- `scripts/check_android_env.sh` schema 由 3 升至 4，新增檢查 source/header、Android.mk source/link entries、AAsset length、animated rejection、RGBA_8888、unpremultiplied alpha、dataspace、stride、decode/delete 及 output ownership guard。
- `scripts/build.sh` 已透過既有 preflight 後執行 ndk-build；新 source/link 由 Android.mk 傳遞，無需改 build orchestration。未修改 `Application.mk`、package properties、manifest 或 asset staging。
- `android/assets/textures/` 仍沒有 texture payload。此 helper 目前沒有 call site；caller/asset manifest loader 尚待接入。沒有建立 `VkImage`、staging buffer、image view、sampler、descriptor、material bind 或 draw path。
- Windows `src/resources.c`／WIC／D3D11 不在 Android.mk，保持不變；portable core、scene ABI-v3、vertex/frame/push-constant layouts、Vulkan renderer/resource ownership、GLSL/SPIR-V manifest、simulation、input 及 lifecycle 均未修改。

## Read-back 與驗證界線

已從 branch 讀回新增 header／C source、Android.mk、checker、Application.mk、package.properties、build.sh、Detail／Plan／Work Status／ASSETS docs，並核對 source/link/checker 對應。此為靜態 source inspection，不是執行結果。

未執行：
- `bash -n` 或 `scripts/check_android_env.sh` schema-4 checker；
- NDK compile/link、host regression、APK package／ELF DT_NEEDED audit；
- AImageDecoder 實際 PNG/JPEG decode、尺寸／stride／alpha／dataspace／failure cleanup 測試；
- APK install、Vulkan texture upload、手機測試。

現存 `tests/compile.log`（72 行；blob `0c29a8cdd5d3e5d2acaf149c4681e819591436f4`）及 `tests/debug.log`（169 行；blob `f727f1501f8545b79f2690c09089b385c9004ba7`）是使用者確認的同一版既有 APK 記錄；compile log 只記錄 checker schema 3，且早於這次新 source／`libjnigraphics.so` link。兩份 log 均未修改，不能用來聲稱本輪 source build 或 runtime 已驗證。

## 官方 API 依據

- Android Developers，**Android Image Decoder**（NDK reference）：https://developer.android.com/ndk/reference/group/image-decoder 。核對 AAsset decoder lifecycle、API availability、header metadata、minimum stride、straight-alpha 與非 thread-safe decoder contract。
- Android Developers，**Image decoder**（NDK guide）：https://developer.android.com/ndk/guides/image-decoder 。核對 API 30+ availability、`libjnigraphics.so`、AAsset input 與 client-provided CPU buffer model。
- 官方 reference 說明 `AImageDecoderHeaderInfo_getDataSpace` 可回傳 `ADATASPACE_UNKNOWN`，且預設 decode 不做 color conversion；這也是本實作保留 uncertainty、不猜測色域的依據。

上述均為 Android 官方公開 API 文件；此工作是 API integration，不涉及以學術論文推導材料或光學結論。

## 提交

- Header final update：`d1a08295d57d1789b417976753850c1c2d14cc54`
- C decode implementation final update：`72bc126959adc8aaed156d595fb8fe2711fc3269`
- Android.mk source/link：`cc9d8b2af57d2cf0c5779eab7b0bf9d90fec2a88`
- Environment checker schema 4／ownership assertion：`350b6d61c58df912c04a68d424e69ddb421a19ad`
- IMPLEMENT_DETAIL：`8bb35be3d7d71b47c1e91fce69e3ff82a80c8d18`
- IMPLEMENT_PLAN：`2abcf365bf386dbae74dd9ea930a2890b54a8999`
- Android ASSETS guide：`8fec2c9fa817a90c05de43539094b8dd273ce8d0`
- WORK_STATUS：`a9ac55684cc95ab003ab48edd44745b2dc3dfdae`
- 本報告為完整覆寫；其提交 SHA 以本次更新結果為準。
