# Work Report

## 2026-12-26 — Vulkan swapchain sRGB output and transparent-blend format gate

- Branch: `native-armv8-dev`
- Parent source/log snapshot: `304723c7962304f45b395ba301764e5f04a8ac38`
- Implementation source commit: `1dbcfb3c74a7aab57c6a56a8ec446fe283b50b20`
- Source checker commit: `a6dcb75e789136e38b833bd7ecc619197456ed98`
- Documentation commits:
  - `9ba777ca8a25d47b52f2c70d15f604ad702c18e4` — WORK_STATUS
  - `41980c78b2ee74fbaf4dd2c7199009f209419da8` — IMPLEMENT_PLAN
  - `1de7f8e47ca40dc5f78b34fdef182b97769689c9` — IMPLEMENT_DETAIL
  - `fc873b15554e37f88c31bca272e6e8116f51ceb6` — HOSIERY verification reconciliation
  - `9bca56178c017ae0e4855114aaf922b5e79220cc` — Vulkan optimization guide
- Report synchronization is committed separately after these changes.

## Summary

The Vulkan WSI surface-format chooser no longer accepts an arbitrary first surface format. It now selects, in order, `VK_FORMAT_B8G8R8A8_SRGB` or `VK_FORMAT_R8G8B8A8_SRGB`, paired with `VK_COLOR_SPACE_SRGB_NONLINEAR_KHR`.

Before accepting a concrete candidate it calls `vkGetPhysicalDeviceFormatProperties` and requires both `VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT` and `VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT` in `optimalTilingFeatures`. The latter is required by the existing transparent HOSIERY pipeline. If no valid pair is available, selection fails with a specific diagnostic instead of silently falling back to a format with an unverified output/blending contract.

A sole historical `VK_FORMAT_UNDEFINED` result is handled only as a defensive legacy wildcard when its colorspace is sRGB nonlinear. The renderer still chooses a concrete sRGB format and checks that format's capabilities; it does not map the sentinel to UNORM. On successful swapchain creation the selected `VkColorSpaceKHR` is retained in renderer state and both output values are logged.

## Files changed

- `src/renderer/vulkan/android_vulkan_smoke.c`
- `scripts/check_android_env.sh`
- `docs/android/WORK_STATUS.md`
- `docs/android/IMPLEMENT_PLAN.md`
- `docs/android/IMPLEMENT_DETAIL.md`
- `docs/android/HOSIERY_DENIER_AND_RENDERING.md`
- `docs/android/VULKAN_GL_OPT_GUIDE`
- `docs/LAST_WORK_REPORT.md` (this report)

The GitHub contents API created one commit per updated file; the implementation and documentation therefore form a sequential commit series, not one atomic commit. All changes are on `native-armv8-dev`.

## Recursive impact review

- The selected format and colorspace are passed to `VkSwapchainCreateInfoKHR::imageFormat` and `imageColorSpace`. Existing image views, render pass, framebuffers and graphics pipelines are still constructed from the selected swapchain format.
- Format selection happens before swapchain-dependent views, render pass, framebuffers and pipelines are created. A failed selection returns through the existing bounded renderer initialization/retry path; it does not publish a partially initialized pipeline.
- Swapchain resize/config recreation reruns the query and selection for the new surface generation.
- The format check uses `optimalTilingFeatures`, matching swapchain image tiling, and checks both color-attachment usage and blending support. No device feature or extension is newly enabled.
- Debug diagnostics now record the selected format and colorspace. The environment checker inspects the selector body, requires the device format-property query and blend feature, and rejects the old arbitrary `*selected = formats[0]` fallback.
- No changes were made to CPU simulation, derived data, input ownership, picking, camera behavior, C/GLSL/SPIR-V ABI, 48-byte vertex stride, 176-byte frame UBO, location-4 stretch varying, shader math, render ordering, descriptor ownership, frame-slot fences/semaphores, asset payloads or Windows/D3D11 source.
- Documentation was reconciled with the current renderer and the actual saved evidence. Historical implementation sections remain labeled as historical rather than being silently rewritten. Test logs and image files were not modified.

## Existing build/device evidence — parent snapshot only

The current saved `tests/compile.log` is 69 lines (blob `d909230b4d86da0198f01e296da28dda0ddb3518`). It records NDK r30 `30.0.16248370`, Android API 31, arm64-v8a, Vulkan 1.1 GLSL compilation and SPIR-V 1.3 validation/reflection with the schema-5 location-4 stretch varying, native compilation/link, APK ZIP alignment, APK Signature Scheme v3 verification and ELF/payload checks.

The current saved `tests/debug.log` is 181 lines (blob `332e3d12818b1827baf78a081ed9156cf6b92c46`). It records Xiaomi 22041219NY, Android 12/API 31, Mali-G57 MC2 and Vulkan 1.1.177; depth-tested renderer initialization; surface/swapchain recreation after resize; stocking/skirt drag; two-finger camera takeover; pause/stop/destroy; and `SESSION_END status=normal`.

These logs validate the parent source snapshot, including the location-4 stretch shader checkpoint and the tested renderer/input paths. They do **not** record the selected swapchain format/colorspace and predate the WSI selector change in this report. They cannot be treated as build or device verification of the new sRGB selector.

## Verification not performed for this change

This GitHub-connected environment has no working local checkout with the pinned NDK/SDK/Build-Tools, MSYS2 CLANG64, or connected adb device. After the WSI source change, none of the following was executed:

- `bash scripts/check_android_env.sh --build`;
- POSIX host core/jobs/touch regression suites;
- pinned NDK Debug or Release build and APK audit;
- installation or runtime verification on the Android device;
- Vulkan validation-layer run;
- inspection of the newly added runtime format/colorspace log;
- matched near/middle/far visual captures.

Do not treat the new WSI change as build-PASS, APK-PASS, device-PASS or visually accepted. The existing user confirmation that the prior app's visible functions work normally, and the saved parent logs, are not evidence for this new source change.

## Next verification

1. Run the environment checker and host regression suites in the prescribed MSYS2 CLANG64 environment.
2. Build Debug and Release with the pinned NDK r30 / API 31 toolchain; inspect compiler output, APK alignment/signature, ELF dependencies and packaged SPIR-V assets.
3. Install the new Debug APK on the target Android 12 device. Confirm the logged swapchain `format` and `color_space`, check renderer initialization, resize recreation, camera/garment interaction and lifecycle end.
4. Capture matched near/middle/far HOSIERY images under the same pose, stretch, camera, lighting, exposure and background. Compare against the accepted baseline before accepting optical appearance.
5. Replace `tests/compile.log` and `tests/debug.log` only with output captured from those actual runs.

## Normative references

- Khronos Vulkan Specification, `vkGetPhysicalDeviceSurfaceFormatsKHR(3)`: https://docs.vulkan.org/refpages/latest/refpages/source/vkGetPhysicalDeviceSurfaceFormatsKHR.html
- Khronos Vulkan Specification, `VkColorSpaceKHR`: https://docs.vulkan.org/refpages/latest/refpages/source/VkColorSpaceKHR.html
- Khronos Vulkan Specification, Formats chapter: https://docs.vulkan.org/spec/latest/chapters/formats.html
- Khronos Vulkan Specification, Framebuffer chapter: https://docs.vulkan.org/spec/latest/chapters/framebuffer.html
- KhronosGroup/Vulkan-Docs issue #207, “Can the supported formats of a surface be VK_FORMAT_UNDEFINED?”: https://github.com/KhronosGroup/Vulkan-Docs/issues/207
