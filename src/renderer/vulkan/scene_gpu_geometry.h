#ifndef SILK_VK_SCENE_GPU_GEOMETRY_H
#define SILK_VK_SCENE_GPU_GEOMETRY_H

#include "scene_geometry_pack.h"

#include <vulkan/vulkan.h>

typedef struct SilkVkSceneGpuGeometry
{
	VkBuffer buffer;
	VkDeviceMemory memory;
	VkDeviceSize vertex_offset;
	VkDeviceSize index_offset;
	VkDeviceSize allocation_size;
	VkDeviceSize buffer_size;
	uint32_t vertex_count;
	uint32_t index_count;
	uint32_t mesh_count;
	SilkVkSceneMeshRange mesh_ranges[SILK_RENDERER_SCENE_MESH_COUNT];
	uint32_t memory_type_index;
	VkMemoryPropertyFlags memory_properties;
} SilkVkSceneGpuGeometry;

/*
 * Create one host-visible buffer containing the immutable bootstrap snapshot.
 * The caller must ensure no GPU command is using the resource before destroy.
 */
int silk_vk_scene_gpu_geometry_create(
	VkPhysicalDevice physical_device,
	VkDevice device,
	const SilkVkSceneGeometry *source,
	SilkVkSceneGpuGeometry *result);

/*
 * Replace the complete vertex/index snapshot in-place. The caller must wait
 * for every submission that references this buffer before updating it, and
 * must submit subsequent device reads after the host write/flush completes.
 * Mesh topology and aggregate counts must match the allocation.
 */
int silk_vk_scene_gpu_geometry_update(
	VkDevice device,
	const SilkVkSceneGeometry *source,
	SilkVkSceneGpuGeometry *geometry);

void silk_vk_scene_gpu_geometry_destroy(
	VkDevice device,
	SilkVkSceneGpuGeometry *geometry);

#endif
