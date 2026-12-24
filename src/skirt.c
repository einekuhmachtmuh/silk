#include "skirt.h"
#include "jobs.h"
#if defined(__ANDROID__) || defined(SILK_ANDROID_CORE_HOST_TEST)
#include "platform/android/android_debug_scope.h"
#else
#include "debug.h"
#endif

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "silk_math.h"
#include "renderer_pick.h"

#define SILK_SKIRT_HULL_TAU 6.283185307179586476925286766559

typedef struct SilkSkirtHullPoint
{
	double x;
	double z;
} SilkSkirtHullPoint;

static double silk_skirt_hull_smoothstep(double lower, double upper, double value)
{
	double t = (value - lower) / (upper - lower);

	if (t < 0.0)
		t = 0.0;
	else if (t > 1.0)
		t = 1.0;

	return t * t * (3.0 - 2.0 * t);
}

static double silk_skirt_hull_waist_fit(double y)
{
	const double seam_y = (4.187 - 0.149) - 0.145;

	return silk_skirt_hull_smoothstep(seam_y - 0.267, seam_y - 0.018, y);
}

static int silk_skirt_hull_is_empty(const SilkSkirtCollisionHull *hull)
{
	return hull != NULL &&
		hull->radii == NULL &&
		hull->hanging == NULL &&
		hull->contact == NULL &&
		hull->base_row_max_radius == NULL &&
		hull->row_max_radius == NULL &&
		hull->sample_count == 0u &&
		hull->center_z == 0.0f &&
		hull->initialized == 0;
}

static int silk_skirt_hull_validate_surface(
	const SilkVec3 *positions,
	size_t vertex_count,
	const uint32_t *indices,
	size_t index_count)
{
	size_t vertex_index;
	size_t index;

	if (positions == NULL || indices == NULL ||
		vertex_count == 0u || vertex_count > (size_t)UINT32_MAX ||
		index_count == 0u || index_count % 3u != 0u ||
		vertex_count > SIZE_MAX / sizeof(*positions) ||
		index_count > SIZE_MAX / sizeof(*indices))
	{
		return 0;
	}

	for (vertex_index = 0u; vertex_index < vertex_count; ++vertex_index)
	{
		const SilkVec3 point = positions[vertex_index];

		if (!silk_math_is_finite_float(point.x) ||
			!silk_math_is_finite_float(point.y) ||
			!silk_math_is_finite_float(point.z))
		{
			return 0;
		}
	}

	for (index = 0u; index < index_count; ++index)
	{
		if ((size_t)indices[index] >= vertex_count)
			return 0;
	}

	return 1;
}

static int silk_skirt_hull_accumulate_triangle_liners(
	const SilkVec3 *positions,
	const uint32_t *indices,
	size_t index_count,
	const double sine[SILK_SKIRT_HULL_COLUMNS],
	const double cosine[SILK_SKIRT_HULL_COLUMNS],
	float *liners)
{
	size_t triangle_offset;

	for (triangle_offset = 0u; triangle_offset < index_count; triangle_offset += 3u)
	{
		const SilkVec3 p0 = positions[indices[triangle_offset]];
		const SilkVec3 p1 = positions[indices[triangle_offset + 1u]];
		const SilkVec3 p2 = positions[indices[triangle_offset + 2u]];
		const double h0 = (double)p0.y;
		const double h1 = (double)p1.y;
		const double h2 = (double)p2.y;
		const double low = fmax(3.45, fmin(h0, fmin(h1, h2)));
		const double high = fmax(h0, fmax(h1, h2));
		double first_row;
		double last_row;
		size_t row;

		if (high < low || low > (double)SILK_SKIRT_HULL_MAX_Y ||
			high < (double)SILK_SKIRT_HULL_MIN_Y)
		{
			continue;
		}

		first_row = ceil(
			(low - (double)SILK_SKIRT_HULL_MIN_Y) *
			(double)SILK_SKIRT_HULL_ROWS /
			((double)SILK_SKIRT_HULL_MAX_Y - (double)SILK_SKIRT_HULL_MIN_Y));
		last_row = floor(fmin(
			(double)SILK_SKIRT_HULL_ROWS,
			(high - (double)SILK_SKIRT_HULL_MIN_Y) *
				(double)SILK_SKIRT_HULL_ROWS /
				((double)SILK_SKIRT_HULL_MAX_Y - (double)SILK_SKIRT_HULL_MIN_Y)));
		if (first_row < 0.0)
			first_row = 0.0;
		if (last_row > (double)SILK_SKIRT_HULL_ROWS)
			last_row = (double)SILK_SKIRT_HULL_ROWS;
		if (!isfinite(first_row) || !isfinite(last_row) ||
			first_row > last_row || first_row > (double)SILK_SKIRT_HULL_ROWS)
		{
			continue;
		}

		for (row = (size_t)first_row; row <= (size_t)last_row; ++row)
		{
			const double y = (double)SILK_SKIRT_HULL_MIN_Y +
				((double)SILK_SKIRT_HULL_MAX_Y - (double)SILK_SKIRT_HULL_MIN_Y) *
				(double)row / (double)SILK_SKIRT_HULL_ROWS;
			const SilkVec3 triangle[3] = {p0, p1, p2};
			double section_x[2];
			double section_z[2];
			size_t section_count = 0u;
			size_t edge;

			for (edge = 0u; edge < 3u; ++edge)
			{
				const size_t next = edge + 1u == 3u ? 0u : edge + 1u;
				const double from_height = (double)triangle[edge].y;
				const double to_height = (double)triangle[next].y;

				if ((from_height > y) == (to_height > y))
					continue;

				if (section_count >= 2u || from_height == to_height)
					return 0;

				{
					const double t = (y - from_height) / (to_height - from_height);
					const double x = (double)triangle[edge].x +
						((double)triangle[next].x - (double)triangle[edge].x) * t;
					const double z = (double)triangle[edge].z -
						(double)SILK_SKIRT_HULL_CENTER_Z +
						(((double)triangle[next].z - (double)SILK_SKIRT_HULL_CENTER_Z) -
						 ((double)triangle[edge].z - (double)SILK_SKIRT_HULL_CENTER_Z)) * t;

					if (!isfinite(t) || !isfinite(x) || !isfinite(z))
						return 0;

					section_x[section_count] = x;
					section_z[section_count] = z;
					++section_count;
				}
			}

			if (section_count != 2u)
				continue;

			{
				const double x = section_x[0];
				const double z = section_z[0];
				const double qx = section_x[1];
				const double qz = section_z[1];
				const double dx = qx - x;
				const double dz = qz - z;
				const double cross = x * dz - z * dx;
				const double angle = atan2(x, z) *
					(double)SILK_SKIRT_HULL_COLUMNS / SILK_SKIRT_HULL_TAU;
				const double end = angle + atan2(-cross, x * qx + z * qz) *
					(double)SILK_SKIRT_HULL_COLUMNS / SILK_SKIRT_HULL_TAU;
				const double lower = ceil(fmin(angle, end));
				const double upper = floor(fmax(angle, end));
				int bin;

				if (!isfinite(cross) || !isfinite(angle) || !isfinite(end) ||
					lower < -256.0 || upper > 256.0)
				{
					return 0;
				}

				for (bin = (int)lower; bin <= (int)upper; ++bin)
				{
					int wrapped = bin % (int)SILK_SKIRT_HULL_COLUMNS;
					double determinant;
					double radius;
					size_t offset;

					if (wrapped < 0)
						wrapped += (int)SILK_SKIRT_HULL_COLUMNS;
					determinant = sine[(size_t)wrapped] * dz -
						cosine[(size_t)wrapped] * dx;
					if (fabs(determinant) < 1.0e-9)
						continue;

					radius = cross / determinant;
					if (!isfinite(radius) || fabs(radius) > (double)FLT_MAX)
						return 0;

					offset = row * (size_t)SILK_SKIRT_HULL_STRIDE + (size_t)wrapped;
					if ((float)radius > liners[offset])
						liners[offset] = (float)radius;
				}
			}
		}
	}

	return 1;
}

static int silk_skirt_hull_validate_inputs(
	const SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	const SilkGeometryMesh *briefs,
	const SilkStockingMesh *left_stocking,
	const SilkStockingMesh *right_stocking,
	const SilkSkirtCollisionHull *result)
{
	if (profiles == NULL || profiles->initialized != 1 ||
		arch_offsets == NULL || arch_offsets->initialized != 1 ||
		briefs == NULL || briefs->side != 0 ||
		left_stocking == NULL || left_stocking->side != -1 ||
		right_stocking == NULL || right_stocking->side != 1 ||
		!silk_skirt_hull_is_empty(result))
	{
		return 0;
	}

	return silk_skirt_hull_validate_surface(
			briefs->positions, briefs->vertex_count, briefs->indices, briefs->index_count) &&
		silk_skirt_hull_validate_surface(
			left_stocking->rest_positions, left_stocking->vertex_count,
			left_stocking->indices, left_stocking->index_count) &&
		silk_skirt_hull_validate_surface(
			right_stocking->rest_positions, right_stocking->vertex_count,
			right_stocking->indices, right_stocking->index_count);
}

int silk_skirt_build_collision_hull(
	const SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	const SilkGeometryMesh *briefs,
	const SilkStockingMesh *left_stocking,
	const SilkStockingMesh *right_stocking,
	SilkSkirtCollisionHull *result)
{
	SilkSkirtCollisionHull temporary = {0};
	double sine[SILK_SKIRT_HULL_COLUMNS];
	double cosine[SILK_SKIRT_HULL_COLUMNS];
	float *liners = NULL;
	const size_t sample_count = (size_t)SILK_SKIRT_HULL_SAMPLE_COUNT;
	const double height_step =
		((double)SILK_SKIRT_HULL_MAX_Y - (double)SILK_SKIRT_HULL_MIN_Y) /
		(double)SILK_SKIRT_HULL_ROWS;
	size_t column;
	size_t row;

	if (!silk_skirt_hull_validate_inputs(
			profiles, arch_offsets, briefs, left_stocking, right_stocking, result) ||
		sample_count > SIZE_MAX / sizeof(*temporary.radii))
	{
		return 0;
	}

	for (column = 0u; column < (size_t)SILK_SKIRT_HULL_COLUMNS; ++column)
	{
		const double angle = (double)column * SILK_SKIRT_HULL_TAU /
			(double)SILK_SKIRT_HULL_COLUMNS;
		sine[column] = sin(angle);
		cosine[column] = cos(angle);
		if (!isfinite(sine[column]) || !isfinite(cosine[column]))
			return 0;
	}

	temporary.radii = (float *)malloc(sample_count * sizeof(*temporary.radii));
	temporary.hanging = (float *)malloc(sample_count * sizeof(*temporary.hanging));
	temporary.contact = (float *)calloc(sample_count, sizeof(*temporary.contact));
	temporary.base_row_max_radius = (float *)malloc(
		((size_t)SILK_SKIRT_HULL_ROWS + 1u) *
		sizeof(*temporary.base_row_max_radius));
	temporary.row_max_radius = (float *)malloc(
		((size_t)SILK_SKIRT_HULL_ROWS + 1u) *
		sizeof(*temporary.row_max_radius));
	liners = (float *)calloc(sample_count, sizeof(*liners));
	if (temporary.radii == NULL || temporary.hanging == NULL ||
		temporary.contact == NULL ||
		temporary.base_row_max_radius == NULL ||
		temporary.row_max_radius == NULL || liners == NULL)
	{
		goto failure;
	}

	if (!silk_skirt_hull_accumulate_triangle_liners(
			briefs->positions, briefs->indices, briefs->index_count,
			sine, cosine, liners) ||
		!silk_skirt_hull_accumulate_triangle_liners(
			left_stocking->rest_positions, left_stocking->indices, left_stocking->index_count, sine, cosine, liners) ||
		!silk_skirt_hull_accumulate_triangle_liners(
			right_stocking->rest_positions, right_stocking->indices, right_stocking->index_count, sine, cosine, liners))
	{
		goto failure;
	}

	for (row = 0u; row <= (size_t)SILK_SKIRT_HULL_ROWS; ++row)
	{
		const double y = (double)SILK_SKIRT_HULL_MIN_Y + height_step * (double)row;
		SilkSkirtHullPoint rings[2][SILK_SKIRT_HULL_COLUMNS];
		double support[SILK_SKIRT_HULL_COLUMNS];
		size_t ring_count;
		size_t ring_index;
		size_t ring_column;
		float row_max_radius = 0.0f;

		if (y <= (double)SILK_GEOMETRY_TORSO_HEIGHT)
		{
			ring_count = 2u;
			for (ring_index = 0u; ring_index < ring_count; ++ring_index)
			{
				const int side = ring_index == 0u ? -1 : 1;

				for (ring_column = 0u;
					ring_column < (size_t)SILK_SKIRT_HULL_COLUMNS;
					++ring_column)
				{
					SilkVec3 point;
					const float u = (float)ring_column /
						(float)SILK_SKIRT_HULL_COLUMNS;

					if (!silk_geometry_sample_leg_section_point(
							profiles, arch_offsets, u, (float)y, side, 0.006f, &point))
					{
						goto failure;
					}

					rings[ring_index][ring_column].x = (double)point.x;
					rings[ring_index][ring_column].z =
						(double)point.z - (double)SILK_SKIRT_HULL_CENTER_Z;
				}
			}
		}
		else
		{
			SilkTorsoSection section;

			ring_count = 1u;
			if (!silk_geometry_sample_torso_section(profiles, (float)y, &section))
				goto failure;

			for (ring_column = 0u;
				ring_column < (size_t)SILK_SKIRT_HULL_COLUMNS;
				++ring_column)
			{
				SilkVec3 point;

				if (!silk_geometry_sample_pelvic_surface(
						(float)y,
						(float)sine[ring_column],
						(float)cosine[ring_column],
						&section,
						&point))
				{
					goto failure;
				}

				rings[0][ring_column].x = (double)point.x;
				rings[0][ring_column].z =
					(double)point.z - (double)SILK_SKIRT_HULL_CENTER_Z;
			}
		}

		for (column = 0u; column < (size_t)SILK_SKIRT_HULL_COLUMNS; ++column)
			support[column] = -DBL_MAX;

		for (ring_index = 0u; ring_index < ring_count; ++ring_index)
		{
			for (ring_column = 0u;
				ring_column < (size_t)SILK_SKIRT_HULL_COLUMNS;
				++ring_column)
			{
				const double x = rings[ring_index][ring_column].x;
				const double z = rings[ring_index][ring_column].z;

				for (column = 0u; column < (size_t)SILK_SKIRT_HULL_COLUMNS; ++column)
				{
					const double projection = x * sine[column] + z * cosine[column];

					if (!isfinite(projection))
						goto failure;
					if (projection > support[column])
						support[column] = projection;
				}
			}
		}

		for (column = 0u; column < (size_t)SILK_SKIRT_HULL_COLUMNS; ++column)
		{
			const double direction_x = sine[column];
			const double direction_z = cosine[column];
			double hull_radius = DBL_MAX;
			double surface_radius = 0.0;
			double bridge;
			double waist_fit;
			double padding;
			double radius;

			for (ring_column = 0u;
				ring_column < (size_t)SILK_SKIRT_HULL_COLUMNS;
				++ring_column)
			{
				const double dot = direction_x * sine[ring_column] +
					direction_z * cosine[ring_column];

				if (dot > 0.05)
				{
					const double candidate = support[ring_column] / dot;

					if (!isfinite(candidate))
						goto failure;
					if (candidate < hull_radius)
						hull_radius = candidate;
				}
			}

			for (ring_index = 0u; ring_index < ring_count; ++ring_index)
			{
				for (ring_column = 0u;
					ring_column < (size_t)SILK_SKIRT_HULL_COLUMNS;
					++ring_column)
				{
					const size_t next = ring_column + 1u ==
						(size_t)SILK_SKIRT_HULL_COLUMNS ? 0u : ring_column + 1u;
					const SilkSkirtHullPoint from = rings[ring_index][ring_column];
					const SilkSkirtHullPoint to = rings[ring_index][next];
					const double dx = to.x - from.x;
					const double dz = to.z - from.z;
					const double determinant = direction_x * dz - direction_z * dx;

					if (fabs(determinant) < 1.0e-8)
						continue;

					{
						const double t = (from.x * direction_z - from.z * direction_x) /
							determinant;

						if (t >= 0.0 && t <= 1.0)
						{
							const double candidate =
								(from.x * dz - from.z * dx) / determinant;

							if (!isfinite(candidate))
								goto failure;
							if (candidate > surface_radius)
								surface_radius = candidate;
						}
					}
				}
			}

			if (hull_radius == DBL_MAX)
				goto failure;

			bridge = 0.046 * fmax(-direction_z, 0.0) *
				silk_skirt_hull_smoothstep(3.01, 3.31, y) *
				(1.0 - silk_skirt_hull_smoothstep(3.77, 4.18, y));
			waist_fit = silk_skirt_hull_waist_fit(y);
			/*
			 * The source padding remains unchanged. A small native-only margin
			 * compensates for the measured radial underlay deficit at the fitted
			 * waist; the waistFit envelope makes it vanish outside that join.
			 */
			padding = 0.012 - 0.011 * waist_fit +
				SILK_SKIRT_HULL_NATIVE_WAIST_MARGIN * waist_fit;
			radius = fmax(
				fmax(surface_radius, hull_radius - bridge),
				(double)liners[row * (size_t)SILK_SKIRT_HULL_STRIDE + column]) + padding;
			if (!isfinite(radius) || radius < 0.0 || radius > (double)FLT_MAX)
				goto failure;

			temporary.radii[
				row * (size_t)SILK_SKIRT_HULL_STRIDE + column] = (float)radius;
			if (temporary.radii[
					row * (size_t)SILK_SKIRT_HULL_STRIDE + column] > row_max_radius)
			{
				row_max_radius = temporary.radii[
					row * (size_t)SILK_SKIRT_HULL_STRIDE + column];
			}
		}

		temporary.radii[
			row * (size_t)SILK_SKIRT_HULL_STRIDE +
			(size_t)SILK_SKIRT_HULL_COLUMNS] =
			temporary.radii[row * (size_t)SILK_SKIRT_HULL_STRIDE];
		temporary.base_row_max_radius[row] = row_max_radius;
		temporary.row_max_radius[row] = row_max_radius;
	}

	memcpy(temporary.hanging, temporary.radii, sample_count * sizeof(*temporary.hanging));
	for (row = (size_t)SILK_SKIRT_HULL_ROWS; row > 0u; --row)
	{
		const size_t current_row = row - 1u;

		for (column = 0u; column <= (size_t)SILK_SKIRT_HULL_COLUMNS; ++column)
		{
			const size_t offset =
				current_row * (size_t)SILK_SKIRT_HULL_STRIDE + column;
			const size_t above = offset + (size_t)SILK_SKIRT_HULL_STRIDE;
			const double slope = 0.052 +
				0.036 * fabs(sine[column % (size_t)SILK_SKIRT_HULL_COLUMNS]);
			const double candidate = (double)temporary.hanging[above] +
				slope * height_step;
			const double value = fmax((double)temporary.radii[offset], candidate);

			if (!isfinite(value) || value > (double)FLT_MAX)
				goto failure;
			temporary.hanging[offset] = (float)value;
		}
	}

	free(liners);
	temporary.sample_count = sample_count;
	temporary.center_z = SILK_SKIRT_HULL_CENTER_Z;
	temporary.initialized = 1;
	*result = temporary;
	return 1;

failure:
	free(liners);
	silk_skirt_destroy_collision_hull(&temporary);
	return 0;
}

static int silk_skirt_sample_collision_hull_at_vertical(
	const SilkSkirtCollisionHull *hull,
	float x,
	float y,
	float z,
	int pattern_support,
	size_t row,
	double vertical_fraction,
	float *radius)
{
	double azimuth;
	double angular;
	double u;
	double lower;
	double upper;
	double sampled;
	size_t column;
	size_t lower_offset;
	size_t upper_offset;
	float value00;
	float value10;
	float value01;
	float value11;
	float output;

	if (hull == NULL || hull->initialized != 1 ||
		hull->radii == NULL || hull->hanging == NULL || hull->contact == NULL ||
		hull->base_row_max_radius == NULL || hull->row_max_radius == NULL ||
		hull->sample_count != (size_t)SILK_SKIRT_HULL_SAMPLE_COUNT ||
		row >= (size_t)SILK_SKIRT_HULL_ROWS ||
		!isfinite(vertical_fraction) || vertical_fraction < 0.0 ||
		vertical_fraction >= 1.0 ||
		radius == NULL ||
		!silk_math_is_finite_float(x) ||
		!silk_math_is_finite_float(y) ||
		!silk_math_is_finite_float(z))
	{
		return 0;
	}

	azimuth = atan2((double)x, (double)z - (double)hull->center_z) /
		SILK_SKIRT_HULL_TAU;
	angular = (azimuth - floor(azimuth)) * (double)SILK_SKIRT_HULL_COLUMNS;
	if (!isfinite(angular))
		return 0;

	column = (size_t)floor(angular);
	if (column >= (size_t)SILK_SKIRT_HULL_COLUMNS)
		return 0;

	u = angular - (double)column;
	lower_offset = row * (size_t)SILK_SKIRT_HULL_STRIDE + column;
	upper_offset = lower_offset + (size_t)SILK_SKIRT_HULL_STRIDE;

	if (pattern_support != 0)
	{
		value00 = hull->hanging[lower_offset];
		value10 = hull->hanging[lower_offset + 1u];
		value01 = hull->hanging[upper_offset];
		value11 = hull->hanging[upper_offset + 1u];
	}
	else
	{
		value00 = fmaxf(hull->radii[lower_offset], hull->contact[lower_offset]);
		value10 = fmaxf(hull->radii[lower_offset + 1u], hull->contact[lower_offset + 1u]);
		value01 = fmaxf(hull->radii[upper_offset], hull->contact[upper_offset]);
		value11 = fmaxf(hull->radii[upper_offset + 1u], hull->contact[upper_offset + 1u]);
	}

	if (!silk_math_is_finite_float(value00) ||
		!silk_math_is_finite_float(value10) ||
		!silk_math_is_finite_float(value01) ||
		!silk_math_is_finite_float(value11))
	{
		return 0;
	}

	lower = (double)value00 + ((double)value10 - (double)value00) * u;
	upper = (double)value01 + ((double)value11 - (double)value01) * u;
	sampled = lower + (upper - lower) * vertical_fraction;
	if (!isfinite(sampled) || sampled < -(double)FLT_MAX || sampled > (double)FLT_MAX)
		return 0;

	output = (float)sampled;
	*radius = output;
	return 1;
}

