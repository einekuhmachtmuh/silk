#include "geometry.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>

static unsigned silk_geometry_curve_test_count;
static unsigned silk_geometry_curve_test_failure_count;

static void silk_geometry_curve_test_expect_close(
	const char *name,
	float actual,
	float expected,
	float tolerance)
{
	silk_geometry_curve_test_count++;
	if (!isfinite(actual) || fabsf(actual - expected) > tolerance)
	{
		fprintf(stderr, "FAIL %s: expected %.9g, got %.9g (tolerance %.3g)\n", name, expected, actual, tolerance);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_geometry_curve_test_expect_rejected(
	const char *name,
	const float *rows,
	size_t row_count,
	size_t row_stride,
	size_t column_index,
	float x)
{
	float sample = 123.0f;
	int result = silk_geometry_sample_curve(rows, row_count, row_stride, column_index, x, &sample);

	silk_geometry_curve_test_count++;
	if (result != 0 || sample != 0.0f)
	{
		fprintf(stderr, "FAIL %s: invalid curve was not rejected cleanly\n", name);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_geometry_curve_test_profile_value(
	const char *name,
	float height,
	SilkGeometryProfileColumn column,
	float expected,
	float tolerance)
{
	float sample = 123.0f;
	int result = silk_geometry_sample_profile(height, column, &sample);

	silk_geometry_curve_test_count++;
	if (result == 0 || !isfinite(sample) || fabsf(sample - expected) > tolerance)
	{
		fprintf(stderr, "FAIL %s: expected %.9g, got %.9g (tolerance %.3g)\n", name, expected, sample, tolerance);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_geometry_curve_test_profile_samples(void)
{
	silk_geometry_curve_test_profile_value("profile low clamp", -1.0f, SILK_GEOMETRY_PROFILE_HALF_WIDTH, .150f, 1e-7f);
	silk_geometry_curve_test_profile_value("profile high clamp", 4.5f, SILK_GEOMETRY_PROFILE_BACK, -.450f, 1e-7f);
	silk_geometry_curve_test_profile_value("profile exact landmark", 1.50f, SILK_GEOMETRY_PROFILE_FRONT, .291f, 1e-7f);
	silk_geometry_curve_test_profile_value(
		"profile interpolated half width", 1.56f, SILK_GEOMETRY_PROFILE_HALF_WIDTH, .227207547f, 3e-7f);
	silk_geometry_curve_test_profile_value(
		"profile interpolated front", 1.56f, SILK_GEOMETRY_PROFILE_FRONT, .303156403f, 3e-7f);
	silk_geometry_curve_test_profile_value(
		"profile interpolated centre", 1.56f, SILK_GEOMETRY_PROFILE_CENTER, .346332435f, 3e-7f);
	silk_geometry_curve_test_profile_value(
		"profile interpolated back", 1.56f, SILK_GEOMETRY_PROFILE_BACK, -.208038790f, 3e-7f);
	silk_geometry_curve_test_profile_value("profile flat tangent", 1.65f, SILK_GEOMETRY_PROFILE_BACK, -.202f, 1e-7f);
}

static void silk_geometry_curve_test_limiter(void)
{
	static const float rows[][3] = {
		{0.0f, 0.0f, 0.0f},
		{1.0f, 1.0f, 0.0f},
		{2.0f, .5f, 1.0f}
	};
	float sample = 0.0f;

	if (silk_geometry_sample_curve(&rows[0][0], 3u, 3u, 1u, .5f, &sample))
	{
		silk_geometry_curve_test_expect_close("shape-preserving turning-point limiter", sample, .625f, 1e-7f);
	}
	else
	{
		silk_geometry_curve_test_expect_close("shape-preserving curve rejected", 1.0f, 0.0f, 0.0f);
	}
}

static void silk_geometry_curve_test_invalid_inputs(void)
{
	static const float duplicate_rows[][2] = {{0.0f, 1.0f}, {1.0f, 2.0f}, {1.0f, 3.0f}};
	static const float descending_rows[][2] = {{0.0f, 1.0f}, {2.0f, 2.0f}, {1.0f, 3.0f}};
	static const float non_finite_rows[][2] = {{0.0f, 1.0f}, {1.0f, NAN}, {2.0f, 3.0f}};

	silk_geometry_curve_test_expect_rejected("null table", NULL, 3u, 2u, 1u, .5f);
	silk_geometry_curve_test_expect_rejected("too few rows", duplicate_rows[0], 1u, 2u, 1u, .5f);
	silk_geometry_curve_test_expect_rejected("too few columns", duplicate_rows[0], 3u, 1u, 0u, .5f);
	silk_geometry_curve_test_expect_rejected("domain column selection", duplicate_rows[0], 3u, 2u, 0u, .5f);
	silk_geometry_curve_test_expect_rejected("column out of range", duplicate_rows[0], 3u, 2u, 2u, .5f);
	silk_geometry_curve_test_expect_rejected("duplicate domain", duplicate_rows[0], 3u, 2u, 1u, .5f);
	silk_geometry_curve_test_expect_rejected("descending domain", descending_rows[0], 3u, 2u, 1u, .5f);
	silk_geometry_curve_test_expect_rejected("non-finite sample column", non_finite_rows[0], 3u, 2u, 1u, .5f);
	silk_geometry_curve_test_expect_rejected("non-finite query", duplicate_rows[0], 3u, 2u, 1u, NAN);
	silk_geometry_curve_test_expect_rejected("infinite query", duplicate_rows[0], 3u, 2u, 1u, INFINITY);
	silk_geometry_curve_test_expect_rejected("row offset overflow", duplicate_rows[0], SIZE_MAX, 3u, 1u, .5f);
}

static void silk_geometry_curve_test_invalid_profile_request(void)
{
	float sample = 123.0f;
	int result = silk_geometry_sample_profile(.5f, (SilkGeometryProfileColumn)0, &sample);

	silk_geometry_curve_test_count++;
	if (result != 0 || sample != 0.0f)
	{
		fprintf(stderr, "FAIL invalid profile column\n");
		silk_geometry_curve_test_failure_count++;
	}

	silk_geometry_curve_test_count++;
	if (silk_geometry_sample_profile(NAN, SILK_GEOMETRY_PROFILE_FRONT, &sample) != 0 || sample != 0.0f)
	{
		fprintf(stderr, "FAIL non-finite profile height\n");
		silk_geometry_curve_test_failure_count++;
	}

	silk_geometry_curve_test_count++;
	if (silk_geometry_sample_curve(NULL, 3u, 2u, 1u, .5f, NULL) != 0)
	{
		fprintf(stderr, "FAIL null output pointer\n");
		silk_geometry_curve_test_failure_count++;
	}
}


static void silk_test_geometry_leg_center_value(
	const char *name,
	float height,
	int side,
	float expected_x,
	float expected_z,
	float tolerance)
{
	SilkLegCenter center = {0.0f, 0.0f};
	const int result = silk_geometry_calculate_leg_center(height, side, &center);

	silk_geometry_curve_test_count++;
	if (!result || !isfinite(center.x) || !isfinite(center.z) ||
		fabsf(center.x - expected_x) > tolerance || fabsf(center.z - expected_z) > tolerance)
	{
		fprintf(stderr,
				"FAIL %s: expected (%.9g, %.9g), got (%.9g, %.9g), tolerance %.3g\n",
				name,
				expected_x,
				expected_z,
				center.x,
				center.z,
				tolerance);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_half_depth_value(
	const char *name,
	float height,
	float expected,
	float tolerance)
{
	float half_depth = 123.0f;
	const int result = silk_geometry_calculate_half_depth(height, &half_depth);

	silk_geometry_curve_test_count++;
	if (!result || !isfinite(half_depth) || fabsf(half_depth - expected) > tolerance)
	{
		fprintf(stderr,
				"FAIL %s: expected %.9g, got %.9g (tolerance %.3g)\n",
				name,
				expected,
				half_depth,
				tolerance);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_stance_height_value(
	const char *name,
	float height,
	int side,
	float expected,
	float tolerance)
{
	float stance_height = 123.0f;
	const int result = silk_geometry_calculate_stance_height(height, side, &stance_height);

	silk_geometry_curve_test_count++;
	if (!result || !isfinite(stance_height) || fabsf(stance_height - expected) > tolerance)
	{
		fprintf(stderr,
				"FAIL %s: expected %.9g, got %.9g (tolerance %.3g)\n",
				name,
				expected,
				stance_height,
				tolerance);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_adductor_width_value(
	const char *name,
	float height,
	float medial,
	float azimuth_cosine,
	float expected,
	float tolerance)
{
	float width = 123.0f;
	const int result = silk_geometry_calculate_adductor_width(height, medial, azimuth_cosine, &width);

	silk_geometry_curve_test_count++;
	if (!result || !isfinite(width) || fabsf(width - expected) > tolerance)
	{
		fprintf(stderr,
				"FAIL %s: expected %.9g, got %.9g (tolerance %.3g)\n",
				name,
				expected,
				width,
				tolerance);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_leg_cross_section_samples(void)
{
	silk_test_geometry_leg_center_value("left leg centre at ankle", 0.0f, -1, -.46994235f, -.15994617f, 5e-6f);
	silk_test_geometry_leg_center_value("right leg centre at ankle", 0.0f, 1, .46999080f, -.05700000f, 5e-6f);
	silk_test_geometry_leg_center_value("left leg centre at knee", 1.60f, -1, -.35429615f, -.02164376f, 5e-6f);
	silk_test_geometry_leg_center_value("left leg centre at upper thigh", 2.99f, -1, -.42614906f, -.02239958f, 5e-6f);
	silk_test_geometry_leg_center_value("right leg centre at pelvic blend", 3.24f, 1, .42898868f, -.04400000f, 5e-6f);
	silk_test_geometry_leg_center_value("right leg centre above profile", 4.50f, 1, .42900000f, -.05000000f, 5e-6f);

	silk_test_geometry_half_depth_value("half depth at ankle", 0.0f, .17000000f, 2e-6f);
	silk_test_geometry_half_depth_value("half depth at knee", 1.60f, .25614120f, 5e-6f);
	silk_test_geometry_half_depth_value("half depth at upper thigh", 3.42f, .45450000f, 3e-6f);
	silk_test_geometry_half_depth_value("half depth above profile", 4.50f, .40000000f, 2e-6f);

	silk_test_geometry_stance_height_value("left stance at ankle", 0.0f, -1, .01800000f, 1e-7f);
	silk_test_geometry_stance_height_value("right stance at ankle", 0.0f, 1, 0.0f, 1e-7f);
	silk_test_geometry_stance_height_value("left stance at upper thigh", 2.99f, -1, .00805967f, 5e-6f);
	silk_test_geometry_stance_height_value("left stance above fade", 3.24f, -1, 0.0f, 1e-7f);
	silk_test_geometry_stance_height_value("right stance above fade", 3.24f, 1, 0.0f, 1e-7f);

	silk_test_geometry_adductor_width_value("adductor front rail", 2.99f, .50f, 1.0f, .21806854f, 5e-6f);
	silk_test_geometry_adductor_width_value("adductor upper arch front", 3.185f, .60f, 1.0f, .11419411f, 5e-6f);
	silk_test_geometry_adductor_width_value("adductor upper arch rear", 3.185f, .60f, -1.0f, .04044710f, 5e-6f);
	silk_test_geometry_adductor_width_value("adductor interpolated medial", 3.30f, .40f, 1.0f, .17478812f, 5e-6f);
	silk_test_geometry_adductor_width_value("adductor terminal arch", 3.42f, .70f, -1.0f, .00004416f, 5e-6f);
	silk_test_geometry_adductor_width_value("adductor below arch domain", 2.40f, .70f, 1.0f, .17934924f, 5e-6f);
}

static void silk_test_geometry_leg_cross_section_invalid_inputs(void)
{
	SilkLegCenter center = {123.0f, 123.0f};
	float value = 123.0f;
	int result;

	result = silk_geometry_calculate_leg_center(.5f, 0, &center);
	silk_geometry_curve_test_count++;
	if (result != 0 || center.x != 0.0f || center.z != 0.0f)
	{
		fprintf(stderr, "FAIL leg centre invalid side\n");
		silk_geometry_curve_test_failure_count++;
	}

	center.x = 123.0f;
	center.z = 123.0f;
	result = silk_geometry_calculate_leg_center(NAN, -1, &center);
	silk_geometry_curve_test_count++;
	if (result != 0 || center.x != 0.0f || center.z != 0.0f)
	{
		fprintf(stderr, "FAIL leg centre non-finite height\n");
		silk_geometry_curve_test_failure_count++;
	}

	silk_geometry_curve_test_count++;
	if (silk_geometry_calculate_leg_center(.5f, -1, NULL) != 0)
	{
		fprintf(stderr, "FAIL leg centre null output\n");
		silk_geometry_curve_test_failure_count++;
	}

	value = 123.0f;
	result = silk_geometry_calculate_half_depth(NAN, &value);
	silk_geometry_curve_test_count++;
	if (result != 0 || value != 0.0f)
	{
		fprintf(stderr, "FAIL half depth non-finite height\n");
		silk_geometry_curve_test_failure_count++;
	}

	silk_geometry_curve_test_count++;
	if (silk_geometry_calculate_half_depth(.5f, NULL) != 0)
	{
		fprintf(stderr, "FAIL half depth null output\n");
		silk_geometry_curve_test_failure_count++;
	}

	value = 123.0f;
	result = silk_geometry_calculate_stance_height(.5f, 0, &value);
	silk_geometry_curve_test_count++;
	if (result != 0 || value != 0.0f)
	{
		fprintf(stderr, "FAIL stance height invalid side\n");
		silk_geometry_curve_test_failure_count++;
	}

	value = 123.0f;
	result = silk_geometry_calculate_stance_height(NAN, -1, &value);
	silk_geometry_curve_test_count++;
	if (result != 0 || value != 0.0f)
	{
		fprintf(stderr, "FAIL stance height non-finite height\n");
		silk_geometry_curve_test_failure_count++;
	}

	silk_geometry_curve_test_count++;
	if (silk_geometry_calculate_stance_height(.5f, -1, NULL) != 0)
	{
		fprintf(stderr, "FAIL stance height null output\n");
		silk_geometry_curve_test_failure_count++;
	}

	value = 123.0f;
	result = silk_geometry_calculate_adductor_width(NAN, .5f, 1.0f, &value);
	silk_geometry_curve_test_count++;
	if (result != 0 || value != 0.0f)
	{
		fprintf(stderr, "FAIL adductor non-finite height\n");
		silk_geometry_curve_test_failure_count++;
	}

	value = 123.0f;
	result = silk_geometry_calculate_adductor_width(3.0f, NAN, 1.0f, &value);
	silk_geometry_curve_test_count++;
	if (result != 0 || value != 0.0f)
	{
		fprintf(stderr, "FAIL adductor non-finite medial coordinate\n");
		silk_geometry_curve_test_failure_count++;
	}

	value = 123.0f;
	result = silk_geometry_calculate_adductor_width(3.0f, .5f, INFINITY, &value);
	silk_geometry_curve_test_count++;
	if (result != 0 || value != 0.0f)
	{
		fprintf(stderr, "FAIL adductor non-finite azimuth cosine\n");
		silk_geometry_curve_test_failure_count++;
	}

	silk_geometry_curve_test_count++;
	if (silk_geometry_calculate_adductor_width(3.0f, .5f, 1.0f, NULL) != 0)
	{
		fprintf(stderr, "FAIL adductor null output\n");
		silk_geometry_curve_test_failure_count++;
	}

	value = 123.0f;
	result = silk_geometry_calculate_adductor_width(3.0f, -3.0e38f, 1.0f, &value);
	silk_geometry_curve_test_count++;
	if (result != 0 || value != 0.0f)
	{
		fprintf(stderr, "FAIL adductor overflow result\n");
		silk_geometry_curve_test_failure_count++;
	}
}


static void silk_test_geometry_thigh_surface_value(
	const char *name,
	float u,
	float height,
	int side,
	float expected_x,
	float expected_y,
	float expected_z,
	float tolerance)
{
	SilkGeometryPoint point = {0.0f, 0.0f, 0.0f};
	const int result = silk_geometry_calculate_thigh_surface_base(u, height, side, &point);

	silk_geometry_curve_test_count++;
	if (!result || !isfinite(point.x) || !isfinite(point.y) || !isfinite(point.z) ||
		fabsf(point.x - expected_x) > tolerance || fabsf(point.y - expected_y) > tolerance ||
		fabsf(point.z - expected_z) > tolerance)
	{
		fprintf(stderr,
				"FAIL %s: expected (%.9g, %.9g, %.9g), got (%.9g, %.9g, %.9g), tolerance %.3g\n",
				name,
				expected_x,
				expected_y,
				expected_z,
				point.x,
				point.y,
				point.z,
				tolerance);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_thigh_surface_rejected(const char *name, float u, float height, int side)
{
	SilkGeometryPoint point = {123.0f, 123.0f, 123.0f};
	const int result = silk_geometry_calculate_thigh_surface_base(u, height, side, &point);

	silk_geometry_curve_test_count++;
	if (result != 0 || point.x != 0.0f || point.y != 0.0f || point.z != 0.0f)
	{
		fprintf(stderr, "FAIL %s: invalid thigh surface input was not rejected cleanly\n", name);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_thigh_surface_base_samples(void)
{
	silk_test_geometry_thigh_surface_value(
		"left anterior knee", 0.5f, 1.59f, -1, -.35449008f, 1.60800000f, .25681262f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"right anterior knee", 0.5f, 1.63f, 1, .36301079f, 1.63000000f, .35300074f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"left posterior knee", 0.0f, 1.59f, -1, -.35449008f, 1.60800000f, -.25932106f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"right posterior knee", 0.0f, 1.63f, 1, .36301079f, 1.63000000f, -.16461150f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"left medial calf", 0.25f, 0.97f, -1, -.68820030f, .98800000f, -.12577818f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"right medial calf", 0.75f, 0.97f, 1, .69220402f, .97000000f, -.02722676f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"left lateral calf", 0.75f, 0.97f, -1, -.15236635f, .98800000f, -.12577818f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"right lateral calf", 0.25f, 0.97f, 1, .15637007f, .97000000f, -.02722676f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"left anterior upper thigh", 0.5f, 2.39f, -1, -.40110985f, 2.40800000f, .31024170f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"right anterior upper thigh", 0.5f, 2.39f, 1, .40362807f, 2.39000000f, .41044399f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"left posterior upper thigh", 0.0f, 2.39f, -1, -.40110985f, 2.40800000f, -.36470936f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"right posterior upper thigh", 0.0f, 2.39f, 1, .40362807f, 2.39000000f, -.26450739f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"left oblique cross-section", 0.125f, 1.08f, -1, -.59320734f, 1.09800000f, -.31418019f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"right oblique cross-section", 0.875f, 1.08f, 1, .59839036f, 1.08000000f, -.21692797f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"left seam endpoint", 1.0f, 0.0f, -1, -.46994235f, .01800000f, -.32994617f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"right seam endpoint", 1.0f, 0.0f, 1, .46999080f, 0.0f, -.22700000f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"left upper base boundary", 0.5f, 2.48f, -1, -.40654314f, 2.49800000f, .31793831f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"right upper base boundary", 0.0f, 2.48f, 1, .40839616f, 2.48000000f, -.28325029f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"left medial upper base boundary", 0.25f, 2.48f, -1, -.74210728f, 2.49800000f, -.03793235f, 2e-5f);
	silk_test_geometry_thigh_surface_value(
		"right medial upper base boundary", 0.75f, 2.48f, 1, .74396030f, 2.48000000f, .06300874f, 2e-5f);
}

static void silk_test_geometry_thigh_surface_base_invalid_inputs(void)
{
	silk_test_geometry_thigh_surface_rejected("invalid thigh surface side", 0.5f, 1.0f, 0);
	silk_test_geometry_thigh_surface_rejected("non-finite thigh surface u", NAN, 1.0f, -1);
	silk_test_geometry_thigh_surface_rejected("thigh surface u below range", -0.01f, 1.0f, -1);
	silk_test_geometry_thigh_surface_rejected("non-finite thigh surface height", 0.5f, INFINITY, -1);
	silk_test_geometry_thigh_surface_rejected("thigh surface height below range", 0.5f, -0.01f, -1);
	silk_test_geometry_thigh_surface_rejected("thigh surface height above base domain", 0.5f, 2.4801f, -1);

	silk_geometry_curve_test_count++;
	if (silk_geometry_calculate_thigh_surface_base(0.5f, 1.0f, -1, NULL) != 0)
	{
		fprintf(stderr, "FAIL null thigh surface output\n");
		silk_geometry_curve_test_failure_count++;
	}
}


static void silk_test_geometry_pelvic_surface_value(
	const char *name,
	float height,
	float sine,
	float cosine,
	float expected_x,
	float expected_y,
	float expected_z,
	float tolerance)
{
	SilkGeometryPoint point = {0.0f, 0.0f, 0.0f};
	const int result = silk_geometry_calculate_pelvic_surface(height, sine, cosine, &point);

	silk_geometry_curve_test_count++;
	if (!result || !isfinite(point.x) || !isfinite(point.y) || !isfinite(point.z) ||
		fabsf(point.x - expected_x) > tolerance || fabsf(point.y - expected_y) > tolerance ||
		fabsf(point.z - expected_z) > tolerance)
	{
		fprintf(stderr,
				"FAIL %s: expected (%.9g, %.9g, %.9g), got (%.9g, %.9g, %.9g), tolerance %.3g\n",
				name,
				expected_x,
				expected_y,
				expected_z,
				point.x,
				point.y,
				point.z,
				tolerance);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_pelvic_surface_rejected(
	const char *name,
	float height,
	float sine,
	float cosine)
{
	SilkGeometryPoint point = {123.0f, 123.0f, 123.0f};
	const int result = silk_geometry_calculate_pelvic_surface(height, sine, cosine, &point);

	silk_geometry_curve_test_count++;
	if (result != 0 || point.x != 0.0f || point.y != 0.0f || point.z != 0.0f)
	{
		fprintf(stderr, "FAIL %s: invalid pelvic surface input was not rejected cleanly\n", name);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_pelvic_surface_samples(void)
{
	const float sqrt_half = 0.70710678118654752440f;
	const float sqrt_three_quarters = 0.86602540378443864676f;
	const float tolerance = 3e-5f;

	silk_test_geometry_pelvic_surface_value(
		"lower posterior centre", 3.00f, 0.0f, -1.0f, 0.0f, 3.00f, -.44620491f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"lower anterior centre", 3.00f, 0.0f, 1.0f, 0.0f, 3.00f, .41114666f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"lower right lateral", 3.00f, 1.0f, 0.0f, .86903550f, 3.00f, -.05252684f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"lower left lateral", 3.00f, -1.0f, 0.0f, -.86903550f, 3.00f, -.05252684f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"seat posterior centre", 3.38f, 0.0f, -1.0f, 0.0f, 3.38f, -.48478398f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"seat posterior left oblique", 3.38f, -.5f, -sqrt_three_quarters, -.43122243f, 3.38f, -.61929786f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"seat posterior right oblique", 3.38f, .5f, -sqrt_three_quarters, .43122243f, 3.38f, -.61929786f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"seat lateral", 3.38f, 1.0f, 0.0f, .86244486f, 3.38f, -.11287783f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"seat anterior centre", 3.38f, 0.0f, 1.0f, 0.0f, 3.38f, .41862617f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"sacrum posterior centre", 3.99f, 0.0f, -1.0f, 0.0f, 3.99f, -.38211806f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"sacrum anterior centre", 3.99f, 0.0f, 1.0f, 0.0f, 3.99f, .43331415f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"iliac lateral", 4.00f, 1.0f, 0.0f, .65718876f, 4.00f, .02988560f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"iliac oblique", 4.00f, sqrt_half, sqrt_half, .46470263f, 4.00f, .31469416f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"lower belly front", 3.86f, 0.0f, 1.0f, 0.0f, 3.86f, .45627837f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"lower belly left oblique", 3.86f, -sqrt_half, sqrt_half, -.51173113f, 3.86f, .30619719f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"lower belly right oblique", 3.86f, sqrt_half, sqrt_half, .51173113f, 3.86f, .30619719f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"upper lumbar posterior", 4.20f, 0.0f, -1.0f, 0.0f, 4.20f, -.29012641f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"upper lumbar lateral", 4.20f, 1.0f, 0.0f, .56058018f, 4.20f, .05651188f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"torso lower table endpoint", 2.86f, 0.0f, 1.0f, 0.0f, 2.86f, .40901043f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"torso upper table endpoint", 4.395f, 1.0f, 0.0f, .515f, 4.395f, .0475f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"torso lower endpoint clamp", 2.0f, 0.0f, 1.0f, 0.0f, 2.0f, .40901043f, tolerance);
	silk_test_geometry_pelvic_surface_value(
		"torso upper endpoint clamp", 4.5f, 1.0f, 0.0f, .515f, 4.5f, .0475f, tolerance);
}

static void silk_test_geometry_pelvic_surface_invalid_inputs(void)
{
	silk_test_geometry_pelvic_surface_rejected("pelvis non-finite height", NAN, 0.0f, 1.0f);
	silk_test_geometry_pelvic_surface_rejected("pelvis non-finite sine", 3.38f, NAN, 1.0f);
	silk_test_geometry_pelvic_surface_rejected("pelvis non-finite cosine", 3.38f, 0.0f, INFINITY);
	silk_test_geometry_pelvic_surface_rejected("pelvis sine outside unit range", 3.38f, 1.001f, 0.0f);
	silk_test_geometry_pelvic_surface_rejected("pelvis cosine outside unit range", 3.38f, 0.0f, -1.001f);

	silk_geometry_curve_test_count++;
	if (silk_geometry_calculate_pelvic_surface(3.38f, 0.0f, 1.0f, NULL) != 0)
	{
		fprintf(stderr, "FAIL null pelvic surface output\n");
		silk_geometry_curve_test_failure_count++;
	}
}


static void silk_test_geometry_half_pelvis_value(
	const char *name,
	float height,
	int side,
	float sine,
	float cosine,
	float expected_x,
	float expected_y,
	float expected_z,
	float tolerance)
{
	SilkGeometryPoint point = {123.0f, 123.0f, 123.0f};
	const int result = silk_geometry_calculate_half_pelvis(height, side, sine, cosine, &point);

	silk_geometry_curve_test_count++;
	if (!result || !isfinite(point.x) || !isfinite(point.y) || !isfinite(point.z) ||
		fabsf(point.x - expected_x) > tolerance || fabsf(point.y - expected_y) > tolerance ||
		fabsf(point.z - expected_z) > tolerance)
	{
		fprintf(stderr,
				"FAIL %s: expected (%.9g, %.9g, %.9g), got (%.9g, %.9g, %.9g), tolerance %.3g\n",
				name,
				expected_x,
				expected_y,
				expected_z,
				point.x,
				point.y,
				point.z,
				tolerance);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_half_pelvis_rejected(
	const char *name,
	float height,
	int side,
	float sine,
	float cosine)
{
	SilkGeometryPoint point = {123.0f, 123.0f, 123.0f};
	const int result = silk_geometry_calculate_half_pelvis(height, side, sine, cosine, &point);

	silk_geometry_curve_test_count++;
	if (result != 0 || point.x != 0.0f || point.y != 0.0f || point.z != 0.0f)
	{
		fprintf(stderr, "FAIL %s: invalid half-pelvis input was not rejected cleanly\n", name);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_half_pelvis_samples(void)
{
	const float sqrt_half = 0.70710678118654752440f;
	const float sqrt_three_quarters = 0.86602540378443864676f;
	const float tolerance = 3e-5f;

	silk_test_geometry_half_pelvis_value(
		"left anterior oblique", 3.38f, -1, -sqrt_half, sqrt_half,
		-.746899155f, 3.38f, .147141602f, tolerance);
	silk_test_geometry_half_pelvis_value(
		"right anterior oblique", 3.38f, 1, sqrt_half, sqrt_half,
		.746899155f, 3.38f, .147141602f, tolerance);
	silk_test_geometry_half_pelvis_value(
		"left posterior oblique", 3.38f, -1, -sqrt_half, -sqrt_half,
		-.746899155f, 3.38f, -.431104455f, tolerance);
	silk_test_geometry_half_pelvis_value(
		"right posterior oblique", 3.38f, 1, sqrt_half, -sqrt_half,
		.746899155f, 3.38f, -.431104455f, tolerance);
	silk_test_geometry_half_pelvis_value(
		"left positive angular boundary", 3.38f, -1, sqrt_half, sqrt_half,
		0.0f, 3.38f, .418626173f, tolerance);
	silk_test_geometry_half_pelvis_value(
		"right positive angular boundary", 3.38f, 1, -sqrt_half, sqrt_half,
		0.0f, 3.38f, .418626173f, tolerance);
	silk_test_geometry_half_pelvis_value(
		"left negative angular boundary", 3.38f, -1, sqrt_half, -sqrt_half,
		0.0f, 3.38f, -.484783981f, tolerance);
	silk_test_geometry_half_pelvis_value(
		"right negative angular boundary", 3.38f, 1, -sqrt_half, -sqrt_half,
		0.0f, 3.38f, -.484783981f, tolerance);
	silk_test_geometry_half_pelvis_value(
		"left positive closure arc", 3.38f, -1, sqrt_three_quarters, .5f,
		0.0f, 3.38f, .286324819f, tolerance);
	silk_test_geometry_half_pelvis_value(
		"right positive closure arc", 3.38f, 1, -sqrt_three_quarters, .5f,
		0.0f, 3.38f, .286324819f, tolerance);
	silk_test_geometry_half_pelvis_value(
		"left negative closure arc", 3.38f, -1, sqrt_three_quarters, -.5f,
		0.0f, 3.38f, -.352482627f, tolerance);
	silk_test_geometry_half_pelvis_value(
		"right negative closure arc", 3.38f, 1, -sqrt_three_quarters, -.5f,
		0.0f, 3.38f, -.352482627f, tolerance);
	silk_test_geometry_half_pelvis_value(
		"left sagittal closure midpoint", 3.38f, -1, 1.0f, 0.0f,
		0.0f, 3.38f, -.033078904f, tolerance);
	silk_test_geometry_half_pelvis_value(
		"right sagittal closure midpoint", 3.38f, 1, -1.0f, 0.0f,
		0.0f, 3.38f, -.033078904f, tolerance);
	silk_test_geometry_half_pelvis_value(
		"lower torso endpoint clamp", 2.0f, 1, -sqrt_three_quarters, .5f,
		0.0f, 2.0f, .283202401f, tolerance);
	silk_test_geometry_half_pelvis_value(
		"upper torso endpoint clamp", 4.5f, -1, sqrt_three_quarters, -.5f,
		0.0f, 4.5f, -.191148539f, tolerance);
}

static void silk_test_geometry_half_pelvis_invalid_inputs(void)
{
	silk_test_geometry_half_pelvis_rejected("invalid half-pelvis side", 3.38f, 0, 0.0f, 1.0f);
	silk_test_geometry_half_pelvis_rejected("non-finite half-pelvis height", NAN, 1, 0.0f, 1.0f);
	silk_test_geometry_half_pelvis_rejected("non-finite half-pelvis sine", 3.38f, 1, NAN, 1.0f);
	silk_test_geometry_half_pelvis_rejected("non-finite half-pelvis cosine", 3.38f, 1, 0.0f, INFINITY);
	silk_test_geometry_half_pelvis_rejected("half-pelvis sine outside unit range", 3.38f, 1, 1.001f, 0.0f);
	silk_test_geometry_half_pelvis_rejected("half-pelvis cosine outside unit range", 3.38f, 1, 0.0f, -1.001f);

	silk_geometry_curve_test_count++;
	if (silk_geometry_calculate_half_pelvis(3.38f, 1, 0.0f, 1.0f, NULL) != 0)
	{
		fprintf(stderr, "FAIL null half-pelvis output\n");
		silk_geometry_curve_test_failure_count++;
	}
}



static void silk_test_geometry_cut_height_value(
	const char *name,
	float theta,
	float expected,
	float tolerance)
{
	float height = 123.0f;
	const int result = silk_geometry_calculate_cut_height(theta, &height);

	silk_geometry_curve_test_count++;
	if (!result || !isfinite(height) || fabsf(height - expected) > tolerance)
	{
		fprintf(stderr,
				"FAIL %s: expected %.9g, got %.9g, tolerance %.3g\n",
				name, expected, height, tolerance);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_cut_height_rejected(const char *name, float theta)
{
	float height = 123.0f;
	const int result = silk_geometry_calculate_cut_height(theta, &height);

	silk_geometry_curve_test_count++;
	if (result != 0 || height != 0.0f)
	{
		fprintf(stderr, "FAIL %s: invalid cut-height input was not rejected cleanly\n", name);
		silk_geometry_curve_test_failure_count++;
	}
}


static void silk_test_geometry_saddle_floor_value(const char *name, float fraction, float expected, float tolerance)
{
	float height = 123.0f;
	const int result = silk_geometry_calculate_saddle_floor(fraction, &height);
	silk_geometry_curve_test_count++;
	if (!result || !isfinite(height) || fabsf(height - expected) > tolerance)
	{
		fprintf(stderr, "FAIL %s: expected %.9g, got %.9g, tolerance %.3g\n", name, expected, height, tolerance);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_course_offset_value(const char *name, float theta, float expected, float tolerance)
{
	float offset = 123.0f;
	const int result = silk_geometry_calculate_course_offset(theta, &offset);
	silk_geometry_curve_test_count++;
	if (!result || !isfinite(offset) || fabsf(offset - expected) > tolerance)
	{
		fprintf(stderr, "FAIL %s: expected %.9g, got %.9g, tolerance %.3g\n", name, expected, offset, tolerance);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_course_height_value(
	const char *name, float height, float offset, float expected, float tolerance)
{
	float course_height = 123.0f;
	const int result = silk_geometry_calculate_course_height(height, offset, &course_height);
	silk_geometry_curve_test_count++;
	if (!result || !isfinite(course_height) || fabsf(course_height - expected) > tolerance)
	{
		fprintf(stderr, "FAIL %s: expected %.9g, got %.9g, tolerance %.3g\n",
				name, expected, course_height, tolerance);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_course_at_height_value(
	const char *name, float y, float offset, float expected, float tolerance)
{
	float course = 123.0f;
	const int result = silk_geometry_calculate_course_at_height(y, offset, &course);
	silk_geometry_curve_test_count++;
	if (!result || !isfinite(course) || fabsf(course - expected) > tolerance)
	{
		fprintf(stderr, "FAIL %s: expected %.9g, got %.9g, tolerance %.3g\n",
				name, expected, course, tolerance);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_course_mapping_expect_rejected(
	const char *name, int result, float output)
{
	silk_geometry_curve_test_count++;
	if (result != 0 || output != 0.0f)
	{
		fprintf(stderr, "FAIL %s: invalid input was not rejected with a cleared output\n", name);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_course_mapping_samples(void)
{
	const float tolerance = 1.5e-5f;
	const float course_tolerance = 3.0e-6f;

	silk_test_geometry_saddle_floor_value("saddle floor start", 0.0f, 3.211f, tolerance);
	silk_test_geometry_saddle_floor_value("saddle floor quarter", 0.25f, 3.159504006f, tolerance);
	silk_test_geometry_saddle_floor_value("saddle floor midpoint", 0.5f, 3.154f, tolerance);
	silk_test_geometry_saddle_floor_value("saddle floor three-quarter", 0.75f, 3.161349774f, tolerance);
	silk_test_geometry_saddle_floor_value("saddle floor end", 1.0f, 3.211f, tolerance);

	silk_test_geometry_course_offset_value("course offset before fade", 2.05619449f, 0.0f, tolerance);
	silk_test_geometry_course_offset_value("course offset half fade", 2.20619449f, 0.0095f, tolerance);
	silk_test_geometry_course_offset_value("course offset full fade", 2.35619449f, 0.019f, tolerance);
	silk_test_geometry_course_offset_value("course offset negative half fade", -2.20619449f, 0.0095f, tolerance);
	silk_test_geometry_course_offset_value("course offset negative full fade", -2.35619449f, 0.019f, tolerance);
	silk_test_geometry_course_offset_value("course offset front", 3.14159265f, -0.038f, tolerance);
	silk_test_geometry_course_offset_value("course offset zero", 0.0f, 0.0f, tolerance);

	silk_test_geometry_course_height_value("course height centre", 3.192f, 0.1f, 3.292f, course_tolerance);
	silk_test_geometry_course_height_value("course height lower half fade", 3.097f, 0.1f, 3.147f, course_tolerance);
	silk_test_geometry_course_height_value("course height upper half fade", 3.287f, 0.1f, 3.337f, course_tolerance);
	silk_test_geometry_course_height_value("course height lower boundary", 3.002f, 0.1f, 3.002f, course_tolerance);
	silk_test_geometry_course_height_value("course height upper boundary", 3.382f, 0.1f, 3.382f, course_tolerance);

	silk_test_geometry_course_at_height_value("course at saddle centre", 3.192f, 0.1f, 0.794403343f, course_tolerance);
	silk_test_geometry_course_at_height_value("course at lower half fade", 3.097f, 0.1f, 0.781458080f, course_tolerance);
	silk_test_geometry_course_at_height_value("course at upper half fade", 3.287f, 0.1f, 0.813059162f, course_tolerance);
	silk_test_geometry_course_at_height_value("course at lower boundary", 3.002f, 0.1f, 0.765816327f, course_tolerance);
	silk_test_geometry_course_at_height_value("course at negative offset", 3.0f, -0.08f, 0.765306122f, course_tolerance);
	silk_test_geometry_course_at_height_value("course at zero offset", 3.1f, 0.0f, 0.790816327f, course_tolerance);
	silk_test_geometry_course_at_height_value("course at corrected height", 3.3f, 0.12f, 0.811527983f, course_tolerance);
}

static void silk_test_geometry_course_mapping_invalid_inputs(void)
{
	float output = 123.0f;
	int result;

	result = silk_geometry_calculate_saddle_floor(NAN, &output);
	silk_test_geometry_course_mapping_expect_rejected("saddle floor NaN", result, output);
	output = 123.0f;
	result = silk_geometry_calculate_saddle_floor(INFINITY, &output);
	silk_test_geometry_course_mapping_expect_rejected("saddle floor infinity", result, output);
	output = 123.0f;
	result = silk_geometry_calculate_saddle_floor(-0.001f, &output);
	silk_test_geometry_course_mapping_expect_rejected("saddle floor below interval", result, output);
	output = 123.0f;
	result = silk_geometry_calculate_saddle_floor(1.001f, &output);
	silk_test_geometry_course_mapping_expect_rejected("saddle floor above interval", result, output);
	silk_geometry_curve_test_count++;
	if (silk_geometry_calculate_saddle_floor(0.5f, NULL) != 0)
	{
		fprintf(stderr, "FAIL null saddle-floor output\n");
		silk_geometry_curve_test_failure_count++;
	}

	output = 123.0f;
	result = silk_geometry_calculate_course_offset(NAN, &output);
	silk_test_geometry_course_mapping_expect_rejected("course offset NaN", result, output);
	output = 123.0f;
	result = silk_geometry_calculate_course_offset(INFINITY, &output);
	silk_test_geometry_course_mapping_expect_rejected("course offset infinity", result, output);
	silk_geometry_curve_test_count++;
	if (silk_geometry_calculate_course_offset(0.0f, NULL) != 0)
	{
		fprintf(stderr, "FAIL null course-offset output\n");
		silk_geometry_curve_test_failure_count++;
	}

	output = 123.0f;
	result = silk_geometry_calculate_course_height(NAN, 0.1f, &output);
	silk_test_geometry_course_mapping_expect_rejected("course height NaN", result, output);
	output = 123.0f;
	result = silk_geometry_calculate_course_height(3.192f, INFINITY, &output);
	silk_test_geometry_course_mapping_expect_rejected("course height infinite offset", result, output);
	silk_geometry_curve_test_count++;
	if (silk_geometry_calculate_course_height(3.192f, 0.1f, NULL) != 0)
	{
		fprintf(stderr, "FAIL null course-height output\n");
		silk_geometry_curve_test_failure_count++;
	}

	output = 123.0f;
	result = silk_geometry_calculate_course_at_height(NAN, 0.1f, &output);
	silk_test_geometry_course_mapping_expect_rejected("course-at-height NaN", result, output);
	output = 123.0f;
	result = silk_geometry_calculate_course_at_height(3.192f, INFINITY, &output);
	silk_test_geometry_course_mapping_expect_rejected("course-at-height infinite offset", result, output);
	silk_geometry_curve_test_count++;
	if (silk_geometry_calculate_course_at_height(3.192f, 0.1f, NULL) != 0)
	{
		fprintf(stderr, "FAIL null course-at-height output\n");
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_cut_height_samples(void)
{
	static const float landmarks[][2] = {
		{-180.0f, 3.154f}, {-163.0f, 3.158f}, {-151.0f, 3.168f}, {-142.0f, 3.186f},
		{-135.0f, 3.211f}, {-132.5f, 3.244f}, {-132.36f, 3.32f}, {-131.75f, 3.428f},
		{-131.3f, 3.485f}, {-130.25f, 3.532f}, {-128.7f, 3.57f}, {-125.3f, 3.64f},
		{-120.5f, 3.70f}, {-114.5f, 3.75f}, {-103.8f, 3.80f}, {-90.0f, 3.84f},
		{-76.6f, 3.86f}, {-48.0f, 3.881f}, {-22.0f, 3.887f}, {0.0f, 3.879f},
		{24.0f, 3.862f}, {42.5f, 3.838f}, {53.6f, 3.80f}, {70.1f, 3.75f},
		{83.0f, 3.70f}, {93.8f, 3.64f}, {105.3f, 3.55f}, {115.0f, 3.44f},
		{120.2f, 3.345f}, {123.9f, 3.29f}, {128.0f, 3.245f}, {135.0f, 3.211f},
		{143.0f, 3.178f}, {154.0f, 3.162f}, {168.0f, 3.155f}, {180.0f, 3.154f}
	};
	static const float interpolation[][2] = {
		{0.7853981853f, 3.831559784f},
		{-0.7853981853f, 3.882038859f},
		{1.570796371f, 3.663433950f},
		{-1.570796371f, 3.839999995f},
		{2.356194496f, 3.210999998f},
		{-2.356194496f, 3.210999998f},
		{-2.310117722f, 3.320001307f},
		{-2.312561274f, 3.243999970f},
		{-2.273291349f, 3.532000002f},
		{1.448623300f, 3.699999995f},
		{1.637118816f, 3.640000008f},
		{2.097885847f, 3.344999920f},
		{2.162462950f, 3.289999995f},
		{1.223475814f, 3.749999998f},
		{0.9808750153f, 3.791890926f},
		{-2.452187538f, 3.189793227f},
		{-2.656391144f, 3.166594549f}
	};
	const float pi = 3.14159265358979323846f;
	const float radians_per_degree = pi / 180.0f;
	const float tolerance = 1.5e-5f;
	size_t index;

	for (index = 0u; index < sizeof(landmarks) / sizeof(landmarks[0]); index++)
	{
		const float theta = landmarks[index][0] * radians_per_degree;
		silk_test_geometry_cut_height_value(
			"cut-height landmark", theta, landmarks[index][1], tolerance);
	}

	for (index = 0u; index < sizeof(interpolation) / sizeof(interpolation[0]); index++)
	{
		silk_test_geometry_cut_height_value(
			"cut-height Hermite interpolation",
			interpolation[index][0],
			interpolation[index][1],
			tolerance);
	}

	silk_test_geometry_cut_height_value("periodic 2pi", 6.283185482f, 3.879f, tolerance);
	silk_test_geometry_cut_height_value("periodic 2pi plus pi/2", 7.853981495f, 3.66343395f, tolerance);
	silk_test_geometry_cut_height_value("periodic negative 3pi/2", -4.712388992f, 3.66343395f, tolerance);
	silk_test_geometry_cut_height_value("periodic 5pi", 15.70796299f, 3.154f, tolerance);
	silk_test_geometry_cut_height_value("periodic .1 plus 4pi", 12.66637039f, 3.875934087f, tolerance);

	silk_test_geometry_cut_height_value("positive seam before pi", 3.131592751f, 3.154002967f, tolerance);
	silk_test_geometry_cut_height_value("negative seam after minus pi", -3.131592751f, 3.154006249f, tolerance);
	silk_test_geometry_cut_height_value("positive seam after pi", 3.151592731f, 3.154006250f, tolerance);
	silk_test_geometry_cut_height_value("negative seam before minus pi", -3.151592731f, 3.154002967f, tolerance);
}

static void silk_test_geometry_cut_height_invalid_inputs(void)
{
	silk_test_geometry_cut_height_rejected("non-finite cut-height angle", NAN);
	silk_test_geometry_cut_height_rejected("positive infinite cut-height angle", INFINITY);
	silk_test_geometry_cut_height_rejected("negative infinite cut-height angle", -INFINITY);

	silk_geometry_curve_test_count++;
	if (silk_geometry_calculate_cut_height(0.0f, NULL) != 0)
	{
		fprintf(stderr, "FAIL null cut-height output\n");
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_thigh_surface_full_value(
	const char *name,
	float u,
	float height,
	int side,
	float expected_x,
	float expected_y,
	float expected_z,
	float tolerance)
{
	SilkGeometryPoint point = {123.0f, 123.0f, 123.0f};
	const int result = silk_geometry_calculate_thigh_surface(u, height, side, &point);

	silk_geometry_curve_test_count++;
	if (!result || !isfinite(point.x) || !isfinite(point.y) || !isfinite(point.z) ||
		fabsf(point.x - expected_x) > tolerance || fabsf(point.y - expected_y) > tolerance ||
		fabsf(point.z - expected_z) > tolerance)
	{
		fprintf(stderr,
				"FAIL %s: expected (%.9g, %.9g, %.9g), got (%.9g, %.9g, %.9g), tolerance %.3g\n",
				name,
				expected_x,
				expected_y,
				expected_z,
				point.x,
				point.y,
				point.z,
				tolerance);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_thigh_surface_full_rejected(
	const char *name,
	float u,
	float height,
	int side)
{
	SilkGeometryPoint point = {123.0f, 123.0f, 123.0f};
	const int result = silk_geometry_calculate_thigh_surface(u, height, side, &point);

	silk_geometry_curve_test_count++;
	if (result != 0 || point.x != 0.0f || point.y != 0.0f || point.z != 0.0f)
	{
		fprintf(stderr, "FAIL %s: invalid full thigh surface input was not rejected cleanly\n", name);
		silk_geometry_curve_test_failure_count++;
	}
}

static void silk_test_geometry_thigh_surface_full_samples(void)
{
	const float tolerance = 8e-5f;

	silk_test_geometry_thigh_surface_full_value(
		"left pre-adductor boundary", .5f, 2.48f, -1,
		-.406543143f, 2.498000000f, .317938307f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"right pre-adductor boundary", .5f, 2.48f, 1,
		.408396162f, 2.480000000f, .418879411f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"left medial adductor", .75f, 2.60f, -1,
		-.062283397f, 2.618000000f, -.045602922f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"right medial adductor", .25f, 2.60f, 1,
		.062829944f, 2.600000000f, .051727897f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"left medial upper blend boundary", .75f, 2.86f, -1,
		-.045198267f, 2.875532293f, -.030428598f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"right posterior upper blend boundary", .25f, 2.86f, 1,
		.045198267f, 2.860000000f, .007279460f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"left anterior pelvic blend", .5f, 2.95f, -1,
		-.425450986f, 2.960562693f, .403004828f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"right posterior pelvic blend", 0.0f, 3.00f, 1,
		.427145347f, 3.000000000f, -.457736827f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"left medial saddle transition", .75f, 3.10f, -1,
		-.048874591f, 3.102035519f, -.029374339f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"right medial saddle and groin", .25f, 3.20f, 1,
		.053317541f, 3.200000000f, -.031024625f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"left anterior oblique upper volume", .625f, 3.30f, -1,
		-.051675784f, 3.300000000f, .297330242f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"right posterior oblique upper volume", .875f, 3.40f, 1,
		.740462225f, 3.400000000f, -.430149800f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"left inner welded height", .75f, 3.444f, -1,
		0.0f, 3.444000000f, -.033930729f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"right inner above welded height", .25f, 3.50f, 1,
		0.0f, 3.500000000f, -.036536077f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"left front underturn", .70f, 3.255f, -1,
		-.042092658f, 3.255000000f, .095991755f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"right front underturn", .30f, 3.255f, 1,
		.042092658f, 3.255000000f, .095991840f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"left anterior apron and inguinal fairing", .70f, 3.64f, -1,
		0.0f, 3.640000000f, .184425050f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"right anterior apron and upper fade", .30f, 3.80f, 1,
		0.0f, 3.800000000f, .199859018f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"left posterior seat underturn", 0.0f, 3.25f, -1,
		-.433204903f, 3.250000000f, -.585617050f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"right outer hip before torso top", .125f, 3.90f, 1,
		0.0f, 3.900000000f, -.454534615f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"left anterior torso-height endpoint", .5f, 3.92f, -1,
		-.350000000f, 3.920000000f, .379737443f, tolerance);
	silk_test_geometry_thigh_surface_full_value(
		"right posterior torso-height endpoint", 0.0f, 3.92f, 1,
		.350000000f, 3.920000000f, -.402407722f, tolerance);
}

static void silk_test_geometry_thigh_surface_full_invalid_inputs(void)
{
	silk_test_geometry_thigh_surface_full_rejected("full thigh non-finite u", NAN, 3.0f, 1);
	silk_test_geometry_thigh_surface_full_rejected("full thigh u below range", -.01f, 3.0f, 1);
	silk_test_geometry_thigh_surface_full_rejected("full thigh u above range", 1.01f, 3.0f, -1);
	silk_test_geometry_thigh_surface_full_rejected("full thigh non-finite height", .5f, NAN, 1);
	silk_test_geometry_thigh_surface_full_rejected("full thigh infinite height", .5f, INFINITY, -1);
	silk_test_geometry_thigh_surface_full_rejected("full thigh height below range", .5f, -.01f, 1);
	silk_test_geometry_thigh_surface_full_rejected("full thigh height above torso", .5f, 3.9201f, -1);
	silk_test_geometry_thigh_surface_full_rejected("full thigh invalid side", .5f, 3.0f, 0);

	silk_geometry_curve_test_count++;
	if (silk_geometry_calculate_thigh_surface(.5f, 3.0f, 1, NULL) != 0)
	{
		fprintf(stderr, "FAIL null full thigh surface output\n");
		silk_geometry_curve_test_failure_count++;
	}
}

int main(void)
{
	silk_geometry_curve_test_profile_samples();
	silk_geometry_curve_test_limiter();
	silk_geometry_curve_test_invalid_inputs();
	silk_geometry_curve_test_invalid_profile_request();
	silk_test_geometry_leg_cross_section_samples();
	silk_test_geometry_leg_cross_section_invalid_inputs();
	silk_test_geometry_thigh_surface_base_samples();
	silk_test_geometry_thigh_surface_base_invalid_inputs();
	silk_test_geometry_pelvic_surface_samples();
	silk_test_geometry_pelvic_surface_invalid_inputs();
	silk_test_geometry_half_pelvis_samples();
	silk_test_geometry_half_pelvis_invalid_inputs();
	silk_test_geometry_cut_height_samples();
	silk_test_geometry_course_mapping_samples();
	silk_test_geometry_course_mapping_invalid_inputs();
	silk_test_geometry_cut_height_invalid_inputs();
	silk_test_geometry_thigh_surface_full_samples();
	silk_test_geometry_thigh_surface_full_invalid_inputs();

	if (silk_geometry_curve_test_failure_count != 0u)
	{
		fprintf(stderr,
				"Geometry curve tests failed: %u/%u checks failed.\n",
				silk_geometry_curve_test_failure_count,
				silk_geometry_curve_test_count);
		return 1;
	}

	printf("Geometry curve tests passed: %u checks.\n", silk_geometry_curve_test_count);
	return 0;
}
