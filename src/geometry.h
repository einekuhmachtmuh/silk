#ifndef SILK_GEOMETRY_H
#define SILK_GEOMETRY_H

#include <stddef.h>

typedef struct SilkLegCenter
{
	float x;
	float z;
} SilkLegCenter;

typedef struct SilkGeometryPoint
{
	float x;
	float y;
	float z;
} SilkGeometryPoint;

typedef enum SilkGeometryProfileColumn
{
	SILK_GEOMETRY_PROFILE_HALF_WIDTH = 1,
	SILK_GEOMETRY_PROFILE_FRONT = 2,
	SILK_GEOMETRY_PROFILE_CENTER = 3,
	SILK_GEOMETRY_PROFILE_BACK = 4
} SilkGeometryProfileColumn;

int silk_geometry_sample_curve(
	const float *rows,
	size_t row_count,
	size_t row_stride,
	size_t column_index,
	float x,
	float *sample);
int silk_geometry_sample_profile(float height, SilkGeometryProfileColumn column, float *sample);
int silk_geometry_calculate_leg_center(float height, int side, SilkLegCenter *center);
int silk_geometry_calculate_half_depth(float height, float *half_depth);
int silk_geometry_calculate_stance_height(float height, int side, float *stance_height);
int silk_geometry_calculate_adductor_width(float height, float medial, float azimuth_cosine, float *width);
int silk_geometry_calculate_cut_height(float theta, float *height);
int silk_geometry_calculate_saddle_floor(float fraction, float *height);
int silk_geometry_calculate_course_offset(float theta, float *offset);
int silk_geometry_calculate_course_height(float height, float offset, float *course_height);
int silk_geometry_calculate_course_at_height(float y, float offset, float *course);
int silk_geometry_calculate_thigh_surface_base(float u, float height, int side, SilkGeometryPoint *point);
int silk_geometry_calculate_thigh_surface(float u, float height, int side, SilkGeometryPoint *point);
int silk_geometry_calculate_pelvic_surface(float height, float sine, float cosine, SilkGeometryPoint *point);
int silk_geometry_calculate_half_pelvis(float height, int side, float sine, float cosine, SilkGeometryPoint *point);

#endif
