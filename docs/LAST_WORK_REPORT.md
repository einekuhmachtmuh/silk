# Work Report

## 2026-12-26 — Android preflight correction for schema-7 HOSIERY varyings

- Branch: `native-armv8-dev`
- Preflight fix commit: `130e35ee05003e4a1116052632b58bc847768fd1`
- Status-document commit: `4552309f1154303099691ab01a567be217bc8c09`
- Triggering source revision: `fc4c28976282832f63a6d53509fac1802c0f8607`
- Work type: repair stale source-consistency assertions only; no shader, reflection-parser, ABI or runtime behavior changes.

## Evidence reviewed

Read the requested `docs/WORK_PROMPT.txt`, the prior full work report, `docs/android/WORK_STATUS.md`, and the complete current `tests/compile.log` / `tests/debug.log` before investigation. Also inspected the current environment checker, SPIR-V reflection checker, vertex/fragment shaders, build error propagation, implementation detail, Vulkan/GLSL guide, legacy `SILK_REF.md`, and the corresponding `silk.html` HOSIERY shader excerpt.

The reported source revision matches the `native-armv8-dev` branch HEAD at investigation start. The failing check is in the repository source/asset/build-graph preflight; `scripts/build.sh` invokes `bash scripts/check_android_env.sh --build` at its preflight phase and propagates the nonzero status.

## Root cause

`scripts/check_vulkan_shader_abi.py` had already advanced the reflected scene-shader interface to manifest schema 7. Its stage checks require:

- Vertex outputs: `{1: 3, 2: 3, 3: 2, 4: 1, 5: 3}`.
- Fragment inputs: `{1: 3, 2: 3, 3: 2, 4: 1, 5: 3}`.

Location 4 remains the 32-bit scalar HOSIERY visual-stretch varying sourced from `vertex auxiliary.w`; location 5 is the new world-position `vec3` used by the fragment-stage screen-space micro-normal calculation. `Module.locations()` checks the exact location set and validates scalar/vector component types.

`scripts/check_android_env.sh` still searched for the pre-schema-7 calls whose maps ended at location 4. Because these checks use `grep -Fq`, the vertex-output assertion returned status 1 and called `fail` immediately. This explains the exact reported message. It is a stale static assertion, not evidence of a failure in NDK, Java, SDK, GLSL compilation, or SPIR-V binary reflection; those later build stages were not reached.

## Change made

Updated both fixed-string assertions in `scripts/check_android_env.sh` to include location 5 with component count 3, while retaining location 4 with component count 1. Updated the diagnostics to name both stretch and world-position varyings. No assertion was removed or weakened.

No changes were made to `scripts/check_vulkan_shader_abi.py`, `shaders/vulkan/scene.vert`, `shaders/vulkan/scene.frag`, C scene ABI, Android.mk, runtime assets, renderer resources, simulation, input, or Windows/D3D11 code.

## Recursive impact review

- Compared the updated preflight expectations with the reflection calls and generated schema-7 manifest fields.
- Confirmed vertex location 4 is `float`, vertex location 5 is `vec3`, and fragment inputs declare the matching types/locations.
- Confirmed the reflection parser retains exact location-set checking, the 32-bit scalar check, and the vector-width/32-bit-float check.
- C scene ABI v3, 48-byte vertex stride, 176-byte frame UBO, 32-byte material push constants, vertex-input locations 0–3, descriptor/pipeline layouts, GPU buffers, frame-slot synchronization, draw/pass order, blend/depth/cull state, CPU simulation, touch/picking, NativeActivity lifecycle, assets and packaging inputs are unchanged.
- `tests/compile.log`, `tests/debug.log` and supplied device images were not modified.

## Verification and limitations

GitHub read-back confirms the updated environment-checker assertions match the current schema-7 reflection calls; the old location-4-only patterns are absent. The two shader-stage declarations, manifest semantic strings, and reflection type-checking code were also re-read.

This execution environment does not provide a checked-out worktree, the pinned MSYS2 CLANG64 / NDK / SDK toolchain, or an adb-connected device. Therefore the full Bash syntax check, `scripts/check_android_env.sh --build`, host regressions, `glslc`, `spirv-val`, schema-7 binary reflection, Android Debug/Release NDK builds, APK packaging/signature/alignment audit, installation, and physical-device verification were not executed. No preflight/build/device PASS is claimed.

The preserved 80-line `tests/compile.log` validates schema 6 at source revision `78a1e69708cd203079452e7a0a26e37dbde32ccc`; it does not validate schema 7 or this fix. The 303-line `tests/debug.log` reports revision `fad39d3155ad9c80532730195438d096969b00de` and is not provenance-matched to that build. Both logs and the screenshots remain unchanged.

Next verification is to integrate the source fix into the user's dirty local checkout without discarding local changes, then run `bash -n scripts/check_android_env.sh`, `bash scripts/check_android_env.sh --build`, the pinned Debug build (including shader compile/validation/reflection), and a separate Release build. A new actual `tests/compile.log` and matching device log should be produced by the user's environment; the historical files must not be reused as current evidence.
