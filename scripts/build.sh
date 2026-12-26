#!/usr/bin/env bash
set -Eeuo pipefail

BUILD_PHASE="script startup"
silk_report_error() {
	local status="$1"
	local line="$2"
	local command_text="$3"
	trap - ERR
	printf '[android-build] ERROR phase=%s status=%s file=%s line=%s\n' \
		"${BUILD_PHASE:-unknown}" "$status" "${BASH_SOURCE[1]:-${BASH_SOURCE[0]:-unknown}}" "$line" >&2
	printf '[android-build] ERROR command=%s\n' "$command_text" >&2
	local frame
	for ((frame = 1; frame < ${#FUNCNAME[@]}; frame++)); do
		printf '[android-build] ERROR stack[%s]=%s at %s:%s\n' \
			"$frame" "${FUNCNAME[$frame]}" "${BASH_SOURCE[$frame]:-unknown}" "${BASH_LINENO[$((frame - 1))]:-0}" >&2
	done
	exit "$status"
}
trap 'silk_report_error "$?" "$LINENO" "$BASH_COMMAND"' ERR

script_dir="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
repo_root="$(cd -- "$script_dir/.." && pwd)"
cd "$repo_root"

usage() { echo "Usage: bash scripts/build.sh {debug|release|clean}" >&2; }
if [[ "$#" -ne 1 ]]; then usage; exit 2; fi
mode="$1"
BUILD_PHASE="mode=$mode initialization"
case "$mode" in
	debug|release|clean) ;;
	*) usage; exit 2 ;;
esac

if [[ "$mode" == clean ]]; then
	rm -rf build dist android/obj android/libs
	exit 0
fi

BUILD_PHASE="source revision and working-tree provenance"
command -v git >/dev/null 2>&1 || {
	echo "[android-build] ERROR phase=$BUILD_PHASE: git is required to identify the source revision." >&2
	exit 2
}
source_revision="$(git -C "$repo_root" rev-parse --verify 'HEAD^{commit}' 2>/dev/null)" || {
	echo "[android-build] ERROR phase=$BUILD_PHASE: repository HEAD is unavailable." >&2
	exit 2
}
[[ "$source_revision" =~ ^[0-9a-f]{40}$ ]] || {
	echo "[android-build] ERROR phase=$BUILD_PHASE: invalid Git commit SHA." >&2
	exit 2
}
source_tree_status="$(git -C "$repo_root" status --porcelain --untracked-files=all)" || {
	echo "[android-build] ERROR phase=$BUILD_PHASE: cannot inspect the working tree." >&2
	exit 2
}
if [[ -n "$source_tree_status" ]]; then source_tree_state=dirty; else source_tree_state=clean; fi
echo "[android-build] source revision=$source_revision; working tree=$source_tree_state"

BUILD_PHASE="Android environment and project preflight"
echo "[android-build] phase=$BUILD_PHASE"
bash scripts/check_android_env.sh --build

package_config="android/package.properties"
package_property() {
	local key="$1"
	sed -n "s/^$key=//p" "$package_config"
}
android_application_id="$(package_property applicationId)"
android_abi="$(package_property abi)"
android_min_sdk="$(package_property minSdkVersion)"
android_target_sdk="$(package_property targetSdkVersion)"
config_version_code="$(package_property versionCode)"
config_version_name="$(package_property versionName)"
version_code="${SILK_VERSION_CODE:-$config_version_code}"
version_name="${SILK_VERSION_NAME:-$config_version_name}"
[[ "$version_code" =~ ^[1-9][0-9]*$ ]] || { echo "SILK_VERSION_CODE must be a positive integer." >&2; exit 2; }
[[ -n "$version_name" ]] || { echo "SILK_VERSION_NAME must not be empty." >&2; exit 2; }

host_os="$(uname -s)"
case "$host_os" in
	MSYS*|MINGW*|CYGWIN*) host_kind=windows ;;
	Linux*) host_kind=linux ;;
	*) echo "Unsupported build host: $host_os" >&2; exit 2 ;;
esac
if [[ -n "${JAVA_HOME:-}" ]]; then
	if [[ "$host_kind" == windows ]]; then
		PATH="$(cygpath -u "$JAVA_HOME")/bin:$PATH"
	else
		PATH="$JAVA_HOME/bin:$PATH"
	fi
	export PATH
fi

