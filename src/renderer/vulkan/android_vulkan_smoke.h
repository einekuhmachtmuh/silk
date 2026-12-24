#ifndef SILK_ANDROID_VULKAN_SMOKE_H
#define SILK_ANDROID_VULKAN_SMOKE_H

#include <android/native_window.h>

int silk_android_vulkan_smoke_create(ANativeWindow *window);
void silk_android_vulkan_smoke_destroy(void);

#endif
