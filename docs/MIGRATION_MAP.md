# D3D11 stable → D3D12 migration map

更新日期：2026-12-26  
Target branch：native-d3d12-rtx4060-dev  
Source branch：native-d3d11-stable-0.0  
Source commit audited：cb28dc3794276cbf51f3bd3097770eae7a1afab1  
Source tree：32361aa8251e7d68b3bc4cc769d7b7a3b80a6978  
Canonical HTML blob：3d303ec2fd11c47990f9ad715b72a2d09ec246ec

## 1. Evidence and authority

- Behavioral authority: canonical silk.html blob. Project-specific overrides in docs/WORK_PROMPT.txt take precedence over HTML options explicitly removed or changed by the project.
- Implementation／test baseline: native-d3d11-stable-0.0. Its source and logs reduce rediscovery, but D3D11 behavior must still be checked against HTML and overrides.
- D3D12 implementation truth: only source, build results, runtime logs and captures on native-d3d12-rtx4060-dev establish target progress. A D3D11 test pass is never a D3D12 pass.
- Historical warning: native-d3d11-foundation is a different branch. Its stitch.c, renderer_draw.c, cloth_cs.hlsl and findings must not be assumed to exist in stable.

Track progress with separate states:

| State | Meaning |
|---|---|
| SOURCE_AUDITED | Active stable implementation, callers, tests and ownership inspected. |
| CPU_PORTED | Target C11 equivalent exists; no correctness claim yet. |
| NUMERIC_PASS | Fixed fixtures／per-step states match documented tolerances. |
| D3D12_RUNTIME_PASS | Target executable ran on required hardware／API and relevant path completed. |
| VISUAL_PASS | Fixed camera／lighting／resolution image comparison accepted. |
| PERF_ACCEPTED | Same workload measured before／after; total application performance improved without regression. |

## 2. Target branch inventory (audited 2026-12-26)

Target Makefile currently compiles src/debug.c, src/main.c, src/renderer.c and src/geometry.c. Renderer creates NVIDIA D3D12 device／queue／swapchain／RTV／fence and presents a clear-only frame. Geometry contains scalar evaluators and target tests, not a full scene.

| Area | Target state |
|---|---|
| Build/package | scripts/build.sh is the supported entry; UCRT64 Release／Debug CI records exist. |
| Geometry | Profile／pelvis／thigh、periodic cut-height 與 saddle/course mapping scalar APIs；270 function-oracle／invalid-input checks 已通過 Windows UCRT64 workflow #842。No complete mesh or scene. |
| Renderer | D3D12 bootstrap and clear／Present only; no graphics PSO, scene draw, shader loading, texture upload or simulation. |
| Other runtime systems | No target scene, camera, Picking, stocking, skirt, body pose, jobs, resource loader, wool generator or pointer interaction layer yet. |
| HLSL | No target shaders/ source at this audit. |
| tests/debug.log | Present; RTX 4060 Laptop／FL 12_2／SM 6.5 logged. `frame_loop_wall` includes resize-if-any plus renderer draw; `renderer_draw_wall` includes fence wait, command recording／submission, clear, Present and queue Signal. Both are clear-only bootstrap host QPC, not GPU timestamps or scene timings. |
| tests/compile.log | Absent on target branch. |

## 3. Active source module map

All links below refer to the audited stable branch.

