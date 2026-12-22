#include "geometry.h"
#include "jobs.h"
#include "profile.h"

#include <errno.h>
#include <float.h>
#include <inttypes.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <direct.h>

#define SILK_REGARMENT_ZONE_COUNT 6u
#define SILK_REGARMENT_MAX_PATH 1024u
#define SILK_REGARMENT_DEFAULT_ITERATIONS 80u
#define SILK_REGARMENT_POM_ROWS SILK_GEOMETRY_LEG_SADDLE_START_ROW
/* CLI ceiling is a search guard, not a material-calibrated limit. */
#define SILK_REGARMENT_MIN_LAMBDA 0.75
#define SILK_REGARMENT_MAX_COURSE_LAMBDA 3.5
#define SILK_REGARMENT_MAX_WALE_LAMBDA 2.0
#define SILK_REGARMENT_INVALID_INDEX UINT32_MAX

typedef struct SilkRegarmentZone
{
	const char *name;
	double anchor_y;
	double course_min;
	double course_max;
	double wale_min;
	double wale_max;
	double course;
	double wale;
} SilkRegarmentZone;

typedef struct SilkRegarmentElement
{
	uint32_t vertex_indices[3];
	double body_metric_uu;
	double body_metric_uv;
	double body_metric_vv;
	double metric_uu;
	double metric_uv;
	double metric_vv;
	double rest_area;
	double relative_determinant;
	double support_area;
	double support_quality;
	double support_edge_lengths[3];
	double uv_determinant;
	double body_determinant;
	double edge_lengths[3];
	double lambda_course;
	double lambda_wale;
	double lambda_u;
	double lambda_v;
	double centroid_y;
	uint32_t zone_lower;
	uint32_t zone_upper;
	double zone_blend;
	uint32_t valid;
	uint32_t atlas_eligible;
	const char *failure;
} SilkRegarmentElement;

typedef struct SilkRegarmentEdge
{
	uint32_t vertex_a;
	uint32_t vertex_b;
	double target_length_sum;
	double target_length;
	uint32_t sample_count;
} SilkRegarmentEdge;

typedef struct SilkRegarmentChart
{
	const SilkStockingMesh *mesh;
	SilkRegarmentElement *elements;
	size_t triangle_count;
	size_t base_triangle_count;
	size_t valid_count;
	size_t invalid_count;
	size_t invalid_uv_count;
	size_t invalid_body_count;
	size_t invalid_rest_count;
	size_t ill_conditioned_count;
	size_t rise_invalid_count;
	size_t atlas_triangle_count;
	size_t atlas_invalid_count;
	size_t atlas_inverted_count;
	size_t edge_count;
	size_t edge_slot_capacity;
	double edge_mean_relative_error;
	double edge_rms_relative_error;
	double edge_max_relative_error;
	double worn_circumference_mean;
	double rest_circumference_mean;
	double worn_axial_mean;
	double rest_axial_mean;
	double *atlas_x;
	double *atlas_y;
	SilkRegarmentEdge *edges;
	size_t edge_capacity;
} SilkRegarmentChart;

typedef struct SilkRegarmentFit
{
	SilkRegarmentZone zones[SILK_REGARMENT_ZONE_COUNT];
	SilkStockingMesh meshes[2];
	SilkRiseStitchGraph rise_graph;
	SilkRegarmentChart charts[2];
	uint64_t geometry_hash;
	uint64_t preset_hash;
	unsigned iterations;
	int axis_swap;
} SilkRegarmentFit;

static const char *silk_regarment_zone_colors[SILK_REGARMENT_ZONE_COUNT] = {
	"#d7dce5", "#c5d4e0", "#d6d9c4", "#e4d2c0", "#d8c4cf", "#bfc7d5"
};

static const SilkRegarmentZone silk_regarment_default_zones[SILK_REGARMENT_ZONE_COUNT] = {
	{"ankle", 0.22, 1.04, 1.12, 1.02, 1.08, 1.08, 1.05},
	{"calf", 0.87, 1.10, 1.22, 1.03, 1.12, 1.16, 1.075},
	{"knee", 1.62, 1.07, 1.17, 1.03, 1.10, 1.12, 1.065},
	{"upper_thigh", 2.26, 1.10, 1.22, 1.05, 1.15, 1.16, 1.10},
	{"seat_rise", 3.55, 1.16, 1.30, 1.10, 1.24, 1.23, 1.17},
	{"waistband", 3.92, 1.18, 1.32, 1.05, 1.16, 1.25, 1.105}
};

static int silk_regarment_is_finite_vec3(SilkVec3 value)
{
	return isfinite((double)value.x) && isfinite((double)value.y) &&
		isfinite((double)value.z);
}

static double silk_regarment_vec3_distance(SilkVec3 left, SilkVec3 right)
{
	double dx = (double)right.x - (double)left.x;
	double dy = (double)right.y - (double)left.y;
	double dz = (double)right.z - (double)left.z;

	return sqrt(dx * dx + dy * dy + dz * dz);
}

static uint64_t silk_regarment_hash_bytes(uint64_t hash, const void *bytes, size_t byte_count)
{
	const unsigned char *source = (const unsigned char *)bytes;
	size_t byte_index;

	for (byte_index = 0u; byte_index < byte_count; ++byte_index)
	{
		hash ^= (uint64_t)source[byte_index];
		hash *= UINT64_C(1099511628211);
	}
	return hash;
}

static uint64_t silk_regarment_geometry_hash(const SilkStockingMesh meshes[2])
{
	uint64_t hash = UINT64_C(14695981039346656037);
	size_t chart_index;

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		const SilkStockingMesh *mesh = &meshes[chart_index];

		hash = silk_regarment_hash_bytes(hash, &mesh->side, sizeof(mesh->side));
		hash = silk_regarment_hash_bytes(hash, &mesh->vertex_count, sizeof(mesh->vertex_count));
		hash = silk_regarment_hash_bytes(hash, &mesh->index_count, sizeof(mesh->index_count));
		hash = silk_regarment_hash_bytes(
			hash, mesh->rest_positions, mesh->vertex_count * sizeof(*mesh->rest_positions));
		hash = silk_regarment_hash_bytes(
			hash, mesh->uvs, mesh->vertex_count * 2u * sizeof(*mesh->uvs));
		hash = silk_regarment_hash_bytes(
			hash, mesh->indices, mesh->index_count * sizeof(*mesh->indices));
	}
	return hash;
}

static int silk_regarment_sample_zone(
	const SilkRegarmentZone zones[SILK_REGARMENT_ZONE_COUNT],
	double y,
	uint32_t *lower_result,
	uint32_t *upper_result,
	double *blend_result,
	double *lambda_course_result,
	double *lambda_wale_result)
{
	uint32_t lower = 0u;
	uint32_t upper = 0u;
	double blend = 0.0;

	if (zones == NULL || lower_result == NULL || upper_result == NULL ||
		blend_result == NULL || lambda_course_result == NULL ||
		lambda_wale_result == NULL || !isfinite(y))
	{
		return 0;
	}

	if (y <= zones[0].anchor_y)
	{
		lower = 0u;
		upper = 0u;
	}
	else if (y >= zones[SILK_REGARMENT_ZONE_COUNT - 1u].anchor_y)
	{
		lower = SILK_REGARMENT_ZONE_COUNT - 1u;
		upper = lower;
	}
	else
	{
		while (upper + 1u < SILK_REGARMENT_ZONE_COUNT &&
			y > zones[upper + 1u].anchor_y)
		{
			++upper;
		}
		lower = upper;
		upper = lower + 1u;
		blend = (y - zones[lower].anchor_y) /
			(zones[upper].anchor_y - zones[lower].anchor_y);
	}

	*lower_result = lower;
	*upper_result = upper;
	*blend_result = blend;
	*lambda_course_result = zones[lower].course +
		(zones[upper].course - zones[lower].course) * blend;
	*lambda_wale_result = zones[lower].wale +
		(zones[upper].wale - zones[lower].wale) * blend;
	return isfinite(*lambda_course_result) && isfinite(*lambda_wale_result) &&
		*lambda_course_result > 0.0 && *lambda_wale_result > 0.0;
}

static int silk_regarment_set_lambdas(
	const SilkRegarmentFit *fit,
	double y,
	double *lambda_u,
	double *lambda_v,
	double *lambda_course,
	double *lambda_wale,
	uint32_t *zone_lower,
	uint32_t *zone_upper,
	double *zone_blend)
{
	if (!silk_regarment_sample_zone(
			fit->zones, y, zone_lower, zone_upper, zone_blend,
			lambda_course, lambda_wale))
	{
		return 0;
	}

	*lambda_u = fit->axis_swap ? *lambda_wale : *lambda_course;
	*lambda_v = fit->axis_swap ? *lambda_course : *lambda_wale;
	return isfinite(*lambda_u) && isfinite(*lambda_v) &&
		*lambda_u > 0.0 && *lambda_v > 0.0;
}

