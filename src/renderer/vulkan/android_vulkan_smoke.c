#define _POSIX_C_SOURCE 200809L
#define VK_USE_PLATFORM_ANDROID_KHR

#include "android_vulkan_smoke.h"
#include "scene_frame_uniform.h"
#include "scene_pipeline_layout.h"
#include "scene_graphics_pipeline.h"
#include "scene_shader_modules.h"
#include "scene_geometry_pack.h"
#include "scene_gpu_geometry.h"
#include "scene_frame_slots.h"
#include "scene_frame_resources.h"
#include "scene_texture_upload.h"

#include <android/log.h>
#include <vulkan/vulkan.h>

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#ifndef SILK_DEBUG
#define SILK_DEBUG 0
#endif

#if SILK_DEBUG
#include "android_debug_log.h"
#include "android_image_decode.h"
#endif

#define SILK_ANDROID_VULKAN_LOG_TAG "SilkVulkanSmoke"
#define SILK_ANDROID_VULKAN_DEBUG_SAMPLE_COUNT 120u
#define SILK_ANDROID_VULKAN_TIMESTAMP_QUERY_COUNT 4u
#define SILK_ANDROID_VULKAN_GPU_SCOPE_COUNT 2u
#define SILK_ANDROID_VULKAN_HOSIERY_PREVIEW_COVERAGE_PROXY 0.50f
#define SILK_ANDROID_VULKAN_HOSIERY_YARN_TRANSMISSION_PREVIEW_PROXY 0.0f
/* Uncalibrated visual starting points; not measured 120D material constants. */
#define SILK_ANDROID_VULKAN_HOSIERY_ROUGHNESS_WALE 0.34f
#define SILK_ANDROID_VULKAN_HOSIERY_ROUGHNESS_COURSE 0.48f

typedef struct SilkAndroidVulkanSmoke
{
	ANativeWindow *window;
	VkInstance instance;
	VkSurfaceKHR surface;
	VkPhysicalDevice physical_device;
	VkDevice device;
	SilkVkSceneShaderModules scene_shader_modules;
	SilkVkSceneGpuGeometry scene_gpu_geometry[SILK_VK_FRAME_SLOT_COUNT];
	SilkVkScenePipelineLayout scene_pipeline_layout;
	VkPipeline scene_graphics_pipeline;
	SilkVkSceneHosieryPipelines hosiery_pipelines;
	VkQueue queue;
	uint32_t queue_family_index;
	uint32_t present_queue_family_index;
	VkQueue present_queue;
	VkSwapchainKHR swapchain;
	VkFormat format;
	VkColorSpaceKHR color_space;
	VkExtent2D extent;
	uint32_t image_count;
	VkImage *images;
	VkImageView *image_views;
	VkImage *depth_images;
	VkDeviceMemory *depth_memories;
	VkImageView *depth_image_views;
	VkFormat depth_format;
	VkRenderPass render_pass;
	VkFramebuffer *framebuffers;
	SilkVkFrameSlots frame_slots;
	SilkVkSceneFrameResources scene_frame_resources;
#if SILK_DEBUG
	SilkVkSceneTexture pending_texture_upload;
#endif
#if SILK_DEBUG
	VkQueryPool timestamp_query_pools[SILK_VK_FRAME_SLOT_COUNT];
	uint64_t timestamp_samples[SILK_ANDROID_VULKAN_GPU_SCOPE_COUNT][SILK_ANDROID_VULKAN_DEBUG_SAMPLE_COUNT];
	uint32_t timestamp_sample_count[SILK_ANDROID_VULKAN_GPU_SCOPE_COUNT];
	uint32_t timestamp_dropped_count[SILK_ANDROID_VULKAN_GPU_SCOPE_COUNT];
	uint32_t timestamp_valid_bits;
	double timestamp_period_ns;
	int timestamp_queries_enabled;
	int timestamp_query_pending[SILK_VK_FRAME_SLOT_COUNT];
#endif
	int device_lost;
	int swapchain_dirty;
	VkResult swapchain_status;
} SilkAndroidVulkanSmoke;

static SilkAndroidVulkanSmoke silk_android_vulkan_smoke;

#if SILK_DEBUG
static void silk_android_vulkan_log_output_contract(void)
{
	char message[128];
	const int written = snprintf(
		message,
		sizeof(message),
		"SWAPCHAIN_OUTPUT_CONTRACT format=%d color_space=%d",
		(int)silk_android_vulkan_smoke.format,
		(int)silk_android_vulkan_smoke.color_space);

	if (written > 0 && (size_t)written < sizeof(message))
	{
		silk_android_debug_log_event(message);
	}
}
#endif

static const char *silk_android_vulkan_result_name(VkResult result)
{
	switch (result)
	{
	case VK_SUCCESS: return "VK_SUCCESS";
	case VK_NOT_READY: return "VK_NOT_READY";
	case VK_TIMEOUT: return "VK_TIMEOUT";
	case VK_INCOMPLETE: return "VK_INCOMPLETE";
	case VK_SUBOPTIMAL_KHR: return "VK_SUBOPTIMAL_KHR";
	case VK_ERROR_OUT_OF_HOST_MEMORY: return "VK_ERROR_OUT_OF_HOST_MEMORY";
	case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
	case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
	case VK_ERROR_DEVICE_LOST: return "VK_ERROR_DEVICE_LOST";
	case VK_ERROR_LAYER_NOT_PRESENT: return "VK_ERROR_LAYER_NOT_PRESENT";
	case VK_ERROR_EXTENSION_NOT_PRESENT: return "VK_ERROR_EXTENSION_NOT_PRESENT";
	case VK_ERROR_FEATURE_NOT_PRESENT: return "VK_ERROR_FEATURE_NOT_PRESENT";
	case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
	case VK_ERROR_SURFACE_LOST_KHR: return "VK_ERROR_SURFACE_LOST_KHR";
	case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR: return "VK_ERROR_NATIVE_WINDOW_IN_USE_KHR";
	case VK_ERROR_OUT_OF_DATE_KHR: return "VK_ERROR_OUT_OF_DATE_KHR";
	default: return "VK_RESULT_UNKNOWN";
	}
}

static void silk_android_vulkan_log_result(const char *operation, VkResult result)
{
	__android_log_print(
		result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR ? ANDROID_LOG_INFO : ANDROID_LOG_ERROR,
		SILK_ANDROID_VULKAN_LOG_TAG,
		"%s: %s (%d).",
		operation,
		silk_android_vulkan_result_name(result),
		result);
}

#if SILK_DEBUG
static void silk_android_vulkan_texture_upload_smoke(void)
{
	static const uint8_t pixels[20] = {
		0xffu, 0x00u, 0x00u, 0xffu,
		0x00u, 0xffu, 0x00u, 0xffu,
		0xeeu, 0xeeu, 0xeeu, 0xeeu,
		0x00u, 0x00u, 0xffu, 0xffu,
		0xffu, 0xffu, 0xffu, 0xffu
	};
	const SilkVkSceneTexturePixels source = {
		.pixels = pixels,
		.pixel_size_bytes = sizeof(pixels),
		.row_stride_bytes = 12u,
		.width = 2u,
		.height = 2u,
		.format = VK_FORMAT_R8G8B8A8_UNORM
	};
	SilkVkSceneTexture texture = {0};
	VkResult result;
	VkResult cleanup_result;
	int pending_cleanup = 0;
	char message[160];
	int written;

	if (silk_android_vulkan_smoke.pending_texture_upload.device != VK_NULL_HANDLE)
	{
		__android_log_write(
			ANDROID_LOG_FATAL,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"Texture upload smoke cannot replace an existing pending owner.");
		silk_android_debug_log_event(
			"TEXTURE_UPLOAD_SMOKE status=blocked reason=pending-owner");
		return;
	}

	result = silk_vk_scene_texture_create(
		silk_android_vulkan_smoke.physical_device,
		silk_android_vulkan_smoke.device,
		silk_android_vulkan_smoke.queue,
		silk_android_vulkan_smoke.queue_family_index,
		&source,
		&texture);
	if (result == VK_SUCCESS &&
		(texture.view == VK_NULL_HANDLE ||
		 texture.layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL))
	{
		result = VK_ERROR_INITIALIZATION_FAILED;
	}

	if (texture.device != VK_NULL_HANDLE)
	{
		cleanup_result = silk_vk_scene_texture_destroy(&texture);
		if (cleanup_result != VK_SUCCESS)
		{
			silk_android_vulkan_smoke.pending_texture_upload = texture;
			texture = (SilkVkSceneTexture){0};
			pending_cleanup = 1;
			if (result == VK_SUCCESS)
				result = cleanup_result;
		}
	}

	if (result == VK_SUCCESS)
	{
		written = snprintf(
			message,
			sizeof(message),
			"TEXTURE_UPLOAD_SMOKE status=success extent=2x2 format=%d row_stride=12",
			(int)source.format);
	}
	else
	{
		silk_android_vulkan_log_result("Debug texture-upload smoke", result);
		written = snprintf(
			message,
			sizeof(message),
			"TEXTURE_UPLOAD_SMOKE status=failed result=%d pending_cleanup=%d",
			(int)result,
			pending_cleanup);
	}

	if (written > 0 && (size_t)written < sizeof(message))
		silk_android_debug_log_event(message);
}
#endif

