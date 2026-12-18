#ifndef SILK_SKIRT_H
#define SILK_SKIRT_H

#include "profile.h"

#define SILK_SKIRT_HULL_ROWS 144u
#define SILK_SKIRT_HULL_COLUMNS 128u
#define SILK_SKIRT_HULL_STRIDE (SILK_SKIRT_HULL_COLUMNS + 1u)
#define SILK_SKIRT_HULL_SAMPLE_COUNT \
	((SILK_SKIRT_HULL_ROWS + 1u) * SILK_SKIRT_HULL_STRIDE)
#define SILK_SKIRT_HULL_MIN_Y 2.39f
#define SILK_SKIRT_HULL_MAX_Y 4.39f
#define SILK_SKIRT_HULL_CENTER_Z (-0.048f)

typedef struct SilkSkirtCollisionHull
{
	float *radii;
	float *hanging;
	float *contact;
	size_t sample_count;
	float center_z;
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

#endif
