#include "silk.h"
#include <stdio.h>

static int silk_test_resources_create_texture(const char *name,
								 ID3D11Texture2D *texture,
								 ID3D11ShaderResourceView *srv,
								 UINT expected_width,
								 UINT expected_height)
{
	D3D11_TEXTURE2D_DESC desc;

	if (texture == NULL || srv == NULL)
	{
		fprintf(stderr, "WIC resource test: %s texture or SRV is null.\n", name);
		return 0;
	}
	ID3D11Texture2D_GetDesc(texture, &desc);
	if (desc.Width != expected_width || desc.Height != expected_height || desc.ArraySize != 1u || desc.MipLevels == 0u)
	{
		fprintf(stderr, "WIC resource test: %s has an invalid D3D11 texture description.\n", name);
		return 0;
	}
	printf("WIC resource test: %s loaded (%ux%u, %u mip levels).\n",
		   name,
		   desc.Width,
		   desc.Height,
		   desc.MipLevels);
	return 1;
}

int main(void)
{
	SilkRenderer renderer = {0};
	D3D_FEATURE_LEVEL requested = D3D_FEATURE_LEVEL_11_0;
	D3D_FEATURE_LEVEL obtained = 0;
	HRESULT hr;
	char error[320] = {0};
	int success = 0;

	hr = D3D11CreateDevice(NULL,
						   D3D_DRIVER_TYPE_WARP,
						   NULL,
						   D3D11_CREATE_DEVICE_BGRA_SUPPORT,
						   &requested,
						   1u,
						   D3D11_SDK_VERSION,
						   &renderer.device,
						   &obtained,
						   &renderer.context);
	if (FAILED(hr))
	{
		fprintf(stderr, "WIC resource test: create D3D11 WARP device failed (HRESULT=0x%08lx).\n",
				(unsigned long)hr);
		return 1;
	}
	if (obtained < D3D_FEATURE_LEVEL_11_0)
	{
		fprintf(stderr, "WIC resource test: WARP feature level is below 11_0.\n");
		goto done;
	}

	if (!silk_resources_load_skin_textures(&renderer, error, sizeof(error)))
	{
		fprintf(stderr, "WIC resource test: %s\n", error[0] != '\0' ? error : "skin texture loading failed.");
		goto done;
	}
	success = silk_test_resources_create_texture("dermis", renderer.skin_dermis_texture, renderer.skin_dermis_srv, 768u, 768u) &&
			  silk_test_resources_create_texture("grain", renderer.skin_grain_texture, renderer.skin_grain_srv, 192u, 192u) &&
			  silk_test_resources_create_texture("photo", renderer.skin_photo_texture, renderer.skin_photo_srv, 256u, 512u);

done:
	silk_resources_release_skin_textures(&renderer);
	if (renderer.context != NULL)
		ID3D11DeviceContext_Release(renderer.context);
	if (renderer.device != NULL)
		ID3D11Device_Release(renderer.device);
	if (success)
		puts("WIC resource test: all external skin texture files passed.");
	return success ? 0 : 1;
}