int silk_skirt_sample_collision_hull(
	const SilkSkirtCollisionHull *hull,
	float x,
	float y,
	float z,
	int pattern_support,
	float *radius)
{
	double vertical;
	double vertical_fraction;
	size_t row;

	if (hull == NULL || hull->initialized != 1 ||
		hull->radii == NULL || hull->hanging == NULL || hull->contact == NULL ||
		hull->base_row_max_radius == NULL || hull->row_max_radius == NULL ||
		hull->sample_count != (size_t)SILK_SKIRT_HULL_SAMPLE_COUNT ||
		radius == NULL ||
		!silk_math_is_finite_float(x) ||
		!silk_math_is_finite_float(y) ||
		!silk_math_is_finite_float(z))
	{
		return 0;
	}

	vertical = ((double)y - (double)SILK_SKIRT_HULL_MIN_Y) /
		((double)SILK_SKIRT_HULL_MAX_Y - (double)SILK_SKIRT_HULL_MIN_Y) *
		(double)SILK_SKIRT_HULL_ROWS;
	if (vertical < 0.0)
		vertical = 0.0;
	else if (vertical > (double)SILK_SKIRT_HULL_ROWS - 0.00001)
		vertical = (double)SILK_SKIRT_HULL_ROWS - 0.00001;
	if (!isfinite(vertical))
		return 0;

	row = (size_t)floor(vertical);
	if (row >= (size_t)SILK_SKIRT_HULL_ROWS)
		return 0;
	vertical_fraction = vertical - (double)row;

	return silk_skirt_sample_collision_hull_at_vertical(
		hull, x, y, z, pattern_support, row, vertical_fraction, radius);
}

int silk_skirt_deposit_collision_contact(
	SilkSkirtCollisionHull *hull,
	float x,
	float y,
	float z)
{
	double radial;
	double azimuth;
	double angular;
	double vertical;
	double candidate_base;
	int column;
	int row;
	int row_offset;
	int column_offset;
	size_t center_offset;

	if (hull == NULL || hull->initialized != 1 ||
		hull->radii == NULL || hull->hanging == NULL || hull->contact == NULL ||
		hull->base_row_max_radius == NULL || hull->row_max_radius == NULL ||
		hull->sample_count != (size_t)SILK_SKIRT_HULL_SAMPLE_COUNT ||
		!silk_math_is_finite_float(x) ||
		!silk_math_is_finite_float(y) ||
		!silk_math_is_finite_float(z))
	{
		return 0;
	}

	if (y < SILK_SKIRT_HULL_MIN_Y || y > SILK_SKIRT_HULL_MAX_Y)
		return 1;

	radial = hypot((double)x, (double)z - (double)hull->center_z);
	if (!isfinite(radial) || radial > (double)FLT_MAX - 0.013)
		return 0;

	azimuth = atan2((double)x, (double)z - (double)hull->center_z) /
		SILK_SKIRT_HULL_TAU;
	angular = (azimuth - floor(azimuth)) * (double)SILK_SKIRT_HULL_COLUMNS;
	vertical = ((double)y - (double)SILK_SKIRT_HULL_MIN_Y) /
		((double)SILK_SKIRT_HULL_MAX_Y - (double)SILK_SKIRT_HULL_MIN_Y) *
		(double)SILK_SKIRT_HULL_ROWS;
	if (!isfinite(angular) || !isfinite(vertical))
		return 0;

	column = (int)floor(angular + 0.5);
	row = (int)floor(vertical + 0.5);
	if (column == (int)SILK_SKIRT_HULL_COLUMNS)
		column = 0;
	if (column < 0 || column >= (int)SILK_SKIRT_HULL_COLUMNS ||
		row < 0 || row > (int)SILK_SKIRT_HULL_ROWS)
	{
		return 0;
	}

	center_offset = (size_t)row * (size_t)SILK_SKIRT_HULL_STRIDE + (size_t)column;
	if (!silk_math_is_finite_float(hull->radii[center_offset]) ||
		!silk_math_is_finite_float(hull->contact[center_offset]))
	{
		return 0;
	}
	if (radial < (double)hull->radii[center_offset] - 0.015)
		return 1;

	candidate_base = radial + 0.013;
	for (row_offset = -2; row_offset <= 2; ++row_offset)
	{
		const int target_row = row + row_offset;

		if (target_row < 0 || target_row > (int)SILK_SKIRT_HULL_ROWS)
			continue;

		for (column_offset = -2; column_offset <= 2; ++column_offset)
		{
			int target_column = (column + column_offset) %
				(int)SILK_SKIRT_HULL_COLUMNS;
			size_t offset;
			double candidate;

			if (target_column < 0)
				target_column += (int)SILK_SKIRT_HULL_COLUMNS;
			offset = (size_t)target_row * (size_t)SILK_SKIRT_HULL_STRIDE +
				(size_t)target_column;
			candidate = candidate_base -
				0.010 * fmax(0.0, (double)(abs(column_offset) - 1)) -
				0.012 * fmax(0.0, (double)(abs(row_offset) - 1));
			if (!isfinite(candidate) || candidate > (double)FLT_MAX ||
				!silk_math_is_finite_float(hull->contact[offset]))
			{
				return 0;
			}
		}
	}

	for (row_offset = -2; row_offset <= 2; ++row_offset)
	{
		const int target_row = row + row_offset;

		if (target_row < 0 || target_row > (int)SILK_SKIRT_HULL_ROWS)
			continue;

		for (column_offset = -2; column_offset <= 2; ++column_offset)
		{
			int target_column = (column + column_offset) %
				(int)SILK_SKIRT_HULL_COLUMNS;
			size_t offset;
			double candidate;
			float value;

			if (target_column < 0)
				target_column += (int)SILK_SKIRT_HULL_COLUMNS;
			offset = (size_t)target_row * (size_t)SILK_SKIRT_HULL_STRIDE +
				(size_t)target_column;
			candidate = candidate_base -
				0.010 * fmax(0.0, (double)(abs(column_offset) - 1)) -
				0.012 * fmax(0.0, (double)(abs(row_offset) - 1));
			value = (float)candidate;
			if (value > hull->contact[offset])
				hull->contact[offset] = value;
			if (value > hull->row_max_radius[target_row])
				hull->row_max_radius[target_row] = value;
			if (target_column == 0)
			{
				hull->contact[offset + (size_t)SILK_SKIRT_HULL_COLUMNS] =
					hull->contact[offset];
			}
		}
	}

	return 1;
}

int silk_skirt_clear_collision_contact(SilkSkirtCollisionHull *hull)
{
	if (hull == NULL || hull->initialized != 1 ||
		hull->contact == NULL ||
		hull->base_row_max_radius == NULL || hull->row_max_radius == NULL ||
		hull->sample_count != (size_t)SILK_SKIRT_HULL_SAMPLE_COUNT)
	{
		return 0;
	}

	memset(hull->contact, 0, hull->sample_count * sizeof(*hull->contact));
	memcpy(
		hull->row_max_radius,
		hull->base_row_max_radius,
		((size_t)SILK_SKIRT_HULL_ROWS + 1u) * sizeof(*hull->row_max_radius));
	return 1;
}

void silk_skirt_destroy_collision_hull(SilkSkirtCollisionHull *hull)
{
	if (hull == NULL)
		return;

	free(hull->radii);
	free(hull->hanging);
	free(hull->contact);
	free(hull->base_row_max_radius);
	free(hull->row_max_radius);
	memset(hull, 0, sizeof(*hull));
}

#define SILK_SKIRT_FOLD_POINT_COUNT 10u
#define SILK_SKIRT_FOLD_SECTOR_COUNT 18u
#define SILK_SKIRT_FOLD_TAU 6.283185307179586476925286766559
#define SILK_SKIRT_FRONT_WAIST (4.187 - 0.149)
#define SILK_SKIRT_SEAM_Y (SILK_SKIRT_FRONT_WAIST - 0.145)
#define SILK_SKIRT_TIGHTS_TOP (SILK_SKIRT_FRONT_WAIST - 0.023)
#define SILK_SKIRT_SEAM_THICKNESS 0.006
#define SILK_SKIRT_FOLD_CLEARANCE 0.016
#define SILK_SKIRT_HULL_PATTERN_GAP 0.023

static const double silk_skirt_fold_rows[SILK_SKIRT_FOLD_POINT_COUNT][3] = {
	{0.0, 0.0, 0.035},
	{0.065, 0.061, 0.027},
	{0.14, 0.108, 0.002},
	{0.24, 0.151, -0.095},
	{0.30, 0.196, -0.109},
	{0.40, 0.29, -0.045},
	{0.50, 0.40, -0.012},
	{0.67, 0.56, 0.008},
	{0.86, 0.82, 0.021},
	{1.0, 1.0, 0.035}
};

/* Double-precision slopes produced by the source curveSlopes(folds). */
static const double silk_skirt_fold_slopes[SILK_SKIRT_FOLD_POINT_COUNT][2] = {
	{0.9384615384615385, -0.12307692307692313},
	{0.7550887314228382, -0.17782482138131786},
	{0.5145923006971809, -0.4848845512973101},
	{0.5592485549132948, -0.35791785635844503},
	{0.8265754763067904, 0.0},
	{1.0137254901960784, 0.43546391752577324},
	{1.021276595744681, 0.1808708596948269},
	{1.111473949829301, 0.08694844403158385},
	{1.323695788812068, 0.08202676864244743},
	{1.285714285714286, 0.1}
};

static int silk_skirt_hull_is_usable(const SilkSkirtCollisionHull *hull)
{
	return hull != NULL &&
		hull->initialized == 1 &&
		hull->radii != NULL &&
		hull->hanging != NULL &&
		hull->contact != NULL &&
		hull->base_row_max_radius != NULL &&
		hull->row_max_radius != NULL &&
		hull->sample_count == (size_t)SILK_SKIRT_HULL_SAMPLE_COUNT &&
		isfinite(hull->center_z) &&
		hull->center_z == (double)SILK_SKIRT_HULL_CENTER_Z;
}

static double silk_skirt_clamp_double(double value, double lower, double upper)
{
	return fmin(upper, fmax(lower, value));
}

static int silk_skirt_fold_sample(double x, size_t column, double *result)
{
	size_t lower_index = 0u;
	double interval;
	double t;
	double t_squared;
	double t_cubed;
	double value0;
	double value1;
	double slope0;
	double slope1;
	double value;

	if (result == NULL || !isfinite(x) || column >= 2u)
		return 0;
	if (x <= silk_skirt_fold_rows[0][0])
	{
		*result = silk_skirt_fold_rows[0][column + 1u];
		return 1;
	}
	if (x >= silk_skirt_fold_rows[SILK_SKIRT_FOLD_POINT_COUNT - 1u][0])
	{
		*result = silk_skirt_fold_rows[SILK_SKIRT_FOLD_POINT_COUNT - 1u][column + 1u];
		return 1;
	}

	while (lower_index + 2u < (size_t)SILK_SKIRT_FOLD_POINT_COUNT &&
		x > silk_skirt_fold_rows[lower_index + 1u][0])
		++lower_index;

	interval = silk_skirt_fold_rows[lower_index + 1u][0] -
		silk_skirt_fold_rows[lower_index][0];
	t = (x - silk_skirt_fold_rows[lower_index][0]) / interval;
	t_squared = t * t;
	t_cubed = t_squared * t;
	value0 = silk_skirt_fold_rows[lower_index][column + 1u];
	value1 = silk_skirt_fold_rows[lower_index + 1u][column + 1u];
	slope0 = silk_skirt_fold_slopes[lower_index][column];
	slope1 = silk_skirt_fold_slopes[lower_index + 1u][column];
	value = (2.0 * t_cubed - 3.0 * t_squared + 1.0) * value0 +
		(t_cubed - 2.0 * t_squared + t) * interval * slope0 +
		(-2.0 * t_cubed + 3.0 * t_squared) * value1 +
		(t_cubed - t_squared) * interval * slope1;
	if (!isfinite(value))
		return 0;
	*result = value;
	return 1;
}

static double silk_skirt_pleating(double v)
{
	return (0.99 - 0.42 * silk_skirt_hull_smoothstep(0.36, 1.0, v)) *
		(1.0 - silk_skirt_hull_smoothstep(0.82, 1.0, v));
}

static double silk_skirt_fold_depth(double phase)
{
	double sample;
	if (!silk_skirt_fold_sample(phase, 1u, &sample))
		return NAN;
	return (sample + 0.109) / 0.144;
}

static int silk_skirt_sample_waist_support(
	const SilkProfileSet *profiles,
	const SilkSkirtCollisionHull *hull,
	double y,
	double nx,
	double nz,
	double *result)
{
	SilkTorsoSection section;
	float layer_support;
	double depth;
	double offset;
	double a;
	double b;
	double radicand;
	double skin_radius;
	double blended_radius;

	if (profiles == NULL || profiles->initialized != 1 || result == NULL ||
		!isfinite(y) || !isfinite(nx) || !isfinite(nz) ||
		y > (double)FLT_MAX || y < -(double)FLT_MAX ||
		!silk_geometry_sample_torso_section(profiles, (float)y, &section))
		return 0;

	depth = 0.5 * ((double)section.front - (double)section.back);
	offset = hull->center_z -
		0.5 * ((double)section.front + (double)section.back);
	if (!isfinite(depth) || depth <= 0.0 ||
		!isfinite(section.width) || section.width <= 0.0)
		return 0;

	a = (nx / (double)section.width) * (nx / (double)section.width) +
		(nz / depth) * (nz / depth);
	b = nz * offset / (depth * depth);
	radicand = b * b + a * (1.0 - (offset / depth) * (offset / depth));
	if (!isfinite(a) || a <= 0.0 || !isfinite(b) ||
		!isfinite(radicand) || radicand < 0.0)
		return 0;

	skin_radius = (-b + sqrt(radicand)) / a;
	if (!isfinite(skin_radius) ||
		!silk_skirt_sample_collision_hull(
			hull, (float)nx, (float)y,
			(float)(hull->center_z + nz), 0, &layer_support))
		return 0;

	blended_radius = skin_radius +
		fmax(0.0, (double)layer_support - skin_radius) *
		(1.0 - silk_skirt_hull_smoothstep(
			SILK_SKIRT_TIGHTS_TOP + 0.006,
			SILK_SKIRT_TIGHTS_TOP + 0.065,
			y));
	if (!isfinite(blended_radius))
		return 0;
	*result = blended_radius;
	return 1;
}

static int silk_skirt_sample_fitted_pleat_internal(
	const SilkProfileSet *profiles,
	const SilkSkirtCollisionHull *hull,
	double u,
	double v,
	SilkVec3 *result)
{
	double sector_value;
	size_t sector;
	double f;
	double amount;
	double fold_phase;
	double phase;
	double fold_depth;
	double base;
	double drop;
	double angle;
	double sx;
	double cz;
	double arc;
	double panel_sag;
	double hip_curve;
	double width;
	double depth;
	double ellipse_radius;
	double nx;
	double nz;
	double waist_front;
	double seam_y;
	double hem_balance;
	double y;
	float support_sample;
	double support;
	double lip;
	double gutter;
	double valley;
	double available;
	double separation;
	double radius;
	double waist_fit;
	SilkVec3 point;

	if (profiles == NULL || profiles->initialized != 1 ||
		!silk_skirt_hull_is_usable(hull) || result == NULL ||
		!isfinite(u) || !isfinite(v) ||
		u < 0.0 || u > 1.0 || v < 0.0 || v > 1.0)
		return 0;

	sector_value = floor(u * (double)SILK_SKIRT_FOLD_SECTOR_COUNT);
	sector = sector_value >= (double)SILK_SKIRT_FOLD_SECTOR_COUNT ?
		(size_t)SILK_SKIRT_FOLD_SECTOR_COUNT - 1u : (size_t)sector_value;
	f = u * (double)SILK_SKIRT_FOLD_SECTOR_COUNT - (double)sector;
	amount = silk_skirt_pleating(v);
	if (!silk_skirt_fold_sample(f, 0u, &fold_phase))
		return 0;
	/* Match HTML foldDepth(): normalize the raw third landmark sample. */
	fold_depth = silk_skirt_fold_depth(f);
	if (!isfinite(fold_depth))
		return 0;

	phase = f + amount * (fold_phase - f);
	base = ((double)sector + phase) /
		(double)SILK_SKIRT_FOLD_SECTOR_COUNT * (double)SILK_SKIRT_FOLD_TAU;
	drop = 1.0 - v;
	angle = base + 0.130 + 0.050 * v +
		0.030 * drop * sin(3.0 * base + 0.62) +
		0.017 * drop * cos(5.0 * base + v);
	sx = sin(angle);
	cz = cos(angle);
	arc = 0.047 * sin(3.0 * angle + 0.45) +
		0.024 * sin(5.0 * angle - 1.1) +
		0.013 * cos(8.0 * angle);
	panel_sag = -0.032 * pow(
		sin(3.14159265358979323846 *
			silk_skirt_clamp_double((f - 0.29) / 0.71, 0.0, 1.0)),
		2.0);
	hip_curve = sin(3.14159265358979323846 * v);
	width = 1.123 - 0.353 * v - 0.077 * v * v + 0.032 * hip_curve;
	depth = 0.700 - 0.272 * v - 0.071 * v * v + 0.053 * hip_curve;
	ellipse_radius = hypot(width * sx, depth * cz);
	if (!isfinite(ellipse_radius) || ellipse_radius <= 0.0)
		return 0;

	nx = width * sx / ellipse_radius;
	nz = depth * cz / ellipse_radius;
	waist_front = nz / hypot(0.55 * nx, nz);
	seam_y = SILK_SKIRT_SEAM_Y +
		0.86 * (SILK_SKIRT_FRONT_WAIST +
			0.066 * (1.0 - waist_front * waist_front) +
			0.023 * (1.0 - waist_front) -
			SILK_SKIRT_FRONT_WAIST);
	hem_balance = -0.054 + 0.015 * (1.0 - cz) + 0.008 * sx * sx;
	y = 2.978 + (seam_y - 2.978) * v +
		pow(drop, 1.35) *
		(0.56 * arc + 0.68 * panel_sag + 0.012 * (1.0 - fold_depth) +
			hem_balance);
	if (!isfinite(y) ||
		!silk_skirt_sample_collision_hull(
			hull, (float)nx, (float)y,
			(float)(hull->center_z + nz), 1, &support_sample))
		return 0;

	support = (double)support_sample + (double)SILK_SKIRT_HULL_PATTERN_GAP;
	lip = 0.128 * amount * (0.94 + 0.06 * sin(base * 3.0 + 0.4));
	gutter = ellipse_radius - 0.099 * amount;
	valley = 0.5 * (gutter + support + hypot(gutter - support, 0.035));
	available = ellipse_radius + 0.023 * amount - valley;
	separation = silk_skirt_clamp_double(available, 0.034 * amount, lip);
	radius = valley + separation * fold_depth;
	waist_fit = silk_skirt_hull_waist_fit(y);
	if (waist_fit > 0.0)
	{
		double current_support;
		double lower_support;
		double upper_support;
		double fitted_waist;

		if (!silk_skirt_sample_waist_support(
				profiles, hull, y, nx, nz, &current_support) ||
			!silk_skirt_sample_waist_support(
				profiles, hull, y - 0.021, nx, nz, &lower_support) ||
			!silk_skirt_sample_waist_support(
				profiles, hull, y + 0.021, nx, nz, &upper_support))
			return 0;

		fitted_waist = current_support +
			silk_skirt_clamp_double(
				(((lower_support + upper_support) * 0.5) - current_support) * 0.82,
				-0.001, 0.0028);
		radius += (fitted_waist + SILK_SKIRT_SEAM_THICKNESS - radius) * waist_fit;
	}

	if (!isfinite(radius) || radius < 0.0 ||
		!isfinite(nx * radius) || !isfinite(nz * radius) ||
		fabs(nx * radius) > (double)FLT_MAX ||
		fabs(nz * radius) > (double)FLT_MAX ||
		y > (double)FLT_MAX || y < -(double)FLT_MAX)
		return 0;

	point.x = (float)(nx * radius);
	point.y = (float)y;
	point.z = (float)(hull->center_z + nz * radius);
	if (!silk_math_is_finite_float(point.x) ||
		!silk_math_is_finite_float(point.y) ||
		!silk_math_is_finite_float(point.z))
		return 0;

	*result = point;
	return 1;
}

int silk_skirt_sample_fitted_pleat(
	const SilkProfileSet *profiles,
	const SilkSkirtCollisionHull *hull,
	float u,
	float v,
	SilkVec3 *result)
{
	if (result == NULL ||
		!silk_math_is_finite_float(u) ||
		!silk_math_is_finite_float(v))
		return 0;
	return silk_skirt_sample_fitted_pleat_internal(
		profiles, hull, (double)u, (double)v, result);
}

