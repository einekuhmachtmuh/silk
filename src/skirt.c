#include "skirt.h"
#include "debug.h"
#include "geometry.h"
#include "jobs.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SILK_SKIRT_SECTORS 18u
#define SILK_SKIRT_PHASES 9u
#define SILK_SKIRT_SIMULATION_U (SILK_SKIRT_SECTORS * SILK_SKIRT_PHASES)
#define SILK_SKIRT_SIMULATION_V 18u
#define SILK_SKIRT_SIMULATION_NODE_COUNT (SILK_SKIRT_SIMULATION_U * (SILK_SKIRT_SIMULATION_V + 1u))
#define SILK_SKIRT_RENDER_MESH_U 576u
#define SILK_SKIRT_RENDER_MESH_V 36u
#define SILK_SKIRT_RENDER_MESH_STRIDE (SILK_SKIRT_RENDER_MESH_U + 1u)
#define SILK_SKIRT_COLLISION_HULL_Y 144u
#define SILK_SKIRT_COLLISION_HULL_A 128u
#define SILK_SKIRT_COLLISION_HULL_STRIDE (SILK_SKIRT_COLLISION_HULL_A + 1u)
#define SILK_SKIRT_COLLISION_HULL_MIN_Y 2.39f
#define SILK_SKIRT_COLLISION_HULL_MAX_Y 4.39f
#define SILK_SKIRT_CENTER_Z (-.048f)
#define SILK_SKIRT_TAU 6.28318530717958647692f
#define SILK_SKIRT_FIXED_TIME_STEP (1.0f / 90.0f)

#define SILK_SKIRT_WAISTBAND_ROWS 16u
#define SILK_SKIRT_WAISTBAND_STRIDE SILK_SKIRT_RENDER_MESH_STRIDE
#define SILK_SKIRT_PARALLEL_PARTITION_COUNT 4u

typedef struct SilkSkirtLink
{
	uint16_t a;
	uint16_t b;
	float rest_length;
	float stiffness;
} SilkSkirtLink;

typedef struct SilkSkirtPin
{
	uint16_t index;
	SilkVec3 origin;
	float weight;
} SilkSkirtPin;

struct SilkSkirtSim
{
	SilkVec3 *rest;
	SilkVec3 *position;
	SilkVec3 *previous;
	SilkVec3 *calm_pose;
	float *mobility;
	float *hem;
	float *clearance;
	float *air_response;
	float *air_speed;
	float *flow_delay;
	float *exposure;
	SilkSkirtLink *links;
	uint32_t link_count;
	uint16_t *render_ids;
	float *render_weights;
	float *render_clearance;
	SilkVec3 *render_rest;
	float *hull_radii;
	float *hull_contact;
	SilkSkirtPin *pins;
	uint32_t pin_count;
	double *hem_angles;
	double *waist_angles;
	float *hem_turn;
	uint32_t hem_rows;
	float wind_x;
	float wind_z;
	float awake;
	float accumulator;
	int32_t last_gust;
	SilkVec3 grab_delta;
	int pinch;
	int dirty;
	int gpu_dirty;
	int initialized;
};

static const float silk_skirt_phases[SILK_SKIRT_PHASES] = {0.0f, .065f, .14f, .24f, .30f, .40f, .50f, .67f, .86f};

static const float silk_skirt_fold_profile[10][3] = {{0.0f, 0.0f, .035f},
													 {.065f, .061f, .027f},
													 {.14f, .108f, .002f},
													 {.24f, .151f, -.095f},
													 {.30f, .196f, -.109f},
													 {.40f, .29f, -.045f},
													 {.50f, .40f, -.012f},
													 {.67f, .56f, .008f},
													 {.86f, .82f, .021f},
													 {1.0f, 1.0f, .035f}};

static const float silk_skirt_initial_hem_profile[10][3] = {{0.0f, 0.0f, 0.0f},
															{0.0f, .003f, .0055f},
															{0.0f, .009f, .0095f},
															{0.0f, .016f, .0105f},
															{0.0f, .023f, .0078f},
															{0.0f, .026f, .002f},
															{.009f, .025f, 0.0f},
															{.034f, .023f, 0.0f},
															{.057f, .021f, 0.0f},
															{.069f, .012f, 0.0f}};

static float silk_skirt_clamp_value(float x, float a, float b)
{
	return x < a ? a : (x > b ? b : x);
}

