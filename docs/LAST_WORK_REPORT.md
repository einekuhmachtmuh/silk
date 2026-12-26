# Work Report

## 2026-12-26 — Correct two-sided HOSIERY micro-normal orientation

- Branch: `native-armv8-dev`
- Implementation commit: `ee37fc4f1f1f148696646b26390e746a432dd724`
- Scope: fix the sign of the filtered cotangent micro-normal on back-facing HOSIERY fragments without changing geometry, ABI, material parameters or render-pass behavior.

## Work context and evidence reviewed

- Read `docs/WORK_PROMPT.txt`, the preceding `docs/LAST_WORK_REPORT.md`, the complete `docs/android/WORK_STATUS.md`, and the complete current `tests/compile.log` / `tests/debug.log`.
- Inspected the current `scene.frag`, `scene.vert`, environment checker, HOSIERY implementation detail/plan, rendering guide and Vulkan optimization guide.
- Opened the three current branch images: `tests/test_hosiery_debug3_close.jpg`, `tests/test_hosiery_debug3_middle.jpg`, and `tests/test_hosiery_debug3_far.jpg`. Compared them qualitatively with the `debug2` images retained at implementation commit `9c590dd577388330cd2afe3b2465ef15424cf560`.
- Inspected `ref/ashy_black_tights.jpg` as a qualitative material appearance reference. Its fine, low-contrast surface texture was used only for visual comparison; no physical or optical parameter was inferred. The paper PDF and other PNG reference were not needed for this normal-orientation correction.

## Image observations and evidence limits

The `debug3` close view retains clearly visible fine periodic relief; its middle view shows localized wavy patterning; its far view suppresses most fine detail. Compared with the stored `debug2` far view, broad vertical banding appears less conspicuous. The images do not share a verified matched pose, stretch, camera, light or exposure, so this is not a controlled A/B result and cannot isolate the curvature-footprint change as the cause.

The current branch filename is `tests/test_hosiery_debug3_middle.jpg`; the prompt's `test_hosuery_debug3_middle.jpg` spelling is not a tracked file.

## Source diagnosis

The shader previously flipped the geometric normal before evaluating the cotangent micro-normal. Its construction is:

- `across = cross(position_dy, normal)`
- `along = cross(normal, position_dx)`
- `area = dot(position_dx, across)`
- `micro_slope = (across * gradient.x + along * gradient.y) * sign(area) / abs(area)`

Under `normal -> -normal`, `across`, `along` and `area` all change sign. The `sign(area)` factor cancels those sign changes, so the computed `micro_slope` is invariant. The former back-face result was therefore `normalize(-normal - micro_slope)`; the face-forward counterpart of the front result must instead be `-normalize(normal - micro_slope)` (equivalently `normalize(-normal + micro_slope)`).

## Changes

- `shaders/vulkan/scene.frag`: remove the early back-face flip of the geometric normal. Construct the complete perturbed shading normal first, then negate that complete result for `!gl_FrontFacing` before evaluating HOSIERY dielectric lighting.
- `scripts/check_android_env.sh`: reject the old early-flip form, require the complete shading-normal flip and verify source ordering: micro-normal construction → back-face flip → HOSIERY lighting.
- `docs/android/IMPLEMENT_DETAIL.md` §22.24, `docs/android/IMPLEMENT_PLAN.md` §33, `docs/android/HOSIERY_DENIER_AND_RENDERING.md`, `docs/android/VULKAN_GL_OPT_GUIDE`, and `docs/android/WORK_STATUS.md`: document the sign derivation, qualitative image review and verification boundary.

## Recursive impact review

- Rechecked the vertex-to-fragment normal/UV/stretch/world-position varyings and the complete HOSIERY shading path. The change affects only the orientation of the final shading normal for back-facing fragments.
- No change to phase functions, curvature footprint, Gaussian filtering, stretch weighting, micro-height/slope limits, BRDF/F0/roughness, preview alpha proxies, C/GLSL ABI, SPIR-V schema 7, descriptor/pipeline layouts, vertex/index buffers, frame-slot synchronization, leg sorting, alpha blending, depth/cull state, back/front pass order, simulation, contact, picking, touch ownership, skirt interaction, NativeActivity lifecycle, assets or Windows/D3D11 source.
- The three user images, reference files, `tests/compile.log` and `tests/debug.log` were not modified. No physical yarn height, denier-derived coefficient, measured reflectance/transmission or optical calibration is claimed.

## Verification and limitations

- GitHub read-back confirms the source and checker edits. Source-order assertions were evaluated against the fetched files; a small algebraic sign example confirms that the previous and corrected back-face tangent components have opposite signs as derived.
- The current 71-line `tests/compile.log` records build revision `f7c570b41098de0e69cb74275b1fe35ae7b2950b`, SPIR-V schema-7 verification, NDK link/install, APK alignment, v3 signing and package/ELF checks. Its NDK output contains an install line but no per-translation-unit compile listing; it does not verify this new shader commit.
- The current 205-line `tests/debug.log` reports device revision `fad39d3155ad9c80532730195438d096969b00de`, different from the compile log. It records renderer/swapchain setup, stocking and skirt drag, camera takeover and lifecycle events, but does not verify this correction. The missing final session marker is not classified as a crash under the user's documented Back/Enter plus task-switcher force-swipe exit method.
- This execution environment has no checked-out worktree, pinned MSYS2 CLANG64/NDK/SDK, PowerShell or adb device. `bash -n`, the full environment checker, host regression suites, `glslc`, `spirv-val`, SPIR-V reflection, Debug/Release rebuild, APK installation and a new target-device run were not executed. This implementation is source-reviewed, not build-PASS or device-PASS.
- Next verification: build the exact implementation commit in the pinned environment, run the full checker and host tests, then compare both face passes and near/middle/far appearance on the target device under matched capture conditions.
