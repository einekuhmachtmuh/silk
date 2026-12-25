#include "camera.h"
#include "silk_math.h"

#include <float.h>
#include <math.h>
#include <stddef.h>

#define SILK_CAMERA_TWO_PI 6.283185307179586476925286766559

static int silk_camera_quaternion_normalize(SilkQuaternion value, SilkQuaternion *result)
{
	double length_squared;
	double inverse_length;
	SilkQuaternion normalized;

	if (result == NULL ||
		!silk_math_is_finite_float(value.x) ||
		!silk_math_is_finite_float(value.y) ||
		!silk_math_is_finite_float(value.z) ||
		!silk_math_is_finite_float(value.w))
		return 0;

	length_squared =
		(double)value.x * value.x + (double)value.y * value.y +
		(double)value.z * value.z + (double)value.w * value.w;
	if (!isfinite(length_squared) || length_squared <= 1.0e-24)
		return 0;

	inverse_length = 1.0 / sqrt(length_squared);
	normalized.x = (float)((double)value.x * inverse_length);
	normalized.y = (float)((double)value.y * inverse_length);
	normalized.z = (float)((double)value.z * inverse_length);
	normalized.w = (float)((double)value.w * inverse_length);
	if (!silk_math_is_finite_float(normalized.x) ||
		!silk_math_is_finite_float(normalized.y) ||
		!silk_math_is_finite_float(normalized.z) ||
		!silk_math_is_finite_float(normalized.w))
		return 0;

	*result = normalized;
	return 1;
}

static SilkQuaternion silk_camera_quaternion_multiply(SilkQuaternion a, SilkQuaternion b)
{
	SilkQuaternion result;

	result.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
	result.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
	result.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
	result.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
	return result;
}

static int silk_camera_axis_angle_x(float angle, SilkQuaternion *result)
{
	double half;

	if (result == NULL || !silk_math_is_finite_float(angle))
		return 0;
	half = (double)angle * 0.5;
	*result = (SilkQuaternion){(float)sin(half), 0.0f, 0.0f, (float)cos(half)};
	return silk_math_is_finite_float(result->x) && silk_math_is_finite_float(result->w);
}

static int silk_camera_axis_angle_y(float angle, SilkQuaternion *result)
{
	double half;

	if (result == NULL || !silk_math_is_finite_float(angle))
		return 0;
	half = (double)angle * 0.5;
	*result = (SilkQuaternion){0.0f, (float)sin(half), 0.0f, (float)cos(half)};
	return silk_math_is_finite_float(result->y) && silk_math_is_finite_float(result->w);
}

static SilkVec3 silk_camera_rotate_vector(SilkQuaternion q, SilkVec3 v)
{
	SilkVec3 qv = {q.x, q.y, q.z};
	SilkVec3 cross = silk_math_cross_vec3(qv, v);
	SilkVec3 twice = {2.0f * cross.x, 2.0f * cross.y, 2.0f * cross.z};
	SilkVec3 second = silk_math_cross_vec3(qv, twice);

	return (SilkVec3){
		v.x + q.w * twice.x + second.x,
		v.y + q.w * twice.y + second.y,
		v.z + q.w * twice.z + second.z
	};
}

static int silk_camera_axis_angle_z(float angle, SilkQuaternion *result)
{
	double half;

	if (result == NULL || !silk_math_is_finite_float(angle))
		return 0;
	half = (double)angle * 0.5;
	*result = (SilkQuaternion){0.0f, 0.0f, (float)sin(half), (float)cos(half)};
	return silk_math_is_finite_float(result->z) && silk_math_is_finite_float(result->w);
}

static int silk_camera_valid_zoom_factor(float zoom_factor)
{
	return silk_math_is_finite_float(zoom_factor) && zoom_factor > 0.0f;
}

static int silk_camera_store_zoom_factor(double zoom_factor, float *result)
{
	if (result == NULL || !isfinite(zoom_factor) ||
		zoom_factor < (double)FLT_TRUE_MIN || zoom_factor > (double)FLT_MAX)
		return 0;

	*result = (float)zoom_factor;
	return silk_camera_valid_zoom_factor(*result);
}

static double silk_camera_orthographic_height(const SilkCamera *camera)
{
	return (double)camera->overview_height / (double)camera->zoom_factor;
}

