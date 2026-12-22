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

static void silk_hosiery_bake_print_vertex_grid_location(
	const SilkStockingMesh *mesh,
	const SilkHosieryIntrinsicDiagnostic *diagnostic)
{
	size_t vertex_index;
	const size_t stride = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u;

	if (mesh == NULL || diagnostic == NULL)
	{
		return;
	}
	fprintf(stderr, "hosiery intrinsic diagnostic: vertex-grid-locations");
	for (vertex_index = 0u; vertex_index < 3u; ++vertex_index)
	{
		uint32_t index = diagnostic->vertex_indices[vertex_index];
		if ((size_t)index < mesh->vertex_count)
		{
			fprintf(
				stderr,
				" v%u=(row=%" PRIu32 ",column=%" PRIu32 ")",
				(unsigned int)vertex_index,
				(uint32_t)((size_t)index / stride),
				(uint32_t)((size_t)index % stride));
		}
		else
		{
			fprintf(stderr, " v%u=(outside-grid)", (unsigned int)vertex_index);
		}
	}
	fputc('\n', stderr);
}

static void silk_hosiery_bake_print_triangle_region(
	const SilkStockingMesh *mesh,
	const SilkHosieryIntrinsicDiagnostic *diagnostic)
{
	const size_t bridge_index_count = (size_t)SILK_GEOMETRY_RISE_BRIDGE_INDEX_COUNT;
	const size_t triangles_per_band =
		2u * ((size_t)SILK_GEOMETRY_RISE_STATION_COUNT - 1u);
	size_t base_triangle_count;
	size_t bridge_element;
	size_t band_index;
	size_t triangle_in_band;

	if (mesh == NULL || diagnostic == NULL ||
		mesh->index_count < bridge_index_count ||
		triangles_per_band == 0u)
	{
		return;
	}
	base_triangle_count = (mesh->index_count - bridge_index_count) / 3u;
	if ((size_t)diagnostic->item_index < base_triangle_count)
	{
		fprintf(
			stderr,
			"hosiery intrinsic diagnostic: region=base-leg-chart cell-triangle-index=%" PRIu64 "\n",
			diagnostic->item_index);
		return;
	}
	bridge_element = (size_t)diagnostic->item_index - base_triangle_count;
	band_index = bridge_element / triangles_per_band;
	triangle_in_band = bridge_element % triangles_per_band;
	if (band_index < (size_t)SILK_GEOMETRY_RISE_BAND_COUNT)
	{
		fprintf(
			stderr,
			"hosiery intrinsic diagnostic: region=rise-bridge band=%" PRIu64
			" station-interval=%" PRIu64 " triangle-half=%" PRIu64 "\n",
			(uint64_t)(band_index + 1u),
			(uint64_t)(triangle_in_band / 2u + 1u),
			(uint64_t)(triangle_in_band % 2u + 1u));
	}
}

