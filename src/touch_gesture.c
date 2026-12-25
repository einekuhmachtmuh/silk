#include "touch_gesture.h"

#include "silk_math.h"

#include <float.h>
#include <math.h>
#include <stddef.h>

#define SILK_TOUCH_GESTURE_MIN_POINTER_DISTANCE_PIXELS 1.0

static int silk_touch_gesture_find_pointer(
	const SilkTouchPointer *pointers,
	size_t pointer_count,
	int32_t pointer_id,
	SilkTouchPointer *result)
{
	size_t index;

	if (pointers == NULL || result == NULL)
		return 0;

	for (index = 0u; index < pointer_count && index < 2u; ++index)
	{
		if (pointers[index].pointer_id == pointer_id)
		{
			*result = pointers[index];
			return 1;
		}
	}

	return 0;
}

static int silk_touch_gesture_validate_pointer(const SilkTouchPointer *pointer)
{
	return pointer != NULL &&
		silk_math_is_finite_float(pointer->x) &&
		silk_math_is_finite_float(pointer->y);
}

static void silk_touch_gesture_set_previous(
	SilkTouchGestureState *state,
	const SilkTouchPointer *first,
	const SilkTouchPointer *second)
{
	state->previous_x[0] = first->x;
	state->previous_y[0] = first->y;
	state->previous_x[1] = second->x;
	state->previous_y[1] = second->y;
}

void silk_touch_gesture_init(SilkTouchGestureState *state)
{
	if (state == NULL)
		return;

	state->mode = SILK_TOUCH_GESTURE_MODE_IDLE;
	state->pointer_ids[0] = -1;
	state->pointer_ids[1] = -1;
	state->previous_x[0] = 0.0f;
	state->previous_y[0] = 0.0f;
	state->previous_x[1] = 0.0f;
	state->previous_y[1] = 0.0f;
}

void silk_touch_gesture_cancel(SilkTouchGestureState *state)
{
	silk_touch_gesture_init(state);
}

int silk_touch_gesture_capture_until_up(SilkTouchGestureState *state)
{
	if (state == NULL || state->mode != SILK_TOUCH_GESTURE_MODE_SINGLE_POINTER)
		return 0;
	state->mode = SILK_TOUCH_GESTURE_MODE_SURFACE_OWNED_UNTIL_UP;
	return 1;
}

static int silk_touch_gesture_begin_single(
	SilkTouchGestureState *state,
	const SilkTouchPointer *pointer)
{
	if (state == NULL || !silk_touch_gesture_validate_pointer(pointer))
		return 0;

	state->mode = SILK_TOUCH_GESTURE_MODE_SINGLE_POINTER;
	state->pointer_ids[0] = pointer->pointer_id;
	state->pointer_ids[1] = -1;
	state->previous_x[0] = pointer->x;
	state->previous_y[0] = pointer->y;
	return 1;
}

static int silk_touch_gesture_begin_pair(
	SilkTouchGestureState *state,
	const SilkTouchPointer *pointers,
	size_t pointer_count)
{
	SilkTouchPointer first;
	SilkTouchPointer second;

	if (state == NULL || pointers == NULL || pointer_count != 2u ||
		pointers[0].pointer_id == pointers[1].pointer_id ||
		!silk_touch_gesture_validate_pointer(&pointers[0]) ||
		!silk_touch_gesture_validate_pointer(&pointers[1]))
	{
		if (state != NULL)
			state->mode = SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP;
		return 1;
	}

	if (!silk_touch_gesture_find_pointer(
			pointers, pointer_count, pointers[0].pointer_id, &first) ||
		!silk_touch_gesture_find_pointer(
			pointers, pointer_count, pointers[1].pointer_id, &second))
	{
		state->mode = SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP;
		return 1;
	}

	state->mode = SILK_TOUCH_GESTURE_MODE_TWO_POINTER;
	state->pointer_ids[0] = first.pointer_id;
	state->pointer_ids[1] = second.pointer_id;
	silk_touch_gesture_set_previous(state, &first, &second);
	return 1;
}

int silk_touch_gesture_take_over_surface_with_camera_pair(
	SilkTouchGestureState *state,
	const SilkTouchPointer *pointers,
	size_t pointer_count,
	int32_t captured_pointer_id)
{
	SilkTouchGestureState candidate;
	SilkTouchPointer captured_pointer;

	if (state == NULL || pointers == NULL ||
		state->mode != SILK_TOUCH_GESTURE_MODE_SURFACE_OWNED_UNTIL_UP ||
		state->pointer_ids[0] != captured_pointer_id || pointer_count != 2u ||
		!silk_touch_gesture_find_pointer(
			pointers, pointer_count, captured_pointer_id, &captured_pointer) ||
		!silk_touch_gesture_validate_pointer(&captured_pointer))
		return 0;

	candidate = *state;
	if (!silk_touch_gesture_begin_pair(&candidate, pointers, pointer_count) ||
		candidate.mode != SILK_TOUCH_GESTURE_MODE_TWO_POINTER)
		return 0;

	*state = candidate;
	return 1;
}

