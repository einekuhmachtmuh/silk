#include "geometry.h"

#include <math.h>
#include <stdio.h>

static int silk_geometry_test_mesh(const char *name, const SilkMesh *mesh)
{
	uint32_t i;

	if (mesh == NULL || mesh->vertices == NULL || mesh->indices == NULL || mesh->vertex_count == 0u ||
		mesh->index_count == 0u || mesh->index_count % 3u != 0u)
	{
		fprintf(stderr, "%s mesh has invalid storage or topology.\n", name);
		return 0;
	}
	for (i = 0u; i < mesh->vertex_count; i++)
	{
		const SilkVertex *vertex = &mesh->vertices[i];
		const float normal_length = sqrtf(vertex->normal[0] * vertex->normal[0] +
										  vertex->normal[1] * vertex->normal[1] +
										  vertex->normal[2] * vertex->normal[2]);
		unsigned component;

		for (component = 0u; component < 3u; component++)
		{
			if (!isfinite(vertex->position[component]) || !isfinite(vertex->normal[component]))
			{
				fprintf(stderr, "%s vertex %u contains a non-finite position or normal.\n", name, i);
				return 0;
			}
		}
		if (!isfinite(vertex->uv[0]) || !isfinite(vertex->uv[1]) || !isfinite(vertex->detail) ||
			!isfinite(normal_length) || normal_length < .90f || normal_length > 1.10f)
		{
			fprintf(stderr, "%s vertex %u has invalid attributes or an unnormalised normal.\n", name, i);
			return 0;
		}
	}
	for (i = 0u; i < mesh->index_count; i++)
	{
		if (mesh->indices[i] >= mesh->vertex_count)
		{
			fprintf(stderr, "%s index %u exceeds the vertex count.\n", name, i);
			return 0;
		}
	}
	return 1;
}

int main(void)
{
	SilkSceneData scene = {0};
	int success = 0;

	if (!silk_scene_build(&scene))
	{
		fprintf(stderr,
				"Full native scene construction failed: body=%u/%u saddle=%u+%u briefs=%u/%u "
				"stock=%u/%u particles=%p stitch=%u/%u skirt=%u/%u sim=%p hem=%u/%u waistband=%u/%u.\n",
				scene.body.vertex_count,
				scene.body.index_count,
				scene.pelvic_saddle_vertex_offset,
				scene.pelvic_saddle_vertex_count,
				scene.briefs.vertex_count,
				scene.briefs.index_count,
				scene.stock_vertex_count,
				scene.stock_index_count,
				(void *)scene.particles,
				scene.stitch_node_count,
				scene.stitch_shared_node_count,
				scene.skirt.vertex_count,
				scene.skirt.index_count,
				(void *)scene.skirt_sim,
				scene.hem_facing.vertex_count,
				scene.hem_facing.index_count,
				scene.waistband.vertex_count,
				scene.waistband.index_count);
		goto cleanup;
	}
	if (scene.pelvic_saddle_vertex_count != SILK_STOCKING_SADDLE_VERTEX_COUNT ||
		scene.pelvic_saddle_vertex_offset > scene.body.vertex_count ||
		scene.pelvic_saddle_vertex_count > scene.body.vertex_count - scene.pelvic_saddle_vertex_offset)
	{
		fprintf(stderr, "Pelvic saddle skin chart is not embedded in the body mesh.\n");
		goto cleanup;
	}
	if (!silk_geometry_test_mesh("body", &scene.body) || !silk_geometry_test_mesh("briefs", &scene.briefs) ||
		!silk_geometry_test_mesh("skirt", &scene.skirt) ||
		!silk_geometry_test_mesh("hem facing", &scene.hem_facing) ||
		!silk_geometry_test_mesh("waistband", &scene.waistband))
		goto cleanup;

	printf("native scene geometry tests passed: body=%u briefs=%u skirt=%u\n",
		   scene.body.vertex_count, scene.briefs.vertex_count, scene.skirt.vertex_count);
	success = 1;

cleanup:
	silk_scene_destroy(&scene);
	return success ? 0 : 1;
}
