#include "stocking.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SILK_STOCKING_PI 3.14159265358979323846264338327950288
#define SILK_STOCKING_TAU (2.0 * SILK_STOCKING_PI)
#define SILK_STOCKING_SADDLE_ANGLE (0.75 * SILK_STOCKING_PI)
#define SILK_STOCKING_SADDLE_ANGLE_EPSILON 0.00001
#define SILK_STOCKING_RISE_THRESHOLD_Y 2.72
#define SILK_STOCKING_INVALID_NODE UINT32_MAX
#define SILK_STOCKING_PICK_TOLERANCE 0.0001

static int silk_stocking_is_finite_vec3(SilkVec3 value)
{
	return isfinite((double)value.x) &&
		isfinite((double)value.y) &&
		isfinite((double)value.z);
}

static int silk_stocking_patch_is_empty(const SilkStockingPatch *patch)
{
	return patch != NULL &&
		patch->nodes == NULL &&
		patch->neighbors == NULL &&
		patch->contact_face_position_offsets == NULL &&
		patch->node_count == 0u &&
		patch->neighbor_count == 0u &&
		patch->contact_face_count == 0u &&
		patch->anchor_position_offset == 0u &&
		patch->side == 0 &&
		patch->initialized == 0;
}

void silk_stocking_destroy_patch(SilkStockingPatch *patch)
{
	if (patch == NULL)
		return;

	free(patch->nodes);
	free(patch->neighbors);
	free(patch->contact_face_position_offsets);
	memset(patch, 0, sizeof(*patch));
}

