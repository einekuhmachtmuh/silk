#ifndef SILK_RENDERER_PICK_H
#define SILK_RENDERER_PICK_H

#include <stddef.h>
#include <stdint.h>

#include "camera.h"
#include "scene.h"

typedef enum SilkRendererPickDisposition
{
	SILK_RENDERER_PICK_DISPOSITION_NONE = 0,
	SILK_RENDERER_PICK_DISPOSITION_BLOCKED,
	SILK_RENDERER_PICK_DISPOSITION_STOCKING
} SilkRendererPickDisposition;

typedef enum SilkRendererPickSurface
{
	SILK_RENDERER_PICK_SURFACE_NONE = 0,
	SILK_RENDERER_PICK_SURFACE_TORSO_YOKE,
	SILK_RENDERER_PICK_SURFACE_TORSO_ABDOMEN,
	SILK_RENDERER_PICK_SURFACE_LEG_SKIN_LEFT,
	SILK_RENDERER_PICK_SURFACE_LEG_SKIN_RIGHT,
	SILK_RENDERER_PICK_SURFACE_PELVIC_SADDLE,
	SILK_RENDERER_PICK_SURFACE_BRIEFS,
	SILK_RENDERER_PICK_SURFACE_STOCKING_LEFT,
	SILK_RENDERER_PICK_SURFACE_STOCKING_RIGHT,
	SILK_RENDERER_PICK_SURFACE_SKIRT,
	SILK_RENDERER_PICK_SURFACE_WAISTBAND,
	SILK_RENDERER_PICK_SURFACE_HEM_FACING
} SilkRendererPickSurface;

typedef struct SilkRendererPick
{
	SilkRendererPickDisposition disposition;
	SilkRendererPickSurface surface;
	size_t triangle_index;
	uint32_t vertex_indices[3];
	float barycentric[3];
	float uv[2];
	SilkVec3 position;
	SilkVec3 normal;
	float ray_distance;
} SilkRendererPick;

/*
 * Pick the nearest triangle from the currently rendered static rest meshes.
 * The orthographic ray uses the same camera basis and zoom span as the MVP.
 * A non-stocking hit is BLOCKED; either stocking chart is STOCKING; no hit
 * inside the camera near/far range is NONE. The output is transactional.
 *
 * Until dynamic stocking positions are wired to the renderer, this function
 * intentionally uses the same rest positions currently uploaded for drawing.
 */
int silk_renderer_pick_surface(
	const SilkSceneGeometry *scene,
	const SilkCamera *camera,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels,
	SilkRendererPick *result);

#endif
