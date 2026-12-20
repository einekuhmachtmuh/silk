#include "wool.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
	uint8_t *first = silk_wool_generate_rgba8();
	uint8_t *second = silk_wool_generate_rgba8();
	size_t pixel_index;
	size_t raised_pixels = 0u;
	size_t coloured_pixels = 0u;
	uint8_t minimum_height = 255u;
	uint8_t maximum_height = 0u;

	if (first == NULL || second == NULL)
	{
		fprintf(stderr, "wool texture allocation failed\n");
		free(second);
		free(first);
		return 1;
	}

	if (memcmp(first, second, (size_t)SILK_WOOL_TEXTURE_BYTE_COUNT) != 0)
	{
		fprintf(stderr, "wool texture generation is not deterministic\n");
		free(second);
		free(first);
		return 1;
	}

	for (pixel_index = 0u;
		pixel_index < (size_t)SILK_WOOL_TEXTURE_SIZE * SILK_WOOL_TEXTURE_SIZE;
		++pixel_index)
	{
		const size_t offset = pixel_index * 4u;
		const uint8_t height = first[offset + 1u];

		if (first[offset + 3u] != 255u)
		{
			fprintf(stderr, "wool texture alpha is not opaque at pixel %zu\n", pixel_index);
			free(second);
			free(first);
			return 1;
		}
		if (height < minimum_height)
			minimum_height = height;
		if (height > maximum_height)
			maximum_height = height;
		if (first[offset + 2u] != 0u)
			++raised_pixels;
		if (first[offset] != 0u || first[offset + 1u] != 0u)
			++coloured_pixels;
	}

	if (raised_pixels < 100u || coloured_pixels !=
		(size_t)SILK_WOOL_TEXTURE_SIZE * SILK_WOOL_TEXTURE_SIZE ||
		minimum_height < 70u || maximum_height > 120u)
	{
		fprintf(stderr,
			"wool texture channels are outside the expected ranges "
			"(raised=%zu, coloured=%zu, height=[%u,%u])\n",
			raised_pixels, coloured_pixels,
			(unsigned int)minimum_height, (unsigned int)maximum_height);
		free(second);
		free(first);
		return 1;
	}

	printf(
		"wool_test: deterministic 512x512 RGBA8 tile, %zu raised-fibre pixels, "
		"pile-height range [%u,%u]\n",
		raised_pixels, (unsigned int)minimum_height, (unsigned int)maximum_height);

	free(second);
	free(first);
	return 0;
}
