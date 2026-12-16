#include "renderer.h"
#include "debug.h"
#include "renderer_internal.h"
#include "resources.h"
#include "skirt.h"
#include "wool.h"
#include <math.h>
#include <limits.h>
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>

_Static_assert(offsetof(SilkVertex, position) == 0u, "SilkVertex POSITION offset mismatch");
_Static_assert(offsetof(SilkVertex, normal) == 12u, "SilkVertex NORMAL offset mismatch");
_Static_assert(offsetof(SilkVertex, uv) == 24u, "SilkVertex TEXCOORD0 offset mismatch");
_Static_assert(offsetof(SilkVertex, detail) == 32u, "SilkVertex TEXCOORD1 offset mismatch");
_Static_assert(sizeof(SilkVertex) == 36u, "SilkVertex stride mismatch");

#define SILK_RENDERER_SAFE_RELEASE(p)                                                                                  \
	do                                                                                                                 \
	{                                                                                                                  \
		if ((p) != NULL)                                                                                               \
		{                                                                                                              \
			(p)->lpVtbl->Release((p));                                                                                 \
			(p) = NULL;                                                                                                \
		}                                                                                                              \
	} while (0)

static void *silk_renderer_get_blob_pointer(ID3DBlob *blob)
{
	return blob->lpVtbl->GetBufferPointer(blob);
}

static SIZE_T silk_renderer_get_blob_size(ID3DBlob *blob)
{
	return blob->lpVtbl->GetBufferSize(blob);
}

static void silk_renderer_release_blob(ID3DBlob *blob)
{
	if (blob != NULL)
		blob->lpVtbl->Release(blob);
}

static int silk_renderer_is_hresult_ok(const char *operation, HRESULT hr)
{
	if (FAILED(hr))
	{
		char message[320];
		snprintf(message, sizeof(message), "Silk D3D11: %s failed (HRESULT=0x%08lx).\n", operation, (unsigned long)hr);
		SILK_DEBUG_LOG_A(message);
		return 0;
	}
	return 1;
}

static void silk_renderer_log_invalid_parameters(const char *operation)
{
	char message[256];
	snprintf(message, sizeof(message), "Silk D3D11: invalid parameters for %s.\n", operation);
	SILK_DEBUG_LOG_A(message);
}

static void silk_renderer_set_identity_matrix(float m[16])
{
	memset(m, 0, 16u * sizeof(float));
	m[0] = m[5] = m[10] = m[15] = 1.0f;
}

static void silk_renderer_multiply_matrices(float out[16], const float a[16], const float b[16])
{
	float t[16];
	unsigned r, c, k;
	for (r = 0u; r < 4u; ++r)
	{
		for (c = 0u; c < 4u; ++c)
		{
			float v = 0.0f;
			for (k = 0u; k < 4u; ++k)
				v += a[r * 4u + k] * b[k * 4u + c];
			t[r * 4u + c] = v;
		}
	}
	memcpy(out, t, sizeof(t));
}

