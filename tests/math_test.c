#include "geometry.h"
#include "silk_math.h"
#include "profile.h"

#include <math.h>
#include <stdio.h>

static unsigned int silk_test_assertion_count = 0u;

#define SILK_TEST_CHECK(condition) \
	do \
	{ \
		++silk_test_assertion_count; \
		if (!(condition)) \
		{ \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
			return 0; \
		} \
	} while (0)

static int silk_test_near(float actual, float expected, float tolerance)
{
	return isfinite(actual) && fabsf(actual - expected) <= tolerance;
}

static int silk_test_math_scalar_primitives(void)
{
	float result = -99.0f;

	SILK_TEST_CHECK(silk_math_clamp_float(2.0f, 0.0f, 1.0f, &result));
	SILK_TEST_CHECK(result == 1.0f);
	SILK_TEST_CHECK(silk_math_clamp_float(-2.0f, 0.0f, 1.0f, &result));
	SILK_TEST_CHECK(result == 0.0f);
	SILK_TEST_CHECK(silk_math_clamp_float(0.25f, 0.0f, 1.0f, &result));
	SILK_TEST_CHECK(result == 0.25f);
	SILK_TEST_CHECK(!silk_math_clamp_float(0.0f, 2.0f, 1.0f, &result));
	SILK_TEST_CHECK(silk_math_smoothstep(0.0f, 1.0f, -1.0f, &result));
	SILK_TEST_CHECK(result == 0.0f);
	SILK_TEST_CHECK(silk_math_smoothstep(0.0f, 1.0f, 0.5f, &result));
	SILK_TEST_CHECK(silk_test_near(result, 0.5f, 1.0e-7f));
	SILK_TEST_CHECK(silk_math_smoothstep(0.0f, 1.0f, 2.0f, &result));
	SILK_TEST_CHECK(result == 1.0f);
	SILK_TEST_CHECK(!silk_math_smoothstep(1.0f, 1.0f, 0.5f, &result));
	SILK_TEST_CHECK(silk_math_gaussian_weight(2.0f, 2.0f, 0.5f, &result));
	SILK_TEST_CHECK(result == 1.0f);
	SILK_TEST_CHECK(silk_math_gaussian_weight(2.5f, 2.0f, 0.5f, &result));
	SILK_TEST_CHECK(silk_test_near(result, (float)exp(-1.0), 1.0e-7f));
	SILK_TEST_CHECK(!silk_math_gaussian_weight(2.0f, 2.0f, 0.0f, &result));
	return 1;
}

static int silk_test_math_vector_primitives(void)
{
	SilkVec3 left = {1.0f, 0.0f, 0.0f};
	SilkVec3 up = {0.0f, 1.0f, 0.0f};
	SilkVec3 cross = silk_math_cross_vec3(left, up);
	SilkVec3 normalized;
	SilkVec3 zero = {0.0f, 0.0f, 0.0f};
	SilkVec3 non_finite = {NAN, 0.0f, 0.0f};
	SilkVec3 large = {3.0e38f, 3.0e38f, 0.0f};

	SILK_TEST_CHECK(cross.x == 0.0f && cross.y == 0.0f && cross.z == 1.0f);
	SILK_TEST_CHECK(silk_math_dot_vec3(left, up) == 0.0f);
	SILK_TEST_CHECK(silk_math_normalize_vec3(zero, &normalized));
	SILK_TEST_CHECK(normalized.x == 0.0f && normalized.y == 0.0f && normalized.z == 0.0f);
	SILK_TEST_CHECK(silk_math_normalize_vec3((SilkVec3){3.0f, 4.0f, 0.0f}, &normalized));
	SILK_TEST_CHECK(silk_test_near(normalized.x, 0.6f, 1.0e-7f));
	SILK_TEST_CHECK(silk_test_near(normalized.y, 0.8f, 1.0e-7f));
	SILK_TEST_CHECK(silk_math_normalize_vec3(large, &normalized));
	SILK_TEST_CHECK(silk_test_near(silk_math_dot_vec3(normalized, normalized), 1.0f, 2.0e-7f));
	SILK_TEST_CHECK(!silk_math_normalize_vec3(non_finite, &normalized));
	return 1;
}

