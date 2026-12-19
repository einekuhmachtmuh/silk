#include "renderer.h"
#include "debug.h"

#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define SILK_RENDERER_DEBUG_STOCKING_LEFT_INDEX 6u
#define SILK_RENDERER_DEBUG_STOCKING_RIGHT_INDEX 7u

typedef struct SilkRendererDebugVertex
{
	SilkVec3 position;
	SilkVec3 normal;
} SilkRendererDebugVertex;

typedef struct SilkRendererDebugConstants
{
	float mvp[16];
	float tint[4];
} SilkRendererDebugConstants;

_Static_assert(sizeof(SilkVec3) == 3u * sizeof(float), "SilkVec3 must match the HLSL float3 input layout.");
_Static_assert(sizeof(SilkRendererDebugVertex) == 6u * sizeof(float), "Diagnostic vertex stride must match POSITION/NORMAL float3 inputs.");
_Static_assert(offsetof(SilkRendererDebugVertex, normal) == 3u * sizeof(float), "Diagnostic NORMAL offset must follow POSITION.");
_Static_assert(offsetof(SilkRendererDebugConstants, tint) == 16u * sizeof(float), "Diagnostic tint offset must match the HLSL cbuffer register boundary.");
_Static_assert(sizeof(SilkRendererDebugConstants) == 20u * sizeof(float), "Diagnostic constant buffer must match the 80-byte HLSL layout.");

static void silk_renderer_report_failure(SilkRenderer *renderer, const char *operation, HRESULT hresult)
{
	silk_debug_report_failure(operation, hresult, ERROR_SUCCESS);

	if (renderer != NULL && renderer->device != NULL)
	{
		HRESULT removal_reason = ID3D11Device1_GetDeviceRemovedReason(renderer->device);
		if (FAILED(removal_reason) && removal_reason != hresult)
			silk_debug_report_failure("ID3D11Device::GetDeviceRemovedReason", removal_reason, ERROR_SUCCESS);
	}
}

static void silk_renderer_debug_mesh_destroy(SilkRendererDebugMesh *mesh)
{
	if (mesh == NULL)
		return;

	if (mesh->index_buffer != NULL)
		ID3D11Buffer_Release(mesh->index_buffer);
	if (mesh->vertex_buffer != NULL)
		ID3D11Buffer_Release(mesh->vertex_buffer);

	ZeroMemory(mesh, sizeof(*mesh));
}

static int silk_renderer_debug_upload_mesh(
	SilkRenderer *renderer,
	SilkRendererDebugMesh *destination,
	const SilkVec3 *positions,
	const SilkVec3 *normals,
	const uint32_t *indices,
	size_t vertex_count,
	size_t index_count,
	const FLOAT tint[4],
	int dynamic_vertex_buffer)
{
	SilkRendererDebugVertex *vertices = NULL;
	D3D11_BUFFER_DESC buffer_description;
	D3D11_SUBRESOURCE_DATA initial_data;
	size_t vertex_size_bytes;
	size_t index_size_bytes;
	size_t vertex_index;
	HRESULT hresult;

	if (renderer == NULL ||
		destination == NULL ||
		positions == NULL ||
		normals == NULL ||
		indices == NULL ||
		tint == NULL ||
		vertex_count == 0u ||
		index_count == 0u ||
		index_count % 3u != 0u ||
		(dynamic_vertex_buffer != 0 && dynamic_vertex_buffer != 1) ||
		vertex_count > (size_t)(UINT_MAX / sizeof(*vertices)) ||
		index_count > (size_t)(UINT_MAX / sizeof(*indices)))
	{
		silk_debug_report_failure("silk_renderer_debug_upload_mesh arguments or size", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	vertex_size_bytes = vertex_count * sizeof(*vertices);
	index_size_bytes = index_count * sizeof(*indices);
	vertices = (SilkRendererDebugVertex *)malloc(vertex_size_bytes);
	if (vertices == NULL)
	{
		silk_debug_report_failure("allocate diagnostic render vertices", E_OUTOFMEMORY, ERROR_SUCCESS);
		return 0;
	}

	for (vertex_index = 0u; vertex_index < vertex_count; ++vertex_index)
	{
		vertices[vertex_index].position = positions[vertex_index];
		vertices[vertex_index].normal = normals[vertex_index];
	}

	ZeroMemory(&buffer_description, sizeof(buffer_description));
	buffer_description.ByteWidth = (UINT)vertex_size_bytes;
	buffer_description.Usage = dynamic_vertex_buffer
		? D3D11_USAGE_DYNAMIC : D3D11_USAGE_IMMUTABLE;
	buffer_description.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	buffer_description.CPUAccessFlags = dynamic_vertex_buffer
		? D3D11_CPU_ACCESS_WRITE : 0u;

	ZeroMemory(&initial_data, sizeof(initial_data));
	initial_data.pSysMem = vertices;
	hresult = ID3D11Device1_CreateBuffer(
		renderer->device,
		&buffer_description,
		&initial_data,
		&destination->vertex_buffer);
	free(vertices);
	vertices = NULL;
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateBuffer(diagnostic scene vertex buffer)", hresult);
		return 0;
	}

	buffer_description.ByteWidth = (UINT)index_size_bytes;
	buffer_description.Usage = D3D11_USAGE_IMMUTABLE;
	buffer_description.BindFlags = D3D11_BIND_INDEX_BUFFER;
	buffer_description.CPUAccessFlags = 0u;
	initial_data.pSysMem = indices;
	hresult = ID3D11Device1_CreateBuffer(
		renderer->device,
		&buffer_description,
		&initial_data,
		&destination->index_buffer);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateBuffer(diagnostic scene index buffer)", hresult);
		silk_renderer_debug_mesh_destroy(destination);
		return 0;
	}

	destination->index_count = (UINT)index_count;
	destination->vertex_count = (UINT)vertex_count;
	destination->dynamic_vertex_buffer = dynamic_vertex_buffer;
	memcpy(destination->tint, tint, sizeof(destination->tint));
	return 1;
}

