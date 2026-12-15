#define COBJMACROS
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <stdio.h>
#include <math.h>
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

static int silk_shadercheck_create_structured_srv(ID3D11Device *device,
												  const void *data,
												  uint32_t element_count,
												  uint32_t element_stride,
												  ID3D11Buffer **buffer,
												  ID3D11ShaderResourceView **srv)
{
	D3D11_BUFFER_DESC buffer_desc;
	D3D11_SUBRESOURCE_DATA initial_data;
	D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc;
	HRESULT hr;

	memset(&buffer_desc, 0, sizeof(buffer_desc));
	buffer_desc.ByteWidth = element_count * element_stride;
	buffer_desc.Usage = D3D11_USAGE_DEFAULT;
	buffer_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	buffer_desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	buffer_desc.StructureByteStride = element_stride;
	memset(&initial_data, 0, sizeof(initial_data));
	initial_data.pSysMem = data;
	hr = ID3D11Device_CreateBuffer(device, &buffer_desc, &initial_data, buffer);
	if (FAILED(hr))
		return 0;

	memset(&srv_desc, 0, sizeof(srv_desc));
	srv_desc.Format = DXGI_FORMAT_UNKNOWN;
	srv_desc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
	srv_desc.Buffer.FirstElement = 0u;
	srv_desc.Buffer.NumElements = element_count;
	hr = ID3D11Device_CreateShaderResourceView(device, (ID3D11Resource *)*buffer, &srv_desc, srv);
	return SUCCEEDED(hr);
}

