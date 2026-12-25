#define _POSIX_C_SOURCE 200809L

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

#include <android/choreographer.h>
#include <android/log.h>
#include <android_native_app_glue.h>

#include "android_vulkan_smoke.h"
#include "android_input.h"
#include "android_debug_scope.h"
#include "core_app.h"
#include "renderer_scene.h"
#include "jobs.h"

#ifndef SILK_DEBUG
#define SILK_DEBUG 0
#endif

#if SILK_DEBUG
#include "android_debug_log.h"
#endif

#define SILK_ANDROID_LOG_TAG "SilkNative"
#define SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT 120u

static SilkCoreApp silk_android_core;
static SilkAndroidInputState silk_android_input_state;
static int silk_android_jobs_ready;
static int silk_android_core_ready;
static int silk_android_window_ready;
static int silk_android_resumed;
static int silk_android_focused;
static int silk_android_frame_loop_enabled;
static int silk_android_frame_callback_pending;
static int64_t silk_android_last_frame_time_nanos;
static AChoreographer *silk_android_choreographer;

#if SILK_DEBUG
typedef struct SilkAndroidFrameMetrics
{
	uint64_t simulation_total_ns;
	uint64_t simulation_max_ns;
	uint64_t derived_total_ns;
	uint64_t derived_max_ns;
	uint64_t fixed_steps;
	uint32_t frame_count;
} SilkAndroidFrameMetrics;

static SilkAndroidFrameMetrics silk_android_frame_metrics;

static int silk_android_debug_now_ns(uint64_t *result)
{
	struct timespec value;
	uint64_t seconds;

	if (result == NULL ||
		clock_gettime(CLOCK_MONOTONIC, &value) != 0 ||
		value.tv_sec < 0 || value.tv_nsec < 0)
		return 0;

	seconds = (uint64_t)value.tv_sec;
	if (seconds > (UINT64_MAX - (uint64_t)value.tv_nsec) / 1000000000ULL)
		return 0;

	*result = seconds * 1000000000ULL + (uint64_t)value.tv_nsec;
	return 1;
}

static void silk_android_debug_record_frame(
	uint64_t simulation_ns,
	uint64_t derived_ns,
	size_t fixed_steps)
{
	SilkAndroidFrameMetrics *metrics = &silk_android_frame_metrics;

	metrics->simulation_total_ns += simulation_ns;
	metrics->derived_total_ns += derived_ns;
	if (simulation_ns > metrics->simulation_max_ns)
		metrics->simulation_max_ns = simulation_ns;
	if (derived_ns > metrics->derived_max_ns)
		metrics->derived_max_ns = derived_ns;
	metrics->fixed_steps += (uint64_t)fixed_steps;
	++metrics->frame_count;

	if (metrics->frame_count >= SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT)
	{
		const double simulation_average_ms =
			(double)metrics->simulation_total_ns /
			(double)metrics->frame_count / 1000000.0;
		const double derived_average_ms =
			(double)metrics->derived_total_ns /
			(double)metrics->frame_count / 1000000.0;
		const double simulation_max_ms =
			(double)metrics->simulation_max_ns / 1000000.0;
		const double derived_max_ms =
			(double)metrics->derived_max_ns / 1000000.0;

		__android_log_print(
			ANDROID_LOG_DEBUG,
			SILK_ANDROID_LOG_TAG,
			"[PERF][CPU] samples=%u fixed_steps=%llu simulation_avg_ms=%.4f "
			"simulation_max_ms=%.4f derived_avg_ms=%.4f derived_max_ms=%.4f",
			metrics->frame_count,
			(unsigned long long)metrics->fixed_steps,
			simulation_average_ms,
			simulation_max_ms,
			derived_average_ms,
			derived_max_ms);
		*metrics = (SilkAndroidFrameMetrics){0};
	}
}
#endif

static int silk_android_frame_loop_can_run(void)
{
	return silk_android_frame_loop_enabled &&
		silk_android_core_ready &&
		silk_android_window_ready &&
		silk_android_resumed &&
		silk_android_focused;
}

static void silk_android_frame_callback(int64_t frame_time_nanos, void *data);

static void silk_android_post_frame_callback(void)
{
	if (!silk_android_frame_loop_can_run() ||
		silk_android_frame_callback_pending)
		return;

	if (silk_android_choreographer == NULL)
		silk_android_choreographer = AChoreographer_getInstance();
	if (silk_android_choreographer == NULL)
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_LOG_TAG,
			"AChoreographer_getInstance failed; CPU frame scheduling stopped.");
		silk_android_frame_loop_enabled = 0;
		return;
	}

	silk_android_frame_callback_pending = 1;
	AChoreographer_postFrameCallback64(
		silk_android_choreographer,
		silk_android_frame_callback,
		NULL);
}