static int silk_renderer_debug_upload_geometry_mesh(
	SilkRenderer *renderer,
	SilkRendererDebugMesh *destination,
	const SilkGeometryMesh *source,
	const FLOAT tint[4])
{
	if (source == NULL)
	{
		silk_debug_report_failure("static scene geometry mesh source", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	return silk_renderer_debug_upload_mesh(
		renderer,
		destination,
		source->positions,
		source->normals,
		source->indices,
		source->vertex_count,
		source->index_count,
		tint,
		0);
}

static int silk_renderer_debug_upload_dynamic_geometry_mesh(
	SilkRenderer *renderer,
	SilkRendererDebugMesh *destination,
	const SilkGeometryMesh *source,
	const FLOAT tint[4])
{
	if (source == NULL)
	{
		silk_debug_report_failure("dynamic leg skin mesh source", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	return silk_renderer_debug_upload_mesh(
		renderer,
		destination,
		source->positions,
		source->normals,
		source->indices,
		source->vertex_count,
		source->index_count,
		tint,
		1);
}

static int silk_renderer_debug_upload_stocking_mesh(
	SilkRenderer *renderer,
	SilkRendererDebugMesh *destination,
	const SilkStockingMesh *source,
	const FLOAT tint[4])
{
	if (source == NULL)
	{
		silk_debug_report_failure("dynamic stocking mesh source", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	return silk_renderer_debug_upload_mesh(
		renderer,
		destination,
		source->positions,
		source->normals,
		source->indices,
		source->vertex_count,
		source->index_count,
		tint,
		1);
}

static int silk_renderer_read_shader_blob(
	const wchar_t *path,
	const char *operation,
	void **result_data,
	SIZE_T *result_size)
{
	wchar_t absolute_path[32768];
	DWORD path_length;
	HANDLE file_handle;
	LARGE_INTEGER file_size;
	void *data;
	DWORD bytes_read = 0u;

	if (path == NULL || operation == NULL || result_data == NULL || result_size == NULL)
	{
		silk_debug_report_failure("silk_renderer_read_shader_blob arguments", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	*result_data = NULL;
	*result_size = 0u;
	path_length = GetFullPathNameW(path, (DWORD)(sizeof(absolute_path) / sizeof(absolute_path[0])), absolute_path, NULL);
	if (path_length == 0u || path_length >= (DWORD)(sizeof(absolute_path) / sizeof(absolute_path[0])))
	{
		DWORD error_code = path_length == 0u ? GetLastError() : ERROR_INSUFFICIENT_BUFFER;
		silk_debug_report_failure("GetFullPathNameW(shader CSO)", HRESULT_FROM_WIN32(error_code), error_code);
		return 0;
	}
	SILK_DEBUG_LOG("shader CSO resolved path: %ls\n", absolute_path);
	file_handle = CreateFileW(
		absolute_path,
		GENERIC_READ,
		FILE_SHARE_READ,
		NULL,
		OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL,
		NULL);
	if (file_handle == INVALID_HANDLE_VALUE)
	{
		DWORD error_code = GetLastError();
		silk_debug_report_failure(operation, HRESULT_FROM_WIN32(error_code), error_code);
		return 0;
	}

	if (!GetFileSizeEx(file_handle, &file_size))
	{
		DWORD error_code = GetLastError();
		CloseHandle(file_handle);
		silk_debug_report_failure("GetFileSizeEx(shader CSO)", HRESULT_FROM_WIN32(error_code), error_code);
		return 0;
	}
	if (file_size.QuadPart <= 0 || file_size.QuadPart > (LONGLONG)UINT_MAX)
	{
		CloseHandle(file_handle);
		silk_debug_report_failure("shader CSO size must be within (0, UINT_MAX]", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	data = malloc((size_t)file_size.QuadPart);
	if (data == NULL)
	{
		CloseHandle(file_handle);
		silk_debug_report_failure("allocate shader CSO bytes", E_OUTOFMEMORY, ERROR_SUCCESS);
		return 0;
	}

	{
		BOOL read_success = ReadFile(file_handle, data, (DWORD)file_size.QuadPart, &bytes_read, NULL);
		if (!read_success || bytes_read != (DWORD)file_size.QuadPart)
		{
			DWORD error_code = read_success ? ERROR_HANDLE_EOF : GetLastError();
			free(data);
			CloseHandle(file_handle);
			silk_debug_report_failure("ReadFile(shader CSO)", HRESULT_FROM_WIN32(error_code), error_code);
			return 0;
		}
	}

	CloseHandle(file_handle);
	*result_data = data;
	*result_size = (SIZE_T)file_size.QuadPart;
	return 1;
}

static int silk_renderer_create_solid_pipeline(SilkRenderer *renderer)
{
	void *vertex_shader_data = NULL;
	void *pixel_shader_data = NULL;
	SIZE_T vertex_shader_size = 0u;
	SIZE_T pixel_shader_size = 0u;
	D3D11_INPUT_ELEMENT_DESC input_elements[2];
	D3D11_BUFFER_DESC buffer_description;
	D3D11_RASTERIZER_DESC rasterizer_description;
	D3D11_BLEND_DESC blend_description;
	D3D11_DEPTH_STENCIL_DESC depth_description;
	HRESULT hresult;
	int success = 0;

	if (!silk_renderer_read_shader_blob(
			L"shader\\solid_vs.cso",
			"Open executable-adjacent shader/solid_vs.cso",
			&vertex_shader_data,
			&vertex_shader_size) ||
		!silk_renderer_read_shader_blob(
			L"shader\\solid_ps.cso",
			"Open executable-adjacent shader/solid_ps.cso",
			&pixel_shader_data,
			&pixel_shader_size))
		goto cleanup;

	hresult = ID3D11Device1_CreateVertexShader(
		renderer->device,
		vertex_shader_data,
		vertex_shader_size,
		NULL,
		&renderer->solid_vertex_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateVertexShader(solid diagnostic pass)", hresult);
		goto cleanup;
	}

	ZeroMemory(input_elements, sizeof(input_elements));
	input_elements[0].SemanticName = "POSITION";
	input_elements[0].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	input_elements[0].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	input_elements[0].AlignedByteOffset = (UINT)offsetof(SilkRendererDebugVertex, position);
	input_elements[1].SemanticName = "NORMAL";
	input_elements[1].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	input_elements[1].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	input_elements[1].AlignedByteOffset = (UINT)offsetof(SilkRendererDebugVertex, normal);

	hresult = ID3D11Device1_CreateInputLayout(
		renderer->device,
		input_elements,
		(UINT)(sizeof(input_elements) / sizeof(input_elements[0])),
		vertex_shader_data,
		vertex_shader_size,
		&renderer->solid_input_layout);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateInputLayout(solid diagnostic pass)", hresult);
		goto cleanup;
	}

	hresult = ID3D11Device1_CreatePixelShader(
		renderer->device,
		pixel_shader_data,
		pixel_shader_size,
		NULL,
		&renderer->solid_pixel_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreatePixelShader(solid diagnostic pass)", hresult);
		goto cleanup;
	}

	ZeroMemory(&buffer_description, sizeof(buffer_description));
	buffer_description.ByteWidth = (UINT)sizeof(SilkRendererDebugConstants);
	buffer_description.Usage = D3D11_USAGE_DYNAMIC;
	buffer_description.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	buffer_description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	hresult = ID3D11Device1_CreateBuffer(
		renderer->device,
		&buffer_description,
		NULL,
		&renderer->solid_constants);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateBuffer(solid diagnostic constants)", hresult);
		goto cleanup;
	}

	ZeroMemory(&rasterizer_description, sizeof(rasterizer_description));
	rasterizer_description.FillMode = D3D11_FILL_SOLID;
	rasterizer_description.CullMode = D3D11_CULL_NONE;
	rasterizer_description.DepthClipEnable = TRUE;
	hresult = ID3D11Device1_CreateRasterizerState(
		renderer->device,
		&rasterizer_description,
		&renderer->solid_rasterizer_state);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateRasterizerState(solid diagnostic pass)", hresult);
		goto cleanup;
	}

	ZeroMemory(&depth_description, sizeof(depth_description));
	ZeroMemory(&blend_description, sizeof(blend_description));
	{
		UINT render_target_index;
		for (render_target_index = 0u; render_target_index < 8u; ++render_target_index)
		{
			D3D11_RENDER_TARGET_BLEND_DESC *target = &blend_description.RenderTarget[render_target_index];
			target->BlendEnable = FALSE;
			target->SrcBlend = D3D11_BLEND_ONE;
			target->DestBlend = D3D11_BLEND_ZERO;
			target->BlendOp = D3D11_BLEND_OP_ADD;
			target->SrcBlendAlpha = D3D11_BLEND_ONE;
			target->DestBlendAlpha = D3D11_BLEND_ZERO;
			target->BlendOpAlpha = D3D11_BLEND_OP_ADD;
			target->RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
		}
	}
	hresult = ID3D11Device1_CreateBlendState(
		renderer->device,
		&blend_description,
		&renderer->solid_blend_state);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateBlendState(solid diagnostic pass)", hresult);
		goto cleanup;
	}

	depth_description.DepthEnable = TRUE;
	depth_description.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
	depth_description.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	depth_description.StencilEnable = FALSE;
	depth_description.StencilReadMask = D3D11_DEFAULT_STENCIL_READ_MASK;
	depth_description.StencilWriteMask = D3D11_DEFAULT_STENCIL_WRITE_MASK;
	depth_description.FrontFace.StencilFailOp = D3D11_STENCIL_OP_KEEP;
	depth_description.FrontFace.StencilDepthFailOp = D3D11_STENCIL_OP_KEEP;
	depth_description.FrontFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
	depth_description.FrontFace.StencilFunc = D3D11_COMPARISON_ALWAYS;
	depth_description.BackFace = depth_description.FrontFace;
	hresult = ID3D11Device1_CreateDepthStencilState(
		renderer->device,
		&depth_description,
		&renderer->solid_depth_state);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateDepthStencilState(solid diagnostic pass)", hresult);
		goto cleanup;
	}

	SILK_DEBUG_LOG("Loaded build-time solid diagnostic VS/PS CSOs and created static opaque geometry pipeline. This is not the final HTML material renderer.\n");
	success = 1;

cleanup:
	free(pixel_shader_data);
	free(vertex_shader_data);
	return success;
}

static int silk_renderer_create_debug_meshes(
	SilkRenderer *renderer,
	const SilkSceneGeometry *scene)
{
	static const FLOAT tints[SILK_RENDERER_DEBUG_MESH_COUNT][4] =
	{
		{0.66f, 0.40f, 0.32f, 1.0f},
		{0.69f, 0.43f, 0.35f, 1.0f},
		{0.68f, 0.40f, 0.32f, 1.0f},
		{0.65f, 0.37f, 0.30f, 1.0f},
		{0.58f, 0.34f, 0.28f, 1.0f},
		{0.16f, 0.15f, 0.17f, 1.0f},
		{0.055f, 0.055f, 0.064f, 1.0f},
		{0.055f, 0.055f, 0.064f, 1.0f},
		{0.22f, 0.27f, 0.23f, 1.0f},
		{0.27f, 0.31f, 0.27f, 1.0f},
		{0.16f, 0.20f, 0.17f, 1.0f}
	};

	if (renderer == NULL || scene == NULL || !silk_scene_validate_geometry(scene))
	{
		silk_debug_report_failure("solid diagnostic pass scene validation", E_FAIL, ERROR_SUCCESS);
		return 0;
	}

	if (!silk_renderer_debug_upload_geometry_mesh(renderer, &renderer->debug_meshes[0], &scene->torso.yoke, tints[0]) ||
		!silk_renderer_debug_upload_geometry_mesh(renderer, &renderer->debug_meshes[1], &scene->torso.abdomen, tints[1]) ||
		!silk_renderer_debug_upload_dynamic_geometry_mesh(renderer, &renderer->debug_meshes[2], &scene->leg_skin[0], tints[2]) ||
		!silk_renderer_debug_upload_dynamic_geometry_mesh(renderer, &renderer->debug_meshes[3], &scene->leg_skin[1], tints[3]) ||
		!silk_renderer_debug_upload_geometry_mesh(renderer, &renderer->debug_meshes[4], &scene->pelvic_saddle, tints[4]) ||
		!silk_renderer_debug_upload_geometry_mesh(renderer, &renderer->debug_meshes[5], &scene->briefs, tints[5]) ||
		!silk_renderer_debug_upload_stocking_mesh(renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_STOCKING_LEFT_INDEX], &scene->stockings[0], tints[6]) ||
		!silk_renderer_debug_upload_stocking_mesh(renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_STOCKING_RIGHT_INDEX], &scene->stockings[1], tints[7]) ||
		!silk_renderer_debug_upload_mesh(
			renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_SKIRT_OUTER_INDEX],
			scene->skirt_simulation.render_mesh.positions,
			scene->skirt_simulation.render_mesh.normals,
			scene->skirt_simulation.render_mesh.indices,
			scene->skirt_simulation.render_mesh.vertex_count,
			scene->skirt_simulation.render_mesh.index_count,
			tints[SILK_RENDERER_DEBUG_SKIRT_OUTER_INDEX], 1) ||
		!silk_renderer_debug_upload_mesh(
			renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_SKIRT_HEM_INDEX],
			scene->skirt_simulation.hem_facing_mesh.positions,
			scene->skirt_simulation.hem_facing_mesh.normals,
			scene->skirt_simulation.hem_facing_mesh.indices,
			scene->skirt_simulation.hem_facing_mesh.vertex_count,
			scene->skirt_simulation.hem_facing_mesh.index_count,
			tints[SILK_RENDERER_DEBUG_SKIRT_HEM_INDEX], 1) ||
		!silk_renderer_debug_upload_geometry_mesh(
			renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_SKIRT_WAISTBAND_INDEX],
			&scene->skirt_rest_geometry.waistband_mesh,
			tints[SILK_RENDERER_DEBUG_SKIRT_WAISTBAND_INDEX]))
		return 0;

	SILK_DEBUG_LOG("Uploaded %u CPU meshes: five static scene streams and six dynamic leg/hosiery/skirt vertex streams; all index streams are immutable.\n",
				   (unsigned int)SILK_RENDERER_DEBUG_MESH_COUNT);
	return 1;
}

