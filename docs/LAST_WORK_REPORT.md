## 工作報告：修正 Android Debug build provenance 的 incremental dependency

日期：2026-12-26
分支：native-armv8-dev
Source correction commit：fcb16afadb09498c9e49a787756101b01dcafe4b

### 結論

核對最新 tests/compile.log 與 tests/debug.log 後，確認 texture upload smoke 已有 incremental compile／link／APK audit 與兩次實機成功事件；但兩份 log 的 revision 欄位不一致。根因與 revision/tree-state 只透過 LOCAL_CFLAGS 傳遞相符：NDK incremental build 重新編譯 smoke caller，卻未重新編譯保留舊巨集值的 Debug logger object。

已將 provenance 改為 variant-specific generated header dependency，讓 Debug logger 在 header 內容變動時成為 NDK 增量重編的明確依賴；並同步更新 checker 與對應文件。這是 build reliability correction，不是 texture/material integration。

### Source changes

- scripts/build.sh：在執行 ndk-build 前，於該 variant 的 NDK_OUT/generated/silk_build_provenance.h 產生 source revision 與 working-tree state。先寫 temporary file，僅在內容不同時才以同目錄 rename 替換，避免每次 build 無條件觸發重編。
- android/jni/Android.mk：將 $(NDK_OUT)/generated 加入 LOCAL_C_INCLUDES；移除原本透過 CFLAGS 傳遞 revision/tree-state 的方式。
- src/platform/android/android_debug_log.c：Debug logger conditional include generated header；若直接執行未經 scripts/build.sh 的 ndk-build，保留 unknown fallback，避免來源標記被誤稱為有效 provenance。
- scripts/check_android_env.sh：checker schema 6→7，檢查 generated-header path、內容比較／原子替換、Android.mk include path、logger include 與 fallback macros。
- 未修改 tests logs、Android asset payload、AImageDecoder/uploader implementation、Vulkan renderer、shader/SPIR-V、C/GLSL ABI、descriptor/pipeline layout、simulation、input、lifecycle 或 Windows/D3D11 source。

### Recursive impact review

- Build order：source revision/tree state 仍在 preflight 階段擷取；generated header 在 ndk-build 前完成，且位於 Debug/Release 各自的 NDK output tree，沒有污染 tracked source 或 APK asset staging。
- Incremental dependency：Debug logger 的 include 讓 compiler dependency generation 能追蹤 header；只有 header 內容變動才更新其 timestamp，預期可觸發 android_debug_log.c 重編。這個 make/Clang 行為仍需由目標 NDK 實測確認。
- Release：android_debug_log.c 仍只在 SILK_DEBUG=1 source list 中編譯；Release 不依賴 logger/header內容，也沒有新增 runtime work。
- Portability：header 只有受 Git SHA regex 驗證的 40 位 hex commit 與由 porcelain status 導出的 clean|dirty token；沒有把任意 working-tree text 注入 C string。直接 ndk-build 缺少 header 時保留明確 unknown 值。
- Runtime/rendering：本次不改 renderer、frame loop、GPU resource lifetime、scene ABI、asset path、shader 或互動狀態，因此不新增 per-frame 或可見畫面行為。

### Current build/device evidence (before this correction)

- tests/compile.log（74 行，blob abb0935efa65c8d0899ce77f3a8f67b1b1cc8f0b）記錄 source revision 2abb8ce22a45e3cbe21d6a3e5500303a907c84aa、working tree dirty、checker schema 6、NDK r30／API 31／arm64-v8a。NDK incremental output 列出 android_vulkan_smoke.c compile、libsilk_android.so link、APK ZIP alignment、v3 signing 與 APK／ELF audit 成功。這不是 clean/full rebuild。
- tests/debug.log（181 行，blob 1bf668d5a55c7733b54dbd33c96a0b97d3bbb280）記錄 Xiaomi 22041219NY／Android 12／Mali-G57 MC2／Vulkan 1.1.177，含兩次 TEXTURE_UPLOAD_SMOKE status=success extent=2x2 format=37 row_stride=12，以及 renderer/swapchain、HOSIERY／SKIRT drag、camera takeover 和 Activity lifecycle events。
- device log header 的 Build revision 是 a6a23595d0d4d3ef7804e8ea397db3a05bead1e3，與 compile log 的 2abb8ce22a45e3cbe21d6a3e5500303a907c84aa 不同。故 smoke 的 device success events 有保存，但不可用該 logger header 證明 APK 的完整 source revision。最後只有 EXIT_CLEANUP_STAGE call_returned=vulkan_destroy，沒有 SESSION_END 或 core-destroy marker；不推斷 crash 或完整正常退出。
- 使用者另回報本次安裝後既有實機畫面功能正常；本次沒有新增實機圖片。此使用者回報與 log 中可觀察事件分開記錄。

### Files / documents updated

scripts/build.sh, scripts/check_android_env.sh, android/jni/Android.mk, src/platform/android/android_debug_log.c, README.md, android/ASSETS.md, docs/android/IMPLEMENT_PLAN.md, docs/android/IMPLEMENT_DETAIL.md, docs/android/WORK_STATUS.md, docs/LAST_WORK_REPORT.md。

### Verification boundary / next gate

本次只完成 GitHub source read-back、內容修改與文件一致性檢查；執行環境沒有此 repo 的 local checkout、MSYS2 CLANG64、pinned Android NDK/SDK 或 adb device。因此沒有執行 schema-7 checker、bash -n、host regression、clean Debug build、incremental provenance rebuild、Release build、APK audit 或實機測試。沒有改寫或偽造 tests/compile.log／tests/debug.log。

下一個必要驗收是使用既定 MSYS2 CLANG64／NDK：在同一工作樹先執行 schema-7 preflight，再執行 Debug incremental build，確認輸出明確重編 android_debug_log.c；安裝後確認 device log 的 Build revision/tree state 與 build-config／compile log 相同。另須跑 Release build 確認 logger 仍被排除。Phase 4 仍未完成：AAsset decode-to-upload call path、texture payload、sampler/material descriptor/binding、texture sampling/draw、skin/yarn shadows 與 optical/visual acceptance 仍待實作。