static int silk_regarment_compute_element(
	const SilkRegarmentFit *fit,
	const SilkStockingMesh *mesh,
	size_t triangle_index,
	size_t base_triangle_count,
	SilkRegarmentElement *element)
{
	const size_t index_offset = triangle_index * 3u;
	uint32_t vertex_a;
	uint32_t vertex_b;
	uint32_t vertex_c;
	SilkVec3 point_a;
	SilkVec3 point_b;
	SilkVec3 point_c;
	double du1;
	double dv1;
	double du2;
	double dv2;
	double determinant_uv;
	double edge_ab[3];
	double edge_ac[3];
	double tangent_u[3];
	double tangent_v[3];
	double guu;
	double guv;
	double gvv;
	double determinant_body;
	double determinant_relative;
	double metric_determinant;
	double support_cross[3];
	double support_cross_length;
	double delta_u[3];
	double delta_v[3];
	double edge_uv[3][2];
	double edge_length_squared;
	size_t axis;
	size_t edge_index;

	memset(element, 0, sizeof(*element));
	element->metric_uu = NAN;
	element->metric_uv = NAN;
	element->metric_vv = NAN;
	element->body_metric_uu = NAN;
	element->body_metric_uv = NAN;
	element->body_metric_vv = NAN;
	element->rest_area = NAN;
	element->relative_determinant = NAN;
	element->support_area = NAN;
	element->support_quality = NAN;
	element->uv_determinant = NAN;
	element->body_determinant = NAN;
	element->lambda_course = NAN;
	element->lambda_wale = NAN;
	element->lambda_u = NAN;
	element->lambda_v = NAN;
	element->centroid_y = NAN;
	element->zone_blend = NAN;
	element->zone_lower = SILK_REGARMENT_INVALID_INDEX;
	element->zone_upper = SILK_REGARMENT_INVALID_INDEX;
	for (axis = 0u; axis < 3u; ++axis)
	{
		element->support_edge_lengths[axis] = NAN;
		element->edge_lengths[axis] = NAN;
	}
	element->failure = "unclassified";
	element->atlas_eligible = 0u;

	vertex_a = mesh->indices[index_offset];
	vertex_b = mesh->indices[index_offset + 1u];
	vertex_c = mesh->indices[index_offset + 2u];
	element->vertex_indices[0] = vertex_a;
	element->vertex_indices[1] = vertex_b;
	element->vertex_indices[2] = vertex_c;
	if ((size_t)vertex_a >= mesh->vertex_count ||
		(size_t)vertex_b >= mesh->vertex_count ||
		(size_t)vertex_c >= mesh->vertex_count)
	{
		element->failure = "index-out-of-range";
		return 0;
	}
	element->atlas_eligible =
		triangle_index < base_triangle_count &&
		(size_t)vertex_a / ((size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) < SILK_REGARMENT_POM_ROWS &&
		(size_t)vertex_b / ((size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) < SILK_REGARMENT_POM_ROWS &&
		(size_t)vertex_c / ((size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) < SILK_REGARMENT_POM_ROWS;

	point_a = mesh->rest_positions[vertex_a];
	point_b = mesh->rest_positions[vertex_b];
	point_c = mesh->rest_positions[vertex_c];
	if (!silk_regarment_is_finite_vec3(point_a) ||
		!silk_regarment_is_finite_vec3(point_b) ||
		!silk_regarment_is_finite_vec3(point_c))
	{
		element->failure = "position-nonfinite";
		return 0;
	}

	du1 = (double)mesh->uvs[2u * (size_t)vertex_b] -
		(double)mesh->uvs[2u * (size_t)vertex_a];
	dv1 = (double)mesh->uvs[2u * (size_t)vertex_b + 1u] -
		(double)mesh->uvs[2u * (size_t)vertex_a + 1u];
	du2 = (double)mesh->uvs[2u * (size_t)vertex_c] -
		(double)mesh->uvs[2u * (size_t)vertex_a];
	dv2 = (double)mesh->uvs[2u * (size_t)vertex_c + 1u] -
		(double)mesh->uvs[2u * (size_t)vertex_a + 1u];
	determinant_uv = du1 * dv2 - du2 * dv1;
	element->uv_determinant = determinant_uv;
	if (!isfinite(determinant_uv) || fabs(determinant_uv) <= 1.0e-12)
	{
		element->failure = "uv-degenerate";
		return 0;
	}

	edge_ab[0] = (double)point_b.x - (double)point_a.x;
	edge_ab[1] = (double)point_b.y - (double)point_a.y;
	edge_ab[2] = (double)point_b.z - (double)point_a.z;
	edge_ac[0] = (double)point_c.x - (double)point_a.x;
	edge_ac[1] = (double)point_c.y - (double)point_a.y;
	edge_ac[2] = (double)point_c.z - (double)point_a.z;
	support_cross[0] = edge_ab[1] * edge_ac[2] - edge_ab[2] * edge_ac[1];
	support_cross[1] = edge_ab[2] * edge_ac[0] - edge_ab[0] * edge_ac[2];
	support_cross[2] = edge_ab[0] * edge_ac[1] - edge_ab[1] * edge_ac[0];
	support_cross_length = sqrt(
		support_cross[0] * support_cross[0] +
		support_cross[1] * support_cross[1] +
		support_cross[2] * support_cross[2]);
	element->support_area = 0.5 * support_cross_length;
	element->support_edge_lengths[0] = sqrt(
		edge_ab[0] * edge_ab[0] + edge_ab[1] * edge_ab[1] + edge_ab[2] * edge_ab[2]);
	{
		double edge_bc_x = (double)point_c.x - (double)point_b.x;
		double edge_bc_y = (double)point_c.y - (double)point_b.y;
		double edge_bc_z = (double)point_c.z - (double)point_b.z;
		element->support_edge_lengths[1] = sqrt(
			edge_bc_x * edge_bc_x + edge_bc_y * edge_bc_y + edge_bc_z * edge_bc_z);
	}
	element->support_edge_lengths[2] = sqrt(
		edge_ac[0] * edge_ac[0] + edge_ac[1] * edge_ac[1] + edge_ac[2] * edge_ac[2]);
	if (!isfinite(support_cross_length) || support_cross_length <= 0.0)
	{
		element->failure = "support-area-zero";
		return 0;
	}
	{
		double edge_square_sum =
			element->support_edge_lengths[0] * element->support_edge_lengths[0] +
			element->support_edge_lengths[1] * element->support_edge_lengths[1] +
			element->support_edge_lengths[2] * element->support_edge_lengths[2];
		element->support_quality = edge_square_sum > 0.0 ?
			(4.0 * sqrt(3.0) * element->support_area) / edge_square_sum : 0.0;
	}

	for (axis = 0u; axis < 3u; ++axis)
	{
		tangent_u[axis] = (edge_ab[axis] * dv2 - edge_ac[axis] * dv1) / determinant_uv;
		tangent_v[axis] = (edge_ac[axis] * du1 - edge_ab[axis] * du2) / determinant_uv;
		if (!isfinite(tangent_u[axis]) || !isfinite(tangent_v[axis]))
		{
			element->failure = "tangent-nonfinite";
			return 0;
		}
	}

	guu = tangent_u[0] * tangent_u[0] + tangent_u[1] * tangent_u[1] + tangent_u[2] * tangent_u[2];
	guv = tangent_u[0] * tangent_v[0] + tangent_u[1] * tangent_v[1] + tangent_u[2] * tangent_v[2];
	gvv = tangent_v[0] * tangent_v[0] + tangent_v[1] * tangent_v[1] + tangent_v[2] * tangent_v[2];
	determinant_body = guu * gvv - guv * guv;
	element->body_metric_uu = guu;
	element->body_metric_uv = guv;
	element->body_metric_vv = gvv;
	element->body_determinant = determinant_body;
	determinant_relative = (guu > 0.0 && gvv > 0.0) ?
		determinant_body / (guu * gvv) : -1.0;
	element->relative_determinant = determinant_relative;
	if (!isfinite(guu) || !isfinite(guv) || !isfinite(gvv) ||
		!isfinite(determinant_body) || guu <= 0.0 || gvv <= 0.0 ||
		determinant_body <= 0.0)
	{
		element->failure = "body-metric-not-positive-definite";
		return 0;
	}

	element->centroid_y = (
		(double)point_a.y + (double)point_b.y + (double)point_c.y) / 3.0;
	if (!silk_regarment_set_lambdas(
			fit, element->centroid_y,
			&element->lambda_u, &element->lambda_v,
			&element->lambda_course, &element->lambda_wale,
			&element->zone_lower, &element->zone_upper, &element->zone_blend))
	{
		element->failure = "zone-sample-invalid";
		return 0;
	}

	element->metric_uu = guu / (element->lambda_u * element->lambda_u);
	element->metric_uv = guv / (element->lambda_u * element->lambda_v);
	element->metric_vv = gvv / (element->lambda_v * element->lambda_v);
	metric_determinant =
		element->metric_uu * element->metric_vv -
		element->metric_uv * element->metric_uv;
	if (!isfinite(element->metric_uu) || !isfinite(element->metric_uv) ||
		!isfinite(element->metric_vv) || !isfinite(metric_determinant) ||
		metric_determinant <= 1.0e-18)
	{
		element->failure = "rest-metric-not-positive-definite";
		return 0;
	}

	element->relative_determinant = determinant_relative;
	if (determinant_relative < 1.0e-10)
		element->failure = "ill-conditioned-positive-metric-warning";
	else
		element->failure = "valid";
	element->rest_area = 0.5 * fabs(determinant_uv) * sqrt(metric_determinant);

	edge_uv[0][0] = du1;
	edge_uv[0][1] = dv1;
	edge_uv[1][0] = du2;
	edge_uv[1][1] = dv2;
	edge_uv[2][0] = du2 - du1;
	edge_uv[2][1] = dv2 - dv1;
	for (edge_index = 0u; edge_index < 3u; ++edge_index)
	{
		delta_u[edge_index] = edge_uv[edge_index][0];
		delta_v[edge_index] = edge_uv[edge_index][1];
		edge_length_squared =
			element->metric_uu * delta_u[edge_index] * delta_u[edge_index] +
			2.0 * element->metric_uv * delta_u[edge_index] * delta_v[edge_index] +
			element->metric_vv * delta_v[edge_index] * delta_v[edge_index];
		if (!isfinite(edge_length_squared) || edge_length_squared <= 0.0)
		{
			element->failure = "rest-edge-invalid";
			return 0;
		}
		element->edge_lengths[edge_index] = sqrt(edge_length_squared);
	}

	element->valid = 1u;
	return 1;
}

static size_t silk_regarment_next_power_of_two(size_t value)
{
	size_t result = 1u;

	while (result < value && result <= SIZE_MAX / 2u)
		result *= 2u;
	return result >= value ? result : 0u;
}

static uint64_t silk_regarment_edge_key(uint32_t vertex_a, uint32_t vertex_b)
{
	uint32_t lower = vertex_a < vertex_b ? vertex_a : vertex_b;
	uint32_t upper = vertex_a < vertex_b ? vertex_b : vertex_a;

	return ((uint64_t)lower << 32u) | (uint64_t)upper;
}

static size_t silk_regarment_edge_hash(uint64_t key, size_t mask)
{
	key ^= key >> 30u;
	key *= UINT64_C(0xbf58476d1ce4e5b9);
	key ^= key >> 27u;
	key *= UINT64_C(0x94d049bb133111eb);
	key ^= key >> 31u;
	return (size_t)key & mask;
}

static int silk_regarment_add_edge(
	SilkRegarmentChart *chart,
	uint32_t vertex_a,
	uint32_t vertex_b,
	double target_length,
	uint32_t *edge_slots,
	size_t slot_capacity)
{
	uint64_t key;
	size_t slot;
	size_t edge_index;

	if (vertex_a == vertex_b || !isfinite(target_length) || target_length <= 0.0)
		return 0;

	key = silk_regarment_edge_key(vertex_a, vertex_b);
	slot = silk_regarment_edge_hash(key, slot_capacity - 1u);
	for (;;)
	{
		uint32_t stored_index = edge_slots[slot];

		if (stored_index == SILK_REGARMENT_INVALID_INDEX)
		{
			if (chart->edge_count >= chart->edge_capacity ||
				chart->edge_count >= (size_t)UINT32_MAX)
				return 0;

			edge_index = chart->edge_count++;
			edge_slots[slot] = (uint32_t)edge_index;
			chart->edges[edge_index].vertex_a =
				vertex_a < vertex_b ? vertex_a : vertex_b;
			chart->edges[edge_index].vertex_b =
				vertex_a < vertex_b ? vertex_b : vertex_a;
			chart->edges[edge_index].target_length_sum = target_length;
			chart->edges[edge_index].sample_count = 1u;
			chart->edges[edge_index].target_length = target_length;
			return 1;
		}

		edge_index = (size_t)stored_index;
		if (silk_regarment_edge_key(
				chart->edges[edge_index].vertex_a,
				chart->edges[edge_index].vertex_b) == key)
		{
			chart->edges[edge_index].target_length_sum += target_length;
			++chart->edges[edge_index].sample_count;
			chart->edges[edge_index].target_length =
				chart->edges[edge_index].target_length_sum /
				(double)chart->edges[edge_index].sample_count;
			return 1;
		}

		slot = (slot + 1u) & (slot_capacity - 1u);
	}
}

static int silk_regarment_build_edges(SilkRegarmentChart *chart, uint32_t *edge_slots)
{
	size_t slot_capacity;
	size_t triangle_index;

	if (chart == NULL || chart->elements == NULL || edge_slots == NULL)
		return 0;
	slot_capacity = chart->edge_slot_capacity;
	if (slot_capacity == 0u || (slot_capacity & (slot_capacity - 1u)) != 0u)
		return 0;

	for (triangle_index = 0u; triangle_index < chart->base_triangle_count; ++triangle_index)
	{
		const SilkRegarmentElement *element = &chart->elements[triangle_index];

		if (!element->valid || !element->atlas_eligible)
		{
			if (element->atlas_eligible)
				++chart->atlas_invalid_count;
			continue;
		}

		if (!silk_regarment_add_edge(
				chart, element->vertex_indices[0], element->vertex_indices[1],
				element->edge_lengths[0], edge_slots, slot_capacity) ||
			!silk_regarment_add_edge(
				chart, element->vertex_indices[0], element->vertex_indices[2],
				element->edge_lengths[1], edge_slots, slot_capacity) ||
			!silk_regarment_add_edge(
				chart, element->vertex_indices[1], element->vertex_indices[2],
				element->edge_lengths[2], edge_slots, slot_capacity))
		{
			return 0;
		}
		++chart->atlas_triangle_count;
	}
	return chart->edge_count > 0u;
}

static int silk_regarment_initialize_atlas(
	const SilkRegarmentFit *fit,
	SilkRegarmentChart *chart)
{
	const SilkStockingMesh *mesh = chart->mesh;
	const size_t stride = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u;
	const size_t vertex_count = mesh->vertex_count;
	double fallback_horizontal = 0.0;
	double fallback_vertical = 0.0;
	size_t fallback_horizontal_count = 0u;
	size_t fallback_vertical_count = 0u;
	size_t row_index;
	size_t column_index;
	double accumulated_y = 0.0;

	chart->atlas_x = (double *)calloc(vertex_count, sizeof(*chart->atlas_x));
	chart->atlas_y = (double *)calloc(vertex_count, sizeof(*chart->atlas_y));
	if (chart->atlas_x == NULL || chart->atlas_y == NULL)
		return 0;

	for (row_index = 0u; row_index + 1u < SILK_REGARMENT_POM_ROWS; ++row_index)
	{
		for (column_index = 0u; column_index < SILK_GEOMETRY_LEG_GRID_COLUMNS; ++column_index)
		{
			size_t vertex_a = row_index * stride + column_index;
			size_t vertex_b = vertex_a + 1u;
			SilkVec3 point_a = mesh->rest_positions[vertex_a];
			SilkVec3 point_b = mesh->rest_positions[vertex_b];
			uint32_t zone_lower;
			uint32_t zone_upper;
			double zone_blend;
			double lambda_course;
			double lambda_wale;
			double lambda_u;
			double lambda_v;
			double segment_length;

			if (!silk_regarment_is_finite_vec3(point_a) ||
				!silk_regarment_is_finite_vec3(point_b))
				continue;
			segment_length = silk_regarment_vec3_distance(point_a, point_b);
			if (!isfinite(segment_length) || segment_length <= 0.0)
				continue;
			if (!silk_regarment_set_lambdas(
					fit, 0.5 * ((double)point_a.y + (double)point_b.y),
					&lambda_u, &lambda_v, &lambda_course, &lambda_wale,
					&zone_lower, &zone_upper, &zone_blend))
				return 0;
			fallback_horizontal += segment_length / lambda_u;
			++fallback_horizontal_count;
		}
	}
	for (row_index = 0u; row_index + 1u < SILK_REGARMENT_POM_ROWS; ++row_index)
	{
		for (column_index = 0u; column_index <= SILK_GEOMETRY_LEG_GRID_COLUMNS; ++column_index)
		{
			size_t vertex_a = row_index * stride + column_index;
			size_t vertex_b = vertex_a + stride;
			SilkVec3 point_a = mesh->rest_positions[vertex_a];
			SilkVec3 point_b = mesh->rest_positions[vertex_b];
			uint32_t zone_lower;
			uint32_t zone_upper;
			double zone_blend;
			double lambda_course;
			double lambda_wale;
			double lambda_u;
			double lambda_v;
			double segment_length;

			if (!silk_regarment_is_finite_vec3(point_a) ||
				!silk_regarment_is_finite_vec3(point_b))
				continue;
			segment_length = silk_regarment_vec3_distance(point_a, point_b);
			if (!isfinite(segment_length) || segment_length <= 0.0)
				continue;
			if (!silk_regarment_set_lambdas(
					fit, 0.5 * ((double)point_a.y + (double)point_b.y),
					&lambda_u, &lambda_v, &lambda_course, &lambda_wale,
					&zone_lower, &zone_upper, &zone_blend))
				return 0;
			fallback_vertical += segment_length / lambda_v;
			++fallback_vertical_count;
		}
	}

	if (fallback_horizontal_count == 0u || fallback_vertical_count == 0u)
		return 0;
	fallback_horizontal /= (double)fallback_horizontal_count;
	fallback_vertical /= (double)fallback_vertical_count;

	for (row_index = 0u; row_index < SILK_REGARMENT_POM_ROWS; ++row_index)
	{
		double row_segments[SILK_GEOMETRY_LEG_GRID_COLUMNS];
		double row_perimeter = 0.0;
		double row_segment_fallback = fallback_horizontal;
		double row_y = 0.0;
		size_t row_valid_count = 0u;

		for (column_index = 0u; column_index < SILK_GEOMETRY_LEG_GRID_COLUMNS; ++column_index)
		{
			size_t vertex_a = row_index * stride + column_index;
			size_t vertex_b = vertex_a + 1u;
			SilkVec3 point_a = mesh->rest_positions[vertex_a];
			SilkVec3 point_b = mesh->rest_positions[vertex_b];
			uint32_t zone_lower;
			uint32_t zone_upper;
			double zone_blend;
			double lambda_course;
			double lambda_wale;
			double lambda_u;
			double lambda_v;
			double segment_length = 0.0;

			if (silk_regarment_is_finite_vec3(point_a) &&
				silk_regarment_is_finite_vec3(point_b))
			{
				segment_length = silk_regarment_vec3_distance(point_a, point_b);
			}
			if (segment_length > 0.0 &&
				silk_regarment_set_lambdas(
					fit, 0.5 * ((double)point_a.y + (double)point_b.y),
					&lambda_u, &lambda_v, &lambda_course, &lambda_wale,
					&zone_lower, &zone_upper, &zone_blend))
			{
				segment_length /= lambda_u;
				++row_valid_count;
			}
			else
			{
				segment_length = row_segment_fallback;
			}
			row_segments[column_index] = segment_length;
			row_perimeter += segment_length;
		}

		if (!isfinite(row_perimeter) || row_perimeter <= 0.0)
			return 0;

		for (column_index = 0u; column_index <= SILK_GEOMETRY_LEG_GRID_COLUMNS; ++column_index)
		{
			size_t vertex_index = row_index * stride + column_index;
			chart->atlas_x[vertex_index] = -0.5 * row_perimeter;
			chart->atlas_x[vertex_index] += 0.0;
			chart->atlas_y[vertex_index] = accumulated_y;
			if (column_index > 0u)
				chart->atlas_x[vertex_index] =
					chart->atlas_x[vertex_index - 1u] + row_segments[column_index - 1u];
		}
		(void)row_valid_count;

		if (row_index + 1u < SILK_REGARMENT_POM_ROWS)
		{
			double vertical_sum = 0.0;
			size_t vertical_count = 0u;

			for (column_index = 0u; column_index <= SILK_GEOMETRY_LEG_GRID_COLUMNS; ++column_index)
			{
				size_t vertex_a = row_index * stride + column_index;
				size_t vertex_b = vertex_a + stride;
				SilkVec3 point_a = mesh->rest_positions[vertex_a];
				SilkVec3 point_b = mesh->rest_positions[vertex_b];
				uint32_t zone_lower;
				uint32_t zone_upper;
				double zone_blend;
				double lambda_course;
				double lambda_wale;
				double lambda_u;
				double lambda_v;
				double segment_length;

				if (!silk_regarment_is_finite_vec3(point_a) ||
					!silk_regarment_is_finite_vec3(point_b))
					continue;
				segment_length = silk_regarment_vec3_distance(point_a, point_b);
				if (segment_length <= 0.0 ||
					!silk_regarment_set_lambdas(
						fit, 0.5 * ((double)point_a.y + (double)point_b.y),
						&lambda_u, &lambda_v, &lambda_course, &lambda_wale,
						&zone_lower, &zone_upper, &zone_blend))
					continue;
				vertical_sum += segment_length / lambda_v;
				++vertical_count;
			}
			if (vertical_count > 0u)
				row_y = vertical_sum / (double)vertical_count;
			else
				row_y = fallback_vertical;
			if (!isfinite(row_y) || row_y <= 0.0)
				return 0;
			accumulated_y += row_y;
		}
	}

	return 1;
}

static int silk_regarment_relax_atlas(SilkRegarmentChart *chart, unsigned iteration_count)
{
	size_t vertex_count;
	double *correction_x;
	double *correction_y;
	uint32_t *correction_count;
	size_t iteration_index;
	size_t edge_index;

	if (chart == NULL || chart->mesh == NULL ||
		chart->atlas_x == NULL || chart->atlas_y == NULL || chart->edges == NULL)
	{
		return 0;
	}
	vertex_count = chart->mesh->vertex_count;
	if (iteration_count == 0u)
	{
		return 1;
	}
	if (vertex_count > SIZE_MAX / sizeof(*correction_x) ||
		vertex_count > SIZE_MAX / sizeof(*correction_y) ||
		vertex_count > SIZE_MAX / sizeof(*correction_count))
	{
		return 0;
	}

	correction_x = (double *)calloc(vertex_count, sizeof(*correction_x));
	correction_y = (double *)calloc(vertex_count, sizeof(*correction_y));
	correction_count = (uint32_t *)calloc(vertex_count, sizeof(*correction_count));
	if (correction_x == NULL || correction_y == NULL || correction_count == NULL)
	{
		free(correction_x);
		free(correction_y);
		free(correction_count);
		return 0;
	}

	for (iteration_index = 0u; iteration_index < (size_t)iteration_count; ++iteration_index)
	{
		memset(correction_x, 0, vertex_count * sizeof(*correction_x));
		memset(correction_y, 0, vertex_count * sizeof(*correction_y));
		memset(correction_count, 0, vertex_count * sizeof(*correction_count));

		for (edge_index = 0u; edge_index < chart->edge_count; ++edge_index)
		{
			const SilkRegarmentEdge *edge = &chart->edges[edge_index];
			double dx = chart->atlas_x[edge->vertex_b] - chart->atlas_x[edge->vertex_a];
			double dy = chart->atlas_y[edge->vertex_b] - chart->atlas_y[edge->vertex_a];
			double current_length = sqrt(dx * dx + dy * dy);
			double scale;
			double correction_delta_x;
			double correction_delta_y;

			if (!isfinite(current_length) || current_length <= 1.0e-14)
				continue;

			scale = 0.35 * (edge->target_length - current_length) / current_length;
			correction_delta_x = 0.5 * dx * scale;
			correction_delta_y = 0.5 * dy * scale;
			correction_x[edge->vertex_a] -= correction_delta_x;
			correction_y[edge->vertex_a] -= correction_delta_y;
			correction_x[edge->vertex_b] += correction_delta_x;
			correction_y[edge->vertex_b] += correction_delta_y;
			++correction_count[edge->vertex_a];
			++correction_count[edge->vertex_b];
		}

		for (edge_index = 0u; edge_index < vertex_count; ++edge_index)
		{
			if (edge_index <= 1u || correction_count[edge_index] == 0u)
				continue;
			chart->atlas_x[edge_index] +=
				correction_x[edge_index] / (double)correction_count[edge_index];
			chart->atlas_y[edge_index] +=
				correction_y[edge_index] / (double)correction_count[edge_index];
		}
	}

	free(correction_x);
	free(correction_y);
	free(correction_count);
	return 1;
}

static void silk_regarment_measure_atlas_residual(SilkRegarmentChart *chart)
{
	double absolute_sum = 0.0;
	double square_sum = 0.0;
	double maximum_error = 0.0;
	size_t edge_index;
	size_t triangle_index;

	for (edge_index = 0u; edge_index < chart->edge_count; ++edge_index)
	{
		const SilkRegarmentEdge *edge = &chart->edges[edge_index];
		double dx = chart->atlas_x[edge->vertex_b] - chart->atlas_x[edge->vertex_a];
		double dy = chart->atlas_y[edge->vertex_b] - chart->atlas_y[edge->vertex_a];
		double actual_length = sqrt(dx * dx + dy * dy);
		double relative_error = fabs(actual_length - edge->target_length) /
			edge->target_length;

		absolute_sum += relative_error;
		square_sum += relative_error * relative_error;
		if (relative_error > maximum_error)
			maximum_error = relative_error;
	}

	if (chart->edge_count > 0u)
	{
		chart->edge_mean_relative_error = absolute_sum / (double)chart->edge_count;
		chart->edge_rms_relative_error = sqrt(square_sum / (double)chart->edge_count);
		chart->edge_max_relative_error = maximum_error;
	}

	for (triangle_index = 0u; triangle_index < chart->base_triangle_count; ++triangle_index)
	{
		const SilkRegarmentElement *element = &chart->elements[triangle_index];
		uint32_t a;
		uint32_t b;
		uint32_t c;
		double signed_area;

		if (!element->valid || !element->atlas_eligible)
			continue;
		a = element->vertex_indices[0];
		b = element->vertex_indices[1];
		c = element->vertex_indices[2];
		signed_area =
			(chart->atlas_x[b] - chart->atlas_x[a]) *
			(chart->atlas_y[c] - chart->atlas_y[a]) -
			(chart->atlas_y[b] - chart->atlas_y[a]) *
			(chart->atlas_x[c] - chart->atlas_x[a]);
		if (!isfinite(signed_area) ||
			signed_area * (element->uv_determinant >= 0.0 ? 1.0 : -1.0) <= 0.0)
		{
			++chart->atlas_inverted_count;
		}
	}
}

static int silk_regarment_analyze_chart(
	const SilkRegarmentFit *fit,
	SilkRegarmentChart *chart,
	const SilkStockingMesh *mesh,
	unsigned iterations)
{
	const size_t bridge_triangle_count =
		(size_t)SILK_GEOMETRY_RISE_BRIDGE_INDEX_COUNT / 3u;
	size_t edge_slot_capacity;
	uint32_t *edge_slots;
	size_t triangle_index;

	memset(chart, 0, sizeof(*chart));
	chart->mesh = mesh;
	if (mesh == NULL || mesh->indices == NULL || mesh->rest_positions == NULL ||
		mesh->uvs == NULL || mesh->index_count % 3u != 0u ||
		mesh->index_count / 3u < bridge_triangle_count)
	{
		return 0;
	}

	chart->triangle_count = mesh->index_count / 3u;
	chart->base_triangle_count = chart->triangle_count - bridge_triangle_count;
	chart->elements = (SilkRegarmentElement *)calloc(
		chart->triangle_count, sizeof(*chart->elements));
	if (chart->elements == NULL)
		return 0;

	for (triangle_index = 0u; triangle_index < chart->triangle_count; ++triangle_index)
	{
		SilkRegarmentElement *element = &chart->elements[triangle_index];
		int valid = silk_regarment_compute_element(
			fit, mesh, triangle_index, chart->base_triangle_count, element);

		if (valid)
		{
			++chart->valid_count;
			if (element->relative_determinant < 1.0e-10)
				++chart->ill_conditioned_count;
		}
		else
		{
			++chart->invalid_count;
			if (triangle_index >= chart->base_triangle_count)
				++chart->rise_invalid_count;
			if (strcmp(element->failure, "uv-degenerate") == 0)
				++chart->invalid_uv_count;
			else if (strcmp(element->failure, "body-metric-not-positive-definite") == 0 ||
				strcmp(element->failure, "support-area-zero") == 0)
				++chart->invalid_body_count;
			else
				++chart->invalid_rest_count;
		}
	}

	edge_slot_capacity = silk_regarment_next_power_of_two(
		chart->base_triangle_count * 6u);
	if (edge_slot_capacity == 0u || edge_slot_capacity > SIZE_MAX / sizeof(*edge_slots))
		return 0;
	chart->edge_capacity = chart->base_triangle_count * 3u;
	chart->edge_slot_capacity = edge_slot_capacity;
	chart->edges = (SilkRegarmentEdge *)calloc(chart->edge_capacity, sizeof(*chart->edges));
	edge_slots = (uint32_t *)malloc(edge_slot_capacity * sizeof(*edge_slots));
	if (chart->edges == NULL || edge_slots == NULL)
	{
		free(edge_slots);
		return 0;
	}
	for (triangle_index = 0u; triangle_index < edge_slot_capacity; ++triangle_index)
		edge_slots[triangle_index] = SILK_REGARMENT_INVALID_INDEX;

	if (!silk_regarment_initialize_atlas(fit, chart) ||
		!silk_regarment_build_edges(chart, edge_slots))
	{
		free(edge_slots);
		return 0;
	}
	free(edge_slots);

	if (!silk_regarment_relax_atlas(chart, iterations))
	{
		return 0;
	}
	silk_regarment_measure_atlas_residual(chart);
	return 1;
}

static int silk_regarment_calculate_pom(
	const SilkRegarmentFit *fit,
	SilkRegarmentChart *chart,
	FILE *pom_file,
	FILE *axial_file)
{
	const SilkStockingMesh *mesh;
	const size_t stride = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u;
	size_t row_index;
	size_t column_index;
	double circumference_sum = 0.0;
	double relaxed_circumference_sum = 0.0;
	size_t circumference_count = 0u;
	size_t axial_count = 0u;

	if (fit == NULL || chart == NULL || chart->mesh == NULL ||
		pom_file == NULL || axial_file == NULL)
	{
		return 0;
	}
	mesh = chart->mesh;
	if (mesh->rest_positions == NULL)
	{
		return 0;
	}

	for (row_index = 0u; row_index < SILK_REGARMENT_POM_ROWS; ++row_index)
	{
		double worn_circumference = 0.0;
		double rest_circumference = 0.0;
		double height_sum = 0.0;
		double lambda_weighted_sum = 0.0;
		size_t segment_count = 0u;
		size_t vertex_count = 0u;

		for (column_index = 0u; column_index <= SILK_GEOMETRY_LEG_GRID_COLUMNS; ++column_index)
		{
			SilkVec3 point = mesh->rest_positions[row_index * stride + column_index];
			if (silk_regarment_is_finite_vec3(point))
			{
				height_sum += (double)point.y;
				++vertex_count;
			}
		}
		for (column_index = 0u; column_index < SILK_GEOMETRY_LEG_GRID_COLUMNS; ++column_index)
		{
			SilkVec3 point_a = mesh->rest_positions[row_index * stride + column_index];
			SilkVec3 point_b = mesh->rest_positions[row_index * stride + column_index + 1u];
			double segment_length;
			double lambda_u;
			double lambda_v;
			double lambda_course;
			double lambda_wale;
			double zone_blend;
			uint32_t zone_lower;
			uint32_t zone_upper;

			if (!silk_regarment_is_finite_vec3(point_a) ||
				!silk_regarment_is_finite_vec3(point_b))
				continue;
			segment_length = silk_regarment_vec3_distance(point_a, point_b);
			if (segment_length <= 0.0 ||
				!silk_regarment_set_lambdas(
					fit, 0.5 * ((double)point_a.y + (double)point_b.y),
					&lambda_u, &lambda_v, &lambda_course, &lambda_wale,
					&zone_lower, &zone_upper, &zone_blend))
				continue;

			worn_circumference += segment_length;
			rest_circumference += segment_length / lambda_u;
			lambda_weighted_sum += lambda_u;
			++segment_count;
		}
		if (segment_count > 0u && vertex_count > 0u)
		{
			double average_height = height_sum / (double)vertex_count;
			double average_lambda = lambda_weighted_sum / (double)segment_count;
			fprintf(
				pom_file,
				"%d,%zu,%.9f,%.9f,%.9f,%.9f,%zu,%u\n",
				mesh->side, row_index, average_height, worn_circumference,
				rest_circumference, average_lambda, segment_count,
				segment_count == SILK_GEOMETRY_LEG_GRID_COLUMNS ? 1u : 0u);
			if (segment_count == SILK_GEOMETRY_LEG_GRID_COLUMNS)
			{
				circumference_sum += worn_circumference;
				relaxed_circumference_sum += rest_circumference;
				++circumference_count;
			}
		}
	}

	for (column_index = 0u; column_index <= SILK_GEOMETRY_LEG_GRID_COLUMNS; ++column_index)
	{
		double worn_length = 0.0;
		double rest_length = 0.0;
		size_t segment_count = 0u;

		for (row_index = 0u; row_index + 1u < SILK_REGARMENT_POM_ROWS; ++row_index)
		{
			SilkVec3 point_a = mesh->rest_positions[row_index * stride + column_index];
			SilkVec3 point_b = mesh->rest_positions[(row_index + 1u) * stride + column_index];
			double segment_length;
			double lambda_u;
			double lambda_v;
			double lambda_course;
			double lambda_wale;
			double zone_blend;
			uint32_t zone_lower;
			uint32_t zone_upper;

			if (!silk_regarment_is_finite_vec3(point_a) ||
				!silk_regarment_is_finite_vec3(point_b))
				continue;
			segment_length = silk_regarment_vec3_distance(point_a, point_b);
			if (segment_length <= 0.0 ||
				!silk_regarment_set_lambdas(
					fit, 0.5 * ((double)point_a.y + (double)point_b.y),
					&lambda_u, &lambda_v, &lambda_course, &lambda_wale,
					&zone_lower, &zone_upper, &zone_blend))
				continue;
			worn_length += segment_length;
			rest_length += segment_length / lambda_v;
			++segment_count;
		}
		fprintf(
			axial_file,
			"%d,%zu,%.9f,%.9f,%zu,%u\n",
			mesh->side, column_index, worn_length, rest_length, segment_count,
			segment_count == SILK_REGARMENT_POM_ROWS - 1u ? 1u : 0u);
	}

	chart->worn_circumference_mean =
		circumference_count > 0u ? circumference_sum / (double)circumference_count : 0.0;
	chart->rest_circumference_mean =
		circumference_count > 0u ? relaxed_circumference_sum / (double)circumference_count : 0.0;

	{
		double worn_sum = 0.0;
		double rest_sum = 0.0;

		for (column_index = 0u; column_index <= SILK_GEOMETRY_LEG_GRID_COLUMNS; ++column_index)
		{
			double worn_length = 0.0;
			double rest_length = 0.0;
			size_t column_segment_count = 0u;

			for (row_index = 0u; row_index + 1u < SILK_REGARMENT_POM_ROWS; ++row_index)
			{
				SilkVec3 point_a = mesh->rest_positions[row_index * stride + column_index];
				SilkVec3 point_b = mesh->rest_positions[(row_index + 1u) * stride + column_index];
				double segment_length;
				double lambda_u;
				double lambda_v;
				double lambda_course;
				double lambda_wale;
				double zone_blend;
				uint32_t zone_lower;
				uint32_t zone_upper;

				if (!silk_regarment_is_finite_vec3(point_a) ||
					!silk_regarment_is_finite_vec3(point_b))
					continue;
				segment_length = silk_regarment_vec3_distance(point_a, point_b);
				if (segment_length <= 0.0 ||
					!silk_regarment_set_lambdas(
						fit, 0.5 * ((double)point_a.y + (double)point_b.y),
						&lambda_u, &lambda_v, &lambda_course, &lambda_wale,
						&zone_lower, &zone_upper, &zone_blend))
					continue;
				worn_length += segment_length;
				rest_length += segment_length / lambda_v;
				++column_segment_count;
			}
			if (column_segment_count == SILK_REGARMENT_POM_ROWS - 1u)
			{
				worn_sum += worn_length;
				rest_sum += rest_length;
				++axial_count;
			}
		}
		chart->worn_axial_mean =
			axial_count > 0u ? worn_sum / (double)axial_count : 0.0;
		chart->rest_axial_mean =
			axial_count > 0u ? rest_sum / (double)axial_count : 0.0;
	}

	return circumference_count > 0u && axial_count > 0u;
}

static int silk_regarment_write_metrics(
	const char *path,
	const SilkRegarmentFit *fit)
{
	FILE *file = fopen(path, "wb");
	size_t chart_index;
	size_t element_index;

	if (file == NULL)
		return 0;
	fprintf(
		file,
		"side,element,rise,bridge_band,station_interval,triangle_half,vertex_a,vertex_b,vertex_c,"
		"valid,failure,centroid_y,zone_lower,zone_upper,zone_blend,"
		"lambda_course,lambda_wale,lambda_u,lambda_v,support_area,support_quality,"
		"edge_ab,edge_bc,edge_ca,uv_determinant,body_determinant,"
		"body_g_uu,body_g_uv,body_g_vv,rest_g_uu,rest_g_uv,rest_g_vv,"
		"relative_determinant,rest_area\n");

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		const SilkRegarmentChart *chart = &fit->charts[chart_index];

		for (element_index = 0u; element_index < chart->triangle_count; ++element_index)
		{
			const SilkRegarmentElement *element = &chart->elements[element_index];
			{
				size_t triangles_per_band =
					(size_t)(SILK_GEOMETRY_RISE_STATION_COUNT - 1u) * 2u;
				size_t bridge_triangle_index = element_index >= chart->base_triangle_count ?
					element_index - chart->base_triangle_count : 0u;
				size_t bridge_band = element_index >= chart->base_triangle_count ?
					bridge_triangle_index / triangles_per_band : 0u;
				size_t bridge_local = element_index >= chart->base_triangle_count ?
					bridge_triangle_index % triangles_per_band : 0u;
				fprintf(
					file,
					"%d,%zu,%u,%zu,%zu,%zu,%u,%u,%u,%u,%s,%.12g,%u,%u,%.9g,"
					"%.9g,%.9g,%.9g,%.9g,%.12g,%.12g,%.12g,%.12g,%.12g,%.12g,%.12g,"
					"%.12g,%.12g,%.12g,%.12g,"
					"%.12g,%.12g,%.12g,%.12g\n",
					chart->mesh->side, element_index,
					element_index >= chart->base_triangle_count ? 1u : 0u,
					bridge_band, bridge_local / 2u, bridge_local % 2u,
					element->vertex_indices[0], element->vertex_indices[1], element->vertex_indices[2],
					element->valid, element->failure, element->centroid_y,
					element->zone_lower, element->zone_upper, element->zone_blend,
					element->lambda_course, element->lambda_wale, element->lambda_u, element->lambda_v,
					element->support_area, element->support_quality,
					element->support_edge_lengths[0], element->support_edge_lengths[1],
					element->support_edge_lengths[2], element->uv_determinant,
					element->body_determinant,
					element->body_metric_uu, element->body_metric_uv, element->body_metric_vv,
					element->metric_uu, element->metric_uv, element->metric_vv,
					element->relative_determinant, element->rest_area);
			}
		}
	}

	return fclose(file) == 0;
}

static uint64_t silk_regarment_make_preset_hash(const SilkRegarmentFit *fit)
{
	static const char algorithm_id[] = "regarment-cpu-atlas-v3";
	uint64_t hash = UINT64_C(14695981039346656037);
	size_t zone_index;

	hash = silk_regarment_hash_bytes(hash, &fit->geometry_hash, sizeof(fit->geometry_hash));
	hash = silk_regarment_hash_bytes(hash, &fit->axis_swap, sizeof(fit->axis_swap));
	hash = silk_regarment_hash_bytes(hash, &fit->iterations, sizeof(fit->iterations));
	hash = silk_regarment_hash_bytes(hash, algorithm_id, sizeof(algorithm_id));
	for (zone_index = 0u; zone_index < SILK_REGARMENT_ZONE_COUNT; ++zone_index)
	{
		const SilkRegarmentZone *zone = &fit->zones[zone_index];
		size_t name_length = strlen(zone->name) + 1u;

		hash = silk_regarment_hash_bytes(hash, zone->name, name_length);
		hash = silk_regarment_hash_bytes(hash, &zone->anchor_y, sizeof(zone->anchor_y));
		hash = silk_regarment_hash_bytes(hash, &zone->course_min, sizeof(zone->course_min));
		hash = silk_regarment_hash_bytes(hash, &zone->course_max, sizeof(zone->course_max));
		hash = silk_regarment_hash_bytes(hash, &zone->wale_min, sizeof(zone->wale_min));
		hash = silk_regarment_hash_bytes(hash, &zone->wale_max, sizeof(zone->wale_max));
		hash = silk_regarment_hash_bytes(hash, &zone->course, sizeof(zone->course));
		hash = silk_regarment_hash_bytes(hash, &zone->wale, sizeof(zone->wale));
	}
	return hash;
}

static int silk_regarment_write_preset(
	const char *path,
	const SilkRegarmentFit *fit)
{
	FILE *file = fopen(path, "wb");
	size_t zone_index;

	if (file == NULL)
		return 0;
	fprintf(file, "schema,1\n");
	fprintf(file, "source_branch,native-d3d11-dev\n");
	fprintf(file, "algorithm_id,regarment-cpu-atlas-v3\n");
	fprintf(file, "geometry_hash,%016" PRIx64 "\n", fit->geometry_hash);
	fprintf(file, "preset_hash,%016" PRIx64 "\n", fit->preset_hash);
	fprintf(file, "denier,120\n");
	fprintf(file, "legacy_elastic,65\n");
	fprintf(file, "model_unit_scale_to_m,unknown\n");
	fprintf(file, "axis_mapping,%s\n", fit->axis_swap ? "U= wale,V=course" : "U=course,V=wale");
	fprintf(file, "atlas_iterations,%u\n", fit->iterations);
	fprintf(file, "\nzone,anchor_y,course_min,course_max,wale_min,wale_max,lambda_course,lambda_wale,provenance\n");
	for (zone_index = 0u; zone_index < SILK_REGARMENT_ZONE_COUNT; ++zone_index)
	{
		const SilkRegarmentZone *zone = &fit->zones[zone_index];
		fprintf(
			file,
			"%s,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f,VISUAL_PRIOR\n",
			zone->name, zone->anchor_y, zone->course_min, zone->course_max,
			zone->wale_min, zone->wale_max, zone->course, zone->wale);
	}
	return fclose(file) == 0;
}

static int silk_regarment_write_report(
	const char *path,
	const SilkRegarmentFit *fit)
{
	FILE *file = fopen(path, "wb");
	size_t chart_index;

	if (file == NULL)
		return 0;
	fprintf(file, "Garment recovery inverse-fit diagnostic\n");
	fprintf(file, "Status: provisional visual prior; not a measured material calibration.\n");
	fprintf(file, "Geometry hash: %016" PRIx64 "\n", fit->geometry_hash);
	fprintf(file, "Preset hash: %016" PRIx64 "\n", fit->preset_hash);
	fprintf(file, "Yarn linear density for nominal 120D: 1.333333333e-5 kg/m.\n");
	fprintf(file, "Model-space length unit: unknown; no SI length/stress conversion.\n");
	fprintf(file, "Legacy elastic setting: 65; not interpreted as a constitutive coefficient.\n");
	fprintf(file, "Axis assumption: %s\n", fit->axis_swap ? "U= wale, V=course" : "U=course, V=wale");
	fprintf(file, "2D atlas relaxation iterations: %u\n", fit->iterations);
	fprintf(file, "Rise graph: nodes=%zu, copies=%zu, adjacency=%zu, faces=%zu\n",
		fit->rise_graph.node_count, fit->rise_graph.copy_count,
		fit->rise_graph.adjacent_count, fit->rise_graph.face_count);
	fprintf(file, "\n");
	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		const SilkRegarmentChart *chart = &fit->charts[chart_index];
		fprintf(file, "Chart side %d\n", chart->mesh->side);
		fprintf(file, "  Vertices: %zu; triangles: %zu (base=%zu; rise-bridge=%zu)\n",
			chart->mesh->vertex_count, chart->triangle_count,
			chart->base_triangle_count,
			chart->triangle_count - chart->base_triangle_count);
		fprintf(file, "  Metric valid=%zu invalid=%zu (UV=%zu; body/support=%zu; rest/other=%zu)\n",
			chart->valid_count, chart->invalid_count, chart->invalid_uv_count,
			chart->invalid_body_count, chart->invalid_rest_count);
		fprintf(file, "  Invalid rise-bridge elements=%zu; ill-conditioned positive metrics=%zu\n",
			chart->rise_invalid_count, chart->ill_conditioned_count);
		fprintf(file, "  2D atlas triangles=%zu; invalid atlas triangles=%zu; inverted after fit=%zu\n",
			chart->atlas_triangle_count, chart->atlas_invalid_count, chart->atlas_inverted_count);
		fprintf(file, "  Unique atlas edges=%zu; mean/rms/max relative edge residual=%.8g / %.8g / %.8g\n",
			chart->edge_count, chart->edge_mean_relative_error,
			chart->edge_rms_relative_error, chart->edge_max_relative_error);
		fprintf(file, "  Mean worn/rest circumference=%.9f / %.9f model units\n",
			chart->worn_circumference_mean, chart->rest_circumference_mean);
		fprintf(file, "  Mean worn/rest axial length=%.9f / %.9f model units\n",
			chart->worn_axial_mean, chart->rest_axial_mean);
		if (isfinite(chart->rest_circumference_mean) &&
			isfinite(chart->rest_axial_mean) &&
			chart->rest_circumference_mean > 0.0 &&
			chart->rest_axial_mean > 0.0)
		{
			double flat_width_length_proxy =
				(chart->rest_circumference_mean * 0.5) / chart->rest_axial_mean;
			fprintf(
				file,
				"  Idealized ordinary-leg flat-width/axial-length proxy "
				"(0.5 * mean relaxed circumference / mean relaxed axial length): %.9f "
				"(dimensionless; not a full panty/rise silhouette)\n",
				flat_width_length_proxy);
		}
		else
		{
			fprintf(file, "  Idealized ordinary-leg flat-width/axial-length proxy: unavailable\n");
		}
		fprintf(file, "\n");
	}
	fprintf(file, "Scope limits:\n");
	fprintf(file, "  POM uses full U rings only below the saddle start row.\n");
	fprintf(file, "  Rise/panty panels remain diagnostic-only; no full-ring circumference is inferred there.\n");
	fprintf(file, "  The 2D pattern is a metric-constrained approximation, not a unique free-hanging 3D garment.\n");
	fprintf(file, "  Geometry/topology invalid elements are reported, not repaired or silently deleted from source.\n");
	return fclose(file) == 0;
}

static int silk_regarment_write_svg_atlas(
	const char *path,
	const SilkRegarmentChart *chart)
{
	const double canvas_width = 1200.0;
	const double canvas_height = 1200.0;
	const double margin = 32.0;
	double min_x = DBL_MAX;
	double max_x = -DBL_MAX;
	double min_y = DBL_MAX;
	double max_y = -DBL_MAX;
	double scale;
	double offset_x;
	double offset_y;
	FILE *file;
	size_t row_index;
	size_t column_index;
	size_t triangle_index;
	const size_t stride = (size_t)SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u;

	for (row_index = 0u; row_index < SILK_REGARMENT_POM_ROWS; ++row_index)
	{
		for (column_index = 0u; column_index <= SILK_GEOMETRY_LEG_GRID_COLUMNS; ++column_index)
		{
			size_t vertex_index = row_index * stride + column_index;
			double x = chart->atlas_x[vertex_index];
			double y = chart->atlas_y[vertex_index];

			if (!isfinite(x) || !isfinite(y))
				continue;
			if (x < min_x) min_x = x;
			if (x > max_x) max_x = x;
			if (y < min_y) min_y = y;
			if (y > max_y) max_y = y;
		}
	}
	if (!isfinite(min_x) || !isfinite(max_x) || !isfinite(min_y) || !isfinite(max_y) ||
		max_x <= min_x || max_y <= min_y)
		return 0;

	scale = fmin(
		(canvas_width - 2.0 * margin) / (max_x - min_x),
		(canvas_height - 2.0 * margin) / (max_y - min_y));
	offset_x = 0.5 * (canvas_width - (max_x - min_x) * scale) - min_x * scale;
	offset_y = 0.5 * (canvas_height - (max_y - min_y) * scale) - min_y * scale;
	file = fopen(path, "wb");
	if (file == NULL)
		return 0;

	fprintf(
		file,
		"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1200\" height=\"1200\" viewBox=\"0 0 1200 1200\">\n");
	fprintf(file, "<rect width=\"1200\" height=\"1200\" fill=\"#f7f7f4\"/>\n");
	fprintf(file, "<g transform=\"translate(0 1200) scale(1 -1)\">\n");
	for (triangle_index = 0u; triangle_index < chart->base_triangle_count; ++triangle_index)
	{
		const SilkRegarmentElement *element = &chart->elements[triangle_index];
		uint32_t a;
		uint32_t b;
		uint32_t c;
		uint32_t zone_index;
		const char *fill;

		if (!element->atlas_eligible)
			continue;
		a = element->vertex_indices[0];
		b = element->vertex_indices[1];
		c = element->vertex_indices[2];
		zone_index = element->zone_lower;
		if (zone_index >= SILK_REGARMENT_ZONE_COUNT)
			zone_index = SILK_REGARMENT_ZONE_COUNT - 1u;
		fill = element->valid ? silk_regarment_zone_colors[zone_index] : "#f2a4a4";
		if (!element->valid)
		{
			fprintf(
				file,
				"<polygon points=\"%.4f,%.4f %.4f,%.4f %.4f,%.4f\" fill=\"%s\" stroke=\"#a00000\" stroke-width=\"0.35\"/>\n",
				offset_x + chart->atlas_x[a] * scale, offset_y + chart->atlas_y[a] * scale,
				offset_x + chart->atlas_x[b] * scale, offset_y + chart->atlas_y[b] * scale,
				offset_x + chart->atlas_x[c] * scale, offset_y + chart->atlas_y[c] * scale,
				fill);
		}
		else
		{
			fprintf(
				file,
				"<polygon points=\"%.4f,%.4f %.4f,%.4f %.4f,%.4f\" fill=\"%s\" stroke=\"#666666\" stroke-width=\"0.25\"/>\n",
				offset_x + chart->atlas_x[a] * scale, offset_y + chart->atlas_y[a] * scale,
				offset_x + chart->atlas_x[b] * scale, offset_y + chart->atlas_y[b] * scale,
				offset_x + chart->atlas_x[c] * scale, offset_y + chart->atlas_y[c] * scale,
				fill);
		}
	}
	fprintf(file, "</g>\n");
	fprintf(file, "<text x=\"24\" y=\"28\" font-family=\"sans-serif\" font-size=\"18\" fill=\"#202020\">Rest-pattern estimate - side %d</text>\n",
		chart->mesh->side);
	fprintf(file, "<text x=\"24\" y=\"54\" font-family=\"sans-serif\" font-size=\"12\" fill=\"#444444\">Model units; U/V mapping and zone stretch are provisional VISUAL_PRIOR</text>\n");
	fprintf(file, "</svg>\n");
	return fclose(file) == 0;
}

static int silk_regarment_write_svg_worn(
	const char *path,
	const SilkRegarmentFit *fit)
{
	const double canvas_width = 1200.0;
	const double canvas_height = 1200.0;
	const double margin = 36.0;
	double min_x = DBL_MAX;
	double max_x = -DBL_MAX;
	double min_y = DBL_MAX;
	double max_y = -DBL_MAX;
	double scale;
	double offset_x;
	double offset_y;
	size_t chart_index;
	size_t vertex_index;
	size_t triangle_index;
	FILE *file;

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		const SilkStockingMesh *mesh = &fit->meshes[chart_index];
		for (vertex_index = 0u; vertex_index < mesh->index_count; ++vertex_index)
		{
			uint32_t source_vertex = mesh->indices[vertex_index];
			SilkVec3 point;
			if ((size_t)source_vertex >= mesh->vertex_count)
				continue;
			point = mesh->rest_positions[source_vertex];
			if (!silk_regarment_is_finite_vec3(point))
				continue;
			if ((double)point.y < min_y) min_y = (double)point.y;
			if ((double)point.y > max_y) max_y = (double)point.y;
			if ((double)point.x < min_x) min_x = (double)point.x;
			if ((double)point.x > max_x) max_x = (double)point.x;
		}
	}
	if (!isfinite(min_x) || !isfinite(max_x) || !isfinite(min_y) || !isfinite(max_y) ||
		max_x <= min_x || max_y <= min_y)
		return 0;
	scale = fmin(
		(canvas_width - 2.0 * margin) / (max_x - min_x),
		(canvas_height - 2.0 * margin) / (max_y - min_y));
	offset_x = 0.5 * (canvas_width - (max_x - min_x) * scale) - min_x * scale;
	offset_y = 0.5 * (canvas_height - (max_y - min_y) * scale) - min_y * scale;

	file = fopen(path, "wb");
	if (file == NULL)
		return 0;
	fprintf(file, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1200\" height=\"1200\" viewBox=\"0 0 1200 1200\">\n");
	fprintf(file, "<rect width=\"1200\" height=\"1200\" fill=\"#ffffff\"/>\n");
	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		const SilkRegarmentChart *chart = &fit->charts[chart_index];
		const SilkStockingMesh *mesh = chart->mesh;

		for (triangle_index = 0u; triangle_index < chart->triangle_count; ++triangle_index)
		{
			const SilkRegarmentElement *element = &chart->elements[triangle_index];
			SilkVec3 point_a;
			SilkVec3 point_b;
			SilkVec3 point_c;
			uint32_t a = element->vertex_indices[0];
			uint32_t b = element->vertex_indices[1];
			uint32_t c = element->vertex_indices[2];
			const char *fill = element->valid ? "#161616" : "#ef8d8d";

			if ((size_t)a >= mesh->vertex_count || (size_t)b >= mesh->vertex_count ||
				(size_t)c >= mesh->vertex_count)
				continue;
			point_a = mesh->rest_positions[a];
			point_b = mesh->rest_positions[b];
			point_c = mesh->rest_positions[c];
			if (!silk_regarment_is_finite_vec3(point_a) ||
				!silk_regarment_is_finite_vec3(point_b) ||
				!silk_regarment_is_finite_vec3(point_c))
				continue;
			fprintf(
				file,
				"<polygon points=\"%.4f,%.4f %.4f,%.4f %.4f,%.4f\" fill=\"%s\" stroke=\"#777777\" stroke-width=\"0.12\"/>\n",
				offset_x + (double)point_a.x * scale,
				canvas_height - (offset_y + (double)point_a.y * scale),
				offset_x + (double)point_b.x * scale,
				canvas_height - (offset_y + (double)point_b.y * scale),
				offset_x + (double)point_c.x * scale,
				canvas_height - (offset_y + (double)point_c.y * scale),
				fill);
		}
	}
	fprintf(file, "<text x=\"24\" y=\"28\" font-family=\"sans-serif\" font-size=\"18\" fill=\"#202020\">Worn support surface - front projection</text>\n");
	fprintf(file, "<text x=\"24\" y=\"52\" font-family=\"sans-serif\" font-size=\"12\" fill=\"#444444\">Existing body-support geometry; not a dressing equilibrium solve</text>\n");
	fprintf(file, "</svg>\n");
	return fclose(file) == 0;
}

