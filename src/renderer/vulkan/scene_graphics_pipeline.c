#include "scene_graphics_pipeline.h"

#include "scene_abi.h"

#include <android/log.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define SILK_VK_SCENE_PIPELINE_LOG_TAG "SilkVkScenePipeline"

static void silk_vk_scene_graphics_pipeline_log_result(
	const char *operation,
	VkResult result)
{
	__android_log_print(
		ANDROID_LOG_ERROR,
		SILK_VK_SCENE_PIPELINE_LOG_TAG,
		"%s failed: VkResult=%d.",
		operation,
		(int)result);
}

static int silk_vk_scene_graphics_pipeline_create_variant(
	VkPhysicalDevice physical_device,
	VkDevice device,
	VkRenderPass render_pass,
	const SilkVkSceneShaderModules *shader_modules,
	const SilkVkScenePipelineLayout *pipeline_layout,
	VkCullModeFlags cull_mode,
	VkFrontFace front_face,
	VkBool32 blend_enabled,
	VkBool32 depth_write_enabled,
	const char *pipeline_name,
	VkPipeline *pipeline_out)
{
	VkPhysicalDeviceProperties device_properties;
	VkFormatProperties vertex_format_properties[3];
	static const VkFormat vertex_formats[3] = {
		VK_FORMAT_R32G32B32_SFLOAT,
		VK_FORMAT_R32G32_SFLOAT,
		VK_FORMAT_R32G32B32A32_SFLOAT
	};
	size_t format_index;
	VkPipelineShaderStageCreateInfo shader_stages[2];
	VkVertexInputBindingDescription vertex_binding;
	VkVertexInputAttributeDescription vertex_attributes[4];
	VkPipelineVertexInputStateCreateInfo vertex_input_info;
	VkPipelineInputAssemblyStateCreateInfo input_assembly_info;
	VkPipelineViewportStateCreateInfo viewport_info;
	VkPipelineRasterizationStateCreateInfo rasterization_info;
	VkPipelineMultisampleStateCreateInfo multisample_info;
	VkPipelineDepthStencilStateCreateInfo depth_stencil_info;
	VkPipelineColorBlendAttachmentState color_blend_attachment;
	VkPipelineColorBlendStateCreateInfo color_blend_info;
	VkDynamicState dynamic_states[2];
	VkPipelineDynamicStateCreateInfo dynamic_info;
	VkGraphicsPipelineCreateInfo create_info;
	VkPipeline pending_pipeline = VK_NULL_HANDLE;
	VkResult result;

	if (physical_device == VK_NULL_HANDLE ||
		device == VK_NULL_HANDLE ||
		render_pass == VK_NULL_HANDLE ||
		shader_modules == NULL ||
		shader_modules->vertex == VK_NULL_HANDLE ||
		shader_modules->fragment == VK_NULL_HANDLE ||
		pipeline_layout == NULL ||
		pipeline_layout->pipeline_layout == VK_NULL_HANDLE ||
		pipeline_name == NULL ||
		pipeline_out == NULL ||
		*pipeline_out != VK_NULL_HANDLE)
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_PIPELINE_LOG_TAG,
			"Invalid arguments or non-empty output passed to scene graphics-pipeline creation.");
		return 0;
	}

	vkGetPhysicalDeviceProperties(physical_device, &device_properties);
	if (device_properties.limits.maxVertexInputBindings < 1u ||
		device_properties.limits.maxVertexInputAttributes < 4u ||
		device_properties.limits.maxVertexInputBindingStride < (uint32_t)sizeof(SilkVkSceneVertex) ||
		device_properties.limits.maxVertexInputAttributeOffset < (uint32_t)offsetof(SilkVkSceneVertex, auxiliary))
	{
		__android_log_print(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_PIPELINE_LOG_TAG,
			"Device vertex-input limits cannot represent scene ABI v3: bindings=%u attributes=%u stride=%u attributeOffset=%u.",
			device_properties.limits.maxVertexInputBindings,
			device_properties.limits.maxVertexInputAttributes,
			device_properties.limits.maxVertexInputBindingStride,
			device_properties.limits.maxVertexInputAttributeOffset);
		return 0;
	}

	for (format_index = 0u; format_index < 3u; ++format_index)
	{
		vkGetPhysicalDeviceFormatProperties(
			physical_device,
			vertex_formats[format_index],
			&vertex_format_properties[format_index]);
		if ((vertex_format_properties[format_index].bufferFeatures &
				VK_FORMAT_FEATURE_VERTEX_BUFFER_BIT) == 0)
		{
			__android_log_print(
				ANDROID_LOG_ERROR,
				SILK_VK_SCENE_PIPELINE_LOG_TAG,
				"Scene ABI v2 vertex format %d is not supported for vertex-buffer attributes.",
				(int)vertex_formats[format_index]);
			return 0;
		}
	}

	memset(shader_stages, 0, sizeof(shader_stages));
	shader_stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	shader_stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
	shader_stages[0].module = shader_modules->vertex;
	shader_stages[0].pName = "main";
	shader_stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	shader_stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
	shader_stages[1].module = shader_modules->fragment;
	shader_stages[1].pName = "main";

	memset(&vertex_binding, 0, sizeof(vertex_binding));
	vertex_binding.binding = 0u;
	vertex_binding.stride = (uint32_t)sizeof(SilkVkSceneVertex);
	vertex_binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

	memset(vertex_attributes, 0, sizeof(vertex_attributes));
	vertex_attributes[0].location = 0u;
	vertex_attributes[0].binding = 0u;
	vertex_attributes[0].format = VK_FORMAT_R32G32B32_SFLOAT;
	vertex_attributes[0].offset = (uint32_t)offsetof(SilkVkSceneVertex, position);
	vertex_attributes[1].location = 1u;
	vertex_attributes[1].binding = 0u;
	vertex_attributes[1].format = VK_FORMAT_R32G32B32_SFLOAT;
	vertex_attributes[1].offset = (uint32_t)offsetof(SilkVkSceneVertex, normal);
	vertex_attributes[2].location = 2u;
	vertex_attributes[2].binding = 0u;
	vertex_attributes[2].format = VK_FORMAT_R32G32_SFLOAT;
	vertex_attributes[2].offset = (uint32_t)offsetof(SilkVkSceneVertex, uv);
	vertex_attributes[3].location = 3u;
	vertex_attributes[3].binding = 0u;
	vertex_attributes[3].format = VK_FORMAT_R32G32B32A32_SFLOAT;
	vertex_attributes[3].offset = (uint32_t)offsetof(SilkVkSceneVertex, auxiliary);

	memset(&vertex_input_info, 0, sizeof(vertex_input_info));
	vertex_input_info.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
	vertex_input_info.vertexBindingDescriptionCount = 1u;
	vertex_input_info.pVertexBindingDescriptions = &vertex_binding;
	vertex_input_info.vertexAttributeDescriptionCount = 4u;
	vertex_input_info.pVertexAttributeDescriptions = vertex_attributes;

	memset(&input_assembly_info, 0, sizeof(input_assembly_info));
	input_assembly_info.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
	input_assembly_info.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
	input_assembly_info.primitiveRestartEnable = VK_FALSE;

	memset(&viewport_info, 0, sizeof(viewport_info));
	viewport_info.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
	viewport_info.viewportCount = 1u;
	viewport_info.scissorCount = 1u;

	memset(&rasterization_info, 0, sizeof(rasterization_info));
	rasterization_info.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
	rasterization_info.depthClampEnable = VK_FALSE;
	rasterization_info.rasterizerDiscardEnable = VK_FALSE;
	rasterization_info.polygonMode = VK_POLYGON_MODE_FILL;
	rasterization_info.cullMode = cull_mode;
	rasterization_info.frontFace = front_face;
	rasterization_info.depthBiasEnable = VK_FALSE;
	rasterization_info.lineWidth = 1.0f;

	memset(&multisample_info, 0, sizeof(multisample_info));
	multisample_info.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
	multisample_info.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
	multisample_info.sampleShadingEnable = VK_FALSE;

	memset(&depth_stencil_info, 0, sizeof(depth_stencil_info));
	depth_stencil_info.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
	depth_stencil_info.depthTestEnable = VK_TRUE;
	depth_stencil_info.depthWriteEnable = depth_write_enabled;
	depth_stencil_info.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
	depth_stencil_info.depthBoundsTestEnable = VK_FALSE;
	depth_stencil_info.stencilTestEnable = VK_FALSE;

	memset(&color_blend_attachment, 0, sizeof(color_blend_attachment));
	color_blend_attachment.blendEnable = blend_enabled;
	color_blend_attachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
	color_blend_attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	color_blend_attachment.colorBlendOp = VK_BLEND_OP_ADD;
	color_blend_attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
	color_blend_attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	color_blend_attachment.alphaBlendOp = VK_BLEND_OP_ADD;
	color_blend_attachment.colorWriteMask =
		VK_COLOR_COMPONENT_R_BIT |
		VK_COLOR_COMPONENT_G_BIT |
		VK_COLOR_COMPONENT_B_BIT |
		VK_COLOR_COMPONENT_A_BIT;

	memset(&color_blend_info, 0, sizeof(color_blend_info));
	color_blend_info.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
	color_blend_info.logicOpEnable = VK_FALSE;
	color_blend_info.attachmentCount = 1u;
	color_blend_info.pAttachments = &color_blend_attachment;

	dynamic_states[0] = VK_DYNAMIC_STATE_VIEWPORT;
	dynamic_states[1] = VK_DYNAMIC_STATE_SCISSOR;
	memset(&dynamic_info, 0, sizeof(dynamic_info));
	dynamic_info.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
	dynamic_info.dynamicStateCount = (uint32_t)(sizeof(dynamic_states) / sizeof(dynamic_states[0]));
	dynamic_info.pDynamicStates = dynamic_states;

	memset(&create_info, 0, sizeof(create_info));
	create_info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
	create_info.stageCount = (uint32_t)(sizeof(shader_stages) / sizeof(shader_stages[0]));
	create_info.pStages = shader_stages;
	create_info.pVertexInputState = &vertex_input_info;
	create_info.pInputAssemblyState = &input_assembly_info;
	create_info.pViewportState = &viewport_info;
	create_info.pRasterizationState = &rasterization_info;
	create_info.pMultisampleState = &multisample_info;
	create_info.pDepthStencilState = &depth_stencil_info;
	create_info.pColorBlendState = &color_blend_info;
	create_info.pDynamicState = &dynamic_info;
	create_info.layout = pipeline_layout->pipeline_layout;
	create_info.renderPass = render_pass;
	create_info.subpass = 0u;
	create_info.basePipelineHandle = VK_NULL_HANDLE;
	create_info.basePipelineIndex = -1;

	result = vkCreateGraphicsPipelines(
		device,
		VK_NULL_HANDLE,
		1u,
		&create_info,
		NULL,
		&pending_pipeline);
	if (result != VK_SUCCESS)
	{
		if (pending_pipeline != VK_NULL_HANDLE)
		{
			vkDestroyPipeline(device, pending_pipeline, NULL);
		}
		silk_vk_scene_graphics_pipeline_log_result("vkCreateGraphicsPipelines", result);
		return 0;
	}

	*pipeline_out = pending_pipeline;
	__android_log_print(
		ANDROID_LOG_INFO,
		SILK_VK_SCENE_PIPELINE_LOG_TAG,
		"Created %s scene ABI-v3 graphics pipeline: stride=%zu attributes=4 cull=%u frontFace=%u blend=%u depthWrite=%u.",
		pipeline_name,
		sizeof(SilkVkSceneVertex),
		(uint32_t)cull_mode,
		(uint32_t)front_face,
		(uint32_t)blend_enabled,
		(uint32_t)depth_write_enabled);
	return 1;
}

