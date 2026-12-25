# Last Work Report — native-armv8-dev

Date: 2026-12-25

## Task

Fix the user-reported MSYS2 UCRT64 sanitizer link failure:

```text
ld.exe: cannot find -lasan
ld.exe: cannot find -lubsan
collect2.exe: error: ld returned 1 exit status
```

Target branch: `native-armv8-dev`.

## Investigation

- The error is from the POSIX host test build, not the Android NDK build. The selected UCRT64 GCC toolchain cannot locate the ASan/UBSan libraries requested by its sanitizer driver.
- This does not establish that every GCC distribution categorically lacks sanitizer support; it establishes that the current UCRT64 compiler/linker installation shown by the user lacks the required runtime libraries.
- MSYS2's Environments documentation distinguishes UCRT64 (`/ucrt64`, GCC) from CLANG64 (`/clang64`, LLVM/Clang); both use UCRT, but have separate toolchains and prefixes. It documents ASan support for its LLVM/Clang environments.
- The user-selected `mingw-w64-clang-x86_64-clang` package belongs to CLANG64 and depends on a matching `mingw-w64-clang-x86_64-compiler-rt` package. The live package index checked on 2026-12-25 showed version 23.1.8-1 for both. The compiler-rt file list includes `libclang_rt.asan_dynamic-x86_64.dll`, `libclang_rt.asan_dynamic-x86_64.dll.a`, `libclang_rt.asan_dynamic_runtime_thunk-x86_64.a`, and `libclang_rt.ubsan_standalone-x86_64.a`.
- Since UCRT64's normal PATH does not include `/clang64/bin`, selecting a CLANG64 compiler alone is insufficient: Windows also needs to find the ASan runtime DLL and the Clang64 toolchain DLL dependencies when launching the test executable.
- The current GitHub copy of `tests/compile.log` remains 142 lines and describes the previous Android NDK arm64-v8a build; it does not contain the user-pasted `-lasan`/`-lubsan` failure. `tests/debug.log` remains the previous 155-line Xiaomi Android 12 device session. Both were read completely and left untouched.

## Implementation

### Shared compiler/sanitizer setup

Added `scripts/test_host_common.sh`.

- Normal mode (`SILK_TEST_SANITIZERS=0`) continues to use `CC`, defaulting to `cc`.
- Sanitizer mode (`SILK_TEST_SANITIZERS=1`) selects `SILK_SANITIZER_CC` when explicitly set. Otherwise, on MSYS2 it prefers `/clang64/bin/clang.exe` (or `/clang64/bin/clang`), and then checks PATH for Clang.
- On MSYS2/MinGW, the helper requires the x86_64 MinGW Clang target, verifies the compiler-resolved ASan import library and MinGW ASan runtime-thunk archive, the UBSan standalone archive, and the CLANG64 ASan DLL, and prepends `${SILK_CLANG64_PREFIX:-/clang64}/bin` to PATH.
- Sanitizer flags are `-g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer`. This makes UBSan findings fail the test instead of merely printing a recoverable diagnostic.
- Runtime selection is delegated to the Clang driver. The script does not manually add GCC-style `-lasan` or `-lubsan`.

### Test runners and checker

Updated all three host runners to source the shared setup and append its sanitizer flag array:

- `scripts/test_android_core.sh`
- `scripts/test_android_jobs.sh`
- `scripts/test_android_touch.sh`

Updated `scripts/check_android_env.sh` to require the helper and all three runners, verify shared-helper wiring, and assert presence of Clang ASan/UBSan runtime checks, including the MinGW ASan runtime thunk.

### Documentation

Updated:

- `docs/WORK_PROMPT.txt`
- `docs/android/IMPLEMENT_PLAN.md`
- `docs/android/IMPLEMENT_DETAIL.md`
- `docs/android/WORK_STATUS.md`
- `docs/LAST_WORK_REPORT.md`

The documentation now distinguishes host Clang/ASan/UBSan evidence from Android NDK/Bionic validation, and records the package dependency and runtime DLL path.

