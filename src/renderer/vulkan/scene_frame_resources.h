#ifndef SILK_VK_SCENE_FRAME_RESOURCES_H
#define SILK_VK_SCENE_FRAME_RESOURCES_H

#include "scene_abi.h"
#include "scene_frame_slots.h"
#include "scene_pipeline_layout.h"

#include <stdint.h>
#include <vulkan/vulkan.h>

typedef struct SilkVkSceneFrameResourceSlot
{
	VkBuffer uniform_buffer;
	VkDeviceMemory uniform_memory;
	VkDeviceSize allocation_size;
	VkMemoryPropertyFlags memory_properties;
	void *mapped_uniform;
	VkDescriptorSet descriptor_set;
} SilkVkSceneFrameResourceSlot;

typedef struct SilkVkSceneFrameResources
{
	VkDevice device;
	VkDescriptorPool descriptor_pool;
	SilkVkSceneFrameResourceSlot slots[SILK_VK_FRAME_SLOT_COUNT];
} SilkVkSceneFrameResources;

/*
 * Create one persistently mapped frame UBO and one descriptor set per frame
 * slot. The output must be zero-initialized and not already own resources.
 */
int silk_vk_scene_frame_resources_create(
	VkPhysicalDevice physical_device,
	VkDevice device,
	const SilkVkScenePipelineLayout *pipeline_layout,
	SilkVkSceneFrameResources *resources);

/*
 * Copy a validated std140 frame block into one slot's mapped UBO.
 *
 * The caller must first wait for that frame slot's fence and must not submit
 * commands using the slot until this update (including any non-coherent flush)
 * succeeds. This function does not wait for GPU work or submit commands.
 */
int silk_vk_scene_frame_resources_update(
	SilkVkSceneFrameResources *resources,
	uint32_t slot_index,
	const SilkVkFrameUniform *uniform);

/* Borrow the descriptor set owned by the requested frame slot. */
VkDescriptorSet silk_vk_scene_frame_resources_descriptor_set(
	const SilkVkSceneFrameResources *resources,
	uint32_t slot_index);

/* Destroy the descriptor pool, unmap UBOs and release their buffers/memory. */
void silk_vk_scene_frame_resources_destroy(
	SilkVkSceneFrameResources *resources);

#endif
