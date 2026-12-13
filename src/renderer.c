#include "silk.h"
#include "resource.h"
#include <wincodec.h>
#include <objbase.h>
#include <math.h>
#include <limits.h>
#include <float.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>

_Static_assert(offsetof(SilkVertex, position) == 0u, "SilkVertex POSITION offset mismatch");
_Static_assert(offsetof(SilkVertex, normal) == 12u, "SilkVertex NORMAL offset mismatch");
_Static_assert(offsetof(SilkVertex, uv) == 24u, "SilkVertex TEXCOORD0 offset mismatch");
_Static_assert(offsetof(SilkVertex, detail) == 32u, "SilkVertex TEXCOORD1 offset mismatch");
_Static_assert(sizeof(SilkVertex) == 36u, "SilkVertex stride mismatch");

#define SAFE_RELEASE(p)                                                                                                \
	do                                                                                                                 \
	{                                                                                                                  \
		if ((p) != NULL)                                                                                               \
		{                                                                                                              \
			(p)->lpVtbl->Release((p));                                                                                 \
			(p) = NULL;                                                                                                \
		}                                                                                                              \
	} while (0)

static void *silk_blob_pointer(ID3DBlob *blob)
{
	return blob->lpVtbl->GetBufferPointer(blob);
}

static SIZE_T silk_blob_size(ID3DBlob *blob)
{
	return blob->lpVtbl->GetBufferSize(blob);
}

static void silk_blob_release(ID3DBlob *blob)
{
	if (blob != NULL)
		blob->lpVtbl->Release(blob);
}

static int silk_hresult_ok(const char *operation, HRESULT hr)
{
	if (FAILED(hr))
	{
		char message[320];
		snprintf(message, sizeof(message), "Silk D3D11: %s failed (HRESULT=0x%08lx).\n", operation, (unsigned long)hr);
		OutputDebugStringA(message);
		return 0;
	}
	return 1;
}

static void silk_log_invalid(const char *operation)
{
	char message[256];
	snprintf(message, sizeof(message), "Silk D3D11: invalid parameters for %s.\n", operation);
	OutputDebugStringA(message);
}

static void silk_mat_identity(float m[16])
{
	memset(m, 0, 16u * sizeof(float));
	m[0] = m[5] = m[10] = m[15] = 1.0f;
}

static void silk_mat_mul(float out[16], const float a[16], const float b[16])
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

