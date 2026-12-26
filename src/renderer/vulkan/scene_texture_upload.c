#include "scene_texture_upload.h"

#include <android/log.h>

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define SILK_VK_SCENE_TEXTURE_LOG_TAG "SilkVkSceneTexture"

static void silk_vk_scene_texture_log_result(
	const char *operation,
	VkResult result)
{
	__android_log_print(
		ANDROID_LOG_ERROR,
		SILK_VK_SCENE_TEXTURE_LOG_TAG,
		"%s failed: VkResult=%d.",
		operation,
		(int)result);
}

static int silk_vk_scene_texture_is_empty(
	const SilkVkSceneTexture *texture)
{
	return texture != NULL &&
		texture->device == VK_NULL_HANDLE &&
		texture->image == VK_NULL_HANDLE &&
		texture->memory == VK_NULL_HANDLE &&
		texture->view == VK_NULL_HANDLE &&
		texture->width == 0u &&
		texture->height == 0u &&
		texture->format == VK_FORMAT_UNDEFINED &&
		texture->layout == VK_IMAGE_LAYOUT_UNDEFINED &&
		texture->upload_queue == VK_NULL_HANDLE &&
		texture->upload_command_pool == VK_NULL_HANDLE &&
		texture->upload_fence == VK_NULL_HANDLE &&
		texture->upload_staging_buffer == VK_NULL_HANDLE &&
		texture->upload_staging_memory == VK_NULL_HANDLE &&
		texture->upload_pending == VK_FALSE;
}

static int silk_vk_scene_texture_validate_source(
	const SilkVkSceneTexturePixels *source,
	size_t *row_bytes,
	size_t *upload_size_bytes)
{
	size_t required_source_bytes;
	size_t width_size;
	size_t height_size;

	if (source == NULL ||
		row_bytes == NULL ||
		upload_size_bytes == NULL ||
		source->pixels == NULL ||
		source->width == 0u ||
		source->height == 0u ||
		(source->format != VK_FORMAT_R8G8B8A8_UNORM &&
		 source->format != VK_FORMAT_R8G8B8A8_SRGB &&
		 source->format != VK_FORMAT_B8G8R8A8_UNORM &&
		 source->format != VK_FORMAT_B8G8R8A8_SRGB))
	{
		return 0;
	}

	width_size = (size_t)source->width;
	height_size = (size_t)source->height;
	if (width_size > SIZE_MAX / 4u)
		return 0;

	*row_bytes = width_size * 4u;
	if (source->row_stride_bytes < *row_bytes)
		return 0;

	if (height_size - 1u >
		(SIZE_MAX - *row_bytes) / source->row_stride_bytes)
	{
		return 0;
	}
	required_source_bytes =
		(height_size - 1u) * source->row_stride_bytes + *row_bytes;
	if (source->pixel_size_bytes < required_source_bytes)
		return 0;

	if (height_size > SIZE_MAX / *row_bytes)
		return 0;
	*upload_size_bytes = height_size * *row_bytes;
	return *upload_size_bytes != 0u;
}

