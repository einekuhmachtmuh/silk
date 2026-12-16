#include "renderer_internal.h"
#include "debug.h"
#include "skirt.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int silk_renderer_calculate_cloth_patch_bounds(SilkClothCB *cb)
{
	float radius, reach, center_column_value, center_row_value;
	float column_radius_value, row_radius_value;
	uint32_t center_column, center_row, column_radius, row_radius;
	uint32_t first_row, last_row;
	int32_t first_column, last_column;
	uint32_t column_count;

	if (cb == NULL || cb->grid_u == 0u || cb->grid_v < 2u || !isfinite(cb->drag_u) || !isfinite(cb->drag_v) ||
		!isfinite(cb->drag_radius))
		return 0;

	radius = fmaxf(cb->drag_radius, 1.0e-6f);
	reach = fminf(0.68f, 2.6f * radius);
	if (reach < 1.0e-5f)
		return 0;

	center_column_value = floorf(cb->drag_u * (float)cb->grid_u + 0.5f);
	center_row_value = floorf(cb->drag_v * (float)cb->grid_v + 0.5f);
	center_column = (uint32_t)fminf((float)cb->grid_u, fmaxf(0.0f, center_column_value));
	if (center_column == cb->grid_u)
		center_column = 0u;
	center_row = (uint32_t)fminf((float)cb->grid_v, fmaxf(0.0f, center_row_value));

	column_radius_value = ceilf((float)cb->grid_u * reach / (2.0f * SILK_MATH_PI * radius));
	row_radius_value = ceilf((float)cb->grid_v * 0.73f / 3.92f);
	if (!isfinite(column_radius_value) || !isfinite(row_radius_value))
		return 0;

	column_radius = (uint32_t)column_radius_value;
	row_radius = (uint32_t)row_radius_value;
	first_row = center_row > row_radius ? center_row - row_radius : 1u;
	if (first_row == 0u)
		first_row = 1u;
	last_row = center_row + row_radius;
	if (last_row >= cb->grid_v)
		last_row = cb->grid_v - 1u;
	if (first_row > last_row)
		return 0;

	first_column = (int32_t)center_column - (int32_t)column_radius;
	last_column = (int32_t)center_column + (int32_t)column_radius;
	column_count = (uint32_t)(last_column - first_column + 1);
	/* A patch narrower than one circumference has no repeated wrapped columns. */
	if (column_count == 0u || column_count >= cb->grid_u)
		return 0;

	cb->patch_first_row = first_row;
	cb->patch_row_count = last_row - first_row + 1u;
	cb->patch_first_column = first_column;
	cb->patch_column_count = column_count;
	return 1;
}

static void silk_renderer_dispatch_cloth_pass(SilkRenderer *r, const SilkClothCB *cb)
{
	UINT initial_count = 0u;
	ID3D11ShaderResourceView *src = r->particle_srv[r->current_particle_buffer];
	ID3D11ShaderResourceView *srvs[6] = {src,
										 r->stitch_node_srv,
										 r->stitch_particle_node_srv,
										 r->stitch_adjacency_srv,
										 r->stitch_face_srv,
										 r->leg_collider_srv};
	ID3D11ShaderResourceView *null_srvs[6] = {NULL, NULL, NULL, NULL, NULL, NULL};
	ID3D11UnorderedAccessView *dst = r->particle_uav[1u - r->current_particle_buffer];
	ID3D11UnorderedAccessView *null_uav = NULL;

	SILK_DEBUG_CPU_BEGIN(submit_timer);
	ID3D11DeviceContext_UpdateSubresource(r->context, (ID3D11Resource *)r->cloth_cb, 0u, NULL, cb, 0u, 0u);
	ID3D11DeviceContext_CSSetShaderResources(r->context, 0u, 6u, srvs);
	ID3D11DeviceContext_CSSetUnorderedAccessViews(r->context, 0u, 1u, &dst, &initial_count);
	SILK_DEBUG_GPU_BEGIN(r, gpu_scope, "cloth.integration_half_step");
	ID3D11DeviceContext_Dispatch(r->context, (SILK_STOCKING_PARTICLE_COUNT + 63u) / 64u, 1u, 1u);
	SILK_DEBUG_GPU_END(r, gpu_scope);
	ID3D11DeviceContext_CSSetShaderResources(r->context, 0u, 6u, null_srvs);
	ID3D11DeviceContext_CSSetUnorderedAccessViews(r->context, 0u, 1u, &null_uav, NULL);
	r->current_particle_buffer = 1u - r->current_particle_buffer;
	SILK_DEBUG_CPU_END(submit_timer, "cloth.integration_submit.cpu");
}

