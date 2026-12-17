#define COBJMACROS
#define WIDL_C_INLINE_WRAPPERS
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <d3d12.h>
#include <d3d12sdklayers.h>
#include <dxgi1_4.h>
#include <stdio.h>
#include <string.h>

#include "renderer.h"

#define SILK_RENDERER_NVIDIA_VENDOR_ID 0x10deu
#define SILK_RENDERER_REQUIRED_SHADER_MODEL_VALUE 0x65u

#define SILK_RENDERER_RELEASE(object) \
	do \
	{ \
		if ((object) != NULL) \
		{ \
			IUnknown_Release((IUnknown *)(object)); \
			(object) = NULL; \
		} \
	} while (0)

static void silk_renderer_set_error(SilkRenderer *renderer, const char *stage, HRESULT result)
{
	char system_message[512];
	DWORD length;

	if (renderer == NULL)
	{
		return;
	}

	length = FormatMessageA(
		FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
		NULL,
		(DWORD)result,
		0,
		system_message,
		(DWORD)sizeof(system_message),
		NULL);

	if (length == 0u)
	{
		snprintf(system_message, sizeof(system_message), "No system message is available for this HRESULT.");
	}

	snprintf(
		renderer->error_message,
		sizeof(renderer->error_message),
		"Stage: %s\r\nAdapter: %s\r\nHRESULT: 0x%08lX\r\n%s",
		stage,
		renderer->adapter_name[0] != '\0' ? renderer->adapter_name : "Not selected",
		(unsigned long)result,
		system_message);

	OutputDebugStringA(renderer->error_message);
}

static void silk_renderer_format_adapter_name(
	const DXGI_ADAPTER_DESC1 *description,
	char *destination,
	size_t destination_size)
{
	int result;

	if (destination == NULL || destination_size == 0u)
	{
		return;
	}

	destination[0] = '\0';
	if (description == NULL)
	{
		snprintf(destination, destination_size, "Unknown adapter");
		return;
	}

	result = WideCharToMultiByte(
		CP_UTF8,
		0u,
		description->Description,
		-1,
		destination,
		(int)destination_size,
		NULL,
		NULL);

	if (result == 0)
	{
		snprintf(destination, destination_size, "NVIDIA adapter (name conversion failed)");
	}
}

static void silk_renderer_release_targets(SilkRenderer *renderer)
{
	UINT index;

	for (index = 0u; index < SILK_RENDERER_BACK_BUFFER_COUNT; index++)
	{
		SILK_RENDERER_RELEASE(renderer->render_targets[index]);
	}
}

static int silk_renderer_report_device_removed(SilkRenderer *renderer, const char *stage)
{
	HRESULT result;

	if (renderer->device != NULL)
	{
		result = ID3D12Device_GetDeviceRemovedReason(renderer->device);
	}
	else
	{
		result = DXGI_ERROR_DEVICE_REMOVED;
	}

	if (SUCCEEDED(result))
	{
		result = DXGI_ERROR_DEVICE_REMOVED;
	}

	silk_renderer_set_error(renderer, stage, result);
	return 0;
}

