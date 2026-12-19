#include "scene.h"
#include "jobs.h"

#include <math.h>
#include <string.h>

#define SILK_SCENE_SIDE_COUNT 2u
#define SILK_SCENE_LEG_SKIN_INDEX_COUNT 102528u
#define SILK_SCENE_VECTOR_WEIGHT_TOLERANCE 1.0e-4

typedef struct SilkSceneSideBuildContext
{
	const SilkProfileSet *profiles;
	const SilkArchOffsetLookup *arch_offsets;
	const SilkTightsCourseMap *course_map;
	SilkSceneGeometry *scene;
} SilkSceneSideBuildContext;

static int silk_scene_build_side_range(void *opaque, size_t begin, size_t end)
{
	static const int scene_sides[SILK_SCENE_SIDE_COUNT] = {-1, 1};
	SilkSceneSideBuildContext *context = (SilkSceneSideBuildContext *)opaque;
	size_t side_index;

	if (context == NULL || context->profiles == NULL ||
		context->arch_offsets == NULL || context->course_map == NULL ||
		context->scene == NULL || end > SILK_SCENE_SIDE_COUNT || begin > end)
		return 0;

	for (side_index = begin; side_index < end; ++side_index)
	{
		const int side = scene_sides[side_index];
		if (!silk_geometry_build_leg_skin_mesh(
				context->profiles, context->arch_offsets, side,
				&context->scene->leg_skin[side_index]) ||
			!silk_geometry_build_stocking_mesh(
				context->profiles, context->arch_offsets, context->course_map, side,
				&context->scene->stockings[side_index]))
			return 0;
	}

	return 1;
}

static int silk_scene_is_finite_float(float value)
{
	return isfinite((double)value) != 0;
}

static int silk_scene_is_finite_vec3(SilkVec3 value)
{
	return silk_scene_is_finite_float(value.x) &&
		silk_scene_is_finite_float(value.y) &&
		silk_scene_is_finite_float(value.z);
}

/*
 * Source chart directions are normalized when defined; degenerate vertices
 * intentionally retain a zero vector. Reject partially normalized attributes.
 */
static int silk_scene_is_unit_or_zero_vec3(SilkVec3 value)
{
	double length_squared;

	if (!silk_scene_is_finite_vec3(value))
		return 0;

	length_squared =
		(double)value.x * (double)value.x +
		(double)value.y * (double)value.y +
		(double)value.z * (double)value.z;

	return length_squared <= 1.0e-12 ||
		fabs(length_squared - 1.0) <= 1.0e-3;
}

static int silk_scene_mesh_is_empty(const SilkGeometryMesh *mesh)
{
	return mesh != NULL &&
		mesh->positions == NULL &&
		mesh->normals == NULL &&
		mesh->uvs == NULL &&
		mesh->indices == NULL &&
		mesh->vertex_count == 0u &&
		mesh->index_count == 0u;
}

static int silk_scene_torso_geometry_is_empty(const SilkTorsoGeometry *torso)
{
	return torso != NULL &&
		torso->initialized == 0 &&
		silk_scene_mesh_is_empty(&torso->yoke) &&
		silk_scene_mesh_is_empty(&torso->abdomen) &&
		torso->height_above_band == NULL &&
		torso->height_above_band_count == 0u;
}

static int silk_scene_stocking_is_empty(const SilkStockingMesh *mesh)
{
	return mesh != NULL &&
		mesh->rest_positions == NULL &&
		mesh->rest_normals == NULL &&
		mesh->positions == NULL &&
		mesh->normals == NULL &&
		mesh->rest_wale == NULL &&
		mesh->uvs == NULL &&
		mesh->stretch == NULL &&
		mesh->indices == NULL &&
		mesh->vertex_count == 0u &&
		mesh->index_count == 0u &&
		mesh->bounds_center.x == 0.0f &&
		mesh->bounds_center.y == 0.0f &&
		mesh->bounds_center.z == 0.0f &&
		mesh->bounds_radius == 0.0f &&
		mesh->rest_bounds_center.x == 0.0f &&
		mesh->rest_bounds_center.y == 0.0f &&
		mesh->rest_bounds_center.z == 0.0f &&
		mesh->rest_bounds_radius == 0.0f;
}

