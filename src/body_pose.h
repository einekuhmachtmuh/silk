#ifndef SILK_BODY_POSE_H
#define SILK_BODY_POSE_H

#include "scene.h"
#include "stocking.h"
#include "silk_types.h"

typedef struct SilkBodyPose
{
	void *state;
	int initialized;
} SilkBodyPose;

/*
 * Fixed-step body-local swing state. Offsets and velocities use model-space
 * units and model-space units per second; tension follows source release decay.
 */
typedef struct SilkBodySwing
{
	double offset_x;
	double offset_y;
	double velocity_x;
	double velocity_y;
	double tension;
} SilkBodySwing;

int silk_body_pose_initialize(
	SilkBodyPose *pose,
	const SilkSceneGeometry *scene);
int silk_body_pose_advance_reflex(
	SilkBodyPose *pose,
	double delta_seconds,
	int held,
	float tension,
	int active_side);

/* Read the current source reflex balance without exposing the private pose state. */
int silk_body_pose_get_reflex_balance(const SilkBodyPose *pose, double *balance);
/*
 * Apply the current reflex amounts as one bilateral geometry transaction.
 * Live patch displacement is retained and its cached rest frame is rebased.
 */
int silk_body_pose_apply(
	SilkBodyPose *pose,
	SilkSceneGeometry *scene,
	SilkStockingPatch *leg_patch,
	SilkStockingRisePatch *rise_patch,
	int *geometry_changed);
void silk_body_pose_destroy(SilkBodyPose *pose);

/*
 * Evaluate the source animate() body-group transform for the default
 * non-reduced-motion path. Output is unchanged on invalid input.
 */
int silk_body_pose_evaluate_body_transform(
	double swing_offset_x,
	double reflex_balance,
	double elapsed_animation_seconds,
	SilkBodyTransform *transform);

/*
 * Advance the source pull-swing oscillator once per fixed physics substep.
 * Only a held stocking drag supplies forcing; released or absent patches
 * supply zero forcing while the oscillator and tension decay continue.
 */
int silk_body_swing_step(
	SilkBodySwing *swing,
	double delta_seconds,
	int held,
	SilkVec3 target_body_local,
	float held_tension);

#endif