static int silk_renderer_create_device(SilkRenderer *renderer)
{
	ID3D11Device *base_device = NULL;
	ID3D11DeviceContext *base_context = NULL;
	D3D_FEATURE_LEVEL requested_feature_level = D3D_FEATURE_LEVEL_11_1;
	D3D_FEATURE_LEVEL actual_feature_level = 0;
	D3D11_FEATURE_DATA_THREADING threading;
	UINT format_support = 0u;
	HRESULT hresult;
	int success = 0;

	hresult = D3D11CreateDevice(NULL,
								D3D_DRIVER_TYPE_HARDWARE,
								NULL,
								D3D11_CREATE_DEVICE_BGRA_SUPPORT,
								&requested_feature_level,
								1u,
								D3D11_SDK_VERSION,
								&base_device,
								&actual_feature_level,
								&base_context);
	if (FAILED(hresult))
	{
		silk_debug_report_failure("D3D11CreateDevice(Feature Level 11_1)", hresult, ERROR_SUCCESS);
		if (hresult == E_INVALIDARG)
			SILK_DEBUG_LOG("The installed runtime may not recognize Feature Level 11_1; no lower feature level will be attempted.\n");
		goto cleanup;
	}

	if (actual_feature_level != D3D_FEATURE_LEVEL_11_1)
	{
		silk_debug_report_failure("D3D11CreateDevice returned an unexpected feature level", E_FAIL, ERROR_SUCCESS);
		goto cleanup;
	}

	renderer->feature_level = actual_feature_level;

	hresult = ID3D11Device_QueryInterface(base_device, &IID_ID3D11Device1, (void **)&renderer->device);
	if (FAILED(hresult))
	{
		silk_debug_report_failure("QueryInterface(ID3D11Device1)", hresult, ERROR_SUCCESS);
		goto cleanup;
	}

	hresult = ID3D11DeviceContext_QueryInterface(base_context,
													&IID_ID3D11DeviceContext1,
													(void **)&renderer->context);
	if (FAILED(hresult))
	{
		silk_debug_report_failure("QueryInterface(ID3D11DeviceContext1)", hresult, ERROR_SUCCESS);
		goto cleanup;
	}

	ZeroMemory(&threading, sizeof(threading));
	hresult = ID3D11Device1_CheckFeatureSupport(renderer->device,
												D3D11_FEATURE_THREADING,
												&threading,
												sizeof(threading));
	if (FAILED(hresult))
	{
		silk_debug_report_failure("CheckFeatureSupport(D3D11_FEATURE_THREADING)", hresult, ERROR_SUCCESS);
	}
	else
	{
		SILK_DEBUG_LOG("D3D11 threading caps: DriverConcurrentCreates=%u DriverCommandLists=%u; immediate context remains renderer-thread owned.\n",
					   (unsigned int)threading.DriverConcurrentCreates,
					   (unsigned int)threading.DriverCommandLists);
	}

	hresult = ID3D11Device1_CheckFormatSupport(renderer->device, DXGI_FORMAT_R8G8B8A8_UNORM, &format_support);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CheckFormatSupport(R8G8B8A8_UNORM)", hresult);
		goto cleanup;
	}
	if ((format_support & D3D11_FORMAT_SUPPORT_RENDER_TARGET) == 0u)
	{
		silk_debug_report_failure("R8G8B8A8_UNORM render-target support", E_FAIL, ERROR_SUCCESS);
		goto cleanup;
	}

	SILK_DEBUG_LOG("D3D device ready: Feature Level 11_1, R8G8B8A8_UNORM render target support=0x%08x.\n",
				   format_support);
	success = 1;

