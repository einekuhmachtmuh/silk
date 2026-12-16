#include "geometry.h"

#include <math.h>
#include <stdint.h>

static const float silk_geometry_profile[][5] = {
	{0.0f, .150f, .095f, .540f, -.245f},
	{.22f, .154f, .101f, .538f, -.258f},
	{.48f, .184f, .142f, .528f, -.273f},
	{.69f, .228f, .195f, .502f, -.307f},
	{.87f, .253f, .222f, .466f, -.326f},
	{1.08f, .250f, .241f, .422f, -.313f},
	{1.37f, .227f, .265f, .375f, -.258f},
	{1.50f, .224f, .291f, .353f, -.220f},
	{1.62f, .232f, .311f, .343f, -.202f},
	{1.71f, .236f, .313f, .345f, -.202f},
	{1.83f, .241f, .311f, .350f, -.212f},
	{2.00f, .260f, .328f, .363f, -.234f},
	{2.26f, .298f, .367f, .382f, -.261f},
	{2.54f, .346f, .396f, .401f, -.315f},
	{2.79f, .389f, .409f, .421f, -.390f},
	{3.03f, .424f, .413f, .427f, -.453f},
	{3.24f, .435f, .410f, .425f, -.498f},
	{3.42f, .424f, .401f, .422f, -.508f},
	{3.65f, .405f, .386f, .414f, -.468f},
	{3.92f, .380f, .350f, .400f, -.450f}
};

#define SILK_GEOMETRY_PROFILE_ROW_COUNT (sizeof(silk_geometry_profile) / sizeof(silk_geometry_profile[0]))
#define SILK_GEOMETRY_PROFILE_ROW_STRIDE (sizeof(silk_geometry_profile[0]) / sizeof(silk_geometry_profile[0][0]))

static float silk_geometry_curve_tangent(
	const float *rows,
	size_t row_stride,
	size_t row_count,
	size_t row_index,
	size_t column_index)
{
	const float *row = rows + row_index * row_stride;
	float h0;
	float h1;
	float left_slope;
	float right_slope;
	float weight0;
	float weight1;

	if (row_index == 0u)
	{
		const float *next_row = row + row_stride;
		return (next_row[column_index] - row[column_index]) / (next_row[0] - row[0]);
	}

	if (row_index + 1u == row_count)
	{
		const float *previous_row = row - row_stride;
		return (row[column_index] - previous_row[column_index]) / (row[0] - previous_row[0]);
	}

	{
		const float *previous_row = row - row_stride;
		const float *next_row = row + row_stride;

		h0 = row[0] - previous_row[0];
		h1 = next_row[0] - row[0];
		left_slope = (row[column_index] - previous_row[column_index]) / h0;
		right_slope = (next_row[column_index] - row[column_index]) / h1;
	}

	if ((left_slope <= 0.0f && right_slope >= 0.0f) ||
		(left_slope >= 0.0f && right_slope <= 0.0f))
	{
		return 0.0f;
	}

	weight0 = 2.0f * h1 + h0;
	weight1 = h1 + 2.0f * h0;
	return (weight0 + weight1) / (weight0 / left_slope + weight1 / right_slope);
}

int silk_geometry_sample_curve(
	const float *rows,
	size_t row_count,
	size_t row_stride,
	size_t column_index,
	float x,
	float *sample)
{
	size_t row_index;
	size_t interval_index = 0u;
	int interval_found = 0;
	const float *previous_row;
	const float *first_row;
	const float *last_row;
	float h;
	float t;
	float q;
	float slope0;
	float slope1;
	float result;

	if (sample == NULL)
	{
		return 0;
	}
	*sample = 0.0f;

	if (rows == NULL || row_count < 2u || row_stride < 2u ||
		row_count > SIZE_MAX / row_stride || column_index == 0u || column_index >= row_stride || !isfinite(x))
	{
		return 0;
	}

	previous_row = NULL;
	for (row_index = 0u; row_index < row_count; row_index++)
	{
		const float *row = rows + row_index * row_stride;

		if (!isfinite(row[0]) || !isfinite(row[column_index]) ||
			(previous_row != NULL && row[0] <= previous_row[0]))
		{
			return 0;
		}

		if (row_index > 0u && !interval_found && x <= row[0])
		{
			interval_index = row_index - 1u;
			interval_found = 1;
		}
		previous_row = row;
	}

	first_row = rows;
	last_row = rows + (row_count - 1u) * row_stride;
	if (x <= first_row[0])
	{
		*sample = first_row[column_index];
		return 1;
	}
	if (x >= last_row[0])
	{
		*sample = last_row[column_index];
		return 1;
	}

	{
		const float *row0 = rows + interval_index * row_stride;
		const float *row1 = row0 + row_stride;

		h = row1[0] - row0[0];
		t = (x - row0[0]) / h;
		q = t * t;
		slope0 = silk_geometry_curve_tangent(rows, row_stride, row_count, interval_index, column_index);
		slope1 = silk_geometry_curve_tangent(rows, row_stride, row_count, interval_index + 1u, column_index);
		result = (2.0f * q * t - 3.0f * q + 1.0f) * row0[column_index] +
				 (q * t - 2.0f * q + t) * h * slope0 +
				 (-2.0f * q * t + 3.0f * q) * row1[column_index] +
				 (q * t - q) * h * slope1;
	}

	if (!isfinite(result))
	{
		return 0;
	}

	*sample = result;
	return 1;
}

int silk_geometry_sample_profile(float height, SilkGeometryProfileColumn column, float *sample)
{
	return silk_geometry_sample_curve(
		&silk_geometry_profile[0][0],
		SILK_GEOMETRY_PROFILE_ROW_COUNT,
		SILK_GEOMETRY_PROFILE_ROW_STRIDE,
		(size_t)column,
		height,
		sample);
}
