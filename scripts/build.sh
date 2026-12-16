#!/usr/bin/env bash
set -euo pipefail

if [ "$(printenv MSYSTEM 2>/dev/null || true)" != "UCRT64" ]
then
	echo "Run this script from the MSYS2 UCRT64 terminal." >&2
	exit 2
fi

for tool in gcc make objdump
do
	if ! command -v "$tool" >/dev/null 2>&1
	then
		echo "Required build tool not found: $tool" >&2
		exit 2
	fi
done

target="$(gcc -dumpmachine)"
if [ "$target" != "x86_64-w64-mingw32" ]
then
	echo "Expected x86_64 MinGW-w64 UCRT64 GCC, got: $target" >&2
	exit 2
fi

mode=release
if [ "$#" -gt 0 ]
then
	mode="$1"
fi

case "$mode" in
	release)
		make clean package
		;;
	verify)
		make verify
		;;
	clean)
		make clean
		;;
	*)
		echo "Usage: bash scripts/build.sh [release|verify|clean]" >&2
		exit 2
		;;
esac