#if SILK_DEBUG
static void silk_android_vulkan_texture_asset_upload_smoke(AAssetManager *asset_manager)
{
	static const char asset_path[] = "textures/rgba8_upload_probe.png";
	static const uint8_t expected_rgba[16] = {
		0xffu, 0x00u, 0x00u, 0xffu,
		0x00u, 0xffu, 0x00u, 0xffu,
		0x00u, 0x00u, 0x00u, 0xffu,
		0xffu, 0xffu, 0xffu, 0xffu
	};
	static const uint8_t expected_bgra[16] = {
		0x00u, 0x00u, 0xffu, 0xffu,
		0x00u, 0xffu, 0x00u, 0xffu,
		0x00u, 0x00u, 0x00u, 0xffu,
		0xffu, 0xffu, 0xffu, 0xffu
	};
	const SilkAndroidImageDecodeLimits limits = {
		.max_encoded_size_bytes = 4096u,
		.max_width = 2u,
		.max_height = 2u,
		.max_decoded_size_bytes = 64u
	};
	AAsset *asset = NULL;
	SilkAndroidDecodedImage decoded = {0};
	SilkVkSceneTexturePixels source = {0};
	SilkVkSceneTexture texture = {0};
	SilkAndroidImageDecodeResult decode_result = SILK_ANDROID_IMAGE_DECODE_INVALID_ARGUMENT;
	VkResult upload_result = VK_ERROR_INITIALIZATION_FAILED;
	VkResult cleanup_result;
	int decoder_status = 0;
	int upload_attempted = 0;
	int pending_cleanup = 0;
	int rgba_match = 0;
	int bgra_match = 0;
	int pixel_bytes_observed = 0;
	int32_t decoded_data_space = 0;
	size_t decoded_row_stride = 0u;
	VkFormat decoded_format = VK_FORMAT_UNDEFINED;
	uint8_t observed_pixel[4] = {0u, 0u, 0u, 0u};
	const char *decoded_channel_order = "unknown";
	const char *failure_stage = "asset-manager";
	char message[224];
	int written;

	if (silk_android_vulkan_smoke.pending_texture_upload.device != VK_NULL_HANDLE)
	{
		__android_log_write(
			ANDROID_LOG_WARN,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"AAsset texture-upload smoke cannot replace an existing pending owner.");
		silk_android_debug_log_event(
			"TEXTURE_ASSET_UPLOAD_SMOKE status=blocked reason=pending-owner");
		return;
	}

	if (asset_manager == NULL)
		goto cleanup;

	asset = AAssetManager_open(asset_manager, asset_path, AASSET_MODE_BUFFER);
	if (asset == NULL)
	{
		failure_stage = "asset-open";
		goto cleanup;
	}

	decode_result = silk_android_image_decode_asset(asset, &limits, &decoded, &decoder_status);
	AAsset_close(asset);
	asset = NULL;
	if (decode_result != SILK_ANDROID_IMAGE_DECODE_SUCCESS)
	{
		failure_stage = "image-decode";
		goto cleanup;
	}

	failure_stage = "decoded-image-contract";
	if (decoded.width != 2u ||
		decoded.height != 2u ||
		decoded.pixels == NULL ||
		decoded.row_stride_bytes < 8u ||
		decoded.row_stride_bytes > SIZE_MAX / 2u ||
		decoded.pixel_size_bytes < decoded.row_stride_bytes * 2u ||
		decoded.has_alpha ||
		!decoded.pixels_are_unpremultiplied)
	{
		goto cleanup;
	}

	failure_stage = "decoded-pixel-values";
	rgba_match =
		memcmp(decoded.pixels, expected_rgba, 8u) == 0 &&
		memcmp(decoded.pixels + decoded.row_stride_bytes, expected_rgba + 8u, 8u) == 0;
	bgra_match =
		memcmp(decoded.pixels, expected_bgra, 8u) == 0 &&
		memcmp(decoded.pixels + decoded.row_stride_bytes, expected_bgra + 8u, 8u) == 0;
	if (rgba_match && !bgra_match)
	{
		decoded_format = VK_FORMAT_R8G8B8A8_UNORM;
		decoded_channel_order = "rgba";
	}
	else if (bgra_match && !rgba_match)
	{
		decoded_format = VK_FORMAT_B8G8R8A8_UNORM;
		decoded_channel_order = "bgra";
	}
	else
	{
		memcpy(observed_pixel, decoded.pixels, sizeof(observed_pixel));
		pixel_bytes_observed = 1;
		decoded_channel_order = "unrecognized";
		goto cleanup;
	}

	decoded_data_space = decoded.data_space;
	decoded_row_stride = decoded.row_stride_bytes;
	source.pixels = decoded.pixels;
	source.pixel_size_bytes = decoded.pixel_size_bytes;
	source.row_stride_bytes = decoded.row_stride_bytes;
	source.width = decoded.width;
	source.height = decoded.height;
	source.format = decoded_format;

	failure_stage = "vulkan-upload";
	upload_attempted = 1;
	upload_result = silk_vk_scene_texture_create(
		silk_android_vulkan_smoke.physical_device,
		silk_android_vulkan_smoke.device,
		silk_android_vulkan_smoke.queue,
		silk_android_vulkan_smoke.queue_family_index,
		&source,
		&texture);
	if (upload_result != VK_SUCCESS)
		goto cleanup;

	failure_stage = "uploaded-image-contract";
	if (texture.device == VK_NULL_HANDLE ||
		texture.view == VK_NULL_HANDLE ||
		texture.layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
	{
		upload_result = VK_ERROR_INITIALIZATION_FAILED;
		goto cleanup;
	}
	failure_stage = NULL;

cleanup:
	if (asset != NULL)
		AAsset_close(asset);
	silk_android_image_release(&decoded);

	if (texture.device != VK_NULL_HANDLE)
	{
		cleanup_result = silk_vk_scene_texture_destroy(&texture);
		if (cleanup_result != VK_SUCCESS)
		{
			silk_android_vulkan_smoke.pending_texture_upload = texture;
			texture = (SilkVkSceneTexture){0};
			pending_cleanup = 1;
			if (upload_result == VK_SUCCESS)
			{
				upload_result = cleanup_result;
				failure_stage = "texture-cleanup";
			}
		}
	}

	if (upload_result == VK_SUCCESS && failure_stage == NULL && !pending_cleanup)
	{
		written = snprintf(
			message,
			sizeof(message),
			"TEXTURE_ASSET_UPLOAD_SMOKE status=success extent=2x2 format=%d channel_order=%s dataspace=%d row_stride=%zu",
			(int)source.format,
			decoded_channel_order,
			(int)decoded_data_space,
			decoded_row_stride);
	}
	else
	{
		__android_log_print(
			ANDROID_LOG_WARN,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"AAsset texture-upload smoke failed at %s (decode=%d decoder=%d upload_attempted=%d vk=%d pending_cleanup=%d).",
			failure_stage != NULL ? failure_stage : "unknown",
			(int)decode_result,
			decoder_status,
			upload_attempted,
			(int)upload_result,
			pending_cleanup);
		written = snprintf(
			message,
			sizeof(message),
			"TEXTURE_ASSET_UPLOAD_SMOKE status=failed stage=%s decode=%d decoder=%d upload_attempted=%d vk=%d pending_cleanup=%d channel_order=%s pixel_bytes_observed=%d pixel0=%02x%02x%02x%02x",
			failure_stage != NULL ? failure_stage : "unknown",
			(int)decode_result,
			decoder_status,
			upload_attempted,
			(int)upload_result,
			pending_cleanup,
			decoded_channel_order,
			pixel_bytes_observed,
			(unsigned int)observed_pixel[0],
			(unsigned int)observed_pixel[1],
			(unsigned int)observed_pixel[2],
			(unsigned int)observed_pixel[3]);
	}

	if (written > 0 && (size_t)written < sizeof(message))
		silk_android_debug_log_event(message);
}
#endif

static int silk_android_vulkan_has_instance_extension(const char *name)
{
	VkExtensionProperties *extensions = NULL;
	uint32_t count = 0;
	uint32_t index;
	int found = 0;
	VkResult result;

	result = vkEnumerateInstanceExtensionProperties(NULL, &count, NULL);
	if (result != VK_SUCCESS || count == 0)
	{
		return 0;
	}

	extensions = (VkExtensionProperties *)calloc(count, sizeof(*extensions));
	if (extensions == NULL)
	{
		return 0;
	}

	result = vkEnumerateInstanceExtensionProperties(NULL, &count, extensions);
	if (result == VK_SUCCESS)
	{
		for (index = 0; index < count; ++index)
		{
			if (strcmp(extensions[index].extensionName, name) == 0)
			{
				found = 1;
				break;
			}
		}
	}

	free(extensions);
	return found;
}

static int silk_android_vulkan_has_device_extension(VkPhysicalDevice device, const char *name)
{
	VkExtensionProperties *extensions = NULL;
	uint32_t count = 0;
	uint32_t index;
	int found = 0;
	VkResult result;

	result = vkEnumerateDeviceExtensionProperties(device, NULL, &count, NULL);
	if (result != VK_SUCCESS || count == 0)
	{
		return 0;
	}

	extensions = (VkExtensionProperties *)calloc(count, sizeof(*extensions));
	if (extensions == NULL)
	{
		return 0;
	}

	result = vkEnumerateDeviceExtensionProperties(device, NULL, &count, extensions);
	if (result == VK_SUCCESS)
	{
		for (index = 0; index < count; ++index)
		{
			if (strcmp(extensions[index].extensionName, name) == 0)
			{
				found = 1;
				break;
			}
		}
	}

	free(extensions);
	return found;
}

static int silk_android_vulkan_create_instance(void)
{
	static const char *const extensions[] = {
		VK_KHR_SURFACE_EXTENSION_NAME,
		VK_KHR_ANDROID_SURFACE_EXTENSION_NAME
	};
	PFN_vkEnumerateInstanceVersion enumerate_version;
	uint32_t loader_version = VK_API_VERSION_1_0;
	VkApplicationInfo application_info;
	VkInstanceCreateInfo create_info;
	VkResult result;

	enumerate_version = (PFN_vkEnumerateInstanceVersion)vkGetInstanceProcAddr(
		VK_NULL_HANDLE,
		"vkEnumerateInstanceVersion");
	if (enumerate_version == NULL)
	{
		__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_VULKAN_LOG_TAG, "Vulkan loader does not expose vkEnumerateInstanceVersion; Vulkan 1.1 cannot be confirmed.");
		return 0;
	}

	result = enumerate_version(&loader_version);
	if (result != VK_SUCCESS || loader_version < VK_API_VERSION_1_1)
	{
		silk_android_vulkan_log_result("Vulkan 1.1 loader version query", result);
		__android_log_print(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"Vulkan 1.1 loader required; reported version=%u.%u.%u.",
			VK_API_VERSION_MAJOR(loader_version),
			VK_API_VERSION_MINOR(loader_version),
			VK_API_VERSION_PATCH(loader_version));
		return 0;
	}

	if (!silk_android_vulkan_has_instance_extension(extensions[0]) ||
		!silk_android_vulkan_has_instance_extension(extensions[1]))
	{
		__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_VULKAN_LOG_TAG, "Required VK_KHR_surface or VK_KHR_android_surface instance extension is unavailable.");
		return 0;
	}

	memset(&application_info, 0, sizeof(application_info));
	application_info.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	application_info.pApplicationName = "Silk Android Vulkan surface smoke";
	application_info.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
	application_info.pEngineName = "Silk";
	application_info.engineVersion = VK_MAKE_VERSION(0, 1, 0);
	application_info.apiVersion = VK_API_VERSION_1_1;

	memset(&create_info, 0, sizeof(create_info));
	create_info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
	create_info.pApplicationInfo = &application_info;
	create_info.enabledExtensionCount = (uint32_t)(sizeof(extensions) / sizeof(extensions[0]));
	create_info.ppEnabledExtensionNames = extensions;

	result = vkCreateInstance(&create_info, NULL, &silk_android_vulkan_smoke.instance);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkCreateInstance", result);
		return 0;
	}

	return 1;
}

static int silk_android_vulkan_create_surface(void)
{
	PFN_vkCreateAndroidSurfaceKHR create_surface;
	VkAndroidSurfaceCreateInfoKHR create_info;
	VkResult result;

	create_surface = (PFN_vkCreateAndroidSurfaceKHR)vkGetInstanceProcAddr(
		silk_android_vulkan_smoke.instance,
		"vkCreateAndroidSurfaceKHR");
	if (create_surface == NULL)
	{
		__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_VULKAN_LOG_TAG, "vkCreateAndroidSurfaceKHR is unavailable.");
		return 0;
	}

	memset(&create_info, 0, sizeof(create_info));
	create_info.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
	create_info.window = silk_android_vulkan_smoke.window;

	result = create_surface(
		silk_android_vulkan_smoke.instance,
		&create_info,
		NULL,
		&silk_android_vulkan_smoke.surface);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkCreateAndroidSurfaceKHR", result);
		return 0;
	}

	return 1;
}

static int silk_android_vulkan_select_physical_device(void)
{
	VkPhysicalDevice *devices = NULL;
	uint32_t device_count = 0;
	uint32_t device_index;
	VkResult result;
	int selected = 0;

	result = vkEnumeratePhysicalDevices(silk_android_vulkan_smoke.instance, &device_count, NULL);
	if (result != VK_SUCCESS || device_count == 0)
	{
		silk_android_vulkan_log_result("vkEnumeratePhysicalDevices(count)", result);
		return 0;
	}

	devices = (VkPhysicalDevice *)calloc(device_count, sizeof(*devices));
	if (devices == NULL)
	{
		__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_VULKAN_LOG_TAG, "Physical-device array allocation failed.");
		return 0;
	}

	result = vkEnumeratePhysicalDevices(silk_android_vulkan_smoke.instance, &device_count, devices);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkEnumeratePhysicalDevices(data)", result);
		free(devices);
		return 0;
	}

	for (device_index = 0; device_index < device_count && !selected; ++device_index)
	{
		VkPhysicalDeviceProperties properties;
		VkQueueFamilyProperties *queues = NULL;
		uint32_t queue_count = 0;
		uint32_t queue_index;

		vkGetPhysicalDeviceProperties(devices[device_index], &properties);
		if (properties.apiVersion < VK_API_VERSION_1_1 ||
			!silk_android_vulkan_has_device_extension(devices[device_index], VK_KHR_SWAPCHAIN_EXTENSION_NAME))
		{
			continue;
		}

		vkGetPhysicalDeviceQueueFamilyProperties(devices[device_index], &queue_count, NULL);
		if (queue_count == 0)
		{
			continue;
		}

		queues = (VkQueueFamilyProperties *)calloc(queue_count, sizeof(*queues));
		if (queues == NULL)
		{
			continue;
		}

		vkGetPhysicalDeviceQueueFamilyProperties(devices[device_index], &queue_count, queues);
		{
			uint32_t graphics_index = UINT32_MAX;
			uint32_t present_index = UINT32_MAX;

			for (queue_index = 0; queue_index < queue_count; ++queue_index)
			{
				VkBool32 present_supported = VK_FALSE;

				if (queues[queue_index].queueCount == 0)
				{
					continue;
				}

				if (graphics_index == UINT32_MAX &&
					(queues[queue_index].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0)
				{
					graphics_index = queue_index;
				}

				result = vkGetPhysicalDeviceSurfaceSupportKHR(
					devices[device_index],
					queue_index,
					silk_android_vulkan_smoke.surface,
					&present_supported);
				if (result == VK_SUCCESS && present_supported == VK_TRUE &&
					present_index == UINT32_MAX)
				{
					present_index = queue_index;
				}
			}

			if (graphics_index != UINT32_MAX && present_index != UINT32_MAX)
			{
				silk_android_vulkan_smoke.physical_device = devices[device_index];
				silk_android_vulkan_smoke.queue_family_index = graphics_index;
				silk_android_vulkan_smoke.present_queue_family_index = present_index;
				selected = 1;
			}
		}

		free(queues);
	}

	free(devices);
	if (!selected)
	{
		__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_VULKAN_LOG_TAG, "No Vulkan 1.1 physical device has VK_KHR_swapchain and a graphics queue that can present to the Android surface.");
		return 0;
	}

	{
		VkPhysicalDeviceProperties properties;
		vkGetPhysicalDeviceProperties(silk_android_vulkan_smoke.physical_device, &properties);
		__android_log_print(
			ANDROID_LOG_INFO,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"Selected GPU: %s; vendor=0x%04x device=0x%04x API=%u.%u.%u driver=0x%08x graphicsQueue=%u presentQueue=%u.",
			properties.deviceName,
			properties.vendorID,
			properties.deviceID,
			VK_API_VERSION_MAJOR(properties.apiVersion),
			VK_API_VERSION_MINOR(properties.apiVersion),
			VK_API_VERSION_PATCH(properties.apiVersion),
			properties.driverVersion,
			silk_android_vulkan_smoke.queue_family_index,
			silk_android_vulkan_smoke.present_queue_family_index);
	}

	return 1;
}

static int silk_android_vulkan_create_device(void)
{
	static const char *const extensions[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
	const float queue_priorities[] = { 1.0f };
	VkDeviceQueueCreateInfo queue_infos[2];
	uint32_t queue_info_count = 1;
	VkPhysicalDeviceFeatures features;
	VkDeviceCreateInfo create_info;
	VkResult result;

	memset(queue_infos, 0, sizeof(queue_infos));
	queue_infos[0].sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
	queue_infos[0].queueFamilyIndex = silk_android_vulkan_smoke.queue_family_index;
	queue_infos[0].queueCount = 1;
	queue_infos[0].pQueuePriorities = queue_priorities;

	if (silk_android_vulkan_smoke.present_queue_family_index !=
		silk_android_vulkan_smoke.queue_family_index)
	{
		queue_info_count = 2;
		queue_infos[1].sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
		queue_infos[1].queueFamilyIndex = silk_android_vulkan_smoke.present_queue_family_index;
		queue_infos[1].queueCount = 1;
		queue_infos[1].pQueuePriorities = queue_priorities;
	}

	memset(&features, 0, sizeof(features));
	memset(&create_info, 0, sizeof(create_info));
	create_info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
	create_info.queueCreateInfoCount = queue_info_count;
	create_info.pQueueCreateInfos = queue_infos;
	create_info.enabledExtensionCount = (uint32_t)(sizeof(extensions) / sizeof(extensions[0]));
	create_info.ppEnabledExtensionNames = extensions;
	create_info.pEnabledFeatures = &features;

	result = vkCreateDevice(
		silk_android_vulkan_smoke.physical_device,
		&create_info,
		NULL,
		&silk_android_vulkan_smoke.device);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkCreateDevice", result);
		return 0;
	}

	vkGetDeviceQueue(
		silk_android_vulkan_smoke.device,
		silk_android_vulkan_smoke.queue_family_index,
		0,
		&silk_android_vulkan_smoke.queue);
	vkGetDeviceQueue(
		silk_android_vulkan_smoke.device,
		silk_android_vulkan_smoke.present_queue_family_index,
		0,
		&silk_android_vulkan_smoke.present_queue);
	return 1;
}