static int silk_test_geometry_curve_linear_columns(void)
{
	const float landmark_x[] = {0.0f, 1.0f, 3.0f, 4.0f};
	const float values[] = {0.0f, 5.0f, 2.0f, 4.0f, 6.0f, 2.0f, 8.0f, 1.0f};
	float slopes[8] = {0.0f};
	SilkCurveView curve;
	float result = -1.0f;

	SILK_TEST_CHECK(silk_geometry_build_curve_slopes(landmark_x, values, 4u, 2u, slopes));
	curve.landmark_x = landmark_x;
	curve.values = values;
	curve.slopes = slopes;
	curve.point_count = 4u;
	curve.column_count = 2u;
	SILK_TEST_CHECK(silk_geometry_sample_curve(&curve, 2.0f, 0u, &result));
	SILK_TEST_CHECK(silk_test_near(result, 4.0f, 1.0e-6f));
	SILK_TEST_CHECK(silk_geometry_sample_curve(&curve, 2.0f, 1u, &result));
	SILK_TEST_CHECK(silk_test_near(result, 3.0f, 1.0e-6f));
	SILK_TEST_CHECK(silk_geometry_sample_curve(&curve, -10.0f, 0u, &result));
	SILK_TEST_CHECK(result == 0.0f);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&curve, 10.0f, 1u, &result));
	SILK_TEST_CHECK(result == 1.0f);
	SILK_TEST_CHECK(!silk_geometry_sample_curve(&curve, 2.0f, 2u, &result));
	return 1;
}

static int silk_test_geometry_curve_turning_point(void)
{
	const float landmark_x[] = {0.0f, 1.0f, 2.0f};
	const float values[] = {0.0f, 1.0f, 0.0f};
	float slopes[3] = {0.0f};
	SilkCurveView curve;
	float result;
	unsigned int sample_index;

	SILK_TEST_CHECK(silk_geometry_build_curve_slopes(landmark_x, values, 3u, 1u, slopes));
	SILK_TEST_CHECK(slopes[1] == 0.0f);
	curve.landmark_x = landmark_x;
	curve.values = values;
	curve.slopes = slopes;
	curve.point_count = 3u;
	curve.column_count = 1u;

	for (sample_index = 0u; sample_index <= 100u; ++sample_index)
	{
		float x = (float)sample_index * 0.02f;
		SILK_TEST_CHECK(silk_geometry_sample_curve(&curve, x, 0u, &result));
		SILK_TEST_CHECK(result >= -1.0e-6f && result <= 1.0f + 1.0e-6f);
	}
	return 1;
}

static int silk_test_geometry_curve_rejects_invalid_input(void)
{
	const float duplicate_x[] = {0.0f, 1.0f, 1.0f};
	const float values[] = {0.0f, 1.0f, 2.0f};
	float slopes[] = {7.0f, 7.0f, 7.0f};
	const float valid_x[] = {0.0f, 1.0f, 2.0f};
	SilkCurveView curve;
	float result = 123.0f;

	SILK_TEST_CHECK(!silk_geometry_build_curve_slopes(duplicate_x, values, 3u, 1u, slopes));
	SILK_TEST_CHECK(slopes[0] == 7.0f && slopes[1] == 7.0f && slopes[2] == 7.0f);
	SILK_TEST_CHECK(!silk_geometry_build_curve_slopes(valid_x, values, 1u, 1u, slopes));
	curve.landmark_x = duplicate_x;
	curve.values = values;
	curve.slopes = slopes;
	curve.point_count = 3u;
	curve.column_count = 1u;
	SILK_TEST_CHECK(!silk_geometry_sample_curve(&curve, 0.5f, 0u, &result));
	SILK_TEST_CHECK(result == 123.0f);
	curve.landmark_x = valid_x;
	SILK_TEST_CHECK(!silk_geometry_sample_curve(&curve, NAN, 0u, &result));
	SILK_TEST_CHECK(result == 123.0f);
	return 1;
}

