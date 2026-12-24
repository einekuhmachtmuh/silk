#include <stddef.h>
#include <android/log.h>
#include <android_native_app_glue.h>

#ifndef SILK_DEBUG
#define SILK_DEBUG 0
#endif

#if SILK_DEBUG
#include "android_debug_log.h"
#endif

#define SILK_ANDROID_LOG_TAG "SilkNative"

static void silk_android_handle_command(struct android_app *app, int32_t command)
{
	switch (command)
	{
	case APP_CMD_INIT_WINDOW:
		__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "NativeActivity window initialized.");
		break;
	case APP_CMD_TERM_WINDOW:
		__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "NativeActivity window terminated.");
		break;
	case APP_CMD_GAINED_FOCUS:
		__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "NativeActivity gained focus.");
		break;
	case APP_CMD_LOST_FOCUS:
		__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "NativeActivity lost focus.");
		break;
	case APP_CMD_PAUSE:
		__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "NativeActivity paused.");
		break;
	case APP_CMD_RESUME:
		__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "NativeActivity resumed.");
		break;
	default:
		break;
	}

	(void)app;
}

void android_main(struct android_app *app)
{
	int events;
	struct android_poll_source *source = NULL;

	app_dummy();
#if SILK_DEBUG
	silk_android_debug_log_request_storage_permission(app->activity);
#endif
	app->onAppCmd = silk_android_handle_command;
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
			break;
		}
	}

#if SILK_DEBUG
	silk_android_debug_log_write_on_exit(app->activity);
#endif
	__android_log_write(ANDROID_LOG_INFO, SILK_ANDROID_LOG_TAG, "Android native build scaffold stopped.");
}