static void silk_android_stop_frame_loop(void)
{
	silk_android_frame_loop_enabled = 0;
	silk_android_last_frame_time_nanos = 0;
	if (silk_android_core_ready)
		silk_core_app_reset_frame_clock(&silk_android_core);
}

static void silk_android_start_frame_loop(void)
{
	if (!silk_android_core_ready ||
		!silk_android_window_ready ||
		!silk_android_resumed ||
		!silk_android_focused)
		return;

	silk_android_frame_loop_enabled = 1;
	silk_android_last_frame_time_nanos = 0;
	silk_core_app_reset_frame_clock(&silk_android_core);
	silk_android_post_frame_callback();
}

static void silk_android_frame_callback(int64_t frame_time_nanos, void *data)
{
	double display_delta_seconds = 0.0;
	int succeeded;
#if SILK_DEBUG
	uint64_t simulation_start_ns = 0u;
	uint64_t simulation_end_ns = 0u;
	uint64_t derived_start_ns = 0u;
	uint64_t derived_end_ns = 0u;
	uint64_t simulation_elapsed_ns = 0u;
	uint64_t derived_elapsed_ns = 0u;
	int derived_timer_valid;
	const int simulation_timer_valid =
		silk_android_debug_now_ns(&simulation_start_ns);
#endif

	(void)data;
	silk_android_frame_callback_pending = 0;
	if (!silk_android_frame_loop_can_run())
		return;

	if (frame_time_nanos > 0 &&
		silk_android_last_frame_time_nanos > 0 &&
		frame_time_nanos >= silk_android_last_frame_time_nanos)
	{
		display_delta_seconds =
			(double)(frame_time_nanos - silk_android_last_frame_time_nanos) /
			1000000000.0;
	}
	silk_android_last_frame_time_nanos = frame_time_nanos;

	succeeded = silk_core_app_advance_frame(
		&silk_android_core,
		display_delta_seconds);
#if SILK_DEBUG
	if (simulation_timer_valid &&
		silk_android_debug_now_ns(&simulation_end_ns) &&
		simulation_end_ns >= simulation_start_ns)
		simulation_elapsed_ns = simulation_end_ns - simulation_start_ns;
	derived_timer_valid = silk_android_debug_now_ns(&derived_start_ns);
#endif
	if (succeeded)
		succeeded = silk_core_app_update_derived_data(&silk_android_core);
#if SILK_DEBUG
	if (derived_timer_valid &&
		silk_android_debug_now_ns(&derived_end_ns) &&
		derived_end_ns >= derived_start_ns)
		derived_elapsed_ns = derived_end_ns - derived_start_ns;
	if (simulation_timer_valid)
		silk_android_debug_record_frame(
			simulation_elapsed_ns,
			derived_elapsed_ns,
			silk_android_core.last_frame_substep_count);
#endif

	if (!succeeded)
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_LOG_TAG,
			"CPU fixed-step simulation/derived-data update failed; frame scheduling stopped.");
#if SILK_DEBUG
		silk_android_debug_log_event(
			"CPU fixed-step simulation/derived-data update failed; scheduling stopped.");
#endif
		silk_android_stop_frame_loop();
		return;
	}

	/*
	 * The Vulkan backend currently performs only its one-shot surface smoke.
	 * CPU simulation continues on display frames, but there is no scene draw or
	 * present call here until the vertex/shader/pipeline renderer is implemented.
	 */
	silk_android_post_frame_callback();
}

static int32_t silk_android_handle_input(
	struct android_app *app,
	AInputEvent *event)
{
	if (app == NULL || !silk_android_core_ready)
		return 0;

	return silk_android_input_handle_event(
		&silk_android_input_state,
		&silk_android_core,
		event,
		app->window);
}