static int silk_camera_zoom_result_is_representable(
	const SilkCamera *candidate,
	float viewport_width_pixels,
	float viewport_height_pixels)
{
	float mvp[16];
	double aspect_ratio;

	if (candidate == NULL ||
		!silk_math_is_finite_float(viewport_width_pixels) ||
		!silk_math_is_finite_float(viewport_height_pixels) ||
		viewport_width_pixels <= 0.0f || viewport_height_pixels <= 0.0f)
		return 0;

	aspect_ratio = (double)viewport_width_pixels / (double)viewport_height_pixels;
	if (!isfinite(aspect_ratio) || aspect_ratio < (double)FLT_TRUE_MIN ||
		aspect_ratio > (double)FLT_MAX)
		return 0;

	return silk_camera_build_orthographic_mvp(
		candidate,
		(float)aspect_ratio,
		SILK_CAMERA_RENDER_NEAR_PLANE,
		SILK_CAMERA_RENDER_FAR_PLANE,
		mvp);
}

static int silk_camera_update_basis(SilkCamera *camera)
{
	SilkVec3 right;
	SilkVec3 up;
	SilkVec3 forward;

	if (camera == NULL)
		return 0;

	right = silk_camera_rotate_vector(camera->orientation, (SilkVec3){1.0f, 0.0f, 0.0f});
	up = silk_camera_rotate_vector(camera->orientation, (SilkVec3){0.0f, 1.0f, 0.0f});
	forward = silk_camera_rotate_vector(camera->orientation, (SilkVec3){0.0f, 0.0f, -1.0f});
	if (!silk_math_normalize_vec3(right, &right) ||
		!silk_math_normalize_vec3(up, &up) ||
		!silk_math_normalize_vec3(forward, &forward) ||
		silk_math_dot_vec3(right, right) < 0.999f ||
		silk_math_dot_vec3(up, up) < 0.999f ||
		silk_math_dot_vec3(forward, forward) < 0.999f)
		return 0;

	camera->right = right;
	camera->up = up;
	camera->forward = forward;
	return 1;
}

int silk_camera_initialize(SilkCamera *camera)
{
	SilkCamera initial;

	if (camera == NULL)
		return 0;

	initial.orientation = (SilkQuaternion){0.0f, 0.0f, 0.0f, 1.0f};
	initial.yaw_radians = 0.0f;
	initial.focus = (SilkVec3){0.0f, 2.36f, 0.0f};
	initial.right = (SilkVec3){1.0f, 0.0f, 0.0f};
	initial.up = (SilkVec3){0.0f, 1.0f, 0.0f};
	initial.forward = (SilkVec3){0.0f, 0.0f, -1.0f};
	initial.distance = 7.0f;
	initial.overview_height = 3.96f;
	initial.zoom_factor = 1.0f;
	if (!silk_camera_rotate(&initial, 0.0f, 0.01f))
		return 0;

	*camera = initial;
	return 1;
}

int silk_camera_rotate(SilkCamera *camera, float delta_yaw_radians, float delta_pitch_radians)
{
	SilkCamera candidate;
	SilkQuaternion yaw;
	SilkQuaternion pitch;
	SilkQuaternion intermediate;
	SilkQuaternion orientation;

	if (camera == NULL ||
		!silk_math_is_finite_float(camera->yaw_radians) ||
		!silk_math_is_finite_float(delta_yaw_radians) ||
		!silk_math_is_finite_float(delta_pitch_radians))
		return 0;

	candidate = *camera;
	candidate.yaw_radians = (float)remainder(
		(double)candidate.yaw_radians + (double)delta_yaw_radians,
		SILK_CAMERA_TWO_PI);
	if (!silk_math_is_finite_float(candidate.yaw_radians))
		return 0;
	if (!silk_camera_axis_angle_y(delta_yaw_radians, &yaw) ||
		!silk_camera_axis_angle_x(-delta_pitch_radians, &pitch))
		return 0;

	/* World-up yaw is pre-multiplied; local-right pitch is post-multiplied. */
	intermediate = silk_camera_quaternion_multiply(yaw, candidate.orientation);
	if (!silk_camera_quaternion_normalize(intermediate, &intermediate))
		return 0;
	orientation = silk_camera_quaternion_multiply(intermediate, pitch);
	if (!silk_camera_quaternion_normalize(orientation, &candidate.orientation) ||
		!silk_camera_update_basis(&candidate))
		return 0;

	*camera = candidate;
	return 1;
}

