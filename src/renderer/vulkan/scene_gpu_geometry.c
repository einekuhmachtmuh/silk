#include "scene_gpu_geometry.h"

#include <android/log.h>

#include <stdint.h>
#include <string.h>

#define SILK_VK_SCENE_GPU_GEOMETRY_LOG_TAG "SilkVkSceneGpuGeometry"

static void silk_vk_scene_gpu_geometry_log_result(
	const char *operation,
	VkResult result)
{
	__android_log_print(
		ANDROID_LOG_ERROR,
		SILK_VK_SCENE_GPU_GEOMETRY_LOG_TAG,
		"%s failed: VkResult=%d.",
		operation,
		(int)result);
}

static int silk_vk_scene_gpu_geometry_is_empty(
	const SilkVkSceneGpuGeometry *geometry)
{
	return geometry != NULL &&
		geometry->buffer == VK_NULL_HANDLE &&
		geometry->memory == VK_NULL_HANDLE &&
		geometry->vertex_offset == 0u &&
		geometry->index_offset == 0u &&
		geometry->allocation_size == 0u &&
		geometry->buffer_size == 0u &&
		geometry->vertex_count == 0u &&
		geometry->index_count == 0u &&
		geometry->mesh_count == 0u &&
		geometry->memory_type_index == 0u &&
		geometry->memory_properties == 0u;
}

static int silk_vk_scene_gpu_geometry_find_memory_type(
	VkPhysicalDevice physical_device,
	uint32_t memory_type_bits,
	uint32_t *memory_type_index,
	VkMemoryPropertyFlags *memory_properties)
{
	VkPhysicalDeviceMemoryProperties properties;
	uint32_t index;
	uint32_t selected_index = UINT32_MAX;
	unsigned int selected_score = 0u;

	if (physical_device == VK_NULL_HANDLE ||
		memory_type_index == NULL ||
		memory_properties == NULL)
	{
		return 0;
	}

	vkGetPhysicalDeviceMemoryProperties(physical_device, &properties);
	for (index = 0u; index < properties.memoryTypeCount; ++index)
	{
		const VkMemoryPropertyFlags flags = properties.memoryTypes[index].propertyFlags;
		unsigned int score = 0u;

		if ((memory_type_bits & (1u << index)) == 0u ||
			(flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) == 0u)
		{
			continue;
		}

		if ((flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0u)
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
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_GPU_GEOMETRY_LOG_TAG,
			"No HOST_VISIBLE memory type is compatible with the scene buffer.");
		return 0;
	}

	*memory_type_index = selected_index;
	*memory_properties = properties.memoryTypes[selected_index].propertyFlags;
	return 1;
}

