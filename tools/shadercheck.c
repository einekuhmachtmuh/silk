#define COBJMACROS
#include <windows.h>
#include <d3dcompiler.h>
#include <stdio.h>
#include <wchar.h>

typedef struct ShaderCase
{
	const wchar_t *file;
	const char *entry;
	const char *target;
} ShaderCase;

static int compile_one(const ShaderCase *test)
{
	ID3DBlob *code = NULL;
	ID3DBlob *errors = NULL;
	HRESULT hr = D3DCompileFromFile(test->file,
									NULL,
									D3D_COMPILE_STANDARD_FILE_INCLUDE,
									test->entry,
									test->target,
									D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3,
									0u,
									&code,
									&errors);
	if (FAILED(hr))
	{
		fprintf(stderr,
				"HLSL compile failed: %ls / %s / %s (0x%08lx)\n",
				test->file,
				test->entry,
				test->target,
				(unsigned long)hr);
		if (errors != NULL)
			fwrite(errors->lpVtbl->GetBufferPointer(errors), 1u, errors->lpVtbl->GetBufferSize(errors), stderr);
		if (errors != NULL)
			errors->lpVtbl->Release(errors);
		if (code != NULL)
			code->lpVtbl->Release(code);
		return 0;
	}
	printf("HLSL OK: %ls / %s / %s (%zu bytes)\n",
		   test->file,
		   test->entry,
		   test->target,
		   code->lpVtbl->GetBufferSize(code));
	code->lpVtbl->Release(code);
	if (errors != NULL)
		errors->lpVtbl->Release(errors);
	return 1;
}

static int shader_directory_from_executable(wchar_t directory[MAX_PATH])
{
	wchar_t executable[MAX_PATH];
	wchar_t candidate[MAX_PATH];
	wchar_t *separator;
	DWORD length = GetModuleFileNameW(NULL, executable, MAX_PATH);
	DWORD resolved;

	if (length == 0u || length >= MAX_PATH)
		return 0;

	separator = wcsrchr(executable, L'\\');
	if (separator == NULL)
		separator = wcsrchr(executable, L'/');
	if (separator == NULL)
		return 0;
	*separator = 0;

	if (swprintf(candidate, MAX_PATH, L"%ls\\..\\shaders", executable) < 0)
		return 0;
	resolved = GetFullPathNameW(candidate, MAX_PATH, directory, NULL);
	return resolved > 0u && resolved < MAX_PATH;
}

int main(void)
{
	static const ShaderCase tests[] = {{L"solid.hlsl", "VSMain", "vs_5_0"},
									   {L"solid.hlsl", "PSMain", "ps_5_0"},
									   {L"stocking.hlsl", "VSMain", "vs_5_0"},
									   {L"stocking.hlsl", "PSMain", "ps_5_0"},
									   {L"cloth_cs.hlsl", "CSMain", "cs_5_0"},
									   {L"skirt.hlsl", "SkirtVSMain", "vs_5_0"},
									   {L"skirt.hlsl", "SkirtPSMain", "ps_5_0"},
									   {L"skirt.hlsl", "PileVSMain", "vs_5_0"},
									   {L"skirt.hlsl", "HemPSMain", "ps_5_0"},
									   {L"skirt.hlsl", "WaistbandPSMain", "ps_5_0"},
									   {L"skirt.hlsl", "PilePSMain", "ps_5_0"}};
	wchar_t directory[MAX_PATH];
	wchar_t path[MAX_PATH];
	ShaderCase test;
	size_t i;

	if (!shader_directory_from_executable(directory))
	{
		fprintf(stderr, "Unable to resolve the source shader directory relative to shadercheck.exe.\n");
		return 1;
	}

	if (GetFileAttributesW(directory) == INVALID_FILE_ATTRIBUTES)
	{
		fwprintf(stderr, L"Shader source directory not found: %ls\n", directory);
		return 1;
	}

	for (i = 0u; i < sizeof(tests) / sizeof(tests[0]); ++i)
	{
		if (swprintf(path, MAX_PATH, L"%ls\\%ls", directory, tests[i].file) < 0)
		{
			fprintf(stderr, "Shader path exceeds MAX_PATH.\n");
			return 1;
		}
		test = tests[i];
		test.file = path;
		if (!compile_one(&test))
			return 1;
	}
	return 0;
}
