# Work Report

## 2026-12-26 — HOSIERY phase-footprint filtering and bounded micro-normal

- Branch: `native-armv8-dev`
- Implementation commit: `9af886f50bbb2e24ea29cd4b4b371487f8716a53`
- Scope: improve the filtering of the existing Android Vulkan HOSIERY periodic detail and reduce the provisional shading-normal perturbation; preserve geometry, rendering pass state and C/GLSL ABI.

## Requested context and evidence reviewed

- Read `docs/WORK_PROMPT.txt` on the requested branch, plus the current `WORK_STATUS.md`, prior `LAST_WORK_REPORT.md`, current complete `tests/compile.log` and `tests/debug.log`.
- Reviewed `IMPLEMENT_PLAN.md`, `IMPLEMENT_DETAIL.md`, `VULKAN_GL_OPT_GUIDE`, the HOSIERY physical/optical roadmap and denier/rendering notes, `legacy/SILK_REF.md`, and the corresponding legacy HOSIERY shader code in `silk.html`.
- Reviewed `scene.frag`, `scene.vert`, scene ABI declarations, UV/stretch geometry packing and frame-slot upload flow, renderer draw setup, material push constants, pipeline reflection and the Android environment checker.
- Inspected the three latest Git-tracked device images: `tests/test_hosiery_debug1_close.jpg`, `tests/test_hosiery_debug1_middle.jpg.jpg` and `tests/test_hosiery_debug1_far.jpg`.

## Image observations and source diagnosis

The close image shows strongly resolved, regular knit detail. The middle/far images retain broader undulating pattern bands. This is a qualitative observation only; the files do not establish matched camera, pose, stretch, light, exposure or source-build provenance.

The HOSIERY phase functions contain cross-axis cosine modulation. Using only `fwidth(phase)` can underestimate the phase footprint where the modulation derivative partially cancels the base phase derivative. The previous micro-normal gain pair `0.0014/0.0035` was taken from the legacy `silk.html` patterned-yarn branch, whose input is sampled `openCoverage` texture data. The Android branch under review uses the plain-black material's analytic periodic signal instead. These inputs are not equivalent, so directly reusing that gain pair was not sufficiently justified.

## Changes in implementation commit

### `shaders/vulkan/scene.frag`

- Derive `uv_dx=dFdx(in_uv)` and `uv_dy=dFdy(in_uv)` in the existing draw-uniform HOSIERY fragment branch.
- Calculate conservative L1 upper bounds for the course and wale phase screen footprints from the base frequencies and the maximum derivative contribution of each cross-axis cosine modulation. This avoids relying on a possibly cancelling local derivative of the complete phase.
- Differentiate the modulated phases analytically through the UV chain rule. The footprint attenuation is held fixed when forming the filtered signal gradient; no derivative is taken of `fwidth` or of the footprint itself.
- Use `SILK_HOSIERY_FILTER_EXPONENT=4.9348022` for the fundamental Gaussian transfer and four times that exponent for the second harmonic. The conservative L1 bound may deliberately suppress detail earlier than an exact local footprint.
- Replace the transferred legacy micro-normal gain with `SILK_HOSIERY_MICRO_HEIGHT_SCALE=0.00035` and `SILK_HOSIERY_MICRO_SLOPE_LIMIT=0.20`. These are provisional visual controls, not measured yarn relief or values derived from denier.

### `scripts/check_android_env.sh`

- Replace the stale exact-string checks for `fwidth(course_phase)` and `fwidth(wale_phase)` with checks for UV screen derivatives, conservative phase footprints, the Gaussian filter exponent and the micro-normal controls.
- Retain existing SPIR-V schema-7 location and type assertions, including location-4 stretch and location-5 world position.

### Documentation

- `docs/android/IMPLEMENT_DETAIL.md`: revise §22.24 with the derivation, conservative bound, coefficient provenance distinction and verification gate.
- `docs/android/IMPLEMENT_PLAN.md`: revise §33 to specify the UV-derived footprint, analytic phase gradient, conservative visual controls and acceptance requirements.
- `docs/android/HOSIERY_DENIER_AND_RENDERING.md`: update the latest Android Vulkan shader checkpoint and accurately describe the new images and current evidence.
- `docs/android/VULKAN_GL_OPT_GUIDE`: document the cancellation risk for modulated periodic phase derivatives and the conservative UV-footprint approach.

