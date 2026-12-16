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

int main(void)
{
	silk_geometry_curve_test_profile_samples();
	silk_geometry_curve_test_limiter();
	silk_geometry_curve_test_invalid_inputs();
	silk_geometry_curve_test_invalid_profile_request();
	silk_test_geometry_leg_cross_section_samples();
	silk_test_geometry_leg_cross_section_invalid_inputs();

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
