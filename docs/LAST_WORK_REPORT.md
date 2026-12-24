# 本輪工作報告（2026-12-24：Android POSIX jobs regression harness）

## 結論

本輪新增可重複的 host POSIX regression harness，讓 Android pthread jobs backend 不再只依賴一次性的臨時測試：

- 新增 `tests/android/android_jobs_test.c`。
- 新增 `scripts/test_android_jobs.sh`。
- GCC 14.2.0、Clang 17 與 GCC AddressSanitizer／UndefinedBehaviorSanitizer 測試均通過。
- 更新工作提示、Plan、Detail、Build Environment、README 與 WORK_STATUS，使目錄與測試狀態不再沿用過時的「tests/android 只有 .gitkeep」描述。

**本輪沒有完成 Android NDK build，也沒有執行 Android device test。** 當前執行環境沒有 Android NDK、SDK、Build-Tools 或 adb；因此不得把 host POSIX PASS 轉述成 Bionic／arm64-v8a／APK PASS。

## 開始前讀取與證據基線

依 `docs/WORK_PROMPT.txt` 完成讀取：
- `docs/WORK_PROMPT.txt`
- `docs/LAST_WORK_REPORT.md`
- `docs/android/WORK_STATUS.md`
- `tests/compile.log`
- `tests/debug.log`
- `docs/android/IMPLEMENT_PLAN.md`
- `docs/android/IMPLEMENT_DETAIL.md`
- `docs/android/ACTIVITY_DECISION.md`
- `docs/android/BUILD_ENVIRONMENT.md`
- `docs/android/NAMING_CONVENTIONS.md`
- `docs/android/VULKAN_GL_OPT_GUIDE`
- `README.md`

### 既有 build log

`tests/compile.log` 共 60 行，記錄 Windows host、NDK revision `30.0.16248370`、SDK Platform 31、Build-Tools 37.0.0、JDK 17.0.12。實際編譯的 native source 是 `android_entry.c`、`android_debug_log.c`、`android_vulkan_smoke.c`，並完成 `libsilk_android.so` link/install、APK ZIP alignment、apksigner v3 verification 與 ELF/package checks。該 log 早於 `android_jobs.c` 加入，不能證明最新 target source build 成功。

### 既有 device log

`tests/debug.log` 共 63 行，記錄 2026-12-24T10:41:03Z 的 Xiaomi 22041219NY、Android 12/API 31、AArch64、Mali-G57 MC2、Vulkan device API 1.1.177。紀錄顯示 surface/swapchain 建立、one-shot clear/present 與 resize recreation 成功，並記錄 pause/focus loss/term window/stop。沒有 `SESSION_END`；僅能說未留下正常結束 marker，不能單獨推論 crash。這是既有 smoke evidence，不是本輪新增 test 的實機驗證。

## 新增測試範圍

`android_jobs_test.c` 使用現有 `jobs.h` public API，測試：
- pool 尚未初始化及 shutdown 後的 caller-thread fallback；
- 0 item、grain 邊界、最小 grain 為 0、remainder partition 與 exact-once range coverage；
- callback failure propagation 與所有 ranges 完成後才返回的 barrier；
- 16 個 concurrent callers，各執行 24 batches；
- `silk_jobs_wait`、重複 init/shutdown 與 32 次 pool lifecycle cycles；
- automatic worker sizing 上限與 zero-worker fallback。

`test_android_jobs.sh` 以 C11、`-Wall -Wextra -Wpedantic -Werror`、POSIX pthread 編譯 branch 的 Android backend 與測試程式；可由 `CC` 選擇 host compiler，並可透過 `SILK_TEST_SANITIZERS=1` 啟用 ASan／UBSan。

## 實際執行結果

| 指令 | Host compiler | 結果 |
|---|---|---|
| `bash scripts/test_android_jobs.sh` | GCC 14.2.0 | PASS |
| `CC=clang bash scripts/test_android_jobs.sh` | Clang 17 | PASS |
| `SILK_TEST_SANITIZERS=1 bash scripts/test_android_jobs.sh` | GCC 14.2.0 + ASan／UBSan | PASS；無 sanitizer diagnostics |

本輪測試使用的 `android_jobs.c` blob SHA 為 `fcb03a556e6a2e42e7ca7ba6a357ecd7f7de48ce`，`jobs.h` 為 `cf571883b0a8bc1f8c807ee177a98ca58fb5444a`，與 branch 當前兩個檔案完全相同。

## 修改檔案

新增：
- `tests/android/android_jobs_test.c`
- `scripts/test_android_jobs.sh`

修改：
- `docs/WORK_PROMPT.txt`：正確描述 smoke source 與 host-only jobs test。
- `README.md`：更新目錄樹與 host／Android test 的驗證界線。
- `docs/android/IMPLEMENT_PLAN.md`：更新 Phase 3 host test 狀態。
- `docs/android/IMPLEMENT_DETAIL.md`：補入 host regression runner contract，保留 Android test target guard。
- `docs/android/BUILD_ENVIRONMENT.md`：記錄 host test command 與限制。
- `docs/android/WORK_STATUS.md`：更新目前狀態並追加本輪紀錄。
- `docs/LAST_WORK_REPORT.md`：完整覆寫為本輪報告。

未修改：
- `src/platform/android/android_jobs.c`、`src/jobs.h`、Windows `src/jobs.c`。
- `android/jni/Android.mk`、`Application.mk`、build/package scripts。
- `tests/compile.log`、`tests/debug.log`。

## 未執行與限制

- Android NDK Debug／Release build、Bionic pthread runtime。
- 新 APK package/install/launch、Android device stress 或新的 `debug.log`。
- Android portable core tests、thread-creation failure injection、TSAN。
- Game Thread／Render Thread split、Vulkan full renderer、shader/SPIR-V、scene/asset integration。
- Perfetto、GPU/CPU benchmark、thermal sustained performance。

本輪 container 沒有 `ndk-build`、`aapt2`、`adb` 或 Android SDK/NDK 環境，且無法解析 github.com 進行 git clone；repository 狀態與檔案修改透過已授權 GitHub API 完成。

## 下一步

在原本的 MSYS2 UCRT64 pinned toolchain 環境執行：

```bash
bash scripts/build.sh debug
bash scripts/build.sh release
```

先確認最新 `android_jobs.c` 可由 NDK/Bionic 編譯與 link，且 Debug／Release APK package checks 通過；之後再開始 portable core source integration。實機測試仍須由使用者安裝新 APK，並手動以裝置產生的新 log 取代 `tests/debug.log`。
