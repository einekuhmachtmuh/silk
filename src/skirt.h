#ifndef SILK_SKIRT_H
#define SILK_SKIRT_H

#include <stdint.h>

#include "profile.h"

struct SilkCamera;
struct SilkRendererPick;

#define SILK_SKIRT_HULL_ROWS 144u
#define SILK_SKIRT_HULL_COLUMNS 128u
#define SILK_SKIRT_HULL_STRIDE (SILK_SKIRT_HULL_COLUMNS + 1u)
#define SILK_SKIRT_HULL_SAMPLE_COUNT \
	((SILK_SKIRT_HULL_ROWS + 1u) * SILK_SKIRT_HULL_STRIDE)
#define SILK_SKIRT_HULL_MIN_Y 2.39
#define SILK_SKIRT_HULL_MAX_Y 4.39
#define SILK_SKIRT_HULL_CENTER_Z (-0.048)
/* Native-only conservative clearance at the fitted waist / garment join. */
#define SILK_SKIRT_HULL_NATIVE_WAIST_MARGIN 0.006

typedef struct SilkSkirtCollisionHull
{
	float *radii;
	float *hanging;
	float *contact;
	float *base_row_max_radius;
	float *row_max_radius;
	size_t sample_count;
	double center_z;
	int initialized;
} SilkSkirtCollisionHull;

/*
 * Per-row maxima conservatively bound every angular support sample. The
 * current maxima include transient contact deposits; clearing contact restores
 * the immutable base maxima. They are CPU collision accelerators only: never
 * expose or repurpose them as material, yarn, stretch, coverage or shader data.
 *
 * Build the native collision hull from initial briefs and hosiery geometry.
 * The source dressHull support calculation is retained, with the native-only
 * fitted-waist margin documented by SILK_SKIRT_HULL_NATIVE_WAIST_MARGIN.
 * Stocking owners must be side=-1/+1 rest charts; briefs must be a shared
 * side=0 geometry owner. The destination must be zero-initialized.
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

#define SILK_SKIRT_EDGE_SHADOW_BIN_COUNT 192u
#define SILK_SKIRT_EDGE_SHADOW_PIXEL_COUNT (SILK_SKIRT_EDGE_SHADOW_BIN_COUNT * 4u)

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
#define SILK_SKIRT_SIMULATION_EDGE_COUNT \
	((SILK_SKIRT_SIMULATION_NODE_COUNT * 3u) + \
	 (SILK_SKIRT_SIMULATION_COLUMNS * SILK_SKIRT_SIMULATION_ROWS * 3u) + \
	 (SILK_SKIRT_SIMULATION_COLUMNS * (SILK_SKIRT_SIMULATION_ROWS - 1u)))
#define SILK_SKIRT_FIXED_STEP_SECONDS (1.0 / 90.0)
#define SILK_SKIRT_SEAM_THICKNESS 0.006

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

/*
 * Optional stocking input borrowed for one fixed step. A non-NULL pull keeps
 * the skirt awake during the stocking patch's settling period; force is only
 * applied while held is nonzero. This is not a skirt-drag or pinch interface.
 */
typedef struct SilkSkirtStockingPull
{
	int held;
	SilkVec3 origin;
	SilkVec3 target;
} SilkSkirtStockingPull;

/*
 * CPU reference drape owner. rest_geometry is borrowed and must outlive this
 * owner; the collision hull is borrowed per step so the caller can clear and
 * deposit same-substep stocking contacts before invoking the solver.
 * All other arrays are owned here. edge_constraint_factors are simulation-only
 * immutable PBD coefficients; they are not render/material properties. They
 * cache stiffness/(mobility[a]+mobility[b]) so PBD iterations do not repeat
 * endpoint mobility loads, addition and division. Do not shallow-copy an
 * initialized owner. The solver uses serial in-place PBD.
 */
/*
 * Short-lived kinematic input owner for direct outer-skirt manipulation.
 * Separate from the material model and hosiery-to-skirt force input.
 */