static int silk_skirt_geometry_mesh_is_empty(const SilkGeometryMesh *mesh)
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

static int silk_skirt_rest_geometry_is_empty(const SilkSkirtRestGeometry *geometry)
{
	return geometry != NULL &&
		silk_skirt_geometry_mesh_is_empty(&geometry->render_mesh) &&
		silk_skirt_geometry_mesh_is_empty(&geometry->waistband_mesh) &&
		silk_skirt_geometry_mesh_is_empty(&geometry->hem_facing_mesh) &&
		geometry->simulation_rest_positions == NULL &&
		geometry->render_node_ids == NULL &&
		geometry->render_node_weights == NULL &&
		geometry->render_clearance == NULL &&
		geometry->simulation_node_count == 0u &&
		geometry->render_vertex_count == 0u &&
		geometry->initialized == 0;
}

static size_t silk_skirt_simulation_node(size_t column, size_t row)
{
	return row * (size_t)SILK_SKIRT_SIMULATION_COLUMNS +
		column % (size_t)SILK_SKIRT_SIMULATION_COLUMNS;
}

static int silk_skirt_build_mesh_normals(SilkGeometryMesh *mesh)
{
	double *normal_sums;
	size_t triangle_offset;
	size_t vertex_index;

	if (mesh == NULL || mesh->positions == NULL || mesh->normals == NULL ||
		mesh->indices == NULL || mesh->vertex_count == 0u ||
		mesh->index_count == 0u || mesh->index_count % 3u != 0u ||
		mesh->vertex_count > SIZE_MAX / (3u * sizeof(*normal_sums)))
		return 0;

	normal_sums = (double *)calloc(mesh->vertex_count * 3u, sizeof(*normal_sums));
	if (normal_sums == NULL)
		return 0;

	for (triangle_offset = 0u; triangle_offset < mesh->index_count; triangle_offset += 3u)
	{
		const uint32_t indices[3] = {
			mesh->indices[triangle_offset],
			mesh->indices[triangle_offset + 1u],
			mesh->indices[triangle_offset + 2u]
		};
		SilkVec3 points[3];
		double ab_x;
		double ab_y;
		double ab_z;
		double ac_x;
		double ac_y;
		double ac_z;
		double nx;
		double ny;
		double nz;
		size_t corner;

		for (corner = 0u; corner < 3u; ++corner)
		{
			if ((size_t)indices[corner] >= mesh->vertex_count)
			{
				free(normal_sums);
				return 0;
			}
			points[corner] = mesh->positions[indices[corner]];
		}

		ab_x = (double)points[1].x - (double)points[0].x;
		ab_y = (double)points[1].y - (double)points[0].y;
		ab_z = (double)points[1].z - (double)points[0].z;
		ac_x = (double)points[2].x - (double)points[0].x;
		ac_y = (double)points[2].y - (double)points[0].y;
		ac_z = (double)points[2].z - (double)points[0].z;
		nx = ab_y * ac_z - ab_z * ac_y;
		ny = ab_z * ac_x - ab_x * ac_z;
		nz = ab_x * ac_y - ab_y * ac_x;
		if (!isfinite(nx) || !isfinite(ny) || !isfinite(nz))
		{
			free(normal_sums);
			return 0;
		}

		for (corner = 0u; corner < 3u; ++corner)
		{
			const size_t offset = (size_t)indices[corner] * 3u;
			normal_sums[offset] += nx;
			normal_sums[offset + 1u] += ny;
			normal_sums[offset + 2u] += nz;
		}
	}

	for (vertex_index = 0u; vertex_index < mesh->vertex_count; ++vertex_index)
	{
		const size_t offset = vertex_index * 3u;
		const double nx = normal_sums[offset];
		const double ny = normal_sums[offset + 1u];
		const double nz = normal_sums[offset + 2u];
		/* Skirt topology is bounded; finite float positions keep these squares in double range. */
		const double magnitude_squared = nx * nx + ny * ny + nz * nz;
		const double magnitude = sqrt(magnitude_squared);

		if (!isfinite(magnitude_squared) || !isfinite(magnitude) ||
			magnitude > (double)FLT_MAX)
		{
			free(normal_sums);
			return 0;
		}
		if (magnitude > 1.0e-20)
		{
			mesh->normals[vertex_index].x = (float)(nx / magnitude);
			mesh->normals[vertex_index].y = (float)(ny / magnitude);
			mesh->normals[vertex_index].z = (float)(nz / magnitude);
		}
		else
			mesh->normals[vertex_index] = (SilkVec3){0.0f, 0.0f, 0.0f};

		if (!silk_math_is_finite_float(mesh->normals[vertex_index].x) ||
			!silk_math_is_finite_float(mesh->normals[vertex_index].y) ||
			!silk_math_is_finite_float(mesh->normals[vertex_index].z))
		{
			free(normal_sums);
			return 0;
		}
	}
	free(normal_sums);
	return 1;
}

static int silk_skirt_close_mesh_normal_seam(
	SilkGeometryMesh *mesh,
	size_t columns,
	size_t rows)
{
	size_t row;

	if (mesh == NULL || mesh->normals == NULL ||
		columns == SIZE_MAX || rows == SIZE_MAX ||
		rows + 1u > SIZE_MAX / (columns + 1u) ||
		mesh->vertex_count != (rows + 1u) * (columns + 1u))
		return 0;

	for (row = 0u; row <= rows; ++row)
	{
		const size_t first = row * (columns + 1u);
		const size_t last = first + columns;
		const double x = (double)mesh->normals[first].x + (double)mesh->normals[last].x;
		const double y = (double)mesh->normals[first].y + (double)mesh->normals[last].y;
		const double z = (double)mesh->normals[first].z + (double)mesh->normals[last].z;
		const double inverse = 1.0 / fmax(1.0e-8, hypot(hypot(x, y), z));
		const SilkVec3 normal = {
			(float)(x * inverse),
			(float)(y * inverse),
			(float)(z * inverse)
		};

		if (!silk_math_is_finite_float(normal.x) ||
			!silk_math_is_finite_float(normal.y) ||
			!silk_math_is_finite_float(normal.z))
			return 0;
		mesh->normals[first] = normal;
		mesh->normals[last] = normal;
	}
	return 1;
}

typedef struct SilkSkirtRenderMapContext
{
	SilkSkirtRestGeometry *geometry;
} SilkSkirtRenderMapContext;

static int silk_skirt_build_render_to_simulation_range(
	void *opaque,
	size_t begin,
	size_t end)
{
	SilkSkirtRenderMapContext *context = (SilkSkirtRenderMapContext *)opaque;
	SilkSkirtRestGeometry *geometry;
	size_t vertex_index;

	if (context == NULL || context->geometry == NULL)
		return 0;
	geometry = context->geometry;
	if (geometry->render_mesh.uvs == NULL ||
		geometry->render_node_ids == NULL ||
		geometry->render_node_weights == NULL ||
		geometry->render_clearance == NULL ||
		end > geometry->render_vertex_count || begin > end)
		return 0;

	for (vertex_index = begin; vertex_index < end; ++vertex_index)
	{
		const double across = (double)geometry->render_mesh.uvs[vertex_index * 2u] *
			(double)SILK_SKIRT_FOLD_SECTOR_COUNT;
		const double v = (double)geometry->render_mesh.uvs[vertex_index * 2u + 1u];
		const size_t sector = across >= (double)SILK_SKIRT_FOLD_SECTOR_COUNT ?
			(size_t)SILK_SKIRT_FOLD_SECTOR_COUNT - 1u : (size_t)floor(across);
		const double phase = across - (double)sector;
		const double fold_depth = silk_skirt_fold_depth(phase);
		const double clearance = (double)SILK_SKIRT_FOLD_CLEARANCE *
			fold_depth * silk_skirt_pleating(v);
		size_t phase_index = 0u;
		double next_phase;
		double fx;
		double fy;
		size_t row;
		double t;
		size_t column;
		size_t offset;
		size_t nodes[4];
		double weights[4];
		size_t corner;

		if (!isfinite(fold_depth) || !isfinite(clearance) ||
			clearance < -(double)FLT_EPSILON)
			return 0;

		while (phase_index + 1u < (size_t)SILK_SKIRT_SIMULATION_PHASE_COUNT &&
			silk_skirt_fold_rows[phase_index + 1u][0] < phase)
			++phase_index;
		next_phase = phase_index + 1u < (size_t)SILK_SKIRT_SIMULATION_PHASE_COUNT ?
			silk_skirt_fold_rows[phase_index + 1u][0] : 1.0;
		if (next_phase <= silk_skirt_fold_rows[phase_index][0])
			return 0;

		fx = (phase - silk_skirt_fold_rows[phase_index][0]) /
			(next_phase - silk_skirt_fold_rows[phase_index][0]);
		fy = v * (double)SILK_SKIRT_SIMULATION_ROWS;
		row = (size_t)floor(fy);
		if (row >= (size_t)SILK_SKIRT_SIMULATION_ROWS)
			row = (size_t)SILK_SKIRT_SIMULATION_ROWS - 1u;
		t = fy - (double)row;
		column = sector * (size_t)SILK_SKIRT_SIMULATION_PHASE_COUNT + phase_index;
		nodes[0] = silk_skirt_simulation_node(column, row);
		nodes[1] = silk_skirt_simulation_node(column + 1u, row);
		nodes[2] = silk_skirt_simulation_node(column, row + 1u);
		nodes[3] = silk_skirt_simulation_node(column + 1u, row + 1u);
		weights[0] = (1.0 - fx) * (1.0 - t);
		weights[1] = fx * (1.0 - t);
		weights[2] = (1.0 - fx) * t;
		weights[3] = fx * t;
		if (!isfinite(fx) || !isfinite(t) ||
			fx < -1.0e-9 || fx > 1.0 + 1.0e-9 ||
			t < -1.0e-9 || t > 1.0 + 1.0e-9)
			return 0;

		offset = vertex_index * (size_t)SILK_SKIRT_RENDER_MAP_CORNER_COUNT;
		for (corner = 0u; corner < 4u; ++corner)
		{
			if (nodes[corner] > (size_t)UINT16_MAX)
				return 0;
			geometry->render_node_ids[offset + corner] = (uint16_t)nodes[corner];
			geometry->render_node_weights[offset + corner] = (float)weights[corner];
		}
		geometry->render_clearance[vertex_index] = (float)clearance;
	}
	return 1;
}

static int silk_skirt_build_render_to_simulation_map(SilkSkirtRestGeometry *geometry)
{
	SilkSkirtRenderMapContext context;
	if (geometry == NULL)
		return 0;
	context.geometry = geometry;
	return silk_jobs_parallel_for(
		geometry->render_vertex_count, 256u,
		silk_skirt_build_render_to_simulation_range, &context);
}
static int silk_skirt_allocate_grid_mesh(
	SilkGeometryMesh *mesh,
	size_t columns,
	size_t rows,
	int reverse_winding)
{
	size_t stride;
	size_t vertex_count;
	size_t cell_count;
	size_t index_count;
	size_t row;
	size_t column;
	size_t index_offset;

	if (mesh == NULL || !silk_skirt_geometry_mesh_is_empty(mesh) ||
		columns == 0u || rows == 0u ||
		columns == SIZE_MAX || rows == SIZE_MAX)
		return 0;

	stride = columns + 1u;
	if (rows + 1u > SIZE_MAX / stride)
		return 0;
	vertex_count = (rows + 1u) * stride;
	if (vertex_count == 0u || vertex_count - 1u > (size_t)UINT32_MAX ||
		columns > SIZE_MAX / rows)
		return 0;
	cell_count = columns * rows;
	if (cell_count > SIZE_MAX / 6u)
		return 0;
	index_count = cell_count * 6u;
	if (vertex_count > SIZE_MAX / sizeof(*mesh->positions) ||
		vertex_count > SIZE_MAX / sizeof(*mesh->normals) ||
		vertex_count > SIZE_MAX / (2u * sizeof(*mesh->uvs)) ||
		index_count > SIZE_MAX / sizeof(*mesh->indices))
		return 0;

	mesh->positions = (SilkVec3 *)malloc(vertex_count * sizeof(*mesh->positions));
	mesh->normals = (SilkVec3 *)malloc(vertex_count * sizeof(*mesh->normals));
	mesh->uvs = (float *)malloc(vertex_count * 2u * sizeof(*mesh->uvs));
	mesh->indices = (uint32_t *)malloc(index_count * sizeof(*mesh->indices));
	if (mesh->positions == NULL || mesh->normals == NULL ||
		mesh->uvs == NULL || mesh->indices == NULL)
	{
		silk_geometry_destroy_mesh(mesh);
		return 0;
	}

	mesh->vertex_count = vertex_count;
	mesh->index_count = index_count;
	mesh->side = 0;
	for (row = 0u; row <= rows; ++row)
	{
		for (column = 0u; column <= columns; ++column)
		{
			const size_t vertex_index = row * stride + column;
			mesh->uvs[vertex_index * 2u] = (float)((double)column / (double)columns);
			mesh->uvs[vertex_index * 2u + 1u] = (float)((double)row / (double)rows);
		}
	}

	index_offset = 0u;
	for (row = 0u; row < rows; ++row)
	{
		for (column = 0u; column < columns; ++column)
		{
			const uint32_t a = (uint32_t)(row * stride + column);
			const uint32_t b = a + (uint32_t)stride;
			uint32_t first[3] = {a, a + 1u, b + 1u};
			uint32_t second[3] = {a, b + 1u, b};
			size_t corner;

			if (reverse_winding)
			{
				const uint32_t first_swap = first[1];
				const uint32_t second_swap = second[1];
				first[1] = first[2];
				first[2] = first_swap;
				second[1] = second[2];
				second[2] = second_swap;
			}
			for (corner = 0u; corner < 3u; ++corner)
				mesh->indices[index_offset++] = first[corner];
			for (corner = 0u; corner < 3u; ++corner)
				mesh->indices[index_offset++] = second[corner];
		}
	}
	if (index_offset != index_count)
	{
		silk_geometry_destroy_mesh(mesh);
		return 0;
	}
	return 1;
}

typedef struct SilkSkirtBoundsPartial
{
	double minimum[3];
	double maximum[3];
	double radius_squared;
} SilkSkirtBoundsPartial;

typedef struct SilkSkirtBoundsContext
{
	const SilkVec3 *positions;
	size_t vertex_count;
	size_t grain_size;
	size_t partial_count;
	SilkSkirtBoundsPartial *partials;
	double center[3];
} SilkSkirtBoundsContext;

static int silk_skirt_build_mesh_bounds_aabb_range(
	void *opaque,
	size_t begin,
	size_t end)
{
	SilkSkirtBoundsContext *context = (SilkSkirtBoundsContext *)opaque;
	SilkSkirtBoundsPartial *partial;
	size_t partial_index;
	size_t vertex_index;

	if (context == NULL || context->positions == NULL ||
		context->partials == NULL || context->grain_size == 0u ||
		end > context->vertex_count || begin > end)
		return 0;
	/*
	 * parallel_for guarantees each submitted range is at least grain_size
	 * elements wide. The caller-thread fallback starts at zero, so each
	 * range owns one distinct partial slot.
	 */
	partial_index = begin / context->grain_size;
	if (partial_index >= context->partial_count)
		return 0;
	partial = &context->partials[partial_index];

	for (vertex_index = begin; vertex_index < end; ++vertex_index)
	{
		const SilkVec3 point = context->positions[vertex_index];
		const double coordinates[3] = {
			(double)point.x, (double)point.y, (double)point.z
		};
		size_t axis;

		for (axis = 0u; axis < 3u; ++axis)
		{
			if (!isfinite(coordinates[axis]))
				return 0;
			partial->minimum[axis] =
				fmin(partial->minimum[axis], coordinates[axis]);
			partial->maximum[axis] =
				fmax(partial->maximum[axis], coordinates[axis]);
		}
	}
	return 1;
}

static int silk_skirt_build_mesh_bounds_radius_range(
	void *opaque,
	size_t begin,
	size_t end)
{
	SilkSkirtBoundsContext *context = (SilkSkirtBoundsContext *)opaque;
	SilkSkirtBoundsPartial *partial;
	size_t partial_index;
	size_t vertex_index;

	if (context == NULL || context->positions == NULL ||
		context->partials == NULL || context->grain_size == 0u ||
		end > context->vertex_count || begin > end)
		return 0;
	partial_index = begin / context->grain_size;
	if (partial_index >= context->partial_count)
		return 0;
	partial = &context->partials[partial_index];

	for (vertex_index = begin; vertex_index < end; ++vertex_index)
	{
		const SilkVec3 point = context->positions[vertex_index];
		const double dx = (double)point.x - context->center[0];
		const double dy = (double)point.y - context->center[1];
		const double dz = (double)point.z - context->center[2];
		const double distance_squared = dx * dx + dy * dy + dz * dz;

		if (!isfinite(distance_squared))
			return 0;
		partial->radius_squared =
			fmax(partial->radius_squared, distance_squared);
	}
	return 1;
}

static int silk_skirt_build_mesh_bounds(SilkGeometryMesh *mesh)
{
	const size_t grain_size = 1024u;
	SilkSkirtBoundsPartial partials[
		((size_t)SILK_SKIRT_HEM_VERTEX_COUNT / 1024u) + 1u];
	SilkSkirtBoundsContext context;
	double minimum[3] = {DBL_MAX, DBL_MAX, DBL_MAX};
	double maximum[3] = {-DBL_MAX, -DBL_MAX, -DBL_MAX};
	double radius_squared = 0.0;
	double radius;
	size_t partial_count;
	size_t partial_index;
	size_t vertex_index;
	float radius_float;

	/*
	 * This helper is private to the fixed outer and hem-facing skirt grids.
	 * Keep its scratch bounded by the larger of those two mesh topologies.
	 */
	if (mesh == NULL || mesh->positions == NULL || mesh->vertex_count == 0u ||
		mesh->vertex_count > (size_t)SILK_SKIRT_HEM_VERTEX_COUNT)
		return 0;

	partial_count = mesh->vertex_count / grain_size + 1u;
	if (partial_count > sizeof(partials) / sizeof(partials[0]))
		return 0;
	for (partial_index = 0u; partial_index < partial_count; ++partial_index)
	{
		size_t axis;
		for (axis = 0u; axis < 3u; ++axis)
		{
			partials[partial_index].minimum[axis] = DBL_MAX;
			partials[partial_index].maximum[axis] = -DBL_MAX;
		}
		partials[partial_index].radius_squared = 0.0;
	}

	context.positions = mesh->positions;
	context.vertex_count = mesh->vertex_count;
	context.grain_size = grain_size;
	context.partial_count = partial_count;
	context.partials = partials;
	context.center[0] = 0.0;
	context.center[1] = 0.0;
	context.center[2] = 0.0;

	if (!silk_jobs_parallel_for(
			mesh->vertex_count, grain_size,
			silk_skirt_build_mesh_bounds_aabb_range, &context))
		return 0;
	for (partial_index = 0u; partial_index < partial_count; ++partial_index)
	{
		size_t axis;
		for (axis = 0u; axis < 3u; ++axis)
		{
			minimum[axis] =
				fmin(minimum[axis], partials[partial_index].minimum[axis]);
			maximum[axis] =
				fmax(maximum[axis], partials[partial_index].maximum[axis]);
		}
	}
	for (vertex_index = 0u; vertex_index < 3u; ++vertex_index)
	{
		const double center = 0.5 * (minimum[vertex_index] + maximum[vertex_index]);
		if (!isfinite(center) || fabs(center) > (double)FLT_MAX)
			return 0;
		context.center[vertex_index] = center;
	}
	mesh->bounds_center.x = (float)context.center[0];
	mesh->bounds_center.y = (float)context.center[1];
	mesh->bounds_center.z = (float)context.center[2];
	if (!silk_math_is_finite_float(mesh->bounds_center.x) ||
		!silk_math_is_finite_float(mesh->bounds_center.y) ||
		!silk_math_is_finite_float(mesh->bounds_center.z))
		return 0;

	/*
	 * The legacy radius pass subtracts the stored float center, not the
	 * unrounded double midpoint. Keep that exact numerical contract.
	 */
	context.center[0] = (double)mesh->bounds_center.x;
	context.center[1] = (double)mesh->bounds_center.y;
	context.center[2] = (double)mesh->bounds_center.z;
	for (partial_index = 0u; partial_index < partial_count; ++partial_index)
		partials[partial_index].radius_squared = 0.0;

	if (!silk_jobs_parallel_for(
			mesh->vertex_count, grain_size,
			silk_skirt_build_mesh_bounds_radius_range, &context))
		return 0;
	for (partial_index = 0u; partial_index < partial_count; ++partial_index)
		radius_squared =
			fmax(radius_squared, partials[partial_index].radius_squared);

	radius = sqrt(radius_squared);
	if (!isfinite(radius) || radius > (double)FLT_MAX)
		return 0;
	radius_float = (float)radius;
	if ((double)radius_float < radius)
		radius_float = nextafterf(radius_float, INFINITY);
	mesh->bounds_radius = radius_float;
	return silk_math_is_finite_float(mesh->bounds_radius);
}

static int silk_skirt_sample_fitted_waist_radius(
	const SilkProfileSet *profiles,
	const SilkSkirtCollisionHull *hull,
	double y,
	double nx,
	double nz,
	double *result,
	double *current_support)
{
	double current;
	double lower;
	double upper;
	double fitted;

	if (result == NULL ||
		!silk_skirt_sample_waist_support(profiles, hull, y, nx, nz, &current) ||
		!silk_skirt_sample_waist_support(profiles, hull, y - 0.021, nx, nz, &lower) ||
		!silk_skirt_sample_waist_support(profiles, hull, y + 0.021, nx, nz, &upper))
		return 0;

	fitted = current + silk_skirt_clamp_double(
		((0.5 * (lower + upper) - current) * 0.82), -0.001, 0.0028);
	if (!isfinite(fitted))
		return 0;
	*result = fitted;
	if (current_support != NULL)
		*current_support = current;
	return 1;
}

