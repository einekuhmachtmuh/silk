#define _POSIX_C_SOURCE 200809L

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <android/choreographer.h>
#include <android/log.h>

/* NDK r30's glue header retains a legacy non-prototype stub declaration. */
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wstrict-prototypes"
#endif
#include <android_native_app_glue.h>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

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
static int silk_android_vulkan_ready;
static struct android_app *silk_android_app;
static int silk_android_resumed;
static int silk_android_focused;
static int silk_android_frame_loop_enabled;
static int silk_android_frame_callback_pending;
static int64_t silk_android_last_frame_time_nanos;
static AChoreographer *silk_android_choreographer;

#if SILK_DEBUG
typedef struct SilkAndroidFrameMetrics
{
	uint64_t simulation_ns[SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT];
	uint64_t derived_ns[SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT];
	uint64_t upload_prepare_ns[SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT];
	uint64_t command_record_ns[SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT];
	uint64_t hosiery_command_record_ns[SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT];
	uint64_t queue_submit_ns[SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT];
	uint64_t fence_wait_ns[SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT];
	uint64_t acquire_ns[SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT];
	uint64_t present_ns[SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT];
	uint64_t fixed_steps;
	uint32_t frame_count;
	uint32_t simulation_count;
	uint32_t derived_count;
	uint32_t upload_prepare_count;
	uint32_t command_record_count;
	uint32_t hosiery_command_record_count;
	uint32_t queue_submit_count;
	uint32_t fence_wait_count;
	uint32_t acquire_count;
	uint32_t present_count;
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

static int silk_android_debug_compare_u64(const void *left, const void *right)
{
	const uint64_t a = *(const uint64_t *)left;
	const uint64_t b = *(const uint64_t *)right;
	return a < b ? -1 : a > b ? 1 : 0;
}

static double silk_android_debug_percentile_ms(
	const uint64_t *samples,
	uint32_t count,
	uint32_t percentile)
{
	uint64_t sorted[SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT];
	uint32_t index;

	if (samples == NULL || count == 0u ||
		count > SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT)
	{
		return -1.0;
	}

	memcpy(sorted, samples, (size_t)count * sizeof(*samples));
	qsort(sorted, count, sizeof(*sorted), silk_android_debug_compare_u64);
	index = (uint32_t)(((uint64_t)(count - 1u) * percentile) / 100u);
	return (double)sorted[index] / 1000000.0;
}

static void silk_android_debug_record_frame(
	uint64_t simulation_ns,
	int simulation_valid,
	uint64_t derived_ns,
	int derived_valid,
	size_t fixed_steps,
	const SilkAndroidVulkanFrameTimings *render_timings)
{
	SilkAndroidFrameMetrics *metrics = &silk_android_frame_metrics;

	if (simulation_valid && metrics->simulation_count < SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT)
		metrics->simulation_ns[metrics->simulation_count++] = simulation_ns;
	if (derived_valid && metrics->derived_count < SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT)
		metrics->derived_ns[metrics->derived_count++] = derived_ns;
	if (render_timings != NULL)
	{
		if ((render_timings->valid_mask & SILK_ANDROID_VULKAN_TIMING_UPLOAD_PREPARE) != 0u &&
			metrics->upload_prepare_count < SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT)
			metrics->upload_prepare_ns[metrics->upload_prepare_count++] = render_timings->upload_prepare_ns;
		if ((render_timings->valid_mask & SILK_ANDROID_VULKAN_TIMING_COMMAND_RECORD) != 0u &&
			metrics->command_record_count < SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT)
			metrics->command_record_ns[metrics->command_record_count++] = render_timings->command_record_ns;
		if ((render_timings->valid_mask & SILK_ANDROID_VULKAN_TIMING_HOSIERY_COMMAND_RECORD) != 0u &&
			metrics->hosiery_command_record_count < SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT)
			metrics->hosiery_command_record_ns[metrics->hosiery_command_record_count++] = render_timings->hosiery_command_record_ns;
		if ((render_timings->valid_mask & SILK_ANDROID_VULKAN_TIMING_QUEUE_SUBMIT) != 0u &&
			metrics->queue_submit_count < SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT)
			metrics->queue_submit_ns[metrics->queue_submit_count++] = render_timings->queue_submit_ns;
		if ((render_timings->valid_mask & SILK_ANDROID_VULKAN_TIMING_FENCE_WAIT) != 0u &&
			metrics->fence_wait_count < SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT)
			metrics->fence_wait_ns[metrics->fence_wait_count++] = render_timings->fence_wait_ns;
		if ((render_timings->valid_mask & SILK_ANDROID_VULKAN_TIMING_ACQUIRE) != 0u &&
			metrics->acquire_count < SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT)
			metrics->acquire_ns[metrics->acquire_count++] = render_timings->acquire_ns;
		if ((render_timings->valid_mask & SILK_ANDROID_VULKAN_TIMING_PRESENT) != 0u &&
			metrics->present_count < SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT)
			metrics->present_ns[metrics->present_count++] = render_timings->present_ns;
	}

	metrics->fixed_steps += (uint64_t)fixed_steps;
	++metrics->frame_count;
	if (metrics->frame_count >= SILK_ANDROID_DEBUG_FRAME_SAMPLE_COUNT)
	{
		__android_log_print(
			ANDROID_LOG_DEBUG,
			SILK_ANDROID_LOG_TAG,
			"[PERF][CPU ms] frames=%u fixed_steps=%llu sim[n=%u p50=%.4f p95=%.4f p99=%.4f] "
			"derived[n=%u p50=%.4f p95=%.4f p99=%.4f] upload[n=%u p50=%.4f p95=%.4f p99=%.4f] "
			"record[n=%u p50=%.4f p95=%.4f p99=%.4f] "
			"hosiery_record[n=%u p50=%.4f p95=%.4f p99=%.4f]",
			metrics->frame_count,
			(unsigned long long)metrics->fixed_steps,
			metrics->simulation_count,
			silk_android_debug_percentile_ms(metrics->simulation_ns, metrics->simulation_count, 50u),
			silk_android_debug_percentile_ms(metrics->simulation_ns, metrics->simulation_count, 95u),
			silk_android_debug_percentile_ms(metrics->simulation_ns, metrics->simulation_count, 99u),
			metrics->derived_count,
			silk_android_debug_percentile_ms(metrics->derived_ns, metrics->derived_count, 50u),
			silk_android_debug_percentile_ms(metrics->derived_ns, metrics->derived_count, 95u),
			silk_android_debug_percentile_ms(metrics->derived_ns, metrics->derived_count, 99u),
			metrics->upload_prepare_count,
			silk_android_debug_percentile_ms(metrics->upload_prepare_ns, metrics->upload_prepare_count, 50u),
			silk_android_debug_percentile_ms(metrics->upload_prepare_ns, metrics->upload_prepare_count, 95u),
			silk_android_debug_percentile_ms(metrics->upload_prepare_ns, metrics->upload_prepare_count, 99u),
			metrics->command_record_count,
			silk_android_debug_percentile_ms(metrics->command_record_ns, metrics->command_record_count, 50u),
			silk_android_debug_percentile_ms(metrics->command_record_ns, metrics->command_record_count, 95u),
			silk_android_debug_percentile_ms(metrics->command_record_ns, metrics->command_record_count, 99u),
			metrics->hosiery_command_record_count,
			silk_android_debug_percentile_ms(metrics->hosiery_command_record_ns, metrics->hosiery_command_record_count, 50u),
			silk_android_debug_percentile_ms(metrics->hosiery_command_record_ns, metrics->hosiery_command_record_count, 95u),
			silk_android_debug_percentile_ms(metrics->hosiery_command_record_ns, metrics->hosiery_command_record_count, 99u));
		__android_log_print(
			ANDROID_LOG_DEBUG,
			SILK_ANDROID_LOG_TAG,
			"[PERF][Vulkan ms] fence[n=%u p50=%.4f p95=%.4f p99=%.4f] "
			"acquire[n=%u p50=%.4f p95=%.4f p99=%.4f] "
			"submit[n=%u p50=%.4f p95=%.4f p99=%.4f] "
			"present[n=%u p50=%.4f p95=%.4f p99=%.4f]",
			metrics->fence_wait_count,
			silk_android_debug_percentile_ms(metrics->fence_wait_ns, metrics->fence_wait_count, 50u),
			silk_android_debug_percentile_ms(metrics->fence_wait_ns, metrics->fence_wait_count, 95u),
			silk_android_debug_percentile_ms(metrics->fence_wait_ns, metrics->fence_wait_count, 99u),
			metrics->acquire_count,
			silk_android_debug_percentile_ms(metrics->acquire_ns, metrics->acquire_count, 50u),
			silk_android_debug_percentile_ms(metrics->acquire_ns, metrics->acquire_count, 95u),
			silk_android_debug_percentile_ms(metrics->acquire_ns, metrics->acquire_count, 99u),
			metrics->queue_submit_count,
			silk_android_debug_percentile_ms(metrics->queue_submit_ns, metrics->queue_submit_count, 50u),
			silk_android_debug_percentile_ms(metrics->queue_submit_ns, metrics->queue_submit_count, 95u),
			silk_android_debug_percentile_ms(metrics->queue_submit_ns, metrics->queue_submit_count, 99u),
			metrics->present_count,
			silk_android_debug_percentile_ms(metrics->present_ns, metrics->present_count, 50u),
			silk_android_debug_percentile_ms(metrics->present_ns, metrics->present_count, 95u),
			silk_android_debug_percentile_ms(metrics->present_ns, metrics->present_count, 99u));
		*metrics = (SilkAndroidFrameMetrics){0};
	}
}
#endif

static int silk_android_frame_loop_can_run(void)
{
	return silk_android_frame_loop_enabled &&
		silk_android_core_ready &&
		silk_android_window_ready &&
		silk_android_vulkan_ready &&
		silk_android_resumed &&
		silk_android_focused;
}

static void silk_android_frame_callback(int64_t frame_time_nanos, void *data);
static int silk_android_recreate_vulkan_smoke(
	struct android_app *app,
	const char *reason);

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
		silk_android_app);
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
		!silk_android_vulkan_ready ||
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
	struct android_app *app = (struct android_app *)data;
	double display_delta_seconds = 0.0;
	int succeeded;
	int render_result;
