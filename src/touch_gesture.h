#ifndef SILK_TOUCH_GESTURE_H
#define SILK_TOUCH_GESTURE_H

#include <stddef.h>
#include <stdint.h>

#include "camera.h"

typedef enum SilkTouchGestureAction
{
	SILK_TOUCH_GESTURE_ACTION_DOWN = 0,
	SILK_TOUCH_GESTURE_ACTION_POINTER_DOWN,
	SILK_TOUCH_GESTURE_ACTION_MOVE,
	SILK_TOUCH_GESTURE_ACTION_POINTER_UP,
	SILK_TOUCH_GESTURE_ACTION_UP,
	SILK_TOUCH_GESTURE_ACTION_CANCEL
} SilkTouchGestureAction;

typedef enum SilkTouchGestureMode
{
	SILK_TOUCH_GESTURE_MODE_IDLE = 0,
	SILK_TOUCH_GESTURE_MODE_SINGLE_POINTER,
	SILK_TOUCH_GESTURE_MODE_TWO_POINTER,
	SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP,
	SILK_TOUCH_GESTURE_MODE_SURFACE_OWNED_UNTIL_UP
} SilkTouchGestureMode;

typedef struct SilkTouchPointer
{
	int32_t pointer_id;
	float x;
	float y;
} SilkTouchPointer;

typedef struct SilkTouchGestureState
{
	SilkTouchGestureMode mode;
	int32_t pointer_ids[2];
	float previous_x[2];
	float previous_y[2];
} SilkTouchGestureState;

void silk_touch_gesture_init(SilkTouchGestureState *state);
void silk_touch_gesture_cancel(SilkTouchGestureState *state);

/* Transfer a started pointer stream away from camera until final UP/CANCEL. */
int silk_touch_gesture_capture_until_up(SilkTouchGestureState *state);

/* Reassign a captured surface stream to a two-pointer camera gesture after its drag is ended. */
int silk_touch_gesture_take_over_surface_with_camera_pair(
	SilkTouchGestureState *state,
	const SilkTouchPointer *pointers,
	size_t pointer_count,
	int32_t captured_pointer_id);

/* Returns non-zero when this gesture state owns the touch stream. */
int silk_touch_gesture_handle(
	SilkTouchGestureState *state,
	SilkCamera *camera,
	SilkTouchGestureAction action,
	const SilkTouchPointer *pointers,
	size_t pointer_count,
	float viewport_width_pixels,
	float viewport_height_pixels);

#endif
