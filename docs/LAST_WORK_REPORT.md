# Work Report

## 2026-12-26 — Debug APK source provenance

- Branch: `native-armv8-dev`
- Parent source snapshot: `b1b22dceca4efed53a0f0670d111f5bb8878e137`
- Work type: build/debug observability; no hosiery model or renderer behavior change.

## Context and evidence reviewed

Read `docs/WORK_PROMPT.txt`, the previous work report, Android work status, both complete test logs, implementation plan/detail, Vulkan/GLSL guide, hosiery physics roadmap/rendering notes, and legacy `SILK_REF.md`.

The parent `tests/compile.log` is 72 lines (blob `db7a6f149db73629bd4b8efe315f634ef513faa2`). It records NDK r30 `30.0.16248370`, API 31, arm64-v8a; compilation of `android_entry.c` and `android_vulkan_smoke.c`; native library link; APK alignment; v3 signature verification; and payload/ELF audit.

The parent `tests/debug.log` is 225 lines (blob `09fe26794ba9b3184f6a2e66604747e765c28672`). It records Xiaomi 22041219NY／Android 12／Mali-G57 MC2／Vulkan 1.1.177; renderer initialization on window creation and resize; output pair `format=43 color_space=0` for both swapchain generations; stocking/skirt drag; two-finger camera takeover; and lifecycle events through `EXIT_CLEANUP_BEGIN`. The user explicitly explained the Back-key plus taskbar force-swipe exit procedure; missing teardown markers or `SESSION_END` in this session are therefore not treated as a failure and do not establish a crash. The logs were read only and were not modified.

## Changes

### `scripts/build.sh`

- Capture the exact Git `HEAD` commit before build preflight and validate its 40-hex form.
- Capture only the `clean`／`dirty` result of `git status --porcelain --untracked-files=all`.
- Pass both values through Windows/MSYS2 and Linux ndk-build calls.
- Record both values in the per-build `build-config.txt`.

### `android/jni/Android.mk`

- Add `unknown` defaults for direct ndk-build callers.
- Pass provenance as quoted C string macros only to the Debug target.

### `src/platform/android/android_debug_log.c`

- Include `Build revision=` and `Build tree state=` in the app-owned Debug log header before `SESSION_BEGIN`.
- Direct ndk-build callers that omit metadata report `unknown`.

### `scripts/check_android_env.sh`

- Require source-revision capture, dirty-state detection, ndk-build propagation, build-config fields, Debug macros and app-log header fields.

### Documentation

Updated `docs/android/WORK_STATUS.md`, `docs/android/IMPLEMENT_PLAN.md`, `docs/android/IMPLEMENT_DETAIL.md`, and this report.

## Recursive impact review

- Revision capture occurs after the `clean` mode early exit and before the Android environment checker.
- The captured values are immutable local build variables and are passed through both host-specific ndk-build paths.
- The macro definitions exist only in the `SILK_DEBUG=1` branch; Release does not compile the Debug logger.
- The C log format and argument list were updated together. The new fields add no JNI call, Android permission, heap allocation, synchronization operation, per-frame work or Vulkan command.
- No changes were made to NativeActivity event/lifecycle semantics, WSI format selection, Vulkan resources or synchronization, scene/vertex/frame UBO ABI, shader stages/SPIR-V schema, CPU simulation, touch picking/gesture ownership, assets, APK signing policy or Windows/D3D11 source.
- The checker additions are static assertions and are not runtime/build evidence.

## Verification boundary

The existing 72-line compile log and 225-line device log validate the parent WSI/teardown-diagnostic snapshot only. They do not validate the source-provenance patch. This execution environment has no local repository working tree, pinned MSYS2 CLANG64/NDK/SDK toolchain, or connected adb device. Consequently, the following were not run after these changes:

- Bash syntax check (`bash -n`);
- `scripts/check_android_env.sh` and the POSIX host regression runners;
- NDK Debug and Release compilation;
- APK packaging, alignment/signature and ELF/payload audit;
- installation or runtime inspection on the Android device.

Neither `tests/compile.log` nor `tests/debug.log` was changed. The patch must not be marked build-PASS or device-PASS until those commands are actually run from the committed source. On the next Debug session, confirm that the app-owned log header reports the same commit SHA as `build-config.txt`, and correctly reports `clean` or `dirty`.
