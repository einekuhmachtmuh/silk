#include "hosiery_intrinsic.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

_Static_assert(sizeof(float) == sizeof(uint32_t) && FLT_RADIX == 2 && FLT_MANT_DIG == 24,
	"hosiery intrinsic assets require IEEE-754 binary32 floats");

#define SILK_HOSIERY_INTRINSIC_MAX_FILE_SIZE (128u * 1024u * 1024u)
#define SILK_HOSIERY_INTRINSIC_FLAG_UNKNOWN_UNIT_SCALE 0x00000001u
#define SILK_HOSIERY_INTRINSIC_FLAG_U_COURSE_V_WALE 0x00000002u
#define SILK_HOSIERY_INTRINSIC_FLAG_VISUAL_PRIORS 0x00000004u
#define SILK_HOSIERY_INTRINSIC_FLAG_SUPPORT_GEOMETRY 0x00000008u
#define SILK_HOSIERY_INTRINSIC_REQUIRED_FLAGS 0x0000000fu

static const unsigned char silk_hosiery_intrinsic_magic[8] = {
	'S', 'I', 'L', 'K', 'I', 'M', '1', '\0'
};

typedef struct SilkHosieryByteBuffer
{
	unsigned char *data;
	size_t size;
	size_t capacity;
} SilkHosieryByteBuffer;

typedef struct SilkHosieryByteReader
{
	const unsigned char *data;
	size_t size;
	size_t offset;
} SilkHosieryByteReader;

static int silk_hosiery_intrinsic_is_finite_vec3(SilkVec3 value)
{
	return isfinite(value.x) && isfinite(value.y) && isfinite(value.z);
}

static uint32_t silk_hosiery_intrinsic_float_bits(float value)
{
	uint32_t bits;
	memcpy(&bits, &value, sizeof(bits));
	return bits;
}

static uint64_t silk_hosiery_intrinsic_hash_byte(uint64_t hash, unsigned char value)
{
	return (hash ^ (uint64_t)value) * UINT64_C(1099511628211);
}

static uint64_t silk_hosiery_intrinsic_hash_u32(uint64_t hash, uint32_t value)
{
	unsigned int byte_index;
	for (byte_index = 0u; byte_index < 4u; ++byte_index)
	{
		hash = silk_hosiery_intrinsic_hash_byte(
			hash, (unsigned char)(value >> (byte_index * 8u)));
	}
	return hash;
}

static uint64_t silk_hosiery_intrinsic_hash_u64(uint64_t hash, uint64_t value)
{
	unsigned int byte_index;
	for (byte_index = 0u; byte_index < 8u; ++byte_index)
	{
		hash = silk_hosiery_intrinsic_hash_byte(
			hash, (unsigned char)(value >> (byte_index * 8u)));
	}
	return hash;
}

static uint64_t silk_hosiery_intrinsic_hash_float(uint64_t hash, float value)
{
	return silk_hosiery_intrinsic_hash_u32(
		hash, silk_hosiery_intrinsic_float_bits(value));
}

static int silk_hosiery_intrinsic_size_to_u32(size_t value, uint32_t *result)
{
	if (result == NULL || value > (size_t)UINT32_MAX)
	{
		return 0;
	}
	*result = (uint32_t)value;
	return 1;
}

static int silk_hosiery_intrinsic_is_empty(const SilkHosieryIntrinsicRest *rest)
{
	return rest != NULL && rest->initialized == 0 &&
		rest->vertices[0] == NULL && rest->vertices[1] == NULL &&
		rest->indices[0] == NULL && rest->indices[1] == NULL &&
		rest->elements[0] == NULL && rest->elements[1] == NULL &&
		rest->rise_nodes == NULL && rest->rise_copies == NULL &&
		rest->rise_adjacent_ids == NULL && rest->rise_faces == NULL;
}

static void silk_hosiery_intrinsic_diagnostic_reset_element_values(
	SilkHosieryIntrinsicDiagnostic *diagnostic)
{
	size_t vertex_index;
	size_t axis;

	if (diagnostic == NULL)
	{
		return;
	}
	diagnostic->uv_du1 = NAN;
	diagnostic->uv_dv1 = NAN;
	diagnostic->uv_du2 = NAN;
	diagnostic->uv_dv2 = NAN;
	diagnostic->uv_determinant = NAN;
	diagnostic->support_triangle_area = NAN;
	diagnostic->support_triangle_quality = NAN;
	diagnostic->support_edge_lengths[0] = NAN;
	diagnostic->support_edge_lengths[1] = NAN;
	diagnostic->support_edge_lengths[2] = NAN;
	diagnostic->centroid_y = NAN;
	diagnostic->body_metric_uu = NAN;
	diagnostic->body_metric_uv = NAN;
	diagnostic->body_metric_vv = NAN;
	diagnostic->body_metric_determinant = NAN;
	diagnostic->body_metric_relative_determinant = NAN;
	diagnostic->zone_lower = NAN;
	diagnostic->zone_upper = NAN;
	diagnostic->zone_blend = NAN;
	diagnostic->lambda_course = NAN;
	diagnostic->lambda_wale = NAN;
	diagnostic->rest_metric_uu = NAN;
	diagnostic->rest_metric_uv = NAN;
	diagnostic->rest_metric_vv = NAN;
	diagnostic->rest_metric_determinant = NAN;
	diagnostic->rest_area = NAN;
	for (vertex_index = 0u; vertex_index < 3u; ++vertex_index)
	{
		diagnostic->vertex_indices[vertex_index] = UINT32_MAX;
		for (axis = 0u; axis < 3u; ++axis)
		{
			diagnostic->vertex_positions[vertex_index][axis] = NAN;
		}
		for (axis = 0u; axis < 2u; ++axis)
		{
			diagnostic->vertex_uvs[vertex_index][axis] = NAN;
		}
	}
}

void silk_hosiery_intrinsic_diagnostic_reset(SilkHosieryIntrinsicDiagnostic *diagnostic)
{
	if (diagnostic == NULL)
	{
		return;
	}
	memset(diagnostic, 0, sizeof(*diagnostic));
	diagnostic->chart_index = UINT32_MAX;
	diagnostic->item_index = UINT64_MAX;
	silk_hosiery_intrinsic_diagnostic_reset_element_values(diagnostic);
}

static void silk_hosiery_intrinsic_diagnostic_set_failure(
	SilkHosieryIntrinsicDiagnostic *diagnostic,
	SilkHosieryIntrinsicFailureCode code,
	uint32_t chart_index,
	uint64_t item_index)
{
	if (diagnostic == NULL)
	{
		return;
	}
	diagnostic->code = code;
	diagnostic->chart_index = chart_index;
	diagnostic->item_index = item_index;
}

const char *silk_hosiery_intrinsic_failure_name(SilkHosieryIntrinsicFailureCode code)
{
	switch (code)
	{
	case SILK_HOSIERY_INTRINSIC_FAILURE_NONE:
		return "none";
	case SILK_HOSIERY_INTRINSIC_FAILURE_INVALID_ARGUMENT:
		return "invalid-argument";
	case SILK_HOSIERY_INTRINSIC_FAILURE_DESTINATION_NOT_EMPTY:
		return "destination-not-empty";
	case SILK_HOSIERY_INTRINSIC_FAILURE_MESH_METADATA_INVALID:
		return "mesh-metadata-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_RISE_GRAPH_METADATA_INVALID:
		return "rise-graph-metadata-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_COUNT_OVERFLOW:
		return "count-overflow";
	case SILK_HOSIERY_INTRINSIC_FAILURE_ALLOCATION:
		return "allocation-failed";
	case SILK_HOSIERY_INTRINSIC_FAILURE_VERTEX_POSITION_NONFINITE:
		return "vertex-position-nonfinite";
	case SILK_HOSIERY_INTRINSIC_FAILURE_VERTEX_UV_NONFINITE:
		return "vertex-uv-nonfinite";
	case SILK_HOSIERY_INTRINSIC_FAILURE_VERTEX_UV_OUT_OF_RANGE:
		return "vertex-uv-out-of-range";
	case SILK_HOSIERY_INTRINSIC_FAILURE_VERTEX_RISE_ID_INVALID:
		return "vertex-rise-id-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_INDEX_OUT_OF_RANGE:
		return "index-out-of-range";
	case SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_INPUT_INVALID:
		return "element-input-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_INDEX_OUT_OF_RANGE:
		return "element-index-out-of-range";
	case SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_POSITION_NONFINITE:
		return "element-position-nonfinite";
	case SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_UV_NONFINITE:
		return "element-uv-nonfinite";
	case SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_UV_DEGENERATE:
		return "element-uv-degenerate";
	case SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_TANGENT_NONFINITE:
		return "element-tangent-nonfinite";
	case SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_BODY_METRIC_INVALID:
		return "element-body-metric-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_ZONE_SAMPLE_INVALID:
		return "element-zone-sample-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_REST_METRIC_INVALID:
		return "element-rest-metric-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_REST_AREA_INVALID:
		return "element-rest-area-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_REST_TANGENT_NONFINITE:
		return "element-rest-tangent-nonfinite";
	case SILK_HOSIERY_INTRINSIC_FAILURE_RISE_NODE_INVALID:
		return "rise-node-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_RISE_COPY_INVALID:
		return "rise-copy-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_RISE_ADJACENCY_INVALID:
		return "rise-adjacency-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_RISE_FACE_INVALID:
		return "rise-face-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_FINAL_VALIDATION_FAILED:
		return "final-validation-failed";
	case SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_METADATA_INVALID:
		return "validation-metadata-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_ZONE_INVALID:
		return "validation-zone-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_CHART_METADATA_INVALID:
		return "validation-chart-metadata-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_VERTEX_INVALID:
		return "validation-vertex-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_INDEX_INVALID:
		return "validation-index-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_ELEMENT_VERTEX_MISMATCH:
		return "validation-element-vertex-mismatch";
	case SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_ELEMENT_FIELD_INVALID:
		return "validation-element-field-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_ELEMENT_METRIC_INVALID:
		return "validation-element-metric-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_RISE_NODE_INVALID:
		return "validation-rise-node-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_RISE_COPY_INVALID:
		return "validation-rise-copy-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_RISE_ADJACENCY_INVALID:
		return "validation-rise-adjacency-invalid";
	case SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_BODY_METRIC_NOT_POSITIVE_DEFINITE:
		return "element-body-metric-not-positive-definite";
	case SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_RISE_FACE_INVALID:
		return "validation-rise-face-invalid";
	default:
		return "unknown";
	}
}