static int silk_android_vulkan_choose_surface_format(
	VkPhysicalDevice physical_device,
	const VkSurfaceFormatKHR *formats,
	uint32_t format_count,
	VkSurfaceFormatKHR *selected)
{
	static const VkFormat candidates[] = {
		VK_FORMAT_B8G8R8A8_SRGB,
		VK_FORMAT_R8G8B8A8_SRGB
	};
	static const VkFormatFeatureFlags required_features =
		VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT |
		VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT;
	uint32_t candidate_index;

	if (physical_device == VK_NULL_HANDLE ||
		formats == NULL || format_count == 0 || selected == NULL)
	{
		return 0;
	}

	for (candidate_index = 0;
		candidate_index < (uint32_t)(sizeof(candidates) / sizeof(candidates[0]));
		++candidate_index)
	{
		uint32_t index;
		int surface_pair_supported = 0;
		VkFormatProperties properties;

		for (index = 0; index < format_count; ++index)
		{
			if (formats[index].colorSpace != VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
			{
				continue;
			}

			if (formats[index].format == candidates[candidate_index] ||
				(format_count == 1 && formats[index].format == VK_FORMAT_UNDEFINED))
			{
				/*
				 * VK_FORMAT_UNDEFINED was removed from the permitted surface-format
				 * results by the Vulkan 1.1.111 specification update. Accept the
				 * historical one-entry "application chooses" sentinel defensively,
				 * but still choose and validate an actual sRGB blendable format.
				 */
				surface_pair_supported = 1;
				break;
			}
		}

		if (!surface_pair_supported)
		{
			continue;
		}

		vkGetPhysicalDeviceFormatProperties(
			physical_device,
			candidates[candidate_index],
			&properties);
		if ((properties.optimalTilingFeatures & required_features) != required_features)
		{
			continue;
		}

		selected->format = candidates[candidate_index];
		selected->colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
		return 1;
	}

	return 0;
}

static VkCompositeAlphaFlagBitsKHR silk_android_vulkan_choose_composite_alpha(
	VkCompositeAlphaFlagsKHR supported)
{
	static const VkCompositeAlphaFlagBitsKHR candidates[] = {
		VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
		VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
		VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
		VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
	};
	size_t index;

	for (index = 0; index < sizeof(candidates) / sizeof(candidates[0]); ++index)
	{
		if ((supported & candidates[index]) != 0)
		{
			return candidates[index];
		}
	}

	return 0;
}

static void silk_android_vulkan_record_surface_result(VkResult result)
{
	if (result == VK_ERROR_DEVICE_LOST)
	{
		silk_android_vulkan_smoke.device_lost = 1;
	}
	if (result == VK_SUBOPTIMAL_KHR || result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_ERROR_SURFACE_LOST_KHR)
	{
		silk_android_vulkan_smoke.swapchain_status = result;
		silk_android_vulkan_smoke.swapchain_dirty = 1;
	}
}


static int silk_android_vulkan_find_memory_type(
	uint32_t memory_type_bits,
	VkMemoryPropertyFlags preferred_flags,
	uint32_t *memory_type_index)
{
	VkPhysicalDeviceMemoryProperties properties;
	uint32_t index;
	uint32_t selected_index = UINT32_MAX;
	unsigned int selected_score = 0u;

	if (silk_android_vulkan_smoke.physical_device == VK_NULL_HANDLE ||
		memory_type_index == NULL)
	{
		return 0;
	}

	vkGetPhysicalDeviceMemoryProperties(
		silk_android_vulkan_smoke.physical_device,
		&properties);
	for (index = 0u; index < properties.memoryTypeCount; ++index)
	{
		const VkMemoryPropertyFlags flags = properties.memoryTypes[index].propertyFlags;
		unsigned int score = 0u;

		if ((memory_type_bits & (1u << index)) == 0u)
			continue;

		if ((flags & preferred_flags) == preferred_flags)
			score += 2u;
		if ((flags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) != 0u)
			score += 1u;

		if (selected_index == UINT32_MAX || score > selected_score)
		{
			selected_index = index;
			selected_score = score;
		}
	}

	if (selected_index == UINT32_MAX)
		return 0;

	*memory_type_index = selected_index;
	return 1;
}

static int silk_android_vulkan_create_depth_resources(void)
{
	static const VkFormat candidates[] = {
		VK_FORMAT_D32_SFLOAT,
		VK_FORMAT_D24_UNORM_S8_UINT,
		VK_FORMAT_D16_UNORM
	};
	uint32_t candidate_index;
	uint32_t index;
	int format_selected = 0;

	for (candidate_index = 0u;
		candidate_index < (uint32_t)(sizeof(candidates) / sizeof(candidates[0]));
		++candidate_index)
	{
		VkFormatProperties properties;
		vkGetPhysicalDeviceFormatProperties(
			silk_android_vulkan_smoke.physical_device,
			candidates[candidate_index],
			&properties);
		if ((properties.optimalTilingFeatures &
			VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) != 0u)
		{
			silk_android_vulkan_smoke.depth_format = candidates[candidate_index];
			format_selected = 1;
			break;
		}
	}

	if (!format_selected)
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"No optimal-tiling depth attachment format is supported.");
		return 0;
	}

	silk_android_vulkan_smoke.depth_images = (VkImage *)calloc(
		silk_android_vulkan_smoke.image_count,
		sizeof(*silk_android_vulkan_smoke.depth_images));
	silk_android_vulkan_smoke.depth_memories = (VkDeviceMemory *)calloc(
		silk_android_vulkan_smoke.image_count,
		sizeof(*silk_android_vulkan_smoke.depth_memories));
	silk_android_vulkan_smoke.depth_image_views = (VkImageView *)calloc(
		silk_android_vulkan_smoke.image_count,
		sizeof(*silk_android_vulkan_smoke.depth_image_views));
	if (silk_android_vulkan_smoke.depth_images == NULL ||
		silk_android_vulkan_smoke.depth_memories == NULL ||
		silk_android_vulkan_smoke.depth_image_views == NULL)
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"Depth attachment resource arrays could not be allocated.");
		return 0;
	}

	for (index = 0u; index < silk_android_vulkan_smoke.image_count; ++index)
	{
		VkImageCreateInfo image_info;
		VkMemoryRequirements requirements;
		VkMemoryAllocateInfo allocation_info;
		VkImageViewCreateInfo view_info;
		uint32_t memory_type_index;
		VkResult result;

		memset(&image_info, 0, sizeof(image_info));
		image_info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
		image_info.imageType = VK_IMAGE_TYPE_2D;
		image_info.format = silk_android_vulkan_smoke.depth_format;
		image_info.extent.width = silk_android_vulkan_smoke.extent.width;
		image_info.extent.height = silk_android_vulkan_smoke.extent.height;
		image_info.extent.depth = 1u;
		image_info.mipLevels = 1u;
		image_info.arrayLayers = 1u;
		image_info.samples = VK_SAMPLE_COUNT_1_BIT;
		image_info.tiling = VK_IMAGE_TILING_OPTIMAL;
		image_info.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
		image_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
		image_info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

		result = vkCreateImage(
			silk_android_vulkan_smoke.device,
			&image_info,
			NULL,
			&silk_android_vulkan_smoke.depth_images[index]);
		if (result != VK_SUCCESS)
		{
			silk_android_vulkan_log_result("vkCreateImage(depth)", result);
			return 0;
		}

		vkGetImageMemoryRequirements(
			silk_android_vulkan_smoke.device,
			silk_android_vulkan_smoke.depth_images[index],
			&requirements);
		if (requirements.size == 0u ||
			!silk_android_vulkan_find_memory_type(
				requirements.memoryTypeBits,
				VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
				&memory_type_index))
		{
			__android_log_write(
				ANDROID_LOG_ERROR,
				SILK_ANDROID_VULKAN_LOG_TAG,
				"No compatible memory type is available for a depth image.");
			return 0;
		}

		memset(&allocation_info, 0, sizeof(allocation_info));
		allocation_info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
		allocation_info.allocationSize = requirements.size;
		allocation_info.memoryTypeIndex = memory_type_index;
		result = vkAllocateMemory(
			silk_android_vulkan_smoke.device,
			&allocation_info,
			NULL,
			&silk_android_vulkan_smoke.depth_memories[index]);
		if (result != VK_SUCCESS)
		{
			silk_android_vulkan_log_result("vkAllocateMemory(depth)", result);
			return 0;
		}

		result = vkBindImageMemory(
			silk_android_vulkan_smoke.device,
			silk_android_vulkan_smoke.depth_images[index],
			silk_android_vulkan_smoke.depth_memories[index],
			0u);
		if (result != VK_SUCCESS)
		{
			silk_android_vulkan_log_result("vkBindImageMemory(depth)", result);
			return 0;
		}

		memset(&view_info, 0, sizeof(view_info));
		view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
		view_info.image = silk_android_vulkan_smoke.depth_images[index];
		view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
		view_info.format = silk_android_vulkan_smoke.depth_format;
		view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
		view_info.subresourceRange.baseMipLevel = 0u;
		view_info.subresourceRange.levelCount = 1u;
		view_info.subresourceRange.baseArrayLayer = 0u;
		view_info.subresourceRange.layerCount = 1u;
		result = vkCreateImageView(
			silk_android_vulkan_smoke.device,
			&view_info,
			NULL,
			&silk_android_vulkan_smoke.depth_image_views[index]);
		if (result != VK_SUCCESS)
		{
			silk_android_vulkan_log_result("vkCreateImageView(depth)", result);
			return 0;
		}
	}

	__android_log_print(
		ANDROID_LOG_INFO,
		SILK_ANDROID_VULKAN_LOG_TAG,
		"Created per-swapchain-image depth attachments: format=%d images=%u extent=%ux%u.",
		silk_android_vulkan_smoke.depth_format,
		silk_android_vulkan_smoke.image_count,
		silk_android_vulkan_smoke.extent.width,
		silk_android_vulkan_smoke.extent.height);
	return 1;
}

