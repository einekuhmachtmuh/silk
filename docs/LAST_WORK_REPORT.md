# 本輪工作報告（2026-12-25：Vulkan GLSL toolchain 與 scene ABI v1）

分支：`native-armv8-dev`。

## 結論

建立第一版 reproducible Vulkan GLSL→SPIR-V build stage，以及 C／GLSL／SPIR-V scene ABI v1。這是後續 Vulkan scene renderer 前的一個 hard gate；**尚未建立 Vulkan scene rendering**。現有 APK 的黑畫面仍是目前 clear-only surface/swapchain smoke 的預期結果。

## Source changes

- 新增 `shaders/vulkan/scene.vert`、`shaders/vulkan/scene.frag`：最小 directional-lit ABI probe，定義 position／normal vertex inputs、frame uniform、material push constants。
- 新增 `src/renderer/vulkan/scene_abi.h/.c`：以 C11 `_Static_assert` 固定 vertex、frame UBO 與 push-constant host layouts；明確規定 column-major UBO 與 row-major camera MVP 轉換邊界。
- 新增 `scripts/build_vulkan_shaders.sh`：依 host 與 pinned NDK revision 呼叫 NDK shader-tools 的 `glslc`／`spirv-val`，target Vulkan 1.1／SPIR-V 1.3；工具版本輸出完整保留於 build manifest。
- 新增 `scripts/check_vulkan_shader_abi.py`：從 SPIR-V binary decorations 檢查 entry point、vertex/fragment locations、descriptor set/binding、Block member offsets、matrix layout 與 push-constant layout；產生含工具版本及 SHA-256 的 build manifest。
- 修改 `scripts/build.sh`：將 generated SPIR-V 留在 build directory，再加入 APK `assets/shaders/`；若與既有 runtime asset 同名則 fail-fast。
- 修改 `scripts/check_android_env.sh`：檢查 glslc／spirv-val、Python 3、GLSL source、ABI files 與 build integration。
- 修改 `android/jni/Android.mk`：將 `scene_abi.c` 納入 Android native target。

## ABI v1

| Layout | Contract |
|---|---|
| Vertex | stride 24; location 0 position vec3 offset 0; location 1 normal vec3 offset 12 |
| Frame UBO | set 0/binding 0, std140, size 160; mat4 offsets 0/64, vec4 offsets 128/144; column-major, MatrixStride 16 |
| Material push constants | fragment stage, std430, size 32; vec4 offsets 0/16 |

Existing CPU scene geometry remains separate-array/SoA storage. Future renderer preparation must explicitly pack the streams; it must not cast borrowed source arrays as the interleaved vertex struct. Camera MVP returned by the current camera API is row-major and must be transposed before writing the column-major uniform.

## Documentation

- `android/ASSETS.md`：generated SPIR-V build/runtime path 與 source/runtime separation。
- `docs/android/BUILD_ENVIRONMENT.md`：NDK shader-tools prerequisites、compile/validate/reflection/package contract，並更新現有 build/device evidence。
- `docs/android/IMPLEMENT_PLAN.md`：更新 Phase 3/4 evidence，記錄 shader toolchain／ABI gate。
- `docs/android/IMPLEMENT_DETAIL.md`：新增 §22，記錄 compiler、SPIR-V reflection、ABI v1 與 renderer boundary。
- `docs/android/WORK_STATUS.md`：新增 §24，記錄本輪 scope、evidence 與 next gate；並更正 §23 的 log snapshot 敘述。
- `docs/LAST_WORK_REPORT.md`：本文件完整覆寫。

## Existing evidence reconciliation

- Current `tests/compile.log` contains 105 lines and **does include `renderer_scene.c`** in its arm64-v8a Debug compile list. It records NDK 30.0.16248370、SDK Platform 31、Build-Tools 37.0.0、shared-library link/install、APK alignment、v3 signature verification 與 package/ELF checks. It does not include this round's new `scene_abi.c` or the shader build stage; it does not prove Release build.
- Current `tests/debug.log` contains 135 lines, UTC 2026-12-24T15:54:17Z, Xiaomi 22041219NY／Android 12 API 31／Mali-G57 MC2／Vulkan 1.1.177. It records CPU scene initialization, surface/swapchain smoke and resize, input-owner events, and a normal `SESSION_END status=normal reason=activity-destroyed`. It contains no scene draw/material output.
- Both test logs were read but **not modified**. They are prior snapshot evidence, not this round's verification.

## Verification state and limitations

- Source implementation was committed on `native-armv8-dev` (implementation commit: `094daa639b9af75d0f8b7ab7cdb1bac827500c60`). Documentation and report are updated in the subsequent branch commit.
- This execution environment has no local repository checkout, Android NDK, Android SDK/Build-Tools or adb. Therefore **no** local shell syntax/regression tests, Python ABI-parser run, glslc compile, spirv-val invocation, NDK Debug/Release build, APK packaging, install/launch or physical-device test was executed in this round.
- The new C source and scripts have not been compiled/executed here. Static source review is not a substitute for the requested real toolchain run.
- The shader pair is not loaded by the app. No VkShaderModule, descriptor, pipeline, GPU vertex/index buffer, draw command, continuous frame loop, texture loader or hosiery optical model was added. The display is still expected to remain black.

## Next gate

1. On the pinned MSYS2 UCRT64 + NDK/SDK machine, run `bash scripts/build.sh debug`; verify GLSL compilation, SPIR-V validation/reflection, `scene_abi.c` compilation and APK shader entries.
2. Run Release build with the configured signing key and verify no Debug profiler dependencies are introduced.
3. Install the new Debug APK on the physical device and collect a fresh device-generated `debug.log`; this gate confirms platform regression only, not scene rendering.
4. Implement runtime SPIR-V loading and Vulkan resource ownership, then static/dynamic geometry upload and synchronized draw passes. The first frame-preparation/draw change must include bounded Debug CPU instrumentation and fence-protected GPU timestamp queries in the same change set.

Implementation commit: `094daa639b9af75d0f8b7ab7cdb1bac827500c60`.
