## 工作報告：Debug-only Vulkan texture upload smoke

日期：2026-12-26  
分支：`native-armv8-dev`  
Source/checker commit：`769b4427977b2f039a19a01740121b614a1da3a4`

### 結論

依 Plan Phase 4 與 Detail §10.2.1／§22.28，為已加入 Android.mk 的 Vulkan RGBA8 uploader 增加一個 Debug-only、初始化階段 in-memory smoke。它呼叫既有 upload owner，執行 padded-row staging copy、image layout transition、fence completion、image-view creation 與 owner destruction；沒有接通實際 texture asset、AImageDecoder 或 material path。

### Source／checker changes

- `src/renderer/vulkan/android_vulkan_smoke.c`：新增 2×2 RGBA8 UNORM in-memory fixture，第一列含 4-byte row padding；在 graphics device/queue 建立後、scene geometry upload 前呼叫 `silk_vk_scene_texture_create`，檢查 view/layout 並立即 destroy。只在 `SILK_DEBUG` 編譯，失敗不阻止原 renderer 啟動。
- 同檔新增 Debug-only pending-owner retention。若 create/destroy 不能證明安全釋放，保留 texture owner，先於 `vkDestroyDevice` 重試；仍失敗時停止 teardown，並在下一次 create 前阻止覆寫未釋放的 device state。
- `scripts/check_android_env.sh` checker schema 5→6：新增 Debug guard、2×2 padded-row fixture、實際 create/destroy 呼叫、device/geometry ordering、pending-owner cleanup-before-device-destroy 的 source contract assertions。
- 沒有改 `Android.mk`（uploader 已在 build graph）、`Application.mk`、`scripts/build.sh`、GLSL/SPIR-V、scene ABI、descriptor/pipeline layout、frame loop、simulation、touch state machine、assets payload、Windows/D3D11 source 或 `tests/compile.log`／`tests/debug.log`。

### Recursive impact review

- Smoke 位於 `vkCreateDevice` 與 graphics queue 建立後，使用 renderer 已取得的 graphics queue/family，且在 frame loop 啟動前、沒有 frame submission 與它競爭 queue host access。helper 的 one-time command pool/fence 與 frame-slot command pools 分離；沒有 queue-family ownership transfer。
- fixture 長度 20 bytes，寬高 2×2、RGBA row payload 8 bytes、source stride 12 bytes；required source range 為 `(2−1)×12+8=20` bytes。upload helper 將兩列緊密重排為 16-byte staging data，避免把 padding 傳入 `vkCmdCopyBufferToImage`。這是對 source-level copy path 的檢查，不是 texel readback/equality assertion。
- 成功路徑等待 upload fence，檢查 `VkImageView` 與 `SHADER_READ_ONLY_OPTIMAL` layout，最後釋放 view/image/memory。沒有 sampler/descriptor、shader sampling、readback 或 draw，因此不產生可見畫面變更。
- uploader 失敗若留下有效 device-owned texture object，不丟棄 handles；保留於 Debug renderer state。teardown 先嘗試 `vkDeviceWaitIdle`，再處理 pending owner；cleanup 仍失敗就保留整個 Vulkan device 及其依賴，避免釋放仍可能被 GPU 使用的物件。create path 也檢查上一代狀態確實清除，避免覆寫 owner。
- 新 smoke/owner 欄位/呼叫均受 `SILK_DEBUG` 限制；Release 沒有 fixture、diagnostic call 或額外 per-frame work。沒有改動 frame loop、shader ABI、descriptor count/layout、AAssetManager ownership、camera/input/lifecycle mapping。
- `check_android_env.sh` assertions 是靜態 source contract，不是 C 編譯或 Vulkan correctness 證據。

### 文件更新

已更新 `README.md`、`android/ASSETS.md`、`docs/android/IMPLEMENT_PLAN.md`、`docs/android/IMPLEMENT_DETAIL.md`、`docs/android/WORK_STATUS.md`，說明 smoke 限制、目前 build/device evidence 與 Phase 4 尚未結案。完整覆寫本 `docs/LAST_WORK_REPORT.md`。未修改 `WORK_PROMPT.txt`、shader guides、Android.mk、asset payload 或測試 logs。

### Evidence／verification boundary

- 保存的 `tests/compile.log`（101 行，blob `b03dd6ab3c511f58332db658fd7d7130a5a86f9c`）記錄 parent revision `a6a23595d0d4d3ef7804e8ea397db3a05bead1e3`、checker schema 5、NDK r30／API 31／arm64-v8a、`scene_texture_upload.c` compile、`libsilk_android.so` link、APK ZIP alignment、v3 signing 及 ELF/package audit 成功。它不包含本輪修改後的 smoke caller。
- 保存的 `tests/debug.log`（370 行，blob `f3134b8bbb9b4a3d572f2c420a7a1a22a46062ad`）同樣記錄 parent revision；有 renderer/swapchain、touch/camera takeover 與 Activity cleanup 事件，但沒有 `TEXTURE_UPLOAD_SMOKE`，亦沒有 core-destroy marker／`SESSION_END`。不對最後 cleanup 狀態作超出 log 的推論。
- 本機環境有通用 Bash／Clang／git，但沒有 checked-out repository、MSYS2 CLANG64、已配置的 Android NDK／SDK 或連線 adb device；通用 host Bash／Clang 不能替代此分支要求的目標建置環境。因此本輪沒有執行 `bash -n`、checker schema 6、host regressions、GLSL/SPIR-V、NDK Debug/Release build、APK packaging/install、Vulkan validation 或實機 run。沒有新增截圖。
- 以上 build/device logs 是 parent commit evidence，不得標成此次 smoke PASS。下一個驗收 gate 是在既定 MSYS2 CLANG64／NDK 環境跑 schema-6 preflight 與 Debug APK build，安裝後確認 `TEXTURE_UPLOAD_SMOKE status=success` 及 pending cleanup marker，並重新收集真實 `tests/compile.log`／`tests/debug.log`。
