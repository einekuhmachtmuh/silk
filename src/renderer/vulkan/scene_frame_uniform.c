#include "scene_frame_uniform.h"

#include <float.h>
#include <math.h>
#include <stddef.h>

int silk_vk_scene_frame_uniform_build(
	const SilkCamera *camera,
	const SilkBodyTransform *body_transform,
	float aspect_ratio,
	const float light_direction[3],
	float ambient_intensity,
	float diffuse_intensity,
	SilkVkFrameUniform *uniform_out)
{
	SilkVkFrameUniform pending = {0};
	float row_major_view_projection[16];
	double body_rotation;
	double body_cosine;
	double body_sine;
	double light_length_squared;
	double camera_position_x;
	double camera_position_y;
	double camera_position_z;
	size_t index;

	if (camera == NULL ||
		body_transform == NULL ||
		light_direction == NULL ||
		uniform_out == NULL ||
		!isfinite((double)aspect_ratio) ||
		aspect_ratio <= 0.0f ||
		!isfinite((double)camera->distance) || camera->distance <= 0.0f ||
		!isfinite((double)camera->focus.x) ||
		!isfinite((double)camera->focus.y) ||
		!isfinite((double)camera->focus.z) ||
		!isfinite((double)camera->forward.x) ||
		!isfinite((double)camera->forward.y) ||
		!isfinite((double)camera->forward.z) ||
		!isfinite((double)body_transform->rotation_z_radians) ||
		!isfinite((double)body_transform->translation_x) ||
		!isfinite((double)light_direction[0]) ||
		!isfinite((double)light_direction[1]) ||
		!isfinite((double)light_direction[2]) ||
		!isfinite((double)ambient_intensity) ||
		!isfinite((double)diffuse_intensity) ||
		ambient_intensity < 0.0f ||
		diffuse_intensity < 0.0f)
	{
		return 0;
	}

	light_length_squared =
		(double)light_direction[0] * (double)light_direction[0] +
		(double)light_direction[1] * (double)light_direction[1] +
		(double)light_direction[2] * (double)light_direction[2];
	if (!isfinite(light_length_squared) || light_length_squared <= 1.0e-24)
	{
		return 0;
	}

	body_rotation = (double)body_transform->rotation_z_radians;
	body_cosine = cos(body_rotation);
	body_sine = sin(body_rotation);
	if (!isfinite(body_cosine) || !isfinite(body_sine))
	{
		return 0;
	}

	camera_position_x = (double)camera->focus.x -
		(double)camera->forward.x * (double)camera->distance;
	camera_position_y = (double)camera->focus.y -
		(double)camera->forward.y * (double)camera->distance;
	camera_position_z = (double)camera->focus.z -
		(double)camera->forward.z * (double)camera->distance;
	if (!isfinite(camera_position_x) || !isfinite(camera_position_y) ||
		!isfinite(camera_position_z) ||
		fabs(camera_position_x) > FLT_MAX ||
		fabs(camera_position_y) > FLT_MAX ||
		fabs(camera_position_z) > FLT_MAX)
	{
		return 0;
	}

	if (!silk_camera_build_orthographic_mvp(
			camera,
			aspect_ratio,
			SILK_CAMERA_RENDER_NEAR_PLANE,
			SILK_CAMERA_RENDER_FAR_PLANE,
			row_major_view_projection))
	{
		return 0;
	}

	/*
	 * The camera's row-major bytes are the GLSL column-major bytes for M^T.
	 * Preserve their order: GLSL interprets element [column * 4 + row] as
	 * matrix(row, column), yielding the column-vector equivalent of the
	 * camera's row-vector transform.
	 */
	for (index = 0u; index < 16u; ++index)
	{
		pending.view_projection[index] = row_major_view_projection[index];
	}

	/* Column-major Rz(rotation_z_radians) with world-X translation. */
	pending.body_model[0] = (float)body_cosine;
	pending.body_model[1] = (float)body_sine;
	pending.body_model[4] = (float)-body_sine;
	pending.body_model[5] = (float)body_cosine;
	pending.body_model[10] = 1.0f;
	pending.body_model[12] = body_transform->translation_x;
	pending.body_model[15] = 1.0f;

	pending.light_direction[0] = light_direction[0];
	pending.light_direction[1] = light_direction[1];
	pending.light_direction[2] = light_direction[2];
	pending.light_direction[3] = 0.0f;
	pending.lighting[0] = ambient_intensity;
	pending.lighting[1] = diffuse_intensity;
	pending.camera_position[0] = (float)camera_position_x;
	pending.camera_position[1] = (float)camera_position_y;
	pending.camera_position[2] = (float)camera_position_z;
	pending.camera_position[3] = 1.0f;

	*uniform_out = pending;
	return 1;
}
