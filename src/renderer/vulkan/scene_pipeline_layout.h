#ifndef SILK_VK_SCENE_PIPELINE_LAYOUT_H
#define SILK_VK_SCENE_PIPELINE_LAYOUT_H

#include <vulkan/vulkan.h>

typedef struct SilkVkScenePipelineLayout
{
	VkDescriptorSetLayout frame_descriptor_set_layout;
	VkPipelineLayout pipeline_layout;
} SilkVkScenePipelineLayout;

int silk_vk_scene_pipeline_layout_create(
	VkPhysicalDevice physical_device,
	VkDevice device,
	SilkVkScenePipelineLayout *layout);

void silk_vk_scene_pipeline_layout_destroy(
	VkDevice device,
	SilkVkScenePipelineLayout *layout);

#endif
