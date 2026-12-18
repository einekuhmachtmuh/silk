#ifndef SILK_SCENE_H
#define SILK_SCENE_H

#include "geometry.h"
#include "skirt.h"

/*
 * Owns the currently implemented CPU scene-geometry dependency graph.
 * This is not a complete rendered scene: camera, picking, dynamic stocking
 * patches, renderer resources and dynamic skirt render flushing are separate
 * later stages. Do not shallow-copy an initialized owner.
 */
typedef struct SilkSceneGeometry
{
	SilkProfileSet profiles;
	SilkArchOffsetLookup arch_offsets;
	SilkTightsCourseMap tights_course_map;
	SilkTorsoGeometry torso;
	SilkGeometryMesh leg_skin[2]; /* index 0 is side=-1; index 1 is side=+1. */
	SilkStockingMesh stockings[2];
	SilkRiseStitchGraph rise_stitches;
	SilkGeometryMesh pelvic_saddle;
	SilkGeometryMesh briefs;
	SilkSkirtCollisionHull skirt_hull;
	SilkSkirtRestGeometry skirt_rest_geometry;
	SilkSkirtSimulation skirt_simulation;
	SilkLegColliders leg_colliders;
	int initialized;
} SilkSceneGeometry;

/*
 * Build the available CPU geometry owners in the source dependency order.
 * The destination must be zero-initialized or previously destroyed.
 * Failure leaves the destination unchanged.
 */
int silk_scene_build_geometry(SilkSceneGeometry *result);

/* Validate ownership, topology ranges, required arrays and finite source data. */
int silk_scene_validate_geometry(const SilkSceneGeometry *scene);

/* Release all owned CPU scene data in reverse dependency order. */
void silk_scene_destroy_geometry(SilkSceneGeometry *scene);

#endif
