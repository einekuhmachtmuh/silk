#ifndef SILK_SKIRT_H
#define SILK_SKIRT_H
#include "silk_types.h"
int silk_skirt_init(SilkSceneData *scene, const float *hull_radii, const SilkVec3 *rest_positions);
void silk_skirt_destroy(SilkSceneData *scene);
void silk_skirt_update(SilkSceneData *scene,
					   float dt,
					   float wind_time,
					   float wind_strength,
					   int stocking_active,
					   int stocking_held,
					   SilkVec3 stocking_origin,
					   SilkVec3 stocking_target);
int silk_skirt_begin_drag(SilkSceneData *scene, const uint32_t triangle[3], const float barycentric[3]);
void silk_skirt_move_drag(SilkSceneData *scene, SilkVec3 delta);
void silk_skirt_release_drag(SilkSceneData *scene);
int silk_skirt_take_dirty(SilkSceneData *scene);
#endif
