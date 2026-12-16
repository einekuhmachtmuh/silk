#ifndef SILK_RENDERER_H
#define SILK_RENDERER_H

#define COBJMACROS
#define WIDL_C_INLINE_WRAPPERS
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <stddef.h>
#include <stdint.h>

#define SILK_RENDERER_BACK_BUFFER_COUNT 2u
#define SILK_RENDERER_TARGET_FEATURE_LEVEL ((D3D_FEATURE_LEVEL)0xc200)
#define SILK_RENDERER_TARGET_SHADER_MODEL ((D3D_SHADER_MODEL)0x65)

typedef struct SilkRenderer
{
	HWND window;
	UINT width;
	UINT height;
	UINT rtv_descriptor_size;
	UINT64 next_fence_value;
	UINT64 frame_fence_values[SILK_RENDERER_BACK_BUFFER_COUNT];
	IDXGIFactory2 *factory;
	IDXGIAdapter1 *adapter;
	ID3D12Device *device;
	ID3D12CommandQueue *command_queue;
	ID3D12CommandAllocator *command_allocators[SILK_RENDERER_BACK_BUFFER_COUNT];
	ID3D12GraphicsCommandList *command_list;
	IDXGISwapChain3 *swap_chain;
	ID3D12DescriptorHeap *rtv_heap;
	ID3D12Resource *render_targets[SILK_RENDERER_BACK_BUFFER_COUNT];
	ID3D12Fence *fence;
	HANDLE fence_event;
	char adapter_name[128];
	char error_message[1024];
	int initialized;
} SilkRenderer;

int silk_renderer_init(SilkRenderer *renderer, HWND window, UINT width, UINT height);
int silk_renderer_resize(SilkRenderer *renderer, UINT width, UINT height);
int silk_renderer_draw(SilkRenderer *renderer);
const char *silk_renderer_get_error(const SilkRenderer *renderer);
void silk_renderer_destroy(SilkRenderer *renderer);

#endif