static int silk_regarment_join_path(
	char output[SILK_REGARMENT_MAX_PATH],
	const char *directory,
	const char *filename)
{
	int written = snprintf(output, SILK_REGARMENT_MAX_PATH, "%s/%s", directory, filename);
	return written > 0 && written < (int)SILK_REGARMENT_MAX_PATH;
}

static int silk_regarment_make_directories(const char *directory)
{
	char path[SILK_REGARMENT_MAX_PATH];
	size_t length;
	size_t index;

	if (directory == NULL)
		return 0;
	length = strlen(directory);
	if (length == 0u || length >= sizeof(path))
		return 0;
	memcpy(path, directory, length + 1u);

	for (index = 1u; index <= length; ++index)
	{
		if (path[index] == '/' || path[index] == '\\' || path[index] == '\0')
		{
			char saved = path[index];
			path[index] = '\0';
			if (path[0] != '\0' && !(index == 2u && path[1] == ':'))
			{
				if (_mkdir(path) != 0 && errno != EEXIST)
					return 0;
			}
			path[index] = saved;
		}
	}
	return 1;
}

static int silk_regarment_parse_double(const char *text, double *value)
{
	char *end = NULL;
	double parsed;

	if (text == NULL || value == NULL)
		return 0;
	errno = 0;
	parsed = strtod(text, &end);
	if (errno != 0 || end == text || *end != '\0' || !isfinite(parsed))
		return 0;
	*value = parsed;
	return 1;
}

