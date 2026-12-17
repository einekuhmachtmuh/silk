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
	release|debug)
		if [ "$#" -gt 1 ]
		then
			echo "Usage: bash scripts/build.sh [release|debug|test|verify [release|debug]|clean]" >&2
			exit 2
		fi
		make MODE="$mode" clean package
		;;
	test)
		if [ "$#" -gt 1 ]
		then
			echo "Usage: bash scripts/build.sh [release|debug|test|verify [release|debug]|clean]" >&2
			exit 2
		fi
		make MODE=debug test
		;;
	verify)
		verify_mode=release
		if [ "$#" -gt 1 ]
		then
			verify_mode="$2"
		fi
		if [ "$#" -gt 2 ] || { [ "$verify_mode" != "release" ] && [ "$verify_mode" != "debug" ]; }
		then
			echo "Usage: bash scripts/build.sh [release|debug|test|verify [release|debug]|clean]" >&2
			exit 2
		fi
		make MODE="$verify_mode" verify
		;;
	clean)
		if [ "$#" -gt 1 ]
		then
			echo "Usage: bash scripts/build.sh [release|debug|test|verify [release|debug]|clean]" >&2
			exit 2
		fi
		make clean
		;;
	*)
		echo "Usage: bash scripts/build.sh [release|debug|test|verify [release|debug]|clean]" >&2
		exit 2
		;;
esac
