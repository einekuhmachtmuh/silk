# Last Work Report — native-armv8-dev

Date: 2026-12-25

## Work target

Continue from the previous opaque indexed Vulkan renderer, incorporate the user's latest Debug build/device acceptance evidence into project records, and implement the next renderer slice without changing the authoritative CPU simulation or touch-owner semantics.

Branch: `native-armv8-dev`

## User-provided prior verification evidence

- `tests/compile.log` is 114 lines (blob `6843c122f3268e90081bcd48019b3f6221693219`). It records NDK 30.0.16248370, SDK Platform 31, ARM64 native shared-library link, SPIR-V 1.3 validation, APK ZIP alignment and v3 signature verification.
- `tests/debug.log` is 187 lines (blob `665a389ed5b360367e198b0a2b1a37e3db0ce564`). It records Xiaomi 22041219NY, Android 12/API 31, AArch64, Mali-G57 MC2, Vulkan 1.1.177, surface/swapchain setup, garment drag events and `SESSION_END status=normal`.
- `tests/test_draw_debug1.jpg` is present (blob `a596853f7334f818081880be130bb2ce53b4d56d`) and shows visible grey garment/leg geometry.
- The user additionally reports successful installation/launch of the Debug APK, normal skirt dragging, and working camera yaw/pitch/roll/zoom. The camera controls are recorded as user-reported manual testing, not inferred from the log.
- These artifacts predate this report's new transparent-pass commits. They are evidence for the prior APK/source state only; they do not validate the current HEAD.

## Source changes

1. **Legacy-compatible HOSIERY ordering**
   - Added `silk_renderer_scene_hosiery_order()`, reading explicit world-up yaw accumulated in `SilkCamera`; ordering remains defined at near-vertical pitch where the forward-vector horizontal projection is singular.
   - Preserved the legacy expression `0.78 * sin(yaw) + 0.10 * cos(yaw) > 0` and its right-near/left-near mapping.
   - Added host fixtures for default yaw, quarter yaw, half-turn side swap, roll invariance and near-vertical pitch.

2. **Separate transparent pipeline pair**
   - Generalized the existing graphics-pipeline factory while retaining the opaque bootstrap's no-cull, blend-disabled, depth-test/write-enabled state.
   - Added two HOSIERY pipeline variants: back-face pass culls front faces; front-face pass culls back faces.
   - Both HOSIERY variants use source-alpha blending, depth test with LESS_OR_EQUAL and disabled depth writes. Because the Vulkan viewport has negative height, both variants set `VK_FRONT_FACE_CLOCKWISE` to keep Vulkan front/back classification aligned with the generated mesh winding; the opaque no-cull state is unchanged.
   - Pair creation is transactional; if the second pipeline fails, the first handle is destroyed.

3. **Ordered HOSIERY draw recording**
   - Opaque meshes remain in the original indexed draw loop; transparent meshes stay excluded from that loop.
   - Each HOSIERY mesh range is checked against the requested role, hosiery material, expected `side` value and required transparent/double-sided/no-depth-write flags.
   - Both legs are drawn far-to-near. For each leg, the command buffer records its back-face pass followed by its front-face pass.
   - The existing C/GLSL push-constant ABI is reused. `parameters.y` selects two-sided normal correction via `gl_FrontFacing`.
   - Preview RGB retains the historical dark color, while preview opacity is an explicit 0.50 placeholder. It is not a 120D optical measurement and is not inferred from denier.

4. **Per-pass profiling**
   - Four timestamp queries per frame slot represent opaque start/end and transparent HOSIERY start/end.
   - GPU p50/p95/p99 samples are bounded to 120 and collected only after the owning frame-slot fence.
   - A separate `SILK_DEBUG`-only CPU command-recording metric covers the HOSIERY draw loop; Release builds do not receive the timing field or query commands.
   - The prior whole-frame CPU command-record metric remains intact.

