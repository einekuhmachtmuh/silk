# 本輪工作報告（2026-12-24：Debug-only Android system diagnostics）

## 結論

已在 native-armv8-dev 實作 Debug-only Android 系統診斷檔。Debug APK 正常結束 NativeActivity native event loop 時，程式會重新檢查使用者授予的 all-files access，並嘗試覆寫：

/storage/emulated/0/debug.log

記錄 Android 裝置與系統版本、kernel、CPU topology／可讀取的 CPU fields，以及由 Vulkan loader 查得的 GPU physical-device、driver、memory heap、queue-family 與 swapchain-extension 資訊。

Android 12 / targetSdk 31 的 scoped-storage 政策下，對 shared-storage 根目錄直接寫入需要 MANAGE_EXTERNAL_STORAGE 特殊存取權；一般 WRITE_EXTERNAL_STORAGE 不是此路徑的替代方案。此權限只加進 build.sh 產生的 Debug manifest，使用者須在 app-specific Settings 畫面手動授權。Release manifest 不含該權限，Release native target 也不編入診斷模組或其 Vulkan link dependency。

**尚未完成本輪新增 C source 的 Android NDK 編譯、Debug／Release APK 重建、真機授權與實際寫檔驗證。**目前執行環境沒有 Android NDK、SDK Build-Tools、adb 或 Vulkan headers。GitHub source commits 不是 build 或 device PASS。

## 開始前讀取與證據

依 docs/WORK_PROMPT.txt 規定讀取：

- docs/WORK_PROMPT.txt（指定 native-armv8-dev branch）
- docs/LAST_WORK_REPORT.md（前一輪完整報告）
- docs/android/WORK_STATUS.md
- tests/compile.log
- tests/debug.log
- docs/android/IMPLEMENT_PLAN.md
- docs/android/IMPLEMENT_DETAIL.md
- docs/android/ACTIVITY_DECISION.md
- android/AndroidManifest.xml、android/package.properties、android/jni/Android.mk、android/jni/Application.mk
- scripts/build.sh
- src/platform/android/android_entry.c
- docs/android/legacy/SILK_REF.md 的 reference notice

### 原有 build/runtime evidence

- tests/compile.log：Windows host；NDK revision 30.0.16248370、Android SDK Platform 31、Build-Tools 37.0.0、Java 17.0.12。記錄顯示 NDK make/install 回報 libsilk_android.so，且 AAPT2／APK ZIP alignment／apksigner／ELF package checks 成功。但該 log 未包含本輪 source 的完整 Clang compile command，不能據此聲稱本輪新增 C source 已成功編譯。
- tests/debug.log：0 bytes，工作開始時為空；沒有可供分析的既有 Android device diagnostic output。
- 使用者回報上一版 Debug APK 已在實際手機安裝並啟動，呈現正常黑畫面。這是使用者提供的既有實機結果；本執行環境沒有連接該手機，未能獨立重測。
- 本輪沒有改寫 tests/compile.log 或 tests/debug.log。

## 修改檔案

1. src/platform/android/android_debug_log.h（新增）
   - 只在 SILK_DEBUG=1 時宣告 Debug diagnostics API。

2. src/platform/android/android_debug_log.c（新增）
   - 編譯時檢查 SILK_DEBUG；非 Debug compilation 直接拒絕。
   - Native glue thread 透過 NativeActivity 的 JavaVM 執行 JNI；需要時 attach，完成後只 detach 本函式自行 attach 的 thread。
   - 以 Environment.isExternalStorageManager() 檢查 all-files access。
   - 未授權時開啟 ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION，並使用目前 package URI 指向 app-specific Settings 頁面。
   - 在 orderly native event-loop exit 時重新檢查權限，覆寫 /storage/emulated/0/debug.log。
   - 輸出 Android Build 欄位、Android release/security patch/API level、kernel、online/configured CPU count、page size、AArch64 compilation target 與 /proc/cpuinfo 中可讀取的 CPU 欄位。
   - 透過 Vulkan loader 建立暫時 Vulkan 1.0 instance，查詢 physical-device name/type/vendor/device/API/driver versions、selected limits/features、memory heaps、queue families 與 VK_KHR_swapchain。
   - Vulkan probe 不建立 Android surface/swapchain、不提交 GPU work；不代表專案 Vulkan 1.1 renderer 已實作或通過。
   - 寫檔使用 fflush、fsync、fclose；JNI、Vulkan、permission、open/write failures 透過 logcat 記錄。

3. src/platform/android/android_entry.c
   - SILK_DEBUG 守衛 startup permission check 與 shutdown log call。
   - Release build 編譯時不會帶入這兩個 call sites。

4. android/jni/Android.mk
   - 僅 SILK_DEBUG=1 時加入 android_debug_log.c 與 -lvulkan。
   - Release 只保留原有 NativeActivity smoke entry、libandroid 與 liblog dependency。

5. scripts/build.sh
   - 只在 debug mode 產生的 AndroidManifest.xml 注入 MANAGE_EXTERNAL_STORAGE。
   - Release manifest 仍由原始 manifest 產生，且明確檢查不可含該 permission。
   - 原始 android/AndroidManifest.xml 未修改。

