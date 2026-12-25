#ifndef SILK_VK_SCENE_GEOMETRY_PACK_H
#define SILK_VK_SCENE_GEOMETRY_PACK_H

#include <stdint.h>

#include "renderer_scene.h"
#include "scene_abi.h"

typedef struct SilkVkSceneMeshRange
{
	SilkRendererSceneMeshRole role;
	SilkRendererSceneMaterial material;
	SilkRendererSceneVertexLayout vertex_layout;
	uint32_t first_index;
	uint32_t index_count;
	int32_t vertex_offset;
	uint32_t vertex_count;
	SilkVec3 bounds_center;
	float bounds_radius;
	int side;
	uint32_t flags;
} SilkVkSceneMeshRange;

typedef struct SilkVkSceneGeometry
{
	SilkVkSceneVertex *vertices;
	uint32_t *indices;
	uint32_t vertex_count;
	uint32_t index_count;
	uint32_t mesh_count;
	SilkVkSceneMeshRange mesh_ranges[SILK_RENDERER_SCENE_MESH_COUNT];
} SilkVkSceneGeometry;

/*
 * Pack the validated non-owning CPU mesh inventory into owned ABI-v2
 * position/normal/UV/auxiliary vertices and concatenated mesh-local index ranges.
 * The destination must be zero-initialized and empty. Failure leaves it
 * unchanged; success transfers ownership of both allocated arrays to it.
 */
int silk_vk_scene_pack_geometry(
	const SilkRendererSceneGeometry *source,
	SilkVkSceneGeometry *result);

/* Validate packed counts, ranges, finite position/normal/UV/auxiliary data and local indices. */
int silk_vk_scene_validate_geometry(
	const SilkVkSceneGeometry *geometry);

/* Release both owned arrays and reset the object to its zero state. */
void silk_vk_scene_destroy_geometry(SilkVkSceneGeometry *geometry);

#endif
