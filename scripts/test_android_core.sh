#!/usr/bin/env bash
set -euo pipefail

script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
repo_root="$(cd -- "$script_dir/.." && pwd)"
compiler="${CC:-cc}"

command -v "$compiler" >/dev/null 2>&1 || {
	echo "C compiler not found: $compiler" >&2
	exit 2
}

build_dir="$(mktemp -d "${TMPDIR:-/tmp}/silk-android-core.XXXXXX")"
trap 'rm -rf "$build_dir"' EXIT

compiler_flags=(
	-std=c11
	-D_POSIX_C_SOURCE=200809L
	-DSILK_ANDROID_CORE_HOST_TEST=1
	-DSILK_DEBUG=0
	-Wall
	-Wextra
	-Wpedantic
	-Werror
	-pthread
	-I"$repo_root/src"
)
if [[ "${SILK_TEST_SANITIZERS:-0}" == "1" ]]; then
	compiler_flags+=( -fsanitize=address,undefined -fno-omit-frame-pointer )
fi

"$compiler" "${compiler_flags[@]}" \
	"$repo_root/src/body_pose.c" \
	"$repo_root/src/core_app.c" \
	"$repo_root/src/math.c" \
	"$repo_root/src/camera.c" \
	"$repo_root/src/profile.c" \
	"$repo_root/src/geometry.c" \
	"$repo_root/src/stocking.c" \
	"$repo_root/src/skirt.c" \
	"$repo_root/src/scene.c" \
	"$repo_root/src/renderer_pick.c" \
	"$repo_root/src/renderer_scene.c" \
	"$repo_root/src/renderer/vulkan/scene_geometry_pack.c" \
	"$repo_root/src/platform/android/android_jobs.c" \
	"$repo_root/tests/android/android_core_app_test.c" \
	-lm \
	-o "$build_dir/android_core_app_test"
"$build_dir/android_core_app_test"
