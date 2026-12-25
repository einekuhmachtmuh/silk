#ifndef SILK_ANDROID_VULKAN_SMOKE_H
#define SILK_ANDROID_VULKAN_SMOKE_H

#include <android/asset_manager.h>
#include <android/native_window.h>

#include "renderer_scene.h"

int silk_android_vulkan_smoke_create(
	ANativeWindow *window,
	AAssetManager *asset_manager,
	const SilkRendererSceneGeometry *scene_geometry);
void silk_android_vulkan_smoke_destroy(void);

#endif