## Recursive impact review

The existing UV, stretch and world-position paths are reused. Stocking UVs continue through the established scene/geometry packing and frame-slot upload path; location 4 still carries the existing visual stretch value; location 5 still carries the existing `body_model * position` world position.

No C struct, vertex field, offset, stride, scene ABI version, frame UBO, push-constant size, descriptor, pipeline layout, shader module count, geometry topology, GPU resource owner, frame fence, command schedule, render pass, alpha output, blend/depth state, back/front pass, far/near leg order, F0/roughness default, light, CPU simulation, contact, picking, touch, skirt interaction, NativeActivity lifecycle, asset packaging, Android permission or Windows/D3D11 source was changed. Since the stage interface did not change, the shader-interface manifest remains schema 7; no ABI version bump was made.

The new UV derivatives and analytic gradient remain within the existing uniform per-draw HOSIERY branch. The shared location-5 varying may still be interpolated for opaque draws; its Mali-G57 cost remains unmeasured.

## Verification and limitations

### Source-level checks performed

- Read back the committed shader and checker blobs through GitHub.
- Confirmed the old `fwidth(course_phase)` / `fwidth(wale_phase)` assertions and the old `0.0014` / `0.0035` source gain expression are absent from the updated source.
- Confirmed the new UV derivative inputs, conservative footprint terms, analytic phase-gradient terms and slope controls are present, and that the checker assertions correspond to the new source contract.
- Confirmed the implementation commit contains six files: the fragment shader, environment checker and four Android implementation/rendering documents.

These are source-readback checks only. They do not establish GLSL compilation, SPIR-V validity, executable checker success, runtime correctness, pixel quality or performance.

### Existing logs are not evidence for this implementation commit

- The current 71-line `tests/compile.log` reports NDK r30 `30.0.16248370`, Android API 31, arm64-v8a, SPIR-V 1.3/schema-7 preflight/reflection and Debug APK signing/alignment/ELF-package audit. Its source revision is `327517eae1c146d5dde7918669283a77cdf46323` and working-tree state is `dirty`. It predates implementation commit `9af886f...` and therefore does not build or package this update.
- The current 211-line `tests/debug.log` header reports source revision `fad39d3155ad9c80532730195438d096969b00de`, which differs from the compile log's source revision. It records Xiaomi 22041219NY / Android 12 / Mali-G57 MC2 / Vulkan 1.1.177, renderer and swapchain activity, HOSIERY drag, camera takeover and cleanup through `call_returned=vulkan_destroy`. It is not provenance-matched to the compile log or this implementation commit.
- The debug log has no `SESSION_END` marker. The user reports exiting via Back/Enter followed by force-swiping the app away in the task switcher; the missing marker is therefore not treated as evidence of a crash.
- The submitted screenshots are not modified. Their image appearance is not proof that the displayed APK contains the logged build revision.

### Not executed in this environment

No checked-out repository worktree, pinned MSYS2 CLANG64/NDK/SDK installation, local Vulkan shader toolchain or attached `adb` device was available. Therefore the following were not run against implementation commit `9af886f...`: `bash -n`, `scripts/check_android_env.sh`, host regression suites, pinned `glslc`, `spirv-val`, SPIR-V reflection, NDK Debug/Release builds, APK packaging/signing, APK installation, Android runtime, GPU profiling or new near/middle/far captures. No build, device or visual-acceptance PASS is claimed.

## Next acceptance gate

Build and install from implementation commit `9af886f...` using the pinned project environment. Then capture near/middle/far views with identical pose, stretch, camera, light, exposure and background; verify the close-up remains detailed while middle/far patterning is stable. Measure the shared location-5 varying cost on Mali-G57. The filter and micro-normal values remain uncalibrated visual priors; physical optical calibration still requires measured hosiery sample data.

