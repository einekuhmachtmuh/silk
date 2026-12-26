#!/usr/bin/env bash
set -Eeuo pipefail

CHECK_PHASE="script startup"
silk_check_report_error() {
	local status="$1"
	local line="$2"
	local command_text="$3"
	trap - ERR
	printf '[android-env] ERROR phase=%s status=%s file=%s line=%s\n' \
		"${CHECK_PHASE:-unknown}" "$status" "${BASH_SOURCE[1]:-${BASH_SOURCE[0]:-unknown}}" "$line" >&2
	printf '[android-env] ERROR command=%s\n' "$command_text" >&2
	local frame
	for ((frame = 1; frame < ${#FUNCNAME[@]}; frame++)); do
		printf '[android-env] ERROR stack[%s]=%s at %s:%s\n' \
			"$frame" "${FUNCNAME[$frame]}" "${BASH_SOURCE[$frame]:-unknown}" "${BASH_LINENO[$((frame - 1))]:-0}" >&2
	done
	exit "$status"
}
trap 'silk_check_report_error "$?" "$LINENO" "$BASH_COMMAND"' ERR

script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
repo_root="$(cd -- "$script_dir/.." && pwd)"
cd "$repo_root"

mode="${1:---build}"
CHECK_PHASE="mode=$mode validation"
case "$mode" in
	--environment-only|--build) ;;
	*)
		echo "Usage: bash scripts/check_android_env.sh [--environment-only|--build]" >&2
		exit 2
		;;
esac

fail() { echo "[android-env] ERROR phase=$CHECK_PHASE: $*" >&2; exit 2; }
warn() { echo "WARNING: $*" >&2; }
info() { echo "[android-env] $*"; }
CHECKER_SCHEMA=10
info "checker schema=$CHECKER_SCHEMA; mode=$mode"

CHECK_PHASE="host and host-tool validation"
host_os="$(uname -s)"
case "$host_os" in
	MSYS*|MINGW*|CYGWIN*)
		host_kind=windows
		[[ "${MSYSTEM:-}" == "CLANG64" ]] || fail "Use the MSYS2 CLANG64 environment (MSYSTEM=CLANG64)."
		[[ -x /clang64/bin/clang.exe ]] || fail "MSYS2 CLANG64 clang.exe is missing: /clang64/bin/clang.exe"
		[[ -x /clang64/bin/clang++.exe ]] || fail "MSYS2 CLANG64 clang++.exe is missing: /clang64/bin/clang++.exe"
		command -v cygpath >/dev/null 2>&1 || fail "cygpath is required in MSYS2."
		command -v powershell.exe >/dev/null 2>&1 || fail "Windows PowerShell is required to invoke NDK/APK batch scripts."
		shader_host=windows-x86_64
		executable_suffix=.exe
		;;
	Linux*)
		[[ "$(uname -m)" == "x86_64" ]] || fail "Linux host must be x86_64; found $(uname -m)."
		host_kind=linux
		shader_host=linux-x86_64
		executable_suffix=
		;;
	*) fail "Unsupported build host: $host_os (supported: Linux x86_64 and MSYS2 CLANG64)." ;;
esac

for tool in find grep sed sort head zip unzip; do
	command -v "$tool" >/dev/null 2>&1 || fail "Required host utility is missing: $tool"
done

normalize_path() {
	if [[ "$host_kind" == windows ]]; then
		cygpath -u "$1"
	else
		printf '%s\n' "$1"
	fi
}

CHECK_PHASE="NDK root, revision and compiler validation"
[[ -n "${NDK_ROOT:-}" ]] || fail "NDK_ROOT must point to the Android NDK root directory."
ndk_root="$(normalize_path "$NDK_ROOT")"
native_app_glue_mk="$ndk_root/sources/android/native_app_glue/Android.mk"
[[ -f "$native_app_glue_mk" ]] || fail "Pinned NDK native_app_glue Android.mk is missing."
grep -Fq 'LOCAL_EXPORT_LDFLAGS := -u ANativeActivity_onCreate' "$native_app_glue_mk" || fail "Pinned NDK native_app_glue must retain ANativeActivity_onCreate through its exported linker flag; app_dummy is not a substitute."
[[ -f "$ndk_root/source.properties" ]] || fail "NDK_ROOT is not an NDK root (source.properties missing): $NDK_ROOT"
ndk_revision="$(sed -n 's/^Pkg.Revision[[:space:]]*=[[:space:]]*//p' "$ndk_root/source.properties" | head -n 1)"
[[ -n "$ndk_revision" ]] || fail "Cannot read NDK Pkg.Revision."
if [[ -n "${SILK_NDK_REVISION:-}" ]]; then
	[[ "$ndk_revision" == "$SILK_NDK_REVISION" ]] || fail "Installed NDK revision $ndk_revision does not match SILK_NDK_REVISION=$SILK_NDK_REVISION."
elif [[ "$mode" == "--build" ]]; then
	fail "Set SILK_NDK_REVISION to the exact Pkg.Revision recorded in NDK_ROOT/source.properties."
else
	warn "SILK_NDK_REVISION is unset; environment-only check is not pinned to a reproducible NDK revision."
fi

if [[ "$host_kind" == windows ]]; then
	ndk_build="$ndk_root/ndk-build.cmd"
	ndk_host_bin="$ndk_root/toolchains/llvm/prebuilt/windows-x86_64/bin"
	for tool in clang.exe clang++.exe llvm-ar.exe llvm-strip.exe llvm-readelf.exe; do
		[[ -f "$ndk_host_bin/$tool" ]] || fail "NDK host tool is missing: $ndk_host_bin/$tool"
	done
else
	ndk_build="$ndk_root/ndk-build"
	ndk_host_bin="$ndk_root/toolchains/llvm/prebuilt/linux-x86_64/bin"
	for tool in clang clang++ llvm-ar llvm-strip llvm-readelf; do
		[[ -x "$ndk_host_bin/$tool" ]] || fail "NDK host tool is missing or not executable: $ndk_host_bin/$tool"
	done
fi
if [[ "$host_kind" == windows ]]; then
	[[ -f "$ndk_build" ]] || fail "NDK build driver is missing: $ndk_build"
else
	[[ -x "$ndk_build" ]] || fail "NDK build driver is missing or not executable: $ndk_build"
fi
info "Host=$host_kind"
info "NDK revision=$ndk_revision"
info "NDK clang: $ndk_host_bin/clang"

CHECK_PHASE="Android SDK and Build-Tools validation"
sdk_value="${ANDROID_SDK_ROOT:-${ANDROID_HOME:-}}"
[[ -n "$sdk_value" ]] || fail "Set ANDROID_SDK_ROOT (ANDROID_HOME is accepted as fallback)."
sdk_root="$(normalize_path "$sdk_value")"
[[ -f "$sdk_root/platforms/android-31/android.jar" ]] || fail "Android SDK Platform 31 is missing under: $sdk_root/platforms/android-31"

[[ -n "${SILK_BUILD_TOOLS_VERSION:-}" ]] || fail "Set SILK_BUILD_TOOLS_VERSION to the exact installed SDK Build-Tools version."
build_tools="$sdk_root/build-tools/$SILK_BUILD_TOOLS_VERSION"
[[ -d "$build_tools" ]] || fail "SDK Build-Tools $SILK_BUILD_TOOLS_VERSION is not installed."
if [[ "$host_kind" == windows ]]; then
	aapt2="$build_tools/aapt2.exe"
	zipalign="$build_tools/zipalign.exe"
	apksigner="$build_tools/apksigner.bat"
else
	aapt2="$build_tools/aapt2"
	zipalign="$build_tools/zipalign"
	apksigner="$build_tools/apksigner"
fi
for tool in "$aapt2" "$zipalign" "$apksigner"; do
	if [[ "$host_kind" == windows ]]; then
		[[ -f "$tool" ]] || fail "Android SDK Build-Tools executable is missing: $tool"
	else
		[[ -x "$tool" ]] || fail "Android SDK Build-Tools executable is missing or not executable: $tool"
	fi
done
info "Android SDK Platform=31"
info "Android Build-Tools=$SILK_BUILD_TOOLS_VERSION"

CHECK_PHASE="Java runtime and keytool validation"
if [[ -n "${JAVA_HOME:-}" ]]; then
	java_home="$(normalize_path "$JAVA_HOME")"
	if [[ "$host_kind" == windows ]]; then
		java_exe="$java_home/bin/java.exe"
		keytool_exe="$java_home/bin/keytool.exe"
	else
		java_exe="$java_home/bin/java"
		keytool_exe="$java_home/bin/keytool"
	fi
else
	java_exe="$(command -v java || true)"
	keytool_exe="$(command -v keytool || true)"
fi
if [[ "$host_kind" == windows ]]; then
	[[ -f "$java_exe" ]] || fail "Java runtime is missing; set JAVA_HOME to a JDK."
	[[ -f "$keytool_exe" ]] || fail "keytool is missing; a JDK is required for Debug APK signing."
else
	[[ -x "$java_exe" ]] || fail "Java runtime is missing or not executable; set JAVA_HOME to a JDK."
	[[ -x "$keytool_exe" ]] || fail "keytool is missing or not executable; a JDK is required for Debug APK signing."
fi
info "Java runtime=$java_exe"
info "Keytool=$keytool_exe"

CHECK_PHASE="shader compiler and SPIR-V validator validation"
command -v python3 >/dev/null 2>&1 || fail "Python 3 is required for SPIR-V ABI reflection."
shader_tool_dir="$ndk_root/shader-tools/$shader_host"
for shader_tool in glslc spirv-val; do
	shader_tool_path="$shader_tool_dir/$shader_tool$executable_suffix"
	if [[ "$host_kind" == windows ]]; then
		[[ -f "$shader_tool_path" ]] || fail "NDK shader tool is missing: $shader_tool_path"
	else
		[[ -x "$shader_tool_path" ]] || fail "NDK shader tool is missing or not executable: $shader_tool_path"
	fi
done
info "NDK shader tools=$shader_tool_dir"

if [[ "$mode" == "--environment-only" ]]; then
	info "Environment checks passed. No native compile or APK package was built."
	exit 0
fi

CHECK_PHASE="Android package metadata validation"
package_config="android/package.properties"
[[ -f "$package_config" ]] || fail "Android package configuration is missing: $package_config"
read_package_property() {
	local key="$1"
	local count
	count="$(grep -c "^$key=" "$package_config" || true)"
	[[ "$count" -eq 1 ]] || fail "$package_config must define $key exactly once."
	sed -n "s/^$key=//p" "$package_config"
}
android_application_id="$(read_package_property applicationId)"
android_abi="$(read_package_property abi)"
android_min_sdk="$(read_package_property minSdkVersion)"
android_target_sdk="$(read_package_property targetSdkVersion)"
android_version_code="$(read_package_property versionCode)"
android_version_name="$(read_package_property versionName)"
[[ "$android_application_id" =~ ^[A-Za-z][A-Za-z0-9_]*(\.[A-Za-z][A-Za-z0-9_]*)+$ ]] || fail "Invalid Android applicationId in $package_config."
[[ "$android_abi" == "arm64-v8a" ]] || fail "Only arm64-v8a is supported by this branch; found $android_abi."
[[ "$android_min_sdk" =~ ^[0-9]+$ && "$android_target_sdk" =~ ^[0-9]+$ ]] || fail "minSdkVersion/targetSdkVersion must be integers."
(( android_min_sdk >= 31 && android_target_sdk >= android_min_sdk )) || fail "Android SDK levels must satisfy minSdkVersion >= 31 and targetSdkVersion >= minSdkVersion."
[[ "$android_version_code" =~ ^[1-9][0-9]*$ ]] || fail "versionCode must be a positive integer."
[[ -n "$android_version_name" ]] || fail "versionName must not be empty."

CHECK_PHASE="repository source, assets and build-graph consistency checks"
[[ -d android/assets/shaders ]] || fail "android/assets/shaders is missing."
[[ -d android/assets/textures ]] || fail "android/assets/textures is missing."
[[ -d android/assets/data ]] || fail "android/assets/data is missing."
[[ -d shaders/vulkan ]] || fail "shaders/vulkan is missing."
[[ -d src/renderer/vulkan ]] || fail "src/renderer/vulkan is missing."
[[ -d tests/android ]] || fail "tests/android is missing."
[[ -f android/ASSETS.md ]] || fail "android/ASSETS.md is missing."

[[ -f android/assets/textures/rgba8_upload_probe.png ]] || fail "Debug AAsset texture-upload probe PNG is missing."
if ! python3 - android/assets/textures/rgba8_upload_probe.png <<'PY'
import pathlib
import re
import struct
import sys
import zlib

data = pathlib.Path(sys.argv[1]).read_bytes()
signature = b"\x89PNG\r\n\x1a\n"
if not data.startswith(signature):
    raise SystemExit(1)
