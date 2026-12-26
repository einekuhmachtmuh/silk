# Work Report

## 2026-12-26 — HOSIERY footprint-filtered micro-normal response

- Branch: `native-armv8-dev`
- Implementation commit: `157f59e6029e537b650949ca46405a65a41b9f23` (parent: `dad33a342352778eadc1395e5a5499fd49ee9696`)
- Parent Debug build source revision in `tests/compile.log`: `78a1e69708cd203079452e7a0a26e37dbde32ccc` (working tree: `dirty`; schema 6)
- Current device-log header revision: `fad39d3155ad9c80532730195438d096969b00de`; not provenance-matched to the compile log
- Work type: shader-only appearance refinement using legacy-derived, uncalibrated yarn-relief coefficients

## Context and evidence reviewed

Read `docs/WORK_PROMPT.txt`, the previous `docs/LAST_WORK_REPORT.md`, `docs/android/WORK_STATUS.md`, the full current build/device logs, IMPLEMENT_PLAN, IMPLEMENT_DETAIL, the Vulkan/GLSL optimization guide, HOSIERY physics/rendering notes, legacy source mapping and the relevant `silk.html` hosiery shader.

`tests/compile.log` is 80 lines (blob `6d3ae5139cca5fe15ae27377919b7eb28e000835`). It records NDK r30 `30.0.16248370`, Android API 31, arm64-v8a, schema-6 SPIR-V 1.3 reflection, native compile/link, APK ZIP alignment, v3 signing and ELF/payload audit. Its source revision is `78a1e69708cd203079452e7a0a26e37dbde32ccc`.

`tests/debug.log` is 303 lines (blob `a1ed7b959a494367805360fbe2501206f7ec54b2`). Its header still reports build revision `fad39d3155ad9c80532730195438d096969b00de`, so it cannot be attributed to the compile-log APK. It records Xiaomi 22041219NY / Android 12 API 31 / Mali-G57 MC2 / Vulkan 1.1.177, swapchain `format=43 color_space=0`, HOSIERY drag and camera takeover. The last recorded cleanup event is `call_returned=vulkan_destroy`; the user's Back-plus-task-switcher force-removal note means the absent `SESSION_END` is not independently classified as a crash.

`tests/test_shader_debug2.jpg` (blob `62d02dab9b6c4bdfed5323a21f2c89bc42ffa617`) is a single close-up image. It is not a controlled near/mid/far set and does not establish physical calibration.

## Source changes

### `shaders/vulkan/scene.vert` and `scene.frag`

- Add vertex output / fragment input location 5 carrying world position from the existing `body_model * position` transform.
- Derive the filtered periodic height gradient analytically from course/wale phase derivatives and the smooth stretch blend. Footprint attenuation is held constant over the local derivative quad; the shader does not differentiate `fwidth()` output.
- Combine the gradient with `dFdx/dFdy(world_position)` using a screen-space cotangent construction. Guard near-zero projected area and non-finite slope length.
- Apply the legacy `silk.html` slope-bound coefficient pair `0.0014` / `0.0035` before perturbing the HOSIERY shading normal. This is a provisional visual prior, not measured yarn relief or geometric displacement.
- The new work is inside the draw-uniform HOSIERY branch. Opaque Lambert shading remains unchanged.

### Reflection and build checks

- `scripts/check_vulkan_shader_abi.py`: manifest schema 6 → 7; validate matching location-5 `vec3` vertex output and fragment input; record the varying's semantic and source.
- `scripts/check_android_env.sh`: require the world-position varying, filtered gradient, guarded cotangent slope, shading-normal application and schema-7 manifest contract.

### Documentation

- `docs/android/IMPLEMENT_DETAIL.md` §22.24
- `docs/android/IMPLEMENT_PLAN.md` §33
- `docs/android/HOSIERY_DENIER_AND_RENDERING.md` shader checkpoint
- `docs/android/VULKAN_GL_OPT_GUIDE` derivative/bump-mapping guard
- `docs/android/WORK_STATUS.md` §57 and current evidence summary
- `docs/LAST_WORK_REPORT.md` replaced with this complete report

## Recursive impact review

- Stocking UVs are generated as normalized circumferential/axial grid coordinates, copied through `renderer_scene.c` and `scene_geometry_pack.c`, and uploaded through the existing fence-owned vertex buffer. No UV producer, mesh topology or upload ownership is changed.
- World position uses the exact vertex-stage transform already used for `gl_Position`; only a shader varying is added. No C vertex field, 48-byte stride, scene ABI v3, 176-byte frame UBO, 32-byte push constants, descriptor, pipeline layout, draw count, frame slot or synchronization contract changes.
- Derivative bump calculations execute only in the uniform HOSIERY branch. The location-5 varying is part of the shared shader interface and may still be interpolated for opaque draws; its Mali-G57 cost remains unmeasured. Opaque shading does not consume the value. Geometric positions/normals, CPU simulation, contact, picking, drag, skirt, WSI, alpha/blend/depth state, far/near ordering and back/front passes remain unchanged.
- The analytic gradient differentiates phase and smooth stretch blend, not the footprint derivative itself. The footprint attenuation is treated as locally constant; this is a filtered visual approximation, not a full derivative of the complete filtered signal.
- The coefficient pair is inherited from the audited legacy shader as a visual prior. It is not a measured physical yarn height, fiber diameter, knit gauge or normal distribution.

## Verification boundary

This environment has GitHub source editing but no checked-out worktree, pinned MSYS2 CLANG64 / NDK / SDK toolchain or connected adb device. The current source revision has **not** run:

- `scripts/check_android_env.sh` or Bash syntax checks;
- host core/jobs/touch regressions;
- GLSL compilation, SPIR-V validation or schema-7 reflection;
- Android NDK Debug/Release builds;
- APK packaging, signing/alignment or ELF/payload audit;
- target-device installation, runtime or matched near/mid/far visual comparison.

The existing schema-6 compile log and the single close-up image are preserved but do not validate schema 7. The device log's build revision does not match the compile log's source revision. No test log or screenshot was edited or fabricated. Keep this checkpoint unaccepted until a fresh schema-7 build and matched device captures are available.

