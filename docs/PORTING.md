# Porting notes

## Original body geometry

The browser source does not model the legs as constant-radius cylinders. It defines a sagittal profile with landmarks from the ankle through the calf, knee, thigh, and hip. Each channel is interpolated using a shape-preserving cubic Hermite curve. The profile stores height, half-width, anterior depth, horizontal centre, and posterior depth.

The native geometry now ports those source landmarks and the shape-preserving interpolation, including:
- front/back sagittal profile;
- asymmetrical leg centre and stance-height curves;
- patellar cap, condyle, tibial ridge, quadriceps plane, calf heads, hamstrings, and popliteal recess;
- separate pelvic section contours and gluteal/sacral/belly shaping;
- upper thigh-to-pelvis blending and inner-thigh arch convergence.

The native first-stage port does not yet include the source's full 256-sample arch-offset fairing, complete posterior seat fairing, exact U-shaped saddle opening, two-chart rise sewing, or shared stitch-normal construction. These are the next geometry-fidelity items.

## Original stocking yarn model

The source stocking shader uses an analytic knit pattern with 242 wale-scale and 660 course-scale frequencies, footprint filtering through screen derivatives, yarn filament loops, slub noise, and a separate wale band. The shader derives fibre retention from extension and computes view-angle-dependent coverage from denier. It uses a projected yarn direction to form elongated softbox highlights and a narrower silk highlight, plus grazing transmission and edge/rim light.

The native stocking grid is 128 × 140 per leg, matching the source chart resolution. The native HLSL now ports the core black 120D path:
- analytic knit/loop/slub/wale signals;
- derivative-aware filtering;
- denier-dependent density with denier fixed at 120;
- extension-dependent fibre retention;
- wale/course-oriented elongated highlights;
- grazing transmission and edge/rim contribution.

The GPU computes an approximate local extension from the current and rest neighbor distances. This is not yet identical to the source's CPU-generated stretch attribute. The native path also does not yet port the integrity/tear mask, frayed yarn lips, yarn texture map for patterned stockings, projected yarn shadow map, or the original hem edge/contact texture.

## Build and runtime deployment

The project now uses a hand-written Makefile; CMake is no longer required. The Make build also compiles every HLSL entry point with D3DCompileFromFile in a small C shader-check executable, so shader syntax/profile errors are caught in CI without creating a graphics device. scripts/build.sh enforces MSYS2 UCRT64 and calls make. The link uses -static -static-libgcc and the build verifies the PE import table for MinGW/MSYS2 runtime DLLs.

This is intended to remove the requirement to install or put MSYS2 on PATH on the target Windows machine. It does not remove Windows system dependencies such as UCRT API sets, Direct3D, DXGI, D3DCompiler, or a compatible GPU driver. The shader source directory is shipped beside the executable because HLSL compilation occurs at startup.

## Feature level

The renderer explicitly requests D3D_FEATURE_LEVEL_11_1 and rejects fallback to 11_0.