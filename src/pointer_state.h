#ifndef SILK_POINTER_STATE_H
#define SILK_POINTER_STATE_H

typedef enum SilkCameraGesture
{
	SILK_CAMERA_GESTURE_NONE = 0,
	SILK_CAMERA_GESTURE_ROTATE,
	SILK_CAMERA_GESTURE_PAN
} SilkCameraGesture;

typedef enum SilkLeftButtonState
{
	SILK_LEFT_BUTTON_STATE_NONE = 0,
	SILK_LEFT_BUTTON_STATE_CONSUMED,
	SILK_LEFT_BUTTON_STATE_STOCKING_DRAG,
	SILK_LEFT_BUTTON_STATE_SKIRT_DRAG,
	SILK_LEFT_BUTTON_STATE_CAMERA_ORBIT
} SilkLeftButtonState;

typedef enum SilkPointerMoveAction
{
	SILK_POINTER_MOVE_NONE = 0,
	SILK_POINTER_MOVE_CONSUMED,
	SILK_POINTER_MOVE_STOCKING_DRAG,
	SILK_POINTER_MOVE_SKIRT_DRAG,
	SILK_POINTER_MOVE_CAMERA_GESTURE
} SilkPointerMoveAction;

static inline int silk_pointer_state_has_active_owner(
	const SilkLeftButtonState *left_button_state,
	const SilkCameraGesture *camera_gesture,
	int stocking_drag_is_held)
{
	return (left_button_state != 0 &&
		*left_button_state != SILK_LEFT_BUTTON_STATE_NONE) ||
		(camera_gesture != 0 &&
		*camera_gesture != SILK_CAMERA_GESTURE_NONE) ||
		stocking_drag_is_held != 0;
}

static inline int silk_pointer_state_can_begin(
	const SilkLeftButtonState *left_button_state,
	const SilkCameraGesture *camera_gesture,
	int stocking_interaction_blocks_camera)
{
	return left_button_state != 0 &&
		camera_gesture != 0 &&
		*left_button_state == SILK_LEFT_BUTTON_STATE_NONE &&
		*camera_gesture == SILK_CAMERA_GESTURE_NONE &&
		!stocking_interaction_blocks_camera;
}

static inline int silk_pointer_state_begin_left(
	SilkLeftButtonState *left_button_state,
	const SilkCameraGesture *camera_gesture,
	int stocking_interaction_blocks_camera)
{
	if (left_button_state == 0 ||
		!silk_pointer_state_can_begin(
			left_button_state, camera_gesture, stocking_interaction_blocks_camera))
	{
		return 0;
	}

	*left_button_state = SILK_LEFT_BUTTON_STATE_CONSUMED;
	return 1;
}

static inline int silk_pointer_state_begin_pan(
	const SilkLeftButtonState *left_button_state,
	SilkCameraGesture *camera_gesture,
	int stocking_interaction_blocks_camera)
{
	if (camera_gesture == 0 ||
		!silk_pointer_state_can_begin(
			left_button_state, camera_gesture, stocking_interaction_blocks_camera))
	{
		return 0;
	}

	*camera_gesture = SILK_CAMERA_GESTURE_PAN;
	return 1;
}

static inline int silk_pointer_state_begin_orbit(
	SilkLeftButtonState *left_button_state,
	SilkCameraGesture *camera_gesture)
{
	if (left_button_state == 0 || camera_gesture == 0 ||
		*left_button_state != SILK_LEFT_BUTTON_STATE_CONSUMED ||
		*camera_gesture != SILK_CAMERA_GESTURE_NONE)
	{
		return 0;
	}

	*left_button_state = SILK_LEFT_BUTTON_STATE_CAMERA_ORBIT;
	*camera_gesture = SILK_CAMERA_GESTURE_ROTATE;
	return 1;
}

