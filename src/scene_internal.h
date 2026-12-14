#ifndef SILK_SCENE_INTERNAL_H
#define SILK_SCENE_INTERNAL_H
#include "silk_types.h"
void silk_geometry_prepare_arch_offsets(void);
void silk_geometry_build_body(void *argument);
void silk_geometry_build_stockings(void *argument);
void silk_geometry_build_skirt(void *argument);
void silk_geometry_build_stock_attributes(SilkSceneData *scene);
#endif