static void silk_renderer_dispatch_cloth_correction(SilkRenderer *r, const SilkClothCB *cb)
{
	SilkClothCB correction_cb;
	UINT initial_counts[2] = {0u, 0u};
	const uint32_t initial_state[2] = {1u, 0u};
	ID3D11ShaderResourceView *face_srvs[7] = {NULL, NULL, NULL, NULL, NULL, NULL, NULL};
	ID3D11ShaderResourceView *node_srvs[7] = {NULL, NULL, NULL, NULL, NULL, NULL, NULL};
	ID3D11ShaderResourceView *null_srvs[7] = {NULL, NULL, NULL, NULL, NULL, NULL, NULL};
	ID3D11UnorderedAccessView *face_uavs[2] = {NULL, NULL};
	ID3D11UnorderedAccessView *node_uavs[2] = {NULL, NULL};
	ID3D11UnorderedAccessView *null_uavs[2] = {NULL, NULL};
	UINT projection_groups_x;
	unsigned pass_index;

	if (r == NULL || cb == NULL || r->context == NULL || r->cloth_cb == NULL ||
		r->face_correction_state_buffer == NULL || r->face_correction_state_srv == NULL ||
		r->face_correction_state_uav == NULL || r->cloth_faces_cs == NULL || r->cloth_projection_cs == NULL ||
		cb->patch_row_count == 0u || cb->patch_column_count == 0u || cb->patch_column_count >= cb->grid_u)
	{
		SILK_DEBUG_LOG_A(
			"Silk D3D11: face-correction dispatch has incomplete GPU resources or invalid patch bounds.\n");
		return;
	}

	SILK_DEBUG_CPU_BEGIN(correction_timer);
	correction_cb = *cb;
	projection_groups_x = (cb->patch_column_count + 1u + 63u) / 64u;
	face_srvs[5] = r->leg_collider_srv;
	node_srvs[5] = r->leg_collider_srv;
	node_srvs[6] = r->face_correction_state_srv;
	face_uavs[0] = r->particle_uav[r->current_particle_buffer];
	face_uavs[1] = r->face_correction_state_uav;
	node_uavs[0] = r->particle_uav[r->current_particle_buffer];

	ID3D11DeviceContext_UpdateSubresource(
		r->context, (ID3D11Resource *)r->face_correction_state_buffer, 0u, NULL, initial_state, 0u, 0u);
	ID3D11DeviceContext_CSSetConstantBuffers(r->context, 0u, 1u, &r->cloth_cb);
	ID3D11DeviceContext_CSSetShader(r->context, r->cloth_faces_cs, NULL, 0u);
	for (pass_index = 0u; pass_index < 3u; ++pass_index)
	{
		correction_cb.face_correction_pass = 1u;
		ID3D11DeviceContext_UpdateSubresource(
			r->context, (ID3D11Resource *)r->cloth_cb, 0u, NULL, &correction_cb, 0u, 0u);
		ID3D11DeviceContext_CSSetShaderResources(r->context, 0u, 7u, face_srvs);
		ID3D11DeviceContext_CSSetUnorderedAccessViews(r->context, 0u, 2u, face_uavs, initial_counts);
		SILK_DEBUG_GPU_BEGIN(r, gpu_face_scope, "cloth.face_wavefront");
		ID3D11DeviceContext_Dispatch(r->context, 1u, 1u, 1u);
		SILK_DEBUG_GPU_END(r, gpu_face_scope);
		ID3D11DeviceContext_CSSetShaderResources(r->context, 0u, 7u, null_srvs);
		ID3D11DeviceContext_CSSetUnorderedAccessViews(r->context, 0u, 2u, null_uavs, NULL);

		ID3D11DeviceContext_CSSetShader(r->context, r->cloth_projection_cs, NULL, 0u);
		correction_cb.face_correction_pass = pass_index == 2u ? 3u : 2u;
		ID3D11DeviceContext_UpdateSubresource(
			r->context, (ID3D11Resource *)r->cloth_cb, 0u, NULL, &correction_cb, 0u, 0u);
		ID3D11DeviceContext_CSSetShaderResources(r->context, 0u, 7u, node_srvs);
		ID3D11DeviceContext_CSSetUnorderedAccessViews(r->context, 0u, 2u, node_uavs, initial_counts);
		SILK_DEBUG_GPU_BEGIN(r, gpu_projection_scope, "cloth.patch_projection");
		ID3D11DeviceContext_Dispatch(r->context, projection_groups_x, cb->patch_row_count, 1u);
		SILK_DEBUG_GPU_END(r, gpu_projection_scope);
		ID3D11DeviceContext_CSSetShaderResources(r->context, 0u, 7u, null_srvs);
		ID3D11DeviceContext_CSSetUnorderedAccessViews(r->context, 0u, 2u, null_uavs, NULL);
		if (pass_index + 1u < 3u)
			ID3D11DeviceContext_CSSetShader(r->context, r->cloth_faces_cs, NULL, 0u);
	}
	SILK_DEBUG_CPU_END(correction_timer, "cloth.face_correction_submit.cpu");
}

