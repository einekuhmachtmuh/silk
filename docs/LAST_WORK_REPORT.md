# Last Work Report — native-armv8-dev

Date: 2026-12-25

## 工作目標

讀取指定的 `docs/WORK_PROMPT.txt`，核對目前 branch、工作狀態與完整的既有 build/device log；在不把 opaque ABI probe 誤當最終 renderer、也不提前越過 Debug/GPU profiling gate 的前提下，繼續 Vulkan renderer 實作並同步更新文件。

## 基線與既有證據

- 已讀取 `docs/WORK_PROMPT.txt`、`docs/android/WORK_STATUS.md`、
  `IMPLEMENT_PLAN.md`、`IMPLEMENT_DETAIL.md`、`VULKAN_GL_OPT_GUIDE`、
  `docs/LAST_WORK_REPORT.md`，並完整讀取 `tests/compile.log`、
  `tests/debug.log`。
- 本輪開始時 `native-armv8-dev` HEAD 為
  `a41ee468157e086d82769be11e7fca8f7d2f75fe`（commit message:
  `test log`）。
- 當前存檔的 `tests/compile.log` 為 226 lines，blob SHA
  `e0045212995d88599fa833238365ec8cf65a37d1`。內容記錄 CLANG64 host、
  NDK 30.0.16248370、Android SDK Platform 31、Vulkan SPIR-V 1.3 ABI
  validation、25 個 AArch64 NDK C translation units、native shared-library
  link、APK zip alignment 與 APK v3 signature verification 成功。
  該份 build log 早於本報告新增的 frame-resource source，不包含
  `scene_frame_resources.c`，所以不是本輪新 source 的建置證據。
- 當前存檔的 `tests/debug.log` 為 147 lines，blob SHA
  `e374c153c775d16b2a712af6d05095b37666482e`，timestamp
  `2026-12-25T07:46:31Z`。它記錄 Xiaomi `22041219NY`、Android 12/API 31、
  AArch64、Mali-G57 MC2、Vulkan 1.1.177，以及 NativeActivity lifecycle、
  surface/swapchain、geometry-upload smoke、resize 和 input/drag events。
  Log 最後為 `APP_CMD_DESTROY`，沒有 `SESSION_END`，亦沒有 scene draw 或
  可見模型渲染事件。使用者回報 APK 已在實機安裝並成功啟動，黑畫面是預期狀態；
  repository log 支持該 snapshot 的 surface/swapchain 啟動，但不證明模型已畫出，
  也不能證明本輪後續 source 已在該裝置測試。

## 實作變更

1. 新增 `src/renderer/vulkan/scene_frame_resources.h`。
   - 定義 frame-resource owner 與 per-slot API：create、fence-contract update、
     descriptor-set getter、destroy。
   - 明確規定 caller 必須先等待該 slot fence，成功更新/flush 前不得提交讀取
     該 UBO 的 commands；模組本身不暗中 queue wait 或 submit。

2. 新增 `src/renderer/vulkan/scene_frame_resources.c`。
   - 以現有兩個 frame slots 為基礎，各自建立一個 160-byte
     `SilkVkFrameUniform` uniform buffer，並 persistently map 完整 memory
     allocation。
   - 只選擇 HOST_VISIBLE memory，優先 HOST_COHERENT，其次 DEVICE_LOCAL。
   - 建立一個 descriptor pool（兩個 uniform descriptors）和兩個 descriptor
     sets；各 set 的 binding 0 指向對應 slot 的 buffer，offset 0、range 160。
   - Update 先逐一檢查四個 frame-ABI arrays 的 40 個 float 都為 finite，
     再複製資料；non-coherent memory 以 offset 0 / VK_WHOLE_SIZE flush。
   - Construction 使用暫存 owner；部分失敗路徑回收已建立的 pool、mapping、
     buffer 與 allocation。Teardown 依賴的 descriptor pool 先於 descriptor
     set layout 釋放。
   - Review 時將原先的跨 struct `float *` 掃描改為分別遍歷各 member array，
     避免以不合法的跨-member pointer arithmetic 驗證 float。

3. 整合 Vulkan smoke owner。
   - `android_vulkan_smoke.c` 建立資源於 pipeline layout 與 frame slots
     準備完成後、原本 one-shot clear/present 前。
   - teardown 在既有 device-idle gate 後釋放 frame resource owner，且先於
     pipeline layout destruction。
   - 目前沒有呼叫 per-slot UBO update、沒有 bind descriptor set、沒有 bind
     geometry buffer，也沒有 indexed draw；clear/present 的畫面行為不變。

4. 更新 build graph/static checker。
   - `android/jni/Android.mk` 加入 `scene_frame_resources.c`。
   - `scripts/check_android_env.sh` 加入新檔案/API、UBO usage、persistent map、
     non-coherent flush、descriptor pool/set 操作與 smoke 建立/銷毀順序檢查。

