#ifndef SILK_APP_H
#define SILK_APP_H

#include "silk.h"

typedef struct SilkApp
{
	HINSTANCE instance;
	HWND window;
	SilkRenderer renderer;
	SilkSceneData scene;
	uint32_t drag_index;
	int drag_enabled;
	int skirt_drag;
	int camera_drag;
	SilkPickHit drag_hit;
	SilkVec3 drag_delta;
	int drag_origin_x;
	int drag_origin_y;
	float drag_yaw;
	float drag_pitch;
	float drag_settle_time;
	SilkVec3 drag_point;
	int running;
} SilkApp;

int silk_win32_create_window(SilkApp *app);
int silk_win32_set_executable_directory(void);

#endif
