# Last Work Report — native-armv8-dev

Date: 2026-12-25

## Work target

Investigate and correct the pre-build failure:

`HOSIERY back-face pipeline must blend and disable depth writes.`

Branch: `native-armv8-dev`

## Findings

- `scripts/build.sh:42` invokes `bash scripts/check_android_env.sh --build`; its nonzero status is correctly propagated.
- The failing predicate was the back-face assertion in
  `scripts/check_android_env.sh`. It searched for the fixed string
  `VK_CULL_MODE_FRONT_BIT, VK_TRUE, VK_FALSE`.
- `silk_vk_scene_graphics_pipeline_create_variant()` now receives arguments
  in this order: cull mode, front-face winding, blend enable, depth-write
  enable. Commit
  [44dca459039bde4082c0d2322624a37133ef03c6](https://github.com/einekuhmachtmuh/silk/commit/44dca459039bde4082c0d2322624a37133ef03c6)
  inserted `VK_FRONT_FACE_CLOCKWISE` between the cull mode and the two Boolean
  state arguments. It updated the front-face and clockwise-winding assertions,
  but left the original back-face assertion stale.
- The actual source is correct: both transparent HOSIERY calls pass
  `VK_TRUE` for blending and `VK_FALSE` for depth writes. The factory maps
  `blend_enabled` to `color_blend_attachment.blendEnable` and
  `depth_write_enabled` to `depth_stencil_info.depthWriteEnable`.
- Therefore this is a checker false negative caused by an outdated exact
  source predicate, not a Vulkan pipeline-state defect.

## Change

File changed:

- `scripts/check_android_env.sh`
  - Replaced the stale back-face predicate with the current full argument
    sequence:
    `VK_CULL_MODE_FRONT_BIT, VK_FRONT_FACE_CLOCKWISE, VK_TRUE, VK_FALSE`.
  - Removed the duplicate back-face assertion that previously checked the
    same updated sequence separately.
  - Added an assertion that `blend_enabled` is assigned to
    `color_blend_attachment.blendEnable`; retained the explicit depth-write
    mapping assertion.

Source commit:

- [db251a604a7bc3d4394f16048d3ec8143bcb7108](https://github.com/einekuhmachtmuh/silk/commit/db251a604a7bc3d4394f16048d3ec8143bcb7108) — Fix stale HOSIERY back-face pipeline assertion.

No Vulkan renderer source, header, Android.mk, shader, ABI, draw order,
simulation, input, asset or packaging code was changed.

## Recursive impact review

- Verified the back-face pass culls front faces and the front-face pass culls
  back faces. Both use `VK_FRONT_FACE_CLOCKWISE` for the negative-height
  viewport, enable source-alpha blending, retain depth testing and disable
  depth writes.
- Verified the pipeline factory assignments and both call sites.
- Rechecked lifecycle ownership in `android_vulkan_smoke.c`: the pipeline
  pair is created after the render pass and shared dependencies exist;
  failure of the second pipeline destroys the first; teardown destroys both
  HOSIERY pipelines before the shared pipeline layout, shader modules and
  render pass.
- The opaque bootstrap pipeline and steady-state command/resource ownership
  are unchanged. `scripts/build.sh:42` remains unchanged.
- Appended §43 to `docs/android/WORK_STATUS.md`. Replaced this report in full.

## Verification and limitations

Executed:

1. Reproduced the old fixed-string assertion returning status 1 against the
   current factory-call signature.
2. Verified the corrected back-face assertion and existing front-face
   assertion match the source argument sequences.
3. Verified the blend-enable and depth-write parameter assignments are
   present.
4. Ran `bash -n` on the modified assertion block successfully.
5. Read back the committed checker and confirmed the branch ref advanced to
   the source-fix commit before the documentation commits.

Not executed:

- The complete `bash -n scripts/check_android_env.sh`.
- The complete `bash scripts/check_android_env.sh --build` preflight.
- Android NDK Debug/Release compilation, APK packaging/signing, device
  installation/launch, Vulkan validation layers or a current-source device
  render.

This execution has no local repository checkout or pinned MSYS2 CLANG64,
Android NDK and SDK environment. The focused assertion tests establish that
the previous false negative is corrected at source level; they do not prove
that the complete preflight or Android build passes.

`tests/compile.log` (114 lines) and `tests/debug.log` (187 lines) were read
in full and left unchanged. They are historical evidence for earlier source
snapshots and do not validate the current checker change or current transparent
HOSIERY rendering.