int silk_camera_roll(SilkCamera *camera, float delta_roll_radians)
{
	SilkCamera candidate;
	SilkQuaternion roll;
	SilkQuaternion orientation;

	if (camera == NULL ||
		!silk_math_is_finite_float(delta_roll_radians))
		return 0;
	if (delta_roll_radians == 0.0f)
		return 1;

	candidate = *camera;
	if (!silk_camera_axis_angle_z(delta_roll_radians, &roll))
		return 0;
	orientation = silk_camera_quaternion_multiply(candidate.orientation, roll);
	if (!silk_camera_quaternion_normalize(orientation, &candidate.orientation) ||
		!silk_camera_update_basis(&candidate))
		return 0;

	*camera = candidate;
	return 1;
}

int silk_camera_rotate_by_pointer_delta(
	SilkCamera *camera,
	float delta_x_pixels,
	float delta_y_pixels,
	float viewport_width_pixels)
{
	double orbit_width;
	double delta_yaw_radians;
	double delta_pitch_radians;

	if (camera == NULL ||
		!silk_math_is_finite_float(delta_x_pixels) ||
		!silk_math_is_finite_float(delta_y_pixels) ||
		!silk_math_is_finite_float(viewport_width_pixels) ||
		viewport_width_pixels <= 0.0f)
		return 0;

	orbit_width = (double)viewport_width_pixels * 0.9;
	if (orbit_width < 340.0)
		orbit_width = 340.0;

	delta_yaw_radians =
		-(double)delta_x_pixels * 6.28318530717958647692 / orbit_width;
	delta_pitch_radians = (double)delta_y_pixels * 0.0021;
	if (!isfinite(delta_yaw_radians) || !isfinite(delta_pitch_radians) ||
		fabs(delta_yaw_radians) > FLT_MAX || fabs(delta_pitch_radians) > FLT_MAX)
		return 0;

	return silk_camera_rotate(
		camera, (float)delta_yaw_radians, (float)delta_pitch_radians);
}

int silk_camera_zoom_at(
	SilkCamera *camera,
	float wheel_delta,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels)
{
	SilkCamera candidate;
	double clamped_wheel_delta;
	double next_zoom_factor;
	float next_zoom_factor_float;
	double previous_height;
	double next_height;
	double normalized_x;
	double normalized_y;
	double anchor_x;
	double anchor_y;
	double anchor_z;
	double focus_x;
	double focus_y;
	double focus_z;

	if (camera == NULL ||
		!silk_math_is_finite_float(wheel_delta) ||
		!silk_math_is_finite_float(pointer_x_pixels) ||
		!silk_math_is_finite_float(pointer_y_pixels) ||
		!silk_math_is_finite_float(viewport_width_pixels) ||
		!silk_math_is_finite_float(viewport_height_pixels) ||
		viewport_width_pixels <= 0.0f ||
		viewport_height_pixels <= 0.0f)
		return 0;

	if (wheel_delta == 0.0f)
		return 1;

	candidate = *camera;
	if (!silk_math_is_finite_float(candidate.overview_height) ||
		!silk_math_is_finite_float(candidate.zoom_factor) ||
		candidate.overview_height <= 0.0f ||
		!silk_camera_valid_zoom_factor(candidate.zoom_factor) ||
		!silk_math_is_finite_float(candidate.focus.x) ||
		!silk_math_is_finite_float(candidate.focus.y) ||
		!silk_math_is_finite_float(candidate.focus.z) ||
		!silk_camera_update_basis(&candidate))
		return 0;

	clamped_wheel_delta = fmax(-500.0, fmin(500.0, (double)wheel_delta));
	next_zoom_factor = (double)candidate.zoom_factor * exp(clamped_wheel_delta * 0.0019);
	if (!silk_camera_store_zoom_factor(next_zoom_factor, &next_zoom_factor_float))
		return 0;

	previous_height = silk_camera_orthographic_height(&candidate);
	next_height = (double)candidate.overview_height / next_zoom_factor;
	normalized_x =
		((double)pointer_x_pixels - (double)viewport_width_pixels * 0.5) /
		(double)viewport_height_pixels;
	normalized_y =
		((double)viewport_height_pixels * 0.5 - (double)pointer_y_pixels) /
		(double)viewport_height_pixels;

	anchor_x = (double)candidate.focus.x +
		(double)candidate.right.x * normalized_x * previous_height +
		(double)candidate.up.x * normalized_y * previous_height;
	anchor_y = (double)candidate.focus.y +
		(double)candidate.right.y * normalized_x * previous_height +
		(double)candidate.up.y * normalized_y * previous_height;
	anchor_z = (double)candidate.focus.z +
		(double)candidate.right.z * normalized_x * previous_height +
		(double)candidate.up.z * normalized_y * previous_height;

	focus_x = anchor_x -
		(double)candidate.right.x * normalized_x * next_height -
		(double)candidate.up.x * normalized_y * next_height;
	focus_y = anchor_y -
		(double)candidate.right.y * normalized_x * next_height -
		(double)candidate.up.y * normalized_y * next_height;
	focus_z = anchor_z -
		(double)candidate.right.z * normalized_x * next_height -
		(double)candidate.up.z * normalized_y * next_height;

	if (!isfinite(focus_x) || !isfinite(focus_y) || !isfinite(focus_z) ||
		fabs(focus_x) > FLT_MAX || fabs(focus_y) > FLT_MAX || fabs(focus_z) > FLT_MAX)
		return 0;

	candidate.zoom_factor = next_zoom_factor_float;
	candidate.focus = (SilkVec3){(float)focus_x, (float)focus_y, (float)focus_z};
	if (!silk_camera_zoom_result_is_representable(
			&candidate, viewport_width_pixels, viewport_height_pixels))
		return 0;
	*camera = candidate;
	return 1;
}

