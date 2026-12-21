#include "renderer.h"
#include "silk_math.h"
#include "resources.h"
#include "debug.h"
#include "wool.h"

#include <limits.h>
#include <float.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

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
	float body_rotation[16];
	float tint[4];
} SilkRendererDebugConstants;

typedef struct SilkRendererSkirtConstants
{
	float mvp[16];
	float view_direction[4];
	float key_light_direction[4];
	float fill_light_direction[4];
} SilkRendererSkirtConstants;

typedef struct SilkRendererBriefsConstants
{
	float mvp[16];
	float body_rotation[16];
	float view_direction[4];
	float key_light_direction[4];
	float fill_light_direction[4];
} SilkRendererBriefsConstants;

typedef struct SilkRendererUvVertex
{
	float uv[2];
} SilkRendererUvVertex;

typedef struct SilkRendererTorsoVertex
{
	float uv[2];
	float height_above_band;
} SilkRendererTorsoVertex;

typedef struct SilkRendererHosieryVertex
{
	float uv[2];
	SilkVec3 rest_wale;
	SilkVec3 rest_position;
	float stretch;
} SilkRendererHosieryVertex;

typedef struct SilkRendererHosieryConstants
{
	float mvp[16];
	float view_direction[4];
	float key_light_direction[4];
	float edge_light_direction[4];
	float phase[4];
} SilkRendererHosieryConstants;

typedef struct SilkRendererSkinConstants
{
	float mvp[16];
	float yarn_light_matrix[16];
	float body_rotation[16];
	float view_direction[4];
	float skin_parameters[4];
} SilkRendererSkinConstants;

typedef struct SilkRendererHosieryShadowConstants
{
	float light_mvp[16];
} SilkRendererHosieryShadowConstants;

_Static_assert(sizeof(SilkVec3) == 3u * sizeof(float), "SilkVec3 must match the HLSL float3 input layout.");
_Static_assert(sizeof(SilkRendererDebugVertex) == 6u * sizeof(float), "Diagnostic vertex stride must match POSITION/NORMAL float3 inputs.");
_Static_assert(sizeof(SilkRendererUvVertex) == 2u * sizeof(float), "UV vertex stride must match TEXCOORD0 float2 inputs.");
_Static_assert(offsetof(SilkRendererSkirtConstants, view_direction) == 16u * sizeof(float), "Skirt view direction must match HLSL cbuffer packing.");
_Static_assert(offsetof(SilkRendererSkirtConstants, key_light_direction) == 20u * sizeof(float), "Skirt key light must match HLSL cbuffer packing.");
_Static_assert(offsetof(SilkRendererSkirtConstants, fill_light_direction) == 24u * sizeof(float), "Skirt fill light must match HLSL cbuffer packing.");
_Static_assert(sizeof(SilkRendererSkirtConstants) == 28u * sizeof(float), "Skirt material constants must be 112 bytes.");
_Static_assert(offsetof(SilkRendererBriefsConstants, body_rotation) == 16u * sizeof(float), "Briefs body rotation must match HLSL cbuffer packing.");
_Static_assert(offsetof(SilkRendererBriefsConstants, view_direction) == 32u * sizeof(float), "Briefs view direction must match HLSL cbuffer packing.");
_Static_assert(offsetof(SilkRendererBriefsConstants, key_light_direction) == 36u * sizeof(float), "Briefs key light must match HLSL cbuffer packing.");
_Static_assert(offsetof(SilkRendererBriefsConstants, fill_light_direction) == 40u * sizeof(float), "Briefs fill light must match HLSL cbuffer packing.");
_Static_assert(sizeof(SilkRendererBriefsConstants) == 44u * sizeof(float), "Briefs material constants must be 176 bytes.");
_Static_assert(sizeof(SilkRendererHosieryVertex) == 9u * sizeof(float), "Hosiery attribute stride must match UV/rest-wale/rest-position/stretch.");
_Static_assert(sizeof(SilkRendererUvVertex) == 2u * sizeof(float), "UV vertex stream must match TEXCOORD0 float2.");
_Static_assert(offsetof(SilkRendererTorsoVertex, height_above_band) == 2u * sizeof(float), "Torso height stream must match TEXCOORD1 float.");
_Static_assert(sizeof(SilkRendererTorsoVertex) == 3u * sizeof(float), "Torso UV/height stream must be 12 bytes.");
_Static_assert(offsetof(SilkRendererSkinConstants, yarn_light_matrix) == 16u * sizeof(float), "Skin light matrix must match HLSL packing.");
_Static_assert(offsetof(SilkRendererSkinConstants, body_rotation) == 32u * sizeof(float), "Skin body rotation must match HLSL packing.");
_Static_assert(offsetof(SilkRendererSkinConstants, view_direction) == 48u * sizeof(float), "Skin view direction must match HLSL packing.");
_Static_assert(offsetof(SilkRendererSkinConstants, skin_parameters) == 52u * sizeof(float), "Skin map parameters must match HLSL packing.");
_Static_assert(sizeof(SilkRendererSkinConstants) == 56u * sizeof(float), "Skin constants must be 224 bytes.");
_Static_assert(offsetof(SilkRendererHosieryVertex, rest_wale) == 2u * sizeof(float), "Hosiery rest-wale offset must match TEXCOORD1.");
_Static_assert(offsetof(SilkRendererHosieryVertex, rest_position) == 5u * sizeof(float), "Hosiery rest-position offset must match TEXCOORD2.");
_Static_assert(offsetof(SilkRendererHosieryVertex, stretch) == 8u * sizeof(float), "Hosiery stretch offset must match TEXCOORD3.");
_Static_assert(offsetof(SilkRendererHosieryConstants, view_direction) == 16u * sizeof(float), "Hosiery view direction must match HLSL packing.");
_Static_assert(offsetof(SilkRendererHosieryConstants, key_light_direction) == 20u * sizeof(float), "Hosiery key light must match HLSL packing.");
_Static_assert(offsetof(SilkRendererHosieryConstants, edge_light_direction) == 24u * sizeof(float), "Hosiery edge light must match HLSL packing.");
_Static_assert(offsetof(SilkRendererHosieryConstants, phase) == 28u * sizeof(float), "Hosiery phase must match HLSL packing.");
_Static_assert(sizeof(SilkRendererHosieryConstants) == 32u * sizeof(float), "Hosiery constant buffer must be 128 bytes.");
_Static_assert(sizeof(SilkRendererHosieryShadowConstants) == 16u * sizeof(float), "Hosiery shadow constant buffer must be 64 bytes.");
_Static_assert(offsetof(SilkRendererDebugVertex, normal) == 3u * sizeof(float), "Diagnostic NORMAL offset must follow POSITION.");
_Static_assert(offsetof(SilkRendererDebugConstants, body_rotation) == 16u * sizeof(float), "Diagnostic body rotation must match HLSL packing.");
_Static_assert(offsetof(SilkRendererDebugConstants, tint) == 32u * sizeof(float), "Diagnostic tint offset must match the HLSL cbuffer register boundary.");
_Static_assert(sizeof(SilkRendererDebugConstants) == 36u * sizeof(float), "Diagnostic constant buffer must match the 144-byte HLSL layout.");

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
	if (mesh->hosiery_vertex_buffer != NULL)
		ID3D11Buffer_Release(mesh->hosiery_vertex_buffer);
	if (mesh->uv_vertex_buffer != NULL)
		ID3D11Buffer_Release(mesh->uv_vertex_buffer);
	if (mesh->torso_vertex_buffer != NULL)
		ID3D11Buffer_Release(mesh->torso_vertex_buffer);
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

static int silk_renderer_create_uv_vertex_buffer(
	SilkRenderer *renderer,
	SilkRendererDebugMesh *destination,
	const SilkGeometryMesh *source)
{
	SilkRendererUvVertex *vertices = NULL;
	D3D11_BUFFER_DESC buffer_description;
	D3D11_SUBRESOURCE_DATA initial_data;
	size_t vertex_index;
	size_t vertex_size_bytes;
	HRESULT hresult;

	if (renderer == NULL || renderer->device == NULL ||
		destination == NULL || source == NULL ||
		source->uvs == NULL || source->vertex_count == 0u ||
		source->vertex_count > (size_t)(UINT_MAX / sizeof(*vertices)))
	{
		silk_debug_report_failure("UV vertex stream arguments or size", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}
	vertex_size_bytes = source->vertex_count * sizeof(*vertices);
	vertices = (SilkRendererUvVertex *)malloc(vertex_size_bytes);
	if (vertices == NULL)
	{
		silk_debug_report_failure("Allocate UV vertex stream", E_OUTOFMEMORY, ERROR_SUCCESS);
		return 0;
	}
	for (vertex_index = 0u; vertex_index < source->vertex_count; ++vertex_index)
	{
		const float u = source->uvs[2u * vertex_index];
		const float v = source->uvs[2u * vertex_index + 1u];
		if (!isfinite((double)u) || !isfinite((double)v))
		{
			free(vertices);
			silk_debug_report_failure("UV finite validation", E_FAIL, ERROR_SUCCESS);
			return 0;
		}
		vertices[vertex_index].uv[0] = u;
		vertices[vertex_index].uv[1] = v;
	}

	ZeroMemory(&buffer_description, sizeof(buffer_description));
	buffer_description.ByteWidth = (UINT)vertex_size_bytes;
	buffer_description.Usage = D3D11_USAGE_IMMUTABLE;
	buffer_description.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	ZeroMemory(&initial_data, sizeof(initial_data));
	initial_data.pSysMem = vertices;
	hresult = ID3D11Device1_CreateBuffer(
		renderer->device,
		&buffer_description,
		&initial_data,
		&destination->uv_vertex_buffer);
	free(vertices);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateBuffer(immutable UV vertex stream)", hresult);
		return 0;
	}
	return 1;
}

static int silk_renderer_create_torso_vertex_buffer(
	SilkRenderer *renderer,
	SilkRendererDebugMesh *destination,
	const SilkGeometryMesh *source,
	const float *height_above_band,
	size_t height_above_band_count)
{
	SilkRendererTorsoVertex *vertices = NULL;
	D3D11_BUFFER_DESC buffer_description;
	D3D11_SUBRESOURCE_DATA initial_data;
	size_t vertex_index;
	size_t vertex_size_bytes;
	HRESULT hresult;

	if (renderer == NULL || renderer->device == NULL || destination == NULL ||
		source == NULL || source->uvs == NULL || source->vertex_count == 0u ||
		source->vertex_count > (size_t)(UINT_MAX / sizeof(*vertices)) ||
		(height_above_band == NULL && height_above_band_count != 0u) ||
		(height_above_band != NULL && height_above_band_count != source->vertex_count))
	{
		silk_debug_report_failure("Torso skin vertex stream arguments or size", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	vertex_size_bytes = source->vertex_count * sizeof(*vertices);
	vertices = (SilkRendererTorsoVertex *)malloc(vertex_size_bytes);
	if (vertices == NULL)
	{
		silk_debug_report_failure("Allocate torso skin vertex stream", E_OUTOFMEMORY, ERROR_SUCCESS);
		return 0;
	}

	for (vertex_index = 0u; vertex_index < source->vertex_count; ++vertex_index)
	{
		const float u = source->uvs[2u * vertex_index];
		const float v = source->uvs[2u * vertex_index + 1u];
		const float belt_distance = height_above_band != NULL ? height_above_band[vertex_index] : 0.0f;

		if (!isfinite((double)u) || !isfinite((double)v) || !isfinite((double)belt_distance))
		{
			free(vertices);
			silk_debug_report_failure("Torso skin UV/height finite validation", E_FAIL, ERROR_SUCCESS);
			return 0;
		}
		vertices[vertex_index].uv[0] = u;
		vertices[vertex_index].uv[1] = v;
		vertices[vertex_index].height_above_band = belt_distance;
	}

	ZeroMemory(&buffer_description, sizeof(buffer_description));
	buffer_description.ByteWidth = (UINT)vertex_size_bytes;
	buffer_description.Usage = D3D11_USAGE_IMMUTABLE;
	buffer_description.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	ZeroMemory(&initial_data, sizeof(initial_data));
	initial_data.pSysMem = vertices;
	hresult = ID3D11Device1_CreateBuffer(
		renderer->device,
		&buffer_description,
		&initial_data,
		&destination->torso_vertex_buffer);
	free(vertices);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateBuffer(immutable torso skin UV/height stream)", hresult);
		return 0;
	}
	return 1;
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

	if (!silk_renderer_debug_upload_mesh(
			renderer,
			destination,
			source->positions,
			source->normals,
			source->indices,
			source->vertex_count,
			source->index_count,
			tint,
			1))
		return 0;
	if (!silk_renderer_create_uv_vertex_buffer(renderer, destination, source))
	{
		silk_renderer_debug_mesh_destroy(destination);
		return 0;
	}
	return 1;
}

static int silk_renderer_create_hosiery_vertex_buffer(
	SilkRenderer *renderer,
	SilkRendererDebugMesh *destination,
	const SilkStockingMesh *source)
{
	SilkRendererHosieryVertex *vertices = NULL;
	D3D11_BUFFER_DESC buffer_description;
	D3D11_SUBRESOURCE_DATA initial_data;
	size_t vertex_index;
	size_t vertex_size_bytes;
	HRESULT hresult;

	if (renderer == NULL || destination == NULL || source == NULL ||
		source->uvs == NULL || source->rest_wale == NULL ||
		source->rest_positions == NULL || source->stretch == NULL ||
		source->vertex_count == 0u ||
		source->vertex_count > (size_t)(UINT_MAX / sizeof(*vertices)))
	{
		silk_debug_report_failure("Hosiery attribute stream arguments or size", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}
	vertex_size_bytes = source->vertex_count * sizeof(*vertices);
	vertices = (SilkRendererHosieryVertex *)malloc(vertex_size_bytes);
	if (vertices == NULL)
	{
		silk_debug_report_failure("Allocate hosiery attribute stream", E_OUTOFMEMORY, ERROR_SUCCESS);
		return 0;
	}
	for (vertex_index = 0u; vertex_index < source->vertex_count; ++vertex_index)
	{
		const SilkVec3 rest_wale = source->rest_wale[vertex_index];
		const SilkVec3 rest_position = source->rest_positions[vertex_index];
		const float u = source->uvs[2u * vertex_index];
		const float v = source->uvs[2u * vertex_index + 1u];
		const float stretch = source->stretch[vertex_index];

		if (!isfinite((double)u) || !isfinite((double)v) ||
			!isfinite((double)rest_wale.x) || !isfinite((double)rest_wale.y) ||
			!isfinite((double)rest_wale.z) ||
			!isfinite((double)rest_position.x) || !isfinite((double)rest_position.y) ||
			!isfinite((double)rest_position.z) || !isfinite((double)stretch))
		{
			free(vertices);
			silk_debug_report_failure("Hosiery attribute stream finite validation", E_FAIL, ERROR_SUCCESS);
			return 0;
		}
		vertices[vertex_index].uv[0] = u;
		vertices[vertex_index].uv[1] = v;
		vertices[vertex_index].rest_wale = rest_wale;
		vertices[vertex_index].rest_position = rest_position;
		vertices[vertex_index].stretch = stretch;
	}

	ZeroMemory(&buffer_description, sizeof(buffer_description));
	buffer_description.ByteWidth = (UINT)vertex_size_bytes;
	buffer_description.Usage = D3D11_USAGE_DYNAMIC;
	buffer_description.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	buffer_description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	ZeroMemory(&initial_data, sizeof(initial_data));
	initial_data.pSysMem = vertices;
	hresult = ID3D11Device1_CreateBuffer(
		renderer->device,
		&buffer_description,
		&initial_data,
		&destination->hosiery_vertex_buffer);
	free(vertices);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateBuffer(dynamic hosiery attributes)", hresult);
		return 0;
	}
	return 1;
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

	if (!silk_renderer_debug_upload_mesh(
			renderer,
			destination,
			source->positions,
			source->normals,
			source->indices,
			source->vertex_count,
			source->index_count,
			tint,
			1))
		return 0;
	if (!silk_renderer_create_hosiery_vertex_buffer(renderer, destination, source))
	{
		silk_renderer_debug_mesh_destroy(destination);
		return 0;
	}
	return 1;
}

static int silk_renderer_read_shader_blob(
	const wchar_t *path,
	const char *operation,
	void **result_data,
	SIZE_T *result_size)
{
	wchar_t absolute_path[32768];
	wchar_t *module_path = NULL;
	wchar_t *backslash;
	wchar_t *forwardslash;
	size_t module_capacity = 512u;
	size_t directory_length;
	size_t relative_length;
	DWORD module_length = 0u;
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
	for (;;)
	{
		wchar_t *resized_path;
		if (module_capacity > 32768u)
		{
			silk_debug_report_failure("GetModuleFileNameW(shader path) exceeded Win32 path limit",
				HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER), ERROR_INSUFFICIENT_BUFFER);
			return 0;
		}
		resized_path = (wchar_t *)realloc(module_path, module_capacity * sizeof(*module_path));
		if (resized_path == NULL)
		{
			free(module_path);
			silk_debug_report_failure("Allocate executable path buffer", E_OUTOFMEMORY, ERROR_SUCCESS);
			return 0;
		}
		module_path = resized_path;
		module_length = GetModuleFileNameW(NULL, module_path, (DWORD)module_capacity);
		if (module_length == 0u)
		{
			DWORD error_code = GetLastError();
			free(module_path);
			silk_debug_report_failure("GetModuleFileNameW(shader executable path)",
				HRESULT_FROM_WIN32(error_code), error_code);
			return 0;
		}
		if ((size_t)module_length < module_capacity)
			break;
		if (module_capacity == 32768u)
		{
			free(module_path);
			silk_debug_report_failure("GetModuleFileNameW(shader path) was truncated",
				HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER), ERROR_INSUFFICIENT_BUFFER);
			return 0;
		}
		module_capacity = module_capacity > 16384u ? 32768u : module_capacity * 2u;
	}
	module_path[module_length] = L'\0';

	backslash = wcsrchr(module_path, L'\\');
	forwardslash = wcsrchr(module_path, L'/');
	if (backslash == NULL || (forwardslash != NULL && forwardslash > backslash))
		backslash = forwardslash;
	if (backslash == NULL)
	{
		free(module_path);
		silk_debug_report_failure("Executable path contains no directory separator",
			HRESULT_FROM_WIN32(ERROR_BAD_PATHNAME), ERROR_BAD_PATHNAME);
		return 0;
	}
	directory_length = (size_t)(backslash - module_path) + 1u;
	relative_length = wcslen(path);
	if (relative_length == 0u ||
		directory_length >= sizeof(absolute_path) / sizeof(absolute_path[0]) ||
		relative_length >= sizeof(absolute_path) / sizeof(absolute_path[0]) - directory_length)
	{
		free(module_path);
		silk_debug_report_failure("Executable-adjacent shader path exceeds buffer",
			HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER), ERROR_INSUFFICIENT_BUFFER);
		return 0;
	}
	memcpy(absolute_path, module_path, directory_length * sizeof(*absolute_path));
	memcpy(absolute_path + directory_length, path, (relative_length + 1u) * sizeof(*absolute_path));
	free(module_path);
	module_path = NULL;

	SILK_DEBUG_LOG("shader CSO resolved executable-adjacent path: %ls\n", absolute_path);
	file_handle = CreateFileW(
		absolute_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
		FILE_ATTRIBUTE_NORMAL, NULL);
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

	if (scene->torso.height_above_band == NULL ||
		scene->torso.height_above_band_count != scene->torso.abdomen.vertex_count)
	{
		silk_debug_report_failure(
			"Abdomen height_above_band stream is required and must match vertex_count",
			E_INVALIDARG,
			ERROR_SUCCESS);
		return 0;
	}

	if (!silk_renderer_create_torso_vertex_buffer(
			renderer, &renderer->debug_meshes[0], &scene->torso.yoke, NULL, 0u) ||
		!silk_renderer_create_torso_vertex_buffer(
			renderer, &renderer->debug_meshes[1], &scene->torso.abdomen,
			scene->torso.height_above_band, scene->torso.height_above_band_count) ||
		!silk_renderer_create_torso_vertex_buffer(
			renderer, &renderer->debug_meshes[4], &scene->pelvic_saddle, NULL, 0u))
		return 0;

	if (!silk_renderer_create_uv_vertex_buffer(
			renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_BRIEFS_INDEX],
			&scene->briefs) ||
		!silk_renderer_create_uv_vertex_buffer(
			renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_SKIRT_OUTER_INDEX],
			&scene->skirt_simulation.render_mesh) ||
		!silk_renderer_create_uv_vertex_buffer(
			renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_SKIRT_HEM_INDEX],
			&scene->skirt_simulation.hem_facing_mesh) ||
		!silk_renderer_create_uv_vertex_buffer(
			renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_SKIRT_WAISTBAND_INDEX],
			&scene->skirt_rest_geometry.waistband_mesh))
		return 0;

	SILK_DEBUG_LOG("Uploaded %u CPU meshes with separate torso UV/height streams; dynamic leg/hosiery/skirt vertex streams retain their existing ownership.\n",
				   (unsigned int)SILK_RENDERER_DEBUG_MESH_COUNT);
	return 1;
}

