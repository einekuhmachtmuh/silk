#include "geometry.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "silk_math.h"

static double silk_geometry_curve_secant(
	const float *landmark_x,
	const float *values,
	size_t column_count,
	size_t column,
	size_t left_index)
{
	size_t left_offset = left_index * column_count + column;
	size_t right_offset = (left_index + 1u) * column_count + column;
	double delta = (double)values[right_offset] - (double)values[left_offset];
	double interval = (double)landmark_x[left_index + 1u] - (double)landmark_x[left_index];

	return delta / interval;
}

static int silk_geometry_curve_input_valid(
	const float *landmark_x,
	const float *values,
	size_t point_count,
	size_t column_count)
{
	size_t point_index;
	size_t column_index;

	if (landmark_x == NULL || values == NULL || point_count < 2u || column_count == 0u ||
		point_count > SIZE_MAX / column_count)
		return 0;

	for (point_index = 0u; point_index < point_count; ++point_index)
	{
		if (!silk_math_is_finite_float(landmark_x[point_index]))
			return 0;
		if (point_index > 0u && landmark_x[point_index] <= landmark_x[point_index - 1u])
			return 0;

		for (column_index = 0u; column_index < column_count; ++column_index)
		{
			size_t offset = point_index * column_count + column_index;
			if (!silk_math_is_finite_float(values[offset]))
				return 0;
		}
	}

	return 1;
}

int silk_geometry_build_curve_slopes(
	const float *landmark_x,
	const float *values,
	size_t point_count,
	size_t column_count,
	float *slopes)
{
	float *temporary_slopes;
	size_t sample_count;
	size_t column_index;
	size_t point_index;

	if (slopes == NULL || !silk_geometry_curve_input_valid(landmark_x, values, point_count, column_count))
		return 0;

	sample_count = point_count * column_count;
	if (sample_count > SIZE_MAX / sizeof(*temporary_slopes))
		return 0;

	temporary_slopes = (float *)malloc(sample_count * sizeof(*temporary_slopes));
	if (temporary_slopes == NULL)
		return 0;

	for (column_index = 0u; column_index < column_count; ++column_index)
	{
		for (point_index = 0u; point_index < point_count; ++point_index)
		{
			double tangent;

			if (point_index == 0u)
			{
				tangent = silk_geometry_curve_secant(landmark_x, values, column_count, column_index, 0u);
			}
			else if (point_index + 1u == point_count)
			{
				tangent = silk_geometry_curve_secant(
					landmark_x, values, column_count, column_index, point_count - 2u);
			}
			else
			{
				double h0 = (double)landmark_x[point_index] - (double)landmark_x[point_index - 1u];
				double h1 = (double)landmark_x[point_index + 1u] - (double)landmark_x[point_index];
				double previous_secant = silk_geometry_curve_secant(
					landmark_x, values, column_count, column_index, point_index - 1u);
				double next_secant = silk_geometry_curve_secant(
					landmark_x, values, column_count, column_index, point_index);

				if (previous_secant == 0.0 || next_secant == 0.0 ||
					((previous_secant < 0.0) != (next_secant < 0.0)))
				{
					tangent = 0.0;
				}
				else
				{
					double weight0 = 2.0 * h1 + h0;
					double weight1 = h1 + 2.0 * h0;
					double denominator = weight0 / previous_secant + weight1 / next_secant;
					tangent = (weight0 + weight1) / denominator;
				}
			}

			if (!isfinite(tangent) || tangent > (double)FLT_MAX || tangent < -(double)FLT_MAX)
			{
				free(temporary_slopes);
				return 0;
			}

			temporary_slopes[point_index * column_count + column_index] = (float)tangent;
		}
	}

	memcpy(slopes, temporary_slopes, sample_count * sizeof(*slopes));
	free(temporary_slopes);
	return 1;
}

int silk_geometry_sample_curve(const SilkCurveView *curve, float x, size_t column, float *result)
{
	size_t point_index;
	size_t lower_index;
	size_t upper_index;
	double interval;
	double t;
	double t_squared;
	double t_cubed;
	double value0;
	double value1;
	double slope0;
	double slope1;
	double sampled_value;

	if (curve == NULL || result == NULL || !silk_math_is_finite_float(x) ||
		curve->landmark_x == NULL || curve->values == NULL || curve->slopes == NULL ||
		curve->point_count < 2u || curve->column_count == 0u || column >= curve->column_count ||
		curve->point_count > SIZE_MAX / curve->column_count)
		return 0;

	for (point_index = 0u; point_index < curve->point_count; ++point_index)
	{
		size_t offset = point_index * curve->column_count + column;
		if (!silk_math_is_finite_float(curve->landmark_x[point_index]) ||
			!silk_math_is_finite_float(curve->values[offset]) ||
			!silk_math_is_finite_float(curve->slopes[offset]))
			return 0;
		if (point_index > 0u && curve->landmark_x[point_index] <= curve->landmark_x[point_index - 1u])
			return 0;
	}

	if (x <= curve->landmark_x[0])
	{
		*result = curve->values[column];
		return 1;
	}
	if (x >= curve->landmark_x[curve->point_count - 1u])
	{
		size_t last_offset = (curve->point_count - 1u) * curve->column_count + column;
		*result = curve->values[last_offset];
		return 1;
	}

	lower_index = 0u;
	upper_index = curve->point_count - 1u;
	while (upper_index - lower_index > 1u)
	{
		size_t middle_index = lower_index + (upper_index - lower_index) / 2u;
		if (x <= curve->landmark_x[middle_index])
			upper_index = middle_index;
		else
			lower_index = middle_index;
	}

	interval = (double)curve->landmark_x[upper_index] - (double)curve->landmark_x[lower_index];
	t = ((double)x - (double)curve->landmark_x[lower_index]) / interval;
	t_squared = t * t;
	t_cubed = t_squared * t;

	value0 = (double)curve->values[lower_index * curve->column_count + column];
	value1 = (double)curve->values[upper_index * curve->column_count + column];
	slope0 = (double)curve->slopes[lower_index * curve->column_count + column];
	slope1 = (double)curve->slopes[upper_index * curve->column_count + column];
	sampled_value = (2.0 * t_cubed - 3.0 * t_squared + 1.0) * value0 +
					(t_cubed - 2.0 * t_squared + t) * interval * slope0 +
					(-2.0 * t_cubed + 3.0 * t_squared) * value1 +
					(t_cubed - t_squared) * interval * slope1;

	if (!isfinite(sampled_value) || sampled_value > (double)FLT_MAX || sampled_value < -(double)FLT_MAX)
		return 0;

	*result = (float)sampled_value;
	return 1;
}