static float silk_renderer_dot_vec3(SilkVec3 a, SilkVec3 b)
{
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

static SilkVec3 silk_renderer_subtract_vec3(SilkVec3 a, SilkVec3 b)
{
	SilkVec3 r = {a.x - b.x, a.y - b.y, a.z - b.z};
	return r;
}

static SilkVec3 silk_renderer_cross_vec3(SilkVec3 a, SilkVec3 b)
{
	SilkVec3 r = {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
	return r;
}

static SilkVec3 silk_renderer_normalize_vec3(SilkVec3 v)
{
	float q = sqrtf(silk_renderer_dot_vec3(v, v));
	if (q > 1.0e-8f)
	{
		v.x /= q;
		v.y /= q;
		v.z /= q;
	}
	return v;
}

static void silk_renderer_build_look_at_matrix_lh(float out[16], SilkVec3 eye, SilkVec3 target)
{
	const SilkVec3 up = {0.0f, 1.0f, 0.0f};
	SilkVec3 z = silk_renderer_normalize_vec3(silk_renderer_subtract_vec3(target, eye));
	SilkVec3 x = silk_renderer_normalize_vec3(silk_renderer_cross_vec3(up, z));
	SilkVec3 y = silk_renderer_cross_vec3(z, x);

	out[0] = x.x;
	out[1] = y.x;
	out[2] = z.x;
	out[3] = 0.0f;
	out[4] = x.y;
	out[5] = y.y;
	out[6] = z.y;
	out[7] = 0.0f;
	out[8] = x.z;
	out[9] = y.z;
	out[10] = z.z;
	out[11] = 0.0f;
	out[12] = -silk_renderer_dot_vec3(x, eye);
	out[13] = -silk_renderer_dot_vec3(y, eye);
	out[14] = -silk_renderer_dot_vec3(z, eye);
	out[15] = 1.0f;
}

#define SILK_RENDERER_CAMERA_BASE_DISTANCE 7.0f
#define SILK_RENDERER_CAMERA_BASE_HEIGHT 3.96f

static float silk_renderer_get_camera_overview_height(const SilkRenderer *r)
{
	const float aspect = (float)r->width / (float)(r->height ? r->height : 1u);
	const float height = 2.28f / (aspect > 0.0f ? aspect : 1.0f);
	return fminf(4.197f, fmaxf(SILK_RENDERER_CAMERA_BASE_HEIGHT, height));
}

static float silk_renderer_get_camera_height(const SilkRenderer *r)
{
	return silk_renderer_get_camera_overview_height(r) * (r->distance / SILK_RENDERER_CAMERA_BASE_DISTANCE);
}

static float silk_renderer_get_camera_target_y(const SilkRenderer *r)
{
	return 4.357f - silk_renderer_get_camera_overview_height(r) * 0.5f;
}

void silk_renderer_pan_camera(SilkRenderer *r, int delta_x, int delta_y)
{
	float pitch, cp, sp, sy, cy, scale;
	SilkVec3 right, up;

	if (r == NULL || !r->initialized || r->height == 0u || (delta_x == 0 && delta_y == 0))
		return;

	r->pitch = silk_renderer_clamp_camera_pitch(r->pitch);
	pitch = r->pitch;
	cp = cosf(pitch);
	sp = sinf(pitch);
	sy = sinf(r->yaw);
	cy = cosf(r->yaw);
	right = (SilkVec3){-cy, 0.0f, sy};
	up = (SilkVec3){-sy * sp, cp, -cy * sp};
	scale = silk_renderer_get_camera_height(r) / (float)r->height;
	if (!isfinite(scale) || scale <= 0.0f)
		return;

	r->camera_pan_world.x += (right.x * (float)delta_x - up.x * (float)delta_y) * scale;
	r->camera_pan_world.y += (right.y * (float)delta_x - up.y * (float)delta_y) * scale;
	r->camera_pan_world.z += (right.z * (float)delta_x - up.z * (float)delta_y) * scale;
}

static void
silk_renderer_build_orthographic_matrix_lh(float out[16], float width, float height, float near_z, float far_z)
{
	memset(out, 0, 16u * sizeof(float));
	out[0] = 2.0f / width;
	out[5] = 2.0f / height;
	out[10] = 1.0f / (far_z - near_z);
	out[14] = -near_z / (far_z - near_z);
	out[15] = 1.0f;
}

void silk_renderer_update_camera(SilkRenderer *r, SilkCameraCB *cb, const float tint[4])
{
	float view[16], projection[16], world_view[16];
	float pitch;
	float cp;
	const float height = silk_renderer_get_camera_height(r);
	const float aspect = (float)r->width / (float)(r->height ? r->height : 1u);
	const float camera_distance = SILK_RENDERER_CAMERA_BASE_DISTANCE;
	SilkVec3 target;
	SilkVec3 eye;

	r->pitch = silk_renderer_clamp_camera_pitch(r->pitch);
	pitch = r->pitch;
	cp = cosf(pitch);
	target = (SilkVec3){
		r->camera_pan_world.x, silk_renderer_get_camera_target_y(r) + r->camera_pan_world.y, r->camera_pan_world.z};
	eye = (SilkVec3){target.x + sinf(r->yaw) * camera_distance * cp,
					 target.y + sinf(pitch) * camera_distance,
					 target.z + cosf(r->yaw) * camera_distance * cp};

	silk_renderer_set_identity_matrix(r->world);
	silk_renderer_build_look_at_matrix_lh(view, eye, target);
	silk_renderer_build_orthographic_matrix_lh(
		projection, height * (aspect > 0.0f ? aspect : 1.0f), height, 0.03f, 25.0f);
	silk_renderer_multiply_matrices(world_view, r->world, view);
	silk_renderer_multiply_matrices(r->view_projection, view, projection);
	silk_renderer_multiply_matrices(cb->mvp, world_view, projection);
	memcpy(cb->world, r->world, sizeof(cb->world));
	cb->camera[0] = eye.x;
	cb->camera[1] = eye.y;
	cb->camera[2] = eye.z;
	cb->camera[3] = target.y;
	memcpy(cb->tint, tint, sizeof(cb->tint));
}

static int silk_renderer_load_shader_blob(const wchar_t *file, ID3DBlob **blob)
{
	HRESULT hr;

	if (file == NULL || blob == NULL)
	{
		silk_renderer_log_invalid_parameters("precompiled shader bytecode");
		return 0;
	}
	*blob = NULL;
	hr = D3DReadFileToBlob(file, blob);
	if (!silk_renderer_is_hresult_ok("load precompiled shader bytecode", hr))
	{
		wchar_t message[512];
		swprintf(message, sizeof(message) / sizeof(message[0]), L"Unable to load precompiled shader: %ls\\n", file);
		SILK_DEBUG_LOG_W(message);
		return 0;
	}
	if (*blob == NULL || silk_renderer_get_blob_size(*blob) == 0u)
	{
		silk_renderer_release_blob(*blob);
		*blob = NULL;
		SILK_DEBUG_LOG_A("Silk D3D11: precompiled shader bytecode is empty.\\n");
		return 0;
	}
	return 1;
}

static int silk_renderer_create_buffer(SilkRenderer *r,
									   const char *label,
									   UINT bytes,
									   UINT bind_flags,
									   D3D11_USAGE usage,
									   UINT cpu_access,
									   const void *initial,
									   ID3D11Buffer **out)
{
	D3D11_BUFFER_DESC desc;
	D3D11_SUBRESOURCE_DATA data;
	HRESULT hr;

	if (r == NULL || r->device == NULL || bytes == 0u || out == NULL ||
		(usage == D3D11_USAGE_IMMUTABLE && initial == NULL))
	{
		silk_renderer_log_invalid_parameters(label);
		return 0;
	}
	memset(&desc, 0, sizeof(desc));
	memset(&data, 0, sizeof(data));
	desc.ByteWidth = bytes;
	desc.Usage = usage;
	desc.BindFlags = bind_flags;
	desc.CPUAccessFlags = cpu_access;
	if (initial != NULL)
		data.pSysMem = initial;
	hr = ID3D11Device_CreateBuffer(r->device, &desc, initial != NULL ? &data : NULL, out);
	return silk_renderer_is_hresult_ok(label, hr);
}

static int silk_renderer_create_mesh_buffers(
	SilkRenderer *r, const char *label, const SilkMesh *mesh, ID3D11Buffer **vb, ID3D11Buffer **ib)
{
	char operation[128];

	if (mesh == NULL || mesh->vertices == NULL || mesh->indices == NULL || mesh->vertex_count == 0u ||
		mesh->index_count == 0u)
	{
		silk_renderer_log_invalid_parameters(label);
		return 0;
	}
	snprintf(operation, sizeof(operation), "%s vertex buffer", label);
	if (!silk_renderer_create_buffer(r,
									 operation,
									 mesh->vertex_count * (UINT)sizeof(SilkVertex),
									 D3D11_BIND_VERTEX_BUFFER,
									 D3D11_USAGE_IMMUTABLE,
									 0u,
									 mesh->vertices,
									 vb))
		return 0;
	snprintf(operation, sizeof(operation), "%s index buffer", label);
	if (!silk_renderer_create_buffer(r,
									 operation,
									 mesh->index_count * (UINT)sizeof(uint32_t),
									 D3D11_BIND_INDEX_BUFFER,
									 D3D11_USAGE_IMMUTABLE,
									 0u,
									 mesh->indices,
									 ib))
		return 0;
	return 1;
}

static int silk_renderer_create_dynamic_mesh_buffers(
	SilkRenderer *r, const char *label, const SilkMesh *mesh, ID3D11Buffer **vb, ID3D11Buffer **ib)
{
	char operation[128];

	if (mesh == NULL || mesh->vertices == NULL || mesh->indices == NULL || mesh->vertex_count == 0u ||
		mesh->index_count == 0u)
	{
		silk_renderer_log_invalid_parameters(label);
		return 0;
	}
	snprintf(operation, sizeof(operation), "%s dynamic vertex buffer", label);
	if (!silk_renderer_create_buffer(r,
									 operation,
									 mesh->vertex_count * (UINT)sizeof(SilkVertex),
									 D3D11_BIND_VERTEX_BUFFER,
									 D3D11_USAGE_DYNAMIC,
									 D3D11_CPU_ACCESS_WRITE,
									 mesh->vertices,
									 vb))
		return 0;
	snprintf(operation, sizeof(operation), "%s index buffer", label);
	if (!silk_renderer_create_buffer(r,
									 operation,
									 mesh->index_count * (UINT)sizeof(uint32_t),
									 D3D11_BIND_INDEX_BUFFER,
									 D3D11_USAGE_IMMUTABLE,
									 0u,
									 mesh->indices,
									 ib))
		return 0;
	return 1;
}

int silk_renderer_upload_dynamic_mesh(ID3D11DeviceContext *context, ID3D11Buffer *buffer, const SilkMesh *mesh)
{
	D3D11_MAPPED_SUBRESOURCE mapped;
	HRESULT hr;
	if (context == NULL || buffer == NULL || mesh == NULL || mesh->vertices == NULL)
		return 0;
	hr = ID3D11DeviceContext_Map(context, (ID3D11Resource *)buffer, 0u, D3D11_MAP_WRITE_DISCARD, 0u, &mapped);
	if (FAILED(hr))
		return 0;
	memcpy(mapped.pData, mesh->vertices, (size_t)mesh->vertex_count * sizeof(SilkVertex));
	ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)buffer, 0u);
	return 1;
}

static int silk_renderer_create_particle_buffers(SilkRenderer *r, const SilkSceneData *scene)
{
	D3D11_BUFFER_DESC desc;
	D3D11_SUBRESOURCE_DATA data;
	D3D11_SHADER_RESOURCE_VIEW_DESC srv;
	D3D11_UNORDERED_ACCESS_VIEW_DESC uav;
	char operation[96];
	unsigned i;

	if (r == NULL || r->device == NULL || scene == NULL || scene->particles == NULL ||
		scene->stock_vertex_count == 0u || (uint64_t)scene->stock_vertex_count * sizeof(SilkParticle) > UINT_MAX)
	{
		silk_renderer_log_invalid_parameters("particle structured buffers");
		return 0;
	}
	if (sizeof(SilkParticle) != 3u * 4u * sizeof(float))
	{
		SILK_DEBUG_LOG_A("Silk D3D11: C/HLSL particle stride mismatch.\n");
		return 0;
	}

	memset(&desc, 0, sizeof(desc));
	memset(&data, 0, sizeof(data));
	desc.ByteWidth = (UINT)((uint64_t)scene->stock_vertex_count * sizeof(SilkParticle));
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
	desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	desc.StructureByteStride = (UINT)sizeof(SilkParticle);
	data.pSysMem = scene->particles;

	memset(&srv, 0, sizeof(srv));
	srv.Format = DXGI_FORMAT_UNKNOWN;
	srv.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
	srv.Buffer.NumElements = scene->stock_vertex_count;

	memset(&uav, 0, sizeof(uav));
	uav.Format = DXGI_FORMAT_UNKNOWN;
	uav.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
	uav.Buffer.NumElements = scene->stock_vertex_count;

	for (i = 0u; i < 2u; ++i)
	{
		snprintf(operation, sizeof(operation), "particle buffer %u", i);
		if (!silk_renderer_is_hresult_ok(operation,
										 ID3D11Device_CreateBuffer(r->device, &desc, &data, &r->particle_buffer[i])))
			return 0;
		snprintf(operation, sizeof(operation), "particle SRV %u", i);
		if (!silk_renderer_is_hresult_ok(
				operation,
				ID3D11Device_CreateShaderResourceView(
					r->device, (ID3D11Resource *)r->particle_buffer[i], &srv, &r->particle_srv[i])))
			return 0;
		snprintf(operation, sizeof(operation), "particle UAV %u", i);
		if (!silk_renderer_is_hresult_ok(
				operation,
				ID3D11Device_CreateUnorderedAccessView(
					r->device, (ID3D11Resource *)r->particle_buffer[i], &uav, &r->particle_uav[i])))
			return 0;
	}
	r->current_particle_buffer = 0u;
	r->cloth_is_rest = 1;
	return 1;
}

