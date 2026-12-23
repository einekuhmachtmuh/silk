#include "geometry.h"
#include "jobs.h"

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

static int silk_geometry_sample_leg_pose_travel_at_height(
	const struct SilkProfileSet *profiles,
	const SilkCurveView *leg_curve,
	double y,
	int side,
	SilkLegCenter *center_result,
	SilkVec3 *result)
{
	SilkLegCenter center;
	SilkVec3 travel = {0.0f, 0.0f, 0.0f};
	float sample_y;
	float half_width;
	double pose_weight;
	double available;
	double travel_x;
	double travel_z;

	if (profiles == NULL || profiles->initialized != 1 ||
		leg_curve == NULL || result == NULL ||
		leg_curve->landmark_x == NULL || leg_curve->point_count < 2u ||
		!isfinite(y) || fabs(y) > (double)FLT_MAX ||
		(side != -1 && side != 1) ||
		y < (double)SILK_GEOMETRY_LEG_MIN_HEIGHT ||
		y > (double)SILK_GEOMETRY_LEG_MAX_HEIGHT ||
		y < (double)leg_curve->landmark_x[0] ||
		y > (double)leg_curve->landmark_x[leg_curve->point_count - 1u])
	{
		return 0;
	}

	sample_y = (float)y;
	if (!silk_geometry_sample_leg_center(profiles, sample_y, side, &center) ||
		!silk_geometry_sample_curve(
			leg_curve, sample_y, SILK_LEG_PROFILE_HALF_WIDTH, &half_width))
	{
		return 0;
	}

	pose_weight = pow(
		silk_geometry_smooth(0.38, 1.61, y), 1.18) *
		(1.0 - silk_geometry_smooth(1.66, 3.00, y));
	available = fmax(
		0.0, fabs((double)center.x) - (double)half_width - 0.023);
	travel_x = fmin(pose_weight * 0.162, available) * (double)(-side);
	travel_z = pose_weight * 0.055;
	if (!isfinite(pose_weight) || !isfinite(available) ||
		!isfinite(travel_x) || !isfinite(travel_z) ||
		fabs(travel_x) > (double)FLT_MAX ||
		fabs(travel_z) > (double)FLT_MAX)
	{
		return 0;
	}

	travel.x = (float)travel_x;
	travel.z = (float)travel_z;
	if (!silk_math_is_finite_float(travel.x) ||
		!silk_math_is_finite_float(travel.z))
	{
		return 0;
	}

	if (center_result != NULL)
		*center_result = center;
	*result = travel;
	return 1;
}

