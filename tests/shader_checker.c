#ifndef COBJMACROS
#define COBJMACROS
#endif

#include <windows.h>
#include <d3dcompiler.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SILK_SHADER_CHECKER_COMPILE_FLAGS \
	(D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3)

static void silk_shader_checker_report_win32_failure(const char *operation, DWORD error_code)
{
	fprintf(stderr,
			"[shader_checker] %s failed (Win32=%lu / 0x%08lx).\n",
			operation,
			(unsigned long)error_code,
			(unsigned long)error_code);
}

static void silk_shader_checker_report_hresult(const char *operation, HRESULT hresult)
{
	fprintf(stderr,
			"[shader_checker] %s failed (HRESULT=0x%08lx).\n",
			operation,
			(unsigned long)hresult);
}

static char *silk_shader_checker_get_absolute_path(const char *path, const char *operation)
{
	DWORD required_size;
	DWORD written_size;
	char *absolute_path;

	if (path == NULL || path[0] == '\0')
	{
		fprintf(stderr, "[shader_checker] %s received an empty path.\n", operation);
		return NULL;
	}

	required_size = GetFullPathNameA(path, 0u, NULL, NULL);
	if (required_size == 0u)
	{
		silk_shader_checker_report_win32_failure(operation, GetLastError());
		return NULL;
	}

	absolute_path = (char *)malloc((size_t)required_size);
	if (absolute_path == NULL)
	{
		fprintf(stderr, "[shader_checker] Cannot allocate %lu bytes for %s.\n",
				(unsigned long)required_size,
				operation);
		return NULL;
	}

	written_size = GetFullPathNameA(path, required_size, absolute_path, NULL);
	if (written_size == 0u || written_size >= required_size)
	{
		DWORD error_code = written_size == 0u ? GetLastError() : ERROR_INSUFFICIENT_BUFFER;
		free(absolute_path);
		silk_shader_checker_report_win32_failure(operation, error_code);
		return NULL;
	}

	return absolute_path;
}

static int silk_shader_checker_read_source(
	const char *source_path,
	char **source_data,
	SIZE_T *source_size)
{
	HANDLE file_handle = INVALID_HANDLE_VALUE;
	LARGE_INTEGER file_size;
	char *data = NULL;
	SIZE_T bytes_remaining;
	SIZE_T bytes_read_total = 0u;
	int success = 0;

	if (source_path == NULL || source_data == NULL || source_size == NULL)
	{
		fprintf(stderr, "[shader_checker] Invalid source-read arguments.\n");
		return 0;
	}

	*source_data = NULL;
	*source_size = 0u;

	file_handle = CreateFileA(
		source_path,
		GENERIC_READ,
		FILE_SHARE_READ,
		NULL,
		OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL,
		NULL);
	if (file_handle == INVALID_HANDLE_VALUE)
	{
		silk_shader_checker_report_win32_failure("CreateFileA(HLSL source)", GetLastError());
		goto cleanup;
	}

	if (!GetFileSizeEx(file_handle, &file_size))
	{
		silk_shader_checker_report_win32_failure("GetFileSizeEx(HLSL source)", GetLastError());
		goto cleanup;
	}

	if (file_size.QuadPart <= 0 ||
		(ULONGLONG)file_size.QuadPart > (ULONGLONG)(SIZE_MAX - 1u))
	{
		fprintf(stderr, "[shader_checker] HLSL source size is empty or exceeds SIZE_MAX.\n");
		goto cleanup;
	}

	*source_size = (SIZE_T)file_size.QuadPart;
	data = (char *)malloc((size_t)*source_size + 1u);
	if (data == NULL)
	{
		fprintf(stderr, "[shader_checker] Cannot allocate %llu bytes for HLSL source.\n",
				(unsigned long long)*source_size + 1ull);
		*source_size = 0u;
		goto cleanup;
	}

	bytes_remaining = *source_size;
	while (bytes_remaining > 0u)
	{
		DWORD requested_size = bytes_remaining > (SIZE_T)MAXDWORD
			? MAXDWORD
			: (DWORD)bytes_remaining;
		DWORD bytes_read = 0u;

		if (!ReadFile(
				file_handle,
				data + bytes_read_total,
				requested_size,
				&bytes_read,
				NULL))
		{
			silk_shader_checker_report_win32_failure("ReadFile(HLSL source)", GetLastError());
			goto cleanup;
		}

		if (bytes_read == 0u)
		{
			silk_shader_checker_report_win32_failure("ReadFile(HLSL source)", ERROR_HANDLE_EOF);
			goto cleanup;
		}

		bytes_read_total += (SIZE_T)bytes_read;
		bytes_remaining -= (SIZE_T)bytes_read;
	}

	data[*source_size] = '\0';
	*source_data = data;
	data = NULL;
	success = 1;

cleanup:
	if (file_handle != INVALID_HANDLE_VALUE && !CloseHandle(file_handle) && success)
	{
		silk_shader_checker_report_win32_failure("CloseHandle(HLSL source)", GetLastError());
		success = 0;
	}
	if (!success)
	{
		free(data);
		free(*source_data);
		*source_data = NULL;
		*source_size = 0u;
	}
	return success;
}

