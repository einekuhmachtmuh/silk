#ifndef SILK_CAMERA_H
#define SILK_CAMERA_H

#include "silk_types.h"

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
	SilkVec3 focus;
	SilkVec3 right;
	SilkVec3 up;
	SilkVec3 forward;
	float distance;
	float orthographic_height;
} SilkCamera;

int silk_camera_initialize(SilkCamera *camera);
int silk_camera_rotate(SilkCamera *camera, float delta_yaw_radians, float delta_pitch_radians);
int silk_camera_pan(SilkCamera *camera, float delta_x_pixels, float delta_y_pixels, float viewport_height_pixels);
int silk_camera_build_orthographic_mvp(
	const SilkCamera *camera,
	float aspect_ratio,
	float near_plane,
	float far_plane,
	float mvp[16]);

#endif
