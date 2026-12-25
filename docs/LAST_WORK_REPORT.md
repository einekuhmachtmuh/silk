# Last Work Report — native-armv8-dev

Date: 2026-12-25

## Task

Investigate and fix the user-reported `scripts/test_android_core.sh` compile error in `src/platform/android/android_jobs.c`:

```text
error: implicit declaration of function 'sysconf'
error: '_SC_NPROCESSORS_ONLN' undeclared
```

Target branch: `native-armv8-dev`.

## Findings

- The current `scripts/test_android_core.sh` compiles with `-std=c11` and already supplies `-D_POSIX_C_SOURCE=200809L`. Adding that macro again would not resolve the reported failure.
- The failing host is the project's supported MSYS2 UCRT64 environment. The Windows/UCRT toolchain used by that environment does not expose the POSIX `sysconf(_SC_NPROCESSORS_ONLN)` API declared by the Android/Bionic and Linux POSIX headers. The Android platform source had incorrectly assumed that every host compiling its POSIX pthread fixture also provides this CPU-count API.
- The saved branch `tests/compile.log` was read in full (142 lines). It is a prior Windows-host ndk-build session for Android arm64-v8a and records successful NDK compilation of `android_jobs.c`; it is not the new host regression invocation shown by the user.
- The saved branch `tests/debug.log` was read in full (155 lines). It contains the earlier Xiaomi Android 12/Vulkan smoke session and no evidence relevant to this host compile error.
- The legacy audit `docs/android/legacy/SILK_REF.md` §8.3 describes the original HTML simulation as JavaScript-main-thread work and the native worker pool as a native-side mechanism for independent CPU work. The fix does not alter that simulation contract, range semantics, or numerical algorithms.

## Implementation

### `src/platform/android/android_jobs.c`

- Guarded `#include <unistd.h>` with `#if !defined(_WIN32)`.
- Guarded the automatic `sysconf(_SC_NPROCESSORS_ONLN)` worker sizing with the same compile-time condition.
- Android/Bionic and Linux continue to compute the automatic worker count as online CPUs minus the two app/Game and Render owner slots, clamped by the existing worker maximum.
- MSYS2 UCRT64 does not compile or include the POSIX CPU-count query. With `worker_count == 0u`, it retains zero background workers and uses the existing caller-thread serial fallback.
- An explicit worker count remains unchanged; this preserves the host fixture's explicit pthread concurrency cases. No Win32 API was introduced into the Android backend.

### `scripts/check_android_env.sh`

Added static assertions that:
- the Android jobs source guards the POSIX API for Windows host compilation;
- the POSIX online-CPU query remains present for Android/Linux;
- both host runners retain `-D_POSIX_C_SOURCE=200809L` for POSIX declarations.

### Documentation

- `docs/android/IMPLEMENT_PLAN.md`: clarified platform-dependent automatic worker sizing and UCRT64 serial fallback.
- `docs/android/IMPLEMENT_DETAIL.md`: corrected the jobs integration description; Android entry initializes one explicit worker before core scene construction, and `scene.c` uses synchronous `silk_jobs_parallel_for`.
- `docs/android/WORK_STATUS.md`: added section 30 with root cause, impact review, and verification boundaries.
- Replaced this report with the current task record.

## Recursive impact review

- `src/platform/android/android_entry.c` calls `silk_jobs_init(1u)` before core scene initialization. That explicit Android configuration is unaffected.
- `src/scene.c` uses the existing synchronous `silk_jobs_parallel_for` API; its join/barrier and disjoint-range contract is unchanged.
- `src/jobs.h`, the Windows implementation `src/jobs.c`, the Android.mk source list, scene build order, renderer, Vulkan resources, assets, ABI, and physics code are unchanged.
- `tests/android/android_jobs_test.c` explicitly initializes one and two workers for concurrency coverage and later checks automatic `silk_jobs_init(0u)`. The existing automatic-sizing assertions already accept either an available pool or caller-thread fallback; the fixture was not changed.
- Both host runners already define the POSIX feature-test macro. The compile-time platform guard, rather than a changed runner flag, is the required fix.

## Changed files

- `src/platform/android/android_jobs.c`
- `scripts/check_android_env.sh`
- `docs/android/IMPLEMENT_PLAN.md`
- `docs/android/IMPLEMENT_DETAIL.md`
- `docs/android/WORK_STATUS.md`
- `docs/LAST_WORK_REPORT.md`

No changes to `tests/compile.log` or `tests/debug.log`.

## Verification

Static checks performed through repository source inspection:
- Confirmed the host runner supplies `_POSIX_C_SOURCE=200809L`.
- Confirmed the UCRT-specific branch excludes both `unistd.h` and `sysconf`.
- Confirmed Android/Linux retain the `sysconf` sizing expression.
- Confirmed the Android entry passes an explicit worker count and that the scene calls the synchronous jobs API.
- Confirmed the checker asserts both the platform guard and feature-test flags.

**Not executed:** MSYS2 UCRT64 host test runners, ASan/UBSan, Android environment checker, Android NDK Debug/Release builds, APK packaging, installation, or physical-device tests. This runtime does not contain a local checkout, MSYS2 UCRT64 compiler/shell, Android NDK/SDK, or adb. No compilation or test PASS is claimed.

## Next verification

```bash
./scripts/test_android_core.sh
./scripts/test_android_jobs.sh
SILK_TEST_SANITIZERS=1 ./scripts/test_android_core.sh
SILK_TEST_SANITIZERS=1 ./scripts/test_android_jobs.sh
bash scripts/check_android_env.sh --build
SILK_NDK_VERBOSE=1 bash scripts/build.sh debug
SILK_NDK_VERBOSE=1 bash scripts/build.sh release
```

The host run should demonstrate that UCRT64 no longer reports undeclared `sysconf`, while explicit pthread worker tests continue to run in parallel. The Android NDK build must separately confirm that the Bionic branch remains compilable.
