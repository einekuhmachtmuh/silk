#!/usr/bin/env bash
set -euo pipefail

script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
repo_root="$(cd -- "$script_dir/.." && pwd)"
source "$script_dir/test_host_common.sh"
silk_test_configure_compiler
compiler="$SILK_TEST_COMPILER"

build_dir="$(mktemp -d "${TMPDIR:-/tmp}/silk-android-touch.XXXXXX")"
trap 'rm -rf "$build_dir"' EXIT

compiler_flags=(
	-std=c11
	-Wall
	-Wextra
	-Wpedantic
	-Werror
	-I"$repo_root/src"
)
compiler_flags+=( "${SILK_TEST_SANITIZER_FLAGS[@]}" )

"$compiler" "${compiler_flags[@]}" \
	"$repo_root/src/math.c" \
	"$repo_root/src/camera.c" \
	"$repo_root/src/touch_gesture.c" \
	"$repo_root/tests/android/android_touch_gesture_test.c" \
	-lm \
	-o "$build_dir/android_touch_gesture_test"
"$build_dir/android_touch_gesture_test"
