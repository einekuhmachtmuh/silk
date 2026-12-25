# Last Work Report — native-armv8-dev

Date: 2026-12-25

## Task

Continue the Android 12 / arm64-v8a Vulkan implementation after re-reading the branch work prompt, current work status, Plan/Detail, and both existing build/device logs. Preserve the known Debug/APK/device evidence accurately, implement the next safe renderer ABI layer, and update the corresponding documents.

## Baseline and evidence

- Read docs/WORK_PROMPT.txt on native-armv8-dev, plus docs/android/WORK_STATUS.md, IMPLEMENT_PLAN.md, IMPLEMENT_DETAIL.md, VULKAN_GL_OPT_GUIDE, the relevant legacy renderer reference sections, and the full current tests/compile.log / tests/debug.log contents.
- The branch head before this work was 13f2256ce0759540495baf5bccbf00b9ca3d2a6e (test log, 2026-12-25T07:17:01Z).
- The current saved compile log records host core/jobs regression and sanitizer passes, SPIR-V 1.3 ABI validation, 25 AArch64 NDK C translation units, native library link, APK zipalign verification and v3 signing. It does not cover the new frame-uniform helper committed below.
- The current saved device log records Xiaomi model 22041219NY / Android 12 API 31 / AArch64 / Mali-G57 MC2 / Vulkan 1.1.177, successful NativeActivity resume/window lifecycle, surface/swapchain creation, scene-geometry upload smoke and swapchain recreation. It contains no draw command or visible scene-render evidence, and ends at APP_CMD_DESTROY without SESSION_END.

## Changes

1. Added src/renderer/vulkan/scene_frame_uniform.h/.c.
   - Added a Vulkan-header-independent CPU helper for constructing the existing 160-byte SilkVkFrameUniform.
   - Validates camera/body-transform/aspect/light/intensity inputs and publishes output only on success.
   - Documents that camera row-major row-vector bytes, interpreted as GLSL column-major bytes, represent the required mathematical transpose for column-vector multiplication. It intentionally does not reorder the 16 floats.
   - Builds body_model from SilkBodyTransform (Z rotation plus world-X translation); renderer_scene_build_geometry does not bake this separate group transform into the mesh streams.

2. Added portable regression coverage.
   - tests/android/android_core_app_test.c compares CPU row-vector and GLSL column-vector transforms using a non-symmetric sample, checks std140 fields, validates the source body-group transform against a non-symmetric point, and checks failure atomicity.
   - scripts/test_android_core.sh compiles the new CPU-only module.
   - android/jni/Android.mk includes the helper in the Android native target.

3. Updated static source/build-graph validation.
   - scripts/check_android_env.sh checks the new header/source, Android.mk and host-test source-list integration, the matrix-equivalence regression and the absence of Vulkan runtime headers in the CPU-only module.

4. Updated project documents.
   - docs/android/IMPLEMENT_DETAIL.md §22.2 and §22.10 document the matrix byte interpretation, API contract, test coverage, source body-group matrix and current non-integration boundary.
   - docs/android/IMPLEMENT_PLAN.md §20 records the frame-uniform ABI preparation step and the remaining render/profile gates.
   - docs/android/WORK_STATUS.md §36 records the implementation, impact review, pre-existing logs and validation limitations.
   - Replaced this last-work report.

## Impact review

- No GLSL source, SPIR-V ABI, SilkVkFrameUniform layout, descriptor/pipeline layout, geometry packer/buffer owner, frame-slot synchronization owner, Android lifecycle, fixed-step simulation, input owner, package metadata, or legacy Windows/D3D11 source was changed.
- The new helper is not called by the frame loop yet. It creates no Vulkan object, buffer, descriptor, command buffer, timestamp query or draw; the one-shot clear/present behavior and expected black screen remain unchanged.
- Recursive audit confirmed the CPU scene meshes remain in body-group local coordinates: renderer_scene_build_geometry only exposes borrowed mesh streams, while renderer picking applies the inverse SilkBodyTransform to world-space rays. The frame UBO therefore carries the corresponding forward Z-rotation/world-X-translation matrix. If the CPU scene ownership/coordinate contract changes, update both rendering and picking together.
- The first per-frame use must add bounded Debug CPU scopes and a fence-protected GPU timestamp-query ring in the same change, with all profiler resources and commands compiled out of Release. The helper alone does not close the renderer phase.

## Verification and limitations

- GitHub source-level integration was checked after each write; the current work prompt, branch, and relevant file contents were retrieved through the connected GitHub repository interface.
- The repository's existing logs are evidence for their captured source snapshots only. They are not evidence that the newly added frame-uniform source was included in those APK builds.
- An isolated host Clang harness compiled the new frame-uniform translation unit with -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined and executed its matrix/validation checks successfully. The harness used minimal stubs for camera/ABI types and a camera-matrix provider; it does not establish that the repository host regression runner or Android target compiled.
- No local checkout was available. A clone attempt failed because this execution environment could not resolve github.com; no adb, Android SDK or Android NDK is installed here.
- Therefore the repository host regression, bash -n, environment checker, shader build, NDK Debug/Release build, APK package/signature, APK installation and physical-device launch were not executed after these code changes. No full-project compile/test PASS is claimed; only the isolated helper harness passed.
- The current device log confirms an app run on the named Xiaomi device at the logged snapshot, but its lack of SESSION_END and any draw events is retained as an explicit limitation.

## Commits

- [Frame-uniform header and body-transform API](https://github.com/einekuhmachtmuh/silk/commit/871e56f06bf5f12b8b2168b05960de0ada67521c)
- [Frame-uniform implementation with source model matrix](https://github.com/einekuhmachtmuh/silk/commit/7546fa9c0733132d7d286aef7fd9d000f9d50d84)
- [Android.mk integration](https://github.com/einekuhmachtmuh/silk/commit/0ea825737d759fbde4979917f45664a4e095c752)
- [Portable host-test runner integration](https://github.com/einekuhmachtmuh/silk/commit/040e9acc0682b05596763bff7a05edbd069d562e)
- [Frame-uniform regression tests](https://github.com/einekuhmachtmuh/silk/commit/d44a8be9be51ce44ac4dc44d42dff588685672a7)
- [Body-transform frame-uniform regression](https://github.com/einekuhmachtmuh/silk/commit/9e9b723fb29731d912b6eaca31fcce68c6f56066)
- [Explicit body-transform point comparison](https://github.com/einekuhmachtmuh/silk/commit/550239613c3657f8961b31e4482601c32966d743)
- [Environment-checker body-transform validation](https://github.com/einekuhmachtmuh/silk/commit/cb1cf169a63c6fba458ffe44485a3e9e0d77deaf)
- [Detail documentation and isolated-harness verification scope](https://github.com/einekuhmachtmuh/silk/commit/cfb14ef156a5ed44065b46db53a71b0de7ea3a20)
- [Plan documentation](https://github.com/einekuhmachtmuh/silk/commit/e05276014d87dd33cf9e741c081156abdabf0eae)
- [Work status documentation and scoped host validation](https://github.com/einekuhmachtmuh/silk/commit/4fb158c79246ed220e6d34bce30d78dfc4a02465)

