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

static float silk_shadercheck_abs(float value)
{
	return value < 0.0f ? -value : value;
}

static float silk_shadercheck_clamp(float value, float lower, float upper)
{
	return value < lower ? lower : (value > upper ? upper : value);
}

static int silk_shadercheck_validate_cloth_face_pass(ID3DBlob *bytecode)
{
	enum
	{
		SILK_SHADERCHECK_GRID_U = 8,
		SILK_SHADERCHECK_GRID_V = 16,
		SILK_SHADERCHECK_GRID_STRIDE = (SILK_SHADERCHECK_GRID_U + 1) * (SILK_SHADERCHECK_GRID_V + 1),
		SILK_SHADERCHECK_PARTICLE_COUNT = 2 * SILK_SHADERCHECK_GRID_STRIDE,
		SILK_SHADERCHECK_COLLIDER_COUNT = 2 * 257
	};
	const uint32_t face_a = 8u * (SILK_SHADERCHECK_GRID_U + 1u) + 4u;
	const uint32_t face_b = face_a + 1u;
	const uint32_t face_c = face_a + SILK_SHADERCHECK_GRID_U + 1u;
	const uint32_t face_d = face_c + 1u;
	const uint32_t triangle_a = 6u * (SILK_SHADERCHECK_GRID_U + 1u) + 3u;
	const uint32_t triangle_b = triangle_a + 1u;
	const uint32_t triangle_c = triangle_a + SILK_SHADERCHECK_GRID_U + 1u;
	const uint32_t triangle_d = triangle_c + 1u;
	const float dt = 0.2f;
	SilkParticle *particles = NULL;
	SilkLegColliderRow *colliders = NULL;
	D3D_FEATURE_LEVEL feature_level;
	D3D11_BUFFER_DESC particle_desc, collider_desc, staging_desc, constant_desc;
	D3D11_SUBRESOURCE_DATA initial_data;
	D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc;
	D3D11_UNORDERED_ACCESS_VIEW_DESC uav_desc;
	D3D11_MAPPED_SUBRESOURCE mapped;
	SilkClothCB cloth_cb;
	ID3D11Device *device = NULL;
	ID3D11DeviceContext *context = NULL;
	ID3D11ComputeShader *shader = NULL;
	ID3D11Buffer *source_buffer = NULL;
	ID3D11Buffer *destination_buffer = NULL;
	ID3D11Buffer *collider_buffer = NULL;
	ID3D11Buffer *staging_buffer = NULL;
	ID3D11Buffer *constant_buffer = NULL;
	ID3D11ShaderResourceView *source_srv = NULL;
	ID3D11ShaderResourceView *collider_srv = NULL;
	ID3D11UnorderedAccessView *destination_uav = NULL;
	ID3D11ShaderResourceView *srvs[6] = {NULL, NULL, NULL, NULL, NULL, NULL};
	ID3D11ShaderResourceView *null_srvs[6] = {NULL, NULL, NULL, NULL, NULL, NULL};
	ID3D11UnorderedAccessView *null_uav = NULL;
	UINT initial_count = 0u;
	HRESULT hr = E_FAIL;
	const char *failure_stage = "cloth face-contact WARP setup";
	uint32_t i, k;
	int mapped_active = 0;
	int success = 0;

	particles = (SilkParticle *)calloc(SILK_SHADERCHECK_PARTICLE_COUNT, sizeof(*particles));
	colliders = (SilkLegColliderRow *)calloc(SILK_SHADERCHECK_COLLIDER_COUNT, sizeof(*colliders));
	if (particles == NULL || colliders == NULL)
	{
		fprintf(stderr, "Unable to allocate cloth face-contact WARP regression data.\n");
		goto cleanup;
	}

	for (i = 0u; i < SILK_SHADERCHECK_PARTICLE_COUNT; i++)
	{
		particles[i].position[0] = -2.0f;
		particles[i].position[1] = 2.0f;
		particles[i].position[2] = 2.0f;
		particles[i].position[3] = 1.0f;
	}
	particles[face_a].position[0] = -0.5f;
	particles[face_a].position[2] = 0.0f;
	particles[face_b].position[0] = 0.5f;
	particles[face_b].position[2] = 0.0f;
	particles[face_c].position[0] = -0.5f;
	particles[face_c].position[2] = 2.0f;
	particles[face_d].position[0] = 0.5f;
	particles[face_d].position[2] = 2.0f;
	particles[triangle_a].position[0] = 1.0f;
	particles[triangle_a].position[2] = 0.0f;
	particles[triangle_b].position[0] = -0.5f;
	particles[triangle_b].position[2] = 0.8660254f;
	particles[triangle_c].position[0] = 1.5f;
	particles[triangle_c].position[2] = 0.0f;
	particles[triangle_d].position[0] = -0.5f;
	particles[triangle_d].position[2] = -0.8660254f;
	for (i = 0u; i < SILK_SHADERCHECK_PARTICLE_COUNT; i++)
	{
		memcpy(particles[i].rest, particles[i].position, sizeof(particles[i].rest));
		particles[i].position[3] = 1.0f;
	}

	for (i = 0u; i < SILK_SHADERCHECK_COLLIDER_COUNT; i++)
	{
		colliders[i].center[2] = 1.2f;
		for (k = 0u; k < SILK_LEG_COLLIDER_RADIAL_SAMPLES; k++)
			colliders[i].radial[k] = 0.4f;
	}

	memset(&cloth_cb, 0, sizeof(cloth_cb));
	cloth_cb.dt = dt;
	cloth_cb.particle_count = SILK_SHADERCHECK_PARTICLE_COUNT;
	cloth_cb.grid_u = SILK_SHADERCHECK_GRID_U;
	cloth_cb.grid_v = SILK_SHADERCHECK_GRID_V;
	cloth_cb.grid_stride = SILK_SHADERCHECK_GRID_STRIDE;
	cloth_cb.drag_enabled = 1u;
	cloth_cb.drag_index = face_a;
	cloth_cb.drag_u = 0.5f;
	cloth_cb.drag_v = 0.5f;
	cloth_cb.drag_radius = 0.5f;

	failure_stage = "WARP device creation";
	hr = D3D11CreateDevice(
		NULL, D3D_DRIVER_TYPE_WARP, NULL, 0u, NULL, 0u, D3D11_SDK_VERSION, &device, &feature_level, &context);
	if (FAILED(hr))
		goto failure;

	failure_stage = "face-contact compute shader creation";
	hr = ID3D11Device_CreateComputeShader(
		device, bytecode->lpVtbl->GetBufferPointer(bytecode), bytecode->lpVtbl->GetBufferSize(bytecode), NULL, &shader);
	if (FAILED(hr))
		goto failure;

	memset(&particle_desc, 0, sizeof(particle_desc));
	memset(&initial_data, 0, sizeof(initial_data));
	particle_desc.ByteWidth = SILK_SHADERCHECK_PARTICLE_COUNT * (UINT)sizeof(*particles);
	particle_desc.Usage = D3D11_USAGE_DEFAULT;
	particle_desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	particle_desc.StructureByteStride = (UINT)sizeof(*particles);
	particle_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	initial_data.pSysMem = particles;
	failure_stage = "face-contact source particle buffer creation";
	hr = ID3D11Device_CreateBuffer(device, &particle_desc, &initial_data, &source_buffer);
	if (FAILED(hr))
		goto failure;

	particle_desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
	failure_stage = "face-contact destination particle buffer creation";
	hr = ID3D11Device_CreateBuffer(device, &particle_desc, &initial_data, &destination_buffer);
	if (FAILED(hr))
		goto failure;

	memset(&collider_desc, 0, sizeof(collider_desc));
	collider_desc.ByteWidth = SILK_SHADERCHECK_COLLIDER_COUNT * (UINT)sizeof(*colliders);
	collider_desc.Usage = D3D11_USAGE_DEFAULT;
	collider_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	collider_desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	collider_desc.StructureByteStride = (UINT)sizeof(*colliders);
	initial_data.pSysMem = colliders;
	failure_stage = "face-contact collider buffer creation";
	hr = ID3D11Device_CreateBuffer(device, &collider_desc, &initial_data, &collider_buffer);
	if (FAILED(hr))
		goto failure;

	memset(&srv_desc, 0, sizeof(srv_desc));
	srv_desc.Format = DXGI_FORMAT_UNKNOWN;
	srv_desc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
	srv_desc.Buffer.NumElements = SILK_SHADERCHECK_PARTICLE_COUNT;
	failure_stage = "face-contact source SRV creation";
	hr = ID3D11Device_CreateShaderResourceView(device, (ID3D11Resource *)source_buffer, &srv_desc, &source_srv);
	if (FAILED(hr))
		goto failure;

	srv_desc.Buffer.NumElements = SILK_SHADERCHECK_COLLIDER_COUNT;
	failure_stage = "face-contact collider SRV creation";
	hr = ID3D11Device_CreateShaderResourceView(device, (ID3D11Resource *)collider_buffer, &srv_desc, &collider_srv);
	if (FAILED(hr))
		goto failure;

	memset(&uav_desc, 0, sizeof(uav_desc));
	uav_desc.Format = DXGI_FORMAT_UNKNOWN;
	uav_desc.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
	uav_desc.Buffer.NumElements = SILK_SHADERCHECK_PARTICLE_COUNT;
	failure_stage = "face-contact destination UAV creation";
	hr = ID3D11Device_CreateUnorderedAccessView(
		device, (ID3D11Resource *)destination_buffer, &uav_desc, &destination_uav);
	if (FAILED(hr))
		goto failure;

	staging_desc = particle_desc;
	staging_desc.Usage = D3D11_USAGE_STAGING;
	staging_desc.BindFlags = 0u;
	staging_desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	staging_desc.MiscFlags = 0u;
	staging_desc.StructureByteStride = 0u;
	failure_stage = "face-contact staging buffer creation";
	hr = ID3D11Device_CreateBuffer(device, &staging_desc, NULL, &staging_buffer);
	if (FAILED(hr))
		goto failure;

	memset(&constant_desc, 0, sizeof(constant_desc));
	constant_desc.ByteWidth = (UINT)sizeof(cloth_cb);
	constant_desc.Usage = D3D11_USAGE_DEFAULT;
	constant_desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	initial_data.pSysMem = &cloth_cb;
	failure_stage = "face-contact constant buffer creation";
	hr = ID3D11Device_CreateBuffer(device, &constant_desc, &initial_data, &constant_buffer);
	if (FAILED(hr))
		goto failure;

	srvs[0] = source_srv;
	srvs[5] = collider_srv;
	ID3D11DeviceContext_CSSetShader(context, shader, NULL, 0u);
	ID3D11DeviceContext_CSSetConstantBuffers(context, 0u, 1u, &constant_buffer);
	ID3D11DeviceContext_CSSetShaderResources(context, 0u, 6u, srvs);
	ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0u, 1u, &destination_uav, &initial_count);
	ID3D11DeviceContext_Dispatch(context, 1u, 1u, 1u);
	ID3D11DeviceContext_CSSetShaderResources(context, 0u, 6u, null_srvs);
	ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0u, 1u, &null_uav, NULL);
	ID3D11DeviceContext_CSSetShader(context, NULL, NULL, 0u);
	ID3D11DeviceContext_CopyResource(context, (ID3D11Resource *)staging_buffer, (ID3D11Resource *)destination_buffer);

	failure_stage = "face-contact staging map";
	hr = ID3D11DeviceContext_Map(context, (ID3D11Resource *)staging_buffer, 0u, D3D11_MAP_READ, 0u, &mapped);
	if (FAILED(hr))
		goto failure;
	mapped_active = 1;

	{
		const SilkParticle *result = (const SilkParticle *)mapped.pData;
		const uint32_t face_ids[8] = {face_a, face_b, face_c, face_d, triangle_a, triangle_b, triangle_c, triangle_d};
		const uint32_t triangle_face_ids[3] = {triangle_a, triangle_b, triangle_d};
		int moved = 0;
		int triangle_moved = 0;

		for (i = 0u; i < 8u; i++)
		{
			const SilkParticle *particle = &result[face_ids[i]];
			const SilkParticle *before = &particles[face_ids[i]];
			const float movement = silk_shadercheck_abs(particle->position[0] - before->position[0]) +
								   silk_shadercheck_abs(particle->position[2] - before->position[2]);
			const float expected_x =
				silk_shadercheck_clamp((particle->position[0] - before->position[0]) / dt, -4.0f, 4.0f);
			const float expected_z =
				silk_shadercheck_clamp((particle->position[2] - before->position[2]) / dt, -4.0f, 4.0f);

			if (movement > 1.0e-4f)
				moved++;
			if (i >= 4u && i != 6u && movement > 0.1f)
				triangle_moved++;
			if (particle->position[3] != 1.0f || particle->velocity[0] != particle->velocity[0] ||
				particle->velocity[2] != particle->velocity[2] ||
				silk_shadercheck_abs(particle->velocity[0] - expected_x) > 1.0e-4f ||
				silk_shadercheck_abs(particle->velocity[2] - expected_z) > 1.0e-4f)
			{
				fprintf(stderr, "Cloth face-contact WARP regression produced an invalid position/velocity state.\n");
				goto cleanup;
			}
		}
		if (moved == 0)
		{
			fprintf(stderr, "Cloth face-contact WARP regression did not project the penetrating face.\n");
			goto cleanup;
		}
		if (triangle_moved != 3)
		{
			fprintf(stderr,
					"Cloth face-contact WARP regression did not project all three vertices of the triangle-only "
					"contact.\n");
			goto cleanup;
		}
		{
			const float midpoint_x = (result[face_a].position[0] + result[face_b].position[0]) * 0.5f;
			const float midpoint_z = (result[face_a].position[2] + result[face_b].position[2]) * 0.5f;
			const float triangle_center_x =
				(result[triangle_face_ids[0]].position[0] + result[triangle_face_ids[1]].position[0] +
				 result[triangle_face_ids[2]].position[0]) /
				3.0f;
			const float triangle_center_z =
				(result[triangle_face_ids[0]].position[2] + result[triangle_face_ids[1]].position[2] +
				 result[triangle_face_ids[2]].position[2]) /
				3.0f;
			if (midpoint_x * midpoint_x + midpoint_z * midpoint_z < 0.409f * 0.409f)
			{
				fprintf(stderr,
						"Cloth face-contact WARP regression left the tested edge inside the peer collider "
						"(A=%.6f, B=%.6f, midpoint=%.6f/%.6f, distance_squared=%.6f).\n",
						result[face_a].position[0],
						result[face_b].position[0],
						midpoint_x,
						midpoint_z,
						midpoint_x * midpoint_x + midpoint_z * midpoint_z);
				goto cleanup;
			}
			if (triangle_center_x * triangle_center_x + triangle_center_z * triangle_center_z < 0.409f * 0.409f)
			{
				fprintf(
					stderr,
					"Cloth face-contact WARP regression left the tested triangle center inside the peer collider.\n");
				goto cleanup;
			}
		}
	}
	printf("Cloth face-contact WARP regression OK: isolated edge-only and triangle-only contacts projected; "
		   "velocity state restored.\n");
	success = 1;
	goto cleanup;