static int silk_regarment_parse_unsigned(const char *text, unsigned *value)
{
	char *end = NULL;
	unsigned long parsed;

	if (text == NULL || value == NULL)
		return 0;
	errno = 0;
	parsed = strtoul(text, &end, 10);
	if (errno != 0 || end == text || *end != '\0' || parsed > 500ul)
		return 0;
	*value = (unsigned)parsed;
	return 1;
}

static int silk_regarment_load_preset(
	SilkRegarmentFit *fit,
	const char *path)
{
	FILE *file;
	char line[512];
	uint32_t loaded_zone_mask = 0u;
	unsigned line_number = 0u;
	int saw_schema = 0;
	int saw_algorithm = 0;
	int saw_zone_header = 0;
	int success = 0;

	if (fit == NULL || path == NULL || path[0] == '\0')
		return 0;

	file = fopen(path, "rb");
	if (file == NULL)
	{
		fprintf(stderr, "ERROR: could not open preset: %s (errno=%d).\n", path, errno);
		return 0;
	}

	while (fgets(line, sizeof(line), file) != NULL)
	{
		size_t line_length = strlen(line);
		char *fields[9];
		char *cursor;
		size_t field_index;
		size_t zone_index;
		double anchor_y;
		double course_min;
		double course_max;
		double wale_min;
		double wale_max;
		double course;
		double wale;

		++line_number;
		if (line_length == sizeof(line) - 1u &&
			line[line_length - 1u] != '\n' && !feof(file))
		{
			fprintf(stderr, "ERROR: preset line is too long: %s:%u.\n", path, line_number);
			goto cleanup;
		}
		while (line_length > 0u &&
			(line[line_length - 1u] == '\n' || line[line_length - 1u] == '\r'))
		{
			line[--line_length] = '\0';
		}
		if (line_length == 0u)
			continue;

		if (strcmp(line, "schema,1") == 0)
		{
			saw_schema = 1;
			continue;
		}
		if (strcmp(line, "algorithm_id,regarment-cpu-atlas-v3") == 0)
		{
			saw_algorithm = 1;
			continue;
		}
		if (strcmp(
				line,
				"zone,anchor_y,course_min,course_max,wale_min,wale_max,lambda_course,lambda_wale,provenance") == 0)
		{
			if (!saw_schema || !saw_algorithm || saw_zone_header)
			{
				fprintf(stderr, "ERROR: incompatible or repeated preset header: %s:%u.\n",
					path, line_number);
				goto cleanup;
			}
			saw_zone_header = 1;
			continue;
		}
		if (!saw_zone_header)
			continue;

		cursor = line;
		for (field_index = 0u; field_index < 9u; ++field_index)
		{
			char *separator;

			fields[field_index] = cursor;
			separator = strchr(cursor, ',');
			if (field_index < 8u)
			{
				if (separator == NULL)
				{
					fprintf(stderr, "ERROR: malformed preset row: %s:%u.\n", path, line_number);
					goto cleanup;
				}
				*separator = '\0';
				cursor = separator + 1;
			}
			else if (separator != NULL)
			{
				fprintf(stderr, "ERROR: malformed preset row: %s:%u.\n", path, line_number);
				goto cleanup;
			}
		}

		for (zone_index = 0u; zone_index < SILK_REGARMENT_ZONE_COUNT; ++zone_index)
		{
			if (strcmp(fields[0], fit->zones[zone_index].name) == 0)
				break;
		}
		if (zone_index == SILK_REGARMENT_ZONE_COUNT ||
			(loaded_zone_mask & (UINT32_C(1) << zone_index)) != 0u ||
			strcmp(fields[8], "VISUAL_PRIOR") != 0 ||
			!silk_regarment_parse_double(fields[1], &anchor_y) ||
			!silk_regarment_parse_double(fields[2], &course_min) ||
			!silk_regarment_parse_double(fields[3], &course_max) ||
			!silk_regarment_parse_double(fields[4], &wale_min) ||
			!silk_regarment_parse_double(fields[5], &wale_max) ||
			!silk_regarment_parse_double(fields[6], &course) ||
			!silk_regarment_parse_double(fields[7], &wale) ||
			fabs(anchor_y - fit->zones[zone_index].anchor_y) > 0.000001 ||
			course_min < SILK_REGARMENT_MIN_LAMBDA ||
			course_max > SILK_REGARMENT_MAX_COURSE_LAMBDA || course_min > course_max ||
			wale_min < SILK_REGARMENT_MIN_LAMBDA ||
			wale_max > SILK_REGARMENT_MAX_WALE_LAMBDA || wale_min > wale_max ||
			course < SILK_REGARMENT_MIN_LAMBDA || course > SILK_REGARMENT_MAX_COURSE_LAMBDA ||
			wale < SILK_REGARMENT_MIN_LAMBDA || wale > SILK_REGARMENT_MAX_WALE_LAMBDA)
		{
			fprintf(stderr, "ERROR: invalid or duplicate preset zone row: %s:%u.\n",
				path, line_number);
			goto cleanup;
		}

		fit->zones[zone_index].course_min = course_min;
		fit->zones[zone_index].course_max = course_max;
		fit->zones[zone_index].wale_min = wale_min;
		fit->zones[zone_index].wale_max = wale_max;
		fit->zones[zone_index].course = course;
		fit->zones[zone_index].wale = wale;
		loaded_zone_mask |= UINT32_C(1) << zone_index;
	}

	if (ferror(file))
	{
		fprintf(stderr, "ERROR: failed while reading preset: %s.\n", path);
		goto cleanup;
	}
	if (!saw_schema || !saw_algorithm || !saw_zone_header ||
		loaded_zone_mask != ((UINT32_C(1) << SILK_REGARMENT_ZONE_COUNT) - 1u))
	{
		fprintf(stderr, "ERROR: preset must contain schema 1, algorithm v3, and all six zones: %s.\n",
			path);
		goto cleanup;
	}

	success = 1;

cleanup:
	if (fclose(file) != 0)
		success = 0;
	return success;
}

