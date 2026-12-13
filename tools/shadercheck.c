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

int main(void)
{
	static const ShaderCase tests[] = {{L"shaders\\solid.hlsl", "VSMain", "vs_5_0"},
									   {L"shaders\\solid.hlsl", "PSMain", "ps_5_0"},
									   {L"shaders\\stocking.hlsl", "VSMain", "vs_5_0"},
									   {L"shaders\\stocking.hlsl", "PSMain", "ps_5_0"},
									   {L"shaders\\cloth_cs.hlsl", "CSMain", "cs_5_0"},
									   {L"shaders\\skirt.hlsl", "SkirtVSMain", "vs_5_0"},
									   {L"shaders\\skirt.hlsl", "SkirtPSMain", "ps_5_0"},
									   {L"shaders\\skirt.hlsl", "PileVSMain", "vs_5_0"},
									   {L"shaders\\skirt.hlsl", "HemPSMain", "ps_5_0"},
									   {L"shaders\\skirt.hlsl", "WaistbandPSMain", "ps_5_0"},
									   {L"shaders\\skirt.hlsl", "PilePSMain", "ps_5_0"}};
	size_t i;
	for (i = 0u; i < sizeof(tests) / sizeof(tests[0]); ++i)
		if (!compile_one(&tests[i]))
			return 1;
	return 0;
}