static int silk_vk_scene_texture_find_memory_type(
	VkPhysicalDevice physical_device,
	uint32_t memory_type_bits,
	VkMemoryPropertyFlags required_flags,
	VkMemoryPropertyFlags preferred_flags,
	uint32_t *memory_type_index,
	VkMemoryPropertyFlags *selected_flags)
{
	VkPhysicalDeviceMemoryProperties properties;
	uint32_t index;
	uint32_t selected_index = UINT32_MAX;
	unsigned int selected_score = 0u;

	if (physical_device == VK_NULL_HANDLE ||
		memory_type_index == NULL ||
		selected_flags == NULL)
	{
		return 0;
	}

	vkGetPhysicalDeviceMemoryProperties(physical_device, &properties);
	for (index = 0u; index < properties.memoryTypeCount; ++index)
	{
		const VkMemoryPropertyFlags flags =
			properties.memoryTypes[index].propertyFlags;
		unsigned int score = 0u;

		if ((memory_type_bits & (1u << index)) == 0u ||
			(flags & required_flags) != required_flags)
		{
			continue;
		}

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
	*selected_flags = properties.memoryTypes[selected_index].propertyFlags;
	return 1;
}

static void silk_vk_scene_texture_release_upload_objects(
	VkDevice device,
	VkCommandPool command_pool,
	VkFence upload_fence,
	VkBuffer staging_buffer,
	VkDeviceMemory staging_memory,
	VkImage image,
	VkDeviceMemory image_memory,
	VkImageView image_view,
	void *mapped_pixels)
{
	if (mapped_pixels != NULL && staging_memory != VK_NULL_HANDLE)
		vkUnmapMemory(device, staging_memory);

	if (image_view != VK_NULL_HANDLE)
		vkDestroyImageView(device, image_view, NULL);
	if (image != VK_NULL_HANDLE)
		vkDestroyImage(device, image, NULL);
	if (image_memory != VK_NULL_HANDLE)
		vkFreeMemory(device, image_memory, NULL);

	if (staging_buffer != VK_NULL_HANDLE)
		vkDestroyBuffer(device, staging_buffer, NULL);
	if (staging_memory != VK_NULL_HANDLE)
		vkFreeMemory(device, staging_memory, NULL);

	if (upload_fence != VK_NULL_HANDLE)
		vkDestroyFence(device, upload_fence, NULL);
	if (command_pool != VK_NULL_HANDLE)
		vkDestroyCommandPool(device, command_pool, NULL);
}

VkResult silk_vk_scene_texture_create(
	VkPhysicalDevice physical_device,
	VkDevice device,
	VkQueue queue,
	uint32_t queue_family_index,
	const SilkVkSceneTexturePixels *source,
	SilkVkSceneTexture *texture)
{
	SilkVkSceneTexture pending_texture = {0};
	VkFormatProperties format_properties;
	VkImageFormatProperties image_format_properties;
	VkBufferCreateInfo staging_buffer_info;
	VkMemoryRequirements staging_memory_requirements;
	VkMemoryAllocateInfo staging_allocation_info;
	VkMappedMemoryRange flush_range;
	VkImageCreateInfo image_info;
	VkMemoryRequirements image_memory_requirements;
	VkMemoryAllocateInfo image_allocation_info;
	VkCommandPoolCreateInfo command_pool_info;
	VkCommandBufferAllocateInfo command_buffer_info;
	VkCommandBufferBeginInfo command_begin_info;
	VkImageMemoryBarrier image_barrier;
	VkBufferImageCopy copy_region;
	VkFenceCreateInfo fence_info;
	VkSubmitInfo submit_info;
	VkImageViewCreateInfo image_view_info;
	VkCommandPool command_pool = VK_NULL_HANDLE;
	VkCommandBuffer command_buffer = VK_NULL_HANDLE;
	VkFence upload_fence = VK_NULL_HANDLE;
	VkBuffer staging_buffer = VK_NULL_HANDLE;
	VkDeviceMemory staging_memory = VK_NULL_HANDLE;
	VkImage image = VK_NULL_HANDLE;
	VkDeviceMemory image_memory = VK_NULL_HANDLE;
	VkImageView image_view = VK_NULL_HANDLE;
	VkMemoryPropertyFlags staging_memory_flags = 0u;
	VkMemoryPropertyFlags image_memory_flags = 0u;
	uint32_t staging_memory_type_index;
	uint32_t image_memory_type_index;
	size_t row_bytes;
	size_t upload_size_bytes;
	uint32_t row;
	void *mapped_pixels = NULL;
	VkResult result;

	if (physical_device == VK_NULL_HANDLE ||
		device == VK_NULL_HANDLE ||
		queue == VK_NULL_HANDLE ||
		texture == NULL ||
		!silk_vk_scene_texture_is_empty(texture) ||
		!silk_vk_scene_texture_validate_source(source, &row_bytes, &upload_size_bytes))
	{
		return VK_ERROR_INITIALIZATION_FAILED;
	}

	vkGetPhysicalDeviceFormatProperties(
		physical_device,
		source->format,
		&format_properties);
	if ((format_properties.optimalTilingFeatures &
		(VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
		 VK_FORMAT_FEATURE_TRANSFER_DST_BIT)) !=
		(VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT |
		 VK_FORMAT_FEATURE_TRANSFER_DST_BIT))
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_TEXTURE_LOG_TAG,
			"Requested four-channel 8-bit format does not support optimal sampled-image and transfer-destination use.");
		return VK_ERROR_FORMAT_NOT_SUPPORTED;
	}

	result = vkGetPhysicalDeviceImageFormatProperties(
		physical_device,
		source->format,
		VK_IMAGE_TYPE_2D,
		VK_IMAGE_TILING_OPTIMAL,
		VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		0u,
		&image_format_properties);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_texture_log_result(
			"vkGetPhysicalDeviceImageFormatProperties(texture)",
			result);
		return result;
	}

	if (source->width > image_format_properties.maxExtent.width ||
		source->height > image_format_properties.maxExtent.height ||
		image_format_properties.maxMipLevels < 1u ||
		image_format_properties.maxArrayLayers < 1u ||
		(image_format_properties.sampleCounts & VK_SAMPLE_COUNT_1_BIT) == 0u)
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_TEXTURE_LOG_TAG,
			"Requested RGBA8 image extent or sample count exceeds queried device limits.");
		return VK_ERROR_FORMAT_NOT_SUPPORTED;
	}

	memset(&staging_buffer_info, 0, sizeof(staging_buffer_info));
	staging_buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	staging_buffer_info.size = (VkDeviceSize)upload_size_bytes;
	staging_buffer_info.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
	staging_buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

	result = vkCreateBuffer(device, &staging_buffer_info, NULL, &staging_buffer);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_texture_log_result("vkCreateBuffer(texture staging)", result);
		goto failure;
	}

	vkGetBufferMemoryRequirements(device, staging_buffer, &staging_memory_requirements);
	if (staging_memory_requirements.size < staging_buffer_info.size ||
		staging_memory_requirements.size == 0u ||
		!silk_vk_scene_texture_find_memory_type(
			physical_device,
			staging_memory_requirements.memoryTypeBits,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
			VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			&staging_memory_type_index,
			&staging_memory_flags))
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_TEXTURE_LOG_TAG,
			"No compatible HOST_VISIBLE memory type is available for the texture staging buffer.");
		result = VK_ERROR_FEATURE_NOT_PRESENT;
		goto failure;
	}

	memset(&staging_allocation_info, 0, sizeof(staging_allocation_info));
	staging_allocation_info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	staging_allocation_info.allocationSize = staging_memory_requirements.size;
	staging_allocation_info.memoryTypeIndex = staging_memory_type_index;
	result = vkAllocateMemory(
		device,
		&staging_allocation_info,
		NULL,
		&staging_memory);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_texture_log_result("vkAllocateMemory(texture staging)", result);
		goto failure;
	}

	result = vkBindBufferMemory(device, staging_buffer, staging_memory, 0u);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_texture_log_result("vkBindBufferMemory(texture staging)", result);
		goto failure;
	}

	result = vkMapMemory(
		device,
		staging_memory,
		0u,
		VK_WHOLE_SIZE,
		0u,
		&mapped_pixels);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_texture_log_result("vkMapMemory(texture staging)", result);
		goto failure;
	}

	for (row = 0u; row < source->height; ++row)
	{
		memcpy(
			(uint8_t *)mapped_pixels + (size_t)row * row_bytes,
			source->pixels + (size_t)row * source->row_stride_bytes,
			row_bytes);
	}

	if ((staging_memory_flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) == 0u)
	{
		memset(&flush_range, 0, sizeof(flush_range));
		flush_range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
		flush_range.memory = staging_memory;
		flush_range.offset = 0u;
		flush_range.size = VK_WHOLE_SIZE;
		result = vkFlushMappedMemoryRanges(device, 1u, &flush_range);
		vkUnmapMemory(device, staging_memory);
		mapped_pixels = NULL;
		if (result != VK_SUCCESS)
		{
			silk_vk_scene_texture_log_result(
				"vkFlushMappedMemoryRanges(texture staging)",
				result);
			goto failure;
		}
	}
	else
	{
		vkUnmapMemory(device, staging_memory);
		mapped_pixels = NULL;
	}

	memset(&image_info, 0, sizeof(image_info));
	image_info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
	image_info.imageType = VK_IMAGE_TYPE_2D;
	image_info.format = source->format;
	image_info.extent.width = source->width;
	image_info.extent.height = source->height;
	image_info.extent.depth = 1u;
	image_info.mipLevels = 1u;
	image_info.arrayLayers = 1u;
	image_info.samples = VK_SAMPLE_COUNT_1_BIT;
	image_info.tiling = VK_IMAGE_TILING_OPTIMAL;
	image_info.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
	image_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	image_info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

	result = vkCreateImage(device, &image_info, NULL, &image);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_texture_log_result("vkCreateImage(texture)", result);
		goto failure;
	}

	vkGetImageMemoryRequirements(device, image, &image_memory_requirements);
	if (image_memory_requirements.size == 0u ||
		!silk_vk_scene_texture_find_memory_type(
			physical_device,
			image_memory_requirements.memoryTypeBits,
			0u,
			VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
			&image_memory_type_index,
			&image_memory_flags))
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_TEXTURE_LOG_TAG,
			"No compatible memory type is available for the optimal-tiled texture image.");
		result = VK_ERROR_FEATURE_NOT_PRESENT;
		goto failure;
	}

	memset(&image_allocation_info, 0, sizeof(image_allocation_info));
	image_allocation_info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	image_allocation_info.allocationSize = image_memory_requirements.size;
	image_allocation_info.memoryTypeIndex = image_memory_type_index;
	result = vkAllocateMemory(device, &image_allocation_info, NULL, &image_memory);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_texture_log_result("vkAllocateMemory(texture image)", result);
		goto failure;
	}

	result = vkBindImageMemory(device, image, image_memory, 0u);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_texture_log_result("vkBindImageMemory(texture)", result);
		goto failure;
	}

	memset(&command_pool_info, 0, sizeof(command_pool_info));
	command_pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
	command_pool_info.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
	command_pool_info.queueFamilyIndex = queue_family_index;
	result = vkCreateCommandPool(device, &command_pool_info, NULL, &command_pool);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_texture_log_result("vkCreateCommandPool(texture upload)", result);
		goto failure;
	}

	memset(&command_buffer_info, 0, sizeof(command_buffer_info));
	command_buffer_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	command_buffer_info.commandPool = command_pool;
	command_buffer_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	command_buffer_info.commandBufferCount = 1u;
	result = vkAllocateCommandBuffers(device, &command_buffer_info, &command_buffer);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_texture_log_result("vkAllocateCommandBuffers(texture upload)", result);
		goto failure;
	}

	memset(&command_begin_info, 0, sizeof(command_begin_info));
	command_begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	command_begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	result = vkBeginCommandBuffer(command_buffer, &command_begin_info);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_texture_log_result("vkBeginCommandBuffer(texture upload)", result);
		goto failure;
	}

	memset(&image_barrier, 0, sizeof(image_barrier));
	image_barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
	image_barrier.srcAccessMask = 0u;
	image_barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
	image_barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	image_barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
	image_barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	image_barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	image_barrier.image = image;
	image_barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	image_barrier.subresourceRange.baseMipLevel = 0u;
	image_barrier.subresourceRange.levelCount = 1u;
	image_barrier.subresourceRange.baseArrayLayer = 0u;
	image_barrier.subresourceRange.layerCount = 1u;
	vkCmdPipelineBarrier(
		command_buffer,
		VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
		VK_PIPELINE_STAGE_TRANSFER_BIT,
		0u,
		0u,
		NULL,
		0u,
		NULL,
		1u,
		&image_barrier);

	memset(&copy_region, 0, sizeof(copy_region));
	copy_region.bufferOffset = 0u;
	copy_region.bufferRowLength = 0u;
	copy_region.bufferImageHeight = 0u;
	copy_region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	copy_region.imageSubresource.mipLevel = 0u;
	copy_region.imageSubresource.baseArrayLayer = 0u;
	copy_region.imageSubresource.layerCount = 1u;
	copy_region.imageOffset.x = 0;
	copy_region.imageOffset.y = 0;
	copy_region.imageOffset.z = 0;
	copy_region.imageExtent.width = source->width;
	copy_region.imageExtent.height = source->height;
	copy_region.imageExtent.depth = 1u;
	vkCmdCopyBufferToImage(
		command_buffer,
		staging_buffer,
		image,
		VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
		1u,
		&copy_region);

	image_barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
	image_barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
	image_barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
	image_barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	vkCmdPipelineBarrier(
		command_buffer,
		VK_PIPELINE_STAGE_TRANSFER_BIT,
		VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
		0u,
		0u,
		NULL,
		0u,
		NULL,
		1u,
		&image_barrier);

	result = vkEndCommandBuffer(command_buffer);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_texture_log_result("vkEndCommandBuffer(texture upload)", result);
		goto failure;
	}

	memset(&fence_info, 0, sizeof(fence_info));
	fence_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	result = vkCreateFence(device, &fence_info, NULL, &upload_fence);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_texture_log_result("vkCreateFence(texture upload)", result);
		goto failure;
	}

	memset(&submit_info, 0, sizeof(submit_info));
	submit_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	submit_info.commandBufferCount = 1u;
	submit_info.pCommandBuffers = &command_buffer;
	result = vkQueueSubmit(queue, 1u, &submit_info, upload_fence);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_texture_log_result("vkQueueSubmit(texture upload)", result);
		goto failure;
	}

	result = vkWaitForFences(device, 1u, &upload_fence, VK_TRUE, UINT64_MAX);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_texture_log_result("vkWaitForFences(texture upload)", result);
		if (result != VK_ERROR_DEVICE_LOST)
		{
			const VkResult idle_result = vkQueueWaitIdle(queue);
			if (idle_result != VK_SUCCESS && idle_result != VK_ERROR_DEVICE_LOST)
			{
				silk_vk_scene_texture_log_result("vkQueueWaitIdle(texture upload recovery)", idle_result);
				pending_texture.device = device;
				pending_texture.image = image;
				pending_texture.memory = image_memory;
				pending_texture.width = source->width;
				pending_texture.height = source->height;
				pending_texture.format = source->format;
				pending_texture.layout = VK_IMAGE_LAYOUT_UNDEFINED;
				pending_texture.upload_queue = queue;
				pending_texture.upload_command_pool = command_pool;
				pending_texture.upload_fence = upload_fence;
				pending_texture.upload_staging_buffer = staging_buffer;
				pending_texture.upload_staging_memory = staging_memory;
				pending_texture.upload_pending = VK_TRUE;
				*texture = pending_texture;
				image = VK_NULL_HANDLE;
				image_memory = VK_NULL_HANDLE;
				image_view = VK_NULL_HANDLE;
				command_pool = VK_NULL_HANDLE;
				upload_fence = VK_NULL_HANDLE;
				staging_buffer = VK_NULL_HANDLE;
				staging_memory = VK_NULL_HANDLE;
				return result;
			}
		}
		goto failure;
	}

	memset(&image_view_info, 0, sizeof(image_view_info));
	image_view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	image_view_info.image = image;
	image_view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
	image_view_info.format = source->format;
	image_view_info.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
	image_view_info.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
	image_view_info.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
	image_view_info.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
	image_view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	image_view_info.subresourceRange.baseMipLevel = 0u;
	image_view_info.subresourceRange.levelCount = 1u;
	image_view_info.subresourceRange.baseArrayLayer = 0u;
	image_view_info.subresourceRange.layerCount = 1u;
	result = vkCreateImageView(device, &image_view_info, NULL, &image_view);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_texture_log_result("vkCreateImageView(texture)", result);
		goto failure;
	}

	pending_texture.device = device;
	pending_texture.image = image;
	pending_texture.memory = image_memory;
	pending_texture.view = image_view;
	pending_texture.width = source->width;
	pending_texture.height = source->height;
	pending_texture.format = source->format;
	pending_texture.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	*texture = pending_texture;

	image = VK_NULL_HANDLE;
	image_memory = VK_NULL_HANDLE;
	image_view = VK_NULL_HANDLE;
	silk_vk_scene_texture_release_upload_objects(
		device,
		command_pool,
		upload_fence,
		staging_buffer,
		staging_memory,
		VK_NULL_HANDLE,
		VK_NULL_HANDLE,
		VK_NULL_HANDLE,
		NULL);

	__android_log_print(
		ANDROID_LOG_INFO,
		SILK_VK_SCENE_TEXTURE_LOG_TAG,
		"Created sampled RGBA8 texture: extent=%ux%u format=%d layout=%d uploadBytes=%zu memoryProperties=0x%x.",
		source->width,
		source->height,
		(int)source->format,
		(int)pending_texture.layout,
		upload_size_bytes,
		(unsigned int)image_memory_flags);
	return VK_SUCCESS;