static int silk_scene_rise_graph_is_empty(const SilkRiseStitchGraph *graph)
{
	return graph != NULL &&
		graph->left_rise_ids == NULL &&
		graph->right_rise_ids == NULL &&
		graph->nodes == NULL &&
		graph->copies == NULL &&
		graph->adjacent_ids == NULL &&
		graph->faces == NULL &&
		graph->node_count == 0u &&
		graph->copy_count == 0u &&
		graph->adjacent_count == 0u &&
		graph->face_count == 0u;
}

static int silk_scene_hull_is_empty(const SilkSkirtCollisionHull *hull)
{
	return hull != NULL &&
		hull->radii == NULL &&
		hull->hanging == NULL &&
		hull->contact == NULL &&
		hull->base_row_max_radius == NULL &&
		hull->row_max_radius == NULL &&
		hull->sample_count == 0u &&
		hull->initialized == 0;
}

static int silk_scene_rest_geometry_is_empty(const SilkSkirtRestGeometry *geometry)
{
	return geometry != NULL &&
		silk_scene_mesh_is_empty(&geometry->render_mesh) &&
		silk_scene_mesh_is_empty(&geometry->waistband_mesh) &&
		silk_scene_mesh_is_empty(&geometry->hem_facing_mesh) &&
		geometry->simulation_rest_positions == NULL &&
		geometry->render_node_ids == NULL &&
		geometry->render_node_weights == NULL &&
		geometry->render_clearance == NULL &&
		geometry->simulation_node_count == 0u &&
		geometry->render_vertex_count == 0u &&
		geometry->initialized == 0;
}

static int silk_scene_simulation_is_empty(const SilkSkirtSimulation *simulation)
{
	return simulation != NULL &&
		simulation->rest_geometry == NULL &&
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
		simulation->initialized == 0;
}

static int silk_scene_colliders_are_empty(const SilkLegColliders *colliders)
{
	return colliders != NULL &&
		colliders->initialized == 0 &&
		colliders->legs[0].rows == NULL &&
		colliders->legs[1].rows == NULL &&
		colliders->legs[0].row_count == 0u &&
		colliders->legs[1].row_count == 0u;
}

static int silk_scene_geometry_is_empty(const SilkSceneGeometry *scene)
{
	size_t side_index;

	if (scene == NULL ||
		scene->initialized != 0 ||
		scene->profiles.initialized != 0 ||
		scene->arch_offsets.initialized != 0 ||
		scene->tights_course_map.initialized != 0 ||
		!silk_scene_torso_geometry_is_empty(&scene->torso) ||
		!silk_scene_rise_graph_is_empty(&scene->rise_stitches) ||
		!silk_scene_mesh_is_empty(&scene->pelvic_saddle) ||
		!silk_scene_mesh_is_empty(&scene->briefs) ||
		!silk_scene_hull_is_empty(&scene->skirt_hull) ||
		!silk_scene_rest_geometry_is_empty(&scene->skirt_rest_geometry) ||
		!silk_scene_simulation_is_empty(&scene->skirt_simulation) ||
		!silk_scene_colliders_are_empty(&scene->leg_colliders))
		return 0;

	for (side_index = 0u; side_index < SILK_SCENE_SIDE_COUNT; ++side_index)
		if (!silk_scene_mesh_is_empty(&scene->leg_skin[side_index]) ||
			!silk_scene_stocking_is_empty(&scene->stockings[side_index]))
			return 0;

	return 1;
}

