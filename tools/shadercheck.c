#define COBJMACROS
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <stdint.h>
#include <stdlib.h>
#include "renderer.h"

typedef struct SilkShaderCase
{
	const wchar_t *file;
	const char *entry;
	const char *target;
} SilkShaderCase;

static int silk_shadercheck_validate_skirt_input_layout(const SilkShaderCase *test, ID3DBlob *bytecode)
{
	static const char *semantics[3] = {"POSITION", "NORMAL", "TEXCOORD"};
	static const DXGI_FORMAT formats[3] = {
		DXGI_FORMAT_R32G32B32_FLOAT, DXGI_FORMAT_R32G32B32_FLOAT, DXGI_FORMAT_R32G32_FLOAT};
	static const UINT offsets[3] = {0u, 12u, 24u};
	D3D11_INPUT_ELEMENT_DESC elements[3];
	D3D_FEATURE_LEVEL feature_level;
	ID3D11Device *device = NULL;
	ID3D11DeviceContext *context = NULL;
	ID3D11InputLayout *layout = NULL;
	HRESULT hr;
	unsigned i;

	memset(elements, 0, sizeof(elements));
	for (i = 0u; i < 3u; ++i)
	{
		elements[i].SemanticName = semantics[i];
		elements[i].Format = formats[i];
		elements[i].AlignedByteOffset = offsets[i];
		elements[i].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	}

	hr = D3D11CreateDevice(
		NULL, D3D_DRIVER_TYPE_WARP, NULL, 0u, NULL, 0u, D3D11_SDK_VERSION, &device, &feature_level, &context);
	if (FAILED(hr))
	{
		fprintf(stderr, "WARP device creation failed for %s (0x%08lx)\n", test->entry, (unsigned long)hr);
		if (context != NULL)
			context->lpVtbl->Release(context);
		if (device != NULL)
			device->lpVtbl->Release(device);
		return 0;
	}

	hr = ID3D11Device_CreateInputLayout(device,
										elements,
										3u,
										bytecode->lpVtbl->GetBufferPointer(bytecode),
										bytecode->lpVtbl->GetBufferSize(bytecode),
										&layout);
	if (FAILED(hr))
		fprintf(stderr, "Input layout validation failed: %s (0x%08lx)\n", test->entry, (unsigned long)hr);
	else
		printf("Input layout OK: %s / WARP / 3 elements\n", test->entry);

	if (layout != NULL)
		layout->lpVtbl->Release(layout);
	if (context != NULL)
		context->lpVtbl->Release(context);
	if (device != NULL)
		device->lpVtbl->Release(device);
	return SUCCEEDED(hr);
}

static int silk_shadercheck_compile_shader_case(const SilkShaderCase *test)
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
	if ((strcmp(test->entry, "skirt_vs_main") == 0 || strcmp(test->entry, "skirt_pile_vs_main") == 0) &&
		!silk_shadercheck_validate_skirt_input_layout(test, code))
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

static int silk_shadercheck_resolve_shader_directory(wchar_t directory[MAX_PATH])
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

	if (swprintf(candidate, MAX_PATH, L"%ls\\shader", executable) < 0)
		return 0;
	resolved = GetFullPathNameW(candidate, MAX_PATH, directory, NULL);
	return resolved > 0u && resolved < MAX_PATH;
}

int main(void)
{
	static const SilkShaderCase tests[] = {{L"solid.hlsl", "solid_vs_main", "vs_5_0"},
										   {L"solid.hlsl", "solid_ps_main", "ps_5_0"},
										   {L"stocking.hlsl", "stocking_vs_main", "vs_5_0"},
										   {L"stocking.hlsl", "stocking_ps_main", "ps_5_0"},
										   {L"cloth_cs.hlsl", "cloth_cs_main", "cs_5_0"},
										   {L"skirt.hlsl", "skirt_vs_main", "vs_5_0"},
										   {L"skirt.hlsl", "skirt_ps_main", "ps_5_0"},
										   {L"skirt.hlsl", "skirt_pile_vs_main", "vs_5_0"},
										   {L"skirt.hlsl", "skirt_hem_ps_main", "ps_5_0"},
										   {L"skirt.hlsl", "skirt_waistband_ps_main", "ps_5_0"},
										   {L"skirt.hlsl", "skirt_pile_ps_main", "ps_5_0"}};
	wchar_t directory[MAX_PATH];
	wchar_t path[MAX_PATH];
	SilkShaderCase test;
	size_t i;

	if (!silk_shadercheck_resolve_shader_directory(directory))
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
		if (!silk_shadercheck_compile_shader_case(&test))
			return 1;
	}
	return 0;
}
