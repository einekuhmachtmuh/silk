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

int main(void)
{
	silk_geometry_curve_test_profile_samples();
	silk_geometry_curve_test_limiter();
	silk_geometry_curve_test_invalid_inputs();
	silk_geometry_curve_test_invalid_profile_request();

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
