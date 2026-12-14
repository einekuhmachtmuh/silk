# Filament Native (C / Direct3D 11.1)

Native Windows C11 of
https://play.liyue.io/filament/ 
(i.e. silk.html)

## Current porting scope

- Body geometry uses the source sagittal profile and pelvic sections, plus the source anterior/posterior thigh-root and inguinal fairing. A 16 × 50 pelvic skin saddle closes the thigh-chart bifurcation; the abdomen remains a separate 168 × 100 chart with the source navel recess, hood and lower-fold geometry.
- The opaque fitted brief uses the source two-panel, gusset, waist/leg bindings and body support. It is a static mesh with procedural knit shading; the skirt support envelope and CPU picking include it.
- Hosiery uses the source-style U-shaped leg opening, course offset, fitted normal support, and a separate 16 × 50 saddle strip joining the two 128 × 140 leg charts.
- The black 120D HLSL path includes analytic knit loops, wale/course structure, filament and slub detail, denier-dependent coverage, extension-dependent fibre retention, grazing transmission and yarn-direction highlights.
- A single fixed short skirt remains. Audio and wardrobe/material selectors are omitted.
- Idle hosiery stays on its fitted rest surface. A screen ray selects the nearest stocking triangle; the GPU applies the source-sized local leg patch, its weighted spring/coupling response, and a short release recovery. No free-cloth gravity/wind drift is applied to the fitted stockings.

This is a staged port, not full parity. The saddle is an initial native reconstruction of the source's joined charts, not yet its complete shared-stitch graph and all fairing/contact details. Yarn tear/integrity masks, frayed lips, projected yarn shadowing and detailed skin maps are also incomplete. See docs/PORTING.md.

## Build without CMake

Use the MSYS2 UCRT64 terminal. Install the compiler, GNU make and binutils:

    pacman -S --needed mingw-w64-ucrt-x86_64-toolchain make

Then run:

    bash scripts/build.sh release

The Makefile compiles C with -O3, statically links GCC support runtime where available, compiles all eleven HLSL entry points through D3DCompiler, checks the executable's PE import table, and creates:

    dist/
      silk_native.exe
      shader/
        solid.hlsl
        cloth_cs.hlsl
        stocking.hlsl
        skirt.hlsl

Windows UCRT64 CI has successfully built and packaged the current source; see [the successful build run](https://github.com/einekuhmachtmuh/silk/actions/runs/49091459718). Download the silk-native-windows-ucrt64 artifact from that run. Copy the entire dist folder to the target Windows PC. MSYS2 does not need to be installed there or added to PATH. Keep the shader directory beside the executable because HLSL is compiled when the application starts.

The executable still uses Windows system components: UCRT API sets, Direct3D 11, DXGI, D3DCompiler and a compatible Feature Level 11_1 driver. Removing the MSYS2/MinGW runtime dependency does not remove Windows system dependencies.

Verify imports manually:

    objdump -p dist/silk_native.exe | grep "DLL Name"

The build fails if it detects MinGW/MSYS2 runtime imports such as libgcc, libwinpthread or libstdc++. Windows graphics/system DLLs and UCRT API sets are expected.

## Input

- Left-drag the visible stocking surface to pull a local fabric patch.
- Left-drag empty space to orbit.
- Mouse wheel zooms in/out; close inspection can bring one thigh to near full-frame.
- Escape exits.

## Performance

Win32 worker threads generate the startup meshes independently. The GPU owns the particle buffers and performs patch deformation without per-frame CPU readback. CPU work at drag start is limited to the one-time ray/triangle query and anchor selection. The idle shader path restores the fitted rest surface instead of integrating gravity or wind. Deferred contexts are not forced; their benefit must be measured on target drivers.

The C build retains standard floating-point semantics rather than enabling unverified fast-math transformations. CI validates compilation and shader bytecode, but does not establish visual parity or a performance speedup.
