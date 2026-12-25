#ifndef SILK_VK_SCENE_GRAPHICS_PIPELINE_H
#define SILK_VK_SCENE_GRAPHICS_PIPELINE_H

#include "scene_pipeline_layout.h"
#include "scene_shader_modules.h"

#include <vulkan/vulkan.h>

typedef struct SilkVkSceneHosieryPipelines
{
	VkPipeline back_faces;
	VkPipeline front_faces;
} SilkVkSceneHosieryPipelines;

/*
 * Creates the initial opaque ABI-probe graphics pipeline for the supplied
 * render pass. The caller owns the returned pipeline and must destroy it
 * before its render pass and pipeline layout.
 */
int silk_vk_scene_graphics_pipeline_create(
	VkPhysicalDevice physical_device,
	VkDevice device,
	VkRenderPass render_pass,
	const SilkVkSceneShaderModules *shader_modules,
	const SilkVkScenePipelineLayout *pipeline_layout,
	VkPipeline *pipeline_out);

/*
 * Create the two-pass transparent hosiery state. back_faces culls front
 * faces; front_faces culls back faces. Both depth-test without depth writes.
 */
int silk_vk_scene_hosiery_pipelines_create(
	VkPhysicalDevice physical_device,
	VkDevice device,
	VkRenderPass render_pass,
	const SilkVkSceneShaderModules *shader_modules,
	const SilkVkScenePipelineLayout *pipeline_layout,
	SilkVkSceneHosieryPipelines *pipelines);

void silk_vk_scene_hosiery_pipelines_destroy(
	VkDevice device,
	SilkVkSceneHosieryPipelines *pipelines);

void silk_vk_scene_graphics_pipeline_destroy(
	VkDevice device,
	VkPipeline *pipeline);

#endif