static int silk_android_vulkan_create_swapchain(void)
{
	VkSurfaceCapabilitiesKHR capabilities;
	VkSurfaceFormatKHR *formats = NULL;
	VkSurfaceFormatKHR selected_format;
	VkPresentModeKHR *present_modes = NULL;
	uint32_t format_count = 0;
	uint32_t present_mode_count = 0;
	uint32_t image_count;
	uint32_t index;
	uint32_t queue_family_indices[2];
	VkCompositeAlphaFlagBitsKHR composite_alpha;
	VkSwapchainCreateInfoKHR swapchain_info;
	VkResult result;

	result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
		silk_android_vulkan_smoke.physical_device,
		silk_android_vulkan_smoke.surface,
		&capabilities);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_record_surface_result(result);
		silk_android_vulkan_log_result("vkGetPhysicalDeviceSurfaceCapabilitiesKHR", result);
		return 0;
	}

	if ((capabilities.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) == 0)
	{
		__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_VULKAN_LOG_TAG, "Surface images do not support VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT.");
		return 0;
	}

	result = vkGetPhysicalDeviceSurfaceFormatsKHR(
		silk_android_vulkan_smoke.physical_device,
		silk_android_vulkan_smoke.surface,
		&format_count,
		NULL);
	if (result != VK_SUCCESS || format_count == 0)
	{
		silk_android_vulkan_record_surface_result(result);
		silk_android_vulkan_log_result("vkGetPhysicalDeviceSurfaceFormatsKHR(count)", result);
		return 0;
	}

	formats = (VkSurfaceFormatKHR *)calloc(format_count, sizeof(*formats));
	if (formats == NULL)
	{
		return 0;
	}

	result = vkGetPhysicalDeviceSurfaceFormatsKHR(
		silk_android_vulkan_smoke.physical_device,
		silk_android_vulkan_smoke.surface,
		&format_count,
		formats);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_record_surface_result(result);
		silk_android_vulkan_log_result("vkGetPhysicalDeviceSurfaceFormatsKHR(data)", result);
		free(formats);
		return 0;
	}
	if (!silk_android_vulkan_choose_surface_format(
			silk_android_vulkan_smoke.physical_device,
			formats,
			format_count,
			&selected_format))
	{
		__android_log_print(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"No compatible sRGB nonlinear surface format with optimal color-attachment and blending support (reported pairs=%u).",
			format_count);
		free(formats);
		return 0;
	}
	free(formats);

	result = vkGetPhysicalDeviceSurfacePresentModesKHR(
		silk_android_vulkan_smoke.physical_device,
		silk_android_vulkan_smoke.surface,
		&present_mode_count,
		NULL);
	if (result != VK_SUCCESS || present_mode_count == 0)
	{
		silk_android_vulkan_record_surface_result(result);
		silk_android_vulkan_log_result("vkGetPhysicalDeviceSurfacePresentModesKHR(count)", result);
		return 0;
	}

	present_modes = (VkPresentModeKHR *)calloc(present_mode_count, sizeof(*present_modes));
	if (present_modes == NULL)
	{
		return 0;
	}

	result = vkGetPhysicalDeviceSurfacePresentModesKHR(
		silk_android_vulkan_smoke.physical_device,
		silk_android_vulkan_smoke.surface,
		&present_mode_count,
		present_modes);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_record_surface_result(result);
		silk_android_vulkan_log_result("vkGetPhysicalDeviceSurfacePresentModesKHR(data)", result);
		free(present_modes);
		return 0;
	}

	for (index = 0; index < present_mode_count; ++index)
	{
		if (present_modes[index] == VK_PRESENT_MODE_FIFO_KHR)
		{
			break;
		}
	}
	free(present_modes);
	if (index == present_mode_count)
	{
		__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_VULKAN_LOG_TAG, "Required VK_PRESENT_MODE_FIFO_KHR is unavailable.");
		return 0;
	}

	if (capabilities.currentExtent.width != UINT32_MAX)
	{
		silk_android_vulkan_smoke.extent = capabilities.currentExtent;
	}
	else
	{
		int32_t width = ANativeWindow_getWidth(silk_android_vulkan_smoke.window);
		int32_t height = ANativeWindow_getHeight(silk_android_vulkan_smoke.window);

		if (width <= 0 || height <= 0)
		{
			__android_log_write(ANDROID_LOG_WARN, SILK_ANDROID_VULKAN_LOG_TAG, "Window has zero extent; swapchain creation deferred.");
			return 0;
		}

		silk_android_vulkan_smoke.extent.width = (uint32_t)width;
		silk_android_vulkan_smoke.extent.height = (uint32_t)height;
		if (silk_android_vulkan_smoke.extent.width < capabilities.minImageExtent.width)
		{
			silk_android_vulkan_smoke.extent.width = capabilities.minImageExtent.width;
		}
		if (silk_android_vulkan_smoke.extent.height < capabilities.minImageExtent.height)
		{
			silk_android_vulkan_smoke.extent.height = capabilities.minImageExtent.height;
		}
		if (silk_android_vulkan_smoke.extent.width > capabilities.maxImageExtent.width)
		{
			silk_android_vulkan_smoke.extent.width = capabilities.maxImageExtent.width;
		}
		if (silk_android_vulkan_smoke.extent.height > capabilities.maxImageExtent.height)
		{
			silk_android_vulkan_smoke.extent.height = capabilities.maxImageExtent.height;
		}
	}

	if (silk_android_vulkan_smoke.extent.width == 0 ||
		silk_android_vulkan_smoke.extent.height == 0)
	{
		__android_log_write(ANDROID_LOG_WARN, SILK_ANDROID_VULKAN_LOG_TAG, "Surface extent is zero; swapchain creation deferred.");
		return 0;
	}

	image_count = capabilities.minImageCount + 1U;
	if (capabilities.maxImageCount > 0 && image_count > capabilities.maxImageCount)
	{
		image_count = capabilities.maxImageCount;
	}
	composite_alpha = silk_android_vulkan_choose_composite_alpha(capabilities.supportedCompositeAlpha);
	if (composite_alpha == 0)
	{
		__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_VULKAN_LOG_TAG, "Surface reports no supported composite alpha mode.");
		return 0;
	}

	memset(&swapchain_info, 0, sizeof(swapchain_info));
	swapchain_info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
	swapchain_info.surface = silk_android_vulkan_smoke.surface;
	swapchain_info.minImageCount = image_count;
	swapchain_info.imageFormat = selected_format.format;
	swapchain_info.imageColorSpace = selected_format.colorSpace;
	swapchain_info.imageExtent = silk_android_vulkan_smoke.extent;
	swapchain_info.imageArrayLayers = 1;
	swapchain_info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	if (silk_android_vulkan_smoke.queue_family_index !=
		silk_android_vulkan_smoke.present_queue_family_index)
	{
		queue_family_indices[0] = silk_android_vulkan_smoke.queue_family_index;
		queue_family_indices[1] = silk_android_vulkan_smoke.present_queue_family_index;
		swapchain_info.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
		swapchain_info.queueFamilyIndexCount = 2;
		swapchain_info.pQueueFamilyIndices = queue_family_indices;
	}
	else
	{
		swapchain_info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	}
	swapchain_info.preTransform = capabilities.currentTransform;
	swapchain_info.compositeAlpha = composite_alpha;
	swapchain_info.presentMode = VK_PRESENT_MODE_FIFO_KHR;
	swapchain_info.clipped = VK_TRUE;
	swapchain_info.oldSwapchain = VK_NULL_HANDLE;

	result = vkCreateSwapchainKHR(
		silk_android_vulkan_smoke.device,
		&swapchain_info,
		NULL,
		&silk_android_vulkan_smoke.swapchain);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_record_surface_result(result);
		silk_android_vulkan_log_result("vkCreateSwapchainKHR", result);
		return 0;
	}

	silk_android_vulkan_smoke.format = selected_format.format;
	silk_android_vulkan_smoke.color_space = selected_format.colorSpace;
	__android_log_print(
		ANDROID_LOG_INFO,
		SILK_ANDROID_VULKAN_LOG_TAG,
		"Swapchain output contract: format=%d color_space=%d (sRGB nonlinear; color attachment blending supported).",
		(int)silk_android_vulkan_smoke.format,
		(int)silk_android_vulkan_smoke.color_space);
#if SILK_DEBUG
	silk_android_vulkan_log_output_contract();