static int silk_renderer_create_face_correction_state(SilkRenderer *r)
{
	D3D11_BUFFER_DESC buffer_desc;
	D3D11_SUBRESOURCE_DATA initial_data;
	D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc;
	D3D11_UNORDERED_ACCESS_VIEW_DESC uav_desc;
	const uint32_t initial_state[2] = {1u, 0u};

	if (r == NULL || r->device == NULL)
	{
		silk_renderer_log_invalid_parameters("face-correction state buffer");
		return 0;
	}
	memset(&buffer_desc, 0, sizeof(buffer_desc));
	memset(&initial_data, 0, sizeof(initial_data));
	memset(&srv_desc, 0, sizeof(srv_desc));
	memset(&uav_desc, 0, sizeof(uav_desc));
	buffer_desc.ByteWidth = (UINT)sizeof(initial_state);
	buffer_desc.Usage = D3D11_USAGE_DEFAULT;
	buffer_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
	buffer_desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	buffer_desc.StructureByteStride = (UINT)sizeof(uint32_t);
	initial_data.pSysMem = &initial_state;
	srv_desc.Format = DXGI_FORMAT_UNKNOWN;
	srv_desc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
	srv_desc.Buffer.NumElements = 2u;
	uav_desc.Format = DXGI_FORMAT_UNKNOWN;
	uav_desc.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
	uav_desc.Buffer.NumElements = 2u;

	if (!silk_renderer_is_hresult_ok(
			"create face-correction state buffer",
			ID3D11Device_CreateBuffer(r->device, &buffer_desc, &initial_data, &r->face_correction_state_buffer)))
		return 0;
	if (!silk_renderer_is_hresult_ok(
			"create face-correction state SRV",
			ID3D11Device_CreateShaderResourceView(r->device,
												  (ID3D11Resource *)r->face_correction_state_buffer,
												  &srv_desc,
												  &r->face_correction_state_srv)))
		goto fail;
	if (!silk_renderer_is_hresult_ok(
			"create face-correction state UAV",
			ID3D11Device_CreateUnorderedAccessView(r->device,
												   (ID3D11Resource *)r->face_correction_state_buffer,
												   &uav_desc,
												   &r->face_correction_state_uav)))
		goto fail;
	return 1;

fail:
	SILK_RENDERER_SAFE_RELEASE(r->face_correction_state_srv);
	SILK_RENDERER_SAFE_RELEASE(r->face_correction_state_buffer);
	return 0;
}

static int silk_renderer_create_structured_srv(SilkRenderer *r,
											   const char *label,
											   uint32_t count,
											   UINT stride,
											   const void *initial,
											   ID3D11Buffer **buffer,
											   ID3D11ShaderResourceView **srv)
{
	D3D11_BUFFER_DESC desc;
	D3D11_SUBRESOURCE_DATA data;
	D3D11_SHADER_RESOURCE_VIEW_DESC view;

	if (r == NULL || r->device == NULL || count == 0u || stride == 0u || initial == NULL || buffer == NULL ||
		srv == NULL || (uint64_t)count * stride > UINT_MAX || stride % sizeof(uint32_t) != 0u)
	{
		silk_renderer_log_invalid_parameters(label);
		return 0;
	}
	memset(&desc, 0, sizeof(desc));
	memset(&data, 0, sizeof(data));
	memset(&view, 0, sizeof(view));
	desc.ByteWidth = (UINT)(count * stride);
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	desc.StructureByteStride = stride;
	data.pSysMem = initial;
	view.Format = DXGI_FORMAT_UNKNOWN;
	view.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
	view.Buffer.FirstElement = 0u;
	view.Buffer.NumElements = count;
	if (!silk_renderer_is_hresult_ok(label, ID3D11Device_CreateBuffer(r->device, &desc, &data, buffer)))
		return 0;
	if (!silk_renderer_is_hresult_ok(
			label, ID3D11Device_CreateShaderResourceView(r->device, (ID3D11Resource *)*buffer, &view, srv)))
	{
		SILK_RENDERER_SAFE_RELEASE(*buffer);
		return 0;
	}
	return 1;
}

static int silk_renderer_create_stitch_buffers(SilkRenderer *r, const SilkSceneData *scene)
{
	return silk_renderer_create_structured_srv(r,
											   "stitch node structured buffer",
											   scene->stitch_node_count,
											   (UINT)sizeof(SilkStitchNode),
											   scene->stitch_nodes,
											   &r->stitch_node_buffer,
											   &r->stitch_node_srv) &&
		   silk_renderer_create_structured_srv(r,
											   "particle-to-stitch lookup buffer",
											   scene->stock_vertex_count,
											   (UINT)sizeof(uint32_t),
											   scene->stock_stitch_ids,
											   &r->stitch_particle_node_buffer,
											   &r->stitch_particle_node_srv) &&
		   silk_renderer_create_structured_srv(r,
											   "stitch adjacency buffer",
											   scene->stitch_adjacency_count,
											   (UINT)sizeof(uint32_t),
											   scene->stitch_adjacency,
											   &r->stitch_adjacency_buffer,
											   &r->stitch_adjacency_srv) &&
		   silk_renderer_create_structured_srv(r,
											   "stitch face buffer",
											   scene->stitch_face_count,
											   (UINT)sizeof(SilkStitchFace),
											   scene->stitch_faces,
											   &r->stitch_face_buffer,
											   &r->stitch_face_srv) &&
		   silk_renderer_create_structured_srv(r,
											   "stocking material chart buffer",
											   scene->stock_vertex_count,
											   (UINT)sizeof(SilkStockAttribute),
											   scene->stock_attributes,
											   &r->stock_attribute_buffer,
											   &r->stock_attribute_srv) &&
		   silk_renderer_create_structured_srv(r,
											   "leg collider structured buffer",
											   scene->leg_collider_row_count,
											   (UINT)sizeof(SilkLegColliderRow),
											   scene->leg_colliders,
											   &r->leg_collider_buffer,
											   &r->leg_collider_srv);
}

#define SILK_RENDERER_EDGE_SHADOW_BINS 192u