static int silk_stocking_validate_leg_pick(
	const SilkProfileSet *profiles,
	const SilkStockingMesh *mesh,
	const SilkRendererPick *pick,
	size_t *center_x,
	size_t *center_y,
	float *radius)
{
	const size_t columns = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS;
	const size_t rows = (size_t)SILK_GEOMETRY_LEG_GRID_ROWS;
	const size_t vertex_count = (size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT;
	SilkCurveView leg_curve;
	double barycentric_sum = 0.0;
	double interpolated_uv[2] = {0.0, 0.0};
	double interpolated_position[3] = {0.0, 0.0, 0.0};
	size_t index_offset;
	size_t corner;
	float sampled_radius;

	if (profiles == NULL || profiles->initialized != 1 ||
		mesh == NULL || pick == NULL || center_x == NULL ||
		center_y == NULL || radius == NULL ||
		(pick->surface != SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT &&
			pick->surface != SILK_RENDERER_PICK_SURFACE_STOCKING_RIGHT) ||
		pick->disposition != SILK_RENDERER_PICK_DISPOSITION_STOCKING ||
		mesh->side != (pick->surface == SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT ? -1 : 1) ||
		mesh->vertex_count != vertex_count ||
		mesh->rest_positions == NULL ||
		mesh->rest_normals == NULL ||
		mesh->uvs == NULL ||
		mesh->indices == NULL ||
		mesh->index_count < 3u ||
		mesh->index_count % 3u != 0u ||
		!silk_stocking_is_finite_vec3(pick->position) ||
		!isfinite((double)pick->uv[0]) ||
		!isfinite((double)pick->uv[1]) ||
		pick->uv[0] < 0.0f || pick->uv[0] > 1.0f ||
		pick->uv[1] < 0.0f || pick->uv[1] > 1.0f ||
		pick->position.y < 0.02f ||
		pick->position.y > (float)SILK_STOCKING_RISE_THRESHOLD_Y ||
		pick->triangle_index >= mesh->index_count / 3u ||
		!silk_profile_get_leg_curve(profiles, &leg_curve))
	{
		return 0;
	}

	index_offset = pick->triangle_index * 3u;
	for (corner = 0u; corner < 3u; ++corner)
	{
		const uint32_t vertex_index = mesh->indices[index_offset + corner];
		const double weight = (double)pick->barycentric[corner];
		SilkVec3 position;
		float u;
		float v;

		if (vertex_index >= vertex_count ||
			vertex_index != pick->vertex_indices[corner] ||
			!isfinite(weight) || weight < -1.0e-5 || weight > 1.00001)
		{
			return 0;
		}

		position = mesh->rest_positions[vertex_index];
		u = mesh->uvs[(size_t)vertex_index * 2u];
		v = mesh->uvs[(size_t)vertex_index * 2u + 1u];
		if (!silk_stocking_is_finite_vec3(position) ||
			!silk_stocking_is_finite_vec3(mesh->rest_normals[vertex_index]) ||
			!isfinite((double)u) || !isfinite((double)v))
		{
			return 0;
		}

		barycentric_sum += weight;
		interpolated_uv[0] += weight * (double)u;
		interpolated_uv[1] += weight * (double)v;
		interpolated_position[0] += weight * (double)position.x;
		interpolated_position[1] += weight * (double)position.y;
		interpolated_position[2] += weight * (double)position.z;
	}

	if (!isfinite(barycentric_sum) ||
		fabs(barycentric_sum - 1.0) > 1.0e-4 ||
		!isfinite(interpolated_uv[0]) ||
		!isfinite(interpolated_uv[1]) ||
		!isfinite(interpolated_position[0]) ||
		!isfinite(interpolated_position[1]) ||
		!isfinite(interpolated_position[2]) ||
		fabs(interpolated_uv[0] - (double)pick->uv[0]) > SILK_STOCKING_PICK_TOLERANCE ||
		fabs(interpolated_uv[1] - (double)pick->uv[1]) > SILK_STOCKING_PICK_TOLERANCE ||
		fabs(interpolated_position[0] - (double)pick->position.x) > SILK_STOCKING_PICK_TOLERANCE ||
		fabs(interpolated_position[1] - (double)pick->position.y) > SILK_STOCKING_PICK_TOLERANCE ||
		fabs(interpolated_position[2] - (double)pick->position.z) > SILK_STOCKING_PICK_TOLERANCE ||
		interpolated_position[1] > SILK_STOCKING_RISE_THRESHOLD_Y)
	{
		return 0;
	}

	*center_x = (size_t)floor((double)pick->uv[0] * (double)columns + 0.5);
	*center_y = (size_t)floor((double)pick->uv[1] * (double)rows + 0.5);
	if (*center_x > columns || *center_y > rows ||
		!silk_geometry_sample_curve(
			&leg_curve,
			pick->uv[1] * (float)SILK_GEOMETRY_TORSO_HEIGHT,
			SILK_LEG_PROFILE_FRONT,
			&sampled_radius) ||
		!isfinite((double)sampled_radius) || sampled_radius <= 0.0f)
	{
		return 0;
	}

	*radius = sampled_radius;
	return 1;
}

int silk_stocking_build_leg_patch(
	const SilkProfileSet *profiles,
	const SilkStockingMesh *mesh,
	const SilkRendererPick *pick,
	SilkStockingPatch *result)
{
	const size_t columns = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS;
	const size_t rows = (size_t)SILK_GEOMETRY_LEG_GRID_ROWS;
	const size_t stride = columns + 1u;
	const size_t vertex_count = (size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT;
	SilkStockingPatch temporary = {0};
	uint32_t *vertex_to_node = NULL;
	size_t center_x;
	size_t center_y;
	float radius;
	double reach;
	double column_extent;
	double row_extent;
	int64_t first_column;
	int64_t last_column;
	size_t first_row;
	size_t last_row;
	size_t column_candidates;
	size_t row_candidates;
	size_t candidate_capacity;
	size_t row;
	size_t node_index;
	size_t neighbor_capacity;
	size_t contact_offset_capacity;

	if (!silk_stocking_patch_is_empty(result) ||
		!silk_stocking_validate_leg_pick(
			profiles, mesh, pick, &center_x, &center_y, &radius))
	{
		return 0;
	}

	reach = fmin(0.68, 2.6 * (double)radius);
	column_extent = ceil(
		(double)columns * reach / (SILK_STOCKING_TAU * (double)radius));
	row_extent = ceil(
		(double)rows * 0.73 / (double)SILK_GEOMETRY_TORSO_HEIGHT);
	if (!isfinite(reach) || !isfinite(column_extent) || !isfinite(row_extent) ||
		reach <= 0.0 || column_extent < 0.0 || row_extent < 0.0 ||
		column_extent >= (double)columns || row_extent >= (double)rows)
	{
		return 0;
	}

	first_column = (int64_t)center_x - (int64_t)column_extent;
	last_column = (int64_t)center_x + (int64_t)column_extent;
	first_row = center_y > (size_t)row_extent ?
		center_y - (size_t)row_extent : 1u;
	if (first_row < 1u)
		first_row = 1u;
	last_row = center_y + (size_t)row_extent;
	if (last_row >= rows)
		last_row = rows - 1u;
	if (first_row > last_row || first_column > last_column)
		return 0;

	column_candidates = (size_t)(last_column - first_column + 1);
	row_candidates = last_row - first_row + 1u;
	if (column_candidates == 0u || row_candidates == 0u ||
		column_candidates > SIZE_MAX / row_candidates)
	{
		return 0;
	}
	candidate_capacity = column_candidates * row_candidates;
	if (candidate_capacity > (size_t)UINT32_MAX ||
		candidate_capacity > SIZE_MAX / sizeof(*temporary.nodes) ||
		vertex_count > SIZE_MAX / sizeof(*vertex_to_node))
	{
		return 0;
	}

	temporary.nodes = (SilkStockingPatchNode *)calloc(
		candidate_capacity, sizeof(*temporary.nodes));
	vertex_to_node = (uint32_t *)malloc(
		vertex_count * sizeof(*vertex_to_node));
	if (temporary.nodes == NULL || vertex_to_node == NULL)
		goto failure;

	for (node_index = 0u; node_index < vertex_count; ++node_index)
		vertex_to_node[node_index] = SILK_STOCKING_INVALID_NODE;

	for (row = first_row; row <= last_row; ++row)
	{
		int64_t unwrapped_column;

		for (unwrapped_column = first_column;
			unwrapped_column <= last_column;
			++unwrapped_column)
		{
			const size_t column = (size_t)(
				(unwrapped_column + (int64_t)columns) % (int64_t)columns);
			const size_t vertex_index = row * stride + column;
			const double angle =
				((double)column / (double)columns - 0.5) * SILK_STOCKING_TAU;
			const double leg_azimuth = atan2(
				cos(angle), (double)mesh->side * sin(angle));
			const double dx =
				((double)unwrapped_column / (double)columns - (double)pick->uv[0]) *
				SILK_STOCKING_TAU * (double)radius;
			const double dy =
				((double)row / (double)rows - (double)pick->uv[1]) *
				(double)SILK_GEOMETRY_TORSO_HEIGHT;
			const double distance = hypot(dx / reach, dy / 0.73);
			const double weight_base = 1.0 - distance;
			const double weight = pow(weight_base, 2.35);
			const double load_weight = pow(weight_base, 1.35);
			const SilkVec3 normal = mesh->rest_normals[vertex_index];
			SilkStockingPatchNode *node;

			if (row > (size_t)SILK_GEOMETRY_LEG_SADDLE_START_ROW &&
				fabs(leg_azimuth) >
					SILK_STOCKING_SADDLE_ANGLE + SILK_STOCKING_SADDLE_ANGLE_EPSILON)
			{
				continue;
			}
			if (!isfinite(distance) || distance >= 1.0)
				continue;
			if (!silk_stocking_is_finite_vec3(mesh->rest_positions[vertex_index]) ||
				!silk_stocking_is_finite_vec3(normal) ||
				!isfinite(weight) || !isfinite(load_weight) ||
				temporary.node_count >= candidate_capacity ||
				temporary.node_count >= (size_t)UINT32_MAX)
			{
				goto failure;
			}

			node = &temporary.nodes[temporary.node_count];
			node->vertex_index = (uint32_t)vertex_index;
			node->row = (uint32_t)row;
			node->weight = (float)weight;
			node->load_weight = (float)load_weight;
			node->rest_normal = normal;
			node->displacement = (SilkVec3){0.0f, 0.0f, 0.0f};
			node->velocity = (SilkVec3){0.0f, 0.0f, 0.0f};
			vertex_to_node[vertex_index] = (uint32_t)temporary.node_count;
			++temporary.node_count;
		}
	}

	if (temporary.node_count == 0u ||
		temporary.node_count > SIZE_MAX / 4u)
	{
		goto failure;
	}

	neighbor_capacity = temporary.node_count * 4u;
	contact_offset_capacity = temporary.node_count * 4u;
	if (neighbor_capacity > SIZE_MAX / sizeof(*temporary.neighbors) ||
		contact_offset_capacity > SIZE_MAX / sizeof(*temporary.contact_face_position_offsets))
	{
		goto failure;
	}

	temporary.neighbors = (uint32_t *)malloc(
		neighbor_capacity * sizeof(*temporary.neighbors));
	temporary.contact_face_position_offsets = (uint32_t *)malloc(
		contact_offset_capacity * sizeof(*temporary.contact_face_position_offsets));
	if (temporary.neighbors == NULL ||
		temporary.contact_face_position_offsets == NULL)
	{
		goto failure;
	}

	for (node_index = 0u; node_index < temporary.node_count; ++node_index)
	{
		SilkStockingPatchNode *node = &temporary.nodes[node_index];
		const size_t vertex_index = (size_t)node->vertex_index;
		const size_t column = vertex_index % stride;
		const size_t row_start = vertex_index - column;
		const size_t candidate_vertices[4] = {
			row_start + (column + columns - 1u) % columns,
			row_start + (column + 1u) % columns,
			vertex_index - stride,
			vertex_index + stride
		};
		size_t neighbor_index;

		node->neighbor_offset = temporary.neighbor_count;
		for (neighbor_index = 0u; neighbor_index < 4u; ++neighbor_index)
		{
			const uint32_t local_index = vertex_to_node[candidate_vertices[neighbor_index]];
			if (local_index != SILK_STOCKING_INVALID_NODE)
			{
				if (temporary.neighbor_count >= neighbor_capacity)
					goto failure;
				temporary.neighbors[temporary.neighbor_count++] = local_index;
				++node->neighbor_count;
			}
		}
	}

	for (node_index = 0u; node_index < temporary.node_count; ++node_index)
	{
		const size_t vertex_index = (size_t)temporary.nodes[node_index].vertex_index;
		const size_t column = vertex_index % stride;
		const size_t row_start = vertex_index - column;
		const size_t right = row_start + (column + 1u) % columns;
		const size_t top = vertex_index + stride;
		const size_t diagonal = right + stride;
		const uint32_t vertices[4] = {
			(uint32_t)vertex_index,
			(uint32_t)right,
			(uint32_t)top,
			(uint32_t)diagonal
		};
		size_t corner;
		int complete_face = 1;

		for (corner = 0u; corner < 4u; ++corner)
		{
			if (vertices[corner] >= (uint32_t)vertex_count ||
				vertex_to_node[vertices[corner]] == SILK_STOCKING_INVALID_NODE ||
				vertices[corner] > UINT32_MAX / 3u)
			{
				complete_face = 0;
				break;
			}
		}
		if (complete_face)
		{
			if (temporary.contact_face_count >= contact_offset_capacity / 4u)
				goto failure;
			for (corner = 0u; corner < 4u; ++corner)
			{
				temporary.contact_face_position_offsets[
					temporary.contact_face_count * 4u + corner] =
					vertices[corner] * 3u;
			}
			++temporary.contact_face_count;
		}
	}

	temporary.anchor_position_offset =
		3u * (center_y * stride + center_x);
	temporary.side = mesh->side;
	temporary.initialized = 1;
	free(vertex_to_node);
	*result = temporary;
	return 1;

failure:
	free(vertex_to_node);
	silk_stocking_destroy_patch(&temporary);
	return 0;
}
