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

/* Input-facing region derived from the nearest-hit disposition/surface pair. */
typedef enum SilkRendererPickRegion
{
	SILK_RENDERER_PICK_REGION_INVALID = 0,
	SILK_RENDERER_PICK_REGION_BACKGROUND,
	SILK_RENDERER_PICK_REGION_STOCKING,
	SILK_RENDERER_PICK_REGION_SKIRT,
	SILK_RENDERER_PICK_REGION_OTHER
} SilkRendererPickRegion;

/* Shared orthographic pointer ray; doubles preserve ray/plane precision. */
typedef struct SilkRendererRay
{
	double origin[3];
	double direction[3];
} SilkRendererRay;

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

/* Build the same orthographic pointer ray used by picking and drag input. */
int silk_renderer_build_pointer_ray(
	const SilkCamera *camera,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels,
	SilkRendererRay *ray);

/* Intersect a forward ray with a plane; failure leaves result unchanged. */
int silk_renderer_intersect_ray_plane(
	const SilkRendererRay *ray,
	SilkVec3 plane_point_world,
	SilkVec3 plane_normal_world,
	SilkVec3 *result_world);

/*
 * Pick the nearest triangle from the CPU meshes used by the current renderer
 * streams: live stocking charts, dynamic skirt/hem meshes when the simulation
 * owner is initialized, and immutable rest geometry for the remaining slots.
 * A non-stocking hit is BLOCKED; either stocking chart is STOCKING; no hit
 * inside the camera near/far range is NONE. The output is transactional.
 */
int silk_renderer_pick_surface(
	const SilkSceneGeometry *scene,
	const SilkCamera *camera,
	const SilkBodyTransform *body_transform,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels,
	SilkRendererPick *result);

/* Invalid or inconsistent disposition/surface pairs fail closed as INVALID. */
SilkRendererPickRegion silk_renderer_pick_classify_region(const SilkRendererPick *pick);

#endif
