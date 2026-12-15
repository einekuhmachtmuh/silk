#include "renderer.h"
#include <math.h>
#include <string.h>
#define SILK_RENDERER_CAMERA_BASE_DISTANCE 7.0f
#define SILK_RENDERER_CAMERA_BASE_HEIGHT 3.96f

float silk_renderer_clamp_camera_pitch(float pitch)
{
	if (!isfinite(pitch))
		return 0.0f;
	if (pitch < -SILK_RENDERER_MAX_PITCH_RADIANS)
		return -SILK_RENDERER_MAX_PITCH_RADIANS;
	if (pitch > SILK_RENDERER_MAX_PITCH_RADIANS)
		return SILK_RENDERER_MAX_PITCH_RADIANS;
	return pitch;
}
static float silk_renderer_dot_vec3(SilkVec3 a, SilkVec3 b)
{
	return a.x * b.x + a.y * b.y + a.z * b.z;
}
static SilkVec3 silk_renderer_subtract_vec3(SilkVec3 a, SilkVec3 b)
{
	SilkVec3 r = {a.x - b.x, a.y - b.y, a.z - b.z};
	return r;
}
static SilkVec3 silk_renderer_cross_vec3(SilkVec3 a, SilkVec3 b)
{
	SilkVec3 r = {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
	return r;
}
static float silk_renderer_get_camera_overview_height(const SilkRenderer *r)
{
	const float aspect = (float)r->width / (float)(r->height ? r->height : 1u);
	const float height = 2.28f / (aspect > 0.0f ? aspect : 1.0f);
	return fminf(4.197f, fmaxf(SILK_RENDERER_CAMERA_BASE_HEIGHT, height));
}
static float silk_renderer_get_camera_height(const SilkRenderer *r)
{
	return silk_renderer_get_camera_overview_height(r) * (r->distance / SILK_RENDERER_CAMERA_BASE_DISTANCE);
}
static float silk_renderer_get_camera_target_y(const SilkRenderer *r)
{
	return 4.357f - silk_renderer_get_camera_overview_height(r) * 0.5f;
}
static int silk_renderer_intersect_ray_triangle(SilkVec3 origin,
												SilkVec3 direction,
												SilkVec3 a,
												SilkVec3 b,
												SilkVec3 c,
												float *distance,
												float *bary_u,
												float *bary_v)
{
	SilkVec3 edge1 = silk_renderer_subtract_vec3(b, a), edge2 = silk_renderer_subtract_vec3(c, a);
	SilkVec3 pvec = silk_renderer_cross_vec3(direction, edge2), tvec, qvec;
	float determinant = silk_renderer_dot_vec3(edge1, pvec), inverse, u, v, t;
	if (fabsf(determinant) < 1.0e-8f)
		return 0;
	inverse = 1.0f / determinant;
	tvec = silk_renderer_subtract_vec3(origin, a);
	u = silk_renderer_dot_vec3(tvec, pvec) * inverse;
	if (u < 0.0f || u > 1.0f)
		return 0;
	qvec = silk_renderer_cross_vec3(tvec, edge1);
	v = silk_renderer_dot_vec3(direction, qvec) * inverse;
	if (v < 0.0f || u + v > 1.0f)
		return 0;
	t = silk_renderer_dot_vec3(edge2, qvec) * inverse;
	if (t <= 0.0f)
		return 0;
	*distance = t;
	*bary_u = u;
	*bary_v = v;
	return 1;
}

int silk_renderer_pick_surface(
	const SilkRenderer *r, const SilkSceneData *scene, int mouse_x, int mouse_y, SilkPickHit *hit)
{
	float pitch, cp, sp, sy, cy, aspect, ortho_height, ndc_x, ndc_y;
	SilkVec3 origin, target, forward, right, up, direction, hit_point;
	float best = 1.0e30f;
	uint32_t i;
	if (hit == NULL)
		return 0;
	memset(hit, 0, sizeof(*hit));
	hit->surface = SILK_PICK_SURFACE_NONE;
	if (r == NULL || scene == NULL || !r->initialized || r->width == 0u || r->height == 0u)
		return 0;
	pitch = silk_renderer_clamp_camera_pitch(r->pitch);
	cp = cosf(pitch);
	sp = sinf(pitch);
	sy = sinf(r->yaw);
	cy = cosf(r->yaw);
	aspect = (float)r->width / (float)r->height;
	ortho_height = silk_renderer_get_camera_height(r);
	ndc_x = 2.0f * (float)mouse_x / (float)r->width - 1.0f;
	ndc_y = 1.0f - 2.0f * (float)mouse_y / (float)r->height;
	target = (SilkVec3){
		r->camera_pan_world.x, silk_renderer_get_camera_target_y(r) + r->camera_pan_world.y, r->camera_pan_world.z};
	origin = (SilkVec3){target.x + sy * SILK_RENDERER_CAMERA_BASE_DISTANCE * cp,
						target.y + sp * SILK_RENDERER_CAMERA_BASE_DISTANCE,
						target.z + cy * SILK_RENDERER_CAMERA_BASE_DISTANCE * cp};
	forward = (SilkVec3){-sy * cp, -sp, -cy * cp};
	right = (SilkVec3){-cy, 0.0f, sy};
	up = silk_renderer_cross_vec3(forward, right);
	{
		const float horizontal = ndc_x * aspect * ortho_height * .5f;
		const float vertical = ndc_y * ortho_height * .5f;
		origin.x += right.x * horizontal + up.x * vertical;
		origin.y += right.y * horizontal + up.y * vertical;
		origin.z += right.z * horizontal + up.z * vertical;
	}
	direction = forward;

	/* Opaque body surfaces block the interaction just as they do in the source scene. */
	for (i = 0u; i + 2u < scene->body.index_count; i += 3u)
	{
		uint32_t ia = scene->body.indices[i], ib = scene->body.indices[i + 1u], ic = scene->body.indices[i + 2u];
		SilkVec3 a, b, c;
		float distance, u, v;
		if (ia >= scene->body.vertex_count || ib >= scene->body.vertex_count || ic >= scene->body.vertex_count)
			continue;
		a = (SilkVec3){scene->body.vertices[ia].position[0],
					   scene->body.vertices[ia].position[1],
					   scene->body.vertices[ia].position[2]};
		b = (SilkVec3){scene->body.vertices[ib].position[0],
					   scene->body.vertices[ib].position[1],
					   scene->body.vertices[ib].position[2]};
		c = (SilkVec3){scene->body.vertices[ic].position[0],
					   scene->body.vertices[ic].position[1],
					   scene->body.vertices[ic].position[2]};
		if (silk_renderer_intersect_ray_triangle(origin, direction, a, b, c, &distance, &u, &v) && distance < best)
		{
			best = distance;
			hit->surface = SILK_PICK_SURFACE_BLOCKED;
			hit->triangle[0] = ia;
			hit->triangle[1] = ib;
			hit->triangle[2] = ic;
			hit->barycentric[0] = 1.0f - u - v;
			hit->barycentric[1] = u;
			hit->barycentric[2] = v;
			hit_point = (SilkVec3){origin.x + direction.x * distance,
								   origin.y + direction.y * distance,
								   origin.z + direction.z * distance};
		}
	}

	/* The fitted brief is opaque and blocks picking of the hosiery underneath. */
	for (i = 0u; i + 2u < scene->briefs.index_count; i += 3u)
	{
		const uint32_t ia = scene->briefs.indices[i];
		const uint32_t ib = scene->briefs.indices[i + 1u];
		const uint32_t ic = scene->briefs.indices[i + 2u];
		SilkVec3 a, b, c;
		float distance, u, v;

		if (ia >= scene->briefs.vertex_count || ib >= scene->briefs.vertex_count || ic >= scene->briefs.vertex_count)
			continue;
		a = (SilkVec3){scene->briefs.vertices[ia].position[0],
					   scene->briefs.vertices[ia].position[1],
					   scene->briefs.vertices[ia].position[2]};
		b = (SilkVec3){scene->briefs.vertices[ib].position[0],
					   scene->briefs.vertices[ib].position[1],
					   scene->briefs.vertices[ib].position[2]};
		c = (SilkVec3){scene->briefs.vertices[ic].position[0],
					   scene->briefs.vertices[ic].position[1],
					   scene->briefs.vertices[ic].position[2]};
		if (silk_renderer_intersect_ray_triangle(origin, direction, a, b, c, &distance, &u, &v) && distance < best)
		{
			best = distance;
			hit->surface = SILK_PICK_SURFACE_BLOCKED;
			hit->triangle[0] = ia;
			hit->triangle[1] = ib;
			hit->triangle[2] = ic;
			hit->barycentric[0] = 1.0f - u - v;
			hit->barycentric[1] = u;
			hit->barycentric[2] = v;
			hit_point = (SilkVec3){origin.x + direction.x * distance,
								   origin.y + direction.y * distance,
								   origin.z + direction.z * distance};
		}
	}

	/* The folded return maps back to the driving triangle on the outer skirt. */
	for (i = 0u; i + 2u < scene->hem_facing.index_count; i += 3u)
	{
		uint32_t ha = scene->hem_facing.indices[i], hb = scene->hem_facing.indices[i + 1u],
				 hc = scene->hem_facing.indices[i + 2u];
		SilkVec3 a, b, c;
		float distance, u, v, w, uvx, uvy;
		float across, down, fx, fy;
		uint32_t col, row, stride = SILK_SKIRT_RENDER_GRID_U + 1u, oa, ob;
		if (ha >= scene->hem_facing.vertex_count || hb >= scene->hem_facing.vertex_count ||
			hc >= scene->hem_facing.vertex_count)
			continue;
		a = (SilkVec3){scene->hem_facing.vertices[ha].position[0],
					   scene->hem_facing.vertices[ha].position[1],
					   scene->hem_facing.vertices[ha].position[2]};
		b = (SilkVec3){scene->hem_facing.vertices[hb].position[0],
					   scene->hem_facing.vertices[hb].position[1],
					   scene->hem_facing.vertices[hb].position[2]};
		c = (SilkVec3){scene->hem_facing.vertices[hc].position[0],
					   scene->hem_facing.vertices[hc].position[1],
					   scene->hem_facing.vertices[hc].position[2]};
		if (!silk_renderer_intersect_ray_triangle(origin, direction, a, b, c, &distance, &u, &v) || distance >= best)
			continue;
		w = 1.0f - u - v;
		uvx = scene->hem_facing.vertices[ha].uv[0] * w + scene->hem_facing.vertices[hb].uv[0] * u +
			  scene->hem_facing.vertices[hc].uv[0] * v;
		uvy = scene->hem_facing.vertices[ha].uv[1] * w + scene->hem_facing.vertices[hb].uv[1] * u +
			  scene->hem_facing.vertices[hc].uv[1] * v;
		across = fminf(1.0f, fmaxf(0.0f, uvx)) * (float)SILK_SKIRT_RENDER_GRID_U;
		down = fminf(1.0f, fmaxf(0.0f, uvy)) * (float)SILK_SKIRT_RENDER_GRID_V;
		col = (uint32_t)fminf((float)(SILK_SKIRT_RENDER_GRID_U - 1u), floorf(across));
		row = (uint32_t)fminf((float)(SILK_SKIRT_RENDER_GRID_V - 1u), floorf(down));
		fx = across - (float)col;
		fy = down - (float)row;
		oa = row * stride + col;
		ob = oa + stride;
		if (fx >= fy)
		{
			hit->triangle[0] = oa;
			hit->triangle[1] = oa + 1u;
			hit->triangle[2] = ob + 1u;
			hit->barycentric[0] = 1.0f - fx;
			hit->barycentric[1] = fx - fy;
			hit->barycentric[2] = fy;
		}
		else
		{
			hit->triangle[0] = oa;
			hit->triangle[1] = ob + 1u;
			hit->triangle[2] = ob;
			hit->barycentric[0] = 1.0f - fy;
			hit->barycentric[1] = fx;
			hit->barycentric[2] = fy - fx;
		}
		hit->surface = SILK_PICK_SURFACE_SKIRT;
		hit_point = (SilkVec3){0.0f, 0.0f, 0.0f};
		for (row = 0u; row < 3u; ++row)
		{
			const SilkVertex *outer = &scene->skirt.vertices[hit->triangle[row]];
			float weight = hit->barycentric[row];
			hit_point.x += outer->position[0] * weight;
			hit_point.y += outer->position[1] * weight;
			hit_point.z += outer->position[2] * weight;
		}
		best = distance;
	}
	for (i = 0u; i + 2u < scene->skirt.index_count; i += 3u)
	{
		uint32_t ia = scene->skirt.indices[i], ib = scene->skirt.indices[i + 1u], ic = scene->skirt.indices[i + 2u];
		SilkVec3 a, b, c;
		float distance, u, v;
		if (ia >= scene->skirt.vertex_count || ib >= scene->skirt.vertex_count || ic >= scene->skirt.vertex_count)
			continue;
		a = (SilkVec3){scene->skirt.vertices[ia].position[0],
					   scene->skirt.vertices[ia].position[1],
					   scene->skirt.vertices[ia].position[2]};
		b = (SilkVec3){scene->skirt.vertices[ib].position[0],
					   scene->skirt.vertices[ib].position[1],
					   scene->skirt.vertices[ib].position[2]};
		c = (SilkVec3){scene->skirt.vertices[ic].position[0],
					   scene->skirt.vertices[ic].position[1],
					   scene->skirt.vertices[ic].position[2]};
		if (silk_renderer_intersect_ray_triangle(origin, direction, a, b, c, &distance, &u, &v) && distance < best)
		{
			best = distance;
			hit->surface = SILK_PICK_SURFACE_SKIRT;
			hit->triangle[0] = ia;
			hit->triangle[1] = ib;
			hit->triangle[2] = ic;
			hit->barycentric[0] = 1.0f - u - v;
			hit->barycentric[1] = u;
			hit->barycentric[2] = v;
			hit_point = (SilkVec3){origin.x + direction.x * distance,
								   origin.y + direction.y * distance,
								   origin.z + direction.z * distance};
		}
	}
	if (scene->particles != NULL && scene->stock_indices != NULL)
	{
		for (i = 0u; i + 2u < scene->stock_index_count; i += 3u)
		{
			uint32_t ia = scene->stock_indices[i], ib = scene->stock_indices[i + 1u], ic = scene->stock_indices[i + 2u];
			const SilkParticle *pa, *pb, *pc;
			SilkVec3 a, b, c;
			float distance, u, v, w;
			if (ia >= scene->stock_vertex_count || ib >= scene->stock_vertex_count || ic >= scene->stock_vertex_count)
				continue;
			pa = &scene->particles[ia];
			pb = &scene->particles[ib];
			pc = &scene->particles[ic];
			a = (SilkVec3){pa->rest[0], pa->rest[1], pa->rest[2]};
			b = (SilkVec3){pb->rest[0], pb->rest[1], pb->rest[2]};
			c = (SilkVec3){pc->rest[0], pc->rest[1], pc->rest[2]};
			if (silk_renderer_intersect_ray_triangle(origin, direction, a, b, c, &distance, &u, &v) && distance < best)
			{
				best = distance;
				hit->surface = SILK_PICK_SURFACE_STOCKING;
				hit->triangle[0] = ia;
				hit->triangle[1] = ib;
				hit->triangle[2] = ic;
				w = 1.0f - u - v;
				hit->barycentric[0] = w;
				hit->barycentric[1] = u;
				hit->barycentric[2] = v;
				hit->particle_index = w >= u && w >= v ? ia : (u >= v ? ib : ic);
				hit_point = (SilkVec3){origin.x + direction.x * distance,
									   origin.y + direction.y * distance,
									   origin.z + direction.z * distance};
			}
		}
	}
	if (hit->surface == SILK_PICK_SURFACE_NONE)
		return 0;
	hit->distance = best;
	hit->point = hit_point;
	return 1;
}

int silk_renderer_pick_particle(
	const SilkRenderer *r, const SilkSceneData *scene, int mouse_x, int mouse_y, uint32_t *particle_index)
{
	SilkPickHit hit;
	if (particle_index == NULL || !silk_renderer_pick_surface(r, scene, mouse_x, mouse_y, &hit) ||
		hit.surface != SILK_PICK_SURFACE_STOCKING)
		return 0;
	*particle_index = hit.particle_index;
	return 1;
}

SilkVec3 silk_renderer_calculate_skirt_drag_delta(const SilkRenderer *r, int dx, int dy)
{
	SilkVec3 result = {0.0f, 0.0f, 0.0f}, forward, right, up;
	float pitch, cp, sp, sy, cy, scale, move_x, move_y, distance, depth, clamp_scale;
	if (r == NULL || r->height == 0u)
		return result;
	pitch = silk_renderer_clamp_camera_pitch(r->pitch);
	cp = cosf(pitch);
	sp = sinf(pitch);
	sy = sinf(r->yaw);
	cy = cosf(r->yaw);
	forward = (SilkVec3){-sy * cp, -sp, -cy * cp};
	right = (SilkVec3){-cy, 0.0f, sy};
	up = silk_renderer_cross_vec3(forward, right);
	scale = silk_renderer_get_camera_height(r) / (float)r->height;
	move_x = (float)dx * scale;
	move_y = -(float)dy * scale;
	distance = hypotf(move_x, move_y);
	clamp_scale = distance > .78f ? .78f / distance : 1.0f;
	move_x *= clamp_scale;
	move_y *= clamp_scale;
	depth = fminf(.30f, distance * .48f);
	result.x = right.x * move_x + up.x * move_y - forward.x * depth;
	result.y = right.y * move_x + up.y * move_y - forward.y * depth;
	result.z = right.z * move_x + up.z * move_y - forward.z * depth;
	return result;
}

SilkVec3 silk_renderer_calculate_drag_target(const SilkRenderer *r, SilkVec3 origin, int dx, int dy)
{
	SilkVec3 target = origin;
	float pitch, cp, sp, sy, cy, right_x, right_z, up_x, up_y, up_z, eye_x, eye_y, eye_z;
	float scale;
	if (r == NULL || r->height == 0u)
		return target;
	pitch = silk_renderer_clamp_camera_pitch(r->pitch);
	cp = cosf(pitch);
	sp = sinf(pitch);
	sy = sinf(r->yaw);
	cy = cosf(r->yaw);
	/* D3D left-handed camera basis: screen-right, screen-up and camera-to-eye. */
	right_x = -cy;
	right_z = sy;
	up_x = -sy * sp;
	up_y = cp;
	up_z = -cy * sp;
	eye_x = sy * cp;
	eye_y = sp;
	eye_z = cy * cp;
	scale = silk_renderer_get_camera_height(r) / (float)r->height;
	{
		const float move_x = (float)dx * scale, move_y = -(float)dy * scale;
		const float distance = hypotf(move_x, move_y);
		const float depth = distance > 0.0f ? .016f + fminf(.40f, distance * .57f) : 0.0f;
		target.x += right_x * move_x + up_x * move_y + eye_x * depth;
		target.y += up_y * move_y + eye_y * depth;
		target.z += right_z * move_x + up_z * move_y + eye_z * depth;
	}
	return target;
}
