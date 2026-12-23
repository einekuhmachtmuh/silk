#ifndef SILK_GEOMETRY_H
#define SILK_GEOMETRY_H

#include <stddef.h>
#include <stdint.h>

#include "silk_types.h"

#define SILK_GEOMETRY_ARCH_SAMPLE_COUNT 256u
#define SILK_GEOMETRY_ARCH_OFFSET_COUNT (SILK_GEOMETRY_ARCH_SAMPLE_COUNT + 1u)
#define SILK_GEOMETRY_ARCH_CONTOUR_COUNT 321u
#define SILK_GEOMETRY_LEG_OPENING_POINT_COUNT 36u
#define SILK_GEOMETRY_LEG_COLLIDER_ROW_INTERVALS 256u
#define SILK_GEOMETRY_LEG_COLLIDER_ROW_COUNT (SILK_GEOMETRY_LEG_COLLIDER_ROW_INTERVALS + 1u)
#define SILK_GEOMETRY_LEG_COLLIDER_ANGLE_INTERVALS 128u
#define SILK_GEOMETRY_LEG_COLLIDER_ANGLE_COUNT (SILK_GEOMETRY_LEG_COLLIDER_ANGLE_INTERVALS + 1u)
#define SILK_GEOMETRY_LEG_COLLIDER_BOUND_PADDING 0.032f
#define SILK_GEOMETRY_LEG_COLLIDER_OWN_PADDING 0.005f
#define SILK_GEOMETRY_LEG_COLLIDER_PEER_PADDING 0.010f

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
/* Reject heights outside the closed leg-chart interval [0, 3.92]. */
int silk_geometry_sample_leg_pose_travel(
	const struct SilkProfileSet *profiles,
	float y,
	int side,
	SilkVec3 *result);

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

/*
 * Sample the source tightsSupport surface for the rise/upper-chart region.
 * Float-rounded +/-pi endpoints are accepted and canonicalized to +/-pi.
 */
int silk_geometry_sample_tights_support(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	const SilkTightsCourseMap *course_map,
	float theta_radians,
	int side,
	float y,
	SilkVec3 *result);



/* Source profile extent used by leg charts and the pelvis transition. */
#define SILK_GEOMETRY_TORSO_HEIGHT 3.92
#define SILK_GEOMETRY_LEG_MIN_HEIGHT 0.0f
#define SILK_GEOMETRY_LEG_MAX_HEIGHT ((float)SILK_GEOMETRY_TORSO_HEIGHT)
#define SILK_GEOMETRY_TORSO_YOKE_COLUMNS 168u
#define SILK_GEOMETRY_TORSO_YOKE_ROWS 22u
#define SILK_GEOMETRY_ABDOMEN_COLUMNS 168u
#define SILK_GEOMETRY_ABDOMEN_ROWS 100u
#define SILK_GEOMETRY_TORSO_YOKE_VERTEX_COUNT \
	((SILK_GEOMETRY_TORSO_YOKE_COLUMNS + 1u) * \
		(SILK_GEOMETRY_TORSO_YOKE_ROWS + 1u))
#define SILK_GEOMETRY_TORSO_YOKE_INDEX_COUNT \
	(SILK_GEOMETRY_TORSO_YOKE_COLUMNS * SILK_GEOMETRY_TORSO_YOKE_ROWS * 6u)
#define SILK_GEOMETRY_ABDOMEN_VERTEX_COUNT \
	((SILK_GEOMETRY_ABDOMEN_COLUMNS + 1u) * \
		(SILK_GEOMETRY_ABDOMEN_ROWS + 1u))
#define SILK_GEOMETRY_ABDOMEN_INDEX_COUNT \
	(SILK_GEOMETRY_ABDOMEN_COLUMNS * SILK_GEOMETRY_ABDOMEN_ROWS * 6u)
#define SILK_GEOMETRY_LEG_GRID_COLUMNS 128u
#define SILK_GEOMETRY_LEG_GRID_ROWS 140u
#define SILK_GEOMETRY_BRIEFS_PANEL_ROWS 64u
#define SILK_GEOMETRY_LEG_GRID_VERTEX_COUNT \
	((SILK_GEOMETRY_LEG_GRID_COLUMNS + 1u) * (SILK_GEOMETRY_LEG_GRID_ROWS + 1u))
