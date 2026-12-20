#include "resources.h"
#include "renderer.h"
#include "debug.h"

#include <objbase.h>
#include <wincodec.h>

#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define SILK_RESOURCES_SAFE_RELEASE(pointer) \
	do \
	{ \
		if ((pointer) != NULL) \
		{ \
			(pointer)->lpVtbl->Release((pointer)); \
			(pointer) = NULL; \
		} \
	} while (0)

static void silk_resources_set_error(
	char *error,
	size_t error_capacity,
	const char *name,
	const char *operation,
	HRESULT hresult)
{
	if (error == NULL || error_capacity == 0u)
		return;
	if (FAILED(hresult))
		(void)snprintf(
			error,
			error_capacity,
			"%s: %s failed (HRESULT=0x%08lx).",
			name,
			operation,
			(unsigned long)hresult);
	else
		(void)snprintf(error, error_capacity, "%s: %s failed.", name, operation);
}

static int silk_resources_build_texture_path(
	const wchar_t *filename,
	wchar_t *absolute_path,
	size_t path_capacity)
{
	wchar_t module_path[32768];
	wchar_t *backslash;
	wchar_t *forwardslash;
	DWORD module_length;
	size_t directory_length;
	size_t filename_length;

	if (filename == NULL || absolute_path == NULL || path_capacity == 0u)
		return 0;

	module_length = GetModuleFileNameW(
		NULL,
		module_path,
		(DWORD)(sizeof(module_path) / sizeof(module_path[0])));
	if (module_length == 0u ||
		(size_t)module_length >= sizeof(module_path) / sizeof(module_path[0]))
		return 0;
	module_path[module_length] = L'\0';

	backslash = wcsrchr(module_path, L'\\');
	forwardslash = wcsrchr(module_path, L'/');
	if (backslash == NULL || (forwardslash != NULL && forwardslash > backslash))
		backslash = forwardslash;
	if (backslash == NULL)
		return 0;

	directory_length = (size_t)(backslash - module_path) + 1u;
	filename_length = wcslen(filename);
	if (filename_length == 0u ||
		directory_length >= path_capacity ||
		filename_length >= path_capacity - directory_length)
		return 0;

	memcpy(absolute_path, module_path, directory_length * sizeof(*absolute_path));
	memcpy(
		absolute_path + directory_length,
		filename,
		(filename_length + 1u) * sizeof(*absolute_path));
	return 1;
}