static int silk_test_profile_tables(void)
{
	SilkProfileSet profiles = {0};
	SilkProfileSet copied_profiles;
	SilkCurveView leg_curve;
	SilkCurveView torso_curve;
	float result = -1.0f;

	SILK_TEST_CHECK(!silk_profile_get_leg_curve(&profiles, &leg_curve));
	SILK_TEST_CHECK(silk_profile_initialize(&profiles));
	SILK_TEST_CHECK(profiles.initialized != 0);
	SILK_TEST_CHECK(silk_profile_get_leg_curve(&profiles, &leg_curve));
	SILK_TEST_CHECK(leg_curve.point_count == SILK_PROFILE_LEG_POINT_COUNT);
	SILK_TEST_CHECK(leg_curve.column_count == SILK_PROFILE_LEG_COLUMN_COUNT);

	SILK_TEST_CHECK(silk_geometry_sample_curve(&leg_curve, 0.48f, SILK_LEG_PROFILE_HALF_WIDTH, &result));
	SILK_TEST_CHECK(result == 0.184f);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&leg_curve, 2.00f, SILK_LEG_PROFILE_FRONT, &result));
	SILK_TEST_CHECK(result == 0.328f);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&leg_curve, 3.92f, SILK_LEG_PROFILE_BACK, &result));
	SILK_TEST_CHECK(result == -0.450f);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&leg_curve, -1.0f, SILK_LEG_PROFILE_HALF_WIDTH, &result));
	SILK_TEST_CHECK(result == 0.150f);

	copied_profiles = profiles;
	SILK_TEST_CHECK(silk_profile_get_leg_curve(&copied_profiles, &leg_curve));
	SILK_TEST_CHECK(silk_geometry_sample_curve(&leg_curve, 3.24f, SILK_LEG_PROFILE_HALF_WIDTH, &result));
	SILK_TEST_CHECK(result == 0.435f);

	SILK_TEST_CHECK(silk_profile_get_torso_curve(&profiles, &torso_curve));
	SILK_TEST_CHECK(torso_curve.point_count == SILK_PROFILE_TORSO_POINT_COUNT);
	SILK_TEST_CHECK(torso_curve.column_count == SILK_PROFILE_TORSO_COLUMN_COUNT);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&torso_curve, 4.187f, SILK_TORSO_PROFILE_WIDTH, &result));
	SILK_TEST_CHECK(result == 0.566f);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&torso_curve, 4.187f, SILK_TORSO_PROFILE_FRONT, &result));
	SILK_TEST_CHECK(result == 0.405f);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&torso_curve, 4.395f, SILK_TORSO_PROFILE_WIDTH, &result));
	SILK_TEST_CHECK(result == 0.515f);
	SILK_TEST_CHECK(silk_geometry_sample_curve(&torso_curve, 4.40f, SILK_TORSO_PROFILE_BACK, &result));
	SILK_TEST_CHECK(result == -0.290f);
	SILK_TEST_CHECK(!silk_profile_initialize(NULL));
	SILK_TEST_CHECK(!silk_profile_get_torso_curve(NULL, &torso_curve));
	SILK_TEST_CHECK(!silk_profile_get_torso_curve(&profiles, NULL));

	return 1;
}

int main(void)
{
	if (!silk_test_math_scalar_primitives() ||
		!silk_test_math_vector_primitives() ||
		!silk_test_geometry_curve_linear_columns() ||
		!silk_test_geometry_curve_turning_point() ||
		!silk_test_geometry_curve_rejects_invalid_input() ||
		!silk_test_profile_tables())
		return 1;

	printf("math/profile tests passed: %u assertions\n", silk_test_assertion_count);
	return 0;
}