static int silk_shadercheck_validate_rise_patch_neighbour_filter(ID3DBlob *bytecode)
{
	SilkParticle particles[3] = {0};
	SilkStitchNode nodes[3] = {0};
	uint32_t particle_nodes[3] = {0u, 1u, 2u};
	uint32_t adjacency[2] = {1u, 2u};
	SilkStitchFace faces[1] = {{0u, 1u, 2u}};
	SilkLegColliderRow colliders[SILK_LEG_COLLIDER_COUNT] = {0};
	SilkClothCB cb = {0};
	ID3D11Buffer *input_buffers[6] = {NULL, NULL, NULL, NULL, NULL, NULL};
	ID3D11ShaderResourceView *input_srvs[6] = {NULL, NULL, NULL, NULL, NULL, NULL};
	ID3D11Buffer *output_buffer = NULL;
	ID3D11UnorderedAccessView *output_uav = NULL;
	ID3D11Buffer *constant_buffer = NULL;
	ID3D11Buffer *staging_buffer = NULL;
	ID3D11ComputeShader *compute_shader = NULL;
	ID3D11Device *device = NULL;
	ID3D11DeviceContext *context = NULL;
	D3D11_BUFFER_DESC buffer_desc;
	D3D11_SUBRESOURCE_DATA initial_data;
	D3D11_UNORDERED_ACCESS_VIEW_DESC uav_desc;
	D3D11_MAPPED_SUBRESOURCE mapped;
	D3D11_BUFFER_DESC staging_desc;
	D3D11_BUFFER_DESC constant_desc;
	D3D11_SUBRESOURCE_DATA constant_data;
	D3D_FEATURE_LEVEL feature_level;
	UINT initial_count = 0u;
	ID3D11ShaderResourceView *null_srvs[6] = {NULL, NULL, NULL, NULL, NULL, NULL};
	ID3D11UnorderedAccessView *null_uav = NULL;
	HRESULT hr;
	float expected_velocity;
	int success = 0;
	uint32_t i;

	for (i = 0u; i < 3u; ++i)
	{
		particles[i].position[1] = 3.5f;
		particles[i].position[3] = 1.0f;
		particles[i].rest[1] = 3.5f;
		particles[i].rest[3] = 1.0f;
		nodes[i].representative = i;
		nodes[i].copy_count = 1u;
	}
	particles[0].position[0] = 1.0f;
	nodes[0].adjacent_offset = 0u;
	nodes[0].adjacent_count = 2u;
	nodes[0].weight = 1.0f;
	nodes[1].weight = 0.0f;
	nodes[2].weight = 1.0f;

	cb.dt = 0.01f;
	cb.drag_strength = 1.0f;
	cb.particle_count = 3u;
	cb.grid_u = 2u;
	cb.grid_v = 0u;
	cb.grid_stride = 3u;
	cb.drag_enabled = 1u;
	cb.stitch_patch_enabled = 1u;

	hr = D3D11CreateDevice(
		NULL, D3D_DRIVER_TYPE_WARP, NULL, 0u, NULL, 0u, D3D11_SDK_VERSION, &device, &feature_level, &context);
	if (FAILED(hr))
	{
		fprintf(
			stderr, "WARP device creation failed for rise-patch coupling regression (0x%08lx).\n", (unsigned long)hr);
		goto cleanup;
	}
	hr = ID3D11Device_CreateComputeShader(device,
										  bytecode->lpVtbl->GetBufferPointer(bytecode),
										  bytecode->lpVtbl->GetBufferSize(bytecode),
										  NULL,
										  &compute_shader);
	if (FAILED(hr))
	{
		fprintf(stderr, "WARP cloth compute shader creation failed (0x%08lx).\n", (unsigned long)hr);
		goto cleanup;
	}

	if (!silk_shadercheck_create_structured_srv(
			device, particles, 3u, sizeof(SilkParticle), &input_buffers[0], &input_srvs[0]) ||
		!silk_shadercheck_create_structured_srv(
			device, nodes, 3u, sizeof(SilkStitchNode), &input_buffers[1], &input_srvs[1]) ||
		!silk_shadercheck_create_structured_srv(
			device, particle_nodes, 3u, sizeof(uint32_t), &input_buffers[2], &input_srvs[2]) ||
		!silk_shadercheck_create_structured_srv(
			device, adjacency, 2u, sizeof(uint32_t), &input_buffers[3], &input_srvs[3]) ||
		!silk_shadercheck_create_structured_srv(
			device, faces, 1u, sizeof(SilkStitchFace), &input_buffers[4], &input_srvs[4]) ||
		!silk_shadercheck_create_structured_srv(
			device, colliders, SILK_LEG_COLLIDER_COUNT, sizeof(SilkLegColliderRow), &input_buffers[5], &input_srvs[5]))
	{
		fprintf(stderr, "WARP rise-patch coupling input buffer creation failed.\n");
		goto cleanup;
	}

	memset(&buffer_desc, 0, sizeof(buffer_desc));
	buffer_desc.ByteWidth = sizeof(particles);
	buffer_desc.Usage = D3D11_USAGE_DEFAULT;
	buffer_desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
	buffer_desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	buffer_desc.StructureByteStride = sizeof(SilkParticle);
	memset(&initial_data, 0, sizeof(initial_data));
	initial_data.pSysMem = particles;
	hr = ID3D11Device_CreateBuffer(device, &buffer_desc, &initial_data, &output_buffer);
	if (FAILED(hr))
	{
		fprintf(stderr, "WARP rise-patch coupling output buffer creation failed (0x%08lx).\n", (unsigned long)hr);
		goto cleanup;
	}
	memset(&uav_desc, 0, sizeof(uav_desc));
	uav_desc.Format = DXGI_FORMAT_UNKNOWN;
	uav_desc.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
	uav_desc.Buffer.FirstElement = 0u;
	uav_desc.Buffer.NumElements = 3u;
	hr = ID3D11Device_CreateUnorderedAccessView(device, (ID3D11Resource *)output_buffer, &uav_desc, &output_uav);
	if (FAILED(hr))
	{
		fprintf(stderr, "WARP rise-patch coupling UAV creation failed (0x%08lx).\n", (unsigned long)hr);
		goto cleanup;
	}

	memset(&constant_desc, 0, sizeof(constant_desc));
	constant_desc.ByteWidth = sizeof(cb);
	constant_desc.Usage = D3D11_USAGE_DEFAULT;
	constant_desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	memset(&constant_data, 0, sizeof(constant_data));
	constant_data.pSysMem = &cb;
	hr = ID3D11Device_CreateBuffer(device, &constant_desc, &constant_data, &constant_buffer);
	if (FAILED(hr))
	{
		fprintf(stderr, "WARP rise-patch coupling constant buffer creation failed (0x%08lx).\n", (unsigned long)hr);
		goto cleanup;
	}

	staging_desc = buffer_desc;
	staging_desc.Usage = D3D11_USAGE_STAGING;
	staging_desc.BindFlags = 0u;
	staging_desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	staging_desc.MiscFlags = 0u;
	staging_desc.StructureByteStride = 0u;
	hr = ID3D11Device_CreateBuffer(device, &staging_desc, NULL, &staging_buffer);
	if (FAILED(hr))
	{
		fprintf(stderr, "WARP rise-patch coupling staging buffer creation failed (0x%08lx).\n", (unsigned long)hr);
		goto cleanup;
	}

	ID3D11DeviceContext_CSSetShader(context, compute_shader, NULL, 0u);
	ID3D11DeviceContext_CSSetConstantBuffers(context, 0u, 1u, &constant_buffer);
	ID3D11DeviceContext_CSSetShaderResources(context, 0u, 6u, input_srvs);
	ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0u, 1u, &output_uav, &initial_count);
	ID3D11DeviceContext_Dispatch(context, 1u, 1u, 1u);
	ID3D11DeviceContext_CSSetShaderResources(context, 0u, 6u, null_srvs);
	ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0u, 1u, &null_uav, NULL);
	ID3D11DeviceContext_CSSetShader(context, NULL, NULL, 0u);
	ID3D11DeviceContext_CopyResource(context, (ID3D11Resource *)staging_buffer, (ID3D11Resource *)output_buffer);
	memset(&mapped, 0, sizeof(mapped));
	hr = ID3D11DeviceContext_Map(context, (ID3D11Resource *)staging_buffer, 0u, D3D11_MAP_READ, 0u, &mapped);
	if (FAILED(hr))
	{
		fprintf(stderr, "WARP rise-patch coupling readback failed (0x%08lx).\n", (unsigned long)hr);
		goto cleanup;
	}

	expected_velocity = -cb.dt * expf(-34.0f * cb.dt);
	if (fabsf(((const SilkParticle *)mapped.pData)[0].velocity[0] - expected_velocity) > 1.0e-5f)
	{
		fprintf(stderr,
				"Rise-patch coupling included an inactive neighbour or omitted an active one "
				"(expected %.8f, received %.8f).\n",
				expected_velocity,
				((const SilkParticle *)mapped.pData)[0].velocity[0]);
		ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)staging_buffer, 0u);
		goto cleanup;
	}
	ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)staging_buffer, 0u);
	printf("Rise-patch WARP regression OK: inactive adjacency excluded; active adjacency retained.\n");
	success = 1;