static int silk_skirt_sample_waistband_top(double nx, double nz, double *result)
{
	const double denominator = hypot(0.55 * nx, nz);
	const double front = denominator > 0.0 ? nz / denominator : 0.0;
	const double height = SILK_SKIRT_FRONT_WAIST +
		0.066 * (1.0 - front * front) + 0.023 * (1.0 - front);

	if (result == NULL || !isfinite(nx) || !isfinite(nz) ||
		!isfinite(denominator) || denominator <= 0.0 || !isfinite(height))
		return 0;
	*result = height;
	return 1;
}

static double silk_skirt_sample_waistband_ease(double nx, double nz)
{
	const double front = fmax(0.0, nz);
	return 0.003 + 0.008 * front * front + 0.004 * nx * nx;
}

static int silk_skirt_build_waistband_mesh(
	const SilkProfileSet *profiles,
	const SilkSkirtCollisionHull *hull,
	const SilkGeometryMesh *render_mesh,
	SilkGeometryMesh *mesh)
{
	size_t row;
	size_t column;

	if (profiles == NULL || profiles->initialized != 1 ||
		!silk_skirt_hull_is_usable(hull) ||
		render_mesh == NULL || render_mesh->positions == NULL ||
		render_mesh->vertex_count != (size_t)SILK_SKIRT_RENDER_VERTEX_COUNT ||
		!silk_skirt_allocate_grid_mesh(
			mesh, (size_t)SILK_SKIRT_RENDER_COLUMNS,
			(size_t)SILK_SKIRT_WAISTBAND_ROWS, 0))
		return 0;

	for (row = 0u; row <= (size_t)SILK_SKIRT_WAISTBAND_ROWS; ++row)
	{
		const double t = (double)row;
		const double v = fmin(1.0, t / 13.0);
		const double turn = fmin(1.0, fmax(0.0, t - 13.0));
		const double inside = fmax(0.0, (t - 14.0) / 2.0);

		for (column = 0u; column <= (size_t)SILK_SKIRT_RENDER_COLUMNS; ++column)
		{
			const size_t source_index = render_mesh->vertex_count -
				(size_t)SILK_SKIRT_RENDER_STRIDE + column;
			const size_t vertex_index =
				row * (size_t)SILK_SKIRT_RENDER_STRIDE + column;
			const SilkVec3 source = render_mesh->positions[source_index];
			SilkVec3 point;

			if (row == 0u)
				point = source;
			else
			{
				const double relative_z = (double)source.z - hull->center_z;
				const double radial = hypot((double)source.x, relative_z);
				double nx;
				double nz;
				double top;
				double y;
				double below;
				double fitted_support;
				double waist_support;
				double continued;
				double seam_start;
				double along_seam;
				double ease;
				double thickness;
				double outer;

				if (!isfinite(radial) || radial <= 1.0e-12)
				{
					silk_geometry_destroy_mesh(mesh);
					return 0;
				}
				nx = (double)source.x / radial;
				nz = relative_z / radial;
				if (!silk_skirt_sample_waistband_top(nx, nz, &top))
				{
					silk_geometry_destroy_mesh(mesh);
					return 0;
				}
				y = (double)source.y + (top - (double)source.y) * v + 0.0025 * turn;
				if (!silk_skirt_sample_fitted_waist_radius(
						profiles, hull, (double)source.y - 0.026,
						nx, nz, &below, NULL) ||
					!silk_skirt_sample_fitted_waist_radius(
						profiles, hull, y, nx, nz, &fitted_support, &waist_support))
				{
					silk_geometry_destroy_mesh(mesh);
					return 0;
				}

				continued = radial - (double)SILK_SKIRT_SEAM_THICKNESS +
					(radial - (double)SILK_SKIRT_SEAM_THICKNESS - below) *
					(y - (double)source.y) / 0.026;
				seam_start = fmax(waist_support - 0.003, continued);
				along_seam = seam_start + (fitted_support - seam_start) *
					silk_skirt_hull_smoothstep(0.010, 0.051, y - (double)source.y);
				ease = silk_skirt_sample_waistband_ease(nx, nz) *
					silk_skirt_hull_smoothstep(0.0, 1.0, v);
				thickness = (double)SILK_SKIRT_SEAM_THICKNESS +
					0.005 * pow(sin(3.14159265358979323846 * v), 2.0);
				outer = along_seam + ease + thickness - 0.006 * turn;
				if (!isfinite(y) || !isfinite(outer) || outer <= 0.0 ||
					fabs(nx * outer) > (double)FLT_MAX ||
					fabs(y - 0.032 * inside) > (double)FLT_MAX ||
					fabs(hull->center_z + nz * outer) > (double)FLT_MAX)
				{
					silk_geometry_destroy_mesh(mesh);
					return 0;
				}
				point.x = (float)(nx * outer);
				point.y = (float)(y - 0.032 * inside);
				point.z = (float)(hull->center_z + nz * outer);
				if (!silk_math_is_finite_float(point.x) ||
					!silk_math_is_finite_float(point.y) ||
					!silk_math_is_finite_float(point.z))
				{
					silk_geometry_destroy_mesh(mesh);
					return 0;
				}
			}
			mesh->positions[vertex_index] = point;
		}
	}

	if (!silk_skirt_build_mesh_normals(mesh) ||
		!silk_skirt_build_mesh_bounds(mesh))
	{
		silk_geometry_destroy_mesh(mesh);
		return 0;
	}
	return 1;
}

static int silk_skirt_get_hem_turn(
	size_t turn_index,
	double *v,
	double *inset,
	double *drop)
{
	static const double initial_turns[SILK_SKIRT_HEM_TURN_INITIAL_COUNT][3] = {
		{0.0, 0.0, 0.0},
		{0.0, 0.003, 0.0055},
		{0.0, 0.009, 0.0095},
		{0.0, 0.016, 0.0105},
		{0.0, 0.023, 0.0078},
		{0.0, 0.026, 0.002},
		{0.009, 0.025, 0.0},
		{0.034, 0.023, 0.0},
		{0.057, 0.021, 0.0},
		{0.069, 0.012, 0.0}
	};

	if (v == NULL || inset == NULL || drop == NULL ||
		turn_index >= (size_t)SILK_SKIRT_HEM_TURN_COUNT)
		return 0;
	if (turn_index < (size_t)SILK_SKIRT_HEM_TURN_INITIAL_COUNT)
	{
		*v = initial_turns[turn_index][0];
		*inset = initial_turns[turn_index][1];
		*drop = initial_turns[turn_index][2];
	}
	else if (turn_index + 1u < (size_t)SILK_SKIRT_HEM_TURN_COUNT)
	{
		const size_t grid_row = (size_t)SILK_SKIRT_HEM_FIRST_GRID_ROW +
			turn_index - (size_t)SILK_SKIRT_HEM_TURN_INITIAL_COUNT;
		*v = (double)grid_row / (double)SILK_SKIRT_RENDER_ROWS;
		*inset = 0.009 - 0.0065 *
			silk_skirt_hull_smoothstep(0.68, 1.0, *v);
		*drop = 0.0;
	}
	else
	{
		*v = 1.0;
		*inset = 0.0;
		*drop = 0.0;
	}
	return isfinite(*v) && isfinite(*inset) && isfinite(*drop);
}

typedef struct SilkSkirtHemFacingRow
{
	double v;
	double inset;
	double drop;
	double fraction;
	size_t lower_row;
} SilkSkirtHemFacingRow;

typedef struct SilkSkirtHemFacingContext
{
	const SilkGeometryMesh *render_mesh;
	const SilkSkirtHemFacingRow *rows;
	size_t row_count;
	double center_z;
	SilkGeometryMesh *mesh;
} SilkSkirtHemFacingContext;

static int silk_skirt_build_hem_facing_rows(
	SilkSkirtHemFacingRow *rows,
	size_t row_count)
{
	size_t turn_index;

	if (rows == NULL || row_count != (size_t)SILK_SKIRT_HEM_TURN_COUNT)
		return 0;

	for (turn_index = 0u; turn_index < row_count; ++turn_index)
	{
		double v;
		double inset;
		double drop;
		double row_position;
		double fraction;
		size_t lower_row;

		if (!silk_skirt_get_hem_turn(turn_index, &v, &inset, &drop))
			return 0;
		row_position = v * (double)SILK_SKIRT_RENDER_ROWS;
		if (!isfinite(row_position) || row_position < 0.0)
			return 0;
		lower_row = (size_t)floor(row_position);
		if (lower_row >= (size_t)SILK_SKIRT_RENDER_ROWS)
		{
			lower_row = (size_t)SILK_SKIRT_RENDER_ROWS - 1u;
			fraction = 1.0;
		}
		else
			fraction = row_position - (double)lower_row;

		if (!isfinite(fraction) ||
			lower_row >= (size_t)SILK_SKIRT_RENDER_ROWS)
			return 0;
		rows[turn_index].v = v;
		rows[turn_index].inset = inset;
		rows[turn_index].drop = drop;
		rows[turn_index].fraction = fraction;
		rows[turn_index].lower_row = lower_row;
	}
	return 1;
}

static int silk_skirt_update_hem_facing_range(
	void *opaque,
	size_t begin,
	size_t end)
{
	SilkSkirtHemFacingContext *context = (SilkSkirtHemFacingContext *)opaque;
	const size_t stride = (size_t)SILK_SKIRT_RENDER_STRIDE;
	size_t vertex_index;

	if (context == NULL || context->render_mesh == NULL ||
		context->rows == NULL || context->mesh == NULL ||
		context->row_count != (size_t)SILK_SKIRT_HEM_TURN_COUNT ||
		end > (size_t)SILK_SKIRT_HEM_VERTEX_COUNT || begin > end)
		return 0;

	for (vertex_index = begin; vertex_index < end; ++vertex_index)
	{
		const size_t turn_index = vertex_index / stride;
		const size_t column = vertex_index % stride;
		const SilkSkirtHemFacingRow *hem_row;
		size_t source_a;
		size_t source_b;
		SilkVec3 a;
		SilkVec3 b;
		SilkVec3 normal_a;
		SilkVec3 normal_b;
		double dx;
		double dy;
		double dz;
		double x;
		double y;
		double z;
		double nx;
		double ny;
		double nz;
		double relative_z;
		double radial_squared;
		double radial;
		double radial_x;
		double radial_z;
		double turn;
		double normal_length_squared;
		double normal_length;
		double tangent_length_squared;
		double tangent_length;
		double depth;
		double down;
		SilkVec3 point;

		if (turn_index >= context->row_count)
			return 0;
		hem_row = &context->rows[turn_index];
		source_a = hem_row->lower_row * stride + column;
		source_b = source_a + stride;
		a = context->render_mesh->positions[source_a];
		b = context->render_mesh->positions[source_b];
		normal_a = context->render_mesh->normals[source_a];
		normal_b = context->render_mesh->normals[source_b];
		dx = (double)b.x - (double)a.x;
		dy = (double)b.y - (double)a.y;
		dz = (double)b.z - (double)a.z;
		x = (double)a.x + hem_row->fraction * dx;
		y = (double)a.y + hem_row->fraction * dy;
		z = (double)a.z + hem_row->fraction * dz;
		nx = (double)normal_a.x +
			hem_row->fraction * ((double)normal_b.x - (double)normal_a.x);
		ny = (double)normal_a.y +
			hem_row->fraction * ((double)normal_b.y - (double)normal_a.y);
		nz = (double)normal_a.z +
			hem_row->fraction * ((double)normal_b.z - (double)normal_a.z);
		relative_z = z - context->center_z;
		/*
		 * These vectors come from the fixed skirt render grid and finite float
		 * attributes. Their squared magnitudes remain within double range.
		 */
		radial_squared = x * x + relative_z * relative_z;
		radial = sqrt(radial_squared);

		if (!isfinite(x) || !isfinite(y) || !isfinite(z) ||
			!isfinite(dx) || !isfinite(dy) || !isfinite(dz) ||
			!isfinite(nx) || !isfinite(ny) || !isfinite(nz) ||
			!isfinite(radial_squared) || !isfinite(radial))
			return 0;
		if (radial <= 0.0)
			radial = 1.0;
		radial_x = x / radial;
		radial_z = relative_z / radial;
		turn = 0.72 * (1.0 - silk_skirt_hull_smoothstep(
			0.08, 0.68, nx * radial_x + nz * radial_z));
		nx += (radial_x - nx) * turn;
		ny *= 1.0 - turn;
		nz += (radial_z - nz) * turn;
		normal_length_squared = nx * nx + ny * ny + nz * nz;
		tangent_length_squared = dx * dx + dy * dy + dz * dz;
		normal_length = sqrt(normal_length_squared);
		tangent_length = sqrt(tangent_length_squared);
		if (!isfinite(normal_length_squared) ||
			!isfinite(tangent_length_squared) ||
			!isfinite(normal_length) || !isfinite(tangent_length))
			return 0;
		if (normal_length <= 0.0)
			normal_length = 1.0;
		if (tangent_length <= 0.0)
			tangent_length = 1.0;
		depth = hem_row->inset / normal_length;
		down = hem_row->drop / tangent_length;
		point.x = (float)(x - depth * nx - down * dx);
		point.y = (float)(y - depth * ny - down * dy);
		point.z = (float)(z - depth * nz - down * dz);
		if (!isfinite(turn) || !isfinite(depth) || !isfinite(down) ||
			!silk_math_is_finite_float(point.x) ||
			!silk_math_is_finite_float(point.y) ||
			!silk_math_is_finite_float(point.z))
			return 0;
		context->mesh->positions[vertex_index] = point;
		context->mesh->uvs[vertex_index * 2u + 1u] = (float)hem_row->v;
	}
	return 1;
}

static int silk_skirt_update_hem_facing_mesh(
	const SilkGeometryMesh *render_mesh,
	double center_z,
	SilkGeometryMesh *mesh)
{
	SilkSkirtHemFacingContext context;
	SilkSkirtHemFacingRow hem_facing_rows[SILK_SKIRT_HEM_TURN_COUNT];
	const size_t stride = (size_t)SILK_SKIRT_RENDER_STRIDE;
	size_t row_count;
	int stage_succeeded;

	if (render_mesh == NULL || render_mesh->positions == NULL ||
		render_mesh->normals == NULL ||
		render_mesh->vertex_count != (size_t)SILK_SKIRT_RENDER_VERTEX_COUNT ||
		!isfinite(center_z) ||
		mesh == NULL || mesh->positions == NULL || mesh->normals == NULL ||
		mesh->uvs == NULL || mesh->indices == NULL ||
		mesh->vertex_count != (size_t)SILK_SKIRT_HEM_VERTEX_COUNT ||
		mesh->index_count != (size_t)SILK_SKIRT_HEM_INDEX_COUNT ||
		stride == 0u || mesh->vertex_count % stride != 0u)
		return 0;

	row_count = mesh->vertex_count / stride;
	if (row_count != (size_t)SILK_SKIRT_HEM_TURN_COUNT)
		return 0;

	SILK_DEBUG_CPU_BEGIN(hem_facing_rows_timer);
	stage_succeeded = silk_skirt_build_hem_facing_rows(
		hem_facing_rows, row_count);
	SILK_DEBUG_CPU_END(hem_facing_rows_timer, "skirt.hem_facing.row_setup");
	if (!stage_succeeded)
		return 0;

	context.render_mesh = render_mesh;
	context.rows = hem_facing_rows;
	context.row_count = row_count;
	context.center_z = center_z;
	context.mesh = mesh;
	SILK_DEBUG_CPU_BEGIN(hem_facing_vertices_timer);
	stage_succeeded = silk_jobs_parallel_for(
		mesh->vertex_count, 64u,
		silk_skirt_update_hem_facing_range, &context);
	SILK_DEBUG_CPU_END(hem_facing_vertices_timer, "skirt.hem_facing.vertices");
	if (!stage_succeeded)
		return 0;

	SILK_DEBUG_CPU_BEGIN(hem_facing_normals_timer);
	stage_succeeded = silk_skirt_build_mesh_normals(mesh);
	SILK_DEBUG_CPU_END(hem_facing_normals_timer, "skirt.hem_facing.normals");
	if (!stage_succeeded)
		return 0;

	SILK_DEBUG_CPU_BEGIN(hem_facing_seam_timer);
	stage_succeeded = silk_skirt_close_mesh_normal_seam(
		mesh, (size_t)SILK_SKIRT_RENDER_COLUMNS,
		(size_t)SILK_SKIRT_HEM_ROWS);
	SILK_DEBUG_CPU_END(hem_facing_seam_timer, "skirt.hem_facing.seam");
	if (!stage_succeeded)
		return 0;

	SILK_DEBUG_CPU_BEGIN(hem_facing_bounds_timer);
	stage_succeeded = silk_skirt_build_mesh_bounds(mesh);
	SILK_DEBUG_CPU_END(hem_facing_bounds_timer, "skirt.hem_facing.bounds");
	if (!stage_succeeded)
		return 0;

	return 1;
}
static int silk_skirt_build_hem_facing_mesh(
	const SilkGeometryMesh *render_mesh,
	double center_z,
	SilkGeometryMesh *mesh)
{
	if (!silk_skirt_allocate_grid_mesh(
			mesh, (size_t)SILK_SKIRT_RENDER_COLUMNS,
			(size_t)SILK_SKIRT_HEM_ROWS, 1))
		return 0;
	if (!silk_skirt_update_hem_facing_mesh(render_mesh, center_z, mesh))
	{
		silk_geometry_destroy_mesh(mesh);
		return 0;
	}
	return 1;
}

static int silk_skirt_clone_geometry_mesh(
	const SilkGeometryMesh *source,
	SilkGeometryMesh *destination)
{
	if (source == NULL || destination == NULL ||
		!silk_skirt_geometry_mesh_is_empty(destination) ||
		source->positions == NULL || source->normals == NULL ||
		source->uvs == NULL || source->indices == NULL ||
		source->vertex_count == 0u || source->index_count == 0u ||
		source->vertex_count > SIZE_MAX / sizeof(*destination->positions) ||
		source->vertex_count > SIZE_MAX / sizeof(*destination->normals) ||
		source->vertex_count > SIZE_MAX / (2u * sizeof(*destination->uvs)) ||
		source->index_count > SIZE_MAX / sizeof(*destination->indices))
		return 0;

	destination->positions = (SilkVec3 *)malloc(source->vertex_count * sizeof(*destination->positions));
	destination->normals = (SilkVec3 *)malloc(source->vertex_count * sizeof(*destination->normals));
	destination->uvs = (float *)malloc(source->vertex_count * 2u * sizeof(*destination->uvs));
	destination->indices = (uint32_t *)malloc(source->index_count * sizeof(*destination->indices));
	if (destination->positions == NULL || destination->normals == NULL ||
		destination->uvs == NULL || destination->indices == NULL)
	{
		silk_geometry_destroy_mesh(destination);
		return 0;
	}
	memcpy(destination->positions, source->positions, source->vertex_count * sizeof(*destination->positions));
	memcpy(destination->normals, source->normals, source->vertex_count * sizeof(*destination->normals));
	memcpy(destination->uvs, source->uvs, source->vertex_count * 2u * sizeof(*destination->uvs));
	memcpy(destination->indices, source->indices, source->index_count * sizeof(*destination->indices));
	destination->vertex_count = source->vertex_count;
	destination->index_count = source->index_count;
	destination->bounds_center = source->bounds_center;
	destination->bounds_radius = source->bounds_radius;
	destination->side = source->side;
	return 1;
}

