# Last Work Report — native-armv8-dev

Date: 2026-12-25

## 工作目標

依照 docs/WORK_PROMPT.txt 與 Android 工作規範，在既有 Debug APK / device smoke 紀錄的基礎上，繼續把 Vulkan 從初始化 clear/present 推進到可逐幀更新 CPU scene、提交 indexed draw 的第一個 renderer slice，並同步更新計畫、細節、狀態與環境檢查器。

指定規範：
- https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/docs/WORK_PROMPT.txt
- https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/docs/android/WORK_STATUS.md
- https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/docs/android/IMPLEMENT_PLAN.md
- https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/docs/android/IMPLEMENT_DETAIL.md

## 修改內容

1. Depth attachment and pipeline
   - graphics pipeline 啟用 depth test/write，使用 LESS_OR_EQUAL。
   - 每個 swapchain image 建立獨立 depth image、memory 和 image view；
     從 D32_SFLOAT、D24_UNORM_S8_UINT、D16_UNORM 中依 optimal-tiling
     depth-attachment feature 選取格式。
   - render pass 與 framebuffer 同時綁定 color/depth attachments；
     clear value、subpass dependency 與 teardown 配套更新。

2. Fence-owned geometry / UBO / descriptors
   - 原本共用的 bootstrap GPU geometry owner 改成每個 frame slot 一份。
   - frame function 等待 current slot fence 及 acquired image 的 prior fence
     後，才更新該 slot 的 vertex/index buffer 與 UBO。
   - 綁定 slot descriptor set、vertex/index buffers，並以 host-write
     buffer barriers 將 CPU 寫入發布給 vertex input / shader reads。
   - 移除 geometry update 的 per-frame logcat success message。

3. Indexed opaque draw and presentation
   - 新增 silk_android_vulkan_smoke_render_frame()；根據當前
     SilkCoreApp scene 重建 11-mesh inventory、pack geometry、更新 slot
     resources，錄製 render pass、viewport/scissor、pipeline/descriptor/buffer
     binding、push constants 與 vkCmdDrawIndexed()，然後 submit/present。
   - 目前 ABI-v1 是 opaque bootstrap shader，所有 opaque mesh 暫時共用
     一個 push-constant material。TRANSPARENT mesh（目前包含 HOSIERY）
     被明確略過，避免錯誤地用 opaque blend/depth state 繪製透明絲襪。
   - steady-state frame function 沒有 vkQueueWaitIdle 或 vkDeviceWaitIdle；
     one-shot initialization clear 和 teardown 的等待不屬於逐幀路徑。

4. NativeActivity integration
   - Choreographer callback 在 CPU fixed-step simulation 與
     silk_core_app_update_derived_data() 成功後，才呼叫 Vulkan frame function。
   - frame scheduler 以 renderer-ready flag 為條件；out-of-date/suboptimal
     acquire/present 會停止排程、重建 surface/swapchain，成功後才恢復。

5. Debug profiling
   - CPU 以有界 120-frame sample arrays 分別統計 simulation、derived data、
     upload preparation、command recording、queue submit、fence wait、acquire、
     present；依各自 valid sample count 定期輸出 p50/p95/p99。
   - GPU 每個 frame slot 建立兩個 timestamp queries；依 graphics queue 的
     timestampValidBits、timestampComputeAndGraphics 與 timestampPeriod
     決定是否啟用，處理 counter wraparound，且只在該 slot fence signal 後
     讀取結果。無支援時不回報假造的 0 ms。
   - Timing type、function parameter、CPU profiler state、query pool 和
     timestamp commands 均以 SILK_DEBUG 條件編譯；Release 的 renderer
     prototype 不接收 timing object。

6. Static checker and documents
   - scripts/check_android_env.sh 增加 depth、frame resource、descriptor/buffer
     binding、indexed draw、transparent mesh exclusion、simulation-before-render、
     timestamp capability、bounded percentile，以及 steady-state no-idle checks。
   - 更新 docs/android/IMPLEMENT_DETAIL.md、IMPLEMENT_PLAN.md、WORK_STATUS.md；
     本報告取代前一份 descriptor allocation-only report。

## Recursive impact review

- Frame lifecycle：確認 current slot fence、image-in-flight association、
  per-image render-finished semaphore、slot advance 與 swapchain recreation
  的所有權界線；geometry/UBO writes 均在 owning slot fence 完成後進行。
- Vulkan dependencies：確認 color/depth attachments、clear values、depth
  subpass dependencies、depth pipeline state、descriptor layout/binding、
  vertex/index offsets、local mesh indices 與 host-write visibility 的配合。
- Failure/cleanup：depth arrays 使用 zero-initialized handles，partial create
  failure 走既有 renderer teardown；cleanup 次序先 framebuffer/view/image/memory，
  query pools、pipeline、frame resources、frame slots 與 device/swapchain owners
  均按依賴關係釋放。Render/present failure 會停止 frame loop，不再排程。
- CPU contract：維持 simulation → derived-data → renderer snapshot 的順序；
  未修改 fixed-step equations、body pose、stocking/skirt physics、CPU picking、
  touch/pointer ownership 或 input routing。
- ABI/material boundary：保留 ABI-v1 vertex、frame UBO、push-constant layout、
  shader source/SPIR-V manifest 和 local-index mesh ranges。只有 matrix ABI
  註解修正為目前實際 row/column convention。Opaque material 僅作 bootstrap；
  transparent HOSIERY 未被冒充為已完成。