static int silk_renderer_wait_for_fence(SilkRenderer *renderer, UINT64 fence_value)
{
	UINT64 completed_value;
	HRESULT result;
	DWORD wait_result;

	if (fence_value == 0u)
	{
		return 1;
	}

	completed_value = ID3D12Fence_GetCompletedValue(renderer->fence);
	if (completed_value == UINT64_MAX)
	{
		return silk_renderer_report_device_removed(renderer, "ID3D12Fence::GetCompletedValue before wait");
	}

	if (completed_value >= fence_value)
	{
		return 1;
	}

	result = ID3D12Fence_SetEventOnCompletion(renderer->fence, fence_value, renderer->fence_event);
	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "ID3D12Fence::SetEventOnCompletion", result);
		return 0;
	}

	wait_result = WaitForSingleObject(renderer->fence_event, INFINITE);
	if (wait_result != WAIT_OBJECT_0)
	{
		DWORD wait_error = GetLastError();
		HRESULT wait_hresult = wait_error != ERROR_SUCCESS ? HRESULT_FROM_WIN32(wait_error) : E_FAIL;

		silk_renderer_set_error(renderer, "WaitForSingleObject(fence)", wait_hresult);
		return 0;
	}

	completed_value = ID3D12Fence_GetCompletedValue(renderer->fence);
	if (completed_value == UINT64_MAX)
	{
		return silk_renderer_report_device_removed(renderer, "ID3D12Fence::GetCompletedValue after wait");
	}

	if (completed_value < fence_value)
	{
		char stage[160];

		snprintf(stage,
				 sizeof(stage),
				 "Fence event signaled before requested value (requested=%llu, completed=%llu)",
				 (unsigned long long)fence_value,
				 (unsigned long long)completed_value);
		silk_renderer_set_error(renderer, stage, E_FAIL);
		return 0;
	}

	return 1;
}

static int silk_renderer_wait_idle(SilkRenderer *renderer)
{
	UINT64 fence_value;
	HRESULT result;

	if (renderer->command_queue == NULL || renderer->fence == NULL || renderer->fence_event == NULL)
	{
		return 1;
	}

	fence_value = ++renderer->next_fence_value;
	result = ID3D12CommandQueue_Signal(renderer->command_queue, renderer->fence, fence_value);
	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "ID3D12CommandQueue::Signal while waiting for idle", result);
		return 0;
	}

	return silk_renderer_wait_for_fence(renderer, fence_value);
}

static int silk_renderer_create_device(SilkRenderer *renderer)
{
	IDXGIAdapter1 *adapter = NULL;
	DXGI_ADAPTER_DESC1 adapter_description;
	UINT adapter_index;
	int found_nvidia_adapter = 0;
	HRESULT result = DXGI_ERROR_NOT_FOUND;

	result = CreateDXGIFactory2(0u, &IID_IDXGIFactory2, (void **)&renderer->factory);
	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "CreateDXGIFactory2", result);
		return 0;
	}

	for (adapter_index = 0u;; adapter_index++)
	{
		result = IDXGIFactory1_EnumAdapters1((IDXGIFactory1 *)renderer->factory, adapter_index, &adapter);
		if (result == DXGI_ERROR_NOT_FOUND)
		{
			break;
		}
		if (FAILED(result))
		{
			silk_renderer_set_error(renderer, "IDXGIFactory1::EnumAdapters1", result);
			return 0;
		}

		memset(&adapter_description, 0, sizeof(adapter_description));
		result = IDXGIAdapter1_GetDesc1(adapter, &adapter_description);
		if (FAILED(result))
		{
			SILK_RENDERER_RELEASE(adapter);
			silk_renderer_set_error(renderer, "IDXGIAdapter1::GetDesc1", result);
			return 0;
		}

		if (adapter_description.VendorId != SILK_RENDERER_NVIDIA_VENDOR_ID ||
			(adapter_description.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0u)
		{
			SILK_RENDERER_RELEASE(adapter);
			continue;
		}

		found_nvidia_adapter = 1;
		silk_renderer_format_adapter_name(&adapter_description, renderer->adapter_name, sizeof(renderer->adapter_name));

		result = D3D12CreateDevice(
			(IUnknown *)adapter,
			SILK_RENDERER_TARGET_FEATURE_LEVEL,
			&IID_ID3D12Device,
			(void **)&renderer->device);

		if (SUCCEEDED(result))
		{
			renderer->adapter = adapter;
			adapter = NULL;
			break;
		}

		SILK_RENDERER_RELEASE(adapter);
	}

	if (renderer->device == NULL || renderer->adapter == NULL)
	{
		if (!found_nvidia_adapter)
		{
			result = DXGI_ERROR_NOT_FOUND;
			silk_renderer_set_error(renderer, "No NVIDIA hardware adapter was found; WARP/software fallback is disabled", result);
		}
		else
		{
			silk_renderer_set_error(
				renderer,
				"D3D12CreateDevice with required Feature Level 12_2; lower feature levels are not accepted",
				result);
		}
		return 0;
	}

	{
		D3D_FEATURE_LEVEL requested_level = SILK_RENDERER_TARGET_FEATURE_LEVEL;
		D3D12_FEATURE_DATA_FEATURE_LEVELS feature_levels;

		memset(&feature_levels, 0, sizeof(feature_levels));
		feature_levels.NumFeatureLevels = 1u;
		feature_levels.pFeatureLevelsRequested = &requested_level;

		result = ID3D12Device_CheckFeatureSupport(
			renderer->device,
			D3D12_FEATURE_FEATURE_LEVELS,
			&feature_levels,
			(UINT)sizeof(feature_levels));

		if (FAILED(result))
		{
			silk_renderer_set_error(renderer, "ID3D12Device::CheckFeatureSupport(D3D12_FEATURE_FEATURE_LEVELS)", result);
			return 0;
		}

		if (feature_levels.MaxSupportedFeatureLevel < SILK_RENDERER_TARGET_FEATURE_LEVEL)
		{
			silk_renderer_set_error(
				renderer,
				"Adapter did not report the required Feature Level 12_2",
				E_NOINTERFACE);
			return 0;
		}
	}

	{
		D3D12_FEATURE_DATA_SHADER_MODEL shader_model;

		memset(&shader_model, 0, sizeof(shader_model));
		shader_model.HighestShaderModel = SILK_RENDERER_TARGET_SHADER_MODEL;

		result = ID3D12Device_CheckFeatureSupport(
			renderer->device,
			D3D12_FEATURE_SHADER_MODEL,
			&shader_model,
			(UINT)sizeof(shader_model));

		if (FAILED(result))
		{
			silk_renderer_set_error(renderer, "ID3D12Device::CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL)", result);
			return 0;
		}

		if ((UINT)shader_model.HighestShaderModel < SILK_RENDERER_REQUIRED_SHADER_MODEL_VALUE)
		{
			silk_renderer_set_error(renderer, "The NVIDIA adapter does not support the required Shader Model 6.5", E_NOINTERFACE);
			return 0;
		}
	}

	return 1;
}

