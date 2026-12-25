#include "camera.h"
#include "touch_gesture.h"

#include <float.h>
#include <math.h>
#include <stdio.h>

#define SILK_TEST_TOUCH_VIEWPORT_WIDTH 400.0f
#define SILK_TEST_TOUCH_VIEWPORT_HEIGHT 300.0f

static int silk_test_touch_check(int condition, const char *message)
{
	if (!condition)
		fprintf(stderr, "touch gesture test failed: %s\n", message);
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

static SilkVec3 silk_test_touch_world_anchor(
	const SilkCamera *camera,
	float pointer_x,
	float pointer_y)
{
	const double height =
		(double)camera->overview_height / (double)camera->zoom_factor;
	const double normalized_x =
		((double)pointer_x - (double)SILK_TEST_TOUCH_VIEWPORT_WIDTH * 0.5) /
		(double)SILK_TEST_TOUCH_VIEWPORT_HEIGHT;
	const double normalized_y =
		((double)SILK_TEST_TOUCH_VIEWPORT_HEIGHT * 0.5 - (double)pointer_y) /
		(double)SILK_TEST_TOUCH_VIEWPORT_HEIGHT;

	return (SilkVec3){
		(float)((double)camera->focus.x +
			(double)camera->right.x * normalized_x * height +
			(double)camera->up.x * normalized_y * height),
		(float)((double)camera->focus.y +
			(double)camera->right.y * normalized_x * height +
			(double)camera->up.y * normalized_y * height),
		(float)((double)camera->focus.z +
			(double)camera->right.z * normalized_x * height +
			(double)camera->up.z * normalized_y * height)
	};
}

static int silk_test_touch_anchor_preserved(
	SilkVec3 before,
	SilkVec3 after,
	const char *message)
{
	const float difference =
		fabsf(before.x - after.x) +
		fabsf(before.y - after.y) +
		fabsf(before.z - after.z);
	return silk_test_touch_check(difference < 2.0e-4f, message);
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
		fabsf(camera.zoom_factor - initial.zoom_factor) < 1.0e-5f &&
		!silk_test_touch_orientation_changed(&initial, &camera) &&
		(fabsf(camera.focus.x - initial.focus.x) +
		 fabsf(camera.focus.y - initial.focus.y) +
		 fabsf(camera.focus.z - initial.focus.z) > 1.0e-4f),
		"same-direction two-finger drag must pan without zoom or roll");
}

static int silk_test_touch_pinch_zoom_anchor(void)
{
	SilkCamera camera;
	SilkTouchGestureState state;
	SilkVec3 anchor_before;
	SilkVec3 anchor_after;
	const SilkTouchPointer first[] = {
		{1, 80.0f, 100.0f},
		{2, 180.0f, 100.0f}
	};
	const SilkTouchPointer pinch[] = {
		{1, 105.0f, 100.0f},
		{2, 155.0f, 100.0f}
	};
	const SilkTouchPointer wide_pinch[] = {
		{1, -370.0f, 100.0f},
		{2, 630.0f, 100.0f}
	};

	if (!silk_camera_initialize(&camera))
		return silk_test_touch_check(0, "camera initialization");
	anchor_before = silk_test_touch_world_anchor(&camera, 130.0f, 100.0f);
	silk_touch_gesture_init(&state);
	if (!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_DOWN, first, 1u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_POINTER_DOWN, first, 2u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_MOVE, pinch, 2u))
		return silk_test_touch_check(0, "pinch event dispatch");
	anchor_after = silk_test_touch_world_anchor(&camera, 130.0f, 100.0f);
	if (!silk_test_touch_check(
				fabsf(camera.zoom_factor - 0.5f) < 1.0e-4f,
				"pinch zoom must continue below the former minimum factor") ||
		!silk_test_touch_anchor_preserved(
			anchor_before, anchor_after,
			"pinch zoom-out must preserve the world anchor under the centroid"))
		return 0;

	anchor_before = silk_test_touch_world_anchor(&camera, 130.0f, 100.0f);
	if (!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_MOVE, wide_pinch, 2u))
		return silk_test_touch_check(0, "unbounded pinch-in event dispatch");
	anchor_after = silk_test_touch_world_anchor(&camera, 130.0f, 100.0f);
	return silk_test_touch_check(
			fabsf(camera.zoom_factor - 10.0f) < 1.0e-3f,
			"pinch zoom must continue above the former maximum factor") &&
		silk_test_touch_anchor_preserved(
			anchor_before, anchor_after,
			"pinch zoom-in must preserve the world anchor under the centroid");
}

