#ifndef SILK_HOSIERY_INTRINSIC_H
#define SILK_HOSIERY_INTRINSIC_H

#include <stdint.h>

#include "geometry.h"

#define SILK_HOSIERY_INTRINSIC_ZONE_COUNT 6u
#define SILK_HOSIERY_INTRINSIC_SCHEMA_VERSION 1u
#define SILK_HOSIERY_INTRINSIC_HEADER_SIZE 92u

typedef enum SilkHosieryProvenance
{
	SILK_HOSIERY_PROVENANCE_SOURCE_FIXED = 1u,
	SILK_HOSIERY_PROVENANCE_GEOMETRY_DERIVED = 2u,
	SILK_HOSIERY_PROVENANCE_LITERATURE_PRIOR = 3u,
	SILK_HOSIERY_PROVENANCE_VISUAL_PRIOR = 4u,
	SILK_HOSIERY_PROVENANCE_UNKNOWN = 5u
} SilkHosieryProvenance;

typedef enum SilkHosieryIntrinsicFailureCode
{
	SILK_HOSIERY_INTRINSIC_FAILURE_NONE = 0u,
	SILK_HOSIERY_INTRINSIC_FAILURE_INVALID_ARGUMENT = 1u,
	SILK_HOSIERY_INTRINSIC_FAILURE_DESTINATION_NOT_EMPTY = 2u,
	SILK_HOSIERY_INTRINSIC_FAILURE_MESH_METADATA_INVALID = 3u,
	SILK_HOSIERY_INTRINSIC_FAILURE_RISE_GRAPH_METADATA_INVALID = 4u,
	SILK_HOSIERY_INTRINSIC_FAILURE_COUNT_OVERFLOW = 5u,
	SILK_HOSIERY_INTRINSIC_FAILURE_ALLOCATION = 6u,
	SILK_HOSIERY_INTRINSIC_FAILURE_VERTEX_POSITION_NONFINITE = 7u,
	SILK_HOSIERY_INTRINSIC_FAILURE_VERTEX_UV_NONFINITE = 8u,
	SILK_HOSIERY_INTRINSIC_FAILURE_VERTEX_UV_OUT_OF_RANGE = 9u,
	SILK_HOSIERY_INTRINSIC_FAILURE_VERTEX_RISE_ID_INVALID = 10u,
	SILK_HOSIERY_INTRINSIC_FAILURE_INDEX_OUT_OF_RANGE = 11u,
	SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_INPUT_INVALID = 12u,
	SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_INDEX_OUT_OF_RANGE = 13u,
	SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_POSITION_NONFINITE = 14u,
	SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_UV_NONFINITE = 15u,
	SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_UV_DEGENERATE = 16u,
	SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_TANGENT_NONFINITE = 17u,
	SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_BODY_METRIC_INVALID = 18u,
	SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_ZONE_SAMPLE_INVALID = 19u,
	SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_REST_METRIC_INVALID = 20u,
	SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_REST_AREA_INVALID = 21u,
	SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_REST_TANGENT_NONFINITE = 22u,
	SILK_HOSIERY_INTRINSIC_FAILURE_RISE_NODE_INVALID = 23u,
	SILK_HOSIERY_INTRINSIC_FAILURE_RISE_COPY_INVALID = 24u,
	SILK_HOSIERY_INTRINSIC_FAILURE_RISE_ADJACENCY_INVALID = 25u,
	SILK_HOSIERY_INTRINSIC_FAILURE_RISE_FACE_INVALID = 26u,
	SILK_HOSIERY_INTRINSIC_FAILURE_FINAL_VALIDATION_FAILED = 27u,
	SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_METADATA_INVALID = 28u,
	SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_ZONE_INVALID = 29u,
	SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_CHART_METADATA_INVALID = 30u,
	SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_VERTEX_INVALID = 31u,
	SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_INDEX_INVALID = 32u,
	SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_ELEMENT_VERTEX_MISMATCH = 33u,
	SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_ELEMENT_FIELD_INVALID = 34u,
	SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_ELEMENT_METRIC_INVALID = 35u,
	SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_RISE_NODE_INVALID = 36u,
	SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_RISE_COPY_INVALID = 37u,
	SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_RISE_ADJACENCY_INVALID = 38u,
	SILK_HOSIERY_INTRINSIC_FAILURE_VALIDATION_RISE_FACE_INVALID = 39u,
	SILK_HOSIERY_INTRINSIC_FAILURE_ELEMENT_BODY_METRIC_NOT_POSITIVE_DEFINITE = 40u
} SilkHosieryIntrinsicFailureCode;

typedef struct SilkHosieryIntrinsicDiagnostic
{
	SilkHosieryIntrinsicFailureCode code;
	uint32_t chart_index;
	uint64_t item_index;
	uint32_t vertex_indices[3];
	double uv_du1;
	double uv_dv1;
	double uv_du2;
	double uv_dv2;
	double uv_determinant;
	double vertex_positions[3][3];
	double vertex_uvs[3][2];
	double support_triangle_area;
	double support_triangle_quality;
	double support_edge_lengths[3];
	double centroid_y;
	double body_metric_uu;
	double body_metric_uv;
	double body_metric_vv;
	double body_metric_determinant;
	double body_metric_relative_determinant;
	double zone_lower;
	double zone_upper;
	double zone_blend;
	double lambda_course;
	double lambda_wale;
	double rest_metric_uu;
	double rest_metric_uv;
	double rest_metric_vv;
	double rest_metric_determinant;
	double rest_area;
} SilkHosieryIntrinsicDiagnostic;

