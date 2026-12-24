# 本輪工作報告（2026-12-24：AAPT2 建置失敗追查與 POSIX path 修正）

## 結論

已依照 `docs/WORK_PROMPT.txt`、README、最近工作報告、Android 工作狀態、Plan／Detail 與兩份 logs 檢查目前 build scaffold。從 `tests/compile.log` 確認 Windows host 的 NDK make/install 階段有回報 `libsilk_android.so`，但 AAPT2 compile 階段因 `bad resource path` 停止；`tests/debug.log` 為 0 bytes，沒有 runtime 證據。

已修改 Windows path wrapper、AAPT2 resource compile/link pipeline，並將 POSIX path 與工作前讀取 logs 的規定寫入工作提示及相關 build 文件。**尚未在使用者的 Windows/MSYS2 UCRT64 環境重跑 build，因此修正尚未取得真實 AAPT2／APK 驗證。**

## 讀取的主要檔案

- `docs/WORK_PROMPT.txt`
- `README.md`
- `docs/LAST_WORK_REPORT.md`
- `docs/android/WORK_STATUS.md`
- `docs/android/IMPLEMENT_PLAN.md`
- `docs/android/IMPLEMENT_DETAIL.md`
- `docs/android/BUILD_ENVIRONMENT.md`
- `tests/compile.log`
- `tests/debug.log`
- `scripts/build.sh`
- `scripts/check_android_env.sh`
- `android/res/values/strings.xml`
- `android/AndroidManifest.xml`
- `android/package.properties`
- `android/jni/Android.mk`
- `android/jni/Application.mk`

## Log evidence

`tests/compile.log` 記錄：

- Windows host。
- NDK revision `30.0.16248370`。
- Android SDK Platform 31、Build-Tools `37.0.0`、Java `17.0.12`。
- environment checker 回報必要的 NDK project prerequisites 已找到。
- ndk-build make 區段進出正常，並回報安裝 `libsilk_android.so`；但 log 沒有完整 compiler command，不能單憑這段聲稱該次執行重新編譯了 C source。
- AAPT2 compile 回報 `android/res/values/strings.xml: error: bad resource path.`，因此完整 APK build 未通過。
- NDK output path 的 Windows prefix 與 ABI suffix 使用不同 slash style。

`tests/debug.log` 為空檔（0 bytes），沒有 debug／runtime 記錄。本輪沒有修改這兩份 logs。

## 修改檔案

- `scripts/build.sh`
  - Windows batch／PowerShell wrapper 的 Windows path conversion 改為 `cygpath -m`，產生 drive-qualified forward-slash paths；Bash 內部仍使用 POSIX paths。
  - NDK `NDK_OUT`／`NDK_LIBS_OUT`、`-C`、keystore 與 apksigner output path 都經過同一轉換邊界，避免混合 slash style。
  - AAPT2 intermediate directory 每次重建前先清除，避免 stale `.flat` files。
  - 以 `aapt2 compile --dir "$repo_root/android/res"` 從 resource root 枚舉資源。
  - 收集全部 `.flat` 輸出並作為普通 input-file arguments 傳給 `aapt2 link`；不再只取第一個 `.arsc.flat`，也不再把一般 compiled resources 當成 overlay `-R`。
- `docs/WORK_PROMPT.txt`
  - 新增 Linux/POSIX path convention：一律用 `/`，不得混入 Windows backslash。
  - MSYS2 Bash 內部維持 POSIX path；只在 Windows native executable／PowerShell 邊界使用 `cygpath`。
  - 除非使用者明確要求或提示略過，工作前必須讀取 `tests/compile.log` 與 `tests/debug.log`。
  - 更新 logs 的證據分類方式，不再依檔名假定其一定是 Windows D3D11 historical records。
- `docs/android/BUILD_ENVIRONMENT.md`
  - 記錄 POSIX path 與 Windows process boundary 的處理規則。
  - 記錄 AAPT2 resource-root compile、收集所有 `.flat` 並傳入 link 的流程。
  - 更新目前 logs 的證據狀態。