| Responsibility | Stable source | Migration note |
|---|---|---|
| Entry／fixed-step scheduler | [main.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/main.c), [app.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/app.h) | Preserve 1/90 s accumulator and §4 order. |
| Shared scalar math／profiles | [math.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/math.c), [profile.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/profile.c) | Port pure functions and exact input domains first. |
| Geometry／topology／rise graph | [geometry.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/geometry.c), [geometry.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/geometry.h) | Rise representative graph／CSR is here; no stable stitch.c. |
| Scene construction／validation | [scene.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/scene.c), [scene.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/scene.h) | Preserve temporary aggregate, validation, ownership transfer and borrowed pointer rebase. |
| Stocking／rise patch／drag／CPU solver／contact／strain | [stocking.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/stocking.c), [stocking.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/stocking.h) | Primary CPU sim reference; patch BFS is here. |
| Skirt hull／contact／Verlet／ordered PBD／render map | [skirt.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/skirt.c), [skirt.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/skirt.h) | CPU fixed-step solver and derived render geometry. |
| Body pose／reflex | [body_pose.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/body_pose.c) | Load-driven reflex and geometry／collider updates exist. |
| Camera／Picking | [camera.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/camera.c), [renderer_pick.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/renderer_pick.c) | Camera-basis pan and CPU triangle picking exist; audit live/rest geometry semantics. |
| Win32 pointer／input | [pointer_state.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/pointer_state.h), [win32_app.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/win32_app.c) | Preserve capture ownership, cancellation, focus, resize and wheel behavior; apply project RMB override. |
| Renderer／material／yarn shadow | [renderer.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/renderer.c), [renderer.h](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/renderer.h) | Use behavior/resource inventory, not D3D11 context/binding calls. Separate 1024×1024 per-leg yarn depth／coverage targets exist. |
| Image resources／procedural wool | [resources.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/resources.c), [wool.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/wool.c) | WIC decode and deterministic 512×512 RGBA8 wool generation. |
| CPU jobs／diagnostics | [jobs.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/jobs.c), [debug.c](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/src/debug.c) | Preserve completion/failure barrier; separate host QPC from GPU timestamp semantics. |

## 4. Verified dependency order

### 4.1 Scene construction

Audited stable silk_scene_build_geometry() order:

1. silk_profile_initialize
2. silk_geometry_prepare_arch_offsets
3. silk_geometry_prepare_tights_course_map
4. silk_geometry_build_torso_geometry
5. Build left/right leg-skin and stocking charts into disjoint outputs.
6. silk_geometry_build_rise_stitch_graph and rise-stitch normal/copy update after both charts exist.
7. Pelvic saddle and opaque briefs.
8. Skirt collision hull derived from briefs and both stocking charts.
9. Skirt rest geometry and simulation initialization.
10. Leg colliders.
11. Validate temporary scene, transfer ownership, rebase skirt simulation's borrowed rest-geometry pointer to its final owner, validate again.

Before ownership transfer, failures destroy only the temporary aggregate. After transfer, all borrowed pointers must reference the final aggregate.

### 4.2 Fixed-step update

Audited stable silk_main_fixed_substep() order:

1. Clear transient skirt collision contact.
2. Advance body swing using current drag／tension.
3. If a regular stocking patch or rise patch is active, run CPU stocking step; its path includes patch integration, collision correction and qualifying moved-node contact deposit into the same skirt hull.
4. Run skirt CPU step with the just-updated hull, stocking pull and skirt drag.
5. When release settling finishes and the stocking patch is destroyed, clear interaction state.

The actual source APIs are silk_stocking_step_cpu_reference() and silk_skirt_step_cpu_reference_with_drag(). Preserve the same-substep producer／consumer relationship.

### 4.3 Differences from older foundation notes

- Stable silk_geometry_sample_tights_support() uses angular ±0.002 and vertical ±0.001.
- Stable silk_stocking_update_leg_strain() measures tangent-frame area ratio and axial ratios; do not substitute the older foundation shader's max(stretch-u, stretch-v).
- Stable body_pose.c contains load/reflex; camera.c uses right/up basis pan.
- Stable renderer creates separate 1024×1024 yarn coverage/depth targets for both hosiery legs.
- Stable has no cloth compute HLSL; stocking/skirt solvers are CPU reference paths.
- Rise graph is in geometry.c; patch BFS is in stocking.c; no stable stitch.c.

## 5. Shader and build baseline

Stable has six HLSL files: solid.hlsl, skin.hlsl, hosiery.hlsl, hosiery_shadow.hlsl, briefs.hlsl and skirt.hlsl. Makefile compiles VS／PS Shader Model 5.0 to .cso via D3DCompile; outputs are DXBC, not DXIL. Rebuild those HLSL sources with build-time DXC for D3D12. A compute solver shader would be new D3D12 work and must be tested against the CPU reference.