static int silk_renderer_create_skin_pipeline(SilkRenderer *renderer)
{
	void *vertex_shader_data = NULL;
	void *pixel_shader_data = NULL;
	SIZE_T vertex_shader_size = 0u;
	SIZE_T pixel_shader_size = 0u;
	D3D11_INPUT_ELEMENT_DESC input_elements[3];
	D3D11_BUFFER_DESC buffer_description;
	D3D11_SAMPLER_DESC sampler_description;
	HRESULT hresult;
	int success = 0;

	if (renderer == NULL ||
		renderer->skin_photo_srv == NULL ||
		renderer->skin_dermis_srv == NULL ||
		renderer->skin_grain_srv == NULL)
	{
		silk_debug_report_failure("skin pipeline texture dependencies", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	if (!silk_renderer_read_shader_blob(
			L"shader\\skin_vs.cso",
			"Open executable-adjacent shader/skin_vs.cso",
			&vertex_shader_data,
			&vertex_shader_size) ||
		!silk_renderer_read_shader_blob(
			L"shader\\skin_ps.cso",
			"Open executable-adjacent shader/skin_ps.cso",
			&pixel_shader_data,
			&pixel_shader_size))
		goto cleanup;

	hresult = ID3D11Device1_CreateVertexShader(
		renderer->device,
		vertex_shader_data,
		vertex_shader_size,
		NULL,
		&renderer->skin_vertex_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateVertexShader(skin)", hresult);
		goto cleanup;
	}

	ZeroMemory(input_elements, sizeof(input_elements));
	input_elements[0].SemanticName = "POSITION";
	input_elements[0].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	input_elements[0].InputSlot = 0u;
	input_elements[0].AlignedByteOffset = (UINT)offsetof(SilkRendererDebugVertex, position);
	input_elements[1].SemanticName = "NORMAL";
	input_elements[1].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	input_elements[1].InputSlot = 0u;
	input_elements[1].AlignedByteOffset = (UINT)offsetof(SilkRendererDebugVertex, normal);
	input_elements[2].SemanticName = "TEXCOORD";
	input_elements[2].SemanticIndex = 0u;
	input_elements[2].Format = DXGI_FORMAT_R32G32_FLOAT;
	input_elements[2].InputSlot = 1u;
	input_elements[2].AlignedByteOffset = (UINT)offsetof(SilkRendererUvVertex, uv);
	{
		UINT input_index;
		for (input_index = 0u; input_index < 3u; ++input_index)
			input_elements[input_index].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	}
	hresult = ID3D11Device1_CreateInputLayout(
		renderer->device,
		input_elements,
		(UINT)(sizeof(input_elements) / sizeof(input_elements[0])),
		vertex_shader_data,
		vertex_shader_size,
		&renderer->skin_input_layout);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateInputLayout(skin)", hresult);
		goto cleanup;
	}

	hresult = ID3D11Device1_CreatePixelShader(
		renderer->device,
		pixel_shader_data,
		pixel_shader_size,
		NULL,
		&renderer->skin_pixel_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreatePixelShader(skin)", hresult);
		goto cleanup;
	}

	ZeroMemory(&buffer_description, sizeof(buffer_description));
	buffer_description.ByteWidth = (UINT)sizeof(SilkRendererSkinConstants);
	buffer_description.Usage = D3D11_USAGE_DYNAMIC;
	buffer_description.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	buffer_description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	hresult = ID3D11Device1_CreateBuffer(
		renderer->device,
		&buffer_description,
		NULL,
		&renderer->skin_constants);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateBuffer(skin constants)", hresult);
		goto cleanup;
	}

	ZeroMemory(&sampler_description, sizeof(sampler_description));
	sampler_description.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	sampler_description.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampler_description.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampler_description.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampler_description.MipLODBias = 0.0f;
	sampler_description.MaxAnisotropy = 1u;
	sampler_description.ComparisonFunc = D3D11_COMPARISON_NEVER;
	sampler_description.MinLOD = 0.0f;
	sampler_description.MaxLOD = FLT_MAX;
	hresult = ID3D11Device1_CreateSamplerState(
		renderer->device, &sampler_description, &renderer->skin_photo_sampler);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateSamplerState(skin photo)", hresult);
		goto cleanup;
	}

	sampler_description.Filter = D3D11_FILTER_ANISOTROPIC;
	sampler_description.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	sampler_description.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
	sampler_description.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
	sampler_description.MaxAnisotropy = 8u;
	hresult = ID3D11Device1_CreateSamplerState(
		renderer->device, &sampler_description, &renderer->skin_dermis_sampler);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateSamplerState(skin dermis)", hresult);
		goto cleanup;
	}

	sampler_description.MaxAnisotropy = 4u;
	hresult = ID3D11Device1_CreateSamplerState(
		renderer->device, &sampler_description, &renderer->skin_grain_sampler);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateSamplerState(skin grain)", hresult);
		goto cleanup;
	}

	SILK_DEBUG_LOG("Created source-derived skin pipeline with independent photo, dermis and grain maps.\\n");
	success = 1;

cleanup:
	free(pixel_shader_data);
	free(vertex_shader_data);
	return success;
}

static int silk_renderer_create_torso_skin_pipeline(SilkRenderer *renderer)
{
	void *vertex_shader_data = NULL;
	void *pelvic_pixel_shader_data = NULL;
	void *abdomen_pixel_shader_data = NULL;
	SIZE_T vertex_shader_size = 0u;
	SIZE_T pelvic_pixel_shader_size = 0u;
	SIZE_T abdomen_pixel_shader_size = 0u;
	D3D11_INPUT_ELEMENT_DESC input_elements[4];
	HRESULT hresult;
	int success = 0;

	if (!silk_renderer_read_shader_blob(
			L"shader\\torso_skin_vs.cso",
			"Open executable-adjacent shader/torso_skin_vs.cso",
			&vertex_shader_data,
			&vertex_shader_size) ||
		!silk_renderer_read_shader_blob(
			L"shader\\pelvic_skin_ps.cso",
			"Open executable-adjacent shader/pelvic_skin_ps.cso",
			&pelvic_pixel_shader_data,
			&pelvic_pixel_shader_size) ||
		!silk_renderer_read_shader_blob(
			L"shader\\abdomen_skin_ps.cso",
			"Open executable-adjacent shader/abdomen_skin_ps.cso",
			&abdomen_pixel_shader_data,
			&abdomen_pixel_shader_size))
		goto cleanup;

	hresult = ID3D11Device1_CreateVertexShader(
		renderer->device,
		vertex_shader_data,
		vertex_shader_size,
		NULL,
		&renderer->torso_skin_vertex_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateVertexShader(torso skin)", hresult);
		goto cleanup;
	}

	ZeroMemory(input_elements, sizeof(input_elements));
	input_elements[0].SemanticName = "POSITION";
	input_elements[0].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	input_elements[0].InputSlot = 0u;
	input_elements[0].AlignedByteOffset = (UINT)offsetof(SilkRendererDebugVertex, position);
	input_elements[1].SemanticName = "NORMAL";
	input_elements[1].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	input_elements[1].InputSlot = 0u;
	input_elements[1].AlignedByteOffset = (UINT)offsetof(SilkRendererDebugVertex, normal);
	input_elements[2].SemanticName = "TEXCOORD";
	input_elements[2].SemanticIndex = 0u;
	input_elements[2].Format = DXGI_FORMAT_R32G32_FLOAT;
	input_elements[2].InputSlot = 1u;
	input_elements[2].AlignedByteOffset = (UINT)offsetof(SilkRendererTorsoVertex, uv);
	input_elements[3].SemanticName = "TEXCOORD";
	input_elements[3].SemanticIndex = 1u;
	input_elements[3].Format = DXGI_FORMAT_R32_FLOAT;
	input_elements[3].InputSlot = 1u;
	input_elements[3].AlignedByteOffset = (UINT)offsetof(SilkRendererTorsoVertex, height_above_band);
	{
		UINT input_index;
		for (input_index = 0u; input_index < 4u; ++input_index)
			input_elements[input_index].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	}
	hresult = ID3D11Device1_CreateInputLayout(
		renderer->device,
		input_elements,
		(UINT)(sizeof(input_elements) / sizeof(input_elements[0])),
		vertex_shader_data,
		vertex_shader_size,
		&renderer->torso_skin_input_layout);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateInputLayout(torso skin)", hresult);
		goto cleanup;
	}

	hresult = ID3D11Device1_CreatePixelShader(
		renderer->device,
		pelvic_pixel_shader_data,
		pelvic_pixel_shader_size,
		NULL,
		&renderer->pelvic_skin_pixel_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreatePixelShader(pelvic skin)", hresult);
		goto cleanup;
	}
	hresult = ID3D11Device1_CreatePixelShader(
		renderer->device,
		abdomen_pixel_shader_data,
		abdomen_pixel_shader_size,
		NULL,
		&renderer->abdomen_skin_pixel_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreatePixelShader(abdomen skin)", hresult);
		goto cleanup;
	}

	SILK_DEBUG_LOG("Created source-derived pelvic yoke/saddle and abdomen skin pipelines with UV/height attributes.\n");
	success = 1;

cleanup:
	free(abdomen_pixel_shader_data);
	free(pelvic_pixel_shader_data);
	free(vertex_shader_data);
	return success;
}

static int silk_renderer_create_hosiery_pipeline(SilkRenderer *renderer)
{
	void *vertex_shader_data = NULL;
	void *pixel_shader_data = NULL;
	SIZE_T vertex_shader_size = 0u;
	SIZE_T pixel_shader_size = 0u;
	D3D11_INPUT_ELEMENT_DESC input_elements[6];
	D3D11_BUFFER_DESC buffer_description;
	D3D11_RASTERIZER_DESC rasterizer_description;
	D3D11_BLEND_DESC blend_description;
	D3D11_DEPTH_STENCIL_DESC depth_description;
	D3D11_RENDER_TARGET_BLEND_DESC *target;
	HRESULT hresult;
	int success = 0;

	if (!silk_renderer_read_shader_blob(
			L"shader\\hosiery_vs.cso",
			"Open executable-adjacent shader/hosiery_vs.cso",
			&vertex_shader_data,
			&vertex_shader_size) ||
		!silk_renderer_read_shader_blob(
			L"shader\\hosiery_ps.cso",
			"Open executable-adjacent shader/hosiery_ps.cso",
			&pixel_shader_data,
			&pixel_shader_size))
		goto cleanup;

	hresult = ID3D11Device1_CreateVertexShader(
		renderer->device, vertex_shader_data, vertex_shader_size, NULL,
		&renderer->hosiery_vertex_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateVertexShader(hosiery)", hresult);
		goto cleanup;
	}
	ZeroMemory(input_elements, sizeof(input_elements));
	input_elements[0].SemanticName = "POSITION";
	input_elements[0].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	input_elements[0].InputSlot = 0u;
	input_elements[0].AlignedByteOffset = (UINT)offsetof(SilkRendererDebugVertex, position);
	input_elements[1].SemanticName = "NORMAL";
	input_elements[1].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	input_elements[1].InputSlot = 0u;
	input_elements[1].AlignedByteOffset = (UINT)offsetof(SilkRendererDebugVertex, normal);
	input_elements[2].SemanticName = "TEXCOORD";
	input_elements[2].SemanticIndex = 0u;
	input_elements[2].Format = DXGI_FORMAT_R32G32_FLOAT;
	input_elements[2].InputSlot = 1u;
	input_elements[2].AlignedByteOffset = (UINT)offsetof(SilkRendererHosieryVertex, uv);
	input_elements[3].SemanticName = "TEXCOORD";
	input_elements[3].SemanticIndex = 1u;
	input_elements[3].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	input_elements[3].InputSlot = 1u;
	input_elements[3].AlignedByteOffset = (UINT)offsetof(SilkRendererHosieryVertex, rest_wale);
	input_elements[4].SemanticName = "TEXCOORD";
	input_elements[4].SemanticIndex = 2u;
	input_elements[4].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	input_elements[4].InputSlot = 1u;
	input_elements[4].AlignedByteOffset = (UINT)offsetof(SilkRendererHosieryVertex, rest_position);
	input_elements[5].SemanticName = "TEXCOORD";
	input_elements[5].SemanticIndex = 3u;
	input_elements[5].Format = DXGI_FORMAT_R32_FLOAT;
	input_elements[5].InputSlot = 1u;
	input_elements[5].AlignedByteOffset = (UINT)offsetof(SilkRendererHosieryVertex, stretch);
	{
		UINT index;
		for (index = 0u; index < 6u; ++index)
			input_elements[index].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	}
	hresult = ID3D11Device1_CreateInputLayout(
		renderer->device, input_elements, 6u, vertex_shader_data, vertex_shader_size,
		&renderer->hosiery_input_layout);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateInputLayout(hosiery)", hresult);
		goto cleanup;
	}

	hresult = ID3D11Device1_CreatePixelShader(
		renderer->device, pixel_shader_data, pixel_shader_size, NULL,
		&renderer->hosiery_pixel_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreatePixelShader(hosiery)", hresult);
		goto cleanup;
	}
	ZeroMemory(&buffer_description, sizeof(buffer_description));
	buffer_description.ByteWidth = (UINT)sizeof(SilkRendererHosieryConstants);
	buffer_description.Usage = D3D11_USAGE_DYNAMIC;
	buffer_description.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	buffer_description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	hresult = ID3D11Device1_CreateBuffer(
		renderer->device, &buffer_description, NULL, &renderer->hosiery_constants);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateBuffer(hosiery constants)", hresult);
		goto cleanup;
	}

	ZeroMemory(&rasterizer_description, sizeof(rasterizer_description));
	rasterizer_description.FillMode = D3D11_FILL_SOLID;
	rasterizer_description.CullMode = D3D11_CULL_FRONT;
	rasterizer_description.DepthClipEnable = TRUE;
	hresult = ID3D11Device1_CreateRasterizerState(
		renderer->device, &rasterizer_description,
		&renderer->hosiery_backface_rasterizer_state);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateRasterizerState(hosiery back faces)", hresult);
		goto cleanup;
	}
	rasterizer_description.CullMode = D3D11_CULL_BACK;
	hresult = ID3D11Device1_CreateRasterizerState(
		renderer->device, &rasterizer_description,
		&renderer->hosiery_frontface_rasterizer_state);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateRasterizerState(hosiery front faces)", hresult);
		goto cleanup;
	}

	ZeroMemory(&blend_description, sizeof(blend_description));
	target = &blend_description.RenderTarget[0];
	target->BlendEnable = TRUE;
	target->SrcBlend = D3D11_BLEND_SRC_ALPHA;
	target->DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
	target->BlendOp = D3D11_BLEND_OP_ADD;
	target->SrcBlendAlpha = D3D11_BLEND_ONE;
	target->DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
	target->BlendOpAlpha = D3D11_BLEND_OP_ADD;
	target->RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	hresult = ID3D11Device1_CreateBlendState(
		renderer->device, &blend_description, &renderer->hosiery_blend_state);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateBlendState(hosiery alpha)", hresult);
		goto cleanup;
	}

	ZeroMemory(&depth_description, sizeof(depth_description));
	depth_description.DepthEnable = TRUE;
	depth_description.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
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
		renderer->device, &depth_description, &renderer->hosiery_depth_state);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateDepthStencilState(hosiery no-write)", hresult);
		goto cleanup;
	}

	SILK_DEBUG_LOG("Created dedicated black 120D hosiery alpha pipeline with stretch-aware knit shading and per-leg two-sided passes.\\n");
	success = 1;

cleanup:
	free(pixel_shader_data);
	free(vertex_shader_data);
	return success;
}