- `README.md`
  - 同步 path convention、AAPT2 packaging pipeline 與目前 build log 的實際狀態。
- `docs/android/WORK_STATUS.md`
  - 新增本輪讀取證據、script fixes、驗證界線與下一步驗收工作。
- `docs/LAST_WORK_REPORT.md`
  - 本文件完整覆寫為本輪工作報告。

## AAPT2 文件依據

參照 Android Developers 官方文件 **AAPT2**：
https://developer.android.com/tools/aapt2

文件說明 `compile --dir` 可指定要掃描的 resource directory；link 階段則將 compile 產生的中間檔案作為輸入。此處改為由 resource root 枚舉，並將所有 `.flat` 檔案傳入 link，避免只傳遞單一 values table。

## 驗證與限制

- 已透過 GitHub repository API 將修改寫入 `native-armv8-dev` branch。
- 尚未重新執行真實 MSYS2 UCRT64 + NDK + AAPT2 + Build-Tools build；本執行環境無法存取使用者電腦上的 Android SDK／NDK。
- 因此尚無證據證明新的 AAPT2 compile/link、zipalign、apksigner、APK entry validation 或 ELF inspection 已通過。
- 沒有修改 Android native entry、portable simulation core、Vulkan renderer、GLSL、Android tests 或 Windows D3D11 implementation；目前 Android app 仍是 NativeActivity lifecycle logging scaffold。
- 沒有執行 Android device installation、launch、Vulkan surface/swapchain、視覺或效能測試。

## Git commits

以下 commits 分別更新本輪 scripts 與文件：

- `43e0b4032b06db8776663056b3f9ca488c56416b` — Windows path wrapper 與 AAPT2 compile/link 流程。
- `17527d137d285f852576ce6b555298e66096df0f` — WORK_PROMPT path/log 規則。
- `466d896801ceb176b7c0147d49d7b5be84bb3b7b` — BUILD_ENVIRONMENT 文件。
- `43d973004432ca4f4afda5a31292614eb8d4d181` — README。
- `fa889539670c24ff4e3fe1780d54148479c6ab43` — 清除 stale AAPT2 intermediates。
- `794c437b1ab0a7529cc49aac7dfca3c6fd3cd80e` — Android WORK_STATUS。
- `8d84f336e027050067519d140de6db7e1aee5596`、`c98774cd8a1aa4ba53b1bf8c5fccf3f40ef064a8` — 報告格式與 WORK_PROMPT path rule 文字修正。
- `aef37cbf10e03bdb3a8b715e778360a7f648d83b`、`c287e224c0e1a54ddf364f80d91eb2d7efc26ac3` — BUILD_ENVIRONMENT path rule 與官方工具文件更新。
- `691c8c1709dd53fdcdf7ce891c0a7588e0c76a80` — README evidence/path 修正。
- `d04132e77458b3921ba493203b418c60e33ff5c3` — 報告工具文件依據補充。

## 下一步

在原 Windows MSYS2 UCRT64 環境重新執行：

```bash
bash scripts/build.sh debug
```

確認 AAPT2 能完成 resource compile/link，再驗證 zipalign、apksigner、APK contents 與 ELF dynamic section。若仍出錯，依新的第一個錯誤更新 logs／修正，不可先進入更高層 Android renderer 移植並將 package pipeline 標成通過。

## 已核對的工具文件

- Android Developers, **AAPT2**：https://developer.android.com/tools/aapt2。文件確認 `compile --dir` 用來掃描 resource directory，編譯產物需在 link 階段作為輸入；`--dir` 會重新編譯目錄中的所有資源。
- Cygwin Project, **cygpath**：https://cygwin.com/cygwin/cygwin-ug-net/cygpath.html。文件確認 `-m` 輸出 Windows-style path 並使用 forward slashes，`-a` 要求 absolute path；因此 wrapper 使用 `cygpath -am`，在 Windows process boundary 提供絕對路徑但不引入反斜線。