static int silk_renderer_create_command_objects(SilkRenderer *renderer)
{
	D3D12_COMMAND_QUEUE_DESC queue_description;
	HRESULT result;
	UINT index;

	memset(&queue_description, 0, sizeof(queue_description));
	queue_description.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
	queue_description.Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL;
	queue_description.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
	queue_description.NodeMask = 0u;

	result = ID3D12Device_CreateCommandQueue(
		renderer->device,
		&queue_description,
		&IID_ID3D12CommandQueue,
		(void **)&renderer->command_queue);
	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "ID3D12Device::CreateCommandQueue(DIRECT)", result);
		return 0;
	}

	result = ID3D12Device_CreateFence(
		renderer->device,
		0u,
		D3D12_FENCE_FLAG_NONE,
		&IID_ID3D12Fence,
		(void **)&renderer->fence);
	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "ID3D12Device::CreateFence", result);
		return 0;
	}

	renderer->fence_event = CreateEventA(NULL, FALSE, FALSE, NULL);
	if (renderer->fence_event == NULL)
	{
		silk_renderer_set_error(renderer, "CreateEventA for D3D12 fence", HRESULT_FROM_WIN32(GetLastError()));
		return 0;
	}

	for (index = 0u; index < SILK_RENDERER_BACK_BUFFER_COUNT; index++)
	{
		result = ID3D12Device_CreateCommandAllocator(
			renderer->device,
			D3D12_COMMAND_LIST_TYPE_DIRECT,
			&IID_ID3D12CommandAllocator,
			(void **)&renderer->command_allocators[index]);
		if (FAILED(result))
		{
			silk_renderer_set_error(renderer, "ID3D12Device::CreateCommandAllocator(DIRECT)", result);
			return 0;
		}
	}

	result = ID3D12Device_CreateCommandList(
		renderer->device,
		0u,
		D3D12_COMMAND_LIST_TYPE_DIRECT,
		renderer->command_allocators[0],
		NULL,
		&IID_ID3D12GraphicsCommandList,
		(void **)&renderer->command_list);
	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "ID3D12Device::CreateCommandList(DIRECT)", result);
		return 0;
	}

	result = ID3D12GraphicsCommandList_Close(renderer->command_list);
	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "ID3D12GraphicsCommandList::Close during initialization", result);
		return 0;
	}

	return 1;
}

