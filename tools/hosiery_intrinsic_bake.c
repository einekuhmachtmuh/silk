#include "hosiery_intrinsic.h"
#include "profile.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static void silk_hosiery_bake_cleanup(
	SilkHosieryIntrinsicRest *rest,
	SilkRiseStitchGraph *rise_graph,
	SilkStockingMesh meshes[2])
{
	silk_hosiery_intrinsic_destroy(rest);
	silk_geometry_destroy_rise_stitch_graph(rise_graph);
	silk_geometry_destroy_stocking_mesh(&meshes[0]);
	silk_geometry_destroy_stocking_mesh(&meshes[1]);
}

int main(int argc, char **argv)
{
	SilkProfileSet profiles = {0};
	SilkArchOffsetLookup arch_offsets = {0};
	SilkTightsCourseMap course_map = {0};
	SilkStockingMesh meshes[2] = {{0}};
	SilkRiseStitchGraph rise_graph = {0};
	SilkHosieryIntrinsicRest rest = {0};
	SilkHosieryIntrinsicFileInfo file_info = {0};
	const char *output_path;
	int success = 0;

	if (argc != 2 || argv == NULL || argv[1] == NULL || argv[1][0] == '\0')
	{
		fprintf(stderr, "usage: hosiery_intrinsic_bake <output-file>\n");
		return 2;
	}
	output_path = argv[1];

	if (!silk_profile_initialize(&profiles) ||
		!silk_geometry_prepare_arch_offsets(&profiles, &arch_offsets) ||
		!silk_geometry_prepare_tights_course_map(&course_map) ||
		!silk_geometry_build_stocking_mesh(
			&profiles, &arch_offsets, &course_map, -1, &meshes[0]) ||
		!silk_geometry_build_stocking_mesh(
			&profiles, &arch_offsets, &course_map, 1, &meshes[1]) ||
		!silk_geometry_build_rise_stitch_graph(&meshes[0], &meshes[1], &rise_graph) ||
		!silk_hosiery_intrinsic_build(meshes, &rise_graph, &rest) ||
		!silk_hosiery_intrinsic_write(output_path, &rest) ||
		!silk_hosiery_intrinsic_validate_file(
			output_path, rest.geometry_hash, rest.preset_hash, &file_info))
	{
		fprintf(stderr, "hosiery intrinsic metric bake failed before asset publication: %s\n", output_path);
		goto cleanup;
	}

	printf(
		"hosiery intrinsic metric: file=%s bytes=%" PRIu64
		" vertices=%" PRIu32 "/%" PRIu32
		" elements=%" PRIu32 "/%" PRIu32
		" rise_nodes=%" PRIu32 " rise_copies=%" PRIu32
		" geometry_hash=%016" PRIx64 " preset_hash=%016" PRIx64 "\n",
		output_path,
		file_info.payload_size + (uint64_t)SILK_HOSIERY_INTRINSIC_HEADER_SIZE,
		file_info.vertex_count[0], file_info.vertex_count[1],
		file_info.element_count[0], file_info.element_count[1],
		file_info.rise_node_count, file_info.rise_copy_count,
		file_info.geometry_hash, file_info.preset_hash);
	printf("material axes: U=course, V=wale (provisional); fit values are uncalibrated VISUAL_PRIORs.\n");
	success = 1;

cleanup:
	silk_hosiery_bake_cleanup(&rest, &rise_graph, meshes);
	return success ? 0 : 1;
}
