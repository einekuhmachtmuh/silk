#include "geometry.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int silk_geometry_test_mesh(const char *name, const SilkMesh *mesh)
{
	uint8_t *referenced = NULL;
	uint32_t i;
	int success = 0;

	if (mesh == NULL || mesh->vertices == NULL || mesh->indices == NULL || mesh->vertex_count == 0u ||
		mesh->index_count == 0u || mesh->index_count % 3u != 0u)
	{
		fprintf(stderr, "%s mesh has invalid storage or topology.\n", name);
		return 0;
	}
	referenced = (uint8_t *)calloc(mesh->vertex_count, sizeof(*referenced));
	if (referenced == NULL)
	{
		fprintf(stderr, "Unable to allocate %s mesh validation workspace.\n", name);
		return 0;
	}
	for (i = 0u; i < mesh->index_count; i++)
	{
		const uint32_t index = mesh->indices[i];
		if (index >= mesh->vertex_count)
		{
			fprintf(stderr, "%s index %u exceeds the vertex count.\n", name, i);
			goto cleanup;
		}
		referenced[index] = 1u;
	}
	for (i = 0u; i < mesh->vertex_count; i++)
	{
		const SilkVertex *vertex = &mesh->vertices[i];
		const float normal_length = sqrtf(vertex->normal[0] * vertex->normal[0] +
										  vertex->normal[1] * vertex->normal[1] +
									  vertex->normal[2] * vertex->normal[2]);
		unsigned component;

		for (component = 0u; component < 3u; component++)
		{
			if (!isfinite(vertex->position[component]) || !isfinite(vertex->normal[component]))
			{
				fprintf(stderr, "%s vertex %u contains a non-finite position or normal.\n", name, i);
				goto cleanup;
			}
		}
		if (!isfinite(vertex->uv[0]) || !isfinite(vertex->uv[1]) || !isfinite(vertex->detail) ||
			!isfinite(normal_length) ||
			(referenced[i] && (normal_length < 0.90f || normal_length > 1.10f)))
		{
			fprintf(stderr, "%s vertex %u has invalid attributes or an unnormalised referenced normal.\n", name, i);
			goto cleanup;
		}
	}
	success = 1;

cleanup:
	free(referenced);
	return success;
}

static int silk_geometry_test_body_leg_chart(
	const SilkSceneData *scene, uint32_t base, int side, uint32_t *index_cursor)
{
	const uint32_t columns = SILK_STOCKING_GRID_U + 1u;
	const uint32_t saddle_start_row = (uint32_t)floorf(3.18f / 3.92f * (float)SILK_STOCKING_GRID_V + 0.5f);
	uint32_t row, column;

	for (row = 0u; row < SILK_STOCKING_GRID_V; row++)
		for (column = 0u; column < SILK_STOCKING_GRID_U; column++)
		{
			const float angle = (((float)column + 0.5f) / (float)SILK_STOCKING_GRID_U - 0.5f) *
							2.0f * SILK_MATH_PI;
			const uint32_t a = base + row * columns + column;
			const uint32_t b = a + columns;
			const uint32_t expected[6] = {a, a + 1u, b + 1u, a, b + 1u, b};
			uint32_t corner;

			if (row >= saddle_start_row && (float)side * sinf(angle) < -0.70710678118654752440f)
				continue;
			if (*index_cursor > scene->body.index_count || scene->body.index_count - *index_cursor < 6u)
			{
				fprintf(stderr, "Body leg chart %d is missing expected triangles at row %u, column %u.\n", side, row, column);
				return 0;
			}
			for (corner = 0u; corner < 6u; corner++)
				if (scene->body.indices[*index_cursor + corner] != expected[corner])
				{
					fprintf(stderr,
							"Body leg chart %d topology differs from the source grid at row %u, column %u.\n",
							side,
							row,
							column);
					return 0;
				}
			*index_cursor += 6u;
		}
	return 1;
}

