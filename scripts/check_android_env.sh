#!/usr/bin/env bash
set -euo pipefail

script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
repo_root="$(cd -- "$script_dir/.." && pwd)"
cd "$repo_root"

mode="${1:---build}"
case "$mode" in
	--environment-only|--build) ;;
	*)
		echo "Usage: bash scripts/check_android_env.sh [--environment-only|--build]" >&2
		exit 2
		;;
esac

fail() { echo "ERROR: $*" >&2; exit 2; }
warn() { echo "WARNING: $*" >&2; }
info() { echo "[android-env] $*"; }

[[ "${MSYSTEM:-}" == "UCRT64" ]] || fail "Run from the MSYS2 UCRT64 terminal (MSYSTEM=UCRT64)."
for tool in cygpath find grep sed head wc tr; do
	command -v "$tool" >/dev/null 2>&1 || fail "Required MSYS2 utility is missing: $tool"
done

to_unix_path() { cygpath -u "$1"; }

[[ -n "${NDK_ROOT:-}" ]] || fail "NDK_ROOT must point to the Android NDK root directory."
ndk_root="$(to_unix_path "$NDK_ROOT")"
[[ -f "$ndk_root/source.properties" ]] || fail "NDK_ROOT is not an NDK root (source.properties missing): $NDK_ROOT"

ndk_host_bin="$ndk_root/toolchains/llvm/prebuilt/windows-x86_64/bin"
for tool in clang.exe clang++.exe llvm-ar.exe llvm-strip.exe llvm-readelf.exe; do
	[[ -f "$ndk_host_bin/$tool" ]] || fail "NDK tool is missing: $ndk_host_bin/$tool"
done
ndk_revision="$(sed -n 's/^Pkg.Revision[[:space:]]*=[[:space:]]*//p' "$ndk_root/source.properties" | head -n 1)"
[[ -n "$ndk_revision" ]] || fail "Cannot read Pkg.Revision from NDK source.properties."
info "NDK_ROOT=$ndk_root"
info "NDK revision=$ndk_revision"
info "NDK Clang version:"
"$ndk_host_bin/clang.exe" --version | sed -n '1p'

sdk_value="${ANDROID_SDK_ROOT:-${ANDROID_HOME:-}}"
[[ -n "$sdk_value" ]] || fail "Set ANDROID_SDK_ROOT (or ANDROID_HOME) to the Android SDK root."
sdk_root="$(to_unix_path "$sdk_value")"
[[ -d "$sdk_root/platforms" ]] || fail "Android SDK root is invalid: $sdk_value"
[[ -f "$sdk_root/platforms/android-31/android.jar" ]] || fail "Android SDK Platform 31 is not installed under $sdk_root/platforms/android-31."
info "Android SDK=$sdk_root"

build_tools_found=0
for aapt2 in "$sdk_root"/build-tools/*/aapt2.exe; do
	if [[ -f "$aapt2" ]]; then build_tools_found=1; break; fi
done
[[ "$build_tools_found" -eq 1 ]] || fail "No Android SDK Build-Tools package containing aapt2.exe was found."

cmake_found=0
cmake_versions=()
for cmake_exe in "$sdk_root"/cmake/*/bin/cmake.exe; do
	[[ -f "$cmake_exe" ]] || continue
	cmake_dir="$(dirname "$cmake_exe")"
	[[ -f "$cmake_dir/ninja.exe" ]] || continue
	cmake_version="$(basename "$(dirname "$(dirname "$cmake_exe")")")"
	cmake_versions+=("$cmake_version")
	if [[ -n "${SILK_CMAKE_VERSION:-}" && "$cmake_version" == "$SILK_CMAKE_VERSION" ]]; then
		cmake_found=1
	fi
done
if [[ -n "${SILK_CMAKE_VERSION:-}" ]]; then
	[[ "$cmake_found" -eq 1 ]] || fail "Android SDK CMake $SILK_CMAKE_VERSION with its bundled ninja.exe is not installed."
	cmake_exe="$sdk_root/cmake/$SILK_CMAKE_VERSION/bin/cmake.exe"
	ninja_exe="$sdk_root/cmake/$SILK_CMAKE_VERSION/bin/ninja.exe"
	info "CMake version:"
	"$cmake_exe" --version | sed -n '1p'
	info "Ninja version:"
	"$ninja_exe" --version
else
	[[ "${#cmake_versions[@]}" -gt 0 ]] || fail "No Android SDK CMake package with bundled ninja.exe was found."
	warn "SILK_CMAKE_VERSION is unset; available SDK CMake packages: ${cmake_versions[*]}. Set it to the exact version pinned by Gradle."
fi

if [[ -n "${JAVA_HOME:-}" ]]; then
	java_home="$(to_unix_path "$JAVA_HOME")"
	java_exe="$java_home/bin/java.exe"
	javac_exe="$java_home/bin/javac.exe"
	[[ -f "$java_exe" ]] || fail "JAVA_HOME does not contain bin/java.exe: $JAVA_HOME"
	[[ -f "$javac_exe" ]] || fail "JAVA_HOME does not contain bin/javac.exe; a JDK, not only a JRE, is required."
