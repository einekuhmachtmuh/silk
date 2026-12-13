# Porting notes

## Body, abdomen and navel

The original `silk.html` does not represent the lower torso as one stretched pelvic tube. Its upper abdomen is a separate chart built by `abdomenChart()` and `abdomenAzimuth()`, with 168 columns and 100 rows. It starts at `lowerAbdomenY=4.004`, concentrates vertical samples around `navelHeight=4.187`, and ends at `torsoMeshTop=4.395`.

The native body now has a corresponding 168 × 100 abdomen chart. Its point function ports the source abdominal plane, rectus/midline/oblique landmarks, navel hollow, upper hood and lower fold. A per-vertex detail channel enables the solid pixel shader's navel shading only on this chart. The pelvic yoke now stops at the abdomen's lower boundary instead of extending over and replacing the abdomen.

This is a geometry and analytic-shading recreation, not a port of the complete source skin material stack, photo/edge textures or full skin-lighting functions. Visual parity still needs a real-device comparison.

## Fitted hosiery geometry

The original hosiery is not a pair of free cylindrical tubes. Its two 128 × 140 leg charts are cut using the periodic U-shaped leg-opening curve (`legOpening` / `cutHeight`). A course offset aligns chart rows with the opening. The upper rise transitions onto pelvic sections. A separate transverse saddle surface joins the two chart boundaries.

The native port implements the source-style opening curve, per-course offset, fitted surface support and a separate 16 × 50 saddle strip. It also follows the source's reversed triangle winding for the saddle and side-dependent tights support normals. The body and tights share the source arch, anterior inguinal and posterior seat fairing.

The saddle remains a native reconstruction. It does not yet reproduce the complete shared-stitch graph, all rise UV mapping, full seam-normal averaging, every arch/posterior fairing sample or the complete source contact pipeline.

## Drag selection and local patch physics

The original browser uses a raycaster to find the nearest visible cloth triangle. `beginGrab()` converts the hit point to local coordinates, builds `legPatch()` around the contact UV, and drives only nearby nodes. The source patch uses a circumferential reach of `min(0.68, 2.6 × local radius)`, a vertical scale of 0.73 model units, and node weights `(1-d)^2.35`. Its four-neighbour coupling is constrained to that patch.

The native renderer now ray-tests the stocking index triangles and uses the nearest hit triangle's dominant barycentric vertex as a GPU patch anchor. The compute shader reconstructs the source-sized patch from its chart coordinates. It applies the source held spring/damping (760 / 34), local neighbour coupling (70), and release recovery (spring 245 / damping 12.55), corresponding to the source's default elastic value 65. A rest-surface tangent constraint prevents the sheet from crossing into the body. Idle particles remain on the fitted rest geometry.

There are still differences from the browser: the native anchor is the hit triangle's dominant vertex rather than the full barycentric point; CPU picking intersects the rest-pose particle positions because no per-frame GPU readback is used; the separate shared-rise stitch graph, contact skin correction, tear integrity, strain/reflex and full collision/tear pipeline are not ported. Thus this is a local-patch port, not a claim of exact interaction parity.

## Original stocking yarn model

The source shader uses analytic knit patterns, footprint filtering, filament loops, slub noise and wale bands. It derives fibre retention from extension and coverage from viewing angle and denier. Yarn direction drives elongated softbox and silk highlights; grazing transmission and edge/rim terms contribute to the dark nylon appearance.

The native HLSL ports the core black 120D path: knit/loop/slub/wale signals, derivative-aware filtering, denier-dependent density, extension-dependent fibre retention, wale/course-oriented highlights, grazing transmission and edge/rim lighting.

Still missing are the original integrity/tear mask, frayed yarn lips, patterned yarn map path, projected yarn shadow map, exact CPU-side strain calculation and full hem/contact texture response.

## Build and runtime deployment

The project uses a hand-written Makefile; CMake is not required. `scripts/build.sh` enforces MSYS2 UCRT64 and invokes `make`. The Makefile compiles C using `-O3 -ffast-math -Wall -Wextra -Werror`, statically links GCC support runtime where available, compiles every HLSL entry point with D3DCompiler, audits PE DLL imports and packages the executable with its shader sources.

The Windows UCRT64 CI validates C compilation/linking, shader bytecode compilation and absence of MinGW/MSYS2 runtime DLL imports. It does not establish visual parity or device creation on a physical GPU. The app still needs Windows system DLLs and a compatible FL 11_1 graphics driver.

## Feature level

The renderer explicitly requests `D3D_FEATURE_LEVEL_11_1` and rejects fallback to 11_0.
