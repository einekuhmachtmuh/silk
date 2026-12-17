#ifndef SILK_RENDERER_H
#define SILK_RENDERER_H

#ifndef COBJMACROS
#define COBJMACROS
#endif

#include <windows.h>
#include <d3d11_1.h>
#include <dxgi1_2.h>

typedef struct SilkRenderer
{
	ID3D11Device1 *device;
	ID3D11DeviceContext1 *context;
	IDXGISwapChain1 *swap_chain;
	ID3D11RenderTargetView *render_target_view;
	HWND window;
	D3D_FEATURE_LEVEL feature_level;
	UINT width;
	UINT height;
	UINT pending_width;
	UINT pending_height;
	int resize_pending;
	int initialized;
} SilkRenderer;

int silk_renderer_initialize(SilkRenderer *renderer, HWND window);
int silk_renderer_apply_pending_resize(SilkRenderer *renderer);
int silk_renderer_draw_frame(SilkRenderer *renderer);
void silk_renderer_destroy(SilkRenderer *renderer);

#endif