cleanup:
	if (base_context != NULL)
		ID3D11DeviceContext_Release(base_context);
	if (base_device != NULL)
		ID3D11Device_Release(base_device);

	return success;
}

static int silk_renderer_create_swap_chain(SilkRenderer *renderer)
{
	IDXGIFactory2 *factory = NULL;
	DXGI_SWAP_CHAIN_DESC1 description;
	RECT client_rect;
	HRESULT hresult;

	if (!GetClientRect(renderer->window, &client_rect))
	{
		silk_debug_report_failure("GetClientRect", E_FAIL, GetLastError());
		return 0;
	}

	renderer->width = (UINT)(client_rect.right - client_rect.left);
	renderer->height = (UINT)(client_rect.bottom - client_rect.top);
	if (renderer->width == 0u || renderer->height == 0u)
	{
		silk_debug_report_failure("Initial client size must be non-zero", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	hresult = CreateDXGIFactory1(&IID_IDXGIFactory2, (void **)&factory);
	if (FAILED(hresult))
	{
		silk_debug_report_failure("CreateDXGIFactory1(IDXGIFactory2)", hresult, ERROR_SUCCESS);
		return 0;
	}

	ZeroMemory(&description, sizeof(description));
	description.Width = renderer->width;
	description.Height = renderer->height;
	description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	description.SampleDesc.Count = 1u;
	description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	description.BufferCount = 2u;
	description.Scaling = DXGI_SCALING_STRETCH;
	description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
	description.AlphaMode = DXGI_ALPHA_MODE_IGNORE;

	hresult = IDXGIFactory2_CreateSwapChainForHwnd(factory,
												   (IUnknown *)renderer->device,
												   renderer->window,
												   &description,
												   NULL,
												   NULL,
												   &renderer->swap_chain);
	if (FAILED(hresult))
	{
		silk_debug_report_failure("IDXGIFactory2::CreateSwapChainForHwnd", hresult, ERROR_SUCCESS);
		IDXGIFactory2_Release(factory);
		return 0;
	}

	hresult = IDXGIFactory_MakeWindowAssociation((IDXGIFactory *)factory, renderer->window, DXGI_MWA_NO_ALT_ENTER);
	if (FAILED(hresult))
	{
		silk_debug_report_failure("IDXGIFactory::MakeWindowAssociation", hresult, ERROR_SUCCESS);
		IDXGIFactory2_Release(factory);
		return 0;
	}

	IDXGIFactory2_Release(factory);
	return 1;
}

static int silk_renderer_create_render_target(SilkRenderer *renderer)
{
	ID3D11Texture2D *back_buffer = NULL;
	HRESULT hresult;

	hresult = IDXGISwapChain1_GetBuffer(renderer->swap_chain,
											0u,
										&IID_ID3D11Texture2D,
										(void **)&back_buffer);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "IDXGISwapChain1::GetBuffer(back buffer)", hresult);
		return 0;
	}

	hresult = ID3D11Device1_CreateRenderTargetView(renderer->device,
												   (ID3D11Resource *)back_buffer,
												   NULL,
												   &renderer->render_target_view);
	ID3D11Texture2D_Release(back_buffer);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "ID3D11Device1::CreateRenderTargetView", hresult);
		return 0;
	}

	return 1;
}