int silk_skirt_build_rest_geometry(
	const SilkProfileSet *profiles,
	const SilkSkirtCollisionHull *hull,
	SilkSkirtRestGeometry *result)
{
	SilkSkirtRestGeometry temporary = {0};
	const size_t render_count = (size_t)SILK_SKIRT_RENDER_VERTEX_COUNT;
	const size_t index_count = (size_t)SILK_SKIRT_RENDER_INDEX_COUNT;
	const size_t simulation_count = (size_t)SILK_SKIRT_SIMULATION_NODE_COUNT;
	const size_t stride = (size_t)SILK_SKIRT_RENDER_STRIDE;
	double minimum[3] = {DBL_MAX,DBL_MAX,DBL_MAX};
	double maximum[3] = {-DBL_MAX,-DBL_MAX,-DBL_MAX};
	double center[3];
	double radius_squared = 0.0;
	double radius;
	size_t row;
	size_t column;
	size_t vertex;
	size_t index_offset;

	if (profiles == NULL || profiles->initialized != 1 ||
		!silk_skirt_hull_is_usable(hull) ||
		!silk_skirt_rest_geometry_is_empty(result) ||
		render_count > SIZE_MAX / sizeof(*temporary.render_mesh.positions) ||
		render_count > SIZE_MAX / (2u * sizeof(*temporary.render_mesh.uvs)) ||
		index_count > SIZE_MAX / sizeof(*temporary.render_mesh.indices) ||
		simulation_count > SIZE_MAX / sizeof(*temporary.simulation_rest_positions) ||
		render_count > SIZE_MAX / (4u * sizeof(*temporary.render_node_ids)) ||
		render_count > SIZE_MAX / (4u * sizeof(*temporary.render_node_weights)))
		return 0;

	temporary.render_mesh.positions =
		(SilkVec3 *)malloc(render_count * sizeof(*temporary.render_mesh.positions));
	temporary.render_mesh.normals =
		(SilkVec3 *)malloc(render_count * sizeof(*temporary.render_mesh.normals));
	temporary.render_mesh.uvs =
		(float *)malloc(render_count * 2u * sizeof(*temporary.render_mesh.uvs));
	temporary.render_mesh.indices =
		(uint32_t *)malloc(index_count * sizeof(*temporary.render_mesh.indices));
	temporary.simulation_rest_positions =
		(SilkVec3 *)malloc(simulation_count * sizeof(*temporary.simulation_rest_positions));
	temporary.render_node_ids =
		(uint16_t *)malloc(render_count * 4u * sizeof(*temporary.render_node_ids));
	temporary.render_node_weights =
		(float *)malloc(render_count * 4u * sizeof(*temporary.render_node_weights));
	temporary.render_clearance =
		(float *)malloc(render_count * sizeof(*temporary.render_clearance));
	if (temporary.render_mesh.positions == NULL ||
		temporary.render_mesh.normals == NULL ||
		temporary.render_mesh.uvs == NULL ||
		temporary.render_mesh.indices == NULL ||
		temporary.simulation_rest_positions == NULL ||
		temporary.render_node_ids == NULL ||
		temporary.render_node_weights == NULL ||
		temporary.render_clearance == NULL)
		goto failure;

	temporary.render_mesh.vertex_count = render_count;
	temporary.render_mesh.index_count = index_count;
	temporary.render_vertex_count = render_count;
	temporary.simulation_node_count = simulation_count;

	for (row = 0u; row <= (size_t)SILK_SKIRT_RENDER_ROWS; ++row)
	{
		const double v = (double)row / (double)SILK_SKIRT_RENDER_ROWS;
		for (column = 0u; column <= (size_t)SILK_SKIRT_RENDER_COLUMNS; ++column)
		{
			const double u = (double)column / (double)SILK_SKIRT_RENDER_COLUMNS;
			SilkVec3 point;
			vertex = row * stride + column;
			if (!silk_skirt_sample_fitted_pleat_internal(profiles,hull,u,v,&point))
				goto failure;

			temporary.render_mesh.positions[vertex] = point;
			temporary.render_mesh.uvs[vertex * 2u] = (float)u;
			temporary.render_mesh.uvs[vertex * 2u + 1u] = (float)v;
			minimum[0] = fmin(minimum[0], (double)point.x);
			minimum[1] = fmin(minimum[1], (double)point.y);
			minimum[2] = fmin(minimum[2], (double)point.z);
			maximum[0] = fmax(maximum[0], (double)point.x);
			maximum[1] = fmax(maximum[1], (double)point.y);
			maximum[2] = fmax(maximum[2], (double)point.z);
		}
	}

	index_offset = 0u;
	for (row = 0u; row < (size_t)SILK_SKIRT_RENDER_ROWS; ++row)
		for (column = 0u; column < (size_t)SILK_SKIRT_RENDER_COLUMNS; ++column)
		{
			const uint32_t a = (uint32_t)(row * stride + column);
			const uint32_t b = a + (uint32_t)stride;
			temporary.render_mesh.indices[index_offset++] = a;
			temporary.render_mesh.indices[index_offset++] = a + 1u;
			temporary.render_mesh.indices[index_offset++] = b + 1u;
			temporary.render_mesh.indices[index_offset++] = a;
			temporary.render_mesh.indices[index_offset++] = b + 1u;
			temporary.render_mesh.indices[index_offset++] = b;
		}
	if (index_offset != index_count)
		goto failure;

	for (row = 0u; row <= (size_t)SILK_SKIRT_SIMULATION_ROWS; ++row)
		for (column = 0u; column < (size_t)SILK_SKIRT_SIMULATION_COLUMNS; ++column)
		{
			const size_t phase_index =
				column % (size_t)SILK_SKIRT_SIMULATION_PHASE_COUNT;
			const size_t sector =
				column / (size_t)SILK_SKIRT_SIMULATION_PHASE_COUNT;
			const double u = ((double)sector +
				silk_skirt_fold_rows[phase_index][0]) /
				(double)SILK_SKIRT_FOLD_SECTOR_COUNT;
			const double v = (double)row / (double)SILK_SKIRT_SIMULATION_ROWS;
			SilkVec3 point;
			const size_t node = silk_skirt_simulation_node(column,row);
			if (!silk_skirt_sample_fitted_pleat_internal(profiles,hull,u,v,&point))
				goto failure;
			temporary.simulation_rest_positions[node] = point;
		}

	center[0] = 0.5 * (minimum[0] + maximum[0]);
	center[1] = 0.5 * (minimum[1] + maximum[1]);
	center[2] = 0.5 * (minimum[2] + maximum[2]);
	for (vertex = 0u; vertex < render_count; ++vertex)
	{
		const SilkVec3 point = temporary.render_mesh.positions[vertex];
		const double dx = (double)point.x - center[0];
		const double dy = (double)point.y - center[1];
		const double dz = (double)point.z - center[2];
		const double distance_squared = dx * dx + dy * dy + dz * dz;
		if (!isfinite(distance_squared))
			goto failure;
		radius_squared = fmax(radius_squared, distance_squared);
	}
	radius = sqrt(radius_squared);
	if (!isfinite(radius) || radius > (double)FLT_MAX)
		goto failure;

	temporary.render_mesh.bounds_center.x = (float)center[0];
	temporary.render_mesh.bounds_center.y = (float)center[1];
	temporary.render_mesh.bounds_center.z = (float)center[2];
	temporary.render_mesh.bounds_radius = (float)radius;
	if ((double)temporary.render_mesh.bounds_radius < radius)
		temporary.render_mesh.bounds_radius =
			nextafterf(temporary.render_mesh.bounds_radius, INFINITY);

	if (!silk_skirt_build_mesh_normals(&temporary.render_mesh) ||
		!silk_skirt_close_mesh_normal_seam(
			&temporary.render_mesh, (size_t)SILK_SKIRT_RENDER_COLUMNS,
			(size_t)SILK_SKIRT_RENDER_ROWS) ||
		!silk_skirt_build_render_to_simulation_map(&temporary) ||
		!silk_skirt_build_waistband_mesh(
			profiles, hull, &temporary.render_mesh, &temporary.waistband_mesh) ||
		!silk_skirt_build_hem_facing_mesh(
			&temporary.render_mesh, hull->center_z, &temporary.hem_facing_mesh))
		goto failure;

	temporary.render_mesh.side = 0;
	temporary.initialized = 1;
	*result = temporary;
	return 1;

failure:
	silk_skirt_destroy_rest_geometry(&temporary);
	return 0;
}

void silk_skirt_destroy_rest_geometry(SilkSkirtRestGeometry *geometry)
{
	if (geometry == NULL)
		return;
	silk_geometry_destroy_mesh(&geometry->render_mesh);
	silk_geometry_destroy_mesh(&geometry->waistband_mesh);
	silk_geometry_destroy_mesh(&geometry->hem_facing_mesh);
	free(geometry->simulation_rest_positions);
	free(geometry->render_node_ids);
	free(geometry->render_node_weights);
	free(geometry->render_clearance);
	memset(geometry, 0, sizeof(*geometry));
}


/* ------------------------------------------------------------------------- */
/* CPU reference skirt drape simulation                                      */
/* ------------------------------------------------------------------------- */

#define SILK_SKIRT_SIMULATION_NEIGHBOR_COUNT 4u
#define SILK_SKIRT_SIMULATION_GUST_PERIOD 2.0
#define SILK_SKIRT_SIMULATION_GUST_ACTIVE_END 1.24
#define SILK_SKIRT_SIMULATION_GUST_SPEED 4.58
#define SILK_SKIRT_SIMULATION_GRAVITY (-7.15)
#define SILK_SKIRT_SIMULATION_AWAKE_DURATION 3.10

static int silk_skirt_is_finite_vec3(SilkVec3 value)
{
	return silk_math_is_finite_float(value.x) &&
		silk_math_is_finite_float(value.y) &&
		silk_math_is_finite_float(value.z);
}

static size_t silk_skirt_simulation_wrapped_node(int column, size_t row)
{
	const int column_count = (int)SILK_SKIRT_SIMULATION_COLUMNS;
	int wrapped = column % column_count;

	if (wrapped < 0)
		wrapped += column_count;
	return (size_t)row * (size_t)SILK_SKIRT_SIMULATION_COLUMNS +
		(size_t)wrapped;
}

static int silk_skirt_simulation_is_empty(const SilkSkirtSimulation *simulation)
{
	return simulation != NULL &&
		simulation->rest_geometry == NULL &&
		silk_skirt_geometry_mesh_is_empty(&simulation->render_mesh) &&
		silk_skirt_geometry_mesh_is_empty(&simulation->hem_facing_mesh) &&
		simulation->edge_shadow_rgba == NULL &&
		simulation->positions == NULL &&
		simulation->previous_positions == NULL &&
		simulation->calm_positions == NULL &&
		simulation->mobility == NULL &&
		simulation->hem == NULL &&
		simulation->clearance == NULL &&
		simulation->air_response == NULL &&
		simulation->air_speed == NULL &&
		simulation->flow_delay == NULL &&
		simulation->exposure == NULL &&
		simulation->neighbors == NULL &&
		simulation->edge_nodes == NULL &&
		simulation->edge_rest_lengths == NULL &&
		simulation->edge_stiffness == NULL &&
		simulation->edge_constraint_factors == NULL &&
		simulation->node_count == 0u &&
		simulation->edge_count == 0u &&
		simulation->last_gust_cycle == 0 &&
		simulation->wind_x == 0.0 &&
		simulation->wind_z == 0.0 &&
		simulation->awake == 0.0f &&
		simulation->dirty == 0 &&
		simulation->initialized == 0;
}

static int silk_skirt_simulation_is_valid(const SilkSkirtSimulation *simulation)
{
	const SilkSkirtRestGeometry *geometry;

	if (simulation == NULL || simulation->initialized != 1 ||
		simulation->rest_geometry == NULL ||
		simulation->positions == NULL ||
		simulation->previous_positions == NULL ||
		simulation->calm_positions == NULL ||
		simulation->mobility == NULL ||
		simulation->hem == NULL ||
		simulation->clearance == NULL ||
		simulation->air_response == NULL ||
		simulation->air_speed == NULL ||
		simulation->flow_delay == NULL ||
		simulation->exposure == NULL ||
		simulation->neighbors == NULL ||
		simulation->edge_nodes == NULL ||
		simulation->edge_rest_lengths == NULL ||
		simulation->edge_stiffness == NULL ||
		simulation->edge_constraint_factors == NULL ||
		simulation->render_mesh.positions == NULL ||
		simulation->render_mesh.normals == NULL ||
		simulation->render_mesh.uvs == NULL ||
		simulation->render_mesh.indices == NULL ||
		simulation->render_mesh.vertex_count != (size_t)SILK_SKIRT_RENDER_VERTEX_COUNT ||
		simulation->render_mesh.index_count != (size_t)SILK_SKIRT_RENDER_INDEX_COUNT ||
		simulation->hem_facing_mesh.positions == NULL ||
		simulation->hem_facing_mesh.normals == NULL ||
		simulation->hem_facing_mesh.uvs == NULL ||
		simulation->hem_facing_mesh.indices == NULL ||
		simulation->hem_facing_mesh.vertex_count != (size_t)SILK_SKIRT_HEM_VERTEX_COUNT ||
		simulation->hem_facing_mesh.index_count != (size_t)SILK_SKIRT_HEM_INDEX_COUNT ||
		simulation->edge_shadow_rgba == NULL ||
		simulation->node_count != (size_t)SILK_SKIRT_SIMULATION_NODE_COUNT ||
		simulation->edge_count != (size_t)SILK_SKIRT_SIMULATION_EDGE_COUNT ||
		!isfinite(simulation->awake) ||
		!isfinite(simulation->wind_x) || !isfinite(simulation->wind_z))
		return 0;

	geometry = simulation->rest_geometry;
	return geometry->initialized == 1 &&
		geometry->simulation_rest_positions != NULL &&
		geometry->simulation_node_count == simulation->node_count;
}


static int silk_skirt_collision_hull_broadphase_radius(
	const SilkSkirtCollisionHull *hull,
	double y,
	double effective_padding,
	double *radius_bound,
	size_t *sample_row,
	double *vertical_fraction);

static int silk_skirt_collide_render_vertex(
	const SilkSkirtCollisionHull *hull,
	double requested_padding,
	SilkVec3 *point)
{
	const double x = (double)point->x;
	const double y = (double)point->y;
	const double relative_z = (double)point->z - (double)hull->center_z;
	const double padding = requested_padding +
		((double)SILK_SKIRT_SEAM_THICKNESS - requested_padding) *
		silk_skirt_hull_waist_fit(y);
	const double radius_squared = x * x + relative_z * relative_z;
	double broadphase_radius;
	double vertical_fraction;
	double radial;
	double target_radius;
	double target_radius_squared;
	double target_radius_slack;
	size_t sample_row;
	float support_radius;

	if (!isfinite(y) || !isfinite(padding) || !isfinite(radius_squared) ||
		!silk_skirt_collision_hull_broadphase_radius(
			hull, y, padding, &broadphase_radius, &sample_row, &vertical_fraction) ||
		!isfinite(broadphase_radius * broadphase_radius))
		return 0;

	/*
	 * The broadphase already maps y to the two adjacent hull rows. Reuse that
	 * exact row/fraction pair in the narrow-phase sampler instead of repeating
	 * the same vertical normalization and floor operation for every candidate.
	 * Definite misses still skip atan2 and bilinear interpolation entirely.
	 */
	if (radius_squared >= broadphase_radius * broadphase_radius)
		return silk_math_is_finite_float(point->x) &&
			silk_math_is_finite_float(point->y) &&
			silk_math_is_finite_float(point->z);

	if (!silk_skirt_sample_collision_hull_at_vertical(
			hull, point->x, point->y, point->z, 0,
			sample_row, vertical_fraction, &support_radius))
		return 0;
	target_radius = (double)support_radius + padding;
	target_radius_squared = target_radius * target_radius;
	target_radius_slack = 32.0 * DBL_EPSILON *
		fmax(radius_squared, target_radius_squared);
	if (!isfinite(target_radius) || target_radius < 0.0 ||
		!isfinite(target_radius_squared) || !isfinite(target_radius_slack))
		return 0;

	/*
	 * Most broadphase candidates are still outside the exact sampled support.
	 * Compare squared radii first and pay for sqrt only when projection may be
	 * required. The small relative guard keeps near-boundary values on the
	 * original sqrt-based decision path despite double rounding.
	 */
	if (radius_squared < target_radius_squared ||
		radius_squared - target_radius_squared <= target_radius_slack)
	{
		radial = sqrt(radius_squared);
		if (!isfinite(radial))
			return 0;
		if (radial < target_radius && radial > 1.0e-6)
		{
			const double scale = target_radius / radial;
			point->x = (float)(x * scale);
			point->z = (float)((double)hull->center_z + relative_z * scale);
		}
	}
	return silk_math_is_finite_float(point->x) &&
		silk_math_is_finite_float(point->y) &&
		silk_math_is_finite_float(point->z);
}

typedef struct SilkSkirtSeparatePanelsContext
{
	SilkSkirtSimulation *simulation;
	const SilkSkirtCollisionHull *hull;
	const double *hem_angles;
	const double *waist_angles;
} SilkSkirtSeparatePanelsContext;

static int silk_skirt_separate_panels_column_range(
	void *opaque,
	size_t begin,
	size_t end)
{
	SilkSkirtSeparatePanelsContext *context =
		(SilkSkirtSeparatePanelsContext *)opaque;
	const size_t rows = (size_t)SILK_SKIRT_RENDER_ROWS;
	const size_t stride = (size_t)SILK_SKIRT_RENDER_STRIDE;
	const size_t columns = (size_t)SILK_SKIRT_RENDER_COLUMNS;
	size_t column;

	if (context == NULL || context->simulation == NULL || context->hull == NULL ||
		context->hem_angles == NULL || context->waist_angles == NULL ||
		end > columns + 1u || begin > end)
		return 0;

	for (column = begin; column < end; ++column)
	{
		const size_t seam_index = rows * stride + column;
		const SilkVec3 rest_seam =
			context->simulation->rest_geometry->render_mesh.positions[seam_index];
		SilkVec3 *seam = &context->simulation->render_mesh.positions[seam_index];
		const double seam_y = (double)rest_seam.y;
		double ceiling = seam_y - 0.003;
		size_t row;

		*seam = rest_seam;
		for (row = rows; row > 0u; --row)
		{
			const size_t vertex_index = (row - 1u) * stride + column;
			SilkVec3 *point = &context->simulation->render_mesh.positions[vertex_index];
			const double y = fmin((double)point->y, ceiling);
			const double weight = silk_skirt_hull_smoothstep(2.96, seam_y, y);
			const double hem_angle = context->hem_angles[column];
			const double angle = hem_angle +
				(context->waist_angles[column] - hem_angle) * weight;
			const double radial_x = (double)point->x;
			const double radial_z = (double)point->z - context->hull->center_z;
			const double radial_squared = radial_x * radial_x + radial_z * radial_z;
			double radial = sqrt(radial_squared);
			double x;
			double z;

			if (!isfinite(y) || !isfinite(weight) || !isfinite(angle) ||
				!isfinite(radial_squared) || !isfinite(radial))
				return 0;
			if (radial <= 1.0e-6)
			{
				const SilkVec3 rest_point =
					context->simulation->rest_geometry->render_mesh.positions[vertex_index];
				const double rest_radial = hypot(
					(double)rest_point.x,
					(double)rest_point.z - context->hull->center_z);
				if (!silk_skirt_is_finite_vec3(rest_point) ||
					!isfinite(rest_radial) || rest_radial <= 1.0e-6)
					return 0;
				radial = rest_radial;
			}
			x = sin(angle) * radial;
			z = context->hull->center_z + cos(angle) * radial;
			if (!isfinite(x) || !isfinite(z) ||
				fabs(x) > (double)FLT_MAX || fabs(y) > (double)FLT_MAX ||
				fabs(z) > (double)FLT_MAX)
				return 0;
			point->x = (float)x;
			point->y = (float)y;
			point->z = (float)z;
			if (!silk_skirt_collide_render_vertex(
					context->hull,
					0.016 + (double)context->simulation->rest_geometry->render_clearance[vertex_index],
					point))
				return 0;
			ceiling = y - 0.003;
		}
	}
	return 1;
}

static int silk_skirt_separate_panels(
	SilkSkirtSimulation *simulation,
	const SilkSkirtCollisionHull *hull)
{
	const size_t columns = (size_t)SILK_SKIRT_RENDER_COLUMNS;
	const size_t rows = (size_t)SILK_SKIRT_RENDER_ROWS;
	const size_t stride = (size_t)SILK_SKIRT_RENDER_STRIDE;
	double hem_angles[SILK_SKIRT_RENDER_STRIDE];
	double waist_angles[SILK_SKIRT_RENDER_STRIDE];
	size_t column;
	size_t pass;
	SILK_DEBUG_CPU_BEGIN(skirt_panel_angle_setup_timer);
	for (column = 0u; column <= columns; ++column)
	{
		const size_t waist_index = rows * stride + column;
		const SilkVec3 waist = simulation->rest_geometry->render_mesh.positions[waist_index];
		const double angle = atan2((double)waist.x, (double)waist.z - hull->center_z);
		const double column_reference_angle = (double)column / (double)columns * SILK_SKIRT_HULL_TAU;
		waist_angles[column] = angle + SILK_SKIRT_HULL_TAU *
			round((column_reference_angle - angle) / SILK_SKIRT_HULL_TAU);
		if (!isfinite(waist_angles[column]))
			return 0;
	}
	for (column = 0u; column < columns; ++column)
	{
		const SilkVec3 point = simulation->render_mesh.positions[column];
		const double angle = atan2((double)point.x, (double)point.z - hull->center_z);
		hem_angles[column] = angle + SILK_SKIRT_HULL_TAU *
			round((waist_angles[column] - angle) / SILK_SKIRT_HULL_TAU);
		if (!isfinite(hem_angles[column]))
			return 0;
	}
	SILK_DEBUG_CPU_END(skirt_panel_angle_setup_timer, "skirt.panel_separation.angle_setup");
	SILK_DEBUG_CPU_BEGIN(skirt_panel_pairwise_timer);
	for (pass = 0u; pass < 6u; ++pass)
		for (column = 0u; column < columns; ++column)
		{
			const size_t next = column + 1u == columns ? 0u : column + 1u;
			const double turn = next == 0u ? SILK_SKIRT_HULL_TAU : 0.0;
			const double space = 0.24 *
				(waist_angles[column + 1u] - waist_angles[column]);
			const double overlap = space -
				(hem_angles[next] + turn - hem_angles[column]);
			if (!isfinite(space) || !isfinite(overlap))
				return 0;
			if (overlap > 0.0)
			{
				hem_angles[column] -= overlap * 0.5;
				hem_angles[next] += overlap * 0.5;
			}
		}
	SILK_DEBUG_CPU_END(skirt_panel_pairwise_timer, "skirt.panel_separation.pairwise");
	SILK_DEBUG_CPU_BEGIN(skirt_panel_pava_timer);
	{
		/*
		 * Convert the cyclic hem angles into a monotone sequence with a small
		 * minimum gap. The previous one-pass clamp could reject a valid drag
		 * after a local fold inverted several adjacent hem samples: once an
		 * early sample was pushed forward, a later sample could have lower >
		 * upper. Pool-adjacent-violators projects the whole sequence instead
		 * of turning a recoverable local inversion into a fatal mesh failure.
		 */
		const double start = hem_angles[0];
		const double end = start + SILK_SKIRT_HULL_TAU;
		/*
		 * This minimum gap constrains the hem-angle control sequence only.
		 * The later per-vertex height-dependent twist blends each sample with
		 * its own waist angle, so final render-row gaps need not remain 0.0007.
		 * The render mesh regression checks cyclic order, not this control gap.
		 */
		const double minimum_gap = 0.0007;
		const double maximum_value = end - (double)columns * minimum_gap;
		double block_sum[SILK_SKIRT_RENDER_STRIDE];
		size_t block_count[SILK_SKIRT_RENDER_STRIDE];
		size_t block_first[SILK_SKIRT_RENDER_STRIDE];
		size_t block_total = 0u;

		if (!isfinite(start) || !isfinite(end) ||
			!isfinite(maximum_value) || maximum_value <= start)
			return 0;

		for (column = 1u; column < columns; ++column)
		{
			double value = hem_angles[column] - (double)column * minimum_gap;

			if (!isfinite(value))
				return 0;
			value = fmax(start, fmin(maximum_value, value));
			block_sum[block_total] = value;
			block_count[block_total] = 1u;
			block_first[block_total] = column;
			++block_total;

			while (block_total > 1u)
			{
				const size_t previous = block_total - 2u;
				const size_t current = block_total - 1u;
				const double previous_mean =
					block_sum[previous] / (double)block_count[previous];
				const double current_mean =
					block_sum[current] / (double)block_count[current];

				if (previous_mean <= current_mean)
					break;
				block_sum[previous] += block_sum[current];
				block_count[previous] += block_count[current];
				block_total = current;
			}
		}

		for (column = 0u; column < block_total; ++column)
		{
			const double mean = block_sum[column] / (double)block_count[column];
			size_t sample;
			for (sample = 0u; sample < block_count[column]; ++sample)
			{
				const size_t index = block_first[column] + sample;
				hem_angles[index] = mean + (double)index * minimum_gap;
			}
		}
		hem_angles[0] = start;
		hem_angles[columns] = end;
	}
	SILK_DEBUG_CPU_END(skirt_panel_pava_timer, "skirt.panel_separation.pava");
	{
		SilkSkirtSeparatePanelsContext context;
		int succeeded;
		context.simulation = simulation;
		context.hull = hull;
		context.hem_angles = hem_angles;
		context.waist_angles = waist_angles;
		SILK_DEBUG_CPU_BEGIN(skirt_panel_columns_timer);
		succeeded = silk_jobs_parallel_for(
			columns + 1u, 16u,
			silk_skirt_separate_panels_column_range, &context);
		SILK_DEBUG_CPU_END(skirt_panel_columns_timer, "skirt.panel_separation.columns");
		return succeeded;
	}
}