static int silk_regarment_override_zone(
	SilkRegarmentFit *fit,
	const char *argument)
{
	char buffer[160];
	char *first_separator;
	char *second_separator;
	size_t zone_index;
	double course;
	double wale;

	if (argument == NULL || strlen(argument) >= sizeof(buffer))
		return 0;
	strcpy(buffer, argument);
	first_separator = strchr(buffer, ':');
	if (first_separator == NULL)
		return 0;
	*first_separator = '\0';
	second_separator = strchr(first_separator + 1, ':');
	if (second_separator == NULL)
		return 0;
	*second_separator = '\0';

	for (zone_index = 0u; zone_index < SILK_REGARMENT_ZONE_COUNT; ++zone_index)
	{
		if (strcmp(buffer, fit->zones[zone_index].name) == 0)
			break;
	}
	if (zone_index == SILK_REGARMENT_ZONE_COUNT ||
		!silk_regarment_parse_double(first_separator + 1, &course) ||
		!silk_regarment_parse_double(second_separator + 1, &wale) ||
		course < SILK_REGARMENT_MIN_LAMBDA || course > SILK_REGARMENT_MAX_COURSE_LAMBDA ||
		wale < SILK_REGARMENT_MIN_LAMBDA || wale > SILK_REGARMENT_MAX_WALE_LAMBDA)
	{
		return 0;
	}

	fit->zones[zone_index].course = course;
	fit->zones[zone_index].wale = wale;
	return 1;
}

