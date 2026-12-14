#include "wool.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SILK_WOOL_SIZE 512u
#define SILK_WOOL_BYTES (SILK_WOOL_SIZE * SILK_WOOL_SIZE * 4u)
#define SILK_WOOL_CURVE_STEPS 16u

typedef struct SilkWoolPoint
{
	double x;
	double y;
} SilkWoolPoint;

typedef struct SilkWoolRandom
{
	uint32_t state;
} SilkWoolRandom;

static double silk_wool_generate_random(SilkWoolRandom *random)
{
	random->state = random->state * 1664525u + 1013904223u;
	return (double)random->state / 4294967296.0;
}

static uint8_t silk_wool_clamp_channel(double value)
{
	if (value <= 0.0)
		return 0u;
	if (value >= 255.0)
		return 255u;
	return (uint8_t)lrint(value);
}

static void silk_wool_blend_pixel(uint8_t *pixels, int x, int y, double coverage, const uint8_t color[3])
{
	uint8_t *pixel;
	unsigned c;

	if (x < 0 || y < 0 || x >= (int)SILK_WOOL_SIZE || y >= (int)SILK_WOOL_SIZE || coverage <= 0.0)
		return;
	if (coverage > 1.0)
		coverage = 1.0;
	pixel = pixels + ((size_t)y * SILK_WOOL_SIZE + (size_t)x) * 4u;
	for (c = 0u; c < 3u; c++)
		pixel[c] = silk_wool_clamp_channel((double)color[c] * coverage + (double)pixel[c] * (1.0 - coverage));
	pixel[3] = 255u;
}

static void silk_wool_copy_stroke(uint8_t *pixels,
								  SilkWoolPoint points[SILK_WOOL_CURVE_STEPS + 1u],
								  double radius,
								  int offset_x,
								  int offset_y,
								  const uint8_t color[3])
{
	double min_x = points[0].x, max_x = points[0].x;
	double min_y = points[0].y, max_y = points[0].y;
	int left, right, top, bottom, x, y;
	unsigned i;

	for (i = 1u; i <= SILK_WOOL_CURVE_STEPS; i++)
	{
		min_x = fmin(min_x, points[i].x);
		max_x = fmax(max_x, points[i].x);
		min_y = fmin(min_y, points[i].y);
		max_y = fmax(max_y, points[i].y);
	}
	left = (int)floor(min_x + (double)offset_x - radius - 1.0);
	right = (int)ceil(max_x + (double)offset_x + radius + 1.0);
	top = (int)floor(min_y + (double)offset_y - radius - 1.0);
	bottom = (int)ceil(max_y + (double)offset_y + radius + 1.0);
	if (left < 0)
		left = 0;
	if (top < 0)
		top = 0;
	if (right >= (int)SILK_WOOL_SIZE)
		right = (int)SILK_WOOL_SIZE - 1;
	if (bottom >= (int)SILK_WOOL_SIZE)
		bottom = (int)SILK_WOOL_SIZE - 1;

	for (y = top; y <= bottom; y++)
	{
		for (x = left; x <= right; x++)
		{
			double nearest = 1.0e30;
			double px = (double)x + 0.5 - (double)offset_x;
			double py = (double)y + 0.5 - (double)offset_y;
			for (i = 0u; i < SILK_WOOL_CURVE_STEPS; i++)
			{
				double ax = points[i].x, ay = points[i].y;
				double dx = points[i + 1u].x - ax, dy = points[i + 1u].y - ay;
				double length_squared = dx * dx + dy * dy;
				double t = length_squared > 0.0 ? ((px - ax) * dx + (py - ay) * dy) / length_squared : 0.0;
				double qx, qy, ex, ey, distance_squared;

				if (t < 0.0)
					t = 0.0;
				else if (t > 1.0)
					t = 1.0;
				qx = ax + dx * t;
				qy = ay + dy * t;
				ex = px - qx;
				ey = py - qy;
				distance_squared = ex * ex + ey * ey;
				if (distance_squared < nearest)
					nearest = distance_squared;
			}
			{
				double distance = sqrt(nearest);
				double coverage = radius + 0.5 - distance;
				if (coverage > 0.0)
					silk_wool_blend_pixel(pixels, x, y, coverage, color);
			}
		}
	}
}

