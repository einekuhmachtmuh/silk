#include "hosiery_intrinsic.h"
#include "profile.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static unsigned int silk_hosiery_diagnostic_test_assertions;

#define SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(expression) \
	do \
	{ \
		++silk_hosiery_diagnostic_test_assertions; \
		if (!(expression)) \
		{ \
			fprintf(stderr, "hosiery intrinsic diagnostic test failed at %s:%d: %s\n", \
				__FILE__, __LINE__, #expression); \
			goto failure; \
		} \
	} while (0)

int main(void)
{
	SilkProfileSet profiles = {0};
	SilkArchOffsetLookup arch_offsets = {0};
	SilkTightsCourseMap course_map = {0};
	SilkStockingMesh meshes[2] = {{0}};
	SilkRiseStitchGraph rise_graph = {0};
	SilkHosieryIntrinsicRest rest = {0};
	SilkHosieryIntrinsicDiagnostic diagnostic = {0};
	size_t expected_first_bridge_element;
	int success = 0;

	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(silk_profile_initialize(&profiles));
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(
		silk_geometry_prepare_arch_offsets(&profiles, &arch_offsets));
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(
		silk_geometry_prepare_tights_course_map(&course_map));
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(silk_geometry_build_stocking_mesh(
		&profiles, &arch_offsets, &course_map, -1, &meshes[0]));
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(silk_geometry_build_stocking_mesh(
		&profiles, &arch_offsets, &course_map, 1, &meshes[1]));
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(silk_geometry_build_rise_stitch_graph(
		&meshes[0], &meshes[1], &rise_graph));
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(
		meshes[0].index_count >= (size_t)SILK_GEOMETRY_RISE_BRIDGE_INDEX_COUNT);
	expected_first_bridge_element =
		(meshes[0].index_count -
			(size_t)SILK_GEOMETRY_RISE_BRIDGE_INDEX_COUNT) / 3u;

	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(!silk_hosiery_intrinsic_build_ex(
		meshes, &rise_graph, &rest, &diagnostic));
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(
		diagnostic.code ==
		SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_BODY_METRIC_NOT_POSITIVE_DEFINITE);
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(diagnostic.chart_index == 0u);
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(
		diagnostic.item_index == (uint64_t)expected_first_bridge_element);
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(
		expected_first_bridge_element == UINT64_C(34176));
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(diagnostic.vertex_indices[0] == 15947u);
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(diagnostic.vertex_indices[1] == 15818u);
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(diagnostic.vertex_indices[2] == 14916u);
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(diagnostic.uv_determinant > 1.0e-12);
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(
		diagnostic.support_edge_lengths[2] < 1.0e-12);
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(
		diagnostic.support_triangle_quality >= 0.0 &&
		diagnostic.support_triangle_quality < 1.0e-12);
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(
		diagnostic.support_triangle_area >= 0.0 &&
		diagnostic.support_triangle_area < 1.0e-15);
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(
		isfinite(diagnostic.body_metric_determinant) &&
		diagnostic.body_metric_determinant <= 0.0);
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(
		isfinite(diagnostic.body_metric_relative_determinant) &&
		diagnostic.body_metric_relative_determinant <= 0.0);
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(isnan(diagnostic.zone_lower));
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(isnan(diagnostic.lambda_course));
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(isnan(diagnostic.rest_metric_determinant));
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(isnan(diagnostic.rest_area));
	SILK_HOSIERY_DIAGNOSTIC_TEST_CHECK(strcmp(
		silk_hosiery_intrinsic_failure_name(diagnostic.code),
		"element-body-metric-not-positive-definite") == 0);

	printf(
		"hosiery intrinsic diagnostic regression: first rise-bridge support "
		"degeneracy localized; assertions=%u\n",
		silk_hosiery_diagnostic_test_assertions);
	success = 1;

failure:
	silk_hosiery_intrinsic_destroy(&rest);
	silk_geometry_destroy_rise_stitch_graph(&rise_graph);
	silk_geometry_destroy_stocking_mesh(&meshes[0]);
	silk_geometry_destroy_stocking_mesh(&meshes[1]);
	return success ? 0 : 1;
}
