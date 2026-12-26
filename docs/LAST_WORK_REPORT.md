# Work Report

## 2026-12-26 — Debug WSI output and NativeActivity teardown observability

- Branch: `native-armv8-dev`
- Starting source/log snapshot: `53a4c625a87c8eb432e2cf3d9c00cf63680ae0fc`
- Existing WSI implementation commit: `1dbcfb3c74a7aab57c6a56a8ec446fe283b50b20`
- Existing WSI source record / verification-boundary commit: `41a27b9becb2bddabb95eed98514205c58e34a5c`

## Summary

The current saved Debug build log is 71 lines and the current device log is 271 lines. The build log records NDK r30 / Android API 31 / arm64-v8a, Vulkan GLSL-to-SPIR-V 1.3 reflection, compilation of `android_vulkan_smoke.c`, native shared-library link, APK ZIP alignment, APK Signature Scheme v3 verification, and ELF/payload audit success. Its commit follows the WSI sRGB selector source series, although the log does not contain an exact source hash.

The device log records Xiaomi 22041219NY / Android 12 API 31 / Mali-G57 MC2 / Vulkan 1.1.177, successful scene-renderer initialization on window creation and resize recreation, stocking/skirt drag, two-finger camera takeover, and pause/stop/destroy events. The user reports that Debug build succeeded and existing phone UI functions work normally.

Two evidence gaps remain in that saved session:
- The selector's numeric `VkFormat` and `VkColorSpaceKHR` were emitted to Android logcat, not the app-owned `/storage/emulated/0/debug.log`.
- The saved debug file ends after `APP_CMD_DESTROY` and contains no `SESSION_END`. This omission alone does not establish a crash, hang, or normal process exit.

This change adds Debug-only app-file diagnostics for those two gaps. It does not alter WSI selection or rendering behavior.

## Changes

### `src/renderer/vulkan/android_vulkan_smoke.c`

- Add a Debug-only helper that formats the selected numeric output pair as `SWAPCHAIN_OUTPUT_CONTRACT format=... color_space=...`.
- Call it after `vkCreateSwapchainKHR` succeeds and the selected `format` and `color_space` have been stored.
- Keep the existing Android logcat message unchanged.
- The helper runs once per successful swapchain generation, including existing resize/configuration recreation; it is not in the per-frame path.

### `src/platform/android/android_entry.c`

- Record `EXIT_CLEANUP_BEGIN reason=...` once the NativeActivity event loop exits and before cleanup begins.
- Record markers after the existing Vulkan destroy call, jobs-shutdown block, and core-destroy block return.
- Keep the existing cleanup order and leave `silk_android_debug_log_finish(exit_reason)` after all three markers, so `SESSION_END` remains the last session record.
- The markers identify call/block return boundaries only. They do not certify that every internal Vulkan destroy or pthread join operation succeeded.

### `scripts/check_android_env.sh`

- Require the app-owned swapchain output logger and its existing log event call.
- Require the teardown markers and check their order against the cleanup sequence.
- These checks are static source assertions, not a substitute for executing the script or building the APK.

### Documentation

Updated:
- `docs/android/WORK_STATUS.md`
- `docs/android/IMPLEMENT_PLAN.md`
- `docs/android/IMPLEMENT_DETAIL.md`
- `docs/LAST_WORK_REPORT.md`

The status and plan now distinguish the saved WSI build/device evidence, the user's current test report, the missing numeric output/session-end entries, and the still-unverified diagnostic patch.

## Recursive impact review

- The WSI logger is called only after successful swapchain creation and after the renderer state receives the selected output values. Existing resize/configuration recreation re-enters the same path.
- The header include, helper, and call are guarded by `SILK_DEBUG`. `android/jni/Android.mk` already compiles `android_debug_log.c` only for the Debug target; Release does not acquire a logger symbol dependency.
- The output helper uses a bounded stack buffer and validates `snprintf`'s return value before logging. The existing logger retains its session-ready/null checks and file-sync behavior.
- Teardown markers are emitted on the existing NativeActivity main thread after the same cleanup calls/blocks. No cleanup stage was moved, skipped, retried, or reordered.
- No changes were made to the selected-format algorithm, Vulkan resource owners, image views, render pass, framebuffer, pipeline, queue, semaphores, fences, frame slots, synchronization, shaders, scene ABI, vertex stride, frame UBO, simulation, derived data, camera, touch ownership, picking, assets, or Windows/D3D11 source.
- No per-frame logging, Vulkan call, GPU work, synchronization, or allocation was added.

## Files changed

- `src/renderer/vulkan/android_vulkan_smoke.c`
- `src/platform/android/android_entry.c`
- `scripts/check_android_env.sh`
- `docs/android/WORK_STATUS.md`
- `docs/android/IMPLEMENT_PLAN.md`
- `docs/android/IMPLEMENT_DETAIL.md`
- `docs/LAST_WORK_REPORT.md`

GitHub Contents API writes created a sequential commit series, one file per commit; this is not a single atomic commit:
- Renderer output logging: `2fe8ba337376f20b0f74a4a687d745490aff33db`
- NativeActivity cleanup markers: `443ce929aab0ca431cc77017d0a4ff75ba5da4f1`
- Source checker: `26a8bcc8e98083d7f33a0ba14ae4e71981fd6f89`
- Work status: `9d38411d073d06b7f93a0705d0d8ccda31c6a3fd`
- Implementation plan: `c3e9c0c95fe780829d558191c1d93fdae6d255cb`
- Implementation detail: `91f7868d07834b5dac54a0e90fdaa3b090465b8f`

## Verification boundary

The existing 71-line `tests/compile.log` (blob `109c1473af8beb8c29058d979a69205e936252d2`) and 271-line `tests/debug.log` (blob `17128512827c419dfae7f7e329b0dfb5431d0e4a`) were read and left unchanged. They provide evidence for the preceding WSI source snapshot, not for this diagnostic patch.

This execution environment has no local repository working tree with the pinned MSYS2 CLANG64 / NDK / SDK toolchain and no connected adb device. Therefore the following were **not run** for this patch:
- `bash scripts/check_android_env.sh --build` or the host regression suite;
- pinned NDK Debug or Release compilation;
- APK packaging/install after the diagnostic additions;
- Android device runtime or inspection of the newly added `SWAPCHAIN_OUTPUT_CONTRACT` and cleanup markers;
- Vulkan validation layers or matched near/middle/far material captures.

No test log or screenshot was fabricated or replaced. Do not mark this diagnostic patch build-PASS or device-PASS until those actual runs succeed.

## Next verification

1. Run the prescribed MSYS2 CLANG64 environment checker and full host regression suite.
2. Build both Debug and Release with the pinned NDK r30 / API 31 toolchain; inspect compiler output, APK alignment/signature, ELF dependencies, and packaged SPIR-V.
3. Install the new Debug APK on the target Android device. Confirm the app-owned log includes the numeric `SWAPCHAIN_OUTPUT_CONTRACT`, all three cleanup markers, and a final `SESSION_END`. Compare the numeric pair with the source candidate order and Vulkan enum definitions.
4. Confirm renderer initialization, resize recreation, existing drag/camera gestures, and lifecycle behavior. Only replace `tests/debug.log` with a file copied from that actual run.
5. Continue the separate optical acceptance gate with matched near/middle/far captures under fixed pose, stretch, camera, lighting, exposure, and background. No physical material calibration is claimed by this diagnostic work.
