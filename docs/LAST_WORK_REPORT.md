# Last Work Report — native-armv8-dev

Date: 2026-12-25

## Scope and repository state

- Target branch: native-armv8-dev.
- Read docs/WORK_PROMPT.txt, docs/LAST_WORK_REPORT.md, docs/android/WORK_STATUS.md, the complete saved tests/compile.log and tests/debug.log, Android IMPLEMENT_PLAN/IMPLEMENT_DETAIL, VULKAN_GL_OPT_GUIDE, naming/LaTeX rules, the relevant SILK_REF renderer/geometry/interaction sections, the corresponding silk.html renderer setup, and the current renderer inventory/packer/Vulkan smoke source.
- Continued from the ABI-v1 11-mesh CPU geometry packer and the initial Vulkan shader/layout/graphics-pipeline objects.
- No Windows D3D11 source, silk.html, legacy source reference, or saved evidence log was modified.

## Implementation

Added src/renderer/vulkan/scene_gpu_geometry.c/.h.

- Creates one combined VkBuffer with VERTEX_BUFFER and INDEX_BUFFER usage. Vertex data begins at offset zero; the 32-bit index stream begins immediately after the packed 24-byte vertex array.
- Queries VkBuffer memory requirements and physical-device memory properties. It requires a compatible HOST_VISIBLE memory type and prefers HOST_COHERENT, then DEVICE_LOCAL; it does not assume either optional property is universally available.
- Maps the allocation once, copies the packed vertex/index streams, copies the full per-mesh draw-range table into the GPU resource owner, flushes the whole mapped allocation for non-coherent memory, then unmaps before publishing the resource owner.
- Uses a temporary resource owner and releases partially created resources on failure. Teardown destroys the buffer before freeing its VkDeviceMemory and occurs before vkDestroyDevice, after the smoke owner's existing device-idle teardown gate.
- android_entry.c now builds a fresh non-owning 11-mesh inventory from SilkCoreApp.scene on each surface recreation. android_vulkan_smoke.c packs and uploads it synchronously, then frees the temporary CPU pack. No borrowed scene pointer is retained.
- Added Android.mk integration and environment-checker assertions for source presence, host-visible memory selection, non-coherent flush handling, inventory wiring, and GPU-resource create/destroy wiring.

Important limitation: this is an initialization-time buffer-upload smoke only. The uploaded snapshot is not refreshed after CPU simulation changes. No transfer command, queue submission, buffer barrier, descriptor set, UBO, pipeline binding, draw call, or continuous render/present path was added. The current clear-only black screen therefore remains expected; this work does not claim visible scene rendering.

## Correction to the previous report's evidence statements

- The current tests/compile.log is 142 lines. Its NDK compile list includes renderer_scene.c, scene_pipeline_layout.c, scene_graphics_pipeline.c, and scene_geometry_pack.c. The previous report incorrectly stated that the saved compile log predated the CPU packer and pipeline/layout sources. It does not include the newly added scene_gpu_geometry.c, so it cannot verify this work.
- The compile log records Windows host, NDK 30.0.16248370, SDK Platform 31, Build-Tools 37.0.0, JDK 17.0.12, arm64-v8a, SPIR-V 1.3 ABI validation, native library packaging, APK ZIP alignment, APK Signature Scheme v3 verification, and ELF dynamic-section checks. It states C optimization is configured as -O3 via Application.mk APP_CONLYFLAGS, but it contains no verbose per-translation-unit Clang command lines. It cannot independently establish the final effective optimization flag on every C compilation. No Release build evidence is present.
- The current tests/debug.log timestamp is 2026-12-25T03:33:34Z, not 03:13:21Z as the previous report stated. Its opening Vulkan probe description says there was no surface/swapchain/rendering, while later events explicitly record surface/swapchain creation and resize recreation. This contradiction exists in the saved log; it was preserved unchanged and is not silently reconciled.
- The same debug log identifies Xiaomi 22041219NY, Android 12 / API 31, AArch64, Mali-G57 MC2, Vulkan 1.1.177, touch input-owner events, and SESSION_END status=normal. It contains no scene GPU upload or draw evidence. The user's report that the preceding Debug APK installs and opens to a normal clear-only black screen is consistent with the current no-draw source path, but does not validate this new source.

These corrections supersede earlier status/report statements where they conflict with the actual saved log contents. tests/compile.log and tests/debug.log were not edited.

## Changed files

- Added src/renderer/vulkan/scene_gpu_geometry.c and src/renderer/vulkan/scene_gpu_geometry.h.
- Updated src/renderer/vulkan/android_vulkan_smoke.c and .h.
- Updated src/platform/android/android_entry.c.
- Updated android/jni/Android.mk.
- Updated scripts/check_android_env.sh.
- Updated docs/android/IMPLEMENT_PLAN.md, docs/android/IMPLEMENT_DETAIL.md, docs/android/WORK_STATUS.md, and this report.
- tests/compile.log and tests/debug.log were not modified.

## Verification and limitations

- Repository edits were made through GitHub's source API. This execution environment has no local checkout, Android NDK/SDK, MSYS2 shell, or adb.
- The new Vulkan module, integration, checker, host runners, ASan/UBSan, Debug/Release NDK builds, APK packaging, installation, and physical-device upload test were not executed.
- Static inspection covered the new source, API signatures, smoke retry argument propagation, inventory lifetime, resource failure cleanup, Android.mk inclusion, and device teardown ordering. Static inspection is not a substitute for compilation or Vulkan validation.
- The new source is not marked compile/test/device PASS. No build, performance, visual, or calibration result was fabricated.

## Next gate

```bash
bash scripts/check_android_env.sh --build
bash scripts/test_android_core.sh
SILK_TEST_SANITIZERS=1 bash scripts/test_android_core.sh
SILK_NDK_VERBOSE=1 bash scripts/build.sh debug
bash scripts/build.sh release
```

Inspect the verbose compile output for scene_gpu_geometry.c and the effective C flags. Install the new Debug APK and capture a fresh device log; verify the SilkVkSceneGpuGeometry upload record, then recheck resize and teardown. The next renderer implementation must add fence-owned dynamic geometry updates, descriptor pool/set and UBO alignment, safe per-frame resource reuse, the actual draw path, and bounded Debug CPU scopes plus a fence-protected GPU timestamp query ring in the same implementation chunk. Preserve the per-leg hosiery far/near and back/front transparent pass contract.