static void silk_android_recreate_vulkan_smoke(
	struct android_app *app,
	const char *reason)
{
	if (app == NULL)
		return;

#if SILK_DEBUG
	if (reason != NULL)
	{
		char message[160];
		const int written = snprintf(
			message, sizeof(message), "Recreating Vulkan surface/swapchain: %s.", reason);
		if (written > 0 && (size_t)written < sizeof(message))
			silk_android_debug_log_event(message);
	}
#else
	(void)reason;
#endif

	silk_android_vulkan_smoke_destroy();
	if (app->window != NULL)
	{
		SilkRendererSceneGeometry scene_inventory = {0};

		if (!silk_android_core_ready ||
			app->activity == NULL ||
			app->activity->assetManager == NULL ||
			!silk_renderer_scene_build_geometry(
				&silk_android_core.scene,
				&scene_inventory) ||
			!silk_android_vulkan_smoke_create(
				app->window,
				app->activity->assetManager,
				&scene_inventory))
		{
			__android_log_write(
				ANDROID_LOG_ERROR,
				SILK_ANDROID_LOG_TAG,
				"Vulkan surface/swapchain or scene-geometry upload smoke failed.");
#if SILK_DEBUG
			silk_android_debug_log_event(
				"Vulkan surface/swapchain or scene-geometry upload smoke failed.");
#endif
		}
		else
		{
#if SILK_DEBUG
			silk_android_debug_log_event(
				"Vulkan surface/swapchain and scene-geometry upload smoke succeeded.");
#endif
		}
	}
}

static void silk_android_handle_command(struct android_app *app, int32_t command)
{
	switch (command)
	{
	case APP_CMD_INIT_WINDOW:
		silk_android_input_cancel(
			&silk_android_input_state, &silk_android_core);
		silk_android_stop_frame_loop();
		silk_android_window_ready = app != NULL && app->window != NULL;
		__android_log_write(
			ANDROID_LOG_INFO,
			SILK_ANDROID_LOG_TAG,
			"NativeActivity window initialized.");
#if SILK_DEBUG
		silk_android_debug_log_event(
			"APP_CMD_INIT_WINDOW: creating Vulkan surface/swapchain.");
#endif
		silk_android_recreate_vulkan_smoke(app, "window initialized");
		silk_android_start_frame_loop();
		break;

	case APP_CMD_TERM_WINDOW:
		silk_android_input_cancel(
			&silk_android_input_state, &silk_android_core);
		silk_android_stop_frame_loop();
		silk_android_window_ready = 0;
		silk_android_vulkan_smoke_destroy();
		__android_log_write(
			ANDROID_LOG_INFO,
			SILK_ANDROID_LOG_TAG,
			"NativeActivity window terminated.");
#if SILK_DEBUG
		silk_android_debug_log_event(
			"APP_CMD_TERM_WINDOW: native window unavailable.");
#endif
		break;

	case APP_CMD_GAINED_FOCUS:
		silk_android_focused = 1;
		__android_log_write(
			ANDROID_LOG_INFO,
			SILK_ANDROID_LOG_TAG,
			"NativeActivity gained focus.");
		silk_android_start_frame_loop();
		break;

	case APP_CMD_WINDOW_RESIZED:
		silk_android_input_cancel(
			&silk_android_input_state, &silk_android_core);
		silk_android_stop_frame_loop();
#if SILK_DEBUG
		silk_android_debug_log_event(
			"APP_CMD_WINDOW_RESIZED: rebuilding Vulkan surface/swapchain.");
#endif
		silk_android_recreate_vulkan_smoke(app, "window resized");
		silk_android_start_frame_loop();
		break;

	case APP_CMD_CONFIG_CHANGED:
		silk_android_input_cancel(
			&silk_android_input_state, &silk_android_core);
		silk_android_stop_frame_loop();
#if SILK_DEBUG
		silk_android_debug_log_event(
			"APP_CMD_CONFIG_CHANGED: rebuilding Vulkan surface/swapchain.");
#endif
		silk_android_recreate_vulkan_smoke(app, "configuration changed");
		silk_android_start_frame_loop();
		break;

	case APP_CMD_LOST_FOCUS:
		silk_android_input_cancel(
			&silk_android_input_state, &silk_android_core);
		silk_android_focused = 0;
		silk_android_stop_frame_loop();
		__android_log_write(
			ANDROID_LOG_INFO,
			SILK_ANDROID_LOG_TAG,
			"NativeActivity lost focus.");
#if SILK_DEBUG
		silk_android_debug_log_event("APP_CMD_LOST_FOCUS.");
#endif
		break;

	case APP_CMD_PAUSE:
		silk_android_input_cancel(
			&silk_android_input_state, &silk_android_core);
		silk_android_resumed = 0;
		silk_android_stop_frame_loop();
		__android_log_write(
			ANDROID_LOG_INFO,
			SILK_ANDROID_LOG_TAG,
			"NativeActivity paused.");
#if SILK_DEBUG
		silk_android_debug_log_event(
			"APP_CMD_PAUSE: Silk screen leaving foreground.");
#endif
		break;

	case APP_CMD_RESUME:
		silk_android_input_cancel(
			&silk_android_input_state, &silk_android_core);
		silk_android_resumed = 1;
#if SILK_DEBUG
		silk_android_debug_log_start(app->activity);
		silk_android_debug_log_event(
			"APP_CMD_RESUME: Silk screen entered foreground.");
#endif
		__android_log_write(
			ANDROID_LOG_INFO,
			SILK_ANDROID_LOG_TAG,
			"NativeActivity resumed.");
		silk_android_start_frame_loop();
		break;

	case APP_CMD_STOP:
		silk_android_input_cancel(
			&silk_android_input_state, &silk_android_core);
		silk_android_resumed = 0;
		silk_android_stop_frame_loop();
#if SILK_DEBUG
		silk_android_debug_log_event(
			"APP_CMD_STOP: NativeActivity no longer visible.");
#endif
		break;

	case APP_CMD_DESTROY:
		silk_android_input_cancel(
			&silk_android_input_state, &silk_android_core);
		silk_android_resumed = 0;
		silk_android_focused = 0;
		silk_android_window_ready = 0;
		silk_android_stop_frame_loop();
		silk_android_vulkan_smoke_destroy();
#if SILK_DEBUG
		silk_android_debug_log_event(
			"APP_CMD_DESTROY: NativeActivity destruction requested.");
#endif
		break;

	default:
		break;
	}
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
	silk_android_debug_log_event(
		"CPU core scene initialization started.");
#endif
	app->onAppCmd = silk_android_handle_command;
	app->onInputEvent = silk_android_handle_input;
	silk_android_input_init(&silk_android_input_state);

	silk_android_jobs_ready = silk_jobs_init(1u);
	if (!silk_android_jobs_ready)
	{
		__android_log_write(
			ANDROID_LOG_WARN,
			SILK_ANDROID_LOG_TAG,
			"POSIX jobs pool initialization failed; CPU scene will use serial fallback.");
	}
	else
	{
		__android_log_print(
			ANDROID_LOG_INFO,
			SILK_ANDROID_LOG_TAG,
			"POSIX jobs pool ready: %u worker(s).",
			silk_jobs_worker_count());
	}

	if (!silk_core_app_initialize(&silk_android_core))
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_LOG_TAG,
			"CPU core scene initialization failed; touch input will be ignored.");
