# Last Work Report — CPU hosiery garment-recovery prototype

Date: 2026-12-22  
Branch: native-d3d11-dev  
Status: source implementation committed; target build and visual calibration not verified

## Result

Added a standalone C CPU diagnostic at `tests/regarment.c`, a Makefile target that builds `tests/regarment.exe`, and an isolated `scripts/build.sh recover` entry. Updated `docs/GARMENT_RECOVER.md`, `docs/HOSIERY_PHYSICS_ROADMAP.md`, `docs/WORK_STATUS.md`, and `docs/WORK_LOG.md`.

The source is committed, but `tests/regarment.exe` has **not** been compiled or generated in this environment. The requested product image was not retrievable, so no parameter tuning against that image and no visual-match claim were made.

## Implementation

### Source geometry and ownership

- The CLI calls the existing profile, arch-offset, course-map, stocking-mesh and rise-stitch-graph builders.
- It owns its two source-generated `SilkStockingMesh` instances, rise graph, per-triangle diagnostics, edge constraints and atlas arrays.
- It does not implement another body/profile evaluator, mutate the source geometry, change mesh topology, alter source UVs or triangle winding, or write into the production scene/renderer.
- It does not depend on `intrinsic_rest_v1.bin`, because the existing P2 intrinsic bake remains blocked by the previously identified rise-bridge support degeneracy.

### Inverse metric and POM

For each source triangle, the program computes the UV differential and support-surface metric:

`g_uu = P_u · P_u`, `g_uv = P_u · P_v`, `g_vv = P_v · P_v`.

It then applies the zone stretch priors:

`g0_uu = g_uu / lambda_u²`  
`g0_uv = g_uv / (lambda_u lambda_v)`  
`g0_vv = g_vv / lambda_v²`.

The off-diagonal term is retained, so the rest metric does not silently discard in-plane shear geometry. The program records source vertex indices, UV/body/rest determinants, support area/quality/edge lengths, zone bracket and lambda values, plus rise-bridge band/station/triangle context.

Non-positive body metrics and rest metrics below the existing `1e-18` determinant guard are invalid. A relative determinant below `1e-10` is recorded as an ill-conditioning warning, not used to relabel a positive-definite element as invalid. Invalid triangles are retained in diagnostics; the program does not repair, delete, reorder or reorient them.

POM is calculated segment-by-segment in source model units. Only complete 128-segment U rings contribute to the circumference summary, and only complete 113-segment V columns contribute to the axial summary. This avoids presenting partial/reserved chart paths as complete measurements.

### 2D atlas

The first atlas is deliberately provisional:

- Row and column lengths initialize a rectangular 2D layout.
- Shared triangle edges provide local rest-length constraints.
- Relaxation uses weight 0.35; default iteration count is 80, configurable from 0 to 500.
- The endpoint correction direction was corrected: for a longer target edge, its endpoints move apart; for a shorter target edge, they move together.
- Atlas inversion is checked relative to the source UV winding.
- The preset algorithm identifier is now `regarment-cpu-atlas-v3`. Unevaluated triangle metric fields are initialized to NaN, and computed body-metric components/determinants remain available even when the positive-definiteness guard fails.

The solver is not a globally convergent isometric unfolding, does not guarantee an undistorted flat pattern, and does not compute a free-hanging 3D garment or worn-equilibrium dressing solve. The residual and inversion outputs are diagnostics, not proof of convergence.

### CLI and generated outputs

Arguments:

- `--out DIRECTORY`
- `--axis-swap`
- `--iterations 0..500`
- repeatable `--set-zone NAME:COURSE:WALE`
- `--help`

The six course/wale parameter pairs remain `VISUAL_PRIOR` values. Outputs, when run, are written under `build/regarment/` by default:

- `report.txt`, `preset.csv`
- `pom.csv`, `axial_pom.csv`, `metrics.csv`
- `worn_front.svg`
- `rest_atlas_left.svg`, `rest_atlas_right.svg`

The SVGs are source-support/front-projection and provisional 2D atlas diagnostics. The CLI does not read the target product image and has no automatic image fitting or parameter optimizer.

## Materials-mechanics review