static int silk_renderer_create_depth_target(SilkRenderer *renderer)
{
	D3D11_TEXTURE2D_DESC texture_description;
	HRESULT hresult;

	ZeroMemory(&texture_description, sizeof(texture_description));
	texture_description.Width = renderer->width;
	texture_description.Height = renderer->height;
	texture_description.MipLevels = 1u;
	texture_description.ArraySize = 1u;
	texture_description.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	texture_description.SampleDesc.Count = 1u;
	texture_description.Usage = D3D11_USAGE_DEFAULT;
	texture_description.BindFlags = D3D11_BIND_DEPTH_STENCIL;

	hresult = ID3D11Device1_CreateTexture2D(
		renderer->device,
		&texture_description,
		NULL,
		&renderer->depth_stencil_texture);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateTexture2D(D24_UNORM_S8_UINT depth target)", hresult);
		return 0;
	}

	hresult = ID3D11Device1_CreateDepthStencilView(
		renderer->device,
		(ID3D11Resource *)renderer->depth_stencil_texture,
		NULL,
		&renderer->depth_stencil_view);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateDepthStencilView(scene depth target)", hresult);
		return 0;
	}

	return 1;
}

int silk_renderer_initialize(
	SilkRenderer *renderer,
	HWND window,
	const SilkSceneGeometry *scene)
{
	if (renderer == NULL || window == NULL || scene == NULL || !silk_scene_validate_geometry(scene))
	{
		silk_debug_report_failure("silk_renderer_initialize arguments or scene", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	ZeroMemory(renderer, sizeof(*renderer));
	renderer->window = window;

	if (!silk_renderer_create_device(renderer))
		goto failure;
	if (!silk_renderer_create_swap_chain(renderer))
		goto failure;
	if (!silk_renderer_create_render_target(renderer))
		goto failure;
	if (!silk_renderer_create_depth_target(renderer))
		goto failure;
	if (!silk_renderer_create_solid_pipeline(renderer))
		goto failure;
	if (!silk_renderer_create_debug_meshes(renderer, scene))
		goto failure;

	renderer->resize_pending = 0;
	renderer->initialized = 1;
	return 1;

failure:
	silk_renderer_destroy(renderer);
	return 0;
}

int silk_renderer_apply_pending_resize(SilkRenderer *renderer)
{
	HRESULT hresult;
	UINT width;
	UINT height;

	if (renderer == NULL || !renderer->initialized)
		return 0;
	if (!renderer->resize_pending)
		return 1;

	width = renderer->pending_width;
	height = renderer->pending_height;
	if (width == 0u || height == 0u)
	{
		renderer->resize_pending = 0;
		return 1;
	}
	if (width == renderer->width && height == renderer->height)
	{
		renderer->resize_pending = 0;
		return 1;
	}

	ID3D11DeviceContext1_ClearState(renderer->context);
	if (renderer->render_target_view != NULL)
	{
		ID3D11RenderTargetView_Release(renderer->render_target_view);
		renderer->render_target_view = NULL;
	}
	if (renderer->depth_stencil_view != NULL)
	{
		ID3D11DepthStencilView_Release(renderer->depth_stencil_view);
		renderer->depth_stencil_view = NULL;
	}
	if (renderer->depth_stencil_texture != NULL)
	{
		ID3D11Texture2D_Release(renderer->depth_stencil_texture);
		renderer->depth_stencil_texture = NULL;
	}

	hresult = IDXGISwapChain1_ResizeBuffers(renderer->swap_chain,
												0u,
												width,
												height,
												DXGI_FORMAT_UNKNOWN,
												0u);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "IDXGISwapChain1::ResizeBuffers", hresult);
		return 0;
	}

	renderer->width = width;
	renderer->height = height;
	if (!silk_renderer_create_render_target(renderer) ||
		!silk_renderer_create_depth_target(renderer))
		return 0;

	renderer->resize_pending = 0;
	return 1;
}