static int silk_test_touch_roll_anchor(void)
{
	SilkCamera camera;
	SilkCamera initial;
	SilkTouchGestureState state;
	SilkVec3 anchor_before;
	SilkVec3 anchor_after;
	const SilkTouchPointer first[] = {
		{4, 100.0f, 110.0f},
		{8, 200.0f, 110.0f}
	};
	const SilkTouchPointer rotated[] = {
		{4, 114.64466f, 74.64466f},
		{8, 185.35534f, 145.35534f}
	};

	if (!silk_camera_initialize(&camera))
		return silk_test_touch_check(0, "camera initialization");
	initial = camera;
	anchor_before = silk_test_touch_world_anchor(&camera, 150.0f, 110.0f);
	silk_touch_gesture_init(&state);
	if (!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_DOWN, first, 1u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_POINTER_DOWN, first, 2u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_MOVE, rotated, 2u))
		return silk_test_touch_check(0, "roll event dispatch");
	anchor_after = silk_test_touch_world_anchor(&camera, 150.0f, 110.0f);
	return silk_test_touch_check(
			silk_test_touch_orientation_changed(&initial, &camera) &&
			fabsf(camera.zoom_factor - 1.0f) < 1.0e-5f,
			"two-finger line-angle change must roll without changing zoom") &&
		silk_test_touch_anchor_preserved(
			anchor_before, anchor_after,
			"roll must preserve the world anchor under the centroid");
}

static int silk_test_touch_combined_transform_and_pointer_order(void)
{
	SilkCamera camera;
	SilkCamera initial;
	SilkTouchGestureState state;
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
	SilkCamera initial;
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

static int silk_test_touch_camera_equal(const SilkCamera *left, const SilkCamera *right)
{
	return fabsf(left->focus.x - right->focus.x) < 1.0e-6f &&
		fabsf(left->focus.y - right->focus.y) < 1.0e-6f &&
		fabsf(left->focus.z - right->focus.z) < 1.0e-6f &&
		fabsf(left->orientation.x - right->orientation.x) < 1.0e-6f &&
		fabsf(left->orientation.y - right->orientation.y) < 1.0e-6f &&
		fabsf(left->orientation.z - right->orientation.z) < 1.0e-6f &&
		fabsf(left->orientation.w - right->orientation.w) < 1.0e-6f &&
		fabsf(left->zoom_factor - right->zoom_factor) < 1.0e-6f &&
		fabsf(left->distance - right->distance) < 1.0e-6f;
}

static int silk_test_touch_zoom_float_boundaries(void)
{
	SilkCamera camera;
	SilkCamera before;

	if (!silk_camera_initialize(&camera) ||
		!silk_camera_zoom_by_factor_at(
			&camera, FLT_TRUE_MIN, 200.0f, 150.0f,
			SILK_TEST_TOUCH_VIEWPORT_WIDTH, SILK_TEST_TOUCH_VIEWPORT_HEIGHT) ||
		camera.zoom_factor != FLT_TRUE_MIN)
		return silk_test_touch_check(0, "smallest positive float zoom factor is representable");

	before = camera;
	if (silk_camera_zoom_by_factor_at(
			&camera, 0.5f, 200.0f, 150.0f,
			SILK_TEST_TOUCH_VIEWPORT_WIDTH, SILK_TEST_TOUCH_VIEWPORT_HEIGHT) ||
		!silk_test_touch_camera_equal(&camera, &before))
		return silk_test_touch_check(0, "zoom underflow is rejected without partial camera update");

	if (!silk_camera_initialize(&camera) ||
		!silk_camera_zoom_by_factor_at(
			&camera, FLT_MAX, 200.0f, 150.0f,
			SILK_TEST_TOUCH_VIEWPORT_WIDTH, SILK_TEST_TOUCH_VIEWPORT_HEIGHT) ||
		camera.zoom_factor != FLT_MAX)
		return silk_test_touch_check(0, "largest finite float zoom factor can be stored");

	before = camera;
	if (silk_camera_zoom_by_factor_at(
			&camera, 2.0f, 200.0f, 150.0f,
			SILK_TEST_TOUCH_VIEWPORT_WIDTH, SILK_TEST_TOUCH_VIEWPORT_HEIGHT) ||
		!silk_test_touch_camera_equal(&camera, &before))
		return silk_test_touch_check(0, "zoom overflow is rejected without partial camera update");

	return 1;
}

static int silk_test_touch_surface_drag_camera_handoff(void)
{
	SilkCamera camera;
	SilkCamera initial;
	SilkTouchGestureState state;
	SilkTouchGestureState unchanged;
	SilkVec3 anchor_before;
	SilkVec3 anchor_after;
	const SilkTouchPointer first[] = {{31, 100.0f, 100.0f}};
	const SilkTouchPointer second[] = {
		{47, 200.0f, 100.0f}, {31, 100.0f, 100.0f}
	};
	const SilkTouchPointer moved_reordered[] = {
		{31, 75.0f, 100.0f}, {47, 225.0f, 100.0f}
	};

	if (!silk_camera_initialize(&camera))
		return silk_test_touch_check(0, "camera initialization");
	initial = camera;
	silk_touch_gesture_init(&state);
	if (!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_DOWN, first, 1u) ||
		!silk_touch_gesture_capture_until_up(&state))
		return silk_test_touch_check(0, "surface drag initially captures the first pointer");

	unchanged = state;
	if (!silk_test_touch_check(
			!silk_touch_gesture_take_over_surface_with_camera_pair(
				&state, second, 2u, 99) &&
			state.mode == unchanged.mode &&
			state.pointer_ids[0] == unchanged.pointer_ids[0] &&
			state.previous_x[0] == unchanged.previous_x[0],
			"handoff rejects a pair that does not contain the captured drag pointer atomically"))
		return 0;

	if (!silk_test_touch_check(
			silk_touch_gesture_take_over_surface_with_camera_pair(
				&state, second, 2u, 31) &&
			state.mode == SILK_TOUCH_GESTURE_MODE_TWO_POINTER &&
			state.pointer_ids[0] == 47 && state.pointer_ids[1] == 31,
			"explicit surface handoff captures both current pointer IDs without reordering assumptions"))
		return 0;

	anchor_before = silk_test_touch_world_anchor(&camera, 150.0f, 100.0f);
	if (!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_MOVE,
			moved_reordered, 2u))
		return silk_test_touch_check(0, "handed-off camera pinch event dispatch");
	anchor_after = silk_test_touch_world_anchor(&camera, 150.0f, 100.0f);
	if (!silk_test_touch_check(
			fabsf(camera.zoom_factor - 1.5f) < 1.0e-4f &&
			!silk_test_touch_camera_equal(&camera, &initial),
			"the handed-off pair now transforms the camera") ||
		!silk_test_touch_anchor_preserved(
			anchor_before, anchor_after,
			"the first camera pinch after handoff preserves its centroid anchor"))
		return 0;

	if (!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_POINTER_UP, second, 2u) ||
		state.mode != SILK_TOUCH_GESTURE_MODE_IGNORE_UNTIL_UP ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_MOVE, first, 1u) ||
		!silk_test_touch_check(
			fabsf(camera.zoom_factor - 1.5f) < 1.0e-4f,
			"camera handoff does not promote the remaining pointer after POINTER_UP") ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_UP, NULL, 0u) ||
		state.mode != SILK_TOUCH_GESTURE_MODE_IDLE)
		return silk_test_touch_check(0, "handed-off camera gesture releases only on final UP");

	return 1;
}

