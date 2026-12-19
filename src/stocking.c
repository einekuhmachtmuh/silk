#include "stocking.h"
#include "skirt.h"
#include "silk_math.h"
#include "jobs.h"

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
	int allow_captured_hit_position,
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
		(!allow_captured_hit_position &&
			(fabs(interpolated_position[0] - (double)pick->position.x) > SILK_STOCKING_PICK_TOLERANCE ||
			 fabs(interpolated_position[1] - (double)pick->position.y) > SILK_STOCKING_PICK_TOLERANCE ||
			 fabs(interpolated_position[2] - (double)pick->position.z) > SILK_STOCKING_PICK_TOLERANCE ||
			 interpolated_position[1] > SILK_STOCKING_RISE_THRESHOLD_Y)))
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

static int silk_stocking_build_leg_patch_internal(
	const SilkProfileSet *profiles,
	const SilkStockingMesh *mesh,
	const SilkRendererPick *pick,
	SilkStockingPatch *result,
	int allow_captured_hit_position)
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
			profiles, mesh, pick, allow_captured_hit_position,
			&center_x, &center_y, &radius))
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
			node->previous_position = mesh->positions[vertex_index];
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



int silk_stocking_build_leg_patch(
	const SilkProfileSet *profiles,
	const SilkStockingMesh *mesh,
	const SilkRendererPick *pick,
	SilkStockingPatch *result)
{
	return silk_stocking_build_leg_patch_internal(
		profiles, mesh, pick, result, 0);
}


int silk_stocking_build_leg_patch_from_captured_hit(
	const SilkProfileSet *profiles,
	const SilkStockingMesh *mesh,
	const SilkRendererPick *pick,
	SilkStockingPatch *result)
{
	return silk_stocking_build_leg_patch_internal(
		profiles, mesh, pick, result, 1);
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
	int allow_captured_hit_position,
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
		(!allow_captured_hit_position &&
			(fabs(interpolated_position[0] - (double)pick->position.x) > SILK_STOCKING_PICK_TOLERANCE ||
			 fabs(interpolated_position[1] - (double)pick->position.y) > SILK_STOCKING_PICK_TOLERANCE ||
			 fabs(interpolated_position[2] - (double)pick->position.z) > SILK_STOCKING_PICK_TOLERANCE)) ||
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

static int silk_stocking_build_rise_patch_internal(
	const SilkRiseStitchGraph *graph,
	const SilkStockingMesh meshes[2],
	const SilkRendererPick *pick,
	SilkStockingRisePatch *result,
	int allow_captured_hit_position)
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
			meshes, graph, pick, allow_captured_hit_position,
			&anchor_chart, &anchor_vertex, &anchor_stitch) ||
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
			{0.0f, 0.0f, 0.0f},
			position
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


int silk_stocking_build_rise_patch(
	const SilkRiseStitchGraph *graph,
	const SilkStockingMesh meshes[2],
	const SilkRendererPick *pick,
	SilkStockingRisePatch *result)
{
	return silk_stocking_build_rise_patch_internal(
		graph, meshes, pick, result, 0);
}


int silk_stocking_build_rise_patch_from_captured_hit(
	const SilkRiseStitchGraph *graph,
	const SilkStockingMesh meshes[2],
	const SilkRendererPick *pick,
	SilkStockingRisePatch *result)
{
	return silk_stocking_build_rise_patch_internal(
		graph, meshes, pick, result, 1);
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
	temporary.tension = (float)tension;
	temporary.depth_offset = (float)depth;
	*drag = temporary;
	return 1;
}


#define SILK_STOCKING_FIXED_STEP_SECONDS (1.0 / 90.0)
#define SILK_STOCKING_RELEASE_SETTLE_SECONDS 0.98
#define SILK_STOCKING_FIXED_ELASTIC 0.65

static SilkVec3 silk_stocking_add_vec3(SilkVec3 left, SilkVec3 right)
{
	return (SilkVec3){
		left.x + right.x,
		left.y + right.y,
		left.z + right.z};
}

static SilkVec3 silk_stocking_subtract_vec3(SilkVec3 left, SilkVec3 right)
{
	return (SilkVec3){
		left.x - right.x,
		left.y - right.y,
		left.z - right.z};
}

static SilkVec3 silk_stocking_scale_vec3(SilkVec3 value, double scale)
{
	return (SilkVec3){
		(float)((double)value.x * scale),
		(float)((double)value.y * scale),
		(float)((double)value.z * scale)};
}

static double silk_stocking_dot_vec3(SilkVec3 left, SilkVec3 right)
{
	return
		(double)left.x * (double)right.x +
		(double)left.y * (double)right.y +
		(double)left.z * (double)right.z;
}