static void silk_renderer_build_edge_shadow_pixels(const SilkMesh *skirt, uint8_t *pixels)
{
	float edge_height[SILK_RENDERER_EDGE_SHADOW_BINS];
	float edge_radius[SILK_RENDERER_EDGE_SHADOW_BINS];
	const uint32_t segments = SILK_SKIRT_RENDER_GRID_U;
	uint32_t bin;

	if (skirt == NULL || skirt->vertices == NULL || pixels == NULL || skirt->vertex_count < segments + 1u)
		return;
	for (bin = 0u; bin < SILK_RENDERER_EDGE_SHADOW_BINS; bin++)
	{
		edge_height[bin] = FLT_MAX;
		edge_radius[bin] = 0.0f;
	}
	for (bin = 0u; bin < segments; bin++)
	{
		const SilkVertex *first = &skirt->vertices[bin];
		const SilkVertex *second = &skirt->vertices[bin + 1u];
		const float angle_a = atan2f(first->position[0], first->position[2] + .048f) *
							  (float)SILK_RENDERER_EDGE_SHADOW_BINS / (2.0f * SILK_MATH_PI);
		float angle_b = atan2f(second->position[0], second->position[2] + .048f) *
						(float)SILK_RENDERER_EDGE_SHADOW_BINS / (2.0f * SILK_MATH_PI);
		const float height_a = first->position[1], height_b = second->position[1];
		int column;

		if (angle_b - angle_a > (float)SILK_RENDERER_EDGE_SHADOW_BINS * .5f)
			angle_b -= (float)SILK_RENDERER_EDGE_SHADOW_BINS;
		if (angle_b - angle_a < -(float)SILK_RENDERER_EDGE_SHADOW_BINS * .5f)
			angle_b += (float)SILK_RENDERER_EDGE_SHADOW_BINS;
		for (column = (int)ceilf(fminf(angle_a, angle_b) - .5f); column <= (int)floorf(fmaxf(angle_a, angle_b) - .5f);
			 column++)
		{
			const float delta = angle_b - angle_a;
			const float t = ((float)column + .5f - angle_a) / (fabsf(delta) < 1.0e-12f ? 1.0f : delta);
			const uint32_t index =
				(uint32_t)((column + (int)SILK_RENDERER_EDGE_SHADOW_BINS) % (int)SILK_RENDERER_EDGE_SHADOW_BINS);
			const float height = height_a + (height_b - height_a) * t;

			if (height < edge_height[index])
			{
				const float x = first->position[0] + (second->position[0] - first->position[0]) * t;
				const float z = first->position[2] + (second->position[2] - first->position[2]) * t + .048f;
				edge_height[index] = height;
				edge_radius[index] = hypotf(x, z);
			}
		}
	}
	for (bin = 0u; bin < SILK_RENDERER_EDGE_SHADOW_BINS; bin++)
	{
		const float height = edge_height[bin];
		const float red = fminf(1.0f, fmaxf(0.0f, (height - 2.1f) / 1.9f));
		const float green = fminf(1.0f, fmaxf(0.0f, edge_radius[bin] / 1.95f));
		pixels[4u * bin] = (uint8_t)(255.0f * red);
		pixels[4u * bin + 1u] = (uint8_t)(255.0f * green);
		pixels[4u * bin + 2u] = 0u;
		pixels[4u * bin + 3u] = 255u;
	}
}

int silk_renderer_update_edge_shadow(SilkRenderer *renderer, const SilkMesh *skirt)
{
	uint8_t pixels[SILK_RENDERER_EDGE_SHADOW_BINS * 4u];

	if (renderer == NULL || renderer->context == NULL || renderer->edge_shadow_texture == NULL || skirt == NULL ||
		skirt->vertices == NULL || skirt->vertex_count < SILK_SKIRT_RENDER_GRID_U + 1u)
	{
		SILK_DEBUG_LOG_A("Silk D3D11: cannot update skirt edge-shadow texture from an incomplete mesh.\n");
		return 0;
	}
	silk_renderer_build_edge_shadow_pixels(skirt, pixels);
	ID3D11DeviceContext_UpdateSubresource(renderer->context,
										  (ID3D11Resource *)renderer->edge_shadow_texture,
										  0u,
										  NULL,
										  pixels,
										  SILK_RENDERER_EDGE_SHADOW_BINS * 4u,
										  0u);
	return 1;
}

static int silk_renderer_create_edge_shadow_resources(SilkRenderer *renderer, const SilkMesh *skirt)
{
	D3D11_TEXTURE2D_DESC texture_desc;
	D3D11_SUBRESOURCE_DATA initial_data;
	D3D11_SAMPLER_DESC sampler_desc;
	uint8_t pixels[SILK_RENDERER_EDGE_SHADOW_BINS * 4u];

	if (renderer == NULL || renderer->device == NULL || renderer->context == NULL || skirt == NULL ||
		skirt->vertices == NULL || skirt->vertex_count < SILK_SKIRT_RENDER_GRID_U + 1u)
	{
		SILK_DEBUG_LOG_A("Silk D3D11: cannot create edge-shadow texture from an incomplete skirt mesh.\n");
		return 0;
	}
	silk_renderer_build_edge_shadow_pixels(skirt, pixels);
	memset(&texture_desc, 0, sizeof(texture_desc));
	texture_desc.Width = SILK_RENDERER_EDGE_SHADOW_BINS;
	texture_desc.Height = 1u;
	texture_desc.MipLevels = 1u;
	texture_desc.ArraySize = 1u;
	texture_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	texture_desc.SampleDesc.Count = 1u;
	texture_desc.Usage = D3D11_USAGE_DEFAULT;
	texture_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	memset(&initial_data, 0, sizeof(initial_data));
	initial_data.pSysMem = pixels;
	initial_data.SysMemPitch = SILK_RENDERER_EDGE_SHADOW_BINS * 4u;
	if (!silk_renderer_is_hresult_ok(
			"create skirt edge-shadow texture",
			ID3D11Device_CreateTexture2D(
				renderer->device, &texture_desc, &initial_data, &renderer->edge_shadow_texture)))
		return 0;
	if (!silk_renderer_is_hresult_ok(
			"create skirt edge-shadow SRV",
			ID3D11Device_CreateShaderResourceView(
				renderer->device, (ID3D11Resource *)renderer->edge_shadow_texture, NULL, &renderer->edge_shadow_srv)))
		return 0;
	memset(&sampler_desc, 0, sizeof(sampler_desc));
	sampler_desc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	sampler_desc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	sampler_desc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampler_desc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampler_desc.ComparisonFunc = D3D11_COMPARISON_ALWAYS;
	sampler_desc.MinLOD = 0.0f;
	sampler_desc.MaxLOD = FLT_MAX;
	return silk_renderer_is_hresult_ok(
		"create skirt edge-shadow sampler",
		ID3D11Device_CreateSamplerState(renderer->device, &sampler_desc, &renderer->edge_shadow_sampler));
}

static int silk_renderer_create_wool_texture(SilkRenderer *r)
{
	D3D11_TEXTURE2D_DESC texture_desc;
	D3D11_SAMPLER_DESC sampler_desc;
	UINT format_support = 0u;
	uint8_t *pixels;
	HRESULT hr;

	if (r == NULL || r->device == NULL || r->context == NULL)
	{
		silk_renderer_log_invalid_parameters("wool texture");
		return 0;
	}
	pixels = silk_wool_generate();
	if (pixels == NULL)
	{
		SILK_DEBUG_LOG_A("Silk D3D11: wool texture generation failed.\n");
		return 0;
	}

	hr = ID3D11Device_CheckFormatSupport(r->device, DXGI_FORMAT_R8G8B8A8_UNORM, &format_support);
	if (!silk_renderer_is_hresult_ok("check wool texture format support", hr))
	{
		free(pixels);
		return 0;
	}
	if ((format_support & (D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE)) !=
		(D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE))
	{
		SILK_DEBUG_LOG_A("Silk D3D11: R8G8B8A8_UNORM cannot be used as a sampled 2D texture.\n");
		free(pixels);
		return 0;
	}

	memset(&texture_desc, 0, sizeof(texture_desc));
	texture_desc.Width = 512u;
	texture_desc.Height = 512u;
	texture_desc.ArraySize = 1u;
	texture_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	texture_desc.SampleDesc.Count = 1u;
	texture_desc.Usage = D3D11_USAGE_DEFAULT;
	texture_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	if ((format_support & D3D11_FORMAT_SUPPORT_MIP_AUTOGEN) != 0u &&
		(format_support & D3D11_FORMAT_SUPPORT_RENDER_TARGET) != 0u)
	{
		texture_desc.MipLevels = 0u;
		texture_desc.BindFlags |= D3D11_BIND_RENDER_TARGET;
		texture_desc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
	}
	else
	{
		texture_desc.MipLevels = 1u;
		SILK_DEBUG_LOG_A("Silk D3D11: wool texture mip autogeneration unsupported; using one mip level.\n");
	}

	hr = ID3D11Device_CreateTexture2D(r->device, &texture_desc, NULL, &r->wool_texture);
	if (!silk_renderer_is_hresult_ok("create wool texture", hr))
	{
		free(pixels);
		return 0;
	}
	if (!silk_renderer_is_hresult_ok(
			"create wool texture SRV",
			ID3D11Device_CreateShaderResourceView(r->device, (ID3D11Resource *)r->wool_texture, NULL, &r->wool_srv)))
	{
		free(pixels);
		return 0;
	}
	ID3D11DeviceContext_UpdateSubresource(
		r->context, (ID3D11Resource *)r->wool_texture, 0u, NULL, pixels, 512u * 4u, 0u);
	free(pixels);
	if ((texture_desc.MiscFlags & D3D11_RESOURCE_MISC_GENERATE_MIPS) != 0u)
		ID3D11DeviceContext_GenerateMips(r->context, r->wool_srv);

	memset(&sampler_desc, 0, sizeof(sampler_desc));
	sampler_desc.Filter = D3D11_FILTER_ANISOTROPIC;
	sampler_desc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	sampler_desc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
	sampler_desc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
	sampler_desc.MaxAnisotropy = 8u;
	sampler_desc.ComparisonFunc = D3D11_COMPARISON_ALWAYS;
	sampler_desc.MinLOD = 0.0f;
	sampler_desc.MaxLOD = FLT_MAX;
	return silk_renderer_is_hresult_ok("create fabric sampler",
									   ID3D11Device_CreateSamplerState(r->device, &sampler_desc, &r->fabric_sampler));
}