offset = len(signature)
header = None
compressed = []
ended = False
while offset + 12 <= len(data):
    length = struct.unpack(">I", data[offset:offset + 4])[0]
    kind = data[offset + 4:offset + 8]
    end = offset + 8 + length
    if end + 4 > len(data):
        raise SystemExit(1)
    payload = data[offset + 8:end]
    crc = struct.unpack(">I", data[end:end + 4])[0]
    if (zlib.crc32(kind + payload) & 0xffffffff) != crc:
        raise SystemExit(1)
    if kind == b"IHDR":
        if header is not None or length != 13:
            raise SystemExit(1)
        header = struct.unpack(">IIBBBBB", payload)
    elif kind == b"IDAT":
        compressed.append(payload)
    elif kind == b"IEND":
        if length != 0:
            raise SystemExit(1)
        ended = True
        offset = end + 4
        break
    offset = end + 4
expected = bytes([0, 255, 0, 0, 0, 255, 0, 0, 0, 0, 0, 255, 255, 255, 255])
if (not ended or offset != len(data) or header != (2, 2, 8, 2, 0, 0, 0)):
    raise SystemExit(1)
scanlines = zlib.decompress(b"".join(compressed))
if scanlines != expected:
    raise SystemExit(1)

# Keep the C-side RGBA/BGRA fixtures byte-for-byte consistent with the PNG.
source = pathlib.Path("src/renderer/vulkan/android_vulkan_smoke.c").read_text(encoding="utf-8")
rgb_bytes = scanlines[1:7] + scanlines[8:14]
rgb_pixels = [rgb_bytes[index:index + 3] for index in range(0, len(rgb_bytes), 3)]
expected_rgba = bytes(channel for pixel in rgb_pixels for channel in (*pixel, 255))
expected_bgra = bytes(channel for pixel in rgb_pixels for channel in (pixel[2], pixel[1], pixel[0], 255))

def source_fixture(name):
    match = re.search(
        r"static const uint8_t\\s+" + re.escape(name) + r"\\[16\\]\\s*=\\s*\\{([^}]*)\\}",
        source,
        re.S,
    )
    if match is None:
        raise SystemExit(1)
    values = re.findall(r"0x([0-9a-fA-F]{2})u", match.group(1))
    if len(values) != 16:
        raise SystemExit(1)
    return bytes(int(value, 16) for value in values)

if source_fixture("expected_rgba") != expected_rgba:
    raise SystemExit(1)
if source_fixture("expected_bgra") != expected_bgra:
    raise SystemExit(1)
PY
then
	fail "Debug AAsset PNG and C-side RGBA/BGRA byte fixtures must match exactly."
fi
grep -Fq 'if [[ "$mode" == release && "$asset_relative" == "textures/rgba8_upload_probe.png" ]]; then' scripts/build.sh || fail "The AAsset upload probe must be excluded from Release APK staging."

[[ -f android/jni/Android.mk ]] || fail "android/jni/Android.mk is missing."
[[ -f android/jni/Application.mk ]] || fail "android/jni/Application.mk is missing."
[[ -f android/AndroidManifest.xml ]] || fail "android/AndroidManifest.xml is missing."
[[ -f src/platform/android/android_entry.c ]] || fail "Android native entry source is missing."
grep -Fq '#pragma clang diagnostic push' src/platform/android/android_entry.c || fail "The NDK native_app_glue diagnostic scope must push Clang diagnostics."
grep -Fq '#pragma clang diagnostic ignored "-Wstrict-prototypes"' src/platform/android/android_entry.c || fail "The NDK native_app_glue include must locally suppress its legacy strict-prototype declaration warning."
grep -Fq '#pragma clang diagnostic pop' src/platform/android/android_entry.c || fail "The NDK native_app_glue diagnostic scope must restore Clang diagnostics."
if grep -Eq 'app_dummy[[:space:]]*[(]' src/platform/android/android_entry.c; then fail "NativeActivity must not call the deprecated app_dummy function."; fi
grep -Fq 'LOCAL_STATIC_LIBRARIES := android_native_app_glue' android/jni/Android.mk || fail "Android.mk must retain the NDK native_app_glue static library."
grep -Fq '$(call import-module,android/native_app_glue)' android/jni/Android.mk || fail "Android.mk must import the NDK native_app_glue module."
[[ -f src/platform/android/android_input.c ]] || fail "Android native input adapter source is missing."
[[ -f src/platform/android/android_input.h ]] || fail "Android native input adapter header is missing."
[[ -f src/math.c ]] || fail "Portable math source is missing."
[[ -f src/camera.c && -f src/camera.h ]] || fail "Portable camera source/header is missing."
[[ -f src/touch_gesture.c && -f src/touch_gesture.h ]] || fail "Portable touch gesture source/header is missing."
[[ -f src/platform/android/android_jobs.c ]] || fail "Android POSIX pthread jobs source is missing."
[[ -f src/platform/android/android_image_decode.c && -f src/platform/android/android_image_decode.h ]] || fail "Android AImageDecoder source/header is missing."
grep -Fq 'android_image_decode.c' android/jni/Android.mk || fail "Android.mk must compile the AImageDecoder CPU image-decode module."
grep -Fq -- '-ljnigraphics' android/jni/Android.mk || fail "Android.mk must link the public NDK image-decoder library."
grep -Fq 'AAsset_getLength64' src/platform/android/android_image_decode.c || fail "Image decoding must enforce an encoded-AAsset size limit."
grep -Fq 'AImageDecoder_createFromAAsset' src/platform/android/android_image_decode.c || fail "Image decoding must use the caller-owned AAsset."
grep -Fq 'AImageDecoder_isAnimated' src/platform/android/android_image_decode.c || fail "Static material-image decoding must reject animated assets."
grep -Fq 'AImageDecoder_setAndroidBitmapFormat' src/platform/android/android_image_decode.c || fail "Image decoding must explicitly request RGBA_8888 output."
grep -Fq 'AImageDecoder_setUnpremultipliedRequired' src/platform/android/android_image_decode.c || fail "Image decoding must explicitly request straight-alpha output."
grep -Fq 'AImageDecoderHeaderInfo_getDataSpace' src/platform/android/android_image_decode.c || fail "Image decoding must preserve the source output dataspace."
grep -Fq 'AImageDecoder_getMinimumStride' src/platform/android/android_image_decode.c || fail "Image decoding must query the decoder's row stride."
grep -Fq 'AImageDecoder_decodeImage' src/platform/android/android_image_decode.c || fail "Image decoding must decode into caller-independent CPU memory."
grep -Fq 'AImageDecoder_delete' src/platform/android/android_image_decode.c || fail "Image decoding must release the decoder before returning."
grep -Fq 'if (image->pixels != NULL)' src/platform/android/android_image_decode.c || fail "Image decoding must not overwrite an existing caller-owned pixel buffer."

[[ -f src/renderer/vulkan/scene_texture_upload.c && -f src/renderer/vulkan/scene_texture_upload.h ]] || fail "Vulkan scene texture upload source/header is missing."
grep -Fq 'scene_texture_upload.c' android/jni/Android.mk || fail "Android.mk must compile the Vulkan scene texture upload module."
grep -Fq 'VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT' src/renderer/vulkan/scene_texture_upload.c || fail "Texture upload must query sampled-image format support."
grep -Fq 'VK_FORMAT_FEATURE_TRANSFER_DST_BIT' src/renderer/vulkan/scene_texture_upload.c || fail "Texture upload must query transfer-destination format support."
grep -Fq 'source->format != VK_FORMAT_B8G8R8A8_UNORM' src/renderer/vulkan/scene_texture_upload.c || fail "Texture upload must accept BGRA8 UNORM when the source bytes use BGRA order."
grep -Fq 'source->format != VK_FORMAT_B8G8R8A8_SRGB' src/renderer/vulkan/scene_texture_upload.c || fail "Texture upload must accept BGRA8 sRGB when the source bytes use BGRA order."
grep -Fq 'vkGetPhysicalDeviceImageFormatProperties' src/renderer/vulkan/scene_texture_upload.c || fail "Texture upload must query optimal image usage/extent support."
grep -Fq 'VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT' src/renderer/vulkan/scene_texture_upload.c || fail "Texture upload image usage must match the queried sampled transfer-destination contract."
grep -Fq 'vkCmdCopyBufferToImage' src/renderer/vulkan/scene_texture_upload.c || fail "Texture upload must copy staging-buffer pixels into the image."
grep -Fq 'VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL' src/renderer/vulkan/scene_texture_upload.c || fail "Texture upload must transition the image to transfer-destination layout."
grep -Fq 'VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL' src/renderer/vulkan/scene_texture_upload.c || fail "Texture upload must leave the image shader-readable."
grep -Fq 'vkFlushMappedMemoryRanges' src/renderer/vulkan/scene_texture_upload.c || fail "Non-coherent texture staging memory must be flushed."
grep -Fq 'VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT' src/renderer/vulkan/scene_texture_upload.c || fail "Texture upload must make transfer writes visible to fragment shader reads."
grep -Fq 'vkWaitForFences' src/renderer/vulkan/scene_texture_upload.c || fail "Texture upload must wait for its one-time submission before releasing staging resources."
grep -Fq 'upload_pending = VK_TRUE' src/renderer/vulkan/scene_texture_upload.c || fail "Texture upload must preserve resources when completion cannot be established."
grep -Fq 'vkQueueWaitIdle(texture destroy recovery)' src/renderer/vulkan/scene_texture_upload.c || fail "Pending texture upload cleanup must retry queue completion before releasing resources."

grep -B1 -F 'SilkVkSceneTexture pending_texture_upload;' src/renderer/vulkan/android_vulkan_smoke.c | grep -Fq '#if SILK_DEBUG' || fail "The retained texture-upload cleanup owner must be Debug-only."
grep -B1 -F 'static void silk_android_vulkan_texture_upload_smoke(void)' src/renderer/vulkan/android_vulkan_smoke.c | grep -Fq '#if SILK_DEBUG' || fail "The in-memory texture-upload smoke must be Debug-only."
texture_smoke_source="$(sed -n '/^static void silk_android_vulkan_texture_upload_smoke(void)/,/^#endif$/p' src/renderer/vulkan/android_vulkan_smoke.c)"
[[ -n "$texture_smoke_source" ]] || fail "The Debug texture-upload smoke source is missing."
grep -Fq 'static const uint8_t pixels[20]' <<< "$texture_smoke_source" || fail "Texture-upload smoke must use a bounded in-memory RGBA8 fixture."
grep -Fq '.row_stride_bytes = 12u' <<< "$texture_smoke_source" || fail "Texture-upload smoke must exercise padded source rows."
grep -Fq '.format = VK_FORMAT_R8G8B8A8_UNORM' <<< "$texture_smoke_source" || fail "Texture-upload smoke must choose an explicit RGBA8 format."
grep -Fq 'silk_vk_scene_texture_create(' <<< "$texture_smoke_source" || fail "Texture-upload smoke must invoke the real Vulkan upload owner."
grep -Fq 'silk_vk_scene_texture_destroy(&texture)' <<< "$texture_smoke_source" || fail "Texture-upload smoke must destroy its temporary sampled image."
grep -Fq 'pending_texture_upload = texture' <<< "$texture_smoke_source" || fail "Texture-upload smoke must retain an owner when cleanup cannot be proven."
grep -Fq 'TEXTURE_UPLOAD_SMOKE status=success' <<< "$texture_smoke_source" || fail "Texture-upload smoke must report success to the app-owned log."
grep -Fq 'TEXTURE_UPLOAD_SMOKE status=failed' <<< "$texture_smoke_source" || fail "Texture-upload smoke must report failure without claiming success."
grep -Fq 'silk_android_debug_log_event(message)' <<< "$texture_smoke_source" || fail "Texture-upload smoke status must reach the app-owned Debug log."