static int silk_renderer_create_skirt_pipeline(SilkRenderer *renderer)
{
	void *vertex_shader_data = NULL;
	void *pile_vertex_shader_data = NULL;
	void *pixel_shader_data = NULL;
	void *hem_pixel_shader_data = NULL;
	void *waistband_pixel_shader_data = NULL;
	void *pile_pixel_shader_data = NULL;
	SIZE_T vertex_shader_size = 0u;
	SIZE_T pile_vertex_shader_size = 0u;
	SIZE_T pixel_shader_size = 0u;
	SIZE_T hem_pixel_shader_size = 0u;
	SIZE_T waistband_pixel_shader_size = 0u;
	SIZE_T pile_pixel_shader_size = 0u;
	uint8_t *wool_pixels = NULL;
	D3D11_INPUT_ELEMENT_DESC input_elements[3];
	D3D11_TEXTURE2D_DESC texture_description;
	D3D11_SUBRESOURCE_DATA initial_data;
	D3D11_BUFFER_DESC buffer_description;
	D3D11_SAMPLER_DESC sampler_description;
	D3D11_BLEND_DESC blend_description;
	D3D11_DEPTH_STENCIL_DESC depth_description;
	D3D11_RENDER_TARGET_BLEND_DESC *target;
	UINT format_support = 0u;
	int generate_mips = 0;
	HRESULT hresult;
	int success = 0;

	if (renderer == NULL || renderer->device == NULL || renderer->context == NULL)
	{
		silk_debug_report_failure("skirt pipeline renderer dependencies", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	wool_pixels = silk_wool_generate_rgba8();
	if (wool_pixels == NULL)
	{
		silk_debug_report_failure("Generate deterministic brushed-wool RGBA8 texture", E_OUTOFMEMORY, ERROR_SUCCESS);
		goto cleanup;
	}

	hresult = ID3D11Device1_CheckFormatSupport(
		renderer->device, DXGI_FORMAT_R8G8B8A8_UNORM, &format_support);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CheckFormatSupport(brushed wool RGBA8)", hresult);
		goto cleanup;
	}
	if ((format_support & (D3D11_FORMAT_SUPPORT_TEXTURE2D |
			D3D11_FORMAT_SUPPORT_SHADER_SAMPLE)) !=
		(D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE))
	{
		silk_debug_report_failure("RGBA8 brushed-wool texture sampling unsupported", E_FAIL, ERROR_SUCCESS);
		goto cleanup;
	}

	generate_mips =
		(format_support & D3D11_FORMAT_SUPPORT_MIP_AUTOGEN) != 0u &&
		(format_support & D3D11_FORMAT_SUPPORT_RENDER_TARGET) != 0u;
	ZeroMemory(&texture_description, sizeof(texture_description));
	texture_description.Width = SILK_WOOL_TEXTURE_SIZE;
	texture_description.Height = SILK_WOOL_TEXTURE_SIZE;
	texture_description.ArraySize = 1u;
	texture_description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	texture_description.SampleDesc.Count = 1u;
	texture_description.Usage = D3D11_USAGE_DEFAULT;
	texture_description.MipLevels = generate_mips ? 0u : 1u;
	texture_description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	if (generate_mips)
	{
		texture_description.BindFlags |= D3D11_BIND_RENDER_TARGET;
		texture_description.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
	}

	ZeroMemory(&initial_data, sizeof(initial_data));
	initial_data.pSysMem = wool_pixels;
	initial_data.SysMemPitch =
		SILK_WOOL_TEXTURE_SIZE * SILK_WOOL_TEXTURE_CHANNEL_COUNT;
	hresult = ID3D11Device1_CreateTexture2D(
		renderer->device,
		&texture_description,
		generate_mips ? NULL : &initial_data,
		&renderer->wool_texture);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateTexture2D(brushed wool)", hresult);
		goto cleanup;
	}
	if (generate_mips)
	{
		ID3D11DeviceContext1_UpdateSubresource(
			renderer->context,
			(ID3D11Resource *)renderer->wool_texture,
			0u,
			NULL,
			wool_pixels,
			SILK_WOOL_TEXTURE_SIZE * SILK_WOOL_TEXTURE_CHANNEL_COUNT,
			0u);
	}
	hresult = ID3D11Device1_CreateShaderResourceView(
		renderer->device,
		(ID3D11Resource *)renderer->wool_texture,
		NULL,
		&renderer->wool_srv);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateShaderResourceView(brushed wool)", hresult);
		goto cleanup;
	}
	if (generate_mips)
		ID3D11DeviceContext1_GenerateMips(renderer->context, renderer->wool_srv);

	if (!silk_renderer_read_shader_blob(
			L"shader\\skirt_vs.cso", "Open executable-adjacent shader/skirt_vs.cso",
			&vertex_shader_data, &vertex_shader_size) ||
		!silk_renderer_read_shader_blob(
			L"shader\\skirt_pile_vs.cso", "Open executable-adjacent shader/skirt_pile_vs.cso",
			&pile_vertex_shader_data, &pile_vertex_shader_size) ||
		!silk_renderer_read_shader_blob(
			L"shader\\skirt_ps.cso", "Open executable-adjacent shader/skirt_ps.cso",
			&pixel_shader_data, &pixel_shader_size) ||
		!silk_renderer_read_shader_blob(
			L"shader\\skirt_hem_ps.cso", "Open executable-adjacent shader/skirt_hem_ps.cso",
			&hem_pixel_shader_data, &hem_pixel_shader_size) ||
		!silk_renderer_read_shader_blob(
			L"shader\\skirt_waistband_ps.cso", "Open executable-adjacent shader/skirt_waistband_ps.cso",
			&waistband_pixel_shader_data, &waistband_pixel_shader_size) ||
		!silk_renderer_read_shader_blob(
			L"shader\\skirt_pile_ps.cso", "Open executable-adjacent shader/skirt_pile_ps.cso",
			&pile_pixel_shader_data, &pile_pixel_shader_size))
		goto cleanup;

	hresult = ID3D11Device1_CreateVertexShader(
		renderer->device, vertex_shader_data, vertex_shader_size,
		NULL, &renderer->skirt_vertex_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateVertexShader(skirt)", hresult);
		goto cleanup;
	}
	hresult = ID3D11Device1_CreateVertexShader(
		renderer->device, pile_vertex_shader_data, pile_vertex_shader_size,
		NULL, &renderer->skirt_pile_vertex_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateVertexShader(skirt pile)", hresult);
		goto cleanup;
	}

	ZeroMemory(input_elements, sizeof(input_elements));
	input_elements[0].SemanticName = "POSITION";
	input_elements[0].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	input_elements[0].InputSlot = 0u;
	input_elements[0].AlignedByteOffset = (UINT)offsetof(SilkRendererDebugVertex, position);
	input_elements[0].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	input_elements[1].SemanticName = "NORMAL";
	input_elements[1].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	input_elements[1].InputSlot = 0u;
	input_elements[1].AlignedByteOffset = (UINT)offsetof(SilkRendererDebugVertex, normal);
	input_elements[1].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	input_elements[2].SemanticName = "TEXCOORD";
	input_elements[2].SemanticIndex = 0u;
	input_elements[2].Format = DXGI_FORMAT_R32G32_FLOAT;
	input_elements[2].InputSlot = 1u;
	input_elements[2].AlignedByteOffset = (UINT)offsetof(SilkRendererUvVertex, uv);
	input_elements[2].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	hresult = ID3D11Device1_CreateInputLayout(
		renderer->device, input_elements, 3u,
		vertex_shader_data, vertex_shader_size,
		&renderer->skirt_input_layout);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateInputLayout(skirt POSITION/NORMAL/UV)", hresult);
		goto cleanup;
	}

	hresult = ID3D11Device1_CreatePixelShader(
		renderer->device, pixel_shader_data, pixel_shader_size,
		NULL, &renderer->skirt_pixel_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreatePixelShader(skirt outer)", hresult);
		goto cleanup;
	}
	hresult = ID3D11Device1_CreatePixelShader(
		renderer->device, hem_pixel_shader_data, hem_pixel_shader_size,
		NULL, &renderer->skirt_hem_pixel_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreatePixelShader(skirt hem)", hresult);
		goto cleanup;
	}
	hresult = ID3D11Device1_CreatePixelShader(
		renderer->device, waistband_pixel_shader_data, waistband_pixel_shader_size,
		NULL, &renderer->skirt_waistband_pixel_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreatePixelShader(skirt waistband)", hresult);
		goto cleanup;
	}
	hresult = ID3D11Device1_CreatePixelShader(
		renderer->device, pile_pixel_shader_data, pile_pixel_shader_size,
		NULL, &renderer->skirt_pile_pixel_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreatePixelShader(skirt pile)", hresult);
		goto cleanup;
	}

	ZeroMemory(&buffer_description, sizeof(buffer_description));
	buffer_description.ByteWidth = (UINT)sizeof(SilkRendererSkirtConstants);
	buffer_description.Usage = D3D11_USAGE_DYNAMIC;
	buffer_description.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	buffer_description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	hresult = ID3D11Device1_CreateBuffer(
		renderer->device, &buffer_description, NULL, &renderer->skirt_constants);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateBuffer(skirt material constants)", hresult);
		goto cleanup;
	}

	ZeroMemory(&sampler_description, sizeof(sampler_description));
	sampler_description.Filter = D3D11_FILTER_ANISOTROPIC;
	sampler_description.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	sampler_description.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
	sampler_description.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
	sampler_description.MipLODBias = 0.0f;
	sampler_description.MaxAnisotropy = 8u;
	sampler_description.ComparisonFunc = D3D11_COMPARISON_NEVER;
	sampler_description.MinLOD = 0.0f;
	sampler_description.MaxLOD = FLT_MAX;
	hresult = ID3D11Device1_CreateSamplerState(
		renderer->device, &sampler_description, &renderer->wool_sampler);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateSamplerState(brushed wool repeat)", hresult);
		goto cleanup;
	}

	ZeroMemory(&blend_description, sizeof(blend_description));
	target = &blend_description.RenderTarget[0];
	target->BlendEnable = TRUE;
	target->SrcBlend = D3D11_BLEND_SRC_ALPHA;
	target->DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
	target->BlendOp = D3D11_BLEND_OP_ADD;
	target->SrcBlendAlpha = D3D11_BLEND_ONE;
	target->DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
	target->BlendOpAlpha = D3D11_BLEND_OP_ADD;
	target->RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	hresult = ID3D11Device1_CreateBlendState(
		renderer->device, &blend_description, &renderer->skirt_pile_blend_state);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateBlendState(skirt pile alpha)", hresult);
		goto cleanup;
	}

	ZeroMemory(&depth_description, sizeof(depth_description));
	depth_description.DepthEnable = TRUE;
	depth_description.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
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
		renderer->device, &depth_description, &renderer->skirt_pile_depth_state);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateDepthStencilState(skirt pile no-write)", hresult);
		goto cleanup;
	}

	SILK_DEBUG_LOG(
		"Created default skirt wool material: 512x512 deterministic RGBA8 tile, %s mip chain, "
		"outer/hem/waistband opaque passes and a separate alpha-blended pile overlay.\n",
		generate_mips ? "generated" : "single-level");
	success = 1;

cleanup:
	free(wool_pixels);
	free(pile_pixel_shader_data);
	free(waistband_pixel_shader_data);
	free(hem_pixel_shader_data);
	free(pixel_shader_data);
	free(pile_vertex_shader_data);
	free(vertex_shader_data);
	return success;
}

static int silk_renderer_create_briefs_pipeline(SilkRenderer *renderer)
{
	void *vertex_shader_data = NULL;
	void *pixel_shader_data = NULL;
	SIZE_T vertex_shader_size = 0u;
	SIZE_T pixel_shader_size = 0u;
	D3D11_INPUT_ELEMENT_DESC input_elements[3];
	D3D11_BUFFER_DESC buffer_description;
	HRESULT hresult;
	int success = 0;

	if (renderer == NULL || renderer->device == NULL)
	{
		silk_debug_report_failure("modal briefs pipeline device", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	if (!silk_renderer_read_shader_blob(
			L"shader\\briefs_vs.cso",
			"Open executable-adjacent shader/briefs_vs.cso",
			&vertex_shader_data,
			&vertex_shader_size) ||
		!silk_renderer_read_shader_blob(
			L"shader\\briefs_ps.cso",
			"Open executable-adjacent shader/briefs_ps.cso",
			&pixel_shader_data,
			&pixel_shader_size))
		goto cleanup;

	hresult = ID3D11Device1_CreateVertexShader(
		renderer->device, vertex_shader_data, vertex_shader_size,
		NULL, &renderer->briefs_vertex_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateVertexShader(modal briefs)", hresult);
		goto cleanup;
	}

	ZeroMemory(input_elements, sizeof(input_elements));
	input_elements[0].SemanticName = "POSITION";
	input_elements[0].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	input_elements[0].InputSlot = 0u;
	input_elements[0].AlignedByteOffset = (UINT)offsetof(SilkRendererDebugVertex, position);
	input_elements[0].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	input_elements[1].SemanticName = "NORMAL";
	input_elements[1].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	input_elements[1].InputSlot = 0u;
	input_elements[1].AlignedByteOffset = (UINT)offsetof(SilkRendererDebugVertex, normal);
	input_elements[1].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	input_elements[2].SemanticName = "TEXCOORD";
	input_elements[2].SemanticIndex = 0u;
	input_elements[2].Format = DXGI_FORMAT_R32G32_FLOAT;
	input_elements[2].InputSlot = 1u;
	input_elements[2].AlignedByteOffset = (UINT)offsetof(SilkRendererUvVertex, uv);
	input_elements[2].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	hresult = ID3D11Device1_CreateInputLayout(
		renderer->device, input_elements, 3u,
		vertex_shader_data, vertex_shader_size,
		&renderer->briefs_input_layout);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateInputLayout(modal briefs POSITION/NORMAL/UV)", hresult);
		goto cleanup;
	}

	hresult = ID3D11Device1_CreatePixelShader(
		renderer->device, pixel_shader_data, pixel_shader_size,
		NULL, &renderer->briefs_pixel_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreatePixelShader(modal briefs)", hresult);
		goto cleanup;
	}

	ZeroMemory(&buffer_description, sizeof(buffer_description));
	buffer_description.ByteWidth = (UINT)sizeof(SilkRendererBriefsConstants);
	buffer_description.Usage = D3D11_USAGE_DYNAMIC;
	buffer_description.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	buffer_description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	hresult = ID3D11Device1_CreateBuffer(
		renderer->device, &buffer_description, NULL, &renderer->briefs_constants);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateBuffer(modal briefs constants)", hresult);
		goto cleanup;
	}

	SILK_DEBUG_LOG(
		"Created source-derived opaque modal-briefs knit material with live skirt-edge hem illumination.\\n");
	success = 1;

cleanup:
	free(pixel_shader_data);
	free(vertex_shader_data);
	return success;
}

static int silk_renderer_update_edge_shadow(
	SilkRenderer *renderer,
	const uint8_t *pixels)
{
	if (renderer == NULL || renderer->context == NULL ||
		renderer->edge_shadow_texture == NULL || pixels == NULL)
	{
		silk_debug_report_failure("Update hosiery hem-light edge texture from skirt-owned profile", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}
	ID3D11DeviceContext1_UpdateSubresource(
		renderer->context,
		(ID3D11Resource *)renderer->edge_shadow_texture,
		0u,
		NULL,
		pixels,
		SILK_SKIRT_EDGE_SHADOW_BIN_COUNT * 4u,
		0u);
	return 1;
}

static int silk_renderer_create_edge_shadow_resources(
	SilkRenderer *renderer,
	const uint8_t *pixels)
{
	D3D11_TEXTURE2D_DESC texture_description;
	D3D11_SUBRESOURCE_DATA initial_data;
	D3D11_SAMPLER_DESC sampler_description;
	HRESULT hresult;

	if (renderer == NULL || renderer->device == NULL || renderer->context == NULL ||
		pixels == NULL)
	{
		silk_debug_report_failure("Create hosiery hem-light edge texture from skirt-owned profile", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	ZeroMemory(&texture_description, sizeof(texture_description));
	texture_description.Width = SILK_SKIRT_EDGE_SHADOW_BIN_COUNT;
	texture_description.Height = 1u;
	texture_description.MipLevels = 1u;
	texture_description.ArraySize = 1u;
	texture_description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	texture_description.SampleDesc.Count = 1u;
	texture_description.Usage = D3D11_USAGE_DEFAULT;
	texture_description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	ZeroMemory(&initial_data, sizeof(initial_data));
	initial_data.pSysMem = pixels;
	initial_data.SysMemPitch = SILK_SKIRT_EDGE_SHADOW_BIN_COUNT * 4u;
	hresult = ID3D11Device1_CreateTexture2D(
		renderer->device, &texture_description, &initial_data,
		&renderer->edge_shadow_texture);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateTexture2D(192x1 hosiery hem light)", hresult);
		return 0;
	}
	hresult = ID3D11Device1_CreateShaderResourceView(
		renderer->device, (ID3D11Resource *)renderer->edge_shadow_texture,
		NULL, &renderer->edge_shadow_srv);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateShaderResourceView(hosiery hem light)", hresult);
		return 0;
	}
	ZeroMemory(&sampler_description, sizeof(sampler_description));
	sampler_description.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
	sampler_description.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	sampler_description.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampler_description.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampler_description.ComparisonFunc = D3D11_COMPARISON_ALWAYS;
	sampler_description.MinLOD = 0.0f;
	sampler_description.MaxLOD = 0.0f;
	hresult = ID3D11Device1_CreateSamplerState(
		renderer->device, &sampler_description, &renderer->edge_shadow_sampler);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateSamplerState(hosiery hem light)", hresult);
		return 0;
	}
	return 1;
}


static void silk_renderer_multiply_matrix4x4(
	const float left[16],
	const float right[16],
	float result[16])
{
	float product[16];
	size_t row;
	size_t column;
	size_t inner;
	for (row = 0u; row < 4u; ++row)
		for (column = 0u; column < 4u; ++column)
		{
			double value = 0.0;
			for (inner = 0u; inner < 4u; ++inner)
				value += (double)left[row * 4u + inner] * (double)right[inner * 4u + column];
			product[row * 4u + column] = (float)value;
		}
	memcpy(result, product, sizeof(product));
}

static int silk_renderer_build_yarn_shadow_matrices(
	SilkVec3 source_direction_local,
	float light_mvp[16],
	float light_matrix[16])
{
	const double focus[3] = {0.0, 2.05, 0.0};
	double direction_length;
	double direction[3];
	double forward[3];
	double right[3];
	double up[3];
	double eye[3];
	double right_length;
	float view[16] = {0.0f};
	float projection[16] = {0.0f};
	float bias[16] = {0.0f};
	size_t index;
	if (light_mvp == NULL || light_matrix == NULL)
		return 0;
	direction_length = sqrt((double)source_direction_local.x * (double)source_direction_local.x +
		(double)source_direction_local.y * (double)source_direction_local.y +
		(double)source_direction_local.z * (double)source_direction_local.z);
	if (!isfinite(direction_length) || direction_length <= 1.0e-12)
		return 0;
	for (index = 0u; index < 3u; ++index)
		direction[index] = (index == 0u ? (double)source_direction_local.x :
			index == 1u ? (double)source_direction_local.y :
			(double)source_direction_local.z) / direction_length;
	forward[0] = -direction[0];
	forward[1] = -direction[1];
	forward[2] = -direction[2];
	/* Match SilkCamera: right = cross(forward, world-up), up = cross(right, forward). */
	right[0] = -forward[2];
	right[1] = 0.0;
	right[2] = forward[0];
	right_length = sqrt(right[0] * right[0] + right[1] * right[1] + right[2] * right[2]);
	if (!isfinite(right_length) || right_length <= 1.0e-12)
		return 0;
	for (index = 0u; index < 3u; ++index)
		right[index] /= right_length;
	up[0] = right[1] * forward[2] - right[2] * forward[1];
	up[1] = right[2] * forward[0] - right[0] * forward[2];
	up[2] = right[0] * forward[1] - right[1] * forward[0];
	eye[0] = focus[0] + direction[0] * 5.0;
	eye[1] = focus[1] + direction[1] * 5.0;
	eye[2] = focus[2] + direction[2] * 5.0;
	view[0] = (float)right[0];
	view[1] = (float)up[0];
	view[2] = (float)forward[0];
	view[4] = (float)right[1];
	view[5] = (float)up[1];
	view[6] = (float)forward[1];
	view[8] = (float)right[2];
	view[9] = (float)up[2];
	view[10] = (float)forward[2];
	view[12] = (float)-(right[0] * eye[0] + right[1] * eye[1] + right[2] * eye[2]);
	view[13] = (float)-(up[0] * eye[0] + up[1] * eye[1] + up[2] * eye[2]);
	view[14] = (float)-(forward[0] * eye[0] + forward[1] * eye[1] + forward[2] * eye[2]);
	view[15] = 1.0f;
	projection[0] = 1.0f / 2.20f;
	projection[5] = 1.0f / 2.20f;
	projection[10] = 1.0f / (9.0f - 0.25f);
	projection[14] = -0.25f / (9.0f - 0.25f);
	projection[15] = 1.0f;
	silk_renderer_multiply_matrix4x4(view, projection, light_mvp);
	/* D3D viewport Y points down; remap X/Y to [0,1], keep D3D depth [0,1]. */
	bias[0] = 0.5f;
	bias[5] = -0.5f;
	bias[10] = 1.0f;
	bias[12] = 0.5f;
	bias[13] = 0.5f;
	bias[15] = 1.0f;
	silk_renderer_multiply_matrix4x4(light_mvp, bias, light_matrix);
	for (index = 0u; index < 16u; ++index)
		if (!isfinite((double)light_mvp[index]) || !isfinite((double)light_matrix[index]))
			return 0;
	return 1;
}

static int silk_renderer_set_body_transform(
	SilkRenderer *renderer,
	const SilkBodyTransform *body_transform)
{
	if (renderer == NULL || body_transform == NULL ||
		!isfinite((double)body_transform->rotation_z_radians) ||
		!isfinite((double)body_transform->translation_x))
		return 0;

	renderer->body_transform = *body_transform;
	renderer->body_transform_initialized = 1;
	return 1;
}

