#include "scene_geometry_pack.h"

#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

static int silk_vk_scene_is_finite_vec3(SilkVec3 value)
{
	return isfinite((double)value.x) != 0 &&
		isfinite((double)value.y) != 0 &&
		isfinite((double)value.z) != 0;
}

static int silk_vk_scene_geometry_is_empty(
	const SilkVkSceneGeometry *geometry)
{
	return geometry != NULL &&
		geometry->vertices == NULL &&
		geometry->indices == NULL &&
		geometry->vertex_count == 0u &&
		geometry->index_count == 0u &&
		geometry->mesh_count == 0u;
}

int silk_vk_scene_validate_geometry(
	const SilkVkSceneGeometry *geometry)
{
	size_t vertex_cursor = 0u;
	size_t index_cursor = 0u;
	size_t mesh_index;

	if (geometry == NULL ||
		geometry->vertices == NULL ||
		geometry->indices == NULL ||
		geometry->vertex_count == 0u ||
		geometry->vertex_count > (uint32_t)INT32_MAX ||
		geometry->index_count == 0u ||
		geometry->mesh_count != SILK_RENDERER_SCENE_MESH_COUNT)
	{
		return 0;
	}

	for (mesh_index = 0u;
		mesh_index < SILK_RENDERER_SCENE_MESH_COUNT;
		++mesh_index)
	{
		const SilkVkSceneMeshRange *range = &geometry->mesh_ranges[mesh_index];
		size_t vertex_index;
		size_t index_index;

		if (range->role != (SilkRendererSceneMeshRole)mesh_index ||
			(int)range->material < (int)SILK_RENDERER_SCENE_MATERIAL_SKIN ||
			(int)range->material > (int)SILK_RENDERER_SCENE_MATERIAL_HOSIERY ||
			(int)range->vertex_layout < (int)SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV ||
			(int)range->vertex_layout > (int)SILK_RENDERER_SCENE_VERTEX_LAYOUT_HOSIERY ||
			range->first_index != (uint32_t)index_cursor ||
			range->vertex_offset != (int32_t)vertex_cursor ||
			range->vertex_count < 3u ||
			range->index_count < 3u ||
			range->index_count % 3u != 0u ||
			(size_t)range->vertex_count > (size_t)geometry->vertex_count - vertex_cursor ||
			(size_t)range->index_count > (size_t)geometry->index_count - index_cursor ||
			!silk_vk_scene_is_finite_vec3(range->bounds_center) ||
			!isfinite((double)range->bounds_radius) ||
			range->bounds_radius < 0.0f ||
			(range->side != -1 && range->side != 0 && range->side != 1))
		{
			return 0;
		}

		for (vertex_index = 0u;
			vertex_index < (size_t)range->vertex_count;
			++vertex_index)
		{
			const SilkVkSceneVertex *vertex =
				&geometry->vertices[vertex_cursor + vertex_index];
			size_t component;

			for (component = 0u; component < 3u; ++component)
			{
				if (!isfinite((double)vertex->position[component]) ||
					!isfinite((double)vertex->normal[component]))
				{
					return 0;
				}
			}
			for (component = 0u; component < 2u; ++component)
			{
				if (!isfinite((double)vertex->uv[component]))
					return 0;
			}
			for (component = 0u; component < 4u; ++component)
			{
				if (!isfinite((double)vertex->auxiliary[component]))
					return 0;
			}
		}

		for (index_index = 0u;
			index_index < (size_t)range->index_count;
			++index_index)
		{
			if (geometry->indices[index_cursor + index_index] >= range->vertex_count)
			{
				return 0;
			}
		}

		vertex_cursor += (size_t)range->vertex_count;
		index_cursor += (size_t)range->index_count;
	}

	return vertex_cursor == (size_t)geometry->vertex_count &&
		index_cursor == (size_t)geometry->index_count;
}