int silk_camera_pan(
	SilkCamera *camera,
	float delta_x_pixels,
	float delta_y_pixels,
	float viewport_height_pixels)
{
	SilkCamera candidate;
	double scale;
	double right_offset;
	double up_offset;
	double x;
	double y;
	double z;

	if (camera == NULL ||
		!silk_math_is_finite_float(delta_x_pixels) ||
		!silk_math_is_finite_float(delta_y_pixels) ||
		!silk_math_is_finite_float(viewport_height_pixels) ||
		!silk_math_is_finite_float(camera->overview_height) ||
		!silk_math_is_finite_float(camera->zoom_factor) ||
		viewport_height_pixels <= 0.0f ||
		camera->overview_height <= 0.0f ||
		!silk_camera_valid_zoom_factor(camera->zoom_factor))
		return 0;

	scale = silk_camera_orthographic_height(camera) / (double)viewport_height_pixels;
	right_offset = -(double)delta_x_pixels * scale;
	up_offset = (double)delta_y_pixels * scale;
	x = (double)camera->focus.x + camera->right.x * right_offset + camera->up.x * up_offset;
	y = (double)camera->focus.y + camera->right.y * right_offset + camera->up.y * up_offset;
	z = (double)camera->focus.z + camera->right.z * right_offset + camera->up.z * up_offset;
	if (!isfinite(x) || !isfinite(y) || !isfinite(z) ||
		fabs(x) > FLT_MAX || fabs(y) > FLT_MAX || fabs(z) > FLT_MAX)
		return 0;

	candidate = *camera;
	candidate.focus = (SilkVec3){(float)x, (float)y, (float)z};
	*camera = candidate;
	return 1;
}

