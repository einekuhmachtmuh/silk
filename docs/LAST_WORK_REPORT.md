# Last Work Report — native-armv8-dev

Date: 2026-12-25

## 工作目標

調查並修正使用者提供的 Android NDK AArch64 編譯錯誤：
src/renderer/vulkan/scene_frame_resources.c 中對 VkDescriptorSetAllocateInfo
不存在成員 pDescriptorSets 的存取。檢查 descriptor layout、pool、set
allocation、UBO binding、owner cleanup、Vulkan smoke caller、build checker
及相關文件。

## 根因判定

- Clang 明確指出 line 260：
  `allocation_info.pDescriptorSets = descriptor_sets;`，並回報
  `VkDescriptorSetAllocateInfo` 沒有此 member。這是確定的 C
  結構成員錯誤，不是先前 `geometry.c` incident 的延伸，也不是
  parallel build、memory pressure、API 31 或 arm64 ABI 問題。
- Vulkan `VkDescriptorSetAllocateInfo` 的欄位包括
  `descriptorPool`、`descriptorSetCount` 和
  `pSetLayouts`；不包括 `pDescriptorSets`。
- `vkAllocateDescriptorSets` 的第三個參數才是
  `VkDescriptorSet *pDescriptorSets`，用來接收配置完成的 handle。
  原始程式其實已在呼叫中正確傳入 `descriptor_sets`；前一行
  額外的 struct-member assignment 是多餘且非法的。
- 官方規範：
  - https://docs.vulkan.org/refpages/latest/refpages/source/VkDescriptorSetAllocateInfo.html
  - https://docs.vulkan.org/refpages/latest/refpages/source/vkAllocateDescriptorSets.html

## 修改內容

1. `src/renderer/vulkan/scene_frame_resources.c`
   - 移除不存在的 `allocation_info.pDescriptorSets` assignment。
   - 保留 `allocation_info.pSetLayouts = layouts`，
     以及 `vkAllocateDescriptorSets(device, &allocation_info, descriptor_sets)`。
   - 在呼叫點註明 descriptor handles 由第三參數回傳。

2. `scripts/check_android_env.sh`
   - 加入 source consistency assertions：必須設定 `pSetLayouts`、
     必須以函式第三參數傳入 `descriptor_sets`，並拒絕非法
     `allocation_info.pDescriptorSets` assignment。
   - assertion 使用固定字串比對，避免 shell／grep regex escaping 產生假檢查。

3. 文件
   - `docs/android/IMPLEMENT_DETAIL.md` 新增 §22.13，說明
     Vulkan structure/function parameter 邊界及完整 resource-owner review。
   - `docs/android/IMPLEMENT_PLAN.md` 新增 §23。
   - `docs/android/WORK_STATUS.md` 新增 §39，記錄本輪 evidence。
   - 本報告完整覆寫，記錄錯誤證據、修改、驗證與限制。

## Recursive impact review

- `layouts` 是每個 frame slot 對應的同一個有效 descriptor-set layout；
  count 與 `descriptorSetCount` 相同。Pool 的 `maxSets`  與 UBO descriptor capacity 都等於 slot count。
- Descriptor allocation 成功後，輸出 array 每個 handle 立即複製到對應 slot，
  然後寫入 binding 0 的 uniform-buffer descriptor；allocation 失敗時不讀取
  輸出 handles，temporary owner 的 failure path 會銷毀 pool 並回收部分建立的
  buffer、memory 及 mapping。
- Smoke caller 在 pipeline layout／frame slots 已建立後建立 frame resources；
  teardown 在 descriptor-set layout 與 device 之前銷毀 frame resources。其餘
  header、frame-slot owner、pipeline-layout owner、caller、Android.mk、shader
  ABI、CPU simulation、geometry、touch/input、NativeActivity lifecycle 與 asset
  graph 均不需修改。
- 本修正只處理 descriptor set allocation；不代表 descriptor 已 bind 到
  command buffer，也不代表 UBO update、draw、render pass 或 HOSIERY renderer 已完成。
  原 one-shot clear/present 與預期黑畫面不變。
- `docs/android/legacy/SILK_REF.md` 和 `silk.html`  是 legacy 行為參考；這次是 Vulkan C API 結構欄位使用錯誤，legacy HTML 中沒有
  Vulkan／descriptor-set API 對應實作，因此沒有改動 HTML 或物理／幾何行為。

## 驗證與限制

- GitHub readback 確認修正後 source blob：
  `a1e91d1c23d7d48dc1b7c4971be1158d595eb6f8`；
  不再包含非法 assignment，且保留正確的 allocation call。
- GitHub readback 確認 checker blob：
  `445087701d6692f531ec9e8479bf7f84fdc7f950`；新增三項
  descriptor allocation source assertions。這是內容檢查，不代表已執行整個 checker。
- Host-only C syntax reproduction 使用 Clang 17、Vulkan 規範中的結構欄位及
  函式簽章；正確的 `pSetLayouts`／第三參數輸出陣列形式通過
  `-std=c11 -Wall -Wextra -Wpedantic -Werror -fsyntax-only`；
  負向測試如預期拒絕 `pDescriptorSets` member。這是最小 API
  語法重現，不是實際 NDK header 或完整 Android source build。
- 既有 `tests/compile.log` 為 226 lines，blob
  `e0045212995d88599fa833238365ec8cf65a37d1`；其 source snapshot
  不包含 `scene_frame_resources.c`，不可用來證明本修正或目前 source
  已成功編譯。既有 `tests/debug.log` 為 147 lines，blob
  `e374c153c775d16b2a712af6d05095b37666482e`，也早於此修正。
  兩份 evidence log 均未修改。
- 本執行環境沒有 MSYS2 CLANG64、PowerShell、Android SDK/NDK 或 adb；
  因此未執行完整 `scripts/check_android_env.sh`、Bash syntax check、
  host regression、NDK Debug/Release compilation、APK packaging/install、Vulkan
  validation layer 或實機測試。不能宣稱 NDK build 已 PASS。
- 必須在使用者的 MSYS2 CLANG64 環境重新執行
  `bash scripts/build.sh debug`。若仍失敗，應以
  `build/android/debug/ndk/ndk-build.log` 第一個 compiler diagnostic
  判讀後續問題；本次已知的 `pDescriptorSets` 結構成員錯誤已移除。

## 本輪 commits

- [Fix Vulkan descriptor set allocation parameter usage](https://github.com/einekuhmachtmuh/silk/commit/8e7e4100f6a14b79b1162f1e7966b1299604bc3a)
- [Use literal source assertions for Vulkan descriptor allocation](https://github.com/einekuhmachtmuh/silk/commit/112e1d23e5d08b8c81f48e3f8586a290260b308f)
- [Record descriptor allocation syntax verification](https://github.com/einekuhmachtmuh/silk/commit/25d7cda464c4ddf0dffc353f15343a544bc98122)