static void silk_regarment_print_usage(const char *program)
{
	fprintf(stderr,
		"Usage: %s [--out DIRECTORY] [--preset FILE] [--axis-swap] [--iterations 0..500]\n"
		"          [--set-zone NAME:COURSE:WALE]...\n"
		"Zones: ankle, calf, knee, upper_thigh, seat_rise, waistband\n"
		"Outputs: report.txt, preset.csv, pom.csv, axial_pom.csv, metrics.csv,\n"
		"         worn_front.svg, rest_atlas_left.svg, rest_atlas_right.svg\n"
		"Default output: tests/regarment/. Options are applied from left to right.\n"
		"All lengths remain in source model units. Zone parameters are visual priors.\n"
		"Course lambda range: [0.75, 3.5]; wale lambda range: [0.75, 2.0].\n",
		program != NULL ? program : "regarment.exe");
}

static void silk_regarment_destroy(SilkRegarmentFit *fit)
{
	size_t chart_index;

	if (fit == NULL)
		return;
	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		SilkRegarmentChart *chart = &fit->charts[chart_index];
		free(chart->elements);
		free(chart->atlas_x);
		free(chart->atlas_y);
		free(chart->edges);
		memset(chart, 0, sizeof(*chart));
	}
	silk_geometry_destroy_rise_stitch_graph(&fit->rise_graph);
	silk_geometry_destroy_stocking_mesh(&fit->meshes[0]);
	silk_geometry_destroy_stocking_mesh(&fit->meshes[1]);
}