static float silk_skirt_smoothstep(float a, float b, float x)
{
	float t = silk_skirt_clamp_value((x - a) / (b - a), 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

static SilkVec3 silk_skirt_add_vec3(SilkVec3 a, SilkVec3 b)
{
	SilkVec3 r = {a.x + b.x, a.y + b.y, a.z + b.z};
	return r;
}

static SilkVec3 silk_skirt_subtract_vec3(SilkVec3 a, SilkVec3 b)
{
	SilkVec3 r = {a.x - b.x, a.y - b.y, a.z - b.z};
	return r;
}

static SilkVec3 silk_skirt_scale_vec3(SilkVec3 a, float s)
{
	SilkVec3 r = {a.x * s, a.y * s, a.z * s};
	return r;
}

static float silk_skirt_dot_vec3(SilkVec3 a, SilkVec3 b)
{
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

static float silk_skirt_length_vec3(SilkVec3 a)
{
	return sqrtf(silk_skirt_dot_vec3(a, a));
}

static SilkVec3 silk_skirt_cross_vec3(SilkVec3 a, SilkVec3 b)
{
	SilkVec3 r = {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
	return r;
}

static void silk_skirt_normalize_vec3(SilkVec3 *v)
{
	float length = silk_skirt_length_vec3(*v);
	if (length > 1.0e-12f)
		*v = silk_skirt_scale_vec3(*v, 1.0f / length);
	else
	{
		v->x = 0.0f;
		v->y = 0.0f;
		v->z = 1.0f;
	}
}

static float silk_skirt_calculate_fold_slope(unsigned i, unsigned column)
{
	const unsigned count = 10u;
	float h0, h1, left, right, a, b, w0, w1;
	if (i == 0u)
		return (silk_skirt_fold_profile[1][column] - silk_skirt_fold_profile[0][column]) /
			   (silk_skirt_fold_profile[1][0] - silk_skirt_fold_profile[0][0]);
	if (i + 1u == count)
		return (silk_skirt_fold_profile[i][column] - silk_skirt_fold_profile[i - 1u][column]) /
			   (silk_skirt_fold_profile[i][0] - silk_skirt_fold_profile[i - 1u][0]);
	h0 = silk_skirt_fold_profile[i][0] - silk_skirt_fold_profile[i - 1u][0];
	h1 = silk_skirt_fold_profile[i + 1u][0] - silk_skirt_fold_profile[i][0];
	left = silk_skirt_fold_profile[i][column] - silk_skirt_fold_profile[i - 1u][column];
	right = silk_skirt_fold_profile[i + 1u][column] - silk_skirt_fold_profile[i][column];
	a = left / h0;
	b = right / h1;
	if (a * b <= 0.0f)
		return 0.0f;
	w0 = 2.0f * h1 + h0;
	w1 = h1 + 2.0f * h0;
	return (w0 + w1) / (w0 / a + w1 / b);
}

static float silk_skirt_sample_fold_profile(float x, unsigned column)
{
	unsigned i = 0u;
	float h, t, q, m0, m1;
	if (x <= silk_skirt_fold_profile[0][0])
		return silk_skirt_fold_profile[0][column];
	if (x >= 1.0f)
		return silk_skirt_fold_profile[9][column];
	while (i < 8u && x > silk_skirt_fold_profile[i + 1u][0])
		++i;
	h = silk_skirt_fold_profile[i + 1u][0] - silk_skirt_fold_profile[i][0];
	t = silk_skirt_clamp_value((x - silk_skirt_fold_profile[i][0]) / h, 0.0f, 1.0f);
	q = t * t;
	m0 = silk_skirt_calculate_fold_slope(i, column);
	m1 = silk_skirt_calculate_fold_slope(i + 1u, column);
	return (2.0f * q * t - 3.0f * q + 1.0f) * silk_skirt_fold_profile[i][column] + (q * t - 2.0f * q + t) * h * m0 +
		   (-2.0f * q * t + 3.0f * q) * silk_skirt_fold_profile[i + 1u][column] + (q * t - q) * h * m1;
}

static float silk_skirt_calculate_fold_depth(float phase)
{
	return (silk_skirt_sample_fold_profile(phase, 2u) + .109f) / .144f;
}

static float silk_skirt_calculate_pleat_factor(float v)
{
	return (.99f - .42f * silk_skirt_smoothstep(.36f, 1.0f, v)) * (1.0f - silk_skirt_smoothstep(.82f, 1.0f, v));
}

static uint32_t silk_skirt_get_node_index(uint32_t column, uint32_t row)
{
	return row * SILK_SKIRT_SIMULATION_U + column % SILK_SKIRT_SIMULATION_U;
}

static SilkVec3 silk_skirt_read_vertex_position(const SilkVertex *v)
{
	SilkVec3 p = {v->position[0], v->position[1], v->position[2]};
	return p;
}

static void silk_skirt_write_vertex_position(SilkVertex *v, SilkVec3 p)
{
	v->position[0] = p.x;
	v->position[1] = p.y;
	v->position[2] = p.z;
}

static float silk_skirt_sample_collision_hull(const SilkSkirtSim *sim, float x, float y, float z)
{
	float fy = silk_skirt_clamp_value((y - SILK_SKIRT_COLLISION_HULL_MIN_Y) /
										  (SILK_SKIRT_COLLISION_HULL_MAX_Y - SILK_SKIRT_COLLISION_HULL_MIN_Y) *
										  (float)SILK_SKIRT_COLLISION_HULL_Y,
									  0.0f,
									  (float)SILK_SKIRT_COLLISION_HULL_Y - .00001f);
	float az = atan2f(x, z - SILK_SKIRT_CENTER_Z) / SILK_SKIRT_TAU;
	float fa = (az - floorf(az)) * (float)SILK_SKIRT_COLLISION_HULL_A;
	unsigned j = (unsigned)floorf(fy);
	unsigned i = (unsigned)floorf(fa);
	unsigned o = j * SILK_SKIRT_COLLISION_HULL_STRIDE + i;
	unsigned k = o + SILK_SKIRT_COLLISION_HULL_STRIDE;
	float u = fa - (float)i, v = fy - (float)j;
	float r00 = fmaxf(sim->hull_radii[o], sim->hull_contact[o]);
	float r10 = fmaxf(sim->hull_radii[o + 1u], sim->hull_contact[o + 1u]);
	float r01 = fmaxf(sim->hull_radii[k], sim->hull_contact[k]);
	float r11 = fmaxf(sim->hull_radii[k + 1u], sim->hull_contact[k + 1u]);
	float lo = r00 + (r10 - r00) * u;
	float hi = r01 + (r11 - r01) * u;
	return lo + (hi - lo) * v;
}

static void silk_skirt_clear_collision_contact(SilkSkirtSim *sim)
{
	memset(sim->hull_contact, 0, (SILK_SKIRT_COLLISION_HULL_Y + 1u) * SILK_SKIRT_COLLISION_HULL_STRIDE * sizeof(float));
}

static void silk_skirt_deposit_collision_contact(SilkSkirtSim *sim, float x, float y, float z)
{
	float radial, az, r;
	int ix, jy, j, i;
	unsigned norm;
	if (y < SILK_SKIRT_COLLISION_HULL_MIN_Y || y > SILK_SKIRT_COLLISION_HULL_MAX_Y)
		return;
	radial = sqrtf(x * x + (z - SILK_SKIRT_CENTER_Z) * (z - SILK_SKIRT_CENTER_Z));
	az = atan2f(x, z - SILK_SKIRT_CENTER_Z) / SILK_SKIRT_TAU;
	ix = (int)floorf((az - floorf(az)) * (float)SILK_SKIRT_COLLISION_HULL_A + .5f);
	jy = (int)floorf((y - SILK_SKIRT_COLLISION_HULL_MIN_Y) /
						 (SILK_SKIRT_COLLISION_HULL_MAX_Y - SILK_SKIRT_COLLISION_HULL_MIN_Y) *
						 (float)SILK_SKIRT_COLLISION_HULL_Y +
					 .5f);
	if (ix == (int)SILK_SKIRT_COLLISION_HULL_A)
		ix = 0;
	if (jy < 0 || jy > (int)SILK_SKIRT_COLLISION_HULL_Y)
		return;
	norm = (unsigned)jy * SILK_SKIRT_COLLISION_HULL_STRIDE + (unsigned)ix;
	if (radial < sim->hull_radii[norm] - .015f)
		return;
	for (j = jy - 2; j <= jy + 2; ++j)
	{
		if (j < 0 || j > (int)SILK_SKIRT_COLLISION_HULL_Y)
			continue;
		for (i = -2; i <= 2; ++i)
		{
			unsigned a = (unsigned)((ix + i + (int)SILK_SKIRT_COLLISION_HULL_A) % (int)SILK_SKIRT_COLLISION_HULL_A);
			unsigned id = (unsigned)j * SILK_SKIRT_COLLISION_HULL_STRIDE + a;
			r = radial + .013f - .010f * fmaxf(0.0f, (float)(abs(i) - 1)) -
				.012f * fmaxf(0.0f, (float)(abs(j - jy) - 1));
			sim->hull_contact[id] = fmaxf(sim->hull_contact[id], r);
			if (a == 0u)
				sim->hull_contact[id + SILK_SKIRT_COLLISION_HULL_A] = sim->hull_contact[id];
		}
	}
}

static void silk_skirt_resolve_collision(SilkSkirtSim *sim, SilkVec3 *p, float pad)
{
	float x = p->x;
	float z = p->z - SILK_SKIRT_CENTER_Z;
	float y = p->y;
	float radial = sqrtf(x * x + z * z);
	float padding = pad + (.006f - pad) * silk_skirt_smoothstep(3.626f, 3.875f, y);
	float support = silk_skirt_sample_collision_hull(sim, x, y, p->z) + padding;
	if (radial < support && radial > 1.0e-6f)
	{
		float scale = support / radial;
		p->x = x * scale;
		p->z = SILK_SKIRT_CENTER_Z + z * scale;
	}
}

static void silk_skirt_add_constraint_link(SilkSkirtSim *sim, uint32_t a, uint32_t b, float stiffness)
{
	SilkSkirtLink *link;
	SilkVec3 d;
	if (sim->link_count >= SILK_SKIRT_SIMULATION_NODE_COUNT * 7u)
		return;
	link = &sim->links[sim->link_count++];
	link->a = (uint16_t)a;
	link->b = (uint16_t)b;
	d = silk_skirt_subtract_vec3(sim->rest[b], sim->rest[a]);
	link->rest_length = silk_skirt_length_vec3(d);
	link->stiffness = stiffness;
}

static void silk_skirt_compute_mesh_normals(SilkMesh *mesh)
{
	uint32_t i;
	for (i = 0u; i < mesh->vertex_count; ++i)
	{
		mesh->vertices[i].normal[0] = 0.0f;
		mesh->vertices[i].normal[1] = 0.0f;
		mesh->vertices[i].normal[2] = 0.0f;
	}
	for (i = 0u; i + 2u < mesh->index_count; i += 3u)
	{
		uint32_t ia = mesh->indices[i], ib = mesh->indices[i + 1u], ic = mesh->indices[i + 2u];
		SilkVec3 a = silk_skirt_read_vertex_position(&mesh->vertices[ia]);
		SilkVec3 b = silk_skirt_read_vertex_position(&mesh->vertices[ib]);
		SilkVec3 c = silk_skirt_read_vertex_position(&mesh->vertices[ic]);
		SilkVec3 n = silk_skirt_cross_vec3(silk_skirt_subtract_vec3(b, a), silk_skirt_subtract_vec3(c, a));
		mesh->vertices[ia].normal[0] += n.x;
		mesh->vertices[ia].normal[1] += n.y;
		mesh->vertices[ia].normal[2] += n.z;
		mesh->vertices[ib].normal[0] += n.x;
		mesh->vertices[ib].normal[1] += n.y;
		mesh->vertices[ib].normal[2] += n.z;
		mesh->vertices[ic].normal[0] += n.x;
		mesh->vertices[ic].normal[1] += n.y;
		mesh->vertices[ic].normal[2] += n.z;
	}
	for (i = 0u; i < mesh->vertex_count; ++i)
	{
		SilkVec3 n = {mesh->vertices[i].normal[0], mesh->vertices[i].normal[1], mesh->vertices[i].normal[2]};
		silk_skirt_normalize_vec3(&n);
		mesh->vertices[i].normal[0] = n.x;
		mesh->vertices[i].normal[1] = n.y;
		mesh->vertices[i].normal[2] = n.z;
	}
	if (mesh->vertex_count % SILK_SKIRT_RENDER_MESH_STRIDE == 0u)
	{
		uint32_t rows = mesh->vertex_count / SILK_SKIRT_RENDER_MESH_STRIDE;
		for (i = 0u; i < rows; ++i)
		{
			SilkVertex *a = &mesh->vertices[i * SILK_SKIRT_RENDER_MESH_STRIDE];
			SilkVertex *b = &mesh->vertices[i * SILK_SKIRT_RENDER_MESH_STRIDE + SILK_SKIRT_RENDER_MESH_U];
			SilkVec3 n0 = {a->normal[0], a->normal[1], a->normal[2]};
			SilkVec3 n1 = {b->normal[0], b->normal[1], b->normal[2]};
			SilkVec3 n = silk_skirt_add_vec3(n0, n1);
			silk_skirt_normalize_vec3(&n);
			a->normal[0] = b->normal[0] = n.x;
			a->normal[1] = b->normal[1] = n.y;
			a->normal[2] = b->normal[2] = n.z;
		}
	}
}

static void silk_skirt_unwrap_angle(double *value, double near_value)
{
	*value += (double)SILK_SKIRT_TAU * floor((near_value - *value) / (double)SILK_SKIRT_TAU + .5);
}

typedef struct SilkSkirtPanelRangeJob
{
	SilkSkirtSim *sim;
	SilkMesh *mesh;
	uint32_t begin;
	uint32_t end;
} SilkSkirtPanelRangeJob;

static void silk_skirt_separate_panel_range(void *opaque)
{
	SilkSkirtPanelRangeJob *job = (SilkSkirtPanelRangeJob *)opaque;
	SilkSkirtSim *sim = job->sim;
	SilkVertex *vertices = job->mesh->vertices;
	const uint32_t hem_segments = SILK_SKIRT_RENDER_MESH_U;
	const uint32_t row_width = SILK_SKIRT_RENDER_MESH_STRIDE;
	uint32_t col;

	for (col = job->begin; col < job->end; ++col)
	{
		uint32_t seam = SILK_SKIRT_RENDER_MESH_V * row_width + col;
		SilkVec3 top = sim->render_rest[seam];
		float seam_y = vertices[seam].position[1];
		float ceiling = seam_y - .003f;
		silk_skirt_write_vertex_position(&vertices[seam], top);
		{
			int64_t k = (int64_t)seam - (int64_t)row_width;
			for (; k >= 0; k -= (int64_t)row_width)
			{
				uint32_t id = (uint32_t)k;
				float y = fminf(vertices[id].position[1], ceiling);
				float w = silk_skirt_smoothstep(2.96f, seam_y, y);
				double angle = sim->hem_angles[col] + (sim->waist_angles[col] - sim->hem_angles[col]) * (double)w;
				float radius = hypotf(vertices[id].position[0], vertices[id].position[2] - SILK_SKIRT_CENTER_Z);
				SilkVec3 p = {sinf((float)angle) * radius, y, SILK_SKIRT_CENTER_Z + cosf((float)angle) * radius};
				silk_skirt_resolve_collision(sim, &p, .016f + sim->render_clearance[id]);
				silk_skirt_write_vertex_position(&vertices[id], p);
				ceiling = y - .003f;
			}
		}
	}
}

static void silk_skirt_separate_panels(SilkSkirtSim *sim, SilkMesh *mesh)
{
	SilkSkirtPanelRangeJob jobs[SILK_SKIRT_PARALLEL_PARTITION_COUNT];
	SilkVertex *vertices = mesh->vertices;
	uint32_t col, pass, i, submitted = 0u;
	const uint32_t hem_segments = SILK_SKIRT_RENDER_MESH_U;
	const uint32_t row_width = SILK_SKIRT_RENDER_MESH_STRIDE;

	for (col = 0u; col <= hem_segments; ++col)
	{
		SilkVec3 p = sim->render_rest[(SILK_SKIRT_RENDER_MESH_V * row_width) + col];
		double angle = atan2((double)p.x, (double)(p.z - SILK_SKIRT_CENTER_Z));
		silk_skirt_unwrap_angle(&angle, (double)col / (double)hem_segments * (double)SILK_SKIRT_TAU);
		sim->waist_angles[col] = angle;
	}
	for (col = 0u; col < hem_segments; ++col)
	{
		SilkVec3 p = silk_skirt_read_vertex_position(&vertices[col]);
		double angle = atan2((double)p.x, (double)(p.z - SILK_SKIRT_CENTER_Z));
		silk_skirt_unwrap_angle(&angle, sim->waist_angles[col]);
		sim->hem_angles[col] = angle;
	}
	for (pass = 0u; pass < 6u; ++pass)
	{
		for (col = 0u; col < hem_segments; ++col)
		{
			uint32_t next = (col + 1u) % hem_segments;
			double turn = next == 0u ? (double)SILK_SKIRT_TAU : 0.0;
			double space = .24 * (sim->waist_angles[col + 1u] - sim->waist_angles[col]);
			double overlap = space - (sim->hem_angles[next] + turn - sim->hem_angles[col]);
			if (overlap > 0.0)
			{
				sim->hem_angles[col] -= overlap * .5;
				sim->hem_angles[next] += overlap * .5;
			}
		}
	}
	{
		double end = sim->hem_angles[0] + (double)SILK_SKIRT_TAU;
		for (col = 1u; col < hem_segments; ++col)
		{
			double lo = sim->hem_angles[col - 1u] + .0007;
			double hi = end - (double)(hem_segments - col) * .0007;
			sim->hem_angles[col] = fmax(lo, fmin(hi, sim->hem_angles[col]));
		}
		sim->hem_angles[hem_segments] = end;
	}

	for (i = 0u; i < SILK_SKIRT_PARALLEL_PARTITION_COUNT; ++i)
	{
		jobs[i].sim = sim;
		jobs[i].mesh = mesh;
		jobs[i].begin = (hem_segments + 1u) * i / SILK_SKIRT_PARALLEL_PARTITION_COUNT;
		jobs[i].end = (hem_segments + 1u) * (i + 1u) / SILK_SKIRT_PARALLEL_PARTITION_COUNT;
		if (silk_jobs_submit(silk_skirt_separate_panel_range, &jobs[i]))
			++submitted;
		else
			silk_skirt_separate_panel_range(&jobs[i]);
	}
	if (submitted != 0u)
		silk_jobs_wait();
}

static int silk_skirt_create_hem_meshstatic int silk_skirt_create_hem_mesh(SilkSkirtSim *sim, SilkMesh *mesh)
{
	uint32_t j, i, cursor = 0u;
	uint32_t initial_count = 10u;
	uint32_t appended_count = SILK_SKIRT_RENDER_MESH_V - 3u + 1u;
	sim->hem_rows = initial_count + appended_count + 1u;
	sim->hem_turn = (float *)calloc((size_t)sim->hem_rows * 3u, sizeof(float));
	mesh->vertex_count = sim->hem_rows * SILK_SKIRT_RENDER_MESH_STRIDE;
	mesh->index_count = (sim->hem_rows - 1u) * SILK_SKIRT_RENDER_MESH_U * 6u;
	mesh->vertices = (SilkVertex *)calloc(mesh->vertex_count, sizeof(SilkVertex));
	mesh->indices = (uint32_t *)malloc((size_t)mesh->index_count * sizeof(uint32_t));
	if (!sim->hem_turn || !mesh->vertices || !mesh->indices)
		return 0;
	memcpy(sim->hem_turn, silk_skirt_initial_hem_profile, sizeof(silk_skirt_initial_hem_profile));
	j = initial_count;
	for (i = 3u; i <= SILK_SKIRT_RENDER_MESH_V; ++i)
	{
		float v = (float)i / (float)SILK_SKIRT_RENDER_MESH_V;
		sim->hem_turn[j * 3u] = v;
		sim->hem_turn[j * 3u + 1u] = .009f - .0065f * silk_skirt_smoothstep(.68f, 1.0f, v);
		++j;
	}
	sim->hem_turn[j * 3u] = 1.0f;
	sim->hem_turn[j * 3u + 1u] = 0.0f;
	sim->hem_turn[j * 3u + 2u] = 0.0f;
	for (j = 0u; j < sim->hem_rows; ++j)
	{
		for (i = 0u; i <= SILK_SKIRT_RENDER_MESH_U; ++i)
		{
			uint32_t id = j * SILK_SKIRT_RENDER_MESH_STRIDE + i;
			mesh->vertices[id].uv[0] = (float)i / (float)SILK_SKIRT_RENDER_MESH_U;
			mesh->vertices[id].uv[1] = sim->hem_turn[j * 3u];
		}
	}
	for (j = 0u; j + 1u < sim->hem_rows; ++j)
	{
		for (i = 0u; i < SILK_SKIRT_RENDER_MESH_U; ++i)
		{
			uint32_t a = j * SILK_SKIRT_RENDER_MESH_STRIDE + i;
			uint32_t b = a + SILK_SKIRT_RENDER_MESH_STRIDE;
			mesh->indices[cursor++] = a;
			mesh->indices[cursor++] = b + 1u;
			mesh->indices[cursor++] = a + 1u;
			mesh->indices[cursor++] = a;
			mesh->indices[cursor++] = b;
			mesh->indices[cursor++] = b + 1u;
		}
	}
	return 1;
}

typedef struct SilkSkirtHemRangeJob
{
	const SilkSkirtSim *sim;
	const SilkMesh *outer;
	SilkMesh *inner;
	uint32_t begin;
	uint32_t end;
} SilkSkirtHemRangeJob;

static void silk_skirt_update_hem_range(void *opaque)
{
	SilkSkirtHemRangeJob *job = (SilkSkirtHemRangeJob *)opaque;
	const SilkSkirtSim *sim = job->sim;
	const SilkVertex *shell = job->outer->vertices;
	uint32_t a;

	for (a = job->begin; a < job->end; ++a)
	{
		uint32_t j = a / SILK_SKIRT_RENDER_MESH_STRIDE;
		uint32_t i = a - j * SILK_SKIRT_RENDER_MESH_STRIDE;
		float v = sim->hem_turn[j * 3u];
		float inset = sim->hem_turn[j * 3u + 1u];
		float drop = sim->hem_turn[j * 3u + 2u];
		float row = v * (float)SILK_SKIRT_RENDER_MESH_V;
		uint32_t lo = (uint32_t)fminf((float)(SILK_SKIRT_RENDER_MESH_V - 1u), floorf(row));
		float f = row - (float)lo;
		uint32_t source_a = lo * SILK_SKIRT_RENDER_MESH_STRIDE + i;
		uint32_t source_b = source_a + SILK_SKIRT_RENDER_MESH_STRIDE;
		SilkVec3 pa = silk_skirt_read_vertex_position(&shell[source_a]);
		SilkVec3 pb = silk_skirt_read_vertex_position(&shell[source_b]);
		SilkVec3 p = silk_skirt_add_vec3(pa, silk_skirt_scale_vec3(silk_skirt_subtract_vec3(pb, pa), f));
		SilkVec3 na = {shell[source_a].normal[0], shell[source_a].normal[1], shell[source_a].normal[2]};
		SilkVec3 nb = {shell[source_b].normal[0], shell[source_b].normal[1], shell[source_b].normal[2]};
		SilkVec3 n = silk_skirt_add_vec3(silk_skirt_scale_vec3(na, 1.0f - f), silk_skirt_scale_vec3(nb, f));
		float rz, radial, turn, len, down;

		silk_skirt_normalize_vec3(&n);
		rz = p.z - SILK_SKIRT_CENTER_Z;
		radial = sqrtf(p.x * p.x + rz * rz);
		if (radial < 1.0e-8f)
			radial = 1.0f;
		turn = .72f * (1.0f - silk_skirt_smoothstep(.08f, .68f, n.x * (p.x / radial) + n.z * (rz / radial)));
		n.x += (p.x / radial - n.x) * turn;
		n.y *= 1.0f - turn;
		n.z += (rz / radial - n.z) * turn;
		len = silk_skirt_length_vec3(n);
		if (len > 1.0e-8f)
			n = silk_skirt_scale_vec3(n, 1.0f / len);
		len = silk_skirt_length_vec3(silk_skirt_subtract_vec3(pb, pa));
		down = len > 1.0e-8f ? drop / len : 0.0f;
		{
			SilkVec3 q = {p.x - inset * n.x - down * (pb.x - pa.x),
						  p.y - inset * n.y - down * (pb.y - pa.y),
						  p.z - inset * n.z - down * (pb.z - pa.z)};
			silk_skirt_write_vertex_position(&job->inner->vertices[a], q);
		}
	}
}

static void silk_skirt_update_hem_mesh(SilkSkirtSim *sim, const SilkMesh *outer, SilkMesh *inner)
{
	SilkSkirtHemRangeJob jobs[SILK_SKIRT_PARALLEL_PARTITION_COUNT];
	uint32_t i, submitted = 0u;

	for (i = 0u; i < SILK_SKIRT_PARALLEL_PARTITION_COUNT; ++i)
	{
		jobs[i].sim = sim;
		jobs[i].outer = outer;
		jobs[i].inner = inner;
		jobs[i].begin = inner->vertex_count * i / SILK_SKIRT_PARALLEL_PARTITION_COUNT;
		jobs[i].end = inner->vertex_count * (i + 1u) / SILK_SKIRT_PARALLEL_PARTITION_COUNT;
		if (silk_jobs_submit(silk_skirt_update_hem_range, &jobs[i]))
			++submitted;
		else
			silk_skirt_update_hem_range(&jobs[i]);
	}
	if (submitted != 0u)
		silk_jobs_wait();
	silk_skirt_compute_mesh_normals(inner);
}

typedef struct SilkSkirtFlushJobtypedef struct SilkSkirtFlushJob
{
	SilkSkirtSim *sim;
	SilkVertex *vertices;
	uint32_t begin;
	uint32_t end;
} SilkSkirtFlushJob;

static int silk_skirt_create_waistband(SilkMesh *mesh)
{
	uint32_t i, j, cursor = 0u;
	mesh->vertex_count = (SILK_SKIRT_WAISTBAND_ROWS + 1u) * SILK_SKIRT_WAISTBAND_STRIDE;
	mesh->index_count = SILK_SKIRT_WAISTBAND_ROWS * SILK_SKIRT_RENDER_MESH_U * 6u;
	mesh->vertices = (SilkVertex *)calloc(mesh->vertex_count, sizeof(SilkVertex));
	mesh->indices = (uint32_t *)malloc((size_t)mesh->index_count * sizeof(uint32_t));
	if (mesh->vertices == NULL || mesh->indices == NULL)
		return 0;
	for (j = 0u; j <= SILK_SKIRT_WAISTBAND_ROWS; ++j)
	{
		for (i = 0u; i <= SILK_SKIRT_RENDER_MESH_U; ++i)
		{
			SilkVertex *v = &mesh->vertices[j * SILK_SKIRT_WAISTBAND_STRIDE + i];
			v->uv[0] = (float)i / (float)SILK_SKIRT_RENDER_MESH_U;
			v->uv[1] = (float)j / (float)SILK_SKIRT_WAISTBAND_ROWS;
		}
	}
	for (j = 0u; j < SILK_SKIRT_WAISTBAND_ROWS; ++j)
	{
		for (i = 0u; i < SILK_SKIRT_RENDER_MESH_U; ++i)
		{
			uint32_t a = j * SILK_SKIRT_WAISTBAND_STRIDE + i;
			uint32_t b = a + SILK_SKIRT_WAISTBAND_STRIDE;
			mesh->indices[cursor++] = a;
			mesh->indices[cursor++] = a + 1u;
			mesh->indices[cursor++] = b + 1u;
			mesh->indices[cursor++] = a;
			mesh->indices[cursor++] = b + 1u;
			mesh->indices[cursor++] = b;
		}
	}
	return 1;
}

static float silk_skirt_calculate_waistband_top(float nx, float nz)
{
	float front = nz / hypotf(.55f * nx, nz);
	return 4.038f + .066f * (1.0f - front * front) + .023f * (1.0f - front);
}

static float silk_skirt_calculate_waist_support(const SilkSkirtSim *sim, float y, float nx, float nz)
{
	float skin = silk_geometry_calculate_waist_radius(y, nx, nz);
	float layers = silk_skirt_sample_collision_hull(sim, nx, y, SILK_SKIRT_CENTER_Z + nz);
	return skin + fmaxf(0.0f, layers - skin) * (1.0f - silk_skirt_smoothstep(4.021f, 4.080f, y));
}

static float silk_skirt_calculate_fitted_waist_radius(const SilkSkirtSim *sim, float y, float nx, float nz)
{
	float radius = silk_skirt_calculate_waist_support(sim, y, nx, nz);
	float chord = .5f * (silk_skirt_calculate_waist_support(sim, y - .021f, nx, nz) +
						 silk_skirt_calculate_waist_support(sim, y + .021f, nx, nz));
	return radius + silk_skirt_clamp_value((chord - radius) * .82f, -.001f, .0028f);
}

typedef struct SilkSkirtWaistbandRangeJob
{
	const SilkSkirtSim *sim;
	const SilkMesh *outer;
	SilkMesh *band;
	uint32_t begin;
	uint32_t end;
} SilkSkirtWaistbandRangeJob;

static void silk_skirt_update_waistband_range(void *opaque)
{
	SilkSkirtWaistbandRangeJob *job = (SilkSkirtWaistbandRangeJob *)opaque;
	const SilkSkirtSim *sim = job->sim;
	uint32_t index;

	for (index = job->begin; index < job->end; ++index)
	{
		uint32_t j = index / SILK_SKIRT_WAISTBAND_STRIDE;
		uint32_t i = index - j * SILK_SKIRT_WAISTBAND_STRIDE;

		if (j == 0u)
		{
			const SilkVertex *source =
				&job->outer->vertices[SILK_SKIRT_RENDER_MESH_V * SILK_SKIRT_RENDER_MESH_STRIDE + i];
			silk_skirt_write_vertex_position(&job->band->vertices[index], silk_skirt_read_vertex_position(source));
		}
		else
		{
			const SilkVertex *source =
				&job->outer->vertices[SILK_SKIRT_RENDER_MESH_V * SILK_SKIRT_RENDER_MESH_STRIDE + i];
			SilkVec3 p = silk_skirt_read_vertex_position(source), q;
			float t = (float)j;
			float v = fminf(1.0f, t / 13.0f);
			float turn = fmaxf(0.0f, t - 13.0f);
			float inside = fmaxf(0.0f, (t - 14.0f) / 2.0f);
			float z = p.z - SILK_SKIRT_CENTER_Z;
			float radius = hypotf(p.x, z);
			float nx, nz, y, cut, below, continued, support, along, ease, thickness, fitted, result;

			if (radius < 1.0e-8f)
				radius = 1.0f;
			nx = p.x / radius;
			nz = z / radius;
			y = p.y + (silk_skirt_calculate_waistband_top(nx, nz) - p.y) * v + .0025f * turn;
			cut = radius - .006f;
			below = silk_skirt_calculate_fitted_waist_radius(sim, p.y - .026f, nx, nz);
			continued = cut + (cut - below) * (y - p.y) / .026f;
			support = silk_skirt_calculate_fitted_waist_radius(sim, y, nx, nz);
			along = fmaxf(silk_skirt_calculate_waist_support(sim, y, nx, nz) - .003f, continued);
			along += (support - along) * silk_skirt_smoothstep(.010f, .051f, y - p.y);
			ease = (.003f + .008f * fmaxf(0.0f, nz) * fmaxf(0.0f, nz) + .004f * nx * nx) *
				silk_skirt_smoothstep(0.0f, 1.0f, v);
			thickness = .006f + .005f * powf(sinf(3.14159265358979323846f * v), 2.0f);
			fitted = along + ease + thickness - .006f * turn;
			result = (float)index;
			q = (SilkVec3){nx * fitted, y - .032f * inside, SILK_SKIRT_CENTER_Z + nz * fitted};
			silk_skirt_write_vertex_position(&job->band->vertices[(uint32_t)result], q);
		}
	}
}

static void silk_skirt_update_waistband(const SilkSkirtSim *sim, const SilkMesh *outer, SilkMesh *band)
{
	SilkSkirtWaistbandRangeJob jobs[SILK_SKIRT_PARALLEL_PARTITION_COUNT];
	uint32_t i, submitted = 0u;

	for (i = 0u; i < SILK_SKIRT_PARALLEL_PARTITION_COUNT; ++i)
	{
		jobs[i].sim = sim;
		jobs[i].outer = outer;
		jobs[i].band = band;
		jobs[i].begin = band->vertex_count * i / SILK_SKIRT_PARALLEL_PARTITION_COUNT;
		jobs[i].end = band->vertex_count * (i + 1u) / SILK_SKIRT_PARALLEL_PARTITION_COUNT;
		if (silk_jobs_submit(silk_skirt_update_waistband_range, &jobs[i]))
			++submitted;
		else
			silk_skirt_update_waistband_range(&jobs[i]);
	}
	if (submitted != 0u)
		silk_jobs_wait();
	silk_skirt_compute_mesh_normals(band);
}

static void silk_skirt_flush_vertex_rangestatic void silk_skirt_flush_vertex_range(void *opaque)
{
	SilkSkirtFlushJob *job = (SilkSkirtFlushJob *)opaque;
	SilkSkirtSim *sim = job->sim;
	uint32_t a;
	for (a = job->begin; a < job->end; ++a)
	{
		uint32_t q;
		SilkVec3 p = sim->render_rest[a];
		for (q = 0u; q < 4u; ++q)
		{
			uint32_t id = sim->render_ids[4u * a + q];
			float w = sim->render_weights[4u * a + q];
			p = silk_skirt_add_vec3(
				p, silk_skirt_scale_vec3(silk_skirt_subtract_vec3(sim->position[id], sim->rest[id]), w));
		}
		silk_skirt_write_vertex_position(&job->vertices[a], p);
	}
}

static void silk_skirt_flush_mesh(SilkSkirtSim *sim, SilkSceneData *scene)
{
	enum
	{
		SILK_SKIRT_FLUSH_PARTITION_COUNT = 4
	};
	SilkSkirtFlushJob jobs[SILK_SKIRT_FLUSH_PARTITION_COUNT];
	SilkVertex *vertices = scene->skirt.vertices;
	uint32_t i, submitted = 0u;
	if (!sim->dirty)
		return;
	for (i = 0u; i < SILK_SKIRT_FLUSH_PARTITION_COUNT; ++i)
	{
		jobs[i].sim = sim;
		jobs[i].vertices = vertices;
		jobs[i].begin = scene->skirt.vertex_count * i / SILK_SKIRT_FLUSH_PARTITION_COUNT;
		jobs[i].end = scene->skirt.vertex_count * (i + 1u) / SILK_SKIRT_FLUSH_PARTITION_COUNT;
		if (silk_jobs_submit(silk_skirt_flush_vertex_range, &jobs[i]))
			++submitted;
		else
			silk_skirt_flush_vertex_range(&jobs[i]);
	}
	if (submitted != 0u)
		silk_jobs_wait();
	SILK_DEBUG_CPU_BEGIN(panel_timer);
	silk_skirt_separate_panels(sim, &scene->skirt);
	SILK_DEBUG_CPU_END(panel_timer, "skirt.panel_separation.cpu");
	SILK_DEBUG_CPU_BEGIN(outer_normal_timer);
	silk_skirt_compute_mesh_normals(&scene->skirt);
	SILK_DEBUG_CPU_END(outer_normal_timer, "skirt.outer_normals.cpu");
	SILK_DEBUG_CPU_BEGIN(hem_timer);
	silk_skirt_update_hem_mesh(sim, &scene->skirt, &scene->hem_facing);
	SILK_DEBUG_CPU_END(hem_timer, "skirt.hem_mesh_update.cpu");
	SILK_DEBUG_CPU_BEGIN(waistband_timer);
	silk_skirt_update_waistband(sim, &scene->skirt, &scene->waistband);
	SILK_DEBUG_CPU_END(waistband_timer, "skirt.waistband_update.cpu");
	sim->dirty = 0;
	sim->gpu_dirty = 1;
}

static int silk_skirt_update_airflow(SilkSkirtSim *sim, float time, float strength)
{
	float phase = fmodf(time, 2.0f);
	int cycle = (int)floorf(time / 2.0f);
	uint32_t i;
	float peak = 0.0f;
	if (phase < 0.0f)
		phase += 2.0f;
	if (strength <= 0.0f || phase > 1.24f)
		return 0;
	if (cycle != sim->last_gust)
	{
		float heading;
		sim->last_gust = cycle;
		heading = .43f + .49f * sinf((float)cycle * 2.39f) + .14f * sinf((float)cycle * .81f);
		sim->wind_x = cosf(heading);
		sim->wind_z = sinf(heading);
		for (i = 0u; i < SILK_SKIRT_SIMULATION_U; ++i)
		{
			float x = sim->rest[i].x;
			float z = sim->rest[i].z - SILK_SKIRT_CENTER_Z;
			float along = sim->wind_x * x + sim->wind_z * z;
			float radius = fmaxf(.00001f, hypotf(x, z));
			sim->flow_delay[i] = .09f * (along + 1.25f);
			sim->exposure[i] = .81f - .19f * along / radius;
		}
	}
	for (i = 0u; i < SILK_SKIRT_SIMULATION_U; ++i)
	{
		float t = phase - sim->flow_delay[i];
		float envelope = silk_skirt_smoothstep(0.0f, .20f, t) * (1.0f - silk_skirt_smoothstep(.51f, .94f, t));
		float variation =
			1.0f + .115f * sinf(4.9f * t + .65f * cosf((float)i / (float)SILK_SKIRT_SIMULATION_U * SILK_SKIRT_TAU)) +
			.055f * sinf(8.3f * t + (float)i / (float)SILK_SKIRT_SIMULATION_U * SILK_SKIRT_TAU * 2.0f);
		float speed = (4.58f + .12f * sinf((float)cycle * 1.37f)) * strength * envelope * variation * sim->exposure[i];
		sim->air_speed[i] = speed;
		peak = fmaxf(peak, speed);
	}
	return peak > .00001f;
}

static void silk_skirt_simulate_fixed_step(SilkSkirtSim *sim,
										   float dt,
										   float wind_time,
										   float wind_strength,
										   int stocking_active,
										   int stocking_held,
										   SilkVec3 stocking_origin,
										   SilkVec3 stocking_target)
{
	int windy = silk_skirt_update_airflow(sim, wind_time, wind_strength);
	int forced = windy || sim->pinch || stocking_active;
	uint32_t a, iteration, q;
	float damping;
	if (sim->pinch || stocking_active)
		sim->awake = 3.10f;
	else if (windy)
		sim->awake = fmaxf(sim->awake, .80f);
	if (sim->awake <= 0.0f)
		return;
	sim->awake -= dt;
	damping = expf(-dt * (sim->pinch ? 4.3f : 3.85f));

	for (a = 0u; a < SILK_SKIRT_SIMULATION_NODE_COUNT; ++a)
	{
		float h, memory, fx = 0.0f, fy = -7.15f, fz = 0.0f;
		float speed;
		SilkVec3 p, previous, velocity, acceleration;
		uint32_t row, col, left, right, up, down;
		if (sim->mobility[a] == 0.0f)
			continue;
		row = a / SILK_SKIRT_SIMULATION_U;
		col = a - row * SILK_SKIRT_SIMULATION_U;
		left = silk_skirt_get_node_index((col + SILK_SKIRT_SIMULATION_U - 1u) % SILK_SKIRT_SIMULATION_U, row);
		right = silk_skirt_get_node_index(col + 1u, row);
		down = silk_skirt_get_node_index(col, row ? row - 1u : row);
		up = silk_skirt_get_node_index(col, row < SILK_SKIRT_SIMULATION_V ? row + 1u : row);
		h = sim->hem[a];
		memory = 3.8f + 12.2f * (1.0f - h) * (1.0f - h);
		speed = windy ? sim->air_speed[col] : 0.0f;
		p = sim->position[a];
		previous = sim->previous[a];
		if (speed > .005f)
		{
			SilkVec3 tx = silk_skirt_subtract_vec3(sim->position[right], sim->position[left]);
			SilkVec3 sy = silk_skirt_subtract_vec3(sim->position[up], sim->position[down]);
			SilkVec3 normal = silk_skirt_cross_vec3(tx, sy);
			SilkVec3 relative;
			float normal_speed, pressure, drag, inverse_density, lift, rx, rz, outward;
			silk_skirt_normalize_vec3(&normal);
			relative.x = sim->wind_x * speed - (p.x - previous.x) / dt;
			relative.y = (.20f + .56f * h) * speed - (p.y - previous.y) / dt;
			relative.z = sim->wind_z * speed - (p.z - previous.z) / dt;
			normal_speed = silk_skirt_dot_vec3(relative, normal);
			pressure = silk_skirt_clamp_value(1.85f * normal_speed * fabsf(normal_speed), -60.0f, 60.0f);
			drag = .49f * speed;
			inverse_density = sim->air_response[a];
			lift = .73f * h * h * speed * speed;
			rx = p.x;
			rz = p.z - SILK_SKIRT_CENTER_Z;
			outward = .50f * lift / fmaxf(.01f, hypotf(rx, rz));
			fx = inverse_density * (pressure * normal.x + drag * relative.x + outward * rx);
			fy += inverse_density * (pressure * normal.y + drag * relative.y + lift);
			fz = inverse_density * (pressure * normal.z + drag * relative.z + outward * rz);
		}
		if (stocking_held)
		{
			float dx = sim->rest[a].x - stocking_origin.x;
			float dz = sim->rest[a].z - stocking_origin.z;
			float reach = silk_skirt_smoothstep(2.08f, fmaxf(2.45f, sim->rest[a].y - .12f), stocking_origin.y);
			float influence = reach * h * expf(-(dx * dx + dz * dz) / .52f);
			fx += 40.0f * influence * stocking_target.x;
			fz += 40.0f * influence * stocking_target.z;
			fy += influence * (24.0f * stocking_target.y + 9.0f * hypotf(stocking_target.x, stocking_target.z));
		}
		velocity = silk_skirt_scale_vec3(silk_skirt_subtract_vec3(p, previous), damping);
		acceleration = silk_skirt_scale_vec3(silk_skirt_subtract_vec3(sim->rest[a], p), memory);
		if (sim->calm_pose != NULL)
		{
			float k = 4.5f + 2.5f * (1.0f - h);
			acceleration = silk_skirt_add_vec3(
				acceleration, silk_skirt_scale_vec3(silk_skirt_subtract_vec3(sim->calm_pose[a], p), k));
		}
		acceleration.x += fx;
		acceleration.y += fy;
		acceleration.z += fz;
		sim->position[a] =
			silk_skirt_add_vec3(p, silk_skirt_add_vec3(velocity, silk_skirt_scale_vec3(acceleration, dt * dt)));
		sim->previous[a] = p;
	}
	for (iteration = 0u; iteration < 3u; ++iteration)
	{
		int reverse = (iteration & 1u) != 0u;
		for (q = 0u; q < sim->link_count; ++q)
		{
			uint32_t e = reverse ? sim->link_count - 1u - q : q;
			const SilkSkirtLink *link = &sim->links[e];
			uint32_t a0 = link->a, b0 = link->b;
			float wa = sim->mobility[a0], wb = sim->mobility[b0], w = wa + wb;
			SilkVec3 delta;
			float len, correction;
			if (w == 0.0f)
				continue;
			delta = silk_skirt_subtract_vec3(sim->position[b0], sim->position[a0]);
			len = silk_skirt_length_vec3(delta);
			if (len < 1.0e-6f)
				continue;
			correction = (len - link->rest_length) / len * link->stiffness / w;
			sim->position[a0] = silk_skirt_add_vec3(sim->position[a0], silk_skirt_scale_vec3(delta, correction * wa));
			sim->position[b0] =
				silk_skirt_subtract_vec3(sim->position[b0], silk_skirt_scale_vec3(delta, correction * wb));
		}
		if (sim->pinch)
		{
			for (q = 0u; q < sim->pin_count; ++q)
			{
				const SilkSkirtPin *pin = &sim->pins[q];
				uint32_t id = pin->index;
				float w = pin->weight * sim->mobility[id];
				SilkVec3 target = silk_skirt_add_vec3(pin->origin, sim->grab_delta);
				sim->position[id] = silk_skirt_add_vec3(
					sim->position[id], silk_skirt_scale_vec3(silk_skirt_subtract_vec3(target, sim->position[id]), w));
			}
		}
		for (a = 0u; a < SILK_SKIRT_SIMULATION_NODE_COUNT; ++a)
			if (sim->mobility[a] != 0.0f)
				silk_skirt_resolve_collision(sim, &sim->position[a], .021f + sim->clearance[a]);
	}
	if (sim->calm_pose != NULL && !forced && sim->awake < .24f)
	{
		float remaining = silk_skirt_smoothstep(0.0f, .24f, sim->awake);
		float previous = silk_skirt_smoothstep(0.0f, .24f, sim->awake + dt);
		float mix = 1.0f - remaining / fmaxf(1.0e-9f, previous);
		for (a = 0u; a < SILK_SKIRT_SIMULATION_NODE_COUNT; ++a)
		{
			sim->position[a] = silk_skirt_add_vec3(
				sim->position[a],
				silk_skirt_scale_vec3(silk_skirt_subtract_vec3(sim->calm_pose[a], sim->position[a]), mix));
			sim->previous[a] = silk_skirt_add_vec3(
				sim->previous[a],
				silk_skirt_scale_vec3(silk_skirt_subtract_vec3(sim->calm_pose[a], sim->previous[a]), mix));
		}
	}
	sim->dirty = 1;
}

static int silk_skirt_allocate_buffers(SilkSkirtSim *sim)
{
	const size_t hull_count = (size_t)(SILK_SKIRT_COLLISION_HULL_Y + 1u) * SILK_SKIRT_COLLISION_HULL_STRIDE;
	const size_t render_count = (size_t)SILK_SKIRT_RENDER_MESH_STRIDE * (SILK_SKIRT_RENDER_MESH_V + 1u);
	sim->rest = (SilkVec3 *)calloc(SILK_SKIRT_SIMULATION_NODE_COUNT, sizeof(SilkVec3));
	sim->position = (SilkVec3 *)calloc(SILK_SKIRT_SIMULATION_NODE_COUNT, sizeof(SilkVec3));
	sim->previous = (SilkVec3 *)calloc(SILK_SKIRT_SIMULATION_NODE_COUNT, sizeof(SilkVec3));
	sim->calm_pose = NULL;
	sim->mobility = (float *)calloc(SILK_SKIRT_SIMULATION_NODE_COUNT, sizeof(float));
	sim->hem = (float *)calloc(SILK_SKIRT_SIMULATION_NODE_COUNT, sizeof(float));
	sim->clearance = (float *)calloc(SILK_SKIRT_SIMULATION_NODE_COUNT, sizeof(float));
	sim->air_response = (float *)calloc(SILK_SKIRT_SIMULATION_NODE_COUNT, sizeof(float));
	sim->air_speed = (float *)calloc(SILK_SKIRT_SIMULATION_U, sizeof(float));
	sim->flow_delay = (float *)calloc(SILK_SKIRT_SIMULATION_U, sizeof(float));
	sim->exposure = (float *)calloc(SILK_SKIRT_SIMULATION_U, sizeof(float));
	sim->links = (SilkSkirtLink *)calloc((size_t)SILK_SKIRT_SIMULATION_NODE_COUNT * 7u, sizeof(SilkSkirtLink));
	sim->render_ids = (uint16_t *)calloc(render_count * 4u, sizeof(uint16_t));
	sim->render_weights = (float *)calloc(render_count * 4u, sizeof(float));
	sim->render_clearance = (float *)calloc(render_count, sizeof(float));
	sim->render_rest = (SilkVec3 *)calloc(render_count, sizeof(SilkVec3));
	sim->hull_radii = (float *)calloc(hull_count, sizeof(float));
	sim->hull_contact = (float *)calloc(hull_count, sizeof(float));
	sim->pins = (SilkSkirtPin *)calloc(SILK_SKIRT_SIMULATION_NODE_COUNT, sizeof(SilkSkirtPin));
	sim->hem_angles = (double *)calloc(SILK_SKIRT_RENDER_MESH_STRIDE, sizeof(double));
	sim->waist_angles = (double *)calloc(SILK_SKIRT_RENDER_MESH_STRIDE, sizeof(double));
	return sim->rest && sim->position && sim->previous && sim->mobility && sim->hem && sim->clearance &&
		   sim->air_response && sim->air_speed && sim->flow_delay && sim->exposure && sim->links && sim->render_ids &&
		   sim->render_weights && sim->render_clearance && sim->render_rest && sim->hull_radii && sim->hull_contact &&
		   sim->pins && sim->hem_angles && sim->waist_angles;
}

static void silk_skirt_create_constraint_links(SilkSkirtSim *sim)
{
	uint32_t j, i;
	for (j = 0u; j <= SILK_SKIRT_SIMULATION_V; ++j)
	{
		for (i = 0u; i < SILK_SKIRT_SIMULATION_U; ++i)
		{
			uint32_t a = silk_skirt_get_node_index(i, j);
			silk_skirt_add_constraint_link(sim, a, silk_skirt_get_node_index(i + 1u, j), .86f);
			silk_skirt_add_constraint_link(sim, a, silk_skirt_get_node_index(i + 2u, j), .21f);
			silk_skirt_add_constraint_link(sim, a, silk_skirt_get_node_index(i + SILK_SKIRT_PHASES, j), .042f);
			if (j < SILK_SKIRT_SIMULATION_V)
			{
				silk_skirt_add_constraint_link(sim, a, silk_skirt_get_node_index(i, j + 1u), .95f);
				silk_skirt_add_constraint_link(sim, a, silk_skirt_get_node_index(i + 1u, j + 1u), .38f);
				silk_skirt_add_constraint_link(
					sim, a, silk_skirt_get_node_index(i + SILK_SKIRT_SIMULATION_U - 1u, j + 1u), .38f);
			}
			if (j + 1u < SILK_SKIRT_SIMULATION_V)
				silk_skirt_add_constraint_link(sim, a, silk_skirt_get_node_index(i, j + 2u), .35f);
		}
	}
}

static void silk_skirt_create_render_map(SilkSkirtSim *sim, const SilkMesh *mesh)
{
	uint32_t id;
	for (id = 0u; id < mesh->vertex_count; ++id)
	{
		const SilkVertex *vertex = &mesh->vertices[id];
		float across = vertex->uv[0] * (float)SILK_SKIRT_SECTORS;
		uint32_t sector = (uint32_t)fminf((float)(SILK_SKIRT_SECTORS - 1u), floorf(across));
		float phase = across - (float)sector;
		uint32_t k = 0u;
		float fx, fy, t;
		uint32_t j, col;
		while (k + 1u < SILK_SKIRT_PHASES && silk_skirt_phases[k + 1u] < phase)
			++k;
		fx = (phase - silk_skirt_phases[k]) /
			 ((k + 1u < SILK_SKIRT_PHASES ? silk_skirt_phases[k + 1u] : 1.0f) - silk_skirt_phases[k]);
		fy = vertex->uv[1] * (float)SILK_SKIRT_SIMULATION_V;
		j = (uint32_t)fminf((float)(SILK_SKIRT_SIMULATION_V - 1u), floorf(fy));
		t = fy - (float)j;
		col = sector * SILK_SKIRT_PHASES + k;
		sim->render_ids[4u * id] = (uint16_t)silk_skirt_get_node_index(col, j);
		sim->render_ids[4u * id + 1u] = (uint16_t)silk_skirt_get_node_index(col + 1u, j);
		sim->render_ids[4u * id + 2u] = (uint16_t)silk_skirt_get_node_index(col, j + 1u);
		sim->render_ids[4u * id + 3u] = (uint16_t)silk_skirt_get_node_index(col + 1u, j + 1u);
		sim->render_weights[4u * id] = (1.0f - fx) * (1.0f - t);
		sim->render_weights[4u * id + 1u] = fx * (1.0f - t);
		sim->render_weights[4u * id + 2u] = (1.0f - fx) * t;
		sim->render_weights[4u * id + 3u] = fx * t;
		sim->render_clearance[id] =
			.016f * silk_skirt_calculate_fold_depth(phase) * silk_skirt_calculate_pleat_factor(vertex->uv[1]);
		sim->render_rest[id] = silk_skirt_read_vertex_position(vertex);
	}
}

int silk_skirt_init(SilkSceneData *scene, const float *hull_radii, const SilkVec3 *rest_positions)
{
	SilkSkirtSim *sim;
	uint32_t j, i, a;
	float total_area = 0.0f;
	if (scene == NULL || hull_radii == NULL || rest_positions == NULL || scene->skirt.vertices == NULL ||
		scene->skirt.vertex_count != SILK_SKIRT_RENDER_MESH_STRIDE * (SILK_SKIRT_RENDER_MESH_V + 1u))
		return 0;
	sim = (SilkSkirtSim *)calloc(1u, sizeof(*sim));
	if (sim == NULL)
		return 0;
	scene->skirt_sim = sim;
	if (!silk_skirt_allocate_buffers(sim))
		return 0;
	{
		size_t hull_count = (size_t)(SILK_SKIRT_COLLISION_HULL_Y + 1u) * SILK_SKIRT_COLLISION_HULL_STRIDE;
		memcpy(sim->hull_radii, hull_radii, hull_count * sizeof(float));
	}
	for (j = 0u; j <= SILK_SKIRT_SIMULATION_V; ++j)
	{
		for (i = 0u; i < SILK_SKIRT_SIMULATION_U; ++i)
		{
			uint32_t id = silk_skirt_get_node_index(i, j);
			float v = (float)j / (float)SILK_SKIRT_SIMULATION_V;
			SilkVec3 p = rest_positions[id];
			sim->rest[id] = p;
			sim->position[id] = p;
			sim->previous[id] = p;
			sim->mobility[id] = silk_skirt_clamp_value((.97f - v) * 7.0f, 0.0f, 1.0f);
			sim->hem[id] = powf(1.0f - v, 1.27f);
			sim->clearance[id] = .016f * silk_skirt_calculate_fold_depth(silk_skirt_phases[i % SILK_SKIRT_PHASES]) *
								 silk_skirt_calculate_pleat_factor(v);
		}
	}
	for (a = 0u; a < SILK_SKIRT_SIMULATION_NODE_COUNT; ++a)
	{
		uint32_t row = a / SILK_SKIRT_SIMULATION_U;
		uint32_t col = a % SILK_SKIRT_SIMULATION_U;
		uint32_t left = silk_skirt_get_node_index((col + SILK_SKIRT_SIMULATION_U - 1u) % SILK_SKIRT_SIMULATION_U, row);
		uint32_t right = silk_skirt_get_node_index(col + 1u, row);
		uint32_t up = silk_skirt_get_node_index(col, row < SILK_SKIRT_SIMULATION_V ? row + 1u : row);
		uint32_t down = silk_skirt_get_node_index(col, row ? row - 1u : row);
		SilkVec3 tx = silk_skirt_subtract_vec3(sim->rest[right], sim->rest[left]);
		SilkVec3 sy = silk_skirt_subtract_vec3(sim->rest[up], sim->rest[down]);
		sim->air_response[a] = 1.0f / (1.22f + .93f * expf(-(float)row / 1.35f));
		total_area += .25f * silk_skirt_length_vec3(silk_skirt_cross_vec3(tx, sy));
	}
	{
		float mean_area = total_area / (float)SILK_SKIRT_SIMULATION_NODE_COUNT;
		for (a = 0u; a < SILK_SKIRT_SIMULATION_NODE_COUNT; ++a)
		{
			uint32_t row = a / SILK_SKIRT_SIMULATION_U, col = a % SILK_SKIRT_SIMULATION_U;
			uint32_t left =
				silk_skirt_get_node_index((col + SILK_SKIRT_SIMULATION_U - 1u) % SILK_SKIRT_SIMULATION_U, row);
			uint32_t right = silk_skirt_get_node_index(col + 1u, row);
			uint32_t up = silk_skirt_get_node_index(col, row < SILK_SKIRT_SIMULATION_V ? row + 1u : row);
			uint32_t down = silk_skirt_get_node_index(col, row ? row - 1u : row);
			SilkVec3 tx = silk_skirt_subtract_vec3(sim->rest[right], sim->rest[left]);
			SilkVec3 sy = silk_skirt_subtract_vec3(sim->rest[up], sim->rest[down]);
			float area = .25f * silk_skirt_length_vec3(silk_skirt_cross_vec3(tx, sy));
			sim->mobility[a] *=
				silk_skirt_clamp_value(mean_area / fmaxf(.00001f, area), .55f, 1.32f) * sim->air_response[a];
		}
	}
	silk_skirt_create_constraint_links(sim);
	silk_skirt_create_render_map(sim, &scene->skirt);
	sim->wind_x = .91f;
	sim->wind_z = .414f;
	sim->last_gust = -1;
	sim->awake = 3.1f;
	if (!silk_skirt_create_hem_mesh(sim, &scene->hem_facing) || !silk_skirt_create_waistband(&scene->waistband))
		return 0;
	for (i = 0u; i < 208u; ++i)
		silk_skirt_simulate_fixed_step(sim,
									   SILK_SKIRT_FIXED_TIME_STEP,
									   0.0f,
									   0.0f,
									   0,
									   0,
									   (SilkVec3){0.0f, 0.0f, 0.0f},
									   (SilkVec3){0.0f, 0.0f, 0.0f});
	sim->calm_pose = (SilkVec3 *)malloc(SILK_SKIRT_SIMULATION_NODE_COUNT * sizeof(SilkVec3));
	if (sim->calm_pose == NULL)
		return 0;
	memcpy(sim->calm_pose, sim->position, SILK_SKIRT_SIMULATION_NODE_COUNT * sizeof(SilkVec3));
	sim->awake = 0.0f;
	sim->dirty = 1;
	silk_skirt_flush_mesh(sim, scene);
	sim->gpu_dirty = 0;
	sim->initialized = 1;
	return 1;
}

void silk_skirt_destroy(SilkSceneData *scene)
{
	SilkSkirtSim *sim;
	if (scene == NULL)
		return;
	sim = scene->skirt_sim;
	if (sim != NULL)
	{
		free(sim->rest);
		free(sim->position);
		free(sim->previous);
		free(sim->calm_pose);
		free(sim->mobility);
		free(sim->hem);
		free(sim->clearance);
		free(sim->air_response);
		free(sim->air_speed);
		free(sim->flow_delay);
		free(sim->exposure);
		free(sim->links);
		free(sim->render_ids);
		free(sim->render_weights);
		free(sim->render_clearance);
		free(sim->render_rest);
		free(sim->hull_radii);
		free(sim->hull_contact);
		free(sim->pins);
		free(sim->hem_angles);
		free(sim->waist_angles);
		free(sim->hem_turn);
		free(sim);
	}
	scene->skirt_sim = NULL;
	free(scene->hem_facing.vertices);
	free(scene->hem_facing.indices);
	memset(&scene->hem_facing, 0, sizeof(scene->hem_facing));
	free(scene->waistband.vertices);
	free(scene->waistband.indices);
	memset(&scene->waistband, 0, sizeof(scene->waistband));
}

int silk_skirt_begin_drag(SilkSceneData *scene, const uint32_t triangle[3], const float barycentric[3])
{
	SilkSkirtSim *sim;
	float attachment[SILK_SKIRT_SIMULATION_NODE_COUNT];
	SilkVec3 anchor = {0.0f, 0.0f, 0.0f};
	float total = 0.0f, best = 1.0e30f;
	uint32_t nearest = 0u, a, k, q;
	if (scene == NULL || scene->skirt_sim == NULL || triangle == NULL || barycentric == NULL)
		return 0;
	sim = scene->skirt_sim;
	if (!sim->initialized)
		return 0;
	memset(attachment, 0, sizeof(attachment));
	for (k = 0u; k < 3u; ++k)
	{
		uint32_t vertex = triangle[k];
		if (vertex >= scene->skirt.vertex_count)
			return 0;
		for (q = 0u; q < 4u; ++q)
		{
			uint32_t id = sim->render_ids[4u * vertex + q];
			attachment[id] += barycentric[k] * sim->render_weights[4u * vertex + q];
		}
	}
	for (a = 0u; a < SILK_SKIRT_SIMULATION_NODE_COUNT; ++a)
	{
		if (attachment[a] > 0.0f)
		{
			anchor = silk_skirt_add_vec3(anchor, silk_skirt_scale_vec3(sim->position[a], attachment[a]));
			total += attachment[a];
		}
	}
	if (total > 1.0e-8f)
		anchor = silk_skirt_scale_vec3(anchor, 1.0f / total);
	for (a = 0u; a < SILK_SKIRT_SIMULATION_NODE_COUNT; ++a)
	{
		float d2 = silk_skirt_dot_vec3(silk_skirt_subtract_vec3(sim->position[a], anchor),
									   silk_skirt_subtract_vec3(sim->position[a], anchor));
		if (d2 < best)
		{
			best = d2;
			nearest = a;
		}
		if (d2 < .11f * .11f && sim->mobility[a] > 0.0f)
		{
			SilkSkirtPin *pin = &sim->pins[sim->pin_count++];
			pin->index = (uint16_t)a;
			pin->origin = sim->position[a];
			pin->weight = .62f * expf(-d2 / .0048f);
		}
	}
	if (sim->pin_count == 0u)
	{
		SilkSkirtPin *pin = &sim->pins[sim->pin_count++];
		pin->index = (uint16_t)nearest;
		pin->origin = sim->position[nearest];
		pin->weight = .7f;
	}
	sim->pinch = 1;
	sim->grab_delta = (SilkVec3){0.0f, 0.0f, 0.0f};
	sim->awake = 2.5f;
	sim->dirty = 1;
	return 1;
}

void silk_skirt_move_drag(SilkSceneData *scene, SilkVec3 delta)
{
	SilkSkirtSim *sim = scene ? scene->skirt_sim : NULL;
	if (sim == NULL || !sim->pinch)
		return;
	sim->grab_delta = delta;
	sim->awake = 3.10f;
	sim->dirty = 1;
}

void silk_skirt_release_drag(SilkSceneData *scene)
{
	SilkSkirtSim *sim = scene ? scene->skirt_sim : NULL;
	if (sim == NULL || !sim->pinch)
		return;
	sim->pinch = 0;
	sim->pin_count = 0u;
	sim->awake = 3.10f;
}

void silk_skirt_update(SilkSceneData *scene,
					   float dt,
					   float wind_time,
					   float wind_strength,
					   int stocking_active,
					   int stocking_held,
					   SilkVec3 stocking_origin,
					   SilkVec3 stocking_target)
{
	SilkSkirtSim *sim = scene ? scene->skirt_sim : NULL;
	if (sim == NULL || !sim->initialized)
		return;
	dt = silk_skirt_clamp_value(dt, 0.0f, .055f);
	sim->accumulator += dt;
	while (sim->accumulator >= SILK_SKIRT_FIXED_TIME_STEP)
	{
		SILK_DEBUG_CPU_BEGIN(fixed_step_timer);
		float t;
		silk_skirt_clear_collision_contact(sim);
		if (stocking_active)
		{
			for (t = 0.0f; t <= 1.0f; t += .25f)
			{
				SilkVec3 p = silk_skirt_add_vec3(stocking_origin, silk_skirt_scale_vec3(stocking_target, t));
				if (p.y > 2.54f)
					silk_skirt_deposit_collision_contact(sim, p.x, p.y, p.z);
			}
		}
		silk_skirt_simulate_fixed_step(sim,
									   SILK_SKIRT_FIXED_TIME_STEP,
									   fmaxf(0.0f, wind_time - sim->accumulator + SILK_SKIRT_FIXED_TIME_STEP),
									   wind_strength,
									   stocking_active,
									   stocking_held,
									   stocking_origin,
									   stocking_target);
		sim->accumulator -= SILK_SKIRT_FIXED_TIME_STEP;
		SILK_DEBUG_CPU_END(fixed_step_timer, "skirt.fixed_step.cpu");
	}
	SILK_DEBUG_CPU_BEGIN(mesh_flush_timer);
	silk_skirt_flush_mesh(sim, scene);
	SILK_DEBUG_CPU_END(mesh_flush_timer, "skirt.mesh_flush.cpu");
}

int silk_skirt_take_dirty(SilkSceneData *scene)
{
	SilkSkirtSim *sim = scene ? scene->skirt_sim : NULL;
	int dirty;
	if (sim == NULL)
		return 0;
	dirty = sim->gpu_dirty;
	sim->gpu_dirty = 0;
	return dirty;
}