failure:
	silk_vk_scene_texture_release_upload_objects(
		device,
		command_pool,
		upload_fence,
		staging_buffer,
		staging_memory,
		image,
		image_memory,
		image_view,
		mapped_pixels);
	return result;
}

VkResult silk_vk_scene_texture_destroy(SilkVkSceneTexture *texture)
{
	VkDevice device;

	if (texture == NULL)
		return VK_SUCCESS;

	device = texture->device;
	if (device == VK_NULL_HANDLE)
		return silk_vk_scene_texture_is_empty(texture)
			? VK_SUCCESS
			: VK_ERROR_INITIALIZATION_FAILED;

	if (texture->upload_pending == VK_TRUE)
	{
		VkResult wait_result;

		if (texture->upload_queue == VK_NULL_HANDLE ||
			texture->upload_fence == VK_NULL_HANDLE ||
			texture->upload_command_pool == VK_NULL_HANDLE)
		{
			return VK_ERROR_INITIALIZATION_FAILED;
		}

		wait_result = vkWaitForFences(
			device,
			1u,
			&texture->upload_fence,
			VK_TRUE,
			UINT64_MAX);
		if (wait_result != VK_SUCCESS && wait_result != VK_ERROR_DEVICE_LOST)
		{
			wait_result = vkQueueWaitIdle(texture->upload_queue);
			if (wait_result != VK_SUCCESS && wait_result != VK_ERROR_DEVICE_LOST)
			{
				silk_vk_scene_texture_log_result(
					"vkQueueWaitIdle(texture destroy recovery)",
					wait_result);
				return wait_result;
			}
		}

		silk_vk_scene_texture_release_upload_objects(
			device,
			texture->upload_command_pool,
			texture->upload_fence,
			texture->upload_staging_buffer,
			texture->upload_staging_memory,
			texture->image,
			texture->memory,
			texture->view,
			NULL);
	}
	else
	{
		if (texture->view != VK_NULL_HANDLE)
			vkDestroyImageView(device, texture->view, NULL);
		if (texture->image != VK_NULL_HANDLE)
			vkDestroyImage(device, texture->image, NULL);
		if (texture->memory != VK_NULL_HANDLE)
			vkFreeMemory(device, texture->memory, NULL);
	}

	*texture = (SilkVkSceneTexture){0};
	return VK_SUCCESS;
}
