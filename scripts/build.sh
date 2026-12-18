#!/usr/bin/env bash
set -euo pipefail

script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
repo_root="$(cd -- "$script_dir/.." && pwd)"
cd "$repo_root"

if [ "$#" -ne 1 ]; then
    echo "Usage: bash scripts/build.sh {debug|release|clean}" >&2
    exit 2
fi

mode="$1"

case "$mode" in
    clean)
        rm -rf build dist
        exit 0
        ;;
    debug|release)
        ;;
    *)
        echo "Usage: bash scripts/build.sh {debug|release|clean}" >&2
        exit 2
        ;;
esac

if [ "$(printenv MSYSTEM 2>/dev/null || true)" != "UCRT64" ]; then
    echo "Run scripts/build.sh from the MSYS2 UCRT64 terminal (MSYSTEM=UCRT64)." >&2
    exit 2
fi

for tool in gcc make objdump; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "Required UCRT64 build tool is missing: $tool" >&2
        exit 2
    fi
done

shader_compiler="${FXC:-}"
if [ -z "$shader_compiler" ]; then
    shader_compiler="$(command -v fxc.exe || command -v fxc || true)"
fi
if [ -z "$shader_compiler" ] || ! command -v "$shader_compiler" >/dev/null 2>&1; then
    echo "The Windows SDK legacy HLSL compiler (fxc.exe) is required. Set FXC to its executable path." >&2
    exit 2
fi

target="$(gcc -dumpmachine)"
if [ "$target" != "x86_64-w64-mingw32" ]; then
    echo "Expected x86_64 MinGW-w64 UCRT64 GCC; got: $target" >&2
    exit 2
fi

mkdir -p tests
make clean

if [ "$mode" = "debug" ]; then
    make FXC="$shader_compiler" DEBUG=1 OPT_LEVEL=-O0 TEST_OPT_LEVEL=-O2 test package verify
else
    make FXC="$shader_compiler" OPT_LEVEL=-O3 TEST_OPT_LEVEL=-O3 test package verify
fi