static int silk_geometry_test_body_registration(const SilkSceneData *scene)
{
	const uint32_t grid = SILK_STOCKING_GRID_VERTEX_COUNT;
	const uint32_t saddle_start_row = (uint32_t)floorf(3.18f / 3.92f * (float)SILK_STOCKING_GRID_V + 0.5f);
	const uint32_t saddle_end_row = (uint32_t)ceilf(3.42f / 3.92f * (float)SILK_STOCKING_GRID_V);
	const uint32_t saddle_side_rows = saddle_end_row - saddle_start_row;
	const float saddle_angle = 0.75f * SILK_MATH_PI;
	uint32_t index_cursor = 0u;
	int side;

	if (scene == NULL || scene->body.vertices == NULL || scene->body.indices == NULL ||
		scene->body.vertex_count < 2u * grid || scene->pelvic_saddle_vertex_count != SILK_PELVIC_SADDLE_VERTEX_COUNT)
	{
		fprintf(stderr, "Body leg-chart registration test has incomplete geometry.\n");
		return 0;
	}
	if (!silk_geometry_test_body_leg_chart(scene, 0u, -1, &index_cursor) ||
		!silk_geometry_test_body_leg_chart(scene, grid, 1, &index_cursor))
		return 0;

	for (side = -1; side <= 1; side += 2)
	{
		const float u = 0.5f + atan2f((float)side * cosf(saddle_angle), sinf(saddle_angle)) /
								  (2.0f * SILK_MATH_PI);
		const uint32_t column = (uint32_t)floorf(u * (float)SILK_STOCKING_GRID_U + 0.5f);
		const uint32_t leg_base = side < 0 ? 0u : grid;
		const uint32_t leg_id = leg_base + saddle_start_row * (SILK_STOCKING_GRID_U + 1u) + column;
		const uint32_t saddle_column = side < 0 ? 0u : SILK_PELVIC_SADDLE_GRID_U;
		const uint32_t saddle_id = scene->pelvic_saddle_vertex_offset +
								  saddle_side_rows * (SILK_PELVIC_SADDLE_GRID_U + 1u) + saddle_column;
		const SilkVertex *leg_vertex = &scene->body.vertices[leg_id];
		const SilkVertex *saddle_vertex = &scene->body.vertices[saddle_id];
		float distance_squared = 0.0f;
		unsigned component;

		for (component = 0u; component < 3u; component++)
		{
			const float difference = leg_vertex->position[component] - saddle_vertex->position[component];
			distance_squared += difference * difference;
		}
		if (distance_squared > 1.0e-10f)
		{
			fprintf(stderr,
					"Body leg chart %d is not registered to the pelvic saddle edge (distance=%g).\n",
					side,
					sqrtf(distance_squared));
			return 0;
		}
	}
	return 1;
}

static int silk_geometry_test_body_leg_normal_seams(const SilkSceneData *scene)
{
	const uint32_t grid_count = SILK_STOCKING_GRID_VERTEX_COUNT;
	const uint32_t columns = SILK_STOCKING_GRID_U + 1u;
	const uint32_t saddle_end_row =
		(uint32_t)ceilf(3.42f / 3.92f * (float)SILK_STOCKING_GRID_V);
	uint32_t leg, row;

	if (scene == NULL || scene->body.vertices == NULL || scene->body.vertex_count < 2u * grid_count)
	{
		fprintf(stderr, "Body leg-chart normal seam test has incomplete geometry.\n");
		return 0;
	}

	for (leg = 0u; leg < 2u; leg++)
	{
		const uint32_t base = leg * grid_count;
		const uint32_t seam_columns[2] = {
			leg == 0u ? 5u * SILK_STOCKING_GRID_U / 8u : SILK_STOCKING_GRID_U / 8u,
			leg == 0u ? 7u * SILK_STOCKING_GRID_U / 8u : 3u * SILK_STOCKING_GRID_U / 8u};

		for (row = 0u; row <= SILK_STOCKING_GRID_V; row++)
		{
			const SilkVertex *first = &scene->body.vertices[base + row * columns];
			const SilkVertex *last = &scene->body.vertices[base + row * columns + SILK_STOCKING_GRID_U];
			unsigned component;

			for (component = 0u; component < 3u; component++)
			{
				if (fabsf(first->normal[component] - last->normal[component]) > 1.0e-6f)
				{
					fprintf(stderr,
							"Body leg chart %u row %u has an open U-seam normal component %u.\n",
							leg,
							row,
							component);
					return 0;
				}
			}
		}

		for (row = saddle_end_row; row <= SILK_STOCKING_GRID_V; row++)
		{
			uint32_t i;

			for (i = 0u; i < 2u; i++)
			{
				const SilkVertex *vertex = &scene->body.vertices[base + row * columns + seam_columns[i]];
				const float length = hypotf(vertex->normal[1], vertex->normal[2]);

				if (fabsf(vertex->normal[0]) > 1.0e-7f ||
					(length > 1.0e-7f && fabsf(length - 1.0f) > 1.0e-5f))
				{
					fprintf(stderr,
							"Body leg chart %u saddle seam row %u column %u has an invalid normal.\n",
							leg,
							row,
							seam_columns[i]);
					return 0;
				}
			}
		}
	}

	return 1;
}

