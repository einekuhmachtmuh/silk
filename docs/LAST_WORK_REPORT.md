# Last Work Report — native-armv8-dev

Date: 2026-12-25

## Task

Investigate why `scripts/build.sh debug` stops before compilation according to the current `tests/compile.log`; add actionable failure diagnostics to the build scripts and document the requirement in the branch's core work prompt.

## Baseline and evidence

- Read `docs/WORK_PROMPT.txt`, this report, `docs/android/WORK_STATUS.md`, `tests/compile.log` and `tests/debug.log` before making changes.
- `tests/compile.log` currently contains prior CLANG64 host test results and an Android environment-check summary. Its final recorded lines identify the Windows host, NDK r30, SDK Platform 31 / Build-Tools 37.0.0, Java / keytool and NDK shader-tools directory. It contains no subsequent shader compiler invocation, SPIR-V validation, `ndk-build` invocation, C compiler/linker output, APK packaging output, explicit error or exit status.
- The log therefore narrows the observable stopping point to after the environment summary and before any recorded compilation. It does not identify the exact failing command or prove that the NDK compiler was reached.
- `tests/debug.log` is old and was not used as current runtime evidence. Neither historical log was modified.

## Root-cause assessment

The current evidence is insufficient to name a unique root cause. Source inspection shows that `scripts/build.sh` first invokes `scripts/check_android_env.sh --build`; the checker performs a large series of package metadata, source-presence, source-pattern, Android.mk and Application.mk consistency checks after printing its environment summary. The shader build and NDK build are later phases. Thus an early exit in this preflight region is a concrete candidate class, but the saved log lacks the failing line/status needed to distinguish it from shell-level termination or another unrecorded interruption.

The existing scripts used `set -euo pipefail` but had no general ERR trap, phase context or call-stack report. Explicit validation failures generally printed a reason, but an unexpected failing shell command could terminate the script without identifying the phase and source location. The available execution environment cannot reproduce the original Windows/MSYS2 invocation, so this is a diagnostics deficiency established by source inspection, not a proven explanation of the historical failure.

## Changes

1. `scripts/build.sh`
   - Enables ERR-trap inheritance and reports the failing phase, exit status, source file/line, failing command and Bash call stack.
   - Emits phase markers for environment/source preflight, GLSL/SPIR-V build, NDK compile/link, native output check, manifest/resource packaging, ZIP alignment, signing and final APK verification.
   - Retains the original failing exit status and does not replace tool output with a success result.

2. `scripts/check_android_env.sh`
   - Adds equivalent ERR-trap diagnostics for unexpected shell command failures.
   - Labels host/toolchain, NDK, SDK/Build-Tools, Java/keytool, shader-tool, package metadata and source/build-graph validation phases.
   - Makes explicit validation errors include the active phase. When this child script fails, the parent build script also reports the child command and status.

3. `docs/WORK_PROMPT.txt`
   - Adds a core rule requiring phase-aware diagnostics, preservation of real stdout/stderr and exit status, call-site information, secret redaction, and truthful `tests/compile.log` evidence.

4. `docs/android/WORK_STATUS.md`
   - Adds §35 to record the observed log boundary, the diagnosis limits, script changes and unperformed validation.

## Impact review

Changes are limited to the two Android build scripts and the work prompt/status/report documentation. No C source, Android.mk/Application.mk build graph, shader, package metadata, APK, device logger or historical test log was changed. The new diagnostics are intended to expose failures; they do not change the compiler flags, NDK revision, SDK selection, ABI, shader target or packaging contents.

The ERR trap reports the command text from Bash's `BASH_COMMAND` and does not enable global xtrace. The script's signing invocations refer to secrets through environment variables rather than embedding their values in the command text; diagnostics must still be reviewed for secret leakage before adding further command tracing.

## Verification and limitations

Not performed:

- Reproduction of `bash scripts/build.sh debug` on the original MSYS2 CLANG64 host.
- `bash -n` on either changed script.
- `scripts/check_android_env.sh --build` or `--environment-only`.
- GLSL compilation, SPIR-V validation/reflection, NDK compilation/linking, APK packaging, alignment/signature verification.
- Host regression tests, installation or physical-device tests.

The current tool execution environment has no checkout of this repository, MSYS2 CLANG64, Android SDK/NDK or Windows PowerShell. GitHub source reads and commits were available, but they cannot substitute for executing the scripts in the target shell. Consequently, the diagnostic changes are committed but not yet syntax- or runtime-verified; the original precompile failure is not claimed to be fixed.

## Commits

- Build script diagnostics: [9bc28077cd8cbf01f43be91768d170f19337f1f2](https://github.com/einekuhmachtmuh/silk/commit/9bc28077cd8cbf01f43be91768d170f19337f1f2)
- Environment checker diagnostics: [41f8e36e5f67d714a18ecae77f157aa8650215d8](https://github.com/einekuhmachtmuh/silk/commit/41f8e36e5f67d714a18ecae77f157aa8650215d8)
- Core work prompt rule: [9108e154055aa2040a8983b854b1df18376a54bc](https://github.com/einekuhmachtmuh/silk/commit/9108e154055aa2040a8983b854b1df18376a54bc)
- Work status update: [013f7ea012ee9222c74cb13ebc307dfbd188596d](https://github.com/einekuhmachtmuh/silk/commit/013f7ea012ee9222c74cb13ebc307dfbd188596d)

This report replaces the previous `docs/LAST_WORK_REPORT.md` in full.
