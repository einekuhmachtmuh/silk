#include "scene_frame_slots.h"

#include <android/log.h>

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define SILK_VK_FRAME_SLOTS_LOG_TAG "SilkVkFrameSlots"

static void silk_vk_frame_slots_log_result(
	const char *operation,
	VkResult result)
{
	__android_log_print(
		ANDROID_LOG_ERROR,
		SILK_VK_FRAME_SLOTS_LOG_TAG,
		"%s failed: VkResult=%d.",
		operation,
		(int)result);
}

static int silk_vk_frame_slots_is_empty(
	const SilkVkFrameSlots *frame_slots)
{
	uint32_t index;

	if (frame_slots == NULL ||
		frame_slots->device != VK_NULL_HANDLE ||
		frame_slots->render_finished_semaphores != NULL ||
		frame_slots->images_in_flight != NULL ||
		frame_slots->image_count != 0u ||
		frame_slots->queue_family_index != 0u ||
		frame_slots->current_index != 0u)
	{
		return 0;
	}

	for (index = 0u; index < SILK_VK_FRAME_SLOT_COUNT; ++index)
	{
		const SilkVkFrameSlot *slot = &frame_slots->slots[index];

		if (slot->command_pool != VK_NULL_HANDLE ||
			slot->command_buffer != VK_NULL_HANDLE ||
			slot->image_available != VK_NULL_HANDLE ||
			slot->fence != VK_NULL_HANDLE)
		{
			return 0;
		}
	}

	return 1;
}

static int silk_vk_frame_slots_is_ready(
	const SilkVkFrameSlots *frame_slots)
{
	return frame_slots != NULL &&
		frame_slots->device != VK_NULL_HANDLE &&
		frame_slots->current_index < SILK_VK_FRAME_SLOT_COUNT &&
		frame_slots->render_finished_semaphores != NULL &&
		frame_slots->images_in_flight != NULL &&
		frame_slots->image_count > 0u;
}

void silk_vk_frame_slots_destroy(
	SilkVkFrameSlots *frame_slots)
{
	uint32_t index;
	VkDevice device;

	if (frame_slots == NULL)
		return;

	device = frame_slots->device;
	if (device != VK_NULL_HANDLE)
	{
		if (frame_slots->render_finished_semaphores != NULL)
		{
			for (index = 0u; index < frame_slots->image_count; ++index)
			{
				if (frame_slots->render_finished_semaphores[index] != VK_NULL_HANDLE)
				{
					vkDestroySemaphore(
						device,
						frame_slots->render_finished_semaphores[index],
						NULL);
				}
			}
		}

		for (index = 0u; index < SILK_VK_FRAME_SLOT_COUNT; ++index)
		{
			SilkVkFrameSlot *slot = &frame_slots->slots[index];

			if (slot->fence != VK_NULL_HANDLE)
				vkDestroyFence(device, slot->fence, NULL);
			if (slot->image_available != VK_NULL_HANDLE)
				vkDestroySemaphore(device, slot->image_available, NULL);
			if (slot->command_pool != VK_NULL_HANDLE)
				vkDestroyCommandPool(device, slot->command_pool, NULL);
		}
	}

	free(frame_slots->render_finished_semaphores);
	free(frame_slots->images_in_flight);
	memset(frame_slots, 0, sizeof(*frame_slots));
}

