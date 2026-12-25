# Last Work Report — Vulkan ABI-v3 HOSIERY dielectric shader slice

Date: 2026-12-25
Branch: `native-armv8-dev`

## User-reported baseline and inspected evidence

The user reports that the Debug build succeeded and that on-device camera rotation,
stocking drag and skirt drag work. The user also reports that the removed zoom
limits work as intended.

- Read `docs/WORK_PROMPT.txt` first, then the Android work status, implementation
  plan/detail, hosiery physics/rendering roadmap, hosiery denier/rendering report,
  Vulkan/GL optimization guide, legacy reference and prior report.
- Inspected `tests/test_draw_debug3.jpg` directly. It is a portrait Android
  screen capture with the rendered scene visible at a small scale; it is useful
  runtime visual evidence but is not a controlled material comparison or a
  quantitative zoom-range test.
- Read the current 102-line `tests/compile.log`, blob
  `15701cdc8053886634f9762094ee061263c73657`. It records successful NDK r30
  Debug compile/link, SPIR-V validation and APK packaging/signature checks for
  the pre-ABI-v3 source.
- Read the current 410-line `tests/debug.log`, blob
  `c038c07a778078fadc17efa74966d912d2993e99`. It records CAMERA,
  STOCKING_DRAG, SKIRT_DRAG, BLOCKED, drag-to-camera gesture takeover, and
  pause/resume surface/swapchain recreation events. These observations predate
  the ABI-v3 shader change.
- Image blob: `tests/test_draw_debug3.jpg`,
  `456fe1e8ddb1f2a8337bc6d50be4b2cd87dc5ae8`.

## Implementation

The next project slice was selected from the existing hosiery rendering roadmap:
replace the current Lambert-only HOSIERY reflection path with a direction-aware,
anisotropic dielectric model, without disturbing the already-tested input
ownership or transparent draw contract.

- `shaders/vulkan/scene.vert`: consume ABI-v2 auxiliary rest-wale data and emit
  world normal and world-wale direction.
- `shaders/vulkan/scene.frag`: retain Lambert shading for opaque materials;
  add HOSIERY anisotropic GGX NDF, height-correlated Smith geometry term and
  Schlick Fresnel. The fragment shader constructs a wale/course tangent frame
  from the interpolated rest-wale direction.
- `SilkVkFrameUniform`: add orthographic camera-forward direction at byte offset 160 and
  increase the std140 block from 160 to 176 bytes. The CPU builder copies the normalized `camera.forward` vector (w=0), validates its finite
  unit-length contract and leaves output unchanged on failure.
- Scene ABI version is now 3. The vertex struct remains 48 bytes; the material
  push-constant block remains 32 bytes. HOSIERY roughness inputs are passed in
  the existing `parameters.zw` lanes (wale/course).
- The ABI reflection script now validates five UBO members, offsets
  0/64/128/144/160, active vertex inputs 0/1/3, vertex-fragment varying
  locations 0/1/2, and the 176-byte frame block.
- The Android environment checker now checks the ABI-v3 layout and shader
  inputs; the host core fixture checks the normalized orthographic camera-forward vector and failure-atomic rejection of a non-unit vector.
- Updated `IMPLEMENT_DETAIL.md`, `IMPLEMENT_PLAN.md`,
  `HOSIERY_DENIER_AND_RENDERING.md` and `WORK_STATUS.md`.

## Recursive impact review

- **Frame UBO ownership:** the per-slot UBO resource builder/update path sizes
  buffers and descriptor ranges using `sizeof(SilkVkFrameUniform)`; no
  independent 160-byte allocation constant was found in the reviewed path.
  The new member is aligned as a std140 vec4 at byte 160.
- **Camera coordinates:** `SilkCamera.forward` points from camera toward focus;
  the orthographic view direction from each surface point toward the camera is
  `-camera.forward`, constant across fragments. The camera and
  body transform share world coordinates. The body model remains rotation +
  translation, so transforming the rest-wale vector with its mat3 is valid.
- **Vertex ABI:** the 48-byte vertex stride, position/normal/UV/auxiliary
  offsets, mesh topology, index ranges and dynamic geometry upload sizes remain
  unchanged. UV is still bound but not consumed by the current shader.
- **Material path:** `parameters.x` opacity and `parameters.y` selects the HOSIERY/two-sided branch and back-face normal
  correction; `parameters.zw` now carry provisional
  wale/course roughness. Opaque materials retain their previous Lambert path.
- **Transparency/pipeline:** no changes to straight-alpha blending, far-to-near
  leg ordering, back/front passes, cull mode, depth test/write state, render
  pass, descriptor count, pipeline count or frame-slot/fence ownership.
- **Physical claims:** F0=(0.04,0.04,0.04) and roughness=(0.34,0.48) are
  provisional, uncalibrated appearance values. They are not measured black
  120D hosiery properties. Preview opacity remains a render multiplier, not
  measured pore fraction or transmission.
- **Not implemented in this slice:** UV knit periodicity, footprint-dependent
  mean/variance aggregation, stretch-driven material response, fiber/yarn
  multiple scattering, pore transmission, spectral absorption, skin/yarn
  shadows, calibrated lighting/material capture and texture upload.

## Verification boundary

The source edits and documentation updates were committed through GitHub and
read-back checked. The pinned NDK/SDK, MSYS2 CLANG64, local repository checkout
and adb are not available in this execution environment. Therefore the
following were **not run** after ABI-v3 changes:

- `bash -n scripts/check_android_env.sh`
- `scripts/check_android_env.sh --build`
- `scripts/test_android_core.sh`
- NDK `glslc`, `spirv-val` and `check_vulkan_shader_abi.py`
- Debug/Release NDK build, APK package/signature audit
- Vulkan validation layers or new physical-device shader capture

The earlier successful compile/package log and device log do not validate
ABI-v3. No build, SPIR-V, host-test or new shader runtime PASS is claimed.

## Next required verification

On the pinned MSYS2 CLANG64 + NDK r30 host:

1. Run the source checker and host core tests.
2. Build both Debug and Release shaders, run SPIR-V 1.3 validation and ABI
   reflection, then build/package both APK variants.
3. Install the new Debug APK on the Android 12 device and capture fixed
   camera/light/pose HOSIERY images at near, medium and far distances.
4. Compare against the previous build without changing light, camera,
   exposure, pose or stretch. Evaluate the anisotropic lobe and back/front
   transparency separately before implementing UV knit-footprint aggregation.

No source change is considered runtime-accepted until those steps actually run.
