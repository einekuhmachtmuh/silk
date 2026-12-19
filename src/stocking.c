#include "stocking.h"
#include "silk_math.h"

#include <float.h>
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


#define SILK_STOCKING_RISE_TIGHTS_TOP_Y 4.015
#define SILK_STOCKING_RISE_TIGHTS_TOP_EPSILON 0.012
#define SILK_STOCKING_VISITED_WITHOUT_PATCH (UINT32_MAX - 1u)

static int silk_stocking_rise_patch_is_empty(const SilkStockingRisePatch *patch)
{
	return patch != NULL &&
		patch->nodes == NULL &&
		patch->neighbors == NULL &&
		patch->copies == NULL &&
		patch->node_count == 0u &&
		patch->neighbor_count == 0u &&
		patch->copy_count == 0u &&
		patch->anchor_position_offset == 0u &&
		patch->anchor_chart_index == 0u &&
		patch->mesh_mask == 0u &&
		patch->initialized == 0;
}

void silk_stocking_destroy_rise_patch(SilkStockingRisePatch *patch)
{
	if (patch == NULL)
		return;

	free(patch->nodes);
	free(patch->neighbors);
	free(patch->copies);
	memset(patch, 0, sizeof(*patch));
}

static int silk_stocking_validate_rise_pick(
	const SilkStockingMesh meshes[2],
	const SilkRiseStitchGraph *graph,
	const SilkRendererPick *pick,
	uint32_t *chart_index,
	uint32_t *anchor_vertex,
	uint32_t *anchor_stitch)
{
	const SilkStockingMesh *mesh;
	const uint32_t *rise_ids;
	double barycentric_sum = 0.0;
	double interpolated_uv[2] = {0.0, 0.0};
	double interpolated_position[3] = {0.0, 0.0, 0.0};
	size_t index_offset;
	size_t corner;
	uint32_t selected_chart;
	uint32_t selected_vertex;
	uint32_t selected_stitch;

	if (meshes == NULL || graph == NULL || pick == NULL ||
		chart_index == NULL || anchor_vertex == NULL || anchor_stitch == NULL ||
		graph->node_count == 0u ||
		graph->node_count >= (size_t)SILK_STOCKING_VISITED_WITHOUT_PATCH ||
		graph->left_rise_ids == NULL || graph->right_rise_ids == NULL ||
		graph->nodes == NULL || graph->copies == NULL ||
		(graph->adjacent_count > 0u && graph->adjacent_ids == NULL) ||
		graph->copy_count == 0u ||
		(pick->surface != SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT &&
		 pick->surface != SILK_RENDERER_PICK_SURFACE_STOCKING_RIGHT) ||
		pick->disposition != SILK_RENDERER_PICK_DISPOSITION_STOCKING ||
		!silk_stocking_is_finite_vec3(pick->position) ||
		!isfinite((double)pick->uv[0]) ||
		!isfinite((double)pick->uv[1]) ||
		pick->uv[0] < 0.0f || pick->uv[0] > 1.0f ||
		pick->uv[1] < 0.0f || pick->uv[1] > 1.0f ||
		pick->position.y <= 2.72f)
	{
		return 0;
	}

	selected_chart = pick->surface == SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT ? 0u : 1u;
	if (meshes[0].side != -1 || meshes[1].side != 1 ||
		meshes[0].rest_positions == NULL || meshes[0].rest_normals == NULL ||
		meshes[0].uvs == NULL || meshes[0].indices == NULL ||
		meshes[1].rest_positions == NULL || meshes[1].rest_normals == NULL ||
		meshes[1].uvs == NULL || meshes[1].indices == NULL ||
		meshes[0].vertex_count != graph->left_vertex_count ||
		meshes[1].vertex_count != graph->right_vertex_count ||
		meshes[selected_chart].index_count < 3u ||
		meshes[selected_chart].index_count % 3u != 0u ||
		pick->triangle_index >= meshes[selected_chart].index_count / 3u)
	{
		return 0;
	}

	mesh = &meshes[selected_chart];
	rise_ids = selected_chart == 0u ? graph->left_rise_ids : graph->right_rise_ids;
	index_offset = pick->triangle_index * 3u;
	for (corner = 0u; corner < 3u; ++corner)
	{
		const uint32_t vertex_index = mesh->indices[index_offset + corner];
		const double weight = (double)pick->barycentric[corner];
		const SilkVec3 position = vertex_index < mesh->vertex_count ?
			mesh->rest_positions[vertex_index] : (SilkVec3){NAN, NAN, NAN};
		const float u = vertex_index < mesh->vertex_count ?
			mesh->uvs[(size_t)vertex_index * 2u] : NAN;
		const float v = vertex_index < mesh->vertex_count ?
			mesh->uvs[(size_t)vertex_index * 2u + 1u] : NAN;

		if (vertex_index != pick->vertex_indices[corner] ||
			vertex_index >= mesh->vertex_count ||
			!isfinite(weight) || weight < -1.0e-5 || weight > 1.00001 ||
			!silk_stocking_is_finite_vec3(position) ||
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

	{
		size_t maximum_corner = 0u;
		for (corner = 1u; corner < 3u; ++corner)
			if (pick->barycentric[corner] > pick->barycentric[maximum_corner])
				maximum_corner = corner;
		selected_vertex = pick->vertex_indices[maximum_corner];
	}
	if ((size_t)selected_vertex >= mesh->vertex_count)
		return 0;
	selected_stitch = rise_ids[selected_vertex];
	if (!isfinite(barycentric_sum) ||
		fabs(barycentric_sum - 1.0) > 1.0e-4 ||
		!isfinite(interpolated_uv[0]) || !isfinite(interpolated_uv[1]) ||
		!isfinite(interpolated_position[0]) ||
		!isfinite(interpolated_position[1]) ||
		!isfinite(interpolated_position[2]) ||
		fabs(interpolated_uv[0] - (double)pick->uv[0]) > SILK_STOCKING_PICK_TOLERANCE ||
		fabs(interpolated_uv[1] - (double)pick->uv[1]) > SILK_STOCKING_PICK_TOLERANCE ||
		fabs(interpolated_position[0] - (double)pick->position.x) > SILK_STOCKING_PICK_TOLERANCE ||
		fabs(interpolated_position[1] - (double)pick->position.y) > SILK_STOCKING_PICK_TOLERANCE ||
		fabs(interpolated_position[2] - (double)pick->position.z) > SILK_STOCKING_PICK_TOLERANCE ||
		!isfinite((double)mesh->rest_positions[selected_vertex].y) ||
		selected_stitch == SILK_GEOMETRY_INVALID_RISE_ID ||
		(size_t)selected_stitch >= graph->node_count)
	{
		return 0;
	}

	*chart_index = selected_chart;
	*anchor_vertex = selected_vertex;
	*anchor_stitch = selected_stitch;
	return 1;
}

int silk_stocking_build_rise_patch(
	const SilkRiseStitchGraph *graph,
	const SilkStockingMesh meshes[2],
	const SilkRendererPick *pick,
	SilkStockingRisePatch *result)
{
	SilkStockingRisePatch temporary = {0};
	uint32_t *queue = NULL;
	uint32_t *local_indices = NULL;
	size_t queue_count = 0u;
	size_t queue_cursor;
	uint32_t anchor_chart;
	uint32_t anchor_vertex;
	uint32_t anchor_stitch;
	size_t copy_capacity = 0u;
	size_t neighbor_capacity = 0u;
	size_t node_index;

	if (!silk_stocking_rise_patch_is_empty(result) ||
		!silk_stocking_validate_rise_pick(
			meshes, graph, pick, &anchor_chart, &anchor_vertex, &anchor_stitch) ||
		graph->node_count > SIZE_MAX / sizeof(*temporary.nodes) ||
		graph->node_count > SIZE_MAX / sizeof(*queue) ||
		graph->node_count > SIZE_MAX / sizeof(*local_indices))
	{
		return 0;
	}

	temporary.nodes = (SilkStockingRisePatchNode *)calloc(
		graph->node_count, sizeof(*temporary.nodes));
	queue = (uint32_t *)malloc(graph->node_count * sizeof(*queue));
	local_indices = (uint32_t *)malloc(graph->node_count * sizeof(*local_indices));
	if (temporary.nodes == NULL || queue == NULL || local_indices == NULL)
		goto failure;

	for (node_index = 0u; node_index < graph->node_count; ++node_index)
		local_indices[node_index] = SILK_STOCKING_INVALID_NODE;
	queue[queue_count++] = anchor_stitch;
	local_indices[anchor_stitch] = SILK_STOCKING_VISITED_WITHOUT_PATCH;

	for (queue_cursor = 0u; queue_cursor < queue_count; ++queue_cursor)
	{
		const uint32_t stitch_id = queue[queue_cursor];
		const SilkRiseStitchNode *stitch = &graph->nodes[stitch_id];
		const SilkRiseStitchCopy *representative_copy;
		const SilkStockingMesh *representative_mesh;
		SilkVec3 position;
		SilkVec3 normal;
		double dx;
		double dy;
		double dz;
		double distance;
		double weight_base;
		double weight;
		double load_weight;
		size_t adjacent_index;
		uint32_t representative_chart;
		uint32_t representative_vertex;

		if (stitch->copy_count == 0u ||
			stitch->copy_offset > graph->copy_count ||
			stitch->copy_count > graph->copy_count - stitch->copy_offset ||
			stitch->adjacent_offset > graph->adjacent_count ||
			stitch->adjacent_count > graph->adjacent_count - stitch->adjacent_offset)
		{
			goto failure;
		}

		representative_copy = &graph->copies[stitch->copy_offset];
		representative_chart = representative_copy->chart_index;
		representative_vertex = representative_copy->vertex_index;
		if (representative_chart > 1u ||
			(size_t)representative_vertex >= meshes[representative_chart].vertex_count)
		{
			goto failure;
		}
		representative_mesh = &meshes[representative_chart];
		position = representative_mesh->rest_positions[representative_vertex];
		normal = representative_mesh->rest_normals[representative_vertex];
		if (!silk_stocking_is_finite_vec3(position) ||
			!silk_stocking_is_finite_vec3(normal))
		{
			goto failure;
		}

		dx = ((double)position.x - (double)pick->position.x) / 0.68;
		dy = ((double)position.y - (double)pick->position.y) / 0.73;
		dz = ((double)position.z - (double)pick->position.z) / 0.68;
		distance = sqrt(dx * dx + dy * dy + dz * dz);
		if (!isfinite(distance))
			goto failure;
		if (distance >= 1.0)
			continue;

		for (adjacent_index = 0u;
			adjacent_index < stitch->adjacent_count;
			++adjacent_index)
		{
			const uint32_t adjacent_id =
				graph->adjacent_ids[stitch->adjacent_offset + adjacent_index];
			if ((size_t)adjacent_id >= graph->node_count)
				goto failure;
			if (local_indices[adjacent_id] == SILK_STOCKING_INVALID_NODE)
			{
				if (queue_count >= graph->node_count)
					goto failure;
				local_indices[adjacent_id] = SILK_STOCKING_VISITED_WITHOUT_PATCH;
				queue[queue_count++] = adjacent_id;
			}
		}

		/*
		 * silk.html: tightsTop = skirtFrontWaist - .023 = 4.015;
		 * risePatch still traverses adjacency above this row but does not
		 * add those samples to the dynamic patch.
		 */
		if ((double)position.y >=
			SILK_STOCKING_RISE_TIGHTS_TOP_Y - SILK_STOCKING_RISE_TIGHTS_TOP_EPSILON)
		{
			continue;
		}

		weight_base = 1.0 - distance;
		weight = pow(weight_base, 2.35);
		load_weight = pow(weight_base, 1.35);
		if (!isfinite(weight) || !isfinite(load_weight) ||
			weight <= 0.0 || load_weight <= 0.0 ||
			temporary.node_count >= (size_t)UINT32_MAX - 1u)
		{
			goto failure;
		}

		temporary.nodes[temporary.node_count] = (SilkStockingRisePatchNode){
			stitch_id,
			representative_vertex,
			representative_chart,
			representative_vertex / (uint32_t)(SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u),
			0u,
			0u,
			0u,
			stitch->copy_count,
			(float)weight,
			(float)load_weight,
			normal,
			{0.0f, 0.0f, 0.0f},
			{0.0f, 0.0f, 0.0f}
		};
		local_indices[stitch_id] = (uint32_t)temporary.node_count;
		++temporary.node_count;
		if (stitch->copy_count > SIZE_MAX - copy_capacity ||
			stitch->adjacent_count > SIZE_MAX - neighbor_capacity)
		{
			goto failure;
		}
		copy_capacity += stitch->copy_count;
		neighbor_capacity += stitch->adjacent_count;
	}

	if (temporary.node_count == 0u ||
		copy_capacity > SIZE_MAX / sizeof(*temporary.copies) ||
		neighbor_capacity > SIZE_MAX / sizeof(*temporary.neighbors))
	{
		goto failure;
	}

	temporary.copies = (SilkRiseStitchCopy *)malloc(
		copy_capacity * sizeof(*temporary.copies));
	if (neighbor_capacity > 0u)
	{
		temporary.neighbors = (uint32_t *)malloc(
			neighbor_capacity * sizeof(*temporary.neighbors));
		if (temporary.neighbors == NULL)
			goto failure;
	}
	if (temporary.copies == NULL)
		goto failure;

	for (node_index = 0u; node_index < temporary.node_count; ++node_index)
	{
		SilkStockingRisePatchNode *patch_node = &temporary.nodes[node_index];
		const SilkRiseStitchNode *stitch = &graph->nodes[patch_node->stitch_id];
		size_t copy_index;
		size_t adjacent_index;

		patch_node->copy_offset = temporary.copy_count;
		for (copy_index = 0u; copy_index < stitch->copy_count; ++copy_index)
		{
			const SilkRiseStitchCopy *copy =
				&graph->copies[stitch->copy_offset + copy_index];
			if (copy->chart_index > 1u ||
				(size_t)copy->vertex_index >= meshes[copy->chart_index].vertex_count ||
				temporary.copy_count >= copy_capacity)
			{
				goto failure;
			}
			temporary.copies[temporary.copy_count++] = *copy;
			temporary.mesh_mask |= 1u << copy->chart_index;
		}

		patch_node->neighbor_offset = temporary.neighbor_count;
		for (adjacent_index = 0u;
			adjacent_index < stitch->adjacent_count;
			++adjacent_index)
		{
			const uint32_t adjacent_id =
				graph->adjacent_ids[stitch->adjacent_offset + adjacent_index];
			const uint32_t local_index = local_indices[adjacent_id];
			if (local_index != SILK_STOCKING_INVALID_NODE &&
				local_index != SILK_STOCKING_VISITED_WITHOUT_PATCH)
			{
				if ((size_t)local_index >= temporary.node_count ||
					temporary.neighbor_count >= neighbor_capacity)
				{
					goto failure;
				}
				temporary.neighbors[temporary.neighbor_count++] = local_index;
				++patch_node->neighbor_count;
			}
		}
	}

	temporary.anchor_position_offset = (size_t)anchor_vertex * 3u;
	temporary.anchor_chart_index = anchor_chart;
	temporary.initialized = 1;

	free(queue);
	free(local_indices);
	*result = temporary;
	return 1;

failure:
	free(queue);
	free(local_indices);
	silk_stocking_destroy_rise_patch(&temporary);
	return 0;
}

/*
 * Capture a fixed camera-facing plane at the selected rest-pose hit. The
 * renderer currently has an identity body transform; callers pass the
 * active body orientation when updating the target.
 */
int silk_stocking_begin_drag(
	const SilkRendererPick *pick,
	SilkVec3 camera_forward,
	SilkStockingDrag *result)
{
	SilkStockingDrag temporary = {0};
	SilkVec3 plane_normal;
	double normal_length_squared;

	if (pick == NULL || result == NULL || result->initialized != 0 ||
		pick->disposition != SILK_RENDERER_PICK_DISPOSITION_STOCKING ||
		(pick->surface != SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT &&
			pick->surface != SILK_RENDERER_PICK_SURFACE_STOCKING_RIGHT) ||
		!silk_stocking_is_finite_vec3(pick->position) ||
		!silk_stocking_is_finite_vec3(camera_forward) ||
		!silk_math_normalize_vec3(camera_forward, &plane_normal))
		return 0;

	normal_length_squared =
		(double)plane_normal.x * (double)plane_normal.x +
		(double)plane_normal.y * (double)plane_normal.y +
		(double)plane_normal.z * (double)plane_normal.z;
	if (!isfinite(normal_length_squared) || normal_length_squared <= 1.0e-20)
		return 0;

	temporary.world_anchor = pick->position;
	temporary.plane_normal_world = plane_normal;
	temporary.initialized = 1;
	temporary.held = 1;
	*result = temporary;
	return 1;
}

static int silk_stocking_rotate_vector_by_inverse_quaternion(
	SilkQuaternion orientation,
	SilkVec3 value,
	SilkVec3 *result)
{
	double length_squared;
	double inverse_length;
	double qx;
	double qy;
	double qz;
	double qw;
	double tx;
	double ty;
	double tz;
	double x;
	double y;
	double z;

	if (result == NULL ||
		!isfinite(orientation.x) || !isfinite(orientation.y) ||
		!isfinite(orientation.z) || !isfinite(orientation.w) ||
		!silk_stocking_is_finite_vec3(value))
		return 0;

	length_squared =
		(double)orientation.x * (double)orientation.x +
		(double)orientation.y * (double)orientation.y +
		(double)orientation.z * (double)orientation.z +
		(double)orientation.w * (double)orientation.w;
	if (!isfinite(length_squared) || length_squared <= 1.0e-24)
		return 0;

	inverse_length = 1.0 / sqrt(length_squared);
	qx = -(double)orientation.x * inverse_length;
	qy = -(double)orientation.y * inverse_length;
	qz = -(double)orientation.z * inverse_length;
	qw = (double)orientation.w * inverse_length;

	/* q is the normalized conjugate; rotate with v + 2w(q.xyz x v) + q.xyz x 2(q.xyz x v). */
	tx = 2.0 * (qy * (double)value.z - qz * (double)value.y);
	ty = 2.0 * (qz * (double)value.x - qx * (double)value.z);
	tz = 2.0 * (qx * (double)value.y - qy * (double)value.x);
	x = (double)value.x + qw * tx + qy * tz - qz * ty;
	y = (double)value.y + qw * ty + qz * tx - qx * tz;
	z = (double)value.z + qw * tz + qx * ty - qy * tx;

	if (!isfinite(x) || !isfinite(y) || !isfinite(z) ||
		fabs(x) > FLT_MAX || fabs(y) > FLT_MAX || fabs(z) > FLT_MAX)
		return 0;

	*result = (SilkVec3){(float)x, (float)y, (float)z};
	return 1;
}

int silk_stocking_update_drag_target(
	const SilkCamera *camera,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels,
	SilkQuaternion body_orientation,
	SilkStockingDrag *drag)
{
	const double drag_limit = 0.29 + 0.56 * 0.65 + 120.0 * 0.0022;
	SilkStockingDrag temporary;
	SilkRendererRay ray;
	SilkVec3 intersection;
	SilkVec3 raw_delta;
	SilkVec3 bounded_delta;
	SilkVec3 target_world;
	SilkVec3 target_body_local;
	double delta_x;
	double delta_y;
	double delta_z;
	double raw_length;
	double bounded_length;
	double scale;
	double depth;
	double tension;

	if (camera == NULL || drag == NULL || drag->initialized != 1 || drag->held != 1 ||
		!silk_renderer_build_pointer_ray(
			camera,
			pointer_x_pixels,
			pointer_y_pixels,
			viewport_width_pixels,
			viewport_height_pixels,
			&ray) ||
		!silk_renderer_intersect_ray_plane(
			&ray,
			drag->world_anchor,
			drag->plane_normal_world,
			&intersection))
		return 0;

	delta_x = (double)intersection.x - (double)drag->world_anchor.x;
	delta_y = (double)intersection.y - (double)drag->world_anchor.y;
	delta_z = (double)intersection.z - (double)drag->world_anchor.z;
	raw_length = sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);
	if (!isfinite(raw_length) || raw_length > FLT_MAX || drag_limit <= 0.0)
		return 0;

	bounded_length = fmin(raw_length, drag_limit);
	scale = raw_length > drag_limit ? drag_limit / raw_length : 1.0;
	depth = 0.016 + fmin(0.40, bounded_length * 0.57);
	tension = raw_length / drag_limit;
	if (!isfinite(depth) || !isfinite(tension) || tension > FLT_MAX)
		return 0;

	raw_delta = (SilkVec3){
		(float)delta_x,
		(float)delta_y,
		(float)delta_z};
	bounded_delta = (SilkVec3){
		(float)(delta_x * scale),
		(float)(delta_y * scale),
		(float)(delta_z * scale)};
	target_world = (SilkVec3){
		(float)((double)bounded_delta.x -
			(double)drag->plane_normal_world.x * depth),
		(float)((double)bounded_delta.y -
			(double)drag->plane_normal_world.y * depth),
		(float)((double)bounded_delta.z -
			(double)drag->plane_normal_world.z * depth)};
	if (!silk_stocking_is_finite_vec3(raw_delta) ||
		!silk_stocking_is_finite_vec3(bounded_delta) ||
		!silk_stocking_is_finite_vec3(target_world) ||
		!silk_stocking_rotate_vector_by_inverse_quaternion(
			body_orientation, target_world, &target_body_local))
		return 0;

	temporary = *drag;
	temporary.raw_delta_world = raw_delta;
	temporary.bounded_delta_world = bounded_delta;
	temporary.target_body_local = target_body_local;
	temporary.raw_delta_length = (float)raw_length;
	temporary.raw_tension = (float)tension;
	temporary.depth_offset = (float)depth;
	*drag = temporary;
	return 1;
}
