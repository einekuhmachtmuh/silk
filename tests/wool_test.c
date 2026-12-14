#include "silk.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SILK_TEST_WOOL_SIZE 512u
#define SILK_TEST_WOOL_CHANNELS 4u
#define SILK_TEST_WOOL_BYTES (SILK_TEST_WOOL_SIZE * SILK_TEST_WOOL_SIZE * SILK_TEST_WOOL_CHANNELS)

int main(void)
{
	uint8_t *first = silk_wool_generate();
	uint8_t *second = silk_wool_generate();
	size_t i;
	size_t proud_pixels = 0u;

	if (first == NULL || second == NULL)
	{
		free(first);
		free(second);
		fprintf(stderr, "wool generator allocation failed\n");
		return 1;
	}
	if (memcmp(first, second, SILK_TEST_WOOL_BYTES) != 0)
	{
		free(first);
		free(second);
		fprintf(stderr, "wool generator is not deterministic\n");
		return 1;
	}
	for (i = 0u; i < SILK_TEST_WOOL_SIZE * SILK_TEST_WOOL_SIZE; i++)
	{
		const uint8_t *pixel = first + i * SILK_TEST_WOOL_CHANNELS;
		if (pixel[3] != 255u)
		{
			free(first);
			free(second);
			fprintf(stderr, "wool texture contains a non-opaque texel\n");
			return 1;
		}
		if (pixel[2] != 0u)
			proud_pixels++;
	}
	free(first);
	free(second);
	if (proud_pixels == 0u)
	{
		fprintf(stderr, "wool texture has no height fibres\n");
		return 1;
	}
	puts("512x512 brushed wool texture test passed");
	return 0;
}
