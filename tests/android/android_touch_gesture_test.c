#include "camera.h"
#include "touch_gesture.h"

#include <math.h>
#include <stdio.h>

#define SILK_TEST_TOUCH_VIEWPORT_WIDTH 400.0f
#define SILK_TEST_TOUCH_VIEWPORT_HEIGHT 300.0f

static int silk_test_touch_check(int condition, const char *message)
{
	if (!condition)
		fprintf(stderr, "touch gesture test failed: %s
", message);
	return condition;
}

static int silk_test_touch_orientation_changed(
	const SilkCamera *left,
	const SilkCamera *right)
{
	const float difference =
		fabsf(left->orientation.x - right->orientation.x) +
		fabsf(left->orientation.y - right->orientation.y) +
		fabsf(left->orientation.z - right->orientation.z) +
		fabsf(left->orientation.w - right->orientation.w);
	return difference > 1.0e-5f;
}

static int silk_test_touch_dispatch(
	SilkTouchGestureState *state,
	SilkCamera *camera,
	SilkTouchGestureAction action,
	const SilkTouchPointer *pointers,
	size_t pointer_count)
{
	return silk_touch_gesture_handle(
		state,
		camera,
		action,
		pointers,
		pointer_count,
		SILK_TEST_TOUCH_VIEWPORT_WIDTH,
		SILK_TEST_TOUCH_VIEWPORT_HEIGHT);
}

static int silk_test_touch_single_finger_orbit(void)
{
	SilkCamera camera;
	SilkCamera initial;
	SilkTouchGestureState state;
	const SilkTouchPointer down[] = {{7, 80.0f, 90.0f}};
	const SilkTouchPointer move[] = {{7, 126.0f, 114.0f}};

	if (!silk_camera_initialize(&camera))
		return silk_test_touch_check(0, "camera initialization");
	initial = camera;
	silk_touch_gesture_init(&state);
	if (!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_DOWN, down, 1u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_MOVE, move, 1u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_UP, NULL, 0u))
		return silk_test_touch_check(0, "single-finger event dispatch");
	return silk_test_touch_check(
		silk_test_touch_orientation_changed(&initial, &camera),
		"single-finger movement must change yaw/pitch orientation");
}

static int silk_test_touch_two_finger_pan(void)
{
	SilkCamera camera;
	SilkCamera initial;
	SilkTouchGestureState state;
	const SilkTouchPointer first[] = {
		{3, 100.0f, 100.0f},
		{9, 200.0f, 100.0f}
	};
	const SilkTouchPointer moved[] = {
		{3, 130.0f, 120.0f},
		{9, 230.0f, 120.0f}
	};
	const float zoom_before = 1.0f;

	if (!silk_camera_initialize(&camera))
		return silk_test_touch_check(0, "camera initialization");
	initial = camera;
	silk_touch_gesture_init(&state);
	if (!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_DOWN, first, 1u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_POINTER_DOWN, first, 2u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_MOVE, moved, 2u))
		return silk_test_touch_check(0, "two-finger pan dispatch");
	return silk_test_touch_check(
		(camera.zoom_factor == zoom_before) &&
		silk_test_touch_orientation_changed(&initial, &camera) == 0 &&
		(fabsf(camera.focus.x - initial.focus.x) +
		 fabsf(camera.focus.y - initial.focus.y) +
		 fabsf(camera.focus.z - initial.focus.z) > 1.0e-4f),
		"same-direction two-finger drag must pan without zoom or roll");
}

static int silk_test_touch_pinch_zoom(void)
{
	SilkCamera camera;
	SilkTouchGestureState state;
	const SilkTouchPointer first[] = {
		{1, 150.0f, 150.0f},
		{2, 250.0f, 150.0f}
	};
	const SilkTouchPointer pinch[] = {
		{1, 130.0f, 150.0f},
		{2, 270.0f, 150.0f}
	};

	if (!silk_camera_initialize(&camera))
		return silk_test_touch_check(0, "camera initialization");
	silk_touch_gesture_init(&state);
	if (!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_DOWN, first, 1u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_POINTER_DOWN, first, 2u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_MOVE, pinch, 2u))
		return silk_test_touch_check(0, "pinch event dispatch");
	return silk_test_touch_check(
		fabsf(camera.zoom_factor - 1.4f) < 1.0e-4f,
		"pinch distance ratio must scale orthographic zoom exactly");
}