static int silk_renderer_create_yarn_shadow_resources(SilkRenderer *renderer)
{
	void *vertex_shader_data = NULL;
	void *pixel_shader_data = NULL;
	SIZE_T vertex_shader_size = 0u;
	SIZE_T pixel_shader_size = 0u;
	D3D11_INPUT_ELEMENT_DESC input_elements[2];
	D3D11_BUFFER_DESC buffer_description;
	D3D11_RASTERIZER_DESC rasterizer_description;
	D3D11_DEPTH_STENCIL_DESC depth_description;
	D3D11_SAMPLER_DESC sampler_description;
	UINT side_index;
	HRESULT hresult;
	int success = 0;
	if (renderer == NULL || renderer->device == NULL || renderer->context == NULL)
	{
		silk_debug_report_failure("silk_renderer_create_yarn_shadow_resources state", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}
	if (!silk_renderer_read_shader_blob(L"shader\\hosiery_shadow_vs.cso",
			"Open executable-adjacent hosiery shadow VS", &vertex_shader_data, &vertex_shader_size) ||
		!silk_renderer_read_shader_blob(L"shader\\hosiery_shadow_ps.cso",
			"Open executable-adjacent hosiery shadow PS", &pixel_shader_data, &pixel_shader_size))
		goto cleanup;

	hresult = ID3D11Device1_CreateVertexShader(renderer->device, vertex_shader_data,
		vertex_shader_size, NULL, &renderer->hosiery_shadow_vertex_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateVertexShader(hosiery shadow)", hresult);
		goto cleanup;
	}
	ZeroMemory(input_elements, sizeof(input_elements));
	input_elements[0].SemanticName = "POSITION";
	input_elements[0].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	input_elements[0].InputSlot = 0u;
	input_elements[0].AlignedByteOffset = (UINT)offsetof(SilkRendererDebugVertex, position);
	input_elements[0].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	input_elements[1].SemanticName = "TEXCOORD";
	input_elements[1].SemanticIndex = 3u;
	input_elements[1].Format = DXGI_FORMAT_R32_FLOAT;
	input_elements[1].InputSlot = 1u;
	input_elements[1].AlignedByteOffset = (UINT)offsetof(SilkRendererHosieryVertex, stretch);
	input_elements[1].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	hresult = ID3D11Device1_CreateInputLayout(renderer->device, input_elements, 2u,
		vertex_shader_data, vertex_shader_size, &renderer->hosiery_shadow_input_layout);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateInputLayout(hosiery shadow)", hresult);
		goto cleanup;
	}
	hresult = ID3D11Device1_CreatePixelShader(renderer->device, pixel_shader_data,
		pixel_shader_size, NULL, &renderer->hosiery_shadow_pixel_shader);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreatePixelShader(hosiery shadow)", hresult);
		goto cleanup;
	}

	ZeroMemory(&buffer_description, sizeof(buffer_description));
	buffer_description.ByteWidth = (UINT)sizeof(SilkRendererHosieryShadowConstants);
	buffer_description.Usage = D3D11_USAGE_DYNAMIC;
	buffer_description.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	buffer_description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	hresult = ID3D11Device1_CreateBuffer(renderer->device, &buffer_description, NULL,
		&renderer->hosiery_shadow_constants);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateBuffer(hosiery shadow constants)", hresult);
		goto cleanup;
	}
	ZeroMemory(&rasterizer_description, sizeof(rasterizer_description));
	rasterizer_description.FillMode = D3D11_FILL_SOLID;
	rasterizer_description.CullMode = D3D11_CULL_NONE;
	rasterizer_description.DepthClipEnable = TRUE;
	hresult = ID3D11Device1_CreateRasterizerState(renderer->device, &rasterizer_description,
		&renderer->hosiery_shadow_rasterizer_state);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateRasterizerState(hosiery shadow)", hresult);
		goto cleanup;
	}
	ZeroMemory(&depth_description, sizeof(depth_description));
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
	hresult = ID3D11Device1_CreateDepthStencilState(renderer->device, &depth_description,
		&renderer->hosiery_shadow_depth_state);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateDepthStencilState(hosiery shadow)", hresult);
		goto cleanup;
	}
	ZeroMemory(&sampler_description, sizeof(sampler_description));
	sampler_description.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
	sampler_description.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampler_description.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampler_description.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampler_description.ComparisonFunc = D3D11_COMPARISON_ALWAYS;
	sampler_description.MinLOD = 0.0f;
	sampler_description.MaxLOD = 0.0f;
	hresult = ID3D11Device1_CreateSamplerState(renderer->device, &sampler_description,
		&renderer->hosiery_shadow_sampler);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "CreateSamplerState(hosiery shadow)", hresult);
		goto cleanup;
	}

	for (side_index = 0u; side_index < SILK_RENDERER_HOSIERY_SHADOW_LEG_COUNT; ++side_index)
	{
		D3D11_TEXTURE2D_DESC texture_description;
		D3D11_DEPTH_STENCIL_VIEW_DESC depth_view_description;
		D3D11_SHADER_RESOURCE_VIEW_DESC depth_resource_description;
		ZeroMemory(&texture_description, sizeof(texture_description));
		texture_description.Width = SILK_RENDERER_HOSIERY_SHADOW_SIZE;
		texture_description.Height = SILK_RENDERER_HOSIERY_SHADOW_SIZE;
		texture_description.MipLevels = 1u;
		texture_description.ArraySize = 1u;
		texture_description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		texture_description.SampleDesc.Count = 1u;
		texture_description.Usage = D3D11_USAGE_DEFAULT;
		texture_description.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
		hresult = ID3D11Device1_CreateTexture2D(renderer->device, &texture_description, NULL,
			&renderer->yarn_shadow_coverage_texture[side_index]);
		if (FAILED(hresult))
		{
			silk_renderer_report_failure(renderer, "CreateTexture2D(hosiery yarn coverage)", hresult);
			goto cleanup;
		}
		hresult = ID3D11Device1_CreateRenderTargetView(renderer->device,
			(ID3D11Resource *)renderer->yarn_shadow_coverage_texture[side_index], NULL,
			&renderer->yarn_shadow_coverage_rtv[side_index]);
		if (FAILED(hresult))
		{
			silk_renderer_report_failure(renderer, "CreateRenderTargetView(hosiery yarn coverage)", hresult);
			goto cleanup;
		}
		hresult = ID3D11Device1_CreateShaderResourceView(renderer->device,
			(ID3D11Resource *)renderer->yarn_shadow_coverage_texture[side_index], NULL,
			&renderer->yarn_shadow_coverage_srv[side_index]);
		if (FAILED(hresult))
		{
			silk_renderer_report_failure(renderer, "CreateShaderResourceView(hosiery yarn coverage)", hresult);
			goto cleanup;
		}
		texture_description.Format = DXGI_FORMAT_R32_TYPELESS;
		texture_description.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
		hresult = ID3D11Device1_CreateTexture2D(renderer->device, &texture_description, NULL,
			&renderer->yarn_shadow_depth_texture[side_index]);
		if (FAILED(hresult))
		{
			silk_renderer_report_failure(renderer, "CreateTexture2D(hosiery yarn depth)", hresult);
			goto cleanup;
		}
		ZeroMemory(&depth_view_description, sizeof(depth_view_description));
		depth_view_description.Format = DXGI_FORMAT_D32_FLOAT;
		depth_view_description.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
		depth_view_description.Texture2D.MipSlice = 0u;
		hresult = ID3D11Device1_CreateDepthStencilView(renderer->device,
			(ID3D11Resource *)renderer->yarn_shadow_depth_texture[side_index],
			&depth_view_description, &renderer->yarn_shadow_depth_dsv[side_index]);
		if (FAILED(hresult))
		{
			silk_renderer_report_failure(renderer, "CreateDepthStencilView(hosiery yarn depth)", hresult);
			goto cleanup;
		}
		ZeroMemory(&depth_resource_description, sizeof(depth_resource_description));
		depth_resource_description.Format = DXGI_FORMAT_R32_FLOAT;
		depth_resource_description.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
		depth_resource_description.Texture2D.MostDetailedMip = 0u;
		depth_resource_description.Texture2D.MipLevels = 1u;
		hresult = ID3D11Device1_CreateShaderResourceView(renderer->device,
			(ID3D11Resource *)renderer->yarn_shadow_depth_texture[side_index],
			&depth_resource_description, &renderer->yarn_shadow_depth_srv[side_index]);
		if (FAILED(hresult))
		{
			silk_renderer_report_failure(renderer, "CreateShaderResourceView(hosiery yarn depth)", hresult);
			goto cleanup;
		}
	}
	SILK_DEBUG_LOG("Created independent 1024x1024 yarn coverage/depth targets for both hosiery legs.\n");
	success = 1;
cleanup:
	free(vertex_shader_data);
	free(pixel_shader_data);
	return success;
}

#ifdef SILK_DEBUG
static void silk_renderer_gpu_query_slot_reset(SilkRendererGpuQuerySlot *slot)
{
	if (slot == NULL)
		return;

	slot->frame_index = 0u;
	slot->timestamp_frequency = 0u;
	slot->shadow_begin_ticks = 0u;
	slot->shadow_end_ticks = 0u;
	slot->scene_begin_ticks = 0u;
	slot->scene_end_ticks = 0u;
	slot->active = 0;
	slot->discarded = 0;
	slot->disjoint_ready = 0;
	slot->shadow_valid = 0;
	slot->shadow_begin_ready = 0;
	slot->shadow_end_ready = 0;
	slot->scene_begin_issued = 0;
	slot->scene_end_issued = 0;
	slot->scene_begin_ready = 0;
	slot->scene_end_ready = 0;
}

static void silk_renderer_gpu_profiler_destroy(SilkRenderer *renderer)
{
	UINT slot_index;
	UINT pending_count = 0u;

	if (renderer == NULL)
		return;

	for (slot_index = 0u; slot_index < SILK_RENDERER_GPU_QUERY_RING_SIZE; ++slot_index)
	{
		SilkRendererGpuQuerySlot *slot = &renderer->gpu_profiler.slots[slot_index];
		if (slot->active)
			++pending_count;
		if (slot->scene_end_query != NULL)
			ID3D11Query_Release(slot->scene_end_query);
		if (slot->scene_begin_query != NULL)
			ID3D11Query_Release(slot->scene_begin_query);
		if (slot->shadow_end_query != NULL)
			ID3D11Query_Release(slot->shadow_end_query);
		if (slot->shadow_begin_query != NULL)
			ID3D11Query_Release(slot->shadow_begin_query);
		if (slot->disjoint_query != NULL)
			ID3D11Query_Release(slot->disjoint_query);
		ZeroMemory(slot, sizeof(*slot));
	}

	for (slot_index = 0u; slot_index < pending_count; ++slot_index)
		silk_debug_gpu_note_drop();
	ZeroMemory(&renderer->gpu_profiler, sizeof(renderer->gpu_profiler));
}

static int silk_renderer_gpu_create_query(
	SilkRenderer *renderer,
	ID3D11Query **query,
	D3D11_QUERY query_type,
	const char *operation)
{
	D3D11_QUERY_DESC description;
	HRESULT hresult;

	ZeroMemory(&description, sizeof(description));
	description.Query = query_type;
	description.MiscFlags = 0u;
	hresult = ID3D11Device1_CreateQuery(renderer->device, &description, query);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, operation, hresult);
		silk_debug_gpu_note_error();
		return 0;
	}
	return 1;
}

static void silk_renderer_gpu_profiler_initialize(SilkRenderer *renderer)
{
	UINT slot_index;

	if (renderer == NULL || renderer->device == NULL || renderer->context == NULL)
		return;

	for (slot_index = 0u; slot_index < SILK_RENDERER_GPU_QUERY_RING_SIZE; ++slot_index)
	{
		SilkRendererGpuQuerySlot *slot = &renderer->gpu_profiler.slots[slot_index];
		if (!silk_renderer_gpu_create_query(renderer, &slot->disjoint_query,
				D3D11_QUERY_TIMESTAMP_DISJOINT, "CreateQuery(TIMESTAMP_DISJOINT)") ||
			!silk_renderer_gpu_create_query(renderer, &slot->shadow_begin_query,
				D3D11_QUERY_TIMESTAMP, "CreateQuery(yarn-shadow begin timestamp)") ||
			!silk_renderer_gpu_create_query(renderer, &slot->shadow_end_query,
				D3D11_QUERY_TIMESTAMP, "CreateQuery(yarn-shadow end timestamp)") ||
			!silk_renderer_gpu_create_query(renderer, &slot->scene_begin_query,
				D3D11_QUERY_TIMESTAMP, "CreateQuery(scene begin timestamp)") ||
			!silk_renderer_gpu_create_query(renderer, &slot->scene_end_query,
				D3D11_QUERY_TIMESTAMP, "CreateQuery(scene end timestamp)"))
		{
			silk_debug_log("GPU timestamp profiler disabled; renderer initialization will continue without GPU timing.\n");
			silk_renderer_gpu_profiler_destroy(renderer);
			return;
		}
	}
	renderer->gpu_profiler.enabled = 1;
	silk_debug_log("GPU timestamp profiler initialized: %u query slots, polling begins 3 frames later.\n",
				   (unsigned int)SILK_RENDERER_GPU_QUERY_RING_SIZE);
}

static int silk_renderer_gpu_read_timestamp(
	SilkRenderer *renderer,
	ID3D11Query *query,
	UINT64 *ticks,
	int *ready,
	const char *operation)
{
	HRESULT hresult;

	if (*ready)
		return 1;
	hresult = ID3D11DeviceContext1_GetData(
		renderer->context,
		(ID3D11Asynchronous *)query,
		ticks,
		(UINT)sizeof(*ticks),
		D3D11_ASYNC_GETDATA_DONOTFLUSH);
	if (hresult == S_FALSE)
		return 0;
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, operation, hresult);
		silk_debug_gpu_note_error();
		renderer->gpu_profiler.enabled = 0;
		return -1;
	}
	*ready = 1;
	return 1;
}

static void silk_renderer_gpu_profiler_retire_slot(
	SilkRenderer *renderer,
	SilkRendererGpuQuerySlot *slot,
	int dropped)
{
	SilkRendererGpuProfiler *profiler = &renderer->gpu_profiler;

	if (dropped)
		silk_debug_gpu_note_drop();
	silk_renderer_gpu_query_slot_reset(slot);
	if (profiler->pending_count > 0u)
		--profiler->pending_count;
	profiler->next_read = (profiler->next_read + 1u) % SILK_RENDERER_GPU_QUERY_RING_SIZE;
}

static void silk_renderer_gpu_profiler_poll_oldest(SilkRenderer *renderer)
{
	SilkRendererGpuProfiler *profiler = &renderer->gpu_profiler;
	SilkRendererGpuQuerySlot *slot;
	D3D11_QUERY_DATA_TIMESTAMP_DISJOINT disjoint_data;
	HRESULT hresult;
	int shadow_begin_result = 1;
	int shadow_end_result = 1;
	int scene_begin_result;
	int scene_end_result;

	if (!profiler->enabled || profiler->pending_count == 0u)
		return;
	slot = &profiler->slots[profiler->next_read];
	if (!slot->active || profiler->frame_index < slot->frame_index ||
		profiler->frame_index - slot->frame_index < 3u)
		return;

	if (!slot->disjoint_ready)
	{
		ZeroMemory(&disjoint_data, sizeof(disjoint_data));
		hresult = ID3D11DeviceContext1_GetData(
			renderer->context,
			(ID3D11Asynchronous *)slot->disjoint_query,
			&disjoint_data,
			(UINT)sizeof(disjoint_data),
			D3D11_ASYNC_GETDATA_DONOTFLUSH);
		if (hresult == S_FALSE)
			return;
		if (FAILED(hresult))
		{
			silk_renderer_report_failure(renderer, "GetData(TIMESTAMP_DISJOINT)", hresult);
			silk_debug_gpu_note_error();
			profiler->enabled = 0;
			return;
		}
		slot->disjoint_ready = 1;
		if (disjoint_data.Disjoint || disjoint_data.Frequency == 0u)
		{
			silk_renderer_gpu_profiler_retire_slot(renderer, slot, 1);
			return;
		}
		slot->timestamp_frequency = disjoint_data.Frequency;
	}

	if (slot->discarded)
	{
		silk_renderer_gpu_profiler_retire_slot(renderer, slot, 1);
		return;
	}

	if (slot->shadow_valid)
	{
		shadow_begin_result = silk_renderer_gpu_read_timestamp(
			renderer, slot->shadow_begin_query, &slot->shadow_begin_ticks,
			&slot->shadow_begin_ready, "GetData(yarn-shadow begin timestamp)");
		if (shadow_begin_result < 0)
			return;
		shadow_end_result = silk_renderer_gpu_read_timestamp(
			renderer, slot->shadow_end_query, &slot->shadow_end_ticks,
			&slot->shadow_end_ready, "GetData(yarn-shadow end timestamp)");
		if (shadow_end_result < 0)
			return;
	}
	scene_begin_result = silk_renderer_gpu_read_timestamp(
		renderer, slot->scene_begin_query, &slot->scene_begin_ticks,
		&slot->scene_begin_ready, "GetData(scene begin timestamp)");
	if (scene_begin_result < 0)
		return;
	scene_end_result = silk_renderer_gpu_read_timestamp(
		renderer, slot->scene_end_query, &slot->scene_end_ticks,
		&slot->scene_end_ready, "GetData(scene end timestamp)");
	if (scene_end_result < 0)
		return;
	if (shadow_begin_result == 0 || shadow_end_result == 0 ||
		scene_begin_result == 0 || scene_end_result == 0)
		return;

	if (slot->scene_end_ticks <= slot->scene_begin_ticks ||
		(slot->shadow_valid && slot->shadow_end_ticks <= slot->shadow_begin_ticks))
	{
		silk_debug_gpu_note_error();
		silk_renderer_gpu_profiler_retire_slot(renderer, slot, 1);
		return;
	}
	{
		const double frequency = (double)slot->timestamp_frequency;
		const double scene_ms =
			(double)(slot->scene_end_ticks - slot->scene_begin_ticks) * 1000.0 / frequency;
		if (isfinite(scene_ms) && scene_ms >= 0.0)
			silk_debug_gpu_record("renderer.scene_draw_gpu", scene_ms);
		else
			silk_debug_gpu_note_error();
		if (slot->shadow_valid)
		{
			const double shadow_ms =
				(double)(slot->shadow_end_ticks - slot->shadow_begin_ticks) * 1000.0 / frequency;
			if (isfinite(shadow_ms) && shadow_ms >= 0.0)
				silk_debug_gpu_record("renderer.yarn_shadow_gpu", shadow_ms);
			else
				silk_debug_gpu_note_error();
		}
	}
	silk_renderer_gpu_profiler_retire_slot(renderer, slot, 0);
}

static SilkRendererGpuQuerySlot *silk_renderer_gpu_profiler_begin_frame(SilkRenderer *renderer)
{
	SilkRendererGpuProfiler *profiler = &renderer->gpu_profiler;
	SilkRendererGpuQuerySlot *slot;

	++profiler->frame_index;
	silk_renderer_gpu_profiler_poll_oldest(renderer);
	if (!profiler->enabled)
		return NULL;
	if (profiler->pending_count >= SILK_RENDERER_GPU_QUERY_RING_SIZE)
	{
		silk_debug_gpu_note_drop();
		return NULL;
	}

	slot = &profiler->slots[profiler->next_write];
	if (slot->active)
	{
		silk_debug_gpu_note_error();
		profiler->enabled = 0;
		return NULL;
	}
	silk_renderer_gpu_query_slot_reset(slot);
	slot->active = 1;
	slot->frame_index = profiler->frame_index;
	++profiler->pending_count;
	profiler->next_write = (profiler->next_write + 1u) % SILK_RENDERER_GPU_QUERY_RING_SIZE;
	ID3D11DeviceContext1_Begin(renderer->context, (ID3D11Asynchronous *)slot->disjoint_query);
	return slot;
}

static void silk_renderer_gpu_profiler_mark_shadow_begin(
	SilkRenderer *renderer,
	SilkRendererGpuQuerySlot *slot)
{
	if (renderer == NULL || slot == NULL || !slot->active || slot->discarded)
		return;
	ID3D11DeviceContext1_End(renderer->context, (ID3D11Asynchronous *)slot->shadow_begin_query);
}

static void silk_renderer_gpu_profiler_mark_shadow_end(
	SilkRenderer *renderer,
	SilkRendererGpuQuerySlot *slot)
{
	if (renderer == NULL || slot == NULL || !slot->active || slot->discarded)
		return;
	ID3D11DeviceContext1_End(renderer->context, (ID3D11Asynchronous *)slot->shadow_end_query);
	slot->shadow_valid = 1;
}

static void silk_renderer_gpu_profiler_mark_scene_begin(
	SilkRenderer *renderer,
	SilkRendererGpuQuerySlot *slot)
{
	if (renderer == NULL || slot == NULL || !slot->active || slot->discarded)
		return;
	ID3D11DeviceContext1_End(renderer->context, (ID3D11Asynchronous *)slot->scene_begin_query);
	slot->scene_begin_issued = 1;
}

static void silk_renderer_gpu_profiler_mark_scene_end(
	SilkRenderer *renderer,
	SilkRendererGpuQuerySlot *slot)
{
	if (renderer == NULL || slot == NULL || !slot->active || slot->discarded)
		return;
	ID3D11DeviceContext1_End(renderer->context, (ID3D11Asynchronous *)slot->scene_end_query);
	slot->scene_end_issued = 1;
}