static int silk_scene_validate_mesh(
	const SilkGeometryMesh *mesh,
	int expected_side,
	size_t minimum_vertex_count,
	size_t minimum_index_count)
{
	size_t vertex_index;
	size_t index;

	if (mesh == NULL ||
		mesh->positions == NULL ||
		mesh->normals == NULL ||
		mesh->uvs == NULL ||
		mesh->indices == NULL ||
		mesh->side != expected_side ||
		mesh->vertex_count < minimum_vertex_count ||
		mesh->index_count < minimum_index_count ||
		mesh->index_count % 3u != 0u ||
		!silk_scene_is_finite_vec3(mesh->bounds_center) ||
		!silk_scene_is_finite_float(mesh->bounds_radius) ||
		mesh->bounds_radius < 0.0f)
		return 0;

	for (vertex_index = 0u; vertex_index < mesh->vertex_count; ++vertex_index)
	{
		const SilkVec3 position = mesh->positions[vertex_index];
		const SilkVec3 normal = mesh->normals[vertex_index];

		if (!silk_scene_is_finite_vec3(position) ||
			!silk_scene_is_finite_vec3(normal) ||
			!silk_scene_is_finite_float(mesh->uvs[vertex_index * 2u]) ||
			!silk_scene_is_finite_float(mesh->uvs[vertex_index * 2u + 1u]))
			return 0;
	}

	for (index = 0u; index < mesh->index_count; ++index)
		if ((size_t)mesh->indices[index] >= mesh->vertex_count)
			return 0;

	return 1;
}

static int silk_scene_validate_torso_geometry(const SilkTorsoGeometry *torso)
{
	size_t index;

	if (torso == NULL ||
		torso->initialized != 1 ||
		torso->height_above_band == NULL ||
		torso->height_above_band_count !=
			(size_t)SILK_GEOMETRY_ABDOMEN_VERTEX_COUNT ||
		torso->yoke.side != 0 ||
		torso->yoke.vertex_count !=
			(size_t)SILK_GEOMETRY_TORSO_YOKE_VERTEX_COUNT ||
		torso->yoke.index_count !=
			(size_t)SILK_GEOMETRY_TORSO_YOKE_INDEX_COUNT ||
		torso->abdomen.side != 0 ||
		torso->abdomen.vertex_count !=
			(size_t)SILK_GEOMETRY_ABDOMEN_VERTEX_COUNT ||
		torso->abdomen.index_count !=
			(size_t)SILK_GEOMETRY_ABDOMEN_INDEX_COUNT ||
		!silk_scene_validate_mesh(
			&torso->yoke, 0,
			(size_t)SILK_GEOMETRY_TORSO_YOKE_VERTEX_COUNT,
			(size_t)SILK_GEOMETRY_TORSO_YOKE_INDEX_COUNT) ||
		!silk_scene_validate_mesh(
			&torso->abdomen, 0,
			(size_t)SILK_GEOMETRY_ABDOMEN_VERTEX_COUNT,
			(size_t)SILK_GEOMETRY_ABDOMEN_INDEX_COUNT))
		return 0;

	for (index = 0u; index < torso->height_above_band_count; ++index)
		if (!silk_scene_is_finite_float(torso->height_above_band[index]))
			return 0;

	return 1;
}