static int silk_geometry_test_body_unreferenced_medial_normals(const SilkSceneData *scene)
{
	const uint32_t columns = SILK_STOCKING_GRID_U + 1u;
	const uint32_t saddle_start_row = (uint32_t)floorf(3.18f / 3.92f * (float)SILK_STOCKING_GRID_V + 0.5f);
	const uint32_t target_row = saddle_start_row + 2u;
	const uint32_t target_columns[2] = {3u * SILK_STOCKING_GRID_U / 4u, SILK_STOCKING_GRID_U / 4u};
	uint32_t leg, i;

	if (scene == NULL || scene->body.vertices == NULL || scene->body.indices == NULL ||
		scene->body.vertex_count < 2u * SILK_STOCKING_GRID_VERTEX_COUNT || target_row > SILK_STOCKING_GRID_V)
	{
		fprintf(stderr, "Unreferenced medial-normal test has incomplete body geometry.\n");
		return 0;
	}

	for (leg = 0u; leg < 2u; leg++)
	{
		const uint32_t id = leg * SILK_STOCKING_GRID_VERTEX_COUNT + target_row * columns + target_columns[leg];
		const SilkVertex *vertex = &scene->body.vertices[id];

		for (i = 0u; i < scene->body.index_count; i++)
		{
			if (scene->body.indices[i] == id)
			{
				fprintf(stderr, "Medial test vertex %u unexpectedly belongs to a rendered triangle.\n", id);
				return 0;
			}
		}
		if (fabsf(vertex->normal[0]) > 1.0e-7f || fabsf(vertex->normal[1]) > 1.0e-7f ||
			fabsf(vertex->normal[2]) > 1.0e-7f)
		{
			fprintf(stderr,
					"Unreferenced medial body vertex %u must preserve the source zero normal; got (%g, %g, %g).\n",
					id,
					vertex->normal[0],
					vertex->normal[1],
					vertex->normal[2]);
			return 0;
		}
	}

	return 1;
}