#if SILK_DEBUG
	SilkAndroidVulkanFrameTimings render_timings = {0};
	uint64_t simulation_start_ns = 0u;
	uint64_t simulation_end_ns = 0u;
	uint64_t derived_start_ns = 0u;
	uint64_t derived_end_ns = 0u;
	uint64_t simulation_elapsed_ns = 0u;
	uint64_t derived_elapsed_ns = 0u;
	int simulation_timer_valid;
	int simulation_elapsed_valid = 0;
	int derived_timer_valid;
	int derived_elapsed_valid = 0;
#endif

	if (app == NULL)
		app = silk_android_app;
	silk_android_frame_callback_pending = 0;
	if (!silk_android_frame_loop_can_run() || app == NULL)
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
#if SILK_DEBUG
	simulation_timer_valid = silk_android_debug_now_ns(&simulation_start_ns);
#endif

	succeeded = silk_core_app_advance_frame(
		&silk_android_core,
		display_delta_seconds);
#if SILK_DEBUG
	if (simulation_timer_valid &&
		silk_android_debug_now_ns(&simulation_end_ns) &&
		simulation_end_ns >= simulation_start_ns)
	{
		simulation_elapsed_ns = simulation_end_ns - simulation_start_ns;
		simulation_elapsed_valid = 1;
	}
	derived_timer_valid = succeeded &&
		silk_android_debug_now_ns(&derived_start_ns);