typedef struct SilkHosieryZonePrior
{
	float anchor_y;
	float lambda_course_min;
	float lambda_course_max;
	float lambda_wale_min;
	float lambda_wale_max;
	uint32_t anchor_provenance;
	uint32_t fit_provenance;
} SilkHosieryZonePrior;

typedef struct SilkHosieryIntrinsicVertex
{
	float u;
	float v;
	uint32_t rise_id;
} SilkHosieryIntrinsicVertex;

typedef struct SilkHosieryIntrinsicNode
{
	SilkVec3 support_position;
	uint32_t copy_offset;
	uint32_t copy_count;
	uint32_t adjacent_offset;
	uint32_t adjacent_count;
	uint32_t face_offset;
	uint32_t face_count;
} SilkHosieryIntrinsicNode;

typedef struct SilkHosieryIntrinsicCopy
{
	uint32_t chart_index;
	uint32_t vertex_index;
} SilkHosieryIntrinsicCopy;

typedef struct SilkHosieryIntrinsicFace
{
	uint32_t chart_index;
	uint32_t index_offset;
} SilkHosieryIntrinsicFace;

typedef struct SilkHosieryIntrinsicElement
{
	uint32_t vertex_indices[3];
	uint32_t zone_lower;
	uint32_t zone_upper;
	float zone_blend;
	float lambda_course;
	float lambda_wale;
	float metric_uu;
	float metric_uv;
	float metric_vv;
	float rest_area;
	SilkVec3 rest_course_tangent;
	SilkVec3 rest_wale_tangent;
} SilkHosieryIntrinsicElement;

typedef struct SilkHosieryIntrinsicRest
{
	SilkHosieryZonePrior zones[SILK_HOSIERY_INTRINSIC_ZONE_COUNT];
	uint32_t vertex_count[2];
	uint32_t index_count[2];
	uint32_t element_count[2];
	SilkHosieryIntrinsicVertex *vertices[2];
	uint32_t *indices[2];
	SilkHosieryIntrinsicElement *elements[2];
	uint32_t rise_node_count;
	uint32_t rise_copy_count;
	uint32_t rise_adjacent_count;
	uint32_t rise_face_count;
	SilkHosieryIntrinsicNode *rise_nodes;
	SilkHosieryIntrinsicCopy *rise_copies;
	uint32_t *rise_adjacent_ids;
	SilkHosieryIntrinsicFace *rise_faces;
	uint64_t geometry_hash;
	uint64_t preset_hash;
	int initialized;
} SilkHosieryIntrinsicRest;

typedef struct SilkHosieryIntrinsicFileInfo
{
	uint64_t payload_size;
	uint64_t geometry_hash;
	uint64_t preset_hash;
	uint32_t vertex_count[2];
	uint32_t index_count[2];
	uint32_t element_count[2];
	uint32_t rise_node_count;
	uint32_t rise_copy_count;
	uint32_t rise_adjacent_count;
	uint32_t rise_face_count;
	uint32_t payload_crc32;
} SilkHosieryIntrinsicFileInfo;

/* Diagnostic metadata uses UINT32_MAX / UINT64_MAX when no item applies. */
void silk_hosiery_intrinsic_diagnostic_reset(SilkHosieryIntrinsicDiagnostic *diagnostic);
const char *silk_hosiery_intrinsic_failure_name(SilkHosieryIntrinsicFailureCode code);

/* Destination must be zero-initialized or previously destroyed. */
int silk_hosiery_intrinsic_build_ex(
	const SilkStockingMesh meshes[2],
	const SilkRiseStitchGraph *rise_graph,
	SilkHosieryIntrinsicRest *result,
	SilkHosieryIntrinsicDiagnostic *diagnostic);

int silk_hosiery_intrinsic_build(
	const SilkStockingMesh meshes[2],
	const SilkRiseStitchGraph *rise_graph,
	SilkHosieryIntrinsicRest *result);

int silk_hosiery_intrinsic_validate(const SilkHosieryIntrinsicRest *rest);
int silk_hosiery_intrinsic_validate_ex(
	const SilkHosieryIntrinsicRest *rest,
	SilkHosieryIntrinsicDiagnostic *diagnostic);
void silk_hosiery_intrinsic_destroy(SilkHosieryIntrinsicRest *rest);

/* Writes an explicit little-endian, CRC-protected build intermediate. */
int silk_hosiery_intrinsic_write(
	const char *path,
	const SilkHosieryIntrinsicRest *rest);

/* expected hashes must match; pass 0 only when intentionally not checking one. */
int silk_hosiery_intrinsic_validate_file(
	const char *path,
	uint64_t expected_geometry_hash,
	uint64_t expected_preset_hash,
	SilkHosieryIntrinsicFileInfo *result);

#endif
