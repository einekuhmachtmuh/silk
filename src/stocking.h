#ifndef SILK_STOCKING_H
#define SILK_STOCKING_H

#include <stddef.h>
#include <stdint.h>

#include "profile.h"
#include "renderer_pick.h"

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

void silk_stocking_destroy_patch(SilkStockingPatch *patch);

#endif
