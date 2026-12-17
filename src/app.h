#ifndef SILK_APP_H
#define SILK_APP_H

#include <windows.h>
#include <stdint.h>

#include "renderer.h"

typedef struct SilkApp
{
	HINSTANCE instance;
	HWND window;
	int running;
	int minimized;
	uint64_t frame_count;
	SilkRenderer renderer;
} SilkApp;

int silk_win32_set_executable_directory(void);
int silk_win32_create_window(SilkApp *app);

#endif
