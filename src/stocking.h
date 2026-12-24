#ifndef SILK_STOCKING_H
#define SILK_STOCKING_H

#include <stddef.h>
#include <stdint.h>

#include "camera.h"
#include "profile.h"
#include "renderer_pick.h"

#define SILK_STOCKING_RISE_THRESHOLD_Y 2.72

/*
 * Pointer-owned drag input state. It captures a fixed camera-facing plane and
 * computes a bounded body-local target; it does not deform the mesh or run physics.
 */
typedef struct SilkStockingDrag
{
	SilkVec3 world_anchor;
	SilkVec3 plane_normal_world;
	SilkVec3 raw_delta_world;
	SilkVec3 bounded_delta_world;
	SilkVec3 target_body_local;
	float raw_delta_length;
	float raw_tension;
	float tension;
	float depth_offset;
	SilkVec3 anchor_rest_position;
	float age_seconds;
	int solver_initialized;
	int initialized;
	int held;
} SilkStockingDrag;

int silk_stocking_begin_drag(
	const SilkRendererPick *pick,
	SilkVec3 camera_forward,
	SilkStockingDrag *result);
int silk_stocking_begin_drag_with_transform(
	const SilkRendererPick *pick,
	SilkVec3 camera_forward,
	const SilkBodyTransform *body_transform,
	SilkStockingDrag *result);

int silk_stocking_update_drag_target(
	const SilkCamera *camera,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels,
	const SilkBodyTransform *body_transform,
	SilkStockingDrag *drag);

typedef struct SilkStockingPatchNode
{
	uint32_t vertex_index;
	uint32_t row;
	size_t neighbor_offset;
	size_t neighbor_count;
	float weight;
	float load_weight;
	SilkVec3 rest_normal;
	SilkVec3 displacement;
	SilkVec3 velocity;
	SilkVec3 previous_position;
} SilkStockingPatchNode;

/*
 * One temporary ordinary leg-chart patch. Neighbor entries are local node
 * indices. Contact-face offsets and anchor_position_offset are xyz-component
 * offsets (three times the stocking vertex index), matching silk.html's
 * Float32Array indexing. The source mesh and profile must outlive the build
 * call; the patch owns only its arrays and does not borrow either object.
 */
typedef struct SilkStockingPatch
{
	SilkStockingPatchNode *nodes;
	uint32_t *neighbors;
	uint32_t *contact_face_position_offsets;
	size_t node_count;
	size_t neighbor_count;
	size_t contact_face_count;
	size_t anchor_position_offset;
	int side;
	int initialized;
} SilkStockingPatch;

/*
 * Build the source ordinary legPatch topology from a static rest-chart hit.
 * This accepts only a stocking hit with 0.02 <= local y <= 2.72 (ordinary leg segment).
 * Dynamic positions, rise patches, drag state and solver state are separate
 * subsequent stages. The destination must be zero-initialized or destroyed;
 * failure leaves it unchanged.
 */
int silk_stocking_build_leg_patch(
	const SilkProfileSet *profiles,
	const SilkStockingMesh *mesh,
	const SilkRendererPick *pick,
	SilkStockingPatch *result);

/*
 * Build from a picker hit captured on current/deformed mesh positions before
 * a released patch is parked. Triangle, barycentric and UV are still checked
 * against the rest chart; pick->position remains the captured contact.
 */
int silk_stocking_build_leg_patch_from_captured_hit(
	const SilkProfileSet *profiles,
	const SilkStockingMesh *mesh,
	const SilkRendererPick *pick,
	SilkStockingPatch *result);

void silk_stocking_destroy_patch(SilkStockingPatch *patch);


typedef struct SilkStockingRisePatchNode
{
	uint32_t stitch_id;
	uint32_t vertex_index;
	uint32_t chart_index;
	uint32_t row;
	size_t neighbor_offset;
	size_t neighbor_count;
	size_t copy_offset;
	size_t copy_count;
	float weight;
	float load_weight;
	SilkVec3 rest_normal;
	SilkVec3 displacement;
	SilkVec3 velocity;
	SilkVec3 previous_position;
} SilkStockingRisePatchNode;

