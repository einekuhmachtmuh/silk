#ifndef SILK_GEOMETRY_H
#define SILK_GEOMETRY_H

#include <stddef.h>
#include <stdint.h>

#include "silk_types.h"

#define SILK_GEOMETRY_ARCH_SAMPLE_COUNT 256u
#define SILK_GEOMETRY_ARCH_OFFSET_COUNT (SILK_GEOMETRY_ARCH_SAMPLE_COUNT + 1u)
#define SILK_GEOMETRY_ARCH_CONTOUR_COUNT 321u
#define SILK_GEOMETRY_LEG_OPENING_POINT_COUNT 36u

struct SilkProfileSet;

typedef struct SilkCurveView
{
	const float *landmark_x;
	const float *values;
	const float *slopes;
	size_t point_count;
	size_t column_count;
} SilkCurveView;

typedef struct SilkTorsoSection
{
	float width;
	float front;
	float back;
} SilkTorsoSection;

typedef struct SilkLegCenter
{
	float x;
	float z;
} SilkLegCenter;

typedef struct SilkArchOffsetLookup
{
	double offsets[SILK_GEOMETRY_ARCH_OFFSET_COUNT];
	int initialized;
} SilkArchOffsetLookup;

typedef struct SilkTightsCourseMap
{
	float opening_slopes[SILK_GEOMETRY_LEG_OPENING_POINT_COUNT];
	int initialized;
} SilkTightsCourseMap;

typedef struct SilkTightsCourse
{
	float theta_radians;
	float course_offset;
	float height;
} SilkTightsCourse;

int silk_geometry_build_curve_slopes(
	const float *landmark_x,
	const float *values,
	size_t point_count,
	size_t column_count,
	float *slopes);

int silk_geometry_sample_curve(const SilkCurveView *curve, float x, size_t column, float *result);

/* Profile-derived sections and centers use silk.html model-space units. */
int silk_geometry_sample_torso_section(
	const struct SilkProfileSet *profiles,
	float y,
	SilkTorsoSection *result);

int silk_geometry_sample_leg_center(
	const struct SilkProfileSet *profiles,
	float y,
	int side,
	SilkLegCenter *result);

int silk_geometry_sample_half_depth(
	const struct SilkProfileSet *profiles,
	float y,
	float *result);

/* sin_angle/cos_angle are the source surface's angular direction components. */
int silk_geometry_sample_pelvic_surface(
	float y,
	float sin_angle,
	float cos_angle,
	const SilkTorsoSection *section,
	SilkVec3 *result);

int silk_geometry_sample_half_pelvis(
	const struct SilkProfileSet *profiles,
	float y,
	int side,
	float sin_angle,
	float cos_angle,
	SilkVec3 *result);

int silk_geometry_sample_adductor_width(
	const SilkCurveView *thigh_arch,
	float y,
	float medial,
	float cosine,
	float *result);

/* Scalar thigh surface and contour-derived inner-arch lookup. */
int silk_geometry_sample_thigh_surface(
	const struct SilkProfileSet *profiles,
	float u,
	float v,
	int side,
	SilkVec3 *result);

int silk_geometry_prepare_arch_offsets(
	const struct SilkProfileSet *profiles,
	SilkArchOffsetLookup *lookup);

int silk_geometry_sample_arch_offset(
	const SilkArchOffsetLookup *lookup,
	float angle_radians,
	float *result);

/* Full source-ordered leg surface correction; arch offsets must be prepared first. */
int silk_geometry_sample_leg_point(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	float u,
	float v,
	int side,
	float gap,
	SilkVec3 *result);

/* Invert the leg surface to a body-local height slice using at most six iterations. */
int silk_geometry_sample_leg_section_point(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	float u,
	float y,
	int side,
	float gap,
	SilkVec3 *result);

/* Prepare once, then reuse the immutable source leg-opening course map. */
int silk_geometry_prepare_tights_course_map(SilkTightsCourseMap *map);
int silk_geometry_sample_tights_course(
	const SilkTightsCourseMap *map,
	float u,
	float v,
	int side,
	SilkTightsCourse *result);

/* Sample the source tightsSupport surface for the rise/upper-chart region. */
int silk_geometry_sample_tights_support(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	const SilkTightsCourseMap *course_map,
	float theta_radians,
	int side,
	float y,
	SilkVec3 *result);


#define SILK_GEOMETRY_LEG_GRID_COLUMNS 128u
#define SILK_GEOMETRY_LEG_GRID_ROWS 140u
#define SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT \
	((SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) * (SILK_GEOMETRY_LEG_GRID_ROWS + 1u))
#define SILK_GEOMETRY_LEG_SADDLE_START_ROW 114u
#define SILK_GEOMETRY_LEG_SADDLE_END_ROW 123u

typedef struct SilkGeometryMesh
{
	SilkVec3 *positions;
	SilkVec3 *normals;
	float *uvs;
	uint32_t *indices;
	size_t vertex_count;
	size_t index_count;
	SilkVec3 bounds_center;
	float bounds_radius;
	int side;
} SilkGeometryMesh;

typedef struct SilkStockingMesh
{
	SilkVec3 *rest_positions;
	SilkVec3 *rest_normals;
	SilkVec3 *rest_wale;
	float *uvs;
	float *stretch;
	uint32_t *indices;
	size_t vertex_count;
	size_t index_count;
	SilkVec3 bounds_center;
	float bounds_radius;
	int side;
} SilkStockingMesh;

/*
 * The destination must be zero-initialized (or previously destroyed).
 * Failure leaves it unchanged; successful output owns all four arrays.
 */
int silk_geometry_build_leg_skin_mesh(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	int side,
	SilkGeometryMesh *result);

void silk_geometry_destroy_mesh(SilkGeometryMesh *mesh);

/*
 * The destination must be zero-initialized (or previously destroyed).
 * Success transfers ownership of all arrays; failure leaves it unchanged.
 */
int silk_geometry_build_stocking_mesh(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	const SilkTightsCourseMap *course_map,
	int side,
	SilkStockingMesh *result);

void silk_geometry_destroy_stocking_mesh(SilkStockingMesh *mesh);

#endif
