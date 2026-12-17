#include "silk_math.h"

#include <math.h>
#include <stddef.h>

int silk_math_is_finite_float(float value)
{
	return isfinite(value) != 0;
}

int silk_math_clamp_float(float value, float lower, float upper, float *result)
{
	if (result == NULL || !silk_math_is_finite_float(value) ||
		!silk_math_is_finite_float(lower) || !silk_math_is_finite_float(upper) || lower > upper)
		return 0;

	if (value < lower)
		*result = lower;
	else if (value > upper)
		*result = upper;
	else
		*result = value;

	return 1;
}

int silk_math_smoothstep(float lower, float upper, float value, float *result)
{
	double t;
	double lower_double;
	double upper_double;

	if (result == NULL || !silk_math_is_finite_float(lower) ||
		!silk_math_is_finite_float(upper) || !silk_math_is_finite_float(value) || upper <= lower)
		return 0;

	lower_double = (double)lower;
	upper_double = (double)upper;
	t = ((double)value - lower_double) / (upper_double - lower_double);
	if (t < 0.0)
		t = 0.0;
	else if (t > 1.0)
		t = 1.0;

	*result = (float)(t * t * (3.0 - 2.0 * t));
	return 1;
}

int silk_math_gaussian_weight(float value, float center, float width, float *result)
{
	double normalized;
	double weight;

	if (result == NULL || !silk_math_is_finite_float(value) ||
		!silk_math_is_finite_float(center) || !silk_math_is_finite_float(width) || width <= 0.0f)
		return 0;

	normalized = ((double)value - (double)center) / (double)width;
	weight = exp(-(normalized * normalized));
	if (!isfinite(weight))
		return 0;

	*result = (float)weight;
	return 1;
}

SilkVec3 silk_math_cross_vec3(SilkVec3 left, SilkVec3 right)
{
	SilkVec3 result;

	result.x = left.y * right.z - left.z * right.y;
	result.y = left.z * right.x - left.x * right.z;
	result.z = left.x * right.y - left.y * right.x;
	return result;
}

float silk_math_dot_vec3(SilkVec3 left, SilkVec3 right)
{
	return left.x * right.x + left.y * right.y + left.z * right.z;
}

int silk_math_normalize_vec3(SilkVec3 value, SilkVec3 *result)
{
	double length_squared;
	double inverse_length;
	SilkVec3 normalized;

	if (result == NULL || !silk_math_is_finite_float(value.x) ||
		!silk_math_is_finite_float(value.y) || !silk_math_is_finite_float(value.z))
		return 0;

	length_squared = (double)value.x * (double)value.x +
					 (double)value.y * (double)value.y +
					 (double)value.z * (double)value.z;
	if (!isfinite(length_squared))
		return 0;

	if (length_squared == 0.0)
	{
		normalized.x = 0.0f;
		normalized.y = 0.0f;
		normalized.z = 0.0f;
		*result = normalized;
		return 1;
	}

	inverse_length = 1.0 / sqrt(length_squared);
	normalized.x = (float)((double)value.x * inverse_length);
	normalized.y = (float)((double)value.y * inverse_length);
	normalized.z = (float)((double)value.z * inverse_length);
	if (!silk_math_is_finite_float(normalized.x) ||
		!silk_math_is_finite_float(normalized.y) ||
		!silk_math_is_finite_float(normalized.z))
		return 0;

	*result = normalized;
	return 1;
}