static void silk_renderer_gpu_profiler_end_frame(
	SilkRenderer *renderer,
	SilkRendererGpuQuerySlot *slot,
	int completed)
{
	if (renderer == NULL || slot == NULL || !slot->active)
		return;
	if (!completed || !slot->scene_begin_issued || !slot->scene_end_issued)
		slot->discarded = 1;
	ID3D11DeviceContext1_End(renderer->context, (ID3D11Asynchronous *)slot->disjoint_query);
}
#define SILK_RENDERER_GPU_FRAME_ABORT() silk_renderer_gpu_profiler_end_frame(renderer, gpu_slot, 0)
#else
#define SILK_RENDERER_GPU_FRAME_ABORT() ((void)0)
#endif

static int silk_renderer_update_yarn_shadow(SilkRenderer *renderer, void *gpu_query_slot)
{
	const FLOAT clear_coverage[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	const UINT strides[2] = {(UINT)sizeof(SilkRendererDebugVertex),
		(UINT)sizeof(SilkRendererHosieryVertex)};
	const UINT offsets[2] = {0u, 0u};
	ID3D11ShaderResourceView *null_resources[4] = {NULL, NULL, NULL, NULL};
	D3D11_VIEWPORT viewport;
	SilkRendererHosieryShadowConstants constants;
	D3D11_MAPPED_SUBRESOURCE mapped;
	SilkVec3 body_local_light_direction;
	double direction_delta_x;
	double direction_delta_y;
	double direction_delta_z;
	double direction_delta_squared;
	float light_mvp[16];
	float light_matrix[16];
	UINT side_index;
	HRESULT hresult;
	int success = 0;
	ZeroMemory(&viewport, sizeof(viewport));
	viewport.TopLeftX = 0.0f;
	viewport.TopLeftY = 0.0f;
	viewport.Width = (FLOAT)SILK_RENDERER_HOSIERY_SHADOW_SIZE;
	viewport.Height = (FLOAT)SILK_RENDERER_HOSIERY_SHADOW_SIZE;
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;

	if (renderer == NULL || renderer->context == NULL || renderer->render_target_view == NULL ||
		renderer->depth_stencil_view == NULL || renderer->hosiery_shadow_vertex_shader == NULL ||
		renderer->hosiery_shadow_pixel_shader == NULL || renderer->hosiery_shadow_input_layout == NULL ||
		renderer->hosiery_shadow_constants == NULL || renderer->hosiery_shadow_rasterizer_state == NULL ||
		renderer->hosiery_shadow_depth_state == NULL || renderer->solid_blend_state == NULL ||
		renderer->stocking_geometry_version == 0u ||
		renderer->body_transform_initialized != 1)
	{
		silk_debug_report_failure("silk_renderer_update_yarn_shadow state", E_FAIL, ERROR_SUCCESS);
		return 0;
	}
	if (!silk_math_body_transform_vector_to_local(
			&renderer->body_transform,
			(SilkVec3){-0.73f, 0.52f, 0.87f},
			&body_local_light_direction) ||
		!silk_math_normalize_vec3(body_local_light_direction, &body_local_light_direction))
	{
		silk_debug_report_failure("Transform yarn-shadow light direction to body-local space", E_FAIL, ERROR_SUCCESS);
		return 0;
	}
	direction_delta_x =
		(double)body_local_light_direction.x - (double)renderer->yarn_shadow_light_direction_local.x;
	direction_delta_y =
		(double)body_local_light_direction.y - (double)renderer->yarn_shadow_light_direction_local.y;
	direction_delta_z =
		(double)body_local_light_direction.z - (double)renderer->yarn_shadow_light_direction_local.z;
	direction_delta_squared =
		direction_delta_x * direction_delta_x +
		direction_delta_y * direction_delta_y +
		direction_delta_z * direction_delta_z;
	if (renderer->yarn_shadow_version == renderer->stocking_geometry_version &&
		renderer->yarn_shadow_light_direction_valid == 1 &&
		direction_delta_squared <= 0.000018)
		return 1;
	if (!silk_renderer_build_yarn_shadow_matrices(
			body_local_light_direction, light_mvp, light_matrix))
	{
		silk_debug_report_failure("Build body-local hosiery yarn-shadow light matrices", E_FAIL, ERROR_SUCCESS);
		return 0;
	}
	ZeroMemory(&mapped, sizeof(mapped));
	hresult = ID3D11DeviceContext1_Map(renderer->context,
		(ID3D11Resource *)renderer->hosiery_shadow_constants, 0u,
		D3D11_MAP_WRITE_DISCARD, 0u, &mapped);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "Map(hosiery shadow constants)", hresult);
		goto cleanup;
	}
	if (mapped.pData == NULL)
	{
		ID3D11DeviceContext1_Unmap(renderer->context,
			(ID3D11Resource *)renderer->hosiery_shadow_constants, 0u);
		silk_debug_report_failure("Map(hosiery shadow constants) returned null", E_FAIL, ERROR_SUCCESS);
		goto cleanup;
	}
	memcpy(constants.light_mvp, light_mvp, sizeof(constants.light_mvp));
	memcpy(mapped.pData, &constants, sizeof(constants));
	ID3D11DeviceContext1_Unmap(renderer->context,
		(ID3D11Resource *)renderer->hosiery_shadow_constants, 0u);
	ID3D11DeviceContext1_PSSetShaderResources(renderer->context, 0u, 4u, null_resources);
	ID3D11DeviceContext1_RSSetViewports(renderer->context, 1u, &viewport);
	ID3D11DeviceContext1_RSSetState(renderer->context, renderer->hosiery_shadow_rasterizer_state);
	ID3D11DeviceContext1_OMSetDepthStencilState(renderer->context, renderer->hosiery_shadow_depth_state, 0u);
	ID3D11DeviceContext1_OMSetBlendState(renderer->context, renderer->solid_blend_state, NULL, 0xffffffffu);
	ID3D11DeviceContext1_IASetInputLayout(renderer->context, renderer->hosiery_shadow_input_layout);
	ID3D11DeviceContext1_IASetPrimitiveTopology(renderer->context, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	ID3D11DeviceContext1_VSSetShader(renderer->context, renderer->hosiery_shadow_vertex_shader, NULL, 0u);
	ID3D11DeviceContext1_PSSetShader(renderer->context, renderer->hosiery_shadow_pixel_shader, NULL, 0u);
	{
		ID3D11Buffer *constant_buffers[1] = {renderer->hosiery_shadow_constants};
		ID3D11DeviceContext1_VSSetConstantBuffers(renderer->context, 0u, 1u, constant_buffers);
	}
#ifdef SILK_DEBUG
	silk_renderer_gpu_profiler_mark_shadow_begin(
		renderer, (SilkRendererGpuQuerySlot *)gpu_query_slot);
#else
	(void)gpu_query_slot;
#endif
	for (side_index = 0u; side_index < SILK_RENDERER_HOSIERY_SHADOW_LEG_COUNT; ++side_index)
	{
		const UINT mesh_index = side_index == 0u ?
			SILK_RENDERER_DEBUG_STOCKING_LEFT_INDEX : SILK_RENDERER_DEBUG_STOCKING_RIGHT_INDEX;
		const SilkRendererDebugMesh *mesh = &renderer->debug_meshes[mesh_index];
		ID3D11RenderTargetView *render_targets[1] = {renderer->yarn_shadow_coverage_rtv[side_index]};
		ID3D11Buffer *vertex_buffers[2];
		if (render_targets[0] == NULL || renderer->yarn_shadow_depth_dsv[side_index] == NULL ||
			mesh->vertex_buffer == NULL || mesh->hosiery_vertex_buffer == NULL ||
			mesh->index_buffer == NULL || mesh->index_count == 0u)
		{
			silk_debug_report_failure("Hosiery yarn-shadow target or caster mesh is incomplete", E_FAIL, ERROR_SUCCESS);
			goto cleanup;
		}
		ID3D11DeviceContext1_OMSetRenderTargets(renderer->context, 1u, render_targets,
			renderer->yarn_shadow_depth_dsv[side_index]);
		ID3D11DeviceContext1_ClearRenderTargetView(renderer->context, render_targets[0], clear_coverage);
		ID3D11DeviceContext1_ClearDepthStencilView(renderer->context,
			renderer->yarn_shadow_depth_dsv[side_index], D3D11_CLEAR_DEPTH, 1.0f, 0u);
		vertex_buffers[0] = mesh->vertex_buffer;
		vertex_buffers[1] = mesh->hosiery_vertex_buffer;
		ID3D11DeviceContext1_IASetVertexBuffers(renderer->context, 0u, 2u, vertex_buffers, strides, offsets);
		ID3D11DeviceContext1_IASetIndexBuffer(renderer->context, mesh->index_buffer, DXGI_FORMAT_R32_UINT, 0u);
		ID3D11DeviceContext1_DrawIndexed(renderer->context, mesh->index_count, 0u, 0);
	}
#ifdef SILK_DEBUG
	silk_renderer_gpu_profiler_mark_shadow_end(
		renderer, (SilkRendererGpuQuerySlot *)gpu_query_slot);
#endif
	success = 1;
cleanup:
	ID3D11DeviceContext1_OMSetRenderTargets(renderer->context, 1u,
		&renderer->render_target_view, renderer->depth_stencil_view);
	ID3D11DeviceContext1_PSSetShaderResources(renderer->context, 0u, 4u, null_resources);
	viewport.TopLeftX = 0.0f;
	viewport.TopLeftY = 0.0f;
	viewport.Width = (FLOAT)renderer->width;
	viewport.Height = (FLOAT)renderer->height;
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;
	ID3D11DeviceContext1_RSSetViewports(renderer->context, 1u, &viewport);
	if (success)
	{
		memcpy(renderer->yarn_shadow_light_matrix, light_matrix, sizeof(renderer->yarn_shadow_light_matrix));
		renderer->yarn_shadow_version = renderer->stocking_geometry_version;
		renderer->yarn_shadow_light_direction_local = body_local_light_direction;
		renderer->yarn_shadow_light_direction_valid = 1;
	}
	return success;
}

static int silk_renderer_create_device(SilkRenderer *renderer)
{
	ID3D11Device *base_device = NULL;
	ID3D11DeviceContext *base_context = NULL;
	D3D_FEATURE_LEVEL requested_feature_level = D3D_FEATURE_LEVEL_11_1;
	D3D_FEATURE_LEVEL actual_feature_level = 0;
	D3D11_FEATURE_DATA_THREADING threading;
	UINT format_support = 0u;
	UINT srgb_format_support = 0u;
	UINT device_flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
	HRESULT hresult;
	int success = 0;

#ifdef SILK_DEBUG
	device_flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

	hresult = D3D11CreateDevice(NULL,
								D3D_DRIVER_TYPE_HARDWARE,
								NULL,
								device_flags,
								&requested_feature_level,
								1u,
								D3D11_SDK_VERSION,
								&base_device,
								&actual_feature_level,
								&base_context);
	if (FAILED(hresult))
	{
		silk_debug_report_failure("D3D11CreateDevice(Feature Level 11_1)", hresult, ERROR_SUCCESS);
#ifdef SILK_DEBUG
		if (hresult == DXGI_ERROR_SDK_COMPONENT_MISSING)
			SILK_DEBUG_LOG("D3D11 Debug Layer runtime is unavailable; install the matching Windows SDK SDKLayers component before running Debug renderer acceptance.\n");
#endif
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

#ifdef SILK_DEBUG
	hresult = ID3D11Device_QueryInterface(
		base_device,
		&IID_ID3D11InfoQueue,
		(void **)&renderer->debug_info_queue);
	if (FAILED(hresult))
	{
		silk_debug_report_failure("QueryInterface(ID3D11InfoQueue)", hresult, ERROR_SUCCESS);
		goto cleanup;
	}
	SILK_DEBUG_LOG("D3D11 Debug Layer enabled; InfoQueue will be audited during renderer teardown.\n");
#endif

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

	hresult = ID3D11Device1_CheckFormatSupport(
		renderer->device,
		DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,
		&srgb_format_support);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(
			renderer,
			"CheckFormatSupport(R8G8B8A8_UNORM_SRGB)",
			hresult);
		goto cleanup;
	}
	if ((srgb_format_support &
		(D3D11_FORMAT_SUPPORT_RENDER_TARGET | D3D11_FORMAT_SUPPORT_BLENDABLE)) !=
		(D3D11_FORMAT_SUPPORT_RENDER_TARGET | D3D11_FORMAT_SUPPORT_BLENDABLE))
	{
		silk_debug_report_failure(
			"R8G8B8A8_UNORM_SRGB render-target/blend support",
			E_FAIL,
			ERROR_SUCCESS);
		goto cleanup;
	}

	SILK_DEBUG_LOG(
		"D3D device ready: Feature Level 11_1, R8G8B8A8_UNORM RT=0x%08x, "
		"R8G8B8A8_UNORM_SRGB RT/blend=0x%08x.\n",
		format_support,
		srgb_format_support);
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
	D3D11_RENDER_TARGET_VIEW_DESC view_description;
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

	/*
	 * The UNORM flip-model back buffer accepts an sRGB RTV view. This performs
	 * the single linear-to-sRGB conversion for all scene output.
	 */
	ZeroMemory(&view_description, sizeof(view_description));
	view_description.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
	view_description.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
	view_description.Texture2D.MipSlice = 0u;
	hresult = ID3D11Device1_CreateRenderTargetView(
		renderer->device,
		(ID3D11Resource *)back_buffer,
		&view_description,
		&renderer->render_target_view);
	ID3D11Texture2D_Release(back_buffer);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(
			renderer,
			"ID3D11Device1::CreateRenderTargetView(R8G8B8A8_UNORM_SRGB)",
			hresult);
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
#ifdef SILK_DEBUG
	silk_renderer_gpu_profiler_initialize(renderer);
#endif
	if (!silk_renderer_create_swap_chain(renderer))
		goto failure;
	if (!silk_renderer_create_render_target(renderer))
		goto failure;
	if (!silk_renderer_create_depth_target(renderer))
		goto failure;
	if (!silk_renderer_create_solid_pipeline(renderer))
		goto failure;
	{
		char resource_error[512];
		if (!silk_resources_load_skin_textures(renderer, resource_error, sizeof(resource_error)))
		{
			SILK_DEBUG_LOG("Skin texture initialization failed: %s\\n", resource_error);
			goto failure;
		}
	}
	if (!silk_renderer_create_skin_pipeline(renderer))
		goto failure;
	if (!silk_renderer_create_torso_skin_pipeline(renderer))
		goto failure;
	if (!silk_renderer_create_hosiery_pipeline(renderer))
		goto failure;
	if (!silk_renderer_create_skirt_pipeline(renderer))
		goto failure;
	if (!silk_renderer_create_briefs_pipeline(renderer))
		goto failure;
	if (!silk_renderer_create_debug_meshes(renderer, scene))
		goto failure;
	renderer->stocking_geometry_version = 1u;
	renderer->yarn_shadow_version = 0u;
	if (!silk_renderer_create_yarn_shadow_resources(renderer))
		goto failure;
	if (!silk_renderer_create_edge_shadow_resources(renderer, scene->skirt_simulation.edge_shadow_rgba))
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
	SilkRendererDebugVertex *positions;
	SilkRendererHosieryVertex *attributes;
	D3D11_MAPPED_SUBRESOURCE mapped_positions;
	D3D11_MAPPED_SUBRESOURCE mapped_attributes;
	size_t vertex_index;
	HRESULT hresult;

	if (renderer == NULL || destination == NULL || source == NULL ||
		renderer->context == NULL || destination->vertex_buffer == NULL ||
		destination->hosiery_vertex_buffer == NULL ||
		destination->dynamic_vertex_buffer != 1 ||
		destination->vertex_count != source->vertex_count ||
		source->positions == NULL || source->normals == NULL ||
		source->rest_positions == NULL || source->rest_wale == NULL ||
		source->uvs == NULL || source->stretch == NULL)
	{
		silk_debug_report_failure("dynamic stocking vertex/attribute stream state", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}
	for (vertex_index = 0u; vertex_index < source->vertex_count; ++vertex_index)
	{
		const SilkVec3 position = source->positions[vertex_index];
		const SilkVec3 normal = source->normals[vertex_index];
		const SilkVec3 rest_position = source->rest_positions[vertex_index];
		const SilkVec3 rest_wale = source->rest_wale[vertex_index];
		const float u = source->uvs[2u * vertex_index];
		const float v = source->uvs[2u * vertex_index + 1u];
		const float stretch = source->stretch[vertex_index];
		if (!isfinite((double)position.x) || !isfinite((double)position.y) || !isfinite((double)position.z) ||
			!isfinite((double)normal.x) || !isfinite((double)normal.y) || !isfinite((double)normal.z) ||
			!isfinite((double)rest_position.x) || !isfinite((double)rest_position.y) || !isfinite((double)rest_position.z) ||
			!isfinite((double)rest_wale.x) || !isfinite((double)rest_wale.y) || !isfinite((double)rest_wale.z) ||
			!isfinite((double)u) || !isfinite((double)v) || !isfinite((double)stretch))
		{
			silk_debug_report_failure("dynamic stocking/hosiery attribute finite validation", E_FAIL, ERROR_SUCCESS);
			return 0;
		}
	}

	ZeroMemory(&mapped_positions, sizeof(mapped_positions));
	hresult = ID3D11DeviceContext1_Map(
		renderer->context, (ID3D11Resource *)destination->vertex_buffer,
		0u, D3D11_MAP_WRITE_DISCARD, 0u, &mapped_positions);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "Map(dynamic stocking position/normal buffer)", hresult);
		return 0;
	}
	if (mapped_positions.pData == NULL)
	{
		ID3D11DeviceContext1_Unmap(renderer->context, (ID3D11Resource *)destination->vertex_buffer, 0u);
		silk_debug_report_failure("Map(dynamic stocking position/normal buffer) returned null", E_FAIL, ERROR_SUCCESS);
		return 0;
	}

	ZeroMemory(&mapped_attributes, sizeof(mapped_attributes));
	hresult = ID3D11DeviceContext1_Map(
		renderer->context, (ID3D11Resource *)destination->hosiery_vertex_buffer,
		0u, D3D11_MAP_WRITE_DISCARD, 0u, &mapped_attributes);
	if (FAILED(hresult))
	{
		ID3D11DeviceContext1_Unmap(renderer->context, (ID3D11Resource *)destination->vertex_buffer, 0u);
		silk_renderer_report_failure(renderer, "Map(dynamic hosiery attribute buffer)", hresult);
		return 0;
	}
	if (mapped_attributes.pData == NULL)
	{
		ID3D11DeviceContext1_Unmap(renderer->context, (ID3D11Resource *)destination->hosiery_vertex_buffer, 0u);
		ID3D11DeviceContext1_Unmap(renderer->context, (ID3D11Resource *)destination->vertex_buffer, 0u);
		silk_debug_report_failure("Map(dynamic hosiery attribute buffer) returned null", E_FAIL, ERROR_SUCCESS);
		return 0;
	}

	positions = (SilkRendererDebugVertex *)mapped_positions.pData;
	attributes = (SilkRendererHosieryVertex *)mapped_attributes.pData;
	for (vertex_index = 0u; vertex_index < source->vertex_count; ++vertex_index)
	{
		positions[vertex_index].position = source->positions[vertex_index];
		positions[vertex_index].normal = source->normals[vertex_index];
		attributes[vertex_index].uv[0] = source->uvs[2u * vertex_index];
		attributes[vertex_index].uv[1] = source->uvs[2u * vertex_index + 1u];
		attributes[vertex_index].rest_wale = source->rest_wale[vertex_index];
		attributes[vertex_index].rest_position = source->rest_positions[vertex_index];
		attributes[vertex_index].stretch = source->stretch[vertex_index];
	}
	ID3D11DeviceContext1_Unmap(renderer->context, (ID3D11Resource *)destination->hosiery_vertex_buffer, 0u);
	ID3D11DeviceContext1_Unmap(renderer->context, (ID3D11Resource *)destination->vertex_buffer, 0u);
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

	if (!silk_renderer_update_one_stocking_mesh(
			renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_STOCKING_LEFT_INDEX], &scene->stockings[0]) ||
		!silk_renderer_update_one_stocking_mesh(
			renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_STOCKING_RIGHT_INDEX], &scene->stockings[1]))
		return 0;
	++renderer->stocking_geometry_version;
	if (renderer->stocking_geometry_version == 0u)
	{
		renderer->stocking_geometry_version = 1u;
		renderer->yarn_shadow_version = 0u;
	}
	return 1;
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
	if (!silk_renderer_update_one_geometry_mesh(renderer,
			&renderer->debug_meshes[SILK_RENDERER_DEBUG_SKIRT_OUTER_INDEX],
			&scene->skirt_simulation.render_mesh) ||
		!silk_renderer_update_one_geometry_mesh(renderer,
			&renderer->debug_meshes[SILK_RENDERER_DEBUG_SKIRT_HEM_INDEX],
			&scene->skirt_simulation.hem_facing_mesh))
		return 0;
	return silk_renderer_update_edge_shadow(renderer, scene->skirt_simulation.edge_shadow_rgba);
}

