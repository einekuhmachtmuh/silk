#ifndef SILK_SKIRT_H
#define SILK_SKIRT_H

#include "profile.h"

#define SILK_SKIRT_HULL_ROWS 144u
#define SILK_SKIRT_HULL_COLUMNS 128u
#define SILK_SKIRT_HULL_STRIDE (SILK_SKIRT_HULL_COLUMNS + 1u)
#define SILK_SKIRT_HULL_SAMPLE_COUNT \
	((SILK_SKIRT_HULL_ROWS + 1u) * SILK_SKIRT_HULL_STRIDE)
#define SILK_SKIRT_HULL_MIN_Y 2.39
#define SILK_SKIRT_HULL_MAX_Y 4.39
#define SILK_SKIRT_HULL_CENTER_Z (-0.048)

typedef struct SilkSkirtCollisionHull
{
	float *radii;
	float *hanging;
	float *contact;
	size_t sample_count;
	double center_z;
	int initialized;
} SilkSkirtCollisionHull;

/*
 * Build the source dressHull from the initial briefs and hosiery geometry.
 * The two stocking owners must be side=-1/+1 rest charts; briefs must be a
 * shared side=0 geometry owner. The destination must be zero-initialized.
 * Failure leaves the destination unchanged.
 */
int silk_skirt_build_collision_hull(
	const SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	const SilkGeometryMesh *briefs,
	const SilkStockingMesh *left_stocking,
	const SilkStockingMesh *right_stocking,
	SilkSkirtCollisionHull *result);

/*
 * Sample the collision support (pattern_support=0) or the source hanging
 * support used by fittedPleat (pattern_support!=0). Y is clamped to the
 * source hull interval. The output is written only on success.
 */
int silk_skirt_sample_collision_hull(
	const SilkSkirtCollisionHull *hull,
	float x,
	float y,
	float z,
	int pattern_support,
	float *radius);

/* Deposit one source contact sample; out-of-range heights are a successful no-op. */
int silk_skirt_deposit_collision_contact(
	SilkSkirtCollisionHull *hull,
	float x,
	float y,
	float z);

/* Clear only the transient contact field; base and hanging support are retained. */
int silk_skirt_clear_collision_contact(SilkSkirtCollisionHull *hull);

void silk_skirt_destroy_collision_hull(SilkSkirtCollisionHull *hull);

#define SILK_SKIRT_RENDER_COLUMNS 576u
#define SILK_SKIRT_RENDER_ROWS 36u
#define SILK_SKIRT_RENDER_STRIDE (SILK_SKIRT_RENDER_COLUMNS + 1u)
#define SILK_SKIRT_RENDER_VERTEX_COUNT \
	((SILK_SKIRT_RENDER_ROWS + 1u) * SILK_SKIRT_RENDER_STRIDE)
#define SILK_SKIRT_RENDER_INDEX_COUNT \
	(SILK_SKIRT_RENDER_COLUMNS * SILK_SKIRT_RENDER_ROWS * 6u)
#define SILK_SKIRT_SIMULATION_PHASE_COUNT 9u
#define SILK_SKIRT_SIMULATION_COLUMNS 162u
#define SILK_SKIRT_SIMULATION_ROWS 18u
#define SILK_SKIRT_SIMULATION_NODE_COUNT \
	(SILK_SKIRT_SIMULATION_COLUMNS * (SILK_SKIRT_SIMULATION_ROWS + 1u))
#define SILK_SKIRT_RENDER_MAP_CORNER_COUNT 4u
#define SILK_SKIRT_WAISTBAND_ROWS 16u
#define SILK_SKIRT_WAISTBAND_VERTEX_COUNT \
	((SILK_SKIRT_WAISTBAND_ROWS + 1u) * SILK_SKIRT_RENDER_STRIDE)
#define SILK_SKIRT_WAISTBAND_INDEX_COUNT \
	(SILK_SKIRT_RENDER_COLUMNS * SILK_SKIRT_WAISTBAND_ROWS * 6u)
#define SILK_SKIRT_HEM_TURN_INITIAL_COUNT 10u
#define SILK_SKIRT_HEM_FIRST_GRID_ROW 3u
#define SILK_SKIRT_HEM_GRID_TURN_COUNT \
	(SILK_SKIRT_RENDER_ROWS - SILK_SKIRT_HEM_FIRST_GRID_ROW + 1u)
#define SILK_SKIRT_HEM_TURN_COUNT \
	(SILK_SKIRT_HEM_TURN_INITIAL_COUNT + SILK_SKIRT_HEM_GRID_TURN_COUNT + 1u)
#define SILK_SKIRT_HEM_ROWS (SILK_SKIRT_HEM_TURN_COUNT - 1u)
#define SILK_SKIRT_HEM_VERTEX_COUNT \
	((SILK_SKIRT_HEM_ROWS + 1u) * SILK_SKIRT_RENDER_STRIDE)
#define SILK_SKIRT_HEM_INDEX_COUNT \
	(SILK_SKIRT_RENDER_COLUMNS * SILK_SKIRT_HEM_ROWS * 6u)

/*
 * Immutable fitted skirt rest geometry. render_mesh is the HTML-sized
 * 576x36 outer surface; waistband_mesh and hem_facing_mesh are attached
 * rest-pose surfaces derived from it. simulation_rest_positions and the
 * four-corner mapping reproduce the sparse 162x18 simulation lattice.
 * This owner contains no dynamic pos/prev state, constraints, wind or solver
 * state. The destination must be zero-initialized or previously destroyed.
 */
typedef struct SilkSkirtRestGeometry
{
	SilkGeometryMesh render_mesh;
	SilkGeometryMesh waistband_mesh;
	SilkGeometryMesh hem_facing_mesh;
	SilkVec3 *simulation_rest_positions;
	uint16_t *render_node_ids;
	float *render_node_weights;
	float *render_clearance;
	size_t simulation_node_count;
	size_t render_vertex_count;
	int initialized;
} SilkSkirtRestGeometry;

int silk_skirt_sample_fitted_pleat(
	const SilkProfileSet *profiles,
	const SilkSkirtCollisionHull *hull,
	float u,
	float v,
	SilkVec3 *result);

int silk_skirt_build_rest_geometry(
	const SilkProfileSet *profiles,
	const SilkSkirtCollisionHull *hull,
	SilkSkirtRestGeometry *result);

void silk_skirt_destroy_rest_geometry(SilkSkirtRestGeometry *geometry);

#endif
