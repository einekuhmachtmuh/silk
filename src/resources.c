#include "resources.h"
#include "debug.h"
#include <wincodec.h>
#include <objbase.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SILK_RESOURCES_SAFE_RELEASE(interface_pointer)                                                                 \
	do                                                                                                                 \
	{                                                                                                                  \
		if ((interface_pointer) != NULL)                                                                               \
		{                                                                                                              \
			(interface_pointer)->lpVtbl->Release((interface_pointer));                                                 \
			(interface_pointer) = NULL;                                                                                \
		}                                                                                                              \
	} while (0)

static int silk_resources_is_hresult_ok(const char *operation, HRESULT hr)
{
	if (FAILED(hr))
	{
		char message[320];
		snprintf(message, sizeof(message), "Silk WIC: %s failed (HRESULT=0x%08lx).\n", operation, (unsigned long)hr);
		SILK_DEBUG_LOG_A(message);
		return 0;
	}
	return 1;
}

static void silk_resources_log_invalid_parameters(const char *operation)
{
	char message[256];
	snprintf(message, sizeof(message), "Silk WIC: invalid parameters for %s.\n", operation);
	SILK_DEBUG_LOG_A(message);
}

/*
 * Legacy fallback decoder retained for the archived resource.h payloads.
 * The runtime file loader below must not call this function.
static int silk_resources_base64_decode(const char *source, size_t source_size, uint8_t **data, size_t *data_size)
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
			(!pad_d && table[(uint8_t)source[i + 3u]] == 0xffu) || (pad_c && !pad_d) || ((pad_c || pad_d) && !last))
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

*/

static void
silk_resources_wic_set_failure(char *error, size_t error_capacity, const char *name, const char *step, HRESULT hr)
{
	if (error == NULL || error_capacity == 0u)
		return;
	if (FAILED(hr))
		snprintf(error,
				 error_capacity,
				 "%s: %s failed (HRESULT=0x%08lx).",
				 name != NULL ? name : "image file",
				 step != NULL ? step : "unknown operation",
				 (unsigned long)hr);
	else
		snprintf(error,
				 error_capacity,
				 "%s: %s failed.",
				 name != NULL ? name : "embedded image",
				 step != NULL ? step : "unknown operation");
}

static int
silk_resources_check_wic_result(char *error, size_t error_capacity, const char *name, const char *step, HRESULT hr)
{
	if (SUCCEEDED(hr))
		return 1;
	silk_resources_is_hresult_ok(step, hr);
	silk_resources_wic_set_failure(error, error_capacity, name, step, hr);
	return 0;
}

