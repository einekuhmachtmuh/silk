#ifndef SILK_VK_SCENE_SHADER_MODULES_H
#define SILK_VK_SCENE_SHADER_MODULES_H

#include <android/asset_manager.h>
#include <vulkan/vulkan.h>

typedef struct SilkVkSceneShaderModules
{
	VkShaderModule vertex;
	VkShaderModule fragment;
} SilkVkSceneShaderModules;

/*
 * Loads the initial scene ABI probe from APK assets and creates device-owned
 * VkShaderModule objects. The output must be zero-initialized.
 */
int silk_vk_scene_shader_modules_create(
	AAssetManager *asset_manager,
	VkDevice device,
	SilkVkSceneShaderModules *modules);

void silk_vk_scene_shader_modules_destroy(
	VkDevice device,
	SilkVkSceneShaderModules *modules);

#endif
