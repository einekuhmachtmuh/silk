# Filament Native (C / Direct3D 11.1)

This branch begins a native Windows port of the single-file silk.html source in this repository.

## Implemented in this first pass

- Native Win32 window and a Direct3D device that requires D3D_FEATURE_LEVEL_11_1. The application does not silently fall back to 11_0.
- C11 application code. The executable does not embed a browser, WebView, JavaScript, Three.js, or a C++ runtime.
- Procedurally generated lower-body, one fixed short-skirt mesh, and two stocking meshes.
- GPU stocking simulation through an SM5 compute shader and ping-pong structured buffers. The vertex shader reads the current particle buffer directly; the per-frame simulation does not copy its particle state back to the CPU.
- Independent body, skirt, and stocking mesh generation tasks on a Win32 worker pool.
- Fixed material target: 墨黑 · 120D. Background music and sound effects are not included. The skirt has one fixed shape and no wardrobe selector.

This is an initial code foundation, not a build-verified release or a completed visual/physical parity port of the browser version. The Windows UCRT64 CI build passed with MinGW-w64 GCC 16.2 and successfully linked silk_native.exe. HLSL shader compilation happens at application startup, so shader compilation and rendering on a real Feature Level 11_1 GPU still need an on-device run. The current body, skirt, and stocking shapes are procedural approximations. The original's detailed geometry, weave/texture maps, yarn lighting, contact/tear/repair mechanics, and complete drape model have not yet been ported. See docs/PORTING.md.

## Build with MSYS2 UCRT64

Open the MSYS2 UCRT64 terminal, then install the x86_64 UCRT toolchain and build tools:

    pacman -S --needed mingw-w64-ucrt-x86_64-toolchain mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    ./build/silk_native.exe

Run from the build directory or from the directory containing both silk_native.exe and the copied shaders folder.

The target toolchain must provide the Direct3D 11.1 headers and import libraries used by MinGW-w64. Feature Level 11_1 also requires a compatible GPU and a WDDM 1.2-or-newer driver. A device that only supports Feature Level 11_0 is intentionally rejected.

## Input

- Left-drag a visible stocking vertex to pull the simulated fabric.
- Left-drag empty space to orbit the camera.
- Mouse wheel zooms.
- Escape exits.

## Performance design

The render loop uses two GPU compute substeps per rendered frame, structured-buffer ping-pong, GPU-side cloth integration, and direct vertex-shader access to the current particle buffer. The CPU sends a compact constant buffer for each substep. It does not read back the cloth mesh every frame.

CPU worker threads parallelize independent mesh construction tasks at startup. The renderer queries D3D11_FEATURE_THREADING and logs the driver capabilities. Deferred command lists are deliberately not forced on: this scene currently has few draw calls, so recording and replay overhead can exceed the work being parallelized. More D3D11 contexts should be introduced only after profiling demonstrates a benefit.

Present(0, 0) avoids a VSync wait and prioritizes throughput/latency; tearing may be visible. Presentation policy can be refined separately after measured frame-time data is available.
