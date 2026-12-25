# Last Work Report — native-armv8-dev

Date: 2026-12-25

## Task

Continue the Android 12 / AArch64 implementation after the saved Debug APK and physical-device clear/swapchain smoke succeeded. Read the branch-specific work prompt first, implement the next safe Vulkan renderer milestone, and update the implementation/status documents without overstating validation.

## Repository baseline and evidence read

- Target branch: `native-armv8-dev`.
- Starting HEAD: `fbd561e9702b3b2673110b4ee3f4b66d5f4585c9`.
- Read `docs/WORK_PROMPT.txt`, `docs/LAST_WORK_REPORT.md`, `docs/android/WORK_STATUS.md`, `docs/android/IMPLEMENT_PLAN.md`, `docs/android/IMPLEMENT_DETAIL.md`, `docs/android/VULKAN_GL_OPT_GUIDE`, the Android legacy `SILK_REF.md`, `silk.html`, `tests/compile.log` and `tests/debug.log`.
- Inspected the existing Vulkan smoke owner, swapchain/render-pass setup, graphics pipeline/layout, shader loader, ABI-v1 packer and GPU geometry owner, NDK source list, environment checker and NativeActivity call path. Reviewed the legacy HTML frame order to keep CPU simulation and GPU submission boundaries separate.

### Existing build/device evidence (predates this commit)

- `tests/compile.log` records a Windows-host NDK r30 Debug build for `arm64-v8a`: NDK 30.0.16248370, Android SDK Platform 31, SPIR-V 1.3 ABI validation, native `libsilk_android.so` link, APK ZIP alignment, ELF/package checks and APK Signature Scheme v3 verification. The saved package includes the existing `scene_gpu_geometry.c` bootstrap upload, but it does **not** include this commit's `scene_frame_slots.c/.h` or the later dynamic geometry update API. The log also records the then-current CLANG64 host core/jobs tests, including ASan/UBSan runs, as PASS. It is not Release evidence.
- `tests/debug.log` timestamp: `2026-12-25T06:05:51Z`. It records Xiaomi 22041219NY / Android 12 / API 31 / AArch64 / Mali-G57 MC2 / Vulkan 1.1.177, two scene-geometry upload smoke successes, surface/swapchain creation, resize/input-owner events and `SESSION_END status=normal`. The initial physical-device probe states that the probe itself does not create a surface or swapchain; later NativeActivity events separately record their creation, so these are different stages rather than contradictory outcomes. The log contains no scene draw evidence.
- The user reports that the saved Debug APK was installed and launched on the phone and showed the expected black/clear-only screen. This is the user's device result; it is consistent with the recorded smoke path, which does not draw the scene.
- Both logs were left unchanged.

## Implementation in this commit

