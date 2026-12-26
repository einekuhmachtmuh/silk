LOCAL_PATH := $(call my-dir)

SILK_BUILD_REVISION ?= unknown
SILK_BUILD_TREE_STATE ?= unknown

include $(CLEAR_VARS)
LOCAL_MODULE := silk_android
LOCAL_SRC_FILES := ../../src/platform/android/android_entry.c \
	../../src/platform/android/android_input.c \
	../../src/platform/android/android_image_decode.c \
	../../src/math.c \
	../../src/camera.c \
	../../src/touch_gesture.c \
	../../src/body_pose.c \
	../../src/core_app.c \
	../../src/profile.c \
	../../src/geometry.c \
	../../src/scene.c \
	../../src/stocking.c \
	../../src/skirt.c \
	../../src/renderer_pick.c \
	../../src/renderer_scene.c \
	../../src/platform/android/android_jobs.c \
	../../src/renderer/vulkan/android_vulkan_smoke.c \
	../../src/renderer/vulkan/scene_shader_modules.c \
	../../src/renderer/vulkan/scene_pipeline_layout.c \
	../../src/renderer/vulkan/scene_graphics_pipeline.c \
	../../src/renderer/vulkan/scene_abi.c \
	../../src/renderer/vulkan/scene_frame_uniform.c \
	../../src/renderer/vulkan/scene_geometry_pack.c \
	../../src/renderer/vulkan/scene_gpu_geometry.c \
	../../src/renderer/vulkan/scene_frame_slots.c \
	../../src/renderer/vulkan/scene_frame_resources.c \
	../../src/renderer/vulkan/scene_texture_upload.c
LOCAL_C_INCLUDES := $(LOCAL_PATH)/../../src \
	$(LOCAL_PATH)/../../src/platform/android \
	$(LOCAL_PATH)/../../src/renderer/vulkan
LOCAL_CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -DSILK_BUILD_TESTS=0
# Vulkan dispatchable handles are pointer typedefs; reject pointer-depth mismatches.
LOCAL_CFLAGS += -Werror=incompatible-pointer-types
LOCAL_LDLIBS := -landroid -ljnigraphics -llog -lvulkan -lm

ifeq ($(SILK_DEBUG),1)
	LOCAL_SRC_FILES += ../../src/platform/android/android_debug_log.c \
		../../src/platform/android/android_debug_scope.c
	LOCAL_CFLAGS += -DSILK_DEBUG=1
	LOCAL_CFLAGS += -DSILK_BUILD_REVISION=\"$(SILK_BUILD_REVISION)\" \
		-DSILK_BUILD_TREE_STATE=\"$(SILK_BUILD_TREE_STATE)\"
else
	LOCAL_CFLAGS += -DSILK_DEBUG=0 -DNDEBUG
endif

ifeq ($(SILK_BUILD_TESTS),1)
$(error SILK_BUILD_TESTS=1 is not supported yet: portable Android test targets have not been implemented)
endif

# Keep optimization/debugging policy in Application.mk and ndk-build mode selection.

LOCAL_STATIC_LIBRARIES := android_native_app_glue
include $(BUILD_SHARED_LIBRARY)

$(call import-module,android/native_app_glue)
