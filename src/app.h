#ifndef SILK_APP_H
#define SILK_APP_H

#include <windows.h>
#include <stdint.h>

#include "camera.h"
#include "renderer.h"
#include "scene.h"

typedef enum SilkCameraGesture
{
	SILK_CAMERA_GESTURE_NONE = 0,
	SILK_CAMERA_GESTURE_ROTATE,
	SILK_CAMERA_GESTURE_PAN
} SilkCameraGesture;

typedef struct SilkApp
{
	HINSTANCE instance;
	HWND window;
	int running;
	int minimized;
	uint64_t frame_count;
	SilkCamera camera;
	SilkCameraGesture camera_gesture;
	int pointer_x;
	int pointer_y;
	SilkSceneGeometry scene;
	SilkRenderer renderer;
} SilkApp;

int silk_win32_set_executable_directory(void);
int silk_win32_create_window(SilkApp *app);

#endif
