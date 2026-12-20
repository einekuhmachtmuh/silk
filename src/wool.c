#include "wool.h"

#include <math.h>
#include <stdlib.h>

#define SILK_WOOL_CURVE_SEGMENTS 16u
#define SILK_WOOL_BYTES ((size_t)SILK_WOOL_TEXTURE_BYTE_COUNT)

typedef struct SilkWoolPoint
{
	double x;
	double y;
} SilkWoolPoint;

typedef struct SilkWoolRandom
{
	uint32_t state;
} SilkWoolRandom;

static double silk_wool_random_next(SilkWoolRandom *random)
{
	random->state = random->state * 1664525u + 1013904223u;
	return (double)random->state / 4294967296.0;
}

static uint8_t silk_wool_round_channel(double value)
{
	if (value <= 0.0)
		return 0u;
	if (value >= 255.0)
		return 255u;
	return (uint8_t)lrint(value);
}

static void silk_wool_composite_pixel(
	uint8_t *pixels,
	int x,
	int y,
	double coverage,
	const uint8_t color[3])
{
	uint8_t *pixel;
	unsigned channel;

	if (x < 0 || y < 0 ||
		x >= (int)SILK_WOOL_TEXTURE_SIZE ||
		y >= (int)SILK_WOOL_TEXTURE_SIZE ||
		coverage <= 0.0)
		return;

	if (coverage > 1.0)
		coverage = 1.0;

	pixel = pixels +
		((size_t)y * (size_t)SILK_WOOL_TEXTURE_SIZE + (size_t)x) * 4u;
	for (channel = 0u; channel < 3u; ++channel)
		pixel[channel] = silk_wool_round_channel(
			(double)pixel[channel] * (1.0 - coverage) +
			(double)color[channel] * coverage);
	pixel[3] = 255u;
}

static double silk_wool_segment_distance_squared(
	double point_x,
	double point_y,
	const SilkWoolPoint *start,
	const SilkWoolPoint *finish)
{
	const double dx = finish->x - start->x;
	const double dy = finish->y - start->y;
	const double length_squared = dx * dx + dy * dy;
	double parameter;
	double delta_x;
	double delta_y;

	if (length_squared <= 0.0)
		parameter = 0.0;
	else
	{
		parameter =
			((point_x - start->x) * dx + (point_y - start->y) * dy) /
			length_squared;
		if (parameter < 0.0)
			parameter = 0.0;
		else if (parameter > 1.0)
			parameter = 1.0;
	}

	delta_x = point_x - (start->x + dx * parameter);
	delta_y = point_y - (start->y + dy * parameter);
	return delta_x * delta_x + delta_y * delta_y;
}

static void silk_wool_rasterize_curve_copy(
	uint8_t *pixels,
	const SilkWoolPoint points[SILK_WOOL_CURVE_SEGMENTS + 1u],
	double radius,
	int offset_x,
	int offset_y,
	const uint8_t color[3])
{
	double minimum_x = points[0].x;
	double maximum_x = points[0].x;
	double minimum_y = points[0].y;
	double maximum_y = points[0].y;
	int left;
	int right;
	int top;
	int bottom;
	int x;
	int y;
	unsigned point_index;

	for (point_index = 1u; point_index <= SILK_WOOL_CURVE_SEGMENTS; ++point_index)
	{
		if (points[point_index].x < minimum_x)
			minimum_x = points[point_index].x;
		if (points[point_index].x > maximum_x)
			maximum_x = points[point_index].x;
		if (points[point_index].y < minimum_y)
			minimum_y = points[point_index].y;
		if (points[point_index].y > maximum_y)
			maximum_y = points[point_index].y;
	}

	left = (int)floor(minimum_x + (double)offset_x - radius - 1.0);
	right = (int)ceil(maximum_x + (double)offset_x + radius + 1.0);
	top = (int)floor(minimum_y + (double)offset_y - radius - 1.0);
	bottom = (int)ceil(maximum_y + (double)offset_y + radius + 1.0);

	if (left < 0)
		left = 0;
	if (top < 0)
		top = 0;
	if (right >= (int)SILK_WOOL_TEXTURE_SIZE)
		right = (int)SILK_WOOL_TEXTURE_SIZE - 1;
	if (bottom >= (int)SILK_WOOL_TEXTURE_SIZE)
		bottom = (int)SILK_WOOL_TEXTURE_SIZE - 1;

	for (y = top; y <= bottom; ++y)
	{
		for (x = left; x <= right; ++x)
		{
			const double sample_x = (double)x + 0.5 - (double)offset_x;
			const double sample_y = (double)y + 0.5 - (double)offset_y;
			double nearest_squared = HUGE_VAL;
			double coverage;
			unsigned segment_index;

			for (segment_index = 0u; segment_index < SILK_WOOL_CURVE_SEGMENTS; ++segment_index)
			{
				const double distance_squared = silk_wool_segment_distance_squared(
					sample_x, sample_y,
					&points[segment_index],
					&points[segment_index + 1u]);
				if (distance_squared < nearest_squared)
					nearest_squared = distance_squared;
			}

			coverage = radius + 0.5 - sqrt(nearest_squared);
			if (coverage > 0.0)
				silk_wool_composite_pixel(pixels, x, y, coverage, color);
		}
	}
}

