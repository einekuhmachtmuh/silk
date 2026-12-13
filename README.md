# Filament Native (C / Direct3D 11.1)

Native Windows C11 port foundation for the single-file browser source in silk.html.

## Current porting scope

- Original source body landmarks and shape parameters are now used for the lower body: shape-preserving Hermite interpolation of the measured sagittal profile, separate front/back contours, pelvis cross-sections, leg centre tracking, patellar/calf/hamstring shaping, and inner-thigh convergence.
- Original stocking shader's analytic knit-loop pattern, denier-dependent coverage, extension-dependent fibre retention, grazing transmission, and wale/course-oriented softbox highlights have been ported to HLSL 5.0. The fixed target is black 120D.
- One fixed short skirt is retained. No music or wardrobe/material selector is included.
- The original source uses 128 × 140 leg charts; the native body uses that resolution. The GPU stocking mesh and solver now use the source chart resolution of 128 × 140 per leg.
- Win32 worker threads build body, skirt, and stocking meshes independently. GPU simulation remains in ping-pong structured buffers; the vertex shader computes local stretch from current/rest neighbor distances.

This is still a staged port, not full parity. The original has additional arch fairing, rise sewing/stitch topology, detailed skin material maps, tear/integrity masks, projected yarn shadow maps, and other contact/drape behavior not all implemented. See docs/PORTING.md.

## Build without CMake

Use the MSYS2 UCRT64 terminal. Install the compiler, GNU make, and binutils:

    pacman -S --needed mingw-w64-ucrt-x86_64-toolchain make

Then run:

    bash scripts/build.sh release

The script invokes the repository Makefile, statically links GCC support runtime where available, compiles all five HLSL entry points through D3DCompiler, checks the PE import table for MinGW/MSYS2 runtime DLL dependencies, and creates a portable folder:

    dist/
      silk_native.exe
      shaders/
        solid.hlsl
        cloth_cs.hlsl
        stocking.hlsl

Windows UCRT64 CI has successfully built and packaged the application; see [the successful build run](https://github.com/einekuhmachtmuh/silk/actions/runs/49084282415). The workflow artifact is named silk-native-windows-ucrt64. Copy the entire dist folder to a Windows machine and run silk_native.exe. The target does not need MSYS2 installed or on PATH. Keep the shaders directory next to the executable because HLSL is compiled at application startup.

The application still relies on Windows system components: Direct3D 11, DXGI, the Windows Universal CRT (on supported Windows versions), and D3DCompiler. It also requires a compatible FL 11_1 GPU/driver. No MSYS2 runtime dependency does not mean no Windows DLL dependencies or no graphics driver requirement.

Verify imports manually:

    objdump -p dist/silk_native.exe | grep "DLL Name"

The build fails if it detects imports such as libgcc, libwinpthread, libstdc++, or MSYS2 DLLs. UCRT API-set imports and Windows graphics/system DLLs are expected.

## Input

- Left-drag a stocking vertex to pull the fabric.
- Left-drag empty space to orbit.
- Mouse wheel zooms.
- Escape exits.

## Performance

CPU worker threads are used for independent startup mesh generation. Per-frame cloth state remains on the GPU. Compute Shader passes alternate structured-buffer SRV/UAV bindings, and the vertex shader reads the active state without per-frame CPU readback. Deferred contexts are not forced; their usefulness depends on profiling and driver behavior.