#endif
	result = vkGetSwapchainImagesKHR(
		silk_android_vulkan_smoke.device,
		silk_android_vulkan_smoke.swapchain,
		&silk_android_vulkan_smoke.image_count,
		NULL);
	if (result != VK_SUCCESS || silk_android_vulkan_smoke.image_count == 0)
	{
		silk_android_vulkan_log_result("vkGetSwapchainImagesKHR(count)", result);
		return 0;
	}

	silk_android_vulkan_smoke.images = (VkImage *)calloc(
		silk_android_vulkan_smoke.image_count,
		sizeof(*silk_android_vulkan_smoke.images));
	silk_android_vulkan_smoke.image_views = (VkImageView *)calloc(
		silk_android_vulkan_smoke.image_count,
		sizeof(*silk_android_vulkan_smoke.image_views));
	silk_android_vulkan_smoke.framebuffers = (VkFramebuffer *)calloc(
		silk_android_vulkan_smoke.image_count,
		sizeof(*silk_android_vulkan_smoke.framebuffers));
	if (silk_android_vulkan_smoke.images == NULL ||
		silk_android_vulkan_smoke.image_views == NULL ||
		silk_android_vulkan_smoke.framebuffers == NULL)
	{
		__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_VULKAN_LOG_TAG, "Swapchain image resource allocation failed.");
		return 0;
	}

	result = vkGetSwapchainImagesKHR(
		silk_android_vulkan_smoke.device,
		silk_android_vulkan_smoke.swapchain,
		&silk_android_vulkan_smoke.image_count,
		silk_android_vulkan_smoke.images);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkGetSwapchainImagesKHR(data)", result);
		return 0;
	}

	for (index = 0; index < silk_android_vulkan_smoke.image_count; ++index)
	{
		VkImageViewCreateInfo view_info;

		memset(&view_info, 0, sizeof(view_info));
		view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
		view_info.image = silk_android_vulkan_smoke.images[index];
		view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
		view_info.format = silk_android_vulkan_smoke.format;
		view_info.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
		view_info.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
		view_info.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
		view_info.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
		view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		view_info.subresourceRange.baseMipLevel = 0;
		view_info.subresourceRange.levelCount = 1;
		view_info.subresourceRange.baseArrayLayer = 0;
		view_info.subresourceRange.layerCount = 1;

		result = vkCreateImageView(
			silk_android_vulkan_smoke.device,
			&view_info,
			NULL,
			&silk_android_vulkan_smoke.image_views[index]);
		if (result != VK_SUCCESS)
		{
			silk_android_vulkan_log_result("vkCreateImageView", result);
			return 0;
		}
	}

	if (!silk_android_vulkan_create_depth_resources())
		return 0;

	{
		VkAttachmentDescription attachments[2];
		VkAttachmentReference color_reference;
		VkAttachmentReference depth_reference;
		VkSubpassDescription subpass;
		VkSubpassDependency dependencies[2];
		VkRenderPassCreateInfo render_pass_info;

		memset(attachments, 0, sizeof(attachments));
		attachments[0].format = silk_android_vulkan_smoke.format;
		attachments[0].samples = VK_SAMPLE_COUNT_1_BIT;
		attachments[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		attachments[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		attachments[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		attachments[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		attachments[0].finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

		attachments[1].format = silk_android_vulkan_smoke.depth_format;
		attachments[1].samples = VK_SAMPLE_COUNT_1_BIT;
		attachments[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		attachments[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		attachments[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		attachments[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		attachments[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

		memset(&color_reference, 0, sizeof(color_reference));
		color_reference.attachment = 0u;
		color_reference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		memset(&depth_reference, 0, sizeof(depth_reference));
		depth_reference.attachment = 1u;
		depth_reference.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

		memset(&subpass, 0, sizeof(subpass));
		subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		subpass.colorAttachmentCount = 1u;
		subpass.pColorAttachments = &color_reference;
		subpass.pDepthStencilAttachment = &depth_reference;

		memset(dependencies, 0, sizeof(dependencies));
		dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
		dependencies[0].dstSubpass = 0u;
		dependencies[0].srcStageMask =
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
			VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
		dependencies[0].dstStageMask =
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
			VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
			VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		dependencies[0].srcAccessMask = 0u;
		dependencies[0].dstAccessMask =
			VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
			VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

		dependencies[1].srcSubpass = 0u;
		dependencies[1].dstSubpass = VK_SUBPASS_EXTERNAL;
		dependencies[1].srcStageMask =
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
			VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
			VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		dependencies[1].dstStageMask = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;
		dependencies[1].srcAccessMask =
			VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
			VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		dependencies[1].dstAccessMask = 0u;

		memset(&render_pass_info, 0, sizeof(render_pass_info));
		render_pass_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
		render_pass_info.attachmentCount = 2u;
		render_pass_info.pAttachments = attachments;
		render_pass_info.subpassCount = 1u;
		render_pass_info.pSubpasses = &subpass;
		render_pass_info.dependencyCount = 2u;
		render_pass_info.pDependencies = dependencies;

		result = vkCreateRenderPass(
			silk_android_vulkan_smoke.device,
			&render_pass_info,
			NULL,
			&silk_android_vulkan_smoke.render_pass);
		if (result != VK_SUCCESS)
		{
			silk_android_vulkan_log_result("vkCreateRenderPass", result);
			return 0;
		}
	}

	for (index = 0; index < silk_android_vulkan_smoke.image_count; ++index)
	{
		VkFramebufferCreateInfo framebuffer_info;
		VkImageView attachments[2];

		attachments[0] = silk_android_vulkan_smoke.image_views[index];
		attachments[1] = silk_android_vulkan_smoke.depth_image_views[index];
		memset(&framebuffer_info, 0, sizeof(framebuffer_info));
		framebuffer_info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
		framebuffer_info.renderPass = silk_android_vulkan_smoke.render_pass;
		framebuffer_info.attachmentCount = 2u;
		framebuffer_info.pAttachments = attachments;
		framebuffer_info.width = silk_android_vulkan_smoke.extent.width;
		framebuffer_info.height = silk_android_vulkan_smoke.extent.height;
		framebuffer_info.layers = 1;

		result = vkCreateFramebuffer(
			silk_android_vulkan_smoke.device,
			&framebuffer_info,
			NULL,
			&silk_android_vulkan_smoke.framebuffers[index]);
		if (result != VK_SUCCESS)
		{
			silk_android_vulkan_log_result("vkCreateFramebuffer", result);
			return 0;
		}
	}

	return 1;
}


#if SILK_DEBUG
static int silk_android_vulkan_debug_now_ns(uint64_t *ticks)
{
	struct timespec value;
	uint64_t seconds;

	if (ticks == NULL ||
		clock_gettime(CLOCK_MONOTONIC, &value) != 0 ||
		value.tv_sec < 0 ||
		value.tv_nsec < 0)
	{
		return 0;
	}

	seconds = (uint64_t)value.tv_sec;
	if (seconds > (UINT64_MAX - (uint64_t)value.tv_nsec) / 1000000000ULL)
		return 0;

	*ticks = seconds * 1000000000ULL + (uint64_t)value.tv_nsec;
	return 1;
}

static int silk_android_vulkan_compare_u64(const void *left, const void *right)
{
	const uint64_t a = *(const uint64_t *)left;
	const uint64_t b = *(const uint64_t *)right;
	return a < b ? -1 : a > b ? 1 : 0;
}

static double silk_android_vulkan_percentile_ms(
	const uint64_t *samples,
	uint32_t count,
	uint32_t percentile)
{
	uint64_t sorted[SILK_ANDROID_VULKAN_DEBUG_SAMPLE_COUNT];
	uint32_t index;

	if (samples == NULL || count == 0u ||
		count > SILK_ANDROID_VULKAN_DEBUG_SAMPLE_COUNT)
	{
		return -1.0;
	}

	memcpy(sorted, samples, (size_t)count * sizeof(*samples));
	qsort(sorted, count, sizeof(*sorted), silk_android_vulkan_compare_u64);
	index = (uint32_t)(((uint64_t)(count - 1u) * percentile) / 100u);
	return (double)sorted[index] / 1000000.0;
}

static void silk_android_vulkan_create_timestamp_profiler(void)
{
	VkPhysicalDeviceProperties properties;
	VkQueueFamilyProperties *queues = NULL;
	uint32_t queue_count = 0u;
	VkResult result;
	uint32_t index;
	const char *unsupported_reason = NULL;

	vkGetPhysicalDeviceProperties(
		silk_android_vulkan_smoke.physical_device,
		&properties);
	vkGetPhysicalDeviceQueueFamilyProperties(
		silk_android_vulkan_smoke.physical_device,
		&queue_count,
		NULL);
	if (queue_count == 0u)
	{
		unsupported_reason = "no-queue-families";
		goto unsupported;
	}

	queues = (VkQueueFamilyProperties *)calloc(queue_count, sizeof(*queues));
	if (queues == NULL)
	{
		unsupported_reason = "queue-family-allocation-failed";
		goto unsupported;
	}
	vkGetPhysicalDeviceQueueFamilyProperties(
		silk_android_vulkan_smoke.physical_device,
		&queue_count,
		queues);

	if (silk_android_vulkan_smoke.queue_family_index >= queue_count ||
		(queues[silk_android_vulkan_smoke.queue_family_index].queueFlags &
			VK_QUEUE_GRAPHICS_BIT) == 0u)
	{
		unsupported_reason = "selected-queue-is-not-graphics";
		goto unsupported;
	}
	if (queues[silk_android_vulkan_smoke.queue_family_index].timestampValidBits == 0u)
	{
		unsupported_reason = "timestampValidBits-is-zero";
		goto unsupported;
	}
	if (properties.limits.timestampComputeAndGraphics == VK_FALSE)
	{
		unsupported_reason = "timestampComputeAndGraphics-is-false";
		goto unsupported;
	}
	if (!isfinite((double)properties.limits.timestampPeriod) ||
		properties.limits.timestampPeriod <= 0.0f)
	{
		unsupported_reason = "timestampPeriod-is-invalid";
		goto unsupported;
	}

	silk_android_vulkan_smoke.timestamp_valid_bits =
		queues[silk_android_vulkan_smoke.queue_family_index].timestampValidBits;
	silk_android_vulkan_smoke.timestamp_period_ns =
		(double)properties.limits.timestampPeriod;

	for (index = 0u; index < SILK_VK_FRAME_SLOT_COUNT; ++index)
	{
		VkQueryPoolCreateInfo query_info;

		memset(&query_info, 0, sizeof(query_info));
		query_info.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
		query_info.queryType = VK_QUERY_TYPE_TIMESTAMP;
		query_info.queryCount = SILK_ANDROID_VULKAN_TIMESTAMP_QUERY_COUNT;
		result = vkCreateQueryPool(
			silk_android_vulkan_smoke.device,
			&query_info,
			NULL,
			&silk_android_vulkan_smoke.timestamp_query_pools[index]);
		if (result != VK_SUCCESS)
		{
			silk_android_vulkan_log_result("vkCreateQueryPool(timestamp)", result);
			unsupported_reason = "query-pool-creation-failed";
			goto unsupported;
		}
	}

	silk_android_vulkan_smoke.timestamp_queries_enabled = 1;
	__android_log_print(
		ANDROID_LOG_INFO,
		SILK_ANDROID_VULKAN_LOG_TAG,
		"GPU timestamp profiler enabled: queueFamily=%u validBits=%u periodNs=%.6f queriesPerSlot=4 scopes=opaque,hosiery.",
		silk_android_vulkan_smoke.queue_family_index,
		silk_android_vulkan_smoke.timestamp_valid_bits,
		silk_android_vulkan_smoke.timestamp_period_ns);
	free(queues);
	return;

unsupported:
	if (silk_android_vulkan_smoke.device != VK_NULL_HANDLE)
	{
		for (index = 0u; index < SILK_VK_FRAME_SLOT_COUNT; ++index)
		{
			if (silk_android_vulkan_smoke.timestamp_query_pools[index] != VK_NULL_HANDLE)
			{
				vkDestroyQueryPool(
					silk_android_vulkan_smoke.device,
					silk_android_vulkan_smoke.timestamp_query_pools[index],
					NULL);
				silk_android_vulkan_smoke.timestamp_query_pools[index] = VK_NULL_HANDLE;
			}
		}
	}
	free(queues);
	__android_log_print(
		ANDROID_LOG_WARN,
		SILK_ANDROID_VULKAN_LOG_TAG,
		"GPU timestamp profiler unavailable: %s; pass duration will not be reported as zero.",
		unsupported_reason != NULL ? unsupported_reason : "unknown");
}

static void silk_android_vulkan_collect_timestamp(uint32_t slot_index)
{
	uint64_t values[8] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
	VkResult result;
	uint64_t mask;
	uint32_t scope_index;
	static const char *scope_names[SILK_ANDROID_VULKAN_GPU_SCOPE_COUNT] = {
		"opaque-bootstrap",
		"hosiery-transparent"
	};

	if (!silk_android_vulkan_smoke.timestamp_queries_enabled ||
		slot_index >= SILK_VK_FRAME_SLOT_COUNT ||
		!silk_android_vulkan_smoke.timestamp_query_pending[slot_index])
	{
		return;
	}

	result = vkGetQueryPoolResults(
		silk_android_vulkan_smoke.device,
		silk_android_vulkan_smoke.timestamp_query_pools[slot_index],
		0u,
		SILK_ANDROID_VULKAN_TIMESTAMP_QUERY_COUNT,
		sizeof(values),
		values,
		2u * sizeof(uint64_t),
		VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WITH_AVAILABILITY_BIT);
	silk_android_vulkan_smoke.timestamp_query_pending[slot_index] = 0;
	if (result != VK_SUCCESS)
	{
		for (scope_index = 0u; scope_index < SILK_ANDROID_VULKAN_GPU_SCOPE_COUNT; ++scope_index)
			++silk_android_vulkan_smoke.timestamp_dropped_count[scope_index];
		return;
	}

	mask = silk_android_vulkan_smoke.timestamp_valid_bits >= 64u ?
		UINT64_MAX :
		((UINT64_C(1) << silk_android_vulkan_smoke.timestamp_valid_bits) - UINT64_C(1));
	for (scope_index = 0u; scope_index < SILK_ANDROID_VULKAN_GPU_SCOPE_COUNT; ++scope_index)
	{
		const uint32_t first_value = scope_index * 4u;
		uint64_t delta;
		double elapsed_ns;

		if (values[first_value + 1u] == 0u || values[first_value + 3u] == 0u)
		{
			++silk_android_vulkan_smoke.timestamp_dropped_count[scope_index];
			continue;
		}

		delta = (values[first_value + 2u] - values[first_value]) & mask;
		elapsed_ns = (double)delta * silk_android_vulkan_smoke.timestamp_period_ns;
		if (!isfinite(elapsed_ns) || elapsed_ns < 0.0 ||
			elapsed_ns > (double)UINT64_MAX)
		{
			++silk_android_vulkan_smoke.timestamp_dropped_count[scope_index];
			continue;
		}

		if (silk_android_vulkan_smoke.timestamp_sample_count[scope_index] <
			SILK_ANDROID_VULKAN_DEBUG_SAMPLE_COUNT)
		{
			silk_android_vulkan_smoke.timestamp_samples[scope_index][
				silk_android_vulkan_smoke.timestamp_sample_count[scope_index]++] =
				(uint64_t)(elapsed_ns + 0.5);
		}

		if (silk_android_vulkan_smoke.timestamp_sample_count[scope_index] >=
			SILK_ANDROID_VULKAN_DEBUG_SAMPLE_COUNT)
		{
			const double p50 = silk_android_vulkan_percentile_ms(
				silk_android_vulkan_smoke.timestamp_samples[scope_index],
				silk_android_vulkan_smoke.timestamp_sample_count[scope_index],
				50u);
			const double p95 = silk_android_vulkan_percentile_ms(
				silk_android_vulkan_smoke.timestamp_samples[scope_index],
				silk_android_vulkan_smoke.timestamp_sample_count[scope_index],
				95u);
			const double p99 = silk_android_vulkan_percentile_ms(
				silk_android_vulkan_smoke.timestamp_samples[scope_index],
				silk_android_vulkan_smoke.timestamp_sample_count[scope_index],
				99u);

			__android_log_print(
				ANDROID_LOG_DEBUG,
				SILK_ANDROID_VULKAN_LOG_TAG,
				"[PERF][GPU] pass=%s samples=%u dropped=%u validBits=%u periodNs=%.6f p50_ms=%.4f p95_ms=%.4f p99_ms=%.4f",
				scope_names[scope_index],
				silk_android_vulkan_smoke.timestamp_sample_count[scope_index],
				silk_android_vulkan_smoke.timestamp_dropped_count[scope_index],
				silk_android_vulkan_smoke.timestamp_valid_bits,
				silk_android_vulkan_smoke.timestamp_period_ns,
				p50,
				p95,
				p99);
			silk_android_vulkan_smoke.timestamp_sample_count[scope_index] = 0u;
			silk_android_vulkan_smoke.timestamp_dropped_count[scope_index] = 0u;
		}
	}
}
#endif

static int silk_android_vulkan_create_frame_slots(void)
{
	VkResult result;

	result = silk_vk_frame_slots_create(
		silk_android_vulkan_smoke.device,
		silk_android_vulkan_smoke.queue_family_index,
		&silk_android_vulkan_smoke.frame_slots);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("silk_vk_frame_slots_create", result);
		return 0;
	}

	result = silk_vk_frame_slots_configure_images(
		&silk_android_vulkan_smoke.frame_slots,
		silk_android_vulkan_smoke.image_count);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("silk_vk_frame_slots_configure_images", result);
		silk_vk_frame_slots_destroy(&silk_android_vulkan_smoke.frame_slots);
		return 0;
	}

#if SILK_DEBUG
	silk_android_vulkan_create_timestamp_profiler();
#endif
	return 1;
}

static int silk_android_vulkan_present_clear(void)
{
	SilkVkFrameSlot *frame_slot;
	VkSemaphore render_finished;
	VkResult result;
	uint32_t image_index = 0u;
	VkCommandBufferBeginInfo begin_info;
	VkRenderPassBeginInfo render_pass_info;
	VkClearValue clear_values[2];
	VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	VkSubmitInfo submit_info;
	VkPresentInfoKHR present_info;
	VkResult present_result;

	frame_slot = silk_vk_frame_slots_current(&silk_android_vulkan_smoke.frame_slots);
	if (frame_slot == NULL)
	{
		__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_VULKAN_LOG_TAG, "No current Vulkan frame slot is available.");
		return 0;
	}

	result = silk_vk_frame_slots_wait_current(&silk_android_vulkan_smoke.frame_slots);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkWaitForFences(frame slot)", result);
		return 0;
	}

	result = vkAcquireNextImageKHR(
		silk_android_vulkan_smoke.device,
		silk_android_vulkan_smoke.swapchain,
		UINT64_MAX,
		frame_slot->image_available,
		VK_NULL_HANDLE,
		&image_index);
	if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_ERROR_SURFACE_LOST_KHR)
	{
		silk_android_vulkan_record_surface_result(result);
		silk_android_vulkan_log_result("vkAcquireNextImageKHR", result);
		return 0;
	}
	if (result == VK_SUBOPTIMAL_KHR)
	{
		silk_android_vulkan_record_surface_result(result);
	}
	if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
	{
		silk_android_vulkan_log_result("vkAcquireNextImageKHR", result);
		if (result == VK_ERROR_DEVICE_LOST)
		{
			silk_android_vulkan_smoke.device_lost = 1;
		}
		return 0;
	}
	if (image_index >= silk_android_vulkan_smoke.image_count)
	{
		__android_log_print(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"vkAcquireNextImageKHR returned out-of-range image index %u (imageCount=%u).",
			image_index,
			silk_android_vulkan_smoke.image_count);
		return 0;
	}

	result = silk_vk_frame_slots_wait_image(
		&silk_android_vulkan_smoke.frame_slots,
		image_index);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkWaitForFences(swapchain image)", result);
		return 0;
	}

	result = vkResetCommandPool(
		silk_android_vulkan_smoke.device,
		frame_slot->command_pool,
		0u);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkResetCommandPool(frame slot)", result);
		return 0;
	}

	memset(&begin_info, 0, sizeof(begin_info));
	begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	result = vkBeginCommandBuffer(frame_slot->command_buffer, &begin_info);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkBeginCommandBuffer", result);
		return 0;
	}

	memset(clear_values, 0, sizeof(clear_values));
	clear_values[0].color.float32[0] = 0.012f;
	clear_values[0].color.float32[1] = 0.016f;
	clear_values[0].color.float32[2] = 0.024f;
	clear_values[0].color.float32[3] = 1.0f;
	clear_values[1].depthStencil.depth = 1.0f;

	memset(&render_pass_info, 0, sizeof(render_pass_info));
	render_pass_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
	render_pass_info.renderPass = silk_android_vulkan_smoke.render_pass;
	render_pass_info.framebuffer = silk_android_vulkan_smoke.framebuffers[image_index];
	render_pass_info.renderArea.extent = silk_android_vulkan_smoke.extent;
	render_pass_info.clearValueCount = 2u;
	render_pass_info.pClearValues = clear_values;

	vkCmdBeginRenderPass(
		frame_slot->command_buffer,
		&render_pass_info,
		VK_SUBPASS_CONTENTS_INLINE);
	vkCmdEndRenderPass(frame_slot->command_buffer);

	result = vkEndCommandBuffer(frame_slot->command_buffer);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkEndCommandBuffer", result);
		return 0;
	}

	render_finished = silk_vk_frame_slots_render_finished(
		&silk_android_vulkan_smoke.frame_slots,
		image_index);
	if (render_finished == VK_NULL_HANDLE)
	{
		__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_VULKAN_LOG_TAG, "No render-finished semaphore is assigned to the acquired swapchain image.");
		return 0;
	}

	result = silk_vk_frame_slots_reset_current_fence(&silk_android_vulkan_smoke.frame_slots);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkResetFences(frame slot)", result);
		return 0;
	}

	memset(&submit_info, 0, sizeof(submit_info));
	submit_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submit_info.waitSemaphoreCount = 1u;
	submit_info.pWaitSemaphores = &frame_slot->image_available;
	submit_info.pWaitDstStageMask = &wait_stage;
	submit_info.commandBufferCount = 1u;
	submit_info.pCommandBuffers = &frame_slot->command_buffer;
	submit_info.signalSemaphoreCount = 1u;
	submit_info.pSignalSemaphores = &render_finished;

	result = vkQueueSubmit(
		silk_android_vulkan_smoke.queue,
		1u,
		&submit_info,
		frame_slot->fence);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkQueueSubmit", result);
		if (result == VK_ERROR_DEVICE_LOST)
		{
			silk_android_vulkan_smoke.device_lost = 1;
		}
		return 0;
	}
	silk_vk_frame_slots_mark_image_submitted(
		&silk_android_vulkan_smoke.frame_slots,
		image_index);

	memset(&present_info, 0, sizeof(present_info));
	present_info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
	present_info.waitSemaphoreCount = 1u;
	present_info.pWaitSemaphores = &render_finished;
	present_info.swapchainCount = 1u;
	present_info.pSwapchains = &silk_android_vulkan_smoke.swapchain;
	present_info.pImageIndices = &image_index;

	present_result = vkQueuePresentKHR(silk_android_vulkan_smoke.present_queue, &present_info);
	if (present_result == VK_SUBOPTIMAL_KHR ||
		present_result == VK_ERROR_OUT_OF_DATE_KHR ||
		present_result == VK_ERROR_SURFACE_LOST_KHR)
	{
		silk_android_vulkan_record_surface_result(present_result);
	}
	if (present_result != VK_SUCCESS &&
		present_result != VK_SUBOPTIMAL_KHR &&
		present_result != VK_ERROR_OUT_OF_DATE_KHR &&
		present_result != VK_ERROR_SURFACE_LOST_KHR)
	{
		silk_android_vulkan_log_result("vkQueuePresentKHR", present_result);
		if (present_result == VK_ERROR_DEVICE_LOST)
		{
			silk_android_vulkan_smoke.device_lost = 1;
		}
		return 0;
	}

	if (!silk_android_vulkan_smoke.device_lost)
	{
		result = vkQueueWaitIdle(silk_android_vulkan_smoke.present_queue);
		if (result != VK_SUCCESS)
		{
			silk_android_vulkan_log_result("vkQueueWaitIdle(one-shot smoke)", result);
			if (result == VK_ERROR_DEVICE_LOST)
			{
				silk_android_vulkan_smoke.device_lost = 1;
			}
			return 0;
		}
	}

	silk_vk_frame_slots_advance(&silk_android_vulkan_smoke.frame_slots);
	silk_android_vulkan_log_result("vkQueuePresentKHR", present_result);
	__android_log_print(
		ANDROID_LOG_INFO,
		SILK_ANDROID_VULKAN_LOG_TAG,
		"One-shot clear/present completed: extent=%ux%u format=%d imageIndex=%u.",
		silk_android_vulkan_smoke.extent.width,
		silk_android_vulkan_smoke.extent.height,
		silk_android_vulkan_smoke.format,
		image_index);
	return 1;
}