static const SilkHosieryZonePrior silk_hosiery_intrinsic_default_zones[
	SILK_HOSIERY_INTRINSIC_ZONE_COUNT] = {
	{0.22f, 1.04f, 1.12f, 1.02f, 1.08f,
		SILK_HOSIERY_PROVENANCE_GEOMETRY_DERIVED, SILK_HOSIERY_PROVENANCE_VISUAL_PRIOR},
	{0.87f, 1.10f, 1.22f, 1.03f, 1.12f,
		SILK_HOSIERY_PROVENANCE_GEOMETRY_DERIVED, SILK_HOSIERY_PROVENANCE_VISUAL_PRIOR},
	{1.62f, 1.07f, 1.17f, 1.03f, 1.10f,
		SILK_HOSIERY_PROVENANCE_GEOMETRY_DERIVED, SILK_HOSIERY_PROVENANCE_VISUAL_PRIOR},
	{2.26f, 1.10f, 1.22f, 1.05f, 1.15f,
		SILK_HOSIERY_PROVENANCE_GEOMETRY_DERIVED, SILK_HOSIERY_PROVENANCE_VISUAL_PRIOR},
	{3.55f, 1.16f, 1.30f, 1.10f, 1.24f,
		SILK_HOSIERY_PROVENANCE_GEOMETRY_DERIVED, SILK_HOSIERY_PROVENANCE_VISUAL_PRIOR},
	{3.92f, 1.18f, 1.32f, 1.05f, 1.16f,
		SILK_HOSIERY_PROVENANCE_GEOMETRY_DERIVED, SILK_HOSIERY_PROVENANCE_VISUAL_PRIOR}
};

static int silk_hosiery_intrinsic_sample_zone(
	const SilkHosieryZonePrior zones[SILK_HOSIERY_INTRINSIC_ZONE_COUNT],
	double y,
	uint32_t *zone_lower,
	uint32_t *zone_upper,
	float *zone_blend,
	float *lambda_course,
	float *lambda_wale)
{
	uint32_t lower = 0u;
	uint32_t upper = 0u;
	double blend = 0.0;
	double course_min;
	double course_max;
	double wale_min;
	double wale_max;
	double course_value;
	double wale_value;

	if (zones == NULL || zone_lower == NULL || zone_upper == NULL ||
		zone_blend == NULL || lambda_course == NULL || lambda_wale == NULL ||
		!isfinite(y))
	{
		return 0;
	}

	if (y <= (double)zones[0].anchor_y)
	{
		lower = 0u;
		upper = 0u;
	}
	else if (y >= (double)zones[SILK_HOSIERY_INTRINSIC_ZONE_COUNT - 1u].anchor_y)
	{
		lower = SILK_HOSIERY_INTRINSIC_ZONE_COUNT - 1u;
		upper = lower;
	}
	else
	{
		while (upper + 1u < SILK_HOSIERY_INTRINSIC_ZONE_COUNT &&
			y > (double)zones[upper + 1u].anchor_y)
		{
			++upper;
		}
		lower = upper;
		upper = lower + 1u;
		blend = (y - (double)zones[lower].anchor_y) /
			((double)zones[upper].anchor_y - (double)zones[lower].anchor_y);
	}

	course_min = (double)zones[lower].lambda_course_min +
		((double)zones[upper].lambda_course_min - (double)zones[lower].lambda_course_min) * blend;
	course_max = (double)zones[lower].lambda_course_max +
		((double)zones[upper].lambda_course_max - (double)zones[lower].lambda_course_max) * blend;
	wale_min = (double)zones[lower].lambda_wale_min +
		((double)zones[upper].lambda_wale_min - (double)zones[lower].lambda_wale_min) * blend;
	wale_max = (double)zones[lower].lambda_wale_max +
		((double)zones[upper].lambda_wale_max - (double)zones[lower].lambda_wale_max) * blend;
	course_value = 0.5 * (course_min + course_max);
	wale_value = 0.5 * (wale_min + wale_max);

	if (!isfinite(blend) || !isfinite(course_value) || !isfinite(wale_value) ||
		blend < 0.0 || blend > 1.0 || course_value <= 0.0 || wale_value <= 0.0 ||
		course_value > (double)FLT_MAX || wale_value > (double)FLT_MAX)
	{
		return 0;
	}

	*zone_lower = lower;
	*zone_upper = upper;
	*zone_blend = (float)blend;
	*lambda_course = (float)course_value;
	*lambda_wale = (float)wale_value;
	return 1;
}