static int silk_geometry_test_stocking(const SilkSceneData *scene)
{
	uint8_t *referenced = NULL;
	uint32_t i, leg, rise_vertex_count = 0u, rise_triangle_count = 0u, face_normal_vertex_count = 0u;
	const uint32_t columns = SILK_STOCKING_GRID_U + 1u;
	const uint32_t stride = columns * (SILK_STOCKING_GRID_V + 1u);
	const uint32_t station_count = SILK_PELVIC_SADDLE_GRID_V + 1u;
	const uint32_t expected_rise_vertex_count = 2u * SILK_STOCKING_RISE_BAND_COUNT * station_count;
	const uint32_t expected_rise_triangle_count =
		2u * SILK_STOCKING_RISE_BAND_COUNT * SILK_PELVIC_SADDLE_GRID_V * 2u;
	int success = 0;

	if (scene == NULL || scene->particles == NULL || scene->stock_uv == NULL ||
		scene->stock_attributes == NULL || scene->stock_indices == NULL ||
		scene->stock_vertex_count != SILK_STOCKING_PARTICLE_COUNT ||
		scene->stock_index_count == 0u || scene->stock_index_count % 3u != 0u ||
		scene->stock_stitch_ids == NULL || scene->stitch_nodes == NULL)
	{
		fprintf(stderr, "Stocking rise particle storage or topology is invalid.\n");
		return 0;
	}
	if (scene->stock_leg_index_offset[0] != 0u || scene->stock_leg_index_count[0] == 0u ||
		scene->stock_leg_index_count[0] % 3u != 0u ||
		scene->stock_leg_index_offset[1] != scene->stock_leg_index_count[0] ||
		scene->stock_leg_index_offset[1] > scene->stock_index_count ||
		scene->stock_leg_index_count[1] == 0u || scene->stock_leg_index_count[1] % 3u != 0u ||
		scene->stock_leg_index_count[1] != scene->stock_index_count - scene->stock_leg_index_offset[1])
	{
		fprintf(stderr, "Stocking leg index ranges are not a contiguous triangle-aligned partition.\n");
		return 0;
	}
	for (leg = 0u; leg < 2u; ++leg)
	{
		const uint32_t index_end = scene->stock_leg_index_offset[leg] + scene->stock_leg_index_count[leg];
		const uint32_t particle_begin = leg * stride;
		const uint32_t particle_end = particle_begin + stride;

		for (i = scene->stock_leg_index_offset[leg]; i < index_end; ++i)
		{
			const uint32_t index = scene->stock_indices[i];
			if (index < particle_begin || index >= particle_end)
			{
				fprintf(stderr, "Stocking leg %u index range references the other chart.\n", leg);
				return 0;
			}
		}
	}

	referenced = (uint8_t *)calloc(scene->stock_vertex_count, sizeof(*referenced));
	if (referenced == NULL)
	{
		fprintf(stderr, "Unable to allocate stocking topology test workspace.\n");
		return 0;
	}

	for (i = 0u; i < scene->stock_vertex_count; ++i)
	{
		const SilkParticle *particle = &scene->particles[i];
		const SilkStockAttribute *attribute = &scene->stock_attributes[i];
		unsigned component;

		for (component = 0u; component < 4u; ++component)
		{
			if (!isfinite(particle->position[component]) || !isfinite(particle->rest[component]) ||
				!isfinite(particle->velocity[component]))
			{
				fprintf(stderr, "Stocking particle %u contains a non-finite component.\n", i);
				goto cleanup;
			}
		}
		for (component = 0u; component < 3u; ++component)
		{
			if (!isfinite(attribute->rest_wale[component]) || !isfinite(attribute->rise_weave[component]))
			{
				fprintf(stderr, "Stocking material attribute %u contains a non-finite component.\n", i);
				goto cleanup;
			}
		}
		if (!isfinite(scene->stock_uv[2u * i]) || !isfinite(scene->stock_uv[2u * i + 1u]))
		{
			fprintf(stderr, "Stocking UV %u contains a non-finite component.\n", i);
			goto cleanup;
		}
	}

	for (i = 0u; i < scene->stock_index_count; ++i)
	{
		const uint32_t index = scene->stock_indices[i];
		if (index >= scene->stock_vertex_count)
		{
			fprintf(stderr, "Stocking index %u references a missing particle.\n", i);
			goto cleanup;
		}
		referenced[index] = 1u;
	}

	for (i = 0u; i + 2u < scene->stock_index_count; i += 3u)
	{
		const uint32_t triangle[3] = {
			scene->stock_indices[i], scene->stock_indices[i + 1u], scene->stock_indices[i + 2u]};
		uint32_t corner;
		int is_rise_triangle = 0;

		for (corner = 0u; corner < 3u; ++corner)
		{
			const uint32_t local = triangle[corner] % stride;
			const uint32_t row = local / columns;
			const float chart_v = (float)row / (float)SILK_STOCKING_GRID_V;

			if (scene->stock_uv[2u * triangle[corner] + 1u] > chart_v + 1.0e-5f)
				is_rise_triangle = 1;
		}
		if (is_rise_triangle)
			++rise_triangle_count;
	}

	for (i = 0u; i < scene->stock_vertex_count; ++i)
	{
		const uint32_t local = i % stride;
		const uint32_t row = local / columns;
		const float chart_v = (float)row / (float)SILK_STOCKING_GRID_V;
		const int is_rise_vertex = scene->stock_uv[2u * i + 1u] > chart_v + 1.0e-5f;
		const uint32_t node_id = scene->stock_stitch_ids[i];

		if (referenced[i] && is_rise_vertex)
			++rise_vertex_count;

		if (referenced[i] && scene->particles[i].rest[1] > SILK_STOCKING_FACE_NORMAL_MINIMUM_HEIGHT)
		{
			++face_normal_vertex_count;
			if (node_id == UINT32_MAX || node_id >= scene->stitch_node_count ||
				scene->stitch_nodes[node_id].face_count == 0u)
			{
				fprintf(stderr, "Stocking upper-rise particle %u has no incident-face normal.\n", i);
				goto cleanup;
			}
		}
	}
	if (rise_vertex_count != expected_rise_vertex_count)
	{
		fprintf(stderr,
				"Stocking rise has %u vertices; expected %u for eight bands on both charts.\n",
				rise_vertex_count,
				expected_rise_vertex_count);
		goto cleanup;
	}
	if (rise_triangle_count != expected_rise_triangle_count)
	{
		fprintf(stderr,
				"Stocking rise has %u triangles; expected %u for eight bands on both charts.\n",
				rise_triangle_count,
				expected_rise_triangle_count);
		goto cleanup;
	}
	if (face_normal_vertex_count == 0u)
	{
		fprintf(stderr, "No upper-rise vertices use area-weighted incident-face normals.\n");
		goto cleanup;
	}
	if (scene->stitch_shared_node_count < SILK_PELVIC_SADDLE_GRID_V + 1u)
	{
		fprintf(stderr, "The two stocking rise charts are not joined along all saddle stations.\n");
		goto cleanup;
	}

	success = 1;

cleanup:
	free(referenced);
	return success;
}


