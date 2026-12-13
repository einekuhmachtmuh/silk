#include "silk.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef SilkVec3 (*SilkPointFn)(void *context, float u, float v);

typedef struct SilkLoft {
	int kind;
	int side;
} SilkLoft;

static float silk_clampf(float x, float a, float b)
{
	return x < a ? a : (x > b ? b : x);
}

static float silk_smooth(float a, float b, float x)
{
	float t = silk_clampf((x - a) / (b - a), 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

static SilkVec3 silk_v3(float x, float y, float z)
{
	SilkVec3 r = { x, y, z };
	return r;
}

static SilkVec3 silk_sub(SilkVec3 a, SilkVec3 b)
{
	return silk_v3(a.x - b.x, a.y - b.y, a.z - b.z);
}

static SilkVec3 silk_cross(SilkVec3 a, SilkVec3 b)
{
	return silk_v3(a.y * b.z - a.z * b.y,
		a.z * b.x - a.x * b.z,
		a.x * b.y - a.y * b.x);
}

static void silk_normalize(SilkVec3 *v)
{
	float q = v->x * v->x + v->y * v->y + v->z * v->z;
	if (q > 1.0e-16f) {
		float k = 1.0f / sqrtf(q);
		v->x *= k;
		v->y *= k;
		v->z *= k;
	} else {
		v->x = 0.0f;
		v->y = 0.0f;
		v->z = 1.0f;
	}
}

static SilkVec3 silk_leg_point(float u, float v, int side)
{
	const float y = 0.055f + 3.37f * v;
	const float calf = expf(-((y - 0.68f) / 0.43f) * ((y - 0.68f) / 0.43f));
	const float knee = expf(-((y - 1.48f) / 0.24f) * ((y - 1.48f) / 0.24f));
	const float thigh = silk_smooth(1.34f, 2.62f, y);
	const float rx = 0.071f + 0.040f * calf + 0.104f * thigh - 0.012f * knee;
	const float rz = rx * (0.78f + 0.05f * silk_smooth(1.0f, 2.8f, y));
	const float a = u * 2.0f * SILK_PI;
	return silk_v3((float)side * 0.158f + sinf(a) * rx,
		y, cosf(a) * rz);
}

static SilkVec3 silk_body_point(void *opaque, float u, float v)
{
	SilkLoft *loft = (SilkLoft *)opaque;
	if (loft->kind == 0)
		return silk_leg_point(u, v, loft->side);

	{
		const float y = 2.65f + 1.40f * v;
		const float swell = sinf(v * SILK_PI * 0.72f);
		const float rx = 0.205f + 0.082f * swell;
		const float rz = 0.155f + 0.055f * swell;
		const float a = u * 2.0f * SILK_PI;
		return silk_v3(sinf(a) * rx, y, cosf(a) * rz);
	}
}

static SilkVec3 silk_skirt_point(void *opaque, float u, float v)
{
	const float a = u * 2.0f * SILK_PI;
	const float pleat = cosf(16.0f * a + 0.18f * sinf(3.0f * a));
	const float flare = 1.0f - v;
	const float rx = 0.286f + 0.126f * flare + 0.010f * pleat * flare;
	const float rz = 0.188f + 0.095f * flare + 0.008f * pleat * flare;
	const float y = 2.98f + 0.61f * v + 0.012f * pleat * flare;
	(void)opaque;
	return silk_v3(sinf(a) * rx, y, cosf(a) * rz);
}

static int silk_mesh_append(SilkMesh *mesh, uint32_t u_count, uint32_t v_count,
	SilkPointFn point, void *context)
{
	const uint32_t rows = v_count + 1u;
	const uint32_t cols = u_count + 1u;
	const uint32_t vc = rows * cols;
	const uint32_t ic = u_count * v_count * 6u;
	const uint32_t base = mesh->vertex_count;
	SilkVertex *new_vertices;
	uint32_t *new_indices;
	uint32_t j, i, k = 0u;

	new_vertices = (SilkVertex *)realloc(mesh->vertices,
		(size_t)(mesh->vertex_count + vc) * sizeof(SilkVertex));
	new_indices = (uint32_t *)realloc(mesh->indices,
		(size_t)(mesh->index_count + ic) * sizeof(uint32_t));
	if (new_vertices == NULL || new_indices == NULL) {
		if (new_vertices != NULL)
			mesh->vertices = new_vertices;
		if (new_indices != NULL)
			mesh->indices = new_indices;
		return 0;
	}
	mesh->vertices = new_vertices;
	mesh->indices = new_indices;

	for (j = 0u; j <= v_count; ++j) {
		for (i = 0u; i <= u_count; ++i) {
			const float u = (float)i / (float)u_count;
			const float v = (float)j / (float)v_count;
			SilkVec3 p = point(context, u, v);
			SilkVertex *out = &mesh->vertices[base + j * cols + i];
			out->position[0] = p.x;
			out->position[1] = p.y;
			out->position[2] = p.z;
			out->normal[0] = out->normal[1] = out->normal[2] = 0.0f;
			out->uv[0] = u;
			out->uv[1] = v;
		}
	}

	for (j = 0u; j < v_count; ++j) {
		for (i = 0u; i < u_count; ++i) {
			const uint32_t a = base + j * cols + i;
			const uint32_t b = a + cols;
			uint32_t *q = &mesh->indices[mesh->index_count + k];
			q[0] = a; q[1] = a + 1u; q[2] = b + 1u;
			q[3] = a; q[4] = b + 1u; q[5] = b;
			k += 6u;
		}
	}

	mesh->vertex_count += vc;
	mesh->index_count += ic;
	return 1;
}

static void silk_mesh_compute_normals(SilkMesh *mesh)
{
	uint32_t i;
	for (i = 0u; i < mesh->index_count; i += 3u) {
		const uint32_t ia = mesh->indices[i];
		const uint32_t ib = mesh->indices[i + 1u];
		const uint32_t ic = mesh->indices[i + 2u];
		SilkVertex *a = &mesh->vertices[ia];
		SilkVertex *b = &mesh->vertices[ib];
		SilkVertex *c = &mesh->vertices[ic];
		SilkVec3 pa = { a->position[0], a->position[1], a->position[2] };
		SilkVec3 pb = { b->position[0], b->position[1], b->position[2] };
		SilkVec3 pc = { c->position[0], c->position[1], c->position[2] };
		SilkVec3 n = silk_cross(silk_sub(pb, pa), silk_sub(pc, pa));
		a->normal[0] += n.x; a->normal[1] += n.y; a->normal[2] += n.z;
		b->normal[0] += n.x; b->normal[1] += n.y; b->normal[2] += n.z;
		c->normal[0] += n.x; c->normal[1] += n.y; c->normal[2] += n.z;
	}
	for (i = 0u; i < mesh->vertex_count; ++i) {
		SilkVertex *v = &mesh->vertices[i];
		SilkVec3 n = { v->normal[0], v->normal[1], v->normal[2] };
		silk_normalize(&n);
		v->normal[0] = n.x; v->normal[1] = n.y; v->normal[2] = n.z;
	}
}

static void silk_build_body(void *argument)
{
	SilkSceneData *scene = (SilkSceneData *)argument;
	SilkLoft left_leg = { 0, -1 };
	SilkLoft right_leg = { 0, 1 };
	SilkLoft hips = { 1, 0 };

	silk_mesh_append(&scene->body, 64u, 96u, silk_body_point, &left_leg);
	silk_mesh_append(&scene->body, 64u, 96u, silk_body_point, &right_leg);
	silk_mesh_append(&scene->body, 96u, 36u, silk_body_point, &hips);
	silk_mesh_compute_normals(&scene->body);
}

static void silk_build_skirt(void *argument)
{
	SilkSceneData *scene = (SilkSceneData *)argument;
	silk_mesh_append(&scene->skirt, 128u, 16u, silk_skirt_point, NULL);
	silk_mesh_compute_normals(&scene->skirt);
}

static void silk_build_stockings(void *argument)
{
	SilkSceneData *scene = (SilkSceneData *)argument;
	const uint32_t cols = SILK_SOCK_U + 1u;
	const uint32_t rows = SILK_SOCK_V + 1u;
	const uint32_t grid = cols * rows;
	const uint32_t count = 2u * grid;
	uint32_t leg, j, i, cursor = 0u;

	scene->particles = (SilkParticle *)calloc(count, sizeof(SilkParticle));
	scene->stock_uv = (float *)malloc((size_t)count * 2u * sizeof(float));
	scene->stock_indices = (uint32_t *)malloc(
		(size_t)(2u * SILK_SOCK_U * SILK_SOCK_V * 6u) * sizeof(uint32_t));
	if (scene->particles == NULL || scene->stock_uv == NULL || scene->stock_indices == NULL)
		return;

	scene->stock_vertex_count = count;
	for (leg = 0u; leg < 2u; ++leg) {
		const int side = leg == 0u ? -1 : 1;
		const uint32_t base = leg * grid;
		for (j = 0u; j <= SILK_SOCK_V; ++j) {
			for (i = 0u; i <= SILK_SOCK_U; ++i) {
				const uint32_t id = base + j * cols + i;
				const float u = (float)i / (float)SILK_SOCK_U;
				const float v = (float)j / (float)SILK_SOCK_V;
				const SilkVec3 p = silk_leg_point(u, v, side);
				SilkParticle *particle = &scene->particles[id];
				particle->position[0] = particle->rest[0] = p.x;
				particle->position[1] = particle->rest[1] = p.y;
				particle->position[2] = particle->rest[2] = p.z;
				particle->position[3] = particle->rest[3] = 1.0f;
				scene->stock_uv[id * 2u] = u;
				scene->stock_uv[id * 2u + 1u] = v;
			}
		}
		for (j = 0u; j < SILK_SOCK_V; ++j) {
			for (i = 0u; i < SILK_SOCK_U; ++i) {
				const uint32_t a = base + j * cols + i;
				const uint32_t b = a + cols;
				scene->stock_indices[cursor++] = a;
				scene->stock_indices[cursor++] = a + 1u;
				scene->stock_indices[cursor++] = b + 1u;
				scene->stock_indices[cursor++] = a;
				scene->stock_indices[cursor++] = b + 1u;
				scene->stock_indices[cursor++] = b;
			}
		}
	}
	scene->stock_index_count = cursor;
}

void silk_scene_build(SilkSceneData *scene)
{
	if (scene == NULL)
		return;
	ZeroMemory(scene, sizeof(*scene));

	if (!silk_jobs_init(0u)) {
		silk_build_body(scene);
		silk_build_skirt(scene);
		silk_build_stockings(scene);
		return;
	}

	{
		const int body_queued = silk_jobs_submit(silk_build_body, scene);
		const int skirt_queued = silk_jobs_submit(silk_build_skirt, scene);
		const int stockings_queued = silk_jobs_submit(silk_build_stockings, scene);
		silk_jobs_wait();
		if (!body_queued) silk_build_body(scene);
		if (!skirt_queued) silk_build_skirt(scene);
		if (!stockings_queued) silk_build_stockings(scene);
	}
	silk_jobs_shutdown();
}

void silk_scene_destroy(SilkSceneData *scene)
{
	if (scene == NULL)
		return;
	free(scene->body.vertices);
	free(scene->body.indices);
	free(scene->skirt.vertices);
	free(scene->skirt.indices);
	free(scene->particles);
	free(scene->stock_uv);
	free(scene->stock_indices);
	ZeroMemory(scene, sizeof(*scene));
}