static int silk_renderer_create_targets(SilkRenderer *r)
{
	ID3D11Texture2D *back = NULL;
	D3D11_TEXTURE2D_DESC depth_desc;
	D3D11_DEPTH_STENCIL_VIEW_DESC dsv_desc;
	HRESULT hr;

	if (r == NULL || r->device == NULL || r->swap_chain == NULL || r->context == NULL || r->width == 0u ||
		r->height == 0u)
	{
		silk_renderer_log_invalid_parameters("render targets");
		return 0;
	}
	hr = IDXGISwapChain_GetBuffer(r->swap_chain, 0u, &IID_ID3D11Texture2D, (void **)&back);
	if (!silk_renderer_is_hresult_ok("get swap-chain back buffer", hr))
		return 0;
	hr = ID3D11Device_CreateRenderTargetView(r->device, (ID3D11Resource *)back, NULL, &r->rtv);
	ID3D11Texture2D_Release(back);
	if (!silk_renderer_is_hresult_ok("create back-buffer render target view", hr))
		return 0;

	memset(&depth_desc, 0, sizeof(depth_desc));
	depth_desc.Width = r->width;
	depth_desc.Height = r->height;
	depth_desc.MipLevels = 1u;
	depth_desc.ArraySize = 1u;
	depth_desc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	depth_desc.SampleDesc.Count = 1u;
	depth_desc.Usage = D3D11_USAGE_DEFAULT;
	depth_desc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
	if (!silk_renderer_is_hresult_ok("create depth texture",
									 ID3D11Device_CreateTexture2D(r->device, &depth_desc, NULL, &r->depth_texture)))
		return 0;

	memset(&dsv_desc, 0, sizeof(dsv_desc));
	dsv_desc.Format = depth_desc.Format;
	dsv_desc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	if (!silk_renderer_is_hresult_ok(
			"create depth-stencil view",
			ID3D11Device_CreateDepthStencilView(r->device, (ID3D11Resource *)r->depth_texture, &dsv_desc, &r->dsv)))
		return 0;

	{
		D3D11_VIEWPORT vp;
		vp.TopLeftX = 0.0f;
		vp.TopLeftY = 0.0f;
		vp.Width = (float)r->width;
		vp.Height = (float)r->height;
		vp.MinDepth = 0.0f;
		vp.MaxDepth = 1.0f;
		ID3D11DeviceContext_RSSetViewports(r->context, 1u, &vp);
	}
	return 1;
}

static int silk_renderer_create_states(SilkRenderer *r)
{
	D3D11_BLEND_DESC blend;
	D3D11_DEPTH_STENCIL_DESC depth;
	D3D11_RASTERIZER_DESC raster;

	memset(&blend, 0, sizeof(blend));
	blend.RenderTarget[0].BlendEnable = TRUE;
	blend.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
	blend.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
	blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
	blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
	blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	if (!silk_renderer_is_hresult_ok("create stocking blend state",
									 ID3D11Device_CreateBlendState(r->device, &blend, &r->stock_blend)))
		return 0;

	memset(&depth, 0, sizeof(depth));
	depth.DepthEnable = TRUE;
	depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	depth.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	if (!silk_renderer_is_hresult_ok("create stocking depth state",
									 ID3D11Device_CreateDepthStencilState(r->device, &depth, &r->stock_depth)))
		return 0;

	memset(&raster, 0, sizeof(raster));
	raster.FillMode = D3D11_FILL_SOLID;
	raster.DepthClipEnable = TRUE;
	raster.FrontCounterClockwise = FALSE;
	raster.CullMode = D3D11_CULL_NONE;
	if (!silk_renderer_is_hresult_ok("create rasterizer state",
									 ID3D11Device_CreateRasterizerState(r->device, &raster, &r->rasterizer)))
		return 0;

	/* D3D11's default front-face convention matches the projected source winding. */
	raster.CullMode = D3D11_CULL_FRONT;
	if (!silk_renderer_is_hresult_ok(
			"create stocking back-face rasterizer state",
			ID3D11Device_CreateRasterizerState(r->device, &raster, &r->stock_backface_rasterizer)))
		return 0;

	raster.CullMode = D3D11_CULL_BACK;
	return silk_renderer_is_hresult_ok(
		"create stocking front-face rasterizer state",
		ID3D11Device_CreateRasterizerState(r->device, &raster, &r->stock_frontface_rasterizer));
}

