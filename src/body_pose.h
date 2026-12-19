#ifndef SILK_BODY_POSE_H
#define SILK_BODY_POSE_H

#include "scene.h"
#include "stocking.h"

typedef struct SilkBodyPose
{
	void *state;
	int initialized;
} SilkBodyPose;

int silk_body_pose_initialize(
	SilkBodyPose *pose,
	const SilkSceneGeometry *scene);
int silk_body_pose_advance_reflex(
	SilkBodyPose *pose,
	double delta_seconds,
	int held,
	float tension,
	int active_side);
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

#endif