static int silk_renderer_draw_skin_mesh(
	SilkRenderer *renderer,
	const SilkCamera *camera,
	const SilkRendererDebugMesh *mesh,
	UINT leg_index,
	const float mvp[16],
	const float body_rotation[16])
{
	const UINT strides[2] = {
		(UINT)sizeof(SilkRendererDebugVertex),
		(UINT)sizeof(SilkRendererUvVertex)
	};
	const UINT offsets[2] = {0u, 0u};
	ID3D11Buffer *vertex_buffers[2];
	ID3D11Buffer *constant_buffers[1];
	ID3D11ShaderResourceView *resources[6];
	ID3D11SamplerState *samplers[5];
	ID3D11ShaderResourceView *null_resources[6] = {NULL, NULL, NULL, NULL, NULL, NULL};
	D3D11_MAPPED_SUBRESOURCE mapped;
	SilkRendererSkinConstants constants;
	HRESULT hresult;

	if (renderer == NULL || camera == NULL || mesh == NULL || mvp == NULL || body_rotation == NULL ||
		leg_index >= SILK_RENDERER_HOSIERY_SHADOW_LEG_COUNT ||
		renderer->skin_vertex_shader == NULL || renderer->skin_pixel_shader == NULL ||
		renderer->skin_input_layout == NULL || renderer->skin_constants == NULL ||
		renderer->skin_photo_srv == NULL || renderer->skin_dermis_srv == NULL ||
		renderer->skin_grain_srv == NULL || renderer->edge_shadow_srv == NULL ||
		renderer->yarn_shadow_depth_srv[leg_index] == NULL ||
		renderer->yarn_shadow_coverage_srv[leg_index] == NULL ||
		renderer->skin_photo_sampler == NULL || renderer->skin_dermis_sampler == NULL ||
		renderer->skin_grain_sampler == NULL || renderer->edge_shadow_sampler == NULL ||
		renderer->hosiery_shadow_sampler == NULL ||
		mesh->vertex_buffer == NULL || mesh->uv_vertex_buffer == NULL ||
		mesh->index_buffer == NULL || mesh->index_count == 0u)
	{
		silk_debug_report_failure("skin draw resource state", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	ZeroMemory(&constants, sizeof(constants));
	memcpy(constants.mvp, mvp, sizeof(constants.mvp));
	memcpy(constants.body_rotation, body_rotation, sizeof(constants.body_rotation));
	memcpy(
		constants.yarn_light_matrix,
		renderer->yarn_shadow_light_matrix,
		sizeof(constants.yarn_light_matrix));
	constants.view_direction[0] = -camera->forward.x;
	constants.view_direction[1] = -camera->forward.y;
	constants.view_direction[2] = -camera->forward.z;
	if (leg_index == 0u)
	{
		/* HTML createLeg(side=-1): skin material side=+1, offset=(0.23,0.64). */
		constants.skin_parameters[0] = 1.0f;
		constants.skin_parameters[1] = 3.0f;
		constants.skin_parameters[2] = 0.23f;
		constants.skin_parameters[3] = 0.64f;
	}
	else
	{
		/* HTML createLeg(side=+1): skin material side=-1, offset=(0.78,0.17). */
		constants.skin_parameters[0] = -1.0f;
		constants.skin_parameters[1] = 3.0f;
		constants.skin_parameters[2] = 0.78f;
		constants.skin_parameters[3] = 0.17f;
	}

	ZeroMemory(&mapped, sizeof(mapped));
	hresult = ID3D11DeviceContext1_Map(
		renderer->context,
		(ID3D11Resource *)renderer->skin_constants,
		0u,
		D3D11_MAP_WRITE_DISCARD,
		0u,
		&mapped);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "Map(skin constants)", hresult);
		return 0;
	}
	if (mapped.pData == NULL)
	{
		ID3D11DeviceContext1_Unmap(
			renderer->context, (ID3D11Resource *)renderer->skin_constants, 0u);
		silk_debug_report_failure("Map(skin constants) returned null", E_FAIL, ERROR_SUCCESS);
		return 0;
	}
	memcpy(mapped.pData, &constants, sizeof(constants));
	ID3D11DeviceContext1_Unmap(
		renderer->context, (ID3D11Resource *)renderer->skin_constants, 0u);

	vertex_buffers[0] = mesh->vertex_buffer;
	vertex_buffers[1] = mesh->uv_vertex_buffer;
	constant_buffers[0] = renderer->skin_constants;
	resources[0] = renderer->skin_photo_srv;
	resources[1] = renderer->skin_dermis_srv;
	resources[2] = renderer->skin_grain_srv;
	resources[3] = renderer->edge_shadow_srv;
	resources[4] = renderer->yarn_shadow_depth_srv[leg_index];
	resources[5] = renderer->yarn_shadow_coverage_srv[leg_index];
	samplers[0] = renderer->skin_photo_sampler;
	samplers[1] = renderer->skin_dermis_sampler;
	samplers[2] = renderer->skin_grain_sampler;
	samplers[3] = renderer->edge_shadow_sampler;
	samplers[4] = renderer->hosiery_shadow_sampler;

	ID3D11DeviceContext1_RSSetState(renderer->context, renderer->solid_rasterizer_state);
	ID3D11DeviceContext1_OMSetDepthStencilState(renderer->context, renderer->solid_depth_state, 0u);
	ID3D11DeviceContext1_OMSetBlendState(renderer->context, renderer->solid_blend_state, NULL, 0xffffffffu);
	ID3D11DeviceContext1_IASetInputLayout(renderer->context, renderer->skin_input_layout);
	ID3D11DeviceContext1_IASetPrimitiveTopology(
		renderer->context, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	ID3D11DeviceContext1_IASetVertexBuffers(
		renderer->context, 0u, 2u, vertex_buffers, strides, offsets);
	ID3D11DeviceContext1_IASetIndexBuffer(
		renderer->context, mesh->index_buffer, DXGI_FORMAT_R32_UINT, 0u);
	ID3D11DeviceContext1_VSSetShader(renderer->context, renderer->skin_vertex_shader, NULL, 0u);
	ID3D11DeviceContext1_PSSetShader(renderer->context, renderer->skin_pixel_shader, NULL, 0u);
	ID3D11DeviceContext1_VSSetConstantBuffers(renderer->context, 0u, 1u, constant_buffers);
	ID3D11DeviceContext1_PSSetConstantBuffers(renderer->context, 0u, 1u, constant_buffers);
	ID3D11DeviceContext1_PSSetShaderResources(renderer->context, 0u, 6u, resources);
	ID3D11DeviceContext1_PSSetSamplers(renderer->context, 0u, 5u, samplers);
	ID3D11DeviceContext1_DrawIndexed(renderer->context, mesh->index_count, 0u, 0);

	/* Do not retain yarn SRVs across the next frame's shadow render-target bind. */
	ID3D11DeviceContext1_PSSetShaderResources(renderer->context, 0u, 6u, null_resources);
	ID3D11DeviceContext1_RSSetState(renderer->context, renderer->solid_rasterizer_state);
	ID3D11DeviceContext1_OMSetDepthStencilState(renderer->context, renderer->solid_depth_state, 0u);
	ID3D11DeviceContext1_OMSetBlendState(renderer->context, renderer->solid_blend_state, NULL, 0xffffffffu);
	ID3D11DeviceContext1_IASetInputLayout(renderer->context, renderer->solid_input_layout);
	ID3D11DeviceContext1_VSSetShader(renderer->context, renderer->solid_vertex_shader, NULL, 0u);
	ID3D11DeviceContext1_PSSetShader(renderer->context, renderer->solid_pixel_shader, NULL, 0u);
	return 1;
}

static int silk_renderer_draw_torso_skin_mesh(
	SilkRenderer *renderer,
	const SilkCamera *camera,
	const SilkRendererDebugMesh *mesh,
	ID3D11PixelShader *pixel_shader,
	const float mvp[16],
	const float body_rotation[16])
{
	const UINT strides[2] = {
		(UINT)sizeof(SilkRendererDebugVertex),
		(UINT)sizeof(SilkRendererTorsoVertex)
	};
	const UINT offsets[2] = {0u, 0u};
	ID3D11Buffer *vertex_buffers[2];
	ID3D11Buffer *constant_buffers[1];
	ID3D11ShaderResourceView *resources[4];
	ID3D11ShaderResourceView *null_resources[4] = {NULL, NULL, NULL, NULL};
	ID3D11SamplerState *samplers[4];
	D3D11_MAPPED_SUBRESOURCE mapped;
	SilkRendererSkinConstants constants;
	HRESULT hresult;

	if (renderer == NULL || camera == NULL || mesh == NULL || pixel_shader == NULL ||
		mvp == NULL || body_rotation == NULL ||
		renderer->context == NULL || renderer->torso_skin_vertex_shader == NULL ||
		renderer->torso_skin_input_layout == NULL || renderer->skin_constants == NULL ||
		renderer->skin_photo_srv == NULL || renderer->skin_dermis_srv == NULL ||
		renderer->skin_grain_srv == NULL || renderer->edge_shadow_srv == NULL ||
		renderer->skin_photo_sampler == NULL || renderer->skin_dermis_sampler == NULL ||
		renderer->skin_grain_sampler == NULL || renderer->edge_shadow_sampler == NULL ||
		renderer->solid_rasterizer_state == NULL || renderer->solid_depth_state == NULL ||
		renderer->solid_blend_state == NULL || renderer->solid_input_layout == NULL ||
		renderer->solid_vertex_shader == NULL || renderer->solid_pixel_shader == NULL ||
		mesh->vertex_buffer == NULL || mesh->torso_vertex_buffer == NULL ||
		mesh->index_buffer == NULL || mesh->index_count == 0u)
	{
		silk_debug_report_failure("torso skin draw resource state", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	ZeroMemory(&constants, sizeof(constants));
	memcpy(constants.mvp, mvp, sizeof(constants.mvp));
	memcpy(constants.body_rotation, body_rotation, sizeof(constants.body_rotation));
	constants.view_direction[0] = -camera->forward.x;
	constants.view_direction[1] = -camera->forward.y;
	constants.view_direction[2] = -camera->forward.z;
	/*
	 * silk.html navelHeight is 4.187 model units. The remaining parameters
	 * are the shared pelvic skin chart: five tiles and offset (0.51, 0.31).
	 */
	constants.skin_parameters[0] = 4.187f;
	constants.skin_parameters[1] = 5.0f;
	constants.skin_parameters[2] = 0.51f;
	constants.skin_parameters[3] = 0.31f;

	ZeroMemory(&mapped, sizeof(mapped));
	hresult = ID3D11DeviceContext1_Map(
		renderer->context,
		(ID3D11Resource *)renderer->skin_constants,
		0u,
		D3D11_MAP_WRITE_DISCARD,
		0u,
		&mapped);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "Map(torso skin constants)", hresult);
		return 0;
	}
	if (mapped.pData == NULL)
	{
		ID3D11DeviceContext1_Unmap(
			renderer->context, (ID3D11Resource *)renderer->skin_constants, 0u);
		silk_debug_report_failure("Map(torso skin constants) returned null", E_FAIL, ERROR_SUCCESS);
		return 0;
	}
	memcpy(mapped.pData, &constants, sizeof(constants));
	ID3D11DeviceContext1_Unmap(
		renderer->context, (ID3D11Resource *)renderer->skin_constants, 0u);

	vertex_buffers[0] = mesh->vertex_buffer;
	vertex_buffers[1] = mesh->torso_vertex_buffer;
	constant_buffers[0] = renderer->skin_constants;
	resources[0] = renderer->skin_photo_srv;
	resources[1] = renderer->skin_dermis_srv;
	resources[2] = renderer->skin_grain_srv;
	resources[3] = renderer->edge_shadow_srv;
	samplers[0] = renderer->skin_photo_sampler;
	samplers[1] = renderer->skin_dermis_sampler;
	samplers[2] = renderer->skin_grain_sampler;
	samplers[3] = renderer->edge_shadow_sampler;

	ID3D11DeviceContext1_RSSetState(renderer->context, renderer->solid_rasterizer_state);
	ID3D11DeviceContext1_OMSetDepthStencilState(
		renderer->context, renderer->solid_depth_state, 0u);
	ID3D11DeviceContext1_OMSetBlendState(
		renderer->context, renderer->solid_blend_state, NULL, 0xffffffffu);
	ID3D11DeviceContext1_IASetInputLayout(renderer->context, renderer->torso_skin_input_layout);
	ID3D11DeviceContext1_IASetPrimitiveTopology(
		renderer->context, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	ID3D11DeviceContext1_IASetVertexBuffers(
		renderer->context, 0u, 2u, vertex_buffers, strides, offsets);
	ID3D11DeviceContext1_IASetIndexBuffer(
		renderer->context, mesh->index_buffer, DXGI_FORMAT_R32_UINT, 0u);
	ID3D11DeviceContext1_VSSetShader(
		renderer->context, renderer->torso_skin_vertex_shader, NULL, 0u);
	ID3D11DeviceContext1_PSSetShader(renderer->context, pixel_shader, NULL, 0u);
	ID3D11DeviceContext1_VSSetConstantBuffers(
		renderer->context, 0u, 1u, constant_buffers);
	ID3D11DeviceContext1_PSSetConstantBuffers(
		renderer->context, 0u, 1u, constant_buffers);
	ID3D11DeviceContext1_PSSetShaderResources(renderer->context, 0u, 4u, resources);
	ID3D11DeviceContext1_PSSetSamplers(renderer->context, 0u, 4u, samplers);
	ID3D11DeviceContext1_DrawIndexed(renderer->context, mesh->index_count, 0u, 0);

	ID3D11DeviceContext1_PSSetShaderResources(renderer->context, 0u, 4u, null_resources);
	ID3D11DeviceContext1_RSSetState(renderer->context, renderer->solid_rasterizer_state);
	ID3D11DeviceContext1_OMSetDepthStencilState(
		renderer->context, renderer->solid_depth_state, 0u);
	ID3D11DeviceContext1_OMSetBlendState(
		renderer->context, renderer->solid_blend_state, NULL, 0xffffffffu);
	ID3D11DeviceContext1_IASetInputLayout(renderer->context, renderer->solid_input_layout);
	ID3D11DeviceContext1_VSSetShader(renderer->context, renderer->solid_vertex_shader, NULL, 0u);
	ID3D11DeviceContext1_PSSetShader(renderer->context, renderer->solid_pixel_shader, NULL, 0u);
	return 1;
}

static int silk_renderer_draw_uv_mesh(
	SilkRenderer *renderer,
	const SilkRendererDebugMesh *mesh)
{
	const UINT strides[2] = {
		(UINT)sizeof(SilkRendererDebugVertex),
		(UINT)sizeof(SilkRendererUvVertex)
	};
	const UINT offsets[2] = {0u, 0u};
	ID3D11Buffer *vertex_buffers[2];

	if (renderer == NULL || mesh == NULL ||
		mesh->vertex_buffer == NULL || mesh->uv_vertex_buffer == NULL ||
		mesh->index_buffer == NULL || mesh->index_count == 0u)
	{
		silk_debug_report_failure("material mesh position/normal/UV/index resources", E_FAIL, ERROR_SUCCESS);
		return 0;
	}

	vertex_buffers[0] = mesh->vertex_buffer;
	vertex_buffers[1] = mesh->uv_vertex_buffer;
	ID3D11DeviceContext1_IASetVertexBuffers(
		renderer->context, 0u, 2u, vertex_buffers, strides, offsets);
	ID3D11DeviceContext1_IASetIndexBuffer(
		renderer->context, mesh->index_buffer, DXGI_FORMAT_R32_UINT, 0u);
	ID3D11DeviceContext1_DrawIndexed(renderer->context, mesh->index_count, 0u, 0);
	return 1;
}

static int silk_renderer_draw_briefs_materials(
	SilkRenderer *renderer,
	const SilkRendererBriefsConstants *constants)
{
	ID3D11Buffer *constant_buffers[1];
	ID3D11ShaderResourceView *resources[1];
	ID3D11SamplerState *samplers[1];
	ID3D11ShaderResourceView *null_resources[1] = {NULL};
	D3D11_MAPPED_SUBRESOURCE mapped;
	HRESULT hresult;
	int success = 0;

	if (renderer == NULL || constants == NULL ||
		renderer->context == NULL ||
		renderer->briefs_vertex_shader == NULL ||
		renderer->briefs_pixel_shader == NULL ||
		renderer->briefs_input_layout == NULL ||
		renderer->briefs_constants == NULL ||
		renderer->edge_shadow_srv == NULL ||
		renderer->edge_shadow_sampler == NULL ||
		renderer->solid_rasterizer_state == NULL ||
		renderer->solid_blend_state == NULL ||
		renderer->solid_depth_state == NULL)
	{
		silk_debug_report_failure("modal briefs material pipeline state", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	ZeroMemory(&mapped, sizeof(mapped));
	hresult = ID3D11DeviceContext1_Map(
		renderer->context,
		(ID3D11Resource *)renderer->briefs_constants,
		0u, D3D11_MAP_WRITE_DISCARD, 0u, &mapped);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "Map(modal briefs material constants)", hresult);
		return 0;
	}
	if (mapped.pData == NULL)
	{
		ID3D11DeviceContext1_Unmap(
			renderer->context, (ID3D11Resource *)renderer->briefs_constants, 0u);
		silk_debug_report_failure("Map(modal briefs material constants) returned null", E_FAIL, ERROR_SUCCESS);
		return 0;
	}
	memcpy(mapped.pData, constants, sizeof(*constants));
	ID3D11DeviceContext1_Unmap(
		renderer->context, (ID3D11Resource *)renderer->briefs_constants, 0u);

	constant_buffers[0] = renderer->briefs_constants;
	resources[0] = renderer->edge_shadow_srv;
	samplers[0] = renderer->edge_shadow_sampler;

	ID3D11DeviceContext1_IASetInputLayout(renderer->context, renderer->briefs_input_layout);
	ID3D11DeviceContext1_IASetPrimitiveTopology(
		renderer->context, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	ID3D11DeviceContext1_VSSetConstantBuffers(renderer->context, 0u, 1u, constant_buffers);
	ID3D11DeviceContext1_PSSetConstantBuffers(renderer->context, 0u, 1u, constant_buffers);
	ID3D11DeviceContext1_PSSetShaderResources(renderer->context, 0u, 1u, resources);
	ID3D11DeviceContext1_PSSetSamplers(renderer->context, 0u, 1u, samplers);
	ID3D11DeviceContext1_RSSetState(renderer->context, renderer->solid_rasterizer_state);
	ID3D11DeviceContext1_OMSetBlendState(
		renderer->context, renderer->solid_blend_state, NULL, 0xffffffffu);
	ID3D11DeviceContext1_OMSetDepthStencilState(
		renderer->context, renderer->solid_depth_state, 0u);
	ID3D11DeviceContext1_VSSetShader(renderer->context, renderer->briefs_vertex_shader, NULL, 0u);
	ID3D11DeviceContext1_PSSetShader(renderer->context, renderer->briefs_pixel_shader, NULL, 0u);
	if (!silk_renderer_draw_uv_mesh(
			renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_BRIEFS_INDEX]))
		goto cleanup;

	success = 1;

cleanup:
	ID3D11DeviceContext1_PSSetShaderResources(renderer->context, 0u, 1u, null_resources);
	ID3D11DeviceContext1_RSSetState(renderer->context, renderer->solid_rasterizer_state);
	ID3D11DeviceContext1_OMSetBlendState(
		renderer->context, renderer->solid_blend_state, NULL, 0xffffffffu);
	ID3D11DeviceContext1_OMSetDepthStencilState(
		renderer->context, renderer->solid_depth_state, 0u);
	ID3D11DeviceContext1_IASetInputLayout(renderer->context, renderer->solid_input_layout);
	ID3D11DeviceContext1_VSSetShader(renderer->context, renderer->solid_vertex_shader, NULL, 0u);
	ID3D11DeviceContext1_PSSetShader(renderer->context, renderer->solid_pixel_shader, NULL, 0u);
	return success;
}

static int silk_renderer_draw_skirt_materials(
	SilkRenderer *renderer,
	const SilkRendererSkirtConstants *constants)
{
	ID3D11Buffer *constant_buffers[1];
	ID3D11ShaderResourceView *resources[1];
	ID3D11SamplerState *samplers[1];
	ID3D11ShaderResourceView *null_resources[1] = {NULL};
	D3D11_MAPPED_SUBRESOURCE mapped;
	HRESULT hresult;
	int success = 0;

	if (renderer == NULL || constants == NULL ||
		renderer->context == NULL ||
		renderer->skirt_vertex_shader == NULL ||
		renderer->skirt_pile_vertex_shader == NULL ||
		renderer->skirt_pixel_shader == NULL ||
		renderer->skirt_hem_pixel_shader == NULL ||
		renderer->skirt_waistband_pixel_shader == NULL ||
		renderer->skirt_pile_pixel_shader == NULL ||
		renderer->skirt_input_layout == NULL ||
		renderer->skirt_constants == NULL ||
		renderer->wool_srv == NULL || renderer->wool_sampler == NULL ||
		renderer->skirt_pile_blend_state == NULL ||
		renderer->skirt_pile_depth_state == NULL)
	{
		silk_debug_report_failure("skirt material pipeline state", E_INVALIDARG, ERROR_SUCCESS);
		return 0;
	}

	ZeroMemory(&mapped, sizeof(mapped));
	hresult = ID3D11DeviceContext1_Map(
		renderer->context,
		(ID3D11Resource *)renderer->skirt_constants,
		0u, D3D11_MAP_WRITE_DISCARD, 0u, &mapped);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "Map(skirt material constants)", hresult);
		return 0;
	}
	if (mapped.pData == NULL)
	{
		ID3D11DeviceContext1_Unmap(
			renderer->context, (ID3D11Resource *)renderer->skirt_constants, 0u);
		silk_debug_report_failure("Map(skirt material constants) returned null", E_FAIL, ERROR_SUCCESS);
		return 0;
	}
	memcpy(mapped.pData, constants, sizeof(*constants));
	ID3D11DeviceContext1_Unmap(
		renderer->context, (ID3D11Resource *)renderer->skirt_constants, 0u);

	constant_buffers[0] = renderer->skirt_constants;
	resources[0] = renderer->wool_srv;
	samplers[0] = renderer->wool_sampler;

	ID3D11DeviceContext1_IASetInputLayout(renderer->context, renderer->skirt_input_layout);
	ID3D11DeviceContext1_IASetPrimitiveTopology(
		renderer->context, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	ID3D11DeviceContext1_VSSetConstantBuffers(renderer->context, 0u, 1u, constant_buffers);
	ID3D11DeviceContext1_PSSetConstantBuffers(renderer->context, 0u, 1u, constant_buffers);
	ID3D11DeviceContext1_PSSetShaderResources(renderer->context, 0u, 1u, resources);
	ID3D11DeviceContext1_PSSetSamplers(renderer->context, 0u, 1u, samplers);
	ID3D11DeviceContext1_RSSetState(renderer->context, renderer->solid_rasterizer_state);
	ID3D11DeviceContext1_OMSetBlendState(
		renderer->context, renderer->solid_blend_state, NULL, 0xffffffffu);
	ID3D11DeviceContext1_OMSetDepthStencilState(
		renderer->context, renderer->solid_depth_state, 0u);

	ID3D11DeviceContext1_VSSetShader(renderer->context, renderer->skirt_vertex_shader, NULL, 0u);
	ID3D11DeviceContext1_PSSetShader(renderer->context, renderer->skirt_pixel_shader, NULL, 0u);
	if (!silk_renderer_draw_uv_mesh(
			renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_SKIRT_OUTER_INDEX]))
		goto cleanup;

	ID3D11DeviceContext1_PSSetShader(renderer->context, renderer->skirt_hem_pixel_shader, NULL, 0u);
	if (!silk_renderer_draw_uv_mesh(
			renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_SKIRT_HEM_INDEX]))
		goto cleanup;

	ID3D11DeviceContext1_PSSetShader(renderer->context, renderer->skirt_waistband_pixel_shader, NULL, 0u);
	if (!silk_renderer_draw_uv_mesh(
			renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_SKIRT_WAISTBAND_INDEX]))
		goto cleanup;

	/* The source pile is a separate, non-depth-writing alpha overlay on the outer skirt. */
	ID3D11DeviceContext1_OMSetBlendState(
		renderer->context, renderer->skirt_pile_blend_state, NULL, 0xffffffffu);
	ID3D11DeviceContext1_OMSetDepthStencilState(
		renderer->context, renderer->skirt_pile_depth_state, 0u);
	ID3D11DeviceContext1_VSSetShader(renderer->context, renderer->skirt_pile_vertex_shader, NULL, 0u);
	ID3D11DeviceContext1_PSSetShader(renderer->context, renderer->skirt_pile_pixel_shader, NULL, 0u);
	if (!silk_renderer_draw_uv_mesh(
			renderer, &renderer->debug_meshes[SILK_RENDERER_DEBUG_SKIRT_OUTER_INDEX]))
		goto cleanup;

	success = 1;

