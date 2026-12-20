# Latest Work Report — 2026-12-20

## Current work state

- Branch: `native-d3d11-dev`.
- Latest camera-orbit source/test slice: `233dfb2dbfb1d5655553bb774b0b48b2158453e8`.
- Latest manually maintained build/runtime evidence commit: `08d084331297c0150270d39adac51f0ba1f75183`.
- User reports that all visual functions in the latest Debug and Release builds work normally. This is a real-machine visual smoke-test report, not a pixel-diff or full HTML-rendering-equivalence result.

## Verified build and regression evidence

- `tests/compile.log`: Debug math/profile/geometry/skirt regression **3,265,455 assertions PASS**; 113-step serial/parallel stocking-to-skirt trajectory matched; jobs regression and deterministic wool test passed.
- The current Debug test entrypoint registers `silk_test_camera_input_trajectory`. Its orbit steps cover viewport widths 320, 800, 1,024, 1,920, 2,560 and 3,440 pixels, including the 340-pixel lower clamp, NaN/infinity/zero-width rejection, quaternion comparisons and camera-basis invariants.
- The latest build-log commit follows the camera source/test slice. The 13 intervening commits changed only documentation and manual logs, not C/HLSL source. Therefore the 3,265,455-assertion Debug run covers `silk_camera_rotate_by_pointer_delta` and its API-level trajectory. This is no longer an unverified source/test slice.
- Debug and Release each compiled all 19 SM5.0 runtime entrypoints; package/PE audits passed. The application has no MSYS2/MinGW runtime DLL imports and no D3DCompiler runtime dependency; the build-time `shader_checker` is not packaged. Release intentionally skips standalone math/jobs/wool regression executables.

## Runtime evidence

- `tests/debug.log`: D3D11 Feature Level 11_1; three background workers plus caller; **508 frames**, 13 CPU metrics, 2 GPU metrics, 4 dropped queries and 0 query errors.
- GPU `renderer.scene_draw_gpu`: 26.2681 ms average, n=504; GPU `renderer.yarn_shadow_gpu`: 0.7684 ms average, n=113. These are partial scopes, not full-frame time or FPS. The scene-draw scope excludes yarn-shadow and Present; the yarn-shadow scope records only dirty caster redraws.
- User-reported normal Debug/Release visuals remain only visual smoke evidence; there are no submitted raw PNGs or per-material pixel comparisons.

## Remaining acceptance

- The camera helper's CPU/API regression does not replace real Win32 mouse-message, mouse-capture, focus-loss, cancel-mode, resize or screen/client-coordinate replay.
- Stage 5 still needs complete HTML fixed-step golden values/tolerances and per-step pose, strain, normals, collider, contact and skirt comparisons, plus hardware/driver/scene metadata.
- Stage 3A still needs D3D11 debug-layer resource-hazard audit, per-material pixel/reference comparison, 120D physical sample calibration and clean-machine acceptance.
- No Release runtime timing or same-trajectory Debug/Release A/B is available. Do not infer speedup or full rendering equivalence; no aggressive solver/shader optimization is approved. Keep the white diagnostic background unchanged.

## Changes in this task

- Reconciled `WORK_STATUS.md`, `IMPLEMENT_PLAN.md`, `IMPLEMENT_DETAIL.md` and `SILK_REF.md` with the latest manual logs and the actual source/test commit order.
- Replaced this report in full as required by `WORK_PROMPT.txt`.
- No production C/HLSL source, build graph, shader, package, manual test log or runtime behavior was changed. This task was a documentation/state correction, not a new native implementation slice.
- The current container is Linux with GCC 14.2.0 and has no MinGW-w64 UCRT64 compiler, Windows SDK/D3D11 headers or Windows runtime. No target Debug/Release build or Win32 replay was run in this container.
