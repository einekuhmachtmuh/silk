#ifndef SILK_CAMERA_H
#define SILK_CAMERA_H

#include "silk_types.h"

#define SILK_CAMERA_MIN_ZOOM_FACTOR 1.0f
#define SILK_CAMERA_MAX_ZOOM_FACTOR 8.0f
#define SILK_CAMERA_RENDER_NEAR_PLANE 0.03f
#define SILK_CAMERA_RENDER_FAR_PLANE 25.0f

typedef struct SilkQuaternion
{
	float x;
	float y;
	float z;
	float w;
} SilkQuaternion;

typedef struct SilkCamera
{
	SilkQuaternion orientation;
	float yaw_radians; /* accumulated world-up yaw; independent of pitch/roll */
	SilkVec3 focus;
	SilkVec3 right;
	SilkVec3 up;
	SilkVec3 forward;
	float distance;
	float overview_height;
	float zoom_factor;
} SilkCamera;

int silk_camera_initialize(SilkCamera *camera);
int silk_camera_rotate(SilkCamera *camera, float delta_yaw_radians, float delta_pitch_radians);
int silk_camera_roll(SilkCamera *camera, float delta_roll_radians);
int silk_camera_rotate_by_pointer_delta(
	SilkCamera *camera,
	float delta_x_pixels,
	float delta_y_pixels,
	float viewport_width_pixels);
int silk_camera_zoom_at(
	SilkCamera *camera,
	float wheel_delta,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels);
int silk_camera_pan(SilkCamera *camera, float delta_x_pixels, float delta_y_pixels, float viewport_height_pixels);
int silk_camera_zoom_by_factor_at(
	SilkCamera *camera,
	float scale_factor,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels);
int silk_camera_roll_at(
	SilkCamera *camera,
	float delta_roll_radians,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels);
int silk_camera_build_orthographic_mvp(
	const SilkCamera *camera,
	float aspect_ratio,
	float near_plane,
	float far_plane,
	float mvp[16]);

#endif
