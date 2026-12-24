# 本輪工作報告（2026-12-24：確立 Android debug.log 偵錯交接流程）

## 結論

已將 Debug APK 關閉時輸出的 `/storage/emulated/0/debug.log` 明確定義為本專案主要的 Android 實機偵錯資料取得方式，並同步寫入工作規範、實作細節、階段計畫、建置文件與 README。

固定交接流程：每次實機測試後，使用者正常關閉 Debug APK，再手動將裝置上的 `/storage/emulated/0/debug.log` 複製到 repository，取代 `tests/debug.log`。後續工作必須先讀取該檔並以其作為主要 Android runtime evidence；`tests/compile.log` 仍保存 build/package evidence。

**本輪只有文件修改，沒有執行上一輪尚未完成的 APK 安裝、權限授予或實機寫檔測試。**目前 `tests/debug.log` 仍為 0 bytes；不得將 logger source 已存在誤報為已經取得真機紀錄。

## 開始前讀取與現有證據

依 `docs/WORK_PROMPT.txt` 讀取：

- `docs/WORK_PROMPT.txt`
- `docs/LAST_WORK_REPORT.md`
- `docs/android/WORK_STATUS.md`
- `tests/compile.log`
- `tests/debug.log`
- `docs/android/IMPLEMENT_PLAN.md`
- `docs/android/IMPLEMENT_DETAIL.md`
- `README.md`
- `docs/android/BUILD_ENVIRONMENT.md`

現有 log 狀態：

- `tests/compile.log)：Windows host；NDK revision 30.0.16248370、Android SDK Platform 31、Build-Tools 37.0.0、Java 17.0.12。包含 `libsilk_android.so` install 訊息，以及 AAPT2、ZIP alignment、apksigner、APK entry／ELF package checks 成功輸出。未見完整 Clang compile invocation，故不能單憑此 log 證明上一輪新增 diagnostics C source 已重新編譯。
- `tests/debug.log)：0 bytes；沒有 Android runtime diagnostic evidence。
- 使用者明確表示尚未執行上一輪要求的 Debug APK 安裝／授權／正常關閉流程。
- 本輪未修改兩份 log。

## 修改檔案

1. `docs/WORK_PROMPT.txt`
   - 將裝置 `/storage/emulated/0/debug.log` 定義為主要 Android 實機偵錯資料來源。
   - 規定使用者手動複製並取代 `tests/debug.log`；後續工作先讀取、分析此檔。
   - 禁止 assistant 代為生成、補寫、清空或覆寫實機 log；空白／缺失／舊檔／截斷均須如實標示。

2. `README.md`
   - 新增 Debug APK 實機 log 取得與交接步驟。
   - 更正目前 `tests/compile.log` 的描述：package checks 有成功輸出，但缺少可獨立確認 fresh Clang compile 的完整命令。

3. `docs/android/BUILD_ENVIRONMENT.md`
   - 區分 compile/package log 與 Android runtime debug log。
   - 新增從裝置複製到 `tests/debug.log` 的操作流程及失敗限制。

4. `docs/android/IMPLEMENT_PLAN.md`
   - 將 Debug runtime diagnostics 與 log handoff 納入 Phase 1 NDK／APK skeleton 的裝置驗收閘門。

5. `docs/android/IMPLEMENT_DETAIL.md`
   - 補上主要 runtime evidence handoff、禁止代寫規則及舊檔／非正常結束的辨識限制。

6. `docs/android/WORK_STATUS.md`
   - 新增本輪工作狀態、固定操作契約、目前空白 log 與尚未實機驗證的限制。

7. `docs/LAST_WORK_REPORT.md`
   - 完整覆寫為本輪文件工作報告。

## 操作契約與限制

- Debug APK 只在 NativeActivity native event loop 正常結束時嘗試寫出裝置 log。
- 首次使用須由使用者在 app-specific Settings 頁面手動授予 Debug app 的 `MANAGE_EXTERNAL_STORAGE` 特殊存取權。
- Crash、force-stop、斷電或 OS kill 不保證執行 logger；若檔案沒有更新，不得假定它屬於最新一次執行。
- 使用者手動複製原始檔案並取代 `tests/debug.log`；assistant 不可代替使用者建立或修改該實機證據。
- `tests/compile.log` 與 `tests/debug.log` 職責分離：前者是 build/package evidence，後者是主要 Android runtime evidence。
- 本輪未執行 Android NDK build、APK packaging、裝置安裝、權限授予、正常關閉或檔案內容驗證。

## 本輪驗證

已完成：
- 回讀並檢查本輪涉及文件與現有 log。
- 確認 `tests/debug.log` 為 0 bytes，且未觸碰兩份測試 log。
- 對文件修改逐一確認目標章節與既有證據描述。

未執行：
- Android NDK／Debug APK／Release APK build。
- Android 真機安裝、MANAGE_EXTERNAL_STORAGE 授權與 debug.log 寫檔。
- Vulkan loader／GPU probe 或任何 Vulkan surface/swapchain test。
- source compile 或 runtime test。

本輪沒有修改 C source、Android.mk、build.sh、Manifest、`tests/compile.log` 或 `tests/debug.log)。文件更新不構成 source/build/runtime PASS。

## 來源與既有技術依據

本輪主要是把既有實作及使用者指定的操作流程寫入 repository，不新增外部技術主張。權限與 logger 的既有依據已列於前一份工作報告：
- Android Developers, “Manage all files on a storage device | App data and files” — https://developer.android.com/training/data-storage/manage-all-files
- Android Developers, “Settings | API reference” — https://developer.android.com/reference/android/provider/Settings#ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION
- Android Developers, “Environment | API reference” — https://developer.android.com/reference/android/os/Environment#isExternalStorageManager()
- Android Developers, “JNI tips | Android NDK” — https://developer.android.com/ndk/guides/jni-tips

## 下一步

使用者依 README 操作：在原 MSYS2 UCRT64 + pinned NDK／SDK 環境完成 Debug APK build，安裝 APK、授予 all-files access、正常關閉 app，然後手動將裝置 `/storage/emulated/0/debug.log` 複製並取代 repository 的 `tests/debug.log`。收到新檔後，下一輪先分析實際內容，再依證據處理 Vulkan surface/swapchain smoke gate。