#if SILK_DEBUG
		silk_android_debug_log_event(
			"CPU core scene initialization failed.");
#endif
	}
	else
	{
		const SilkSceneGeometry *scene = &silk_android_core.scene;
		silk_android_core_ready = 1;
		__android_log_print(
			ANDROID_LOG_INFO,
			SILK_ANDROID_LOG_TAG,
			"CPU scene ready: torso=%zu/%zu vertices, leg-skin=%zu/%zu, stockings=%zu/%zu, skirt-nodes=%zu.",
			scene->torso.yoke.vertex_count,
			scene->torso.abdomen.vertex_count,
			scene->leg_skin[0].vertex_count,
			scene->leg_skin[1].vertex_count,
			scene->stockings[0].vertex_count,
			scene->stockings[1].vertex_count,
			scene->skirt_simulation.node_count);
#if SILK_DEBUG
		silk_android_debug_log_event(
			"CPU core scene initialization completed and validated.");
#endif
	}

	__android_log_write(
		ANDROID_LOG_INFO,
		SILK_ANDROID_LOG_TAG,
		"Android native core started.");

	while (!app->destroyRequested)
	{
		source = NULL;
		const int result = ALooper_pollOnce(
			-1, NULL, &events, (void **)&source);

		if (source != NULL)
		{
			source->process(app, source);
		}
		else if (result == ALOOPER_POLL_ERROR)
		{
			__android_log_write(
				ANDROID_LOG_ERROR,
				SILK_ANDROID_LOG_TAG,
				"ALooper_pollOnce returned ALOOPER_POLL_ERROR.");
#if SILK_DEBUG
			silk_android_debug_log_event(
				"ABNORMAL_EXIT: ALOOPER_POLL_ERROR.");
#endif
			exit_reason = "event-loop-error";
			break;
		}
	}

	silk_android_input_cancel(
		&silk_android_input_state, &silk_android_core);
	silk_android_stop_frame_loop();
	silk_android_vulkan_smoke_destroy();
	if (silk_android_jobs_ready)
	{
		silk_jobs_shutdown();
		silk_android_jobs_ready = 0;
	}
	if (silk_android_core_ready)
	{
		silk_core_app_destroy(&silk_android_core);
		silk_android_core_ready = 0;
	}
#if SILK_DEBUG
	silk_android_debug_log_finish(exit_reason);
#endif
	__android_log_write(
		ANDROID_LOG_INFO,
		SILK_ANDROID_LOG_TAG,
		"Android native core stopped.");
}