static int silk_resources_load_one_skin_map(
	SilkRenderer *renderer,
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
	wchar_t absolute_path[32768];
	uint8_t *pixels = NULL;
	D3D11_TEXTURE2D_DESC texture_description;
	D3D11_SUBRESOURCE_DATA initial_data;
	UINT width = 0u;
	UINT height = 0u;
	UINT format_support = 0u;
	uint64_t row_bytes;
	uint64_t pixel_bytes;
	HRESULT hresult;
	int generate_mips;
	int success = 0;

	if (renderer == NULL || renderer->device == NULL || renderer->context == NULL ||
		factory == NULL || name == NULL || filename == NULL ||
		texture == NULL || srv == NULL)
	{
		silk_resources_set_error(
			error, error_capacity, name != NULL ? name : "skin map",
			"validate WIC texture arguments", E_INVALIDARG);
		return 0;
	}
	*texture = NULL;
	*srv = NULL;
	if (error != NULL && error_capacity > 0u)
		error[0] = '\0';

	if (!silk_resources_build_texture_path(
			filename, absolute_path,
			sizeof(absolute_path) / sizeof(absolute_path[0])))
	{
		silk_resources_set_error(
			error, error_capacity, name,
			"resolve executable-adjacent texture path", E_FAIL);
		goto cleanup;
	}

	hresult = IWICImagingFactory_CreateDecoderFromFilename(
		factory,
		absolute_path,
		NULL,
		GENERIC_READ,
		WICDecodeMetadataCacheOnLoad,
		&decoder);
	if (FAILED(hresult))
	{
		silk_resources_set_error(error, error_capacity, name, "open WIC decoder", hresult);
		goto cleanup;
	}

	hresult = IWICBitmapDecoder_GetFrame(decoder, 0u, &frame);
	if (FAILED(hresult))
	{
		silk_resources_set_error(error, error_capacity, name, "read WIC frame zero", hresult);
		goto cleanup;
	}

	hresult = IWICImagingFactory_CreateFormatConverter(factory, &converter);
	if (FAILED(hresult))
	{
		silk_resources_set_error(error, error_capacity, name, "create WIC RGBA converter", hresult);
		goto cleanup;
	}

	hresult = IWICFormatConverter_Initialize(
		converter,
		(IWICBitmapSource *)frame,
		&GUID_WICPixelFormat32bppRGBA,
		WICBitmapDitherTypeNone,
		NULL,
		0.0,
		WICBitmapPaletteTypeCustom);
	if (FAILED(hresult))
	{
		silk_resources_set_error(error, error_capacity, name, "convert WIC image to RGBA8", hresult);
		goto cleanup;
	}

	hresult = IWICBitmapSource_GetSize((IWICBitmapSource *)converter, &width, &height);
	if (FAILED(hresult))
	{
		silk_resources_set_error(error, error_capacity, name, "read WIC image dimensions", hresult);
		goto cleanup;
	}
	if (width == 0u || height == 0u || (uint64_t)width > (uint64_t)UINT_MAX / 4u)
	{
		silk_resources_set_error(error, error_capacity, name, "validate WIC image dimensions", E_INVALIDARG);
		goto cleanup;
	}

	row_bytes = (uint64_t)width * 4u;
	pixel_bytes = row_bytes * (uint64_t)height;
	if (row_bytes > UINT_MAX || pixel_bytes > UINT_MAX || pixel_bytes > SIZE_MAX)
	{
		silk_resources_set_error(error, error_capacity, name, "validate WIC image byte size", E_INVALIDARG);
		goto cleanup;
	}

	pixels = (uint8_t *)malloc((size_t)pixel_bytes);
	if (pixels == NULL)
	{
		silk_resources_set_error(error, error_capacity, name, "allocate WIC image pixels", E_OUTOFMEMORY);
		goto cleanup;
	}
	hresult = IWICBitmapSource_CopyPixels(
		(IWICBitmapSource *)converter,
		NULL,
		(UINT)row_bytes,
		(UINT)pixel_bytes,
		pixels);
	if (FAILED(hresult))
	{
		silk_resources_set_error(error, error_capacity, name, "copy WIC image pixels", hresult);
		goto cleanup;
	}

	/*
	 * WIC returns top-down rows and D3D11 addresses texture row zero at v=0.
	 * The source Three.js TextureLoader's default flipY compensates for GL's
	 * opposite upload convention, so do not apply a second vertical flip here.
	 */
	hresult = ID3D11Device1_CheckFormatSupport(
		renderer->device, DXGI_FORMAT_R8G8B8A8_UNORM, &format_support);
	if (FAILED(hresult))
	{
		silk_resources_set_error(error, error_capacity, name, "check RGBA8 texture support", hresult);
		goto cleanup;
	}
	if ((format_support & (D3D11_FORMAT_SUPPORT_TEXTURE2D |
			D3D11_FORMAT_SUPPORT_SHADER_SAMPLE)) !=
		(D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE))
	{
		silk_resources_set_error(error, error_capacity, name, "RGBA8 texture sampling unsupported", E_FAIL);
		goto cleanup;
	}

	generate_mips =
		(format_support & D3D11_FORMAT_SUPPORT_MIP_AUTOGEN) != 0u &&
		(format_support & D3D11_FORMAT_SUPPORT_RENDER_TARGET) != 0u;
	ZeroMemory(&texture_description, sizeof(texture_description));
	texture_description.Width = width;
	texture_description.Height = height;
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
	initial_data.pSysMem = pixels;
	initial_data.SysMemPitch = (UINT)row_bytes;
	hresult = ID3D11Device1_CreateTexture2D(
		renderer->device,
		&texture_description,
		generate_mips ? NULL : &initial_data,
		texture);
	if (FAILED(hresult))
	{
		silk_resources_set_error(error, error_capacity, name, "create RGBA8 D3D11 texture", hresult);
		goto cleanup;
	}
	if (generate_mips)
	{
		ID3D11DeviceContext1_UpdateSubresource(
			renderer->context,
			(ID3D11Resource *)*texture,
			0u,
			NULL,
			pixels,
			(UINT)row_bytes,
			0u);
	}

	hresult = ID3D11Device1_CreateShaderResourceView(
		renderer->device,
		(ID3D11Resource *)*texture,
		NULL,
		srv);
	if (FAILED(hresult))
	{
		silk_resources_set_error(error, error_capacity, name, "create texture SRV", hresult);
		goto cleanup;
	}
	if (generate_mips)
		ID3D11DeviceContext1_GenerateMips(renderer->context, *srv);

	SILK_DEBUG_LOG(
		"Loaded skin map %s (%ux%u, %s mip chain) from the executable-adjacent textures directory.\n",
		name,
		(unsigned int)width,
		(unsigned int)height,
		generate_mips ? "generated" : "single-level");
	success = 1;

cleanup:
	if (!success)
	{
		SILK_RESOURCES_SAFE_RELEASE(*srv);
		SILK_RESOURCES_SAFE_RELEASE(*texture);
		if (error != NULL && error_capacity > 0u && error[0] != '\0')
			SILK_DEBUG_LOG("Skin map load failed: %s\n", error);
	}
	free(pixels);
	SILK_RESOURCES_SAFE_RELEASE(converter);
	SILK_RESOURCES_SAFE_RELEASE(frame);
	SILK_RESOURCES_SAFE_RELEASE(decoder);
	return success;
}