cleanup:
	ID3D11DeviceContext1_PSSetShaderResources(renderer->context, 0u, 1u, null_resources);
	ID3D11DeviceContext1_RSSetState(renderer->context, renderer->solid_rasterizer_state);
	ID3D11DeviceContext1_OMSetBlendState(
		renderer->context, renderer->solid_blend_state, NULL, 0xffffffffu);
	ID3D11DeviceContext1_OMSetDepthStencilState(
		renderer->context, renderer->solid_depth_state, 0u);
	ID3D11DeviceContext1_IASetInputLayout(renderer->context, renderer->solid_input_layout);
	ID3D11DeviceContext1_VSSetShader(renderer->context, renderer->solid_vertex_shader, NULL, 0u);
	ID3D11DeviceContext1_PSSetShader(renderer->context, renderer->solid_pixel_shader, NULL, 0u);
	return success;
}

int silk_renderer_draw_frame(
	SilkRenderer *renderer,
	const SilkCamera *camera,
	const SilkBodyTransform *body_transform,
	double elapsed_display_seconds)
{
	const FLOAT clear_color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
	const UINT vertex_stride = (UINT)sizeof(SilkRendererDebugVertex);
	const UINT vertex_offset = 0u;
	const UINT hosiery_strides[2] = {
		(UINT)sizeof(SilkRendererDebugVertex),
		(UINT)sizeof(SilkRendererHosieryVertex)
	};
	const UINT hosiery_offsets[2] = {0u, 0u};
	D3D11_VIEWPORT viewport;
	float view_projection[16];
	float body_rotation[16];
	SilkRendererDebugConstants constants;
	SilkRendererHosieryConstants hosiery_constants;
	SilkRendererSkirtConstants skirt_constants;
	SilkRendererBriefsConstants briefs_constants;
	UINT mesh_index;
	HRESULT hresult;
#ifdef SILK_DEBUG
	SilkRendererGpuQuerySlot *gpu_slot = NULL;
#endif

	if (renderer == NULL || camera == NULL || body_transform == NULL || !isfinite(elapsed_display_seconds) ||
		elapsed_display_seconds < 0.0 || !renderer->initialized ||
		renderer->render_target_view == NULL || renderer->depth_stencil_view == NULL ||
		renderer->solid_blend_state == NULL || renderer->solid_vertex_shader == NULL ||
		renderer->solid_pixel_shader == NULL || renderer->solid_input_layout == NULL ||
		renderer->solid_constants == NULL ||
		renderer->skirt_vertex_shader == NULL || renderer->skirt_pile_vertex_shader == NULL ||
		renderer->skirt_pixel_shader == NULL || renderer->skirt_hem_pixel_shader == NULL ||
		renderer->briefs_vertex_shader == NULL || renderer->briefs_pixel_shader == NULL ||
		renderer->briefs_input_layout == NULL || renderer->briefs_constants == NULL ||
		renderer->skirt_waistband_pixel_shader == NULL || renderer->skirt_pile_pixel_shader == NULL ||
		renderer->skirt_input_layout == NULL || renderer->skirt_constants == NULL ||
		renderer->wool_texture == NULL || renderer->wool_srv == NULL || renderer->wool_sampler == NULL ||
		renderer->skirt_pile_blend_state == NULL || renderer->skirt_pile_depth_state == NULL ||
		renderer->skin_vertex_shader == NULL || renderer->skin_pixel_shader == NULL ||
		renderer->skin_input_layout == NULL || renderer->skin_constants == NULL ||
		renderer->torso_skin_vertex_shader == NULL ||
		renderer->pelvic_skin_pixel_shader == NULL ||
		renderer->abdomen_skin_pixel_shader == NULL ||
		renderer->torso_skin_input_layout == NULL ||
		renderer->skin_photo_srv == NULL || renderer->skin_dermis_srv == NULL ||
		renderer->skin_grain_srv == NULL || renderer->skin_photo_sampler == NULL ||
		renderer->skin_dermis_sampler == NULL || renderer->skin_grain_sampler == NULL ||
		renderer->hosiery_vertex_shader == NULL || renderer->hosiery_pixel_shader == NULL ||
		renderer->hosiery_input_layout == NULL || renderer->hosiery_constants == NULL ||
		renderer->hosiery_blend_state == NULL || renderer->hosiery_depth_state == NULL ||
		renderer->hosiery_backface_rasterizer_state == NULL ||
		renderer->hosiery_frontface_rasterizer_state == NULL ||
		renderer->edge_shadow_srv == NULL || renderer->edge_shadow_sampler == NULL)
	{
		silk_debug_report_failure("silk_renderer_draw_frame state", E_FAIL, ERROR_SUCCESS);
		SILK_RENDERER_GPU_FRAME_ABORT();
		return 0;
	}

	if (!silk_renderer_set_body_transform(renderer, body_transform) ||
		!silk_math_body_transform_build_matrix(body_transform, body_rotation))
	{
		silk_debug_report_failure("Validate body transform before rendering", E_INVALIDARG, ERROR_SUCCESS);
		SILK_RENDERER_GPU_FRAME_ABORT();
		return 0;
	}
	{
		int yarn_shadow_update_succeeded;
#ifdef SILK_DEBUG
		gpu_slot = silk_renderer_gpu_profiler_begin_frame(renderer);
#endif
		SILK_DEBUG_CPU_BEGIN(yarn_shadow_update_timer);
		yarn_shadow_update_succeeded = silk_renderer_update_yarn_shadow(
			renderer,
#ifdef SILK_DEBUG
			gpu_slot
#else
			NULL
#endif
			);
		SILK_DEBUG_CPU_END(yarn_shadow_update_timer, "renderer.yarn_shadow_update");
		if (!yarn_shadow_update_succeeded)
		{
			SILK_RENDERER_GPU_FRAME_ABORT();
			return 0;
		}
	}
	ZeroMemory(&viewport, sizeof(viewport));
	viewport.Width = (FLOAT)renderer->width;
	viewport.Height = (FLOAT)renderer->height;
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;
	if (!silk_camera_build_orthographic_mvp(
			camera, (float)renderer->width / (float)renderer->height,
			SILK_CAMERA_RENDER_NEAR_PLANE, SILK_CAMERA_RENDER_FAR_PLANE,
			view_projection) ||
		!silk_math_body_transform_compose_mvp(body_transform, view_projection, constants.mvp))
	{
		silk_debug_report_failure("Build body-composed orthographic camera MVP", E_INVALIDARG, ERROR_SUCCESS);
		SILK_RENDERER_GPU_FRAME_ABORT();
		return 0;
	}
	memcpy(constants.body_rotation, body_rotation, sizeof(constants.body_rotation));
	ZeroMemory(&skirt_constants, sizeof(skirt_constants));
	memcpy(skirt_constants.mvp, constants.mvp, sizeof(skirt_constants.mvp));
	ZeroMemory(&hosiery_constants, sizeof(hosiery_constants));
	memcpy(hosiery_constants.mvp, constants.mvp, sizeof(hosiery_constants.mvp));
	{
		SilkVec3 local_direction;
		if (!silk_math_body_transform_vector_to_local(
				body_transform,
				(SilkVec3){-camera->forward.x, -camera->forward.y, -camera->forward.z},
				&local_direction))
		{
			SILK_RENDERER_GPU_FRAME_ABORT();
			return 0;
		}
		hosiery_constants.view_direction[0] = local_direction.x;
		hosiery_constants.view_direction[1] = local_direction.y;
		hosiery_constants.view_direction[2] = local_direction.z;
		skirt_constants.view_direction[0] = local_direction.x;
		skirt_constants.view_direction[1] = local_direction.y;
		skirt_constants.view_direction[2] = local_direction.z;
	}
	{
		SilkVec3 local_direction;
		if (!silk_math_body_transform_vector_to_local(
				body_transform, (SilkVec3){-0.72f, 0.64f, 0.91f}, &local_direction))
		{
			SILK_RENDERER_GPU_FRAME_ABORT();
			return 0;
		}
		hosiery_constants.key_light_direction[0] = local_direction.x;
		hosiery_constants.key_light_direction[1] = local_direction.y;
		hosiery_constants.key_light_direction[2] = local_direction.z;
		skirt_constants.key_light_direction[0] = local_direction.x;
		skirt_constants.key_light_direction[1] = local_direction.y;
		skirt_constants.key_light_direction[2] = local_direction.z;
	}
	{
		SilkVec3 local_direction;
		if (!silk_math_body_transform_vector_to_local(
				body_transform, (SilkVec3){0.81f, 0.34f, -0.91f}, &local_direction))
		{
			SILK_RENDERER_GPU_FRAME_ABORT();
			return 0;
		}
		hosiery_constants.edge_light_direction[0] = local_direction.x;
		hosiery_constants.edge_light_direction[1] = local_direction.y;
		hosiery_constants.edge_light_direction[2] = local_direction.z;
	}
	{
		SilkVec3 local_direction;
		if (!silk_math_body_transform_vector_to_local(
				body_transform, (SilkVec3){0.71f, 0.48f, 0.42f}, &local_direction))
		{
			SILK_RENDERER_GPU_FRAME_ABORT();
			return 0;
		}
		skirt_constants.fill_light_direction[0] = local_direction.x;
		skirt_constants.fill_light_direction[1] = local_direction.y;
		skirt_constants.fill_light_direction[2] = local_direction.z;
	}
	skirt_constants.view_direction[3] = 0.0f;
	skirt_constants.key_light_direction[3] = 0.0f;
	skirt_constants.fill_light_direction[3] = 0.0f;
	ZeroMemory(&briefs_constants, sizeof(briefs_constants));
	memcpy(briefs_constants.mvp, constants.mvp, sizeof(briefs_constants.mvp));
	memcpy(
		briefs_constants.body_rotation,
		body_rotation,
		sizeof(briefs_constants.body_rotation));
	briefs_constants.view_direction[0] = -camera->forward.x;
	briefs_constants.view_direction[1] = -camera->forward.y;
	briefs_constants.view_direction[2] = -camera->forward.z;
	briefs_constants.key_light_direction[0] = -0.81f;
	briefs_constants.key_light_direction[1] = 0.70f;
	briefs_constants.key_light_direction[2] = 0.65f;
	briefs_constants.fill_light_direction[0] = 0.67f;
	briefs_constants.fill_light_direction[1] = 0.58f;
	briefs_constants.fill_light_direction[2] = -0.84f;
	briefs_constants.view_direction[3] = 0.0f;
	briefs_constants.key_light_direction[3] = 0.0f;
	briefs_constants.fill_light_direction[3] = 0.0f;
	hosiery_constants.view_direction[3] = 0.0f;
	hosiery_constants.key_light_direction[3] = 0.0f;
	hosiery_constants.edge_light_direction[3] = 0.0f;
	/*
	 * silk.html maps its millisecond clock with (ms * 0.00068) % TAU.
	 * The native display clock is in seconds, giving 0.68 radians/second.
	 */
	hosiery_constants.phase[0] = (float)fmod(
		elapsed_display_seconds,
		6.2831853071795864769 / 0.68) * 0.68f;

#ifdef SILK_DEBUG
	silk_renderer_gpu_profiler_mark_scene_begin(renderer, gpu_slot);
#endif
	ID3D11DeviceContext1_OMSetRenderTargets(renderer->context, 1u,
		&renderer->render_target_view, renderer->depth_stencil_view);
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
		renderer->context, renderer->depth_stencil_view,
		D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0u);

	/* Keep the white diagnostic background and draw all non-hosiery depth owners first. */
	for (mesh_index = 0u; mesh_index < SILK_RENDERER_DEBUG_MESH_COUNT; ++mesh_index)
	{
		const SilkRendererDebugMesh *mesh = &renderer->debug_meshes[mesh_index];
		ID3D11Buffer *constant_buffers[1];
		ID3D11Buffer *vertex_buffers[1];
		D3D11_MAPPED_SUBRESOURCE mapped;
		if (mesh_index == 0u || mesh_index == 1u || mesh_index == 4u ||
			mesh_index == SILK_RENDERER_DEBUG_STOCKING_LEFT_INDEX ||
			mesh_index == SILK_RENDERER_DEBUG_STOCKING_RIGHT_INDEX ||
			mesh_index == SILK_RENDERER_DEBUG_BRIEFS_INDEX ||
			mesh_index == SILK_RENDERER_DEBUG_SKIRT_OUTER_INDEX ||
			mesh_index == SILK_RENDERER_DEBUG_SKIRT_HEM_INDEX ||
			mesh_index == SILK_RENDERER_DEBUG_SKIRT_WAISTBAND_INDEX)
			continue;
		if (mesh->vertex_buffer == NULL || mesh->index_buffer == NULL || mesh->index_count == 0u)
		{
			silk_debug_report_failure("solid diagnostic mesh resources", E_FAIL, ERROR_SUCCESS);
		SILK_RENDERER_GPU_FRAME_ABORT();
			return 0;
		}
		if (mesh_index == 2u || mesh_index == 3u)
		{
			if (!silk_renderer_draw_skin_mesh(
					renderer, camera, mesh, mesh_index - 2u,
					constants.mvp, body_rotation))
			{
				SILK_RENDERER_GPU_FRAME_ABORT();
				return 0;
			}
			continue;
		}
		memcpy(constants.tint, mesh->tint, sizeof(constants.tint));
		hresult = ID3D11DeviceContext1_Map(
			renderer->context, (ID3D11Resource *)renderer->solid_constants,
			0u, D3D11_MAP_WRITE_DISCARD, 0u, &mapped);
		if (FAILED(hresult))
		{
			silk_renderer_report_failure(renderer, "Map(solid diagnostic constants)", hresult);
		SILK_RENDERER_GPU_FRAME_ABORT();
			return 0;
		}
		if (mapped.pData == NULL)
		{
			ID3D11DeviceContext1_Unmap(renderer->context, (ID3D11Resource *)renderer->solid_constants, 0u);
			silk_debug_report_failure("Map(solid diagnostic constants) returned null", E_FAIL, ERROR_SUCCESS);
		SILK_RENDERER_GPU_FRAME_ABORT();
			return 0;
		}
		memcpy(mapped.pData, &constants, sizeof(constants));
		ID3D11DeviceContext1_Unmap(renderer->context, (ID3D11Resource *)renderer->solid_constants, 0u);

		constant_buffers[0] = renderer->solid_constants;
		vertex_buffers[0] = mesh->vertex_buffer;
		ID3D11DeviceContext1_VSSetConstantBuffers(renderer->context, 0u, 1u, constant_buffers);
		ID3D11DeviceContext1_PSSetConstantBuffers(renderer->context, 0u, 1u, constant_buffers);
		ID3D11DeviceContext1_IASetVertexBuffers(
			renderer->context, 0u, 1u, vertex_buffers, &vertex_stride, &vertex_offset);
		ID3D11DeviceContext1_IASetIndexBuffer(
			renderer->context, mesh->index_buffer, DXGI_FORMAT_R32_UINT, 0u);
		ID3D11DeviceContext1_DrawIndexed(renderer->context, mesh->index_count, 0u, 0);
	}

	if (!silk_renderer_draw_torso_skin_mesh(
			renderer, camera, &renderer->debug_meshes[0],
			renderer->pelvic_skin_pixel_shader, constants.mvp, body_rotation) ||
		!silk_renderer_draw_torso_skin_mesh(
			renderer, camera, &renderer->debug_meshes[4],
			renderer->pelvic_skin_pixel_shader, constants.mvp, body_rotation))
	{
		SILK_RENDERER_GPU_FRAME_ABORT();
		return 0;
	}

	if (!silk_renderer_draw_briefs_materials(renderer, &briefs_constants))
	{
		SILK_RENDERER_GPU_FRAME_ABORT();
		return 0;
	}

	if (!silk_renderer_draw_skirt_materials(renderer, &skirt_constants))
	{
		SILK_RENDERER_GPU_FRAME_ABORT();
		return 0;
	}

	/* The abdomen follows the waistband material, matching silk.html object order. */
	if (!silk_renderer_draw_torso_skin_mesh(
			renderer, camera, &renderer->debug_meshes[1],
			renderer->abdomen_skin_pixel_shader, constants.mvp, body_rotation))
	{
		SILK_RENDERER_GPU_FRAME_ABORT();
		return 0;
	}

	{
		D3D11_MAPPED_SUBRESOURCE mapped;
		ID3D11Buffer *constant_buffers[1] = {renderer->hosiery_constants};
		ID3D11ShaderResourceView *resources[1] = {renderer->edge_shadow_srv};
		ID3D11SamplerState *samplers[1] = {renderer->edge_shadow_sampler};
		const UINT left_far = SILK_RENDERER_DEBUG_STOCKING_LEFT_INDEX;
		const UINT right_far = SILK_RENDERER_DEBUG_STOCKING_RIGHT_INDEX;
		UINT ordered_legs[2];
		float yaw = atan2f(-camera->forward.x, -camera->forward.z);
		UINT leg_order;

		hresult = ID3D11DeviceContext1_Map(
			renderer->context, (ID3D11Resource *)renderer->hosiery_constants,
			0u, D3D11_MAP_WRITE_DISCARD, 0u, &mapped);
		if (FAILED(hresult))
		{
			silk_renderer_report_failure(renderer, "Map(hosiery constants)", hresult);
		SILK_RENDERER_GPU_FRAME_ABORT();
			return 0;
		}
		if (mapped.pData == NULL)
		{
			ID3D11DeviceContext1_Unmap(renderer->context, (ID3D11Resource *)renderer->hosiery_constants, 0u);
			silk_debug_report_failure("Map(hosiery constants) returned null", E_FAIL, ERROR_SUCCESS);
		SILK_RENDERER_GPU_FRAME_ABORT();
			return 0;
		}
		memcpy(mapped.pData, &hosiery_constants, sizeof(hosiery_constants));
		ID3D11DeviceContext1_Unmap(renderer->context, (ID3D11Resource *)renderer->hosiery_constants, 0u);

		if (0.78f * sinf(yaw) + 0.10f * cosf(yaw) > 0.0f)
		{
			ordered_legs[0] = left_far;
			ordered_legs[1] = right_far;
		}
		else
		{
			ordered_legs[0] = right_far;
			ordered_legs[1] = left_far;
		}

		ID3D11DeviceContext1_IASetInputLayout(renderer->context, renderer->hosiery_input_layout);
		ID3D11DeviceContext1_VSSetShader(renderer->context, renderer->hosiery_vertex_shader, NULL, 0u);
		ID3D11DeviceContext1_PSSetShader(renderer->context, renderer->hosiery_pixel_shader, NULL, 0u);
		ID3D11DeviceContext1_VSSetConstantBuffers(renderer->context, 0u, 1u, constant_buffers);
		ID3D11DeviceContext1_PSSetConstantBuffers(renderer->context, 0u, 1u, constant_buffers);
		ID3D11DeviceContext1_PSSetShaderResources(renderer->context, 0u, 1u, resources);
		ID3D11DeviceContext1_PSSetSamplers(renderer->context, 0u, 1u, samplers);
		ID3D11DeviceContext1_OMSetBlendState(renderer->context, renderer->hosiery_blend_state, NULL, 0xffffffffu);
		ID3D11DeviceContext1_OMSetDepthStencilState(renderer->context, renderer->hosiery_depth_state, 0u);

		for (leg_order = 0u; leg_order < 2u; ++leg_order)
		{
			const SilkRendererDebugMesh *mesh = &renderer->debug_meshes[ordered_legs[leg_order]];
			ID3D11Buffer *vertex_buffers[2];
			if (mesh->vertex_buffer == NULL || mesh->hosiery_vertex_buffer == NULL ||
				mesh->index_buffer == NULL || mesh->index_count == 0u)
			{
				silk_debug_report_failure("hosiery mesh resource streams", E_FAIL, ERROR_SUCCESS);
		SILK_RENDERER_GPU_FRAME_ABORT();
				return 0;
			}
			vertex_buffers[0] = mesh->vertex_buffer;
			vertex_buffers[1] = mesh->hosiery_vertex_buffer;
			ID3D11DeviceContext1_IASetVertexBuffers(
				renderer->context, 0u, 2u, vertex_buffers, hosiery_strides, hosiery_offsets);
			ID3D11DeviceContext1_IASetIndexBuffer(
				renderer->context, mesh->index_buffer, DXGI_FORMAT_R32_UINT, 0u);

			ID3D11DeviceContext1_RSSetState(renderer->context, renderer->hosiery_backface_rasterizer_state);
			ID3D11DeviceContext1_DrawIndexed(renderer->context, mesh->index_count, 0u, 0);
			ID3D11DeviceContext1_RSSetState(renderer->context, renderer->hosiery_frontface_rasterizer_state);
			ID3D11DeviceContext1_DrawIndexed(renderer->context, mesh->index_count, 0u, 0);
		}
		{
			ID3D11ShaderResourceView *null_resources[1] = {NULL};
			ID3D11DeviceContext1_PSSetShaderResources(renderer->context, 0u, 1u, null_resources);
		}
	}

