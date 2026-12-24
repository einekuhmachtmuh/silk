#ifndef SILK_ANDROID_DEBUG_SCOPE_H
#define SILK_ANDROID_DEBUG_SCOPE_H

#include <stdint.h>

typedef struct SilkAndroidDebugCpuTimer
{
	uint64_t start_ticks;
	int valid;
} SilkAndroidDebugCpuTimer;

#if defined(SILK_DEBUG) && SILK_DEBUG

void silk_android_debug_scope_log(const char *format, ...);
void silk_android_debug_scope_cpu_begin(SilkAndroidDebugCpuTimer *timer);
void silk_android_debug_scope_cpu_end(
	const char *label,
	const SilkAndroidDebugCpuTimer *timer);

#define SILK_DEBUG_LOG(...) silk_android_debug_scope_log(__VA_ARGS__)
#define SILK_DEBUG_CPU_BEGIN(timer) SilkAndroidDebugCpuTimer timer; silk_android_debug_scope_cpu_begin(&(timer))
#define SILK_DEBUG_CPU_END(timer, label) silk_android_debug_scope_cpu_end((label), &(timer))

#else

#define SILK_DEBUG_LOG(...) ((void)0)
#define SILK_DEBUG_CPU_BEGIN(timer) ((void)0)
#define SILK_DEBUG_CPU_END(timer, label) ((void)0)

#endif

#endif