grep -B2 -F '#include "android_image_decode.h"' src/renderer/vulkan/android_vulkan_smoke.c | grep -Fq '#if SILK_DEBUG' || fail "The AImageDecoder dependency must be Debug-only in the Vulkan smoke."
grep -B1 -F 'static void silk_android_vulkan_texture_asset_upload_smoke(AAssetManager *asset_manager)' src/renderer/vulkan/android_vulkan_smoke.c | grep -Fq '#if SILK_DEBUG' || fail "The AAsset decode/upload smoke must be Debug-only."
texture_asset_smoke_source="$(sed -n '/^static void silk_android_vulkan_texture_asset_upload_smoke(AAssetManager \*asset_manager)/,/^#endif$/p' src/renderer/vulkan/android_vulkan_smoke.c)"
[[ -n "$texture_asset_smoke_source" ]] || fail "The Debug AAsset texture-upload smoke source is missing."
grep -Fq 'textures/rgba8_upload_probe.png' <<< "$texture_asset_smoke_source" || fail "The Debug AAsset smoke must use the fixed diagnostic PNG path."
grep -Fq 'AAssetManager_open(asset_manager, asset_path, AASSET_MODE_BUFFER)' <<< "$texture_asset_smoke_source" || fail "The Debug AAsset smoke must open its packaged asset through AAssetManager."
grep -Fq 'AAsset_close(asset)' <<< "$texture_asset_smoke_source" || fail "The AAsset must be closed after decode and on every early exit."
grep -Fq '.max_encoded_size_bytes = 4096u' <<< "$texture_asset_smoke_source" || fail "The AAsset decode smoke must enforce an encoded-byte limit."
grep -Fq '.max_width = 2u' <<< "$texture_asset_smoke_source" || fail "The AAsset decode smoke must enforce a width limit."
grep -Fq '.max_height = 2u' <<< "$texture_asset_smoke_source" || fail "The AAsset decode smoke must enforce a height limit."
grep -Fq '.max_decoded_size_bytes = 64u' <<< "$texture_asset_smoke_source" || fail "The AAsset decode smoke must enforce a decoded-byte limit."
grep -Fq 'silk_android_image_decode_asset(' <<< "$texture_asset_smoke_source" || fail "The AAsset smoke must exercise AImageDecoder through the bounded helper."
grep -Fq 'decoded.has_alpha' <<< "$texture_asset_smoke_source" || fail "The diagnostic RGB fixture alpha contract must be checked."
grep -Fq 'decoded.pixels_are_unpremultiplied' <<< "$texture_asset_smoke_source" || fail "The decoder straight-alpha contract must be checked."
grep -Fq 'expected_rgba[16]' <<< "$texture_asset_smoke_source" || fail "The Debug AAsset smoke must retain the expected RGBA byte fixture."
grep -Fq 'expected_bgra[16]' <<< "$texture_asset_smoke_source" || fail "The Debug AAsset smoke must retain the expected BGRA byte fixture."
grep -Fq 'rgba_match' <<< "$texture_asset_smoke_source" || fail "The Debug AAsset smoke must identify RGBA output bytes."
grep -Fq 'bgra_match' <<< "$texture_asset_smoke_source" || fail "The Debug AAsset smoke must identify BGRA output bytes."
grep -Fq 'decoded_format = VK_FORMAT_R8G8B8A8_UNORM' <<< "$texture_asset_smoke_source" || fail "RGBA bytes must select R8G8B8A8_UNORM."
grep -Fq 'decoded_format = VK_FORMAT_B8G8R8A8_UNORM' <<< "$texture_asset_smoke_source" || fail "BGRA bytes must select B8G8R8A8_UNORM."
grep -Fq 'source.format = decoded_format' <<< "$texture_asset_smoke_source" || fail "The uploader format must match the decoded bytes."
grep -Fq 'pixel0=%02x%02x%02x%02x' <<< "$texture_asset_smoke_source" || fail "Unknown channel order must preserve the first pixel bytes for diagnostics."
grep -Fq 'silk_android_image_release(&decoded)' <<< "$texture_asset_smoke_source" || fail "The decoded CPU buffer must be released after synchronous upload returns."
grep -Fq 'memcmp(decoded.pixels, expected_rgba, 8u)' <<< "$texture_asset_smoke_source" || fail "The first RGBA row must be validated."
grep -Fq 'memcmp(decoded.pixels + decoded.row_stride_bytes, expected_rgba + 8u, 8u)' <<< "$texture_asset_smoke_source" || fail "The second RGBA row must be validated using the decoded stride."
grep -Fq 'memcmp(decoded.pixels, expected_bgra, 8u)' <<< "$texture_asset_smoke_source" || fail "The first BGRA row must be validated."
grep -Fq 'memcmp(decoded.pixels + decoded.row_stride_bytes, expected_bgra + 8u, 8u)' <<< "$texture_asset_smoke_source" || fail "The second BGRA row must be validated using the decoded stride."
grep -Fq 'if (rgba_match && !bgra_match)' <<< "$texture_asset_smoke_source" || fail "Only a unique RGBA byte-order match may select the RGBA Vulkan format."
grep -Fq 'else if (bgra_match && !rgba_match)' <<< "$texture_asset_smoke_source" || fail "Only a unique BGRA byte-order match may select the BGRA Vulkan format."
grep -Fq 'memcpy(observed_pixel, decoded.pixels, sizeof(observed_pixel))' <<< "$texture_asset_smoke_source" || fail "Unrecognized decoded bytes must be copied before CPU image release."
grep -Fq 'silk_vk_scene_texture_create(' <<< "$texture_asset_smoke_source" || fail "Decoded AAsset pixels must flow into the Vulkan texture upload owner."
grep -Fq 'silk_vk_scene_texture_destroy(&texture)' <<< "$texture_asset_smoke_source" || fail "The Debug AAsset smoke must destroy the temporary image immediately."
grep -Fq 'pending_texture_upload = texture' <<< "$texture_asset_smoke_source" || fail "Unresolved AAsset texture cleanup must retain the Vulkan owner."
grep -Fq 'TEXTURE_ASSET_UPLOAD_SMOKE status=success' <<< "$texture_asset_smoke_source" || fail "The AAsset smoke must log success distinctly from the in-memory smoke."
grep -Fq 'TEXTURE_ASSET_UPLOAD_SMOKE status=failed' <<< "$texture_asset_smoke_source" || fail "The AAsset smoke must log failures."
grep -Fq 'TEXTURE_ASSET_UPLOAD_SMOKE status=blocked' src/renderer/vulkan/android_vulkan_smoke.c || fail "The AAsset smoke must report a pending-owner block."
grep -Fq 'silk_android_debug_log_event(message)' <<< "$texture_asset_smoke_source" || fail "AAsset decode/upload status must reach the app-owned Debug log."
if grep -Eq 'vkCreateSampler|vkCmdBindDescriptorSets|vkCmdDraw' <<< "$texture_asset_smoke_source"; then
	fail "The diagnostic AAsset smoke must not create sampler/descriptors or issue draws."
fi
grep -B2 -F 'silk_android_vulkan_texture_asset_upload_smoke(asset_manager);' src/renderer/vulkan/android_vulkan_smoke.c | grep -Fq '#if SILK_DEBUG' || fail "The AAsset decode/upload smoke call must be Debug-only."
grep -B1 -F 'silk_android_vulkan_texture_upload_smoke();' src/renderer/vulkan/android_vulkan_smoke.c | grep -Fq '#if SILK_DEBUG' || fail "The texture-upload smoke call must be Debug-only."
device_create_line="$(grep -nF '!silk_android_vulkan_create_device()' src/renderer/vulkan/android_vulkan_smoke.c | cut -d: -f1)"
texture_smoke_call_line="$(grep -nF 'silk_android_vulkan_texture_upload_smoke();' src/renderer/vulkan/android_vulkan_smoke.c | cut -d: -f1)"
texture_asset_smoke_call_line="$(grep -nF 'silk_android_vulkan_texture_asset_upload_smoke(asset_manager);' src/renderer/vulkan/android_vulkan_smoke.c | cut -d: -f1)"
geometry_upload_line="$(grep -nF 'silk_vk_scene_gpu_geometry_create(' src/renderer/vulkan/android_vulkan_smoke.c | head -n 1 | cut -d: -f1)"
[[ -n "$device_create_line" && -n "$texture_smoke_call_line" && -n "$texture_asset_smoke_call_line" && -n "$geometry_upload_line" ]] || fail "Could not locate texture smoke/device/geometry initialization order."
(( device_create_line < texture_smoke_call_line && texture_smoke_call_line < texture_asset_smoke_call_line && texture_asset_smoke_call_line < geometry_upload_line )) || fail "In-memory and AAsset texture-upload smokes must run after device creation and before scene GPU geometry initialization."
pending_texture_destroy_line="$(grep -nF '&silk_android_vulkan_smoke.pending_texture_upload);' src/renderer/vulkan/android_vulkan_smoke.c | cut -d: -f1)"
device_destroy_line="$(grep -nF 'vkDestroyDevice(silk_android_vulkan_smoke.device' src/renderer/vulkan/android_vulkan_smoke.c | cut -d: -f1)"
[[ -n "$pending_texture_destroy_line" && -n "$device_destroy_line" ]] || fail "Could not locate pending texture owner/device destruction."
(( pending_texture_destroy_line < device_destroy_line )) || fail "Pending texture uploads must be resolved before destroying their Vulkan device."
pending_cleanup_block="$(sed -n '/VkResult texture_cleanup_result = silk_vk_scene_texture_destroy(/,/^#endif$/p' src/renderer/vulkan/android_vulkan_smoke.c)"
grep -Fq 'texture_cleanup_result != VK_SUCCESS' <<< "$pending_cleanup_block" || fail "Failed pending texture cleanup must block Vulkan device teardown."
grep -Fq 'Vulkan device retained.' <<< "$pending_cleanup_block" || fail "A device with an unresolved upload owner must be retained for cleanup retry."
grep -Fq 'Previous Vulkan device resources remain owned' src/renderer/vulkan/android_vulkan_smoke.c || fail "Renderer recreation must not overwrite a Vulkan device retained for cleanup."
grep -B1 -F '#include <unistd.h>' src/platform/android/android_jobs.c | grep -q '#if !defined(_WIN32)' || fail "Android jobs must exclude unistd.h from Windows CLANG64 host builds."
grep -B3 -F 'sysconf(_SC_NPROCESSORS_ONLN)' src/platform/android/android_jobs.c | grep -q '#if !defined(_WIN32)' || fail "Android jobs must retain POSIX CPU sizing only inside the non-Windows branch."
grep -q -- '-D_POSIX_C_SOURCE=200809L' scripts/test_android_core.sh || fail "Core host runner must expose POSIX declarations on POSIX hosts."
grep -q -- '-D_POSIX_C_SOURCE=200809L' scripts/test_android_jobs.sh || fail "Jobs host runner must expose POSIX declarations on POSIX hosts."
[[ -f src/platform/android/android_debug_scope.c && -f src/platform/android/android_debug_scope.h ]] || fail "Android debug-scope adapter source/header is missing."
[[ -f src/core_app.c && -f src/core_app.h ]] || fail "Portable Android core app source/header is missing."
[[ -f src/body_pose.c && -f src/body_pose.h ]] || fail "Portable bilateral body-pose source/header is missing."
[[ -f src/profile.c && -f src/geometry.c && -f src/scene.c && -f src/stocking.c && -f src/stocking.h && -f src/skirt.c ]] || fail "Portable CPU scene/stocking/skirt sources are incomplete."
[[ -f src/renderer_pick.c && -f src/renderer_pick.h ]] || fail "Portable CPU surface-picker source/header is missing."
[[ -f src/renderer_scene.c && -f src/renderer_scene.h ]] || fail "Portable renderer scene geometry source/header is missing."
[[ -f scripts/test_android_core.sh && -f tests/android/android_core_app_test.c ]] || fail "Portable Android core host test runner/fixture is missing."
[[ -f scripts/test_android_jobs.sh && -f tests/android/android_jobs_test.c ]] || fail "Android jobs host test runner/fixture is missing."
[[ -f scripts/test_android_touch.sh && -f tests/android/android_touch_gesture_test.c ]] || fail "Android touch host test runner/fixture is missing."
[[ -f scripts/test_host_common.sh ]] || fail "Shared host-test compiler/sanitizer setup is missing."
for host_test in scripts/test_android_core.sh scripts/test_android_jobs.sh scripts/test_android_touch.sh; do
	grep -Fq 'source "$script_dir/test_host_common.sh"' "$host_test" || fail "$host_test must source the shared host-test compiler setup."
	grep -q 'SILK_TEST_SANITIZER_FLAGS' "$host_test" || fail "$host_test must use the shared sanitizer flag configuration."