int silk_vk_scene_gpu_geometry_create(
	VkPhysicalDevice physical_device,
	VkDevice device,
	const SilkVkSceneGeometry *source,
	SilkVkSceneGpuGeometry *result)
{
	SilkVkSceneGpuGeometry pending = {0};
	VkBufferCreateInfo buffer_info;
	VkMemoryRequirements memory_requirements;
	VkMemoryAllocateInfo allocation_info;
	VkMappedMemoryRange flush_range;
	void *mapped_memory = NULL;
	VkDeviceSize vertex_bytes;
	VkDeviceSize index_bytes;
	VkResult vk_result;

	if (physical_device == VK_NULL_HANDLE ||
		device == VK_NULL_HANDLE ||
		source == NULL ||
		result == NULL ||
		!silk_vk_scene_gpu_geometry_is_empty(result) ||
		!silk_vk_scene_validate_geometry(source))
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_GPU_GEOMETRY_LOG_TAG,
			"Invalid arguments, invalid source geometry or non-empty output.");
		return 0;
	}

	if ((VkDeviceSize)source->vertex_count >
			(VkDeviceSize)(UINT64_MAX / sizeof(*source->vertices)) ||
		(VkDeviceSize)source->index_count >
			(VkDeviceSize)(UINT64_MAX / sizeof(*source->indices)))
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_GPU_GEOMETRY_LOG_TAG,
			"Scene geometry byte-size calculation overflowed.");
		return 0;
	}

	vertex_bytes = (VkDeviceSize)source->vertex_count * sizeof(*source->vertices);
	index_bytes = (VkDeviceSize)source->index_count * sizeof(*source->indices);
	if (vertex_bytes == 0u || index_bytes == 0u ||
		vertex_bytes > UINT64_MAX - index_bytes)
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_GPU_GEOMETRY_LOG_TAG,
			"Scene geometry buffer size is empty or overflows VkDeviceSize.");
		return 0;
	}

	pending.vertex_offset = 0u;
	pending.index_offset = vertex_bytes;
	pending.buffer_size = vertex_bytes + index_bytes;
	pending.vertex_count = source->vertex_count;
	pending.index_count = source->index_count;
	pending.mesh_count = source->mesh_count;
	memcpy(pending.mesh_ranges, source->mesh_ranges, sizeof(pending.mesh_ranges));

	memset(&buffer_info, 0, sizeof(buffer_info));
	buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	buffer_info.size = pending.buffer_size;
	buffer_info.usage =
		VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
		VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
	buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

	vk_result = vkCreateBuffer(device, &buffer_info, NULL, &pending.buffer);
	if (vk_result != VK_SUCCESS)
	{
		silk_vk_scene_gpu_geometry_log_result("vkCreateBuffer", vk_result);
		goto failure;
	}

	vkGetBufferMemoryRequirements(device, pending.buffer, &memory_requirements);
	if (!silk_vk_scene_gpu_geometry_find_memory_type(
		physical_device,
		memory_requirements.memoryTypeBits,
		&pending.memory_type_index,
		&pending.memory_properties))
	{
		goto failure;
	}

	memset(&allocation_info, 0, sizeof(allocation_info));
	allocation_info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	allocation_info.allocationSize = memory_requirements.size;
	allocation_info.memoryTypeIndex = pending.memory_type_index;
	vk_result = vkAllocateMemory(device, &allocation_info, NULL, &pending.memory);
	if (vk_result != VK_SUCCESS)
	{
		silk_vk_scene_gpu_geometry_log_result("vkAllocateMemory", vk_result);
		goto failure;
	}

	pending.allocation_size = memory_requirements.size;
	vk_result = vkBindBufferMemory(device, pending.buffer, pending.memory, 0u);
	if (vk_result != VK_SUCCESS)
	{
		silk_vk_scene_gpu_geometry_log_result("vkBindBufferMemory", vk_result);
		goto failure;
	}

	vk_result = vkMapMemory(
		device,
		pending.memory,
		0u,
		VK_WHOLE_SIZE,
		0u,
		&mapped_memory);
	if (vk_result != VK_SUCCESS)
	{
		silk_vk_scene_gpu_geometry_log_result("vkMapMemory", vk_result);
		goto failure;
	}

	memcpy(mapped_memory, source->vertices, (size_t)vertex_bytes);
	memcpy(
		(uint8_t *)mapped_memory + (size_t)pending.index_offset,
		source->indices,
		(size_t)index_bytes);

	if ((pending.memory_properties & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) == 0u)
	{
		/* Offset zero is atom-aligned; VK_WHOLE_SIZE extends the flush to allocation end. */
		memset(&flush_range, 0, sizeof(flush_range));
		flush_range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
		flush_range.memory = pending.memory;
		flush_range.offset = 0u;
		flush_range.size = VK_WHOLE_SIZE;
		vk_result = vkFlushMappedMemoryRanges(device, 1u, &flush_range);
		vkUnmapMemory(device, pending.memory);
		mapped_memory = NULL;
		if (vk_result != VK_SUCCESS)
		{
			silk_vk_scene_gpu_geometry_log_result("vkFlushMappedMemoryRanges", vk_result);
			goto failure;
		}
	}
	else
	{
		vkUnmapMemory(device, pending.memory);
		mapped_memory = NULL;
	}

	*result = pending;
	__android_log_print(
		ANDROID_LOG_INFO,
		SILK_VK_SCENE_GPU_GEOMETRY_LOG_TAG,
		"Uploaded bootstrap scene snapshot: meshes=%u vertices=%u indices=%u bytes=%llu memoryType=%u properties=0x%x.",
		pending.mesh_count,
		pending.vertex_count,
		pending.index_count,
		(unsigned long long)pending.buffer_size,
		pending.memory_type_index,
		(unsigned int)pending.memory_properties);
	return 1;

failure:
	if (mapped_memory != NULL)
		vkUnmapMemory(device, pending.memory);
	if (pending.buffer != VK_NULL_HANDLE)
		vkDestroyBuffer(device, pending.buffer, NULL);
	if (pending.memory != VK_NULL_HANDLE)
		vkFreeMemory(device, pending.memory, NULL);
	return 0;
}