else
	java_exe="$(command -v java || true)"
	javac_exe="$(command -v javac || true)"
	[[ -n "$java_exe" ]] || fail "java is not on PATH; set JAVA_HOME to a supported JDK."
	[[ -n "$javac_exe" ]] || fail "javac is not on PATH; a JDK, not only a JRE, is required."
fi
info "Java runtime:"
"$java_exe" -version 2>&1 | sed -n '1,3p'
info "Java compiler:"
"$javac_exe" -version

glsl_source_count="$(find shaders -type f \( -name '*.vert' -o -name '*.frag' -o -name '*.comp' -o -name '*.geom' -o -name '*.tesc' -o -name '*.tese' -o -name '*.glsl' \) 2>/dev/null | wc -l | tr -d ' ')"
if [[ "$glsl_source_count" -gt 0 ]]; then
	glslc_path="$(command -v glslc 2>/dev/null || true)"
	if [[ -z "$glslc_path" && -f "$ndk_root/shader-tools/windows-x86_64/glslc.exe" ]]; then
		glslc_path="$ndk_root/shader-tools/windows-x86_64/glslc.exe"
	fi
	[[ -n "$glslc_path" ]] || fail "GLSL sources exist but glslc is unavailable."
	spirv_val_path="$(command -v spirv-val 2>/dev/null || true)"
	if [[ -z "$spirv_val_path" && -n "${VULKAN_SDK:-}" ]]; then
		vulkan_sdk="$(to_unix_path "$VULKAN_SDK")"
		[[ -f "$vulkan_sdk/Bin/spirv-val.exe" ]] && spirv_val_path="$vulkan_sdk/Bin/spirv-val.exe"
	fi
	[[ -n "$spirv_val_path" ]] || fail "GLSL sources exist but spirv-val is unavailable."
	info "glslc=$glslc_path"
	info "spirv-val=$spirv_val_path"
else
	info "No Vulkan GLSL sources detected; shader tools are not build blockers yet."
fi

if [[ "$mode" == "--environment-only" ]]; then
	info "Environment checks passed. This does not prove an Android project can be built."
	exit 0
fi

[[ -f gradlew ]] || fail "Gradle Wrapper script gradlew is missing."
[[ -f gradle/wrapper/gradle-wrapper.jar ]] || fail "Gradle Wrapper JAR is missing."
[[ -f gradle/wrapper/gradle-wrapper.properties ]] || fail "Gradle Wrapper properties are missing."
[[ -f settings.gradle || -f settings.gradle.kts ]] || fail "Gradle settings.gradle(.kts) is missing."
[[ -f app/build.gradle || -f app/build.gradle.kts ]] || fail "Android app module app/build.gradle(.kts) is missing."

cmake_lists="$(find . -path './.git' -prune -o -path './.gradle' -prune -o -path '*/build' -prune -o -name CMakeLists.txt -print -quit)"
[[ -n "$cmake_lists" ]] || fail "CMakeLists.txt is missing; the Android native target has not been created."

gradle_files="$(find . -path './.git' -prune -o -path './.gradle' -prune -o -path '*/build' -prune -o \( -name '*.gradle' -o -name '*.gradle.kts' \) -print)"
[[ -n "$gradle_files" ]] || fail "No Gradle build scripts were found."
grep -q "externalNativeBuild" $gradle_files || fail "Gradle configuration does not declare externalNativeBuild."
grep -Eq "silkNdkRoot|NDK_ROOT|ndkPath" $gradle_files || fail "Gradle configuration does not consume NDK_ROOT."
grep -q "silkCmakeVersion" $gradle_files || fail "Gradle configuration does not consume silkCmakeVersion."
grep -q "silkDebugInstrumentation" $gradle_files || fail "Gradle configuration does not map silkDebugInstrumentation to SILK_DEBUG."
grep -q "silkBuildTests" $gradle_files || fail "Gradle configuration does not map silkBuildTests to native test targets."
grep -q "arm64-v8a" $gradle_files || fail "Gradle configuration must restrict the app ABI to arm64-v8a."
grep -q "android-31" $gradle_files || fail "Gradle/CMake configuration must target Android API 31."
grep -q "SILK_DEBUG" "$cmake_lists" || fail "CMakeLists.txt must define/use the SILK_DEBUG option."
grep -q "SILK_BUILD_TESTS" "$cmake_lists" || fail "CMakeLists.txt must define/use the SILK_BUILD_TESTS option."
grep -q "verifyDebugNative" $gradle_files || fail "Gradle project must define :app:verifyDebugNative."
grep -q "verifyReleasePackage" $gradle_files || fail "Gradle project must define :app:verifyReleasePackage."
[[ -n "${SILK_CMAKE_VERSION:-}" ]] || fail "Set SILK_CMAKE_VERSION to the exact CMake version pinned by Gradle."

info "Project prerequisites found. Gradle Wrapper will verify JDK/Gradle/AGP compatibility."
info "Environment and project checks passed; this checker has not run a build."
