#ifndef SILK_TYPES_H
#define SILK_TYPES_H
#include <stdint.h>
#include <stddef.h>
#define SILK_STOCKING_GRID_U 128u
#define SILK_SKIRT_RENDER_GRID_U 576u
#define SILK_SKIRT_RENDER_GRID_V 36u
#define SILK_SKIRT_SIMULATION_GRID_U 162u
#define SILK_SKIRT_SIMULATION_GRID_V 18u
#define SILK_STOCKING_GRID_V 140u
#define SILK_STOCKING_GRID_VERTEX_COUNT ((SILK_STOCKING_GRID_U + 1u) * (SILK_STOCKING_GRID_V + 1u))
#define SILK_STOCKING_LEG_PARTICLE_COUNT (2u * SILK_STOCKING_GRID_VERTEX_COUNT)
#define SILK_PELVIC_SADDLE_GRID_U 16u
#define SILK_PELVIC_SADDLE_GRID_V 50u
#define SILK_PELVIC_SADDLE_VERTEX_COUNT ((SILK_PELVIC_SADDLE_GRID_U + 1u) * (SILK_PELVIC_SADDLE_GRID_V + 1u))
#define SILK_STOCKING_RISE_BAND_COUNT 8u
#define SILK_STOCKING_FACE_NORMAL_MINIMUM_HEIGHT 3.0f
#define SILK_STOCKING_PARTICLE_COUNT SILK_STOCKING_LEG_PARTICLE_COUNT
#define SILK_MATH_PI 3.14159265358979323846f
#define SILK_LEG_COLLIDER_ROWS 257u
#define SILK_LEG_COLLIDER_RADIAL_SAMPLES 129u
#define SILK_LEG_COLLIDER_LEG_COUNT 2u
#define SILK_LEG_COLLIDER_COUNT (SILK_LEG_COLLIDER_ROWS * SILK_LEG_COLLIDER_LEG_COUNT)

typedef struct SilkVec3
{
	float x, y, z;
} SilkVec3;

typedef struct SilkVertex
{
	float position[3];
	float normal[3];
	float uv[2];
	float detail;
} SilkVertex;

typedef struct SilkMesh
{
	SilkVertex *vertices;
	uint32_t *indices;
	uint32_t vertex_count;
	uint32_t index_count;
} SilkMesh;

typedef struct SilkSkirtSim SilkSkirtSim;

typedef enum SilkPickSurface
{
	SILK_PICK_SURFACE_NONE = 0,
	SILK_PICK_SURFACE_STOCKING = 1,
	SILK_PICK_SURFACE_SKIRT = 2,
	SILK_PICK_SURFACE_BLOCKED = 3
} SilkPickSurface;

typedef struct SilkPickHit
{
	SilkPickSurface surface;
	uint32_t particle_index;
	uint32_t triangle[3];
	float barycentric[3];
	SilkVec3 point;
	float distance;
} SilkPickHit;

/* Three float4 values keep the C/HLSL structured-buffer stride identical. */
typedef struct SilkParticle
{
	float position[4];
	float velocity[4];
	float rest[4];
} SilkParticle;

typedef struct SilkStockAttribute
{
	float rest_wale[3];
	float rise_weave[3];
} SilkStockAttribute;

typedef struct SilkStitchNode
{
	uint32_t representative;
	uint32_t adjacent_offset;
	uint32_t adjacent_count;
	uint32_t face_offset;
	uint32_t face_count;
	uint32_t copy_count;
	float weight;
	float load_weight;
} SilkStitchNode;

typedef struct SilkStitchFace
{
	uint32_t a;
	uint32_t b;
	uint32_t c;
} SilkStitchFace;

/* The first float4 stores center X/Z and broad-phase radius; radial samples follow it. */
typedef struct SilkLegColliderRow
{
	float center[4];
	float radial[SILK_LEG_COLLIDER_RADIAL_SAMPLES];
} SilkLegColliderRow;

typedef struct SilkSceneData
{
	SilkMesh body;
	SilkMesh briefs;
	uint32_t pelvic_saddle_vertex_offset;
	uint32_t pelvic_saddle_vertex_count;
	SilkMesh skirt;
	SilkMesh hem_facing;
	SilkMesh waistband;
	SilkSkirtSim *skirt_sim;
	SilkParticle *particles;
	float *stock_uv;
	SilkStockAttribute *stock_attributes;
	uint32_t *stock_indices;
	uint32_t stock_vertex_count;
	uint32_t stock_index_count;
	uint32_t stock_leg_index_offset[2];
	uint32_t stock_leg_index_count[2];
	SilkLegColliderRow *leg_colliders;
	uint32_t leg_collider_row_count;
	uint32_t *stock_stitch_ids;
	SilkStitchNode *stitch_nodes;
	uint32_t *stitch_adjacency;
	SilkStitchFace *stitch_faces;
	uint32_t stitch_node_count;
	uint32_t stitch_adjacency_count;
	uint32_t stitch_face_count;
	uint32_t stitch_shared_node_count;
	int stitch_patch_active;
	int stitch_weights_dirty;
} SilkSceneData;
#endif
