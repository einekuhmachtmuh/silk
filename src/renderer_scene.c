#include "renderer_scene.h"

#include <math.h>

int silk_renderer_scene_hosiery_order(
	const SilkCamera *camera,
	SilkRendererSceneMeshRole *far_role,
	SilkRendererSceneMeshRole *near_role)
{
	double camera_x;
	double camera_z;
	double yaw;
	double right_near_score;

	if (camera == NULL || far_role == NULL || near_role == NULL ||
		far_role == near_role ||
		!isfinite((double)camera->forward.x) ||
		!isfinite((double)camera->forward.z))
	{
		return 0;
	}

	/* Roll and pitch do not change the horizontal camera-heading projection. */
	camera_x = -(double)camera->forward.x;
	camera_z = -(double)camera->forward.z;
	if (hypot(camera_x, camera_z) <= 1.0e-12)
	{
		return 0;
	}

	/* Preserve silk.html's original rightIsNear yaw heuristic exactly. */
	yaw = atan2(camera_x, camera_z);
	right_near_score = 0.78 * sin(yaw) + 0.10 * cos(yaw);
	if (right_near_score > 0.0)
	{
		*far_role = SILK_RENDERER_SCENE_MESH_HOSIERY_LEFT;
		*near_role = SILK_RENDERER_SCENE_MESH_HOSIERY_RIGHT;
	}
	else
	{
		*far_role = SILK_RENDERER_SCENE_MESH_HOSIERY_RIGHT;
		*near_role = SILK_RENDERER_SCENE_MESH_HOSIERY_LEFT;
	}

	return 1;
}

static int silk_renderer_scene_is_finite_vec3(SilkVec3 value)
{
	return isfinite((double)value.x) != 0 &&
		isfinite((double)value.y) != 0 &&
		isfinite((double)value.z) != 0;
}

static int silk_renderer_scene_mesh_is_valid(
	const SilkRendererSceneMesh *mesh)
{
	if (mesh == NULL ||
		(int)mesh->role < (int)SILK_RENDERER_SCENE_MESH_TORSO_YOKE ||
		(int)mesh->role > (int)SILK_RENDERER_SCENE_MESH_HOSIERY_RIGHT ||
		(int)mesh->material < (int)SILK_RENDERER_SCENE_MATERIAL_SKIN ||
		(int)mesh->material > (int)SILK_RENDERER_SCENE_MATERIAL_HOSIERY ||
		(int)mesh->vertex_layout < (int)SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV ||
		(int)mesh->vertex_layout > (int)SILK_RENDERER_SCENE_VERTEX_LAYOUT_HOSIERY ||
		mesh->positions == NULL || mesh->normals == NULL ||
		mesh->uvs == NULL || mesh->indices == NULL ||
		mesh->vertex_count < 3u || mesh->vertex_count > (size_t)UINT32_MAX ||
		mesh->index_count < 3u || mesh->index_count % 3u != 0u ||
		!silk_renderer_scene_is_finite_vec3(mesh->bounds_center) ||
		!isfinite((double)mesh->bounds_radius) || mesh->bounds_radius < 0.0f ||
		(mesh->side != -1 && mesh->side != 0 && mesh->side != 1))
	{
		return 0;
	}

	switch (mesh->vertex_layout)
	{
	case SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV:
		if (mesh->height_above_band != NULL ||
			mesh->height_above_band_count != 0u ||
			mesh->rest_positions != NULL ||
			mesh->rest_normals != NULL ||
			mesh->rest_wale != NULL ||
			mesh->stretch != NULL)
			return 0;
		break;

	case SILK_RENDERER_SCENE_VERTEX_LAYOUT_ABDOMEN_HEIGHT:
		if (mesh->height_above_band == NULL ||
			mesh->height_above_band_count != mesh->vertex_count ||
			mesh->rest_positions != NULL ||
			mesh->rest_normals != NULL ||
			mesh->rest_wale != NULL ||
			mesh->stretch != NULL)
			return 0;
		break;

	case SILK_RENDERER_SCENE_VERTEX_LAYOUT_HOSIERY:
		if (mesh->height_above_band != NULL ||
			mesh->height_above_band_count != 0u ||
			mesh->rest_positions == NULL ||
			mesh->rest_normals == NULL ||
			mesh->rest_wale == NULL ||
			mesh->stretch == NULL)
			return 0;
		break;

	default:
		return 0;
	}

	return 1;
}

