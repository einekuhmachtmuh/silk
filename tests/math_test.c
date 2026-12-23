#include "geometry.h"
#include "body_pose.h"
#include "silk_math.h"
#include "profile.h"
#include "skirt.h"
#include "scene.h"
#include "camera.h"
#include "renderer_pick.h"
#include "stocking.h"
#include "jobs.h"
#include "pointer_state.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

static unsigned int silk_test_assertion_count = 0u;

#define SILK_TEST_CHECK(condition) \
	do \
	{ \
		++silk_test_assertion_count; \
		if (!(condition)) \
		{ \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
			return 0; \
		} \
	} while (0)

static int silk_test_near(float actual, float expected, float tolerance)
{
	return isfinite(actual) && fabsf(actual - expected) <= tolerance;
}


static double silk_test_leg_collider_expected_radius(
	const SilkLegColliderRow *lower_row,
	const SilkLegColliderRow *upper_row,
	size_t angle_index,
	double row_fraction)
{
	return (double)lower_row->radial[angle_index] +
		((double)upper_row->radial[angle_index] -
			(double)lower_row->radial[angle_index]) * row_fraction;
}

static int silk_test_math_scalar_primitives(void)
{
	float result = -99.0f;

	SILK_TEST_CHECK(silk_math_clamp_float(2.0f, 0.0f, 1.0f, &result));
	SILK_TEST_CHECK(result == 1.0f);
	SILK_TEST_CHECK(silk_math_clamp_float(-2.0f, 0.0f, 1.0f, &result));
	SILK_TEST_CHECK(result == 0.0f);
	SILK_TEST_CHECK(silk_math_clamp_float(0.25f, 0.0f, 1.0f, &result));
	SILK_TEST_CHECK(result == 0.25f);
	SILK_TEST_CHECK(!silk_math_clamp_float(0.0f, 2.0f, 1.0f, &result));
	SILK_TEST_CHECK(silk_math_smoothstep(0.0f, 1.0f, -1.0f, &result));
	SILK_TEST_CHECK(result == 0.0f);
	SILK_TEST_CHECK(silk_math_smoothstep(0.0f, 1.0f, 0.5f, &result));
	SILK_TEST_CHECK(silk_test_near(result, 0.5f, 1.0e-7f));
	SILK_TEST_CHECK(silk_math_smoothstep(0.0f, 1.0f, 2.0f, &result));
	SILK_TEST_CHECK(result == 1.0f);
	SILK_TEST_CHECK(!silk_math_smoothstep(1.0f, 1.0f, 0.5f, &result));
	SILK_TEST_CHECK(silk_math_gaussian_weight(2.0f, 2.0f, 0.5f, &result));
	SILK_TEST_CHECK(result == 1.0f);
	SILK_TEST_CHECK(silk_math_gaussian_weight(2.5f, 2.0f, 0.5f, &result));
	SILK_TEST_CHECK(silk_test_near(result, (float)exp(-1.0), 1.0e-7f));
	SILK_TEST_CHECK(!silk_math_gaussian_weight(2.0f, 2.0f, 0.0f, &result));
	return 1;
}

static int silk_test_math_vector_primitives(void)
{
	SilkVec3 left = {1.0f, 0.0f, 0.0f};
	SilkVec3 up = {0.0f, 1.0f, 0.0f};
	SilkVec3 cross = silk_math_cross_vec3(left, up);
	SilkVec3 normalized;
	SilkVec3 zero = {0.0f, 0.0f, 0.0f};
	SilkVec3 non_finite = {NAN, 0.0f, 0.0f};
	SilkVec3 large = {3.0e38f, 3.0e38f, 0.0f};

	SILK_TEST_CHECK(cross.x == 0.0f && cross.y == 0.0f && cross.z == 1.0f);
	SILK_TEST_CHECK(silk_math_dot_vec3(left, up) == 0.0f);
	SILK_TEST_CHECK(silk_math_normalize_vec3(zero, &normalized));
	SILK_TEST_CHECK(normalized.x == 0.0f && normalized.y == 0.0f && normalized.z == 0.0f);
	SILK_TEST_CHECK(silk_math_normalize_vec3((SilkVec3){3.0f, 4.0f, 0.0f}, &normalized));
	SILK_TEST_CHECK(silk_test_near(normalized.x, 0.6f, 1.0e-7f));
	SILK_TEST_CHECK(silk_test_near(normalized.y, 0.8f, 1.0e-7f));
	SILK_TEST_CHECK(silk_math_normalize_vec3(large, &normalized));
	SILK_TEST_CHECK(silk_test_near(silk_math_dot_vec3(normalized, normalized), 1.0f, 2.0e-7f));
	SILK_TEST_CHECK(!silk_math_normalize_vec3(non_finite, &normalized));
	return 1;
}


static int silk_test_body_transform_math(void)
{
	const SilkBodyTransform transform = {0.37f, 0.23f};
	const SilkBodyTransform invalid_transform = {NAN, 0.0f};
	SilkVec3 local_point = {1.25f, -0.75f, 2.5f};
	SilkVec3 world_point;
	SilkVec3 roundtrip_point;
	SilkVec3 local_vector = {0.4f, 0.8f, -0.3f};
	SilkVec3 world_vector;
	SilkVec3 roundtrip_vector;
	SilkVec3 unchanged_point = {91.0f, 92.0f, 93.0f};
	SilkCamera camera = {0};
	float body_matrix[16];
	float view_projection[16];
	float composed_mvp[16];
	float invalid_matrix[16];
	float world_components[4];
	float actual_clip[4];
	float expected_clip[4];
	size_t row;
	size_t column;

	SILK_TEST_CHECK(silk_math_body_transform_point_to_world(
		&transform, local_point, &world_point));
	SILK_TEST_CHECK(silk_math_body_transform_point_to_local(
		&transform, world_point, &roundtrip_point));
	SILK_TEST_CHECK(silk_test_near(roundtrip_point.x, local_point.x, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(roundtrip_point.y, local_point.y, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(roundtrip_point.z, local_point.z, 2.0e-6f));

	SILK_TEST_CHECK(silk_math_body_transform_vector_to_world(
		&transform, local_vector, &world_vector));
	SILK_TEST_CHECK(silk_math_body_transform_vector_to_local(
		&transform, world_vector, &roundtrip_vector));
	SILK_TEST_CHECK(silk_test_near(roundtrip_vector.x, local_vector.x, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(roundtrip_vector.y, local_vector.y, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(roundtrip_vector.z, local_vector.z, 2.0e-6f));

	SILK_TEST_CHECK(silk_math_body_transform_build_matrix(&transform, body_matrix));
	SILK_TEST_CHECK(silk_test_near(body_matrix[0], cosf(transform.rotation_z_radians), 1.0e-7f));
	SILK_TEST_CHECK(silk_test_near(body_matrix[1], sinf(transform.rotation_z_radians), 1.0e-7f));
	SILK_TEST_CHECK(silk_test_near(body_matrix[4], -sinf(transform.rotation_z_radians), 1.0e-7f));
	SILK_TEST_CHECK(silk_test_near(body_matrix[5], cosf(transform.rotation_z_radians), 1.0e-7f));
	SILK_TEST_CHECK(body_matrix[12] == transform.translation_x && body_matrix[15] == 1.0f);

	SILK_TEST_CHECK(silk_camera_initialize(&camera));
	SILK_TEST_CHECK(silk_camera_build_orthographic_mvp(
		&camera, 1280.0f / 900.0f, 0.03f, 25.0f, view_projection));
	SILK_TEST_CHECK(silk_math_body_transform_compose_mvp(
		&transform, view_projection, composed_mvp));
	world_components[0] = world_point.x;
	world_components[1] = world_point.y;
	world_components[2] = world_point.z;
	world_components[3] = 1.0f;
	for (column = 0u; column < 4u; ++column)
	{
		actual_clip[column] =
			local_point.x * composed_mvp[column] +
			local_point.y * composed_mvp[4u + column] +
			local_point.z * composed_mvp[8u + column] +
			composed_mvp[12u + column];
		expected_clip[column] = 0.0f;
		for (row = 0u; row < 4u; ++row)
			expected_clip[column] += world_components[row] *
				view_projection[row * 4u + column];
		SILK_TEST_CHECK(silk_test_near(actual_clip[column], expected_clip[column], 2.0e-5f));
	}

	for (row = 0u; row < 16u; ++row)
		invalid_matrix[row] = 123.0f;
	SILK_TEST_CHECK(!silk_math_body_transform_point_to_world(
		&invalid_transform, local_point, &unchanged_point));
	SILK_TEST_CHECK(unchanged_point.x == 91.0f && unchanged_point.y == 92.0f &&
		unchanged_point.z == 93.0f);
	SILK_TEST_CHECK(!silk_math_body_transform_build_matrix(
		&invalid_transform, invalid_matrix));
	SILK_TEST_CHECK(invalid_matrix[0] == 123.0f && invalid_matrix[15] == 123.0f);
	return 1;
}



static int silk_test_body_transform_animation(void)
{
	static const double display_delta_samples[] = {
		1.0 / 120.0,
		1.0 / 60.0,
		1.0 / 30.0,
		0.055
	};
	SilkBodyTransform actual = {0.125f, -0.25f};
	SilkBodyTransform unchanged;
	double elapsed_animation_seconds = 0.0;
	size_t sample_index;

	/*
	 * animate() advances elapsed on the display clock, then combines the
	 * clamped pull/reflex angle with the default breathing term before render.
	 */
	for (sample_index = 0u; sample_index < 450u; ++sample_index)
	{
		const double phase = (double)sample_index;
		const double delta_seconds =
			display_delta_samples[sample_index % 4u];
		const double swing_offset_x =
			0.14 * sin(phase * 0.031) - 0.025 * cos(phase * 0.013);
		const double reflex_balance =
			0.82 * sin(phase * 0.017) + 0.11 * cos(phase * 0.009);
		double expected_rotation =
			-swing_offset_x * 0.54 + reflex_balance * 0.018;
		double expected_translation;

		elapsed_animation_seconds += delta_seconds;
		if (expected_rotation < -0.045)
			expected_rotation = -0.045;
		else if (expected_rotation > 0.045)
			expected_rotation = 0.045;
		expected_rotation +=
			sin(elapsed_animation_seconds * 0.77) * 0.0022;
		expected_translation = sin(expected_rotation) * 0.22;

		SILK_TEST_CHECK(silk_body_pose_evaluate_body_transform(
			swing_offset_x,
			reflex_balance,
			elapsed_animation_seconds,
			&actual));
		SILK_TEST_CHECK(silk_test_near(
			actual.rotation_z_radians,
			(float)expected_rotation,
			1.0e-7f));
		SILK_TEST_CHECK(silk_test_near(
			actual.translation_x,
			(float)expected_translation,
			1.0e-7f));
	}

	/* Both clamp limits are applied before the breathing contribution. */
	SILK_TEST_CHECK(silk_body_pose_evaluate_body_transform(
		-10.0, 10.0, 0.0, &actual));
	SILK_TEST_CHECK(actual.rotation_z_radians == 0.045f);
	SILK_TEST_CHECK(silk_test_near(
		actual.translation_x, (float)(sin(0.045) * 0.22), 1.0e-7f));
	SILK_TEST_CHECK(silk_body_pose_evaluate_body_transform(
		10.0, -10.0, 0.0, &actual));
	SILK_TEST_CHECK(actual.rotation_z_radians == -0.045f);
	SILK_TEST_CHECK(silk_test_near(
		actual.translation_x, (float)(sin(-0.045) * 0.22), 1.0e-7f));

	/* Invalid inputs must leave the caller's transform unchanged. */
	actual = (SilkBodyTransform){0.125f, -0.25f};
	unchanged = actual;
	SILK_TEST_CHECK(!silk_body_pose_evaluate_body_transform(
		NAN, 0.0, 0.0, &actual));
	SILK_TEST_CHECK(actual.rotation_z_radians == unchanged.rotation_z_radians &&
		actual.translation_x == unchanged.translation_x);
	SILK_TEST_CHECK(!silk_body_pose_evaluate_body_transform(
		0.0, INFINITY, 0.0, &actual));
	SILK_TEST_CHECK(actual.rotation_z_radians == unchanged.rotation_z_radians &&
		actual.translation_x == unchanged.translation_x);
	SILK_TEST_CHECK(!silk_body_pose_evaluate_body_transform(
		0.0, 0.0, -1.0, &actual));
	SILK_TEST_CHECK(actual.rotation_z_radians == unchanged.rotation_z_radians &&
		actual.translation_x == unchanged.translation_x);
	SILK_TEST_CHECK(!silk_body_pose_evaluate_body_transform(
		0.0, 0.0, NAN, &actual));
	SILK_TEST_CHECK(actual.rotation_z_radians == unchanged.rotation_z_radians &&
		actual.translation_x == unchanged.translation_x);
	SILK_TEST_CHECK(!silk_body_pose_evaluate_body_transform(
		0.0, 0.0, 0.0, NULL));
	return 1;
}


static int silk_test_camera_basis_and_free_rotation(void)
{
	SilkCamera camera = {0};
	SilkCamera original;
	SILK_TEST_CHECK(silk_camera_initialize(&camera));
	SILK_TEST_CHECK(silk_test_near(camera.focus.y, 2.36f, 1.0e-7f));
	SILK_TEST_CHECK(silk_test_near(camera.distance, 7.0f, 1.0e-7f));
	SILK_TEST_CHECK(silk_test_near(camera.overview_height, 3.96f, 1.0e-7f));
	SILK_TEST_CHECK(silk_test_near(camera.right.x, 1.0f, 1.0e-6f));
	SILK_TEST_CHECK(silk_test_near(camera.forward.y, -sinf(0.01f), 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(camera.forward.z, -cosf(0.01f), 2.0e-6f));
	SILK_TEST_CHECK(silk_camera_rotate(&camera, 0.7f, 2.0f));
	SILK_TEST_CHECK(silk_test_near(silk_math_dot_vec3(camera.right, camera.right), 1.0f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(silk_math_dot_vec3(camera.up, camera.up), 1.0f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(silk_math_dot_vec3(camera.forward, camera.forward), 1.0f, 2.0e-6f));
	SILK_TEST_CHECK(fabsf(silk_math_dot_vec3(camera.right, camera.up)) < 2.0e-6f);
	SILK_TEST_CHECK(fabsf(silk_math_dot_vec3(camera.right, camera.forward)) < 2.0e-6f);
	SILK_TEST_CHECK(fabsf(silk_math_dot_vec3(camera.up, camera.forward)) < 2.0e-6f);
	SILK_TEST_CHECK(camera.forward.z > 0.0f);
	original = camera;
	SILK_TEST_CHECK(!silk_camera_rotate(&camera, NAN, 0.0f));
	SILK_TEST_CHECK(camera.orientation.x == original.orientation.x &&
		camera.orientation.y == original.orientation.y &&
		camera.orientation.z == original.orientation.z &&
		camera.orientation.w == original.orientation.w);
	SILK_TEST_CHECK(camera.right.x == original.right.x &&
		camera.right.y == original.right.y &&
		camera.right.z == original.right.z);
	SILK_TEST_CHECK(silk_camera_initialize(&camera));
	SILK_TEST_CHECK(silk_camera_rotate(&camera, 6.28318530717958647692f * 12.0f + 0.4f, 0.0f));
	SILK_TEST_CHECK(silk_test_near(camera.forward.x, -sinf(0.4f) * cosf(0.01f), 2.0e-5f));
	SILK_TEST_CHECK(silk_test_near(camera.forward.z, -cosf(0.4f) * cosf(0.01f), 2.0e-5f));
	return 1;
}

static SilkVec3 silk_test_camera_screen_anchor(
	const SilkCamera *camera,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels)
{
	double height = (double)camera->overview_height / (double)camera->zoom_factor;
	double x = ((double)pointer_x_pixels - (double)viewport_width_pixels * 0.5) /
		(double)viewport_height_pixels * height;
	double y = ((double)viewport_height_pixels * 0.5 - (double)pointer_y_pixels) /
		(double)viewport_height_pixels * height;

	return (SilkVec3){
		(float)((double)camera->focus.x + (double)camera->right.x * x + (double)camera->up.x * y),
		(float)((double)camera->focus.y + (double)camera->right.y * x + (double)camera->up.y * y),
		(float)((double)camera->focus.z + (double)camera->right.z * x + (double)camera->up.z * y)
	};
}

static int silk_test_camera_zoom_anchor(void)
{
	SilkCamera camera = {0};
	SilkCamera before;
	SilkVec3 anchor_before;
	SilkVec3 anchor_after;
	float expected_zoom;
	unsigned int i;

	SILK_TEST_CHECK(silk_camera_initialize(&camera));
	SILK_TEST_CHECK(silk_test_near(camera.zoom_factor, 1.0f, 1.0e-7f));
	before = camera;
	anchor_before = silk_test_camera_screen_anchor(&camera, 1010.0f, 240.0f, 1280.0f, 900.0f);
	SILK_TEST_CHECK(silk_camera_zoom_at(&camera, 120.0f, 1010.0f, 240.0f, 1280.0f, 900.0f));
	expected_zoom = expf(120.0f * 0.0019f);
	SILK_TEST_CHECK(silk_test_near(camera.zoom_factor, expected_zoom, 2.0e-6f));
	anchor_after = silk_test_camera_screen_anchor(&camera, 1010.0f, 240.0f, 1280.0f, 900.0f);
	SILK_TEST_CHECK(silk_test_near(anchor_after.x, anchor_before.x, 3.0e-6f));
	SILK_TEST_CHECK(silk_test_near(anchor_after.y, anchor_before.y, 3.0e-6f));
	SILK_TEST_CHECK(silk_test_near(anchor_after.z, anchor_before.z, 3.0e-6f));
	SILK_TEST_CHECK(camera.distance == before.distance);
	SILK_TEST_CHECK(camera.orientation.x == before.orientation.x &&
		camera.orientation.y == before.orientation.y &&
		camera.orientation.z == before.orientation.z &&
		camera.orientation.w == before.orientation.w);
	SILK_TEST_CHECK(silk_camera_zoom_at(&camera, -120.0f, 1010.0f, 240.0f, 1280.0f, 900.0f));
	SILK_TEST_CHECK(silk_test_near(camera.zoom_factor, 1.0f, 2.0e-6f));
	for (i = 0u; i < 10u; ++i)
		SILK_TEST_CHECK(silk_camera_zoom_at(&camera, 500.0f, 640.0f, 450.0f, 1280.0f, 900.0f));
	SILK_TEST_CHECK(camera.zoom_factor == SILK_CAMERA_MAX_ZOOM_FACTOR);
	SILK_TEST_CHECK(silk_test_near(
		camera.overview_height / camera.zoom_factor, 3.96f / 8.0f, 1.0e-7f));
	for (i = 0u; i < 10u; ++i)
		SILK_TEST_CHECK(silk_camera_zoom_at(&camera, -500.0f, 640.0f, 450.0f, 1280.0f, 900.0f));
	SILK_TEST_CHECK(camera.zoom_factor == SILK_CAMERA_MIN_ZOOM_FACTOR);
	before = camera;
	SILK_TEST_CHECK(!silk_camera_zoom_at(&camera, NAN, 640.0f, 450.0f, 1280.0f, 900.0f));
	SILK_TEST_CHECK(!silk_camera_zoom_at(&camera, 120.0f, 640.0f, 450.0f, 0.0f, 900.0f));
	SILK_TEST_CHECK(camera.zoom_factor == before.zoom_factor);
	SILK_TEST_CHECK(camera.focus.x == before.focus.x &&
		camera.focus.y == before.focus.y &&
		camera.focus.z == before.focus.z);
	return 1;
}

static int silk_test_camera_basis_invariants(const SilkCamera *camera)
{
	double orientation_length_squared;
	SilkVec3 right_cross_up;

	SILK_TEST_CHECK(camera != NULL);
	orientation_length_squared =
		(double)camera->orientation.x * camera->orientation.x +
		(double)camera->orientation.y * camera->orientation.y +
		(double)camera->orientation.z * camera->orientation.z +
		(double)camera->orientation.w * camera->orientation.w;
	SILK_TEST_CHECK(fabs(orientation_length_squared - 1.0) < 5.0e-6);
	SILK_TEST_CHECK(silk_test_near(
		silk_math_dot_vec3(camera->right, camera->right), 1.0f, 6.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		silk_math_dot_vec3(camera->up, camera->up), 1.0f, 6.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		silk_math_dot_vec3(camera->forward, camera->forward), 1.0f, 6.0e-6f));
	SILK_TEST_CHECK(fabsf(silk_math_dot_vec3(camera->right, camera->up)) < 6.0e-6f);
	SILK_TEST_CHECK(fabsf(silk_math_dot_vec3(camera->right, camera->forward)) < 6.0e-6f);
	SILK_TEST_CHECK(fabsf(silk_math_dot_vec3(camera->up, camera->forward)) < 6.0e-6f);
	right_cross_up = silk_math_cross_vec3(camera->right, camera->up);
	SILK_TEST_CHECK(silk_test_near(
		silk_math_dot_vec3(right_cross_up, camera->forward), -1.0f, 1.0e-5f));
	return 1;
}

static int silk_test_camera_orbit_trajectory_step(
	SilkCamera *camera,
	float delta_x_pixels,
	float delta_y_pixels,
	float viewport_width_pixels)
{
	SilkCamera expected;
	double orbit_width;
	double expected_yaw;
	double expected_pitch;

	SILK_TEST_CHECK(camera != NULL);
	SILK_TEST_CHECK(isfinite((double)viewport_width_pixels));
	SILK_TEST_CHECK(viewport_width_pixels > 0.0f);
	orbit_width = fmax((double)viewport_width_pixels * 0.9, 340.0);
	expected_yaw =
		-(double)delta_x_pixels * 6.28318530717958647692 / orbit_width;
	expected_pitch = (double)delta_y_pixels * 0.0021;
	expected = *camera;

	SILK_TEST_CHECK(silk_camera_rotate(
		&expected, (float)expected_yaw, (float)expected_pitch));
	SILK_TEST_CHECK(silk_camera_rotate_by_pointer_delta(
		camera, delta_x_pixels, delta_y_pixels, viewport_width_pixels));
	SILK_TEST_CHECK(silk_test_near(
		camera->orientation.x, expected.orientation.x, 1.0e-7f));
	SILK_TEST_CHECK(silk_test_near(
		camera->orientation.y, expected.orientation.y, 1.0e-7f));
	SILK_TEST_CHECK(silk_test_near(
		camera->orientation.z, expected.orientation.z, 1.0e-7f));
	SILK_TEST_CHECK(silk_test_near(
		camera->orientation.w, expected.orientation.w, 1.0e-7f));
	SILK_TEST_CHECK(camera->focus.x == expected.focus.x &&
		camera->focus.y == expected.focus.y &&
		camera->focus.z == expected.focus.z);
	SILK_TEST_CHECK(camera->distance == expected.distance &&
		camera->overview_height == expected.overview_height &&
		camera->zoom_factor == expected.zoom_factor);
	SILK_TEST_CHECK(silk_test_camera_basis_invariants(camera));
	return 1;
}

static int silk_test_camera_zoom_trajectory_step(
	SilkCamera *camera,
	float wheel_delta,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels)
{
	SilkCamera before;
	SilkVec3 anchor_before;
	SilkVec3 anchor_after;
	double clamped_wheel_delta;
	double expected_zoom_factor;

	SILK_TEST_CHECK(camera != NULL);
	before = *camera;
	anchor_before = silk_test_camera_screen_anchor(
		&before, pointer_x_pixels, pointer_y_pixels,
		viewport_width_pixels, viewport_height_pixels);
	clamped_wheel_delta = fmax(-500.0, fmin(500.0, (double)wheel_delta));
	expected_zoom_factor =
		(double)before.zoom_factor * exp(clamped_wheel_delta * 0.0019);
	if (expected_zoom_factor < (double)SILK_CAMERA_MIN_ZOOM_FACTOR)
		expected_zoom_factor = (double)SILK_CAMERA_MIN_ZOOM_FACTOR;
	else if (expected_zoom_factor > (double)SILK_CAMERA_MAX_ZOOM_FACTOR)
		expected_zoom_factor = (double)SILK_CAMERA_MAX_ZOOM_FACTOR;

	SILK_TEST_CHECK(silk_camera_zoom_at(
		camera, wheel_delta, pointer_x_pixels, pointer_y_pixels,
		viewport_width_pixels, viewport_height_pixels));
	anchor_after = silk_test_camera_screen_anchor(
		camera, pointer_x_pixels, pointer_y_pixels,
		viewport_width_pixels, viewport_height_pixels);
	SILK_TEST_CHECK(silk_test_near(
		anchor_after.x, anchor_before.x, 6.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		anchor_after.y, anchor_before.y, 6.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		anchor_after.z, anchor_before.z, 6.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		camera->zoom_factor, (float)expected_zoom_factor, 4.0e-6f));
	SILK_TEST_CHECK(camera->distance == before.distance);
	SILK_TEST_CHECK(camera->overview_height == before.overview_height);
	SILK_TEST_CHECK(camera->orientation.x == before.orientation.x &&
		camera->orientation.y == before.orientation.y &&
		camera->orientation.z == before.orientation.z &&
		camera->orientation.w == before.orientation.w);
	SILK_TEST_CHECK(silk_test_camera_basis_invariants(camera));
	return 1;
}

static int silk_test_camera_pan_trajectory_step(
	SilkCamera *camera,
	float delta_x_pixels,
	float delta_y_pixels,
	float viewport_height_pixels)
{
	SilkCamera before;
	SilkVec3 expected_focus;
	double world_scale;

	SILK_TEST_CHECK(camera != NULL);
	before = *camera;
	world_scale =
		((double)before.overview_height / (double)before.zoom_factor) /
		(double)viewport_height_pixels;
	expected_focus.x = (float)(
		(double)before.focus.x -
		(double)delta_x_pixels * world_scale * (double)before.right.x +
		(double)delta_y_pixels * world_scale * (double)before.up.x);
	expected_focus.y = (float)(
		(double)before.focus.y -
		(double)delta_x_pixels * world_scale * (double)before.right.y +
		(double)delta_y_pixels * world_scale * (double)before.up.y);
	expected_focus.z = (float)(
		(double)before.focus.z -
		(double)delta_x_pixels * world_scale * (double)before.right.z +
		(double)delta_y_pixels * world_scale * (double)before.up.z);

	SILK_TEST_CHECK(silk_camera_pan(
		camera, delta_x_pixels, delta_y_pixels, viewport_height_pixels));
	SILK_TEST_CHECK(silk_test_near(camera->focus.x, expected_focus.x, 5.0e-6f));
	SILK_TEST_CHECK(silk_test_near(camera->focus.y, expected_focus.y, 5.0e-6f));
	SILK_TEST_CHECK(silk_test_near(camera->focus.z, expected_focus.z, 5.0e-6f));
	SILK_TEST_CHECK(camera->zoom_factor == before.zoom_factor);
	SILK_TEST_CHECK(camera->distance == before.distance);
	SILK_TEST_CHECK(camera->overview_height == before.overview_height);
	SILK_TEST_CHECK(camera->orientation.x == before.orientation.x &&
		camera->orientation.y == before.orientation.y &&
		camera->orientation.z == before.orientation.z &&
		camera->orientation.w == before.orientation.w);
	SILK_TEST_CHECK(silk_test_camera_basis_invariants(camera));
	return 1;
}

static int silk_test_camera_input_trajectory(void)
{
	SilkCamera camera = {0};
	float mvp[16];
	double clip_x;
	double clip_y;
	double clip_z;
	double clip_w;
	unsigned int step;

	SILK_TEST_CHECK(silk_camera_initialize(&camera));
	SILK_TEST_CHECK(silk_test_camera_basis_invariants(&camera));
	SILK_TEST_CHECK(silk_test_camera_orbit_trajectory_step(
		&camera, 12.0f, -4.0f, 320.0f));
	SILK_TEST_CHECK(silk_test_camera_orbit_trajectory_step(
		&camera, -180.0f, 72.0f, 1920.0f));
	SILK_TEST_CHECK(silk_test_camera_orbit_trajectory_step(
		&camera, 45.0f, 18.0f, 1024.0f));
	SILK_TEST_CHECK(silk_test_camera_zoom_trajectory_step(
		&camera, 180.0f, 1480.0f, 263.0f, 1920.0f, 1080.0f));
	SILK_TEST_CHECK(silk_test_camera_pan_trajectory_step(
		&camera, 57.0f, -36.0f, 1080.0f));

	SILK_TEST_CHECK(silk_test_camera_orbit_trajectory_step(
		&camera, -64.0f, -28.0f, 800.0f));
	SILK_TEST_CHECK(silk_test_camera_basis_invariants(&camera));
	SILK_TEST_CHECK(silk_test_camera_zoom_trajectory_step(
		&camera, -180.0f, 165.0f, 620.0f, 1024.0f, 768.0f));
	SILK_TEST_CHECK(silk_test_camera_pan_trajectory_step(
		&camera, -44.0f, 67.0f, 768.0f));

	SILK_TEST_CHECK(silk_test_camera_orbit_trajectory_step(
		&camera, 145.0f, 93.0f, 2560.0f));
	SILK_TEST_CHECK(silk_test_camera_basis_invariants(&camera));
	for (step = 0u; step < 3u; ++step)
		SILK_TEST_CHECK(silk_test_camera_zoom_trajectory_step(
			&camera, 500.0f, 1510.0f, 890.0f, 2560.0f, 1440.0f));
	SILK_TEST_CHECK(camera.zoom_factor == SILK_CAMERA_MAX_ZOOM_FACTOR);
	for (step = 0u; step < 3u; ++step)
		SILK_TEST_CHECK(silk_test_camera_zoom_trajectory_step(
			&camera, -500.0f, 790.0f, 410.0f, 2560.0f, 1440.0f));
	SILK_TEST_CHECK(camera.zoom_factor == SILK_CAMERA_MIN_ZOOM_FACTOR);
	SILK_TEST_CHECK(silk_test_camera_pan_trajectory_step(
		&camera, 19.0f, -23.0f, 1440.0f));

	SILK_TEST_CHECK(silk_test_camera_orbit_trajectory_step(
		&camera, -310.0f, -155.0f, 3440.0f));
	SILK_TEST_CHECK(silk_test_camera_basis_invariants(&camera));
	SILK_TEST_CHECK(camera.distance == 7.0f);
	SILK_TEST_CHECK(camera.overview_height == 3.96f);
	{
		SilkCamera before_invalid_orbit = camera;
		SILK_TEST_CHECK(!silk_camera_rotate_by_pointer_delta(
			&camera, NAN, 0.0f, 1280.0f));
		SILK_TEST_CHECK(!silk_camera_rotate_by_pointer_delta(
			&camera, 0.0f, INFINITY, 1280.0f));
		SILK_TEST_CHECK(!silk_camera_rotate_by_pointer_delta(
			&camera, 0.0f, 0.0f, 0.0f));
		SILK_TEST_CHECK(camera.orientation.x == before_invalid_orbit.orientation.x &&
			camera.orientation.y == before_invalid_orbit.orientation.y &&
			camera.orientation.z == before_invalid_orbit.orientation.z &&
			camera.orientation.w == before_invalid_orbit.orientation.w);
	}
	SILK_TEST_CHECK(silk_camera_build_orthographic_mvp(
		&camera, 2560.0f / 1440.0f, 0.03f, 25.0f, mvp));

	clip_x =
		(double)camera.focus.x * mvp[0] +
		(double)camera.focus.y * mvp[4] +
		(double)camera.focus.z * mvp[8] + mvp[12];
	clip_y =
		(double)camera.focus.x * mvp[1] +
		(double)camera.focus.y * mvp[5] +
		(double)camera.focus.z * mvp[9] + mvp[13];
	clip_z =
		(double)camera.focus.x * mvp[2] +
		(double)camera.focus.y * mvp[6] +
		(double)camera.focus.z * mvp[10] + mvp[14];
	clip_w =
		(double)camera.focus.x * mvp[3] +
		(double)camera.focus.y * mvp[7] +
		(double)camera.focus.z * mvp[11] + mvp[15];
	SILK_TEST_CHECK(fabs(clip_x) < 2.0e-5);
	SILK_TEST_CHECK(fabs(clip_y) < 2.0e-5);
	SILK_TEST_CHECK(clip_z > 0.0 && clip_z < 1.0);
	SILK_TEST_CHECK(fabs(clip_w - 1.0) < 2.0e-6);
	return 1;
}


static int silk_test_pointer_state_transitions(void)
{
	SilkLeftButtonState left_state = SILK_LEFT_BUTTON_STATE_NONE;
	SilkCameraGesture camera_gesture = SILK_CAMERA_GESTURE_NONE;

	SILK_TEST_CHECK(!silk_pointer_state_can_begin(NULL, &camera_gesture, 0));
	SILK_TEST_CHECK(!silk_pointer_state_can_begin(&left_state, NULL, 0));
	SILK_TEST_CHECK(silk_pointer_state_can_begin(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(!silk_pointer_state_can_begin(
		&left_state, &camera_gesture, 1));
	SILK_TEST_CHECK(!silk_pointer_state_begin_orbit(
		&left_state, &camera_gesture));
	SILK_TEST_CHECK(silk_pointer_state_begin_left(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(left_state == SILK_LEFT_BUTTON_STATE_CONSUMED);
	SILK_TEST_CHECK(silk_pointer_state_move_action(
		&left_state, &camera_gesture, 0, 0) == SILK_POINTER_MOVE_CONSUMED);
	SILK_TEST_CHECK(!silk_pointer_state_begin_left(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(!silk_pointer_state_begin_pan(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(silk_pointer_state_begin_orbit(
		&left_state, &camera_gesture));
	SILK_TEST_CHECK(left_state == SILK_LEFT_BUTTON_STATE_CAMERA_ORBIT);
	SILK_TEST_CHECK(camera_gesture == SILK_CAMERA_GESTURE_ROTATE);
	SILK_TEST_CHECK(silk_pointer_state_move_action(
		&left_state, &camera_gesture, 0, 0) == SILK_POINTER_MOVE_CAMERA_GESTURE);
	silk_pointer_state_end_right(&left_state, &camera_gesture);
	SILK_TEST_CHECK(left_state == SILK_LEFT_BUTTON_STATE_CAMERA_ORBIT);
	SILK_TEST_CHECK(camera_gesture == SILK_CAMERA_GESTURE_ROTATE);
	SILK_TEST_CHECK(!silk_pointer_state_can_begin(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(!silk_pointer_state_begin_stocking_drag(
		&left_state, &camera_gesture));
	silk_pointer_state_end_left(&left_state, &camera_gesture);
	SILK_TEST_CHECK(left_state == SILK_LEFT_BUTTON_STATE_NONE);
	SILK_TEST_CHECK(camera_gesture == SILK_CAMERA_GESTURE_NONE);

	SILK_TEST_CHECK(silk_pointer_state_begin_left(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(silk_pointer_state_move_action(
		&left_state, &camera_gesture, 0, 0) == SILK_POINTER_MOVE_CONSUMED);
	silk_pointer_state_end_left(&left_state, &camera_gesture);
	SILK_TEST_CHECK(left_state == SILK_LEFT_BUTTON_STATE_NONE);
	SILK_TEST_CHECK(camera_gesture == SILK_CAMERA_GESTURE_NONE);

	SILK_TEST_CHECK(silk_pointer_state_begin_left(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(silk_pointer_state_begin_skirt_drag(
		&left_state, &camera_gesture));
	SILK_TEST_CHECK(left_state == SILK_LEFT_BUTTON_STATE_SKIRT_DRAG);
	SILK_TEST_CHECK(silk_pointer_state_move_action(
		&left_state, &camera_gesture, 0, 1) == SILK_POINTER_MOVE_SKIRT_DRAG);
	SILK_TEST_CHECK(!silk_pointer_state_begin_pan(
		&left_state, &camera_gesture, 0));
	silk_pointer_state_end_left(&left_state, &camera_gesture);
	SILK_TEST_CHECK(left_state == SILK_LEFT_BUTTON_STATE_NONE);
	SILK_TEST_CHECK(silk_pointer_state_can_begin(
		&left_state, &camera_gesture, 0));

	SILK_TEST_CHECK(silk_pointer_state_begin_left(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(silk_pointer_state_begin_stocking_drag(
		&left_state, &camera_gesture));
	SILK_TEST_CHECK(left_state == SILK_LEFT_BUTTON_STATE_STOCKING_DRAG);
	SILK_TEST_CHECK(silk_pointer_state_move_action(
		&left_state, &camera_gesture, 1, 0) == SILK_POINTER_MOVE_STOCKING_DRAG);
	SILK_TEST_CHECK(silk_pointer_state_move_action(
		&left_state, &camera_gesture, 0, 0) == SILK_POINTER_MOVE_NONE);
	SILK_TEST_CHECK(left_state == SILK_LEFT_BUTTON_STATE_STOCKING_DRAG);
	SILK_TEST_CHECK(!silk_pointer_state_begin_pan(
		&left_state, &camera_gesture, 0));
	silk_pointer_state_end_left(&left_state, &camera_gesture);
	SILK_TEST_CHECK(left_state == SILK_LEFT_BUTTON_STATE_NONE);
	SILK_TEST_CHECK(silk_pointer_state_can_begin(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(!silk_pointer_state_can_begin(
		&left_state, &camera_gesture, 1));

	SILK_TEST_CHECK(silk_pointer_state_begin_pan(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(camera_gesture == SILK_CAMERA_GESTURE_PAN);
	SILK_TEST_CHECK(silk_pointer_state_move_action(
		&left_state, &camera_gesture, 0, 0) == SILK_POINTER_MOVE_CAMERA_GESTURE);
	SILK_TEST_CHECK(!silk_pointer_state_begin_left(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(!silk_pointer_state_can_begin(
		&left_state, &camera_gesture, 0));
	silk_pointer_state_end_left(&left_state, &camera_gesture);
	SILK_TEST_CHECK(left_state == SILK_LEFT_BUTTON_STATE_NONE);
	SILK_TEST_CHECK(camera_gesture == SILK_CAMERA_GESTURE_PAN);
	silk_pointer_state_end_right(&left_state, &camera_gesture);
	SILK_TEST_CHECK(camera_gesture == SILK_CAMERA_GESTURE_NONE);
	SILK_TEST_CHECK(silk_pointer_state_can_begin(
		&left_state, &camera_gesture, 0));

	SILK_TEST_CHECK(silk_pointer_state_begin_pan(
		&left_state, &camera_gesture, 0));
	silk_pointer_state_end_camera_gesture(&left_state, &camera_gesture);
	SILK_TEST_CHECK(left_state == SILK_LEFT_BUTTON_STATE_NONE);
	SILK_TEST_CHECK(camera_gesture == SILK_CAMERA_GESTURE_NONE);

	SILK_TEST_CHECK(silk_pointer_state_begin_left(
		&left_state, &camera_gesture, 0));
	camera_gesture = SILK_CAMERA_GESTURE_PAN;
	silk_pointer_state_cancel(&left_state, &camera_gesture);
	SILK_TEST_CHECK(left_state == SILK_LEFT_BUTTON_STATE_NONE);
	SILK_TEST_CHECK(camera_gesture == SILK_CAMERA_GESTURE_NONE);
	SILK_TEST_CHECK(silk_pointer_state_move_action(
		&left_state, &camera_gesture, 1, 0) == SILK_POINTER_MOVE_NONE);
	return 1;
}

static int silk_test_pointer_state_resize_cancellation(void)
{
	SilkLeftButtonState left_state = SILK_LEFT_BUTTON_STATE_NONE;
	SilkCameraGesture camera_gesture = SILK_CAMERA_GESTURE_NONE;

	SILK_TEST_CHECK(!silk_pointer_state_has_active_owner(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(!silk_pointer_state_has_active_owner(NULL, NULL, 0));
	SILK_TEST_CHECK(silk_pointer_state_has_active_owner(NULL, NULL, 1));

	/* A viewport resize must terminate an active left-button orbit. */
	SILK_TEST_CHECK(silk_pointer_state_begin_left(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(silk_pointer_state_begin_orbit(
		&left_state, &camera_gesture));
	SILK_TEST_CHECK(silk_pointer_state_move_action(
		&left_state, &camera_gesture, 0, 0) == SILK_POINTER_MOVE_CAMERA_GESTURE);
	SILK_TEST_CHECK(silk_pointer_state_has_active_owner(
		&left_state, &camera_gesture, 0));
	silk_pointer_state_cancel(&left_state, &camera_gesture);
	SILK_TEST_CHECK(left_state == SILK_LEFT_BUTTON_STATE_NONE);
	SILK_TEST_CHECK(camera_gesture == SILK_CAMERA_GESTURE_NONE);
	SILK_TEST_CHECK(silk_pointer_state_move_action(
		&left_state, &camera_gesture, 1, 0) == SILK_POINTER_MOVE_NONE);
	SILK_TEST_CHECK(!silk_pointer_state_has_active_owner(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(silk_pointer_state_can_begin(
		&left_state, &camera_gesture, 0));

	/* The same state reset applies to a held hosiery-drag owner. */
	SILK_TEST_CHECK(silk_pointer_state_begin_left(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(silk_pointer_state_begin_stocking_drag(
		&left_state, &camera_gesture));
	SILK_TEST_CHECK(silk_pointer_state_move_action(
		&left_state, &camera_gesture, 1, 0) == SILK_POINTER_MOVE_STOCKING_DRAG);
	SILK_TEST_CHECK(silk_pointer_state_has_active_owner(
		&left_state, &camera_gesture, 0));
	silk_pointer_state_cancel(&left_state, &camera_gesture);
	SILK_TEST_CHECK(left_state == SILK_LEFT_BUTTON_STATE_NONE);
	SILK_TEST_CHECK(camera_gesture == SILK_CAMERA_GESTURE_NONE);
	SILK_TEST_CHECK(silk_pointer_state_move_action(
		&left_state, &camera_gesture, 1, 0) == SILK_POINTER_MOVE_NONE);
	SILK_TEST_CHECK(!silk_pointer_state_has_active_owner(
		&left_state, &camera_gesture, 0));

	/* Resize also ends right-button PAN without leaving a gesture owner. */
	SILK_TEST_CHECK(silk_pointer_state_begin_pan(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(camera_gesture == SILK_CAMERA_GESTURE_PAN);
	SILK_TEST_CHECK(silk_pointer_state_has_active_owner(
		&left_state, &camera_gesture, 0));
	silk_pointer_state_cancel(&left_state, &camera_gesture);
	SILK_TEST_CHECK(left_state == SILK_LEFT_BUTTON_STATE_NONE);
	SILK_TEST_CHECK(camera_gesture == SILK_CAMERA_GESTURE_NONE);
	SILK_TEST_CHECK(!silk_pointer_state_has_active_owner(
		&left_state, &camera_gesture, 0));
	SILK_TEST_CHECK(silk_pointer_state_can_begin(
		&left_state, &camera_gesture, 0));
	return 1;
}

static int silk_test_renderer_pick_region_classification(void)
{
	SilkRendererPick pick = {0};
	static const SilkRendererPickSurface skirt_surfaces[] =
	{
		SILK_RENDERER_PICK_SURFACE_SKIRT,
		SILK_RENDERER_PICK_SURFACE_WAISTBAND,
		SILK_RENDERER_PICK_SURFACE_HEM_FACING
	};
	static const SilkRendererPickSurface other_surfaces[] =
	{
		SILK_RENDERER_PICK_SURFACE_TORSO_YOKE,
		SILK_RENDERER_PICK_SURFACE_TORSO_ABDOMEN,
		SILK_RENDERER_PICK_SURFACE_LEG_SKIN_LEFT,
		SILK_RENDERER_PICK_SURFACE_LEG_SKIN_RIGHT,
		SILK_RENDERER_PICK_SURFACE_PELVIC_SADDLE,
		SILK_RENDERER_PICK_SURFACE_BRIEFS
	};
	size_t surface_index;

	SILK_TEST_CHECK(silk_renderer_pick_classify_region(NULL) ==
		SILK_RENDERER_PICK_REGION_INVALID);

	pick.disposition = SILK_RENDERER_PICK_DISPOSITION_NONE;
	pick.surface = SILK_RENDERER_PICK_SURFACE_NONE;
	SILK_TEST_CHECK(silk_renderer_pick_classify_region(&pick) ==
		SILK_RENDERER_PICK_REGION_BACKGROUND);

	pick.disposition = SILK_RENDERER_PICK_DISPOSITION_STOCKING;
	pick.surface = SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT;
	SILK_TEST_CHECK(silk_renderer_pick_classify_region(&pick) ==
		SILK_RENDERER_PICK_REGION_STOCKING);
	pick.surface = SILK_RENDERER_PICK_SURFACE_STOCKING_RIGHT;
	SILK_TEST_CHECK(silk_renderer_pick_classify_region(&pick) ==
		SILK_RENDERER_PICK_REGION_STOCKING);

	pick.disposition = SILK_RENDERER_PICK_DISPOSITION_BLOCKED;
	for (surface_index = 0u;
		surface_index < sizeof(skirt_surfaces) / sizeof(skirt_surfaces[0]);
		++surface_index)
	{
		pick.surface = skirt_surfaces[surface_index];
		SILK_TEST_CHECK(silk_renderer_pick_classify_region(&pick) ==
			SILK_RENDERER_PICK_REGION_SKIRT);
	}
	for (surface_index = 0u;
		surface_index < sizeof(other_surfaces) / sizeof(other_surfaces[0]);
		++surface_index)
	{
		pick.surface = other_surfaces[surface_index];
		SILK_TEST_CHECK(silk_renderer_pick_classify_region(&pick) ==
			SILK_RENDERER_PICK_REGION_OTHER);
	}

	pick.disposition = SILK_RENDERER_PICK_DISPOSITION_NONE;
	pick.surface = SILK_RENDERER_PICK_SURFACE_BRIEFS;
	SILK_TEST_CHECK(silk_renderer_pick_classify_region(&pick) ==
		SILK_RENDERER_PICK_REGION_INVALID);
	pick.disposition = SILK_RENDERER_PICK_DISPOSITION_STOCKING;
	pick.surface = SILK_RENDERER_PICK_SURFACE_SKIRT;
	SILK_TEST_CHECK(silk_renderer_pick_classify_region(&pick) ==
		SILK_RENDERER_PICK_REGION_INVALID);
	pick.disposition = SILK_RENDERER_PICK_DISPOSITION_BLOCKED;
	pick.surface = SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT;
	SILK_TEST_CHECK(silk_renderer_pick_classify_region(&pick) ==
		SILK_RENDERER_PICK_REGION_INVALID);
	pick.surface = (SilkRendererPickSurface)999;
	SILK_TEST_CHECK(silk_renderer_pick_classify_region(&pick) ==
		SILK_RENDERER_PICK_REGION_INVALID);
	return 1;
}


static int silk_test_renderer_pick_nearest_surface(void)
{
	SilkSceneGeometry scene = {0};
	SilkCamera camera = {0};
	SilkRendererPick pick = {0};
	const SilkBodyTransform identity_body_transform = {0.0f, 0.0f};
	const SilkBodyTransform translated_body_transform = {0.045f, 0.0099f};
	SilkVec3 world_hit;
	SilkVec3 blocker_positions[3] =
	{
		{-2.0f, 0.0f, 6.0f},
		{2.0f, 0.0f, 6.0f},
		{0.0f, 5.0f, 6.0f}
	};
	SilkVec3 stocking_rest_positions[3] =
	{
		{-2.0f, 0.0f, 6.5f},
		{2.0f, 0.0f, 6.5f},
		{0.0f, 5.0f, 6.5f}
	};
	SilkVec3 stocking_positions[3] =
	{
		{-2.0f, 0.0f, 5.0f},
		{2.0f, 0.0f, 5.0f},
		{0.0f, 5.0f, 5.0f}
	};
	SilkVec3 stocking_rest_normals[3] =
	{
		{0.0f, 0.0f, -1.0f},
		{0.0f, 0.0f, -1.0f},
		{0.0f, 0.0f, -1.0f}
	};
	SilkVec3 normals[3] =
	{
		{0.0f, 0.0f, 1.0f},
		{0.0f, 0.0f, 1.0f},
		{0.0f, 0.0f, 1.0f}
	};
	float blocker_uvs[6] = {0.0f, 0.0f, 1.0f, 0.0f, 0.5f, 1.0f};
	float stocking_uvs[6] = {0.0f, 0.0f, 1.0f, 0.0f, 0.5f, 1.0f};
	uint32_t indices[3] = {0u, 1u, 2u};
	unsigned int i;

	SILK_TEST_CHECK(silk_camera_initialize(&camera));
	scene.initialized = 1;

	scene.briefs.positions = blocker_positions;
	scene.briefs.normals = normals;
	scene.briefs.uvs = blocker_uvs;
	scene.briefs.indices = indices;
	scene.briefs.vertex_count = 3u;
	scene.briefs.index_count = 3u;
	scene.briefs.side = 0;

	scene.stockings[0].rest_positions = stocking_rest_positions;
	scene.stockings[0].rest_normals = stocking_rest_normals;
	scene.stockings[0].positions = stocking_positions;
	scene.stockings[0].normals = normals;
	scene.stockings[0].uvs = stocking_uvs;
	scene.stockings[0].indices = indices;
	scene.stockings[0].vertex_count = 3u;
	scene.stockings[0].index_count = 3u;
	scene.stockings[0].side = -1;

	/* A nearer briefs triangle must block the stocking behind it. */
	SILK_TEST_CHECK(silk_renderer_pick_surface(
		&scene, &camera, &identity_body_transform, 640.0f, 450.0f, 1280.0f, 900.0f, &pick));
	SILK_TEST_CHECK(pick.disposition == SILK_RENDERER_PICK_DISPOSITION_BLOCKED);
	SILK_TEST_CHECK(pick.surface == SILK_RENDERER_PICK_SURFACE_BRIEFS);
	SILK_TEST_CHECK(silk_renderer_pick_classify_region(&pick) == SILK_RENDERER_PICK_REGION_OTHER);
	/* A world-space ray must be inverted before intersection with body-local meshes. */
	SILK_TEST_CHECK(silk_renderer_pick_surface(
		&scene, &camera, &translated_body_transform,
		640.0f, 450.0f, 1280.0f, 900.0f, &pick));
	SILK_TEST_CHECK(pick.surface == SILK_RENDERER_PICK_SURFACE_BRIEFS);
	SILK_TEST_CHECK(silk_math_body_transform_point_to_world(
		&translated_body_transform, pick.position, &world_hit));
	SILK_TEST_CHECK(silk_test_near(world_hit.x, 0.0f, 2.0e-5f));
	SILK_TEST_CHECK(pick.triangle_index == 0u);
	SILK_TEST_CHECK(pick.vertex_indices[0] == 0u &&
		pick.vertex_indices[1] == 1u && pick.vertex_indices[2] == 2u);
	SILK_TEST_CHECK(silk_test_near(
		pick.barycentric[0] + pick.barycentric[1] + pick.barycentric[2],
		1.0f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(pick.uv[0],
		pick.barycentric[1] + 0.5f * pick.barycentric[2], 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(pick.normal.z, 1.0f, 2.0e-6f));
	SILK_TEST_CHECK(pick.ray_distance > 0.9f && pick.ray_distance < 1.1f);

	/* Move the blocker behind the stocking: actual ray distance wins over scan order. */
	for (i = 0u; i < 3u; ++i)
		blocker_positions[i].z = 4.0f;
	SILK_TEST_CHECK(silk_renderer_pick_surface(
		&scene, &camera, &identity_body_transform, 640.0f, 450.0f, 1280.0f, 900.0f, &pick));
	SILK_TEST_CHECK(pick.disposition == SILK_RENDERER_PICK_DISPOSITION_STOCKING);
	SILK_TEST_CHECK(pick.surface == SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT);
	SILK_TEST_CHECK(silk_renderer_pick_classify_region(&pick) == SILK_RENDERER_PICK_REGION_STOCKING);
	SILK_TEST_CHECK(pick.ray_distance > 1.9f && pick.ray_distance < 2.1f);
	SILK_TEST_CHECK(pick.normal.z > 0.99f);

	/* Degenerate interpolated vertex normals fall back to the hit face normal. */
	normals[0] = (SilkVec3){0.0f, 0.0f, 0.0f};
	normals[1] = (SilkVec3){0.0f, 0.0f, 0.0f};
	normals[2] = (SilkVec3){0.0f, 0.0f, 0.0f};
	SILK_TEST_CHECK(silk_renderer_pick_surface(
		&scene, &camera, &identity_body_transform, 640.0f, 450.0f, 1280.0f, 900.0f, &pick));
	SILK_TEST_CHECK(pick.disposition == SILK_RENDERER_PICK_DISPOSITION_STOCKING);
	SILK_TEST_CHECK(isfinite(pick.normal.x) && isfinite(pick.normal.y) &&
		isfinite(pick.normal.z));
	SILK_TEST_CHECK(silk_test_near(fabsf(pick.normal.z), 1.0f, 2.0e-6f));
	normals[0] = (SilkVec3){0.0f, 0.0f, 1.0f};
	normals[1] = (SilkVec3){0.0f, 0.0f, 1.0f};
	normals[2] = (SilkVec3){0.0f, 0.0f, 1.0f};

	/* At a coincident surface tie, conservatively prefer the blocker. */
	for (i = 0u; i < 3u; ++i)
		blocker_positions[i].z = 5.0f;
	SILK_TEST_CHECK(silk_renderer_pick_surface(
		&scene, &camera, &identity_body_transform, 640.0f, 450.0f, 1280.0f, 900.0f, &pick));
	SILK_TEST_CHECK(pick.disposition == SILK_RENDERER_PICK_DISPOSITION_BLOCKED);
	SILK_TEST_CHECK(pick.surface == SILK_RENDERER_PICK_SURFACE_BRIEFS);

	/* A pointer outside the triangle footprint, or an empty scene, is no hit. */
	SILK_TEST_CHECK(silk_renderer_pick_surface(
		&scene, &camera, &identity_body_transform, 1279.0f, 450.0f, 1280.0f, 900.0f, &pick));
	SILK_TEST_CHECK(pick.disposition == SILK_RENDERER_PICK_DISPOSITION_NONE);
	SILK_TEST_CHECK(pick.surface == SILK_RENDERER_PICK_SURFACE_NONE);
	SILK_TEST_CHECK(silk_renderer_pick_classify_region(&pick) == SILK_RENDERER_PICK_REGION_BACKGROUND);
	scene.briefs = (SilkGeometryMesh){0};
	scene.stockings[0] = (SilkStockingMesh){0};
	SILK_TEST_CHECK(silk_renderer_pick_surface(
		&scene, &camera, &identity_body_transform, 640.0f, 450.0f, 1280.0f, 900.0f, &pick));
	SILK_TEST_CHECK(pick.disposition == SILK_RENDERER_PICK_DISPOSITION_NONE);

	/*
	 * The camera looks along -Z, so larger Z is nearer: a deformed skirt
	 * in front blocks hosiery; moved behind it no longer steals the hit.
	 */
	for (i = 0u; i < 3u; ++i)
	{
		stocking_positions[i].z = 5.0f;
		blocker_positions[i].z = 6.0f;
	}
	scene.stockings[0].positions = stocking_positions;
	scene.stockings[0].normals = normals;
	scene.stockings[0].uvs = stocking_uvs;
	scene.stockings[0].indices = indices;
	scene.stockings[0].vertex_count = 3u;
	scene.stockings[0].index_count = 3u;
	scene.stockings[0].side = -1;
	scene.skirt_simulation.initialized = 1;
	scene.skirt_simulation.render_mesh.positions = blocker_positions;
	scene.skirt_simulation.render_mesh.normals = normals;
	scene.skirt_simulation.render_mesh.uvs = blocker_uvs;
	scene.skirt_simulation.render_mesh.indices = indices;
	scene.skirt_simulation.render_mesh.vertex_count = 3u;
	scene.skirt_simulation.render_mesh.index_count = 3u;
	SILK_TEST_CHECK(silk_renderer_pick_surface(
		&scene, &camera, &identity_body_transform, 640.0f, 450.0f, 1280.0f, 900.0f, &pick));
	SILK_TEST_CHECK(pick.disposition == SILK_RENDERER_PICK_DISPOSITION_BLOCKED);
	SILK_TEST_CHECK(pick.surface == SILK_RENDERER_PICK_SURFACE_SKIRT);
	SILK_TEST_CHECK(silk_renderer_pick_classify_region(&pick) == SILK_RENDERER_PICK_REGION_SKIRT);
	SILK_TEST_CHECK(pick.ray_distance > 0.9f && pick.ray_distance < 1.1f);
	for (i = 0u; i < 3u; ++i)
		blocker_positions[i].z = 4.0f;
	SILK_TEST_CHECK(silk_renderer_pick_surface(
		&scene, &camera, &identity_body_transform, 640.0f, 450.0f, 1280.0f, 900.0f, &pick));
	SILK_TEST_CHECK(pick.disposition == SILK_RENDERER_PICK_DISPOSITION_STOCKING);
	SILK_TEST_CHECK(pick.surface == SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT);
	SILK_TEST_CHECK(pick.ray_distance > 1.9f && pick.ray_distance < 2.1f);
	scene.skirt_simulation = (SilkSkirtSimulation){0};
	scene.stockings[0] = (SilkStockingMesh){0};

	/* Malformed indices fail transactionally instead of returning a partial hit. */
	scene.briefs.positions = blocker_positions;
	scene.briefs.normals = normals;
	scene.briefs.uvs = blocker_uvs;
	scene.briefs.indices = indices;
	scene.briefs.vertex_count = 3u;
	scene.briefs.index_count = 3u;
	indices[0] = 99u;
	pick.disposition = SILK_RENDERER_PICK_DISPOSITION_STOCKING;
	pick.surface = SILK_RENDERER_PICK_SURFACE_STOCKING_RIGHT;
	pick.triangle_index = 123u;
	pick.ray_distance = 456.0f;
	SILK_TEST_CHECK(!silk_renderer_pick_surface(
		&scene, &camera, &identity_body_transform, 640.0f, 450.0f, 1280.0f, 900.0f, &pick));
	SILK_TEST_CHECK(pick.disposition == SILK_RENDERER_PICK_DISPOSITION_STOCKING);
	SILK_TEST_CHECK(pick.surface == SILK_RENDERER_PICK_SURFACE_STOCKING_RIGHT);
	SILK_TEST_CHECK(pick.triangle_index == 123u);
	SILK_TEST_CHECK(pick.ray_distance == 456.0f);
	return 1;
}


static int silk_test_renderer_pointer_ray_plane(void)
{
	SilkCamera camera = {0};
	SilkRendererRay ray = {0};
	SilkVec3 intersection = {91.0f, 92.0f, 93.0f};
	SilkVec3 unchanged;
	SilkVec3 plane_point;
	SilkVec3 plane_normal;
	SilkVec3 offset;

	SILK_TEST_CHECK(silk_camera_initialize(&camera));
	plane_point = camera.focus;
	plane_normal = camera.forward;
	SILK_TEST_CHECK(silk_renderer_build_pointer_ray(
		&camera, 640.0f, 450.0f, 1280.0f, 900.0f, &ray));
	SILK_TEST_CHECK(silk_renderer_intersect_ray_plane(
		&ray, plane_point, plane_normal, &intersection));
	SILK_TEST_CHECK(silk_test_near(intersection.x, camera.focus.x, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(intersection.y, camera.focus.y, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(intersection.z, camera.focus.z, 2.0e-6f));

	SILK_TEST_CHECK(silk_renderer_build_pointer_ray(
		&camera, 740.0f, 450.0f, 1280.0f, 900.0f, &ray));
	SILK_TEST_CHECK(silk_renderer_intersect_ray_plane(
		&ray, plane_point, plane_normal, &intersection));
	offset = (SilkVec3){
		intersection.x - camera.focus.x,
		intersection.y - camera.focus.y,
		intersection.z - camera.focus.z};
	SILK_TEST_CHECK(silk_test_near(
		silk_math_dot_vec3(offset, camera.right), 0.44f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		silk_math_dot_vec3(offset, camera.up), 0.0f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		silk_math_dot_vec3(offset, camera.forward), 0.0f, 2.0e-6f));

	unchanged = (SilkVec3){91.0f, 92.0f, 93.0f};
	intersection = unchanged;
	SILK_TEST_CHECK(silk_renderer_build_pointer_ray(
		&camera, 640.0f, 450.0f, 1280.0f, 900.0f, &ray));
	SILK_TEST_CHECK(!silk_renderer_intersect_ray_plane(
		&ray, plane_point, camera.right, &intersection));
	SILK_TEST_CHECK(intersection.x == unchanged.x &&
		intersection.y == unchanged.y && intersection.z == unchanged.z);

	plane_point = (SilkVec3){
		camera.focus.x - camera.forward.x * 8.0f,
		camera.focus.y - camera.forward.y * 8.0f,
		camera.focus.z - camera.forward.z * 8.0f};
	SILK_TEST_CHECK(!silk_renderer_intersect_ray_plane(
		&ray, plane_point, plane_normal, &intersection));
	SILK_TEST_CHECK(intersection.x == unchanged.x &&
		intersection.y == unchanged.y && intersection.z == unchanged.z);
	SILK_TEST_CHECK(!silk_renderer_build_pointer_ray(
		&camera, 640.0f, 450.0f, 0.0f, 900.0f, &ray));
	return 1;
}

static int silk_test_stocking_drag_target(void)
{
	SilkCamera camera = {0};
	SilkRendererPick pick = {0};
	SilkStockingDrag drag = {0};
	SilkStockingDrag previous;
	SilkStockingDrag transformed_drag = {0};
	SilkRendererPick transformed_pick = {0};
	const SilkBodyTransform identity = {0.0f, 0.0f};
	const SilkBodyTransform quarter_turn = {1.57079632679489661923f, 0.25f};
	const SilkBodyTransform invalid_orientation = {NAN, 0.0f};
	SilkVec3 expected_world;
	SilkVec3 expected_local;
	float source_limit = 0.29f + 0.56f * 0.65f + 120.0f * 0.0022f;
	float expected_depth;

	SILK_TEST_CHECK(silk_camera_initialize(&camera));
	pick.disposition = SILK_RENDERER_PICK_DISPOSITION_BLOCKED;
	pick.surface = SILK_RENDERER_PICK_SURFACE_BRIEFS;
	pick.position = camera.focus;
	SILK_TEST_CHECK(!silk_stocking_begin_drag(&pick, camera.forward, &drag));
	SILK_TEST_CHECK(drag.initialized == 0);

	pick.disposition = SILK_RENDERER_PICK_DISPOSITION_STOCKING;
	pick.surface = SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT;
	SILK_TEST_CHECK(silk_stocking_begin_drag(&pick, camera.forward, &drag));
	SILK_TEST_CHECK(drag.initialized == 1 && drag.held == 1);
	SILK_TEST_CHECK(drag.world_anchor.x == camera.focus.x &&
		drag.world_anchor.y == camera.focus.y && drag.world_anchor.z == camera.focus.z);
	SILK_TEST_CHECK(silk_test_near(
		silk_math_dot_vec3(drag.plane_normal_world, camera.forward), 1.0f, 2.0e-6f));
	SILK_TEST_CHECK(!silk_stocking_begin_drag(&pick, camera.forward, &drag));

	transformed_pick = pick;
	transformed_pick.position = (SilkVec3){1.0f, 2.0f, 3.0f};
	SILK_TEST_CHECK(silk_stocking_begin_drag_with_transform(
		&transformed_pick, camera.forward, &quarter_turn, &transformed_drag));
	SILK_TEST_CHECK(silk_test_near(transformed_drag.world_anchor.x, -1.75f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(transformed_drag.world_anchor.y, 1.0f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(transformed_drag.world_anchor.z, 3.0f, 2.0e-6f));

	SILK_TEST_CHECK(silk_stocking_update_drag_target(
		&camera, 640.0f, 450.0f, 1280.0f, 900.0f, &identity, &drag));
	SILK_TEST_CHECK(silk_test_near(drag.raw_delta_length, 0.0f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(drag.raw_tension, 0.0f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(drag.depth_offset, 0.016f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		silk_math_dot_vec3(drag.target_body_local, drag.plane_normal_world),
		-0.016f, 2.0e-6f));

	SILK_TEST_CHECK(silk_stocking_update_drag_target(
		&camera, 740.0f, 450.0f, 1280.0f, 900.0f, &identity, &drag));
	SILK_TEST_CHECK(silk_test_near(drag.raw_delta_length, 0.44f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(drag.raw_tension, 0.44f / source_limit, 3.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		silk_math_dot_vec3(drag.bounded_delta_world, camera.right), 0.44f, 2.0e-6f));
	expected_depth = 0.016f + 0.44f * 0.57f;
	SILK_TEST_CHECK(silk_test_near(drag.depth_offset, expected_depth, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		silk_math_dot_vec3(drag.target_body_local, drag.plane_normal_world),
		-expected_depth, 2.0e-6f));

	/* Captured pointer coordinates may leave the viewport; raw tension remains observable. */
	SILK_TEST_CHECK(silk_stocking_update_drag_target(
		&camera, 1640.0f, 450.0f, 1280.0f, 900.0f, &quarter_turn, &drag));
	SILK_TEST_CHECK(silk_test_near(drag.raw_delta_length, 4.4f, 3.0e-6f));
	SILK_TEST_CHECK(drag.raw_tension > 1.0f);
	SILK_TEST_CHECK(drag.held == 1);
	SILK_TEST_CHECK(silk_test_near(drag.bounded_delta_world.x, source_limit, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(drag.bounded_delta_world.y, 0.0f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(drag.bounded_delta_world.z, 0.0f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(drag.depth_offset, 0.416f, 2.0e-6f));
	expected_world = (SilkVec3){
		source_limit * camera.right.x - drag.depth_offset * camera.forward.x,
		source_limit * camera.right.y - drag.depth_offset * camera.forward.y,
		source_limit * camera.right.z - drag.depth_offset * camera.forward.z};
	/* Inverse +90-degree Z rotation maps world (x,y,z) to body-local (y,-x,z). */
	expected_local = (SilkVec3){
		expected_world.y, -expected_world.x, expected_world.z};
	SILK_TEST_CHECK(silk_test_near(
		drag.target_body_local.x, expected_local.x, 3.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		drag.target_body_local.y, expected_local.y, 3.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		drag.target_body_local.z, expected_local.z, 3.0e-6f));

	previous = drag;
	SILK_TEST_CHECK(!silk_stocking_update_drag_target(
		&camera, NAN, 450.0f, 1280.0f, 900.0f, &identity, &drag));
	SILK_TEST_CHECK(drag.raw_delta_length == previous.raw_delta_length &&
		drag.raw_tension == previous.raw_tension &&
		drag.target_body_local.x == previous.target_body_local.x &&
		drag.target_body_local.y == previous.target_body_local.y &&
		drag.target_body_local.z == previous.target_body_local.z);
	SILK_TEST_CHECK(!silk_stocking_update_drag_target(
		&camera, 1640.0f, 450.0f, 1280.0f, 900.0f, &invalid_orientation, &drag));
	SILK_TEST_CHECK(drag.raw_delta_length == previous.raw_delta_length &&
		drag.raw_tension == previous.raw_tension &&
		drag.target_body_local.x == previous.target_body_local.x &&
		drag.target_body_local.y == previous.target_body_local.y &&
		drag.target_body_local.z == previous.target_body_local.z);
	return 1;
}

static int silk_test_camera_pan_and_orthographic_mvp(void)
{
	SilkCamera camera = {0};
	SilkCamera before;
	float mvp[16];
	float invalid_mvp[16];
	float near_plane = 0.03f;
	float far_plane = 25.0f;
	float aspect = 1280.0f / 900.0f;
	float cosine = cosf(0.01f);
	float sine = sinf(0.01f);
	float expected[16] = {0.0f};
	unsigned int i;
	SILK_TEST_CHECK(silk_camera_initialize(&camera));
	SILK_TEST_CHECK(silk_camera_build_orthographic_mvp(&camera, aspect, near_plane, far_plane, mvp));
	expected[0] = 2.0f / (3.96f * aspect);
	expected[5] = 2.0f * cosine / 3.96f;
	expected[6] = sine / (near_plane - far_plane);
	expected[9] = -2.0f * sine / 3.96f;
	expected[10] = cosine / (near_plane - far_plane);
	expected[13] = -2.0f * cosine * 2.36f / 3.96f;
	expected[14] = (sine * 2.36f + 7.0f - near_plane) / (far_plane - near_plane);
	expected[15] = 1.0f;
	for (i = 0u; i < 16u; ++i)
		SILK_TEST_CHECK(silk_test_near(mvp[i], expected[i], 3.0e-6f));
	before = camera;
	SILK_TEST_CHECK(silk_camera_pan(&camera, 100.0f, 50.0f, 900.0f));
	SILK_TEST_CHECK(silk_test_near(
		silk_math_dot_vec3((SilkVec3){
			camera.focus.x - before.focus.x,
			camera.focus.y - before.focus.y,
			camera.focus.z - before.focus.z
		}, before.right),
		-100.0f * 3.96f / 900.0f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		silk_math_dot_vec3((SilkVec3){
			camera.focus.x - before.focus.x,
			camera.focus.y - before.focus.y,
			camera.focus.z - before.focus.z
		}, before.up),
		50.0f * 3.96f / 900.0f, 2.0e-6f));
	SILK_TEST_CHECK(camera.orientation.x == before.orientation.x &&
		camera.orientation.y == before.orientation.y &&
		camera.orientation.z == before.orientation.z &&
		camera.orientation.w == before.orientation.w);
	SILK_TEST_CHECK(camera.distance == before.distance);
	SILK_TEST_CHECK(!silk_camera_pan(&camera, 1.0f, 1.0f, 0.0f));
	for (i = 0u; i < 16u; ++i)
		invalid_mvp[i] = 17.0f;
	SILK_TEST_CHECK(!silk_camera_build_orthographic_mvp(&camera, aspect, 0.03f, 0.03f, invalid_mvp));
	for (i = 0u; i < 16u; ++i)
		SILK_TEST_CHECK(invalid_mvp[i] == 17.0f);
	return 1;
}

static int silk_test_geometry_curve_linear_columns(void)
{
	const float landmark_x[] = {0.0f, 1.0f, 3.0f, 4.0f};
	const float values[] = {0.0f, 5.0f, 2.0f, 4.0f, 6.0f, 2.0f, 8.0f, 1.0f};
	float slopes[8] = {0.0f};
	SilkCurveView curve;
	float result = -1.0f;

	SILK_TEST_CHECK(silk_geometry_build_curve_slopes(landmark_x, values, 4u, 2u, slopes));
	curve.landmark_x = landmark_x;
	curve.values = values;
	curve.slopes = slopes;
	curve.point_count = 4u;
	curve.column_count = 2u;
	SILK_TEST_CHECK(silk_geometry_sample_curve(&curve, 2.0f, 0u, &result));
	SILK_TEST_CHECK(silk_test_near(result, 4.0f, 1.0e-6f));
	SILK_TEST_CHECK(silk_geometry_sample_curve(&curve, 2.0f, 1u, &result));
	SILK_TEST_CHECK(silk_test_near(result, 3.0f, 1.0e-6f));
	SILK_TEST_CHECK(silk_geometry_sample_curve(&curve, -10.0f, 0u, &result));
	SILK_TEST_CHECK(result == 0.0f);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&curve, 10.0f, 1u, &result));
	SILK_TEST_CHECK(result == 1.0f);
	SILK_TEST_CHECK(!silk_geometry_sample_curve(&curve, 2.0f, 2u, &result));
	return 1;
}

static int silk_test_geometry_curve_turning_point(void)
{
	const float landmark_x[] = {0.0f, 1.0f, 2.0f};
	const float values[] = {0.0f, 1.0f, 0.0f};
	float slopes[3] = {0.0f};
	SilkCurveView curve;
	float result;
	unsigned int sample_index;

	SILK_TEST_CHECK(silk_geometry_build_curve_slopes(landmark_x, values, 3u, 1u, slopes));
	SILK_TEST_CHECK(slopes[1] == 0.0f);
	curve.landmark_x = landmark_x;
	curve.values = values;
	curve.slopes = slopes;
	curve.point_count = 3u;
	curve.column_count = 1u;

	for (sample_index = 0u; sample_index <= 100u; ++sample_index)
	{
		float x = (float)sample_index * 0.02f;
		SILK_TEST_CHECK(silk_geometry_sample_curve(&curve, x, 0u, &result));
		SILK_TEST_CHECK(result >= -1.0e-6f && result <= 1.0f + 1.0e-6f);
	}
	return 1;
}

static int silk_test_geometry_curve_rejects_invalid_input(void)
{
	const float duplicate_x[] = {0.0f, 1.0f, 1.0f};
	const float values[] = {0.0f, 1.0f, 2.0f};
	float slopes[] = {7.0f, 7.0f, 7.0f};
	const float valid_x[] = {0.0f, 1.0f, 2.0f};
	SilkCurveView curve;
	float result = 123.0f;

	SILK_TEST_CHECK(!silk_geometry_build_curve_slopes(duplicate_x, values, 3u, 1u, slopes));
	SILK_TEST_CHECK(slopes[0] == 7.0f && slopes[1] == 7.0f && slopes[2] == 7.0f);
	SILK_TEST_CHECK(!silk_geometry_build_curve_slopes(valid_x, values, 1u, 1u, slopes));
	curve.landmark_x = duplicate_x;
	curve.values = values;
	curve.slopes = slopes;
	curve.point_count = 3u;
	curve.column_count = 1u;
	SILK_TEST_CHECK(!silk_geometry_sample_curve(&curve, 0.5f, 0u, &result));
	SILK_TEST_CHECK(result == 123.0f);
	curve.landmark_x = valid_x;
	SILK_TEST_CHECK(!silk_geometry_sample_curve(&curve, NAN, 0u, &result));
	SILK_TEST_CHECK(result == 123.0f);
	return 1;
}

static int silk_test_profile_tables(void)
{
	SilkProfileSet profiles = {0};
	SilkProfileSet copied_profiles;
	SilkCurveView leg_curve;
	SilkCurveView torso_curve;
	SilkCurveView thigh_arch_curve;
	float result = -1.0f;

	SILK_TEST_CHECK(!silk_profile_get_leg_curve(&profiles, &leg_curve));
	SILK_TEST_CHECK(silk_profile_initialize(&profiles));
	SILK_TEST_CHECK(profiles.initialized != 0);
	SILK_TEST_CHECK(silk_profile_get_leg_curve(&profiles, &leg_curve));
	SILK_TEST_CHECK(leg_curve.point_count == SILK_PROFILE_LEG_POINT_COUNT);
	SILK_TEST_CHECK(leg_curve.column_count == SILK_PROFILE_LEG_COLUMN_COUNT);

	SILK_TEST_CHECK(silk_geometry_sample_curve(&leg_curve, 0.48f, SILK_LEG_PROFILE_HALF_WIDTH, &result));
	SILK_TEST_CHECK(result == 0.184f);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&leg_curve, 2.00f, SILK_LEG_PROFILE_FRONT, &result));
	SILK_TEST_CHECK(result == 0.328f);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&leg_curve, 3.92f, SILK_LEG_PROFILE_BACK, &result));
	SILK_TEST_CHECK(result == -0.450f);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&leg_curve, -1.0f, SILK_LEG_PROFILE_HALF_WIDTH, &result));
	SILK_TEST_CHECK(result == 0.150f);

	copied_profiles = profiles;
	SILK_TEST_CHECK(silk_profile_get_leg_curve(&copied_profiles, &leg_curve));
	SILK_TEST_CHECK(silk_geometry_sample_curve(&leg_curve, 3.24f, SILK_LEG_PROFILE_HALF_WIDTH, &result));
	SILK_TEST_CHECK(result == 0.435f);

	SILK_TEST_CHECK(silk_profile_get_torso_curve(&profiles, &torso_curve));
	SILK_TEST_CHECK(torso_curve.point_count == SILK_PROFILE_TORSO_POINT_COUNT);
	SILK_TEST_CHECK(torso_curve.column_count == SILK_PROFILE_TORSO_COLUMN_COUNT);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&torso_curve, 4.187f, SILK_TORSO_PROFILE_WIDTH, &result));
	SILK_TEST_CHECK(result == 0.566f);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&torso_curve, 4.187f, SILK_TORSO_PROFILE_FRONT, &result));
	SILK_TEST_CHECK(result == 0.405f);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&torso_curve, 4.395f, SILK_TORSO_PROFILE_WIDTH, &result));
	SILK_TEST_CHECK(result == 0.515f);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&torso_curve, 4.40f, SILK_TORSO_PROFILE_BACK, &result));
	SILK_TEST_CHECK(result == -0.290f);
	SILK_TEST_CHECK(!silk_profile_initialize(NULL));
	SILK_TEST_CHECK(!silk_profile_get_torso_curve(NULL, &torso_curve));
	SILK_TEST_CHECK(!silk_profile_get_torso_curve(&profiles, NULL));

	SILK_TEST_CHECK(silk_profile_get_thigh_arch_curve(&profiles, &thigh_arch_curve));
	SILK_TEST_CHECK(thigh_arch_curve.point_count == SILK_PROFILE_THIGH_ARCH_POINT_COUNT);
	SILK_TEST_CHECK(thigh_arch_curve.column_count == SILK_PROFILE_THIGH_ARCH_COLUMN_COUNT);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&thigh_arch_curve, 3.185f, SILK_THIGH_ARCH_GAP, &result));
	SILK_TEST_CHECK(result == 0.055f);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&thigh_arch_curve, 3.185f, SILK_THIGH_ARCH_POSITIVE_RAIL, &result));
	SILK_TEST_CHECK(result == 0.091f);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&thigh_arch_curve, 3.185f, SILK_THIGH_ARCH_NEGATIVE_RAIL, &result));
	SILK_TEST_CHECK(result == 0.037f);
	SILK_TEST_CHECK(silk_profile_get_thigh_arch_curve(&copied_profiles, &thigh_arch_curve));
	SILK_TEST_CHECK(silk_geometry_sample_curve(&thigh_arch_curve, 3.185f, SILK_THIGH_ARCH_POSITIVE_RAIL, &result));
	SILK_TEST_CHECK(result == 0.091f);

	SILK_TEST_CHECK(silk_geometry_sample_adductor_width(&thigh_arch_curve, 3.185f, 0.70710677f, 0.5f, &result));
	SILK_TEST_CHECK(silk_test_near(result, 0.091f, 1.0e-6f));
	SILK_TEST_CHECK(silk_geometry_sample_adductor_width(&thigh_arch_curve, 3.185f, 0.70710677f, -0.5f, &result));
	SILK_TEST_CHECK(silk_test_near(result, 0.037f, 1.0e-6f));
	SILK_TEST_CHECK(silk_geometry_sample_adductor_width(&thigh_arch_curve, 3.185f, 0.70710677f, 0.0f, &result));
	SILK_TEST_CHECK(silk_test_near(result, 0.091f, 1.0e-6f));
	SILK_TEST_CHECK(silk_geometry_sample_adductor_width(&thigh_arch_curve, 3.185f, 1.0f, 0.5f, &result));
	SILK_TEST_CHECK(silk_test_near(result, 0.055f, 1.0e-6f));
	SILK_TEST_CHECK(silk_geometry_sample_adductor_width(&thigh_arch_curve, 3.185f, 0.0f, 0.5f, &result));
	{
		double q = 1.0 / (1.0 - sqrt(0.5));
		double expected = 0.055 + (0.091 - 0.055) * q + 0.075 * (q - 1.0) * (q - 1.0);
		SILK_TEST_CHECK(silk_test_near(result, (float)expected, 1.0e-6f));
	}
	SILK_TEST_CHECK(silk_geometry_sample_adductor_width(&thigh_arch_curve, 3.5f, 1.0f, 0.5f, &result));
	SILK_TEST_CHECK(result == 0.0f);
	result = 77.0f;
	SILK_TEST_CHECK(!silk_geometry_sample_adductor_width(&thigh_arch_curve, 3.185f, NAN, 0.5f, &result));
	SILK_TEST_CHECK(result == 77.0f);

	return 1;
}


static int silk_test_geometry_profile_driven_surfaces(void)
{
	SilkProfileSet profiles = {0};
	SilkTorsoSection section;
	SilkTorsoSection invalid_section = {0.0f, 0.0f, 0.0f};
	SilkLegCenter center;
	SilkVec3 point;
	float half_depth = -9.0f;

	SILK_TEST_CHECK(silk_profile_initialize(&profiles));

	SILK_TEST_CHECK(silk_geometry_sample_torso_section(&profiles, 3.45f, &section));
	SILK_TEST_CHECK(silk_test_near(section.width, 0.85123174f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(section.front, 0.407f, 1.0e-7f));
	SILK_TEST_CHECK(silk_test_near(section.back, -0.63273627f, 2.0e-6f));

	SILK_TEST_CHECK(silk_geometry_sample_torso_section(&profiles, 5.0f, &section));
	SILK_TEST_CHECK(section.width == 0.515f);
	SILK_TEST_CHECK(section.front == 0.385f);
	SILK_TEST_CHECK(section.back == -0.290f);

	SILK_TEST_CHECK(silk_geometry_sample_leg_center(&profiles, 1.63f, -1, &center));
	SILK_TEST_CHECK(silk_test_near(center.x, -0.35402731f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(center.z, -0.02033457f, 2.0e-6f));
	SILK_TEST_CHECK(silk_geometry_sample_leg_center(&profiles, 1.63f, 1, &center));
	SILK_TEST_CHECK(silk_test_near(center.x, 0.36301079f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(center.z, 0.07268378f, 2.0e-6f));
	SILK_TEST_CHECK(!silk_geometry_sample_leg_center(&profiles, 1.63f, 0, &center));

	SILK_TEST_CHECK(silk_geometry_sample_half_depth(&profiles, 1.63f, &half_depth));
	SILK_TEST_CHECK(silk_test_near(half_depth, 0.25668378f, 2.0e-6f));

	SILK_TEST_CHECK(silk_geometry_sample_torso_section(&profiles, 3.30f, &section));
	SILK_TEST_CHECK(silk_geometry_sample_pelvic_surface(3.30f, 0.0f, 1.0f, &section, &point));
	SILK_TEST_CHECK(point.x == 0.0f && point.y == 3.30f);
	SILK_TEST_CHECK(silk_test_near(point.z, 0.41557132f, 2.0e-6f));
	SILK_TEST_CHECK(silk_geometry_sample_pelvic_surface(3.30f, 0.0f, -1.0f, &section, &point));
	SILK_TEST_CHECK(silk_test_near(point.z, -0.47480189f, 2.0e-6f));

	SILK_TEST_CHECK(silk_geometry_sample_half_pelvis(&profiles, 3.50f, 1, 0.0f, 1.0f, &point));
	SILK_TEST_CHECK(silk_test_near(point.x, 0.42060404f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(point.y, 3.50f, 1.0e-7f));
	SILK_TEST_CHECK(silk_test_near(point.z, 0.34146044f, 2.0e-6f));

	SILK_TEST_CHECK(silk_geometry_sample_half_pelvis(&profiles, 3.30f, 1, -1.0f, 0.0f, &point));
	SILK_TEST_CHECK(point.x == 0.0f);
	SILK_TEST_CHECK(silk_test_near(point.z, -0.02961529f, 2.0e-6f));

	point.x = 11.0f;
	point.y = 12.0f;
	point.z = 13.0f;
	SILK_TEST_CHECK(!silk_geometry_sample_pelvic_surface(
		3.30f, 0.0f, 1.0f, &invalid_section, &point));
	SILK_TEST_CHECK(point.x == 11.0f && point.y == 12.0f && point.z == 13.0f);
	SILK_TEST_CHECK(!silk_geometry_sample_half_pelvis(&profiles, NAN, 1, 0.0f, 1.0f, &point));
	SILK_TEST_CHECK(point.x == 11.0f && point.y == 12.0f && point.z == 13.0f);

	return 1;
}



static int silk_test_geometry_thigh_surface_and_arch_offsets(void)
{
	SilkProfileSet profiles = {0};
	SilkArchOffsetLookup lookup = {0};
	SilkArchOffsetLookup invalid_lookup = {0};
	SilkVec3 point;
	float offset = -9.0f;
	size_t index;

	SILK_TEST_CHECK(silk_profile_initialize(&profiles));

	SILK_TEST_CHECK(silk_geometry_sample_thigh_surface(&profiles, 0.5f, 0.4f, 1, &point));
	SILK_TEST_CHECK(silk_test_near(point.x, 0.36407791f, 2.0e-5f));
	SILK_TEST_CHECK(silk_test_near(point.y, 1.568f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(point.z, 0.34345441f, 2.0e-5f));

	SILK_TEST_CHECK(silk_geometry_sample_thigh_surface(&profiles, 0.5f, 0.4f, -1, &point));
	SILK_TEST_CHECK(silk_test_near(point.x, -0.35509670f, 2.0e-5f));
	SILK_TEST_CHECK(silk_test_near(point.y, 1.586f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(point.z, 0.25296236f, 2.0e-5f));

	SILK_TEST_CHECK(silk_geometry_sample_thigh_surface(&profiles, 0.25f, 0.8f, 1, &point));
	SILK_TEST_CHECK(silk_test_near(point.x, 0.05339818f, 2.0e-5f));
	SILK_TEST_CHECK(silk_test_near(point.y, 3.136f, 2.0e-5f));
	SILK_TEST_CHECK(silk_test_near(point.z, -0.03150422f, 2.0e-5f));

	point.x = 11.0f;
	point.y = 12.0f;
	point.z = 13.0f;
	SILK_TEST_CHECK(!silk_geometry_sample_thigh_surface(&profiles, 0.5f, 0.4f, 0, &point));
	SILK_TEST_CHECK(point.x == 11.0f && point.y == 12.0f && point.z == 13.0f);
	SILK_TEST_CHECK(!silk_geometry_sample_thigh_surface(&profiles, NAN, 0.4f, 1, &point));
	SILK_TEST_CHECK(point.x == 11.0f && point.y == 12.0f && point.z == 13.0f);

	invalid_lookup.offsets[0] = 123.0;
	invalid_lookup.initialized = 7;
	SILK_TEST_CHECK(!silk_geometry_prepare_arch_offsets(&(SilkProfileSet){0}, &invalid_lookup));
	SILK_TEST_CHECK(invalid_lookup.offsets[0] == 123.0 && invalid_lookup.initialized == 7);

	SILK_TEST_CHECK(silk_geometry_prepare_arch_offsets(&profiles, &lookup));
	SILK_TEST_CHECK(lookup.initialized == 1);
	SILK_TEST_CHECK(SILK_GEOMETRY_ARCH_OFFSET_COUNT == 257u);
	SILK_TEST_CHECK(SILK_GEOMETRY_ARCH_CONTOUR_COUNT == 321u);
	SILK_TEST_CHECK(silk_test_near((float)lookup.offsets[0], 0.03029487f, 1.0e-4f));
	SILK_TEST_CHECK(silk_test_near((float)lookup.offsets[64], -0.01031685f, 1.0e-4f));
	SILK_TEST_CHECK(silk_test_near((float)lookup.offsets[128], 0.00000262f, 1.0e-4f));
	SILK_TEST_CHECK(silk_test_near((float)lookup.offsets[192], -0.02771001f, 1.0e-4f));
	SILK_TEST_CHECK(silk_test_near((float)lookup.offsets[256], -0.01595019f, 1.0e-4f));

	for (index = 0u; index < SILK_GEOMETRY_ARCH_OFFSET_COUNT; ++index)
	{
		SILK_TEST_CHECK(isfinite(lookup.offsets[index]));
	}

	SILK_TEST_CHECK(silk_geometry_sample_arch_offset(&lookup, -1.57079637f, &offset));
	SILK_TEST_CHECK(silk_test_near(offset, (float)lookup.offsets[0], 1.0e-7f));
	SILK_TEST_CHECK(silk_geometry_sample_arch_offset(&lookup, 0.0f, &offset));
	SILK_TEST_CHECK(silk_test_near(offset, (float)lookup.offsets[128], 1.0e-7f));
	SILK_TEST_CHECK(silk_geometry_sample_arch_offset(&lookup, 3.14159274f, &offset));
	SILK_TEST_CHECK(silk_test_near(offset, (float)lookup.offsets[256], 1.0e-5f));
	offset = 77.0f;
	SILK_TEST_CHECK(!silk_geometry_sample_arch_offset(&lookup, NAN, &offset));
	SILK_TEST_CHECK(offset == 77.0f);
	SILK_TEST_CHECK(!silk_geometry_sample_arch_offset(NULL, 0.0f, &offset));
	SILK_TEST_CHECK(offset == 77.0f);

	return 1;
}


static int silk_test_geometry_leg_point_pipeline(void)
{
	SilkProfileSet profiles = {0};
	SilkArchOffsetLookup arch_offsets = {0};
	SilkArchOffsetLookup invalid_lookup = {0};
	SilkCurveView seat_curve;
	SilkVec3 point;
	float sample = -1.0f;

	SILK_TEST_CHECK(silk_profile_initialize(&profiles));
	SILK_TEST_CHECK(silk_profile_get_seat_curve(&profiles, &seat_curve));
	SILK_TEST_CHECK(seat_curve.point_count == SILK_PROFILE_SEAT_POINT_COUNT);
	SILK_TEST_CHECK(seat_curve.column_count == SILK_PROFILE_SEAT_COLUMN_COUNT);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&seat_curve, 3.16f, SILK_SEAT_PROFILE_PEAK, &sample));
	SILK_TEST_CHECK(silk_test_near(sample, 0.568f, 1.0e-7f));
	SILK_TEST_CHECK(silk_geometry_sample_curve(&seat_curve, 3.16f, SILK_SEAT_PROFILE_INSET, &sample));
	SILK_TEST_CHECK(silk_test_near(sample, 0.279f, 1.0e-7f));
	SILK_TEST_CHECK(silk_geometry_sample_curve(&seat_curve, 3.16f, SILK_SEAT_PROFILE_BREADTH, &sample));
	SILK_TEST_CHECK(silk_test_near(sample, 0.146f, 1.0e-7f));

	SILK_TEST_CHECK(silk_geometry_prepare_arch_offsets(&profiles, &arch_offsets));

	SILK_TEST_CHECK(silk_geometry_sample_leg_point(
		&profiles, &arch_offsets, 0.25f, 1.5f / 3.92f, 1, 0.0f, &point));
	SILK_TEST_CHECK(silk_test_near(point.x, 0.13905494f, 2.0e-5f));
	SILK_TEST_CHECK(silk_test_near(point.y, 1.5f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(point.z, 0.0535f, 2.0e-5f));

	SILK_TEST_CHECK(silk_geometry_sample_leg_point(
		&profiles, &arch_offsets, 0.25f, 3.30f / 3.92f, 1, 0.0f, &point));
	SILK_TEST_CHECK(silk_test_near(point.x, 0.01985135f, 3.0e-5f));
	SILK_TEST_CHECK(silk_test_near(point.y, 3.30004923f, 3.0e-5f));
	SILK_TEST_CHECK(silk_test_near(point.z, -0.03069007f, 3.0e-5f));

	SILK_TEST_CHECK(silk_geometry_sample_leg_point(
		&profiles, &arch_offsets, 0.5f, 3.30f / 3.92f, 1, 0.0f, &point));
	SILK_TEST_CHECK(silk_test_near(point.x, 0.43325022f, 5.0e-5f));
	SILK_TEST_CHECK(silk_test_near(point.y, 3.30000006f, 5.0e-5f));
	SILK_TEST_CHECK(silk_test_near(point.z, 0.38826970f, 5.0e-5f));

	SILK_TEST_CHECK(silk_geometry_sample_leg_point(
		&profiles, &arch_offsets, 0.04f, 3.40f / 3.92f, 1, 0.0f, &point));
	SILK_TEST_CHECK(silk_test_near(point.x, 0.30598156f, 1.0e-4f));
	SILK_TEST_CHECK(silk_test_near(point.y, 3.39960663f, 1.0e-4f));
	SILK_TEST_CHECK(silk_test_near(point.z, -0.64945780f, 1.0e-4f));

	SILK_TEST_CHECK(silk_geometry_sample_leg_point(
		&profiles, &arch_offsets, 0.25f, 3.30f / 3.92f, 1, 0.025f, &point));
	SILK_TEST_CHECK(silk_test_near(point.x, 0.03821543f, 5.0e-5f));
	SILK_TEST_CHECK(silk_test_near(point.y, 3.30004923f, 5.0e-5f));
	SILK_TEST_CHECK(silk_test_near(point.z, -0.01372656f, 5.0e-5f));

	SILK_TEST_CHECK(silk_geometry_sample_leg_section_point(
		&profiles, &arch_offsets, 0.75f, 3.0f, -1, 0.0f, &point));
	SILK_TEST_CHECK(silk_test_near(point.x, -0.04400255f, 1.0e-4f));
	SILK_TEST_CHECK(silk_test_near(point.y, 3.00002922f, 1.0e-4f));
	SILK_TEST_CHECK(silk_test_near(point.z, -0.02223637f, 1.0e-4f));

	point.x = 11.0f;
	point.y = 12.0f;
	point.z = 13.0f;
	SILK_TEST_CHECK(!silk_geometry_sample_leg_point(
		&profiles, &invalid_lookup, 0.25f, 3.30f / 3.92f, 1, 0.0f, &point));
	SILK_TEST_CHECK(point.x == 11.0f && point.y == 12.0f && point.z == 13.0f);
	SILK_TEST_CHECK(!silk_geometry_sample_leg_point(
		&profiles, &arch_offsets, 0.25f, 3.30f / 3.92f, 0, 0.0f, &point));
	SILK_TEST_CHECK(point.x == 11.0f && point.y == 12.0f && point.z == 13.0f);
	SILK_TEST_CHECK(!silk_geometry_sample_leg_point(
		&profiles, &arch_offsets, 0.25f, 3.30f / 3.92f, 1, NAN, &point));
	SILK_TEST_CHECK(point.x == 11.0f && point.y == 12.0f && point.z == 13.0f);
	SILK_TEST_CHECK(!silk_geometry_sample_leg_section_point(
		&profiles, &arch_offsets, 0.75f, NAN, -1, 0.0f, &point));
	SILK_TEST_CHECK(point.x == 11.0f && point.y == 12.0f && point.z == 13.0f);
	return 1;
}


static int silk_test_geometry_mesh_contains_cell(
	const SilkGeometryMesh *mesh,
	size_t row,
	size_t column)
{
	uint32_t first_index = (uint32_t)(
		row * (SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) + column);
	size_t index;

	for (index = 0u; index < mesh->index_count; index += 6u)
	{
		if (mesh->indices[index] == first_index)
		{
			return 1;
		}
	}
	return 0;
}

static int silk_test_geometry_leg_skin_mesh(void)
{
	SilkProfileSet profiles = {0};
	SilkProfileSet invalid_profiles = {0};
	SilkArchOffsetLookup arch_offsets = {0};
	SilkArchOffsetLookup invalid_lookup = {0};
	SilkGeometryMesh left_mesh = {0};
	SilkGeometryMesh right_mesh = {0};
	SilkGeometryMesh failed_mesh = {0};
	SilkGeometryMesh occupied_mesh = {0};
	SilkVec3 expected_point;
	size_t vertex_index;
	int normals_valid = 1;
	int bounds_valid = 1;
	uint32_t expected_indices[6] = {0u, 1u, 130u, 0u, 130u, 129u};

	SILK_TEST_CHECK(silk_profile_initialize(&profiles));
	SILK_TEST_CHECK(silk_geometry_prepare_arch_offsets(&profiles, &arch_offsets));

	SILK_TEST_CHECK(!silk_geometry_build_leg_skin_mesh(
		&invalid_profiles, &arch_offsets, 1, &failed_mesh));
	SILK_TEST_CHECK(failed_mesh.positions == NULL && failed_mesh.normals == NULL &&
		failed_mesh.uvs == NULL && failed_mesh.indices == NULL &&
		failed_mesh.vertex_count == 0u && failed_mesh.index_count == 0u);
	SILK_TEST_CHECK(!silk_geometry_build_leg_skin_mesh(
		&profiles, &invalid_lookup, 1, &failed_mesh));
	SILK_TEST_CHECK(failed_mesh.positions == NULL && failed_mesh.normals == NULL &&
		failed_mesh.uvs == NULL && failed_mesh.indices == NULL);
	SILK_TEST_CHECK(!silk_geometry_build_leg_skin_mesh(
		&profiles, &arch_offsets, 0, &failed_mesh));
	SILK_TEST_CHECK(failed_mesh.positions == NULL && failed_mesh.index_count == 0u);

	occupied_mesh.side = 7;
	SILK_TEST_CHECK(!silk_geometry_build_leg_skin_mesh(
		&profiles, &arch_offsets, 1, &occupied_mesh));
	SILK_TEST_CHECK(occupied_mesh.side == 7);
	occupied_mesh.side = 0;

	SILK_TEST_CHECK(silk_geometry_build_leg_skin_mesh(
		&profiles, &arch_offsets, 1, &right_mesh));
	SILK_TEST_CHECK(silk_geometry_build_leg_skin_mesh(
		&profiles, &arch_offsets, -1, &left_mesh));
	SILK_TEST_CHECK(right_mesh.side == 1 && left_mesh.side == -1);
	SILK_TEST_CHECK(right_mesh.vertex_count == 18189u);
	SILK_TEST_CHECK(left_mesh.vertex_count == 18189u);
	SILK_TEST_CHECK(right_mesh.index_count == 102528u);
	SILK_TEST_CHECK(left_mesh.index_count == 102528u);

	for (vertex_index = 0u; vertex_index < 6u; ++vertex_index)
	{
		SILK_TEST_CHECK(right_mesh.indices[vertex_index] == expected_indices[vertex_index]);
		SILK_TEST_CHECK(left_mesh.indices[vertex_index] == expected_indices[vertex_index]);
	}

	SILK_TEST_CHECK(silk_test_geometry_mesh_contains_cell(
		&right_mesh, SILK_GEOMETRY_LEG_SADDLE_START_ROW - 1u, 32u));
	SILK_TEST_CHECK(silk_test_geometry_mesh_contains_cell(
		&right_mesh, SILK_GEOMETRY_LEG_SADDLE_START_ROW, 0u));
	SILK_TEST_CHECK(!silk_test_geometry_mesh_contains_cell(
		&right_mesh, SILK_GEOMETRY_LEG_SADDLE_START_ROW, 32u));
	SILK_TEST_CHECK(silk_test_geometry_mesh_contains_cell(
		&left_mesh, SILK_GEOMETRY_LEG_SADDLE_START_ROW - 1u, 96u));
	SILK_TEST_CHECK(silk_test_geometry_mesh_contains_cell(
		&left_mesh, SILK_GEOMETRY_LEG_SADDLE_START_ROW, 0u));
	SILK_TEST_CHECK(!silk_test_geometry_mesh_contains_cell(
		&left_mesh, SILK_GEOMETRY_LEG_SADDLE_START_ROW, 96u));

	SILK_TEST_CHECK(right_mesh.uvs[0] == 0.0f && right_mesh.uvs[1] == 0.0f);
	SILK_TEST_CHECK(right_mesh.uvs[2u * SILK_GEOMETRY_LEG_GRID_COLUMNS] == 1.0f);
	SILK_TEST_CHECK(right_mesh.uvs[2u * SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u] == 0.0f);
	vertex_index = right_mesh.vertex_count - 1u;
	SILK_TEST_CHECK(right_mesh.uvs[2u * vertex_index] == 1.0f);
	SILK_TEST_CHECK(right_mesh.uvs[2u * vertex_index + 1u] == 1.0f);

	SILK_TEST_CHECK(silk_geometry_sample_leg_point(
		&profiles, &arch_offsets, 0.25f, 0.0f, 1, 0.0f, &expected_point));
	vertex_index = 32u;
	SILK_TEST_CHECK(silk_test_near(right_mesh.positions[vertex_index].x, expected_point.x, 1.0e-6f));
	SILK_TEST_CHECK(silk_test_near(right_mesh.positions[vertex_index].y, expected_point.y, 1.0e-6f));
	SILK_TEST_CHECK(silk_test_near(right_mesh.positions[vertex_index].z, expected_point.z, 1.0e-6f));
	SILK_TEST_CHECK(silk_geometry_sample_leg_point(
		&profiles, &arch_offsets, 0.25f, 1.0f, 1, 0.0f, &expected_point));
	vertex_index = SILK_GEOMETRY_LEG_GRID_ROWS *
		(SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) + 32u;
	SILK_TEST_CHECK(silk_test_near(right_mesh.positions[vertex_index].x, expected_point.x, 1.0e-6f));
	SILK_TEST_CHECK(silk_test_near(right_mesh.positions[vertex_index].y, expected_point.y, 1.0e-6f));
	SILK_TEST_CHECK(silk_test_near(right_mesh.positions[vertex_index].z, expected_point.z, 1.0e-6f));

	for (vertex_index = 0u; vertex_index < right_mesh.vertex_count; ++vertex_index)
	{
		SilkVec3 normal = right_mesh.normals[vertex_index];
		double normal_length = sqrt(
			(double)normal.x * (double)normal.x +
			(double)normal.y * (double)normal.y +
			(double)normal.z * (double)normal.z);
		double delta_x = (double)right_mesh.positions[vertex_index].x -
			(double)right_mesh.bounds_center.x;
		double delta_y = (double)right_mesh.positions[vertex_index].y -
			(double)right_mesh.bounds_center.y;
		double delta_z = (double)right_mesh.positions[vertex_index].z -
			(double)right_mesh.bounds_center.z;
		double distance = sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);

		if (!isfinite(normal_length) ||
			(normal_length > 1.0e-6 && fabs(normal_length - 1.0) > 2.0e-5) ||
			normal_length > 1.00002)
		{
			normals_valid = 0;
		}
		if (!isfinite(distance) || distance > (double)right_mesh.bounds_radius + 1.0e-5)
		{
			bounds_valid = 0;
		}
	}
	SILK_TEST_CHECK(normals_valid);
	SILK_TEST_CHECK(bounds_valid);
	SILK_TEST_CHECK(isfinite(right_mesh.bounds_radius) && right_mesh.bounds_radius > 0.0f);

	for (vertex_index = 0u; vertex_index <= SILK_GEOMETRY_LEG_GRID_ROWS; ++vertex_index)
	{
		size_t first = vertex_index * (SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u);
		size_t last = first + SILK_GEOMETRY_LEG_GRID_COLUMNS;
		SILK_TEST_CHECK(right_mesh.normals[first].x == right_mesh.normals[last].x);
		SILK_TEST_CHECK(right_mesh.normals[first].y == right_mesh.normals[last].y);
		SILK_TEST_CHECK(right_mesh.normals[first].z == right_mesh.normals[last].z);
	}

	for (vertex_index = SILK_GEOMETRY_LEG_SADDLE_END_ROW;
		vertex_index <= SILK_GEOMETRY_LEG_GRID_ROWS;
		++vertex_index)
	{
		size_t right_columns[2] = {
			SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u,
			3u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u
		};
		size_t left_columns[2] = {
			5u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u,
			7u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u
		};
		size_t column_index;

		for (column_index = 0u; column_index < 2u; ++column_index)
		{
			size_t right_index = vertex_index *
				(SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) + right_columns[column_index];
			size_t left_index = vertex_index *
				(SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) + left_columns[column_index];
			SILK_TEST_CHECK(right_mesh.normals[right_index].x == 0.0f);
			SILK_TEST_CHECK(left_mesh.normals[left_index].x == 0.0f);
		}
	}

	SILK_TEST_CHECK(right_mesh.bounds_center.x >= -1.0f && right_mesh.bounds_center.x <= 1.0f);
	SILK_TEST_CHECK(left_mesh.bounds_center.x >= -1.0f && left_mesh.bounds_center.x <= 1.0f);

	silk_geometry_destroy_mesh(&right_mesh);
	silk_geometry_destroy_mesh(&left_mesh);
	SILK_TEST_CHECK(right_mesh.positions == NULL && right_mesh.normals == NULL &&
		right_mesh.uvs == NULL && right_mesh.indices == NULL &&
		right_mesh.vertex_count == 0u && right_mesh.index_count == 0u);
	SILK_TEST_CHECK(left_mesh.positions == NULL && left_mesh.normals == NULL &&
		left_mesh.uvs == NULL && left_mesh.indices == NULL &&
		left_mesh.vertex_count == 0u && left_mesh.index_count == 0u);
	silk_geometry_destroy_mesh(&failed_mesh);
	silk_geometry_destroy_mesh(&occupied_mesh);
	silk_geometry_destroy_mesh(NULL);
	return 1;
}


static int silk_test_geometry_tights_course_mapping(void)
{
	SilkTightsCourseMap course_map = {0};
	SilkTightsCourseMap invalid_map = {0};
	SilkTightsCourse right_course;
	SilkTightsCourse left_course;
	SilkTightsCourse upper_course;
	SilkTightsCourse preserved = {1.25f, 2.5f, 3.75f};
	SilkTightsCourse result = preserved;
	float saddle_parameter = 114.0f / 140.0f;

	SILK_TEST_CHECK(silk_geometry_prepare_tights_course_map(&course_map));
	SILK_TEST_CHECK(course_map.initialized == 1);
	SILK_TEST_CHECK(course_map.opening_slopes[0] == 0.0f);
	SILK_TEST_CHECK(course_map.opening_slopes[SILK_GEOMETRY_LEG_OPENING_POINT_COUNT - 1u] == 0.0f);

	SILK_TEST_CHECK(silk_geometry_sample_tights_course(&course_map, 0.75f, saddle_parameter, 1, &right_course));
	SILK_TEST_CHECK(silk_test_near(right_course.theta_radians, 0.0f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(right_course.course_offset, 0.0f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(right_course.height, 3.192f, 2.0e-5f));

	SILK_TEST_CHECK(silk_geometry_sample_tights_course(&course_map, 0.75f, saddle_parameter, -1, &left_course));
	SILK_TEST_CHECK(silk_test_near(left_course.theta_radians, 3.14159265f, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(left_course.course_offset, -0.038f, 2.0e-5f));
	SILK_TEST_CHECK(silk_test_near(left_course.height, 3.154f, 2.0e-5f));

	SILK_TEST_CHECK(silk_geometry_sample_tights_course(&course_map, 0.75f, 1.0f, -1, &upper_course));
	SILK_TEST_CHECK(silk_test_near(upper_course.height, 4.015f, 2.0e-5f));
	SILK_TEST_CHECK(silk_test_near(upper_course.course_offset, left_course.course_offset, 2.0e-6f));

	SILK_TEST_CHECK(!silk_geometry_sample_tights_course(&invalid_map, 0.5f, 0.5f, 1, &result));
	SILK_TEST_CHECK(result.theta_radians == preserved.theta_radians &&
		result.course_offset == preserved.course_offset && result.height == preserved.height);
	SILK_TEST_CHECK(!silk_geometry_sample_tights_course(NULL, 0.5f, 0.5f, 1, &result));
	SILK_TEST_CHECK(result.theta_radians == preserved.theta_radians &&
		result.course_offset == preserved.course_offset && result.height == preserved.height);
	SILK_TEST_CHECK(!silk_geometry_sample_tights_course(&course_map, -0.01f, 0.5f, 1, &result));
	SILK_TEST_CHECK(result.theta_radians == preserved.theta_radians &&
		result.course_offset == preserved.course_offset && result.height == preserved.height);
	SILK_TEST_CHECK(!silk_geometry_sample_tights_course(&course_map, 0.5f, 1.01f, 1, &result));
	SILK_TEST_CHECK(result.theta_radians == preserved.theta_radians &&
		result.course_offset == preserved.course_offset && result.height == preserved.height);
	SILK_TEST_CHECK(!silk_geometry_sample_tights_course(&course_map, NAN, 0.5f, 1, &result));
	SILK_TEST_CHECK(result.theta_radians == preserved.theta_radians &&
		result.course_offset == preserved.course_offset && result.height == preserved.height);
	SILK_TEST_CHECK(!silk_geometry_sample_tights_course(&course_map, 0.5f, 0.5f, 0, &result));
	SILK_TEST_CHECK(result.theta_radians == preserved.theta_radians &&
		result.course_offset == preserved.course_offset && result.height == preserved.height);
	SILK_TEST_CHECK(!silk_geometry_sample_tights_course(&course_map, 0.5f, 0.5f, 1, NULL));
	SILK_TEST_CHECK(!silk_geometry_prepare_tights_course_map(NULL));
	return 1;
}


static double silk_test_geometry_tights_smooth(double lower, double upper, double value)
{
	double t = (value - lower) / (upper - lower);
	if (t < 0.0)
		t = 0.0;
	else if (t > 1.0)
		t = 1.0;
	return t * t * (3.0 - 2.0 * t);
}

static double silk_test_geometry_tights_gaussian(double value, double center, double width)
{
	double normalized = (value - center) / width;
	return exp(-(normalized * normalized));
}

static int silk_test_geometry_tights_pelvic_form(
	const SilkProfileSet *profiles,
	double theta,
	int side,
	double y,
	SilkVec3 *result)
{
	const double pi = 3.14159265358979323846;
	double phi = fmin(0.75 * pi, fmax(-0.75 * pi, theta)) * (2.0 / 3.0);
	SilkTorsoSection section;

	if (!silk_geometry_sample_torso_section(profiles, (float)y, &section))
		return 0;
	return silk_geometry_sample_pelvic_surface(
		(float)y, (float)((double)side * cos(phi)), (float)sin(phi), &section, result);
}

static int silk_test_geometry_tights_support_upper_reference(
	const SilkProfileSet *profiles,
	double theta,
	int side,
	double y,
	SilkVec3 *result)
{
	SilkVec3 center;
	SilkVec3 across_before;
	SilkVec3 across_after;
	SilkVec3 up_before;
	SilkVec3 up_after;
	SilkVec3 across;
	SilkVec3 up;
	SilkVec3 normal;
	double absolute_x;
	double anterior;
	double recess_height;
	double reach;
	double width;
	double x;
	double point_y;
	double z;

	if (profiles == NULL || result == NULL ||
		!silk_test_geometry_tights_pelvic_form(profiles, theta, side, y, &center) ||
		!silk_test_geometry_tights_pelvic_form(profiles, theta - 0.002, side, y, &across_before) ||
		!silk_test_geometry_tights_pelvic_form(profiles, theta + 0.002, side, y, &across_after) ||
		!silk_test_geometry_tights_pelvic_form(profiles, theta, side, y - 0.001, &up_before) ||
		!silk_test_geometry_tights_pelvic_form(profiles, theta, side, y + 0.001, &up_after))
	{
		return 0;
	}

	across.x = across_after.x - across_before.x;
	across.y = across_after.y - across_before.y;
	across.z = across_after.z - across_before.z;
	up.x = up_after.x - up_before.x;
	up.y = up_after.y - up_before.y;
	up.z = up_after.z - up_before.z;
	normal = silk_math_cross_vec3(across, up);
	normal.x *= (float)-side;
	normal.y *= (float)-side;
	normal.z *= (float)-side;
	if (!silk_math_normalize_vec3(normal, &normal))
		return 0;

	absolute_x = fabs((double)center.x);
	normal.x *= (float)silk_test_geometry_tights_smooth(0.0001, 0.073, absolute_x);
	if (!silk_math_normalize_vec3(normal, &normal))
		return 0;

	anterior = silk_test_geometry_tights_smooth(0.06, 0.29, (double)center.z) *
		(1.0 - silk_test_geometry_tights_smooth(0.46, 0.68, absolute_x)) *
		silk_test_geometry_tights_smooth(2.97, 3.17, (double)center.y);
	normal.x += (0.0f - normal.x) * (float)(0.82 * anterior);
	normal.y += (0.0f - normal.y) * (float)(0.82 * anterior);
	normal.z += (1.0f - normal.z) * (float)(0.82 * anterior);
	if (!silk_math_normalize_vec3(normal, &normal))
		return 0;

	x = (double)center.x + (double)normal.x * 0.004;
	point_y = (double)center.y + (double)normal.y * 0.004;
	z = (double)center.z + (double)normal.z * 0.004;
	absolute_x = fabs(x);
	recess_height = 3.14 + 1.34 * absolute_x - 0.52 * absolute_x * absolute_x;
	reach = silk_test_geometry_tights_smooth(0.042, 0.17, absolute_x) *
		(1.0 - silk_test_geometry_tights_smooth(0.53, 0.76, absolute_x));
	width = 0.080 + 0.044 * absolute_x;
	z += anterior * 0.048 * reach *
		silk_test_geometry_tights_gaussian(point_y, recess_height, width) *
		(1.0 - silk_test_geometry_tights_smooth(3.83, 3.916, point_y));

	result->x = (float)x;
	result->y = (float)point_y;
	result->z = (float)z;
	return isfinite(result->x) && isfinite(result->y) && isfinite(result->z);
}

static int silk_test_geometry_tights_support(void)
{
	SilkProfileSet profiles;
	SilkArchOffsetLookup arch_offsets = {0};
	SilkTightsCourseMap course_map = {0};
	SilkArchOffsetLookup invalid_arch_offsets = {0};
	SilkTightsCourseMap invalid_course_map = {0};
	SilkVec3 actual;
	SilkVec3 expected;
	SilkVec3 actual_left;
	SilkVec3 expected_left;
	SilkVec3 lower;
	SilkVec3 seam;
	SilkVec3 preserved = {1.25f, 2.5f, 3.75f};
	SilkVec3 result = {1.25f, 2.5f, 3.75f};
	const float pi = 3.14159265358979323846f;

	SILK_TEST_CHECK(silk_profile_initialize(&profiles));
	SILK_TEST_CHECK(silk_geometry_prepare_arch_offsets(&profiles, &arch_offsets));
	SILK_TEST_CHECK(silk_geometry_prepare_tights_course_map(&course_map));

	SILK_TEST_CHECK(silk_geometry_sample_tights_support(
		&profiles, &arch_offsets, &course_map, 1.2f, 1, 4.0f, &actual));
	SILK_TEST_CHECK(silk_test_geometry_tights_support_upper_reference(
		&profiles, 1.2, 1, 4.0, &expected));
	SILK_TEST_CHECK(silk_test_near(actual.x, expected.x, 4.0e-5f));
	SILK_TEST_CHECK(silk_test_near(actual.y, expected.y, 4.0e-5f));
	SILK_TEST_CHECK(silk_test_near(actual.z, expected.z, 4.0e-5f));
	SILK_TEST_CHECK(silk_geometry_sample_tights_support(
		&profiles, &arch_offsets, &course_map, 1.2f, -1, 4.0f, &actual_left));
	SILK_TEST_CHECK(silk_test_geometry_tights_support_upper_reference(
		&profiles, 1.2, -1, 4.0, &expected_left));
	SILK_TEST_CHECK(silk_test_near(actual_left.x, expected_left.x, 4.0e-5f));
	SILK_TEST_CHECK(silk_test_near(actual_left.y, expected_left.y, 4.0e-5f));
	SILK_TEST_CHECK(silk_test_near(actual_left.z, expected_left.z, 4.0e-5f));

	SILK_TEST_CHECK(silk_geometry_sample_tights_support(
		&profiles, &arch_offsets, &course_map, 0.0f, 1, 3.35f, &lower));
	SILK_TEST_CHECK(isfinite(lower.x) && isfinite(lower.y) && isfinite(lower.z));
	SILK_TEST_CHECK(silk_geometry_sample_tights_support(
		&profiles, &arch_offsets, &course_map, pi, 1, 3.0f, &lower));
	SILK_TEST_CHECK(isfinite(lower.x) && isfinite(lower.y) && isfinite(lower.z));
	SILK_TEST_CHECK(silk_geometry_sample_tights_support(
		&profiles, &arch_offsets, &course_map, -pi, 1, 3.0f, &lower));
	SILK_TEST_CHECK(isfinite(lower.x) && isfinite(lower.y) && isfinite(lower.z));
	SILK_TEST_CHECK(silk_geometry_sample_tights_support(
		&profiles, &arch_offsets, &course_map, 2.30f, 1, 3.225f, &seam));
	SILK_TEST_CHECK(isfinite(seam.x) && isfinite(seam.y) && isfinite(seam.z));

	SILK_TEST_CHECK(!silk_geometry_sample_tights_support(
		NULL, &arch_offsets, &course_map, 1.2f, 1, 4.0f, &result));
	SILK_TEST_CHECK(result.x == preserved.x && result.y == preserved.y && result.z == preserved.z);
	SILK_TEST_CHECK(!silk_geometry_sample_tights_support(
		&profiles, NULL, &course_map, 1.2f, 1, 4.0f, &result));
	SILK_TEST_CHECK(result.x == preserved.x && result.y == preserved.y && result.z == preserved.z);
	SILK_TEST_CHECK(!silk_geometry_sample_tights_support(
		&profiles, &invalid_arch_offsets, &course_map, 1.2f, 1, 4.0f, &result));
	SILK_TEST_CHECK(!silk_geometry_sample_tights_support(
		&profiles, &arch_offsets, NULL, 1.2f, 1, 4.0f, &result));
	SILK_TEST_CHECK(!silk_geometry_sample_tights_support(
		&profiles, &arch_offsets, &invalid_course_map, 1.2f, 1, 4.0f, &result));
	SILK_TEST_CHECK(result.x == preserved.x && result.y == preserved.y && result.z == preserved.z);
	SILK_TEST_CHECK(!silk_geometry_sample_tights_support(
		&profiles, &arch_offsets, &course_map, 1.2f, 0, 4.0f, &result));
	SILK_TEST_CHECK(!silk_geometry_sample_tights_support(
		&profiles, &arch_offsets, &course_map, 4.0f, 1, 4.0f, &result));
	SILK_TEST_CHECK(!silk_geometry_sample_tights_support(
		&profiles, &arch_offsets, &course_map, 1.2f, 1, 2.939f, &result));
	SILK_TEST_CHECK(!silk_geometry_sample_tights_support(
		&profiles, &arch_offsets, &course_map, 1.2f, 1, 4.016f, &result));
	SILK_TEST_CHECK(!silk_geometry_sample_tights_support(
		&profiles, &arch_offsets, &course_map, NAN, 1, 4.0f, &result));
	SILK_TEST_CHECK(result.x == preserved.x && result.y == preserved.y && result.z == preserved.z);
	SILK_TEST_CHECK(!silk_geometry_sample_tights_support(
		&profiles, &arch_offsets, &course_map, 1.2f, 1, 4.0f, NULL));
	return 1;
}


static int silk_test_geometry_stocking_mesh_contains_cell(
	const SilkStockingMesh *mesh,
	size_t row,
	size_t column)
{
	const size_t stride = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u;
	const uint32_t a = (uint32_t)(row * stride + column);
	const uint32_t b = (uint32_t)((row + 1u) * stride + column);
	const uint32_t expected[6] = {a, a + 1u, b + 1u, a, b + 1u, b};
	size_t index;

	for (index = 0u; index < mesh->index_count; index += 6u)
	{
		if (mesh->indices[index] == expected[0] &&
			mesh->indices[index + 1u] == expected[1] &&
			mesh->indices[index + 2u] == expected[2] &&
			mesh->indices[index + 3u] == expected[3] &&
			mesh->indices[index + 4u] == expected[4] &&
			mesh->indices[index + 5u] == expected[5])
		{
			return 1;
		}
	}
	return 0;
}

static int silk_test_geometry_stocking_mesh(void)
{
	SilkProfileSet profiles = {0};
	SilkProfileSet invalid_profiles = {0};
	SilkArchOffsetLookup arch_offsets = {0};
	SilkArchOffsetLookup invalid_arch_offsets = {0};
	SilkTightsCourseMap course_map = {0};
	SilkTightsCourseMap invalid_course_map = {0};
	SilkStockingMesh right_mesh = {0};
	SilkStockingMesh left_mesh = {0};
	SilkStockingMesh failed_mesh = {0};
	SilkStockingMesh occupied_mesh = {0};
	SilkTightsCourse course;
	SilkVec3 expected_point;
	size_t index;
	size_t row;
	size_t column;
	const size_t bridge_index_start = 102528u;
	const size_t final_bridge_index_start = bridge_index_start +
		(SILK_GEOMETRY_RISE_BAND_COUNT - 1u) *
		(SILK_GEOMETRY_RISE_STATION_COUNT - 1u) * 6u;
	uint32_t expected_right_bridge[6] = {
		SILK_GEOMETRY_LEG_SADDLE_END_ROW * (SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) +
			3u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u,
		(SILK_GEOMETRY_LEG_SADDLE_START_ROW + 1u) *
			(SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) +
			3u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u - 1u,
		(SILK_GEOMETRY_LEG_SADDLE_END_ROW - 1u) *
			(SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) +
			3u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u,
		(SILK_GEOMETRY_LEG_SADDLE_END_ROW - 1u) *
			(SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) +
			3u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u,
		(SILK_GEOMETRY_LEG_SADDLE_START_ROW + 1u) *
			(SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) +
			3u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u - 1u,
		(SILK_GEOMETRY_LEG_SADDLE_START_ROW + 1u) *
			(SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) +
			3u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u - 2u};
	uint32_t expected_left_bridge[6] = {
		SILK_GEOMETRY_LEG_SADDLE_END_ROW * (SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) +
			5u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u,
		(SILK_GEOMETRY_LEG_SADDLE_END_ROW - 1u) *
			(SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) +
			5u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u,
		(SILK_GEOMETRY_LEG_SADDLE_START_ROW + 1u) *
			(SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) +
			5u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u + 1u,
		(SILK_GEOMETRY_LEG_SADDLE_END_ROW - 1u) *
			(SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) +
			5u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u,
		(SILK_GEOMETRY_LEG_SADDLE_START_ROW + 1u) *
			(SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) +
			5u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u + 2u,
		(SILK_GEOMETRY_LEG_SADDLE_START_ROW + 1u) *
			(SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) +
			5u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u + 1u};
	uint32_t expected_indices[6] = {0u, 1u, 130u, 0u, 130u, 129u};

	SILK_TEST_CHECK(silk_profile_initialize(&profiles));
	SILK_TEST_CHECK(silk_geometry_prepare_arch_offsets(&profiles, &arch_offsets));
	SILK_TEST_CHECK(silk_geometry_prepare_tights_course_map(&course_map));

	SILK_TEST_CHECK(!silk_geometry_build_stocking_mesh(
		&invalid_profiles, &arch_offsets, &course_map, 1, &failed_mesh));
	SILK_TEST_CHECK(failed_mesh.rest_positions == NULL &&
		failed_mesh.rest_normals == NULL && failed_mesh.positions == NULL &&
		failed_mesh.normals == NULL && failed_mesh.rest_wale == NULL &&
		failed_mesh.uvs == NULL && failed_mesh.stretch == NULL &&
		failed_mesh.indices == NULL && failed_mesh.vertex_count == 0u &&
		failed_mesh.rest_bounds_center.x == 0.0f &&
		failed_mesh.rest_bounds_center.y == 0.0f &&
		failed_mesh.rest_bounds_center.z == 0.0f &&
		failed_mesh.rest_bounds_radius == 0.0f);
	SILK_TEST_CHECK(!silk_geometry_build_stocking_mesh(
		&profiles, &invalid_arch_offsets, &course_map, 1, &failed_mesh));
	SILK_TEST_CHECK(!silk_geometry_build_stocking_mesh(
		&profiles, &arch_offsets, &invalid_course_map, 1, &failed_mesh));
	SILK_TEST_CHECK(!silk_geometry_build_stocking_mesh(
		&profiles, &arch_offsets, &course_map, 0, &failed_mesh));
	SILK_TEST_CHECK(!silk_geometry_build_stocking_mesh(
		&profiles, &arch_offsets, &course_map, 1, NULL));

	occupied_mesh.side = 7;
	SILK_TEST_CHECK(!silk_geometry_build_stocking_mesh(
		&profiles, &arch_offsets, &course_map, 1, &occupied_mesh));
	SILK_TEST_CHECK(occupied_mesh.side == 7);

	SILK_TEST_CHECK(silk_geometry_build_stocking_mesh(
		&profiles, &arch_offsets, &course_map, 1, &right_mesh));
	SILK_TEST_CHECK(silk_geometry_build_stocking_mesh(
		&profiles, &arch_offsets, &course_map, -1, &left_mesh));
	SILK_TEST_CHECK(right_mesh.side == 1 && left_mesh.side == -1);
	SILK_TEST_CHECK(
		right_mesh.bounds_center.x == right_mesh.rest_bounds_center.x &&
		right_mesh.bounds_center.y == right_mesh.rest_bounds_center.y &&
		right_mesh.bounds_center.z == right_mesh.rest_bounds_center.z &&
		right_mesh.bounds_radius == right_mesh.rest_bounds_radius);
	SILK_TEST_CHECK(
		left_mesh.bounds_center.x == left_mesh.rest_bounds_center.x &&
		left_mesh.bounds_center.y == left_mesh.rest_bounds_center.y &&
		left_mesh.bounds_center.z == left_mesh.rest_bounds_center.z &&
		left_mesh.bounds_radius == left_mesh.rest_bounds_radius);
	SILK_TEST_CHECK(right_mesh.positions != NULL && right_mesh.normals != NULL);
	SILK_TEST_CHECK(left_mesh.positions != NULL && left_mesh.normals != NULL);
	SILK_TEST_CHECK(right_mesh.vertex_count == 18189u);
	SILK_TEST_CHECK(left_mesh.vertex_count == 18189u);
	for (index = 0u; index < right_mesh.vertex_count; index += 4096u)
	{
		SILK_TEST_CHECK(right_mesh.positions[index].x == right_mesh.rest_positions[index].x &&
			right_mesh.positions[index].y == right_mesh.rest_positions[index].y &&
			right_mesh.positions[index].z == right_mesh.rest_positions[index].z);
		SILK_TEST_CHECK(right_mesh.normals[index].x == right_mesh.rest_normals[index].x &&
			right_mesh.normals[index].y == right_mesh.rest_normals[index].y &&
			right_mesh.normals[index].z == right_mesh.rest_normals[index].z);
	}
	for (index = 0u; index < left_mesh.vertex_count; index += 4096u)
	{
		SILK_TEST_CHECK(left_mesh.positions[index].x == left_mesh.rest_positions[index].x &&
			left_mesh.positions[index].y == left_mesh.rest_positions[index].y &&
			left_mesh.positions[index].z == left_mesh.rest_positions[index].z);
		SILK_TEST_CHECK(left_mesh.normals[index].x == left_mesh.rest_normals[index].x &&
			left_mesh.normals[index].y == left_mesh.rest_normals[index].y &&
			left_mesh.normals[index].z == left_mesh.rest_normals[index].z);
	}
	SILK_TEST_CHECK(right_mesh.index_count == bridge_index_start +
		SILK_GEOMETRY_RISE_BRIDGE_INDEX_COUNT);
	SILK_TEST_CHECK(left_mesh.index_count == bridge_index_start +
		SILK_GEOMETRY_RISE_BRIDGE_INDEX_COUNT);

	for (index = 0u; index < 6u; ++index)
	{
		SILK_TEST_CHECK(right_mesh.indices[index] == expected_indices[index]);
		SILK_TEST_CHECK(left_mesh.indices[index] == expected_indices[index]);
	}
	for (index = 0u; index < 6u; ++index)
	{
		SILK_TEST_CHECK(right_mesh.indices[bridge_index_start + index] ==
			expected_right_bridge[index]);
		SILK_TEST_CHECK(left_mesh.indices[bridge_index_start + index] ==
			expected_left_bridge[index]);
	}

	SILK_TEST_CHECK(silk_test_geometry_stocking_mesh_contains_cell(
		&right_mesh, SILK_GEOMETRY_LEG_SADDLE_START_ROW - 1u, 32u));
	SILK_TEST_CHECK(silk_test_geometry_stocking_mesh_contains_cell(
		&right_mesh, SILK_GEOMETRY_LEG_SADDLE_START_ROW, 0u));
	SILK_TEST_CHECK(!silk_test_geometry_stocking_mesh_contains_cell(
		&right_mesh, SILK_GEOMETRY_LEG_SADDLE_START_ROW, 32u));
	SILK_TEST_CHECK(silk_test_geometry_stocking_mesh_contains_cell(
		&left_mesh, SILK_GEOMETRY_LEG_SADDLE_START_ROW - 1u, 96u));
	SILK_TEST_CHECK(silk_test_geometry_stocking_mesh_contains_cell(
		&left_mesh, SILK_GEOMETRY_LEG_SADDLE_START_ROW, 0u));
	SILK_TEST_CHECK(!silk_test_geometry_stocking_mesh_contains_cell(
		&left_mesh, SILK_GEOMETRY_LEG_SADDLE_START_ROW, 96u));

	SILK_TEST_CHECK(right_mesh.uvs[0] == 0.0f && right_mesh.uvs[1] == 0.0f);
	SILK_TEST_CHECK(right_mesh.uvs[2u * SILK_GEOMETRY_LEG_GRID_COLUMNS] == 1.0f);
	SILK_TEST_CHECK(right_mesh.uvs[2u * SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u] == 0.0f);
	index = right_mesh.vertex_count - 1u;
	SILK_TEST_CHECK(right_mesh.uvs[2u * index] == 1.0f);
	SILK_TEST_CHECK(right_mesh.uvs[2u * index + 1u] == 1.0f);

	SILK_TEST_CHECK(silk_geometry_sample_tights_course(&course_map, 0.25f, 0.0f, 1, &course));
	SILK_TEST_CHECK(course.height < 2.94f);
	SILK_TEST_CHECK(silk_geometry_sample_leg_point(
		&profiles, &arch_offsets, 0.25f, course.height / 3.92f, 1, 0.004f, &expected_point));
	index = 32u;
	SILK_TEST_CHECK(silk_test_near(right_mesh.rest_positions[index].x, expected_point.x, 1.0e-6f));
	SILK_TEST_CHECK(silk_test_near(right_mesh.rest_positions[index].y, expected_point.y, 1.0e-6f));
	SILK_TEST_CHECK(silk_test_near(right_mesh.rest_positions[index].z, expected_point.z, 1.0e-6f));

	row = 119u;
	column = 64u;
	index = row * (SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) + column;
	SILK_TEST_CHECK(silk_geometry_sample_tights_course(
		&course_map,
		(float)column / (float)SILK_GEOMETRY_LEG_GRID_COLUMNS,
		(float)row / (float)SILK_GEOMETRY_LEG_GRID_ROWS,
		1,
		&course));
	SILK_TEST_CHECK(course.height >= 2.94f);
	SILK_TEST_CHECK(silk_geometry_sample_tights_support(
		&profiles, &arch_offsets, &course_map,
		course.theta_radians, 1, course.height, &expected_point));
	SILK_TEST_CHECK(silk_test_near(right_mesh.rest_positions[index].x, expected_point.x, 1.0e-6f));
	SILK_TEST_CHECK(silk_test_near(right_mesh.rest_positions[index].y, expected_point.y, 1.0e-6f));
	SILK_TEST_CHECK(silk_test_near(right_mesh.rest_positions[index].z, expected_point.z, 1.0e-6f));

	index = 128u * (SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) + 20u;
	SILK_TEST_CHECK(right_mesh.rest_positions[index].x == 0.0f &&
		right_mesh.rest_positions[index].y == 0.0f &&
		right_mesh.rest_positions[index].z == 0.0f);
	SILK_TEST_CHECK(right_mesh.rest_normals[index].x == 0.0f &&
		right_mesh.rest_normals[index].y == 0.0f &&
		right_mesh.rest_normals[index].z == 0.0f);
	index = 128u * (SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) + 110u;
	SILK_TEST_CHECK(left_mesh.rest_positions[index].x == 0.0f &&
		left_mesh.rest_positions[index].y == 0.0f &&
		left_mesh.rest_positions[index].z == 0.0f);
	index = right_mesh.indices[final_bridge_index_start + 1u];
	SILK_TEST_CHECK(right_mesh.rest_positions[index].x == 0.0f &&
		isfinite(right_mesh.rest_positions[index].y) &&
		isfinite(right_mesh.rest_positions[index].z));
	SILK_TEST_CHECK(right_mesh.uvs[2u * index] == 0.375f &&
		right_mesh.uvs[2u * index + 1u] == 1.0f);
	index = left_mesh.indices[final_bridge_index_start + 2u];
	SILK_TEST_CHECK(left_mesh.rest_positions[index].x == 0.0f &&
		isfinite(left_mesh.rest_positions[index].y) &&
		isfinite(left_mesh.rest_positions[index].z));
	SILK_TEST_CHECK(left_mesh.uvs[2u * index] == 0.625f &&
		left_mesh.uvs[2u * index + 1u] == 1.0f);

	for (index = 0u; index < right_mesh.vertex_count; ++index)
	{
		SilkVec3 normal = right_mesh.rest_normals[index];
		SilkVec3 wale = right_mesh.rest_wale[index];
		double normal_length = sqrt(
			(double)normal.x * (double)normal.x +
			(double)normal.y * (double)normal.y +
			(double)normal.z * (double)normal.z);
		double wale_length = sqrt(
			(double)wale.x * (double)wale.x +
			(double)wale.y * (double)wale.y +
			(double)wale.z * (double)wale.z);
		double dx = (double)right_mesh.rest_positions[index].x -
			(double)right_mesh.bounds_center.x;
		double dy = (double)right_mesh.rest_positions[index].y -
			(double)right_mesh.bounds_center.y;
		double dz = (double)right_mesh.rest_positions[index].z -
			(double)right_mesh.bounds_center.z;

		SILK_TEST_CHECK(isfinite(normal_length) &&
			(normal_length < 1.0e-8 || fabs(normal_length - 1.0) < 2.0e-5));
		SILK_TEST_CHECK(isfinite(wale_length) &&
			(wale_length < 1.0e-8 || fabs(wale_length - 1.0) < 2.0e-5));
		SILK_TEST_CHECK(isfinite(dx * dx + dy * dy + dz * dz) &&
			sqrt(dx * dx + dy * dy + dz * dz) <= (double)right_mesh.bounds_radius + 1.0e-6);
		SILK_TEST_CHECK(right_mesh.stretch[index] == 0.0f);
	}
	for (index = 0u; index < right_mesh.index_count; ++index)
	{
		SILK_TEST_CHECK(right_mesh.indices[index] < right_mesh.vertex_count);
	}
	for (index = 0u; index < left_mesh.vertex_count; ++index)
	{
		SilkVec3 normal = left_mesh.rest_normals[index];
		SilkVec3 wale = left_mesh.rest_wale[index];
		double normal_length = sqrt(
			(double)normal.x * (double)normal.x +
			(double)normal.y * (double)normal.y +
			(double)normal.z * (double)normal.z);
		double wale_length = sqrt(
			(double)wale.x * (double)wale.x +
			(double)wale.y * (double)wale.y +
			(double)wale.z * (double)wale.z);
		double dx = (double)left_mesh.rest_positions[index].x -
			(double)left_mesh.bounds_center.x;
		double dy = (double)left_mesh.rest_positions[index].y -
			(double)left_mesh.bounds_center.y;
		double dz = (double)left_mesh.rest_positions[index].z -
			(double)left_mesh.bounds_center.z;

		SILK_TEST_CHECK(isfinite(normal_length) &&
			(normal_length < 1.0e-8 || fabs(normal_length - 1.0) < 2.0e-5));
		SILK_TEST_CHECK(isfinite(wale_length) &&
			(wale_length < 1.0e-8 || fabs(wale_length - 1.0) < 2.0e-5));
		SILK_TEST_CHECK(isfinite(dx * dx + dy * dy + dz * dz) &&
			sqrt(dx * dx + dy * dy + dz * dz) <= (double)left_mesh.bounds_radius + 1.0e-6);
		SILK_TEST_CHECK(left_mesh.stretch[index] == 0.0f);
	}
	for (index = 0u; index < left_mesh.index_count; ++index)
	{
		SILK_TEST_CHECK(left_mesh.indices[index] < left_mesh.vertex_count);
	}
	for (row = 0u; row <= SILK_GEOMETRY_LEG_GRID_ROWS; ++row)
	{
		size_t first = row * (SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u);
		size_t last = first + SILK_GEOMETRY_LEG_GRID_COLUMNS;

		SILK_TEST_CHECK(right_mesh.rest_normals[first].x == right_mesh.rest_normals[last].x &&
			right_mesh.rest_normals[first].y == right_mesh.rest_normals[last].y &&
			right_mesh.rest_normals[first].z == right_mesh.rest_normals[last].z);
		SILK_TEST_CHECK(left_mesh.rest_normals[first].x == left_mesh.rest_normals[last].x &&
			left_mesh.rest_normals[first].y == left_mesh.rest_normals[last].y &&
			left_mesh.rest_normals[first].z == left_mesh.rest_normals[last].z);
	}
	for (row = SILK_GEOMETRY_LEG_SADDLE_END_ROW;
		row <= SILK_GEOMETRY_LEG_GRID_ROWS;
		++row)
	{
		size_t first = row * (SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u);

		SILK_TEST_CHECK(right_mesh.rest_normals[first + 16u].x == 0.0f);
		SILK_TEST_CHECK(right_mesh.rest_normals[first + 48u].x == 0.0f);
		SILK_TEST_CHECK(left_mesh.rest_normals[first + 80u].x == 0.0f);
		SILK_TEST_CHECK(left_mesh.rest_normals[first + 112u].x == 0.0f);
	}

	{
		SilkVec3 lower = right_mesh.rest_positions[32u];
		SilkVec3 upper = right_mesh.rest_positions[32u + 129u];
		double dx = (double)upper.x - (double)lower.x;
		double dy = (double)upper.y - (double)lower.y;
		double dz = (double)upper.z - (double)lower.z;
		double length = sqrt(dx * dx + dy * dy + dz * dz);

		if (length > 0.0)
		{
			dx /= length;
			dy /= length;
			dz /= length;
		}
		SILK_TEST_CHECK(silk_test_near(right_mesh.rest_wale[32u].x, (float)dx, 1.0e-6f));
		SILK_TEST_CHECK(silk_test_near(right_mesh.rest_wale[32u].y, (float)dy, 1.0e-6f));
		SILK_TEST_CHECK(silk_test_near(right_mesh.rest_wale[32u].z, (float)dz, 1.0e-6f));
	}
	
	silk_geometry_destroy_stocking_mesh(&right_mesh);
	silk_geometry_destroy_stocking_mesh(&left_mesh);
	silk_geometry_destroy_stocking_mesh(&failed_mesh);
	silk_geometry_destroy_stocking_mesh(&occupied_mesh);
	silk_geometry_destroy_stocking_mesh(NULL);
	SILK_TEST_CHECK(right_mesh.rest_positions == NULL &&
		right_mesh.rest_normals == NULL && right_mesh.positions == NULL &&
		right_mesh.normals == NULL && right_mesh.rest_wale == NULL &&
		right_mesh.uvs == NULL && right_mesh.stretch == NULL &&
		right_mesh.indices == NULL && right_mesh.vertex_count == 0u &&
		right_mesh.index_count == 0u && right_mesh.side == 0);
	SILK_TEST_CHECK(left_mesh.rest_positions == NULL &&
		left_mesh.rest_normals == NULL && left_mesh.positions == NULL &&
		left_mesh.normals == NULL && left_mesh.rest_wale == NULL &&
		left_mesh.uvs == NULL && left_mesh.stretch == NULL &&
		left_mesh.indices == NULL && left_mesh.vertex_count == 0u &&
		left_mesh.index_count == 0u && left_mesh.side == 0);
	return 1;
}

static int silk_test_geometry_pelvic_saddle_rail(
	const SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	const SilkTightsCourseMap *course_map,
	double theta,
	size_t source_row,
	int side,
	SilkVec3 *result)
{
	const double pi = acos(-1.0);
	const double tau = 2.0 * pi;
	double u = 0.5 + atan2((double)side * cos(theta), sin(theta)) / tau;
	SilkTightsCourse course;

	if (!isfinite(u) || u < 0.0 || u > 1.0 ||
		!silk_geometry_sample_tights_course(
			course_map,
			(float)u,
			(float)source_row / (float)SILK_GEOMETRY_LEG_GRID_ROWS,
			side,
			&course))
	{
		return 0;
	}

	return silk_geometry_sample_leg_point(
		profiles,
		arch_offsets,
		(float)u,
		course.height / 3.92f,
		side,
		0.0f,
		result);
}

static int silk_test_geometry_pelvic_saddle_mesh(void)
{
	const size_t stride =
		(size_t)SILK_GEOMETRY_PELVIC_SADDLE_COLUMNS + 1u;
	const double pi = acos(-1.0);
	const double saddle_angle = 0.75 * pi;
	SilkProfileSet profiles = {0};
	SilkArchOffsetLookup arch_offsets = {0};
	SilkTightsCourseMap course_map = {0};
	SilkGeometryMesh mesh = {0};
	SilkGeometryMesh failed_mesh = {0};
	SilkGeometryMesh occupied_mesh = {0};
	SilkVec3 expected;
	size_t index;
	size_t row;
	uint32_t expected_indices[6] = {0u, 18u, 1u, 0u, 17u, 18u};

	SILK_TEST_CHECK(silk_profile_initialize(&profiles));
	SILK_TEST_CHECK(silk_geometry_prepare_arch_offsets(&profiles, &arch_offsets));
	SILK_TEST_CHECK(silk_geometry_prepare_tights_course_map(&course_map));

	SILK_TEST_CHECK(!silk_geometry_build_pelvic_saddle_mesh(
		NULL, &arch_offsets, &course_map, &failed_mesh));
	SILK_TEST_CHECK(!silk_geometry_build_pelvic_saddle_mesh(
		&profiles, NULL, &course_map, &failed_mesh));
	SILK_TEST_CHECK(!silk_geometry_build_pelvic_saddle_mesh(
		&profiles, &arch_offsets, NULL, &failed_mesh));
	SILK_TEST_CHECK(!silk_geometry_build_pelvic_saddle_mesh(
		&profiles, &arch_offsets, &course_map, NULL));
	SILK_TEST_CHECK(failed_mesh.positions == NULL && failed_mesh.normals == NULL &&
		failed_mesh.uvs == NULL && failed_mesh.indices == NULL &&
		failed_mesh.vertex_count == 0u && failed_mesh.index_count == 0u &&
		failed_mesh.side == 0);

	occupied_mesh.side = 7;
	SILK_TEST_CHECK(!silk_geometry_build_pelvic_saddle_mesh(
		&profiles, &arch_offsets, &course_map, &occupied_mesh));
	SILK_TEST_CHECK(occupied_mesh.side == 7 && occupied_mesh.positions == NULL &&
		occupied_mesh.normals == NULL && occupied_mesh.uvs == NULL &&
		occupied_mesh.indices == NULL);

	SILK_TEST_CHECK(silk_geometry_build_pelvic_saddle_mesh(
		&profiles, &arch_offsets, &course_map, &mesh));
	SILK_TEST_CHECK(mesh.side == 0);
	SILK_TEST_CHECK(mesh.vertex_count ==
		(size_t)SILK_GEOMETRY_PELVIC_SADDLE_VERTEX_COUNT);
	SILK_TEST_CHECK(mesh.index_count ==
		(size_t)SILK_GEOMETRY_PELVIC_SADDLE_INDEX_COUNT);
	SILK_TEST_CHECK(mesh.vertex_count == 867u && mesh.index_count == 4800u);
	for (index = 0u; index < 6u; ++index)
	{
		SILK_TEST_CHECK(mesh.indices[index] == expected_indices[index]);
	}
	SILK_TEST_CHECK(mesh.uvs[0] == 0.0f && mesh.uvs[1] == 0.0f);
	index = mesh.vertex_count - 1u;
	SILK_TEST_CHECK(mesh.uvs[2u * index] == 1.0f &&
		mesh.uvs[2u * index + 1u] == 1.0f);

	/* The first and last section rows follow the + and - saddle rails. */
	SILK_TEST_CHECK(silk_test_geometry_pelvic_saddle_rail(
		&profiles, &arch_offsets, &course_map, saddle_angle,
		SILK_GEOMETRY_LEG_SADDLE_END_ROW, -1, &expected));
	index = 0u;
	SILK_TEST_CHECK(silk_test_near(mesh.positions[index].x, expected.x, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(mesh.positions[index].y, expected.y, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(mesh.positions[index].z, expected.z, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_geometry_pelvic_saddle_rail(
		&profiles, &arch_offsets, &course_map, -saddle_angle,
		SILK_GEOMETRY_LEG_SADDLE_END_ROW, 1, &expected));
	index = (size_t)SILK_GEOMETRY_PELVIC_SADDLE_ROWS * stride +
		(size_t)SILK_GEOMETRY_PELVIC_SADDLE_COLUMNS;
	SILK_TEST_CHECK(silk_test_near(mesh.positions[index].x, expected.x, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(mesh.positions[index].y, expected.y, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(mesh.positions[index].z, expected.z, 2.0e-6f));

	/* The saddle floor joins the rail at both ends of its middle section. */
	SILK_TEST_CHECK(silk_test_geometry_pelvic_saddle_rail(
		&profiles, &arch_offsets, &course_map, saddle_angle,
		SILK_GEOMETRY_LEG_SADDLE_START_ROW, -1, &expected));
	index =
		(size_t)SILK_GEOMETRY_PELVIC_SADDLE_SIDE_INTERVALS * stride;
	SILK_TEST_CHECK(silk_test_near(mesh.positions[index].x, expected.x, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(mesh.positions[index].y, expected.y, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(mesh.positions[index].z, expected.z, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_geometry_pelvic_saddle_rail(
		&profiles, &arch_offsets, &course_map, -saddle_angle,
		SILK_GEOMETRY_LEG_SADDLE_START_ROW, 1, &expected));
	index =
		(size_t)(SILK_GEOMETRY_PELVIC_SADDLE_SIDE_INTERVALS +
			SILK_GEOMETRY_PELVIC_SADDLE_INTERVALS) * stride +
		(size_t)SILK_GEOMETRY_PELVIC_SADDLE_COLUMNS;
	SILK_TEST_CHECK(silk_test_near(mesh.positions[index].x, expected.x, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(mesh.positions[index].y, expected.y, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(mesh.positions[index].z, expected.z, 2.0e-6f));

	for (row = 0u; row <= (size_t)SILK_GEOMETRY_PELVIC_SADDLE_ROWS; ++row)
	{
		size_t first = row * stride;
		size_t last = first + (size_t)SILK_GEOMETRY_PELVIC_SADDLE_COLUMNS;
		SilkVec3 first_normal = mesh.normals[first];
		SilkVec3 last_normal = mesh.normals[last];

		SILK_TEST_CHECK(first_normal.x == last_normal.x &&
			first_normal.y == last_normal.y && first_normal.z == last_normal.z);
	}

	for (index = 0u; index < mesh.vertex_count; ++index)
	{
		SilkVec3 position = mesh.positions[index];
		SilkVec3 normal = mesh.normals[index];
		double normal_length = sqrt(
			(double)normal.x * (double)normal.x +
			(double)normal.y * (double)normal.y +
			(double)normal.z * (double)normal.z);
		double dx = (double)position.x - (double)mesh.bounds_center.x;
		double dy = (double)position.y - (double)mesh.bounds_center.y;
		double dz = (double)position.z - (double)mesh.bounds_center.z;

		SILK_TEST_CHECK(isfinite(position.x) && isfinite(position.y) && isfinite(position.z));
		SILK_TEST_CHECK(isfinite(normal_length) &&
			(normal_length < 1.0e-8 || fabs(normal_length - 1.0) < 2.0e-5));
		SILK_TEST_CHECK(sqrt(dx * dx + dy * dy + dz * dz) <=
			(double)mesh.bounds_radius + 1.0e-6);
	}
	for (index = 0u; index < mesh.index_count; ++index)
	{
		SILK_TEST_CHECK(mesh.indices[index] < mesh.vertex_count);
	}

	silk_geometry_destroy_mesh(&mesh);
	silk_geometry_destroy_mesh(&failed_mesh);
	silk_geometry_destroy_mesh(&occupied_mesh);
	silk_geometry_destroy_mesh(NULL);
	SILK_TEST_CHECK(mesh.positions == NULL && mesh.normals == NULL &&
		mesh.uvs == NULL && mesh.indices == NULL && mesh.vertex_count == 0u &&
		mesh.index_count == 0u && mesh.side == 0);
	return 1;
}


static int silk_test_geometry_briefs_surface(void)
{
	const double pi = acos(-1.0);
	const float edge_angle = (float)(0.75 * pi);
	const float theta_values[] = {
		-edge_angle,
		-0.5f,
		0.0f,
		0.5f,
		edge_angle
	};
	const float t_values[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
	SilkProfileSet profiles = {0};
	SilkArchOffsetLookup arch_offsets = {0};
	SilkTightsCourseMap course_map = {0};
	SilkGeometryMesh left_skin = {0};
	SilkGeometryMesh right_skin = {0};
	SilkGeometryMesh invalid_right_skin;
	SilkGeometryMesh missing_positions_skin;
	SilkTightsCourseMap invalid_course_map = {0};
	SilkVec3 result = {1.25f, 2.5f, 3.75f};
	SilkVec3 preserved = result;
	SilkVec3 first;
	SilkVec3 last;
	size_t side_index;
	size_t theta_index;
	size_t t_index;

	SILK_TEST_CHECK(silk_profile_initialize(&profiles));
	SILK_TEST_CHECK(silk_geometry_prepare_arch_offsets(&profiles, &arch_offsets));
	SILK_TEST_CHECK(silk_geometry_prepare_tights_course_map(&course_map));
	SILK_TEST_CHECK(silk_geometry_build_leg_skin_mesh(
		&profiles, &arch_offsets, -1, &left_skin));
	SILK_TEST_CHECK(silk_geometry_build_leg_skin_mesh(
		&profiles, &arch_offsets, 1, &right_skin));

	SILK_TEST_CHECK(left_skin.side == -1 && right_skin.side == 1);
	SILK_TEST_CHECK(left_skin.vertex_count == (size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT);
	SILK_TEST_CHECK(right_skin.vertex_count == (size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT);

	for (side_index = 0u; side_index < 2u; ++side_index)
	{
		int side = side_index == 0u ? -1 : 1;
		for (theta_index = 0u;
			theta_index < sizeof(theta_values) / sizeof(theta_values[0]);
			++theta_index)
		{
			for (t_index = 0u;
				t_index < sizeof(t_values) / sizeof(t_values[0]);
				++t_index)
			{
				const SilkGeometryMesh *left = &left_skin;
				const SilkGeometryMesh *right = &right_skin;
				SilkVec3 repeated;
				SILK_TEST_CHECK(silk_geometry_sample_briefs_surface(
					&profiles, &course_map, left, right,
					theta_values[theta_index], side, t_values[t_index], &result));
				SILK_TEST_CHECK(isfinite(result.x) && isfinite(result.y) && isfinite(result.z));
				repeated = result;
				SILK_TEST_CHECK(silk_geometry_sample_briefs_surface(
					&profiles, &course_map, left, right,
					theta_values[theta_index], side, t_values[t_index], &result));
				SILK_TEST_CHECK(result.x == repeated.x &&
					result.y == repeated.y && result.z == repeated.z);
			}
		}
	}

	SILK_TEST_CHECK(silk_geometry_sample_briefs_surface(
		&profiles, &course_map, &left_skin, &right_skin,
		-edge_angle, -1, 0.0f, &first));
	SILK_TEST_CHECK(silk_geometry_sample_briefs_surface(
		&profiles, &course_map, &left_skin, &right_skin,
		-edge_angle, -1, 1.0f, &last));
	SILK_TEST_CHECK(last.y > first.y + 0.1f);

	/*
	 * At the back-side opening endpoint, courseAtHeight inverts the cut
	 * height to saddle-start row 114. At t=0 the ease is 0.0102 and the
	 * distance-gated recess/fold terms are zero, so the fitted result is
	 * the corresponding skin vertex plus its welded normal offset.
	 */
	{
		const size_t stride = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u;
		const size_t row = (size_t)SILK_GEOMETRY_LEG_SADDLE_START_ROW;
		const size_t column = 7u * (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u;
		const size_t vertex_index = row * stride + column;
		SilkVec3 expected = left_skin.positions[vertex_index];
		SilkVec3 normal = left_skin.normals[vertex_index];
		double fade_parameter = (fabs((double)expected.x) - 0.0001) / (0.026 - 0.0001);
		double fade;
		double normal_length;
		double normal_x;
		double normal_y;
		double normal_z;

		fade_parameter = fmin(1.0, fmax(0.0, fade_parameter));
		fade = fade_parameter * fade_parameter * (3.0 - 2.0 * fade_parameter);
		normal_x = (double)normal.x * fade;
		normal_y = (double)normal.y;
		normal_z = (double)normal.z;
		normal_length = sqrt(
			normal_x * normal_x + normal_y * normal_y + normal_z * normal_z);
		SILK_TEST_CHECK(isfinite(normal_length));
		if (normal_length > 0.0)
		{
			normal_x /= normal_length;
			normal_y /= normal_length;
			normal_z /= normal_length;
		}
		expected.x = (float)((double)expected.x + normal_x * 0.0102);
		expected.y = (float)((double)expected.y + normal_y * 0.0102);
		expected.z = (float)((double)expected.z + normal_z * 0.0102);
		SILK_TEST_CHECK(silk_test_near(first.x, expected.x, 5.0e-6f));
		SILK_TEST_CHECK(silk_test_near(first.y, expected.y, 5.0e-6f));
		SILK_TEST_CHECK(silk_test_near(first.z, expected.z, 5.0e-6f));
	}

	result = preserved;
	SILK_TEST_CHECK(!silk_geometry_sample_briefs_surface(
		NULL, &course_map, &left_skin, &right_skin, 0.0f, -1, 0.5f, &result));
	SILK_TEST_CHECK(result.x == preserved.x &&
		result.y == preserved.y && result.z == preserved.z);
	SILK_TEST_CHECK(!silk_geometry_sample_briefs_surface(
		&profiles, &invalid_course_map, &left_skin, &right_skin,
		0.0f, -1, 0.5f, &result));
	SILK_TEST_CHECK(result.x == preserved.x &&
		result.y == preserved.y && result.z == preserved.z);
	SILK_TEST_CHECK(!silk_geometry_sample_briefs_surface(
		&profiles, &course_map, &left_skin, &right_skin,
		0.0f, 0, 0.5f, &result));
	SILK_TEST_CHECK(!silk_geometry_sample_briefs_surface(
		&profiles, &course_map, &left_skin, &right_skin,
		(float)(0.75 * pi + 0.02), 1, 0.5f, &result));
	SILK_TEST_CHECK(!silk_geometry_sample_briefs_surface(
		&profiles, &course_map, &left_skin, &right_skin,
		NAN, 1, 0.5f, &result));
	SILK_TEST_CHECK(!silk_geometry_sample_briefs_surface(
		&profiles, &course_map, &left_skin, &right_skin,
		0.0f, 1, -0.01f, &result));
	SILK_TEST_CHECK(!silk_geometry_sample_briefs_surface(
		&profiles, &course_map, &left_skin, &right_skin,
		0.0f, 1, 1.01f, &result));
	SILK_TEST_CHECK(!silk_geometry_sample_briefs_surface(
		&profiles, &course_map, NULL, &right_skin, 0.0f, -1, 0.5f, &result));
	SILK_TEST_CHECK(result.x == preserved.x &&
		result.y == preserved.y && result.z == preserved.z);

	invalid_right_skin = right_skin;
	invalid_right_skin.side = -1;
	SILK_TEST_CHECK(!silk_geometry_sample_briefs_surface(
		&profiles, &course_map, &left_skin, &invalid_right_skin,
		0.0f, 1, 0.5f, &result));
	missing_positions_skin = left_skin;
	missing_positions_skin.positions = NULL;
	SILK_TEST_CHECK(!silk_geometry_sample_briefs_surface(
		&profiles, &course_map, &missing_positions_skin, &right_skin,
		0.0f, -1, 0.5f, &result));
	SILK_TEST_CHECK(result.x == preserved.x &&
		result.y == preserved.y && result.z == preserved.z);

	silk_geometry_destroy_mesh(&right_skin);
	silk_geometry_destroy_mesh(&left_skin);
	SILK_TEST_CHECK(right_skin.positions == NULL && right_skin.normals == NULL &&
		right_skin.uvs == NULL && right_skin.indices == NULL);
	SILK_TEST_CHECK(left_skin.positions == NULL && left_skin.normals == NULL &&
		left_skin.uvs == NULL && left_skin.indices == NULL);
	return 1;
}



static int silk_test_geometry_briefs_mesh(void)
{
	const size_t columns = 252u;
	const size_t stride = columns + 1u;
	const size_t panel_rows = (size_t)SILK_GEOMETRY_BRIEFS_PANEL_ROWS + 1u;
	const size_t panel_side_vertices = panel_rows * stride;
	const size_t panel_index_count =
		(size_t)SILK_GEOMETRY_BRIEFS_PANEL_ROWS * columns * 6u;
	const float edge_angle = (float)(0.75 * acos(-1.0));
	SilkProfileSet profiles = {0};
	SilkArchOffsetLookup arch_offsets = {0};
	SilkTightsCourseMap course_map = {0};
	SilkGeometryMesh left_skin = {0};
	SilkGeometryMesh right_skin = {0};
	SilkGeometryMesh pelvic_saddle = {0};
	SilkGeometryMesh briefs = {0};
	SilkGeometryMesh repeated = {0};
	SilkGeometryMesh failed = {0};
	SilkGeometryMesh occupied = {0};
	SilkGeometryMesh invalid_right_skin;
	SilkGeometryMesh invalid_saddle;
	SilkVec3 expected;
	size_t index;

	SILK_TEST_CHECK(silk_profile_initialize(&profiles));
	SILK_TEST_CHECK(silk_geometry_prepare_arch_offsets(&profiles, &arch_offsets));
	SILK_TEST_CHECK(silk_geometry_prepare_tights_course_map(&course_map));
	SILK_TEST_CHECK(silk_geometry_build_leg_skin_mesh(
		&profiles, &arch_offsets, -1, &left_skin));
	SILK_TEST_CHECK(silk_geometry_build_leg_skin_mesh(
		&profiles, &arch_offsets, 1, &right_skin));
	SILK_TEST_CHECK(silk_geometry_build_pelvic_saddle_mesh(
		&profiles, &arch_offsets, &course_map, &pelvic_saddle));

	SILK_TEST_CHECK(!silk_geometry_build_briefs_mesh(
		NULL, &course_map, &left_skin, &right_skin, &pelvic_saddle, &failed));
	SILK_TEST_CHECK(failed.positions == NULL && failed.normals == NULL &&
		failed.uvs == NULL && failed.indices == NULL &&
		failed.vertex_count == 0u && failed.index_count == 0u);

	invalid_right_skin = right_skin;
	invalid_right_skin.side = -1;
	SILK_TEST_CHECK(!silk_geometry_build_briefs_mesh(
		&profiles, &course_map, &left_skin, &invalid_right_skin,
		&pelvic_saddle, &failed));
	invalid_saddle = pelvic_saddle;
	invalid_saddle.side = 1;
	SILK_TEST_CHECK(!silk_geometry_build_briefs_mesh(
		&profiles, &course_map, &left_skin, &right_skin,
		&invalid_saddle, &failed));
	SILK_TEST_CHECK(failed.positions == NULL && failed.normals == NULL &&
		failed.uvs == NULL && failed.indices == NULL &&
		failed.vertex_count == 0u && failed.index_count == 0u);

	occupied.side = 7;
	SILK_TEST_CHECK(!silk_geometry_build_briefs_mesh(
		&profiles, &course_map, &left_skin, &right_skin,
		&pelvic_saddle, &occupied));
	SILK_TEST_CHECK(occupied.side == 7 &&
		occupied.positions == NULL && occupied.indices == NULL);
	SILK_TEST_CHECK(!silk_geometry_build_briefs_mesh(
		&profiles, &course_map, &left_skin, &right_skin,
		&pelvic_saddle, NULL));

	SILK_TEST_CHECK(silk_geometry_build_briefs_mesh(
		&profiles, &course_map, &left_skin, &right_skin,
		&pelvic_saddle, &briefs));
	SILK_TEST_CHECK(silk_geometry_build_briefs_mesh(
		&profiles, &course_map, &left_skin, &right_skin,
		&pelvic_saddle, &repeated));
	SILK_TEST_CHECK(briefs.side == 0 && repeated.side == 0);
	SILK_TEST_CHECK(briefs.positions != NULL && briefs.normals != NULL &&
		briefs.uvs != NULL && briefs.indices != NULL);
	SILK_TEST_CHECK(briefs.vertex_count > 2u * panel_side_vertices);
	SILK_TEST_CHECK(briefs.index_count > panel_index_count * 2u);
	SILK_TEST_CHECK(briefs.index_count % 3u == 0u);
	SILK_TEST_CHECK(briefs.vertex_count == repeated.vertex_count);
	SILK_TEST_CHECK(briefs.index_count == repeated.index_count);
	SILK_TEST_CHECK(briefs.bounds_radius > 0.0f);

	SILK_TEST_CHECK(silk_geometry_sample_briefs_surface(
		&profiles, &course_map, &left_skin, &right_skin,
		-edge_angle, -1, 0.0f, &expected));
	SILK_TEST_CHECK(silk_test_near(briefs.positions[0].x, expected.x, 1.0e-6f));
	SILK_TEST_CHECK(silk_test_near(briefs.positions[0].y, expected.y, 1.0e-6f));
	SILK_TEST_CHECK(silk_test_near(briefs.positions[0].z, expected.z, 1.0e-6f));
	SILK_TEST_CHECK(briefs.uvs[0] == 0.0f && briefs.uvs[1] == 0.0f);
	SILK_TEST_CHECK(silk_test_near(
		briefs.uvs[2u], 1.0f / (float)columns, 1.0e-7f));

	SILK_TEST_CHECK(briefs.indices[0] == 0u);
	SILK_TEST_CHECK(briefs.indices[1] == 1u);
	SILK_TEST_CHECK(briefs.indices[2] == (uint32_t)(stride + 1u));
	SILK_TEST_CHECK(briefs.indices[3] == 0u);
	SILK_TEST_CHECK(briefs.indices[4] == (uint32_t)(stride + 1u));
	SILK_TEST_CHECK(briefs.indices[5] == (uint32_t)stride);

	{
		const size_t all_panel_index_count = 2u * panel_index_count;
		const size_t join_vertices_start = 2u * panel_side_vertices;
		const uint32_t right_panel_base = (uint32_t)panel_side_vertices;
		const uint32_t left_top = (uint32_t)columns;
		const uint32_t left_next = (uint32_t)(stride + columns);
		const uint32_t join_first = (uint32_t)join_vertices_start;
		const uint32_t join_next = (uint32_t)(join_vertices_start +
			(SILK_GEOMETRY_PELVIC_SADDLE_COLUMNS - 1u));

		SILK_TEST_CHECK(briefs.indices[panel_index_count] == right_panel_base);
		SILK_TEST_CHECK(briefs.indices[panel_index_count + 1u] ==
			right_panel_base + (uint32_t)(stride + 1u));
		SILK_TEST_CHECK(briefs.indices[panel_index_count + 2u] ==
			right_panel_base + 1u);
		SILK_TEST_CHECK(briefs.indices[panel_index_count + 3u] == right_panel_base);
		SILK_TEST_CHECK(briefs.indices[panel_index_count + 4u] ==
			right_panel_base + (uint32_t)stride);
		SILK_TEST_CHECK(briefs.indices[panel_index_count + 5u] ==
			right_panel_base + (uint32_t)(stride + 1u));

		SILK_TEST_CHECK(briefs.indices[all_panel_index_count] == left_top);
		SILK_TEST_CHECK(briefs.indices[all_panel_index_count + 1u] == join_first);
		SILK_TEST_CHECK(briefs.indices[all_panel_index_count + 2u] == join_next);
		SILK_TEST_CHECK(briefs.indices[all_panel_index_count + 3u] == left_top);
		SILK_TEST_CHECK(briefs.indices[all_panel_index_count + 4u] == join_next);
		SILK_TEST_CHECK(briefs.indices[all_panel_index_count + 5u] == left_next);
	}

	SILK_TEST_CHECK(silk_geometry_sample_briefs_surface(
		&profiles, &course_map, &left_skin, &right_skin,
		-edge_angle, 1, 0.0f, &expected));
	SILK_TEST_CHECK(silk_test_near(
		briefs.positions[panel_side_vertices].x, expected.x, 1.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		briefs.positions[panel_side_vertices].y, expected.y, 1.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		briefs.positions[panel_side_vertices].z, expected.z, 1.0e-6f));

	for (index = 0u; index < briefs.vertex_count; ++index)
	{
		SilkVec3 position = briefs.positions[index];
		SilkVec3 normal = briefs.normals[index];
		double normal_length = sqrt(
			(double)normal.x * (double)normal.x +
			(double)normal.y * (double)normal.y +
			(double)normal.z * (double)normal.z);
		double dx = (double)position.x - (double)briefs.bounds_center.x;
		double dy = (double)position.y - (double)briefs.bounds_center.y;
		double dz = (double)position.z - (double)briefs.bounds_center.z;
		double distance = sqrt(dx * dx + dy * dy + dz * dz);

		SILK_TEST_CHECK(isfinite(position.x) &&
			isfinite(position.y) && isfinite(position.z));
		SILK_TEST_CHECK(isfinite(normal_length) &&
			(normal_length < 1.0e-8 || fabs(normal_length - 1.0) < 2.0e-4));
		SILK_TEST_CHECK(isfinite(briefs.uvs[2u * index]) &&
			isfinite(briefs.uvs[2u * index + 1u]));
		SILK_TEST_CHECK(isfinite(distance) &&
			distance <= (double)briefs.bounds_radius + 1.0e-6);
		SILK_TEST_CHECK(briefs.positions[index].x == repeated.positions[index].x &&
			briefs.positions[index].y == repeated.positions[index].y &&
			briefs.positions[index].z == repeated.positions[index].z);
		SILK_TEST_CHECK(briefs.normals[index].x == repeated.normals[index].x &&
			briefs.normals[index].y == repeated.normals[index].y &&
			briefs.normals[index].z == repeated.normals[index].z);
		SILK_TEST_CHECK(briefs.uvs[2u * index] == repeated.uvs[2u * index] &&
			briefs.uvs[2u * index + 1u] == repeated.uvs[2u * index + 1u]);
	}
	for (index = 0u; index < briefs.index_count; ++index)
	{
		SILK_TEST_CHECK((size_t)briefs.indices[index] < briefs.vertex_count);
		SILK_TEST_CHECK(briefs.indices[index] == repeated.indices[index]);
	}

	silk_geometry_destroy_mesh(&briefs);
	silk_geometry_destroy_mesh(&repeated);
	silk_geometry_destroy_mesh(&failed);
	silk_geometry_destroy_mesh(&occupied);
	silk_geometry_destroy_mesh(&pelvic_saddle);
	silk_geometry_destroy_mesh(&left_skin);
	silk_geometry_destroy_mesh(&right_skin);
	SILK_TEST_CHECK(briefs.positions == NULL && briefs.normals == NULL &&
		briefs.uvs == NULL && briefs.indices == NULL &&
		briefs.vertex_count == 0u && briefs.index_count == 0u);
	return 1;
}

static int silk_test_geometry_rise_expected_normal(
	const SilkRiseStitchGraph *graph,
	uint32_t node_id,
	const SilkStockingMesh *const meshes[2],
	const SilkVec3 *const positions[2],
	SilkVec3 *result)
{
	const SilkRiseStitchNode *node;
	double normal_x = 0.0;
	double normal_y = 0.0;
	double normal_z = 0.0;
	double length;
	size_t face_index;

	if (graph == NULL || meshes == NULL || positions == NULL || result == NULL ||
		(size_t)node_id >= graph->node_count || graph->nodes == NULL ||
		graph->faces == NULL)
	{
		return 0;
	}
	node = &graph->nodes[node_id];
	if (node->face_offset > graph->face_count ||
		node->face_count > graph->face_count - node->face_offset)
	{
		return 0;
	}
	for (face_index = 0u; face_index < node->face_count; ++face_index)
	{
		SilkRiseStitchFace face = graph->faces[node->face_offset + face_index];
		const SilkStockingMesh *mesh;
		uint32_t index_a;
		uint32_t index_b;
		uint32_t index_c;
		SilkVec3 point_a;
		SilkVec3 point_b;
		SilkVec3 point_c;
		double edge_ab_x;
		double edge_ab_y;
		double edge_ab_z;
		double edge_ac_x;
		double edge_ac_y;
		double edge_ac_z;

		if (face.chart_index > 1u)
		{
			return 0;
		}
		mesh = meshes[face.chart_index];
		if (mesh == NULL || positions[face.chart_index] == NULL ||
			face.index_offset > mesh->index_count ||
			mesh->index_count - face.index_offset < 3u)
		{
			return 0;
		}
		index_a = mesh->indices[face.index_offset];
		index_b = mesh->indices[face.index_offset + 1u];
		index_c = mesh->indices[face.index_offset + 2u];
		if ((size_t)index_a >= mesh->vertex_count ||
			(size_t)index_b >= mesh->vertex_count ||
			(size_t)index_c >= mesh->vertex_count)
		{
			return 0;
		}
		point_a = positions[face.chart_index][index_a];
		point_b = positions[face.chart_index][index_b];
		point_c = positions[face.chart_index][index_c];
		edge_ab_x = (double)point_b.x - (double)point_a.x;
		edge_ab_y = (double)point_b.y - (double)point_a.y;
		edge_ab_z = (double)point_b.z - (double)point_a.z;
		edge_ac_x = (double)point_c.x - (double)point_a.x;
		edge_ac_y = (double)point_c.y - (double)point_a.y;
		edge_ac_z = (double)point_c.z - (double)point_a.z;
		normal_x += edge_ab_y * edge_ac_z - edge_ab_z * edge_ac_y;
		normal_y += edge_ab_z * edge_ac_x - edge_ab_x * edge_ac_z;
		normal_z += edge_ab_x * edge_ac_y - edge_ab_y * edge_ac_x;
	}
	length = hypot(hypot(normal_x, normal_y), normal_z);
	if (!isfinite(length))
	{
		return 0;
	}
	if (length > 0.0)
	{
		result->x = (float)(normal_x / length);
		result->y = (float)(normal_y / length);
		result->z = (float)(normal_z / length);
	}
	else
	{
		*result = (SilkVec3){0.0f, 0.0f, 0.0f};
	}
	return isfinite(result->x) && isfinite(result->y) && isfinite(result->z);
}

static int silk_test_geometry_rise_stitch_graph(void)
{
	SilkVec3 left_positions[5] = {
		{0.0f, 2.1f, 0.0f},
		{1.0f, 2.1f, 0.0f},
		{0.0f, 3.1f, 0.0f},
		{1.0f, 2.1f, 1.0f},
		{0.1f, 1.9f, 0.0f}
	};
	SilkVec3 right_positions[5] = {
		{-0.000004f, 2.1f, 0.0f},
		{1.0f, 2.1f, 0.0f},
		{0.0f, 3.1f, 0.0f},
		{2.0f, 2.1f, 2.0f},
		{0.1f, 1.9f, 0.0f}
	};
	SilkVec3 left_normals[5];
	SilkVec3 right_normals[5];
	SilkVec3 left_normals_before[5];
	SilkVec3 right_normals_before[5];
	SilkVec3 current_left_positions[5];
	SilkVec3 current_right_positions[5];
	SilkVec3 updated_left_normals[5];
	SilkVec3 updated_right_normals[5];
	SilkVec3 failed_left_normals[5];
	SilkVec3 failed_right_normals[5];
	uint32_t indices[15] = {
		0u, 1u, 2u,
		0u, 2u, 3u,
		0u, 1u, 1u,
		0u, 4u, 2u,
		4u, 1u, 2u
	};
	uint32_t invalid_indices[15];
	SilkStockingMesh left_mesh = {0};
	SilkStockingMesh right_mesh = {0};
	SilkStockingMesh invalid_left_mesh;
	SilkStockingMesh invalid_right_mesh;
	SilkRiseStitchGraph graph = {0};
	SilkRiseStitchGraph failed_graph = {0};
	SilkRiseStitchGraph occupied_graph = {0};
	const SilkStockingMesh *normal_meshes[2] = {&left_mesh, &right_mesh};
	const SilkVec3 *rest_position_arrays[2] = {left_positions, right_positions};
	const SilkVec3 *current_position_arrays[2] = {
		current_left_positions,
		current_right_positions
	};
	const size_t expected_copy_offsets[5] = {0u, 2u, 4u, 6u, 7u};
	const size_t expected_copy_counts[5] = {2u, 2u, 2u, 1u, 1u};
	const size_t expected_adjacent_offsets[5] = {0u, 4u, 6u, 10u, 12u};
	const size_t expected_adjacent_counts[5] = {4u, 2u, 4u, 2u, 2u};
	const uint32_t expected_adjacent_ids[14] = {
		1u, 2u, 3u, 4u,
		0u, 2u,
		1u, 0u, 3u, 4u,
		2u, 0u,
		2u, 0u
	};
	const size_t expected_face_offsets[3][8] = {
		{0u, 3u, 6u, 9u, 0u, 3u, 6u, 9u},
		{0u, 6u, 6u, 12u, 0u, 6u, 6u, 12u},
		{0u, 3u, 9u, 12u, 0u, 3u, 9u, 12u}
	};
	const SilkRiseStitchCopy expected_copies[8] = {
		{0u, 0u}, {1u, 0u},
		{0u, 1u}, {1u, 1u},
		{0u, 2u}, {1u, 2u},
		{0u, 3u}, {1u, 3u}
	};
	size_t index;
	size_t node_index;
	size_t copy_cursor = 0u;
	size_t adjacent_cursor = 0u;
	size_t face_cursor = 0u;

	left_mesh.rest_positions = left_positions;
	left_mesh.rest_normals = left_normals;
	left_mesh.indices = indices;
	left_mesh.vertex_count = 5u;
	left_mesh.index_count = 15u;
	left_mesh.side = -1;
	right_mesh.rest_positions = right_positions;
	right_mesh.rest_normals = right_normals;
	right_mesh.indices = indices;
	right_mesh.vertex_count = 5u;
	right_mesh.index_count = 15u;
	right_mesh.side = 1;
	for (index = 0u; index < 5u; ++index)
	{
		left_normals[index] = (SilkVec3){
			-10.0f - (float)index,
			-20.0f - (float)index,
			-30.0f - (float)index
		};
		right_normals[index] = (SilkVec3){
			10.0f + (float)index,
			20.0f + (float)index,
			30.0f + (float)index
		};
		current_left_positions[index] = left_positions[index];
		current_right_positions[index] = right_positions[index];
	}
	SILK_TEST_CHECK(silk_geometry_build_rise_stitch_graph(
		&left_mesh, &right_mesh, &graph));
	SILK_TEST_CHECK(graph.left_vertex_count == 5u && graph.right_vertex_count == 5u);
	SILK_TEST_CHECK(graph.node_count == 5u && graph.joined_stitch_count == 3u);
	SILK_TEST_CHECK(graph.copy_count == 8u && graph.adjacent_count == 14u);
	SILK_TEST_CHECK(graph.face_count == 24u);
	SILK_TEST_CHECK(graph.left_rise_ids[0] == 0u &&
		graph.left_rise_ids[1] == 1u && graph.left_rise_ids[2] == 2u &&
		graph.left_rise_ids[3] == 3u);
	SILK_TEST_CHECK(graph.right_rise_ids[0] == 0u &&
		graph.right_rise_ids[1] == 1u && graph.right_rise_ids[2] == 2u &&
		graph.right_rise_ids[3] == 4u);
	SILK_TEST_CHECK(graph.left_rise_ids[4] == SILK_GEOMETRY_INVALID_RISE_ID &&
		graph.right_rise_ids[4] == SILK_GEOMETRY_INVALID_RISE_ID);
	SILK_TEST_CHECK(graph.nodes[0].rest_position.x == left_positions[0].x &&
		graph.nodes[0].rest_position.y == left_positions[0].y &&
		graph.nodes[0].rest_position.z == left_positions[0].z);

	for (node_index = 0u; node_index < graph.node_count; ++node_index)
	{
		const SilkRiseStitchNode *node = &graph.nodes[node_index];
		size_t copy_index;

		SILK_TEST_CHECK(node->copy_offset == expected_copy_offsets[node_index] &&
			node->copy_offset == copy_cursor);
		SILK_TEST_CHECK(node->copy_count == expected_copy_counts[node_index]);
		SILK_TEST_CHECK(node->adjacent_offset == expected_adjacent_offsets[node_index] &&
			node->adjacent_offset == adjacent_cursor);
		SILK_TEST_CHECK(node->adjacent_count == expected_adjacent_counts[node_index]);
		SILK_TEST_CHECK(node->face_offset == face_cursor);
		SILK_TEST_CHECK(node->copy_offset <= graph.copy_count &&
			node->copy_count <= graph.copy_count - node->copy_offset);
		SILK_TEST_CHECK(node->adjacent_offset <= graph.adjacent_count &&
			node->adjacent_count <= graph.adjacent_count - node->adjacent_offset);
		SILK_TEST_CHECK(node->face_offset <= graph.face_count &&
			node->face_count <= graph.face_count - node->face_offset);
		copy_cursor += node->copy_count;
		adjacent_cursor += node->adjacent_count;
		face_cursor += node->face_count;
		for (copy_index = 0u; copy_index < node->copy_count; ++copy_index)
		{
			SilkRiseStitchCopy copy = graph.copies[node->copy_offset + copy_index];
			const uint32_t *rise_ids = copy.chart_index == 0u ?
				graph.left_rise_ids : graph.right_rise_ids;

			SILK_TEST_CHECK(copy.chart_index <= 1u);
			SILK_TEST_CHECK((size_t)copy.vertex_index <
				(copy.chart_index == 0u ? graph.left_vertex_count : graph.right_vertex_count));
			SILK_TEST_CHECK(copy.chart_index == expected_copies[node->copy_offset + copy_index].chart_index &&
				copy.vertex_index == expected_copies[node->copy_offset + copy_index].vertex_index);
			SILK_TEST_CHECK(rise_ids[copy.vertex_index] == node_index);
		}
	}
	SILK_TEST_CHECK(copy_cursor == graph.copy_count &&
		adjacent_cursor == graph.adjacent_count && face_cursor == graph.face_count);

	for (index = 0u; index < graph.adjacent_count; ++index)
	{
		uint32_t node_id = UINT32_MAX;
		uint32_t adjacent_id = graph.adjacent_ids[index];
		size_t candidate;

		for (node_index = 0u; node_index < graph.node_count; ++node_index)
		{
			const SilkRiseStitchNode *node = &graph.nodes[node_index];
			if (index >= node->adjacent_offset &&
				index < node->adjacent_offset + node->adjacent_count)
			{
				node_id = (uint32_t)node_index;
				break;
			}
		}
		SILK_TEST_CHECK(node_id != UINT32_MAX && adjacent_id < graph.node_count);
		SILK_TEST_CHECK(adjacent_id == expected_adjacent_ids[index]);
		SILK_TEST_CHECK(adjacent_id != node_id);
		for (candidate = 0u; candidate < graph.nodes[node_id].adjacent_count; ++candidate)
		{
			size_t other;
			SILK_TEST_CHECK(graph.adjacent_ids[
				graph.nodes[node_id].adjacent_offset + candidate] != adjacent_id ||
				candidate == index - graph.nodes[node_id].adjacent_offset);
			for (other = candidate + 1u;
				other < graph.nodes[node_id].adjacent_count;
				++other)
			{
				SILK_TEST_CHECK(graph.adjacent_ids[
					graph.nodes[node_id].adjacent_offset + candidate] !=
					graph.adjacent_ids[graph.nodes[node_id].adjacent_offset + other]);
			}
		}
		{
			const SilkRiseStitchNode *neighbor = &graph.nodes[adjacent_id];
			size_t reverse_index;
			int found_reverse = 0;
			for (reverse_index = 0u; reverse_index < neighbor->adjacent_count; ++reverse_index)
			{
				if (graph.adjacent_ids[neighbor->adjacent_offset + reverse_index] == node_id)
				{
					found_reverse = 1;
					break;
				}
			}
			SILK_TEST_CHECK(found_reverse);
		}
	}

	for (node_index = 0u; node_index < 3u; ++node_index)
	{
		const SilkRiseStitchNode *node = &graph.nodes[node_index];
		size_t face_index;
		SILK_TEST_CHECK(node->face_count == 8u);
		for (face_index = 0u; face_index < node->face_count; ++face_index)
		{
			SilkRiseStitchFace face = graph.faces[node->face_offset + face_index];
			size_t expected_index_offset = expected_face_offsets[node_index][face_index];
			uint32_t expected_chart_index = face_index < 4u ? 0u : 1u;

			SILK_TEST_CHECK(face.chart_index == expected_chart_index);
			SILK_TEST_CHECK(face.index_offset == expected_index_offset);
			SILK_TEST_CHECK(face.index_offset % 3u == 0u);
			SILK_TEST_CHECK(face.index_offset <=
				(normal_meshes[face.chart_index]->index_count - 3u));
		}
	}
	SILK_TEST_CHECK(graph.nodes[3].copy_count == 1u && graph.nodes[3].face_count == 0u);
	SILK_TEST_CHECK(graph.nodes[4].copy_count == 1u && graph.nodes[4].face_count == 0u);

	for (node_index = 0u; node_index < graph.joined_stitch_count; ++node_index)
	{
		SilkVec3 expected_normal;
		const SilkRiseStitchNode *node = &graph.nodes[node_index];
		size_t copy_index;

		SILK_TEST_CHECK(silk_test_geometry_rise_expected_normal(
			&graph, (uint32_t)node_index, normal_meshes,
			rest_position_arrays, &expected_normal));
		for (copy_index = 0u; copy_index < node->copy_count; ++copy_index)
		{
			SilkRiseStitchCopy copy = graph.copies[node->copy_offset + copy_index];
			SilkVec3 actual = copy.chart_index == 0u ?
				left_normals[copy.vertex_index] : right_normals[copy.vertex_index];

			SILK_TEST_CHECK(silk_test_near(actual.x, expected_normal.x, 2.0e-6f));
			SILK_TEST_CHECK(silk_test_near(actual.y, expected_normal.y, 2.0e-6f));
			SILK_TEST_CHECK(silk_test_near(actual.z, expected_normal.z, 2.0e-6f));
		}
	}
	SILK_TEST_CHECK(left_normals[3].x == -13.0f &&
		left_normals[3].y == -23.0f && left_normals[3].z == -33.0f);
	SILK_TEST_CHECK(right_normals[3].x == 13.0f &&
		right_normals[3].y == 23.0f && right_normals[3].z == 33.0f);
	SILK_TEST_CHECK(left_normals[4].x == -14.0f &&
		left_normals[4].y == -24.0f && left_normals[4].z == -34.0f);
	SILK_TEST_CHECK(right_normals[4].x == 14.0f &&
		right_normals[4].y == 24.0f && right_normals[4].z == 34.0f);

	current_right_positions[3] = (SilkVec3){2.0f, 2.35f, 2.2f};
	for (index = 0u; index < 5u; ++index)
	{
		updated_left_normals[index] = (SilkVec3){-4.0f, -5.0f, -6.0f};
		updated_right_normals[index] = (SilkVec3){-4.0f, -5.0f, -6.0f};
	}
	SILK_TEST_CHECK(silk_geometry_update_rise_stitch_normals(
		&graph,
		&left_mesh, current_left_positions, updated_left_normals,
		&right_mesh, current_right_positions, updated_right_normals));
	for (node_index = 0u; node_index < graph.joined_stitch_count; ++node_index)
	{
		SilkVec3 expected_normal;
		const SilkRiseStitchNode *node = &graph.nodes[node_index];
		size_t copy_index;

		SILK_TEST_CHECK(silk_test_geometry_rise_expected_normal(
			&graph, (uint32_t)node_index, normal_meshes,
			current_position_arrays, &expected_normal));
		for (copy_index = 0u; copy_index < node->copy_count; ++copy_index)
		{
			SilkRiseStitchCopy copy = graph.copies[node->copy_offset + copy_index];
			SilkVec3 actual = copy.chart_index == 0u ?
				updated_left_normals[copy.vertex_index] :
				updated_right_normals[copy.vertex_index];

			SILK_TEST_CHECK(silk_test_near(actual.x, expected_normal.x, 2.0e-6f));
			SILK_TEST_CHECK(silk_test_near(actual.y, expected_normal.y, 2.0e-6f));
			SILK_TEST_CHECK(silk_test_near(actual.z, expected_normal.z, 2.0e-6f));
		}
	}
	SILK_TEST_CHECK(updated_left_normals[3].x == -4.0f &&
		updated_left_normals[3].y == -5.0f && updated_left_normals[3].z == -6.0f);
	SILK_TEST_CHECK(updated_right_normals[3].x == -4.0f &&
		updated_right_normals[3].y == -5.0f && updated_right_normals[3].z == -6.0f);
	SILK_TEST_CHECK(updated_left_normals[4].x == -4.0f &&
		updated_left_normals[4].y == -5.0f && updated_left_normals[4].z == -6.0f);
	SILK_TEST_CHECK(updated_right_normals[4].x == -4.0f &&
		updated_right_normals[4].y == -5.0f && updated_right_normals[4].z == -6.0f);

	for (index = 0u; index < 5u; ++index)
	{
		failed_left_normals[index] = (SilkVec3){7.0f, 8.0f, 9.0f};
		failed_right_normals[index] = (SilkVec3){7.0f, 8.0f, 9.0f};
		current_right_positions[index] = right_positions[index];
	}
	current_right_positions[3].x = NAN;
	SILK_TEST_CHECK(!silk_geometry_update_rise_stitch_normals(
		&graph,
		&left_mesh, current_left_positions, failed_left_normals,
		&right_mesh, current_right_positions, failed_right_normals));
	for (index = 0u; index < 5u; ++index)
	{
		SILK_TEST_CHECK(failed_left_normals[index].x == 7.0f &&
			failed_left_normals[index].y == 8.0f &&
			failed_left_normals[index].z == 9.0f);
		SILK_TEST_CHECK(failed_right_normals[index].x == 7.0f &&
			failed_right_normals[index].y == 8.0f &&
			failed_right_normals[index].z == 9.0f);
	}

	for (index = 0u; index < 5u; ++index)
	{
		left_normals_before[index] = left_normals[index];
		right_normals_before[index] = right_normals[index];
	}
	for (index = 0u; index < 15u; ++index)
	{
		invalid_indices[index] = indices[index];
	}
	invalid_indices[0] = 99u;
	invalid_right_mesh = right_mesh;
	invalid_right_mesh.indices = invalid_indices;
	SILK_TEST_CHECK(!silk_geometry_build_rise_stitch_graph(
		&left_mesh, &invalid_right_mesh, &failed_graph));
	SILK_TEST_CHECK(failed_graph.left_rise_ids == NULL &&
		failed_graph.right_rise_ids == NULL && failed_graph.nodes == NULL &&
		failed_graph.copies == NULL && failed_graph.adjacent_ids == NULL &&
		failed_graph.faces == NULL && failed_graph.node_count == 0u &&
		failed_graph.copy_count == 0u && failed_graph.adjacent_count == 0u &&
		failed_graph.face_count == 0u && failed_graph.joined_stitch_count == 0u);
	for (index = 0u; index < 5u; ++index)
	{
		SILK_TEST_CHECK(left_normals[index].x == left_normals_before[index].x &&
			left_normals[index].y == left_normals_before[index].y &&
			left_normals[index].z == left_normals_before[index].z);
		SILK_TEST_CHECK(right_normals[index].x == right_normals_before[index].x &&
			right_normals[index].y == right_normals_before[index].y &&
			right_normals[index].z == right_normals_before[index].z);
	}

	invalid_left_mesh = left_mesh;
	invalid_left_mesh.rest_positions = current_left_positions;
	current_left_positions[0].x = NAN;
	SILK_TEST_CHECK(!silk_geometry_build_rise_stitch_graph(
		&invalid_left_mesh, &right_mesh, &failed_graph));
	SILK_TEST_CHECK(failed_graph.left_rise_ids == NULL && failed_graph.nodes == NULL &&
		failed_graph.copies == NULL && failed_graph.adjacent_ids == NULL &&
		failed_graph.faces == NULL && failed_graph.node_count == 0u);
	for (index = 0u; index < 5u; ++index)
	{
		SILK_TEST_CHECK(left_normals[index].x == left_normals_before[index].x &&
			left_normals[index].y == left_normals_before[index].y &&
			left_normals[index].z == left_normals_before[index].z);
		SILK_TEST_CHECK(right_normals[index].x == right_normals_before[index].x &&
			right_normals[index].y == right_normals_before[index].y &&
			right_normals[index].z == right_normals_before[index].z);
	}
	current_left_positions[0] = left_positions[0];

	occupied_graph.joined_stitch_count = 17u;
	SILK_TEST_CHECK(!silk_geometry_build_rise_stitch_graph(
		&left_mesh, &right_mesh, &occupied_graph));
	SILK_TEST_CHECK(occupied_graph.joined_stitch_count == 17u &&
		occupied_graph.left_rise_ids == NULL && occupied_graph.nodes == NULL);

	silk_geometry_destroy_rise_stitch_graph(&graph);
	silk_geometry_destroy_rise_stitch_graph(&failed_graph);
	silk_geometry_destroy_rise_stitch_graph(&occupied_graph);
	silk_geometry_destroy_rise_stitch_graph(NULL);
	SILK_TEST_CHECK(graph.left_rise_ids == NULL && graph.right_rise_ids == NULL &&
		graph.nodes == NULL && graph.copies == NULL && graph.adjacent_ids == NULL &&
		graph.faces == NULL && graph.node_count == 0u &&
		graph.copy_count == 0u && graph.adjacent_count == 0u &&
		graph.face_count == 0u && graph.joined_stitch_count == 0u);
	return 1;
}


static int silk_test_skirt_fold_depth_normalization(
	const SilkProfileSet *profiles,
	const SilkSkirtCollisionHull *hull)
{
	static const double landmarks[2][3] = {
		{0.30, 0.196, -0.109},
		{0.50, 0.400, -0.012}
	};
	const double amount = 0.99;
	size_t sample_index;

	for (sample_index = 0u; sample_index < 2u; ++sample_index)
	{
		const double f = landmarks[sample_index][0];
		const double fold_phase = landmarks[sample_index][1];
		const double fold_sample = landmarks[sample_index][2];
		const double fold_depth = (fold_sample + 0.109) / 0.144;
		const double phase = f + amount * (fold_phase - f);
		const double base = phase / 18.0 * 6.283185307179586476925286766559;
		const double angle = base + 0.130 + 0.030 * sin(3.0 * base + 0.62) +
			0.017 * cos(5.0 * base);
		const double sx = sin(angle);
		const double cz = cos(angle);
		const double arc = 0.047 * sin(3.0 * angle + 0.45) +
			0.024 * sin(5.0 * angle - 1.1) + 0.013 * cos(8.0 * angle);
		double panel_fraction = (f - 0.29) / 0.71;
		double panel_sag;
		const double width = 1.123;
		const double depth = 0.700;
		const double ellipse_radius = hypot(width * sx, depth * cz);
		const double nx = width * sx / ellipse_radius;
		const double nz = depth * cz / ellipse_radius;
		const double hem_balance = -0.054 + 0.015 * (1.0 - cz) +
			0.008 * sx * sx;
		double y;
		const double gutter = ellipse_radius - 0.099 * amount;
		const double lip = 0.128 * amount *
			(0.94 + 0.06 * sin(base * 3.0 + 0.4));
		float hanging;
		double support;
		double valley;
		double available;
		double separation;
		double expected_radius;
		SilkVec3 actual;

		if (panel_fraction < 0.0)
			panel_fraction = 0.0;
		else if (panel_fraction > 1.0)
			panel_fraction = 1.0;
		panel_sag = -0.032 * pow(
			sin(3.14159265358979323846 * panel_fraction), 2.0);
		y = 2.978 + 0.56 * arc + 0.68 * panel_sag +
			0.012 * (1.0 - fold_depth) + hem_balance;
		SILK_TEST_CHECK(silk_skirt_sample_collision_hull(
			hull, (float)nx, (float)y,
			(float)(hull->center_z + nz), 1, &hanging));
		support = (double)hanging + 0.023;
		valley = 0.5 * (gutter + support +
			hypot(gutter - support, 0.035));
		available = ellipse_radius + 0.023 * amount - valley;
		separation = fmin(lip, fmax(0.034 * amount, available));
		expected_radius = valley + separation * fold_depth;

		SILK_TEST_CHECK(silk_skirt_sample_fitted_pleat(
			profiles, hull, (float)(f / 18.0), 0.0f, &actual));
		SILK_TEST_CHECK(silk_test_near(
			actual.x, (float)(nx * expected_radius), 3.0e-5f));
		SILK_TEST_CHECK(silk_test_near(actual.y, (float)y, 3.0e-5f));
		SILK_TEST_CHECK(silk_test_near(
			actual.z, (float)(hull->center_z + nz * expected_radius), 3.0e-5f));
	}
	return 1;
}

static int silk_test_skirt_hull_row_bounds_conservative(
	const SilkSkirtCollisionHull *hull)
{
	const double height_step =
		((double)SILK_SKIRT_HULL_MAX_Y - (double)SILK_SKIRT_HULL_MIN_Y) /
		(double)SILK_SKIRT_HULL_ROWS;
	const double tau = 6.283185307179586476925286766559;
	size_t row;
	size_t column;
	size_t height_sample;

	SILK_TEST_CHECK(hull != NULL && hull->initialized == 1);
	SILK_TEST_CHECK(hull->row_max_radius != NULL);
	for (row = 0u; row < (size_t)SILK_SKIRT_HULL_ROWS; ++row)
	{
		const double support_bound = fmax(
			(double)hull->row_max_radius[row],
			(double)hull->row_max_radius[row + 1u]);
		for (height_sample = 1u; height_sample <= 3u; ++height_sample)
		{
			const float y = (float)(
				(double)SILK_SKIRT_HULL_MIN_Y +
				height_step * ((double)row + (double)height_sample * 0.25));
			for (column = 0u;
				column < (size_t)SILK_SKIRT_HULL_COLUMNS;
				column += 7u)
			{
				const double angle = ((double)column + 0.375) * tau /
					(double)SILK_SKIRT_HULL_COLUMNS;
				const float x = (float)sin(angle);
				const float z = (float)((double)hull->center_z + cos(angle));
				float exact_radius = -1.0f;

				SILK_TEST_CHECK(silk_skirt_sample_collision_hull(
					hull, x, y, z, 0, &exact_radius));
				SILK_TEST_CHECK((double)exact_radius <= support_bound + 2.0e-5);
			}
		}
	}
	return 1;
}

static int silk_test_skirt_collision_parallel_equivalence(
	SilkSkirtSimulation *serial_simulation,
	SilkSkirtSimulation *parallel_simulation,
	const SilkSkirtCollisionHull *hull)
{
	const SilkSkirtStockingPull wake = {
		0, {0.0f, 3.3f, 0.0f}, {0.0f, 0.0f, 0.0f}
	};
	int worker_pool_stopped = 0;
	int worker_pool_restored = 1;
	int success = 0;
	size_t node;

	if (serial_simulation == NULL || parallel_simulation == NULL ||
		hull == NULL || serial_simulation->initialized != 1 ||
		parallel_simulation->initialized != 1 ||
		serial_simulation->node_count != parallel_simulation->node_count)
		return 0;

	if (!silk_skirt_reset(serial_simulation) ||
		!silk_skirt_reset(parallel_simulation))
		goto cleanup;

	/* First run uses the job system's caller-thread fallback as the reference. */
	silk_jobs_shutdown();
	worker_pool_stopped = 1;
	if (!silk_skirt_step_cpu_reference(
			serial_simulation, hull, &wake, 0.0, 0.0f))
		goto cleanup;

	worker_pool_restored = silk_jobs_init(2u);
	if (worker_pool_restored)
		worker_pool_stopped = 0;
	if (!worker_pool_restored ||
		!silk_skirt_step_cpu_reference(
			parallel_simulation, hull, &wake, 0.0, 0.0f))
		goto cleanup;

	if (serial_simulation->awake != parallel_simulation->awake ||
		serial_simulation->dirty != parallel_simulation->dirty ||
		serial_simulation->last_gust_cycle != parallel_simulation->last_gust_cycle ||
		serial_simulation->wind_x != parallel_simulation->wind_x ||
		serial_simulation->wind_z != parallel_simulation->wind_z)
		goto cleanup;

	for (node = 0u; node < serial_simulation->node_count; ++node)
	{
		const SilkVec3 serial_position = serial_simulation->positions[node];
		const SilkVec3 parallel_position = parallel_simulation->positions[node];
		const SilkVec3 serial_previous = serial_simulation->previous_positions[node];
		const SilkVec3 parallel_previous = parallel_simulation->previous_positions[node];

		if (serial_position.x != parallel_position.x ||
			serial_position.y != parallel_position.y ||
			serial_position.z != parallel_position.z ||
			serial_previous.x != parallel_previous.x ||
			serial_previous.y != parallel_previous.y ||
			serial_previous.z != parallel_previous.z)
			goto cleanup;
	}

	success = 1;

cleanup:
	if (worker_pool_stopped)
	{
		worker_pool_restored = silk_jobs_init(2u);
		if (worker_pool_restored)
			worker_pool_stopped = 0;
	}
	if (!worker_pool_stopped)
	{
		if (!silk_skirt_reset(serial_simulation) ||
			!silk_skirt_reset(parallel_simulation))
			success = 0;
	}
	return success && worker_pool_restored;
}


static int silk_test_skirt_bounds_match_serial_reference(
	const SilkGeometryMesh *mesh)
{
	double minimum[3] = {DBL_MAX, DBL_MAX, DBL_MAX};
	double maximum[3] = {-DBL_MAX, -DBL_MAX, -DBL_MAX};
	double center[3];
	double radius_squared = 0.0;
	double radius;
	float expected_radius;
	size_t vertex_index;

	if (mesh == NULL || mesh->positions == NULL || mesh->vertex_count == 0u)
		return 0;
	for (vertex_index = 0u; vertex_index < mesh->vertex_count; ++vertex_index)
	{
		const SilkVec3 point = mesh->positions[vertex_index];
		const double coordinates[3] = {
			(double)point.x, (double)point.y, (double)point.z
		};
		size_t axis;

		for (axis = 0u; axis < 3u; ++axis)
		{
			if (!isfinite(coordinates[axis]))
				return 0;
			minimum[axis] = fmin(minimum[axis], coordinates[axis]);
			maximum[axis] = fmax(maximum[axis], coordinates[axis]);
		}
	}
	for (vertex_index = 0u; vertex_index < 3u; ++vertex_index)
	{
		center[vertex_index] =
			0.5 * (minimum[vertex_index] + maximum[vertex_index]);
		if (!isfinite(center[vertex_index]) ||
			fabs(center[vertex_index]) > (double)FLT_MAX)
			return 0;
	}
	{
		const SilkVec3 expected_center = {
			(float)center[0], (float)center[1], (float)center[2]
		};
		if (mesh->bounds_center.x != expected_center.x ||
			mesh->bounds_center.y != expected_center.y ||
			mesh->bounds_center.z != expected_center.z)
			return 0;
		center[0] = (double)expected_center.x;
		center[1] = (double)expected_center.y;
		center[2] = (double)expected_center.z;
	}

	for (vertex_index = 0u; vertex_index < mesh->vertex_count; ++vertex_index)
	{
		const SilkVec3 point = mesh->positions[vertex_index];
		const double dx = (double)point.x - center[0];
		const double dy = (double)point.y - center[1];
		const double dz = (double)point.z - center[2];
		const double distance_squared = dx * dx + dy * dy + dz * dz;

		if (!isfinite(distance_squared))
			return 0;
		radius_squared = fmax(radius_squared, distance_squared);
	}
	radius = sqrt(radius_squared);
	if (!isfinite(radius) || radius > (double)FLT_MAX)
		return 0;
	expected_radius = (float)radius;
	if ((double)expected_radius < radius)
		expected_radius = nextafterf(expected_radius, INFINITY);
	return mesh->bounds_radius == expected_radius;
}

static int silk_test_skirt_direct_drag(
	SilkSkirtSimulation *simulation,
	const SilkSkirtCollisionHull *hull)
{
	SilkSkirtDrag drag = {0};
	SilkSkirtDrag invalid_drag = {0};
	SilkRendererPick pick = {0};
	SilkRendererPick invalid_pick;
	SilkCamera camera = {0};
	const SilkBodyTransform identity = {0.0f, 0.0f};
	size_t corner;
	size_t pin_index;
	size_t column;
	int moved = 0;

	if (simulation == NULL || hull == NULL ||
		!silk_camera_initialize(&camera) ||
		simulation->render_mesh.indices == NULL ||
		simulation->render_mesh.positions == NULL ||
		simulation->render_mesh.index_count < 3u)
		return 0;

	pick.disposition = SILK_RENDERER_PICK_DISPOSITION_BLOCKED;
	pick.surface = SILK_RENDERER_PICK_SURFACE_SKIRT;
	pick.triangle_index = 0u;
	pick.barycentric[0] = 0.6f;
	pick.barycentric[1] = 0.3f;
	pick.barycentric[2] = 0.1f;
	for (corner = 0u; corner < 3u; ++corner)
	{
		const uint32_t vertex = simulation->render_mesh.indices[corner];
		const SilkVec3 point = simulation->render_mesh.positions[vertex];

		pick.vertex_indices[corner] = vertex;
		pick.position.x += point.x * pick.barycentric[corner];
		pick.position.y += point.y * pick.barycentric[corner];
		pick.position.z += point.z * pick.barycentric[corner];
	}
	invalid_pick = pick;
	invalid_pick.barycentric[1] = NAN;
	SILK_TEST_CHECK(!silk_skirt_begin_drag(
		simulation, &invalid_pick, camera.forward, &identity, &invalid_drag));
	SILK_TEST_CHECK(invalid_drag.initialized == 0 &&
		invalid_drag.pins == NULL && invalid_drag.pin_count == 0u);

	SILK_TEST_CHECK(silk_skirt_begin_drag(
		simulation, &pick, camera.forward, &identity, &drag));
	SILK_TEST_CHECK(drag.initialized == 1 && drag.held == 1);
	SILK_TEST_CHECK(drag.pins != NULL && drag.pin_count > 0u);
	for (pin_index = 0u; pin_index < drag.pin_count; ++pin_index)
	{
		const SilkSkirtDragPin *pin = &drag.pins[pin_index];
		SILK_TEST_CHECK((size_t)pin->node_index < simulation->node_count);
		SILK_TEST_CHECK(pin->weight > 0.0f && pin->weight <= 0.70f);
	}

	SILK_TEST_CHECK(silk_skirt_update_drag_target(
		&camera, 740.0f, 450.0f, 1280.0f, 900.0f,
		&identity, &drag));
	SILK_TEST_CHECK(isfinite(drag.raw_delta_length) &&
		isfinite(drag.tension) && drag.tension >= 0.0f &&
		drag.tension <= 0.99f);
	drag.target_body_local = (SilkVec3){0.035f, 0.020f, -0.018f};
	SILK_TEST_CHECK(silk_skirt_step_cpu_reference_with_drag(
		simulation, hull, NULL, &drag, 0.0, 0.0f));

	for (pin_index = 0u; pin_index < drag.pin_count; ++pin_index)
	{
		const size_t node = (size_t)drag.pins[pin_index].node_index;
		const SilkVec3 current = simulation->positions[node];
		const SilkVec3 anchor = drag.pins[pin_index].anchor_position;
		if (fabs((double)current.x - (double)anchor.x) > 1.0e-8 ||
			fabs((double)current.y - (double)anchor.y) > 1.0e-8 ||
			fabs((double)current.z - (double)anchor.z) > 1.0e-8)
			moved = 1;
	}
	SILK_TEST_CHECK(moved != 0);
	SILK_TEST_CHECK(simulation->awake > 3.08 && simulation->awake < 3.10);

	/* A repeated, near-limit pull must preserve a finite renderable skirt mesh. */
	drag.target_body_local = (SilkVec3){-0.42f, 0.18f, 0.49f};
	for (pin_index = 0u; pin_index < 8u; ++pin_index)
		SILK_TEST_CHECK(silk_skirt_step_cpu_reference_with_drag(
			simulation, hull, NULL, &drag, 0.0, 0.0f));
	SILK_TEST_CHECK(silk_skirt_flush_render_mesh(simulation, hull));
	{
		const SilkVec3 center = simulation->render_mesh.bounds_center;
		const double radius = (double)simulation->render_mesh.bounds_radius;
		SILK_TEST_CHECK(silk_math_is_finite_float(center.x) &&
			silk_math_is_finite_float(center.y) &&
			silk_math_is_finite_float(center.z) &&
			isfinite(radius) && radius > 0.0);
		SILK_TEST_CHECK(silk_test_skirt_bounds_match_serial_reference(
			&simulation->render_mesh));
	}
	for (pin_index = 0u;
		pin_index < simulation->render_mesh.vertex_count;
		++pin_index)
	{
		const SilkVec3 point = simulation->render_mesh.positions[pin_index];
		const SilkVec3 normal = simulation->render_mesh.normals[pin_index];
		const SilkVec3 center = simulation->render_mesh.bounds_center;
		const double normal_length = hypot(
			hypot((double)normal.x, (double)normal.y), (double)normal.z);
		const double bounds_distance = hypot(
			hypot((double)point.x - (double)center.x,
				(double)point.y - (double)center.y),
			(double)point.z - (double)center.z);
		SILK_TEST_CHECK(silk_math_is_finite_float(point.x) &&
			silk_math_is_finite_float(point.y) &&
			silk_math_is_finite_float(point.z));
		SILK_TEST_CHECK(silk_math_is_finite_float(normal.x) &&
			silk_math_is_finite_float(normal.y) &&
			silk_math_is_finite_float(normal.z) &&
			(normal_length == 0.0 || fabs(normal_length - 1.0) <= 1.0e-5));
		SILK_TEST_CHECK(isfinite(bounds_distance) &&
			bounds_distance <= (double)simulation->render_mesh.bounds_radius + 1.0e-6);
	}
	{
		const SilkGeometryMesh *hem_mesh = &simulation->hem_facing_mesh;
		const size_t stride = (size_t)SILK_SKIRT_RENDER_STRIDE;
		const SilkVec3 bounds_center = hem_mesh->bounds_center;
		const double bounds_radius = (double)hem_mesh->bounds_radius;
		size_t row;

		SILK_TEST_CHECK(hem_mesh->positions != NULL &&
			hem_mesh->normals != NULL && hem_mesh->uvs != NULL &&
			hem_mesh->vertex_count == (size_t)SILK_SKIRT_HEM_VERTEX_COUNT &&
			silk_math_is_finite_float(bounds_center.x) &&
			silk_math_is_finite_float(bounds_center.y) &&
			silk_math_is_finite_float(bounds_center.z) &&
			isfinite(bounds_radius) && bounds_radius > 0.0);
		SILK_TEST_CHECK(silk_test_skirt_bounds_match_serial_reference(hem_mesh));
		for (row = 0u; row < (size_t)SILK_SKIRT_HEM_TURN_COUNT; ++row)
		{
			const size_t first_vertex = row * stride;
			const float row_v = hem_mesh->uvs[first_vertex * 2u + 1u];
			size_t column;

			SILK_TEST_CHECK(silk_math_is_finite_float(row_v));
			for (column = 0u; column < stride; ++column)
			{
				const size_t vertex = first_vertex + column;
				const SilkVec3 point = hem_mesh->positions[vertex];
				const SilkVec3 normal = hem_mesh->normals[vertex];
				const double normal_length = hypot(
					hypot((double)normal.x, (double)normal.y), (double)normal.z);
				const double bounds_distance = hypot(
					hypot((double)point.x - (double)bounds_center.x,
					(double)point.y - (double)bounds_center.y),
				(double)point.z - (double)bounds_center.z);

				SILK_TEST_CHECK(silk_math_is_finite_float(point.x) &&
					silk_math_is_finite_float(point.y) &&
					silk_math_is_finite_float(point.z) &&
					silk_math_is_finite_float(normal.x) &&
					silk_math_is_finite_float(normal.y) &&
					silk_math_is_finite_float(normal.z) &&
					(normal_length == 0.0 || fabs(normal_length - 1.0) <= 1.0e-5) &&
					isfinite(bounds_distance) &&
					bounds_distance <= bounds_radius + 1.0e-6 &&
					silk_math_is_finite_float(hem_mesh->uvs[vertex * 2u]) &&
					silk_math_is_finite_float(hem_mesh->uvs[vertex * 2u + 1u]));
				SILK_TEST_CHECK(hem_mesh->uvs[vertex * 2u + 1u] == row_v);
			}
		}
	}
	{
		const double full_turn = 6.283185307179586476925286766559;
		const double half_turn = full_turn * 0.5;
		double first_angle = 0.0;
		double previous_angle = 0.0;
		double unwrapped_angle = 0.0;

		for (column = 0u; column < (size_t)SILK_SKIRT_RENDER_COLUMNS; ++column)
		{
			const SilkVec3 point = simulation->render_mesh.positions[column];
			const double angle = atan2(
				(double)point.x,
				(double)point.z - (double)hull->center_z);

			SILK_TEST_CHECK(isfinite(angle));
			if (column == 0u)
			{
				first_angle = angle;
				previous_angle = angle;
				unwrapped_angle = angle;
				continue;
			}

			{
				double angular_step = angle - previous_angle;
				if (angular_step < -half_turn)
					angular_step += full_turn;
				else if (angular_step > half_turn)
					angular_step -= full_turn;

				if (!(isfinite(angular_step) && angular_step > 0.0))
				{
					fprintf(stderr,
						"skirt hem angular order failure: column=%zu step=%.17g previous=%.17g current=%.17g\n",
						column, angular_step, previous_angle, angle);
					SILK_TEST_CHECK(0);
				}
				unwrapped_angle += angular_step;
			}
			previous_angle = angle;
		}
		{
			const double seam_gap = first_angle + full_turn - unwrapped_angle;
			if (!(isfinite(seam_gap) && seam_gap > 0.0))
			{
				fprintf(stderr,
					"skirt hem angular seam order failure: gap=%.17g\n",
					seam_gap);
				SILK_TEST_CHECK(0);
			}
		}
	}
	SILK_TEST_CHECK(silk_skirt_end_drag(simulation, &drag));
	SILK_TEST_CHECK(drag.initialized == 0 &&
		drag.pins == NULL && drag.pin_count == 0u);
	SILK_TEST_CHECK(simulation->awake >= 3.10);
	return 1;
}

static int silk_test_skirt_collision_hull(void)
{
	SilkProfileSet profiles = {0};
	SilkArchOffsetLookup arch_offsets = {0};
	const SilkVec3 briefs_positions[3] = {
		{-4.0f, 3.45f, 2.452f},
		{4.0f, 3.45f, 2.452f},
		{0.0f, 4.39f, 2.452f}
	};
	const SilkVec3 left_positions[3] = {
		{-0.92f, 3.45f, -0.30f},
		{-0.18f, 3.45f, -0.36f},
		{-0.55f, 4.39f, 0.46f}
	};
	const SilkVec3 right_positions[3] = {
		{0.18f, 3.45f, -0.36f},
		{0.92f, 3.45f, -0.30f},
		{0.55f, 4.39f, 0.46f}
	};
	const uint32_t indices[3] = {0u, 1u, 2u};
	uint32_t invalid_indices[3] = {0u, 1u, 9u};
	SilkGeometryMesh briefs = {0};
	SilkGeometryMesh invalid_briefs = {0};
	SilkStockingMesh left_stocking = {0};
	SilkStockingMesh right_stocking = {0};
	SilkSkirtCollisionHull hull = {0};
	SilkSkirtCollisionHull failed_hull = {0};
	SilkSkirtCollisionHull occupied_hull = {0};
	const size_t sample_row = 72u;
	const size_t sample_offset =
		sample_row * (size_t)SILK_SKIRT_HULL_STRIDE;
	const double height_step =
		((double)SILK_SKIRT_HULL_MAX_Y - (double)SILK_SKIRT_HULL_MIN_Y) /
		(double)SILK_SKIRT_HULL_ROWS;
	const float sample_y = (float)((double)SILK_SKIRT_HULL_MIN_Y +
		height_step * (double)sample_row);
	float collision_sample_before = -1.0f;
	float pattern_sample = -1.0f;
	float collision_sample_after = -1.0f;
	float collision_sample_cleared = -1.0f;
	float untouched_sample = -1.0f;
	float sentinel = -123.0f;
	float deposit_radius;
	SilkSkirtRestGeometry rest_geometry = {0};
	SilkSkirtRestGeometry failed_rest_geometry = {0};
	SilkSkirtRestGeometry occupied_rest_geometry = {0};
	SilkSkirtSimulation simulation = {0};
	SilkSkirtSimulation repeated_simulation = {0};
	SilkSkirtSimulation failed_simulation = {0};
	SilkSkirtSimulation occupied_simulation = {0};
	SilkSkirtStockingPull stocking_pull = {
		0, {0.0f, 3.3f, 0.0f}, {0.02f, 0.015f, -0.01f}
	};
	int simulation_moved;
	int repeated_simulation_initialized;
	SilkVec3 fitted_start = {0.0f, 0.0f, 0.0f};
	SilkVec3 fitted_end = {0.0f, 0.0f, 0.0f};
	SilkVec3 fitted_sample = {0.0f, 0.0f, 0.0f};
	SilkVec3 fitted_sentinel = {91.0f, 92.0f, 93.0f};
	size_t row;
	size_t column;
	size_t vertex_index;
	size_t simulation_index;
	size_t shell_row;
	size_t shell_column;

	SILK_TEST_CHECK(silk_profile_initialize(&profiles));
	SILK_TEST_CHECK(silk_geometry_prepare_arch_offsets(&profiles, &arch_offsets));

	briefs.positions = (SilkVec3 *)briefs_positions;
	briefs.indices = (uint32_t *)indices;
	briefs.vertex_count = 3u;
	briefs.index_count = 3u;
	briefs.side = 0;

	left_stocking.rest_positions = (SilkVec3 *)left_positions;
	left_stocking.indices = (uint32_t *)indices;
	left_stocking.vertex_count = 3u;
	left_stocking.index_count = 3u;
	left_stocking.side = -1;

	right_stocking.rest_positions = (SilkVec3 *)right_positions;
	right_stocking.indices = (uint32_t *)indices;
	right_stocking.vertex_count = 3u;
	right_stocking.index_count = 3u;
	right_stocking.side = 1;

	SILK_TEST_CHECK(silk_skirt_build_collision_hull(
		&profiles, &arch_offsets, &briefs,
		&left_stocking, &right_stocking, &hull));
	SILK_TEST_CHECK(hull.initialized == 1);
	SILK_TEST_CHECK(hull.sample_count == (size_t)SILK_SKIRT_HULL_SAMPLE_COUNT);
	SILK_TEST_CHECK(hull.radii != NULL && hull.hanging != NULL && hull.contact != NULL);
	SILK_TEST_CHECK(hull.base_row_max_radius != NULL &&
		hull.row_max_radius != NULL);
	SILK_TEST_CHECK(hull.center_z == SILK_SKIRT_HULL_CENTER_Z);
	SILK_TEST_CHECK(silk_test_skirt_fold_depth_normalization(&profiles, &hull));
	SILK_TEST_CHECK(hull.radii[120u * (size_t)SILK_SKIRT_HULL_STRIDE] > 2.49f);

	for (row = 0u; row <= (size_t)SILK_SKIRT_HULL_ROWS; ++row)
	{
		const size_t row_offset = row * (size_t)SILK_SKIRT_HULL_STRIDE;
		float expected_row_maximum = 0.0f;

		SILK_TEST_CHECK(hull.radii[row_offset] ==
			hull.radii[row_offset + (size_t)SILK_SKIRT_HULL_COLUMNS]);
		SILK_TEST_CHECK(hull.hanging[row_offset] ==
			hull.hanging[row_offset + (size_t)SILK_SKIRT_HULL_COLUMNS]);
		SILK_TEST_CHECK(hull.contact[row_offset] ==
			hull.contact[row_offset + (size_t)SILK_SKIRT_HULL_COLUMNS]);

		for (column = 0u; column <= (size_t)SILK_SKIRT_HULL_COLUMNS; ++column)
		{
			const size_t offset = row_offset + column;

			SILK_TEST_CHECK(silk_math_is_finite_float(hull.radii[offset]));
			SILK_TEST_CHECK(hull.radii[offset] > 0.0f);
			SILK_TEST_CHECK(silk_math_is_finite_float(hull.hanging[offset]));
			SILK_TEST_CHECK(hull.hanging[offset] >= hull.radii[offset]);
			SILK_TEST_CHECK(hull.contact[offset] == 0.0f);
			if (column < (size_t)SILK_SKIRT_HULL_COLUMNS &&
				hull.radii[offset] > expected_row_maximum)
			{
				expected_row_maximum = hull.radii[offset];
			}

			if (row < (size_t)SILK_SKIRT_HULL_ROWS)
			{
				const double angle = (double)column *
					6.283185307179586476925286766559 /
					(double)SILK_SKIRT_HULL_COLUMNS;
				const double slope = 0.052 + 0.036 * fabs(sin(angle));
				const double expected = fmax(
					(double)hull.radii[offset],
					(double)hull.hanging[offset + (size_t)SILK_SKIRT_HULL_STRIDE] +
						slope * height_step);

				SILK_TEST_CHECK(silk_test_near(
					hull.hanging[offset], (float)expected, 2.0e-6f));
			}
		}
		SILK_TEST_CHECK(hull.base_row_max_radius[row] == expected_row_maximum);
		SILK_TEST_CHECK(hull.row_max_radius[row] == expected_row_maximum);
	}
	SILK_TEST_CHECK(silk_test_skirt_hull_row_bounds_conservative(&hull));

	SILK_TEST_CHECK(silk_skirt_sample_collision_hull(
		&hull, 0.0f, sample_y,
		SILK_SKIRT_HULL_CENTER_Z + hull.radii[sample_offset],
		0, &collision_sample_before));
	SILK_TEST_CHECK(silk_test_near(
		collision_sample_before, hull.radii[sample_offset], 3.0e-4f));
	SILK_TEST_CHECK(silk_skirt_sample_collision_hull(
		&hull, 0.0f, sample_y,
		SILK_SKIRT_HULL_CENTER_Z + hull.radii[sample_offset],
		1, &pattern_sample));
	SILK_TEST_CHECK(silk_test_near(
		pattern_sample, hull.hanging[sample_offset], 3.0e-4f));

	SILK_TEST_CHECK(silk_skirt_sample_collision_hull(
		&hull, 0.0f, SILK_SKIRT_HULL_MIN_Y - 10.0f,
		SILK_SKIRT_HULL_CENTER_Z + hull.radii[0u],
		0, &untouched_sample));
	SILK_TEST_CHECK(silk_test_near(untouched_sample, hull.radii[0u], 3.0e-4f));

	SILK_TEST_CHECK(silk_skirt_deposit_collision_contact(
		&hull, 0.0f, sample_y, SILK_SKIRT_HULL_CENTER_Z));
	SILK_TEST_CHECK(silk_skirt_sample_collision_hull(
		&hull, 0.0f, sample_y,
		SILK_SKIRT_HULL_CENTER_Z + hull.radii[sample_offset],
		0, &untouched_sample));
	SILK_TEST_CHECK(silk_test_near(
		untouched_sample, collision_sample_before, 3.0e-4f));

	deposit_radius = hull.row_max_radius[sample_row] + 0.08f;
	{
		const float base_row_maximum = hull.base_row_max_radius[sample_row];
		SILK_TEST_CHECK(silk_skirt_deposit_collision_contact(
			&hull, 0.0f, sample_y, SILK_SKIRT_HULL_CENTER_Z + deposit_radius));
		SILK_TEST_CHECK(hull.row_max_radius[sample_row] > base_row_maximum);
	}
	SILK_TEST_CHECK(hull.contact[sample_offset] > 0.0f);
	SILK_TEST_CHECK(hull.contact[sample_offset] ==
		hull.contact[sample_offset + (size_t)SILK_SKIRT_HULL_COLUMNS]);
	SILK_TEST_CHECK(silk_skirt_sample_collision_hull(
		&hull, 0.0f, sample_y,
		SILK_SKIRT_HULL_CENTER_Z + deposit_radius,
		0, &collision_sample_after));
	SILK_TEST_CHECK(collision_sample_after > collision_sample_before);
	SILK_TEST_CHECK(silk_test_skirt_hull_row_bounds_conservative(&hull));
	SILK_TEST_CHECK(silk_skirt_deposit_collision_contact(
		&hull, 0.0f, SILK_SKIRT_HULL_MIN_Y - 0.01f, 0.0f));
	SILK_TEST_CHECK(silk_skirt_deposit_collision_contact(
		&hull, 0.0f, SILK_SKIRT_HULL_MAX_Y + 0.01f, 0.0f));

	SILK_TEST_CHECK(silk_skirt_clear_collision_contact(&hull));
	SILK_TEST_CHECK(hull.contact[sample_offset] == 0.0f);
	for (row = 0u; row <= (size_t)SILK_SKIRT_HULL_ROWS; ++row)
		SILK_TEST_CHECK(hull.row_max_radius[row] == hull.base_row_max_radius[row]);
	SILK_TEST_CHECK(silk_test_skirt_hull_row_bounds_conservative(&hull));
	SILK_TEST_CHECK(silk_skirt_sample_collision_hull(
		&hull, 0.0f, sample_y,
		SILK_SKIRT_HULL_CENTER_Z + deposit_radius,
		0, &collision_sample_cleared));
	SILK_TEST_CHECK(silk_test_near(
		collision_sample_cleared, collision_sample_before, 3.0e-4f));
	SILK_TEST_CHECK(!silk_skirt_sample_collision_hull(
		&hull, NAN, sample_y, SILK_SKIRT_HULL_CENTER_Z, 0, &sentinel));
	SILK_TEST_CHECK(sentinel == -123.0f);

	SILK_TEST_CHECK(silk_skirt_sample_fitted_pleat(
		&profiles, &hull, 0.0f, 0.0f, &fitted_start));
	SILK_TEST_CHECK(silk_skirt_sample_fitted_pleat(
		&profiles, &hull, 1.0f, 0.0f, &fitted_end));
	SILK_TEST_CHECK(silk_test_near(fitted_start.x, fitted_end.x, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(fitted_start.y, fitted_end.y, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(fitted_start.z, fitted_end.z, 2.0e-6f));
	SILK_TEST_CHECK(!silk_skirt_sample_fitted_pleat(
		&profiles, &hull, -0.01f, 0.5f, &fitted_sentinel));
	SILK_TEST_CHECK(fitted_sentinel.x == 91.0f &&
		fitted_sentinel.y == 92.0f && fitted_sentinel.z == 93.0f);
	SILK_TEST_CHECK(!silk_skirt_sample_fitted_pleat(
		&profiles, &hull, 0.5f, 1.01f, &fitted_sentinel));
	SILK_TEST_CHECK(!silk_skirt_sample_fitted_pleat(
		&profiles, &hull, 0.5f, 0.5f, NULL));

	SILK_TEST_CHECK(silk_skirt_build_rest_geometry(
		&profiles, &hull, &rest_geometry));
	SILK_TEST_CHECK(rest_geometry.initialized == 1);
	SILK_TEST_CHECK(rest_geometry.render_mesh.side == 0);
	SILK_TEST_CHECK(rest_geometry.render_mesh.vertex_count ==
		(size_t)SILK_SKIRT_RENDER_VERTEX_COUNT);
	SILK_TEST_CHECK(rest_geometry.render_mesh.index_count ==
		(size_t)SILK_SKIRT_RENDER_INDEX_COUNT);
	SILK_TEST_CHECK(rest_geometry.render_vertex_count ==
		(size_t)SILK_SKIRT_RENDER_VERTEX_COUNT);
	SILK_TEST_CHECK(rest_geometry.simulation_node_count ==
		(size_t)SILK_SKIRT_SIMULATION_NODE_COUNT);
	SILK_TEST_CHECK(rest_geometry.render_mesh.positions != NULL &&
		rest_geometry.render_mesh.normals != NULL &&
		rest_geometry.render_mesh.uvs != NULL &&
		rest_geometry.render_mesh.indices != NULL);
	SILK_TEST_CHECK(rest_geometry.simulation_rest_positions != NULL &&
		rest_geometry.render_node_ids != NULL &&
		rest_geometry.render_node_weights != NULL &&
		rest_geometry.render_clearance != NULL);
	SILK_TEST_CHECK(rest_geometry.render_mesh.uvs[0] == 0.0f &&
		rest_geometry.render_mesh.uvs[1] == 0.0f);
	SILK_TEST_CHECK(rest_geometry.waistband_mesh.vertex_count ==
		(size_t)SILK_SKIRT_WAISTBAND_VERTEX_COUNT);
	SILK_TEST_CHECK(rest_geometry.waistband_mesh.index_count ==
		(size_t)SILK_SKIRT_WAISTBAND_INDEX_COUNT);
	SILK_TEST_CHECK(rest_geometry.waistband_mesh.side == 0);
	SILK_TEST_CHECK(rest_geometry.waistband_mesh.positions != NULL &&
		rest_geometry.waistband_mesh.normals != NULL &&
		rest_geometry.waistband_mesh.uvs != NULL &&
		rest_geometry.waistband_mesh.indices != NULL);
	SILK_TEST_CHECK(rest_geometry.hem_facing_mesh.vertex_count ==
		(size_t)SILK_SKIRT_HEM_VERTEX_COUNT);
	SILK_TEST_CHECK(rest_geometry.hem_facing_mesh.index_count ==
		(size_t)SILK_SKIRT_HEM_INDEX_COUNT);
	SILK_TEST_CHECK(rest_geometry.hem_facing_mesh.side == 0);
	SILK_TEST_CHECK(rest_geometry.hem_facing_mesh.positions != NULL &&
		rest_geometry.hem_facing_mesh.normals != NULL &&
		rest_geometry.hem_facing_mesh.uvs != NULL &&
		rest_geometry.hem_facing_mesh.indices != NULL);

	SILK_TEST_CHECK(rest_geometry.render_mesh.uvs[
		((size_t)SILK_SKIRT_RENDER_VERTEX_COUNT - 1u) * 2u] == 1.0f &&
		rest_geometry.render_mesh.uvs[
		((size_t)SILK_SKIRT_RENDER_VERTEX_COUNT - 1u) * 2u + 1u] == 1.0f);

	for (row = 0u; row <= (size_t)SILK_SKIRT_RENDER_ROWS; ++row)
	{
		const size_t first = row * (size_t)SILK_SKIRT_RENDER_STRIDE;
		const size_t last = first + (size_t)SILK_SKIRT_RENDER_COLUMNS;
		const SilkVec3 first_point = rest_geometry.render_mesh.positions[first];
		const SilkVec3 last_point = rest_geometry.render_mesh.positions[last];
		const SilkVec3 first_normal = rest_geometry.render_mesh.normals[first];
		const SilkVec3 last_normal = rest_geometry.render_mesh.normals[last];

		SILK_TEST_CHECK(silk_test_near(first_point.x, last_point.x, 2.0e-6f));
		SILK_TEST_CHECK(silk_test_near(first_point.y, last_point.y, 2.0e-6f));
		SILK_TEST_CHECK(silk_test_near(first_point.z, last_point.z, 2.0e-6f));
		SILK_TEST_CHECK(silk_test_near(first_normal.x, last_normal.x, 1.0e-7f));
		SILK_TEST_CHECK(silk_test_near(first_normal.y, last_normal.y, 1.0e-7f));
		SILK_TEST_CHECK(silk_test_near(first_normal.z, last_normal.z, 1.0e-7f));
	}

	for (vertex_index = 0u;
		vertex_index < rest_geometry.render_vertex_count;
		++vertex_index)
	{
		const SilkVec3 point = rest_geometry.render_mesh.positions[vertex_index];
		const SilkVec3 normal = rest_geometry.render_mesh.normals[vertex_index];
		const size_t map_offset =
			vertex_index * (size_t)SILK_SKIRT_RENDER_MAP_CORNER_COUNT;
		double weight_sum = 0.0;
		size_t corner;

		SILK_TEST_CHECK(silk_math_is_finite_float(point.x) &&
			silk_math_is_finite_float(point.y) &&
			silk_math_is_finite_float(point.z));
		SILK_TEST_CHECK(silk_math_is_finite_float(normal.x) &&
			silk_math_is_finite_float(normal.y) &&
			silk_math_is_finite_float(normal.z));
		SILK_TEST_CHECK(silk_math_is_finite_float(
			rest_geometry.render_clearance[vertex_index]));
		SILK_TEST_CHECK(rest_geometry.render_clearance[vertex_index] >= 0.0f);
		for (corner = 0u;
			corner < (size_t)SILK_SKIRT_RENDER_MAP_CORNER_COUNT;
			++corner)
		{
			const uint16_t node_id =
				rest_geometry.render_node_ids[map_offset + corner];
			const float weight =
				rest_geometry.render_node_weights[map_offset + corner];

			SILK_TEST_CHECK((size_t)node_id <
				rest_geometry.simulation_node_count);
			SILK_TEST_CHECK(silk_math_is_finite_float(weight));
			SILK_TEST_CHECK(weight >= -1.0e-7f && weight <= 1.0f + 1.0e-7f);
			weight_sum += (double)weight;
		}
		SILK_TEST_CHECK(fabs(weight_sum - 1.0) <= 2.0e-6);
	}

	for (vertex_index = 0u;
		vertex_index < rest_geometry.render_mesh.index_count;
		++vertex_index)
		SILK_TEST_CHECK((size_t)rest_geometry.render_mesh.indices[vertex_index] <
			rest_geometry.render_vertex_count);

	for (simulation_index = 0u;
		simulation_index < rest_geometry.simulation_node_count;
		++simulation_index)
	{
		const SilkVec3 point =
			rest_geometry.simulation_rest_positions[simulation_index];
		SILK_TEST_CHECK(silk_math_is_finite_float(point.x) &&
			silk_math_is_finite_float(point.y) &&
			silk_math_is_finite_float(point.z));
	}

	for (shell_column = 0u;
		shell_column <= (size_t)SILK_SKIRT_RENDER_COLUMNS;
		++shell_column)
	{
		const size_t skirt_top_index =
			(size_t)SILK_SKIRT_RENDER_ROWS *
			(size_t)SILK_SKIRT_RENDER_STRIDE + shell_column;
		const SilkVec3 skirt_top = rest_geometry.render_mesh.positions[skirt_top_index];
		const SilkVec3 waistband_top = rest_geometry.waistband_mesh.positions[shell_column];
		const SilkVec3 hem_bottom = rest_geometry.hem_facing_mesh.positions[shell_column];
		const size_t hem_top_index =
			(size_t)SILK_SKIRT_HEM_ROWS *
			(size_t)SILK_SKIRT_RENDER_STRIDE + shell_column;
		const SilkVec3 hem_top = rest_geometry.hem_facing_mesh.positions[hem_top_index];
		const SilkVec3 skirt_bottom = rest_geometry.render_mesh.positions[shell_column];

		SILK_TEST_CHECK(silk_test_near(waistband_top.x, skirt_top.x, 1.0e-7f));
		SILK_TEST_CHECK(silk_test_near(waistband_top.y, skirt_top.y, 1.0e-7f));
		SILK_TEST_CHECK(silk_test_near(waistband_top.z, skirt_top.z, 1.0e-7f));
		SILK_TEST_CHECK(silk_test_near(hem_bottom.x, skirt_bottom.x, 1.0e-7f));
		SILK_TEST_CHECK(silk_test_near(hem_bottom.y, skirt_bottom.y, 1.0e-7f));
		SILK_TEST_CHECK(silk_test_near(hem_bottom.z, skirt_bottom.z, 1.0e-7f));
		SILK_TEST_CHECK(silk_test_near(hem_top.x, skirt_top.x, 1.0e-7f));
		SILK_TEST_CHECK(silk_test_near(hem_top.y, skirt_top.y, 1.0e-7f));
		SILK_TEST_CHECK(silk_test_near(hem_top.z, skirt_top.z, 1.0e-7f));
	}

	for (shell_row = 0u;
		shell_row <= (size_t)SILK_SKIRT_WAISTBAND_ROWS;
		++shell_row)
	{
		const size_t first = shell_row * (size_t)SILK_SKIRT_RENDER_STRIDE;
		const size_t last = first + (size_t)SILK_SKIRT_RENDER_COLUMNS;
		const SilkVec3 first_point = rest_geometry.waistband_mesh.positions[first];
		const SilkVec3 last_point = rest_geometry.waistband_mesh.positions[last];

		SILK_TEST_CHECK(silk_test_near(first_point.x, last_point.x, 2.0e-6f));
		SILK_TEST_CHECK(silk_test_near(first_point.y, last_point.y, 2.0e-6f));
		SILK_TEST_CHECK(silk_test_near(first_point.z, last_point.z, 2.0e-6f));
	}
	for (shell_row = 0u;
		shell_row <= (size_t)SILK_SKIRT_HEM_ROWS;
		++shell_row)
	{
		const size_t first = shell_row * (size_t)SILK_SKIRT_RENDER_STRIDE;
		const size_t last = first + (size_t)SILK_SKIRT_RENDER_COLUMNS;
		const SilkVec3 first_point = rest_geometry.hem_facing_mesh.positions[first];
		const SilkVec3 last_point = rest_geometry.hem_facing_mesh.positions[last];
		const SilkVec3 first_normal = rest_geometry.hem_facing_mesh.normals[first];
		const SilkVec3 last_normal = rest_geometry.hem_facing_mesh.normals[last];

		SILK_TEST_CHECK(silk_test_near(first_point.x, last_point.x, 2.0e-6f));
		SILK_TEST_CHECK(silk_test_near(first_point.y, last_point.y, 2.0e-6f));
		SILK_TEST_CHECK(silk_test_near(first_point.z, last_point.z, 2.0e-6f));
		SILK_TEST_CHECK(silk_test_near(first_normal.x, last_normal.x, 1.0e-7f));
		SILK_TEST_CHECK(silk_test_near(first_normal.y, last_normal.y, 1.0e-7f));
		SILK_TEST_CHECK(silk_test_near(first_normal.z, last_normal.z, 1.0e-7f));
	}
	SILK_TEST_CHECK(rest_geometry.waistband_mesh.uvs[0] == 0.0f &&
		rest_geometry.waistband_mesh.uvs[1] == 0.0f);
	SILK_TEST_CHECK(rest_geometry.waistband_mesh.uvs[
		((size_t)SILK_SKIRT_WAISTBAND_VERTEX_COUNT - 1u) * 2u] == 1.0f &&
		rest_geometry.waistband_mesh.uvs[
		((size_t)SILK_SKIRT_WAISTBAND_VERTEX_COUNT - 1u) * 2u + 1u] == 1.0f);
	SILK_TEST_CHECK(rest_geometry.hem_facing_mesh.uvs[1] == 0.0f);
	SILK_TEST_CHECK(rest_geometry.hem_facing_mesh.uvs[
		((size_t)10u * (size_t)SILK_SKIRT_RENDER_STRIDE) * 2u + 1u] ==
		(float)((double)SILK_SKIRT_HEM_FIRST_GRID_ROW /
			(double)SILK_SKIRT_RENDER_ROWS));
	SILK_TEST_CHECK(rest_geometry.hem_facing_mesh.uvs[
		((size_t)SILK_SKIRT_HEM_VERTEX_COUNT - 1u) * 2u + 1u] == 1.0f);
	SILK_TEST_CHECK(rest_geometry.hem_facing_mesh.indices[0] == 0u &&
		rest_geometry.hem_facing_mesh.indices[1] ==
			(uint32_t)(SILK_SKIRT_RENDER_STRIDE + 1u) &&
		rest_geometry.hem_facing_mesh.indices[2] == 1u &&
		rest_geometry.hem_facing_mesh.indices[3] == 0u &&
		rest_geometry.hem_facing_mesh.indices[4] ==
			(uint32_t)SILK_SKIRT_RENDER_STRIDE &&
		rest_geometry.hem_facing_mesh.indices[5] ==
			(uint32_t)(SILK_SKIRT_RENDER_STRIDE + 1u));

	for (vertex_index = 0u;
		vertex_index < rest_geometry.waistband_mesh.vertex_count;
		++vertex_index)
	{
		const SilkVec3 point = rest_geometry.waistband_mesh.positions[vertex_index];
		const SilkVec3 normal = rest_geometry.waistband_mesh.normals[vertex_index];
		const double dx = (double)point.x -
			(double)rest_geometry.waistband_mesh.bounds_center.x;
		const double dy = (double)point.y -
			(double)rest_geometry.waistband_mesh.bounds_center.y;
		const double dz = (double)point.z -
			(double)rest_geometry.waistband_mesh.bounds_center.z;

		SILK_TEST_CHECK(silk_math_is_finite_float(point.x) &&
			silk_math_is_finite_float(point.y) &&
			silk_math_is_finite_float(point.z));
		SILK_TEST_CHECK(silk_math_is_finite_float(normal.x) &&
			silk_math_is_finite_float(normal.y) &&
			silk_math_is_finite_float(normal.z));
		SILK_TEST_CHECK(sqrt(dx * dx + dy * dy + dz * dz) <=
			(double)rest_geometry.waistband_mesh.bounds_radius + 2.0e-6);
	}
	for (vertex_index = 0u;
		vertex_index < rest_geometry.hem_facing_mesh.vertex_count;
		++vertex_index)
	{
		const SilkVec3 point = rest_geometry.hem_facing_mesh.positions[vertex_index];
		const SilkVec3 normal = rest_geometry.hem_facing_mesh.normals[vertex_index];
		const double dx = (double)point.x -
			(double)rest_geometry.hem_facing_mesh.bounds_center.x;
		const double dy = (double)point.y -
			(double)rest_geometry.hem_facing_mesh.bounds_center.y;
		const double dz = (double)point.z -
			(double)rest_geometry.hem_facing_mesh.bounds_center.z;

		SILK_TEST_CHECK(silk_math_is_finite_float(point.x) &&
			silk_math_is_finite_float(point.y) &&
			silk_math_is_finite_float(point.z));
		SILK_TEST_CHECK(silk_math_is_finite_float(normal.x) &&
			silk_math_is_finite_float(normal.y) &&
			silk_math_is_finite_float(normal.z));
		SILK_TEST_CHECK(sqrt(dx * dx + dy * dy + dz * dz) <=
			(double)rest_geometry.hem_facing_mesh.bounds_radius + 2.0e-6);
	}
	for (vertex_index = 0u;
		vertex_index < rest_geometry.waistband_mesh.index_count;
		++vertex_index)
		SILK_TEST_CHECK((size_t)rest_geometry.waistband_mesh.indices[vertex_index] <
			rest_geometry.waistband_mesh.vertex_count);
	for (vertex_index = 0u;
		vertex_index < rest_geometry.hem_facing_mesh.index_count;
		++vertex_index)
		SILK_TEST_CHECK((size_t)rest_geometry.hem_facing_mesh.indices[vertex_index] <
			rest_geometry.hem_facing_mesh.vertex_count);

	SILK_TEST_CHECK(rest_geometry.render_node_ids[0u] == 0u &&
		rest_geometry.render_node_ids[1u] == 1u &&
		rest_geometry.render_node_ids[2u] ==
			(uint16_t)SILK_SKIRT_SIMULATION_COLUMNS &&
		rest_geometry.render_node_ids[3u] ==
			(uint16_t)(SILK_SKIRT_SIMULATION_COLUMNS + 1u));
	SILK_TEST_CHECK(rest_geometry.render_node_weights[0u] == 1.0f &&
		rest_geometry.render_node_weights[1u] == 0.0f &&
		rest_geometry.render_node_weights[2u] == 0.0f &&
		rest_geometry.render_node_weights[3u] == 0.0f);

	vertex_index = 13u * (size_t)SILK_SKIRT_RENDER_STRIDE + 237u;
	SILK_TEST_CHECK(silk_skirt_sample_fitted_pleat(
		&profiles, &hull,
		rest_geometry.render_mesh.uvs[vertex_index * 2u],
		rest_geometry.render_mesh.uvs[vertex_index * 2u + 1u],
		&fitted_sample));
	SILK_TEST_CHECK(silk_test_near(
		fitted_sample.x, rest_geometry.render_mesh.positions[vertex_index].x, 3.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		fitted_sample.y, rest_geometry.render_mesh.positions[vertex_index].y, 3.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		fitted_sample.z, rest_geometry.render_mesh.positions[vertex_index].z, 3.0e-6f));

	for (vertex_index = 0u;
		vertex_index < rest_geometry.render_vertex_count;
		++vertex_index)
	{
		const SilkVec3 point = rest_geometry.render_mesh.positions[vertex_index];
		const double dx = (double)point.x -
			(double)rest_geometry.render_mesh.bounds_center.x;
		const double dy = (double)point.y -
			(double)rest_geometry.render_mesh.bounds_center.y;
		const double dz = (double)point.z -
			(double)rest_geometry.render_mesh.bounds_center.z;
		SILK_TEST_CHECK(sqrt(dx * dx + dy * dy + dz * dz) <=
			(double)rest_geometry.render_mesh.bounds_radius + 2.0e-6);
	}

	if (silk_skirt_initialize(&rest_geometry, &hull, &simulation))
	{
		SILK_TEST_CHECK(simulation.initialized == 1);
		SILK_TEST_CHECK(simulation.rest_geometry == &rest_geometry);
		SILK_TEST_CHECK(simulation.node_count ==
			(size_t)SILK_SKIRT_SIMULATION_NODE_COUNT);
		SILK_TEST_CHECK(simulation.edge_count ==
			(size_t)SILK_SKIRT_SIMULATION_EDGE_COUNT);
		SILK_TEST_CHECK(simulation.positions != NULL &&
			simulation.previous_positions != NULL &&
			simulation.calm_positions != NULL);
		SILK_TEST_CHECK(simulation.mobility != NULL &&
			simulation.hem != NULL && simulation.clearance != NULL &&
			simulation.air_response != NULL);
		SILK_TEST_CHECK(simulation.air_speed != NULL &&
			simulation.flow_delay != NULL && simulation.exposure != NULL);
		SILK_TEST_CHECK(simulation.neighbors != NULL &&
			simulation.edge_nodes != NULL &&
			simulation.edge_rest_lengths != NULL &&
			simulation.edge_stiffness != NULL &&
			simulation.edge_constraint_factors != NULL);
		SILK_TEST_CHECK(simulation.render_mesh.positions != NULL &&
			simulation.render_mesh.normals != NULL &&
			simulation.render_mesh.uvs != NULL &&
			simulation.render_mesh.indices != NULL);
		SILK_TEST_CHECK(simulation.render_mesh.vertex_count ==
			(size_t)SILK_SKIRT_RENDER_VERTEX_COUNT);
		SILK_TEST_CHECK(simulation.hem_facing_mesh.positions != NULL &&
			simulation.hem_facing_mesh.normals != NULL &&
			simulation.edge_shadow_rgba != NULL);
		SILK_TEST_CHECK(simulation.render_mesh.positions !=
			rest_geometry.render_mesh.positions);
		SILK_TEST_CHECK(simulation.awake == 0.0);
		SILK_TEST_CHECK(simulation.dirty == 1);
		SILK_TEST_CHECK(simulation.last_gust_cycle == -1);
		repeated_simulation_initialized = silk_skirt_initialize(
			&rest_geometry, &hull, &repeated_simulation);
		SILK_TEST_CHECK(repeated_simulation_initialized != 0);
		SILK_TEST_CHECK(silk_test_skirt_collision_parallel_equivalence(
			&simulation, &repeated_simulation, &hull));
		SILK_TEST_CHECK(!repeated_simulation_initialized ||
			repeated_simulation.edge_count == simulation.edge_count);

		for (simulation_index = 0u;
			simulation_index < simulation.node_count;
			++simulation_index)
		{
			const SilkVec3 position = simulation.positions[simulation_index];
			const SilkVec3 previous =
				simulation.previous_positions[simulation_index];
			const SilkVec3 calm = simulation.calm_positions[simulation_index];

			SILK_TEST_CHECK(silk_math_is_finite_float(position.x) &&
				silk_math_is_finite_float(position.y) &&
				silk_math_is_finite_float(position.z));
			SILK_TEST_CHECK(silk_math_is_finite_float(previous.x) &&
				silk_math_is_finite_float(previous.y) &&
				silk_math_is_finite_float(previous.z));
			SILK_TEST_CHECK(silk_math_is_finite_float(calm.x) &&
				silk_math_is_finite_float(calm.y) &&
				silk_math_is_finite_float(calm.z));
			SILK_TEST_CHECK(position.x == calm.x &&
				position.y == calm.y && position.z == calm.z);
			if (repeated_simulation_initialized != 0)
			{
				const SilkVec3 repeated =
					repeated_simulation.calm_positions[simulation_index];
				SILK_TEST_CHECK(calm.x == repeated.x &&
					calm.y == repeated.y && calm.z == repeated.z);
			}
			SILK_TEST_CHECK(simulation.mobility[simulation_index] >= 0.0f &&
				simulation.mobility[simulation_index] <= (1.32f / 1.22f + 1.0e-5f));
			SILK_TEST_CHECK(simulation.hem[simulation_index] >= 0.0f &&
				simulation.hem[simulation_index] <= 1.0f);
			SILK_TEST_CHECK(simulation.clearance[simulation_index] >= 0.0f);
			SILK_TEST_CHECK(simulation.air_response[simulation_index] > 0.0f &&
				simulation.air_response[simulation_index] <= 1.0f);
		}

		for (simulation_index = 0u;
			simulation_index < simulation.edge_count;
			++simulation_index)
		{
			const uint16_t a = simulation.edge_nodes[simulation_index * 2u];
			const uint16_t b = simulation.edge_nodes[simulation_index * 2u + 1u];
			double mobility_sum;
			double expected_factor;

			SILK_TEST_CHECK((size_t)a < simulation.node_count);
			SILK_TEST_CHECK((size_t)b < simulation.node_count);
			mobility_sum =
				(double)simulation.mobility[a] + (double)simulation.mobility[b];
			expected_factor = mobility_sum > 0.0 ?
				(double)simulation.edge_stiffness[simulation_index] / mobility_sum : 0.0;
			SILK_TEST_CHECK(silk_math_is_finite_float(
				simulation.edge_rest_lengths[simulation_index]));
			SILK_TEST_CHECK(simulation.edge_rest_lengths[simulation_index] > 0.0f);
			SILK_TEST_CHECK(silk_math_is_finite_float(
				simulation.edge_stiffness[simulation_index]));
			SILK_TEST_CHECK(isfinite(
				simulation.edge_constraint_factors[simulation_index]));
			SILK_TEST_CHECK(fabs(
				simulation.edge_constraint_factors[simulation_index] -
				expected_factor) <= 1.0e-15 * fmax(1.0, fabs(expected_factor)));
		}
		SILK_TEST_CHECK(simulation.edge_nodes[0] == 0u &&
			simulation.edge_nodes[1] == 1u &&
			simulation.edge_nodes[2] == 0u &&
			simulation.edge_nodes[3] == 2u &&
			simulation.edge_nodes[4] == 0u &&
			simulation.edge_nodes[5] ==
				(uint16_t)SILK_SKIRT_SIMULATION_PHASE_COUNT);
		SILK_TEST_CHECK(simulation.edge_stiffness[0] == 0.86f &&
			simulation.edge_stiffness[1] == 0.21f &&
			simulation.edge_stiffness[2] == 0.042f &&
			simulation.edge_stiffness[3] == 0.95f &&
			simulation.edge_stiffness[4] == 0.38f &&
			simulation.edge_stiffness[5] == 0.38f &&
			simulation.edge_stiffness[6] == 0.35f);
		SILK_TEST_CHECK(simulation.edge_nodes[11] ==
			(uint16_t)(SILK_SKIRT_SIMULATION_COLUMNS * 2u - 1u));

		SILK_TEST_CHECK(silk_skirt_reset(&simulation));
		if (repeated_simulation_initialized != 0)
			SILK_TEST_CHECK(silk_skirt_reset(&repeated_simulation));
		for (simulation_index = 0u;
			simulation_index < simulation.node_count;
			++simulation_index)
		{
			const SilkVec3 current = simulation.positions[simulation_index];
			const SilkVec3 previous = simulation.previous_positions[simulation_index];
			const SilkVec3 calm = simulation.calm_positions[simulation_index];
			SILK_TEST_CHECK(current.x == calm.x && current.y == calm.y &&
				current.z == calm.z);
			SILK_TEST_CHECK(previous.x == calm.x && previous.y == calm.y &&
				previous.z == calm.z);
		}

		{
			const SilkVec3 before = simulation.positions[0];
			const double awake_before = simulation.awake;
			const int dirty_before = simulation.dirty;

			SILK_TEST_CHECK(!silk_skirt_step_cpu_reference(
				&simulation, &hull, NULL, NAN, 1.0f));
			SILK_TEST_CHECK(!silk_skirt_step_cpu_reference(
				&simulation, &hull, NULL, 0.0, NAN));
			SILK_TEST_CHECK(simulation.positions[0].x == before.x &&
				simulation.positions[0].y == before.y &&
				simulation.positions[0].z == before.z);
			SILK_TEST_CHECK(simulation.awake == awake_before &&
				simulation.dirty == dirty_before);
		}
		SILK_TEST_CHECK(silk_skirt_step_cpu_reference(
			&simulation, &hull, NULL, 0.0, 0.0f));
		SILK_TEST_CHECK(simulation.awake == 0.0);

		stocking_pull.held = 0;
		{
			SilkSkirtStockingPull no_force_pull = stocking_pull;
			int states_match = 1;

			no_force_pull.target = (SilkVec3){0.0f, 0.0f, 0.0f};
			SILK_TEST_CHECK(silk_skirt_step_cpu_reference(
				&simulation, &hull, &stocking_pull, 0.0, 0.0f));
			SILK_TEST_CHECK(fabs(
				simulation.awake -
				(3.10 - SILK_SKIRT_FIXED_STEP_SECONDS)) < 1.0e-12);
			if (repeated_simulation_initialized != 0)
			{
				SILK_TEST_CHECK(silk_skirt_step_cpu_reference(
					&repeated_simulation, &hull, &no_force_pull, 0.0, 0.0f));
				for (simulation_index = 0u;
					simulation_index < simulation.node_count;
					++simulation_index)
				{
					const SilkVec3 a = simulation.positions[simulation_index];
					const SilkVec3 b = repeated_simulation.positions[simulation_index];
					const SilkVec3 previous_a =
						simulation.previous_positions[simulation_index];
					const SilkVec3 previous_b =
						repeated_simulation.previous_positions[simulation_index];

					if (a.x != b.x || a.y != b.y || a.z != b.z ||
						previous_a.x != previous_b.x ||
						previous_a.y != previous_b.y ||
						previous_a.z != previous_b.z)
						states_match = 0;
				}
				SILK_TEST_CHECK(states_match != 0);
			}
		}
		simulation_moved = 0;
		for (simulation_index = 0u;
			simulation_index < simulation.node_count;
			++simulation_index)
		{
			const SilkVec3 current = simulation.positions[simulation_index];
			const SilkVec3 calm = simulation.calm_positions[simulation_index];
			if (current.x != calm.x || current.y != calm.y || current.z != calm.z)
				simulation_moved = 1;
		}
		SILK_TEST_CHECK(simulation_moved != 0);
		SILK_TEST_CHECK(simulation.dirty == 1);
		SILK_TEST_CHECK(silk_skirt_flush_render_mesh(&simulation, &hull));
		SILK_TEST_CHECK(simulation.dirty == 0);
		for (vertex_index = 0u;
			vertex_index < simulation.render_mesh.vertex_count;
			++vertex_index)
		{
			const SilkVec3 point = simulation.render_mesh.positions[vertex_index];
			const SilkVec3 normal = simulation.render_mesh.normals[vertex_index];
			const double dx = (double)point.x - (double)simulation.render_mesh.bounds_center.x;
			const double dy = (double)point.y - (double)simulation.render_mesh.bounds_center.y;
			const double dz = (double)point.z - (double)simulation.render_mesh.bounds_center.z;
			const size_t column = vertex_index % (size_t)SILK_SKIRT_RENDER_STRIDE;
			const size_t row = vertex_index / (size_t)SILK_SKIRT_RENDER_STRIDE;
			SILK_TEST_CHECK(silk_math_is_finite_float(point.x) &&
				silk_math_is_finite_float(point.y) && silk_math_is_finite_float(point.z));
			SILK_TEST_CHECK(silk_math_is_finite_float(normal.x) &&
				silk_math_is_finite_float(normal.y) && silk_math_is_finite_float(normal.z));
			SILK_TEST_CHECK(sqrt(dx * dx + dy * dy + dz * dz) <=
				(double)simulation.render_mesh.bounds_radius + 2.0e-6);
			if (row == (size_t)SILK_SKIRT_RENDER_ROWS)
			{
				const SilkVec3 rest = rest_geometry.render_mesh.positions[vertex_index];
				SILK_TEST_CHECK(point.x == rest.x && point.y == rest.y && point.z == rest.z);
			}
			if (column == 0u)
			{
				const SilkVec3 last = simulation.render_mesh.normals[
					row * (size_t)SILK_SKIRT_RENDER_STRIDE +
					(size_t)SILK_SKIRT_RENDER_COLUMNS];
				SILK_TEST_CHECK(normal.x == last.x && normal.y == last.y && normal.z == last.z);
			}
		}
		for (vertex_index = 0u; vertex_index < simulation.hem_facing_mesh.vertex_count; ++vertex_index)
		{
			const SilkVec3 point = simulation.hem_facing_mesh.positions[vertex_index];
			const SilkVec3 normal = simulation.hem_facing_mesh.normals[vertex_index];
			SILK_TEST_CHECK(silk_math_is_finite_float(point.x) &&
				silk_math_is_finite_float(point.y) && silk_math_is_finite_float(point.z));
			SILK_TEST_CHECK(silk_math_is_finite_float(normal.x) &&
				silk_math_is_finite_float(normal.y) && silk_math_is_finite_float(normal.z));
		}
		for (vertex_index = 0u; vertex_index < (size_t)SILK_SKIRT_EDGE_SHADOW_BIN_COUNT; ++vertex_index)
		{
			const size_t offset = vertex_index * 4u;
			SILK_TEST_CHECK(simulation.edge_shadow_rgba[offset + 2u] == 0u);
			SILK_TEST_CHECK(simulation.edge_shadow_rgba[offset + 3u] == 255u);
		}
		{
			const SilkVec3 before = simulation.render_mesh.positions[237u];
			uint8_t edge_shadow_before[SILK_SKIRT_EDGE_SHADOW_PIXEL_COUNT];

			memcpy(
				edge_shadow_before,
				simulation.edge_shadow_rgba,
				sizeof(edge_shadow_before));
			SILK_TEST_CHECK(silk_skirt_flush_render_mesh(&simulation, &hull));
			SILK_TEST_CHECK(simulation.render_mesh.positions[237u].x == before.x &&
				simulation.render_mesh.positions[237u].y == before.y &&
				simulation.render_mesh.positions[237u].z == before.z);
			SILK_TEST_CHECK(memcmp(
				simulation.edge_shadow_rgba,
				edge_shadow_before,
				sizeof(edge_shadow_before)) == 0);
			SILK_TEST_CHECK(simulation.dirty == 0);
		}
		SILK_TEST_CHECK(silk_skirt_reset(&simulation));
		if (repeated_simulation_initialized != 0)
			SILK_TEST_CHECK(silk_skirt_reset(&repeated_simulation));

		stocking_pull.held = 1;
		{
			SilkSkirtStockingPull no_force_pull = stocking_pull;
			int states_differ = 0;

			no_force_pull.held = 0;
			SILK_TEST_CHECK(silk_skirt_step_cpu_reference(
				&simulation, &hull, &stocking_pull, 0.0, 0.0f));
			SILK_TEST_CHECK(simulation.awake > 3.08 &&
				simulation.awake < 3.10);
			if (repeated_simulation_initialized != 0)
			{
				SILK_TEST_CHECK(silk_skirt_step_cpu_reference(
					&repeated_simulation, &hull, &no_force_pull, 0.0, 0.0f));
				for (simulation_index = 0u;
					simulation_index < simulation.node_count;
					++simulation_index)
				{
					const SilkVec3 a = simulation.positions[simulation_index];
					const SilkVec3 b = repeated_simulation.positions[simulation_index];
					if (a.x != b.x || a.y != b.y || a.z != b.z)
						states_differ = 1;
				}
				SILK_TEST_CHECK(states_differ != 0);
			}
		}
		simulation_moved = 0;
		for (simulation_index = 0u;
			simulation_index < simulation.node_count;
			++simulation_index)
		{
			const SilkVec3 current = simulation.positions[simulation_index];
			const SilkVec3 calm = simulation.calm_positions[simulation_index];
			if (current.x != calm.x || current.y != calm.y || current.z != calm.z)
				simulation_moved = 1;
			SILK_TEST_CHECK(silk_math_is_finite_float(current.x) &&
				silk_math_is_finite_float(current.y) &&
				silk_math_is_finite_float(current.z));
		}
		SILK_TEST_CHECK(simulation_moved != 0);
		{
			size_t settle_step;
			for (settle_step = 0u; settle_step < 280u; ++settle_step)
				SILK_TEST_CHECK(silk_skirt_step_cpu_reference(
					&simulation, &hull, NULL, 1.30, 0.0f));
			SILK_TEST_CHECK(simulation.awake <= 0.0);
			{
				const SilkVec3 before = simulation.positions[0];
				const double awake_before = simulation.awake;
				SILK_TEST_CHECK(silk_skirt_step_cpu_reference(
					&simulation, &hull, NULL, 1.30, 0.0f));
				SILK_TEST_CHECK(simulation.positions[0].x == before.x &&
					simulation.positions[0].y == before.y &&
					simulation.positions[0].z == before.z);
				SILK_TEST_CHECK(simulation.awake == awake_before);
			}
		}
		SILK_TEST_CHECK(silk_skirt_reset(&simulation));

		stocking_pull.held = 0;
		SILK_TEST_CHECK(silk_skirt_step_cpu_reference(
			&simulation, &hull, NULL, 0.30, 1.0f));
		SILK_TEST_CHECK(simulation.awake > 0.78 &&
			simulation.awake < 0.80);
		simulation_moved = 0;
		for (simulation_index = 0u;
			simulation_index < simulation.node_count;
			++simulation_index)
		{
			const SilkVec3 current = simulation.positions[simulation_index];
			const SilkVec3 calm = simulation.calm_positions[simulation_index];
			if (current.x != calm.x || current.y != calm.y || current.z != calm.z)
				simulation_moved = 1;
		}
		SILK_TEST_CHECK(simulation_moved != 0);
		{
			int has_wind_speed = 0;
			for (column = 0u;
				column < (size_t)SILK_SKIRT_SIMULATION_COLUMNS;
				++column)
				if (simulation.air_speed[column] > 0.0f)
					has_wind_speed = 1;
			SILK_TEST_CHECK(has_wind_speed != 0);
		}
		SILK_TEST_CHECK(silk_skirt_reset(&simulation));

		SILK_TEST_CHECK(silk_test_skirt_direct_drag(&simulation, &hull));
		SILK_TEST_CHECK(silk_skirt_reset(&simulation));

		SILK_TEST_CHECK(!silk_skirt_initialize(
			NULL, &hull, &failed_simulation));
		SILK_TEST_CHECK(failed_simulation.initialized == 0 &&
			failed_simulation.positions == NULL &&
			failed_simulation.edge_nodes == NULL &&
			failed_simulation.edge_constraint_factors == NULL);
		occupied_simulation.initialized = 1;
		SILK_TEST_CHECK(!silk_skirt_initialize(
			&rest_geometry, &hull, &occupied_simulation));
		SILK_TEST_CHECK(occupied_simulation.initialized == 1);

		silk_skirt_destroy_simulation(&simulation);
		silk_skirt_destroy_simulation(&simulation);
		silk_skirt_destroy_simulation(&repeated_simulation);
		silk_skirt_destroy_simulation(&failed_simulation);
		occupied_simulation.initialized = 0;
		silk_skirt_destroy_simulation(&occupied_simulation);
		silk_skirt_destroy_simulation(NULL);
		SILK_TEST_CHECK(simulation.initialized == 0 &&
			simulation.positions == NULL &&
			simulation.previous_positions == NULL &&
			simulation.calm_positions == NULL &&
			simulation.edge_nodes == NULL &&
			simulation.edge_rest_lengths == NULL &&
			simulation.edge_stiffness == NULL &&
			simulation.edge_constraint_factors == NULL);
	}
	else
	{
		SILK_TEST_CHECK(0);
	}

	SILK_TEST_CHECK(!silk_skirt_build_rest_geometry(
		NULL, &hull, &failed_rest_geometry));
	SILK_TEST_CHECK(failed_rest_geometry.initialized == 0 &&
		failed_rest_geometry.render_mesh.positions == NULL &&
		failed_rest_geometry.waistband_mesh.positions == NULL &&
		failed_rest_geometry.hem_facing_mesh.positions == NULL &&
		failed_rest_geometry.simulation_rest_positions == NULL);
	occupied_rest_geometry.initialized = 1;
	SILK_TEST_CHECK(!silk_skirt_build_rest_geometry(
		&profiles, &hull, &occupied_rest_geometry));
	SILK_TEST_CHECK(occupied_rest_geometry.initialized == 1);
	occupied_rest_geometry.initialized = 0;
	silk_skirt_destroy_rest_geometry(&rest_geometry);
	silk_skirt_destroy_rest_geometry(&rest_geometry);
	silk_skirt_destroy_rest_geometry(&failed_rest_geometry);
	silk_skirt_destroy_rest_geometry(&occupied_rest_geometry);
	silk_skirt_destroy_rest_geometry(NULL);
	SILK_TEST_CHECK(rest_geometry.initialized == 0 &&
		rest_geometry.render_mesh.positions == NULL &&
		rest_geometry.waistband_mesh.positions == NULL &&
		rest_geometry.hem_facing_mesh.positions == NULL &&
		rest_geometry.simulation_rest_positions == NULL &&
		rest_geometry.render_node_ids == NULL &&
		rest_geometry.render_node_weights == NULL &&
		rest_geometry.render_clearance == NULL);

	invalid_briefs = briefs;
	invalid_briefs.indices = invalid_indices;
	SILK_TEST_CHECK(!silk_skirt_build_collision_hull(
		&profiles, &arch_offsets, &invalid_briefs,
		&left_stocking, &right_stocking, &failed_hull));
	SILK_TEST_CHECK(failed_hull.radii == NULL &&
		failed_hull.hanging == NULL && failed_hull.contact == NULL &&
		failed_hull.base_row_max_radius == NULL &&
		failed_hull.row_max_radius == NULL &&
		failed_hull.sample_count == 0u && failed_hull.initialized == 0);

	occupied_hull.initialized = 1;
	SILK_TEST_CHECK(!silk_skirt_build_collision_hull(
		&profiles, &arch_offsets, &briefs,
		&left_stocking, &right_stocking, &occupied_hull));
	SILK_TEST_CHECK(occupied_hull.initialized == 1);
	occupied_hull.initialized = 0;

	silk_skirt_destroy_collision_hull(&hull);
	silk_skirt_destroy_collision_hull(&hull);
	silk_skirt_destroy_collision_hull(&failed_hull);
	silk_skirt_destroy_collision_hull(&occupied_hull);
	silk_skirt_destroy_collision_hull(NULL);
	SILK_TEST_CHECK(hull.radii == NULL && hull.hanging == NULL &&
		hull.contact == NULL && hull.base_row_max_radius == NULL &&
		hull.row_max_radius == NULL && hull.sample_count == 0u &&
		hull.center_z == 0.0f && hull.initialized == 0);
	return 1;
}

static int silk_test_geometry_leg_colliders(void)
{
	SilkProfileSet profiles = {0};
	SilkProfileSet invalid_profiles = {0};
	SilkArchOffsetLookup arch_offsets = {0};
	SilkLegColliders colliders = {0};
	SilkLegColliders failed_colliders = {0};
	SilkLegColliders occupied_colliders = {0};
	SilkLegColliders malformed_colliders = {0};
	SilkLegColliderSample sample;
	SilkLegColliderSample sentinel = {91.0f, 92.0f, 93.0f, 94.0f};
	SilkLegColliderSample invalid_sample;
	SilkLegColliderBroadphase broadphase;
	SilkLegColliderBroadphase broadphase_sentinel = {81.0f, 82.0f, 83.0f};
	SilkLegColliderBroadphase invalid_broadphase;
	SilkCurveView leg_curve;
	SilkVec3 pose_travel;
	SilkVec3 invalid_pose_travel;
	SilkLegColliderRow *right_rows;
	size_t side_index;
	size_t row_index;
	size_t angle_index;
	float original_radius;
	float original_center_x;
	float original_center_z;
	float interpolated_y;
	double height_coordinate;
	size_t lower_row_index;
	double row_fraction;
	double expected_radius;
	double expected_center_x;
	double expected_center_z;
	double maximum_radius;
	double minimum_radius;

	SILK_TEST_CHECK(silk_profile_initialize(&profiles));
	SILK_TEST_CHECK(silk_geometry_prepare_arch_offsets(&profiles, &arch_offsets));
	SILK_TEST_CHECK(silk_profile_get_leg_curve(&profiles, &leg_curve));
	SILK_TEST_CHECK(silk_geometry_build_leg_colliders(
		&profiles, &arch_offsets, &colliders));
	SILK_TEST_CHECK(colliders.initialized == 1);
	SILK_TEST_CHECK(colliders.legs[0].initialized == 1);
	SILK_TEST_CHECK(colliders.legs[1].initialized == 1);
	SILK_TEST_CHECK(colliders.legs[0].side == -1);
	SILK_TEST_CHECK(colliders.legs[1].side == 1);
	SILK_TEST_CHECK(colliders.legs[0].row_count ==
		(size_t)SILK_GEOMETRY_LEG_COLLIDER_ROW_COUNT);
	SILK_TEST_CHECK(colliders.legs[1].row_count ==
		(size_t)SILK_GEOMETRY_LEG_COLLIDER_ROW_COUNT);
	SILK_TEST_CHECK(colliders.legs[0].rows != NULL &&
		colliders.legs[1].rows != NULL);
	SILK_TEST_CHECK(colliders.legs[0].pose_amount == 0.0f &&
		colliders.legs[1].pose_amount == 0.0f);

	for (side_index = 0u; side_index < 2u; ++side_index)
	{
		const SilkLegCollider *leg = &colliders.legs[side_index];
		int side = side_index == 0u ? -1 : 1;

		for (row_index = 0u; row_index < leg->row_count; ++row_index)
		{
			const SilkLegColliderRow *row = &leg->rows[row_index];
			double source_y =
				(double)row_index * SILK_GEOMETRY_TORSO_HEIGHT /
				(double)SILK_GEOMETRY_LEG_COLLIDER_ROW_INTERVALS;
			SilkLegCenter expected_center;
			double expected_pose_weight;
			double expected_pose_available;
			double expected_pose_x;
			double expected_pose_z;
			float half_width;
			float row_y = (float)source_y;

			SILK_TEST_CHECK(silk_geometry_sample_leg_center(
				&profiles, row_y, side, &expected_center));
			SILK_TEST_CHECK(silk_geometry_sample_curve(
				&leg_curve, row_y, SILK_LEG_PROFILE_HALF_WIDTH, &half_width));
			SILK_TEST_CHECK(silk_geometry_sample_leg_pose_travel(
				&profiles, row_y, side, &pose_travel));
			SILK_TEST_CHECK(pose_travel.y == 0.0f);
			expected_pose_weight = pow(
				silk_test_geometry_tights_smooth(0.38, 1.61, source_y), 1.18) *
				(1.0 - silk_test_geometry_tights_smooth(1.66, 3.00, source_y));
			expected_pose_available = fmax(
				0.0, fabs((double)expected_center.x) - (double)half_width - 0.023);
			expected_pose_x = fmin(expected_pose_weight * 0.162,
				expected_pose_available) * (double)(-side);
			expected_pose_z = expected_pose_weight * 0.055;
			SILK_TEST_CHECK(silk_test_near(
				row->pose_travel_x, (float)expected_pose_x, 1.0e-7f));
			SILK_TEST_CHECK(silk_test_near(
				row->pose_travel_z, (float)expected_pose_z, 1.0e-7f));
			{
				double public_weight = pow(
					silk_test_geometry_tights_smooth(0.38, 1.61, (double)row_y), 1.18) *
					(1.0 - silk_test_geometry_tights_smooth(1.66, 3.00, (double)row_y));
				double public_available = fmax(
					0.0, fabs((double)expected_center.x) - (double)half_width - 0.023);
				SILK_TEST_CHECK(silk_test_near(
					pose_travel.x,
					(float)(fmin(public_weight * 0.162, public_available) *
						(double)(-side)), 2.0e-7f));
				SILK_TEST_CHECK(silk_test_near(
					pose_travel.z, (float)(public_weight * 0.055), 2.0e-7f));
			}
			SILK_TEST_CHECK(silk_test_near(
				row->center_x, expected_center.x, 1.0e-6f));
			SILK_TEST_CHECK(silk_test_near(
				row->center_z, expected_center.z, 1.0e-6f));
			SILK_TEST_CHECK(row->bind_center_x == row->center_x);
			SILK_TEST_CHECK(row->bind_center_z == row->center_z);
			SILK_TEST_CHECK(silk_math_is_finite_float(row->pose_travel_x));
			SILK_TEST_CHECK(silk_math_is_finite_float(row->pose_travel_z));

			maximum_radius = 0.0;
			minimum_radius = (double)FLT_MAX;
			for (angle_index = 0u;
				angle_index < (size_t)SILK_GEOMETRY_LEG_COLLIDER_ANGLE_COUNT;
				++angle_index)
			{
				float radius = row->radial[angle_index];

				SILK_TEST_CHECK(silk_math_is_finite_float(radius));
				SILK_TEST_CHECK(radius >= 0.0f);
				if ((double)radius > maximum_radius)
				{
					maximum_radius = (double)radius;
				}
				if ((double)radius < minimum_radius)
				{
					minimum_radius = (double)radius;
				}
			}
			SILK_TEST_CHECK((double)row->bound + 1.0e-7 >=
				maximum_radius + (double)SILK_GEOMETRY_LEG_COLLIDER_BOUND_PADDING);
			if (row_index == 120u)
			{
				SILK_TEST_CHECK(maximum_radius - minimum_radius > 0.01);
			}
		}
	}

	/* The source angular coordinate is 0..128: +Z is bin 64, +X is bin 96. */
	right_rows = colliders.legs[1].rows;
	row_index = 120u;
	{
		float row_y = (float)(
			(double)row_index * SILK_GEOMETRY_TORSO_HEIGHT /
			(double)SILK_GEOMETRY_LEG_COLLIDER_ROW_INTERVALS);
		const SilkLegColliderRow *lower_row;
		const SilkLegColliderRow *upper_row;
		float expected_bound;

		/*
		 * The actual float query may round just below its nominal row. Side +1
		 * has no stance offset, so derive the pair from that exact float input.
		 */
		height_coordinate =
			(double)row_y / SILK_GEOMETRY_TORSO_HEIGHT *
			(double)SILK_GEOMETRY_LEG_COLLIDER_ROW_INTERVALS;
		height_coordinate = fmin(
			(double)SILK_GEOMETRY_LEG_COLLIDER_ROW_INTERVALS - 1.0e-5,
			fmax(0.0, height_coordinate));
		lower_row_index = (size_t)floor(height_coordinate);
		row_fraction = height_coordinate - (double)lower_row_index;
		lower_row = &right_rows[lower_row_index];
		upper_row = &right_rows[lower_row_index + 1u];
		expected_bound = fmaxf(lower_row->bound, upper_row->bound);

		SILK_TEST_CHECK(silk_geometry_sample_leg_collider(
			&colliders, 1, row_y, 0.0f, 1.0f, 0, &sample));
		SILK_TEST_CHECK(silk_geometry_sample_leg_collider_broadphase(
			&colliders, 1, row_y, &broadphase));
		SILK_TEST_CHECK(silk_test_near(
			broadphase.center_x, sample.center_x, 1.0e-7f));
		SILK_TEST_CHECK(silk_test_near(
			broadphase.center_z, sample.center_z, 1.0e-7f));
		SILK_TEST_CHECK(broadphase.radial_bound == sample.broadphase_bound);
		expected_radius = silk_test_leg_collider_expected_radius(
			lower_row, upper_row, 64u, row_fraction);
		SILK_TEST_CHECK(silk_test_near(
			sample.surface_radius,
			(float)(expected_radius + (double)SILK_GEOMETRY_LEG_COLLIDER_OWN_PADDING),
			2.0e-5f));
		SILK_TEST_CHECK(silk_test_near(
			sample.broadphase_bound, expected_bound, 1.0e-6f));

		SILK_TEST_CHECK(silk_geometry_sample_leg_collider(
			&colliders, 1, row_y, 1.0f, 0.0f, 0, &sample));
		expected_radius = silk_test_leg_collider_expected_radius(
			lower_row, upper_row, 96u, row_fraction);
		SILK_TEST_CHECK(silk_test_near(
			sample.surface_radius,
			(float)(expected_radius + (double)SILK_GEOMETRY_LEG_COLLIDER_OWN_PADDING),
			2.0e-5f));

		SILK_TEST_CHECK(silk_geometry_sample_leg_collider(
			&colliders, 1, row_y, 0.0f, 1.0f, 1, &sample));
		expected_radius = silk_test_leg_collider_expected_radius(
			lower_row, upper_row, 64u, row_fraction);
		SILK_TEST_CHECK(silk_test_near(
			sample.surface_radius - (float)expected_radius,
			SILK_GEOMETRY_LEG_COLLIDER_PEER_PADDING,
			2.0e-5f));

		SILK_TEST_CHECK(silk_geometry_sample_leg_collider(
			&colliders, 1, row_y, 0.0f, 0.0f, 0, &sample));
		SILK_TEST_CHECK(silk_test_near(
			sample.surface_radius,
			(float)(expected_radius + (double)SILK_GEOMETRY_LEG_COLLIDER_OWN_PADDING),
			2.0e-5f));

		/* Signed-zero directions preserve the source +/-pi endpoint bins. */
		SILK_TEST_CHECK(silk_geometry_sample_leg_collider(
			&colliders, 1, row_y, 0.0f, -0.0f, 0, &sample));
		expected_radius = silk_test_leg_collider_expected_radius(
			lower_row, upper_row, 128u, row_fraction);
		SILK_TEST_CHECK(silk_test_near(
			sample.surface_radius,
			(float)(expected_radius + (double)SILK_GEOMETRY_LEG_COLLIDER_OWN_PADDING),
			2.0e-5f));
		SILK_TEST_CHECK(silk_geometry_sample_leg_collider(
			&colliders, 1, row_y, -0.0f, -0.0f, 0, &sample));
		expected_radius = silk_test_leg_collider_expected_radius(
			lower_row, upper_row, 0u, row_fraction);
		SILK_TEST_CHECK(silk_test_near(
			sample.surface_radius,
			(float)(expected_radius + (double)SILK_GEOMETRY_LEG_COLLIDER_OWN_PADDING),
			2.0e-5f));
	}

	/* Height interpolation is linear between adjacent source rows. */
	interpolated_y = (float)(
		120.25 * SILK_GEOMETRY_TORSO_HEIGHT /
		(double)SILK_GEOMETRY_LEG_COLLIDER_ROW_INTERVALS);
	height_coordinate =
		(double)interpolated_y / SILK_GEOMETRY_TORSO_HEIGHT *
		(double)SILK_GEOMETRY_LEG_COLLIDER_ROW_INTERVALS;
	lower_row_index = (size_t)floor(height_coordinate);
	row_fraction = height_coordinate - (double)lower_row_index;
	expected_radius =
		(double)right_rows[lower_row_index].radial[64u] +
		((double)right_rows[lower_row_index + 1u].radial[64u] -
			(double)right_rows[lower_row_index].radial[64u]) * row_fraction +
		(double)SILK_GEOMETRY_LEG_COLLIDER_OWN_PADDING;
	expected_center_x =
		(double)right_rows[lower_row_index].center_x +
		((double)right_rows[lower_row_index + 1u].center_x -
			(double)right_rows[lower_row_index].center_x) * row_fraction;
	expected_center_z =
		(double)right_rows[lower_row_index].center_z +
		((double)right_rows[lower_row_index + 1u].center_z -
			(double)right_rows[lower_row_index].center_z) * row_fraction;
	SILK_TEST_CHECK(silk_geometry_sample_leg_collider(
		&colliders, 1, interpolated_y, 0.0f, 1.0f, 0, &sample));
	SILK_TEST_CHECK(silk_geometry_sample_leg_collider_broadphase(
		&colliders, 1, interpolated_y, &broadphase));
	SILK_TEST_CHECK(silk_test_near(
		broadphase.center_x, (float)expected_center_x, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		broadphase.center_z, (float)expected_center_z, 2.0e-6f));
	SILK_TEST_CHECK(broadphase.radial_bound ==
		fmaxf(right_rows[lower_row_index].bound,
			right_rows[lower_row_index + 1u].bound));
	SILK_TEST_CHECK(silk_test_near(
		sample.surface_radius, (float)expected_radius, 2.0e-5f));
	SILK_TEST_CHECK(silk_test_near(
		sample.center_x, (float)expected_center_x, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		sample.center_z, (float)expected_center_z, 2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		sample.broadphase_bound,
		fmaxf(right_rows[lower_row_index].bound,
			right_rows[lower_row_index + 1u].bound),
		1.0e-6f));

	/* Pose updates move row centers only; radial samples and bounds stay immutable. */
	original_center_x = right_rows[120u].center_x;
	original_center_z = right_rows[120u].center_z;
	original_radius = right_rows[120u].radial[64u];
	SILK_TEST_CHECK(silk_geometry_update_leg_collider_pose(&colliders, 1, 1.0f));
	SILK_TEST_CHECK(colliders.legs[1].pose_amount == 1.0f);
	SILK_TEST_CHECK(silk_test_near(
		right_rows[120u].center_x,
		right_rows[120u].bind_center_x + right_rows[120u].pose_travel_x,
		1.0e-7f));
	SILK_TEST_CHECK(silk_test_near(
		right_rows[120u].center_z,
		right_rows[120u].bind_center_z + right_rows[120u].pose_travel_z,
		1.0e-7f));
	SILK_TEST_CHECK(right_rows[120u].radial[64u] == original_radius);
	SILK_TEST_CHECK(silk_geometry_update_leg_collider_pose(&colliders, 1, 0.0f));
	SILK_TEST_CHECK(right_rows[120u].center_x == original_center_x);
	SILK_TEST_CHECK(right_rows[120u].center_z == original_center_z);
	SILK_TEST_CHECK(silk_geometry_update_leg_collider_pose(&colliders, -1, 0.4f));
	SILK_TEST_CHECK(colliders.legs[0].pose_amount == 0.4f);

	{
		float previous_amount = colliders.legs[1].pose_amount;
		float previous_x = right_rows[120u].center_x;
		float previous_z = right_rows[120u].center_z;

		SILK_TEST_CHECK(!silk_geometry_update_leg_collider_pose(
			&colliders, 1, NAN));
		SILK_TEST_CHECK(!silk_geometry_update_leg_collider_pose(
			&colliders, 1, -0.01f));
		SILK_TEST_CHECK(!silk_geometry_update_leg_collider_pose(
			&colliders, 1, 1.01f));
		SILK_TEST_CHECK(!silk_geometry_update_leg_collider_pose(
			&colliders, 0, 0.5f));
		SILK_TEST_CHECK(colliders.legs[1].pose_amount == previous_amount);
		SILK_TEST_CHECK(right_rows[120u].center_x == previous_x);
		SILK_TEST_CHECK(right_rows[120u].center_z == previous_z);
	}

	/* Invalid pose-travel queries leave caller output untouched. */
	invalid_pose_travel.x = 71.0f;
	invalid_pose_travel.y = 73.0f;
	invalid_pose_travel.z = 72.0f;
	pose_travel = invalid_pose_travel;
	SILK_TEST_CHECK(!silk_geometry_sample_leg_pose_travel(
		&profiles, NAN, 1, &pose_travel));
	SILK_TEST_CHECK(pose_travel.x == invalid_pose_travel.x &&
		pose_travel.y == invalid_pose_travel.y &&
		pose_travel.z == invalid_pose_travel.z);
	SILK_TEST_CHECK(!silk_geometry_sample_leg_pose_travel(
		&profiles, 1.0f, 0, &pose_travel));
	SILK_TEST_CHECK(pose_travel.x == invalid_pose_travel.x &&
		pose_travel.y == invalid_pose_travel.y &&
		pose_travel.z == invalid_pose_travel.z);
	SILK_TEST_CHECK(!silk_geometry_sample_leg_pose_travel(
		&profiles, 1.0f, 1, NULL));

	/* Invalid queries leave caller output untouched. */
	invalid_broadphase = broadphase_sentinel;
	SILK_TEST_CHECK(!silk_geometry_sample_leg_collider_broadphase(
		&colliders, 1, NAN, &invalid_broadphase));
	SILK_TEST_CHECK(
		invalid_broadphase.center_x == broadphase_sentinel.center_x &&
		invalid_broadphase.center_z == broadphase_sentinel.center_z &&
		invalid_broadphase.radial_bound == broadphase_sentinel.radial_bound);
	SILK_TEST_CHECK(!silk_geometry_sample_leg_collider_broadphase(
		&malformed_colliders, 1, 3.0f, &invalid_broadphase));
	invalid_sample = sentinel;
	SILK_TEST_CHECK(!silk_geometry_sample_leg_collider(
		&colliders, 1, NAN, 0.0f, 1.0f, 0, &invalid_sample));
	SILK_TEST_CHECK(invalid_sample.center_x == sentinel.center_x &&
		invalid_sample.center_z == sentinel.center_z &&
		invalid_sample.surface_radius == sentinel.surface_radius &&
		invalid_sample.broadphase_bound == sentinel.broadphase_bound);
	invalid_sample = sentinel;
	SILK_TEST_CHECK(!silk_geometry_sample_leg_collider(
		&colliders, 1, 3.0f, NAN, 1.0f, 0, &invalid_sample));
	SILK_TEST_CHECK(invalid_sample.center_x == sentinel.center_x &&
		invalid_sample.center_z == sentinel.center_z &&
		invalid_sample.surface_radius == sentinel.surface_radius &&
		invalid_sample.broadphase_bound == sentinel.broadphase_bound);
	invalid_sample = sentinel;
	SILK_TEST_CHECK(!silk_geometry_sample_leg_collider(
		&colliders, 1, 3.0f, 0.0f, 1.0f, 2, &invalid_sample));
	SILK_TEST_CHECK(invalid_sample.center_x == sentinel.center_x &&
		invalid_sample.center_z == sentinel.center_z &&
		invalid_sample.surface_radius == sentinel.surface_radius &&
		invalid_sample.broadphase_bound == sentinel.broadphase_bound);
	malformed_colliders = colliders;
	malformed_colliders.legs[1].row_count--;
	invalid_sample = sentinel;
	SILK_TEST_CHECK(!silk_geometry_sample_leg_collider(
		&malformed_colliders, 1, 3.0f, 0.0f, 1.0f, 0, &invalid_sample));
	SILK_TEST_CHECK(invalid_sample.center_x == sentinel.center_x &&
		invalid_sample.surface_radius == sentinel.surface_radius);

	/* Construction is transactional on invalid inputs and occupied outputs. */
	invalid_profiles = profiles;
	invalid_profiles.leg_slopes[0] = NAN;
	SILK_TEST_CHECK(!silk_geometry_build_leg_colliders(
		&invalid_profiles, &arch_offsets, &failed_colliders));
	SILK_TEST_CHECK(failed_colliders.initialized == 0 &&
		failed_colliders.legs[0].rows == NULL &&
		failed_colliders.legs[1].rows == NULL);
	occupied_colliders.initialized = 1;
	SILK_TEST_CHECK(!silk_geometry_build_leg_colliders(
		&profiles, &arch_offsets, &occupied_colliders));
	SILK_TEST_CHECK(occupied_colliders.initialized == 1 &&
		occupied_colliders.legs[0].rows == NULL);

	silk_geometry_destroy_leg_colliders(&colliders);
	silk_geometry_destroy_leg_colliders(&colliders);
	silk_geometry_destroy_leg_colliders(&failed_colliders);
	silk_geometry_destroy_leg_colliders(&occupied_colliders);
	silk_geometry_destroy_leg_colliders(NULL);
	SILK_TEST_CHECK(colliders.initialized == 0 &&
		colliders.legs[0].rows == NULL && colliders.legs[1].rows == NULL &&
		colliders.legs[0].row_count == 0u && colliders.legs[1].row_count == 0u);
	return 1;
}



static int silk_test_geometry_torso_geometry(void)
{
	SilkProfileSet profiles = {0};
	SilkTorsoGeometry torso = {0};
	SilkTorsoGeometry failed = {0};
	SilkTorsoGeometry occupied = {0};
	SilkProfileSet invalid_profiles;
	const size_t yoke_stride =
		(size_t)SILK_GEOMETRY_TORSO_YOKE_COLUMNS + 1u;
	const size_t abdomen_stride =
		(size_t)SILK_GEOMETRY_ABDOMEN_COLUMNS + 1u;
	const size_t sample_column = 42u;
	size_t mesh_index;

	SILK_TEST_CHECK(silk_profile_initialize(&profiles));
	SILK_TEST_CHECK(!silk_geometry_build_torso_geometry(NULL, &failed));
	SILK_TEST_CHECK(silk_geometry_build_torso_geometry(&profiles, &torso));
	SILK_TEST_CHECK(torso.initialized == 1);
	SILK_TEST_CHECK(torso.yoke.side == 0);
	SILK_TEST_CHECK(torso.abdomen.side == 0);
	SILK_TEST_CHECK(torso.yoke.vertex_count ==
		(size_t)SILK_GEOMETRY_TORSO_YOKE_VERTEX_COUNT);
	SILK_TEST_CHECK(torso.yoke.index_count ==
		(size_t)SILK_GEOMETRY_TORSO_YOKE_INDEX_COUNT);
	SILK_TEST_CHECK(torso.abdomen.vertex_count ==
		(size_t)SILK_GEOMETRY_ABDOMEN_VERTEX_COUNT);
	SILK_TEST_CHECK(torso.abdomen.index_count ==
		(size_t)SILK_GEOMETRY_ABDOMEN_INDEX_COUNT);
	SILK_TEST_CHECK(torso.height_above_band != NULL);
	SILK_TEST_CHECK(torso.height_above_band_count == torso.abdomen.vertex_count);

	/* The yoke's final row and the abdomen's first row share the same cut. */
	{
		size_t yoke_index =
			(size_t)SILK_GEOMETRY_TORSO_YOKE_ROWS * yoke_stride + sample_column;
		size_t abdomen_index = sample_column;
		SilkVec3 upper = torso.yoke.positions[yoke_index];
		SilkVec3 lower = torso.abdomen.positions[abdomen_index];

		SILK_TEST_CHECK(silk_test_near(upper.x, lower.x, 1.0e-6f));
		SILK_TEST_CHECK(silk_test_near(upper.y, lower.y, 1.0e-6f));
		SILK_TEST_CHECK(silk_test_near(upper.z, lower.z, 1.0e-6f));
		SILK_TEST_CHECK(silk_test_near(
			torso.yoke.uvs[2u * yoke_index],
			torso.abdomen.uvs[2u * abdomen_index], 1.0e-6f));
		SILK_TEST_CHECK(torso.yoke.uvs[2u * yoke_index + 1u] == 1.0f);
		SILK_TEST_CHECK(torso.abdomen.uvs[2u * abdomen_index + 1u] == 0.0f);
	}

	/* The shader attribute is measured from the source waistband top. */
	{
		size_t row = 64u;
		size_t index = row * abdomen_stride + sample_column;
		SilkVec3 point = torso.abdomen.positions[index];
		double radius = hypot((double)point.x, (double)point.z + 0.048);
		double normal_x = (double)point.x / radius;
		double normal_z = ((double)point.z + 0.048) / radius;
		double front = normal_z / hypot(0.55 * normal_x, normal_z);
		double top = (4.187 - 0.149) +
			0.066 * (1.0 - front * front) + 0.023 * (1.0 - front);
		double expected = (double)point.y - top;

		SILK_TEST_CHECK(radius > 0.0 && isfinite(radius));
		SILK_TEST_CHECK(silk_test_near(
			torso.height_above_band[index], (float)expected, 2.0e-6f));
	}

	SILK_TEST_CHECK(torso.yoke.indices[0] == 0u);
	SILK_TEST_CHECK(torso.yoke.indices[1] == 1u);
	SILK_TEST_CHECK(torso.yoke.indices[2] == (uint32_t)(yoke_stride + 1u));
	SILK_TEST_CHECK(torso.yoke.indices[3] == 0u);
	SILK_TEST_CHECK(torso.yoke.indices[4] == (uint32_t)(yoke_stride + 1u));
	SILK_TEST_CHECK(torso.yoke.indices[5] == (uint32_t)yoke_stride);
	SILK_TEST_CHECK(torso.abdomen.indices[0] == 0u);
	SILK_TEST_CHECK(torso.abdomen.indices[1] == 1u);
	SILK_TEST_CHECK(torso.abdomen.indices[2] == (uint32_t)(abdomen_stride + 1u));

	for (mesh_index = 0u; mesh_index < 2u; ++mesh_index)
	{
		const SilkGeometryMesh *mesh =
			mesh_index == 0u ? &torso.yoke : &torso.abdomen;
		size_t vertex_index;
		size_t index;

		for (vertex_index = 0u; vertex_index < mesh->vertex_count; ++vertex_index)
		{
			SilkVec3 position = mesh->positions[vertex_index];
			SilkVec3 normal = mesh->normals[vertex_index];
			double normal_length = hypot(
				hypot((double)normal.x, (double)normal.y), (double)normal.z);
			double dx = (double)position.x - (double)mesh->bounds_center.x;
			double dy = (double)position.y - (double)mesh->bounds_center.y;
			double dz = (double)position.z - (double)mesh->bounds_center.z;

			SILK_TEST_CHECK(isfinite(position.x) && isfinite(position.y) &&
				isfinite(position.z));
			SILK_TEST_CHECK(isfinite(normal.x) && isfinite(normal.y) &&
				isfinite(normal.z));
			SILK_TEST_CHECK(normal_length == 0.0 ||
				silk_test_near((float)normal_length, 1.0f, 2.0e-4f));
			SILK_TEST_CHECK(isfinite(mesh->uvs[2u * vertex_index]) &&
				isfinite(mesh->uvs[2u * vertex_index + 1u]));
			SILK_TEST_CHECK(dx * dx + dy * dy + dz * dz <=
				(double)mesh->bounds_radius * (double)mesh->bounds_radius + 1.0e-6);
		}
		for (index = 0u; index < mesh->index_count; ++index)
			SILK_TEST_CHECK((size_t)mesh->indices[index] < mesh->vertex_count);
	}

	for (mesh_index = 0u; mesh_index < torso.height_above_band_count; ++mesh_index)
		SILK_TEST_CHECK(isfinite(torso.height_above_band[mesh_index]));

	invalid_profiles = profiles;
	invalid_profiles.initialized = 0;
	SILK_TEST_CHECK(!silk_geometry_build_torso_geometry(
		&invalid_profiles, &failed));
	SILK_TEST_CHECK(failed.initialized == 0 &&
		failed.yoke.positions == NULL && failed.abdomen.positions == NULL &&
		failed.height_above_band == NULL);
	occupied.initialized = 1;
	SILK_TEST_CHECK(!silk_geometry_build_torso_geometry(&profiles, &occupied));
	SILK_TEST_CHECK(occupied.initialized == 1 &&
		occupied.yoke.positions == NULL && occupied.height_above_band == NULL);

	silk_geometry_destroy_torso_geometry(&torso);
	silk_geometry_destroy_torso_geometry(&torso);
	silk_geometry_destroy_torso_geometry(&failed);
	silk_geometry_destroy_torso_geometry(&occupied);
	silk_geometry_destroy_torso_geometry(NULL);
	SILK_TEST_CHECK(torso.initialized == 0 &&
		torso.yoke.positions == NULL && torso.abdomen.positions == NULL &&
		torso.height_above_band == NULL &&
		torso.height_above_band_count == 0u);
	return 1;
}

static int silk_test_prepare_stocking_pick(
	const SilkStockingMesh *mesh,
	size_t row,
	size_t column,
	SilkRendererPick *pick)
{
	const size_t columns = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS;
	const size_t stride = columns + 1u;
	const size_t a = row * stride + column;
	const uint32_t expected_vertices[3] = {
		(uint32_t)a,
		(uint32_t)(a + 1u),
		(uint32_t)(a + stride + 1u)
	};
	const double weights[3] = {0.6, 0.3, 0.1};
	size_t index_offset;
	size_t corner;
	int found = 0;
	double position[3] = {0.0, 0.0, 0.0};

	if (mesh == NULL || pick == NULL ||
		row >= (size_t)SILK_GEOMETRY_LEG_GRID_ROWS ||
		column >= columns)
		return 0;

	for (index_offset = 0u; index_offset + 2u < mesh->index_count; index_offset += 3u)
	{
		if (mesh->indices[index_offset] == expected_vertices[0] &&
			mesh->indices[index_offset + 1u] == expected_vertices[1] &&
			mesh->indices[index_offset + 2u] == expected_vertices[2])
		{
			found = 1;
			break;
		}
	}
	if (!found)
		return 0;

	*pick = (SilkRendererPick){0};
	pick->disposition = SILK_RENDERER_PICK_DISPOSITION_STOCKING;
	pick->surface = mesh->side < 0 ?
		SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT :
		SILK_RENDERER_PICK_SURFACE_STOCKING_RIGHT;
	pick->triangle_index = index_offset / 3u;
	pick->ray_distance = 1.0f;
	for (corner = 0u; corner < 3u; ++corner)
	{
		const uint32_t vertex_index = mesh->indices[index_offset + corner];
		const SilkVec3 vertex = mesh->rest_positions[vertex_index];

		pick->vertex_indices[corner] = vertex_index;
		pick->barycentric[corner] = (float)weights[corner];
		pick->uv[0] += (float)(weights[corner] *
			(double)mesh->uvs[(size_t)vertex_index * 2u]);
		pick->uv[1] += (float)(weights[corner] *
			(double)mesh->uvs[(size_t)vertex_index * 2u + 1u]);
		position[0] += weights[corner] * (double)vertex.x;
		position[1] += weights[corner] * (double)vertex.y;
		position[2] += weights[corner] * (double)vertex.z;
	}
	pick->position = (SilkVec3){
		(float)position[0], (float)position[1], (float)position[2]};
	return 1;
}

static int silk_test_stocking_leg_patch(const SilkSceneGeometry *scene)
{
	const SilkStockingMesh *mesh;
	SilkStockingPatch patch = {0};
	SilkStockingPatch failed_patch = {0};
	SilkStockingPatch occupied_patch = {0};
	SilkStockingPatch saddle_patch = {0};
	SilkRendererPick pick = {0};
	SilkRendererPick saddle_pick = {0};
	SilkRendererPick bad_pick;
	SilkRendererPick rise_pick = {0};
	const size_t columns = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS;
	const size_t rows = (size_t)SILK_GEOMETRY_LEG_GRID_ROWS;
	const size_t stride = columns + 1u;
	const size_t seam_row = 80u;
	const size_t seam_zero_vertex = seam_row * stride;
	const size_t seam_last_vertex = seam_zero_vertex + columns - 1u;
	size_t center_x;
	size_t center_y;
	size_t center_vertex;
	size_t seam_zero_node = 0u;
	size_t seam_last_node = 0u;
	size_t node_index;
	int found_seam_zero = 0;
	int found_seam_last = 0;

	SILK_TEST_CHECK(scene != NULL && scene->initialized == 1);
	mesh = &scene->stockings[0];
	SILK_TEST_CHECK(mesh->side == -1);
	SILK_TEST_CHECK(silk_test_prepare_stocking_pick(
		mesh, seam_row, columns - 1u, &pick));
	SILK_TEST_CHECK(pick.position.y <= 2.72f);
	SILK_TEST_CHECK(silk_stocking_build_leg_patch(
		&scene->profiles, mesh, &pick, &patch));
	SILK_TEST_CHECK(patch.initialized == 1);
	SILK_TEST_CHECK(patch.side == -1);
	SILK_TEST_CHECK(patch.node_count > 0u);
	SILK_TEST_CHECK(patch.neighbor_count > 0u);
	SILK_TEST_CHECK(patch.contact_face_count > 0u);

	center_x = (size_t)floor((double)pick.uv[0] * (double)columns + 0.5);
	center_y = (size_t)floor((double)pick.uv[1] * (double)rows + 0.5);
	center_vertex = center_y * stride + center_x;
	SILK_TEST_CHECK(center_x == columns - 1u);
	SILK_TEST_CHECK(center_y == seam_row);
	SILK_TEST_CHECK(patch.anchor_position_offset == 3u * center_vertex);
	SILK_TEST_CHECK(patch.anchor_position_offset != center_vertex);

	for (node_index = 0u; node_index < patch.node_count; ++node_index)
	{
		const SilkStockingPatchNode *node = &patch.nodes[node_index];
		size_t neighbor;

		SILK_TEST_CHECK((size_t)node->vertex_index < mesh->vertex_count);
		SILK_TEST_CHECK(node->row == (uint32_t)(node->vertex_index / stride));
		SILK_TEST_CHECK(isfinite((double)node->weight) &&
			node->weight > 0.0f && node->weight <= 1.0f);
		SILK_TEST_CHECK(isfinite((double)node->load_weight) &&
			node->load_weight > 0.0f && node->load_weight <= 1.0f);
		SILK_TEST_CHECK(silk_test_near(node->displacement.x, 0.0f, 0.0f) &&
			silk_test_near(node->displacement.y, 0.0f, 0.0f) &&
			silk_test_near(node->displacement.z, 0.0f, 0.0f));
		SILK_TEST_CHECK(silk_test_near(node->velocity.x, 0.0f, 0.0f) &&
			silk_test_near(node->velocity.y, 0.0f, 0.0f) &&
			silk_test_near(node->velocity.z, 0.0f, 0.0f));
		SILK_TEST_CHECK(node->neighbor_offset <= patch.neighbor_count);
		SILK_TEST_CHECK(node->neighbor_count <=
			patch.neighbor_count - node->neighbor_offset);
		for (neighbor = 0u; neighbor < node->neighbor_count; ++neighbor)
			SILK_TEST_CHECK(
				(size_t)patch.neighbors[node->neighbor_offset + neighbor] <
				patch.node_count);

		if ((size_t)node->vertex_index == seam_zero_vertex)
		{
			seam_zero_node = node_index;
			found_seam_zero = 1;
		}
		if ((size_t)node->vertex_index == seam_last_vertex)
		{
			seam_last_node = node_index;
			found_seam_last = 1;
		}
	}
	SILK_TEST_CHECK(found_seam_zero);
	SILK_TEST_CHECK(found_seam_last);
	if (found_seam_zero && found_seam_last)
	{
		const SilkStockingPatchNode *node = &patch.nodes[seam_zero_node];
		size_t neighbor;
		int wraps_left = 0;

		for (neighbor = 0u; neighbor < node->neighbor_count; ++neighbor)
			if ((size_t)patch.neighbors[node->neighbor_offset + neighbor] ==
				seam_last_node)
				wraps_left = 1;
		SILK_TEST_CHECK(wraps_left);
	}

	for (node_index = 0u;
		node_index < patch.contact_face_count * 4u;
		++node_index)
	{
		const uint32_t offset = patch.contact_face_position_offsets[node_index];
		SILK_TEST_CHECK(offset % 3u == 0u);
		SILK_TEST_CHECK((size_t)(offset / 3u) < mesh->vertex_count);
	}

	bad_pick = pick;
	bad_pick.uv[0] = NAN;
	SILK_TEST_CHECK(!silk_stocking_build_leg_patch(
		&scene->profiles, mesh, &bad_pick, &failed_patch));
	SILK_TEST_CHECK(failed_patch.initialized == 0 &&
		failed_patch.nodes == NULL &&
		failed_patch.neighbors == NULL &&
		failed_patch.contact_face_position_offsets == NULL);

	bad_pick = pick;
	bad_pick.position.y = 0.0f;
	SILK_TEST_CHECK(!silk_stocking_build_leg_patch(
		&scene->profiles, mesh, &bad_pick, &failed_patch));
	SILK_TEST_CHECK(failed_patch.initialized == 0 &&
		failed_patch.nodes == NULL);

	SILK_TEST_CHECK(silk_test_prepare_stocking_pick(
		mesh, 130u, columns / 2u, &rise_pick));
	SILK_TEST_CHECK(rise_pick.position.y > 2.72f);
	SILK_TEST_CHECK(!silk_stocking_build_leg_patch(
		&scene->profiles, mesh, &rise_pick, &failed_patch));
	SILK_TEST_CHECK(failed_patch.initialized == 0 &&
		failed_patch.nodes == NULL);

	bad_pick = pick;
	bad_pick.surface = SILK_RENDERER_PICK_SURFACE_STOCKING_RIGHT;
	SILK_TEST_CHECK(!silk_stocking_build_leg_patch(
		&scene->profiles, mesh, &bad_pick, &failed_patch));

	SILK_TEST_CHECK(silk_test_prepare_stocking_pick(
		mesh, 90u, 96u, &saddle_pick));
	SILK_TEST_CHECK(saddle_pick.position.y <= 2.72f);
	SILK_TEST_CHECK(silk_stocking_build_leg_patch(
		&scene->profiles, mesh, &saddle_pick, &saddle_patch));
	{
		const size_t before_cut_vertex = 113u * stride + 96u;
		const size_t in_cut_vertex = 115u * stride + 96u;
		int found_before_cut = 0;
		int found_in_cut = 0;
		size_t patch_node;

		for (patch_node = 0u; patch_node < saddle_patch.node_count; ++patch_node)
		{
			if ((size_t)saddle_patch.nodes[patch_node].vertex_index == before_cut_vertex)
				found_before_cut = 1;
			if ((size_t)saddle_patch.nodes[patch_node].vertex_index == in_cut_vertex)
				found_in_cut = 1;
		}
		SILK_TEST_CHECK(found_before_cut);
		SILK_TEST_CHECK(!found_in_cut);
	}

	occupied_patch.initialized = 1;
	SILK_TEST_CHECK(!silk_stocking_build_leg_patch(
		&scene->profiles, mesh, &pick, &occupied_patch));
	SILK_TEST_CHECK(occupied_patch.initialized == 1 &&
		occupied_patch.nodes == NULL);

	silk_stocking_destroy_patch(&patch);
	silk_stocking_destroy_patch(&patch);
	silk_stocking_destroy_patch(&failed_patch);
	silk_stocking_destroy_patch(&saddle_patch);
	silk_stocking_destroy_patch(&occupied_patch);
	silk_stocking_destroy_patch(NULL);
	SILK_TEST_CHECK(patch.initialized == 0 &&
		patch.nodes == NULL && patch.neighbors == NULL &&
		patch.contact_face_position_offsets == NULL &&
		patch.node_count == 0u && patch.neighbor_count == 0u &&
		patch.contact_face_count == 0u);
	return 1;
}


static int silk_test_prepare_stocking_vertex_pick(
	const SilkStockingMesh *mesh,
	uint32_t vertex_index,
	SilkRendererPick *pick)
{
	size_t index_offset;
	size_t corner;
	if (mesh == NULL || pick == NULL ||
		(size_t)vertex_index >= mesh->vertex_count ||
		mesh->indices == NULL || mesh->rest_positions == NULL ||
		mesh->uvs == NULL)
	{
		return 0;
	}

	for (index_offset = 0u;
		index_offset + 2u < mesh->index_count;
		index_offset += 3u)
	{
		size_t hit_corner = 3u;
		for (corner = 0u; corner < 3u; ++corner)
			if (mesh->indices[index_offset + corner] == vertex_index)
				hit_corner = corner;
		if (hit_corner < 3u)
		{
			*pick = (SilkRendererPick){0};
			pick->disposition = SILK_RENDERER_PICK_DISPOSITION_STOCKING;
			pick->surface = mesh->side < 0 ?
				SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT :
				SILK_RENDERER_PICK_SURFACE_STOCKING_RIGHT;
			pick->triangle_index = index_offset / 3u;
			pick->ray_distance = 1.0f;
			for (corner = 0u; corner < 3u; ++corner)
			{
				const uint32_t index = mesh->indices[index_offset + corner];
				pick->vertex_indices[corner] = index;
				pick->barycentric[corner] = corner == hit_corner ? 1.0f : 0.0f;
			}
			pick->uv[0] = mesh->uvs[(size_t)vertex_index * 2u];
			pick->uv[1] = mesh->uvs[(size_t)vertex_index * 2u + 1u];
			pick->position = mesh->rest_positions[vertex_index];
			return 1;
		}
	}
	return 0;
}

static int silk_test_stocking_rise_patch(const SilkSceneGeometry *scene)
{
	const SilkRiseStitchGraph *graph;
	SilkStockingRisePatch patch = {0};
	SilkStockingRisePatch failed_patch = {0};
	SilkStockingRisePatch occupied_patch = {0};
	SilkRendererPick pick = {0};
	SilkRendererPick bad_pick;
	uint32_t anchor_stitch = SILK_GEOMETRY_INVALID_RISE_ID;
	uint32_t anchor_vertex = SILK_GEOMETRY_INVALID_RISE_ID;
	uint32_t anchor_chart = UINT32_MAX;
	size_t graph_node_index;
	size_t node_index;
	int found_anchor = 0;
	int found_anchor_node = 0;
	int found_cross_chart_copy = 0;

	SILK_TEST_CHECK(scene != NULL && scene->initialized == 1);
	graph = &scene->rise_stitches;
	SILK_TEST_CHECK(graph->node_count > 0u);
	SILK_TEST_CHECK(graph->joined_stitch_count > 0u);

	/*
	 * Pick a joined stitch below the source tightsTop cutoff. This forces the
	 * patch to cross the two UV charts while still testing a real indexed hit.
	 */
	for (graph_node_index = 0u;
		graph_node_index < graph->node_count && !found_anchor;
		++graph_node_index)
	{
		const SilkRiseStitchNode *graph_node = &graph->nodes[graph_node_index];
		size_t copy_index;
		int has_left_copy = 0;
		int has_right_copy = 0;
		if (graph_node->copy_count < 2u ||
			graph_node->rest_position.y <= 2.72f ||
			graph_node->rest_position.y >= 4.003f ||
			graph_node->copy_offset > graph->copy_count ||
			graph_node->copy_count > graph->copy_count - graph_node->copy_offset)
		{
			continue;
		}
		for (copy_index = 0u; copy_index < graph_node->copy_count; ++copy_index)
		{
			const SilkRiseStitchCopy *copy =
				&graph->copies[graph_node->copy_offset + copy_index];
			if (copy->chart_index == 0u)
				has_left_copy = 1;
			else if (copy->chart_index == 1u)
				has_right_copy = 1;
		}
		if (!has_left_copy || !has_right_copy)
			continue;
		for (copy_index = 0u; copy_index < graph_node->copy_count; ++copy_index)
		{
			const SilkRiseStitchCopy *copy =
				&graph->copies[graph_node->copy_offset + copy_index];
			if (copy->chart_index > 1u)
				continue;
			if (!silk_test_prepare_stocking_vertex_pick(
				&scene->stockings[copy->chart_index],
				copy->vertex_index,
				&pick))
			{
				continue;
			}
			if (pick.position.y <= 2.72f)
				continue;
			anchor_stitch = (uint32_t)graph_node_index;
			anchor_vertex = copy->vertex_index;
			anchor_chart = copy->chart_index;
			found_anchor = 1;
			break;
		}
	}
	SILK_TEST_CHECK(found_anchor);
	if (!found_anchor)
		return 0;

	SILK_TEST_CHECK(silk_stocking_build_rise_patch(
		graph, scene->stockings, &pick, &patch));
	SILK_TEST_CHECK(patch.initialized == 1);
	SILK_TEST_CHECK(patch.node_count > 0u);
	SILK_TEST_CHECK(patch.copy_count >= 2u);
	SILK_TEST_CHECK(patch.anchor_chart_index == anchor_chart);
	SILK_TEST_CHECK(patch.anchor_position_offset == (size_t)anchor_vertex * 3u);
	SILK_TEST_CHECK(patch.mesh_mask == 3u);

	for (node_index = 0u; node_index < patch.node_count; ++node_index)
	{
		const SilkStockingRisePatchNode *node = &patch.nodes[node_index];
		const SilkRiseStitchNode *source_node;
		const SilkRiseStitchCopy *source_copies;
		const SilkStockingMesh *representative_mesh;
		size_t copy_index;
		size_t neighbor_index;

		SILK_TEST_CHECK((size_t)node->stitch_id < graph->node_count);
		source_node = &graph->nodes[node->stitch_id];
		source_copies = &graph->copies[source_node->copy_offset];
		SILK_TEST_CHECK(node->chart_index == source_copies[0].chart_index);
		SILK_TEST_CHECK(node->vertex_index == source_copies[0].vertex_index);
		SILK_TEST_CHECK(node->row ==
			node->vertex_index / (uint32_t)(SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u));
		SILK_TEST_CHECK(node->copy_count == source_node->copy_count);
		SILK_TEST_CHECK(node->copy_offset <= patch.copy_count);
		SILK_TEST_CHECK(node->copy_count <= patch.copy_count - node->copy_offset);
		SILK_TEST_CHECK(node->neighbor_offset <= patch.neighbor_count);
		SILK_TEST_CHECK(node->neighbor_count <=
			patch.neighbor_count - node->neighbor_offset);
		SILK_TEST_CHECK(isfinite((double)node->weight) &&
			node->weight > 0.0f && node->weight <= 1.0f);
		SILK_TEST_CHECK(isfinite((double)node->load_weight) &&
			node->load_weight > 0.0f && node->load_weight <= 1.0f);
		SILK_TEST_CHECK(node->rest_normal.x ==
			scene->stockings[node->chart_index].rest_normals[node->vertex_index].x);
		SILK_TEST_CHECK(node->rest_normal.y ==
			scene->stockings[node->chart_index].rest_normals[node->vertex_index].y);
		SILK_TEST_CHECK(node->rest_normal.z ==
			scene->stockings[node->chart_index].rest_normals[node->vertex_index].z);
		SILK_TEST_CHECK(silk_test_near(node->displacement.x, 0.0f, 0.0f) &&
			silk_test_near(node->displacement.y, 0.0f, 0.0f) &&
			silk_test_near(node->displacement.z, 0.0f, 0.0f));
		SILK_TEST_CHECK(silk_test_near(node->velocity.x, 0.0f, 0.0f) &&
			silk_test_near(node->velocity.y, 0.0f, 0.0f) &&
			silk_test_near(node->velocity.z, 0.0f, 0.0f));
		representative_mesh = &scene->stockings[node->chart_index];
		SILK_TEST_CHECK((size_t)node->vertex_index < representative_mesh->vertex_count);
		SILK_TEST_CHECK(representative_mesh->rest_positions[node->vertex_index].y <
			4.003f);

		for (copy_index = 0u; copy_index < node->copy_count; ++copy_index)
		{
			const SilkRiseStitchCopy *copy =
				&patch.copies[node->copy_offset + copy_index];
			const SilkRiseStitchCopy *source_copy =
				&source_copies[copy_index];
			SILK_TEST_CHECK(copy->chart_index == source_copy->chart_index);
			SILK_TEST_CHECK(copy->vertex_index == source_copy->vertex_index);
			if (copy->chart_index == 0u)
				found_cross_chart_copy |= 1;
			if (copy->chart_index == 1u)
				found_cross_chart_copy |= 2;
		}

		for (neighbor_index = 0u;
			neighbor_index < node->neighbor_count;
			++neighbor_index)
		{
			const uint32_t local_neighbor =
				patch.neighbors[node->neighbor_offset + neighbor_index];
			uint32_t neighbor_stitch;
			size_t source_neighbor;
			int found_source_edge = 0;

			SILK_TEST_CHECK((size_t)local_neighbor < patch.node_count);
			if ((size_t)local_neighbor >= patch.node_count)
				continue;
			neighbor_stitch = patch.nodes[local_neighbor].stitch_id;
			for (source_neighbor = 0u;
				source_neighbor < source_node->adjacent_count;
				++source_neighbor)
				if (graph->adjacent_ids[
					source_node->adjacent_offset + source_neighbor] == neighbor_stitch)
					found_source_edge = 1;
			SILK_TEST_CHECK(found_source_edge);
		}

		if (node->stitch_id == anchor_stitch)
		{
			found_anchor_node = 1;
			SILK_TEST_CHECK(node->weight > 0.999f);
			SILK_TEST_CHECK(node->load_weight > 0.999f);
			SILK_TEST_CHECK(node->copy_count >= 2u);
		}
	}
	SILK_TEST_CHECK(found_anchor_node);
	SILK_TEST_CHECK(found_cross_chart_copy == 3);

	bad_pick = pick;
	bad_pick.barycentric[0] = NAN;
	SILK_TEST_CHECK(!silk_stocking_build_rise_patch(
		graph, scene->stockings, &bad_pick, &failed_patch));
	SILK_TEST_CHECK(failed_patch.initialized == 0 &&
		failed_patch.nodes == NULL && failed_patch.neighbors == NULL &&
		failed_patch.copies == NULL);

	occupied_patch.initialized = 1;
	SILK_TEST_CHECK(!silk_stocking_build_rise_patch(
		graph, scene->stockings, &pick, &occupied_patch));
	SILK_TEST_CHECK(occupied_patch.initialized == 1 &&
		occupied_patch.nodes == NULL && occupied_patch.copies == NULL);

	silk_stocking_destroy_rise_patch(&patch);
	silk_stocking_destroy_rise_patch(&patch);
	silk_stocking_destroy_rise_patch(&failed_patch);
	silk_stocking_destroy_rise_patch(&occupied_patch);
	silk_stocking_destroy_rise_patch(NULL);
	SILK_TEST_CHECK(patch.initialized == 0 &&
		patch.nodes == NULL && patch.neighbors == NULL &&
		patch.copies == NULL && patch.node_count == 0u &&
		patch.neighbor_count == 0u && patch.copy_count == 0u);
	return 1;
}
#define SILK_TEST_SKIRT_CLEARANCE_SURFACE_COUNT 8u
#define SILK_TEST_SKIRT_CLEARANCE_BUCKET_COUNT 128u
#define SILK_TEST_SKIRT_CLEARANCE_FIRST_ROW (SILK_SKIRT_RENDER_ROWS - 6u)

typedef enum SilkTestSkirtClearanceSampleKind
{
	SILK_TEST_SKIRT_CLEARANCE_SAMPLE_VERTEX = 0,
	SILK_TEST_SKIRT_CLEARANCE_SAMPLE_EDGE_MIDPOINT = 1,
	SILK_TEST_SKIRT_CLEARANCE_SAMPLE_TRIANGLE_INTERIOR = 2
} SilkTestSkirtClearanceSampleKind;

typedef struct SilkTestSkirtTriangleRef
{
	size_t mesh_index;
	size_t triangle_index;
} SilkTestSkirtTriangleRef;

typedef struct SilkTestSkirtTriangleBuckets
{
	const SilkVec3 *surface_positions[SILK_TEST_SKIRT_CLEARANCE_SURFACE_COUNT];
	const uint32_t *surface_indices[SILK_TEST_SKIRT_CLEARANCE_SURFACE_COUNT];
	size_t surface_vertex_counts[SILK_TEST_SKIRT_CLEARANCE_SURFACE_COUNT];
	size_t surface_index_counts[SILK_TEST_SKIRT_CLEARANCE_SURFACE_COUNT];
	SilkTestSkirtTriangleRef *entries;
	size_t entry_count;
	size_t bucket_offsets[SILK_TEST_SKIRT_CLEARANCE_BUCKET_COUNT + 1u];
} SilkTestSkirtTriangleBuckets;

typedef struct SilkTestSkirtTriangleClearance
{
	size_t sample_count;
	size_t hit_count;
	size_t miss_count;
	size_t candidate_triangle_count;
	double minimum_clearance;
	double maximum_penetration;
	double maximum_hull_underestimate;
	size_t minimum_row;
	size_t minimum_column;
	size_t minimum_skirt_triangle;
	unsigned int minimum_sample_index;
	SilkTestSkirtClearanceSampleKind minimum_sample_kind;
	SilkVec3 minimum_point;
	int minimum_mesh;
	size_t minimum_triangle;
	size_t maximum_underestimate_row;
	size_t maximum_underestimate_column;
	size_t maximum_underestimate_skirt_triangle;
	unsigned int maximum_underestimate_sample_index;
	SilkTestSkirtClearanceSampleKind maximum_underestimate_sample_kind;
	SilkVec3 maximum_underestimate_point;
	int maximum_underestimate_mesh;
	size_t maximum_underestimate_triangle;
} SilkTestSkirtTriangleClearance;

static const char *silk_test_skirt_surface_name(int mesh)
{
	switch (mesh)
	{
		case 0: return "torso_yoke";
		case 1: return "torso_abdomen";
		case 2: return "leg_skin_left";
		case 3: return "leg_skin_right";
		case 4: return "pelvic_saddle";
		case 5: return "briefs";
		case 6: return "stocking_left";
		case 7: return "stocking_right";
		default: return "none";
	}
}

static double silk_test_cross_2d(double ax, double az, double bx, double bz)
{
	return ax * bz - az * bx;
}

/*
 * A horizontal triangle is coplanar with the radial ray plane. The 3D
 * Moller-Trumbore determinant is zero, so intersect the projected x/z
 * triangle edges and return the farthest non-negative ray parameter.
 */
static int silk_test_ray_horizontal_triangle(
	const double origin[3],
	const double direction[3],
	const SilkVec3 *a,
	const SilkVec3 *b,
	const SilkVec3 *c,
	double *distance,
	int *intersects)
{
	const SilkVec3 *vertices[3] = {a, b, c};
	const double direction_length_squared =
		direction[0] * direction[0] + direction[2] * direction[2];
	double maximum = 0.0;
	int found = 0;
	size_t edge;

	if (direction_length_squared <= 1.0e-24 ||
		!isfinite(direction_length_squared))
		return 0;

	for (edge = 0u; edge < 3u; ++edge)
	{
		const SilkVec3 *from = vertices[edge];
		const SilkVec3 *to = vertices[edge == 2u ? 0u : edge + 1u];
		const double edge_x = (double)to->x - (double)from->x;
		const double edge_z = (double)to->z - (double)from->z;
		const double offset_x = (double)from->x - origin[0];
		const double offset_z = (double)from->z - origin[2];
		const double denominator = silk_test_cross_2d(
			direction[0], direction[2], edge_x, edge_z);

		if (fabs(denominator) > 1.0e-12)
		{
			const double ray_t = silk_test_cross_2d(
				offset_x, offset_z, edge_x, edge_z) / denominator;
			const double edge_t = silk_test_cross_2d(
				offset_x, offset_z, direction[0], direction[2]) / denominator;

			if (!isfinite(ray_t) || !isfinite(edge_t))
				return 0;
			if (ray_t >= -1.0e-8 &&
				edge_t >= -1.0e-9 && edge_t <= 1.0 + 1.0e-9)
			{
				const double candidate = fmax(0.0, ray_t);
				if (!found || candidate > maximum)
					maximum = candidate;
				found = 1;
			}
		}
		else if (fabs(silk_test_cross_2d(
				offset_x, offset_z, direction[0], direction[2])) <= 1.0e-9)
		{
			const double to_x = (double)to->x - origin[0];
			const double to_z = (double)to->z - origin[2];
			const double first_t =
				(offset_x * direction[0] + offset_z * direction[2]) /
				direction_length_squared;
			const double last_t =
				(to_x * direction[0] + to_z * direction[2]) /
				direction_length_squared;

			if (!isfinite(first_t) || !isfinite(last_t))
				return 0;
			if (first_t >= -1.0e-8)
			{
				const double candidate = fmax(0.0, first_t);
				if (!found || candidate > maximum)
					maximum = candidate;
				found = 1;
			}
			if (last_t >= -1.0e-8)
			{
				const double candidate = fmax(0.0, last_t);
				if (!found || candidate > maximum)
					maximum = candidate;
				found = 1;
			}
		}
	}

	*intersects = found;
	if (found)
		*distance = maximum;
	return 1;
}

/*
 * Independent Moller-Trumbore query against the original indexed triangles.
 * The ray is horizontal and starts at the skirt hull's radial center.
 */
static int silk_test_ray_triangle_intersection(
	const double origin[3],
	const double direction[3],
	const SilkVec3 *a,
	const SilkVec3 *b,
	const SilkVec3 *c,
	double *distance,
	int *intersects)
{
	double edge1[3];
	double edge2[3];
	double p[3];
	double determinant;
	double inverse_determinant;
	double translated[3];
	double u;
	double q[3];
	double v;
	double ray_distance;

	if (origin == NULL || direction == NULL || a == NULL || b == NULL ||
		c == NULL || distance == NULL || intersects == NULL)
		return 0;

	*intersects = 0;
	edge1[0] = (double)b->x - (double)a->x;
	edge1[1] = (double)b->y - (double)a->y;
	edge1[2] = (double)b->z - (double)a->z;
	edge2[0] = (double)c->x - (double)a->x;
	edge2[1] = (double)c->y - (double)a->y;
	edge2[2] = (double)c->z - (double)a->z;
	p[0] = direction[1] * edge2[2] - direction[2] * edge2[1];
	p[1] = direction[2] * edge2[0] - direction[0] * edge2[2];
	p[2] = direction[0] * edge2[1] - direction[1] * edge2[0];
	determinant = edge1[0] * p[0] + edge1[1] * p[1] + edge1[2] * p[2];

	if (!isfinite(determinant))
		return 0;
	if (fabs(determinant) <= 1.0e-12)
	{
		if (a->y == b->y && a->y == c->y &&
			fabs(origin[1] - (double)a->y) <= 1.0e-7)
		{
			return silk_test_ray_horizontal_triangle(
				origin, direction, a, b, c, distance, intersects);
		}
		return 1;
	}

	inverse_determinant = 1.0 / determinant;
	translated[0] = origin[0] - (double)a->x;
	translated[1] = origin[1] - (double)a->y;
	translated[2] = origin[2] - (double)a->z;
	u = (translated[0] * p[0] + translated[1] * p[1] +
		translated[2] * p[2]) * inverse_determinant;
	if (!isfinite(u))
		return 0;
	if (u < -1.0e-9 || u > 1.0 + 1.0e-9)
		return 1;

	q[0] = translated[1] * edge1[2] - translated[2] * edge1[1];
	q[1] = translated[2] * edge1[0] - translated[0] * edge1[2];
	q[2] = translated[0] * edge1[1] - translated[1] * edge1[0];
	v = (direction[0] * q[0] + direction[1] * q[1] +
		direction[2] * q[2]) * inverse_determinant;
	if (!isfinite(v))
		return 0;
	if (v < -1.0e-9 || u + v > 1.0 + 1.0e-9)
		return 1;

	ray_distance = (edge2[0] * q[0] + edge2[1] * q[1] +
		edge2[2] * q[2]) * inverse_determinant;
	if (!isfinite(ray_distance))
		return 0;
	if (ray_distance < -1.0e-8)
		return 1;

	*distance = fmax(0.0, ray_distance);
	*intersects = 1;
	return 1;
}

static int silk_test_skirt_triangle_bucket_range(
	double minimum_y,
	double maximum_y,
	size_t *first_bucket,
	size_t *last_bucket,
	int *overlaps)
{
	const double range_minimum = (double)SILK_SKIRT_HULL_MIN_Y;
	const double range_maximum = (double)SILK_SKIRT_HULL_MAX_Y;
	const double bucket_height =
		(range_maximum - range_minimum) /
		(double)SILK_TEST_SKIRT_CLEARANCE_BUCKET_COUNT;
	double clipped_minimum;
	double clipped_maximum;
	size_t first;
	size_t last;

	if (first_bucket == NULL || last_bucket == NULL || overlaps == NULL ||
		!isfinite(minimum_y) || !isfinite(maximum_y) ||
		minimum_y > maximum_y || !isfinite(bucket_height) || bucket_height <= 0.0)
		return 0;

	*overlaps = 0;
	if (maximum_y < range_minimum - 1.0e-7 ||
		minimum_y > range_maximum + 1.0e-7)
		return 1;

	clipped_minimum = fmax(range_minimum, minimum_y - 1.0e-7);
	clipped_maximum = fmin(range_maximum, maximum_y + 1.0e-7);
	if (clipped_minimum > clipped_maximum)
		return 1;

	first = (size_t)floor((clipped_minimum - range_minimum) / bucket_height);
	last = (size_t)floor((clipped_maximum - range_minimum) / bucket_height);
	if (first >= (size_t)SILK_TEST_SKIRT_CLEARANCE_BUCKET_COUNT)
		first = (size_t)SILK_TEST_SKIRT_CLEARANCE_BUCKET_COUNT - 1u;
	if (last >= (size_t)SILK_TEST_SKIRT_CLEARANCE_BUCKET_COUNT)
		last = (size_t)SILK_TEST_SKIRT_CLEARANCE_BUCKET_COUNT - 1u;
	if (first > last)
		return 0;

	*first_bucket = first;
	*last_bucket = last;
	*overlaps = 1;
	return 1;
}

static int silk_test_build_skirt_triangle_buckets(
	const SilkSceneGeometry *scene,
	SilkTestSkirtTriangleBuckets *buckets)
{
	size_t bucket_counts[SILK_TEST_SKIRT_CLEARANCE_BUCKET_COUNT] = {0};
	size_t bucket_cursors[SILK_TEST_SKIRT_CLEARANCE_BUCKET_COUNT];
	size_t mesh_index;
	size_t total_entries = 0u;

	if (scene == NULL || scene->initialized != 1 || buckets == NULL)
		return 0;

	*buckets = (SilkTestSkirtTriangleBuckets){0};
	buckets->surface_positions[0] = scene->torso.yoke.positions;
	buckets->surface_positions[1] = scene->torso.abdomen.positions;
	buckets->surface_positions[2] = scene->leg_skin[0].positions;
	buckets->surface_positions[3] = scene->leg_skin[1].positions;
	buckets->surface_positions[4] = scene->pelvic_saddle.positions;
	buckets->surface_positions[5] = scene->briefs.positions;
	buckets->surface_positions[6] = scene->stockings[0].rest_positions;
	buckets->surface_positions[7] = scene->stockings[1].rest_positions;
	buckets->surface_indices[0] = scene->torso.yoke.indices;
	buckets->surface_indices[1] = scene->torso.abdomen.indices;
	buckets->surface_indices[2] = scene->leg_skin[0].indices;
	buckets->surface_indices[3] = scene->leg_skin[1].indices;
	buckets->surface_indices[4] = scene->pelvic_saddle.indices;
	buckets->surface_indices[5] = scene->briefs.indices;
	buckets->surface_indices[6] = scene->stockings[0].indices;
	buckets->surface_indices[7] = scene->stockings[1].indices;
	buckets->surface_vertex_counts[0] = scene->torso.yoke.vertex_count;
	buckets->surface_vertex_counts[1] = scene->torso.abdomen.vertex_count;
	buckets->surface_vertex_counts[2] = scene->leg_skin[0].vertex_count;
	buckets->surface_vertex_counts[3] = scene->leg_skin[1].vertex_count;
	buckets->surface_vertex_counts[4] = scene->pelvic_saddle.vertex_count;
	buckets->surface_vertex_counts[5] = scene->briefs.vertex_count;
	buckets->surface_vertex_counts[6] = scene->stockings[0].vertex_count;
	buckets->surface_vertex_counts[7] = scene->stockings[1].vertex_count;
	buckets->surface_index_counts[0] = scene->torso.yoke.index_count;
	buckets->surface_index_counts[1] = scene->torso.abdomen.index_count;
	buckets->surface_index_counts[2] = scene->leg_skin[0].index_count;
	buckets->surface_index_counts[3] = scene->leg_skin[1].index_count;
	buckets->surface_index_counts[4] = scene->pelvic_saddle.index_count;
	buckets->surface_index_counts[5] = scene->briefs.index_count;
	buckets->surface_index_counts[6] = scene->stockings[0].index_count;
	buckets->surface_index_counts[7] = scene->stockings[1].index_count;

	for (mesh_index = 0u;
		mesh_index < (size_t)SILK_TEST_SKIRT_CLEARANCE_SURFACE_COUNT;
		++mesh_index)
	{
		const SilkVec3 *positions = buckets->surface_positions[mesh_index];
		const uint32_t *indices = buckets->surface_indices[mesh_index];
		const size_t vertex_count = buckets->surface_vertex_counts[mesh_index];
		const size_t index_count = buckets->surface_index_counts[mesh_index];
		size_t index_offset;

		if (positions == NULL || indices == NULL || vertex_count == 0u ||
			index_count == 0u || index_count % 3u != 0u)
			goto failure;

		for (index_offset = 0u; index_offset < index_count; index_offset += 3u)
		{
			const size_t index_a = (size_t)indices[index_offset];
			const size_t index_b = (size_t)indices[index_offset + 1u];
			const size_t index_c = (size_t)indices[index_offset + 2u];
			const SilkVec3 *a;
			const SilkVec3 *b;
			const SilkVec3 *c;
			double minimum_y;
			double maximum_y;
			size_t first_bucket = 0u;
			size_t last_bucket = 0u;
			size_t bucket;
			int overlaps;

			if (index_a >= vertex_count || index_b >= vertex_count || index_c >= vertex_count)
				goto failure;
			a = &positions[index_a];
			b = &positions[index_b];
			c = &positions[index_c];
			minimum_y = fmin((double)a->y, fmin((double)b->y, (double)c->y));
			maximum_y = fmax((double)a->y, fmax((double)b->y, (double)c->y));
			if (!silk_test_skirt_triangle_bucket_range(
					minimum_y, maximum_y, &first_bucket, &last_bucket, &overlaps))
				goto failure;
			if (!overlaps)
				continue;

			for (bucket = first_bucket; bucket <= last_bucket; ++bucket)
			{
				if (bucket_counts[bucket] == SIZE_MAX)
					goto failure;
				++bucket_counts[bucket];
			}
		}
	}

	buckets->bucket_offsets[0] = 0u;
	for (mesh_index = 0u;
		mesh_index < (size_t)SILK_TEST_SKIRT_CLEARANCE_BUCKET_COUNT;
		++mesh_index)
	{
		if (bucket_counts[mesh_index] > SIZE_MAX - buckets->bucket_offsets[mesh_index])
			goto failure;
		buckets->bucket_offsets[mesh_index + 1u] =
			buckets->bucket_offsets[mesh_index] + bucket_counts[mesh_index];
		bucket_cursors[mesh_index] = buckets->bucket_offsets[mesh_index];
	}
	total_entries =
		buckets->bucket_offsets[SILK_TEST_SKIRT_CLEARANCE_BUCKET_COUNT];
	if (total_entries == 0u ||
		total_entries > SIZE_MAX / sizeof(*buckets->entries))
		goto failure;

	buckets->entries =
		(SilkTestSkirtTriangleRef *)malloc(total_entries * sizeof(*buckets->entries));
	if (buckets->entries == NULL)
		goto failure;
	buckets->entry_count = total_entries;

	for (mesh_index = 0u;
		mesh_index < (size_t)SILK_TEST_SKIRT_CLEARANCE_SURFACE_COUNT;
		++mesh_index)
	{
		const SilkVec3 *positions = buckets->surface_positions[mesh_index];
		const uint32_t *indices = buckets->surface_indices[mesh_index];
		const size_t vertex_count = buckets->surface_vertex_counts[mesh_index];
		const size_t index_count = buckets->surface_index_counts[mesh_index];
		size_t index_offset;

		for (index_offset = 0u; index_offset < index_count; index_offset += 3u)
		{
			const size_t index_a = (size_t)indices[index_offset];
			const size_t index_b = (size_t)indices[index_offset + 1u];
			const size_t index_c = (size_t)indices[index_offset + 2u];
			const SilkVec3 *a;
			const SilkVec3 *b;
			const SilkVec3 *c;
			double minimum_y;
			double maximum_y;
			size_t first_bucket = 0u;
			size_t last_bucket = 0u;
			size_t bucket;
			int overlaps;

			if (index_a >= vertex_count || index_b >= vertex_count || index_c >= vertex_count)
				goto failure;
			a = &positions[index_a];
			b = &positions[index_b];
			c = &positions[index_c];
			minimum_y = fmin((double)a->y, fmin((double)b->y, (double)c->y));
			maximum_y = fmax((double)a->y, fmax((double)b->y, (double)c->y));
			if (!silk_test_skirt_triangle_bucket_range(
					minimum_y, maximum_y, &first_bucket, &last_bucket, &overlaps))
				goto failure;
			if (!overlaps)
				continue;

			for (bucket = first_bucket; bucket <= last_bucket; ++bucket)
			{
				const size_t cursor = bucket_cursors[bucket];
				if (cursor >= buckets->bucket_offsets[bucket + 1u])
					goto failure;
				buckets->entries[cursor] = (SilkTestSkirtTriangleRef){
					mesh_index, index_offset / 3u
				};
				++bucket_cursors[bucket];
			}
		}
	}

	for (mesh_index = 0u;
		mesh_index < (size_t)SILK_TEST_SKIRT_CLEARANCE_BUCKET_COUNT;
		++mesh_index)
	{
		if (bucket_cursors[mesh_index] != buckets->bucket_offsets[mesh_index + 1u])
			goto failure;
	}
	return 1;

failure:
	free(buckets->entries);
	*buckets = (SilkTestSkirtTriangleBuckets){0};
	return 0;
}

static void silk_test_destroy_skirt_triangle_buckets(
	SilkTestSkirtTriangleBuckets *buckets)
{
	if (buckets == NULL)
		return;
	free(buckets->entries);
	*buckets = (SilkTestSkirtTriangleBuckets){0};
}

static int silk_test_ray_skirt_triangle_buckets(
	const SilkTestSkirtTriangleBuckets *buckets,
	const double origin[3],
	const double direction[3],
	double *support_radius,
	int *support_mesh,
	size_t *support_triangle,
	size_t *candidate_triangle_count)
{
	const double range_minimum = (double)SILK_SKIRT_HULL_MIN_Y;
	const double range_maximum = (double)SILK_SKIRT_HULL_MAX_Y;
	const double bucket_height =
		(range_maximum - range_minimum) /
		(double)SILK_TEST_SKIRT_CLEARANCE_BUCKET_COUNT;
	double maximum = 0.0;
	size_t bucket;
	size_t entry_index;
	int found = 0;
	int maximum_mesh = -1;
	size_t maximum_triangle = SIZE_MAX;

	if (buckets == NULL || buckets->entries == NULL || buckets->entry_count == 0u ||
		origin == NULL || direction == NULL || support_radius == NULL ||
		support_mesh == NULL || support_triangle == NULL ||
		candidate_triangle_count == NULL ||
		!isfinite(origin[1]) || !isfinite(bucket_height) || bucket_height <= 0.0)
		return 0;

	if (origin[1] < range_minimum - 1.0e-7 ||
		origin[1] > range_maximum + 1.0e-7)
	{
		*support_radius = 0.0;
		*support_mesh = -1;
		*support_triangle = SIZE_MAX;
		return 1;
	}

	bucket = (size_t)floor((origin[1] - range_minimum) / bucket_height);
	if (bucket >= (size_t)SILK_TEST_SKIRT_CLEARANCE_BUCKET_COUNT)
		bucket = (size_t)SILK_TEST_SKIRT_CLEARANCE_BUCKET_COUNT - 1u;

	for (entry_index = buckets->bucket_offsets[bucket];
		entry_index < buckets->bucket_offsets[bucket + 1u];
		++entry_index)
	{
		const SilkTestSkirtTriangleRef reference = buckets->entries[entry_index];
		const SilkVec3 *positions;
		const uint32_t *indices;
		size_t index_offset;
		const SilkVec3 *a;
		const SilkVec3 *b;
		const SilkVec3 *c;
		double minimum_y;
		double maximum_y;
		double distance = 0.0;
		int intersects;

		if (reference.mesh_index >= (size_t)SILK_TEST_SKIRT_CLEARANCE_SURFACE_COUNT)
			return 0;
		positions = buckets->surface_positions[reference.mesh_index];
		indices = buckets->surface_indices[reference.mesh_index];
		if (reference.triangle_index > SIZE_MAX / 3u)
			return 0;
		index_offset = reference.triangle_index * 3u;
		if (index_offset > buckets->surface_index_counts[reference.mesh_index] - 3u)
			return 0;
		a = &positions[indices[index_offset]];
		b = &positions[indices[index_offset + 1u]];
		c = &positions[indices[index_offset + 2u]];
		minimum_y = fmin((double)a->y, fmin((double)b->y, (double)c->y));
		maximum_y = fmax((double)a->y, fmax((double)b->y, (double)c->y));
		if (origin[1] < minimum_y - 1.0e-7 ||
			origin[1] > maximum_y + 1.0e-7)
			continue;
		if (*candidate_triangle_count == SIZE_MAX)
			return 0;
		++*candidate_triangle_count;
		if (!silk_test_ray_triangle_intersection(
				origin, direction, a, b, c, &distance, &intersects))
			return 0;
		if (intersects && (!found || distance > maximum))
		{
			maximum = distance;
			maximum_mesh = (int)reference.mesh_index;
			maximum_triangle = reference.triangle_index;
			found = 1;
		}
	}

	*support_radius = maximum;
	*support_mesh = maximum_mesh;
	*support_triangle = maximum_triangle;
	return 1;
}

static int silk_test_ray_skirt_surface_exhaustive(
	const SilkTestSkirtTriangleBuckets *buckets,
	const double origin[3],
	const double direction[3],
	double *support_radius,
	int *support_mesh,
	size_t *support_triangle,
	size_t *candidate_triangle_count)
{
	double maximum = 0.0;
	int maximum_mesh = -1;
	size_t maximum_triangle = SIZE_MAX;
	size_t mesh_index;
	int found = 0;

	if (buckets == NULL || origin == NULL || direction == NULL ||
		support_radius == NULL || support_mesh == NULL ||
		support_triangle == NULL || candidate_triangle_count == NULL)
		return 0;

	for (mesh_index = 0u;
		mesh_index < (size_t)SILK_TEST_SKIRT_CLEARANCE_SURFACE_COUNT;
		++mesh_index)
	{
		const SilkVec3 *positions = buckets->surface_positions[mesh_index];
		const uint32_t *indices = buckets->surface_indices[mesh_index];
		const size_t index_count = buckets->surface_index_counts[mesh_index];
		size_t index_offset;

		if (positions == NULL || indices == NULL ||
			index_count == 0u || index_count % 3u != 0u)
			return 0;

		for (index_offset = 0u; index_offset < index_count; index_offset += 3u)
		{
			const size_t index_a = (size_t)indices[index_offset];
			const size_t index_b = (size_t)indices[index_offset + 1u];
			const size_t index_c = (size_t)indices[index_offset + 2u];
			const SilkVec3 *a = &positions[index_a];
			const SilkVec3 *b = &positions[index_b];
			const SilkVec3 *triangle_c = &positions[index_c];
			const double minimum_y = fmin(
				(double)a->y, fmin((double)b->y, (double)triangle_c->y));
			const double maximum_y = fmax(
				(double)a->y, fmax((double)b->y, (double)triangle_c->y));
			double distance = 0.0;
			int intersects;

			if (origin[1] < minimum_y - 1.0e-7 ||
				origin[1] > maximum_y + 1.0e-7)
				continue;
			if (*candidate_triangle_count == SIZE_MAX)
				return 0;
			++*candidate_triangle_count;
			if (!silk_test_ray_triangle_intersection(
					origin, direction, a, b, triangle_c, &distance, &intersects))
				return 0;
			if (intersects && (!found || distance > maximum))
			{
				maximum = distance;
				maximum_mesh = (int)mesh_index;
				maximum_triangle = index_offset / 3u;
				found = 1;
			}
		}
	}

	*support_radius = maximum;
	*support_mesh = maximum_mesh;
	*support_triangle = maximum_triangle;
	return 1;
}

static int silk_test_validate_skirt_triangle_buckets(
	const SilkSceneGeometry *scene,
	const SilkSkirtRestGeometry *skirt,
	const SilkTestSkirtTriangleBuckets *buckets)
{
	static const size_t sample_columns[] = {
		0u, 1u, 64u, 144u, 287u, 288u, 431u, 512u, 575u, 576u
	};
	const size_t first_row = (size_t)SILK_TEST_SKIRT_CLEARANCE_FIRST_ROW;
	const size_t last_row = (size_t)SILK_SKIRT_RENDER_ROWS;
	const size_t stride = (size_t)SILK_SKIRT_RENDER_STRIDE;
	const size_t column_count = sizeof(sample_columns) / sizeof(sample_columns[0]);
	size_t row;
	size_t column_index;

	if (scene == NULL || skirt == NULL || buckets == NULL ||
		skirt->render_mesh.positions == NULL || column_count == 0u)
		return 0;

	for (row = first_row; row <= last_row; ++row)
	{
		for (column_index = 0u; column_index < column_count; ++column_index)
		{
			const size_t column = sample_columns[column_index];
			const SilkVec3 *point;
			double radial;
			double origin[3];
			double direction[3];
			double bucket_support = 0.0;
			double exhaustive_support = 0.0;
			size_t bucket_candidates = 0u;
			size_t exhaustive_candidates = 0u;
			size_t bucket_triangle = SIZE_MAX;
			size_t exhaustive_triangle = SIZE_MAX;
			int bucket_mesh = -1;
			int exhaustive_mesh = -1;

			if (column > (size_t)SILK_SKIRT_RENDER_COLUMNS)
				return 0;
			point = &skirt->render_mesh.positions[row * stride + column];
			radial = hypot(
				(double)point->x,
				(double)point->z - scene->skirt_hull.center_z);
			if (!isfinite(radial) || radial <= 1.0e-12)
				return 0;

			origin[0] = 0.0;
			origin[1] = (double)point->y;
			origin[2] = scene->skirt_hull.center_z;
			direction[0] = (double)point->x / radial;
			direction[1] = 0.0;
			direction[2] = ((double)point->z - scene->skirt_hull.center_z) / radial;

			if (!silk_test_ray_skirt_triangle_buckets(
					buckets, origin, direction, &bucket_support, &bucket_mesh,
					&bucket_triangle, &bucket_candidates) ||
				!silk_test_ray_skirt_surface_exhaustive(
					buckets, origin, direction, &exhaustive_support, &exhaustive_mesh,
					&exhaustive_triangle, &exhaustive_candidates))
				return 0;

			if (bucket_candidates != exhaustive_candidates ||
				bucket_mesh != exhaustive_mesh ||
				bucket_triangle != exhaustive_triangle ||
				fabs(bucket_support - exhaustive_support) > 1.0e-10)
			{
				fprintf(stderr,
					"FAIL skirt triangle bucket reference row=%zu column=%zu "
					"bucket_candidates=%zu exhaustive_candidates=%zu "
					"bucket_support=%.12g exhaustive_support=%.12g "
					"bucket_mesh=%s bucket_triangle=%zu "
					"exhaustive_mesh=%s exhaustive_triangle=%zu\n",
					row,
					column,
					bucket_candidates,
					exhaustive_candidates,
					bucket_support,
					exhaustive_support,
					silk_test_skirt_surface_name(bucket_mesh),
					bucket_triangle,
					silk_test_skirt_surface_name(exhaustive_mesh),
					exhaustive_triangle);
				return 0;
			}
		}
	}
	return 1;
}

static const char *silk_test_skirt_clearance_sample_name(
	SilkTestSkirtClearanceSampleKind sample_kind)
{
	switch (sample_kind)
	{
		case SILK_TEST_SKIRT_CLEARANCE_SAMPLE_VERTEX:
			return "vertex";
		case SILK_TEST_SKIRT_CLEARANCE_SAMPLE_EDGE_MIDPOINT:
			return "edge_midpoint";
		case SILK_TEST_SKIRT_CLEARANCE_SAMPLE_TRIANGLE_INTERIOR:
			return "triangle_interior";
		default:
			return "unknown";
	}
}

static int silk_test_sample_skirt_triangle_clearance(
	const SilkSceneGeometry *scene,
	const SilkTestSkirtTriangleBuckets *buckets,
	const SilkVec3 *from,
	const SilkVec3 *to,
	double fraction,
	size_t row,
	size_t column,
	size_t skirt_triangle,
	SilkTestSkirtClearanceSampleKind sample_kind,
	unsigned int sample_index,
	SilkTestSkirtTriangleClearance *measurement)
{
	SilkVec3 point;
	double center_z;
	double relative_z;
	double radial;
	double origin[3];
	double direction[3];
	double exact_support = 0.0;
	double hull_support;
	float hull_support_sample;
	double clearance;
	double hull_underestimate;
	size_t exact_triangle = SIZE_MAX;
	int exact_mesh = -1;

	if (scene == NULL || buckets == NULL || from == NULL || to == NULL ||
		measurement == NULL || !isfinite(fraction) ||
		fraction < 0.0 || fraction > 1.0)
		return 0;

	point.x = (float)((double)from->x + ((double)to->x - (double)from->x) * fraction);
	point.y = (float)((double)from->y + ((double)to->y - (double)from->y) * fraction);
	point.z = (float)((double)from->z + ((double)to->z - (double)from->z) * fraction);
	if (!silk_math_is_finite_float(point.x) ||
		!silk_math_is_finite_float(point.y) ||
		!silk_math_is_finite_float(point.z))
		return 0;

	center_z = scene->skirt_hull.center_z;
	relative_z = (double)point.z - center_z;
	radial = hypot((double)point.x, relative_z);
	if (!isfinite(radial) || radial <= 1.0e-12)
		return 0;

	origin[0] = 0.0;
	origin[1] = (double)point.y;
	origin[2] = center_z;
	direction[0] = (double)point.x / radial;
	direction[1] = 0.0;
	direction[2] = relative_z / radial;

	if (!silk_test_ray_skirt_triangle_buckets(
			buckets, origin, direction, &exact_support, &exact_mesh,
			&exact_triangle, &measurement->candidate_triangle_count))
		return 0;

	if (!silk_skirt_sample_collision_hull(
			&scene->skirt_hull,
			point.x, point.y, point.z, 0, &hull_support_sample))
		return 0;
	hull_support = (double)hull_support_sample;

	++measurement->sample_count;
	if (exact_triangle == SIZE_MAX)
	{
		++measurement->miss_count;
		return 1;
	}

	++measurement->hit_count;
	clearance = radial - exact_support;
	hull_underestimate = exact_support - hull_support;
	if (clearance < measurement->minimum_clearance)
	{
		measurement->minimum_clearance = clearance;
		measurement->minimum_row = row;
		measurement->minimum_column = column;
		measurement->minimum_skirt_triangle = skirt_triangle;
		measurement->minimum_sample_index = sample_index;
		measurement->minimum_sample_kind = sample_kind;
		measurement->minimum_point = point;
		measurement->minimum_mesh = exact_mesh;
		measurement->minimum_triangle = exact_triangle;
	}
	if (clearance < 0.0)
		measurement->maximum_penetration =
			fmax(measurement->maximum_penetration, -clearance);
	if (hull_underestimate > measurement->maximum_hull_underestimate)
	{
		measurement->maximum_hull_underestimate = hull_underestimate;
		measurement->maximum_underestimate_row = row;
		measurement->maximum_underestimate_column = column;
		measurement->maximum_underestimate_skirt_triangle = skirt_triangle;
		measurement->maximum_underestimate_sample_index = sample_index;
		measurement->maximum_underestimate_sample_kind = sample_kind;
		measurement->maximum_underestimate_point = point;
		measurement->maximum_underestimate_mesh = exact_mesh;
		measurement->maximum_underestimate_triangle = exact_triangle;
	}
	return isfinite(clearance) && isfinite(hull_underestimate);
}

static int silk_test_measure_skirt_triangle_clearance(const SilkSceneGeometry *scene)
{
	const SilkSkirtRestGeometry *skirt;
	const size_t first_row = (size_t)SILK_TEST_SKIRT_CLEARANCE_FIRST_ROW;
	const size_t last_row = (size_t)SILK_SKIRT_RENDER_ROWS;
	const size_t columns = (size_t)SILK_SKIRT_RENDER_COLUMNS;
	const size_t stride = (size_t)SILK_SKIRT_RENDER_STRIDE;
	const size_t row_sample_count =
		(last_row - first_row + 1u) * (2u * columns + 1u);
	const size_t triangle_sample_count =
		(last_row - first_row) * columns * 2u * 4u;
	const size_t expected_sample_count = row_sample_count + triangle_sample_count;
	SilkTestSkirtTriangleBuckets buckets = {0};
	SilkTestSkirtTriangleClearance measurement = {0};
	size_t row;
	size_t column;

	if (scene == NULL || scene->initialized != 1)
		return 0;

	skirt = &scene->skirt_rest_geometry;
	if (skirt->initialized != 1 || skirt->render_mesh.positions == NULL ||
		skirt->render_mesh.indices == NULL ||
		skirt->render_mesh.vertex_count != (size_t)SILK_SKIRT_RENDER_VERTEX_COUNT ||
		skirt->render_mesh.index_count != (size_t)SILK_SKIRT_RENDER_INDEX_COUNT ||
		!silk_test_build_skirt_triangle_buckets(scene, &buckets))
		return 0;

	if (!silk_test_validate_skirt_triangle_buckets(scene, skirt, &buckets))
	{
		silk_test_destroy_skirt_triangle_buckets(&buckets);
		SILK_TEST_CHECK(0);
		return 0;
	}
	SILK_TEST_CHECK(1);

	measurement.minimum_clearance = DBL_MAX;
	measurement.maximum_hull_underestimate = 0.0;
	measurement.minimum_row = SIZE_MAX;
	measurement.minimum_column = SIZE_MAX;
	measurement.minimum_skirt_triangle = SIZE_MAX;
	measurement.minimum_mesh = -1;
	measurement.minimum_triangle = SIZE_MAX;
	measurement.maximum_underestimate_row = SIZE_MAX;
	measurement.maximum_underestimate_column = SIZE_MAX;
	measurement.maximum_underestimate_skirt_triangle = SIZE_MAX;
	measurement.maximum_underestimate_mesh = -1;
	measurement.maximum_underestimate_triangle = SIZE_MAX;

	/* Scan every vertex and horizontal edge midpoint across the upper six bands. */
	for (row = first_row; row <= last_row; ++row)
	{
		const size_t row_offset = row * stride;

		for (column = 0u; column <= columns; ++column)
		{
			const SilkVec3 *point = &skirt->render_mesh.positions[row_offset + column];

			if (!silk_test_sample_skirt_triangle_clearance(
					scene, &buckets, point, point, 0.0, row, column, SIZE_MAX,
					SILK_TEST_SKIRT_CLEARANCE_SAMPLE_VERTEX, 0u, &measurement))
				goto failure;

			if (column < columns)
			{
				const SilkVec3 *next =
					&skirt->render_mesh.positions[row_offset + column + 1u];
				if (!silk_test_sample_skirt_triangle_clearance(
						scene, &buckets, point, next, 0.5, row, column, SIZE_MAX,
						SILK_TEST_SKIRT_CLEARANCE_SAMPLE_EDGE_MIDPOINT, 0u,
						&measurement))
					goto failure;
			}
		}
	}

	/* Sample each upper-band render triangle at its centroid and three interior points. */
	for (row = first_row; row < last_row; ++row)
	{
		for (column = 0u; column < columns; ++column)
		{
			const size_t cell_index = row * columns + column;
			size_t local_triangle;

			for (local_triangle = 0u; local_triangle < 2u; ++local_triangle)
			{
				const size_t index_offset = cell_index * 6u + local_triangle * 3u;
				SilkVec3 triangle_points[3];
				size_t corner;
				unsigned int sample_index;

				for (corner = 0u; corner < 3u; ++corner)
				{
					const size_t vertex_index =
						(size_t)skirt->render_mesh.indices[index_offset + corner];
					if (vertex_index >= skirt->render_mesh.vertex_count)
						goto failure;
					triangle_points[corner] =
						skirt->render_mesh.positions[vertex_index];
				}

				for (sample_index = 0u; sample_index < 4u; ++sample_index)
				{
					SilkVec3 from;
					SilkVec3 to;
					double fraction;

					if (sample_index == 0u)
					{
						from = triangle_points[0];
						to.x = (float)(0.5 *
							((double)triangle_points[1].x + (double)triangle_points[2].x));
						to.y = (float)(0.5 *
							((double)triangle_points[1].y + (double)triangle_points[2].y));
						to.z = (float)(0.5 *
							((double)triangle_points[1].z + (double)triangle_points[2].z));
						fraction = 2.0 / 3.0;
					}
					else
					{
						const size_t dominant_corner = (size_t)sample_index - 1u;
						const size_t other_a = (dominant_corner + 1u) % 3u;
						const size_t other_b = (dominant_corner + 2u) % 3u;

						from = triangle_points[dominant_corner];
						to.x = (float)(0.5 *
							((double)triangle_points[other_a].x +
								(double)triangle_points[other_b].x));
						to.y = (float)(0.5 *
							((double)triangle_points[other_a].y +
								(double)triangle_points[other_b].y));
						to.z = (float)(0.5 *
							((double)triangle_points[other_a].z +
								(double)triangle_points[other_b].z));
						fraction = 0.5;
					}

					if (!silk_test_sample_skirt_triangle_clearance(
							scene, &buckets, &from, &to, fraction, row, column,
							index_offset / 3u,
							SILK_TEST_SKIRT_CLEARANCE_SAMPLE_TRIANGLE_INTERIOR,
							sample_index, &measurement))
						goto failure;
				}
			}
		}
	}

	silk_test_destroy_skirt_triangle_buckets(&buckets);
	SILK_TEST_CHECK(measurement.sample_count == expected_sample_count);
	SILK_TEST_CHECK(measurement.hit_count > 0u);
	printf(
		"skirt/triangle-clearance rows=%zu..%zu samples=%zu hits=%zu misses=%zu "
		"candidate_triangles=%zu min_clearance=%.9g row=%zu column=%zu "
		"skirt_triangle=%zu sample=%s:%u point=(%.7g,%.7g,%.7g) "
		"underlay=%s triangle=%zu max_penetration=%.9g "
		"max_hull_underestimate=%.9g row=%zu column=%zu skirt_triangle=%zu "
		"sample=%s:%u point=(%.7g,%.7g,%.7g) underlay=%s triangle=%zu\n",
		first_row,
		last_row,
		measurement.sample_count,
		measurement.hit_count,
		measurement.miss_count,
		measurement.candidate_triangle_count,
		measurement.minimum_clearance,
		measurement.minimum_row,
		measurement.minimum_column,
		measurement.minimum_skirt_triangle,
		silk_test_skirt_clearance_sample_name(measurement.minimum_sample_kind),
		measurement.minimum_sample_index,
		(double)measurement.minimum_point.x,
		(double)measurement.minimum_point.y,
		(double)measurement.minimum_point.z,
		silk_test_skirt_surface_name(measurement.minimum_mesh),
		measurement.minimum_triangle,
		measurement.maximum_penetration,
		measurement.maximum_hull_underestimate,
		measurement.maximum_underestimate_row,
		measurement.maximum_underestimate_column,
		measurement.maximum_underestimate_skirt_triangle,
		silk_test_skirt_clearance_sample_name(measurement.maximum_underestimate_sample_kind),
		measurement.maximum_underestimate_sample_index,
		(double)measurement.maximum_underestimate_point.x,
		(double)measurement.maximum_underestimate_point.y,
		(double)measurement.maximum_underestimate_point.z,
		silk_test_skirt_surface_name(measurement.maximum_underestimate_mesh),
		measurement.maximum_underestimate_triangle);
	SILK_TEST_CHECK(measurement.miss_count == 0u);
	SILK_TEST_CHECK(measurement.minimum_clearance >= -1.0e-5);
	SILK_TEST_CHECK(measurement.maximum_hull_underestimate <= 1.0e-5);
	return 1;

failure:
	silk_test_destroy_skirt_triangle_buckets(&buckets);
	return 0;
}

static int silk_test_triangle_ray_reference(void)
{
	const SilkVec3 a = {-1.0f, -1.0f, 2.0f};
	const SilkVec3 b = {1.0f, -1.0f, 2.0f};
	const SilkVec3 c = {0.0f, 1.0f, 2.0f};
	const SilkVec3 horizontal_a = {-1.0f, 0.0f, 2.0f};
	const SilkVec3 horizontal_b = {1.0f, 0.0f, 2.0f};
	const SilkVec3 horizontal_c = {0.0f, 0.0f, 3.0f};
	const double origin[3] = {0.0, 0.0, 0.0};
	const double direction[3] = {0.0, 0.0, 1.0};
	const double outside_origin[3] = {3.0, 0.0, 0.0};
	const double parallel_direction[3] = {1.0, 0.0, 0.0};
	double distance = -1.0;
	int intersects = 0;

	SILK_TEST_CHECK(silk_test_ray_triangle_intersection(
		origin, direction, &a, &b, &c, &distance, &intersects));
	SILK_TEST_CHECK(intersects == 1);
	SILK_TEST_CHECK(fabs(distance - 2.0) <= 1.0e-12);

	SILK_TEST_CHECK(silk_test_ray_triangle_intersection(
		outside_origin, direction, &a, &b, &c, &distance, &intersects));
	SILK_TEST_CHECK(intersects == 0);

	SILK_TEST_CHECK(silk_test_ray_triangle_intersection(
		origin, parallel_direction, &a, &b, &c, &distance, &intersects));
	SILK_TEST_CHECK(intersects == 0);

	SILK_TEST_CHECK(silk_test_ray_triangle_intersection(
		origin, direction, &horizontal_a, &horizontal_b, &horizontal_c,
		&distance, &intersects));
	SILK_TEST_CHECK(intersects == 1);
	SILK_TEST_CHECK(fabs(distance - 3.0) <= 1.0e-12);
	return 1;
}


static void silk_test_stocking_configure_collision_profile(
	SilkLegColliders *colliders,
	float own_center_x,
	float own_radius,
	float peer_center_x,
	float peer_radius,
	int varied_peer_radius)
{
	size_t side_index;

	for (side_index = 0u; side_index < 2u; ++side_index)
	{
		SilkLegCollider *leg = &colliders->legs[side_index];
		size_t row_index;

		for (row_index = 0u; row_index < leg->row_count; ++row_index)
		{
			SilkLegColliderRow *row = &leg->rows[row_index];
			size_t angle_index;

			row->center_x = side_index == 0u ? own_center_x : peer_center_x;
			row->center_z = 0.0f;
			row->bound = 200.0f;
			for (angle_index = 0u;
				angle_index < (size_t)SILK_GEOMETRY_LEG_COLLIDER_ANGLE_COUNT;
				++angle_index)
			{
				float radius = side_index == 0u ? own_radius : peer_radius;

				if (side_index == 1u && varied_peer_radius &&
					(angle_index == 96u || angle_index == 97u))
				{
					radius = 10.0f;
				}
				row->radial[angle_index] = radius;
			}
		}
	}
}


static int silk_test_stocking_configure_fixture_nodes(
	SilkStockingPatch *patch,
	SilkStockingMesh *mesh,
	const uint32_t face_vertices[4],
	const SilkVec3 face_positions[4],
	int move_non_face_nodes)
{
	const double fixed_step = 1.0 / 90.0;
	const double spring = 245.0;
	size_t node_index;
	unsigned int found_face_vertices = 0u;

	if (patch == NULL || mesh == NULL ||
		(mesh->positions == NULL || mesh->rest_positions == NULL) ||
		((face_vertices == NULL) != (face_positions == NULL)))
	{
		return 0;
	}

	memcpy(
		mesh->positions,
		mesh->rest_positions,
		mesh->vertex_count * sizeof(*mesh->positions));

	for (node_index = 0u; node_index < patch->node_count; ++node_index)
	{
		SilkStockingPatchNode *node = &patch->nodes[node_index];
		const size_t vertex_index = (size_t)node->vertex_index;
		const SilkVec3 rest = mesh->rest_positions[vertex_index];
		SilkVec3 target = rest;
		SilkVec3 displacement;
		size_t face_index;

		for (face_index = 0u; face_vertices != NULL && face_index < 4u; ++face_index)
		{
			if (node->vertex_index == face_vertices[face_index])
			{
				target = face_positions[face_index];
				++found_face_vertices;
				break;
			}
		}
		if (face_index == 4u && move_non_face_nodes)
		{
			target.x = 20.0f + (float)node_index * 0.01f;
			target.z = 20.0f;
		}

		displacement = (SilkVec3){
			target.x - rest.x,
			target.y - rest.y,
			target.z - rest.z};
		node->neighbor_offset = 0u;
		node->neighbor_count = 0u;
		node->rest_normal = (SilkVec3){0.0f, 1.0f, 0.0f};
		node->displacement = displacement;
		node->velocity = (SilkVec3){
			(float)((double)displacement.x * spring * fixed_step),
			(float)((double)displacement.y * spring * fixed_step),
			(float)((double)displacement.z * spring * fixed_step)};
		node->previous_position = target;
		mesh->positions[vertex_index] = target;
	}

	return face_vertices == NULL || found_face_vertices == 4u;
}


static int silk_test_stocking_set_radial_target(
	SilkStockingPatch *patch,
	SilkStockingMesh *mesh,
	float previous_x,
	float previous_z,
	float target_x,
	float target_z,
	size_t *target_vertex)
{
	const double fixed_step = 1.0 / 90.0;
	const double spring = 245.0;
	size_t node_index;

	for (node_index = 0u; node_index < patch->node_count; ++node_index)
	{
		SilkStockingPatchNode *node = &patch->nodes[node_index];
		const size_t vertex_index = (size_t)node->vertex_index;
		const SilkVec3 rest = mesh->rest_positions[vertex_index];

		if (rest.y > 3.23f)
			continue;

		node->rest_normal = (SilkVec3){0.0f, 1.0f, 0.0f};
		node->neighbor_offset = 0u;
		node->neighbor_count = 0u;
		node->displacement = (SilkVec3){
			target_x - rest.x,
			0.0f,
			target_z - rest.z};
		node->velocity = (SilkVec3){
			(float)((double)node->displacement.x * spring * fixed_step),
			0.0f,
			(float)((double)node->displacement.z * spring * fixed_step)};
		mesh->positions[vertex_index] = (SilkVec3){
			previous_x,
			rest.y,
			previous_z};
		node->previous_position = mesh->positions[vertex_index];
		if (target_vertex != NULL)
			*target_vertex = vertex_index;
		return 1;
	}

	return 0;
}


static int silk_test_fixture_check(int condition, int line, const char *expression)
{
	++silk_test_assertion_count;
	if (!condition)
		fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, line, expression);
	return condition;
}


static int silk_test_stocking_cpu_collision_regressions(SilkSceneGeometry *scene)
{
	SilkStockingMesh meshes[2];
	SilkLegColliders colliders;
	SilkSkirtCollisionHull contact_hull;
	SilkStockingPatch patch = {0};
	SilkStockingDrag drag = {0};
	SilkRendererPick pick = {0};
	float *contact_radii = NULL;
	float *contact_values = NULL;
	float *contact_hanging = NULL;
	float *contact_base_row_max_radius = NULL;
	float *contact_row_max_radius = NULL;
	size_t mesh_index;
	size_t face_vertex_indices_size[4];
	uint32_t face_vertices[4];
	size_t node_index;
	int result = 0;
	const float fixed_step = (float)(1.0 / 90.0);

#define SILK_FIXTURE_CHECK(condition) if (!silk_test_fixture_check((condition), __LINE__, #condition)) goto cleanup

	memset(meshes, 0, sizeof(meshes));
	memset(&colliders, 0, sizeof(colliders));
	memset(&contact_hull, 0, sizeof(contact_hull));
	if (scene == NULL || scene->initialized != 1)
	{
		fprintf(stderr, "FAIL %s:%d: scene is not initialized\n", __FILE__, __LINE__);
		goto cleanup;
	}
	meshes[0] = scene->stockings[0];
	meshes[1] = scene->stockings[1];
	colliders = scene->leg_colliders;
	contact_hull = scene->skirt_hull;

	for (mesh_index = 0u; mesh_index < 2u; ++mesh_index)
	{
		meshes[mesh_index].positions = NULL;
		colliders.legs[mesh_index].rows = NULL;
	}

	for (mesh_index = 0u; mesh_index < 2u; ++mesh_index)
	{
		meshes[mesh_index].positions = (SilkVec3 *)malloc(
			meshes[mesh_index].vertex_count * sizeof(*meshes[mesh_index].positions));
		colliders.legs[mesh_index].rows = (SilkLegColliderRow *)malloc(
			colliders.legs[mesh_index].row_count * sizeof(*colliders.legs[mesh_index].rows));
		SILK_FIXTURE_CHECK(
			meshes[mesh_index].positions != NULL &&
			colliders.legs[mesh_index].rows != NULL);
		memcpy(
			colliders.legs[mesh_index].rows,
			scene->leg_colliders.legs[mesh_index].rows,
			colliders.legs[mesh_index].row_count * sizeof(*colliders.legs[mesh_index].rows));
		memcpy(
			meshes[mesh_index].positions,
			meshes[mesh_index].rest_positions,
			meshes[mesh_index].vertex_count * sizeof(*meshes[mesh_index].positions));
	}

	contact_radii = (float *)calloc(
		(size_t)SILK_SKIRT_HULL_SAMPLE_COUNT, sizeof(*contact_radii));
	contact_values = (float *)calloc(
		(size_t)SILK_SKIRT_HULL_SAMPLE_COUNT, sizeof(*contact_values));
	contact_hanging = (float *)malloc(
		(size_t)SILK_SKIRT_HULL_SAMPLE_COUNT * sizeof(*contact_hanging));
	contact_base_row_max_radius = (float *)malloc(
		((size_t)SILK_SKIRT_HULL_ROWS + 1u) *
		sizeof(*contact_base_row_max_radius));
	contact_row_max_radius = (float *)malloc(
		((size_t)SILK_SKIRT_HULL_ROWS + 1u) *
		sizeof(*contact_row_max_radius));
	SILK_FIXTURE_CHECK(
		contact_radii != NULL && contact_values != NULL &&
		contact_hanging != NULL &&
		contact_base_row_max_radius != NULL &&
		contact_row_max_radius != NULL);
	memcpy(
		contact_hanging,
		scene->skirt_hull.hanging,
		(size_t)SILK_SKIRT_HULL_SAMPLE_COUNT * sizeof(*contact_hanging));
	memcpy(
		contact_base_row_max_radius,
		scene->skirt_hull.base_row_max_radius,
		((size_t)SILK_SKIRT_HULL_ROWS + 1u) *
			sizeof(*contact_base_row_max_radius));
	memcpy(
		contact_row_max_radius,
		scene->skirt_hull.row_max_radius,
		((size_t)SILK_SKIRT_HULL_ROWS + 1u) *
			sizeof(*contact_row_max_radius));
	contact_hull.radii = contact_radii;
	contact_hull.contact = contact_values;
	contact_hull.hanging = contact_hanging;
	contact_hull.base_row_max_radius = contact_base_row_max_radius;
	contact_hull.row_max_radius = contact_row_max_radius;

	SILK_FIXTURE_CHECK(silk_test_prepare_stocking_pick(
		&meshes[0], 80u, (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS - 1u, &pick));
	SILK_FIXTURE_CHECK(silk_stocking_build_leg_patch(
		&scene->profiles, &meshes[0], &pick, &patch));
	SILK_FIXTURE_CHECK(patch.contact_face_count > 0u);
	for (node_index = 0u; node_index < 4u; ++node_index)
	{
		face_vertex_indices_size[node_index] =
			(size_t)(patch.contact_face_position_offsets[node_index] / 3u);
		SILK_FIXTURE_CHECK(
			patch.contact_face_position_offsets[node_index] % 3u == 0u);
		SILK_FIXTURE_CHECK(
			face_vertex_indices_size[node_index] < meshes[0].vertex_count);
		face_vertices[node_index] = (uint32_t)face_vertex_indices_size[node_index];
	}
	SILK_FIXTURE_CHECK(silk_stocking_begin_drag(
		&pick, (SilkVec3){0.0f, 0.0f, 1.0f}, &drag));
	SILK_FIXTURE_CHECK(silk_stocking_end_drag(&drag));
	SILK_FIXTURE_CHECK(drag.initialized == 1 && drag.held == 0);

	/* Own-leg projection must use the source's +0.005 padding. */
	patch.contact_face_count = 0u;
	silk_test_stocking_configure_collision_profile(
		&colliders, 0.0f, 10.0f, 0.0f, 0.0f, 0);
	SILK_FIXTURE_CHECK(silk_test_stocking_configure_fixture_nodes(
		&patch, &meshes[0], NULL, NULL, 0));
	SILK_FIXTURE_CHECK(silk_skirt_clear_collision_contact(&contact_hull));
	SILK_FIXTURE_CHECK(silk_stocking_step_cpu_reference(
		&patch, NULL, &drag, meshes, &colliders, &contact_hull, fixed_step));
	for (node_index = 0u; node_index < patch.node_count; ++node_index)
	{
		const size_t vertex_index = (size_t)patch.nodes[node_index].vertex_index;
		const SilkVec3 position = meshes[0].positions[vertex_index];
		const float radius = hypotf(position.x, position.z);

		SILK_FIXTURE_CHECK(silk_test_near(radius, 10.005f, 0.0002f));
	}

	/*
	 * The peer profile is deliberately non-uniform: current -X samples bin 32
	 * (8.0), while the previous +X direction samples bin 96 (10.0). Re-sampling
	 * after fallback must therefore produce +10.010, not +8.010.
	 */
	silk_test_stocking_configure_collision_profile(
		&colliders, 100.0f, 0.0f, 0.0f, 8.0f, 1);
	SILK_FIXTURE_CHECK(silk_test_stocking_configure_fixture_nodes(
		&patch, &meshes[0], NULL, NULL, 0));
	patch.contact_face_count = 0u;
	{
		size_t target_vertex = SIZE_MAX;
		SILK_FIXTURE_CHECK(silk_test_stocking_set_radial_target(
			&patch, &meshes[0], 1.0f, 0.0f, -1.0f, 0.0f, &target_vertex));
		drag.age_seconds = 0.0f;
		SILK_FIXTURE_CHECK(silk_skirt_clear_collision_contact(&contact_hull));
		SILK_FIXTURE_CHECK(silk_stocking_step_cpu_reference(
			&patch, NULL, &drag, meshes, &colliders, &contact_hull, fixed_step));
		SILK_FIXTURE_CHECK(silk_test_near(
			meshes[0].positions[target_vertex].x, 10.010f, 0.0002f));
		SILK_FIXTURE_CHECK(silk_test_near(
			meshes[0].positions[target_vertex].z, 0.0f, 0.00001f));
	}

	/* A node at the peer center uses its previous +X direction when available. */
	SILK_FIXTURE_CHECK(silk_test_stocking_configure_fixture_nodes(
		&patch, &meshes[0], NULL, NULL, 0));
	{
		size_t target_vertex = SIZE_MAX;
		SILK_FIXTURE_CHECK(silk_test_stocking_set_radial_target(
			&patch, &meshes[0], 1.0f, 0.0f, 0.0f, 0.0f, &target_vertex));
		drag.age_seconds = 0.0f;
		SILK_FIXTURE_CHECK(silk_skirt_clear_collision_contact(&contact_hull));
		SILK_FIXTURE_CHECK(silk_stocking_step_cpu_reference(
			&patch, NULL, &drag, meshes, &colliders, &contact_hull, fixed_step));
		SILK_FIXTURE_CHECK(silk_test_near(
			meshes[0].positions[target_vertex].x, 10.010f, 0.0002f));
	}

	/*
	 * If both current and previous radial directions are degenerate, the
	 * position uses the deterministic -peer-side direction. The radius
	 * lookup remains the zero-vector bin (64), as in the HTML source.
	 */
	SILK_FIXTURE_CHECK(silk_test_stocking_configure_fixture_nodes(
		&patch, &meshes[0], NULL, NULL, 0));
	{
		size_t target_vertex = SIZE_MAX;
		SILK_FIXTURE_CHECK(silk_test_stocking_set_radial_target(
			&patch, &meshes[0], 0.0f, 0.0f, 0.0f, 0.0f, &target_vertex));
		drag.age_seconds = 0.0f;
		SILK_FIXTURE_CHECK(silk_skirt_clear_collision_contact(&contact_hull));
		SILK_FIXTURE_CHECK(silk_stocking_step_cpu_reference(
			&patch, NULL, &drag, meshes, &colliders, &contact_hull, fixed_step));
		SILK_FIXTURE_CHECK(silk_test_near(
			meshes[0].positions[target_vertex].x, -8.010f, 0.0002f));
	}

	/* Isolate each of the five source face samples and verify its participants. */
	{
		static const float sample_positions[5][4][2] = {
			{{3.0f, 0.0f}, {-3.0f, 0.0f}, {10.0f, 10.0f}, {10.0f, -10.0f}},
			{{3.0f, 0.0f}, {10.0f, 10.0f}, {-3.0f, 0.0f}, {10.0f, -10.0f}},
			{{3.0f, 0.0f}, {10.0f, 10.0f}, {10.0f, -10.0f}, {-3.0f, 0.0f}},
			{{3.0f, 0.0f}, {0.0f, 3.0f}, {10.0f, 10.0f}, {-3.0f, -3.0f}},
			{{3.0f, 0.0f}, {10.0f, 10.0f}, {0.0f, 3.0f}, {-3.0f, -3.0f}}
		};
		static const unsigned char participants[5][4] = {
			{1u, 1u, 0u, 0u},
			{1u, 0u, 1u, 0u},
			{1u, 0u, 0u, 1u},
			{1u, 1u, 0u, 1u},
			{1u, 0u, 1u, 1u}
		};
		size_t sample_index;

		silk_test_stocking_configure_collision_profile(
			&colliders, 100.0f, 0.0f, 0.0f, 0.5f, 0);
		patch.contact_face_count = 1u;
		for (sample_index = 0u; sample_index < 5u; ++sample_index)
		{
			SilkVec3 desired[4];
			size_t corner;

			for (corner = 0u; corner < 4u; ++corner)
			{
				desired[corner] = (SilkVec3){
					sample_positions[sample_index][corner][0],
					meshes[0].rest_positions[face_vertices[corner]].y,
					sample_positions[sample_index][corner][1]};
			}
			SILK_FIXTURE_CHECK(silk_test_stocking_configure_fixture_nodes(
				&patch, &meshes[0], face_vertices, desired, 1));
			drag.age_seconds = 0.0f;
			SILK_FIXTURE_CHECK(silk_skirt_clear_collision_contact(&contact_hull));
			SILK_FIXTURE_CHECK(silk_stocking_step_cpu_reference(
				&patch, NULL, &drag, meshes, &colliders, &contact_hull, fixed_step));
			for (corner = 0u; corner < 4u; ++corner)
			{
				const SilkVec3 actual =
					meshes[0].positions[face_vertices[corner]];
				const float expected_x = desired[corner].x -
					(participants[sample_index][corner] ? 0.51f : 0.0f);

				SILK_FIXTURE_CHECK(silk_test_near(
					actual.x, expected_x, 0.00003f));
				SILK_FIXTURE_CHECK(silk_test_near(
					actual.z, desired[corner].z, 0.00003f));
			}
		}
	}

	/* No colliding sample must take the early-out path without changing corners. */
	{
		const SilkVec3 desired[4] = {
			{10.0f, 0.0f, 10.0f},
			{10.0f, 0.0f, 11.0f},
			{11.0f, 0.0f, 10.0f},
			{11.0f, 0.0f, 11.0f}
		};
		size_t corner;
		SilkVec3 positioned[4];

		for (corner = 0u; corner < 4u; ++corner)
		{
			positioned[corner] = (SilkVec3){
				desired[corner].x,
				meshes[0].rest_positions[face_vertices[corner]].y,
				desired[corner].z};
		}
		SILK_FIXTURE_CHECK(silk_test_stocking_configure_fixture_nodes(
			&patch, &meshes[0], face_vertices, positioned, 1));
		drag.age_seconds = 0.0f;
		SILK_FIXTURE_CHECK(silk_skirt_clear_collision_contact(&contact_hull));
		SILK_FIXTURE_CHECK(silk_stocking_step_cpu_reference(
			&patch, NULL, &drag, meshes, &colliders, &contact_hull, fixed_step));
		for (corner = 0u; corner < 4u; ++corner)
		{
			const SilkVec3 actual = meshes[0].positions[face_vertices[corner]];
			SILK_FIXTURE_CHECK(silk_test_near(
				actual.x, positioned[corner].x, 0.00001f));
			SILK_FIXTURE_CHECK(silk_test_near(
				actual.z, positioned[corner].z, 0.00001f));
		}
	}

	/*
	 * AB correction changes the later AC sample in the same pass. The
	 * expected result also records the three-round cap; a fourth round would
	 * move these vertices by more than the assertion tolerance.
	 */
	{
		const SilkVec3 desired[4] = {
			{3.0f, 0.0f, 0.0f},
			{-3.0f, 0.0f, 0.0f},
			{-1.5f, 0.0f, 0.0f},
			{0.0f, 0.0f, 10.0f}
		};
		SilkVec3 positioned[4];
		size_t corner;

		for (corner = 0u; corner < 4u; ++corner)
		{
			positioned[corner] = (SilkVec3){
				desired[corner].x,
				meshes[0].rest_positions[face_vertices[corner]].y,
				desired[corner].z};
		}
		SILK_FIXTURE_CHECK(silk_test_stocking_configure_fixture_nodes(
			&patch, &meshes[0], face_vertices, positioned, 1));
		drag.age_seconds = 0.0f;
		SILK_FIXTURE_CHECK(silk_skirt_clear_collision_contact(&contact_hull));
		SILK_FIXTURE_CHECK(silk_stocking_step_cpu_reference(
			&patch, NULL, &drag, meshes, &colliders, &contact_hull, fixed_step));
		SILK_FIXTURE_CHECK(silk_test_near(
			meshes[0].positions[face_vertices[0]].x, 2.5003125f, 0.00001f));
		SILK_FIXTURE_CHECK(silk_test_near(
			meshes[0].positions[face_vertices[1]].x, -3.519375f, 0.00001f));
		SILK_FIXTURE_CHECK(silk_test_near(
			meshes[0].positions[face_vertices[2]].x, -1.4803125f, 0.00001f));
		SILK_FIXTURE_CHECK(silk_test_near(
			meshes[0].positions[face_vertices[3]].z, 10.0f, 0.00001f));
	}

	result = 1;

cleanup:
	silk_stocking_destroy_patch(&patch);
	for (mesh_index = 0u; mesh_index < 2u; ++mesh_index)
	{
		free(meshes[mesh_index].positions);
		free(colliders.legs[mesh_index].rows);
	}
	free(contact_radii);
	free(contact_values);
	free(contact_hanging);
	free(contact_base_row_max_radius);
	free(contact_row_max_radius);
#undef SILK_FIXTURE_CHECK
	return result;
}


static int silk_test_stocking_derived_data_failure_is_atomic(
	SilkSceneGeometry *scene,
	const SilkStockingPatch *leg_patch,
	const SilkStockingDrag *drag)
{
	SilkVec3 *saved_normals[2] = {NULL, NULL};
	SilkVec3 *reference_normals[2] = {NULL, NULL};
	SilkVec3 *staged_normals[2] = {NULL, NULL};
	float *saved_stretch[2] = {NULL, NULL};
	SilkVec3 reference_bounds_center[2];
	SilkVec3 staged_bounds_center[2];
	float reference_bounds_radius[2];
	float staged_bounds_radius[2];
	SilkVec3 saved_bounds_center[2];
	float saved_bounds_radius[2];
	float saved_position_x = 0.0f;
	size_t chart_index;
	int position_is_invalid = 0;
	int result = 0;

#define SILK_FIXTURE_CHECK(condition) if (!silk_test_fixture_check((condition), __LINE__, #condition)) goto cleanup

	SILK_FIXTURE_CHECK(scene != NULL && scene->initialized == 1);
	SILK_FIXTURE_CHECK(leg_patch != NULL && leg_patch->initialized == 1);
	SILK_FIXTURE_CHECK(drag != NULL && drag->initialized == 1);
	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		const SilkStockingMesh *mesh = &scene->stockings[chart_index];
		saved_normals[chart_index] = (SilkVec3 *)malloc(
			mesh->vertex_count * sizeof(*saved_normals[chart_index]));
		reference_normals[chart_index] = (SilkVec3 *)malloc(
			mesh->vertex_count * sizeof(*reference_normals[chart_index]));
		staged_normals[chart_index] = (SilkVec3 *)malloc(
			mesh->vertex_count * sizeof(*staged_normals[chart_index]));
		saved_stretch[chart_index] = (float *)malloc(
			mesh->vertex_count * sizeof(*saved_stretch[chart_index]));
		SILK_FIXTURE_CHECK(
			saved_normals[chart_index] != NULL &&
			reference_normals[chart_index] != NULL &&
			staged_normals[chart_index] != NULL &&
			saved_stretch[chart_index] != NULL);
		SILK_FIXTURE_CHECK(silk_geometry_rebuild_stocking_derived_data(
			mesh, mesh->positions, reference_normals[chart_index],
			&reference_bounds_center[chart_index],
			&reference_bounds_radius[chart_index]));
		SILK_FIXTURE_CHECK(silk_geometry_rebuild_stocking_derived_data_staged(
			mesh, mesh->positions, staged_normals[chart_index],
			&staged_bounds_center[chart_index],
			&staged_bounds_radius[chart_index]));
		SILK_FIXTURE_CHECK(memcmp(
			reference_normals[chart_index],
			staged_normals[chart_index],
			mesh->vertex_count * sizeof(*reference_normals[chart_index])) == 0);
		SILK_FIXTURE_CHECK(
			reference_bounds_center[chart_index].x == staged_bounds_center[chart_index].x &&
			reference_bounds_center[chart_index].y == staged_bounds_center[chart_index].y &&
			reference_bounds_center[chart_index].z == staged_bounds_center[chart_index].z &&
			reference_bounds_radius[chart_index] == staged_bounds_radius[chart_index]);
		free(reference_normals[chart_index]);
		reference_normals[chart_index] = NULL;
		free(staged_normals[chart_index]);
		staged_normals[chart_index] = NULL;
		memcpy(
			saved_normals[chart_index],
			mesh->normals,
			mesh->vertex_count * sizeof(*saved_normals[chart_index]));
		memcpy(
			saved_stretch[chart_index],
			mesh->stretch,
			mesh->vertex_count * sizeof(*saved_stretch[chart_index]));
		saved_bounds_center[chart_index] = mesh->bounds_center;
		saved_bounds_radius[chart_index] = mesh->bounds_radius;
	}

	saved_position_x = scene->stockings[1].positions[0].x;
	scene->stockings[1].positions[0].x = NAN;
	position_is_invalid = 1;
	SILK_FIXTURE_CHECK(!silk_stocking_update_derived_data(
		leg_patch, NULL, drag, scene->stockings, &scene->rise_stitches));
	scene->stockings[1].positions[0].x = saved_position_x;
	position_is_invalid = 0;

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		const SilkStockingMesh *mesh = &scene->stockings[chart_index];
		SILK_FIXTURE_CHECK(memcmp(
			mesh->normals,
			saved_normals[chart_index],
			mesh->vertex_count * sizeof(*mesh->normals)) == 0);
		SILK_FIXTURE_CHECK(memcmp(
			mesh->stretch,
			saved_stretch[chart_index],
			mesh->vertex_count * sizeof(*mesh->stretch)) == 0);
		SILK_FIXTURE_CHECK(
			mesh->bounds_center.x == saved_bounds_center[chart_index].x &&
			mesh->bounds_center.y == saved_bounds_center[chart_index].y &&
			mesh->bounds_center.z == saved_bounds_center[chart_index].z &&
			mesh->bounds_radius == saved_bounds_radius[chart_index]);
	}

	result = 1;

cleanup:
	if (position_is_invalid)
		scene->stockings[1].positions[0].x = saved_position_x;
	free(saved_normals[0]);
	free(saved_normals[1]);
	free(reference_normals[0]);
	free(reference_normals[1]);
	free(staged_normals[0]);
	free(staged_normals[1]);
	free(saved_stretch[0]);
	free(saved_stretch[1]);
#undef SILK_FIXTURE_CHECK
	return result;
}


static int silk_test_stocking_cpu_reference_step(SilkSceneGeometry *scene)
{
	const double fixed_step = 1.0 / 90.0;
	SilkStockingMesh *mesh;
	SilkStockingPatch leg_patch = {0};
	SilkStockingRisePatch rise_patch = {0};
	SilkStockingDrag drag = {0};
	SilkSkirtCollisionHull contact_hull = {0};
	float contact_radii[SILK_SKIRT_HULL_SAMPLE_COUNT] = {0.0f};
	float contact_values[SILK_SKIRT_HULL_SAMPLE_COUNT] = {0.0f};
	float contact_hanging[SILK_SKIRT_HULL_SAMPLE_COUNT];
	float contact_base_row_max_radius[SILK_SKIRT_HULL_ROWS + 1u];
	float contact_row_max_radius[SILK_SKIRT_HULL_ROWS + 1u];
	SilkRendererPick pick = {0};
	size_t node_index;
	size_t step_index;
	size_t contact_index;
	int changed = 0;
	int deposited = 0;

	SILK_TEST_CHECK(scene != NULL && scene->initialized == 1);
	contact_hull = scene->skirt_hull;
	memcpy(
		contact_hanging,
		scene->skirt_hull.hanging,
		sizeof(contact_hanging));
	memcpy(
		contact_base_row_max_radius,
		scene->skirt_hull.base_row_max_radius,
		sizeof(contact_base_row_max_radius));
	memcpy(
		contact_row_max_radius,
		scene->skirt_hull.row_max_radius,
		sizeof(contact_row_max_radius));
	contact_hull.radii = contact_radii;
	contact_hull.contact = contact_values;
	contact_hull.hanging = contact_hanging;
	contact_hull.base_row_max_radius = contact_base_row_max_radius;
	contact_hull.row_max_radius = contact_row_max_radius;
	mesh = &scene->stockings[0];
	SILK_TEST_CHECK(silk_test_prepare_stocking_pick(
		mesh, 80u, 127u, &pick));
	SILK_TEST_CHECK(silk_stocking_build_leg_patch(
		&scene->profiles, mesh, &pick, &leg_patch));
	SILK_TEST_CHECK(silk_stocking_begin_drag(
		&pick, (SilkVec3){0.0f, 0.0f, 1.0f}, &drag));
	drag.target_body_local = (SilkVec3){0.055f, 0.035f, -0.018f};
	drag.tension = 0.5f;

	SILK_TEST_CHECK(!silk_stocking_step_cpu_reference(
		&leg_patch, &rise_patch, &drag,
		scene->stockings, &scene->leg_colliders, NULL, (float)fixed_step));
	SILK_TEST_CHECK(drag.solver_initialized == 0 &&
		leg_patch.initialized == 1 && drag.held == 1);

	for (step_index = 0u; step_index < 4u; ++step_index)
	{
		SILK_TEST_CHECK(silk_skirt_clear_collision_contact(&contact_hull));
		SILK_TEST_CHECK(silk_stocking_step_cpu_reference(
			&leg_patch, &rise_patch, &drag,
			scene->stockings, &scene->leg_colliders, &contact_hull, (float)fixed_step));
	}

	for (contact_index = 0u;
		contact_index < (size_t)SILK_SKIRT_HULL_SAMPLE_COUNT;
		++contact_index)
	{
		if (contact_values[contact_index] > 0.0f)
		{
			deposited = 1;
			break;
		}
	}
	SILK_TEST_CHECK(deposited);
	SILK_TEST_CHECK(silk_skirt_clear_collision_contact(&contact_hull));

	for (node_index = 0u; node_index < leg_patch.node_count; ++node_index)
	{
		const SilkStockingPatchNode *node = &leg_patch.nodes[node_index];
		const size_t vertex_index = (size_t)node->vertex_index;
		const SilkVec3 current = mesh->positions[vertex_index];
		const SilkVec3 rest = mesh->rest_positions[vertex_index];

		if (fabs((double)current.x - (double)rest.x) > 1.0e-7 ||
			fabs((double)current.y - (double)rest.y) > 1.0e-7 ||
			fabs((double)current.z - (double)rest.z) > 1.0e-7)
		{
			changed = 1;
		}
		SILK_TEST_CHECK(isfinite((double)node->displacement.x) &&
			isfinite((double)node->displacement.y) &&
			isfinite((double)node->displacement.z));
	}
	SILK_TEST_CHECK(changed);
	SILK_TEST_CHECK(silk_stocking_update_derived_data(
		&leg_patch, NULL, &drag, scene->stockings, &scene->rise_stitches));
	{
		size_t chart_index;
		size_t vertex_index;
		size_t row;
		int has_nonzero_stretch = 0;

		for (chart_index = 0u; chart_index < 2u; ++chart_index)
		{
			const SilkStockingMesh *current_mesh = &scene->stockings[chart_index];
			SILK_TEST_CHECK(isfinite((double)current_mesh->bounds_center.x) &&
				isfinite((double)current_mesh->bounds_center.y) &&
				isfinite((double)current_mesh->bounds_center.z) &&
				isfinite((double)current_mesh->bounds_radius) &&
				current_mesh->bounds_radius > 0.0f);
			for (vertex_index = 0u; vertex_index < current_mesh->vertex_count; ++vertex_index)
			{
				const SilkVec3 position = current_mesh->positions[vertex_index];
				const SilkVec3 normal = current_mesh->normals[vertex_index];
				const double dx = (double)position.x - (double)current_mesh->bounds_center.x;
				const double dy = (double)position.y - (double)current_mesh->bounds_center.y;
				const double dz = (double)position.z - (double)current_mesh->bounds_center.z;
				const double distance = sqrt(dx * dx + dy * dy + dz * dz);

				SILK_TEST_CHECK(isfinite((double)position.x) &&
					isfinite((double)position.y) && isfinite((double)position.z));
				SILK_TEST_CHECK(isfinite((double)normal.x) &&
					isfinite((double)normal.y) && isfinite((double)normal.z));
				SILK_TEST_CHECK(silk_math_is_finite_float(
					current_mesh->stretch[vertex_index]));
				SILK_TEST_CHECK(isfinite(distance) &&
					distance <= (double)current_mesh->bounds_radius + 2.0e-5);
			}
			for (row = 0u; row <= (size_t)SILK_GEOMETRY_LEG_GRID_ROWS; ++row)
			{
				const size_t first =
					row * ((size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u);
				const size_t last = first + (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS;
				const SilkVec3 first_normal = current_mesh->normals[first];
				const SilkVec3 last_normal = current_mesh->normals[last];

				SILK_TEST_CHECK(first_normal.x == last_normal.x &&
					first_normal.y == last_normal.y &&
					first_normal.z == last_normal.z);
			}
		}
		for (node_index = 0u; node_index < leg_patch.node_count; ++node_index)
		{
			const size_t vertex_index = (size_t)leg_patch.nodes[node_index].vertex_index;
			if (mesh->stretch[vertex_index] > 1.0e-7f)
				has_nonzero_stretch = 1;
		}
		SILK_TEST_CHECK(has_nonzero_stretch);
	}
	SILK_TEST_CHECK(silk_test_stocking_derived_data_failure_is_atomic(
		scene, &leg_patch, &drag));
	SILK_TEST_CHECK(silk_stocking_step_cpu_reference(
		&leg_patch, &rise_patch, &drag,
		scene->stockings, &scene->leg_colliders, &contact_hull, 0.0f) == 0);
	SILK_TEST_CHECK(drag.initialized == 1);
	SILK_TEST_CHECK(silk_stocking_end_drag(&drag));
	SILK_TEST_CHECK(drag.held == 0);
	SILK_TEST_CHECK(drag.target_body_local.x == 0.0f &&
		drag.target_body_local.y == 0.0f &&
		drag.target_body_local.z == 0.0f);

	for (step_index = 0u; step_index < 100u && drag.initialized == 1; ++step_index)
	{
		SILK_TEST_CHECK(silk_skirt_clear_collision_contact(&contact_hull));
		SILK_TEST_CHECK(silk_stocking_step_cpu_reference(
			&leg_patch, &rise_patch, &drag,
			scene->stockings, &scene->leg_colliders, &contact_hull, (float)fixed_step));
	}
	SILK_TEST_CHECK(drag.initialized == 0);
	SILK_TEST_CHECK(leg_patch.initialized == 0);
	SILK_TEST_CHECK(memcmp(
		mesh->positions,
		mesh->rest_positions,
		mesh->vertex_count * sizeof(*mesh->positions)) == 0);
	SILK_TEST_CHECK(memcmp(
		mesh->normals,
		mesh->rest_normals,
		mesh->vertex_count * sizeof(*mesh->normals)) == 0);
	SILK_TEST_CHECK(
		mesh->bounds_center.x == mesh->rest_bounds_center.x &&
		mesh->bounds_center.y == mesh->rest_bounds_center.y &&
		mesh->bounds_center.z == mesh->rest_bounds_center.z &&
		mesh->bounds_radius == mesh->rest_bounds_radius);
	SILK_TEST_CHECK(silk_stocking_step_cpu_reference(
		&leg_patch, &rise_patch, &drag,
		scene->stockings, &scene->leg_colliders, &contact_hull, (float)fixed_step) == 0);

	/*
	 * Select a real cross-chart joined rise vertex, then exercise canonical
	 * representative integration and fan-out to every chart copy.
	 */
	{
		const SilkRiseStitchGraph *graph = &scene->rise_stitches;
		size_t graph_node_index;
		int found_pick = 0;

		for (graph_node_index = 0u;
			graph_node_index < graph->node_count && !found_pick;
			++graph_node_index)
		{
			const SilkRiseStitchNode *graph_node =
				&graph->nodes[graph_node_index];
			size_t copy_index;
			int has_left = 0;
			int has_right = 0;

			if (graph_node->copy_count < 2u ||
				graph_node->rest_position.y <= 2.72f ||
				graph_node->rest_position.y >= 4.003f)
				continue;

			for (copy_index = 0u; copy_index < graph_node->copy_count; ++copy_index)
			{
				const SilkRiseStitchCopy *copy =
					&graph->copies[graph_node->copy_offset + copy_index];
				if (copy->chart_index == 0u)
					has_left = 1;
				else if (copy->chart_index == 1u)
					has_right = 1;
			}
			if (!has_left || !has_right)
				continue;

			for (copy_index = 0u; copy_index < graph_node->copy_count; ++copy_index)
			{
				const SilkRiseStitchCopy *copy =
					&graph->copies[graph_node->copy_offset + copy_index];
				if (copy->chart_index > 1u ||
					!silk_test_prepare_stocking_vertex_pick(
						&scene->stockings[copy->chart_index],
						copy->vertex_index,
						&pick))
					continue;
				if (pick.position.y <= 2.72f)
					continue;
				found_pick = 1;
				break;
			}
		}
		SILK_TEST_CHECK(found_pick);
	}

	SILK_TEST_CHECK(silk_stocking_build_rise_patch(
		&scene->rise_stitches,
		scene->stockings,
		&pick,
		&rise_patch));
	SILK_TEST_CHECK(silk_stocking_begin_drag(
		&pick, (SilkVec3){0.0f, 0.0f, 1.0f}, &drag));
	drag.target_body_local = (SilkVec3){0.045f, 0.055f, -0.025f};
	drag.tension = 0.5f;

	for (step_index = 0u; step_index < 4u; ++step_index)
	{
		SILK_TEST_CHECK(silk_skirt_clear_collision_contact(&contact_hull));
		SILK_TEST_CHECK(silk_stocking_step_cpu_reference(
			&leg_patch, &rise_patch, &drag,
			scene->stockings, &scene->leg_colliders, &contact_hull, (float)fixed_step));
	}

	deposited = 0;
	for (contact_index = 0u;
		contact_index < (size_t)SILK_SKIRT_HULL_SAMPLE_COUNT;
		++contact_index)
	{
		if (contact_values[contact_index] > 0.0f)
		{
			deposited = 1;
			break;
		}
	}
	SILK_TEST_CHECK(deposited);
	SILK_TEST_CHECK(silk_skirt_clear_collision_contact(&contact_hull));

	changed = 0;
	{
		int has_distinct_rest_copy = 0;
		for (node_index = 0u; node_index < rise_patch.node_count; ++node_index)
		{
			const SilkStockingRisePatchNode *node = &rise_patch.nodes[node_index];
			const SilkRiseStitchCopy *copies =
				&rise_patch.copies[node->copy_offset];
			const SilkVec3 representative =
				scene->stockings[node->chart_index].positions[node->vertex_index];
			const SilkVec3 representative_rest =
				scene->stockings[node->chart_index].rest_positions[node->vertex_index];
			size_t copy_index;

			if (fabs((double)node->displacement.x) > 1.0e-7 ||
				fabs((double)node->displacement.y) > 1.0e-7 ||
				fabs((double)node->displacement.z) > 1.0e-7)
			{
				changed = 1;
			}

			for (copy_index = 0u; copy_index < node->copy_count; ++copy_index)
			{
				const SilkRiseStitchCopy *copy = &copies[copy_index];
				const SilkVec3 position =
					scene->stockings[copy->chart_index].positions[copy->vertex_index];
				const SilkVec3 rest_position =
					scene->stockings[copy->chart_index].rest_positions[copy->vertex_index];
				if (rest_position.x != representative_rest.x ||
					rest_position.y != representative_rest.y ||
					rest_position.z != representative_rest.z)
				{
					has_distinct_rest_copy = 1;
				}
				SILK_TEST_CHECK(position.x == representative.x);
				SILK_TEST_CHECK(position.y == representative.y);
				SILK_TEST_CHECK(position.z == representative.z);
			}
		}
		SILK_TEST_CHECK(has_distinct_rest_copy);
	}
	SILK_TEST_CHECK(changed);
	SILK_TEST_CHECK(silk_stocking_update_derived_data(
		NULL, &rise_patch, &drag, scene->stockings, &scene->rise_stitches));
	{
		size_t patch_node_index;
		int has_nonzero_stretch = 0;

		for (patch_node_index = 0u;
			patch_node_index < rise_patch.node_count;
			++patch_node_index)
		{
			const SilkStockingRisePatchNode *node =
				&rise_patch.nodes[patch_node_index];
			const SilkRiseStitchCopy *copies =
				&rise_patch.copies[node->copy_offset];
			const SilkStockingMesh *representative_mesh =
				&scene->stockings[node->chart_index];
			const SilkVec3 representative_normal =
				representative_mesh->normals[node->vertex_index];
			const float representative_stretch =
				representative_mesh->stretch[node->vertex_index];
			size_t copy_index;

			if (representative_stretch > 1.0e-7f)
				has_nonzero_stretch = 1;
			for (copy_index = 0u; copy_index < node->copy_count; ++copy_index)
			{
				const SilkRiseStitchCopy *copy = &copies[copy_index];
				const SilkStockingMesh *copy_mesh =
					&scene->stockings[copy->chart_index];
				const SilkVec3 copy_normal = copy_mesh->normals[copy->vertex_index];

				SILK_TEST_CHECK(copy_mesh->stretch[copy->vertex_index] ==
					representative_stretch);
				SILK_TEST_CHECK(copy_normal.x == representative_normal.x &&
					copy_normal.y == representative_normal.y &&
					copy_normal.z == representative_normal.z);
			}
		}
		SILK_TEST_CHECK(has_nonzero_stretch);
	}
	SILK_TEST_CHECK(silk_stocking_end_drag(&drag));
	for (step_index = 0u; step_index < 100u && drag.initialized == 1; ++step_index)
	{
		SILK_TEST_CHECK(silk_skirt_clear_collision_contact(&contact_hull));
		SILK_TEST_CHECK(silk_stocking_step_cpu_reference(
			&leg_patch, &rise_patch, &drag,
			scene->stockings, &scene->leg_colliders, &contact_hull, (float)fixed_step));
	}
	SILK_TEST_CHECK(drag.initialized == 0);
	SILK_TEST_CHECK(rise_patch.initialized == 0);
	SILK_TEST_CHECK(memcmp(
		scene->stockings[0].positions,
		scene->stockings[0].rest_positions,
		scene->stockings[0].vertex_count * sizeof(*scene->stockings[0].positions)) == 0);
	SILK_TEST_CHECK(memcmp(
		scene->stockings[1].positions,
		scene->stockings[1].rest_positions,
		scene->stockings[1].vertex_count * sizeof(*scene->stockings[1].positions)) == 0);
	SILK_TEST_CHECK(memcmp(
		scene->stockings[0].normals,
		scene->stockings[0].rest_normals,
		scene->stockings[0].vertex_count * sizeof(*scene->stockings[0].normals)) == 0);
	SILK_TEST_CHECK(memcmp(
		scene->stockings[1].normals,
		scene->stockings[1].rest_normals,
		scene->stockings[1].vertex_count * sizeof(*scene->stockings[1].normals)) == 0);
	for (node_index = 0u; node_index < 2u; ++node_index)
	{
		const SilkStockingMesh *parked_mesh = &scene->stockings[node_index];
		SILK_TEST_CHECK(
			parked_mesh->bounds_center.x == parked_mesh->rest_bounds_center.x &&
			parked_mesh->bounds_center.y == parked_mesh->rest_bounds_center.y &&
			parked_mesh->bounds_center.z == parked_mesh->rest_bounds_center.z &&
			parked_mesh->bounds_radius == parked_mesh->rest_bounds_radius);
	}

	silk_stocking_destroy_patch(&leg_patch);
	silk_stocking_destroy_rise_patch(&rise_patch);
	return 1;
}


static int silk_test_stocking_release_patch_replacement(SilkSceneGeometry *scene)
{
	SilkStockingPatch leg_patch = {0};
	SilkStockingRisePatch rise_patch = {0};
	SilkStockingDrag drag = {0};
	SilkRendererPick pick = {0};
	SilkStockingMesh *mesh;
	size_t vertex_index;
	size_t chart_index;
	size_t copy_index;
	size_t hit_corner;
	double captured_position[3];
	int changed_charts[2] = {0, 0};

	SILK_TEST_CHECK(scene != NULL && scene->initialized == 1);

	/* A held patch cannot be parked by a replacement press. */
	mesh = &scene->stockings[0];
	SILK_TEST_CHECK(silk_test_prepare_stocking_pick(mesh, 80u, 127u, &pick));
	SILK_TEST_CHECK(silk_stocking_build_leg_patch(
		&scene->profiles, mesh, &pick, &leg_patch));
	SILK_TEST_CHECK(silk_stocking_begin_drag(
		&pick, (SilkVec3){0.0f, 0.0f, 1.0f}, &drag));
	SILK_TEST_CHECK(!silk_stocking_park_released_patch(
		&leg_patch, &rise_patch, &drag, scene->stockings));
	SILK_TEST_CHECK(leg_patch.initialized == 1 && drag.held == 1);
	SILK_TEST_CHECK(silk_stocking_end_drag(&drag));

	vertex_index = (size_t)pick.vertex_indices[0];
	mesh->positions[vertex_index].x += 0.025f;
	mesh->normals[vertex_index].x += 0.1f;
	mesh->stretch[vertex_index] = 0.5f;
	captured_position[0] = 0.0;
	captured_position[1] = 0.0;
	captured_position[2] = 0.0;
	for (hit_corner = 0u; hit_corner < 3u; ++hit_corner)
	{
		const size_t corner_vertex = (size_t)pick.vertex_indices[hit_corner];
		const double weight = (double)pick.barycentric[hit_corner];
		captured_position[0] += weight * (double)mesh->positions[corner_vertex].x;
		captured_position[1] += weight * (double)mesh->positions[corner_vertex].y;
		captured_position[2] += weight * (double)mesh->positions[corner_vertex].z;
	}
	pick.position = (SilkVec3){
		(float)captured_position[0],
		(float)captured_position[1],
		(float)captured_position[2]};
	mesh->bounds_center.x += 0.01f;
	mesh->bounds_radius += 0.01f;

	SILK_TEST_CHECK(silk_stocking_park_released_patch(
		&leg_patch, &rise_patch, &drag, scene->stockings));
	SILK_TEST_CHECK(drag.initialized == 0 &&
		leg_patch.initialized == 0 && leg_patch.nodes == NULL);
	SILK_TEST_CHECK(memcmp(
		mesh->positions, mesh->rest_positions,
		mesh->vertex_count * sizeof(*mesh->positions)) == 0);
	SILK_TEST_CHECK(memcmp(
		mesh->normals, mesh->rest_normals,
		mesh->vertex_count * sizeof(*mesh->normals)) == 0);
	for (vertex_index = 0u; vertex_index < mesh->vertex_count; ++vertex_index)
		SILK_TEST_CHECK(mesh->stretch[vertex_index] == 0.0f);
	SILK_TEST_CHECK(
		mesh->bounds_center.x == mesh->rest_bounds_center.x &&
		mesh->bounds_center.y == mesh->rest_bounds_center.y &&
		mesh->bounds_center.z == mesh->rest_bounds_center.z &&
		mesh->bounds_radius == mesh->rest_bounds_radius);

	/* Rebuild the ordinary patch from its captured pre-park hit. */
	SILK_TEST_CHECK(!silk_stocking_build_leg_patch(
		&scene->profiles, mesh, &pick, &leg_patch));
	SILK_TEST_CHECK(silk_stocking_build_leg_patch_from_captured_hit(
		&scene->profiles, mesh, &pick, &leg_patch));
	SILK_TEST_CHECK(silk_stocking_begin_drag(
		&pick, (SilkVec3){0.0f, 0.0f, 1.0f}, &drag));
	SILK_TEST_CHECK(leg_patch.initialized == 1 && drag.held == 1);
	SILK_TEST_CHECK(silk_stocking_end_drag(&drag));
	SILK_TEST_CHECK(silk_stocking_park_released_patch(
		&leg_patch, &rise_patch, &drag, scene->stockings));

	/*
	 * Repeat against a cross-chart rise patch: both UV copies must return to
	 * rest together, otherwise the next pick can see a split rise seam.
	 */
	{
		const SilkRiseStitchGraph *graph = &scene->rise_stitches;
		size_t graph_node_index;
		int found_pick = 0;

		for (graph_node_index = 0u;
			graph_node_index < graph->node_count && !found_pick;
			++graph_node_index)
		{
			const SilkRiseStitchNode *node = &graph->nodes[graph_node_index];
			size_t graph_copy_index;
			int has_left = 0;
			int has_right = 0;

			if (node->copy_count < 2u ||
				node->rest_position.y <= 2.72f ||
				node->rest_position.y >= 4.003f)
				continue;
			for (graph_copy_index = 0u;
				graph_copy_index < node->copy_count; ++graph_copy_index)
			{
				const SilkRiseStitchCopy *copy =
					&graph->copies[node->copy_offset + graph_copy_index];
				if (copy->chart_index == 0u)
					has_left = 1;
				else if (copy->chart_index == 1u)
					has_right = 1;
			}
			if (!has_left || !has_right)
				continue;
			for (graph_copy_index = 0u;
				graph_copy_index < node->copy_count; ++graph_copy_index)
			{
				const SilkRiseStitchCopy *copy =
					&graph->copies[node->copy_offset + graph_copy_index];
				if (copy->chart_index > 1u ||
					!silk_test_prepare_stocking_vertex_pick(
						&scene->stockings[copy->chart_index],
						copy->vertex_index, &pick) ||
					pick.position.y <= 2.72f)
				{
					continue;
				}
				found_pick = 1;
				break;
			}
		}
		SILK_TEST_CHECK(found_pick);
	}

	SILK_TEST_CHECK(silk_stocking_build_rise_patch(
		&scene->rise_stitches, scene->stockings, &pick, &rise_patch));
	SILK_TEST_CHECK(rise_patch.initialized == 1 && rise_patch.mesh_mask == 3u);
	SILK_TEST_CHECK(silk_stocking_begin_drag(
		&pick, (SilkVec3){0.0f, 0.0f, 1.0f}, &drag));
	SILK_TEST_CHECK(silk_stocking_end_drag(&drag));

	for (copy_index = 0u; copy_index < rise_patch.copy_count; ++copy_index)
	{
		const SilkRiseStitchCopy *copy = &rise_patch.copies[copy_index];
		SilkStockingMesh *copy_mesh = &scene->stockings[copy->chart_index];
		const size_t copy_vertex = (size_t)copy->vertex_index;

		copy_mesh->positions[copy_vertex].x += 0.015f;
		copy_mesh->normals[copy_vertex].x += 0.05f;
		copy_mesh->stretch[copy_vertex] = 0.25f;
		changed_charts[copy->chart_index] = 1;
	}
	chart_index = pick.surface == SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT ? 0u : 1u;
	captured_position[0] = 0.0;
	captured_position[1] = 0.0;
	captured_position[2] = 0.0;
	for (hit_corner = 0u; hit_corner < 3u; ++hit_corner)
	{
		const size_t corner_vertex = (size_t)pick.vertex_indices[hit_corner];
		const double weight = (double)pick.barycentric[hit_corner];
		const SilkVec3 current_position =
			scene->stockings[chart_index].positions[corner_vertex];
		captured_position[0] += weight * (double)current_position.x;
		captured_position[1] += weight * (double)current_position.y;
		captured_position[2] += weight * (double)current_position.z;
	}
	pick.position = (SilkVec3){
		(float)captured_position[0],
		(float)captured_position[1],
		(float)captured_position[2]};
	SILK_TEST_CHECK(fabsf(pick.position.x -
		scene->stockings[chart_index].rest_positions[pick.vertex_indices[0]].x) > 0.001f);
	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		scene->stockings[chart_index].bounds_center.x += 0.01f;
		scene->stockings[chart_index].bounds_radius += 0.01f;
		SILK_TEST_CHECK(changed_charts[chart_index] == 1);
	}

	SILK_TEST_CHECK(silk_stocking_park_released_patch(
		&leg_patch, &rise_patch, &drag, scene->stockings));
	SILK_TEST_CHECK(drag.initialized == 0 &&
		rise_patch.initialized == 0 && rise_patch.copies == NULL);
	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		const SilkStockingMesh *parked_mesh = &scene->stockings[chart_index];

		SILK_TEST_CHECK(memcmp(
			parked_mesh->positions, parked_mesh->rest_positions,
			parked_mesh->vertex_count * sizeof(*parked_mesh->positions)) == 0);
		SILK_TEST_CHECK(memcmp(
			parked_mesh->normals, parked_mesh->rest_normals,
			parked_mesh->vertex_count * sizeof(*parked_mesh->normals)) == 0);
		for (vertex_index = 0u;
			vertex_index < parked_mesh->vertex_count; ++vertex_index)
		{
			SILK_TEST_CHECK(parked_mesh->stretch[vertex_index] == 0.0f);
		}
		SILK_TEST_CHECK(
			parked_mesh->bounds_center.x == parked_mesh->rest_bounds_center.x &&
			parked_mesh->bounds_center.y == parked_mesh->rest_bounds_center.y &&
			parked_mesh->bounds_center.z == parked_mesh->rest_bounds_center.z &&
			parked_mesh->bounds_radius == parked_mesh->rest_bounds_radius);
	}

	/* Rebuild the rise patch from its captured pre-park hit as well. */
	SILK_TEST_CHECK(!silk_stocking_build_rise_patch(
		&scene->rise_stitches, scene->stockings, &pick, &rise_patch));
	SILK_TEST_CHECK(silk_stocking_build_rise_patch_from_captured_hit(
		&scene->rise_stitches, scene->stockings, &pick, &rise_patch));
	SILK_TEST_CHECK(silk_stocking_begin_drag(
		&pick, (SilkVec3){0.0f, 0.0f, 1.0f}, &drag));
	SILK_TEST_CHECK(rise_patch.initialized == 1 && drag.held == 1);
	SILK_TEST_CHECK(silk_stocking_end_drag(&drag));
	SILK_TEST_CHECK(silk_stocking_park_released_patch(
		&leg_patch, &rise_patch, &drag, scene->stockings));

	silk_stocking_destroy_patch(&leg_patch);
	silk_stocking_destroy_rise_patch(&rise_patch);
	return 1;
}

static int silk_test_body_swing(void)
{
	SilkBodySwing actual = {0};
	SilkBodySwing unchanged;
	const SilkVec3 target = {0.42f, -0.21f, 0.17f};
	const double delta_seconds = 1.0 / 90.0;
	double expected_offset_x = 0.0;
	double expected_offset_y = 0.0;
	double expected_velocity_x = 0.0;
	double expected_velocity_y = 0.0;
	double expected_tension = 0.0;
	unsigned int step_index;

	/* With no held pull, an idle oscillator remains exactly at rest. */
	SILK_TEST_CHECK(silk_body_swing_step(
		&actual, delta_seconds, 0, (SilkVec3){0.0f, 0.0f, 0.0f}, 0.0f));
	SILK_TEST_CHECK(actual.offset_x == 0.0 && actual.offset_y == 0.0);
	SILK_TEST_CHECK(actual.velocity_x == 0.0 && actual.velocity_y == 0.0);
	SILK_TEST_CHECK(actual.tension == 0.0);

	/* Compare the held response against the source's velocity-first update. */
	for (step_index = 0u; step_index < 90u; ++step_index)
	{
		expected_velocity_x +=
			((target.x * 0.065 - expected_offset_x) * 62.0 -
				6.0 * expected_velocity_x) * delta_seconds;
		expected_velocity_y +=
			((target.y * 0.05 - expected_offset_y) * 62.0 -
				6.0 * expected_velocity_y) * delta_seconds;
		expected_offset_x += expected_velocity_x * delta_seconds;
		expected_offset_y += expected_velocity_y * delta_seconds;
		expected_tension = 0.75;

		SILK_TEST_CHECK(silk_body_swing_step(
			&actual, delta_seconds, 1, target, 0.75f));
		SILK_TEST_CHECK(fabs(actual.offset_x - expected_offset_x) < 1.0e-13);
		SILK_TEST_CHECK(fabs(actual.offset_y - expected_offset_y) < 1.0e-13);
		SILK_TEST_CHECK(fabs(actual.velocity_x - expected_velocity_x) < 1.0e-13);
		SILK_TEST_CHECK(fabs(actual.velocity_y - expected_velocity_y) < 1.0e-13);
		SILK_TEST_CHECK(actual.tension == expected_tension);
	}

	/*
	 * A released or already-parked patch supplies no force even when the
	 * caller still has a stale nonzero target; spring/damping and tension
	 * continue to advance on fixed steps without an active patch.
	 */
	for (step_index = 0u; step_index < 360u; ++step_index)
	{
		expected_velocity_x +=
			((0.0 - expected_offset_x) * 62.0 -
				6.0 * expected_velocity_x) * delta_seconds;
		expected_velocity_y +=
			((0.0 - expected_offset_y) * 62.0 -
				6.0 * expected_velocity_y) * delta_seconds;
		expected_offset_x += expected_velocity_x * delta_seconds;
		expected_offset_y += expected_velocity_y * delta_seconds;
		expected_tension *= exp(-delta_seconds * 9.0);

		SILK_TEST_CHECK(silk_body_swing_step(
			&actual, delta_seconds, 0, target, 0.0f));
		SILK_TEST_CHECK(fabs(actual.offset_x - expected_offset_x) < 1.0e-13);
		SILK_TEST_CHECK(fabs(actual.offset_y - expected_offset_y) < 1.0e-13);
		SILK_TEST_CHECK(fabs(actual.velocity_x - expected_velocity_x) < 1.0e-13);
		SILK_TEST_CHECK(fabs(actual.velocity_y - expected_velocity_y) < 1.0e-13);
		SILK_TEST_CHECK(fabs(actual.tension - expected_tension) < 1.0e-13);
	}
	SILK_TEST_CHECK(fabs(actual.offset_x) < 1.0e-5);
	SILK_TEST_CHECK(fabs(actual.offset_y) < 1.0e-5);
	SILK_TEST_CHECK(actual.tension < 1.0e-12);

	/*
	 * Exercise the no-pinch HTML physics(dt) path with changing pull targets,
	 * release/re-grab transitions and stale input that must be ignored.
	 */
	actual = (SilkBodySwing){0};
	expected_offset_x = 0.0;
	expected_offset_y = 0.0;
	expected_velocity_x = 0.0;
	expected_velocity_y = 0.0;
	expected_tension = 0.0;
	for (step_index = 0u; step_index < 450u; ++step_index)
	{
		const double phase = (double)step_index;
		const int held = step_index < 90u ||
			(step_index >= 135u && step_index < 225u) ||
			(step_index >= 270u && step_index < 315u);
		const SilkVec3 trajectory_target = {
			(float)(0.38 * sin(phase * 0.071) - 0.04),
			(float)(0.24 * cos(phase * 0.053) + 0.025),
			(float)(0.60 * sin(phase * 0.11))
		};
		const float requested_tension = (float)(
			0.18 + 0.72 * (0.5 + 0.5 * sin(phase * 0.037)));
		const float supplied_tension = held ? requested_tension : 0.91f;
		const double sway_x = held ?
			(double)trajectory_target.x * 0.065 : 0.0;
		const double sway_y = held ?
			(double)trajectory_target.y * 0.05 : 0.0;

		if (held)
		{
			expected_tension = (double)requested_tension;
		}
		else
		{
			expected_tension *= exp(-delta_seconds * 9.0);
		}
		expected_velocity_x +=
			((sway_x - expected_offset_x) * 62.0 -
				6.0 * expected_velocity_x) * delta_seconds;
		expected_velocity_y +=
			((sway_y - expected_offset_y) * 62.0 -
				6.0 * expected_velocity_y) * delta_seconds;
		expected_offset_x += expected_velocity_x * delta_seconds;
		expected_offset_y += expected_velocity_y * delta_seconds;

		SILK_TEST_CHECK(silk_body_swing_step(
			&actual, delta_seconds, held, trajectory_target, supplied_tension));
		SILK_TEST_CHECK(fabs(actual.offset_x - expected_offset_x) < 1.0e-13);
		SILK_TEST_CHECK(fabs(actual.offset_y - expected_offset_y) < 1.0e-13);
		SILK_TEST_CHECK(fabs(actual.velocity_x - expected_velocity_x) < 1.0e-13);
		SILK_TEST_CHECK(fabs(actual.velocity_y - expected_velocity_y) < 1.0e-13);
		SILK_TEST_CHECK(fabs(actual.tension - expected_tension) < 1.0e-13);
	}
	/* Invalid inputs must not partially change any swing state. */
	unchanged = actual;
	SILK_TEST_CHECK(!silk_body_swing_step(
		&actual, -delta_seconds, 0, (SilkVec3){0.0f, 0.0f, 0.0f}, 0.0f));
	SILK_TEST_CHECK(actual.offset_x == unchanged.offset_x &&
		actual.offset_y == unchanged.offset_y &&
		actual.velocity_x == unchanged.velocity_x &&
		actual.velocity_y == unchanged.velocity_y &&
		actual.tension == unchanged.tension);
	SILK_TEST_CHECK(!silk_body_swing_step(
		&actual, delta_seconds, 2, target, 0.0f));
	SILK_TEST_CHECK(actual.offset_x == unchanged.offset_x &&
		actual.offset_y == unchanged.offset_y &&
		actual.velocity_x == unchanged.velocity_x &&
		actual.velocity_y == unchanged.velocity_y &&
		actual.tension == unchanged.tension);
	SILK_TEST_CHECK(!silk_body_swing_step(
		&actual, delta_seconds, 1,
		(SilkVec3){NAN, 0.0f, 0.0f}, 0.5f));
	SILK_TEST_CHECK(actual.offset_x == unchanged.offset_x &&
		actual.offset_y == unchanged.offset_y &&
		actual.velocity_x == unchanged.velocity_x &&
		actual.velocity_y == unchanged.velocity_y &&
		actual.tension == unchanged.tension);
	SILK_TEST_CHECK(!silk_body_swing_step(
		&actual, delta_seconds, 1, target, NAN));
	SILK_TEST_CHECK(actual.offset_x == unchanged.offset_x &&
		actual.offset_y == unchanged.offset_y &&
		actual.velocity_x == unchanged.velocity_x &&
		actual.velocity_y == unchanged.velocity_y &&
		actual.tension == unchanged.tension);

	return 1;
}


/*
 * Static checkpoints independently evaluated from silk.html's no-pinch
 * physics(dt) recurrence. Inputs are piecewise constant and exactly
 * representable as float values; released steps deliberately carry stale
 * nonzero targets to verify that the HTML path applies zero forcing.
 */
static int silk_test_body_swing_html_reference(void)
{
	typedef struct SilkTestBodySwingGoldenSample
	{
		unsigned int step;
		double offset_x;
		double offset_y;
		double velocity_x;
		double velocity_y;
		double tension;
	} SilkTestBodySwingGoldenSample;

	static const SilkTestBodySwingGoldenSample golden_samples[] = {
		{5u, 0.003354836992510742, -0.0012903219201964395,
			0.09490832318526464, -0.03650320122510178, 0.75},
		{10u, 0.0063420722035613785, -0.0008263561395857497,
			0.02784518652803907, 0.034919314405208374, 0.5},
		{16u, 0.006853257906665848, 0.0010471320351809034,
			-0.005242232595998553, 0.02277939504355242,
			0.2744058180470131},
		{21u, 0.0033992444782314623, 0.002585603444810466,
			-0.09458422261806493, 0.029923230656176913, 0.625},
		{30u, -0.0036453954439795424, 0.0038108271984492606,
			-0.04846756539691254, -0.00038411024460438753,
			0.2541060373378743}
	};
	SilkBodySwing actual = {0};
	const double delta_seconds = 1.0 / 90.0;
	const size_t golden_sample_count =
		sizeof(golden_samples) / sizeof(golden_samples[0]);
	size_t golden_sample_index = 0u;
	unsigned int step_index;

	for (step_index = 0u; step_index < 30u; ++step_index)
	{
		SilkVec3 target;
		int held;
		float held_tension;

		if (step_index < 5u)
		{
			held = 1;
			target = (SilkVec3){0.5f, -0.25f, 0.0f};
			held_tension = 0.75f;
		}
		else if (step_index < 10u)
		{
			held = 1;
			target = (SilkVec3){-0.125f, 0.375f, 0.0f};
			held_tension = 0.5f;
		}
		else if (step_index < 16u)
		{
			held = 0;
			target = (SilkVec3){0.75f, -0.5f, 0.0f};
			held_tension = 0.9f;
		}
		else if (step_index < 21u)
		{
			held = 1;
			target = (SilkVec3){-0.375f, 0.125f, 0.0f};
			held_tension = 0.625f;
		}
		else
		{
			held = 0;
			target = (SilkVec3){-0.25f, 0.5f, 0.0f};
			held_tension = 0.875f;
		}

		SILK_TEST_CHECK(silk_body_swing_step(
			&actual, delta_seconds, held, target, held_tension));

		if (golden_sample_index < golden_sample_count &&
			step_index + 1u == golden_samples[golden_sample_index].step)
		{
			const SilkTestBodySwingGoldenSample *expected =
				&golden_samples[golden_sample_index];

			SILK_TEST_CHECK(fabs(actual.offset_x - expected->offset_x) <= 1.0e-12);
			SILK_TEST_CHECK(fabs(actual.offset_y - expected->offset_y) <= 1.0e-12);
			SILK_TEST_CHECK(fabs(actual.velocity_x - expected->velocity_x) <= 1.0e-12);
			SILK_TEST_CHECK(fabs(actual.velocity_y - expected->velocity_y) <= 1.0e-12);
			SILK_TEST_CHECK(fabs(actual.tension - expected->tension) <= 1.0e-12);
			++golden_sample_index;
		}
	}

	SILK_TEST_CHECK(golden_sample_index == golden_sample_count);
	return 1;
}

static int silk_test_body_pose(SilkSceneGeometry *scene)
{
	SilkBodyPose pose = {0};
	SilkStockingPatch patch = {0};
	SilkRendererPick pick = {0};
	SilkStockingDrag drag = {0};
	SilkVec3 zero_travel = {1.0f, 1.0f, 1.0f};
	SilkVec3 left_travel;
	SilkVec3 right_travel;
	SilkVec3 original_skin;
	SilkVec3 original_left_rest;
	SilkVec3 original_right_rest;
	SilkVec3 original_anchor_rest;
	SilkVec3 test_travel;
	float expected_pose_delta;
	float expected_preserved_displacement;
	const float preserved_displacement = 0.00025f;
	const size_t stride =
		(size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u;
	const size_t test_vertex = 80u * stride + 63u;
	const size_t preserved_vertex = 40u * stride + 12u;
	const size_t collider_row = 100u;
	const SilkLegColliderRow *left_collider_row;
	float expected_center_x;
	float expected_center_z;
	int geometry_changed = 0;
	size_t node_index;
	unsigned int frame_index;

	SILK_TEST_CHECK(scene != NULL && scene->initialized == 1);
	SILK_TEST_CHECK(silk_geometry_sample_leg_pose_travel(
		&scene->profiles, 0.0f, -1, &zero_travel));
	SILK_TEST_CHECK(zero_travel.x == 0.0f &&
		zero_travel.y == 0.0f && zero_travel.z == 0.0f);
	SILK_TEST_CHECK(silk_geometry_sample_leg_pose_travel(
		&scene->profiles, SILK_GEOMETRY_LEG_MAX_HEIGHT, -1, &zero_travel));
	SILK_TEST_CHECK(zero_travel.x == 0.0f &&
		zero_travel.y == 0.0f && zero_travel.z == 0.0f);
	SILK_TEST_CHECK(silk_geometry_sample_leg_pose_travel(
		&scene->profiles, 1.2f, -1, &left_travel));
	SILK_TEST_CHECK(silk_geometry_sample_leg_pose_travel(
		&scene->profiles, 1.2f, 1, &right_travel));
	SILK_TEST_CHECK(left_travel.x > 0.0f && right_travel.x < 0.0f);
	SILK_TEST_CHECK(silk_test_near(left_travel.z, right_travel.z, 1.0e-7f));
	zero_travel = (SilkVec3){1.25f, -2.5f, 5.0f};
	SILK_TEST_CHECK(!silk_geometry_sample_leg_pose_travel(
		&scene->profiles, -0.01f, -1, &zero_travel));
	SILK_TEST_CHECK(zero_travel.x == 1.25f &&
		zero_travel.y == -2.5f && zero_travel.z == 5.0f);
	SILK_TEST_CHECK(!silk_geometry_sample_leg_pose_travel(
		&scene->profiles, 3.93f, 1, &zero_travel));
	SILK_TEST_CHECK(zero_travel.x == 1.25f &&
		zero_travel.y == -2.5f && zero_travel.z == 5.0f);

	SILK_TEST_CHECK(silk_body_pose_initialize(&pose, scene));
	SILK_TEST_CHECK(silk_test_prepare_stocking_pick(
		&scene->stockings[0], 80u,
		(size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS / 2u, &pick));
	SILK_TEST_CHECK(silk_stocking_build_leg_patch(
		&scene->profiles, &scene->stockings[0], &pick, &patch));
	SILK_TEST_CHECK(silk_stocking_begin_drag(
		&pick, (SilkVec3){0.0f, 0.0f, 1.0f}, &drag));
	drag.solver_initialized = 1;

	original_skin = scene->leg_skin[0].positions[test_vertex];
	original_left_rest = scene->stockings[0].rest_positions[test_vertex];
	original_right_rest = scene->stockings[1].rest_positions[test_vertex];
	original_anchor_rest = drag.anchor_rest_position;
	scene->stockings[0].positions[preserved_vertex].x += preserved_displacement;
	expected_preserved_displacement =
		scene->stockings[0].positions[preserved_vertex].x -
		scene->stockings[0].rest_positions[preserved_vertex].x;

	for (frame_index = 0u; frame_index < 4u; ++frame_index)
	{
		SILK_TEST_CHECK(silk_body_pose_advance_reflex(
			&pose, 0.055, 1, 1.0f, -1));
	}
	SILK_TEST_CHECK(silk_body_pose_apply(
		&pose, scene, &patch, NULL, &geometry_changed));
	SILK_TEST_CHECK(geometry_changed == 1);
	{
		const float row_y = (float)(
			80.0 * SILK_GEOMETRY_TORSO_HEIGHT /
			(double)SILK_GEOMETRY_LEG_GRID_ROWS);
		SILK_TEST_CHECK(silk_geometry_sample_leg_pose_travel(
			&scene->profiles, row_y, -1, &test_travel));
		expected_pose_delta = test_travel.x *
			scene->leg_colliders.legs[0].pose_amount;
		SILK_TEST_CHECK(silk_test_near(
			scene->stockings[0].rest_positions[test_vertex].x -
				original_left_rest.x,
			expected_pose_delta,
			1.0e-6f));
	}
	SILK_TEST_CHECK(
		scene->leg_skin[0].positions[test_vertex].x > original_skin.x);
	SILK_TEST_CHECK(
		scene->stockings[0].rest_positions[test_vertex].x >
		original_left_rest.x);
	SILK_TEST_CHECK(
		scene->stockings[1].rest_positions[test_vertex].x <
		original_right_rest.x);
	SILK_TEST_CHECK(
		scene->stockings[0].positions[test_vertex].x ==
			scene->stockings[0].rest_positions[test_vertex].x &&
		scene->stockings[0].positions[test_vertex].y ==
			scene->stockings[0].rest_positions[test_vertex].y &&
		scene->stockings[0].positions[test_vertex].z ==
			scene->stockings[0].rest_positions[test_vertex].z);
	SILK_TEST_CHECK(silk_test_near(
		scene->stockings[0].positions[preserved_vertex].x -
			scene->stockings[0].rest_positions[preserved_vertex].x,
		expected_preserved_displacement,
		1.0e-7f));
	SILK_TEST_CHECK(
		drag.anchor_rest_position.x == original_anchor_rest.x &&
		drag.anchor_rest_position.y == original_anchor_rest.y &&
		drag.anchor_rest_position.z == original_anchor_rest.z);

	left_collider_row = &scene->leg_colliders.legs[0].rows[collider_row];
	expected_center_x = left_collider_row->bind_center_x +
		left_collider_row->pose_travel_x *
		scene->leg_colliders.legs[0].pose_amount;
	expected_center_z = left_collider_row->bind_center_z +
		left_collider_row->pose_travel_z *
		scene->leg_colliders.legs[0].pose_amount;
	SILK_TEST_CHECK(silk_test_near(
		left_collider_row->center_x, expected_center_x, 1.0e-7f));
	SILK_TEST_CHECK(silk_test_near(
		left_collider_row->center_z, expected_center_z, 1.0e-7f));
	for (node_index = 0u; node_index < patch.node_count; ++node_index)
	{
		const SilkStockingPatchNode *node = &patch.nodes[node_index];
		const size_t vertex_index = (size_t)node->vertex_index;
		const SilkVec3 current = scene->stockings[0].positions[vertex_index];
		const SilkVec3 normal = scene->stockings[0].rest_normals[vertex_index];
		SILK_TEST_CHECK(node->previous_position.x == current.x &&
			node->previous_position.y == current.y &&
			node->previous_position.z == current.z);
		SILK_TEST_CHECK(silk_test_near(
			node->rest_normal.x, normal.x, 1.0e-6f));
		SILK_TEST_CHECK(silk_test_near(
			node->rest_normal.y, normal.y, 1.0e-6f));
		SILK_TEST_CHECK(silk_test_near(
			node->rest_normal.z, normal.z, 1.0e-6f));
	}
	SILK_TEST_CHECK(scene->stockings[0].rest_bounds_radius > 0.0f);
	SILK_TEST_CHECK(scene->stockings[0].bounds_radius > 0.0f);

	SILK_TEST_CHECK(silk_stocking_update_derived_data(
		&patch, NULL, &drag, scene->stockings, &scene->rise_stitches));
	for (node_index = 0u; node_index < patch.node_count; ++node_index)
	{
		const uint32_t vertex_index = patch.nodes[node_index].vertex_index;
		SILK_TEST_CHECK(silk_test_near(
			scene->stockings[0].stretch[vertex_index], 0.0f, 1.0e-5f));
	}
	SILK_TEST_CHECK(silk_stocking_end_drag(&drag));

	for (frame_index = 0u; frame_index < 240u; ++frame_index)
	{
		SILK_TEST_CHECK(silk_body_pose_advance_reflex(
			&pose, 0.055, 0, 0.0f, -1));
	}
	geometry_changed = 0;
	SILK_TEST_CHECK(silk_body_pose_apply(
		&pose, scene, &patch, NULL, &geometry_changed));
	SILK_TEST_CHECK(geometry_changed == 1);
	SILK_TEST_CHECK(silk_test_near(
		scene->leg_skin[0].positions[test_vertex].x, original_skin.x, 1.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		scene->stockings[0].rest_positions[test_vertex].x,
		original_left_rest.x, 1.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		scene->leg_colliders.legs[0].pose_amount, 0.0f, 1.0e-6f));

	geometry_changed = 1;
	SILK_TEST_CHECK(silk_body_pose_apply(
		&pose, scene, &patch, NULL, &geometry_changed));
	SILK_TEST_CHECK(geometry_changed == 0);
	silk_stocking_destroy_patch(&patch);
	silk_body_pose_destroy(&pose);
	return 1;
}


typedef struct SilkTestBodyReflexReference
{
	double value;
	double velocity;
	double onset;
	double excitation;
	double last_load;
	double following;
	double balance;
	int side;
} SilkTestBodyReflexReference;

static double silk_test_body_pose_reflex_smoothstep(
	double lower,
	double upper,
	double value)
{
	double t;

	if (value <= lower)
		return 0.0;
	if (value >= upper)
		return 1.0;

	t = (value - lower) / (upper - lower);
	return t * t * (3.0 - 2.0 * t);
}

/*
 * Independent test oracle transcribed from silk.html tickReflex(dt), with
 * the project-required tear-pulse branch omitted. Keep this separate from
 * src/body_pose.c so the regression can detect recurrence drift.
 */
static void silk_test_body_pose_reflex_reference_step(
	SilkTestBodyReflexReference *reference,
	double delta_seconds,
	int held,
	float tension,
	int active_side)
{
	const int loaded = held && tension > 0.065f;
	const double elapsed_before = reference->onset;
	const double load_rate = loaded && delta_seconds > 0.0 ?
		fmax(0.0, ((double)tension - reference->last_load) / delta_seconds) :
		0.0;
	double load;
	double target;
	double omega;
	double error;
	double b;
	double exponential;

	reference->onset = loaded ?
		reference->onset + delta_seconds :
		0.0;
	reference->excitation = fmax(
		reference->excitation * exp(-delta_seconds / 0.68),
		silk_test_body_pose_reflex_smoothstep(0.25, 1.6, load_rate));
	if (reference->onset > 0.055 && elapsed_before <= 0.055)
		reference->excitation = 1.0;
	if (loaded)
		reference->side = active_side;
	reference->last_load = loaded ? (double)tension : 0.0;

	load = loaded && reference->onset > 0.055 ?
		silk_test_body_pose_reflex_smoothstep(0.065, 0.66, (double)tension) :
		0.0;
	target = load * (0.49 + 0.51 * reference->excitation);
	omega = target > reference->value ? 18.0 : 8.7;
	error = reference->value - target;
	b = reference->velocity + omega * error;
	exponential = exp(-omega * delta_seconds);
	reference->value = target +
		(error + b * delta_seconds) * exponential;
	reference->velocity =
		(reference->velocity - omega * b * delta_seconds) * exponential;

	if (reference->value < 0.0)
		reference->value = 0.0;
	else if (reference->value > 1.0)
		reference->value = 1.0;

	if (target == 0.0 && reference->value < 0.0003 &&
		fabs(reference->velocity) < 0.005)
	{
		reference->value = 0.0;
		reference->velocity = 0.0;
	}

	reference->following +=
		(reference->value * 0.88 - reference->following) *
		(1.0 - exp(-delta_seconds * 8.2));
	reference->balance +=
		((double)reference->side * reference->following -
			reference->balance) *
		(1.0 - exp(-delta_seconds * 6.5));

	if (reference->value == 0.0 && reference->following < 0.0006)
	{
		reference->following = 0.0;
		reference->balance = 0.0;
	}
}

static int silk_test_body_pose_reflex_step(
	SilkBodyPose *pose,
	SilkTestBodyReflexReference *reference,
	double delta_seconds,
	int held,
	float tension,
	int active_side)
{
	double actual_balance;

	silk_test_body_pose_reflex_reference_step(
		reference, delta_seconds, held, tension, active_side);
	SILK_TEST_CHECK(silk_body_pose_advance_reflex(
		pose, delta_seconds, held, tension, active_side));
	SILK_TEST_CHECK(silk_body_pose_get_reflex_balance(pose, &actual_balance));
	SILK_TEST_CHECK(isfinite(actual_balance));
	SILK_TEST_CHECK(fabs(actual_balance - reference->balance) <= 2.0e-12);
	return 1;
}

static int silk_test_body_pose_reflex_check_geometry(
	SilkBodyPose *pose,
	SilkSceneGeometry *scene,
	const SilkTestBodyReflexReference *reference)
{
	const float expected_left = (float)(reference->side < 0 ?
		reference->value : reference->following);
	const float expected_right = (float)(reference->side > 0 ?
		reference->value : reference->following);
	int geometry_changed = 0;

	SILK_TEST_CHECK(silk_body_pose_apply(
		pose, scene, NULL, NULL, &geometry_changed));
	SILK_TEST_CHECK(geometry_changed == 0 || geometry_changed == 1);
	SILK_TEST_CHECK(silk_test_near(
		scene->leg_colliders.legs[0].pose_amount,
		expected_left,
		2.0e-6f));
	SILK_TEST_CHECK(silk_test_near(
		scene->leg_colliders.legs[1].pose_amount,
		expected_right,
		2.0e-6f));
	return 1;
}

static int silk_test_body_pose_reflex_reference(SilkSceneGeometry *scene)
{
	static const double delta_samples[] = {
		1.0 / 60.0,
		1.0 / 30.0,
		1.0 / 90.0,
		0.055
	};
	SilkBodyPose pose = {0};
	SilkTestBodyReflexReference reference = {0};
	size_t step_index;

	SILK_TEST_CHECK(scene != NULL && scene->initialized == 1);
	reference.side = 1;
	SILK_TEST_CHECK(silk_body_pose_initialize(&pose, scene));

	/* The strict load threshold must not activate at exactly 0.065. */
	for (step_index = 0u; step_index < 4u; ++step_index)
	{
		SILK_TEST_CHECK(silk_test_body_pose_reflex_step(
			&pose, &reference, delta_samples[step_index],
			1, 0.065f, -1));
	}
	SILK_TEST_CHECK(reference.onset == 0.0);
	SILK_TEST_CHECK(reference.value == 0.0);
	SILK_TEST_CHECK(silk_test_body_pose_reflex_check_geometry(
		&pose, scene, &reference));

	/* Cross the onset gate with a rising load and variable display dt. */
	for (step_index = 0u; step_index < 24u; ++step_index)
	{
		const float amount = (float)(step_index + 1u) / 24.0f;
		const float tension = 0.07f + 0.77f * amount;
		SILK_TEST_CHECK(silk_test_body_pose_reflex_step(
			&pose, &reference,
			delta_samples[step_index % 4u],
			1, tension, -1));
	}
	SILK_TEST_CHECK(reference.onset > 0.055);
	SILK_TEST_CHECK(reference.value > 0.0);
	SILK_TEST_CHECK(silk_test_body_pose_reflex_check_geometry(
		&pose, scene, &reference));

	/* Falling tension and a live side switch exercise load-rate and ownership. */
	for (step_index = 0u; step_index < 12u; ++step_index)
	{
		const float tension = 0.82f - 0.03f * (float)(step_index + 1u);
		SILK_TEST_CHECK(silk_test_body_pose_reflex_step(
			&pose, &reference,
			delta_samples[(step_index + 1u) % 4u],
			1, tension, 1));
	}
	SILK_TEST_CHECK(reference.side == 1);
	SILK_TEST_CHECK(silk_test_body_pose_reflex_check_geometry(
		&pose, scene, &reference));

	/* A stale nonzero tension after release must not keep the reflex loaded. */
	for (step_index = 0u; step_index < 80u; ++step_index)
	{
		SILK_TEST_CHECK(silk_test_body_pose_reflex_step(
			&pose, &reference,
			delta_samples[step_index % 4u],
			0, 0.9f, -1));
	}
	SILK_TEST_CHECK(reference.onset == 0.0);
	SILK_TEST_CHECK(silk_test_body_pose_reflex_check_geometry(
		&pose, scene, &reference));

	/* Re-grab on the opposite side, then switch sides while still held. */
	for (step_index = 0u; step_index < 20u; ++step_index)
	{
		const float tension = 0.075f +
			0.675f * (float)(step_index + 1u) / 20.0f;
		SILK_TEST_CHECK(silk_test_body_pose_reflex_step(
			&pose, &reference,
			delta_samples[step_index % 4u],
			1, tension, 1));
	}
	SILK_TEST_CHECK(silk_test_body_pose_reflex_check_geometry(
		&pose, scene, &reference));

	for (step_index = 0u; step_index < 12u; ++step_index)
	{
		SILK_TEST_CHECK(silk_test_body_pose_reflex_step(
			&pose, &reference,
			delta_samples[(step_index + 2u) % 4u],
			1, 0.68f, -1));
	}
	SILK_TEST_CHECK(reference.side == -1);
	SILK_TEST_CHECK(silk_test_body_pose_reflex_check_geometry(
		&pose, scene, &reference));

	/* Verify critically-damped release, following decay and zero settling. */
	for (step_index = 0u; step_index < 180u; ++step_index)
	{
		SILK_TEST_CHECK(silk_test_body_pose_reflex_step(
			&pose, &reference,
			delta_samples[step_index % 4u],
			0, 0.91f, 1));
	}
	SILK_TEST_CHECK(reference.value == 0.0);
	SILK_TEST_CHECK(reference.following == 0.0);
	SILK_TEST_CHECK(reference.balance == 0.0);
	SILK_TEST_CHECK(silk_test_body_pose_reflex_check_geometry(
		&pose, scene, &reference));

	silk_body_pose_destroy(&pose);
	return 1;
}


static int silk_test_body_animation_clock_integration(SilkSceneGeometry *scene)
{
	static const double display_delta_samples[] = {
		1.0 / 120.0,
		1.0 / 60.0,
		1.0 / 30.0,
		0.080,
		1.0 / 90.0,
		1.0 / 45.0
	};
	const double fixed_delta_seconds = 1.0 / 90.0;
	const unsigned int frame_count = 240u;
	SilkBodyPose pose = {0};
	SilkTestBodyReflexReference reflex_reference = {0};
	SilkBodySwing actual_swing = {0};
	SilkBodySwing expected_swing = {0};
	double accumulator_seconds = 0.0;
	double display_clock_seconds = 0.0;
	unsigned int zero_step_frames = 0u;
	unsigned int multi_step_frames = 0u;
	unsigned int total_fixed_steps = 0u;
	unsigned int frame_index;

	SILK_TEST_CHECK(scene != NULL && scene->initialized == 1);
	reflex_reference.side = 1;
	SILK_TEST_CHECK(silk_body_pose_initialize(&pose, scene));

	/*
	 * Mirror the main-loop clock domains: visual elapsed time receives the
	 * uncapped display delta; reflex and the fixed-step accumulator receive
	 * the 55 ms-clamped delta. Reflex/pose advances once per display frame,
	 * while pull-swing advances zero, one or several times at 1/90 s.
	 */
	for (frame_index = 0u; frame_index < frame_count; ++frame_index)
	{
		const double raw_delta_seconds =
			display_delta_samples[
				(size_t)frame_index %
				(sizeof(display_delta_samples) / sizeof(display_delta_samples[0]))];
		const double simulation_delta_seconds =
			raw_delta_seconds > 0.055 ? 0.055 : raw_delta_seconds;
		const double phase = (double)frame_index;
		const int held =
			frame_index < 30u ||
			(frame_index >= 48u && frame_index < 96u) ||
			(frame_index >= 120u && frame_index < 144u);
		const int active_side = frame_index < 48u ? -1 : 1;
		const float tension = (float)(
			0.12 + 0.78 * (0.5 + 0.5 * sin(phase * 0.037)));
		const SilkVec3 target_body_local = {
			(float)(0.42 * sin(phase * 0.071) - 0.04),
			(float)(0.24 * cos(phase * 0.053) + 0.025),
			(float)(0.60 * sin(phase * 0.11))
		};
		const SilkVec3 fixed_target = held ?
			target_body_local : (SilkVec3){0.0f, 0.0f, 0.0f};
		const float fixed_tension = held ? tension : 0.0f;
		unsigned int fixed_steps_this_frame = 0u;
		SilkBodyTransform actual_transform;
		double actual_balance;
		double expected_rotation;
		double expected_translation;

		display_clock_seconds += raw_delta_seconds;

		SILK_TEST_CHECK(silk_test_body_pose_reflex_step(
			&pose,
			&reflex_reference,
			simulation_delta_seconds,
			held,
			held ? tension : 0.0f,
			active_side));
		SILK_TEST_CHECK(silk_test_body_pose_reflex_check_geometry(
			&pose, scene, &reflex_reference));

		accumulator_seconds += simulation_delta_seconds;
		while (accumulator_seconds >= fixed_delta_seconds)
		{
			const double sway_x = held ?
				(double)fixed_target.x * 0.065 : 0.0;
			const double sway_y = held ?
				(double)fixed_target.y * 0.05 : 0.0;

			expected_swing.tension = held ?
				(double)fixed_tension :
				expected_swing.tension * exp(-fixed_delta_seconds * 9.0);
			expected_swing.velocity_x +=
				((sway_x - expected_swing.offset_x) * 62.0 -
					6.0 * expected_swing.velocity_x) * fixed_delta_seconds;
			expected_swing.velocity_y +=
				((sway_y - expected_swing.offset_y) * 62.0 -
					6.0 * expected_swing.velocity_y) * fixed_delta_seconds;
			expected_swing.offset_x +=
				expected_swing.velocity_x * fixed_delta_seconds;
			expected_swing.offset_y +=
				expected_swing.velocity_y * fixed_delta_seconds;

			SILK_TEST_CHECK(silk_body_swing_step(
				&actual_swing,
				fixed_delta_seconds,
				held,
				fixed_target,
				fixed_tension));
			SILK_TEST_CHECK(fabs(
				actual_swing.offset_x - expected_swing.offset_x) <= 1.0e-13);
			SILK_TEST_CHECK(fabs(
				actual_swing.offset_y - expected_swing.offset_y) <= 1.0e-13);
			SILK_TEST_CHECK(fabs(
				actual_swing.velocity_x - expected_swing.velocity_x) <= 1.0e-13);
			SILK_TEST_CHECK(fabs(
				actual_swing.velocity_y - expected_swing.velocity_y) <= 1.0e-13);
			SILK_TEST_CHECK(fabs(
				actual_swing.tension - expected_swing.tension) <= 1.0e-13);

			accumulator_seconds -= fixed_delta_seconds;
			++fixed_steps_this_frame;
			++total_fixed_steps;
		}

		if (fixed_steps_this_frame == 0u)
			++zero_step_frames;
		else if (fixed_steps_this_frame > 1u)
			++multi_step_frames;

		SILK_TEST_CHECK(silk_body_pose_get_reflex_balance(
			&pose, &actual_balance));
		SILK_TEST_CHECK(fabs(
			actual_balance - reflex_reference.balance) <= 2.0e-12);
		SILK_TEST_CHECK(silk_body_pose_evaluate_body_transform(
			actual_swing.offset_x,
			actual_balance,
			display_clock_seconds,
			&actual_transform));

		expected_rotation =
			-expected_swing.offset_x * 0.54 +
			reflex_reference.balance * 0.018;
		if (expected_rotation < -0.045)
			expected_rotation = -0.045;
		else if (expected_rotation > 0.045)
			expected_rotation = 0.045;
		expected_rotation +=
			sin(display_clock_seconds * 0.77) * 0.0022;
		expected_translation = sin(expected_rotation) * 0.22;

		SILK_TEST_CHECK(silk_test_near(
			actual_transform.rotation_z_radians,
			(float)expected_rotation,
			1.0e-7f));
		SILK_TEST_CHECK(silk_test_near(
			actual_transform.translation_x,
			(float)expected_translation,
			1.0e-7f));

		if (frame_index == 0u)
			SILK_TEST_CHECK(fixed_steps_this_frame == 0u);
	}

	SILK_TEST_CHECK(zero_step_frames > 0u);
	SILK_TEST_CHECK(multi_step_frames > 0u);
	SILK_TEST_CHECK(total_fixed_steps > 0u);
	SILK_TEST_CHECK(reflex_reference.value == 0.0);
	SILK_TEST_CHECK(reflex_reference.following == 0.0);
	SILK_TEST_CHECK(reflex_reference.balance == 0.0);
	SILK_TEST_CHECK(silk_test_body_pose_reflex_check_geometry(
		&pose, scene, &reflex_reference));

	silk_body_pose_destroy(&pose);
	return 1;
}

static int silk_test_scene_geometry_owner(void)
{
	SilkSceneGeometry scene = {0};
	SilkSceneGeometry malformed;
	SilkSceneGeometry occupied = {0};
	const SilkVec3 *rest_positions;

	SILK_TEST_CHECK(!silk_scene_validate_geometry(&scene));
	SILK_TEST_CHECK(silk_scene_build_geometry(&scene));
	SILK_TEST_CHECK(scene.initialized == 1);
	SILK_TEST_CHECK(silk_scene_validate_geometry(&scene));
	SILK_TEST_CHECK(scene.profiles.initialized == 1);
	SILK_TEST_CHECK(scene.arch_offsets.initialized == 1);
	SILK_TEST_CHECK(scene.tights_course_map.initialized == 1);

	SILK_TEST_CHECK(scene.torso.initialized == 1);
	SILK_TEST_CHECK(scene.torso.yoke.vertex_count ==
		(size_t)SILK_GEOMETRY_TORSO_YOKE_VERTEX_COUNT);
	SILK_TEST_CHECK(scene.torso.abdomen.vertex_count ==
		(size_t)SILK_GEOMETRY_ABDOMEN_VERTEX_COUNT);
	SILK_TEST_CHECK(scene.torso.height_above_band_count ==
		(size_t)SILK_GEOMETRY_ABDOMEN_VERTEX_COUNT);
	SILK_TEST_CHECK(scene.leg_skin[0].side == -1);
	SILK_TEST_CHECK(scene.leg_skin[1].side == 1);
	SILK_TEST_CHECK(scene.stockings[0].side == -1);
	SILK_TEST_CHECK(scene.stockings[1].side == 1);
	SILK_TEST_CHECK(scene.rise_stitches.joined_stitch_count > 0u);
	SILK_TEST_CHECK(scene.pelvic_saddle.side == 0);
	SILK_TEST_CHECK(scene.briefs.side == 0);
	SILK_TEST_CHECK(scene.skirt_rest_geometry.simulation_node_count ==
		(size_t)SILK_SKIRT_SIMULATION_NODE_COUNT);
	SILK_TEST_CHECK(scene.skirt_simulation.edge_count ==
		(size_t)SILK_SKIRT_SIMULATION_EDGE_COUNT);
	SILK_TEST_CHECK(scene.skirt_simulation.rest_geometry ==
		&scene.skirt_rest_geometry);
	SILK_TEST_CHECK(silk_test_stocking_leg_patch(&scene));
	SILK_TEST_CHECK(silk_test_stocking_rise_patch(&scene));
	SILK_TEST_CHECK(silk_test_stocking_cpu_reference_step(&scene));
	SILK_TEST_CHECK(silk_scene_validate_geometry(&scene));
	SILK_TEST_CHECK(silk_test_stocking_release_patch_replacement(&scene));
	SILK_TEST_CHECK(silk_scene_validate_geometry(&scene));
	SILK_TEST_CHECK(silk_test_stocking_cpu_collision_regressions(&scene));
	SILK_TEST_CHECK(silk_scene_validate_geometry(&scene));
	SILK_TEST_CHECK(silk_test_body_pose(&scene));
	SILK_TEST_CHECK(silk_test_body_pose_reflex_reference(&scene));
	SILK_TEST_CHECK(silk_test_body_animation_clock_integration(&scene));

	/*
	 * The waistband's row zero is the skirt's complete waist cut edge.
	 * Compare every vertex and every segment, not merely the endpoints.
	 */
	{
		const SilkSkirtRestGeometry *skirt = &scene.skirt_rest_geometry;
		const size_t stride = (size_t)SILK_SKIRT_RENDER_STRIDE;
		const size_t skirt_top = (size_t)SILK_SKIRT_RENDER_ROWS * stride;
		size_t column;

		for (column = 0u;
			column <= (size_t)SILK_SKIRT_RENDER_COLUMNS;
			++column)
		{
			const SilkVec3 skirt_point =
				skirt->render_mesh.positions[skirt_top + column];
			const SilkVec3 waistband_point =
				skirt->waistband_mesh.positions[column];
			float support_radius;
			const double radial = hypot(
				(double)skirt_point.x,
				(double)skirt_point.z - scene.skirt_hull.center_z);

			SILK_TEST_CHECK(
				waistband_point.x == skirt_point.x &&
				waistband_point.y == skirt_point.y &&
				waistband_point.z == skirt_point.z);
			SILK_TEST_CHECK(silk_skirt_sample_collision_hull(
				&scene.skirt_hull,
				skirt_point.x,
				skirt_point.y,
				skirt_point.z,
				0,
				&support_radius));
			SILK_TEST_CHECK(
				radial + 1.0e-5 >=
				(double)support_radius +
				(double)SILK_SKIRT_SEAM_THICKNESS - 0.001);

			if (column < (size_t)SILK_SKIRT_RENDER_COLUMNS)
			{
				const SilkVec3 skirt_next =
					skirt->render_mesh.positions[skirt_top + column + 1u];
				const SilkVec3 waistband_next =
					skirt->waistband_mesh.positions[column + 1u];

				SILK_TEST_CHECK(
					skirt_next.x - skirt_point.x ==
						waistband_next.x - waistband_point.x &&
					skirt_next.y - skirt_point.y ==
						waistband_next.y - waistband_point.y &&
					skirt_next.z - skirt_point.z ==
						waistband_next.z - waistband_point.z);
			}
		}
	}
	SILK_TEST_CHECK(silk_test_measure_skirt_triangle_clearance(&scene));
	SILK_TEST_CHECK(scene.leg_colliders.legs[0].row_count ==
		(size_t)SILK_GEOMETRY_LEG_COLLIDER_ROW_COUNT);
	SILK_TEST_CHECK(scene.leg_colliders.legs[1].row_count ==
		(size_t)SILK_GEOMETRY_LEG_COLLIDER_ROW_COUNT);

	/* Validation must reject broken owner metadata without mutating the owner. */
	malformed = scene;
	--malformed.torso.abdomen.index_count;
	SILK_TEST_CHECK(!silk_scene_validate_geometry(&malformed));
	malformed = scene;
	--malformed.leg_colliders.legs[1].row_count;
	SILK_TEST_CHECK(!silk_scene_validate_geometry(&malformed));
	SILK_TEST_CHECK(scene.leg_colliders.legs[1].row_count ==
		(size_t)SILK_GEOMETRY_LEG_COLLIDER_ROW_COUNT);
	malformed = scene;
	--malformed.skirt_simulation.edge_count;
	SILK_TEST_CHECK(!silk_scene_validate_geometry(&malformed));
	SILK_TEST_CHECK(scene.skirt_simulation.edge_count ==
		(size_t)SILK_SKIRT_SIMULATION_EDGE_COUNT);

	malformed = scene;
	--malformed.skirt_hull.sample_count;
	SILK_TEST_CHECK(!silk_scene_validate_geometry(&malformed));
	malformed = scene;
	SILK_TEST_CHECK(malformed.skirt_simulation.rest_geometry ==
		&scene.skirt_rest_geometry);
	SILK_TEST_CHECK(!silk_scene_validate_geometry(&malformed));

	/*
	 * Material-input validation accepts the builder's unit-or-zero direction
	 * attributes and normalized UV domain, but rejects corrupted data.
	 */
	{
		float saved_uv = scene.stockings[0].uvs[0];
		scene.stockings[0].uvs[0] = -0.01f;
		malformed = scene;
		{
			int validation_result = silk_scene_validate_geometry(&malformed);
			scene.stockings[0].uvs[0] = saved_uv;
			SILK_TEST_CHECK(!validation_result);
		}
	}
	{
		SilkVec3 saved_wale = scene.stockings[0].rest_wale[0];
		scene.stockings[0].rest_wale[0].x = 2.0f;
		malformed = scene;
		{
			int validation_result = silk_scene_validate_geometry(&malformed);
			scene.stockings[0].rest_wale[0] = saved_wale;
			SILK_TEST_CHECK(!validation_result);
		}
	}
	{
		SilkVec3 saved_normal = scene.stockings[0].rest_normals[0];
		scene.stockings[0].rest_normals[0].x = 0.5f;
		scene.stockings[0].rest_normals[0].y = 0.0f;
		scene.stockings[0].rest_normals[0].z = 0.0f;
		malformed = scene;
		{
			int validation_result = silk_scene_validate_geometry(&malformed);
			scene.stockings[0].rest_normals[0] = saved_normal;
			SILK_TEST_CHECK(!validation_result);
		}
	}
	{
		float saved_stretch = scene.stockings[0].stretch[0];
		scene.stockings[0].stretch[0] = -0.01f;
		malformed = scene;
		{
			int validation_result = silk_scene_validate_geometry(&malformed);
			scene.stockings[0].stretch[0] = saved_stretch;
			SILK_TEST_CHECK(!validation_result);
		}
	}

	/* A non-empty destination must be rejected without being overwritten. */
	occupied.initialized = 1;
	SILK_TEST_CHECK(!silk_scene_build_geometry(&occupied));
	SILK_TEST_CHECK(occupied.initialized == 1);
	SILK_TEST_CHECK(occupied.profiles.initialized == 0);

	rest_positions = scene.skirt_rest_geometry.simulation_rest_positions;
	SILK_TEST_CHECK(rest_positions != NULL);
	SILK_TEST_CHECK(scene.skirt_simulation.rest_geometry->simulation_rest_positions ==
		rest_positions);

	silk_scene_destroy_geometry(&scene);
	SILK_TEST_CHECK(scene.initialized == 0);
	SILK_TEST_CHECK(!silk_scene_validate_geometry(&scene));
	silk_scene_destroy_geometry(&scene);
	silk_scene_destroy_geometry(NULL);
	return 1;
}

#define SILK_TEST_TRAJECTORY_CAPACITY 128u

typedef struct SilkTestTrajectoryDigest
{
	uint64_t stocking;
	uint64_t patch;
	uint64_t body_swing;
	uint64_t contact;
	uint64_t skirt_solver;
	uint64_t skirt_render;
} SilkTestTrajectoryDigest;

typedef struct SilkTestTrajectoryTrace
{
	SilkTestTrajectoryDigest steps[SILK_TEST_TRAJECTORY_CAPACITY];
	size_t count;
} SilkTestTrajectoryTrace;

static uint64_t silk_test_hash_bytes(
	uint64_t hash,
	const void *data,
	size_t byte_count)
{
	const unsigned char *bytes = (const unsigned char *)data;
	size_t index;

	for (index = 0u; index < byte_count; ++index)
	{
		hash ^= (uint64_t)bytes[index];
		hash *= UINT64_C(1099511628211);
	}
	return hash;
}

static uint64_t silk_test_hash_vec3(uint64_t hash, SilkVec3 value)
{
	hash = silk_test_hash_bytes(hash, &value.x, sizeof(value.x));
	hash = silk_test_hash_bytes(hash, &value.y, sizeof(value.y));
	hash = silk_test_hash_bytes(hash, &value.z, sizeof(value.z));
	return hash;
}

static uint64_t silk_test_hash_stocking_mesh(
	uint64_t hash,
	const SilkStockingMesh *mesh)
{
	size_t vertex_index;

	hash = silk_test_hash_bytes(hash, &mesh->vertex_count, sizeof(mesh->vertex_count));
	for (vertex_index = 0u; vertex_index < mesh->vertex_count; ++vertex_index)
	{
		hash = silk_test_hash_vec3(hash, mesh->positions[vertex_index]);
		hash = silk_test_hash_vec3(hash, mesh->normals[vertex_index]);
		hash = silk_test_hash_bytes(
			hash, &mesh->stretch[vertex_index], sizeof(mesh->stretch[vertex_index]));
	}
	hash = silk_test_hash_vec3(hash, mesh->bounds_center);
	hash = silk_test_hash_bytes(hash, &mesh->bounds_radius, sizeof(mesh->bounds_radius));
	return hash;
}

static uint64_t silk_test_hash_patch_and_drag(
	uint64_t hash,
	const SilkStockingPatch *patch,
	const SilkStockingDrag *drag)
{
	size_t node_index;

	hash = silk_test_hash_bytes(hash, &patch->initialized, sizeof(patch->initialized));
	hash = silk_test_hash_bytes(hash, &patch->side, sizeof(patch->side));
	hash = silk_test_hash_bytes(hash, &patch->node_count, sizeof(patch->node_count));
	hash = silk_test_hash_bytes(hash, &patch->neighbor_count, sizeof(patch->neighbor_count));
	hash = silk_test_hash_bytes(hash, &patch->contact_face_count, sizeof(patch->contact_face_count));
	hash = silk_test_hash_bytes(
		hash, &patch->anchor_position_offset, sizeof(patch->anchor_position_offset));
	for (node_index = 0u; node_index < patch->node_count; ++node_index)
	{
		const SilkStockingPatchNode *node = &patch->nodes[node_index];

		hash = silk_test_hash_bytes(hash, &node->vertex_index, sizeof(node->vertex_index));
		hash = silk_test_hash_bytes(hash, &node->row, sizeof(node->row));
		hash = silk_test_hash_bytes(hash, &node->neighbor_offset, sizeof(node->neighbor_offset));
		hash = silk_test_hash_bytes(hash, &node->neighbor_count, sizeof(node->neighbor_count));
		hash = silk_test_hash_bytes(hash, &node->weight, sizeof(node->weight));
		hash = silk_test_hash_bytes(hash, &node->load_weight, sizeof(node->load_weight));
		hash = silk_test_hash_vec3(hash, node->rest_normal);
		hash = silk_test_hash_vec3(hash, node->displacement);
		hash = silk_test_hash_vec3(hash, node->velocity);
		hash = silk_test_hash_vec3(hash, node->previous_position);
	}
	hash = silk_test_hash_bytes(
		hash, patch->neighbors,
		patch->neighbor_count * sizeof(*patch->neighbors));
	hash = silk_test_hash_bytes(
		hash, patch->contact_face_position_offsets,
		patch->contact_face_count * sizeof(*patch->contact_face_position_offsets));

	hash = silk_test_hash_vec3(hash, drag->world_anchor);
	hash = silk_test_hash_vec3(hash, drag->plane_normal_world);
	hash = silk_test_hash_vec3(hash, drag->raw_delta_world);
	hash = silk_test_hash_vec3(hash, drag->bounded_delta_world);
	hash = silk_test_hash_vec3(hash, drag->target_body_local);
	hash = silk_test_hash_bytes(hash, &drag->raw_delta_length, sizeof(drag->raw_delta_length));
	hash = silk_test_hash_bytes(hash, &drag->raw_tension, sizeof(drag->raw_tension));
	hash = silk_test_hash_bytes(hash, &drag->tension, sizeof(drag->tension));
	hash = silk_test_hash_bytes(hash, &drag->depth_offset, sizeof(drag->depth_offset));
	hash = silk_test_hash_vec3(hash, drag->anchor_rest_position);
	hash = silk_test_hash_bytes(hash, &drag->age_seconds, sizeof(drag->age_seconds));
	hash = silk_test_hash_bytes(hash, &drag->solver_initialized, sizeof(drag->solver_initialized));
	hash = silk_test_hash_bytes(hash, &drag->initialized, sizeof(drag->initialized));
	hash = silk_test_hash_bytes(hash, &drag->held, sizeof(drag->held));
	return hash;
}

static uint64_t silk_test_hash_geometry_mesh(
	uint64_t hash,
	const SilkGeometryMesh *mesh)
{
	size_t vertex_index;

	hash = silk_test_hash_bytes(hash, &mesh->vertex_count, sizeof(mesh->vertex_count));
	for (vertex_index = 0u; vertex_index < mesh->vertex_count; ++vertex_index)
	{
		hash = silk_test_hash_vec3(hash, mesh->positions[vertex_index]);
		hash = silk_test_hash_vec3(hash, mesh->normals[vertex_index]);
	}
	hash = silk_test_hash_vec3(hash, mesh->bounds_center);
	hash = silk_test_hash_bytes(hash, &mesh->bounds_radius, sizeof(mesh->bounds_radius));
	return hash;
}

static int silk_test_capture_trajectory(
	const SilkSceneGeometry *scene,
	const SilkStockingPatch *patch,
	const SilkStockingDrag *drag,
	const SilkBodySwing *body_swing,
	SilkTestTrajectoryTrace *trace)
{
	SilkTestTrajectoryDigest digest;
	uint64_t hash;
	size_t chart_index;

	if (scene == NULL || patch == NULL || drag == NULL ||
		body_swing == NULL || trace == NULL ||
		trace->count >= (size_t)SILK_TEST_TRAJECTORY_CAPACITY)
		return 0;

	hash = UINT64_C(14695981039346656037);
	for (chart_index = 0u; chart_index < 2u; ++chart_index)
		hash = silk_test_hash_stocking_mesh(hash, &scene->stockings[chart_index]);
	digest.stocking = hash;

	digest.patch = silk_test_hash_patch_and_drag(
		UINT64_C(14695981039346656037), patch, drag);

	hash = UINT64_C(14695981039346656037);
	hash = silk_test_hash_bytes(hash, &body_swing->offset_x, sizeof(body_swing->offset_x));
	hash = silk_test_hash_bytes(hash, &body_swing->offset_y, sizeof(body_swing->offset_y));
	hash = silk_test_hash_bytes(hash, &body_swing->velocity_x, sizeof(body_swing->velocity_x));
	hash = silk_test_hash_bytes(hash, &body_swing->velocity_y, sizeof(body_swing->velocity_y));
	hash = silk_test_hash_bytes(hash, &body_swing->tension, sizeof(body_swing->tension));
	digest.body_swing = hash;

	hash = UINT64_C(14695981039346656037);
	hash = silk_test_hash_bytes(
		hash, &scene->skirt_hull.sample_count, sizeof(scene->skirt_hull.sample_count));
	hash = silk_test_hash_bytes(
		hash, scene->skirt_hull.contact,
		scene->skirt_hull.sample_count * sizeof(*scene->skirt_hull.contact));
	hash = silk_test_hash_bytes(
		hash, scene->skirt_hull.row_max_radius,
		((size_t)SILK_SKIRT_HULL_ROWS + 1u) *
			sizeof(*scene->skirt_hull.row_max_radius));
	digest.contact = hash;

	hash = UINT64_C(14695981039346656037);
	hash = silk_test_hash_bytes(
		hash, &scene->skirt_simulation.node_count,
		sizeof(scene->skirt_simulation.node_count));
	hash = silk_test_hash_bytes(
		hash, scene->skirt_simulation.positions,
		scene->skirt_simulation.node_count *
			sizeof(*scene->skirt_simulation.positions));
	hash = silk_test_hash_bytes(
		hash, scene->skirt_simulation.previous_positions,
		scene->skirt_simulation.node_count *
			sizeof(*scene->skirt_simulation.previous_positions));
	hash = silk_test_hash_bytes(hash, &scene->skirt_simulation.wind_x,
		sizeof(scene->skirt_simulation.wind_x));
	hash = silk_test_hash_bytes(hash, &scene->skirt_simulation.wind_z,
		sizeof(scene->skirt_simulation.wind_z));
	hash = silk_test_hash_bytes(hash, &scene->skirt_simulation.awake,
		sizeof(scene->skirt_simulation.awake));
	hash = silk_test_hash_bytes(hash, &scene->skirt_simulation.dirty,
		sizeof(scene->skirt_simulation.dirty));
	digest.skirt_solver = hash;

	hash = UINT64_C(14695981039346656037);
	hash = silk_test_hash_geometry_mesh(hash, &scene->skirt_simulation.render_mesh);
	hash = silk_test_hash_geometry_mesh(hash, &scene->skirt_simulation.hem_facing_mesh);
	hash = silk_test_hash_bytes(
		hash, scene->skirt_simulation.edge_shadow_rgba,
		(size_t)SILK_SKIRT_EDGE_SHADOW_PIXEL_COUNT);
	digest.skirt_render = hash;

	trace->steps[trace->count++] = digest;
	return 1;
}

static int silk_test_run_pull_trajectory(SilkTestTrajectoryTrace *trace)
{
	SilkSceneGeometry scene = {0};
	SilkStockingPatch leg_patch = {0};
	SilkStockingRisePatch rise_patch = {0};
	SilkStockingDrag drag = {0};
	SilkBodySwing body_swing = {0};
	SilkRendererPick pick = {0};
	const double fixed_step_seconds = SILK_SKIRT_FIXED_STEP_SECONDS;
	const float fixed_step = (float)fixed_step_seconds;
	double wind_time = 0.0;
	size_t step_index;
	int succeeded = 0;

	if (trace == NULL)
		return 0;
	memset(trace, 0, sizeof(*trace));

	if (!silk_scene_build_geometry(&scene) ||
		!silk_test_prepare_stocking_pick(&scene.stockings[0], 80u, 127u, &pick) ||
		!silk_stocking_build_leg_patch(
			&scene.profiles, &scene.stockings[0], &pick, &leg_patch) ||
		!silk_stocking_begin_drag(
			&pick, (SilkVec3){0.0f, 0.0f, 1.0f}, &drag))
		goto cleanup;

	/* One display frame per fixed step; drag input is a deterministic ramp. */
	for (step_index = 0u; step_index < 12u; ++step_index)
	{
		const float amount = (float)(step_index + 1u) / 12.0f;
		SilkSkirtStockingPull pull;

		drag.target_body_local = (SilkVec3){
			0.055f * amount, 0.035f * amount, -0.018f * amount};
		drag.tension = 0.5f * amount;

		if (!silk_skirt_clear_collision_contact(&scene.skirt_hull) ||
			!silk_body_swing_step(
				&body_swing, fixed_step_seconds, drag.held,
				drag.target_body_local, drag.tension))
			goto cleanup;

		pull.held = drag.held;
		pull.origin = pick.position;
		pull.target = drag.target_body_local;
		if (!silk_stocking_step_cpu_reference(
				&leg_patch, NULL, &drag, scene.stockings,
				&scene.leg_colliders, &scene.skirt_hull, fixed_step) ||
			!silk_skirt_step_cpu_reference(
				&scene.skirt_simulation, &scene.skirt_hull,
				&pull, wind_time, 1.0f))
			goto cleanup;

		if (scene.skirt_simulation.dirty &&
			!silk_skirt_flush_render_mesh(
				&scene.skirt_simulation, &scene.skirt_hull))
			goto cleanup;
		if (drag.initialized == 1 &&
			!silk_stocking_update_derived_data(
				&leg_patch, NULL, &drag, scene.stockings, &scene.rise_stitches))
			goto cleanup;
		if (!silk_test_capture_trajectory(
				&scene, &leg_patch, &drag, &body_swing, trace))
			goto cleanup;
		wind_time += fixed_step_seconds;
	}

	if (!silk_stocking_end_drag(&drag))
		goto cleanup;

	/* The release-settling patch remains a non-NULL skirt wake input until park. */
	for (step_index = 0u; drag.initialized == 1 && step_index < 120u; ++step_index)
	{
		SilkSkirtStockingPull pull;

		if (!silk_skirt_clear_collision_contact(&scene.skirt_hull) ||
			!silk_body_swing_step(
				&body_swing, fixed_step_seconds, drag.held,
				drag.target_body_local, drag.held ? drag.tension : 0.0f))
			goto cleanup;

		pull.held = drag.held;
		pull.origin = pick.position;
		pull.target = drag.target_body_local;
		if (!silk_stocking_step_cpu_reference(
				&leg_patch, NULL, &drag, scene.stockings,
				&scene.leg_colliders, &scene.skirt_hull, fixed_step) ||
			!silk_skirt_step_cpu_reference(
				&scene.skirt_simulation, &scene.skirt_hull,
				&pull, wind_time, 1.0f))
			goto cleanup;

		if (scene.skirt_simulation.dirty &&
			!silk_skirt_flush_render_mesh(
				&scene.skirt_simulation, &scene.skirt_hull))
			goto cleanup;
		if (drag.initialized == 1 &&
			!silk_stocking_update_derived_data(
				&leg_patch, NULL, &drag, scene.stockings, &scene.rise_stitches))
			goto cleanup;
		if (!silk_test_capture_trajectory(
				&scene, &leg_patch, &drag, &body_swing, trace))
			goto cleanup;
		wind_time += fixed_step_seconds;
	}

	if (drag.initialized != 0 || leg_patch.initialized != 0)
		goto cleanup;

	/* Continue the skirt's own wake/recovery after the stocking patch parks. */
	for (step_index = 0u; step_index < 12u; ++step_index)
	{
		if (!silk_skirt_clear_collision_contact(&scene.skirt_hull) ||
			!silk_body_swing_step(
				&body_swing, fixed_step_seconds, 0,
				(SilkVec3){0.0f, 0.0f, 0.0f}, 0.0f) ||
			!silk_skirt_step_cpu_reference(
				&scene.skirt_simulation, &scene.skirt_hull,
				NULL, wind_time, 1.0f))
			goto cleanup;

		if (scene.skirt_simulation.dirty &&
			!silk_skirt_flush_render_mesh(
				&scene.skirt_simulation, &scene.skirt_hull))
			goto cleanup;
		if (!silk_test_capture_trajectory(
				&scene, &leg_patch, &drag, &body_swing, trace))
			goto cleanup;
		wind_time += fixed_step_seconds;
	}

	succeeded = trace->count != 0u;

cleanup:
	silk_stocking_destroy_patch(&leg_patch);
	silk_stocking_destroy_rise_patch(&rise_patch);
	silk_scene_destroy_geometry(&scene);
	return succeeded;
}

static int silk_test_serial_parallel_pull_trajectory(void)
{
	SilkTestTrajectoryTrace serial_trace = {0};
	SilkTestTrajectoryTrace parallel_trace = {0};
	size_t step_index;

	/* The first run exercises the job API's caller-thread serial fallback. */
	silk_jobs_shutdown();
	if (!silk_test_run_pull_trajectory(&serial_trace))
	{
		fprintf(stderr, "FAIL serial stocking/skirt trajectory setup or step.\n");
		return 0;
	}

	if (!silk_jobs_init(2u))
	{
		fprintf(stderr, "FAIL unable to initialize workers for trajectory comparison.\n");
		return 0;
	}
	if (!silk_test_run_pull_trajectory(&parallel_trace))
	{
		fprintf(stderr, "FAIL parallel stocking/skirt trajectory setup or step.\n");
		return 0;
	}

	SILK_TEST_CHECK(serial_trace.count == parallel_trace.count);
	for (step_index = 0u; step_index < serial_trace.count; ++step_index)
	{
		const SilkTestTrajectoryDigest *serial = &serial_trace.steps[step_index];
		const SilkTestTrajectoryDigest *parallel = &parallel_trace.steps[step_index];

		if (serial->stocking != parallel->stocking)
		{
			fprintf(stderr, "FAIL trajectory stocking state differs at fixed step %zu.\n", step_index);
			return 0;
		}
		SILK_TEST_CHECK(serial->stocking == parallel->stocking);
		if (serial->patch != parallel->patch)
		{
			fprintf(stderr, "FAIL trajectory patch/drag state differs at fixed step %zu.\n", step_index);
			return 0;
		}
		SILK_TEST_CHECK(serial->patch == parallel->patch);
		if (serial->body_swing != parallel->body_swing)
		{
			fprintf(stderr, "FAIL trajectory body-swing state differs at fixed step %zu.\n", step_index);
			return 0;
		}
		SILK_TEST_CHECK(serial->body_swing == parallel->body_swing);
		if (serial->contact != parallel->contact)
		{
			fprintf(stderr, "FAIL trajectory contact field differs at fixed step %zu.\n", step_index);
			return 0;
		}
		SILK_TEST_CHECK(serial->contact == parallel->contact);
		if (serial->skirt_solver != parallel->skirt_solver)
		{
			fprintf(stderr, "FAIL trajectory skirt solver differs at fixed step %zu.\n", step_index);
			return 0;
		}
		SILK_TEST_CHECK(serial->skirt_solver == parallel->skirt_solver);
		if (serial->skirt_render != parallel->skirt_render)
		{
			fprintf(stderr, "FAIL trajectory skirt render state differs at fixed step %zu.\n", step_index);
			return 0;
		}
		SILK_TEST_CHECK(serial->skirt_render == parallel->skirt_render);
	}

	printf("serial/parallel stocking-to-skirt trajectory matched: %zu fixed steps\n",
		serial_trace.count);
	return 1;
}

int main(void)
{
	/*
	 * Every registered check below protects an active project contract.
	 * Keep these regressions enabled after successful runs; retire a check
	 * only when its behavior is removed or replacement coverage is added.
	 */
	if (!silk_jobs_init(2u))
		fprintf(stderr, "CPU job pool unavailable; scene build will use serial fallback.\n");

	if (!silk_test_math_scalar_primitives() ||
		!silk_test_math_vector_primitives() ||
		!silk_test_body_transform_math() ||
		!silk_test_body_transform_animation() ||
		!silk_test_body_swing() ||
		!silk_test_body_swing_html_reference() ||
		!silk_test_camera_basis_and_free_rotation() ||
		!silk_test_camera_zoom_anchor() ||
		!silk_test_camera_pan_and_orthographic_mvp() ||
		!silk_test_camera_input_trajectory() ||
		!silk_test_pointer_state_transitions() ||
		!silk_test_pointer_state_resize_cancellation() ||
		!silk_test_renderer_pick_nearest_surface() ||
		!silk_test_renderer_pick_region_classification() ||
		!silk_test_renderer_pointer_ray_plane() ||
		!silk_test_stocking_drag_target() ||
		!silk_test_geometry_curve_linear_columns() ||
		!silk_test_geometry_curve_turning_point() ||
		!silk_test_geometry_curve_rejects_invalid_input() ||
		!silk_test_profile_tables() ||
		!silk_test_geometry_profile_driven_surfaces() ||
		!silk_test_geometry_thigh_surface_and_arch_offsets() ||
		!silk_test_geometry_leg_point_pipeline() ||
		!silk_test_geometry_tights_course_mapping() ||
		!silk_test_geometry_tights_support() ||
		!silk_test_geometry_leg_skin_mesh() ||
		!silk_test_geometry_stocking_mesh() ||
		!silk_test_geometry_pelvic_saddle_mesh() ||
		!silk_test_geometry_briefs_surface() ||
		!silk_test_geometry_briefs_mesh() ||
		!silk_test_geometry_rise_stitch_graph() ||
		!silk_test_geometry_leg_colliders() ||
		!silk_test_geometry_torso_geometry() ||
		!silk_test_skirt_collision_hull() ||
		!silk_test_triangle_ray_reference() ||
		!silk_test_scene_geometry_owner() ||
		!silk_test_serial_parallel_pull_trajectory())
	{
		silk_jobs_shutdown();
		return 1;
	}

	printf("math/profile/geometry/skirt tests passed: %u assertions\n", silk_test_assertion_count);
	silk_jobs_shutdown();
	return 0;
}