static inline int silk_pointer_state_begin_stocking_drag(
	SilkLeftButtonState *left_button_state,
	const SilkCameraGesture *camera_gesture)
{
	if (left_button_state == 0 || camera_gesture == 0 ||
		*left_button_state != SILK_LEFT_BUTTON_STATE_CONSUMED ||
		*camera_gesture != SILK_CAMERA_GESTURE_NONE)
	{
		return 0;
	}

	*left_button_state = SILK_LEFT_BUTTON_STATE_STOCKING_DRAG;
	return 1;
}

static inline int silk_pointer_state_begin_skirt_drag(
	SilkLeftButtonState *left_button_state,
	const SilkCameraGesture *camera_gesture)
{
	if (left_button_state == 0 || camera_gesture == 0 ||
		*left_button_state != SILK_LEFT_BUTTON_STATE_CONSUMED ||
		*camera_gesture != SILK_CAMERA_GESTURE_NONE)
		return 0;
	*left_button_state = SILK_LEFT_BUTTON_STATE_SKIRT_DRAG;
	return 1;
}

static inline SilkPointerMoveAction silk_pointer_state_move_action(
	const SilkLeftButtonState *left_button_state,
	const SilkCameraGesture *camera_gesture,
	int stocking_drag_is_held,
	int skirt_drag_is_held)
{
	if (left_button_state == 0 || camera_gesture == 0)
		return SILK_POINTER_MOVE_NONE;
	if (*left_button_state == SILK_LEFT_BUTTON_STATE_CONSUMED)
		return SILK_POINTER_MOVE_CONSUMED;
	if (*left_button_state == SILK_LEFT_BUTTON_STATE_STOCKING_DRAG &&
		stocking_drag_is_held)
	{
		return SILK_POINTER_MOVE_STOCKING_DRAG;
	}
	if (*left_button_state == SILK_LEFT_BUTTON_STATE_SKIRT_DRAG &&
		skirt_drag_is_held)
	{
		return SILK_POINTER_MOVE_SKIRT_DRAG;
	}
	if (*camera_gesture != SILK_CAMERA_GESTURE_NONE)
		return SILK_POINTER_MOVE_CAMERA_GESTURE;
	return SILK_POINTER_MOVE_NONE;
}

static inline void silk_pointer_state_end_camera_gesture(
	SilkLeftButtonState *left_button_state,
	SilkCameraGesture *camera_gesture)
{
	if (left_button_state == 0 || camera_gesture == 0)
		return;
	if (*left_button_state == SILK_LEFT_BUTTON_STATE_CAMERA_ORBIT)
		*left_button_state = SILK_LEFT_BUTTON_STATE_NONE;
	*camera_gesture = SILK_CAMERA_GESTURE_NONE;
}

static inline void silk_pointer_state_end_left(
	SilkLeftButtonState *left_button_state,
	SilkCameraGesture *camera_gesture)
{
	if (left_button_state == 0)
		return;

	switch (*left_button_state)
	{
		case SILK_LEFT_BUTTON_STATE_CAMERA_ORBIT:
			silk_pointer_state_end_camera_gesture(left_button_state, camera_gesture);
			break;
		case SILK_LEFT_BUTTON_STATE_STOCKING_DRAG:
		case SILK_LEFT_BUTTON_STATE_SKIRT_DRAG:
		case SILK_LEFT_BUTTON_STATE_CONSUMED:
			*left_button_state = SILK_LEFT_BUTTON_STATE_NONE;
			break;
		case SILK_LEFT_BUTTON_STATE_NONE:
		default:
			break;
	}
}

static inline void silk_pointer_state_end_right(
	SilkLeftButtonState *left_button_state,
	SilkCameraGesture *camera_gesture)
{
	if (camera_gesture == 0 ||
		*camera_gesture != SILK_CAMERA_GESTURE_PAN)
	{
		return;
	}

	silk_pointer_state_end_camera_gesture(left_button_state, camera_gesture);
}

static inline void silk_pointer_state_cancel(
	SilkLeftButtonState *left_button_state,
	SilkCameraGesture *camera_gesture)
{
	if (left_button_state != 0)
		*left_button_state = SILK_LEFT_BUTTON_STATE_NONE;
	if (camera_gesture != 0)
		*camera_gesture = SILK_CAMERA_GESTURE_NONE;
}

#endif
