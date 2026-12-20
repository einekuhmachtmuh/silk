#ifndef SILK_APP_H
#define SILK_APP_H

#include <windows.h>
#include <stdint.h>

#include "camera.h"
#include "body_pose.h"
#include "renderer.h"
#include "scene.h"
#include "stocking.h"

typedef enum SilkCameraGesture
{
	SILK_CAMERA_GESTURE_NONE = 0,
	SILK_CAMERA_GESTURE_ROTATE,
	SILK_CAMERA_GESTURE_PAN
} SilkCameraGesture;

typedef enum SilkStockingInteractionKind
{
	SILK_STOCKING_INTERACTION_NONE = 0,
	SILK_STOCKING_INTERACTION_LEG_PATCH,
	SILK_STOCKING_INTERACTION_RISE_PATCH
} SilkStockingInteractionKind;

typedef enum SilkLeftButtonState
{
	SILK_LEFT_BUTTON_STATE_NONE = 0,
	SILK_LEFT_BUTTON_STATE_CONSUMED,
	SILK_LEFT_BUTTON_STATE_STOCKING_DRAG,
	SILK_LEFT_BUTTON_STATE_CAMERA_ORBIT
} SilkLeftButtonState;

typedef struct SilkStockingInteraction
{
	SilkStockingInteractionKind kind;
	SilkRendererPick pick;
	SilkStockingDrag drag;
	SilkStockingPatch leg_patch;
	SilkStockingRisePatch rise_patch;
} SilkStockingInteraction;

typedef struct SilkApp
{
	HINSTANCE instance;
	HWND window;
	int running;
	int minimized;
	uint64_t frame_count;
	SilkCamera camera;
	SilkQuaternion body_orientation; /* Identity until body pose/render transform is integrated. */
	SilkBodySwing body_swing;
	SilkLeftButtonState left_button_state;
	SilkCameraGesture camera_gesture;
	SilkStockingInteraction stocking_interaction;
	int stocking_render_upload_pending;
	int leg_skin_render_upload_pending;
	SilkBodyPose body_pose;
	int pointer_x;
	int pointer_y;
	SilkSceneGeometry scene;
	SilkRenderer renderer;
} SilkApp;

int silk_win32_set_executable_directory(void);
int silk_win32_create_window(SilkApp *app);
void silk_win32_cancel_pointer_interaction(HWND window, SilkApp *app);

#endif