static void silk_wool_rasterize_fibre(
	uint8_t *pixels,
	double start_x,
	double start_y,
	double delta_x,
	double delta_y,
	double bend,
	double width,
	const uint8_t color[3])
{
	SilkWoolPoint points[SILK_WOOL_CURVE_SEGMENTS + 1u];
	int offsets_x[2] = {0, 0};
	int offsets_y[2] = {0, 0};
	unsigned offset_x_count = 1u;
	unsigned offset_y_count = 1u;
	double curve_margin = hypot(delta_x, delta_y) + 2.0;
	double control_x = start_x + delta_x * 0.55 - delta_y * bend;
	double control_y = start_y + delta_y * 0.55 + delta_x * bend;
	unsigned point_index;

	for (point_index = 0u; point_index <= SILK_WOOL_CURVE_SEGMENTS; ++point_index)
	{
		const double t = (double)point_index / (double)SILK_WOOL_CURVE_SEGMENTS;
		const double inverse = 1.0 - t;
		points[point_index].x =
			inverse * inverse * start_x +
			2.0 * inverse * t * control_x +
			t * t * (start_x + delta_x);
		points[point_index].y =
			inverse * inverse * start_y +
			2.0 * inverse * t * control_y +
			t * t * (start_y + delta_y);
	}

	/*
	 * Repeat only copies whose source stroke can cross a texture edge.
	 * The same curved path is rasterized in each required periodic image.
	 */
	if (start_x < curve_margin)
		offsets_x[offset_x_count++] = (int)SILK_WOOL_TEXTURE_SIZE;
	else if (start_x > (double)SILK_WOOL_TEXTURE_SIZE - curve_margin)
		offsets_x[offset_x_count++] = -(int)SILK_WOOL_TEXTURE_SIZE;

	if (start_y < curve_margin)
		offsets_y[offset_y_count++] = (int)SILK_WOOL_TEXTURE_SIZE;
	else if (start_y > (double)SILK_WOOL_TEXTURE_SIZE - curve_margin)
		offsets_y[offset_y_count++] = -(int)SILK_WOOL_TEXTURE_SIZE;

	for (point_index = 0u; point_index < offset_x_count; ++point_index)
	{
		unsigned y_offset_index;
		for (y_offset_index = 0u; y_offset_index < offset_y_count; ++y_offset_index)
			silk_wool_rasterize_curve_copy(
				pixels, points, width * 0.5,
				offsets_x[point_index], offsets_y[y_offset_index], color);
	}
}

uint8_t *silk_wool_generate_rgba8(void)
{
	uint8_t *pixels = (uint8_t *)calloc(SILK_WOOL_BYTES, 1u);
	SilkWoolRandom random = {13259u};
	const double tau = 6.283185307179586476925286766559;
	uint32_t x;
	uint32_t y;
	uint32_t fibre_index;

	if (pixels == NULL)
		return NULL;

	/* R stores yarn tone, G stores a shading slope field, and B stores raised-fibre coverage. */
	for (y = 0u; y < SILK_WOOL_TEXTURE_SIZE; ++y)
	{
		for (x = 0u; x < SILK_WOOL_TEXTURE_SIZE; ++x)
		{
			const double u = (double)x / (double)SILK_WOOL_TEXTURE_SIZE;
			const double v = (double)y / (double)SILK_WOOL_TEXTURE_SIZE;
			const double warp =
				64.0 * u + 0.13 * sin(tau * (4.0 * v + 2.0 * u));
			const double weft =
				64.0 * v + 0.15 * sin(tau * (3.0 * u - v));
			const int crossing =
				(((int)floor(warp) + (int)floor(weft)) & 3) < 2;
			const double crown = -cos(tau * (crossing ? warp : weft));
			const double mottle =
				sin(tau * (3.0 * u - 2.0 * v) + sin(tau * 4.0 * v));
			const size_t offset =
				((size_t)y * (size_t)SILK_WOOL_TEXTURE_SIZE + (size_t)x) * 4u;

			pixels[offset] = silk_wool_round_channel(
				105.0 + 12.0 * crown + 6.0 * mottle +
				13.0 * silk_wool_random_next(&random));
			pixels[offset + 1u] = silk_wool_round_channel(93.0 + 21.0 * crown);
			pixels[offset + 2u] = 0u;
			pixels[offset + 3u] = 255u;
		}
	}

	for (fibre_index = 0u; fibre_index < 17500u; ++fibre_index)
	{
		const double start_x =
			silk_wool_random_next(&random) * (double)SILK_WOOL_TEXTURE_SIZE;
		const double start_y =
			silk_wool_random_next(&random) * (double)SILK_WOOL_TEXTURE_SIZE;
		const double swirl =
			0.45 * sin(tau * (2.0 * start_x + start_y) / (double)SILK_WOOL_TEXTURE_SIZE) +
			0.35 * sin(tau * (start_x - 3.0 * start_y) / (double)SILK_WOOL_TEXTURE_SIZE);
		const double angle =
			-1.12 + swirl + (silk_wool_random_next(&random) - 0.5) * 2.4;
		const int raised_tip = fibre_index >= 16250u;
		const double length_random = silk_wool_random_next(&random);
		const double length =
			2.0 + length_random * length_random * (raised_tip ? 20.0 : 12.0);
		const double delta_x = cos(angle) * length;
		const double delta_y = sin(angle) * length;
		const double bend = (silk_wool_random_next(&random) - 0.5) * 0.70;
		uint8_t color[3];
		double width;

		color[0] = (uint8_t)floor(
			49.0 + 158.0 * silk_wool_random_next(&random) + 0.5);
		color[1] = (uint8_t)floor(
			112.0 + 117.0 * silk_wool_random_next(&random) + 0.5);
		color[2] = raised_tip
			? (uint8_t)floor(145.0 + 110.0 * silk_wool_random_next(&random) + 0.5)
			: 0u;
		width = 0.55 + silk_wool_random_next(&random) * (raised_tip ? 1.05 : 1.40);

		silk_wool_rasterize_fibre(
			pixels, start_x, start_y, delta_x, delta_y,
			bend, width, color);
	}

	return pixels;
}