#define SILK_GEOMETRY_LEG_SADDLE_START_ROW 114u
#define SILK_GEOMETRY_LEG_SADDLE_END_ROW 123u
#define SILK_GEOMETRY_PELVIC_SADDLE_COLUMNS 16u
#define SILK_GEOMETRY_PELVIC_SADDLE_INTERVALS \
	(SILK_GEOMETRY_LEG_GRID_COLUMNS / 4u)
#define SILK_GEOMETRY_PELVIC_SADDLE_SIDE_INTERVALS \
	(SILK_GEOMETRY_LEG_SADDLE_END_ROW - SILK_GEOMETRY_LEG_SADDLE_START_ROW)
#define SILK_GEOMETRY_PELVIC_SADDLE_ROWS \
	(SILK_GEOMETRY_PELVIC_SADDLE_INTERVALS + \
		2u * SILK_GEOMETRY_PELVIC_SADDLE_SIDE_INTERVALS)
#define SILK_GEOMETRY_PELVIC_SADDLE_VERTEX_COUNT \
	((SILK_GEOMETRY_PELVIC_SADDLE_COLUMNS + 1u) * \
		(SILK_GEOMETRY_PELVIC_SADDLE_ROWS + 1u))
#define SILK_GEOMETRY_PELVIC_SADDLE_INDEX_COUNT \
	(SILK_GEOMETRY_PELVIC_SADDLE_COLUMNS * \
		SILK_GEOMETRY_PELVIC_SADDLE_ROWS * 6u)
#define SILK_GEOMETRY_RISE_BAND_COUNT 8u
#define SILK_GEOMETRY_INVALID_RISE_ID UINT32_MAX
#define SILK_GEOMETRY_RISE_STATION_COUNT \
	(2u * (SILK_GEOMETRY_LEG_SADDLE_END_ROW - SILK_GEOMETRY_LEG_SADDLE_START_ROW) + \
		SILK_GEOMETRY_LEG_GRID_COLUMNS / 4u + 1u)
#define SILK_GEOMETRY_RISE_BRIDGE_INDEX_COUNT \
	(SILK_GEOMETRY_RISE_BAND_COUNT * (SILK_GEOMETRY_RISE_STATION_COUNT - 1u) * 6u)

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
	int side; /* -1/+1 for a leg chart; 0 for shared geometry. */
} SilkGeometryMesh;

/*
 * The cropped source torso consists of the lower yoke and navel/abdomen skin.
 * height_above_band is the source's per-vertex heightAboveBand shader input.
 */
typedef struct SilkTorsoGeometry
{
	SilkGeometryMesh yoke;
	SilkGeometryMesh abdomen;
	float *height_above_band;
	size_t height_above_band_count;
	int initialized;
} SilkTorsoGeometry;

typedef struct SilkLegColliderRow
{
	float center_x;
	float center_z;
	float bind_center_x;
	float bind_center_z;
	float pose_travel_x;
	float pose_travel_z;
	float radial[SILK_GEOMETRY_LEG_COLLIDER_ANGLE_COUNT];
	float bound;
} SilkLegColliderRow;

typedef struct SilkLegCollider
{
	SilkLegColliderRow *rows;
	size_t row_count;
	float pose_amount;
	int side;
	int initialized;
} SilkLegCollider;

typedef struct SilkLegColliders
{
	SilkLegCollider legs[2]; /* index 0 is side=-1; index 1 is side=+1. */
	int initialized;
} SilkLegColliders;

typedef struct SilkLegColliderSample
{
	float center_x;
	float center_z;
	float surface_radius;
	float broadphase_bound;
} SilkLegColliderSample;

typedef struct SilkLegColliderBroadphase
{
	float center_x;
	float center_z;
	float radial_bound;
} SilkLegColliderBroadphase;

/*
 * Build both source radial tables transactionally. The destination must be
 * zero-initialized or previously destroyed; side -1 is stored at legs[0].
 */
int silk_geometry_build_leg_colliders(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	SilkLegColliders *result);

