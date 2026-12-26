# Work Report

## 2026-12-26 — HOSIERY preview alpha channel separation

- Branch: `native-armv8-dev`
- Parent branch commit: `e5503cd1f53bf9356e11639030e63e45d8a24718`
- Parent build source revision recorded in logs: `fad39d3155ad9c80532730195438d096969b00de` (working tree state: `dirty`)
- Work type: renderer parameter-semantics refinement; no measured-material calibration claim.

## Context and evidence reviewed

Read `docs/WORK_PROMPT.txt`, previous work report, Android work status, current `tests/compile.log` and `tests/debug.log`, Android implementation plan/detail, Vulkan/GLSL guide, hosiery physics/rendering notes, legacy `SILK_REF.md`, current Vulkan GLSL/C sources and the corresponding `silk.html` shader region.

The current saved `tests/compile.log` is 98 lines (blob `a423f30a9f4a8233154dd4bcf471ef084078fa11`). It records NDK r30 `30.0.16248370`, API 31, arm64-v8a; SPIR-V 1.3 reflection; native C compilation/link; APK ZIP alignment; APK Signature Scheme v3 verification; and payload/ELF audit.

The current saved `tests/debug.log` is 138 lines (blob `0f7275344d5378c4a625bb076776c0ad7c68f306`). It records Xiaomi 22041219NY / Android 12 API 31 / Mali-G57 MC2 / Vulkan 1.1.177; renderer initialization after window creation and resize; `format=43 color_space=0` for both swapchain generations; HOSIERY drag; two-finger camera takeover; lifecycle teardown; three cleanup return markers; and `SESSION_END status=normal`. The user separately reports all existing on-screen functions operate normally.

Both logs report build revision `fad39d3155ad9c80532730195438d096969b00de` and working-tree state `dirty`. They are evidence for that parent build/device snapshot only. They do not validate the changes below. The logs were not modified.

## Changes

### `shaders/vulkan/scene.frag`

- Split the HOSIERY preview alpha inputs: `parameters.x` is now `preview_coverage_proxy`; `base_color.a` is `yarn_transmission_preview_proxy` for HOSIERY only.
- The effective preview alpha is `clamp(Cp) * (1 - clamp(Tp))`.
- The opaque-material path preserves its original `clamp(base_color.a) * clamp(parameters.x)` alpha calculation.
- Lighting, BRDF, derivatives, stretch weighting, vertex varyings and render passes are unchanged.

### `src/renderer/vulkan/android_vulkan_smoke.c` and `scene_abi.h`

- Set preview coverage proxy to 0.50 and yarn-transmission preview proxy to 0.0.
- Update the material contract comment; no C structure field, offset or size changed.
- The previous default alpha was `1.0 * 0.50 = 0.50`; the new default is `0.50 * (1 - 0.0) = 0.50`.

### SPIR-V manifest/checker

- Advance `scripts/check_vulkan_shader_abi.py` manifest schema from 5 to 6 and describe the two HOSIERY preview inputs.
- Update `scripts/check_android_env.sh` source assertions for both constants, the manifest metadata and the shader expression.
- The push-constant block remains 32 bytes, scene ABI remains v3, and vertex/frame UBO layouts remain unchanged.

### Documentation

Updated `docs/android/IMPLEMENT_DETAIL.md`, `IMPLEMENT_PLAN.md`, `HOSIERY_DENIER_AND_RENDERING.md`, `WORK_STATUS.md`, and `docs/LAST_WORK_REPORT.md`. Existing test logs were preserved.

## Recursive impact review

- The existing per-draw material selector (`parameters.y`) remains the sole switch into HOSIERY shading. The new alpha expression is guarded by that selector; opaque materials retain their previous alpha path.
- Existing C/GLSL push-constant size and offsets, pipeline layout/range, frame-slot resource ownership, scene ABI version, vertex stride, frame UBO, shader locations and descriptor layout are unchanged.
- The new formula affects only HOSIERY fragment output alpha. BRDF/lighting RGB, UV footprint moments, stretch cue, transparent blend factors, depth-write policy, back/front face passes, far-to-near leg order and render-pass order are unchanged.
- No CPU simulation, geometry, interaction/picking, NativeActivity lifecycle, WSI/swapchain, assets, Android permission, packaging configuration or Windows/D3D11 source was changed.
- Both controls remain uncalibrated visual proxies. No inference is made from 120D to porosity, coverage, optical transmittance, BTDF or yarn/fiber parameters. The scalar alpha decomposition is not a physical transmission model.

## Verification boundary

This execution environment provides GitHub source editing but no checked-out repository working tree, pinned MSYS2 CLANG64 / NDK / SDK toolchain or connected adb device. Consequently, this revision has **not** run:

- `bash -n` or `scripts/check_android_env.sh`;
- POSIX host core/jobs/touch regressions;
- GLSL compilation, SPIR-V validation or schema-6 reflection;
- Android NDK Debug/Release builds;
- APK packaging, signing/alignment and ELF/payload audit;
- installation, runtime or visual comparison on the target Android device.

The saved schema-5 logs validate the parent snapshot only. They are not evidence for this schema-6 change. No test log or screenshot was fabricated or overwritten. Keep this revision unaccepted until a new Debug build and device run exercise the updated source; Release and host checks remain separate gates.