5. 更新文件。
   - `docs/android/IMPLEMENT_DETAIL.md` 新增 §22.11，記錄 resource ownership、
     兩個 UBO/descriptor set、memory/flush、fence caller contract 和驗證邊界。
   - `docs/android/IMPLEMENT_PLAN.md` 新增 §21，定位為 frame resource
     allocation stage，並列明尚未完成的 draw/profile gate。
   - `docs/android/WORK_STATUS.md` 新增 §37，記錄實作、recursive impact review、
     既有 logs 的精確 SHA/限制和本輪未能執行的測試。
   - 完整替換本 `docs/LAST_WORK_REPORT.md`。

## Recursive impact review

- 新增的 UBO 使用既有 `SilkVkFrameUniform` ABI，未改動 160-byte layout、
  `scene_abi.h`、SPIR-V reflection contract、GLSL source 或 shader assets。
- Descriptor set layout/pipeline layout 的既有 binding 0 與 fragment push-constant
  range 未修改；新 set 僅以該既有 layout 配置，尚未綁入 command buffer。
- Frame-slot command pool、acquire/render-finished semaphore、fence 和
  swapchain-image association 邏輯未修改。Update API 的同步條件依賴 caller
  等待正確 slot fence；目前尚無 frame-loop caller，因此不會寫入 GPU 正在讀取的
  UBO。
- GPU geometry owner/topology update、CPU scene inventory、11 個 mesh 的角色/
  material/layout/flags、CPU simulation、body transform、picker、touch/input
  ownership、NativeActivity scheduler、asset/package metadata、NDK optimization
  policy、Release/Debug flag policy，以及 Windows/D3D11 source 均未修改。
- Smoke resource owner 的生命週期已接到 device-idle teardown 和 descriptor layout
  dependency；失敗建立會經同一 teardown path 回收已建立 Vulkan objects。
- 沒有修改 `silk.html`／legacy model、solver 或 material semantics；本輪變更只
  建立 Vulkan UBO/descriptor resource owner，不改動場景幾何或視覺材質定義。

## 驗證與限制

- 已透過 GitHub repository interface 逐檔讀取並比對本輪修改後的 source、
  Android.mk、checker 與文件；這是 source-level inspection，不等於執行 build
  或 static checker。
- 本輪沒有可用的本機 repository checkout、MSYS2 CLANG64、Android SDK/NDK、
  PowerShell 或 adb。因此沒有執行 `bash -n`、`check_android_env.sh`、
  host core/jobs/touch regression、ASan/UBSan、GLSL/SPIR-V build、Debug/Release
  NDK build、APK packaging/signature、APK install、Vulkan validation layer 或
  physical-device launch。
- 因此不能宣稱新增的 `scene_frame_resources.c` 已 compile、APK 已由本輪重建，
  或新 APK 已經在手機執行。既有 log 只支持 log 所代表的先前 source snapshot。
- 黑畫面仍然是預期結果：目前仍只有 one-shot clear/present，沒有 indexed draw。
  新增的 descriptor sets 尚未填入 per-frame camera/body uniform，也尚未被 bind。
- 第一個真正 per-frame update/command-recording/draw chunk 必須同時遵守
  `IMPLEMENT_DETAIL.md` §18.4：bounded Debug CPU scopes/aggregation、
  fence-protected per-slot GPU timestamp-query ring、query availability/
  timestampValidBits/timestampPeriod/wrap handling，並在 Release 完全編譯移除
  profiler state、query pool、commands 和 summary paths。另需建立正確 depth/
  attachment/material passes，保留 HOSIERY far/near 與 back/front ordering；
  不可將 opaque ABI probe 當最終 shader。

## 本輪 commits

- [Per-frame UBO／descriptor resource interface](https://github.com/einekuhmachtmuh/silk/commit/c94a318ea058d28176f8d38dfcaf83dea95e8468)
- [Make frame resource integer types explicit](https://github.com/einekuhmachtmuh/silk/commit/90bf26ff684ab0f9ef9b77938a8f07a362306fa8)
- [Implement per-frame Vulkan UBO and descriptor resources](https://github.com/einekuhmachtmuh/silk/commit/cca2a387a9fe7961354d2bb76584b186f4c0b333)
- [Avoid cross-member pointer arithmetic in UBO validation](https://github.com/einekuhmachtmuh/silk/commit/ff0c8c1a47f1640a74dfe74930fcc7566160edab)
- [Own per-frame UBO and descriptor resources in Vulkan smoke](https://github.com/einekuhmachtmuh/silk/commit/27d75c6c2bec657c0d3a286dcc0643202361ab24)
- [Compile Vulkan per-frame UBO resource owner](https://github.com/einekuhmachtmuh/silk/commit/dcd20a1274d59ffbc1c57639f1c1ef9961a3ec39)
- [Validate per-frame Vulkan UBO resource integration](https://github.com/einekuhmachtmuh/silk/commit/052619bc4ee7065e5b5f117c99ac43b1929362a0)
- [IMPLEMENT_DETAIL §22.11](https://github.com/einekuhmachtmuh/silk/commit/99a0adb88a09f8730b00e63910627af3543c5340)
- [IMPLEMENT_PLAN §21](https://github.com/einekuhmachtmuh/silk/commit/edd572f59b6246f07e3e156cd51f9e7c39509e70)