static int silk_test_touch_roll(void)
{
	SilkCamera camera;
	SilkCamera initial;
	SilkTouchGestureState state;
	const SilkTouchPointer first[] = {
		{4, 150.0f, 150.0f},
		{8, 250.0f, 150.0f}
	};
	const SilkTouchPointer rotated[] = {
		{4, 164.64466f, 114.64466f},
		{8, 235.35534f, 185.35534f}
	};

	if (!silk_camera_initialize(&camera))
		return silk_test_touch_check(0, "camera initialization");
	initial = camera;
	silk_touch_gesture_init(&state);
	if (!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_DOWN, first, 1u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_POINTER_DOWN, first, 2u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_MOVE, rotated, 2u))
		return silk_test_touch_check(0, "roll event dispatch");
	return silk_test_touch_check(
		silk_test_touch_orientation_changed(&initial, &camera) &&
		fabsf(camera.zoom_factor - initial.zoom_factor) < 1.0e-5f &&
		(fabsf(camera.focus.x - initial.focus.x) +
		 fabsf(camera.focus.y - initial.focus.y) +
		 fabsf(camera.focus.z - initial.focus.z) < 1.0e-4f),
		"two-finger line-angle change must roll around its centroid");
}

static int silk_test_touch_combined_transform_and_pointer_order(void)
{
	SilkCamera camera;
	SilkTouchGestureState state;
	SilkCamera initial;
	const SilkTouchPointer first[] = {
		{11, 100.0f, 120.0f},
		{22, 200.0f, 120.0f}
	};
	const SilkTouchPointer moved_reordered[] = {
		{22, 250.0f, 195.0f},
		{11, 130.0f, 105.0f}
	};

	if (!silk_camera_initialize(&camera))
		return silk_test_touch_check(0, "camera initialization");
	initial = camera;
	silk_touch_gesture_init(&state);
	if (!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_DOWN, first, 1u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_POINTER_DOWN, first, 2u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_MOVE, moved_reordered, 2u))
		return silk_test_touch_check(0, "combined transform dispatch");
	return silk_test_touch_check(
		fabsf(camera.zoom_factor - 1.5f) < 1.0e-4f &&
		silk_test_touch_orientation_changed(&initial, &camera) &&
		(fabsf(camera.focus.x - initial.focus.x) +
		 fabsf(camera.focus.y - initial.focus.y) +
		 fabsf(camera.focus.z - initial.focus.z) > 1.0e-4f),
		"pointer order must not affect combined pinch, roll and pan");
}

static int silk_test_touch_no_pointer_promotion(void)
{
	SilkCamera camera;
	SilkTouchGestureState state;
	const SilkTouchPointer first[] = {
		{5, 100.0f, 100.0f},
		{6, 200.0f, 100.0f}
	};
	const SilkTouchPointer one_remaining[] = {{6, 210.0f, 110.0f}};
	const SilkTouchPointer three[] = {
		{5, 100.0f, 100.0f},
		{6, 200.0f, 100.0f},
		{7, 150.0f, 150.0f}
	};
	SilkCamera initial;

	if (!silk_camera_initialize(&camera))
		return silk_test_touch_check(0, "camera initialization");
	initial = camera;
	silk_touch_gesture_init(&state);
	if (!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_DOWN, first, 1u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_POINTER_DOWN, first, 2u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_POINTER_UP, first, 2u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_MOVE, one_remaining, 1u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_UP, NULL, 0u))
		return silk_test_touch_check(0, "pointer-up transition dispatch");
	if (!silk_test_touch_check(
			!silk_test_touch_orientation_changed(&initial, &camera),
			"remaining finger must not become a new single-pointer gesture"))
		return 0;

	if (!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_DOWN, first, 1u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_POINTER_DOWN, first, 2u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_POINTER_DOWN, three, 3u) ||
		state.mode != SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP)
		return silk_test_touch_check(0, "third pointer must cancel and suppress current gesture");
	return silk_test_touch_dispatch(
		&state, &camera, SILK_TOUCH_GESTURE_ACTION_CANCEL, NULL, 0u);
}

int main(void)
{
	if (!silk_test_touch_single_finger_orbit() ||
		!silk_test_touch_two_finger_pan() ||
		!silk_test_touch_pinch_zoom() ||
		!silk_test_touch_roll() ||
		!silk_test_touch_combined_transform_and_pointer_order() ||
		!silk_test_touch_no_pointer_promotion())
		return 1;

	printf("Android touch gesture tests passed: single-pointer orbit, two-pointer pan/roll/zoom, pointer identity and cancellation
");
	return 0;
}
