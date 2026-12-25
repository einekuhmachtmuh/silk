#ifndef SILK_RENDERER_SCENE_H
#define SILK_RENDERER_SCENE_H

#include <stddef.h>
#include <stdint.h>

#include "camera.h"
#include "scene.h"

#define SILK_RENDERER_SCENE_MESH_COUNT 11u

typedef enum SilkRendererSceneMeshRole
{
	SILK_RENDERER_SCENE_MESH_TORSO_YOKE = 0,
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
} SilkRendererSceneMeshRole;

typedef enum SilkRendererSceneMaterial
{
	SILK_RENDERER_SCENE_MATERIAL_SKIN = 0,
	SILK_RENDERER_SCENE_MATERIAL_BRIEFS,
	SILK_RENDERER_SCENE_MATERIAL_SKIRT_OUTER,
	SILK_RENDERER_SCENE_MATERIAL_SKIRT_HEM_FACING,
	SILK_RENDERER_SCENE_MATERIAL_SKIRT_WAISTBAND,
	SILK_RENDERER_SCENE_MATERIAL_HOSIERY
} SilkRendererSceneMaterial;

typedef enum SilkRendererSceneVertexLayout
{
	SILK_RENDERER_SCENE_VERTEX_LAYOUT_POSITION_NORMAL_UV = 0,
	SILK_RENDERER_SCENE_VERTEX_LAYOUT_ABDOMEN_HEIGHT,
	SILK_RENDERER_SCENE_VERTEX_LAYOUT_HOSIERY
} SilkRendererSceneVertexLayout;

#define SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_POSITIONS 0x00000001u
#define SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_NORMALS 0x00000002u
#define SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_AUXILIARY 0x00000004u
#define SILK_RENDERER_SCENE_MESH_FLAG_DYNAMIC_BOUNDS 0x00000008u
#define SILK_RENDERER_SCENE_MESH_FLAG_TRANSPARENT 0x00000010u
#define SILK_RENDERER_SCENE_MESH_FLAG_DOUBLE_SIDED 0x00000020u
#define SILK_RENDERER_SCENE_MESH_FLAG_DEPTH_WRITE_DISABLED 0x00000040u

/*
 * Non-owning view of one CPU scene mesh. Rebuild the inventory after any
 * operation that may replace a mesh allocation; never free these pointers.
 */
typedef struct SilkRendererSceneMesh
{
	SilkRendererSceneMeshRole role;
	SilkRendererSceneMaterial material;
	SilkRendererSceneVertexLayout vertex_layout;
	const SilkVec3 *positions;
	const SilkVec3 *normals;
	const float *uvs;
	const float *height_above_band;
	size_t height_above_band_count;
	const SilkVec3 *rest_positions;
	const SilkVec3 *rest_normals;
	const SilkVec3 *rest_wale;
	const float *stretch;
	const uint32_t *indices;
	size_t vertex_count;
	size_t index_count;
	SilkVec3 bounds_center;
	float bounds_radius;
	int side;
	uint32_t flags;
} SilkRendererSceneMesh;

/*
 * Fixed-capacity, non-owning inventory of the currently available renderable
 * CPU meshes. This describes geometry streams only; it does not issue draws,
 * upload data, own Vulkan resources, or define material/shader equivalence.
 */
typedef struct SilkRendererSceneGeometry
{
	SilkRendererSceneMesh meshes[SILK_RENDERER_SCENE_MESH_COUNT];
	size_t mesh_count;
} SilkRendererSceneGeometry;

/*
 * Build a fresh inventory from the authoritative CPU scene. The output is
 * committed only after all 11 mesh views pass structural validation.
 */
int silk_renderer_scene_build_geometry(
	const SilkSceneGeometry *scene,
	SilkRendererSceneGeometry *result);

/* Return legacy HOSIERY roles in camera-relative far-to-near order. */
int silk_renderer_scene_hosiery_order(
	const SilkCamera *camera,
	SilkRendererSceneMeshRole *far_role,
	SilkRendererSceneMeshRole *near_role);

/* Validate view roles, stream layouts, counts, bounds, flags and side mapping. */
int silk_renderer_scene_validate_geometry(
	const SilkRendererSceneGeometry *geometry);

#endif