static int silk_renderer_scene_add_geometry_mesh(
	SilkRendererSceneGeometry *geometry,
	SilkRendererSceneMeshRole role,
	SilkRendererSceneMaterial material,
	SilkRendererSceneVertexLayout vertex_layout,
	const SilkGeometryMesh *source,
	const float *height_above_band,
	uint32_t flags)
{
	SilkRendererSceneMesh *mesh;

	if (geometry == NULL || source == NULL ||
		geometry->mesh_count >= SILK_RENDERER_SCENE_MESH_COUNT ||
		source->positions == NULL || source->normals == NULL ||
		source->uvs == NULL || source->indices == NULL ||
		source->vertex_count == 0u || source->index_count == 0u)
	{
		return 0;
	}

	mesh = &geometry->meshes[geometry->mesh_count];
	mesh->role = role;
	mesh->material = material;
	mesh->vertex_layout = vertex_layout;
	mesh->positions = source->positions;
	mesh->normals = source->normals;
	mesh->uvs = source->uvs;
	mesh->height_above_band = height_above_band;
	mesh->height_above_band_count = height_above_band != NULL ? source->vertex_count : 0u;
	mesh->indices = source->indices;
	mesh->vertex_count = source->vertex_count;
	mesh->index_count = source->index_count;
	mesh->bounds_center = source->bounds_center;
	mesh->bounds_radius = source->bounds_radius;
	mesh->side = source->side;
	mesh->flags = flags;
	++geometry->mesh_count;
	return 1;
}

static int silk_renderer_scene_add_stocking_mesh(
	SilkRendererSceneGeometry *geometry,
	SilkRendererSceneMeshRole role,
	const SilkStockingMesh *source)
{
	SilkRendererSceneMesh *mesh;

	if (geometry == NULL || source == NULL ||
		geometry->mesh_count >= SILK_RENDERER_SCENE_MESH_COUNT ||
		source->positions == NULL || source->normals == NULL ||
		source->uvs == NULL || source->rest_positions == NULL ||
		source->rest_normals == NULL || source->rest_wale == NULL ||
		source->stretch == NULL || source->indices == NULL ||
		source->vertex_count == 0u || source->index_count == 0u)
	{
		return 0;
	}

	mesh = &geometry->meshes[geometry->mesh_count];
	mesh->role = role;
	mesh->material = SILK_RENDERER_SCENE_MATERIAL_HOSIERY;
	mesh->vertex_layout = SILK_RENDERER_SCENE_VERTEX_LAYOUT_HOSIERY;
	mesh->positions = source->positions;
	mesh->normals = source->normals;
	mesh->uvs = source->uvs;
	mesh->rest_positions = source->rest_positions;
	mesh->rest_normals = source->rest_normals;
	mesh->rest_wale = source->rest_wale;
	mesh->stretch = source->stretch;
	mesh->indices = source->indices;
	mesh->vertex_count = source->vertex_count;
	mesh->index_count = source->index_count;
	mesh->bounds_center = source->bounds_center;
	mesh->bounds_radius = source->bounds_radius;
	mesh->side = source->side;
	mesh->flags =
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_POSITIONS |
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_NORMALS |
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_AUXILIARY |
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_BOUNDS |
		SILK_RENDERER_SCENE_MESH_FLAG_TRANSPARENT |
		SILK_RENDERER_SCENE_MESH_FLAG_DOUBLE_SIDED |
		SILK_RENDERER_SCENE_MESH_FLAG_DEPTH_WRITE_DISABLED;
	++geometry->mesh_count;
	return 1;
}

