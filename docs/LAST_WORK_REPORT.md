# Last Work Report — renderer_pick zoom validation fix

Date: 2026-12-25
Branch: `native-armv8-dev`

## Cause

The previous camera change removed `SILK_CAMERA_MIN_ZOOM_FACTOR` and
`SILK_CAMERA_MAX_ZOOM_FACTOR` from `camera.h`, correctly eliminating the
arbitrary cumulative [1, 8] zoom range. The orthographic pointer-ray builder
in `src/renderer_pick.c` still referenced both deleted macros at lines 56–57.
Because `renderer_pick.c` is compiled as a separate C translation unit, the
macros being absent from the header produces the two undeclared-identifier
errors reported by the user.

This is a stale source dependency, not a Clang/NDK syntax issue. Reintroducing
the macros or restoring a [1, 8] check would contradict the current camera
contract and would silently keep picking from following zoom values outside
that range.

## Changes

- `src/renderer_pick.c`: retain the existing finite-value guard and replace
  the deleted min/max comparisons with `camera->zoom_factor <= 0.0f`.
  The ray still uses
  `view_height = overview_height / zoom_factor`, matching the orthographic
  camera projection for every accepted positive finite factor.
- `tests/android/android_core_app_test.c`: add
  `silk_test_pointer_ray_zoom_range`. It checks ray construction at zoom
  factors 0.5 and 10, verifies the pointer-ray lateral origin offset follows
  the zoomed orthographic view height, and checks that zero zoom is rejected
  without modifying the output ray.
- `scripts/check_android_env.sh`: scan every C/H source file below `src/`
  for references to the removed policy identifiers, and require the new
  pointer-ray regression in the core host tests.
- `docs/android/WORK_STATUS.md`: add §48 and update the current picking /
  zoom verification status.
- `docs/LAST_WORK_REPORT.md`: this complete report.

No camera API, zoom limits, touch ownership, scene geometry, Vulkan ABI,
shader, Android.mk source list, APK configuration or saved test log was
changed.

## Recursive impact review

- **Camera/picker contract:** both camera zoom and pointer-ray construction
  now accept positive finite zoom factors, not a duplicated fixed policy
  range. Both calculate orthographic height from
  `overview_height / zoom_factor`.
- **Numerics:** zero/negative/non-finite factors remain rejected. The camera
  zoom API continues to reject candidate states whose focus or orthographic
  MVP cannot be represented. This picker change does not relax that camera
  projection validity gate.
- **Input path:** pointer ray is shared by nearest-hit picking and drag-plane
  input; it now scales consistently with camera zoom below 1 and above 8.
  Hit ordering, occlusion precedence, body-local transform, barycentric
  interpolation and drag ownership are unchanged.
- **Build/test graph:** the core host runner already compiles
  `src/renderer_pick.c`; no new translation unit or Android.mk entry is
  needed. The new test is registered in the existing core test executable.
  Environment validation now checks the whole C/H source tree, preventing
  another removed-macro reference in a different translation unit.
- **Legacy behavior:** `silk.html`'s historical zoom UI still clamps its
  original HTML zoom factor to [1,8]. Native's user-specified contract
  explicitly removes that range; the HTML source is reference evidence,
  not a reason to reintroduce the native clamp.

## Evidence read

- `docs/WORK_PROMPT.txt`.
- `docs/LAST_WORK_REPORT.md` and `docs/android/WORK_STATUS.md`.
- Full `tests/compile.log`: 156 lines. It records a previous NDK r30,
  API 31, arm64-v8a Debug compile/link, SPIR-V validation and APK
  alignment/signature/package success. It contains a `renderer_pick.c`
  compile command but no error matching the user's new diagnostic.
- Full `tests/debug.log`: 171 lines. It records Xiaomi 22041219NY,
  Android 12/API 31, Mali-G57 MC2, renderer initialization and single-pointer
  camera/stocking/skirt events. It has no new zoom-range or pointer-ray test.
- `docs/android/legacy/SILK_REF.md` orthographic camera/ray sections and
  source lines in `silk.html` for `zoomAnchor`, `placeZoom`,
  `zoomAt` and wheel handling.

## Commit

This report is included in the same commit as the source/test/checker fix;
the commit SHA is recorded by the repository after branch update.

## Verification boundary

The regression and checker changes are source-level only in this environment.
No local repository checkout, pinned Android NDK/SDK, MSYS2 CLANG64 or adb is
available here. Therefore `scripts/test_android_core.sh`,
`scripts/check_android_env.sh`, NDK Debug/Release build, APK packaging and
device testing were not run. No PASS is claimed.

The saved compile log predates this fix and must not be treated as validation
of the current branch. After the user reruns the pinned Debug build, the new
actual output should replace `tests/compile.log`; that log must not be
manually edited to simulate a successful build.