The literature supports direction-specific and structural treatment of knitted textiles, but it does not determine the constitutive coefficients of this specific 120D product.

- Jovanović, Penava and Vrljičak (2022) tested wale/course tensile and cyclic loading of elastane-containing knitted fabrics. Their results support direction-aware loading/unloading diagnostics; they report no identifiable elastane-percentage effect on hysteresis index for the elastane fabrics studied. DOI: https://doi.org/10.3390/ma15196512
- Tekerek et al. (2020; first published 2019) experimentally examined the nonlinear, anisotropic and multiscale mechanical behaviour of knitted textiles in principal directions. DOI: https://doi.org/10.1002/mdp2.106
- Umar, Hussain and Maqsood (2016; first published online 2015) studied polyamide/elastane knitted fabrics for compression sportswear. It is a closer material-family reference, but not the same verified product or construction. DOI: https://doi.org/10.1080/00405000.2015.1100805
- du Pasquier et al. (2026) describe a multilevel mechanical modelling and computational-design framework for weft-knitted fabrics. DOI: https://doi.org/10.1016/j.eml.2025.102423
- ISO 20932-1:2018 is documented as a fabric strip-test starting point; a uniaxial strip test does not replace biaxial, in-plane shear or bending characterization. https://www.iso.org/standard/69489.html

No literature modulus, force curve, friction coefficient, bending constant, density or hysteresis parameter was copied into the preset. Nominal 120D is retained as yarn linear density only (120 g / 9000 m = 1.3333333e-5 kg/m). The legacy application setting `elastic=65` is not reinterpreted as Young's modulus, elastane percentage or a constitutive coefficient.

## Build integration and recursive impact review

- Added `recover` to Makefile; it builds `tests/regarment.exe` with the existing C11 / `-Wall -Wextra -Werror` test flags and runs it into `build/regarment/`.
- Added `recover` to `scripts/build.sh`. It preserves the existing MSYS2 UCRT64 / MinGW target checks and only invokes the isolated recovery build/run. It is not inserted into the ordinary `all`, `test`, `package` or `verify` dependency graph.
- Both `make clean` and `scripts/build.sh clean` remove `tests/regarment.exe`.
- No changes were made to production geometry source, body/profile/scene ownership, mesh positions/UVs/indices/winding/normals, hosiery solver, HLSL/CSO, renderer ABI, D3D resources, camera, Win32 pointer dispatch, hosiery drag, skirt drag or runtime startup.
- Preset hashing is field-based and includes algorithm identity; it does not hash struct padding or string pointer values.
- Static read-back verified that the triangle metrics CSV header contains 34 columns and the corresponding format string contains 34 conversion specifiers.

## Validation boundary

The following checks were **not** performed:

- No compile or link of `tests/regarment.exe`.
- No execution of the CLI; therefore no actual CSV/SVG outputs, POM values, atlas residuals or invalid-element counts are available.
- No Windows/MSYS2 UCRT64 build, regression suite, D3D11 runtime or screenshot comparison.
- No calibration against the requested Shopify PNG; the URL could not be retrieved through the available web/download path.
- No changes to `tests/compile.log` or `tests/debug.log`; historical entries do not validate this new source.

The current environment is Linux x86_64 with native GCC 14.2.0, but lacks `x86_64-w64-mingw32-gcc`, MSYS2 UCRT64 and the Windows/D3D11 toolchain. A GitHub clone also failed because the container could not resolve `github.com`. These constraints prevent a valid target build. No PASS is claimed.

## Commit references

- New/updated source: `tests/regarment.c`, latest source commit `781f806487a18c73dfd082f67a0ca736d25f7216`.
- Build integration: Makefile recover target; `scripts/build.sh recover` and clean handling.
- Design/physics documents: `GARMENT_RECOVER.md`, `HOSIERY_PHYSICS_ROADMAP.md`.
- State/log/report documents: `WORK_STATUS.md`, `WORK_LOG.md`, this report.

Next acceptance gate: execute `bash scripts/build.sh recover` on the project's MSYS2 UCRT64 host, review the generated per-triangle diagnostics and SVGs, and only then begin reference-image-driven parameter iterations. If the reference PNG remains unavailable, obtain an accessible local copy first; do not tune against unrelated imagery.