static int silk_renderer_create_swap_chain(SilkRenderer *renderer)
{
	DXGI_SWAP_CHAIN_DESC1 description;
	IDXGISwapChain1 *swap_chain = NULL;
	HRESULT result;

	memset(&description, 0, sizeof(description));
	description.Width = renderer->width;
	description.Height = renderer->height;
	description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	description.SampleDesc.Count = 1u;
	description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	description.BufferCount = SILK_RENDERER_BACK_BUFFER_COUNT;
	description.Scaling = DXGI_SCALING_STRETCH;
	description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
	description.AlphaMode = DXGI_ALPHA_MODE_IGNORE;

	result = IDXGIFactory2_CreateSwapChainForHwnd(
		renderer->factory,
		(IUnknown *)renderer->command_queue,
		renderer->window,
		&description,
		NULL,
		NULL,
		&swap_chain);
	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "IDXGIFactory2::CreateSwapChainForHwnd", result);
		return 0;
	}

	result = IUnknown_QueryInterface(
		(IUnknown *)swap_chain,
		&IID_IDXGISwapChain3,
		(void **)&renderer->swap_chain);

	SILK_RENDERER_RELEASE(swap_chain);

	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "IDXGISwapChain1::QueryInterface(IDXGISwapChain3)", result);
		return 0;
	}

	result = IDXGIFactory2_MakeWindowAssociation(renderer->factory, renderer->window, DXGI_MWA_NO_ALT_ENTER);
	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "IDXGIFactory2::MakeWindowAssociation", result);
		return 0;
	}

	return 1;
}

static int silk_renderer_create_render_targets(SilkRenderer *renderer)
{
	D3D12_DESCRIPTOR_HEAP_DESC heap_description;
	D3D12_CPU_DESCRIPTOR_HANDLE handle;
	HRESULT result;
	UINT index;

	memset(&heap_description, 0, sizeof(heap_description));
	heap_description.NumDescriptors = SILK_RENDERER_BACK_BUFFER_COUNT;
	heap_description.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
	heap_description.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
	heap_description.NodeMask = 0u;

	result = ID3D12Device_CreateDescriptorHeap(
		renderer->device,
		&heap_description,
		&IID_ID3D12DescriptorHeap,
		(void **)&renderer->rtv_heap);
	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "ID3D12Device::CreateDescriptorHeap(RTV)", result);
		return 0;
	}

	renderer->rtv_descriptor_size =
		ID3D12Device_GetDescriptorHandleIncrementSize(renderer->device, D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
	handle = ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(renderer->rtv_heap);

	for (index = 0u; index < SILK_RENDERER_BACK_BUFFER_COUNT; index++)
	{
		result = IDXGISwapChain3_GetBuffer(
			renderer->swap_chain,
			index,
			&IID_ID3D12Resource,
			(void **)&renderer->render_targets[index]);
		if (FAILED(result))
		{
			silk_renderer_set_error(renderer, "IDXGISwapChain3::GetBuffer", result);
			return 0;
		}

		ID3D12Device_CreateRenderTargetView(renderer->device, renderer->render_targets[index], NULL, handle);
		handle.ptr += renderer->rtv_descriptor_size;
	}

	if (IDXGISwapChain3_GetCurrentBackBufferIndex(renderer->swap_chain) >= SILK_RENDERER_BACK_BUFFER_COUNT)
	{
		silk_renderer_set_error(renderer, "IDXGISwapChain3 returned an invalid back-buffer index", E_FAIL);
		return 0;
	}

	return 1;
}

