#ifndef SILK_DEBUG_H
#define SILK_DEBUG_H

#ifdef SILK_DEBUG
#include <windows.h>

struct SilkRenderer;

int silk_debug_initialize(void);
void silk_debug_timer_begin(LARGE_INTEGER *start);
double silk_debug_elapsed_milliseconds(LARGE_INTEGER start);
void silk_debug_record_frame(double frame_wall_ms, double renderer_wall_ms);
void silk_debug_print_startup(const struct SilkRenderer *renderer, double renderer_init_wall_ms);
void silk_debug_report_error(const char *stage, const char *message);
void silk_debug_finish(int exit_code);

#define SILK_DEBUG_TIMER_BEGIN(name) \
	LARGE_INTEGER silk_debug_timer_##name; \
	silk_debug_timer_begin(&silk_debug_timer_##name)

#define SILK_DEBUG_TIMER_ELAPSED_MS(name) \
	silk_debug_elapsed_milliseconds(silk_debug_timer_##name)

#define SILK_DEBUG_RECORD_FRAME(frame_ms, renderer_ms) \
	do \
	{ \
		double silk_debug_renderer_wall_ms = (renderer_ms); \
		double silk_debug_frame_wall_ms = (frame_ms); \
		silk_debug_record_frame(silk_debug_frame_wall_ms, silk_debug_renderer_wall_ms); \
	} while (0)
#else
#define SILK_DEBUG_TIMER_BEGIN(name) ((void)0)
#define SILK_DEBUG_TIMER_ELAPSED_MS(name) (0.0)
#define SILK_DEBUG_RECORD_FRAME(frame_ms, renderer_ms) ((void)0)
#endif

#endif
