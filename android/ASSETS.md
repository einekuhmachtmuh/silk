# Android runtime assets

This directory is the source tree for files that must be available through Android `AAssetManager`. The build script copies ordinary files recursively into the APK `assets/` namespace while preserving paths relative to `android/assets/`. Empty directories and `.gitkeep` placeholders are not packaged.

## Directory ownership

| Path | Contents | Status |
|---|---|---|
| `android/assets/shaders/` | Curated runtime SPIR-V modules not generated from repository shader sources | Directory reserved; initial scene SPIR-V is staged from `build/android/{debug,release}/shaders/` |
| `android/assets/textures/` | Android runtime texture payloads selected for the Vulkan renderer | Directory reserved; no Android texture payload is present yet |
| `android/assets/data/` | Versioned static scene/material/configuration payloads read at runtime | Directory reserved; no runtime data payload is present yet |

## Source and runtime separation

- Authoring GLSL belongs under repository-level `shaders/vulkan/`; compiled SPIR-V belongs in the APK under `assets/shaders/`.
- `scripts/build_vulkan_shaders.sh` invokes `glslc` and `spirv-val` from the pinned NDK's `shader-tools/<host>/` directory. It targets Vulkan 1.1, validates SPIR-V, then runs the ABI reflection checker.
- The initial `scene.vert` / `scene.frag` pair is a minimal directional-lit ABI probe. It is not the final skin, skirt or hosiery material implementation and is not loaded by the application yet.
- Generated `.spv` files and the scene ABI manifest remain under `build/android/{debug,release}/shaders/`; they are not committed to this source directory.
- The C layout contract is in `src/renderer/vulkan/scene_abi.h`; SPIR-V reflection checks actual binary decorations against those layouts.
- Legacy HLSL and D3D11 DXBC are not Android runtime assets.
- Runtime asset paths are relative to the APK asset root. For example, `shaders/scene.vert.spv` maps to APK entry `assets/shaders/scene.vert.spv`.
- Texture conversion, image decoding, Vulkan image upload, shader-module loading and graphics-pipeline creation remain separate implementation stages.
- Only regular files are staged from `android/assets/`. Symlinks and placeholder `.gitkeep` files are not copied.

The shader pair and packaged modules do not imply that a Vulkan renderer, asset loader, material system or visible scene draw pass has already been implemented.