static int silk_touch_gesture_move_single(
	SilkTouchGestureState *state,
	SilkCamera *camera,
	const SilkTouchPointer *pointers,
	size_t pointer_count,
	float viewport_width_pixels)
{
	SilkTouchPointer pointer;
	float delta_x;
	float delta_y;

	if (pointer_count != 1u ||
		!silk_touch_gesture_find_pointer(
			pointers, pointer_count, state->pointer_ids[0], &pointer))
	{
		state->mode = SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP;
		return 1;
	}
	if (!silk_touch_gesture_validate_pointer(&pointer))
	{
		state->mode = SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP;
		return 1;
	}

	delta_x = pointer.x - state->previous_x[0];
	delta_y = pointer.y - state->previous_y[0];
	if (!silk_math_is_finite_float(delta_x) ||
		!silk_math_is_finite_float(delta_y))
	{
		state->mode = SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP;
		return 1;
	}

	if (!silk_camera_rotate_by_pointer_delta(
			camera, delta_x, delta_y, viewport_width_pixels))
	{
		state->mode = SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP;
		return 1;
	}

	state->previous_x[0] = pointer.x;
	state->previous_y[0] = pointer.y;
	return 1;
}

static int silk_touch_gesture_move_pair(
	SilkTouchGestureState *state,
	SilkCamera *camera,
	const SilkTouchPointer *pointers,
	size_t pointer_count,
	float viewport_width_pixels,
	float viewport_height_pixels)
{
	SilkTouchPointer first;
	SilkTouchPointer second;
	SilkCamera candidate;
	double previous_delta_x;
	double previous_delta_y;
	double current_delta_x;
	double current_delta_y;
	double previous_distance;
	double current_distance;
	double previous_centroid_x;
	double previous_centroid_y;
	double current_centroid_x;
	double current_centroid_y;
	double pan_delta_x;
	double pan_delta_y;
	double scale_factor = 1.0;
	double roll_delta_radians = 0.0;

	if (pointer_count != 2u ||
		!silk_touch_gesture_find_pointer(
			pointers, pointer_count, state->pointer_ids[0], &first) ||
		!silk_touch_gesture_find_pointer(
			pointers, pointer_count, state->pointer_ids[1], &second) ||
		!silk_touch_gesture_validate_pointer(&first) ||
		!silk_touch_gesture_validate_pointer(&second))
	{
		state->mode = SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP;
		return 1;
	}

	previous_delta_x = (double)state->previous_x[1] - (double)state->previous_x[0];
	previous_delta_y = (double)state->previous_y[1] - (double)state->previous_y[0];
	current_delta_x = (double)second.x - (double)first.x;
	current_delta_y = (double)second.y - (double)first.y;
	previous_distance = hypot(previous_delta_x, previous_delta_y);
	current_distance = hypot(current_delta_x, current_delta_y);
	previous_centroid_x =
		((double)state->previous_x[0] + (double)state->previous_x[1]) * 0.5;
	previous_centroid_y =
		((double)state->previous_y[0] + (double)state->previous_y[1]) * 0.5;
	current_centroid_x = ((double)first.x + (double)second.x) * 0.5;
	current_centroid_y = ((double)first.y + (double)second.y) * 0.5;
	pan_delta_x = current_centroid_x - previous_centroid_x;
	pan_delta_y = current_centroid_y - previous_centroid_y;

	if (!isfinite(previous_distance) || !isfinite(current_distance) ||
		!isfinite(previous_centroid_x) || !isfinite(previous_centroid_y) ||
		!isfinite(current_centroid_x) || !isfinite(current_centroid_y) ||
		!isfinite(pan_delta_x) || !isfinite(pan_delta_y) ||
		fabs(pan_delta_x) > (double)FLT_MAX ||
		fabs(pan_delta_y) > (double)FLT_MAX ||
		fabs(previous_centroid_x) > (double)FLT_MAX ||
		fabs(previous_centroid_y) > (double)FLT_MAX)
	{
		state->mode = SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP;
		return 1;
	}

	if (previous_distance >= SILK_TOUCH_GESTURE_MIN_POINTER_DISTANCE_PIXELS &&
		current_distance >= SILK_TOUCH_GESTURE_MIN_POINTER_DISTANCE_PIXELS)
	{
		scale_factor = current_distance / previous_distance;
		roll_delta_radians =
			remainder(
				atan2(current_delta_y, current_delta_x) -
				atan2(previous_delta_y, previous_delta_x),
				6.28318530717958647692);
	}

	if (!isfinite(scale_factor) || scale_factor <= 0.0 ||
		!isfinite(roll_delta_radians) ||
		fabs(scale_factor) > (double)FLT_MAX ||
		fabs(roll_delta_radians) > (double)FLT_MAX)
	{
		state->mode = SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP;
		return 1;
	}

	candidate = *camera;
	if ((fabs(scale_factor - 1.0) > 1.0e-7 &&
			!silk_camera_zoom_by_factor_at(
				&candidate,
				(float)scale_factor,
				(float)previous_centroid_x,
				(float)previous_centroid_y,
				viewport_width_pixels,
				viewport_height_pixels)) ||
		(fabs(roll_delta_radians) > 1.0e-7 &&
			!silk_camera_roll_at(
				&candidate,
				(float)roll_delta_radians,
				(float)previous_centroid_x,
				(float)previous_centroid_y,
				viewport_width_pixels,
				viewport_height_pixels)) ||
		((fabs(pan_delta_x) > 1.0e-7 || fabs(pan_delta_y) > 1.0e-7) &&
			!silk_camera_pan(
				&candidate,
				(float)pan_delta_x,
				(float)pan_delta_y,
				viewport_height_pixels)))
	{
		state->mode = SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP;
		return 1;
	}

	*camera = candidate;
	silk_touch_gesture_set_previous(state, &first, &second);
	return 1;
}

