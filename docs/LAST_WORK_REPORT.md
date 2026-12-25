# Last Work Report — native-armv8-dev

Date: 2026-12-25

## Scope

- Read `docs/WORK_PROMPT.txt`, the previous work report/status, `tests/compile.log`, `tests/debug.log`, the Android implementation plan/detail, the Vulkan/GL optimization guide and naming rules.
- Confirmed the requested branch is `native-armv8-dev`.
- Checked the default NDK optimization configuration and continued the Vulkan backend implementation without changing the existing CPU simulation or legacy Windows renderer.

## NDK optimization result

The repository already configures native C compilation as `-O3` for both Debug and Release:

- `scripts/build.sh` passes `NDK_DEBUG=1` for Debug and `NDK_DEBUG=0` for Release, and records `NDK_C_OPTIMIZATION=-O3` in each build configuration.
- `android/jni/Android.mk` appends `LOCAL_CFLAGS += -O3` after its mode-specific C flags. The environment checker also requires this module flag and rejects a lower optimization flag appended after it.
- The NDK mode defaults are not O3. Android Developers' `The ndk-build script` says: “`NDK_DEBUG=1` is the equivalent of `APP_OPTIM=debug` in `Application.mk`, and compiles with `-O0`.” Translation: `NDK_DEBUG=1` 等同於 `Application.mk` 的 `APP_OPTIM=debug`，預設以 `-O0` 編譯。 For Release, that page documents `NDK_DEBUG=0` as `APP_OPTIM=release` with `-O2`. Android NDK's `Application.mk` says: “For flags, both are used but the module-specific flags will appear later in the command line so they may override project-wide settings.” Translation: 兩者的 flags 都會使用，但 module-specific flags 會較晚出現在 command line，因此可能覆蓋 project-wide 設定.
- Therefore the repository's configured module optimization is O3 in both modes; Debug instrumentation/symbol settings remain separate. The checked-in compile log does not contain `V=1` compiler commands, so the final historical Clang argument order cannot be proven from that log. Use `SILK_NDK_VERBOSE=1` on the next Debug and Release build to inspect actual commands. No build script logic needed an O3 correction.

Sources (official titles verified):
- Android Developers, **The ndk-build script**: https://developer.android.com/ndk/guides/ndk-build
- Android Developers, **Application.mk**: https://developer.android.com/ndk/guides/application_mk
- Khronos Group, **vkCreateGraphicsPipelines(3)**: https://docs.vulkan.org/refpages/latest/refpages/source/vkCreateGraphicsPipelines.html
- Khronos Group, **VkPipelineVertexInputStateCreateInfo(3)**: https://docs.vulkan.org/refpages/latest/refpages/source/VkPipelineVertexInputStateCreateInfo.html

## Implementation commit

Source commit: [61ce40eb59f69555abbf50af78190392cc01a248](https://github.com/einekuhmachtmuh/silk/commit/61ce40eb59f69555abbf50af78190392cc01a248)

Changed source/build files:
- Added `src/renderer/vulkan/scene_graphics_pipeline.c/.h`.
- Updated `src/renderer/vulkan/android_vulkan_smoke.c` to own the pipeline, create it only after swapchain render-pass creation, and destroy it before the pipeline layout, shader modules and render pass.
- Updated `android/jni/Android.mk` to compile the new module.
- Updated `scripts/check_android_env.sh` to check source registration, pipeline API/vertex formats/dynamic state, and create/destroy ordering.
- Clarified the existing O3 override in the Android.mk comment.

The initial ABI-probe pipeline uses the existing vertex/fragment modules and pipeline layout. Vertex binding 0 is the 24-byte `SilkVkSceneVertex`; locations 0/1 use `VK_FORMAT_R32G32B32_SFLOAT` and C `offsetof` values. Device limits and vertex-buffer format support are queried before creation. The pipeline uses triangle-list assembly, fill/no-cull rasterization, one sample, dynamic viewport/scissor, disabled depth test/write and disabled blending. These fixed-function settings are only an initialization/ABI probe, not final HOSIERY material state.

## Scope boundary

- No descriptor set is allocated.
- No vertex/index GPU buffer is allocated or uploaded.
- The pipeline is not bound and no `vkCmdDraw*` command is recorded.
- No continuous Vulkan scene-render loop or visible garment rendering exists.
- The one-shot clear/present smoke remains unchanged; normal black-screen output is expected.
- The first actual frame-preparation/draw work remains gated on same-change bounded Debug CPU scopes and a fence-protected GPU timestamp query ring.

## Verification and limitations

The saved `tests/compile.log` is 132 lines and contains `scene_shader_modules.c`, but not `scene_pipeline_layout.c` or the new `scene_graphics_pipeline.c`. It also has no `V=1` compiler command lines. The saved `tests/debug.log` is timestamped `2026-12-25T01:43:32Z`; it records the earlier Xiaomi 22041219NY / Android 12 / Mali-G57 MC2 / Vulkan 1.1.177 surface/swapchain/resize and lifecycle/input events, but predates this pipeline source and has no pipeline-creation success event.

This execution environment has no local repository checkout, Android NDK, Android SDK/Build-Tools, shell runner or adb. Consequently I did not execute the static checker, GCC/Clang, NDK Debug/Release builds, APK packaging, install/launch or physical-device verification. The existing `tests/compile.log` and `tests/debug.log` were read but not modified. Do not treat either as evidence that the current pipeline source compiles or creates successfully on the target GPU.

## Next gate

1. Run `bash scripts/check_android_env.sh --build`.
2. Run Debug and Release builds with `SILK_NDK_VERBOSE=1`; verify the last `-O` option in each C compile invocation is `-O3`.
3. Install the new Debug APK and confirm the `SilkVkScenePipeline` success log on the physical device; capture a new device-generated `debug.log`.
4. Only then proceed to explicit CPU SoA-to-GPU vertex packing, static index/vertex staging upload, descriptor sets and frame UBO allocation/alignment. The first draw implementation must include the profiling instrumentation described above.
