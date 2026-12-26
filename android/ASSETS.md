# Android runtime assets

This directory is the source tree for files that must be available through Android AAssetManager. The build script copies ordinary files recursively into the APK assets/ namespace while preserving paths relative to android/assets/. Empty directories and .gitkeep placeholders are not packaged.

## Directory ownership

| Path | Contents | Status |
|---|---|---|
| android/assets/shaders/ | Vulkan runtime SPIR-V modules | scene.vert.spv and scene.frag.spv are staged from build/android/{debug,release}/shaders/ and loaded at Vulkan device startup. |
| android/assets/textures/ | Android runtime texture payloads selected for the Vulkan renderer | The only file is rgba8_upload_probe.png, a synthetic 2×2 RGB diagnostic fixture. The saved Debug build log records this asset in the APK. scripts/build.sh excludes this exact file from Release staging; no Release APK audit is recorded. It is not a hosiery/material texture. |
| android/assets/data/ | Versioned static scene/material/configuration payloads read at runtime | Directory reserved; no runtime data payload is present yet. |

## Source and runtime separation

- Authoring GLSL belongs under repository-level shaders/vulkan/; compiled SPIR-V belongs in the APK under assets/shaders/.
- scripts/build_vulkan_shaders.sh invokes glslc and spirv-val from the pinned NDK shader-tools/<host>/ directory. It targets Vulkan 1.1, validates SPIR-V, then runs the ABI reflection checker.
- The initial scene.vert / scene.frag pair is a minimal directional-lit ABI probe. At device startup, scene_shader_modules.c opens shaders/scene.vert.spv and shaders/scene.frag.spv through AAssetManager, checks their SPIR-V 1.3 headers, and creates device-owned VkShaderModule objects. It is not the final skin, skirt or hosiery material implementation.
- Generated .spv files and the scene ABI manifest remain under build/android/{debug,release}/shaders/; they are not committed to this source directory.
- The C layout contract is in src/renderer/vulkan/scene_abi.h; SPIR-V reflection checks actual binary decorations against those layouts.
- Legacy HLSL and D3D11 DXBC are not Android runtime assets.
- Runtime asset paths are relative to the APK asset root. For example, shaders/scene.vert.spv maps to APK entry assets/shaders/scene.vert.spv.
- rgba8_upload_probe.png is a 74-byte, 2×2, 8-bit RGB fixture with fixed red/green/blue/white values. Its Debug smoke uses a fixed asset path and explicit encoded/dimension/decoded-byte limits. It validates the full decoded byte layout against both RGBA and BGRA arrangements; only a unique match selects the corresponding Vulkan UNORM format. Unknown or ambiguous layouts fail and preserve the first pixel bytes for diagnosis. The fixture is not a product texture or material calibration source.
- src/platform/android/android_image_decode.c/.h provides bounded AAsset decoding through the API 30+ AImageDecoder interface. It requests ANDROID_BITMAP_FORMAT_RGBA_8888 but does not normalize the returned platform-native N32 bytes: depending on the framework build, the bytes may be RGBA or BGRA. The helper preserves the decoder's default ADataSpace (including ADATASPACE_UNKNOWN), requests straight-alpha pixels and does not perform color conversion. The caller owns the AAsset and decoded CPU buffer. Arbitrary embedded ICC-profile extraction and complete color management are not implemented. The saved 78-line Debug compile log at source revision 19e7d6dd30ed77e426971f1d0fad6e47f5b35b14 lists this decoder module and native linking.
- src/renderer/vulkan/android_vulkan_smoke.c contains a Debug-only initialization smoke that opens the fixed diagnostic PNG through AAssetManager, decodes it, validates dimensions/alpha/stride and identifies the byte layout. It passes those pixels to the synchronous Vulkan uploader using VK_FORMAT_R8G8B8A8_UNORM or VK_FORMAT_B8G8R8A8_UNORM to match the observed bytes. This is a raw byte-layout check, not a dataspace inference. The caller closes AAsset after decode and releases CPU pixels only after upload returns. It never samples, reads back or draws the image. The saved 279-line device log contains two failures in the earlier fixed-RGBA comparison, before upload_attempted; the new dual-layout source has not yet been built or run.
- src/renderer/vulkan/scene_texture_upload.c/.h provides a static four-channel 8-bit VkImage/staging upload owner. It accepts matching RGBA/BGRA bytes in UNORM/SRGB formats, queries optimal sampled/transfer-destination support and image format properties, performs explicit image layout transitions and waits for a one-time upload submission. The caller must choose the format matching both channel order and known color-space semantics; the uploader does not swizzle or convert pixels. The saved 279-line device log contains two successful in-memory padded-row upload smoke events; those do not exercise the AAsset decode path.
- No hosiery/product texture or calibrated material payload is packaged. The only texture-directory payload is the Debug-only diagnostic probe described above. Sampler creation, production asset-manifest integration, descriptors, material binding, sampling, readback and draw submission remain unimplemented. Neither decoded CPU memory nor an unbound VkImage produces a visible material.
- Only regular files are staged from android/assets/. Symlinks and placeholder .gitkeep files are not copied.

The bounded image decoder, in-memory upload smoke and Debug-only AAsset decode/upload diagnostic do not imply a complete asset manager or material system. Texture-backed materials, sampler/descriptor binding, shadows and full optical/color-management acceptance remain separate unfinished work.