static int silk_renderer_update_one_stocking_mesh(
	SilkRenderer *renderer,
	SilkRendererDebugMesh *destination,
	const SilkStockingMesh *source)
{
	SilkRendererDebugVertex *vertices;
	D3D11_MAPPED_SUBRESOURCE mapped;
	size_t vertex_index;
	HRESULT hresult;

	if (renderer == NULL ||
		destination == NULL ||
		source == NULL ||
		renderer->context == NULL ||
		destination->vertex_buffer == NULL ||
		destination->dynamic_vertex_buffer != 1 ||
		destination->vertex_count != source->vertex_count ||
		source->positions == NULL ||
		source->normals == NULL)
	{
		silk_debug_report_failure("dynamic stocking vertex stream state", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	for (vertex_index = 0u; vertex_index < source->vertex_count; ++vertex_index)
	{
		const SilkVec3 position = source->positions[vertex_index];
		const SilkVec3 normal = source->normals[vertex_index];

		if (!isfinite((double)position.x) ||
			!isfinite((double)position.y) ||
			!isfinite((double)position.z) ||
			!isfinite((double)normal.x) ||
			!isfinite((double)normal.y) ||
			!isfinite((double)normal.z))
		{
			silk_debug_report_failure("dynamic stocking vertex finite validation", E_FAIL, ERROR_SUCCESS);
			return 0;
		}
	}

	ZeroMemory(&mapped, sizeof(mapped));
	hresult = ID3D11DeviceContext1_Map(
		renderer->context,
		(ID3D11Resource *)destination->vertex_buffer,
		0u,
		D3D11_MAP_WRITE_DISCARD,
		0u,
		&mapped);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "Map(dynamic stocking vertex buffer)", hresult);
		return 0;
	}
	if (mapped.pData == NULL)
	{
		ID3D11DeviceContext1_Unmap(
			renderer->context,
			(ID3D11Resource *)destination->vertex_buffer,
			0u);
		silk_debug_report_failure("Map(dynamic stocking vertex buffer) returned null data", E_FAIL, ERROR_SUCCESS);
		return 0;
	}

	vertices = (SilkRendererDebugVertex *)mapped.pData;
	for (vertex_index = 0u; vertex_index < source->vertex_count; ++vertex_index)
	{
		vertices[vertex_index].position = source->positions[vertex_index];
		vertices[vertex_index].normal = source->normals[vertex_index];
	}

	ID3D11DeviceContext1_Unmap(
		renderer->context,
		(ID3D11Resource *)destination->vertex_buffer,
		0u);
	return 1;
}

int silk_renderer_update_stocking_meshes(
	SilkRenderer *renderer,
	const SilkSceneGeometry *scene)
{
	if (renderer == NULL ||
		scene == NULL ||
		!renderer->initialized ||
		scene->initialized != 1)
	{
		silk_debug_report_failure("silk_renderer_update_stocking_meshes arguments or scene", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	return silk_renderer_update_one_stocking_mesh(
			renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_STOCKING_LEFT_INDEX], &scene->stockings[0]) &&
		silk_renderer_update_one_stocking_mesh(
			renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_STOCKING_RIGHT_INDEX], &scene->stockings[1]);
}


