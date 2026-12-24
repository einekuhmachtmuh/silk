#include "android_input.h"

#include <android/input.h>
#include <android/native_window.h>

#include <stddef.h>
#include <stdint.h>

void silk_android_input_cancel(SilkTouchGestureState *gesture_state)
{
	silk_touch_gesture_cancel(gesture_state);
}

int32_t silk_android_input_handle_event(
	SilkTouchGestureState *gesture_state,
	SilkCamera *camera,
	AInputEvent *event,
	ANativeWindow *window)
{
	SilkTouchPointer pointers[2];
	SilkTouchGestureAction gesture_action;
	size_t pointer_count;
	size_t index;
	int32_t action;

	if (gesture_state == NULL || camera == NULL || event == NULL)
		return 0;
	if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION)
		return 0;

	action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
	if (action == AMOTION_EVENT_ACTION_CANCEL)
	{
		silk_android_input_cancel(gesture_state);
		return 1;
	}
	if ((AInputEvent_getSource(event) & AINPUT_SOURCE_CLASS_POINTER) == 0)
		return 0;
	switch (action)
	{
		case AMOTION_EVENT_ACTION_DOWN:
			gesture_action = SILK_TOUCH_GESTURE_ACTION_DOWN;
			break;
		case AMOTION_EVENT_ACTION_POINTER_DOWN:
			gesture_action = SILK_TOUCH_GESTURE_ACTION_POINTER_DOWN;
			break;
		case AMOTION_EVENT_ACTION_MOVE:
			gesture_action = SILK_TOUCH_GESTURE_ACTION_MOVE;
			break;
		case AMOTION_EVENT_ACTION_POINTER_UP:
			gesture_action = SILK_TOUCH_GESTURE_ACTION_POINTER_UP;
			break;
		case AMOTION_EVENT_ACTION_UP:
			gesture_action = SILK_TOUCH_GESTURE_ACTION_UP;
			break;
		default:
			return 0;
	}

	pointer_count = AMotionEvent_getPointerCount(event);
	if (pointer_count > 0u)
	{
		const size_t checked_count = pointer_count < 2u ? pointer_count : 2u;
		for (index = 0u; index < checked_count; ++index)
		{
			if (AMotionEvent_getToolType(event, index) != AMOTION_EVENT_TOOL_TYPE_FINGER)
			{
				if (gesture_state->mode != SILK_TOUCH_GESTURE_MODE_IDLE)
				{
					silk_android_input_cancel(gesture_state);
					return 1;
				}
				return 0;
			}
		}
	}

	if (gesture_action == SILK_TOUCH_GESTURE_ACTION_UP ||
		gesture_action == SILK_TOUCH_GESTURE_ACTION_POINTER_UP)
	{
		return silk_touch_gesture_handle(
			gesture_state,
			camera,
			gesture_action,
			NULL,
			0u,
			0.0f,
			0.0f);
	}

	if (pointer_count > 2u)
	{
		return silk_touch_gesture_handle(
			gesture_state,
			camera,
			gesture_action,
			NULL,
			pointer_count,
			0.0f,
			0.0f);
	}

	for (index = 0u; index < pointer_count; ++index)
	{
		pointers[index].pointer_id = AMotionEvent_getPointerId(event, index);
		pointers[index].x = AMotionEvent_getX(event, index);
		pointers[index].y = AMotionEvent_getY(event, index);
	}

	if (gesture_action == SILK_TOUCH_GESTURE_ACTION_DOWN ||
		gesture_action == SILK_TOUCH_GESTURE_ACTION_POINTER_DOWN)
	{
		if (window == NULL)
		{
			silk_android_input_cancel(gesture_state);
			return 1;
		}
		return silk_touch_gesture_handle(
			gesture_state,
			camera,
			gesture_action,
			pointers,
			pointer_count,
			(float)ANativeWindow_getWidth(window),
			(float)ANativeWindow_getHeight(window));
	}

	if (window == NULL)
	{
		silk_android_input_cancel(gesture_state);
		return 1;
	}
	return silk_touch_gesture_handle(
		gesture_state,
		camera,
		gesture_action,
		pointers,
		pointer_count,
		(float)ANativeWindow_getWidth(window),
		(float)ANativeWindow_getHeight(window));
}
