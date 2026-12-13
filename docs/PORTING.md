# Porting notes

## Contents of the browser source

silk.html is a self-contained HTML document. It includes Three.js r174, procedural textile/material shaders, procedural body and garment meshes, a multi-part cloth interaction/solver, and embedded image/audio payloads. The canvas identifies Three.js r174 as its rendering engine. The file does not simply reference one standalone rigged character model that can be converted directly to a Direct3D mesh.

The browser script initializes the fabric denier as 20, while the visible HTML label/control presentation shows 墨黑 · 120 D. The requested native target is fixed explicitly at black 120D rather than copying the inconsistent startup state.

## Native subsystem mapping

| Browser subsystem | Native counterpart |
|---|---|
| Three.js renderer and canvas | Win32 window + D3D11 swap chain |
| BufferGeometry | C-generated vertex/index buffers |
| ShaderMaterial | HLSL 5.0 vertex and pixel shaders |
| Animated stocking surface | Structured particle buffers + compute shader |
| Animation loop | Win32 message pump + D3D11 immediate context |
| Initial wardrobe state | Fixed black 120D shader and one default short skirt |
| Audio player and embedded sound samples | Omitted |

## CPU/GPU ownership

1. Startup geometry generation is split into worker jobs. Body, skirt, and stocking meshes are generated independently.
2. The initial stocking particle state is uploaded into two GPU structured buffers.
3. Every rendered frame performs two compute substeps. Each pass reads one particle SRV and writes the other particle UAV, then swaps the roles.
4. The stocking vertex shader reads the active structured buffer using SV_VertexID. The solver does not map or read back the simulated positions every frame.
5. The CPU updates camera and simulation constant buffers, as well as the user drag anchor. The GPU owns the live particle positions and velocities.

The current compute solver is a compact spring-force approximation with radial leg collision and fixed ankle/top rows. It is not a translation of the original solver. The source also contains stitch-neighbor topology, lift/contact state, frictional support, tearing, strain, reflex motion, and a separate skirt drape simulation.

## Fidelity work still required

- Port the original body loft, pelvis, thigh, and seam parameterizations rather than relying on the initial approximate shape.
- Port the stocking yarn shader, UV weave, denier-dependent coverage/transmission, tear mask, frayed edges, and corresponding shadow coverage.
- Port the fitted skirt pleats and dynamic drape/hem constraints while keeping the default skirt style fixed.
- Add deformed-surface picking, tension feedback, pin/unpin, tearing, undo, and repair.
- Add the original camera pan/zoom, view presets, fullscreen mode, help/settings UI, and lighting controls.
- Profile CPU submission, GPU execution, and memory traffic before introducing deferred contexts, more compute passes, or separate simulation queues.

## Feature-level constraint

D3D_FEATURE_LEVEL_11_1 is the only feature level requested by this program. This is a hardware, driver, and runtime requirement; support for Feature Level 11_0 alone is insufficient. The renderer queries D3D11_FEATURE_THREADING but does not assume that deferred command lists improve performance on every driver.
