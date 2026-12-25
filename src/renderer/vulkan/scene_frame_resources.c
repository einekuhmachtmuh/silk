#include "scene_frame_resources.h"

#include <android/log.h>

#include <math.h>
#include <stdint.h>
#include <string.h>

#define SILK_VK_SCENE_FRAME_RESOURCES_LOG_TAG "SilkVkFrameResources"

static void silk_vk_scene_frame_resources_log_result(
	const char *operation,
	VkResult result)
{
	__android_log_print(
		ANDROID_LOG_ERROR,
		SILK_VK_SCENE_FRAME_RESOURCES_LOG_TAG,
		"%s failed: VkResult=%d.",
		operation,
		(int)result);
}

static int silk_vk_scene_frame_resources_is_empty(
	const SilkVkSceneFrameResources *resources)
{
	uint32_t index;

	if (resources == NULL ||
		resources->device != VK_NULL_HANDLE ||
		resources->descriptor_pool != VK_NULL_HANDLE)
	{
		return 0;
	}

	for (index = 0u; index < SILK_VK_FRAME_SLOT_COUNT; ++index)
	{
		const SilkVkSceneFrameResourceSlot *slot = &resources->slots[index];

		if (slot->uniform_buffer != VK_NULL_HANDLE ||
			slot->uniform_memory != VK_NULL_HANDLE ||
			slot->allocation_size != 0u ||
			slot->memory_properties != 0u ||
			slot->mapped_uniform != NULL ||
			slot->descriptor_set != VK_NULL_HANDLE)
		{
			return 0;
		}
	}

	return 1;
}

static int silk_vk_scene_frame_resources_find_memory_type(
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
			SILK_VK_SCENE_FRAME_RESOURCES_LOG_TAG,
			"No HOST_VISIBLE memory type is compatible with the frame UBO.");
		return 0;
	}

	*memory_type_index = selected_index;
	*memory_properties = properties.memoryTypes[selected_index].propertyFlags;
	return 1;
}

static int silk_vk_scene_frame_resources_create_slot(
	VkPhysicalDevice physical_device,
	VkDevice device,
	SilkVkSceneFrameResourceSlot *slot)
{
	VkBufferCreateInfo buffer_info;
	VkMemoryRequirements memory_requirements;
	VkMemoryAllocateInfo allocation_info;
	VkResult result;
	uint32_t memory_type_index;

	if (physical_device == VK_NULL_HANDLE ||
		device == VK_NULL_HANDLE ||
		slot == NULL ||
		slot->uniform_buffer != VK_NULL_HANDLE ||
		slot->uniform_memory != VK_NULL_HANDLE ||
		slot->mapped_uniform != NULL)
	{
		return 0;
	}

	memset(&buffer_info, 0, sizeof(buffer_info));
	buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	buffer_info.size = (VkDeviceSize)sizeof(SilkVkFrameUniform);
	buffer_info.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
	buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

	result = vkCreateBuffer(device, &buffer_info, NULL, &slot->uniform_buffer);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_frame_resources_log_result("vkCreateBuffer(frame UBO)", result);
		return 0;
	}

	vkGetBufferMemoryRequirements(device, slot->uniform_buffer, &memory_requirements);
	if (memory_requirements.size < (VkDeviceSize)sizeof(SilkVkFrameUniform) ||
		!silk_vk_scene_frame_resources_find_memory_type(
			physical_device,
			memory_requirements.memoryTypeBits,
			&memory_type_index,
			&slot->memory_properties))
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_FRAME_RESOURCES_LOG_TAG,
			"Frame UBO memory requirements cannot be satisfied.");
		return 0;
	}

	memset(&allocation_info, 0, sizeof(allocation_info));
	allocation_info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
	allocation_info.allocationSize = memory_requirements.size;
	allocation_info.memoryTypeIndex = memory_type_index;

	result = vkAllocateMemory(device, &allocation_info, NULL, &slot->uniform_memory);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_frame_resources_log_result("vkAllocateMemory(frame UBO)", result);
		return 0;
	}
	slot->allocation_size = memory_requirements.size;

	result = vkBindBufferMemory(device, slot->uniform_buffer, slot->uniform_memory, 0u);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_frame_resources_log_result("vkBindBufferMemory(frame UBO)", result);
		return 0;
	}

	result = vkMapMemory(
		device,
		slot->uniform_memory,
		0u,
		VK_WHOLE_SIZE,
		0u,
		&slot->mapped_uniform);
	if (result != VK_SUCCESS)
	{
		slot->mapped_uniform = NULL;
		silk_vk_scene_frame_resources_log_result("vkMapMemory(frame UBO)", result);
		return 0;
	}

	return 1;
}