static void silk_renderer_dispatch_cloth(SilkRenderer *r,
										 SilkSceneData *scene,
										 float dt,
										 float elapsed,
										 uint32_t drag_index,
										 SilkVec3 drag_origin,
										 SilkVec3 drag_point,
										 int drag_enabled)
{
	SilkClothCB cb;
	uint32_t face_correction_available;
	unsigned substep;

	ZeroMemory(&cb, sizeof(cb));
	cb.dt = dt * 0.5f;
	cb.time = elapsed;
	cb.wind_strength = 0.0f;
	cb.drag_strength = drag_enabled == 1 ? 70.0f : 110.0f;
	cb.particle_count = SILK_STOCKING_PARTICLE_COUNT;
	cb.grid_u = SILK_STOCKING_GRID_U;
	cb.grid_v = SILK_STOCKING_GRID_V;
	cb.grid_stride = SILK_STOCKING_GRID_VERTEX_COUNT;
	cb.drag_enabled = (uint32_t)drag_enabled;
	cb.drag_index = drag_index;
	cb.drag_x = drag_point.x;
	cb.drag_y = drag_point.y;
	cb.drag_z = drag_point.z;
	cb.stiffness = drag_enabled == 1 ? 760.0f : 245.0f;
	cb.stitch_patch_enabled = scene->stitch_patch_active != 0;
	face_correction_available = drag_enabled != 0 && drag_index < scene->stock_vertex_count &&
								!scene->stitch_patch_active && drag_origin.y <= 2.72f;
	SILK_DEBUG_CPU_BEGIN(dispatch_timer);
	cb.face_correction_pass = 0u;
	if (scene->stitch_weights_dirty)
	{
		ID3D11DeviceContext_UpdateSubresource(
			r->context, (ID3D11Resource *)r->stitch_node_buffer, 0u, NULL, scene->stitch_nodes, 0u, 0u);
		scene->stitch_weights_dirty = 0;
	}
	if (drag_enabled != 0 && drag_index < scene->stock_vertex_count)
	{
		const uint32_t local = drag_index % SILK_STOCKING_GRID_VERTEX_COUNT;
		const uint32_t row = local / (SILK_STOCKING_GRID_U + 1u);
		const uint32_t column = local - row * (SILK_STOCKING_GRID_U + 1u);
		cb.drag_origin_x = drag_origin.x;
		cb.drag_origin_y = drag_origin.y;
		cb.drag_origin_z = drag_origin.z;
		if (drag_index < SILK_STOCKING_LEG_PARTICLE_COUNT)
		{
			const uint32_t chart_column = column == SILK_STOCKING_GRID_U ? 0u : column;
			const uint32_t leg_base = (drag_index / SILK_STOCKING_GRID_VERTEX_COUNT) * SILK_STOCKING_GRID_VERTEX_COUNT;
			const uint32_t row_base = leg_base + row * (SILK_STOCKING_GRID_U + 1u);
			const uint32_t left_column = chart_column == 0u ? SILK_STOCKING_GRID_U - 1u : chart_column - 1u;
			const uint32_t right_column = chart_column == SILK_STOCKING_GRID_U - 1u ? 0u : chart_column + 1u;
			const SilkParticle *left = &scene->particles[row_base + left_column];
			const SilkParticle *right = &scene->particles[row_base + right_column];
			const float dx = right->rest[0] - left->rest[0];
			const float dy = right->rest[1] - left->rest[1];
			const float dz = right->rest[2] - left->rest[2];
			cb.drag_u = (float)chart_column / (float)SILK_STOCKING_GRID_U;
			cb.drag_v = (float)row / (float)SILK_STOCKING_GRID_V;
			cb.drag_radius = sqrtf(dx * dx + dy * dy + dz * dz) * (float)SILK_STOCKING_GRID_U / (4.0f * SILK_MATH_PI);
		}
	}

	ID3D11DeviceContext_CSSetShader(r->context, r->cloth_cs, NULL, 0u);
	ID3D11DeviceContext_CSSetConstantBuffers(r->context, 0u, 1u, &r->cloth_cb);
	for (substep = 0u; substep < 2u; ++substep)
	{
		cb.patch_weight_cache_valid = (uint32_t)substep;
		silk_renderer_dispatch_cloth_pass(r, &cb);
	}

	/*
	 * Preserve HTML face dependencies with vertex-disjoint wavefronts.
	 * Group barriers order dependent faces without shared-vertex UAV races.
	 */
	if (face_correction_available != 0u)
	{
		cb.dt = dt;
		cb.face_correction_pass = 1u;
		if (silk_renderer_calculate_cloth_patch_bounds(&cb))
			silk_renderer_dispatch_cloth_correction(r, &cb);
	}
	ID3D11DeviceContext_CSSetShader(r->context, NULL, NULL, 0u);
	SILK_DEBUG_CPU_END(dispatch_timer, "cloth.fixed_step_submit.cpu");
}

