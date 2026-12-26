# 工作報告：HOSIERY debug6 實機紋理審查

日期：2026-12-26  
分支：native-armv8-dev  
基礎 HEAD：53518528574aa2507db67a0d9c1eb57d5bdf76ee

## 結論

已檢視最新 debug6 close／middle／far 三張實機圖，並對照專案內的 ref/ashy_black_tights.jpg。近景 knit-scale 紋理細密，足以形成柔軟、細緻的褲襪表面感；中景沒有呈現粗大的孤立格紋；遠景細節隨 footprint／距離衰減合理。紋理仍是規律的 knit relief，不是逐根 filament。

因實物照片與實機圖沒有匹配尺度、pose、stretch、camera、light size/direction、exposure 與 color response，且使用者特別說明本輪為正對光源拍攝，故將局部高光視為照明／反射條件的一部分，不直接判為粗糙度或紋理缺陷。現有證據不支持改 UV frequency、roughness／F0、micro-normal amplitude，也不支持增加未校準的第二層 procedural fiber texture；保留 shader，不為製造 source diff 而調參。

## 影像與 source evidence

- tests/test_hosiery_debug6_close.jpg：blob 72b138cb409bca5b685ebbaa402a0e243c09dc31。近景可辨識密集、細小、連續的週期性針織 relief；受光處的反射亮帶會強化其可見性。
- tests/test_hosiery_debug6_middle.jpg：blob 2b869fc3eb87d0de6055898751d771a742c9c93e。表面大部分仍平順，局部受光區域可見細紋，未見需要補高頻的粗大網格。
- tests/test_hosiery_debug6_far.jpg：blob 8e80787a94c190b65240891ff53bb97b97bf7dfa。微細週期在遠景衰減，保留大尺度表面明暗。
- ref/ashy_black_tights.jpg：blob a67af612f561345dd45d1bf97254f09739378e63。實物照片呈現細且低對比的 surface grain；僅作定性外觀參考，不反推材料數值。
- shaders/vulkan/scene.frag：blob e30bce5c67e2f6b5a804926544c868fffae0393e。現行 SILK_HOSIERY_MICRO_HEIGHT_SCALE=0.00035、SILK_HOSIERY_MICRO_SLOPE_LIMIT=0.20，phase/filter 與 anisotropic BRDF 均保持不變。

## Branch／紀錄核對

- Branch HEAD 為 53518528574aa2507db67a0d9c1eb57d5bdf76ee。
- 比較 df1284a62839a8867c8ca17cfeec31e7585d1d44..53518528574aa2507db67a0d9c1eb57d5bdf76ee：僅一個提交，修改 tests/compile.log、tests/debug.log，刪除 debug5 三張圖並新增 debug6 三張圖；沒有 C／GLSL／ABI／renderer source 變更。
- 已讀取 docs/WORK_PROMPT.txt、docs/LAST_WORK_REPORT.md、docs/android/WORK_STATUS.md、完整 tests/compile.log 與 tests/debug.log，以及 hosiery physics roadmap、denier/rendering 文件、Android Plan／Detail、legacy SILK_REF、現有 Vulkan fragment／vertex shader。
- 本輪新增／更新：docs/android/HOSIERY_DENIER_AND_RENDERING.md（debug6 視覺 checkpoint）、docs/android/WORK_STATUS.md（狀態摘要與 §67）、本報告（完整覆寫）。

### 本輪文件提交

- Rendering checkpoint：1c34cc7b3b072938dfb193fb5cd3c0996af118ec
- Work status：871e1109808c16ac36e777fde5f48fafeb1c16c5
- LAST_WORK_REPORT 首次覆寫：0b0ae073a22d560215ff9fbd811fdd874aaeade2；本次補入提交紀錄後再提交一次，以最新 branch HEAD 為準。

## Build／device evidence

- tests/compile.log：72 行，blob 0c29a8cdd5d3e5d2acaf149c4681e819591436f4。記錄 Windows host、NDK r30 30.0.16248370、Android API 31、arm64-v8a、Vulkan 1.1／SPIR-V 1.3、NDK native link、APK ZIP alignment、v3 signing、runtime assets presence 與 APK／ELF audit 成功。log 內 source revision 為 df1284a...、working tree dirty。
- tests/debug.log：169 行，blob f727f1501f8545b79f2690c09089b385c9004ba7。記錄 Xiaomi 22041219NY、Android 12／SDK 31、Mali-G57 MC2、Vulkan 1.1.177、surface／swapchain／renderer 初始化、HOSIERY／SKIRT drag、two-finger camera takeover、pause／window teardown／Activity destroy，以及 vulkan_destroy 呼叫返回。log 的 Build revision 為 fad39d3...；依使用者明確說明，兩份 log 是同一版 APK，不以 revision 欄位差異否定。
- debug.log 沒有 SESSION_END，但記錄至 EXIT_CLEANUP_STAGE call_returned=vulkan_destroy；依使用者描述的 Enter／工作列強制滑除方式，不把缺少結束標記判定為 crash。
- 使用者回報 Debug build 成功且既有畫面功能正常；本輪 log 能佐證 renderer 與互動／lifecycle 記錄。

## 影響與驗證界線

本輪沒有修改 GLSL、C source、shader ABI、SPIR-V manifest、renderer pipeline、runtime assets、simulation、input、lifecycle、build scripts 或 Windows/D3D11 source。因此不需要更動 shader-to-APK build graph，也沒有 source dependency closure 變動。只更新 rendering 文件、work status 與工作報告；兩份 log 及三張 debug6 圖均保持原樣。

本環境沒有 repository worktree、pinned MSYS2／NDK／SDK toolchain、Bash／GLSL／SPIR-V 工具或連線 Android 裝置。沒有執行 checker、host regression、GLSL compile、spirv-val、SPIR-V reflection、APK rebuild/install 或新的 device test。compile/debug log 是使用者提供的既有同一版 APK 證據，不是本輪文件更新後的新測試結果。沒有實物樣本校準、matched capture A/B、individual fiber geometry 或 yarn/fiber multiple-scattering 實作；本輪結論僅是定性視覺 checkpoint。