typedef struct SilkSkirtDragPin
{
	uint16_t node_index;
	float weight;
	SilkVec3 anchor_position;
} SilkSkirtDragPin;

typedef struct SilkSkirtDrag
{
	SilkSkirtDragPin *pins;
	size_t pin_count;
	SilkVec3 world_anchor;
	SilkVec3 plane_normal_world;
	SilkVec3 target_body_local;
	float raw_delta_length;
	float tension;
	int initialized;
	int held;
} SilkSkirtDrag;

typedef struct SilkSkirtSimulation
{
	const SilkSkirtRestGeometry *rest_geometry;
	SilkVec3 *positions;
	SilkVec3 *previous_positions;
	SilkVec3 *calm_positions;
	float *mobility;
	float *hem;
	float *clearance;
	float *air_response;
	float *air_speed;
	float *flow_delay;
	float *exposure;
	uint16_t *neighbors;
	uint16_t *edge_nodes;
	float *edge_rest_lengths;
	float *edge_stiffness;
	double *edge_constraint_factors;
	/* Reused partitioned face-normal accumulators for dynamic render flushes. */
	double *normal_scratch;
	size_t normal_scratch_vertex_capacity;
	/* Dynamic render derivatives owned separately from immutable rest geometry. */
	SilkGeometryMesh render_mesh;
	SilkGeometryMesh hem_facing_mesh;
	uint8_t *edge_shadow_rgba;
	size_t node_count;
	size_t edge_count;
	int64_t last_gust_cycle;
	double wind_x;
	double wind_z;
	double awake;
	int dirty;
	int initialized;
} SilkSkirtSimulation;

/*
 * Build the HTML-derived drape state and its 208-step gravity calm pose.
 * The input rest geometry and collision hull must remain valid throughout
 * initialization. Destination must be zero-initialized; failure preserves it.
 */
int silk_skirt_initialize(
	const SilkSkirtRestGeometry *rest_geometry,
	const SilkSkirtCollisionHull *hull,
	SilkSkirtSimulation *result);

/*
 * Execute exactly one 1/90-second CPU reference step. The caller owns the
 * frame ordering: clear hull contact, update stocking physics, deposit its
 * contacts, then call this function. Use wind_strength=1 for the fixed project
 * runtime default; zero is reserved for still-air reference/test steps.
 */
int silk_skirt_step_cpu_reference(
	SilkSkirtSimulation *simulation,
	const SilkSkirtCollisionHull *hull,
	const SilkSkirtStockingPull *stocking,
	double wind_time,
	float wind_strength);

/* Directly drag the outer skirt surface; waistband and inner hem remain blocked. */
int silk_skirt_begin_drag(
	const SilkSkirtSimulation *simulation,
	const struct SilkRendererPick *pick,
	SilkVec3 camera_forward_world,
	const SilkBodyTransform *body_transform,
	SilkSkirtDrag *result);
int silk_skirt_update_drag_target(
	const struct SilkCamera *camera,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels,
	const SilkBodyTransform *body_transform,
	SilkSkirtDrag *drag);
int silk_skirt_end_drag(
	SilkSkirtSimulation *simulation,
	SilkSkirtDrag *drag);
int silk_skirt_step_cpu_reference_with_drag(
	SilkSkirtSimulation *simulation,
	const SilkSkirtCollisionHull *hull,
	const SilkSkirtStockingPull *stocking,
	const SilkSkirtDrag *drag,
	double wind_time,
	float wind_strength);

/* Restore both current and previous positions to the precomputed calm pose. */
int silk_skirt_reset(SilkSkirtSimulation *simulation);

/* Flush one dirty simulation snapshot into the owned outer/hem meshes and edge profile. */
int silk_skirt_flush_render_mesh(
	SilkSkirtSimulation *simulation,
	const SilkSkirtCollisionHull *hull);

void silk_skirt_destroy_simulation(SilkSkirtSimulation *simulation);

#endif
