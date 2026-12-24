#include "android_input.h"

#include <android/input.h>
#include <android/native_window.h>

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "android_debug_scope.h"

#ifndef SILK_DEBUG
#define SILK_DEBUG 0
#endif

#if SILK_DEBUG
#include "android_debug_log.h"
#endif

static void silk_android_input_clear_owner(SilkAndroidInputState *input_state)
{
	if (input_state == NULL)
		return;
	memset(&input_state->captured_pick, 0, sizeof(input_state->captured_pick));
	input_state->owner = SILK_CORE_INPUT_OWNER_NONE;
	input_state->has_captured_pick = 0;
}

void silk_android_input_init(SilkAndroidInputState *input_state)
{
	if (input_state == NULL)
		return;
	memset(input_state, 0, sizeof(*input_state));
	silk_touch_gesture_init(&input_state->gesture);
	input_state->owner = SILK_CORE_INPUT_OWNER_NONE;
}

void silk_android_input_cancel(SilkAndroidInputState *input_state)
{
	if (input_state == NULL)
		return;
	silk_touch_gesture_cancel(&input_state->gesture);
	silk_android_input_clear_owner(input_state);
}

#if SILK_DEBUG
static const char *silk_android_input_owner_name(SilkCoreInputOwner owner)
{
	switch (owner)
	{
		case SILK_CORE_INPUT_OWNER_CAMERA: return "CAMERA";
		case SILK_CORE_INPUT_OWNER_STOCKING_DRAG: return "STOCKING_DRAG";
		case SILK_CORE_INPUT_OWNER_SKIRT_DRAG: return "SKIRT_DRAG";
		case SILK_CORE_INPUT_OWNER_BLOCKED: return "BLOCKED";
		case SILK_CORE_INPUT_OWNER_INVALID: return "INVALID";
		case SILK_CORE_INPUT_OWNER_NONE:
		default: return "NONE";
	}
}

static void silk_android_input_log_owner(
	const SilkAndroidInputState *input_state,
	const SilkTouchPointer *pointer)
{
	char message[192];
	int written;
	if (input_state == NULL || pointer == NULL)
		return;
	written = snprintf(
		message,
		sizeof(message),
		"INPUT_DOWN owner=%s surface=%d pointer=%d x=%.2f y=%.2f",
		silk_android_input_owner_name(input_state->owner),
		input_state->has_captured_pick ? (int)input_state->captured_pick.surface : 0,
		pointer->pointer_id,
		(double)pointer->x,
		(double)pointer->y);
	if (written > 0 && (size_t)written < sizeof(message))
		silk_android_debug_log_event(message);
}
#endif

int32_t silk_android_input_handle_event(
	SilkAndroidInputState *input_state,
	SilkCoreApp *core_app,
	AInputEvent *event,
	ANativeWindow *window)
{
	SilkTouchPointer pointers[2];
	SilkTouchGestureAction gesture_action;
	SilkRendererPick pick = {0};
	SilkCoreInputOwner owner;
	size_t pointer_count;
	size_t index;
	int32_t action;
	float viewport_width;
	float viewport_height;
	int pick_succeeded;
	int handled;

	if (input_state == NULL || core_app == NULL ||
		core_app->initialized != 1 || event == NULL)
		return 0;
	if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION)
		return 0;

	action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
	if (action == AMOTION_EVENT_ACTION_CANCEL)
	{
		handled = input_state->owner != SILK_CORE_INPUT_OWNER_NONE;
		silk_android_input_cancel(input_state);
		return handled;
	}
	if ((AInputEvent_getSource(event) & AINPUT_SOURCE_CLASS_POINTER) == 0)
		return 0;

	switch (action)
	{
		case AMOTION_EVENT_ACTION_DOWN:
			gesture_action = SILK_TOUCH_GESTURE_ACTION_DOWN;
			silk_android_input_cancel(input_state);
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

	if (gesture_action != SILK_TOUCH_GESTURE_ACTION_DOWN &&
		input_state->owner == SILK_CORE_INPUT_OWNER_NONE)
		return 0;

	pointer_count = AMotionEvent_getPointerCount(event);
	for (index = 0u; index < pointer_count; ++index)
	{
		if (AMotionEvent_getToolType(event, index) != AMOTION_EVENT_TOOL_TYPE_FINGER)
		{
			if (input_state->owner != SILK_CORE_INPUT_OWNER_NONE)
			{
				silk_android_input_cancel(input_state);
				return 1;
			}
			return 0;
		}
	}

	if (gesture_action == SILK_TOUCH_GESTURE_ACTION_UP ||
		gesture_action == SILK_TOUCH_GESTURE_ACTION_POINTER_UP)
	{
		handled = silk_touch_gesture_handle(
			&input_state->gesture, &core_app->camera, gesture_action,
			NULL, 0u, 0.0f, 0.0f);
		if (gesture_action == SILK_TOUCH_GESTURE_ACTION_UP)
			silk_android_input_clear_owner(input_state);
		return handled;
	}

	if (pointer_count > 2u)
		return silk_touch_gesture_handle(
			&input_state->gesture, &core_app->camera, gesture_action,
			NULL, pointer_count, 0.0f, 0.0f);

	for (index = 0u; index < pointer_count; ++index)
	{
		pointers[index].pointer_id = AMotionEvent_getPointerId(event, (size_t)index);
		pointers[index].x = AMotionEvent_getX(event, (size_t)index);
		pointers[index].y = AMotionEvent_getY(event, (size_t)index);
	}

	if (gesture_action == SILK_TOUCH_GESTURE_ACTION_DOWN)
	{
		if (!silk_touch_gesture_handle(
				&input_state->gesture, &core_app->camera, gesture_action,
				pointers, pointer_count, 0.0f, 0.0f))
			return 0;

		if (window == NULL)
		{
			owner = SILK_CORE_INPUT_OWNER_INVALID;
			(void)silk_touch_gesture_capture_until_up(&input_state->gesture);
			input_state->owner = owner;
			return 1;
		}
		viewport_width = (float)ANativeWindow_getWidth(window);
		viewport_height = (float)ANativeWindow_getHeight(window);
		if (viewport_width <= 0.0f || viewport_height <= 0.0f)
		{
			owner = SILK_CORE_INPUT_OWNER_INVALID;
			(void)silk_touch_gesture_capture_until_up(&input_state->gesture);
			input_state->owner = owner;
			return 1;
		}

		SILK_DEBUG_CPU_BEGIN(android_pick_timer);
		pick_succeeded = silk_core_app_pick(
			core_app, pointers[0].x, pointers[0].y,
			viewport_width, viewport_height, &pick);
		SILK_DEBUG_CPU_END(android_pick_timer, "input.pick_surface");

		if (!pick_succeeded)
			owner = SILK_CORE_INPUT_OWNER_INVALID;
		else
		{
			input_state->captured_pick = pick;
			input_state->has_captured_pick = 1;
			owner = silk_core_app_classify_pick_owner(&pick);
		}
		input_state->owner = owner;
#if SILK_DEBUG
		silk_android_input_log_owner(input_state, &pointers[0]);
#endif
		if (owner != SILK_CORE_INPUT_OWNER_CAMERA)
			(void)silk_touch_gesture_capture_until_up(&input_state->gesture);
		return 1;
	}

	if (window == NULL)
	{
		silk_android_input_cancel(input_state);
		return 1;
	}

	return silk_touch_gesture_handle(
		&input_state->gesture, &core_app->camera, gesture_action,
		pointers, pointer_count,
		(float)ANativeWindow_getWidth(window),
		(float)ANativeWindow_getHeight(window));
}