#if SILK_DEBUG
int silk_android_vulkan_smoke_render_frame(
	const SilkCoreApp *core_app,
	SilkAndroidVulkanFrameTimings *timings)
#else
int silk_android_vulkan_smoke_render_frame(const SilkCoreApp *core_app)
#endif
{
	SilkVkFrameSlot *frame_slot;
	SilkVkSceneGpuGeometry *gpu_geometry;
	SilkVkSceneGeometry packed_geometry = {0};
	SilkRendererSceneGeometry scene_inventory = {0};
	SilkVkFrameUniform frame_uniform = {0};
	SilkVkMaterialPushConstants opaque_material = {
		{ 0.64f, 0.62f, 0.58f, 1.0f },
		{ 1.0f, 0.0f, 0.0f, 0.0f }
	};
	SilkVkMaterialPushConstants hosiery_material = {
		{ 0.092f, 0.091f, 0.098f, SILK_ANDROID_VULKAN_HOSIERY_YARN_TRANSMISSION_PREVIEW_PROXY },
		{ SILK_ANDROID_VULKAN_HOSIERY_PREVIEW_COVERAGE_PROXY, 1.0f,
			SILK_ANDROID_VULKAN_HOSIERY_ROUGHNESS_WALE,
			SILK_ANDROID_VULKAN_HOSIERY_ROUGHNESS_COURSE }
	};
	SilkRendererSceneMeshRole hosiery_order[2] = {
		SILK_RENDERER_SCENE_MESH_HOSIERY_LEFT,
		SILK_RENDERER_SCENE_MESH_HOSIERY_RIGHT
	};
	const float light_direction[3] = { -0.73f, 0.52f, 0.87f };
	VkSemaphore render_finished;
	VkResult result;
	VkResult present_result;
	uint32_t image_index = 0u;
	uint32_t slot_index;
	uint32_t mesh_index;
	uint32_t hosiery_index;
	uint32_t draw_count = 0u;
	VkCommandBufferBeginInfo begin_info;
	VkRenderPassBeginInfo render_pass_info;
	VkClearValue clear_values[2];
	VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	VkSubmitInfo submit_info;
	VkPresentInfoKHR present_info;
	VkBufferMemoryBarrier memory_barriers[2];
	VkDeviceSize vertex_offset = 0u;
	VkBuffer vertex_buffer;
	VkViewport viewport;
	VkRect2D scissor;
	VkDescriptorSet descriptor_set;
	int acquired_suboptimal = 0;
	int presented_suboptimal = 0;
#if SILK_DEBUG
	uint64_t fence_start_ns = 0u;
	uint64_t fence_end_ns = 0u;
	uint64_t fence_wait_total_ns = 0u;
	uint64_t acquire_start_ns = 0u;
	uint64_t acquire_end_ns = 0u;
	uint64_t prepare_start_ns = 0u;
	uint64_t prepare_end_ns = 0u;
	uint64_t command_start_ns = 0u;
	uint64_t command_end_ns = 0u;
	uint64_t hosiery_command_start_ns = 0u;
	uint64_t hosiery_command_end_ns = 0u;
	uint64_t submit_start_ns = 0u;
	uint64_t submit_end_ns = 0u;
	uint64_t present_start_ns = 0u;
	uint64_t present_end_ns = 0u;
	int fence_timer_valid;
	int fence_timing_valid = 1;
	int acquire_timer_valid;
	int prepare_timer_valid;
	int command_timer_valid;
	int hosiery_command_timer_valid;
	int submit_timer_valid;
	int present_timer_valid;
#endif

#if SILK_DEBUG
	if (timings != NULL)
		memset(timings, 0, sizeof(*timings));
#endif
	if (core_app == NULL ||
		core_app->initialized != 1 ||
		silk_android_vulkan_smoke.device == VK_NULL_HANDLE ||
		silk_android_vulkan_smoke.swapchain == VK_NULL_HANDLE ||
		silk_android_vulkan_smoke.device_lost)
	{
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}
	if (silk_android_vulkan_smoke.swapchain_dirty)
		return SILK_ANDROID_VULKAN_FRAME_RECREATE;

	slot_index = silk_android_vulkan_smoke.frame_slots.current_index;
	frame_slot = silk_vk_frame_slots_current(&silk_android_vulkan_smoke.frame_slots);
	if (frame_slot == NULL || slot_index >= SILK_VK_FRAME_SLOT_COUNT)
	{
		__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_VULKAN_LOG_TAG, "No current Vulkan frame slot is available.");
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}
	gpu_geometry = &silk_android_vulkan_smoke.scene_gpu_geometry[slot_index];

#if SILK_DEBUG
	fence_timer_valid = silk_android_vulkan_debug_now_ns(&fence_start_ns);
#endif
	result = silk_vk_frame_slots_wait_current(&silk_android_vulkan_smoke.frame_slots);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkWaitForFences(frame slot)", result);
		if (result == VK_ERROR_DEVICE_LOST)
			silk_android_vulkan_smoke.device_lost = 1;
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}
#if SILK_DEBUG
	if (silk_android_vulkan_smoke.timestamp_queries_enabled)
		silk_android_vulkan_collect_timestamp(slot_index);
	if (fence_timer_valid &&
		silk_android_vulkan_debug_now_ns(&fence_end_ns) &&
		fence_end_ns >= fence_start_ns)
	{
		fence_wait_total_ns += fence_end_ns - fence_start_ns;
	}
	else
	{
		fence_timing_valid = 0;
	}
	acquire_timer_valid = silk_android_vulkan_debug_now_ns(&acquire_start_ns);
#endif

	result = vkAcquireNextImageKHR(
		silk_android_vulkan_smoke.device,
		silk_android_vulkan_smoke.swapchain,
		UINT64_MAX,
		frame_slot->image_available,
		VK_NULL_HANDLE,
		&image_index);
#if SILK_DEBUG
	if (acquire_timer_valid &&
		silk_android_vulkan_debug_now_ns(&acquire_end_ns) &&
		acquire_end_ns >= acquire_start_ns &&
		timings != NULL)
	{
		timings->acquire_ns = acquire_end_ns - acquire_start_ns;
		timings->valid_mask |= SILK_ANDROID_VULKAN_TIMING_ACQUIRE;
	}
#endif
	if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_ERROR_SURFACE_LOST_KHR)
	{
		silk_android_vulkan_record_surface_result(result);
		silk_android_vulkan_log_result("vkAcquireNextImageKHR", result);
		return SILK_ANDROID_VULKAN_FRAME_RECREATE;
	}
	if (result == VK_SUBOPTIMAL_KHR)
	{
		silk_android_vulkan_record_surface_result(result);
		acquired_suboptimal = 1;
	}
	else if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkAcquireNextImageKHR", result);
		if (result == VK_ERROR_DEVICE_LOST)
			silk_android_vulkan_smoke.device_lost = 1;
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}
	if (image_index >= silk_android_vulkan_smoke.image_count)
	{
		__android_log_print(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"vkAcquireNextImageKHR returned out-of-range image index %u (imageCount=%u).",
			image_index,
			silk_android_vulkan_smoke.image_count);
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}

#if SILK_DEBUG
	fence_timer_valid = silk_android_vulkan_debug_now_ns(&fence_start_ns);
#endif
	result = silk_vk_frame_slots_wait_image(&silk_android_vulkan_smoke.frame_slots, image_index);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkWaitForFences(swapchain image)", result);
		if (result == VK_ERROR_DEVICE_LOST)
			silk_android_vulkan_smoke.device_lost = 1;
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}
#if SILK_DEBUG
	if (fence_timer_valid &&
		silk_android_vulkan_debug_now_ns(&fence_end_ns) &&
		fence_end_ns >= fence_start_ns)
	{
		fence_wait_total_ns += fence_end_ns - fence_start_ns;
	}
	else
	{
		fence_timing_valid = 0;
	}
	if (fence_timing_valid && timings != NULL)
	{
		timings->fence_wait_ns = fence_wait_total_ns;
		timings->valid_mask |= SILK_ANDROID_VULKAN_TIMING_FENCE_WAIT;
	}
	prepare_timer_valid = silk_android_vulkan_debug_now_ns(&prepare_start_ns);
#endif

	if (!silk_renderer_scene_build_geometry(&core_app->scene, &scene_inventory) ||
		!silk_renderer_scene_hosiery_order(
			&core_app->camera, &hosiery_order[0], &hosiery_order[1]) ||
		!silk_vk_scene_pack_geometry(&scene_inventory, &packed_geometry))
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"Current CPU scene could not be packed for the frame-slot GPU snapshot.");
		silk_vk_scene_destroy_geometry(&packed_geometry);
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}
	if (!silk_vk_scene_gpu_geometry_update(
		silk_android_vulkan_smoke.device,
		&packed_geometry,
		gpu_geometry))
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"Fence-owned GPU geometry update failed; scene topology must remain stable between swapchain rebuilds.");
		silk_vk_scene_destroy_geometry(&packed_geometry);
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}
	if (!silk_vk_scene_frame_uniform_build(
		&core_app->camera,
		&core_app->body_transform,
		(float)silk_android_vulkan_smoke.extent.width /
			(float)silk_android_vulkan_smoke.extent.height,
		light_direction,
		0.28f,
		0.72f,
		&frame_uniform) ||
		!silk_vk_scene_frame_resources_update(
			&silk_android_vulkan_smoke.scene_frame_resources,
			slot_index,
			&frame_uniform))
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"Frame UBO build/update failed after its owning slot fence completed.");
		silk_vk_scene_destroy_geometry(&packed_geometry);
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}
	silk_vk_scene_destroy_geometry(&packed_geometry);
#if SILK_DEBUG
	if (prepare_timer_valid &&
		silk_android_vulkan_debug_now_ns(&prepare_end_ns) &&
		prepare_end_ns >= prepare_start_ns &&
		timings != NULL)
	{
		timings->upload_prepare_ns = prepare_end_ns - prepare_start_ns;
		timings->valid_mask |= SILK_ANDROID_VULKAN_TIMING_UPLOAD_PREPARE;
	}
#endif

#if SILK_DEBUG
	command_timer_valid = silk_android_vulkan_debug_now_ns(&command_start_ns);
#endif
	result = vkResetCommandPool(
		silk_android_vulkan_smoke.device,
		frame_slot->command_pool,
		0u);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkResetCommandPool(frame slot)", result);
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}
	memset(&begin_info, 0, sizeof(begin_info));
	begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	result = vkBeginCommandBuffer(frame_slot->command_buffer, &begin_info);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkBeginCommandBuffer", result);
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}

	memset(memory_barriers, 0, sizeof(memory_barriers));
	memory_barriers[0].sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
	memory_barriers[0].srcAccessMask = VK_ACCESS_HOST_WRITE_BIT;
	memory_barriers[0].dstAccessMask =
		VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT;
	memory_barriers[0].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	memory_barriers[0].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	memory_barriers[0].buffer = gpu_geometry->buffer;
	memory_barriers[0].offset = 0u;
	memory_barriers[0].size = VK_WHOLE_SIZE;
	memory_barriers[1].sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
	memory_barriers[1].srcAccessMask = VK_ACCESS_HOST_WRITE_BIT;
	memory_barriers[1].dstAccessMask = VK_ACCESS_UNIFORM_READ_BIT;
	memory_barriers[1].srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	memory_barriers[1].dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	memory_barriers[1].buffer =
		silk_android_vulkan_smoke.scene_frame_resources.slots[slot_index].uniform_buffer;
	memory_barriers[1].offset = 0u;
	memory_barriers[1].size = (VkDeviceSize)sizeof(SilkVkFrameUniform);
	vkCmdPipelineBarrier(
		frame_slot->command_buffer,
		VK_PIPELINE_STAGE_HOST_BIT,
		VK_PIPELINE_STAGE_VERTEX_INPUT_BIT |
			VK_PIPELINE_STAGE_VERTEX_SHADER_BIT |
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
		0u,
		0u,
		NULL,
		2u,
		memory_barriers,
		0u,
		NULL);

