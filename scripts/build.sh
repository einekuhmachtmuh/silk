#!/usr/bin/env bash
set -euo pipefail

if [ "${MSYSTEM:-}" != "UCRT64" ]
then
    echo "Run this script from the MSYS2 UCRT64 terminal." >&2
    exit 2
fi

command -v gcc >/dev/null
command -v make >/dev/null
command -v objdump >/dev/null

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
    debug)
        make clean package DEBUG=1
        ;;
    clean)
        make clean
        ;;
    verify)
        make verify
        ;;
    *)
        echo "Usage: bash scripts/build.sh [release|debug|verify|clean]" >&2
        exit 2
        ;;
esac