static int silk_hosiery_intrinsic_build_element(
	const SilkStockingMesh *mesh,
	const SilkHosieryZonePrior zones[SILK_HOSIERY_INTRINSIC_ZONE_COUNT],
	size_t index_offset,
	uint32_t chart_index,
	uint64_t element_index,
	SilkHosieryIntrinsicElement *result,
	SilkHosieryIntrinsicDiagnostic *diagnostic)
{
	uint32_t index_a;
	uint32_t index_b;
	uint32_t index_c;
	SilkVec3 point_a;
	SilkVec3 point_b;
	SilkVec3 point_c;
	double du1;
	double dv1;
	double du2;
	double dv2;
	double determinant_uv;
	double edge1[3];
	double edge2[3];
	double tangent_u[3];
	double tangent_v[3];
	double guu;
	double guv;
	double gvv;
	double body_metric_determinant;
	double body_metric_relative_determinant;
	double metric_uu;
	double metric_uv;
	double metric_vv;
	double determinant_metric;
	double rest_area;
	double centroid_y;
	SilkHosieryIntrinsicElement element = {0};
	size_t axis;

	silk_hosiery_intrinsic_diagnostic_reset_element_values(diagnostic);
	if (diagnostic != NULL)
	{
		diagnostic->chart_index = chart_index;
		diagnostic->item_index = element_index;
	}
	if (mesh == NULL || zones == NULL || result == NULL ||
		mesh->indices == NULL || mesh->rest_positions == NULL || mesh->uvs == NULL ||
		index_offset > mesh->index_count || mesh->index_count - index_offset < 3u)
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_INPUT_INVALID,
			chart_index, element_index);
		return 0;
	}

	index_a = mesh->indices[index_offset];
	index_b = mesh->indices[index_offset + 1u];
	index_c = mesh->indices[index_offset + 2u];
	if (diagnostic != NULL)
	{
		diagnostic->vertex_indices[0] = index_a;
		diagnostic->vertex_indices[1] = index_b;
		diagnostic->vertex_indices[2] = index_c;
	}
	if ((size_t)index_a >= mesh->vertex_count ||
		(size_t)index_b >= mesh->vertex_count ||
		(size_t)index_c >= mesh->vertex_count)
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_INDEX_OUT_OF_RANGE,
			chart_index, element_index);
		return 0;
	}

	point_a = mesh->rest_positions[index_a];
	point_b = mesh->rest_positions[index_b];
	point_c = mesh->rest_positions[index_c];
	if (diagnostic != NULL)
	{
		diagnostic->vertex_positions[0][0] = (double)point_a.x;
		diagnostic->vertex_positions[0][1] = (double)point_a.y;
		diagnostic->vertex_positions[0][2] = (double)point_a.z;
		diagnostic->vertex_positions[1][0] = (double)point_b.x;
		diagnostic->vertex_positions[1][1] = (double)point_b.y;
		diagnostic->vertex_positions[1][2] = (double)point_b.z;
		diagnostic->vertex_positions[2][0] = (double)point_c.x;
		diagnostic->vertex_positions[2][1] = (double)point_c.y;
		diagnostic->vertex_positions[2][2] = (double)point_c.z;
	}
	if (!silk_hosiery_intrinsic_is_finite_vec3(point_a) ||
		!silk_hosiery_intrinsic_is_finite_vec3(point_b) ||
		!silk_hosiery_intrinsic_is_finite_vec3(point_c))
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_POSITION_NONFINITE,
			chart_index, element_index);
		return 0;
	}
	centroid_y = ((double)point_a.y + (double)point_b.y + (double)point_c.y) / 3.0;
	edge1[0] = (double)point_b.x - (double)point_a.x;
	edge1[1] = (double)point_b.y - (double)point_a.y;
	edge1[2] = (double)point_b.z - (double)point_a.z;
	edge2[0] = (double)point_c.x - (double)point_a.x;
	edge2[1] = (double)point_c.y - (double)point_a.y;
	edge2[2] = (double)point_c.z - (double)point_a.z;
	{
		const double edge_bc_x = (double)point_c.x - (double)point_b.x;
		const double edge_bc_y = (double)point_c.y - (double)point_b.y;
		const double edge_bc_z = (double)point_c.z - (double)point_b.z;
		const double cross_x = edge1[1] * edge2[2] - edge1[2] * edge2[1];
		const double cross_y = edge1[2] * edge2[0] - edge1[0] * edge2[2];
		const double cross_z = edge1[0] * edge2[1] - edge1[1] * edge2[0];
		const double edge_ab_length = sqrt(
			edge1[0] * edge1[0] + edge1[1] * edge1[1] + edge1[2] * edge1[2]);
		const double edge_bc_length = sqrt(
			edge_bc_x * edge_bc_x + edge_bc_y * edge_bc_y + edge_bc_z * edge_bc_z);
		const double edge_ca_length = sqrt(
			edge2[0] * edge2[0] + edge2[1] * edge2[1] + edge2[2] * edge2[2]);
		const double cross_length = sqrt(cross_x * cross_x + cross_y * cross_y + cross_z * cross_z);
		const double support_area = 0.5 * cross_length;
		const double edge_square_sum =
			edge_ab_length * edge_ab_length +
			edge_bc_length * edge_bc_length +
			edge_ca_length * edge_ca_length;
		const double support_quality = edge_square_sum > 0.0 ?
			(4.0 * sqrt(3.0) * support_area) / edge_square_sum : 0.0;

		if (diagnostic != NULL)
		{
			diagnostic->centroid_y = centroid_y;
			diagnostic->support_triangle_area = support_area;
			diagnostic->support_triangle_quality = support_quality;
			diagnostic->support_edge_lengths[0] = edge_ab_length;
			diagnostic->support_edge_lengths[1] = edge_bc_length;
			diagnostic->support_edge_lengths[2] = edge_ca_length;
		}
	}

	du1 = (double)mesh->uvs[2u * (size_t)index_b] -
		(double)mesh->uvs[2u * (size_t)index_a];
	dv1 = (double)mesh->uvs[2u * (size_t)index_b + 1u] -
		(double)mesh->uvs[2u * (size_t)index_a + 1u];
	du2 = (double)mesh->uvs[2u * (size_t)index_c] -
		(double)mesh->uvs[2u * (size_t)index_a];
	dv2 = (double)mesh->uvs[2u * (size_t)index_c + 1u] -
		(double)mesh->uvs[2u * (size_t)index_a + 1u];
	if (diagnostic != NULL)
	{
		diagnostic->vertex_uvs[0][0] = (double)mesh->uvs[2u * (size_t)index_a];
		diagnostic->vertex_uvs[0][1] = (double)mesh->uvs[2u * (size_t)index_a + 1u];
		diagnostic->vertex_uvs[1][0] = (double)mesh->uvs[2u * (size_t)index_b];
		diagnostic->vertex_uvs[1][1] = (double)mesh->uvs[2u * (size_t)index_b + 1u];
		diagnostic->vertex_uvs[2][0] = (double)mesh->uvs[2u * (size_t)index_c];
		diagnostic->vertex_uvs[2][1] = (double)mesh->uvs[2u * (size_t)index_c + 1u];
		diagnostic->uv_du1 = du1;
		diagnostic->uv_dv1 = dv1;
		diagnostic->uv_du2 = du2;
		diagnostic->uv_dv2 = dv2;
	}
	if (!isfinite(du1) || !isfinite(dv1) || !isfinite(du2) || !isfinite(dv2))
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_UV_NONFINITE,
			chart_index, element_index);
		return 0;
	}
	determinant_uv = du1 * dv2 - du2 * dv1;
	if (diagnostic != NULL)
	{
		diagnostic->uv_determinant = determinant_uv;
	}
	if (!isfinite(determinant_uv))
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_UV_NONFINITE,
			chart_index, element_index);
		return 0;
	}
	if (fabs(determinant_uv) <= 1.0e-12)
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_UV_DEGENERATE,
			chart_index, element_index);
		return 0;
	}

	for (axis = 0u; axis < 3u; ++axis)
	{
		tangent_u[axis] = (edge1[axis] * dv2 - edge2[axis] * dv1) / determinant_uv;
		tangent_v[axis] = (edge2[axis] * du1 - edge1[axis] * du2) / determinant_uv;
		if (!isfinite(tangent_u[axis]) || !isfinite(tangent_v[axis]))
		{
			silk_hosiery_intrinsic_diagnostic_set_failure(
				diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_TANGENT_NONFINITE,
				chart_index, element_index);
			return 0;
		}
	}

	guu = tangent_u[0] * tangent_u[0] + tangent_u[1] * tangent_u[1] + tangent_u[2] * tangent_u[2];
	guv = tangent_u[0] * tangent_v[0] + tangent_u[1] * tangent_v[1] + tangent_u[2] * tangent_v[2];
	gvv = tangent_v[0] * tangent_v[0] + tangent_v[1] * tangent_v[1] + tangent_v[2] * tangent_v[2];
	if (diagnostic != NULL)
	{
		diagnostic->body_metric_uu = guu;
		diagnostic->body_metric_uv = guv;
		diagnostic->body_metric_vv = gvv;
	}
	if (!isfinite(guu) || !isfinite(guv) || !isfinite(gvv) ||
		guu <= 0.0 || gvv <= 0.0)
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_BODY_METRIC_INVALID,
			chart_index, element_index);
		return 0;
	}
	body_metric_determinant = guu * gvv - guv * guv;
	body_metric_relative_determinant = body_metric_determinant / (guu * gvv);
	if (diagnostic != NULL)
	{
		diagnostic->body_metric_determinant = body_metric_determinant;
		diagnostic->body_metric_relative_determinant = body_metric_relative_determinant;
	}
	/*
	 * A positive diagonal relaxation rescales the two parameter directions but
	 * cannot turn a non-positive-definite body metric into a valid rest metric.
	 * Classify this before the existing rest-metric threshold; no new tolerance
	 * is introduced.
	 */
	if (!isfinite(body_metric_determinant) || body_metric_determinant <= 0.0)
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic,
			SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_BODY_METRIC_NOT_POSITIVE_DEFINITE,
			chart_index, element_index);
		return 0;
	}
	if (!silk_hosiery_intrinsic_sample_zone(
			zones, centroid_y, &element.zone_lower, &element.zone_upper,
			&element.zone_blend, &element.lambda_course, &element.lambda_wale))
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_ZONE_SAMPLE_INVALID,
			chart_index, element_index);
		return 0;
	}

	if (diagnostic != NULL)
	{
		diagnostic->zone_lower = (double)element.zone_lower;
		diagnostic->zone_upper = (double)element.zone_upper;
		diagnostic->zone_blend = (double)element.zone_blend;
		diagnostic->lambda_course = (double)element.lambda_course;
		diagnostic->lambda_wale = (double)element.lambda_wale;
	}
	metric_uu = guu / ((double)element.lambda_course * (double)element.lambda_course);
	metric_uv = guv / ((double)element.lambda_course * (double)element.lambda_wale);
	metric_vv = gvv / ((double)element.lambda_wale * (double)element.lambda_wale);
	determinant_metric = metric_uu * metric_vv - metric_uv * metric_uv;
	if (diagnostic != NULL)
	{
		diagnostic->rest_metric_uu = metric_uu;
		diagnostic->rest_metric_uv = metric_uv;
		diagnostic->rest_metric_vv = metric_vv;
		diagnostic->rest_metric_determinant = determinant_metric;
	}
	if (!isfinite(metric_uu) || !isfinite(metric_uv) || !isfinite(metric_vv) ||
		!isfinite(determinant_metric) || determinant_metric <= 1.0e-18 ||
		metric_uu > (double)FLT_MAX || fabs(metric_uv) > (double)FLT_MAX ||
		metric_vv > (double)FLT_MAX)
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_REST_METRIC_INVALID,
			chart_index, element_index);
		return 0;
	}

	rest_area = 0.5 * fabs(determinant_uv) * sqrt(determinant_metric);
	if (diagnostic != NULL)
	{
		diagnostic->rest_area = rest_area;
	}
	if (!isfinite(rest_area) || rest_area <= 0.0 || rest_area > (double)FLT_MAX)
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_REST_AREA_INVALID,
			chart_index, element_index);
		return 0;
	}

	element.vertex_indices[0] = index_a;
	element.vertex_indices[1] = index_b;
	element.vertex_indices[2] = index_c;
	element.metric_uu = (float)metric_uu;
	element.metric_uv = (float)metric_uv;
	element.metric_vv = (float)metric_vv;
	element.rest_area = (float)rest_area;
	element.rest_course_tangent.x = (float)(tangent_u[0] / (double)element.lambda_course);
	element.rest_course_tangent.y = (float)(tangent_u[1] / (double)element.lambda_course);
	element.rest_course_tangent.z = (float)(tangent_u[2] / (double)element.lambda_course);
	element.rest_wale_tangent.x = (float)(tangent_v[0] / (double)element.lambda_wale);
	element.rest_wale_tangent.y = (float)(tangent_v[1] / (double)element.lambda_wale);
	element.rest_wale_tangent.z = (float)(tangent_v[2] / (double)element.lambda_wale);
	if (!silk_hosiery_intrinsic_is_finite_vec3(element.rest_course_tangent) ||
		!silk_hosiery_intrinsic_is_finite_vec3(element.rest_wale_tangent))
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_REST_TANGENT_NONFINITE,
			chart_index, element_index);
		return 0;
	}

	*result = element;
	return 1;
}

static uint64_t silk_hosiery_intrinsic_hash_preset(
	const SilkHosieryZonePrior zones[SILK_HOSIERY_INTRINSIC_ZONE_COUNT])
{
	uint64_t hash = UINT64_C(14695981039346656037);
	size_t zone_index;
	hash = silk_hosiery_intrinsic_hash_u32(hash, SILK_HOSIERY_INTRINSIC_SCHEMA_VERSION);
	/* U is the provisional course direction; V is the provisional wale direction. */
	hash = silk_hosiery_intrinsic_hash_u32(hash, 1u);
	for (zone_index = 0u; zone_index < SILK_HOSIERY_INTRINSIC_ZONE_COUNT; ++zone_index)
	{
		const SilkHosieryZonePrior *zone = &zones[zone_index];
		hash = silk_hosiery_intrinsic_hash_float(hash, zone->anchor_y);
		hash = silk_hosiery_intrinsic_hash_float(hash, zone->lambda_course_min);
		hash = silk_hosiery_intrinsic_hash_float(hash, zone->lambda_course_max);
		hash = silk_hosiery_intrinsic_hash_float(hash, zone->lambda_wale_min);
		hash = silk_hosiery_intrinsic_hash_float(hash, zone->lambda_wale_max);
		hash = silk_hosiery_intrinsic_hash_u32(hash, zone->anchor_provenance);
		hash = silk_hosiery_intrinsic_hash_u32(hash, zone->fit_provenance);
	}
	return hash;
}

