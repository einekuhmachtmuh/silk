#ifndef SILK_RENDERER_VULKAN_SCENE_TEXTURE_UPLOAD_H
#define SILK_RENDERER_VULKAN_SCENE_TEXTURE_UPLOAD_H

#include <vulkan/vulkan.h>

#include <stddef.h>
#include <stdint.h>

typedef struct SilkVkSceneTexturePixels
{
	const uint8_t *pixels;
	size_t pixel_size_bytes;
	size_t row_stride_bytes;
	uint32_t width;
	uint32_t height;
	VkFormat format;
} SilkVkSceneTexturePixels;

/* Unique owner: do not shallow-copy or destroy the same handles twice. */
typedef struct SilkVkSceneTexture
{
	VkDevice device;
	VkImage image;
	VkDeviceMemory memory;
	VkImageView view;
	uint32_t width;
	uint32_t height;
	VkFormat format;
	VkImageLayout layout;
	VkQueue upload_queue;
	VkCommandPool upload_command_pool;
	VkFence upload_fence;
	VkBuffer upload_staging_buffer;
	VkDeviceMemory upload_staging_memory;
	VkBool32 upload_pending;
} SilkVkSceneTexture;

/*
 * Upload one static RGBA_8888 CPU image to a sampled optimal-tiled VkImage.
 *
 * Only VK_FORMAT_R8G8B8A8_UNORM and VK_FORMAT_R8G8B8A8_SRGB are accepted.
 * The caller must select the format from known source-color-space semantics;
 * this function deliberately does not infer color space or convert pixels.
 *
 * The supplied queue and queue-family index must identify the graphics queue
 * that will consume the texture. The caller must externally synchronize host
 * access to that queue. Upload is synchronous: the function waits for its
 * one-time transfer submission before returning.
 *
 * The destination must be zero-initialized and own no Vulkan objects.
 * On success it owns image, memory and view. Ordinary failures leave it
 * unchanged. If submission succeeds but neither fence nor queue waiting can
 * establish completion, it owns a pending-cleanup state and must only be
 * passed to silk_vk_scene_texture_destroy; it must not be sampled or bound.
 * Keep the device and queue alive until the owner has been destroyed.
 */
VkResult silk_vk_scene_texture_create(
	VkPhysicalDevice physical_device,
	VkDevice device,
	VkQueue queue,
	uint32_t queue_family_index,
	const SilkVkSceneTexturePixels *source,
	SilkVkSceneTexture *texture);

/*
 * Destroy the owned view, image and memory. The caller must first prove that
 * no submitted GPU work can still reference a successful texture. The device
 * must remain alive; pending cleanup also uses upload_queue, whose host access
 * must be externally synchronized by the caller. If upload completion remains
 * unproven, this function returns an error without releasing the handles.
 */
VkResult silk_vk_scene_texture_destroy(SilkVkSceneTexture *texture);

#endif
