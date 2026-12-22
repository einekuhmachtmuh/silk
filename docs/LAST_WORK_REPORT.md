# Last Work Report — Garment recovery inverse-fit prototype design

Date: 2026-12-22  
Branch: native-d3d11-dev

## Result

Created and refined `docs/GARMENT_RECOVER.md` to specify a visual diagnostic prototype for estimating provisional relaxed hosiery dimensions and intrinsic rest metric from the existing lower-body/body-support geometry. Appended design checkpoints to `docs/WORK_STATUS.md` and replaced this file with the current complete report.

The new document is a design specification only. No C source, HLSL, Makefile, build script, runtime asset, or executable was implemented in this work segment.

## Model decision

The current source mesh is not an unworn garment rest shape:

- `SilkStockingMesh.rest_positions` is a body-support hosiery surface built by the existing geometry evaluator.
- `positions` is initialized by copying `rest_positions`, then may change under the existing interaction/solver.
- UV U/V and the inferred course/wale directions are provisional; U→course and V→wale remain `VISUAL_PRIOR`.
- Material point correspondence is another unknown: a source UV/rise mapping gives a deterministic first-pass correspondence, but does not prove the material is no-slip on the body.
- Given explicit stretch and correspondence priors, the support surface can provide a provisional intrinsic metric and estimated relaxed POM. It does not uniquely determine the free-hanging 3D relaxed embedding.
- The first visual output should therefore be a 2D rest-pattern atlas plus POM/metric diagnostics. A true free-hanging 3D shape would require additional bending, constitutive, gravity, contact/friction, and boundary data.

The document retains the six current zone anchors and lambda ranges as low-confidence VISUAL_PRIOR. It distinguishes source-fixed settings (120D and elastic=65) from physical quantities those settings do not determine.

## Source review

Read the specified `docs/WORK_PROMPT.txt` and reviewed the current branch implementation/specification relevant to:

- `src/geometry.h`, `src/geometry.c`: stocking chart data, support surface construction, UVs, current positions, rest wale, and rise-bridge topology.
- `src/scene.h`, `src/scene.c`: shared scene geometry build order and ownership.
- `src/hosiery_intrinsic.h`, `src/hosiery_intrinsic.c`: current zone priors and intrinsic metric intermediate.
- `src/camera.h`, `src/camera.c`, `src/win32_app.c`: camera rotation, right-button camera-basis pan, cursor-anchored zoom, pointer ownership, capture cancellation and resize.
- `src/renderer.h`, `src/renderer.c`, `shaders/hosiery.hlsl`: current hosiery vertex attributes, rendering path and shader contract.
- `docs/IMPLEMENT_PLAN.md`, `docs/TIGHTS_SHADER_TO_REAL.md`, `docs/HOSIERY_PHYSICS_ROADMAP.md`, `docs/NAMING_CONVENTIONS.md`, and `docs/GITHUB_MARKDOWN_LATEX_RULES.txt`.

Current P2 production intrinsic bake remains blocked by the previously identified first rise-bridge support element (left chart element 34176). P3 quasi-static dressing solve and worn-equilibrium asset/loader remain unimplemented. The recovery prototype is specified to build its own diagnostic result from the existing scene geometry and explicitly report invalid elements; it must not depend on a presumed-successful `intrinsic_rest_v1.bin`.

## Proposed diagnostic application

The document proposes a separate Debug diagnostic executable, sharing the existing `WinMain`, `SilkApp`, Win32 pointer dispatch, `SilkCamera`, and renderer rather than duplicating the camera implementation.

The existing hosiery mesh and shader remain the worn-target view. The inferred 2D rest atlas uses a separate debug mesh/path; its coordinates must not be written into the existing hosiery `restPosition` shader attribute because that attribute is used for rise/seat mapping. Atlas vertices retain a source chart/vertex or triangle+barycentric correspondence so the inverse estimate can be traced back to its worn-target sample. The proposed diagnostic-only build mode is `scripts/build.sh recover`; it is not implemented yet and must not be confused with the existing full `debug` build/regression workflow.

## Recursive impact review

- Added `docs/GARMENT_RECOVER.md` only; it does not change source code, symbols, C/HLSL ABI, shader entrypoints, resource slots, topology, indices, asset schema, runtime ownership, or build graph.
- Appended design checkpoints to `docs/WORK_STATUS.md`. Existing historical entries and source-status assertions were preserved. The appended blocks record the new proposal as not implemented and do not overwrite the current P2 blocked status.
- Replaced `docs/LAST_WORK_REPORT.md` with this complete report, as required by the project work-document convention.
- No implementation change requires additional source-level caller, ownership, threading, renderer, shader, or runtime lifecycle migration in this segment.
- The diagnostic build mode and C modules described in the new design are future work, not repository state.

## Validation boundary

- GitHub connector confirmed the new file was created on `native-d3d11-dev` in commit `243a9d93907e30788d7817c6cf2b2b6728a58f98`, then refined in commit `1a9b5eebf8e27bac2215a89ce839484236833b80`.
- No Windows/MSYS2 UCRT64 compile, `scripts/build.sh debug`, proposed recovery build, C regression, HLSL/D3DCompile, D3D11 runtime, GPU capture, or visual acceptance was run. No build or test PASS is claimed.
- `tests/compile.log` and `tests/debug.log` were not read, used as evidence, or modified.
- The branch still needs target-side validation when the prototype is implemented. The first implementation gate is R0/R1: deterministic scene geometry input, explicit correspondence/validity diagnostics, and per-zone POM recovery before adding D3D11 visualization.