int silk_renderer_init(SilkRenderer *r, HWND window, const SilkSceneData *scene)
{
	D3D_FEATURE_LEVEL requested = D3D_FEATURE_LEVEL_11_1;
	D3D_FEATURE_LEVEL obtained = 0;
	DXGI_SWAP_CHAIN_DESC swap_desc;
	D3D11_FEATURE_DATA_THREADING threading;
	ID3DBlob *solid_vs_blob = NULL, *stock_vs_blob = NULL;
	ID3DBlob *skirt_vs_blob = NULL, *pile_vs_blob = NULL;
	ID3DBlob *blob = NULL;
	D3D11_INPUT_ELEMENT_DESC solid_elements[4];
	D3D11_INPUT_ELEMENT_DESC stock_element;
	D3D11_INPUT_ELEMENT_DESC skirt_elements[3];
	D3D11_BUFFER_DESC cb_desc;
	HRESULT hr;
	const char *failure_stage = "Direct3D device creation";
	char diagnostic[256];
	char failure_detail[320] = {0};
	UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;

	if (r == NULL || scene == NULL || window == NULL)
		return 0;
	ZeroMemory(r, sizeof(*r));
	r->window = window;
	r->yaw = 0.0f;
	r->pitch = 0.01f;
	r->distance = SILK_RENDERER_CAMERA_BASE_DISTANCE;
	{
		RECT rc;
		GetClientRect(window, &rc);
		r->width = (UINT)(rc.right - rc.left);
		r->height = (UINT)(rc.bottom - rc.top);
		if (r->width == 0u)
			r->width = 1280u;
		if (r->height == 0u)
			r->height = 900u;
	}

	memset(&swap_desc, 0, sizeof(swap_desc));
	swap_desc.BufferDesc.Width = r->width;
	swap_desc.BufferDesc.Height = r->height;
	swap_desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swap_desc.SampleDesc.Count = 1u;
	swap_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swap_desc.BufferCount = 2u;
	swap_desc.OutputWindow = window;
	swap_desc.Windowed = TRUE;
	swap_desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

	hr = D3D11CreateDeviceAndSwapChain(NULL,
									   D3D_DRIVER_TYPE_HARDWARE,
									   NULL,
									   flags,
									   &requested,
									   1u,
									   D3D11_SDK_VERSION,
									   &swap_desc,
									   &r->swap_chain,
									   &r->device,
									   &obtained,
									   &r->context);
	if (FAILED(hr) || obtained != D3D_FEATURE_LEVEL_11_1)
	{
		silk_renderer_is_hresult_ok("create Direct3D 11.1 hardware device and swap chain", hr);
		if (SUCCEEDED(hr))
			SILK_DEBUG_LOG_A("Silk D3D11: required feature level 11_1 was not obtained.\n");
		MessageBoxW(window,
					L"無法建立 Direct3D Feature Level 11_1 裝置。請確認 Windows 8+、WDDM 1.2 以上驅動程式及相容 GPU。",
					L"Filament Native - Direct3D 初始化失敗",
					MB_OK | MB_ICONERROR);
		silk_renderer_destroy(r);
		return 0;
	}

	memset(&threading, 0, sizeof(threading));
	if (SUCCEEDED(ID3D11Device_CheckFeatureSupport(r->device, D3D11_FEATURE_THREADING, &threading, sizeof(threading))))
	{
		r->driver_command_lists = threading.DriverCommandLists != FALSE;
		r->driver_concurrent_creates = threading.DriverConcurrentCreates != FALSE;
	}

	failure_stage = "solid HLSL compilation";
	if (!silk_renderer_load_shader_blob(L"shader\\solid_vs_main.cso", &solid_vs_blob) ||
		!silk_renderer_load_shader_blob(L"shader\\solid_ps_main.cso", &blob))
		goto fail;
	failure_stage = "solid shader objects";
	if (!silk_renderer_is_hresult_ok("create solid vertex shader",
									 ID3D11Device_CreateVertexShader(r->device,
																	 silk_renderer_get_blob_pointer(solid_vs_blob),
																	 silk_renderer_get_blob_size(solid_vs_blob),
																	 NULL,
																	 &r->solid_vs)))
		goto fail;
	if (!silk_renderer_is_hresult_ok("create solid pixel shader",
									 ID3D11Device_CreatePixelShader(r->device,
																	silk_renderer_get_blob_pointer(blob),
																	silk_renderer_get_blob_size(blob),
																	NULL,
																	&r->solid_ps)))
		goto fail;
	silk_renderer_release_blob(blob);
	blob = NULL;

	memset(solid_elements, 0, sizeof(solid_elements));
	solid_elements[0].SemanticName = "POSITION";
	solid_elements[0].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	solid_elements[0].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	solid_elements[1].SemanticName = "NORMAL";
	solid_elements[1].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	solid_elements[1].AlignedByteOffset = 12u;
	solid_elements[1].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	solid_elements[2].SemanticName = "TEXCOORD";
	solid_elements[2].Format = DXGI_FORMAT_R32G32_FLOAT;
	solid_elements[2].AlignedByteOffset = 24u;
	solid_elements[2].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	solid_elements[3].SemanticName = "TEXCOORD";
	solid_elements[3].SemanticIndex = 1u;
	solid_elements[3].Format = DXGI_FORMAT_R32_FLOAT;
	solid_elements[3].AlignedByteOffset = 32u;
	solid_elements[3].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	failure_stage = "solid input layout";
	if (!silk_renderer_is_hresult_ok("create solid input layout",
									 ID3D11Device_CreateInputLayout(r->device,
																	solid_elements,
																	4u,
																	silk_renderer_get_blob_pointer(solid_vs_blob),
																	silk_renderer_get_blob_size(solid_vs_blob),
																	&r->solid_layout)))
		goto fail;
	silk_renderer_release_blob(solid_vs_blob);
	solid_vs_blob = NULL;

	failure_stage = "stocking HLSL compilation";
	if (!silk_renderer_load_shader_blob(L"shader\\stocking_vs_main.cso", &stock_vs_blob) ||
		!silk_renderer_load_shader_blob(L"shader\\stocking_ps_main.cso", &blob))
		goto fail;
	failure_stage = "stocking shader objects";
	if (!silk_renderer_is_hresult_ok("create stocking vertex shader",
									 ID3D11Device_CreateVertexShader(r->device,
																	 silk_renderer_get_blob_pointer(stock_vs_blob),
																	 silk_renderer_get_blob_size(stock_vs_blob),
																	 NULL,
																	 &r->stock_vs)))
		goto fail;
	if (!silk_renderer_is_hresult_ok("create stocking pixel shader",
									 ID3D11Device_CreatePixelShader(r->device,
																	silk_renderer_get_blob_pointer(blob),
																	silk_renderer_get_blob_size(blob),
																	NULL,
																	&r->stock_ps)))
		goto fail;
	silk_renderer_release_blob(blob);
	blob = NULL;

	memset(&stock_element, 0, sizeof(stock_element));
	stock_element.SemanticName = "TEXCOORD";
	stock_element.Format = DXGI_FORMAT_R32G32_FLOAT;
	stock_element.InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	failure_stage = "stocking input layout";
	if (!silk_renderer_is_hresult_ok("create stocking input layout",
									 ID3D11Device_CreateInputLayout(r->device,
																	&stock_element,
																	1u,
																	silk_renderer_get_blob_pointer(stock_vs_blob),
																	silk_renderer_get_blob_size(stock_vs_blob),
																	&r->stock_layout)))
		goto fail;
	silk_renderer_release_blob(stock_vs_blob);
	stock_vs_blob = NULL;

	failure_stage = "skirt HLSL compilation";
	if (!silk_renderer_load_shader_blob(L"shader\\skirt_vs_main.cso", &skirt_vs_blob) ||
		!silk_renderer_load_shader_blob(L"shader\\skirt_ps_main.cso", &blob))
		goto fail;
	failure_stage = "skirt shader objects";
	if (!silk_renderer_is_hresult_ok("create skirt vertex shader",
									 ID3D11Device_CreateVertexShader(r->device,
																	 silk_renderer_get_blob_pointer(skirt_vs_blob),
																	 silk_renderer_get_blob_size(skirt_vs_blob),
																	 NULL,
																	 &r->skirt_vs)))
		goto fail;
	if (!silk_renderer_is_hresult_ok("create skirt pixel shader",
									 ID3D11Device_CreatePixelShader(r->device,
																	silk_renderer_get_blob_pointer(blob),
																	silk_renderer_get_blob_size(blob),
																	NULL,
																	&r->skirt_ps)))
		goto fail;
	memset(skirt_elements, 0, sizeof(skirt_elements));
	skirt_elements[0].SemanticName = "POSITION";
	skirt_elements[0].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	skirt_elements[0].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	skirt_elements[1].SemanticName = "NORMAL";
	skirt_elements[1].Format = DXGI_FORMAT_R32G32B32_FLOAT;
	skirt_elements[1].AlignedByteOffset = 12u;
	skirt_elements[1].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	skirt_elements[2].SemanticName = "TEXCOORD";
	skirt_elements[2].Format = DXGI_FORMAT_R32G32_FLOAT;
	skirt_elements[2].AlignedByteOffset = 24u;
	skirt_elements[2].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	failure_stage = "skirt input layout";
	if (!silk_renderer_is_hresult_ok("create skirt input layout",
									 ID3D11Device_CreateInputLayout(r->device,
																	skirt_elements,
																	3u,
																	silk_renderer_get_blob_pointer(skirt_vs_blob),
																	silk_renderer_get_blob_size(skirt_vs_blob),
																	&r->skirt_layout)))
		goto fail;
	silk_renderer_release_blob(skirt_vs_blob);
	skirt_vs_blob = NULL;
	silk_renderer_release_blob(blob);
	blob = NULL;

	failure_stage = "skirt pile HLSL compilation";
	if (!silk_renderer_load_shader_blob(L"shader\\skirt_pile_vs_main.cso", &pile_vs_blob) ||
		!silk_renderer_load_shader_blob(L"shader\\skirt_pile_ps_main.cso", &blob))
		goto fail;
	failure_stage = "skirt pile shader objects";
	if (!silk_renderer_is_hresult_ok("create skirt pile vertex shader",
									 ID3D11Device_CreateVertexShader(r->device,
																	 silk_renderer_get_blob_pointer(pile_vs_blob),
																	 silk_renderer_get_blob_size(pile_vs_blob),
																	 NULL,
																	 &r->skirt_pile_vs)))
		goto fail;
	if (!silk_renderer_is_hresult_ok("create skirt pile pixel shader",
									 ID3D11Device_CreatePixelShader(r->device,
																	silk_renderer_get_blob_pointer(blob),
																	silk_renderer_get_blob_size(blob),
																	NULL,
																	&r->skirt_pile_ps)))
		goto fail;
	silk_renderer_release_blob(pile_vs_blob);
	pile_vs_blob = NULL;
	silk_renderer_release_blob(blob);
	blob = NULL;

	failure_stage = "hem pixel shader compilation";
	if (!silk_renderer_load_shader_blob(L"shader\\skirt_hem_ps_main.cso", &blob))
		goto fail;
	failure_stage = "hem pixel shader object";
	hr = ID3D11Device_CreatePixelShader(
		r->device, silk_renderer_get_blob_pointer(blob), silk_renderer_get_blob_size(blob), NULL, &r->hem_ps);
	silk_renderer_release_blob(blob);
	blob = NULL;
	if (!silk_renderer_is_hresult_ok("create hem pixel shader", hr))
		goto fail;

	failure_stage = "waistband pixel shader compilation";
	if (!silk_renderer_load_shader_blob(L"shader\\skirt_waistband_ps_main.cso", &blob))
		goto fail;
	failure_stage = "waistband pixel shader object";
	hr = ID3D11Device_CreatePixelShader(
		r->device, silk_renderer_get_blob_pointer(blob), silk_renderer_get_blob_size(blob), NULL, &r->waistband_ps);
	silk_renderer_release_blob(blob);
	blob = NULL;
	if (!silk_renderer_is_hresult_ok("create waistband pixel shader", hr))
		goto fail;

	failure_stage = "cloth compute shader bytecode loading";
	hr = D3DReadFileToBlob(L"shader\\cloth_cs_main.cso", &blob);
	if (!silk_renderer_is_hresult_ok("load precompiled cloth compute shader", hr))
		goto fail;
	failure_stage = "cloth compute shader object";
	hr = ID3D11Device_CreateComputeShader(
		r->device, silk_renderer_get_blob_pointer(blob), silk_renderer_get_blob_size(blob), NULL, &r->cloth_cs);
	silk_renderer_release_blob(blob);
	blob = NULL;
	if (!silk_renderer_is_hresult_ok("create cloth compute shader", hr))
		goto fail;

	failure_stage = "cloth face-correction compute shader bytecode loading";
	hr = D3DReadFileToBlob(L"shader\\cloth_faces_cs_main.cso", &blob);
	if (!silk_renderer_is_hresult_ok("load precompiled cloth face-correction compute shader", hr))
		goto fail;
	failure_stage = "cloth face-correction compute shader object";
	hr = ID3D11Device_CreateComputeShader(
		r->device, silk_renderer_get_blob_pointer(blob), silk_renderer_get_blob_size(blob), NULL, &r->cloth_faces_cs);
	silk_renderer_release_blob(blob);
	blob = NULL;
	if (!silk_renderer_is_hresult_ok("create cloth face-correction compute shader", hr))
		goto fail;

	failure_stage = "cloth projection compute shader bytecode loading";
	hr = D3DReadFileToBlob(L"shader\\cloth_projection_cs_main.cso", &blob);
	if (!silk_renderer_is_hresult_ok("load precompiled cloth projection compute shader", hr))
		goto fail;
	failure_stage = "cloth projection compute shader object";
	hr = ID3D11Device_CreateComputeShader(r->device,
										  silk_renderer_get_blob_pointer(blob),
										  silk_renderer_get_blob_size(blob),
										  NULL,
										  &r->cloth_projection_cs);
	silk_renderer_release_blob(blob);
	blob = NULL;
	if (!silk_renderer_is_hresult_ok("create cloth projection compute shader", hr))
		goto fail;

	memset(&cb_desc, 0, sizeof(cb_desc));
	cb_desc.ByteWidth = (UINT)sizeof(SilkCameraCB);
	cb_desc.Usage = D3D11_USAGE_DEFAULT;
	cb_desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	failure_stage = "constant buffers";
	if ((sizeof(SilkCameraCB) & 15u) != 0u || (sizeof(SilkClothCB) & 15u) != 0u)
	{
		SILK_DEBUG_LOG_A("Silk D3D11: constant-buffer structure size is not 16-byte aligned.\n");
		goto fail;
	}
	if (!silk_renderer_is_hresult_ok("create camera constant buffer",
									 ID3D11Device_CreateBuffer(r->device, &cb_desc, NULL, &r->camera_cb)))
		goto fail;
	cb_desc.ByteWidth = (UINT)sizeof(SilkClothCB);
	if (!silk_renderer_is_hresult_ok("create cloth constant buffer",
									 ID3D11Device_CreateBuffer(r->device, &cb_desc, NULL, &r->cloth_cb)))
		goto fail;

	failure_stage = "body mesh buffers";
	if (!silk_renderer_create_mesh_buffers(r, "body mesh", &scene->body, &r->body_vb, &r->body_ib))
		goto fail;
	failure_stage = "skirt mesh buffers";
	if (!silk_renderer_create_dynamic_mesh_buffers(r, "skirt mesh", &scene->skirt, &r->skirt_vb, &r->skirt_ib))
		goto fail;
	failure_stage = "hem mesh buffers";
	if (!silk_renderer_create_dynamic_mesh_buffers(r, "hem mesh", &scene->hem_facing, &r->hem_vb, &r->hem_ib))
		goto fail;
	failure_stage = "waistband mesh buffers";
	if (!silk_renderer_create_dynamic_mesh_buffers(
			r, "waistband mesh", &scene->waistband, &r->waistband_vb, &r->waistband_ib))
		goto fail;
	failure_stage = "fitted brief mesh buffers";
	if (!silk_renderer_create_mesh_buffers(r, "fitted brief mesh", &scene->briefs, &r->briefs_vb, &r->briefs_ib))
		goto fail;
	r->body_index_count = scene->body.index_count;
	r->briefs_index_count = scene->briefs.index_count;
	r->skirt_index_count = scene->skirt.index_count;
	r->hem_index_count = scene->hem_facing.index_count;
	r->waistband_index_count = scene->waistband.index_count;

	failure_stage = "stocking static buffers";
	if (!silk_renderer_create_buffer(r,
									 "stocking UV vertex buffer",
									 scene->stock_vertex_count * 2u * (UINT)sizeof(float),
									 D3D11_BIND_VERTEX_BUFFER,
									 D3D11_USAGE_IMMUTABLE,
									 0u,
									 scene->stock_uv,
									 &r->stock_uv_vb))
		goto fail;
	if (!silk_renderer_create_buffer(r,
									 "stocking index buffer",
									 scene->stock_index_count * (UINT)sizeof(uint32_t),
									 D3D11_BIND_INDEX_BUFFER,
									 D3D11_USAGE_IMMUTABLE,
									 0u,
									 scene->stock_indices,
									 &r->stock_ib))
		goto fail;
	failure_stage = "stocking particle buffers";
	if (!silk_renderer_create_particle_buffers(r, scene))
		goto fail;
	failure_stage = "face-correction state buffer";
	if (!silk_renderer_create_face_correction_state(r))
		goto fail;
	failure_stage = "shared stocking stitch buffers";
	if (!silk_renderer_create_stitch_buffers(r, scene))
		goto fail;
	failure_stage = "D3D11 render states";
	if (!silk_renderer_create_states(r))
		goto fail;

	failure_stage = "skirt edge-shadow texture";
	if (!silk_renderer_create_edge_shadow_resources(r, &scene->skirt))
		goto fail;
	failure_stage = "wool texture and sampler";
	if (!silk_renderer_create_wool_texture(r))
		goto fail;
	failure_stage = "embedded skin maps";
	if (!silk_resources_load_skin_textures(r, failure_detail, sizeof(failure_detail)))
		goto fail;
	failure_stage = "swap-chain and depth targets";
	if (!silk_renderer_create_targets(r))
		goto fail;

	r->initialized = 1;
#ifdef SILK_DEBUG
	silk_debug_gpu_profiler_init(r);
#endif
	{
		char diagnostic[192];
		snprintf(diagnostic,
				 sizeof(diagnostic),
				 "Silk D3D11.1: FL=11_1, commandLists=%d, concurrentCreates=%d, particles=%u\n",
				 r->driver_command_lists,
				 r->driver_concurrent_creates,
				 scene->stock_vertex_count);
		SILK_DEBUG_LOG_A(diagnostic);
	}
	return 1;

fail:
	if (failure_detail[0] != '\0')
		snprintf(diagnostic,
				 sizeof(diagnostic),
				 "Silk D3D11: renderer initialization failed at %s: %s\n",
				 failure_stage,
				 failure_detail);
	else
		snprintf(diagnostic, sizeof(diagnostic), "Silk D3D11: renderer initialization failed at %s.\n", failure_stage);
	SILK_DEBUG_LOG_A(diagnostic);
	if (blob != NULL)
		silk_renderer_release_blob(blob);
	if (solid_vs_blob != NULL)
		silk_renderer_release_blob(solid_vs_blob);
	if (stock_vs_blob != NULL)
		silk_renderer_release_blob(stock_vs_blob);
	if (skirt_vs_blob != NULL)
		silk_renderer_release_blob(skirt_vs_blob);
	if (pile_vs_blob != NULL)
		silk_renderer_release_blob(pile_vs_blob);
	{
		wchar_t message[512];
		swprintf(message,
				 sizeof(message) / sizeof(message[0]),
				 failure_detail[0] != '\0' ? L"初始化在階段「%hs」失敗。\n原因：%hs"
										   : L"初始化在階段「%hs」失敗。\n請查看 DebugView 中的 API 與 HRESULT 訊息。",
				 failure_stage,
				 failure_detail);
		MessageBoxW(window, message, L"Filament Native - 初始化失敗", MB_OK | MB_ICONERROR);
	}
	silk_renderer_destroy(r);
	return 0;
}