6. docs/android/IMPLEMENT_DETAIL.md
   - 新增 Debug-only diagnostics、special permission、JNI thread handling、CPU/GPU probe 與 orderly shutdown 限制。

7. docs/android/WORK_STATUS.md
   - 追加本輪實作狀態、既有 evidence、未完成測試與下一個驗收閘門。

8. docs/LAST_WORK_REPORT.md
   - 完整覆寫為本輪報告。

## 權限與 shutdown 邊界

- MANAGE_EXTERNAL_STORAGE 是 Android 的特殊廣泛檔案存取權，不是一般 runtime permission popup。程式只負責開啟 app-specific Settings 頁面，使用者仍需手動允許。
- 不使用 WRITE_EXTERNAL_STORAGE 或 requestLegacyExternalStorage 冒充 shared-storage root access。
- 此權限只用於 sideloaded Debug package。Android 官方對 Google Play 上架的 all-files access 有用途限制；正式 Release 不應直接帶入此權限，若未來改變發行策略須另行評估。
- 只有 orderly NativeActivity native event-loop exit 能觸發此輸出。Crash、force-stop、突然斷電或 OS 直接終止 process，不保證會執行 android_main 尾端的 logger。
- 權限未授予或寫檔失敗時，不會改寫至其他路徑；具體原因記錄於 logcat。

## 已執行驗證與未執行項目

已執行：
- GitHub branch/source baseline inspection。
- 完整讀取本輪規定的 prompt、工作狀態、前一輪報告與兩份 logs。
- 檢查 Debug／Release build flags、NDK source list、NativeActivity entry 與生成 manifest 的路徑。
- 本機 sed fixture：確認 Debug manifest 插入 MANAGE_EXTERNAL_STORAGE 並保留 debuggable=true；Release manifest 不含 permission 並保留 debuggable=false。
- 回讀新增 C source、JNI exception handling、Android.mk、build.sh 與文件修改。

未執行：
- 完整 scripts/build.sh bash -n 或原 Windows/MSYS2 UCRT64 host 上的 shell execution。
- Android NDK Clang compilation、Debug/Release APK packaging。
- AAPT2 對 Debug/Release manifest 的實際 link/merged-manifest 驗證。
- ELF DT_NEEDED 比較，確認 Release 沒有 libvulkan dependency。
- Android Settings 的真機授權、正常退出後的 debug.log 建立與內容檢查。
- 真機 Vulkan loader／GPU probe。
- Vulkan surface/swapchain smoke、renderer、simulation port。

目前可用 host clang，但沒有 Android NDK、adb、Vulkan headers；因此不能用 host compiler 冒充 API 31 / arm64-v8a build。tests/compile.log 與 tests/debug.log 均未偽造或覆寫。

## 官方文件與來源網址

1. Android Developers, “Manage all files on a storage device | App data and files”  
   https://developer.android.com/training/data-storage/manage-all-files

2. Android Developers, “Settings | API reference” — ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION  
   https://developer.android.com/reference/android/provider/Settings#ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION

3. Android Developers, “Environment | API reference” — isExternalStorageManager()  
   https://developer.android.com/reference/android/os/Environment#isExternalStorageManager()

4. Android Developers, “JNI tips | Android NDK”  
   https://developer.android.com/ndk/guides/jni-tips

5. Android Developers, “ANativeActivity Struct Reference | Android NDK”  
   https://developer.android.com/ndk/reference/struct/a-native-activity

6. Khronos Group, “Vulkan 1.4.372 - A Specification (with all registered extensions)”, §5.1 Physical Devices  
   https://registry.khronos.org/vulkan/specs/latest/html/vkspec.html

7. Google Play Console Help, “Use of All files access (MANAGE_EXTERNAL_STORAGE) permission”  
   https://support.google.com/googleplay/android-developer/answer/10467955?hl=en

## Git commits

- 5d67593e8aca3b7cdde47faa123c21f32b03f1b4 — Debug diagnostics interface header
- 4dbc269242e26faf7c84bd344896176b9ec7b584 — CPU/GPU diagnostics implementation
- a53b91e8bca9209952b8a624944e21786d79bfbe — NativeActivity Debug call sites
- 55fdeb4aad4cb668e452288de2e46673c52e5f7e — Debug-only NDK source and Vulkan link dependency
- c78d136070d048fabea16fef1086a1d2bbb995ae — Debug-only manifest permission
- c8b23b1d812a437db4fbbc0a16893d55bbcee0c7 — JNI null-result/exception handling correction
- de697b82bd7b46b7cf829863f91452e6d3ff2d46 — Sequential JNI method lookup error handling
- 9b5fbfea0a69f229488597d6a4b875d9d7bd64ce — implementation detail documentation
- 7f9e016eb4ec34e30ff5ff98b48bbd2f22d0c928 — Android work status

## 下一步

在使用者原有 MSYS2 UCRT64 + pinned NDK/SDK 環境執行 Debug 與 Release build，先確認新 diagnostics source 編譯及 package pipeline 通過。安裝新的 Debug APK 後，手動授予 all-files access，正常關閉 app，確認 /storage/emulated/0/debug.log 內容。完成這個 gate 後，依 Android branch 原定順序實作最小 Vulkan Android surface/swapchain smoke path，再開始 portable CPU core 移植；目前尚未把黑畫面 scaffold 誤報為 Vulkan renderer。