## Recursive impact review

- The source lists and functional fixtures in all three host runners are unchanged. The normal non-sanitized compiler path still honours `CC`.
- Sanitizer mode intentionally requires Clang rather than silently falling back to GCC. `SILK_SANITIZER_CC` is the explicit compiler override; `SILK_CLANG64_PREFIX` may override the CLANG64 installation prefix.
- The core/jobs runners retain `-D_POSIX_C_SOURCE=200809L`; the earlier `_WIN32` guard around `unistd.h` and `sysconf` is unchanged. The touch runner retains its existing source list and does not gain a pthread dependency.
- No C source, test fixture, Android.mk, Application.mk, NDK compiler flags, Bionic runtime, simulation order, scene ABI, Vulkan object, shader, asset, APK packaging or device-debug path changed.
- These are POSIX host regression tests only. Clang/ASan/UBSan host success would not establish an Android/Bionic sanitizer build or device correctness.

## Changed files

- Added `scripts/test_host_common.sh`.
- Updated `scripts/test_android_core.sh`, `scripts/test_android_jobs.sh`, and `scripts/test_android_touch.sh`.
- Updated `scripts/check_android_env.sh`.
- Updated `docs/WORK_PROMPT.txt`, `docs/android/IMPLEMENT_PLAN.md`, `docs/android/IMPLEMENT_DETAIL.md`, `docs/android/WORK_STATUS.md`, and this report.
- Did not modify `tests/android/*.c`, `tests/compile.log`, or `tests/debug.log`.

## Verification and limitations

- Static repository review confirmed all three runners source the shared helper and use the common sanitizer flags; their test source lists remain unchanged. The environment-checker assertions and relevant documentation were reviewed.
- `bash -n` passed for a temporary copy of the latest `scripts/test_host_common.sh` and all three updated host runners using Linux Bash. The latest helper was also sourced on Linux with `SILK_TEST_SANITIZERS=1`; it selected the installed Clang and emitted the expected ASan/UBSan flags. This is not a MinGW cross-link or Windows runtime test and does not validate MSYS2 compiler-rt availability or ASan DLL loading.
- This execution environment has no local repository checkout, MSYS2 shell, CLANG64 compiler/linker, `compiler-rt`, Windows executable loader, or Android NDK/SDK/adb. Therefore all three host runners, ASan/UBSan runs, `scripts/check_android_env.sh`, Android Debug/Release builds, APK packaging, and device tests were not executed.
- No compile/test/device PASS is claimed. The user's linker failure is captured from the supplied terminal output, not from a modified repository log.

## MSYS2/Clang references checked

1. MSYS2, **Environments**: https://www.msys2.org/docs/environments/
2. MSYS2 Packages, **mingw-w64-clang-x86_64-clang**: https://packages.msys2.org/packages/mingw-w64-clang-x86_64-clang?repo=clang64
3. MSYS2 Packages, **mingw-w64-clang-x86_64-compiler-rt**: https://packages.msys2.org/packages/mingw-w64-clang-x86_64-compiler-rt?repo=clang64
4. LLVM/Clang, **AddressSanitizer**: https://clang.llvm.org/docs/AddressSanitizer.html
5. LLVM/Clang, **UndefinedBehaviorSanitizer**: https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html

## Next verification

```bash
SILK_TEST_SANITIZERS=1 ./scripts/test_android_core.sh
SILK_TEST_SANITIZERS=1 ./scripts/test_android_jobs.sh
SILK_TEST_SANITIZERS=1 ./scripts/test_android_touch.sh
bash scripts/check_android_env.sh --build
```

In UCRT64, the scripts should select `/clang64/bin/clang.exe` automatically when the CLANG64 package is installed. To select it explicitly, set `SILK_SANITIZER_CC=/clang64/bin/clang.exe`. Confirm the tests link through Clang's compiler-rt and can load `libclang_rt.asan_dynamic-x86_64.dll` at runtime.