#!/usr/bin/env bash
set -euo pipefail

script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
repo_root="$(cd -- "$script_dir/.." && pwd)"
source "$script_dir/test_host_common.sh"
silk_test_configure_compiler
compiler="$SILK_TEST_COMPILER"

build_dir="$(mktemp -d "${TMPDIR:-/tmp}/silk-android-jobs.XXXXXX")"
trap 'rm -rf "$build_dir"' EXIT

compiler_flags=(
	-std=c11
	-D_POSIX_C_SOURCE=200809L
	-Wall
	-Wextra
	-Wpedantic
	-Werror
	-pthread
	-I"$repo_root/src"
)
compiler_flags+=( "${SILK_TEST_SANITIZER_FLAGS[@]}" )

"$compiler" "${compiler_flags[@]}" \
	"$repo_root/src/platform/android/android_jobs.c" \
	"$repo_root/tests/android/android_jobs_test.c" \
	-o "$build_dir/android_jobs_test"
"$build_dir/android_jobs_test"
