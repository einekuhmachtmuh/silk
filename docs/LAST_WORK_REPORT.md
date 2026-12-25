# Last Work Report — native-armv8-dev

Date: 2026-12-25

## Work target

Investigate and correct the Android Debug runtime exit before the first scene draw.

Branch: `native-armv8-dev`

Starting HEAD: `5f014cd80f48240f981e5be6f0e5e63b2ff4fb4c`

## Evidence read

- `docs/WORK_PROMPT.txt`, `docs/LAST_WORK_REPORT.md`, `docs/android/WORK_STATUS.md`, `tests/compile.log` and `tests/debug.log` were read before source changes.
- Also inspected the Android implementation plan/detail, Vulkan optimization guide, legacy SILK source audit, matching `silk.html` camera-order code, Vulkan pipeline header/implementation, smoke initialization and teardown, Android.mk, and environment checker.
- `tests/compile.log`: 139 lines, blob `f0d9ee783c58cb8622a3e006f19c1ec123443d89`. It records NDK arm64-v8a Debug compilation/link and APK packaging, but includes a Clang warning at `android_vulkan_smoke.c:2600`: a `VkPhysicalDevice *` is passed where `VkPhysicalDevice` is required. It also contains the existing native-app-glue strict-prototype and `app_dummy` deprecation warnings.
- `tests/debug.log`: 55 lines, blob `e4dc8aa5e42f0294516bad15fa3c85f11ed7d25b`, timestamp `2026-12-25T10:09:18Z`; Xiaomi 22041219NY / Android 12 API 31 / Mali-G57 MC2 / Vulkan 1.1.177. The last event is `Recreating Vulkan surface/swapchain: window initialized.`; there is no pipeline-creation/frame/draw evidence and no `SESSION_END`. This bounds the observed session but does not provide a tombstone, signal number or native stack.
- Neither test log was modified.

## Root cause

- `silk_vk_scene_hosiery_pipelines_create()` is declared and defined with a by-value `VkPhysicalDevice physical_device` parameter. Its pipeline factory passes this handle to `vkGetPhysicalDeviceProperties()` and `vkGetPhysicalDeviceFormatProperties()`.
- The smoke initialization first creates the opaque pipeline correctly, then creates the transparent HOSIERY pipeline. The latter call passed `&silk_android_vulkan_smoke.physical_device`, i.e. a pointer to the handle rather than the dispatchable handle value.
- This invalid argument is consumed during HOSIERY pipeline initialization, before frame-slot setup and before the frame command buffer records any indexed draw. The factory's null check cannot detect the extra pointer level because the address itself is non-null.
- The erroneous argument was introduced in commit `da5e53745b1f3955d7fcb0074569a2b28f059ba4` (Render HOSIERY through ordered transparent face passes).
- The source/compiler diagnostic is a high-confidence explanation for the pre-draw failure and matches the available event boundary. The supplied device log does not contain a fatal-signal stack, so the exact faulting instruction and exclusivity of this root cause remain unverified until the corrected APK is run on-device.

## Changes

1. `src/renderer/vulkan/android_vulkan_smoke.c`
   - Pass `silk_android_vulkan_smoke.physical_device` by value to `silk_vk_scene_hosiery_pipelines_create()`.
   - Commit `b3d98153c29570d6422037721945226f11269178` — Fix Vulkan physical-device handle passed to HOSIERY pipeline.

2. `android/jni/Android.mk`
   - Add `-Werror=incompatible-pointer-types` to the Android native target so future pointer-depth mismatches fail compilation instead of being left as warnings.
   - Commit `4a907661ff857be50767d584e6ec04cc1e1e3ea7` — Fail Android builds on incompatible pointer types.

3. `scripts/check_android_env.sh`
   - Assert that the Android.mk pointer-type error policy remains present.
   - Commit `a29e96f77ad1078cb38bd2e922e20aeb0ebf7982` — Check Android pointer-type warning policy.

4. `docs/android/WORK_STATUS.md`
   - Append §44 documenting the root cause, changes, recursive impact review, evidence and unexecuted tests; correct the summary rows to describe the 139-line pre-fix compile log and 55-line incomplete device log.
   - Commits `63899b81587690eba2185d26496816091e140cf0` and `a5be09d3781ff206d1e37682d91629eb456059cb`.