static int silk_test_touch_surface_owner_blocks_camera(void)
{
	SilkCamera camera;
	SilkCamera initial;
	SilkTouchGestureState state;
	const SilkTouchPointer first[] = {{31, 120.0f, 100.0f}};
	const SilkTouchPointer second[] = {
		{31, 120.0f, 100.0f}, {47, 220.0f, 100.0f}
	};
	const SilkTouchPointer moved[] = {
		{47, 270.0f, 165.0f}, {31, 150.0f, 80.0f}
	};
	const SilkTouchPointer remaining[] = {{31, 150.0f, 80.0f}};

	if (!silk_camera_initialize(&camera))
		return silk_test_touch_check(0, "camera initialization");
	initial = camera;
	silk_touch_gesture_init(&state);

	if (!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_DOWN, first, 1u) ||
		!silk_touch_gesture_capture_until_up(&state) ||
		state.mode != SILK_TOUCH_GESTURE_MODE_SURFACE_OWNED_UNTIL_UP)
		return silk_test_touch_check(0, "surface captures a started pointer stream");

	if (!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_POINTER_DOWN, second, 2u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_MOVE, moved, 2u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_POINTER_UP, second, 2u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_MOVE, remaining, 1u) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_UP, NULL, 0u))
		return silk_test_touch_check(0, "surface owner consumes all pointer transitions");

	if (!silk_test_touch_check(
			state.mode == SILK_TOUCH_GESTURE_MODE_IDLE &&
			silk_test_touch_camera_equal(&camera, &initial),
			"surface-owned movement and pointer promotion never change camera"))
		return 0;

	if (!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_DOWN, first, 1u) ||
		!silk_touch_gesture_capture_until_up(&state) ||
		!silk_test_touch_dispatch(
			&state, &camera, SILK_TOUCH_GESTURE_ACTION_CANCEL, NULL, 0u) ||
		state.mode != SILK_TOUCH_GESTURE_MODE_IDLE)
		return silk_test_touch_check(0, "surface owner releases on ACTION_CANCEL");

	return silk_test_touch_check(
		!silk_touch_gesture_capture_until_up(&state),
		"surface capture requires an active single-pointer stream");
}

int main(void)
{
	if (!silk_test_touch_single_finger_orbit() ||
		!silk_test_touch_two_finger_pan() ||
		!silk_test_touch_pinch_zoom_anchor() ||
		!silk_test_touch_roll_anchor() ||
		!silk_test_touch_combined_transform_and_pointer_order() ||
		!silk_test_touch_no_pointer_promotion() ||
		!silk_test_touch_zoom_float_boundaries() ||
		!silk_test_touch_surface_drag_camera_handoff() ||
		!silk_test_touch_surface_owner_blocks_camera())
		return 1;

	printf("Android touch gesture tests passed: single-pointer orbit, two-pointer pan/roll/unbounded zoom, drag-to-camera handoff, surface ownership, anchor preservation, pointer identity and cancellation\n");
	return 0;
}