int silk_vk_scene_frame_resources_create(
	VkPhysicalDevice physical_device,
	VkDevice device,
	const SilkVkScenePipelineLayout *pipeline_layout,
	SilkVkSceneFrameResources *resources)
{
	SilkVkSceneFrameResources pending = {0};
	VkDescriptorPoolSize pool_size;
	VkDescriptorPoolCreateInfo pool_info;
	VkDescriptorSetLayout layouts[SILK_VK_FRAME_SLOT_COUNT];
	VkDescriptorSet descriptor_sets[SILK_VK_FRAME_SLOT_COUNT];
	VkDescriptorSetAllocateInfo allocation_info;
	uint32_t index;
	VkResult result;

	if (physical_device == VK_NULL_HANDLE ||
		device == VK_NULL_HANDLE ||
		pipeline_layout == NULL ||
		pipeline_layout->frame_descriptor_set_layout == VK_NULL_HANDLE ||
		pipeline_layout->pipeline_layout == VK_NULL_HANDLE ||
		resources == NULL ||
		!silk_vk_scene_frame_resources_is_empty(resources))
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_FRAME_RESOURCES_LOG_TAG,
			"Invalid arguments or non-empty output passed to frame-resource creation.");
		return 0;
	}

	pending.device = device;
	for (index = 0u; index < SILK_VK_FRAME_SLOT_COUNT; ++index)
	{
		if (!silk_vk_scene_frame_resources_create_slot(
			physical_device,
			device,
			&pending.slots[index]))
		{
			goto failure;
		}
		layouts[index] = pipeline_layout->frame_descriptor_set_layout;
	}

	memset(&pool_size, 0, sizeof(pool_size));
	pool_size.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
	pool_size.descriptorCount = SILK_VK_FRAME_SLOT_COUNT;

	memset(&pool_info, 0, sizeof(pool_info));
	pool_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
	pool_info.maxSets = SILK_VK_FRAME_SLOT_COUNT;
	pool_info.poolSizeCount = 1u;
	pool_info.pPoolSizes = &pool_size;

	result = vkCreateDescriptorPool(device, &pool_info, NULL, &pending.descriptor_pool);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_frame_resources_log_result("vkCreateDescriptorPool", result);
		goto failure;
	}

	memset(&allocation_info, 0, sizeof(allocation_info));
	allocation_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
	allocation_info.descriptorPool = pending.descriptor_pool;
	allocation_info.descriptorSetCount = SILK_VK_FRAME_SLOT_COUNT;
	allocation_info.pSetLayouts = layouts;
	
	/* vkAllocateDescriptorSets returns the handles through its third argument. */
	result = vkAllocateDescriptorSets(device, &allocation_info, descriptor_sets);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_frame_resources_log_result("vkAllocateDescriptorSets", result);
		goto failure;
	}

	for (index = 0u; index < SILK_VK_FRAME_SLOT_COUNT; ++index)
	{
		VkDescriptorBufferInfo buffer_info;
		VkWriteDescriptorSet write;

		pending.slots[index].descriptor_set = descriptor_sets[index];

		memset(&buffer_info, 0, sizeof(buffer_info));
		buffer_info.buffer = pending.slots[index].uniform_buffer;
		buffer_info.offset = 0u;
		buffer_info.range = (VkDeviceSize)sizeof(SilkVkFrameUniform);

		memset(&write, 0, sizeof(write));
		write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		write.dstSet = descriptor_sets[index];
		write.dstBinding = 0u;
		write.descriptorCount = 1u;
		write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
		write.pBufferInfo = &buffer_info;
		vkUpdateDescriptorSets(device, 1u, &write, 0u, NULL);
	}

	*resources = pending;
	__android_log_print(
		ANDROID_LOG_INFO,
		SILK_VK_SCENE_FRAME_RESOURCES_LOG_TAG,
		"Created per-slot frame UBOs and descriptor sets: slots=%u bytesPerUBO=%zu.",
		SILK_VK_FRAME_SLOT_COUNT,
		sizeof(SilkVkFrameUniform));
	return 1;

