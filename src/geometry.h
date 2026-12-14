#ifndef SILK_GEOMETRY_H
#define SILK_GEOMETRY_H
#include "silk_types.h"
int silk_scene_build(SilkSceneData *scene);
void silk_scene_destroy(SilkSceneData *scene);
float silk_geometry_calculate_waist_radius(float y, float nx, float nz);
int silk_geometry_build_briefs(SilkSceneData *scene);
int silk_geometry_build_leg_colliders(SilkSceneData *scene);
#endif
