#include "hosiery_intrinsic.h"
#include "profile.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned int silk_hosiery_test_assertions;

#define SILK_HOSIERY_TEST_CHECK(expression) \
	do \
	{ \
		++silk_hosiery_test_assertions; \
		if (!(expression)) \
		{ \
			fprintf(stderr, "hosiery intrinsic test failed at %s:%d: %s\n", \
				__FILE__, __LINE__, #expression); \
			goto failure; \
		} \
	} while (0)

static int silk_hosiery_test_files_equal(const char *left_path, const char *right_path)
{
	FILE *left = NULL;
	FILE *right = NULL;
	unsigned char left_buffer[4096];
	unsigned char right_buffer[4096];
	int equal = 0;

	left = fopen(left_path, "rb");
	right = fopen(right_path, "rb");
	if (left == NULL || right == NULL)
	{
		goto cleanup;
	}
	for (;;)
	{
		size_t left_count = fread(left_buffer, 1u, sizeof(left_buffer), left);
		size_t right_count = fread(right_buffer, 1u, sizeof(right_buffer), right);
		if (left_count != right_count || memcmp(left_buffer, right_buffer, left_count) != 0)
		{
			goto cleanup;
		}
		if (left_count < sizeof(left_buffer))
		{
			if (ferror(left) || ferror(right))
			{
				goto cleanup;
			}
			equal = feof(left) && feof(right);
			goto cleanup;
		}
	}

cleanup:
	if (left != NULL && fclose(left) != 0)
	{
		equal = 0;
	}
	if (right != NULL && fclose(right) != 0)
	{
		equal = 0;
	}
	return equal;
}

static int silk_hosiery_test_copy_and_corrupt(const char *source_path, const char *target_path)
{
	FILE *source = NULL;
	FILE *target = NULL;
	unsigned char buffer[4096];
	long file_length;
	int success = 0;

	source = fopen(source_path, "rb");
	if (source == NULL || fseek(source, 0, SEEK_END) != 0 ||
		(file_length = ftell(source)) < (long)SILK_HOSIERY_INTRINSIC_HEADER_SIZE + 1L ||
		fseek(source, 0, SEEK_SET) != 0)
	{
		goto cleanup;
	}
	target = fopen(target_path, "w+b");
	if (target == NULL)
	{
		goto cleanup;
	}
	while (!feof(source))
	{
		size_t count = fread(buffer, 1u, sizeof(buffer), source);
		if (count > 0u && fwrite(buffer, 1u, count, target) != count)
		{
			goto cleanup;
		}
		if (ferror(source))
		{
			goto cleanup;
		}
	}
	if (fflush(target) != 0 || fseek(target, (long)SILK_HOSIERY_INTRINSIC_HEADER_SIZE, SEEK_SET) != 0)
	{
		goto cleanup;
	}
	{
		int byte = fgetc(target);
		if (byte == EOF || fseek(target, (long)SILK_HOSIERY_INTRINSIC_HEADER_SIZE, SEEK_SET) != 0 ||
			fputc(byte ^ 0x5a, target) == EOF || fflush(target) != 0)
		{
			goto cleanup;
		}
	}
	success = 1;

cleanup:
	if (source != NULL && fclose(source) != 0)
	{
		success = 0;
	}
	if (target != NULL && fclose(target) != 0)
	{
		success = 0;
	}
	return success;
}

static void silk_hosiery_test_remove_file(const char *path)
{
	if (path != NULL)
	{
		remove(path);
	}
}

int main(int argc, char **argv)
{
	SilkProfileSet profiles = {0};
	SilkArchOffsetLookup arch_offsets = {0};
	SilkTightsCourseMap course_map = {0};
	SilkStockingMesh meshes[2] = {{0}};
	SilkRiseStitchGraph rise_graph = {0};
	SilkHosieryIntrinsicRest rest = {0};
	SilkStockingMesh repeat_meshes[2] = {{0}};
	SilkRiseStitchGraph repeat_rise_graph = {0};
	SilkHosieryIntrinsicRest repeat_rest = {0};
	SilkHosieryIntrinsicRest diagnostic_rest = {0};
	SilkHosieryIntrinsicDiagnostic diagnostic = {0};
	SilkHosieryIntrinsicFileInfo file_info = {0};
	SilkStockingMesh diagnostic_meshes[2] = {{0}};
	float *diagnostic_uvs = NULL;
	const char *first_path;
	const char *second_path;
	const char *corrupt_path;
	size_t chart_index;
	size_t node_index;
	int success = 0;

	if (argc != 4 || argv == NULL || argv[1] == NULL || argv[2] == NULL || argv[3] == NULL)
	{
		fprintf(stderr, "usage: hosiery_intrinsic_test <first> <second> <corrupt>\n");
		return 2;
	}
	first_path = argv[1];
	second_path = argv[2];
	corrupt_path = argv[3];

	SILK_HOSIERY_TEST_CHECK(strcmp(first_path, second_path) != 0);
	SILK_HOSIERY_TEST_CHECK(strcmp(first_path, corrupt_path) != 0);
	SILK_HOSIERY_TEST_CHECK(strcmp(second_path, corrupt_path) != 0);
	SILK_HOSIERY_TEST_CHECK(silk_profile_initialize(&profiles));
	SILK_HOSIERY_TEST_CHECK(silk_geometry_prepare_arch_offsets(&profiles, &arch_offsets));
	SILK_HOSIERY_TEST_CHECK(silk_geometry_prepare_tights_course_map(&course_map));
	SILK_HOSIERY_TEST_CHECK(silk_geometry_build_stocking_mesh(
		&profiles, &arch_offsets, &course_map, -1, &meshes[0]));
	SILK_HOSIERY_TEST_CHECK(silk_geometry_build_stocking_mesh(
		&profiles, &arch_offsets, &course_map, 1, &meshes[1]));
	SILK_HOSIERY_TEST_CHECK(silk_geometry_build_rise_stitch_graph(&meshes[0], &meshes[1], &rise_graph));
	SILK_HOSIERY_TEST_CHECK(silk_hosiery_intrinsic_build_ex(
		meshes, &rise_graph, &rest, &diagnostic));
	SILK_HOSIERY_TEST_CHECK(
		diagnostic.code == SILK_HOSIERY_INTRINSIC_FAILURE_NONE);
	SILK_HOSIERY_TEST_CHECK(silk_hosiery_intrinsic_validate(&rest));

	diagnostic_meshes[0] = meshes[0];
	diagnostic_meshes[1] = meshes[1];
	diagnostic_uvs = (float *)malloc(
		meshes[0].vertex_count * 2u * sizeof(*diagnostic_uvs));
	SILK_HOSIERY_TEST_CHECK(diagnostic_uvs != NULL);
	memcpy(
		diagnostic_uvs,
		meshes[0].uvs,
		meshes[0].vertex_count * 2u * sizeof(*diagnostic_uvs));
	diagnostic_meshes[0].uvs = diagnostic_uvs;
	{
		uint32_t vertex_a = meshes[0].indices[0];
		uint32_t vertex_b = meshes[0].indices[1];
		uint32_t vertex_c = meshes[0].indices[2];
		diagnostic_uvs[2u * (size_t)vertex_b] = diagnostic_uvs[2u * (size_t)vertex_a];
		diagnostic_uvs[2u * (size_t)vertex_b + 1u] = diagnostic_uvs[2u * (size_t)vertex_a + 1u];
		diagnostic_uvs[2u * (size_t)vertex_c] = diagnostic_uvs[2u * (size_t)vertex_a];
		diagnostic_uvs[2u * (size_t)vertex_c + 1u] = diagnostic_uvs[2u * (size_t)vertex_a + 1u];
		SILK_HOSIERY_TEST_CHECK(!silk_hosiery_intrinsic_build_ex(
			diagnostic_meshes, &rise_graph, &diagnostic_rest, &diagnostic));
		SILK_HOSIERY_TEST_CHECK(
			diagnostic.code == SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_UV_DEGENERATE);
		SILK_HOSIERY_TEST_CHECK(diagnostic.chart_index == 0u);
		SILK_HOSIERY_TEST_CHECK(diagnostic.item_index == 0u);
		SILK_HOSIERY_TEST_CHECK(diagnostic.vertex_indices[0] == vertex_a);
		SILK_HOSIERY_TEST_CHECK(diagnostic.vertex_indices[1] == vertex_b);
		SILK_HOSIERY_TEST_CHECK(diagnostic.vertex_indices[2] == vertex_c);
		SILK_HOSIERY_TEST_CHECK(diagnostic.uv_determinant == 0.0);
		SILK_HOSIERY_TEST_CHECK(diagnostic.vertex_uvs[0][0] == diagnostic.vertex_uvs[1][0]);
		SILK_HOSIERY_TEST_CHECK(diagnostic.vertex_uvs[0][1] == diagnostic.vertex_uvs[1][1]);
		SILK_HOSIERY_TEST_CHECK(diagnostic.vertex_uvs[0][0] == diagnostic.vertex_uvs[2][0]);
		SILK_HOSIERY_TEST_CHECK(diagnostic.vertex_uvs[0][1] == diagnostic.vertex_uvs[2][1]);
		SILK_HOSIERY_TEST_CHECK(isfinite(diagnostic.centroid_y));
		SILK_HOSIERY_TEST_CHECK(isnan(diagnostic.body_metric_uu));
		SILK_HOSIERY_TEST_CHECK(isnan(diagnostic.rest_metric_uu));
	}
	free(diagnostic_uvs);
	diagnostic_uvs = NULL;
	{
		float valid_metric_uu = rest.elements[0][0].metric_uu;
		rest.elements[0][0].metric_uu = 0.0f;
		SILK_HOSIERY_TEST_CHECK(!silk_hosiery_intrinsic_validate_ex(&rest, &diagnostic));
		SILK_HOSIERY_TEST_CHECK(
			diagnostic.code == SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_ELEMENT_FIELD_INVALID);
		SILK_HOSIERY_TEST_CHECK(diagnostic.chart_index == 0u);
		SILK_HOSIERY_TEST_CHECK(diagnostic.item_index == 0u);
		rest.elements[0][0].metric_uu = valid_metric_uu;
		SILK_HOSIERY_TEST_CHECK(silk_hosiery_intrinsic_validate_ex(&rest, &diagnostic));
		SILK_HOSIERY_TEST_CHECK(
			diagnostic.code == SILK_HOSIERY_INTRINSIC_FAILURE_NONE);
	}
	SILK_HOSIERY_TEST_CHECK(rest.geometry_hash != 0u && rest.preset_hash != 0u);
	SILK_HOSIERY_TEST_CHECK(rest.vertex_count[0] == meshes[0].vertex_count);
	SILK_HOSIERY_TEST_CHECK(rest.vertex_count[1] == meshes[1].vertex_count);
	SILK_HOSIERY_TEST_CHECK(rest.element_count[0] == meshes[0].index_count / 3u);
	SILK_HOSIERY_TEST_CHECK(rest.element_count[1] == meshes[1].index_count / 3u);
	SILK_HOSIERY_TEST_CHECK(rest.rise_node_count == rise_graph.node_count);
	SILK_HOSIERY_TEST_CHECK(rest.rise_copy_count == rise_graph.copy_count);

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		size_t vertex_index;
		size_t element_index;
		for (vertex_index = 0u; vertex_index < rest.vertex_count[chart_index]; ++vertex_index)
		{
			SILK_HOSIERY_TEST_CHECK(rest.vertices[chart_index][vertex_index].u ==
				meshes[chart_index].uvs[2u * vertex_index]);
			SILK_HOSIERY_TEST_CHECK(rest.vertices[chart_index][vertex_index].v ==
				meshes[chart_index].uvs[2u * vertex_index + 1u]);
		}
		for (element_index = 0u; element_index < rest.element_count[chart_index]; ++element_index)
		{
			const SilkHosieryIntrinsicElement *element = &rest.elements[chart_index][element_index];
			const SilkHosieryIntrinsicVertex *vertex_a =
				&rest.vertices[chart_index][element->vertex_indices[0]];
			const SilkHosieryIntrinsicVertex *vertex_b =
				&rest.vertices[chart_index][element->vertex_indices[1]];
			const SilkHosieryIntrinsicVertex *vertex_c =
				&rest.vertices[chart_index][element->vertex_indices[2]];
			double du1 = (double)vertex_b->u - (double)vertex_a->u;
			double dv1 = (double)vertex_b->v - (double)vertex_a->v;
			double du2 = (double)vertex_c->u - (double)vertex_a->u;
			double dv2 = (double)vertex_c->v - (double)vertex_a->v;
			double uv_determinant = du1 * dv2 - du2 * dv1;
			SILK_HOSIERY_TEST_CHECK(uv_determinant > 1.0e-12);
			SILK_HOSIERY_TEST_CHECK(element->metric_uu > 0.0f);
			SILK_HOSIERY_TEST_CHECK(element->metric_vv > 0.0f);
			SILK_HOSIERY_TEST_CHECK(element->rest_area > 0.0f);
			SILK_HOSIERY_TEST_CHECK(element->lambda_course >= 1.0f);
			SILK_HOSIERY_TEST_CHECK(element->lambda_wale >= 1.0f);
		}
	}
	for (node_index = 0u; node_index < rest.rise_node_count; ++node_index)
	{
		const SilkHosieryIntrinsicNode *node = &rest.rise_nodes[node_index];
		size_t copy_index;
		for (copy_index = node->copy_offset;
			copy_index < (size_t)node->copy_offset + node->copy_count;
			++copy_index)
		{
			const SilkHosieryIntrinsicCopy *copy = &rest.rise_copies[copy_index];
			SILK_HOSIERY_TEST_CHECK(rest.vertices[copy->chart_index][copy->vertex_index].rise_id == node_index);
		}
	}

	SILK_HOSIERY_TEST_CHECK(silk_hosiery_intrinsic_write(first_path, &rest));
	SILK_HOSIERY_TEST_CHECK(silk_hosiery_intrinsic_validate_file(
		first_path, rest.geometry_hash, rest.preset_hash, &file_info));
	SILK_HOSIERY_TEST_CHECK(file_info.payload_size > 0u);
	SILK_HOSIERY_TEST_CHECK(!silk_hosiery_intrinsic_validate_file(
		first_path, rest.geometry_hash ^ UINT64_C(1), rest.preset_hash, &file_info));
	SILK_HOSIERY_TEST_CHECK(silk_geometry_build_stocking_mesh(
		&profiles, &arch_offsets, &course_map, -1, &repeat_meshes[0]));
	SILK_HOSIERY_TEST_CHECK(silk_geometry_build_stocking_mesh(
		&profiles, &arch_offsets, &course_map, 1, &repeat_meshes[1]));
	SILK_HOSIERY_TEST_CHECK(silk_geometry_build_rise_stitch_graph(
		&repeat_meshes[0], &repeat_meshes[1], &repeat_rise_graph));
	SILK_HOSIERY_TEST_CHECK(silk_hosiery_intrinsic_build(
		repeat_meshes, &repeat_rise_graph, &repeat_rest));
	SILK_HOSIERY_TEST_CHECK(silk_hosiery_intrinsic_validate(&repeat_rest));
	SILK_HOSIERY_TEST_CHECK(repeat_rest.geometry_hash == rest.geometry_hash);
	SILK_HOSIERY_TEST_CHECK(repeat_rest.preset_hash == rest.preset_hash);
	SILK_HOSIERY_TEST_CHECK(silk_hosiery_intrinsic_write(second_path, &repeat_rest));
	SILK_HOSIERY_TEST_CHECK(silk_hosiery_test_files_equal(first_path, second_path));
	SILK_HOSIERY_TEST_CHECK(silk_hosiery_test_copy_and_corrupt(first_path, corrupt_path));
	SILK_HOSIERY_TEST_CHECK(!silk_hosiery_intrinsic_validate_file(
		corrupt_path, rest.geometry_hash, rest.preset_hash, &file_info));
	printf("hosiery intrinsic metric tests passed: %u assertions; file bytes=%llu\n",
		silk_hosiery_test_assertions,
		(unsigned long long)(file_info.payload_size + (uint64_t)SILK_HOSIERY_INTRINSIC_HEADER_SIZE));
	success = 1;

failure:
	free(diagnostic_uvs);
	silk_hosiery_intrinsic_destroy(&diagnostic_rest);
	silk_hosiery_intrinsic_destroy(&repeat_rest);
	silk_geometry_destroy_rise_stitch_graph(&repeat_rise_graph);
	silk_geometry_destroy_stocking_mesh(&repeat_meshes[0]);
	silk_geometry_destroy_stocking_mesh(&repeat_meshes[1]);
	silk_hosiery_intrinsic_destroy(&rest);
	silk_geometry_destroy_rise_stitch_graph(&rise_graph);
	silk_geometry_destroy_stocking_mesh(&meshes[0]);
	silk_geometry_destroy_stocking_mesh(&meshes[1]);
	silk_hosiery_test_remove_file(first_path);
	silk_hosiery_test_remove_file(second_path);
	silk_hosiery_test_remove_file(corrupt_path);
	return success ? 0 : 1;
}