static float silk_dot3(SilkVec3 a, SilkVec3 b)
{
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

static SilkVec3 silk_sub3(SilkVec3 a, SilkVec3 b)
{
	SilkVec3 r = {a.x - b.x, a.y - b.y, a.z - b.z};
	return r;
}

static SilkVec3 silk_cross3(SilkVec3 a, SilkVec3 b)
{
	SilkVec3 r = {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
	return r;
}

static SilkVec3 silk_normalize3(SilkVec3 v)
{
	float q = sqrtf(silk_dot3(v, v));
	if (q > 1.0e-8f)
	{
		v.x /= q;
		v.y /= q;
		v.z /= q;
	}
	return v;
}

static void silk_mat_look_at_lh(float out[16], SilkVec3 eye, SilkVec3 target)
{
	const SilkVec3 up = {0.0f, 1.0f, 0.0f};
	SilkVec3 z = silk_normalize3(silk_sub3(target, eye));
	SilkVec3 x = silk_normalize3(silk_cross3(up, z));
	SilkVec3 y = silk_cross3(z, x);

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
	out[12] = -silk_dot3(x, eye);
	out[13] = -silk_dot3(y, eye);
	out[14] = -silk_dot3(z, eye);
	out[15] = 1.0f;
}

#define SILK_CAMERA_BASE_DISTANCE 7.0f
#define SILK_CAMERA_BASE_HEIGHT 3.96f

static float silk_camera_overview_height(const SilkRenderer *r)
{
	const float aspect = (float)r->width / (float)(r->height ? r->height : 1u);
	const float height = 2.28f / (aspect > 0.0f ? aspect : 1.0f);
	return fminf(4.197f, fmaxf(SILK_CAMERA_BASE_HEIGHT, height));
}

static float silk_camera_height(const SilkRenderer *r)
{
	return silk_camera_overview_height(r) * (r->distance / SILK_CAMERA_BASE_DISTANCE);
}

static float silk_camera_target_y(const SilkRenderer *r)
{
	return 4.357f - silk_camera_overview_height(r) * 0.5f;
}

static void silk_mat_orthographic_lh(float out[16], float width, float height, float near_z, float far_z)
{
	memset(out, 0, 16u * sizeof(float));
	out[0] = 2.0f / width;
	out[5] = 2.0f / height;
	out[10] = 1.0f / (far_z - near_z);
	out[14] = -near_z / (far_z - near_z);
	out[15] = 1.0f;
}

static void silk_update_camera(SilkRenderer *r, SilkCameraCB *cb, const float tint[4])
{
	float view[16], projection[16], world_view[16];
	const float cp = cosf(r->pitch);
	const float height = silk_camera_height(r);
	const float aspect = (float)r->width / (float)(r->height ? r->height : 1u);
	const float camera_distance = SILK_CAMERA_BASE_DISTANCE;
	const SilkVec3 target = {0.0f, silk_camera_target_y(r), 0.0f};
	const SilkVec3 eye = {target.x + sinf(r->yaw) * camera_distance * cp,
						  target.y + sinf(r->pitch) * camera_distance,
						  target.z + cosf(r->yaw) * camera_distance * cp};

	silk_mat_identity(r->world);
	silk_mat_look_at_lh(view, eye, target);
	silk_mat_orthographic_lh(projection, height * (aspect > 0.0f ? aspect : 1.0f), height, 0.03f, 25.0f);
	silk_mat_mul(world_view, r->world, view);
	silk_mat_mul(r->view_projection, view, projection);
	silk_mat_mul(cb->mvp, world_view, projection);
	memcpy(cb->world, r->world, sizeof(cb->world));
	cb->camera[0] = eye.x;
	cb->camera[1] = eye.y;
	cb->camera[2] = eye.z;
	cb->camera[3] = target.y;
	memcpy(cb->tint, tint, sizeof(cb->tint));
}

static int silk_create_shader_blob(const wchar_t *file, const char *entry, const char *target, ID3DBlob **blob)
{
	ID3DBlob *errors = NULL;
	HRESULT hr = D3DCompileFromFile(file,
									NULL,
									D3D_COMPILE_STANDARD_FILE_INCLUDE,
									entry,
									target,
									D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3,
									0u,
									blob,
									&errors);
	if (errors != NULL)
	{
		if (FAILED(hr))
			OutputDebugStringA((const char *)silk_blob_pointer(errors));
		silk_blob_release(errors);
	}
	if (FAILED(hr))
	{
		wchar_t message[512];
		char details[256];
		swprintf(message,
				 sizeof(message) / sizeof(message[0]),
				 L"HLSL compile failed: %ls (0x%08lx)\n",
				 file,
				 (unsigned long)hr);
		snprintf(details, sizeof(details), "%s / %s\n", entry, target);
		OutputDebugStringW(message);
		OutputDebugStringA(details);
		return 0;
	}
	return 1;
}

static int silk_create_buffer(SilkRenderer *r,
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
		silk_log_invalid(label);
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
	return silk_hresult_ok(label, hr);
}

static int
silk_create_mesh_buffers(SilkRenderer *r, const char *label, const SilkMesh *mesh, ID3D11Buffer **vb, ID3D11Buffer **ib)
{
	char operation[128];

	if (mesh == NULL || mesh->vertices == NULL || mesh->indices == NULL || mesh->vertex_count == 0u ||
		mesh->index_count == 0u)
	{
		silk_log_invalid(label);
		return 0;
	}
	snprintf(operation, sizeof(operation), "%s vertex buffer", label);
	if (!silk_create_buffer(r,
							operation,
							mesh->vertex_count * (UINT)sizeof(SilkVertex),
							D3D11_BIND_VERTEX_BUFFER,
							D3D11_USAGE_IMMUTABLE,
							0u,
							mesh->vertices,
							vb))
		return 0;
	snprintf(operation, sizeof(operation), "%s index buffer", label);
	if (!silk_create_buffer(r,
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

static int silk_create_dynamic_mesh_buffers(
	SilkRenderer *r, const char *label, const SilkMesh *mesh, ID3D11Buffer **vb, ID3D11Buffer **ib)
{
	char operation[128];

	if (mesh == NULL || mesh->vertices == NULL || mesh->indices == NULL || mesh->vertex_count == 0u ||
		mesh->index_count == 0u)
	{
		silk_log_invalid(label);
		return 0;
	}
	snprintf(operation, sizeof(operation), "%s dynamic vertex buffer", label);
	if (!silk_create_buffer(r,
							operation,
							mesh->vertex_count * (UINT)sizeof(SilkVertex),
							D3D11_BIND_VERTEX_BUFFER,
							D3D11_USAGE_DYNAMIC,
							D3D11_CPU_ACCESS_WRITE,
							mesh->vertices,
							vb))
		return 0;
	snprintf(operation, sizeof(operation), "%s index buffer", label);
	if (!silk_create_buffer(r,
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

static int silk_upload_dynamic_mesh(ID3D11DeviceContext *context, ID3D11Buffer *buffer, const SilkMesh *mesh)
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

static int silk_create_particle_buffers(SilkRenderer *r, const SilkSceneData *scene)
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
		silk_log_invalid("particle structured buffers");
		return 0;
	}
	if (sizeof(SilkParticle) != 3u * 4u * sizeof(float))
	{
		OutputDebugStringA("Silk D3D11: C/HLSL particle stride mismatch.\n");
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
		if (!silk_hresult_ok(operation, ID3D11Device_CreateBuffer(r->device, &desc, &data, &r->particle_buffer[i])))
			return 0;
		snprintf(operation, sizeof(operation), "particle SRV %u", i);
		if (!silk_hresult_ok(operation,
							 ID3D11Device_CreateShaderResourceView(
								 r->device, (ID3D11Resource *)r->particle_buffer[i], &srv, &r->particle_srv[i])))
			return 0;
		snprintf(operation, sizeof(operation), "particle UAV %u", i);
		if (!silk_hresult_ok(operation,
							 ID3D11Device_CreateUnorderedAccessView(
								 r->device, (ID3D11Resource *)r->particle_buffer[i], &uav, &r->particle_uav[i])))
			return 0;
	}
	r->current_particle_buffer = 0u;
	r->cloth_is_rest = 1;
	return 1;
}

static int silk_create_structured_srv(SilkRenderer *r,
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
		silk_log_invalid(label);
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
	if (!silk_hresult_ok(label, ID3D11Device_CreateBuffer(r->device, &desc, &data, buffer)))
		return 0;
	if (!silk_hresult_ok(label,
						 ID3D11Device_CreateShaderResourceView(r->device, (ID3D11Resource *)*buffer, &view, srv)))
	{
		SAFE_RELEASE(*buffer);
		return 0;
	}
	return 1;
}

static int silk_create_stitch_buffers(SilkRenderer *r, const SilkSceneData *scene)
{
	return silk_create_structured_srv(r,
									  "stitch node structured buffer",
									  scene->stitch_node_count,
									  (UINT)sizeof(SilkStitchNode),
									  scene->stitch_nodes,
									  &r->stitch_node_buffer,
									  &r->stitch_node_srv) &&
		   silk_create_structured_srv(r,
									  "particle-to-stitch lookup buffer",
									  scene->stock_vertex_count,
									  (UINT)sizeof(uint32_t),
									  scene->stock_stitch_ids,
									  &r->stitch_particle_node_buffer,
									  &r->stitch_particle_node_srv) &&
		   silk_create_structured_srv(r,
									  "stitch adjacency buffer",
									  scene->stitch_adjacency_count,
									  (UINT)sizeof(uint32_t),
									  scene->stitch_adjacency,
									  &r->stitch_adjacency_buffer,
									  &r->stitch_adjacency_srv) &&
		   silk_create_structured_srv(r,
									  "stitch face buffer",
									  scene->stitch_face_count,
									  (UINT)sizeof(SilkStitchFace),
									  scene->stitch_faces,
									  &r->stitch_face_buffer,
									  &r->stitch_face_srv) &&
		   silk_create_structured_srv(r,
									  "stocking material chart buffer",
									  scene->stock_vertex_count,
									  (UINT)sizeof(SilkStockAttribute),
									  scene->stock_attributes,
									  &r->stock_attribute_buffer,
									  &r->stock_attribute_srv);
}


static int silk_base64_decode(const char *source, size_t source_size, uint8_t **data, size_t *data_size)
{
	static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	uint8_t table[256];
	uint8_t *output;
	size_t capacity, used = 0u, i;

	if (source == NULL || data == NULL || data_size == NULL || (source_size & 3u) != 0u)
		return 0;
	memset(table, 0xff, sizeof(table));
	for (i = 0u; i < sizeof(alphabet) - 1u; i++)
		table[(uint8_t)alphabet[i]] = (uint8_t)i;
	capacity = (source_size / 4u) * 3u;
	output = (uint8_t *)malloc(capacity ? capacity : 1u);
	if (output == NULL)
		return 0;
	for (i = 0u; i < source_size; i += 4u)
	{
		uint8_t a = table[(uint8_t)source[i]], b = table[(uint8_t)source[i + 1u]], c = 0u, d = 0u;
		int last = i + 4u == source_size, pad_c = source[i + 2u] == '=', pad_d = source[i + 3u] == '=';
		if (a == 0xffu || b == 0xffu || (!pad_c && table[(uint8_t)source[i + 2u]] == 0xffu) ||
			(!pad_d && table[(uint8_t)source[i + 3u]] == 0xffu) || (pad_c && !pad_d) ||
			((pad_c || pad_d) && !last))
		{
			free(output);
			return 0;
		}
		if (!pad_c)
			c = table[(uint8_t)source[i + 2u]];
		if (!pad_d)
			d = table[(uint8_t)source[i + 3u]];
		output[used++] = (uint8_t)((a << 2u) | (b >> 4u));
		if (!pad_c)
			output[used++] = (uint8_t)((b << 4u) | (c >> 2u));
		if (!pad_d)
			output[used++] = (uint8_t)((c << 6u) | d);
	}
	*data = output;
	*data_size = used;
	return 1;
}

static int silk_create_wic_texture(SilkRenderer *r,
								   IWICImagingFactory *factory,
								   const char *name,
								   const char *base64,
								   size_t base64_size,
								   ID3D11Texture2D **texture,
								   ID3D11ShaderResourceView **srv)
{
	IWICStream *stream = NULL;
	IWICBitmapDecoder *decoder = NULL;
	IWICBitmapFrameDecode *frame = NULL;
	IWICFormatConverter *converter = NULL;
	uint8_t *encoded = NULL, *pixels = NULL;
	size_t encoded_size = 0u;
	UINT width = 0u, height = 0u, support = 0u;
	uint64_t bytes;
	D3D11_TEXTURE2D_DESC desc;
	D3D11_SUBRESOURCE_DATA initial;
	HRESULT hr;
	int success = 0;

	if (r == NULL || r->device == NULL || r->context == NULL || factory == NULL || texture == NULL || srv == NULL)
	{
		silk_log_invalid(name);
		return 0;
	}
	*texture = NULL;
	*srv = NULL;
	if (!silk_base64_decode(base64, base64_size, &encoded, &encoded_size) || encoded_size > UINT_MAX)
		goto done;
	hr = IWICImagingFactory_CreateStream(factory, &stream);
	if (!silk_hresult_ok("create WIC memory stream", hr))
		goto done;
	hr = IWICStream_InitializeFromMemory(stream, encoded, (DWORD)encoded_size);
	if (!silk_hresult_ok("initialize WIC memory stream", hr))
		goto done;
	hr = IWICImagingFactory_CreateDecoderFromStream(
		factory, (IStream *)stream, NULL, WICDecodeMetadataCacheOnLoad, &decoder);
	if (!silk_hresult_ok("decode embedded image", hr))
		goto done;
	hr = IWICBitmapDecoder_GetFrame(decoder, 0u, &frame);
	if (!silk_hresult_ok("read embedded image frame", hr))
		goto done;
	hr = IWICImagingFactory_CreateFormatConverter(factory, &converter);
	if (!silk_hresult_ok("create WIC format converter", hr))
		goto done;
	hr = IWICFormatConverter_Initialize(converter,
										(IWICBitmapSource *)frame,
										&GUID_WICPixelFormat32bppRGBA,
										WICBitmapDitherTypeNone,
										NULL,
										0.0,
										WICBitmapPaletteTypeCustom);
	if (!silk_hresult_ok("convert embedded image to RGBA8", hr))
		goto done;
	hr = IWICBitmapSource_GetSize((IWICBitmapSource *)converter, &width, &height);
	if (!silk_hresult_ok("get embedded image dimensions", hr))
		goto done;
	bytes = (uint64_t)width * height * 4u;
	if (width == 0u || height == 0u || (uint64_t)width * 4u > UINT_MAX || bytes > UINT_MAX)
		goto done;
	pixels = (uint8_t *)malloc((size_t)bytes);
	if (pixels == NULL)
		goto done;
	hr = IWICBitmapSource_CopyPixels((IWICBitmapSource *)converter, NULL, width * 4u, (UINT)bytes, pixels);
	if (!silk_hresult_ok("copy embedded image pixels", hr))
		goto done;
	{
		const size_t row_bytes = (size_t)width * 4u;
		uint8_t *flipped = (uint8_t *)malloc((size_t)bytes);
		UINT row;
		if (flipped == NULL)
			goto done;
		for (row = 0u; row < height; row++)
			memcpy(flipped + (size_t)row * row_bytes,
				   pixels + (size_t)(height - 1u - row) * row_bytes,
				   row_bytes);
		free(pixels);
		pixels = flipped;
	}
	hr = ID3D11Device_CheckFormatSupport(r->device, DXGI_FORMAT_R8G8B8A8_UNORM, &support);
	if (!silk_hresult_ok("check embedded image format", hr))
		goto done;
	if ((support & (D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE)) !=
		(D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE))
		goto done;

	memset(&desc, 0, sizeof(desc));
	memset(&initial, 0, sizeof(initial));
	desc.Width = width;
	desc.Height = height;
	desc.ArraySize = 1u;
	desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	desc.SampleDesc.Count = 1u;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	if ((support & D3D11_FORMAT_SUPPORT_MIP_AUTOGEN) && (support & D3D11_FORMAT_SUPPORT_RENDER_TARGET))
	{
		desc.MipLevels = 0u;
		desc.BindFlags |= D3D11_BIND_RENDER_TARGET;
		desc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
	}
	else
	{
		desc.MipLevels = 1u;
		OutputDebugStringA("Silk WIC: mip autogeneration unavailable; using base level.\n");
	}
	initial.pSysMem = pixels;
	initial.SysMemPitch = width * 4u;
	hr = ID3D11Device_CreateTexture2D(r->device, &desc, &initial, texture);
	if (!silk_hresult_ok(name, hr))
		goto done;
	hr = ID3D11Device_CreateShaderResourceView(r->device, (ID3D11Resource *)*texture, NULL, srv);
	if (!silk_hresult_ok("create embedded image SRV", hr))
		goto done;
	if (desc.MiscFlags & D3D11_RESOURCE_MISC_GENERATE_MIPS)
		ID3D11DeviceContext_GenerateMips(r->context, *srv);
	success = 1;

done:
	if (!success)
	{
		SAFE_RELEASE(*srv);
		SAFE_RELEASE(*texture);
		OutputDebugStringA("Silk WIC: embedded image loading failed.\n");
	}
	free(encoded);
	free(pixels);
	SAFE_RELEASE(converter);
	SAFE_RELEASE(frame);
	SAFE_RELEASE(decoder);
	SAFE_RELEASE(stream);
	return success;
}

static int silk_create_skin_textures(SilkRenderer *r)
{
	IWICImagingFactory *factory = NULL;
	HRESULT hr;
	int result;

	hr = CoCreateInstance(
		&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&factory);
	if (!silk_hresult_ok("create WIC imaging factory", hr))
		return 0;
	result = silk_create_wic_texture(r,
									 factory,
									 "skin dermis",
									 SILK_RESOURCE_SKIN_DERMIS,
									 SILK_RESOURCE_SKIN_DERMIS_SIZE,
									 &r->skin_dermis_texture,
									 &r->skin_dermis_srv) &&
			 silk_create_wic_texture(r,
									 factory,
									 "skin grain",
									 SILK_RESOURCE_SKIN_GRAIN,
									 SILK_RESOURCE_SKIN_GRAIN_SIZE,
									 &r->skin_grain_texture,
									 &r->skin_grain_srv) &&
			 silk_create_wic_texture(r,
									 factory,
									 "skin photo",
									 SILK_RESOURCE_SKIN_PHOTO,
									 SILK_RESOURCE_SKIN_PHOTO_SIZE,
									 &r->skin_photo_texture,
									 &r->skin_photo_srv);
	SAFE_RELEASE(factory);
	return result;
}

static int silk_create_wool_texture(SilkRenderer *r)
{
	D3D11_TEXTURE2D_DESC texture_desc;
	D3D11_SAMPLER_DESC sampler_desc;
	UINT format_support = 0u;
	uint8_t *pixels;
	HRESULT hr;

	if (r == NULL || r->device == NULL || r->context == NULL)
	{
		silk_log_invalid("wool texture");
		return 0;
	}
	pixels = silk_wool_generate();
	if (pixels == NULL)
	{
		OutputDebugStringA("Silk D3D11: wool texture generation failed.\n");
		return 0;
	}

	hr = ID3D11Device_CheckFormatSupport(r->device, DXGI_FORMAT_R8G8B8A8_UNORM, &format_support);
	if (!silk_hresult_ok("check wool texture format support", hr))
	{
		free(pixels);
		return 0;
	}
	if ((format_support & (D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE)) !=
		(D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE))
	{
		OutputDebugStringA("Silk D3D11: R8G8B8A8_UNORM cannot be used as a sampled 2D texture.\n");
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
		OutputDebugStringA("Silk D3D11: wool texture mip autogeneration unsupported; using one mip level.\n");
	}

	hr = ID3D11Device_CreateTexture2D(r->device, &texture_desc, NULL, &r->wool_texture);
	if (!silk_hresult_ok("create wool texture", hr))
	{
		free(pixels);
		return 0;
	}
	if (!silk_hresult_ok(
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
	return silk_hresult_ok("create fabric sampler",
						   ID3D11Device_CreateSamplerState(r->device, &sampler_desc, &r->fabric_sampler));
}

static int silk_create_targets(SilkRenderer *r)
{
	ID3D11Texture2D *back = NULL;
	D3D11_TEXTURE2D_DESC depth_desc;
	D3D11_DEPTH_STENCIL_VIEW_DESC dsv_desc;
	HRESULT hr;

	if (r == NULL || r->device == NULL || r->swap_chain == NULL || r->context == NULL || r->width == 0u ||
		r->height == 0u)
	{
		silk_log_invalid("render targets");
		return 0;
	}
	hr = IDXGISwapChain_GetBuffer(r->swap_chain, 0u, &IID_ID3D11Texture2D, (void **)&back);
	if (!silk_hresult_ok("get swap-chain back buffer", hr))
		return 0;
	hr = ID3D11Device_CreateRenderTargetView(r->device, (ID3D11Resource *)back, NULL, &r->rtv);
	ID3D11Texture2D_Release(back);
	if (!silk_hresult_ok("create back-buffer render target view", hr))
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
	if (!silk_hresult_ok("create depth texture",
						 ID3D11Device_CreateTexture2D(r->device, &depth_desc, NULL, &r->depth_texture)))
		return 0;

	memset(&dsv_desc, 0, sizeof(dsv_desc));
	dsv_desc.Format = depth_desc.Format;
	dsv_desc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	if (!silk_hresult_ok(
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

static int silk_create_states(SilkRenderer *r)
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
	if (!silk_hresult_ok("create stocking blend state",
						 ID3D11Device_CreateBlendState(r->device, &blend, &r->stock_blend)))
		return 0;

	memset(&depth, 0, sizeof(depth));
	depth.DepthEnable = TRUE;
	depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	depth.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	if (!silk_hresult_ok("create stocking depth state",
						 ID3D11Device_CreateDepthStencilState(r->device, &depth, &r->stock_depth)))
		return 0;

	memset(&raster, 0, sizeof(raster));
	raster.FillMode = D3D11_FILL_SOLID;
	raster.CullMode = D3D11_CULL_NONE;
	raster.DepthClipEnable = TRUE;
	return silk_hresult_ok("create rasterizer state",
						   ID3D11Device_CreateRasterizerState(r->device, &raster, &r->rasterizer));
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
	UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;

	if (r == NULL || scene == NULL || window == NULL)
		return 0;
	ZeroMemory(r, sizeof(*r));
	r->window = window;
	r->yaw = 0.0f;
	r->pitch = 0.01f;
	r->distance = SILK_CAMERA_BASE_DISTANCE;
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
		silk_hresult_ok("create Direct3D 11.1 hardware device and swap chain", hr);
		if (SUCCEEDED(hr))
			OutputDebugStringA("Silk D3D11: required feature level 11_1 was not obtained.\n");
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
	if (!silk_create_shader_blob(L"shader\\solid.hlsl", "VSMain", "vs_5_0", &solid_vs_blob) ||
		!silk_create_shader_blob(L"shader\\solid.hlsl", "PSMain", "ps_5_0", &blob))
		goto fail;
	failure_stage = "solid shader objects";
	if (!silk_hresult_ok(
			"create solid vertex shader",
			ID3D11Device_CreateVertexShader(
				r->device, silk_blob_pointer(solid_vs_blob), silk_blob_size(solid_vs_blob), NULL, &r->solid_vs)))
		goto fail;
	if (!silk_hresult_ok("create solid pixel shader",
						 ID3D11Device_CreatePixelShader(
							 r->device, silk_blob_pointer(blob), silk_blob_size(blob), NULL, &r->solid_ps)))
		goto fail;
	silk_blob_release(blob);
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
	if (!silk_hresult_ok("create solid input layout",
						 ID3D11Device_CreateInputLayout(r->device,
														solid_elements,
														4u,
														silk_blob_pointer(solid_vs_blob),
														silk_blob_size(solid_vs_blob),
														&r->solid_layout)))
		goto fail;
	silk_blob_release(solid_vs_blob);
	solid_vs_blob = NULL;

	failure_stage = "stocking HLSL compilation";
	if (!silk_create_shader_blob(L"shader\\stocking.hlsl", "VSMain", "vs_5_0", &stock_vs_blob) ||
		!silk_create_shader_blob(L"shader\\stocking.hlsl", "PSMain", "ps_5_0", &blob))
		goto fail;
	failure_stage = "stocking shader objects";
	if (!silk_hresult_ok(
			"create stocking vertex shader",
			ID3D11Device_CreateVertexShader(
				r->device, silk_blob_pointer(stock_vs_blob), silk_blob_size(stock_vs_blob), NULL, &r->stock_vs)))
		goto fail;
	if (!silk_hresult_ok("create stocking pixel shader",
						 ID3D11Device_CreatePixelShader(
							 r->device, silk_blob_pointer(blob), silk_blob_size(blob), NULL, &r->stock_ps)))
		goto fail;
	silk_blob_release(blob);
	blob = NULL;

	memset(&stock_element, 0, sizeof(stock_element));
	stock_element.SemanticName = "TEXCOORD";
	stock_element.Format = DXGI_FORMAT_R32G32_FLOAT;
	stock_element.InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
	failure_stage = "stocking input layout";
	if (!silk_hresult_ok("create stocking input layout",
						 ID3D11Device_CreateInputLayout(r->device,
														&stock_element,
														1u,
														silk_blob_pointer(stock_vs_blob),
														silk_blob_size(stock_vs_blob),
														&r->stock_layout)))
		goto fail;
	silk_blob_release(stock_vs_blob);
	stock_vs_blob = NULL;

	failure_stage = "skirt HLSL compilation";
	if (!silk_create_shader_blob(L"shader\\skirt.hlsl", "SkirtVSMain", "vs_5_0", &skirt_vs_blob) ||
		!silk_create_shader_blob(L"shader\\skirt.hlsl", "SkirtPSMain", "ps_5_0", &blob))
		goto fail;
	failure_stage = "skirt shader objects";
	if (!silk_hresult_ok(
			"create skirt vertex shader",
			ID3D11Device_CreateVertexShader(
				r->device, silk_blob_pointer(skirt_vs_blob), silk_blob_size(skirt_vs_blob), NULL, &r->skirt_vs)))
		goto fail;
	if (!silk_hresult_ok("create skirt pixel shader",
						 ID3D11Device_CreatePixelShader(
							 r->device, silk_blob_pointer(blob), silk_blob_size(blob), NULL, &r->skirt_ps)))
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
	if (!silk_hresult_ok("create skirt input layout",
						 ID3D11Device_CreateInputLayout(r->device,
														skirt_elements,
														3u,
														silk_blob_pointer(skirt_vs_blob),
														silk_blob_size(skirt_vs_blob),
														&r->skirt_layout)))
		goto fail;
	silk_blob_release(skirt_vs_blob);
	skirt_vs_blob = NULL;
	silk_blob_release(blob);
	blob = NULL;

	failure_stage = "skirt pile HLSL compilation";
	if (!silk_create_shader_blob(L"shader\\skirt.hlsl", "PileVSMain", "vs_5_0", &pile_vs_blob) ||
		!silk_create_shader_blob(L"shader\\skirt.hlsl", "PilePSMain", "ps_5_0", &blob))
		goto fail;
	failure_stage = "skirt pile shader objects";
	if (!silk_hresult_ok(
			"create skirt pile vertex shader",
			ID3D11Device_CreateVertexShader(
				r->device, silk_blob_pointer(pile_vs_blob), silk_blob_size(pile_vs_blob), NULL, &r->skirt_pile_vs)))
		goto fail;
	if (!silk_hresult_ok("create skirt pile pixel shader",
						 ID3D11Device_CreatePixelShader(
							 r->device, silk_blob_pointer(blob), silk_blob_size(blob), NULL, &r->skirt_pile_ps)))
		goto fail;
	silk_blob_release(pile_vs_blob);
	pile_vs_blob = NULL;
	silk_blob_release(blob);
	blob = NULL;

	failure_stage = "hem pixel shader compilation";
	if (!silk_create_shader_blob(L"shader\\skirt.hlsl", "HemPSMain", "ps_5_0", &blob))
		goto fail;
	failure_stage = "hem pixel shader object";
	hr = ID3D11Device_CreatePixelShader(r->device, silk_blob_pointer(blob), silk_blob_size(blob), NULL, &r->hem_ps);
	silk_blob_release(blob);
	blob = NULL;
	if (!silk_hresult_ok("create hem pixel shader", hr))
		goto fail;

	failure_stage = "waistband pixel shader compilation";
	if (!silk_create_shader_blob(L"shader\\skirt.hlsl", "WaistbandPSMain", "ps_5_0", &blob))
		goto fail;
	failure_stage = "waistband pixel shader object";
	hr = ID3D11Device_CreatePixelShader(
		r->device, silk_blob_pointer(blob), silk_blob_size(blob), NULL, &r->waistband_ps);
	silk_blob_release(blob);
	blob = NULL;
	if (!silk_hresult_ok("create waistband pixel shader", hr))
		goto fail;

	failure_stage = "cloth compute shader compilation";
	if (!silk_create_shader_blob(L"shader\\cloth_cs.hlsl", "CSMain", "cs_5_0", &blob))
		goto fail;
	failure_stage = "cloth compute shader object";
	hr = ID3D11Device_CreateComputeShader(r->device, silk_blob_pointer(blob), silk_blob_size(blob), NULL, &r->cloth_cs);
	silk_blob_release(blob);
	blob = NULL;
	if (!silk_hresult_ok("create cloth compute shader", hr))
		goto fail;

	memset(&cb_desc, 0, sizeof(cb_desc));
	cb_desc.ByteWidth = (UINT)sizeof(SilkCameraCB);
	cb_desc.Usage = D3D11_USAGE_DEFAULT;
	cb_desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	failure_stage = "constant buffers";
	if ((sizeof(SilkCameraCB) & 15u) != 0u || (sizeof(SilkClothCB) & 15u) != 0u)
	{
		OutputDebugStringA("Silk D3D11: constant-buffer structure size is not 16-byte aligned.\n");
		goto fail;
	}
	if (!silk_hresult_ok("create camera constant buffer",
						 ID3D11Device_CreateBuffer(r->device, &cb_desc, NULL, &r->camera_cb)))
		goto fail;
	cb_desc.ByteWidth = (UINT)sizeof(SilkClothCB);
	if (!silk_hresult_ok("create cloth constant buffer",
						 ID3D11Device_CreateBuffer(r->device, &cb_desc, NULL, &r->cloth_cb)))
		goto fail;

	failure_stage = "body mesh buffers";
	if (!silk_create_mesh_buffers(r, "body mesh", &scene->body, &r->body_vb, &r->body_ib))
		goto fail;
	failure_stage = "skirt mesh buffers";
	if (!silk_create_dynamic_mesh_buffers(r, "skirt mesh", &scene->skirt, &r->skirt_vb, &r->skirt_ib))
		goto fail;
	failure_stage = "hem mesh buffers";
	if (!silk_create_dynamic_mesh_buffers(r, "hem mesh", &scene->hem_facing, &r->hem_vb, &r->hem_ib))
		goto fail;
	failure_stage = "waistband mesh buffers";
	if (!silk_create_dynamic_mesh_buffers(r, "waistband mesh", &scene->waistband, &r->waistband_vb, &r->waistband_ib))
		goto fail;
	r->body_index_count = scene->body.index_count;
	r->skirt_index_count = scene->skirt.index_count;
	r->hem_index_count = scene->hem_facing.index_count;
	r->waistband_index_count = scene->waistband.index_count;

	failure_stage = "stocking static buffers";
	if (!silk_create_buffer(r,
							"stocking UV vertex buffer",
							scene->stock_vertex_count * 2u * (UINT)sizeof(float),
							D3D11_BIND_VERTEX_BUFFER,
							D3D11_USAGE_IMMUTABLE,
							0u,
							scene->stock_uv,
							&r->stock_uv_vb))
		goto fail;
	if (!silk_create_buffer(r,
							"stocking index buffer",
							scene->stock_index_count * (UINT)sizeof(uint32_t),
							D3D11_BIND_INDEX_BUFFER,
							D3D11_USAGE_IMMUTABLE,
							0u,
							scene->stock_indices,
							&r->stock_ib))
		goto fail;
	failure_stage = "stocking particle buffers";
	if (!silk_create_particle_buffers(r, scene))
		goto fail;
	failure_stage = "shared stocking stitch buffers";
	if (!silk_create_stitch_buffers(r, scene))
		goto fail;
	failure_stage = "D3D11 render states";
	if (!silk_create_states(r))
		goto fail;
	r->stock_index_count = scene->stock_index_count;

	failure_stage = "COM initialization for embedded skin maps";
	hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
	if (SUCCEEDED(hr))
		r->com_initialized = 1;
	else if (hr != RPC_E_CHANGED_MODE)
	{
		silk_hresult_ok("initialize COM for embedded skin maps", hr);
		goto fail;
	}
	failure_stage = "wool texture and sampler";
	if (!silk_create_wool_texture(r))
		goto fail;
	failure_stage = "embedded skin maps";
	if (!silk_create_skin_textures(r))
		goto fail;
	failure_stage = "swap-chain and depth targets";
	if (!silk_create_targets(r))
		goto fail;

	r->initialized = 1;
	{
		char diagnostic[192];
		snprintf(diagnostic,
				 sizeof(diagnostic),
				 "Silk D3D11.1: FL=11_1, commandLists=%d, concurrentCreates=%d, particles=%u\n",
				 r->driver_command_lists,
				 r->driver_concurrent_creates,
				 scene->stock_vertex_count);
		OutputDebugStringA(diagnostic);
	}
	return 1;

fail:
	snprintf(diagnostic, sizeof(diagnostic), "Silk D3D11: renderer initialization failed at %s.\n", failure_stage);
	OutputDebugStringA(diagnostic);
	if (blob != NULL)
		silk_blob_release(blob);
	if (solid_vs_blob != NULL)
		silk_blob_release(solid_vs_blob);
	if (stock_vs_blob != NULL)
		silk_blob_release(stock_vs_blob);
	if (skirt_vs_blob != NULL)
		silk_blob_release(skirt_vs_blob);
	if (pile_vs_blob != NULL)
		silk_blob_release(pile_vs_blob);
	{
		wchar_t message[512];
		swprintf(message,
				 sizeof(message) / sizeof(message[0]),
				 L"初始化在階段「%hs」失敗。\n請查看 DebugView 中的 API 與 HRESULT 訊息。",
				 failure_stage);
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
	SAFE_RELEASE(r->rtv);
	SAFE_RELEASE(r->dsv);
	SAFE_RELEASE(r->depth_texture);

	if (SUCCEEDED(IDXGISwapChain_ResizeBuffers(r->swap_chain, 0u, width, height, DXGI_FORMAT_UNKNOWN, 0u)))
	{
		r->width = width;
		r->height = height;
		if (!silk_create_targets(r))
			OutputDebugStringA("Silk: resize target creation failed.\n");
	}
}

static void silk_dispatch_cloth(SilkRenderer *r,
								SilkSceneData *scene,
								float dt,
								float elapsed,
								uint32_t drag_index,
								SilkVec3 drag_origin,
								SilkVec3 drag_point,
								int drag_enabled)
{
	SilkClothCB cb;
	ID3D11ShaderResourceView *src;
	ID3D11UnorderedAccessView *dst;
	ID3D11Buffer *cbuffer = r->cloth_cb;
	ID3D11UnorderedAccessView *null_uav = NULL;
	unsigned substep;

	ZeroMemory(&cb, sizeof(cb));
	cb.dt = dt * 0.5f;
	cb.time = elapsed;
	cb.wind_strength = 0.0f;
	cb.drag_strength = drag_enabled == 1 ? 70.0f : 110.0f;
	cb.particle_count = SILK_PARTICLE_COUNT;
	cb.grid_u = SILK_SOCK_U;
	cb.grid_v = SILK_SOCK_V;
	cb.grid_stride = SILK_GRID_VERTS;
	cb.drag_enabled = (uint32_t)drag_enabled;
	cb.drag_index = drag_index;
	cb.drag_x = drag_point.x;
	cb.drag_y = drag_point.y;
	cb.drag_z = drag_point.z;
	cb.stiffness = drag_enabled == 1 ? 760.0f : 245.0f;
	cb.stitch_patch_enabled = scene->stitch_patch_active != 0;
	if (scene->stitch_weights_dirty)
	{
		ID3D11DeviceContext_UpdateSubresource(
			r->context, (ID3D11Resource *)r->stitch_node_buffer, 0u, NULL, scene->stitch_nodes, 0u, 0u);
		scene->stitch_weights_dirty = 0;
	}
	if (drag_enabled != 0 && scene != NULL && drag_index < scene->stock_vertex_count)
	{
		const SilkParticle *anchor = &scene->particles[drag_index];
		const uint32_t local = drag_index % SILK_GRID_VERTS;
		const uint32_t row = local / (SILK_SOCK_U + 1u);
		const uint32_t column = local - row * (SILK_SOCK_U + 1u);
		cb.drag_origin_x = drag_origin.x;
		cb.drag_origin_y = drag_origin.y;
		cb.drag_origin_z = drag_origin.z;
		if (drag_index < SILK_LEG_PARTICLE_COUNT)
		{
			const uint32_t chart_column = column == SILK_SOCK_U ? 0u : column;
			const uint32_t leg_base = (drag_index / SILK_GRID_VERTS) * SILK_GRID_VERTS;
			const uint32_t row_base = leg_base + row * (SILK_SOCK_U + 1u);
			const uint32_t left_column = chart_column == 0u ? SILK_SOCK_U - 1u : chart_column - 1u;
			const uint32_t right_column = chart_column == SILK_SOCK_U - 1u ? 0u : chart_column + 1u;
			const SilkParticle *left = &scene->particles[row_base + left_column];
			const SilkParticle *right = &scene->particles[row_base + right_column];
			const float dx = right->rest[0] - left->rest[0];
			const float dy = right->rest[1] - left->rest[1];
			const float dz = right->rest[2] - left->rest[2];
			cb.drag_u = (float)chart_column / (float)SILK_SOCK_U;
			cb.drag_v = (float)row / (float)SILK_SOCK_V;
			cb.drag_radius = sqrtf(dx * dx + dy * dy + dz * dz) * (float)SILK_SOCK_U / (4.0f * SILK_PI);
		}
	}

	ID3D11DeviceContext_CSSetShader(r->context, r->cloth_cs, NULL, 0u);
	ID3D11DeviceContext_CSSetConstantBuffers(r->context, 0u, 1u, &cbuffer);

	for (substep = 0u; substep < 2u; ++substep)
	{
		UINT initial_count = 0u;
		ID3D11ShaderResourceView *srvs[5];
		ID3D11ShaderResourceView *null_srvs[5] = {NULL, NULL, NULL, NULL, NULL};
		src = r->particle_srv[r->current_particle_buffer];
		srvs[0] = src;
		srvs[1] = r->stitch_node_srv;
		srvs[2] = r->stitch_particle_node_srv;
		srvs[3] = r->stitch_adjacency_srv;
		srvs[4] = r->stitch_face_srv;
		dst = r->particle_uav[1u - r->current_particle_buffer];
		ID3D11DeviceContext_UpdateSubresource(r->context, (ID3D11Resource *)r->cloth_cb, 0u, NULL, &cb, 0u, 0u);
		ID3D11DeviceContext_CSSetShaderResources(r->context, 0u, 5u, srvs);
		ID3D11DeviceContext_CSSetUnorderedAccessViews(r->context, 0u, 1u, &dst, &initial_count);
		ID3D11DeviceContext_Dispatch(r->context, (SILK_PARTICLE_COUNT + 63u) / 64u, 1u, 1u);
		ID3D11DeviceContext_CSSetShaderResources(r->context, 0u, 5u, null_srvs);
		ID3D11DeviceContext_CSSetUnorderedAccessViews(r->context, 0u, 1u, &null_uav, NULL);
		r->current_particle_buffer = 1u - r->current_particle_buffer;
	}
	ID3D11DeviceContext_CSSetShader(r->context, NULL, NULL, 0u);
}

static void silk_draw_textile(SilkRenderer *r,
							  ID3D11Buffer *vb,
							  ID3D11Buffer *ib,
							  uint32_t index_count,
							  ID3D11VertexShader *vertex_shader,
							  ID3D11PixelShader *pixel_shader,
							  const float tint[4],
							  int transparent)
{
	UINT stride = (UINT)sizeof(SilkVertex), offset = 0u;
	SilkCameraCB cb;
	ID3D11ShaderResourceView *wool = r->wool_srv;
	ID3D11ShaderResourceView *null_srv = NULL;
	ID3D11SamplerState *sampler = r->fabric_sampler;
	ID3D11SamplerState *null_sampler = NULL;

	silk_update_camera(r, &cb, tint);
	ID3D11DeviceContext_UpdateSubresource(r->context, (ID3D11Resource *)r->camera_cb, 0u, NULL, &cb, 0u, 0u);
	ID3D11DeviceContext_IASetInputLayout(r->context, r->skirt_layout);
	ID3D11DeviceContext_IASetVertexBuffers(r->context, 0u, 1u, &vb, &stride, &offset);
	ID3D11DeviceContext_IASetIndexBuffer(r->context, ib, DXGI_FORMAT_R32_UINT, 0u);
	ID3D11DeviceContext_VSSetShader(r->context, vertex_shader, NULL, 0u);
	ID3D11DeviceContext_PSSetShader(r->context, pixel_shader, NULL, 0u);
	ID3D11DeviceContext_VSSetConstantBuffers(r->context, 0u, 1u, &r->camera_cb);
	ID3D11DeviceContext_PSSetConstantBuffers(r->context, 0u, 1u, &r->camera_cb);
	ID3D11DeviceContext_PSSetShaderResources(r->context, 0u, 1u, &wool);
	ID3D11DeviceContext_PSSetSamplers(r->context, 0u, 1u, &sampler);
	ID3D11DeviceContext_OMSetBlendState(r->context, transparent ? r->stock_blend : NULL, NULL, 0xffffffffu);
	ID3D11DeviceContext_OMSetDepthStencilState(r->context, transparent ? r->stock_depth : NULL, 0u);
	ID3D11DeviceContext_DrawIndexed(r->context, index_count, 0u, 0);

	ID3D11DeviceContext_PSSetShaderResources(r->context, 0u, 1u, &null_srv);
	ID3D11DeviceContext_PSSetSamplers(r->context, 0u, 1u, &null_sampler);
	ID3D11DeviceContext_OMSetBlendState(r->context, NULL, NULL, 0xffffffffu);
	ID3D11DeviceContext_OMSetDepthStencilState(r->context, NULL, 0u);
}

static void silk_draw_skirt(SilkRenderer *r, const float tint[4])
{
	silk_draw_textile(r, r->skirt_vb, r->skirt_ib, r->skirt_index_count, r->skirt_vs, r->skirt_ps, tint, 0);
	silk_draw_textile(r, r->skirt_vb, r->skirt_ib, r->skirt_index_count, r->skirt_pile_vs, r->skirt_pile_ps, tint, 1);
}

static void silk_draw_hem(SilkRenderer *r, const float tint[4])
{
	silk_draw_textile(r, r->hem_vb, r->hem_ib, r->hem_index_count, r->skirt_vs, r->hem_ps, tint, 0);
}

static void silk_draw_waistband(SilkRenderer *r, const float tint[4])
{
	silk_draw_textile(
		r, r->waistband_vb, r->waistband_ib, r->waistband_index_count, r->skirt_vs, r->waistband_ps, tint, 0);
}

static void
silk_draw_solid(SilkRenderer *r, ID3D11Buffer *vb, ID3D11Buffer *ib, uint32_t index_count, const float tint[4])
{
	UINT stride = (UINT)sizeof(SilkVertex), offset = 0u;
	SilkCameraCB cb;
	ID3D11ShaderResourceView *skin_srvs[3] = {
		r->skin_dermis_srv, r->skin_grain_srv, r->skin_photo_srv};
	ID3D11ShaderResourceView *null_srvs[3] = {NULL, NULL, NULL};
	ID3D11SamplerState *sampler = r->fabric_sampler;
	ID3D11SamplerState *null_sampler = NULL;
	silk_update_camera(r, &cb, tint);
	ID3D11DeviceContext_UpdateSubresource(r->context, (ID3D11Resource *)r->camera_cb, 0u, NULL, &cb, 0u, 0u);
	ID3D11DeviceContext_IASetInputLayout(r->context, r->solid_layout);
	ID3D11DeviceContext_IASetVertexBuffers(r->context, 0u, 1u, &vb, &stride, &offset);
	ID3D11DeviceContext_IASetIndexBuffer(r->context, ib, DXGI_FORMAT_R32_UINT, 0u);
	ID3D11DeviceContext_VSSetShader(r->context, r->solid_vs, NULL, 0u);
	ID3D11DeviceContext_PSSetShader(r->context, r->solid_ps, NULL, 0u);
	ID3D11DeviceContext_VSSetConstantBuffers(r->context, 0u, 1u, &r->camera_cb);
	ID3D11DeviceContext_PSSetConstantBuffers(r->context, 0u, 1u, &r->camera_cb);
	ID3D11DeviceContext_PSSetShaderResources(r->context, 1u, 3u, skin_srvs);
	ID3D11DeviceContext_PSSetSamplers(r->context, 1u, 1u, &sampler);
	ID3D11DeviceContext_OMSetBlendState(r->context, NULL, NULL, 0xffffffffu);
	ID3D11DeviceContext_OMSetDepthStencilState(r->context, NULL, 0u);
	ID3D11DeviceContext_DrawIndexed(r->context, index_count, 0u, 0);
	ID3D11DeviceContext_PSSetShaderResources(r->context, 1u, 3u, null_srvs);
	ID3D11DeviceContext_PSSetSamplers(r->context, 1u, 1u, &null_sampler);
}

void silk_renderer_draw(SilkRenderer *r,
						SilkSceneData *scene,
						float dt,
						float elapsed,
						uint32_t drag_index,
						SilkVec3 drag_origin,
						SilkVec3 drag_point,
						int drag_enabled)
{
	const float body_tint[4] = {0.64f, 0.43f, 0.36f, 1.0f};
	const float skirt_tint[4] = {0.163f, 0.170f, 0.189f, 1.0f};
	const float hosiery_tint[4] = {0.010f, 0.009f, 0.013f, 0.69f};
	const float clear[4] = {0.105f, 0.165f, 0.185f, 1.0f};
	SilkCameraCB cb;
	UINT stride, offset = 0u;
	ID3D11ShaderResourceView *particles;

	if (r == NULL || !r->initialized || scene == NULL || r->width == 0u || r->height == 0u)
		return;

	dt = dt < 0.0f ? 0.0f : (dt > 1.0f / 30.0f ? 1.0f / 30.0f : dt);
	if (drag_enabled != 0 || !r->cloth_is_rest)
	{
		silk_dispatch_cloth(r, scene, dt, elapsed, drag_index, drag_origin, drag_point, drag_enabled);
		r->cloth_is_rest = drag_enabled == 0;
	}

	ID3D11DeviceContext_OMSetRenderTargets(r->context, 1u, &r->rtv, r->dsv);
	ID3D11DeviceContext_ClearRenderTargetView(r->context, r->rtv, clear);
	ID3D11DeviceContext_ClearDepthStencilView(r->context, r->dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0u);
	ID3D11DeviceContext_RSSetState(r->context, r->rasterizer);
	ID3D11DeviceContext_IASetPrimitiveTopology(r->context, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	if (silk_skirt_take_dirty(scene))
	{
		if (!silk_upload_dynamic_mesh(r->context, r->skirt_vb, &scene->skirt) ||
			!silk_upload_dynamic_mesh(r->context, r->hem_vb, &scene->hem_facing) ||
			!silk_upload_dynamic_mesh(r->context, r->waistband_vb, &scene->waistband))
			OutputDebugStringA("Silk: dynamic skirt vertex upload failed.\n");
	}
	silk_draw_solid(r, r->body_vb, r->body_ib, r->body_index_count, body_tint);
	silk_draw_skirt(r, skirt_tint);
	silk_draw_hem(r, (const float[4]){0.147f, 0.155f, 0.181f, 1.0f});
	silk_draw_waistband(r, (const float[4]){0.139f, 0.145f, 0.162f, 1.0f});

	silk_update_camera(r, &cb, hosiery_tint);
	ID3D11DeviceContext_UpdateSubresource(r->context, (ID3D11Resource *)r->camera_cb, 0u, NULL, &cb, 0u, 0u);
	stride = 2u * (UINT)sizeof(float);
	ID3D11DeviceContext_IASetInputLayout(r->context, r->stock_layout);
	ID3D11DeviceContext_IASetVertexBuffers(r->context, 0u, 1u, &r->stock_uv_vb, &stride, &offset);
	ID3D11DeviceContext_IASetIndexBuffer(r->context, r->stock_ib, DXGI_FORMAT_R32_UINT, 0u);
	ID3D11DeviceContext_VSSetShader(r->context, r->stock_vs, NULL, 0u);
	ID3D11DeviceContext_PSSetShader(r->context, r->stock_ps, NULL, 0u);
	ID3D11DeviceContext_VSSetConstantBuffers(r->context, 0u, 1u, &r->camera_cb);
	ID3D11DeviceContext_PSSetConstantBuffers(r->context, 0u, 1u, &r->camera_cb);
	particles = r->particle_srv[r->current_particle_buffer];
	{
		ID3D11ShaderResourceView *stock_srvs[5] = {
			particles, r->stitch_particle_node_srv, r->stitch_node_srv, r->stitch_face_srv, r->stock_attribute_srv};
		ID3D11DeviceContext_VSSetShaderResources(r->context, 0u, 5u, stock_srvs);
	}
	ID3D11DeviceContext_OMSetBlendState(r->context, r->stock_blend, NULL, 0xffffffffu);
	ID3D11DeviceContext_OMSetDepthStencilState(r->context, r->stock_depth, 0u);
	ID3D11DeviceContext_DrawIndexed(r->context, r->stock_index_count, 0u, 0);
	{
		ID3D11ShaderResourceView *null_srvs[5] = {NULL, NULL, NULL, NULL, NULL};
		ID3D11DeviceContext_VSSetShaderResources(r->context, 0u, 5u, null_srvs);
	}
	IDXGISwapChain_Present(r->swap_chain, 0u, 0u);
}

static int silk_ray_triangle(SilkVec3 origin,
							 SilkVec3 direction,
							 SilkVec3 a,
							 SilkVec3 b,
							 SilkVec3 c,
							 float *distance,
							 float *bary_u,
							 float *bary_v)
{
	SilkVec3 edge1 = silk_sub3(b, a), edge2 = silk_sub3(c, a);
	SilkVec3 pvec = silk_cross3(direction, edge2), tvec, qvec;
	float determinant = silk_dot3(edge1, pvec), inverse, u, v, t;
	if (fabsf(determinant) < 1.0e-8f)
		return 0;
	inverse = 1.0f / determinant;
	tvec = silk_sub3(origin, a);
	u = silk_dot3(tvec, pvec) * inverse;
	if (u < 0.0f || u > 1.0f)
		return 0;
	qvec = silk_cross3(tvec, edge1);
	v = silk_dot3(direction, qvec) * inverse;
	if (v < 0.0f || u + v > 1.0f)
		return 0;
	t = silk_dot3(edge2, qvec) * inverse;
	if (t <= 0.0f)
		return 0;
	*distance = t;
	*bary_u = u;
	*bary_v = v;
	return 1;
}

int silk_renderer_pick_surface(
	const SilkRenderer *r, const SilkSceneData *scene, int mouse_x, int mouse_y, SilkPickHit *hit)
{
	float cp, sp, sy, cy, aspect, ortho_height, ndc_x, ndc_y;
	SilkVec3 origin, forward, right, up, direction, hit_point;
	float best = 1.0e30f;
	uint32_t i;
	if (hit == NULL)
		return 0;
	memset(hit, 0, sizeof(*hit));
	hit->surface = SILK_PICK_NONE;
	if (r == NULL || scene == NULL || !r->initialized || r->width == 0u || r->height == 0u)
		return 0;
	cp = cosf(r->pitch);
	sp = sinf(r->pitch);
	sy = sinf(r->yaw);
	cy = cosf(r->yaw);
	aspect = (float)r->width / (float)r->height;
	ortho_height = silk_camera_height(r);
	ndc_x = 2.0f * (float)mouse_x / (float)r->width - 1.0f;
	ndc_y = 1.0f - 2.0f * (float)mouse_y / (float)r->height;
	origin = (SilkVec3){sy * SILK_CAMERA_BASE_DISTANCE * cp,
						silk_camera_target_y(r) + sp * SILK_CAMERA_BASE_DISTANCE,
						cy * SILK_CAMERA_BASE_DISTANCE * cp};
	forward = (SilkVec3){-sy * cp, -sp, -cy * cp};
	right = (SilkVec3){-cy, 0.0f, sy};
	up = silk_cross3(forward, right);
	{
		const float horizontal = ndc_x * aspect * ortho_height * .5f;
		const float vertical = ndc_y * ortho_height * .5f;
		origin.x += right.x * horizontal + up.x * vertical;
		origin.y += right.y * horizontal + up.y * vertical;
		origin.z += right.z * horizontal + up.z * vertical;
	}
	direction = forward;

	/* Opaque body surfaces block the interaction just as they do in the source scene. */
	for (i = 0u; i + 2u < scene->body.index_count; i += 3u)
	{
		uint32_t ia = scene->body.indices[i], ib = scene->body.indices[i + 1u], ic = scene->body.indices[i + 2u];
		SilkVec3 a, b, c;
		float distance, u, v;
		if (ia >= scene->body.vertex_count || ib >= scene->body.vertex_count || ic >= scene->body.vertex_count)
			continue;
		a = (SilkVec3){scene->body.vertices[ia].position[0],
					   scene->body.vertices[ia].position[1],
					   scene->body.vertices[ia].position[2]};
		b = (SilkVec3){scene->body.vertices[ib].position[0],
					   scene->body.vertices[ib].position[1],
					   scene->body.vertices[ib].position[2]};
		c = (SilkVec3){scene->body.vertices[ic].position[0],
					   scene->body.vertices[ic].position[1],
					   scene->body.vertices[ic].position[2]};
		if (silk_ray_triangle(origin, direction, a, b, c, &distance, &u, &v) && distance < best)
		{
			best = distance;
			hit->surface = SILK_PICK_BLOCKED;
			hit->triangle[0] = ia;
			hit->triangle[1] = ib;
			hit->triangle[2] = ic;
			hit->barycentric[0] = 1.0f - u - v;
			hit->barycentric[1] = u;
			hit->barycentric[2] = v;
			hit_point = (SilkVec3){origin.x + direction.x * distance,
								   origin.y + direction.y * distance,
								   origin.z + direction.z * distance};
		}
	}
	/* The folded return maps back to the driving triangle on the outer skirt. */
	for (i = 0u; i + 2u < scene->hem_facing.index_count; i += 3u)
	{
		uint32_t ha = scene->hem_facing.indices[i], hb = scene->hem_facing.indices[i + 1u],
				 hc = scene->hem_facing.indices[i + 2u];
		SilkVec3 a, b, c;
		float distance, u, v, w, uvx, uvy;
		float across, down, fx, fy;
		uint32_t col, row, stride = SILK_SKIRT_RENDER_U + 1u, oa, ob;
		if (ha >= scene->hem_facing.vertex_count || hb >= scene->hem_facing.vertex_count ||
			hc >= scene->hem_facing.vertex_count)
			continue;
		a = (SilkVec3){scene->hem_facing.vertices[ha].position[0],
					   scene->hem_facing.vertices[ha].position[1],
					   scene->hem_facing.vertices[ha].position[2]};
		b = (SilkVec3){scene->hem_facing.vertices[hb].position[0],
					   scene->hem_facing.vertices[hb].position[1],
					   scene->hem_facing.vertices[hb].position[2]};
		c = (SilkVec3){scene->hem_facing.vertices[hc].position[0],
					   scene->hem_facing.vertices[hc].position[1],
					   scene->hem_facing.vertices[hc].position[2]};
		if (!silk_ray_triangle(origin, direction, a, b, c, &distance, &u, &v) || distance >= best)
			continue;
		w = 1.0f - u - v;
		uvx = scene->hem_facing.vertices[ha].uv[0] * w + scene->hem_facing.vertices[hb].uv[0] * u +
			  scene->hem_facing.vertices[hc].uv[0] * v;
		uvy = scene->hem_facing.vertices[ha].uv[1] * w + scene->hem_facing.vertices[hb].uv[1] * u +
			  scene->hem_facing.vertices[hc].uv[1] * v;
		across = fminf(1.0f, fmaxf(0.0f, uvx)) * (float)SILK_SKIRT_RENDER_U;
		down = fminf(1.0f, fmaxf(0.0f, uvy)) * (float)SILK_SKIRT_RENDER_V;
		col = (uint32_t)fminf((float)(SILK_SKIRT_RENDER_U - 1u), floorf(across));
		row = (uint32_t)fminf((float)(SILK_SKIRT_RENDER_V - 1u), floorf(down));
		fx = across - (float)col;
		fy = down - (float)row;
		oa = row * stride + col;
		ob = oa + stride;
		if (fx >= fy)
		{
			hit->triangle[0] = oa;
			hit->triangle[1] = oa + 1u;
			hit->triangle[2] = ob + 1u;
			hit->barycentric[0] = 1.0f - fx;
			hit->barycentric[1] = fx - fy;
			hit->barycentric[2] = fy;
		}
		else
		{
			hit->triangle[0] = oa;
			hit->triangle[1] = ob + 1u;
			hit->triangle[2] = ob;
			hit->barycentric[0] = 1.0f - fy;
			hit->barycentric[1] = fx;
			hit->barycentric[2] = fy - fx;
		}
		hit->surface = SILK_PICK_SKIRT;
		hit_point = (SilkVec3){0.0f, 0.0f, 0.0f};
		for (row = 0u; row < 3u; ++row)
		{
			const SilkVertex *outer = &scene->skirt.vertices[hit->triangle[row]];
			float weight = hit->barycentric[row];
			hit_point.x += outer->position[0] * weight;
			hit_point.y += outer->position[1] * weight;
			hit_point.z += outer->position[2] * weight;
		}
		best = distance;
	}
	for (i = 0u; i + 2u < scene->skirt.index_count; i += 3u)
	{
		uint32_t ia = scene->skirt.indices[i], ib = scene->skirt.indices[i + 1u], ic = scene->skirt.indices[i + 2u];
		SilkVec3 a, b, c;
		float distance, u, v;
		if (ia >= scene->skirt.vertex_count || ib >= scene->skirt.vertex_count || ic >= scene->skirt.vertex_count)
			continue;
		a = (SilkVec3){scene->skirt.vertices[ia].position[0],
					   scene->skirt.vertices[ia].position[1],
					   scene->skirt.vertices[ia].position[2]};
		b = (SilkVec3){scene->skirt.vertices[ib].position[0],
					   scene->skirt.vertices[ib].position[1],
					   scene->skirt.vertices[ib].position[2]};
		c = (SilkVec3){scene->skirt.vertices[ic].position[0],
					   scene->skirt.vertices[ic].position[1],
					   scene->skirt.vertices[ic].position[2]};
		if (silk_ray_triangle(origin, direction, a, b, c, &distance, &u, &v) && distance < best)
		{
			best = distance;
			hit->surface = SILK_PICK_SKIRT;
			hit->triangle[0] = ia;
			hit->triangle[1] = ib;
			hit->triangle[2] = ic;
			hit->barycentric[0] = 1.0f - u - v;
			hit->barycentric[1] = u;
			hit->barycentric[2] = v;
			hit_point = (SilkVec3){origin.x + direction.x * distance,
								   origin.y + direction.y * distance,
								   origin.z + direction.z * distance};
		}
	}
	if (scene->particles != NULL && scene->stock_indices != NULL)
	{
		for (i = 0u; i + 2u < scene->stock_index_count; i += 3u)
		{
			uint32_t ia = scene->stock_indices[i], ib = scene->stock_indices[i + 1u], ic = scene->stock_indices[i + 2u];
			const SilkParticle *pa, *pb, *pc;
			SilkVec3 a, b, c;
			float distance, u, v, w;
			if (ia >= scene->stock_vertex_count || ib >= scene->stock_vertex_count || ic >= scene->stock_vertex_count)
				continue;
			pa = &scene->particles[ia];
			pb = &scene->particles[ib];
			pc = &scene->particles[ic];
			a = (SilkVec3){pa->rest[0], pa->rest[1], pa->rest[2]};
			b = (SilkVec3){pb->rest[0], pb->rest[1], pb->rest[2]};
			c = (SilkVec3){pc->rest[0], pc->rest[1], pc->rest[2]};
			if (silk_ray_triangle(origin, direction, a, b, c, &distance, &u, &v) && distance < best)
			{
				best = distance;
				hit->surface = SILK_PICK_STOCKING;
				hit->triangle[0] = ia;
				hit->triangle[1] = ib;
				hit->triangle[2] = ic;
				w = 1.0f - u - v;
				hit->barycentric[0] = w;
				hit->barycentric[1] = u;
				hit->barycentric[2] = v;
				hit->particle_index = w >= u && w >= v ? ia : (u >= v ? ib : ic);
				hit_point = (SilkVec3){origin.x + direction.x * distance,
									   origin.y + direction.y * distance,
									   origin.z + direction.z * distance};
			}
		}
	}
	if (hit->surface == SILK_PICK_NONE)
		return 0;
	hit->distance = best;
	hit->point = hit_point;
	return 1;
}

int silk_renderer_pick_particle(
	const SilkRenderer *r, const SilkSceneData *scene, int mouse_x, int mouse_y, uint32_t *particle_index)
{
	SilkPickHit hit;
	if (particle_index == NULL || !silk_renderer_pick_surface(r, scene, mouse_x, mouse_y, &hit) ||
		hit.surface != SILK_PICK_STOCKING)
		return 0;
	*particle_index = hit.particle_index;
	return 1;
}

SilkVec3 silk_renderer_skirt_drag_delta(const SilkRenderer *r, int dx, int dy)
{
	SilkVec3 result = {0.0f, 0.0f, 0.0f}, forward, right, up;
	float cp, sp, sy, cy, scale, move_x, move_y, distance, depth, clamp_scale;
	if (r == NULL || r->height == 0u)
		return result;
	cp = cosf(r->pitch);
	sp = sinf(r->pitch);
	sy = sinf(r->yaw);
	cy = cosf(r->yaw);
	forward = (SilkVec3){-sy * cp, -sp, -cy * cp};
	right = (SilkVec3){-cy, 0.0f, sy};
	up = silk_cross3(forward, right);
	scale = silk_camera_height(r) / (float)r->height;
	move_x = (float)dx * scale;
	move_y = -(float)dy * scale;
	distance = hypotf(move_x, move_y);
	clamp_scale = distance > .78f ? .78f / distance : 1.0f;
	move_x *= clamp_scale;
	move_y *= clamp_scale;
	depth = fminf(.30f, distance * .48f);
	result.x = right.x * move_x + up.x * move_y - forward.x * depth;
	result.y = right.y * move_x + up.y * move_y - forward.y * depth;
	result.z = right.z * move_x + up.z * move_y - forward.z * depth;
	return result;
}

SilkVec3 silk_renderer_drag_target(const SilkRenderer *r, SilkVec3 origin, int dx, int dy)
{
	SilkVec3 target = origin;
	float cp, sp, sy, cy, right_x, right_z, up_x, up_y, up_z, eye_x, eye_y, eye_z;
	float scale;
	if (r == NULL || r->height == 0u)
		return target;
	cp = cosf(r->pitch);
	sp = sinf(r->pitch);
	sy = sinf(r->yaw);
	cy = cosf(r->yaw);
	/* D3D left-handed camera basis: screen-right, screen-up and camera-to-eye. */
	right_x = -cy;
	right_z = sy;
	up_x = -sy * sp;
	up_y = cp;
	up_z = -cy * sp;
	eye_x = sy * cp;
	eye_y = sp;
	eye_z = cy * cp;
	scale = silk_camera_height(r) / (float)r->height;
	{
		const float move_x = (float)dx * scale, move_y = -(float)dy * scale;
		const float distance = hypotf(move_x, move_y);
		const float depth = distance > 0.0f ? .016f + fminf(.40f, distance * .57f) : 0.0f;
		target.x += right_x * move_x + up_x * move_y + eye_x * depth;
		target.y += up_y * move_y + eye_y * depth;
		target.z += right_z * move_x + up_z * move_y + eye_z * depth;
	}
	return target;
}

void silk_renderer_destroy(SilkRenderer *r)
{
	if (r == NULL)
		return;
	if (r->context != NULL)
		ID3D11DeviceContext_ClearState(r->context);
	SAFE_RELEASE(r->rtv);
	SAFE_RELEASE(r->dsv);
	SAFE_RELEASE(r->depth_texture);
	SAFE_RELEASE(r->solid_vs);
	SAFE_RELEASE(r->solid_ps);
	SAFE_RELEASE(r->stock_vs);
	SAFE_RELEASE(r->stock_ps);
	SAFE_RELEASE(r->skirt_vs);
	SAFE_RELEASE(r->skirt_pile_vs);
	SAFE_RELEASE(r->skirt_ps);
	SAFE_RELEASE(r->skirt_pile_ps);
	SAFE_RELEASE(r->hem_ps);
	SAFE_RELEASE(r->waistband_ps);
	SAFE_RELEASE(r->cloth_cs);
	SAFE_RELEASE(r->solid_layout);
	SAFE_RELEASE(r->skirt_layout);
	SAFE_RELEASE(r->stock_layout);
	SAFE_RELEASE(r->camera_cb);
	SAFE_RELEASE(r->cloth_cb);
	SAFE_RELEASE(r->stock_blend);
	SAFE_RELEASE(r->stock_depth);
	SAFE_RELEASE(r->rasterizer);
	SAFE_RELEASE(r->wool_srv);
	SAFE_RELEASE(r->wool_texture);
	SAFE_RELEASE(r->skin_photo_srv);
	SAFE_RELEASE(r->skin_grain_srv);
	SAFE_RELEASE(r->skin_dermis_srv);
	SAFE_RELEASE(r->skin_photo_texture);
	SAFE_RELEASE(r->skin_grain_texture);
	SAFE_RELEASE(r->skin_dermis_texture);
	SAFE_RELEASE(r->stock_attribute_srv);
	SAFE_RELEASE(r->stock_attribute_buffer);
	SAFE_RELEASE(r->fabric_sampler);
	SAFE_RELEASE(r->body_vb);
	SAFE_RELEASE(r->body_ib);
	SAFE_RELEASE(r->skirt_vb);
	SAFE_RELEASE(r->skirt_ib);
	SAFE_RELEASE(r->hem_vb);
	SAFE_RELEASE(r->hem_ib);
	SAFE_RELEASE(r->waistband_vb);
	SAFE_RELEASE(r->waistband_ib);
	SAFE_RELEASE(r->stitch_node_srv);
	SAFE_RELEASE(r->stitch_particle_node_srv);
	SAFE_RELEASE(r->stitch_adjacency_srv);
	SAFE_RELEASE(r->stitch_face_srv);
	SAFE_RELEASE(r->stitch_node_buffer);
	SAFE_RELEASE(r->stitch_particle_node_buffer);
	SAFE_RELEASE(r->stitch_adjacency_buffer);
	SAFE_RELEASE(r->stitch_face_buffer);
	SAFE_RELEASE(r->stock_uv_vb);
	SAFE_RELEASE(r->stock_ib);
	SAFE_RELEASE(r->particle_srv[0]);
	SAFE_RELEASE(r->particle_srv[1]);
	SAFE_RELEASE(r->particle_uav[0]);
	SAFE_RELEASE(r->particle_uav[1]);
	SAFE_RELEASE(r->particle_buffer[0]);
	SAFE_RELEASE(r->particle_buffer[1]);
	SAFE_RELEASE(r->swap_chain);
	SAFE_RELEASE(r->context);
	SAFE_RELEASE(r->device);
	if (r->com_initialized)
		CoUninitialize();
	ZeroMemory(r, sizeof(*r));
}