static void silk_hosiery_bake_print_diagnostic(
	const SilkHosieryIntrinsicDiagnostic *diagnostic,
	const SilkStockingMesh meshes[2])
	const SilkHosieryIntrinsicDiagnostic *diagnostic)
{
	const char *chart_name = "none";

	if (diagnostic == NULL)
	{
		return;
	}
	if (diagnostic->chart_index == 0u)
	{
		chart_name = "left";
	}
	else if (diagnostic->chart_index == 1u)
	{
		chart_name = "right";
	}
	fprintf(
		stderr,
		"hosiery intrinsic diagnostic: code=%s(%u) chart=%s item=%" PRIu64
		" vertices=(%" PRIu32 ",%" PRIu32 ",%" PRIu32 ")\n",
		silk_hosiery_intrinsic_failure_name(diagnostic->code),
		(unsigned int)diagnostic->code,
		chart_name,
		diagnostic->item_index,
		diagnostic->vertex_indices[0],
		diagnostic->vertex_indices[1],
		diagnostic->vertex_indices[2]);
	if ((diagnostic->code >= SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_INPUT_INVALID &&
		diagnostic->code <= SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_REST_TANGENT_NONFINITE) ||
		diagnostic->code == SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_BODY_METRIC_NOT_POSITIVE_DEFINITE)
	{
		fprintf(
			stderr,
			"hosiery intrinsic triangle geometry: centroid_y=%.17g support_area=%.17g "
			"support_quality=%.17g edge_lengths=(AB=%.17g,BC=%.17g,CA=%.17g) "
			"uv_det=%.17g uv_edges=((%.17g,%.17g),(%.17g,%.17g))\n"
			"  p0=(%.17g,%.17g,%.17g) uv0=(%.17g,%.17g)\n"
			"  p1=(%.17g,%.17g,%.17g) uv1=(%.17g,%.17g)\n"
			"  p2=(%.17g,%.17g,%.17g) uv2=(%.17g,%.17g)\n",
			diagnostic->centroid_y,
			diagnostic->support_triangle_area,
			diagnostic->support_triangle_quality,
			diagnostic->support_edge_lengths[0],
			diagnostic->support_edge_lengths[1],
			diagnostic->support_edge_lengths[2],
			diagnostic->uv_determinant,
			diagnostic->uv_du1,
			diagnostic->uv_dv1,
			diagnostic->uv_du2,
			diagnostic->uv_dv2,
			diagnostic->vertex_positions[0][0],
			diagnostic->vertex_positions[0][1],
			diagnostic->vertex_positions[0][2],
			diagnostic->vertex_uvs[0][0],
			diagnostic->vertex_uvs[0][1],
			diagnostic->vertex_positions[1][0],
			diagnostic->vertex_positions[1][1],
			diagnostic->vertex_positions[1][2],
			diagnostic->vertex_uvs[1][0],
			diagnostic->vertex_uvs[1][1],
			diagnostic->vertex_positions[2][0],
			diagnostic->vertex_positions[2][1],
			diagnostic->vertex_positions[2][2],
			diagnostic->vertex_uvs[2][0],
			diagnostic->vertex_uvs[2][1]);
		if (diagnostic->code >= SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_BODY_METRIC_INVALID)
		{
			fprintf(
				stderr,
				"hosiery intrinsic body metric: G=(%.17g,%.17g,%.17g) "
				"determinant=%.17g relative_determinant=%.17g\n",
				diagnostic->body_metric_uu,
				diagnostic->body_metric_uv,
				diagnostic->body_metric_vv,
				diagnostic->body_metric_determinant,
				diagnostic->body_metric_relative_determinant);
			if (diagnostic->code ==
				SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_BODY_METRIC_NOT_POSITIVE_DEFINITE ||
				diagnostic->code ==
				SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_BODY_METRIC_INVALID ||
				diagnostic->code ==
				SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_ZONE_SAMPLE_INVALID)
			{
				fprintf(stderr,
					"hosiery intrinsic zone/rest metric: not-evaluated-before-zone-completion\n");
			}
			else
			{
				fprintf(
					stderr,
					"hosiery intrinsic zone prior: bracket=(%.17g,%.17g) blend=%.17g "
					"lambda_course=%.17g lambda_wale=%.17g\n",
					diagnostic->zone_lower,
					diagnostic->zone_upper,
					diagnostic->zone_blend,
					diagnostic->lambda_course,
					diagnostic->lambda_wale);
				fprintf(
					stderr,
					"hosiery intrinsic rest metric: G0=(%.17g,%.17g,%.17g) "
					"determinant=%.17g rest_area=%.17g\n",
					diagnostic->rest_metric_uu,
					diagnostic->rest_metric_uv,
					diagnostic->rest_metric_vv,
					diagnostic->rest_metric_determinant,
					diagnostic->rest_area);
		}
		else
		{
			fprintf(stderr, "hosiery intrinsic triangle metrics: not-evaluated-before-failure\n");
		}
		if (diagnostic->chart_index < 2u && meshes != NULL)
		{
			const SilkStockingMesh *mesh = diagnostic->chart_index == 0u ?
				&meshes[0] : &meshes[1];
			silk_hosiery_bake_print_vertex_grid_location(mesh, diagnostic);
			silk_hosiery_bake_print_triangle_region(mesh, diagnostic);
		}
	}
	else if (diagnostic->code == SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_ELEMENT_FIELD_INVALID ||
		diagnostic->code == SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_ELEMENT_METRIC_INVALID)
	{
		fprintf(
			stderr,
			"hosiery intrinsic validation element values: uv_det=%.17g "
			"rest_metric=(%.17g,%.17g,%.17g) det=%.17g rest_area=%.17g\n",
			diagnostic->uv_determinant,
			diagnostic->rest_metric_uu,
			diagnostic->rest_metric_uv,
			diagnostic->rest_metric_vv,
			diagnostic->rest_metric_determinant,
			diagnostic->rest_area);
	}
}

#define SILK_HOSIERY_BAKE_STAGE(name, expression) \
	do \
	{ \
		fprintf(stderr, "hosiery intrinsic bake: stage=%s status=begin\n", name); \
		if (!(expression)) \
		{ \
			fprintf(stderr, "hosiery intrinsic bake: stage=%s status=failed\n", name); \
			failed_stage = name; \
			goto cleanup; \
		} \
		fprintf(stderr, "hosiery intrinsic bake: stage=%s status=ok\n", name); \
	} while (0)

int main(int argc, char **argv)
{
	SilkProfileSet profiles = {0};
	SilkArchOffsetLookup arch_offsets = {0};
	SilkTightsCourseMap course_map = {0};
	SilkStockingMesh meshes[2] = {{0}};
	SilkRiseStitchGraph rise_graph = {0};
	SilkHosieryIntrinsicRest rest = {0};
	SilkHosieryIntrinsicFileInfo file_info = {0};
	SilkHosieryIntrinsicDiagnostic diagnostic = {0};
	const char *output_path;
	const char *failed_stage = NULL;
	int success = 0;

	if (argc != 2 || argv == NULL || argv[1] == NULL || argv[1][0] == '\0')
	{
		fprintf(stderr, "usage: hosiery_intrinsic_bake <output-file>\n");
		return 2;
	}
	output_path = argv[1];

	SILK_HOSIERY_BAKE_STAGE("profile-initialize", silk_profile_initialize(&profiles));
	SILK_HOSIERY_BAKE_STAGE(
		"arch-offsets-prepare",
		silk_geometry_prepare_arch_offsets(&profiles, &arch_offsets));
	SILK_HOSIERY_BAKE_STAGE(
		"course-map-prepare",
		silk_geometry_prepare_tights_course_map(&course_map));
	SILK_HOSIERY_BAKE_STAGE(
		"left-stocking-mesh-build",
		silk_geometry_build_stocking_mesh(
			&profiles, &arch_offsets, &course_map, -1, &meshes[0]));
	SILK_HOSIERY_BAKE_STAGE(
		"right-stocking-mesh-build",
		silk_geometry_build_stocking_mesh(
			&profiles, &arch_offsets, &course_map, 1, &meshes[1]));
	fprintf(
		stderr,
		"hosiery intrinsic bake: mesh-counts left=%" PRIu64 "/%" PRIu64
		" right=%" PRIu64 "/%" PRIu64 "\n",
		(uint64_t)meshes[0].vertex_count, (uint64_t)meshes[0].index_count,
		(uint64_t)meshes[1].vertex_count, (uint64_t)meshes[1].index_count);
	SILK_HOSIERY_BAKE_STAGE(
		"rise-stitch-graph-build",
		silk_geometry_build_rise_stitch_graph(&meshes[0], &meshes[1], &rise_graph));
	fprintf(
		stderr,
		"hosiery intrinsic bake: rise-counts nodes=%" PRIu64
		" copies=%" PRIu64 " adjacency=%" PRIu64 " faces=%" PRIu64 "\n",
		(uint64_t)rise_graph.node_count, (uint64_t)rise_graph.copy_count,
		(uint64_t)rise_graph.adjacent_count, (uint64_t)rise_graph.face_count);

	fprintf(stderr, "hosiery intrinsic bake: stage=intrinsic-metric-build status=begin\n");
	if (!silk_hosiery_intrinsic_build_ex(meshes, &rise_graph, &rest, &diagnostic))
	{
		failed_stage = "intrinsic-metric-build";
		fprintf(stderr, "hosiery intrinsic bake: stage=%s status=failed\n", failed_stage);
		silk_hosiery_bake_print_diagnostic(&diagnostic, meshes);
		goto cleanup;
	}
	fprintf(stderr, "hosiery intrinsic bake: stage=intrinsic-metric-build status=ok\n");

	SILK_HOSIERY_BAKE_STAGE(
		"asset-write-and-publish",
		silk_hosiery_intrinsic_write(output_path, &rest));
	SILK_HOSIERY_BAKE_STAGE(
		"published-asset-validation",
		silk_hosiery_intrinsic_validate_file(
			output_path, rest.geometry_hash, rest.preset_hash, &file_info));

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
	if (!success && failed_stage != NULL)
	{
		fprintf(
			stderr,
			"hosiery intrinsic bake failed: stage=%s output=%s\n",
			failed_stage, output_path);
	}
	silk_hosiery_bake_cleanup(&rest, &rise_graph, meshes);
	return success ? 0 : 1;
}