normalize_path() {
	if [[ "$host_kind" == windows ]]; then cygpath -u "$1"; else printf '%s\n' "$1"; fi
}

powershell_quote() {
	local value="$1"
	value="${value//\'/\'\'}"
	printf "'%s'" "$value"
}

run_windows_batch() {
	local batch_file="$1"
	shift
	local command
	local arg
	local converted
	local previous_was_path=0
	command="& $(powershell_quote "$(cygpath -am "$batch_file")")"
	for arg in "$@"; do
		converted="$arg"
		if [[ "$previous_was_path" -eq 1 ]]; then
			converted="$(cygpath -am "$arg")"
			previous_was_path=0
		elif [[ "$arg" == --ks || "$arg" == --out || "$arg" == -C ]]; then
			previous_was_path=1
		elif [[ "$arg" == NDK_OUT=* || "$arg" == NDK_LIBS_OUT=* ]]; then
			local key="${arg%%=*}"
			local value="${arg#*=}"
			converted="$key=$(cygpath -am "$value")"
		elif [[ "$arg" == /* && -e "$arg" ]]; then
			converted="$(cygpath -am "$arg")"
		fi
		command+=" $(powershell_quote "$converted")"
	done
	command+="; exit \$LASTEXITCODE"
	powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command "$command"
}

run_ndk_build() {
	local output_root="$1"
	local ndk_debug="$2"
	local silk_debug="$3"
	local source_revision="$4"
	local source_tree_state="$5"
	local ndk_root
	local project_dir="$repo_root/android"
	local object_dir="$output_root/obj"
	local library_dir="$output_root/libs"
	local generated_include_dir="$object_dir/generated"
	local generated_header="$generated_include_dir/silk_build_provenance.h"
	local generated_header_tmp="$generated_header.tmp.$$"
	local jobs="$ndk_jobs"
	local ndk_verbose="${SILK_NDK_VERBOSE:-0}"
	local ndk_log="$output_root/ndk-build.log"
	local status=0
	local -a verbose_args=()
	local -a pipeline_status=()
	case "$ndk_verbose" in
		0) ;;
		1) verbose_args+=(V=1) ;;
		*) echo "SILK_NDK_VERBOSE must be 0 or 1." >&2; return 2 ;;
	esac
	if [[ ! "$jobs" =~ ^[1-9][0-9]*$ ]]; then
		echo "SILK_BUILD_JOBS must be a positive integer; got: $jobs" >&2
		return 2
	fi
	mkdir -p "$object_dir" "$library_dir" "$generated_include_dir"
	{
		printf '%s\n' '#ifndef SILK_BUILD_PROVENANCE_H' '#define SILK_BUILD_PROVENANCE_H'
		printf '#define SILK_BUILD_REVISION "%s"\n' "$source_revision"
		printf '#define SILK_BUILD_TREE_STATE "%s"\n' "$source_tree_state"
		printf '%s\n' '#endif'
	} > "$generated_header_tmp"
	if ! cmp -s "$generated_header_tmp" "$generated_header"; then
		mv -f "$generated_header_tmp" "$generated_header"
	else
		rm -f "$generated_header_tmp"
	fi
	ndk_root="$(normalize_path "$NDK_ROOT")"
	echo "[android-build] NDK build jobs=$jobs"
	echo "[android-build] NDK build log=$ndk_log"
	if [[ "$host_kind" == windows ]]; then
		if run_windows_batch "$ndk_root/ndk-build.cmd" \
			-C "$project_dir" \
			"NDK_OUT=$object_dir" \
			"NDK_LIBS_OUT=$library_dir" \
			"NDK_DEBUG=$ndk_debug" \
			"SILK_DEBUG=$silk_debug" \
			SILK_BUILD_TESTS=0 \
			"-j$jobs" \
			"${verbose_args[@]}" 2>&1 | tee "$ndk_log"; then
			status=0
		else
			pipeline_status=("${PIPESTATUS[@]}")
			status="${pipeline_status[0]:-1}"
			if [[ "$status" -eq 0 ]]; then
				status="${pipeline_status[1]:-1}"
			fi
		fi
	else
		if "$ndk_root/ndk-build" -C "$project_dir" \
			"NDK_OUT=$object_dir" \
			"NDK_LIBS_OUT=$library_dir" \
			"NDK_DEBUG=$ndk_debug" \
			"SILK_DEBUG=$silk_debug" \
			SILK_BUILD_TESTS=0 \
			"-j$jobs" \
			"${verbose_args[@]}" 2>&1 | tee "$ndk_log"; then
			status=0
		else
			pipeline_status=("${PIPESTATUS[@]}")
			status="${pipeline_status[0]:-1}"
			if [[ "$status" -eq 0 ]]; then
				status="${pipeline_status[1]:-1}"
			fi
		fi
	fi
	if [[ "$status" -ne 0 ]]; then
		echo "[android-build] NDK build failed (status=$status); complete output: $ndk_log" >&2
		return "$status"
	fi
}

run_apksigner() {
	local tool="$1"
	shift
	if [[ "$host_kind" == windows ]]; then
		run_windows_batch "$tool" "$@"
	else
		"$tool" "$@"
	fi
}

sdk_root="$(normalize_path "${ANDROID_SDK_ROOT:-${ANDROID_HOME:-}}")"
build_tools="$sdk_root/build-tools/$SILK_BUILD_TOOLS_VERSION"
if [[ "$host_kind" == windows ]]; then
	aapt2="$build_tools/aapt2.exe"
	zipalign="$build_tools/zipalign.exe"
	apksigner="$build_tools/apksigner.bat"
	if [[ -n "${JAVA_HOME:-}" ]]; then keytool="$(normalize_path "$JAVA_HOME")/bin/keytool.exe"; else keytool="$(command -v keytool)"; fi
	readelf="$(normalize_path "$NDK_ROOT")/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-readelf.exe"
else
	aapt2="$build_tools/aapt2"
	zipalign="$build_tools/zipalign"
	apksigner="$build_tools/apksigner"
	if [[ -n "${JAVA_HOME:-}" ]]; then keytool="$JAVA_HOME/bin/keytool"; else keytool="$(command -v keytool)"; fi
	readelf="$(normalize_path "$NDK_ROOT")/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-readelf"
fi
android_jar="$sdk_root/platforms/android-31/android.jar"

if [[ "$mode" == release ]]; then
	: "${SILK_RELEASE_KEYSTORE:?Set SILK_RELEASE_KEYSTORE for a signed Release APK.}"
	: "${SILK_RELEASE_KEY_ALIAS:?Set SILK_RELEASE_KEY_ALIAS for a signed Release APK.}"
	: "${SILK_RELEASE_STORE_PASSWORD:?Set SILK_RELEASE_STORE_PASSWORD for a signed Release APK.}"
	: "${SILK_RELEASE_KEY_PASSWORD:?Set SILK_RELEASE_KEY_PASSWORD for a signed Release APK.}"
	release_keystore="$(normalize_path "$SILK_RELEASE_KEYSTORE")"
	[[ -f "$release_keystore" ]] || { echo "Release keystore does not exist: $SILK_RELEASE_KEYSTORE" >&2; exit 2; }
fi

if [[ "$mode" == debug ]]; then ndk_debug=1; silk_debug=1; debuggable=true; else ndk_debug=0; silk_debug=0; debuggable=false; fi
ndk_verbose="${SILK_NDK_VERBOSE:-0}"
case "$ndk_verbose" in
	0|1) ;;
	*) echo "SILK_NDK_VERBOSE must be 0 or 1." >&2; exit 2 ;;
esac
ndk_jobs="${SILK_BUILD_JOBS:-1}"
[[ "$ndk_jobs" =~ ^[1-9][0-9]*$ ]] || {
	echo "SILK_BUILD_JOBS must be a positive integer; got: $ndk_jobs" >&2
	exit 2
}
output_root="$repo_root/build/android/$mode"
package_root="$repo_root/build/package/$mode"
mkdir -p "$package_root" "$repo_root/dist"
printf 'mode=%s\nhost=%s\nsource_revision=%s\nsource_tree_state=%s\napplication_id=%s\nndk_revision=%s\nbuild_tools=%s\nabi=%s\nmin_sdk=%s\ntarget_sdk=%s\nversion_code=%s\nversion_name=%s\nSILK_DEBUG=%s\nNDK_C_OPTIMIZATION=-O3\nNDK_C_OPTIMIZATION_SOURCE=Application.mk:APP_CONLYFLAGS\nSILK_NDK_VERBOSE=%s\nNDK_BUILD_JOBS=%s\nSILK_BUILD_TESTS=0\n' \
	"$mode" "$host_kind" "$source_revision" "$source_tree_state" "$android_application_id" "$SILK_NDK_REVISION" "$SILK_BUILD_TOOLS_VERSION" \
	"$android_abi" "$android_min_sdk" "$android_target_sdk" "$version_code" "$version_name" "$silk_debug" "$ndk_verbose" "$ndk_jobs" > "$package_root/build-config.txt"
echo "[android-build] source revision=$source_revision; working tree=$source_tree_state"
echo "[android-build] Native C optimization: -O3 via Application.mk APP_CONLYFLAGS (Debug/Release)"
echo "[android-build] NDK parallel jobs: $ndk_jobs (serial default)"
echo "[android-build] Full NDK stdout/stderr: $output_root/ndk/ndk-build.log"
if [[ "$ndk_verbose" == 1 ]]; then
	echo "[android-build] NDK verbose mode enabled; compiler command lines will be printed."
fi

shader_output="$output_root/shaders"
BUILD_PHASE="Vulkan GLSL compilation and SPIR-V ABI validation"
echo "[android-build] phase=$BUILD_PHASE"
bash scripts/build_vulkan_shaders.sh "$shader_output"

BUILD_PHASE="NDK native compilation and linking"
echo "[android-build] phase=$BUILD_PHASE"
run_ndk_build "$output_root/ndk" "$ndk_debug" "$silk_debug" "$source_revision" "$source_tree_state"
native_library="$output_root/ndk/libs/$android_abi/libsilk_android.so"
BUILD_PHASE="native library output verification"
[[ -f "$native_library" ]] || { echo "ndk-build did not produce: $native_library" >&2; exit 1; }

# Keep manifest source immutable; only the generated package manifest changes by build mode.
manifest="$package_root/AndroidManifest.xml"
if [[ "$mode" == debug ]]; then
	sed \
		-e "s/android:debuggable=\"false\"/android:debuggable=\"$debuggable\"/" \
		-e '/<application/i\
    <uses-permission android:name="android.permission.MANAGE_EXTERNAL_STORAGE" />' \
		android/AndroidManifest.xml > "$manifest"
	if ! grep -Fq 'android.permission.MANAGE_EXTERNAL_STORAGE' "$manifest"; then
		echo "Debug manifest is missing MANAGE_EXTERNAL_STORAGE." >&2
		exit 1
	fi
else
	sed "s/android:debuggable=\"false\"/android:debuggable=\"$debuggable\"/" android/AndroidManifest.xml > "$manifest"
	if grep -Fq 'android.permission.MANAGE_EXTERNAL_STORAGE' "$manifest"; then
		echo "Release manifest must not request MANAGE_EXTERNAL_STORAGE." >&2
		exit 1
	fi
fi
if ! grep -q "android:debuggable=\"$debuggable\"" "$manifest"; then
	echo "Failed to generate the $mode manifest debuggable attribute." >&2
	exit 1
fi

BUILD_PHASE="manifest and APK resource preparation"
echo "[android-build] phase=$BUILD_PHASE"
unsigned_apk="$package_root/silk-$mode-unsigned.apk"
aligned_apk="$package_root/silk-$mode-aligned.apk"
base_apk="$package_root/base.apk"
compiled_resources="$package_root/compiled-resources"
rm -rf "$compiled_resources"
mkdir -p "$compiled_resources"
"$aapt2" compile --dir "$repo_root/android/res" -o "$compiled_resources"
mapfile -d '' -t compiled_resource_files < <(
	find "$compiled_resources" -maxdepth 1 -type f -name '*.flat' -print0 | sort -z
)
[[ "${#compiled_resource_files[@]}" -gt 0 ]] || { echo "AAPT2 did not produce any compiled resource files." >&2; exit 1; }
"$aapt2" link \
	"${compiled_resource_files[@]}" \
	--manifest "$manifest" \
	-I "$android_jar" \
	--min-sdk-version "$android_min_sdk" \
	--target-sdk-version "$android_target_sdk" \
	--version-code "$version_code" \
	--version-name "$version_name" \
	-o "$base_apk"

staging="$package_root/staging"
rm -rf "$staging"
mkdir -p "$staging/lib/$android_abi" "$staging/assets"
cp "$native_library" "$staging/lib/$android_abi/libsilk_android.so"

asset_entries=()
while IFS= read -r -d '' asset_source; do
	asset_relative="${asset_source#android/assets/}"
	[[ "$asset_relative" != "$asset_source" ]] || { echo "Asset escaped android/assets: $asset_source" >&2; exit 1; }
	if [[ "$mode" == release && "$asset_relative" == "textures/rgba8_upload_probe.png" ]]; then
		continue
	fi
	asset_destination="$staging/assets/$asset_relative"
	mkdir -p "$(dirname "$asset_destination")"
	cp "$asset_source" "$asset_destination"
	asset_entries+=("assets/$asset_relative")
done < <(find android/assets -type f ! -name '.gitkeep' -print0)

for shader_name in scene.vert.spv scene.frag.spv; do
	shader_source="$shader_output/$shader_name"
	shader_destination="$staging/assets/shaders/$shader_name"
	[[ -f "$shader_source" ]] || {
		echo "Compiled Vulkan shader is missing: $shader_source" >&2
		exit 1
	}
	[[ ! -e "$shader_destination" ]] || {
		echo "Generated shader conflicts with an existing runtime asset: assets/shaders/$shader_name" >&2
		exit 1
	}
	mkdir -p "$(dirname "$shader_destination")"
	cp "$shader_source" "$shader_destination"
	asset_entries+=("assets/shaders/$shader_name")
done

(
	cd "$staging"
	zip -q -0 "$base_apk" "lib/$android_abi/libsilk_android.so"
	if [[ "${#asset_entries[@]}" -gt 0 ]]; then
		zip -q -r "$base_apk" assets
	fi
)
BUILD_PHASE="APK ZIP alignment"
echo "[android-build] phase=$BUILD_PHASE"
cp "$base_apk" "$unsigned_apk"
"$zipalign" -P 16 -f -v 4 "$unsigned_apk" "$aligned_apk"

BUILD_PHASE="APK signing"
echo "[android-build] phase=$BUILD_PHASE"
if [[ "$mode" == debug ]]; then
	debug_keystore="$repo_root/build/android/debug.keystore"
	mkdir -p "$(dirname "$debug_keystore")"
	if [[ ! -f "$debug_keystore" ]]; then
		"$keytool" -genkeypair -noprompt \
			-keystore "$debug_keystore" \
			-storetype PKCS12 \
			-storepass android \
			-keypass android \
			-alias androiddebugkey \
			-dname "CN=Android Debug,O=Android,C=US" \
			-keyalg RSA -keysize 2048 -validity 10000
	fi
	final_apk="$repo_root/dist/silk-debug.apk"
	run_apksigner "$apksigner" sign \
		--ks "$debug_keystore" --ks-key-alias androiddebugkey \
		--ks-pass pass:android --key-pass pass:android \
		--out "$final_apk" "$aligned_apk"
else
	final_apk="$repo_root/dist/silk-release.apk"
	run_apksigner "$apksigner" sign \
		--ks "$release_keystore" --ks-key-alias "$SILK_RELEASE_KEY_ALIAS" \
		--ks-pass env:SILK_RELEASE_STORE_PASSWORD \
		--key-pass env:SILK_RELEASE_KEY_PASSWORD \
		--out "$final_apk" "$aligned_apk"
fi

BUILD_PHASE="APK signature, alignment, payload and ELF verification"
echo "[android-build] phase=$BUILD_PHASE"
"$zipalign" -c -P 16 -v 4 "$final_apk"
run_apksigner "$apksigner" verify --verbose --print-certs "$final_apk"
unzip -Z1 "$final_apk" | grep -Fx "lib/$android_abi/libsilk_android.so" >/dev/null
for asset_entry in "${asset_entries[@]}"; do
	unzip -Z1 "$final_apk" | grep -Fx -- "$asset_entry" >/dev/null || {
		echo "Packaged APK is missing asset: $asset_entry" >&2
		exit 1
	}
done
"$readelf" -d "$native_library" > "$package_root/native-dynamic-section.txt"

BUILD_PHASE="complete"
echo "[android-build] $mode APK: $final_apk"
echo "[android-build] applicationId=$android_application_id; ABI=$android_abi; minSdk/targetSdk=$android_min_sdk/$android_target_sdk"
echo "[android-build] Packaged runtime assets: ${#asset_entries[@]}"
echo "[android-build] APK signature, ZIP alignment, native library/assets presence and ELF dynamic section checks passed."
