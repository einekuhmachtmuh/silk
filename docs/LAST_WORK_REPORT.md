# Work Report

## 2026-12-25 — HOSIERY stretch-driven periodic knit shading

- Branch: `native-armv8-dev`
- Source/documentation commit: `a299456d6c52981cdef08bf79b45db5a0f3129a4`
- Parent: `2f26ef41932bb0a0b574d6910235eef916643a1c`
- Commit: https://github.com/einekuhmachtmuh/silk/commit/a299456d6c52981cdef08bf79b45db5a0f3129a4

## Summary

The existing CPU-derived HOSIERY `stretch` value was already packed in
`SilkVkSceneVertex::auxiliary.w` and uploaded through the fence-owned
per-frame geometry snapshot. The vertex shader now forwards that scalar at
location 4; the fragment shader consumes the matching 32-bit float only in
the HOSIERY material branch.

The filtered periodic mean now transitions from a 0.53 course / 0.47 wale
blend toward the wale/rib mean using
`0.55 * smoothstep(0.65, 1.8, clamp(stretch, 0, 5))`. This weighting shape
was checked against the legacy `silk.html` `stretchedKnit` expression; the
new shader still uses its own footprint-filtered lane moments rather than
the legacy band function.

The cue affects only the small periodic base-colour modulation. It does not
change roughness moments, reflection parameters, alpha/preview opacity,
blend/depth state, transparent sorting or back/front passes. The existing
48-byte vertex stride and scene ABI v3 remain unchanged. The shader-interface
manifest advances to schema 5 and reflects the new stage interface.

## Files changed

- `shaders/vulkan/scene.vert`
- `shaders/vulkan/scene.frag`
- `scripts/check_vulkan_shader_abi.py`
- `scripts/check_android_env.sh`
- `docs/android/WORK_STATUS.md`
- `docs/android/IMPLEMENT_PLAN.md`
- `docs/android/IMPLEMENT_DETAIL.md`
- `docs/android/HOSIERY_DENIER_AND_RENDERING.md`
- `docs/android/HOSIERY_PHYSICS_ROADMAP.md`
- `docs/android/VULKAN_GL_OPT_GUIDE`

## Recursive impact review

Reviewed the source data path from
`silk_stocking_update_derived_data`, renderer scene packing and
`SilkVkSceneVertex::auxiliary.w`, through per-frame geometry upload after the
selected frame-slot fence, the Vulkan vertex input, both shader-stage
interfaces and the HOSIERY fragment branch.

No C source, solver ownership, vertex layout/stride, GPU buffer size,
descriptor/UBO, synchronization, command recording, draw count, pipeline state,
lifecycle, touch/picking, APK asset or build-toolchain source was changed.
The reflection checker now validates the scalar type at both matching stage
locations; the environment checker requires the source and manifest entries.
Plan, detail, status, optical, physics and Vulkan optimisation documents were
updated. Historical test logs were deliberately left unchanged.

The existing scalar is a legacy-derived visual cue. It has no validated SI
unit or material calibration and is not measured fabric strain/stress,
porosity, yarn extension data or a constitutive parameter. No physical
material claim is made.

## Existing evidence — parent revision only

- `tests/compile.log` (162 lines; blob
  `7205d2b897f260264e381403c06f6b9e0744260c`) records NDK r30
  `30.0.16248370`, API 31 / arm64-v8a Debug build, SPIR-V 1.3 validation,
  APK alignment and v3 signature verification. The log contains no compiler
  warning/error or make failure. It validates the parent shader revision,
  not this commit.
- `tests/debug.log` (189 lines; blob
  `89fd9bf870839b28d4cff42ac8e04ae38f0ff6db`) records the Xiaomi
  22041219NY / Android 12 / Mali-G57 MC2 / Vulkan 1.1.177 device, renderer
  and swapchain events, camera and garment drag, gesture takeover and
  lifecycle events. It does not contain `SESSION_END status=normal`;
  that absence does not by itself establish either a crash or normal exit.
- The user reports the already-built app's existing screen functions and
  interactions work normally. This user confirmation and the parent logs
  are not evidence that the new location-4 varying has been built or visually
  tested.

## Verification not performed for this commit

No local checkout, pinned NDK `glslc`, `spirv-val`, Android SDK /
Build-Tools, MSYS2 CLANG64 or connected adb device was available through the
GitHub repository connection. Therefore none of the following was executed
after this source change:

- `python scripts/check_vulkan_shader_abi.py ...` against newly compiled
  vertex/fragment SPIR-V modules;
- `bash scripts/check_android_env.sh --build`;
- host core/jobs/touch regression runners;
- pinned NDK Debug or Release APK build, APK audit or installation;
- Vulkan validation-layer run or target-device runtime test;
- matched near/mid/far image captures under fixed pose, stretch, camera,
  lighting, exposure and background.

Do not treat this source checkpoint as build-PASS, APK-PASS or device-PASS.

## Next verification

1. Run `bash scripts/check_android_env.sh --build` and the host core
   regression suite with the prescribed CLANG64 toolchain.
2. Build Debug and Release with the pinned NDK r30 toolchain; verify
   `glslc`, SPIR-V 1.3 validation/reflection, APK alignment, v3 signature,
   manifest, native ABI and packaged shader assets.
3. Install the new Debug APK on the target Android 12 / arm64 device.
   Exercise existing camera, stocking/skirt drag, gesture takeover,
   pause/resume and surface recreation paths.
4. Capture matched near/mid/far HOSIERY images using fixed scene, pose,
   stretch, camera, lighting, exposure and background; compare with the
   previous accepted baseline before visually accepting the new response.
5. Replace `tests/compile.log` and `tests/debug.log` only with newly
   captured outputs from those actual runs.