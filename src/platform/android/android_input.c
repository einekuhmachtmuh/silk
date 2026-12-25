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

static int silk_android_input_owner_has_drag(SilkCoreInputOwner owner)
{
	return owner == SILK_CORE_INPUT_OWNER_STOCKING_DRAG ||
		owner == SILK_CORE_INPUT_OWNER_SKIRT_DRAG;
}

static void silk_android_input_clear_owner(SilkAndroidInputState *input_state)
{
	if (input_state == NULL)
		return;

	memset(&input_state->captured_pick, 0, sizeof(input_state->captured_pick));
	input_state->owner = SILK_CORE_INPUT_OWNER_NONE;
	input_state->drag_pointer_id = -1;
	input_state->has_captured_pick = 0;
	input_state->has_drag_pointer = 0;
}

void silk_android_input_init(SilkAndroidInputState *input_state)
{
	if (input_state == NULL)
		return;

	memset(input_state, 0, sizeof(*input_state));
	silk_touch_gesture_init(&input_state->gesture);
	silk_android_input_clear_owner(input_state);
}

void silk_android_input_cancel(
	SilkAndroidInputState *input_state,
	SilkCoreApp *core_app)
{
	if (input_state == NULL)
		return;

	if (core_app != NULL &&
		silk_android_input_owner_has_drag(input_state->owner))
	{
		(void)silk_core_app_end_drag(core_app);
	}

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

static void silk_android_input_log_drag_failure(
	const char *operation,
	SilkCoreInputOwner owner)
{
	char message[160];
	int written;

	if (operation == NULL)
		return;

	written = snprintf(
		message,
		sizeof(message),
		"DRAG_FAILURE operation=%s owner=%s",
		operation,
		silk_android_input_owner_name(owner));
	if (written > 0 && (size_t)written < sizeof(message))
		silk_android_debug_log_event(message);
}

static void silk_android_input_log_drag_end(
	const char *reason,
	SilkCoreInputOwner owner)
{
	char message[160];
	int written;

	if (reason == NULL)
		return;

	written = snprintf(
		message,
		sizeof(message),
		"DRAG_END reason=%s owner=%s",
		reason,
		silk_android_input_owner_name(owner));
	if (written > 0 && (size_t)written < sizeof(message))
		silk_android_debug_log_event(message);
}

static void silk_android_input_log_camera_takeover(
	SilkCoreInputOwner previous_owner,
	const SilkTouchPointer *pointers)
{
	char message[160];
	int written;

	if (pointers == NULL)
		return;

	written = snprintf(
		message,
		sizeof(message),
		"CAMERA_GESTURE_TAKEOVER from=%s pointer0=%d pointer1=%d",
		silk_android_input_owner_name(previous_owner),
		(int)pointers[0].pointer_id,
		(int)pointers[1].pointer_id);
	if (written > 0 && (size_t)written < sizeof(message))
		silk_android_debug_log_event(message);
}
#endif

static int silk_android_input_find_event_pointer(
	const AInputEvent *event,
	int32_t pointer_id,
	float *x,
	float *y)
{
	size_t index;
	size_t count;

	if (event == NULL || x == NULL || y == NULL)
		return 0;
	count = AMotionEvent_getPointerCount(event);

	for (index = 0u; index < count; ++index)
	{
		if (AMotionEvent_getPointerId(event, index) == pointer_id)
		{
			*x = AMotionEvent_getX(event, index);
			*y = AMotionEvent_getY(event, index);
			return 1;
		}
	}

	return 0;
}

static void silk_android_input_release_drag(
	SilkAndroidInputState *input_state,
	SilkCoreApp *core_app,
	const char *reason)
{
	const SilkCoreInputOwner owner =
		input_state != NULL ? input_state->owner : SILK_CORE_INPUT_OWNER_NONE;

	if (input_state == NULL)
		return;

	if (core_app != NULL && silk_android_input_owner_has_drag(owner))
	{
		if (!silk_core_app_end_drag(core_app))
		{
#if SILK_DEBUG
			silk_android_input_log_drag_failure(reason, owner);
#endif
		}
#if SILK_DEBUG
		else
		{
			silk_android_input_log_drag_end(reason, owner);
		}
#endif
	}
#if !SILK_DEBUG
	(void)reason;
#endif
	input_state->has_drag_pointer = 0;
	input_state->drag_pointer_id = -1;
}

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
	int32_t raw_action;
	int32_t action;
	int32_t action_index;
	float viewport_width;
	float viewport_height;
	float drag_x;
	float drag_y;
	int pick_succeeded;
	int handled;

	if (input_state == NULL || core_app == NULL ||
		core_app->initialized != 1 || event == NULL)
		return 0;
	if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION)
		return 0;

	raw_action = AMotionEvent_getAction(event);
	action = raw_action & AMOTION_EVENT_ACTION_MASK;
	if (action == AMOTION_EVENT_ACTION_CANCEL)
	{
		handled = input_state->owner != SILK_CORE_INPUT_OWNER_NONE;
		silk_android_input_cancel(input_state, core_app);
		return handled;
	}
	if ((AInputEvent_getSource(event) & AINPUT_SOURCE_CLASS_POINTER) == 0)
		return 0;

	switch (action)
	{
		case AMOTION_EVENT_ACTION_DOWN:
			gesture_action = SILK_TOUCH_GESTURE_ACTION_DOWN;
			silk_android_input_cancel(input_state, core_app);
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
				silk_android_input_cancel(input_state, core_app);
				return 1;
			}
			return 0;
		}
	}

	if (gesture_action == SILK_TOUCH_GESTURE_ACTION_UP ||
		gesture_action == SILK_TOUCH_GESTURE_ACTION_POINTER_UP)
	{
		if (silk_android_input_owner_has_drag(input_state->owner) &&
			input_state->has_drag_pointer)
		{
			action_index = (raw_action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >>
				AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
			if (gesture_action == SILK_TOUCH_GESTURE_ACTION_UP ||
				(action_index >= 0 && (size_t)action_index < pointer_count &&
					AMotionEvent_getPointerId(event, (size_t)action_index) ==
						input_state->drag_pointer_id))
				silk_android_input_release_drag(
					input_state, core_app,
					gesture_action == SILK_TOUCH_GESTURE_ACTION_UP
						? "final-up" : "drag-pointer-up");
		}

		handled = silk_touch_gesture_handle(
			&input_state->gesture, &core_app->camera, gesture_action,
			NULL, 0u, 0.0f, 0.0f);
		if (gesture_action == SILK_TOUCH_GESTURE_ACTION_UP)
			silk_android_input_clear_owner(input_state);
		return handled;
	}

	if (pointer_count > 2u)
	{
		if (silk_android_input_owner_has_drag(input_state->owner) &&
			input_state->has_drag_pointer &&
			gesture_action == SILK_TOUCH_GESTURE_ACTION_MOVE)
		{
			if (window == NULL ||
				!silk_android_input_find_event_pointer(
					event, input_state->drag_pointer_id, &drag_x, &drag_y))
			{
				silk_android_input_release_drag(
					input_state, core_app, "captured-pointer-missing");
			}
			else
			{
				viewport_width = (float)ANativeWindow_getWidth(window);
				viewport_height = (float)ANativeWindow_getHeight(window);
				if (viewport_width <= 0.0f || viewport_height <= 0.0f ||
					!silk_core_app_update_drag_target(
						core_app, input_state->owner,
						drag_x, drag_y, viewport_width, viewport_height))
					silk_android_input_release_drag(
						input_state, core_app, "target-update-failed");
			}
		}
		return silk_touch_gesture_handle(
			&input_state->gesture, &core_app->camera, gesture_action,
			NULL, pointer_count, 0.0f, 0.0f);
	}

	for (index = 0u; index < pointer_count; ++index)
	{
		pointers[index].pointer_id = AMotionEvent_getPointerId(event, index);
		pointers[index].x = AMotionEvent_getX(event, index);
		pointers[index].y = AMotionEvent_getY(event, index);
	}

	if (gesture_action == SILK_TOUCH_GESTURE_ACTION_POINTER_DOWN &&
		pointer_count == 2u &&
		silk_android_input_owner_has_drag(input_state->owner) &&
		input_state->has_drag_pointer)
	{
		const SilkCoreInputOwner previous_owner = input_state->owner;
		const SilkTouchGestureState previous_gesture = input_state->gesture;

		if (!silk_touch_gesture_take_over_surface_with_camera_pair(
				&input_state->gesture,
				pointers,
				pointer_count,
				input_state->drag_pointer_id))
			return 1;

		if (!silk_core_app_end_drag(core_app))
		{
			input_state->gesture = previous_gesture;
#if SILK_DEBUG
			silk_android_input_log_drag_failure("two-finger-camera-takeover", previous_owner);
#endif
			return 1;
		}

#if SILK_DEBUG
		silk_android_input_log_drag_end("two-finger-camera-takeover", previous_owner);
		silk_android_input_log_camera_takeover(previous_owner, pointers);
#endif
		memset(&input_state->captured_pick, 0, sizeof(input_state->captured_pick));
		input_state->has_captured_pick = 0;
		input_state->drag_pointer_id = -1;
		input_state->has_drag_pointer = 0;
		input_state->owner = SILK_CORE_INPUT_OWNER_CAMERA;
		return 1;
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

		if (silk_android_input_owner_has_drag(owner))
		{
			if (pick_succeeded &&
				silk_core_app_begin_drag(core_app, owner, &input_state->captured_pick))
			{
				input_state->drag_pointer_id = pointers[0].pointer_id;
				input_state->has_drag_pointer = 1;
			}
			else
			{
				owner = SILK_CORE_INPUT_OWNER_INVALID;
			}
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
		silk_android_input_cancel(input_state, core_app);
		return 1;
	}

	if (silk_android_input_owner_has_drag(input_state->owner) &&
		input_state->has_drag_pointer &&
		gesture_action == SILK_TOUCH_GESTURE_ACTION_MOVE)
	{
		int pointer_found = 0;

		for (index = 0u; index < pointer_count; ++index)
		{
			if (pointers[index].pointer_id == input_state->drag_pointer_id)
			{
				drag_x = pointers[index].x;
				drag_y = pointers[index].y;
				pointer_found = 1;
				break;
			}
		}

		viewport_width = (float)ANativeWindow_getWidth(window);
		viewport_height = (float)ANativeWindow_getHeight(window);
		if (!pointer_found || viewport_width <= 0.0f || viewport_height <= 0.0f ||
			!silk_core_app_update_drag_target(
				core_app, input_state->owner,
				drag_x, drag_y, viewport_width, viewport_height))
			silk_android_input_release_drag(
				input_state, core_app,
				pointer_found ? "target-update-failed" : "captured-pointer-missing");
		return 1;
	}

	return silk_touch_gesture_handle(
		&input_state->gesture, &core_app->camera, gesture_action,
		pointers, pointer_count,
		(float)ANativeWindow_getWidth(window),
		(float)ANativeWindow_getHeight(window));
}