static uint64_t silk_hosiery_intrinsic_hash_geometry(
	const SilkStockingMesh meshes[2],
	const SilkRiseStitchGraph *graph)
{
	uint64_t hash = UINT64_C(14695981039346656037);
	size_t chart_index;
	size_t value_index;
	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		const SilkStockingMesh *mesh = &meshes[chart_index];
		const uint32_t *rise_ids = chart_index == 0u ? graph->left_rise_ids : graph->right_rise_ids;
		hash = silk_hosiery_intrinsic_hash_u64(hash, (uint64_t)mesh->vertex_count);
		hash = silk_hosiery_intrinsic_hash_u64(hash, (uint64_t)mesh->index_count);
		for (value_index = 0u; value_index < mesh->vertex_count; ++value_index)
		{
			SilkVec3 point = mesh->rest_positions[value_index];
			hash = silk_hosiery_intrinsic_hash_float(hash, point.x);
			hash = silk_hosiery_intrinsic_hash_float(hash, point.y);
			hash = silk_hosiery_intrinsic_hash_float(hash, point.z);
			hash = silk_hosiery_intrinsic_hash_float(hash, mesh->uvs[2u * value_index]);
			hash = silk_hosiery_intrinsic_hash_float(hash, mesh->uvs[2u * value_index + 1u]);
			hash = silk_hosiery_intrinsic_hash_u32(hash, rise_ids[value_index]);
		}
		for (value_index = 0u; value_index < mesh->index_count; ++value_index)
		{
			hash = silk_hosiery_intrinsic_hash_u32(hash, mesh->indices[value_index]);
		}
	}
	hash = silk_hosiery_intrinsic_hash_u64(hash, (uint64_t)graph->node_count);
	hash = silk_hosiery_intrinsic_hash_u64(hash, (uint64_t)graph->copy_count);
	hash = silk_hosiery_intrinsic_hash_u64(hash, (uint64_t)graph->adjacent_count);
	hash = silk_hosiery_intrinsic_hash_u64(hash, (uint64_t)graph->face_count);
	for (value_index = 0u; value_index < graph->node_count; ++value_index)
	{
		const SilkRiseStitchNode *node = &graph->nodes[value_index];
		hash = silk_hosiery_intrinsic_hash_float(hash, node->rest_position.x);
		hash = silk_hosiery_intrinsic_hash_float(hash, node->rest_position.y);
		hash = silk_hosiery_intrinsic_hash_float(hash, node->rest_position.z);
		hash = silk_hosiery_intrinsic_hash_u64(hash, (uint64_t)node->copy_offset);
		hash = silk_hosiery_intrinsic_hash_u64(hash, (uint64_t)node->copy_count);
		hash = silk_hosiery_intrinsic_hash_u64(hash, (uint64_t)node->adjacent_offset);
		hash = silk_hosiery_intrinsic_hash_u64(hash, (uint64_t)node->adjacent_count);
		hash = silk_hosiery_intrinsic_hash_u64(hash, (uint64_t)node->face_offset);
		hash = silk_hosiery_intrinsic_hash_u64(hash, (uint64_t)node->face_count);
	}
	for (value_index = 0u; value_index < graph->copy_count; ++value_index)
	{
		hash = silk_hosiery_intrinsic_hash_u32(hash, graph->copies[value_index].chart_index);
		hash = silk_hosiery_intrinsic_hash_u32(hash, graph->copies[value_index].vertex_index);
	}
	for (value_index = 0u; value_index < graph->adjacent_count; ++value_index)
	{
		hash = silk_hosiery_intrinsic_hash_u32(hash, graph->adjacent_ids[value_index]);
	}
	for (value_index = 0u; value_index < graph->face_count; ++value_index)
	{
		hash = silk_hosiery_intrinsic_hash_u32(hash, graph->faces[value_index].chart_index);
		hash = silk_hosiery_intrinsic_hash_u64(hash, (uint64_t)graph->faces[value_index].index_offset);
	}
	return hash;
}

int silk_hosiery_intrinsic_validate_ex(
	const SilkHosieryIntrinsicRest *rest,
	SilkHosieryIntrinsicDiagnostic *diagnostic)
{
	size_t chart_index;
	size_t zone_index;
	size_t node_index;

	silk_hosiery_intrinsic_diagnostic_reset(diagnostic);
	if (rest == NULL || rest->initialized != 1 ||
		rest->geometry_hash == 0u || rest->preset_hash == 0u ||
		rest->rise_node_count == 0u || rest->rise_copy_count == 0u ||
		rest->rise_adjacent_count == 0u || rest->rise_face_count == 0u ||
		rest->rise_nodes == NULL || rest->rise_copies == NULL ||
		rest->rise_adjacent_ids == NULL || rest->rise_faces == NULL)
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_METADATA_INVALID,
			UINT32_MAX, UINT64_MAX);
		return 0;
	}

	for (zone_index = 0u; zone_index < SILK_HOSIERY_INTRINSIC_ZONE_COUNT; ++zone_index)
	{
		const SilkHosieryZonePrior *zone = &rest->zones[zone_index];
		if (!isfinite(zone->anchor_y) ||
			!isfinite(zone->lambda_course_min) || !isfinite(zone->lambda_course_max) ||
			!isfinite(zone->lambda_wale_min) || !isfinite(zone->lambda_wale_max) ||
			zone->lambda_course_min <= 0.0f ||
			zone->lambda_course_max < zone->lambda_course_min ||
			zone->lambda_wale_min <= 0.0f ||
			zone->lambda_wale_max < zone->lambda_wale_min ||
			zone->anchor_provenance != SILK_HOSIERY_PROVENANCE_GEOMETRY_DERIVED ||
			zone->fit_provenance != SILK_HOSIERY_PROVENANCE_VISUAL_PRIOR ||
			(zone_index > 0u && zone->anchor_y <= rest->zones[zone_index - 1u].anchor_y))
		{
			silk_hosiery_intrinsic_diagnostic_set_failure(
				diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_ZONE_INVALID,
				UINT32_MAX, (uint64_t)zone_index);
			return 0;
		}
	}

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		size_t vertex_index;
		size_t index_offset;
		if (rest->vertex_count[chart_index] == 0u || rest->index_count[chart_index] == 0u ||
			rest->index_count[chart_index] % 3u != 0u ||
			rest->element_count[chart_index] != rest->index_count[chart_index] / 3u ||
			rest->vertices[chart_index] == NULL || rest->indices[chart_index] == NULL ||
			rest->elements[chart_index] == NULL)
		{
			silk_hosiery_intrinsic_diagnostic_set_failure(
				diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_CHART_METADATA_INVALID,
				(uint32_t)chart_index, UINT64_MAX);
			return 0;
		}
		for (vertex_index = 0u; vertex_index < rest->vertex_count[chart_index]; ++vertex_index)
		{
			const SilkHosieryIntrinsicVertex *vertex = &rest->vertices[chart_index][vertex_index];
			if (!isfinite(vertex->u) || !isfinite(vertex->v) ||
				vertex->u < 0.0f || vertex->u > 1.0f ||
				vertex->v < 0.0f || vertex->v > 1.0f ||
				(vertex->rise_id != UINT32_MAX && vertex->rise_id >= rest->rise_node_count))
			{
				silk_hosiery_intrinsic_diagnostic_set_failure(
					diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_VERTEX_INVALID,
					(uint32_t)chart_index, (uint64_t)vertex_index);
				return 0;
			}
		}
		for (index_offset = 0u; index_offset < rest->index_count[chart_index]; ++index_offset)
		{
			if (rest->indices[chart_index][index_offset] >= rest->vertex_count[chart_index])
			{
				silk_hosiery_intrinsic_diagnostic_set_failure(
					diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_INDEX_INVALID,
					(uint32_t)chart_index, (uint64_t)index_offset);
				return 0;
			}
		}
		for (index_offset = 0u; index_offset < rest->element_count[chart_index]; ++index_offset)
		{
			const SilkHosieryIntrinsicElement *element = &rest->elements[chart_index][index_offset];
			double determinant_metric;
			double determinant_uv;
			double course_min;
			double course_max;
			double wale_min;
			double wale_max;
			double expected_course;
			double expected_wale;
			double expected_area;
			double course_uu;
			double course_wale;
			double wale_vv;
			SilkVec3 course = element->rest_course_tangent;
			SilkVec3 wale = element->rest_wale_tangent;
			size_t corner;
			if (diagnostic != NULL)
			{
				diagnostic->vertex_indices[0] = element->vertex_indices[0];
				diagnostic->vertex_indices[1] = element->vertex_indices[1];
				diagnostic->vertex_indices[2] = element->vertex_indices[2];
				diagnostic->rest_metric_uu = (double)element->metric_uu;
				diagnostic->rest_metric_uv = (double)element->metric_uv;
				diagnostic->rest_metric_vv = (double)element->metric_vv;
				diagnostic->rest_area = (double)element->rest_area;
			}
			for (corner = 0u; corner < 3u; ++corner)
			{
				if (element->vertex_indices[corner] !=
					rest->indices[chart_index][index_offset * 3u + corner])
				{
					silk_hosiery_intrinsic_diagnostic_set_failure(
						diagnostic,
						SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_ELEMENT_VERTEX_MISMATCH,
						(uint32_t)chart_index, (uint64_t)index_offset);
					return 0;
				}
			}
			if (element->zone_lower >= SILK_HOSIERY_INTRINSIC_ZONE_COUNT ||
				element->zone_upper >= SILK_HOSIERY_INTRINSIC_ZONE_COUNT ||
				element->zone_upper < element->zone_lower ||
				element->zone_upper > element->zone_lower + 1u ||
				!isfinite(element->zone_blend) || element->zone_blend < 0.0f || element->zone_blend > 1.0f ||
				(element->zone_lower == element->zone_upper && element->zone_blend != 0.0f) ||
				!isfinite(element->lambda_course) || element->lambda_course <= 0.0f ||
				!isfinite(element->lambda_wale) || element->lambda_wale <= 0.0f ||
				!isfinite(element->metric_uu) || element->metric_uu <= 0.0f ||
				!isfinite(element->metric_uv) ||
				!isfinite(element->metric_vv) || element->metric_vv <= 0.0f ||
				!isfinite(element->rest_area) || element->rest_area <= 0.0f ||
				!silk_hosiery_intrinsic_is_finite_vec3(course) ||
				!silk_hosiery_intrinsic_is_finite_vec3(wale))
			{
				silk_hosiery_intrinsic_diagnostic_set_failure(
					diagnostic,
					SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_ELEMENT_FIELD_INVALID,
					(uint32_t)chart_index, (uint64_t)index_offset);
				return 0;
			}
			determinant_metric = (double)element->metric_uu * (double)element->metric_vv -
				(double)element->metric_uv * (double)element->metric_uv;
			{
				const SilkHosieryIntrinsicVertex *a = &rest->vertices[chart_index][element->vertex_indices[0]];
				const SilkHosieryIntrinsicVertex *b = &rest->vertices[chart_index][element->vertex_indices[1]];
				const SilkHosieryIntrinsicVertex *c = &rest->vertices[chart_index][element->vertex_indices[2]];
				double du1 = (double)b->u - (double)a->u;
				double dv1 = (double)b->v - (double)a->v;
				double du2 = (double)c->u - (double)a->u;
				double dv2 = (double)c->v - (double)a->v;
				double blend = (double)element->zone_blend;
				const SilkHosieryZonePrior *lower = &rest->zones[element->zone_lower];
				const SilkHosieryZonePrior *upper = &rest->zones[element->zone_upper];
				determinant_uv = du1 * dv2 - du2 * dv1;
				course_min = (double)lower->lambda_course_min +
					((double)upper->lambda_course_min - (double)lower->lambda_course_min) * blend;
				course_max = (double)lower->lambda_course_max +
					((double)upper->lambda_course_max - (double)lower->lambda_course_max) * blend;
				wale_min = (double)lower->lambda_wale_min +
					((double)upper->lambda_wale_min - (double)lower->lambda_wale_min) * blend;
				wale_max = (double)lower->lambda_wale_max +
					((double)upper->lambda_wale_max - (double)lower->lambda_wale_max) * blend;
				expected_course = 0.5 * (course_min + course_max);
				expected_wale = 0.5 * (wale_min + wale_max);
				expected_area = 0.5 * fabs(determinant_uv) * sqrt(determinant_metric);
				course_uu = (double)course.x * course.x + (double)course.y * course.y + (double)course.z * course.z;
				course_wale = (double)course.x * wale.x + (double)course.y * wale.y + (double)course.z * wale.z;
				wale_vv = (double)wale.x * wale.x + (double)wale.y * wale.y + (double)wale.z * wale.z;
			}
			if (!isfinite(determinant_metric) || determinant_metric <= 0.0 ||
				!isfinite(determinant_uv) || fabs(determinant_uv) <= 1.0e-12 ||
				fabs((double)element->lambda_course - expected_course) > 1.0e-5 * fmax(1.0, expected_course) ||
				fabs((double)element->lambda_wale - expected_wale) > 1.0e-5 * fmax(1.0, expected_wale) ||
				fabs(course_uu - (double)element->metric_uu) > 2.0e-4 * fmax(1.0, course_uu) ||
				fabs(course_wale - (double)element->metric_uv) > 2.0e-4 * fmax(1.0, fabs(course_wale)) ||
				fabs(wale_vv - (double)element->metric_vv) > 2.0e-4 * fmax(1.0, wale_vv) ||
				fabs(expected_area - (double)element->rest_area) > 2.0e-4 * fmax(1.0, expected_area))
			{
				if (diagnostic != NULL)
				{
					diagnostic->uv_determinant = determinant_uv;
					diagnostic->rest_metric_uu = (double)element->metric_uu;
					diagnostic->rest_metric_uv = (double)element->metric_uv;
					diagnostic->rest_metric_vv = (double)element->metric_vv;
					diagnostic->rest_metric_determinant = determinant_metric;
					diagnostic->rest_area = (double)element->rest_area;
				}
				silk_hosiery_intrinsic_diagnostic_set_failure(
					diagnostic,
					SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_ELEMENT_METRIC_INVALID,
					(uint32_t)chart_index, (uint64_t)index_offset);
				return 0;
			}
		}
	}

	for (node_index = 0u; node_index < rest->rise_node_count; ++node_index)
	{
		const SilkHosieryIntrinsicNode *node = &rest->rise_nodes[node_index];
		size_t copy_index;
		size_t adjacent_index;
		size_t face_index;
		if (!silk_hosiery_intrinsic_is_finite_vec3(node->support_position) ||
			node->copy_count == 0u ||
			node->copy_offset > rest->rise_copy_count ||
			node->copy_count > rest->rise_copy_count - node->copy_offset ||
			node->adjacent_offset > rest->rise_adjacent_count ||
			node->adjacent_count > rest->rise_adjacent_count - node->adjacent_offset ||
			node->face_offset > rest->rise_face_count ||
			node->face_count > rest->rise_face_count - node->face_offset)
		{
			silk_hosiery_intrinsic_diagnostic_set_failure(
				diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_RISE_NODE_INVALID,
				UINT32_MAX, (uint64_t)node_index);
			return 0;
		}
		for (copy_index = node->copy_offset; copy_index < (size_t)node->copy_offset + node->copy_count; ++copy_index)
		{
			const SilkHosieryIntrinsicCopy *copy = &rest->rise_copies[copy_index];
			if (copy->chart_index > 1u || copy->vertex_index >= rest->vertex_count[copy->chart_index] ||
				rest->vertices[copy->chart_index][copy->vertex_index].rise_id != node_index)
			{
				silk_hosiery_intrinsic_diagnostic_set_failure(
					diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_RISE_COPY_INVALID,
					copy->chart_index, (uint64_t)copy_index);
				return 0;
			}
		}
		for (adjacent_index = node->adjacent_offset;
			adjacent_index < (size_t)node->adjacent_offset + node->adjacent_count;
			++adjacent_index)
		{
			if (rest->rise_adjacent_ids[adjacent_index] >= rest->rise_node_count)
			{
				silk_hosiery_intrinsic_diagnostic_set_failure(
					diagnostic,
					SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_RISE_ADJACENCY_INVALID,
					UINT32_MAX, (uint64_t)adjacent_index);
				return 0;
			}
		}
		for (face_index = node->face_offset;
			face_index < (size_t)node->face_offset + node->face_count;
			++face_index)
		{
			const SilkHosieryIntrinsicFace *face = &rest->rise_faces[face_index];
			if (face->chart_index > 1u || face->index_offset > rest->index_count[face->chart_index] ||
				rest->index_count[face->chart_index] - face->index_offset < 3u ||
				face->index_offset % 3u != 0u)
			{
				silk_hosiery_intrinsic_diagnostic_set_failure(
					diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_RISE_FACE_INVALID,
					face->chart_index, (uint64_t)face_index);
				return 0;
			}
		}
	}

	return 1;
}