int silk_renderer_scene_validate_geometry(
	const SilkRendererSceneGeometry *geometry)
{
	static const SilkRendererSceneMeshRole expected_roles[SILK_RENDERER_SCENE_MESH_COUNT] = {
		SILK_RENDERER_SCENE_MESH_TORSO_YOKE,
		SILK_RENDERER_SCENE_MESH_TORSO_ABDOMEN,
		SILK_RENDERER_SCENE_MESH_LEG_SKIN_LEFT,
		SILK_RENDERER_SCENE_MESH_LEG_SKIN_RIGHT,
		SILK_RENDERER_SCENE_MESH_PELVIC_SADDLE,
		SILK_RENDERER_SCENE_MESH_BRIEFS,
		SILK_RENDERER_SCENE_MESH_SKIRT_OUTER,
		SILK_RENDERER_SCENE_MESH_SKIRT_HEM_FACING,
		SILK_RENDERER_SCENE_MESH_SKIRT_WAISTBAND,
		SILK_RENDERER_SCENE_MESH_HOSIERY_LEFT,
		SILK_RENDERER_SCENE_MESH_HOSIERY_RIGHT
	};
	static const SilkRendererSceneMaterial expected_materials[SILK_RENDERER_SCENE_MESH_COUNT] = {
		SILK_RENDERER_SCENE_MATERIAL_SKIN,
		SILK_RENDERER_SCENE_MATERIAL_SKIN,
		SILK_RENDERER_SCENE_MATERIAL_SKIN,
		SILK_RENDERER_SCENE_MATERIAL_SKIN,
		SILK_RENDERER_SCENE_MATERIAL_SKIN,
		SILK_RENDERER_SCENE_MATERIAL_BRIEFS,
		SILK_RENDERER_SCENE_MATERIAL_SKIRT_OUTER,
		SILK_RENDERER_SCENE_MATERIAL_SKIRT_HEM_FACING,
		SILK_RENDERER_SCENE_MATERIAL_SKIRT_WAISTBAND,
		SILK_RENDERER_SCENE_MATERIAL_HOSIERY,
		SILK_RENDERER_SCENE_MATERIAL_HOSIERY
	};
	static const uint32_t expected_flags[SILK_RENDERER_SCENE_MESH_COUNT] = {
		0u,
		0u,
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_POSITIONS |
			SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_NORMALS |
			SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_BOUNDS,
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_POSITIONS |
			SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_NORMALS |
			SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_BOUNDS,
		0u,
		0u,
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_POSITIONS |
			SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_NORMALS |
			SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_BOUNDS,
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_POSITIONS |
			SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_NORMALS |
			SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_BOUNDS,
		0u,
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_POSITIONS |
			SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_NORMALS |
			SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_AUXILIARY |
			SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_BOUNDS |
			SILK_RENDERER_SCENE_MESH_FLAG_TRANSPARENT |
			SILK_RENDERER_SCENE_MESH_FLAG_DOUBLE_SIDED |
			SILK_RENDERER_SCENE_MESH_FLAG_DEPTH_WRITE_DISABLED,
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_POSITIONS |
			SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_NORMALS |
			SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_AUXILIARY |
			SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_BOUNDS |
			SILK_RENDERER_SCENE_MESH_FLAG_TRANSPARENT |
			SILK_RENDERER_SCENE_MESH_FLAG_DOUBLE_SIDED |
			SILK_RENDERER_SCENE_MESH_FLAG_DEPTH_WRITE_DISABLED
	};

	static const SilkRendererSceneVertexLayout expected_layouts[SILK_RENDERER_SCENE_MESH_COUNT] = {
		SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV,
		SILK_RENDERER_SCENE_VERTEX_LAYOUT_ABDOMEN_HEIGHT,
		SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV,
		SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV,
		SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV,
		SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV,
		SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV,
		SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV,
		SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV,
		SILK_RENDERER_SCENE_VERTEX_LAYOUT_HOSIERY,
		SILK_RENDERER_SCENE_VERTEX_LAYOUT_HOSIERY
	};
	size_t mesh_index;

	if (geometry == NULL ||
		geometry->mesh_count != SILK_RENDERER_SCENE_MESH_COUNT)
	{
		return 0;
	}

	for (mesh_index = 0u; mesh_index < SILK_RENDERER_SCENE_MESH_COUNT; ++mesh_index)
	{
		const SilkRendererSceneMesh *mesh = &geometry->meshes[mesh_index];
		const int expected_side =
			mesh_index == 2u || mesh_index == 9u ? -1 :
			mesh_index == 3u || mesh_index == 10u ? 1 : 0;

		if (!silk_renderer_scene_mesh_is_valid(mesh) ||
			mesh->role != expected_roles[mesh_index] ||
			mesh->material != expected_materials[mesh_index] ||
			mesh->vertex_layout != expected_layouts[mesh_index] ||
			mesh->side != expected_side ||
			mesh->flags != expected_flags[mesh_index])
		{
			return 0;
		}
	}

	return 1;
}