void silk_renderer_resize(SilkRenderer *r, UINT width, UINT height)
{
	if (r == NULL || r->swap_chain == NULL || width == 0u || height == 0u)
		return;
	ID3D11DeviceContext_OMSetRenderTargets(r->context, 0u, NULL, NULL);
	SILK_RENDERER_SAFE_RELEASE(r->rtv);
	SILK_RENDERER_SAFE_RELEASE(r->dsv);
	SILK_RENDERER_SAFE_RELEASE(r->depth_texture);

	{
		const HRESULT hr = IDXGISwapChain_ResizeBuffers(r->swap_chain, 0u, width, height, DXGI_FORMAT_UNKNOWN, 0u);
		if (!silk_renderer_is_hresult_ok("resize swap-chain buffers", hr))
		{
			r->fatal_error = 1;
			return;
		}
		r->width = width;
		r->height = height;
		if (!silk_renderer_create_targets(r))
		{
			SILK_DEBUG_LOG_A("Silk: resize target creation failed.\n");
			r->fatal_error = 1;
		}
	}
}

void silk_renderer_destroy(SilkRenderer *r)
{
	if (r == NULL)
		return;
#ifdef SILK_DEBUG
	silk_debug_gpu_profiler_destroy(r);
#endif
	if (r->context != NULL)
		ID3D11DeviceContext_ClearState(r->context);
	SILK_RENDERER_SAFE_RELEASE(r->rtv);
	SILK_RENDERER_SAFE_RELEASE(r->dsv);
	SILK_RENDERER_SAFE_RELEASE(r->depth_texture);
	SILK_RENDERER_SAFE_RELEASE(r->solid_vs);
	SILK_RENDERER_SAFE_RELEASE(r->solid_ps);
	SILK_RENDERER_SAFE_RELEASE(r->stock_vs);
	SILK_RENDERER_SAFE_RELEASE(r->stock_ps);
	SILK_RENDERER_SAFE_RELEASE(r->skirt_vs);
	SILK_RENDERER_SAFE_RELEASE(r->skirt_pile_vs);
	SILK_RENDERER_SAFE_RELEASE(r->skirt_ps);
	SILK_RENDERER_SAFE_RELEASE(r->skirt_pile_ps);
	SILK_RENDERER_SAFE_RELEASE(r->hem_ps);
	SILK_RENDERER_SAFE_RELEASE(r->waistband_ps);
	SILK_RENDERER_SAFE_RELEASE(r->cloth_cs);
	SILK_RENDERER_SAFE_RELEASE(r->cloth_faces_cs);
	SILK_RENDERER_SAFE_RELEASE(r->cloth_projection_cs);
	SILK_RENDERER_SAFE_RELEASE(r->solid_layout);
	SILK_RENDERER_SAFE_RELEASE(r->skirt_layout);
	SILK_RENDERER_SAFE_RELEASE(r->stock_layout);
	SILK_RENDERER_SAFE_RELEASE(r->camera_cb);
	SILK_RENDERER_SAFE_RELEASE(r->cloth_cb);
	SILK_RENDERER_SAFE_RELEASE(r->stock_blend);
	SILK_RENDERER_SAFE_RELEASE(r->stock_depth);
	SILK_RENDERER_SAFE_RELEASE(r->stock_backface_rasterizer);
	SILK_RENDERER_SAFE_RELEASE(r->stock_frontface_rasterizer);
	SILK_RENDERER_SAFE_RELEASE(r->rasterizer);
	SILK_RENDERER_SAFE_RELEASE(r->edge_shadow_sampler);
	SILK_RENDERER_SAFE_RELEASE(r->edge_shadow_srv);
	SILK_RENDERER_SAFE_RELEASE(r->edge_shadow_texture);
	SILK_RENDERER_SAFE_RELEASE(r->wool_srv);
	SILK_RENDERER_SAFE_RELEASE(r->wool_texture);
	silk_resources_release_skin_textures(r);
	SILK_RENDERER_SAFE_RELEASE(r->stock_attribute_srv);
	SILK_RENDERER_SAFE_RELEASE(r->stock_attribute_buffer);
	SILK_RENDERER_SAFE_RELEASE(r->fabric_sampler);
	SILK_RENDERER_SAFE_RELEASE(r->body_vb);
	SILK_RENDERER_SAFE_RELEASE(r->body_ib);
	SILK_RENDERER_SAFE_RELEASE(r->briefs_vb);
	SILK_RENDERER_SAFE_RELEASE(r->briefs_ib);
	SILK_RENDERER_SAFE_RELEASE(r->skirt_vb);
	SILK_RENDERER_SAFE_RELEASE(r->skirt_ib);
	SILK_RENDERER_SAFE_RELEASE(r->hem_vb);
	SILK_RENDERER_SAFE_RELEASE(r->hem_ib);
	SILK_RENDERER_SAFE_RELEASE(r->waistband_vb);
	SILK_RENDERER_SAFE_RELEASE(r->waistband_ib);
	SILK_RENDERER_SAFE_RELEASE(r->stitch_node_srv);
	SILK_RENDERER_SAFE_RELEASE(r->stitch_particle_node_srv);
	SILK_RENDERER_SAFE_RELEASE(r->stitch_adjacency_srv);
	SILK_RENDERER_SAFE_RELEASE(r->stitch_face_srv);
	SILK_RENDERER_SAFE_RELEASE(r->leg_collider_srv);
	SILK_RENDERER_SAFE_RELEASE(r->leg_collider_buffer);
	SILK_RENDERER_SAFE_RELEASE(r->face_correction_state_srv);
	SILK_RENDERER_SAFE_RELEASE(r->face_correction_state_uav);
	SILK_RENDERER_SAFE_RELEASE(r->face_correction_state_buffer);
	SILK_RENDERER_SAFE_RELEASE(r->stitch_node_buffer);
	SILK_RENDERER_SAFE_RELEASE(r->stitch_particle_node_buffer);
	SILK_RENDERER_SAFE_RELEASE(r->stitch_adjacency_buffer);
	SILK_RENDERER_SAFE_RELEASE(r->stitch_face_buffer);
	SILK_RENDERER_SAFE_RELEASE(r->stock_uv_vb);
	SILK_RENDERER_SAFE_RELEASE(r->stock_ib);
	SILK_RENDERER_SAFE_RELEASE(r->particle_srv[0]);
	SILK_RENDERER_SAFE_RELEASE(r->particle_srv[1]);
	SILK_RENDERER_SAFE_RELEASE(r->particle_uav[0]);
	SILK_RENDERER_SAFE_RELEASE(r->particle_uav[1]);
	SILK_RENDERER_SAFE_RELEASE(r->particle_buffer[0]);
	SILK_RENDERER_SAFE_RELEASE(r->particle_buffer[1]);
	SILK_RENDERER_SAFE_RELEASE(r->swap_chain);
	SILK_RENDERER_SAFE_RELEASE(r->context);
	SILK_RENDERER_SAFE_RELEASE(r->device);
	ZeroMemory(r, sizeof(*r));
}