static int silk_renderer_update_one_geometry_mesh(
	SilkRenderer *renderer,
	SilkRendererDebugMesh *destination,
	const SilkGeometryMesh *source)
{
	SilkRendererDebugVertex *vertices;
	D3D11_MAPPED_SUBRESOURCE mapped;
	size_t vertex_index;
	HRESULT hresult;
	if (renderer == NULL || destination == NULL || source == NULL ||
		renderer->context == NULL || destination->vertex_buffer == NULL ||
		destination->dynamic_vertex_buffer != 1 ||
		destination->vertex_count != source->vertex_count ||
		source->positions == NULL || source->normals == NULL)
	{
		silk_debug_report_failure("dynamic geometry vertex stream state", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}
	for (vertex_index = 0u; vertex_index < source->vertex_count; ++vertex_index)
	{
		const SilkVec3 position = source->positions[vertex_index];
		const SilkVec3 normal = source->normals[vertex_index];
		if (!isfinite((double)position.x) || !isfinite((double)position.y) ||
			!isfinite((double)position.z) || !isfinite((double)normal.x) ||
			!isfinite((double)normal.y) || !isfinite((double)normal.z))
		{
			silk_debug_report_failure("dynamic geometry vertex finite validation", E_FAIL, ERROR_SUCCESS);
			return 0;
		}
	}
	ZeroMemory(&mapped, sizeof(mapped));
	hresult = ID3D11DeviceContext1_Map(renderer->context,
		(ID3D11Resource *)destination->vertex_buffer, 0u,
		D3D11_MAP_WRITE_DISCARD, 0u, &mapped);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "Map(dynamic geometry vertex buffer)", hresult);
		return 0;
	}
	if (mapped.pData == NULL)
	{
		ID3D11DeviceContext1_Unmap(renderer->context,
			(ID3D11Resource *)destination->vertex_buffer, 0u);
		silk_debug_report_failure("Map(dynamic geometry vertex buffer) returned null data", E_FAIL, ERROR_SUCCESS);
		return 0;
	}
	vertices = (SilkRendererDebugVertex *)mapped.pData;
	for (vertex_index = 0u; vertex_index < source->vertex_count; ++vertex_index)
	{
		vertices[vertex_index].position = source->positions[vertex_index];
		vertices[vertex_index].normal = source->normals[vertex_index];
	}
	ID3D11DeviceContext1_Unmap(renderer->context,
		(ID3D11Resource *)destination->vertex_buffer, 0u);
	return 1;
}

