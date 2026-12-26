# Work Report

## 2026-12-26 — Add `ref/` hosiery research and real-photo reference rule

- Branch: `native-armv8-dev`
- Documentation commit: `27d7bb950a9cbd24adb67a7300244a242482cd84`
- Scope: make the repository's `ref/` papers and real hosiery photographs an explicitly available reference source throughout development, especially for improving rendering realism, while defining evidence and calibration limits.

## Requested context and evidence reviewed

- Read the current `docs/WORK_PROMPT.txt`, `docs/LAST_WORK_REPORT.md`, `docs/android/WORK_STATUS.md`, `tests/compile.log` and `tests/debug.log`.
- Read `docs/android/DOCS_MIGRATION.md` to identify authoritative Android-branch document locations.
- Reviewed `docs/android/IMPLEMENT_PLAN.md`, `docs/android/HOSIERY_DENIER_AND_RENDERING.md` and `docs/android/HOSIERY_PHYSICS_ROADMAP.md` to place the new rule in the existing document hierarchy.
- Read the Git tree for `native-armv8-dev` and verified the current `ref/` inventory:
  - `ref/morooka1999.pdf`
  - `ref/FZKcu4DaMAg3ag6_M.png`
  - `ref/ashy_black_tights.jpg`

The tree confirms one PDF, one PNG and one JPG. The PDF pages and image contents were not inspected in this documentation task; their classification follows the user's stated meaning of the `ref/` directory. No claims are made about specific paper findings or photo calibration metadata.

## Changed files

- `docs/WORK_PROMPT.txt`: define `ref/` as an always-available hosiery reference collection; allow relevant use at any development stage; require provenance/page/figure recording; prohibit transferring sample-specific paper coefficients without checking conditions; restrict uncontrolled photos to qualitative appearance references; preserve originals and do not automatically package them as runtime assets.
- `docs/android/IMPLEMENT_PLAN.md`: include the reference collection in the optical/appearance acceptance context.
- `docs/android/HOSIERY_DENIER_AND_RENDERING.md`: add the operational rules for using research papers and real photos during rendering/material work.
- `docs/android/HOSIERY_PHYSICS_ROADMAP.md`: index the shared reference collection and distinguish literature from project-specific physical measurements.
- `docs/android/WORK_STATUS.md`: add this task and its verification boundary.
- `docs/LAST_WORK_REPORT.md`: replace the prior report with the current task report.

The same-named root-level relocation notices were not changed; `docs/android/DOCS_MIGRATION.md` identifies the Android copies as authoritative. The files inside `ref/` were not altered.

## Rule semantics

The new rule makes `ref/` available whenever a task concerns hosiery mechanics/materials/knit structure, optical appearance, shader/rendering realism, visual comparison or acceptance. It distinguishes:

- Research papers: cite exact bibliographic metadata and the pages/figures used; check sample construction, method and experimental conditions; do not treat literature values from another sample as calibrated project parameters.
- Real photos: use for qualitative color, texture, yarn direction, highlight distribution and scale comparisons. Without traceable camera, scale, light, exposure, sample and stretch information, do not infer quantitative physical properties or calibrated BRDF/BTDF parameters from a photograph alone.

## Recursive impact review

- This is a documentation-only rule. It changes how research is discovered, interpreted and recorded; it does not alter implementation behavior or the project runtime.
- Checked consistency between the core work prompt, implementation plan, physics roadmap and rendering guide. The rule is discoverable from the work prompt and elaborated in the domain rendering document.
- No source code, shader, C/GPU ABI, runtime asset, Android.mk, build script, simulation, input, renderer resource owner, APK packaging or test source changed.
- Existing `tests/compile.log` and `tests/debug.log` remain untouched.

## Verification and limitations

- GitHub read-back/tree inspection confirms the branch contains the expected reference directory entries and that all four policy-bearing documents were updated in the documentation commit.
- The referenced PDF and raster image contents were not opened or validated for authorship, publication details, subject matter, image origin or calibration metadata. Such checks must be performed when a future task actually relies on a particular reference.
- No build, shader compiler, SPIR-V validation, automated test, APK packaging, installation or Android device test was executed or required for this documentation-only change. No source/build/runtime PASS is claimed.