cleanup:
	if (context != NULL)
	{
		ID3D11DeviceContext_CSSetShaderResources(context, 0u, 6u, null_srvs);
		ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0u, 1u, &null_uav, NULL);
	}
	for (i = 0u; i < 6u; ++i)
	{
		if (input_srvs[i] != NULL)
			ID3D11ShaderResourceView_Release(input_srvs[i]);
		if (input_buffers[i] != NULL)
			ID3D11Buffer_Release(input_buffers[i]);
	}
	if (staging_buffer != NULL)
		ID3D11Buffer_Release(staging_buffer);
	if (constant_buffer != NULL)
		ID3D11Buffer_Release(constant_buffer);
	if (output_uav != NULL)
		ID3D11UnorderedAccessView_Release(output_uav);
	if (output_buffer != NULL)
		ID3D11Buffer_Release(output_buffer);
	if (compute_shader != NULL)
		ID3D11ComputeShader_Release(compute_shader);
	if (context != NULL)
		ID3D11DeviceContext_Release(context);
	if (device != NULL)
		ID3D11Device_Release(device);
	return success;
}

static int silk_shadercheck_validate_leg_patch_face_contact(ID3DBlob *bytecode)
{
	enum
	{
		grid_u = 4,
		grid_v = 4,
		grid_stride = (grid_u + 1) * (grid_v + 1),
		particle_count = 2 * grid_stride
	};
	SilkParticle particles[particle_count] = {0};
	SilkStitchNode nodes[1] = {0};
	uint32_t particle_nodes[particle_count];
	uint32_t adjacency[1] = {0u};
	SilkStitchFace faces[1] = {{0u, 0u, 0u}};
	SilkLegColliderRow colliders[SILK_LEG_COLLIDER_COUNT] = {0};
	SilkClothCB cb = {0};
	ID3D11Buffer *input_buffers[6] = {NULL, NULL, NULL, NULL, NULL, NULL};
	ID3D11ShaderResourceView *input_srvs[6] = {NULL, NULL, NULL, NULL, NULL, NULL};
	ID3D11Buffer *output_buffer = NULL;
	ID3D11UnorderedAccessView *output_uav = NULL;
	ID3D11Buffer *constant_buffer = NULL;
	ID3D11Buffer *staging_buffer = NULL;
	ID3D11ComputeShader *compute_shader = NULL;
	ID3D11Device *device = NULL;
	ID3D11DeviceContext *context = NULL;
	D3D11_BUFFER_DESC buffer_desc;
	D3D11_SUBRESOURCE_DATA initial_data;
	D3D11_UNORDERED_ACCESS_VIEW_DESC uav_desc;
	D3D11_MAPPED_SUBRESOURCE mapped;
	D3D11_BUFFER_DESC staging_desc;
	D3D11_BUFFER_DESC constant_desc;
	D3D11_SUBRESOURCE_DATA constant_data;
	D3D_FEATURE_LEVEL feature_level;
	UINT initial_count = 0u;
	ID3D11ShaderResourceView *null_srvs[6] = {NULL, NULL, NULL, NULL, NULL, NULL};
	ID3D11UnorderedAccessView *null_uav = NULL;
	HRESULT hr;
	int success = 0;
	uint32_t i, j;

	for (i = 0u; i < particle_count; ++i)
	{
		particles[i].position[1] = 1.5f;
		particles[i].position[3] = 1.0f;
		particles[i].rest[1] = 1.5f;
		particles[i].rest[3] = 1.0f;
		particle_nodes[i] = UINT32_MAX;
	}
	for (i = 0u; i < SILK_LEG_COLLIDER_COUNT; ++i)
	{
		colliders[i].center[0] = 10.0f;
		colliders[i].center[1] = 10.0f;
		colliders[i].center[2] = 0.1f;
		for (j = 0u; j < SILK_LEG_COLLIDER_RADIAL_SAMPLES; ++j)
			colliders[i].radial[j] = 0.0f;
	}

	cb.dt = 1.0f / 90.0f;
	cb.particle_count = particle_count;
	cb.grid_u = grid_u;
	cb.grid_v = grid_v;
	cb.grid_stride = grid_stride;
	cb.drag_enabled = 1u;
	cb.drag_index = 6u;
	cb.drag_u = 0.25f;
	cb.drag_v = 0.375f;
	cb.drag_radius = 0.1f;
	cb.drag_strength = 70.0f;
	cb.stiffness = 760.0f;
	cb.face_correction_pass = 1u;

	hr = D3D11CreateDevice(
		NULL, D3D_DRIVER_TYPE_WARP, NULL, 0u, NULL, 0u, D3D11_SDK_VERSION, &device, &feature_level, &context);
	if (FAILED(hr))
	{
		fprintf(stderr,
				"WARP device creation failed for leg-patch face-contact regression (0x%08lx).\n",
				(unsigned long)hr);
		goto cleanup;
	}
	hr = ID3D11Device_CreateComputeShader(device,
										  bytecode->lpVtbl->GetBufferPointer(bytecode),
										  bytecode->lpVtbl->GetBufferSize(bytecode),
										  NULL,
										  &compute_shader);
	if (FAILED(hr))
	{
		fprintf(stderr,
				"WARP cloth compute shader creation failed for face-contact regression (0x%08lx).\n",
				(unsigned long)hr);
		goto cleanup;
	}
	if (!silk_shadercheck_create_structured_srv(
			device, particles, particle_count, sizeof(SilkParticle), &input_buffers[0], &input_srvs[0]) ||
		!silk_shadercheck_create_structured_srv(
			device, nodes, 1u, sizeof(SilkStitchNode), &input_buffers[1], &input_srvs[1]) ||
		!silk_shadercheck_create_structured_srv(
			device, particle_nodes, particle_count, sizeof(uint32_t), &input_buffers[2], &input_srvs[2]) ||
		!silk_shadercheck_create_structured_srv(
			device, adjacency, 1u, sizeof(uint32_t), &input_buffers[3], &input_srvs[3]) ||
		!silk_shadercheck_create_structured_srv(
			device, faces, 1u, sizeof(SilkStitchFace), &input_buffers[4], &input_srvs[4]) ||
		!silk_shadercheck_create_structured_srv(
			device, colliders, SILK_LEG_COLLIDER_COUNT, sizeof(SilkLegColliderRow), &input_buffers[5], &input_srvs[5]))
	{
		fprintf(stderr, "WARP face-contact regression input buffer creation failed.\n");
		goto cleanup;
	}

	memset(&buffer_desc, 0, sizeof(buffer_desc));
	buffer_desc.ByteWidth = sizeof(particles);
	buffer_desc.Usage = D3D11_USAGE_DEFAULT;
	buffer_desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
	buffer_desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	buffer_desc.StructureByteStride = sizeof(SilkParticle);
	memset(&initial_data, 0, sizeof(initial_data));
	initial_data.pSysMem = particles;
	hr = ID3D11Device_CreateBuffer(device, &buffer_desc, &initial_data, &output_buffer);
	if (FAILED(hr))
	{
		fprintf(stderr, "WARP face-contact output buffer creation failed (0x%08lx).\n", (unsigned long)hr);
		goto cleanup;
	}
	memset(&uav_desc, 0, sizeof(uav_desc));
	uav_desc.Format = DXGI_FORMAT_UNKNOWN;
	uav_desc.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
	uav_desc.Buffer.FirstElement = 0u;
	uav_desc.Buffer.NumElements = particle_count;
	hr = ID3D11Device_CreateUnorderedAccessView(device, (ID3D11Resource *)output_buffer, &uav_desc, &output_uav);
	if (FAILED(hr))
	{
		fprintf(stderr, "WARP face-contact output UAV creation failed (0x%08lx).\n", (unsigned long)hr);
		goto cleanup;
	}

	memset(&constant_desc, 0, sizeof(constant_desc));
	constant_desc.ByteWidth = sizeof(cb);
	constant_desc.Usage = D3D11_USAGE_DEFAULT;
	constant_desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	memset(&constant_data, 0, sizeof(constant_data));
	constant_data.pSysMem = &cb;
	hr = ID3D11Device_CreateBuffer(device, &constant_desc, &constant_data, &constant_buffer);
	if (FAILED(hr))
	{
		fprintf(stderr, "WARP face-contact constant buffer creation failed (0x%08lx).\n", (unsigned long)hr);
		goto cleanup;
	}

	staging_desc = buffer_desc;
	staging_desc.Usage = D3D11_USAGE_STAGING;
	staging_desc.BindFlags = 0u;
	staging_desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	staging_desc.MiscFlags = 0u;
	staging_desc.StructureByteStride = 0u;
	hr = ID3D11Device_CreateBuffer(device, &staging_desc, NULL, &staging_buffer);
	if (FAILED(hr))
	{
		fprintf(stderr, "WARP face-contact staging buffer creation failed (0x%08lx).\n", (unsigned long)hr);
		goto cleanup;
	}

	/* The face pass must not intercept the ordinary held-particle integration. */
	cb.face_correction_pass = 0u;
	cb.drag_x = 0.8f;
	ID3D11DeviceContext_UpdateSubresource(context, (ID3D11Resource *)constant_buffer, 0u, NULL, &cb, 0u, 0u);
	ID3D11DeviceContext_CSSetShader(context, compute_shader, NULL, 0u);
	ID3D11DeviceContext_CSSetConstantBuffers(context, 0u, 1u, &constant_buffer);
	ID3D11DeviceContext_CSSetShaderResources(context, 0u, 6u, input_srvs);
	ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0u, 1u, &output_uav, &initial_count);
	ID3D11DeviceContext_Dispatch(context, (particle_count + 63u) / 64u, 1u, 1u);
	ID3D11DeviceContext_CSSetShaderResources(context, 0u, 6u, null_srvs);
	ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0u, 1u, &null_uav, NULL);
	ID3D11DeviceContext_CSSetShader(context, NULL, NULL, 0u);
	ID3D11DeviceContext_CopyResource(context, (ID3D11Resource *)staging_buffer, (ID3D11Resource *)output_buffer);
	memset(&mapped, 0, sizeof(mapped));
	hr = ID3D11DeviceContext_Map(context, (ID3D11Resource *)staging_buffer, 0u, D3D11_MAP_READ, 0u, &mapped);
	if (FAILED(hr))
	{
		fprintf(stderr, "WARP held-cloth integration readback failed (0x%08lx).\n", (unsigned long)hr);
		goto cleanup;
	}
	if (((const SilkParticle *)mapped.pData)[6u].position[0] <= 1.0e-5f)
	{
		fprintf(stderr, "WARP held-cloth integration did not move the active particle.\n");
		ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)staging_buffer, 0u);
		goto cleanup;
	}
	ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)staging_buffer, 0u);
	printf("Cloth integration WARP regression OK: held patch responds with face correction disabled.\n");

	/* A released particle must move back toward rest under the recovery spring. */
	memset(particles, 0, sizeof(particles));
	for (i = 0u; i < particle_count; ++i)
	{
		particles[i].position[1] = 1.5f;
		particles[i].position[3] = 1.0f;
		particles[i].rest[1] = 1.5f;
		particles[i].rest[3] = 1.0f;
	}
	particles[6u].position[0] = 0.2f;
	ID3D11DeviceContext_UpdateSubresource(context, (ID3D11Resource *)input_buffers[0], 0u, NULL, particles, 0u, 0u);
	cb.drag_enabled = 2u;
	cb.drag_x = 0.0f;
	cb.stiffness = 245.0f;
	cb.drag_strength = 110.0f;
	ID3D11DeviceContext_UpdateSubresource(context, (ID3D11Resource *)constant_buffer, 0u, NULL, &cb, 0u, 0u);
	ID3D11DeviceContext_CSSetShader(context, compute_shader, NULL, 0u);
	ID3D11DeviceContext_CSSetConstantBuffers(context, 0u, 1u, &constant_buffer);
	ID3D11DeviceContext_CSSetShaderResources(context, 0u, 6u, input_srvs);
	ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0u, 1u, &output_uav, &initial_count);
	ID3D11DeviceContext_Dispatch(context, (particle_count + 63u) / 64u, 1u, 1u);
	ID3D11DeviceContext_CSSetShaderResources(context, 0u, 6u, null_srvs);
	ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0u, 1u, &null_uav, NULL);
	ID3D11DeviceContext_CSSetShader(context, NULL, NULL, 0u);
	ID3D11DeviceContext_CopyResource(context, (ID3D11Resource *)staging_buffer, (ID3D11Resource *)output_buffer);
	memset(&mapped, 0, sizeof(mapped));
	hr = ID3D11DeviceContext_Map(context, (ID3D11Resource *)staging_buffer, 0u, D3D11_MAP_READ, 0u, &mapped);
	if (FAILED(hr))
	{
		fprintf(stderr, "WARP release-recovery readback failed (0x%08lx).\n", (unsigned long)hr);
		goto cleanup;
	}
	if (((const SilkParticle *)mapped.pData)[6u].position[0] >= 0.19999f)
	{
		fprintf(stderr, "WARP release recovery did not move the particle toward its rest position.\n");
		ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)staging_buffer, 0u);
		goto cleanup;
	}
	ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)staging_buffer, 0u);
	printf("Cloth release WARP regression OK: released patch moves toward rest with face correction disabled.\n");
	/*
	 * Exercise two azimuth sectors with a non-uniform radial profile. The
	 * collision lookup must use the full 0..128 sample coordinate, not 0..1.
	 */
	{
		const uint32_t center_particle = 2u * (grid_u + 1u) + 2u;
		const uint32_t side_particle = center_particle + 1u;
		const uint32_t outside_particle = 0u;
		const uint32_t peer_particle = grid_stride + center_particle;
		const float expected_center_radius = 0.20f + 0.001f * 64.0f + 0.010f;
		const float expected_side_radius = 0.20f + 0.001f * 96.0f + 0.010f;

		memset(particles, 0, sizeof(particles));
		for (i = 0u; i < particle_count; ++i)
		{
			particles[i].position[1] = 1.5f;
			particles[i].position[2] = 0.1f;
			particles[i].position[3] = 1.0f;
			particles[i].rest[1] = 1.5f;
			particles[i].rest[2] = 0.1f;
			particles[i].rest[3] = 1.0f;
		}
		particles[side_particle].position[0] = 0.1f;
		particles[side_particle].position[2] = 0.0f;
		particles[side_particle].rest[0] = 0.1f;
		particles[side_particle].rest[2] = 0.0f;

		for (i = 0u; i < SILK_LEG_COLLIDER_COUNT; ++i)
		{
			const uint32_t leg = i / SILK_LEG_COLLIDER_ROWS;

			colliders[i].center[0] = 0.0f;
			colliders[i].center[1] = 0.0f;
			colliders[i].center[2] = 1.0f;
			for (j = 0u; j < SILK_LEG_COLLIDER_RADIAL_SAMPLES; ++j)
				colliders[i].radial[j] = leg == 1u ? 0.20f + 0.001f * (float)j : 0.0f;
		}

		ID3D11DeviceContext_UpdateSubresource(
			context, (ID3D11Resource *)input_buffers[0], 0u, NULL, particles, 0u, 0u);
		ID3D11DeviceContext_UpdateSubresource(
			context, (ID3D11Resource *)input_buffers[5], 0u, NULL, colliders, 0u, 0u);
		cb.drag_enabled = 1u;
		cb.drag_index = center_particle;
		cb.drag_u = 0.5f;
		cb.drag_v = 0.5f;
		cb.drag_radius = 0.1f;
		cb.drag_x = 0.0f;
		cb.drag_y = 0.0f;
		cb.drag_z = 0.0f;
		cb.drag_origin_x = 0.0f;
		cb.drag_origin_y = 0.0f;
		cb.drag_origin_z = 0.0f;
		cb.face_correction_pass = 0u;
		cb.stitch_patch_enabled = 0u;
		ID3D11DeviceContext_UpdateSubresource(
			context, (ID3D11Resource *)constant_buffer, 0u, NULL, &cb, 0u, 0u);

		ID3D11DeviceContext_CSSetShader(context, compute_shader, NULL, 0u);
		ID3D11DeviceContext_CSSetConstantBuffers(context, 0u, 1u, &constant_buffer);
		ID3D11DeviceContext_CSSetShaderResources(context, 0u, 6u, input_srvs);
		ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0u, 1u, &output_uav, &initial_count);
		ID3D11DeviceContext_Dispatch(context, (particle_count + 63u) / 64u, 1u, 1u);
		ID3D11DeviceContext_CSSetShaderResources(context, 0u, 6u, null_srvs);
		ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0u, 1u, &null_uav, NULL);
		ID3D11DeviceContext_CSSetShader(context, NULL, NULL, 0u);
		ID3D11DeviceContext_CopyResource(context, (ID3D11Resource *)staging_buffer, (ID3D11Resource *)output_buffer);
		memset(&mapped, 0, sizeof(mapped));
		hr = ID3D11DeviceContext_Map(context, (ID3D11Resource *)staging_buffer, 0u, D3D11_MAP_READ, 0u, &mapped);
		if (FAILED(hr))
		{
			fprintf(stderr, "WARP radial-collider lookup readback failed (0x%08lx).\n", (unsigned long)hr);
			goto cleanup;
		}

		{
			const SilkParticle *result = (const SilkParticle *)mapped.pData;
			const float center_position = result[center_particle].position[2];
			const float side_position = result[side_particle].position[0];

			if (fabsf(center_position - expected_center_radius) > 2.0e-4f ||
				fabsf(side_position - expected_side_radius) > 2.0e-4f ||
				fabsf(result[outside_particle].position[2] - particles[outside_particle].position[2]) > 1.0e-6f ||
				fabsf(result[peer_particle].position[2] - particles[peer_particle].position[2]) > 1.0e-6f)
			{
				fprintf(stderr,
						"WARP radial-collider lookup failed: center=%.6f/%.6f, side=%.6f/%.6f, "
						"outside=%.6f, peer=%.6f.\n",
						center_position,
						expected_center_radius,
						side_position,
						expected_side_radius,
						result[outside_particle].position[2] - particles[outside_particle].position[2],
						result[peer_particle].position[2] - particles[peer_particle].position[2]);
				ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)staging_buffer, 0u);
				goto cleanup;
			}
		}
		ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)staging_buffer, 0u);
	}
	printf("Leg radial-collider WARP regression OK: azimuth bins 64 and 96 resolve their distinct radii.\n");

	/*
	 * Use one isolated edge-midpoint contact. Both edge endpoints must receive
	 * the same sample translation even though their patch weights differ.
	 */
	{
		const uint32_t columns = grid_u + 1u;
		const uint32_t face_a = columns + 1u;
		const uint32_t face_b = face_a + 1u;
		const uint32_t face_c = face_a + columns;
		const uint32_t face_d = face_b + columns;
		uint32_t leg;

		memset(particles, 0, sizeof(particles));
		for (i = 0u; i < particle_count; ++i)
		{
			particles[i].position[1] = 1.5f;
			particles[i].position[2] = 1.0f;
			particles[i].position[3] = 1.0f;
			particles[i].rest[1] = 1.5f;
			particles[i].rest[2] = 1.0f;
			particles[i].rest[3] = 1.0f;
		}
		particles[face_a].position[0] = -0.3f;
		particles[face_a].position[2] = 0.0f;
		particles[face_b].position[0] = 0.3f;
		particles[face_b].position[2] = 0.0f;
		particles[face_c].position[0] = -0.3f;
		particles[face_c].position[2] = 1.0f;
		particles[face_d].position[0] = 0.3f;
		particles[face_d].position[2] = 1.0f;
		for (i = 0u; i < particle_count; ++i)
		{
			particles[i].rest[0] = particles[i].position[0];
			particles[i].rest[2] = particles[i].position[2];
		}

		for (i = 0u; i < SILK_LEG_COLLIDER_COUNT; ++i)
		{
			leg = i / SILK_LEG_COLLIDER_ROWS;
			colliders[i].center[0] = 0.0f;
			colliders[i].center[1] = 0.0f;
			colliders[i].center[2] = 1.0f;
			for (j = 0u; j < SILK_LEG_COLLIDER_RADIAL_SAMPLES; ++j)
				colliders[i].radial[j] = leg == 1u ? 0.25f : 0.0f;
		}

		ID3D11DeviceContext_UpdateSubresource(context, (ID3D11Resource *)input_buffers[0], 0u, NULL, particles, 0u, 0u);
		ID3D11DeviceContext_UpdateSubresource(context, (ID3D11Resource *)input_buffers[5], 0u, NULL, colliders, 0u, 0u);
		cb.drag_enabled = 1u;
		cb.drag_index = face_a;
		cb.drag_u = 0.25f;
		cb.drag_v = 0.375f;
		cb.drag_radius = 0.1f;
		cb.drag_x = 0.0f;
		cb.face_correction_pass = 1u;
		ID3D11DeviceContext_UpdateSubresource(context, (ID3D11Resource *)constant_buffer, 0u, NULL, &cb, 0u, 0u);

		ID3D11DeviceContext_CSSetShader(context, compute_shader, NULL, 0u);
		ID3D11DeviceContext_CSSetConstantBuffers(context, 0u, 1u, &constant_buffer);
		ID3D11DeviceContext_CSSetShaderResources(context, 0u, 6u, input_srvs);
		ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0u, 1u, &output_uav, &initial_count);
		ID3D11DeviceContext_Dispatch(context, (particle_count + 63u) / 64u, 1u, 1u);
		ID3D11DeviceContext_CSSetShaderResources(context, 0u, 6u, null_srvs);
		ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0u, 1u, &null_uav, NULL);
		ID3D11DeviceContext_CSSetShader(context, NULL, NULL, 0u);
		ID3D11DeviceContext_CopyResource(context, (ID3D11Resource *)staging_buffer, (ID3D11Resource *)output_buffer);
		memset(&mapped, 0, sizeof(mapped));
		hr = ID3D11DeviceContext_Map(context, (ID3D11Resource *)staging_buffer, 0u, D3D11_MAP_READ, 0u, &mapped);
		if (FAILED(hr))
		{
			fprintf(stderr, "WARP shared-sample face-contact readback failed (0x%08lx).\n", (unsigned long)hr);
			goto cleanup;
		}

		{
			const SilkParticle *result = (const SilkParticle *)mapped.pData;
			const float patch_reach = fminf(.68f, 2.6f * cb.drag_radius);
			const float patch_vertical = fabsf(1.0f / (float)grid_v - cb.drag_v) * 3.92f / .73f;
			const float edge_horizontal = .25f * 2.0f * SILK_MATH_PI * cb.drag_radius / patch_reach;
			const float weight_a = powf(fmaxf(0.0f, 1.0f - patch_vertical), 2.35f);
			const float weight_b = powf(fmaxf(0.0f, 1.0f - hypotf(edge_horizontal, patch_vertical)), 2.35f);
			const float sample_weight = 0.5f * (weight_a + weight_b);
			const float expected_delta = -0.26f * sample_weight;
			const float delta_a = result[face_a].position[0] - particles[face_a].position[0];
			const float delta_b = result[face_b].position[0] - particles[face_b].position[0];
			const float outside_delta = result[0u].position[0] - particles[0u].position[0];
			const float peer_delta =
				result[grid_stride + face_a].position[0] - particles[grid_stride + face_a].position[0];

			if (sample_weight <= 0.0f || sample_weight >= weight_a || expected_delta >= -1.0e-5f ||
				fabsf(delta_a - delta_b) > 1.0e-5f || fabsf(delta_a - expected_delta) > 1.0e-4f ||
				fabsf(outside_delta) > 1.0e-6f || fabsf(peer_delta) > 1.0e-6f)
			{
				fprintf(stderr,
						"WARP shared-sample face-contact failed: weights=%.6f/%.6f, deltas=%.6f/%.6f, "
						"expected=%.6f, outside=%.6f, peer=%.6f.\n",
						weight_a,
						weight_b,
						delta_a,
						delta_b,
						expected_delta,
						outside_delta,
						peer_delta);
				ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)staging_buffer, 0u);
				goto cleanup;
			}
		}
		ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)staging_buffer, 0u);
	}
	printf("Leg-patch face-contact WARP regression OK: one sample gives both edge endpoints the same "
		   "weighted translation; outside patch and peer leg unchanged.\n");
	success = 1;

