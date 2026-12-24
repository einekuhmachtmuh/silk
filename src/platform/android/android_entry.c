#include <stddef.h>
#include <stdint.h>
#include <android/log.h>
#include <android_native_app_glue.h>
#include "android_vulkan_smoke.h"
#include "android_input.h"

#ifndef SILK_DEBUG
#define SILK_DEBUG 0
#endif

#if SILK_DEBUG
#include "android_debug_log.h"
#endif

#define SILK_ANDROID_LOG_TAG "SilkNative"

static SilkCamera silk_android_camera;
static SilkTouchGestureState silk_android_touch_state;
static int silk_android_camera_ready;

static int32_t silk_android_handle_input(
	struct android_app *app,
	AInputEvent *event)
{
	if (app == NULL || !silk_android_camera_ready)
		return 0;
	return silk_android_input_handle_event(
		&silk_android_touch_state,
		&silk_android_camera,
		event,
		app->window);
}

static void silk_android_handle_command(struct android_app *app, int32_t command)
{
	switch (command)
	{
	case APP_CMD_INIT_WINDOW:
		silk_android_input_cancel(&silk_android_touch_state);
		__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "NativeActivity window initialized.");
#if SILK_DEBUG
		silk_android_debug_log_event("APP_CMD_INIT_WINDOW: creating Vulkan surface/swapchain.");
#endif
		if (!silk_android_vulkan_smoke_create(app->window))
		{
			__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_LOG_TAG, "Vulkan surface/swapchain smoke initialization failed.");
#if SILK_DEBUG
			silk_android_debug_log_event("Vulkan surface/swapchain smoke initialization failed.");
#endif
		}
		else
		{
#if SILK_DEBUG
			silk_android_debug_log_event("Vulkan surface/swapchain smoke initialized; one-shot clear/present completed.");
#endif
		}
		break;
	case APP_CMD_TERM_WINDOW:
		silk_android_input_cancel(&silk_android_touch_state);
		silk_android_vulkan_smoke_destroy();
		__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "NativeActivity window terminated.");
#if SILK_DEBUG
		silk_android_debug_log_event("APP_CMD_TERM_WINDOW: native window unavailable.");
#endif
		break;
	case APP_CMD_GAINED_FOCUS:
		__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "NativeActivity gained focus.");
		break;
	case APP_CMD_WINDOW_RESIZED:
		silk_android_input_cancel(&silk_android_touch_state);
#if SILK_DEBUG
		silk_android_debug_log_event("APP_CMD_WINDOW_RESIZED: rebuilding Vulkan surface/swapchain.");
#endif
		silk_android_vulkan_smoke_destroy();
		if (app->window != NULL && !silk_android_vulkan_smoke_create(app->window))
		{
			__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_LOG_TAG, "Vulkan surface/swapchain recreation after resize failed.");
#if SILK_DEBUG
			silk_android_debug_log_event("Vulkan surface/swapchain recreation after resize failed.");
#endif
		}
		else if (app->window != NULL)
		{
#if SILK_DEBUG
			silk_android_debug_log_event("Vulkan surface/swapchain recreation after resize succeeded.");
#endif
		}
		break;
	case APP_CMD_CONFIG_CHANGED:
		silk_android_input_cancel(&silk_android_touch_state);
#if SILK_DEBUG
		silk_android_debug_log_event("APP_CMD_CONFIG_CHANGED: rebuilding Vulkan surface/swapchain.");
#endif
		silk_android_vulkan_smoke_destroy();
		if (app->window != NULL && !silk_android_vulkan_smoke_create(app->window))
		{
			__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_LOG_TAG, "Vulkan surface/swapchain recreation after configuration change failed.");
#if SILK_DEBUG
			silk_android_debug_log_event("Vulkan surface/swapchain recreation after configuration change failed.");
#endif
		}
		else if (app->window != NULL)
		{
#if SILK_DEBUG
			silk_android_debug_log_event("Vulkan surface/swapchain recreation after configuration change succeeded.");
#endif
		}
		break;
	case APP_CMD_LOST_FOCUS:
		silk_android_input_cancel(&silk_android_touch_state);
		__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "NativeActivity lost focus.");
#if SILK_DEBUG
		silk_android_debug_log_event("APP_CMD_LOST_FOCUS.");
#endif
		break;
	case APP_CMD_PAUSE:
		silk_android_input_cancel(&silk_android_touch_state);
		__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "NativeActivity paused.");
#if SILK_DEBUG
		silk_android_debug_log_event("APP_CMD_PAUSE: Silk screen leaving foreground.");
#endif
		break;
	case APP_CMD_RESUME:
		silk_android_input_cancel(&silk_android_touch_state);
		__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "NativeActivity resumed.");
#if SILK_DEBUG
		silk_android_debug_log_start(app->activity);
		silk_android_debug_log_event("APP_CMD_RESUME: Silk screen entered foreground.");
#endif
		break;
	case APP_CMD_STOP:
		silk_android_input_cancel(&silk_android_touch_state);
#if SILK_DEBUG
		silk_android_debug_log_event("APP_CMD_STOP: NativeActivity no longer visible.");
#endif
		break;
	case APP_CMD_DESTROY:
		silk_android_input_cancel(&silk_android_touch_state);
		silk_android_vulkan_smoke_destroy();
#if SILK_DEBUG
		silk_android_debug_log_event("APP_CMD_DESTROY: NativeActivity destruction requested.");
#endif
		break;
	default:
		break;
	}

	(void)app;
}

void android_main(struct android_app *app)
{
	int events;
	const char *exit_reason = "activity-destroyed";
	struct android_poll_source *source = NULL;

	app_dummy();
#if SILK_DEBUG
	silk_android_debug_log_request_storage_permission(app->activity);
	silk_android_debug_log_begin_session(app->activity);
#endif
	app->onAppCmd = silk_android_handle_command;
	app->onInputEvent = silk_android_handle_input;
	silk_touch_gesture_init(&silk_android_touch_state);
	silk_android_camera_ready = silk_camera_initialize(&silk_android_camera);
	if (!silk_android_camera_ready)
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_LOG_TAG,
			"Camera initialization failed; touch input will be ignored.");
	}
	__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "Android native build scaffold started.");

	while (!app->destroyRequested)
	{
		source = NULL;
		const int result = ALooper_pollOnce(-1, NULL, &events, (void **)&source);

		if (source != NULL)
		{
			source->process(app, source);
		}
		else if (result == ALOOPER_POLL_ERROR)
		{
			__android_log_write(ANDROID_LOG_ERROR, SILK_ANDROID_LOG_TAG, "ALooper_pollOnce returned ALOOPER_POLL_ERROR.");
#if SILK_DEBUG
			silk_android_debug_log_event("ABNORMAL_EXIT: ALOOPER_POLL_ERROR.");
#endif
			exit_reason = "event-loop-error";
			break;
		}
	}

	silk_android_vulkan_smoke_destroy();
#if SILK_DEBUG
	silk_android_debug_log_finish(exit_reason);
#endif
	__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "Android native build scaffold stopped.");
}
