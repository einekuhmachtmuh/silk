#ifndef SILK_SCENE_INTERNAL_H
#define SILK_SCENE_INTERNAL_H
#include "silk_types.h"
void silk_prepare_arch_offsets(void);
void silk_build_body(void *argument);
void silk_build_stockings(void *argument);
void silk_build_skirt(void *argument);
void silk_build_stock_attributes(SilkSceneData *scene);
#endif