done
grep -q 'SILK_SANITIZER_CC' scripts/test_host_common.sh || fail "Host sanitizer setup must support an explicit Clang compiler override."
grep -q 'libclang_rt.asan_dynamic-x86_64.dll' scripts/test_host_common.sh || fail "MSYS2 host sanitizer setup must verify the CLANG64 ASan runtime DLL."
grep -q 'libclang_rt.asan_dynamic_runtime_thunk-x86_64.a' scripts/test_host_common.sh || fail "MSYS2 host sanitizer setup must verify the CLANG64 ASan runtime thunk."
grep -q 'libclang_rt.ubsan_standalone-x86_64.a' scripts/test_host_common.sh || fail "MSYS2 host sanitizer setup must verify the CLANG64 UBSan runtime."
grep -q 'fno-sanitize-recover=all' scripts/test_host_common.sh || fail "UBSan findings must fail host sanitizer tests."
[[ -f scripts/build_vulkan_shaders.sh && -f scripts/check_vulkan_shader_abi.py ]] || fail "Vulkan GLSL/SPIR-V build and ABI reflection scripts are missing."
[[ -f shaders/vulkan/scene.vert && -f shaders/vulkan/scene.frag ]] || fail "Initial Vulkan scene GLSL sources are missing."
[[ -f src/renderer/vulkan/scene_abi.c && -f src/renderer/vulkan/scene_abi.h ]] || fail "Vulkan scene C ABI contract is missing."
[[ -f src/renderer/vulkan/android_vulkan_smoke.c ]] || fail "Android Vulkan surface/swapchain smoke source is missing."
[[ -f src/renderer/vulkan/android_vulkan_smoke.h ]] || fail "Android Vulkan surface/swapchain smoke header is missing."
[[ -f src/renderer/vulkan/scene_shader_modules.c && -f src/renderer/vulkan/scene_shader_modules.h ]] || fail "Vulkan runtime SPIR-V shader module loader source/header is missing."
[[ -f src/renderer/vulkan/scene_pipeline_layout.c && -f src/renderer/vulkan/scene_pipeline_layout.h ]] || fail "Vulkan scene descriptor/pipeline layout source/header is missing."
[[ -f src/renderer/vulkan/scene_graphics_pipeline.c && -f src/renderer/vulkan/scene_graphics_pipeline.h ]] || fail "Vulkan scene graphics-pipeline source/header is missing."
[[ -f src/renderer/vulkan/scene_geometry_pack.c && -f src/renderer/vulkan/scene_geometry_pack.h ]] || fail "Vulkan scene geometry pack source/header is missing."
[[ -f src/renderer/vulkan/scene_gpu_geometry.c && -f src/renderer/vulkan/scene_gpu_geometry.h ]] || fail "Vulkan scene GPU geometry source/header is missing."
[[ -f src/renderer/vulkan/scene_frame_slots.c && -f src/renderer/vulkan/scene_frame_slots.h ]] || fail "Vulkan frame-slot synchronization source/header is missing."
[[ -f src/renderer/vulkan/scene_frame_resources.c && -f src/renderer/vulkan/scene_frame_resources.h ]] || fail "Vulkan per-frame UBO/descriptor resource source/header is missing."
grep -q 'VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT' src/renderer/vulkan/scene_frame_resources.c || fail "Per-frame UBO resources must create uniform buffers."
grep -q 'vkMapMemory' src/renderer/vulkan/scene_frame_resources.c || fail "Per-frame UBO resources must keep host memory mapped."
grep -q 'vkFlushMappedMemoryRanges' src/renderer/vulkan/scene_frame_resources.c || fail "Per-frame UBO resources must flush non-coherent writes."
grep -q 'vkCreateDescriptorPool' src/renderer/vulkan/scene_frame_resources.c || fail "Per-frame UBO resources must own a descriptor pool."
grep -q 'vkAllocateDescriptorSets' src/renderer/vulkan/scene_frame_resources.c || fail "Per-frame UBO resources must allocate descriptor sets."
grep -q 'allocation_info.pSetLayouts = layouts;' src/renderer/vulkan/scene_frame_resources.c || fail "Descriptor allocation info must supply the descriptor-set layouts through pSetLayouts."
grep -Fq 'vkAllocateDescriptorSets(device, &allocation_info, descriptor_sets)' src/renderer/vulkan/scene_frame_resources.c || fail "Descriptor-set handles must be returned through vkAllocateDescriptorSets' third argument."
if grep -Fq 'allocation_info.pDescriptorSets =' src/renderer/vulkan/scene_frame_resources.c; then fail "VkDescriptorSetAllocateInfo has no pDescriptorSets member; use vkAllocateDescriptorSets' third output argument."; fi
grep -q 'vkUpdateDescriptorSets' src/renderer/vulkan/scene_frame_resources.c || fail "Per-frame UBO resources must bind their UBOs to descriptor sets."
grep -q 'silk_vk_scene_frame_resources_update' src/renderer/vulkan/scene_frame_resources.c || fail "Per-frame UBO resources must expose a checked update operation."

grep -q 'renderer_scene.h' src/renderer/vulkan/android_vulkan_smoke.h || fail "Vulkan smoke API must declare its CPU scene inventory input."
grep -q 'VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT' src/renderer/vulkan/scene_gpu_geometry.c || fail "Scene GPU geometry upload must select host-visible memory."
grep -q 'vkFlushMappedMemoryRanges' src/renderer/vulkan/scene_gpu_geometry.c || fail "Scene GPU geometry upload must flush non-coherent host memory."
grep -q 'memcpy(pending.mesh_ranges' src/renderer/vulkan/scene_gpu_geometry.c || fail "Scene GPU geometry owner must retain per-mesh draw ranges."
grep -q 'android_vulkan_smoke.c' android/jni/Android.mk || fail "Android.mk must compile the Vulkan surface/swapchain smoke source."
grep -q 'scene_shader_modules.c' android/jni/Android.mk || fail "Android.mk must compile the Vulkan SPIR-V runtime loader."
grep -q 'scene_pipeline_layout.c' android/jni/Android.mk || fail "Android.mk must compile the Vulkan scene descriptor/pipeline layout source."
grep -q 'scene_graphics_pipeline.c' android/jni/Android.mk || fail "Android.mk must compile the Vulkan scene graphics-pipeline source."
grep -q 'scene_geometry_pack.c' android/jni/Android.mk || fail "Android.mk must compile the Vulkan scene geometry pack source."
grep -q 'scene_gpu_geometry.c' android/jni/Android.mk || fail "Android.mk must compile the Vulkan scene GPU geometry source."
grep -q 'scene_frame_slots.c' android/jni/Android.mk || fail "Android.mk must compile the Vulkan frame-slot synchronization owner."
grep -q 'scene_frame_resources.c' android/jni/Android.mk || fail "Android.mk must compile the Vulkan per-frame UBO/descriptor resource owner."
grep -q 'silk_vk_scene_frame_resources_create' src/renderer/vulkan/android_vulkan_smoke.c || fail "Vulkan smoke must create per-frame UBO/descriptor resources."
grep -q 'silk_vk_scene_frame_resources_destroy' src/renderer/vulkan/android_vulkan_smoke.c || fail "Vulkan smoke must destroy per-frame UBO/descriptor resources."

grep -q 'SILK_VK_FRAME_SLOT_COUNT 2u' src/renderer/vulkan/scene_frame_slots.h || fail "Vulkan frame-slot owner must keep the explicit two-slot baseline."
grep -q 'VK_FENCE_CREATE_SIGNALED_BIT' src/renderer/vulkan/scene_frame_slots.c || fail "Vulkan frame-slot fences must begin signaled."
grep -q 'render_finished_semaphores' src/renderer/vulkan/scene_frame_slots.c || fail "Vulkan render-finished semaphores must be owned per swapchain image."
grep -q 'images_in_flight' src/renderer/vulkan/scene_frame_slots.c || fail "Vulkan swapchain images must track their in-flight frame fence."
grep -q 'vkResetCommandPool' src/renderer/vulkan/android_vulkan_smoke.c || fail "Vulkan smoke must reset only a fence-completed frame-slot command pool."
grep -q 'silk_vk_frame_slots_wait_image' src/renderer/vulkan/android_vulkan_smoke.c || fail "Vulkan smoke must wait for an acquired image's previous frame before reuse."
grep -q 'scene_geometry_pack.c' scripts/test_android_core.sh || fail "Portable core host tests must compile the Vulkan scene geometry pack source."
grep -q 'silk_vk_scene_pack_geometry' tests/android/android_core_app_test.c || fail "Portable core host regression must exercise Vulkan scene geometry packing."
grep -q 'vkCreateGraphicsPipelines' src/renderer/vulkan/scene_graphics_pipeline.c || fail "Scene graphics-pipeline module must call vkCreateGraphicsPipelines."
grep -q 'VK_FORMAT_R32G32B32_SFLOAT' src/renderer/vulkan/scene_graphics_pipeline.c || fail "Scene graphics-pipeline vertex ABI must use R32G32B32_SFLOAT."
grep -q 'VK_DYNAMIC_STATE_VIEWPORT' src/renderer/vulkan/scene_graphics_pipeline.c || fail "Scene graphics pipeline must use a dynamic viewport."
grep -q 'VK_DYNAMIC_STATE_SCISSOR' src/renderer/vulkan/scene_graphics_pipeline.c || fail "Scene graphics pipeline must use a dynamic scissor."
grep -q 'AAssetManager_open' src/renderer/vulkan/scene_shader_modules.c || fail "Vulkan runtime shader loader must read packaged shaders through AAssetManager."
grep -q 'vkCreateShaderModule' src/renderer/vulkan/scene_shader_modules.c || fail "Vulkan runtime shader loader must create VkShaderModule objects."
grep -q 'scene_shader_modules_create' src/renderer/vulkan/android_vulkan_smoke.c || fail "Vulkan smoke must load scene shader modules after device creation."
grep -q 'vkCreateDescriptorSetLayout' src/renderer/vulkan/scene_pipeline_layout.c || fail "Scene layout module must create its descriptor-set layout."
grep -q 'vkCreatePipelineLayout' src/renderer/vulkan/scene_pipeline_layout.c || fail "Scene layout module must create its pipeline layout."
grep -q 'VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER' src/renderer/vulkan/scene_pipeline_layout.c || fail "Scene descriptor layout must expose the frame UBO."
grep -q 'VK_SHADER_STAGE_VERTEX_BIT' src/renderer/vulkan/scene_pipeline_layout.c || fail "Frame UBO must be visible to the vertex shader."
grep -q 'VK_SHADER_STAGE_FRAGMENT_BIT' src/renderer/vulkan/scene_pipeline_layout.c || fail "Frame UBO/push constants must be visible to the fragment shader."
grep -q 'scene_pipeline_layout_create' src/renderer/vulkan/android_vulkan_smoke.c || fail "Vulkan smoke must create scene layouts after device creation."
grep -q 'scene_pipeline_layout_destroy' src/renderer/vulkan/android_vulkan_smoke.c || fail "Vulkan smoke must destroy scene layouts before the device."
grep -q 'scene_graphics_pipeline_create' src/renderer/vulkan/android_vulkan_smoke.c || fail "Vulkan smoke must create the scene graphics pipeline after its render pass."
grep -q 'scene_graphics_pipeline_destroy' src/renderer/vulkan/android_vulkan_smoke.c || fail "Vulkan smoke must destroy the scene graphics pipeline before its dependencies."
grep -q 'silk_vk_scene_gpu_geometry_update' src/renderer/vulkan/scene_gpu_geometry.c || fail "Vulkan GPU geometry owner must expose topology-checked dynamic snapshot updates."
grep -q 'silk_vk_scene_gpu_geometry_create' src/renderer/vulkan/android_vulkan_smoke.c || fail "Vulkan smoke must upload the packed scene snapshot."
grep -q 'silk_vk_scene_gpu_geometry_destroy' src/renderer/vulkan/android_vulkan_smoke.c || fail "Vulkan smoke must destroy scene GPU buffers before the device."
grep -q 'silk_renderer_scene_build_geometry' src/platform/android/android_entry.c || fail "NativeActivity must build the current CPU scene inventory before Vulkan upload."
pipeline_create_line="$(grep -n 'silk_vk_scene_graphics_pipeline_create(' src/renderer/vulkan/android_vulkan_smoke.c | tail -n 1 | cut -d: -f1 || true)"
swapchain_create_line="$(grep -n 'if (!silk_android_vulkan_create_swapchain())' src/renderer/vulkan/android_vulkan_smoke.c | tail -n 1 | cut -d: -f1 || true)"
frame_slots_line="$(grep -n 'if (!silk_android_vulkan_create_frame_slots())' src/renderer/vulkan/android_vulkan_smoke.c | tail -n 1 | cut -d: -f1 || true)"
[[ -n "$pipeline_create_line" && -n "$swapchain_create_line" && -n "$frame_slots_line" ]] || fail "Could not locate Vulkan smoke pipeline/frame-slot creation order."
(( swapchain_create_line < pipeline_create_line && pipeline_create_line < frame_slots_line )) || fail "Graphics pipeline must be created after the render pass and before frame-slot setup."
pipeline_destroy_line="$(grep -n 'silk_vk_scene_graphics_pipeline_destroy(' src/renderer/vulkan/android_vulkan_smoke.c | head -n 1 | cut -d: -f1 || true)"
layout_destroy_line="$(grep -n 'silk_vk_scene_pipeline_layout_destroy(' src/renderer/vulkan/android_vulkan_smoke.c | head -n 1 | cut -d: -f1 || true)"
shader_destroy_line="$(grep -n 'silk_vk_scene_shader_modules_destroy(' src/renderer/vulkan/android_vulkan_smoke.c | head -n 1 | cut -d: -f1 || true)"
render_pass_destroy_line="$(grep -n 'vkDestroyRenderPass(' src/renderer/vulkan/android_vulkan_smoke.c | head -n 1 | cut -d: -f1 || true)"
[[ -n "$pipeline_destroy_line" && -n "$layout_destroy_line" && -n "$shader_destroy_line" && -n "$render_pass_destroy_line" ]] || fail "Could not locate Vulkan smoke pipeline teardown order."
(( pipeline_destroy_line < layout_destroy_line && pipeline_destroy_line < shader_destroy_line && pipeline_destroy_line < render_pass_destroy_line )) || fail "Graphics pipeline must be destroyed before its layout, shader modules and render pass."
frame_resources_destroy_line="$(grep -n 'silk_vk_scene_frame_resources_destroy(' src/renderer/vulkan/android_vulkan_smoke.c | head -n 1 | cut -d: -f1 || true)"
[[ -n "$frame_resources_destroy_line" ]] || fail "Could not locate per-frame descriptor resource teardown."
(( frame_resources_destroy_line < layout_destroy_line )) || fail "Per-frame descriptor pool must be destroyed before its descriptor-set layout."
frame_resources_create_line="$(grep -n 'silk_vk_scene_frame_resources_create(' src/renderer/vulkan/android_vulkan_smoke.c | tail -n 1 | cut -d: -f1 || true)"
present_clear_call_line="$(grep -n 'present_ok = silk_android_vulkan_present_clear' src/renderer/vulkan/android_vulkan_smoke.c | tail -n 1 | cut -d: -f1 || true)"
[[ -n "$frame_resources_create_line" && -n "$present_clear_call_line" ]] || fail "Could not locate per-frame resource creation/present order."
(( frame_slots_line < frame_resources_create_line && frame_resources_create_line < present_clear_call_line )) || fail "Per-frame UBO resources must be created after frame slots and before the initial present."

