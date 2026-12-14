#include "skirt.h"
#include "geometry.h"
#include "jobs.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SKIRT_SECTORS 18u
#define SKIRT_PHASES 9u
#define SKIRT_SIM_U (SKIRT_SECTORS * SKIRT_PHASES)
#define SKIRT_SIM_V 18u
#define SKIRT_SIM_COUNT (SKIRT_SIM_U * (SKIRT_SIM_V + 1u))
#define SKIRT_RENDER_U 576u
#define SKIRT_RENDER_V 36u
#define SKIRT_RENDER_STRIDE (SKIRT_RENDER_U + 1u)
#define SKIRT_HULL_Y 144u
#define SKIRT_HULL_A 128u
#define SKIRT_HULL_STRIDE (SKIRT_HULL_A + 1u)
#define SKIRT_HULL_MIN_Y 2.39f
#define SKIRT_HULL_MAX_Y 4.39f
#define SKIRT_CENTER_Z (-.048f)
#define SKIRT_TAU 6.28318530717958647692f
#define SKIRT_FIXED_DT (1.0f / 90.0f)

#define SKIRT_WAIST_ROWS 16u
#define SKIRT_WAIST_STRIDE SKIRT_RENDER_STRIDE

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

static const float skirt_phases[SKIRT_PHASES] = {0.0f, .065f, .14f, .24f, .30f, .40f, .50f, .67f, .86f};

static const float skirt_folds[10][3] = {{0.0f, 0.0f, .035f},
										 {.065f, .061f, .027f},
										 {.14f, .108f, .002f},
										 {.24f, .151f, -.095f},
										 {.30f, .196f, -.109f},
										 {.40f, .29f, -.045f},
										 {.50f, .40f, -.012f},
										 {.67f, .56f, .008f},
										 {.86f, .82f, .021f},
										 {1.0f, 1.0f, .035f}};

static const float hem_initial[10][3] = {{0.0f, 0.0f, 0.0f},
										 {0.0f, .003f, .0055f},
										 {0.0f, .009f, .0095f},
										 {0.0f, .016f, .0105f},
										 {0.0f, .023f, .0078f},
										 {0.0f, .026f, .002f},
										 {.009f, .025f, 0.0f},
										 {.034f, .023f, 0.0f},
										 {.057f, .021f, 0.0f},
										 {.069f, .012f, 0.0f}};

static float skirt_clamp(float x, float a, float b)
{
	return x < a ? a : (x > b ? b : x);
}

