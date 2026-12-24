#ifndef SILK_CORE_APP_H
#define SILK_CORE_APP_H

#include <stddef.h>

#include "body_pose.h"
#include "renderer_pick.h"
#include "stocking.h"

#define SILK_CORE_FIXED_STEP_SECONDS (1.0 / 90.0)
#define SILK_CORE_MAX_FRAME_DELTA_SECONDS 0.055

/*
 * Portable authoritative state for one SILK application instance.
 *
 * The caller must zero-initialize this object before the first initialize
 * call. It owns CPU scene geometry, camera state, drag patches and solver
 * state. Android handles, jobs pools, Vulkan objects and window resources
 * stay outside. Do not shallow-copy an initialized instance.
 */
typedef enum SilkCoreInputOwner
{
	SILK_CORE_INPUT_OWNER_NONE = 0,
	SILK_CORE_INPUT_OWNER_INVALID,
	SILK_CORE_INPUT_OWNER_CAMERA,
	SILK_CORE_INPUT_OWNER_STOCKING_DRAG,
	SILK_CORE_INPUT_OWNER_SKIRT_DRAG,
	SILK_CORE_INPUT_OWNER_BLOCKED
} SilkCoreInputOwner;

typedef struct SilkCoreApp
{
	SilkSceneGeometry scene;
	SilkCamera camera;
	SilkBodyTransform body_transform;
	SilkBodyPose body_pose;
	SilkBodySwing body_swing;
	double animation_time_seconds;
	SilkStockingPatch stocking_leg_patch;
	SilkStockingRisePatch stocking_rise_patch;
	SilkStockingDrag stocking_drag;
	SilkSkirtDrag skirt_drag;
	SilkVec3 stocking_drag_origin_body_local;
	double simulation_time_seconds;
	double fixed_step_accumulator_seconds;
	size_t last_frame_substep_count;
	SilkCoreInputOwner active_drag_owner;
	int initialized;
} SilkCoreApp;

/* Build the initial CPU scene transactionally; the destination must be empty. */
int silk_core_app_initialize(SilkCoreApp *app);

/* Validate the authoritative scene, transforms, fixed-step clock and drag ownership. */
int silk_core_app_validate(const SilkCoreApp *app);

/* CPU nearest-surface picking; output is unchanged when the operation fails. */
int silk_core_app_pick(
	const SilkCoreApp *app,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels,
	SilkRendererPick *result);

/* Classify a successful nearest-hit result into its single input owner. */
SilkCoreInputOwner silk_core_app_classify_pick_owner(const SilkRendererPick *pick);

/*
 * Start one captured stocking ordinary/rise patch or outer-skirt pin drag.
 * The owner must match the captured pick; failed starts do not claim ownership.
 */
int silk_core_app_begin_drag(
	SilkCoreApp *app,
	SilkCoreInputOwner owner,
	const SilkRendererPick *pick);

/* Update the current drag target on its captured camera-facing plane. */
int silk_core_app_update_drag_target(
	SilkCoreApp *app,
	SilkCoreInputOwner owner,
	float pointer_x_pixels,
	float pointer_y_pixels,
	float viewport_width_pixels,
	float viewport_height_pixels);

/* Release the active drag; stocking patches remain alive for solver settling. */
int silk_core_app_end_drag(SilkCoreApp *app);

/*
 * Advance CPU simulation using a clamped display delta and exact 1/90 s steps.
 * Derived normals/bounds and skirt render-mesh flushing are a separate
 * once-per-display-frame call after all substeps.
 */
int silk_core_app_advance_frame(SilkCoreApp *app, double display_delta_seconds);
int silk_core_app_update_derived_data(SilkCoreApp *app);

/* Discard elapsed time across pause/window loss; simulation state is retained. */
void silk_core_app_reset_frame_clock(SilkCoreApp *app);

/* Destroy all owned CPU geometry/drag allocations and return the object to zero. */
void silk_core_app_destroy(SilkCoreApp *app);

#endif