application_mk_active_lines="$(sed 's/[[:space:]]*#.*$//' android/jni/Application.mk)"
if grep -Eq '^APP_CFLAGS[[:space:]]*[:?+]?=' <<< "$application_mk_active_lines"; then fail "Do not place project warning flags in global APP_CFLAGS; it also affects imported NDK modules."; fi

grep -Eq '^APP_CONLYFLAGS[[:space:]]*\+=[[:space:]]*-O3([[:space:]]|$)' <<< "$application_mk_active_lines" || fail "Application.mk must set APP_CONLYFLAGS += -O3 for native C compilation."
if grep -Eq '^APP_OPTIM[[:space:]]*[:?+]?=' <<< "$application_mk_active_lines"; then fail "Application.mk must leave APP_OPTIM unset; Debug/Release mode is selected by NDK_DEBUG and the manifest."; fi
android_mk_active_lines="$(sed 's/[[:space:]]*#.*$//' android/jni/Android.mk)"
grep -Fq -- '-Werror=incompatible-pointer-types' <<< "$android_mk_active_lines" || fail "Android.mk must reject incompatible pointer types in Vulkan handle arguments."
grep -Eq '^LOCAL_CFLAGS[[:space:]]*[:?+]?=.*-std=c11.*-Wall.*-Wextra.*-Wpedantic' <<< "$android_mk_active_lines" || fail "The silk_android module must own its C11 and warning flags through LOCAL_CFLAGS."

if grep -Eq '(^|[[:space:]])-O(fast|[0-3]|s|z)([[:space:]]|$)' <<< "$android_mk_active_lines"; then fail "Android.mk must not set optimization levels; use Application.mk APP_CONLYFLAGS."; fi
grep -q 'NDK_C_OPTIMIZATION=-O3' scripts/build.sh || fail "build.sh must record the expected native C optimization level."
grep -q 'NDK_C_OPTIMIZATION_SOURCE=Application.mk:APP_CONLYFLAGS' scripts/build.sh || fail "build.sh must identify the project-wide C optimization setting."
grep -Fq "'HEAD^{commit}'" scripts/build.sh || fail "build.sh must capture the exact Git source revision."
grep -Fq 'git -C "$repo_root" status --porcelain --untracked-files=all' scripts/build.sh || fail "build.sh must distinguish clean and dirty source trees."
grep -Fq 'source_revision=%s' scripts/build.sh || fail "build-config.txt must retain source revision provenance."
grep -Fq 'local generated_header="$generated_include_dir/silk_build_provenance.h"' scripts/build.sh || fail "build.sh must generate a provenance header under the variant NDK output directory."
grep -Fq 'cmp -s "$generated_header_tmp" "$generated_header"' scripts/build.sh || fail "The generated provenance header must be compared before replacement."
grep -Fq 'mv -f "$generated_header_tmp" "$generated_header"' scripts/build.sh || fail "The generated provenance header must be atomically replaced when changed."
grep -Fq 'SILK_BUILD_REVISION "%s"' scripts/build.sh || fail "The generated header must contain the captured source revision."
grep -Fq 'SILK_BUILD_TREE_STATE "%s"' scripts/build.sh || fail "The generated header must contain the working-tree state."
grep -Fq '$(NDK_OUT)/generated' android/jni/Android.mk || fail "Android.mk must expose the generated provenance header directory."
grep -Fq '__has_include("silk_build_provenance.h")' src/platform/android/android_debug_log.c || fail "The Debug logger must conditionally include the generated provenance header."
grep -Fq '#include "silk_build_provenance.h"' src/platform/android/android_debug_log.c || fail "The Debug logger must include the generated provenance header."
grep -Fq '#define SILK_BUILD_REVISION "unknown"' src/platform/android/android_debug_log.c || fail "Manual builds without the header must retain a revision fallback."
grep -Fq '#define SILK_BUILD_TREE_STATE "unknown"' src/platform/android/android_debug_log.c || fail "Manual builds without the header must retain a tree-state fallback."
if grep -Fq 'SILK_BUILD_REVISION=$source_revision' scripts/build.sh || grep -Fq 'SILK_BUILD_TREE_STATE=$source_tree_state' scripts/build.sh; then fail "Provenance must be supplied through the dependency-tracked generated header."; fi
if grep -Fq 'SILK_BUILD_REVISION' android/jni/Android.mk || grep -Fq 'SILK_BUILD_TREE_STATE' android/jni/Android.mk; then fail "Android.mk must not inject provenance through CFLAGS."; fi
grep -Fq 'Build revision=%s' src/platform/android/android_debug_log.c || fail "The app-owned Debug log must record its source revision."
grep -Fq 'Build tree state=%s' src/platform/android/android_debug_log.c || fail "The app-owned Debug log must record whether the source tree was dirty."
grep -q 'SILK_NDK_VERBOSE' scripts/build.sh || fail "build.sh must expose the optional NDK verbose command mode."
grep -q 'SILK_BUILD_JOBS:-1' scripts/build.sh || fail "NDK compilation must default to a serial, deterministic job count."
grep -q 'NDK_BUILD_JOBS=%s' scripts/build.sh || fail "Build configuration must record the selected NDK parallel job count."
grep -q 'tee "$ndk_log"' scripts/build.sh || fail "NDK stdout/stderr must be retained in the per-build log."
grep -q 'PIPESTATUS' scripts/build.sh || fail "NDK log capture must preserve the original tool exit status through tee."

grep -q 'assetManager' src/platform/android/android_entry.c || fail "NativeActivity must pass its AAssetManager to the Vulkan renderer."
grep -q 'android_input.c' android/jni/Android.mk || fail "Android.mk must compile the Android native input adapter."
grep -q 'math.c' android/jni/Android.mk || fail "Android.mk must compile the portable math source."
grep -q 'camera.c' android/jni/Android.mk || fail "Android.mk must compile the portable camera source."
grep -q 'touch_gesture.c' android/jni/Android.mk || fail "Android.mk must compile the portable touch gesture source."
grep -q -- '-lm' android/jni/Android.mk || fail "Android.mk must link libm for camera/gesture math."
grep -q 'android_jobs.c' android/jni/Android.mk || fail "Android.mk must compile the Android POSIX pthread jobs source."
grep -q 'core_app.c' android/jni/Android.mk || fail "Android.mk must compile the portable core app source."
grep -q 'body_pose.c' android/jni/Android.mk || fail "Android.mk must compile the bilateral body-pose source."
grep -q 'profile.c' android/jni/Android.mk || fail "Android.mk must compile the profile source."
grep -q 'geometry.c' android/jni/Android.mk || fail "Android.mk must compile the geometry source."
grep -q 'scene.c' android/jni/Android.mk || fail "Android.mk must compile the scene owner source."
grep -q 'stocking.c' android/jni/Android.mk || fail "Android.mk must compile the stocking CPU simulation source."
grep -q 'silk_core_app_update_drag_target' tests/android/android_core_app_test.c || fail "Host regression must exercise drag target updates."
grep -q 'silk_core_app_begin_drag' tests/android/android_core_app_test.c || fail "Host regression must exercise stocking/skirt drag startup."
grep -q 'stocking.c' scripts/test_android_core.sh || fail "Portable CPU host tests must compile the stocking drag backend."
grep -q 'body_pose.c' scripts/test_android_core.sh || fail "Portable CPU host tests must compile the body-pose backend."
grep -q 'renderer_scene.c' scripts/test_android_core.sh || fail "Portable CPU host tests must compile the renderer scene geometry module."
grep -q 'silk_renderer_scene_build_geometry' tests/android/android_core_app_test.c || fail "Portable CPU host tests must exercise renderer scene geometry inventory creation."
grep -q 'skirt.c' android/jni/Android.mk || fail "Android.mk must compile the skirt CPU simulation source."
grep -q 'renderer_pick.c' android/jni/Android.mk || fail "Android.mk must compile the CPU picker source."
grep -q 'renderer_scene.c' android/jni/Android.mk || fail "Android.mk must compile the CPU renderer scene geometry source."
grep -q 'silk_core_app_pick' src/platform/android/android_input.c || fail "Android input must pick the nearest CPU surface on ACTION_DOWN."
grep -q 'silk_core_app_classify_pick_owner' src/platform/android/android_input.c || fail "Android input must route the captured hit to one input owner."
grep -q 'silk_core_app_begin_drag' src/platform/android/android_input.c || fail "Android input must start the captured stocking/skirt drag backend."
grep -q 'silk_core_app_update_drag_target' src/platform/android/android_input.c || fail "Android input must update the captured drag target."
grep -q 'silk_touch_gesture_take_over_surface_with_camera_pair' src/platform/android/android_input.c || fail "Android input must hand eligible two-finger garment drags to camera."
grep -q 'silk_core_app_end_drag' src/platform/android/android_input.c || fail "Android input must end the active garment drag before camera takeover."
grep -q 'CAMERA_GESTURE_TAKEOVER' src/platform/android/android_input.c || fail "Android Debug log must identify garment-to-camera gesture handoff."
grep -q 'silk_touch_gesture_take_over_surface_with_camera_pair' tests/android/android_touch_gesture_test.c || fail "Portable touch tests must cover explicit surface-to-camera handoff."
grep -q 'silk_core_app_advance_frame' src/platform/android/android_entry.c || fail "NativeActivity must drive the fixed-step simulation."
grep -q 'silk_body_pose_advance_reflex' src/core_app.c || fail "CoreApp must advance the display-clock body reflex."
grep -q 'silk_body_pose_apply' src/core_app.c || fail "CoreApp must apply the bilateral leg pose before fixed substeps."
grep -q 'silk_body_swing_step' src/core_app.c || fail "CoreApp must advance body swing on fixed substeps."
grep -q 'silk_body_pose_evaluate_body_transform' src/core_app.c || fail "CoreApp must publish the body transform after fixed substeps."
grep -q 'AChoreographer_postFrameCallback64' src/platform/android/android_entry.c || fail "NativeActivity must schedule simulation from the display frame callback."
grep -q 'SURFACE_OWNED_UNTIL_UP' src/touch_gesture.h || fail "Portable touch state must preserve a non-camera owner until UP/CANCEL."
grep -q 'silk_camera_store_zoom_factor' src/camera.c || fail "Camera zoom must reject values outside the positive finite float range."
if zoom_policy_references="$(grep -nRE --include='*.c' --include='*.h' 'SILK_CAMERA_(MIN|MAX)_ZOOM_FACTOR' src)"; then
	fail "Removed camera zoom policy identifiers remain in C/H source files:
$zoom_policy_references"
else
	zoom_policy_grep_status=$?
	if [[ "$zoom_policy_grep_status" -ne 1 ]]; then
		fail "Could not complete the source-wide camera zoom identifier scan (grep status=$zoom_policy_grep_status)."
	fi