failure:
	fprintf(stderr,
			"Cloth face-contact WARP regression failed during %s (HRESULT=0x%08lx).\n",
			failure_stage,
			(unsigned long)hr);

cleanup:
	if (mapped_active)
		ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)staging_buffer, 0u);
	if (context != NULL)
		ID3D11DeviceContext_ClearState(context);
	if (destination_uav != NULL)
		destination_uav->lpVtbl->Release(destination_uav);
	if (collider_srv != NULL)
		collider_srv->lpVtbl->Release(collider_srv);
	if (source_srv != NULL)
		source_srv->lpVtbl->Release(source_srv);
	if (constant_buffer != NULL)
		constant_buffer->lpVtbl->Release(constant_buffer);
	if (staging_buffer != NULL)
		staging_buffer->lpVtbl->Release(staging_buffer);
	if (collider_buffer != NULL)
		collider_buffer->lpVtbl->Release(collider_buffer);
	if (destination_buffer != NULL)
		destination_buffer->lpVtbl->Release(destination_buffer);
	if (source_buffer != NULL)
		source_buffer->lpVtbl->Release(source_buffer);
	if (shader != NULL)
		shader->lpVtbl->Release(shader);
	if (context != NULL)
		context->lpVtbl->Release(context);
	if (device != NULL)
		device->lpVtbl->Release(device);
	free(colliders);
	free(particles);
	return success;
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
	if (strcmp(test->entry, "cloth_face_cs_main") == 0 && !silk_shadercheck_validate_cloth_face_pass(code))
	{
		code->lpVtbl->Release(code);
		if (errors != NULL)
			errors->lpVtbl->Release(errors);
		return 0;
	}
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
										   {L"cloth_cs.hlsl", "cloth_face_cs_main", "cs_5_0"},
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