static int silk_stocking_validate_solver_mesh(const SilkStockingMesh *mesh, int side)
{
	return mesh != NULL &&
		mesh->side == side &&
		mesh->vertex_count == (size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT &&
		mesh->rest_positions != NULL &&
		mesh->rest_normals != NULL &&
		mesh->positions != NULL &&
		mesh->normals != NULL &&
		mesh->stretch != NULL &&
		silk_stocking_is_finite_vec3(mesh->bounds_center) &&
		silk_math_is_finite_float(mesh->bounds_radius) && mesh->bounds_radius >= 0.0f &&
		silk_stocking_is_finite_vec3(mesh->rest_bounds_center) &&
		silk_math_is_finite_float(mesh->rest_bounds_radius) && mesh->rest_bounds_radius >= 0.0f;
}

static int silk_stocking_validate_leg_solver_patch(
	const SilkStockingPatch *patch,
	const SilkStockingMesh *mesh)
{
	size_t node_index;

	if (patch == NULL || patch->initialized != 1 ||
		patch->nodes == NULL || patch->neighbors == NULL ||
		patch->node_count == 0u ||
		(patch->contact_face_count > 0u &&
			patch->contact_face_position_offsets == NULL) ||
		patch->contact_face_count > SIZE_MAX / 4u ||
		patch->side != mesh->side ||
		patch->anchor_position_offset % 3u != 0u ||
		patch->anchor_position_offset / 3u >= mesh->vertex_count ||
		patch->neighbor_count == 0u)
	{
		return 0;
	}

	for (node_index = 0u; node_index < patch->node_count; ++node_index)
	{
		const SilkStockingPatchNode *node = &patch->nodes[node_index];
		size_t neighbor_index;

		if ((size_t)node->vertex_index >= mesh->vertex_count ||
			!silk_stocking_is_finite_vec3(mesh->rest_positions[node->vertex_index]) ||
			!silk_stocking_is_finite_vec3(mesh->positions[node->vertex_index]) ||
			!isfinite((double)node->weight) || node->weight <= 0.0f ||
			node->weight > 1.0f ||
			!isfinite((double)node->load_weight) || node->load_weight <= 0.0f ||
			node->load_weight > 1.0f ||
			node->neighbor_offset > patch->neighbor_count ||
			node->neighbor_count > patch->neighbor_count - node->neighbor_offset ||
			!silk_stocking_is_finite_vec3(node->rest_normal) ||
			!silk_stocking_is_finite_vec3(node->displacement) ||
			!silk_stocking_is_finite_vec3(node->velocity) ||
			!silk_stocking_is_finite_vec3(node->previous_position))
		{
			return 0;
		}

		for (neighbor_index = 0u;
			neighbor_index < node->neighbor_count;
			++neighbor_index)
		{
			if ((size_t)patch->neighbors[node->neighbor_offset + neighbor_index] >=
				patch->node_count)
			{
				return 0;
			}
		}
	}

	return 1;
}

static int silk_stocking_validate_rise_solver_patch(
	const SilkStockingRisePatch *patch,
	const SilkStockingMesh meshes[2])
{
	size_t node_index;

	if (patch == NULL || patch->initialized != 1 ||
		patch->nodes == NULL || patch->neighbors == NULL ||
		patch->copies == NULL || patch->node_count == 0u ||
		patch->neighbor_count == 0u || patch->copy_count == 0u ||
		patch->anchor_chart_index > 1u ||
		patch->anchor_position_offset % 3u != 0u ||
		patch->anchor_position_offset / 3u >=
			meshes[patch->anchor_chart_index].vertex_count)
	{
		return 0;
	}

	for (node_index = 0u; node_index < patch->node_count; ++node_index)
	{
		const SilkStockingRisePatchNode *node = &patch->nodes[node_index];
		size_t copy_index;
		size_t neighbor_index;

		if (node->chart_index > 1u ||
			(size_t)node->vertex_index >= meshes[node->chart_index].vertex_count ||
			!silk_stocking_is_finite_vec3(
				meshes[node->chart_index].rest_positions[node->vertex_index]) ||
			!silk_stocking_is_finite_vec3(
				meshes[node->chart_index].positions[node->vertex_index]) ||
			!isfinite((double)node->weight) || node->weight <= 0.0f ||
			node->weight > 1.0f ||
			!isfinite((double)node->load_weight) || node->load_weight <= 0.0f ||
			node->load_weight > 1.0f ||
			node->copy_offset > patch->copy_count ||
			node->copy_count > patch->copy_count - node->copy_offset ||
			node->copy_count == 0u ||
			node->neighbor_offset > patch->neighbor_count ||
			node->neighbor_count > patch->neighbor_count - node->neighbor_offset ||
			!silk_stocking_is_finite_vec3(node->rest_normal) ||
			!silk_stocking_is_finite_vec3(node->displacement) ||
			!silk_stocking_is_finite_vec3(node->velocity) ||
			!silk_stocking_is_finite_vec3(node->previous_position))
		{
			return 0;
		}

		for (copy_index = 0u; copy_index < node->copy_count; ++copy_index)
		{
			const SilkRiseStitchCopy *copy =
				&patch->copies[node->copy_offset + copy_index];
			if (copy->chart_index > 1u ||
				(size_t)copy->vertex_index >= meshes[copy->chart_index].vertex_count)
			{
				return 0;
			}
		}

		for (neighbor_index = 0u;
			neighbor_index < node->neighbor_count;
			++neighbor_index)
		{
			if ((size_t)patch->neighbors[node->neighbor_offset + neighbor_index] >=
				patch->node_count)
			{
				return 0;
			}
		}
	}

	return 1;
}


static int silk_stocking_validate_solver_colliders(const SilkLegColliders *colliders)
{
	return colliders != NULL &&
		colliders->initialized == 1 &&
		colliders->legs[0].initialized == 1 &&
		colliders->legs[0].side == -1 &&
		colliders->legs[0].rows != NULL &&
		colliders->legs[0].row_count ==
			(size_t)SILK_GEOMETRY_LEG_COLLIDER_ROW_COUNT &&
		colliders->legs[1].initialized == 1 &&
		colliders->legs[1].side == 1 &&
		colliders->legs[1].rows != NULL &&
		colliders->legs[1].row_count ==
			(size_t)SILK_GEOMETRY_LEG_COLLIDER_ROW_COUNT;
}


static int silk_stocking_validate_contact_hull(
	const SilkSkirtCollisionHull *contact_hull)
{
	return contact_hull != NULL &&
		contact_hull->initialized == 1 &&
		contact_hull->radii != NULL &&
		contact_hull->hanging != NULL &&
		contact_hull->contact != NULL &&
		contact_hull->base_row_max_radius != NULL &&
		contact_hull->row_max_radius != NULL &&
		contact_hull->sample_count == (size_t)SILK_SKIRT_HULL_SAMPLE_COUNT &&
		isfinite(contact_hull->center_z);
}


static int silk_stocking_deposit_leg_patch_contact(
	const SilkStockingPatch *patch,
	const SilkStockingMesh *mesh,
	SilkSkirtCollisionHull *contact_hull)
{
	size_t node_index;

	for (node_index = 0u; node_index < patch->node_count; ++node_index)
	{
		const size_t vertex_index = (size_t)patch->nodes[node_index].vertex_index;
		const SilkVec3 position = mesh->positions[vertex_index];

		if (position.y > 2.54f &&
			!silk_skirt_deposit_collision_contact(
				contact_hull, position.x, position.y, position.z))
		{
			return 0;
		}
	}

	return 1;
}


static int silk_stocking_deposit_rise_patch_contact(
	const SilkStockingRisePatch *patch,
	SilkStockingMesh meshes[2],
	SilkSkirtCollisionHull *contact_hull)
{
	size_t node_index;

	for (node_index = 0u; node_index < patch->node_count; ++node_index)
	{
		const SilkStockingRisePatchNode *node = &patch->nodes[node_index];
		const SilkVec3 position =
			meshes[node->chart_index].positions[node->vertex_index];

		if (position.y > 2.54f &&
			!silk_skirt_deposit_collision_contact(
				contact_hull, position.x, position.y, position.z))
		{
			return 0;
		}
	}

	return 1;
}


static int silk_stocking_project_radial_collision(
	const SilkLegColliders *colliders,
	int side,
	int peer,
	float previous_x,
	float previous_z,
	SilkVec3 *position,
	int *projected)
{
	SilkLegColliderBroadphase broadphase;
	SilkLegColliderSample sample;
	double dx;
	double dz;
	double distance;

	if (position == NULL || projected == NULL ||
		(side != -1 && side != 1) ||
		(peer != 0 && peer != 1) ||
		!silk_stocking_is_finite_vec3(*position) ||
		!silk_math_is_finite_float(previous_x) ||
		!silk_math_is_finite_float(previous_z) ||
		!silk_geometry_sample_leg_collider_broadphase(
			colliders, side, position->y, &broadphase))
	{
		return 0;
	}

	*projected = 0;
	dx = (double)position->x - (double)broadphase.center_x;
	dz = (double)position->z - (double)broadphase.center_z;
	distance = hypot(dx, dz);
	if (!isfinite(distance))
		return 0;

	/*
	 * The row bound is conservative for every angular sample in both
	 * interpolated rows. Avoid atan2/radial interpolation when it cannot hit.
	 */
	if (distance > (double)broadphase.radial_bound)
		return 1;

	if (!silk_geometry_sample_leg_collider(
			colliders, side, position->y, (float)dx, (float)dz, peer, &sample))
	{
		return 0;
	}
	if (distance >= (double)sample.surface_radius)
		return 1;

	/*
	 * Peer-leg projection must preserve the side from which a node entered.
	 * Re-sample the radial profile when the previous direction is required,
	 * because its angle can select a different source radial bin.
	 */
	if (peer &&
		(distance < 0.0001 ||
			((double)previous_x - (double)sample.center_x) * dx +
			((double)previous_z - (double)sample.center_z) * dz <= 0.0))
	{
		dx = (double)previous_x - (double)sample.center_x;
		dz = (double)previous_z - (double)sample.center_z;
		distance = hypot(dx, dz);
		if (!isfinite(distance) ||
			!silk_geometry_sample_leg_collider(
				colliders, side, position->y,
				(float)dx, (float)dz, peer, &sample))
		{
			return 0;
		}
	}

	if (distance < 1.0e-7)
	{
		dx = -(double)side;
		dz = 0.0;
		distance = 1.0;
	}

	position->x = (float)(
		(double)sample.center_x + dx * (double)sample.surface_radius / distance);
	position->z = (float)(
		(double)sample.center_z + dz * (double)sample.surface_radius / distance);
	if (!silk_stocking_is_finite_vec3(*position))
		return 0;

	*projected = 1;
	return 1;
}


static int silk_stocking_project_node_collisions(
	const SilkLegColliders *colliders,
	int side,
	int project_own,
	float previous_x,
	float previous_z,
	SilkVec3 *position)
{
	int projected;

	if (project_own &&
		!silk_stocking_project_radial_collision(
			colliders, side, 0, previous_x, previous_z, position, &projected))
	{
		return 0;
	}
	if (position->y < 3.23f &&
		!silk_stocking_project_radial_collision(
			colliders, -side, 1, previous_x, previous_z, position, &projected))
	{
		return 0;
	}
	return 1;
}


static int silk_stocking_correct_face_sample(
	const SilkLegColliders *colliders,
	int peer_side,
	SilkStockingMesh *mesh,
	const size_t vertex_indices[3],
	size_t vertex_count,
	int *touched)
{
	SilkVec3 sample_position = {0.0f, 0.0f, 0.0f};
	int projected;
	size_t corner;
	double inverse_count;
	double original_x = 0.0;
	double original_y = 0.0;
	double original_z = 0.0;
	double correction_x;
	double correction_z;

	if (vertex_count < 2u || vertex_count > 3u || touched == NULL)
		return 0;

	inverse_count = 1.0 / (double)vertex_count;
	for (corner = 0u; corner < vertex_count; ++corner)
	{
		const SilkVec3 position = mesh->positions[vertex_indices[corner]];
		original_x += (double)position.x * inverse_count;
		original_y += (double)position.y * inverse_count;
		original_z += (double)position.z * inverse_count;
	}
	sample_position = (SilkVec3){
		(float)original_x,
		(float)original_y,
		(float)original_z};

	if (!silk_stocking_project_radial_collision(
			colliders, peer_side, 1,
			sample_position.x, sample_position.z,
			&sample_position, &projected))
	{
		return 0;
	}
	if (!projected)
		return 1;

	/* Apply one common x/z correction to every vertex of this sample. */
	correction_x = (double)sample_position.x - original_x;
	correction_z = (double)sample_position.z - original_z;
	for (corner = 0u; corner < vertex_count; ++corner)
	{
		SilkVec3 *position = &mesh->positions[vertex_indices[corner]];
		position->x = (float)((double)position->x + correction_x);
		position->z = (float)((double)position->z + correction_z);
		if (!silk_stocking_is_finite_vec3(*position))
			return 0;
	}

	*touched = 1;
	return 1;
}


static int silk_stocking_project_face_nodes(
	const SilkLegColliders *colliders,
	int side,
	SilkStockingPatch *patch,
	SilkStockingMesh *mesh)
{
	size_t node_index;

	for (node_index = 0u; node_index < patch->node_count; ++node_index)
	{
		SilkStockingPatchNode *node = &patch->nodes[node_index];
		SilkVec3 *position = &mesh->positions[node->vertex_index];

		if (!silk_stocking_project_node_collisions(
				colliders, side, 1,
				position->x, position->z, position))
		{
			return 0;
		}
	}
	return 1;
}


static int silk_stocking_correct_patch_faces(
	const SilkLegColliders *colliders,
	int peer_side,
	SilkStockingPatch *patch,
	SilkStockingMesh *mesh)
{
	const SilkLegCollider *peer_collider;
	size_t pass_index;

	if (patch->contact_face_count == 0u)
		return 1;

	peer_collider = &colliders->legs[peer_side < 0 ? 0u : 1u];
	if (peer_collider->rows == NULL ||
		peer_collider->row_count != (size_t)SILK_GEOMETRY_LEG_COLLIDER_ROW_COUNT)
	{
		return 0;
	}

	for (pass_index = 0u; pass_index < 3u; ++pass_index)
	{
		int touched = 0;
		size_t face_index;

		for (face_index = 0u; face_index < patch->contact_face_count; ++face_index)
		{
			const uint32_t *offsets =
				&patch->contact_face_position_offsets[face_index * 4u];
			size_t vertex_indices[4];
			SilkVec3 first_position;
			double row_coordinate;
			size_t row_index;
			const SilkLegColliderRow *row;
			double broadphase_margin;
			size_t corner;

			for (corner = 0u; corner < 4u; ++corner)
			{
				if (offsets[corner] % 3u != 0u ||
					(size_t)(offsets[corner] / 3u) >= mesh->vertex_count)
				{
					return 0;
				}
				vertex_indices[corner] = (size_t)(offsets[corner] / 3u);
			}

			first_position = mesh->positions[vertex_indices[0]];
			if (!silk_stocking_is_finite_vec3(first_position))
				return 0;
			if (first_position.y > 3.23f)
				continue;

			row_coordinate =
				(double)first_position.y /
				(double)SILK_GEOMETRY_TORSO_HEIGHT *
				(double)SILK_GEOMETRY_LEG_COLLIDER_ROW_INTERVALS;
			row_coordinate = fmin(
				(double)SILK_GEOMETRY_LEG_COLLIDER_ROW_INTERVALS,
				fmax(0.0, floor(row_coordinate + 0.5)));
			row_index = (size_t)row_coordinate;
			row = &peer_collider->rows[row_index];
			if (!silk_math_is_finite_float(row->center_x) ||
				!silk_math_is_finite_float(row->center_z) ||
				!silk_math_is_finite_float(row->bound) ||
				row->bound < 0.0f)
			{
				return 0;
			}
			broadphase_margin = (double)row->bound + 0.13;
			if (fabs((double)first_position.x - (double)row->center_x) >
					broadphase_margin ||
				fabs((double)first_position.z - (double)row->center_z) >
					broadphase_margin)
			{
				continue;
			}

			/* Preserve the HTML's in-place sample order: AB, AC, AD, ABD, ACD. */
			{
				const size_t edge_ab[3] = {
					vertex_indices[0], vertex_indices[1], vertex_indices[1]};
				const size_t edge_ac[3] = {
					vertex_indices[0], vertex_indices[2], vertex_indices[2]};
				const size_t edge_ad[3] = {
					vertex_indices[0], vertex_indices[3], vertex_indices[3]};
				const size_t triangle_abd[3] = {
					vertex_indices[0], vertex_indices[1], vertex_indices[3]};
				const size_t triangle_acd[3] = {
					vertex_indices[0], vertex_indices[2], vertex_indices[3]};

				if (!silk_stocking_correct_face_sample(
						colliders, peer_side, mesh, edge_ab, 2u, &touched) ||
					!silk_stocking_correct_face_sample(
						colliders, peer_side, mesh, edge_ac, 2u, &touched) ||
					!silk_stocking_correct_face_sample(
						colliders, peer_side, mesh, edge_ad, 2u, &touched) ||
					!silk_stocking_correct_face_sample(
						colliders, peer_side, mesh, triangle_abd, 3u, &touched) ||
					!silk_stocking_correct_face_sample(
						colliders, peer_side, mesh, triangle_acd, 3u, &touched))
				{
					return 0;
				}
			}
		}

		if (!touched)
			break;
		if (!silk_stocking_project_face_nodes(
				colliders, patch->side, patch, mesh))
		{
			return 0;
		}
	}

	return 1;
}


static int silk_stocking_reconcile_node_position(
	SilkStockingPatchNode *node,
	const SilkVec3 *rest_position,
	const SilkVec3 *current_position,
	double delta_seconds)
{
	const double expected_x =
		(double)rest_position->x + (double)node->displacement.x;
	const double expected_z =
		(double)rest_position->z + (double)node->displacement.z;
	const double correction =
		fabs(expected_x - (double)current_position->x) +
		fabs(expected_z - (double)current_position->z);

	if (!isfinite(correction))
		return 0;
	if (correction > 0.00001)
	{
		const double velocity_x =
			((double)current_position->x - (double)node->previous_position.x) /
			delta_seconds;
		const double velocity_z =
			((double)current_position->z - (double)node->previous_position.z) /
			delta_seconds;
		if (!isfinite(velocity_x) || !isfinite(velocity_z))
			return 0;

		node->displacement.x = current_position->x - rest_position->x;
		node->displacement.z = current_position->z - rest_position->z;
		node->velocity.x = (float)fmin(4.0, fmax(-4.0, velocity_x));
		node->velocity.z = (float)fmin(4.0, fmax(-4.0, velocity_z));
	}
	return silk_stocking_is_finite_vec3(node->displacement) &&
		silk_stocking_is_finite_vec3(node->velocity);
}


static int silk_stocking_reconcile_rise_node_position(
	SilkStockingRisePatchNode *node,
	const SilkVec3 *rest_position,
	const SilkVec3 *current_position,
	double delta_seconds)
{
	const double expected_x =
		(double)rest_position->x + (double)node->displacement.x;
	const double expected_z =
		(double)rest_position->z + (double)node->displacement.z;
	const double correction =
		fabs(expected_x - (double)current_position->x) +
		fabs(expected_z - (double)current_position->z);

	if (!isfinite(correction))
		return 0;
	if (correction > 0.00001)
	{
		const double velocity_x =
			((double)current_position->x - (double)node->previous_position.x) /
			delta_seconds;
		const double velocity_z =
			((double)current_position->z - (double)node->previous_position.z) /
			delta_seconds;
		if (!isfinite(velocity_x) || !isfinite(velocity_z))
			return 0;

		node->displacement.x = current_position->x - rest_position->x;
		node->displacement.z = current_position->z - rest_position->z;
		node->velocity.x = (float)fmin(4.0, fmax(-4.0, velocity_x));
		node->velocity.z = (float)fmin(4.0, fmax(-4.0, velocity_z));
	}
	return silk_stocking_is_finite_vec3(node->displacement) &&
		silk_stocking_is_finite_vec3(node->velocity);
}


typedef struct SilkStockingLegVelocityContext
{
	SilkStockingPatch *patch;
	SilkVec3 target;
	double spring;
	double coupling;
	double delta_seconds;
	double drag_factor;
} SilkStockingLegVelocityContext;

static int silk_stocking_step_leg_velocity_range(
	void *opaque,
	size_t begin,
	size_t end)
{
	SilkStockingLegVelocityContext *context =
		(SilkStockingLegVelocityContext *)opaque;
	SilkStockingPatch *patch;
	size_t node_index;

	if (context == NULL || context->patch == NULL ||
		end > context->patch->node_count || begin > end)
		return 0;
	patch = context->patch;

	for (node_index = begin; node_index < end; ++node_index)
	{
		SilkStockingPatchNode *node = &patch->nodes[node_index];
		double neighbor_x = 0.0;
		double neighbor_y = 0.0;
		double neighbor_z = 0.0;
		size_t neighbor_index;

		for (neighbor_index = 0u;
			neighbor_index < node->neighbor_count;
			++neighbor_index)
		{
			const SilkStockingPatchNode *neighbor =
				&patch->nodes[patch->neighbors[node->neighbor_offset + neighbor_index]];
			neighbor_x += (double)neighbor->displacement.x -
				(double)node->displacement.x;
			neighbor_y += (double)neighbor->displacement.y -
				(double)node->displacement.y;
			neighbor_z += (double)neighbor->displacement.z -
				(double)node->displacement.z;
		}

		node->velocity.x = (float)(
			((double)node->velocity.x +
				(((double)context->target.x * (double)node->weight -
					(double)node->displacement.x) * context->spring +
					neighbor_x * context->coupling) * context->delta_seconds) *
			context->drag_factor);
		node->velocity.y = (float)(
			((double)node->velocity.y +
				(((double)context->target.y * (double)node->weight -
					(double)node->displacement.y) * context->spring +
					neighbor_y * context->coupling) * context->delta_seconds) *
			context->drag_factor);
		node->velocity.z = (float)(
			((double)node->velocity.z +
				(((double)context->target.z * (double)node->weight -
					(double)node->displacement.z) * context->spring +
					neighbor_z * context->coupling) * context->delta_seconds) *
			context->drag_factor);
		if (!silk_stocking_is_finite_vec3(node->velocity))
			return 0;
	}
	return 1;
}

static int silk_stocking_step_leg_patch(
	SilkStockingPatch *patch,
	SilkStockingDrag *drag,
	SilkStockingMesh *mesh,
	const SilkLegColliders *colliders,
	double delta_seconds,
	double spring,
	double coupling,
	double damping)
{
	const size_t stride = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u;
	const size_t columns = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS;
	const size_t anchor_vertex = patch->anchor_position_offset / 3u;
	SilkVec3 target = drag->held ? drag->target_body_local :
		(SilkVec3){0.0f, 0.0f, 0.0f};
	const SilkVec3 anchor_rest = mesh->rest_positions[anchor_vertex];
	const double drag_factor = exp(-damping * delta_seconds);
	size_t node_index;

	target.x -= anchor_rest.x - drag->anchor_rest_position.x;
	target.z -= anchor_rest.z - drag->anchor_rest_position.z;

	/* Neighbour terms read the immutable displacement snapshot. */
	{
		SilkStockingLegVelocityContext context;
		context.patch = patch;
		context.target = target;
		context.spring = spring;
		context.coupling = coupling;
		context.delta_seconds = delta_seconds;
		context.drag_factor = drag_factor;
		if (!silk_jobs_parallel_for(
				patch->node_count, 32u,
				silk_stocking_step_leg_velocity_range, &context))
			return 0;
	}

	for (node_index = 0u; node_index < patch->node_count; ++node_index)
	{
		SilkStockingPatchNode *node = &patch->nodes[node_index];
		SilkVec3 displacement = silk_stocking_add_vec3(
			node->displacement,
			silk_stocking_scale_vec3(node->velocity, delta_seconds));
		const double inward = fmin(
			0.0, silk_stocking_dot_vec3(displacement, node->rest_normal));
		const size_t vertex_index = (size_t)node->vertex_index;
		const SilkVec3 rest_position = mesh->rest_positions[vertex_index];
		SilkVec3 current_position;

		node->previous_position = mesh->positions[vertex_index];
		displacement = silk_stocking_subtract_vec3(
			displacement,
			silk_stocking_scale_vec3(node->rest_normal, inward));
		node->displacement = displacement;
		current_position = silk_stocking_add_vec3(rest_position, displacement);
		if (!silk_stocking_project_node_collisions(
				colliders, mesh->side, 1,
				node->previous_position.x, node->previous_position.z,
				&current_position))
		{
			return 0;
		}
		mesh->positions[vertex_index] = current_position;
	}

	if (!silk_stocking_correct_patch_faces(
			colliders, -mesh->side, patch, mesh))
	{
		return 0;
	}

	for (node_index = 0u; node_index < patch->node_count; ++node_index)
	{
		SilkStockingPatchNode *node = &patch->nodes[node_index];
		const size_t vertex_index = (size_t)node->vertex_index;
		const SilkVec3 rest_position = mesh->rest_positions[vertex_index];
		const size_t column = vertex_index % stride;

		if (!silk_stocking_reconcile_node_position(
				node, &rest_position, &mesh->positions[vertex_index], delta_seconds))
		{
			return 0;
		}
		/* The source chart stores a duplicate U seam at column U. */
		if (column == 0u)
		{
			const size_t seam_vertex =
				vertex_index - column + columns;
			mesh->positions[seam_vertex] = mesh->positions[vertex_index];
		}
	}

	return 1;
}

typedef struct SilkStockingRiseVelocityContext
{
	SilkStockingRisePatch *patch;
	SilkVec3 target;
	double spring;
	double coupling;
	double delta_seconds;
	double drag_factor;
} SilkStockingRiseVelocityContext;

static int silk_stocking_step_rise_velocity_range(
	void *opaque,
	size_t begin,
	size_t end)
{
	SilkStockingRiseVelocityContext *context =
		(SilkStockingRiseVelocityContext *)opaque;
	SilkStockingRisePatch *patch;
	size_t node_index;

	if (context == NULL || context->patch == NULL ||
		end > context->patch->node_count || begin > end)
		return 0;
	patch = context->patch;

	for (node_index = begin; node_index < end; ++node_index)
	{
		SilkStockingRisePatchNode *node = &patch->nodes[node_index];
		double neighbor_x = 0.0;
		double neighbor_y = 0.0;
		double neighbor_z = 0.0;
		SilkVec3 force = context->target;
		double normal_load;
		double lift;
		double slide;
		double shear_x;
		double shear_y;
		double shear_z;
		double shear;
		double outward;
		size_t neighbor_index;

		for (neighbor_index = 0u;
			neighbor_index < node->neighbor_count;
			++neighbor_index)
		{
			const SilkStockingRisePatchNode *neighbor =
				&patch->nodes[patch->neighbors[node->neighbor_offset + neighbor_index]];
			neighbor_x += (double)neighbor->displacement.x -
				(double)node->displacement.x;
			neighbor_y += (double)neighbor->displacement.y -
				(double)node->displacement.y;
			neighbor_z += (double)neighbor->displacement.z -
				(double)node->displacement.z;
		}

		normal_load = silk_stocking_dot_vec3(force, node->rest_normal);
		lift = fmax(0.0, normal_load);
		{
			float smooth_value;
			if (!silk_math_smoothstep(0.09f, 0.44f, (float)lift, &smooth_value))
				return 0;
			slide = 0.08 + 0.60 * (double)smooth_value;
		}
		shear_x = (double)force.x - normal_load * (double)node->rest_normal.x;
		shear_y = (double)force.y - normal_load * (double)node->rest_normal.y;
		shear_z = (double)force.z - normal_load * (double)node->rest_normal.z;
		shear = sqrt(shear_x * shear_x + shear_y * shear_y + shear_z * shear_z);
		outward = (1.0 - slide) * lift + 0.25 * shear;
		force = (SilkVec3){
			(float)(slide * (double)force.x + outward * (double)node->rest_normal.x),
			(float)(slide * (double)force.y + outward * (double)node->rest_normal.y),
			(float)(slide * (double)force.z + outward * (double)node->rest_normal.z)};

		node->velocity.x = (float)(
			((double)node->velocity.x +
				(((double)force.x * (double)node->weight -
					(double)node->displacement.x) * context->spring +
					neighbor_x * context->coupling) * context->delta_seconds) *
			context->drag_factor);
		node->velocity.y = (float)(
			((double)node->velocity.y +
				(((double)force.y * (double)node->weight -
					(double)node->displacement.y) * context->spring +
					neighbor_y * context->coupling) * context->delta_seconds) *
			context->drag_factor);
		node->velocity.z = (float)(
			((double)node->velocity.z +
				(((double)force.z * (double)node->weight -
					(double)node->displacement.z) * context->spring +
					neighbor_z * context->coupling) * context->delta_seconds) *
			context->drag_factor);
		if (!silk_stocking_is_finite_vec3(node->velocity))
			return 0;
	}
	return 1;
}

static int silk_stocking_step_rise_patch(
	SilkStockingRisePatch *patch,
	SilkStockingDrag *drag,
	SilkStockingMesh meshes[2],
	const SilkLegColliders *colliders,
	double delta_seconds,
	double spring,
	double coupling,
	double damping)
{
	const size_t anchor_vertex = patch->anchor_position_offset / 3u;
	const SilkVec3 anchor_rest =
		meshes[patch->anchor_chart_index].rest_positions[anchor_vertex];
	SilkVec3 target = drag->held ? drag->target_body_local :
		(SilkVec3){0.0f, 0.0f, 0.0f};
	const double drag_factor = exp(-damping * delta_seconds);
	size_t node_index;

	target.x -= anchor_rest.x - drag->anchor_rest_position.x;
	target.z -= anchor_rest.z - drag->anchor_rest_position.z;

	/* Neighbour terms read the immutable pre-integration displacement snapshot. */
	{
		SilkStockingRiseVelocityContext context;
		context.patch = patch;
		context.target = target;
		context.spring = spring;
		context.coupling = coupling;
		context.delta_seconds = delta_seconds;
		context.drag_factor = drag_factor;
		if (!silk_jobs_parallel_for(
				patch->node_count, 32u,
				silk_stocking_step_rise_velocity_range, &context))
			return 0;
	}

	for (node_index = 0u; node_index < patch->node_count; ++node_index)
	{
		SilkStockingRisePatchNode *node = &patch->nodes[node_index];
		SilkStockingMesh *representative_mesh = &meshes[node->chart_index];
		const size_t representative_vertex = (size_t)node->vertex_index;
		const SilkVec3 rest_position =
			representative_mesh->rest_positions[representative_vertex];
		SilkVec3 displacement = silk_stocking_add_vec3(
			node->displacement,
			silk_stocking_scale_vec3(node->velocity, delta_seconds));
		const double inward = fmin(
			0.0, silk_stocking_dot_vec3(displacement, node->rest_normal));
		const SilkRiseStitchCopy *copies =
			&patch->copies[node->copy_offset];
		SilkVec3 current_position;
		size_t copy_index;

		node->previous_position = representative_mesh->positions[representative_vertex];
		displacement = silk_stocking_subtract_vec3(
			displacement,
			silk_stocking_scale_vec3(node->rest_normal, inward));
		node->displacement = displacement;
		current_position = silk_stocking_add_vec3(rest_position, displacement);

		/*
		 * The source applies lower-rise own/peer collision only through the
		 * original y=3.00 boundary; upper rise stitches remain on the joined
		 * panel path without leg-cylinder projection.
		 */
		if (rest_position.y <= 3.00f &&
			!silk_stocking_project_node_collisions(
				colliders, representative_mesh->side, 1,
				node->previous_position.x, node->previous_position.z,
				&current_position))
		{
			return 0;
		}
		if (!silk_stocking_reconcile_rise_node_position(
				node, &rest_position, &current_position, delta_seconds))
		{
			return 0;
		}

		/*
		 * Rise stitch IDs are quantized position identities. The first graph
		 * copy is canonical; every UV-chart copy must receive its exact
		 * current position rather than independently adding displacement
		 * to a potentially slightly different rest coordinate.
		 */
		for (copy_index = 0u; copy_index < node->copy_count; ++copy_index)
		{
			const SilkRiseStitchCopy *copy = &copies[copy_index];
			SilkStockingMesh *mesh = &meshes[copy->chart_index];
			mesh->positions[copy->vertex_index] = current_position;
		}
	}

	return 1;
}

static void silk_stocking_park_cpu_patch(
	SilkStockingPatch *leg_patch,
	SilkStockingRisePatch *rise_patch,
	SilkStockingDrag *drag,
	SilkStockingMesh meshes[2])
{
	if (leg_patch != NULL && leg_patch->initialized == 1)
	{
		const size_t chart_index = leg_patch->side < 0 ? 0u : 1u;
		SilkStockingMesh *mesh = &meshes[chart_index];

		memcpy(
			mesh->positions,
			mesh->rest_positions,
			mesh->vertex_count * sizeof(*mesh->positions));
		memcpy(
			mesh->normals,
			mesh->rest_normals,
			mesh->vertex_count * sizeof(*mesh->normals));
		memset(mesh->stretch, 0, mesh->vertex_count * sizeof(*mesh->stretch));
		mesh->bounds_center = mesh->rest_bounds_center;
		mesh->bounds_radius = mesh->rest_bounds_radius;
		silk_stocking_destroy_patch(leg_patch);
	}
	else if (rise_patch != NULL && rise_patch->initialized == 1)
	{
		size_t chart_index;
		for (chart_index = 0u; chart_index < 2u; ++chart_index)
		{
			SilkStockingMesh *mesh = &meshes[chart_index];
			if ((rise_patch->mesh_mask & (1u << chart_index)) == 0u)
				continue;
			memcpy(
				mesh->positions,
				mesh->rest_positions,
				mesh->vertex_count * sizeof(*mesh->positions));
			memcpy(
				mesh->normals,
				mesh->rest_normals,
				mesh->vertex_count * sizeof(*mesh->normals));
			memset(mesh->stretch, 0, mesh->vertex_count * sizeof(*mesh->stretch));
			mesh->bounds_center = mesh->rest_bounds_center;
			mesh->bounds_radius = mesh->rest_bounds_radius;
		}
		silk_stocking_destroy_rise_patch(rise_patch);
	}

	memset(drag, 0, sizeof(*drag));
}


int silk_stocking_park_released_patch(
	SilkStockingPatch *leg_patch,
	SilkStockingRisePatch *rise_patch,
	SilkStockingDrag *drag,
	SilkStockingMesh meshes[2])
{
	const int has_leg_patch =
		leg_patch != NULL && leg_patch->initialized == 1;
	const int has_rise_patch =
		rise_patch != NULL && rise_patch->initialized == 1;
	uint32_t expected_rise_mesh_mask = 0u;
	size_t copy_index;

	if (drag == NULL || meshes == NULL ||
		(leg_patch != NULL &&
			leg_patch->initialized != 0 && leg_patch->initialized != 1) ||
		(rise_patch != NULL &&
			rise_patch->initialized != 0 && rise_patch->initialized != 1) ||
		has_leg_patch == has_rise_patch ||
		(has_leg_patch && rise_patch != NULL &&
			!silk_stocking_rise_patch_is_empty(rise_patch)) ||
		(has_rise_patch && leg_patch != NULL &&
			!silk_stocking_patch_is_empty(leg_patch)) ||
		drag->initialized != 1 || drag->held != 0 ||
		(drag->solver_initialized != 0 && drag->solver_initialized != 1) ||
		!silk_math_is_finite_float(drag->age_seconds) ||
		drag->age_seconds < 0.0f ||
		!silk_math_is_finite_float(drag->tension) ||
		drag->tension < 0.0f ||
		!silk_stocking_is_finite_vec3(drag->target_body_local) ||
		!silk_stocking_validate_solver_mesh(&meshes[0], -1) ||
		!silk_stocking_validate_solver_mesh(&meshes[1], 1))
	{
		return 0;
	}

	if (has_leg_patch)
	{
		const size_t chart_index = leg_patch->side < 0 ? 0u : 1u;
		if (!silk_stocking_validate_leg_solver_patch(
				leg_patch, &meshes[chart_index]))
		{
			return 0;
		}
	}
	else
	{
		if (!silk_stocking_validate_rise_solver_patch(rise_patch, meshes) ||
			(rise_patch->mesh_mask & ~3u) != 0u)
		{
			return 0;
		}

		for (copy_index = 0u; copy_index < rise_patch->copy_count; ++copy_index)
		{
			expected_rise_mesh_mask |=
				1u << rise_patch->copies[copy_index].chart_index;
		}
		if (expected_rise_mesh_mask == 0u ||
			expected_rise_mesh_mask != rise_patch->mesh_mask)
		{
			return 0;
		}
	}

	silk_stocking_park_cpu_patch(
		leg_patch, rise_patch, drag, meshes);
	return 1;
}

int silk_stocking_end_drag(SilkStockingDrag *drag)
{
	if (drag == NULL || drag->initialized != 1 || drag->held != 1)
		return 0;

	drag->held = 0;
	drag->age_seconds = 0.0f;
	drag->target_body_local = (SilkVec3){0.0f, 0.0f, 0.0f};
	return 1;
}

int silk_stocking_step_cpu_reference(
	SilkStockingPatch *leg_patch,
	SilkStockingRisePatch *rise_patch,
	SilkStockingDrag *drag,
	SilkStockingMesh meshes[2],
	const SilkLegColliders *colliders,
	SilkSkirtCollisionHull *contact_hull,
	float delta_seconds)
{
	const int has_leg_patch =
		leg_patch != NULL && leg_patch->initialized == 1;
	const int has_rise_patch =
		rise_patch != NULL && rise_patch->initialized == 1;
	const double delta = (double)delta_seconds;
	const double elastic = SILK_STOCKING_FIXED_ELASTIC;
	double spring;
	double coupling;
	double damping;
	size_t anchor_chart_index;
	size_t anchor_vertex_index;
	SilkStockingMesh *anchor_mesh;

	if (drag == NULL || drag->initialized != 1 ||
		!silk_stocking_validate_contact_hull(contact_hull) ||
		(drag->held != 0 && drag->held != 1) ||
		(drag->solver_initialized != 0 && drag->solver_initialized != 1) ||
		has_leg_patch == has_rise_patch ||
		meshes == NULL ||
		!silk_stocking_validate_solver_colliders(colliders) ||
		!silk_math_is_finite_float(delta_seconds) ||
		fabs(delta - (double)(float)SILK_STOCKING_FIXED_STEP_SECONDS) > 1.0e-7 ||
		!silk_math_is_finite_float(drag->tension) ||
		drag->tension < 0.0f ||
		!silk_math_is_finite_float(drag->age_seconds) ||
		drag->age_seconds < 0.0f ||
		!silk_stocking_is_finite_vec3(drag->target_body_local))
	{
		return 0;
	}

	if (!silk_stocking_validate_solver_mesh(&meshes[0], -1) ||
		!silk_stocking_validate_solver_mesh(&meshes[1], 1))
	{
		return 0;
	}

	if (has_leg_patch)
	{
		const size_t chart_index = leg_patch->side < 0 ? 0u : 1u;
		if (!silk_stocking_validate_leg_solver_patch(
				leg_patch, &meshes[chart_index]))
		{
			return 0;
		}
		anchor_chart_index = chart_index;
		anchor_vertex_index = leg_patch->anchor_position_offset / 3u;
	}
	else
	{
		if (!silk_stocking_validate_rise_solver_patch(rise_patch, meshes))
			return 0;
		anchor_chart_index = (size_t)rise_patch->anchor_chart_index;
		anchor_vertex_index = rise_patch->anchor_position_offset / 3u;
	}

	anchor_mesh = &meshes[anchor_chart_index];
	if (!drag->solver_initialized)
	{
		if (!silk_stocking_is_finite_vec3(
				anchor_mesh->rest_positions[anchor_vertex_index]))
			return 0;
		drag->anchor_rest_position =
			anchor_mesh->rest_positions[anchor_vertex_index];
		drag->solver_initialized = 1;
	}
	else if (!silk_stocking_is_finite_vec3(drag->anchor_rest_position))
	{
		return 0;
	}

	spring = drag->held ? 760.0 : 180.0 + 100.0 * elastic;
	coupling = drag->held ? 70.0 : 110.0;
	damping = drag->held ? 34.0 :
		(has_rise_patch ? 2.0 * sqrt(spring) : 11.5 + 3.0 * (1.0 - elastic));

	if (has_leg_patch)
	{
		const size_t chart_index = leg_patch->side < 0 ? 0u : 1u;
		if (!silk_stocking_step_leg_patch(
				leg_patch,
				drag,
				&meshes[chart_index],
				colliders,
				delta,
				spring,
				coupling,
				damping))
		{
			return 0;
		}
	}
	else if (!silk_stocking_step_rise_patch(
			rise_patch,
			drag,
			meshes,
			colliders,
			delta,
			spring,
			coupling,
			damping))
	{
		return 0;
	}

	/*
	 * Deposit only after all node/face collision and chart-copy corrections.
	 * Rise stitches are deposited once from their canonical representative;
	 * their chart copies are exact duplicates and must not multiply contact.
	 */
	if (has_leg_patch)
	{
		const size_t chart_index = leg_patch->side < 0 ? 0u : 1u;
		if (!silk_stocking_deposit_leg_patch_contact(
				leg_patch, &meshes[chart_index], contact_hull))
		{
			return 0;
		}
	}
	else if (!silk_stocking_deposit_rise_patch_contact(
			rise_patch, meshes, contact_hull))
	{
		return 0;
	}

	if (drag->held)
	{
		drag->age_seconds = 0.0f;
	}
	else
	{
		drag->tension = (float)(
			(double)drag->tension * exp(-9.0 * delta));
		drag->age_seconds = (float)(delta + (double)drag->age_seconds);
		if (!silk_math_is_finite_float(drag->age_seconds) ||
			!silk_math_is_finite_float(drag->tension))
		{
			return 0;
		}
		if ((double)drag->age_seconds > SILK_STOCKING_RELEASE_SETTLE_SECONDS)
		{
			silk_stocking_park_cpu_patch(
				leg_patch, rise_patch, drag, meshes);
		}
	}

	return 1;
}

typedef struct SilkStockingTangentFrame
{
	double across[3];
	double up[3];
	double cross_length;
	double across_length;
	double up_length;
} SilkStockingTangentFrame;

static double silk_stocking_length3(const double value[3])
{
	return hypot(hypot(value[0], value[1]), value[2]);
}

static int silk_stocking_measure_tangent_frame(
	const SilkVec3 *positions,
	size_t left_index,
	size_t right_index,
	size_t below_index,
	size_t above_index,
	SilkStockingTangentFrame *result)
{
	SilkStockingTangentFrame frame;
	double cross_x;
	double cross_y;
	double cross_z;
	size_t index;

	if (positions == NULL || result == NULL)
		return 0;

	for (index = 0u; index < 4u; ++index)
	{
		size_t vertex_index = index == 0u ? left_index :
			(index == 1u ? right_index :
				(index == 2u ? below_index : above_index));
		if (!silk_stocking_is_finite_vec3(positions[vertex_index]))
			return 0;
	}

	frame.across[0] =
		(double)positions[right_index].x - (double)positions[left_index].x;
	frame.across[1] =
		(double)positions[right_index].y - (double)positions[left_index].y;
	frame.across[2] =
		(double)positions[right_index].z - (double)positions[left_index].z;
	frame.up[0] =
		(double)positions[above_index].x - (double)positions[below_index].x;
	frame.up[1] =
		(double)positions[above_index].y - (double)positions[below_index].y;
	frame.up[2] =
		(double)positions[above_index].z - (double)positions[below_index].z;

	cross_x = frame.across[1] * frame.up[2] - frame.across[2] * frame.up[1];
	cross_y = frame.across[2] * frame.up[0] - frame.across[0] * frame.up[2];
	cross_z = frame.across[0] * frame.up[1] - frame.across[1] * frame.up[0];
	frame.cross_length = hypot(hypot(cross_x, cross_y), cross_z);
	frame.across_length = silk_stocking_length3(frame.across);
	frame.up_length = silk_stocking_length3(frame.up);
	if (!isfinite(frame.cross_length) ||
		!isfinite(frame.across_length) ||
		!isfinite(frame.up_length))
	{
		return 0;
	}

	*result = frame;
	return 1;
}

static int silk_stocking_update_leg_strain(
	const SilkStockingPatch *patch,
	const SilkStockingMesh *mesh,
	float *stretch)
{
	const size_t columns = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS;
	const size_t rows = (size_t)SILK_GEOMETRY_LEG_GRID_ROWS;
	const size_t stride = columns + 1u;
	const size_t anchor_vertex = patch->anchor_position_offset / 3u;
	const SilkVec3 current_anchor = mesh->positions[anchor_vertex];
	const SilkVec3 current_rest_anchor = mesh->rest_positions[anchor_vertex];
	const double load_x =
		(double)current_anchor.x - (double)current_rest_anchor.x;
	const double load_y =
		(double)current_anchor.y - (double)current_rest_anchor.y;
	const double load_z =
		(double)current_anchor.z - (double)current_rest_anchor.z;
	const double load = hypot(hypot(load_x, load_y), load_z);
	size_t node_index;

	if (!isfinite(load) || load > (double)FLT_MAX)
		return 0;

	for (node_index = 0u; node_index < patch->node_count; ++node_index)
	{
		const SilkStockingPatchNode *node = &patch->nodes[node_index];
		const size_t vertex_index = (size_t)node->vertex_index;
		const size_t row = (size_t)node->row;
		const size_t row_offset = row * stride;
		const size_t column = vertex_index - row_offset;
		const size_t left_index = row_offset + (column + columns - 1u) % columns;
		const size_t right_index = row_offset + (column + 1u) % columns;
		const size_t below_index = vertex_index - stride;
		const size_t above_index = vertex_index + stride;
		SilkStockingTangentFrame rest_frame;
		SilkStockingTangentFrame current_frame;
		double area;
		double axial;
		double extension;
		float area_blend;
		float stretch_value;

		if (row == 0u || row >= rows ||
			vertex_index < row_offset || column > columns ||
			vertex_index >= mesh->vertex_count ||
			above_index >= mesh->vertex_count ||
			!silk_stocking_measure_tangent_frame(
				mesh->rest_positions,
				left_index, right_index, below_index, above_index,
				&rest_frame) ||
			!silk_stocking_measure_tangent_frame(
				mesh->positions,
				left_index, right_index, below_index, above_index,
				&current_frame) ||
			!silk_math_smoothstep(
				0.50f, 1.0f,
				(float)(current_frame.cross_length /
					fmax(0.000001, rest_frame.cross_length)),
				&area_blend))
		{
			return 0;
		}

		area = current_frame.cross_length /
			fmax(0.000001, rest_frame.cross_length);
		axial = fmax(
			current_frame.across_length / fmax(0.0001, rest_frame.across_length),
			current_frame.up_length / fmax(0.0001, rest_frame.up_length));
		extension =
			0.74 * fmax(0.0, area - 1.0) +
			0.42 * fmax(0.0, axial - 1.0) +
			0.95 * load * (double)node->load_weight * (double)area_blend;
		if (!isfinite(extension) || extension < 0.0 || extension > (double)FLT_MAX)
			return 0;

		stretch_value = (float)extension;
		if (!silk_math_is_finite_float(stretch_value))
			return 0;
		stretch[vertex_index] = stretch_value;
		if (column == 0u)
			stretch[vertex_index + columns] = stretch_value;
	}

	return 1;
}

static int silk_stocking_update_rise_strain(
	const SilkStockingRisePatch *patch,
	const SilkStockingMesh meshes[2],
	float *stretch[2])
{
	const SilkStockingMesh *anchor_mesh = &meshes[patch->anchor_chart_index];
	const size_t anchor_vertex = patch->anchor_position_offset / 3u;
	const SilkVec3 current_anchor = anchor_mesh->positions[anchor_vertex];
	const SilkVec3 current_rest_anchor =
		anchor_mesh->rest_positions[anchor_vertex];
	const double load_x =
		(double)current_anchor.x - (double)current_rest_anchor.x;
	const double load_y =
		(double)current_anchor.y - (double)current_rest_anchor.y;
	const double load_z =
		(double)current_anchor.z - (double)current_rest_anchor.z;
	const double load = hypot(hypot(load_x, load_y), load_z);
	size_t node_index;

	if (!isfinite(load) || load > (double)FLT_MAX)
		return 0;

	for (node_index = 0u; node_index < patch->node_count; ++node_index)
	{
		const SilkStockingRisePatchNode *node = &patch->nodes[node_index];
		const SilkStockingMesh *node_mesh = &meshes[node->chart_index];
		const SilkVec3 node_rest = node_mesh->rest_positions[node->vertex_index];
		double extension = 0.0;
		size_t neighbor_index;
		size_t copy_index;
		double stretch_value;

		if (!silk_stocking_is_finite_vec3(node_rest) ||
			!silk_stocking_is_finite_vec3(node->displacement))
		{
			return 0;
		}

		for (neighbor_index = 0u;
			neighbor_index < node->neighbor_count;
			++neighbor_index)
		{
			const size_t local_neighbor =
				(size_t)patch->neighbors[node->neighbor_offset + neighbor_index];
			const SilkStockingRisePatchNode *neighbor = &patch->nodes[local_neighbor];
			const SilkStockingMesh *neighbor_mesh = &meshes[neighbor->chart_index];
			const SilkVec3 neighbor_rest =
				neighbor_mesh->rest_positions[neighbor->vertex_index];
			double rest_edge[3];
			double current_edge[3];
			double rest_length;
			double current_length;

			if (!silk_stocking_is_finite_vec3(neighbor_rest) ||
				!silk_stocking_is_finite_vec3(neighbor->displacement))
			{
				return 0;
			}

			rest_edge[0] = (double)node_rest.x - (double)neighbor_rest.x;
			rest_edge[1] = (double)node_rest.y - (double)neighbor_rest.y;
			rest_edge[2] = (double)node_rest.z - (double)neighbor_rest.z;
			rest_length = silk_stocking_length3(rest_edge);
			if (!isfinite(rest_length))
				return 0;
			if (rest_length <= 0.002)
				continue;

			current_edge[0] = rest_edge[0] +
				(double)node->displacement.x - (double)neighbor->displacement.x;
			current_edge[1] = rest_edge[1] +
				(double)node->displacement.y - (double)neighbor->displacement.y;
			current_edge[2] = rest_edge[2] +
				(double)node->displacement.z - (double)neighbor->displacement.z;
			current_length = silk_stocking_length3(current_edge);
			if (!isfinite(current_length))
				return 0;
			extension = fmax(extension, current_length / rest_length - 1.0);
		}

		stretch_value =
			extension + 0.95 * load * (double)node->load_weight;
		if (!isfinite(stretch_value) ||
			stretch_value < 0.0 || stretch_value > (double)FLT_MAX)
		{
			return 0;
		}

		for (copy_index = 0u; copy_index < node->copy_count; ++copy_index)
		{
			const SilkRiseStitchCopy *copy =
				&patch->copies[node->copy_offset + copy_index];
			if (copy->chart_index > 1u ||
				(size_t)copy->vertex_index >= meshes[copy->chart_index].vertex_count)
			{
				return 0;
			}
			stretch[copy->chart_index][copy->vertex_index] = (float)stretch_value;
		}
	}

	return 1;
}

/*
 * Publish the CPU reference's post-substep material and geometry attributes.
 * The caller invokes this once after all fixed substeps. The two chart-local
 * geometry rebuilds use disjoint staging buffers and join before rise normals
 * are reconciled across the shared stitch graph and results are committed.
 */
typedef struct SilkStockingDerivedChartContext
{
	const SilkStockingMesh *meshes;
	SilkVec3 **normal_buffers;
	SilkVec3 *bounds_centers;
	float *bounds_radii;
} SilkStockingDerivedChartContext;

static int silk_stocking_rebuild_chart_range(
	void *opaque,
	size_t begin,
	size_t end)
{
	SilkStockingDerivedChartContext *context =
		(SilkStockingDerivedChartContext *)opaque;
	size_t chart_index;

	if (context == NULL || context->meshes == NULL ||
		context->normal_buffers == NULL || context->bounds_centers == NULL ||
		context->bounds_radii == NULL || end > 2u || begin > end)
		return 0;

	for (chart_index = begin; chart_index < end; ++chart_index)
	{
		const SilkStockingMesh *mesh = &context->meshes[chart_index];
		if (!silk_geometry_rebuild_stocking_derived_data(
				mesh, mesh->positions, context->normal_buffers[chart_index],
				&context->bounds_centers[chart_index],
				&context->bounds_radii[chart_index]))
			return 0;
	}
	return 1;
}

int silk_stocking_update_derived_data(
	const SilkStockingPatch *leg_patch,
	const SilkStockingRisePatch *rise_patch,
	const SilkStockingDrag *drag,
	SilkStockingMesh meshes[2],
	const SilkRiseStitchGraph *rise_graph)
{
	const int has_leg_patch =
		leg_patch != NULL && leg_patch->initialized == 1;
	const int has_rise_patch =
		rise_patch != NULL && rise_patch->initialized == 1;
	SilkVec3 *normal_buffers[2] = {NULL, NULL};
	float *stretch_buffers[2] = {NULL, NULL};
	SilkVec3 bounds_centers[2];
	float bounds_radii[2];
	size_t chart_index;
	int result = 0;

	if (!has_leg_patch && !has_rise_patch)
		return 1;

	if (has_leg_patch == has_rise_patch ||
		drag == NULL || drag->initialized != 1 ||
		drag->solver_initialized != 1 ||
		!silk_stocking_is_finite_vec3(drag->anchor_rest_position) ||
		meshes == NULL || rise_graph == NULL ||
		!silk_stocking_validate_solver_mesh(&meshes[0], -1) ||
		!silk_stocking_validate_solver_mesh(&meshes[1], 1))
	{
		return 0;
	}

	if (has_leg_patch)
	{
		const size_t chart_index = leg_patch->side < 0 ? 0u : 1u;
		if (!silk_stocking_validate_leg_solver_patch(
				leg_patch, &meshes[chart_index]) ||
			leg_patch->anchor_position_offset % 3u != 0u ||
			leg_patch->anchor_position_offset / 3u >= meshes[chart_index].vertex_count)
		{
			return 0;
		}
	}
	else if (!silk_stocking_validate_rise_solver_patch(rise_patch, meshes))
	{
		return 0;
	}

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		const SilkStockingMesh *mesh = &meshes[chart_index];

		if (mesh->vertex_count > SIZE_MAX / sizeof(*normal_buffers[chart_index]) ||
			mesh->vertex_count > SIZE_MAX / sizeof(*stretch_buffers[chart_index]))
		{
			goto cleanup;
		}
		normal_buffers[chart_index] = (SilkVec3 *)malloc(
			mesh->vertex_count * sizeof(*normal_buffers[chart_index]));
		stretch_buffers[chart_index] = (float *)malloc(
			mesh->vertex_count * sizeof(*stretch_buffers[chart_index]));
		if (normal_buffers[chart_index] == NULL ||
			stretch_buffers[chart_index] == NULL)
		{
			goto cleanup;
		}
		memcpy(
			stretch_buffers[chart_index],
			mesh->stretch,
			mesh->vertex_count * sizeof(*stretch_buffers[chart_index]));
	}

	{
		SilkStockingDerivedChartContext context;
		context.meshes = meshes;
		context.normal_buffers = normal_buffers;
		context.bounds_centers = bounds_centers;
		context.bounds_radii = bounds_radii;
		if (!silk_jobs_parallel_for(
				2u, 1u, silk_stocking_rebuild_chart_range, &context))
			goto cleanup;
	}

	if (has_leg_patch)
	{
		const size_t chart_index = leg_patch->side < 0 ? 0u : 1u;
		if (!silk_stocking_update_leg_strain(
			leg_patch, &meshes[chart_index],
			stretch_buffers[chart_index]))
		{
			goto cleanup;
		}
	}
	else if (!silk_stocking_update_rise_strain(
			rise_patch, meshes, stretch_buffers))
	{
		goto cleanup;
	}

	if (!silk_geometry_update_rise_stitch_normals(
			rise_graph,
			&meshes[0],
			meshes[0].positions,
			normal_buffers[0],
			&meshes[1],
			meshes[1].positions,
			normal_buffers[1]))
	{
		goto cleanup;
	}

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		const SilkStockingMesh *mesh = &meshes[chart_index];
		size_t vertex_index;

		for (vertex_index = 0u; vertex_index < mesh->vertex_count; ++vertex_index)
		{
			if (!silk_stocking_is_finite_vec3(normal_buffers[chart_index][vertex_index]) ||
				!silk_math_is_finite_float(stretch_buffers[chart_index][vertex_index]))
			{
				goto cleanup;
			}
		}
	}

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		SilkStockingMesh *mesh = &meshes[chart_index];
		memcpy(
			mesh->normals,
			normal_buffers[chart_index],
			mesh->vertex_count * sizeof(*mesh->normals));
		memcpy(
			mesh->stretch,
			stretch_buffers[chart_index],
			mesh->vertex_count * sizeof(*mesh->stretch));
		mesh->bounds_center = bounds_centers[chart_index];
		mesh->bounds_radius = bounds_radii[chart_index];
	}

	result = 1;

cleanup:
	free(normal_buffers[0]);
	free(normal_buffers[1]);
	free(stretch_buffers[0]);
	free(stretch_buffers[1]);
	return result;
}