static int silk_skirt_update_edge_shadow(
	const SilkGeometryMesh *mesh,
	uint8_t *pixels)
{
	double edge_height[SILK_SKIRT_EDGE_SHADOW_BIN_COUNT];
	double edge_radius[SILK_SKIRT_EDGE_SHADOW_BIN_COUNT];
	const size_t columns = (size_t)SILK_SKIRT_RENDER_COLUMNS;
	size_t column;
	size_t bin;
	if (mesh == NULL || pixels == NULL || mesh->positions == NULL ||
		mesh->vertex_count != (size_t)SILK_SKIRT_RENDER_VERTEX_COUNT)
		return 0;
	for (bin = 0u; bin < (size_t)SILK_SKIRT_EDGE_SHADOW_BIN_COUNT; ++bin)
	{
		edge_height[bin] = INFINITY;
		edge_radius[bin] = 0.0;
	}
	for (column = 0u; column < columns; ++column)
	{
		const SilkVec3 a_point = mesh->positions[column];
		const SilkVec3 b_point = mesh->positions[column + 1u];
		const double a = atan2((double)a_point.x,
			(double)a_point.z - (double)SILK_SKIRT_HULL_CENTER_Z) /
			SILK_SKIRT_HULL_TAU * (double)SILK_SKIRT_EDGE_SHADOW_BIN_COUNT;
		double b = atan2((double)b_point.x,
			(double)b_point.z - (double)SILK_SKIRT_HULL_CENTER_Z) /
			SILK_SKIRT_HULL_TAU * (double)SILK_SKIRT_EDGE_SHADOW_BIN_COUNT;
		const double dx = (double)b_point.x - (double)a_point.x;
		const double dy = (double)b_point.y - (double)a_point.y;
		const double dz = (double)b_point.z - (double)a_point.z;
		int first, last, sample;
		if (!silk_math_is_finite_float(a_point.x) ||
			!silk_math_is_finite_float(a_point.y) ||
			!silk_math_is_finite_float(a_point.z) ||
			!silk_math_is_finite_float(b_point.x) ||
			!silk_math_is_finite_float(b_point.y) ||
			!silk_math_is_finite_float(b_point.z) ||
			!isfinite(a) || !isfinite(b) ||
			!isfinite(dx) || !isfinite(dy) || !isfinite(dz))
			return 0;
		if (b - a > (double)SILK_SKIRT_EDGE_SHADOW_BIN_COUNT * 0.5)
			b -= (double)SILK_SKIRT_EDGE_SHADOW_BIN_COUNT;
		if (b - a < -(double)SILK_SKIRT_EDGE_SHADOW_BIN_COUNT * 0.5)
			b += (double)SILK_SKIRT_EDGE_SHADOW_BIN_COUNT;
		first = (int)ceil(fmin(a, b) - 0.5);
		last = (int)floor(fmax(a, b) - 0.5);
		for (sample = first; sample <= last; ++sample)
		{
			const double denominator = b - a;
			const double t = ((double)sample + 0.5 - a) /
				(denominator != 0.0 ? denominator : 1.0);
			const int wrapped = (sample % (int)SILK_SKIRT_EDGE_SHADOW_BIN_COUNT +
				(int)SILK_SKIRT_EDGE_SHADOW_BIN_COUNT) %
				(int)SILK_SKIRT_EDGE_SHADOW_BIN_COUNT;
			const size_t offset = (size_t)wrapped;
			const double height = (double)a_point.y + dy * t;
			const double x = (double)a_point.x + dx * t;
			const double z = (double)a_point.z + dz * t;
			const double radius = hypot(x, z - (double)SILK_SKIRT_HULL_CENTER_Z);
			if (!isfinite(t) || !isfinite(height) || !isfinite(radius) || radius < 0.0)
				return 0;
			if (height < edge_height[offset])
			{
				edge_height[offset] = height;
				edge_radius[offset] = radius;
			}
		}
	}
	for (bin = 0u; bin < (size_t)SILK_SKIRT_EDGE_SHADOW_BIN_COUNT; ++bin)
	{
		const double height_value = fmax(0.0, fmin(1.0, (edge_height[bin] - 2.1) / 1.9));
		const double radius_value = fmax(0.0, fmin(1.0, edge_radius[bin] / 1.95));
		const size_t offset = bin * 4u;
		pixels[offset] = (uint8_t)(255.0 * height_value);
		pixels[offset + 1u] = (uint8_t)(255.0 * radius_value);
		pixels[offset + 2u] = 0u;
		pixels[offset + 3u] = 255u;
	}
	return 1;
}

typedef struct SilkSkirtRenderFlushContext
{
	SilkSkirtSimulation *simulation;
	const SilkSkirtRestGeometry *geometry;
} SilkSkirtRenderFlushContext;

static int silk_skirt_flush_render_range(void *opaque, size_t begin, size_t end)
{
	SilkSkirtRenderFlushContext *context = (SilkSkirtRenderFlushContext *)opaque;
	const size_t corner_count = (size_t)SILK_SKIRT_RENDER_MAP_CORNER_COUNT;
	size_t vertex_index;

	if (context == NULL || context->simulation == NULL || context->geometry == NULL ||
		context->geometry->render_node_ids == NULL ||
		context->geometry->render_node_weights == NULL ||
		end > (size_t)SILK_SKIRT_RENDER_VERTEX_COUNT || begin > end)
		return 0;

	for (vertex_index = begin; vertex_index < end; ++vertex_index)
	{
		const SilkVec3 rest_point = context->geometry->render_mesh.positions[vertex_index];
		double x = (double)rest_point.x;
		double y = (double)rest_point.y;
		double z = (double)rest_point.z;
		size_t corner;

		for (corner = 0u; corner < corner_count; ++corner)
		{
			const size_t map_index = vertex_index * corner_count + corner;
			const size_t node = (size_t)context->geometry->render_node_ids[map_index];
			const double weight =
				(double)context->geometry->render_node_weights[map_index];
			SilkVec3 current;
			SilkVec3 rest;

			if (node >= context->simulation->node_count ||
				!isfinite(weight) || weight < 0.0)
				return 0;
			current = context->simulation->positions[node];
			rest = context->geometry->simulation_rest_positions[node];
			if (!silk_math_is_finite_float(current.x) ||
				!silk_math_is_finite_float(current.y) ||
				!silk_math_is_finite_float(current.z) ||
				!silk_math_is_finite_float(rest.x) ||
				!silk_math_is_finite_float(rest.y) ||
				!silk_math_is_finite_float(rest.z))
				return 0;
			x += ((double)current.x - (double)rest.x) * weight;
			y += ((double)current.y - (double)rest.y) * weight;
			z += ((double)current.z - (double)rest.z) * weight;
		}
		if (!isfinite(x) || !isfinite(y) || !isfinite(z) ||
			fabs(x) > (double)FLT_MAX || fabs(y) > (double)FLT_MAX ||
			fabs(z) > (double)FLT_MAX)
			return 0;
		context->simulation->render_mesh.positions[vertex_index] =
			(SilkVec3){(float)x, (float)y, (float)z};
	}
	return 1;
}

int silk_skirt_flush_render_mesh(
	SilkSkirtSimulation *simulation,
	const SilkSkirtCollisionHull *hull)
{
	const SilkSkirtRestGeometry *geometry;
	const size_t vertex_count = (size_t)SILK_SKIRT_RENDER_VERTEX_COUNT;
	int stage_succeeded;

	if (!silk_skirt_simulation_is_valid(simulation) ||
		!silk_skirt_hull_is_usable(hull) ||
		simulation->rest_geometry->render_node_ids == NULL ||
		simulation->rest_geometry->render_node_weights == NULL ||
		simulation->rest_geometry->render_clearance == NULL)
	{
		SILK_DEBUG_LOG("skirt render flush failed: simulation/hull/mapping precondition.\n");
		return 0;
	}
	if (simulation->dirty == 0)
		return 1;
	geometry = simulation->rest_geometry;
	{
		SilkSkirtRenderFlushContext context;
		context.simulation = simulation;
		context.geometry = geometry;
		SILK_DEBUG_CPU_BEGIN(skirt_render_flush_mapping_timer);
		stage_succeeded = silk_jobs_parallel_for(
			vertex_count, 256u, silk_skirt_flush_render_range, &context);
		SILK_DEBUG_CPU_END(skirt_render_flush_mapping_timer, "skirt.render_flush.mapping");
		if (!stage_succeeded)
		{
			SILK_DEBUG_LOG("skirt render flush failed: render-to-simulation mapping range.\n");
			return 0;
		}
	}
	SILK_DEBUG_CPU_BEGIN(skirt_render_flush_panel_separation_timer);
	stage_succeeded = silk_skirt_separate_panels(simulation, hull);
	SILK_DEBUG_CPU_END(skirt_render_flush_panel_separation_timer, "skirt.render_flush.panel_separation");
	if (!stage_succeeded)
	{
		SILK_DEBUG_LOG("skirt render flush failed: panel separation / angular ordering.\n");
		return 0;
	}
	SILK_DEBUG_CPU_BEGIN(skirt_render_flush_normals_timer);
	stage_succeeded = silk_skirt_build_mesh_normals(&simulation->render_mesh);
	SILK_DEBUG_CPU_END(skirt_render_flush_normals_timer, "skirt.render_flush.normals");
	if (!stage_succeeded)
	{
		SILK_DEBUG_LOG("skirt render flush failed: outer mesh normals.\n");
		return 0;
	}
	SILK_DEBUG_CPU_BEGIN(skirt_render_flush_normal_seam_timer);
	stage_succeeded = silk_skirt_close_mesh_normal_seam(
		&simulation->render_mesh,
		(size_t)SILK_SKIRT_RENDER_COLUMNS,
		(size_t)SILK_SKIRT_RENDER_ROWS);
	SILK_DEBUG_CPU_END(skirt_render_flush_normal_seam_timer, "skirt.render_flush.normal_seam");
	if (!stage_succeeded)
	{
		SILK_DEBUG_LOG("skirt render flush failed: outer mesh normal seam.\n");
		return 0;
	}
	SILK_DEBUG_CPU_BEGIN(skirt_render_flush_bounds_timer);
	stage_succeeded = silk_skirt_build_mesh_bounds(&simulation->render_mesh);
	SILK_DEBUG_CPU_END(skirt_render_flush_bounds_timer, "skirt.render_flush.bounds");
	if (!stage_succeeded)
	{
		SILK_DEBUG_LOG("skirt render flush failed: outer mesh bounds.\n");
		return 0;
	}
	SILK_DEBUG_CPU_BEGIN(skirt_render_flush_hem_facing_timer);
	stage_succeeded = silk_skirt_update_hem_facing_mesh(
		&simulation->render_mesh, hull->center_z, &simulation->hem_facing_mesh);
	SILK_DEBUG_CPU_END(skirt_render_flush_hem_facing_timer, "skirt.render_flush.hem_facing");
	if (!stage_succeeded)
	{
		SILK_DEBUG_LOG("skirt render flush failed: hem-facing mesh regeneration.\n");
		return 0;
	}
	SILK_DEBUG_CPU_BEGIN(skirt_render_flush_edge_shadow_timer);
	stage_succeeded = silk_skirt_update_edge_shadow(&simulation->render_mesh, simulation->edge_shadow_rgba);
	SILK_DEBUG_CPU_END(skirt_render_flush_edge_shadow_timer, "skirt.render_flush.edge_shadow");
	if (!stage_succeeded)
	{
		SILK_DEBUG_LOG("skirt render flush failed: hem edge-shadow profile.\n");
		return 0;
	}
	simulation->dirty = 0;
	return 1;
}
static int silk_skirt_simulation_add_link(
	SilkSkirtSimulation *simulation,
	size_t *edge_cursor,
	size_t node_a,
	size_t node_b,
	float stiffness)
{
	const SilkVec3 *rest;
	SilkVec3 a;
	SilkVec3 b;
	double dx;
	double dy;
	double dz;
	double length;
	double mobility_sum;
	double constraint_factor;
	size_t offset;
	float rest_length;

	if (*edge_cursor >= simulation->edge_count ||
		node_a >= simulation->node_count || node_b >= simulation->node_count ||
		node_a > (size_t)UINT16_MAX || node_b > (size_t)UINT16_MAX ||
		!silk_math_is_finite_float(stiffness) || stiffness < 0.0f)
		return 0;

	rest = simulation->rest_geometry->simulation_rest_positions;
	a = rest[node_a];
	b = rest[node_b];
	dx = (double)b.x - (double)a.x;
	dy = (double)b.y - (double)a.y;
	dz = (double)b.z - (double)a.z;
	length = hypot(hypot(dx, dy), dz);
	offset = *edge_cursor * 2u;
	rest_length = (float)length;
	mobility_sum =
		(double)simulation->mobility[node_a] +
		(double)simulation->mobility[node_b];
	constraint_factor = mobility_sum > 0.0 ?
		(double)stiffness / mobility_sum : 0.0;

	if (!isfinite(length) || length <= 0.0 ||
		!silk_math_is_finite_float(rest_length) || rest_length <= 0.0f ||
		!isfinite(mobility_sum) || mobility_sum < 0.0 ||
		!isfinite(constraint_factor) || constraint_factor < 0.0)
		return 0;

	simulation->edge_nodes[offset] = (uint16_t)node_a;
	simulation->edge_nodes[offset + 1u] = (uint16_t)node_b;
	simulation->edge_rest_lengths[*edge_cursor] = rest_length;
	simulation->edge_stiffness[*edge_cursor] = stiffness;
	simulation->edge_constraint_factors[*edge_cursor] = constraint_factor;
	++*edge_cursor;
	return 1;
}

static int silk_skirt_simulation_update_air(
	SilkSkirtSimulation *simulation,
	double wind_time,
	float wind_strength,
	int *windy)
{
	const double period = (double)SILK_SKIRT_SIMULATION_GUST_PERIOD;
	double phase;
	double cycle_value;
	int64_t cycle;
	double peak = 0.0;
	size_t column;

	if (simulation == NULL || windy == NULL ||
		!isfinite(wind_time) || wind_time < 0.0 ||
		wind_time >= (double)INT64_MAX * period ||
		!silk_math_is_finite_float(wind_strength) || wind_strength < 0.0f)
		return 0;

	*windy = 0;
	phase = fmod(wind_time, period);
	if (wind_strength == 0.0f ||
		phase > (double)SILK_SKIRT_SIMULATION_GUST_ACTIVE_END)
		return 1;

	cycle_value = floor(wind_time / period);
	if (!isfinite(cycle_value) ||
		cycle_value < 0.0 || cycle_value > (double)INT64_MAX)
		return 0;
	cycle = (int64_t)cycle_value;

	if (cycle != simulation->last_gust_cycle)
	{
		const SilkVec3 *rest =
			simulation->rest_geometry->simulation_rest_positions;
		const double heading = 0.43 +
			0.49 * sin((double)cycle * 2.39) +
			0.14 * sin((double)cycle * 0.81);

		simulation->last_gust_cycle = cycle;
		simulation->wind_x = cos(heading);
		simulation->wind_z = sin(heading);
		if (!isfinite(simulation->wind_x) || !isfinite(simulation->wind_z))
			return 0;

		for (column = 0u;
			column < (size_t)SILK_SKIRT_SIMULATION_COLUMNS;
			++column)
		{
			const double x = (double)rest[column].x;
			const double z = (double)rest[column].z -
				(double)SILK_SKIRT_HULL_CENTER_Z;
			const double radial_length = hypot(x, z);
			double along;
			double flow_delay;
			double exposure;
			float stored_delay;
			float stored_exposure;

			if (!isfinite(radial_length) || radial_length <= 1.0e-8)
				return 0;
			along = simulation->wind_x * x + simulation->wind_z * z;
			flow_delay = 0.09 * (along + 1.25);
			exposure = 0.81 - 0.19 * along / radial_length;
			stored_delay = (float)flow_delay;
			stored_exposure = (float)exposure;
			if (!isfinite(flow_delay) || !isfinite(exposure) ||
				!silk_math_is_finite_float(stored_delay) ||
				!silk_math_is_finite_float(stored_exposure))
				return 0;
			simulation->flow_delay[column] = stored_delay;
			simulation->exposure[column] = stored_exposure;
		}
	}

	for (column = 0u;
		column < (size_t)SILK_SKIRT_SIMULATION_COLUMNS;
		++column)
	{
		const double t = phase - (double)simulation->flow_delay[column];
		const double envelope =
			silk_skirt_hull_smoothstep(0.0, 0.20, t) *
			(1.0 - silk_skirt_hull_smoothstep(0.51, 0.94, t));
		const double variation =
			1.0 + 0.115 * sin(
				4.9 * t + 0.65 * cos(
					(double)column /
					(double)SILK_SKIRT_SIMULATION_COLUMNS *
					SILK_SKIRT_HULL_TAU)) +
			0.055 * sin(
				8.3 * t + (double)column /
				(double)SILK_SKIRT_SIMULATION_COLUMNS *
				SILK_SKIRT_HULL_TAU * 2.0);
		const double speed =
			((double)SILK_SKIRT_SIMULATION_GUST_SPEED +
			0.12 * sin((double)cycle * 1.37)) *
			(double)wind_strength * envelope * variation *
			(double)simulation->exposure[column];
		const float stored_speed = (float)speed;

		if (!isfinite(speed) ||
			!silk_math_is_finite_float(stored_speed))
			return 0;
		simulation->air_speed[column] = stored_speed;
		peak = fmax(peak, (double)stored_speed);
	}
	*windy = peak > 0.00001;
	return 1;
}

static int silk_skirt_collision_hull_broadphase_radius(
	const SilkSkirtCollisionHull *hull,
	double y,
	double effective_padding,
	double *radius_bound,
	size_t *sample_row,
	double *vertical_fraction)
{
	double vertical;
	size_t row;
	double maximum_support;
	double bound;

	if (hull == NULL || radius_bound == NULL ||
		hull->row_max_radius == NULL ||
		!isfinite(y) || !isfinite(effective_padding) ||
		effective_padding < 0.0)
	{
		return 0;
	}

	vertical = (y - (double)SILK_SKIRT_HULL_MIN_Y) /
		((double)SILK_SKIRT_HULL_MAX_Y - (double)SILK_SKIRT_HULL_MIN_Y) *
		(double)SILK_SKIRT_HULL_ROWS;
	if (vertical < 0.0)
		vertical = 0.0;
	else if (vertical > (double)SILK_SKIRT_HULL_ROWS - 0.00001)
		vertical = (double)SILK_SKIRT_HULL_ROWS - 0.00001;
	if (!isfinite(vertical))
		return 0;

	row = (size_t)floor(vertical);
	if (row >= (size_t)SILK_SKIRT_HULL_ROWS)
		return 0;
	maximum_support = fmax(
		(double)hull->row_max_radius[row],
		(double)hull->row_max_radius[row + 1u]);
	bound = maximum_support + effective_padding;
	if (!isfinite(maximum_support) || maximum_support < 0.0 ||
		!isfinite(bound) || bound <= 0.0)
	{
		return 0;
	}

	*radius_bound = bound;
	if (sample_row != NULL)
		*sample_row = row;
	if (vertical_fraction != NULL)
		*vertical_fraction = vertical - (double)row;
	return 1;
}


