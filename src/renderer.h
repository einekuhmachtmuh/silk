#ifndef SILK_RENDERER_H
#define SILK_RENDERER_H

#ifndef COBJMACROS
#define COBJMACROS
#endif

#include <windows.h>
#include <d3d11_1.h>
#include <dxgi1_2.h>

#include "camera.h"
#include "scene.h"

#define SILK_RENDERER_DEBUG_MESH_COUNT 11u
#define SILK_RENDERER_HOSIERY_SHADOW_SIZE 1024u
#define SILK_RENDERER_HOSIERY_SHADOW_LEG_COUNT 2u
#define SILK_RENDERER_DEBUG_SKIRT_OUTER_INDEX 8u
#define SILK_RENDERER_DEBUG_SKIRT_HEM_INDEX 9u
#define SILK_RENDERER_DEBUG_SKIRT_WAISTBAND_INDEX 10u

typedef struct SilkRendererDebugMesh
{
	ID3D11Buffer *vertex_buffer;
	ID3D11Buffer *hosiery_vertex_buffer;
	ID3D11Buffer *skin_vertex_buffer;
	ID3D11Buffer *index_buffer;
	UINT index_count;
	UINT vertex_count;
	int dynamic_vertex_buffer;
	FLOAT tint[4];
} SilkRendererDebugMesh;

typedef struct SilkRenderer
{
	ID3D11Device1 *device;
	ID3D11DeviceContext1 *context;
	IDXGISwapChain1 *swap_chain;
	ID3D11RenderTargetView *render_target_view;
	ID3D11Texture2D *depth_stencil_texture;
	ID3D11DepthStencilView *depth_stencil_view;
	ID3D11VertexShader *solid_vertex_shader;
	ID3D11PixelShader *solid_pixel_shader;
	ID3D11InputLayout *solid_input_layout;
	ID3D11Buffer *solid_constants;
	ID3D11RasterizerState *solid_rasterizer_state;
	ID3D11BlendState *solid_blend_state;
	ID3D11DepthStencilState *solid_depth_state;
	ID3D11VertexShader *skin_vertex_shader;
	ID3D11PixelShader *skin_pixel_shader;
	ID3D11InputLayout *skin_input_layout;
	ID3D11Buffer *skin_constants;
	ID3D11SamplerState *skin_photo_sampler;
	ID3D11SamplerState *skin_dermis_sampler;
	ID3D11SamplerState *skin_grain_sampler;
	ID3D11Texture2D *skin_photo_texture;
	ID3D11ShaderResourceView *skin_photo_srv;
	ID3D11Texture2D *skin_dermis_texture;
	ID3D11ShaderResourceView *skin_dermis_srv;
	ID3D11Texture2D *skin_grain_texture;
	ID3D11ShaderResourceView *skin_grain_srv;
	ID3D11VertexShader *hosiery_vertex_shader;
	ID3D11PixelShader *hosiery_pixel_shader;
	ID3D11InputLayout *hosiery_input_layout;
	ID3D11Buffer *hosiery_constants;
	ID3D11RasterizerState *hosiery_backface_rasterizer_state;
	ID3D11RasterizerState *hosiery_frontface_rasterizer_state;
	ID3D11BlendState *hosiery_blend_state;
	ID3D11DepthStencilState *hosiery_depth_state;
	ID3D11VertexShader *hosiery_shadow_vertex_shader;
	ID3D11PixelShader *hosiery_shadow_pixel_shader;
	ID3D11InputLayout *hosiery_shadow_input_layout;
	ID3D11Buffer *hosiery_shadow_constants;
	ID3D11RasterizerState *hosiery_shadow_rasterizer_state;
	ID3D11DepthStencilState *hosiery_shadow_depth_state;
	ID3D11SamplerState *hosiery_shadow_sampler;
	ID3D11Texture2D *yarn_shadow_coverage_texture[SILK_RENDERER_HOSIERY_SHADOW_LEG_COUNT];
	ID3D11RenderTargetView *yarn_shadow_coverage_rtv[SILK_RENDERER_HOSIERY_SHADOW_LEG_COUNT];
	ID3D11ShaderResourceView *yarn_shadow_coverage_srv[SILK_RENDERER_HOSIERY_SHADOW_LEG_COUNT];
	ID3D11Texture2D *yarn_shadow_depth_texture[SILK_RENDERER_HOSIERY_SHADOW_LEG_COUNT];
	ID3D11DepthStencilView *yarn_shadow_depth_dsv[SILK_RENDERER_HOSIERY_SHADOW_LEG_COUNT];
	ID3D11ShaderResourceView *yarn_shadow_depth_srv[SILK_RENDERER_HOSIERY_SHADOW_LEG_COUNT];
	float yarn_shadow_light_matrix[16];
	UINT stocking_geometry_version;
	UINT yarn_shadow_version;
	SilkBodyTransform body_transform;
	SilkVec3 yarn_shadow_light_direction_local;
	int yarn_shadow_light_direction_valid;
	int body_transform_initialized;
	ID3D11Texture2D *edge_shadow_texture;
	ID3D11ShaderResourceView *edge_shadow_srv;
	ID3D11SamplerState *edge_shadow_sampler;
	SilkRendererDebugMesh debug_meshes[SILK_RENDERER_DEBUG_MESH_COUNT];
	HWND window;
	D3D_FEATURE_LEVEL feature_level;
	UINT width;
	UINT height;
	UINT pending_width;
	UINT pending_height;
	int resize_pending;
	int initialized;
} SilkRenderer;

int silk_renderer_initialize(
	SilkRenderer *renderer,
	HWND window,
	const SilkSceneGeometry *scene);
int silk_renderer_apply_pending_resize(SilkRenderer *renderer);
int silk_renderer_draw_frame(
	SilkRenderer *renderer,
	const SilkCamera *camera,
	const SilkBodyTransform *body_transform,
	double elapsed_display_seconds);
int silk_renderer_update_leg_skin_meshes(
	SilkRenderer *renderer,
	const SilkSceneGeometry *scene);
int silk_renderer_update_stocking_meshes(
	SilkRenderer *renderer,
	const SilkSceneGeometry *scene);
int silk_renderer_update_skirt_meshes(
	SilkRenderer *renderer,
	const SilkSceneGeometry *scene);
void silk_renderer_destroy(SilkRenderer *renderer);

#endif