int silk_hosiery_intrinsic_validate(const SilkHosieryIntrinsicRest *rest)
{
	return silk_hosiery_intrinsic_validate_ex(rest, NULL);
}

void silk_hosiery_intrinsic_destroy(SilkHosieryIntrinsicRest *rest)
{
	if (rest == NULL)
	{
		return;
	}
	free(rest->vertices[0]);
	free(rest->vertices[1]);
	free(rest->indices[0]);
	free(rest->indices[1]);
	free(rest->elements[0]);
	free(rest->elements[1]);
	free(rest->rise_nodes);
	free(rest->rise_copies);
	free(rest->rise_adjacent_ids);
	free(rest->rise_faces);
	memset(rest, 0, sizeof(*rest));
}

int silk_hosiery_intrinsic_build_ex(
	const SilkStockingMesh meshes[2],
	const SilkRiseStitchGraph *rise_graph,
	SilkHosieryIntrinsicRest *result,
	SilkHosieryIntrinsicDiagnostic *diagnostic)
{
	SilkHosieryIntrinsicRest temporary = {0};
	const uint32_t *rise_ids[2];
	size_t chart_index;
	size_t value_index;

	silk_hosiery_intrinsic_diagnostic_reset(diagnostic);
	if (meshes == NULL || rise_graph == NULL || result == NULL)
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_INVALID_ARGUMENT,
			UINT32_MAX, UINT64_MAX);
		return 0;
	}
	if (!silk_hosiery_intrinsic_is_empty(result))
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_DESTINATION_NOT_EMPTY,
			UINT32_MAX, UINT64_MAX);
		return 0;
	}

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		const SilkStockingMesh *mesh = &meshes[chart_index];
		if (mesh->side != (chart_index == 0u ? -1 : 1) ||
			mesh->rest_positions == NULL || mesh->uvs == NULL || mesh->indices == NULL ||
			mesh->vertex_count == 0u || mesh->index_count == 0u ||
			mesh->index_count % 3u != 0u)
		{
			silk_hosiery_intrinsic_diagnostic_set_failure(
				diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_MESH_METADATA_INVALID,
				(uint32_t)chart_index, UINT64_MAX);
			return 0;
		}
	}

	if (rise_graph->left_rise_ids == NULL || rise_graph->right_rise_ids == NULL ||
		rise_graph->nodes == NULL || rise_graph->copies == NULL ||
		rise_graph->adjacent_ids == NULL || rise_graph->faces == NULL ||
		rise_graph->node_count == 0u || rise_graph->copy_count == 0u ||
		rise_graph->adjacent_count == 0u || rise_graph->face_count == 0u ||
		rise_graph->left_vertex_count != meshes[0].vertex_count ||
		rise_graph->right_vertex_count != meshes[1].vertex_count)
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_RISE_GRAPH_METADATA_INVALID,
			UINT32_MAX, UINT64_MAX);
		return 0;
	}

	if (meshes[0].vertex_count > SIZE_MAX / sizeof(SilkHosieryIntrinsicVertex) ||
		meshes[1].vertex_count > SIZE_MAX / sizeof(SilkHosieryIntrinsicVertex) ||
		meshes[0].vertex_count > SIZE_MAX / (2u * sizeof(float)) ||
		meshes[1].vertex_count > SIZE_MAX / (2u * sizeof(float)) ||
		meshes[0].index_count > SIZE_MAX / sizeof(uint32_t) ||
		meshes[1].index_count > SIZE_MAX / sizeof(uint32_t) ||
		(meshes[0].index_count / 3u) > SIZE_MAX / sizeof(SilkHosieryIntrinsicElement) ||
		(meshes[1].index_count / 3u) > SIZE_MAX / sizeof(SilkHosieryIntrinsicElement) ||
		rise_graph->node_count > SIZE_MAX / sizeof(SilkHosieryIntrinsicNode) ||
		rise_graph->copy_count > SIZE_MAX / sizeof(SilkHosieryIntrinsicCopy) ||
		rise_graph->adjacent_count > SIZE_MAX / sizeof(uint32_t) ||
		rise_graph->face_count > SIZE_MAX / sizeof(SilkHosieryIntrinsicFace) ||
		!silk_hosiery_intrinsic_size_to_u32(meshes[0].vertex_count, &temporary.vertex_count[0]) ||
		!silk_hosiery_intrinsic_size_to_u32(meshes[1].vertex_count, &temporary.vertex_count[1]) ||
		!silk_hosiery_intrinsic_size_to_u32(meshes[0].index_count, &temporary.index_count[0]) ||
		!silk_hosiery_intrinsic_size_to_u32(meshes[1].index_count, &temporary.index_count[1]) ||
		!silk_hosiery_intrinsic_size_to_u32(rise_graph->node_count, &temporary.rise_node_count) ||
		!silk_hosiery_intrinsic_size_to_u32(rise_graph->copy_count, &temporary.rise_copy_count) ||
		!silk_hosiery_intrinsic_size_to_u32(rise_graph->adjacent_count, &temporary.rise_adjacent_count) ||
		!silk_hosiery_intrinsic_size_to_u32(rise_graph->face_count, &temporary.rise_face_count))
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_COUNT_OVERFLOW,
			UINT32_MAX, UINT64_MAX);
		return 0;
	}

	rise_ids[0] = rise_graph->left_rise_ids;
	rise_ids[1] = rise_graph->right_rise_ids;
	memcpy(temporary.zones, silk_hosiery_intrinsic_default_zones, sizeof(temporary.zones));

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		const SilkStockingMesh *mesh = &meshes[chart_index];
		temporary.element_count[chart_index] = temporary.index_count[chart_index] / 3u;
		temporary.vertices[chart_index] = (SilkHosieryIntrinsicVertex *)malloc(
			(size_t)temporary.vertex_count[chart_index] * sizeof(*temporary.vertices[chart_index]));
		temporary.indices[chart_index] = (uint32_t *)malloc(
			(size_t)temporary.index_count[chart_index] * sizeof(*temporary.indices[chart_index]));
		temporary.elements[chart_index] = (SilkHosieryIntrinsicElement *)malloc(
			(size_t)temporary.element_count[chart_index] * sizeof(*temporary.elements[chart_index]));
		if (temporary.vertices[chart_index] == NULL || temporary.indices[chart_index] == NULL ||
			temporary.elements[chart_index] == NULL)
		{
			silk_hosiery_intrinsic_diagnostic_set_failure(
				diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_ALLOCATION,
				(uint32_t)chart_index, UINT64_MAX);
			goto failure;
		}
		memcpy(temporary.indices[chart_index], mesh->indices,
			(size_t)temporary.index_count[chart_index] * sizeof(*temporary.indices[chart_index]));
		for (value_index = 0u; value_index < mesh->vertex_count; ++value_index)
		{
			SilkHosieryIntrinsicVertex *vertex = &temporary.vertices[chart_index][value_index];
			SilkVec3 position = mesh->rest_positions[value_index];
			vertex->u = mesh->uvs[2u * value_index];
			vertex->v = mesh->uvs[2u * value_index + 1u];
			vertex->rise_id = rise_ids[chart_index][value_index];
			if (!silk_hosiery_intrinsic_is_finite_vec3(position))
			{
				silk_hosiery_intrinsic_diagnostic_set_failure(
					diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_VERTEX_POSITION_NONFINITE,
					(uint32_t)chart_index, (uint64_t)value_index);
				goto failure;
			}
			if (!isfinite(vertex->u) || !isfinite(vertex->v))
			{
				silk_hosiery_intrinsic_diagnostic_set_failure(
					diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_VERTEX_UV_NONFINITE,
					(uint32_t)chart_index, (uint64_t)value_index);
				goto failure;
			}
			if (vertex->u < 0.0f || vertex->u > 1.0f ||
				vertex->v < 0.0f || vertex->v > 1.0f)
			{
				silk_hosiery_intrinsic_diagnostic_set_failure(
					diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_VERTEX_UV_OUT_OF_RANGE,
					(uint32_t)chart_index, (uint64_t)value_index);
				goto failure;
			}
			if (vertex->rise_id != UINT32_MAX &&
				vertex->rise_id >= temporary.rise_node_count)
			{
				silk_hosiery_intrinsic_diagnostic_set_failure(
					diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_VERTEX_RISE_ID_INVALID,
					(uint32_t)chart_index, (uint64_t)value_index);
				goto failure;
			}
		}
		for (value_index = 0u; value_index < mesh->index_count; ++value_index)
		{
			if ((size_t)mesh->indices[value_index] >= mesh->vertex_count)
			{
				silk_hosiery_intrinsic_diagnostic_set_failure(
					diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_INDEX_OUT_OF_RANGE,
					(uint32_t)chart_index, (uint64_t)value_index);
				goto failure;
			}
		}
		for (value_index = 0u; value_index < temporary.element_count[chart_index]; ++value_index)
		{
			if (!silk_hosiery_intrinsic_build_element(
					mesh, temporary.zones, value_index * 3u,
					(uint32_t)chart_index, (uint64_t)value_index,
					&temporary.elements[chart_index][value_index], diagnostic))
			{
				goto failure;
			}
		}
	}

	temporary.rise_nodes = (SilkHosieryIntrinsicNode *)malloc(
		(size_t)temporary.rise_node_count * sizeof(*temporary.rise_nodes));
	temporary.rise_copies = (SilkHosieryIntrinsicCopy *)malloc(
		(size_t)temporary.rise_copy_count * sizeof(*temporary.rise_copies));
	temporary.rise_adjacent_ids = (uint32_t *)malloc(
		(size_t)temporary.rise_adjacent_count * sizeof(*temporary.rise_adjacent_ids));
	temporary.rise_faces = (SilkHosieryIntrinsicFace *)malloc(
		(size_t)temporary.rise_face_count * sizeof(*temporary.rise_faces));
	if (temporary.rise_nodes == NULL || temporary.rise_copies == NULL ||
		temporary.rise_adjacent_ids == NULL || temporary.rise_faces == NULL)
	{
		silk_hosiery_intrinsic_diagnostic_set_failure(
			diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_ALLOCATION,
			UINT32_MAX, UINT64_MAX);
		goto failure;
	}
	for (value_index = 0u; value_index < rise_graph->node_count; ++value_index)
	{
		const SilkRiseStitchNode *source_node = &rise_graph->nodes[value_index];
		SilkHosieryIntrinsicNode *destination_node = &temporary.rise_nodes[value_index];
		destination_node->support_position = source_node->rest_position;
		if (!silk_hosiery_intrinsic_is_finite_vec3(destination_node->support_position) ||
			!silk_hosiery_intrinsic_size_to_u32(source_node->copy_offset, &destination_node->copy_offset) ||
			!silk_hosiery_intrinsic_size_to_u32(source_node->copy_count, &destination_node->copy_count) ||
			!silk_hosiery_intrinsic_size_to_u32(source_node->adjacent_offset, &destination_node->adjacent_offset) ||
			!silk_hosiery_intrinsic_size_to_u32(source_node->adjacent_count, &destination_node->adjacent_count) ||
			!silk_hosiery_intrinsic_size_to_u32(source_node->face_offset, &destination_node->face_offset) ||
			!silk_hosiery_intrinsic_size_to_u32(source_node->face_count, &destination_node->face_count))
		{
			silk_hosiery_intrinsic_diagnostic_set_failure(
				diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_RISE_NODE_INVALID,
				UINT32_MAX, (uint64_t)value_index);
			goto failure;
		}
	}
	for (value_index = 0u; value_index < rise_graph->copy_count; ++value_index)
	{
		uint32_t chart = rise_graph->copies[value_index].chart_index;
		uint32_t vertex = rise_graph->copies[value_index].vertex_index;
		if (chart > 1u || vertex >= temporary.vertex_count[chart])
		{
			silk_hosiery_intrinsic_diagnostic_set_failure(
				diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_RISE_COPY_INVALID,
				chart, (uint64_t)value_index);
			goto failure;
		}
		temporary.rise_copies[value_index].chart_index = chart;
		temporary.rise_copies[value_index].vertex_index = vertex;
	}
	for (value_index = 0u; value_index < rise_graph->adjacent_count; ++value_index)
	{
		if (rise_graph->adjacent_ids[value_index] >= temporary.rise_node_count)
		{
			silk_hosiery_intrinsic_diagnostic_set_failure(
				diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_RISE_ADJACENCY_INVALID,
				UINT32_MAX, (uint64_t)value_index);
			goto failure;
		}
	}
	memcpy(temporary.rise_adjacent_ids, rise_graph->adjacent_ids,
		(size_t)temporary.rise_adjacent_count * sizeof(*temporary.rise_adjacent_ids));
	for (value_index = 0u; value_index < rise_graph->face_count; ++value_index)
	{
		uint32_t chart = rise_graph->faces[value_index].chart_index;
		size_t index_offset = rise_graph->faces[value_index].index_offset;
		if (chart > 1u || index_offset > meshes[chart].index_count ||
			meshes[chart].index_count - index_offset < 3u || index_offset % 3u != 0u ||
			!silk_hosiery_intrinsic_size_to_u32(
				index_offset, &temporary.rise_faces[value_index].index_offset))
		{
			silk_hosiery_intrinsic_diagnostic_set_failure(
				diagnostic, SILK_HOSIERY_INTRINSIC_FAILURE_RISE_FACE_INVALID,
				chart, (uint64_t)value_index);
			goto failure;
		}
		temporary.rise_faces[value_index].chart_index = chart;
	}

	temporary.geometry_hash = silk_hosiery_intrinsic_hash_geometry(meshes, rise_graph);
	temporary.preset_hash = silk_hosiery_intrinsic_hash_preset(temporary.zones);
	temporary.initialized = 1;
	if (!silk_hosiery_intrinsic_validate_ex(&temporary, diagnostic))
	{
		goto failure;
	}
	*result = temporary;
	silk_hosiery_intrinsic_diagnostic_reset(diagnostic);
	return 1;

