#ifndef SILK_RENDERER_H
#define SILK_RENDERER_H
#define COBJMACROS
#define SILK_RENDERER_MAX_PITCH_RADIANS 1.5690509975f
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d3dcompiler.h>
#include <stdint.h>
#include <stddef.h>
#include "silk_types.h"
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
	uint32_t face_correction_pass;
	uint32_t stitch_patch_enabled;
	uint32_t patch_first_row;
	uint32_t patch_row_count;
	int32_t patch_first_column;
	uint32_t patch_column_count;
	uint32_t patch_weight_cache_valid;
	uint32_t patch_pad[2];
} SilkClothCB;
_Static_assert(sizeof(SilkClothCB) == 128u, "SilkClothCB must match the 128-byte HLSL constant buffer");

#ifdef SILK_DEBUG
struct SilkDebugGpuProfiler;
#endif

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
	ID3D11ComputeShader *cloth_faces_cs;
	ID3D11ComputeShader *cloth_projection_cs;
	ID3D11InputLayout *solid_layout;
	ID3D11InputLayout *skirt_layout;
	ID3D11InputLayout *stock_layout;
	ID3D11Buffer *camera_cb;
	ID3D11Buffer *cloth_cb;
	ID3D11BlendState *stock_blend;
	ID3D11DepthStencilState *stock_depth;
	ID3D11RasterizerState *stock_backface_rasterizer;
	ID3D11RasterizerState *stock_frontface_rasterizer;
	ID3D11RasterizerState *rasterizer;
	ID3D11Texture2D *wool_texture;
	ID3D11ShaderResourceView *wool_srv;
	ID3D11Texture2D *edge_shadow_texture;
	ID3D11ShaderResourceView *edge_shadow_srv;
	ID3D11SamplerState *edge_shadow_sampler;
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
	ID3D11Buffer *briefs_vb;
	ID3D11Buffer *briefs_ib;
	uint32_t briefs_index_count;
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

	ID3D11Buffer *stitch_node_buffer;
	ID3D11ShaderResourceView *stitch_node_srv;
	ID3D11Buffer *stitch_particle_node_buffer;
	ID3D11ShaderResourceView *stitch_particle_node_srv;
	ID3D11Buffer *stitch_adjacency_buffer;
	ID3D11ShaderResourceView *stitch_adjacency_srv;
	ID3D11Buffer *stitch_face_buffer;
	ID3D11ShaderResourceView *stitch_face_srv;
	ID3D11Buffer *leg_collider_buffer;
	ID3D11ShaderResourceView *leg_collider_srv;
	ID3D11Buffer *face_correction_state_buffer;
	ID3D11ShaderResourceView *face_correction_state_srv;
	ID3D11UnorderedAccessView *face_correction_state_uav;

	ID3D11Buffer *particle_buffer[2];
	ID3D11ShaderResourceView *particle_srv[2];
	ID3D11UnorderedAccessView *particle_uav[2];
	uint32_t current_particle_buffer;
	int cloth_is_rest;
	int fatal_error;
#ifdef SILK_DEBUG
	struct SilkDebugGpuProfiler *debug_gpu_profiler;
#endif
	float cloth_accumulator;

	HWND window;
	UINT width;
	UINT height;
	float yaw;
	float pitch;
	float distance;
	SilkVec3 camera_pan_world;
	float view_projection[16];
	float world[16];
	int initialized;
	int driver_command_lists;
	int driver_concurrent_creates;
} SilkRenderer;
int silk_renderer_init(SilkRenderer *renderer, HWND window, const SilkSceneData *scene);
void silk_renderer_destroy(SilkRenderer *renderer);
void silk_renderer_resize(SilkRenderer *renderer, UINT width, UINT height);
float silk_renderer_clamp_camera_pitch(float pitch);
void silk_renderer_pan_camera(SilkRenderer *renderer, int delta_x, int delta_y);
int silk_renderer_draw(SilkRenderer *renderer,
					   SilkSceneData *scene,
					   float dt,
					   float elapsed,
					   uint32_t drag_index,
					   SilkVec3 drag_origin,
					   SilkVec3 drag_point,
					   int drag_enabled);
int silk_renderer_pick_surface(
	const SilkRenderer *renderer, const SilkSceneData *scene, int mouse_x, int mouse_y, SilkPickHit *hit);
SilkVec3 silk_renderer_calculate_skirt_drag_delta(const SilkRenderer *renderer, int dx, int dy);
int silk_renderer_pick_particle(
	const SilkRenderer *renderer, const SilkSceneData *scene, int mouse_x, int mouse_y, uint32_t *particle_index);
SilkVec3 silk_renderer_calculate_drag_target(const SilkRenderer *renderer, SilkVec3 origin, int dx, int dy);
#endif
