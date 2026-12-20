#include "silk_math.h"

#include <float.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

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

static int silk_math_body_transform_components(
	const SilkBodyTransform *transform,
	double *cosine,
	double *sine)
{
	double angle;

	if (transform == NULL || cosine == NULL || sine == NULL ||
		!isfinite((double)transform->rotation_z_radians) ||
		!isfinite((double)transform->translation_x))
		return 0;

	angle = (double)transform->rotation_z_radians;
	*cosine = cos(angle);
	*sine = sin(angle);
	return isfinite(*cosine) && isfinite(*sine);
}


static int silk_math_body_transform_write_vec3(
	double x,
	double y,
	double z,
	SilkVec3 *result)
{
	SilkVec3 candidate;

	if (result == NULL ||
		!isfinite(x) || !isfinite(y) || !isfinite(z) ||
		fabs(x) > (double)FLT_MAX ||
		fabs(y) > (double)FLT_MAX ||
		fabs(z) > (double)FLT_MAX)
		return 0;

	candidate = (SilkVec3){(float)x, (float)y, (float)z};
	if (!silk_math_is_finite_float(candidate.x) ||
		!silk_math_is_finite_float(candidate.y) ||
		!silk_math_is_finite_float(candidate.z))
		return 0;
	*result = candidate;
	return 1;
}


int silk_math_body_transform_point_to_world(
	const SilkBodyTransform *transform,
	SilkVec3 point_local,
	SilkVec3 *point_world)
{
	double cosine;
	double sine;

	if (!silk_math_body_transform_components(transform, &cosine, &sine) ||
		!silk_math_is_finite_float(point_local.x) ||
		!silk_math_is_finite_float(point_local.y) ||
		!silk_math_is_finite_float(point_local.z))
		return 0;

	return silk_math_body_transform_write_vec3(
		cosine * (double)point_local.x -
			sine * (double)point_local.y + (double)transform->translation_x,
		sine * (double)point_local.x +
			cosine * (double)point_local.y,
		(double)point_local.z,
		point_world);
}


int silk_math_body_transform_point_to_local(
	const SilkBodyTransform *transform,
	SilkVec3 point_world,
	SilkVec3 *point_local)
{
	double cosine;
	double sine;
	double x;

	if (!silk_math_body_transform_components(transform, &cosine, &sine) ||
		!silk_math_is_finite_float(point_world.x) ||
		!silk_math_is_finite_float(point_world.y) ||
		!silk_math_is_finite_float(point_world.z))
		return 0;

	x = (double)point_world.x - (double)transform->translation_x;
	return silk_math_body_transform_write_vec3(
		cosine * x + sine * (double)point_world.y,
		-sine * x + cosine * (double)point_world.y,
		(double)point_world.z,
		point_local);
}


int silk_math_body_transform_vector_to_world(
	const SilkBodyTransform *transform,
	SilkVec3 vector_local,
	SilkVec3 *vector_world)
{
	double cosine;
	double sine;

	if (!silk_math_body_transform_components(transform, &cosine, &sine) ||
		!silk_math_is_finite_float(vector_local.x) ||
		!silk_math_is_finite_float(vector_local.y) ||
		!silk_math_is_finite_float(vector_local.z))
		return 0;

	return silk_math_body_transform_write_vec3(
		cosine * (double)vector_local.x - sine * (double)vector_local.y,
		sine * (double)vector_local.x + cosine * (double)vector_local.y,
		(double)vector_local.z,
		vector_world);
}


int silk_math_body_transform_vector_to_local(
	const SilkBodyTransform *transform,
	SilkVec3 vector_world,
	SilkVec3 *vector_local)
{
	double cosine;
	double sine;

	if (!silk_math_body_transform_components(transform, &cosine, &sine) ||
		!silk_math_is_finite_float(vector_world.x) ||
		!silk_math_is_finite_float(vector_world.y) ||
		!silk_math_is_finite_float(vector_world.z))
		return 0;

	return silk_math_body_transform_write_vec3(
		cosine * (double)vector_world.x + sine * (double)vector_world.y,
		-sine * (double)vector_world.x + cosine * (double)vector_world.y,
		(double)vector_world.z,
		vector_local);
}


int silk_math_body_transform_build_matrix(
	const SilkBodyTransform *transform,
	float matrix[16])
{
	double cosine;
	double sine;
	float candidate[16] = {0.0f};

	if (matrix == NULL ||
		!silk_math_body_transform_components(transform, &cosine, &sine))
		return 0;

	candidate[0] = (float)cosine;
	candidate[1] = (float)sine;
	candidate[4] = (float)-sine;
	candidate[5] = (float)cosine;
	candidate[10] = 1.0f;
	candidate[12] = transform->translation_x;
	candidate[15] = 1.0f;
	memcpy(matrix, candidate, sizeof(candidate));
	return 1;
}


int silk_math_body_transform_compose_mvp(
	const SilkBodyTransform *transform,
	const float view_projection[16],
	float mvp[16])
{
	float body_matrix[16];
	float candidate[16] = {0.0f};
	size_t row;
	size_t column;
	size_t inner;

	if (view_projection == NULL || mvp == NULL ||
		!silk_math_body_transform_build_matrix(transform, body_matrix))
		return 0;

	for (row = 0u; row < 4u; ++row)
		for (column = 0u; column < 4u; ++column)
			for (inner = 0u; inner < 4u; ++inner)
			{
				const float value = view_projection[inner * 4u + column];
				if (!silk_math_is_finite_float(value))
					return 0;
				candidate[row * 4u + column] +=
					body_matrix[row * 4u + inner] * value;
			}

	for (row = 0u; row < 16u; ++row)
		if (!silk_math_is_finite_float(candidate[row]))
			return 0;

	memcpy(mvp, candidate, sizeof(candidate));
	return 1;
}