int silk_vk_scene_pack_geometry(
	const SilkRendererSceneGeometry *source,
	SilkVkSceneGeometry *result)
{
	SilkVkSceneGeometry pending = {0};
	size_t total_vertex_count = 0u;
	size_t total_index_count = 0u;
	size_t mesh_index;

	if (source == NULL ||
		result == NULL ||
		!silk_vk_scene_geometry_is_empty(result) ||
		!silk_renderer_scene_validate_geometry(source))
	{
		return 0;
	}

	for (mesh_index = 0u;
		mesh_index < SILK_RENDERER_SCENE_MESH_COUNT;
		++mesh_index)
	{
		const SilkRendererSceneMesh *mesh = &source->meshes[mesh_index];

		if (total_vertex_count > (size_t)INT32_MAX ||
			mesh->vertex_count > (size_t)INT32_MAX - total_vertex_count ||
			total_index_count > (size_t)UINT32_MAX ||
			mesh->index_count > (size_t)UINT32_MAX - total_index_count)
		{
			return 0;
		}

		total_vertex_count += mesh->vertex_count;
		total_index_count += mesh->index_count;
	}

	if (total_vertex_count == 0u ||
		total_index_count == 0u ||
		total_vertex_count > SIZE_MAX / sizeof(*pending.vertices) ||
		total_index_count > SIZE_MAX / sizeof(*pending.indices))
	{
		return 0;
	}

	pending.vertices = (SilkVkSceneVertex *)malloc(
		total_vertex_count * sizeof(*pending.vertices));
	pending.indices = (uint32_t *)malloc(
		total_index_count * sizeof(*pending.indices));
	if (pending.vertices == NULL || pending.indices == NULL)
	{
		goto failure;
	}

	total_vertex_count = 0u;
	total_index_count = 0u;
	for (mesh_index = 0u;
		mesh_index < SILK_RENDERER_SCENE_MESH_COUNT;
		++mesh_index)
	{
		const SilkRendererSceneMesh *source_mesh = &source->meshes[mesh_index];
		SilkVkSceneMeshRange *range = &pending.mesh_ranges[mesh_index];
		size_t vertex_index;
		size_t index_index;

		range->role = source_mesh->role;
		range->material = source_mesh->material;
		range->vertex_layout = source_mesh->vertex_layout;
		range->first_index = (uint32_t)total_index_count;
		range->index_count = (uint32_t)source_mesh->index_count;
		range->vertex_offset = (int32_t)total_vertex_count;
		range->vertex_count = (uint32_t)source_mesh->vertex_count;
		range->bounds_center = source_mesh->bounds_center;
		range->bounds_radius = source_mesh->bounds_radius;
		range->side = source_mesh->side;
		range->flags = source_mesh->flags;

		for (vertex_index = 0u;
			vertex_index < source_mesh->vertex_count;
			++vertex_index)
		{
			const SilkVec3 position = source_mesh->positions[vertex_index];
			const SilkVec3 normal = source_mesh->normals[vertex_index];
			const float uv_u = source_mesh->uvs[vertex_index * 2u];
			const float uv_v = source_mesh->uvs[vertex_index * 2u + 1u];
			SilkVkSceneVertex *destination_vertex =
				&pending.vertices[total_vertex_count + vertex_index];

			if (!silk_vk_scene_is_finite_vec3(position) ||
				!silk_vk_scene_is_finite_vec3(normal) ||
				!isfinite((double)uv_u) || !isfinite((double)uv_v))
			{
				goto failure;
			}

			destination_vertex->position[0] = position.x;
			destination_vertex->position[1] = position.y;
			destination_vertex->position[2] = position.z;
			destination_vertex->normal[0] = normal.x;
			destination_vertex->normal[1] = normal.y;
			destination_vertex->normal[2] = normal.z;
			destination_vertex->uv[0] = uv_u;
			destination_vertex->uv[1] = uv_v;
			memset(destination_vertex->auxiliary, 0, sizeof(destination_vertex->auxiliary));

			if (source_mesh->vertex_layout == SILK_RENDERER_SCENE_VERTEX_LAYOUT_ABDOMEN_HEIGHT)
			{
				const float height = source_mesh->height_above_band[vertex_index];
				if (!isfinite((double)height))
					goto failure;
				destination_vertex->auxiliary[0] = height;
			}
			else if (source_mesh->vertex_layout == SILK_RENDERER_SCENE_VERTEX_LAYOUT_HOSIERY)
			{
				const SilkVec3 rest_wale = source_mesh->rest_wale[vertex_index];
				const float stretch = source_mesh->stretch[vertex_index];
				if (!silk_vk_scene_is_finite_vec3(rest_wale) || !isfinite((double)stretch))
					goto failure;
				destination_vertex->auxiliary[0] = rest_wale.x;
				destination_vertex->auxiliary[1] = rest_wale.y;
				destination_vertex->auxiliary[2] = rest_wale.z;
				destination_vertex->auxiliary[3] = stretch;
			}
		}

		for (index_index = 0u;
			index_index < source_mesh->index_count;
			++index_index)
		{
			const uint32_t vertex_index = source_mesh->indices[index_index];

			if ((size_t)vertex_index >= source_mesh->vertex_count)
			{
				goto failure;
			}

			pending.indices[total_index_count + index_index] = vertex_index;
		}

		total_vertex_count += source_mesh->vertex_count;
		total_index_count += source_mesh->index_count;
	}

	pending.vertex_count = (uint32_t)total_vertex_count;
	pending.index_count = (uint32_t)total_index_count;
	pending.mesh_count = SILK_RENDERER_SCENE_MESH_COUNT;

	if (!silk_vk_scene_validate_geometry(&pending))
	{
		goto failure;
	}

	*result = pending;
	return 1;

failure:
	free(pending.vertices);
	free(pending.indices);
	return 0;
}

void silk_vk_scene_destroy_geometry(SilkVkSceneGeometry *geometry)
{
	if (geometry == NULL)
	{
		return;
	}

	free(geometry->vertices);
	free(geometry->indices);
	memset(geometry, 0, sizeof(*geometry));
}
