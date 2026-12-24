# 本輪工作報告（2026-12-24：stocking/skirt drag backend 與 CPU fixed-step frame integration）

實作 commit：[ea610bb04847168fa7ccfd16d2b990bf1989bfda](https://github.com/einekuhmachtmuh/silk/commit/ea610bb04847168fa7ccfd16d2b990bf1989bfda)。

## 結論

已把 Android touch owner routing 往下接入現有 C solver API：stocking hit 可建立 ordinary leg patch 或 rise patch；外裙 hit 可建立獨立 weighted pins；MOVE 更新 captured drag plane target；release 保留 hosiery settling 或釋放 skirt pins。NativeActivity 也新增以 Choreographer timestamp 驅動的 1/90 s CPU fixed-step frame loop。

這是 source integration，不是 build/test PASS。Vulkan 目前仍只有 one-shot clear/present smoke，沒有 SILK scene draw pass；正常黑畫面仍是預期狀態。

## 實作內容

- src/core_app.h/.c：新增 stocking/skirt drag state、begin/update/end API、patch parking、fixed-step accumulator、stocking-before-skirt solver order 與 post-step derived-data update；保留 scene initialization temporary aggregate 與 borrowed pointer rebase。
- src/platform/android/android_input.h/.c：接入 drag backend；以原 pointer ID 更新 target、不重新 pick；原 pointer up、final UP、CANCEL 與 lifecycle interruption 釋放 drag。
- src/platform/android/android_entry.c：新增 AChoreographer frame callback；monotonic timestamp 供 CoreApp accumulator 使用；pause/stop/focus/window state reset frame clock；加入 bounded 120-frame Debug CPU timing summary。
- src/stocking.c/.h：Android／host regression build 改用 Android Debug scope interface，Windows 仍用原 debug.h；公開 stocking rise threshold。
- android/jni/Android.mk 與 host core test runner 加入 stocking.c；environment checker 增加 source graph／API wiring checks。
- tests/android/android_core_app_test.c：新增 ordinary hosiery patch、target update、fixed-step accumulation、release settling、skirt pin drag、patch parking 與 derived mesh flush fixtures。
- docs/android/IMPLEMENT_PLAN.md、IMPLEMENT_DETAIL.md、WORK_STATUS.md 及本報告已更新。

## 驗證界線

- 本輪以 GitHub API 建立 source/document blobs；此執行環境無可用的本機 checkout、NDK、SDK、Build-Tools 或 adb。沒有執行 GCC／Clang、host core runner、ASan／UBSan、Android Debug／Release build、APK install/launch 或實機 drag test。
- 新 regression fixture 尚未執行，不能標示 PASS；NDK headers/signature、C11 -Werror、solver runtime stability 與 pointer/lifecycle edge cases 尚待驗證。
- tests/compile.log、tests/debug.log 保留原狀。它們只證明早先 source snapshot 的 Debug APK package、CPU scene startup、Vulkan smoke/resize 與先前 input owner records，並不涵蓋本輪 source。
- 未建立 Vulkan scene graphics pipeline、shader、GPU mesh upload 或 render passes；本輪 CPU frame callback 不會讓黑畫面出現衣料變形。

## 下一步

1. 執行 bash scripts/test_android_core.sh（GCC、Clang、ASan／UBSan），並重跑 jobs/touch host suites。
2. 在 pinned MSYS2 UCRT64 + NDK 30.0.16248370 + API 31 SDK 環境重建 Debug／Release，檢查 ELF/APK。
3. 安裝最新 Debug APK，實機測試 stocking ordinary/rise、outer-skirt drag、blocked surfaces、pointer/lifecycle cancellation 與 release settling，更新新的 tests/debug.log。
4. 再接 body pose 與 Vulkan scene renderer，才有可視覺驗證的互動輸出。

## 本輪未修改

tests/compile.log、tests/debug.log、Windows D3D11 renderer/HLSL、shader/assets 未修改。