VkResult silk_vk_frame_slots_create(
	VkDevice device,
	uint32_t queue_family_index,
	SilkVkFrameSlots *frame_slots)
{
	SilkVkFrameSlots pending = {0};
	VkCommandPoolCreateInfo pool_info;
	VkCommandBufferAllocateInfo command_info;
	VkSemaphoreCreateInfo semaphore_info;
	VkFenceCreateInfo fence_info;
	uint32_t index;
	VkResult result;

	if (device == VK_NULL_HANDLE ||
		frame_slots == NULL ||
		!silk_vk_frame_slots_is_empty(frame_slots))
	{
		return VK_ERROR_INITIALIZATION_FAILED;
	}

	pending.device = device;
	pending.queue_family_index = queue_family_index;

	memset(&pool_info, 0, sizeof(pool_info));
	pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
	pool_info.queueFamilyIndex = queue_family_index;

	memset(&command_info, 0, sizeof(command_info));
	command_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
	command_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
	command_info.commandBufferCount = 1u;

	memset(&semaphore_info, 0, sizeof(semaphore_info));
	semaphore_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

	memset(&fence_info, 0, sizeof(fence_info));
	fence_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
	fence_info.flags = VK_FENCE_CREATE_SIGNALED_BIT;

	for (index = 0u; index < SILK_VK_FRAME_SLOT_COUNT; ++index)
	{
		SilkVkFrameSlot *slot = &pending.slots[index];

		result = vkCreateCommandPool(device, &pool_info, NULL, &slot->command_pool);
		if (result != VK_SUCCESS)
		{
			silk_vk_frame_slots_log_result("vkCreateCommandPool", result);
			goto failure;
		}

		command_info.commandPool = slot->command_pool;
		result = vkAllocateCommandBuffers(device, &command_info, &slot->command_buffer);
		if (result != VK_SUCCESS)
		{
			silk_vk_frame_slots_log_result("vkAllocateCommandBuffers", result);
			goto failure;
		}

		result = vkCreateSemaphore(device, &semaphore_info, NULL, &slot->image_available);
		if (result != VK_SUCCESS)
		{
			silk_vk_frame_slots_log_result("vkCreateSemaphore(image_available)", result);
			goto failure;
		}

		result = vkCreateFence(device, &fence_info, NULL, &slot->fence);
		if (result != VK_SUCCESS)
		{
			silk_vk_frame_slots_log_result("vkCreateFence", result);
			goto failure;
		}
	}

	*frame_slots = pending;
	return VK_SUCCESS;

failure:
	silk_vk_frame_slots_destroy(&pending);
	return result;
}

VkResult silk_vk_frame_slots_configure_images(
	SilkVkFrameSlots *frame_slots,
	uint32_t image_count)
{
	VkSemaphore *render_finished = NULL;
	VkFence *images_in_flight = NULL;
	VkSemaphoreCreateInfo semaphore_info;
	uint32_t index;
	VkResult result = VK_SUCCESS;

	if (frame_slots == NULL ||
		frame_slots->device == VK_NULL_HANDLE ||
		image_count == 0u ||
		frame_slots->render_finished_semaphores != NULL ||
		frame_slots->images_in_flight != NULL ||
		frame_slots->image_count != 0u ||
		(size_t)image_count > SIZE_MAX / sizeof(*render_finished) ||
		(size_t)image_count > SIZE_MAX / sizeof(*images_in_flight))
	{
		return VK_ERROR_INITIALIZATION_FAILED;
	}

	render_finished = (VkSemaphore *)calloc(image_count, sizeof(*render_finished));
	images_in_flight = (VkFence *)calloc(image_count, sizeof(*images_in_flight));
	if (render_finished == NULL || images_in_flight == NULL)
	{
		result = VK_ERROR_OUT_OF_HOST_MEMORY;
		goto failure;
	}

	for (index = 0u; index < image_count; ++index)
	{
		render_finished[index] = VK_NULL_HANDLE;
		images_in_flight[index] = VK_NULL_HANDLE;
	}

	memset(&semaphore_info, 0, sizeof(semaphore_info));
	semaphore_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

	for (index = 0u; index < image_count; ++index)
	{
		result = vkCreateSemaphore(
			frame_slots->device,
			&semaphore_info,
			NULL,
			&render_finished[index]);
		if (result != VK_SUCCESS)
		{
			silk_vk_frame_slots_log_result("vkCreateSemaphore(render_finished)", result);
			goto failure;
		}
	}

	frame_slots->render_finished_semaphores = render_finished;
	frame_slots->images_in_flight = images_in_flight;
	frame_slots->image_count = image_count;
	return VK_SUCCESS;

failure:
	if (render_finished != NULL)
	{
		for (index = 0u; index < image_count; ++index)
		{
			if (render_finished[index] != VK_NULL_HANDLE)
			{
				vkDestroySemaphore(frame_slots->device, render_finished[index], NULL);
			}
		}
	}
	free(render_finished);
	free(images_in_flight);
	return result;
}