static int silk_test_stocking_collision_normal_orientation(const SilkSceneData *scene)
{
	const uint32_t columns = SILK_STOCKING_GRID_U + 1u;
	const uint32_t stride = SILK_STOCKING_GRID_VERTEX_COUNT;
	SilkVec3 *face_normals = NULL;
	uint32_t i, leg, row, column;
	int success = 0;

	if (scene == NULL || scene->particles == NULL || scene->stock_indices == NULL ||
		scene->stock_vertex_count < SILK_STOCKING_LEG_PARTICLE_COUNT || scene->stock_index_count < 3u ||
		scene->stock_index_count % 3u != 0u)
	{
		fprintf(stderr, "Stocking collision-normal test has incomplete mesh data.\n");
		return 0;
	}

	face_normals = (SilkVec3 *)calloc(scene->stock_vertex_count, sizeof(*face_normals));
	if (face_normals == NULL)
	{
		fprintf(stderr, "Unable to allocate stocking collision-normal test workspace.\n");
		return 0;
	}

	for (i = 0u; i < scene->stock_index_count; i += 3u)
	{
		const uint32_t ia = scene->stock_indices[i];
		const uint32_t ib = scene->stock_indices[i + 1u];
		const uint32_t ic = scene->stock_indices[i + 2u];
		const SilkParticle *a, *b, *c;
		SilkVec3 ab, ac, normal;

		if (ia >= scene->stock_vertex_count || ib >= scene->stock_vertex_count || ic >= scene->stock_vertex_count)
		{
			fprintf(stderr, "Stocking triangle %u references a missing particle.\n", i / 3u);
			goto cleanup;
		}

		a = &scene->particles[ia];
		b = &scene->particles[ib];
		c = &scene->particles[ic];
		ab = (SilkVec3){b->rest[0] - a->rest[0], b->rest[1] - a->rest[1], b->rest[2] - a->rest[2]};
		ac = (SilkVec3){c->rest[0] - a->rest[0], c->rest[1] - a->rest[1], c->rest[2] - a->rest[2]};
		normal = (SilkVec3){ab.y * ac.z - ab.z * ac.y,
							ab.z * ac.x - ab.x * ac.z,
							ab.x * ac.y - ab.y * ac.x};
		face_normals[ia].x += normal.x;
		face_normals[ia].y += normal.y;
		face_normals[ia].z += normal.z;
		face_normals[ib].x += normal.x;
		face_normals[ib].y += normal.y;
		face_normals[ib].z += normal.z;
		face_normals[ic].x += normal.x;
		face_normals[ic].y += normal.y;
		face_normals[ic].z += normal.z;
	}

	for (leg = 0u; leg < 2u; leg++)
	{
		const uint32_t base = leg * stride;
		uint32_t tested = 0u;

		for (row = 76u; row <= 104u; row += 7u)
		{
			for (column = 8u; column < SILK_STOCKING_GRID_U; column += 8u)
			{
				const uint32_t id = base + row * columns + column;
				const SilkParticle *left = &scene->particles[base + row * columns + column - 1u];
				const SilkParticle *right = &scene->particles[base + row * columns + column + 1u];
				const SilkParticle *down = &scene->particles[id - columns];
				const SilkParticle *up = &scene->particles[id + columns];
				SilkVec3 across, vertical, grid_normal;
				const SilkVec3 face_normal = face_normals[id];
				float grid_length_squared, face_length_squared, alignment;

				across = (SilkVec3){right->rest[0] - left->rest[0],
									right->rest[1] - left->rest[1],
									right->rest[2] - left->rest[2]};
				vertical = (SilkVec3){up->rest[0] - down->rest[0],
									  up->rest[1] - down->rest[1],
									  up->rest[2] - down->rest[2]};
				grid_normal = (SilkVec3){across.y * vertical.z - across.z * vertical.y,
										 across.z * vertical.x - across.x * vertical.z,
										 across.x * vertical.y - across.y * vertical.x};

				grid_length_squared = grid_normal.x * grid_normal.x + grid_normal.y * grid_normal.y +
									  grid_normal.z * grid_normal.z;
				face_length_squared = face_normal.x * face_normal.x + face_normal.y * face_normal.y +
									  face_normal.z * face_normal.z;
				if (grid_length_squared < 1.0e-16f || face_length_squared < 1.0e-16f)
				{
					fprintf(stderr, "Stocking chart %u has a degenerate collision normal at particle %u.\n", leg, id);
					goto cleanup;
				}
				alignment = (grid_normal.x * face_normal.x + grid_normal.y * face_normal.y +
							 grid_normal.z * face_normal.z) /
							(sqrtf(grid_length_squared) * sqrtf(face_length_squared));
				if (!isfinite(alignment) || alignment <= 0.0f)
				{
					fprintf(stderr,
							"Stocking chart %u collision normal is inverted at particle %u (alignment=%g).\n",
							leg,
							id,
							alignment);
					goto cleanup;
				}
				tested++;
			}
		}
		if (tested < 4u)
		{
			fprintf(stderr,
					"Stocking chart %u has too few valid collision-normal samples (%u).\n",
					leg,
					tested);
			goto cleanup;
		}
	}

	success = 1;

cleanup:
	free(face_normals);
	return success;
}
static int silk_geometry_test_leg_colliders(const SilkSceneData *scene)
{
	uint32_t leg, row_index;
	const size_t expected_stride = (4u + SILK_LEG_COLLIDER_RADIAL_SAMPLES) * sizeof(float);

	if (scene == NULL || scene->leg_colliders == NULL ||
		scene->leg_collider_row_count != SILK_LEG_COLLIDER_COUNT ||
		sizeof(SilkLegColliderRow) != expected_stride)
	{
		fprintf(stderr, "Per-height leg collider storage or C/HLSL row stride is invalid.\n");
		return 0;
	}

	for (leg = 0u; leg < SILK_LEG_COLLIDER_LEG_COUNT; leg++)
	{
		for (row_index = 0u; row_index < SILK_LEG_COLLIDER_ROWS; row_index++)
		{
			const SilkLegColliderRow *row =
				&scene->leg_colliders[(size_t)leg * SILK_LEG_COLLIDER_ROWS + row_index];
			float maximum_radius = 0.0f;
			uint32_t sample;

			for (sample = 0u; sample < 3u; sample++)
			{
				if (!isfinite(row->center[sample]))
				{
					fprintf(stderr, "Leg collider %u/%u has a non-finite center or bound.\n", leg, row_index);
					return 0;
				}
			}
			if (!isfinite(row->center[3]) || row->center[3] != 0.0f)
			{
				fprintf(stderr, "Leg collider %u/%u has invalid structured-buffer padding.\n", leg, row_index);
				return 0;
			}
			for (sample = 0u; sample < SILK_LEG_COLLIDER_RADIAL_SAMPLES; sample++)
			{
				if (!isfinite(row->radial[sample]) || row->radial[sample] <= 0.0f)
				{
					fprintf(stderr, "Leg collider %u/%u radial sample %u is invalid.\n", leg, row_index, sample);
					return 0;
				}
				maximum_radius = fmaxf(maximum_radius, row->radial[sample]);
			}
			if (!isfinite(row->center[2]) || fabsf(row->center[2] - maximum_radius - 0.032f) > 1.0e-5f)
			{
				fprintf(stderr, "Leg collider %u/%u has an invalid broad-phase bound.\n", leg, row_index);
				return 0;
			}
		}
	}
	if (scene->leg_colliders[0].center[0] >= 0.0f ||
		scene->leg_colliders[SILK_LEG_COLLIDER_ROWS].center[0] <= 0.0f)
	{
		fprintf(stderr, "Left and right leg collider charts have reversed center positions.\n");
		return 0;
	}
	return 1;
}

