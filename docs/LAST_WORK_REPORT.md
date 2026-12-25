# Last Work Report — remaining zoom-policy reference in Win32 source

Date: 2026-12-25
Branch: `native-armv8-dev`

## Cause

The reported failure is an environment preflight rejection, not a C syntax error from the Android NDK compiler. `scripts/build.sh:42` invokes `scripts/check_android_env.sh --build`; its repository consistency phase scans every C/H file below `src/` for the deleted zoom-policy identifiers.

The previous change removed the last Android picker reference in `src/renderer_pick.c`, but a full tracked-source audit found two remaining references in `src/win32_app.c`, inside `silk_win32_run_input_integration_tests()`:

```c
app.camera.zoom_factor > SILK_CAMERA_MIN_ZOOM_FACTOR &&
app.camera.zoom_factor <= SILK_CAMERA_MAX_ZOOM_FACTOR
```

Android.mk does not compile `win32_app.c`, so this file is not an Android NDK translation unit. Nevertheless, the checker deliberately scans shared source for removed API identifiers, and its failure was correct. Removing the checker or restoring the old macros would conceal the stale dependency and reintroduce the obsolete policy.

## Changes

- `src/win32_app.c`: include `silk_math.h`; replace the obsolete [1,8] assertion with a Debug integration assertion that the zoom factor remains finite and positive and increases after a positive wheel event. The existing mouse-wheel message routing and the out-of-client no-change test remain intact.
- `scripts/check_android_env.sh`: retain the source-wide C/H prohibition, now report exact matching file/line entries, and distinguish grep's no-match status (1) from an actual scan error.
- `docs/android/WORK_STATUS.md`: update current zoom/picking state and add §49.
- `docs/LAST_WORK_REPORT.md`: replace this report with the present diagnosis, changes, impact review and verification boundary.

## Recursive impact review

- **Shared camera policy:** `camera.c` continues to validate a positive finite float; candidate zooms remain subject to focus and orthographic-MVP representability checks. The per-event wheel delta guard remains separate from any accumulated zoom-factor bound. No min/max zoom range was reintroduced.
- **Win32 integration test:** the new check uses the value before the wheel event as a baseline. `silk_camera_zoom_at()` multiplies by `exp(wheel_delta * 0.0019)`, so a positive wheel delta should increase the factor. The finite/positive check directly matches the shared camera contract.
- **Android target:** Android.mk's source list remains unchanged and does not include `win32_app.c`. No Android entry, input owner, picker, renderer, Vulkan resource, shader ABI, asset or APK packaging path changed.
- **Regression/checker:** the existing Android core pointer-ray regression continues to cover zoom factors 0.5 and 10 and failure-atomic rejection of zero. The checker still scans all C/H source, including adapters not built by Android; it now produces actionable diagnostics rather than weakening the rule.
- **Legacy semantics:** `silk.html` still clamps its original UI zoom to [1,8]. The native branch's `WORK_PROMPT.txt` explicitly removes cumulative zoom bounds; the legacy HTML clamp is not a reason to keep the old constraint in native source.

## Evidence read

- `docs/WORK_PROMPT.txt`, previous `docs/LAST_WORK_REPORT.md`, and `docs/android/WORK_STATUS.md`.
- Full `tests/compile.log` (156 lines) and `tests/debug.log` (171 lines).
- All 67 tracked `src/**/*.c` and `src/**/*.h` files; before the fix, only `src/win32_app.c` retained the two removed identifiers.
- `src/camera.c`, `src/camera.h`, `src/silk_math.h`, `src/math.c`, `src/app.h`, `src/win32_app.c`, `android/jni/Android.mk`, `scripts/test_android_core.sh`, and the checker/build scripts.
- `docs/android/legacy/SILK_REF.md` orthographic camera/ray sections and the actual `silk.html` `placeZoom`, `zoomAt` and wheel handler.

The saved compile log is a previous successful NDK r30 / API 31 / arm64-v8a Debug build and APK validation snapshot. It predates the current change and does not contain this preflight failure. The saved device log is also a previous session and cannot validate this source change. Neither log was modified.

## Verification boundary

GitHub source was modified and subsequently read back for verification. The active runtime has no local repository checkout, pinned Android NDK/SDK, MSYS2 CLANG64 or adb. Consequently, `bash -n`, `scripts/check_android_env.sh --build`, POSIX host regression runners, NDK Debug/Release builds, APK packaging and device tests were not run. No test or build PASS is claimed.

After this commit, run `bash -n scripts/check_android_env.sh`, `bash scripts/check_android_env.sh --build`, and then the Debug build on the pinned MSYS2 CLANG64 / NDK r30 host. Replace `tests/compile.log` only with the real output from that build.
