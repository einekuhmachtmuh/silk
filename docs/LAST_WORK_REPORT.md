# Latest Work Report — 2026-12-20

Branch: `native-d3d11-dev`
Latest source commit from this work: `2bacb24247e2f605c0998aee069672cc92b2a58f`

## Current project status

- User reports all latest Debug／Release visual features are functioning normally. This is a user-reported runtime smoke result, not pixel-diff or material-equivalence evidence.
- The current manually maintained `tests/compile.log` records Debug math/profile/geometry/skirt tests at **3,263,968 assertions PASS**, the 113-step serial/parallel stocking-to-skirt trajectory match, jobs regression, and deterministic wool test. Debug and Release each compile 19 SM5.0 entrypoints; both package／PE audits pass. Release intentionally skips standalone math／jobs／wool regression executables.
- The current `tests/debug.log` records D3D11 Feature Level 11_1 and a shutdown summary of **329 frames, 13 CPU metrics, 2 GPU metrics, 4 dropped queries, 0 query errors**. GPU averages are scene draw 25.9422 ms (n=325) and yarn-shadow 0.7807 ms (n=213); neither is full-frame time or FPS.
- The 3,263,968 assertion total is 2,700 above the preceding 3,261,268 baseline. That delta exactly matches the 450-step body-swing fixture's six checks per step, so the current manual Debug log covers that fixture.

## Work completed this round

- Added `silk_body_pose_evaluate_body_transform` to `src/body_pose.c`, declared it in `src/body_pose.h`, and made the header explicitly include `silk_types.h`.
- Refactored the sole production caller, `silk_main_update_body_transform` in `src/main.c`, to evaluate into a candidate and commit only on success. The call site remains after simulation／derived-data upload and before rendering.
- Added `silk_test_body_transform_animation` to `tests/math_test.c`: 450 display-frame samples with variable display dt, independent rotation／translation expectations, both clamp limits, and invalid-input failure-atomicity checks.
- Updated `IMPLEMENT_DETAIL.md`, `SILK_REF.md`, `IMPLEMENT_PLAN.md`, `WORK_STATUS.md`, and fully replaced this report. Manual logs were not edited.

## Recursive impact review

The change preserves the HTML default body-transform formula and ordering. It does not alter `SilkBodyTransform` layout, `SilkApp` ownership, renderer／picker／drag／yarn-shadow consumers, constant-buffer ABI, D3D resource lifetime, fixed-step solver order, HLSL／CSO, or Makefile target dependencies. Existing Makefile application/test source lists already include `src/body_pose.c`; `body_pose.h` and `silk_types.h` are already test dependencies.

The new regression tests the pure display-frame mapping only. It is not a complete HTML animation golden-state test, Win32 message/capture replay, D3D11 runtime test, or pixel comparison. The native project does not currently wire the browser reduced-motion preference to an OS setting; the helper maps the default breathing path.

## Verification boundary

The existing manual logs cover the previous 450-step body-swing fixture, but predate the body-transform helper and the new 450-frame regression. **The new source/test has not been built or run.**

This execution environment is Linux x86_64 with GCC／Clang／Make, but without MinGW-w64 UCRT64, D3D11 headers, or Windows runtime. A local GitHub clone attempt failed because this environment could not resolve github.com; repository edits were made through the connected GitHub integration. No Debug／Release build, new math regression, shader compilation, package／PE audit, or native runtime validation is claimed for this source slice.

Next target-machine validation: run `scripts/build.sh debug` first, then `scripts/build.sh release`. Stage 5 remains in progress pending full HTML numerical golden data, Win32 capture／focus／resize replay, pose／strain／normal trajectory checks, and hardware／driver／scene metadata. Stage 3A still needs debug-layer hazard checks, per-material pixel evidence, 120D sample calibration, and clean-machine acceptance. No new optimization is justified without same-trajectory A/B evidence.
