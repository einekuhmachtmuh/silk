#ifndef SILK_DEBUG_H
#define SILK_DEBUG_H

#include <stddef.h>
#include <stdint.h>

struct SilkRenderer;

#ifdef SILK_DEBUG

typedef struct SilkDebugCpuTimer
{
	int64_t start_ticks;
	int valid;
} SilkDebugCpuTimer;

void silk_debug_console_init(void);
void silk_debug_log_a(const char *message);
void silk_debug_log_w(const wchar_t *message);
void silk_debug_cpu_begin(SilkDebugCpuTimer *timer);
void silk_debug_cpu_end(const char *label, const SilkDebugCpuTimer *timer);
void silk_debug_gpu_profiler_init(struct SilkRenderer *renderer);
void silk_debug_gpu_profiler_destroy(struct SilkRenderer *renderer);
void silk_debug_gpu_frame_begin(struct SilkRenderer *renderer);
uint32_t silk_debug_gpu_timestamp_begin(struct SilkRenderer *renderer, const char *label);
void silk_debug_gpu_timestamp_end(struct SilkRenderer *renderer, uint32_t scope_index);
void silk_debug_gpu_frame_end(struct SilkRenderer *renderer);
void silk_debug_report_frame(struct SilkRenderer *renderer);
void silk_debug_report_final(struct SilkRenderer *renderer);

#define SILK_DEBUG_CONSOLE_INIT() silk_debug_console_init()
#define SILK_DEBUG_LOG_A(message) silk_debug_log_a(message)
#define SILK_DEBUG_LOG_W(message) silk_debug_log_w(message)
#define SILK_DEBUG_CPU_BEGIN(timer)                                                                                    \
	SilkDebugCpuTimer timer;                                                                                           \
	silk_debug_cpu_begin(&(timer))
#define SILK_DEBUG_CPU_END(timer, label) silk_debug_cpu_end((label), &(timer))
#define SILK_DEBUG_GPU_FRAME_BEGIN(renderer) silk_debug_gpu_frame_begin((renderer))
#define SILK_DEBUG_GPU_BEGIN(renderer, scope, label)                                                                   \
	uint32_t scope = silk_debug_gpu_timestamp_begin((renderer), (label))
#define SILK_DEBUG_GPU_END(renderer, scope) silk_debug_gpu_timestamp_end((renderer), (scope))
#define SILK_DEBUG_GPU_FRAME_END(renderer) silk_debug_gpu_frame_end((renderer))
#define SILK_DEBUG_FRAME_REPORT(renderer) silk_debug_report_frame((renderer))
#define SILK_DEBUG_FINAL_REPORT(renderer) silk_debug_report_final((renderer))

#else

#define SILK_DEBUG_CONSOLE_INIT() ((void)0)
#define SILK_DEBUG_LOG_A(message) OutputDebugStringA(message)
#define SILK_DEBUG_LOG_W(message) OutputDebugStringW(message)
#define SILK_DEBUG_CPU_BEGIN(timer) ((void)0)
#define SILK_DEBUG_CPU_END(timer, label) ((void)0)
#define SILK_DEBUG_GPU_FRAME_BEGIN(renderer) ((void)0)
#define SILK_DEBUG_GPU_BEGIN(renderer, scope, label) ((void)0)
#define SILK_DEBUG_GPU_END(renderer, scope) ((void)0)
#define SILK_DEBUG_GPU_FRAME_END(renderer) ((void)0)
#define SILK_DEBUG_FRAME_REPORT(renderer) ((void)0)
#define SILK_DEBUG_FINAL_REPORT(renderer) ((void)0)

#endif

#endif
