# Last Work Report — native-armv8-dev

Date: 2026-12-25

## Task

1. Migrate all active MSYS2 host environment settings in `scripts/` from UCRT64 assumptions to MSYS2 CLANG64.
2. Update the related core and operational documentation.
3. Continue Vulkan scene-renderer implementation without overstating unverified build/device results.

## Repository evidence read

- Read `docs/WORK_PROMPT.txt`, `docs/LAST_WORK_REPORT.md`, `docs/android/WORK_STATUS.md`, `tests/compile.log`, and `tests/debug.log` before editing.
- Current branch at start: `native-armv8-dev`.
- `tests/compile.log` records a Windows-host NDK r30 Debug build for `arm64-v8a`, including `scene_gpu_geometry.c`, native shared-library link, APK ZIP alignment and APK Signature Scheme v3 verification. It is build/package evidence, not Release evidence.
- `tests/debug.log` timestamp is `2026-12-25T04:43:54Z`; it records Xiaomi 22041219NY / Android 12 / API 31 / AArch64 / Mali-G57 MC2 / Vulkan 1.1.177, two scene-geometry upload smoke success events, input-owner events and `SESSION_END status=normal`. Its opening Vulkan probe description says no surface/swapchain, which conflicts with later event records; the inconsistency is retained and not silently resolved.
- The user confirms that the Debug APK installed and launched on the physical phone and displayed the expected black/clear-only screen. This is consistent with the current source: no scene draw command is recorded.

## MSYS2 CLANG64 migration

Updated:
- `scripts/check_android_env.sh`: accepts MSYS2 only when `MSYSTEM=CLANG64`; checks `/clang64/bin/clang.exe` and `clang++.exe`; host support message now names CLANG64.
- `scripts/build_vulkan_shaders.sh`: direct invocation also rejects non-CLANG64 MSYS2 shells.
- `scripts/test_host_common.sh`: prepends the CLANG64 bin directory, defaults ordinary MSYS2 host tests to `/clang64/bin/clang.exe`, verifies the selected compiler is Clang targeting `x86_64-w64-windows-gnu`, and retains compiler-rt runtime checks for ASan/UBSan.
- The three host test runners continue to use the shared helper; their test source lists and test semantics are unchanged.
- `scripts/build.sh` still uses the NDK Windows host tools through PowerShell at the existing wrapper boundary. The Android target remains NDK Clang for `aarch64-none-linux-android31`; it is not replaced with the CLANG64 host compiler.

Active scripts were searched for UCRT64/UCRT-specific references after the edits. The only remaining occurrence was a checker error string describing the Windows host guard; it was changed to CLANG64. No active script retains UCRT64 configuration.

## Documentation

Updated:
- `docs/WORK_PROMPT.txt`
- `docs/android/BUILD_ENVIRONMENT.md`
- `docs/android/IMPLEMENT_PLAN.md`
- `docs/android/IMPLEMENT_DETAIL.md`
- `docs/android/WORK_STATUS.md`

The documents distinguish MSYS2 CLANG64 host tools from the Android NDK target compiler. Earlier dated UCRT64 entries in WORK_STATUS remain as historical records and are superseded by section 32.

## Vulkan implementation: dynamic geometry upload

Added `silk_vk_scene_gpu_geometry_update()` to:
- `src/renderer/vulkan/scene_gpu_geometry.h`
- `src/renderer/vulkan/scene_gpu_geometry.c`

The new operation:
- Validates the packed source geometry.
- Requires matching aggregate counts and per-mesh topology/layout keys against the allocated owner.
- Requires an existing host-visible allocation with a sufficient allocation size.
- Maps the existing allocation, copies both vertex and index streams, and flushes the whole mapped allocation for non-coherent memory.
- Publishes refreshed mesh range/bounds metadata only after the write/flush succeeds.

Synchronization is explicit: the caller must ensure every submission reading the buffer has completed (normally via the frame-slot fence) before updating; future device reads must be submitted after the host write/flush. The helper does not insert queue-idle waits or submit commands.