failure:
	silk_vk_scene_frame_resources_destroy(&pending);
	return 0;
}

int silk_vk_scene_frame_resources_update(
	SilkVkSceneFrameResources *resources,
	uint32_t slot_index,
	const SilkVkFrameUniform *uniform)
{
	const SilkVkSceneFrameResourceSlot *slot_const;
	SilkVkSceneFrameResourceSlot *slot;
	size_t index;

	if (resources == NULL ||
		resources->device == VK_NULL_HANDLE ||
		slot_index >= SILK_VK_FRAME_SLOT_COUNT ||
		uniform == NULL)
	{
		return 0;
	}

	slot_const = &resources->slots[slot_index];
	if (slot_const->uniform_buffer == VK_NULL_HANDLE ||
		slot_const->uniform_memory == VK_NULL_HANDLE ||
		slot_const->mapped_uniform == NULL ||
		slot_const->allocation_size < (VkDeviceSize)sizeof(*uniform) ||
		slot_const->descriptor_set == VK_NULL_HANDLE)
	{
		return 0;
	}

	for (index = 0u; index < 16u; ++index)
	{
		if (!isfinite((double)uniform->view_projection[index]) ||
			!isfinite((double)uniform->body_model[index]))
		{
			return 0;
		}
	}
	for (index = 0u; index < 4u; ++index)
	{
		if (!isfinite((double)uniform->light_direction[index]) ||
			!isfinite((double)uniform->lighting[index]))
		{
			return 0;
		}
	}

	slot = &resources->slots[slot_index];
	memcpy(slot->mapped_uniform, uniform, sizeof(*uniform));

	if ((slot->memory_properties & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) == 0u)
	{
		VkMappedMemoryRange flush_range;
		VkResult result;

		memset(&flush_range, 0, sizeof(flush_range));
		flush_range.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE;
		flush_range.memory = slot->uniform_memory;
		flush_range.offset = 0u;
		flush_range.size = VK_WHOLE_SIZE;

		result = vkFlushMappedMemoryRanges(resources->device, 1u, &flush_range);
		if (result != VK_SUCCESS)
		{
			silk_vk_scene_frame_resources_log_result("vkFlushMappedMemoryRanges(frame UBO)", result);
			return 0;
		}
	}

	return 1;
}

VkDescriptorSet silk_vk_scene_frame_resources_descriptor_set(
	const SilkVkSceneFrameResources *resources,
	uint32_t slot_index)
{
	if (resources == NULL ||
		resources->device == VK_NULL_HANDLE ||
		slot_index >= SILK_VK_FRAME_SLOT_COUNT)
	{
		return VK_NULL_HANDLE;
	}

	return resources->slots[slot_index].descriptor_set;
}

void silk_vk_scene_frame_resources_destroy(
	SilkVkSceneFrameResources *resources)
{
	uint32_t index;
	VkDevice device;

	if (resources == NULL)
		return;

	device = resources->device;
	if (device != VK_NULL_HANDLE)
	{
		if (resources->descriptor_pool != VK_NULL_HANDLE)
		{
			vkDestroyDescriptorPool(device, resources->descriptor_pool, NULL);
		}

		for (index = 0u; index < SILK_VK_FRAME_SLOT_COUNT; ++index)
		{
			SilkVkSceneFrameResourceSlot *slot = &resources->slots[index];

			if (slot->mapped_uniform != NULL && slot->uniform_memory != VK_NULL_HANDLE)
			{
				vkUnmapMemory(device, slot->uniform_memory);
			}
			if (slot->uniform_buffer != VK_NULL_HANDLE)
			{
				vkDestroyBuffer(device, slot->uniform_buffer, NULL);
			}
			if (slot->uniform_memory != VK_NULL_HANDLE)
			{
				vkFreeMemory(device, slot->uniform_memory, NULL);
			}
		}
	}

	memset(resources, 0, sizeof(*resources));
}
