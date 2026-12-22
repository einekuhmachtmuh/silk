# Last Work Report — Repair regarment output constness and POM validity

Date: 2026-12-22
Branch: native-d3d11-dev
Status: source fix committed; UCRT64 recovery rebuild not yet verified

## Result

Fixed the compiler error reported by the user in tests/regarment.c. The root cause was an incorrect const qualifier on the top-level output function: it passed a chart to a POM routine that writes derived summary fields into that chart.

Also fixed a POM success condition that could accept complete circumference data while having no complete axial column, leaving an axial summary of zero.

## Source changes

### Const-correct output ownership

- silk_regarment_calculate_pom accepts a const SilkRegarmentFit * because it reads zone parameters, and a mutable SilkRegarmentChart * because it stores the calculated circumference/axial summary fields in the chart.
- silk_regarment_write_outputs now accepts SilkRegarmentFit * rather than const SilkRegarmentFit *. This accurately expresses the transitive mutation performed by its POM call.
- Its only caller passes the local mutable fit in silk_regarment_run. No cast-away-const was introduced; serializers that only read the fit continue to accept const pointers.

### POM validation

- silk_regarment_calculate_pom checks fit, chart, chart->mesh, rest_positions and both output streams before dereferencing them.
- It now separately counts complete U rings and complete V columns.
- The routine returns success only when at least one complete 128-segment U ring and at least one complete 113-segment V column exist. Incomplete rows/columns remain represented in CSV validity fields but do not enter summary averages.
- This prevents a chart with no complete axial measurement from being reported as successful with zero axial means.

## Deeper source review

Reviewed the surrounding output and analysis paths: chart analysis allocation/cleanup, edge-slot sizing and open-address probing, atlas initialization/relaxation and winding checks, POM row/column indexing, metrics CSV serialization, output close/error paths, CLI parsing and geometry-owner cleanup.

Static read-back checks passed:

- write_outputs signature is mutable and matches its only caller.
- calculate_pom is called only through a mutable chart pointer.
- POM summary mutation occurs before report.txt serialization.
- Both full-ring and full-column counts gate success.
- No const cast was added.
- metrics.csv header and printf format both contain 34 fields/conversions.

No additional source change was made where the review did not establish a concrete defect.

## Recursive impact review

- Source changes are confined to tests/regarment.c.
- No production geometry/profile/scene, mesh positions/UVs/indices/winding, intrinsic asset schema, solver, HLSL/CSO, renderer ABI, D3D resource, camera, Win32 pointer, drag owner, or runtime startup changes.
- Makefile recover remains isolated from ordinary all/test/package/verify dependencies.
- POM equations and source geometry remain unchanged; only the completion condition for publishing summary statistics is stricter.

## Verification record

- Re-read docs/WORK_PROMPT.txt, docs/LAST_WORK_REPORT.md, docs/WORK_STATUS.md, tests/debug.log and tests/compile.log before editing.
- tests/debug.log is an empty file (0 bytes).
- tests/compile.log is 238 lines. It records the existing Debug regression run, including 3,315,630 math/profile/geometry/skirt assertions and 17/17 Win32 input integration checks, shader compilation, and PE import checks; it then records a Release build/package/PE audit. It does not contain a recover target invocation or a compile of tests/regarment.c.
- The specific recovery compiler diagnostic in this task was supplied directly by the user. The current container has Linux GCC 14.2.0 and clang, but no x86_64-w64-mingw32-gcc, MSYS2 UCRT64, Windows SDK or Wine. A direct GitHub raw download was also blocked by DNS resolution. Therefore the fixed Windows target has not been recompiled or run here.
- Static source checks passed, but they do not replace the requested UCRT64 build. No recovery build PASS is claimed; tests/compile.log and tests/debug.log were not modified.

## Next validation

Run bash scripts/build.sh recover from the MSYS2 UCRT64 project terminal. The compile-time discarded-qualifier diagnostic should no longer occur; inspect any subsequent diagnostics rather than assuming the full target passes. Confirm that report.txt contains nonzero valid complete-ring and complete-column summaries before relying on the generated POM values.