# NDK native_app_glue warning-scope investigation and correction

Date: 2026-12-25
Branch: native-armv8-dev
Starting HEAD: 903a6c921261501f4a8f92ac771609b29db29ba6

## Finding

The complete 282-line tests/compile.log does not support classifying the
native_app_glue diagnostics as compilation errors. It records 26 Clang
warnings and no compiler error or make failure. The build creates the NDK
glue static archive and libsilk_android.so, then completes APK ZIP alignment,
v3 signing and final verification.

Warning classification:
- 2 -Wstrict-prototypes: android_native_app_glue.h:342 and
  android_native_app_glue.c:164 (legacy no-prototype declarations);
- 2 -Wunused-parameter: unused source parameters at lines 181 and 194;
- 22 -Wformat-pedantic: ANativeActivity *, ANativeWindow * and AInputQueue *
  passed directly to %p in NDK glue log statements.

The NDK glue compile command contains -Wall -Wextra -Wpedantic. Those flags
were supplied by global Application.mk:APP_CFLAGS, so they leaked from the
project module configuration into the imported NDK module. This is the
configuration defect; the NDK source is not our source.

## Changes

- android/jni/Application.mk: removed global APP_CFLAGS.
- android/jni/Android.mk: moved -std=c11 -Wall -Wextra -Wpedantic into
  silk_android's LOCAL_CFLAGS.
- scripts/check_android_env.sh: rejects global APP_CFLAGS and requires
  C11/warning flags on the app module.
- Updated docs/android/IMPLEMENT_PLAN.md, IMPLEMENT_DETAIL.md,
  WORK_STATUS.md and fully rewrote this report.

Project C sources retain C11, -Wall, -Wextra and -Wpedantic. Existing
-Werror=incompatible-pointer-types and global APP_CONLYFLAGS += -O3 remain.
The native_app_glue import, static link, -u ANativeActivity_onCreate,
NativeActivity entry point, Debug/Release definitions, ABI, linker libraries,
Vulkan, assets and APK packaging are unchanged. No NDK-owned source was
patched. The NDK header diagnostic pragma remains for the app translation
unit, which still includes that header under strict warning checks.

## Evidence

- [Complete build log](https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/tests/compile.log)
- [NDK module](https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/android/jni/Android.mk)
- [Application configuration](https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/android/jni/Application.mk)
- [Environment checker](https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/scripts/check_android_env.sh)
- [Work status](https://github.com/einekuhmachtmuh/silk/blob/native-armv8-dev/docs/android/WORK_STATUS.md)

The complete tests/debug.log (285 lines) was also read. It records an
Android 12/API 31 Xiaomi session ending normally and is unrelated to this
host compiler-warning issue. Neither saved log was modified.

## Verification boundary

This environment has GitHub access but no local MSYS2 CLANG64, pinned NDK,
Android SDK or adb. The modified checker, Bash syntax, NDK Debug/Release
builds and fresh compiler log were not run. The existing log proves that
the previous build succeeded with warnings; it cannot prove that this
configuration correction eliminates them. No build PASS is claimed.

Next, run the pinned MSYS2 CLANG64 + NDK r30 build. Verify that the
android_native_app_glue.c compile command no longer contains
-Wall -Wextra -Wpedantic while silk_android still contains
-std=c11 -Wall -Wextra -Wpedantic, then complete Debug and Release APK
builds. Only actual new tool output may replace tests/compile.log.
