#ifndef SILK_GEOMETRY_H
#define SILK_GEOMETRY_H

#include <stddef.h>

typedef struct SilkCurveView
{
	const float *landmark_x;
	const float *values;
	const float *slopes;
	size_t point_count;
	size_t column_count;
} SilkCurveView;

int silk_geometry_build_curve_slopes(
	const float *landmark_x,
	const float *values,
	size_t point_count,
	size_t column_count,
	float *slopes);

int silk_geometry_sample_curve(const SilkCurveView *curve, float x, size_t column, float *result);

#endif
