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

static const float silk_geometry_thigh_arch[][4] = {
	{2.48f, .082f, .177f, .175f},
	{2.70f, .057f, .153f, .146f},
	{2.87f, .045f, .137f, .122f},
	{2.99f, .044f, .124f, .096f},
	{3.09f, .048f, .111f, .068f},
	{3.145f, .054f, .103f, .049f},
	{3.185f, .055f, .091f, .037f},
	{3.23f, .045f, .078f, .033f},
	{3.27f, .031f, .066f, .027f},
	{3.32f, .016f, .049f, .020f},
	{3.37f, .005f, .029f, .013f},
	{3.42f, 0.0f, 0.0f, 0.0f}
};

#define SILK_GEOMETRY_ARCH_ROW_COUNT (sizeof(silk_geometry_thigh_arch) / sizeof(silk_geometry_thigh_arch[0]))
#define SILK_GEOMETRY_ARCH_ROW_STRIDE (sizeof(silk_geometry_thigh_arch[0]) / sizeof(silk_geometry_thigh_arch[0][0]))
#define SILK_GEOMETRY_SQRT_HALF 0.70710678118654752440f
#define SILK_GEOMETRY_PI 3.14159265358979323846f
#define SILK_GEOMETRY_PI_DOUBLE 3.14159265358979323846264338327950288
#define SILK_GEOMETRY_THIGH_BASE_MAX_HEIGHT 2.48f
#define SILK_GEOMETRY_TORSO_HEIGHT 3.92f
#define SILK_GEOMETRY_TORSO_HEIGHT_DOUBLE 3.92
#define SILK_GEOMETRY_LEG_GRID_ROWS 140.0
#define SILK_GEOMETRY_LEG_SADDLE_START_ROW 114.0
#define SILK_GEOMETRY_SADDLE_COURSE \
	(SILK_GEOMETRY_LEG_SADDLE_START_ROW * SILK_GEOMETRY_TORSO_HEIGHT_DOUBLE / SILK_GEOMETRY_LEG_GRID_ROWS)
#define SILK_GEOMETRY_SADDLE_ANGLE_RADIANS (0.75 * SILK_GEOMETRY_PI_DOUBLE)
#define SILK_GEOMETRY_COURSE_OFFSET_ANGLE_WIDTH 0.30
#define SILK_GEOMETRY_COURSE_HEIGHT_FADE_WIDTH 0.19
#define SILK_GEOMETRY_MERGED_PELVIS_HEIGHT 3.68f
#define SILK_GEOMETRY_WELDED_HEIGHT 3.444f

static const float silk_geometry_torso_sections[][4] = {
	{2.86f, .852f, .409f, -.450f},
	{2.98f, .867f, .411f, -.507f},
	{3.12f, .878f, .411f, -.567f},
	{3.26f, .876f, .410f, -.612f},
	{3.39f, .861f, .407f, -.633f},
	{3.51f, .839f, .407f, -.632f},
	{3.65f, .798f, .413f, -.597f},
	{3.80f, .745f, .427f, -.545f},
	{3.92f, .700f, .436f, -.456f},
	{4.01f, .652f, .432f, -.365f},
	{4.115f, .602f, .417f, -.308f},
	{4.187f, .566f, .405f, -.291f},
	{4.32f, .521f, .389f, -.286f},
	{4.395f, .515f, .385f, -.290f}
};

#define SILK_GEOMETRY_TORSO_ROW_COUNT (sizeof(silk_geometry_torso_sections) / sizeof(silk_geometry_torso_sections[0]))
#define SILK_GEOMETRY_TORSO_ROW_STRIDE (sizeof(silk_geometry_torso_sections[0]) / sizeof(silk_geometry_torso_sections[0][0]))

