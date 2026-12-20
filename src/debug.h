#ifndef SILK_DEBUG_H
#define SILK_DEBUG_H

#include <windows.h>
#include <stdint.h>

#ifdef SILK_DEBUG

typedef struct SilkDebugCpuTimer
{
	LARGE_INTEGER start_ticks;
	int valid;
} SilkDebugCpuTimer;

void silk_debug_initialize(void);
void silk_debug_open_log(void);
void silk_debug_log(const char *format, ...);
void silk_debug_cpu_begin(SilkDebugCpuTimer *timer);
void silk_debug_cpu_end(const char *label, const SilkDebugCpuTimer *timer);
void silk_debug_gpu_record(const char *label, double elapsed_ms);
void silk_debug_gpu_note_drop(void);
void silk_debug_gpu_note_error(void);
void silk_debug_write_summary(uint64_t frame_count);
void silk_debug_shutdown(void);

#define SILK_DEBUG_INITIALIZE() silk_debug_initialize()
#define SILK_DEBUG_OPEN_LOG() silk_debug_open_log()
#define SILK_DEBUG_LOG(...) silk_debug_log(__VA_ARGS__)
#define SILK_DEBUG_CPU_BEGIN(timer) SilkDebugCpuTimer timer; silk_debug_cpu_begin(&(timer))
#define SILK_DEBUG_CPU_END(timer, label) silk_debug_cpu_end((label), &(timer))
#define SILK_DEBUG_WRITE_SUMMARY(frame_count) silk_debug_write_summary((frame_count))
#define SILK_DEBUG_SHUTDOWN() silk_debug_shutdown()

#else

#define SILK_DEBUG_INITIALIZE() ((void)0)
#define SILK_DEBUG_OPEN_LOG() ((void)0)
#define SILK_DEBUG_LOG(...) ((void)0)
#define SILK_DEBUG_CPU_BEGIN(timer) ((void)0)
#define SILK_DEBUG_CPU_END(timer, label) ((void)0)
#define SILK_DEBUG_WRITE_SUMMARY(frame_count) ((void)0)
#define SILK_DEBUG_SHUTDOWN() ((void)0)

#endif

void silk_debug_report_failure(const char *operation, HRESULT hresult, DWORD win32_error);

#endif