static int silk_renderer_enable_debug_layer(SilkRenderer *renderer)
{
	char setting[8];
	DWORD setting_length;
	ID3D12Debug *debug_controller = NULL;
	HRESULT result;

	setting_length = GetEnvironmentVariableA("SILK_D3D12_DEBUG", setting, (DWORD)sizeof(setting));
	if (setting_length == 0u || setting_length >= sizeof(setting) || strcmp(setting, "1") != 0)
	{
		return 1;
	}

	result = D3D12GetDebugInterface(&IID_ID3D12Debug, (void **)&debug_controller);
	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "SILK_D3D12_DEBUG=1; D3D12GetDebugInterface", result);
		return 0;
	}

	ID3D12Debug_EnableDebugLayer(debug_controller);
	SILK_RENDERER_RELEASE(debug_controller);
	return 1;
}

int silk_renderer_init(SilkRenderer *renderer, HWND window, UINT width, UINT height)
{
	if (renderer == NULL || window == NULL || width == 0u || height == 0u)
	{
		return 0;
	}

	memset(renderer, 0, sizeof(*renderer));
	renderer->window = window;
	renderer->width = width;
	renderer->height = height;
	snprintf(renderer->adapter_name, sizeof(renderer->adapter_name), "Not selected");

	if (!silk_renderer_enable_debug_layer(renderer) ||
		!silk_renderer_create_device(renderer) ||
		!silk_renderer_create_command_objects(renderer) ||
		!silk_renderer_create_swap_chain(renderer) ||
		!silk_renderer_create_render_targets(renderer))
	{
		silk_renderer_destroy(renderer);
		return 0;
	}

	renderer->initialized = 1;

	{
		char window_title[256];

		snprintf(
			window_title,
			sizeof(window_title),
			"Silk | %s | D3D12 FL12_2 / SM6.5",
			renderer->adapter_name);
		SetWindowTextA(renderer->window, window_title);
		OutputDebugStringA(window_title);
		OutputDebugStringA("\r\n");
	}

	return 1;
}

int silk_renderer_resize(SilkRenderer *renderer, UINT width, UINT height)
{
	HRESULT result;

	if (renderer == NULL || !renderer->initialized || width == 0u || height == 0u)
	{
		return 0;
	}

	if (renderer->width == width && renderer->height == height)
	{
		return 1;
	}

	if (!silk_renderer_wait_idle(renderer))
	{
		return 0;
	}

	silk_renderer_release_targets(renderer);

	result = IDXGISwapChain3_ResizeBuffers(
		renderer->swap_chain,
		SILK_RENDERER_BACK_BUFFER_COUNT,
		width,
		height,
		DXGI_FORMAT_UNKNOWN,
		0u);
	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "IDXGISwapChain3::ResizeBuffers", result);
		return 0;
	}

	renderer->width = width;
	renderer->height = height;
	memset(renderer->frame_fence_values, 0, sizeof(renderer->frame_fence_values));

	if (!silk_renderer_create_render_targets(renderer))
	{
		return 0;
	}

	return 1;
}

