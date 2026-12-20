#ifndef SILK_WOOL_H
#define SILK_WOOL_H

#include <stdint.h>

#define SILK_WOOL_TEXTURE_SIZE 512u
#define SILK_WOOL_TEXTURE_CHANNEL_COUNT 4u
#define SILK_WOOL_TEXTURE_BYTE_COUNT \
	(SILK_WOOL_TEXTURE_SIZE * SILK_WOOL_TEXTURE_SIZE * SILK_WOOL_TEXTURE_CHANNEL_COUNT)

/*
 * Generate the fixed source brushed-wool RGBA8 tile.
 * The caller owns the returned allocation and releases it with free().
 */
uint8_t *silk_wool_generate_rgba8(void);

#endif