fi
grep -q 'silk_test_pointer_ray_zoom_range' tests/android/android_core_app_test.c || fail "Core host tests must verify pointer-ray zoom factors below one and above eight."
grep -q 'android_debug_scope.c' android/jni/Android.mk || fail "Android.mk must compile the Debug-only Android profiling adapter."
grep -q -- '-lvulkan' android/jni/Android.mk || fail "Android.mk must link the Vulkan loader."
grep -q 'LOCAL_MODULE := silk_android' android/jni/Android.mk || fail "Android.mk must define the silk_android shared library."
grep -q 'SILK_DEBUG' android/jni/Android.mk || fail "Android.mk must consume SILK_DEBUG."
grep -q 'SILK_BUILD_TESTS' android/jni/Android.mk || fail "Android.mk must explicitly gate native tests."
grep -Fx "APP_ABI := $android_abi" android/jni/Application.mk >/dev/null || fail "Application.mk ABI does not match $package_config."
grep -Fx "APP_PLATFORM := android-$android_min_sdk" android/jni/Application.mk >/dev/null || fail "Application.mk API level does not match $package_config."
grep -F "package=\"$android_application_id\"" android/AndroidManifest.xml >/dev/null || fail "Manifest package does not match $package_config."
grep -F "android:minSdkVersion=\"$android_min_sdk\"" android/AndroidManifest.xml >/dev/null || fail "Manifest minSdkVersion does not match $package_config."
grep -q 'android:name="android.app.NativeActivity"' android/AndroidManifest.xml || fail "Manifest must declare the framework NativeActivity class."
grep -q 'android:hasCode="false"' android/AndroidManifest.xml || fail "NativeActivity no-Dex package must set android:hasCode=false."
grep -q 'android.app.lib_name' android/AndroidManifest.xml || fail "Manifest must name the silk_android native library."
grep -q 'android:theme="@android:style/Theme.Material.NoActionBar"' android/AndroidManifest.xml || fail "Manifest must use a framework theme; project AppTheme resource is not defined."

grep -q 'scene_abi.c' android/jni/Android.mk || fail "Android.mk must compile the Vulkan scene ABI assertions."
grep -q 'renderer/vulkan/scene_abi.c' scripts/test_android_core.sh || fail "Core host runner must link the Vulkan scene ABI version query."
grep -q 'silk_vk_scene_abi_contract_version() == SILK_VK_SCENE_ABI_VERSION' tests/android/android_core_app_test.c || fail "Core host test must verify the runtime ABI version query."
grep -q 'SILK_VK_SCENE_ABI_VERSION 3u' src/renderer/vulkan/scene_abi.h || fail "Vulkan scene vertex ABI must be version 3."
grep -q 'sizeof(SilkVkSceneVertex) == 48u' src/renderer/vulkan/scene_abi.h || fail "Vulkan scene ABI-v2 stride must be 48 bytes."
grep -q 'offsetof(SilkVkFrameUniform, camera_forward) == 160u' src/renderer/vulkan/scene_abi.h || fail "Scene ABI-v3 frame UBO must place camera-forward direction at byte 160."
grep -q 'sizeof(SilkVkFrameUniform) == 176u' src/renderer/vulkan/scene_abi.h || fail "Scene ABI-v3 frame UBO must be 176 bytes."
grep -q 'camera_forward' shaders/vulkan/scene.frag || fail "Fragment shader must consume the frame orthographic camera-forward ABI."
grep -q 'silk_anisotropic_lambda' shaders/vulkan/scene.frag || fail "HOSIERY fragment shader must implement anisotropic GGX geometry."
grep -q 'SILK_DIELECTRIC_F0' shaders/vulkan/scene.frag || fail "HOSIERY fragment shader must define its provisional dielectric Fresnel input."
grep -Fq 'vec3 anisotropy_wale = in_world_wale;' shaders/vulkan/scene.frag || fail "HOSIERY shading must retain the rest-wale direction as a guarded fallback."
grep -Fq 'vec3 deformed_wale = uv_dx.x * position_dy - uv_dy.x * position_dx;' shaders/vulkan/scene.frag || fail "HOSIERY anisotropy must reconstruct the deformed UV.y wale tangent."
grep -Fq 'float uv_determinant = uv_dx.x * uv_dy.y - uv_dy.x * uv_dx.y;' shaders/vulkan/scene.frag || fail "HOSIERY tangent reconstruction must use the UV screen-Jacobian determinant."
grep -Fq 'deformed_wale *= sign(uv_determinant);' shaders/vulkan/scene.frag || fail "HOSIERY tangent reconstruction must orient the recovered axis toward increasing UV.y."
# Join records first, then collapse whitespace once across the complete source.
# Normalizing each record and appending a delimiter separately duplicates spaces at line breaks.
if ! awk -v expected='anisotropy_wale = deformed_wale * inversesqrt(deformed_wale_length_squared);' '
	{
		source = source " " $0
	}
	END {
		gsub(/[[:space:]]+/, " ", source)
		if (index(source, expected) == 0) {
			exit 1
		}
	}
' shaders/vulkan/scene.frag; then
	fail "HOSIERY anisotropy normalization assertion failed (checker schema=$CHECKER_SCHEMA; whitespace-normalized expression not found)."
fi
grep -Fq 'anisotropy_wale,' shaders/vulkan/scene.frag || fail "HOSIERY dielectric lighting must use the deformed wale tangent when valid."
grep -q 'frame_uniform=set:0;binding:0;std140;size:176;offsets:0,64,128,144,160' scripts/check_vulkan_shader_abi.py || fail "SPIR-V manifest must describe the ABI-v3 176-byte frame UBO."
grep -q 'frame_camera_forward=world_direction;homogeneous_w=0;orthographic_view_direction=-camera_forward' scripts/check_vulkan_shader_abi.py || fail "SPIR-V manifest must record the orthographic view-vector contract."
grep -Fq 'vert.locations(SC_OUTPUT, {1: 3, 2: 3, 3: 2, 4: 1, 5: 3})' scripts/check_vulkan_shader_abi.py || fail "SPIR-V reflection must validate the HOSIERY stretch and world-position varyings."
grep -Fq 'frag.locations(SC_INPUT, {1: 3, 2: 3, 3: 2, 4: 1, 5: 3})' scripts/check_vulkan_shader_abi.py || fail "SPIR-V reflection must validate the HOSIERY stretch and world-position fragment inputs."
grep -Fq 'if self.types.get(found[loc]) != ("float", 32):' scripts/check_vulkan_shader_abi.py || fail "SPIR-V reflection must require a 32-bit float scalar."
grep -q 'non-unit orthographic camera forward is rejected failure-atomically' tests/android/android_core_app_test.c || fail "Host tests must reject a non-unit camera-forward vector without mutating output."
grep -q 'offsetof(SilkVkSceneVertex, uv) == 24u' src/renderer/vulkan/scene_abi.h || fail "Vulkan scene ABI-v2 UV offset must be 24 bytes."
grep -q 'offsetof(SilkVkSceneVertex, auxiliary) == 32u' src/renderer/vulkan/scene_abi.h || fail "Vulkan scene ABI-v2 auxiliary offset must be 32 bytes."
grep -q 'vertexAttributeDescriptionCount = 4u' src/renderer/vulkan/scene_graphics_pipeline.c || fail "Vulkan scene ABI-v2 pipeline must bind four attributes."
grep -q 'VK_FORMAT_R32G32_SFLOAT' src/renderer/vulkan/scene_graphics_pipeline.c || fail "Vulkan scene pipeline must bind the UV vertex format."
grep -q 'VK_FORMAT_R32G32B32A32_SFLOAT' src/renderer/vulkan/scene_graphics_pipeline.c || fail "Vulkan scene pipeline must bind the auxiliary vertex format."
grep -Fq 'schema_version=7' scripts/check_vulkan_shader_abi.py || fail "Vulkan shader-interface manifest schema must be version 7."
grep -q 'shader_vertex_inputs=location0:vec3;location1:vec3;location2:vec2;location3:vec4' scripts/check_vulkan_shader_abi.py || fail "SPIR-V reflection contract must list the active UV vertex input."
grep -Fq 'shader_vertex_outputs=location1:vec3;location2:vec3;location3:vec2;location4:float;location5:vec3' scripts/check_vulkan_shader_abi.py || fail "SPIR-V manifest must record the world-position vertex varying."
grep -Fq 'shader_fragment_inputs=location1:vec3;location2:vec3;location3:vec2;location4:float;location5:vec3' scripts/check_vulkan_shader_abi.py || fail "SPIR-V manifest must record the world-position fragment input."
grep -Fq 'varying_semantic_location5=world-position;source=vertex-body-model-times-position;consumer=hosiery-fragment-derivative-bump' scripts/check_vulkan_shader_abi.py || fail "SPIR-V manifest must identify the world-position varying contract."
grep -Fq 'varying_semantic_location4=hosiery-visual-stretch;source=vertex-auxiliary.w' scripts/check_vulkan_shader_abi.py || fail "SPIR-V manifest must identify the stretch varying source."
grep -q 'pipeline_vertex_attribute_3=R32G32B32A32_SFLOAT;offset=32' scripts/check_vulkan_shader_abi.py || fail "Vulkan pipeline manifest must record the ABI-v2 auxiliary attribute."
grep -q 'vert.locations(SC_INPUT, {0: 3, 1: 3, 2: 2, 3: 4})' scripts/check_vulkan_shader_abi.py || fail "SPIR-V reflection must validate position, normal, UV and auxiliary inputs."
grep -q 'layout(location = 2) in vec2 in_uv' shaders/vulkan/scene.vert || fail "Vertex shader must consume the bound hosiery UV attribute."
grep -q 'out_uv = in_uv' shaders/vulkan/scene.vert || fail "Vertex shader must forward the hosiery UV chart."
grep -Fq 'layout(location = 5) out vec3 out_world_position' shaders/vulkan/scene.vert || fail "Vertex shader must expose world position for HOSIERY derivative bump mapping."
grep -Fq 'out_world_position = world_position.xyz' shaders/vulkan/scene.vert || fail "Vertex shader must forward the body-model world position."
grep -Fq 'layout(location = 5) in vec3 in_world_position' shaders/vulkan/scene.frag || fail "Fragment shader must receive world position for HOSIERY derivative bump mapping."
grep -Fq 'layout(location = 4) out float out_visual_stretch' shaders/vulkan/scene.vert || fail "Vertex shader must expose the HOSIERY visual-stretch varying."
grep -Fq 'out_visual_stretch = in_auxiliary.w' shaders/vulkan/scene.vert || fail "Vertex shader must forward the existing auxiliary stretch value."
grep -q 'layout(location = 3) in vec2 in_uv' shaders/vulkan/scene.frag || fail "Fragment shader must receive the interpolated hosiery UV chart."
grep -Fq 'layout(location = 4) in float in_visual_stretch' shaders/vulkan/scene.frag || fail "Fragment shader must receive the scalar HOSIERY stretch varying."
grep -Fq 'float visual_stretch = clamp(in_visual_stretch, 0.0, 5.0)' shaders/vulkan/scene.frag || fail "HOSIERY visual stretch must be bounded before shading."
grep -Fq '0.55 * smoothstep(0.65, 1.8, visual_stretch)' shaders/vulkan/scene.frag || fail "HOSIERY stretch weighting must preserve the audited legacy transition."
grep -q 'silk_filtered_periodic_moments' shaders/vulkan/scene.frag || fail "HOSIERY shader must aggregate periodic knit means and variances."
grep -Fq 'vec2 course_mean_gradient =' shaders/vulkan/scene.frag || fail "HOSIERY shader must derive a footprint-filtered course height gradient."
grep -Fq 'vec2 wale_mean_gradient =' shaders/vulkan/scene.frag || fail "HOSIERY shader must derive a footprint-filtered wale height gradient."
grep -Fq 'vec2 knit_mean_gradient = mix(' shaders/vulkan/scene.frag || fail "HOSIERY shader must include stretch-weighted knit gradient response."
grep -Fq 'vec3 position_dx = dFdx(in_world_position)' shaders/vulkan/scene.frag || fail "HOSIERY micro-normal must use world-position screen derivatives."
grep -Fq 'shading_normal = normalize(normal - micro_slope)' shaders/vulkan/scene.frag || fail "HOSIERY filtered micro-slope must perturb the dielectric shading normal."
grep -Fq 'if (abs(area) > 1.0e-10 && !isnan(area) && !isinf(area))' shaders/vulkan/scene.frag || fail "HOSIERY derivative bump must guard degenerate projected surface area."
grep -Fq 'vec2 uv_dx = dFdx(in_uv)' shaders/vulkan/scene.frag || fail "HOSIERY phase filtering must derive the UV screen-x gradient."
grep -Fq 'vec2 uv_dy = dFdy(in_uv)' shaders/vulkan/scene.frag || fail "HOSIERY phase filtering must derive the UV screen-y gradient."
grep -Fq 'float course_modulation_curvature =' shaders/vulkan/scene.frag || fail "Course knit filtering must account for cross-axis phase curvature."
grep -Fq 'float wale_modulation_curvature =' shaders/vulkan/scene.frag || fail "Wale knit filtering must account for cross-axis phase curvature."
grep -Fq 'vec2 course_curvature_allowance = 0.5 *' shaders/vulkan/scene.frag || fail "Course phase footprint must include the half-pixel curvature allowance."
grep -Fq 'vec2 wale_curvature_allowance = 0.5 *' shaders/vulkan/scene.frag || fail "Wale phase footprint must include the half-pixel curvature allowance."
grep -Fq 'vec2 course_component_bound = min(' shaders/vulkan/scene.frag || fail "Course phase footprint must combine local curvature and global amplitude bounds."
grep -Fq 'vec2 wale_component_bound = min(' shaders/vulkan/scene.frag || fail "Wale phase footprint must combine local curvature and global amplitude bounds."
grep -Fq 'abs(course_phase_gradient) + course_curvature_allowance' shaders/vulkan/scene.frag || fail "Course phase footprint must protect against local derivative cancellation."
grep -Fq 'abs(wale_phase_gradient) + wale_curvature_allowance' shaders/vulkan/scene.frag || fail "Wale phase footprint must protect against local derivative cancellation."
grep -Fq 'float course_footprint = length(course_component_bound)' shaders/vulkan/scene.frag || fail "Course Gaussian filtering must use the Euclidean screen-frequency norm."
grep -Fq 'float wale_footprint = length(wale_component_bound)' shaders/vulkan/scene.frag || fail "Wale Gaussian filtering must use the Euclidean screen-frequency norm."
grep -Fq 'const float SILK_HOSIERY_FILTER_EXPONENT = 4.9348022' shaders/vulkan/scene.frag || fail "HOSIERY periodic filtering must use the documented half-pixel Gaussian prefilter."
grep -Fq 'const float SILK_HOSIERY_MICRO_HEIGHT_SCALE = 0.00035' shaders/vulkan/scene.frag || fail "HOSIERY micro-normal must use the explicit provisional height scale."
grep -Fq 'const float SILK_HOSIERY_MICRO_SLOPE_LIMIT = 0.20' shaders/vulkan/scene.frag || fail "HOSIERY micro-normal must clamp the provisional slope."
grep -q 'second_harmonic_attenuation' shaders/vulkan/scene.frag || fail "Knit filtering must estimate the second moment for roughness aggregation."
grep -q 'non-finite HOSIERY auxiliary stretch' tests/android/android_core_app_test.c || fail "Host tests must reject non-finite HOSIERY auxiliary data."
grep -q 'build_vulkan_shaders.sh' scripts/build.sh || fail "APK build must invoke the pinned Vulkan GLSL/SPIR-V toolchain."
grep -q 'scene.vert.spv' scripts/build.sh || fail "APK packaging must stage generated vertex SPIR-V."
grep -q 'scene.frag.spv' scripts/build.sh || fail "APK packaging must stage generated fragment SPIR-V."
[[ -f src/renderer/vulkan/scene_frame_uniform.c && -f src/renderer/vulkan/scene_frame_uniform.h ]] || fail "Vulkan scene frame uniform source/header are missing."
grep -q 'scene_frame_uniform.c' android/jni/Android.mk || fail "Android.mk must compile the Vulkan scene frame uniform builder."
grep -q 'scene_frame_uniform.c' scripts/test_android_core.sh || fail "Portable host tests must compile the Vulkan scene frame uniform builder."
grep -q 'silk_vk_scene_frame_uniform_build' src/renderer/vulkan/scene_frame_uniform.c || fail "Vulkan scene frame uniform builder entry point is missing."
grep -q 'silk_vk_scene_frame_uniform_build' tests/android/android_core_app_test.c || fail "Portable host regression must exercise the Vulkan scene frame uniform builder."
grep -q 'GLSL column-vector transform matches the CPU row-vector camera transform' tests/android/android_core_app_test.c || fail "Frame uniform regression must compare row-vector and column-vector matrix semantics."
grep -Fq 'const SilkBodyTransform *body_transform' src/renderer/vulkan/scene_frame_uniform.h || fail "Frame uniform builder must accept the authoritative body-group transform."
grep -q 'body_transform->rotation_z_radians' src/renderer/vulkan/scene_frame_uniform.c || fail "Frame uniform builder must encode the source body-group Z rotation."
grep -q 'body_transform->translation_x' src/renderer/vulkan/scene_frame_uniform.c || fail "Frame uniform builder must encode the source body-group world-X translation."
grep -q 'source CPU group transform' tests/android/android_core_app_test.c || fail "Frame uniform regression must compare the model matrix with the source group transform."
if grep -Eq '#include[[:space:]]*<vulkan/vulkan.h>' src/renderer/vulkan/scene_frame_uniform.h src/renderer/vulkan/scene_frame_uniform.c; then fail "CPU frame uniform packing must remain independent of Vulkan runtime headers."; fi


