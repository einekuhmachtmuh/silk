#include "scene_pipeline_layout.h"

#include "scene_abi.h"

#include <android/log.h>

#include <stdint.h>
#include <string.h>

#define SILK_VK_SCENE_LAYOUT_LOG_TAG "SilkVkSceneLayout"

static void silk_vk_scene_pipeline_layout_log_result(
	const char *operation,
	VkResult result)
{
	__android_log_print(
		ANDROID_LOG_ERROR,
		SILK_VK_SCENE_LAYOUT_LOG_TAG,
		"%s failed: VkResult=%d.",
		operation,
		(int)result);
}

int silk_vk_scene_pipeline_layout_create(
	VkPhysicalDevice physical_device,
	VkDevice device,
	SilkVkScenePipelineLayout *layout)
{
	SilkVkScenePipelineLayout pending = {
		VK_NULL_HANDLE,
		VK_NULL_HANDLE
	};
	VkPhysicalDeviceProperties properties;
	VkDescriptorSetLayoutBinding frame_binding;
	VkDescriptorSetLayoutCreateInfo descriptor_info;
	VkPushConstantRange material_push_range;
	VkPipelineLayoutCreateInfo pipeline_info;
	VkResult result;

	if (physical_device == VK_NULL_HANDLE ||
		device == VK_NULL_HANDLE ||
		layout == NULL ||
		layout->frame_descriptor_set_layout != VK_NULL_HANDLE ||
		layout->pipeline_layout != VK_NULL_HANDLE)
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_LAYOUT_LOG_TAG,
			"Invalid arguments or non-empty output passed to scene layout creation.");
		return 0;
	}

	vkGetPhysicalDeviceProperties(physical_device, &properties);
	if (properties.limits.maxBoundDescriptorSets < 1u ||
		properties.limits.maxPerStageDescriptorUniformBuffers < 1u ||
		properties.limits.maxDescriptorSetUniformBuffers < 1u ||
		properties.limits.maxUniformBufferRange < (uint32_t)sizeof(SilkVkFrameUniform) ||
		properties.limits.maxPushConstantsSize < (uint32_t)sizeof(SilkVkMaterialPushConstants))
	{
		__android_log_print(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_LAYOUT_LOG_TAG,
			"Device limits cannot represent scene ABI v3: maxBoundDescriptorSets=%u maxPerStageUBO=%u maxSetUBO=%u maxUniformBufferRange=%u maxPushConstantsSize=%u.",
			properties.limits.maxBoundDescriptorSets,
			properties.limits.maxPerStageDescriptorUniformBuffers,
			properties.limits.maxDescriptorSetUniformBuffers,
			properties.limits.maxUniformBufferRange,
			properties.limits.maxPushConstantsSize);
		return 0;
	}

	memset(&frame_binding, 0, sizeof(frame_binding));
	frame_binding.binding = 0u;
	frame_binding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
	frame_binding.descriptorCount = 1u;
	frame_binding.stageFlags =
		VK_SHADER_STAGE_VERTEX_BIT |
		VK_SHADER_STAGE_FRAGMENT_BIT;

	memset(&descriptor_info, 0, sizeof(descriptor_info));
	descriptor_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
	descriptor_info.bindingCount = 1u;
	descriptor_info.pBindings = &frame_binding;

	result = vkCreateDescriptorSetLayout(
		device,
		&descriptor_info,
		NULL,
		&pending.frame_descriptor_set_layout);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_pipeline_layout_log_result("vkCreateDescriptorSetLayout", result);
		return 0;
	}

	memset(&material_push_range, 0, sizeof(material_push_range));
	material_push_range.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
	material_push_range.offset = 0u;
	material_push_range.size = (uint32_t)sizeof(SilkVkMaterialPushConstants);

	memset(&pipeline_info, 0, sizeof(pipeline_info));
	pipeline_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	pipeline_info.setLayoutCount = 1u;
	pipeline_info.pSetLayouts = &pending.frame_descriptor_set_layout;
	pipeline_info.pushConstantRangeCount = 1u;
	pipeline_info.pPushConstantRanges = &material_push_range;

	result = vkCreatePipelineLayout(
		device,
		&pipeline_info,
		NULL,
		&pending.pipeline_layout);
	if (result != VK_SUCCESS)
	{
		silk_vk_scene_pipeline_layout_log_result("vkCreatePipelineLayout", result);
		vkDestroyDescriptorSetLayout(device, pending.frame_descriptor_set_layout, NULL);
		return 0;
	}

	*layout = pending;
	__android_log_print(
		ANDROID_LOG_INFO,
		SILK_VK_SCENE_LAYOUT_LOG_TAG,
		"Created scene descriptor/pipeline layouts: set0 binding0 UBO=%zu bytes; fragment push constants=%zu bytes.",
		sizeof(SilkVkFrameUniform),
		sizeof(SilkVkMaterialPushConstants));
	return 1;
}

void silk_vk_scene_pipeline_layout_destroy(
	VkDevice device,
	SilkVkScenePipelineLayout *layout)
{
	if (layout == NULL)
	{
		return;
	}

	if (device != VK_NULL_HANDLE)
	{
		if (layout->pipeline_layout != VK_NULL_HANDLE)
		{
			vkDestroyPipelineLayout(device, layout->pipeline_layout, NULL);
		}
		if (layout->frame_descriptor_set_layout != VK_NULL_HANDLE)
		{
			vkDestroyDescriptorSetLayout(device, layout->frame_descriptor_set_layout, NULL);
		}
	}

	*layout = (SilkVkScenePipelineLayout){
		VK_NULL_HANDLE,
		VK_NULL_HANDLE
	};
}