int silk_camera_zoom_by_factor_at(
	SilkCamera *camera,
	float scale_factor,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels)
{
	SilkCamera candidate;
	double next_zoom_factor;
	float next_zoom_factor_float;
	double previous_height;
	double next_height;
	double normalized_x;
	double normalized_y;
	double anchor_x;
	double anchor_y;
	double anchor_z;
	double focus_x;
	double focus_y;
	double focus_z;

	if (camera == NULL ||
		!silk_math_is_finite_float(scale_factor) ||
		!silk_math_is_finite_float(pointer_x_pixels) ||
		!silk_math_is_finite_float(pointer_y_pixels) ||
		!silk_math_is_finite_float(viewport_width_pixels) ||
		!silk_math_is_finite_float(viewport_height_pixels) ||
		scale_factor <= 0.0f ||
		viewport_width_pixels <= 0.0f ||
		viewport_height_pixels <= 0.0f)
		return 0;
	if (scale_factor == 1.0f)
		return 1;

	candidate = *camera;
	if (!silk_math_is_finite_float(candidate.overview_height) ||
		!silk_math_is_finite_float(candidate.zoom_factor) ||
		candidate.overview_height <= 0.0f ||
		!silk_camera_valid_zoom_factor(candidate.zoom_factor) ||
		!silk_math_is_finite_float(candidate.focus.x) ||
		!silk_math_is_finite_float(candidate.focus.y) ||
		!silk_math_is_finite_float(candidate.focus.z) ||
		!silk_camera_update_basis(&candidate))
		return 0;

	next_zoom_factor = (double)candidate.zoom_factor * (double)scale_factor;
	if (!silk_camera_store_zoom_factor(next_zoom_factor, &next_zoom_factor_float))
		return 0;

	previous_height = silk_camera_orthographic_height(&candidate);
	next_height = (double)candidate.overview_height / next_zoom_factor;
	normalized_x =
		((double)pointer_x_pixels - (double)viewport_width_pixels * 0.5) /
		(double)viewport_height_pixels;
	normalized_y =
		((double)viewport_height_pixels * 0.5 - (double)pointer_y_pixels) /
		(double)viewport_height_pixels;

	anchor_x = (double)candidate.focus.x +
		(double)candidate.right.x * normalized_x * previous_height +
		(double)candidate.up.x * normalized_y * previous_height;
	anchor_y = (double)candidate.focus.y +
		(double)candidate.right.y * normalized_x * previous_height +
		(double)candidate.up.y * normalized_y * previous_height;
	anchor_z = (double)candidate.focus.z +
		(double)candidate.right.z * normalized_x * previous_height +
		(double)candidate.up.z * normalized_y * previous_height;

	focus_x = anchor_x -
		(double)candidate.right.x * normalized_x * next_height -
		(double)candidate.up.x * normalized_y * next_height;
	focus_y = anchor_y -
		(double)candidate.right.y * normalized_x * next_height -
		(double)candidate.up.y * normalized_y * next_height;
	focus_z = anchor_z -
		(double)candidate.right.z * normalized_x * next_height -
		(double)candidate.up.z * normalized_y * next_height;

	if (!isfinite(focus_x) || !isfinite(focus_y) || !isfinite(focus_z) ||
		fabs(focus_x) > FLT_MAX || fabs(focus_y) > FLT_MAX || fabs(focus_z) > FLT_MAX)
		return 0;

	candidate.zoom_factor = next_zoom_factor_float;
	candidate.focus = (SilkVec3){(float)focus_x, (float)focus_y, (float)focus_z};
	if (!silk_camera_zoom_result_is_representable(
			&candidate, viewport_width_pixels, viewport_height_pixels))
		return 0;
	*camera = candidate;
	return 1;
}

int silk_camera_roll_at(
	SilkCamera *camera,
	float delta_roll_radians,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels)
{
	SilkCamera candidate;
	double height;
	double normalized_x;
	double normalized_y;
	double anchor_x;
	double anchor_y;
	double anchor_z;
	double focus_x;
	double focus_y;
	double focus_z;

	if (camera == NULL ||
		!silk_math_is_finite_float(delta_roll_radians) ||
		!silk_math_is_finite_float(pointer_x_pixels) ||
		!silk_math_is_finite_float(pointer_y_pixels) ||
		!silk_math_is_finite_float(viewport_width_pixels) ||
		!silk_math_is_finite_float(viewport_height_pixels) ||
		viewport_width_pixels <= 0.0f ||
		viewport_height_pixels <= 0.0f)
		return 0;
	if (delta_roll_radians == 0.0f)
		return 1;

	candidate = *camera;
	if (!silk_math_is_finite_float(candidate.overview_height) ||
		!silk_math_is_finite_float(candidate.zoom_factor) ||
		candidate.overview_height <= 0.0f ||
		!silk_camera_valid_zoom_factor(candidate.zoom_factor) ||
		!silk_math_is_finite_float(candidate.focus.x) ||
		!silk_math_is_finite_float(candidate.focus.y) ||
		!silk_math_is_finite_float(candidate.focus.z) ||
		!silk_camera_update_basis(&candidate))
		return 0;

	height = silk_camera_orthographic_height(&candidate);
	normalized_x =
		((double)pointer_x_pixels - (double)viewport_width_pixels * 0.5) /
		(double)viewport_height_pixels;
	normalized_y =
		((double)viewport_height_pixels * 0.5 - (double)pointer_y_pixels) /
		(double)viewport_height_pixels;
	anchor_x = (double)candidate.focus.x +
		(double)candidate.right.x * normalized_x * height +
		(double)candidate.up.x * normalized_y * height;
	anchor_y = (double)candidate.focus.y +
		(double)candidate.right.y * normalized_x * height +
		(double)candidate.up.y * normalized_y * height;
	anchor_z = (double)candidate.focus.z +
		(double)candidate.right.z * normalized_x * height +
		(double)candidate.up.z * normalized_y * height;

	if (!silk_camera_roll(&candidate, delta_roll_radians))
		return 0;

	focus_x = anchor_x -
		(double)candidate.right.x * normalized_x * height -
		(double)candidate.up.x * normalized_y * height;
	focus_y = anchor_y -
		(double)candidate.right.y * normalized_x * height -
		(double)candidate.up.y * normalized_y * height;
	focus_z = anchor_z -
		(double)candidate.right.z * normalized_x * height -
		(double)candidate.up.z * normalized_y * height;
	if (!isfinite(focus_x) || !isfinite(focus_y) || !isfinite(focus_z) ||
		fabs(focus_x) > FLT_MAX || fabs(focus_y) > FLT_MAX || fabs(focus_z) > FLT_MAX)
		return 0;

	candidate.focus = (SilkVec3){(float)focus_x, (float)focus_y, (float)focus_z};
	*camera = candidate;
	return 1;
}