SilkVkFrameSlot *silk_vk_frame_slots_current(
	SilkVkFrameSlots *frame_slots)
{
	if (frame_slots == NULL ||
		frame_slots->device == VK_NULL_HANDLE ||
		frame_slots->current_index >= SILK_VK_FRAME_SLOT_COUNT)
	{
		return NULL;
	}
	return &frame_slots->slots[frame_slots->current_index];
}

VkResult silk_vk_frame_slots_wait_current(
	SilkVkFrameSlots *frame_slots)
{
	SilkVkFrameSlot *slot = silk_vk_frame_slots_current(frame_slots);

	if (slot == NULL || slot->fence == VK_NULL_HANDLE)
		return VK_ERROR_INITIALIZATION_FAILED;

	return vkWaitForFences(
		frame_slots->device,
		1u,
		&slot->fence,
		VK_TRUE,
		UINT64_MAX);
}

VkResult silk_vk_frame_slots_wait_image(
	SilkVkFrameSlots *frame_slots,
	uint32_t image_index)
{
	SilkVkFrameSlot *current = silk_vk_frame_slots_current(frame_slots);
	VkFence image_fence;

	if (!silk_vk_frame_slots_is_ready(frame_slots) ||
		current == NULL ||
		image_index >= frame_slots->image_count)
	{
		return VK_ERROR_INITIALIZATION_FAILED;
	}

	image_fence = frame_slots->images_in_flight[image_index];
	if (image_fence == VK_NULL_HANDLE || image_fence == current->fence)
		return VK_SUCCESS;

	return vkWaitForFences(
		frame_slots->device,
		1u,
		&image_fence,
		VK_TRUE,
		UINT64_MAX);
}

VkResult silk_vk_frame_slots_reset_current_fence(
	SilkVkFrameSlots *frame_slots)
{
	SilkVkFrameSlot *slot = silk_vk_frame_slots_current(frame_slots);

	if (slot == NULL || slot->fence == VK_NULL_HANDLE)
		return VK_ERROR_INITIALIZATION_FAILED;

	return vkResetFences(frame_slots->device, 1u, &slot->fence);
}

VkSemaphore silk_vk_frame_slots_render_finished(
	const SilkVkFrameSlots *frame_slots,
	uint32_t image_index)
{
	if (!silk_vk_frame_slots_is_ready(frame_slots) ||
		image_index >= frame_slots->image_count)
	{
		return VK_NULL_HANDLE;
	}
	return frame_slots->render_finished_semaphores[image_index];
}

void silk_vk_frame_slots_mark_image_submitted(
	SilkVkFrameSlots *frame_slots,
	uint32_t image_index)
{
	SilkVkFrameSlot *slot = silk_vk_frame_slots_current(frame_slots);

	if (!silk_vk_frame_slots_is_ready(frame_slots) ||
		slot == NULL ||
		image_index >= frame_slots->image_count)
	{
		return;
	}
	frame_slots->images_in_flight[image_index] = slot->fence;
}

void silk_vk_frame_slots_advance(
	SilkVkFrameSlots *frame_slots)
{
	if (silk_vk_frame_slots_is_ready(frame_slots))
	{
		frame_slots->current_index =
			(frame_slots->current_index + 1u) % SILK_VK_FRAME_SLOT_COUNT;
	}
}