The stable Makefile entry families are listed in docs/IMPLEMENT_PLAN.md §5. There is no active stable CS source.

## 6. Stable test and log baseline

Stable tests/compile.log records:
- math_test: 3,388,966 assertions, including profile／geometry／skirt checks and 113 fixed-step serial／parallel stocking-to-skirt trajectory matches.
- jobs_test: parallel range, serial fallback and failure barrier.
- wool_test: deterministic 512×512 RGBA8 tile; 26,165 raised-fibre pixels and green-channel range [72,229].
- win32_input_test: 17/17 capture／focus／cancel／resize／wheel checks. WM_ACTIVATEAPP(FALSE) is message-injected, not a physical Alt+Tab test.
- Shader checker compiles active VS／PS entries to SM5 DXBC .cso.

Stable tests/debug.log records D3D11 FL11_1 startup, worker pool and scene initialization, material／texture loading, per-leg yarn-shadow resources and drag／release sessions. These are D3D11-only evidence.

## 7. Test migration matrix

| Stable evidence | Target action | D3D12 acceptance |
|---|---|---|
| Target Phase 1 geometry | `src/geometry.c`／`src/geometry.h` and `tests/geometry_curve_test.c`; includes saddleFloor／courseOffset／courseHeight／courseAtHeight. | Windows UCRT64 workflow #842 reports 270 checks passed; does not validate mesh／scene／D3D12 draw. |
| tests/math_test.c | Retain deterministic oracles and trajectory comparisons. | Assertions plus per-step numeric diffs and documented tolerance. |
| tests/jobs_test.c | Port range/fallback/failure-barrier tests if CPU pool remains. | Deterministic completion; no race/deadlock. |
| tests/wool_test.c | Retain deterministic procedural texture oracle. | Pixel/hash equality or explicit justified conversion delta. |
| tests/win32_input_test.c | Reuse event scenarios for target pointer/window layer. | Capture/cancel/focus/resize/wheel scenarios pass on Windows. |
| shader checker | Replace D3DCompile/DXBC with DXC + DXIL validation/reflection/ABI checks. | All target entry/profile/layout validated. |
| tests/html_test/* | Recover repeatable browser/viewport capture and diff harness. | Reproducible HTML reference assets with ROI tolerances. |
| compile.log／debug.log | Keep as stable branch evidence only. | Never count as D3D12 CI/runtime pass. |

## 8. Per-slice workflow

Before implementation:
1. Read WORK_PROMPT, this map and WORK_STATUS; verify branch HEAD.
2. Read full stable source function(s), headers, every caller and cleanup/ownership path touched.
3. Read only the relevant canonical HTML range; expand to the call chain only when mapping is uncertain.
4. Record input domain, invariants, array layout/stride, units, coordinate space, update order and failure behavior.
5. Reuse matching stable fixtures; add HTML oracle cases only where missing.
6. Implement the smallest vertical slice with tests, then compile/test before advancing.

After implementation:
1. Recursively inspect callers, aggregate ownership, pointer rebasing, resource transitions/fence lifetime, shader ABI, package paths and failure cleanup.
2. Run bash scripts/build.sh test and the narrowest target test; validate Release/Debug packages.
3. Track SOURCE_AUDITED／CPU_PORTED／NUMERIC_PASS／D3D12_RUNTIME_PASS／VISUAL_PASS／PERF_ACCEPTED separately.
4. Update WORK_STATUS with exact commit, tests and next unit; rewrite LAST_WORK_REPORT at session end.

## 9. Source links

- [Source branch](https://github.com/einekuhmachtmuh/silk/tree/native-d3d11-stable-0.0)
- [Canonical HTML](https://github.com/einekuhmachtmuh/silk/blob/native-d3d11-stable-0.0/silk.html)
- [Target branch](https://github.com/einekuhmachtmuh/silk/tree/native-d3d12-rtx4060-dev)
- [Target WORK_PROMPT](https://github.com/einekuhmachtmuh/silk/blob/native-d3d12-rtx4060-dev/docs/WORK_PROMPT.txt)
