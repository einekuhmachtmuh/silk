#include "scene_internal.h"
#include "debug.h"
#include "skirt.h"
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The following profile and shape functions are ported from silk.html.
 * Coordinates and landmarks are in the source model's world-space units. */
typedef SilkVec3 (*SilkGeometryPointCallback)(void *, float, float);
typedef struct SilkPointContext
{
	int kind;
	int side;
} SilkPointContext;

#define SILK_GEOMETRY_BRIEF_ANGLE_CAPACITY 1024u
static const float silk_geometry_profile[][5] = {
	{0, .150f, .095f, .540f, -.245f},	  {.22f, .154f, .101f, .538f, -.258f},	{.48f, .184f, .142f, .528f, -.273f},
	{.69f, .228f, .195f, .502f, -.307f},  {.87f, .253f, .222f, .466f, -.326f},	{1.08f, .250f, .241f, .422f, -.313f},
	{1.37f, .227f, .265f, .375f, -.258f}, {1.50f, .224f, .291f, .353f, -.220f}, {1.62f, .232f, .311f, .343f, -.202f},
	{1.71f, .236f, .313f, .345f, -.202f}, {1.83f, .241f, .311f, .350f, -.212f}, {2.00f, .260f, .328f, .363f, -.234f},
	{2.26f, .298f, .367f, .382f, -.261f}, {2.54f, .346f, .396f, .401f, -.315f}, {2.79f, .389f, .409f, .421f, -.390f},
	{3.03f, .424f, .413f, .427f, -.453f}, {3.24f, .435f, .410f, .425f, -.498f}, {3.42f, .424f, .401f, .422f, -.508f},
	{3.65f, .405f, .386f, .414f, -.468f}, {3.92f, .380f, .350f, .400f, -.450f}};
static const float silk_geometry_torso_sections[][5] = {{2.86f, .852f, .409f, -.450f, 0},
														{2.98f, .867f, .411f, -.507f, 0},
														{3.12f, .878f, .411f, -.567f, 0},
														{3.26f, .876f, .410f, -.612f, 0},
														{3.39f, .861f, .407f, -.633f, 0},
														{3.51f, .839f, .407f, -.632f, 0},
														{3.65f, .798f, .413f, -.597f, 0},
														{3.80f, .745f, .427f, -.545f, 0},
														{3.92f, .700f, .436f, -.456f, 0},
														{4.01f, .652f, .432f, -.365f, 0},
														{4.115f, .602f, .417f, -.308f, 0},
														{4.187f, .566f, .405f, -.291f, 0},
														{4.32f, .521f, .389f, -.286f, 0},
														{4.395f, .515f, .385f, -.290f, 0}};
static const float silk_geometry_thigh_arch[][5] = {{2.48f, .082f, .177f, .175f, 0},
													{2.70f, .057f, .153f, .146f, 0},
													{2.87f, .045f, .137f, .122f, 0},
													{2.99f, .044f, .124f, .096f, 0},
													{3.09f, .048f, .111f, .068f, 0},
													{3.145f, .054f, .103f, .049f, 0},
													{3.185f, .055f, .091f, .037f, 0},
													{3.23f, .045f, .078f, .033f, 0},
													{3.27f, .031f, .066f, .027f, 0},
													{3.32f, .016f, .049f, .020f, 0},
													{3.37f, .005f, .029f, .013f, 0},
													{3.42f, 0, 0, 0, 0}};
#define SILK_GEOMETRY_PROFILE_COUNT ((unsigned)(sizeof(silk_geometry_profile) / sizeof(silk_geometry_profile[0])))
#define SILK_GEOMETRY_TORSO_COUNT                                                                                      \
	((unsigned)(sizeof(silk_geometry_torso_sections) / sizeof(silk_geometry_torso_sections[0])))
#define SILK_GEOMETRY_ARCH_COUNT ((unsigned)(sizeof(silk_geometry_thigh_arch) / sizeof(silk_geometry_thigh_arch[0])))
#define SILK_GEOMETRY_TORSO_HEIGHT 3.92f
#define SILK_GEOMETRY_LOWER_ABDOMEN_Y 4.004f
#define SILK_GEOMETRY_NAVEL_HEIGHT 4.187f
#define SILK_GEOMETRY_TORSO_FRAME_TOP (SILK_GEOMETRY_NAVEL_HEIGHT + .170f)
#define SILK_GEOMETRY_TORSO_MESH_TOP (SILK_GEOMETRY_TORSO_FRAME_TOP + .038f)
#define SILK_GEOMETRY_PI_F 3.14159265358979323846f
#define SILK_GEOMETRY_SQRT_HALF 0.7071067811865475f