renderer_frame_source="$(sed -n '/^int silk_android_vulkan_smoke_render_frame(/,/^void silk_android_vulkan_smoke_destroy(void)$/p' src/renderer/vulkan/android_vulkan_smoke.c)"
[[ -n "$renderer_frame_source" ]] || fail "Vulkan per-frame render function is missing."
grep -q 'silk_vk_scene_gpu_geometry_update' <<< "$renderer_frame_source" || fail "Each Vulkan frame must update its fence-owned dynamic geometry snapshot."
grep -q 'silk_vk_scene_frame_resources_update' <<< "$renderer_frame_source" || fail "Each Vulkan frame must update its fence-owned UBO."
grep -q 'vkCmdPipelineBarrier' <<< "$renderer_frame_source" || fail "Vulkan frame recording must publish host buffer writes to vertex/index/uniform reads."
grep -q 'vkCmdBindDescriptorSets' <<< "$renderer_frame_source" || fail "Vulkan frame recording must bind the frame-slot descriptor set."
grep -q 'vkCmdBindVertexBuffers' <<< "$renderer_frame_source" || fail "Vulkan frame recording must bind the scene vertex buffer."
grep -q 'vkCmdBindIndexBuffer' <<< "$renderer_frame_source" || fail "Vulkan frame recording must bind the scene index buffer."
grep -q 'vkCmdDrawIndexed' <<< "$renderer_frame_source" || fail "Vulkan frame recording must issue indexed scene draws."
grep -q 'SILK_RENDERER_SCENE_MESH_FLAG_TRANSPARENT' <<< "$renderer_frame_source" || fail "The opaque bootstrap pass must not silently draw transparent hosiery as opaque."
grep -q 'silk_renderer_scene_hosiery_order' <<< "$renderer_frame_source" || fail "The Vulkan frame must sort HOSIERY legs with the legacy camera-yaw rule."
grep -q 'hosiery_order\[hosiery_index\]' <<< "$renderer_frame_source" || fail "HOSIERY draw recording must follow the explicit far-to-near leg order."
grep -q 'hosiery_pipelines.back_faces' <<< "$renderer_frame_source" || fail "Each HOSIERY leg must draw its back-face pass."
grep -q 'hosiery_pipelines.front_faces' <<< "$renderer_frame_source" || fail "Each HOSIERY leg must draw its front-face pass."
grep -q 'mesh->role != role' <<< "$renderer_frame_source" || fail "Each ordered HOSIERY mesh range must match its requested role."
grep -q 'mesh->material != SILK_RENDERER_SCENE_MATERIAL_HOSIERY' <<< "$renderer_frame_source" || fail "HOSIERY render pass must accept only HOSIERY material ranges."
grep -q 'mesh->side != expected_side' <<< "$renderer_frame_source" || fail "HOSIERY render pass must preserve the left/right side mapping."
grep -Fq 'SILK_ANDROID_VULKAN_HOSIERY_PREVIEW_COVERAGE_PROXY 0.50f' src/renderer/vulkan/android_vulkan_smoke.c || fail "The uncalibrated HOSIERY preview coverage proxy must remain explicit."
grep -Fq 'SILK_ANDROID_VULKAN_HOSIERY_YARN_TRANSMISSION_PREVIEW_PROXY 0.0f' src/renderer/vulkan/android_vulkan_smoke.c || fail "The uncalibrated HOSIERY transmission preview proxy must remain explicit."
grep -Fq 'hosiery_material_parameters=preview-coverage-proxy;two-sided-normal-flip;roughness-wale;roughness-course' scripts/check_vulkan_shader_abi.py || fail "SPIR-V manifest must identify the HOSIERY preview-coverage parameter."
grep -Fq 'hosiery_yarn_transmission_preview=base-color-alpha;uncalibrated;effective-alpha=coverage-proxy*(1-transmission-proxy)' scripts/check_vulkan_shader_abi.py || fail "SPIR-V manifest must identify the HOSIERY transmission preview parameter."
grep -Fq 'float preview_coverage_proxy = clamp(material_data.parameters.x, 0.0, 1.0)' shaders/vulkan/scene.frag || fail "HOSIERY shader must clamp its preview coverage proxy."
grep -Fq 'float yarn_transmission_preview_proxy = clamp(material_data.base_color.a, 0.0, 1.0)' shaders/vulkan/scene.frag || fail "HOSIERY shader must clamp its preview transmission proxy."
grep -Fq 'output_alpha = preview_coverage_proxy * (1.0 - yarn_transmission_preview_proxy)' shaders/vulkan/scene.frag || fail "HOSIERY effective alpha must combine the two explicit preview proxies."
grep -Fq '{ 0.092f, 0.091f, 0.098f, SILK_ANDROID_VULKAN_HOSIERY_YARN_TRANSMISSION_PREVIEW_PROXY }' src/renderer/vulkan/android_vulkan_smoke.c || fail "HOSIERY material must bind the transmission preview proxy to base_color alpha."
grep -Fq '{ SILK_ANDROID_VULKAN_HOSIERY_PREVIEW_COVERAGE_PROXY, 1.0f,' src/renderer/vulkan/android_vulkan_smoke.c || fail "HOSIERY material must bind the coverage preview proxy to parameters.x."
grep -Fq 'float opacity = clamp(material_data.parameters.x, 0.0, 1.0)' shaders/vulkan/scene.frag || fail "Opaque material opacity multiplier must remain unchanged."
grep -Fq 'output_alpha = clamp(material_data.base_color.a, 0.0, 1.0) * opacity' shaders/vulkan/scene.frag || fail "Opaque material alpha must preserve its original base-alpha times opacity path."
grep -Fq 'opaque_material_alpha=base-color-alpha*parameters-x-opacity-multiplier' scripts/check_vulkan_shader_abi.py || fail "SPIR-V manifest must describe the unchanged opaque alpha path."
grep -q 'silk_vk_scene_hosiery_pipelines_create' src/renderer/vulkan/android_vulkan_smoke.c || fail "The transparent HOSIERY pipeline pair must be created."
grep -q 'silk_vk_scene_hosiery_pipelines_destroy' src/renderer/vulkan/android_vulkan_smoke.c || fail "The transparent HOSIERY pipeline pair must be destroyed."
grep -q 'yaw_radians' src/camera.h || fail "Camera state must retain world-up yaw independently of pitch and roll."
grep -q 'remainder(' src/camera.c || fail "Camera yaw accumulation must wrap large rotations."
grep -q 'camera->yaw_radians' src/renderer_scene.c || fail "HOSIERY sorting must read the tracked world-up camera yaw."
# Match the C expression as literal source text: BRE \+ is a repetition operator in GNU grep.
grep -Fq -- 'right_near_score = 0.78 * sin(yaw) + 0.10 * cos(yaw)' src/renderer_scene.c || fail "CPU HOSIERY sorting must preserve the legacy yaw expression."
grep -q 'silk_renderer_scene_hosiery_order' tests/android/android_core_app_test.c || fail "Host regressions must exercise camera-relative HOSIERY ordering."
grep -q 'camera roll does not change horizontal hosiery sorting' tests/android/android_core_app_test.c || fail "Host regression must cover roll-invariant leg sorting."
grep -q 'near-vertical pitch preserves tracked world-up HOSIERY ordering' tests/android/android_core_app_test.c || fail "Host regression must cover stable ordering near a pitch pole."
grep -q 'gl_FrontFacing' shaders/vulkan/scene.frag || fail "Transparent two-sided shading must correct back-face normals."
if grep -Fq 'if (hosiery_material && !gl_FrontFacing)' shaders/vulkan/scene.frag; then fail "HOSIERY geometric normals must not be face-flipped before cotangent micro-normal construction."; fi
grep -Fq 'shading_normal = -shading_normal;' shaders/vulkan/scene.frag || fail "HOSIERY back faces must flip the complete perturbed shading normal."
micro_normal_line="$(grep -nF 'shading_normal = normalize(normal - micro_slope)' shaders/vulkan/scene.frag | cut -d: -f1)"
backface_normal_line="$(grep -nF 'shading_normal = -shading_normal;' shaders/vulkan/scene.frag | cut -d: -f1)"
hosiery_lighting_line="$(grep -nF 'lit_color = silk_hosiery_dielectric_lighting(' shaders/vulkan/scene.frag | cut -d: -f1)"
[[ -n "$micro_normal_line" && -n "$backface_normal_line" && -n "$hosiery_lighting_line" ]] || fail "Could not locate HOSIERY micro-normal and face-forward order."
(( micro_normal_line < backface_normal_line && backface_normal_line < hosiery_lighting_line )) || fail "HOSIERY must construct the cotangent micro-normal before flipping the complete back-face normal."
if grep -Eq 'vkQueueWaitIdle|vkDeviceWaitIdle' <<< "$renderer_frame_source"; then fail "The steady-state Vulkan frame function must not use queue/device idle waits."; fi