#if SILK_DEBUG
	if (silk_android_vulkan_smoke.timestamp_queries_enabled)
	{
		VkQueryPool query_pool = silk_android_vulkan_smoke.timestamp_query_pools[slot_index];
		vkCmdResetQueryPool(
			frame_slot->command_buffer,
			query_pool,
			0u,
			SILK_ANDROID_VULKAN_TIMESTAMP_QUERY_COUNT);
	}
#endif

	memset(&clear_values, 0, sizeof(clear_values));
	clear_values[0].color.float32[0] = 0.012f;
	clear_values[0].color.float32[1] = 0.016f;
	clear_values[0].color.float32[2] = 0.024f;
	clear_values[0].color.float32[3] = 1.0f;
	clear_values[1].depthStencil.depth = 1.0f;

	memset(&render_pass_info, 0, sizeof(render_pass_info));
	render_pass_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
	render_pass_info.renderPass = silk_android_vulkan_smoke.render_pass;
	render_pass_info.framebuffer = silk_android_vulkan_smoke.framebuffers[image_index];
	render_pass_info.renderArea.extent = silk_android_vulkan_smoke.extent;
	render_pass_info.clearValueCount = 2u;
	render_pass_info.pClearValues = clear_values;

	vkCmdBeginRenderPass(
		frame_slot->command_buffer,
		&render_pass_info,
		VK_SUBPASS_CONTENTS_INLINE);

	viewport.x = 0.0f;
	viewport.y = (float)silk_android_vulkan_smoke.extent.height;
	viewport.width = (float)silk_android_vulkan_smoke.extent.width;
	viewport.height = -(float)silk_android_vulkan_smoke.extent.height;
	viewport.minDepth = 0.0f;
	viewport.maxDepth = 1.0f;
	scissor.offset.x = 0;
	scissor.offset.y = 0;
	scissor.extent = silk_android_vulkan_smoke.extent;
	vkCmdSetViewport(frame_slot->command_buffer, 0u, 1u, &viewport);
	vkCmdSetScissor(frame_slot->command_buffer, 0u, 1u, &scissor);
	vkCmdBindPipeline(
		frame_slot->command_buffer,
		VK_PIPELINE_BIND_POINT_GRAPHICS,
		silk_android_vulkan_smoke.scene_graphics_pipeline);

	descriptor_set = silk_vk_scene_frame_resources_descriptor_set(
		&silk_android_vulkan_smoke.scene_frame_resources,
		slot_index);
	if (descriptor_set == VK_NULL_HANDLE)
	{
		vkCmdEndRenderPass(frame_slot->command_buffer);
		silk_android_vulkan_log_result("frame descriptor-set lookup", VK_ERROR_INITIALIZATION_FAILED);
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}
	vkCmdBindDescriptorSets(
		frame_slot->command_buffer,
		VK_PIPELINE_BIND_POINT_GRAPHICS,
		silk_android_vulkan_smoke.scene_pipeline_layout.pipeline_layout,
		0u,
		1u,
		&descriptor_set,
		0u,
		NULL);

	vertex_buffer = gpu_geometry->buffer;
	vkCmdBindVertexBuffers(
		frame_slot->command_buffer,
		0u,
		1u,
		&vertex_buffer,
		&vertex_offset);
	vkCmdBindIndexBuffer(
		frame_slot->command_buffer,
		gpu_geometry->buffer,
		gpu_geometry->index_offset,
		VK_INDEX_TYPE_UINT32);

#if SILK_DEBUG
	if (silk_android_vulkan_smoke.timestamp_queries_enabled)
	{
		vkCmdWriteTimestamp(
			frame_slot->command_buffer,
			VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
			silk_android_vulkan_smoke.timestamp_query_pools[slot_index],
			0u);
	}
#endif
	for (mesh_index = 0u; mesh_index < gpu_geometry->mesh_count; ++mesh_index)
	{
		const SilkVkSceneMeshRange *mesh = &gpu_geometry->mesh_ranges[mesh_index];

		/* ABI-v1 has no alpha/transmission or yarn shader; do not draw hosiery opaque. */
		if ((mesh->flags & SILK_RENDERER_SCENE_MESH_FLAG_TRANSPARENT) != 0u ||
			mesh->index_count == 0u)
			continue;

		vkCmdPushConstants(
			frame_slot->command_buffer,
			silk_android_vulkan_smoke.scene_pipeline_layout.pipeline_layout,
			VK_SHADER_STAGE_FRAGMENT_BIT,
			0u,
			(uint32_t)sizeof(opaque_material),
			&opaque_material);
		vkCmdDrawIndexed(
			frame_slot->command_buffer,
			mesh->index_count,
			1u,
			mesh->first_index,
			mesh->vertex_offset,
			0u);
		++draw_count;
	}
#if SILK_DEBUG
	if (silk_android_vulkan_smoke.timestamp_queries_enabled)
	{
		vkCmdWriteTimestamp(
			frame_slot->command_buffer,
			VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
			silk_android_vulkan_smoke.timestamp_query_pools[slot_index],
			1u);
		vkCmdWriteTimestamp(
			frame_slot->command_buffer,
			VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
			silk_android_vulkan_smoke.timestamp_query_pools[slot_index],
			2u);
	}
	hosiery_command_timer_valid =
		silk_android_vulkan_debug_now_ns(&hosiery_command_start_ns);
#endif
	for (hosiery_index = 0u; hosiery_index < 2u; ++hosiery_index)
	{
		const SilkRendererSceneMeshRole role = hosiery_order[hosiery_index];
		const SilkVkSceneMeshRange *mesh =
			&gpu_geometry->mesh_ranges[(uint32_t)role];
		const int expected_side =
			role == SILK_RENDERER_SCENE_MESH_HOSIERY_LEFT ? -1 : 1;
		const uint32_t required_flags =
			SILK_RENDERER_SCENE_MESH_FLAG_TRANSPARENT |
			SILK_RENDERER_SCENE_MESH_FLAG_DOUBLE_SIDED |
			SILK_RENDERER_SCENE_MESH_FLAG_DEPTH_WRITE_DISABLED;

		if (mesh->role != role ||
			mesh->material != SILK_RENDERER_SCENE_MATERIAL_HOSIERY ||
			mesh->side != expected_side ||
			mesh->index_count == 0u ||
			(mesh->flags & required_flags) != required_flags)
		{
			__android_log_write(
				ANDROID_LOG_ERROR,
				SILK_ANDROID_VULKAN_LOG_TAG,
				"Hosiery mesh range violates the transparent two-sided render contract.");
			vkCmdEndRenderPass(frame_slot->command_buffer);
			return SILK_ANDROID_VULKAN_FRAME_FATAL;
		}

		vkCmdPushConstants(
			frame_slot->command_buffer,
			silk_android_vulkan_smoke.scene_pipeline_layout.pipeline_layout,
			VK_SHADER_STAGE_FRAGMENT_BIT,
			0u,
			(uint32_t)sizeof(hosiery_material),
			&hosiery_material);
		vkCmdBindPipeline(
			frame_slot->command_buffer,
			VK_PIPELINE_BIND_POINT_GRAPHICS,
			silk_android_vulkan_smoke.hosiery_pipelines.back_faces);
		vkCmdDrawIndexed(
			frame_slot->command_buffer,
			mesh->index_count,
			1u,
			mesh->first_index,
			mesh->vertex_offset,
			0u);
		vkCmdBindPipeline(
			frame_slot->command_buffer,
			VK_PIPELINE_BIND_POINT_GRAPHICS,
			silk_android_vulkan_smoke.hosiery_pipelines.front_faces);
		vkCmdDrawIndexed(
			frame_slot->command_buffer,
			mesh->index_count,
			1u,
			mesh->first_index,
			mesh->vertex_offset,
			0u);
		draw_count += 2u;
	}
#if SILK_DEBUG
	if (silk_android_vulkan_smoke.timestamp_queries_enabled)
	{
		vkCmdWriteTimestamp(
			frame_slot->command_buffer,
			VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
			silk_android_vulkan_smoke.timestamp_query_pools[slot_index],
			3u);
	}
	if (hosiery_command_timer_valid &&
		silk_android_vulkan_debug_now_ns(&hosiery_command_end_ns) &&
		hosiery_command_end_ns >= hosiery_command_start_ns &&
		timings != NULL)
	{
		timings->hosiery_command_record_ns =
			hosiery_command_end_ns - hosiery_command_start_ns;
		timings->valid_mask |= SILK_ANDROID_VULKAN_TIMING_HOSIERY_COMMAND_RECORD;
	}
#endif
	vkCmdEndRenderPass(frame_slot->command_buffer);

	result = vkEndCommandBuffer(frame_slot->command_buffer);
#if SILK_DEBUG
	if (command_timer_valid &&
		silk_android_vulkan_debug_now_ns(&command_end_ns) &&
		command_end_ns >= command_start_ns &&
		timings != NULL)
	{
		timings->command_record_ns = command_end_ns - command_start_ns;
		timings->valid_mask |= SILK_ANDROID_VULKAN_TIMING_COMMAND_RECORD;
	}
#endif
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkEndCommandBuffer", result);
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}
	if (draw_count == 0u)
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"Scene draw list is empty; no indexed draws were recorded.");
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}

	render_finished = silk_vk_frame_slots_render_finished(
		&silk_android_vulkan_smoke.frame_slots,
		image_index);
	if (render_finished == VK_NULL_HANDLE)
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"No render-finished semaphore is assigned to the acquired swapchain image.");
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}

	result = silk_vk_frame_slots_reset_current_fence(&silk_android_vulkan_smoke.frame_slots);
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkResetFences(frame slot)", result);
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}

	memset(&submit_info, 0, sizeof(submit_info));
	submit_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submit_info.waitSemaphoreCount = 1u;
	submit_info.pWaitSemaphores = &frame_slot->image_available;
	submit_info.pWaitDstStageMask = &wait_stage;
	submit_info.commandBufferCount = 1u;
	submit_info.pCommandBuffers = &frame_slot->command_buffer;
	submit_info.signalSemaphoreCount = 1u;
	submit_info.pSignalSemaphores = &render_finished;
#if SILK_DEBUG
	submit_timer_valid = silk_android_vulkan_debug_now_ns(&submit_start_ns);
#endif
	result = vkQueueSubmit(
		silk_android_vulkan_smoke.queue,
		1u,
		&submit_info,
		frame_slot->fence);
#if SILK_DEBUG
	if (submit_timer_valid &&
		silk_android_vulkan_debug_now_ns(&submit_end_ns) &&
		submit_end_ns >= submit_start_ns &&
		timings != NULL)
	{
		timings->queue_submit_ns = submit_end_ns - submit_start_ns;
		timings->valid_mask |= SILK_ANDROID_VULKAN_TIMING_QUEUE_SUBMIT;
	}
#endif
	if (result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkQueueSubmit", result);
		if (result == VK_ERROR_DEVICE_LOST)
			silk_android_vulkan_smoke.device_lost = 1;
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}
	silk_vk_frame_slots_mark_image_submitted(
		&silk_android_vulkan_smoke.frame_slots,
		image_index);
#if SILK_DEBUG
	if (silk_android_vulkan_smoke.timestamp_queries_enabled)
		silk_android_vulkan_smoke.timestamp_query_pending[slot_index] = 1;
#endif

	memset(&present_info, 0, sizeof(present_info));
	present_info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
	present_info.waitSemaphoreCount = 1u;
	present_info.pWaitSemaphores = &render_finished;
	present_info.swapchainCount = 1u;
	present_info.pSwapchains = &silk_android_vulkan_smoke.swapchain;
	present_info.pImageIndices = &image_index;
#if SILK_DEBUG
	present_timer_valid = silk_android_vulkan_debug_now_ns(&present_start_ns);
#endif
	present_result = vkQueuePresentKHR(silk_android_vulkan_smoke.present_queue, &present_info);
#if SILK_DEBUG
	if (present_timer_valid &&
		silk_android_vulkan_debug_now_ns(&present_end_ns) &&
		present_end_ns >= present_start_ns &&
		timings != NULL)
	{
		timings->present_ns = present_end_ns - present_start_ns;
		timings->valid_mask |= SILK_ANDROID_VULKAN_TIMING_PRESENT;
	}
#endif
	if (present_result == VK_SUBOPTIMAL_KHR)
	{
		silk_android_vulkan_record_surface_result(present_result);
		presented_suboptimal = 1;
	}
	else if (present_result == VK_ERROR_OUT_OF_DATE_KHR ||
		present_result == VK_ERROR_SURFACE_LOST_KHR)
	{
		silk_android_vulkan_record_surface_result(present_result);
		presented_suboptimal = 1;
	}
	else if (present_result != VK_SUCCESS)
	{
		silk_android_vulkan_log_result("vkQueuePresentKHR", present_result);
		if (present_result == VK_ERROR_DEVICE_LOST)
			silk_android_vulkan_smoke.device_lost = 1;
		return SILK_ANDROID_VULKAN_FRAME_FATAL;
	}

	silk_vk_frame_slots_advance(&silk_android_vulkan_smoke.frame_slots);
	if (acquired_suboptimal || presented_suboptimal)
		return SILK_ANDROID_VULKAN_FRAME_RECREATE;
	return SILK_ANDROID_VULKAN_FRAME_PRESENTED;
}