/*
 * Sample interpolated center and conservative radial bound at body-local y.
 * This height-only query does not evaluate angular coordinates. The result is
 * a CPU collision broadphase only, not a hosiery material/shader input.
 */
int silk_geometry_sample_leg_collider_broadphase(
	const SilkLegColliders *colliders,
	int side,
	float y,
	SilkLegColliderBroadphase *result);

/*
 * Sample radius and center at body-local y and an x/z radial direction.
 * peer selects the source peer-leg clearance; it does not perform projection.
 */
int silk_geometry_sample_leg_collider(
	const SilkLegColliders *colliders,
	int side,
	float y,
	float direction_x,
	float direction_z,
	int peer,
	SilkLegColliderSample *result);

/* Move only the sampled row centers; radial data and bounds remain immutable. */
int silk_geometry_update_leg_collider_pose(
	SilkLegColliders *colliders,
	int side,
	float pose_amount);

void silk_geometry_destroy_leg_colliders(SilkLegColliders *colliders);

/*
 * Sample the source modalBriefs fitted panel at its azimuth and lower-to-waist
 * parameter. Skin charts must be the source U=128/V=140 side=-1/+1 meshes.
 * The result is written only after every source interpolation succeeds.
 */
int silk_geometry_sample_briefs_surface(
	const struct SilkProfileSet *profiles,
	const SilkTightsCourseMap *course_map,
	const SilkGeometryMesh *left_skin,
	const SilkGeometryMesh *right_skin,
	float theta_radians,
	int side,
	float t,
	SilkVec3 *result);

/*
 * Build the opaque source modalBriefs mesh: paired 64-row panels, pelvic
 * saddle sewing, under-seat bridge and waist/leg-opening bindings. The skin
 * charts and pelvic saddle must be the matching source geometry owners.
 * The destination must be zero-initialized (or previously destroyed);
 * failure leaves it unchanged and success returns a shared side=0 owner.
 */
int silk_geometry_build_briefs_mesh(
	const struct SilkProfileSet *profiles,
	const SilkTightsCourseMap *course_map,
	const SilkGeometryMesh *left_skin,
	const SilkGeometryMesh *right_skin,
	const SilkGeometryMesh *pelvic_saddle,
	SilkGeometryMesh *result);

typedef struct SilkStockingMesh
{
	SilkVec3 *rest_positions;
	SilkVec3 *rest_normals;
	SilkVec3 *positions; /* Mutable CPU current-state positions. */
	SilkVec3 *normals; /* Mutable CPU current-state normals. */
	SilkVec3 *rest_wale;
	float *uvs;
	float *stretch;
	/* Reusable staging buffers for atomic per-frame derived-data updates. */
	SilkVec3 *derived_normal_scratch;
	SilkVec3 *derived_accumulation_scratch;
	float *derived_stretch_scratch;
	uint32_t *indices;
	size_t vertex_count;
	size_t index_count;
	SilkVec3 bounds_center; /* Mutable current-state bounding sphere. */
	float bounds_radius;
	SilkVec3 rest_bounds_center; /* Rest-pose sphere; refresh when rest geometry changes. */
	float rest_bounds_radius;
	int side;
} SilkStockingMesh;

typedef struct SilkRiseStitchCopy
{
	uint32_t chart_index;
	uint32_t vertex_index;
} SilkRiseStitchCopy;

typedef struct SilkRiseStitchFace
{
	uint32_t chart_index;
	size_t index_offset;
} SilkRiseStitchFace;

typedef struct SilkRiseStitchNode
{
	SilkVec3 rest_position;
	size_t copy_offset;
	size_t copy_count;
	size_t adjacent_offset;
	size_t adjacent_count;
	size_t face_offset;
	size_t face_count;
} SilkRiseStitchNode;

typedef struct SilkRiseStitchGraph
{
	uint32_t *left_rise_ids;
	uint32_t *right_rise_ids;
	size_t left_vertex_count;
	size_t right_vertex_count;
	SilkRiseStitchNode *nodes;
	size_t node_count;
	size_t joined_stitch_count;
	SilkRiseStitchCopy *copies;
	size_t copy_count;
	uint32_t *adjacent_ids;
	size_t adjacent_count;
	SilkRiseStitchFace *faces;
	size_t face_count;
	/* Reused staging storage for joined rise-normal rebuilds. */
	double *normal_sum_scratch;
	SilkVec3 *joined_normal_scratch;
	size_t normal_scratch_node_capacity;
} SilkRiseStitchGraph;