cleanup:
	if (context != NULL)
	{
		ID3D11DeviceContext_CSSetShaderResources(context, 0u, 6u, null_srvs);
		ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0u, 1u, &null_uav, NULL);
	}
	for (i = 0u; i < 6u; ++i)
	{
		if (input_srvs[i] != NULL)
			ID3D11ShaderResourceView_Release(input_srvs[i]);
		if (input_buffers[i] != NULL)
			ID3D11Buffer_Release(input_buffers[i]);
	}
	if (staging_buffer != NULL)
		ID3D11Buffer_Release(staging_buffer);
	if (constant_buffer != NULL)
		ID3D11Buffer_Release(constant_buffer);
	if (output_uav != NULL)
		ID3D11UnorderedAccessView_Release(output_uav);
	if (output_buffer != NULL)
		ID3D11Buffer_Release(output_buffer);
	if (compute_shader != NULL)
		ID3D11ComputeShader_Release(compute_shader);
	if (context != NULL)
		ID3D11DeviceContext_Release(context);
	if (device != NULL)
		ID3D11Device_Release(device);
	return success;
}

static int silk_shadercheck_write_bytecode(const SilkShaderCase *test, ID3DBlob *bytecode)
{
	wchar_t output_path[MAX_PATH];
	wchar_t output_name[128];
	const wchar_t *separator;
	size_t directory_length;
	SIZE_T bytecode_size;
	DWORD bytes_written = 0u;
	DWORD error_code = 0u;
	HANDLE file;
	BOOL write_success;

	if (test == NULL || test->file == NULL || test->entry == NULL || bytecode == NULL)
		return 0;
	separator = wcsrchr(test->file, L'\\');
	if (separator == NULL)
		separator = wcsrchr(test->file, L'/');
	if (separator == NULL)
	{
		fprintf(stderr, "Unable to resolve shader output directory.\n");
		return 0;
	}
	directory_length = (size_t)(separator - test->file) + 1u;
	if (swprintf(output_name, sizeof(output_name) / sizeof(output_name[0]), L"%hs.cso", test->entry) < 0 ||
		directory_length + wcslen(output_name) + 1u > MAX_PATH)
	{
		fprintf(stderr, "Precompiled shader output path is invalid or exceeds MAX_PATH: %s.\n", test->entry);
		return 0;
	}
	memcpy(output_path, test->file, directory_length * sizeof(wchar_t));
	memcpy(output_path + directory_length, output_name, (wcslen(output_name) + 1u) * sizeof(wchar_t));
	bytecode_size = bytecode->lpVtbl->GetBufferSize(bytecode);
	if (bytecode_size == 0u || bytecode_size > MAXDWORD)
	{
		fprintf(stderr, "Precompiled shader bytecode has an invalid size: %s.\n", test->entry);
		return 0;
	}
	file = CreateFileW(output_path, GENERIC_WRITE, 0u, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (file == INVALID_HANDLE_VALUE)
	{
		fprintf(stderr,
				"Unable to create precompiled shader %s.cso (Win32 error %lu).\n",
				test->entry,
				(unsigned long)GetLastError());
		return 0;
	}
	write_success =
		WriteFile(file, bytecode->lpVtbl->GetBufferPointer(bytecode), (DWORD)bytecode_size, &bytes_written, NULL);
	if (!write_success)
		error_code = GetLastError();
	else if (bytes_written != (DWORD)bytecode_size)
		error_code = ERROR_WRITE_FAULT;
	if (!CloseHandle(file) && error_code == 0u)
		error_code = GetLastError();
	if (error_code != 0u)
	{
		DeleteFileW(output_path);
		fprintf(stderr,
				"Unable to write complete shader bytecode %s.cso (Win32 error %lu).\n",
				test->entry,
				(unsigned long)error_code);
		return 0;
	}
	printf("Precompiled shader bytecode: %s.cso (%lu bytes).\n", test->entry, (unsigned long)bytes_written);
	return 1;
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
	if (strcmp(test->entry, "cloth_cs_main") == 0 && (!silk_shadercheck_validate_rise_patch_neighbour_filter(code) ||
													  !silk_shadercheck_validate_leg_patch_face_contact(code)))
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
	if (!silk_shadercheck_write_bytecode(test, code))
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
