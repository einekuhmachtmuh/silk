#ifndef SILK_RESOURCES_H
#define SILK_RESOURCES_H

#include <stddef.h>

typedef struct SilkRenderer SilkRenderer;

/*
 * Load the three independent source skin maps from the executable-adjacent
 * textures directory. The renderer owns the returned D3D resources.
 */
int silk_resources_load_skin_textures(
	SilkRenderer *renderer,
	char *error,
	size_t error_capacity);

/* Release every skin texture and SRV owned by the renderer. */
void silk_resources_release_skin_textures(SilkRenderer *renderer);

#endif
