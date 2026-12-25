#ifndef SILK_VK_SCENE_FRAME_SLOTS_H
#define SILK_VK_SCENE_FRAME_SLOTS_H

#include <vulkan/vulkan.h>

#include <stdint.h>

#define SILK_VK_FRAME_SLOT_COUNT 2u

typedef struct SilkVkFrameSlot
{
	VkCommandPool command_pool;
	VkCommandBuffer command_buffer;
	VkSemaphore image_available;
	VkFence fence;
} SilkVkFrameSlot;

typedef struct SilkVkFrameSlots
{
	VkDevice device;
	uint32_t queue_family_index;
	uint32_t current_index;
	SilkVkFrameSlot slots[SILK_VK_FRAME_SLOT_COUNT];
	VkSemaphore *render_finished_semaphores;
	VkFence *images_in_flight;
	uint32_t image_count;
} SilkVkFrameSlots;

/*
 * Create two independently resettable frame slots. Each slot owns its
 * command pool/buffer, acquire semaphore and initially signaled fence.
 * The destination must be zero-initialized and not already own Vulkan objects.
 */
VkResult silk_vk_frame_slots_create(
	VkDevice device,
	uint32_t queue_family_index,
	SilkVkFrameSlots *frame_slots);

/*
 * Create one render-finished semaphore and one non-owning in-flight fence
 * association per swapchain image. Call after the swapchain image count is known.
 */
VkResult silk_vk_frame_slots_configure_images(
	SilkVkFrameSlots *frame_slots,
	uint32_t image_count);

SilkVkFrameSlot *silk_vk_frame_slots_current(
	SilkVkFrameSlots *frame_slots);

VkResult silk_vk_frame_slots_wait_current(
	SilkVkFrameSlots *frame_slots);

VkResult silk_vk_frame_slots_wait_image(
	SilkVkFrameSlots *frame_slots,
	uint32_t image_index);

VkResult silk_vk_frame_slots_reset_current_fence(
	SilkVkFrameSlots *frame_slots);

VkSemaphore silk_vk_frame_slots_render_finished(
	const SilkVkFrameSlots *frame_slots,
	uint32_t image_index);

void silk_vk_frame_slots_mark_image_submitted(
	SilkVkFrameSlots *frame_slots,
	uint32_t image_index);

void silk_vk_frame_slots_advance(
	SilkVkFrameSlots *frame_slots);

void silk_vk_frame_slots_destroy(
	SilkVkFrameSlots *frame_slots);

#endif
