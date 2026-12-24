#define _POSIX_C_SOURCE 200809L

#include "android_debug_scope.h"

#if defined(SILK_DEBUG) && SILK_DEBUG

#include <android/log.h>
#include <stdarg.h>
#include <stdio.h>
#include <time.h>

static int silk_android_debug_scope_now(uint64_t *ticks)
{
	struct timespec value;
	uint64_t seconds;

	if (ticks == NULL || clock_gettime(CLOCK_MONOTONIC, &value) != 0 ||
		value.tv_sec < 0 || value.tv_nsec < 0)
		return 0;

	seconds = (uint64_t)value.tv_sec;
	if (seconds > (UINT64_MAX - (uint64_t)value.tv_nsec) / 1000000000ULL)
		return 0;

	*ticks = seconds * 1000000000ULL + (uint64_t)value.tv_nsec;
	return 1;
}

void silk_android_debug_scope_log(const char *format, ...)
{
	char message[1024];
	va_list arguments;

	if (format == NULL)
		return;

	va_start(arguments, format);
	if (vsnprintf(message, sizeof(message), format, arguments) < 0)
	{
		va_end(arguments);
		return;
	}
	va_end(arguments);

	__android_log_write(ANDROID_LOG_DEBUG, "SilkCore", message);
}

void silk_android_debug_scope_cpu_begin(SilkAndroidDebugCpuTimer *timer)
{
	if (timer == NULL)
		return;

	timer->start_ticks = 0u;
	timer->valid = silk_android_debug_scope_now(&timer->start_ticks);
}

void silk_android_debug_scope_cpu_end(
	const char *label,
	const SilkAndroidDebugCpuTimer *timer)
{
	uint64_t end_ticks;
	double elapsed_ms;

	if (label == NULL || timer == NULL || !timer->valid ||
		!silk_android_debug_scope_now(&end_ticks) ||
		end_ticks < timer->start_ticks)
		return;

	elapsed_ms = (double)(end_ticks - timer->start_ticks) / 1000000.0;
	__android_log_print(
		ANDROID_LOG_DEBUG,
		"SilkCore",
		"[PERF][CPU] %s %.4f ms",
		label,
		elapsed_ms);
}

#endif
