# Last Work Report — native-armv8-dev

Date: 2026-12-25

## Scope and repository state

- Read `docs/WORK_PROMPT.txt`, prior `docs/LAST_WORK_REPORT.md`, `docs/android/WORK_STATUS.md`, and the complete saved `tests/compile.log` / `tests/debug.log` before modifying files.
- Target branch: `native-armv8-dev`.
- Investigated the reported checker error and the official Android NDK documentation plus the pinned NDK r30 make implementation.
- Kept the project C optimization target at `-O3`; moved it from module-specific `Android.mk` flags to project-wide C-only `Application.mk` flags.

## Root cause

The previous `scripts/check_android_env.sh` scanned the entire `android/jni/Android.mk` file for lower optimization flags. Its grep also matched comments. The source comment documented NDK mode defaults using the tokens `-O0` and `-O2`, which caused the checker to emit:

`ERROR: Android.mk must not append a lower C optimization level after -O3.`

This was a checker false positive, not a Clang/NDK prohibition of `-O3`.

## Optimization decision

Retain C `-O3` through:

```make
# android/jni/Application.mk
APP_CONLYFLAGS += -O3
```

The official Android NDK documentation supports this location and scope:

Android Developers, **Android.mk** — https://developer.android.com/ndk/guides/android_mk.html

> “Try not to change the optimization/debugging level in your `Android.mk` file. The build system can handle this setting automatically for you, using the relevant information in the `Application.mk` file. Doing it this way allows the build system to generate useful data files used during debugging.”

Translation: 盡量不要在 `Android.mk` 檔案中變更最佳化／除錯等級。Build system 可以依據 `Application.mk` 中的相關資訊自動處理這項設定；這樣做能讓 build system 產生除錯時有用的資料檔案。

Android Developers, **Application.mk** — https://developer.android.com/ndk/guides/application_mk

> “Flags to be passed for all C compiles in the project. These flags will not be used for C++ code.”

Translation: 這些旗標會傳給專案中所有 C compilation，但不會用於 C++ 程式碼。

Android Developers, **The ndk-build script** — https://developer.android.com/ndk/guides/ndk-build

> “Note: `NDK_DEBUG=0` is the equivalent of `APP_OPTIM=release`, and compiles with `-O2`. `NDK_DEBUG=1` is the equivalent of `APP_OPTIM=debug` in `Application.mk`, and compiles with `-O0`.”

Translation: `NDK_DEBUG=0` 等同於 `APP_OPTIM=release`，並以 `-O2` 編譯。`NDK_DEBUG=1` 等同於 `Application.mk` 的 `APP_OPTIM=debug`，並以 `-O0` 編譯。

NDK r30 implementation source, **build/core/definitions.mk** — https://android.googlesource.com/toolchain/prebuilts/ndk/r30/+/refs/heads/androidx-lifecycle-release/build/core/definitions.mk

NDK r30 implementation source, **build/core/setup-app.mk** — https://android.googlesource.com/toolchain/prebuilts/ndk/r30/%2B/refs/heads/androidx-lifecycle-release/build/core/setup-app.mk

`setup-app.mk` restores every variable listed in `NDK_APP_VARS` from `Application.mk` as its `NDK_APP_*` counterpart. NDK r30 `definitions.mk` lists `APP_CONLYFLAGS` as an optional application variable; the `ev-compile-c-source` template then places `NDK_APP_CONLYFLAGS` after `TARGET_CFLAGS` and before `LOCAL_CFLAGS` / `LOCAL_CONLYFLAGS`. The branch pins NDK revision `30.0.16248370`. Since this project does not add a later module-specific optimization flag, `APP_CONLYFLAGS += -O3` overrides the NDK's mode default while leaving `NDK_DEBUG` / debuggable mode selection intact. `APP_OPTIM` accepts `debug` or `release`, not a numeric level.

## Files changed

- `android/jni/Application.mk`: added `APP_CONLYFLAGS += -O3`.
- `android/jni/Android.mk`: removed module-specific `LOCAL_CFLAGS += -O3`; retained non-optimization mode-specific defines.
- `scripts/build.sh`: records the O3 source as `Application.mk:APP_CONLYFLAGS` and reports the project-wide C-only setting.
- `scripts/check_android_env.sh`: requires the Application.mk C-only O3 assignment; requires `APP_OPTIM` to remain unset; removes comments before checking that Android.mk contains no module-level optimization flags; verifies build-config provenance.
- `docs/android/BUILD_ENVIRONMENT.md`: documents the mode defaults, official recommendation, NDK r30 compiler flag order and verbose verification procedure.
- `docs/android/IMPLEMENT_DETAIL.md`: records the C-only project-level optimization policy in the build architecture.
- `docs/android/WORK_STATUS.md`: updates the current summary and records this correction in a new work section.
- `docs/LAST_WORK_REPORT.md`: replaced with this report.

## Verification and limitations

Static inspection of fetched branch files and the intended checker predicates was performed. The saved `tests/compile.log` (132 lines) is a previous Debug build/package log with no `V=1` command lines; it cannot establish the effective optimization arguments. The saved `tests/debug.log` is timestamped `2026-12-25T01:43:32Z` and records the earlier Xiaomi 22041219NY / Android 12 / Mali-G57 MC2 session; it predates this configuration change.

This environment has no checked-out repository, Android NDK, SDK/Build-Tools or adb. Therefore the shell checker, Debug/Release NDK builds, APK packaging, install/launch and physical-device test were not run. Neither evidence log was modified or regenerated. Do not treat this commit as a verified NDK build or device test.

## Next gate

Run:

```bash
bash scripts/check_android_env.sh --build
SILK_NDK_VERBOSE=1 bash scripts/build.sh debug
SILK_NDK_VERBOSE=1 bash scripts/build.sh release
```

Check that each C compile invocation ends with `-O3`. Then install the new Debug APK and generate a fresh device `debug.log` to confirm the build's runtime behavior.