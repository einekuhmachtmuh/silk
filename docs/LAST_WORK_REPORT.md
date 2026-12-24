# 本輪工作報告（2026-12-24：Android camera multi-touch gesture integration）

## 結論

本輪已將使用者指定的觸控視角控制加入 native-armv8-dev：

- 單指滑動更新 camera yaw/pitch。
- 雙指同向拖曳更新 camera screen-plane Pan。
- 雙指連線向量的 atan2 角度差更新 camera Roll。
- 雙指距離比更新 anchor-preserving orthographic Zoom。
- 雙指 Pan／Roll／Zoom 可在同一 MOVE 中同時生效；Camera candidate 完整成功後才提交。
- NativeActivity 已註冊 onInputEvent；focus、pause/resume、window、resize/config 等 lifecycle 事件會取消 gesture。
- 新增 host regression test source/runner；**本輪尚未執行該 runner，也沒有新 NDK build 或實機觸控測試**。

## 工作提示與既有 evidence

開始前已閱讀 docs/WORK_PROMPT.txt、docs/LAST_WORK_REPORT.md、docs/android/WORK_STATUS.md、tests/compile.log、tests/debug.log，以及 Plan／Detail／SILK_REF、命名規範、Android.mk、Application.mk、entry、camera、math、現有 test script 與 silk.html 觸控片段。

- tests/compile.log 顯示既有 Debug .so install、ZIP alignment、APK v3 signature 與 package checks；沒有本輪新 source compile evidence，不能證明本輪 APK 已重建。
- tests/debug.log 的 probe 區段聲明只做 physical-device diagnostics；後續 events 另記錄 Vulkan surface/swapchain smoke one-shot clear/present 成功及 resize recreation 成功，並有 pause/focus-loss/term-window/stop events。該 log 不含本輪新增 input source 的測試。
- 使用者回報先前 APK 已安裝並正常以黑畫面啟動；這不是本輪觸控功能驗收。
- 既有 silk.html 雙指實作已用 Centroid 與 distance ratio 做 anchor-preserving zoom，但沒有 Roll；本輪 Roll 依使用者指定新增。

## Source implementation

新增：
- src/touch_gesture.h/.c：C11 gesture state machine、stable pointer ID、Centroid／distance／atan2 delta、third-pointer suppression、pointer loss 與 no-promotion。
- src/platform/android/android_input.h/.c：NativeActivity finger AInputEvent adapter，使用 surface pixel viewport。
- tests/android/android_touch_gesture_test.c：單指 orbit、雙指 pan、pinch、roll、pointer reorder、combined transform、third pointer、pointer-up cancellation test cases。
- scripts/test_android_touch.sh：GCC/Clang／可選 ASan+UBSan host runner。

修改：
- src/camera.c/.h：新增 silk_camera_roll、silk_camera_roll_at、silk_camera_zoom_by_factor_at。既有 wheel zoom API 保留。
- src/platform/android/android_entry.c：註冊 onInputEvent，initialize camera/gesture state，並於 NativeActivity lifecycle cancellation。
- android/jni/Android.mk：加入 Android input adapter、math/camera/touch core，link -lm。
- scripts/check_android_env.sh：檢查 input/camera/touch source 與 Android.mk source/libm inclusion。
- 更新 WORK_PROMPT、Plan、Detail、BUILD_ENVIRONMENT、WORK_STATUS、README 與本報告。

未修改 Windows source、D3D11/HLSL、solver、assets/shaders、tests/compile.log 或 tests/debug.log。

## Gesture semantics

- Pointer IDs 在 DOWN／POINTER_DOWN 保存；MOVE 依 ID 搜尋，不假設 pointer array order 穩定。
- 雙指 Zoom 與 Roll 都以 previous-frame Centroid 作 pivot，最後套用 centroid translation；此組合讓 pivot 隨兩指中心移動，不會單純以本幀中心重取錨點而跳動。
- Zoom factor 保持在 [1, 8]，不改變 camera.distance。既有 camera 是 orthographic；本輪 pinch 是 orthographic Zoom，並非 perspective Dolly。
- POINTER_UP 後 ignore 到 final UP；第三指或 ID loss 取消手勢；ACTION_CANCEL/lifecycle 也清除 gesture。
- 目前沒有 Android scene picker/renderer，因此單指直接更新 camera state；尚未恢復 hosiery/skirt/background hit ownership，也不會在 black-screen smoke APK 看到相機變化。這是已知整合界線，不宣稱完整互動。

## Verification status

本輪實際沒有執行：
- bash scripts/test_android_touch.sh、Clang variant、ASan/UBSan variant。
- Android NDK Debug／Release build、APK package/install。
- Android Bionic runtime、實機 single/multi-touch／lifecycle test。

執行環境可確認 host GCC／Clang 存在，但沒有本機 repository checkout、NDK build driver、Android SDK/Build-Tools 或 adb；source changes 透過已授權 GitHub repository connection 建立。不要把新增 test source/runner 寫成 PASS。

## Next gate

1. 在有 repository checkout 的 POSIX host 執行 bash scripts/test_android_touch.sh、CC=clang bash scripts/test_android_touch.sh、SILK_TEST_SANITIZERS=1 bash scripts/test_android_touch.sh。
2. 在使用者原 pinned MSYS2 UCRT64 + NDK／SDK 環境重新執行 Debug／Release build，確認 Android NDK declarations、Bionic libm linkage、ELF dependency 與 APK package。
3. 安裝新 Debug APK，先確認 Android event dispatch 不破壞 NativeActivity lifecycle；但在 scene renderer/picker 整合前，仍只能驗證 camera state plumbing，不能做可見畫面或 garment drag acceptance。
4. Scene picker 接入後，落實第二指加入時 cloth owner 的 release/settle，再用實機測試 ordinary/rise patch、skirt、blocked surface 與 background。

Source integration commit：87d9cc676f5786604123db1d1bf501d17164c5d2。Test fixture 與 anchor-preservation assertions correction commit：5c1cf8bdb733491bae54f63c02f8c221bb25c4d7。