Implementation commit: [4e5c3bb0b68d96006561996d168afd19ea59f0e2](https://github.com/einekuhmachtmuh/silk/commit/4e5c3bb0b68d96006561996d168afd19ea59f0e2)  
Parent: `fbd561e9702b3b2673110b4ee3f4b66d5f4585c9`

### New frame-slot synchronization owner

Added:

- `src/renderer/vulkan/scene_frame_slots.h`
- `src/renderer/vulkan/scene_frame_slots.c`

The owner allocates two frame slots. Each slot owns a command pool and primary command buffer, an image-acquired binary semaphore, and an initially signaled fence. Swapchain-image synchronization is maintained separately: every swapchain image owns its own render-finished semaphore and a non-owning association to the fence of the submission that last used it.

Construction and per-image configuration publish their state only after successful completion; failure paths destroy resources already created. The destination is required to be zero-initialized. Destruction releases the per-image semaphores, frame fences/acquire semaphores/command pools and host arrays.

### Smoke-path integration

Updated `src/renderer/vulkan/android_vulkan_smoke.c`:

1. Wait for the current frame-slot fence.
2. Acquire a swapchain image using that slot's acquire semaphore.
3. Wait for the acquired image's previous in-flight fence, if present.
4. Reset the completed slot's command pool and record the existing clear render pass.
5. Reset the slot fence immediately before queue submission.
6. Submit while waiting on the slot's acquire semaphore and signaling the acquired image's render-finished semaphore.
7. Associate the image with the submitted slot fence only after successful submission.
8. Present while waiting on that image's render-finished semaphore.

The smoke owner now destroys frame-slot resources after the existing device-idle teardown gate and before destroying the device. Existing full surface/swapchain recreation rebuilds the entire owner, so the per-image fence associations do not outlive the fences they reference.

This is still a **one-shot clear/present smoke test**. The existing `vkQueueWaitIdle` remains confined to that one-shot path; it is not a steady-state frame-loop design.

### Build checks and documents

- Added `scene_frame_slots.c` to `android/jni/Android.mk`.
- Extended `scripts/check_android_env.sh` to require the new source/header and check the two-slot count, signaled fence creation, per-image presentation semaphores, image/fence tracking and acquired-image wait/reset path.
- Updated `docs/android/IMPLEMENT_DETAIL.md` §22.8–§22.9 and `docs/android/WORK_STATUS.md` with the resource contract, saved-log timestamp and explicit validation boundary.
- `docs/LAST_WORK_REPORT.md` is fully replaced by this report.

## Impact review

The changes are limited to the Vulkan smoke resource owner, its new synchronization module, the Android NDK source list, the Android environment checker and Android implementation/status documentation.

No changes were made to CPU scene construction, the 1/90-second simulation order, physics/geometry algorithms, input ownership, scene ABI-v1 layouts, shader source/assets, descriptor/pipeline layouts, NativeActivity lifecycle/input code, package metadata, Windows/D3D11 code or historical logs. Dynamic geometry upload remains disconnected from the renderer. There is still no descriptor-set allocation, frame UBO upload, scene-buffer binding, indexed scene draw, project material pass or persistent Vulkan frame loop.

## Source-level review

Reviewed the committed GitHub diff and fetched the resulting source blobs. Static source checks confirmed:

- Public frame-slot declarations match the externally defined implementation functions.
- The smoke owner no longer retains the old singleton command-pool/buffer, acquire/present semaphore and fence fields.
- The acquisition, per-image fence wait, command-pool reset, command recording, fence reset, submit, image/fence association and present operations occur in the required order.
- Present-wait semaphores are selected by acquired swapchain-image index, not frame-slot index.
- Partial frame-slot construction and per-image semaphore configuration clean up objects already created.
- Frame-slot teardown is ordered after the device-idle teardown call (or the existing device-lost path) and before device destruction.
- The source-level delimiters are balanced; the NDK source list and static checker include the new module.

These are static inspections only, not compiler or Vulkan runtime tests.

## Verification not performed for this commit

No NDK compile, APK packaging, host regression execution, `scripts/check_android_env.sh --build`, Vulkan validation-layer run, installation or physical-device run was performed after this source change.

The available execution environment has no `ANDROID_SDK_ROOT`, `ANDROID_HOME`, `NDK_ROOT`, `ndk-build`, `adb` or installed Vulkan headers. A local clone attempt also failed because the execution environment could not resolve `github.com`. Therefore the saved compile/device logs cannot validate this commit, and the current source has not been rebuilt into the APK the user tested. No PASS is claimed for this commit.

## Remaining renderer work

The next renderer milestone is to connect the frame owner to a real frame-preparation/submission path: allocate/update the frame descriptor/UBO resources with device alignment requirements, bind the ABI-v1 geometry buffer, and issue indexed draws from the validated per-mesh ranges. Before introducing that frame-preparation/draw path, IMPLEMENT_DETAIL §18.4 must be implemented in the same change: bounded Debug CPU scope aggregation and a fence-protected GPU timestamp-query ring, with all profiling/query code compiled out of Release. The one-shot `vkQueueWaitIdle` must not migrate into the steady-state loop.