void silk_android_vulkan_smoke_destroy(void)
{
	uint32_t index;

	if (silk_android_vulkan_smoke.device != VK_NULL_HANDLE)
	{
		if (!silk_android_vulkan_smoke.device_lost)
		{
			VkResult idle_result = vkDeviceWaitIdle(silk_android_vulkan_smoke.device);
			if (idle_result != VK_SUCCESS && idle_result != VK_ERROR_DEVICE_LOST)
			{
				silk_android_vulkan_log_result("vkDeviceWaitIdle(teardown)", idle_result);
			}
		}

#if SILK_DEBUG
		if (silk_android_vulkan_smoke.pending_texture_upload.device != VK_NULL_HANDLE)
		{
			VkResult texture_cleanup_result = silk_vk_scene_texture_destroy(
				&silk_android_vulkan_smoke.pending_texture_upload);
			if (texture_cleanup_result != VK_SUCCESS)
			{
				silk_android_vulkan_log_result(
					"silk_vk_scene_texture_destroy(pending upload)",
					texture_cleanup_result);
				silk_android_debug_log_event(
					"TEXTURE_UPLOAD_SMOKE cleanup=failed; Vulkan device retained.");
				return;
			}
			silk_android_debug_log_event(
				"TEXTURE_UPLOAD_SMOKE cleanup=completed.");
		}
#endif
		for (index = 0u; index < SILK_VK_FRAME_SLOT_COUNT; ++index)
		{
			silk_vk_scene_gpu_geometry_destroy(
				silk_android_vulkan_smoke.device,
				&silk_android_vulkan_smoke.scene_gpu_geometry[index]);
		}
		silk_vk_scene_hosiery_pipelines_destroy(
			silk_android_vulkan_smoke.device,
			&silk_android_vulkan_smoke.hosiery_pipelines);
		silk_vk_scene_graphics_pipeline_destroy(
			silk_android_vulkan_smoke.device,
			&silk_android_vulkan_smoke.scene_graphics_pipeline);
		silk_vk_scene_frame_resources_destroy(
			&silk_android_vulkan_smoke.scene_frame_resources);
#if SILK_DEBUG
		for (index = 0u; index < SILK_VK_FRAME_SLOT_COUNT; ++index)
		{
			if (silk_android_vulkan_smoke.timestamp_query_pools[index] != VK_NULL_HANDLE)
				vkDestroyQueryPool(silk_android_vulkan_smoke.device, silk_android_vulkan_smoke.timestamp_query_pools[index], NULL);
		}
#endif
		silk_vk_scene_pipeline_layout_destroy(
			silk_android_vulkan_smoke.device,
			&silk_android_vulkan_smoke.scene_pipeline_layout);
		silk_vk_scene_shader_modules_destroy(
			silk_android_vulkan_smoke.device,
			&silk_android_vulkan_smoke.scene_shader_modules);
		silk_vk_frame_slots_destroy(&silk_android_vulkan_smoke.frame_slots);

		if (silk_android_vulkan_smoke.framebuffers != NULL)
		{
			for (index = 0; index < silk_android_vulkan_smoke.image_count; ++index)
			{
				if (silk_android_vulkan_smoke.framebuffers[index] != VK_NULL_HANDLE)
				{
					vkDestroyFramebuffer(
						silk_android_vulkan_smoke.device,
						silk_android_vulkan_smoke.framebuffers[index],
						NULL);
				}
			}
		}

		if (silk_android_vulkan_smoke.render_pass != VK_NULL_HANDLE)
		{
			vkDestroyRenderPass(silk_android_vulkan_smoke.device, silk_android_vulkan_smoke.render_pass, NULL);
		}

		if (silk_android_vulkan_smoke.image_views != NULL)
		{
			for (index = 0; index < silk_android_vulkan_smoke.image_count; ++index)
			{
				if (silk_android_vulkan_smoke.image_views[index] != VK_NULL_HANDLE)
				{
					vkDestroyImageView(
						silk_android_vulkan_smoke.device,
						silk_android_vulkan_smoke.image_views[index],
						NULL);
				}
			}
		}

		if (silk_android_vulkan_smoke.depth_image_views != NULL)
		{
			for (index = 0u; index < silk_android_vulkan_smoke.image_count; ++index)
			{
				if (silk_android_vulkan_smoke.depth_image_views[index] != VK_NULL_HANDLE)
				{
					vkDestroyImageView(
						silk_android_vulkan_smoke.device,
						silk_android_vulkan_smoke.depth_image_views[index],
						NULL);
				}
			}
		}

		if (silk_android_vulkan_smoke.depth_images != NULL)
		{
			for (index = 0u; index < silk_android_vulkan_smoke.image_count; ++index)
			{
				if (silk_android_vulkan_smoke.depth_images[index] != VK_NULL_HANDLE)
					vkDestroyImage(silk_android_vulkan_smoke.device, silk_android_vulkan_smoke.depth_images[index], NULL);
			}
		}

		if (silk_android_vulkan_smoke.depth_memories != NULL)
		{
			for (index = 0u; index < silk_android_vulkan_smoke.image_count; ++index)
			{
				if (silk_android_vulkan_smoke.depth_memories[index] != VK_NULL_HANDLE)
					vkFreeMemory(silk_android_vulkan_smoke.device, silk_android_vulkan_smoke.depth_memories[index], NULL);
			}
		}

		if (silk_android_vulkan_smoke.swapchain != VK_NULL_HANDLE)
		{
			vkDestroySwapchainKHR(silk_android_vulkan_smoke.device, silk_android_vulkan_smoke.swapchain, NULL);
		}


		vkDestroyDevice(silk_android_vulkan_smoke.device, NULL);
	}

	free(silk_android_vulkan_smoke.framebuffers);
	free(silk_android_vulkan_smoke.depth_image_views);
	free(silk_android_vulkan_smoke.depth_memories);
	free(silk_android_vulkan_smoke.depth_images);
	free(silk_android_vulkan_smoke.image_views);
	free(silk_android_vulkan_smoke.images);

	if (silk_android_vulkan_smoke.surface != VK_NULL_HANDLE &&
		silk_android_vulkan_smoke.instance != VK_NULL_HANDLE)
	{
		vkDestroySurfaceKHR(silk_android_vulkan_smoke.instance, silk_android_vulkan_smoke.surface, NULL);
	}
	if (silk_android_vulkan_smoke.instance != VK_NULL_HANDLE)
	{
		vkDestroyInstance(silk_android_vulkan_smoke.instance, NULL);
	}
	if (silk_android_vulkan_smoke.window != NULL)
	{
		ANativeWindow_release(silk_android_vulkan_smoke.window);
	}

	memset(&silk_android_vulkan_smoke, 0, sizeof(silk_android_vulkan_smoke));
}

static int silk_android_vulkan_smoke_create_internal(
	ANativeWindow *window,
	AAssetManager *asset_manager,
	const SilkRendererSceneGeometry *scene_geometry,
	int allow_retry);

static int silk_android_vulkan_smoke_retry(
	ANativeWindow *window,
	AAssetManager *asset_manager,
	const SilkRendererSceneGeometry *scene_geometry,
	int allow_retry)
{
	int retry_result;

	if (!allow_retry ||
		silk_android_vulkan_smoke.device_lost ||
		(silk_android_vulkan_smoke.swapchain_status != VK_SUBOPTIMAL_KHR &&
		 silk_android_vulkan_smoke.swapchain_status != VK_ERROR_OUT_OF_DATE_KHR &&
		 silk_android_vulkan_smoke.swapchain_status != VK_ERROR_SURFACE_LOST_KHR))
	{
		return 0;
	}

	__android_log_print(
		ANDROID_LOG_WARN,
		SILK_ANDROID_VULKAN_LOG_TAG,
		"Recreating complete Android surface/swapchain after %s.",
		silk_android_vulkan_result_name(silk_android_vulkan_smoke.swapchain_status));
	ANativeWindow_acquire(window);
	silk_android_vulkan_smoke_destroy();
	retry_result = silk_android_vulkan_smoke_create_internal(
		window, asset_manager, scene_geometry, 0);
	ANativeWindow_release(window);
	return retry_result;
}

static int silk_android_vulkan_smoke_create_internal(
	ANativeWindow *window,
	AAssetManager *asset_manager,
	const SilkRendererSceneGeometry *scene_geometry,
	int allow_retry)
{
	SilkVkSceneGeometry packed_geometry = {0};
	uint32_t slot_index;
	int present_ok;

	if (window == NULL || asset_manager == NULL || scene_geometry == NULL)
	{
		__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_VULKAN_LOG_TAG, "Cannot create Vulkan surface or load shaders without a window and AAssetManager.");
		return 0;
	}

	silk_android_vulkan_smoke_destroy();
	if (silk_android_vulkan_smoke.device != VK_NULL_HANDLE ||
		silk_android_vulkan_smoke.instance != VK_NULL_HANDLE ||
		silk_android_vulkan_smoke.window != NULL)
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"Previous Vulkan device resources remain owned after teardown; refusing to overwrite them.");
		return 0;
	}
	silk_android_vulkan_smoke.window = window;
	ANativeWindow_acquire(window);

	if (!silk_android_vulkan_create_instance() ||
		!silk_android_vulkan_create_surface() ||
		!silk_android_vulkan_select_physical_device() ||
		!silk_android_vulkan_create_device())
	{
		silk_android_vulkan_smoke_destroy();
		return 0;
	}

#if SILK_DEBUG
	silk_android_vulkan_texture_upload_smoke();
	silk_android_vulkan_texture_asset_upload_smoke(asset_manager);
#endif

	if (!silk_vk_scene_pack_geometry(scene_geometry, &packed_geometry))
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"CPU scene inventory could not be packed for the Vulkan ABI.");
		silk_android_vulkan_smoke_destroy();
		return 0;
	}

	for (slot_index = 0u; slot_index < SILK_VK_FRAME_SLOT_COUNT; ++slot_index)
	{
		if (!silk_vk_scene_gpu_geometry_create(
			silk_android_vulkan_smoke.physical_device,
			silk_android_vulkan_smoke.device,
			&packed_geometry,
			&silk_android_vulkan_smoke.scene_gpu_geometry[slot_index]))
		{
			silk_vk_scene_destroy_geometry(&packed_geometry);
			silk_android_vulkan_smoke_destroy();
			return 0;
		}
	}
	silk_vk_scene_destroy_geometry(&packed_geometry);

	if (!silk_vk_scene_shader_modules_create(
		asset_manager,
		silk_android_vulkan_smoke.device,
		&silk_android_vulkan_smoke.scene_shader_modules))
	{
		silk_android_vulkan_smoke_destroy();
		return 0;
	}

	if (!silk_vk_scene_pipeline_layout_create(
		silk_android_vulkan_smoke.physical_device,
		silk_android_vulkan_smoke.device,
		&silk_android_vulkan_smoke.scene_pipeline_layout))
	{
		silk_android_vulkan_smoke_destroy();
		return 0;
	}

	if (!silk_android_vulkan_create_swapchain())
	{
		if (silk_android_vulkan_smoke_retry(window, asset_manager, scene_geometry, allow_retry))
		{
			return 1;
		}
		silk_android_vulkan_smoke_destroy();
		return 0;
	}

	if (!silk_vk_scene_graphics_pipeline_create(
			silk_android_vulkan_smoke.physical_device,
			silk_android_vulkan_smoke.device,
			silk_android_vulkan_smoke.render_pass,
			&silk_android_vulkan_smoke.scene_shader_modules,
			&silk_android_vulkan_smoke.scene_pipeline_layout,
			&silk_android_vulkan_smoke.scene_graphics_pipeline) ||
		!silk_vk_scene_hosiery_pipelines_create(
			silk_android_vulkan_smoke.physical_device,
			silk_android_vulkan_smoke.device,
			silk_android_vulkan_smoke.render_pass,
			&silk_android_vulkan_smoke.scene_shader_modules,
			&silk_android_vulkan_smoke.scene_pipeline_layout,
			&silk_android_vulkan_smoke.hosiery_pipelines))
	{
		silk_android_vulkan_smoke_destroy();
		return 0;
	}

	if (!silk_android_vulkan_create_frame_slots())
	{
		silk_android_vulkan_smoke_destroy();
		return 0;
	}

	if (!silk_vk_scene_frame_resources_create(
		silk_android_vulkan_smoke.physical_device,
		silk_android_vulkan_smoke.device,
		&silk_android_vulkan_smoke.scene_pipeline_layout,
		&silk_android_vulkan_smoke.scene_frame_resources))
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_VULKAN_LOG_TAG,
			"Per-frame UBO/descriptor resource creation failed.");
		silk_android_vulkan_smoke_destroy();
		return 0;
	}

	present_ok = silk_android_vulkan_present_clear();
	if ((!present_ok || silk_android_vulkan_smoke.swapchain_dirty) &&
		silk_android_vulkan_smoke_retry(window, asset_manager, scene_geometry, allow_retry))
	{
		return 1;
	}

	if (!present_ok || silk_android_vulkan_smoke.swapchain_dirty)
	{
		__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_VULKAN_LOG_TAG, "Vulkan surface/swapchain smoke failed or remained suboptimal after the bounded retry.");
		silk_android_vulkan_smoke_destroy();
		return 0;
	}

	return 1;
}

int silk_android_vulkan_smoke_create(
	ANativeWindow *window,
	AAssetManager *asset_manager,
	const SilkRendererSceneGeometry *scene_geometry)
{
	return silk_android_vulkan_smoke_create_internal(
		window, asset_manager, scene_geometry, 1);
}