static int silk_scene_validate_stocking(
	const SilkStockingMesh *mesh,
	int expected_side)
{
	size_t vertex_index;
	size_t index;

	if (mesh == NULL ||
		mesh->rest_positions == NULL ||
		mesh->rest_normals == NULL ||
		mesh->positions == NULL ||
		mesh->normals == NULL ||
		mesh->rest_wale == NULL ||
		mesh->uvs == NULL ||
		mesh->stretch == NULL ||
		mesh->indices == NULL ||
		mesh->side != expected_side ||
		mesh->vertex_count != (size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT ||
		mesh->index_count == 0u ||
		mesh->index_count % 3u != 0u ||
		!silk_scene_is_finite_vec3(mesh->bounds_center) ||
		!silk_scene_is_finite_float(mesh->bounds_radius) ||
		mesh->bounds_radius < 0.0f ||
		!silk_scene_is_finite_vec3(mesh->rest_bounds_center) ||
		!silk_scene_is_finite_float(mesh->rest_bounds_radius) ||
		mesh->rest_bounds_radius < 0.0f)
		return 0;

	for (vertex_index = 0u; vertex_index < mesh->vertex_count; ++vertex_index)
	{
		const float u = mesh->uvs[vertex_index * 2u];
		const float v = mesh->uvs[vertex_index * 2u + 1u];

		if (!silk_scene_is_finite_vec3(mesh->rest_positions[vertex_index]) ||
			!silk_scene_is_unit_or_zero_vec3(mesh->rest_normals[vertex_index]) ||
			!silk_scene_is_finite_vec3(mesh->positions[vertex_index]) ||
			!silk_scene_is_unit_or_zero_vec3(mesh->normals[vertex_index]) ||
			!silk_scene_is_unit_or_zero_vec3(mesh->rest_wale[vertex_index]) ||
			!silk_scene_is_finite_float(u) ||
			!silk_scene_is_finite_float(v) ||
			u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f ||
			!silk_scene_is_finite_float(mesh->stretch[vertex_index]) ||
			mesh->stretch[vertex_index] < 0.0f)
			return 0;
	}

	for (index = 0u; index < mesh->index_count; ++index)
		if ((size_t)mesh->indices[index] >= mesh->vertex_count)
			return 0;

	return 1;
}

static int silk_scene_validate_rise_graph(
	const SilkRiseStitchGraph *graph,
	const SilkStockingMesh *left_mesh,
	const SilkStockingMesh *right_mesh)
{
	size_t node_index;
	size_t copy_index;
	size_t adjacent_index;
	size_t face_index;
	size_t vertex_index;

	if (graph == NULL ||
		graph->left_rise_ids == NULL ||
		graph->right_rise_ids == NULL ||
		graph->nodes == NULL ||
		graph->copies == NULL ||
		graph->adjacent_ids == NULL ||
		graph->faces == NULL ||
		graph->left_vertex_count != left_mesh->vertex_count ||
		graph->right_vertex_count != right_mesh->vertex_count ||
		graph->node_count == 0u ||
		graph->joined_stitch_count == 0u ||
		graph->copy_count == 0u ||
		graph->adjacent_count == 0u ||
		graph->face_count == 0u)
		return 0;

	for (vertex_index = 0u; vertex_index < graph->left_vertex_count; ++vertex_index)
		if (graph->left_rise_ids[vertex_index] != SILK_GEOMETRY_INVALID_RISE_ID &&
			(size_t)graph->left_rise_ids[vertex_index] >= graph->node_count)
			return 0;

	for (vertex_index = 0u; vertex_index < graph->right_vertex_count; ++vertex_index)
		if (graph->right_rise_ids[vertex_index] != SILK_GEOMETRY_INVALID_RISE_ID &&
			(size_t)graph->right_rise_ids[vertex_index] >= graph->node_count)
			return 0;

	for (node_index = 0u; node_index < graph->node_count; ++node_index)
	{
		const SilkRiseStitchNode *node = &graph->nodes[node_index];

		if (!silk_scene_is_finite_vec3(node->rest_position) ||
			node->copy_offset > graph->copy_count ||
			node->copy_count > graph->copy_count - node->copy_offset ||
			node->adjacent_offset > graph->adjacent_count ||
			node->adjacent_count > graph->adjacent_count - node->adjacent_offset ||
			node->face_offset > graph->face_count ||
			node->face_count > graph->face_count - node->face_offset)
			return 0;
	}

	for (copy_index = 0u; copy_index < graph->copy_count; ++copy_index)
	{
		const SilkRiseStitchCopy *copy = &graph->copies[copy_index];
		const size_t chart_vertex_count =
			copy->chart_index == 0u ? left_mesh->vertex_count : right_mesh->vertex_count;

		if (copy->chart_index > 1u ||
			(size_t)copy->vertex_index >= chart_vertex_count)
			return 0;
	}

	for (adjacent_index = 0u; adjacent_index < graph->adjacent_count; ++adjacent_index)
		if ((size_t)graph->adjacent_ids[adjacent_index] >= graph->node_count)
			return 0;

	for (face_index = 0u; face_index < graph->face_count; ++face_index)
	{
		const SilkRiseStitchFace *face = &graph->faces[face_index];
		const size_t chart_index = (size_t)face->chart_index;
		const size_t chart_index_count =
			chart_index == 0u ? left_mesh->index_count : right_mesh->index_count;

		if (chart_index > 1u ||
			chart_index_count < 3u ||
			face->index_offset > chart_index_count - 3u)
			return 0;
	}

	return 1;
}


static int silk_scene_validate_skirt_hull(const SilkSkirtCollisionHull *hull)
{
	size_t sample_index;

	if (hull == NULL ||
		hull->initialized != 1 ||
		hull->radii == NULL ||
		hull->hanging == NULL ||
		hull->contact == NULL ||
		hull->base_row_max_radius == NULL ||
		hull->row_max_radius == NULL ||
		hull->sample_count != (size_t)SILK_SKIRT_HULL_SAMPLE_COUNT ||
		!isfinite(hull->center_z))
		return 0;

	for (sample_index = 0u; sample_index < hull->sample_count; ++sample_index)
	{
		if (!silk_scene_is_finite_float(hull->radii[sample_index]) ||
			!silk_scene_is_finite_float(hull->hanging[sample_index]) ||
			!silk_scene_is_finite_float(hull->contact[sample_index]) ||
			hull->radii[sample_index] < 0.0f ||
			hull->hanging[sample_index] < 0.0f ||
			hull->contact[sample_index] < 0.0f)
			return 0;
	}

	{
		size_t row;
		for (row = 0u; row <= (size_t)SILK_SKIRT_HULL_ROWS; ++row)
		{
			const size_t row_offset = row * (size_t)SILK_SKIRT_HULL_STRIDE;
			float base_maximum = 0.0f;
			float current_maximum = 0.0f;
			size_t column;

			for (column = 0u; column < (size_t)SILK_SKIRT_HULL_COLUMNS; ++column)
			{
				const size_t offset = row_offset + column;
				const float base = hull->radii[offset];
				const float current = fmaxf(base, hull->contact[offset]);

				if (base > base_maximum)
					base_maximum = base;
				if (current > current_maximum)
					current_maximum = current;
			}

			if (!silk_scene_is_finite_float(hull->base_row_max_radius[row]) ||
				!silk_scene_is_finite_float(hull->row_max_radius[row]) ||
				hull->base_row_max_radius[row] != base_maximum ||
				hull->row_max_radius[row] != current_maximum)
				return 0;
		}
	}

	return 1;
}

static int silk_scene_validate_skirt_rest_geometry(
	const SilkSkirtRestGeometry *geometry)
{
	size_t vertex_index;
	size_t corner_index;
	const size_t expected_render_vertices =
		(size_t)SILK_SKIRT_RENDER_VERTEX_COUNT;
	const size_t expected_simulation_nodes =
		(size_t)SILK_SKIRT_SIMULATION_NODE_COUNT;

	if (geometry == NULL ||
		geometry->initialized != 1 ||
		geometry->simulation_rest_positions == NULL ||
		geometry->render_node_ids == NULL ||
		geometry->render_node_weights == NULL ||
		geometry->render_clearance == NULL ||
		geometry->simulation_node_count != expected_simulation_nodes ||
		geometry->render_vertex_count != expected_render_vertices ||
		!silk_scene_validate_mesh(
			&geometry->render_mesh, 0,
			expected_render_vertices,
			(size_t)SILK_SKIRT_RENDER_INDEX_COUNT) ||
		!silk_scene_validate_mesh(
			&geometry->waistband_mesh, 0,
			(size_t)SILK_SKIRT_WAISTBAND_VERTEX_COUNT,
			(size_t)SILK_SKIRT_WAISTBAND_INDEX_COUNT) ||
		!silk_scene_validate_mesh(
			&geometry->hem_facing_mesh, 0,
			(size_t)SILK_SKIRT_HEM_VERTEX_COUNT,
			(size_t)SILK_SKIRT_HEM_INDEX_COUNT))
		return 0;

	for (vertex_index = 0u; vertex_index < expected_simulation_nodes; ++vertex_index)
		if (!silk_scene_is_finite_vec3(geometry->simulation_rest_positions[vertex_index]))
			return 0;

	for (vertex_index = 0u; vertex_index < expected_render_vertices; ++vertex_index)
	{
		double weight_sum = 0.0;

		if (!silk_scene_is_finite_float(geometry->render_clearance[vertex_index]) ||
			geometry->render_clearance[vertex_index] < 0.0f)
			return 0;

		for (corner_index = 0u;
			corner_index < (size_t)SILK_SKIRT_RENDER_MAP_CORNER_COUNT;
			++corner_index)
		{
			const size_t map_index =
				vertex_index * (size_t)SILK_SKIRT_RENDER_MAP_CORNER_COUNT +
				corner_index;
			const float weight = geometry->render_node_weights[map_index];

			if ((size_t)geometry->render_node_ids[map_index] >= expected_simulation_nodes ||
				!silk_scene_is_finite_float(weight) ||
				weight < 0.0f)
				return 0;

			weight_sum += (double)weight;
		}

		if (!isfinite(weight_sum) ||
			fabs(weight_sum - 1.0) > SILK_SCENE_VECTOR_WEIGHT_TOLERANCE)
			return 0;
	}

	return 1;
}

static int silk_scene_validate_skirt_simulation(
	const SilkSkirtSimulation *simulation,
	const SilkSkirtRestGeometry *rest_geometry)
{
	size_t node_index;
	size_t neighbor_index;
	size_t edge_index;
	const size_t node_count = (size_t)SILK_SKIRT_SIMULATION_NODE_COUNT;
	const size_t edge_count = (size_t)SILK_SKIRT_SIMULATION_EDGE_COUNT;
	const size_t column_count = (size_t)SILK_SKIRT_SIMULATION_COLUMNS;

	if (simulation == NULL ||
		simulation->initialized != 1 ||
		simulation->rest_geometry != rest_geometry ||
		simulation->node_count != node_count ||
		simulation->edge_count != edge_count ||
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
		!silk_scene_validate_mesh(
			&simulation->render_mesh, 0,
			(size_t)SILK_SKIRT_RENDER_VERTEX_COUNT,
			(size_t)SILK_SKIRT_RENDER_INDEX_COUNT) ||
		!silk_scene_validate_mesh(
			&simulation->hem_facing_mesh, 0,
			(size_t)SILK_SKIRT_HEM_VERTEX_COUNT,
			(size_t)SILK_SKIRT_HEM_INDEX_COUNT) ||
		simulation->edge_shadow_rgba == NULL ||
		!isfinite(simulation->wind_x) ||
		!isfinite(simulation->wind_z) ||
		!isfinite(simulation->awake))
		return 0;

	for (node_index = 0u; node_index < node_count; ++node_index)
	{
		if (!silk_scene_is_finite_vec3(simulation->positions[node_index]) ||
			!silk_scene_is_finite_vec3(simulation->previous_positions[node_index]) ||
			!silk_scene_is_finite_vec3(simulation->calm_positions[node_index]) ||
			!silk_scene_is_finite_float(simulation->mobility[node_index]) ||
			!silk_scene_is_finite_float(simulation->hem[node_index]) ||
			!silk_scene_is_finite_float(simulation->clearance[node_index]) ||
			!silk_scene_is_finite_float(simulation->air_response[node_index]) ||
			simulation->mobility[node_index] < 0.0f ||
			simulation->clearance[node_index] < 0.0f)
			return 0;

		for (neighbor_index = 0u; neighbor_index < 4u; ++neighbor_index)
			if ((size_t)simulation->neighbors[node_index * 4u + neighbor_index] >= node_count)
				return 0;
	}

	for (node_index = 0u; node_index < column_count; ++node_index)
		if (!silk_scene_is_finite_float(simulation->air_speed[node_index]) ||
			!silk_scene_is_finite_float(simulation->flow_delay[node_index]) ||
			!silk_scene_is_finite_float(simulation->exposure[node_index]))
			return 0;

	for (edge_index = 0u; edge_index < edge_count; ++edge_index)
	{
		const size_t node_a = (size_t)simulation->edge_nodes[edge_index * 2u];
		const size_t node_b = (size_t)simulation->edge_nodes[edge_index * 2u + 1u];
		double mobility_sum;
		double expected_factor;

		if (node_a >= node_count || node_b >= node_count ||
			!silk_scene_is_finite_float(simulation->edge_rest_lengths[edge_index]) ||
			!silk_scene_is_finite_float(simulation->edge_stiffness[edge_index]) ||
			!isfinite(simulation->edge_constraint_factors[edge_index]) ||
			simulation->edge_rest_lengths[edge_index] < 0.0f ||
			simulation->edge_constraint_factors[edge_index] < 0.0)
			return 0;

		mobility_sum =
			(double)simulation->mobility[node_a] +
			(double)simulation->mobility[node_b];
		expected_factor = mobility_sum > 0.0 ?
			(double)simulation->edge_stiffness[edge_index] / mobility_sum : 0.0;
		if (!isfinite(expected_factor) ||
			fabs(simulation->edge_constraint_factors[edge_index] -
				expected_factor) > 1.0e-15 * fmax(1.0, fabs(expected_factor)))
			return 0;
	}

	return 1;
}

static int silk_scene_validate_leg_colliders(const SilkLegColliders *colliders)
{
	size_t side_index;

	if (colliders == NULL || colliders->initialized != 1)
		return 0;

	for (side_index = 0u; side_index < SILK_SCENE_SIDE_COUNT; ++side_index)
	{
		const int expected_side = side_index == 0u ? -1 : 1;
		const SilkLegCollider *leg = &colliders->legs[side_index];
		size_t row_index;

		if (leg->initialized != 1 ||
			leg->rows == NULL ||
			leg->side != expected_side ||
			leg->row_count != (size_t)SILK_GEOMETRY_LEG_COLLIDER_ROW_COUNT ||
			!silk_scene_is_finite_float(leg->pose_amount) ||
			leg->pose_amount < 0.0f ||
			leg->pose_amount > 1.0f)
			return 0;

		for (row_index = 0u; row_index < leg->row_count; ++row_index)
		{
			const SilkLegColliderRow *row = &leg->rows[row_index];
			size_t angle_index;
			float maximum_radius = 0.0f;

			if (!silk_scene_is_finite_float(row->center_x) ||
				!silk_scene_is_finite_float(row->center_z) ||
				!silk_scene_is_finite_float(row->bind_center_x) ||
				!silk_scene_is_finite_float(row->bind_center_z) ||
				!silk_scene_is_finite_float(row->pose_travel_x) ||
				!silk_scene_is_finite_float(row->pose_travel_z) ||
				!silk_scene_is_finite_float(row->bound) ||
				row->bound < 0.0f)
				return 0;

			for (angle_index = 0u;
				angle_index < (size_t)SILK_GEOMETRY_LEG_COLLIDER_ANGLE_COUNT;
				++angle_index)
			{
				const float radius = row->radial[angle_index];

				if (!silk_scene_is_finite_float(radius) || radius < 0.0f)
					return 0;
				if (radius > maximum_radius)
					maximum_radius = radius;
			}

			if (row->bound < maximum_radius)
				return 0;
		}
	}

	return 1;
}

int silk_scene_validate_geometry(const SilkSceneGeometry *scene)
{
	if (scene == NULL ||
		scene->initialized != 1 ||
		scene->profiles.initialized != 1 ||
		scene->arch_offsets.initialized != 1 ||
		scene->tights_course_map.initialized != 1)
		return 0;

	if (!silk_scene_validate_torso_geometry(&scene->torso))
		return 0;

	if (!silk_scene_validate_mesh(
			&scene->leg_skin[0], -1,
			(size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT,
			(size_t)SILK_SCENE_LEG_SKIN_INDEX_COUNT) ||
		!silk_scene_validate_mesh(
			&scene->leg_skin[1], 1,
			(size_t)SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT, 102528u) ||
		!silk_scene_validate_stocking(&scene->stockings[0], -1) ||
		!silk_scene_validate_stocking(&scene->stockings[1], 1) ||
		!silk_scene_validate_rise_graph(
			&scene->rise_stitches, &scene->stockings[0], &scene->stockings[1]) ||
		!silk_scene_validate_mesh(&scene->pelvic_saddle, 0, 2u, 3u) ||
		!silk_scene_validate_mesh(&scene->briefs, 0, 2u, 3u))
		return 0;

	if (!silk_scene_validate_skirt_hull(&scene->skirt_hull))
		return 0;

	if (!silk_scene_validate_skirt_rest_geometry(&scene->skirt_rest_geometry) ||
		!silk_scene_validate_skirt_simulation(
			&scene->skirt_simulation, &scene->skirt_rest_geometry) ||
		!silk_scene_validate_leg_colliders(&scene->leg_colliders))
		return 0;

	return 1;
}

void silk_scene_destroy_geometry(SilkSceneGeometry *scene)
{
	if (scene == NULL)
		return;

	/* Release consumers before the borrowed geometry and collision support. */
	silk_skirt_destroy_simulation(&scene->skirt_simulation);
	silk_skirt_destroy_rest_geometry(&scene->skirt_rest_geometry);
	silk_skirt_destroy_collision_hull(&scene->skirt_hull);
	silk_geometry_destroy_leg_colliders(&scene->leg_colliders);
	silk_geometry_destroy_mesh(&scene->briefs);
	silk_geometry_destroy_mesh(&scene->pelvic_saddle);
	silk_geometry_destroy_rise_stitch_graph(&scene->rise_stitches);

	silk_geometry_destroy_stocking_mesh(&scene->stockings[0]);
	silk_geometry_destroy_stocking_mesh(&scene->stockings[1]);
	silk_geometry_destroy_mesh(&scene->leg_skin[0]);
	silk_geometry_destroy_mesh(&scene->leg_skin[1]);
	silk_geometry_destroy_torso_geometry(&scene->torso);

	memset(scene, 0, sizeof(*scene));
}

int silk_scene_build_geometry(SilkSceneGeometry *result)
{
	SilkSceneGeometry temporary = {0};
	SilkSceneSideBuildContext side_build_context;

	if (result == NULL || !silk_scene_geometry_is_empty(result))
		return 0;

	if (!silk_profile_initialize(&temporary.profiles) ||
		!silk_geometry_prepare_arch_offsets(
			&temporary.profiles, &temporary.arch_offsets) ||
		!silk_geometry_prepare_tights_course_map(&temporary.tights_course_map) ||
		!silk_geometry_build_torso_geometry(
			&temporary.profiles, &temporary.torso))
		goto failure;

	/* Each side owns disjoint skin/hosiery outputs; join before rise stitching. */
	side_build_context.profiles = &temporary.profiles;
	side_build_context.arch_offsets = &temporary.arch_offsets;
	side_build_context.course_map = &temporary.tights_course_map;
	side_build_context.scene = &temporary;
	if (!silk_jobs_parallel_for(
			SILK_SCENE_SIDE_COUNT, 1u, silk_scene_build_side_range,
			&side_build_context))
		goto failure;

	/* The canonical rise graph is built only after both charts are complete. */
	if (!silk_geometry_build_rise_stitch_graph(
			&temporary.stockings[0],
			&temporary.stockings[1],
			&temporary.rise_stitches) ||
		!silk_geometry_update_rise_stitch_normals(
			&temporary.rise_stitches,
			&temporary.stockings[0],
			temporary.stockings[0].positions,
			temporary.stockings[0].normals,
			&temporary.stockings[1],
			temporary.stockings[1].positions,
			temporary.stockings[1].normals) ||
		!silk_geometry_build_pelvic_saddle_mesh(
			&temporary.profiles,
			&temporary.arch_offsets,
			&temporary.tights_course_map,
			&temporary.pelvic_saddle) ||
		!silk_geometry_build_briefs_mesh(
			&temporary.profiles,
			&temporary.tights_course_map,
			&temporary.leg_skin[0],
			&temporary.leg_skin[1],
			&temporary.pelvic_saddle,
			&temporary.briefs) ||
		!silk_skirt_build_collision_hull(
			&temporary.profiles,
			&temporary.arch_offsets,
			&temporary.briefs,
			&temporary.stockings[0],
			&temporary.stockings[1],
			&temporary.skirt_hull) ||
		!silk_skirt_build_rest_geometry(
			&temporary.profiles,
			&temporary.skirt_hull,
			&temporary.skirt_rest_geometry) ||
		!silk_skirt_initialize(
			&temporary.skirt_rest_geometry,
			&temporary.skirt_hull,
			&temporary.skirt_simulation) ||
		!silk_geometry_build_leg_colliders(
			&temporary.profiles,
			&temporary.arch_offsets,
			&temporary.leg_colliders))
		goto failure;

	temporary.initialized = 1;
	if (!silk_scene_validate_geometry(&temporary))
		goto failure;

	*result = temporary;

	/*
	 * The skirt simulation borrows rest_geometry. Rebase that pointer after
	 * transferring the temporary aggregate into its final owner address.
	 */
	result->skirt_simulation.rest_geometry = &result->skirt_rest_geometry;
	if (!silk_scene_validate_geometry(result))
	{
		silk_scene_destroy_geometry(result);
		return 0;
	}

	return 1;

failure:
	silk_scene_destroy_geometry(&temporary);
	return 0;
}