/*
 * A temporary patch over the canonical cross-chart rise graph. Copies address
 * scene.stockings[chart_index], where 0 is side=-1 and 1 is side=+1.
 * The patch owns its nodes, local-neighbor indices and chart-copy descriptors.
 */
typedef struct SilkStockingRisePatch
{
	SilkStockingRisePatchNode *nodes;
	uint32_t *neighbors;
	SilkRiseStitchCopy *copies;
	size_t node_count;
	size_t neighbor_count;
	size_t copy_count;
	/* xyz-component offset; anchor_chart_index selects the owning chart. */
	size_t anchor_position_offset;
	uint32_t anchor_chart_index;
	uint32_t mesh_mask; /* bit 0: side=-1; bit 1: side=+1. */
	int initialized;
} SilkStockingRisePatch;


/*
 * Build the source risePatch BFS from a static rest-chart stocking hit.
 * The graph and both chart meshes must outlive the patch. The destination
 * must be zero-initialized or destroyed; failure leaves it unchanged.
 */
int silk_stocking_build_rise_patch(
	const SilkRiseStitchGraph *graph,
	const SilkStockingMesh meshes[2],
	const SilkRendererPick *pick,
	SilkStockingRisePatch *result);

/*
 * Captured-hit variant: validates the picked triangle/UV against rest geometry
 * while retaining the pre-park deformed contact for the rise-patch BFS.
 */
int silk_stocking_build_rise_patch_from_captured_hit(
	const SilkRiseStitchGraph *graph,
	const SilkStockingMesh meshes[2],
	const SilkRendererPick *pick,
	SilkStockingRisePatch *result);

void silk_stocking_destroy_rise_patch(SilkStockingRisePatch *patch);

/*
 * Immediately park a released ordinary/rise patch before replacing it with a
 * new pointer grab. Rest positions, normals, stretch and bounds are restored.
 * The call is valid only for one initialized, released patch and leaves all
 * owners unchanged on validation failure.
 */
int silk_stocking_park_released_patch(
	SilkStockingPatch *leg_patch,
	SilkStockingRisePatch *rise_patch,
	SilkStockingDrag *drag,
	SilkStockingMesh meshes[2]);

/*
 * Advance one fixed-step CPU reference update for exactly one active ordinary
 * or rise patch. It updates displacement, velocity and current positions, then
 * applies source-ordered own/peer radial projection and ordinary five-sample
 * face correction. Corrected patch nodes above y=2.54 are deposited into the
 * caller-owned skirt contact field before release parking. The caller clears
 * that field once before the stocking step; this function never clears it.
 * The contact hull is borrowed and must remain alive for this call. After all
 * fixed substeps, refresh strain, current normals and bounds with
 * silk_stocking_update_derived_data; display-frame integration remains pending.
 * dt must equal 1/90 second.
 */
struct SilkSkirtCollisionHull;
int silk_stocking_step_cpu_reference(
	SilkStockingPatch *leg_patch,
	SilkStockingRisePatch *rise_patch,
	SilkStockingDrag *drag,
	SilkStockingMesh meshes[2],
	const SilkLegColliders *colliders,
	struct SilkSkirtCollisionHull *contact_hull,
	float delta_seconds);

/* Release the pointer target while retaining patch state for CPU settling. */

/*
 * Recompute active-patch stretch, current chart normals/seams, joined rise
 * normals and current bounds after all fixed substeps. All mesh outputs are
 * staged and committed together; no active patch is a successful no-op.
 */
int silk_stocking_update_derived_data(
	const SilkStockingPatch *leg_patch,
	const SilkStockingRisePatch *rise_patch,
	const SilkStockingDrag *drag,
	SilkStockingMesh meshes[2],
	const SilkRiseStitchGraph *rise_graph);

int silk_stocking_end_drag(SilkStockingDrag *drag);

#endif
