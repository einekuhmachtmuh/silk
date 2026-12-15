# Porting notes

## Body, abdomen and navel

The original `silk.html` does not represent the lower torso as one stretched pelvic tube. Its upper abdomen is a separate chart built by `abdomenChart()` and `abdomenAzimuth()`, with 168 columns and 100 rows. It starts at `lowerAbdomenY=4.004`, concentrates vertical samples around `navelHeight=4.187`, and ends at `torsoMeshTop=4.395`.

The native body now has a corresponding 168 × 100 abdomen chart. Its point function ports the source abdominal plane, rectus/midline/oblique landmarks, navel hollow, upper hood and lower fold. A per-vertex detail channel enables the solid pixel shader's navel shading only on this chart. The pelvic yoke now stops at the abdomen's lower boundary instead of extending over and replacing the abdomen.

This is a geometry and analytic-shading recreation, not a port of the complete source skin material stack, photo/edge textures or full skin-lighting functions. Visual parity still needs a real-device comparison.

## Pelvic skin, fitted brief and hosiery layering

The source has a separate 16 × 50 `pelvicSaddle` skin chart that closes the bifurcation between the two body-leg charts. This is a body-skin surface, not a hosiery particle chart. The native body appends the skin saddle to its existing body mesh, reusing the body vertex/index buffers and solid draw call.

The source `modalBriefs` is a separate opaque garment mesh: two fitted hip panels, transverse joins across the skin saddle, a curved underside/gusset, a waist binding and two leg-opening bindings. It samples the same posed-neutral body triangles as the skin and uses the source brief-waist/cut-height relationship. Native geometry stores it as a static `SilkMesh briefs`; the solid shader selects its procedural knit shading through the per-vertex detail channel. It is drawn after skin and before the skirt and translucent hosiery. No brief particles or per-frame CPU/GPU simulation are introduced.

The two native leg-skin charts now use the same per-column `courseHeight` mapping as the source `createLeg()` and omit the same medial grid cells from `saddleStartRow` onward. This is required because the brief surface sampler inverts `courseHeight` and interpolates those very body-chart triangles; an unwarped/full-grid skin chart does not represent the coordinate system or boundary assumed by the brief sampler. Regression tests compare both charts' emitted index streams with the source culling rule and check that their saddle-edge vertices coincide with the pelvic-saddle endpoints.

The skirt collision-envelope liner now measures both hosiery and brief triangles, matching the source `dressHull` input set. CPU picking also treats the brief as an opaque blocker. This is garment/body fitting and skirt support, not bidirectional brief-to-hosiery cloth simulation.

The source's dynamic 192-bin `edgeTexture` / `hemLight` contact shadow is mirrored by a 192 × 1 RGBA8 texture. Its pixels are rebuilt from the skirt's first (hem) row only when the skirt simulation marks the mesh dirty, then uploaded with one `UpdateSubresource`; the solid shader samples it for body, pelvic saddle and brief shading. The source's spatial neighbourhood area-weighted seam-normal averaging is also ported with a bounded 3D cell hash, preserving its 0.054-unit neighbourhood, area-weighted face normals and spatial blend window. Real-device visual registration still requires a D3D11 comparison.

## Fitted hosiery geometry

The original hosiery is not a pair of free cylindrical tubes. Its two 128 × 140 leg charts are cut using the periodic U-shaped leg-opening curve (`legOpening` / `cutHeight`). A course offset aligns chart rows with the opening. The upper rise transitions onto pelvic sections. Each leg chart reserves unused grid cells for eight successive bands that extend its U-shaped inner boundary toward the centreline; the two sets of bands meet to form the continuous rise without a third hosiery chart.

The native port now follows that source topology: it reuses the two leg charts' reserved vertices, builds the same eight rise bands per side, reproduces the source station-to-band position and UV interpolation, and applies the source side-dependent triangle winding. The 16 × 50 pelvic saddle remains only in the opaque body-skin mesh. Incident-face lists are retained for shared seam nodes and every referenced vertex above `SILK_STOCKING_FACE_NORMAL_MINIMUM_HEIGHT`; these receive area-weighted triangle normals so the cropped upper chart boundary and non-rectangular rise bands do not sample zero-filled grid neighbours. Lower, regular leg-chart vertices retain the cheaper rectangular-grid finite-difference path. The body and tights share the source arch, anterior inguinal and posterior seat fairing.

The native implementation now builds a shared stitch-node graph, adjacency and face records for the rise and uploads these structures for GPU use. Ordinary lower-leg patches also run a three-sweep, per-particle GPU gather for the source's five face-interior samples. Face-contact displacement is attenuated by the same smooth patch weight used by the drag, preventing a low-weight boundary particle from receiving the full correction applied near the patch centre. Windows UCRT64 CI compiles this shader and passes synthetic WARP regressions for rise adjacency and ordinary leg-patch face contact, including the boundary-falloff case. This remains a race-free Jacobi approximation rather than the browser's in-place serial mutation; it is not continuous collision detection and still needs quantitative and visual comparison on a physical GPU. The source's complete rise UV mapping, all seam-normal averaging cases, every arch/posterior fairing sample and the remaining contact pipeline still differ.

