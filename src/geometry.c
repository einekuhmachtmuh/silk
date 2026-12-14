#include "scene_internal.h"
#include "skirt.h"
#include <windows.h>
#include <math.h>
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

/* Original silk.html tights chart: the two leg panels are cut at the
 * U-shaped opening and joined by a separate knitted saddle strip. */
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
	n.x *= -(float)side;
	n.y *= -(float)side;
	n.z *= -(float)side;
	float medial = -cosf(theta), ax = fabsf(p.x), cut = silk_geometry_calculate_cut_height(theta), ny, nz;
	float seam =
		silk_geometry_smoothstep(.48f, SILK_GEOMETRY_SQRT_HALF, medial) * silk_geometry_smoothstep(cut - .10f, cut, y);
	if (seam > 0.0f && y < 3.444f)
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
static void silk_geometry_set_particle(SilkParticle *p, SilkVec3 v)
{
	p->position[0] = p->rest[0] = v.x;
	p->position[1] = p->rest[1] = v.y;
	p->position[2] = p->rest[2] = v.z;
	p->position[3] = p->rest[3] = 1.0f;
	p->velocity[0] = p->velocity[1] = p->velocity[2] = p->velocity[3] = 0.0f;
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
		return silk_geometry_sample_leg_point(u, v, ctx->side, 0);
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
static int
silk_geometry_build_skirt_liners(float *liners, const SilkSceneData *scene, const float *sine, const float *cosine)
{
	const uint32_t stride = SILK_GEOMETRY_SKIRT_HULL_A + 1u;
	const float dy = (SILK_GEOMETRY_SKIRT_MAX_Y - SILK_GEOMETRY_SKIRT_MIN_Y) / (float)SILK_GEOMETRY_SKIRT_HULL_Y;
	uint32_t triangle_index, row;

	if (liners == NULL || scene == NULL || scene->particles == NULL || scene->stock_indices == NULL)
		return 0;

	for (triangle_index = 0u; triangle_index + 2u < scene->stock_index_count; triangle_index += 3u)
	{
		uint32_t vertex_ids[3] = {scene->stock_indices[triangle_index],
								  scene->stock_indices[triangle_index + 1u],
								  scene->stock_indices[triangle_index + 2u]};
		SilkVec3 points[3];
		float heights[3], min_height, max_height, low;
		uint32_t edge, first_row, last_row;

		for (edge = 0u; edge < 3u; ++edge)
		{
			const SilkParticle *particle = &scene->particles[vertex_ids[edge]];
			points[edge] = silk_geometry_make_vec3(particle->rest[0], particle->rest[1], particle->rest[2]);
			heights[edge] = points[edge].y;
		}

		min_height = fminf(heights[0], fminf(heights[1], heights[2]));
		max_height = fmaxf(heights[0], fmaxf(heights[1], heights[2]));
		low = fmaxf(3.45f, min_height);
		if (max_height <= low || max_height < SILK_GEOMETRY_SKIRT_MIN_Y)
			continue;

		first_row = (uint32_t)fmaxf(0.0f, ceilf((low - SILK_GEOMETRY_SKIRT_MIN_Y) / dy));
		last_row =
			(uint32_t)fminf((float)SILK_GEOMETRY_SKIRT_HULL_Y, floorf((max_height - SILK_GEOMETRY_SKIRT_MIN_Y) / dy));
		if (first_row > last_row || first_row > SILK_GEOMETRY_SKIRT_HULL_Y)
			continue;

		for (row = first_row; row <= last_row; ++row)
		{
			SilkVec3 section[2];
			uint32_t section_count = 0u;
			const float y = SILK_GEOMETRY_SKIRT_MIN_Y + dy * (float)row;

			for (edge = 0u; edge < 3u; ++edge)
			{
				const uint32_t next = (edge + 1u) % 3u;
				float t;

				if ((heights[edge] > y) == (heights[next] > y))
					continue;
				t = (y - heights[edge]) / (heights[next] - heights[edge]);
				section[section_count].x = points[edge].x + (points[next].x - points[edge].x) * t;
				section[section_count].z = points[edge].z + (points[next].z - points[edge].z) * t;
				++section_count;
			}
			if (section_count != 2u)
				continue;

			{
				const float x = section[0].x;
				const float z = section[0].z + .048f;
				const float qx = section[1].x;
				const float qz = section[1].z + .048f;
				const float dx = qx - x;
				const float dz = qz - z;
				const float cross = x * dz - z * dx;
				const float angle = atan2f(x, z) * (float)SILK_GEOMETRY_SKIRT_HULL_A / (2.0f * SILK_GEOMETRY_PI_F);
				const float end = angle + atan2f(-cross, x * qx + z * qz) * (float)SILK_GEOMETRY_SKIRT_HULL_A /
											  (2.0f * SILK_GEOMETRY_PI_F);
				const int first_column = (int)ceilf(fminf(angle, end));
				const int last_column = (int)floorf(fmaxf(angle, end));
				int column;

				for (column = first_column; column <= last_column; ++column)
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

	for (row = 0u; row <= SILK_GEOMETRY_SKIRT_HULL_Y; ++row)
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
		OutputDebugStringA("Silk geometry: skirt collision-hull allocation failed.\n");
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
		OutputDebugStringA("Silk geometry: unable to build stocking collision liner.\n");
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
static int
silk_geometry_append_mesh(SilkMesh *mesh, uint32_t uc, uint32_t vc, SilkGeometryPointCallback point, void *context)
{
	uint32_t rows = vc + 1, cols = uc + 1, count = rows * cols, ic = uc * vc * 6, base = mesh->vertex_count;
	SilkVertex *vertices = (SilkVertex *)realloc(mesh->vertices, (size_t)(base + count) * sizeof(SilkVertex));
	uint32_t *indices = (uint32_t *)realloc(mesh->indices, (size_t)(mesh->index_count + ic) * sizeof(uint32_t));
	uint32_t i, j, k = 0;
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
	for (j = 0; j < vc; j++)
		for (i = 0; i < uc; i++)
		{
			uint32_t a = base + j * cols + i, b = a + cols, *q = &mesh->indices[mesh->index_count + k];
			q[0] = a;
			q[1] = a + 1;
			q[2] = b + 1;
			q[3] = a;
			q[4] = b + 1;
			q[5] = b;
			k += 6;
		}
	mesh->vertex_count += count;
	mesh->index_count += ic;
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
void silk_geometry_build_body(void *arg)
{
	SilkSceneData *scene = (SilkSceneData *)arg;
	SilkPointContext left = {0, -1}, right = {0, 1}, yoke = {1, 0}, abdomen = {2, 0};
	uint32_t first, i, j;

	first = scene->body.vertex_count;
	silk_geometry_append_mesh(&scene->body, 128, 140, silk_geometry_sample_body_point, &left);
	for (i = first; i < scene->body.vertex_count; i++)
		scene->body.vertices[i].detail = -1.0f;

	first = scene->body.vertex_count;
	silk_geometry_append_mesh(&scene->body, 128, 140, silk_geometry_sample_body_point, &right);
	for (i = first; i < scene->body.vertex_count; i++)
		scene->body.vertices[i].detail = 1.0f;

	first = scene->body.vertex_count;
	silk_geometry_append_mesh(&scene->body, 168, 22, silk_geometry_sample_body_point, &yoke);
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
	silk_geometry_append_mesh(&scene->body, 168, 100, silk_geometry_sample_body_point, &abdomen);
	for (j = 0u; j <= 100u; j++)
		for (i = 0u; i <= 168u; i++)
		{
			const float u = (float)i / 168.0f;
			SilkVertex *vertex = &scene->body.vertices[first + j * 169u + i];
			vertex->uv[0] = 0.5f + silk_geometry_calculate_abdomen_azimuth(u) / (2.0f * SILK_GEOMETRY_PI_F);
			vertex->uv[1] = (vertex->position[1] - SILK_GEOMETRY_LOWER_ABDOMEN_Y) / 1.72f;
			vertex->detail = 3.0f;
		}
	silk_geometry_compute_mesh_normals(&scene->body);
}
void silk_geometry_build_skirt(void *arg)
{
	SilkSceneData *scene = (SilkSceneData *)arg;
	SilkSkirtContext ctx = {0};
	silk_geometry_build_skirt_hull(&ctx, scene);
	if (ctx.radii && ctx.hanging)
	{
		silk_geometry_append_mesh(&scene->skirt, 576, 36, silk_geometry_sample_skirt_point, &ctx);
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
	const uint32_t saddle_cols = SILK_STOCKING_SADDLE_GRID_U + 1u;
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
		OutputDebugStringA("Silk: unable to allocate rest-normal workspace; using finite-difference normals.\n");

	for (id = 0u; id < scene->stock_vertex_count; id++)
	{
		uint32_t left, right, down, up;
		SilkVec3 p, across, vertical, normal, axis, wale;
		SilkStockAttribute *attribute = &scene->stock_attributes[id];
		float blend;

		if (id < SILK_STOCKING_LEG_PARTICLE_COUNT)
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
		else
		{
			const uint32_t local = id - SILK_STOCKING_LEG_PARTICLE_COUNT;
			const uint32_t row = local / saddle_cols;
			const uint32_t column = local - row * saddle_cols;
			const uint32_t base = SILK_STOCKING_LEG_PARTICLE_COUNT + row * saddle_cols;

			left = base + (column > 0u ? column - 1u : column);
			right = base + (column < SILK_STOCKING_SADDLE_GRID_U ? column + 1u : column);
			down = row > 0u ? id - saddle_cols : id;
			up = row < SILK_STOCKING_SADDLE_GRID_V ? id + saddle_cols : id;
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
				if (node->copy_count > 1u && node->face_count > 0u)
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
	const uint32_t saddle_cols = SILK_STOCKING_SADDLE_GRID_U + 1u, saddle_rows = SILK_STOCKING_SADDLE_GRID_V + 1u;
	const uint32_t saddle_count = saddle_cols * saddle_rows, total = leg_count + saddle_count;
	const uint32_t index_capacity = 2u * SILK_STOCKING_GRID_U * SILK_STOCKING_GRID_V * 6u +
									SILK_STOCKING_SADDLE_GRID_U * SILK_STOCKING_SADDLE_GRID_V * 6u;
	const uint32_t saddle_start =
		(uint32_t)floorf(3.18f / SILK_GEOMETRY_TORSO_HEIGHT * (float)SILK_STOCKING_GRID_V + .5f);
	const uint32_t saddle_end = (uint32_t)ceilf(3.42f / SILK_GEOMETRY_TORSO_HEIGHT * (float)SILK_STOCKING_GRID_V);
	SilkSaddleSection sections[SILK_STOCKING_SADDLE_GRID_V + 1u];
	float section_theta[SILK_STOCKING_SADDLE_GRID_V + 1u], section_y[SILK_STOCKING_SADDLE_GRID_V + 1u];
	uint32_t leg, j, i, cursor = 0u, row = 0u;
	scene->particles = (SilkParticle *)calloc(total, sizeof(SilkParticle));
	scene->stock_uv = (float *)malloc((size_t)total * 2u * sizeof(float));
	scene->stock_attributes = (SilkStockAttribute *)calloc(total, sizeof(*scene->stock_attributes));
	scene->stock_indices = (uint32_t *)malloc((size_t)index_capacity * sizeof(uint32_t));
	if (!scene->particles || !scene->stock_uv || !scene->stock_attributes || !scene->stock_indices)
		return;
	scene->stock_vertex_count = total;
	for (leg = 0; leg < 2u; leg++)
	{
		int side = leg == 0u ? -1 : 1;
		uint32_t base = leg * grid;
		for (j = 0; j < rows; j++)
			for (i = 0; i < cols; i++)
			{
				uint32_t id = base + j * cols + i;
				float u = (float)i / (float)SILK_STOCKING_GRID_U, v = (float)j / (float)SILK_STOCKING_GRID_V;
				SilkVec3 p = silk_geometry_sample_tights_point(u, v, side);
				silk_geometry_set_particle(&scene->particles[id], p);
				scene->stock_uv[2u * id] = u;
				scene->stock_uv[2u * id + 1u] = v;
			}
		for (j = 0; j < SILK_STOCKING_GRID_V; j++)
			for (i = 0; i < SILK_STOCKING_GRID_U; i++)
			{
				float u = ((float)i + .5f) / (float)SILK_STOCKING_GRID_U;
				float theta = silk_geometry_calculate_leg_azimuth(u, side);
				uint32_t a = base + j * cols + i, b = a + cols;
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
	/* Build the same U-shaped saddle course path as silk.html:
	 * down one medial rail, across the curved leg opening, then up the other. */
	for (j = saddle_end; j > saddle_start; j--)
	{
		float theta = SILK_GEOMETRY_SADDLE_ANGLE;
		section_theta[row] = theta;
		section_y[row] =
			silk_geometry_calculate_course_height((float)j * SILK_GEOMETRY_TORSO_HEIGHT / (float)SILK_STOCKING_GRID_V,
												  silk_geometry_calculate_course_offset(theta));
		sections[row] = silk_geometry_sample_saddle_section(section_theta[row], section_y[row]);
		row++;
	}
	for (j = 0; j <= 2u * SILK_STOCKING_SADDLE_GRID_U; j++)
	{
		float f = (float)j / (float)(2u * SILK_STOCKING_SADDLE_GRID_U);
		float theta = SILK_GEOMETRY_SADDLE_ANGLE + (2.0f * SILK_GEOMETRY_PI_F - 2.0f * SILK_GEOMETRY_SADDLE_ANGLE) * f;
		section_theta[row] = theta;
		section_y[row] = silk_geometry_calculate_cut_height(theta);
		sections[row] = silk_geometry_sample_saddle_section(theta, section_y[row]);
		row++;
	}
	for (j = saddle_start + 1u; j <= saddle_end; j++)
	{
		float theta = -SILK_GEOMETRY_SADDLE_ANGLE;
		section_theta[row] = theta;
		section_y[row] =
			silk_geometry_calculate_course_height((float)j * SILK_GEOMETRY_TORSO_HEIGHT / (float)SILK_STOCKING_GRID_V,
												  silk_geometry_calculate_course_offset(theta));
		sections[row] = silk_geometry_sample_saddle_section(theta, section_y[row]);
		row++;
	}
	if (row != saddle_rows)
		return;
	{
		uint32_t base = leg_count;
		for (j = 0; j < saddle_rows; j++)
			for (i = 0; i < saddle_cols; i++)
			{
				uint32_t id = base + j * saddle_cols + i;
				float f = (float)i / (float)SILK_STOCKING_SADDLE_GRID_U, arch = 4.0f * f * (1.0f - f);
				float x = (f - .5f) * sections[j].width;
				float lift = arch * (sections[j].bow -
									 sections[j].relief * arch * silk_geometry_gaussian_weight(x, 0.0f, .029f));
				SilkVec3 p = silk_geometry_make_vec3(
					sections[j].a.x + (sections[j].b.x - sections[j].a.x) * f,
					sections[j].a.y + (sections[j].b.y - sections[j].a.y) * f + sections[j].ny * lift,
					sections[j].a.z + (sections[j].b.z - sections[j].a.z) * f + sections[j].nz * lift);
				silk_geometry_set_particle(&scene->particles[id], p);
				scene->stock_uv[2u * id] = f;
				scene->stock_uv[2u * id + 1u] = (float)j / (float)SILK_STOCKING_SADDLE_GRID_V;
			}
		/* The original pelvic saddle chart reverses the regular grid winding. */
		for (j = 0; j < SILK_STOCKING_SADDLE_GRID_V; j++)
			for (i = 0; i < SILK_STOCKING_SADDLE_GRID_U; i++)
			{
				uint32_t a = base + j * saddle_cols + i, b = a + saddle_cols;
				scene->stock_indices[cursor++] = a;
				scene->stock_indices[cursor++] = b + 1u;
				scene->stock_indices[cursor++] = a + 1u;
				scene->stock_indices[cursor++] = a;
				scene->stock_indices[cursor++] = b;
				scene->stock_indices[cursor++] = b + 1u;
			}
	}
	scene->stock_index_count = cursor;
}