static int silk_vk_scene_gpu_geometry_has_same_topology(
	const SilkVkSceneGpuGeometry *destination,
	const SilkVkSceneGeometry *source)
{
	size_t index;

	if (destination == NULL || source == NULL ||
		destination->buffer == VK_NULL_HANDLE ||
		destination->memory == VK_NULL_HANDLE ||
		destination->allocation_size < destination->buffer_size ||
		(destination->memory_properties & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) == 0u ||
		destination->vertex_count != source->vertex_count ||
		destination->index_count != source->index_count ||
		destination->mesh_count != source->mesh_count)
	{
		return 0;
	}

	for (index = 0u; index < source->mesh_count; ++index)
	{
		const SilkVkSceneMeshRange *left = &destination->mesh_ranges[index];
		const SilkVkSceneMeshRange *right = &source->mesh_ranges[index];

		if (left->role != right->role ||
			left->material != right->material ||
			left->vertex_layout != right->vertex_layout ||
			left->first_index != right->first_index ||
			left->index_count != right->index_count ||
			left->vertex_offset != right->vertex_offset ||
			left->vertex_count != right->vertex_count ||
			left->side != right->side ||
			left->flags != right->flags)
		{
			return 0;
		}
	}

	return 1;
}

int silk_vk_scene_gpu_geometry_update(
	VkDevice device,
	const SilkVkSceneGeometry *source,
	SilkVkSceneGpuGeometry *geometry)
{
	VkMappedMemoryRange flush_range;
	void *mapped_memory = NULL;
	VkResult vk_result;
	VkDeviceSize vertex_bytes;
	VkDeviceSize index_bytes;

	if (device == VK_NULL_HANDLE ||
		source == NULL ||
		geometry == NULL ||
		!silk_vk_scene_validate_geometry(source) ||
		!silk_vk_scene_gpu_geometry_has_same_topology(geometry, source))
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_GPU_GEOMETRY_LOG_TAG,
			"Dynamic scene upload rejected: invalid source or topology differs from the allocated GPU buffer.");
		return 0;
	}

	vertex_bytes = (VkDeviceSize)source->vertex_count * sizeof(*source->vertices);
	index_bytes = (VkDeviceSize)source->index_count * sizeof(*source->indices);
	if (vertex_bytes == 0u ||
		index_bytes == 0u ||
		vertex_bytes > geometry->buffer_size ||
		index_bytes != geometry->buffer_size - vertex_bytes ||
		geometry->index_offset != vertex_bytes)
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_GPU_GEOMETRY_LOG_TAG,
			"Dynamic scene upload byte layout does not match the allocated GPU buffer.");
		return 0;
	}

	vk_result = vkMapMemory(
		device,
		geometry->memory,
		0u,
		VK_WHOLE_SIZE,
		0u,
		&mapped_memory);
	if (vk_result != VK_SUCCESS)
	{
		silk_vk_scene_gpu_geometry_log_result("vkMapMemory(dynamic scene upload)", vk_result);
		return 0;
	}

	memcpy(mapped_memory, source->vertices, (size_t)vertex_bytes);
	memcpy(
		(uint8_t *)mapped_memory + (size_t)geometry->index_offset,
		source->indices,
		(size_t)index_bytes);

	if ((geometry->memory_properties & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) == 0u)
	{
		memset(&flush_range, 0, sizeof(flush_range));
		flush_range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
		flush_range.memory = geometry->memory;
		flush_range.offset = 0u;
		flush_range.size = VK_WHOLE_SIZE;
		vk_result = vkFlushMappedMemoryRanges(device, 1u, &flush_range);
		vkUnmapMemory(device, geometry->memory);
		if (vk_result != VK_SUCCESS)
		{
			silk_vk_scene_gpu_geometry_log_result("vkFlushMappedMemoryRanges(dynamic scene upload)", vk_result);
			return 0;
		}
	}
	else
	{
		vkUnmapMemory(device, geometry->memory);
	}

	memcpy(geometry->mesh_ranges, source->mesh_ranges, sizeof(geometry->mesh_ranges));
	__android_log_print(
		ANDROID_LOG_DEBUG,
		SILK_VK_SCENE_GPU_GEOMETRY_LOG_TAG,
		"Updated dynamic scene snapshot: meshes=%u vertices=%u indices=%u bytes=%llu.",
		geometry->mesh_count,
		geometry->vertex_count,
		geometry->index_count,
		(unsigned long long)geometry->buffer_size);
	return 1;
}

void silk_vk_scene_gpu_geometry_destroy(
	VkDevice device,
	SilkVkSceneGpuGeometry *geometry)
{
	if (geometry == NULL || device == VK_NULL_HANDLE)
		return;

	if (geometry->buffer != VK_NULL_HANDLE)
		vkDestroyBuffer(device, geometry->buffer, NULL);
	if (geometry->memory != VK_NULL_HANDLE)
		vkFreeMemory(device, geometry->memory, NULL);

	*geometry = (SilkVkSceneGpuGeometry){0};
}
