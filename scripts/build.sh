#!/usr/bin/env bash
set -euo pipefail

script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
repo_root="$(cd -- "$script_dir/.." && pwd)"
cd "$repo_root"

if [[ "$#" -ne 1 ]]; then
	echo "Usage: bash scripts/build.sh {debug|release|clean}" >&2
	exit 2
fi

mode="$1"
case "$mode" in
	clean)
		if [[ -f gradlew && -f gradle/wrapper/gradle-wrapper.jar ]]; then
			bash ./gradlew --no-daemon clean
		fi
		rm -rf build dist app/build app/.cxx
		exit 0
		;;
	debug|release) ;;
	*)
		echo "Usage: bash scripts/build.sh {debug|release|clean}" >&2
		exit 2
		;;
esac

bash scripts/check_android_env.sh --build

ndk_root="$(cygpath -u "$NDK_ROOT")"
ndk_root_windows="$(cygpath -w "$ndk_root")"

gradle_args=(
	--no-daemon
	--stacktrace
	"-PsilkNdkRoot=$ndk_root_windows"
	"-PsilkCmakeVersion=$SILK_CMAKE_VERSION"
	"-PsilkBuildMode=$mode"
)

if [[ "$mode" == "debug" ]]; then
	gradle_args+=(
		"-PsilkDebugInstrumentation=true"
		"-PsilkBuildTests=true"
		:app:assembleDebug
		:app:testDebugUnitTest
		:app:verifyDebugNative
	)
else
	gradle_args+=(
		"-PsilkDebugInstrumentation=false"
		"-PsilkBuildTests=false"
		:app:assembleRelease
		:app:verifyReleasePackage
	)
fi

# Gradle owns CMake configuration, Ninja invocation, NDK Clang and APK packaging.
bash ./gradlew "\${gradle_args[@]}"