static int silk_shader_checker_is_supported_profile(const char *target_profile)
{
	return target_profile != NULL &&
		(strcmp(target_profile, "vs_5_0") == 0 ||
		 strcmp(target_profile, "ps_5_0") == 0 ||
		 strcmp(target_profile, "cs_5_0") == 0);
}

static void silk_shader_checker_print_diagnostics(ID3DBlob *error_blob)
{
	SIZE_T diagnostic_size;
	const void *diagnostic_data;

	if (error_blob == NULL)
		return;

	diagnostic_size = ID3D10Blob_GetBufferSize(error_blob);
	diagnostic_data = ID3D10Blob_GetBufferPointer(error_blob);
	if (diagnostic_size == 0u || diagnostic_data == NULL)
		return;

	fputs("[shader_checker] D3DCompile diagnostics:\n", stderr);
	(void)fwrite(diagnostic_data, 1u, (size_t)diagnostic_size, stderr);
	if (((const char *)diagnostic_data)[diagnostic_size - 1u] != '\n')
		fputc('\n', stderr);
}

static int silk_shader_checker_write_blob(
	const char *output_path,
	ID3DBlob *shader_blob)
{
	char *temporary_path = NULL;
	HANDLE file_handle = INVALID_HANDLE_VALUE;
	const BYTE *bytecode_data;
	SIZE_T bytecode_size;
	SIZE_T bytes_written_total = 0u;
	size_t temporary_path_capacity;
	int temporary_path_length;
	int success = 0;
	int temporary_created = 0;
	DWORD error_code = ERROR_SUCCESS;

	if (output_path == NULL || shader_blob == NULL)
	{
		fprintf(stderr, "[shader_checker] Invalid CSO write arguments.\n");
		return 0;
	}

	bytecode_size = ID3D10Blob_GetBufferSize(shader_blob);
	bytecode_data = (const BYTE *)ID3D10Blob_GetBufferPointer(shader_blob);
	if (bytecode_size == 0u || bytecode_data == NULL)
	{
		fprintf(stderr, "[shader_checker] D3DCompile returned an empty bytecode blob.\n");
		return 0;
	}

	temporary_path_capacity = strlen(output_path);
	if (temporary_path_capacity > SIZE_MAX - sizeof(".tmp"))
	{
		fprintf(stderr, "[shader_checker] Output path is too long.\n");
		return 0;
	}
	temporary_path_capacity += sizeof(".tmp");

	temporary_path = (char *)malloc(temporary_path_capacity);
	if (temporary_path == NULL)
	{
		fprintf(stderr, "[shader_checker] Cannot allocate temporary output path.\n");
		return 0;
	}

	temporary_path_length = snprintf(temporary_path, temporary_path_capacity, "%s.tmp", output_path);
	if (temporary_path_length < 0 || (size_t)temporary_path_length >= temporary_path_capacity)
	{
		fprintf(stderr, "[shader_checker] Cannot format temporary output path.\n");
		goto cleanup;
	}

	file_handle = CreateFileA(
		temporary_path,
		GENERIC_WRITE,
		0u,
		NULL,
		CREATE_ALWAYS,
		FILE_ATTRIBUTE_NORMAL,
		NULL);
	if (file_handle == INVALID_HANDLE_VALUE)
	{
		error_code = GetLastError();
		goto cleanup;
	}
	temporary_created = 1;

	while (bytes_written_total < bytecode_size)
	{
		SIZE_T bytes_remaining = bytecode_size - bytes_written_total;
		DWORD requested_size = bytes_remaining > (SIZE_T)MAXDWORD
			? MAXDWORD
			: (DWORD)bytes_remaining;
		DWORD bytes_written = 0u;

		if (!WriteFile(
				file_handle,
				bytecode_data + bytes_written_total,
				requested_size,
				&bytes_written,
				NULL))
		{
			error_code = GetLastError();
			goto cleanup;
		}

		if (bytes_written == 0u)
		{
			error_code = ERROR_WRITE_FAULT;
			goto cleanup;
		}

		bytes_written_total += (SIZE_T)bytes_written;
	}

	if (!FlushFileBuffers(file_handle))
	{
		error_code = GetLastError();
		goto cleanup;
	}

	if (!CloseHandle(file_handle))
	{
		error_code = GetLastError();
		goto cleanup;
	}
	file_handle = INVALID_HANDLE_VALUE;

	if (!MoveFileExA(
			temporary_path,
			output_path,
			MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		error_code = GetLastError();
		goto cleanup;
	}

	success = 1;

cleanup:
	if (file_handle != INVALID_HANDLE_VALUE)
		CloseHandle(file_handle);
	if (!success)
	{
		if (error_code != ERROR_SUCCESS)
			silk_shader_checker_report_win32_failure("Write/replace CSO output", error_code);
		if (temporary_created)
			DeleteFileA(temporary_path);
	}
	free(temporary_path);
	return success;
}

int main(int argument_count, char **arguments)
{
	char *source_path = NULL;
	char *output_path = NULL;
	char *source_data = NULL;
	SIZE_T source_size = 0u;
	ID3DBlob *shader_blob = NULL;
	ID3DBlob *error_blob = NULL;
	HRESULT hresult;
	UINT compile_flags = SILK_SHADER_CHECKER_COMPILE_FLAGS;
	int exit_code = 1;

	if (argument_count != 5)
	{
		fprintf(stderr,
				"Usage: %s <source.hlsl> <entrypoint> <vs_5_0|ps_5_0|cs_5_0> <output.cso>\n",
				arguments[0]);
		return 2;
	}

	if (!silk_shader_checker_is_supported_profile(arguments[3]))
	{
		fprintf(stderr,
				"[shader_checker] Unsupported shader profile '%s'; this build accepts only SM5.0 VS/PS/CS profiles.\n",
				arguments[3]);
		return 2;
	}

	source_path = silk_shader_checker_get_absolute_path(arguments[1], "Resolve HLSL source path");
	if (source_path == NULL)
		goto cleanup;

	output_path = silk_shader_checker_get_absolute_path(arguments[4], "Resolve CSO output path");
	if (output_path == NULL)
		goto cleanup;

	if (!silk_shader_checker_read_source(source_path, &source_data, &source_size))
		goto cleanup;

	hresult = D3DCompile(
		source_data,
		source_size,
		source_path,
		NULL,
		D3D_COMPILE_STANDARD_FILE_INCLUDE,
		arguments[2],
		arguments[3],
		compile_flags,
		0u,
		&shader_blob,
		&error_blob);

	silk_shader_checker_print_diagnostics(error_blob);
	if (FAILED(hresult))
	{
		silk_shader_checker_report_hresult("D3DCompile", hresult);
		exit_code = 3;
		goto cleanup;
	}

	if (shader_blob == NULL || ID3D10Blob_GetBufferSize(shader_blob) == 0u)
	{
		fprintf(stderr, "[shader_checker] D3DCompile succeeded without a non-empty CSO blob.\n");
		exit_code = 3;
		goto cleanup;
	}

	if (!silk_shader_checker_write_blob(output_path, shader_blob))
	{
		exit_code = 4;
		goto cleanup;
	}

	fprintf(stdout,
			"[shader_checker] compiled %s (%s) -> %s; flags=0x%08lx; bytes=%llu\n",
			arguments[2],
			arguments[3],
			output_path,
			(unsigned long)compile_flags,
			(unsigned long long)ID3D10Blob_GetBufferSize(shader_blob));
	exit_code = 0;

cleanup:
	if (error_blob != NULL)
		ID3D10Blob_Release(error_blob);
	if (shader_blob != NULL)
		ID3D10Blob_Release(shader_blob);
	free(source_data);
	free(output_path);
	free(source_path);
	return exit_code;
}
