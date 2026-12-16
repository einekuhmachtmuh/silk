#ifndef SILK_GEOMETRY_H
#define SILK_GEOMETRY_H

#include <stddef.h>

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

#endif
