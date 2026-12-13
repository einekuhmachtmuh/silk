#include "silk.h"
#include <stdio.h>
#include <stdlib.h>

static int fail(const char *message)
{
	fprintf(stderr, "stitch test failed: %s\n", message);
	return 1;
}

int main(void)
{
	SilkSceneData scene = {0};
	SilkVec3 contact = {0.0f, 3.0f, 0.0f};
	uint32_t indices[6] = {0u, 1u, 2u, 3u, 4u, 5u};
	SilkParticle particles[6] = {0};
	uint32_t shared;

	particles[0].rest[0] = 0.0f;
	particles[0].rest[1] = 3.0f;
	particles[0].rest[2] = 0.0f;
	particles[1].rest[0] = 0.1f;
	particles[1].rest[1] = 3.0f;
	particles[1].rest[2] = 0.0f;
	particles[2].rest[0] = 0.0f;
	particles[2].rest[1] = 3.1f;
	particles[2].rest[2] = 0.1f;
	particles[3] = particles[0];
	particles[4].rest[0] = -0.1f;
	particles[4].rest[1] = 3.0f;
	particles[4].rest[2] = 0.0f;
	particles[5].rest[0] = 0.0f;
	particles[5].rest[1] = 3.1f;
	particles[5].rest[2] = -0.1f;

	scene.particles = particles;
	scene.stock_indices = indices;
	scene.stock_vertex_count = 6u;
	scene.stock_index_count = 6u;
	if (!silk_stitch_build(&scene))
		return fail("topology construction returned false");
	if (scene.stitch_node_count != 5u)
		return fail("coincident chart vertices were not merged");
	if (scene.stitch_shared_node_count != 1u)
		return fail("shared node count does not match the two-chart fixture");
	if (scene.stock_stitch_ids[0] != scene.stock_stitch_ids[3])
		return fail("two chart copies do not point at one shared node");

	shared = scene.stock_stitch_ids[0];
	if (scene.stitch_nodes[shared].copy_count != 2u)
		return fail("shared node copy count is incorrect");
	if (scene.stitch_nodes[shared].adjacent_count != 4u)
		return fail("cross-chart adjacency was not merged");
	if (scene.stitch_nodes[shared].face_count != 2u)
		return fail("area-weighted normal does not include both chart faces");

	if (!silk_stitch_begin_patch(&scene, 0u, contact))
		return fail("rise patch traversal failed");
	if (!scene.stitch_patch_active || !scene.stitch_weights_dirty)
		return fail("patch state was not activated");
	if (scene.stitch_nodes[shared].weight <= 0.0f)
		return fail("anchor node has no influence weight");
	if (scene.stitch_nodes[shared].load_weight <= 0.0f)
		return fail("anchor node has no load weight");

	silk_stitch_end_patch(&scene);
	if (scene.stitch_patch_active)
		return fail("patch state was not cleared");
	if (scene.stitch_nodes[shared].weight != 0.0f ||
		scene.stitch_nodes[shared].load_weight != 0.0f)
		return fail("patch weights were not cleared");
	silk_stitch_destroy(&scene);
	if (scene.stock_stitch_ids != NULL || scene.stitch_nodes != NULL ||
		scene.stitch_adjacency != NULL || scene.stitch_faces != NULL)
		return fail("topology buffers were not released");

	puts("shared stocking topology tests passed");
	return 0;
}
