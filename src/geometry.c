#include "geometry.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "profile.h"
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

static double silk_geometry_smooth(double lower, double upper, double value)
{
	double t = (value - lower) / (upper - lower);

	if (t < 0.0)
		t = 0.0;
	else if (t > 1.0)
		t = 1.0;

	return t * t * (3.0 - 2.0 * t);
}

static double silk_geometry_gaussian(double value, double center, double width)
{
	double normalized = (value - center) / width;
	return exp(-(normalized * normalized));
}

static int silk_geometry_valid_torso_section(const SilkTorsoSection *section)
{
	return section != NULL &&
		silk_math_is_finite_float(section->width) &&
		silk_math_is_finite_float(section->front) &&
		silk_math_is_finite_float(section->back) &&
		section->width > 0.0f &&
		section->front > section->back;
}

static int silk_geometry_valid_point(SilkVec3 point)
{
	return isfinite((double)point.x) && isfinite((double)point.y) && isfinite((double)point.z);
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

int silk_geometry_sample_torso_section(
	const struct SilkProfileSet *profiles,
	float y,
	SilkTorsoSection *result)
{
	SilkCurveView curve;
	SilkTorsoSection section;

	if (profiles == NULL || result == NULL || !silk_math_is_finite_float(y) ||
		!silk_profile_get_torso_curve(profiles, &curve))
		return 0;

	if (!silk_geometry_sample_curve(&curve, y, SILK_TORSO_PROFILE_WIDTH, &section.width) ||
		!silk_geometry_sample_curve(&curve, y, SILK_TORSO_PROFILE_FRONT, &section.front) ||
		!silk_geometry_sample_curve(&curve, y, SILK_TORSO_PROFILE_BACK, &section.back) ||
		!silk_geometry_valid_torso_section(&section))
		return 0;

	*result = section;
	return 1;
}

int silk_geometry_sample_leg_center(
	const struct SilkProfileSet *profiles,
	float y,
	int side,
	SilkLegCenter *result)
{
	SilkCurveView curve;
	float front;
	float back;
	double bend;
	double support;
	double center_x;
	double center_z;
	SilkLegCenter center;

	if (profiles == NULL || result == NULL || !silk_math_is_finite_float(y) ||
		(side != -1 && side != 1) || !silk_profile_get_leg_curve(profiles, &curve) ||
		!silk_geometry_sample_curve(&curve, y, SILK_LEG_PROFILE_FRONT, &front) ||
		!silk_geometry_sample_curve(&curve, y, SILK_LEG_PROFILE_BACK, &back))
		return 0;

	bend = silk_geometry_gaussian((double)y, 1.60, 0.70);
	support = 0.407 + 0.063 * (1.0 - silk_geometry_smooth(0.32, 1.64, (double)y)) -
		0.044 * silk_geometry_gaussian((double)y, 1.63, 0.56) +
		0.022 * silk_geometry_smooth(2.10, 3.23, (double)y);
	center_x = (double)side * support + (side < 0 ? 0.009 * bend : 0.0);
	center_z = 0.5 * ((double)front + (double)back) +
		(side < 0 ? -0.085 + 0.010 * bend : 0.018) *
		(1.0 - silk_geometry_smooth(2.53, 3.09, (double)y));

	center.x = (float)center_x;
	center.z = (float)center_z;
	if (!silk_math_is_finite_float(center.x) || !silk_math_is_finite_float(center.z))
		return 0;

	*result = center;
	return 1;
}

int silk_geometry_sample_half_depth(
	const struct SilkProfileSet *profiles,
	float y,
	float *result)
{
	SilkCurveView curve;
	float front;
	float back;
	double half_depth;

	if (profiles == NULL || result == NULL || !silk_math_is_finite_float(y) ||
		!silk_profile_get_leg_curve(profiles, &curve) ||
		!silk_geometry_sample_curve(&curve, y, SILK_LEG_PROFILE_FRONT, &front) ||
		!silk_geometry_sample_curve(&curve, y, SILK_LEG_PROFILE_BACK, &back))
		return 0;

	half_depth = 0.5 * ((double)front - (double)back);
	if (!isfinite(half_depth) || half_depth > (double)FLT_MAX || half_depth < -(double)FLT_MAX)
		return 0;

	*result = (float)half_depth;
	return 1;
}

int silk_geometry_sample_pelvic_surface(
	float y,
	float sin_angle,
	float cos_angle,
	const SilkTorsoSection *section,
	SilkVec3 *result)
{
	double x;
	double absolute_x;
	double middle;
	double depth;
	double front_weight;
	double back_weight;
	double shaped;
	double height;
	double seat;
	double cheek;
	double groove;
	double sacrum;
	double back_arc;
	double belly;
	double iliac;
	double z;
	SilkVec3 point;

	if (result == NULL || !silk_math_is_finite_float(y) ||
		!silk_math_is_finite_float(sin_angle) || !silk_math_is_finite_float(cos_angle) ||
		!silk_geometry_valid_torso_section(section))
		return 0;

	x = (double)section->width * (double)sin_angle;
	absolute_x = fabs(x);
	middle = 0.5 * ((double)section->front + (double)section->back);
	depth = 0.5 * ((double)section->front - (double)section->back);
	front_weight = fmax(0.0, (double)cos_angle);
	back_weight = fmax(0.0, -(double)cos_angle);
	shaped = 1.0 - silk_geometry_smooth(3.80, 3.975, (double)y);

	height = 3.008 + 0.72 * (absolute_x - 0.275) * (absolute_x - 0.275) +
		0.035 * silk_geometry_gaussian(absolute_x, 0.0, 0.11);
	seat = silk_geometry_gaussian((double)y, 3.38, 0.52) *
		silk_geometry_smooth(height - 0.18, height + 0.14, (double)y);
	cheek = 0.048 * silk_geometry_gaussian(absolute_x, 0.34, 0.32) * seat;
	groove = (0.148 * silk_geometry_gaussian((double)y, 3.31, 0.36) +
		0.041 * silk_geometry_gaussian((double)y, 3.65, 0.33)) *
		silk_geometry_gaussian(x, 0.0, 0.096 +
		0.055 * silk_geometry_smooth(3.30, 3.87, (double)y));
	sacrum = 0.023 * silk_geometry_gaussian((double)y, 3.99, 0.24) *
		silk_geometry_gaussian(x, 0.0, 0.091) +
		0.008 * silk_geometry_gaussian((double)y, 3.91, 0.18) *
		silk_geometry_gaussian(absolute_x, 0.245, 0.11);
	back_arc = pow(back_weight, 1.0 - 0.27 * shaped);
	belly = 0.030 * silk_geometry_gaussian(x, 0.0, 0.39) *
		silk_geometry_gaussian((double)y, 3.86, 0.33) +
		0.012 * silk_geometry_gaussian(x, 0.0, 0.30) *
		silk_geometry_gaussian((double)y, 3.54, 0.25);
	iliac = 0.023 * silk_geometry_gaussian(absolute_x, 0.55, 0.155) *
		silk_geometry_gaussian((double)y, 4.00, 0.25);

	z = middle + depth * (front_weight - back_arc) +
		shaped * ((groove + sacrum - cheek) * back_weight + (belly + iliac) * front_weight);

	if (!isfinite(x) || !isfinite(z) || fabs(x) > (double)FLT_MAX || fabs(z) > (double)FLT_MAX)
		return 0;

	point.x = (float)x;
	point.y = y;
	point.z = (float)z;
	if (!silk_geometry_valid_point(point))
		return 0;

	*result = point;
	return 1;
}

int silk_geometry_sample_half_pelvis(
	const struct SilkProfileSet *profiles,
	float y,
	int side,
	float sin_angle,
	float cos_angle,
	SilkVec3 *result)
{
	SilkTorsoSection section;
	SilkVec3 point;
	double theta;
	double phi;

	if (profiles == NULL || result == NULL || !silk_math_is_finite_float(y) ||
		!silk_math_is_finite_float(sin_angle) || !silk_math_is_finite_float(cos_angle) ||
		(side != -1 && side != 1) ||
		!silk_geometry_sample_torso_section(profiles, y, &section))
		return 0;

	theta = atan2((double)cos_angle, (double)side * (double)sin_angle);
	if (!isfinite(theta))
		return 0;

	if (fabs(theta) <= 0.75 * 3.14159265358979323846 + 1.0e-8)
	{
		phi = theta * (2.0 / 3.0);
		if (!silk_geometry_sample_pelvic_surface(
				y,
				(float)((double)side * cos(phi)),
				(float)sin(phi),
				&section,
				&point))
			return 0;
	}
	else
	{
		SilkVec3 posterior_surface;
		SilkVec3 anterior_surface;
		double blend;

		if (!silk_geometry_sample_pelvic_surface(y, 0.0f, -1.0f, &section, &posterior_surface) ||
			!silk_geometry_sample_pelvic_surface(y, 0.0f, 1.0f, &section, &anterior_surface))
			return 0;

		blend = 0.5 + (double)cos_angle / 1.41421356237309504880;
		if (blend < 0.0)
			blend = 0.0;
		else if (blend > 1.0)
			blend = 1.0;

		point.x = 0.0f;
		point.y = y;
		point.z = (float)((double)posterior_surface.z +
			((double)anterior_surface.z - (double)posterior_surface.z) * blend);
		if (!silk_geometry_valid_point(point))
			return 0;
	}

	*result = point;
	return 1;
}

int silk_geometry_sample_adductor_width(
	const SilkCurveView *thigh_arch,
	float y,
	float medial,
	float cosine,
	float *result)
{
	float gap;
	float rail;
	size_t rail_column;
	double q;
	double excess;
	double width;

	if (result == NULL ||
		!silk_math_is_finite_float(y) ||
		!silk_math_is_finite_float(medial) ||
		!silk_math_is_finite_float(cosine))
		return 0;

	rail_column = cosine >= 0.0f ?
		SILK_THIGH_ARCH_POSITIVE_RAIL :
		SILK_THIGH_ARCH_NEGATIVE_RAIL;
	if (!silk_geometry_sample_curve(thigh_arch, y, SILK_THIGH_ARCH_GAP, &gap) ||
		!silk_geometry_sample_curve(thigh_arch, y, rail_column, &rail))
		return 0;

	q = (1.0 - (double)medial) / (1.0 - 0.70710678118654752440);
	excess = fmax(0.0, q - 1.0);
	width = (double)gap + ((double)rail - (double)gap) * q + 0.075 * excess * excess;
	if (!isfinite(width) || width > (double)FLT_MAX || width < -(double)FLT_MAX)
		return 0;

	*result = (float)width;
	return silk_math_is_finite_float(*result);
}