static float silk_geometry_clamp_float(float x, float a, float b)
{
	return x < a ? a : (x > b ? b : x);
}
static float silk_geometry_smoothstep(float a, float b, float x)
{
	float t = silk_geometry_clamp_float((x - a) / (b - a), 0, 1);
	return t * t * (3 - 2 * t);
}
static float silk_geometry_gaussian_weight(float x, float c, float w)
{
	float q = (x - c) / w;
	return expf(-q * q);
}
static SilkVec3 silk_geometry_make_vec3(float x, float y, float z)
{
	SilkVec3 p = {x, y, z};
	return p;
}
static SilkVec3 silk_geometry_subtract_vec3(SilkVec3 a, SilkVec3 b)
{
	return silk_geometry_make_vec3(a.x - b.x, a.y - b.y, a.z - b.z);
}
static SilkVec3 silk_geometry_cross_vec3(SilkVec3 a, SilkVec3 b)
{
	return silk_geometry_make_vec3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static void silk_geometry_normalize_vec3(SilkVec3 *v)
{
	float q = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
	if (q > 1e-12f)
	{
		v->x /= q;
		v->y /= q;
		v->z /= q;
	}
	else
		*v = silk_geometry_make_vec3(0, 0, 1);
}
static void silk_geometry_normalize_vec3_or_zero(SilkVec3 *v)
{
	float q = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
	if (q > 1e-12f)
	{
		v->x /= q;
		v->y /= q;
		v->z /= q;
	}
	else
		*v = silk_geometry_make_vec3(0.0f, 0.0f, 0.0f);
}

static float silk_geometry_sample_curve(const float rows[][5], unsigned count, float x, unsigned column)
{
	unsigned i = 0;
	float slope0, slope1, h, t, q, da, db, w0, w1, h0, h1, left, right;
	if (x <= rows[0][0])
		return rows[0][column];
	if (x >= rows[count - 1][0])
		return rows[count - 1][column];
	while (i < count - 2 && x > rows[i + 1][0])
		++i;
	h = rows[i + 1][0] - rows[i][0];
	t = silk_geometry_clamp_float((x - rows[i][0]) / h, 0, 1);
	q = t * t;
	h0 = rows[i][0] - rows[i ? i - 1 : i][0];
	h1 = h;
	left = rows[i][column] - rows[i ? i - 1 : i][column];
	right = rows[i + 1][column] - rows[i][column];
	if (i == 0)
		slope0 = right / h1;
	else
	{
		da = left / h0;
		db = right / h1;
		if (da * db <= 0)
			slope0 = 0;
		else
		{
			w0 = 2 * h1 + h0;
			w1 = h1 + 2 * h0;
			slope0 = (w0 + w1) / (w0 / da + w1 / db);
		}
	}
	if (i + 2 >= count)
		slope1 = right / h1;
	else
	{
		h0 = h1;
		h1 = rows[i + 2][0] - rows[i + 1][0];
		left = right;
		right = rows[i + 2][column] - rows[i + 1][column];
		da = left / h0;
		db = right / h1;
		if (da * db <= 0)
			slope1 = 0;
		else
		{
			w0 = 2 * h1 + h0;
			w1 = h1 + 2 * h0;
			slope1 = (w0 + w1) / (w0 / da + w1 / db);
		}
	}
	return (2 * q * t - 3 * q + 1) * rows[i][column] + (q * t - 2 * q + t) * h * slope0 +
		   (-2 * q * t + 3 * q) * rows[i + 1][column] + (q * t - q) * h * slope1;
}
static float silk_geometry_sample_profile(float y, unsigned c)
{
	return silk_geometry_sample_curve(silk_geometry_profile, SILK_GEOMETRY_PROFILE_COUNT, y, c);
}
static float silk_geometry_calculate_half_depth(float y)
{
	return .5f * (silk_geometry_sample_profile(y, 2) - silk_geometry_sample_profile(y, 4));
}
static void silk_geometry_sample_torso_section(float y, float *width, float *front, float *back)
{
	*width = silk_geometry_sample_curve(silk_geometry_torso_sections, SILK_GEOMETRY_TORSO_COUNT, y, 1);
	*front = silk_geometry_sample_curve(silk_geometry_torso_sections, SILK_GEOMETRY_TORSO_COUNT, y, 2);
	*back = silk_geometry_sample_curve(silk_geometry_torso_sections, SILK_GEOMETRY_TORSO_COUNT, y, 3);
}
static SilkVec3 silk_geometry_sample_pelvic_surface(float y, float sn, float cs)
{
	float width, front_z, back_z, x, ax, mid, depth, front, back, shaped, height, seat, cheek, groove, sacrum, back_arc,
		belly, iliac;
	silk_geometry_sample_torso_section(y, &width, &front_z, &back_z);
	x = width * sn;
	ax = fabsf(x);
	mid = .5f * (front_z + back_z);
	depth = .5f * (front_z - back_z);
	front = fmaxf(0, cs);
	back = fmaxf(0, -cs);
	shaped = 1 - silk_geometry_smoothstep(3.80f, 3.975f, y);
	height = 3.008f + .72f * (ax - .275f) * (ax - .275f) + .035f * silk_geometry_gaussian_weight(ax, 0, .11f);
	seat = silk_geometry_gaussian_weight(y, 3.38f, .52f) * silk_geometry_smoothstep(height - .18f, height + .14f, y);
	cheek = .048f * silk_geometry_gaussian_weight(ax, .34f, .32f) * seat;
	groove = (.148f * silk_geometry_gaussian_weight(y, 3.31f, .36f) +
			  .041f * silk_geometry_gaussian_weight(y, 3.65f, .33f)) *
			 silk_geometry_gaussian_weight(x, 0, .096f + .055f * silk_geometry_smoothstep(3.30f, 3.87f, y));
	sacrum = .023f * silk_geometry_gaussian_weight(y, 3.99f, .24f) * silk_geometry_gaussian_weight(x, 0, .091f) +
			 .008f * silk_geometry_gaussian_weight(y, 3.91f, .18f) * silk_geometry_gaussian_weight(ax, .245f, .11f);
	back_arc = powf(back, 1 - .27f * shaped);
	belly = .030f * silk_geometry_gaussian_weight(x, 0, .39f) * silk_geometry_gaussian_weight(y, 3.86f, .33f) +
			.012f * silk_geometry_gaussian_weight(x, 0, .30f) * silk_geometry_gaussian_weight(y, 3.54f, .25f);
	iliac = .023f * silk_geometry_gaussian_weight(ax, .55f, .155f) * silk_geometry_gaussian_weight(y, 4.00f, .25f);
	return silk_geometry_make_vec3(
		x, y, mid + depth * (front - back_arc) + shaped * ((groove + sacrum - cheek) * back + (belly + iliac) * front));
}
static SilkVec3 silk_geometry_sample_half_pelvis(float y, int side, float sn, float cs)
{
	float theta = atan2f(cs, (float)side * sn);
	if (fabsf(theta) <= .75f * SILK_GEOMETRY_PI_F + 1e-8f)
	{
		float phi = theta * 2.0f / 3.0f;
		return silk_geometry_sample_pelvic_surface(y, (float)side * cosf(phi), sinf(phi));
	}
	{
		float z = silk_geometry_sample_pelvic_surface(y, 0, -1).z,
			  anterior = silk_geometry_sample_pelvic_surface(y, 0, 1).z;
		return silk_geometry_make_vec3(
			0, y, z + (anterior - z) * silk_geometry_clamp_float(.5f + cs * .70710678f, 0, 1));
	}
}
static float silk_geometry_calculate_stance_height(float y, int side)
{
	return side < 0 ? .018f * (1 - silk_geometry_smoothstep(2.76f, 3.19f, y)) : 0;
}
static float silk_geometry_calculate_adductor_width(float y, float medial, float c)
{
	float gap = silk_geometry_sample_curve(silk_geometry_thigh_arch, SILK_GEOMETRY_ARCH_COUNT, y, 1),
		  rail = silk_geometry_sample_curve(silk_geometry_thigh_arch, SILK_GEOMETRY_ARCH_COUNT, y, c >= 0 ? 2 : 3),
		  q = (1 - medial) / (1 - SILK_GEOMETRY_SQRT_HALF);
	return gap + (rail - gap) * q + .075f * fmaxf(0, q - 1) * fmaxf(0, q - 1);
}
static void silk_geometry_calculate_leg_center(float y, int side, float *x, float *z)
{
	float bend = silk_geometry_gaussian_weight(y, 1.60f, .70f),
		  support = .407f + .063f * (1 - silk_geometry_smoothstep(.32f, 1.64f, y)) -
					.044f * silk_geometry_gaussian_weight(y, 1.63f, .56f) +
					.022f * silk_geometry_smoothstep(2.10f, 3.23f, y);
	*x = (float)side * support + (side < 0 ? .009f * bend : 0);
	*z = .5f * (silk_geometry_sample_profile(y, 2) + silk_geometry_sample_profile(y, 4)) +
		 (side < 0 ? -.085f + .010f * bend : .018f) * (1 - silk_geometry_smoothstep(2.53f, 3.09f, y));
}
static SilkVec3 silk_geometry_sample_thigh_surface(float u, float v, int side)
{
	float y = v * SILK_GEOMETRY_TORSO_HEIGHT, a = (u - .5f) * 2 * SILK_GEOMETRY_PI_F, s = sinf(a), c = cosf(a),
		  medial = -s * (float)side;
	float rx = silk_geometry_sample_profile(y, 1), rz = silk_geometry_calculate_half_depth(y), cx, cz,
		  anterior = fmaxf(0, c), posterior = fmaxf(0, -c);
	float joint = side < 0 ? 1.59f : 1.63f, height, half_face, cap_radius, facet, recess, quad, tibial_ridge,
		  thigh_plane, tendon, calf_heads, hamstrings, popliteal, calf, condyle;
	SilkVec3 point, upper;
	float blend, saddle, medial_join, to_seat, to_belly, depth_blend, upper_volume, front, apron, underturn;
	silk_geometry_calculate_leg_center(y, side, &cx, &cz);
	height = (y - joint) / .147f;
	half_face = .32f + .18f * silk_geometry_clamp_float((height + 1) * .5f, 0, 1);
	cap_radius = hypotf((medial - .055f) / half_face, height + .074f * medial);
	facet = .023f * expf(-powf(cap_radius, 2.65f));
	recess = .023f * silk_geometry_gaussian_weight(y, joint - .10f, .10f) *
				 silk_geometry_gaussian_weight(medial, -.50f, .25f) +
			 .015f * silk_geometry_gaussian_weight(y, joint - .05f, .12f) *
				 silk_geometry_gaussian_weight(medial, .56f, .23f) +
			 .007f * silk_geometry_gaussian_weight(y, joint - .15f, .065f) *
				 silk_geometry_gaussian_weight(medial, .12f, .36f);
	quad = .032f * silk_geometry_gaussian_weight(y, joint + .24f, .18f) *
		   silk_geometry_gaussian_weight(medial, .58f, .34f);
	tibial_ridge = .008f * silk_geometry_gaussian_weight(y, joint - .245f, .145f) *
				   silk_geometry_gaussian_weight(medial, .065f, .24f);
	thigh_plane =
		.014f * silk_geometry_gaussian_weight(y, 2.39f, .39f) * silk_geometry_gaussian_weight(medial, -.25f, .44f);
	tendon = .010f * silk_geometry_gaussian_weight(y, 1.44f, .17f) * s * s;
	calf_heads =
		.026f * silk_geometry_gaussian_weight(y, .97f, .24f) * silk_geometry_gaussian_weight(medial, .44f, .27f) +
		.016f * silk_geometry_gaussian_weight(y, 1.05f, .23f) * silk_geometry_gaussian_weight(medial, -.40f, .27f);
	hamstrings =
		.016f * silk_geometry_gaussian_weight(y, joint + .10f, .25f) *
		(silk_geometry_gaussian_weight(medial, -.58f, .21f) + .78f * silk_geometry_gaussian_weight(medial, .58f, .19f));
	popliteal = .020f * silk_geometry_gaussian_weight(y, joint - .025f + .024f * medial, .15f) *
				silk_geometry_gaussian_weight(medial, .03f, .58f);
	calf = .022f * silk_geometry_gaussian_weight(y, .87f, .30f) * fmaxf(0, medial) +
		   .014f * silk_geometry_gaussian_weight(y, 1.07f, .24f) * fmaxf(0, -medial);
	condyle = (.010f + .005f * medial) * silk_geometry_gaussian_weight(y, joint + .02f, .13f) * medial * medial;
	point =
		silk_geometry_make_vec3(cx + (rx + calf + condyle) * s,
								y + silk_geometry_calculate_stance_height(y, side),
								cz + rz * c + (facet + quad + tibial_ridge + thigh_plane - recess - tendon) * anterior +
									(popliteal - hamstrings - calf_heads) * posterior);
	if (y > 2.86f)
	{
		upper = silk_geometry_sample_half_pelvis(y, side, s, c);
		blend = silk_geometry_smoothstep(2.86f, 3.68f, y);
		saddle = 3.255f + .016f * fminf(1, fabsf(c) / SILK_GEOMETRY_SQRT_HALF) -
				 (.036f + .033f * posterior) * silk_geometry_smoothstep(.50f, .71f, medial) *
					 silk_geometry_smoothstep(.12f, .65f, fabsf(c));
		medial_join =
			silk_geometry_smoothstep(saddle - .139f, saddle, y) * silk_geometry_smoothstep(.51f, .705f, medial);
		point.y += (y - point.y) * medial_join;
		point.x += (upper.x - point.x) * blend;
		to_seat = silk_geometry_smoothstep(2.87f, 3.44f, y);
		to_belly = silk_geometry_smoothstep(2.86f, 3.57f, y);
		depth_blend = to_belly + (to_seat - to_belly) * posterior;
		point.z += (upper.z - point.z) * (depth_blend + (1 - depth_blend) * medial_join);
		point.z -= .023f * silk_geometry_gaussian_weight(y, 3.16f, .161f) * posterior;
		upper_volume = silk_geometry_smoothstep(2.74f, 3.14f, y) * (1 - silk_geometry_smoothstep(3.31f, 3.67f, y));
		point.z += .009f * upper_volume * silk_geometry_gaussian_weight(medial, .10f, .82f) * anterior;
		if (y < 3.918f)
		{
			front = silk_geometry_smoothstep(.015f, .24f, point.z);
			apron =
				.018f * silk_geometry_gaussian_weight(point.x, 0, .29f) * silk_geometry_gaussian_weight(y, 3.64f, .21f);
			underturn = .029f * silk_geometry_gaussian_weight(point.x, 0, .23f) *
						silk_geometry_gaussian_weight(y, 3.255f, .119f);
			point.z += front * (.62f * apron - underturn) * (1 - silk_geometry_smoothstep(3.81f, 3.916f, y));
		}
	}
	if (medial > .42f && y > 2.48f && y < 3.68f)
	{
		float influence = silk_geometry_smoothstep(2.48f, 2.71f, y) *
						  silk_geometry_smoothstep(.42f, SILK_GEOMETRY_SQRT_HALF - 1e-8f, medial),
			  inner = (float)side * silk_geometry_calculate_adductor_width(y, medial, c),
			  upper_x = silk_geometry_sample_half_pelvis(y, side, s, c).x,
			  t = silk_geometry_smoothstep(3.27f, 3.42f, y);
		point.x += influence * (inner + (upper_x - inner) * t - point.x);
	}
	if (y > 2.96f && y < 3.62f)
	{
		float turn = silk_geometry_smoothstep(2.96f, 3.13f, y) * (1 - silk_geometry_smoothstep(3.15f, 3.61f, y));
		point.z -= (point.z + .034f) * turn * silk_geometry_gaussian_weight(point.x, 0, .19f) * .33f;
	}
	return point;
}
static SilkVec3 silk_geometry_sample_leg_point(float u, float v, int side, float gap);

/* Original silk.html tights chart: each leg panel reserves upper grid cells
 * for the eight rise bands that bridge the U-shaped inner boundary. */
#define SILK_GEOMETRY_SADDLE_ANGLE (0.75f * SILK_GEOMETRY_PI_F)
#define SILK_GEOMETRY_TIGHTS_TOP 4.015f
#define SILK_GEOMETRY_SADDLE_COURSE (114.0f * SILK_GEOMETRY_TORSO_HEIGHT / 140.0f)
static const float silk_geometry_leg_opening[][5] = {
	{-180, 3.154f, 0, 0, 0},	{-163, 3.158f, 0, 0, 0},	 {-151, 3.168f, 0, 0, 0},	  {-142, 3.186f, 0, 0, 0},
	{-135, 3.211f, 0, 0, 0},	{-132.5f, 3.244f, 0, 0, 0},	 {-132.36f, 3.320f, 0, 0, 0}, {-131.75f, 3.428f, 0, 0, 0},
	{-131.3f, 3.485f, 0, 0, 0}, {-130.25f, 3.532f, 0, 0, 0}, {-128.7f, 3.570f, 0, 0, 0},  {-125.3f, 3.640f, 0, 0, 0},
	{-120.5f, 3.700f, 0, 0, 0}, {-114.5f, 3.750f, 0, 0, 0},	 {-103.8f, 3.800f, 0, 0, 0},  {-90, 3.840f, 0, 0, 0},
	{-76.6f, 3.860f, 0, 0, 0},	{-48, 3.881f, 0, 0, 0},		 {-22, 3.887f, 0, 0, 0},	  {0, 3.879f, 0, 0, 0},
	{24, 3.862f, 0, 0, 0},		{42.5f, 3.838f, 0, 0, 0},	 {53.6f, 3.800f, 0, 0, 0},	  {70.1f, 3.750f, 0, 0, 0},
	{83, 3.700f, 0, 0, 0},		{93.8f, 3.640f, 0, 0, 0},	 {105.3f, 3.550f, 0, 0, 0},	  {115, 3.440f, 0, 0, 0},
	{120.2f, 3.345f, 0, 0, 0},	{123.9f, 3.290f, 0, 0, 0},	 {128, 3.245f, 0, 0, 0},	  {135, 3.211f, 0, 0, 0},
	{143, 3.178f, 0, 0, 0},		{154, 3.162f, 0, 0, 0},		 {168, 3.155f, 0, 0, 0},	  {180, 3.154f, 0, 0, 0}};
#define SILK_GEOMETRY_OPENING_COUNT                                                                                    \
	((unsigned)(sizeof(silk_geometry_leg_opening) / sizeof(silk_geometry_leg_opening[0])))
static float silk_geometry_calculate_leg_azimuth(float u, int side)
{
	float a = (u - .5f) * 2.0f * SILK_GEOMETRY_PI_F;
	return atan2f(cosf(a), (float)side * sinf(a));
}
static float silk_geometry_calculate_cut_height(float theta)
{
	float degrees = atan2f(sinf(theta), cosf(theta)) * 180.0f / SILK_GEOMETRY_PI_F;
	return silk_geometry_sample_curve(silk_geometry_leg_opening, SILK_GEOMETRY_OPENING_COUNT, degrees, 1u);
}
static float silk_geometry_calculate_saddle_floor(float f)
{
	return silk_geometry_calculate_cut_height(SILK_GEOMETRY_SADDLE_ANGLE +
											  (2.0f * SILK_GEOMETRY_PI_F - 2.0f * SILK_GEOMETRY_SADDLE_ANGLE) * f);
}
static float silk_geometry_calculate_inguinal_recess(float x, float y);
#define SILK_GEOMETRY_ARCH_SAMPLES 256u
static const float silk_geometry_arch_center_y = 3.55f, silk_geometry_arch_center_z = -.035f;
static float silk_geometry_arch_offsets[SILK_GEOMETRY_ARCH_SAMPLES + 1u];
static int silk_geometry_arch_offsets_ready;
typedef struct SilkArchSample
{
	float angle, radius;
} SilkArchSample;
static int silk_geometry_compare_arch_samples(const void *a, const void *b)
{
	const SilkArchSample *x = (const SilkArchSample *)a, *y = (const SilkArchSample *)b;
	return (x->angle > y->angle) - (x->angle < y->angle);
}
static const float silk_geometry_seat_sections[][5] = {{2.94f, .441f, .214f, .159f, 0},
													   {3.00f, .456f, .236f, .156f, 0},
													   {3.065f, .508f, .267f, .151f, 0},
													   {3.16f, .568f, .279f, .146f, 0},
													   {3.28f, .620f, .242f, .136f, 0},
													   {3.40f, .650f, .202f, .123f, 0},
													   {3.47f, .654f, .180f, .119f, 0},
													   {3.56f, .644f, .152f, .122f, 0},
													   {3.68f, .605f, .112f, .133f, 0},
													   {3.81f, .536f, .078f, .148f, 0},
													   {3.92f, .476f, .052f, .159f, 0}};
#define SILK_GEOMETRY_SEAT_COUNT                                                                                       \
	((unsigned)(sizeof(silk_geometry_seat_sections) / sizeof(silk_geometry_seat_sections[0])))
static float silk_geometry_calculate_gluteal_fold(float ax)
{
	return 3.008f + .72f * (ax - .275f) * (ax - .275f) + .035f * silk_geometry_gaussian_weight(ax, 0.0f, .11f);
}
void silk_geometry_prepare_arch_offsets(void)
{
	SilkArchSample contour[323];
	unsigned count = 0u, i, k = 0u;
	if (silk_geometry_arch_offsets_ready)
		return;
	for (i = 0; i <= 80u; i++)
	{
		float theta = -SILK_GEOMETRY_SADDLE_ANGLE;
		float y = 3.63f + (silk_geometry_calculate_saddle_floor(1.0f) - 3.63f) * (float)i / 80.0f;
		float u = .5f + atan2f(cosf(theta), sinf(theta)) / (2.0f * SILK_GEOMETRY_PI_F);
		SilkVec3 p = silk_geometry_sample_thigh_surface(u, y / SILK_GEOMETRY_TORSO_HEIGHT, 1);
		float z = p.z - silk_geometry_arch_center_z, h = silk_geometry_arch_center_y - p.y;
		contour[count].angle = atan2f(z, h);
		contour[count].radius = hypotf(z, h);
		++count;
	}
	for (i = 1; i <= 160u; i++)
	{
		float f = 1.0f - (float)i / 160.0f;
		float theta = SILK_GEOMETRY_SADDLE_ANGLE + (2.0f * SILK_GEOMETRY_PI_F - 2.0f * SILK_GEOMETRY_SADDLE_ANGLE) * f;
		float y = silk_geometry_calculate_saddle_floor(f);
		float u = .5f + atan2f(cosf(theta), sinf(theta)) / (2.0f * SILK_GEOMETRY_PI_F);
		SilkVec3 p = silk_geometry_sample_thigh_surface(u, y / SILK_GEOMETRY_TORSO_HEIGHT, 1);
		float z = p.z - silk_geometry_arch_center_z, h = silk_geometry_arch_center_y - p.y;
		contour[count].angle = atan2f(z, h);
		contour[count].radius = hypotf(z, h);
		++count;
	}
	for (i = 1; i <= 80u; i++)
	{
		float theta = SILK_GEOMETRY_SADDLE_ANGLE;
		float y = silk_geometry_calculate_saddle_floor(0.0f) +
				  (3.63f - silk_geometry_calculate_saddle_floor(0.0f)) * (float)i / 80.0f;
		float u = .5f + atan2f(cosf(theta), sinf(theta)) / (2.0f * SILK_GEOMETRY_PI_F);
		SilkVec3 p = silk_geometry_sample_thigh_surface(u, y / SILK_GEOMETRY_TORSO_HEIGHT, 1);
		float z = p.z - silk_geometry_arch_center_z, h = silk_geometry_arch_center_y - p.y;
		contour[count].angle = atan2f(z, h);
		contour[count].radius = hypotf(z, h);
		++count;
	}
	qsort(contour, count, sizeof(contour[0]), silk_geometry_compare_arch_samples);
	for (i = 0; i <= SILK_GEOMETRY_ARCH_SAMPLES; i++)
	{
		float angle = SILK_GEOMETRY_PI_F * ((float)i / (float)SILK_GEOMETRY_ARCH_SAMPLES - .5f), old, depth, radius;
		while (k + 1u < count - 1u && angle > contour[k + 1u].angle)
			++k;
		if (angle <= contour[0].angle)
			old = contour[0].radius;
		else if (angle >= contour[count - 1u].angle)
			old = contour[count - 1u].radius;
		else
		{
			float span = contour[k + 1u].angle - contour[k].angle;
			float t = span > 1.0e-8f ? (angle - contour[k].angle) / span : 0.0f;
			old = contour[k].radius + (contour[k + 1u].radius - contour[k].radius) * t;
		}
		depth = angle >= 0.0f ? .454f : .496f;
		radius =
			1.0f / sqrtf((cosf(angle) / .396f) * (cosf(angle) / .396f) + (sinf(angle) / depth) * (sinf(angle) / depth));
		silk_geometry_arch_offsets[i] = radius - old;
	}
	silk_geometry_arch_offsets_ready = 1;
}
static SilkVec3 silk_geometry_sample_leg_point(float u, float v, int side, float gap)
{
	SilkVec3 p = silk_geometry_sample_thigh_surface(u, v, side);
	float y = v * SILK_GEOMETRY_TORSO_HEIGHT;
	if (fabsf(p.x) < .33f && y > 2.96f && y < silk_geometry_arch_center_y)
	{
		float h = silk_geometry_arch_center_y - p.y, z = p.z - silk_geometry_arch_center_z, r = hypotf(h, z);
		if (r > 1.0e-8f)
		{
			float coord =
				silk_geometry_clamp_float((atan2f(z, h) / SILK_GEOMETRY_PI_F + .5f) * (float)SILK_GEOMETRY_ARCH_SAMPLES,
										  0.0f,
										  (float)SILK_GEOMETRY_ARCH_SAMPLES - .00001f);
			unsigned i = (unsigned)floorf(coord);
			float offset = silk_geometry_arch_offsets[i] +
						   (silk_geometry_arch_offsets[i + 1u] - silk_geometry_arch_offsets[i]) * (coord - (float)i);
			float influence = (1.0f - silk_geometry_smoothstep(.085f, .33f, fabsf(p.x))) *
							  silk_geometry_smoothstep(2.96f, 3.12f, y) *
							  (1.0f - silk_geometry_smoothstep(3.43f, silk_geometry_arch_center_y, y));
			p.y -= offset * influence * h / r;
			p.z += offset * influence * z / r;
		}
	}
	if (y > 2.94f && y < SILK_GEOMETRY_TORSO_HEIGHT)
	{
		float cosine = cosf((u - .5f) * 2.0f * SILK_GEOMETRY_PI_F), ax = fabsf(p.x), h = p.y;
		float front = silk_geometry_smoothstep(.20f, .68f, cosine) * silk_geometry_smoothstep(.043f, .12f, ax) *
					  (1.0f - silk_geometry_smoothstep(.34f, .55f, ax)) * silk_geometry_smoothstep(3.04f, 3.18f, h) *
					  (1.0f - silk_geometry_smoothstep(3.38f, 3.60f, h));
		if (front > 0.0f)
		{
			float cx, cz, dx, dh, thigh, belly, overlap, skin;
			silk_geometry_calculate_leg_center(y, side, &cx, &cz);
			dx = (p.x - cx) / silk_geometry_sample_profile(y, 1u);
			dh = (h - silk_geometry_arch_center_y) / .396f;
			thigh = cz + silk_geometry_calculate_half_depth(y) * sqrtf(fmaxf(0.0f, 1.0f - dx * dx));
			belly = silk_geometry_arch_center_z + .454f * sqrtf(fmaxf(0.0f, 1.0f - dh * dh)) - .13f * ax * ax;
			overlap = fmaxf(0.0f, .072f - fabsf(thigh - belly));
			skin = fmaxf(thigh, belly) + overlap * overlap / (4.0f * .072f);
			p.z += .82f * front * (skin - p.z);
		}
		p.z -= silk_geometry_smoothstep(.045f, .27f, p.z) * silk_geometry_calculate_inguinal_recess(p.x, h);
		{
			float under_seam = (1.0f - silk_geometry_smoothstep(.060f, .205f, ax)) *
							   (1.0f - silk_geometry_smoothstep(3.28f, 3.50f, h));
			float rear = (1.0f - under_seam) * silk_geometry_smoothstep(.23f, .68f, -cosine) *
						 silk_geometry_smoothstep(2.99f, 3.19f, h) *
						 (1.0f - silk_geometry_smoothstep(3.79f, SILK_GEOMETRY_TORSO_HEIGHT, h)) *
						 (1.0f - silk_geometry_smoothstep(.47f, .69f, ax));
			if (rear > 0.0f)
			{
				float section_y = h - (silk_geometry_calculate_gluteal_fold(ax) - 3.008f) *
										  (1.0f - silk_geometry_smoothstep(3.18f, 3.49f, h));
				float peak =
					silk_geometry_sample_curve(silk_geometry_seat_sections, SILK_GEOMETRY_SEAT_COUNT, section_y, 1u);
				float inset =
					silk_geometry_sample_curve(silk_geometry_seat_sections, SILK_GEOMETRY_SEAT_COUNT, section_y, 2u);
				float breadth =
					silk_geometry_sample_curve(silk_geometry_seat_sections, SILK_GEOMETRY_SEAT_COUNT, section_y, 3u);
				float medial =
					.60f * expf(-powf(ax / (.64f * breadth), 1.55f)) + .40f * powf(fmaxf(0.0f, 1.0f - ax / .33f), 2.0f);
				float target = -peak + inset * medial + .91f * fmaxf(0.0f, ax - .30f) * fmaxf(0.0f, ax - .30f);
				p.z += rear * (target - p.z);
			}
		}
	}
	if (y > 2.84f && y < 3.42f && p.z < -.12f)
	{
		float ax = fabsf(p.x), fold_y = silk_geometry_calculate_gluteal_fold(ax);
		float span = silk_geometry_smoothstep(.004f, .08f, ax) * (1.0f - silk_geometry_smoothstep(.44f, .72f, ax));
		float back = silk_geometry_smoothstep(.18f, .76f, -cosf((u - .5f) * 2.0f * SILK_GEOMETRY_PI_F));
		float turn = .016f * silk_geometry_gaussian_weight(p.y, fold_y - .007f, .050f) -
					 .009f * silk_geometry_gaussian_weight(p.y, fold_y + .095f, .112f);
		p.z += span * back * turn * silk_geometry_smoothstep(2.84f, 2.96f, y) *
			   (1.0f - silk_geometry_smoothstep(3.23f, 3.42f, y));
	}
	if (gap != 0.0f)
	{
		float cx, cz, medial = -sinf((u - .5f) * 2.0f * SILK_GEOMETRY_PI_F) * (float)side;
		float sewn = fmaxf(silk_geometry_smoothstep(3.18f, 3.68f, y),
						   silk_geometry_smoothstep(3.03f, 3.31f, y) * silk_geometry_smoothstep(.70f, .96f, medial));
		float dx, dz, r;
		silk_geometry_calculate_leg_center(y, side, &cx, &cz);
		dx = p.x - cx * (1.0f - sewn);
		dz = p.z - cz;
		r = hypotf(dx, dz);
		if (r > 1.0e-8f)
		{
			p.x += gap * dx / r;
			p.z += gap * dz / r;
		}
	}
	return p;
}
static SilkVec3 silk_geometry_sample_leg_section_point(float u, float y, int side)
{
	float h =
		silk_geometry_clamp_float(y - silk_geometry_calculate_stance_height(y, side), 0.0f, SILK_GEOMETRY_TORSO_HEIGHT);
	SilkVec3 point = silk_geometry_sample_leg_point(u, h / SILK_GEOMETRY_TORSO_HEIGHT, side, 0.0f);
	unsigned iteration;

	for (iteration = 0u; iteration < 6u && fabsf(y - point.y) > 0.0001f; iteration++)
	{
		float next = silk_geometry_clamp_float(h + y - point.y, 0.0f, SILK_GEOMETRY_TORSO_HEIGHT);
		if (next == h)
			break;
		h = next;
		point = silk_geometry_sample_leg_point(u, h / SILK_GEOMETRY_TORSO_HEIGHT, side, 0.0f);
	}
	return point;
}

int silk_geometry_build_leg_colliders(SilkSceneData *scene)
{
	SilkLegColliderRow *colliders;
	uint32_t leg, row_index;

	if (scene == NULL || scene->leg_colliders != NULL || scene->leg_collider_row_count != 0u)
	{
		SILK_DEBUG_LOG_A("Silk geometry: invalid or already-built leg collider destination.\n");
		return 0;
	}
	colliders = (SilkLegColliderRow *)calloc(SILK_LEG_COLLIDER_COUNT, sizeof(*colliders));
	if (colliders == NULL)
	{
		SILK_DEBUG_LOG_A("Silk geometry: leg collider allocation failed.\n");
		return 0;
	}

	for (leg = 0u; leg < SILK_LEG_COLLIDER_LEG_COUNT; leg++)
	{
		const int side = leg == 0u ? -1 : 1;
		for (row_index = 0u; row_index < SILK_LEG_COLLIDER_ROWS; row_index++)
		{
			const float rest_y = (float)row_index / 256.0f * SILK_GEOMETRY_TORSO_HEIGHT;
			const float skin_y = rest_y + silk_geometry_calculate_stance_height(rest_y, side);
			const size_t collider_index = (size_t)leg * SILK_LEG_COLLIDER_ROWS + row_index;
			SilkLegColliderRow *row = &colliders[collider_index];
			float angles[SILK_LEG_COLLIDER_RADIAL_SAMPLES];
			float radii[SILK_LEG_COLLIDER_RADIAL_SAMPLES];
			float center_x, center_z, maximum_radius = 0.0f;
			uint32_t sample, radial_index;

			silk_geometry_calculate_leg_center(rest_y, side, &center_x, &center_z);
			row->center[0] = center_x;
			row->center[1] = center_z;
			row->center[3] = 0.0f;

			for (sample = 0u; sample < SILK_LEG_COLLIDER_RADIAL_SAMPLES; sample++)
			{
				const float u = (float)sample / 128.0f;
				const SilkVec3 point = silk_geometry_sample_leg_section_point(u, skin_y, side);
				const float dx = point.x - center_x;
				const float dz = point.z - center_z;
				float angle = atan2f(dx, dz) / (2.0f * SILK_GEOMETRY_PI_F) + 0.5f;

				if (sample != 0u)
					while (angle < angles[sample - 1u] - 1.0e-7f)
						angle += 1.0f;
				angles[sample] = angle;
				radii[sample] = hypotf(dx, dz);
				if (!isfinite(angle) || !isfinite(radii[sample]) || radii[sample] <= 0.0f)
				{
					free(colliders);
					SILK_DEBUG_LOG_A("Silk geometry: leg collider contains an invalid section sample.\n");
					return 0;
				}
			}

			for (radial_index = 0u; radial_index < SILK_LEG_COLLIDER_RADIAL_SAMPLES; radial_index++)
			{
				float target = (float)radial_index / 128.0f;
				float blend;
				uint32_t lower = 0u;

				target += ceilf(angles[0] - target - 1.0e-8f);
				while (lower < 127u && angles[lower + 1u] < target)
					lower++;
				blend = silk_geometry_clamp_float(
					(target - angles[lower]) / fmaxf(1.0e-7f, angles[lower + 1u] - angles[lower]), 0.0f, 1.0f);
				row->radial[radial_index] = radii[lower] + (radii[lower + 1u] - radii[lower]) * blend;
				maximum_radius = fmaxf(maximum_radius, row->radial[radial_index]);
				if (!isfinite(row->radial[radial_index]) || row->radial[radial_index] <= 0.0f)
				{
					free(colliders);
					SILK_DEBUG_LOG_A("Silk geometry: leg collider radial resampling failed.\n");
					return 0;
				}
			}
			row->center[2] = maximum_radius + 0.032f;
		}
	}

	scene->leg_colliders = colliders;
	scene->leg_collider_row_count = SILK_LEG_COLLIDER_COUNT;
	return 1;
}

static float silk_geometry_calculate_course_offset(float theta)
{
	float angle = fabsf(theta), end = theta < 0.0f ? -SILK_GEOMETRY_SADDLE_ANGLE : SILK_GEOMETRY_SADDLE_ANGLE;
	float cut = silk_geometry_calculate_cut_height(angle < SILK_GEOMETRY_SADDLE_ANGLE ? end : theta);
	return silk_geometry_smoothstep(SILK_GEOMETRY_SADDLE_ANGLE - .30f, SILK_GEOMETRY_SADDLE_ANGLE, angle) *
		   (cut - SILK_GEOMETRY_SADDLE_COURSE);
}
static float silk_geometry_calculate_course_height(float h, float offset)
{
	return h + offset * (1.0f - silk_geometry_smoothstep(0.0f, .19f, fabsf(h - SILK_GEOMETRY_SADDLE_COURSE)));
}
static float silk_geometry_calculate_rise_height(float h)
{
	return h + (SILK_GEOMETRY_TIGHTS_TOP - SILK_GEOMETRY_TORSO_HEIGHT) *
				   silk_geometry_smoothstep(3.49f, SILK_GEOMETRY_TORSO_HEIGHT, h);
}
static float silk_geometry_calculate_brief_waist(float theta)
{
	float t = silk_geometry_clamp_float(theta, -SILK_GEOMETRY_SADDLE_ANGLE, SILK_GEOMETRY_SADDLE_ANGLE) * 2.0f / 3.0f;
	float f = sinf(t), front = fmaxf(f, 0.0f), back = fmaxf(-f, 0.0f);
	return 3.914f - .302f * front * front - .092f * back * back * back +
		   .015f * (4.0f * back * back * (1.0f - back * back));
}
static float silk_geometry_calculate_inguinal_recess(float x, float y)
{
	float ax = fabsf(x), height = 3.14f + 1.34f * ax - .52f * ax * ax;
	float reach = silk_geometry_smoothstep(.042f, .17f, ax) * (1.0f - silk_geometry_smoothstep(.53f, .76f, ax));
	float width = .080f + .044f * ax;
	return .048f * reach * silk_geometry_gaussian_weight(y, height, width) *
		   (1.0f - silk_geometry_smoothstep(3.83f, 3.916f, y));
}
static SilkVec3 silk_geometry_sample_saddle_rail(float theta, int side, float y)
{
	if (y <= SILK_GEOMETRY_TORSO_HEIGHT)
	{
		float u = .5f + atan2f((float)side * cosf(theta), sinf(theta)) / (2.0f * SILK_GEOMETRY_PI_F);
		return silk_geometry_sample_leg_point(u, y / SILK_GEOMETRY_TORSO_HEIGHT, side, 0.0f);
	}
	{
		float phi =
			silk_geometry_clamp_float(theta, -SILK_GEOMETRY_SADDLE_ANGLE, SILK_GEOMETRY_SADDLE_ANGLE) * 2.0f / 3.0f;
		return silk_geometry_sample_pelvic_surface(y, (float)side * cosf(phi), sinf(phi));
	}
}
static SilkVec3 silk_geometry_sample_tights_form(float theta, int side, float y)
{
	return silk_geometry_sample_saddle_rail(theta, side, y);
}
static void silk_geometry_calculate_saddle_normal(float theta, float y, float *ny, float *nz)
{
	const float d = .0015f;
	float front = sinf(theta) > 0.0f ? 1.0f : -1.0f;
	float angle = fabsf(atan2f(sinf(theta), cosf(theta)));
	SilkVec3 along;
	if (angle >= SILK_GEOMETRY_SADDLE_ANGLE - .00001f && fabsf(y - silk_geometry_calculate_cut_height(theta)) < .0002f)
	{
		SilkVec3 a = silk_geometry_sample_saddle_rail(theta + d, 1, silk_geometry_calculate_cut_height(theta + d));
		SilkVec3 b = silk_geometry_sample_saddle_rail(theta - d, 1, silk_geometry_calculate_cut_height(theta - d));
		along = silk_geometry_subtract_vec3(a, b);
	}
	else
	{
		SilkVec3 a = silk_geometry_sample_saddle_rail(theta, y - d * front, 1);
		SilkVec3 b = silk_geometry_sample_saddle_rail(theta, y + d * front, 1);
		along = silk_geometry_subtract_vec3(a, b);
	}
	{
		float len = hypotf(along.y, along.z);
		if (len < 1.0e-8f)
		{
			*ny = 0.0f;
			*nz = 1.0f;
		}
		else
		{
			*ny = along.z / len;
			*nz = -along.y / len;
		}
	}
}
static SilkVec3 silk_geometry_sample_tights_support(float theta, int side, float y)
{
	const float d = .002f;
	SilkVec3 p = silk_geometry_sample_tights_form(theta, side, y);
	SilkVec3 across = silk_geometry_subtract_vec3(silk_geometry_sample_tights_form(theta + d, side, y),
												  silk_geometry_sample_tights_form(theta - d, side, y));
	SilkVec3 up = silk_geometry_subtract_vec3(silk_geometry_sample_tights_form(theta, side, y + d),
											  silk_geometry_sample_tights_form(theta, side, y - d));
	SilkVec3 n = silk_geometry_cross_vec3(across, up);
	const float welded_height = ceilf(3.42f / SILK_GEOMETRY_TORSO_HEIGHT * (float)SILK_STOCKING_GRID_V) *
								SILK_GEOMETRY_TORSO_HEIGHT / (float)SILK_STOCKING_GRID_V;
	n.x *= -(float)side;
	n.y *= -(float)side;
	n.z *= -(float)side;
	float medial = -cosf(theta), ax = fabsf(p.x), cut = silk_geometry_calculate_cut_height(theta), ny, nz;
	float seam =
		silk_geometry_smoothstep(.48f, SILK_GEOMETRY_SQRT_HALF, medial) * silk_geometry_smoothstep(cut - .10f, cut, y);
	if (seam > 0.0f && y < welded_height + 0.05f)
	{
		silk_geometry_calculate_saddle_normal(theta, y, &ny, &nz);
		n = silk_geometry_make_vec3(n.x * (1.0f - .87f * seam),
									n.y * (1.0f - .87f * seam) + ny * .87f * seam,
									n.z * (1.0f - .87f * seam) + nz * .87f * seam);
	}
	n.x *= silk_geometry_smoothstep(.0001f, .073f, ax);
	silk_geometry_normalize_vec3(&n);
	{
		float anterior = silk_geometry_smoothstep(.06f, .29f, p.z) * (1.0f - silk_geometry_smoothstep(.46f, .68f, ax)) *
						 silk_geometry_smoothstep(2.97f, 3.17f, p.y);
		float over = silk_geometry_smoothstep(-.16f, .012f, y - cut) *
					 (1.0f - silk_geometry_smoothstep(-.020f, .075f, y - silk_geometry_calculate_brief_waist(theta)));
		n = silk_geometry_make_vec3(n.x * (1.0f - .82f * anterior),
									n.y * (1.0f - .82f * anterior),
									n.z * (1.0f - .82f * anterior) + .82f * anterior);
		silk_geometry_normalize_vec3(&n);
		p.x += n.x * (.004f + .019f * over);
		p.y += n.y * (.004f + .019f * over);
		p.z += n.z * (.004f + .019f * over);
		p.z += anterior * silk_geometry_calculate_inguinal_recess(p.x, p.y) -
			   over * .039f * silk_geometry_gaussian_weight(p.x, 0.0f, .13f) *
				   silk_geometry_gaussian_weight(p.y, 3.48f, .30f) * silk_geometry_smoothstep(.17f, .43f, -p.z);
	}
	return p;
}
static SilkVec3 silk_geometry_sample_tights_point(float u, float v, int side)
{
	float theta = silk_geometry_calculate_leg_azimuth(u, side);
	float h = v * SILK_GEOMETRY_TORSO_HEIGHT;
	float y = silk_geometry_calculate_rise_height(
		silk_geometry_calculate_course_height(h, silk_geometry_calculate_course_offset(theta)));
	if (y < 2.94f)
		return silk_geometry_sample_leg_point(u, y / SILK_GEOMETRY_TORSO_HEIGHT, side, .004f);
	return silk_geometry_sample_tights_support(theta, side, y);
}
typedef struct SilkSaddleSection
{
	SilkVec3 a, b;
	float ny, nz, bow, relief, width;
} SilkSaddleSection;
static SilkSaddleSection silk_geometry_sample_saddle_section(float theta, float y)
{
	SilkSaddleSection s;
	float ny, nz, d = .001f, u = .5f + atan2f(cosf(theta), sinf(theta)) / (2.0f * SILK_GEOMETRY_PI_F);
	SilkVec3 across, up, n;
	silk_geometry_calculate_saddle_normal(theta, y, &ny, &nz);
	s.a = silk_geometry_sample_saddle_rail(theta, -1, y);
	s.b = silk_geometry_sample_saddle_rail(theta, 1, y);
	s.width = s.b.x - s.a.x;
	across =
		silk_geometry_subtract_vec3(silk_geometry_sample_leg_point(u + d, y / SILK_GEOMETRY_TORSO_HEIGHT, 1, 0.0f),
									silk_geometry_sample_leg_point(u - d, y / SILK_GEOMETRY_TORSO_HEIGHT, 1, 0.0f));
	up = silk_geometry_subtract_vec3(silk_geometry_sample_leg_point(u, (y + d) / SILK_GEOMETRY_TORSO_HEIGHT, 1, 0.0f),
									 silk_geometry_sample_leg_point(u, (y - d) / SILK_GEOMETRY_TORSO_HEIGHT, 1, 0.0f));
	n = silk_geometry_cross_vec3(across, up);
	silk_geometry_normalize_vec3(&n);
	{
		float slope = n.x / fmaxf(.20f, n.y * ny + n.z * nz);
		float limit = .62f + (.24f - .62f) * silk_geometry_smoothstep(-.58f, .48f, nz) +
					  .56f * silk_geometry_gaussian_weight(nz, 0.0f, .43f);
		s.bow = .25f * s.width * limit * tanhf(slope / limit);
	}
	s.ny = ny;
	s.nz = nz;
	s.relief = .008f * silk_geometry_smoothstep(.022f, .087f, s.width) *
			   silk_geometry_smoothstep(-.17f, -.030f, s.a.z) * (1.0f - silk_geometry_smoothstep(3.29f, 3.51f, s.a.y));
	return s;
}

static int silk_geometry_build_saddle_sections(SilkSaddleSection *sections)
{
	const uint32_t saddle_start_row =
		(uint32_t)floorf(3.18f / SILK_GEOMETRY_TORSO_HEIGHT * (float)SILK_STOCKING_GRID_V + .5f);
	const uint32_t saddle_end_row = (uint32_t)ceilf(3.42f / SILK_GEOMETRY_TORSO_HEIGHT * (float)SILK_STOCKING_GRID_V);
	const uint32_t saddle_intervals = SILK_STOCKING_GRID_U / 4u;
	uint32_t row = 0u, j;

	if (sections == NULL || saddle_end_row <= saddle_start_row ||
		2u * (saddle_end_row - saddle_start_row) + saddle_intervals != SILK_PELVIC_SADDLE_GRID_V)
		return 0;

	for (j = saddle_end_row; j > saddle_start_row; j--)
	{
		const float theta = 0.75f * SILK_GEOMETRY_PI_F;
		const float y =
			silk_geometry_calculate_course_height((float)j * SILK_GEOMETRY_TORSO_HEIGHT / (float)SILK_STOCKING_GRID_V,
												  silk_geometry_calculate_course_offset(theta));
		sections[row++] = silk_geometry_sample_saddle_section(theta, y);
	}
	for (j = 0u; j <= saddle_intervals; j++)
	{
		const float f = (float)j / (float)saddle_intervals;
		const float theta = 0.75f * SILK_GEOMETRY_PI_F + 0.5f * SILK_GEOMETRY_PI_F * f;
		sections[row++] = silk_geometry_sample_saddle_section(theta, silk_geometry_calculate_cut_height(theta));
	}
	for (j = saddle_start_row + 1u; j <= saddle_end_row; j++)
	{
		const float theta = -0.75f * SILK_GEOMETRY_PI_F;
		const float y =
			silk_geometry_calculate_course_height((float)j * SILK_GEOMETRY_TORSO_HEIGHT / (float)SILK_STOCKING_GRID_V,
												  silk_geometry_calculate_course_offset(theta));
		sections[row++] = silk_geometry_sample_saddle_section(theta, y);
	}
	return row == SILK_PELVIC_SADDLE_GRID_V + 1u;
}

typedef struct SilkPelvicSaddleContext
{
	const SilkSaddleSection *sections;
} SilkPelvicSaddleContext;

static SilkVec3 silk_geometry_sample_pelvic_saddle_point(void *opaque, float u, float v)
{
	const SilkPelvicSaddleContext *context = (SilkPelvicSaddleContext *)opaque;
	const uint32_t row = (uint32_t)floorf(v * (float)SILK_PELVIC_SADDLE_GRID_V + .5f);
	const SilkSaddleSection *section = &context->sections[row];
	const float arch = 4.0f * u * (1.0f - u);
	const float x = (u - .5f) * section->width;
	const float lift = arch * (section->bow - section->relief * arch * silk_geometry_gaussian_weight(x, 0.0f, .029f));
	return silk_geometry_make_vec3(section->a.x + (section->b.x - section->a.x) * u,
								   section->a.y + (section->b.y - section->a.y) * u + section->ny * lift,
								   section->a.z + (section->b.z - section->a.z) * u + section->nz * lift);
}

static void silk_geometry_set_particle(SilkParticle *p, SilkVec3 v)
{
	p->position[0] = p->rest[0] = v.x;
	p->position[1] = p->rest[1] = v.y;
	p->position[2] = p->rest[2] = v.z;
	p->position[3] = p->rest[3] = 1.0f;
	p->velocity[0] = p->velocity[1] = p->velocity[2] = p->velocity[3] = 0.0f;
}

typedef struct SilkStockingRiseStation
{
	uint32_t edge;
	float u;
	float v;
	SilkSaddleSection section;
} SilkStockingRiseStation;

static int silk_geometry_append_stocking_rise_station(SilkStockingRiseStation *stations,
													  uint32_t *station_count,
													  uint32_t station_capacity,
													  uint32_t leg_base,
													  int side,
													  uint32_t row,
													  float theta)
{
	const uint32_t cols = SILK_STOCKING_GRID_U + 1u;
	float u;
	uint32_t column;
	float course_height;

	if (stations == NULL || station_count == NULL || *station_count >= station_capacity || row > SILK_STOCKING_GRID_V)
		return 0;

	u = 0.5f + atan2f((float)side * cosf(theta), sinf(theta)) / (2.0f * SILK_GEOMETRY_PI_F);
	column = (uint32_t)floorf(u * (float)SILK_STOCKING_GRID_U + 0.5f);
	if (column > SILK_STOCKING_GRID_U)
		column = SILK_STOCKING_GRID_U;

	course_height =
		silk_geometry_calculate_course_height((float)row * SILK_GEOMETRY_TORSO_HEIGHT / (float)SILK_STOCKING_GRID_V,
											  silk_geometry_calculate_course_offset(silk_geometry_calculate_leg_azimuth(
												  (float)column / (float)SILK_STOCKING_GRID_U, side)));
	stations[*station_count].edge = leg_base + row * cols + column;
	stations[*station_count].u = (float)column / (float)SILK_STOCKING_GRID_U;
	stations[*station_count].v = (float)row / (float)SILK_STOCKING_GRID_V;
	stations[*station_count].section =
		silk_geometry_sample_saddle_section(theta, silk_geometry_calculate_rise_height(course_height));
	++(*station_count);
	return 1;
}

static int silk_geometry_append_stocking_rise_bands(SilkSceneData *scene,
													uint32_t leg_base,
													int side,
													uint32_t saddle_start,
													uint32_t saddle_end,
													uint32_t *index_cursor,
													uint32_t index_capacity)
{
	const uint32_t cols = SILK_STOCKING_GRID_U + 1u;
	const uint32_t station_capacity = SILK_PELVIC_SADDLE_GRID_V + 1u;
	const uint32_t saddle_intervals = SILK_STOCKING_GRID_U / 4u;
	const uint32_t spare_columns = saddle_intervals - 1u;
	SilkStockingRiseStation stations[SILK_PELVIC_SADDLE_GRID_V + 1u];
	uint32_t previous[SILK_PELVIC_SADDLE_GRID_V + 1u];
	uint32_t current[SILK_PELVIC_SADDLE_GRID_V + 1u];
	uint32_t station_count = 0u, slot = 0u, j, band;

	if (scene == NULL || scene->particles == NULL || scene->stock_uv == NULL || scene->stock_indices == NULL ||
		index_cursor == NULL || spare_columns == 0u || saddle_end <= saddle_start)
		return 0;

	for (j = saddle_end; j > saddle_start; --j)
	{
		if (!silk_geometry_append_stocking_rise_station(
				stations, &station_count, station_capacity, leg_base, side, j, SILK_GEOMETRY_SADDLE_ANGLE))
			return 0;
	}
	for (j = 0u; j <= saddle_intervals; ++j)
	{
		const float f = (float)j / (float)saddle_intervals;
		const float theta =
			SILK_GEOMETRY_SADDLE_ANGLE + (2.0f * SILK_GEOMETRY_PI_F - 2.0f * SILK_GEOMETRY_SADDLE_ANGLE) * f;

		if (!silk_geometry_append_stocking_rise_station(
				stations, &station_count, station_capacity, leg_base, side, saddle_start, theta))
			return 0;
	}
	for (j = saddle_start + 1u; j <= saddle_end; ++j)
	{
		if (!silk_geometry_append_stocking_rise_station(
				stations, &station_count, station_capacity, leg_base, side, j, -SILK_GEOMETRY_SADDLE_ANGLE))
			return 0;
	}
	if (station_count != station_capacity)
		return 0;

	for (j = 0u; j < station_count; ++j)
		previous[j] = stations[j].edge;

	{
		const uint32_t front_column = (uint32_t)floorf(stations[0].u * (float)SILK_STOCKING_GRID_U + 0.5f);
		const uint32_t slot_count = SILK_STOCKING_RISE_BAND_COUNT * station_count;
		const uint32_t last_row = saddle_start + 1u + (slot_count - 1u) / spare_columns;

		if (last_row > SILK_STOCKING_GRID_V)
			return 0;

		for (band = 1u; band <= SILK_STOCKING_RISE_BAND_COUNT; ++band)
		{
			const float f = (float)band / (float)SILK_STOCKING_RISE_BAND_COUNT;

			for (j = 0u; j < station_count; ++j)
			{
				const SilkStockingRiseStation *station = &stations[j];
				const uint32_t band_row = saddle_start + 1u + slot / spare_columns;
				const int32_t column = (int32_t)front_column - (int32_t)side * (int32_t)(1u + slot % spare_columns);
				const float seam_u = stations[0].u + (stations[station_count - 1u].u - stations[0].u) *
														 ((float)j / (float)(station_count - 1u));
				const float bend = 0.20f * station->section.bow * f * (2.0f - f);
				uint32_t id;
				SilkVec3 point;

				if (column < 0 || column > (int32_t)SILK_STOCKING_GRID_U || band_row > SILK_STOCKING_GRID_V)
					return 0;
				id = leg_base + band_row * cols + (uint32_t)column;
				if (id >= scene->stock_vertex_count)
					return 0;

				point = silk_geometry_make_vec3(scene->particles[station->edge].rest[0],
												scene->particles[station->edge].rest[1],
												scene->particles[station->edge].rest[2]);
				point.x *= 1.0f - f;
				point.y += station->section.ny * bend;
				point.z += station->section.nz * bend;
				silk_geometry_set_particle(&scene->particles[id], point);
				scene->stock_uv[2u * id] = station->u + (seam_u - station->u) * f;
				scene->stock_uv[2u * id + 1u] = station->v + (1.0f - station->v) * f;
				current[j] = id;

				if (j > 0u)
				{
					const uint32_t a = previous[j - 1u];
					const uint32_t b = previous[j];
					const uint32_t c = current[j - 1u];
					const uint32_t d = current[j];

					if (*index_cursor > index_capacity || index_capacity - *index_cursor < 6u)
						return 0;
					if (side > 0)
					{
						scene->stock_indices[(*index_cursor)++] = a;
						scene->stock_indices[(*index_cursor)++] = c;
						scene->stock_indices[(*index_cursor)++] = b;
						scene->stock_indices[(*index_cursor)++] = b;
						scene->stock_indices[(*index_cursor)++] = c;
						scene->stock_indices[(*index_cursor)++] = d;
					}
					else
					{
						scene->stock_indices[(*index_cursor)++] = a;
						scene->stock_indices[(*index_cursor)++] = b;
						scene->stock_indices[(*index_cursor)++] = c;
						scene->stock_indices[(*index_cursor)++] = b;
						scene->stock_indices[(*index_cursor)++] = d;
						scene->stock_indices[(*index_cursor)++] = c;
					}
				}
				++slot;
			}
			memcpy(previous, current, (size_t)station_count * sizeof(*previous));
		}
	}
	return 1;
}
static float silk_geometry_calculate_abdomen_azimuth(float u)
{
	float signed_u = u * 2.0f - 1.0f, absolute = fabsf(signed_u);
	float angle =
		absolute < .32f ? absolute / .32f * .26f : .26f + (absolute - .32f) / .68f * (SILK_GEOMETRY_PI_F - .26f);
	return copysignf(angle, signed_u);
}
static SilkVec3 silk_geometry_sample_abdomen_point(float u, float v)
{
	float angle = silk_geometry_calculate_abdomen_azimuth(u), sn = sinf(angle), cs = cosf(angle), y;
	float width, front, back, x, pz, dy, dx, front_weight, relief, ax, rise, belly;
	float rectus, midline, tendinous, oblique, furrow, abdominal_plane, pocket_width;
	float hollow, lid_y, hood, lower_fold;
	if (v < .23f)
		y = SILK_GEOMETRY_LOWER_ABDOMEN_Y +
			(SILK_GEOMETRY_NAVEL_HEIGHT - .095f - SILK_GEOMETRY_LOWER_ABDOMEN_Y) * (v / .23f);
	else if (v < .64f)
		y = (SILK_GEOMETRY_NAVEL_HEIGHT - .095f) +
			(SILK_GEOMETRY_NAVEL_HEIGHT + .115f - (SILK_GEOMETRY_NAVEL_HEIGHT - .095f)) * ((v - .23f) / .41f);
	else
		y = (SILK_GEOMETRY_NAVEL_HEIGHT + .115f) +
			(SILK_GEOMETRY_TORSO_MESH_TOP - (SILK_GEOMETRY_NAVEL_HEIGHT + .115f)) * ((v - .64f) / .36f);
	silk_geometry_sample_torso_section(y, &width, &front, &back);
	x = width * sn;
	pz = .5f * ((front + back) + (front - back) * cs);
	dy = y - SILK_GEOMETRY_NAVEL_HEIGHT;
	dx = x - .085f * dy;
	front_weight = silk_geometry_smoothstep(.06f, .89f, cs);
	relief = silk_geometry_smoothstep(SILK_GEOMETRY_LOWER_ABDOMEN_Y, SILK_GEOMETRY_NAVEL_HEIGHT + .06f, y);
	ax = fabsf(x);
	rise = silk_geometry_smoothstep(-.115f, .755f, dy);
	belly = silk_geometry_gaussian_weight(dy, .315f, .48f);
	rectus = .025f * silk_geometry_gaussian_weight(ax, .12f + .052f * rise, .125f + .030f * rise) * belly;
	midline = .0065f * silk_geometry_gaussian_weight(x, .004f * sinf(5.0f * y), .043f) *
			  silk_geometry_gaussian_weight(dy, .365f, .37f);
	tendinous = .007f * silk_geometry_gaussian_weight(dy, .475f + .13f * ax, .040f) *
				silk_geometry_gaussian_weight(ax, .16f, .12f);
	oblique = .021f * silk_geometry_gaussian_weight(ax, .34f + .12f * rise, .128f) *
			  silk_geometry_gaussian_weight(dy, .275f, .39f);
	furrow = .009f * silk_geometry_gaussian_weight(ax, .265f + .074f * rise, .060f) *
			 silk_geometry_gaussian_weight(dy, .325f, .35f);
	abdominal_plane =
		.016f * silk_geometry_gaussian_weight(dy, .025f, .29f) * silk_geometry_gaussian_weight(x, 0, .28f) + rectus -
		midline - tendinous + oblique - furrow;
	pocket_width = .015f + .008f * silk_geometry_smoothstep(-.026f, .021f, dy);
	hollow = .026f * silk_geometry_gaussian_weight(dx, 0, .032f) * silk_geometry_gaussian_weight(dy, 0, .049f) +
			 .023f * silk_geometry_gaussian_weight(dx, 0, pocket_width) * expf(-powf((dy - .005f) / .029f, 4.0f));
	lid_y = .026f - .009f * (dx / .030f) * (dx / .030f) + .07f * dx;
	hood = .010f * silk_geometry_gaussian_weight(dx, .001f, .031f) * silk_geometry_gaussian_weight(dy, lid_y, .0085f);
	lower_fold =
		.010f * silk_geometry_gaussian_weight(dx, -.002f, .012f) * silk_geometry_gaussian_weight(dy, -.014f, .014f);
	return silk_geometry_make_vec3(x, y, pz + front_weight * (relief * abdominal_plane - hollow + hood + lower_fold));
}
static SilkVec3 silk_geometry_sample_body_point(void *opaque, float u, float v)
{
	SilkPointContext *ctx = (SilkPointContext *)opaque;
	if (ctx->kind == 0)
	{
		const float theta = silk_geometry_calculate_leg_azimuth(u, ctx->side);
		const float height = silk_geometry_calculate_course_height(v * SILK_GEOMETRY_TORSO_HEIGHT,
																   silk_geometry_calculate_course_offset(theta));
		return silk_geometry_sample_leg_point(u, height / SILK_GEOMETRY_TORSO_HEIGHT, ctx->side, 0.0f);
	}
	if (ctx->kind == 1)
	{
		float start = (u - .5f) * 2.0f * SILK_GEOMETRY_PI_F;
		float finish = silk_geometry_calculate_abdomen_azimuth(u);
		float a = start + (finish - start) * v;
		float y = SILK_GEOMETRY_TORSO_HEIGHT + (SILK_GEOMETRY_LOWER_ABDOMEN_Y - SILK_GEOMETRY_TORSO_HEIGHT) * v;
		return silk_geometry_sample_pelvic_surface(y, sinf(a), cosf(a));
	}
	return silk_geometry_sample_abdomen_point(u, v);
}
#define SILK_GEOMETRY_SKIRT_HULL_Y 144u
#define SILK_GEOMETRY_SKIRT_HULL_A 128u
#define SILK_GEOMETRY_SKIRT_MIN_Y 2.39f
#define SILK_GEOMETRY_SKIRT_MAX_Y 4.39f
typedef struct SilkSkirtContext
{
	float *radii, *hanging;
} SilkSkirtContext;
static float silk_geometry_calculate_waist_fit(float y)
{
	return silk_geometry_smoothstep(3.626f, 3.875f, y);
}
static float silk_geometry_sample_skirt_field(const float *field, float x, float y, float z)
{
	const float center_z = -.048f;
	float fy = silk_geometry_clamp_float((y - SILK_GEOMETRY_SKIRT_MIN_Y) /
											 (SILK_GEOMETRY_SKIRT_MAX_Y - SILK_GEOMETRY_SKIRT_MIN_Y) *
											 (float)SILK_GEOMETRY_SKIRT_HULL_Y,
										 0.0f,
										 (float)SILK_GEOMETRY_SKIRT_HULL_Y - .0001f);
	float az = atan2f(x, z - center_z) / (2.0f * SILK_GEOMETRY_PI_F);
	float fa = (az - floorf(az)) * (float)SILK_GEOMETRY_SKIRT_HULL_A;
	unsigned j = (unsigned)floorf(fy), i = (unsigned)floorf(fa);
	float u = fa - (float)i, v = fy - (float)j;
	unsigned o = j * (SILK_GEOMETRY_SKIRT_HULL_A + 1u) + i, k = o + SILK_GEOMETRY_SKIRT_HULL_A + 1u;
	float lo = field[o] + (field[o + 1u] - field[o]) * u;
	float hi = field[k] + (field[k + 1u] - field[k]) * u;
	return lo + (hi - lo) * v;
}

static void silk_geometry_accumulate_skirt_liner_triangle(float *liners,
														  const float *sine,
														  const float *cosine,
														  const SilkVec3 points[3])
{
	const uint32_t stride = SILK_GEOMETRY_SKIRT_HULL_A + 1u;
	const float dy = (SILK_GEOMETRY_SKIRT_MAX_Y - SILK_GEOMETRY_SKIRT_MIN_Y) / (float)SILK_GEOMETRY_SKIRT_HULL_Y;
	float heights[3], min_height, max_height, low;
	uint32_t edge, first_row, last_row, row;

	for (edge = 0u; edge < 3u; edge++)
		heights[edge] = points[edge].y;
	min_height = fminf(heights[0], fminf(heights[1], heights[2]));
	max_height = fmaxf(heights[0], fmaxf(heights[1], heights[2]));
	low = fmaxf(3.45f, min_height);
	if (max_height <= low || max_height < SILK_GEOMETRY_SKIRT_MIN_Y)
		return;

	first_row = (uint32_t)fmaxf(0.0f, ceilf((low - SILK_GEOMETRY_SKIRT_MIN_Y) / dy));
	last_row =
		(uint32_t)fminf((float)SILK_GEOMETRY_SKIRT_HULL_Y, floorf((max_height - SILK_GEOMETRY_SKIRT_MIN_Y) / dy));
	if (first_row > last_row || first_row > SILK_GEOMETRY_SKIRT_HULL_Y)
		return;

	for (row = first_row; row <= last_row; row++)
	{
		SilkVec3 section[2];
		uint32_t section_count = 0u;
		const float y = SILK_GEOMETRY_SKIRT_MIN_Y + dy * (float)row;

		for (edge = 0u; edge < 3u; edge++)
		{
			const uint32_t next = (edge + 1u) % 3u;
			float t;
			if ((heights[edge] > y) == (heights[next] > y))
				continue;
			t = (y - heights[edge]) / (heights[next] - heights[edge]);
			section[section_count].x = points[edge].x + (points[next].x - points[edge].x) * t;
			section[section_count].z = points[edge].z + (points[next].z - points[edge].z) * t;
			section_count++;
		}
		if (section_count != 2u)
			continue;
		{
			const float x = section[0].x, z = section[0].z + .048f;
			const float qx = section[1].x, qz = section[1].z + .048f;
			const float dx = qx - x, dz = qz - z, cross = x * dz - z * dx;
			const float angle = atan2f(x, z) * (float)SILK_GEOMETRY_SKIRT_HULL_A / (2.0f * SILK_GEOMETRY_PI_F);
			const float end = angle + atan2f(-cross, x * qx + z * qz) * (float)SILK_GEOMETRY_SKIRT_HULL_A /
										  (2.0f * SILK_GEOMETRY_PI_F);
			const int first_column = (int)ceilf(fminf(angle, end));
			const int last_column = (int)floorf(fmaxf(angle, end));
			int column;
			for (column = first_column; column <= last_column; column++)
			{
				const uint32_t azimuth_index =
					(uint32_t)((column + (int)SILK_GEOMETRY_SKIRT_HULL_A) % (int)SILK_GEOMETRY_SKIRT_HULL_A);
				const float determinant = sine[azimuth_index] * dz - cosine[azimuth_index] * dx;
				if (fabsf(determinant) > 1.0e-9f)
				{
					const uint32_t index = row * stride + azimuth_index;
					liners[index] = fmaxf(liners[index], cross / determinant);
				}
			}
		}
	}
}

static int
silk_geometry_build_skirt_liners(float *liners, const SilkSceneData *scene, const float *sine, const float *cosine)
{
	const uint32_t stride = SILK_GEOMETRY_SKIRT_HULL_A + 1u;
	uint32_t triangle_index, row;

	if (liners == NULL || scene == NULL || scene->particles == NULL || scene->stock_indices == NULL ||
		scene->briefs.vertices == NULL || scene->briefs.indices == NULL)
		return 0;

	for (triangle_index = 0u; triangle_index + 2u < scene->stock_index_count; triangle_index += 3u)
	{
		const uint32_t a = scene->stock_indices[triangle_index];
		const uint32_t b = scene->stock_indices[triangle_index + 1u];
		const uint32_t c = scene->stock_indices[triangle_index + 2u];
		SilkVec3 points[3];

		if (a >= scene->stock_vertex_count || b >= scene->stock_vertex_count || c >= scene->stock_vertex_count)
			continue;
		points[0] = silk_geometry_make_vec3(
			scene->particles[a].rest[0], scene->particles[a].rest[1], scene->particles[a].rest[2]);
		points[1] = silk_geometry_make_vec3(
			scene->particles[b].rest[0], scene->particles[b].rest[1], scene->particles[b].rest[2]);
		points[2] = silk_geometry_make_vec3(
			scene->particles[c].rest[0], scene->particles[c].rest[1], scene->particles[c].rest[2]);
		silk_geometry_accumulate_skirt_liner_triangle(liners, sine, cosine, points);
	}

	for (triangle_index = 0u; triangle_index + 2u < scene->briefs.index_count; triangle_index += 3u)
	{
		const uint32_t a = scene->briefs.indices[triangle_index];
		const uint32_t b = scene->briefs.indices[triangle_index + 1u];
		const uint32_t c = scene->briefs.indices[triangle_index + 2u];
		SilkVec3 points[3];

		if (a >= scene->briefs.vertex_count || b >= scene->briefs.vertex_count || c >= scene->briefs.vertex_count)
			continue;
		points[0] = silk_geometry_make_vec3(scene->briefs.vertices[a].position[0],
											scene->briefs.vertices[a].position[1],
											scene->briefs.vertices[a].position[2]);
		points[1] = silk_geometry_make_vec3(scene->briefs.vertices[b].position[0],
											scene->briefs.vertices[b].position[1],
											scene->briefs.vertices[b].position[2]);
		points[2] = silk_geometry_make_vec3(scene->briefs.vertices[c].position[0],
											scene->briefs.vertices[c].position[1],
											scene->briefs.vertices[c].position[2]);
		silk_geometry_accumulate_skirt_liner_triangle(liners, sine, cosine, points);
	}

	for (row = 0u; row <= SILK_GEOMETRY_SKIRT_HULL_Y; row++)
		liners[row * stride + SILK_GEOMETRY_SKIRT_HULL_A] = liners[row * stride];
	return 1;
}

static void silk_geometry_build_skirt_hull(SilkSkirtContext *ctx, const SilkSceneData *scene)
{
	const unsigned stride = SILK_GEOMETRY_SKIRT_HULL_A + 1u;
	SilkVec3 rings[2u][SILK_GEOMETRY_SKIRT_HULL_A];
	float supports[SILK_GEOMETRY_SKIRT_HULL_A], sn[SILK_GEOMETRY_SKIRT_HULL_A], cs[SILK_GEOMETRY_SKIRT_HULL_A];
	float *liners;
	unsigned j, a, k, i;
	float dy = (SILK_GEOMETRY_SKIRT_MAX_Y - SILK_GEOMETRY_SKIRT_MIN_Y) / (float)SILK_GEOMETRY_SKIRT_HULL_Y;
	ctx->radii = (float *)calloc((SILK_GEOMETRY_SKIRT_HULL_Y + 1u) * stride, sizeof(float));
	ctx->hanging = (float *)calloc((SILK_GEOMETRY_SKIRT_HULL_Y + 1u) * stride, sizeof(float));
	liners = (float *)calloc((SILK_GEOMETRY_SKIRT_HULL_Y + 1u) * stride, sizeof(float));
	if (!ctx->radii || !ctx->hanging || !liners)
	{
		SILK_DEBUG_LOG_A("Silk geometry: skirt collision-hull allocation failed.\n");
		free(ctx->radii);
		free(ctx->hanging);
		free(liners);
		ctx->radii = NULL;
		ctx->hanging = NULL;
		return;
	}
	for (a = 0; a < SILK_GEOMETRY_SKIRT_HULL_A; a++)
	{
		float angle = (float)a / (float)SILK_GEOMETRY_SKIRT_HULL_A * 2.0f * SILK_GEOMETRY_PI_F;
		sn[a] = sinf(angle);
		cs[a] = cosf(angle);
	}
	if (!silk_geometry_build_skirt_liners(liners, scene, sn, cs))
	{
		SILK_DEBUG_LOG_A("Silk geometry: unable to build stocking collision liner.\n");
		free(ctx->radii);
		free(ctx->hanging);
		free(liners);
		ctx->radii = NULL;
		ctx->hanging = NULL;
		return;
	}
	for (j = 0; j <= SILK_GEOMETRY_SKIRT_HULL_Y; j++)
	{
		float y = SILK_GEOMETRY_SKIRT_MIN_Y + dy * (float)j;
		unsigned ring_count;
		if (y <= SILK_GEOMETRY_TORSO_HEIGHT)
		{
			int side, leg = 0;
			ring_count = 2u;
			for (side = -1; side <= 1; side += 2, leg++)
			{
				for (a = 0; a < SILK_GEOMETRY_SKIRT_HULL_A; a++)
				{
					float u = (float)a / (float)SILK_GEOMETRY_SKIRT_HULL_A;
					float h = silk_geometry_clamp_float(
						y - silk_geometry_calculate_stance_height(y, side), 0.0f, SILK_GEOMETRY_TORSO_HEIGHT);
					unsigned iter;
					for (iter = 0; iter < 6u; iter++)
					{
						SilkVec3 p = silk_geometry_sample_leg_point(u, h / SILK_GEOMETRY_TORSO_HEIGHT, side, .006f);
						if (fabsf(y - p.y) < .0001f)
						{
							rings[leg][a] = p;
							break;
						}
						h = silk_geometry_clamp_float(h + y - p.y, 0.0f, SILK_GEOMETRY_TORSO_HEIGHT);
						if (iter == 5u)
							rings[leg][a] = p;
					}
				}
			}
		}
		else
		{
			ring_count = 1u;
			for (a = 0; a < SILK_GEOMETRY_SKIRT_HULL_A; a++)
				rings[0][a] = silk_geometry_sample_pelvic_surface(y, sn[a], cs[a]);
		}
		for (k = 0; k < SILK_GEOMETRY_SKIRT_HULL_A; k++)
		{
			float best = -1.0e20f;
			for (i = 0; i < ring_count; i++)
			{
				unsigned edge;
				for (edge = 0; edge < SILK_GEOMETRY_SKIRT_HULL_A; edge++)
				{
					SilkVec3 p = rings[i][edge];
					float q = sn[k] * p.x + cs[k] * (p.z + .048f);
					if (q > best)
						best = q;
				}
			}
			supports[k] = best;
		}
		for (a = 0; a < SILK_GEOMETRY_SKIRT_HULL_A; a++)
		{
			float hull = 1.0e20f, surface = 0.0f;
			for (k = 0; k < SILK_GEOMETRY_SKIRT_HULL_A; k++)
			{
				float dot = sn[a] * sn[k] + cs[a] * cs[k];
				if (dot > .05f)
					hull = fminf(hull, supports[k] / dot);
			}
			/* Retain the exact body section inside its convex support hull. */
			for (i = 0; i < ring_count; i++)
			{
				unsigned edge;
				for (edge = 0; edge < SILK_GEOMETRY_SKIRT_HULL_A; edge++)
				{
					SilkVec3 p = rings[i][edge], q = rings[i][(edge + 1u) % SILK_GEOMETRY_SKIRT_HULL_A];
					float px = p.x, pz = p.z + .048f, dx = q.x - p.x, dz = q.z - p.z;
					float det = sn[a] * dz - cs[a] * dx;
					if (fabsf(det) > 1.0e-8f)
					{
						float t = (px * cs[a] - pz * sn[a]) / det;
						if (t >= 0.0f && t <= 1.0f)
							surface = fmaxf(surface, (px * dz - pz * dx) / det);
					}
				}
			}
			{
				float bridge = .046f * fmaxf(-cs[a], 0.0f) * silk_geometry_smoothstep(3.01f, 3.31f, y) *
							   (1.0f - silk_geometry_smoothstep(3.77f, 4.18f, y));
				float padding = .012f - .011f * silk_geometry_calculate_waist_fit(y);
				ctx->radii[j * stride + a] = fmaxf(fmaxf(surface, hull - bridge), liners[j * stride + a]) + padding;
			}
		}
		ctx->radii[j * stride + SILK_GEOMETRY_SKIRT_HULL_A] = ctx->radii[j * stride];
	}
	memcpy(ctx->hanging, ctx->radii, (SILK_GEOMETRY_SKIRT_HULL_Y + 1u) * stride * sizeof(float));
	for (j = SILK_GEOMETRY_SKIRT_HULL_Y; j > 0u; j--)
	{
		unsigned row = j - 1u;
		for (a = 0; a < SILK_GEOMETRY_SKIRT_HULL_A; a++)
		{
			unsigned id = row * stride + a;
			float slope = .052f + .036f * fabsf(sn[a]);
			ctx->hanging[id] = fmaxf(ctx->radii[id], ctx->hanging[id + stride] + slope * dy);
		}
		ctx->hanging[row * stride + SILK_GEOMETRY_SKIRT_HULL_A] = ctx->hanging[row * stride];
	}
	free(liners);
}
float silk_geometry_calculate_waist_radius(float y, float nx, float nz)
{
	float width, front, back, depth, offset, a, b, disc;
	silk_geometry_sample_torso_section(y, &width, &front, &back);
	depth = .5f * (front - back);
	offset = -.048f - .5f * (front + back);
	a = (nx / width) * (nx / width) + (nz / depth) * (nz / depth);
	b = nz * offset / (depth * depth);
	disc = b * b + a * (1.0f - (offset / depth) * (offset / depth));
	return (-b + sqrtf(fmaxf(0.0f, disc))) / a;
}
static float silk_geometry_calculate_waist_support(const SilkSkirtContext *ctx, float y, float nx, float nz)
{
	float skin = silk_geometry_calculate_waist_radius(y, nx, nz);
	float layers = silk_geometry_sample_skirt_field(ctx->radii, nx, y, -.048f + nz);
	float top = 4.015f;
	return skin + fmaxf(0.0f, layers - skin) * (1.0f - silk_geometry_smoothstep(top + .006f, top + .065f, y));
}
static float silk_geometry_calculate_fitted_waist_radius(const SilkSkirtContext *ctx, float y, float nx, float nz)
{
	float r = silk_geometry_calculate_waist_support(ctx, y, nx, nz), span = .021f;
	float chord = .5f * (silk_geometry_calculate_waist_support(ctx, y - span, nx, nz) +
						 silk_geometry_calculate_waist_support(ctx, y + span, nx, nz));
	return r + silk_geometry_clamp_float((chord - r) * .82f, -.001f, .0028f);
}
static float silk_geometry_sample_fold_pleat(float phase, unsigned column)
{
	static const float folds[][5] = {{0, 0, .035f, 0, 0},
									 {.065f, .061f, .027f, 0, 0},
									 {.14f, .108f, .002f, 0, 0},
									 {.24f, .151f, -.095f, 0, 0},
									 {.30f, .196f, -.109f, 0, 0},
									 {.40f, .29f, -.045f, 0, 0},
									 {.50f, .40f, -.012f, 0, 0},
									 {.67f, .56f, .008f, 0, 0},
									 {.86f, .82f, .021f, 0, 0},
									 {1, 1, .035f, 0, 0}};
	return silk_geometry_sample_curve(folds, (unsigned)(sizeof(folds) / sizeof(folds[0])), phase, column);
}
static SilkVec3 silk_geometry_sample_skirt_point(void *opaque, float u, float v)
{
	SilkSkirtContext *ctx = (SilkSkirtContext *)opaque;
	float sector = fminf(17.0f, floorf(u * 18.0f)), f = u * 18.0f - sector;
	float amount =
		(.99f - .42f * silk_geometry_smoothstep(.36f, 1.0f, v)) * (1.0f - silk_geometry_smoothstep(.82f, 1.0f, v));
	float phase = f + amount * (silk_geometry_sample_fold_pleat(f, 1u) - f);
	float base = (sector + phase) / 18.0f * (2.0f * SILK_GEOMETRY_PI_F), drop = 1.0f - v,
		  layer = (silk_geometry_sample_fold_pleat(f, 2u) + .109f) / .144f;
	float a = base + .130f + .050f * v + .030f * drop * sinf(3.0f * base + .62f) + .017f * drop * cosf(5.0f * base + v);
	float sx = sinf(a), cz = cosf(a),
		  arc = .047f * sinf(3.0f * a + .45f) + .024f * sinf(5.0f * a - 1.1f) + .013f * cosf(8.0f * a);
	float panel_sag =
		-.032f * powf(sinf(SILK_GEOMETRY_PI_F * silk_geometry_clamp_float((f - .29f) / .71f, 0.0f, 1.0f)), 2.0f);
	float hip_curve = sinf(SILK_GEOMETRY_PI_F * v), width = 1.123f - .353f * v - .077f * v * v + .032f * hip_curve;
	float depth = .700f - .272f * v - .071f * v * v + .053f * hip_curve;
	float radius = hypotf(width * sx, depth * cz), nx = width * sx / radius, nz = depth * cz / radius;
	float front = nz / sqrtf(.55f * .55f * nx * nx + nz * nz);
	float waist_top = 4.038f + .066f * (1.0f - front * front) + .023f * (1.0f - front);
	float seam_y = 3.893f + .86f * (waist_top - 4.038f);
	float hem_balance = -.054f + .015f * (1.0f - cz) + .008f * sx * sx;
	float y = 2.978f + (seam_y - 2.978f) * v +
			  powf(drop, 1.35f) * (.56f * arc + .68f * panel_sag + .012f * (1.0f - layer) + hem_balance);
	float support = silk_geometry_sample_skirt_field(ctx->hanging, nx, y, -.048f + nz) + .023f;
	float lip = .128f * amount * (.94f + .06f * sinf(base * 3.0f + .4f));
	float gutter = radius - .099f * amount;
	float valley = .5f * (gutter + support + sqrtf((gutter - support) * (gutter - support) + .035f * .035f));
	float available = radius + .023f * amount - valley;
	float separation = silk_geometry_clamp_float(available, .034f * amount, lip);
	float r = valley + separation * layer;
	float fitted = silk_geometry_calculate_waist_fit(y);
	if (fitted > 0.0f)
		r += (silk_geometry_calculate_fitted_waist_radius(ctx, y, nx, nz) + .006f - r) * fitted;
	return silk_geometry_make_vec3(nx * r, y, -.048f + nz * r);
}
static int silk_geometry_append_mesh(
	SilkMesh *mesh, uint32_t uc, uint32_t vc, SilkGeometryPointCallback point, void *context, int leg_side)
{
	const uint32_t rows = vc + 1u, cols = uc + 1u, count = rows * cols, index_capacity = uc * vc * 6u;
	const uint32_t base = mesh->vertex_count;
	const uint32_t saddle_start_row = (uint32_t)floorf(3.18f / SILK_GEOMETRY_TORSO_HEIGHT * (float)vc + 0.5f);
	SilkVertex *vertices = (SilkVertex *)realloc(mesh->vertices, (size_t)(base + count) * sizeof(SilkVertex));
	uint32_t *indices =
		(uint32_t *)realloc(mesh->indices, (size_t)(mesh->index_count + index_capacity) * sizeof(uint32_t));
	uint32_t i, j, k = 0u;
	if (!vertices || !indices)
	{
		if (vertices)
			mesh->vertices = vertices;
		if (indices)
			mesh->indices = indices;
		return 0;
	}
	mesh->vertices = vertices;
	mesh->indices = indices;
	for (j = 0; j <= vc; j++)
		for (i = 0; i <= uc; i++)
		{
			float u = (float)i / uc, v = (float)j / vc;
			SilkVec3 p = point(context, u, v);
			SilkVertex *o = &mesh->vertices[base + j * cols + i];
			o->position[0] = p.x;
			o->position[1] = p.y;
			o->position[2] = p.z;
			o->normal[0] = o->normal[1] = o->normal[2] = 0;
			o->uv[0] = u;
			o->uv[1] = v;
			o->detail = 0.0f;
		}
	for (j = 0u; j < vc; j++)
		for (i = 0u; i < uc; i++)
		{
			const float chart_angle = (((float)i + 0.5f) / (float)uc - 0.5f) * 2.0f * SILK_GEOMETRY_PI_F;
			uint32_t a, b, *triangle;

			if (leg_side != 0 && j >= saddle_start_row &&
				(float)leg_side * sinf(chart_angle) < -SILK_GEOMETRY_SQRT_HALF)
				continue;

			a = base + j * cols + i;
			b = a + cols;
			triangle = &mesh->indices[mesh->index_count + k];
			triangle[0] = a;
			triangle[1] = a + 1u;
			triangle[2] = b + 1u;
			triangle[3] = a;
			triangle[4] = b + 1u;
			triangle[5] = b;
			k += 6u;
		}
	mesh->vertex_count += count;
	mesh->index_count += k;
	return 1;
}
static void silk_geometry_compute_mesh_normals(SilkMesh *mesh)
{
	uint32_t i;
	for (i = 0; i < mesh->index_count; i += 3)
	{
		uint32_t ia = mesh->indices[i], ib = mesh->indices[i + 1], ic = mesh->indices[i + 2];
		SilkVertex *a = &mesh->vertices[ia], *b = &mesh->vertices[ib], *c = &mesh->vertices[ic];
		SilkVec3 pa = silk_geometry_make_vec3(a->position[0], a->position[1], a->position[2]),
				 pb = silk_geometry_make_vec3(b->position[0], b->position[1], b->position[2]),
				 pc = silk_geometry_make_vec3(c->position[0], c->position[1], c->position[2]),
				 n = silk_geometry_cross_vec3(silk_geometry_subtract_vec3(pb, pa), silk_geometry_subtract_vec3(pc, pa));
		a->normal[0] += n.x;
		a->normal[1] += n.y;
		a->normal[2] += n.z;
		b->normal[0] += n.x;
		b->normal[1] += n.y;
		b->normal[2] += n.z;
		c->normal[0] += n.x;
		c->normal[1] += n.y;
		c->normal[2] += n.z;
	}
	for (i = 0; i < mesh->vertex_count; i++)
	{
		SilkVertex *v = &mesh->vertices[i];
		SilkVec3 n = silk_geometry_make_vec3(v->normal[0], v->normal[1], v->normal[2]);
		silk_geometry_normalize_vec3(&n);
		v->normal[0] = n.x;
		v->normal[1] = n.y;
		v->normal[2] = n.z;
	}
}
static void silk_geometry_close_leg_normal_seams(SilkMesh *mesh)
{
	const uint32_t grid_count = SILK_STOCKING_GRID_VERTEX_COUNT;
	const uint32_t columns = SILK_STOCKING_GRID_U + 1u;
	const uint32_t saddle_end_row = (uint32_t)ceilf(3.42f / SILK_GEOMETRY_TORSO_HEIGHT * (float)SILK_STOCKING_GRID_V);
	uint32_t leg, row;

	if (mesh == NULL || mesh->vertices == NULL || mesh->vertex_count < 2u * grid_count ||
		saddle_end_row > SILK_STOCKING_GRID_V)
	{
		SILK_DEBUG_LOG_A("Silk geometry: unable to close the body leg-chart normal seams.\n");
		return;
	}

	for (leg = 0u; leg < 2u; leg++)
	{
		const uint32_t base = leg * grid_count;
		const uint32_t seam_columns[2] = {leg == 0u ? 5u * SILK_STOCKING_GRID_U / 8u : SILK_STOCKING_GRID_U / 8u,
										  leg == 0u ? 7u * SILK_STOCKING_GRID_U / 8u : 3u * SILK_STOCKING_GRID_U / 8u};

		for (row = 0u; row <= SILK_STOCKING_GRID_V; row++)
		{
			SilkVertex *first = &mesh->vertices[base + row * columns];
			SilkVertex *last = &mesh->vertices[base + row * columns + SILK_STOCKING_GRID_U];
			const float x = first->normal[0] + last->normal[0];
			const float y = first->normal[1] + last->normal[1];
			const float z = first->normal[2] + last->normal[2];
			const float inverse_length = 1.0f / fmaxf(1.0e-8f, sqrtf(x * x + y * y + z * z));

			first->normal[0] = last->normal[0] = x * inverse_length;
			first->normal[1] = last->normal[1] = y * inverse_length;
			first->normal[2] = last->normal[2] = z * inverse_length;
		}

		for (row = saddle_end_row; row <= SILK_STOCKING_GRID_V; row++)
		{
			uint32_t i;

			for (i = 0u; i < 2u; i++)
			{
				SilkVertex *vertex = &mesh->vertices[base + row * columns + seam_columns[i]];
				const float length = hypotf(vertex->normal[1], vertex->normal[2]);
				const float inverse_length = length > 0.0f ? 1.0f / length : 1.0f;

				vertex->normal[0] = 0.0f;
				vertex->normal[1] *= inverse_length;
				vertex->normal[2] *= inverse_length;
			}
		}
	}
}

void silk_geometry_build_body(void *arg)
{
	SilkSceneData *scene = (SilkSceneData *)arg;
	SilkPointContext left = {0, -1}, right = {0, 1}, yoke = {1, 0}, abdomen = {2, 0};
	SilkSaddleSection saddle_sections[SILK_PELVIC_SADDLE_GRID_V + 1u];
	SilkPelvicSaddleContext saddle_context = {saddle_sections};
	uint32_t first, index_start, i, j;

	first = scene->body.vertex_count;
	silk_geometry_append_mesh(&scene->body, 128, 140, silk_geometry_sample_body_point, &left, -1);
	for (i = first; i < scene->body.vertex_count; i++)
		scene->body.vertices[i].detail = -1.0f;

	first = scene->body.vertex_count;
	silk_geometry_append_mesh(&scene->body, 128, 140, silk_geometry_sample_body_point, &right, 1);
	for (i = first; i < scene->body.vertex_count; i++)
		scene->body.vertices[i].detail = 1.0f;

	first = scene->body.vertex_count;
	silk_geometry_append_mesh(&scene->body, 168, 22, silk_geometry_sample_body_point, &yoke, 0);
	for (j = 0u; j <= 22u; j++)
		for (i = 0u; i <= 168u; i++)
		{
			const float u = (float)i / 168.0f;
			const float v = (float)j / 22.0f;
			const float start = (u - 0.5f) * 2.0f * SILK_GEOMETRY_PI_F;
			const float finish = silk_geometry_calculate_abdomen_azimuth(u);
			SilkVertex *vertex = &scene->body.vertices[first + j * 169u + i];
			vertex->uv[0] = 0.5f + (start + (finish - start) * v) / (2.0f * SILK_GEOMETRY_PI_F);
			vertex->detail = 2.0f;
		}

	first = scene->body.vertex_count;
	silk_geometry_append_mesh(&scene->body, 168, 100, silk_geometry_sample_body_point, &abdomen, 0);
	for (j = 0u; j <= 100u; j++)
		for (i = 0u; i <= 168u; i++)
		{
			const float u = (float)i / 168.0f;
			SilkVertex *vertex = &scene->body.vertices[first + j * 169u + i];
			vertex->uv[0] = 0.5f + silk_geometry_calculate_abdomen_azimuth(u) / (2.0f * SILK_GEOMETRY_PI_F);
			vertex->uv[1] = (vertex->position[1] - SILK_GEOMETRY_LOWER_ABDOMEN_Y) / 1.72f;
			vertex->detail = 3.0f;
		}

	/* The source pelvicSaddle is skin, not the separate hosiery saddle chart. */
	first = scene->body.vertex_count;
	index_start = scene->body.index_count;
	if (silk_geometry_build_saddle_sections(saddle_sections) &&
		silk_geometry_append_mesh(&scene->body,
								  SILK_PELVIC_SADDLE_GRID_U,
								  SILK_PELVIC_SADDLE_GRID_V,
								  silk_geometry_sample_pelvic_saddle_point,
								  &saddle_context,
								  0))
	{
		scene->pelvic_saddle_vertex_offset = first;
		scene->pelvic_saddle_vertex_count = scene->body.vertex_count - first;
		for (i = first; i < scene->body.vertex_count; i++)
			scene->body.vertices[i].detail = 2.0f;
		for (i = index_start; i + 2u < scene->body.index_count; i += 3u)
		{
			const uint32_t swap = scene->body.indices[i + 1u];
			scene->body.indices[i + 1u] = scene->body.indices[i + 2u];
			scene->body.indices[i + 2u] = swap;
		}
	}
	else
		SILK_DEBUG_LOG_A("Silk geometry: unable to build the source pelvic saddle skin chart.\n");
	silk_geometry_compute_mesh_normals(&scene->body);
	silk_geometry_close_leg_normal_seams(&scene->body);
}

typedef struct SilkBriefBuilder
{
	SilkSceneData *scene;
	uint32_t vertex_capacity;
	uint32_t index_capacity;
	const char *failure_reason;
	int failed;
} SilkBriefBuilder;

typedef struct SilkBriefRoutePoint
{
	uint32_t vertex;
	uint32_t inside;
} SilkBriefRoutePoint;

typedef struct SilkBriefFrame
{
	SilkVec3 point;
	SilkVec3 normal;
	SilkVec3 inward;
} SilkBriefFrame;

static uint32_t
silk_geometry_brief_append_vertex(SilkBriefBuilder *builder, SilkVec3 point, float course, float binding)
{
	SilkMesh *mesh = &builder->scene->briefs;
	SilkVertex *vertex;
	uint32_t id;

	if (mesh->vertex_count >= builder->vertex_capacity)
	{
		builder->failure_reason = "vertex capacity exceeded";
		builder->failed = 1;
		return UINT32_MAX;
	}
	id = mesh->vertex_count++;
	vertex = &mesh->vertices[id];
	vertex->position[0] = point.x;
	vertex->position[1] = point.y;
	vertex->position[2] = point.z;
	vertex->normal[0] = 0.0f;
	vertex->normal[1] = 0.0f;
	vertex->normal[2] = 0.0f;
	vertex->uv[0] = course;
	vertex->uv[1] = binding;
	vertex->detail = 4.0f;
	return id;
}

static void
silk_geometry_brief_append_quad(SilkBriefBuilder *builder, uint32_t a, uint32_t b, uint32_t c, uint32_t d, int flip)
{
	SilkMesh *mesh = &builder->scene->briefs;
	uint32_t *indices;

	if (builder->failed)
		return;
	if (a >= builder->vertex_capacity || b >= builder->vertex_capacity || c >= builder->vertex_capacity ||
		d >= builder->vertex_capacity)
	{
		builder->failure_reason = "quad references a vertex outside mesh capacity";
		builder->failed = 1;
		return;
	}
	if (mesh->index_count > builder->index_capacity || builder->index_capacity - mesh->index_count < 6u)
	{
		builder->failure_reason = "index capacity exceeded";
		builder->failed = 1;
		return;
	}
	indices = &mesh->indices[mesh->index_count];
	if (flip)
	{
		indices[0] = a;
		indices[1] = d;
		indices[2] = b;
		indices[3] = a;
		indices[4] = c;
		indices[5] = d;
	}
	else
	{
		indices[0] = a;
		indices[1] = b;
		indices[2] = d;
		indices[3] = a;
		indices[4] = d;
		indices[5] = c;
	}
	mesh->index_count += 6u;
}

static SilkVec3 silk_geometry_sample_mesh_triangle(
	const SilkMesh *mesh, uint32_t base, uint32_t columns, uint32_t rows, float u, float v, float ease, int welded)
{
	const uint32_t stride = columns + 1u;
	const float grid_u = silk_geometry_clamp_float(u, 0.0f, .99999994f) * (float)columns;
	const float grid_v = silk_geometry_clamp_float(v, 0.0f, .99999994f) * (float)rows;
	const uint32_t column = (uint32_t)fminf((float)(columns - 1u), floorf(grid_u));
	const uint32_t row = (uint32_t)fminf((float)(rows - 1u), floorf(grid_v));
	const float du = grid_u - (float)column, dv = grid_v - (float)row;
	const uint32_t k = base + row * stride + column;
	uint32_t triangle[3];
	float weights[3];
	SilkVec3 point = {0.0f, 0.0f, 0.0f}, normal = {0.0f, 0.0f, 0.0f};
	uint32_t i;

	if (du >= dv)
	{
		triangle[0] = k;
		triangle[1] = k + 1u;
		triangle[2] = k + stride + 1u;
	}
	else
	{
		triangle[0] = k;
		triangle[1] = k + stride;
		triangle[2] = k + stride + 1u;
	}
	weights[0] = 1.0f - fmaxf(du, dv);
	weights[1] = fabsf(du - dv);
	weights[2] = fminf(du, dv);
	for (i = 0u; i < 3u; i++)
	{
		const SilkVertex *vertex = &mesh->vertices[triangle[i]];
		point.x += vertex->position[0] * weights[i];
		point.y += vertex->position[1] * weights[i];
		point.z += vertex->position[2] * weights[i];
		normal.x += vertex->normal[0] * weights[i];
		normal.y += vertex->normal[1] * weights[i];
		normal.z += vertex->normal[2] * weights[i];
	}
	if (welded)
		normal.x *= silk_geometry_smoothstep(.0001f, .026f, fabsf(point.x));
	silk_geometry_normalize_vec3(&normal);
	point.x += normal.x * ease;
	point.y += normal.y * ease;
	point.z += normal.z * ease;
	return point;
}

static float silk_geometry_calculate_course_at_height(float y, float offset)
{
	float height = y;
	unsigned iteration;

	if (offset == 0.0f)
		return y / SILK_GEOMETRY_TORSO_HEIGHT;
	for (iteration = 0u; iteration < 5u; iteration++)
		height += y - silk_geometry_calculate_course_height(height, offset);
	return height / SILK_GEOMETRY_TORSO_HEIGHT;
}

static SilkVec3 silk_geometry_sample_brief_surface(const SilkSceneData *scene, float theta, int side, float t)
{
	const float lower = silk_geometry_calculate_cut_height(theta);
	const float upper = silk_geometry_calculate_brief_waist(theta);
	const float y = lower + (upper - lower) * t;
	const float distance = fminf(t, 1.0f - t) * (upper - lower);
	const float arc = fabsf(theta) / (.75f * SILK_GEOMETRY_PI_F);
	const float under_band = upper - y;
	const float stress =
		silk_geometry_gaussian_weight(arc, .73f, .22f) * silk_geometry_smoothstep(.015f, .065f, distance);
	const float course = .036f + .235f * arc * arc + .013f * (float)side + .013f * sinf(4.5f * arc + (float)side);
	const float ribs = silk_geometry_gaussian_weight(under_band, course, .029f) +
					   .41f * silk_geometry_gaussian_weight(under_band, course + .070f, .031f);
	const float spine =
		silk_geometry_gaussian_weight(1.0f - arc, 0.0f, .039f) * silk_geometry_smoothstep(.022f, .080f, distance);
	const float back_seam = theta < 0.0f ? spine * (.0018f + .0009f * cosf(under_band * 66.0f) *
																 silk_geometry_gaussian_weight(under_band, .17f, .11f))
										 : 0.0f;
	const float edge_ease = .009f + .0012f * silk_geometry_gaussian_weight(distance, 0.0f, .011f) -
							.0062f * silk_geometry_gaussian_weight(under_band, 0.0f, .011f);
	const float ease = edge_ease + .0026f * (side > 0 ? 1.0f : .73f) * stress * ribs + back_seam;

	if (y <= SILK_GEOMETRY_TORSO_HEIGHT)
	{
		const float u = .5f + atan2f((float)side * cosf(theta), sinf(theta)) / (2.0f * SILK_GEOMETRY_PI_F);
		const float signed_theta = atan2f(sinf(theta), cosf(theta));
		const uint32_t leg_base = side < 0 ? 0u : SILK_STOCKING_GRID_VERTEX_COUNT;
		SilkVec3 point = silk_geometry_sample_mesh_triangle(
			&scene->body,
			leg_base,
			SILK_STOCKING_GRID_U,
			SILK_STOCKING_GRID_V,
			u,
			silk_geometry_calculate_course_at_height(y, silk_geometry_calculate_course_offset(signed_theta)),
			ease,
			1);
		point.z += .105f * silk_geometry_calculate_inguinal_recess(point.x, point.y) *
				   silk_geometry_smoothstep(.02f, .24f, point.z) * silk_geometry_smoothstep(.006f, .055f, distance);
		return point;
	}
	{
		const float angle = (float)side * (SILK_GEOMETRY_PI_F * .5f - theta * (2.0f / 3.0f));
		const SilkVec3 point = silk_geometry_sample_pelvic_surface(y, sinf(angle), cosf(angle));
		const SilkVec3 around = silk_geometry_subtract_vec3(
			silk_geometry_sample_pelvic_surface(y, sinf(angle + .001f), cosf(angle + .001f)),
			silk_geometry_sample_pelvic_surface(y, sinf(angle - .001f), cosf(angle - .001f)));
		const SilkVec3 up =
			silk_geometry_subtract_vec3(silk_geometry_sample_pelvic_surface(y + .001f, sinf(angle), cosf(angle)),
										silk_geometry_sample_pelvic_surface(y - .001f, sinf(angle), cosf(angle)));
		SilkVec3 normal = silk_geometry_cross_vec3(around, up);
		SilkVec3 result = point;
		silk_geometry_normalize_vec3(&normal);
		result.x += normal.x * ease;
		result.y += normal.y * ease;
		result.z += normal.z * ease;
		return result;
	}
}

static SilkVec3 silk_geometry_brief_position(const SilkMesh *mesh, uint32_t id)
{
	return silk_geometry_make_vec3(
		mesh->vertices[id].position[0], mesh->vertices[id].position[1], mesh->vertices[id].position[2]);
}

static float silk_geometry_brief_distance_squared(SilkVec3 a, SilkVec3 b)
{
	const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
	return x * x + y * y + z * z;
}

#define SILK_GEOMETRY_BRIEF_NORMAL_BUCKET_COUNT 65536u
#define SILK_GEOMETRY_BRIEF_NORMAL_RADIUS .054f

typedef struct SilkBriefFaceSample
{
	SilkVec3 center;
	SilkVec3 normal;
	int cell_x;
	int cell_y;
	int cell_z;
	uint32_t next;
} SilkBriefFaceSample;

static uint32_t silk_geometry_brief_hash_cell(int x, int y, int z)
{
	const uint32_t hash = (uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ (uint32_t)z * 83492791u;
	return hash & (SILK_GEOMETRY_BRIEF_NORMAL_BUCKET_COUNT - 1u);
}

static int silk_geometry_brief_average_neighbour_normals(SilkMesh *mesh)
{
	uint32_t face_capacity;
	size_t face_bytes;
	const float radius_squared = SILK_GEOMETRY_BRIEF_NORMAL_RADIUS * SILK_GEOMETRY_BRIEF_NORMAL_RADIUS;
	SilkBriefFaceSample *faces;
	uint32_t *bucket_heads;
	uint32_t face_count = 0u, index, vertex_index;

	if (mesh == NULL || mesh->vertices == NULL || mesh->indices == NULL)
		return 0;
	face_capacity = mesh->index_count / 3u;
	if (face_capacity == 0u)
		return 0;
	face_bytes = (size_t)face_capacity * sizeof(*faces);
	if (face_bytes / sizeof(*faces) != (size_t)face_capacity)
		return 0;
	faces = (SilkBriefFaceSample *)malloc(face_bytes);
	bucket_heads = (uint32_t *)malloc((size_t)SILK_GEOMETRY_BRIEF_NORMAL_BUCKET_COUNT * sizeof(*bucket_heads));
	if (faces == NULL || bucket_heads == NULL)
	{
		free(faces);
		free(bucket_heads);
		SILK_DEBUG_LOG_A("Silk geometry: brief neighbourhood-normal workspace allocation failed.\n");
		return 0;
	}
	for (index = 0u; index < SILK_GEOMETRY_BRIEF_NORMAL_BUCKET_COUNT; index++)
		bucket_heads[index] = UINT32_MAX;

	for (index = 0u; index + 2u < mesh->index_count; index += 3u)
	{
		const uint32_t ia = mesh->indices[index];
		const uint32_t ib = mesh->indices[index + 1u];
		const uint32_t ic = mesh->indices[index + 2u];
		SilkBriefFaceSample *face;
		SilkVec3 a, b, c, ab, ac;
		uint32_t bucket;

		if (ia >= mesh->vertex_count || ib >= mesh->vertex_count || ic >= mesh->vertex_count)
		{
			SILK_DEBUG_LOG_A("Silk geometry: brief normal averaging found an out-of-range face index.\n");
			free(faces);
			free(bucket_heads);
			return 0;
		}
		a = silk_geometry_brief_position(mesh, ia);
		b = silk_geometry_brief_position(mesh, ib);
		c = silk_geometry_brief_position(mesh, ic);
		face = &faces[face_count];
		face->center =
			silk_geometry_make_vec3((a.x + b.x + c.x) / 3.0f, (a.y + b.y + c.y) / 3.0f, (a.z + b.z + c.z) / 3.0f);
		if (fabsf(face->center.x) > .32f || face->center.y > 3.66f)
			continue;
		ab = silk_geometry_subtract_vec3(b, a);
		ac = silk_geometry_subtract_vec3(c, a);
		face->normal = silk_geometry_cross_vec3(ab, ac);
		if (silk_geometry_brief_distance_squared(face->normal, silk_geometry_make_vec3(0.0f, 0.0f, 0.0f)) < 1.0e-16f)
			continue;
		face->cell_x = (int)floorf(face->center.x / SILK_GEOMETRY_BRIEF_NORMAL_RADIUS);
		face->cell_y = (int)floorf(face->center.y / SILK_GEOMETRY_BRIEF_NORMAL_RADIUS);
		face->cell_z = (int)floorf(face->center.z / SILK_GEOMETRY_BRIEF_NORMAL_RADIUS);
		bucket = silk_geometry_brief_hash_cell(face->cell_x, face->cell_y, face->cell_z);
		face->next = bucket_heads[bucket];
		bucket_heads[bucket] = face_count++;
	}

	for (vertex_index = 0u; vertex_index < mesh->vertex_count; vertex_index++)
	{
		SilkVertex *vertex = &mesh->vertices[vertex_index];
		const SilkVec3 point = silk_geometry_brief_position(mesh, vertex_index);
		const float weight = (1.0f - silk_geometry_smoothstep(.19f, .27f, fabsf(point.x))) *
							 (1.0f - silk_geometry_smoothstep(3.52f, 3.60f, point.y));
		const int cell_x = (int)floorf(point.x / SILK_GEOMETRY_BRIEF_NORMAL_RADIUS);
		const int cell_y = (int)floorf(point.y / SILK_GEOMETRY_BRIEF_NORMAL_RADIUS);
		const int cell_z = (int)floorf(point.z / SILK_GEOMETRY_BRIEF_NORMAL_RADIUS);
		SilkVec3 mean = {0.0f, 0.0f, 0.0f};
		int dx, dy, dz;

		if (weight <= 0.0f)
			continue;
		for (dx = -1; dx <= 1; dx++)
			for (dy = -1; dy <= 1; dy++)
				for (dz = -1; dz <= 1; dz++)
				{
					const int target_x = cell_x + dx, target_y = cell_y + dy, target_z = cell_z + dz;
					const uint32_t bucket = silk_geometry_brief_hash_cell(target_x, target_y, target_z);
					uint32_t face_index = bucket_heads[bucket];

					while (face_index != UINT32_MAX)
					{
						const SilkBriefFaceSample *face = &faces[face_index];
						if (face->cell_x == target_x && face->cell_y == target_y && face->cell_z == target_z)
						{
							const float distance_squared = silk_geometry_brief_distance_squared(point, face->center);
							const float proximity = 1.0f - distance_squared / radius_squared;
							if (proximity > 0.0f)
							{
								const float contribution = proximity * proximity;
								mean.x += face->normal.x * contribution;
								mean.y += face->normal.y * contribution;
								mean.z += face->normal.z * contribution;
							}
						}
						face_index = face->next;
					}
				}
		if (mean.x * mean.x + mean.y * mean.y + mean.z * mean.z > 1.0e-16f)
		{
			SilkVec3 normal = silk_geometry_make_vec3(vertex->normal[0], vertex->normal[1], vertex->normal[2]);
			silk_geometry_normalize_vec3(&mean);
			normal.x += (mean.x - normal.x) * weight;
			normal.y += (mean.y - normal.y) * weight;
			normal.z += (mean.z - normal.z) * weight;
			silk_geometry_normalize_vec3(&normal);
			vertex->normal[0] = normal.x;
			vertex->normal[1] = normal.y;
			vertex->normal[2] = normal.z;
		}
	}
	free(faces);
	free(bucket_heads);
	return 1;
}

static void silk_geometry_brief_saddle_row(
	SilkBriefBuilder *builder, uint32_t left_id, uint32_t right_id, float theta, float y, float binding, uint32_t *row)
{
	const SilkSceneData *scene = builder->scene;
	const SilkMesh *body = &scene->body;
	const float edge_angle = .75f * SILK_GEOMETRY_PI_F;
	const uint32_t saddle_intervals = SILK_STOCKING_GRID_U / 4u;
	const uint32_t saddle_start_row =
		(uint32_t)floorf(3.18f / SILK_GEOMETRY_TORSO_HEIGHT * (float)SILK_STOCKING_GRID_V + .5f);
	const uint32_t saddle_end_row = (uint32_t)ceilf(3.42f / SILK_GEOMETRY_TORSO_HEIGHT * (float)SILK_STOCKING_GRID_V);
	const uint32_t saddle_sides = saddle_end_row - saddle_start_row;
	const uint32_t across = SILK_PELVIC_SADDLE_GRID_U;
	const SilkVec3 a = silk_geometry_brief_position(&scene->briefs, left_id);
	const SilkVec3 b = silk_geometry_brief_position(&scene->briefs, right_id);
	const float width = sqrtf(silk_geometry_brief_distance_squared(a, b));
	float station, v, active;
	SilkVec3 sample_left, sample_right, left, right;
	uint32_t k;

	if (theta > edge_angle)
		station = (float)saddle_sides +
				  (float)saddle_intervals * (theta - edge_angle) / (2.0f * SILK_GEOMETRY_PI_F - 2.0f * edge_angle);
	else
	{
		const float course = silk_geometry_calculate_course_at_height(y, silk_geometry_calculate_course_offset(theta)) *
							 (float)SILK_STOCKING_GRID_V;
		station = theta > 0.0f ? (float)saddle_end_row - course
							   : (float)saddle_sides + (float)saddle_intervals + course - (float)saddle_start_row;
	}
	v = silk_geometry_clamp_float(station / (float)SILK_PELVIC_SADDLE_GRID_V, 0.0f, 1.0f);
	active = silk_geometry_smoothstep(.0003f, .022f, width);
	sample_left = silk_geometry_sample_mesh_triangle(body,
													 scene->pelvic_saddle_vertex_offset,
													 SILK_PELVIC_SADDLE_GRID_U,
													 SILK_PELVIC_SADDLE_GRID_V,
													 0.0f,
													 v,
													 .010f,
													 0);
	sample_right = silk_geometry_sample_mesh_triangle(body,
													  scene->pelvic_saddle_vertex_offset,
													  SILK_PELVIC_SADDLE_GRID_U,
													  SILK_PELVIC_SADDLE_GRID_V,
													  1.0f,
													  v,
													  .010f,
													  0);
	left = silk_geometry_subtract_vec3(a, sample_left);
	right = silk_geometry_subtract_vec3(b, sample_right);
	row[0] = left_id;
	for (k = 1u; k < across; k++)
	{
		const float f = (float)k / (float)across;
		SilkVec3 point = silk_geometry_make_vec3(a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, a.z + (b.z - a.z) * f);
		if (active > 0.0f)
		{
			SilkVec3 skin = silk_geometry_sample_mesh_triangle(body,
															   scene->pelvic_saddle_vertex_offset,
															   SILK_PELVIC_SADDLE_GRID_U,
															   SILK_PELVIC_SADDLE_GRID_V,
															   f,
															   v,
															   .010f,
															   0);
			const float left_weight = 1.0f - silk_geometry_smoothstep(0.0f, .32f, f);
			const float right_weight = silk_geometry_smoothstep(.68f, 1.0f, f);
			skin.x += left.x * left_weight + right.x * right_weight;
			skin.y += left.y * left_weight + right.y * right_weight;
			skin.z += left.z * left_weight + right.z * right_weight;
			point.x += (skin.x - point.x) * active;
			point.y += (skin.y - point.y) * active;
			point.z += (skin.z - point.z) * active;
		}
		row[k] = silk_geometry_brief_append_vertex(builder, point, f, binding + fminf(f, 1.0f - f) * width);
	}
	row[across] = right_id;
}

static void silk_geometry_brief_sew(SilkBriefBuilder *builder, const uint32_t *previous, const uint32_t *row, int flip)
{
	uint32_t column;
	for (column = 0u; column < SILK_PELVIC_SADDLE_GRID_U; column++)
		silk_geometry_brief_append_quad(
			builder, previous[column], previous[column + 1u], row[column], row[column + 1u], flip);
}

static void silk_geometry_build_brief_binding(
	SilkBriefBuilder *builder, const SilkBriefRoutePoint *route, uint32_t route_count, float width, int leg_opening)
{
	static const float profile[7][2] = {
		{-.10f, -.12f}, {-.15f, .03f}, {-.05f, .19f}, {.14f, .26f}, {.57f, .21f}, {.89f, .13f}, {1.03f, -.05f}};
	SilkMesh *mesh = &builder->scene->briefs;
	SilkBriefRoutePoint *ring;
	SilkBriefFrame *frames;
	uint32_t ring_count = 0u, i, j, first;
	float orientation = 0.0f;
	int flip;

	ring = (SilkBriefRoutePoint *)malloc((size_t)route_count * sizeof(*ring));
	frames = (SilkBriefFrame *)malloc((size_t)route_count * sizeof(*frames));
	if (ring == NULL || frames == NULL)
	{
		free(ring);
		free(frames);
		builder->failure_reason = "binding workspace allocation failed";
		builder->failed = 1;
		return;
	}
	for (i = 0u; i < route_count; i++)
	{
		if (route[i].vertex >= mesh->vertex_count || route[i].inside >= mesh->vertex_count)
		{
			builder->failure_reason = "binding route references an invalid vertex";
			builder->failed = 1;
			break;
		}
		if (ring_count == 0u || silk_geometry_brief_distance_squared(
									silk_geometry_brief_position(mesh, route[i].vertex),
									silk_geometry_brief_position(mesh, ring[ring_count - 1u].vertex)) > 1.0e-7f)
			ring[ring_count++] = route[i];
	}
	if (builder->failed || ring_count < 3u)
	{
		if (!builder->failed)
			builder->failure_reason = "binding route collapsed below three unique vertices";
		builder->failed = 1;
		free(ring);
		free(frames);
		return;
	}
	if (silk_geometry_brief_distance_squared(silk_geometry_brief_position(mesh, ring[ring_count - 1u].vertex),
											 silk_geometry_brief_position(mesh, ring[0].vertex)) < 1.0e-7f)
		ring_count--;

	for (i = 0u; i < ring_count; i++)
	{
		const SilkVec3 point = silk_geometry_brief_position(mesh, ring[i].vertex);
		SilkVec3 normal = silk_geometry_make_vec3(mesh->vertices[ring[i].vertex].normal[0],
												  mesh->vertices[ring[i].vertex].normal[1],
												  mesh->vertices[ring[i].vertex].normal[2]);
		const SilkVec3 next = silk_geometry_brief_position(mesh, ring[(i + 1u) % ring_count].vertex);
		const SilkVec3 previous = silk_geometry_brief_position(mesh, ring[(i + ring_count - 1u) % ring_count].vertex);
		const SilkVec3 chord = silk_geometry_subtract_vec3(next, previous);
		SilkVec3 inward,
			toward_inside = silk_geometry_subtract_vec3(silk_geometry_brief_position(mesh, ring[i].inside), point);
		silk_geometry_normalize_vec3(&normal);
		inward = silk_geometry_cross_vec3(normal, chord);
		silk_geometry_normalize_vec3(&toward_inside);
		orientation += inward.x * toward_inside.x + inward.y * toward_inside.y + inward.z * toward_inside.z;
		silk_geometry_normalize_vec3(&inward);
		frames[i].point = point;
		frames[i].normal = normal;
		frames[i].inward = inward;
	}
	flip = orientation < 0.0f;
	first = mesh->vertex_count;
	for (i = 0u; i < ring_count; i++)
	{
		SilkVec3 inward = frames[i].inward;
		const SilkVec3 point = frames[i].point, normal = frames[i].normal;
		const float local_width =
			leg_opening ? width * (.35f + .65f * silk_geometry_smoothstep(3.20f, 3.46f, point.y)) : width;
		if (flip)
		{
			inward.x = -inward.x;
			inward.y = -inward.y;
			inward.z = -inward.z;
		}
		for (j = 0u; j < 7u; j++)
		{
			const float u = profile[j][0], h = profile[j][1];
			SilkVec3 p = point;
			p.x += inward.x * (local_width * u) + normal.x * (local_width * h);
			p.y += inward.y * (local_width * u) + normal.y * (local_width * h);
			p.z += inward.z * (local_width * u) + normal.z * (local_width * h);
			silk_geometry_brief_append_vertex(
				builder, p, mesh->vertices[ring[i].vertex].uv[0], fmaxf(0.0f, u) * local_width);
			if (j != 0u)
			{
				const uint32_t k = first + i * 7u + j - 1u;
				const uint32_t next = first + ((i + 1u) % ring_count) * 7u + j - 1u;
				silk_geometry_brief_append_quad(builder, k, next, k + 1u, next + 1u, flip);
			}
		}
	}
	free(ring);
	free(frames);
}

int silk_geometry_build_briefs(SilkSceneData *scene)
{
	const uint32_t rows = 64u;
	const uint32_t across = SILK_PELVIC_SADDLE_GRID_U;
	const uint32_t under_rows = 2u * (SILK_STOCKING_GRID_U / 4u);
	const float edge_angle = .75f * SILK_GEOMETRY_PI_F;
	const uint32_t saddle_start_row =
		(uint32_t)floorf(3.18f / SILK_GEOMETRY_TORSO_HEIGHT * (float)SILK_STOCKING_GRID_V + .5f);
	const uint32_t saddle_end_row = (uint32_t)ceilf(3.42f / SILK_GEOMETRY_TORSO_HEIGHT * (float)SILK_STOCKING_GRID_V);
	const uint32_t saddle_sides = saddle_end_row - saddle_start_row;
	const uint32_t saddle_intervals = SILK_STOCKING_GRID_U / 4u;
	const uint32_t saddle_rows = saddle_sides * 2u + saddle_intervals;
	const uint32_t stations_count = SILK_GEOMETRY_OPENING_COUNT;
	float angles[SILK_GEOMETRY_BRIEF_ANGLE_CAPACITY];
	SilkBriefBuilder builder;
	uint32_t *panel_ids = NULL, *join_ids = NULL;
	uint32_t angle_count = 1u, station_start = UINT32_MAX, station_end = UINT32_MAX;
	uint32_t columns, panel_vertex_count, join_vertex_count, under_vertex_count;
	uint32_t waist_route_count, leg_route_count, max_vertex_count;
	uint64_t max_index_count;
	uint32_t i, j, side_index;
	const char *failure_stage = "surface construction";
	int success = 0;

	if (scene == NULL || scene->body.vertices == NULL || scene->body.indices == NULL ||
		scene->pelvic_saddle_vertex_count != SILK_PELVIC_SADDLE_VERTEX_COUNT)
	{
		SILK_DEBUG_LOG_A("Silk geometry: brief construction requires the body and pelvic saddle meshes.\n");
		return 0;
	}
	for (i = 0u; i < stations_count; i++)
	{
		if (fabsf(silk_geometry_leg_opening[i][0]) <= 135.0f)
		{
			if (station_start == UINT32_MAX)
				station_start = i;
			station_end = i;
		}
	}
	if (station_start == UINT32_MAX || station_end <= station_start || saddle_rows != SILK_PELVIC_SADDLE_GRID_V)
	{
		SILK_DEBUG_LOG_A("Silk geometry: brief chart dimensions do not match the source pattern.\n");
		return 0;
	}
	angles[0] = -edge_angle;
	for (i = station_start + 1u; i <= station_end; i++)
	{
		const float from = silk_geometry_leg_opening[i - 1u][0];
		const float to = silk_geometry_leg_opening[i][0];
		const float from_height = silk_geometry_leg_opening[i - 1u][1];
		const float to_height = silk_geometry_leg_opening[i][1];
		const uint32_t steps = (uint32_t)ceilf(fmaxf((to - from) / 1.6f, fabsf(to_height - from_height) / .009f));
		uint32_t k;

		if (steps == 0u || angle_count + steps > SILK_GEOMETRY_BRIEF_ANGLE_CAPACITY)
		{
			SILK_DEBUG_LOG_A("Silk geometry: brief angular chart exceeds its validated capacity.\n");
			return 0;
		}
		for (k = 1u; k <= steps; k++)
		{
			const float degrees = from + (to - from) * (float)k / (float)steps;
			angles[angle_count++] = degrees * (SILK_GEOMETRY_PI_F / 180.0f);
		}
	}
	if (angle_count < 4u)
		return 0;
	columns = angle_count - 1u;
	panel_vertex_count = 2u * (rows + 1u) * (columns + 1u);
	join_vertex_count = 2u * (rows + 1u) * (across + 1u);
	under_vertex_count = (under_rows - 1u) * (across + 1u);
	waist_route_count = 2u * (columns + 1u) + 2u * (across + 1u);
	leg_route_count = columns + 1u + under_rows - 1u;
	if (panel_vertex_count > UINT32_MAX - join_vertex_count ||
		panel_vertex_count + join_vertex_count > UINT32_MAX - under_vertex_count)
		return 0;
	max_vertex_count =
		panel_vertex_count + join_vertex_count + under_vertex_count + 7u * (waist_route_count + 2u * leg_route_count);
	max_index_count = 12ull * rows * columns + 12ull * rows * across + 6ull * under_rows * across +
					  42ull * (waist_route_count + 2ull * leg_route_count);
	if (max_vertex_count == 0u || max_index_count == 0u || max_index_count > UINT32_MAX)
		return 0;

	memset(&builder, 0, sizeof(builder));
	builder.scene = scene;
	builder.failure_reason = "unspecified builder failure";
	builder.vertex_capacity = max_vertex_count;
	builder.index_capacity = (uint32_t)max_index_count;
	scene->briefs.vertices = (SilkVertex *)calloc(max_vertex_count, sizeof(SilkVertex));
	scene->briefs.indices = (uint32_t *)malloc((size_t)builder.index_capacity * sizeof(uint32_t));
	panel_ids = (uint32_t *)malloc((size_t)2u * (rows + 1u) * (columns + 1u) * sizeof(uint32_t));
	join_ids = (uint32_t *)malloc((size_t)2u * (rows + 1u) * (across + 1u) * sizeof(uint32_t));
	if (scene->briefs.vertices == NULL || scene->briefs.indices == NULL || panel_ids == NULL || join_ids == NULL)
	{
		SILK_DEBUG_LOG_A("Silk geometry: fitted brief mesh allocation failed.\n");
		goto cleanup;
	}
#define SILK_GEOMETRY_BRIEF_PANEL_ID(side, row, column)                                                                \
	(panel_ids[((size_t)(side) * (rows + 1u) + (row)) * (columns + 1u) + (column)])
#define SILK_GEOMETRY_BRIEF_JOIN_ID(join, row, column)                                                                 \
	(join_ids[((size_t)(join) * (rows + 1u) + (row)) * (across + 1u) + (column)])
	for (side_index = 0u; side_index < 2u; side_index++)
	{
		const int side = side_index == 0u ? -1 : 1;
		for (j = 0u; j <= rows; j++)
		{
			const float t = (float)j / (float)rows;
			for (i = 0u; i <= columns; i++)
			{
				const float theta = angles[i];
				const float height =
					silk_geometry_calculate_brief_waist(theta) - silk_geometry_calculate_cut_height(theta);
				const SilkVec3 point = silk_geometry_sample_brief_surface(scene, theta, side, t);
				const uint32_t id = silk_geometry_brief_append_vertex(
					&builder, point, (float)i / (float)columns, fminf(t, 1.0f - t) * height);
				SILK_GEOMETRY_BRIEF_PANEL_ID(side_index, j, i) = id;
				if (j > 0u && i > 0u)
				{
					silk_geometry_brief_append_quad(&builder,
													SILK_GEOMETRY_BRIEF_PANEL_ID(side_index, j - 1u, i - 1u),
													SILK_GEOMETRY_BRIEF_PANEL_ID(side_index, j - 1u, i),
													SILK_GEOMETRY_BRIEF_PANEL_ID(side_index, j, i - 1u),
													id,
													side > 0);
				}
			}
		}
	}

	for (side_index = 0u; side_index < 2u; side_index++)
	{
		const uint32_t column = side_index == 0u ? columns : 0u;
		const float theta = side_index == 0u ? edge_angle : -edge_angle;
		uint32_t previous[SILK_PELVIC_SADDLE_GRID_U + 1u];

		for (j = 0u; j <= rows; j++)
		{
			uint32_t row[SILK_PELVIC_SADDLE_GRID_U + 1u];
			const uint32_t left_id = SILK_GEOMETRY_BRIEF_PANEL_ID(0u, j, column);
			const uint32_t right_id = SILK_GEOMETRY_BRIEF_PANEL_ID(1u, j, column);
			const float lower = silk_geometry_calculate_cut_height(theta);
			const float y = lower + (silk_geometry_calculate_brief_waist(theta) - lower) * (float)j / (float)rows;
			const float binding = scene->briefs.vertices[left_id].uv[1];

			silk_geometry_brief_saddle_row(&builder, left_id, right_id, theta, y, binding, row);
			for (i = 0u; i <= across; i++)
				SILK_GEOMETRY_BRIEF_JOIN_ID(side_index, j, i) = row[i];
			if (j > 0u)
			{
				for (i = 0u; i <= across; i++)
					previous[i] = SILK_GEOMETRY_BRIEF_JOIN_ID(side_index, j - 1u, i);
				silk_geometry_brief_sew(&builder, previous, row, side_index != 0u);
			}
		}
	}

	{
		uint32_t previous[SILK_PELVIC_SADDLE_GRID_U + 1u];
		uint32_t edge_loop[2][SILK_STOCKING_GRID_U / 4u * 2u][2];
		uint32_t edge_loop_count = 0u;

		for (i = 0u; i <= across; i++)
			previous[i] = SILK_GEOMETRY_BRIEF_JOIN_ID(0u, 0u, i);
		for (j = 1u; j <= under_rows; j++)
		{
			const float f = (float)j / (float)under_rows;
			const float theta = edge_angle + (2.0f * SILK_GEOMETRY_PI_F - 2.0f * edge_angle) * f;
			uint32_t row[SILK_PELVIC_SADDLE_GRID_U + 1u];

			if (j < under_rows)
			{
				const uint32_t left_id = silk_geometry_brief_append_vertex(
					&builder, silk_geometry_sample_brief_surface(scene, theta, -1, 0.0f), 0.0f, 0.0f);
				const uint32_t right_id = silk_geometry_brief_append_vertex(
					&builder, silk_geometry_sample_brief_surface(scene, theta, 1, 0.0f), 1.0f, 0.0f);
				silk_geometry_brief_saddle_row(
					&builder, left_id, right_id, theta, silk_geometry_calculate_saddle_floor(f), 0.0f, row);
				edge_loop[0][edge_loop_count][0] = row[0];
				edge_loop[0][edge_loop_count][1] = row[1];
				edge_loop[1][edge_loop_count][0] = row[across];
				edge_loop[1][edge_loop_count][1] = row[across - 1u];
				edge_loop_count++;
			}
			else
				for (i = 0u; i <= across; i++)
					row[i] = SILK_GEOMETRY_BRIEF_JOIN_ID(1u, 0u, i);
			silk_geometry_brief_sew(&builder, previous, row, 1);
			for (i = 0u; i <= across; i++)
				previous[i] = row[i];
		}
		if (builder.failed)
			goto cleanup;

		silk_geometry_compute_mesh_normals(&scene->briefs);
		{
			SilkVec3 *cloth_normals;
			const uint32_t base_count = scene->briefs.vertex_count;
			uint32_t join_index;

			cloth_normals = (SilkVec3 *)malloc((size_t)base_count * sizeof(*cloth_normals));
			if (cloth_normals == NULL)
			{
				SILK_DEBUG_LOG_A("Silk geometry: brief seam-normal workspace allocation failed.\n");
				goto cleanup;
			}
			for (join_index = 0u; join_index < 2u; join_index++)
				for (j = 0u; j <= rows; j++)
				{
					const uint32_t col = join_index != 0u ? 2u : columns - 2u;
					const uint32_t left_id = SILK_GEOMETRY_BRIEF_PANEL_ID(0u, j, col);
					const uint32_t right_id = SILK_GEOMETRY_BRIEF_PANEL_ID(1u, j, col);
					const uint32_t row_id = SILK_GEOMETRY_BRIEF_JOIN_ID(join_index, j, 0u);
					const SilkVec3 a_normal = silk_geometry_make_vec3(scene->briefs.vertices[left_id].normal[0],
																	  scene->briefs.vertices[left_id].normal[1],
																	  scene->briefs.vertices[left_id].normal[2]);
					const SilkVec3 b_normal = silk_geometry_make_vec3(scene->briefs.vertices[right_id].normal[0],
																	  scene->briefs.vertices[right_id].normal[1],
																	  scene->briefs.vertices[right_id].normal[2]);
					const SilkVec3 first_point = silk_geometry_brief_position(&scene->briefs, row_id);
					const SilkVec3 last_point = silk_geometry_brief_position(
						&scene->briefs, SILK_GEOMETRY_BRIEF_JOIN_ID(join_index, j, across));
					const float spread = silk_geometry_smoothstep(
						.0001f, .072f, sqrtf(silk_geometry_brief_distance_squared(first_point, last_point)));
					for (i = 0u; i <= across; i++)
					{
						const float t = .5f + ((float)i / (float)across - .5f) * spread;
						SilkVec3 normal = silk_geometry_make_vec3(a_normal.x + (b_normal.x - a_normal.x) * t,
																  a_normal.y + (b_normal.y - a_normal.y) * t,
																  a_normal.z + (b_normal.z - a_normal.z) * t);
						const uint32_t id = SILK_GEOMETRY_BRIEF_JOIN_ID(join_index, j, i);
						const SilkVec3 local = silk_geometry_make_vec3(scene->briefs.vertices[id].normal[0],
																	   scene->briefs.vertices[id].normal[1],
																	   scene->briefs.vertices[id].normal[2]);
						normal.x += (local.x - normal.x) * spread;
						normal.y += (local.y - normal.y) * spread;
						normal.z += (local.z - normal.z) * spread;
						silk_geometry_normalize_vec3(&normal);
						scene->briefs.vertices[id].normal[0] = normal.x;
						scene->briefs.vertices[id].normal[1] = normal.y;
						scene->briefs.vertices[id].normal[2] = normal.z;
					}
				}
			failure_stage = "neighbourhood normal averaging";
			if (!silk_geometry_brief_average_neighbour_normals(&scene->briefs))
			{
				free(cloth_normals);
				goto cleanup;
			}
			for (i = 0u; i < base_count; i++)
			{
				cloth_normals[i].x = scene->briefs.vertices[i].normal[0];
				cloth_normals[i].y = scene->briefs.vertices[i].normal[1];
				cloth_normals[i].z = scene->briefs.vertices[i].normal[2];
			}
			{
				failure_stage = "waist binding construction";
				SilkBriefRoutePoint *waist_route =
					(SilkBriefRoutePoint *)malloc((size_t)waist_route_count * sizeof(*waist_route));
				uint32_t route_count = 0u;
				if (waist_route == NULL)
				{
					free(cloth_normals);
					goto cleanup;
				}
				for (i = 0u; i <= columns; i++)
					waist_route[route_count++] = (SilkBriefRoutePoint){SILK_GEOMETRY_BRIEF_PANEL_ID(0u, rows, i),
																	   SILK_GEOMETRY_BRIEF_PANEL_ID(0u, rows - 1u, i)};
				for (i = 0u; i <= across; i++)
					waist_route[route_count++] = (SilkBriefRoutePoint){SILK_GEOMETRY_BRIEF_JOIN_ID(0u, rows, i),
																	   SILK_GEOMETRY_BRIEF_JOIN_ID(0u, rows - 1u, i)};
				for (i = columns + 1u; i > 0u; i--)
				{
					const uint32_t col = i - 1u;
					waist_route[route_count++] = (SilkBriefRoutePoint){
						SILK_GEOMETRY_BRIEF_PANEL_ID(1u, rows, col), SILK_GEOMETRY_BRIEF_PANEL_ID(1u, rows - 1u, col)};
				}
				for (i = across + 1u; i > 0u; i--)
				{
					const uint32_t col = i - 1u;
					waist_route[route_count++] = (SilkBriefRoutePoint){SILK_GEOMETRY_BRIEF_JOIN_ID(1u, rows, col),
																	   SILK_GEOMETRY_BRIEF_JOIN_ID(1u, rows - 1u, col)};
				}
				silk_geometry_build_brief_binding(&builder, waist_route, route_count, .021f, 0);
				free(waist_route);
				if (builder.failed)
				{
					free(cloth_normals);
					goto cleanup;
				}
			}
			for (side_index = 0u; side_index < 2u; side_index++)
			{
				const uint32_t leg_capacity = columns + 1u + edge_loop_count;
				SilkBriefRoutePoint *leg_route =
					(SilkBriefRoutePoint *)malloc((size_t)leg_capacity * sizeof(*leg_route));
				uint32_t route_count = 0u;
				if (leg_route == NULL)
				{
					free(cloth_normals);
					goto cleanup;
				}
				for (i = 0u; i <= columns; i++)
					leg_route[route_count++] = (SilkBriefRoutePoint){SILK_GEOMETRY_BRIEF_PANEL_ID(side_index, 0u, i),
																	 SILK_GEOMETRY_BRIEF_PANEL_ID(side_index, 1u, i)};
				for (i = 0u; i < edge_loop_count; i++)
					leg_route[route_count++] =
						(SilkBriefRoutePoint){edge_loop[side_index][i][0], edge_loop[side_index][i][1]};
				failure_stage = side_index == 0u ? "left leg binding construction" : "right leg binding construction";
				silk_geometry_build_brief_binding(&builder, leg_route, route_count, .012f, 1);
				free(leg_route);
				if (builder.failed)
				{
					free(cloth_normals);
					goto cleanup;
				}
			}
			/* Rebuild the turned binding normals, then restore the fitted cloth normals. */
			for (i = 0u; i < scene->briefs.vertex_count; i++)
			{
				scene->briefs.vertices[i].normal[0] = 0.0f;
				scene->briefs.vertices[i].normal[1] = 0.0f;
				scene->briefs.vertices[i].normal[2] = 0.0f;
			}
			silk_geometry_compute_mesh_normals(&scene->briefs);
			for (i = 0u; i < base_count; i++)
			{
				scene->briefs.vertices[i].normal[0] = cloth_normals[i].x;
				scene->briefs.vertices[i].normal[1] = cloth_normals[i].y;
				scene->briefs.vertices[i].normal[2] = cloth_normals[i].z;
			}
			free(cloth_normals);
		}
	}

	failure_stage = "mesh finalization";
	for (i = 0u; i < scene->briefs.index_count; i++)
	{
		if (scene->briefs.indices[i] >= scene->briefs.vertex_count)
		{
			builder.failure_reason = "final index references a vertex that was never emitted";
			builder.failed = 1;
			break;
		}
	}
	if (builder.failed || scene->briefs.vertex_count == 0u || scene->briefs.index_count == 0u)
		goto cleanup;
	{
		SilkVertex *vertices =
			(SilkVertex *)realloc(scene->briefs.vertices, (size_t)scene->briefs.vertex_count * sizeof(SilkVertex));
		uint32_t *indices =
			(uint32_t *)realloc(scene->briefs.indices, (size_t)scene->briefs.index_count * sizeof(uint32_t));
		if (vertices != NULL)
			scene->briefs.vertices = vertices;
		if (indices != NULL)
			scene->briefs.indices = indices;
	}
	success = 1;

cleanup:
	free(panel_ids);
	free(join_ids);
	if (!success)
	{
		char diagnostic[256];
		snprintf(diagnostic,
				 sizeof(diagnostic),
				 "Silk geometry: fitted brief construction failed during %s (%s; vertices=%u/%u indices=%u/%u).\n",
				 failure_stage,
				 builder.failure_reason,
				 scene->briefs.vertex_count,
				 builder.vertex_capacity,
				 scene->briefs.index_count,
				 builder.index_capacity);
		SILK_DEBUG_LOG_A(diagnostic);
#ifndef SILK_DEBUG
		fprintf(stderr, "%s", diagnostic);
#endif
		free(scene->briefs.vertices);
		free(scene->briefs.indices);
		memset(&scene->briefs, 0, sizeof(scene->briefs));
	}
#undef SILK_GEOMETRY_BRIEF_PANEL_ID
#undef SILK_GEOMETRY_BRIEF_JOIN_ID
	return success;
}

void silk_geometry_build_skirt(void *arg)
{
	SilkSceneData *scene = (SilkSceneData *)arg;
	SilkSkirtContext ctx = {0};
	silk_geometry_build_skirt_hull(&ctx, scene);
	if (ctx.radii && ctx.hanging)
	{
		silk_geometry_append_mesh(&scene->skirt, 576, 36, silk_geometry_sample_skirt_point, &ctx, 0);
		silk_geometry_compute_mesh_normals(&scene->skirt);
		if (scene->skirt.vertex_count && scene->skirt.index_count)
		{
			static const float sim_phases[9] = {0.0f, .065f, .14f, .24f, .30f, .40f, .50f, .67f, .86f};
			SilkVec3 sim_rest[SILK_SKIRT_SIMULATION_GRID_U * (SILK_SKIRT_SIMULATION_GRID_V + 1u)];
			unsigned row, col;
			/* Sample the analytic skirt surface at the original solver nodes. */
			for (row = 0u; row <= SILK_SKIRT_SIMULATION_GRID_V; row++)
				for (col = 0u; col < SILK_SKIRT_SIMULATION_GRID_U; col++)
				{
					float u = ((float)(col / 9u) + sim_phases[col % 9u]) / 18.0f;
					float v = (float)row / (float)SILK_SKIRT_SIMULATION_GRID_V;
					sim_rest[row * SILK_SKIRT_SIMULATION_GRID_U + col] = silk_geometry_sample_skirt_point(&ctx, u, v);
				}
			silk_skirt_init(scene, ctx.radii, sim_rest);
		}
	}
	free(ctx.radii);
	free(ctx.hanging);
}
void silk_geometry_build_stock_attributes(SilkSceneData *scene)
{
	const uint32_t cols = SILK_STOCKING_GRID_U + 1u;
	const uint32_t grid = cols * (SILK_STOCKING_GRID_V + 1u);
	SilkVec3 *vertex_normals;
	uint32_t id, index;

	if (scene == NULL || scene->particles == NULL || scene->stock_attributes == NULL)
		return;
	vertex_normals = (SilkVec3 *)calloc(scene->stock_vertex_count, sizeof(*vertex_normals));
	if (vertex_normals != NULL)
	{
		for (index = 0u; index + 2u < scene->stock_index_count; index += 3u)
		{
			const uint32_t ia = scene->stock_indices[index];
			const uint32_t ib = scene->stock_indices[index + 1u];
			const uint32_t ic = scene->stock_indices[index + 2u];
			const SilkParticle *a, *b, *c;
			SilkVec3 pa, pb, pc, face_normal;
			if (ia >= scene->stock_vertex_count || ib >= scene->stock_vertex_count || ic >= scene->stock_vertex_count)
				continue;
			a = &scene->particles[ia];
			b = &scene->particles[ib];
			c = &scene->particles[ic];
			pa = silk_geometry_make_vec3(a->rest[0], a->rest[1], a->rest[2]);
			pb = silk_geometry_make_vec3(b->rest[0], b->rest[1], b->rest[2]);
			pc = silk_geometry_make_vec3(c->rest[0], c->rest[1], c->rest[2]);
			face_normal =
				silk_geometry_cross_vec3(silk_geometry_subtract_vec3(pb, pa), silk_geometry_subtract_vec3(pc, pa));
			vertex_normals[ia].x += face_normal.x;
			vertex_normals[ia].y += face_normal.y;
			vertex_normals[ia].z += face_normal.z;
			vertex_normals[ib].x += face_normal.x;
			vertex_normals[ib].y += face_normal.y;
			vertex_normals[ib].z += face_normal.z;
			vertex_normals[ic].x += face_normal.x;
			vertex_normals[ic].y += face_normal.y;
			vertex_normals[ic].z += face_normal.z;
		}
	}
	else
		SILK_DEBUG_LOG_A("Silk: unable to allocate rest-normal workspace; using finite-difference normals.\n");

	for (id = 0u; id < scene->stock_vertex_count; id++)
	{
		uint32_t left, right, down, up;
		SilkVec3 p, across, vertical, normal, axis, wale;
		SilkStockAttribute *attribute = &scene->stock_attributes[id];
		float blend;

		{
			const uint32_t leg = id / grid;
			const uint32_t local = id - leg * grid;
			const uint32_t row = local / cols;
			const uint32_t column = local - row * cols;
			const uint32_t left_column = column == 0u ? SILK_STOCKING_GRID_U - 1u : column - 1u;
			const uint32_t right_column = column == SILK_STOCKING_GRID_U ? 1u : column + 1u;
			const uint32_t base = leg * grid + row * cols;

			left = base + left_column;
			right = base + right_column;
			down = row > 0u ? id - cols : id;
			up = row < SILK_STOCKING_GRID_V ? id + cols : id;
		}

		p = silk_geometry_make_vec3(
			scene->particles[id].rest[0], scene->particles[id].rest[1], scene->particles[id].rest[2]);
		across = silk_geometry_subtract_vec3(
			silk_geometry_make_vec3(
				scene->particles[right].rest[0], scene->particles[right].rest[1], scene->particles[right].rest[2]),
			silk_geometry_make_vec3(
				scene->particles[left].rest[0], scene->particles[left].rest[1], scene->particles[left].rest[2]));
		vertical = silk_geometry_subtract_vec3(
			silk_geometry_make_vec3(
				scene->particles[up].rest[0], scene->particles[up].rest[1], scene->particles[up].rest[2]),
			silk_geometry_make_vec3(
				scene->particles[down].rest[0], scene->particles[down].rest[1], scene->particles[down].rest[2]));
		normal = vertex_normals != NULL ? vertex_normals[id] : silk_geometry_cross_vec3(across, vertical);
		if (scene->stock_stitch_ids != NULL && scene->stitch_nodes != NULL && scene->stitch_faces != NULL)
		{
			const uint32_t node_id = scene->stock_stitch_ids[id];
			if (node_id < scene->stitch_node_count)
			{
				const SilkStitchNode *node = &scene->stitch_nodes[node_id];
				if (node->face_count > 0u)
				{
					uint32_t face_index;
					normal = silk_geometry_make_vec3(0.0f, 0.0f, 0.0f);
					for (face_index = 0u; face_index < node->face_count; face_index++)
					{
						const SilkStitchFace *face = &scene->stitch_faces[node->face_offset + face_index];
						const SilkParticle *a = &scene->particles[face->a];
						const SilkParticle *b = &scene->particles[face->b];
						const SilkParticle *c = &scene->particles[face->c];
						SilkVec3 pa = silk_geometry_make_vec3(a->rest[0], a->rest[1], a->rest[2]);
						SilkVec3 pb = silk_geometry_make_vec3(b->rest[0], b->rest[1], b->rest[2]);
						SilkVec3 pc = silk_geometry_make_vec3(c->rest[0], c->rest[1], c->rest[2]);
						SilkVec3 face_normal = silk_geometry_cross_vec3(silk_geometry_subtract_vec3(pb, pa),
																		silk_geometry_subtract_vec3(pc, pa));
						normal.x += face_normal.x;
						normal.y += face_normal.y;
						normal.z += face_normal.z;
					}
				}
			}
		}
		silk_geometry_normalize_vec3_or_zero(&normal);
		wale = vertical;
		silk_geometry_normalize_vec3_or_zero(&wale);

		blend = silk_geometry_smoothstep(2.96f, 3.15f, p.y);
		axis = silk_geometry_make_vec3(0.0f, normal.z, -normal.y);
		if (axis.x * axis.x + axis.y * axis.y + axis.z * axis.z < 0.05f)
			axis = silk_geometry_make_vec3(-normal.x * normal.y, 1.0f - normal.y * normal.y, -normal.z * normal.y);
		silk_geometry_normalize_vec3_or_zero(&axis);
		if (axis.x * wale.x + axis.y * wale.y + axis.z * wale.z < 0.0f)
			axis = silk_geometry_make_vec3(-axis.x, -axis.y, -axis.z);
		wale = silk_geometry_make_vec3(
			wale.x + (axis.x - wale.x) * blend, wale.y + (axis.y - wale.y) * blend, wale.z + (axis.z - wale.z) * blend);
		silk_geometry_normalize_vec3_or_zero(&wale);

		attribute->rest_wale[0] = wale.x;
		attribute->rest_wale[1] = wale.y;
		attribute->rest_wale[2] = wale.z;
		attribute->rise_weave[0] = 0.5f + 0.43f * p.x;
		attribute->rise_weave[1] = 0.84f + 0.13f * atan2f(p.z + 0.055f, 3.65f - p.y);
		attribute->rise_weave[2] = blend * (1.0f - silk_geometry_smoothstep(.13f, .31f, fabsf(p.x)));
	}
	free(vertex_normals);
}

void silk_geometry_build_stockings(void *arg)
{
	SilkSceneData *scene = (SilkSceneData *)arg;
	const uint32_t cols = SILK_STOCKING_GRID_U + 1u, rows = SILK_STOCKING_GRID_V + 1u;
	const uint32_t grid = cols * rows, leg_count = 2u * grid;
	const uint32_t rise_band_index_count = 2u * SILK_STOCKING_RISE_BAND_COUNT * SILK_PELVIC_SADDLE_GRID_V * 6u;
	const uint32_t index_capacity = 2u * SILK_STOCKING_GRID_U * SILK_STOCKING_GRID_V * 6u + rise_band_index_count;
	const uint32_t saddle_start =
		(uint32_t)floorf(3.18f / SILK_GEOMETRY_TORSO_HEIGHT * (float)SILK_STOCKING_GRID_V + 0.5f);
	const uint32_t saddle_end = (uint32_t)ceilf(3.42f / SILK_GEOMETRY_TORSO_HEIGHT * (float)SILK_STOCKING_GRID_V);
	uint32_t leg, j, i, cursor = 0u;

	if (scene == NULL || saddle_end <= saddle_start ||
		2u * (saddle_end - saddle_start) + SILK_STOCKING_GRID_U / 4u != SILK_PELVIC_SADDLE_GRID_V)
	{
		SILK_DEBUG_LOG_A("Silk geometry: invalid stocking rise chart dimensions.\n");
		return;
	}

	scene->particles = (SilkParticle *)calloc(leg_count, sizeof(*scene->particles));
	scene->stock_uv = (float *)malloc((size_t)leg_count * 2u * sizeof(*scene->stock_uv));
	scene->stock_attributes = (SilkStockAttribute *)calloc(leg_count, sizeof(*scene->stock_attributes));
	scene->stock_indices = (uint32_t *)malloc((size_t)index_capacity * sizeof(*scene->stock_indices));
	if (scene->particles == NULL || scene->stock_uv == NULL || scene->stock_attributes == NULL ||
		scene->stock_indices == NULL)
	{
		SILK_DEBUG_LOG_A("Silk geometry: stocking particle and mesh allocation failed.\n");
		return;
	}
	scene->stock_vertex_count = leg_count;

	for (leg = 0u; leg < 2u; ++leg)
	{
		const int side = leg == 0u ? -1 : 1;
		const uint32_t base = leg * grid;

		scene->stock_leg_index_offset[leg] = cursor;

		for (j = 0u; j < rows; ++j)
		{
			for (i = 0u; i < cols; ++i)
			{
				const uint32_t id = base + j * cols + i;
				const float u = (float)i / (float)SILK_STOCKING_GRID_U;
				const float v = (float)j / (float)SILK_STOCKING_GRID_V;
				const SilkVec3 point = silk_geometry_sample_tights_point(u, v, side);

				silk_geometry_set_particle(&scene->particles[id], point);
				scene->stock_uv[2u * id] = u;
				scene->stock_uv[2u * id + 1u] = v;
			}
		}

		for (j = 0u; j < SILK_STOCKING_GRID_V; ++j)
		{
			for (i = 0u; i < SILK_STOCKING_GRID_U; ++i)
			{
				const float u = ((float)i + 0.5f) / (float)SILK_STOCKING_GRID_U;
				const float theta = silk_geometry_calculate_leg_azimuth(u, side);
				const uint32_t a = base + j * cols + i;
				const uint32_t b = a + cols;

				if (j >= saddle_start && fabsf(theta) > SILK_GEOMETRY_SADDLE_ANGLE)
					continue;
				scene->stock_indices[cursor++] = a;
				scene->stock_indices[cursor++] = a + 1u;
				scene->stock_indices[cursor++] = b + 1u;
				scene->stock_indices[cursor++] = a;
				scene->stock_indices[cursor++] = b + 1u;
				scene->stock_indices[cursor++] = b;
			}
		}

		if (!silk_geometry_append_stocking_rise_bands(
				scene, base, side, saddle_start, saddle_end, &cursor, index_capacity))
		{
			SILK_DEBUG_LOG_A("Silk geometry: source-matched eight-band hosiery rise construction failed.\n");
			return;
		}
		scene->stock_leg_index_count[leg] = cursor - scene->stock_leg_index_offset[leg];
	}
	scene->stock_index_count = cursor;
}