5. **Regression/checker coverage**
   - Added camera-order host fixtures in `tests/android/android_core_app_test.c`.
   - Extended `scripts/check_android_env.sh` to inspect ordering, range/material/side validation, cull variants, alpha blend, depth-write state, two-sided normals and separate GPU/CPU profiling scopes.
   - Removed a duplicate opaque-end timestamp write found during source readback.

## Recursive impact review

- No change was made to the authoritative stocking/skirt/body solvers, fixed-step equations, picker, NativeActivity touch routing or pointer capture. Existing quaternion camera controls retain their user-visible interaction behavior.
- `SilkCamera` now stores `yaw_radians`: initialization sets zero and yaw input updates it with wrapped accumulation; pitch, roll, pan and zoom do not alter the tracked world-up heading. This keeps HOSIERY ordering defined at pitch poles.
- Geometry inventory, packed mesh ranges, GPU buffer layout, descriptor-set layout, frame UBO, shader vertex inputs and push-constant size remain ABI-v1; no new translation unit or Android.mk source entry was required.
- Opaque rendering retains depth writes. Transparent HOSIERY is separately ordered and uses depth-test/no-depth-write source-over blend state.
- Transparent pipeline handles are destroyed before their dependent pipeline layout, shader modules and render pass. Partial pipeline creation has explicit rollback.
- Query pools are frame-slot-owned; the frame waits for the slot fence before collecting the completed values or reusing/resetting its pool. No steady-state queue/device idle call was introduced.
- Vulkan permits `vkCmdWriteTimestamp` inside a render-pass instance; see the Vulkan Reference Page:
  https://docs.vulkan.org/refpages/latest/refpages/source/vkCmdWriteTimestamp.html.
- The current shader has not been upgraded to consume UV, wale, stretch, textile texture or yarn/fiber data. Shadow integration, measured optical transmission/coverage, sRGB/color-space validation and fixed-scene image comparison remain open. The 0.50 alpha is only a preview placeholder.

## Documentation changes

- Updated `docs/android/WORK_STATUS.md` with the current renderer source state and the user's previous build/device evidence; appended this work slice and its explicit validation boundary.
- Updated `docs/android/IMPLEMENT_PLAN.md` Phase 4–6 and HOSIERY transparency plan status.
- Replaced the outdated transparent-mesh-skipped description in `docs/android/IMPLEMENT_DETAIL.md` §22.11 with current pipeline, draw ordering, ABI and profiling details.
- Replaced this file as the current last-work report.

## Verification and limitations

- GitHub source was read back after each commit. The static checker was extended in source, but the full checker and its Bash syntax were not executed in this environment.
- Host regression tests were added but not executed.
- No MSYS2 CLANG64, pinned Android NDK/SDK build environment, `adb`, connected device or Vulkan validation-layer runtime was available to this execution.
- Therefore no Debug/Release NDK build, APK packaging/signing, install/launch, current-HEAD screenshot or Vulkan validation result is claimed.
- `tests/compile.log`, `tests/debug.log` and `tests/test_draw_debug1.jpg` were read but not modified.

## Commits

- `37cc03aec0f7879bcf13799f608933b148887ecc` — legacy camera-relative hosiery order and host test.
- `3201d69024a16fef29b555bf909ddde875c605f1` — transparent double-sided pipeline variants.
- `da5e53745b1f3955d7fcb0074569a2b28f059ba4` — per-leg transparent draw integration.
- `11334b4db928529bb037527c7557331f29bd7a1b` — per-pass GPU and CPU profiling.
- `f99356736aa2a9a7f7ce83d93c2393efa3c6cbea` — separate query scopes and checker assertions.
- `2d482a7c98d1ecd0243a733aa91a850eba8ab3d8` — HOSIERY mesh identity and side-mapping validation.
- `eda6c52a7a8878db94bde7d98c1750fb5044a5ce` — track camera world-up yaw independently of pitch and add a pitch-pole ordering regression.
- `21bcfdb8bc1cc8bf1b3ffa26a80b286f83a08b10` — restore and update renderer implementation details and plan documentation.
- `44dca459039bde4082c0d2322624a37133ef03c6` — set transparent pipeline front-face classification for the negative-height Vulkan viewport.
