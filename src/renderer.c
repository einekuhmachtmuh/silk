#include "renderer.h"
#include "debug.h"

#include <string.h>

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

int silk_renderer_initialize(SilkRenderer *renderer, HWND window)
{
	if (renderer == NULL || window == NULL)
	{
		silk_debug_report_failure("silk_renderer_initialize arguments", E_INVALIDARG, ERROR_SUCCESS);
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
	if (!silk_renderer_create_render_target(renderer))
		return 0;

	renderer->resize_pending = 0;
	return 1;
}

int silk_renderer_draw_frame(SilkRenderer *renderer)
{
	const FLOAT clear_color[4] = {0.018f, 0.020f, 0.024f, 1.0f};
	D3D11_VIEWPORT viewport;
	HRESULT hresult;

	if (renderer == NULL || !renderer->initialized || renderer->render_target_view == NULL)
	{
		silk_debug_report_failure("silk_renderer_draw_frame state", E_FAIL, ERROR_SUCCESS);
		return 0;
	}

	ZeroMemory(&viewport, sizeof(viewport));
	viewport.Width = (FLOAT)renderer->width;
	viewport.Height = (FLOAT)renderer->height;
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;

	ID3D11DeviceContext1_OMSetRenderTargets(renderer->context, 1u, &renderer->render_target_view, NULL);
	ID3D11DeviceContext1_RSSetViewports(renderer->context, 1u, &viewport);
	ID3D11DeviceContext1_ClearRenderTargetView(renderer->context, renderer->render_target_view, clear_color);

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
	if (renderer == NULL)
		return;

	if (renderer->context != NULL)
		ID3D11DeviceContext1_ClearState(renderer->context);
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
