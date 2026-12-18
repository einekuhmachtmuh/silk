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
	liners = (float *)calloc(sample_count, sizeof(*liners));
	if (temporary.radii == NULL || temporary.hanging == NULL ||
		temporary.contact == NULL || liners == NULL)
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
	double layer;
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
	if (!silk_skirt_fold_sample(f, 0u, &fold_phase) ||
		!silk_skirt_fold_sample(f, 1u, &layer))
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
		(0.56 * arc + 0.68 * panel_sag + 0.012 * (1.0 - layer) +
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
	radius = valley + separation * layer;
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

static int silk_skirt_build_render_normals(SilkSkirtRestGeometry *geometry)
{
	const size_t vertex_count = geometry->render_vertex_count;
	const size_t index_count = geometry->render_mesh.index_count;
	double *normal_sums;
	size_t triangle_offset;
	size_t vertex_index;

	if (vertex_count == 0u || index_count == 0u ||
		vertex_count > SIZE_MAX / (3u * sizeof(*normal_sums)))
		return 0;

	normal_sums = (double *)calloc(vertex_count * 3u, sizeof(*normal_sums));
	if (normal_sums == NULL)
		return 0;

	for (triangle_offset = 0u; triangle_offset < index_count; triangle_offset += 3u)
	{
		const uint32_t ia = geometry->render_mesh.indices[triangle_offset];
		const uint32_t ib = geometry->render_mesh.indices[triangle_offset + 1u];
		const uint32_t ic = geometry->render_mesh.indices[triangle_offset + 2u];
		const SilkVec3 a = geometry->render_mesh.positions[ia];
		const SilkVec3 b = geometry->render_mesh.positions[ib];
		const SilkVec3 c = geometry->render_mesh.positions[ic];
		const double ab_x = (double)b.x - (double)a.x;
		const double ab_y = (double)b.y - (double)a.y;
		const double ab_z = (double)b.z - (double)a.z;
		const double ac_x = (double)c.x - (double)a.x;
		const double ac_y = (double)c.y - (double)a.y;
		const double ac_z = (double)c.z - (double)a.z;
		const double nx = ab_y * ac_z - ab_z * ac_y;
		const double ny = ab_z * ac_x - ab_x * ac_z;
		const double nz = ab_x * ac_y - ab_y * ac_x;
		const size_t offsets[3] = {(size_t)ia * 3u,(size_t)ib * 3u,(size_t)ic * 3u};
		size_t corner;

		if (!isfinite(nx) || !isfinite(ny) || !isfinite(nz))
		{
			free(normal_sums);
			return 0;
		}
		for (corner = 0u; corner < 3u; ++corner)
		{
			normal_sums[offsets[corner]] += nx;
			normal_sums[offsets[corner] + 1u] += ny;
			normal_sums[offsets[corner] + 2u] += nz;
		}
	}

	for (vertex_index = 0u; vertex_index < vertex_count; ++vertex_index)
	{
		const size_t offset = vertex_index * 3u;
		const double nx = normal_sums[offset];
		const double ny = normal_sums[offset + 1u];
		const double nz = normal_sums[offset + 2u];
		const double magnitude = sqrt(nx * nx + ny * ny + nz * nz);

		if (!isfinite(magnitude) || magnitude > (double)FLT_MAX)
		{
			free(normal_sums);
			return 0;
		}
		if (magnitude > 1.0e-20)
		{
			geometry->render_mesh.normals[vertex_index].x = (float)(nx / magnitude);
			geometry->render_mesh.normals[vertex_index].y = (float)(ny / magnitude);
			geometry->render_mesh.normals[vertex_index].z = (float)(nz / magnitude);
		}
		else
			geometry->render_mesh.normals[vertex_index] = (SilkVec3){0.0f,0.0f,0.0f};

		if (!silk_math_is_finite_float(geometry->render_mesh.normals[vertex_index].x) ||
			!silk_math_is_finite_float(geometry->render_mesh.normals[vertex_index].y) ||
			!silk_math_is_finite_float(geometry->render_mesh.normals[vertex_index].z))
		{
			free(normal_sums);
			return 0;
		}
	}

	free(normal_sums);
	return 1;
}

static int silk_skirt_build_render_to_simulation_map(SilkSkirtRestGeometry *geometry)
{
	size_t vertex_index;

	for (vertex_index = 0u; vertex_index < geometry->render_vertex_count; ++vertex_index)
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

	if (!silk_skirt_build_render_normals(&temporary))
		goto failure;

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

	if (!silk_skirt_build_render_to_simulation_map(&temporary))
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
	free(geometry->simulation_rest_positions);
	free(geometry->render_node_ids);
	free(geometry->render_node_weights);
	free(geometry->render_clearance);
	memset(geometry, 0, sizeof(*geometry));
}