failure:
	silk_hosiery_intrinsic_destroy(&temporary);
	return 0;
}

int silk_hosiery_intrinsic_build(
	const SilkStockingMesh meshes[2],
	const SilkRiseStitchGraph *rise_graph,
	SilkHosieryIntrinsicRest *result)
{
	return silk_hosiery_intrinsic_build_ex(meshes, rise_graph, result, NULL);
}

static int silk_hosiery_intrinsic_buffer_reserve(SilkHosieryByteBuffer *buffer, size_t additional)
{
	size_t required;
	size_t capacity;
	unsigned char *data;
	if (buffer == NULL || additional > SIZE_MAX - buffer->size)
	{
		return 0;
	}
	required = buffer->size + additional;
	if (required <= buffer->capacity)
	{
		return 1;
	}
	capacity = buffer->capacity > 0u ? buffer->capacity : 256u;
	while (capacity < required)
	{
		if (capacity > SIZE_MAX / 2u)
		{
			capacity = required;
			break;
		}
		capacity *= 2u;
	}
	data = (unsigned char *)realloc(buffer->data, capacity);
	if (data == NULL)
	{
		return 0;
	}
	buffer->data = data;
	buffer->capacity = capacity;
	return 1;
}

static int silk_hosiery_intrinsic_buffer_bytes(
	SilkHosieryByteBuffer *buffer,
	const void *data,
	size_t size)
{
	if (buffer == NULL || (data == NULL && size != 0u) ||
		!silk_hosiery_intrinsic_buffer_reserve(buffer, size))
	{
		return 0;
	}
	if (size > 0u)
	{
		memcpy(buffer->data + buffer->size, data, size);
		buffer->size += size;
	}
	return 1;
}

static int silk_hosiery_intrinsic_buffer_u32(SilkHosieryByteBuffer *buffer, uint32_t value)
{
	unsigned char bytes[4];
	bytes[0] = (unsigned char)value;
	bytes[1] = (unsigned char)(value >> 8u);
	bytes[2] = (unsigned char)(value >> 16u);
	bytes[3] = (unsigned char)(value >> 24u);
	return silk_hosiery_intrinsic_buffer_bytes(buffer, bytes, sizeof(bytes));
}