static void silk_wool_draw_fibre(
	uint8_t *pixels, double x, double y, double dx, double dy, double bend, double width, const uint8_t color[3])
{
	SilkWoolPoint points[SILK_WOOL_CURVE_STEPS + 1u];
	int offsets_x[2] = {0, 0}, offsets_y[2] = {0, 0};
	int count_x = 1, count_y = 1;
	double margin = sqrt(dx * dx + dy * dy) + 2.0;
	double control_x = x + dx * 0.55 - dy * bend;
	double control_y = y + dy * 0.55 + dx * bend;
	unsigned i;

	for (i = 0u; i <= SILK_WOOL_CURVE_STEPS; i++)
	{
		double t = (double)i / (double)SILK_WOOL_CURVE_STEPS;
		double inverse = 1.0 - t;
		points[i].x = inverse * inverse * x + 2.0 * inverse * t * control_x + t * t * (x + dx);
		points[i].y = inverse * inverse * y + 2.0 * inverse * t * control_y + t * t * (y + dy);
	}
	if (x < margin)
		offsets_x[count_x++] = (int)SILK_WOOL_SIZE;
	else if (x > (double)SILK_WOOL_SIZE - margin)
		offsets_x[count_x++] = -(int)SILK_WOOL_SIZE;
	if (y < margin)
		offsets_y[count_y++] = (int)SILK_WOOL_SIZE;
	else if (y > (double)SILK_WOOL_SIZE - margin)
		offsets_y[count_y++] = -(int)SILK_WOOL_SIZE;

	for (i = 0u; i < (unsigned)count_x; i++)
	{
		int j;
		for (j = 0; j < count_y; j++)
			silk_wool_copy_stroke(pixels, points, width * 0.5, offsets_x[i], offsets_y[j], color);
	}
}

uint8_t *silk_wool_generate(void)
{
	uint8_t *pixels = (uint8_t *)calloc(SILK_WOOL_BYTES, 1u);
	SilkWoolRandom random = {13259u};
	const double tau = 6.283185307179586476925286766559;
	uint32_t x, y, n;

	if (pixels == NULL)
		return NULL;
	for (y = 0u; y < SILK_WOOL_SIZE; y++)
	{
		for (x = 0u; x < SILK_WOOL_SIZE; x++)
		{
			double u = (double)x / (double)SILK_WOOL_SIZE;
			double v = (double)y / (double)SILK_WOOL_SIZE;
			double warp = 64.0 * u + 0.13 * sin(tau * (4.0 * v + 2.0 * u));
			double weft = 64.0 * v + 0.15 * sin(tau * (3.0 * u - v));
			int over = ((((int)floor(warp) + (int)floor(weft)) & 3) < 2);
			double crown = -cos(tau * (over ? warp : weft));
			double mottle = sin(tau * (3.0 * u - 2.0 * v) + sin(tau * 4.0 * v));
			size_t index = ((size_t)y * SILK_WOOL_SIZE + x) * 4u;

			pixels[index] = silk_wool_clamp_channel(105.0 + 12.0 * crown + 6.0 * mottle +
													13.0 * silk_wool_generate_random(&random));
			pixels[index + 1u] = silk_wool_clamp_channel(93.0 + 21.0 * crown);
			pixels[index + 2u] = 0u;
			pixels[index + 3u] = 255u;
		}
	}

	for (n = 0u; n < 17500u; n++)
	{
		double px = silk_wool_generate_random(&random) * SILK_WOOL_SIZE;
		double py = silk_wool_generate_random(&random) * SILK_WOOL_SIZE;
		double swirl =
			0.45 * sin(tau * (2.0 * px + py) / SILK_WOOL_SIZE) + 0.35 * sin(tau * (px - 3.0 * py) / SILK_WOOL_SIZE);
		double angle = -1.12 + swirl + (silk_wool_generate_random(&random) - 0.5) * 2.4;
		int proud = n >= 16250u;
		double random_length = silk_wool_generate_random(&random);
		double length = 2.0 + random_length * random_length * (proud ? 20.0 : 12.0);
		double dx = cos(angle) * length;
		double dy = sin(angle) * length;
		double bend = (silk_wool_generate_random(&random) - 0.5) * 0.70;
		uint8_t color[3];
		double width;

		color[0] = (uint8_t)floor(49.0 + 158.0 * silk_wool_generate_random(&random) + 0.5);
		color[1] = (uint8_t)floor(112.0 + 117.0 * silk_wool_generate_random(&random) + 0.5);
		color[2] = proud ? (uint8_t)floor(145.0 + 110.0 * silk_wool_generate_random(&random) + 0.5) : 0u;
		width = 0.55 + silk_wool_generate_random(&random) * (proud ? 1.05 : 1.40);
		silk_wool_draw_fibre(pixels, px, py, dx, dy, bend, width, color);
	}
	return pixels;
}