int silk_touch_gesture_handle(
	SilkTouchGestureState *state,
	SilkCamera *camera,
	SilkTouchGestureAction action,
	const SilkTouchPointer *pointers,
	size_t pointer_count,
	float viewport_width_pixels,
	float viewport_height_pixels)
{
	if (state == NULL || camera == NULL)
		return 0;

	switch (action)
	{
		case SILK_TOUCH_GESTURE_ACTION_DOWN:
			silk_touch_gesture_cancel(state);
			if (pointer_count != 1u ||
				!silk_touch_gesture_begin_single(state, pointers))
			{
				silk_touch_gesture_cancel(state);
				return 0;
			}
			return 1;

		case SILK_TOUCH_GESTURE_ACTION_POINTER_DOWN:
			if (state->mode == SILK_TOUCH_GESTURE_MODE_SURFACE_OWNED_UNTIL_UP)
				return 1;
			if (state->mode == SILK_TOUCH_GESTURE_MODE_SINGLE_POINTER)
			{
				if (!silk_touch_gesture_begin_pair(state, pointers, pointer_count))
					return 0;
				return 1;
			}
			state->mode = SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP;
			return 1;

		case SILK_TOUCH_GESTURE_ACTION_MOVE:
			if (state->mode == SILK_TOUCH_GESTURE_MODE_SURFACE_OWNED_UNTIL_UP)
				return 1;
			if (!silk_math_is_finite_float(viewport_width_pixels) ||
				!silk_math_is_finite_float(viewport_height_pixels) ||
				viewport_width_pixels <= 0.0f || viewport_height_pixels <= 0.0f)
			{
				state->mode = SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP;
				return 1;
			}
			if (state->mode == SILK_TOUCH_GESTURE_MODE_SINGLE_POINTER)
			{
				return silk_touch_gesture_move_single(
					state, camera, pointers, pointer_count, viewport_width_pixels);
			}
			if (state->mode == SILK_TOUCH_GESTURE_MODE_TWO_POINTER)
			{
				return silk_touch_gesture_move_pair(
					state,
					camera,
					pointers,
					pointer_count,
					viewport_width_pixels,
					viewport_height_pixels);
			}
			return state->mode == SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP;

		case SILK_TOUCH_GESTURE_ACTION_POINTER_UP:
			if (state->mode == SILK_TOUCH_GESTURE_MODE_SURFACE_OWNED_UNTIL_UP)
				return 1;
			if (state->mode == SILK_TOUCH_GESTURE_MODE_TWO_POINTER ||
				state->mode == SILK_TOUCH_GESTURE_MODE_SINGLE_POINTER)
			{
				state->mode = SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP;
				return 1;
			}
			return state->mode == SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP;

		case SILK_TOUCH_GESTURE_ACTION_UP:
		case SILK_TOUCH_GESTURE_ACTION_CANCEL:
			silk_touch_gesture_cancel(state);
			return 1;

		default:
			silk_touch_gesture_cancel(state);
			return 0;
	}
}
