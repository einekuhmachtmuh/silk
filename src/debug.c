#include "debug.h"

#ifdef SILK_DEBUG
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "renderer.h"

#define SILK_DEBUG_WARMUP_FRAME_COUNT 120u
#define SILK_DEBUG_SAMPLE_FRAME_COUNT 600u

typedef struct SilkDebugMetrics
{
	double frame_loop_wall_ms[SILK_DEBUG_SAMPLE_FRAME_COUNT];
	double renderer_draw_wall_ms[SILK_DEBUG_SAMPLE_FRAME_COUNT];
	unsigned long long frame_index;
	size_t sample_count;
} SilkDebugMetrics;

static LARGE_INTEGER silk_debug_frequency;
static SilkDebugMetrics silk_debug_metrics;

int silk_debug_initialize(void)
{
	if (!QueryPerformanceFrequency(&silk_debug_frequency))
	{
		fprintf(stderr, "[silk-debug] error=QueryPerformanceFrequency win32_error=%lu\n",
				(unsigned long)GetLastError());
		fflush(stderr);
		return 0;
	}

	if (silk_debug_frequency.QuadPart <= 0)
	{
		fprintf(stderr, "[silk-debug] error=invalid_performance_counter_frequency\n");
		fflush(stderr);
		return 0;
	}

	printf(
		"[silk-debug] mode=instrumented_optimized optimization=O3 warmup_frames=%u sample_frames=%u\n",
		SILK_DEBUG_WARMUP_FRAME_COUNT,
		SILK_DEBUG_SAMPLE_FRAME_COUNT);
	fflush(stdout);
	return 1;
}

void silk_debug_timer_begin(LARGE_INTEGER *start)
{
	if (start == NULL || !QueryPerformanceCounter(start))
	{
		if (start != NULL)
		{
			start->QuadPart = 0;
		}
		fprintf(stderr, "[silk-debug] error=QueryPerformanceCounter_start win32_error=%lu\n",
				(unsigned long)GetLastError());
		fflush(stderr);
	}
}

double silk_debug_elapsed_milliseconds(LARGE_INTEGER start)
{
	LARGE_INTEGER end;

	if (start.QuadPart == 0 || !QueryPerformanceCounter(&end))
	{
		fprintf(stderr, "[silk-debug] error=QueryPerformanceCounter_end win32_error=%lu\n",
				(unsigned long)GetLastError());
		fflush(stderr);
		return -1.0;
	}

	return (double)(end.QuadPart - start.QuadPart) * 1000.0 /
		(double)silk_debug_frequency.QuadPart;
}

static int silk_debug_compare_double(const void *left, const void *right)
{
	double left_value = *(const double *)left;
	double right_value = *(const double *)right;

	return (left_value > right_value) - (left_value < right_value);
}

static double silk_debug_percentile(const double *sorted_samples, size_t sample_count, size_t percentile)
{
	size_t rank = (sample_count * percentile + 99u) / 100u;

	if (rank == 0u)
	{
		rank = 1u;
	}

	return sorted_samples[rank - 1u];
}

static void silk_debug_print_series(const char *name, const double *samples, size_t sample_count)
{
	double sorted_samples[SILK_DEBUG_SAMPLE_FRAME_COUNT];
	double total_ms = 0.0;
	size_t sample_index;

	if (sample_count == 0u)
	{
		return;
	}

	memcpy(sorted_samples, samples, sample_count * sizeof(*sorted_samples));
	qsort(sorted_samples, sample_count, sizeof(*sorted_samples), silk_debug_compare_double);

	for (sample_index = 0u; sample_index < sample_count; sample_index++)
	{
		total_ms += samples[sample_index];
	}

	printf(
		"[silk-debug] series=%s samples=%zu min_ms=%.3f p50_ms=%.3f p95_ms=%.3f p99_ms=%.3f mean_ms=%.3f max_ms=%.3f\n",
		name,
		sample_count,
		sorted_samples[0],
		silk_debug_percentile(sorted_samples, sample_count, 50u),
		silk_debug_percentile(sorted_samples, sample_count, 95u),
		silk_debug_percentile(sorted_samples, sample_count, 99u),
		total_ms / (double)sample_count,
		sorted_samples[sample_count - 1u]);
}

