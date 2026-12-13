#define COBJMACROS
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

typedef struct ShaderCase
{
	const wchar_t *file;
	const char *entry;
	const char *target;
} ShaderCase;


static int validate_skirt_input_layout(const ShaderCase *test, ID3DBlob *bytecode)
{
	static const char *semantics[4] = {"POSITION", "NORMAL", "TEXCOORD", "TEXCOORD"};
	static const DXGI_FORMAT formats[4] = {
		DXGI_FORMAT_R32G32B32_FLOAT,
		DXGI_FORMAT_R32G32B32_FLOAT,
		DXGI_FORMAT_R32G32_FLOAT,
		DXGI_FORMAT_R32_FLOAT};
	static const UINT semantic_indices[4] = {0u, 0u, 0u, 1u};
	static const UINT offsets[4] = {0u, 12u, 24u, 32u};
	D3D11_INPUT_ELEMENT_DESC elements[4];
	D3D_FEATURE_LEVEL feature_level = D3D_FEATURE_LEVEL_9_1;
	ID3D11Device *device = NULL;
	ID3D11DeviceContext *context = NULL;
	ID3D11InputLayout *layout = NULL;
	HRESULT hr;
	unsigned i;

	memset(elements, 0, sizeof(elements));
	for (i = 0u; i < 4u; ++i)
	{
		elements[i].SemanticName = semantics[i];
		elements[i].SemanticIndex = semantic_indices[i];
		elements[i].Format = formats[i];
		elements[i].AlignedByteOffset = offsets[i];
		elements[i].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	}

	hr = D3D11CreateDevice(NULL,
						   D3D_DRIVER_TYPE_WARP,
						   NULL,
						   0u,
						   NULL,
						   0u,
						   D3D11_SDK_VERSION,
						   &device,
						   &feature_level,
						   &context);
	if (FAILED(hr))
	{
		fprintf(stderr, "WARP device creation failed for %s (0x%08lx)\n", test->entry, (unsigned long)hr);
		return 0;
	}

	hr = ID3D11Device_CreateInputLayout(device,
										elements,
										3u,
										bytecode->lpVtbl->GetBufferPointer(bytecode),
										bytecode->lpVtbl->GetBufferSize(bytecode),
										&layout);
	if (SUCCEEDED(hr))
	{
		printf("Input layout baseline accepted: %s / 3 elements\\n", test->entry);
		layout->lpVtbl->Release(layout);
		layout = NULL;
	}
	else
		fprintf(stderr, "Input layout baseline rejected: %s (0x%08lx)\\n", test->entry, (unsigned long)hr);

	hr = ID3D11Device_CreateInputLayout(device,
										elements,
										4u,
										bytecode->lpVtbl->GetBufferPointer(bytecode),
										bytecode->lpVtbl->GetBufferSize(bytecode),
										&layout);
	if (FAILED(hr))
		fprintf(stderr, "Input layout validation failed: %s (0x%08lx)\n", test->entry, (unsigned long)hr);
	else
		printf("Input layout OK: %s / WARP / 4 elements\n", test->entry);

	if (layout != NULL)
		layout->lpVtbl->Release(layout);
	if (context != NULL)
		context->lpVtbl->Release(context);
	if (device != NULL)
		device->lpVtbl->Release(device);
	return SUCCEEDED(hr);
}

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
	if (wcscmp(test->file, L"skirt.hlsl") == 0 &&
		(strcmp(test->entry, "SkirtVSMain") == 0 || strcmp(test->entry, "PileVSMain") == 0) &&
		!validate_skirt_input_layout(test, code))
	{
		code->lpVtbl->Release(code);
		if (errors != NULL)
			errors->lpVtbl->Release(errors);
		return 0;
	}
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