static int silk_renderer_draw_stocking_leg(SilkRenderer *r, const SilkSceneData *scene, uint32_t leg)
{
	uint32_t index_offset, index_count;

	if (r == NULL || scene == NULL || leg >= 2u || r->context == NULL || r->stock_backface_rasterizer == NULL ||
		r->stock_frontface_rasterizer == NULL)
	{
		SILK_DEBUG_LOG_A("Silk D3D11: stocking transparent draw has an invalid renderer or leg.\n");
		return 0;
	}

	index_offset = scene->stock_leg_index_offset[leg];
	index_count = scene->stock_leg_index_count[leg];
	if (index_count == 0u || index_count % 3u != 0u || index_offset > scene->stock_index_count ||
		index_count > scene->stock_index_count - index_offset)
	{
		char message[160];
		snprintf(
			message, sizeof(message), "Silk D3D11: stocking leg %u has an invalid transparent index range.\n", leg);
		SILK_DEBUG_LOG_A(message);
		return 0;
	}

	SILK_DEBUG_CPU_BEGIN(submit_timer);
	/* Match Three.js DoubleSide: draw all back-facing fragments before front-facing fragments. */
	ID3D11DeviceContext_RSSetState(r->context, r->stock_backface_rasterizer);
	SILK_DEBUG_GPU_BEGIN(r, gpu_backface_scope, "stocking.backface.draw_indexed");
	ID3D11DeviceContext_DrawIndexed(r->context, index_count, index_offset, 0);
	SILK_DEBUG_GPU_END(r, gpu_backface_scope);
	ID3D11DeviceContext_RSSetState(r->context, r->stock_frontface_rasterizer);
	SILK_DEBUG_GPU_BEGIN(r, gpu_frontface_scope, "stocking.frontface.draw_indexed");
	ID3D11DeviceContext_DrawIndexed(r->context, index_count, index_offset, 0);
	SILK_DEBUG_GPU_END(r, gpu_frontface_scope);
	SILK_DEBUG_CPU_END(submit_timer, "renderer.stocking_leg_submit.cpu");
	return 1;
}

