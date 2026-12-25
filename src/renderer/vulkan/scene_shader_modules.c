#include "scene_shader_modules.h"

#include <android/log.h>

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#define SILK_VK_SCENE_SHADER_LOG_TAG "SilkVkShader"
#define SILK_VK_SCENE_SHADER_MAX_BYTES (16u * 1024u * 1024u)
#define SILK_VK_SPIRV_MAGIC 0x07230203u
#define SILK_VK_SPIRV_VERSION_1_3 0x00010300u
#define SILK_VK_SPIRV_HEADER_WORDS 5u

static int silk_vk_scene_shader_read_asset(
	AAssetManager *asset_manager,
	const char *asset_path,
	uint32_t **code_out,
	size_t *code_size_out)
{
	AAsset *asset = NULL;
	uint8_t *bytes = NULL;
	off64_t asset_length;
	size_t code_size;
	size_t offset = 0;
	const uint32_t *header;

	if (code_out == NULL || code_size_out == NULL)
	{
		return 0;
	}

	*code_out = NULL;
	*code_size_out = 0;

	if (asset_manager == NULL || asset_path == NULL)
	{
		return 0;
	}

	asset = AAssetManager_open(asset_manager, asset_path, AASSET_MODE_BUFFER);
	if (asset == NULL)
	{
		__android_log_print(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_SHADER_LOG_TAG,
			"AAssetManager_open failed for %s.",
			asset_path);
		return 0;
	}

	asset_length = AAsset_getLength64(asset);
	if (asset_length < (off64_t)(SILK_VK_SPIRV_HEADER_WORDS * sizeof(uint32_t)) ||
		(uint64_t)asset_length > (uint64_t)SIZE_MAX ||
		(uint64_t)asset_length > (uint64_t)SILK_VK_SCENE_SHADER_MAX_BYTES ||
		(asset_length % (off64_t)sizeof(uint32_t)) != 0)
	{
		__android_log_print(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_SHADER_LOG_TAG,
			"Invalid SPIR-V asset size for %s: %lld bytes.",
			asset_path,
			(long long)asset_length);
		AAsset_close(asset);
		return 0;
	}

	code_size = (size_t)asset_length;
	bytes = (uint8_t *)malloc(code_size);
	if (bytes == NULL)
	{
		__android_log_print(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_SHADER_LOG_TAG,
			"Out of host memory loading %s (%zu bytes).",
			asset_path,
			code_size);
		AAsset_close(asset);
		return 0;
	}

	while (offset < code_size)
	{
		const size_t remaining = code_size - offset;
		const int bytes_read = AAsset_read(asset, bytes + offset, remaining);

		if (bytes_read <= 0)
		{
			__android_log_print(
				ANDROID_LOG_ERROR,
				SILK_VK_SCENE_SHADER_LOG_TAG,
				"Short read loading %s at byte %zu of %zu.",
				asset_path,
				offset,
				code_size);
			free(bytes);
			AAsset_close(asset);
			return 0;
		}
		offset += (size_t)bytes_read;
	}

	AAsset_close(asset);

	/*
	 * malloc provides uint32_t alignment. Build-time spirv-val and the ABI
	 * reflection checker remain authoritative for full instruction validation.
	 */
	header = (const uint32_t *)bytes;
	if (header[0] != SILK_VK_SPIRV_MAGIC ||
		header[1] != SILK_VK_SPIRV_VERSION_1_3 ||
		header[3] == 0u ||
		header[4] != 0u)
	{
		__android_log_print(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_SHADER_LOG_TAG,
			"SPIR-V header mismatch for %s (magic=0x%08x version=0x%08x).",
			asset_path,
			header[0],
			header[1]);
		free(bytes);
		return 0;
	}

	*code_out = (uint32_t *)bytes;
	*code_size_out = code_size;
	return 1;
}

static int silk_vk_scene_shader_create_module(
	AAssetManager *asset_manager,
	VkDevice device,
	const char *asset_path,
	VkShaderModule *module_out)
{
	uint32_t *code = NULL;
	size_t code_size = 0;
	VkShaderModuleCreateInfo create_info;
	VkResult result;

	if (module_out == NULL)
	{
		return 0;
	}
	*module_out = VK_NULL_HANDLE;

	if (!silk_vk_scene_shader_read_asset(
		asset_manager,
		asset_path,
		&code,
		&code_size))
	{
		return 0;
	}

	memset(&create_info, 0, sizeof(create_info));
	create_info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
	create_info.codeSize = code_size;
	create_info.pCode = code;

	result = vkCreateShaderModule(device, &create_info, NULL, module_out);
	free(code);

	if (result != VK_SUCCESS)
	{
		__android_log_print(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_SHADER_LOG_TAG,
			"vkCreateShaderModule failed for %s: VkResult=%d.",
			asset_path,
			(int)result);
		*module_out = VK_NULL_HANDLE;
		return 0;
	}

	__android_log_print(
		ANDROID_LOG_INFO,
		SILK_VK_SCENE_SHADER_LOG_TAG,
		"Created VkShaderModule from %s (%zu bytes).",
		asset_path,
		code_size);
	return 1;
}

int silk_vk_scene_shader_modules_create(
	AAssetManager *asset_manager,
	VkDevice device,
	SilkVkSceneShaderModules *modules)
{
	SilkVkSceneShaderModules pending = { VK_NULL_HANDLE, VK_NULL_HANDLE };

	if (asset_manager == NULL ||
		device == VK_NULL_HANDLE ||
		modules == NULL ||
		modules->vertex != VK_NULL_HANDLE ||
		modules->fragment != VK_NULL_HANDLE)
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_VK_SCENE_SHADER_LOG_TAG,
			"Invalid arguments or non-empty output passed to scene shader loader.");
		return 0;
	}

	if (!silk_vk_scene_shader_create_module(
		asset_manager,
		device,
		"shaders/scene.vert.spv",
		&pending.vertex))
	{
		return 0;
	}

	if (!silk_vk_scene_shader_create_module(
		asset_manager,
		device,
		"shaders/scene.frag.spv",
		&pending.fragment))
	{
		vkDestroyShaderModule(device, pending.vertex, NULL);
		return 0;
	}

	*modules = pending;
	return 1;
}

void silk_vk_scene_shader_modules_destroy(
	VkDevice device,
	SilkVkSceneShaderModules *modules)
{
	if (modules == NULL)
	{
		return;
	}

	if (device != VK_NULL_HANDLE)
	{
		if (modules->fragment != VK_NULL_HANDLE)
		{
			vkDestroyShaderModule(device, modules->fragment, NULL);
		}
		if (modules->vertex != VK_NULL_HANDLE)
		{
			vkDestroyShaderModule(device, modules->vertex, NULL);
		}
	}

	*modules = (SilkVkSceneShaderModules){ VK_NULL_HANDLE, VK_NULL_HANDLE };
}
