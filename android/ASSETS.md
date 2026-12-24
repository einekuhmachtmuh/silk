# Android runtime assets

This directory is the source tree for files that must be available through Android `AAssetManager`. The build script copies ordinary files recursively into the APK `assets/` namespace while preserving paths relative to `android/assets/`. Empty directories and `.gitkeep` placeholders are not packaged.

## Directory ownership

| Path | Contents | Status |
|---|---|---|
| `android/assets/shaders/` | Runtime SPIR-V modules (`.spv`) compiled from Vulkan GLSL | Directory reserved; no SPIR-V module is present yet |
| `android/assets/textures/` | Android runtime texture payloads selected for the Vulkan renderer | Directory reserved; no Android texture payload is present yet |
| `android/assets/data/` | Versioned static scene/material/configuration payloads read at runtime | Directory reserved; no runtime data payload is present yet |

## Source and runtime separation

- Authoring GLSL belongs under repository-level `shaders/vulkan/`; compiled SPIR-V belongs here under `shaders/`.
- Legacy HLSL and D3D11 DXBC are not Android runtime assets.
- Runtime assets are opened relative to the APK asset root. For example, `shaders/example.spv` maps to `android/assets/shaders/example.spv`.
- Texture conversion, GLSL compilation, SPIR-V validation, reflection, and asset hashing are separate build stages and are not performed by the current APK packaging script.
- Only regular files are staged. Symlinks and placeholder `.gitkeep` files are not copied.

The directory structure does not imply that any renderer, shader pipeline, image decoder, or asset loader has already been implemented.