static int silk_resources_create_wic_texture(SilkRenderer *renderer,
											 IWICImagingFactory *factory,
											 const char *name,
											 const wchar_t *filename,
											 ID3D11Texture2D **texture,
											 ID3D11ShaderResourceView **srv,
											 char *error,
											 size_t error_capacity)
{
	IWICBitmapDecoder *decoder = NULL;
	IWICBitmapFrameDecode *frame = NULL;
	IWICFormatConverter *converter = NULL;
	uint8_t *pixels = NULL, *row_buffer = NULL;
	size_t row_bytes;
	UINT width = 0u, height = 0u, support = 0u, row;
	uint64_t pixel_bytes;
	D3D11_TEXTURE2D_DESC desc;
	D3D11_SUBRESOURCE_DATA initial;
	HRESULT hr;
	int success = 0;
	int generate_mips;

	if (renderer == NULL || renderer->device == NULL || renderer->context == NULL || factory == NULL || name == NULL ||
		filename == NULL || texture == NULL || srv == NULL)
	{
		silk_resources_log_invalid_parameters("external WIC texture");
		silk_resources_wic_set_failure(error, error_capacity, name, "validate loader arguments", E_INVALIDARG);
		return 0;
	}
	*texture = NULL;
	*srv = NULL;
	if (error != NULL && error_capacity > 0u)
		error[0] = '\0';

	hr = IWICImagingFactory_CreateDecoderFromFilename(
		factory, filename, NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder);
	if (!silk_resources_check_wic_result(error, error_capacity, name, "open and decode image file", hr))
		goto done;
	hr = IWICBitmapDecoder_GetFrame(decoder, 0u, &frame);
	if (!silk_resources_check_wic_result(error, error_capacity, name, "read image file frame", hr))
		goto done;
	hr = IWICImagingFactory_CreateFormatConverter(factory, &converter);
	if (!silk_resources_check_wic_result(error, error_capacity, name, "create WIC format converter", hr))
		goto done;
	hr = IWICFormatConverter_Initialize(converter,
										(IWICBitmapSource *)frame,
										&GUID_WICPixelFormat32bppRGBA,
										WICBitmapDitherTypeNone,
										NULL,
										0.0,
										WICBitmapPaletteTypeCustom);
	if (!silk_resources_check_wic_result(error, error_capacity, name, "convert image file to RGBA8", hr))
		goto done;
	hr = IWICBitmapSource_GetSize((IWICBitmapSource *)converter, &width, &height);
	if (!silk_resources_check_wic_result(error, error_capacity, name, "get image file dimensions", hr))
		goto done;

	if (width == 0u || height == 0u || width > UINT_MAX / 4u)
	{
		silk_resources_wic_set_failure(error, error_capacity, name, "validate decoded image dimensions", E_INVALIDARG);
		goto done;
	}
	row_bytes = (size_t)width * 4u;
	if ((uint64_t)height > (uint64_t)UINT_MAX / (uint64_t)row_bytes)
	{
		silk_resources_wic_set_failure(error, error_capacity, name, "validate decoded image size", E_INVALIDARG);
		goto done;
	}
	pixel_bytes = (uint64_t)row_bytes * (uint64_t)height;
	pixels = (uint8_t *)malloc((size_t)pixel_bytes);
	if (pixels == NULL)
	{
		silk_resources_wic_set_failure(error, error_capacity, name, "allocate decoded image pixels", E_OUTOFMEMORY);
		goto done;
	}
	hr = IWICBitmapSource_CopyPixels((IWICBitmapSource *)converter, NULL, (UINT)row_bytes, (UINT)pixel_bytes, pixels);
	if (!silk_resources_check_wic_result(error, error_capacity, name, "copy decoded image pixels", hr))
		goto done;

	/* Flip in place with one scanline of scratch memory; avoid a second full image allocation. */
	row_buffer = (uint8_t *)malloc(row_bytes);
	if (row_buffer == NULL)
	{
		silk_resources_wic_set_failure(error, error_capacity, name, "allocate image row workspace", E_OUTOFMEMORY);
		goto done;
	}
	for (row = 0u; row < height / 2u; row++)
	{
		uint8_t *top = pixels + (size_t)row * row_bytes;
		uint8_t *bottom = pixels + (size_t)(height - 1u - row) * row_bytes;
		memcpy(row_buffer, top, row_bytes);
		memcpy(top, bottom, row_bytes);
		memcpy(bottom, row_buffer, row_bytes);
	}
	free(row_buffer);
	row_buffer = NULL;

	hr = ID3D11Device_CheckFormatSupport(renderer->device, DXGI_FORMAT_R8G8B8A8_UNORM, &support);
	if (!silk_resources_check_wic_result(error, error_capacity, name, "check image file format support", hr))
		goto done;
	if ((support & (D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE)) !=
		(D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE))
	{
		silk_resources_wic_set_failure(error, error_capacity, name, "RGBA8 texture sampling is unsupported", E_FAIL);
		goto done;
	}

	generate_mips =
		(support & D3D11_FORMAT_SUPPORT_MIP_AUTOGEN) != 0u && (support & D3D11_FORMAT_SUPPORT_RENDER_TARGET) != 0u;
	memset(&desc, 0, sizeof(desc));
	desc.Width = width;
	desc.Height = height;
	desc.ArraySize = 1u;
	desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	desc.SampleDesc.Count = 1u;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	desc.MipLevels = 1u;
	if (generate_mips)
	{
		desc.MipLevels = 0u;
		desc.BindFlags |= D3D11_BIND_RENDER_TARGET;
		desc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
	}
	else
		SILK_DEBUG_LOG_A("Silk WIC: mip autogeneration unsupported; using one mip level.\n");

	memset(&initial, 0, sizeof(initial));
	initial.pSysMem = pixels;
	initial.SysMemPitch = (UINT)row_bytes;

	/*
	 * MipLevels == 0 creates the complete mip chain. CreateTexture2D then expects
	 * one initial-data entry per mip level, so upload only mip 0 after creation.
	 */
	hr = ID3D11Device_CreateTexture2D(renderer->device, &desc, generate_mips ? NULL : &initial, texture);
	if (!silk_resources_check_wic_result(error, error_capacity, name, "create D3D11 texture", hr))
		goto done;
	if (generate_mips)
		ID3D11DeviceContext_UpdateSubresource(
			renderer->context, (ID3D11Resource *)*texture, 0u, NULL, pixels, (UINT)row_bytes, 0u);

	hr = ID3D11Device_CreateShaderResourceView(renderer->device, (ID3D11Resource *)*texture, NULL, srv);
	if (!silk_resources_check_wic_result(error, error_capacity, name, "create D3D11 texture SRV", hr))
		goto done;
	if (generate_mips)
		ID3D11DeviceContext_GenerateMips(renderer->context, *srv);

	{
		char diagnostic[192];
		snprintf(diagnostic,
				 sizeof(diagnostic),
				 "Silk WIC: loaded %s texture (%ux%u, %s mip chain).\n",
				 name,
				 width,
				 height,
				 generate_mips ? "generated" : "single-level");
		SILK_DEBUG_LOG_A(diagnostic);
	}
	success = 1;

done:
	if (!success)
	{
		SILK_RESOURCES_SAFE_RELEASE(*srv);
		SILK_RESOURCES_SAFE_RELEASE(*texture);
		if (error != NULL && error_capacity > 0u)
		{
			char diagnostic[320];
			snprintf(diagnostic, sizeof(diagnostic), "Silk WIC: %s\n", error);
			SILK_DEBUG_LOG_A(diagnostic);
		}
	}
	free(row_buffer);
	free(pixels);
	SILK_RESOURCES_SAFE_RELEASE(converter);
	SILK_RESOURCES_SAFE_RELEASE(frame);
	SILK_RESOURCES_SAFE_RELEASE(decoder);
	return success;
}