- Platform/build boundary：未修改 Android.mk、Application.mk、manifest、
  assets/package metadata、Windows/D3D11/HLSL source。新增 source path 均沿用
  已存在的 android_vulkan_smoke.c / android_entry.c owner，不增加新 translation unit。
- Debug/Release boundary：重新核對 API prototype、parameter、timing struct、
  profiler arrays、query pools 與 timestamp commands 都由 SILK_DEBUG 控制；
  Release 呼叫點使用無 timing object 的 prototype。

## 歷史建置與裝置證據（不是本次 source 的驗證）

- tests/compile.log：82 lines，blob SHA
  b2873bd09cdac53d8ccff781495b6d89ed5d4a7f。記錄 NDK 30.0.16248370、
  SDK Platform 31、arm64-v8a shared-library link、SPIR-V 1.3 ABI validation、
  APK ZIP alignment 與 v3 signature verification。這份 log 的 source snapshot
  早於本次 depth attachment、per-frame draw 和 NativeActivity render integration。
- tests/debug.log：167 lines，blob SHA
  10c562792a5a0c6d35468597ef32928fdd8fc251，timestamp
  2026-12-25T08:39:12Z。記錄 Xiaomi 22041219NY、Android 12/API 31、
  AArch64、Mali-G57 MC2、Vulkan 1.1.177；前段 probe 說明是 physical-device
  diagnostics only，後續 NativeActivity events 則記錄 surface/swapchain、
  geometry-upload smoke、resize 和 input。檔案以 APP_CMD_DESTROY 結束，
  沒有 SESSION_END，也沒有 scene draw / visible mesh evidence。
- 使用者先前回報 APK 已在實機安裝並啟動、畫面為黑色；該回報與上述舊 log
  只適用於當時 APK/source snapshot，不證明本次新增 draw path 已成功。

## 本次驗證結果與限制

- 已完成 GitHub branch source readback，並以
  https://github.com/einekuhmachtmuh/silk/compare/fbfd57de56e2b3da4d87d471561caf657940aab0...native-armv8-dev
  檢查相較本輪起始 commit 的變更清單。程式修改範圍限於 Android Vulkan
  smoke、NativeActivity、Vulkan ABI/pipeline 與環境 checker；其餘文件為對應紀錄。
- 已檢查本機可用工具：有 Bash 與一般 Clang，但沒有 ndk-build、adb、
  Android NDK headers 或 Vulkan headers。沒有 MSYS2 CLANG64、Android SDK/NDK
  或可連線的實體手機環境。
- 新增的 renderer/profiling checker assertion block 已獨立通過 `bash -n`；但完整
  scripts/check_android_env.sh 與 prerequisite checks 未執行。沒有執行 host regression、
  Debug/Release NDK build、APK packaging/signature、APK install/launch、
  Vulkan validation layers 或 physical-device rendering。不能宣稱本次 source
  build PASS，也不能宣稱本次 APK 已在手機成功運行。
- GitHub source 靜態檢查不能代替 compiler 或 validation layer；checker 新增的
  assertions 也未實際執行。必須在 MSYS2 CLANG64 的指定 Android NDK 環境
  對此 branch revision 重新建置，再安裝該 APK 做實機測試。

## 尚未完成

1. 在指定 MSYS2 CLANG64 / NDK 30 環境執行 environment checker、host tests、
   Debug 與 Release builds；保存完整 compiler output 和 APK checksum。
2. 把該 Debug APK 安裝至 Android 12 AArch64 實機，檢查 opaque geometry 是否
   可見、surface resize/recreate、穩定 frame pacing、崩潰/validation messages，
   並保存一份有明確正常結束標記的新 debug log。
3. 實作 material-specific render passes、texture sampling、透明 hosiery
   sorting/blending、alpha/transmission 與 yarn/120D appearance；目前 HOSIERY
   仍被跳過，不能視為完成專案外觀。
4. 依 Debug p50/p95/p99 數據優化 scene pack/upload 與 frame pacing；目前每幀
   重建/上傳整個 ABI-v1 geometry snapshot，這只是正確性優先的 bootstrap path。

## 主要 commits

- https://github.com/einekuhmachtmuh/silk/commit/4bd7ea6e1708adfb292eedbcbed8f8a355dad205 — depth attachments。
- https://github.com/einekuhmachtmuh/silk/commit/eb1a5ecf63210cbd337799303e6e6eeb0441ad40 — per-slot geometry / GPU timestamps。
- https://github.com/einekuhmachtmuh/silk/commit/e454288c91299363e022fc0b7d220653063b55ac — indexed draw / submit / present。
- https://github.com/einekuhmachtmuh/silk/commit/420de0df9741feedc1448058be053cf1fdc1b00e — NativeActivity frame integration。
- https://github.com/einekuhmachtmuh/silk/commit/c88c4e06801235a6f8a29c30ccf089f6198daa7c — Release profiling compile-out。
- https://github.com/einekuhmachtmuh/silk/commit/a83c7e33fe54da7bfd710ef3401679547ffe472d — static checker assertions。
- https://github.com/einekuhmachtmuh/silk/commit/5aa226b340fa0f8a43ee5e3ec6955b6997bfc658 — repair and read back checker assertions。
- https://github.com/einekuhmachtmuh/silk/commit/4e79fff4aebf3ec6d273305ec7424ff949264ede — implementation detail。
- https://github.com/einekuhmachtmuh/silk/commit/f7afa58d697ccfa392013a7cb4199265a184d420 — implementation plan。
- https://github.com/einekuhmachtmuh/silk/commit/741b95abb03dfa415089e265b03f0ad9d0882fc7 — work status.