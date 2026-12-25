# Last Work Report — native-armv8-dev

Date: 2026-12-25

## 工作目標

調查使用者回報的 Windows/MSYS2 CLANG64 Debug NDK build 在
\`geometry.c\` compile 附近以 status 2 結束。讀取工作提示、前次報告、工作狀態
與完整 build/device logs；核實 geometry source 與既有成功建置快照，修正可確認
的 build-system 風險與診斷缺口，更新相應文件。

## 錯誤證據判讀

- 使用者貼出的輸出包含 NDK Clang command、\`make: Leaving directory\`、
  以及 \`scripts/build.sh\` 透過 PowerShell 執行 ndk-build 的 status 2。
  該 excerpt 沒有 Clang \`error:\`／\`fatal error:\`、\`make: ***\`、
  process signal 或其他直接失敗診斷。因此目前只能確認 ndk-build 子程序失敗，
  不能只憑最後顯示的 \`geometry.c\` Compile 標籤認定它就是失敗 translation unit。
- 已讀取目前完整 \`tests/compile.log\`：226 lines，blob SHA
  \`e0045212995d88599fa833238365ec8cf65a37d1\`。既有 log 的 line 168–170
  顯示 \`geometry.c\` 的 NDK Clang compile command 後接續進入
  \`SharedLibrary : libsilk_android.so\`，再完成 native link、APK alignment
  與 v3 signing。舊 log 的 source list 不包含新加入的
  \`scene_frame_resources.c\`，故不能視為目前 branch 全部 source 的 build PASS。
- GitHub contents API 比對 \`src/geometry.c\` 在舊 build snapshot commit
  \`13f2256ce0759540495baf5bccbf00b9ca3d2a6e\` 與目前 branch 的 blob SHA；
  兩者完全相同，都是
  \`2c22ce44fc2dedfec59f5eae73e5ebceedc3d15c\`（7,612 lines）。因此本輪不任意
  修改 geometry implementation。
- command line 中 \`-O0\` 位於 \`-O3\` 之前；依 option order，最後的
  \`-O3\` 生效。這是既有 \`Application.mk:APP_CONLYFLAGS\` policy，不是足以
  解釋 status 2 的證據。C11／warning flags 則由 APP_CFLAGS 與 LOCAL_CFLAGS
  重複提供，已去重。
- NDK build 原先預設 \`-j4\`。多個 translation units 可同時編譯，最後可見的
  Compile 標籤不保證就是第一個失敗的 unit；在較大的 \`-O3 -g\` build 中，
  parallel compiler memory pressure 也是待排除的可能性，但本輪沒有證據能確定
  前次失敗就是 OOM。

## 修改內容

1. \`scripts/build.sh\`
   - 將 \`SILK_BUILD_JOBS\` 預設從 4 改為 1，並要求正整數；仍可由環境變數覆寫
     以開啟平行 build。
   - 將實際 job count 寫入 \`build/package/<mode>/build-config.txt\`。
   - Linux \`ndk-build\` 與 Windows PowerShell/\`ndk-build.cmd\` 都將合併後的
     stdout/stderr 用 \`tee\` 同步輸出並保存至
     \`build/android/<mode>/ndk/ndk-build.log\`。
   - 使用 \`PIPESTATUS\` 保存 NDK 子程序原始 exit status；若 NDK 成功但 tee
     失敗，則回報 tee status。失敗診斷會列出完整 log path。

2. \`android/jni/Android.mk\`
   - \`LOCAL_CFLAGS\` 移除已由 \`Application.mk:APP_CFLAGS\` 全域提供的
     \`-std=c11 -Wall -Wextra -Wpedantic\`；保留 module-specific
     \`-DSILK_BUILD_TESTS=0\` 及既有 Debug/Release macros。
   - 沒有修改 \`Application.mk\` 的 \`APP_CONLYFLAGS += -O3\`，也沒有變動
     Debug／Release optimization policy。

3. \`scripts/check_android_env.sh\`
   - 新增檢查：serial default、job count 記錄、NDK output logging、
     PIPESTATUS exit-status preservation。
   - 確認 C11／warning flags 定義於 APP_CFLAGS，並禁止 Android.mk 重複宣告。

4. 文件
   - \`docs/android/IMPLEMENT_DETAIL.md\` 新增 §22.12。
   - \`docs/android/IMPLEMENT_PLAN.md\` 新增 §22。
   - \`docs/android/WORK_STATUS.md\` 新增 §38。
   - 本文件完整替換，保留錯誤證據、實作範圍與未執行測試。

## Recursive impact review

- \`src/geometry.c\`、所有 geometry declarations/callers、profile/scene/stocking/
  skirt source、CPU simulation、worker/job scheduling、mesh ABI 與 renderer scene
  topology 均未修改。
- Android.mk 的全域 C flags 去重保留 C11 與 warning set；module-specific
  Debug/Release macros、NDK target ABI/API、linker flags、Vulkan source list、
  shader build/packaging graph 均未改變。
- Build wrapper 僅改變 NDK invocation concurrency default、output capture 與
  build metadata。NDK command exit status 維持原值；成功時 tee 不更改 build
  result，失敗時完整 NDK stdout/stderr 留在 build directory。
- \`tests/compile.log\` 和 \`tests/debug.log\` 均未修改。沒有更動 Vulkan ABI、
  SPIR-V/GLSL、CPU simulation、touch/input、NativeActivity lifecycle 或
  Windows/D3D11 source。

## 驗證與限制

- 已重新讀取 \`docs/WORK_PROMPT.txt\`、\`docs/LAST_WORK_REPORT.md\`、
  \`docs/android/WORK_STATUS.md\`、Plan／Detail，以及完整既有
  \`tests/compile.log\`／\`tests/debug.log\`。
- 已完成 GitHub source-level readback 與 blob SHA 比對；修改檔案及文件均已寫入
  \`native-armv8-dev\`。
- 在可用 Linux Bash 上，針對 log-capture pipeline 的等價最小 harness 執行
  \`bash -n\`；模擬 compiler exit status 23，確認 stderr 進入 tee log 並且
  function 原樣返回 23；另確認成功狀態維持 0。這是 pipeline mechanism
  harness，不是對完整 \`scripts/build.sh\` 或 MSYS2 PowerShell wrapper 的語法/
  runtime 驗證。
- 本執行環境沒有 MSYS2 CLANG64、PowerShell、Android SDK/NDK 或 adb；
  Linux host Clang 不能替代 NDK AArch64/Bionic compile。GitHub checkout 亦無法
  透過本機 Git 網路取得（DNS 無法解析 github.com）。因此未執行完整
  \`bash -n scripts/build.sh\`、\`check_android_env.sh\`、host regression、
  Debug/Release NDK build、APK package/signature/install 或實機測試。
- 本輪修正了可確認的 build concurrency／diagnostic capture 問題，但由於原始
  excerpt 缺少第一個 compiler diagnostic，不能宣稱真正失敗 source 已定位，
  也不能宣稱 NDK compilation failure 已完全解決。下一次 MSYS2 CLANG64
  \`bash scripts/build.sh debug\` 預設 serial 執行；若仍失敗，須先檢查
  \`build/android/debug/ndk/ndk-build.log\` 的第一個 \`error:\`／
  \`fatal error:\`／\`make: ***\`，再針對該 translation unit 修正。
- 可確認沒有把舊 \`tests/compile.log\` 的成功記錄冒充新 source 的 build result；
  也沒有修改或偽造兩份 evidence logs。

## 本輪 commits

- [Serial NDK build and complete log capture](https://github.com/einekuhmachtmuh/silk/commit/c3ca010e022401f1f5d1b41c60a17916ac35667f)
- [Fix shell variable expansion in build wrapper](https://github.com/einekuhmachtmuh/silk/commit/6fc8e3015d5b8848f461ec4f3c80ecb3ce3058d2)
- [Remove duplicate Android.mk C compiler flags](https://github.com/einekuhmachtmuh/silk/commit/6bbcd60760f3b8a9d957a115bafef24b3e19207e)
- [Validate NDK logging/jobs and C flag source](https://github.com/einekuhmachtmuh/silk/commit/870c1b58929692b4fbaa012fb6af073d1556945f)
- [IMPLEMENT_DETAIL §22.12](https://github.com/einekuhmachtmuh/silk/commit/759cd435979f989339f175461d0b5f3ae476e162)
- [IMPLEMENT_PLAN §22](https://github.com/einekuhmachtmuh/silk/commit/79a835d8945f3bff5bb2ee68ba225cfffc99d8b8)
- [WORK_STATUS §38](https://github.com/einekuhmachtmuh/silk/commit/1dd22b7dd518e6679f77ac85f554a424015f072b)