/*
 * The destination must be zero-initialized (or previously destroyed).
 * Failure leaves it unchanged; successful output owns its topology and normal scratch arrays.
 */
/*
 * Build the source cropped torso skin: a 168x22 lower yoke and a 168x100
 * abdomen chart, including the heightAboveBand vertex attribute. The
 * destination must be zero-initialized or destroyed; failure is atomic.
 */
int silk_geometry_build_torso_geometry(
	const struct SilkProfileSet *profiles,
	SilkTorsoGeometry *result);

void silk_geometry_destroy_torso_geometry(SilkTorsoGeometry *torso);

int silk_geometry_build_leg_skin_mesh(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	int side,
	SilkGeometryMesh *result);

/* Build the source pelvic saddle surface as a shared side=0 geometry owner. */
int silk_geometry_build_pelvic_saddle_mesh(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	const SilkTightsCourseMap *course_map,
	SilkGeometryMesh *result);

void silk_geometry_destroy_mesh(SilkGeometryMesh *mesh);

/*
 * Build one side's rest chart and its eight source-mapped rise bridge bands.
 * The destination must be zero-initialized (or previously destroyed).
 * Success transfers ownership of every allocated array; failure leaves it unchanged.
 */
int silk_geometry_build_stocking_mesh(
	const struct SilkProfileSet *profiles,
	const SilkArchOffsetLookup *arch_offsets,
	const SilkTightsCourseMap *course_map,
	int side,
	SilkStockingMesh *result);

void silk_geometry_destroy_stocking_mesh(SilkStockingMesh *mesh);

/*
 * Rebuild current chart normals (including U/saddle seams) and the enclosing
 * bounds from a candidate position array. Output arrays are unchanged on
 * failure; the caller controls when the staged data becomes authoritative.
 */
int silk_geometry_rebuild_mesh_derived_data(
	const SilkGeometryMesh *mesh,
	const SilkVec3 *positions,
	SilkVec3 *normals,
	SilkVec3 *bounds_center,
	float *bounds_radius);

/*
 * normal_scratch is caller-owned reusable accumulation storage, disjoint from
 * positions and normals. It may be overwritten on failure; output arrays are
 * still committed only after the complete normal/bounds rebuild succeeds.
 */
int silk_geometry_rebuild_stocking_derived_data(
	const SilkStockingMesh *mesh,
	const SilkVec3 *positions,
	SilkVec3 *normals,
	SilkVec3 *normal_scratch,
	SilkVec3 *bounds_center,
	float *bounds_radius);

/*
 * Build source-quantized cross-chart rise identities and CSR topology.
 * chart_index 0 is the side=-1 mesh; chart_index 1 is side=+1.
 * Missing rise_ids entries use SILK_GEOMETRY_INVALID_RISE_ID. Node ranges
 * address copies, adjacent_ids, and faces arrays respectively. The result
 * must be zero-initialized or destroyed before reuse. On success, joined
 * mesh copies receive their shared area-weighted normal; failure leaves both
 * meshes and result unchanged.
 */
int silk_geometry_build_rise_stitch_graph(
	SilkStockingMesh *left_mesh,
	SilkStockingMesh *right_mesh,
	SilkRiseStitchGraph *result);

/*
 * Recompute joined area-weighted normals from the supplied current positions.
 * Only joined-copy slots are overwritten; output arrays are written after all
 * inputs and sums are valid, so the caller can first compute chart-local data.
 */
int silk_geometry_update_rise_stitch_normals(
	const SilkRiseStitchGraph *graph,
	const SilkStockingMesh *left_mesh,
	const SilkVec3 *left_positions,
	SilkVec3 *left_normals,
	const SilkStockingMesh *right_mesh,
	const SilkVec3 *right_positions,
	SilkVec3 *right_normals);

void silk_geometry_destroy_rise_stitch_graph(SilkRiseStitchGraph *graph);

#endif