int silk_resources_load_skin_textures(
	SilkRenderer *renderer,
	char *error,
	size_t error_capacity)
{
	IWICImagingFactory *factory = NULL;
	HRESULT hresult;
	int com_initialized = 0;
	int success = 0;

	if (renderer == NULL || renderer->device == NULL || renderer->context == NULL ||
		renderer->skin_photo_texture != NULL || renderer->skin_dermis_texture != NULL ||
		renderer->skin_grain_texture != NULL)
	{
		silk_debug_report_failure("silk_resources_load_skin_textures renderer state", E_INVALIDARG, ERROR_SUCCESS);
		silk_resources_set_error(
			error, error_capacity, "skin maps", "validate renderer state", E_INVALIDARG);
		return 0;
	}
	if (error != NULL && error_capacity > 0u)
		error[0] = '\0';

	hresult = CoInitializeEx(NULL, COINIT_MULTITHREADED);
	if (SUCCEEDED(hresult))
		com_initialized = 1;
	else if (hresult != RPC_E_CHANGED_MODE)
	{
		silk_resources_set_error(error, error_capacity, "skin maps", "initialize COM apartment", hresult);
		silk_debug_report_failure("CoInitializeEx(WIC)", hresult, ERROR_SUCCESS);
		return 0;
	}

	hresult = CoCreateInstance(
		&CLSID_WICImagingFactory,
		NULL,
		CLSCTX_INPROC_SERVER,
		&IID_IWICImagingFactory,
		(void **)&factory);
	if (FAILED(hresult))
	{
		silk_resources_set_error(error, error_capacity, "skin maps", "create WIC imaging factory", hresult);
		silk_debug_report_failure("CoCreateInstance(WICImagingFactory)", hresult, ERROR_SUCCESS);
		goto cleanup;
	}

	if (!silk_resources_load_one_skin_map(
			renderer, factory, "skin dermis", L"textures\\skin_dermis.jpg",
			&renderer->skin_dermis_texture, &renderer->skin_dermis_srv,
			error, error_capacity) ||
		!silk_resources_load_one_skin_map(
			renderer, factory, "skin grain", L"textures\\skin_grain.png",
			&renderer->skin_grain_texture, &renderer->skin_grain_srv,
			error, error_capacity) ||
		!silk_resources_load_one_skin_map(
			renderer, factory, "skin photo", L"textures\\skin_photo.png",
			&renderer->skin_photo_texture, &renderer->skin_photo_srv,
			error, error_capacity))
		goto cleanup;

	success = 1;

cleanup:
	SILK_RESOURCES_SAFE_RELEASE(factory);
	if (com_initialized)
		CoUninitialize();
	if (!success)
		silk_resources_release_skin_textures(renderer);
	return success;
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