static int silk_skirt_simulation_collide_node(
	SilkSkirtSimulation *simulation,
	const SilkSkirtCollisionHull *hull,
	size_t node,
	double padding)
{
	SilkVec3 *position = &simulation->positions[node];
	const double x = (double)position->x;
	const double radial_z =
		(double)position->z - (double)hull->center_z;
	const double radius_squared = x * x + radial_z * radial_z;
	const double y = (double)position->y;
	const double fitted = silk_skirt_hull_waist_fit(y);
	const double effective_padding =
		padding + ((double)SILK_SKIRT_SEAM_THICKNESS - padding) * fitted;
	double broadphase_radius;
	double vertical_fraction;
	double radius;
	float hull_radius;
	double target_radius;
	double scale;
	size_t sample_row;

	if (!isfinite(radius_squared) || !isfinite(effective_padding) ||
		!silk_skirt_collision_hull_broadphase_radius(
			hull, y, effective_padding,
			&broadphase_radius, &sample_row, &vertical_fraction))
	{
		return 0;
	}

	/*
	 * A bilinear radius sample cannot exceed the largest support value in
	 * either interpolated height row. Reuse the broadphase row/fraction for
	 * the exact sample so the candidate path does not repeat y normalization.
	 */
	if (radius_squared >= broadphase_radius * broadphase_radius)
		return 1;

	radius = sqrt(radius_squared);
	if (!isfinite(radius) ||
		!silk_skirt_sample_collision_hull_at_vertical(
			hull, position->x, position->y, position->z, 0,
			sample_row, vertical_fraction, &hull_radius))
		return 0;

	target_radius = (double)hull_radius + effective_padding;
	if (!isfinite(target_radius) || target_radius <= 0.0)
		return 0;

	if (radius < target_radius && radius > 1.0e-6)
	{
		scale = target_radius / radius;
		position->x = (float)(x * scale);
		position->z = (float)(
			(double)hull->center_z + radial_z * scale);
		if (!silk_math_is_finite_float(position->x) ||
			!silk_math_is_finite_float(position->z))
			return 0;
	}
	return 1;
}

typedef struct SilkSkirtCollisionRangeContext
{
	SilkSkirtSimulation *simulation;
	const SilkSkirtCollisionHull *hull;
} SilkSkirtCollisionRangeContext;

static int silk_skirt_simulation_collide_range(
	void *opaque,
	size_t begin,
	size_t end)
{
	SilkSkirtCollisionRangeContext *context =
		(SilkSkirtCollisionRangeContext *)opaque;
	SilkSkirtSimulation *simulation;
	const SilkSkirtCollisionHull *hull;
	size_t node;

	if (context == NULL || context->simulation == NULL || context->hull == NULL)
		return 0;

	simulation = context->simulation;
	hull = context->hull;
	if (end > simulation->node_count || begin > end ||
		simulation->positions == NULL || simulation->mobility == NULL ||
		simulation->clearance == NULL)
		return 0;

	/*
	 * Each worker owns a disjoint node interval. Collision reads the immutable
	 * hull and per-node mobility/clearance, and writes only positions[node].
	 * The synchronous parallel_for barrier completes every interval before the
	 * next in-place PBD edge traversal begins.
	 */
	for (node = begin; node < end; ++node)
		if (simulation->mobility[node] != 0.0f &&
			!silk_skirt_simulation_collide_node(
				simulation, hull, node,
				0.021 + (double)simulation->clearance[node]))
			return 0;

	return 1;
}


static int silk_skirt_drag_validate(
	const SilkSkirtSimulation *simulation,
	const SilkSkirtDrag *drag)
{
	size_t pin_index;

	if (drag == NULL)
		return 1;
	if (simulation == NULL ||
		drag->initialized != 1 || drag->held != 1 ||
		drag->pins == NULL || drag->pin_count == 0u ||
		drag->pin_count > simulation->node_count ||
		!silk_skirt_is_finite_vec3(drag->target_body_local))
		return 0;

	for (pin_index = 0u; pin_index < drag->pin_count; ++pin_index)
	{
		const SilkSkirtDragPin *pin = &drag->pins[pin_index];
		if ((size_t)pin->node_index >= simulation->node_count ||
			!silk_math_is_finite_float(pin->weight) ||
			pin->weight <= 0.0f || pin->weight > 0.70f ||
			!silk_skirt_is_finite_vec3(pin->anchor_position) ||
			!silk_math_is_finite_float(simulation->mobility[pin->node_index]) ||
			simulation->mobility[pin->node_index] <= 0.0f)
			return 0;
	}
	return 1;
}

static int silk_skirt_simulation_step_internal(
	SilkSkirtSimulation *simulation,
	const SilkSkirtCollisionHull *hull,
	const SilkSkirtStockingPull *stocking,
	const SilkSkirtDrag *drag,
	double wind_time,
	float wind_strength,
	double dt,
	int use_calm_pose)
{
	const SilkVec3 *rest;
	double damping;
	int windy;
	int forced;
	size_t node;

	if (simulation == NULL || hull == NULL ||
		!silk_skirt_hull_is_usable(hull) ||
		!isfinite(dt) || dt <= 0.0 ||
		!isfinite(wind_time) || wind_time < 0.0 ||
		!silk_math_is_finite_float(wind_strength) || wind_strength < 0.0f ||
		(stocking != NULL &&
			(stocking->held != 0 && stocking->held != 1)) ||
		(stocking != NULL && stocking->held != 0 &&
			(!silk_math_is_finite_float(stocking->origin.x) ||
			!silk_math_is_finite_float(stocking->origin.y) ||
			!silk_math_is_finite_float(stocking->origin.z) ||
			!silk_math_is_finite_float(stocking->target.x) ||
			!silk_math_is_finite_float(stocking->target.y) ||
			!silk_math_is_finite_float(stocking->target.z))) ||
		!silk_skirt_drag_validate(simulation, drag) ||
		!silk_skirt_simulation_update_air(
			simulation, wind_time, wind_strength, &windy))
		return 0;

	forced = windy || stocking != NULL || drag != NULL;
	if (stocking != NULL || drag != NULL)
		simulation->awake = SILK_SKIRT_SIMULATION_AWAKE_DURATION;
	else if (windy)
		if (simulation->awake < 0.80)
			simulation->awake = 0.80;

	if (simulation->awake <= 0.0)
		return 1;

	simulation->awake -= dt;
	simulation->dirty = 1;
	damping = exp(-dt * 3.85);
	rest = simulation->rest_geometry->simulation_rest_positions;

	for (node = 0u; node < simulation->node_count; ++node)
	{
		const SilkVec3 current = simulation->positions[node];
		const SilkVec3 previous = simulation->previous_positions[node];
		const SilkVec3 rest_point = rest[node];
		const double h = (double)simulation->hem[node];
		const double memory = 3.8 + 12.2 * (1.0 - h) * (1.0 - h);
		const double speed =
			windy ? (double)simulation->air_speed[
				node % (size_t)SILK_SKIRT_SIMULATION_COLUMNS] : 0.0;
		double fx = 0.0;
		double fy = (double)SILK_SKIRT_SIMULATION_GRAVITY;
		double fz = 0.0;
		double crease_x = 0.0;
		double crease_y = 0.0;
		double crease_z = 0.0;
		double velocity_x;
		double velocity_y;
		double velocity_z;
		double acceleration_x;
		double acceleration_y;
		double acceleration_z;
		SilkVec3 next;

		if (simulation->mobility[node] == 0.0f)
			continue;

		if (speed > 0.005)
		{
			const size_t neighbor_offset =
				node * (size_t)SILK_SKIRT_SIMULATION_NEIGHBOR_COUNT;
			const SilkVec3 left =
				simulation->positions[simulation->neighbors[neighbor_offset]];
			const SilkVec3 right =
				simulation->positions[simulation->neighbors[neighbor_offset + 1u]];
			const SilkVec3 up =
				simulation->positions[simulation->neighbors[neighbor_offset + 2u]];
			const SilkVec3 down =
				simulation->positions[simulation->neighbors[neighbor_offset + 3u]];
			const double tx = (double)right.x - (double)left.x;
			const double ty = (double)right.y - (double)left.y;
			const double tz = (double)right.z - (double)left.z;
			const double sx = (double)up.x - (double)down.x;
			const double sy = (double)up.y - (double)down.y;
			const double sz = (double)up.z - (double)down.z;
			double nx = ty * sz - tz * sy;
			double ny = tz * sx - tx * sz;
			double nz = tx * sy - ty * sx;
			const double inverse_normal = 1.0 /
				fmax(0.00001, hypot(hypot(nx, ny), nz));
			const double ax = simulation->wind_x * speed -
				((double)current.x - (double)previous.x) / dt;
			const double ay = (0.20 + 0.56 * h) * speed -
				((double)current.y - (double)previous.y) / dt;
			const double az = simulation->wind_z * speed -
				((double)current.z - (double)previous.z) / dt;
			const double normal_speed =
				ax * (nx * inverse_normal) +
				ay * (ny * inverse_normal) +
				az * (nz * inverse_normal);
			const double pressure =
				silk_skirt_clamp_double(
					1.85 * normal_speed * fabs(normal_speed), -60.0, 60.0);
			const double drag = 0.49 * speed;
			const double lift = 0.73 * h * h * speed * speed;
			const double relative_x = (double)current.x;
			const double relative_z =
				(double)current.z - (double)hull->center_z;
			const double outward =
				0.50 * lift / fmax(0.01, hypot(relative_x, relative_z));
			const double inverse_density =
				(double)simulation->air_response[node];

			nx *= inverse_normal;
			ny *= inverse_normal;
			nz *= inverse_normal;
			fx = inverse_density *
				(pressure * nx + drag * ax + outward * relative_x);
			fy += inverse_density *
				(pressure * ny + drag * ay + lift);
			fz = inverse_density *
				(pressure * nz + drag * az + outward * relative_z);
		}

		if (stocking != NULL && stocking->held != 0)
		{
			const double dx =
				(double)rest_point.x - (double)stocking->origin.x;
			const double dz =
				(double)rest_point.z - (double)stocking->origin.z;
			const double upper =
				fmax(2.45, (double)rest_point.y - 0.12);
			const double reach = silk_skirt_hull_smoothstep(
				2.08, upper, (double)stocking->origin.y);
			const double influence =
				reach * h * exp(-(dx * dx + dz * dz) / 0.52);

			fx += 40.0 * influence * (double)stocking->target.x;
			fz += 40.0 * influence * (double)stocking->target.z;
			fy += influence *
				(24.0 * (double)stocking->target.y +
				9.0 * hypot(
					(double)stocking->target.x,
					(double)stocking->target.z));
		}

		velocity_x = ((double)current.x - (double)previous.x) * damping;
		velocity_y = ((double)current.y - (double)previous.y) * damping;
		velocity_z = ((double)current.z - (double)previous.z) * damping;
		if (use_calm_pose != 0)
		{
			const SilkVec3 calm = simulation->calm_positions[node];
			const double crease = 4.5 + 2.5 * (1.0 - h);
			crease_x = ((double)calm.x - (double)current.x) * crease;
			crease_y = ((double)calm.y - (double)current.y) * crease;
			crease_z = ((double)calm.z - (double)current.z) * crease;
		}

		acceleration_x =
			((double)rest_point.x - (double)current.x) * memory +
			crease_x + fx;
		acceleration_y =
			((double)rest_point.y - (double)current.y) * memory +
			crease_y + fy;
		acceleration_z =
			((double)rest_point.z - (double)current.z) * memory +
			crease_z + fz;
		next.x = (float)((double)current.x + velocity_x +
			acceleration_x * dt * dt);
		next.y = (float)((double)current.y + velocity_y +
			acceleration_y * dt * dt);
		next.z = (float)((double)current.z + velocity_z +
			acceleration_z * dt * dt);
		if (!silk_math_is_finite_float(next.x) ||
			!silk_math_is_finite_float(next.y) ||
			!silk_math_is_finite_float(next.z))
			return 0;

		simulation->previous_positions[node] = current;
		simulation->positions[node] = next;
	}

	{
		size_t iteration;
		for (iteration = 0u; iteration < 3u; ++iteration)
		{
			size_t q;
			for (q = 0u; q < simulation->edge_count; ++q)
			{
				const size_t edge = (iteration % 2u == 0u) ?
					q : simulation->edge_count - 1u - q;
				const size_t edge_offset = edge * 2u;
				const size_t a = (size_t)simulation->edge_nodes[edge_offset];
				const size_t b = (size_t)simulation->edge_nodes[edge_offset + 1u];
				const double constraint_factor =
					simulation->edge_constraint_factors[edge];
				const SilkVec3 pa = simulation->positions[a];
				const SilkVec3 pb = simulation->positions[b];
				const double dx = (double)pb.x - (double)pa.x;
				const double dy = (double)pb.y - (double)pa.y;
				const double dz = (double)pb.z - (double)pa.z;
				const double length = sqrt(dx * dx + dy * dy + dz * dz);

				if (constraint_factor == 0.0 || length < 1.0e-6)
					continue;
				if (!isfinite(length))
					return 0;
				{
					const double correction =
						(length -
						(double)simulation->edge_rest_lengths[edge]) /
						length * constraint_factor;
					const double weight_a =
						correction * (double)simulation->mobility[a];
					const double weight_b =
						correction * (double)simulation->mobility[b];
					SilkVec3 next_a;
					SilkVec3 next_b;

					next_a.x = (float)((double)pa.x + weight_a * dx);
					next_a.y = (float)((double)pa.y + weight_a * dy);
					next_a.z = (float)((double)pa.z + weight_a * dz);
					next_b.x = (float)((double)pb.x - weight_b * dx);
					next_b.y = (float)((double)pb.y - weight_b * dy);
					next_b.z = (float)((double)pb.z - weight_b * dz);
					if (!silk_math_is_finite_float(next_a.x) ||
						!silk_math_is_finite_float(next_a.y) ||
						!silk_math_is_finite_float(next_a.z) ||
						!silk_math_is_finite_float(next_b.x) ||
						!silk_math_is_finite_float(next_b.y) ||
						!silk_math_is_finite_float(next_b.z))
						return 0;
					simulation->positions[a] = next_a;
					simulation->positions[b] = next_b;
				}
			}

			/*
			 * Project the kinematic grab after this iteration's serial edge
			 * sweep and before body collision. Anchors remain fixed in local
			 * simulation space for the lifetime of this pointer gesture.
			 */
			if (drag != NULL)
			{
				size_t pin_index;
				for (pin_index = 0u; pin_index < drag->pin_count; ++pin_index)
				{
					const SilkSkirtDragPin *pin = &drag->pins[pin_index];
					const size_t pin_node = (size_t)pin->node_index;
					const double influence =
						(double)pin->weight *
						(double)simulation->mobility[pin_node];
					const SilkVec3 current = simulation->positions[pin_node];
					SilkVec3 next;

					next.x = (float)((double)current.x +
						((double)pin->anchor_position.x +
						(double)drag->target_body_local.x -
						(double)current.x) * influence);
					next.y = (float)((double)current.y +
						((double)pin->anchor_position.y +
						(double)drag->target_body_local.y -
						(double)current.y) * influence);
					next.z = (float)((double)current.z +
						((double)pin->anchor_position.z +
						(double)drag->target_body_local.z -
						(double)current.z) * influence);
					if (!silk_skirt_is_finite_vec3(next))
						return 0;
					simulation->positions[pin_node] = next;
				}
			}

			{
				SilkSkirtCollisionRangeContext context;
				context.simulation = simulation;
				context.hull = hull;
				SILK_DEBUG_CPU_BEGIN(skirt_collision_projection_timer);
				if (!silk_jobs_parallel_for(
						simulation->node_count, 64u,
						silk_skirt_simulation_collide_range, &context))
				{
					SILK_DEBUG_CPU_END(
						skirt_collision_projection_timer,
						"skirt.fixed.collision_projection");
					return 0;
				}
				SILK_DEBUG_CPU_END(
					skirt_collision_projection_timer,
					"skirt.fixed.collision_projection");
			}
		}
	}

	if (use_calm_pose != 0 && !forced && simulation->awake < 0.24)
	{
		const double remaining =
			silk_skirt_hull_smoothstep(0.0, 0.24, (double)simulation->awake);
		const double previous =
			silk_skirt_hull_smoothstep(
				0.0, 0.24, (double)simulation->awake + dt);
		const double mix = 1.0 - remaining / fmax(1.0e-9, previous);

		for (node = 0u; node < simulation->node_count; ++node)
		{
			SilkVec3 *position = &simulation->positions[node];
			SilkVec3 *old_position = &simulation->previous_positions[node];
			const SilkVec3 calm = simulation->calm_positions[node];

			position->x = (float)((double)position->x +
				((double)calm.x - (double)position->x) * mix);
			position->y = (float)((double)position->y +
				((double)calm.y - (double)position->y) * mix);
			position->z = (float)((double)position->z +
				((double)calm.z - (double)position->z) * mix);
			old_position->x = (float)((double)old_position->x +
				((double)calm.x - (double)old_position->x) * mix);
			old_position->y = (float)((double)old_position->y +
				((double)calm.y - (double)old_position->y) * mix);
			old_position->z = (float)((double)old_position->z +
				((double)calm.z - (double)old_position->z) * mix);
			if (!silk_math_is_finite_float(position->x) ||
				!silk_math_is_finite_float(position->y) ||
				!silk_math_is_finite_float(position->z) ||
				!silk_math_is_finite_float(old_position->x) ||
				!silk_math_is_finite_float(old_position->y) ||
				!silk_math_is_finite_float(old_position->z))
				return 0;
		}
	}
	return 1;
}

void silk_skirt_destroy_simulation(SilkSkirtSimulation *simulation)
{
	if (simulation == NULL)
		return;
	free(simulation->positions);
	free(simulation->previous_positions);
	free(simulation->calm_positions);
	free(simulation->mobility);
	free(simulation->hem);
	free(simulation->clearance);
	free(simulation->air_response);
	free(simulation->air_speed);
	free(simulation->flow_delay);
	free(simulation->exposure);
	free(simulation->neighbors);
	free(simulation->edge_nodes);
	free(simulation->edge_rest_lengths);
	free(simulation->edge_stiffness);
	free(simulation->edge_constraint_factors);
	silk_geometry_destroy_mesh(&simulation->render_mesh);
	silk_geometry_destroy_mesh(&simulation->hem_facing_mesh);
	free(simulation->edge_shadow_rgba);
	memset(simulation, 0, sizeof(*simulation));
}