int silk_camera_build_orthographic_mvp(
	const SilkCamera *camera,
	float aspect_ratio,
	float near_plane,
	float far_plane,
	float mvp[16])
{
	double view[16] = {0.0};
	double projection[16] = {0.0};
	double combined[16] = {0.0};
	double eye_x;
	double eye_y;
	double eye_z;
	double height;
	double width;
	double depth;
	size_t row;
	size_t column;
	size_t inner;

	if (camera == NULL || mvp == NULL ||
		!silk_math_is_finite_float(aspect_ratio) ||
		!silk_math_is_finite_float(near_plane) ||
		!silk_math_is_finite_float(far_plane) ||
		!silk_math_is_finite_float(camera->distance) ||
		!silk_math_is_finite_float(camera->overview_height) ||
		!silk_math_is_finite_float(camera->zoom_factor) ||
		aspect_ratio <= 0.0f || near_plane <= 0.0f ||
		far_plane <= near_plane || camera->distance <= 0.0f ||
		camera->overview_height <= 0.0f ||
		!silk_camera_valid_zoom_factor(camera->zoom_factor))
		return 0;

	height = silk_camera_orthographic_height(camera);
	width = height * aspect_ratio;
	depth = (double)far_plane - near_plane;
	if (!isfinite(width) || !isfinite(depth) || width <= 0.0 || depth <= 0.0)
		return 0;

	eye_x = (double)camera->focus.x - (double)camera->forward.x * camera->distance;
	eye_y = (double)camera->focus.y - (double)camera->forward.y * camera->distance;
	eye_z = (double)camera->focus.z - (double)camera->forward.z * camera->distance;
	if (!isfinite(eye_x) || !isfinite(eye_y) || !isfinite(eye_z))
		return 0;

	/* Row-vector view matrix, matching row_major HLSL and mul(position, mvp). */
	view[0] = camera->right.x;
	view[1] = camera->up.x;
	view[2] = camera->forward.x;
	view[4] = camera->right.y;
	view[5] = camera->up.y;
	view[6] = camera->forward.y;
	view[8] = camera->right.z;
	view[9] = camera->up.z;
	view[10] = camera->forward.z;
	view[12] = -((double)camera->right.x * eye_x +
		(double)camera->right.y * eye_y + (double)camera->right.z * eye_z);
	view[13] = -((double)camera->up.x * eye_x +
		(double)camera->up.y * eye_y + (double)camera->up.z * eye_z);
	view[14] = -((double)camera->forward.x * eye_x +
		(double)camera->forward.y * eye_y + (double)camera->forward.z * eye_z);
	view[15] = 1.0;

	projection[0] = 2.0 / width;
	projection[5] = 2.0 / height;
	if (!isfinite(projection[0]) || !isfinite(projection[5]) ||
		projection[0] < (double)FLT_TRUE_MIN ||
		projection[0] > (double)FLT_MAX ||
		projection[5] < (double)FLT_TRUE_MIN ||
		projection[5] > (double)FLT_MAX)
		return 0;
	projection[10] = 1.0 / depth;
	projection[14] = -(double)near_plane / depth;
	projection[15] = 1.0;

	for (row = 0u; row < 4u; ++row)
		for (column = 0u; column < 4u; ++column)
			for (inner = 0u; inner < 4u; ++inner)
				combined[row * 4u + column] +=
					view[row * 4u + inner] * projection[inner * 4u + column];

	for (row = 0u; row < 16u; ++row)
		if (!isfinite(combined[row]) || fabs(combined[row]) > FLT_MAX)
			return 0;

	for (row = 0u; row < 16u; ++row)
		mvp[row] = (float)combined[row];
	return 1;
}
