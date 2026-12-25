#!/usr/bin/env bash
set -euo pipefail

script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
repo_root="$(cd -- "$script_dir/.." && pwd)"
cd "$repo_root"
fail() { echo "ERROR: $*" >&2; exit 2; }

if [[ "$#" -ne 1 ]]; then
	echo "Usage: bash scripts/build_vulkan_shaders.sh <output-directory>" >&2
	exit 2
fi
[[ -n "${NDK_ROOT:-}" ]] || fail "NDK_ROOT must point to the pinned Android NDK."
[[ -n "${SILK_NDK_REVISION:-}" ]] || fail "SILK_NDK_REVISION must pin the shader compiler toolchain."

case "$(uname -s)" in
	MSYS*|MINGW*|CYGWIN*)
		[[ "${MSYSTEM:-}" == "CLANG64" ]] || fail "Use the MSYS2 CLANG64 environment (MSYSTEM=CLANG64)."
		command -v cygpath >/dev/null 2>&1 || fail "cygpath is required in MSYS2."
		ndk_root="$(cygpath -u "$NDK_ROOT")"
		shader_host=windows-x86_64
		executable_suffix=.exe
		;;
	Linux*)
		ndk_root="$NDK_ROOT"
		shader_host=linux-x86_64
		executable_suffix=
		;;
	*)
		fail "Unsupported shader build host: $(uname -s)"
		;;
esac

ndk_root="$(cd -- "$ndk_root" && pwd)"
ndk_revision="$(sed -n 's/^Pkg.Revision[[:space:]]*=[[:space:]]*//p' "$ndk_root/source.properties" | head -n 1)"
[[ "$ndk_revision" == "$SILK_NDK_REVISION" ]] ||
	fail "NDK revision $ndk_revision does not match SILK_NDK_REVISION=$SILK_NDK_REVISION."

tool_dir="$ndk_root/shader-tools/$shader_host"
glslc="$tool_dir/glslc$executable_suffix"
spirv_val="$tool_dir/spirv-val$executable_suffix"
[[ -f "$glslc" ]] || fail "NDK glslc is missing: $glslc"
[[ -f "$spirv_val" ]] || fail "NDK spirv-val is missing: $spirv_val"

out="$1"
mkdir -p "$out"
out="$(cd -- "$out" && pwd)"
vert_src="$repo_root/shaders/vulkan/scene.vert"
frag_src="$repo_root/shaders/vulkan/scene.frag"
vert_spv="$out/scene.vert.spv"
frag_spv="$out/scene.frag.spv"
[[ -f "$vert_src" && -f "$frag_src" ]] || fail "Scene GLSL pair is incomplete."

glslc_version="$("$glslc" --version 2>&1)"
validator_version="$("$spirv_val" --version 2>&1)"
"$glslc" --target-env=vulkan1.1 -o "$vert_spv" "$vert_src"
"$glslc" --target-env=vulkan1.1 -o "$frag_spv" "$frag_src"
"$spirv_val" --target-env vulkan1.1 "$vert_spv"
"$spirv_val" --target-env vulkan1.1 "$frag_spv"

python3 scripts/check_vulkan_shader_abi.py \
	--vertex "$vert_spv" \
	--fragment "$frag_spv" \
	--manifest "$out/scene-abi-manifest.txt" \
	--ndk-revision "$ndk_revision" \
	--glslc-version "$glslc_version" \
	--spirv-val-version "$validator_version"

echo "[vulkan-shaders] target=vulkan1.1; SPIR-V=1.3; NDK=$ndk_revision"
