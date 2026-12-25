# Last Work Report — native-armv8-dev

Date: 2026-12-25

## Task

Investigate why `scripts/build.sh debug` exits before compilation according to the current `tests/compile.log`; correct the cause, add detailed error reporting, and document the rule in the branch's core work prompt.

## Baseline and evidence

- Read `docs/WORK_PROMPT.txt`, this report, `docs/android/WORK_STATUS.md`, `tests/compile.log` and `tests/debug.log` before changes.
- The current `tests/compile.log` contains prior CLANG64 host test results and Android environment-check output. Its final lines list the Windows host, NDK r30, SDK Platform 31 / Build-Tools 37.0.0, Java / keytool and NDK shader-tools directory. It contains no shader compiler invocation, SPIR-V validation, `ndk-build`, C compiler/linker output, APK packaging output, explicit error or exit status.
- The current `tests/debug.log` is old and was not used as current runtime evidence. Neither log was modified in this task.

## Confirmed root cause

The environment checker contained this stale source expectation:

- It searched for `silk_android_vulkan_create_frame_commands()`.
- The current `src/renderer/vulkan/android_vulkan_smoke.c` no longer defines/calls that function; the frame-slot refactor uses `silk_android_vulkan_create_frame_slots()`.
- The checker obtained the line number using a `grep | tail | cut` command substitution. With `set -euo pipefail`, the missing grep match made the assignment return nonzero. Bash exited immediately, before the following explicit empty-value guard could print its intended error.
- This exactly explains the observed stopping point: the environment summary had already been printed, but the source-consistency phase exited before shader compilation or NDK compilation, with no useful diagnostic.

The stale expectation is now changed to `silk_android_vulkan_create_frame_slots()`. All seven grep-based line-number command substitutions now tolerate no-match status long enough for the explicit guard to report the missing source anchor. The checker variable and diagnostic wording now refer to frame-slot setup.

## Changes

1. `scripts/check_android_env.sh`
   - Corrected the stale frame-command expectation to the current frame-slot function.
   - Made grep line-number lookups non-fatal at the assignment boundary; the following explicit guard now owns the failure and prints a useful error.
   - Added phase-aware ERR diagnostics for unexpected shell failures: phase, exit status, source file/line, failing command and Bash call stack.
   - Added phase labels for host/toolchain, NDK, SDK/Build-Tools, Java/keytool, shader tools, package metadata and source/build-graph checks.

2. `scripts/build.sh`
   - Added inherited ERR-trap diagnostics with phase, exit status, source file/line, failing command and call stack.
   - Added phase markers for environment/source preflight, shader/SPIR-V build, NDK compile/link, native output check, manifest/resource packaging, ZIP alignment, signing and final APK verification.
   - Preserves failing tool status and inherited stdout/stderr; it does not silently convert failures to success.

3. `docs/WORK_PROMPT.txt`
   - Added the core requirement for detailed, phase-aware build diagnostics, preservation of real tool output and exit status, secret-safe reporting, and truthful compile-log evidence.

4. `docs/android/WORK_STATUS.md`
   - Added §35 with the confirmed root cause, correction and validation boundary.

## Impact review

Only the Android build scripts and work prompt/status/report documentation changed. No C source, Android.mk/Application.mk, shader, package metadata, APK, device logger or historical log was modified. The fix updates a stale static source check and its failure path; it does not change compiler flags, NDK revision, SDK selection, ABI, shader target or APK contents.

The error handlers do not enable global xtrace. The signing commands pass secrets via environment-variable references; diagnostic output must continue to avoid printing expanded secret values.

## Verification and limitations

Source-level checks performed through the repository API confirm:

- The old frame-command name is absent from the current smoke source.
- The replacement frame-slot function and its call site exist.
- The smoke call order is swapchain creation, graphics-pipeline creation, then frame-slot creation, matching the checker ordering requirement.
- The seven grep line-number assignments now tolerate missing matches so their explicit guard can run.
- The core prompt, work status and report contain the corresponding requirements and findings.

Not performed:

- `bash -n` on either changed script.
- Running `scripts/check_android_env.sh --build` or `--environment-only`.
- GLSL compilation, SPIR-V validation/reflection, NDK compilation/linking, APK packaging, alignment/signature verification.
- Host regression tests, installation or physical-device tests.

The current execution environment has no repository checkout, MSYS2 CLANG64, Android SDK/NDK or Windows PowerShell. Thus the static root cause is identified and corrected in source, but the correction has not been Bash- or runtime-verified, and no new APK build PASS is claimed. The next required verification is to run `bash scripts/build.sh debug` in the project's MSYS2 CLANG64 environment and commit the resulting genuine `tests/compile.log`.

## Commits

- Build script diagnostics: [9bc28077cd8cbf01f43be91768d170f19337f1f2](https://github.com/einekuhmachtmuh/silk/commit/9bc28077cd8cbf01f43be91768d170f19337f1f2)
- Environment checker diagnostics: [41f8e36e5f67d714a18ecae77f157aa8650215d8](https://github.com/einekuhmachtmuh/silk/commit/41f8e36e5f67d714a18ecae77f157aa8650215d8)
- Stale frame-slot preflight correction: [b8a596d208cf0bde44f25c888eee5ed03a3ba8c2](https://github.com/einekuhmachtmuh/silk/commit/b8a596d208cf0bde44f25c888eee5ed03a3ba8c2)
- Frame-slot checker naming cleanup: [cf4c6b69567e656d19821108333e72502ed35049](https://github.com/einekuhmachtmuh/silk/commit/cf4c6b69567e656d19821108333e72502ed35049)
- Core work prompt rule: [9108e154055aa2040a8983b854b1df18376a54bc](https://github.com/einekuhmachtmuh/silk/commit/9108e154055aa2040a8983b854b1df18376a54bc)
- Work status update: [f658f1c13bf1e67b0da21a510bb3b5fc5e629355](https://github.com/einekuhmachtmuh/silk/commit/f658f1c13bf1e67b0da21a510bb3b5fc5e629355)

This report replaces the previous `docs/LAST_WORK_REPORT.md` in full.