static void silk_renderer_draw_textile(SilkRenderer *r,
									   ID3D11Buffer *vb,
									   ID3D11Buffer *ib,
									   uint32_t index_count,
									   ID3D11VertexShader *vertex_shader,
									   ID3D11PixelShader *pixel_shader,
									   const float tint[4],
									   int transparent,
									   const char *gpu_label)
{
	UINT stride = (UINT)sizeof(SilkVertex), offset = 0u;
	SilkCameraCB cb;
	ID3D11ShaderResourceView *wool = r->wool_srv;
	ID3D11ShaderResourceView *null_srv = NULL;
	ID3D11SamplerState *sampler = r->fabric_sampler;
	ID3D11SamplerState *null_sampler = NULL;

	SILK_DEBUG_CPU_BEGIN(submit_timer);
	silk_renderer_update_camera(r, &cb, tint);
	ID3D11DeviceContext_UpdateSubresource(r->context, (ID3D11Resource *)r->camera_cb, 0u, NULL, &cb, 0u, 0u);
	ID3D11DeviceContext_IASetInputLayout(r->context, r->skirt_layout);
	ID3D11DeviceContext_IASetVertexBuffers(r->context, 0u, 1u, &vb, &stride, &offset);
	ID3D11DeviceContext_IASetIndexBuffer(r->context, ib, DXGI_FORMAT_R32_UINT, 0u);
	ID3D11DeviceContext_VSSetShader(r->context, vertex_shader, NULL, 0u);
	ID3D11DeviceContext_PSSetShader(r->context, pixel_shader, NULL, 0u);
	ID3D11DeviceContext_VSSetConstantBuffers(r->context, 0u, 1u, &r->camera_cb);
	ID3D11DeviceContext_PSSetConstantBuffers(r->context, 0u, 1u, &r->camera_cb);
	ID3D11DeviceContext_PSSetShaderResources(r->context, 0u, 1u, &wool);
	ID3D11DeviceContext_PSSetSamplers(r->context, 0u, 1u, &sampler);
	ID3D11DeviceContext_OMSetBlendState(r->context, transparent ? r->stock_blend : NULL, NULL, 0xffffffffu);
	ID3D11DeviceContext_OMSetDepthStencilState(r->context, transparent ? r->stock_depth : NULL, 0u);
	SILK_DEBUG_GPU_BEGIN(r, gpu_scope, gpu_label);
	ID3D11DeviceContext_DrawIndexed(r->context, index_count, 0u, 0);
	SILK_DEBUG_GPU_END(r, gpu_scope);

	ID3D11DeviceContext_PSSetShaderResources(r->context, 0u, 1u, &null_srv);
	ID3D11DeviceContext_PSSetSamplers(r->context, 0u, 1u, &null_sampler);
	ID3D11DeviceContext_OMSetBlendState(r->context, NULL, NULL, 0xffffffffu);
	ID3D11DeviceContext_OMSetDepthStencilState(r->context, NULL, 0u);
	SILK_DEBUG_CPU_END(submit_timer, "renderer.textile_submit.cpu");
}

static void silk_renderer_draw_skirt(SilkRenderer *r, const float tint[4])
{
	silk_renderer_draw_textile(
		r, r->skirt_vb, r->skirt_ib, r->skirt_index_count, r->skirt_vs, r->skirt_ps, tint, 0, "skirt.opaque");
	silk_renderer_draw_textile(
		r, r->skirt_vb, r->skirt_ib, r->skirt_index_count, r->skirt_pile_vs, r->skirt_pile_ps, tint, 1, "skirt.pile");
}

static void silk_renderer_draw_hem(SilkRenderer *r, const float tint[4])
{
	silk_renderer_draw_textile(
		r, r->hem_vb, r->hem_ib, r->hem_index_count, r->skirt_vs, r->hem_ps, tint, 0, "skirt.hem");
}

