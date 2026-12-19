# Work report: pose-travel domain regression correction (2026-12-20)

## 1. Root cause
- The first failure occurred because silk_geometry_sample_leg_pose_travel accepted y=-0.01. The generic curve sampler intentionally clamps out-of-range heights to a curve endpoint; the pose-travel internal sampler had not applied the leg chart's own domain boundary.
- SILK_TEST_CHECK returns immediately when an assertion fails. The later silk_test_body_pose / scene-owner failure was therefore a cascade from the first assertion, not a separately established body-pose transaction defect.

## 2. Changes
- src/geometry.c: added a closed-domain check against the leg curve's first and last landmarks in the shared pose-travel sampler. The generic curve sampler and the valid in-domain pose formula are unchanged.
- tests/math_test.c: added an upper-bound rejection case and nonzero output sentinels for both lower/upper invalid samples; all three output components must remain unchanged.
- docs/IMPLEMENT_DETAIL.md, docs/IMPLEMENT_PLAN.md and docs/SILK_REF.md: documented the pose-travel closed-domain contract. docs/WORK_STATUS.md: recorded root cause, recursive impact review and validation limits.

## 3. Impact review
- The public query, body-pose geometry-row sampling and 257-row radial-collider construction share the internal sampler. Their valid height range remains 0…3.92 model units.
- No changes to generic curve endpoint clamping, pose amount/response, body-pose transaction, radial samples/bounds, stocking solver, patch/stitch graph, skirt, renderer, HLSL, camera or Win32 input.
- Invalid queries return before writing center/result outputs.

## 4. HOSIERY appearance status
The branch already contains an initial black 120D material heuristic, procedural knit/loop/slub/wale detail, rest-wale tangent and rise-chart inputs, softbox/silk/rim reflections, hem/seat contact shading, transparent draw state, two-sided per-leg passes and far/near sorting.

The following are separately staged skin assets, not hosiery pattern tiles:
- textures/skin_photo.png (256×512)
- textures/skin_grain.png (192×192)
- textures/skin_dermis.jpg (768×768)

Still outstanding: per-leg 1024×1024 intact-yarn color/depth targets and caster pass; skin-side weighted 3×3 PCF; WIC loading and skin-map sampling; backbuffer sRGB/output color-space verification; then target visual calibration. The existing 192×1 edge map is a skirt-hem contact map, not a yarn-shadow map. The no-tear requirement means damage, holes, integrity UI and fray paths must not be added.

## 5. Validation limits
- GitHub source/document updates succeeded. This environment could not run scripts/build.sh, MSYS2 UCRT64 Debug/Release builds, make test, shader checker, PE import audit or Windows D3D11.1 runtime. The newly added regression has not been executed; no PASS is claimed.
- tests/compile.log and tests/debug.log remain unmodified historical user-provided baselines and do not validate this revision.
- No hardware screenshot was requested or produced.

## 6. Next implementation gate
First execute make test and target Debug/Release builds on the project's MSYS2 UCRT64 environment. Once this fix is verified, implement the no-tear yarn-shadow target/caster and skin-side PCF as a small source slice; then implement WIC loading of the independent skin maps and verify the output color-space contract. Filter any foundation reference through this branch's resource ownership, C/HLSL ABI, no-tear and renderer-lifecycle requirements.