## Drag selection and local patch physics

The original browser uses a raycaster to find the nearest visible cloth triangle. `beginGrab()` converts the hit point to local coordinates, builds `legPatch()` around the contact UV, and drives only nearby nodes. The source patch uses a circumferential reach of `min(0.68, 2.6 × local radius)`, a vertical scale of 0.73 model units, and node weights `(1-d)^2.35`. Its four-neighbour coupling is constrained to that patch.

The native renderer ray-tests the stocking index triangles and uses the nearest hit triangle's dominant barycentric vertex as a GPU patch anchor. The compute shader reconstructs a source-sized patch from its chart coordinates. It applies the source held spring/damping (760 / 34), local neighbour coupling (70), and release recovery (spring 245 / damping 12.55), corresponding to the source's default elastic value 65. A rest-surface tangent constraint prevents the sheet from crossing into the body. Idle particles remain on the fitted rest geometry. GPU simulation dispatch is now driven by a fixed 1/90-second accumulator; each simulation tick retains the existing pair of 1/180-second compute substeps. This makes the sampling cadence independent of display FPS, but it is not proof of numerical equivalence with the browser's CPU integrator.

There are still differences from the browser: the native anchor is the hit triangle's dominant vertex rather than the full barycentric point; CPU picking intersects the rest-pose particle positions because no per-frame GPU readback is used. The new ordinary-leg face pass only covers the five discrete samples of active contact quads; it does not recreate serial mutation and does not guarantee that all triangle-interior points remain outside the peer leg. Rise/stitch patches deliberately skip this face pass. The separate contact-skin correction and the remaining collision/strain/reflex pipeline are not ported. Tear integrity, repair and frayed-yarn workflows are intentionally excluded by project requirements. Thus this is a local-patch port, not a claim of exact interaction parity.

## Original stocking yarn model

The source shader uses analytic knit patterns, footprint filtering, filament loops, slub noise and wale bands. It derives fibre retention from extension and coverage from viewing angle and denier. Yarn direction drives elongated softbox and silk highlights; grazing transmission and edge/rim terms contribute to the dark nylon appearance.

The native HLSL ports the core black 120D path: knit/loop/slub/wale signals, derivative-aware filtering, denier-dependent density, extension-dependent fibre retention, wale/course-oriented highlights, grazing transmission and edge/rim lighting.

Still missing are the original integrity/tear mask, frayed yarn lips, patterned yarn map path, projected yarn shadow map, exact CPU-side strain calculation and full hem/contact texture response.

## Build and runtime deployment

The project uses a hand-written Makefile; CMake is not required. `scripts/build.sh` enforces MSYS2 UCRT64 and invokes `make`. The Makefile compiles C using `-O3 -Wall -Wextra -Werror`, statically links GCC support runtime where available, generates per-translation-unit `.d` dependency files, audits PE DLL imports and packages the executable with its shader and texture directories. The three source skin maps are now ordinary files under `textures/`: `skin_dermis.jpg` (768 × 768, 227,261 bytes), `skin_grain.png` (192 × 192, 76,101 bytes) and `skin_photo.png` (256 × 512, 33,513 bytes). `resources.c` opens them with WIC's filename decoder and retains the existing RGBA conversion, vertical flip, D3D11 upload and mip-generation path; startup no longer Base64-decodes or allocates an intermediate encoded-image buffer. The archived `src/resource.h` and the disabled `silk_base64_decode` implementation remain only as a manual rollback source and are not included by the runtime build. The resource test runs from `build/` against the staged texture directory, exactly like the executable-adjacent deployment layout. Shader validation likewise runs against `build/shader`.

The Windows UCRT64 CI validates C compilation/linking, shader bytecode compilation and absence of MinGW/MSYS2 runtime DLL imports. It does not establish visual parity or device creation on a physical GPU. The app still needs Windows system DLLs and a compatible FL 11_1 graphics driver.

## Feature level

The renderer explicitly requests `D3D_FEATURE_LEVEL_11_1` and rejects fallback to 11_0.


## Native code organization

The scene orchestration and ownership path is isolated in `scene.c`; procedural anatomical, hosiery and skirt-form geometry remains in `geometry.c` because these analytic surfaces share a large set of private profile, coordinate and fairing helpers. CPU ray tests and drag-coordinate conversion are isolated in `renderer_pick.c`. D3D11 device/resource lifetime and initialization are in `renderer.c`; per-frame compute dispatch and draw submission are in `renderer_draw.c`. Win32 window/input handling is in `win32_app.c`, while `main.c` owns the application entry point and frame loop.

Shared CPU types, renderer types and module APIs are separated into `silk_types.h`, `renderer.h`, `geometry.h`, `stitch.h`, `skirt.h`, `jobs.h`, `wool.h` and `resources.h`. `renderer_internal.h` keeps the small cross-file renderer helpers private to the two renderer translation units. `app.h` declares the Win32 application state and window API; it is deliberately not included by the low-level `silk.h` umbrella.

This partition follows state ownership and dependency direction rather than arbitrary line counts. The skirt solver and its output-mesh update still share substantial private state and ordering constraints, so they remain in one translation unit until a verified private interface can be extracted without changing the simulation.