static int silk_regarment_build_geometry(SilkRegarmentFit *fit)
{
	SilkProfileSet profiles = {0};
	SilkArchOffsetLookup arch_offsets = {0};
	SilkTightsCourseMap course_map = {0};

	if (!silk_profile_initialize(&profiles) ||
		!silk_geometry_prepare_arch_offsets(&profiles, &arch_offsets) ||
		!silk_geometry_prepare_tights_course_map(&course_map))
	{
		fprintf(stderr, "ERROR: failed to initialize source profile/course geometry.\n");
		return 0;
	}
	if (!silk_geometry_build_stocking_mesh(
			&profiles, &arch_offsets, &course_map, -1, &fit->meshes[0]) ||
		!silk_geometry_build_stocking_mesh(
			&profiles, &arch_offsets, &course_map, 1, &fit->meshes[1]))
	{
		fprintf(stderr, "ERROR: source stocking geometry construction failed.\n");
		return 0;
	}
	if (!silk_geometry_build_rise_stitch_graph(
			&fit->meshes[0], &fit->meshes[1], &fit->rise_graph))
	{
		fprintf(stderr, "ERROR: canonical rise-stitch graph construction failed.\n");
		return 0;
	}
	fit->geometry_hash = silk_regarment_geometry_hash(fit->meshes);
	return 1;
}