int main(void)
{
	SilkSceneData scene = {0};
	int success = 0;

	if (!silk_scene_build(&scene))
	{
		fprintf(stderr,
				"Full native scene construction failed: body=%u/%u saddle=%u+%u briefs=%u/%u "
				"stock=%u/%u particles=%p colliders=%u stitch=%u/%u skirt=%u/%u sim=%p hem=%u/%u waistband=%u/%u.\n",
				scene.body.vertex_count,
				scene.body.index_count,
				scene.pelvic_saddle_vertex_offset,
				scene.pelvic_saddle_vertex_count,
				scene.briefs.vertex_count,
				scene.briefs.index_count,
				scene.stock_vertex_count,
				scene.stock_index_count,
				(void *)scene.particles,
				scene.leg_collider_row_count,
				scene.stitch_node_count,
				scene.stitch_shared_node_count,
				scene.skirt.vertex_count,
				scene.skirt.index_count,
				(void *)scene.skirt_sim,
				scene.hem_facing.vertex_count,
				scene.hem_facing.index_count,
				scene.waistband.vertex_count,
				scene.waistband.index_count);
		goto cleanup;
	}
	if (scene.pelvic_saddle_vertex_count != SILK_PELVIC_SADDLE_VERTEX_COUNT ||
		scene.pelvic_saddle_vertex_offset > scene.body.vertex_count ||
		scene.pelvic_saddle_vertex_count > scene.body.vertex_count - scene.pelvic_saddle_vertex_offset)
	{
		fprintf(stderr, "Pelvic saddle skin chart is not embedded in the body mesh.\n");
		goto cleanup;
	}
	if (!silk_geometry_test_mesh("body", &scene.body) || !silk_geometry_test_mesh("briefs", &scene.briefs) ||
		!silk_geometry_test_body_registration(&scene) ||
		!silk_geometry_test_body_leg_normal_seams(&scene) ||
		!silk_geometry_test_body_unreferenced_medial_normals(&scene) || !silk_geometry_test_mesh("skirt", &scene.skirt) ||
		!silk_geometry_test_mesh("hem facing", &scene.hem_facing) ||
		!silk_geometry_test_mesh("waistband", &scene.waistband) || !silk_geometry_test_stocking(&scene) ||
		!silk_test_stocking_collision_normal_orientation(&scene) || !silk_geometry_test_leg_colliders(&scene))
		goto cleanup;

	printf("native scene geometry tests passed: body=%u briefs=%u stocking=%u/%u colliders=%u skirt=%u\n",
		   scene.body.vertex_count, scene.briefs.vertex_count, scene.stock_vertex_count, scene.stock_index_count,
		   scene.leg_collider_row_count, scene.skirt.vertex_count);
	success = 1;

cleanup:
	silk_scene_destroy(&scene);
	return success ? 0 : 1;
}