int silk_renderer_update_leg_skin_meshes(
	SilkRenderer *renderer,
	const SilkSceneGeometry *scene)
{
	if (renderer == NULL || scene == NULL ||
		!renderer->initialized || scene->initialized != 1)
	{
		silk_debug_report_failure("silk_renderer_update_leg_skin_meshes arguments or scene",
			E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	return silk_renderer_update_one_geometry_mesh(
			renderer, &renderer->debug_meshes[2], &scene->leg_skin[0]) &&
		silk_renderer_update_one_geometry_mesh(
			renderer, &renderer->debug_meshes[3], &scene->leg_skin[1]);
}

int silk_renderer_update_skirt_meshes(
	SilkRenderer *renderer,
	const SilkSceneGeometry *scene)
{
	if (renderer == NULL || scene == NULL ||
		!renderer->initialized || scene->initialized != 1)
	{
		silk_debug_report_failure("silk_renderer_update_skirt_meshes arguments or scene",
			E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}
	return silk_renderer_update_one_geometry_mesh(renderer,
			&renderer->debug_meshes[SILK_RENDERER_DEBUG_SKIRT_OUTER_INDEX],
			&scene->skirt_simulation.render_mesh) &&
		silk_renderer_update_one_geometry_mesh(renderer,
			&renderer->debug_meshes[SILK_RENDERER_DEBUG_SKIRT_HEM_INDEX],
			&scene->skirt_simulation.hem_facing_mesh);
}

int silk_renderer_draw_frame(SilkRenderer *renderer, const SilkCamera *camera)
{
	const FLOAT clear_color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
	const UINT vertex_stride = (UINT)sizeof(SilkRendererDebugVertex);
	const UINT vertex_offset = 0u;
	D3D11_VIEWPORT viewport;
	SilkRendererDebugConstants constants;
	UINT mesh_index;
	HRESULT hresult;

	if (renderer == NULL ||
		camera == NULL ||
		!renderer->initialized ||
		renderer->render_target_view == NULL ||
		renderer->depth_stencil_view == NULL ||
		renderer->solid_blend_state == NULL ||
		renderer->solid_vertex_shader == NULL ||
		renderer->solid_pixel_shader == NULL ||
		renderer->solid_input_layout == NULL ||
		renderer->solid_constants == NULL)
	{
		silk_debug_report_failure("silk_renderer_draw_frame state", E_FAIL, ERROR_SUCCESS);
		return 0;
	}

	ZeroMemory(&viewport, sizeof(viewport));
	viewport.Width = (FLOAT)renderer->width;
	viewport.Height = (FLOAT)renderer->height;
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;
	if (!silk_camera_build_orthographic_mvp(
			camera,
			(float)renderer->width / (float)renderer->height,
			SILK_CAMERA_RENDER_NEAR_PLANE,
			SILK_CAMERA_RENDER_FAR_PLANE,
			constants.mvp))
	{
		silk_debug_report_failure("Build orthographic camera MVP", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	ID3D11DeviceContext1_OMSetRenderTargets(
		renderer->context,
		1u,
		&renderer->render_target_view,
		renderer->depth_stencil_view);
	ID3D11DeviceContext1_RSSetViewports(renderer->context, 1u, &viewport);
	ID3D11DeviceContext1_RSSetState(renderer->context, renderer->solid_rasterizer_state);
	ID3D11DeviceContext1_OMSetDepthStencilState(renderer->context, renderer->solid_depth_state, 0u);
	ID3D11DeviceContext1_OMSetBlendState(renderer->context, renderer->solid_blend_state, NULL, 0xffffffffu);
	ID3D11DeviceContext1_IASetInputLayout(renderer->context, renderer->solid_input_layout);
	ID3D11DeviceContext1_IASetPrimitiveTopology(renderer->context, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	ID3D11DeviceContext1_VSSetShader(renderer->context, renderer->solid_vertex_shader, NULL, 0u);
	ID3D11DeviceContext1_PSSetShader(renderer->context, renderer->solid_pixel_shader, NULL, 0u);
	ID3D11DeviceContext1_ClearRenderTargetView(renderer->context, renderer->render_target_view, clear_color);
	ID3D11DeviceContext1_ClearDepthStencilView(
		renderer->context,
		renderer->depth_stencil_view,
		D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL,
		1.0f,
		0u);

	for (mesh_index = 0u; mesh_index < SILK_RENDERER_DEBUG_MESH_COUNT; ++mesh_index)
	{
		const SilkRendererDebugMesh *mesh = &renderer->debug_meshes[mesh_index];
		ID3D11Buffer *constant_buffers[1];
		ID3D11Buffer *vertex_buffers[1];
		D3D11_MAPPED_SUBRESOURCE mapped;
		UINT index_count;

		if (mesh->vertex_buffer == NULL || mesh->index_buffer == NULL || mesh->index_count == 0u)
		{
			silk_debug_report_failure("solid diagnostic mesh resources", E_FAIL, ERROR_SUCCESS);
			return 0;
		}

		memcpy(constants.tint, mesh->tint, sizeof(constants.tint));
		hresult = ID3D11DeviceContext1_Map(
			renderer->context,
			(ID3D11Resource *)renderer->solid_constants,
			0u,
			D3D11_MAP_WRITE_DISCARD,
			0u,
			&mapped);
		if (FAILED(hresult))
		{
			silk_renderer_report_failure(renderer, "Map(solid diagnostic constants)", hresult);
			return 0;
		}
		memcpy(mapped.pData, &constants, sizeof(constants));
		ID3D11DeviceContext1_Unmap(
			renderer->context,
			(ID3D11Resource *)renderer->solid_constants,
			0u);

		constant_buffers[0] = renderer->solid_constants;
		vertex_buffers[0] = mesh->vertex_buffer;
		ID3D11DeviceContext1_VSSetConstantBuffers(renderer->context, 0u, 1u, constant_buffers);
		ID3D11DeviceContext1_PSSetConstantBuffers(renderer->context, 0u, 1u, constant_buffers);
		ID3D11DeviceContext1_IASetVertexBuffers(
			renderer->context,
			0u,
			1u,
			vertex_buffers,
			&vertex_stride,
			&vertex_offset);
		ID3D11DeviceContext1_IASetIndexBuffer(
			renderer->context,
			mesh->index_buffer,
			DXGI_FORMAT_R32_UINT,
			0u);
		index_count = mesh->index_count;
		ID3D11DeviceContext1_DrawIndexed(renderer->context, index_count, 0u, 0);
	}

	hresult = IDXGISwapChain1_Present(renderer->swap_chain, 1u, 0u);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "IDXGISwapChain1::Present", hresult);
		return 0;
	}

	return 1;
}

void silk_renderer_destroy(SilkRenderer *renderer)
{
	UINT mesh_index;

	if (renderer == NULL)
		return;

	if (renderer->context != NULL)
		ID3D11DeviceContext1_ClearState(renderer->context);

	for (mesh_index = 0u; mesh_index < SILK_RENDERER_DEBUG_MESH_COUNT; ++mesh_index)
		silk_renderer_debug_mesh_destroy(&renderer->debug_meshes[mesh_index]);

	if (renderer->solid_depth_state != NULL)
		ID3D11DepthStencilState_Release(renderer->solid_depth_state);
	if (renderer->solid_blend_state != NULL)
		ID3D11BlendState_Release(renderer->solid_blend_state);
	if (renderer->solid_rasterizer_state != NULL)
		ID3D11RasterizerState_Release(renderer->solid_rasterizer_state);
	if (renderer->solid_constants != NULL)
		ID3D11Buffer_Release(renderer->solid_constants);
	if (renderer->solid_input_layout != NULL)
		ID3D11InputLayout_Release(renderer->solid_input_layout);
	if (renderer->solid_pixel_shader != NULL)
		ID3D11PixelShader_Release(renderer->solid_pixel_shader);
	if (renderer->solid_vertex_shader != NULL)
		ID3D11VertexShader_Release(renderer->solid_vertex_shader);
	if (renderer->depth_stencil_view != NULL)
		ID3D11DepthStencilView_Release(renderer->depth_stencil_view);
	if (renderer->depth_stencil_texture != NULL)
		ID3D11Texture2D_Release(renderer->depth_stencil_texture);
	if (renderer->render_target_view != NULL)
		ID3D11RenderTargetView_Release(renderer->render_target_view);
	if (renderer->swap_chain != NULL)
		IDXGISwapChain1_Release(renderer->swap_chain);
	if (renderer->context != NULL)
		ID3D11DeviceContext1_Release(renderer->context);
	if (renderer->device != NULL)
		ID3D11Device1_Release(renderer->device);

	ZeroMemory(renderer, sizeof(*renderer));
}