static int silk_hosiery_intrinsic_buffer_u64(SilkHosieryByteBuffer *buffer, uint64_t value)
{
	return silk_hosiery_intrinsic_buffer_u32(buffer, (uint32_t)value) &&
		silk_hosiery_intrinsic_buffer_u32(buffer, (uint32_t)(value >> 32u));
}

static int silk_hosiery_intrinsic_buffer_f32(SilkHosieryByteBuffer *buffer, float value)
{
	return silk_hosiery_intrinsic_buffer_u32(buffer, silk_hosiery_intrinsic_float_bits(value));
}

static uint32_t silk_hosiery_intrinsic_crc32(const unsigned char *data, size_t size)
{
	uint32_t crc = UINT32_C(0xffffffff);
	size_t byte_index;
	for (byte_index = 0u; byte_index < size; ++byte_index)
	{
		unsigned int bit_index;
		crc ^= data[byte_index];
		for (bit_index = 0u; bit_index < 8u; ++bit_index)
		{
			uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
			crc = (crc >> 1u) ^ (UINT32_C(0xedb88320) & mask);
		}
	}
	return ~crc;
}

static int silk_hosiery_intrinsic_serialize_payload(
	const SilkHosieryIntrinsicRest *rest,
	SilkHosieryByteBuffer *payload)
{
	size_t zone_index;
	size_t chart_index;
	size_t value_index;
	for (zone_index = 0u; zone_index < SILK_HOSIERY_INTRINSIC_ZONE_COUNT; ++zone_index)
	{
		const SilkHosieryZonePrior *zone = &rest->zones[zone_index];
		if (!silk_hosiery_intrinsic_buffer_f32(payload, zone->anchor_y) ||
			!silk_hosiery_intrinsic_buffer_f32(payload, zone->lambda_course_min) ||
			!silk_hosiery_intrinsic_buffer_f32(payload, zone->lambda_course_max) ||
			!silk_hosiery_intrinsic_buffer_f32(payload, zone->lambda_wale_min) ||
			!silk_hosiery_intrinsic_buffer_f32(payload, zone->lambda_wale_max) ||
			!silk_hosiery_intrinsic_buffer_u32(payload, zone->anchor_provenance) ||
			!silk_hosiery_intrinsic_buffer_u32(payload, zone->fit_provenance))
		{
			return 0;
		}
	}
	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		for (value_index = 0u; value_index < rest->vertex_count[chart_index]; ++value_index)
		{
			const SilkHosieryIntrinsicVertex *vertex = &rest->vertices[chart_index][value_index];
			if (!silk_hosiery_intrinsic_buffer_f32(payload, vertex->u) ||
				!silk_hosiery_intrinsic_buffer_f32(payload, vertex->v) ||
				!silk_hosiery_intrinsic_buffer_u32(payload, vertex->rise_id))
			{
				return 0;
			}
		}
		for (value_index = 0u; value_index < rest->index_count[chart_index]; ++value_index)
		{
			if (!silk_hosiery_intrinsic_buffer_u32(payload, rest->indices[chart_index][value_index]))
			{
				return 0;
			}
		}
	}
	for (value_index = 0u; value_index < rest->rise_node_count; ++value_index)
	{
		const SilkHosieryIntrinsicNode *node = &rest->rise_nodes[value_index];
		if (!silk_hosiery_intrinsic_buffer_f32(payload, node->support_position.x) ||
			!silk_hosiery_intrinsic_buffer_f32(payload, node->support_position.y) ||
			!silk_hosiery_intrinsic_buffer_f32(payload, node->support_position.z) ||
			!silk_hosiery_intrinsic_buffer_u32(payload, node->copy_offset) ||
			!silk_hosiery_intrinsic_buffer_u32(payload, node->copy_count) ||
			!silk_hosiery_intrinsic_buffer_u32(payload, node->adjacent_offset) ||
			!silk_hosiery_intrinsic_buffer_u32(payload, node->adjacent_count) ||
			!silk_hosiery_intrinsic_buffer_u32(payload, node->face_offset) ||
			!silk_hosiery_intrinsic_buffer_u32(payload, node->face_count))
		{
			return 0;
		}
	}
	for (value_index = 0u; value_index < rest->rise_copy_count; ++value_index)
	{
		const SilkHosieryIntrinsicCopy *copy = &rest->rise_copies[value_index];
		if (!silk_hosiery_intrinsic_buffer_u32(payload, copy->chart_index) ||
			!silk_hosiery_intrinsic_buffer_u32(payload, copy->vertex_index))
		{
			return 0;
		}
	}
	for (value_index = 0u; value_index < rest->rise_adjacent_count; ++value_index)
	{
		if (!silk_hosiery_intrinsic_buffer_u32(payload, rest->rise_adjacent_ids[value_index]))
		{
			return 0;
		}
	}
	for (value_index = 0u; value_index < rest->rise_face_count; ++value_index)
	{
		const SilkHosieryIntrinsicFace *face = &rest->rise_faces[value_index];
		if (!silk_hosiery_intrinsic_buffer_u32(payload, face->chart_index) ||
			!silk_hosiery_intrinsic_buffer_u32(payload, face->index_offset))
		{
			return 0;
		}
	}
	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		for (value_index = 0u; value_index < rest->element_count[chart_index]; ++value_index)
		{
			const SilkHosieryIntrinsicElement *element = &rest->elements[chart_index][value_index];
			if (!silk_hosiery_intrinsic_buffer_u32(payload, element->vertex_indices[0]) ||
				!silk_hosiery_intrinsic_buffer_u32(payload, element->vertex_indices[1]) ||
				!silk_hosiery_intrinsic_buffer_u32(payload, element->vertex_indices[2]) ||
				!silk_hosiery_intrinsic_buffer_u32(payload, element->zone_lower) ||
				!silk_hosiery_intrinsic_buffer_u32(payload, element->zone_upper) ||
				!silk_hosiery_intrinsic_buffer_f32(payload, element->zone_blend) ||
				!silk_hosiery_intrinsic_buffer_f32(payload, element->lambda_course) ||
				!silk_hosiery_intrinsic_buffer_f32(payload, element->lambda_wale) ||
				!silk_hosiery_intrinsic_buffer_f32(payload, element->metric_uu) ||
				!silk_hosiery_intrinsic_buffer_f32(payload, element->metric_uv) ||
				!silk_hosiery_intrinsic_buffer_f32(payload, element->metric_vv) ||
				!silk_hosiery_intrinsic_buffer_f32(payload, element->rest_area) ||
				!silk_hosiery_intrinsic_buffer_f32(payload, element->rest_course_tangent.x) ||
				!silk_hosiery_intrinsic_buffer_f32(payload, element->rest_course_tangent.y) ||
				!silk_hosiery_intrinsic_buffer_f32(payload, element->rest_course_tangent.z) ||
				!silk_hosiery_intrinsic_buffer_f32(payload, element->rest_wale_tangent.x) ||
				!silk_hosiery_intrinsic_buffer_f32(payload, element->rest_wale_tangent.y) ||
				!silk_hosiery_intrinsic_buffer_f32(payload, element->rest_wale_tangent.z))
			{
				return 0;
			}
		}
	}
	return 1;
}

static int silk_hosiery_intrinsic_serialize_header(
	const SilkHosieryIntrinsicRest *rest,
	size_t payload_size,
	uint32_t payload_crc32,
	SilkHosieryByteBuffer *header)
{
	if (!silk_hosiery_intrinsic_buffer_bytes(header, silk_hosiery_intrinsic_magic,
			sizeof(silk_hosiery_intrinsic_magic)) ||
		!silk_hosiery_intrinsic_buffer_u32(header, SILK_HOSIERY_INTRINSIC_SCHEMA_VERSION) ||
		!silk_hosiery_intrinsic_buffer_u32(header, SILK_HOSIERY_INTRINSIC_HEADER_SIZE) ||
		!silk_hosiery_intrinsic_buffer_u64(header, (uint64_t)payload_size) ||
		!silk_hosiery_intrinsic_buffer_u64(header, rest->geometry_hash) ||
		!silk_hosiery_intrinsic_buffer_u64(header, rest->preset_hash) ||
		!silk_hosiery_intrinsic_buffer_u32(header, rest->vertex_count[0]) ||
		!silk_hosiery_intrinsic_buffer_u32(header, rest->vertex_count[1]) ||
		!silk_hosiery_intrinsic_buffer_u32(header, rest->index_count[0]) ||
		!silk_hosiery_intrinsic_buffer_u32(header, rest->index_count[1]) ||
		!silk_hosiery_intrinsic_buffer_u32(header, rest->element_count[0]) ||
		!silk_hosiery_intrinsic_buffer_u32(header, rest->element_count[1]) ||
		!silk_hosiery_intrinsic_buffer_u32(header, rest->rise_node_count) ||
		!silk_hosiery_intrinsic_buffer_u32(header, rest->rise_copy_count) ||
		!silk_hosiery_intrinsic_buffer_u32(header, rest->rise_adjacent_count) ||
		!silk_hosiery_intrinsic_buffer_u32(header, rest->rise_face_count) ||
		!silk_hosiery_intrinsic_buffer_u32(header, payload_crc32) ||
		!silk_hosiery_intrinsic_buffer_f32(header, 0.0f) ||
		!silk_hosiery_intrinsic_buffer_u32(header, SILK_HOSIERY_INTRINSIC_REQUIRED_FLAGS))
	{
		return 0;
	}
	return header->size == SILK_HOSIERY_INTRINSIC_HEADER_SIZE;
}

static int silk_hosiery_intrinsic_reader_u32(SilkHosieryByteReader *reader, uint32_t *result)
{
	const unsigned char *bytes;
	if (reader == NULL || result == NULL || reader->offset > reader->size ||
		reader->size - reader->offset < 4u)
	{
		return 0;
	}
	bytes = reader->data + reader->offset;
	*result = (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8u) |
		((uint32_t)bytes[2] << 16u) | ((uint32_t)bytes[3] << 24u);
	reader->offset += 4u;
	return 1;
}

static int silk_hosiery_intrinsic_reader_u64(SilkHosieryByteReader *reader, uint64_t *result)
{
	uint32_t low;
	uint32_t high;
	if (result == NULL || !silk_hosiery_intrinsic_reader_u32(reader, &low) ||
		!silk_hosiery_intrinsic_reader_u32(reader, &high))
	{
		return 0;
	}
	*result = (uint64_t)low | ((uint64_t)high << 32u);
	return 1;
}