static const float silk_geometry_leg_opening[][2] = {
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

#define SILK_GEOMETRY_LEG_OPENING_ROW_COUNT \
	(sizeof(silk_geometry_leg_opening) / sizeof(silk_geometry_leg_opening[0]))


static float silk_geometry_curve_tangent(
	const float *rows,
	size_t row_stride,
	size_t row_count,
	size_t row_index,
	size_t column_index,
	int zero_endpoint_tangents)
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

		if (zero_endpoint_tangents)
		{
			return 0.0f;
		}

		return (next_row[column_index] - row[column_index]) / (next_row[0] - row[0]);
	}

	if (row_index + 1u == row_count)
	{
		const float *previous_row = row - row_stride;

		if (zero_endpoint_tangents)
		{
			return 0.0f;
		}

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

static int silk_geometry_sample_static_curve_with_endpoint_tangents(
	const float *rows,
	size_t row_count,
	size_t row_stride,
	size_t column_index,
	float x,
	int zero_endpoint_tangents,
	float *sample)
{
	size_t low;
	size_t high;
	size_t interval_index;
	const float *first_row;
	const float *last_row;
	const float *row0;
	const float *row1;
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
		row_count > SIZE_MAX / row_stride || column_index == 0u || column_index >= row_stride ||
		(zero_endpoint_tangents != 0 && zero_endpoint_tangents != 1) || !isfinite(x))
	{
		return 0;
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

	low = 1u;
	high = row_count - 1u;
	while (low < high)
	{
		const size_t middle = low + (high - low) / 2u;
		const float middle_height = rows[middle * row_stride];

		if (x <= middle_height)
		{
			high = middle;
		}
		else
		{
			low = middle + 1u;
		}
	}

	interval_index = low - 1u;
	row0 = rows + interval_index * row_stride;
	row1 = row0 + row_stride;
	h = row1[0] - row0[0];
	if (!(h > 0.0f) || !isfinite(h))
	{
		return 0;
	}

	t = (x - row0[0]) / h;
	t = fmaxf(0.0f, fminf(1.0f, t));
	q = t * t;
	slope0 = silk_geometry_curve_tangent(
		rows, row_stride, row_count, interval_index, column_index, zero_endpoint_tangents);
	slope1 = silk_geometry_curve_tangent(
		rows, row_stride, row_count, interval_index + 1u, column_index, zero_endpoint_tangents);
	result = (2.0f * q * t - 3.0f * q + 1.0f) * row0[column_index] +
			 (q * t - 2.0f * q + t) * h * slope0 +
			 (-2.0f * q * t + 3.0f * q) * row1[column_index] +
			 (q * t - q) * h * slope1;

	if (!isfinite(result))
	{
		return 0;
	}

	*sample = result;
	return 1;
}


static int silk_geometry_sample_static_curve(
	const float *rows,
	size_t row_count,
	size_t row_stride,
	size_t column_index,
	float x,
	float *sample)
{
	return silk_geometry_sample_static_curve_with_endpoint_tangents(
		rows, row_count, row_stride, column_index, x, 0, sample);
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
	const float *previous_row = NULL;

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

	for (row_index = 0u; row_index < row_count; row_index++)
	{
		const float *row = rows + row_index * row_stride;

		if (!isfinite(row[0]) || !isfinite(row[column_index]) ||
			(previous_row != NULL && row[0] <= previous_row[0]))
		{
			return 0;
		}
		previous_row = row;
	}

	return silk_geometry_sample_static_curve(rows, row_count, row_stride, column_index, x, sample);
}
int silk_geometry_sample_profile(float height, SilkGeometryProfileColumn column, float *sample)
{
	if (sample == NULL)
	{
		return 0;
	}
	*sample = 0.0f;
	if (!isfinite(height) || column < SILK_GEOMETRY_PROFILE_HALF_WIDTH || column > SILK_GEOMETRY_PROFILE_BACK)
	{
		return 0;
	}

	return silk_geometry_sample_static_curve(
		&silk_geometry_profile[0][0],
		SILK_GEOMETRY_PROFILE_ROW_COUNT,
		SILK_GEOMETRY_PROFILE_ROW_STRIDE,
		(size_t)column,
		height,
		sample);
}


int silk_geometry_calculate_cut_height(float theta, float *height)
{
	double angle_radians;
	float angle_degrees;
	float result;

	if (height == NULL)
	{
		return 0;
	}
	*height = 0.0f;

	if (!isfinite(theta))
	{
		return 0;
	}

	angle_radians = atan2(sin((double)theta), cos((double)theta));
	angle_degrees = (float)(angle_radians * (180.0 / SILK_GEOMETRY_PI_DOUBLE));
	if (!isfinite(angle_degrees) ||
		!silk_geometry_sample_static_curve_with_endpoint_tangents(
			&silk_geometry_leg_opening[0][0],
			SILK_GEOMETRY_LEG_OPENING_ROW_COUNT,
			2u,
			1u,
			angle_degrees,
			1,
			&result))
	{
		return 0;
	}

	*height = result;
	return 1;
}


static double silk_geometry_smoothstep_double(double low, double high, double value)
{
	const double t = fmax(0.0, fmin(1.0, (value - low) / (high - low)));
	return t * t * (3.0 - 2.0 * t);
}

static double silk_geometry_course_height_value(double height, double offset)
{
	return height + offset *
		(1.0 - silk_geometry_smoothstep_double(
			0.0, SILK_GEOMETRY_COURSE_HEIGHT_FADE_WIDTH,
			fabs(height - SILK_GEOMETRY_SADDLE_COURSE)));
}

int silk_geometry_calculate_saddle_floor(float fraction, float *height)
{
	double theta;
	float result;

	if (height == NULL)
	{
		return 0;
	}
	*height = 0.0f;

	if (!isfinite(fraction) || fraction < 0.0f || fraction > 1.0f)
	{
		return 0;
	}

	theta = SILK_GEOMETRY_SADDLE_ANGLE_RADIANS +
		(2.0 * SILK_GEOMETRY_PI_DOUBLE -
			2.0 * SILK_GEOMETRY_SADDLE_ANGLE_RADIANS) * (double)fraction;
	if (!isfinite(theta) || !silk_geometry_calculate_cut_height((float)theta, &result))
	{
		return 0;
	}

	*height = result;
	return 1;
}

int silk_geometry_calculate_course_offset(float theta, float *offset)
{
	double angle;
	double endpoint;
	double sample_angle;
	double result;
	float cut_height;
	float sample_angle_float;

	if (offset == NULL)
	{
		return 0;
	}
	*offset = 0.0f;

	if (!isfinite(theta))
	{
		return 0;
	}

	angle = fabs((double)theta);
	endpoint = theta < 0.0f ?
		-SILK_GEOMETRY_SADDLE_ANGLE_RADIANS :
		(theta > 0.0f ? SILK_GEOMETRY_SADDLE_ANGLE_RADIANS : 0.0);
	sample_angle = angle < SILK_GEOMETRY_SADDLE_ANGLE_RADIANS ?
		endpoint : (double)theta;
	sample_angle_float = (float)sample_angle;
	if (!isfinite(sample_angle_float) ||
		!silk_geometry_calculate_cut_height(sample_angle_float, &cut_height))
	{
		return 0;
	}

	result = silk_geometry_smoothstep_double(
		SILK_GEOMETRY_SADDLE_ANGLE_RADIANS - SILK_GEOMETRY_COURSE_OFFSET_ANGLE_WIDTH,
		SILK_GEOMETRY_SADDLE_ANGLE_RADIANS,
		angle) * ((double)cut_height - SILK_GEOMETRY_SADDLE_COURSE);
	{
		const float converted_result = (float)result;
		if (!isfinite(result) || !isfinite(converted_result))
		{
			return 0;
		}
		*offset = converted_result;
	}
	return 1;
}

int silk_geometry_calculate_course_height(float height, float offset, float *course_height)
{
	double result;
	float converted_result;

	if (course_height == NULL)
	{
		return 0;
	}
	*course_height = 0.0f;

	if (!isfinite(height) || !isfinite(offset))
	{
		return 0;
	}

	result = silk_geometry_course_height_value((double)height, (double)offset);
	if (!isfinite(result))
	{
		return 0;
	}

	converted_result = (float)result;
	if (!isfinite(converted_result))
	{
		return 0;
	}

	*course_height = converted_result;
	return 1;
}

int silk_geometry_calculate_course_at_height(float y, float offset, float *course)
{
	double height;
	double result;
	unsigned iteration;

	if (course == NULL)
	{
		return 0;
	}
	*course = 0.0f;

	if (!isfinite(y) || !isfinite(offset))
	{
		return 0;
	}

	height = (double)y;
	if (offset != 0.0f &&
		fabs((double)y - SILK_GEOMETRY_SADDLE_COURSE) <
			SILK_GEOMETRY_COURSE_HEIGHT_FADE_WIDTH)
	{
		for (iteration = 0u; iteration < 5u; iteration++)
		{
			height += (double)y -
				silk_geometry_course_height_value(height, (double)offset);
		}
	}

	result = height / SILK_GEOMETRY_TORSO_HEIGHT_DOUBLE;
	{
		const float converted_result = (float)result;
		if (!isfinite(result) || !isfinite(converted_result))
		{
			return 0;
		}
		*course = converted_result;
	}
	return 1;
}

static float silk_geometry_smoothstep(float low, float high, float value)
{
	const float t = fmaxf(0.0f, fminf(1.0f, (value - low) / (high - low)));
	return t * t * (3.0f - 2.0f * t);
}

static float silk_geometry_gaussian_weight(float value, float center, float width)
{
	const float offset = (value - center) / width;
	return expf(-offset * offset);
}

int silk_geometry_calculate_leg_center(float height, int side, SilkLegCenter *center)
{
	float front;
	float back;
	float bend;
	float support;
	float position_x;
	float position_z;

	if (center == NULL)
	{
		return 0;
	}
	center->x = 0.0f;
	center->z = 0.0f;

	if (!isfinite(height) || (side != -1 && side != 1) ||
		!silk_geometry_sample_profile(height, SILK_GEOMETRY_PROFILE_FRONT, &front) ||
		!silk_geometry_sample_profile(height, SILK_GEOMETRY_PROFILE_BACK, &back))
	{
		return 0;
	}

	bend = silk_geometry_gaussian_weight(height, 1.60f, .70f);
	support = .407f + .063f * (1.0f - silk_geometry_smoothstep(.32f, 1.64f, height)) -
			  .044f * silk_geometry_gaussian_weight(height, 1.63f, .56f) +
			  .022f * silk_geometry_smoothstep(2.10f, 3.23f, height);
	position_x = (float)side * support + (side < 0 ? .009f * bend : 0.0f);
	position_z = .5f * (front + back) +
				 (side < 0 ? -.085f + .010f * bend : .018f) *
					 (1.0f - silk_geometry_smoothstep(2.53f, 3.09f, height));

	if (!isfinite(position_x) || !isfinite(position_z))
	{
		return 0;
	}

	center->x = position_x;
	center->z = position_z;
	return 1;
}

int silk_geometry_calculate_half_depth(float height, float *half_depth)
{
	float front;
	float back;
	float result;

	if (half_depth == NULL)
	{
		return 0;
	}
	*half_depth = 0.0f;

	if (!isfinite(height) ||
		!silk_geometry_sample_profile(height, SILK_GEOMETRY_PROFILE_FRONT, &front) ||
		!silk_geometry_sample_profile(height, SILK_GEOMETRY_PROFILE_BACK, &back))
	{
		return 0;
	}

	result = .5f * (front - back);
	if (!isfinite(result))
	{
		return 0;
	}

	*half_depth = result;
	return 1;
}

int silk_geometry_calculate_stance_height(float height, int side, float *stance_height)
{
	float result;

	if (stance_height == NULL)
	{
		return 0;
	}
	*stance_height = 0.0f;

	if (!isfinite(height) || (side != -1 && side != 1))
	{
		return 0;
	}

	result = side < 0 ? .018f * (1.0f - silk_geometry_smoothstep(2.76f, 3.19f, height)) : 0.0f;
	if (!isfinite(result))
	{
		return 0;
	}

	*stance_height = result;
	return 1;
}

int silk_geometry_calculate_adductor_width(float height, float medial, float azimuth_cosine, float *width)
{
	float gap;
	float rail;
	float q;
	float excess;
	float result;

	if (width == NULL)
	{
		return 0;
	}
	*width = 0.0f;

	if (!isfinite(height) || !isfinite(medial) || !isfinite(azimuth_cosine) ||
		!silk_geometry_sample_static_curve(
			&silk_geometry_thigh_arch[0][0],
			SILK_GEOMETRY_ARCH_ROW_COUNT,
			SILK_GEOMETRY_ARCH_ROW_STRIDE,
			1u,
			height,
			&gap) ||
		!silk_geometry_sample_static_curve(
			&silk_geometry_thigh_arch[0][0],
			SILK_GEOMETRY_ARCH_ROW_COUNT,
			SILK_GEOMETRY_ARCH_ROW_STRIDE,
			azimuth_cosine >= 0.0f ? 2u : 3u,
			height,
			&rail))
	{
		return 0;
	}

	q = (1.0f - medial) / (1.0f - SILK_GEOMETRY_SQRT_HALF);
	excess = fmaxf(0.0f, q - 1.0f);
	result = gap + (rail - gap) * q + .075f * excess * excess;
	if (!isfinite(result))
	{
		return 0;
	}

	*width = result;
	return 1;
}

static int silk_geometry_calculate_thigh_surface_at_height(
	float u,
	float height,
	int side,
	float maximum_height,
	SilkGeometryPoint *point)
{
	SilkLegCenter center;
	float angle;
	float sine;
	float cosine;
	float medial;
	float half_width;
	float half_depth;
	float stance_height;
	float anterior;
	float posterior;
	float joint;
	float height_factor;
	float half_face;
	float cap_radius;
	float facet;
	float recess;
	float quadriceps;
	float tibial_ridge;
	float thigh_plane;
	float tendon;
	float calf_heads;
	float hamstrings;
	float popliteal;
	float calf;
	float condyle;
	float position_x;
	float position_y;
	float position_z;

	if (point == NULL)
	{
		return 0;
	}
	point->x = 0.0f;
	point->y = 0.0f;
	point->z = 0.0f;

	if (!isfinite(u) || !isfinite(height) || u < 0.0f || u > 1.0f ||
		height < 0.0f || height > maximum_height || (side != -1 && side != 1) ||
		!silk_geometry_sample_profile(height, SILK_GEOMETRY_PROFILE_HALF_WIDTH, &half_width) ||
		!silk_geometry_calculate_half_depth(height, &half_depth) ||
		!silk_geometry_calculate_leg_center(height, side, &center) ||
		!silk_geometry_calculate_stance_height(height, side, &stance_height))
	{
		return 0;
	}

	angle = (u - 0.5f) * 2.0f * SILK_GEOMETRY_PI;
	sine = sinf(angle);
	cosine = cosf(angle);
	medial = -sine * (float)side;
	anterior = fmaxf(0.0f, cosine);
	posterior = fmaxf(0.0f, -cosine);
	joint = side < 0 ? 1.59f : 1.63f;
	height_factor = (height - joint) / 0.147f;
	half_face = 0.32f + 0.18f * fmaxf(0.0f, fminf(1.0f, (height_factor + 1.0f) * 0.5f));
	cap_radius = hypotf((medial - 0.055f) / half_face, height_factor + 0.074f * medial);
	facet = 0.023f * expf(-powf(cap_radius, 2.65f));
	recess = 0.023f * silk_geometry_gaussian_weight(height, joint - 0.10f, 0.10f) *
				 silk_geometry_gaussian_weight(medial, -0.50f, 0.25f) +
			 0.015f * silk_geometry_gaussian_weight(height, joint - 0.05f, 0.12f) *
				 silk_geometry_gaussian_weight(medial, 0.56f, 0.22f) +
			 0.007f * silk_geometry_gaussian_weight(height, joint - 0.15f, 0.065f) *
				 silk_geometry_gaussian_weight(medial, 0.12f, 0.36f);
	quadriceps = 0.032f * silk_geometry_gaussian_weight(height, joint + 0.24f, 0.18f) *
				 silk_geometry_gaussian_weight(medial, 0.58f, 0.34f);
	tibial_ridge = 0.008f * silk_geometry_gaussian_weight(height, joint - 0.245f, 0.145f) *
				   silk_geometry_gaussian_weight(medial, 0.065f, 0.24f);
	thigh_plane = 0.014f * silk_geometry_gaussian_weight(height, 2.39f, 0.39f) *
				  silk_geometry_gaussian_weight(medial, -0.25f, 0.44f);
	tendon = 0.010f * silk_geometry_gaussian_weight(height, 1.44f, 0.17f) * sine * sine;
	calf_heads = 0.026f * silk_geometry_gaussian_weight(height, 0.97f, 0.24f) *
					 silk_geometry_gaussian_weight(medial, 0.44f, 0.27f) +
				 0.016f * silk_geometry_gaussian_weight(height, 1.05f, 0.23f) *
					 silk_geometry_gaussian_weight(medial, -0.40f, 0.27f);
	hamstrings = 0.016f * silk_geometry_gaussian_weight(height, joint + 0.10f, 0.25f) *
				 (silk_geometry_gaussian_weight(medial, -0.58f, 0.21f) +
				  0.78f * silk_geometry_gaussian_weight(medial, 0.58f, 0.19f));
	popliteal = 0.020f * silk_geometry_gaussian_weight(height, joint - 0.025f + 0.024f * medial, 0.15f) *
				silk_geometry_gaussian_weight(medial, 0.03f, 0.58f);
	calf = 0.022f * silk_geometry_gaussian_weight(height, 0.87f, 0.30f) * fmaxf(0.0f, medial) +
		   0.014f * silk_geometry_gaussian_weight(height, 1.07f, 0.24f) * fmaxf(0.0f, -medial);
	condyle = (0.010f + 0.005f * medial) *
			  silk_geometry_gaussian_weight(height, joint + 0.02f, 0.13f) * medial * medial;

	position_x = center.x + (half_width + calf + condyle) * sine;
	position_y = height + stance_height;
	position_z = center.z + half_depth * cosine +
				 (facet + quadriceps + tibial_ridge + thigh_plane - recess - tendon) * anterior +
				 (popliteal - hamstrings - calf_heads) * posterior;
	if (!isfinite(position_x) || !isfinite(position_y) || !isfinite(position_z))
	{
		return 0;
	}

	point->x = position_x;
	point->y = position_y;
	point->z = position_z;
	return 1;
}


int silk_geometry_calculate_thigh_surface_base(float u, float height, int side, SilkGeometryPoint *point)
{
	if (point == NULL)
	{
		return 0;
	}

	if (!isfinite(height) || height > SILK_GEOMETRY_THIGH_BASE_MAX_HEIGHT)
	{
		point->x = 0.0f;
		point->y = 0.0f;
		point->z = 0.0f;
		return 0;
	}

	return silk_geometry_calculate_thigh_surface_at_height(
		u,
		height,
		side,
		SILK_GEOMETRY_THIGH_BASE_MAX_HEIGHT,
		point);
}

int silk_geometry_calculate_thigh_surface(float u, float height, int side, SilkGeometryPoint *point)
{
	SilkGeometryPoint result;
	SilkGeometryPoint upper;
	float angle;
	float sine;
	float cosine;
	float medial;
	float anterior;
	float posterior;
	float blend;
	float saddle_height;
	float medial_join;
	float to_seat;
	float to_belly;
	float depth_blend;
	float upper_volume;
	float front;
	float apron;
	float underturn;
	float influence;
	float inner_width;
	float upper_x;
	float target;
	float turn;
	float inner;
	int has_upper = 0;

	if (point == NULL)
	{
		return 0;
	}
	point->x = 0.0f;
	point->y = 0.0f;
	point->z = 0.0f;

	if (!silk_geometry_calculate_thigh_surface_at_height(
			u,
			height,
			side,
			SILK_GEOMETRY_TORSO_HEIGHT,
			&result))
	{
		return 0;
	}

	angle = (u - 0.5f) * 2.0f * SILK_GEOMETRY_PI;
	sine = sinf(angle);
	cosine = cosf(angle);
	medial = -sine * (float)side;
	anterior = fmaxf(0.0f, cosine);
	posterior = fmaxf(0.0f, -cosine);

	if (height > 2.86f)
	{
		if (!silk_geometry_calculate_half_pelvis(height, side, sine, cosine, &upper))
		{
			return 0;
		}
		has_upper = 1;
		blend = silk_geometry_smoothstep(2.86f, SILK_GEOMETRY_MERGED_PELVIS_HEIGHT, height);
		saddle_height = 3.255f + .016f * fminf(1.0f, fabsf(cosine) / SILK_GEOMETRY_SQRT_HALF) -
						(.036f + .033f * posterior) *
						silk_geometry_smoothstep(.50f, .71f, medial) *
						silk_geometry_smoothstep(.12f, .65f, fabsf(cosine));
		medial_join = silk_geometry_smoothstep(saddle_height - .139f, saddle_height, height) *
					  silk_geometry_smoothstep(.51f, .705f, medial);

		result.y += (height - result.y) * medial_join;
		result.x += (upper.x - result.x) * blend;
		to_seat = silk_geometry_smoothstep(2.87f, 3.44f, height);
		to_belly = silk_geometry_smoothstep(2.86f, 3.57f, height);
		depth_blend = to_belly + (to_seat - to_belly) * posterior;
		result.z += (upper.z - result.z) * (depth_blend + (1.0f - depth_blend) * medial_join);
		result.z -= .023f * silk_geometry_gaussian_weight(height, 3.16f, .161f) * posterior;
		upper_volume = silk_geometry_smoothstep(2.74f, 3.14f, height) *
					   (1.0f - silk_geometry_smoothstep(3.31f, 3.67f, height));
		result.z += .009f * upper_volume *
					silk_geometry_gaussian_weight(medial, .10f, .82f) * anterior;

		if (height < 3.918f)
		{
			front = silk_geometry_smoothstep(.015f, .24f, result.z);
			apron = .018f * silk_geometry_gaussian_weight(result.x, 0.0f, .29f) *
					silk_geometry_gaussian_weight(height, 3.64f, .21f);
			underturn = .029f * silk_geometry_gaussian_weight(result.x, 0.0f, .23f) *
						silk_geometry_gaussian_weight(height, 3.255f, .119f);
			result.z += front * (.62f * apron - underturn) *
						(1.0f - silk_geometry_smoothstep(3.81f, 3.916f, height));
		}
	}

	if (medial > .42f && height > SILK_GEOMETRY_THIGH_BASE_MAX_HEIGHT &&
		height < SILK_GEOMETRY_MERGED_PELVIS_HEIGHT)
	{
		influence = silk_geometry_smoothstep(2.48f, 2.71f, height) *
					silk_geometry_smoothstep(.42f, SILK_GEOMETRY_SQRT_HALF - 1.0e-8f, medial);
		if (!silk_geometry_calculate_adductor_width(height, medial, cosine, &inner_width))
		{
			return 0;
		}

		if (!has_upper)
		{
			if (!silk_geometry_calculate_half_pelvis(height, side, sine, cosine, &upper))
			{
				return 0;
			}
		}
		upper_x = upper.x;
		target = inner_width * (float)side +
				 (upper_x - inner_width * (float)side) *
					 silk_geometry_smoothstep(3.27f, SILK_GEOMETRY_WELDED_HEIGHT, height);
		result.x += influence * (target - result.x);
	}

	if (height > 2.96f && height < 3.62f)
	{
		turn = silk_geometry_smoothstep(2.96f, 3.13f, height) *
			   (1.0f - silk_geometry_smoothstep(3.15f, 3.61f, height));
		inner = silk_geometry_gaussian_weight(result.x, 0.0f, .19f);
		result.z -= (result.z + .034f) * turn * inner * .33f;
	}

	if (!isfinite(result.x) || !isfinite(result.y) || !isfinite(result.z))
	{
		return 0;
	}

	*point = result;
	return 1;
}

int silk_geometry_calculate_pelvic_surface(float height, float sine, float cosine, SilkGeometryPoint *point)
{
	float torso_width;
	float torso_front;
	float torso_back;
	float position_x;
	float absolute_x;
	float middle;
	float depth;
	float anterior;
	float posterior;
	float shaped;
	float fold_height;
	float seat;
	float cheek;
	float groove;
	float sacrum;
	float back_arc;
	float belly;
	float iliac;
	float position_z;

	if (point == NULL)
	{
		return 0;
	}
	point->x = 0.0f;
	point->y = 0.0f;
	point->z = 0.0f;

	if (!isfinite(height) || !isfinite(sine) || !isfinite(cosine) ||
		sine < -1.0f || sine > 1.0f || cosine < -1.0f || cosine > 1.0f ||
		!silk_geometry_sample_static_curve(
			&silk_geometry_torso_sections[0][0],
			SILK_GEOMETRY_TORSO_ROW_COUNT,
			SILK_GEOMETRY_TORSO_ROW_STRIDE,
			1u,
			height,
			&torso_width) ||
		!silk_geometry_sample_static_curve(
			&silk_geometry_torso_sections[0][0],
			SILK_GEOMETRY_TORSO_ROW_COUNT,
			SILK_GEOMETRY_TORSO_ROW_STRIDE,
			2u,
			height,
			&torso_front) ||
		!silk_geometry_sample_static_curve(
			&silk_geometry_torso_sections[0][0],
			SILK_GEOMETRY_TORSO_ROW_COUNT,
			SILK_GEOMETRY_TORSO_ROW_STRIDE,
			3u,
			height,
			&torso_back))
	{
		return 0;
	}

	position_x = torso_width * sine;
	absolute_x = fabsf(position_x);
	middle = 0.5f * (torso_front + torso_back);
	depth = 0.5f * (torso_front - torso_back);
	anterior = fmaxf(0.0f, cosine);
	posterior = fmaxf(0.0f, -cosine);
	shaped = 1.0f - silk_geometry_smoothstep(3.80f, 3.975f, height);

	fold_height = 3.008f + 0.72f * powf(absolute_x - 0.275f, 2.0f) +
				  0.035f * silk_geometry_gaussian_weight(absolute_x, 0.0f, 0.11f);
	seat = silk_geometry_gaussian_weight(height, 3.38f, 0.52f) *
		   silk_geometry_smoothstep(fold_height - 0.18f, fold_height + 0.14f, height);
	cheek = 0.048f * silk_geometry_gaussian_weight(absolute_x, 0.34f, 0.32f) * seat;
	groove = (0.148f * silk_geometry_gaussian_weight(height, 3.31f, 0.36f) +
			  0.041f * silk_geometry_gaussian_weight(height, 3.65f, 0.33f)) *
			 silk_geometry_gaussian_weight(
				 position_x, 0.0f, 0.096f + 0.055f * silk_geometry_smoothstep(3.30f, 3.87f, height));
	sacrum = 0.023f * silk_geometry_gaussian_weight(height, 3.99f, 0.24f) *
				 silk_geometry_gaussian_weight(position_x, 0.0f, 0.091f) +
			 0.008f * silk_geometry_gaussian_weight(height, 3.91f, 0.18f) *
				 silk_geometry_gaussian_weight(absolute_x, 0.245f, 0.11f);
	back_arc = powf(posterior, 1.0f - 0.27f * shaped);
	belly = 0.030f * silk_geometry_gaussian_weight(position_x, 0.0f, 0.39f) *
				silk_geometry_gaussian_weight(height, 3.86f, 0.33f) +
			0.012f * silk_geometry_gaussian_weight(position_x, 0.0f, 0.30f) *
				silk_geometry_gaussian_weight(height, 3.54f, 0.25f);
	iliac = 0.023f * silk_geometry_gaussian_weight(absolute_x, 0.55f, 0.155f) *
			silk_geometry_gaussian_weight(height, 4.00f, 0.25f);

	position_z = middle + depth * (anterior - back_arc) +
				 shaped * ((groove + sacrum - cheek) * posterior + (belly + iliac) * anterior);
	if (!isfinite(position_x) || !isfinite(position_z))
	{
		return 0;
	}

	point->x = position_x;
	point->y = height;
	point->z = position_z;
	return 1;
}

int silk_geometry_calculate_half_pelvis(float height, int side, float sine, float cosine, SilkGeometryPoint *point)
{
	SilkGeometryPoint posterior;
	SilkGeometryPoint anterior;
	SilkGeometryPoint result;
	double theta;
	double phi;
	double closure_weight;

	if (point == NULL)
	{
		return 0;
	}
	point->x = 0.0f;
	point->y = 0.0f;
	point->z = 0.0f;

	if (!isfinite(height) || !isfinite(sine) || !isfinite(cosine) ||
		sine < -1.0f || sine > 1.0f || cosine < -1.0f || cosine > 1.0f ||
		(side != -1 && side != 1))
	{
		return 0;
	}

	theta = atan2((double)cosine, (double)side * (double)sine);
	if (fabs(theta) <= 0.75 * SILK_GEOMETRY_PI_DOUBLE + 1e-8)
	{
		phi = theta * (2.0 / 3.0);
		if (!silk_geometry_calculate_pelvic_surface(
				height,
				(float)((double)side * cos(phi)),
				(float)sin(phi),
				&result))
		{
			return 0;
		}
		*point = result;
		return 1;
	}

	if (!silk_geometry_calculate_pelvic_surface(height, 0.0f, -1.0f, &posterior) ||
		!silk_geometry_calculate_pelvic_surface(height, 0.0f, 1.0f, &anterior))
	{
		return 0;
	}

	closure_weight = fmax(0.0, fmin(1.0, 0.5 + (double)cosine / sqrt(2.0)));
	result.x = 0.0f;
	result.y = height;
	result.z = (float)((double)posterior.z +
					   ((double)anterior.z - (double)posterior.z) * closure_weight);
	if (!isfinite(result.z))
	{
		return 0;
	}

	*point = result;
	return 1;
}