#endif
	if (succeeded)
		succeeded = silk_core_app_update_derived_data(&silk_android_core);
#if SILK_DEBUG
	if (derived_timer_valid &&
		silk_android_debug_now_ns(&derived_end_ns) &&
		derived_end_ns >= derived_start_ns)
	{
		derived_elapsed_ns = derived_end_ns - derived_start_ns;
		derived_elapsed_valid = 1;
	}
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
		silk_android_debug_record_frame(
			simulation_elapsed_ns,
			simulation_elapsed_valid,
			derived_elapsed_ns,
			derived_elapsed_valid,
			silk_android_core.last_frame_substep_count,
			&render_timings);
#endif
		silk_android_stop_frame_loop();
		return;
	}

#if SILK_DEBUG
	render_result = silk_android_vulkan_smoke_render_frame(
		&silk_android_core,
		&render_timings);
#else
	render_result = silk_android_vulkan_smoke_render_frame(&silk_android_core);
#endif
#if SILK_DEBUG
	silk_android_debug_record_frame(
		simulation_elapsed_ns,
		simulation_elapsed_valid,
		derived_elapsed_ns,
		derived_elapsed_valid,
		silk_android_core.last_frame_substep_count,
		&render_timings);
#endif
	if (render_result == SILK_ANDROID_VULKAN_FRAME_RECREATE)
	{
		silk_android_stop_frame_loop();
		if (silk_android_recreate_vulkan_smoke(
			app,
			"per-frame acquire/present reported a stale or suboptimal swapchain"))
		{
			silk_android_start_frame_loop();
		}
		else
		{
			__android_log_write(
				ANDROID_LOG_ERROR,
				SILK_ANDROID_LOG_TAG,
				"Vulkan swapchain recreation failed; display-frame scheduling stopped.");
		}
		return;
	}
	if (render_result != SILK_ANDROID_VULKAN_FRAME_PRESENTED)
	{
		__android_log_write(
			ANDROID_LOG_ERROR,
			SILK_ANDROID_LOG_TAG,
			"Vulkan scene frame failed; display-frame scheduling stopped.");
#if SILK_DEBUG
		silk_android_debug_log_event(
			"Vulkan scene frame failed; display-frame scheduling stopped.");
#endif
		silk_android_stop_frame_loop();
		return;
	}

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

