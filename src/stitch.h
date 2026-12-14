#ifndef SILK_STITCH_H
#define SILK_STITCH_H
#include "silk_types.h"
int silk_stitch_build(SilkSceneData *scene);
int silk_stitch_begin_patch(SilkSceneData *scene, uint32_t particle_index, SilkVec3 contact);
void silk_stitch_end_patch(SilkSceneData *scene);
void silk_stitch_destroy(SilkSceneData *scene);
#endif
