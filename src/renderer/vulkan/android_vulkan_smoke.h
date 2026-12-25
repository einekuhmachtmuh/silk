#ifndef SILK_ANDROID_VULKAN_SMOKE_H
#define SILK_ANDROID_VULKAN_SMOKE_H

#ifndef SILK_DEBUG
#define SILK_DEBUG 0
#endif

#include <android/asset_manager.h>
#include <android/native_window.h>
#include <stdint.h>

#include "core_app.h"
#include "renderer_scene.h"

#define SILK_ANDROID_VULKAN_FRAME_FATAL (-1)
#define SILK_ANDROID_VULKAN_FRAME_RECREATE 0
#define SILK_ANDROID_VULKAN_FRAME_PRESENTED 1

#if SILK_DEBUG
#define SILK_ANDROID_VULKAN_TIMING_FENCE_WAIT 0x00000001u
#define SILK_ANDROID_VULKAN_TIMING_UPLOAD_PREPARE 0x00000002u
#define SILK_ANDROID_VULKAN_TIMING_COMMAND_RECORD 0x00000004u
#define SILK_ANDROID_VULKAN_TIMING_QUEUE_SUBMIT 0x00000008u
#define SILK_ANDROID_VULKAN_TIMING_PRESENT 0x00000010u
#define SILK_ANDROID_VULKAN_TIMING_ACQUIRE 0x00000020u
#define SILK_ANDROID_VULKAN_TIMING_HOSIERY_COMMAND_RECORD 0x00000040u

typedef struct SilkAndroidVulkanFrameTimings
{
	uint64_t fence_wait_ns;
	uint64_t upload_prepare_ns;
	uint64_t command_record_ns;
	uint64_t hosiery_command_record_ns;
	uint64_t queue_submit_ns;
	uint64_t present_ns;
	uint64_t acquire_ns;
	uint32_t valid_mask;
} SilkAndroidVulkanFrameTimings;
#endif

int silk_android_vulkan_smoke_create(
	ANativeWindow *window,
	AAssetManager *asset_manager,
	const SilkRendererSceneGeometry *scene_geometry);

/*
 * Render one current CPU-scene snapshot. The caller must have completed the
 * fixed-step and derived-data update first. Returns PRESENTED, RECREATE for a
 * stale/suboptimal swapchain, or FATAL for a non-recoverable renderer error.
 */
#if SILK_DEBUG
int silk_android_vulkan_smoke_render_frame(
	const SilkCoreApp *core_app,
	SilkAndroidVulkanFrameTimings *timings);
#else
int silk_android_vulkan_smoke_render_frame(const SilkCoreApp *core_app);
#endif

void silk_android_vulkan_smoke_destroy(void);

#endif