static int silk_android_recreate_vulkan_smoke(
	struct android_app *app,
	const char *reason)
{
	silk_android_vulkan_ready = 0;
	if (app == NULL)
		return 0;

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
				"Vulkan surface/swapchain, depth and scene-renderer initialization failed.");
#if SILK_DEBUG
			silk_android_debug_log_event(
				"Vulkan surface/swapchain or scene-geometry upload smoke failed.");
#endif
		}
		else
		{
			silk_android_vulkan_ready = 1;
#if SILK_DEBUG
			silk_android_debug_log_event(
				"Vulkan surface/swapchain and depth-tested scene renderer initialized.");
#endif
		}
	}
	return silk_android_vulkan_ready;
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
		if (silk_android_recreate_vulkan_smoke(app, "window initialized"))
			silk_android_start_frame_loop();
		break;

	case APP_CMD_TERM_WINDOW:
		silk_android_input_cancel(
			&silk_android_input_state, &silk_android_core);
		silk_android_stop_frame_loop();
		silk_android_window_ready = 0;
		silk_android_vulkan_ready = 0;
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
		if (silk_android_recreate_vulkan_smoke(app, "window resized"))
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
		if (silk_android_recreate_vulkan_smoke(app, "configuration changed"))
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
		silk_android_vulkan_ready = 0;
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

	silk_android_app = app;
	silk_android_vulkan_ready = 0;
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

#if SILK_DEBUG
	{
		char message[160];
		const int written = snprintf(
			message,
			sizeof(message),
			"EXIT_CLEANUP_BEGIN reason=%s",
			exit_reason);
		if (written > 0 && (size_t)written < sizeof(message))
		{
			silk_android_debug_log_event(message);
		}
	}
#endif
	silk_android_input_cancel(
		&silk_android_input_state, &silk_android_core);
	silk_android_stop_frame_loop();
	silk_android_vulkan_smoke_destroy();
#if SILK_DEBUG
	silk_android_debug_log_event("EXIT_CLEANUP_STAGE call_returned=vulkan_destroy");
#endif
	if (silk_android_jobs_ready)
	{
		silk_jobs_shutdown();
		silk_android_jobs_ready = 0;
	}
#if SILK_DEBUG
	silk_android_debug_log_event("EXIT_CLEANUP_STAGE returned=jobs_shutdown_block");
#endif
	if (silk_android_core_ready)
	{
		silk_core_app_destroy(&silk_android_core);
		silk_android_core_ready = 0;
	}
#if SILK_DEBUG
	silk_android_debug_log_event("EXIT_CLEANUP_STAGE returned=core_destroy_block");
	silk_android_debug_log_finish(exit_reason);
#endif
	__android_log_write(
		ANDROID_LOG_INFO,
		SILK_ANDROID_LOG_TAG,
		"Android native core stopped.");
	silk_android_vulkan_ready = 0;
	silk_android_app = NULL;
}