int silk_renderer_scene_build_geometry(
	const SilkSceneGeometry *scene,
	SilkRendererSceneGeometry *result)
{
	SilkRendererSceneGeometry temporary = {0};
	const uint32_t dynamic_surface_flags =
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_POSITIONS |
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_NORMALS |
		SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_BOUNDS;

	if (scene == NULL || result == NULL ||
		scene->initialized != 1 ||
		scene->torso.initialized != 1 ||
		scene->skirt_rest_geometry.initialized != 1 ||
		scene->skirt_simulation.initialized != 1 ||
		scene->torso.height_above_band == NULL ||
		scene->torso.height_above_band_count != scene->torso.abdomen.vertex_count)
	{
		return 0;
	}

	if (!silk_renderer_scene_add_geometry_mesh(
			&temporary,
			SILK_RENDERER_SCENE_MESH_TORSO_YOKE,
			SILK_RENDERER_SCENE_MATERIAL_SKIN,
			SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV,
			&scene->torso.yoke,
			NULL,
			0u) ||
		!silk_renderer_scene_add_geometry_mesh(
			&temporary,
			SILK_RENDERER_SCENE_MESH_TORSO_ABDOMEN,
			SILK_RENDERER_SCENE_MATERIAL_SKIN,
			SILK_RENDERER_SCENE_VERTEX_LAYOUT_ABDOMEN_HEIGHT,
			&scene->torso.abdomen,
			scene->torso.height_above_band,
			0u) ||
		!silk_renderer_scene_add_geometry_mesh(
			&temporary,
			SILK_RENDERER_SCENE_MESH_LEG_SKIN_LEFT,
			SILK_RENDERER_SCENE_MATERIAL_SKIN,
			SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV,
			&scene->leg_skin[0],
			NULL,
			dynamic_surface_flags) ||
		!silk_renderer_scene_add_geometry_mesh(
			&temporary,
			SILK_RENDERER_SCENE_MESH_LEG_SKIN_RIGHT,
			SILK_RENDERER_SCENE_MATERIAL_SKIN,
			SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV,
			&scene->leg_skin[1],
			NULL,
			dynamic_surface_flags) ||
		!silk_renderer_scene_add_geometry_mesh(
			&temporary,
			SILK_RENDERER_SCENE_MESH_PELVIC_SADDLE,
			SILK_RENDERER_SCENE_MATERIAL_SKIN,
			SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV,
			&scene->pelvic_saddle,
			NULL,
			0u) ||
		!silk_renderer_scene_add_geometry_mesh(
			&temporary,
			SILK_RENDERER_SCENE_MESH_BRIEFS,
			SILK_RENDERER_SCENE_MATERIAL_BRIEFS,
			SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV,
			&scene->briefs,
			NULL,
			0u) ||
		!silk_renderer_scene_add_geometry_mesh(
			&temporary,
			SILK_RENDERER_SCENE_MESH_SKIRT_OUTER,
			SILK_RENDERER_SCENE_MATERIAL_SKIRT_OUTER,
			SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV,
			&scene->skirt_simulation.render_mesh,
			NULL,
			dynamic_surface_flags) ||
		!silk_renderer_scene_add_geometry_mesh(
			&temporary,
			SILK_RENDERER_SCENE_MESH_SKIRT_HEM_FACING,
			SILK_RENDERER_SCENE_MATERIAL_SKIRT_HEM_FACING,
			SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV,
			&scene->skirt_simulation.hem_facing_mesh,
			NULL,
			dynamic_surface_flags) ||
		!silk_renderer_scene_add_geometry_mesh(
			&temporary,
			SILK_RENDERER_SCENE_MESH_SKIRT_WAISTBAND,
			SILK_RENDERER_SCENE_MATERIAL_SKIRT_WAISTBAND,
			SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV,
			&scene->skirt_rest_geometry.waistband_mesh,
			NULL,
			0u) ||
		!silk_renderer_scene_add_stocking_mesh(
			&temporary,
			SILK_RENDERER_SCENE_MESH_HOSIERY_LEFT,
			&scene->stockings[0]) ||
		!silk_renderer_scene_add_stocking_mesh(
			&temporary,
			SILK_RENDERER_SCENE_MESH_HOSIERY_RIGHT,
			&scene->stockings[1]) ||
		!silk_renderer_scene_validate_geometry(&temporary))
	{
		return 0;
	}

	*result = temporary;
	return 1;
}
