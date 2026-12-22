# Last Work Report — Hosiery intrinsic rise-bridge support diagnostic

Date: 2026-12-22  
Branch: native-d3d11-dev

## Result

This round separates a support-geometry/body-metric failure from a later rest-metric failure. **No geometry repair was made, and the intrinsic asset is still expected to fail on the same first rise-bridge element.** The purpose of the change is to obtain enough source-level and numerical context for choosing the correct topology policy rather than silently hiding a degenerate face.

## Diagnosis

The supplied failure is left chart element 34176, with vertices (15947, 15818, 14916). The UV determinant is nonzero, 2.2322077839476151×10^-6, but the 3D support area is 1.1117138507797809×10^-19. The first and third points are effectively coincident.

The leg grid stride is 129, so the vertices decode to:

- 15947 = row 123, column 80
- 15818 = row 122, column 80
- 14916 = row 115, column 81

The source emits 34,176 base-chart triangles before appending the rise bridge. Therefore item 34176 is the first rise-bridge triangle. With 51 stations, 50 intervals and two triangles per interval, each of the eight bridge bands contributes 100 triangles.

The builder creates each bridge vertex by copying a station's edge position into a reserved grid slot, then applying a blend-dependent x scale and a normal/bow offset. The supplied positions show that the first copied bridge vertex is almost coincident with its source endpoint. Whether that apex face is an intentional zero-area boundary face or an error in station/bow construction remains unresolved. It must not be fixed by arbitrarily skipping a triangle, perturbing a position, or loosening a determinant threshold.

The supplied body metric is already non-positive-definite. From the reported components:

- det(G_body) = guu*gvv - guv^2 ≈ -4.656612873077393e-10
- Scale-free relative determinant: approximately -3.7649719370065618×10^-16.

The original code 20 (element-rest-metric-invalid) was emitted by the later rest-metric determinant guard. The failure occurs before zone sampling and before rest_area is evaluated. Thus the logged rest_area=nan is an unevaluated diagnostic field, not evidence of an independent rest-area computation failure. It is also not evidence that lambda_course or lambda_wale caused the negative determinant.

## Changes

- Added failure code 40: element-body-metric-not-positive-definite. Existing failure codes 0–39 retain their numeric values.
- Added transient diagnostics for support edge lengths (AB/BC/CA), dimensionless support-triangle quality, body metric determinant and relative determinant, zone bracket/blend, and lambda_course/lambda_wale.
- Bake output now decodes vertex indices to grid coordinates and identifies rise-bridge band, station interval and triangle half. It distinguishes body metric, zone prior and rest metric evaluation.
- Added tests/hosiery_intrinsic_diagnostic_test.c, a temporary regression that confirms the current first rise-bridge triangle is localized and that zone/rest-area data remain unevaluated. The Makefile runs this regression immediately before attempting the intrinsic asset bake.

## Recursive impact review

- No changes to stocking positions, UVs, indices, triangle winding/count, normals, rise-stitch topology, mechanics, renderer, HLSL, or runtime data ownership.
- The metric equations and existing numerical thresholds are unchanged. A new exact sign classification for the body determinant (<= 0) separates a non-positive body metric from a later positive-but-too-small rest-metric determinant; it does not accept or omit a triangle.
- The added diagnostic structure is transient and not serialized. SILKIM1 schema v1, 92-byte header, payload layout, hashes, CRC, writer, read-back validation and atomic publication are unchanged.
- The diagnostic regression captures the current unresolved state only; after a geometry fix, replace it with an acceptance test for the chosen zero-area-face/topology behavior.

## Dressing model clarification

The present Stage 2 code is **not** a loose, unworn stocking that is algorithmically stretched onto the body. It builds the current body-support leg charts and rise bridge, then derives a provisional intrinsic material metric from their UV differential and zone relaxation priors. It does not solve wearing equilibrium, calculate worn vertex positions, or generate fibre/reflection data.

The intended Stage 3 process is a build-time quasi-static dressing solve. The mesh topology can remain fixed, but the solver must update the garment's vertex positions to obtain the worn equilibrium under negative ease, anisotropic membrane/shear/bending response, gravity, body contact/friction and seam/rise constraints. It then records the equilibrium state and derived material/contact fields. Runtime does not repeat the global dressing solve or rebuild topology; it still updates existing vertex positions and local state when body pose, drag or contact changes. Fibre/reflection/coverage data are a separate optical derivation/calibration step, not a substitute for garment geometry. The currently unmodelled foot is not part of this surface and should not be fabricated.

## Validation boundary

GitHub source read-back and arithmetic using the user-provided metric values were performed. This environment did not run a Windows/MSYS2 UCRT64 compile, C regression, bake, make test, Debug runtime or visual acceptance. No PASS is claimed. The current request's obsolete tests/compile.log and tests/debug.log were not used as evidence and were not edited.

Next target-side run: from MSYS2 UCRT64, run bash scripts/build.sh debug. The temporary diagnostic regression should run before the bake; the bake is still expected to fail with code 40. Return the complete new intrinsic-metric diagnostic output to decide the geometric/topological correction.