int silk_skirt_initialize(
	const SilkSkirtRestGeometry *rest_geometry,
	const SilkSkirtCollisionHull *hull,
	SilkSkirtSimulation *result)
{
	SilkSkirtSimulation temporary = {0};
	const size_t node_count = (size_t)SILK_SKIRT_SIMULATION_NODE_COUNT;
	const size_t column_count = (size_t)SILK_SKIRT_SIMULATION_COLUMNS;
	const size_t row_count = (size_t)SILK_SKIRT_SIMULATION_ROWS;
	const size_t edge_count = (size_t)SILK_SKIRT_SIMULATION_EDGE_COUNT;
	const size_t neighbor_count = node_count *
		(size_t)SILK_SKIRT_SIMULATION_NEIGHBOR_COUNT;
	const SilkVec3 *rest;
	double total_area = 0.0;
	double mean_area;
	float *areas = NULL;
	size_t node;
	size_t row;
	size_t column;
	size_t edge_cursor = 0u;

	if (rest_geometry == NULL || hull == NULL ||
		rest_geometry->initialized != 1 ||
		rest_geometry->simulation_rest_positions == NULL ||
		rest_geometry->simulation_node_count != node_count ||
		rest_geometry->render_mesh.positions == NULL ||
		rest_geometry->render_mesh.vertex_count !=
			(size_t)SILK_SKIRT_RENDER_VERTEX_COUNT ||
		!silk_skirt_hull_is_usable(hull) ||
		!silk_skirt_simulation_is_empty(result) ||
		node_count > SIZE_MAX / sizeof(*temporary.positions) ||
		node_count > SIZE_MAX / sizeof(*temporary.mobility) ||
		neighbor_count > SIZE_MAX / sizeof(*temporary.neighbors) ||
		edge_count > SIZE_MAX / (2u * sizeof(*temporary.edge_nodes)) ||
		edge_count > SIZE_MAX / sizeof(*temporary.edge_rest_lengths) ||
		edge_count > SIZE_MAX / sizeof(*temporary.edge_constraint_factors))
		return 0;

	temporary.rest_geometry = rest_geometry;
	temporary.node_count = node_count;
	temporary.edge_count = edge_count;
	temporary.last_gust_cycle = -1;
	temporary.wind_x = 0.91;
	temporary.wind_z = 0.414;
	temporary.awake = SILK_SKIRT_SIMULATION_AWAKE_DURATION;

	if (!silk_skirt_clone_geometry_mesh(
			&rest_geometry->render_mesh, &temporary.render_mesh) ||
		!silk_skirt_clone_geometry_mesh(
			&rest_geometry->hem_facing_mesh, &temporary.hem_facing_mesh))
		goto failure;
	temporary.edge_shadow_rgba = (uint8_t *)malloc(
		(size_t)SILK_SKIRT_EDGE_SHADOW_PIXEL_COUNT *
		sizeof(*temporary.edge_shadow_rgba));
	if (temporary.edge_shadow_rgba == NULL ||
		!silk_skirt_update_edge_shadow(
			&temporary.render_mesh, temporary.edge_shadow_rgba))
		goto failure;

	areas = (float *)malloc(node_count * sizeof(*areas));
	temporary.positions =
		(SilkVec3 *)malloc(node_count * sizeof(*temporary.positions));
	temporary.previous_positions =
		(SilkVec3 *)malloc(node_count * sizeof(*temporary.previous_positions));
	temporary.calm_positions =
		(SilkVec3 *)malloc(node_count * sizeof(*temporary.calm_positions));
	temporary.mobility =
		(float *)malloc(node_count * sizeof(*temporary.mobility));
	temporary.hem =
		(float *)malloc(node_count * sizeof(*temporary.hem));
	temporary.clearance =
		(float *)malloc(node_count * sizeof(*temporary.clearance));
	temporary.air_response =
		(float *)malloc(node_count * sizeof(*temporary.air_response));
	temporary.air_speed =
		(float *)calloc(column_count, sizeof(*temporary.air_speed));
	temporary.flow_delay =
		(float *)malloc(column_count * sizeof(*temporary.flow_delay));
	temporary.exposure =
		(float *)malloc(column_count * sizeof(*temporary.exposure));
	temporary.neighbors =
		(uint16_t *)malloc(neighbor_count * sizeof(*temporary.neighbors));
	temporary.edge_nodes =
		(uint16_t *)malloc(edge_count * 2u * sizeof(*temporary.edge_nodes));
	temporary.edge_rest_lengths =
		(float *)malloc(edge_count * sizeof(*temporary.edge_rest_lengths));
	temporary.edge_stiffness =
		(float *)malloc(edge_count * sizeof(*temporary.edge_stiffness));
	temporary.edge_constraint_factors =
		(double *)malloc(edge_count * sizeof(*temporary.edge_constraint_factors));

	if (areas == NULL || temporary.positions == NULL ||
		temporary.previous_positions == NULL ||
		temporary.calm_positions == NULL ||
		temporary.mobility == NULL ||
		temporary.hem == NULL ||
		temporary.clearance == NULL ||
		temporary.air_response == NULL ||
		temporary.air_speed == NULL ||
		temporary.flow_delay == NULL ||
		temporary.exposure == NULL ||
		temporary.neighbors == NULL ||
		temporary.edge_nodes == NULL ||
		temporary.edge_rest_lengths == NULL ||
		temporary.edge_stiffness == NULL ||
		temporary.edge_constraint_factors == NULL)
		goto failure;

	rest = rest_geometry->simulation_rest_positions;
	for (row = 0u; row <= row_count; ++row)
	{
		const double v = (double)row / (double)row_count;
		for (column = 0u; column < column_count; ++column)
		{
			const size_t index = silk_skirt_simulation_node(column, row);
			const size_t neighbor_offset = index *
				(size_t)SILK_SKIRT_SIMULATION_NEIGHBOR_COUNT;
			const size_t phase_index =
				column % (size_t)SILK_SKIRT_SIMULATION_PHASE_COUNT;
			const double phase =
				silk_skirt_fold_rows[phase_index][0];
			const double h = pow(1.0 - v, 1.27);
			const double fold_depth = silk_skirt_fold_depth(phase);
			const double clear = 0.016 * fold_depth *
				silk_skirt_pleating(v);
			const double base_mobility =
				silk_skirt_clamp_double((0.97 - v) * 7.0, 0.0, 1.0);
			const SilkVec3 point = rest[index];
			const float stored_h = (float)h;
			const float stored_clear = (float)clear;
			const float stored_mobility = (float)base_mobility;

			if (!silk_math_is_finite_float(point.x) ||
				!silk_math_is_finite_float(point.y) ||
				!silk_math_is_finite_float(point.z) ||
				!isfinite(h) || !isfinite(fold_depth) ||
				!isfinite(clear) || clear < 0.0 ||
				!silk_math_is_finite_float(stored_h) ||
				!silk_math_is_finite_float(stored_clear) ||
				!silk_math_is_finite_float(stored_mobility))
				goto failure;

			temporary.positions[index] = point;
			temporary.previous_positions[index] = point;
			temporary.hem[index] = stored_h;
			temporary.clearance[index] = stored_clear;
			temporary.mobility[index] = stored_mobility;
			temporary.neighbors[neighbor_offset] =
				(uint16_t)silk_skirt_simulation_wrapped_node(
					(int)column - 1, row);
			temporary.neighbors[neighbor_offset + 1u] =
				(uint16_t)silk_skirt_simulation_wrapped_node(
					(int)column + 1, row);
			temporary.neighbors[neighbor_offset + 2u] =
				(uint16_t)silk_skirt_simulation_node(
					column, row < row_count ? row + 1u : row);
			temporary.neighbors[neighbor_offset + 3u] =
				(uint16_t)silk_skirt_simulation_node(
					column, row > 0u ? row - 1u : row);
		}
	}

	for (node = 0u; node < node_count; ++node)
	{
		const size_t offset = node *
			(size_t)SILK_SKIRT_SIMULATION_NEIGHBOR_COUNT;
		const SilkVec3 left = rest[temporary.neighbors[offset]];
		const SilkVec3 right = rest[temporary.neighbors[offset + 1u]];
		const SilkVec3 up = rest[temporary.neighbors[offset + 2u]];
		const SilkVec3 down = rest[temporary.neighbors[offset + 3u]];
		const double tx = (double)right.x - (double)left.x;
		const double ty = (double)right.y - (double)left.y;
		const double tz = (double)right.z - (double)left.z;
		const double sx = (double)up.x - (double)down.x;
		const double sy = (double)up.y - (double)down.y;
		const double sz = (double)up.z - (double)down.z;
		const double area = 0.25 * hypot(
			hypot(ty * sz - tz * sy,
				tz * sx - tx * sz),
			tx * sy - ty * sx);
		const float stored_area = (float)area;

		if (!isfinite(area) || area < 0.0 ||
			!silk_math_is_finite_float(stored_area))
			goto failure;
		areas[node] = stored_area;
		total_area += (double)stored_area;
	}
	mean_area = total_area / (double)node_count;
	if (!isfinite(mean_area) || mean_area < 0.0)
		goto failure;

	for (node = 0u; node < node_count; ++node)
	{
		const size_t row_index = node / column_count;
		const double inverse_density =
			1.0 / (1.22 + 0.93 * exp(-(double)row_index / 1.35));
		const double area = (double)areas[node];
		const float stored_response = (float)inverse_density;
		const double area_factor =
			silk_skirt_clamp_double(mean_area / fmax(0.00001, area),
				0.55, 1.32);
		const double mobility_factor =
			area_factor * (double)stored_response;
		const double mobility =
			(double)temporary.mobility[node] * mobility_factor;
		const float stored_mobility = (float)mobility;

		if (!isfinite(inverse_density) || !isfinite(area_factor) ||
			!isfinite(mobility) ||
			!silk_math_is_finite_float(stored_response) ||
			!silk_math_is_finite_float(stored_mobility) ||
			stored_mobility < 0.0f)
			goto failure;

		temporary.air_response[node] = stored_response;
		temporary.mobility[node] = stored_mobility;
	}

	free(areas);
	areas = NULL;

	for (row = 0u; row <= row_count; ++row)
		for (column = 0u; column < column_count; ++column)
		{
			const size_t node_a = silk_skirt_simulation_node(column, row);

			if (!silk_skirt_simulation_add_link(
				&temporary, &edge_cursor, node_a,
				silk_skirt_simulation_node(column + 1u, row), 0.86f) ||
				!silk_skirt_simulation_add_link(
					&temporary, &edge_cursor, node_a,
					silk_skirt_simulation_node(column + 2u, row), 0.21f) ||
				!silk_skirt_simulation_add_link(
					&temporary, &edge_cursor, node_a,
					silk_skirt_simulation_node(
						column + (size_t)SILK_SKIRT_SIMULATION_PHASE_COUNT,
						row), 0.042f))
				goto failure;

			if (row < row_count)
			{
				if (!silk_skirt_simulation_add_link(
					&temporary, &edge_cursor, node_a,
					silk_skirt_simulation_node(column, row + 1u), 0.95f) ||
					!silk_skirt_simulation_add_link(
					&temporary, &edge_cursor, node_a,
					silk_skirt_simulation_node(column + 1u, row + 1u),
					0.38f) ||
					!silk_skirt_simulation_add_link(
					&temporary, &edge_cursor, node_a,
					silk_skirt_simulation_wrapped_node(
						(int)column - 1, row + 1u), 0.38f))
					goto failure;
			}
			if (row + 1u < row_count)
				if (!silk_skirt_simulation_add_link(
					&temporary, &edge_cursor, node_a,
					silk_skirt_simulation_node(column, row + 2u),
					0.35f))
					goto failure;
		}
	if (edge_cursor != edge_count)
		goto failure;

	for (column = 0u;
		column < (size_t)SILK_SKIRT_SIMULATION_COLUMNS;
		++column)
	{
		temporary.flow_delay[column] = 0.0f;
		temporary.exposure[column] = 0.0f;
	}

	for (node = 0u; node < 208u; ++node)
		if (!silk_skirt_simulation_step_internal(
			&temporary, hull, NULL, NULL, 0.0, 0.0f,
			SILK_SKIRT_FIXED_STEP_SECONDS, 0))
			goto failure;

	memcpy(
		temporary.calm_positions,
		temporary.positions,
		node_count * sizeof(*temporary.calm_positions));
	temporary.awake = 0.0f;
	temporary.dirty = 1;
	temporary.initialized = 1;
	*result = temporary;
	return 1;

failure:
	free(areas);
	silk_skirt_destroy_simulation(&temporary);
	return 0;
}

int silk_skirt_step_cpu_reference(
	SilkSkirtSimulation *simulation,
	const SilkSkirtCollisionHull *hull,
	const SilkSkirtStockingPull *stocking,
	double wind_time,
	float wind_strength)
{
	if (!silk_skirt_simulation_is_valid(simulation))
		return 0;
	return silk_skirt_simulation_step_internal(
		simulation, hull, stocking, NULL, wind_time, wind_strength,
		SILK_SKIRT_FIXED_STEP_SECONDS, 1);
}

int silk_skirt_reset(SilkSkirtSimulation *simulation)
{
	if (!silk_skirt_simulation_is_valid(simulation))
		return 0;
	memcpy(
		simulation->positions,
		simulation->calm_positions,
		simulation->node_count * sizeof(*simulation->positions));
	memcpy(
		simulation->previous_positions,
		simulation->calm_positions,
		simulation->node_count * sizeof(*simulation->previous_positions));
	simulation->awake = 0.0f;
	simulation->dirty = 1;
	return 1;
}

int silk_skirt_begin_drag(
	const SilkSkirtSimulation *simulation,
	const struct SilkRendererPick *pick_pointer,
	SilkVec3 camera_forward_world,
	const SilkBodyTransform *body_transform,
	SilkSkirtDrag *result)
{
	const SilkRendererPick *pick = (const SilkRendererPick *)pick_pointer;
	const SilkSkirtRestGeometry *rest_geometry;
	SilkSkirtDrag temporary = {0};
	SilkVec3 plane_normal;
	SilkVec3 mapped_anchor = {0.0f, 0.0f, 0.0f};
	SilkVec3 hit_position = {0.0f, 0.0f, 0.0f};
	double barycentric_sum = 0.0;
	double mapping_sum = 0.0;
	double closest_distance_squared = DBL_MAX;
	size_t closest_node = SIZE_MAX;
	size_t triangle_offset;
	size_t corner;
	size_t node;
	size_t pin_count = 0u;
	const double pin_radius_squared = 0.11 * 0.11;

	if (!silk_skirt_simulation_is_valid(simulation) ||
		pick == NULL || result == NULL ||
		result->initialized != 0 || result->pins != NULL ||
		result->pin_count != 0u ||
		pick->disposition != SILK_RENDERER_PICK_DISPOSITION_BLOCKED ||
		pick->surface != SILK_RENDERER_PICK_SURFACE_SKIRT ||
		!silk_skirt_is_finite_vec3(pick->position) ||
		!silk_math_normalize_vec3(camera_forward_world, &plane_normal) ||
		body_transform == NULL)
		return 0;

	rest_geometry = simulation->rest_geometry;
	if (rest_geometry == NULL || rest_geometry->initialized != 1 ||
		rest_geometry->render_node_ids == NULL ||
		rest_geometry->render_node_weights == NULL ||
		rest_geometry->render_vertex_count != simulation->render_mesh.vertex_count ||
		pick->triangle_index > SIZE_MAX / 3u ||
		simulation->node_count > (size_t)UINT16_MAX + 1u)
		return 0;

	triangle_offset = pick->triangle_index * 3u;
	if (triangle_offset > simulation->render_mesh.index_count ||
		simulation->render_mesh.index_count - triangle_offset < 3u)
		return 0;

	for (corner = 0u; corner < 3u; ++corner)
	{
		const size_t vertex = (size_t)pick->vertex_indices[corner];
		const float barycentric = pick->barycentric[corner];
		size_t map_corner;

		if (vertex >= simulation->render_mesh.vertex_count ||
			pick->vertex_indices[corner] !=
				simulation->render_mesh.indices[triangle_offset + corner] ||
			!silk_math_is_finite_float(barycentric) ||
			barycentric < -0.0001f || barycentric > 1.0001f)
			return 0;

		barycentric_sum += (double)barycentric;
		{
			const SilkVec3 point = simulation->render_mesh.positions[vertex];
			hit_position.x += point.x * barycentric;
			hit_position.y += point.y * barycentric;
			hit_position.z += point.z * barycentric;
		}
		for (map_corner = 0u;
			map_corner < (size_t)SILK_SKIRT_RENDER_MAP_CORNER_COUNT;
			++map_corner)
		{
			const size_t map_index =
				vertex * (size_t)SILK_SKIRT_RENDER_MAP_CORNER_COUNT + map_corner;
			const size_t map_node =
				(size_t)rest_geometry->render_node_ids[map_index];
			const float map_weight = rest_geometry->render_node_weights[map_index];
			const double weight = (double)barycentric * (double)map_weight;
			SilkVec3 mapped;

			if (map_node >= simulation->node_count ||
				!silk_math_is_finite_float(map_weight) || map_weight < 0.0f)
				return 0;
			mapped = simulation->positions[map_node];
			if (!silk_skirt_is_finite_vec3(mapped))
				return 0;
			mapping_sum += weight;
			mapped_anchor.x += (float)((double)mapped.x * weight);
			mapped_anchor.y += (float)((double)mapped.y * weight);
			mapped_anchor.z += (float)((double)mapped.z * weight);
		}
	}
	{
		const double dx = (double)hit_position.x - (double)pick->position.x;
		const double dy = (double)hit_position.y - (double)pick->position.y;
		const double dz = (double)hit_position.z - (double)pick->position.z;
		const double hit_error_squared = dx * dx + dy * dy + dz * dz;
		if (!isfinite(barycentric_sum) ||
			fabs(barycentric_sum - 1.0) > 0.001 ||
			!isfinite(mapping_sum) || fabs(mapping_sum - 1.0) > 0.002 ||
			!isfinite(hit_error_squared) || hit_error_squared > 1.0e-6 ||
			!silk_skirt_is_finite_vec3(mapped_anchor))
			return 0;
	}

	for (node = 0u; node < simulation->node_count; ++node)
	{
		const SilkVec3 point = simulation->positions[node];
		const double dx = (double)point.x - (double)mapped_anchor.x;
		const double dy = (double)point.y - (double)mapped_anchor.y;
		const double dz = (double)point.z - (double)mapped_anchor.z;
		const double distance_squared = dx * dx + dy * dy + dz * dz;

		if (!silk_math_is_finite_float(simulation->mobility[node]) ||
			simulation->mobility[node] < 0.0f || !isfinite(distance_squared))
			return 0;
		if (simulation->mobility[node] > 0.0f &&
			distance_squared < closest_distance_squared)
		{
			closest_distance_squared = distance_squared;
			closest_node = node;
		}
		if (simulation->mobility[node] > 0.0f &&
			distance_squared <= pin_radius_squared)
			++pin_count;
	}
	if (pin_count == 0u)
		pin_count = closest_node == SIZE_MAX ? 0u : 1u;
	if (pin_count == 0u || closest_node == SIZE_MAX ||
		pin_count > SIZE_MAX / sizeof(*temporary.pins) ||
		pin_count > simulation->node_count)
		return 0;

	temporary.pins = (SilkSkirtDragPin *)calloc(pin_count, sizeof(*temporary.pins));
	if (temporary.pins == NULL)
		return 0;
	if (pin_count == 1u && closest_distance_squared > pin_radius_squared)
	{
		temporary.pins[0].node_index = (uint16_t)closest_node;
		temporary.pins[0].weight = 0.70f;
		temporary.pins[0].anchor_position = simulation->positions[closest_node];
	}
	else
	{
		size_t pin_index = 0u;
		for (node = 0u; node < simulation->node_count; ++node)
		{
			const SilkVec3 point = simulation->positions[node];
			const double dx = (double)point.x - (double)mapped_anchor.x;
			const double dy = (double)point.y - (double)mapped_anchor.y;
			const double dz = (double)point.z - (double)mapped_anchor.z;
			const double distance_squared = dx * dx + dy * dy + dz * dz;
			if (simulation->mobility[node] > 0.0f &&
				distance_squared <= pin_radius_squared)
			{
				if (pin_index >= pin_count)
				{
					free(temporary.pins);
					return 0;
				}
				temporary.pins[pin_index].node_index = (uint16_t)node;
				temporary.pins[pin_index].weight = (float)(
					0.62 * exp(-distance_squared / 0.0048));
				temporary.pins[pin_index].anchor_position = point;
				++pin_index;
			}
		}
		if (pin_index != pin_count)
		{
			free(temporary.pins);
			return 0;
		}
	}
	if (!silk_math_body_transform_point_to_world(
			body_transform, pick->position, &temporary.world_anchor))
	{
		free(temporary.pins);
		return 0;
	}
	temporary.plane_normal_world = plane_normal;
	temporary.pin_count = pin_count;
	temporary.initialized = 1;
	temporary.held = 1;
	*result = temporary;
	return 1;
}

int silk_skirt_update_drag_target(
	const struct SilkCamera *camera_pointer,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels,
	const SilkBodyTransform *body_transform,
	SilkSkirtDrag *drag)
{
	const SilkCamera *camera = (const SilkCamera *)camera_pointer;
	const double drag_limit = 0.78;
	SilkRendererRay ray;
	SilkVec3 intersection;
	SilkVec3 target_body_local;
	double dx;
	double dy;
	double dz;
	double raw_length;
	double bounded_length;
	double scale;
	double depth;
	SilkVec3 bounded_delta;
	SilkVec3 target_world;
	SilkSkirtDrag temporary;

	if (camera == NULL || body_transform == NULL ||
		drag == NULL || drag->initialized != 1 || drag->held != 1 ||
		drag->pins == NULL || drag->pin_count == 0u ||
		!silk_renderer_build_pointer_ray(
			camera, pointer_x_pixels, pointer_y_pixels,
			viewport_width_pixels, viewport_height_pixels, &ray) ||
		!silk_renderer_intersect_ray_plane(
			&ray, drag->world_anchor, drag->plane_normal_world, &intersection))
		return 0;

	dx = (double)intersection.x - (double)drag->world_anchor.x;
	dy = (double)intersection.y - (double)drag->world_anchor.y;
	dz = (double)intersection.z - (double)drag->world_anchor.z;
	raw_length = sqrt(dx * dx + dy * dy + dz * dz);
	if (!isfinite(raw_length) || raw_length > (double)FLT_MAX)
		return 0;

	bounded_length = fmin(raw_length, drag_limit);
	scale = raw_length > drag_limit ? drag_limit / raw_length : 1.0;
	depth = fmin(0.30, bounded_length * 0.48);
	bounded_delta = (SilkVec3){
		(float)(dx * scale), (float)(dy * scale), (float)(dz * scale)};
	target_world = (SilkVec3){
		(float)((double)bounded_delta.x -
			(double)drag->plane_normal_world.x * depth),
		(float)((double)bounded_delta.y -
			(double)drag->plane_normal_world.y * depth),
		(float)((double)bounded_delta.z -
			(double)drag->plane_normal_world.z * depth)};
	if (!silk_skirt_is_finite_vec3(target_world) ||
		!silk_math_body_transform_vector_to_local(
			body_transform, target_world, &target_body_local) ||
		!silk_skirt_is_finite_vec3(target_body_local))
		return 0;
	temporary = *drag;
	temporary.raw_delta_length = (float)raw_length;
	temporary.tension = (float)fmin(0.99, raw_length / drag_limit);
	temporary.target_body_local = target_body_local;
	*drag = temporary;
	return 1;
}

int silk_skirt_end_drag(
	SilkSkirtSimulation *simulation,
	SilkSkirtDrag *drag)
{
	if (drag == NULL || drag->initialized != 1 ||
		drag->pins == NULL || drag->pin_count == 0u)
		return 0;
	if (silk_skirt_simulation_is_valid(simulation) &&
		simulation->awake < SILK_SKIRT_SIMULATION_AWAKE_DURATION)
		simulation->awake = SILK_SKIRT_SIMULATION_AWAKE_DURATION;
	free(drag->pins);
	memset(drag, 0, sizeof(*drag));
	return 1;
}

int silk_skirt_step_cpu_reference_with_drag(
	SilkSkirtSimulation *simulation,
	const SilkSkirtCollisionHull *hull,
	const SilkSkirtStockingPull *stocking,
	const SilkSkirtDrag *drag,
	double wind_time,
	float wind_strength)
{
	if (!silk_skirt_simulation_is_valid(simulation))
		return 0;
	return silk_skirt_simulation_step_internal(
		simulation, hull, stocking, drag, wind_time, wind_strength,
		SILK_SKIRT_FIXED_STEP_SECONDS, 1);
}