static float skirt_smooth(float a, float b, float x)
{
	float t = skirt_clamp((x - a) / (b - a), 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

static SilkVec3 skirt_add(SilkVec3 a, SilkVec3 b)
{
	SilkVec3 r = {a.x + b.x, a.y + b.y, a.z + b.z};
	return r;
}

static SilkVec3 skirt_sub(SilkVec3 a, SilkVec3 b)
{
	SilkVec3 r = {a.x - b.x, a.y - b.y, a.z - b.z};
	return r;
}

static SilkVec3 skirt_scale(SilkVec3 a, float s)
{
	SilkVec3 r = {a.x * s, a.y * s, a.z * s};
	return r;
}

static float skirt_dot(SilkVec3 a, SilkVec3 b)
{
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

static float skirt_length(SilkVec3 a)
{
	return sqrtf(skirt_dot(a, a));
}

static SilkVec3 skirt_cross(SilkVec3 a, SilkVec3 b)
{
	SilkVec3 r = {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
	return r;
}

static void skirt_normalize(SilkVec3 *v)
{
	float length = skirt_length(*v);
	if (length > 1.0e-12f)
		*v = skirt_scale(*v, 1.0f / length);
	else
	{
		v->x = 0.0f;
		v->y = 0.0f;
		v->z = 1.0f;
	}
}

static float skirt_fold_slope(unsigned i, unsigned column)
{
	const unsigned count = 10u;
	float h0, h1, left, right, a, b, w0, w1;
	if (i == 0u)
		return (skirt_folds[1][column] - skirt_folds[0][column]) / (skirt_folds[1][0] - skirt_folds[0][0]);
	if (i + 1u == count)
		return (skirt_folds[i][column] - skirt_folds[i - 1u][column]) / (skirt_folds[i][0] - skirt_folds[i - 1u][0]);
	h0 = skirt_folds[i][0] - skirt_folds[i - 1u][0];
	h1 = skirt_folds[i + 1u][0] - skirt_folds[i][0];
	left = skirt_folds[i][column] - skirt_folds[i - 1u][column];
	right = skirt_folds[i + 1u][column] - skirt_folds[i][column];
	a = left / h0;
	b = right / h1;
	if (a * b <= 0.0f)
		return 0.0f;
	w0 = 2.0f * h1 + h0;
	w1 = h1 + 2.0f * h0;
	return (w0 + w1) / (w0 / a + w1 / b);
}

static float skirt_fold_sample(float x, unsigned column)
{
	unsigned i = 0u;
	float h, t, q, m0, m1;
	if (x <= skirt_folds[0][0])
		return skirt_folds[0][column];
	if (x >= 1.0f)
		return skirt_folds[9][column];
	while (i < 8u && x > skirt_folds[i + 1u][0])
		++i;
	h = skirt_folds[i + 1u][0] - skirt_folds[i][0];
	t = skirt_clamp((x - skirt_folds[i][0]) / h, 0.0f, 1.0f);
	q = t * t;
	m0 = skirt_fold_slope(i, column);
	m1 = skirt_fold_slope(i + 1u, column);
	return (2.0f * q * t - 3.0f * q + 1.0f) * skirt_folds[i][column] + (q * t - 2.0f * q + t) * h * m0 +
		   (-2.0f * q * t + 3.0f * q) * skirt_folds[i + 1u][column] + (q * t - q) * h * m1;
}

static float skirt_fold_depth(float phase)
{
	return (skirt_fold_sample(phase, 2u) + .109f) / .144f;
}

static float skirt_pleating(float v)
{
	return (.99f - .42f * skirt_smooth(.36f, 1.0f, v)) * (1.0f - skirt_smooth(.82f, 1.0f, v));
}

static uint32_t skirt_node(uint32_t column, uint32_t row)
{
	return row * SKIRT_SIM_U + column % SKIRT_SIM_U;
}

static SilkVec3 skirt_read_vertex(const SilkVertex *v)
{
	SilkVec3 p = {v->position[0], v->position[1], v->position[2]};
	return p;
}

static void skirt_write_vertex(SilkVertex *v, SilkVec3 p)
{
	v->position[0] = p.x;
	v->position[1] = p.y;
	v->position[2] = p.z;
}

static float skirt_hull_sample(const SilkSkirtSim *sim, float x, float y, float z)
{
	float fy = skirt_clamp((y - SKIRT_HULL_MIN_Y) / (SKIRT_HULL_MAX_Y - SKIRT_HULL_MIN_Y) * (float)SKIRT_HULL_Y,
						   0.0f,
						   (float)SKIRT_HULL_Y - .00001f);
	float az = atan2f(x, z - SKIRT_CENTER_Z) / SKIRT_TAU;
	float fa = (az - floorf(az)) * (float)SKIRT_HULL_A;
	unsigned j = (unsigned)floorf(fy);
	unsigned i = (unsigned)floorf(fa);
	unsigned o = j * SKIRT_HULL_STRIDE + i;
	unsigned k = o + SKIRT_HULL_STRIDE;
	float u = fa - (float)i, v = fy - (float)j;
	float r00 = fmaxf(sim->hull_radii[o], sim->hull_contact[o]);
	float r10 = fmaxf(sim->hull_radii[o + 1u], sim->hull_contact[o + 1u]);
	float r01 = fmaxf(sim->hull_radii[k], sim->hull_contact[k]);
	float r11 = fmaxf(sim->hull_radii[k + 1u], sim->hull_contact[k + 1u]);
	float lo = r00 + (r10 - r00) * u;
	float hi = r01 + (r11 - r01) * u;
	return lo + (hi - lo) * v;
}

static void skirt_clear_contact(SilkSkirtSim *sim)
{
	memset(sim->hull_contact, 0, (SKIRT_HULL_Y + 1u) * SKIRT_HULL_STRIDE * sizeof(float));
}

static void skirt_deposit(SilkSkirtSim *sim, float x, float y, float z)
{
	float radial, az, r;
	int ix, jy, j, i;
	unsigned norm;
	if (y < SKIRT_HULL_MIN_Y || y > SKIRT_HULL_MAX_Y)
		return;
	radial = sqrtf(x * x + (z - SKIRT_CENTER_Z) * (z - SKIRT_CENTER_Z));
	az = atan2f(x, z - SKIRT_CENTER_Z) / SKIRT_TAU;
	ix = (int)floorf((az - floorf(az)) * (float)SKIRT_HULL_A + .5f);
	jy = (int)floorf((y - SKIRT_HULL_MIN_Y) / (SKIRT_HULL_MAX_Y - SKIRT_HULL_MIN_Y) * (float)SKIRT_HULL_Y + .5f);
	if (ix == (int)SKIRT_HULL_A)
		ix = 0;
	if (jy < 0 || jy > (int)SKIRT_HULL_Y)
		return;
	norm = (unsigned)jy * SKIRT_HULL_STRIDE + (unsigned)ix;
	if (radial < sim->hull_radii[norm] - .015f)
		return;
	for (j = jy - 2; j <= jy + 2; ++j)
	{
		if (j < 0 || j > (int)SKIRT_HULL_Y)
			continue;
		for (i = -2; i <= 2; ++i)
		{
			unsigned a = (unsigned)((ix + i + (int)SKIRT_HULL_A) % (int)SKIRT_HULL_A);
			unsigned id = (unsigned)j * SKIRT_HULL_STRIDE + a;
			r = radial + .013f - .010f * fmaxf(0.0f, (float)(abs(i) - 1)) -
				.012f * fmaxf(0.0f, (float)(abs(j - jy) - 1));
			sim->hull_contact[id] = fmaxf(sim->hull_contact[id], r);
			if (a == 0u)
				sim->hull_contact[id + SKIRT_HULL_A] = sim->hull_contact[id];
		}
	}
}

static void skirt_collide(SilkSkirtSim *sim, SilkVec3 *p, float pad)
{
	float x = p->x;
	float z = p->z - SKIRT_CENTER_Z;
	float y = p->y;
	float radial = sqrtf(x * x + z * z);
	float padding = pad + (.006f - pad) * skirt_smooth(3.626f, 3.875f, y);
	float support = skirt_hull_sample(sim, x, y, p->z) + padding;
	if (radial < support && radial > 1.0e-6f)
	{
		float scale = support / radial;
		p->x = x * scale;
		p->z = SKIRT_CENTER_Z + z * scale;
	}
}

static void skirt_add_link(SilkSkirtSim *sim, uint32_t a, uint32_t b, float stiffness)
{
	SilkSkirtLink *link;
	SilkVec3 d;
	if (sim->link_count >= SKIRT_SIM_COUNT * 7u)
		return;
	link = &sim->links[sim->link_count++];
	link->a = (uint16_t)a;
	link->b = (uint16_t)b;
	d = skirt_sub(sim->rest[b], sim->rest[a]);
	link->rest_length = skirt_length(d);
	link->stiffness = stiffness;
}

static void skirt_compute_normals(SilkMesh *mesh)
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
		SilkVec3 a = skirt_read_vertex(&mesh->vertices[ia]);
		SilkVec3 b = skirt_read_vertex(&mesh->vertices[ib]);
		SilkVec3 c = skirt_read_vertex(&mesh->vertices[ic]);
		SilkVec3 n = skirt_cross(skirt_sub(b, a), skirt_sub(c, a));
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
		skirt_normalize(&n);
		mesh->vertices[i].normal[0] = n.x;
		mesh->vertices[i].normal[1] = n.y;
		mesh->vertices[i].normal[2] = n.z;
	}
	if (mesh->vertex_count % SKIRT_RENDER_STRIDE == 0u)
	{
		uint32_t rows = mesh->vertex_count / SKIRT_RENDER_STRIDE;
		for (i = 0u; i < rows; ++i)
		{
			SilkVertex *a = &mesh->vertices[i * SKIRT_RENDER_STRIDE];
			SilkVertex *b = &mesh->vertices[i * SKIRT_RENDER_STRIDE + SKIRT_RENDER_U];
			SilkVec3 n0 = {a->normal[0], a->normal[1], a->normal[2]};
			SilkVec3 n1 = {b->normal[0], b->normal[1], b->normal[2]};
			SilkVec3 n = skirt_add(n0, n1);
			skirt_normalize(&n);
			a->normal[0] = b->normal[0] = n.x;
			a->normal[1] = b->normal[1] = n.y;
			a->normal[2] = b->normal[2] = n.z;
		}
	}
}

static void skirt_unwrap(double *value, double near_value)
{
	*value += (double)SKIRT_TAU * floor((near_value - *value) / (double)SKIRT_TAU + .5);
}

static void skirt_separate_panels(SilkSkirtSim *sim, SilkMesh *mesh)
{
	uint32_t col, pass;
	const uint32_t hem_segments = SKIRT_RENDER_U;
	const uint32_t row_width = SKIRT_RENDER_STRIDE;
	SilkVertex *v = mesh->vertices;
	for (col = 0u; col <= hem_segments; ++col)
	{
		SilkVec3 p = sim->render_rest[(SKIRT_RENDER_V * row_width) + col];
		double angle = atan2((double)p.x, (double)(p.z - SKIRT_CENTER_Z));
		skirt_unwrap(&angle, (double)col / (double)hem_segments * (double)SKIRT_TAU);
		sim->waist_angles[col] = angle;
	}
	for (col = 0u; col < hem_segments; ++col)
	{
		SilkVec3 p = skirt_read_vertex(&v[col]);
		double angle = atan2((double)p.x, (double)(p.z - SKIRT_CENTER_Z));
		skirt_unwrap(&angle, sim->waist_angles[col]);
		sim->hem_angles[col] = angle;
	}
	for (pass = 0u; pass < 6u; ++pass)
	{
		for (col = 0u; col < hem_segments; ++col)
		{
			uint32_t next = (col + 1u) % hem_segments;
			double turn = next == 0u ? (double)SKIRT_TAU : 0.0;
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
		double end = sim->hem_angles[0] + (double)SKIRT_TAU;
		for (col = 1u; col < hem_segments; ++col)
		{
			double lo = sim->hem_angles[col - 1u] + .0007;
			double hi = end - (double)(hem_segments - col) * .0007;
			sim->hem_angles[col] = fmax(lo, fmin(hi, sim->hem_angles[col]));
		}
		sim->hem_angles[hem_segments] = end;
	}
	for (col = 0u; col <= hem_segments; ++col)
	{
		uint32_t seam = SKIRT_RENDER_V * row_width + col;
		SilkVec3 top = sim->render_rest[seam];
		float seam_y = v[seam].position[1];
		float ceiling = seam_y - .003f;
		skirt_write_vertex(&v[seam], top);
		{
			int64_t k = (int64_t)seam - (int64_t)row_width;
			for (; k >= 0; k -= (int64_t)row_width)
			{
				uint32_t id = (uint32_t)k;
				float y = fminf(v[id].position[1], ceiling);
				float w = skirt_smooth(2.96f, seam_y, y);
				double angle = sim->hem_angles[col] + (sim->waist_angles[col] - sim->hem_angles[col]) * (double)w;
				float radius = hypotf(v[id].position[0], v[id].position[2] - SKIRT_CENTER_Z);
				SilkVec3 p = {sinf((float)angle) * radius, y, SKIRT_CENTER_Z + cosf((float)angle) * radius};
				skirt_collide(sim, &p, .016f + sim->render_clearance[id]);
				skirt_write_vertex(&v[id], p);
				ceiling = y - .003f;
			}
		}
	}
}

static int skirt_create_hem_mesh(SilkSkirtSim *sim, SilkMesh *mesh)
{
	uint32_t j, i, cursor = 0u;
	uint32_t initial_count = 10u;
	uint32_t appended_count = SKIRT_RENDER_V - 3u + 1u;
	sim->hem_rows = initial_count + appended_count + 1u;
	sim->hem_turn = (float *)calloc((size_t)sim->hem_rows * 3u, sizeof(float));
	mesh->vertex_count = sim->hem_rows * SKIRT_RENDER_STRIDE;
	mesh->index_count = (sim->hem_rows - 1u) * SKIRT_RENDER_U * 6u;
	mesh->vertices = (SilkVertex *)calloc(mesh->vertex_count, sizeof(SilkVertex));
	mesh->indices = (uint32_t *)malloc((size_t)mesh->index_count * sizeof(uint32_t));
	if (!sim->hem_turn || !mesh->vertices || !mesh->indices)
		return 0;
	memcpy(sim->hem_turn, hem_initial, sizeof(hem_initial));
	j = initial_count;
	for (i = 3u; i <= SKIRT_RENDER_V; ++i)
	{
		float v = (float)i / (float)SKIRT_RENDER_V;
		sim->hem_turn[j * 3u] = v;
		sim->hem_turn[j * 3u + 1u] = .009f - .0065f * skirt_smooth(.68f, 1.0f, v);
		++j;
	}
	sim->hem_turn[j * 3u] = 1.0f;
	sim->hem_turn[j * 3u + 1u] = 0.0f;
	sim->hem_turn[j * 3u + 2u] = 0.0f;
	for (j = 0u; j < sim->hem_rows; ++j)
	{
		for (i = 0u; i <= SKIRT_RENDER_U; ++i)
		{
			uint32_t id = j * SKIRT_RENDER_STRIDE + i;
			mesh->vertices[id].uv[0] = (float)i / (float)SKIRT_RENDER_U;
			mesh->vertices[id].uv[1] = sim->hem_turn[j * 3u];
		}
	}
	for (j = 0u; j + 1u < sim->hem_rows; ++j)
	{
		for (i = 0u; i < SKIRT_RENDER_U; ++i)
		{
			uint32_t a = j * SKIRT_RENDER_STRIDE + i;
			uint32_t b = a + SKIRT_RENDER_STRIDE;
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

static void skirt_update_hem_mesh(SilkSkirtSim *sim, const SilkMesh *outer, SilkMesh *inner)
{
	uint32_t j, i;
	const SilkVertex *shell = outer->vertices;
	for (j = 0u; j < sim->hem_rows; ++j)
	{
		float v = sim->hem_turn[j * 3u];
		float inset = sim->hem_turn[j * 3u + 1u];
		float drop = sim->hem_turn[j * 3u + 2u];
		float row = v * (float)SKIRT_RENDER_V;
		uint32_t lo = (uint32_t)fminf((float)(SKIRT_RENDER_V - 1u), floorf(row));
		float f = row - (float)lo;
		for (i = 0u; i <= SKIRT_RENDER_U; ++i)
		{
			uint32_t a = lo * SKIRT_RENDER_STRIDE + i;
			uint32_t b = a + SKIRT_RENDER_STRIDE;
			SilkVec3 pa = skirt_read_vertex(&shell[a]);
			SilkVec3 pb = skirt_read_vertex(&shell[b]);
			SilkVec3 p = skirt_add(pa, skirt_scale(skirt_sub(pb, pa), f));
			SilkVec3 na = {shell[a].normal[0], shell[a].normal[1], shell[a].normal[2]};
			SilkVec3 nb = {shell[b].normal[0], shell[b].normal[1], shell[b].normal[2]};
			SilkVec3 n = skirt_add(skirt_scale(na, 1.0f - f), skirt_scale(nb, f));
			float rz, radial, turn, len, down;
			skirt_normalize(&n);
			rz = p.z - SKIRT_CENTER_Z;
			radial = sqrtf(p.x * p.x + rz * rz);
			if (radial < 1.0e-8f)
				radial = 1.0f;
			turn = .72f * (1.0f - skirt_smooth(.08f, .68f, n.x * (p.x / radial) + n.z * (rz / radial)));
			n.x += (p.x / radial - n.x) * turn;
			n.y *= 1.0f - turn;
			n.z += (rz / radial - n.z) * turn;
			len = skirt_length(n);
			if (len > 1.0e-8f)
				n = skirt_scale(n, 1.0f / len);
			len = skirt_length(skirt_sub(pb, pa));
			down = len > 1.0e-8f ? drop / len : 0.0f;
			{
				SilkVec3 q = {p.x - inset * n.x - down * (pb.x - pa.x),
							  p.y - inset * n.y - down * (pb.y - pa.y),
							  p.z - inset * n.z - down * (pb.z - pa.z)};
				skirt_write_vertex(&inner->vertices[j * SKIRT_RENDER_STRIDE + i], q);
			}
		}
	}
	skirt_compute_normals(inner);
}

typedef struct SilkSkirtFlushJob
{
	SilkSkirtSim *sim;
	SilkVertex *vertices;
	uint32_t begin;
	uint32_t end;
} SilkSkirtFlushJob;

static int skirt_create_waistband(SilkMesh *mesh)
{
	uint32_t i, j, cursor = 0u;
	mesh->vertex_count = (SKIRT_WAIST_ROWS + 1u) * SKIRT_WAIST_STRIDE;
	mesh->index_count = SKIRT_WAIST_ROWS * SKIRT_RENDER_U * 6u;
	mesh->vertices = (SilkVertex *)calloc(mesh->vertex_count, sizeof(SilkVertex));
	mesh->indices = (uint32_t *)malloc((size_t)mesh->index_count * sizeof(uint32_t));
	if (mesh->vertices == NULL || mesh->indices == NULL)
		return 0;
	for (j = 0u; j <= SKIRT_WAIST_ROWS; ++j)
	{
		for (i = 0u; i <= SKIRT_RENDER_U; ++i)
		{
			SilkVertex *v = &mesh->vertices[j * SKIRT_WAIST_STRIDE + i];
			v->uv[0] = (float)i / (float)SKIRT_RENDER_U;
			v->uv[1] = (float)j / (float)SKIRT_WAIST_ROWS;
		}
	}
	for (j = 0u; j < SKIRT_WAIST_ROWS; ++j)
	{
		for (i = 0u; i < SKIRT_RENDER_U; ++i)
		{
			uint32_t a = j * SKIRT_WAIST_STRIDE + i;
			uint32_t b = a + SKIRT_WAIST_STRIDE;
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

static float skirt_waistband_top(float nx, float nz)
{
	float front = nz / hypotf(.55f * nx, nz);
	return 4.038f + .066f * (1.0f - front * front) + .023f * (1.0f - front);
}

static float skirt_waist_support(const SilkSkirtSim *sim, float y, float nx, float nz)
{
	float skin = silk_waist_radius(y, nx, nz);
	float layers = skirt_hull_sample(sim, nx, y, SKIRT_CENTER_Z + nz);
	return skin + fmaxf(0.0f, layers - skin) * (1.0f - skirt_smooth(4.021f, 4.080f, y));
}

static float skirt_fitted_waist_radius(const SilkSkirtSim *sim, float y, float nx, float nz)
{
	float radius = skirt_waist_support(sim, y, nx, nz);
	float chord = .5f * (skirt_waist_support(sim, y - .021f, nx, nz) + skirt_waist_support(sim, y + .021f, nx, nz));
	return radius + skirt_clamp((chord - radius) * .82f, -.001f, .0028f);
}

static void skirt_update_waistband(const SilkSkirtSim *sim, const SilkMesh *outer, SilkMesh *band)
{
	uint32_t i, j;
	for (i = 0u; i <= SKIRT_RENDER_U; ++i)
	{
		const SilkVertex *source = &outer->vertices[SKIRT_RENDER_V * SKIRT_RENDER_STRIDE + i];
		SilkVec3 p = skirt_read_vertex(source);
		skirt_write_vertex(&band->vertices[i], p);
	}
	for (j = 1u; j <= SKIRT_WAIST_ROWS; ++j)
	{
		float t = (float)j;
		float v = fminf(1.0f, t / 13.0f);
		float turn = fmaxf(0.0f, t - 13.0f);
		float inside = fmaxf(0.0f, (t - 14.0f) / 2.0f);
		for (i = 0u; i <= SKIRT_RENDER_U; ++i)
		{
			const SilkVertex *source = &outer->vertices[SKIRT_RENDER_V * SKIRT_RENDER_STRIDE + i];
			SilkVec3 p = skirt_read_vertex(source), q;
			float z = p.z - SKIRT_CENTER_Z;
			float radius = hypotf(p.x, z);
			float nx, nz, y, cut, below, continued, support, along, ease, thickness, fitted, result;
			if (radius < 1.0e-8f)
				radius = 1.0f;
			nx = p.x / radius;
			nz = z / radius;
			y = p.y + (skirt_waistband_top(nx, nz) - p.y) * v + .0025f * turn;
			cut = radius - .006f;
			below = skirt_fitted_waist_radius(sim, p.y - .026f, nx, nz);
			continued = cut + (cut - below) * (y - p.y) / .026f;
			support = skirt_fitted_waist_radius(sim, y, nx, nz);
			along = fmaxf(skirt_waist_support(sim, y, nx, nz) - .003f, continued);
			along += (support - along) * skirt_smooth(.010f, .051f, y - p.y);
			ease = (.003f + .008f * fmaxf(0.0f, nz) * fmaxf(0.0f, nz) + .004f * nx * nx) * skirt_smooth(0.0f, 1.0f, v);
			thickness = .006f + .005f * powf(sinf(3.14159265358979323846f * v), 2.0f);
			fitted = along + ease + thickness - .006f * turn;
			result = j * SKIRT_WAIST_STRIDE + i;
			q = (SilkVec3){nx * fitted, y - .032f * inside, SKIRT_CENTER_Z + nz * fitted};
			skirt_write_vertex(&band->vertices[(uint32_t)result], q);
		}
	}
	skirt_compute_normals(band);
}

static void skirt_flush_range(void *opaque)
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
			p = skirt_add(p, skirt_scale(skirt_sub(sim->position[id], sim->rest[id]), w));
		}
		skirt_write_vertex(&job->vertices[a], p);
	}
}

static void skirt_flush(SilkSkirtSim *sim, SilkSceneData *scene)
{
	enum
	{
		PARTITIONS = 4
	};
	SilkSkirtFlushJob jobs[PARTITIONS];
	SilkVertex *vertices = scene->skirt.vertices;
	uint32_t i, submitted = 0u;
	if (!sim->dirty)
		return;
	for (i = 0u; i < PARTITIONS; ++i)
	{
		jobs[i].sim = sim;
		jobs[i].vertices = vertices;
		jobs[i].begin = scene->skirt.vertex_count * i / PARTITIONS;
		jobs[i].end = scene->skirt.vertex_count * (i + 1u) / PARTITIONS;
		if (silk_jobs_submit(skirt_flush_range, &jobs[i]))
			++submitted;
		else
			skirt_flush_range(&jobs[i]);
	}
	if (submitted != 0u)
		silk_jobs_wait();
	skirt_separate_panels(sim, &scene->skirt);
	skirt_compute_normals(&scene->skirt);
	skirt_update_hem_mesh(sim, &scene->skirt, &scene->hem_facing);
	skirt_update_waistband(sim, &scene->skirt, &scene->waistband);
	sim->dirty = 0;
	sim->gpu_dirty = 1;
}

static int skirt_update_air(SilkSkirtSim *sim, float time, float strength)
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
		for (i = 0u; i < SKIRT_SIM_U; ++i)
		{
			float x = sim->rest[i].x;
			float z = sim->rest[i].z - SKIRT_CENTER_Z;
			float along = sim->wind_x * x + sim->wind_z * z;
			float radius = fmaxf(.00001f, hypotf(x, z));
			sim->flow_delay[i] = .09f * (along + 1.25f);
			sim->exposure[i] = .81f - .19f * along / radius;
		}
	}
	for (i = 0u; i < SKIRT_SIM_U; ++i)
	{
		float t = phase - sim->flow_delay[i];
		float envelope = skirt_smooth(0.0f, .20f, t) * (1.0f - skirt_smooth(.51f, .94f, t));
		float variation = 1.0f + .115f * sinf(4.9f * t + .65f * cosf((float)i / (float)SKIRT_SIM_U * SKIRT_TAU)) +
						  .055f * sinf(8.3f * t + (float)i / (float)SKIRT_SIM_U * SKIRT_TAU * 2.0f);
		float speed = (4.58f + .12f * sinf((float)cycle * 1.37f)) * strength * envelope * variation * sim->exposure[i];
		sim->air_speed[i] = speed;
		peak = fmaxf(peak, speed);
	}
	return peak > .00001f;
}

static void skirt_step_fixed(SilkSkirtSim *sim,
							 float dt,
							 float wind_time,
							 float wind_strength,
							 int stocking_active,
							 int stocking_held,
							 SilkVec3 stocking_origin,
							 SilkVec3 stocking_target)
{
	int windy = skirt_update_air(sim, wind_time, wind_strength);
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

	for (a = 0u; a < SKIRT_SIM_COUNT; ++a)
	{
		float h, memory, fx = 0.0f, fy = -7.15f, fz = 0.0f;
		float speed;
		SilkVec3 p, previous, velocity, acceleration;
		uint32_t row, col, left, right, up, down;
		if (sim->mobility[a] == 0.0f)
			continue;
		row = a / SKIRT_SIM_U;
		col = a - row * SKIRT_SIM_U;
		left = skirt_node((col + SKIRT_SIM_U - 1u) % SKIRT_SIM_U, row);
		right = skirt_node(col + 1u, row);
		down = skirt_node(col, row ? row - 1u : row);
		up = skirt_node(col, row < SKIRT_SIM_V ? row + 1u : row);
		h = sim->hem[a];
		memory = 3.8f + 12.2f * (1.0f - h) * (1.0f - h);
		speed = windy ? sim->air_speed[col] : 0.0f;
		p = sim->position[a];
		previous = sim->previous[a];
		if (speed > .005f)
		{
			SilkVec3 tx = skirt_sub(sim->position[right], sim->position[left]);
			SilkVec3 sy = skirt_sub(sim->position[up], sim->position[down]);
			SilkVec3 normal = skirt_cross(tx, sy);
			SilkVec3 relative;
			float normal_speed, pressure, drag, inverse_density, lift, rx, rz, outward;
			skirt_normalize(&normal);
			relative.x = sim->wind_x * speed - (p.x - previous.x) / dt;
			relative.y = (.20f + .56f * h) * speed - (p.y - previous.y) / dt;
			relative.z = sim->wind_z * speed - (p.z - previous.z) / dt;
			normal_speed = skirt_dot(relative, normal);
			pressure = skirt_clamp(1.85f * normal_speed * fabsf(normal_speed), -60.0f, 60.0f);
			drag = .49f * speed;
			inverse_density = sim->air_response[a];
			lift = .73f * h * h * speed * speed;
			rx = p.x;
			rz = p.z - SKIRT_CENTER_Z;
			outward = .50f * lift / fmaxf(.01f, hypotf(rx, rz));
			fx = inverse_density * (pressure * normal.x + drag * relative.x + outward * rx);
			fy += inverse_density * (pressure * normal.y + drag * relative.y + lift);
			fz = inverse_density * (pressure * normal.z + drag * relative.z + outward * rz);
		}
		if (stocking_held)
		{
			float dx = sim->rest[a].x - stocking_origin.x;
			float dz = sim->rest[a].z - stocking_origin.z;
			float reach = skirt_smooth(2.08f, fmaxf(2.45f, sim->rest[a].y - .12f), stocking_origin.y);
			float influence = reach * h * expf(-(dx * dx + dz * dz) / .52f);
			fx += 40.0f * influence * stocking_target.x;
			fz += 40.0f * influence * stocking_target.z;
			fy += influence * (24.0f * stocking_target.y + 9.0f * hypotf(stocking_target.x, stocking_target.z));
		}
		velocity = skirt_scale(skirt_sub(p, previous), damping);
		acceleration = skirt_scale(skirt_sub(sim->rest[a], p), memory);
		if (sim->calm_pose != NULL)
		{
			float k = 4.5f + 2.5f * (1.0f - h);
			acceleration = skirt_add(acceleration, skirt_scale(skirt_sub(sim->calm_pose[a], p), k));
		}
		acceleration.x += fx;
		acceleration.y += fy;
		acceleration.z += fz;
		sim->position[a] = skirt_add(p, skirt_add(velocity, skirt_scale(acceleration, dt * dt)));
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
			delta = skirt_sub(sim->position[b0], sim->position[a0]);
			len = skirt_length(delta);
			if (len < 1.0e-6f)
				continue;
			correction = (len - link->rest_length) / len * link->stiffness / w;
			sim->position[a0] = skirt_add(sim->position[a0], skirt_scale(delta, correction * wa));
			sim->position[b0] = skirt_sub(sim->position[b0], skirt_scale(delta, correction * wb));
		}
		if (sim->pinch)
		{
			for (q = 0u; q < sim->pin_count; ++q)
			{
				const SilkSkirtPin *pin = &sim->pins[q];
				uint32_t id = pin->index;
				float w = pin->weight * sim->mobility[id];
				SilkVec3 target = skirt_add(pin->origin, sim->grab_delta);
				sim->position[id] = skirt_add(sim->position[id], skirt_scale(skirt_sub(target, sim->position[id]), w));
			}
		}
		for (a = 0u; a < SKIRT_SIM_COUNT; ++a)
			if (sim->mobility[a] != 0.0f)
				skirt_collide(sim, &sim->position[a], .021f + sim->clearance[a]);
	}
	if (sim->calm_pose != NULL && !forced && sim->awake < .24f)
	{
		float remaining = skirt_smooth(0.0f, .24f, sim->awake);
		float previous = skirt_smooth(0.0f, .24f, sim->awake + dt);
		float mix = 1.0f - remaining / fmaxf(1.0e-9f, previous);
		for (a = 0u; a < SKIRT_SIM_COUNT; ++a)
		{
			sim->position[a] =
				skirt_add(sim->position[a], skirt_scale(skirt_sub(sim->calm_pose[a], sim->position[a]), mix));
			sim->previous[a] =
				skirt_add(sim->previous[a], skirt_scale(skirt_sub(sim->calm_pose[a], sim->previous[a]), mix));
		}
	}
	sim->dirty = 1;
}

static int skirt_allocate(SilkSkirtSim *sim)
{
	const size_t hull_count = (size_t)(SKIRT_HULL_Y + 1u) * SKIRT_HULL_STRIDE;
	const size_t render_count = (size_t)SKIRT_RENDER_STRIDE * (SKIRT_RENDER_V + 1u);
	sim->rest = (SilkVec3 *)calloc(SKIRT_SIM_COUNT, sizeof(SilkVec3));
	sim->position = (SilkVec3 *)calloc(SKIRT_SIM_COUNT, sizeof(SilkVec3));
	sim->previous = (SilkVec3 *)calloc(SKIRT_SIM_COUNT, sizeof(SilkVec3));
	sim->calm_pose = NULL;
	sim->mobility = (float *)calloc(SKIRT_SIM_COUNT, sizeof(float));
	sim->hem = (float *)calloc(SKIRT_SIM_COUNT, sizeof(float));
	sim->clearance = (float *)calloc(SKIRT_SIM_COUNT, sizeof(float));
	sim->air_response = (float *)calloc(SKIRT_SIM_COUNT, sizeof(float));
	sim->air_speed = (float *)calloc(SKIRT_SIM_U, sizeof(float));
	sim->flow_delay = (float *)calloc(SKIRT_SIM_U, sizeof(float));
	sim->exposure = (float *)calloc(SKIRT_SIM_U, sizeof(float));
	sim->links = (SilkSkirtLink *)calloc((size_t)SKIRT_SIM_COUNT * 7u, sizeof(SilkSkirtLink));
	sim->render_ids = (uint16_t *)calloc(render_count * 4u, sizeof(uint16_t));
	sim->render_weights = (float *)calloc(render_count * 4u, sizeof(float));
	sim->render_clearance = (float *)calloc(render_count, sizeof(float));
	sim->render_rest = (SilkVec3 *)calloc(render_count, sizeof(SilkVec3));
	sim->hull_radii = (float *)calloc(hull_count, sizeof(float));
	sim->hull_contact = (float *)calloc(hull_count, sizeof(float));
	sim->pins = (SilkSkirtPin *)calloc(SKIRT_SIM_COUNT, sizeof(SilkSkirtPin));
	sim->hem_angles = (double *)calloc(SKIRT_RENDER_STRIDE, sizeof(double));
	sim->waist_angles = (double *)calloc(SKIRT_RENDER_STRIDE, sizeof(double));
	return sim->rest && sim->position && sim->previous && sim->mobility && sim->hem && sim->clearance &&
		   sim->air_response && sim->air_speed && sim->flow_delay && sim->exposure && sim->links && sim->render_ids &&
		   sim->render_weights && sim->render_clearance && sim->render_rest && sim->hull_radii && sim->hull_contact &&
		   sim->pins && sim->hem_angles && sim->waist_angles;
}

static void skirt_create_links(SilkSkirtSim *sim)
{
	uint32_t j, i;
	for (j = 0u; j <= SKIRT_SIM_V; ++j)
	{
		for (i = 0u; i < SKIRT_SIM_U; ++i)
		{
			uint32_t a = skirt_node(i, j);
			skirt_add_link(sim, a, skirt_node(i + 1u, j), .86f);
			skirt_add_link(sim, a, skirt_node(i + 2u, j), .21f);
			skirt_add_link(sim, a, skirt_node(i + SKIRT_PHASES, j), .042f);
			if (j < SKIRT_SIM_V)
			{
				skirt_add_link(sim, a, skirt_node(i, j + 1u), .95f);
				skirt_add_link(sim, a, skirt_node(i + 1u, j + 1u), .38f);
				skirt_add_link(sim, a, skirt_node(i + SKIRT_SIM_U - 1u, j + 1u), .38f);
			}
			if (j + 1u < SKIRT_SIM_V)
				skirt_add_link(sim, a, skirt_node(i, j + 2u), .35f);
		}
	}
}

static void skirt_create_render_map(SilkSkirtSim *sim, const SilkMesh *mesh)
{
	uint32_t id;
	for (id = 0u; id < mesh->vertex_count; ++id)
	{
		const SilkVertex *vertex = &mesh->vertices[id];
		float across = vertex->uv[0] * (float)SKIRT_SECTORS;
		uint32_t sector = (uint32_t)fminf((float)(SKIRT_SECTORS - 1u), floorf(across));
		float phase = across - (float)sector;
		uint32_t k = 0u;
		float fx, fy, t;
		uint32_t j, col;
		while (k + 1u < SKIRT_PHASES && skirt_phases[k + 1u] < phase)
			++k;
		fx = (phase - skirt_phases[k]) / ((k + 1u < SKIRT_PHASES ? skirt_phases[k + 1u] : 1.0f) - skirt_phases[k]);
		fy = vertex->uv[1] * (float)SKIRT_SIM_V;
		j = (uint32_t)fminf((float)(SKIRT_SIM_V - 1u), floorf(fy));
		t = fy - (float)j;
		col = sector * SKIRT_PHASES + k;
		sim->render_ids[4u * id] = (uint16_t)skirt_node(col, j);
		sim->render_ids[4u * id + 1u] = (uint16_t)skirt_node(col + 1u, j);
		sim->render_ids[4u * id + 2u] = (uint16_t)skirt_node(col, j + 1u);
		sim->render_ids[4u * id + 3u] = (uint16_t)skirt_node(col + 1u, j + 1u);
		sim->render_weights[4u * id] = (1.0f - fx) * (1.0f - t);
		sim->render_weights[4u * id + 1u] = fx * (1.0f - t);
		sim->render_weights[4u * id + 2u] = (1.0f - fx) * t;
		sim->render_weights[4u * id + 3u] = fx * t;
		sim->render_clearance[id] = .016f * skirt_fold_depth(phase) * skirt_pleating(vertex->uv[1]);
		sim->render_rest[id] = skirt_read_vertex(vertex);
	}
}

int silk_skirt_init(SilkSceneData *scene, const float *hull_radii, const SilkVec3 *rest_positions)
{
	SilkSkirtSim *sim;
	uint32_t j, i, a;
	float total_area = 0.0f;
	if (scene == NULL || hull_radii == NULL || rest_positions == NULL || scene->skirt.vertices == NULL ||
		scene->skirt.vertex_count != SKIRT_RENDER_STRIDE * (SKIRT_RENDER_V + 1u))
		return 0;
	sim = (SilkSkirtSim *)calloc(1u, sizeof(*sim));
	if (sim == NULL)
		return 0;
	scene->skirt_sim = sim;
	if (!skirt_allocate(sim))
		return 0;
	{
		size_t hull_count = (size_t)(SKIRT_HULL_Y + 1u) * SKIRT_HULL_STRIDE;
		memcpy(sim->hull_radii, hull_radii, hull_count * sizeof(float));
	}
	for (j = 0u; j <= SKIRT_SIM_V; ++j)
	{
		for (i = 0u; i < SKIRT_SIM_U; ++i)
		{
			uint32_t id = skirt_node(i, j);
			float v = (float)j / (float)SKIRT_SIM_V;
			SilkVec3 p = rest_positions[id];
			sim->rest[id] = p;
			sim->position[id] = p;
			sim->previous[id] = p;
			sim->mobility[id] = skirt_clamp((.97f - v) * 7.0f, 0.0f, 1.0f);
			sim->hem[id] = powf(1.0f - v, 1.27f);
			sim->clearance[id] = .016f * skirt_fold_depth(skirt_phases[i % SKIRT_PHASES]) * skirt_pleating(v);
		}
	}
	for (a = 0u; a < SKIRT_SIM_COUNT; ++a)
	{
		uint32_t row = a / SKIRT_SIM_U;
		uint32_t col = a % SKIRT_SIM_U;
		uint32_t left = skirt_node((col + SKIRT_SIM_U - 1u) % SKIRT_SIM_U, row);
		uint32_t right = skirt_node(col + 1u, row);
		uint32_t up = skirt_node(col, row < SKIRT_SIM_V ? row + 1u : row);
		uint32_t down = skirt_node(col, row ? row - 1u : row);
		SilkVec3 tx = skirt_sub(sim->rest[right], sim->rest[left]);
		SilkVec3 sy = skirt_sub(sim->rest[up], sim->rest[down]);
		sim->air_response[a] = 1.0f / (1.22f + .93f * expf(-(float)row / 1.35f));
		total_area += .25f * skirt_length(skirt_cross(tx, sy));
	}
	{
		float mean_area = total_area / (float)SKIRT_SIM_COUNT;
		for (a = 0u; a < SKIRT_SIM_COUNT; ++a)
		{
			uint32_t row = a / SKIRT_SIM_U, col = a % SKIRT_SIM_U;
			uint32_t left = skirt_node((col + SKIRT_SIM_U - 1u) % SKIRT_SIM_U, row);
			uint32_t right = skirt_node(col + 1u, row);
			uint32_t up = skirt_node(col, row < SKIRT_SIM_V ? row + 1u : row);
			uint32_t down = skirt_node(col, row ? row - 1u : row);
			SilkVec3 tx = skirt_sub(sim->rest[right], sim->rest[left]);
			SilkVec3 sy = skirt_sub(sim->rest[up], sim->rest[down]);
			float area = .25f * skirt_length(skirt_cross(tx, sy));
			sim->mobility[a] *= skirt_clamp(mean_area / fmaxf(.00001f, area), .55f, 1.32f) * sim->air_response[a];
		}
	}
	skirt_create_links(sim);
	skirt_create_render_map(sim, &scene->skirt);
	sim->wind_x = .91f;
	sim->wind_z = .414f;
	sim->last_gust = -1;
	sim->awake = 3.1f;
	if (!skirt_create_hem_mesh(sim, &scene->hem_facing) || !skirt_create_waistband(&scene->waistband))
		return 0;
	for (i = 0u; i < 208u; ++i)
		skirt_step_fixed(
			sim, SKIRT_FIXED_DT, 0.0f, 0.0f, 0, 0, (SilkVec3){0.0f, 0.0f, 0.0f}, (SilkVec3){0.0f, 0.0f, 0.0f});
	sim->calm_pose = (SilkVec3 *)malloc(SKIRT_SIM_COUNT * sizeof(SilkVec3));
	if (sim->calm_pose == NULL)
		return 0;
	memcpy(sim->calm_pose, sim->position, SKIRT_SIM_COUNT * sizeof(SilkVec3));
	sim->awake = 0.0f;
	sim->dirty = 1;
	skirt_flush(sim, scene);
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
	float attachment[SKIRT_SIM_COUNT];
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
	for (a = 0u; a < SKIRT_SIM_COUNT; ++a)
	{
		if (attachment[a] > 0.0f)
		{
			anchor = skirt_add(anchor, skirt_scale(sim->position[a], attachment[a]));
			total += attachment[a];
		}
	}
	if (total > 1.0e-8f)
		anchor = skirt_scale(anchor, 1.0f / total);
	for (a = 0u; a < SKIRT_SIM_COUNT; ++a)
	{
		float d2 = skirt_dot(skirt_sub(sim->position[a], anchor), skirt_sub(sim->position[a], anchor));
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
	dt = skirt_clamp(dt, 0.0f, .055f);
	sim->accumulator += dt;
	while (sim->accumulator >= SKIRT_FIXED_DT)
	{
		float t;
		skirt_clear_contact(sim);
		if (stocking_active)
		{
			for (t = 0.0f; t <= 1.0f; t += .25f)
			{
				SilkVec3 p = skirt_add(stocking_origin, skirt_scale(stocking_target, t));
				if (p.y > 2.54f)
					skirt_deposit(sim, p.x, p.y, p.z);
			}
		}
		skirt_step_fixed(sim,
						 SKIRT_FIXED_DT,
						 fmaxf(0.0f, wind_time - sim->accumulator + SKIRT_FIXED_DT),
						 wind_strength,
						 stocking_active,
						 stocking_held,
						 stocking_origin,
						 stocking_target);
		sim->accumulator -= SKIRT_FIXED_DT;
	}
	skirt_flush(sim, scene);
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
