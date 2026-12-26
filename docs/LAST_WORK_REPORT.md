# Work Report

## 2026-12-26 — Curvature-aware HOSIERY phase-footprint refinement

- Branch: `native-armv8-dev`
- Implementation commit: `9c590dd577388330cd2afe3b2465ef15424cf560`
- Parent commit: `bb2ae11de5aa46edda90236dfb24d29e28a60901`
- Scope: refine the periodic HOSIERY screen-space footprint to avoid the previous unconditional L1 overestimate while retaining protection against cross-axis cosine derivative cancellation.

## Requested context and evidence reviewed

- Read `docs/WORK_PROMPT.txt`, `docs/LAST_WORK_REPORT.md`, `docs/android/WORK_STATUS.md`, and the complete current `tests/compile.log` and `tests/debug.log`.
- Reviewed `shaders/vulkan/scene.frag`, `scripts/check_android_env.sh`, `IMPLEMENT_DETAIL.md` §22.24, `IMPLEMENT_PLAN.md` §33, `VULKAN_GL_OPT_GUIDE`, the Android HOSIERY denier/rendering and physics-roadmap documents, `docs/android/legacy/SILK_REF.md`, and the relevant legacy `silk.html` shader region.
- Retrieved and inspected the current branch screenshots: `tests/test_hosiery_debug2_close.jpg`, `tests/test_hosuery_debug2_middle.jpg`, and `tests/test_hosiery_debug2_far.jpg`.

## Image observations and evidence diagnosis

- Close view retains fine periodic detail.
- Middle view shows concentrated curved/wavy bands; far view shows conspicuous broad longitudinal banding across the legs.
- These are qualitative observations only. The files do not establish matched pose, stretch, camera, light, exposure or build-to-image provenance; no single shader term can be identified as the sole cause from these images.
- The repository's actual middle filename is `test_hosuery_debug2_middle.jpg`, preserving the spelling supplied in the branch.

## Source diagnosis and implementation

The prior phase functions contain cross-axis cosine modulation. An unconditional L1 sum of screen-x and screen-y derivative magnitudes can overestimate an isotropic Gaussian footprint, particularly for diagonal screen-space gradients. Conversely, relying only on the instantaneous phase derivative can underestimate the footprint when the cosine derivative partially cancels the base derivative.

The new estimate in `shaders/vulkan/scene.frag`:

1. Computes the analytic course/wale phase gradients through the UV chain rule.
2. Adds a half-pixel second-derivative allowance for each cross-axis cosine modulation. This covers local change of the phase gradient across the assumed derivative quad when UV is locally affine.
3. Caps each component by the global base-plus-maximum-modulation derivative bound.
4. Uses the Euclidean norm of the bounded x/y components as the isotropic Gaussian footprint.
5. Reuses the analytic phase gradients for the filtered micro-normal signal, retaining the existing fixed attenuation during differentiation.

The Gaussian transfer (`sigma=0.5` pixel; exponent `4.9348022` and 4× exponent for the second harmonic), phase frequencies, stretch weighting, micro-normal scale/limit, BRDF and material defaults were not retuned. The curvature allowance does not bound perspective-induced variation of UV derivatives across a primitive and does not constitute exact pixel integration; this limitation is recorded in the implementation documents.

## Changed files

- `shaders/vulkan/scene.frag`: curvature-aware, componentwise-bounded Euclidean footprint; reuse local analytic phase gradient.
- `scripts/check_android_env.sh`: assert curvature, component-bound and Euclidean-footprint source contract.
- `docs/android/IMPLEMENT_DETAIL.md`: update §22.24 derivation, assumptions and limitations.
- `docs/android/IMPLEMENT_PLAN.md`: update §33 implementation and acceptance gate.
- `docs/android/VULKAN_GL_OPT_GUIDE`: update phase-footprint optimization guidance.
- `docs/android/HOSIERY_DENIER_AND_RENDERING.md`: add latest algorithm/evidence checkpoint.

## Recursive impact review

The existing UV data path, location-4 visual-stretch varying, location-5 world-position varying and HOSIERY draw-uniform fragment branch remain in use. No C source, geometry, vertex/frame ABI, scene ABI v3, 48-byte vertex, 176-byte frame UBO, 32-byte push constants, shader-interface manifest schema 7, descriptor/pipeline layout, shader module count, GPU resource ownership, frame-slot synchronization, transparent alpha/blend/depth/cull state, far/near ordering, back/front passes, CPU simulation, contact, picking, touch, skirt interaction, NativeActivity lifecycle, assets, Android.mk or Windows/D3D11 code was changed.

## Verification and limitations

### Source-level checks performed

- Read back the six implementation files from GitHub at commit `9c590dd...`.
- Confirmed new course/wale curvature allowance, componentwise `min` bounds and Euclidean `length` footprint are present.
- Confirmed the old unconditional L1 footprint expression is absent and the environment checker assertions match the new source expressions.
- Confirmed the four accompanying documents describe the same algorithm and its locally-affine UV limitation.
- Performed a separate deterministic numerical sanity check over five UV-derivative configurations, both course and wale phases (10 cases), with 121×121 subpixel offsets per case. No sampled component exceeded the implemented bound. This is a limited mathematical sanity check under locally affine UV, not an automated project test or GPU validation.

### Existing logs are not evidence for this implementation commit

- Current `tests/compile.log`: 71 lines, blob SHA `51e4e3a9403ca8241dfdf79d8206cd437b5616e7`. It reports NDK r30 `30.0.16248370`, Android API 31, arm64-v8a, SPIR-V 1.3/schema-7 reflection, native link, APK ZIP alignment, v3 signing and payload/ELF audit at source revision `301ca88a565b45601f5526a2bf7e1ddb8546219c` (working tree dirty). It predates this implementation commit.
- Current `tests/debug.log`: 249 lines, blob SHA `52760f98cc2e50eb1fef15adf1f1a9c222712e4a`. Its header reports device build revision `fad39d3155ad9c80532730195438d096969b00de`, Xiaomi 22041219NY / Android 12 / Mali-G57 MC2 / Vulkan 1.1.177. It records HOSIERY drag, camera takeover and cleanup through `returned=jobs_shutdown_block`; it is not matched to the compile-log revision or this implementation commit.
- The debug log lacks `SESSION_END`. The user reports exiting with Back/Enter followed by force-swiping the app away from the task switcher; this missing marker is not classified as a crash. The user reports existing screen functions work normally, but this execution did not reproduce the interactions.
- The debug2 screenshots have no verified build-revision provenance and are not matched controlled captures.

### Not executed in this environment

No checked-out repository worktree, pinned MSYS2 CLANG64/NDK/SDK installation, local GLSL/SPIR-V tools or adb-connected phone was available. Accordingly, `bash -n`, `scripts/check_android_env.sh`, host regression suites, `glslc`, `spirv-val`, SPIR-V reflection, Debug/Release NDK builds, APK packaging/signing/install, Android runtime interaction, GPU profiling and new captures were not run against `9c590dd...`. The user's earlier report of a successful debug build is not reclassified as a build of this new commit.

No current-commit build/device PASS, visual acceptance, performance gain or physical optical calibration is claimed.

## Next acceptance gate

Build and install from `9c590dd...`; run the complete environment checker and POSIX host regressions; then capture near/middle/far at fixed pose, stretch, camera, light, exposure and background on the target Mali-G57 device. Keep the present values as uncalibrated visual controls until measured hosiery sample data supports optical calibration.