static int silk_hosiery_intrinsic_reader_f32(SilkHosieryByteReader *reader, float *result)
{
	uint32_t bits;
	if (result == NULL || !silk_hosiery_intrinsic_reader_u32(reader, &bits))
	{
		return 0;
	}
	memcpy(result, &bits, sizeof(bits));
	return isfinite(*result);
}

static uint64_t silk_hosiery_intrinsic_expected_payload_size(
	const SilkHosieryIntrinsicFileInfo *info)
{
	uint64_t size = (uint64_t)SILK_HOSIERY_INTRINSIC_ZONE_COUNT * UINT64_C(28);
	size_t chart_index;

	if (info == NULL)
	{
		return 0u;
	}
	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		size += (uint64_t)info->vertex_count[chart_index] * UINT64_C(12);
		size += (uint64_t)info->index_count[chart_index] * UINT64_C(4);
		size += (uint64_t)info->element_count[chart_index] * UINT64_C(72);
	}
	size += (uint64_t)info->rise_node_count * UINT64_C(36);
	size += (uint64_t)info->rise_copy_count * UINT64_C(8);
	size += (uint64_t)info->rise_adjacent_count * UINT64_C(4);
	size += (uint64_t)info->rise_face_count * UINT64_C(8);
	return size;
}
int silk_hosiery_intrinsic_validate_file(
	const char *path,
	uint64_t expected_geometry_hash,
	uint64_t expected_preset_hash,
	SilkHosieryIntrinsicFileInfo *result)
{
	FILE *file;
	long file_length;
	unsigned char *bytes = NULL;
	SilkHosieryByteReader reader;
	SilkHosieryIntrinsicFileInfo info = {0};
	uint32_t version;
	uint32_t header_size;
	uint32_t flags;
	float unit_scale_to_m;

	if (path == NULL || result == NULL)
	{
		return 0;
	}
	file = fopen(path, "rb");
	if (file == NULL)
	{
		return 0;
	}
	if (fseek(file, 0, SEEK_END) != 0 || (file_length = ftell(file)) < 0 ||
		(size_t)file_length < SILK_HOSIERY_INTRINSIC_HEADER_SIZE ||
		(size_t)file_length > SILK_HOSIERY_INTRINSIC_MAX_FILE_SIZE ||
		fseek(file, 0, SEEK_SET) != 0)
	{
		fclose(file);
		return 0;
	}
	bytes = (unsigned char *)malloc((size_t)file_length);
	if (bytes == NULL || fread(bytes, 1u, (size_t)file_length, file) != (size_t)file_length)
	{
		free(bytes);
		fclose(file);
		return 0;
	}
	if (fclose(file) != 0)
	{
		free(bytes);
		return 0;
	}

	if (memcmp(bytes, silk_hosiery_intrinsic_magic, sizeof(silk_hosiery_intrinsic_magic)) != 0)
	{
		free(bytes);
		return 0;
	}
	reader.data = bytes;
	reader.size = SILK_HOSIERY_INTRINSIC_HEADER_SIZE;
	reader.offset = sizeof(silk_hosiery_intrinsic_magic);
	if (!silk_hosiery_intrinsic_reader_u32(&reader, &version) ||
		!silk_hosiery_intrinsic_reader_u32(&reader, &header_size) ||
		!silk_hosiery_intrinsic_reader_u64(&reader, &info.payload_size) ||
		!silk_hosiery_intrinsic_reader_u64(&reader, &info.geometry_hash) ||
		!silk_hosiery_intrinsic_reader_u64(&reader, &info.preset_hash) ||
		!silk_hosiery_intrinsic_reader_u32(&reader, &info.vertex_count[0]) ||
		!silk_hosiery_intrinsic_reader_u32(&reader, &info.vertex_count[1]) ||
		!silk_hosiery_intrinsic_reader_u32(&reader, &info.index_count[0]) ||
		!silk_hosiery_intrinsic_reader_u32(&reader, &info.index_count[1]) ||
		!silk_hosiery_intrinsic_reader_u32(&reader, &info.element_count[0]) ||
		!silk_hosiery_intrinsic_reader_u32(&reader, &info.element_count[1]) ||
		!silk_hosiery_intrinsic_reader_u32(&reader, &info.rise_node_count) ||
		!silk_hosiery_intrinsic_reader_u32(&reader, &info.rise_copy_count) ||
		!silk_hosiery_intrinsic_reader_u32(&reader, &info.rise_adjacent_count) ||
		!silk_hosiery_intrinsic_reader_u32(&reader, &info.rise_face_count) ||
		!silk_hosiery_intrinsic_reader_u32(&reader, &info.payload_crc32) ||
		!silk_hosiery_intrinsic_reader_f32(&reader, &unit_scale_to_m) ||
		!silk_hosiery_intrinsic_reader_u32(&reader, &flags) ||
		reader.offset != SILK_HOSIERY_INTRINSIC_HEADER_SIZE ||
		version != SILK_HOSIERY_INTRINSIC_SCHEMA_VERSION ||
		header_size != SILK_HOSIERY_INTRINSIC_HEADER_SIZE ||
		info.payload_size != (uint64_t)((size_t)file_length - SILK_HOSIERY_INTRINSIC_HEADER_SIZE) ||
		info.payload_size != silk_hosiery_intrinsic_expected_payload_size(&info) ||
		unit_scale_to_m != 0.0f || flags != SILK_HOSIERY_INTRINSIC_REQUIRED_FLAGS ||
		info.vertex_count[0] == 0u || info.vertex_count[1] == 0u ||
		info.index_count[0] == 0u || info.index_count[1] == 0u ||
		info.index_count[0] % 3u != 0u || info.index_count[1] % 3u != 0u ||
		info.element_count[0] != info.index_count[0] / 3u ||
		info.element_count[1] != info.index_count[1] / 3u ||
		info.rise_node_count == 0u || info.rise_copy_count == 0u ||
		info.rise_adjacent_count == 0u || info.rise_face_count == 0u ||
		(expected_geometry_hash != 0u && info.geometry_hash != expected_geometry_hash) ||
		(expected_preset_hash != 0u && info.preset_hash != expected_preset_hash) ||
		silk_hosiery_intrinsic_crc32(
			bytes + SILK_HOSIERY_INTRINSIC_HEADER_SIZE,
			(size_t)info.payload_size) != info.payload_crc32)
	{
		free(bytes);
		return 0;
	}
	free(bytes);
	*result = info;
	return 1;
}

static int silk_hosiery_intrinsic_compare_file(
	const char *path,
	const SilkHosieryByteBuffer *header,
	const SilkHosieryByteBuffer *payload)
{
	FILE *file;
	unsigned char buffer[4096];
	size_t offset = 0u;
	int success = 0;

	if (path == NULL || header == NULL || payload == NULL ||
		header->data == NULL || header->size != SILK_HOSIERY_INTRINSIC_HEADER_SIZE ||
		(payload->data == NULL && payload->size != 0u))
	{
		return 0;
	}
	file = fopen(path, "rb");
	if (file == NULL)
	{
		return 0;
	}
	if (fread(buffer, 1u, header->size, file) != header->size ||
		memcmp(buffer, header->data, header->size) != 0)
	{
		goto cleanup;
	}
	while (offset < payload->size)
	{
		size_t chunk_size = payload->size - offset;
		if (chunk_size > sizeof(buffer))
		{
			chunk_size = sizeof(buffer);
		}
		if (fread(buffer, 1u, chunk_size, file) != chunk_size ||
			memcmp(buffer, payload->data + offset, chunk_size) != 0)
		{
			goto cleanup;
		}
		offset += chunk_size;
	}
	if (fgetc(file) != EOF || ferror(file))
	{
		goto cleanup;
	}
	success = 1;

cleanup:
	if (fclose(file) != 0)
	{
		success = 0;
	}
	return success;
}

int silk_hosiery_intrinsic_write(
	const char *path,
	const SilkHosieryIntrinsicRest *rest)
{
	SilkHosieryByteBuffer payload = {0};
	SilkHosieryByteBuffer header = {0};
	SilkHosieryIntrinsicFileInfo file_info;
	char *temporary_path = NULL;
	size_t path_length;
	FILE *file = NULL;
	int success = 0;

	if (path == NULL || !silk_hosiery_intrinsic_validate(rest))
	{
		return 0;
	}
	if (!silk_hosiery_intrinsic_serialize_payload(rest, &payload) ||
		payload.size > SILK_HOSIERY_INTRINSIC_MAX_FILE_SIZE - SILK_HOSIERY_INTRINSIC_HEADER_SIZE ||
		!silk_hosiery_intrinsic_serialize_header(
			rest, payload.size, silk_hosiery_intrinsic_crc32(payload.data, payload.size), &header))
	{
		goto cleanup;
	}

	path_length = strlen(path);
	if (path_length == 0u || path_length > 4000u || path_length > SIZE_MAX - 5u)
	{
		goto cleanup;
	}
	temporary_path = (char *)malloc(path_length + 5u);
	if (temporary_path == NULL)
	{
		goto cleanup;
	}
	memcpy(temporary_path, path, path_length);
	memcpy(temporary_path + path_length, ".tmp", 5u);

	file = fopen(temporary_path, "wb");
	if (file == NULL ||
		fwrite(header.data, 1u, header.size, file) != header.size ||
		fwrite(payload.data, 1u, payload.size, file) != payload.size ||
		fflush(file) != 0)
	{
		goto cleanup;
	}
	if (fclose(file) != 0)
	{
		file = NULL;
		goto cleanup;
	}
	file = NULL;

	if (!silk_hosiery_intrinsic_validate_file(
			temporary_path, rest->geometry_hash, rest->preset_hash, &file_info) ||
		file_info.payload_size != payload.size || file_info.payload_crc32 !=
			silk_hosiery_intrinsic_crc32(payload.data, payload.size) ||
		!silk_hosiery_intrinsic_compare_file(temporary_path, &header, &payload))
	{
		goto cleanup;
	}

#ifdef _WIN32
	if (!MoveFileExA(temporary_path, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		goto cleanup;
	}
#else
	if (rename(temporary_path, path) != 0)
	{
		goto cleanup;
	}
#endif
	success = 1;

cleanup:
	if (file != NULL)
	{
		fclose(file);
	}
	if (!success && temporary_path != NULL)
	{
		remove(temporary_path);
	}
	free(temporary_path);
	free(payload.data);
	free(header.data);
	return success;
}
