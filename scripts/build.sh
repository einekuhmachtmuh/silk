#!/usr/bin/env bash
set -euo pipefail

script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
repo_root="$(cd -- "$script_dir/.." && pwd)"
cd "$repo_root"

if [ "$#" -ne 1 ]; then
    echo "Usage: bash scripts/build.sh {debug|release|recover|clean}" >&2
    exit 2
fi

mode="$1"

case "$mode" in
    clean)
        rm -rf build dist
        rm -f tests/regarment.exe
        exit 0
        ;;
    debug|release|recover)
        ;;
    *)
        echo "Usage: bash scripts/build.sh {debug|release|recover|clean}" >&2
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

target="$(gcc -dumpmachine)"
if [ "$target" != "x86_64-w64-mingw32" ]; then
    echo "Expected x86_64 MinGW-w64 UCRT64 GCC; got: $target" >&2
    exit 2
fi

mkdir -p tests
make clean

if [ "$mode" = "recover" ]; then
    # Build and run only the CPU inverse-fit diagnostic. It does not pass the
    # blocked P2 production bake gate and is not included in dist/.
    # REGARMENT_ARGS lets image-fit candidates write to isolated output directories.
    make TEST_OPT_LEVEL=-O2 REGARMENT_ARGS="${REGARMENT_ARGS:-}" recover
elif [ "$mode" = "debug" ]; then
    # Keep the full persistent regression suite enabled after a PASS; a previous
    # successful run is evidence, not a reason to retire coverage.
    # Debug app keeps symbols and instrumentation while using production-level C optimization.
    # Regression executables stay at -O2 and run automatically through the test target.
    make DEBUG=1 OPT_LEVEL=-O3 TEST_OPT_LEVEL=-O2 test package verify
else
    # Release builds the app, mandatory runtime CSOs, package and PE audit only.
    # Do not build or run the standalone math/jobs/wool regression executables here.
    make OPT_LEVEL=-O3 TEST_OPT_LEVEL=-O3 package verify
fi
