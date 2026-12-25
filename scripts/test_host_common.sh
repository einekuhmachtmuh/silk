#!/usr/bin/env bash

# Shared compiler and sanitizer-runtime setup for POSIX host regression tests.
SILK_TEST_COMPILER=
SILK_TEST_SANITIZER_FLAGS=()

silk_test_configure_compiler()
{
	local requested_compiler=
	local resolved_compiler=
	local compiler_version=
	local host_os=
	local clang64_prefix=
	local target_triple=
	local asan_import_library=
	local asan_thunk_library=
	local ubsan_runtime_library=
	local is_msys2=0

	host_os="$(uname -s)"
	clang64_prefix="${SILK_CLANG64_PREFIX:-/clang64}"
	case "$host_os" in
		MSYS*|MINGW*|CYGWIN*)
			is_msys2=1
			[[ "${MSYSTEM:-}" == "CLANG64" ]] || {
				echo "MSYS2 host tests require the CLANG64 shell (MSYSTEM=CLANG64)." >&2
				return 2
			}
			export PATH="$clang64_prefix/bin:$PATH"
			;;
	esac

	case "${SILK_TEST_SANITIZERS:-0}" in
		0) ;;
		1) ;;
		*)
			echo "SILK_TEST_SANITIZERS must be 0 or 1." >&2
			return 2
			;;
	esac

	if [[ "${SILK_TEST_SANITIZERS:-0}" == "1" ]]; then
		requested_compiler="${SILK_SANITIZER_CC:-}"

		if [[ -z "$requested_compiler" ]]; then
			case "$host_os" in
				MSYS*|MINGW*|CYGWIN*)
					if [[ -x "$clang64_prefix/bin/clang.exe" ]]; then
						requested_compiler="$clang64_prefix/bin/clang.exe"
					elif [[ -x "$clang64_prefix/bin/clang" ]]; then
						requested_compiler="$clang64_prefix/bin/clang"
					fi
					;;
			esac
		fi

		if [[ -z "$requested_compiler" && -n "${CC:-}" ]]; then
			if command -v "$CC" >/dev/null 2>&1 &&
				"$CC" --version 2>&1 | grep -qi 'clang'; then
				requested_compiler="$CC"
			fi
		fi

		if [[ -z "$requested_compiler" ]] && command -v clang >/dev/null 2>&1; then
			requested_compiler=clang
		fi
		if [[ -z "$requested_compiler" ]]; then
			echo "Clang is required for SILK_TEST_SANITIZERS=1." >&2
			echo "Install the MSYS2 CLANG64 package with: pacman -S mingw-w64-clang-x86_64-clang" >&2
			echo "The Clang package depends on its matching compiler-rt runtime package." >&2
			echo "Set SILK_SANITIZER_CC to an explicit Clang executable path to override discovery." >&2
			return 2
		fi
	else
		if [[ "$is_msys2" -eq 1 ]]; then
			requested_compiler="${CC:-$clang64_prefix/bin/clang.exe}"
		else
			requested_compiler="${CC:-cc}"
		fi
	fi

	if [[ "$requested_compiler" == */* ]]; then
		if [[ ! -x "$requested_compiler" ]]; then
			echo "C compiler is not executable: $requested_compiler" >&2
			return 2
		fi
		resolved_compiler="$requested_compiler"
	else
		resolved_compiler="$(command -v "$requested_compiler" || true)"
		if [[ -z "$resolved_compiler" ]]; then
			echo "C compiler not found: $requested_compiler" >&2
			return 2
		fi
	fi

	SILK_TEST_SANITIZER_FLAGS=()
	if [[ "$is_msys2" -eq 1 ]]; then
		compiler_version="$("$resolved_compiler" --version 2>&1)" || {
			echo "Unable to query CLANG64 compiler version: $resolved_compiler" >&2
			return 2
		}
		target_triple="$("$resolved_compiler" -dumpmachine 2>/dev/null || true)"
		if ! grep -qi clang <<< "$compiler_version" || [[ "$target_triple" != "x86_64-w64-windows-gnu" ]]; then
			echo "MSYS2 host tests require the x86_64 CLANG64 Clang compiler; selected=$resolved_compiler target=${target_triple:-unavailable}." >&2
			return 2
		fi
	fi
	if [[ "${SILK_TEST_SANITIZERS:-0}" == "1" ]]; then
		compiler_version="$("$resolved_compiler" --version 2>&1)" || {
			echo "Unable to query Clang version: $resolved_compiler" >&2
			return 2
		}
		if ! grep -qi 'clang' <<< "$compiler_version"; then
			echo "SILK_TEST_SANITIZERS=1 requires Clang; selected compiler is not Clang: $resolved_compiler" >&2
			echo "Use SILK_SANITIZER_CC=/path/to/clang to select the MSYS2 CLANG64 compiler." >&2
			return 2
		fi

		case "$host_os" in
			MSYS*|MINGW*|CYGWIN*)
				export PATH="$clang64_prefix/bin:$PATH"

				target_triple="$("$resolved_compiler" -dumpmachine 2>/dev/null || true)"
				if [[ "$target_triple" != "x86_64-w64-windows-gnu" ]]; then
					echo "MSYS2 sanitizer tests require the x86_64 CLANG64 MinGW target." >&2
					echo "Selected Clang target: ${target_triple:-unavailable}" >&2
					echo "Expected package: mingw-w64-clang-x86_64-clang." >&2
					return 2
				fi

				asan_import_library="$("$resolved_compiler" -print-file-name=libclang_rt.asan_dynamic-x86_64.dll.a 2>/dev/null)"
				asan_thunk_library="$("$resolved_compiler" -print-file-name=libclang_rt.asan_dynamic_runtime_thunk-x86_64.a 2>/dev/null)"
				ubsan_runtime_library="$("$resolved_compiler" -print-file-name=libclang_rt.ubsan_standalone-x86_64.a 2>/dev/null)"
				if [[ ! -f "$asan_import_library" ]]; then
					echo "Clang AddressSanitizer import library is missing: $asan_import_library" >&2
					echo "Install/update mingw-w64-clang-x86_64-compiler-rt in the CLANG64 repository." >&2
					return 2
				fi
				if [[ ! -f "$asan_thunk_library" ]]; then
					echo "Clang AddressSanitizer runtime thunk is missing: $asan_thunk_library" >&2
					echo "Install/update mingw-w64-clang-x86_64-compiler-rt in the CLANG64 repository." >&2
					return 2
				fi
				if [[ ! -f "$ubsan_runtime_library" ]]; then
					echo "Clang UndefinedBehaviorSanitizer runtime is missing: $ubsan_runtime_library" >&2
					echo "Install/update mingw-w64-clang-x86_64-compiler-rt in the CLANG64 repository." >&2
					return 2
				fi
				if [[ ! -f "$clang64_prefix/bin/libclang_rt.asan_dynamic-x86_64.dll" ]]; then
					echo "AddressSanitizer runtime DLL is missing: $clang64_prefix/bin/libclang_rt.asan_dynamic-x86_64.dll" >&2
					echo "Install/update mingw-w64-clang-x86_64-compiler-rt in the CLANG64 repository." >&2
					return 2
				fi
				;;
		esac

		SILK_TEST_SANITIZER_FLAGS=(
			-g
			-O1
			-fsanitize=address,undefined
			-fno-sanitize-recover=all
			-fno-omit-frame-pointer
		)
		echo "[host-test] Sanitizers=AddressSanitizer,UndefinedBehaviorSanitizer (Clang compiler-rt)"
	else
		echo "[host-test] Sanitizers=disabled"
	fi

	SILK_TEST_COMPILER="$resolved_compiler"
	echo "[host-test] Compiler=$SILK_TEST_COMPILER"
}