#ifdef SILK_DEBUG
	silk_renderer_gpu_profiler_mark_scene_end(renderer, gpu_slot);
	silk_renderer_gpu_profiler_end_frame(renderer, gpu_slot, 1);
	gpu_slot = NULL;
#endif
	hresult = IDXGISwapChain1_Present(renderer->swap_chain, 1u, 0u);
	if (FAILED(hresult))
	{
		silk_renderer_report_failure(renderer, "IDXGISwapChain1::Present", hresult);
		SILK_RENDERER_GPU_FRAME_ABORT();
		return 0;
	}
	return 1;
}

#undef SILK_RENDERER_GPU_FRAME_ABORT

#ifdef SILK_DEBUG
static int silk_renderer_debug_audit_info_queue(SilkRenderer *renderer)
{
	UINT64 message_count;
	UINT64 message_index;
	UINT64 warning_count = 0u;
	UINT64 error_count = 0u;
	UINT64 corruption_count = 0u;
	UINT64 discarded_message_count;
	int success = 1;

	if (renderer == NULL)
		return 0;
	if (renderer->debug_info_queue == NULL)
	{
		if (renderer->device != NULL)
			SILK_DEBUG_LOG("D3D11 Debug Layer audit unavailable: ID3D11InfoQueue was not acquired.\n");
		return renderer->device == NULL;
	}

	message_count = ID3D11InfoQueue_GetNumStoredMessages(renderer->debug_info_queue);
	discarded_message_count = ID3D11InfoQueue_GetNumMessagesDiscardedByMessageCountLimit(renderer->debug_info_queue);
	for (message_index = 0u; message_index < message_count; ++message_index)
	{
		SIZE_T message_size = 0u;
		D3D11_MESSAGE *message;
		HRESULT hresult;

		hresult = ID3D11InfoQueue_GetMessage(
			renderer->debug_info_queue,
			message_index,
			NULL,
			&message_size);
		if (FAILED(hresult) || message_size < sizeof(*message))
		{
			SILK_DEBUG_LOG(
				"D3D11 Debug Layer audit could not size message %llu (HRESULT=0x%08lx).\n",
				(unsigned long long)message_index,
				(unsigned long)(uint32_t)hresult);
			success = 0;
			continue;
		}

		message = (D3D11_MESSAGE *)malloc(message_size);
		if (message == NULL)
		{
			SILK_DEBUG_LOG(
				"D3D11 Debug Layer audit could not allocate %llu bytes for message %llu.\n",
				(unsigned long long)message_size,
				(unsigned long long)message_index);
			success = 0;
			continue;
		}

		hresult = ID3D11InfoQueue_GetMessage(
			renderer->debug_info_queue,
			message_index,
			message,
			&message_size);
		if (FAILED(hresult))
		{
			SILK_DEBUG_LOG(
				"D3D11 Debug Layer audit could not read message %llu (HRESULT=0x%08lx).\n",
				(unsigned long long)message_index,
				(unsigned long)(uint32_t)hresult);
			success = 0;
			free(message);
			continue;
		}

		if (message->Severity == D3D11_MESSAGE_SEVERITY_CORRUPTION)
			++corruption_count;
		else if (message->Severity == D3D11_MESSAGE_SEVERITY_ERROR)
			++error_count;
		else if (message->Severity == D3D11_MESSAGE_SEVERITY_WARNING)
			++warning_count;

		if (message->Severity <= D3D11_MESSAGE_SEVERITY_WARNING)
		{
			const char *severity =
				message->Severity == D3D11_MESSAGE_SEVERITY_CORRUPTION ? "CORRUPTION" :
				message->Severity == D3D11_MESSAGE_SEVERITY_ERROR ? "ERROR" : "WARNING";
			const int description_length =
				message->DescriptionByteLength > (SIZE_T)INT_MAX ? INT_MAX :
				(int)message->DescriptionByteLength;
			SILK_DEBUG_LOG(
				"[D3D11][%s] category=%u id=%u: %.*s\n",
				severity,
				(unsigned int)message->Category,
				(unsigned int)message->ID,
				description_length,
				message->pDescription != NULL ? message->pDescription : "(no description)");
		}
		free(message);
	}

	if (warning_count != 0u || error_count != 0u || corruption_count != 0u ||
		discarded_message_count != 0u)
		success = 0;

	SILK_DEBUG_LOG(
		"D3D11 Debug Layer audit: messages=%llu warnings=%llu errors=%llu corruptions=%llu discarded=%llu result=%s.\n",
		(unsigned long long)message_count,
		(unsigned long long)warning_count,
		(unsigned long long)error_count,
		(unsigned long long)corruption_count,
		(unsigned long long)discarded_message_count,
		success ? "PASS" : "FAIL");
	return success;
}

#endif

int silk_renderer_destroy(SilkRenderer *renderer)
{
	UINT mesh_index;
	int debug_audit_passed = 1;

	if (renderer == NULL)
		return 1;
	if (renderer->context != NULL)
		ID3D11DeviceContext1_ClearState(renderer->context);
#ifdef SILK_DEBUG
	silk_renderer_gpu_profiler_destroy(renderer);
#endif

	silk_resources_release_skin_textures(renderer);
	if (renderer->briefs_input_layout != NULL)
		ID3D11InputLayout_Release(renderer->briefs_input_layout);
	if (renderer->briefs_pixel_shader != NULL)
		ID3D11PixelShader_Release(renderer->briefs_pixel_shader);
	if (renderer->briefs_constants != NULL)
		ID3D11Buffer_Release(renderer->briefs_constants);
	if (renderer->briefs_vertex_shader != NULL)
		ID3D11VertexShader_Release(renderer->briefs_vertex_shader);
	if (renderer->skirt_pile_depth_state != NULL)
		ID3D11DepthStencilState_Release(renderer->skirt_pile_depth_state);
	if (renderer->skirt_pile_blend_state != NULL)
		ID3D11BlendState_Release(renderer->skirt_pile_blend_state);
	if (renderer->wool_sampler != NULL)
		ID3D11SamplerState_Release(renderer->wool_sampler);
	if (renderer->wool_srv != NULL)
		ID3D11ShaderResourceView_Release(renderer->wool_srv);
	if (renderer->wool_texture != NULL)
		ID3D11Texture2D_Release(renderer->wool_texture);
	if (renderer->skirt_constants != NULL)
		ID3D11Buffer_Release(renderer->skirt_constants);
	if (renderer->skirt_input_layout != NULL)
		ID3D11InputLayout_Release(renderer->skirt_input_layout);
	if (renderer->skirt_pile_pixel_shader != NULL)
		ID3D11PixelShader_Release(renderer->skirt_pile_pixel_shader);
	if (renderer->skirt_waistband_pixel_shader != NULL)
		ID3D11PixelShader_Release(renderer->skirt_waistband_pixel_shader);
	if (renderer->skirt_hem_pixel_shader != NULL)
		ID3D11PixelShader_Release(renderer->skirt_hem_pixel_shader);
	if (renderer->skirt_pixel_shader != NULL)
		ID3D11PixelShader_Release(renderer->skirt_pixel_shader);
	if (renderer->skirt_pile_vertex_shader != NULL)
		ID3D11VertexShader_Release(renderer->skirt_pile_vertex_shader);
	if (renderer->skirt_vertex_shader != NULL)
		ID3D11VertexShader_Release(renderer->skirt_vertex_shader);
	if (renderer->abdomen_skin_pixel_shader != NULL)
		ID3D11PixelShader_Release(renderer->abdomen_skin_pixel_shader);
	if (renderer->pelvic_skin_pixel_shader != NULL)
		ID3D11PixelShader_Release(renderer->pelvic_skin_pixel_shader);
	if (renderer->torso_skin_input_layout != NULL)
		ID3D11InputLayout_Release(renderer->torso_skin_input_layout);
	if (renderer->torso_skin_vertex_shader != NULL)
		ID3D11VertexShader_Release(renderer->torso_skin_vertex_shader);
	if (renderer->skin_grain_sampler != NULL)
		ID3D11SamplerState_Release(renderer->skin_grain_sampler);
	if (renderer->skin_dermis_sampler != NULL)
		ID3D11SamplerState_Release(renderer->skin_dermis_sampler);
	if (renderer->skin_photo_sampler != NULL)
		ID3D11SamplerState_Release(renderer->skin_photo_sampler);
	if (renderer->skin_constants != NULL)
		ID3D11Buffer_Release(renderer->skin_constants);
	if (renderer->skin_input_layout != NULL)
		ID3D11InputLayout_Release(renderer->skin_input_layout);
	if (renderer->skin_pixel_shader != NULL)
		ID3D11PixelShader_Release(renderer->skin_pixel_shader);
	if (renderer->skin_vertex_shader != NULL)
		ID3D11VertexShader_Release(renderer->skin_vertex_shader);

	for (mesh_index = 0u; mesh_index < SILK_RENDERER_DEBUG_MESH_COUNT; ++mesh_index)
		silk_renderer_debug_mesh_destroy(&renderer->debug_meshes[mesh_index]);

	if (renderer->hosiery_shadow_sampler != NULL)
		ID3D11SamplerState_Release(renderer->hosiery_shadow_sampler);
	for (mesh_index = 0u; mesh_index < SILK_RENDERER_HOSIERY_SHADOW_LEG_COUNT; ++mesh_index)
	{
		if (renderer->yarn_shadow_depth_srv[mesh_index] != NULL)
			ID3D11ShaderResourceView_Release(renderer->yarn_shadow_depth_srv[mesh_index]);
		if (renderer->yarn_shadow_depth_dsv[mesh_index] != NULL)
			ID3D11DepthStencilView_Release(renderer->yarn_shadow_depth_dsv[mesh_index]);
		if (renderer->yarn_shadow_depth_texture[mesh_index] != NULL)
			ID3D11Texture2D_Release(renderer->yarn_shadow_depth_texture[mesh_index]);
		if (renderer->yarn_shadow_coverage_srv[mesh_index] != NULL)
			ID3D11ShaderResourceView_Release(renderer->yarn_shadow_coverage_srv[mesh_index]);
		if (renderer->yarn_shadow_coverage_rtv[mesh_index] != NULL)
			ID3D11RenderTargetView_Release(renderer->yarn_shadow_coverage_rtv[mesh_index]);
		if (renderer->yarn_shadow_coverage_texture[mesh_index] != NULL)
			ID3D11Texture2D_Release(renderer->yarn_shadow_coverage_texture[mesh_index]);
	}
	if (renderer->hosiery_shadow_depth_state != NULL)
		ID3D11DepthStencilState_Release(renderer->hosiery_shadow_depth_state);
	if (renderer->hosiery_shadow_rasterizer_state != NULL)
		ID3D11RasterizerState_Release(renderer->hosiery_shadow_rasterizer_state);
	if (renderer->hosiery_shadow_constants != NULL)
		ID3D11Buffer_Release(renderer->hosiery_shadow_constants);
	if (renderer->hosiery_shadow_input_layout != NULL)
		ID3D11InputLayout_Release(renderer->hosiery_shadow_input_layout);
	if (renderer->hosiery_shadow_pixel_shader != NULL)
		ID3D11PixelShader_Release(renderer->hosiery_shadow_pixel_shader);
	if (renderer->hosiery_shadow_vertex_shader != NULL)
		ID3D11VertexShader_Release(renderer->hosiery_shadow_vertex_shader);
	if (renderer->edge_shadow_sampler != NULL)
		ID3D11SamplerState_Release(renderer->edge_shadow_sampler);
	if (renderer->edge_shadow_srv != NULL)
		ID3D11ShaderResourceView_Release(renderer->edge_shadow_srv);
	if (renderer->edge_shadow_texture != NULL)
		ID3D11Texture2D_Release(renderer->edge_shadow_texture);

	if (renderer->hosiery_depth_state != NULL)
		ID3D11DepthStencilState_Release(renderer->hosiery_depth_state);
	if (renderer->hosiery_blend_state != NULL)
		ID3D11BlendState_Release(renderer->hosiery_blend_state);
	if (renderer->hosiery_frontface_rasterizer_state != NULL)
		ID3D11RasterizerState_Release(renderer->hosiery_frontface_rasterizer_state);
	if (renderer->hosiery_backface_rasterizer_state != NULL)
		ID3D11RasterizerState_Release(renderer->hosiery_backface_rasterizer_state);
	if (renderer->hosiery_constants != NULL)
		ID3D11Buffer_Release(renderer->hosiery_constants);
	if (renderer->hosiery_input_layout != NULL)
		ID3D11InputLayout_Release(renderer->hosiery_input_layout);
	if (renderer->hosiery_pixel_shader != NULL)
		ID3D11PixelShader_Release(renderer->hosiery_pixel_shader);
	if (renderer->hosiery_vertex_shader != NULL)
		ID3D11VertexShader_Release(renderer->hosiery_vertex_shader);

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
#ifdef SILK_DEBUG
	if (renderer->debug_info_queue != NULL)
	{
		debug_audit_passed = silk_renderer_debug_audit_info_queue(renderer);
		ID3D11InfoQueue_Release(renderer->debug_info_queue);
	}
#endif
	if (renderer->context != NULL)
		ID3D11DeviceContext1_Release(renderer->context);
	if (renderer->device != NULL)
		ID3D11Device1_Release(renderer->device);
	ZeroMemory(renderer, sizeof(*renderer));
	return debug_audit_passed;
}