int silk_vk_scene_graphics_pipeline_create(
	VkPhysicalDevice physical_device,
	VkDevice device,
	VkRenderPass render_pass,
	const SilkVkSceneShaderModules *shader_modules,
	const SilkVkScenePipelineLayout *pipeline_layout,
	VkPipeline *pipeline_out)
{
	return silk_vk_scene_graphics_pipeline_create_variant(
		physical_device,
		device,
		render_pass,
		shader_modules,
		pipeline_layout,
		VK_CULL_MODE_NONE,
		VK_FRONT_FACE_COUNTER_CLOCKWISE,
		VK_FALSE,
		VK_TRUE,
		"opaque-bootstrap",
		pipeline_out);
}

int silk_vk_scene_hosiery_pipelines_create(
	VkPhysicalDevice physical_device,
	VkDevice device,
	VkRenderPass render_pass,
	const SilkVkSceneShaderModules *shader_modules,
	const SilkVkScenePipelineLayout *pipeline_layout,
	SilkVkSceneHosieryPipelines *pipelines)
{
	SilkVkSceneHosieryPipelines pending = {VK_NULL_HANDLE, VK_NULL_HANDLE};

	if (pipelines == NULL ||
		pipelines->back_faces != VK_NULL_HANDLE ||
		pipelines->front_faces != VK_NULL_HANDLE)
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_PIPELINE_LOG_TAG,
			"Hosiery pipeline output must be non-null and empty.");
		return 0;
	}

	if (!silk_vk_scene_graphics_pipeline_create_variant(
			physical_device, device, render_pass, shader_modules, pipeline_layout,
			VK_CULL_MODE_FRONT_BIT, VK_FRONT_FACE_CLOCKWISE, VK_TRUE, VK_FALSE,
			"hosiery-back-faces", &pending.back_faces))
	{
		return 0;
	}
	if (!silk_vk_scene_graphics_pipeline_create_variant(
			physical_device, device, render_pass, shader_modules, pipeline_layout,
			VK_CULL_MODE_BACK_BIT, VK_FRONT_FACE_CLOCKWISE, VK_TRUE, VK_FALSE,
			"hosiery-front-faces", &pending.front_faces))
	{
		vkDestroyPipeline(device, pending.back_faces, NULL);
		return 0;
	}

	*pipelines = pending;
	return 1;
}

void silk_vk_scene_hosiery_pipelines_destroy(
	VkDevice device,
	SilkVkSceneHosieryPipelines *pipelines)
{
	if (pipelines == NULL)
	{
		return;
	}
	if (device != VK_NULL_HANDLE)
	{
		if (pipelines->back_faces != VK_NULL_HANDLE)
			vkDestroyPipeline(device, pipelines->back_faces, NULL);
		if (pipelines->front_faces != VK_NULL_HANDLE)
			vkDestroyPipeline(device, pipelines->front_faces, NULL);
	}
	*pipelines = (SilkVkSceneHosieryPipelines){VK_NULL_HANDLE, VK_NULL_HANDLE};
}

void silk_vk_scene_graphics_pipeline_destroy(
	VkDevice device,
	VkPipeline *pipeline)
{
	if (pipeline == NULL)
	{
		return;
	}

	if (device != VK_NULL_HANDLE && *pipeline != VK_NULL_HANDLE)
	{
		vkDestroyPipeline(device, *pipeline, NULL);
	}

	*pipeline = VK_NULL_HANDLE;
}