/*
 * POM generation populates the per-chart summary fields consumed by report.txt
 * and the final console summary, so this output pass requires mutable fit data.
 */
static int silk_regarment_write_outputs(
	SilkRegarmentFit *fit,
	const char *directory)
{
	char path[SILK_REGARMENT_MAX_PATH];
	FILE *pom_file;
	FILE *axial_file;
	size_t chart_index;

	if (!silk_regarment_join_path(path, directory, "pom.csv"))
		return 0;
	pom_file = fopen(path, "wb");
	if (pom_file == NULL)
		return 0;
	fprintf(
		pom_file,
		"side,row,mean_height_model_units,worn_circumference_model_units,"
		"estimated_relaxed_circumference_model_units,mean_lambda_u,valid_segments,full_ring\n");
	if (!silk_regarment_join_path(path, directory, "axial_pom.csv"))
	{
		fclose(pom_file);
		return 0;
	}
	axial_file = fopen(path, "wb");
	if (axial_file == NULL)
	{
		fclose(pom_file);
		return 0;
	}
	fprintf(
		axial_file,
		"side,column,worn_axial_length_model_units,estimated_relaxed_axial_length_model_units,"
		"valid_segments,full_column\n");

	for (chart_index = 0u; chart_index < 2u; ++chart_index)
	{
		if (!silk_regarment_calculate_pom(
				fit, &fit->charts[chart_index], pom_file, axial_file))
		{
			fclose(pom_file);
			fclose(axial_file);
			return 0;
		}
	}
	{
		int pom_close_status = fclose(pom_file);
		int axial_close_status = fclose(axial_file);
		if (pom_close_status != 0 || axial_close_status != 0)
			return 0;
	}

	if (!silk_regarment_join_path(path, directory, "metrics.csv") ||
		!silk_regarment_write_metrics(path, fit))
		return 0;
	if (!silk_regarment_join_path(path, directory, "preset.csv") ||
		!silk_regarment_write_preset(path, fit))
		return 0;
	if (!silk_regarment_join_path(path, directory, "report.txt") ||
		!silk_regarment_write_report(path, fit))
		return 0;
	if (!silk_regarment_join_path(path, directory, "worn_front.svg") ||
		!silk_regarment_write_svg_worn(path, fit))
		return 0;

	if (!silk_regarment_join_path(path, directory, "rest_atlas_left.svg") ||
		!silk_regarment_write_svg_atlas(path, &fit->charts[0]))
		return 0;
	if (!silk_regarment_join_path(path, directory, "rest_atlas_right.svg") ||
		!silk_regarment_write_svg_atlas(path, &fit->charts[1]))
		return 0;
	return 1;
}

static int silk_regarment_run(int argc, char **argv)
{
	SilkRegarmentFit fit = {0};
	const char *output_directory = "tests/regarment";
	size_t zone_index;
	unsigned iterations = SILK_REGARMENT_DEFAULT_ITERATIONS;
	int argument_index;
	int success = 0;

	memcpy(
		fit.zones, silk_regarment_default_zones, sizeof(fit.zones));
	fit.iterations = iterations;

	for (argument_index = 1; argument_index < argc; ++argument_index)
	{
		if (strcmp(argv[argument_index], "--help") == 0 ||
			strcmp(argv[argument_index], "-h") == 0)
		{
			silk_regarment_print_usage(argv[0]);
			return 0;
		}
		else if (strcmp(argv[argument_index], "--out") == 0 &&
			argument_index + 1 < argc)
		{
			output_directory = argv[++argument_index];
		}
		else if (strcmp(argv[argument_index], "--preset") == 0 &&
			argument_index + 1 < argc)
		{
			if (!silk_regarment_load_preset(&fit, argv[++argument_index]))
				goto cleanup;
		}
		else if (strcmp(argv[argument_index], "--axis-swap") == 0)
		{
			fit.axis_swap = 1;
		}
		else if (strcmp(argv[argument_index], "--iterations") == 0 &&
			argument_index + 1 < argc)
		{
			if (!silk_regarment_parse_unsigned(argv[++argument_index], &iterations))
			{
				fprintf(stderr, "ERROR: --iterations must be an integer in [0, 500].\n");
				goto cleanup;
			}
			fit.iterations = iterations;
		}
		else if (strcmp(argv[argument_index], "--set-zone") == 0 &&
			argument_index + 1 < argc)
		{
			if (!silk_regarment_override_zone(&fit, argv[++argument_index]))
			{
				fprintf(stderr, "ERROR: invalid --set-zone; expected NAME:COURSE:WALE (course [0.75, 3.5], wale [0.75, 2.0]).\n");
				goto cleanup;
			}
		}
		else
		{
			fprintf(stderr, "ERROR: unknown or incomplete argument: %s\n", argv[argument_index]);
			silk_regarment_print_usage(argv[0]);
			goto cleanup;
		}
	}

	for (zone_index = 0u; zone_index < SILK_REGARMENT_ZONE_COUNT; ++zone_index)
	{
		const SilkRegarmentZone *zone = &fit.zones[zone_index];
		if (!isfinite(zone->course) || !isfinite(zone->wale) ||
			zone->course < SILK_REGARMENT_MIN_LAMBDA ||
			zone->course > SILK_REGARMENT_MAX_COURSE_LAMBDA ||
			zone->wale < SILK_REGARMENT_MIN_LAMBDA ||
			zone->wale > SILK_REGARMENT_MAX_WALE_LAMBDA ||
			(zone_index > 0u && zone->anchor_y <= fit.zones[zone_index - 1u].anchor_y))
		{
			fprintf(stderr, "ERROR: invalid zone preset at %s.\n", zone->name);
			goto cleanup;
		}
	}

	if (!silk_regarment_make_directories(output_directory))
	{
		fprintf(stderr, "ERROR: could not create output directory: %s (errno=%d).\n",
			output_directory, errno);
		goto cleanup;
	}
	if (!silk_regarment_build_geometry(&fit))
		goto cleanup;

	fit.preset_hash = silk_regarment_make_preset_hash(&fit);

	for (zone_index = 0u; zone_index < 2u; ++zone_index)
	{
		if (!silk_regarment_analyze_chart(
				&fit, &fit.charts[zone_index], &fit.meshes[zone_index], fit.iterations))
		{
			fprintf(stderr, "ERROR: inverse analysis failed for chart %d.\n",
				fit.meshes[zone_index].side);
			goto cleanup;
		}
	}

	if (!silk_regarment_write_outputs(&fit, output_directory))
	{
		fprintf(stderr, "ERROR: failed to write one or more diagnostic outputs to %s.\n",
			output_directory);
		goto cleanup;
	}

	printf("Garment recovery diagnostic complete.\n");
	printf("Output directory: %s\n", output_directory);
	printf("Geometry hash: %016" PRIx64 "; preset hash: %016" PRIx64 "\n",
		fit.geometry_hash, fit.preset_hash);
	printf("Rise graph: nodes=%zu copies=%zu faces=%zu\n",
		fit.rise_graph.node_count, fit.rise_graph.copy_count, fit.rise_graph.face_count);
	for (zone_index = 0u; zone_index < 2u; ++zone_index)
	{
		const SilkRegarmentChart *chart = &fit.charts[zone_index];
		printf(
			"Side %d: triangles=%zu valid=%zu invalid=%zu rise-invalid=%zu; "
			"atlas triangles=%zu edge RMS residual=%.6g; "
			"mean worn/rest circumference=%.6f/%.6f; "
			"mean worn/rest axial=%.6f/%.6f model units\n",
			chart->mesh->side, chart->triangle_count, chart->valid_count,
			chart->invalid_count, chart->rise_invalid_count,
			chart->atlas_triangle_count, chart->edge_rms_relative_error,
			chart->worn_circumference_mean, chart->rest_circumference_mean,
			chart->worn_axial_mean, chart->rest_axial_mean);
	}
	printf("120D is recorded as yarn linear density only; lambda values remain VISUAL_PRIOR.\n");
	success = 1;

cleanup:
	silk_regarment_destroy(&fit);
	return success ? 0 : 1;
}

int main(int argc, char **argv)
{
	return silk_regarment_run(argc, argv);
}
