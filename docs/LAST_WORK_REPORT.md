# Last Work Report — Move regarment output and add preset iteration

Date: 2026-12-22
Branch: native-d3d11-dev
Status: source and documentation committed; UCRT64 build and preset execution pending

## Result

The regarment diagnostic now writes its default report set to tests/regarment/, matching the directory already holding the project's reports. The isolated Makefile recover target no longer forces build/regarment/.

A reloadable preset path was added so future visual feedback can adjust a previous run rather than re-enter all six zones. This is a manual parameter-iteration improvement, not an automatic image-fitting algorithm or a new physical solver.

## Source changes

- tests/regarment.c: default output path is now tests/regarment.
- tests/regarment.c: new --preset FILE reader loads the six lambda_course／lambda_wale values from schema 1 / regarment-cpu-atlas-v3 presets.
- The preset reader checks schema, algorithm ID, the exact zone header, six unique zone names, matching anchors, finite bounded parameter fields and VISUAL_PRIOR provenance. It does not reuse the previous geometry/preset hash; the current run recomputes those values.
- Options are processed left to right. Use --preset before any --set-zone overrides.
- Makefile: recover now runs the CLI with its default output directory; its isolation from ordinary build/test/package targets is preserved.

## Example iteration

Build and run the diagnostic using the normal project entry point:

    bash scripts/build.sh recover

Reuse the latest saved parameters, override one zone, and keep the candidate output separate:

    ./tests/regarment.exe --preset tests/regarment/preset.csv --set-zone calf:1.18:1.09 --out tests/regarment/candidate-calf

The example numbers are only an illustration of CLI use; they are not recommended material values or a fit to the unavailable reference image. To continue from a candidate, load that candidate's preset.csv as the next --preset.

## Recursive impact review

- No production profile/geometry builders, mesh positions, normals, UVs, indices, triangle order/winding, rise graph, intrinsic asset schema, solvers, HLSL/CSO, renderer ABI, scene/runtime startup, camera, pointer routing, drag ownership or release package contents were changed.
- The CLI continues to own temporary diagnostic meshes and buffers. Preset values are applied only to the local SilkRegarmentFit.
- Existing files under tests/regarment/ were not regenerated. --out remains available for candidate directories so baseline reports can be retained.
- docs/GARMENT_RECOVER.md, docs/HOSIERY_PHYSICS_ROADMAP.md, docs/WORK_STATUS.md and docs/WORK_LOG.md were updated. This report replaces the previous LAST_WORK_REPORT.md.

## Verification record and limitations

- GitHub read-back and static inspection completed for the modified source and documents.
- The current environment has no MinGW-w64／MSYS2 UCRT64 compiler. Therefore tests/regarment.c has not been compiled, the new preset loader has not been executed, and no new report/CSV/SVG has been generated. Do not treat this source update as a recovery build PASS.
- The existing tests/compile.log is 238 lines and documents earlier Debug regression, shader build/PE audit and Release package/PE audit; it does not include the recover target or this source revision. tests/debug.log is empty. Neither user-maintained log was modified.
- The supplied Shopify PNG URL was inaccessible through the current web/download path. I could not inspect the reference silhouette, so I did not alter the six default lambda_course／lambda_wale visual priors or claim a visual match.
- Existing P2 production intrinsic asset remains blocked by the unresolved rise-bridge support-metric issue; P3 shell dressing bake and runtime physical garment solver remain unimplemented. This work changes the inverse-fit diagnostic workflow only.
- Source inspection confirms worn_front.svg projects fixed rest_positions. Therefore lambda changes affect rest metrics/POM/2D atlas but do not alter the worn-support silhouette; matching the target product's worn 3D silhouette is still a later implementation task.