This API is not yet connected to NativeActivity or a render loop. It does not implement a frame-slot ring, descriptor-set allocation, UBO upload, buffer binding, draw calls, dynamic frame scheduling or GPU timestamp profiling. The next frame-preparation/draw implementation must add the required bounded Debug CPU scopes and fence-protected GPU timestamp query ring in the same change.

## Recursive impact review

- Android.mk already includes `scene_gpu_geometry.c`; no build graph change was needed.
- The update reuses the existing allocation and owner; it does not create or destroy Vulkan objects, alter CPU scene ownership, or retain pointers to the temporary packed geometry.
- Mesh topology changes are rejected rather than silently overrunning the existing buffer or changing draw-range assumptions.
- Both vertex and index streams are copied; no unverified assumption that topology indices remain unchanged is embedded in the update API.
- Non-coherent flush uses offset zero and `VK_WHOLE_SIZE`, matching the existing allocation/map strategy.
- Caller-side synchronization remains a hard precondition; this function is unsafe if invoked while a submitted command may still read the buffer.
- No Windows/D3D11 source, shaders, CPU solver ordering, picking, input ownership, Android manifest, NDK flags, APK packaging or debug-log implementation was changed.

## Verification and limitations

- Static source review completed for the added API and its caller contract.
- The environment checker was extended to require the new update function.
- Active script paths were searched for UCRT64/UCRT configuration; none remain.
- No local checkout, MSYS2 CLANG64 shell/compiler-rt, Android NDK/SDK/Build-Tools, PowerShell or adb is available in this execution environment. Therefore `bash -n`, host tests, ASan/UBSan, `check_android_env.sh`, Debug/Release build, APK packaging, installation and physical-device testing were not executed after these changes.
- Existing `tests/compile.log` and `tests/debug.log` were read but not modified. They verify the earlier source snapshot only; they do not verify the new dynamic update API or the CLANG64 migration.
- No new compile/test/device PASS is claimed.

## Next verification and implementation gate

Run in the user's MSYS2 CLANG64 shell:

```bash
bash scripts/check_android_env.sh --build
bash scripts/test_android_core.sh
bash scripts/test_android_jobs.sh
bash scripts/test_android_touch.sh
SILK_TEST_SANITIZERS=1 bash scripts/test_android_core.sh
SILK_TEST_SANITIZERS=1 bash scripts/test_android_jobs.sh
SILK_TEST_SANITIZERS=1 bash scripts/test_android_touch.sh
SILK_NDK_VERBOSE=1 bash scripts/build.sh debug
SILK_NDK_VERBOSE=1 bash scripts/build.sh release
```

Before wiring dynamic uploads into frames, implement a frame-slot resource owner and fence lifecycle. Then add descriptor allocation, aligned frame UBO update, vertex/index binding and indexed draw commands; the same implementation chunk must add bounded Debug CPU scopes and a fence-protected GPU timestamp query ring. Preserve the 11-mesh ordering/material metadata and do not present the ABI-probe shader as final HOSIERY optical rendering.

## Commit trail

Source/API commits:
- `db8522e14a5133cbd5dbf5f6554b13f49b6c4f7c` — declare the fenced dynamic geometry update API.
- `bfd9eb7b2c2e1939e8a66043b2a0354f3415dccf` — implement topology-checked dynamic GPU geometry upload.
- `05651597ea6421b4a782e0a69de28de3587dce86` — validate mapped-memory properties.
- `f535278a395479d04a9c89813d921a08c5979a08` — add environment-checker coverage.

MSYS2 host migration commits:
- `b75b5152faf710beb17a3e5a677c0ad23e592392` — require CLANG64 in the Android environment checker.
- `19a36136cc72d8c44b0515cd2c5d17262003cf96` — require CLANG64 for direct shader builds.
- `f40269d80a2da0b430b9df671c85b6f3f295bda3` — use CLANG64 Clang for MSYS2 host regression tests.
- `4f927a58fbcf593fe7123b72f98ab1a85a5135be` — remove the final UCRT wording from active scripts.

Documentation commits include `e14cd907`, `856d96a1`, `cfafdbc0`, `18b22b4f`, `2ea52407`, `1db94479`, `cb66c4bd`, `eb843237`, `c80b045e`, `fbe8f634`, and `c3eeb02e`. The branch history is the authoritative complete per-file change record.