int silk_renderer_draw(SilkRenderer *renderer)
{
	static const float clear_color[4] = {0.012f, 0.015f, 0.020f, 1.0f};
	D3D12_RESOURCE_BARRIER barrier;
	D3D12_CPU_DESCRIPTOR_HANDLE render_target_handle;
	ID3D12CommandList *command_lists[1];
	UINT frame_index;
	UINT64 fence_value;
	HRESULT result;

	if (renderer == NULL || !renderer->initialized)
	{
		return 0;
	}

	frame_index = IDXGISwapChain3_GetCurrentBackBufferIndex(renderer->swap_chain);
	if (frame_index >= SILK_RENDERER_BACK_BUFFER_COUNT)
	{
		silk_renderer_set_error(renderer, "IDXGISwapChain3 returned an invalid frame index", E_FAIL);
		return 0;
	}

	if (!silk_renderer_wait_for_fence(renderer, renderer->frame_fence_values[frame_index]))
	{
		return 0;
	}

	result = ID3D12CommandAllocator_Reset(renderer->command_allocators[frame_index]);
	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "ID3D12CommandAllocator::Reset", result);
		return 0;
	}

	result = ID3D12GraphicsCommandList_Reset(
		renderer->command_list,
		renderer->command_allocators[frame_index],
		NULL);
	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "ID3D12GraphicsCommandList::Reset", result);
		return 0;
	}

	memset(&barrier, 0, sizeof(barrier));
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	barrier.Transition.pResource = renderer->render_targets[frame_index];
	barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;

	ID3D12GraphicsCommandList_ResourceBarrier(renderer->command_list, 1u, &barrier);

	render_target_handle = ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(renderer->rtv_heap);
	render_target_handle.ptr += (SIZE_T)frame_index * renderer->rtv_descriptor_size;

	ID3D12GraphicsCommandList_OMSetRenderTargets(
		renderer->command_list,
		1u,
		&render_target_handle,
		FALSE,
		NULL);
	ID3D12GraphicsCommandList_ClearRenderTargetView(
		renderer->command_list,
		render_target_handle,
		clear_color,
		0u,
		NULL);

	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
	ID3D12GraphicsCommandList_ResourceBarrier(renderer->command_list, 1u, &barrier);

	result = ID3D12GraphicsCommandList_Close(renderer->command_list);
	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "ID3D12GraphicsCommandList::Close", result);
		return 0;
	}

	command_lists[0] = (ID3D12CommandList *)renderer->command_list;
	ID3D12CommandQueue_ExecuteCommandLists(renderer->command_queue, 1u, command_lists);

	result = IDXGISwapChain3_Present(renderer->swap_chain, 1u, 0u);
	if (FAILED(result))
	{
		HRESULT removed_reason = ID3D12Device_GetDeviceRemovedReason(renderer->device);

		silk_renderer_set_error(renderer, "IDXGISwapChain3::Present", result);
		if (FAILED(removed_reason))
		{
			char detail[160];
			snprintf(detail, sizeof(detail), "Device removal reason: 0x%08lX\r\n", (unsigned long)removed_reason);
			OutputDebugStringA(detail);
		}
		return 0;
	}

	fence_value = ++renderer->next_fence_value;
	result = ID3D12CommandQueue_Signal(renderer->command_queue, renderer->fence, fence_value);
	if (FAILED(result))
	{
		silk_renderer_set_error(renderer, "ID3D12CommandQueue::Signal after frame submission", result);
		return 0;
	}

	renderer->frame_fence_values[frame_index] = fence_value;
	return 1;
}

const char *silk_renderer_get_error(const SilkRenderer *renderer)
{
	if (renderer == NULL || renderer->error_message[0] == '\0')
	{
		return "Unknown Direct3D 12 error.";
	}

	return renderer->error_message;
}

void silk_renderer_destroy(SilkRenderer *renderer)
{
	UINT index;

	if (renderer == NULL)
	{
		return;
	}

	if (renderer->initialized)
	{
		(void)silk_renderer_wait_idle(renderer);
	}

	silk_renderer_release_targets(renderer);
	SILK_RENDERER_RELEASE(renderer->rtv_heap);
	SILK_RENDERER_RELEASE(renderer->swap_chain);
	SILK_RENDERER_RELEASE(renderer->command_list);

	for (index = 0u; index < SILK_RENDERER_BACK_BUFFER_COUNT; index++)
	{
		SILK_RENDERER_RELEASE(renderer->command_allocators[index]);
	}

	SILK_RENDERER_RELEASE(renderer->fence);
	SILK_RENDERER_RELEASE(renderer->command_queue);
	SILK_RENDERER_RELEASE(renderer->device);
	SILK_RENDERER_RELEASE(renderer->adapter);
	SILK_RENDERER_RELEASE(renderer->factory);

	if (renderer->fence_event != NULL)
	{
		CloseHandle(renderer->fence_event);
		renderer->fence_event = NULL;
	}

	renderer->initialized = 0;
}
