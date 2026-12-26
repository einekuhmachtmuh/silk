# Android runtime assets

This directory is the source tree for files that must be available through Android `AAssetManager`. The build script copies ordinary files recursively into the APK `assets/` namespace while preserving paths relative to `android/assets/`. Empty directories and `.gitkeep` placeholders are not packaged.

## Directory ownership

| Path | Contents | Status |
|---|---|---|
| `android/assets/shaders/` | Vulkan runtime SPIR-V modules | Initial `scene.vert.spv` and `scene.frag.spv` are staged from `build/android/{debug,release}/shaders/` and loaded at Vulkan device startup |
| `android/assets/textures/` | Android runtime texture payloads selected for the Vulkan renderer | Directory reserved and still empty. The bounded AImageDecoder CPU helper and a static Vulkan RGBA8 image/staging upload source helper exist, but there is no payload or live decode/upload call site. |
| `android/assets/data/` | Versioned static scene/material/configuration payloads read at runtime | Directory reserved; no runtime data payload is present yet |

## Source and runtime separation

- Authoring GLSL belongs under repository-level `shaders/vulkan/`; compiled SPIR-V belongs in the APK under `assets/shaders/`.
- `scripts/build_vulkan_shaders.sh` invokes `glslc` and `spirv-val` from the pinned NDK's `shader-tools/<host>/` directory. It targets Vulkan 1.1, validates SPIR-V, then runs the ABI reflection checker.
- The initial `scene.vert` / `scene.frag` pair is a minimal directional-lit ABI probe. At device startup, `scene_shader_modules.c` opens `shaders/scene.vert.spv` and `shaders/scene.frag.spv` through `AAssetManager`, checks their SPIR-V 1.3 headers, and creates device-owned `VkShaderModule` objects. It is not the final skin, skirt or hosiery material implementation.
- Generated `.spv` files and the scene ABI manifest remain under `build/android/{debug,release}/shaders/`; they are not committed to this source directory.
- The C layout contract is in `src/renderer/vulkan/scene_abi.h`; SPIR-V reflection checks actual binary decorations against those layouts.
- Legacy HLSL and D3D11 DXBC are not Android runtime assets.
- Runtime asset paths are relative to the APK asset root. For example, `shaders/scene.vert.spv` maps to APK entry `assets/shaders/scene.vert.spv`.
- `src/platform/android/android_image_decode.c/.h` provides bounded AAsset-to-RGBA_8888 CPU decoding through the API 30+ AImageDecoder interface; the caller owns the AAsset and decoded pixel buffer, zero-initializes the output object, and releases it before reuse. It preserves the decoder's default ADataSpace and requests straight-alpha pixels. `ADATASPACE_UNKNOWN` remains unknown; the API does not expose arbitrary embedded ICC-profile bytes, so full color management is not yet complete. The saved Debug build log records compilation of this module and native linking; the saved device log contains no image-decode event, so runtime decoding remains unverified. The Android target links public `libjnigraphics.so` for this API.
- `src/renderer/vulkan/scene_texture_upload.c/.h` provides a source-only static RGBA8 VkImage/staging upload owner. It queries optimal sampled/transfer-destination support, performs explicit image layout transitions and waits for a one-time upload submission; the caller selects UNORM versus sRGB from known color-space semantics. It is included in `Android.mk` but is not present in the saved APK and has no runtime call site.
- No texture payload is currently packaged. Sampler creation, asset-manifest integration, descriptors, material binding and draw submission remain unimplemented. Decoded CPU memory and an unbound VkImage do not make a visible material.
- Only regular files are staged from `android/assets/`. Symlinks and placeholder `.gitkeep` files are not copied.

The bounded image decoder does not imply a complete asset manager or material system. The shader pair and packaged modules do not imply that a complete Vulkan renderer or visible scene draw pass has been implemented. The current code creates two `VkShaderModule` objects but still uses the one-shot clear/present smoke.