void silk_debug_record_frame(double frame_wall_ms, double renderer_wall_ms)
{
	unsigned long long first_frame_index;

	silk_debug_metrics.frame_index++;
	if (silk_debug_metrics.frame_index <= SILK_DEBUG_WARMUP_FRAME_COUNT)
	{
		return;
	}

	if (frame_wall_ms < 0.0 || renderer_wall_ms < 0.0)
	{
		return;
	}

	silk_debug_metrics.frame_loop_wall_ms[silk_debug_metrics.sample_count] = frame_wall_ms;
	silk_debug_metrics.renderer_draw_wall_ms[silk_debug_metrics.sample_count] = renderer_wall_ms;
	silk_debug_metrics.sample_count++;

	if (silk_debug_metrics.sample_count < SILK_DEBUG_SAMPLE_FRAME_COUNT)
	{
		return;
	}

	first_frame_index =
		silk_debug_metrics.frame_index - SILK_DEBUG_SAMPLE_FRAME_COUNT + 1u;
	printf(
		"[silk-debug] frame_window_first=%llu frame_window_last=%llu warmup_frames=%u samples=%u unit=ms\n",
		first_frame_index,
		silk_debug_metrics.frame_index,
		SILK_DEBUG_WARMUP_FRAME_COUNT,
		SILK_DEBUG_SAMPLE_FRAME_COUNT);
	silk_debug_print_series(
		"frame_loop_wall",
		silk_debug_metrics.frame_loop_wall_ms,
		silk_debug_metrics.sample_count);
	silk_debug_print_series(
		"renderer_draw_wall",
		silk_debug_metrics.renderer_draw_wall_ms,
		silk_debug_metrics.sample_count);
	fflush(stdout);
	silk_debug_metrics.sample_count = 0u;
}

void silk_debug_print_startup(const struct SilkRenderer *renderer, double renderer_init_wall_ms)
{
	if (renderer == NULL)
	{
		return;
	}

	printf(
		"[silk-debug] adapter=\"%s\" feature_level=12_2 shader_model=6_5 width=%u height=%u\n",
		renderer->adapter_name,
		renderer->width,
		renderer->height);
	printf("[silk-debug] renderer_init_wall_ms=%.3f\n", renderer_init_wall_ms);
	printf("[silk-debug] frame_loop_wall scope=resize_if_any_plus_renderer_draw\n");
	printf("[silk-debug] renderer_draw_wall scope=renderer_draw_including_fence_wait_and_present\n");
	fflush(stdout);
}

void silk_debug_report_error(const char *stage, const char *message)
{
	fprintf(stderr, "[silk-debug] error_stage=%s\n%s\n", stage, message != NULL ? message : "No details");
	fflush(stderr);
}

void silk_debug_finish(int exit_code)
{
	if (silk_debug_metrics.sample_count > 0u)
	{
		unsigned long long first_frame_index =
			silk_debug_metrics.frame_index - silk_debug_metrics.sample_count + 1u;

		printf(
			"[silk-debug] partial_frame_window_first=%llu partial_frame_window_last=%llu warmup_frames=%u samples=%zu unit=ms\n",
			first_frame_index,
			silk_debug_metrics.frame_index,
			SILK_DEBUG_WARMUP_FRAME_COUNT,
			silk_debug_metrics.sample_count);
		silk_debug_print_series(
			"frame_loop_wall",
			silk_debug_metrics.frame_loop_wall_ms,
			silk_debug_metrics.sample_count);
		silk_debug_print_series(
			"renderer_draw_wall",
			silk_debug_metrics.renderer_draw_wall_ms,
			silk_debug_metrics.sample_count);
	}
	printf("[silk-debug] process_exit_code=%d\n", exit_code);
	fflush(stdout);
}
#endif