grep -q 'silk_android_vulkan_create_depth_resources' src/renderer/vulkan/android_vulkan_smoke.c || fail "Vulkan swapchain creation must allocate depth attachments."

grep -Fq 'VK_COLOR_SPACE_SRGB_NONLINEAR_KHR' src/renderer/vulkan/android_vulkan_smoke.c || fail "Swapchain output must select the sRGB nonlinear presentation color space."
grep -Fq 'VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT |' src/renderer/vulkan/android_vulkan_smoke.c || fail "Swapchain format selection must require optimal color-attachment support."
grep -Fq 'VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT;' src/renderer/vulkan/android_vulkan_smoke.c || fail "Swapchain format selection must require attachment blending for transparent HOSIERY."
grep -Fq 'smoke.color_space = selected_format.colorSpace' src/renderer/vulkan/android_vulkan_smoke.c || fail "Vulkan smoke state must retain the selected presentation color space."
grep -Fq 'Swapchain output contract: format=%d color_space=%d' src/renderer/vulkan/android_vulkan_smoke.c || fail "Vulkan Debug diagnostics must record the selected swapchain output contract."
grep -Fq 'SWAPCHAIN_OUTPUT_CONTRACT format=%d color_space=%d' src/renderer/vulkan/android_vulkan_smoke.c || fail "The app-owned Debug session log must record the selected numeric swapchain format/colorspace."
swapchain_output_logger="$(sed -n '/^static void silk_android_vulkan_log_output_contract(void)/,/^#endif$/p' src/renderer/vulkan/android_vulkan_smoke.c)"
[[ -n "$swapchain_output_logger" ]] || fail "The Debug-only swapchain output logger is missing."
grep -Fq 'silk_android_debug_log_event(message)' <<< "$swapchain_output_logger" || fail "The selected swapchain output contract must be written to the app-owned Debug log."
android_main_source="$(sed -n '/^void android_main(/,$p' src/platform/android/android_entry.c)"
for cleanup_marker in \
	'EXIT_CLEANUP_BEGIN reason=%s' \
	'EXIT_CLEANUP_STAGE call_returned=vulkan_destroy' \
	'EXIT_CLEANUP_STAGE returned=jobs_shutdown_block' \
	'EXIT_CLEANUP_STAGE returned=core_destroy_block' \
	'silk_android_debug_log_finish(exit_reason)'; do
	grep -Fq "$cleanup_marker" <<< "$android_main_source" || fail "NativeActivity Debug teardown trace is missing: $cleanup_marker"
done
cleanup_begin_line="$(grep -nF 'EXIT_CLEANUP_BEGIN reason=%s' src/platform/android/android_entry.c | cut -d: -f1)"
vulkan_cleanup_line="$(grep -nF 'EXIT_CLEANUP_STAGE call_returned=vulkan_destroy' src/platform/android/android_entry.c | cut -d: -f1)"
jobs_cleanup_line="$(grep -nF 'EXIT_CLEANUP_STAGE returned=jobs_shutdown_block' src/platform/android/android_entry.c | cut -d: -f1)"
core_cleanup_line="$(grep -nF 'EXIT_CLEANUP_STAGE returned=core_destroy_block' src/platform/android/android_entry.c | cut -d: -f1)"
session_finish_line="$(grep -nF 'silk_android_debug_log_finish(exit_reason)' src/platform/android/android_entry.c | cut -d: -f1)"
(( cleanup_begin_line < vulkan_cleanup_line && vulkan_cleanup_line < jobs_cleanup_line && jobs_cleanup_line < core_cleanup_line && core_cleanup_line < session_finish_line )) || fail "NativeActivity Debug teardown markers must follow the actual cleanup order."
surface_format_selector="$(sed -n '/^static int silk_android_vulkan_choose_surface_format(/,/^static VkCompositeAlphaFlagBitsKHR/p' src/renderer/vulkan/android_vulkan_smoke.c)"
[[ -n "$surface_format_selector" ]] || fail "Vulkan surface-format selector is missing."
grep -Fq 'vkGetPhysicalDeviceFormatProperties(' <<< "$surface_format_selector" || fail "Surface-format selector must query per-device format properties."
grep -Fq 'VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT' <<< "$surface_format_selector" || fail "Surface-format selector must require blending support."
if grep -Fq '*selected = formats[0]' <<< "$surface_format_selector"; then fail "Swapchain selection must not fall back to an arbitrary surface format."; fi
grep -q 'VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT' src/renderer/vulkan/android_vulkan_smoke.c || fail "Depth images must use depth-stencil attachment usage."
grep -q 'render_pass_info.attachmentCount = 2u' src/renderer/vulkan/android_vulkan_smoke.c || fail "The scene render pass must declare color and depth attachments."
grep -q 'framebuffer_info.attachmentCount = 2u' src/renderer/vulkan/android_vulkan_smoke.c || fail "Each swapchain framebuffer must bind color and depth image views."
grep -q 'depth_stencil_info.depthTestEnable = VK_TRUE' src/renderer/vulkan/scene_graphics_pipeline.c || fail "Opaque bootstrap pipeline must enable depth testing."
grep -q 'depth_stencil_info.depthWriteEnable = depth_write_enabled' src/renderer/vulkan/scene_graphics_pipeline.c || fail "Graphics pipeline must use its explicit depth-write state."
grep -Fq 'color_blend_attachment.blendEnable = blend_enabled;' src/renderer/vulkan/scene_graphics_pipeline.c || fail "Graphics pipeline must apply its explicit blend-enable state."
grep -Fq 'VK_CULL_MODE_NONE,' src/renderer/vulkan/scene_graphics_pipeline.c || fail "Opaque bootstrap pipeline must retain its no-cull state."
grep -Fq 'VK_FALSE,' src/renderer/vulkan/scene_graphics_pipeline.c || fail "Opaque bootstrap pipeline must disable blending."
# create_variant arguments: cull mode, front-face winding, blend enable, depth-write enable.
grep -Fq 'VK_CULL_MODE_FRONT_BIT, VK_FRONT_FACE_CLOCKWISE, VK_TRUE, VK_FALSE' src/renderer/vulkan/scene_graphics_pipeline.c || fail "HOSIERY back-face pipeline must use clockwise winding, enable blending and disable depth writes."
grep -Fq 'VK_CULL_MODE_BACK_BIT, VK_FRONT_FACE_CLOCKWISE, VK_TRUE, VK_FALSE' src/renderer/vulkan/scene_graphics_pipeline.c || fail "HOSIERY front-face pipeline must use clockwise winding, enable blending and disable depth writes."
grep -q 'VK_BLEND_FACTOR_SRC_ALPHA' src/renderer/vulkan/scene_graphics_pipeline.c || fail "Transparent pipeline must use straight-alpha source blending."
grep -q 'VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA' src/renderer/vulkan/scene_graphics_pipeline.c || fail "Transparent pipeline must use source-over destination blending."

depth_create_line="$(grep -n 'if (!silk_android_vulkan_create_depth_resources())' src/renderer/vulkan/android_vulkan_smoke.c | cut -d: -f1 || true)"
render_pass_create_line="$(grep -n 'result = vkCreateRenderPass(' src/renderer/vulkan/android_vulkan_smoke.c | head -n 1 | cut -d: -f1 || true)"
[[ -n "$depth_create_line" && -n "$render_pass_create_line" ]] || fail "Could not locate depth-resource/render-pass creation order."
(( depth_create_line < render_pass_create_line )) || fail "Depth resources must exist before render-pass/framebuffer creation."

grep -q 'silk_android_vulkan_smoke_render_frame' src/platform/android/android_entry.c || fail "NativeActivity must drive the Vulkan renderer from its frame callback."
grep -q 'silk_android_vulkan_ready' src/platform/android/android_entry.c || fail "NativeActivity must gate display-frame scheduling on a ready Vulkan renderer."
derived_update_line="$(grep -n 'succeeded = silk_core_app_update_derived_data' src/platform/android/android_entry.c | head -n 1 | cut -d: -f1 || true)"
render_call_line="$(grep -n 'render_result = silk_android_vulkan_smoke_render_frame' src/platform/android/android_entry.c | head -n 1 | cut -d: -f1 || true)"
[[ -n "$derived_update_line" && -n "$render_call_line" ]] || fail "Could not locate CPU derived-data/render ordering."
(( derived_update_line < render_call_line )) || fail "CPU derived data must be updated before building and drawing the renderer snapshot."

grep -q 'SILK_ANDROID_VULKAN_TIMESTAMP_QUERY_COUNT 4u' src/renderer/vulkan/android_vulkan_smoke.c || fail "Each Debug frame slot must allocate four timestamp queries."
grep -q 'queryCount = SILK_ANDROID_VULKAN_TIMESTAMP_QUERY_COUNT' src/renderer/vulkan/android_vulkan_smoke.c || fail "Timestamp query pools must allocate the full four-query pair of pass scopes."
grep -q 'vkCmdResetQueryPool' <<< "$renderer_frame_source" || fail "Debug Vulkan frame recording must reset all slot-owned timestamp queries."
grep -q 'query,.*SILK_ANDROID_VULKAN_TIMESTAMP_QUERY_COUNT' <<< "$renderer_frame_source" || grep -q 'SILK_ANDROID_VULKAN_TIMESTAMP_QUERY_COUNT);' <<< "$renderer_frame_source" || fail "Debug Vulkan frame recording must reset all four timestamp queries."
grep -q 'hosiery_command_record_ns' src/renderer/vulkan/android_vulkan_smoke.c || fail "Debug timing must expose HOSIERY command-record duration."
grep -q 'SILK_ANDROID_VULKAN_TIMING_HOSIERY_COMMAND_RECORD' src/renderer/vulkan/android_vulkan_smoke.h || fail "Debug timing API must define the HOSIERY command-record valid bit."
grep -q 'hosiery_record\[n=%u' src/platform/android/android_entry.c || fail "CPU profiler must report the HOSIERY command-record scope."
grep -q 'pass=%s' src/renderer/vulkan/android_vulkan_smoke.c || fail "GPU profiler must report named opaque and HOSIERY pass scopes."
grep -q 'timestamp_samples\[SILK_ANDROID_VULKAN_GPU_SCOPE_COUNT\]' src/renderer/vulkan/android_vulkan_smoke.c || fail "GPU profiler must keep separate bounded sample arrays per pass."
grep -q 'vkCmdWriteTimestamp' <<< "$renderer_frame_source" || fail "Debug Vulkan frame recording must bracket the opaque pass with timestamps."
grep -q 'vkGetQueryPoolResults' src/renderer/vulkan/android_vulkan_smoke.c || fail "Debug Vulkan profiler must collect completed slot query results."
grep -q 'timestampValidBits' src/renderer/vulkan/android_vulkan_smoke.c || fail "GPU timestamps must mask wraparound using queue timestampValidBits."
grep -q 'timestampComputeAndGraphics' src/renderer/vulkan/android_vulkan_smoke.c || fail "GPU timestamp queries must check timestampComputeAndGraphics support."
grep -q 'SILK_ANDROID_VULKAN_DEBUG_SAMPLE_COUNT 120u' src/renderer/vulkan/android_vulkan_smoke.c || fail "GPU timing samples must use a bounded 120-sample ring."
grep -q 'SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT 120u' src/platform/android/android_entry.c || fail "CPU timing samples must use bounded 120-frame aggregation."
grep -q 'p95=%.4f' src/platform/android/android_entry.c || fail "CPU profiling must report percentile summaries rather than only means/maxima."
grep -q 'p95_ms=%.4f' src/renderer/vulkan/android_vulkan_smoke.c || fail "GPU profiling must report percentile summaries rather than per-frame logs."

timing_header_section="$(sed -n '/^#if SILK_DEBUG$/,/^#endif$/p' src/renderer/vulkan/android_vulkan_smoke.h)"
grep -q 'typedef struct SilkAndroidVulkanFrameTimings' <<< "$timing_header_section" || fail "The frame timing type must be inside the SILK_DEBUG header guard."
grep -q '^#if SILK_DEBUG$' src/renderer/vulkan/android_vulkan_smoke.c || fail "Vulkan timestamp state/commands must be compile-time gated by SILK_DEBUG."
grep -q '^#if SILK_DEBUG$' src/platform/android/android_entry.c || fail "Android CPU profiler state/commands must be compile-time gated by SILK_DEBUG."

info "NDK project prerequisites found. Build orchestration can proceed."
info "This check does not establish that the selected NDK/SDK tools successfully compile or package the application."

