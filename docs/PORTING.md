# Porting notes

## Original body and fitted hosiery geometry

The browser source defines a sagittal body profile and pelvis sections. The native body retains those landmarks, shape-preserving Hermite interpolation, leg-centre curves and the major local anatomical shaping functions.

The original hosiery is not a pair of free cylindrical tubes. Its two 128 × 140 leg charts are cut using the periodic U-shaped leg-opening curve (`legOpening` / `cutHeight`). A course offset aligns the chart rows with that opening. The upper rise transitions onto pelvic sections. A separate transverse saddle surface joins the two chart boundaries.

The native port now implements the source-style opening curve, per-course offset, fitted surface support and a separate 16 × 50 saddle strip. It also follows the source's reversed triangle winding for the saddle and side-dependent tights support normals. This repairs the previous topology in which both leg charts were complete closed tubes with no saddle bridge.

The saddle is still a native approximation. It does not yet reproduce every source detail: the full 256-sample arch-offset fairing, complete posterior seat fairing, exact chart-to-chart shared-stitch graph, full rise UV mapping and all seam-normal averaging are not complete. The skin's pelvic bridge is also less detailed than the source.

## Why the previous rendering detached

The previous native compute shader continuously integrated gravity and wind into the fitted stockings and collided particles against simple cylinders centered around x = ±0.158. The native body legs instead follow height-dependent centres near x = ±0.407 and non-circular cross-sections. The collision primitive therefore did not describe the actual body surface. Continuous free-cloth motion also contradicted the original source's fitted rest geometry, which is only deformed during explicit fabric interaction.

The current solver holds the rest surface when idle. During an explicit drag, it applies local spring/tether deformation and constrains penetration using a normal estimated from the actual rest-surface neighbours. This is safer than the old mismatched cylinder, but it remains a simplified interaction solver rather than a full port of the browser's deformation and contact pipeline.

## Original stocking Yarn model

The source shader uses an analytic knit pattern at 242 wale-scale and 660 course-scale frequencies, footprint filtering, filament loops, slub noise and wale bands. It derives fibre retention from extension and coverage from viewing angle and denier. Yarn direction drives elongated softbox and silk highlights; grazing transmission and edge/rim terms contribute to the dark nylon appearance.

The native HLSL ports the core black 120D path: knit/loop/slub/wale signals, derivative-aware filtering, denier-dependent density, extension-dependent fibre retention, wale/course-oriented highlights, grazing transmission and edge/rim lighting.

Still missing are the original integrity/tear mask, frayed yarn lips, patterned yarn map path, projected yarn shadow map, exact CPU-side strain calculation and full hem/contact texture response. The GPU currently estimates local stretch from current/rest neighbouring particles.

## Build and runtime deployment

The project uses a hand-written Makefile; CMake is not required. `scripts/build.sh` enforces MSYS2 UCRT64 and invokes `make`. The Makefile compiles C using `-O3 -ffast-math -Wall -Wextra -Werror`, statically links GCC support runtime where available, compiles every HLSL entry point with D3DCompiler, audits PE DLL imports and packages the executable with its shader sources.

The current Windows UCRT64 CI run builds the executable and shader-check utility, verifies no MinGW/MSYS2 runtime DLL imports, and uploads the portable folder. This does not prove visual parity or actual D3D device creation on a physical GPU. The app still needs Windows system DLLs and a compatible FL 11_1 graphics driver.

## Feature level

The renderer explicitly requests D3D_FEATURE_LEVEL_11_1 and rejects fallback to 11_0.