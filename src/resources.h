#ifndef SILK_RESOURCES_H
#define SILK_RESOURCES_H
#include "renderer.h"
int silk_resources_load_skin_textures(SilkRenderer *renderer, char *error, size_t error_capacity);
void silk_resources_release_skin_textures(SilkRenderer *renderer);
#endif