int silk_resources_load_skin_textures(SilkRenderer *renderer, char *error, size_t error_capacity)
{
	IWICImagingFactory *factory = NULL;
	HRESULT hr;
	int result;
	int com_initialized = 0;

	if (renderer == NULL || renderer->device == NULL || renderer->context == NULL)
	{
		silk_resources_log_invalid_parameters("external skin texture files");
		silk_resources_wic_set_failure(error, error_capacity, "skin maps", "validate renderer", E_INVALIDARG);
		return 0;
	}
	if (error != NULL && error_capacity > 0u)
		error[0] = '\0';

	hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
	if (SUCCEEDED(hr))
		com_initialized = 1;
	else if (hr != RPC_E_CHANGED_MODE)
	{
		silk_resources_check_wic_result(error, error_capacity, "skin maps", "initialize COM apartment", hr);
		return 0;
	}

	hr = CoCreateInstance(
		&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&factory);
	if (!silk_resources_check_wic_result(error, error_capacity, "skin maps", "create WIC imaging factory", hr))
	{
		SILK_RESOURCES_SAFE_RELEASE(factory);
		if (com_initialized)
			CoUninitialize();
		return 0;
	}

	result = silk_resources_create_wic_texture(renderer,
											   factory,
											   "skin dermis",
											   L"textures/skin_dermis.jpg",
											   &renderer->skin_dermis_texture,
											   &renderer->skin_dermis_srv,
											   error,
											   error_capacity) &&
			 silk_resources_create_wic_texture(renderer,
											   factory,
											   "skin grain",
											   L"textures/skin_grain.png",
											   &renderer->skin_grain_texture,
											   &renderer->skin_grain_srv,
											   error,
											   error_capacity) &&
			 silk_resources_create_wic_texture(renderer,
											   factory,
											   "skin photo",
											   L"textures/skin_photo.png",
											   &renderer->skin_photo_texture,
											   &renderer->skin_photo_srv,
											   error,
											   error_capacity);
	SILK_RESOURCES_SAFE_RELEASE(factory);
	if (com_initialized)
		CoUninitialize();
	return result;
}

void silk_resources_release_skin_textures(SilkRenderer *renderer)
{
	if (renderer == NULL)
		return;
	SILK_RESOURCES_SAFE_RELEASE(renderer->skin_photo_srv);
	SILK_RESOURCES_SAFE_RELEASE(renderer->skin_grain_srv);
	SILK_RESOURCES_SAFE_RELEASE(renderer->skin_dermis_srv);
	SILK_RESOURCES_SAFE_RELEASE(renderer->skin_photo_texture);
	SILK_RESOURCES_SAFE_RELEASE(renderer->skin_grain_texture);
	SILK_RESOURCES_SAFE_RELEASE(renderer->skin_dermis_texture);
}
