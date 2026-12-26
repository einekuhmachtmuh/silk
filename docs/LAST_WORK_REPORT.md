# 工作報告：Android README 使用者說明更新

日期：2026-12-26  
分支：native-armv8-dev  
起始 HEAD：a6a23595d0d4d3ef7804e8ea397db3a05bead1e3  
README commit：6b423a1ecd6908ba6509fbae1f34d68a9b4f5353

## 結論

依使用者要求，只調整 Android 分支面向使用者的 README 說明，不修改任何程式碼。README 原本有多項資訊落後於目前 source/build graph，已依 branch 的 WORK_PROMPT、Plan／Detail、工作狀態、build scripts、checker、package settings 及既有 logs 重整。

## README 修改內容

- 更新目前 Android NativeActivity／C11／API 31／arm64-v8a／Vulkan 1.1 平台與功能摘要。
- 將目前 CPU scene、touch owner routing、Vulkan scene pipeline、GPU geometry、frame resources 與 HOSIERY passes 描述為已進入 source；不將之誇大為完整校準的 material system。
- 區分 AImageDecoder 已出現在保存的 Debug build，與 runtime decode 尚無 device event。
- 區分 scene_texture_upload.c/.h 已加入 source／Android.mk，與它尚未出現在保存的 compile log、尚無 decode-to-upload call site。
- 修正 Windows build host 為 MSYS2 CLANG64（不是舊 README 所寫的 UCRT64）。
- 修正 build 流程：加入實際存在的 GLSL → SPIR-V 1.3 compilation、spirv-val 與 ABI reflection；更新 NDK build、AAPT2、asset staging、zipalign、apksigner 與 APK audit 步驟。
- 修正 SILK_BUILD_JOBS 預設值為 1，並更新環境變數、Debug／Release／clean、host regression、ADB install 與 debug.log 收集指示。
- 更新 evidence boundary，明確說明舊 logs 的 source revision、內容範圍及不涵蓋最新 texture uploader 的限制。

## 主要核對依據

- docs/WORK_PROMPT.txt
- docs/android/WORK_STATUS.md、IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md
- android/ASSETS.md、android/package.properties、android/AndroidManifest.xml
- android/jni/Android.mk、Application.mk
- scripts/build.sh、check_android_env.sh、build_vulkan_shaders.sh、check_vulkan_shader_abi.py 與三個 POSIX host test runners
- tests/compile.log（101 行；source revision 545bc5f60db515b66e37078ff1ccf782d321bf51）
- tests/debug.log（183 行；source revision 545bc5f60db515b66e37078ff1ccf782d321bf51）

保存的 compile log 記錄 checker schema 4、NDK r30 30.0.16248370、API 31、arm64-v8a、SPIR-V 1.3 validation/reflection、native compile/link、APK alignment、v3 signing 與 ELF/package audit；編譯清單不含後來新增的 scene_texture_upload.c。保存的 debug log 記錄 Xiaomi 22041219NY／Android 12／Mali-G57 MC2／Vulkan 1.1.177、renderer/swapchain initialization/resize、STOCKING／SKIRT input owner events、camera takeover 與 cleanup 至 call_returned=vulkan_destroy。它沒有 AImageDecoder decode／texture upload event，也沒有 SESSION_END。

## 影響與驗證界線

使用者可見文件修改只有 README.md。依 WORK_PROMPT 的文件紀錄規定，另更新 docs/android/WORK_STATUS.md 並完整覆寫本報告；沒有修改 C／header、Android.mk／Application.mk、scripts、GLSL/SPIR-V、package/manifest、assets 或 tests logs。

本輪是文件工作，沒有執行 checker、Bash syntax、host regression、NDK compile/link、APK package/audit、ADB install 或實機測試。沒有新增實機截圖。README 僅描述從目前 source/config/logs 核對得到的狀態，不宣稱本輪有新的 build/device PASS。

## Commit

- README 更新：6b423a1ecd6908ba6509fbae1f34d68a9b4f5353。
- 本工作狀態及報告的紀錄 commit 為 README commit 之後的文件更新 commit；最終 SHA 由 branch HEAD 記錄。