static void silk_renderer_draw_waistband(SilkRenderer *r, const float tint[4])
{
	silk_renderer_draw_textile(r,
							   r->waistband_vb,
							   r->waistband_ib,
							   r->waistband_index_count,
							   r->skirt_vs,
							   r->waistband_ps,
							   tint,
							   0,
							   "skirt.waistband");
}

static void silk_renderer_draw_solid(SilkRenderer *r,
									 ID3D11Buffer *vb,
									 ID3D11Buffer *ib,
									 uint32_t index_count,
									 const float tint[4],
									 const char *gpu_label)
{
	UINT stride = (UINT)sizeof(SilkVertex), offset = 0u;
	SilkCameraCB cb;
	ID3D11ShaderResourceView *skin_srvs[3] = {r->skin_dermis_srv, r->skin_grain_srv, r->skin_photo_srv};
	ID3D11ShaderResourceView *edge_shadow_srv = r->edge_shadow_srv;
	ID3D11ShaderResourceView *null_srv = NULL;
	ID3D11ShaderResourceView *null_srvs[3] = {NULL, NULL, NULL};
	ID3D11SamplerState *sampler = r->fabric_sampler;
	ID3D11SamplerState *null_sampler = NULL;
	SILK_DEBUG_CPU_BEGIN(submit_timer);
	silk_renderer_update_camera(r, &cb, tint);
	ID3D11DeviceContext_UpdateSubresource(r->context, (ID3D11Resource *)r->camera_cb, 0u, NULL, &cb, 0u, 0u);
	ID3D11DeviceContext_IASetInputLayout(r->context, r->solid_layout);
	ID3D11DeviceContext_IASetVertexBuffers(r->context, 0u, 1u, &vb, &stride, &offset);
	ID3D11DeviceContext_IASetIndexBuffer(r->context, ib, DXGI_FORMAT_R32_UINT, 0u);
	ID3D11DeviceContext_VSSetShader(r->context, r->solid_vs, NULL, 0u);
	ID3D11DeviceContext_PSSetShader(r->context, r->solid_ps, NULL, 0u);
	ID3D11DeviceContext_VSSetConstantBuffers(r->context, 0u, 1u, &r->camera_cb);
	ID3D11DeviceContext_PSSetConstantBuffers(r->context, 0u, 1u, &r->camera_cb);
	ID3D11DeviceContext_PSSetShaderResources(r->context, 0u, 1u, &edge_shadow_srv);
	ID3D11DeviceContext_PSSetShaderResources(r->context, 1u, 3u, skin_srvs);
	ID3D11DeviceContext_PSSetSamplers(r->context, 0u, 1u, &r->edge_shadow_sampler);
	ID3D11DeviceContext_PSSetSamplers(r->context, 1u, 1u, &sampler);
	ID3D11DeviceContext_OMSetBlendState(r->context, NULL, NULL, 0xffffffffu);
	ID3D11DeviceContext_OMSetDepthStencilState(r->context, NULL, 0u);
	SILK_DEBUG_GPU_BEGIN(r, gpu_scope, gpu_label);
	ID3D11DeviceContext_DrawIndexed(r->context, index_count, 0u, 0);
	SILK_DEBUG_GPU_END(r, gpu_scope);
	ID3D11DeviceContext_PSSetShaderResources(r->context, 0u, 1u, &null_srv);
	ID3D11DeviceContext_PSSetShaderResources(r->context, 1u, 3u, null_srvs);
	ID3D11DeviceContext_PSSetSamplers(r->context, 0u, 1u, &null_sampler);
	ID3D11DeviceContext_PSSetSamplers(r->context, 1u, 1u, &null_sampler);
	SILK_DEBUG_CPU_END(submit_timer, "renderer.solid_submit.cpu");
}

