#!/usr/bin/env bash
set -euo pipefail

script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
repo_root="$(cd -- "$script_dir/.." && pwd)"
compiler="${CC:-cc}"

command -v "$compiler" >/dev/null 2>&1 || {
	echo "C compiler not found: $compiler" >&2
	exit 2
}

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
if [[ "${SILK_TEST_SANITIZERS:-0}" == "1" ]]; then
	compiler_flags+=( -fsanitize=address,undefined -fno-omit-frame-pointer )
fi

"$compiler" "${compiler_flags[@]}" \
	"$repo_root/src/platform/android/android_jobs.c" \
	"$repo_root/tests/android/android_jobs_test.c" \
	-o "$build_dir/android_jobs_test"
"$build_dir/android_jobs_test"
