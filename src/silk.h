#ifndef SILK_H
#define SILK_H

#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d3dcompiler.h>
#include <stdint.h>
#include <stddef.h>

#define SILK_SOCK_U 128u
#define SILK_SKIRT_RENDER_U 576u
#define SILK_SKIRT_RENDER_V 36u
#define SILK_SKIRT_SIM_U 162u
#define SILK_SKIRT_SIM_V 18u
#define SILK_SOCK_V 140u
#define SILK_GRID_VERTS ((SILK_SOCK_U + 1u) * (SILK_SOCK_V + 1u))
#define SILK_LEG_PARTICLE_COUNT (2u * SILK_GRID_VERTS)
#define SILK_SADDLE_U 16u
#define SILK_SADDLE_V 50u
#define SILK_SADDLE_VERTS ((SILK_SADDLE_U + 1u) * (SILK_SADDLE_V + 1u))
#define SILK_PARTICLE_COUNT (SILK_LEG_PARTICLE_COUNT + SILK_SADDLE_VERTS)
#define SILK_PI 3.14159265358979323846f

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
	SILK_PICK_NONE = 0,
	SILK_PICK_STOCKING = 1,
	SILK_PICK_SKIRT = 2,
	SILK_PICK_BLOCKED = 3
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

typedef struct SilkSceneData
{
	SilkMesh body;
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

typedef struct SilkCameraCB
{
	float mvp[16];
	float world[16];
	float camera[4];
	float tint[4];
} SilkCameraCB;

typedef struct SilkClothCB
{
	float dt;
	float time;
	float wind_strength;
	float drag_strength;
	uint32_t particle_count;
	uint32_t grid_u;
	uint32_t grid_v;
	uint32_t grid_stride;
	uint32_t drag_enabled;
	uint32_t drag_index;
	float drag_x;
	float drag_y;
	float drag_z;
	float stiffness;
	float pad0;
	float pad1;
	float drag_origin_x;
	float drag_origin_y;
	float drag_origin_z;
	float pad2;
	float drag_u;
	float drag_v;
	float drag_radius;
	float pad4;
	uint32_t stitch_patch_enabled;
	uint32_t stitch_pad[3];
} SilkClothCB;

typedef struct SilkRenderer
{
	ID3D11Device *device;
	ID3D11DeviceContext *context;
	IDXGISwapChain *swap_chain;
	ID3D11RenderTargetView *rtv;
	ID3D11Texture2D *depth_texture;
	ID3D11DepthStencilView *dsv;

	ID3D11VertexShader *solid_vs;
	ID3D11PixelShader *solid_ps;
	ID3D11VertexShader *stock_vs;
	ID3D11PixelShader *stock_ps;
	ID3D11VertexShader *skirt_vs;
	ID3D11VertexShader *skirt_pile_vs;
	ID3D11PixelShader *skirt_ps;
	ID3D11PixelShader *skirt_pile_ps;
	ID3D11PixelShader *hem_ps;
	ID3D11PixelShader *waistband_ps;
	ID3D11ComputeShader *cloth_cs;
	ID3D11InputLayout *solid_layout;
	ID3D11InputLayout *skirt_layout;
	ID3D11InputLayout *stock_layout;
	ID3D11Buffer *camera_cb;
	ID3D11Buffer *cloth_cb;
	ID3D11BlendState *stock_blend;
	ID3D11DepthStencilState *stock_depth;
	ID3D11RasterizerState *rasterizer;
	ID3D11Texture2D *wool_texture;
	ID3D11ShaderResourceView *wool_srv;
	ID3D11Texture2D *skin_photo_texture;
	ID3D11Texture2D *skin_grain_texture;
	ID3D11Texture2D *skin_dermis_texture;
	ID3D11ShaderResourceView *skin_photo_srv;
	ID3D11ShaderResourceView *skin_grain_srv;
	ID3D11ShaderResourceView *skin_dermis_srv;
	ID3D11SamplerState *fabric_sampler;

	ID3D11Buffer *body_vb;
	ID3D11Buffer *body_ib;
	uint32_t body_index_count;
	ID3D11Buffer *skirt_vb;
	ID3D11Buffer *skirt_ib;
	uint32_t skirt_index_count;
	ID3D11Buffer *hem_vb;
	ID3D11Buffer *hem_ib;
	uint32_t hem_index_count;
	ID3D11Buffer *waistband_vb;
	ID3D11Buffer *waistband_ib;
	uint32_t waistband_index_count;
	ID3D11Buffer *stock_uv_vb;
	ID3D11Buffer *stock_attribute_buffer;
	ID3D11ShaderResourceView *stock_attribute_srv;
	ID3D11Buffer *stock_ib;
	uint32_t stock_index_count;

	ID3D11Buffer *stitch_node_buffer;
	ID3D11ShaderResourceView *stitch_node_srv;
	ID3D11Buffer *stitch_particle_node_buffer;
	ID3D11ShaderResourceView *stitch_particle_node_srv;
	ID3D11Buffer *stitch_adjacency_buffer;
	ID3D11ShaderResourceView *stitch_adjacency_srv;
	ID3D11Buffer *stitch_face_buffer;
	ID3D11ShaderResourceView *stitch_face_srv;

	ID3D11Buffer *particle_buffer[2];
	ID3D11ShaderResourceView *particle_srv[2];
	ID3D11UnorderedAccessView *particle_uav[2];
	uint32_t current_particle_buffer;
	int cloth_is_rest;

	HWND window;
	UINT width;
	UINT height;
	float yaw;
	float pitch;
	float distance;
	float view_projection[16];
	float world[16];
	int initialized;
	int driver_command_lists;
	int driver_concurrent_creates;
} SilkRenderer;

typedef struct SilkJobPool SilkJobPool;
typedef void (*SilkJobFn)(void *argument);

int silk_jobs_init(unsigned worker_count);
int silk_jobs_submit(SilkJobFn fn, void *argument);
void silk_jobs_wait(void);
void silk_jobs_shutdown(void);

void silk_scene_build(SilkSceneData *scene);
void silk_scene_destroy(SilkSceneData *scene);
uint8_t *silk_wool_generate(void);
int silk_stitch_build(SilkSceneData *scene);
int silk_stitch_begin_patch(SilkSceneData *scene, uint32_t particle_index, SilkVec3 contact);
void silk_stitch_end_patch(SilkSceneData *scene);
void silk_stitch_destroy(SilkSceneData *scene);
int silk_skirt_init(SilkSceneData *scene, const float *hull_radii, const SilkVec3 *rest_positions);
void silk_skirt_destroy(SilkSceneData *scene);
float silk_waist_radius(float y, float nx, float nz);
void silk_skirt_update(SilkSceneData *scene,
					   float dt,
					   float wind_time,
					   float wind_strength,
					   int stocking_active,
					   int stocking_held,
					   SilkVec3 stocking_origin,
					   SilkVec3 stocking_target);
int silk_skirt_begin_drag(SilkSceneData *scene, const uint32_t triangle[3], const float barycentric[3]);
void silk_skirt_move_drag(SilkSceneData *scene, SilkVec3 delta);
void silk_skirt_release_drag(SilkSceneData *scene);
int silk_skirt_take_dirty(SilkSceneData *scene);

int silk_load_skin_textures(SilkRenderer *renderer, char *error, size_t error_capacity);
void silk_release_skin_textures(SilkRenderer *renderer);
int silk_renderer_init(SilkRenderer *renderer, HWND window, const SilkSceneData *scene);
void silk_renderer_destroy(SilkRenderer *renderer);
void silk_renderer_resize(SilkRenderer *renderer, UINT width, UINT height);
void silk_renderer_draw(SilkRenderer *renderer,
						SilkSceneData *scene,
						float dt,
						float elapsed,
						uint32_t drag_index,
						SilkVec3 drag_origin,
						SilkVec3 drag_point,
						int drag_enabled);
int silk_renderer_pick_surface(
	const SilkRenderer *renderer, const SilkSceneData *scene, int mouse_x, int mouse_y, SilkPickHit *hit);
SilkVec3 silk_renderer_skirt_drag_delta(const SilkRenderer *renderer, int dx, int dy);
int silk_renderer_pick_particle(
	const SilkRenderer *renderer, const SilkSceneData *scene, int mouse_x, int mouse_y, uint32_t *particle_index);
SilkVec3 silk_renderer_drag_target(const SilkRenderer *renderer, SilkVec3 origin, int dx, int dy);

#endif