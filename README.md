# Filament Native (C / Direct3D 11.1)

Native Windows C11 port of the single-file browser source in silk.html.

## Current porting scope

- Lower-body geometry uses the source sagittal profile, shape-preserving Hermite interpolation, pelvic sections, asymmetric leg-centre curves, and anatomical shaping around the patella, calf, hamstrings and thigh roots.
- Hosiery uses the source-style U-shaped leg opening, course offset, fitted normal support, and a separate 16 × 50 saddle strip joining the two 128 × 140 leg charts.
- The black 120D HLSL path includes analytic knit loops, wale/course structure, filament and slub detail, denier-dependent coverage, extension-dependent fibre retention, grazing transmission and yarn-direction highlights.
- A single fixed short skirt remains. Audio and wardrobe/material selectors are omitted.
- Idle hosiery is held on its fitted rest surface. GPU deformation is enabled for an explicit drag; the old continuous gravity/wind drift and mismatched fixed-radius cylinder collision have been removed.

This is a staged port, not full parity. The saddle is an initial native reconstruction of the source's joined charts, not yet its complete shared-stitch graph and all fairing/contact details. Yarn tear/integrity masks, frayed lips, projected yarn shadowing and detailed skin maps are also incomplete. See docs/PORTING.md.

## Build without CMake

Use the MSYS2 UCRT64 terminal. Install the compiler, GNU make and binutils:

    pacman -S --needed mingw-w64-ucrt-x86_64-toolchain make

Then run:

    bash scripts/build.sh release

The Makefile compiles C with -O3 -ffast-math, statically links GCC support runtime where available, compiles all five HLSL entry points through D3DCompiler, checks the executable's PE import table, and creates:

    dist/
      silk_native.exe
      shaders/
        solid.hlsl
        cloth_cs.hlsl
        stocking.hlsl

Windows UCRT64 CI has successfully built and packaged the current source; see [the successful build run](https://github.com/einekuhmachtmuh/silk/actions/runs/49086440135). Download the silk-native-windows-ucrt64 artifact from that run. Copy the entire dist folder to the target Windows PC. MSYS2 does not need to be installed there or added to PATH. Keep the shaders directory beside the executable because HLSL is compiled when the application starts.

The executable still uses Windows system components: UCRT API sets, Direct3D 11, DXGI, D3DCompiler and a compatible Feature Level 11_1 driver. Removing the MSYS2/MinGW runtime dependency does not remove Windows system dependencies.

Verify imports manually:

    objdump -p dist/silk_native.exe | grep "DLL Name"

The build fails if it detects MinGW/MSYS2 runtime imports such as libgcc, libwinpthread or libstdc++. Windows graphics/system DLLs and UCRT API sets are expected.

## Input

- Left-drag a stocking vertex to pull the fabric.
- Left-drag empty space to orbit.
- Mouse wheel zooms.
- Escape exits.

## Performance

Win32 worker threads generate the startup meshes independently. The GPU owns the particle buffers and performs the drag deformation without per-frame CPU readback. The idle shader path restores the fitted rest surface instead of integrating gravity or wind. Deferred contexts are not forced; their benefit must be measured on target drivers.

Note: -ffast-math permits floating-point transformations that are not strictly IEEE-preserving. The current CI validates compilation and shader bytecode, not numerical equivalence or a performance speedup.