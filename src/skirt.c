#include "skirt.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "silk_math.h"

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
	size_t vertex_count,
	const uint32_t *indices,
	size_t index_count,
	const double sine[SILK_SKIRT_HULL_COLUMNS],
	const double cosine[SILK_SKIRT_HULL_COLUMNS],
	float *liners)
{
	size_t triangle_offset;

	(void)vertex_count;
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
	liners = (float *)calloc(sample_count, sizeof(*liners));
	if (temporary.radii == NULL || temporary.hanging == NULL ||
		temporary.contact == NULL || liners == NULL)
	{
		goto failure;
	}

	if (!silk_skirt_hull_accumulate_triangle_liners(
			briefs->positions, briefs->vertex_count, briefs->indices, briefs->index_count,
			sine, cosine, liners) ||
		!silk_skirt_hull_accumulate_triangle_liners(
			left_stocking->rest_positions, left_stocking->vertex_count,
			left_stocking->indices, left_stocking->index_count, sine, cosine, liners) ||
		!silk_skirt_hull_accumulate_triangle_liners(
			right_stocking->rest_positions, right_stocking->vertex_count,
			right_stocking->indices, right_stocking->index_count, sine, cosine, liners))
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
			padding = 0.012 - 0.011 * silk_skirt_hull_waist_fit(y);
			radius = fmax(
				fmax(surface_radius, hull_radius - bridge),
				(double)liners[row * (size_t)SILK_SKIRT_HULL_STRIDE + column]) + padding;
			if (!isfinite(radius) || radius < 0.0 || radius > (double)FLT_MAX)
				goto failure;

			temporary.radii[
				row * (size_t)SILK_SKIRT_HULL_STRIDE + column] = (float)radius;
		}

		temporary.radii[
			row * (size_t)SILK_SKIRT_HULL_STRIDE +
			(size_t)SILK_SKIRT_HULL_COLUMNS] =
			temporary.radii[row * (size_t)SILK_SKIRT_HULL_STRIDE];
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

int silk_skirt_sample_collision_hull(
	const SilkSkirtCollisionHull *hull,
	float x,
	float y,
	float z,
	int pattern_support,
	float *radius)
{
	double vertical;
	double azimuth;
	double angular;
	double u;
	double v;
	double lower;
	double upper;
	double sampled;
	size_t row;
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

	azimuth = atan2((double)x, (double)z - (double)hull->center_z) /
		SILK_SKIRT_HULL_TAU;
	angular = (azimuth - floor(azimuth)) * (double)SILK_SKIRT_HULL_COLUMNS;
	if (!isfinite(vertical) || !isfinite(angular))
		return 0;

	row = (size_t)floor(vertical);
	column = (size_t)floor(angular);
	if (row >= (size_t)SILK_SKIRT_HULL_ROWS ||
		column >= (size_t)SILK_SKIRT_HULL_COLUMNS)
	{
		return 0;
	}

	v = vertical - (double)row;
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
	sampled = lower + (upper - lower) * v;
	if (!isfinite(sampled) || sampled < -(double)FLT_MAX || sampled > (double)FLT_MAX)
		return 0;

	output = (float)sampled;
	*radius = output;
	return 1;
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
		hull->sample_count != (size_t)SILK_SKIRT_HULL_SAMPLE_COUNT)
	{
		return 0;
	}

	memset(hull->contact, 0, hull->sample_count * sizeof(*hull->contact));
	return 1;
}

void silk_skirt_destroy_collision_hull(SilkSkirtCollisionHull *hull)
{
	if (hull == NULL)
		return;

	free(hull->radii);
	free(hull->hanging);
	free(hull->contact);
	memset(hull, 0, sizeof(*hull));
}