5. `docs/android/IMPLEMENT_PLAN.md`
   - Correct the Phase 4/5/6 verification summaries and §17 record to distinguish pre-fix build/package evidence from incomplete device runtime evidence and the unbuilt correction.
   - Commit `1502b45a7508a4432dbc09c1b2c58c5840aa2cd3`.

6. `docs/android/IMPLEMENT_DETAIL.md`
   - Update §22.11 verification boundary with the actual compile warning, device-log stopping point, fix and remaining validation gate.
   - Commit `a16d83dc55b78ee6a43039111c01b891b4115f9d`.

## Recursive impact review

- Rechecked the `VkPhysicalDevice` selection/storage path, logical-device creation, physical-device/surface capability queries, geometry upload, pipeline layout, opaque pipeline, HOSIERY pipeline, frame-resource creation and related call sites. The remaining inspected device-handle calls pass the handle value; no second pointer-to-handle misuse was found.
- Rechecked the generic pipeline factory's handle validation and the first physical-device queries. The fix corrects the caller's argument; it does not change the API signature or Vulkan object ownership.
- Rechecked pipeline creation and partial-failure cleanup, then teardown order. GPU geometry, HOSIERY/opaque pipelines, frame resources/query pools, pipeline layout, shader modules/frame slots, framebuffers, render pass, swapchain/device, surface and instance remain under their existing owners and cleanup path. No in-flight synchronization or destruction order was changed.
- No changes were made to render-pass/pipeline state, opaque/HOSIERY draw ordering, per-leg far-to-near sorting, back/front-face passes, blend/depth state, shader/SPIR-V ABI, geometry packing/upload, CPU simulation, input/lifecycle, assets or package metadata, other than the compiler guard.
- Checked the legacy HOSIERY transparency intent against `docs/android/legacy/SILK_REF.md` §4.4 and the actual `silk.html` camera-relative render-order expression. No observable transparency/order behavior was changed.
- The Android implementation plan/detail were reviewed and their current verification summaries were corrected to match the supplied logs. The source correction remains a call-site type fix and compile-time guard, not an architecture or renderer-contract change; the current evidence and remaining gate are recorded in WORK_STATUS §44.

## Verification

Executed/read-back:

- Read back the updated GitHub source and confirmed the HOSIERY call now passes the handle value.
- Read back Android.mk and the environment checker and confirmed both compiler-guard layers are present.
- Ran a local Clang C typedef fixture: the by-value handle call compiles, while taking the address of that handle fails under `-Werror=incompatible-pointer-types`. This validates the compiler diagnostic behavior only; it is not a build of the repository or Android target.
- Confirmed the existing compile/debug logs remain unchanged.

Not executed:

- Full `bash -n` for `scripts/check_android_env.sh`.
- `bash scripts/check_android_env.sh --build`.
- Android NDK Debug/Release compilation, APK packaging/signature/alignment audit, device installation/launch, Vulkan validation layers, or physical-device rendering after the fix.

This execution has no local repository checkout, pinned Android NDK/SDK, MSYS2 CLANG64, PowerShell or adb. Therefore the exact branch revision has not been rebuilt or run on the target device. Do not mark current HEAD build-PASS or device-PASS. The old `tests/compile.log` necessarily retains the pre-fix warning and the old `tests/debug.log` remains an incomplete pre-fix session; neither is evidence for the corrected revision.

## Required next verification

1. On the configured build host, run `bash scripts/check_android_env.sh --build`, then a fresh Debug build (and Release build) of this exact branch HEAD. Confirm the source compiles with the new pointer-type error policy and APK audit completes.
2. Install that exact Debug APK on the Xiaomi Android 12 device and reproduce launch. Check logcat and the newly generated device `/storage/emulated/0/debug.log` for both HOSIERY pipeline creation records and subsequent frames.
3. If the app still exits, collect the matching Android tombstone/logcat fatal-signal stack alongside the new device log. Do not replace or edit device logs with synthesized content.