int silk_geometry_sample_leg_pose_travel(
	const struct SilkProfileSet *profiles,
	float y,
	int side,
	SilkVec3 *result)
{
	SilkCurveView leg_curve;

	if (profiles == NULL || profiles->initialized != 1 ||
		result == NULL || !silk_math_is_finite_float(y) ||
		(side != -1 && side != 1) ||
		!silk_profile_get_leg_curve(profiles, &leg_curve))
	{
		return 0;
	}

	return silk_geometry_sample_leg_pose_travel_at_height(
		profiles, &leg_curve, (double)y, side, NULL, result);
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


/* silk.html: (navelHeight - 0.149) - 0.023. */
#define SILK_GEOMETRY_TIGHTS_TOP 4.015
#define SILK_GEOMETRY_MERGED_PELVIS 3.68
#define SILK_GEOMETRY_ARCH_CENTER_Y 3.55
#define SILK_GEOMETRY_ARCH_CENTER_Z (-0.035)
#define SILK_GEOMETRY_PI 3.14159265358979323846
#define SILK_GEOMETRY_TAU (2.0 * SILK_GEOMETRY_PI)
#define SILK_GEOMETRY_WELDED_HEIGHT \
	(123.0 * SILK_GEOMETRY_TORSO_HEIGHT / 140.0)

typedef struct SilkArchContourSample
{
	double angle;
	double radius;
} SilkArchContourSample;

static const float silk_geometry_leg_opening_angles[SILK_GEOMETRY_LEG_OPENING_POINT_COUNT] = {
	-180.0f, -163.0f, -151.0f, -142.0f, -135.0f, -132.5f,
	-132.36f, -131.75f, -131.3f, -130.25f, -128.7f, -125.3f,
	-120.5f, -114.5f, -103.8f, -90.0f, -76.6f, -48.0f,
	-22.0f, 0.0f, 24.0f, 42.5f, 53.6f, 70.1f,
	83.0f, 93.8f, 105.3f, 115.0f, 120.2f, 123.9f,
	128.0f, 135.0f, 143.0f, 154.0f, 168.0f, 180.0f
};

static const float silk_geometry_leg_opening_heights[SILK_GEOMETRY_LEG_OPENING_POINT_COUNT] = {
	3.154f, 3.158f, 3.168f, 3.186f, 3.211f, 3.244f,
	3.320f, 3.428f, 3.485f, 3.532f, 3.570f, 3.640f,
	3.700f, 3.750f, 3.800f, 3.840f, 3.860f, 3.881f,
	3.887f, 3.879f, 3.862f, 3.838f, 3.800f, 3.750f,
	3.700f, 3.640f, 3.550f, 3.440f, 3.345f, 3.290f,
	3.245f, 3.211f, 3.178f, 3.162f, 3.155f, 3.154f
};

/* Keep the scalar field and pelvis/adductor correction order aligned with silk.html. */
int silk_geometry_sample_thigh_surface(
	const struct SilkProfileSet *profiles,
	float u,
	float v,
	int side,
	SilkVec3 *result)
{
	SilkCurveView leg_curve;
	SilkCurveView thigh_arch;
	SilkLegCenter center;
	SilkVec3 point;
	SilkVec3 upper;
	float y_value;
	float half_width;
	float half_depth;
	float inner_width_value;
	double y;
	double angle;
	double sine;
	double cosine;
	double medial;
	double anterior;
	double posterior;
	double joint;
	double height;
	double half_face;
	double cap_radius;
	double facet;
	double recess;
	double quad;
	double tibial_ridge;
	double thigh_plane;
	double tendon;
	double calf_heads;
	double hamstrings;
	double popliteal;
	double calf;
	double condyle;
	double point_x;
	double point_y;
	double point_z;

	if (profiles == NULL || result == NULL ||
		!silk_math_is_finite_float(u) || !silk_math_is_finite_float(v) ||
		(side != -1 && side != 1))
	{
		return 0;
	}

	y = (double)v * SILK_GEOMETRY_TORSO_HEIGHT;
	if (!isfinite(y) || y > (double)FLT_MAX || y < -(double)FLT_MAX)
	{
		return 0;
	}
	y_value = (float)y;
	angle = ((double)u - 0.5) * SILK_GEOMETRY_TAU;
	sine = sin(angle);
	cosine = cos(angle);
	if (!isfinite(sine) || !isfinite(cosine) ||
		!silk_profile_get_leg_curve(profiles, &leg_curve) ||
		!silk_profile_get_thigh_arch_curve(profiles, &thigh_arch) ||
		!silk_geometry_sample_curve(&leg_curve, y_value, SILK_LEG_PROFILE_HALF_WIDTH, &half_width) ||
		!silk_geometry_sample_half_depth(profiles, y_value, &half_depth) ||
		!silk_geometry_sample_leg_center(profiles, y_value, side, &center))
	{
		return 0;
	}

	medial = -sine * (double)side;
	anterior = fmax(0.0, cosine);
	posterior = fmax(0.0, -cosine);
	joint = side < 0 ? 1.59 : 1.63;
	height = (y - joint) / 0.147;
	half_face = 0.32 + 0.18 * fmin(1.0, fmax(0.0, (height + 1.0) * 0.5));
	cap_radius = hypot((medial - 0.055) / half_face, height + 0.074 * medial);
	facet = 0.023 * exp(-pow(cap_radius, 2.65));
	recess =
		0.023 * silk_geometry_gaussian(y, joint - 0.10, 0.10) *
			silk_geometry_gaussian(medial, -0.50, 0.25) +
		0.015 * silk_geometry_gaussian(y, joint - 0.05, 0.12) *
			silk_geometry_gaussian(medial, 0.56, 0.22) +
		0.007 * silk_geometry_gaussian(y, joint - 0.15, 0.065) *
			silk_geometry_gaussian(medial, 0.12, 0.36);
	quad = 0.032 * silk_geometry_gaussian(y, joint + 0.24, 0.18) *
		silk_geometry_gaussian(medial, 0.58, 0.34);
	tibial_ridge = 0.008 * silk_geometry_gaussian(y, joint - 0.245, 0.145) *
		silk_geometry_gaussian(medial, 0.065, 0.24);
	thigh_plane = 0.014 * silk_geometry_gaussian(y, 2.39, 0.39) *
		silk_geometry_gaussian(medial, -0.25, 0.44);
	tendon = 0.010 * silk_geometry_gaussian(y, 1.44, 0.17) * sine * sine;
	calf_heads =
		0.026 * silk_geometry_gaussian(y, 0.97, 0.24) *
			silk_geometry_gaussian(medial, 0.44, 0.27) +
		0.016 * silk_geometry_gaussian(y, 1.05, 0.23) *
			silk_geometry_gaussian(medial, -0.40, 0.27);
	hamstrings = 0.016 * silk_geometry_gaussian(y, joint + 0.10, 0.25) *
		(silk_geometry_gaussian(medial, -0.58, 0.21) +
			0.78 * silk_geometry_gaussian(medial, 0.58, 0.19));
	popliteal = 0.020 * silk_geometry_gaussian(y, joint - 0.025 + 0.024 * medial, 0.15) *
		silk_geometry_gaussian(medial, 0.03, 0.58);
	calf = 0.022 * silk_geometry_gaussian(y, 0.87, 0.30) * fmax(0.0, medial) +
		0.014 * silk_geometry_gaussian(y, 1.07, 0.24) * fmax(0.0, -medial);
	condyle = (0.010 + 0.005 * medial) *
		silk_geometry_gaussian(y, joint + 0.02, 0.13) * medial * medial;

	point_x = (double)center.x + ((double)half_width + calf + condyle) * sine;
	point_y = y + (side < 0 ?
		0.018 * (1.0 - silk_geometry_smooth(2.76, 3.19, y)) : 0.0);
	point_z = (double)center.z + (double)half_depth * cosine +
		(facet + quad + tibial_ridge + thigh_plane - recess - tendon) * anterior +
		(popliteal - hamstrings - calf_heads) * posterior;

	if (y > 2.86)
	{
		double blend = silk_geometry_smooth(2.86, SILK_GEOMETRY_MERGED_PELVIS, y);
		double saddle = 3.255 +
			0.016 * fmin(1.0, fabs(cosine) / 1.41421356237309504880) -
			(0.036 + 0.033 * posterior) *
				silk_geometry_smooth(0.50, 0.71, medial) *
				silk_geometry_smooth(0.12, 0.65, fabs(cosine));
		double medial_join = silk_geometry_smooth(saddle - 0.139, saddle, y) *
			silk_geometry_smooth(0.51, 0.705, medial);
		double to_seat = silk_geometry_smooth(2.87, 3.44, y);
		double to_belly = silk_geometry_smooth(2.86, 3.57, y);
		double depth_blend;
		double upper_volume;

		if (!silk_geometry_sample_half_pelvis(
				profiles, y_value, side, (float)sine, (float)cosine, &upper))
		{
			return 0;
		}

		point_y += (y - point_y) * medial_join;
		point_x += ((double)upper.x - point_x) * blend;
		depth_blend = to_belly + (to_seat - to_belly) * posterior;
		point_z += ((double)upper.z - point_z) *
			(depth_blend + (1.0 - depth_blend) * medial_join);
		point_z -= 0.023 * silk_geometry_gaussian(y, 3.16, 0.161) * posterior;
		upper_volume = silk_geometry_smooth(2.74, 3.14, y) *
			(1.0 - silk_geometry_smooth(3.31, 3.67, y));
		point_z += 0.009 * upper_volume *
			silk_geometry_gaussian(medial, 0.10, 0.82) * anterior;

		if (y < 3.918)
		{
			double front = silk_geometry_smooth(0.015, 0.24, point_z);
			double apron = 0.018 * silk_geometry_gaussian(point_x, 0.0, 0.29) *
				silk_geometry_gaussian(y, 3.64, 0.21);
			double underturn = 0.029 * silk_geometry_gaussian(point_x, 0.0, 0.23) *
				silk_geometry_gaussian(y, 3.255, 0.119);
			point_z += front * (0.62 * apron - underturn) *
				(1.0 - silk_geometry_smooth(3.81, 3.916, y));
		}
	}

	if (medial > 0.42 && y > 2.48 && y < SILK_GEOMETRY_MERGED_PELVIS)
	{
		double influence = silk_geometry_smooth(2.48, 2.71, y) *
			silk_geometry_smooth(0.42, 0.70710678118654752440 - 1.0e-8, medial);
		double inner_width;
		double target;
		double upper_x;

		if (!silk_geometry_sample_adductor_width(
				&thigh_arch, y_value, (float)medial, (float)cosine, &inner_width_value))
		{
			return 0;
		}

		inner_width = (double)inner_width_value * (double)side;
		if (!silk_geometry_sample_half_pelvis(
				profiles, y_value, side, (float)sine, (float)cosine, &upper))
		{
			return 0;
		}
		upper_x = (double)upper.x;
		target = inner_width + (upper_x - inner_width) *
			silk_geometry_smooth(3.27, SILK_GEOMETRY_WELDED_HEIGHT, y);
		point_x += influence * (target - point_x);
	}

	if (y > 2.96 && y < 3.62)
	{
		double turn = silk_geometry_smooth(2.96, 3.13, y) *
			(1.0 - silk_geometry_smooth(3.15, 3.61, y));
		double inner = silk_geometry_gaussian(point_x, 0.0, 0.19);
		point_z -= (point_z + 0.034) * turn * inner * 0.33;
	}

	if (!isfinite(point_x) || !isfinite(point_y) || !isfinite(point_z) ||
		fabs(point_x) > (double)FLT_MAX || fabs(point_y) > (double)FLT_MAX ||
		fabs(point_z) > (double)FLT_MAX)
	{
		return 0;
	}

	point.x = (float)point_x;
	point.y = (float)point_y;
	point.z = (float)point_z;
	if (!silk_geometry_valid_point(point))
	{
		return 0;
	}

	*result = point;
	return 1;
}

static int silk_geometry_sample_leg_cut_height(
	const SilkCurveView *leg_opening,
	double theta_radians,
	double *result)
{
	double wrapped_degrees;
	float sample;

	if (leg_opening == NULL || result == NULL || !isfinite(theta_radians))
	{
		return 0;
	}

	wrapped_degrees = atan2(sin(theta_radians), cos(theta_radians)) *
		(180.0 / SILK_GEOMETRY_PI);
	if (!isfinite(wrapped_degrees) || fabs(wrapped_degrees) > (double)FLT_MAX ||
		!silk_geometry_sample_curve(leg_opening, (float)wrapped_degrees, 0u, &sample))
	{
		return 0;
	}

	*result = (double)sample;
	return 1;
}

static int silk_geometry_sample_saddle_floor(
	const SilkCurveView *leg_opening,
	double f,
	double *result)
{
	double theta;

	if (!isfinite(f) || f < 0.0 || f > 1.0)
	{
		return 0;
	}

	theta = 0.75 * SILK_GEOMETRY_PI +
		(SILK_GEOMETRY_TAU - 1.5 * SILK_GEOMETRY_PI) * f;
	return silk_geometry_sample_leg_cut_height(leg_opening, theta, result);
}

static int silk_geometry_record_arch_contour(
	const struct SilkProfileSet *profiles,
	double theta,
	double y,
	SilkArchContourSample *sample)
{
	double u;
	double h;
	double z;
	float v;
	SilkVec3 point;

	if (profiles == NULL || sample == NULL || !isfinite(theta) || !isfinite(y) ||
		fabs(y / SILK_GEOMETRY_TORSO_HEIGHT) > (double)FLT_MAX)
	{
		return 0;
	}

	u = 0.5 + atan2(cos(theta), sin(theta)) / SILK_GEOMETRY_TAU;
	v = (float)(y / SILK_GEOMETRY_TORSO_HEIGHT);
	if (!silk_geometry_sample_thigh_surface(profiles, (float)u, v, 1, &point))
	{
		return 0;
	}

	z = (double)point.z - SILK_GEOMETRY_ARCH_CENTER_Z;
	h = SILK_GEOMETRY_ARCH_CENTER_Y - (double)point.y;
	sample->angle = atan2(z, h);
	sample->radius = hypot(z, h);
	return isfinite(sample->angle) && isfinite(sample->radius);
}

int silk_geometry_prepare_arch_offsets(
	const struct SilkProfileSet *profiles,
	SilkArchOffsetLookup *lookup)
{
	float leg_opening_slopes[SILK_GEOMETRY_LEG_OPENING_POINT_COUNT];
	SilkCurveView leg_opening;
	SilkArchContourSample contour[SILK_GEOMETRY_ARCH_CONTOUR_COUNT];
	SilkArchOffsetLookup temporary_lookup = {0};
	double saddle_floor_start;
	double saddle_floor_end;
	size_t contour_count = 0u;
	size_t index;
	size_t contour_index = 0u;
	double saddle_angle = 0.75 * SILK_GEOMETRY_PI;

	if (profiles == NULL || lookup == NULL)
	{
		return 0;
	}

	if (!silk_geometry_build_curve_slopes(
			silk_geometry_leg_opening_angles,
			silk_geometry_leg_opening_heights,
			SILK_GEOMETRY_LEG_OPENING_POINT_COUNT,
			1u,
			leg_opening_slopes))
	{
		return 0;
	}
	leg_opening_slopes[0] = 0.0f;
	leg_opening_slopes[SILK_GEOMETRY_LEG_OPENING_POINT_COUNT - 1u] = 0.0f;

	leg_opening.landmark_x = silk_geometry_leg_opening_angles;
	leg_opening.values = silk_geometry_leg_opening_heights;
	leg_opening.slopes = leg_opening_slopes;
	leg_opening.point_count = SILK_GEOMETRY_LEG_OPENING_POINT_COUNT;
	leg_opening.column_count = 1u;

	if (!silk_geometry_sample_saddle_floor(&leg_opening, 1.0, &saddle_floor_start) ||
		!silk_geometry_sample_saddle_floor(&leg_opening, 0.0, &saddle_floor_end))
	{
		return 0;
	}

	/* Shared floor endpoints are not appended twice: 81 + 160 + 80 = 321 samples. */
	for (index = 0u; index <= 80u; ++index)
	{
		double t = (double)index / 80.0;
		double y = 3.63 + (saddle_floor_start - 3.63) * t;
		if (!silk_geometry_record_arch_contour(
				profiles, -saddle_angle, y, &contour[contour_count]))
		{
			return 0;
		}
		++contour_count;
	}

	for (index = 1u; index <= 160u; ++index)
	{
		double f = 1.0 - (double)index / 160.0;
		double theta = saddle_angle +
			(SILK_GEOMETRY_TAU - 2.0 * saddle_angle) * f;
		double y;

		if (!silk_geometry_sample_saddle_floor(&leg_opening, f, &y) ||
			!silk_geometry_record_arch_contour(profiles, theta, y, &contour[contour_count]))
		{
			return 0;
		}
		++contour_count;
	}

	for (index = 1u; index <= 80u; ++index)
	{
		double t = (double)index / 80.0;
		double y = saddle_floor_end + (3.63 - saddle_floor_end) * t;
		if (!silk_geometry_record_arch_contour(
				profiles, saddle_angle, y, &contour[contour_count]))
		{
			return 0;
		}
		++contour_count;
	}

	if (contour_count != SILK_GEOMETRY_ARCH_CONTOUR_COUNT)
	{
		return 0;
	}

	for (index = 1u; index < contour_count; ++index)
	{
		if (!(contour[index].angle > contour[index - 1u].angle))
		{
			return 0;
		}
	}

	for (index = 0u; index < SILK_GEOMETRY_ARCH_OFFSET_COUNT; ++index)
	{
		double angle = SILK_GEOMETRY_PI *
			((double)index / (double)SILK_GEOMETRY_ARCH_SAMPLE_COUNT - 0.5);
		double depth = angle >= 0.0 ? 0.454 : 0.496;
		double target_radius = 1.0 / hypot(cos(angle) / 0.396, sin(angle) / depth);
		double interval;
		double t;
		double old_radius;

		while (contour_index < contour_count - 2u &&
			angle > contour[contour_index + 1u].angle)
		{
			++contour_index;
		}

		interval = contour[contour_index + 1u].angle - contour[contour_index].angle;
		if (!(interval > 0.0) || !isfinite(interval))
		{
			return 0;
		}

		t = (angle - contour[contour_index].angle) / interval;
		if (t < 0.0)
		{
			t = 0.0;
		}
		else if (t > 1.0)
		{
			t = 1.0;
		}

		old_radius = contour[contour_index].radius +
			(contour[contour_index + 1u].radius - contour[contour_index].radius) * t;
		temporary_lookup.offsets[index] = target_radius - old_radius;
		if (!isfinite(temporary_lookup.offsets[index]))
		{
			return 0;
		}
	}

	temporary_lookup.initialized = 1;
	*lookup = temporary_lookup;
	return 1;
}

int silk_geometry_sample_arch_offset(
	const SilkArchOffsetLookup *lookup,
	float angle_radians,
	float *result)
{
	double coordinate;
	double sampled_offset;
	size_t lower_index;
	double t;

	if (lookup == NULL || result == NULL || lookup->initialized != 1 ||
		!silk_math_is_finite_float(angle_radians))
	{
		return 0;
	}

	coordinate = ((double)angle_radians / SILK_GEOMETRY_PI + 0.5) *
		(double)SILK_GEOMETRY_ARCH_SAMPLE_COUNT;
	if (coordinate < 0.0)
	{
		coordinate = 0.0;
	}
	else if (coordinate > (double)SILK_GEOMETRY_ARCH_SAMPLE_COUNT - 1.0e-5)
	{
		coordinate = (double)SILK_GEOMETRY_ARCH_SAMPLE_COUNT - 1.0e-5;
	}

	lower_index = (size_t)floor(coordinate);
	t = coordinate - (double)lower_index;
	sampled_offset = lookup->offsets[lower_index] +
		(lookup->offsets[lower_index + 1u] - lookup->offsets[lower_index]) * t;
	if (!isfinite(sampled_offset) ||
		sampled_offset > (double)FLT_MAX || sampled_offset < -(double)FLT_MAX)
	{
		return 0;
	}

	*result = (float)sampled_offset;
	return silk_math_is_finite_float(*result);
}


static double silk_geometry_stance_height(double y, int side)
{
	if (side < 0)
	{
		return 0.018 * (1.0 - silk_geometry_smooth(2.76, 3.19, y));
	}

	return 0.0;
}

static double silk_geometry_gluteal_fold(double absolute_x)
{
	double delta = absolute_x - 0.275;
	return 3.008 + 0.72 * delta * delta +
		0.035 * silk_geometry_gaussian(absolute_x, 0.0, 0.11);
}

static double silk_geometry_inguinal_recess(double x, double y)
{
	double absolute_x = fabs(x);
	double height = 3.14 + 1.34 * absolute_x - 0.52 * absolute_x * absolute_x;
	double reach = silk_geometry_smooth(0.042, 0.17, absolute_x) *
		(1.0 - silk_geometry_smooth(0.53, 0.76, absolute_x));
	double width = 0.080 + 0.044 * absolute_x;

	return 0.048 * reach * silk_geometry_gaussian(y, height, width) *
		(1.0 - silk_geometry_smooth(3.83, 3.916, y));
}

int silk_geometry_sample_leg_point(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	float u,
	float v,
	int side,
	float gap,
	SilkVec3 *result)
{
	SilkCurveView leg_curve;
	SilkCurveView seat_curve;
	SilkLegCenter center;
	SilkVec3 thigh_point;
	SilkVec3 point;
	float y_value;
	double y;
	double angle;
	double sine;
	double cosine;
	double point_x;
	double point_y;
	double point_z;

	if (profiles == NULL || arch_offsets == NULL || result == NULL ||
		!silk_math_is_finite_float(u) || !silk_math_is_finite_float(v) ||
		!silk_math_is_finite_float(gap) || (side != -1 && side != 1))
	{
		return 0;
	}

	y = (double)v * SILK_GEOMETRY_TORSO_HEIGHT;
	if (!isfinite(y) || fabs(y) > (double)FLT_MAX)
	{
		return 0;
	}
	y_value = (float)y;
	angle = ((double)u - 0.5) * SILK_GEOMETRY_TAU;
	sine = sin(angle);
	cosine = cos(angle);
	if (!isfinite(sine) || !isfinite(cosine) ||
		!silk_geometry_sample_thigh_surface(profiles, u, v, side, &thigh_point))
	{
		return 0;
	}

	point_x = (double)thigh_point.x;
	point_y = (double)thigh_point.y;
	point_z = (double)thigh_point.z;

	if (fabs(point_x) < 0.33 && y > 2.96 && y < SILK_GEOMETRY_ARCH_CENTER_Y)
	{
		double arch_height = SILK_GEOMETRY_ARCH_CENTER_Y - point_y;
		double arch_depth = point_z - SILK_GEOMETRY_ARCH_CENTER_Z;
		double radius = hypot(arch_height, arch_depth);
		double arch_angle = atan2(arch_depth, arch_height);
		double influence;
		float offset;

		if (!(radius > DBL_MIN) || !isfinite(arch_angle) ||
			!silk_geometry_sample_arch_offset(arch_offsets, (float)arch_angle, &offset))
		{
			return 0;
		}

		influence = (1.0 - silk_geometry_smooth(0.085, 0.33, fabs(point_x))) *
			silk_geometry_smooth(2.96, 3.12, y) *
			(1.0 - silk_geometry_smooth(3.43, SILK_GEOMETRY_ARCH_CENTER_Y, y));
		point_y -= (double)offset * influence * arch_height / radius;
		point_z += (double)offset * influence * arch_depth / radius;
	}

	if (y > 2.94 && y < SILK_GEOMETRY_TORSO_HEIGHT)
	{
		double absolute_x = fabs(point_x);
		double section_height = point_y;
		double front = silk_geometry_smooth(0.20, 0.68, cosine) *
			silk_geometry_smooth(0.043, 0.12, absolute_x) *
			(1.0 - silk_geometry_smooth(0.34, 0.55, absolute_x)) *
			silk_geometry_smooth(3.04, 3.18, section_height) *
			(1.0 - silk_geometry_smooth(3.38, 3.60, section_height));

		if (front > 0.0)
		{
			float half_width_value;
			float half_depth_value;
			double delta_x;
			double delta_height;
			double thigh;
			double belly;
			double overlap;
			double skin;

			if (!silk_profile_get_leg_curve(profiles, &leg_curve) ||
				!silk_geometry_sample_curve(
					&leg_curve, y_value, SILK_LEG_PROFILE_HALF_WIDTH, &half_width_value) ||
				!silk_geometry_sample_half_depth(profiles, y_value, &half_depth_value) ||
				!silk_geometry_sample_leg_center(profiles, y_value, side, &center) ||
				!(half_width_value > 0.0f))
			{
				return 0;
			}

			delta_x = (point_x - (double)center.x) / (double)half_width_value;
			delta_height = (section_height - SILK_GEOMETRY_ARCH_CENTER_Y) / 0.396;
			thigh = (double)center.z + (double)half_depth_value *
				sqrt(fmax(0.0, 1.0 - delta_x * delta_x));
			belly = SILK_GEOMETRY_ARCH_CENTER_Z + 0.454 *
				sqrt(fmax(0.0, 1.0 - delta_height * delta_height)) -
				0.13 * absolute_x * absolute_x;
			overlap = fmax(0.0, 0.072 - fabs(thigh - belly));
			skin = fmax(thigh, belly) + overlap * overlap / (4.0 * 0.072);
			point_z += 0.82 * front * (skin - point_z);
		}

		point_z -= silk_geometry_smooth(0.045, 0.27, point_z) *
			silk_geometry_inguinal_recess(point_x, section_height);

		{
			double under_seam = (1.0 - silk_geometry_smooth(0.060, 0.205, absolute_x)) *
				(1.0 - silk_geometry_smooth(3.28, 3.50, section_height));
			double rear = (1.0 - under_seam) *
				silk_geometry_smooth(0.23, 0.68, -cosine) *
				silk_geometry_smooth(2.99, 3.19, section_height) *
				(1.0 - silk_geometry_smooth(3.79, SILK_GEOMETRY_TORSO_HEIGHT, section_height)) *
				(1.0 - silk_geometry_smooth(0.47, 0.69, absolute_x));

			if (rear > 0.0)
			{
				double section_y = section_height -
					(silk_geometry_gluteal_fold(absolute_x) - 3.008) *
					(1.0 - silk_geometry_smooth(3.18, 3.49, section_height));
				float peak_value;
				float inset_value;
				float breadth_value;
				double medial;
				double target;

				if (!isfinite(section_y) || fabs(section_y) > (double)FLT_MAX ||
					!silk_profile_get_seat_curve(profiles, &seat_curve) ||
					!silk_geometry_sample_curve(
						&seat_curve, (float)section_y, SILK_SEAT_PROFILE_PEAK, &peak_value) ||
					!silk_geometry_sample_curve(
						&seat_curve, (float)section_y, SILK_SEAT_PROFILE_INSET, &inset_value) ||
					!silk_geometry_sample_curve(
						&seat_curve, (float)section_y, SILK_SEAT_PROFILE_BREADTH, &breadth_value) ||
					!(breadth_value > 0.0f))
				{
					return 0;
				}

				medial = 0.60 * exp(-pow(absolute_x / (0.64 * (double)breadth_value), 1.55)) +
					0.40 * pow(fmax(0.0, 1.0 - absolute_x / 0.33), 2.0);
				target = -(double)peak_value + (double)inset_value * medial +
					0.91 * pow(fmax(0.0, absolute_x - 0.30), 2.0);
				point_z += rear * (target - point_z);
			}
		}
	}

	if (y > 2.84 && y < 3.42 && point_z < -0.12)
	{
		double absolute_x = fabs(point_x);
		double fold_y = silk_geometry_gluteal_fold(absolute_x);
		double span = silk_geometry_smooth(0.004, 0.08, absolute_x) *
			(1.0 - silk_geometry_smooth(0.44, 0.72, absolute_x));
		double back = silk_geometry_smooth(0.18, 0.76, -cosine);
		double turn = 0.016 * silk_geometry_gaussian(point_y, fold_y - 0.007, 0.050) -
			0.009 * silk_geometry_gaussian(point_y, fold_y + 0.095, 0.112);

		point_z += span * back * turn *
			silk_geometry_smooth(2.84, 2.96, y) *
			(1.0 - silk_geometry_smooth(3.23, 3.42, y));
	}

	if (gap != 0.0f)
	{
		double medial = -sine * (double)side;
		double sewn;
		double delta_x;
		double delta_z;
		double radius;

		if (!silk_geometry_sample_leg_center(profiles, y_value, side, &center))
		{
			return 0;
		}

		sewn = fmax(
			silk_geometry_smooth(3.18, SILK_GEOMETRY_MERGED_PELVIS, y),
			silk_geometry_smooth(3.03, 3.31, y) *
				silk_geometry_smooth(0.70, 0.96, medial));
		delta_x = point_x - (double)center.x * (1.0 - sewn);
		delta_z = point_z - (double)center.z;
		radius = hypot(delta_x, delta_z);
		if (radius == 0.0)
		{
			radius = 1.0;
		}
		if (!isfinite(radius))
		{
			return 0;
		}

		point_x += (double)gap * delta_x / radius;
		point_z += (double)gap * delta_z / radius;
	}

	if (!isfinite(point_x) || !isfinite(point_y) || !isfinite(point_z) ||
		fabs(point_x) > (double)FLT_MAX || fabs(point_y) > (double)FLT_MAX ||
		fabs(point_z) > (double)FLT_MAX)
	{
		return 0;
	}

	point.x = (float)point_x;
	point.y = (float)point_y;
	point.z = (float)point_z;
	if (!silk_geometry_valid_point(point))
	{
		return 0;
	}

	*result = point;
	return 1;
}

int silk_geometry_sample_leg_section_point(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	float u,
	float y,
	int side,
	float gap,
	SilkVec3 *result)
{
	SilkVec3 point;
	double section_parameter;
	double section_height;
	unsigned int iteration;

	if (profiles == NULL || arch_offsets == NULL || result == NULL ||
		!silk_math_is_finite_float(u) || !silk_math_is_finite_float(y) ||
		!silk_math_is_finite_float(gap) || (side != -1 && side != 1))
	{
		return 0;
	}

	section_height = (double)y - silk_geometry_stance_height((double)y, side);
	if (section_height < 0.0)
	{
		section_height = 0.0;
	}
	else if (section_height > SILK_GEOMETRY_TORSO_HEIGHT)
	{
		section_height = SILK_GEOMETRY_TORSO_HEIGHT;
	}

	section_parameter = section_height / SILK_GEOMETRY_TORSO_HEIGHT;
	if (!silk_geometry_sample_leg_point(
			profiles, arch_offsets, u, (float)section_parameter, side, gap, &point))
	{
		return 0;
	}

	for (iteration = 0u; iteration < 6u; ++iteration)
	{
		double error = (double)y - (double)point.y;
		double next_height;

		if (fabs(error) <= 0.0001)
		{
			break;
		}

		next_height = section_height + error;
		if (next_height < 0.0)
		{
			next_height = 0.0;
		}
		else if (next_height > SILK_GEOMETRY_TORSO_HEIGHT)
		{
			next_height = SILK_GEOMETRY_TORSO_HEIGHT;
		}
		if (next_height == section_height)
		{
			break;
		}

		section_height = next_height;
		section_parameter = section_height / SILK_GEOMETRY_TORSO_HEIGHT;
		if (!silk_geometry_sample_leg_point(
				profiles, arch_offsets, u, (float)section_parameter, side, gap, &point))
		{
			return 0;
		}
	}

	*result = point;
	return 1;
}


static int silk_geometry_leg_colliders_is_empty(const SilkLegColliders *colliders)
{
	size_t leg_index;

	if (colliders == NULL || colliders->initialized != 0)
	{
		return 0;
	}

	for (leg_index = 0u; leg_index < 2u; ++leg_index)
	{
		const SilkLegCollider *leg = &colliders->legs[leg_index];

		if (leg->rows != NULL || leg->row_count != 0u ||
			leg->pose_amount != 0.0f || leg->side != 0 || leg->initialized != 0)
		{
			return 0;
		}
	}

	return 1;
}


static int silk_geometry_build_leg_collider(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	const SilkCurveView *leg_curve,
	int side,
	SilkLegCollider *result)
{
	SilkLegCollider temporary = {0};
	size_t row_index;

	if (profiles == NULL || profiles->initialized != 1 ||
		arch_offsets == NULL || arch_offsets->initialized != 1 ||
		leg_curve == NULL || result == NULL ||
		(side != -1 && side != 1))
	{
		return 0;
	}

	temporary.rows = (SilkLegColliderRow *)calloc(
		(size_t)SILK_GEOMETRY_LEG_COLLIDER_ROW_COUNT,
		sizeof(*temporary.rows));
	if (temporary.rows == NULL)
	{
		return 0;
	}

	for (row_index = 0u; row_index < (size_t)SILK_GEOMETRY_LEG_COLLIDER_ROW_COUNT; ++row_index)
	{
		SilkLegColliderRow *row = &temporary.rows[row_index];
		SilkLegCenter center;
		SilkVec3 pose_travel = {0.0f, 0.0f, 0.0f};
		double raw_angles[SILK_GEOMETRY_LEG_COLLIDER_ANGLE_COUNT];
		double raw_radii[SILK_GEOMETRY_LEG_COLLIDER_ANGLE_COUNT];
		double source_y =
			(double)row_index * SILK_GEOMETRY_TORSO_HEIGHT /
			(double)SILK_GEOMETRY_LEG_COLLIDER_ROW_INTERVALS;
		double skin_y;
		double maximum_radius = 0.0;
		size_t sample_index;
		size_t angle_index;

		if (!silk_geometry_sample_leg_pose_travel_at_height(
				profiles, leg_curve, source_y, side, &center, &pose_travel))
		{
			free(temporary.rows);
			return 0;
		}

		row->center_x = center.x;
		row->center_z = center.z;
		row->bind_center_x = center.x;
		row->bind_center_z = center.z;

		row->pose_travel_x = pose_travel.x;
		row->pose_travel_z = pose_travel.z;
		skin_y = source_y + silk_geometry_stance_height(source_y, side);
		if (!isfinite(skin_y) ||
			!silk_math_is_finite_float(row->pose_travel_x) ||
			!silk_math_is_finite_float(row->pose_travel_z))
		{
			free(temporary.rows);
			return 0;
		}

		for (sample_index = 0u;
			sample_index < (size_t)SILK_GEOMETRY_LEG_COLLIDER_ANGLE_COUNT;
			++sample_index)
		{
			SilkVec3 point;
			double delta_x;
			double delta_z;
			double angle;
			double radius;
			float parameter = (float)sample_index /
				(float)SILK_GEOMETRY_LEG_COLLIDER_ANGLE_INTERVALS;

			if (!silk_geometry_sample_leg_section_point(
					profiles, arch_offsets, parameter, (float)skin_y, side, 0.0f, &point))
			{
				free(temporary.rows);
				return 0;
			}

			delta_x = (double)point.x - (double)center.x;
			delta_z = (double)point.z - (double)center.z;
			angle = atan2(delta_x, delta_z) / SILK_GEOMETRY_TAU + 0.5;
			if (sample_index != 0u)
			{
				while (angle < raw_angles[sample_index - 1u] - 1.0e-7)
				{
					angle += 1.0;
				}
			}
			radius = hypot(delta_x, delta_z);
			if (!isfinite(angle) || !isfinite(radius) ||
				radius > (double)FLT_MAX || radius < 0.0)
			{
				free(temporary.rows);
				return 0;
			}

			raw_angles[sample_index] = angle;
			raw_radii[sample_index] = radius;
		}

		for (angle_index = 0u;
			angle_index < (size_t)SILK_GEOMETRY_LEG_COLLIDER_ANGLE_COUNT;
			++angle_index)
		{
			double target = (double)angle_index /
				(double)SILK_GEOMETRY_LEG_COLLIDER_ANGLE_INTERVALS;
			size_t lower_sample = 0u;
			double interval;
			double interpolation;
			double radius;

			target += ceil(raw_angles[0] - target - 1.0e-8);
			while (lower_sample + 1u <
				(size_t)SILK_GEOMETRY_LEG_COLLIDER_ANGLE_INTERVALS &&
				raw_angles[lower_sample + 1u] < target)
			{
				++lower_sample;
			}

			interval = fmax(
				1.0e-7, raw_angles[lower_sample + 1u] - raw_angles[lower_sample]);
			interpolation = (target - raw_angles[lower_sample]) / interval;
			interpolation = fmin(1.0, fmax(0.0, interpolation));
			radius = raw_radii[lower_sample] +
				(raw_radii[lower_sample + 1u] - raw_radii[lower_sample]) *
				interpolation;
			if (!isfinite(radius) || radius < 0.0 || radius > (double)FLT_MAX)
			{
				free(temporary.rows);
				return 0;
			}

			row->radial[angle_index] = (float)radius;
			if (!silk_math_is_finite_float(row->radial[angle_index]))
			{
				free(temporary.rows);
				return 0;
			}
			if ((double)row->radial[angle_index] > maximum_radius)
			{
				maximum_radius = (double)row->radial[angle_index];
			}
		}

		row->bound = (float)(maximum_radius +
			(double)SILK_GEOMETRY_LEG_COLLIDER_BOUND_PADDING);
		if (!silk_math_is_finite_float(row->bound) ||
			!silk_math_is_finite_float(row->center_x) ||
			!silk_math_is_finite_float(row->center_z))
		{
			free(temporary.rows);
			return 0;
		}
	}

	temporary.row_count = (size_t)SILK_GEOMETRY_LEG_COLLIDER_ROW_COUNT;
	temporary.pose_amount = 0.0f;
	temporary.side = side;
	temporary.initialized = 1;
	*result = temporary;
	return 1;
}


typedef struct SilkGeometryLegColliderBuildContext
{
	const struct SilkProfileSet *profiles;
	const SilkArchOffsetLookup *arch_offsets;
	const SilkCurveView *leg_curve;
	SilkLegColliders *result;
} SilkGeometryLegColliderBuildContext;

static int silk_geometry_build_leg_collider_range(
	void *opaque,
	size_t begin,
	size_t end)
{
	static const int sides[2] = {-1, 1};
	SilkGeometryLegColliderBuildContext *context =
		(SilkGeometryLegColliderBuildContext *)opaque;
	size_t side_index;

	if (context == NULL || context->profiles == NULL ||
		context->arch_offsets == NULL || context->leg_curve == NULL ||
		context->result == NULL || end > 2u || begin > end)
		return 0;

	for (side_index = begin; side_index < end; ++side_index)
		if (!silk_geometry_build_leg_collider(
				context->profiles, context->arch_offsets, context->leg_curve,
				sides[side_index], &context->result->legs[side_index]))
			return 0;
	return 1;
}

int silk_geometry_build_leg_colliders(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	SilkLegColliders *result)
{
	SilkLegColliders temporary = {0};
	SilkCurveView leg_curve;

	if (profiles == NULL || profiles->initialized != 1 ||
		arch_offsets == NULL || arch_offsets->initialized != 1 ||
		!silk_geometry_leg_colliders_is_empty(result) ||
		!silk_profile_get_leg_curve(profiles, &leg_curve))
	{
		return 0;
	}

	{
		SilkGeometryLegColliderBuildContext context;
		context.profiles = profiles;
		context.arch_offsets = arch_offsets;
		context.leg_curve = &leg_curve;
		context.result = &temporary;
		if (!silk_jobs_parallel_for(
				2u, 1u, silk_geometry_build_leg_collider_range, &context))
		{
			free(temporary.legs[0].rows);
			free(temporary.legs[1].rows);
			return 0;
		}
	}

	temporary.initialized = 1;
	*result = temporary;
	return 1;
}


static const SilkLegCollider *silk_geometry_get_leg_collider(
	const SilkLegColliders *colliders,
	int side)
{
	const SilkLegCollider *leg;

	if (colliders == NULL || colliders->initialized != 1 ||
		(side != -1 && side != 1))
	{
		return NULL;
	}

	leg = &colliders->legs[side < 0 ? 0u : 1u];
	if (leg->initialized != 1 || leg->side != side ||
		leg->rows == NULL ||
		leg->row_count != (size_t)SILK_GEOMETRY_LEG_COLLIDER_ROW_COUNT)
	{
		return NULL;
	}

	return leg;
}


static int silk_geometry_get_leg_collider_height_rows(
	const SilkLegColliders *colliders,
	int side,
	float y,
	const SilkLegColliderRow **lower_row,
	const SilkLegColliderRow **upper_row,
	double *row_fraction)
{
	const SilkLegCollider *leg = silk_geometry_get_leg_collider(colliders, side);
	double height_coordinate;
	size_t lower_row_index;
	double fraction;

	if (leg == NULL || lower_row == NULL || upper_row == NULL ||
		row_fraction == NULL || !silk_math_is_finite_float(y))
	{
		return 0;
	}

	height_coordinate =
		((double)y - silk_geometry_stance_height((double)y, side)) /
		SILK_GEOMETRY_TORSO_HEIGHT *
		(double)SILK_GEOMETRY_LEG_COLLIDER_ROW_INTERVALS;
	height_coordinate = fmin(
		(double)SILK_GEOMETRY_LEG_COLLIDER_ROW_INTERVALS - 1.0e-5,
		fmax(0.0, height_coordinate));
	lower_row_index = (size_t)floor(height_coordinate);
	fraction = height_coordinate - (double)lower_row_index;

	*lower_row = &leg->rows[lower_row_index];
	*upper_row = &leg->rows[lower_row_index + 1u];
	*row_fraction = fraction;
	return 1;
}


int silk_geometry_sample_leg_collider_broadphase(
	const SilkLegColliders *colliders,
	int side,
	float y,
	SilkLegColliderBroadphase *result)
{
	const SilkLegColliderRow *lower_row;
	const SilkLegColliderRow *upper_row;
	SilkLegColliderBroadphase sample;
	double row_fraction;

	if (result == NULL ||
		!silk_geometry_get_leg_collider_height_rows(
			colliders, side, y, &lower_row, &upper_row, &row_fraction) ||
		!silk_math_is_finite_float(lower_row->center_x) ||
		!silk_math_is_finite_float(lower_row->center_z) ||
		!silk_math_is_finite_float(upper_row->center_x) ||
		!silk_math_is_finite_float(upper_row->center_z) ||
		!silk_math_is_finite_float(lower_row->bound) ||
		!silk_math_is_finite_float(upper_row->bound) ||
		lower_row->bound < 0.0f || upper_row->bound < 0.0f)
	{
		return 0;
	}

	sample.center_x = (float)(
		(double)lower_row->center_x +
		((double)upper_row->center_x - (double)lower_row->center_x) * row_fraction);
	sample.center_z = (float)(
		(double)lower_row->center_z +
		((double)upper_row->center_z - (double)lower_row->center_z) * row_fraction);
	sample.radial_bound = fmaxf(lower_row->bound, upper_row->bound);
	if (!silk_math_is_finite_float(sample.center_x) ||
		!silk_math_is_finite_float(sample.center_z) ||
		!silk_math_is_finite_float(sample.radial_bound))
	{
		return 0;
	}

	*result = sample;
	return 1;
}


int silk_geometry_sample_leg_collider(
	const SilkLegColliders *colliders,
	int side,
	float y,
	float direction_x,
	float direction_z,
	int peer,
	SilkLegColliderSample *result)
{
	const SilkLegColliderRow *lower_row;
	const SilkLegColliderRow *upper_row;
	SilkLegColliderSample sample;
	double angle_coordinate;
	double angle_fraction;
	double row_fraction;
	double lower_radius;
	double upper_radius;
	double radius;
	size_t lower_angle_index;

	if (result == NULL ||
		!silk_math_is_finite_float(direction_x) ||
		!silk_math_is_finite_float(direction_z) ||
		(peer != 0 && peer != 1) ||
		!silk_geometry_get_leg_collider_height_rows(
			colliders, side, y, &lower_row, &upper_row, &row_fraction))
	{
		return 0;
	}

	/*
	 * Match JavaScript Math.atan2 for signed-zero directions as well as
	 * ordinary vectors: (+0,-0) maps to +pi and (-0,-0) maps to -pi.
	 */
	if (direction_x == 0.0f && direction_z == 0.0f)
	{
		if (signbit(direction_z))
		{
			angle_coordinate = signbit(direction_x) ? 0.0 :
				(double)SILK_GEOMETRY_LEG_COLLIDER_ANGLE_INTERVALS;
		}
		else
		{
			angle_coordinate =
				(double)SILK_GEOMETRY_LEG_COLLIDER_ANGLE_INTERVALS * 0.5;
		}
	}
	else
	{
		angle_coordinate =
			(atan2((double)direction_x, (double)direction_z) /
				SILK_GEOMETRY_TAU + 0.5) *
			(double)SILK_GEOMETRY_LEG_COLLIDER_ANGLE_INTERVALS;
	}
	angle_coordinate = fmin(
		(double)SILK_GEOMETRY_LEG_COLLIDER_ANGLE_INTERVALS,
		fmax(0.0, angle_coordinate));
	lower_angle_index = (size_t)floor(angle_coordinate);
	if (lower_angle_index >=
		(size_t)SILK_GEOMETRY_LEG_COLLIDER_ANGLE_INTERVALS)
	{
		lower_angle_index =
			(size_t)SILK_GEOMETRY_LEG_COLLIDER_ANGLE_INTERVALS - 1u;
	}
	angle_fraction = angle_coordinate - (double)lower_angle_index;

	if (!silk_math_is_finite_float(lower_row->center_x) ||
		!silk_math_is_finite_float(lower_row->center_z) ||
		!silk_math_is_finite_float(upper_row->center_x) ||
		!silk_math_is_finite_float(upper_row->center_z) ||
		!silk_math_is_finite_float(lower_row->bound) ||
		!silk_math_is_finite_float(upper_row->bound) ||
		lower_row->bound < 0.0f || upper_row->bound < 0.0f ||
		!silk_math_is_finite_float(lower_row->radial[lower_angle_index]) ||
		!silk_math_is_finite_float(lower_row->radial[lower_angle_index + 1u]) ||
		!silk_math_is_finite_float(upper_row->radial[lower_angle_index]) ||
		!silk_math_is_finite_float(upper_row->radial[lower_angle_index + 1u]) ||
		lower_row->radial[lower_angle_index] < 0.0f ||
		lower_row->radial[lower_angle_index + 1u] < 0.0f ||
		upper_row->radial[lower_angle_index] < 0.0f ||
		upper_row->radial[lower_angle_index + 1u] < 0.0f)
	{
		return 0;
	}

	lower_radius = (double)lower_row->radial[lower_angle_index] +
		((double)lower_row->radial[lower_angle_index + 1u] -
			(double)lower_row->radial[lower_angle_index]) * angle_fraction;
	upper_radius = (double)upper_row->radial[lower_angle_index] +
		((double)upper_row->radial[lower_angle_index + 1u] -
			(double)upper_row->radial[lower_angle_index]) * angle_fraction;
	radius = lower_radius + (upper_radius - lower_radius) * row_fraction +
		(peer ? (double)SILK_GEOMETRY_LEG_COLLIDER_PEER_PADDING :
			(double)SILK_GEOMETRY_LEG_COLLIDER_OWN_PADDING);
	sample.center_x = (float)(
		(double)lower_row->center_x +
		((double)upper_row->center_x - (double)lower_row->center_x) * row_fraction);
	sample.center_z = (float)(
		(double)lower_row->center_z +
		((double)upper_row->center_z - (double)lower_row->center_z) * row_fraction);
	sample.surface_radius = (float)radius;
	sample.broadphase_bound = fmaxf(lower_row->bound, upper_row->bound);
	if (!silk_math_is_finite_float(sample.center_x) ||
		!silk_math_is_finite_float(sample.center_z) ||
		!silk_math_is_finite_float(sample.surface_radius) ||
		!silk_math_is_finite_float(sample.broadphase_bound) ||
		sample.surface_radius < 0.0f)
	{
		return 0;
	}

	*result = sample;
	return 1;
}


int silk_geometry_update_leg_collider_pose(
	SilkLegColliders *colliders,
	int side,
	float pose_amount)
{
	SilkLegCollider *leg;
	size_t row_index;

	if (colliders == NULL || colliders->initialized != 1 ||
		(side != -1 && side != 1) ||
		!silk_math_is_finite_float(pose_amount) ||
		pose_amount < 0.0f || pose_amount > 1.0f)
	{
		return 0;
	}

	leg = &colliders->legs[side < 0 ? 0u : 1u];
	if (leg->initialized != 1 || leg->side != side ||
		leg->rows == NULL ||
		leg->row_count != (size_t)SILK_GEOMETRY_LEG_COLLIDER_ROW_COUNT)
	{
		return 0;
	}

	for (row_index = 0u; row_index < leg->row_count; ++row_index)
	{
		const SilkLegColliderRow *row = &leg->rows[row_index];
		double center_x =
			(double)row->bind_center_x + (double)row->pose_travel_x * (double)pose_amount;
		double center_z =
			(double)row->bind_center_z + (double)row->pose_travel_z * (double)pose_amount;

		if (!silk_math_is_finite_float(row->bind_center_x) ||
			!silk_math_is_finite_float(row->bind_center_z) ||
			!silk_math_is_finite_float(row->pose_travel_x) ||
			!silk_math_is_finite_float(row->pose_travel_z) ||
			!isfinite(center_x) || !isfinite(center_z) ||
			fabs(center_x) > (double)FLT_MAX || fabs(center_z) > (double)FLT_MAX)
		{
			return 0;
		}
	}

	for (row_index = 0u; row_index < leg->row_count; ++row_index)
	{
		SilkLegColliderRow *row = &leg->rows[row_index];
		row->center_x = row->bind_center_x + row->pose_travel_x * pose_amount;
		row->center_z = row->bind_center_z + row->pose_travel_z * pose_amount;
	}
	leg->pose_amount = pose_amount;
	return 1;
}


void silk_geometry_destroy_leg_colliders(SilkLegColliders *colliders)
{
	if (colliders == NULL)
	{
		return;
	}

	free(colliders->legs[0].rows);
	free(colliders->legs[1].rows);
	memset(colliders, 0, sizeof(*colliders));
}


/* The values below are source-derived from silk.html's createLeg/grid path. */
static int silk_geometry_mesh_is_empty(const SilkGeometryMesh *mesh)
{
	return mesh != NULL &&
		mesh->positions == NULL &&
		mesh->normals == NULL &&
		mesh->uvs == NULL &&
		mesh->indices == NULL &&
		mesh->vertex_count == 0u &&
		mesh->index_count == 0u &&
		mesh->bounds_center.x == 0.0f &&
		mesh->bounds_center.y == 0.0f &&
		mesh->bounds_center.z == 0.0f &&
		mesh->bounds_radius == 0.0f &&
		mesh->side == 0;
}

void silk_geometry_destroy_mesh(SilkGeometryMesh *mesh)
{
	if (mesh == NULL)
	{
		return;
	}

	free(mesh->positions);
	free(mesh->normals);
	free(mesh->uvs);
	free(mesh->indices);
	memset(mesh, 0, sizeof(*mesh));
}

static int silk_geometry_sample_leg_course_offset(
	const SilkCurveView *leg_opening,
	double theta,
	double *result)
{
	double angle;
	double endpoint;
	double sample_angle;
	double cut_height;
	double offset;

	if (leg_opening == NULL || result == NULL || !isfinite(theta))
	{
		return 0;
	}

	angle = fabs(theta);
	endpoint = theta < 0.0 ? -0.75 * SILK_GEOMETRY_PI :
		(theta > 0.0 ? 0.75 * SILK_GEOMETRY_PI : 0.0);
	sample_angle = angle < 0.75 * SILK_GEOMETRY_PI ? endpoint : theta;
	if (!silk_geometry_sample_leg_cut_height(leg_opening, sample_angle, &cut_height))
	{
		return 0;
	}

	offset = silk_geometry_smooth(
		0.75 * SILK_GEOMETRY_PI - 0.30,
		0.75 * SILK_GEOMETRY_PI,
		angle) *
		(cut_height -
			((double)SILK_GEOMETRY_LEG_SADDLE_START_ROW *
				SILK_GEOMETRY_TORSO_HEIGHT /
				(double)SILK_GEOMETRY_LEG_GRID_ROWS));
	if (!isfinite(offset))
	{
		return 0;
	}

	*result = offset;
	return 1;
}

int silk_geometry_prepare_tights_course_map(SilkTightsCourseMap *map)
{
	SilkTightsCourseMap temporary_map = {0};

	if (map == NULL ||
		!silk_geometry_build_curve_slopes(
			silk_geometry_leg_opening_angles,
			silk_geometry_leg_opening_heights,
			SILK_GEOMETRY_LEG_OPENING_POINT_COUNT,
			1u,
			temporary_map.opening_slopes))
	{
		return 0;
	}

	temporary_map.opening_slopes[0] = 0.0f;
	temporary_map.opening_slopes[SILK_GEOMETRY_LEG_OPENING_POINT_COUNT - 1u] = 0.0f;
	temporary_map.initialized = 1;
	*map = temporary_map;
	return 1;
}

int silk_geometry_sample_tights_course(
	const SilkTightsCourseMap *map,
	float u,
	float v,
	int side,
	SilkTightsCourse *result)
{
	SilkCurveView leg_opening;
	SilkTightsCourse temporary_result;
	double angle;
	double theta;
	double course_offset;
	double base_height;
	double saddle_course;
	double corrected_height;
	double height;

	if (map == NULL || map->initialized != 1 || result == NULL ||
		!silk_math_is_finite_float(u) || !silk_math_is_finite_float(v) ||
		u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f || (side != -1 && side != 1))
	{
		return 0;
	}

	leg_opening.landmark_x = silk_geometry_leg_opening_angles;
	leg_opening.values = silk_geometry_leg_opening_heights;
	leg_opening.slopes = map->opening_slopes;
	leg_opening.point_count = SILK_GEOMETRY_LEG_OPENING_POINT_COUNT;
	leg_opening.column_count = 1u;

	angle = ((double)u - 0.5) * SILK_GEOMETRY_TAU;
	theta = atan2(cos(angle), (double)side * sin(angle));
	if (!isfinite(theta) ||
		!silk_geometry_sample_leg_course_offset(&leg_opening, theta, &course_offset))
	{
		return 0;
	}

	base_height = (double)v * SILK_GEOMETRY_TORSO_HEIGHT;
	saddle_course =
		(double)SILK_GEOMETRY_LEG_SADDLE_START_ROW *
		SILK_GEOMETRY_TORSO_HEIGHT /
		(double)SILK_GEOMETRY_LEG_GRID_ROWS;
	corrected_height = base_height + course_offset *
		(1.0 - silk_geometry_smooth(0.0, 0.19, fabs(base_height - saddle_course)));
	height = corrected_height +
		(SILK_GEOMETRY_TIGHTS_TOP - SILK_GEOMETRY_TORSO_HEIGHT) *
		silk_geometry_smooth(3.49, SILK_GEOMETRY_TORSO_HEIGHT, corrected_height);

	if (!isfinite(height) || fabs(theta) > (double)FLT_MAX ||
		fabs(course_offset) > (double)FLT_MAX || fabs(height) > (double)FLT_MAX)
	{
		return 0;
	}

	temporary_result.theta_radians = (float)theta;
	temporary_result.course_offset = (float)course_offset;
	temporary_result.height = (float)height;
	if (!silk_math_is_finite_float(temporary_result.theta_radians) ||
		!silk_math_is_finite_float(temporary_result.course_offset) ||
		!silk_math_is_finite_float(temporary_result.height))
	{
		return 0;
	}

	*result = temporary_result;
	return 1;
}

static int silk_geometry_sample_tights_form(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	double theta,
	double y,
	int side,
	SilkVec3 *result)
{
	double phi;
	double sin_angle;
	double cos_angle;
	double u;
	SilkTorsoSection section;

	if (profiles == NULL || arch_offsets == NULL || result == NULL ||
		!isfinite(theta) || !isfinite(y) ||
		(side != -1 && side != 1) || fabs(y) > (double)FLT_MAX)
	{
		return 0;
	}

	if (y <= SILK_GEOMETRY_TORSO_HEIGHT)
	{
		u = 0.5 + atan2((double)side * cos(theta), sin(theta)) /
			SILK_GEOMETRY_TAU;
		if (!isfinite(u) || fabs(u) > (double)FLT_MAX ||
			fabs(y / SILK_GEOMETRY_TORSO_HEIGHT) > (double)FLT_MAX)
		{
			return 0;
		}
		return silk_geometry_sample_leg_point(
			profiles, arch_offsets, (float)u,
			(float)(y / SILK_GEOMETRY_TORSO_HEIGHT), side, 0.0f, result);
	}

	phi = fmin(0.75 * SILK_GEOMETRY_PI,
		fmax(-0.75 * SILK_GEOMETRY_PI, theta)) * (2.0 / 3.0);
	sin_angle = (double)side * cos(phi);
	cos_angle = sin(phi);
	if (!isfinite(sin_angle) || !isfinite(cos_angle) ||
		!silk_geometry_sample_torso_section(profiles, (float)y, &section))
	{
		return 0;
	}

	return silk_geometry_sample_pelvic_surface(
		(float)y, (float)sin_angle, (float)cos_angle, &section, result);
}

static int silk_geometry_normalize_components(double *x, double *y, double *z)
{
	double length;

	if (x == NULL || y == NULL || z == NULL ||
		!isfinite(*x) || !isfinite(*y) || !isfinite(*z))
	{
		return 0;
	}

	length = hypot(hypot(*x, *y), *z);
	if (!isfinite(length))
	{
		return 0;
	}
	if (length > 0.0)
	{
		*x /= length;
		*y /= length;
		*z /= length;
	}
	return 1;
}

static int silk_geometry_sample_tights_saddle_normal(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	const SilkCurveView *leg_opening,
	double theta,
	double y,
	double *normal_y,
	double *normal_z)
{
	const double delta = 0.0015;
	double cut_height;
	double angle;
	double front;
	double along_y;
	double along_z;
	SilkVec3 before;
	SilkVec3 after;

	if (profiles == NULL || arch_offsets == NULL || leg_opening == NULL ||
		normal_y == NULL || normal_z == NULL ||
		!isfinite(theta) || !isfinite(y) ||
		!silk_geometry_sample_leg_cut_height(leg_opening, theta, &cut_height))
	{
		return 0;
	}

	angle = fabs(atan2(sin(theta), cos(theta)));
	if (angle >= 0.75 * SILK_GEOMETRY_PI - 0.00001 &&
		fabs(y - cut_height) < 0.0002)
	{
		double before_cut;
		double after_cut;

		if (!silk_geometry_sample_leg_cut_height(leg_opening, theta - delta, &before_cut) ||
			!silk_geometry_sample_leg_cut_height(leg_opening, theta + delta, &after_cut) ||
			!silk_geometry_sample_tights_form(profiles, arch_offsets, theta - delta, before_cut, 1, &before) ||
			!silk_geometry_sample_tights_form(profiles, arch_offsets, theta + delta, after_cut, 1, &after))
		{
			return 0;
		}
		along_y = (double)after.y - (double)before.y;
		along_z = (double)after.z - (double)before.z;
	}
	else
	{
		front = sin(theta) > 0.0 ? 1.0 : -1.0;
		if (!silk_geometry_sample_tights_form(profiles, arch_offsets, theta, y - delta * front, 1, &before) ||
			!silk_geometry_sample_tights_form(profiles, arch_offsets, theta, y + delta * front, 1, &after))
		{
			return 0;
		}
		along_y = (double)before.y - (double)after.y;
		along_z = (double)before.z - (double)after.z;
	}

	if (!isfinite(along_y) || !isfinite(along_z))
	{
		return 0;
	}
	{
		double length = hypot(along_y, along_z);
		if (!isfinite(length))
		{
			return 0;
		}
		if (length > 0.0)
		{
			*normal_y = along_z / length;
			*normal_z = -along_y / length;
		}
		else
		{
			*normal_y = 0.0;
			*normal_z = 0.0;
		}
	}
	return isfinite(*normal_y) && isfinite(*normal_z);
}

static double silk_geometry_sample_brief_waist(double theta)
{
	double f = sin(fmin(0.75 * SILK_GEOMETRY_PI,
		fmax(-0.75 * SILK_GEOMETRY_PI, theta)) * (2.0 / 3.0));
	double front = fmax(f, 0.0);
	double back = fmax(-f, 0.0);

	return 3.914 - 0.302 * front * front - 0.092 * back * back * back +
		0.015 * (4.0 * back * back * (1.0 - back * back));
}

static double silk_geometry_sample_inguinal_recess(double x, double y)
{
	double absolute_x = fabs(x);
	double height = 3.14 + 1.34 * absolute_x - 0.52 * absolute_x * absolute_x;
	double reach = silk_geometry_smooth(0.042, 0.17, absolute_x) *
		(1.0 - silk_geometry_smooth(0.53, 0.76, absolute_x));
	double width = 0.080 + 0.044 * absolute_x;

	return 0.048 * reach * silk_geometry_gaussian(y, height, width) *
		(1.0 - silk_geometry_smooth(3.83, 3.916, y));
}

int silk_geometry_sample_tights_support(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	const SilkTightsCourseMap *course_map,
	float theta_radians,
	int side,
	float y,
	SilkVec3 *result)
{
	SilkCurveView leg_opening;
	SilkVec3 center;
	SilkVec3 across_before;
	SilkVec3 across_after;
	SilkVec3 up_before;
	SilkVec3 up_after;
	SilkVec3 temporary_result;
	double theta = (double)theta_radians;
	double height = (double)y;
	double theta_tolerance = fabs((double)(float)SILK_GEOMETRY_PI - SILK_GEOMETRY_PI);
	double cut_height;
	double across_x;
	double across_y;
	double across_z;
	double up_x;
	double up_y;
	double up_z;
	double normal_x;
	double normal_y;
	double normal_z;
	double medial;
	double absolute_x;
	double seam;
	double anterior;
	double over_brief;
	double x;
	double position_y;
	double z;

	if (profiles == NULL || profiles->initialized != 1 ||
		arch_offsets == NULL || arch_offsets->initialized != 1 ||
		course_map == NULL || course_map->initialized != 1 ||
		result == NULL || !silk_math_is_finite_float(theta_radians) ||
		!silk_math_is_finite_float(y) ||
		theta < -SILK_GEOMETRY_PI - theta_tolerance ||
		theta > SILK_GEOMETRY_PI + theta_tolerance ||
		(side != -1 && side != 1) ||
		height < 2.94 || height > SILK_GEOMETRY_TIGHTS_TOP)
	{
		return 0;
	}
	theta = fmin(SILK_GEOMETRY_PI, fmax(-SILK_GEOMETRY_PI, theta));

	leg_opening.landmark_x = silk_geometry_leg_opening_angles;
	leg_opening.values = silk_geometry_leg_opening_heights;
	leg_opening.slopes = course_map->opening_slopes;
	leg_opening.point_count = SILK_GEOMETRY_LEG_OPENING_POINT_COUNT;
	leg_opening.column_count = 1u;

	if (!silk_geometry_sample_leg_cut_height(&leg_opening, theta, &cut_height) ||
		!silk_geometry_sample_tights_form(profiles, arch_offsets, theta, height, side, &center) ||
		!silk_geometry_sample_tights_form(profiles, arch_offsets, theta + 0.002, height, side, &across_after) ||
		!silk_geometry_sample_tights_form(profiles, arch_offsets, theta - 0.002, height, side, &across_before) ||
		!silk_geometry_sample_tights_form(profiles, arch_offsets, theta, height + 0.001, side, &up_after) ||
		!silk_geometry_sample_tights_form(profiles, arch_offsets, theta, height - 0.001, side, &up_before))
	{
		return 0;
	}

	across_x = (double)across_after.x - (double)across_before.x;
	across_y = (double)across_after.y - (double)across_before.y;
	across_z = (double)across_after.z - (double)across_before.z;
	up_x = (double)up_after.x - (double)up_before.x;
	up_y = (double)up_after.y - (double)up_before.y;
	up_z = (double)up_after.z - (double)up_before.z;
	normal_x = (double)-side * (across_y * up_z - across_z * up_y);
	normal_y = (double)-side * (across_z * up_x - across_x * up_z);
	normal_z = (double)-side * (across_x * up_y - across_y * up_x);
	if (!silk_geometry_normalize_components(&normal_x, &normal_y, &normal_z))
	{
		return 0;
	}

	medial = -cos(theta);
	absolute_x = fabs((double)center.x);
	seam = silk_geometry_smooth(0.48, 0.70710678118654752440, medial) *
		silk_geometry_smooth(cut_height - 0.10, cut_height, height);
	if (seam > 0.0 && height < SILK_GEOMETRY_WELDED_HEIGHT + 0.05)
	{
		double saddle_normal_y;
		double saddle_normal_z;
		double blend = seam * 0.87;

		if (!silk_geometry_sample_tights_saddle_normal(
				profiles, arch_offsets, &leg_opening, theta, height,
					&saddle_normal_y, &saddle_normal_z))
		{
			return 0;
		}
		normal_x += (0.0 - normal_x) * blend;
		normal_y += (saddle_normal_y - normal_y) * blend;
		normal_z += (saddle_normal_z - normal_z) * blend;
		if (!silk_geometry_normalize_components(&normal_x, &normal_y, &normal_z))
		{
			return 0;
		}
	}

	normal_x *= silk_geometry_smooth(0.0001, 0.073, absolute_x);
	if (!silk_geometry_normalize_components(&normal_x, &normal_y, &normal_z))
	{
		return 0;
	}

	anterior = silk_geometry_smooth(0.06, 0.29, (double)center.z) *
		(1.0 - silk_geometry_smooth(0.46, 0.68, absolute_x)) *
		silk_geometry_smooth(2.97, 3.17, (double)center.y);
	normal_x += (0.0 - normal_x) * (0.82 * anterior);
	normal_y += (0.0 - normal_y) * (0.82 * anterior);
	normal_z += (1.0 - normal_z) * (0.82 * anterior);
	if (!silk_geometry_normalize_components(&normal_x, &normal_y, &normal_z))
	{
		return 0;
	}

	over_brief = silk_geometry_smooth(-0.16, 0.012, height - cut_height) *
		(1.0 - silk_geometry_smooth(-0.020, 0.075,
			height - silk_geometry_sample_brief_waist(theta)));
	x = (double)center.x + normal_x * (0.004 + 0.019 * over_brief);
	position_y = (double)center.y + normal_y * (0.004 + 0.019 * over_brief);
	z = (double)center.z + normal_z * (0.004 + 0.019 * over_brief);
	z += anterior * silk_geometry_sample_inguinal_recess(x, position_y) -
		over_brief * 0.039 * silk_geometry_gaussian(x, 0.0, 0.13) *
		silk_geometry_gaussian(position_y, 3.48, 0.30) *
		silk_geometry_smooth(0.17, 0.43, -z);

	if (!isfinite(x) || !isfinite(position_y) || !isfinite(z) ||
		fabs(x) > (double)FLT_MAX || fabs(position_y) > (double)FLT_MAX ||
		fabs(z) > (double)FLT_MAX)
	{
		return 0;
	}

	temporary_result.x = (float)x;
	temporary_result.y = (float)position_y;
	temporary_result.z = (float)z;
	if (!silk_geometry_valid_point(temporary_result))
	{
		return 0;
	}

	*result = temporary_result;
	return 1;
}
static int silk_geometry_sample_briefs_skin_triangle(
	const SilkGeometryMesh *skin,
	double u,
	double v,
	double ease,
	SilkVec3 *result)
{
	const size_t columns = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS;
	const size_t rows = (size_t)SILK_GEOMETRY_LEG_GRID_ROWS;
	const size_t stride = columns + 1u;
	double scaled_column;
	double scaled_row;
	size_t column;
	size_t row;
	size_t base_index;
	size_t vertex_indices[3];
	double weights[3];
	double position_x = 0.0;
	double position_y = 0.0;
	double position_z = 0.0;
	double normal_x = 0.0;
	double normal_y = 0.0;
	double normal_z = 0.0;
	double normal_length;
	SilkVec3 point;

	if (skin == NULL || result == NULL || skin->positions == NULL ||
		skin->normals == NULL || skin->vertex_count != (size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT ||
		!isfinite(u) || !isfinite(v) || !isfinite(ease) ||
		u < 0.0 || u > 1.0 || v < 0.0 || v > 1.0)
	{
		return 0;
	}

	scaled_column = u * (double)columns;
	scaled_row = v * (double)rows;
	if (!isfinite(scaled_column) || !isfinite(scaled_row))
	{
		return 0;
	}
	column = (size_t)floor(scaled_column);
	row = (size_t)floor(scaled_row);
	if (column >= columns)
	{
		column = columns - 1u;
	}
	if (row >= rows)
	{
		row = rows - 1u;
	}

	{
		double delta_u = scaled_column - (double)column;
		double delta_v = scaled_row - (double)row;
		base_index = row * stride + column;
		if (delta_u >= delta_v)
		{
			vertex_indices[0] = base_index;
			vertex_indices[1] = base_index + 1u;
			vertex_indices[2] = base_index + stride + 1u;
			weights[0] = 1.0 - delta_u;
			weights[1] = delta_u - delta_v;
			weights[2] = delta_v;
		}
		else
		{
			vertex_indices[0] = base_index;
			vertex_indices[1] = base_index + stride;
			vertex_indices[2] = base_index + stride + 1u;
			weights[0] = 1.0 - delta_v;
			weights[1] = delta_v - delta_u;
			weights[2] = delta_u;
		}
	}

	{
		size_t corner;
		for (corner = 0u; corner < 3u; ++corner)
		{
			SilkVec3 position = skin->positions[vertex_indices[corner]];
			SilkVec3 normal = skin->normals[vertex_indices[corner]];
			if (!silk_geometry_valid_point(position) ||
				!silk_geometry_valid_point(normal))
			{
				return 0;
			}
			position_x += (double)position.x * weights[corner];
			position_y += (double)position.y * weights[corner];
			position_z += (double)position.z * weights[corner];
			normal_x += (double)normal.x * weights[corner];
			normal_y += (double)normal.y * weights[corner];
			normal_z += (double)normal.z * weights[corner];
		}
	}

	/* Match modalBriefs.fittedTriangle(..., welded=true). */
	normal_x *= silk_geometry_smooth(0.0001, 0.026, fabs(position_x));
	normal_length = hypot(hypot(normal_x, normal_y), normal_z);
	if (!isfinite(normal_length) || !isfinite(position_x) ||
		!isfinite(position_y) || !isfinite(position_z))
	{
		return 0;
	}
	if (normal_length > 0.0)
	{
		normal_x /= normal_length;
		normal_y /= normal_length;
		normal_z /= normal_length;
	}
	position_x += normal_x * ease;
	position_y += normal_y * ease;
	position_z += normal_z * ease;
	if (fabs(position_x) > (double)FLT_MAX ||
		fabs(position_y) > (double)FLT_MAX ||
		fabs(position_z) > (double)FLT_MAX)
	{
		return 0;
	}

	point.x = (float)position_x;
	point.y = (float)position_y;
	point.z = (float)position_z;
	if (!silk_geometry_valid_point(point))
	{
		return 0;
	}
	*result = point;
	return 1;
}

static int silk_geometry_sample_briefs_pelvic_point(
	const struct SilkProfileSet *profiles,
	double azimuth,
	double y,
	SilkVec3 *result)
{
	SilkTorsoSection section;

	if (profiles == NULL || result == NULL ||
		!isfinite(azimuth) || !isfinite(y) ||
		fabs(y) > (double)FLT_MAX ||
		!silk_geometry_sample_torso_section(profiles, (float)y, &section))
	{
		return 0;
	}
	return silk_geometry_sample_pelvic_surface(
		(float)y,
		(float)sin(azimuth),
		(float)cos(azimuth),
		&section,
		result);
}

static int silk_geometry_sample_briefs_surface_internal(
	const struct SilkProfileSet *profiles,
	const SilkTightsCourseMap *course_map,
	const SilkGeometryMesh *left_skin,
	const SilkGeometryMesh *right_skin,
	float theta_radians,
	int side,
	float t,
	int allow_underseat,
	SilkVec3 *result)
{
	const double edge_angle = 0.75 * SILK_GEOMETRY_PI;
	const double end_angle = SILK_GEOMETRY_TAU - edge_angle;
	const double theta_tolerance = fmax(
		fabs((double)(float)edge_angle - edge_angle),
		fabs((double)(float)end_angle - end_angle));
	const SilkGeometryMesh *skin;
	SilkCurveView leg_opening;
	SilkVec3 temporary_result;
	double theta = (double)theta_radians;
	double parameter = (double)t;
	double lower;
	double upper;
	double height;
	double distance;
	double arc;
	double under_band;
	double stress;
	double course;
	double ribs;
	double spine;
	double back_seam;
	double edge_ease;
	double ease;
	double signed_theta;

	if (profiles == NULL || profiles->initialized != 1 ||
		course_map == NULL || course_map->initialized != 1 ||
		left_skin == NULL || right_skin == NULL ||
		left_skin->side != -1 || right_skin->side != 1 ||
		left_skin->positions == NULL || left_skin->normals == NULL ||
		right_skin->positions == NULL || right_skin->normals == NULL ||
		left_skin->vertex_count != (size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT ||
		right_skin->vertex_count != (size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT ||
		result == NULL || !silk_math_is_finite_float(theta_radians) ||
		!silk_math_is_finite_float(t) ||
		(side != -1 && side != 1) ||
		(!allow_underseat &&
			(theta < -edge_angle - theta_tolerance ||
				theta > edge_angle + theta_tolerance)) ||
		(allow_underseat &&
			(theta < edge_angle - theta_tolerance ||
				theta > end_angle + theta_tolerance)) ||
		parameter < 0.0 || parameter > 1.0)
	{
		return 0;
	}
	if (allow_underseat)
	{
		theta = fmin(end_angle, fmax(edge_angle, theta));
	}
	else
	{
		theta = fmin(edge_angle, fmax(-edge_angle, theta));
	}
	skin = side < 0 ? left_skin : right_skin;

	leg_opening.landmark_x = silk_geometry_leg_opening_angles;
	leg_opening.values = silk_geometry_leg_opening_heights;
	leg_opening.slopes = course_map->opening_slopes;
	leg_opening.point_count = SILK_GEOMETRY_LEG_OPENING_POINT_COUNT;
	leg_opening.column_count = 1u;

	if (!silk_geometry_sample_leg_cut_height(&leg_opening, theta, &lower))
	{
		return 0;
	}
	upper = silk_geometry_sample_brief_waist(theta);
	height = lower + (upper - lower) * parameter;
	distance = fmin(parameter, 1.0 - parameter) * (upper - lower);
	if (!isfinite(upper) || !isfinite(height) || !isfinite(distance) ||
		upper <= lower || distance < 0.0)
	{
		return 0;
	}

	arc = fabs(theta) / edge_angle;
	under_band = upper - height;
	stress = silk_geometry_gaussian(arc, 0.73, 0.22) *
		silk_geometry_smooth(0.015, 0.065, distance);
	course = 0.036 + 0.235 * arc * arc + 0.013 * (double)side +
		0.013 * sin(4.5 * arc + (double)side);
	ribs = silk_geometry_gaussian(under_band, course, 0.029) +
		0.41 * silk_geometry_gaussian(under_band, course + 0.070, 0.031);
	spine = silk_geometry_gaussian(1.0 - arc, 0.0, 0.039) *
		silk_geometry_smooth(0.022, 0.080, distance);
	back_seam = theta < 0.0 ?
		spine * (0.0018 + 0.0009 * cos(under_band * 66.0) *
			silk_geometry_gaussian(under_band, 0.17, 0.11)) : 0.0;
	edge_ease = 0.009 + 0.0012 * silk_geometry_gaussian(distance, 0.0, 0.011) -
		0.0062 * silk_geometry_gaussian(under_band, 0.0, 0.011);
	ease = edge_ease +
		0.0026 * (side > 0 ? 1.0 : 0.73) * stress * ribs + back_seam;
	if (!isfinite(ease))
	{
		return 0;
	}

	if (height <= SILK_GEOMETRY_TORSO_HEIGHT)
	{
		double u = 0.5 + atan2((double)side * cos(theta), sin(theta)) /
			SILK_GEOMETRY_TAU;
		double course_offset;
		double corrected_height = height;
		double saddle_course =
			(double)SILK_GEOMETRY_LEG_SADDLE_START_ROW *
			SILK_GEOMETRY_TORSO_HEIGHT /
			(double)SILK_GEOMETRY_LEG_GRID_ROWS;
		size_t iteration;

		signed_theta = atan2(sin(theta), cos(theta));
		if (!isfinite(u) || u < 0.0 || u > 1.0 ||
			!silk_geometry_sample_leg_course_offset(
				&leg_opening, signed_theta, &course_offset))
		{
			return 0;
		}
		for (iteration = 0u; iteration < 5u; ++iteration)
		{
			double mapped_height = corrected_height +
				course_offset * (1.0 - silk_geometry_smooth(
					0.0, 0.19, fabs(corrected_height - saddle_course)));
			double error = height - mapped_height;
			if (!isfinite(mapped_height) || !isfinite(error))
			{
				return 0;
			}
			corrected_height += error;
		}
		if (!isfinite(corrected_height) ||
			corrected_height < 0.0 ||
			corrected_height > SILK_GEOMETRY_TORSO_HEIGHT ||
			!silk_geometry_sample_briefs_skin_triangle(
				skin,
				u,
				corrected_height / SILK_GEOMETRY_TORSO_HEIGHT,
				ease,
				&temporary_result))
		{
			return 0;
		}

		temporary_result.z += (float)(
			0.105 *
			silk_geometry_sample_inguinal_recess(
				(double)temporary_result.x,
				(double)temporary_result.y) *
			silk_geometry_smooth(0.02, 0.24, (double)temporary_result.z) *
			silk_geometry_smooth(0.006, 0.055, distance));
	}
	else
	{
		double azimuth = (double)side *
			(0.5 * SILK_GEOMETRY_PI - theta * (2.0 / 3.0));
		SilkVec3 center;
		SilkVec3 around_after;
		SilkVec3 around_before;
		SilkVec3 up_after;
		SilkVec3 up_before;
		double around_x;
		double around_y;
		double around_z;
		double up_x;
		double up_y;
		double up_z;
		double normal_x;
		double normal_y;
		double normal_z;
		double normal_length;

		if (!silk_geometry_sample_briefs_pelvic_point(
				profiles, azimuth, height, &center) ||
			!silk_geometry_sample_briefs_pelvic_point(
				profiles, azimuth + 0.001, height, &around_after) ||
			!silk_geometry_sample_briefs_pelvic_point(
				profiles, azimuth - 0.001, height, &around_before) ||
			!silk_geometry_sample_briefs_pelvic_point(
				profiles, azimuth, height + 0.001, &up_after) ||
			!silk_geometry_sample_briefs_pelvic_point(
				profiles, azimuth, height - 0.001, &up_before))
		{
			return 0;
		}

		around_x = (double)around_after.x - (double)around_before.x;
		around_y = (double)around_after.y - (double)around_before.y;
		around_z = (double)around_after.z - (double)around_before.z;
		up_x = (double)up_after.x - (double)up_before.x;
		up_y = (double)up_after.y - (double)up_before.y;
		up_z = (double)up_after.z - (double)up_before.z;
		normal_x = around_y * up_z - around_z * up_y;
		normal_y = around_z * up_x - around_x * up_z;
		normal_z = around_x * up_y - around_y * up_x;
		normal_length = hypot(hypot(normal_x, normal_y), normal_z);
		if (!isfinite(normal_length))
		{
			return 0;
		}
		if (normal_length > 0.0)
		{
			normal_x /= normal_length;
			normal_y /= normal_length;
			normal_z /= normal_length;
		}
		temporary_result.x = (float)((double)center.x + normal_x * ease);
		temporary_result.y = (float)((double)center.y + normal_y * ease);
		temporary_result.z = (float)((double)center.z + normal_z * ease);
	}

	if (!silk_geometry_valid_point(temporary_result))
	{
		return 0;
	}
	*result = temporary_result;
	return 1;
}

int silk_geometry_sample_briefs_surface(
	const struct SilkProfileSet *profiles,
	const SilkTightsCourseMap *course_map,
	const SilkGeometryMesh *left_skin,
	const SilkGeometryMesh *right_skin,
	float theta_radians,
	int side,
	float t,
	SilkVec3 *result)
{
	return silk_geometry_sample_briefs_surface_internal(
		profiles, course_map, left_skin, right_skin,
		theta_radians, side, t, 0, result);
}

static int silk_geometry_accumulate_mesh_normal(
	SilkVec3 *normal,
	double x,
	double y,
	double z)
{
	double accumulated_x;
	double accumulated_y;
	double accumulated_z;

	if (normal == NULL || !isfinite(x) || !isfinite(y) || !isfinite(z))
	{
		return 0;
	}

	accumulated_x = (double)normal->x + x;
	accumulated_y = (double)normal->y + y;
	accumulated_z = (double)normal->z + z;
	if (!isfinite(accumulated_x) || !isfinite(accumulated_y) || !isfinite(accumulated_z) ||
		fabs(accumulated_x) > (double)FLT_MAX ||
		fabs(accumulated_y) > (double)FLT_MAX ||
		fabs(accumulated_z) > (double)FLT_MAX)
	{
		return 0;
	}

	normal->x = (float)accumulated_x;
	normal->y = (float)accumulated_y;
	normal->z = (float)accumulated_z;
	return 1;
}

static int silk_geometry_finalize_grid_normals(
	SilkGeometryMesh *mesh,
	size_t columns,
	size_t rows)
{
	size_t index;
	size_t expected_vertex_count;

	if (mesh == NULL || mesh->normals == NULL || columns == SIZE_MAX ||
		rows == SIZE_MAX || columns + 1u > SIZE_MAX / (rows + 1u))
	{
		return 0;
	}

	expected_vertex_count = (columns + 1u) * (rows + 1u);
	if (mesh->vertex_count != expected_vertex_count)
	{
		return 0;
	}

	for (index = 0u; index < mesh->vertex_count; ++index)
	{
		SilkVec3 *normal = &mesh->normals[index];
		double length = sqrt(
			(double)normal->x * (double)normal->x +
			(double)normal->y * (double)normal->y +
			(double)normal->z * (double)normal->z);
		if (!isfinite(length))
		{
			return 0;
		}
		if (length > 0.0)
		{
			double inverse_length = 1.0 / length;
			normal->x = (float)((double)normal->x * inverse_length);
			normal->y = (float)((double)normal->y * inverse_length);
			normal->z = (float)((double)normal->z * inverse_length);
		}
	}

	for (index = 0u; index <= rows; ++index)
	{
		size_t first = index * (columns + 1u);
		size_t last = first + columns;
		SilkVec3 *first_normal = &mesh->normals[first];
		SilkVec3 *last_normal = &mesh->normals[last];
		double x = (double)first_normal->x + (double)last_normal->x;
		double y = (double)first_normal->y + (double)last_normal->y;
		double z = (double)first_normal->z + (double)last_normal->z;
		double length = sqrt(x * x + y * y + z * z);
		double inverse_length = 1.0 / fmax(1.0e-8, length);
		SilkVec3 seam_normal;

		if (!isfinite(length))
		{
			return 0;
		}
		seam_normal.x = (float)(x * inverse_length);
		seam_normal.y = (float)(y * inverse_length);
		seam_normal.z = (float)(z * inverse_length);
		*first_normal = seam_normal;
		*last_normal = seam_normal;
	}

	for (index = 0u; index < mesh->vertex_count; ++index)
	{
		if (!silk_geometry_valid_point(mesh->normals[index]))
		{
			return 0;
		}
	}

	return 1;
}

static int silk_geometry_finalize_leg_chart_normals(SilkGeometryMesh *mesh)
{
	size_t index;

	if (mesh == NULL ||
		!silk_geometry_finalize_grid_normals(
			mesh,
			(size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS,
			(size_t)SILK_GEOMETRY_LEG_GRID_ROWS))
	{
		return 0;
	}

	{
		size_t columns[2];
		size_t column_index;

		if (mesh->side > 0)
		{
			columns[0] = SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u;
			columns[1] = 3u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u;
		}
		else
		{
			columns[0] = 5u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u;
			columns[1] = 7u * SILK_GEOMETRY_LEG_GRID_COLUMNS / 8u;
		}

		for (index = SILK_GEOMETRY_LEG_SADDLE_END_ROW;
			index <= SILK_GEOMETRY_LEG_GRID_ROWS;
			++index)
		{
			for (column_index = 0u; column_index < 2u; ++column_index)
			{
				size_t vertex_index =
					index * (SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) + columns[column_index];
				SilkVec3 *normal = &mesh->normals[vertex_index];
				double length = hypot((double)normal->y, (double)normal->z);
				double inverse_length = length > 0.0 ? 1.0 / length : 1.0;

				if (!isfinite(length))
				{
					return 0;
				}
				normal->x = 0.0f;
				normal->y = (float)((double)normal->y * inverse_length);
				normal->z = (float)((double)normal->z * inverse_length);
			}
		}
	}

	for (index = 0u; index < mesh->vertex_count; ++index)
	{
		if (!silk_geometry_valid_point(mesh->normals[index]))
		{
			return 0;
		}
	}

	return 1;
}

static int silk_geometry_compute_mesh_bounds(SilkGeometryMesh *mesh)
{
	double minimum_x = DBL_MAX;
	double minimum_y = DBL_MAX;
	double minimum_z = DBL_MAX;
	double maximum_x = -DBL_MAX;
	double maximum_y = -DBL_MAX;
	double maximum_z = -DBL_MAX;
	double center_x;
	double center_y;
	double center_z;
	double radius_squared = 0.0;
	size_t index;

	if (mesh == NULL || mesh->positions == NULL || mesh->vertex_count == 0u)
	{
		return 0;
	}

	for (index = 0u; index < mesh->vertex_count; ++index)
	{
		SilkVec3 point = mesh->positions[index];
		if (!silk_geometry_valid_point(point))
		{
			return 0;
		}
		minimum_x = fmin(minimum_x, (double)point.x);
		minimum_y = fmin(minimum_y, (double)point.y);
		minimum_z = fmin(minimum_z, (double)point.z);
		maximum_x = fmax(maximum_x, (double)point.x);
		maximum_y = fmax(maximum_y, (double)point.y);
		maximum_z = fmax(maximum_z, (double)point.z);
	}

	center_x = 0.5 * (minimum_x + maximum_x);
	center_y = 0.5 * (minimum_y + maximum_y);
	center_z = 0.5 * (minimum_z + maximum_z);
	if (!isfinite(center_x) || !isfinite(center_y) || !isfinite(center_z) ||
		fabs(center_x) > (double)FLT_MAX ||
		fabs(center_y) > (double)FLT_MAX ||
		fabs(center_z) > (double)FLT_MAX)
	{
		return 0;
	}

	mesh->bounds_center.x = (float)center_x;
	mesh->bounds_center.y = (float)center_y;
	mesh->bounds_center.z = (float)center_z;
	center_x = (double)mesh->bounds_center.x;
	center_y = (double)mesh->bounds_center.y;
	center_z = (double)mesh->bounds_center.z;

	for (index = 0u; index < mesh->vertex_count; ++index)
	{
		double delta_x = (double)mesh->positions[index].x - center_x;
		double delta_y = (double)mesh->positions[index].y - center_y;
		double delta_z = (double)mesh->positions[index].z - center_z;
		double distance_squared = delta_x * delta_x + delta_y * delta_y + delta_z * delta_z;

		if (!isfinite(distance_squared))
		{
			return 0;
		}
		if (distance_squared > radius_squared)
		{
			radius_squared = distance_squared;
		}
	}

	{
		double radius = sqrt(radius_squared);
		float radius_value;

		if (!isfinite(radius) || radius > (double)FLT_MAX)
		{
			return 0;
		}
		radius_value = (float)radius;
		if ((double)radius_value < radius)
		{
			radius_value = nextafterf(radius_value, INFINITY);
		}
		if (!silk_math_is_finite_float(radius_value))
		{
			return 0;
		}
		mesh->bounds_radius = radius_value;
	}
	return 1;
}


static double silk_geometry_abdomen_azimuth(double u)
{
	double signed_u = 2.0 * u - 1.0;
	double absolute_u = fabs(signed_u);
	double sign = signed_u < 0.0 ? -1.0 : signed_u > 0.0 ? 1.0 : 0.0;

	if (absolute_u < 0.32)
	{
		return sign * absolute_u / 0.32 * 0.26;
	}

	return sign * (0.26 + (absolute_u - 0.32) / 0.68 *
		(SILK_GEOMETRY_PI - 0.26));
}

static double silk_geometry_waistband_top(double normal_x, double normal_z)
{
	double front = normal_z / hypot(0.55 * normal_x, normal_z);
	return (4.187 - 0.149) +
		0.066 * (1.0 - front * front) +
		0.023 * (1.0 - front);
}

static int silk_geometry_sample_torso_grid_vertex(
	const struct SilkProfileSet *profiles,
	int abdomen,
	double u,
	double v,
	SilkVec3 *position,
	double *uv_u,
	double *uv_v,
	double *height_above_band)
{
	const double lower_abdomen_y = 4.004;
	const double navel_height = 4.187;
	const double torso_mesh_top = 4.395;
	double angle;
	double y;
	double x;
	double z;
	double azimuth;
	SilkTorsoSection section;
	SilkVec3 temporary_position;

	if (profiles == NULL || profiles->initialized != 1 ||
		position == NULL || uv_u == NULL || uv_v == NULL ||
		!isfinite(u) || !isfinite(v) ||
		u < 0.0 || u > 1.0 || v < 0.0 || v > 1.0)
	{
		return 0;
	}

	if (!abdomen)
	{
		double base_angle = (u - 0.5) * SILK_GEOMETRY_TAU;
		double target_angle = silk_geometry_abdomen_azimuth(u);

		y = SILK_GEOMETRY_TORSO_HEIGHT +
			(lower_abdomen_y - SILK_GEOMETRY_TORSO_HEIGHT) * v;
		angle = base_angle + (target_angle - base_angle) * v;
		if (!isfinite(y) || !isfinite(angle) ||
			!silk_geometry_sample_torso_section(profiles, (float)y, &section) ||
			!silk_geometry_sample_pelvic_surface(
				(float)y, (float)sin(angle), (float)cos(angle),
				&section, &temporary_position))
		{
			return 0;
		}

		*uv_u = 0.5 + angle / SILK_GEOMETRY_TAU;
		*uv_v = v;
	}
	else
	{
		double below_navel = navel_height - 0.095;
		double above_navel = navel_height + 0.115;
		double delta_y;
		double delta_x;
		double absolute_x;
		double rise;
		double belly;
		double rectus;
		double midline;
		double tendinous;
		double oblique;
		double furrow;
		double abdominal_plane;
		double pocket_width;
		double hollow;
		double lid_y;
		double hood;
		double lower_fold;
		double front;
		double relief;
		double height_offset;
		double normal_x;
		double normal_z;
		double radius;
		double top;

		azimuth = silk_geometry_abdomen_azimuth(u);
		if (v < 0.23)
		{
			y = lower_abdomen_y +
				(below_navel - lower_abdomen_y) * (v / 0.23);
		}
		else if (v < 0.64)
		{
			y = below_navel +
				(above_navel - below_navel) * ((v - 0.23) / 0.41);
		}
		else
		{
			y = above_navel +
				(torso_mesh_top - above_navel) * ((v - 0.64) / 0.36);
		}

		if (!isfinite(y) || !isfinite(azimuth) ||
			!silk_geometry_sample_torso_section(profiles, (float)y, &section))
		{
			return 0;
		}

		x = (double)section.width * sin(azimuth);
		z = 0.5 * ((double)section.front + (double)section.back +
			((double)section.front - (double)section.back) * cos(azimuth));
		delta_y = y - navel_height;
		delta_x = x - 0.085 * delta_y;
		absolute_x = fabs(x);
		rise = silk_geometry_smooth(-0.115, 0.755, delta_y);
		belly = silk_geometry_gaussian(delta_y, 0.315, 0.48);
		rectus = 0.025 *
			silk_geometry_gaussian(absolute_x, 0.12 + 0.052 * rise,
				0.125 + 0.030 * rise) * belly;
		midline = 0.0065 *
			silk_geometry_gaussian(x, 0.004 * sin(5.0 * y), 0.043) *
			silk_geometry_gaussian(delta_y, 0.365, 0.37);
		tendinous = 0.007 *
			silk_geometry_gaussian(delta_y, 0.475 + 0.13 * absolute_x, 0.040) *
			silk_geometry_gaussian(absolute_x, 0.16, 0.12);
		oblique = 0.021 *
			silk_geometry_gaussian(absolute_x, 0.34 + 0.12 * rise, 0.128) *
			silk_geometry_gaussian(delta_y, 0.275, 0.39);
		furrow = 0.009 *
			silk_geometry_gaussian(absolute_x, 0.265 + 0.074 * rise, 0.060) *
			silk_geometry_gaussian(delta_y, 0.325, 0.35);
		abdominal_plane =
			0.016 * silk_geometry_gaussian(delta_y, 0.025, 0.29) *
				silk_geometry_gaussian(x, 0.0, 0.28) +
			rectus - midline - tendinous + oblique - furrow;
		pocket_width = 0.015 +
			0.008 * silk_geometry_smooth(-0.026, 0.021, delta_y);
		hollow = 0.026 *
			silk_geometry_gaussian(delta_x, 0.0, 0.032) *
			silk_geometry_gaussian(delta_y, 0.0, 0.049) +
			0.023 * silk_geometry_gaussian(delta_x, 0.0, pocket_width) *
			exp(-pow((delta_y - 0.005) / 0.029, 4.0));
		lid_y = 0.026 - 0.009 * pow(delta_x / 0.030, 2.0) +
			0.07 * delta_x;
		hood = 0.010 *
			silk_geometry_gaussian(delta_x, 0.001, 0.031) *
			silk_geometry_gaussian(delta_y, lid_y, 0.0085);
		lower_fold = 0.010 *
			silk_geometry_gaussian(delta_x, -0.002, 0.012) *
			silk_geometry_gaussian(delta_y, -0.014, 0.014);
		front = silk_geometry_smooth(0.06, 0.89, cos(azimuth));
		relief = silk_geometry_smooth(
			lower_abdomen_y, navel_height + 0.06, y);
		z += front * (relief * abdominal_plane - hollow + hood + lower_fold);

		if (!isfinite(x) || !isfinite(z) ||
			fabs(x) > (double)FLT_MAX || fabs(z) > (double)FLT_MAX ||
			fabs(y) > (double)FLT_MAX)
		{
			return 0;
		}

		temporary_position.x = (float)x;
		temporary_position.y = (float)y;
		temporary_position.z = (float)z;
		*uv_u = 0.5 + azimuth / SILK_GEOMETRY_TAU;
		*uv_v = (y - lower_abdomen_y) / 1.72;

		radius = hypot((double)temporary_position.x,
			(double)temporary_position.z + 0.048);
		if (!(radius > DBL_MIN) || !isfinite(radius))
		{
			return 0;
		}
		normal_x = (double)temporary_position.x / radius;
		normal_z = ((double)temporary_position.z + 0.048) / radius;
		top = silk_geometry_waistband_top(normal_x, normal_z);
		height_offset = (double)temporary_position.y - top;
		if (height_above_band == NULL || !isfinite(height_offset) ||
			fabs(height_offset) > (double)FLT_MAX)
		{
			return 0;
		}
		*height_above_band = height_offset;
	}

	if (!silk_geometry_valid_point(temporary_position) ||
		!isfinite(*uv_u) || !isfinite(*uv_v) ||
		fabs(*uv_u) > (double)FLT_MAX || fabs(*uv_v) > (double)FLT_MAX)
	{
		return 0;
	}

	*position = temporary_position;
	return 1;
}

static int silk_geometry_build_torso_grid_mesh(
	const struct SilkProfileSet *profiles,
	size_t columns,
	size_t rows,
	int abdomen,
	float *height_above_band,
	size_t height_above_band_count,
	SilkGeometryMesh *result)
{
	SilkGeometryMesh temporary_mesh = {0};
	size_t stride;
	size_t vertex_count;
	size_t cell_count;
	size_t maximum_index_count;
	size_t row_index;
	size_t column_index;
	size_t index_count = 0u;

	if (profiles == NULL || profiles->initialized != 1 ||
		result == NULL || !silk_geometry_mesh_is_empty(result) ||
		columns == 0u || rows == 0u ||
		columns == SIZE_MAX || rows == SIZE_MAX ||
		columns + 1u > SIZE_MAX / (rows + 1u) ||
		columns > SIZE_MAX / rows)
	{
		return 0;
	}

	stride = columns + 1u;
	vertex_count = stride * (rows + 1u);
	cell_count = columns * rows;
	if (cell_count > SIZE_MAX / 6u)
	{
		return 0;
	}
	maximum_index_count = cell_count * 6u;
	if (vertex_count > (size_t)UINT32_MAX ||
		vertex_count > SIZE_MAX / sizeof(*temporary_mesh.positions) ||
		vertex_count > SIZE_MAX / sizeof(*temporary_mesh.normals) ||
		vertex_count > SIZE_MAX / (2u * sizeof(*temporary_mesh.uvs)) ||
		maximum_index_count > SIZE_MAX / sizeof(*temporary_mesh.indices) ||
		(abdomen && (height_above_band == NULL ||
			height_above_band_count != vertex_count)) ||
		(!abdomen && height_above_band_count != 0u))
	{
		return 0;
	}

	temporary_mesh.positions = (SilkVec3 *)malloc(
		vertex_count * sizeof(*temporary_mesh.positions));
	temporary_mesh.normals = (SilkVec3 *)calloc(
		vertex_count, sizeof(*temporary_mesh.normals));
	temporary_mesh.uvs = (float *)malloc(
		vertex_count * 2u * sizeof(*temporary_mesh.uvs));
	temporary_mesh.indices = (uint32_t *)malloc(
		maximum_index_count * sizeof(*temporary_mesh.indices));
	if (temporary_mesh.positions == NULL || temporary_mesh.normals == NULL ||
		temporary_mesh.uvs == NULL || temporary_mesh.indices == NULL)
	{
		goto failure;
	}

	temporary_mesh.vertex_count = vertex_count;
	temporary_mesh.side = 0;
	for (row_index = 0u; row_index <= rows; ++row_index)
	{
		double v = (double)row_index / (double)rows;
		for (column_index = 0u; column_index <= columns; ++column_index)
		{
			double u = (double)column_index / (double)columns;
			size_t vertex_index = row_index * stride + column_index;
			SilkVec3 position;
			double uv_u;
			double uv_v;
			double band_height = 0.0;

			if (!silk_geometry_sample_torso_grid_vertex(
					profiles, abdomen, u, v, &position, &uv_u, &uv_v,
					abdomen ? &band_height : NULL))
			{
				goto failure;
			}

			temporary_mesh.positions[vertex_index] = position;
			temporary_mesh.uvs[2u * vertex_index] = (float)uv_u;
			temporary_mesh.uvs[2u * vertex_index + 1u] = (float)uv_v;
			if (abdomen)
			{
				height_above_band[vertex_index] = (float)band_height;
				if (!silk_math_is_finite_float(height_above_band[vertex_index]))
				{
					goto failure;
				}
			}
		}
	}

	for (row_index = 0u; row_index < rows; ++row_index)
	{
		for (column_index = 0u; column_index < columns; ++column_index)
		{
			size_t a = row_index * stride + column_index;
			size_t b = a + stride;
			if (index_count > maximum_index_count - 6u)
			{
				goto failure;
			}
			temporary_mesh.indices[index_count++] = (uint32_t)a;
			temporary_mesh.indices[index_count++] = (uint32_t)(a + 1u);
			temporary_mesh.indices[index_count++] = (uint32_t)(b + 1u);
			temporary_mesh.indices[index_count++] = (uint32_t)a;
			temporary_mesh.indices[index_count++] = (uint32_t)(b + 1u);
			temporary_mesh.indices[index_count++] = (uint32_t)b;
		}
	}
	temporary_mesh.index_count = index_count;

	for (index_count = 0u;
		index_count < temporary_mesh.index_count;
		index_count += 3u)
	{
		uint32_t index_a = temporary_mesh.indices[index_count];
		uint32_t index_b = temporary_mesh.indices[index_count + 1u];
		uint32_t index_c = temporary_mesh.indices[index_count + 2u];
		SilkVec3 point_a = temporary_mesh.positions[index_a];
		SilkVec3 point_b = temporary_mesh.positions[index_b];
		SilkVec3 point_c = temporary_mesh.positions[index_c];
		double edge_ab_x = (double)point_b.x - (double)point_a.x;
		double edge_ab_y = (double)point_b.y - (double)point_a.y;
		double edge_ab_z = (double)point_b.z - (double)point_a.z;
		double edge_ac_x = (double)point_c.x - (double)point_a.x;
		double edge_ac_y = (double)point_c.y - (double)point_a.y;
		double edge_ac_z = (double)point_c.z - (double)point_a.z;
		double normal_x = edge_ab_y * edge_ac_z - edge_ab_z * edge_ac_y;
		double normal_y = edge_ab_z * edge_ac_x - edge_ab_x * edge_ac_z;
		double normal_z = edge_ab_x * edge_ac_y - edge_ab_y * edge_ac_x;

		if (!silk_geometry_accumulate_mesh_normal(
				&temporary_mesh.normals[index_a], normal_x, normal_y, normal_z) ||
			!silk_geometry_accumulate_mesh_normal(
				&temporary_mesh.normals[index_b], normal_x, normal_y, normal_z) ||
			!silk_geometry_accumulate_mesh_normal(
				&temporary_mesh.normals[index_c], normal_x, normal_y, normal_z))
		{
			goto failure;
		}
	}

	if (!silk_geometry_finalize_grid_normals(
			&temporary_mesh, columns, rows) ||
		!silk_geometry_compute_mesh_bounds(&temporary_mesh))
	{
		goto failure;
	}

	*result = temporary_mesh;
	return 1;

failure:
	silk_geometry_destroy_mesh(&temporary_mesh);
	return 0;
}

static int silk_geometry_torso_geometry_is_empty(const SilkTorsoGeometry *torso)
{
	return torso != NULL &&
		torso->initialized == 0 &&
		silk_geometry_mesh_is_empty(&torso->yoke) &&
		silk_geometry_mesh_is_empty(&torso->abdomen) &&
		torso->height_above_band == NULL &&
		torso->height_above_band_count == 0u;
}

void silk_geometry_destroy_torso_geometry(SilkTorsoGeometry *torso)
{
	if (torso == NULL)
	{
		return;
	}

	silk_geometry_destroy_mesh(&torso->yoke);
	silk_geometry_destroy_mesh(&torso->abdomen);
	free(torso->height_above_band);
	memset(torso, 0, sizeof(*torso));
}

int silk_geometry_build_torso_geometry(
	const struct SilkProfileSet *profiles,
	SilkTorsoGeometry *result)
{
	SilkTorsoGeometry temporary = {0};
	size_t abdomen_vertex_count =
		(size_t)SILK_GEOMETRY_ABDOMEN_VERTEX_COUNT;

	if (profiles == NULL || profiles->initialized != 1 ||
		!silk_geometry_torso_geometry_is_empty(result) ||
		abdomen_vertex_count > SIZE_MAX / sizeof(*temporary.height_above_band))
	{
		return 0;
	}

	temporary.height_above_band = (float *)malloc(
		abdomen_vertex_count * sizeof(*temporary.height_above_band));
	if (temporary.height_above_band == NULL ||
		!silk_geometry_build_torso_grid_mesh(
			profiles,
			(size_t)SILK_GEOMETRY_TORSO_YOKE_COLUMNS,
			(size_t)SILK_GEOMETRY_TORSO_YOKE_ROWS,
			0, NULL, 0u, &temporary.yoke) ||
		!silk_geometry_build_torso_grid_mesh(
			profiles,
			(size_t)SILK_GEOMETRY_ABDOMEN_COLUMNS,
			(size_t)SILK_GEOMETRY_ABDOMEN_ROWS,
			1, temporary.height_above_band,
			abdomen_vertex_count, &temporary.abdomen))
	{
		goto failure;
	}

	temporary.height_above_band_count = abdomen_vertex_count;
	temporary.initialized = 1;
	*result = temporary;
	memset(&temporary, 0, sizeof(temporary));
	return 1;

failure:
	silk_geometry_destroy_torso_geometry(&temporary);
	return 0;
}

int silk_geometry_build_leg_skin_mesh(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	int side,
	SilkGeometryMesh *result)
{
	const size_t vertex_count = (size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT;
	const size_t maximum_index_count =
		(size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS *
		(size_t)SILK_GEOMETRY_LEG_GRID_ROWS * 6u;
	const size_t stride = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u;
	float leg_opening_slopes[SILK_GEOMETRY_LEG_OPENING_POINT_COUNT];
	SilkCurveView leg_opening;
	SilkGeometryMesh temporary_mesh = {0};
	double course_offsets[SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u];
	size_t column_index;
	size_t row_index;
	size_t index_count = 0u;

	if (profiles == NULL || arch_offsets == NULL || arch_offsets->initialized != 1 ||
		(side != -1 && side != 1) || !silk_geometry_mesh_is_empty(result) ||
		vertex_count > (size_t)UINT32_MAX ||
		vertex_count > SIZE_MAX / sizeof(*temporary_mesh.positions) ||
		vertex_count > SIZE_MAX / sizeof(*temporary_mesh.normals) ||
		vertex_count > SIZE_MAX / (2u * sizeof(*temporary_mesh.uvs)) ||
		maximum_index_count > SIZE_MAX / sizeof(*temporary_mesh.indices))
	{
		return 0;
	}

	if (!silk_geometry_build_curve_slopes(
			silk_geometry_leg_opening_angles,
			silk_geometry_leg_opening_heights,
			SILK_GEOMETRY_LEG_OPENING_POINT_COUNT,
			1u,
			leg_opening_slopes))
	{
		return 0;
	}
	leg_opening_slopes[0] = 0.0f;
	leg_opening_slopes[SILK_GEOMETRY_LEG_OPENING_POINT_COUNT - 1u] = 0.0f;
	leg_opening.landmark_x = silk_geometry_leg_opening_angles;
	leg_opening.values = silk_geometry_leg_opening_heights;
	leg_opening.slopes = leg_opening_slopes;
	leg_opening.point_count = SILK_GEOMETRY_LEG_OPENING_POINT_COUNT;
	leg_opening.column_count = 1u;

	temporary_mesh.positions = (SilkVec3 *)malloc(vertex_count * sizeof(*temporary_mesh.positions));
	temporary_mesh.normals = (SilkVec3 *)calloc(vertex_count, sizeof(*temporary_mesh.normals));
	temporary_mesh.uvs = (float *)malloc(vertex_count * 2u * sizeof(*temporary_mesh.uvs));
	temporary_mesh.indices = (uint32_t *)malloc(maximum_index_count * sizeof(*temporary_mesh.indices));
	if (temporary_mesh.positions == NULL || temporary_mesh.normals == NULL ||
		temporary_mesh.uvs == NULL || temporary_mesh.indices == NULL)
	{
		goto failure;
	}

	temporary_mesh.vertex_count = vertex_count;
	temporary_mesh.side = side;
	for (column_index = 0u; column_index <= SILK_GEOMETRY_LEG_GRID_COLUMNS; ++column_index)
	{
		double u = (double)column_index / (double)SILK_GEOMETRY_LEG_GRID_COLUMNS;
		double angle = (u - 0.5) * SILK_GEOMETRY_TAU;
		double theta = atan2(cos(angle), (double)side * sin(angle));

		if (!silk_geometry_sample_leg_course_offset(&leg_opening, theta, &course_offsets[column_index]))
		{
			goto failure;
		}
	}

	for (row_index = 0u; row_index <= SILK_GEOMETRY_LEG_GRID_ROWS; ++row_index)
	{
		double v = (double)row_index / (double)SILK_GEOMETRY_LEG_GRID_ROWS;
		double base_height = v * SILK_GEOMETRY_TORSO_HEIGHT;
		for (column_index = 0u; column_index <= SILK_GEOMETRY_LEG_GRID_COLUMNS; ++column_index)
		{
			size_t vertex_index = row_index * stride + column_index;
			double u = (double)column_index / (double)SILK_GEOMETRY_LEG_GRID_COLUMNS;
			double offset = course_offsets[column_index];
			double influence = silk_geometry_smooth(
				0.0, 0.19,
				fabs(base_height -
					((double)SILK_GEOMETRY_LEG_SADDLE_START_ROW *
						SILK_GEOMETRY_TORSO_HEIGHT /
						(double)SILK_GEOMETRY_LEG_GRID_ROWS)));
			double corrected_height = base_height + offset * (1.0 - influence);
			double normalized_height = corrected_height / SILK_GEOMETRY_TORSO_HEIGHT;
			SilkVec3 point;

			if (!isfinite(normalized_height) || fabs(normalized_height) > (double)FLT_MAX ||
				!silk_geometry_sample_leg_point(
					profiles,
					arch_offsets,
					(float)u,
					(float)normalized_height,
					side,
					0.0f,
					&point))
			{
				goto failure;
			}

			temporary_mesh.positions[vertex_index] = point;
			temporary_mesh.uvs[2u * vertex_index] = (float)u;
			temporary_mesh.uvs[2u * vertex_index + 1u] = (float)v;
		}
	}

	for (row_index = 0u; row_index < SILK_GEOMETRY_LEG_GRID_ROWS; ++row_index)
	{
		for (column_index = 0u; column_index < SILK_GEOMETRY_LEG_GRID_COLUMNS; ++column_index)
		{
			double angle = (((double)column_index + 0.5) /
				(double)SILK_GEOMETRY_LEG_GRID_COLUMNS - 0.5) * SILK_GEOMETRY_TAU;
			size_t a;
			size_t b;

			if (row_index >= SILK_GEOMETRY_LEG_SADDLE_START_ROW &&
				(double)side * sin(angle) < -0.70710678118654752440)
			{
				continue;
			}

			a = row_index * stride + column_index;
			b = a + stride;
			if (index_count > maximum_index_count - 6u)
			{
				goto failure;
			}
			temporary_mesh.indices[index_count++] = (uint32_t)a;
			temporary_mesh.indices[index_count++] = (uint32_t)(a + 1u);
			temporary_mesh.indices[index_count++] = (uint32_t)(b + 1u);
			temporary_mesh.indices[index_count++] = (uint32_t)a;
			temporary_mesh.indices[index_count++] = (uint32_t)(b + 1u);
			temporary_mesh.indices[index_count++] = (uint32_t)b;
		}
	}

	temporary_mesh.index_count = index_count;
	for (column_index = 0u; column_index < index_count; column_index += 3u)
	{
		uint32_t index_a = temporary_mesh.indices[column_index];
		uint32_t index_b = temporary_mesh.indices[column_index + 1u];
		uint32_t index_c = temporary_mesh.indices[column_index + 2u];
		SilkVec3 point_a = temporary_mesh.positions[index_a];
		SilkVec3 point_b = temporary_mesh.positions[index_b];
		SilkVec3 point_c = temporary_mesh.positions[index_c];
		double edge_ab_x = (double)point_b.x - (double)point_a.x;
		double edge_ab_y = (double)point_b.y - (double)point_a.y;
		double edge_ab_z = (double)point_b.z - (double)point_a.z;
		double edge_ac_x = (double)point_c.x - (double)point_a.x;
		double edge_ac_y = (double)point_c.y - (double)point_a.y;
		double edge_ac_z = (double)point_c.z - (double)point_a.z;
		double normal_x = edge_ab_y * edge_ac_z - edge_ab_z * edge_ac_y;
		double normal_y = edge_ab_z * edge_ac_x - edge_ab_x * edge_ac_z;
		double normal_z = edge_ab_x * edge_ac_y - edge_ab_y * edge_ac_x;

		if (!silk_geometry_accumulate_mesh_normal(
				&temporary_mesh.normals[index_a], normal_x, normal_y, normal_z) ||
			!silk_geometry_accumulate_mesh_normal(
					&temporary_mesh.normals[index_b], normal_x, normal_y, normal_z) ||
			!silk_geometry_accumulate_mesh_normal(
					&temporary_mesh.normals[index_c], normal_x, normal_y, normal_z))
		{
			goto failure;
		}
	}

	if (!silk_geometry_finalize_leg_chart_normals(&temporary_mesh) ||
		!silk_geometry_compute_mesh_bounds(&temporary_mesh))
	{
		goto failure;
	}

	*result = temporary_mesh;
	return 1;

failure:
	silk_geometry_destroy_mesh(&temporary_mesh);
	return 0;
}

static int silk_geometry_stocking_mesh_is_empty(const SilkStockingMesh *mesh)
{
	return mesh != NULL &&
		mesh->rest_positions == NULL &&
		mesh->rest_normals == NULL &&
		mesh->positions == NULL &&
		mesh->normals == NULL &&
		mesh->rest_wale == NULL &&
		mesh->uvs == NULL &&
		mesh->stretch == NULL &&
		mesh->derived_normal_scratch == NULL &&
		mesh->derived_accumulation_scratch == NULL &&
		mesh->derived_stretch_scratch == NULL &&
		mesh->indices == NULL &&
		mesh->vertex_count == 0u &&
		mesh->index_count == 0u &&
		mesh->bounds_center.x == 0.0f &&
		mesh->bounds_center.y == 0.0f &&
		mesh->bounds_center.z == 0.0f &&
		mesh->bounds_radius == 0.0f &&
		mesh->rest_bounds_center.x == 0.0f &&
		mesh->rest_bounds_center.y == 0.0f &&
		mesh->rest_bounds_center.z == 0.0f &&
		mesh->rest_bounds_radius == 0.0f &&
		mesh->side == 0;
}

void silk_geometry_destroy_stocking_mesh(SilkStockingMesh *mesh)
{
	if (mesh == NULL)
	{
		return;
	}

	free(mesh->rest_positions);
	free(mesh->rest_normals);
	free(mesh->positions);
	free(mesh->normals);
	free(mesh->rest_wale);
	free(mesh->uvs);
	free(mesh->stretch);
	free(mesh->derived_normal_scratch);
	free(mesh->derived_accumulation_scratch);
	free(mesh->derived_stretch_scratch);
	free(mesh->indices);
	memset(mesh, 0, sizeof(*mesh));
}

typedef struct SilkSaddleSection
{
	double normal_y;
	double normal_z;
	double bow;
	double width;
	double relief;
	SilkVec3 left_rail;
	SilkVec3 right_rail;
} SilkSaddleSection;

typedef struct SilkRiseStation
{
	size_t edge_index;
	double u;
	double v;
	double normal_y;
	double normal_z;
	double bow;
} SilkRiseStation;

static int silk_geometry_sample_saddle_rail(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	double theta,
	double y,
	int side,
	SilkVec3 *result)
{
	double u;
	double v;

	if (profiles == NULL || arch_offsets == NULL || result == NULL ||
		!isfinite(theta) || !isfinite(y) ||
		(side != -1 && side != 1) ||
		fabs(y / SILK_GEOMETRY_TORSO_HEIGHT) > (double)FLT_MAX)
	{
		return 0;
	}

	u = 0.5 + atan2((double)side * cos(theta), sin(theta)) / SILK_GEOMETRY_TAU;
	v = y / SILK_GEOMETRY_TORSO_HEIGHT;
	if (!isfinite(u) || !isfinite(v) || fabs(u) > (double)FLT_MAX ||
		fabs(v) > (double)FLT_MAX)
	{
		return 0;
	}

	return silk_geometry_sample_leg_point(
		profiles, arch_offsets, (float)u, (float)v, side, 0.0f, result);
}

static int silk_geometry_sample_saddle_section(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	const SilkTightsCourseMap *course_map,
	double theta,
	double y,
	SilkSaddleSection *result)
{
	const double saddle_angle = 0.75 * SILK_GEOMETRY_PI;
	const double normal_delta = 0.0015;
	const double crown_delta = 0.001;
	SilkCurveView leg_opening;
	SilkSaddleSection section;
	SilkVec3 along_before;
	SilkVec3 along_after;
	SilkVec3 across_before;
	SilkVec3 across_after;
	SilkVec3 up_before;
	SilkVec3 up_after;
	double angle;
	double cut_height;
	double front;
	double along_y;
	double along_z;
	double tangent_length;
	double u;
	double across_x;
	double across_y;
	double across_z;
	double up_x;
	double up_y;
	double up_z;
	double normal_x;
	double normal_y;
	double normal_z;
	double slope;
	double limit;
	double y_before;
	double y_after;

	if (profiles == NULL || arch_offsets == NULL || course_map == NULL ||
		course_map->initialized != 1 || result == NULL ||
		!isfinite(theta) || !isfinite(y) || fabs(y) > (double)FLT_MAX)
	{
		return 0;
	}

	leg_opening.landmark_x = silk_geometry_leg_opening_angles;
	leg_opening.values = silk_geometry_leg_opening_heights;
	leg_opening.slopes = course_map->opening_slopes;
	leg_opening.point_count = SILK_GEOMETRY_LEG_OPENING_POINT_COUNT;
	leg_opening.column_count = 1u;

	if (!silk_geometry_sample_leg_cut_height(&leg_opening, theta, &cut_height))
	{
		return 0;
	}

	angle = fabs(atan2(sin(theta), cos(theta)));
	if (angle >= saddle_angle - 0.00001 && fabs(y - cut_height) < 0.0002)
	{
		double before_cut;
		double after_cut;

		if (!silk_geometry_sample_leg_cut_height(
				&leg_opening, theta - normal_delta, &before_cut) ||
			!silk_geometry_sample_leg_cut_height(
				&leg_opening, theta + normal_delta, &after_cut) ||
			!silk_geometry_sample_saddle_rail(
				profiles, arch_offsets, theta + normal_delta, after_cut, 1, &along_before) ||
			!silk_geometry_sample_saddle_rail(
				profiles, arch_offsets, theta - normal_delta, before_cut, 1, &along_after))
		{
			return 0;
		}
	}
	else
	{
		front = sin(theta) > 0.0 ? 1.0 : -1.0;
		y_before = y - normal_delta * front;
		y_after = y + normal_delta * front;
		if (!silk_geometry_sample_saddle_rail(
				profiles, arch_offsets, theta, y_before, 1, &along_before) ||
			!silk_geometry_sample_saddle_rail(
				profiles, arch_offsets, theta, y_after, 1, &along_after))
		{
			return 0;
		}
	}

	along_y = (double)along_before.y - (double)along_after.y;
	along_z = (double)along_before.z - (double)along_after.z;
	tangent_length = hypot(along_y, along_z);
	if (!isfinite(tangent_length))
	{
		return 0;
	}
	if (tangent_length > 0.0)
	{
		section.normal_y = along_z / tangent_length;
		section.normal_z = -along_y / tangent_length;
	}
	else
	{
		section.normal_y = 0.0;
		section.normal_z = 0.0;
	}

	if (!silk_geometry_sample_saddle_rail(
			profiles, arch_offsets, theta, y, -1, &section.left_rail) ||
		!silk_geometry_sample_saddle_rail(
			profiles, arch_offsets, theta, y, 1, &section.right_rail))
	{
		return 0;
	}
	section.width = (double)section.right_rail.x - (double)section.left_rail.x;
	if (!isfinite(section.width))
	{
		return 0;
	}

	u = 0.5 + atan2(cos(theta), sin(theta)) / SILK_GEOMETRY_TAU;
	y_before = (y - crown_delta) / SILK_GEOMETRY_TORSO_HEIGHT;
	y_after = (y + crown_delta) / SILK_GEOMETRY_TORSO_HEIGHT;
	if (!silk_geometry_sample_leg_point(
			profiles, arch_offsets, (float)(u + crown_delta),
			(float)(y / SILK_GEOMETRY_TORSO_HEIGHT), 1, 0.0f, &across_after) ||
		!silk_geometry_sample_leg_point(
			profiles, arch_offsets, (float)(u - crown_delta),
			(float)(y / SILK_GEOMETRY_TORSO_HEIGHT), 1, 0.0f, &across_before) ||
		!silk_geometry_sample_leg_point(
			profiles, arch_offsets, (float)u, (float)y_after, 1, 0.0f, &up_after) ||
		!silk_geometry_sample_leg_point(
			profiles, arch_offsets, (float)u, (float)y_before, 1, 0.0f, &up_before))
	{
		return 0;
	}

	across_x = (double)across_after.x - (double)across_before.x;
	across_y = (double)across_after.y - (double)across_before.y;
	across_z = (double)across_after.z - (double)across_before.z;
	up_x = (double)up_after.x - (double)up_before.x;
	up_y = (double)up_after.y - (double)up_before.y;
	up_z = (double)up_after.z - (double)up_before.z;
	normal_x = across_y * up_z - across_z * up_y;
	normal_y = across_z * up_x - across_x * up_z;
	normal_z = across_x * up_y - across_y * up_x;
	if (!silk_geometry_normalize_components(&normal_x, &normal_y, &normal_z))
	{
		return 0;
	}

	slope = normal_x / fmax(0.20,
		normal_y * section.normal_y + normal_z * section.normal_z);
	limit = 0.62 + (0.24 - 0.62) *
		silk_geometry_smooth(-0.58, 0.48, section.normal_z) +
		0.56 * silk_geometry_gaussian(section.normal_z, 0.0, 0.43);
	section.bow = 0.25 * section.width * limit * tanh(slope / limit);
	section.relief = 0.008 * silk_geometry_smooth(0.022, 0.087, section.width) *
		silk_geometry_smooth(-0.17, -0.030, (double)section.left_rail.z) *
		(1.0 - silk_geometry_smooth(3.29, 3.51, (double)section.left_rail.y));
	if (!isfinite(section.normal_y) || !isfinite(section.normal_z) ||
		!isfinite(section.bow) || !isfinite(section.relief))
	{
		return 0;
	}

	*result = section;
	return 1;
}

static int silk_geometry_sample_course_height_at_theta(
	const SilkCurveView *leg_opening,
	double theta,
	double base_height,
	double *result)
{
	double course_offset;
	double saddle_course;
	double height;

	if (leg_opening == NULL || result == NULL || !isfinite(base_height) ||
		!silk_geometry_sample_leg_course_offset(leg_opening, theta, &course_offset))
	{
		return 0;
	}

	saddle_course =
		(double)SILK_GEOMETRY_LEG_SADDLE_START_ROW *
		SILK_GEOMETRY_TORSO_HEIGHT /
		(double)SILK_GEOMETRY_LEG_GRID_ROWS;
	height = base_height + course_offset *
		(1.0 - silk_geometry_smooth(0.0, 0.19, fabs(base_height - saddle_course)));
	if (!isfinite(height) || fabs(height) > (double)FLT_MAX)
	{
		return 0;
	}

	*result = height;
	return 1;
}

int silk_geometry_build_pelvic_saddle_mesh(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	const SilkTightsCourseMap *course_map,
	SilkGeometryMesh *result)
{
	const size_t columns = (size_t)SILK_GEOMETRY_PELVIC_SADDLE_COLUMNS;
	const size_t rows = (size_t)SILK_GEOMETRY_PELVIC_SADDLE_ROWS;
	const size_t stride = columns + 1u;
	const size_t vertex_count =
		(size_t)SILK_GEOMETRY_PELVIC_SADDLE_VERTEX_COUNT;
	const size_t maximum_index_count =
		(size_t)SILK_GEOMETRY_PELVIC_SADDLE_INDEX_COUNT;
	const size_t section_capacity = rows + 1u;
	const double saddle_angle = 0.75 * SILK_GEOMETRY_PI;
	SilkSaddleSection sections[SILK_GEOMETRY_PELVIC_SADDLE_ROWS + 1u];
	SilkCurveView leg_opening;
	SilkGeometryMesh temporary_mesh = {0};
	size_t section_count = 0u;
	size_t row_index;
	size_t column_index;
	size_t index_count = 0u;

	if (profiles == NULL || profiles->initialized != 1 ||
		arch_offsets == NULL || arch_offsets->initialized != 1 ||
		course_map == NULL || course_map->initialized != 1 ||
		!silk_geometry_mesh_is_empty(result) ||
		vertex_count > (size_t)UINT32_MAX ||
		vertex_count > SIZE_MAX / sizeof(*temporary_mesh.positions) ||
		vertex_count > SIZE_MAX / sizeof(*temporary_mesh.normals) ||
		vertex_count > SIZE_MAX / (2u * sizeof(*temporary_mesh.uvs)) ||
		maximum_index_count > SIZE_MAX / sizeof(*temporary_mesh.indices))
	{
		return 0;
	}

	leg_opening.landmark_x = silk_geometry_leg_opening_angles;
	leg_opening.values = silk_geometry_leg_opening_heights;
	leg_opening.slopes = course_map->opening_slopes;
	leg_opening.point_count = SILK_GEOMETRY_LEG_OPENING_POINT_COUNT;
	leg_opening.column_count = 1u;

	for (row_index = (size_t)SILK_GEOMETRY_LEG_SADDLE_END_ROW;
		row_index > (size_t)SILK_GEOMETRY_LEG_SADDLE_START_ROW;
		--row_index)
	{
		double base_height = (double)row_index *
			SILK_GEOMETRY_TORSO_HEIGHT /
			(double)SILK_GEOMETRY_LEG_GRID_ROWS;
		double height;

		if (section_count >= section_capacity ||
			!silk_geometry_sample_course_height_at_theta(
				&leg_opening, saddle_angle, base_height, &height) ||
			!silk_geometry_sample_saddle_section(
				profiles, arch_offsets, course_map, saddle_angle, height,
				&sections[section_count]))
		{
			goto failure;
		}
		++section_count;
	}

	for (row_index = 0u;
		row_index <= (size_t)SILK_GEOMETRY_PELVIC_SADDLE_INTERVALS;
		++row_index)
	{
		double fraction = (double)row_index /
			(double)SILK_GEOMETRY_PELVIC_SADDLE_INTERVALS;
		double theta = saddle_angle +
			(SILK_GEOMETRY_TAU - 2.0 * saddle_angle) * fraction;
		double height;

		if (section_count >= section_capacity ||
			!silk_geometry_sample_saddle_floor(&leg_opening, fraction, &height) ||
			!silk_geometry_sample_saddle_section(
				profiles, arch_offsets, course_map, theta, height,
				&sections[section_count]))
		{
			goto failure;
		}
		++section_count;
	}

	for (row_index =
			(size_t)SILK_GEOMETRY_LEG_SADDLE_START_ROW + 1u;
		row_index <= (size_t)SILK_GEOMETRY_LEG_SADDLE_END_ROW;
		++row_index)
	{
		double base_height = (double)row_index *
			SILK_GEOMETRY_TORSO_HEIGHT /
			(double)SILK_GEOMETRY_LEG_GRID_ROWS;
		double height;

		if (section_count >= section_capacity ||
			!silk_geometry_sample_course_height_at_theta(
				&leg_opening, -saddle_angle, base_height, &height) ||
			!silk_geometry_sample_saddle_section(
				profiles, arch_offsets, course_map, -saddle_angle, height,
				&sections[section_count]))
		{
			goto failure;
		}
		++section_count;
	}

	if (section_count != section_capacity)
	{
		goto failure;
	}

	temporary_mesh.positions =
		(SilkVec3 *)malloc(vertex_count * sizeof(*temporary_mesh.positions));
	temporary_mesh.normals =
		(SilkVec3 *)calloc(vertex_count, sizeof(*temporary_mesh.normals));
	temporary_mesh.uvs =
		(float *)malloc(2u * vertex_count * sizeof(*temporary_mesh.uvs));
	temporary_mesh.indices =
		(uint32_t *)malloc(maximum_index_count * sizeof(*temporary_mesh.indices));
	if (temporary_mesh.positions == NULL || temporary_mesh.normals == NULL ||
		temporary_mesh.uvs == NULL || temporary_mesh.indices == NULL)
	{
		goto failure;
	}

	temporary_mesh.vertex_count = vertex_count;
	temporary_mesh.side = 0;
	for (row_index = 0u; row_index <= rows; ++row_index)
	{
		double v = (double)row_index / (double)rows;
		double section_position = v * (double)(section_count - 1u);
		size_t section_index = (size_t)floor(section_position + 0.5);
		const SilkSaddleSection *section;

		if (section_index >= section_count)
		{
			goto failure;
		}
		section = &sections[section_index];
		for (column_index = 0u; column_index <= columns; ++column_index)
		{
			size_t vertex_index = row_index * stride + column_index;
			double u = (double)column_index / (double)columns;
			double arch = 4.0 * u * (1.0 - u);
			double across_x = (u - 0.5) * section->width;
			double across = arch * (section->bow - section->relief * arch *
				silk_geometry_gaussian(across_x, 0.0, 0.029));
			double x = (double)section->left_rail.x +
				((double)section->right_rail.x - (double)section->left_rail.x) * u;
			double y = (double)section->left_rail.y +
				((double)section->right_rail.y - (double)section->left_rail.y) * u +
				section->normal_y * across;
			double z = (double)section->left_rail.z +
				((double)section->right_rail.z - (double)section->left_rail.z) * u +
				section->normal_z * across;

			if (!isfinite(x) || !isfinite(y) || !isfinite(z) ||
				fabs(x) > (double)FLT_MAX || fabs(y) > (double)FLT_MAX ||
				fabs(z) > (double)FLT_MAX)
			{
				goto failure;
			}

			temporary_mesh.positions[vertex_index].x = (float)x;
			temporary_mesh.positions[vertex_index].y = (float)y;
			temporary_mesh.positions[vertex_index].z = (float)z;
			temporary_mesh.uvs[2u * vertex_index] = (float)u;
			temporary_mesh.uvs[2u * vertex_index + 1u] = (float)v;
			if (!silk_geometry_valid_point(temporary_mesh.positions[vertex_index]))
			{
				goto failure;
			}
		}
	}

	for (row_index = 0u; row_index < rows; ++row_index)
	{
		for (column_index = 0u; column_index < columns; ++column_index)
		{
			size_t a = row_index * stride + column_index;
			size_t b = a + stride;

			if (index_count > maximum_index_count - 6u)
			{
				goto failure;
			}

			/* Reverse grid winding to match the source pelvicSaddle. */
			temporary_mesh.indices[index_count++] = (uint32_t)a;
			temporary_mesh.indices[index_count++] = (uint32_t)(b + 1u);
			temporary_mesh.indices[index_count++] = (uint32_t)(a + 1u);
			temporary_mesh.indices[index_count++] = (uint32_t)a;
			temporary_mesh.indices[index_count++] = (uint32_t)b;
			temporary_mesh.indices[index_count++] = (uint32_t)(b + 1u);
		}
	}

	if (index_count != maximum_index_count)
	{
		goto failure;
	}
	temporary_mesh.index_count = index_count;
	for (row_index = 0u; row_index < index_count; row_index += 3u)
	{
		uint32_t index_a = temporary_mesh.indices[row_index];
		uint32_t index_b = temporary_mesh.indices[row_index + 1u];
		uint32_t index_c = temporary_mesh.indices[row_index + 2u];
		SilkVec3 point_a;
		SilkVec3 point_b;
		SilkVec3 point_c;
		double edge_ab_x;
		double edge_ab_y;
		double edge_ab_z;
		double edge_ac_x;
		double edge_ac_y;
		double edge_ac_z;
		double normal_x;
		double normal_y;
		double normal_z;

		if ((size_t)index_a >= vertex_count || (size_t)index_b >= vertex_count ||
			(size_t)index_c >= vertex_count)
		{
			goto failure;
		}

		point_a = temporary_mesh.positions[index_a];
		point_b = temporary_mesh.positions[index_b];
		point_c = temporary_mesh.positions[index_c];
		edge_ab_x = (double)point_b.x - (double)point_a.x;
		edge_ab_y = (double)point_b.y - (double)point_a.y;
		edge_ab_z = (double)point_b.z - (double)point_a.z;
		edge_ac_x = (double)point_c.x - (double)point_a.x;
		edge_ac_y = (double)point_c.y - (double)point_a.y;
		edge_ac_z = (double)point_c.z - (double)point_a.z;
		normal_x = edge_ab_y * edge_ac_z - edge_ab_z * edge_ac_y;
		normal_y = edge_ab_z * edge_ac_x - edge_ab_x * edge_ac_z;
		normal_z = edge_ab_x * edge_ac_y - edge_ab_y * edge_ac_x;
		if (!silk_geometry_accumulate_mesh_normal(
				&temporary_mesh.normals[index_a], normal_x, normal_y, normal_z) ||
			!silk_geometry_accumulate_mesh_normal(
				&temporary_mesh.normals[index_b], normal_x, normal_y, normal_z) ||
			!silk_geometry_accumulate_mesh_normal(
				&temporary_mesh.normals[index_c], normal_x, normal_y, normal_z))
		{
			goto failure;
		}
	}

	if (!silk_geometry_finalize_grid_normals(&temporary_mesh, columns, rows) ||
		!silk_geometry_compute_mesh_bounds(&temporary_mesh))
	{
		goto failure;
	}

	*result = temporary_mesh;
	return 1;

failure:
	silk_geometry_destroy_mesh(&temporary_mesh);
	return 0;
}


typedef struct SilkGeometryBriefsEdge
{
	uint32_t vertex;
	uint32_t inside;
} SilkGeometryBriefsEdge;

typedef struct SilkGeometryBriefsFrame
{
	SilkVec3 point;
	SilkVec3 normal;
	SilkVec3 inward;
} SilkGeometryBriefsFrame;

typedef struct SilkGeometryBriefsFaceSample
{
	int64_t cell_x;
	int64_t cell_y;
	int64_t cell_z;
	size_t face_index;
	double center_x;
	double center_y;
	double center_z;
	double normal_x;
	double normal_y;
	double normal_z;
} SilkGeometryBriefsFaceSample;

static int silk_geometry_briefs_compare_face_samples(
	const void *left_pointer,
	const void *right_pointer)
{
	const SilkGeometryBriefsFaceSample *left =
		(const SilkGeometryBriefsFaceSample *)left_pointer;
	const SilkGeometryBriefsFaceSample *right =
		(const SilkGeometryBriefsFaceSample *)right_pointer;

	if (left->cell_x != right->cell_x)
	{
		return left->cell_x < right->cell_x ? -1 : 1;
	}
	if (left->cell_y != right->cell_y)
	{
		return left->cell_y < right->cell_y ? -1 : 1;
	}
	if (left->cell_z != right->cell_z)
	{
		return left->cell_z < right->cell_z ? -1 : 1;
	}
	if (left->face_index != right->face_index)
	{
		return left->face_index < right->face_index ? -1 : 1;
	}
	return 0;
}

static int silk_geometry_briefs_cell_coordinate(double value, int64_t *result)
{
	double cell;

	if (result == NULL || !isfinite(value))
	{
		return 0;
	}
	cell = floor(value / 0.054);
	if (!isfinite(cell) ||
		cell <= (double)INT64_MIN + 2.0 ||
		cell >= (double)INT64_MAX - 2.0)
	{
		return 0;
	}
	*result = (int64_t)cell;
	return 1;
}

static size_t silk_geometry_briefs_find_face_cell(
	const SilkGeometryBriefsFaceSample *faces,
	size_t face_count,
	int64_t cell_x,
	int64_t cell_y,
	int64_t cell_z)
{
	size_t lower = 0u;
	size_t upper = face_count;

	while (lower < upper)
	{
		size_t middle = lower + (upper - lower) / 2u;
		const SilkGeometryBriefsFaceSample *face = &faces[middle];
		int comparison = 0;

		if (face->cell_x != cell_x)
		{
			comparison = face->cell_x < cell_x ? -1 : 1;
		}
		else if (face->cell_y != cell_y)
		{
			comparison = face->cell_y < cell_y ? -1 : 1;
		}
		else if (face->cell_z != cell_z)
		{
			comparison = face->cell_z < cell_z ? -1 : 1;
		}

		if (comparison < 0)
		{
			lower = middle + 1u;
		}
		else
		{
			upper = middle;
		}
	}
	return lower;
}

static int silk_geometry_briefs_sample_saddle_triangle(
	const SilkGeometryMesh *mesh,
	size_t columns,
	size_t rows,
	double u,
	double v,
	double ease,
	SilkVec3 *result)
{
	size_t stride;
	size_t column;
	size_t row;
	size_t base_index;
	size_t vertex_indices[3];
	double weights[3];
	double scaled_column;
	double scaled_row;
	double position_x = 0.0;
	double position_y = 0.0;
	double position_z = 0.0;
	double normal_x = 0.0;
	double normal_y = 0.0;
	double normal_z = 0.0;
	double normal_length;
	SilkVec3 point;

	if (mesh == NULL || result == NULL ||
		mesh->positions == NULL || mesh->normals == NULL ||
		columns == 0u || rows == 0u ||
		columns == SIZE_MAX || rows == SIZE_MAX ||
		columns + 1u > SIZE_MAX / (rows + 1u) ||
		mesh->vertex_count != (columns + 1u) * (rows + 1u) ||
		!isfinite(u) || !isfinite(v) || !isfinite(ease) ||
		u < 0.0 || u > 1.0 || v < 0.0 || v > 1.0)
	{
		return 0;
	}

	stride = columns + 1u;
	scaled_column = u * (double)columns;
	scaled_row = v * (double)rows;
	if (!isfinite(scaled_column) || !isfinite(scaled_row))
	{
		return 0;
	}
	column = (size_t)floor(scaled_column);
	row = (size_t)floor(scaled_row);
	if (column >= columns)
	{
		column = columns - 1u;
	}
	if (row >= rows)
	{
		row = rows - 1u;
	}

	{
		double delta_u = scaled_column - (double)column;
		double delta_v = scaled_row - (double)row;

		base_index = row * stride + column;
		if (delta_u >= delta_v)
		{
			vertex_indices[0] = base_index;
			vertex_indices[1] = base_index + 1u;
			vertex_indices[2] = base_index + stride + 1u;
			weights[0] = 1.0 - delta_u;
			weights[1] = delta_u - delta_v;
			weights[2] = delta_v;
		}
		else
		{
			vertex_indices[0] = base_index;
			vertex_indices[1] = base_index + stride;
			vertex_indices[2] = base_index + stride + 1u;
			weights[0] = 1.0 - delta_v;
			weights[1] = delta_v - delta_u;
			weights[2] = delta_u;
		}
	}

	{
		size_t corner;
		for (corner = 0u; corner < 3u; ++corner)
		{
			SilkVec3 position = mesh->positions[vertex_indices[corner]];
			SilkVec3 normal = mesh->normals[vertex_indices[corner]];

			if (!silk_geometry_valid_point(position) ||
				!silk_geometry_valid_point(normal))
			{
				return 0;
			}
			position_x += (double)position.x * weights[corner];
			position_y += (double)position.y * weights[corner];
			position_z += (double)position.z * weights[corner];
			normal_x += (double)normal.x * weights[corner];
			normal_y += (double)normal.y * weights[corner];
			normal_z += (double)normal.z * weights[corner];
		}
	}

	normal_length = hypot(hypot(normal_x, normal_y), normal_z);
	if (!isfinite(normal_length) ||
		!isfinite(position_x) || !isfinite(position_y) || !isfinite(position_z))
	{
		return 0;
	}
	if (normal_length > 0.0)
	{
		normal_x /= normal_length;
		normal_y /= normal_length;
		normal_z /= normal_length;
	}
	position_x += normal_x * ease;
	position_y += normal_y * ease;
	position_z += normal_z * ease;
	if (!isfinite(position_x) || !isfinite(position_y) || !isfinite(position_z) ||
		fabs(position_x) > (double)FLT_MAX ||
		fabs(position_y) > (double)FLT_MAX ||
		fabs(position_z) > (double)FLT_MAX)
	{
		return 0;
	}

	point.x = (float)position_x;
	point.y = (float)position_y;
	point.z = (float)position_z;
	if (!silk_geometry_valid_point(point))
	{
		return 0;
	}
	*result = point;
	return 1;
}

static int silk_geometry_briefs_append_vertex(
	SilkGeometryMesh *mesh,
	size_t vertex_capacity,
	SilkVec3 position,
	double u,
	double v,
	uint32_t *result)
{
	size_t index;

	if (mesh == NULL || result == NULL ||
		mesh->positions == NULL || mesh->normals == NULL || mesh->uvs == NULL ||
		mesh->vertex_count >= vertex_capacity ||
		mesh->vertex_count >= (size_t)UINT32_MAX ||
		!silk_geometry_valid_point(position) ||
		!isfinite(u) || !isfinite(v) ||
		fabs(u) > (double)FLT_MAX || fabs(v) > (double)FLT_MAX)
	{
		return 0;
	}

	index = mesh->vertex_count;
	mesh->positions[index] = position;
	mesh->uvs[2u * index] = (float)u;
	mesh->uvs[2u * index + 1u] = (float)v;
	mesh->normals[index] = (SilkVec3){0.0f, 0.0f, 0.0f};
	mesh->vertex_count = index + 1u;
	*result = (uint32_t)index;
	return 1;
}

static int silk_geometry_briefs_append_quad(
	SilkGeometryMesh *mesh,
	size_t index_capacity,
	uint32_t a,
	uint32_t b,
	uint32_t c,
	uint32_t d,
	int flip)
{
	size_t index = mesh != NULL ? mesh->index_count : 0u;

	if (mesh == NULL || mesh->indices == NULL ||
		index > index_capacity || index_capacity - index < 6u ||
		(size_t)a >= mesh->vertex_count ||
		(size_t)b >= mesh->vertex_count ||
		(size_t)c >= mesh->vertex_count ||
		(size_t)d >= mesh->vertex_count)
	{
		return 0;
	}

	if (flip)
	{
		mesh->indices[index++] = a;
		mesh->indices[index++] = d;
		mesh->indices[index++] = b;
		mesh->indices[index++] = a;
		mesh->indices[index++] = c;
		mesh->indices[index++] = d;
	}
	else
	{
		mesh->indices[index++] = a;
		mesh->indices[index++] = b;
		mesh->indices[index++] = d;
		mesh->indices[index++] = a;
		mesh->indices[index++] = d;
		mesh->indices[index++] = c;
	}
	mesh->index_count = index;
	return 1;
}

static int silk_geometry_briefs_compute_normals(SilkGeometryMesh *mesh)
{
	size_t index;

	if (mesh == NULL || mesh->positions == NULL || mesh->normals == NULL ||
		mesh->indices == NULL || mesh->vertex_count == 0u ||
		mesh->index_count == 0u || mesh->index_count % 3u != 0u)
	{
		return 0;
	}

	memset(mesh->normals, 0, mesh->vertex_count * sizeof(*mesh->normals));
	for (index = 0u; index < mesh->index_count; index += 3u)
	{
		uint32_t index_a = mesh->indices[index];
		uint32_t index_b = mesh->indices[index + 1u];
		uint32_t index_c = mesh->indices[index + 2u];
		SilkVec3 point_a;
		SilkVec3 point_b;
		SilkVec3 point_c;
		double ab_x;
		double ab_y;
		double ab_z;
		double ac_x;
		double ac_y;
		double ac_z;
		double normal_x;
		double normal_y;
		double normal_z;

		if ((size_t)index_a >= mesh->vertex_count ||
			(size_t)index_b >= mesh->vertex_count ||
			(size_t)index_c >= mesh->vertex_count)
		{
			return 0;
		}

		point_a = mesh->positions[index_a];
		point_b = mesh->positions[index_b];
		point_c = mesh->positions[index_c];
		if (!silk_geometry_valid_point(point_a) ||
			!silk_geometry_valid_point(point_b) ||
			!silk_geometry_valid_point(point_c))
		{
			return 0;
		}

		ab_x = (double)point_b.x - (double)point_a.x;
		ab_y = (double)point_b.y - (double)point_a.y;
		ab_z = (double)point_b.z - (double)point_a.z;
		ac_x = (double)point_c.x - (double)point_a.x;
		ac_y = (double)point_c.y - (double)point_a.y;
		ac_z = (double)point_c.z - (double)point_a.z;
		normal_x = ab_y * ac_z - ab_z * ac_y;
		normal_y = ab_z * ac_x - ab_x * ac_z;
		normal_z = ab_x * ac_y - ab_y * ac_x;

		if (!silk_geometry_accumulate_mesh_normal(
				&mesh->normals[index_a], normal_x, normal_y, normal_z) ||
			!silk_geometry_accumulate_mesh_normal(
				&mesh->normals[index_b], normal_x, normal_y, normal_z) ||
			!silk_geometry_accumulate_mesh_normal(
				&mesh->normals[index_c], normal_x, normal_y, normal_z))
		{
			return 0;
		}
	}

	for (index = 0u; index < mesh->vertex_count; ++index)
	{
		SilkVec3 *normal = &mesh->normals[index];
		double length = sqrt(
			(double)normal->x * (double)normal->x +
			(double)normal->y * (double)normal->y +
			(double)normal->z * (double)normal->z);

		if (!isfinite(length))
		{
			return 0;
		}
		if (length > 0.0)
		{
			normal->x = (float)((double)normal->x / length);
			normal->y = (float)((double)normal->y / length);
			normal->z = (float)((double)normal->z / length);
		}
	}
	return 1;
}

static int silk_geometry_briefs_smooth_panel_normals(SilkGeometryMesh *mesh)
{
	const double radius = 0.054;
	const double radius_squared = radius * radius;
	SilkGeometryBriefsFaceSample *faces;
	size_t maximum_face_count;
	size_t face_count = 0u;
	size_t face_index;
	size_t vertex_index;

	if (mesh == NULL || mesh->positions == NULL || mesh->normals == NULL ||
		mesh->indices == NULL || mesh->index_count % 3u != 0u)
	{
		return 0;
	}

	maximum_face_count = mesh->index_count / 3u;
	if (maximum_face_count == 0u ||
		maximum_face_count > SIZE_MAX / sizeof(*faces))
	{
		return 0;
	}
	faces = (SilkGeometryBriefsFaceSample *)malloc(
		maximum_face_count * sizeof(*faces));
	if (faces == NULL)
	{
		return 0;
	}

	for (face_index = 0u; face_index < maximum_face_count; ++face_index)
	{
		uint32_t index_a = mesh->indices[3u * face_index];
		uint32_t index_b = mesh->indices[3u * face_index + 1u];
		uint32_t index_c = mesh->indices[3u * face_index + 2u];
		SilkVec3 point_a;
		SilkVec3 point_b;
		SilkVec3 point_c;
		double center_x;
		double center_y;
		double center_z;
		double ab_x;
		double ab_y;
		double ab_z;
		double ac_x;
		double ac_y;
		double ac_z;
		double normal_x;
		double normal_y;
		double normal_z;
		double length_squared;
		SilkGeometryBriefsFaceSample *face;

		if ((size_t)index_a >= mesh->vertex_count ||
			(size_t)index_b >= mesh->vertex_count ||
			(size_t)index_c >= mesh->vertex_count)
		{
			free(faces);
			return 0;
		}
		point_a = mesh->positions[index_a];
		point_b = mesh->positions[index_b];
		point_c = mesh->positions[index_c];
		center_x = ((double)point_a.x + (double)point_b.x + (double)point_c.x) / 3.0;
		center_y = ((double)point_a.y + (double)point_b.y + (double)point_c.y) / 3.0;
		center_z = ((double)point_a.z + (double)point_b.z + (double)point_c.z) / 3.0;
		if (fabs(center_x) > 0.32 || center_y > 3.66)
		{
			continue;
		}

		ab_x = (double)point_b.x - (double)point_a.x;
		ab_y = (double)point_b.y - (double)point_a.y;
		ab_z = (double)point_b.z - (double)point_a.z;
		ac_x = (double)point_c.x - (double)point_a.x;
		ac_y = (double)point_c.y - (double)point_a.y;
		ac_z = (double)point_c.z - (double)point_a.z;
		normal_x = ab_y * ac_z - ab_z * ac_y;
		normal_y = ab_z * ac_x - ab_x * ac_z;
		normal_z = ab_x * ac_y - ab_y * ac_x;
		length_squared = normal_x * normal_x +
			normal_y * normal_y + normal_z * normal_z;
		if (!isfinite(length_squared))
		{
			free(faces);
			return 0;
		}
		if (length_squared < 1.0e-16)
		{
			continue;
		}

		face = &faces[face_count];
		face->center_x = center_x;
		face->center_y = center_y;
		face->center_z = center_z;
		face->normal_x = normal_x;
		face->normal_y = normal_y;
		face->normal_z = normal_z;
		face->face_index = face_index;
		if (!silk_geometry_briefs_cell_coordinate(center_x, &face->cell_x) ||
			!silk_geometry_briefs_cell_coordinate(center_y, &face->cell_y) ||
			!silk_geometry_briefs_cell_coordinate(center_z, &face->cell_z))
		{
			free(faces);
			return 0;
		}
		++face_count;
	}

	qsort(
		faces,
		face_count,
		sizeof(*faces),
		silk_geometry_briefs_compare_face_samples);

	for (vertex_index = 0u; vertex_index < mesh->vertex_count; ++vertex_index)
	{
		SilkVec3 point = mesh->positions[vertex_index];
		SilkVec3 local_normal = mesh->normals[vertex_index];
		double weight =
			(1.0 - silk_geometry_smooth(0.19, 0.27, fabs((double)point.x))) *
			(1.0 - silk_geometry_smooth(3.52, 3.60, (double)point.y));
		double mean_x = 0.0;
		double mean_y = 0.0;
		double mean_z = 0.0;
		int dx;
		int dy;
		int dz;

		if (weight <= 0.0)
		{
			continue;
		}

		{
			int64_t cell_x;
			int64_t cell_y;
			int64_t cell_z;

			if (!silk_geometry_briefs_cell_coordinate((double)point.x, &cell_x) ||
				!silk_geometry_briefs_cell_coordinate((double)point.y, &cell_y) ||
				!silk_geometry_briefs_cell_coordinate((double)point.z, &cell_z))
			{
				free(faces);
				return 0;
			}

			for (dx = -1; dx <= 1; ++dx)
			{
				for (dy = -1; dy <= 1; ++dy)
				{
					for (dz = -1; dz <= 1; ++dz)
					{
						int64_t target_x = cell_x + (int64_t)dx;
						int64_t target_y = cell_y + (int64_t)dy;
						int64_t target_z = cell_z + (int64_t)dz;
						size_t candidate = silk_geometry_briefs_find_face_cell(
							faces, face_count, target_x, target_y, target_z);

						while (candidate < face_count &&
							faces[candidate].cell_x == target_x &&
							faces[candidate].cell_y == target_y &&
							faces[candidate].cell_z == target_z)
						{
							const SilkGeometryBriefsFaceSample *face = &faces[candidate];
							double delta_x = (double)point.x - face->center_x;
							double delta_y = (double)point.y - face->center_y;
							double delta_z = (double)point.z - face->center_z;
							double distance_squared =
								delta_x * delta_x + delta_y * delta_y + delta_z * delta_z;
							double local_weight = 1.0 - distance_squared / radius_squared;

							if (local_weight > 0.0)
							{
								double square_weight = local_weight * local_weight;
								mean_x += face->normal_x * square_weight;
								mean_y += face->normal_y * square_weight;
								mean_z += face->normal_z * square_weight;
							}
							++candidate;
						}
					}
				}
			}
		}

		{
			double mean_length = hypot(hypot(mean_x, mean_y), mean_z);
			if (!isfinite(mean_length))
			{
				free(faces);
				return 0;
			}
			if (mean_length > 1.0e-8)
			{
				double inverse_length = 1.0 / mean_length;
				double normalized_x = mean_x * inverse_length;
				double normalized_y = mean_y * inverse_length;
				double normalized_z = mean_z * inverse_length;
				double mixed_x =
					(double)local_normal.x * (1.0 - weight) + normalized_x * weight;
				double mixed_y =
					(double)local_normal.y * (1.0 - weight) + normalized_y * weight;
				double mixed_z =
					(double)local_normal.z * (1.0 - weight) + normalized_z * weight;
				double mixed_length = hypot(hypot(mixed_x, mixed_y), mixed_z);

				if (!isfinite(mixed_length))
				{
					free(faces);
					return 0;
				}
				if (mixed_length > 0.0)
				{
					mesh->normals[vertex_index].x = (float)(mixed_x / mixed_length);
					mesh->normals[vertex_index].y = (float)(mixed_y / mixed_length);
					mesh->normals[vertex_index].z = (float)(mixed_z / mixed_length);
				}
			}
		}
	}

	free(faces);
	return 1;
}

static int silk_geometry_briefs_saddle_station(
	const SilkCurveView *leg_opening,
	double theta,
	double y,
	double *result)
{
	const double edge_angle = 0.75 * SILK_GEOMETRY_PI;
	const double saddle_course =
		(double)SILK_GEOMETRY_LEG_SADDLE_START_ROW *
		SILK_GEOMETRY_TORSO_HEIGHT /
		(double)SILK_GEOMETRY_LEG_GRID_ROWS;
	double station;

	if (leg_opening == NULL || result == NULL ||
		!isfinite(theta) || !isfinite(y))
	{
		return 0;
	}

	if (theta > edge_angle)
	{
		station =
			(double)SILK_GEOMETRY_PELVIC_SADDLE_SIDE_INTERVALS +
			(double)SILK_GEOMETRY_PELVIC_SADDLE_INTERVALS *
				(theta - edge_angle) /
				(SILK_GEOMETRY_TAU - 2.0 * edge_angle);
	}
	else
	{
		double course_offset;
		double corrected_height = y;
		double course;
		size_t iteration;

		if (!silk_geometry_sample_leg_course_offset(
				leg_opening, theta, &course_offset))
		{
			return 0;
		}
		for (iteration = 0u; iteration < 5u; ++iteration)
		{
			double mapped_height = corrected_height +
				course_offset * (1.0 - silk_geometry_smooth(
					0.0, 0.19, fabs(corrected_height - saddle_course)));
			double error = y - mapped_height;

			if (!isfinite(mapped_height) || !isfinite(error))
			{
				return 0;
			}
			corrected_height += error;
		}
		course = corrected_height / SILK_GEOMETRY_TORSO_HEIGHT *
			(double)SILK_GEOMETRY_LEG_GRID_ROWS;
		if (!isfinite(course))
		{
			return 0;
		}
		if (theta > 0.0)
		{
			station = (double)SILK_GEOMETRY_LEG_SADDLE_END_ROW - course;
		}
		else
		{
			station =
				(double)SILK_GEOMETRY_PELVIC_SADDLE_SIDE_INTERVALS +
				(double)SILK_GEOMETRY_PELVIC_SADDLE_INTERVALS +
				course - (double)SILK_GEOMETRY_LEG_SADDLE_START_ROW;
		}
	}

	if (!isfinite(station))
	{
		return 0;
	}
	*result = fmin(
		1.0,
		fmax(0.0, station / (double)SILK_GEOMETRY_PELVIC_SADDLE_ROWS));
	return 1;
}

static int silk_geometry_briefs_make_saddle_row_vertices(
	SilkGeometryMesh *mesh,
	size_t vertex_capacity,
	const SilkGeometryMesh *pelvic_saddle,
	const SilkCurveView *leg_opening,
	uint32_t left_vertex,
	uint32_t right_vertex,
	double theta,
	double y,
	double binding,
	uint32_t row[SILK_GEOMETRY_PELVIC_SADDLE_COLUMNS + 1u])
{
	const size_t across = (size_t)SILK_GEOMETRY_PELVIC_SADDLE_COLUMNS;
	SilkVec3 left_point;
	SilkVec3 right_point;
	SilkVec3 left_sample;
	SilkVec3 right_sample;
	SilkVec3 left_offset;
	SilkVec3 right_offset;
	double width_x;
	double width_y;
	double width_z;
	double width;
	double active;
	double saddle_v;
	size_t column;

	if (mesh == NULL || row == NULL ||
		(size_t)left_vertex >= mesh->vertex_count ||
		(size_t)right_vertex >= mesh->vertex_count ||
		!isfinite(theta) || !isfinite(y) || !isfinite(binding) ||
		!silk_geometry_briefs_saddle_station(leg_opening, theta, y, &saddle_v))
	{
		return 0;
	}

	left_point = mesh->positions[left_vertex];
	right_point = mesh->positions[right_vertex];
	width_x = (double)right_point.x - (double)left_point.x;
	width_y = (double)right_point.y - (double)left_point.y;
	width_z = (double)right_point.z - (double)left_point.z;
	width = sqrt(width_x * width_x + width_y * width_y + width_z * width_z);
	if (!isfinite(width) ||
		!silk_geometry_briefs_sample_saddle_triangle(
			pelvic_saddle, across,
			(size_t)SILK_GEOMETRY_PELVIC_SADDLE_ROWS,
			0.0, saddle_v, 0.010, &left_sample) ||
		!silk_geometry_briefs_sample_saddle_triangle(
			pelvic_saddle, across,
			(size_t)SILK_GEOMETRY_PELVIC_SADDLE_ROWS,
			1.0, saddle_v, 0.010, &right_sample))
	{
		return 0;
	}

	left_offset.x = left_point.x - left_sample.x;
	left_offset.y = left_point.y - left_sample.y;
	left_offset.z = left_point.z - left_sample.z;
	right_offset.x = right_point.x - right_sample.x;
	right_offset.y = right_point.y - right_sample.y;
	right_offset.z = right_point.z - right_sample.z;
	row[0] = left_vertex;
	row[across] = right_vertex;
	active = silk_geometry_smooth(0.0003, 0.022, width);

	for (column = 1u; column < across; ++column)
	{
		double fraction = (double)column / (double)across;
		double inward_left = 1.0 - silk_geometry_smooth(0.0, 0.32, fraction);
		double inward_right = silk_geometry_smooth(0.68, 1.0, fraction);
		double position_x =
			(double)left_point.x + width_x * fraction;
		double position_y =
			(double)left_point.y + width_y * fraction;
		double position_z =
			(double)left_point.z + width_z * fraction;
		SilkVec3 point;
		uint32_t vertex;

		if (active > 0.0)
		{
			SilkVec3 sample;
			double target_x;
			double target_y;
			double target_z;

			if (!silk_geometry_briefs_sample_saddle_triangle(
					pelvic_saddle, across,
					(size_t)SILK_GEOMETRY_PELVIC_SADDLE_ROWS,
					fraction, saddle_v, 0.010, &sample))
			{
				return 0;
			}
			target_x = (double)sample.x +
				(double)left_offset.x * inward_left +
				(double)right_offset.x * inward_right;
			target_y = (double)sample.y +
				(double)left_offset.y * inward_left +
				(double)right_offset.y * inward_right;
			target_z = (double)sample.z +
				(double)left_offset.z * inward_left +
				(double)right_offset.z * inward_right;
			position_x += (target_x - position_x) * active;
			position_y += (target_y - position_y) * active;
			position_z += (target_z - position_z) * active;
		}

		if (!isfinite(position_x) || !isfinite(position_y) ||
			!isfinite(position_z) ||
			fabs(position_x) > (double)FLT_MAX ||
			fabs(position_y) > (double)FLT_MAX ||
			fabs(position_z) > (double)FLT_MAX)
		{
			return 0;
		}
		point.x = (float)position_x;
		point.y = (float)position_y;
		point.z = (float)position_z;
		if (!silk_geometry_briefs_append_vertex(
				mesh, vertex_capacity, point, fraction,
				binding + fmin(fraction, 1.0 - fraction) * width,
				&vertex))
		{
			return 0;
		}
		row[column] = vertex;
	}
	return 1;
}

static int silk_geometry_briefs_bind_route(
	SilkGeometryMesh *mesh,
	size_t vertex_capacity,
	size_t index_capacity,
	const SilkGeometryBriefsEdge *route,
	size_t route_count,
	double width,
	int leg_opening)
{
	static const double profile[7][2] = {
		{-0.10, -0.12},
		{-0.15, 0.03},
		{-0.05, 0.19},
		{0.14, 0.26},
		{0.57, 0.21},
		{0.89, 0.13},
		{1.03, -0.05}
	};
	const size_t profile_count = 7u;
	SilkGeometryBriefsEdge *ring;
	SilkGeometryBriefsFrame *frames;
	size_t ring_count = 0u;
	size_t index;
	double orientation = 0.0;
	int flip;

	if (mesh == NULL || route == NULL || route_count < 3u ||
		!isfinite(width) || width <= 0.0 ||
		route_count > SIZE_MAX / sizeof(*ring) ||
		route_count > SIZE_MAX / sizeof(*frames))
	{
		return 0;
	}
	ring = (SilkGeometryBriefsEdge *)malloc(route_count * sizeof(*ring));
	frames = (SilkGeometryBriefsFrame *)malloc(route_count * sizeof(*frames));
	if (ring == NULL || frames == NULL)
	{
		free(ring);
		free(frames);
		return 0;
	}

	for (index = 0u; index < route_count; ++index)
	{
		uint32_t vertex = route[index].vertex;
		uint32_t inside = route[index].inside;

		if ((size_t)vertex >= mesh->vertex_count ||
			(size_t)inside >= mesh->vertex_count ||
			!silk_geometry_valid_point(mesh->positions[vertex]) ||
			!silk_geometry_valid_point(mesh->positions[inside]))
		{
			free(ring);
			free(frames);
			return 0;
		}
		if (ring_count == 0u)
		{
			ring[ring_count++] = route[index];
		}
		else
		{
			SilkVec3 previous = mesh->positions[ring[ring_count - 1u].vertex];
			SilkVec3 current = mesh->positions[vertex];
			double dx = (double)current.x - (double)previous.x;
			double dy = (double)current.y - (double)previous.y;
			double dz = (double)current.z - (double)previous.z;
			if (dx * dx + dy * dy + dz * dz > 1.0e-7)
			{
				ring[ring_count++] = route[index];
			}
		}
	}
	if (ring_count > 1u)
	{
		SilkVec3 first = mesh->positions[ring[0].vertex];
		SilkVec3 last = mesh->positions[ring[ring_count - 1u].vertex];
		double dx = (double)last.x - (double)first.x;
		double dy = (double)last.y - (double)first.y;
		double dz = (double)last.z - (double)first.z;
		if (dx * dx + dy * dy + dz * dz < 1.0e-7)
		{
			--ring_count;
		}
	}
	if (ring_count < 3u)
	{
		free(ring);
		free(frames);
		return 0;
	}

	for (index = 0u; index < ring_count; ++index)
	{
		size_t previous_index = index == 0u ? ring_count - 1u : index - 1u;
		size_t next_index = index + 1u == ring_count ? 0u : index + 1u;
		SilkVec3 point = mesh->positions[ring[index].vertex];
		SilkVec3 normal = mesh->normals[ring[index].vertex];
		SilkVec3 previous = mesh->positions[ring[previous_index].vertex];
		SilkVec3 next = mesh->positions[ring[next_index].vertex];
		SilkVec3 chord = {
			next.x - previous.x,
			next.y - previous.y,
			next.z - previous.z
		};
		SilkVec3 inward;
		SilkVec3 inside_vector = {
			mesh->positions[ring[index].inside].x - point.x,
			mesh->positions[ring[index].inside].y - point.y,
			mesh->positions[ring[index].inside].z - point.z
		};
		double normal_length = hypot(
			hypot((double)normal.x, (double)normal.y), (double)normal.z);
		double inward_length;
		double inside_length;

		if (!isfinite(normal_length) ||
			!isfinite(chord.x) || !isfinite(chord.y) || !isfinite(chord.z))
		{
			free(ring);
			free(frames);
			return 0;
		}
		if (normal_length > 0.0)
		{
			normal.x = (float)((double)normal.x / normal_length);
			normal.y = (float)((double)normal.y / normal_length);
			normal.z = (float)((double)normal.z / normal_length);
		}
		inward = silk_math_cross_vec3(normal, chord);
		inward_length = hypot(
			hypot((double)inward.x, (double)inward.y), (double)inward.z);
		inside_length = hypot(
			hypot((double)inside_vector.x, (double)inside_vector.y),
			(double)inside_vector.z);
		if (!isfinite(inward_length) || !isfinite(inside_length))
		{
			free(ring);
			free(frames);
			return 0;
		}
		if (inward_length > 0.0)
		{
			inward.x = (float)((double)inward.x / inward_length);
			inward.y = (float)((double)inward.y / inward_length);
			inward.z = (float)((double)inward.z / inward_length);
		}
		if (inside_length > 0.0)
		{
			inside_vector.x = (float)((double)inside_vector.x / inside_length);
			inside_vector.y = (float)((double)inside_vector.y / inside_length);
			inside_vector.z = (float)((double)inside_vector.z / inside_length);
		}

		orientation += silk_math_dot_vec3(inward, inside_vector);
		frames[index].point = point;
		frames[index].normal = normal;
		frames[index].inward = inward;
	}
	if (!isfinite(orientation))
	{
		free(ring);
		free(frames);
		return 0;
	}
	flip = orientation < 0.0;

	{
		size_t first_vertex = mesh->vertex_count;
		/*
		 * Emit every cross-section before writing indices. The next ring
		 * has a higher vertex range and must already exist when the
		 * append-quad bounds checks validate the connecting strip.
		 */
		for (index = 0u; index < ring_count; ++index)
		{
			SilkGeometryBriefsFrame frame = frames[index];
			double local_width = width;
			size_t profile_index;

			if (flip)
			{
				frame.inward.x = -frame.inward.x;
				frame.inward.y = -frame.inward.y;
				frame.inward.z = -frame.inward.z;
			}
			if (leg_opening)
			{
				local_width *= 0.35 + 0.65 *
					silk_geometry_smooth(3.20, 3.46, (double)frame.point.y);
			}
			for (profile_index = 0u; profile_index < profile_count; ++profile_index)
			{
				double profile_u = profile[profile_index][0];
				double profile_height = profile[profile_index][1];
				double offset_u = local_width * profile_u;
				double offset_normal = local_width * profile_height;
				double x = (double)frame.point.x +
					(double)frame.inward.x * offset_u +
					(double)frame.normal.x * offset_normal;
				double y = (double)frame.point.y +
					(double)frame.inward.y * offset_u +
					(double)frame.normal.y * offset_normal;
				double z = (double)frame.point.z +
					(double)frame.inward.z * offset_u +
					(double)frame.normal.z * offset_normal;
				SilkVec3 position;
				uint32_t vertex;

				if (!isfinite(x) || !isfinite(y) || !isfinite(z) ||
					fabs(x) > (double)FLT_MAX ||
					fabs(y) > (double)FLT_MAX ||
					fabs(z) > (double)FLT_MAX)
				{
					free(ring);
					free(frames);
					return 0;
				}
				position.x = (float)x;
				position.y = (float)y;
				position.z = (float)z;
				if (!silk_geometry_briefs_append_vertex(
						mesh, vertex_capacity, position,
						(double)mesh->uvs[2u * ring[index].vertex],
						fmax(0.0, profile_u) * local_width,
						&vertex))
				{
					free(ring);
					free(frames);
					return 0;
				}
			}
		}

		for (index = 0u; index < ring_count; ++index)
		{
			size_t next_index = index + 1u == ring_count ? 0u : index + 1u;
			size_t profile_index;

			for (profile_index = 1u; profile_index < profile_count; ++profile_index)
			{
				uint32_t a = (uint32_t)(first_vertex +
					index * profile_count + profile_index - 1u);
				uint32_t b = (uint32_t)(first_vertex +
					next_index * profile_count + profile_index - 1u);
				if (!silk_geometry_briefs_append_quad(
						mesh, index_capacity, a, b, a + 1u, b + 1u, flip))
				{
					free(ring);
					free(frames);
					return 0;
				}
			}
		}
	}

	free(ring);
	free(frames);
	return 1;
}

static int silk_geometry_briefs_segment_steps(
	double from_angle,
	double to_angle,
	double from_height,
	double to_height,
	size_t *result)
{
	double required_steps;

	if (result == NULL ||
		!isfinite(from_angle) || !isfinite(to_angle) ||
		!isfinite(from_height) || !isfinite(to_height))
	{
		return 0;
	}

	/*
	 * These source landmark tables contain decimal values at two angle
	 * places and three height places. Reconstruct those decimals after loading
	 * them from the native float tables, then perform the same double-precision
	 * divisions and ceil() as the JavaScript source. A global epsilon would
	 * incorrectly remove source intervals whose ratio is slightly above an
	 * integer in JavaScript (for example 0.09 / 0.009).
	 */
	from_angle = round(from_angle * 100.0) / 100.0;
	to_angle = round(to_angle * 100.0) / 100.0;
	from_height = round(from_height * 1000.0) / 1000.0;
	to_height = round(to_height * 1000.0) / 1000.0;
	if (to_angle <= from_angle)
	{
		return 0;
	}

	required_steps = ceil(fmax(
		(to_angle - from_angle) / 1.6,
		fabs(to_height - from_height) / 0.009));
	if (!isfinite(required_steps) || required_steps < 1.0 ||
		required_steps > (double)SIZE_MAX)
	{
		return 0;
	}

	*result = (size_t)required_steps;
	return 1;
}

int silk_geometry_build_briefs_mesh(
	const struct SilkProfileSet *profiles,
	const SilkTightsCourseMap *course_map,
	const SilkGeometryMesh *left_skin,
	const SilkGeometryMesh *right_skin,
	const SilkGeometryMesh *pelvic_saddle,
	SilkGeometryMesh *result)
{
	const size_t rows = (size_t)SILK_GEOMETRY_BRIEFS_PANEL_ROWS;
	const size_t panel_row_count = rows + 1u;
	const size_t saddle_across =
		(size_t)SILK_GEOMETRY_PELVIC_SADDLE_COLUMNS;
	const size_t under_rows =
		2u * (size_t)SILK_GEOMETRY_PELVIC_SADDLE_INTERVALS;
	const double edge_angle = 0.75 * SILK_GEOMETRY_PI;
	SilkCurveView leg_opening;
	SilkGeometryMesh temporary_mesh = {0};
	size_t selected_stations[SILK_GEOMETRY_LEG_OPENING_POINT_COUNT];
	size_t selected_count = 0u;
	size_t columns = 0u;
	size_t stride;
	size_t panel_stride;
	size_t panel_storage_count;
	size_t maximum_ring_count;
	size_t vertex_capacity;
	size_t index_capacity;
	double *angles = NULL;
	uint32_t *panel_vertices = NULL;
	SilkGeometryBriefsEdge *route = NULL;
	SilkVec3 *cloth_normals = NULL;
	uint32_t joins[2][SILK_GEOMETRY_BRIEFS_PANEL_ROWS + 1u][SILK_GEOMETRY_PELVIC_SADDLE_COLUMNS + 1u];
	uint32_t edge_loops[2][SILK_GEOMETRY_PELVIC_SADDLE_INTERVALS * 2u - 1u][2];
	size_t edge_loop_counts[2] = {0u, 0u};
	size_t panel_index_count;
	size_t station_index;
	size_t angle_index = 0u;
	size_t side_index;
	size_t row_index;
	size_t column_index;
	size_t pre_binding_vertex_count;

	if (profiles == NULL || profiles->initialized != 1 ||
		course_map == NULL || course_map->initialized != 1 ||
		left_skin == NULL || right_skin == NULL || pelvic_saddle == NULL ||
		left_skin->side != -1 || right_skin->side != 1 ||
		left_skin->positions == NULL || left_skin->normals == NULL ||
		right_skin->positions == NULL || right_skin->normals == NULL ||
		left_skin->vertex_count != (size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT ||
		right_skin->vertex_count != (size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT ||
		pelvic_saddle->side != 0 ||
		pelvic_saddle->positions == NULL || pelvic_saddle->normals == NULL ||
		pelvic_saddle->indices == NULL ||
		pelvic_saddle->vertex_count !=
			(size_t)SILK_GEOMETRY_PELVIC_SADDLE_VERTEX_COUNT ||
		pelvic_saddle->index_count !=
			(size_t)SILK_GEOMETRY_PELVIC_SADDLE_INDEX_COUNT ||
		!silk_geometry_mesh_is_empty(result))
	{
		return 0;
	}

	for (station_index = 0u;
		station_index < pelvic_saddle->index_count;
		++station_index)
	{
		if ((size_t)pelvic_saddle->indices[station_index] >=
			pelvic_saddle->vertex_count)
		{
			return 0;
		}
	}

	for (station_index = 0u;
		station_index < (size_t)SILK_GEOMETRY_LEG_OPENING_POINT_COUNT;
		++station_index)
	{
		if (fabs((double)silk_geometry_leg_opening_angles[station_index]) <= 135.0)
		{
			selected_stations[selected_count++] = station_index;
		}
	}
	if (selected_count < 2u)
	{
		return 0;
	}

	for (station_index = 1u; station_index < selected_count; ++station_index)
	{
		size_t previous = selected_stations[station_index - 1u];
		size_t current = selected_stations[station_index];
		size_t steps;

		if (!silk_geometry_briefs_segment_steps(
				(double)silk_geometry_leg_opening_angles[previous],
				(double)silk_geometry_leg_opening_angles[current],
				(double)silk_geometry_leg_opening_heights[previous],
				(double)silk_geometry_leg_opening_heights[current],
				&steps) ||
			columns > SIZE_MAX - steps)
		{
			return 0;
		}
		columns += steps;
	}
	if (columns == 0u || columns > (SIZE_MAX - 4299u) / 158u ||
		columns > (SIZE_MAX - 24336u) / 912u)
	{
		return 0;
	}

	stride = columns + 1u;
	if (stride > SIZE_MAX / panel_row_count)
	{
		return 0;
	}
	panel_stride = panel_row_count * stride;
	if (panel_stride > SIZE_MAX / 2u)
	{
		return 0;
	}
	panel_storage_count = 2u * panel_stride;
	maximum_ring_count = 4u * columns + 164u;
	vertex_capacity = 158u * columns + 4299u;
	index_capacity = 912u * columns + 24336u;
	if (vertex_capacity > (size_t)UINT32_MAX ||
		panel_storage_count > SIZE_MAX / sizeof(*panel_vertices) ||
		vertex_capacity > SIZE_MAX / sizeof(*temporary_mesh.positions) ||
		vertex_capacity > SIZE_MAX / sizeof(*temporary_mesh.normals) ||
		vertex_capacity > SIZE_MAX / (2u * sizeof(*temporary_mesh.uvs)) ||
		index_capacity > SIZE_MAX / sizeof(*temporary_mesh.indices) ||
		maximum_ring_count > SIZE_MAX / sizeof(*route))
	{
		return 0;
	}

	angles = (double *)malloc(stride * sizeof(*angles));
	panel_vertices = (uint32_t *)malloc(
		panel_storage_count * sizeof(*panel_vertices));
	route = (SilkGeometryBriefsEdge *)malloc(
		maximum_ring_count * sizeof(*route));
	if (angles == NULL || panel_vertices == NULL || route == NULL)
	{
		goto failure;
	}

	angles[angle_index++] = -edge_angle;
	for (station_index = 1u; station_index < selected_count; ++station_index)
	{
		size_t previous = selected_stations[station_index - 1u];
		size_t current = selected_stations[station_index];
		double from = (double)silk_geometry_leg_opening_angles[previous];
		double to = (double)silk_geometry_leg_opening_angles[current];
		double from_height = (double)silk_geometry_leg_opening_heights[previous];
		double to_height = (double)silk_geometry_leg_opening_heights[current];
		size_t steps;
		size_t step;

		if (!silk_geometry_briefs_segment_steps(
				from, to, from_height, to_height, &steps))
		{
			goto failure;
		}
		for (step = 1u; step <= steps; ++step)
		{
			double degrees = from + (to - from) *
				((double)step / (double)steps);
			if (angle_index >= stride)
			{
				goto failure;
			}
			angles[angle_index++] =
				degrees * SILK_GEOMETRY_PI / 180.0;
		}
	}
	if (angle_index != stride ||
		fabs(angles[0] + edge_angle) > 1.0e-12 ||
		fabs(angles[stride - 1u] - edge_angle) > 1.0e-6)
	{
		goto failure;
	}

	temporary_mesh.positions = (SilkVec3 *)malloc(
		vertex_capacity * sizeof(*temporary_mesh.positions));
	temporary_mesh.normals = (SilkVec3 *)calloc(
		vertex_capacity, sizeof(*temporary_mesh.normals));
	temporary_mesh.uvs = (float *)malloc(
		2u * vertex_capacity * sizeof(*temporary_mesh.uvs));
	temporary_mesh.indices = (uint32_t *)malloc(
		index_capacity * sizeof(*temporary_mesh.indices));
	if (temporary_mesh.positions == NULL || temporary_mesh.normals == NULL ||
		temporary_mesh.uvs == NULL || temporary_mesh.indices == NULL)
	{
		goto failure;
	}
	temporary_mesh.side = 0;

	leg_opening.landmark_x = silk_geometry_leg_opening_angles;
	leg_opening.values = silk_geometry_leg_opening_heights;
	leg_opening.slopes = course_map->opening_slopes;
	leg_opening.point_count = SILK_GEOMETRY_LEG_OPENING_POINT_COUNT;
	leg_opening.column_count = 1u;

	for (side_index = 0u; side_index < 2u; ++side_index)
	{
		int side = side_index == 0u ? -1 : 1;
		for (row_index = 0u; row_index <= rows; ++row_index)
		{
			double parameter = (double)row_index / (double)rows;
			for (column_index = 0u; column_index <= columns; ++column_index)
			{
				double theta = angles[column_index];
				double lower;
				double upper = silk_geometry_sample_brief_waist(theta);
				double binding;
				SilkVec3 point;
				uint32_t vertex;
				size_t panel_offset =
					side_index * panel_stride + row_index * stride + column_index;

				if (!silk_geometry_sample_leg_cut_height(
						&leg_opening, theta, &lower) ||
					!isfinite(upper) || upper <= lower ||
					!silk_geometry_sample_briefs_surface_internal(
						profiles, course_map, left_skin, right_skin,
						(float)theta, side, (float)parameter, 0, &point))
				{
					goto failure;
				}
				binding = fmin(parameter, 1.0 - parameter) * (upper - lower);
				if (!silk_geometry_briefs_append_vertex(
						&temporary_mesh, vertex_capacity, point,
						(double)column_index / (double)columns,
						binding, &vertex))
				{
					goto failure;
				}
				panel_vertices[panel_offset] = vertex;

				if (row_index > 0u && column_index > 0u)
				{
					uint32_t a = panel_vertices[
						side_index * panel_stride +
						(row_index - 1u) * stride + column_index - 1u];
					uint32_t b = panel_vertices[
						side_index * panel_stride +
						(row_index - 1u) * stride + column_index];
					uint32_t c = panel_vertices[
						side_index * panel_stride +
						row_index * stride + column_index - 1u];
					uint32_t d = panel_vertices[panel_offset];

					if (!silk_geometry_briefs_append_quad(
							&temporary_mesh, index_capacity,
							a, b, c, d, side > 0))
					{
						goto failure;
					}
				}
			}
		}
	}

	panel_index_count = temporary_mesh.index_count;
	if (panel_index_count != 2u * rows * columns * 6u)
	{
		goto failure;
	}

	for (side_index = 0u; side_index < 2u; ++side_index)
	{
		size_t column = side_index == 0u ? columns : 0u;
		double theta = column != 0u ? edge_angle : -edge_angle;
		uint32_t previous_join_row[SILK_GEOMETRY_PELVIC_SADDLE_COLUMNS + 1u];

		for (row_index = 0u; row_index <= rows; ++row_index)
		{
			uint32_t left_vertex = panel_vertices[
				row_index * stride + column];
			uint32_t right_vertex = panel_vertices[
				panel_stride + row_index * stride + column];
			double parameter = (double)row_index / (double)rows;
			double lower;
			double upper = silk_geometry_sample_brief_waist(theta);
			double height;
			double binding;
			uint32_t *join_row = joins[side_index][row_index];

			if (!silk_geometry_sample_leg_cut_height(
					&leg_opening, theta, &lower) ||
				!isfinite(upper) || upper <= lower)
			{
				goto failure;
			}
			height = lower + (upper - lower) * parameter;
			binding = (double)temporary_mesh.uvs[2u * left_vertex + 1u];
			if (!silk_geometry_briefs_make_saddle_row_vertices(
					&temporary_mesh, vertex_capacity,
					pelvic_saddle, &leg_opening,
					left_vertex, right_vertex, theta, height,
					binding, join_row))
			{
				goto failure;
			}

			if (row_index > 0u)
			{
				size_t across_index;
				for (across_index = 0u; across_index < saddle_across; ++across_index)
				{
					if (!silk_geometry_briefs_append_quad(
							&temporary_mesh, index_capacity,
							previous_join_row[across_index],
							previous_join_row[across_index + 1u],
							join_row[across_index],
							join_row[across_index + 1u],
							column == 0u))
					{
						goto failure;
					}
				}
			}
			memcpy(previous_join_row, join_row, sizeof(previous_join_row));
		}
	}

	{
		uint32_t previous_row[SILK_GEOMETRY_PELVIC_SADDLE_COLUMNS + 1u];
		memcpy(previous_row, joins[0][0], sizeof(previous_row));
		for (row_index = 1u; row_index <= under_rows; ++row_index)
		{
			double fraction = (double)row_index / (double)under_rows;
			double theta = edge_angle +
				(SILK_GEOMETRY_TAU - 2.0 * edge_angle) * fraction;
			uint32_t row[SILK_GEOMETRY_PELVIC_SADDLE_COLUMNS + 1u];

			if (row_index == under_rows)
			{
				memcpy(row, joins[1][0], sizeof(row));
			}
			else
			{
				double lower;
				SilkVec3 left_point;
				SilkVec3 right_point;
				uint32_t left_vertex;
				uint32_t right_vertex;

				if (!silk_geometry_sample_leg_cut_height(
						&leg_opening, theta, &lower) ||
					!silk_geometry_sample_briefs_surface_internal(
						profiles, course_map, left_skin, right_skin,
						(float)theta, -1, 0.0f, 1, &left_point) ||
					!silk_geometry_briefs_append_vertex(
						&temporary_mesh, vertex_capacity, left_point,
						0.0, 0.0, &left_vertex) ||
					!silk_geometry_sample_briefs_surface_internal(
						profiles, course_map, left_skin, right_skin,
						(float)theta, 1, 0.0f, 1, &right_point) ||
					!silk_geometry_briefs_append_vertex(
						&temporary_mesh, vertex_capacity, right_point,
						1.0, 0.0, &right_vertex) ||
					!silk_geometry_briefs_make_saddle_row_vertices(
						&temporary_mesh, vertex_capacity,
						pelvic_saddle, &leg_opening,
						left_vertex, right_vertex, theta, lower, 0.0, row))
				{
					goto failure;
				}

				edge_loops[0][edge_loop_counts[0]][0] = row[0];
				edge_loops[0][edge_loop_counts[0]][1] = row[1];
				edge_loops[1][edge_loop_counts[1]][0] = row[saddle_across];
				edge_loops[1][edge_loop_counts[1]][1] = row[saddle_across - 1u];
				++edge_loop_counts[0];
				++edge_loop_counts[1];
			}

			{
				size_t across_index;
				for (across_index = 0u; across_index < saddle_across; ++across_index)
				{
					if (!silk_geometry_briefs_append_quad(
							&temporary_mesh, index_capacity,
							previous_row[across_index],
							previous_row[across_index + 1u],
							row[across_index],
							row[across_index + 1u],
							1))
					{
						goto failure;
					}
				}
			}
			memcpy(previous_row, row, sizeof(previous_row));
		}
	}
	if (edge_loop_counts[0] != under_rows - 1u ||
		edge_loop_counts[1] != under_rows - 1u)
	{
		goto failure;
	}

	if (!silk_geometry_briefs_compute_normals(&temporary_mesh))
	{
		goto failure;
	}

	{
		size_t join_index;
		for (join_index = 0u; join_index < 2u; ++join_index)
		{
			for (row_index = 0u; row_index <= rows; ++row_index)
			{
				const size_t reference_column =
					join_index == 0u ? columns - 2u : 2u;
				uint32_t *join_row = joins[join_index][row_index];
				uint32_t left_reference = panel_vertices[
					row_index * stride + reference_column];
				uint32_t right_reference = panel_vertices[
					panel_stride + row_index * stride + reference_column];
				SilkVec3 left_normal = temporary_mesh.normals[left_reference];
				SilkVec3 right_normal = temporary_mesh.normals[right_reference];
				SilkVec3 first = temporary_mesh.positions[join_row[0]];
				SilkVec3 last = temporary_mesh.positions[join_row[saddle_across]];
				double dx = (double)last.x - (double)first.x;
				double dy = (double)last.y - (double)first.y;
				double dz = (double)last.z - (double)first.z;
				double spread = silk_geometry_smooth(
					0.0001, 0.072, sqrt(dx * dx + dy * dy + dz * dz));
				size_t across_index;

				for (across_index = 0u; across_index <= saddle_across; ++across_index)
				{
					double fraction = (double)across_index / (double)saddle_across;
					double blend = 0.5 + (fraction - 0.5) * spread;
					double normal_x =
						(double)left_normal.x * (1.0 - blend) +
						(double)right_normal.x * blend;
					double normal_y =
						(double)left_normal.y * (1.0 - blend) +
						(double)right_normal.y * blend;
					double normal_z =
						(double)left_normal.z * (1.0 - blend) +
						(double)right_normal.z * blend;
					double length = hypot(hypot(normal_x, normal_y), normal_z);
					SilkVec3 local;
					double mixed_x;
					double mixed_y;
					double mixed_z;
					double mixed_length;

					if (!isfinite(length))
					{
						goto failure;
					}
					if (length > 0.0)
					{
						normal_x /= length;
						normal_y /= length;
						normal_z /= length;
					}
					local = temporary_mesh.normals[join_row[across_index]];
					mixed_x = normal_x * (1.0 - spread) +
						(double)local.x * spread;
					mixed_y = normal_y * (1.0 - spread) +
						(double)local.y * spread;
					mixed_z = normal_z * (1.0 - spread) +
						(double)local.z * spread;
					mixed_length = hypot(hypot(mixed_x, mixed_y), mixed_z);
					if (!isfinite(mixed_length))
					{
						goto failure;
					}
					if (mixed_length > 0.0)
					{
						temporary_mesh.normals[join_row[across_index]].x =
							(float)(mixed_x / mixed_length);
						temporary_mesh.normals[join_row[across_index]].y =
							(float)(mixed_y / mixed_length);
						temporary_mesh.normals[join_row[across_index]].z =
							(float)(mixed_z / mixed_length);
					}
				}
			}
		}
	}

	if (!silk_geometry_briefs_smooth_panel_normals(&temporary_mesh))
	{
		goto failure;
	}
	pre_binding_vertex_count = temporary_mesh.vertex_count;
	if (pre_binding_vertex_count > SIZE_MAX / sizeof(*cloth_normals))
	{
		goto failure;
	}
	cloth_normals = (SilkVec3 *)malloc(
		pre_binding_vertex_count * sizeof(*cloth_normals));
	if (cloth_normals == NULL)
	{
		goto failure;
	}
	memcpy(
		cloth_normals,
		temporary_mesh.normals,
		pre_binding_vertex_count * sizeof(*cloth_normals));

	{
		size_t route_count = 0u;
		for (column_index = 0u; column_index <= columns; ++column_index)
		{
			uint32_t vertex = panel_vertices[
				rows * stride + column_index];
			uint32_t inside = panel_vertices[
				(rows - 1u) * stride + column_index];
			route[route_count++] = (SilkGeometryBriefsEdge){vertex, inside};
		}
		for (column_index = 0u; column_index <= saddle_across; ++column_index)
		{
			route[route_count++] = (SilkGeometryBriefsEdge){
				joins[0][rows][column_index],
				joins[0][rows - 1u][column_index]
			};
		}
		for (column_index = stride; column_index > 0u; --column_index)
		{
			size_t current = column_index - 1u;
			route[route_count++] = (SilkGeometryBriefsEdge){
				panel_vertices[panel_stride + rows * stride + current],
				panel_vertices[panel_stride + (rows - 1u) * stride + current]
			};
		}
		for (column_index = saddle_across + 1u; column_index > 0u; --column_index)
		{
			size_t current = column_index - 1u;
			route[route_count++] = (SilkGeometryBriefsEdge){
				joins[1][rows][current],
				joins[1][rows - 1u][current]
			};
		}
		if (route_count > maximum_ring_count ||
			!silk_geometry_briefs_bind_route(
				&temporary_mesh, vertex_capacity, index_capacity,
				route, route_count, 0.021, 0))
		{
			goto failure;
		}
	}

	for (side_index = 0u; side_index < 2u; ++side_index)
	{
		size_t route_count = 0u;
		for (column_index = 0u; column_index <= columns; ++column_index)
		{
			route[route_count++] = (SilkGeometryBriefsEdge){
				panel_vertices[side_index * panel_stride + column_index],
				panel_vertices[side_index * panel_stride + stride + column_index]
			};
		}
		for (row_index = 0u; row_index < edge_loop_counts[side_index]; ++row_index)
		{
			route[route_count++] = (SilkGeometryBriefsEdge){
				edge_loops[side_index][row_index][0],
				edge_loops[side_index][row_index][1]
			};
		}
		if (route_count > maximum_ring_count ||
			!silk_geometry_briefs_bind_route(
				&temporary_mesh, vertex_capacity, index_capacity,
				route, route_count, 0.012, 1))
		{
			goto failure;
		}
	}

	if (!silk_geometry_briefs_compute_normals(&temporary_mesh) ||
		pre_binding_vertex_count > temporary_mesh.vertex_count ||
		!silk_geometry_compute_mesh_bounds(&temporary_mesh))
	{
		goto failure;
	}
	memcpy(
		temporary_mesh.normals,
		cloth_normals,
		pre_binding_vertex_count * sizeof(*cloth_normals));
	for (row_index = 0u; row_index < temporary_mesh.vertex_count; ++row_index)
	{
		if (!silk_geometry_valid_point(temporary_mesh.positions[row_index]) ||
			!silk_geometry_valid_point(temporary_mesh.normals[row_index]) ||
			!silk_math_is_finite_float(temporary_mesh.uvs[2u * row_index]) ||
			!silk_math_is_finite_float(temporary_mesh.uvs[2u * row_index + 1u]))
		{
			goto failure;
		}
	}
	for (row_index = 0u; row_index < temporary_mesh.index_count; ++row_index)
	{
		if ((size_t)temporary_mesh.indices[row_index] >= temporary_mesh.vertex_count)
		{
			goto failure;
		}
	}

	*result = temporary_mesh;
	free(angles);
	free(panel_vertices);
	free(route);
	free(cloth_normals);
	return 1;

failure:
	free(angles);
	free(panel_vertices);
	free(route);
	free(cloth_normals);
	silk_geometry_destroy_mesh(&temporary_mesh);
	return 0;
}

static int silk_geometry_build_rise_station(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	const SilkTightsCourseMap *course_map,
	int side,
	double theta,
	size_t row,
	SilkRiseStation *result)
{
	const double u = 0.5 + atan2((double)side * cos(theta), sin(theta)) /
		SILK_GEOMETRY_TAU;
	const double v = (double)row / (double)SILK_GEOMETRY_LEG_GRID_ROWS;
	const size_t stride = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u;
	double scaled_column;
	size_t column;
	SilkTightsCourse course;
	SilkSaddleSection section;
	SilkRiseStation station;

	if (profiles == NULL || arch_offsets == NULL || course_map == NULL ||
		result == NULL || !isfinite(u) || !isfinite(v) ||
		u < 0.0 || u > 1.0 || row > SILK_GEOMETRY_LEG_GRID_ROWS ||
		(side != -1 && side != 1))
	{
		return 0;
	}

	scaled_column = u * (double)SILK_GEOMETRY_LEG_GRID_COLUMNS;
	if (!isfinite(scaled_column) || scaled_column < 0.0 ||
		scaled_column > (double)SILK_GEOMETRY_LEG_GRID_COLUMNS)
	{
		return 0;
	}
	column = (size_t)floor(scaled_column + 0.5);
	if (!silk_geometry_sample_tights_course(
			course_map,
			(float)((double)column / (double)SILK_GEOMETRY_LEG_GRID_COLUMNS),
			(float)v,
			side,
			&course) ||
		!silk_geometry_sample_saddle_section(
			profiles, arch_offsets, course_map, theta, (double)course.height, &section))
	{
		return 0;
	}

	station.edge_index = row * stride + column;
	station.u = (double)column / (double)SILK_GEOMETRY_LEG_GRID_COLUMNS;
	station.v = v;
	station.normal_y = section.normal_y;
	station.normal_z = section.normal_z;
	station.bow = section.bow;
	*result = station;
	return 1;
}

int silk_geometry_build_stocking_mesh(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	const SilkTightsCourseMap *course_map,
	int side,
	SilkStockingMesh *result)
{
	const size_t vertex_count = (size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT;
	const size_t maximum_index_count =
		(size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS *
		(size_t)SILK_GEOMETRY_LEG_GRID_ROWS * 6u;
	const size_t stride = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u;
	SilkStockingMesh temporary_mesh = {0};
	SilkGeometryMesh normal_view = {0};
	size_t row_index;
	size_t column_index;
	size_t index_count = 0u;

	if (profiles == NULL || profiles->initialized != 1 ||
		arch_offsets == NULL || arch_offsets->initialized != 1 ||
		course_map == NULL || course_map->initialized != 1 ||
		(side != -1 && side != 1) ||
		!silk_geometry_stocking_mesh_is_empty(result) ||
		vertex_count > (size_t)UINT32_MAX ||
		vertex_count > SIZE_MAX / sizeof(*temporary_mesh.rest_positions) ||
		vertex_count > SIZE_MAX / sizeof(*temporary_mesh.rest_normals) ||
		vertex_count > SIZE_MAX / sizeof(*temporary_mesh.positions) ||
		vertex_count > SIZE_MAX / sizeof(*temporary_mesh.normals) ||
		vertex_count > SIZE_MAX / sizeof(*temporary_mesh.rest_wale) ||
		vertex_count > SIZE_MAX / (2u * sizeof(*temporary_mesh.uvs)) ||
		vertex_count > SIZE_MAX / sizeof(*temporary_mesh.stretch) ||
		maximum_index_count > SIZE_MAX / sizeof(*temporary_mesh.indices))
	{
		return 0;
	}

	temporary_mesh.rest_positions = (SilkVec3 *)malloc(
		vertex_count * sizeof(*temporary_mesh.rest_positions));
	temporary_mesh.rest_normals = (SilkVec3 *)calloc(
		vertex_count, sizeof(*temporary_mesh.rest_normals));
	temporary_mesh.positions = (SilkVec3 *)malloc(
		vertex_count * sizeof(*temporary_mesh.positions));
	temporary_mesh.normals = (SilkVec3 *)malloc(
		vertex_count * sizeof(*temporary_mesh.normals));
	temporary_mesh.rest_wale = (SilkVec3 *)malloc(
		vertex_count * sizeof(*temporary_mesh.rest_wale));
	temporary_mesh.uvs = (float *)malloc(
		vertex_count * 2u * sizeof(*temporary_mesh.uvs));
	temporary_mesh.stretch = (float *)calloc(
		vertex_count, sizeof(*temporary_mesh.stretch));
	temporary_mesh.indices = (uint32_t *)malloc(
		maximum_index_count * sizeof(*temporary_mesh.indices));
	if (temporary_mesh.rest_positions == NULL ||
		temporary_mesh.rest_normals == NULL ||
		temporary_mesh.positions == NULL ||
		temporary_mesh.normals == NULL ||
		temporary_mesh.rest_wale == NULL ||
		temporary_mesh.uvs == NULL ||
		temporary_mesh.stretch == NULL ||
		temporary_mesh.indices == NULL)
	{
		goto failure;
	}

	temporary_mesh.vertex_count = vertex_count;
	temporary_mesh.side = side;
	for (row_index = 0u; row_index <= SILK_GEOMETRY_LEG_GRID_ROWS; ++row_index)
	{
		double v = (double)row_index / (double)SILK_GEOMETRY_LEG_GRID_ROWS;
		for (column_index = 0u;
			column_index <= SILK_GEOMETRY_LEG_GRID_COLUMNS;
			++column_index)
		{
			size_t vertex_index = row_index * stride + column_index;
			double u = (double)column_index / (double)SILK_GEOMETRY_LEG_GRID_COLUMNS;
			SilkTightsCourse course;
			SilkVec3 point;

			if (!silk_geometry_sample_tights_course(
					course_map, (float)u, (float)v, side, &course))
			{
				goto failure;
			}

			if (course.height < 2.94f)
			{
				if (!silk_geometry_sample_leg_point(
						profiles,
						arch_offsets,
						(float)u,
						course.height / (float)SILK_GEOMETRY_TORSO_HEIGHT,
						side,
						0.004f,
						&point))
				{
					goto failure;
				}
			}
			else if (fabs((double)course.theta_radians) >
					0.75 * SILK_GEOMETRY_PI + 0.00001 &&
				(double)row_index > (double)SILK_GEOMETRY_LEG_SADDLE_START_ROW + 0.001)
			{
				point.x = 0.0f;
				point.y = 0.0f;
				point.z = 0.0f;
			}
			else if (!silk_geometry_sample_tights_support(
					profiles,
					arch_offsets,
					course_map,
					course.theta_radians,
					side,
					course.height,
					&point))
			{
				goto failure;
			}

			temporary_mesh.rest_positions[vertex_index] = point;
			temporary_mesh.uvs[2u * vertex_index] = (float)u;
			temporary_mesh.uvs[2u * vertex_index + 1u] = (float)v;
		}
	}

	for (row_index = 0u; row_index < SILK_GEOMETRY_LEG_GRID_ROWS; ++row_index)
	{
		for (column_index = 0u;
			column_index < SILK_GEOMETRY_LEG_GRID_COLUMNS;
			++column_index)
		{
			double angle = (((double)column_index + 0.5) /
				(double)SILK_GEOMETRY_LEG_GRID_COLUMNS - 0.5) *
				SILK_GEOMETRY_TAU;
			size_t a;
			size_t b;

			if (row_index >= SILK_GEOMETRY_LEG_SADDLE_START_ROW &&
				(double)side * sin(angle) < -0.70710678118654752440)
			{
				continue;
			}

			a = row_index * stride + column_index;
			b = a + stride;
			if (index_count > maximum_index_count - 6u)
			{
				goto failure;
			}
			temporary_mesh.indices[index_count++] = (uint32_t)a;
			temporary_mesh.indices[index_count++] = (uint32_t)(a + 1u);
			temporary_mesh.indices[index_count++] = (uint32_t)(b + 1u);
			temporary_mesh.indices[index_count++] = (uint32_t)a;
			temporary_mesh.indices[index_count++] = (uint32_t)(b + 1u);
			temporary_mesh.indices[index_count++] = (uint32_t)b;
		}
	}

	{
		const double saddle_angle = 0.75 * SILK_GEOMETRY_PI;
		const size_t station_count = (size_t)SILK_GEOMETRY_RISE_STATION_COUNT;
		const size_t bridge_index_count =
			(size_t)SILK_GEOMETRY_RISE_BRIDGE_INDEX_COUNT;
		const size_t spare_columns =
			(size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS / 4u - 1u;
		SilkRiseStation stations[SILK_GEOMETRY_RISE_STATION_COUNT];
		uint32_t previous[SILK_GEOMETRY_RISE_STATION_COUNT];
		uint32_t current[SILK_GEOMETRY_RISE_STATION_COUNT];
		size_t station_index = 0u;
		size_t slot = 0u;
		size_t band_index;
		size_t front_column;

		for (row_index = SILK_GEOMETRY_LEG_SADDLE_END_ROW;
			row_index > SILK_GEOMETRY_LEG_SADDLE_START_ROW;
			--row_index)
		{
			if (station_index >= station_count || !silk_geometry_build_rise_station(
					profiles, arch_offsets, course_map, side, saddle_angle,
					row_index, &stations[station_index]))
			{
				goto failure;
			}
			++station_index;
		}

		for (row_index = 0u;
			row_index <= (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS / 4u;
			++row_index)
		{
			double theta = saddle_angle +
				(SILK_GEOMETRY_TAU - 2.0 * saddle_angle) *
				(double)row_index /
				((double)SILK_GEOMETRY_LEG_GRID_COLUMNS / 4.0);

			if (station_index >= station_count || !silk_geometry_build_rise_station(
					profiles, arch_offsets, course_map, side, theta,
					SILK_GEOMETRY_LEG_SADDLE_START_ROW, &stations[station_index]))
			{
				goto failure;
			}
			++station_index;
		}

		for (row_index = (size_t)SILK_GEOMETRY_LEG_SADDLE_START_ROW + 1u;
			row_index <= (size_t)SILK_GEOMETRY_LEG_SADDLE_END_ROW;
			++row_index)
		{
			if (station_index >= station_count || !silk_geometry_build_rise_station(
					profiles, arch_offsets, course_map, side, -saddle_angle,
					row_index, &stations[station_index]))
			{
				goto failure;
			}
			++station_index;
		}

		if (station_index != station_count || spare_columns == 0u ||
			bridge_index_count > maximum_index_count ||
			index_count > maximum_index_count - bridge_index_count)
		{
			goto failure;
		}

		front_column = (size_t)floor(
			stations[0].u * (double)SILK_GEOMETRY_LEG_GRID_COLUMNS + 0.5);
		for (row_index = 0u; row_index < station_count; ++row_index)
		{
			previous[row_index] = (uint32_t)stations[row_index].edge_index;
		}

		for (band_index = 1u;
			band_index <= (size_t)SILK_GEOMETRY_RISE_BAND_COUNT;
			++band_index)
		{
			double blend = (double)band_index /
				(double)SILK_GEOMETRY_RISE_BAND_COUNT;
			for (station_index = 0u; station_index < station_count; ++station_index)
			{
				const SilkRiseStation *station = &stations[station_index];
				int column = (int)front_column - side *
					(int)(1u + slot % spare_columns);
				size_t bridge_row = (size_t)SILK_GEOMETRY_LEG_SADDLE_START_ROW +
					1u + slot / spare_columns;
				size_t vertex_index;
				SilkVec3 point;
				double bend;
				double seam_u;
				double u;
				double v;

				if (column < 0 || column > (int)SILK_GEOMETRY_LEG_GRID_COLUMNS ||
					bridge_row > (size_t)SILK_GEOMETRY_LEG_GRID_ROWS ||
					station->edge_index >= temporary_mesh.vertex_count)
				{
					goto failure;
				}

				vertex_index = bridge_row * stride + (size_t)column;
				point = temporary_mesh.rest_positions[station->edge_index];
				bend = 0.20 * station->bow * blend * (2.0 - blend);
				point.x = (float)((double)point.x * (1.0 - blend));
				point.y = (float)((double)point.y + station->normal_y * bend);
				point.z = (float)((double)point.z + station->normal_z * bend);
				if (!silk_geometry_valid_point(point))
				{
					goto failure;
				}

				seam_u = stations[0].u +
					(stations[station_count - 1u].u - stations[0].u) *
					(double)station_index / (double)(station_count - 1u);
				u = station->u + (seam_u - station->u) * blend;
				v = station->v + (1.0 - station->v) * blend;
				if (!isfinite(u) || !isfinite(v) || u < 0.0 || u > 1.0 || v < 0.0 || v > 1.0)
				{
					goto failure;
				}

				temporary_mesh.rest_positions[vertex_index] = point;
				temporary_mesh.uvs[2u * vertex_index] = (float)u;
				temporary_mesh.uvs[2u * vertex_index + 1u] = (float)v;
				current[station_index] = (uint32_t)vertex_index;
				++slot;

				if (station_index > 0u)
				{
					uint32_t a = previous[station_index - 1u];
					uint32_t b = previous[station_index];
					uint32_t c = current[station_index - 1u];
					uint32_t d = current[station_index];

					if (index_count > maximum_index_count - 6u)
					{
						goto failure;
					}

					if (side > 0)
					{
						temporary_mesh.indices[index_count++] = a;
						temporary_mesh.indices[index_count++] = c;
						temporary_mesh.indices[index_count++] = b;
						temporary_mesh.indices[index_count++] = b;
						temporary_mesh.indices[index_count++] = c;
						temporary_mesh.indices[index_count++] = d;
					}
					else
					{
						temporary_mesh.indices[index_count++] = a;
						temporary_mesh.indices[index_count++] = b;
						temporary_mesh.indices[index_count++] = c;
						temporary_mesh.indices[index_count++] = b;
						temporary_mesh.indices[index_count++] = d;
						temporary_mesh.indices[index_count++] = c;
					}
				}
			}

			for (row_index = 0u; row_index < station_count; ++row_index)
			{
				previous[row_index] = current[row_index];
			}
		}
	}
	temporary_mesh.index_count = index_count;

	normal_view.positions = temporary_mesh.rest_positions;
	normal_view.normals = temporary_mesh.rest_normals;
	normal_view.vertex_count = temporary_mesh.vertex_count;
	normal_view.side = side;
	for (column_index = 0u;
		column_index < temporary_mesh.index_count;
		column_index += 3u)
	{
		uint32_t index_a = temporary_mesh.indices[column_index];
		uint32_t index_b = temporary_mesh.indices[column_index + 1u];
		uint32_t index_c = temporary_mesh.indices[column_index + 2u];
		SilkVec3 point_a = temporary_mesh.rest_positions[index_a];
		SilkVec3 point_b = temporary_mesh.rest_positions[index_b];
		SilkVec3 point_c = temporary_mesh.rest_positions[index_c];
		double edge_ab_x = (double)point_b.x - (double)point_a.x;
		double edge_ab_y = (double)point_b.y - (double)point_a.y;
		double edge_ab_z = (double)point_b.z - (double)point_a.z;
		double edge_ac_x = (double)point_c.x - (double)point_a.x;
		double edge_ac_y = (double)point_c.y - (double)point_a.y;
		double edge_ac_z = (double)point_c.z - (double)point_a.z;
		double normal_x = edge_ab_y * edge_ac_z - edge_ab_z * edge_ac_y;
		double normal_y = edge_ab_z * edge_ac_x - edge_ab_x * edge_ac_z;
		double normal_z = edge_ab_x * edge_ac_y - edge_ab_y * edge_ac_x;

		if (!silk_geometry_accumulate_mesh_normal(
				&temporary_mesh.rest_normals[index_a], normal_x, normal_y, normal_z) ||
			!silk_geometry_accumulate_mesh_normal(
				&temporary_mesh.rest_normals[index_b], normal_x, normal_y, normal_z) ||
			!silk_geometry_accumulate_mesh_normal(
				&temporary_mesh.rest_normals[index_c], normal_x, normal_y, normal_z))
		{
			goto failure;
		}
	}

	if (!silk_geometry_finalize_leg_chart_normals(&normal_view) ||
		!silk_geometry_compute_mesh_bounds(&normal_view))
	{
		goto failure;
	}
	temporary_mesh.bounds_center = normal_view.bounds_center;
	temporary_mesh.bounds_radius = normal_view.bounds_radius;
	temporary_mesh.rest_bounds_center = normal_view.bounds_center;
	temporary_mesh.rest_bounds_radius = normal_view.bounds_radius;

	for (row_index = 0u; row_index <= SILK_GEOMETRY_LEG_GRID_ROWS; ++row_index)
	{
		size_t lower_row = row_index > 0u ? row_index - 1u : row_index;
		size_t upper_row = row_index < SILK_GEOMETRY_LEG_GRID_ROWS ?
			row_index + 1u : row_index;
		for (column_index = 0u;
			column_index <= SILK_GEOMETRY_LEG_GRID_COLUMNS;
			++column_index)
		{
			size_t vertex_index = row_index * stride + column_index;
			size_t lower_index = lower_row * stride + column_index;
			size_t upper_index = upper_row * stride + column_index;
			SilkVec3 lower = temporary_mesh.rest_positions[lower_index];
			SilkVec3 upper = temporary_mesh.rest_positions[upper_index];
			double x = (double)upper.x - (double)lower.x;
			double y = (double)upper.y - (double)lower.y;
			double z = (double)upper.z - (double)lower.z;
			double length = sqrt(x * x + y * y + z * z);

			if (!isfinite(length))
			{
				goto failure;
			}
			if (length > 0.0)
			{
				double inverse_length = 1.0 / length;
				x *= inverse_length;
				y *= inverse_length;
				z *= inverse_length;
			}
			else
			{
				x = 0.0;
				y = 0.0;
				z = 0.0;
			}

			temporary_mesh.rest_wale[vertex_index].x = (float)x;
			temporary_mesh.rest_wale[vertex_index].y = (float)y;
			temporary_mesh.rest_wale[vertex_index].z = (float)z;
		}
	}

	memcpy(
		temporary_mesh.positions,
		temporary_mesh.rest_positions,
		vertex_count * sizeof(*temporary_mesh.positions));
	memcpy(
		temporary_mesh.normals,
		temporary_mesh.rest_normals,
		vertex_count * sizeof(*temporary_mesh.normals));

	*result = temporary_mesh;
	return 1;

failure:
	silk_geometry_destroy_stocking_mesh(&temporary_mesh);
	return 0;
}

/*
 * Rebuild the mutable stocking chart's derived data from a candidate position
 * array. Normals and bounds are staged so callers can update multiple charts
 * transactionally before publishing the results.
 */
int silk_geometry_rebuild_mesh_derived_data(
	const SilkGeometryMesh *mesh,
	const SilkVec3 *positions,
	SilkVec3 *normals,
	SilkVec3 *bounds_center,
	float *bounds_radius)
{
	SilkGeometryMesh normal_view = {0};
	SilkVec3 *temporary_normals = NULL;
	SilkVec3 temporary_bounds_center;
	float temporary_bounds_radius;
	size_t vertex_index;
	size_t index_offset;

	if (mesh == NULL || positions == NULL || normals == NULL ||
		bounds_center == NULL || bounds_radius == NULL ||
		positions == normals ||
		(mesh->side != -1 && mesh->side != 1) ||
		mesh->vertex_count != (size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT ||
		mesh->index_count == 0u || mesh->index_count % 3u != 0u ||
		mesh->indices == NULL ||
		mesh->vertex_count > SIZE_MAX / sizeof(*temporary_normals))
	{
		return 0;
	}

	for (vertex_index = 0u; vertex_index < mesh->vertex_count; ++vertex_index)
	{
		if (!silk_geometry_valid_point(positions[vertex_index]))
		{
			return 0;
		}
	}

	temporary_normals = (SilkVec3 *)calloc(
		mesh->vertex_count, sizeof(*temporary_normals));
	if (temporary_normals == NULL)
	{
		return 0;
	}

	for (index_offset = 0u; index_offset < mesh->index_count; index_offset += 3u)
	{
		const uint32_t index_a = mesh->indices[index_offset];
		const uint32_t index_b = mesh->indices[index_offset + 1u];
		const uint32_t index_c = mesh->indices[index_offset + 2u];
		SilkVec3 point_a;
		SilkVec3 point_b;
		SilkVec3 point_c;
		double edge_ab_x;
		double edge_ab_y;
		double edge_ab_z;
		double edge_ac_x;
		double edge_ac_y;
		double edge_ac_z;
		double normal_x;
		double normal_y;
		double normal_z;

		if ((size_t)index_a >= mesh->vertex_count ||
			(size_t)index_b >= mesh->vertex_count ||
			(size_t)index_c >= mesh->vertex_count)
		{
			goto failure;
		}

		point_a = positions[index_a];
		point_b = positions[index_b];
		point_c = positions[index_c];
		edge_ab_x = (double)point_b.x - (double)point_a.x;
		edge_ab_y = (double)point_b.y - (double)point_a.y;
		edge_ab_z = (double)point_b.z - (double)point_a.z;
		edge_ac_x = (double)point_c.x - (double)point_a.x;
		edge_ac_y = (double)point_c.y - (double)point_a.y;
		edge_ac_z = (double)point_c.z - (double)point_a.z;
		normal_x = edge_ab_y * edge_ac_z - edge_ab_z * edge_ac_y;
		normal_y = edge_ab_z * edge_ac_x - edge_ab_x * edge_ac_z;
		normal_z = edge_ab_x * edge_ac_y - edge_ab_y * edge_ac_x;

		if (!silk_geometry_accumulate_mesh_normal(
				&temporary_normals[index_a], normal_x, normal_y, normal_z) ||
			!silk_geometry_accumulate_mesh_normal(
				&temporary_normals[index_b], normal_x, normal_y, normal_z) ||
			!silk_geometry_accumulate_mesh_normal(
				&temporary_normals[index_c], normal_x, normal_y, normal_z))
		{
			goto failure;
		}
	}

	normal_view.positions = (SilkVec3 *)positions;
	normal_view.normals = temporary_normals;
	normal_view.indices = mesh->indices;
	normal_view.vertex_count = mesh->vertex_count;
	normal_view.index_count = mesh->index_count;
	normal_view.side = mesh->side;
	if (!silk_geometry_finalize_leg_chart_normals(&normal_view) ||
		!silk_geometry_compute_mesh_bounds(&normal_view))
	{
		goto failure;
	}

	temporary_bounds_center = normal_view.bounds_center;
	temporary_bounds_radius = normal_view.bounds_radius;
	memcpy(normals, temporary_normals, mesh->vertex_count * sizeof(*normals));
	*bounds_center = temporary_bounds_center;
	*bounds_radius = temporary_bounds_radius;
	free(temporary_normals);
	return 1;

failure:
	free(temporary_normals);
	return 0;
}

int silk_geometry_rebuild_stocking_derived_data(
	const SilkStockingMesh *mesh,
	const SilkVec3 *positions,
	SilkVec3 *normals,
	SilkVec3 *normal_scratch,
	SilkVec3 *bounds_center,
	float *bounds_radius)
{
	SilkGeometryMesh normal_view = {0};
	SilkVec3 *temporary_normals = NULL;
	SilkVec3 temporary_bounds_center;
	float temporary_bounds_radius;
	size_t index_offset;

	if (mesh == NULL || positions == NULL || normals == NULL ||
		bounds_center == NULL || bounds_radius == NULL ||
		positions == normals ||
		(mesh->side != -1 && mesh->side != 1) ||
		!silk_geometry_valid_point(mesh->rest_bounds_center) ||
		!isfinite((double)mesh->rest_bounds_radius) || mesh->rest_bounds_radius < 0.0f ||
		mesh->vertex_count != (size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT ||
		mesh->index_count == 0u || mesh->index_count % 3u != 0u ||
		mesh->indices == NULL ||
		mesh->vertex_count > SIZE_MAX / sizeof(*temporary_normals))
	{
		return 0;
	}

	if (normal_scratch == NULL || normal_scratch == normals ||
		normal_scratch == positions)
		return 0;
	temporary_normals = normal_scratch;
	memset(
		temporary_normals, 0,
		mesh->vertex_count * sizeof(*temporary_normals));

	for (index_offset = 0u; index_offset < mesh->index_count; index_offset += 3u)
	{
		const uint32_t index_a = mesh->indices[index_offset];
		const uint32_t index_b = mesh->indices[index_offset + 1u];
		const uint32_t index_c = mesh->indices[index_offset + 2u];
		SilkVec3 point_a;
		SilkVec3 point_b;
		SilkVec3 point_c;
		double edge_ab_x;
		double edge_ab_y;
		double edge_ab_z;
		double edge_ac_x;
		double edge_ac_y;
		double edge_ac_z;
		double normal_x;
		double normal_y;
		double normal_z;

		if ((size_t)index_a >= mesh->vertex_count ||
			(size_t)index_b >= mesh->vertex_count ||
			(size_t)index_c >= mesh->vertex_count)
		{
			goto failure;
		}

		point_a = positions[index_a];
		point_b = positions[index_b];
		point_c = positions[index_c];
		edge_ab_x = (double)point_b.x - (double)point_a.x;
		edge_ab_y = (double)point_b.y - (double)point_a.y;
		edge_ab_z = (double)point_b.z - (double)point_a.z;
		edge_ac_x = (double)point_c.x - (double)point_a.x;
		edge_ac_y = (double)point_c.y - (double)point_a.y;
		edge_ac_z = (double)point_c.z - (double)point_a.z;
		normal_x = edge_ab_y * edge_ac_z - edge_ab_z * edge_ac_y;
		normal_y = edge_ab_z * edge_ac_x - edge_ab_x * edge_ac_z;
		normal_z = edge_ab_x * edge_ac_y - edge_ab_y * edge_ac_x;

		if (!silk_geometry_accumulate_mesh_normal(
				&temporary_normals[index_a], normal_x, normal_y, normal_z) ||
			!silk_geometry_accumulate_mesh_normal(
				&temporary_normals[index_b], normal_x, normal_y, normal_z) ||
			!silk_geometry_accumulate_mesh_normal(
				&temporary_normals[index_c], normal_x, normal_y, normal_z))
		{
			goto failure;
		}
	}

	normal_view.positions = (SilkVec3 *)positions;
	normal_view.normals = temporary_normals;
	normal_view.indices = mesh->indices;
	normal_view.vertex_count = mesh->vertex_count;
	normal_view.index_count = mesh->index_count;
	normal_view.side = mesh->side;
	if (!silk_geometry_finalize_leg_chart_normals(&normal_view) ||
		!silk_geometry_compute_mesh_bounds(&normal_view))
	{
		goto failure;
	}

	temporary_bounds_center = normal_view.bounds_center;
	temporary_bounds_radius = normal_view.bounds_radius;
	memcpy(
		normals,
		temporary_normals,
		mesh->vertex_count * sizeof(*normals));
	*bounds_center = temporary_bounds_center;
	*bounds_radius = temporary_bounds_radius;
	return 1;

failure:
	return 0;
}

typedef struct SilkRisePositionEntry
{
	double x;
	double y;
	double z;
	uint32_t node_id;
	int occupied;
} SilkRisePositionEntry;

typedef struct SilkRiseEdgeEntry
{
	uint64_t key;
	int occupied;
} SilkRiseEdgeEntry;

typedef struct SilkRiseDirectedEdge
{
	uint32_t source_id;
	uint32_t destination_id;
} SilkRiseDirectedEdge;

typedef struct SilkRiseCopySequence
{
	uint32_t chart_index;
	uint32_t vertex_index;
	uint32_t node_id;
} SilkRiseCopySequence;

typedef struct SilkRiseNormalSum
{
	double x;
	double y;
	double z;
} SilkRiseNormalSum;

static void *silk_geometry_allocate_array(size_t count, size_t element_size, int clear)
{
	if (count == 0u || element_size == 0u || count > SIZE_MAX / element_size)
	{
		return NULL;
	}

	return clear ? calloc(count, element_size) : malloc(count * element_size);
}

static size_t silk_geometry_hash_capacity(size_t item_count)
{
	size_t required_count;
	size_t capacity = 8u;

	if (item_count == 0u || item_count > SIZE_MAX / 2u)
	{
		return 0u;
	}
	required_count = item_count * 2u;
	while (capacity < required_count)
	{
		if (capacity > SIZE_MAX / 2u)
		{
			return 0u;
		}
		capacity *= 2u;
	}
	return capacity;
}

static uint64_t silk_geometry_hash_u64(uint64_t value)
{
	value ^= value >> 30;
	value *= UINT64_C(0xbf58476d1ce4e5b9);
	value ^= value >> 27;
	value *= UINT64_C(0x94d049bb133111eb);
	value ^= value >> 31;
	return value;
}

static uint64_t silk_geometry_hash_rise_position(double x, double y, double z)
{
	double components[3] = {x, y, z};
	uint64_t hash = UINT64_C(0xcbf29ce484222325);
	size_t component_index;

	for (component_index = 0u; component_index < 3u; ++component_index)
	{
		unsigned char representation[sizeof(double)];
		size_t byte_index;
		if (components[component_index] == 0.0)
		{
			components[component_index] = 0.0;
		}
		memcpy(representation, &components[component_index], sizeof(representation));
		for (byte_index = 0u; byte_index < sizeof(representation); ++byte_index)
		{
			hash ^= (uint64_t)representation[byte_index];
			hash *= UINT64_C(0x100000001b3);
		}
	}
	return silk_geometry_hash_u64(hash);
}

static int silk_geometry_round_rise_key(float value, double *result)
{
	double rounded;

	if (result == NULL || !silk_math_is_finite_float(value))
	{
		return 0;
	}
	/* Match JavaScript Math.round, including its asymmetric negative half ties. */
	rounded = floor((double)value * 100000.0 + 0.5);
	if (!isfinite(rounded))
	{
		return 0;
	}
	*result = rounded == 0.0 ? 0.0 : rounded;
	return 1;
}

static int silk_geometry_rise_stitch_vertex(
	SilkStockingMesh *const meshes[2],
	SilkRiseStitchGraph *graph,
	SilkRisePositionEntry *position_table,
	size_t position_capacity,
	SilkRiseCopySequence *copy_sequence,
	size_t *copy_sequence_count,
	uint32_t chart_index,
	uint32_t vertex_index,
	uint32_t *node_id)
{
	SilkStockingMesh *mesh = meshes[chart_index];
	uint32_t *rise_ids = chart_index == 0u ? graph->left_rise_ids : graph->right_rise_ids;
	SilkVec3 position = mesh->rest_positions[vertex_index];
	double key_x;
	double key_y;
	double key_z;
	size_t slot;

	if ((double)position.y < 2.0)
	{
		*node_id = SILK_GEOMETRY_INVALID_RISE_ID;
		return 1;
	}
	if (rise_ids[vertex_index] != UINT32_MAX)
	{
		*node_id = rise_ids[vertex_index];
		return 1;
	}
	if (!silk_geometry_round_rise_key(position.x, &key_x) ||
		!silk_geometry_round_rise_key(position.y, &key_y) ||
		!silk_geometry_round_rise_key(position.z, &key_z))
	{
		return 0;
	}

	slot = (size_t)(silk_geometry_hash_rise_position(key_x, key_y, key_z) &
		(uint64_t)(position_capacity - 1u));
	while (position_table[slot].occupied)
	{
		SilkRisePositionEntry *entry = &position_table[slot];
		if (entry->x == key_x && entry->y == key_y && entry->z == key_z)
		{
			*node_id = entry->node_id;
			break;
		}
		slot = (slot + 1u) & (position_capacity - 1u);
	}
	if (!position_table[slot].occupied)
	{
		SilkRiseStitchNode *node;
		if (graph->node_count >= UINT32_MAX ||
			*copy_sequence_count >= mesh[0].vertex_count + mesh[1].vertex_count)
		{
			return 0;
		}
		*node_id = (uint32_t)graph->node_count++;
		node = &graph->nodes[*node_id];
		node->rest_position = position;
		position_table[slot].x = key_x;
		position_table[slot].y = key_y;
		position_table[slot].z = key_z;
		position_table[slot].node_id = *node_id;
		position_table[slot].occupied = 1;
	}

	if (*copy_sequence_count >= mesh[0].vertex_count + mesh[1].vertex_count ||
		graph->nodes[*node_id].copy_count == SIZE_MAX)
	{
		return 0;
	}
	++graph->nodes[*node_id].copy_count;
	copy_sequence[*copy_sequence_count].chart_index = chart_index;
	copy_sequence[*copy_sequence_count].vertex_index = vertex_index;
	copy_sequence[*copy_sequence_count].node_id = *node_id;
	++*copy_sequence_count;
	rise_ids[vertex_index] = *node_id;
	return 1;
}

static int silk_geometry_rise_add_edge(
	SilkRiseStitchGraph *graph,
	SilkRiseEdgeEntry *edge_table,
	size_t edge_capacity,
	SilkRiseDirectedEdge *directed_edges,
	size_t directed_edge_limit,
	size_t *directed_edge_count,
	uint32_t first_id,
	uint32_t second_id)
{
	uint32_t low_id;
	uint32_t high_id;
	uint64_t key;
	size_t slot;

	if (first_id == UINT32_MAX || second_id == UINT32_MAX || first_id == second_id)
	{
		return 1;
	}
	low_id = first_id < second_id ? first_id : second_id;
	high_id = first_id < second_id ? second_id : first_id;
	key = ((uint64_t)low_id << 32) | (uint64_t)high_id;
	slot = (size_t)(silk_geometry_hash_u64(key) & (uint64_t)(edge_capacity - 1u));
	while (edge_table[slot].occupied)
	{
		if (edge_table[slot].key == key)
		{
			return 1;
		}
		slot = (slot + 1u) & (edge_capacity - 1u);
	}
	if (*directed_edge_count > directed_edge_limit - 2u ||
		graph->nodes[first_id].adjacent_count == SIZE_MAX ||
		graph->nodes[second_id].adjacent_count == SIZE_MAX)
	{
		return 0;
	}
	edge_table[slot].key = key;
	edge_table[slot].occupied = 1;
	directed_edges[*directed_edge_count].source_id = first_id;
	directed_edges[*directed_edge_count].destination_id = second_id;
	++*directed_edge_count;
	directed_edges[*directed_edge_count].source_id = second_id;
	directed_edges[*directed_edge_count].destination_id = first_id;
	++*directed_edge_count;
	++graph->nodes[first_id].adjacent_count;
	++graph->nodes[second_id].adjacent_count;
	return 1;
}

static int silk_geometry_rise_graph_is_empty(const SilkRiseStitchGraph *graph)
{
	return graph != NULL &&
		graph->left_rise_ids == NULL &&
		graph->right_rise_ids == NULL &&
		graph->left_vertex_count == 0u &&
		graph->right_vertex_count == 0u &&
		graph->nodes == NULL &&
		graph->node_count == 0u &&
		graph->joined_stitch_count == 0u &&
		graph->copies == NULL &&
		graph->copy_count == 0u &&
		graph->adjacent_ids == NULL &&
		graph->adjacent_count == 0u &&
		graph->faces == NULL &&
		graph->face_count == 0u &&
		graph->normal_sum_scratch == NULL &&
		graph->joined_normal_scratch == NULL &&
		graph->normal_scratch_node_capacity == 0u;
}

void silk_geometry_destroy_rise_stitch_graph(SilkRiseStitchGraph *graph)
{
	if (graph == NULL)
	{
		return;
	}
	free(graph->left_rise_ids);
	free(graph->right_rise_ids);
	free(graph->nodes);
	free(graph->copies);
	free(graph->adjacent_ids);
	free(graph->faces);
	free(graph->normal_sum_scratch);
	free(graph->joined_normal_scratch);
	memset(graph, 0, sizeof(*graph));
}

int silk_geometry_update_rise_stitch_normals(
	const SilkRiseStitchGraph *graph,
	const SilkStockingMesh *left_mesh,
	const SilkVec3 *left_positions,
	SilkVec3 *left_normals,
	const SilkStockingMesh *right_mesh,
	const SilkVec3 *right_positions,
	SilkVec3 *right_normals)
{
	const SilkStockingMesh *meshes[2] = {left_mesh, right_mesh};
	const SilkVec3 *positions[2] = {left_positions, right_positions};
	SilkVec3 *normals[2] = {left_normals, right_normals};
	SilkRiseNormalSum *normal_sums;
	SilkVec3 *joined_normals;
	size_t node_index;

	if (graph == NULL || left_mesh == NULL || right_mesh == NULL ||
		left_positions == NULL || right_positions == NULL ||
		left_normals == NULL || right_normals == NULL ||
		graph->left_rise_ids == NULL || graph->right_rise_ids == NULL ||
		graph->left_vertex_count != left_mesh->vertex_count ||
		graph->right_vertex_count != right_mesh->vertex_count ||
		left_mesh->side != -1 || right_mesh->side != 1 ||
		left_mesh->indices == NULL || right_mesh->indices == NULL ||
		(graph->node_count > 0u && graph->nodes == NULL) ||
		(graph->copy_count > 0u && graph->copies == NULL) ||
		(graph->face_count > 0u && graph->faces == NULL))
	{
		return 0;
	}
	if (graph->node_count == 0u)
	{
		return 1;
	}
	if (graph->normal_sum_scratch == NULL ||
		graph->joined_normal_scratch == NULL ||
		graph->normal_scratch_node_capacity < graph->node_count)
		return 0;
	normal_sums = (SilkRiseNormalSum *)graph->normal_sum_scratch;
	joined_normals = graph->joined_normal_scratch;
	memset(normal_sums, 0, graph->node_count * sizeof(*normal_sums));
	memset(joined_normals, 0, graph->node_count * sizeof(*joined_normals));

	for (node_index = 0u; node_index < graph->node_count; ++node_index)
	{
		const SilkRiseStitchNode *node = &graph->nodes[node_index];
		size_t face_index;
		size_t copy_index;
		double length;

		if (node->copy_offset > graph->copy_count ||
			node->copy_count > graph->copy_count - node->copy_offset ||
			node->face_offset > graph->face_count ||
			node->face_count > graph->face_count - node->face_offset)
		{
			goto failure;
		}
		if (node->copy_count < 2u)
		{
			continue;
		}
		for (face_index = 0u; face_index < node->face_count; ++face_index)
		{
			SilkRiseStitchFace face = graph->faces[node->face_offset + face_index];
			const SilkStockingMesh *mesh;
			uint32_t index_a;
			uint32_t index_b;
			uint32_t index_c;
			SilkVec3 point_a;
			SilkVec3 point_b;
			SilkVec3 point_c;
			double edge_ab_x;
			double edge_ab_y;
			double edge_ab_z;
			double edge_ac_x;
			double edge_ac_y;
			double edge_ac_z;

			if (face.chart_index > 1u)
			{
				goto failure;
			}
			mesh = meshes[face.chart_index];
			if (face.index_offset > mesh->index_count ||
				mesh->index_count - face.index_offset < 3u)
			{
				goto failure;
			}
			index_a = mesh->indices[face.index_offset];
			index_b = mesh->indices[face.index_offset + 1u];
			index_c = mesh->indices[face.index_offset + 2u];
			if ((size_t)index_a >= mesh->vertex_count ||
				(size_t)index_b >= mesh->vertex_count ||
				(size_t)index_c >= mesh->vertex_count)
			{
				goto failure;
			}
			point_a = positions[face.chart_index][index_a];
			point_b = positions[face.chart_index][index_b];
			point_c = positions[face.chart_index][index_c];
			edge_ab_x = (double)point_b.x - (double)point_a.x;
			edge_ab_y = (double)point_b.y - (double)point_a.y;
			edge_ab_z = (double)point_b.z - (double)point_a.z;
			edge_ac_x = (double)point_c.x - (double)point_a.x;
			edge_ac_y = (double)point_c.y - (double)point_a.y;
			edge_ac_z = (double)point_c.z - (double)point_a.z;
			normal_sums[node_index].x += edge_ab_y * edge_ac_z - edge_ab_z * edge_ac_y;
			normal_sums[node_index].y += edge_ab_z * edge_ac_x - edge_ab_x * edge_ac_z;
			normal_sums[node_index].z += edge_ab_x * edge_ac_y - edge_ab_y * edge_ac_x;
		}
		length = hypot(hypot(
			normal_sums[node_index].x,
			normal_sums[node_index].y),
			normal_sums[node_index].z);
		if (!isfinite(length))
		{
			goto failure;
		}
		if (length > 0.0)
		{
			joined_normals[node_index].x = (float)(normal_sums[node_index].x / length);
			joined_normals[node_index].y = (float)(normal_sums[node_index].y / length);
			joined_normals[node_index].z = (float)(normal_sums[node_index].z / length);
		}
		if (!silk_math_is_finite_float(joined_normals[node_index].x) ||
			!silk_math_is_finite_float(joined_normals[node_index].y) ||
			!silk_math_is_finite_float(joined_normals[node_index].z))
		{
			goto failure;
		}
		for (copy_index = 0u; copy_index < node->copy_count; ++copy_index)
		{
			SilkRiseStitchCopy copy = graph->copies[node->copy_offset + copy_index];
			if (copy.chart_index > 1u ||
				(size_t)copy.vertex_index >= meshes[copy.chart_index]->vertex_count)
			{
				goto failure;
			}
		}
	}

	for (node_index = 0u; node_index < graph->node_count; ++node_index)
	{
		const SilkRiseStitchNode *node = &graph->nodes[node_index];
		size_t copy_index;
		if (node->copy_count < 2u)
		{
			continue;
		}
		for (copy_index = 0u; copy_index < node->copy_count; ++copy_index)
		{
			SilkRiseStitchCopy copy = graph->copies[node->copy_offset + copy_index];
			normals[copy.chart_index][copy.vertex_index] = joined_normals[node_index];
		}
	}
	return 1;

failure:
	return 0;
}

int silk_geometry_build_rise_stitch_graph(
	SilkStockingMesh *left_mesh,
	SilkStockingMesh *right_mesh,
	SilkRiseStitchGraph *result)
{
	SilkStockingMesh *meshes[2] = {left_mesh, right_mesh};
	SilkRiseStitchGraph temporary_graph = {0};
	SilkRisePositionEntry *position_table = NULL;
	SilkRiseEdgeEntry *edge_table = NULL;
	SilkRiseDirectedEdge *directed_edges = NULL;
	SilkRiseCopySequence *copy_sequence = NULL;
	size_t *copy_cursors = NULL;
	size_t *adjacent_cursors = NULL;
	size_t *face_cursors = NULL;
	size_t total_vertex_count;
	size_t total_index_count;
	size_t position_capacity;
	size_t edge_capacity;
	size_t directed_edge_limit;
	size_t directed_edge_count = 0u;
	size_t copy_sequence_count = 0u;
	size_t chart_index;
	size_t node_index;
	size_t face_count = 0u;

	if (left_mesh == NULL || right_mesh == NULL || result == NULL ||
		!silk_geometry_rise_graph_is_empty(result) ||
		left_mesh->side != -1 || right_mesh->side != 1 ||
		left_mesh->rest_positions == NULL || right_mesh->rest_positions == NULL ||
		left_mesh->rest_normals == NULL || right_mesh->rest_normals == NULL ||
		left_mesh->indices == NULL || right_mesh->indices == NULL ||
		left_mesh->vertex_count == 0u || right_mesh->vertex_count == 0u ||
		left_mesh->index_count == 0u || right_mesh->index_count == 0u ||
		left_mesh->index_count % 3u != 0u || right_mesh->index_count % 3u != 0u ||
		left_mesh->vertex_count > UINT32_MAX || right_mesh->vertex_count > UINT32_MAX ||
		left_mesh->vertex_count > SIZE_MAX - right_mesh->vertex_count ||
		left_mesh->index_count > SIZE_MAX - right_mesh->index_count)
	{
		return 0;
	}
	total_vertex_count = left_mesh->vertex_count + right_mesh->vertex_count;
	total_index_count = left_mesh->index_count + right_mesh->index_count;
	if (total_vertex_count > UINT32_MAX || total_index_count > SIZE_MAX / 2u)
	{
		return 0;
	}
	position_capacity = silk_geometry_hash_capacity(total_vertex_count);
	edge_capacity = silk_geometry_hash_capacity(total_index_count);
	if (position_capacity == 0u || edge_capacity == 0u)
	{
		return 0;
	}
	directed_edge_limit = total_index_count * 2u;

	temporary_graph.left_vertex_count = left_mesh->vertex_count;
	temporary_graph.right_vertex_count = right_mesh->vertex_count;
	temporary_graph.left_rise_ids = (uint32_t *)silk_geometry_allocate_array(
		left_mesh->vertex_count, sizeof(*temporary_graph.left_rise_ids), 0);
	temporary_graph.right_rise_ids = (uint32_t *)silk_geometry_allocate_array(
		right_mesh->vertex_count, sizeof(*temporary_graph.right_rise_ids), 0);
	temporary_graph.nodes = (SilkRiseStitchNode *)silk_geometry_allocate_array(
		total_vertex_count, sizeof(*temporary_graph.nodes), 1);
	position_table = (SilkRisePositionEntry *)silk_geometry_allocate_array(
		position_capacity, sizeof(*position_table), 1);
	edge_table = (SilkRiseEdgeEntry *)silk_geometry_allocate_array(
		edge_capacity, sizeof(*edge_table), 1);
	directed_edges = (SilkRiseDirectedEdge *)silk_geometry_allocate_array(
		directed_edge_limit, sizeof(*directed_edges), 0);
	copy_sequence = (SilkRiseCopySequence *)silk_geometry_allocate_array(
		total_vertex_count, sizeof(*copy_sequence), 0);
	if (temporary_graph.left_rise_ids == NULL || temporary_graph.right_rise_ids == NULL ||
		temporary_graph.nodes == NULL || position_table == NULL || edge_table == NULL ||
		directed_edges == NULL || copy_sequence == NULL)
	{
		goto failure;
	}
	for (node_index = 0u; node_index < left_mesh->vertex_count; ++node_index)
	{
		temporary_graph.left_rise_ids[node_index] = UINT32_MAX;
		if (!silk_math_is_finite_float(left_mesh->rest_positions[node_index].x) ||
			!silk_math_is_finite_float(left_mesh->rest_positions[node_index].y) ||
			!silk_math_is_finite_float(left_mesh->rest_positions[node_index].z))
		{
			goto failure;
		}
	}
	for (node_index = 0u; node_index < right_mesh->vertex_count; ++node_index)
	{
		temporary_graph.right_rise_ids[node_index] = UINT32_MAX;
		if (!silk_math_is_finite_float(right_mesh->rest_positions[node_index].x) ||
			!silk_math_is_finite_float(right_mesh->rest_positions[node_index].y) ||
			!silk_math_is_finite_float(right_mesh->rest_positions[node_index].z))
		{
			goto failure;
		}
	}
	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		SilkStockingMesh *mesh = meshes[chart_index];
		uint32_t *rise_ids = chart_index == 0u ?
			temporary_graph.left_rise_ids : temporary_graph.right_rise_ids;
		size_t index_offset;
		for (index_offset = 0u; index_offset < mesh->index_count; index_offset += 3u)
		{
			uint32_t vertex_indices[3];
			uint32_t node_ids[3];
			size_t corner;

			vertex_indices[0] = mesh->indices[index_offset];
			vertex_indices[1] = mesh->indices[index_offset + 1u];
			vertex_indices[2] = mesh->indices[index_offset + 2u];
			if ((size_t)vertex_indices[0] >= mesh->vertex_count ||
				(size_t)vertex_indices[1] >= mesh->vertex_count ||
				(size_t)vertex_indices[2] >= mesh->vertex_count)
			{
				goto failure;
			}
			if ((double)mesh->rest_positions[vertex_indices[0]].y < 1.95)
			{
				continue;
			}
			for (corner = 0u; corner < 3u; ++corner)
			{
				if (!silk_geometry_rise_stitch_vertex(
						meshes,
						&temporary_graph,
						position_table,
						position_capacity,
						copy_sequence,
						&copy_sequence_count,
						(uint32_t)chart_index,
						vertex_indices[corner],
						&node_ids[corner]))
				{
					goto failure;
				}
				if (rise_ids[vertex_indices[corner]] != UINT32_MAX &&
					rise_ids[vertex_indices[corner]] != node_ids[corner])
				{
					goto failure;
				}
			}
			if (!silk_geometry_rise_add_edge(
					&temporary_graph, edge_table, edge_capacity, directed_edges,
					directed_edge_limit, &directed_edge_count, node_ids[0], node_ids[1]) ||
				!silk_geometry_rise_add_edge(
					&temporary_graph, edge_table, edge_capacity, directed_edges,
					directed_edge_limit, &directed_edge_count, node_ids[1], node_ids[2]) ||
				!silk_geometry_rise_add_edge(
					&temporary_graph, edge_table, edge_capacity, directed_edges,
					directed_edge_limit, &directed_edge_count, node_ids[2], node_ids[0]))
			{
				goto failure;
			}
		}
	}
	temporary_graph.copy_count = copy_sequence_count;
	temporary_graph.adjacent_count = directed_edge_count;
	temporary_graph.copies = (SilkRiseStitchCopy *)silk_geometry_allocate_array(
		temporary_graph.copy_count, sizeof(*temporary_graph.copies), 0);
	temporary_graph.adjacent_ids = (uint32_t *)silk_geometry_allocate_array(
		temporary_graph.adjacent_count, sizeof(*temporary_graph.adjacent_ids), 0);
	copy_cursors = (size_t *)silk_geometry_allocate_array(
		temporary_graph.node_count, sizeof(*copy_cursors), 0);
	adjacent_cursors = (size_t *)silk_geometry_allocate_array(
		temporary_graph.node_count, sizeof(*adjacent_cursors), 0);
	if ((temporary_graph.copy_count > 0u && temporary_graph.copies == NULL) ||
		(temporary_graph.adjacent_count > 0u && temporary_graph.adjacent_ids == NULL) ||
		(temporary_graph.node_count > 0u &&
			(copy_cursors == NULL || adjacent_cursors == NULL)))
	{
		goto failure;
	}
	{
		size_t copy_offset = 0u;
		size_t adjacent_offset = 0u;
		for (node_index = 0u; node_index < temporary_graph.node_count; ++node_index)
		{
			SilkRiseStitchNode *node = &temporary_graph.nodes[node_index];
			if (node->copy_count > SIZE_MAX - copy_offset ||
				node->adjacent_count > SIZE_MAX - adjacent_offset)
			{
				goto failure;
			}
			node->copy_offset = copy_offset;
			node->adjacent_offset = adjacent_offset;
			copy_cursors[node_index] = copy_offset;
			adjacent_cursors[node_index] = adjacent_offset;
			copy_offset += node->copy_count;
			adjacent_offset += node->adjacent_count;
			if (node->copy_count > 1u)
			{
				++temporary_graph.joined_stitch_count;
			}
		}
		if (copy_offset != temporary_graph.copy_count ||
			adjacent_offset != temporary_graph.adjacent_count)
		{
			goto failure;
		}
	}
	for (node_index = 0u; node_index < copy_sequence_count; ++node_index)
	{
		SilkRiseCopySequence sequence = copy_sequence[node_index];
		SilkRiseStitchCopy *copy = &temporary_graph.copies[
			copy_cursors[sequence.node_id]++];
		copy->chart_index = sequence.chart_index;
		copy->vertex_index = sequence.vertex_index;
	}
	for (node_index = 0u; node_index < directed_edge_count; ++node_index)
	{
		SilkRiseDirectedEdge edge = directed_edges[node_index];
		temporary_graph.adjacent_ids[adjacent_cursors[edge.source_id]++] = edge.destination_id;
	}

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		SilkStockingMesh *mesh = meshes[chart_index];
		uint32_t *rise_ids = chart_index == 0u ?
			temporary_graph.left_rise_ids : temporary_graph.right_rise_ids;
		size_t index_offset;
		for (index_offset = 0u; index_offset < mesh->index_count; index_offset += 3u)
		{
			size_t corner;
			for (corner = 0u; corner < 3u; ++corner)
			{
				uint32_t vertex_index = mesh->indices[index_offset + corner];
				uint32_t node_id = rise_ids[vertex_index];
				if (node_id != UINT32_MAX &&
					temporary_graph.nodes[node_id].copy_count > 1u)
				{
					SilkRiseStitchNode *node = &temporary_graph.nodes[node_id];
					if (node->face_count == SIZE_MAX || face_count == SIZE_MAX)
					{
						goto failure;
					}
					++node->face_count;
					++face_count;
				}
			}
		}
	}
	temporary_graph.face_count = face_count;
	temporary_graph.faces = (SilkRiseStitchFace *)silk_geometry_allocate_array(
		face_count, sizeof(*temporary_graph.faces), 0);
	face_cursors = (size_t *)silk_geometry_allocate_array(
		temporary_graph.node_count, sizeof(*face_cursors), 0);
	if ((face_count > 0u && temporary_graph.faces == NULL) ||
		(temporary_graph.node_count > 0u && face_cursors == NULL))
	{
		goto failure;
	}
	{
		size_t face_offset = 0u;
		for (node_index = 0u; node_index < temporary_graph.node_count; ++node_index)
		{
			SilkRiseStitchNode *node = &temporary_graph.nodes[node_index];
			if (node->face_count > SIZE_MAX - face_offset)
			{
				goto failure;
			}
			node->face_offset = face_offset;
			face_cursors[node_index] = face_offset;
			face_offset += node->face_count;
		}
		if (face_offset != face_count)
		{
			goto failure;
		}
	}
	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		SilkStockingMesh *mesh = meshes[chart_index];
		uint32_t *rise_ids = chart_index == 0u ?
			temporary_graph.left_rise_ids : temporary_graph.right_rise_ids;
		size_t index_offset;
		for (index_offset = 0u; index_offset < mesh->index_count; index_offset += 3u)
		{
			size_t corner;
			for (corner = 0u; corner < 3u; ++corner)
			{
				uint32_t vertex_index = mesh->indices[index_offset + corner];
				uint32_t node_id = rise_ids[vertex_index];
				if (node_id != UINT32_MAX &&
					temporary_graph.nodes[node_id].copy_count > 1u)
				{
					SilkRiseStitchFace *face = &temporary_graph.faces[face_cursors[node_id]++];
					face->chart_index = (uint32_t)chart_index;
					face->index_offset = index_offset;
				}
			}
		}
	}
	if (temporary_graph.node_count > 0u)
	{
		if (temporary_graph.node_count > SIZE_MAX / sizeof(SilkRiseNormalSum) ||
			temporary_graph.node_count > SIZE_MAX / sizeof(SilkVec3))
			goto failure;
		temporary_graph.normal_sum_scratch = (double *)malloc(
			temporary_graph.node_count * sizeof(SilkRiseNormalSum));
		temporary_graph.joined_normal_scratch = (SilkVec3 *)malloc(
			temporary_graph.node_count * sizeof(SilkVec3));
		temporary_graph.normal_scratch_node_capacity = temporary_graph.node_count;
		if (temporary_graph.normal_sum_scratch == NULL ||
			temporary_graph.joined_normal_scratch == NULL)
			goto failure;
	}
	if (!silk_geometry_update_rise_stitch_normals(
			&temporary_graph,
			left_mesh,
			left_mesh->rest_positions,
			left_mesh->rest_normals,
			right_mesh,
			right_mesh->rest_positions,
			right_mesh->rest_normals))
	{
		goto failure;
	}

	*result = temporary_graph;
	memset(&temporary_graph, 0, sizeof(temporary_graph));
	free(position_table);
	free(edge_table);
	free(directed_edges);
	free(copy_sequence);
	free(copy_cursors);
	free(adjacent_cursors);
	free(face_cursors);
	return 1;

failure:
	silk_geometry_destroy_rise_stitch_graph(&temporary_graph);
	free(position_table);
	free(edge_table);
	free(directed_edges);
	free(copy_sequence);
	free(copy_cursors);
	free(adjacent_cursors);
	free(face_cursors);
	return 0;
}