int silk_renderer_draw(SilkRenderer *r,
					   SilkSceneData *scene,
					   float dt,
					   float elapsed,
					   uint32_t drag_index,
					   SilkVec3 drag_origin,
					   SilkVec3 drag_point,
					   int drag_enabled)
{
	const float body_tint[4] = {0.64f, 0.43f, 0.36f, 1.0f};
	const float skirt_tint[4] = {0.163f, 0.170f, 0.189f, 1.0f};
	const float hosiery_tint[4] = {0.010f, 0.009f, 0.013f, 0.69f};
	const float clear[4] = {0.105f, 0.165f, 0.185f, 1.0f};
	SilkCameraCB cb;
	UINT stride, offset = 0u;
	HRESULT present_result;
	const float fixed_dt = 1.0f / 90.0f;
	ID3D11ShaderResourceView *particles;
	uint32_t first_leg, second_leg;
	int right_is_near;

	if (r == NULL || !r->initialized || r->fatal_error || scene == NULL || r->width == 0u || r->height == 0u)
		return 0;

	SILK_DEBUG_GPU_FRAME_BEGIN(r);
	SILK_DEBUG_GPU_BEGIN(r, gpu_frame_scope, "frame.gpu.queue_elapsed_before_present");
	SILK_DEBUG_CPU_BEGIN(frame_submit_timer);
	dt = dt < 0.0f ? 0.0f : (dt > 0.055f ? 0.055f : dt);
	if (drag_enabled != 0)
	{
		r->cloth_accumulator += dt;
		while (r->cloth_accumulator + 1.0e-7f >= fixed_dt)
		{
			silk_renderer_dispatch_cloth(
				r, scene, fixed_dt, elapsed, drag_index, drag_origin, drag_point, drag_enabled);
			r->cloth_accumulator -= fixed_dt;
		}
		r->cloth_is_rest = 0;
	}
	else if (!r->cloth_is_rest)
	{
		silk_renderer_dispatch_cloth(r, scene, fixed_dt, elapsed, drag_index, drag_origin, drag_point, 0);
		r->cloth_accumulator = 0.0f;
		r->cloth_is_rest = 1;
	}

	ID3D11DeviceContext_OMSetRenderTargets(r->context, 1u, &r->rtv, r->dsv);
	SILK_DEBUG_GPU_BEGIN(r, gpu_clear_scope, "frame.clear_targets");
	ID3D11DeviceContext_ClearRenderTargetView(r->context, r->rtv, clear);
	ID3D11DeviceContext_ClearDepthStencilView(r->context, r->dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0u);
	SILK_DEBUG_GPU_END(r, gpu_clear_scope);
	ID3D11DeviceContext_RSSetState(r->context, r->rasterizer);
	ID3D11DeviceContext_IASetPrimitiveTopology(r->context, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	if (silk_skirt_take_dirty(scene))
	{
		SILK_DEBUG_CPU_BEGIN(skirt_upload_timer);
		SILK_DEBUG_GPU_BEGIN(r, gpu_skirt_upload_scope, "skirt.dynamic_mesh_upload");
		if (silk_renderer_upload_dynamic_mesh(r->context, r->skirt_vb, &scene->skirt) &&
			silk_renderer_upload_dynamic_mesh(r->context, r->hem_vb, &scene->hem_facing) &&
			silk_renderer_upload_dynamic_mesh(r->context, r->waistband_vb, &scene->waistband))
		{
			if (!silk_renderer_update_edge_shadow(r, &scene->skirt))
				SILK_DEBUG_LOG_A("Silk: skirt edge-shadow update failed.\n");
		}
		else
			SILK_DEBUG_LOG_A("Silk: dynamic skirt vertex upload failed.\n");
		SILK_DEBUG_GPU_END(r, gpu_skirt_upload_scope);
		SILK_DEBUG_CPU_END(skirt_upload_timer, "renderer.skirt_upload_submit.cpu");
	}
	silk_renderer_draw_solid(r, r->body_vb, r->body_ib, r->body_index_count, body_tint, "solid.body");
	silk_renderer_draw_solid(r, r->briefs_vb, r->briefs_ib, r->briefs_index_count, body_tint, "solid.briefs");
	silk_renderer_draw_skirt(r, skirt_tint);
	silk_renderer_draw_hem(r, (const float[4]){0.147f, 0.155f, 0.181f, 1.0f});
	silk_renderer_draw_waistband(r, (const float[4]){0.139f, 0.145f, 0.162f, 1.0f});

	silk_renderer_update_camera(r, &cb, hosiery_tint);
	ID3D11DeviceContext_UpdateSubresource(r->context, (ID3D11Resource *)r->camera_cb, 0u, NULL, &cb, 0u, 0u);
	stride = 2u * (UINT)sizeof(float);
	ID3D11DeviceContext_IASetInputLayout(r->context, r->stock_layout);
	ID3D11DeviceContext_IASetVertexBuffers(r->context, 0u, 1u, &r->stock_uv_vb, &stride, &offset);
	ID3D11DeviceContext_IASetIndexBuffer(r->context, r->stock_ib, DXGI_FORMAT_R32_UINT, 0u);
	ID3D11DeviceContext_VSSetShader(r->context, r->stock_vs, NULL, 0u);
	ID3D11DeviceContext_PSSetShader(r->context, r->stock_ps, NULL, 0u);
	ID3D11DeviceContext_VSSetConstantBuffers(r->context, 0u, 1u, &r->camera_cb);
	ID3D11DeviceContext_VSSetConstantBuffers(r->context, 1u, 1u, &r->cloth_cb);
	ID3D11DeviceContext_PSSetConstantBuffers(r->context, 0u, 1u, &r->camera_cb);
	particles = r->particle_srv[r->current_particle_buffer];
	{
		ID3D11ShaderResourceView *stock_srvs[6] = {particles,
												   r->stitch_particle_node_srv,
												   r->stitch_node_srv,
												   r->stitch_face_srv,
												   r->stock_attribute_srv,
												   r->stitch_adjacency_srv};
		ID3D11DeviceContext_VSSetShaderResources(r->context, 0u, 6u, stock_srvs);
	}
	ID3D11DeviceContext_OMSetBlendState(r->context, r->stock_blend, NULL, 0xffffffffu);
	ID3D11DeviceContext_OMSetDepthStencilState(r->context, r->stock_depth, 0u);
	right_is_near = 0.78f * sinf(r->yaw) + 0.10f * cosf(r->yaw) > 0.0f;
	first_leg = right_is_near ? 0u : 1u;
	second_leg = 1u - first_leg;
	if (!silk_renderer_draw_stocking_leg(r, scene, first_leg) || !silk_renderer_draw_stocking_leg(r, scene, second_leg))
	{
		SILK_DEBUG_GPU_END(r, gpu_frame_scope);
		SILK_DEBUG_GPU_FRAME_END(r);
		SILK_DEBUG_CPU_END(frame_submit_timer, "renderer.frame_submit.cpu");
		ID3D11DeviceContext_RSSetState(r->context, r->rasterizer);
		r->fatal_error = 1;
		return 0;
	}
	ID3D11DeviceContext_RSSetState(r->context, r->rasterizer);
	{
		ID3D11ShaderResourceView *null_srvs[6] = {NULL, NULL, NULL, NULL, NULL, NULL};
		ID3D11DeviceContext_VSSetShaderResources(r->context, 0u, 6u, null_srvs);
	}
	SILK_DEBUG_GPU_END(r, gpu_frame_scope);
	SILK_DEBUG_GPU_FRAME_END(r);
	SILK_DEBUG_CPU_END(frame_submit_timer, "renderer.frame_submit.cpu");
	SILK_DEBUG_CPU_BEGIN(present_timer);
	present_result = IDXGISwapChain_Present(r->swap_chain, 0u, 0u);
	SILK_DEBUG_CPU_END(present_timer, "renderer.present.cpu");
	if (FAILED(present_result))
	{
		char message[256];
		snprintf(message,
				 sizeof(message),
				 "Silk D3D11: swap-chain Present failed (HRESULT=0x%08lx).\n",
				 (unsigned long)present_result);
		SILK_DEBUG_LOG_A(message);
		if (r->device != NULL)
		{
			const HRESULT removed_reason = ID3D11Device_GetDeviceRemovedReason(r->device);
			if (FAILED(removed_reason))
			{
				snprintf(message,
						 sizeof(message),
						 "Silk D3D11: device removed reason (HRESULT=0x%08lx).\n",
						 (unsigned long)removed_reason);
				SILK_DEBUG_LOG_A(message);
			}
		}
		r->fatal_error = 1;
		return 0;
	}
	return 1;
}
