#include "silk.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* The following profile and shape functions are ported from silk.html.
 * Coordinates and landmarks are in the source model's world-space units. */
typedef SilkVec3 (*SilkPointFn)(void *, float, float);
typedef struct SilkPointContext
{
	int kind;
	int side;
} SilkPointContext;

static const float profile[][5] = {
	{0, .150f, .095f, .540f, -.245f},	  {.22f, .154f, .101f, .538f, -.258f},	{.48f, .184f, .142f, .528f, -.273f},
	{.69f, .228f, .195f, .502f, -.307f},  {.87f, .253f, .222f, .466f, -.326f},	{1.08f, .250f, .241f, .422f, -.313f},
	{1.37f, .227f, .265f, .375f, -.258f}, {1.50f, .224f, .291f, .353f, -.220f}, {1.62f, .232f, .311f, .343f, -.202f},
	{1.71f, .236f, .313f, .345f, -.202f}, {1.83f, .241f, .311f, .350f, -.212f}, {2.00f, .260f, .328f, .363f, -.234f},
	{2.26f, .298f, .367f, .382f, -.261f}, {2.54f, .346f, .396f, .401f, -.315f}, {2.79f, .389f, .409f, .421f, -.390f},
	{3.03f, .424f, .413f, .427f, -.453f}, {3.24f, .435f, .410f, .425f, -.498f}, {3.42f, .424f, .401f, .422f, -.508f},
	{3.65f, .405f, .386f, .414f, -.468f}, {3.92f, .380f, .350f, .400f, -.450f}};
static const float torso_sections[][5] = {{2.86f, .852f, .409f, -.450f, 0},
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
static const float thigh_arch[][5] = {{2.48f, .082f, .177f, .175f, 0},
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
#define PROFILE_COUNT ((unsigned)(sizeof(profile) / sizeof(profile[0])))
#define TORSO_COUNT ((unsigned)(sizeof(torso_sections) / sizeof(torso_sections[0])))
#define ARCH_COUNT ((unsigned)(sizeof(thigh_arch) / sizeof(thigh_arch[0])))
#define TORSO_HEIGHT 3.92f
#define LOWER_ABDOMEN_Y 4.004f
#define NAVEL_HEIGHT 4.187f
#define TORSO_FRAME_TOP (NAVEL_HEIGHT + .170f)
#define TORSO_MESH_TOP (TORSO_FRAME_TOP + .038f)
#define PI_F 3.14159265358979323846f
#define SQRT_HALF 0.7071067811865475f

static float clampf_s(float x, float a, float b)
{
	return x < a ? a : (x > b ? b : x);
}
static float smooth_s(float a, float b, float x)
{
	float t = clampf_s((x - a) / (b - a), 0, 1);
	return t * t * (3 - 2 * t);
}
static float gauss_s(float x, float c, float w)
{
	float q = (x - c) / w;
	return expf(-q * q);
}
static SilkVec3 v3(float x, float y, float z)
{
	SilkVec3 p = {x, y, z};
	return p;
}
static SilkVec3 sub3(SilkVec3 a, SilkVec3 b)
{
	return v3(a.x - b.x, a.y - b.y, a.z - b.z);
}
static SilkVec3 cross3(SilkVec3 a, SilkVec3 b)
{
	return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static void normalize3(SilkVec3 *v)
{
	float q = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
	if (q > 1e-12f)
	{
		v->x /= q;
		v->y /= q;
		v->z /= q;
	}
	else
		*v = v3(0, 0, 1);
}
static void normalize3_zero(SilkVec3 *v)
{
	float q = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
	if (q > 1e-12f)
	{
		v->x /= q;
		v->y /= q;
		v->z /= q;
	}
	else
		*v = v3(0.0f, 0.0f, 0.0f);
}


static float curve_sample(const float rows[][5], unsigned count, float x, unsigned column)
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
	t = clampf_s((x - rows[i][0]) / h, 0, 1);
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
static float sample_profile(float y, unsigned c)
{
	return curve_sample(profile, PROFILE_COUNT, y, c);
}
static float half_depth(float y)
{
	return .5f * (sample_profile(y, 2) - sample_profile(y, 4));
}
static void torso_section(float y, float *width, float *front, float *back)
{
	*width = curve_sample(torso_sections, TORSO_COUNT, y, 1);
	*front = curve_sample(torso_sections, TORSO_COUNT, y, 2);
	*back = curve_sample(torso_sections, TORSO_COUNT, y, 3);
}
static SilkVec3 pelvic_surface(float y, float sn, float cs)
{
	float width, frontZ, backZ, x, ax, mid, depth, front, back, shaped, height, seat, cheek, groove, sacrum, backArc,
		belly, iliac;
	torso_section(y, &width, &frontZ, &backZ);
	x = width * sn;
	ax = fabsf(x);
	mid = .5f * (frontZ + backZ);
	depth = .5f * (frontZ - backZ);
	front = fmaxf(0, cs);
	back = fmaxf(0, -cs);
	shaped = 1 - smooth_s(3.80f, 3.975f, y);
	height = 3.008f + .72f * (ax - .275f) * (ax - .275f) + .035f * gauss_s(ax, 0, .11f);
	seat = gauss_s(y, 3.38f, .52f) * smooth_s(height - .18f, height + .14f, y);
	cheek = .048f * gauss_s(ax, .34f, .32f) * seat;
	groove = (.148f * gauss_s(y, 3.31f, .36f) + .041f * gauss_s(y, 3.65f, .33f)) *
			 gauss_s(x, 0, .096f + .055f * smooth_s(3.30f, 3.87f, y));
	sacrum = .023f * gauss_s(y, 3.99f, .24f) * gauss_s(x, 0, .091f) +
			 .008f * gauss_s(y, 3.91f, .18f) * gauss_s(ax, .245f, .11f);
	backArc = powf(back, 1 - .27f * shaped);
	belly =
		.030f * gauss_s(x, 0, .39f) * gauss_s(y, 3.86f, .33f) + .012f * gauss_s(x, 0, .30f) * gauss_s(y, 3.54f, .25f);
	iliac = .023f * gauss_s(ax, .55f, .155f) * gauss_s(y, 4.00f, .25f);
	return v3(
		x, y, mid + depth * (front - backArc) + shaped * ((groove + sacrum - cheek) * back + (belly + iliac) * front));
}
static SilkVec3 half_pelvis(float y, int side, float sn, float cs)
{
	float theta = atan2f(cs, (float)side * sn);
	if (fabsf(theta) <= .75f * PI_F + 1e-8f)
	{
		float phi = theta * 2.0f / 3.0f;
		return pelvic_surface(y, (float)side * cosf(phi), sinf(phi));
	}
	{
		float z = pelvic_surface(y, 0, -1).z, anterior = pelvic_surface(y, 0, 1).z;
		return v3(0, y, z + (anterior - z) * clampf_s(.5f + cs * .70710678f, 0, 1));
	}
}
static float stance_height(float y, int side)
{
	return side < 0 ? .018f * (1 - smooth_s(2.76f, 3.19f, y)) : 0;
}
static float adductor_width(float y, float medial, float c)
{
	float gap = curve_sample(thigh_arch, ARCH_COUNT, y, 1),
		  rail = curve_sample(thigh_arch, ARCH_COUNT, y, c >= 0 ? 2 : 3), q = (1 - medial) / (1 - SQRT_HALF);
	return gap + (rail - gap) * q + .075f * fmaxf(0, q - 1) * fmaxf(0, q - 1);
}
static void leg_center(float y, int side, float *x, float *z)
{
	float bend = gauss_s(y, 1.60f, .70f), support = .407f + .063f * (1 - smooth_s(.32f, 1.64f, y)) -
													.044f * gauss_s(y, 1.63f, .56f) + .022f * smooth_s(2.10f, 3.23f, y);
	*x = (float)side * support + (side < 0 ? .009f * bend : 0);
	*z = .5f * (sample_profile(y, 2) + sample_profile(y, 4)) +
		 (side < 0 ? -.085f + .010f * bend : .018f) * (1 - smooth_s(2.53f, 3.09f, y));
}
static SilkVec3 thigh_surface(float u, float v, int side)
{
	float y = v * TORSO_HEIGHT, a = (u - .5f) * 2 * PI_F, s = sinf(a), c = cosf(a), medial = -s * (float)side;
	float rx = sample_profile(y, 1), rz = half_depth(y), cx, cz, anterior = fmaxf(0, c), posterior = fmaxf(0, -c);
	float joint = side < 0 ? 1.59f : 1.63f, height, halfFace, capRadius, facet, recess, quad, tibialRidge, thighPlane,
		  tendon, calfHeads, hamstrings, popliteal, calf, condyle;
	SilkVec3 point, upper;
	float blend, saddle, medialJoin, toSeat, toBelly, depthBlend, upperVolume, front, apron, underturn;
	leg_center(y, side, &cx, &cz);
	height = (y - joint) / .147f;
	halfFace = .32f + .18f * clampf_s((height + 1) * .5f, 0, 1);
	capRadius = hypotf((medial - .055f) / halfFace, height + .074f * medial);
	facet = .023f * expf(-powf(capRadius, 2.65f));
	recess = .023f * gauss_s(y, joint - .10f, .10f) * gauss_s(medial, -.50f, .25f) +
			 .015f * gauss_s(y, joint - .05f, .12f) * gauss_s(medial, .56f, .23f) +
			 .007f * gauss_s(y, joint - .15f, .065f) * gauss_s(medial, .12f, .36f);
	quad = .032f * gauss_s(y, joint + .24f, .18f) * gauss_s(medial, .58f, .34f);
	tibialRidge = .008f * gauss_s(y, joint - .245f, .145f) * gauss_s(medial, .065f, .24f);
	thighPlane = .014f * gauss_s(y, 2.39f, .39f) * gauss_s(medial, -.25f, .44f);
	tendon = .010f * gauss_s(y, 1.44f, .17f) * s * s;
	calfHeads = .026f * gauss_s(y, .97f, .24f) * gauss_s(medial, .44f, .27f) +
				.016f * gauss_s(y, 1.05f, .23f) * gauss_s(medial, -.40f, .27f);
	hamstrings =
		.016f * gauss_s(y, joint + .10f, .25f) * (gauss_s(medial, -.58f, .21f) + .78f * gauss_s(medial, .58f, .19f));
	popliteal = .020f * gauss_s(y, joint - .025f + .024f * medial, .15f) * gauss_s(medial, .03f, .58f);
	calf = .022f * gauss_s(y, .87f, .30f) * fmaxf(0, medial) + .014f * gauss_s(y, 1.07f, .24f) * fmaxf(0, -medial);
	condyle = (.010f + .005f * medial) * gauss_s(y, joint + .02f, .13f) * medial * medial;
	point = v3(cx + (rx + calf + condyle) * s,
			   y + stance_height(y, side),
			   cz + rz * c + (facet + quad + tibialRidge + thighPlane - recess - tendon) * anterior +
				   (popliteal - hamstrings - calfHeads) * posterior);
	if (y > 2.86f)
	{
		upper = half_pelvis(y, side, s, c);
		blend = smooth_s(2.86f, 3.68f, y);
		saddle = 3.255f + .016f * fminf(1, fabsf(c) / SQRT_HALF) -
				 (.036f + .033f * posterior) * smooth_s(.50f, .71f, medial) * smooth_s(.12f, .65f, fabsf(c));
		medialJoin = smooth_s(saddle - .139f, saddle, y) * smooth_s(.51f, .705f, medial);
		point.y += (y - point.y) * medialJoin;
		point.x += (upper.x - point.x) * blend;
		toSeat = smooth_s(2.87f, 3.44f, y);
		toBelly = smooth_s(2.86f, 3.57f, y);
		depthBlend = toBelly + (toSeat - toBelly) * posterior;
		point.z += (upper.z - point.z) * (depthBlend + (1 - depthBlend) * medialJoin);
		point.z -= .023f * gauss_s(y, 3.16f, .161f) * posterior;
		upperVolume = smooth_s(2.74f, 3.14f, y) * (1 - smooth_s(3.31f, 3.67f, y));
		point.z += .009f * upperVolume * gauss_s(medial, .10f, .82f) * anterior;
		if (y < 3.918f)
		{
			front = smooth_s(.015f, .24f, point.z);
			apron = .018f * gauss_s(point.x, 0, .29f) * gauss_s(y, 3.64f, .21f);
			underturn = .029f * gauss_s(point.x, 0, .23f) * gauss_s(y, 3.255f, .119f);
			point.z += front * (.62f * apron - underturn) * (1 - smooth_s(3.81f, 3.916f, y));
		}
	}
	if (medial > .42f && y > 2.48f && y < 3.68f)
	{
		float influence = smooth_s(2.48f, 2.71f, y) * smooth_s(.42f, SQRT_HALF - 1e-8f, medial),
			  inner = (float)side * adductor_width(y, medial, c), upperX = half_pelvis(y, side, s, c).x,
			  t = smooth_s(3.27f, 3.42f, y);
		point.x += influence * (inner + (upperX - inner) * t - point.x);
	}
	if (y > 2.96f && y < 3.62f)
	{
		float turn = smooth_s(2.96f, 3.13f, y) * (1 - smooth_s(3.15f, 3.61f, y));
		point.z -= (point.z + .034f) * turn * gauss_s(point.x, 0, .19f) * .33f;
	}
	return point;
}
static SilkVec3 silk_leg_point(float u, float v, int side, float gap);

/* Original silk.html tights chart: the two leg panels are cut at the
 * U-shaped opening and joined by a separate knitted saddle strip. */
#define SILK_SADDLE_ANGLE (0.75f * PI_F)
#define SILK_TIGHTS_TOP 4.015f
#define SILK_SADDLE_COURSE (114.0f * TORSO_HEIGHT / 140.0f)
static const float leg_opening[][5] = {
	{-180, 3.154f, 0, 0, 0},	{-163, 3.158f, 0, 0, 0},	 {-151, 3.168f, 0, 0, 0},	  {-142, 3.186f, 0, 0, 0},
	{-135, 3.211f, 0, 0, 0},	{-132.5f, 3.244f, 0, 0, 0},	 {-132.36f, 3.320f, 0, 0, 0}, {-131.75f, 3.428f, 0, 0, 0},
	{-131.3f, 3.485f, 0, 0, 0}, {-130.25f, 3.532f, 0, 0, 0}, {-128.7f, 3.570f, 0, 0, 0},  {-125.3f, 3.640f, 0, 0, 0},
	{-120.5f, 3.700f, 0, 0, 0}, {-114.5f, 3.750f, 0, 0, 0},	 {-103.8f, 3.800f, 0, 0, 0},  {-90, 3.840f, 0, 0, 0},
	{-76.6f, 3.860f, 0, 0, 0},	{-48, 3.881f, 0, 0, 0},		 {-22, 3.887f, 0, 0, 0},	  {0, 3.879f, 0, 0, 0},
	{24, 3.862f, 0, 0, 0},		{42.5f, 3.838f, 0, 0, 0},	 {53.6f, 3.800f, 0, 0, 0},	  {70.1f, 3.750f, 0, 0, 0},
	{83, 3.700f, 0, 0, 0},		{93.8f, 3.640f, 0, 0, 0},	 {105.3f, 3.550f, 0, 0, 0},	  {115, 3.440f, 0, 0, 0},
	{120.2f, 3.345f, 0, 0, 0},	{123.9f, 3.290f, 0, 0, 0},	 {128, 3.245f, 0, 0, 0},	  {135, 3.211f, 0, 0, 0},
	{143, 3.178f, 0, 0, 0},		{154, 3.162f, 0, 0, 0},		 {168, 3.155f, 0, 0, 0},	  {180, 3.154f, 0, 0, 0}};
#define OPENING_COUNT ((unsigned)(sizeof(leg_opening) / sizeof(leg_opening[0])))
static float silk_leg_azimuth(float u, int side)
{
	float a = (u - .5f) * 2.0f * PI_F;
	return atan2f(cosf(a), (float)side * sinf(a));
}
static float silk_cut_height(float theta)
{
	float degrees = atan2f(sinf(theta), cosf(theta)) * 180.0f / PI_F;
	return curve_sample(leg_opening, OPENING_COUNT, degrees, 1u);
}
static float silk_saddle_floor(float f)
{
	return silk_cut_height(SILK_SADDLE_ANGLE + (2.0f * PI_F - 2.0f * SILK_SADDLE_ANGLE) * f);
}
static float silk_inguinal_recess(float x, float y);
#define ARCH_SAMPLES 256u
static const float arch_center_y = 3.55f, arch_center_z = -.035f;
static float arch_offsets[ARCH_SAMPLES + 1u];
static int arch_offsets_ready;
typedef struct SilkArchSample
{
	float angle, radius;
} SilkArchSample;
static int silk_arch_compare(const void *a, const void *b)
{
	const SilkArchSample *x = (const SilkArchSample *)a, *y = (const SilkArchSample *)b;
	return (x->angle > y->angle) - (x->angle < y->angle);
}
static const float seat_sections[][5] = {{2.94f, .441f, .214f, .159f, 0},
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
#define SEAT_COUNT ((unsigned)(sizeof(seat_sections) / sizeof(seat_sections[0])))
static float silk_gluteal_fold(float ax)
{
	return 3.008f + .72f * (ax - .275f) * (ax - .275f) + .035f * gauss_s(ax, 0.0f, .11f);
}
static void silk_prepare_arch_offsets(void)
{
	SilkArchSample contour[323];
	unsigned count = 0u, i, k = 0u;
	if (arch_offsets_ready)
		return;
	for (i = 0; i <= 80u; i++)
	{
		float theta = -SILK_SADDLE_ANGLE;
		float y = 3.63f + (silk_saddle_floor(1.0f) - 3.63f) * (float)i / 80.0f;
		float u = .5f + atan2f(cosf(theta), sinf(theta)) / (2.0f * PI_F);
		SilkVec3 p = thigh_surface(u, y / TORSO_HEIGHT, 1);
		float z = p.z - arch_center_z, h = arch_center_y - p.y;
		contour[count].angle = atan2f(z, h);
		contour[count].radius = hypotf(z, h);
		++count;
	}
	for (i = 1; i <= 160u; i++)
	{
		float f = 1.0f - (float)i / 160.0f;
		float theta = SILK_SADDLE_ANGLE + (2.0f * PI_F - 2.0f * SILK_SADDLE_ANGLE) * f;
		float y = silk_saddle_floor(f);
		float u = .5f + atan2f(cosf(theta), sinf(theta)) / (2.0f * PI_F);
		SilkVec3 p = thigh_surface(u, y / TORSO_HEIGHT, 1);
		float z = p.z - arch_center_z, h = arch_center_y - p.y;
		contour[count].angle = atan2f(z, h);
		contour[count].radius = hypotf(z, h);
		++count;
	}
	for (i = 1; i <= 80u; i++)
	{
		float theta = SILK_SADDLE_ANGLE;
		float y = silk_saddle_floor(0.0f) + (3.63f - silk_saddle_floor(0.0f)) * (float)i / 80.0f;
		float u = .5f + atan2f(cosf(theta), sinf(theta)) / (2.0f * PI_F);
		SilkVec3 p = thigh_surface(u, y / TORSO_HEIGHT, 1);
		float z = p.z - arch_center_z, h = arch_center_y - p.y;
		contour[count].angle = atan2f(z, h);
		contour[count].radius = hypotf(z, h);
		++count;
	}
	qsort(contour, count, sizeof(contour[0]), silk_arch_compare);
	for (i = 0; i <= ARCH_SAMPLES; i++)
	{
		float angle = PI_F * ((float)i / (float)ARCH_SAMPLES - .5f), old, depth, radius;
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
		arch_offsets[i] = radius - old;
	}
	arch_offsets_ready = 1;
}
static SilkVec3 silk_leg_point(float u, float v, int side, float gap)
{
	SilkVec3 p = thigh_surface(u, v, side);
	float y = v * TORSO_HEIGHT;
	if (fabsf(p.x) < .33f && y > 2.96f && y < arch_center_y)
	{
		float h = arch_center_y - p.y, z = p.z - arch_center_z, r = hypotf(h, z);
		if (r > 1.0e-8f)
		{
			float coord =
				clampf_s((atan2f(z, h) / PI_F + .5f) * (float)ARCH_SAMPLES, 0.0f, (float)ARCH_SAMPLES - .00001f);
			unsigned i = (unsigned)floorf(coord);
			float offset = arch_offsets[i] + (arch_offsets[i + 1u] - arch_offsets[i]) * (coord - (float)i);
			float influence = (1.0f - smooth_s(.085f, .33f, fabsf(p.x))) * smooth_s(2.96f, 3.12f, y) *
							  (1.0f - smooth_s(3.43f, arch_center_y, y));
			p.y -= offset * influence * h / r;
			p.z += offset * influence * z / r;
		}
	}
	if (y > 2.94f && y < TORSO_HEIGHT)
	{
		float cosine = cosf((u - .5f) * 2.0f * PI_F), ax = fabsf(p.x), h = p.y;
		float front = smooth_s(.20f, .68f, cosine) * smooth_s(.043f, .12f, ax) * (1.0f - smooth_s(.34f, .55f, ax)) *
					  smooth_s(3.04f, 3.18f, h) * (1.0f - smooth_s(3.38f, 3.60f, h));
		if (front > 0.0f)
		{
			float cx, cz, dx, dh, thigh, belly, overlap, skin;
			leg_center(y, side, &cx, &cz);
			dx = (p.x - cx) / sample_profile(y, 1u);
			dh = (h - arch_center_y) / .396f;
			thigh = cz + half_depth(y) * sqrtf(fmaxf(0.0f, 1.0f - dx * dx));
			belly = arch_center_z + .454f * sqrtf(fmaxf(0.0f, 1.0f - dh * dh)) - .13f * ax * ax;
			overlap = fmaxf(0.0f, .072f - fabsf(thigh - belly));
			skin = fmaxf(thigh, belly) + overlap * overlap / (4.0f * .072f);
			p.z += .82f * front * (skin - p.z);
		}
		p.z -= smooth_s(.045f, .27f, p.z) * silk_inguinal_recess(p.x, h);
		{
			float under_seam = (1.0f - smooth_s(.060f, .205f, ax)) * (1.0f - smooth_s(3.28f, 3.50f, h));
			float rear = (1.0f - under_seam) * smooth_s(.23f, .68f, -cosine) * smooth_s(2.99f, 3.19f, h) *
						 (1.0f - smooth_s(3.79f, TORSO_HEIGHT, h)) * (1.0f - smooth_s(.47f, .69f, ax));
			if (rear > 0.0f)
			{
				float section_y = h - (silk_gluteal_fold(ax) - 3.008f) * (1.0f - smooth_s(3.18f, 3.49f, h));
				float peak = curve_sample(seat_sections, SEAT_COUNT, section_y, 1u);
				float inset = curve_sample(seat_sections, SEAT_COUNT, section_y, 2u);
				float breadth = curve_sample(seat_sections, SEAT_COUNT, section_y, 3u);
				float medial =
					.60f * expf(-powf(ax / (.64f * breadth), 1.55f)) + .40f * powf(fmaxf(0.0f, 1.0f - ax / .33f), 2.0f);
				float target = -peak + inset * medial + .91f * fmaxf(0.0f, ax - .30f) * fmaxf(0.0f, ax - .30f);
				p.z += rear * (target - p.z);
			}
		}
	}
	if (y > 2.84f && y < 3.42f && p.z < -.12f)
	{
		float ax = fabsf(p.x), fold_y = silk_gluteal_fold(ax);
		float span = smooth_s(.004f, .08f, ax) * (1.0f - smooth_s(.44f, .72f, ax));
		float back = smooth_s(.18f, .76f, -cosf((u - .5f) * 2.0f * PI_F));
		float turn = .016f * gauss_s(p.y, fold_y - .007f, .050f) - .009f * gauss_s(p.y, fold_y + .095f, .112f);
		p.z += span * back * turn * smooth_s(2.84f, 2.96f, y) * (1.0f - smooth_s(3.23f, 3.42f, y));
	}
	if (gap != 0.0f)
	{
		float cx, cz, medial = -sinf((u - .5f) * 2.0f * PI_F) * (float)side;
		float sewn = fmaxf(smooth_s(3.18f, 3.68f, y), smooth_s(3.03f, 3.31f, y) * smooth_s(.70f, .96f, medial));
		float dx, dz, r;
		leg_center(y, side, &cx, &cz);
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
static float silk_course_offset(float theta)
{
	float angle = fabsf(theta), end = theta < 0.0f ? -SILK_SADDLE_ANGLE : SILK_SADDLE_ANGLE;
	float cut = silk_cut_height(angle < SILK_SADDLE_ANGLE ? end : theta);
	return smooth_s(SILK_SADDLE_ANGLE - .30f, SILK_SADDLE_ANGLE, angle) * (cut - SILK_SADDLE_COURSE);
}
static float silk_course_height(float h, float offset)
{
	return h + offset * (1.0f - smooth_s(0.0f, .19f, fabsf(h - SILK_SADDLE_COURSE)));
}
static float silk_rise_height(float h)
{
	return h + (SILK_TIGHTS_TOP - TORSO_HEIGHT) * smooth_s(3.49f, TORSO_HEIGHT, h);
}
static float silk_brief_waist(float theta)
{
	float t = clampf_s(theta, -SILK_SADDLE_ANGLE, SILK_SADDLE_ANGLE) * 2.0f / 3.0f;
	float f = sinf(t), front = fmaxf(f, 0.0f), back = fmaxf(-f, 0.0f);
	return 3.914f - .302f * front * front - .092f * back * back * back +
		   .015f * (4.0f * back * back * (1.0f - back * back));
}
static float silk_inguinal_recess(float x, float y)
{
	float ax = fabsf(x), height = 3.14f + 1.34f * ax - .52f * ax * ax;
	float reach = smooth_s(.042f, .17f, ax) * (1.0f - smooth_s(.53f, .76f, ax));
	float width = .080f + .044f * ax;
	return .048f * reach * gauss_s(y, height, width) * (1.0f - smooth_s(3.83f, 3.916f, y));
}
static SilkVec3 silk_saddle_rail(float theta, int side, float y)
{
	if (y <= TORSO_HEIGHT)
	{
		float u = .5f + atan2f((float)side * cosf(theta), sinf(theta)) / (2.0f * PI_F);
		return silk_leg_point(u, y / TORSO_HEIGHT, side, 0.0f);
	}
	{
		float phi = clampf_s(theta, -SILK_SADDLE_ANGLE, SILK_SADDLE_ANGLE) * 2.0f / 3.0f;
		return pelvic_surface(y, (float)side * cosf(phi), sinf(phi));
	}
}
static SilkVec3 silk_tights_form(float theta, int side, float y)
{
	return silk_saddle_rail(theta, side, y);
}
static void silk_saddle_normal(float theta, float y, float *ny, float *nz)
{
	const float d = .0015f;
	float front = sinf(theta) > 0.0f ? 1.0f : -1.0f;
	float angle = fabsf(atan2f(sinf(theta), cosf(theta)));
	SilkVec3 along;
	if (angle >= SILK_SADDLE_ANGLE - .00001f && fabsf(y - silk_cut_height(theta)) < .0002f)
	{
		SilkVec3 a = silk_saddle_rail(theta + d, 1, silk_cut_height(theta + d));
		SilkVec3 b = silk_saddle_rail(theta - d, 1, silk_cut_height(theta - d));
		along = sub3(a, b);
	}
	else
	{
		SilkVec3 a = silk_saddle_rail(theta, y - d * front, 1);
		SilkVec3 b = silk_saddle_rail(theta, y + d * front, 1);
		along = sub3(a, b);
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
static SilkVec3 silk_tights_support(float theta, int side, float y)
{
	const float d = .002f;
	SilkVec3 p = silk_tights_form(theta, side, y);
	SilkVec3 across = sub3(silk_tights_form(theta + d, side, y), silk_tights_form(theta - d, side, y));
	SilkVec3 up = sub3(silk_tights_form(theta, side, y + d), silk_tights_form(theta, side, y - d));
	SilkVec3 n = cross3(across, up);
	n.x *= -(float)side;
	n.y *= -(float)side;
	n.z *= -(float)side;
	float medial = -cosf(theta), ax = fabsf(p.x), cut = silk_cut_height(theta), ny, nz;
	float seam = smooth_s(.48f, SQRT_HALF, medial) * smooth_s(cut - .10f, cut, y);
	if (seam > 0.0f && y < 3.444f)
	{
		silk_saddle_normal(theta, y, &ny, &nz);
		n = v3(n.x * (1.0f - .87f * seam),
			   n.y * (1.0f - .87f * seam) + ny * .87f * seam,
			   n.z * (1.0f - .87f * seam) + nz * .87f * seam);
	}
	n.x *= smooth_s(.0001f, .073f, ax);
	normalize3(&n);
	{
		float anterior = smooth_s(.06f, .29f, p.z) * (1.0f - smooth_s(.46f, .68f, ax)) * smooth_s(2.97f, 3.17f, p.y);
		float over = smooth_s(-.16f, .012f, y - cut) * (1.0f - smooth_s(-.020f, .075f, y - silk_brief_waist(theta)));
		n = v3(n.x * (1.0f - .82f * anterior),
			   n.y * (1.0f - .82f * anterior),
			   n.z * (1.0f - .82f * anterior) + .82f * anterior);
		normalize3(&n);
		p.x += n.x * (.004f + .019f * over);
		p.y += n.y * (.004f + .019f * over);
		p.z += n.z * (.004f + .019f * over);
		p.z += anterior * silk_inguinal_recess(p.x, p.y) -
			   over * .039f * gauss_s(p.x, 0.0f, .13f) * gauss_s(p.y, 3.48f, .30f) * smooth_s(.17f, .43f, -p.z);
	}
	return p;
}
static SilkVec3 silk_tights_point(float u, float v, int side)
{
	float theta = silk_leg_azimuth(u, side);
	float h = v * TORSO_HEIGHT;
	float y = silk_rise_height(silk_course_height(h, silk_course_offset(theta)));
	if (y < 2.94f)
		return silk_leg_point(u, y / TORSO_HEIGHT, side, .004f);
	return silk_tights_support(theta, side, y);
}
typedef struct SilkSaddleSection
{
	SilkVec3 a, b;
	float ny, nz, bow, relief, width;
} SilkSaddleSection;
static SilkSaddleSection silk_saddle_section(float theta, float y)
{
	SilkSaddleSection s;
	float ny, nz, d = .001f, u = .5f + atan2f(cosf(theta), sinf(theta)) / (2.0f * PI_F);
	SilkVec3 across, up, n;
	silk_saddle_normal(theta, y, &ny, &nz);
	s.a = silk_saddle_rail(theta, -1, y);
	s.b = silk_saddle_rail(theta, 1, y);
	s.width = s.b.x - s.a.x;
	across = sub3(silk_leg_point(u + d, y / TORSO_HEIGHT, 1, 0.0f), silk_leg_point(u - d, y / TORSO_HEIGHT, 1, 0.0f));
	up = sub3(silk_leg_point(u, (y + d) / TORSO_HEIGHT, 1, 0.0f), silk_leg_point(u, (y - d) / TORSO_HEIGHT, 1, 0.0f));
	n = cross3(across, up);
	normalize3(&n);
	{
		float slope = n.x / fmaxf(.20f, n.y * ny + n.z * nz);
		float limit = .62f + (.24f - .62f) * smooth_s(-.58f, .48f, nz) + .56f * gauss_s(nz, 0.0f, .43f);
		s.bow = .25f * s.width * limit * tanhf(slope / limit);
	}
	s.ny = ny;
	s.nz = nz;
	s.relief = .008f * smooth_s(.022f, .087f, s.width) * smooth_s(-.17f, -.030f, s.a.z) *
			   (1.0f - smooth_s(3.29f, 3.51f, s.a.y));
	return s;
}
static void silk_set_particle(SilkParticle *p, SilkVec3 v)
{
	p->position[0] = p->rest[0] = v.x;
	p->position[1] = p->rest[1] = v.y;
	p->position[2] = p->rest[2] = v.z;
	p->position[3] = p->rest[3] = 1.0f;
	p->velocity[0] = p->velocity[1] = p->velocity[2] = p->velocity[3] = 0.0f;
}
static float silk_abdomen_azimuth(float u)
{
	float signed_u = u * 2.0f - 1.0f, absolute = fabsf(signed_u);
	float angle = absolute < .32f ? absolute / .32f * .26f : .26f + (absolute - .32f) / .68f * (PI_F - .26f);
	return copysignf(angle, signed_u);
}
static SilkVec3 silk_abdomen_point(float u, float v)
{
	float angle = silk_abdomen_azimuth(u), sn = sinf(angle), cs = cosf(angle), y;
	float width, front, back, x, pz, dy, dx, front_weight, relief, ax, rise, belly;
	float rectus, midline, tendinous, oblique, furrow, abdominal_plane, pocket_width;
	float hollow, lid_y, hood, lower_fold;
	if (v < .23f)
		y = LOWER_ABDOMEN_Y + (NAVEL_HEIGHT - .095f - LOWER_ABDOMEN_Y) * (v / .23f);
	else if (v < .64f)
		y = (NAVEL_HEIGHT - .095f) + (NAVEL_HEIGHT + .115f - (NAVEL_HEIGHT - .095f)) * ((v - .23f) / .41f);
	else
		y = (NAVEL_HEIGHT + .115f) + (TORSO_MESH_TOP - (NAVEL_HEIGHT + .115f)) * ((v - .64f) / .36f);
	torso_section(y, &width, &front, &back);
	x = width * sn;
	pz = .5f * ((front + back) + (front - back) * cs);
	dy = y - NAVEL_HEIGHT;
	dx = x - .085f * dy;
	front_weight = smooth_s(.06f, .89f, cs);
	relief = smooth_s(LOWER_ABDOMEN_Y, NAVEL_HEIGHT + .06f, y);
	ax = fabsf(x);
	rise = smooth_s(-.115f, .755f, dy);
	belly = gauss_s(dy, .315f, .48f);
	rectus = .025f * gauss_s(ax, .12f + .052f * rise, .125f + .030f * rise) * belly;
	midline = .0065f * gauss_s(x, .004f * sinf(5.0f * y), .043f) * gauss_s(dy, .365f, .37f);
	tendinous = .007f * gauss_s(dy, .475f + .13f * ax, .040f) * gauss_s(ax, .16f, .12f);
	oblique = .021f * gauss_s(ax, .34f + .12f * rise, .128f) * gauss_s(dy, .275f, .39f);
	furrow = .009f * gauss_s(ax, .265f + .074f * rise, .060f) * gauss_s(dy, .325f, .35f);
	abdominal_plane =
		.016f * gauss_s(dy, .025f, .29f) * gauss_s(x, 0, .28f) + rectus - midline - tendinous + oblique - furrow;
	pocket_width = .015f + .008f * smooth_s(-.026f, .021f, dy);
	hollow = .026f * gauss_s(dx, 0, .032f) * gauss_s(dy, 0, .049f) +
			 .023f * gauss_s(dx, 0, pocket_width) * expf(-powf((dy - .005f) / .029f, 4.0f));
	lid_y = .026f - .009f * (dx / .030f) * (dx / .030f) + .07f * dx;
	hood = .010f * gauss_s(dx, .001f, .031f) * gauss_s(dy, lid_y, .0085f);
	lower_fold = .010f * gauss_s(dx, -.002f, .012f) * gauss_s(dy, -.014f, .014f);
	return v3(x, y, pz + front_weight * (relief * abdominal_plane - hollow + hood + lower_fold));
}
static SilkVec3 silk_body_point(void *opaque, float u, float v)
{
	SilkPointContext *ctx = (SilkPointContext *)opaque;
	if (ctx->kind == 0)
		return silk_leg_point(u, v, ctx->side, 0);
	if (ctx->kind == 1)
	{
		float start = (u - .5f) * 2.0f * PI_F;
		float finish = silk_abdomen_azimuth(u);
		float a = start + (finish - start) * v;
		float y = TORSO_HEIGHT + (LOWER_ABDOMEN_Y - TORSO_HEIGHT) * v;
		return pelvic_surface(y, sinf(a), cosf(a));
	}
	return silk_abdomen_point(u, v);
}
#define SKIRT_HULL_Y 144u
#define SKIRT_HULL_A 128u
#define SKIRT_MIN_Y 2.39f
#define SKIRT_MAX_Y 4.39f
typedef struct SilkSkirtContext
{
	float *radii, *hanging;
} SilkSkirtContext;
static float silk_waist_fit(float y)
{
	return smooth_s(3.626f, 3.875f, y);
}
static float silk_skirt_sample(const float *field, float x, float y, float z)
{
	const float center_z = -.048f;
	float fy = clampf_s(
		(y - SKIRT_MIN_Y) / (SKIRT_MAX_Y - SKIRT_MIN_Y) * (float)SKIRT_HULL_Y, 0.0f, (float)SKIRT_HULL_Y - .0001f);
	float az = atan2f(x, z - center_z) / (2.0f * PI_F);
	float fa = (az - floorf(az)) * (float)SKIRT_HULL_A;
	unsigned j = (unsigned)floorf(fy), i = (unsigned)floorf(fa);
	float u = fa - (float)i, v = fy - (float)j;
	unsigned o = j * (SKIRT_HULL_A + 1u) + i, k = o + SKIRT_HULL_A + 1u;
	float lo = field[o] + (field[o + 1u] - field[o]) * u;
	float hi = field[k] + (field[k + 1u] - field[k]) * u;
	return lo + (hi - lo) * v;
}
static void silk_build_skirt_hull(SilkSkirtContext *ctx)
{
	const unsigned stride = SKIRT_HULL_A + 1u;
	SilkVec3 rings[2u][SKIRT_HULL_A], liners[2u][SKIRT_HULL_A];
	float supports[SKIRT_HULL_A], sn[SKIRT_HULL_A], cs[SKIRT_HULL_A];
	unsigned j, a, k, i;
	float dy = (SKIRT_MAX_Y - SKIRT_MIN_Y) / (float)SKIRT_HULL_Y;
	ctx->radii = (float *)calloc((SKIRT_HULL_Y + 1u) * stride, sizeof(float));
	ctx->hanging = (float *)calloc((SKIRT_HULL_Y + 1u) * stride, sizeof(float));
	if (!ctx->radii || !ctx->hanging)
		return;
	for (a = 0; a < SKIRT_HULL_A; a++)
	{
		float angle = (float)a / (float)SKIRT_HULL_A * 2.0f * PI_F;
		sn[a] = sinf(angle);
		cs[a] = cosf(angle);
	}
	for (j = 0; j <= SKIRT_HULL_Y; j++)
	{
		float y = SKIRT_MIN_Y + dy * (float)j;
		unsigned ring_count;
		if (y <= TORSO_HEIGHT)
		{
			int side, leg = 0;
			ring_count = 2u;
			for (side = -1; side <= 1; side += 2, leg++)
			{
				for (a = 0; a < SKIRT_HULL_A; a++)
				{
					float u = (float)a / (float)SKIRT_HULL_A;
					float h = clampf_s(y - stance_height(y, side), 0.0f, TORSO_HEIGHT);
					unsigned iter;
					for (iter = 0; iter < 6u; iter++)
					{
						SilkVec3 p = silk_leg_point(u, h / TORSO_HEIGHT, side, .006f);
						if (fabsf(y - p.y) < .0001f)
						{
							rings[leg][a] = p;
							break;
						}
						h = clampf_s(h + y - p.y, 0.0f, TORSO_HEIGHT);
						if (iter == 5u)
							rings[leg][a] = p;
					}
					liners[leg][a] = silk_tights_support(silk_leg_azimuth(u, side), side, y);
				}
			}
		}
		else
		{
			ring_count = 1u;
			for (a = 0; a < SKIRT_HULL_A; a++)
				rings[0][a] = pelvic_surface(y, sn[a], cs[a]);
		}
		for (k = 0; k < SKIRT_HULL_A; k++)
		{
			float best = -1.0e20f;
			for (i = 0; i < ring_count; i++)
			{
				unsigned edge;
				for (edge = 0; edge < SKIRT_HULL_A; edge++)
				{
					SilkVec3 p = rings[i][edge];
					float q = sn[k] * p.x + cs[k] * (p.z + .048f);
					if (q > best)
						best = q;
				}
			}
			supports[k] = best;
		}
		for (a = 0; a < SKIRT_HULL_A; a++)
		{
			float hull = 1.0e20f, surface = 0.0f, liner = 0.0f;
			for (k = 0; k < SKIRT_HULL_A; k++)
			{
				float dot = sn[a] * sn[k] + cs[a] * cs[k];
				if (dot > .05f)
					hull = fminf(hull, supports[k] / dot);
			}
			/* Retain the exact body section inside its convex support hull. */
			for (i = 0; i < ring_count; i++)
			{
				unsigned edge;
				for (edge = 0; edge < SKIRT_HULL_A; edge++)
				{
					SilkVec3 p = rings[i][edge], q = rings[i][(edge + 1u) % SKIRT_HULL_A];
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
			/* The fitted hosiery section acts as the outer collision liner. */
			if (y <= TORSO_HEIGHT)
			{
				for (i = 0; i < 2u; i++)
				{
					unsigned edge;
					for (edge = 0; edge < SKIRT_HULL_A; edge++)
					{
						SilkVec3 p = liners[i][edge], q = liners[i][(edge + 1u) % SKIRT_HULL_A];
						float px = p.x, pz = p.z + .048f, dx = q.x - p.x, dz = q.z - p.z;
						float det = sn[a] * dz - cs[a] * dx;
						if (fabsf(det) > 1.0e-8f)
						{
							float t = (px * cs[a] - pz * sn[a]) / det;
							if (t >= 0.0f && t <= 1.0f)
								liner = fmaxf(liner, (px * dz - pz * dx) / det);
						}
					}
				}
			}
			{
				float bridge =
					.046f * fmaxf(-cs[a], 0.0f) * smooth_s(3.01f, 3.31f, y) * (1.0f - smooth_s(3.77f, 4.18f, y));
				float padding = .012f - .011f * silk_waist_fit(y);
				ctx->radii[j * stride + a] = fmaxf(fmaxf(surface, hull - bridge), liner) + padding;
			}
		}
		ctx->radii[j * stride + SKIRT_HULL_A] = ctx->radii[j * stride];
	}
	memcpy(ctx->hanging, ctx->radii, (SKIRT_HULL_Y + 1u) * stride * sizeof(float));
	for (j = SKIRT_HULL_Y; j > 0u; j--)
	{
		unsigned row = j - 1u;
		for (a = 0; a < SKIRT_HULL_A; a++)
		{
			unsigned id = row * stride + a;
			float slope = .052f + .036f * fabsf(sn[a]);
			ctx->hanging[id] = fmaxf(ctx->radii[id], ctx->hanging[id + stride] + slope * dy);
		}
		ctx->hanging[row * stride + SKIRT_HULL_A] = ctx->hanging[row * stride];
	}
}
float silk_waist_radius(float y, float nx, float nz)
{
	float width, front, back, depth, offset, a, b, disc;
	torso_section(y, &width, &front, &back);
	depth = .5f * (front - back);
	offset = -.048f - .5f * (front + back);
	a = (nx / width) * (nx / width) + (nz / depth) * (nz / depth);
	b = nz * offset / (depth * depth);
	disc = b * b + a * (1.0f - (offset / depth) * (offset / depth));
	return (-b + sqrtf(fmaxf(0.0f, disc))) / a;
}
static float silk_waist_support(const SilkSkirtContext *ctx, float y, float nx, float nz)
{
	float skin = silk_waist_radius(y, nx, nz);
	float layers = silk_skirt_sample(ctx->radii, nx, y, -.048f + nz);
	float top = 4.015f;
	return skin + fmaxf(0.0f, layers - skin) * (1.0f - smooth_s(top + .006f, top + .065f, y));
}
static float silk_fitted_waist_radius(const SilkSkirtContext *ctx, float y, float nx, float nz)
{
	float r = silk_waist_support(ctx, y, nx, nz), span = .021f;
	float chord = .5f * (silk_waist_support(ctx, y - span, nx, nz) + silk_waist_support(ctx, y + span, nx, nz));
	return r + clampf_s((chord - r) * .82f, -.001f, .0028f);
}
static float silk_fold_pleat(float phase, unsigned column)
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
	return curve_sample(folds, (unsigned)(sizeof(folds) / sizeof(folds[0])), phase, column);
}
static SilkVec3 silk_skirt_point(void *opaque, float u, float v)
{
	SilkSkirtContext *ctx = (SilkSkirtContext *)opaque;
	float sector = fminf(17.0f, floorf(u * 18.0f)), f = u * 18.0f - sector;
	float amount = (.99f - .42f * smooth_s(.36f, 1.0f, v)) * (1.0f - smooth_s(.82f, 1.0f, v));
	float phase = f + amount * (silk_fold_pleat(f, 1u) - f);
	float base = (sector + phase) / 18.0f * (2.0f * PI_F), drop = 1.0f - v,
		  layer = (silk_fold_pleat(f, 2u) + .109f) / .144f;
	float a = base + .130f + .050f * v + .030f * drop * sinf(3.0f * base + .62f) + .017f * drop * cosf(5.0f * base + v);
	float sx = sinf(a), cz = cosf(a),
		  arc = .047f * sinf(3.0f * a + .45f) + .024f * sinf(5.0f * a - 1.1f) + .013f * cosf(8.0f * a);
	float panel_sag = -.032f * powf(sinf(PI_F * clampf_s((f - .29f) / .71f, 0.0f, 1.0f)), 2.0f);
	float hip_curve = sinf(PI_F * v), width = 1.123f - .353f * v - .077f * v * v + .032f * hip_curve;
	float depth = .700f - .272f * v - .071f * v * v + .053f * hip_curve;
	float radius = hypotf(width * sx, depth * cz), nx = width * sx / radius, nz = depth * cz / radius;
	float front = nz / sqrtf(.55f * .55f * nx * nx + nz * nz);
	float waist_top = 4.038f + .066f * (1.0f - front * front) + .023f * (1.0f - front);
	float seam_y = 3.893f + .86f * (waist_top - 4.038f);
	float hem_balance = -.054f + .015f * (1.0f - cz) + .008f * sx * sx;
	float y = 2.978f + (seam_y - 2.978f) * v +
			  powf(drop, 1.35f) * (.56f * arc + .68f * panel_sag + .012f * (1.0f - layer) + hem_balance);
	float support = silk_skirt_sample(ctx->hanging, nx, y, -.048f + nz) + .023f;
	float lip = .128f * amount * (.94f + .06f * sinf(base * 3.0f + .4f));
	float gutter = radius - .099f * amount;
	float valley = .5f * (gutter + support + sqrtf((gutter - support) * (gutter - support) + .035f * .035f));
	float available = radius + .023f * amount - valley;
	float separation = clampf_s(available, .034f * amount, lip);
	float r = valley + separation * layer;
	float fitted = silk_waist_fit(y);
	if (fitted > 0.0f)
		r += (silk_fitted_waist_radius(ctx, y, nx, nz) + .006f - r) * fitted;
	return v3(nx * r, y, -.048f + nz * r);
}
static int silk_mesh_append(SilkMesh *mesh, uint32_t uc, uint32_t vc, SilkPointFn point, void *context)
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
static void silk_mesh_compute_normals(SilkMesh *mesh)
{
	uint32_t i;
	for (i = 0; i < mesh->index_count; i += 3)
	{
		uint32_t ia = mesh->indices[i], ib = mesh->indices[i + 1], ic = mesh->indices[i + 2];
		SilkVertex *a = &mesh->vertices[ia], *b = &mesh->vertices[ib], *c = &mesh->vertices[ic];
		SilkVec3 pa = v3(a->position[0], a->position[1], a->position[2]),
				 pb = v3(b->position[0], b->position[1], b->position[2]),
				 pc = v3(c->position[0], c->position[1], c->position[2]), n = cross3(sub3(pb, pa), sub3(pc, pa));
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
		SilkVec3 n = v3(v->normal[0], v->normal[1], v->normal[2]);
		normalize3(&n);
		v->normal[0] = n.x;
		v->normal[1] = n.y;
		v->normal[2] = n.z;
	}
}
static void silk_build_body(void *arg)
{
	SilkSceneData *scene = (SilkSceneData *)arg;
	SilkPointContext left = {0, -1}, right = {0, 1}, yoke = {1, 0}, abdomen = {2, 0};
	uint32_t first, i, j;

	first = scene->body.vertex_count;
	silk_mesh_append(&scene->body, 128, 140, silk_body_point, &left);
	for (i = first; i < scene->body.vertex_count; i++)
		scene->body.vertices[i].detail = -1.0f;

	first = scene->body.vertex_count;
	silk_mesh_append(&scene->body, 128, 140, silk_body_point, &right);
	for (i = first; i < scene->body.vertex_count; i++)
		scene->body.vertices[i].detail = 1.0f;

	first = scene->body.vertex_count;
	silk_mesh_append(&scene->body, 168, 22, silk_body_point, &yoke);
	for (j = 0u; j <= 22u; j++)
		for (i = 0u; i <= 168u; i++)
		{
			const float u = (float)i / 168.0f;
			const float v = (float)j / 22.0f;
			const float start = (u - 0.5f) * 2.0f * PI_F;
			const float finish = silk_abdomen_azimuth(u);
			SilkVertex *vertex = &scene->body.vertices[first + j * 169u + i];
			vertex->uv[0] = 0.5f + (start + (finish - start) * v) / (2.0f * PI_F);
			vertex->detail = 2.0f;
		}

	first = scene->body.vertex_count;
	silk_mesh_append(&scene->body, 168, 100, silk_body_point, &abdomen);
	for (j = 0u; j <= 100u; j++)
		for (i = 0u; i <= 168u; i++)
		{
			const float u = (float)i / 168.0f;
			SilkVertex *vertex = &scene->body.vertices[first + j * 169u + i];
			vertex->uv[0] = 0.5f + silk_abdomen_azimuth(u) / (2.0f * PI_F);
			vertex->uv[1] = (vertex->position[1] - LOWER_ABDOMEN_Y) / 1.72f;
			vertex->detail = 3.0f;
		}
	silk_mesh_compute_normals(&scene->body);
}
static void silk_build_skirt(void *arg)
{
	SilkSceneData *scene = (SilkSceneData *)arg;
	SilkSkirtContext ctx = {0};
	silk_build_skirt_hull(&ctx);
	if (ctx.radii && ctx.hanging)
	{
		silk_mesh_append(&scene->skirt, 576, 36, silk_skirt_point, &ctx);
		silk_mesh_compute_normals(&scene->skirt);
		if (scene->skirt.vertex_count && scene->skirt.index_count)
		{
			static const float sim_phases[9] = {0.0f, .065f, .14f, .24f, .30f, .40f, .50f, .67f, .86f};
			SilkVec3 sim_rest[SILK_SKIRT_SIM_U * (SILK_SKIRT_SIM_V + 1u)];
			unsigned row, col;
			/* Sample the analytic skirt surface at the original solver nodes. */
			for (row = 0u; row <= SILK_SKIRT_SIM_V; row++)
				for (col = 0u; col < SILK_SKIRT_SIM_U; col++)
				{
					float u = ((float)(col / 9u) + sim_phases[col % 9u]) / 18.0f;
					float v = (float)row / (float)SILK_SKIRT_SIM_V;
					sim_rest[row * SILK_SKIRT_SIM_U + col] = silk_skirt_point(&ctx, u, v);
				}
			silk_skirt_init(scene, ctx.radii, sim_rest);
		}
	}
	free(ctx.radii);
	free(ctx.hanging);
}
static void silk_build_stock_attributes(SilkSceneData *scene)
{
	const uint32_t cols = SILK_SOCK_U + 1u;
	const uint32_t grid = cols * (SILK_SOCK_V + 1u);
	const uint32_t saddle_cols = SILK_SADDLE_U + 1u;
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
			pa = v3(a->rest[0], a->rest[1], a->rest[2]);
			pb = v3(b->rest[0], b->rest[1], b->rest[2]);
			pc = v3(c->rest[0], c->rest[1], c->rest[2]);
			face_normal = cross3(sub3(pb, pa), sub3(pc, pa));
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

		if (id < SILK_LEG_PARTICLE_COUNT)
		{
			const uint32_t leg = id / grid;
			const uint32_t local = id - leg * grid;
			const uint32_t row = local / cols;
			const uint32_t column = local - row * cols;
			const uint32_t left_column = column == 0u ? SILK_SOCK_U - 1u : column - 1u;
			const uint32_t right_column = column == SILK_SOCK_U ? 1u : column + 1u;
			const uint32_t base = leg * grid + row * cols;

			left = base + left_column;
			right = base + right_column;
			down = row > 0u ? id - cols : id;
			up = row < SILK_SOCK_V ? id + cols : id;
		}
		else
		{
			const uint32_t local = id - SILK_LEG_PARTICLE_COUNT;
			const uint32_t row = local / saddle_cols;
			const uint32_t column = local - row * saddle_cols;
			const uint32_t base = SILK_LEG_PARTICLE_COUNT + row * saddle_cols;

			left = base + (column > 0u ? column - 1u : column);
			right = base + (column < SILK_SADDLE_U ? column + 1u : column);
			down = row > 0u ? id - saddle_cols : id;
			up = row < SILK_SADDLE_V ? id + saddle_cols : id;
		}

		p = v3(scene->particles[id].rest[0], scene->particles[id].rest[1], scene->particles[id].rest[2]);
		across = sub3(v3(scene->particles[right].rest[0],
							 scene->particles[right].rest[1],
							 scene->particles[right].rest[2]),
					  v3(scene->particles[left].rest[0],
							 scene->particles[left].rest[1],
							 scene->particles[left].rest[2]));
		vertical = sub3(v3(scene->particles[up].rest[0],
							   scene->particles[up].rest[1],
							   scene->particles[up].rest[2]),
						 v3(scene->particles[down].rest[0],
							   scene->particles[down].rest[1],
							   scene->particles[down].rest[2]));
		normal = vertex_normals != NULL ? vertex_normals[id] : cross3(across, vertical);
		if (scene->stock_stitch_ids != NULL && scene->stitch_nodes != NULL && scene->stitch_faces != NULL)
		{
			const uint32_t node_id = scene->stock_stitch_ids[id];
			if (node_id < scene->stitch_node_count)
			{
				const SilkStitchNode *node = &scene->stitch_nodes[node_id];
				if (node->copy_count > 1u && node->face_count > 0u)
				{
					uint32_t face_index;
					normal = v3(0.0f, 0.0f, 0.0f);
					for (face_index = 0u; face_index < node->face_count; face_index++)
					{
						const SilkStitchFace *face = &scene->stitch_faces[node->face_offset + face_index];
						const SilkParticle *a = &scene->particles[face->a];
						const SilkParticle *b = &scene->particles[face->b];
						const SilkParticle *c = &scene->particles[face->c];
						SilkVec3 pa = v3(a->rest[0], a->rest[1], a->rest[2]);
						SilkVec3 pb = v3(b->rest[0], b->rest[1], b->rest[2]);
						SilkVec3 pc = v3(c->rest[0], c->rest[1], c->rest[2]);
						SilkVec3 face_normal = cross3(sub3(pb, pa), sub3(pc, pa));
						normal.x += face_normal.x;
						normal.y += face_normal.y;
						normal.z += face_normal.z;
					}
				}
			}
		}
		normalize3_zero(&normal);
		wale = vertical;
		normalize3_zero(&wale);

		blend = smooth_s(2.96f, 3.15f, p.y);
		axis = v3(0.0f, normal.z, -normal.y);
		if (axis.x * axis.x + axis.y * axis.y + axis.z * axis.z < 0.05f)
			axis = v3(-normal.x * normal.y, 1.0f - normal.y * normal.y, -normal.z * normal.y);
		normalize3_zero(&axis);
		if (axis.x * wale.x + axis.y * wale.y + axis.z * wale.z < 0.0f)
			axis = v3(-axis.x, -axis.y, -axis.z);
		wale = v3(wale.x + (axis.x - wale.x) * blend,
				  wale.y + (axis.y - wale.y) * blend,
				  wale.z + (axis.z - wale.z) * blend);
		normalize3_zero(&wale);

		attribute->rest_wale[0] = wale.x;
		attribute->rest_wale[1] = wale.y;
		attribute->rest_wale[2] = wale.z;
		attribute->rise_weave[0] = 0.5f + 0.43f * p.x;
		attribute->rise_weave[1] = 0.84f + 0.13f * atan2f(p.z + 0.055f, 3.65f - p.y);
		attribute->rise_weave[2] = blend * (1.0f - smooth_s(.13f, .31f, fabsf(p.x)));
	}
	free(vertex_normals);
}

static void silk_build_stockings(void *arg)
{
	SilkSceneData *scene = (SilkSceneData *)arg;
	const uint32_t cols = SILK_SOCK_U + 1u, rows = SILK_SOCK_V + 1u;
	const uint32_t grid = cols * rows, leg_count = 2u * grid;
	const uint32_t saddle_cols = SILK_SADDLE_U + 1u, saddle_rows = SILK_SADDLE_V + 1u;
	const uint32_t saddle_count = saddle_cols * saddle_rows, total = leg_count + saddle_count;
	const uint32_t index_capacity = 2u * SILK_SOCK_U * SILK_SOCK_V * 6u + SILK_SADDLE_U * SILK_SADDLE_V * 6u;
	const uint32_t saddle_start = (uint32_t)floorf(3.18f / TORSO_HEIGHT * (float)SILK_SOCK_V + .5f);
	const uint32_t saddle_end = (uint32_t)ceilf(3.42f / TORSO_HEIGHT * (float)SILK_SOCK_V);
	SilkSaddleSection sections[SILK_SADDLE_V + 1u];
	float section_theta[SILK_SADDLE_V + 1u], section_y[SILK_SADDLE_V + 1u];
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
				float u = (float)i / (float)SILK_SOCK_U, v = (float)j / (float)SILK_SOCK_V;
				SilkVec3 p = silk_tights_point(u, v, side);
				silk_set_particle(&scene->particles[id], p);
				scene->stock_uv[2u * id] = u;
				scene->stock_uv[2u * id + 1u] = v;
			}
		for (j = 0; j < SILK_SOCK_V; j++)
			for (i = 0; i < SILK_SOCK_U; i++)
			{
				float u = ((float)i + .5f) / (float)SILK_SOCK_U;
				float theta = silk_leg_azimuth(u, side);
				uint32_t a = base + j * cols + i, b = a + cols;
				if (j >= saddle_start && fabsf(theta) > SILK_SADDLE_ANGLE)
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
		float theta = SILK_SADDLE_ANGLE;
		section_theta[row] = theta;
		section_y[row] = silk_course_height((float)j * TORSO_HEIGHT / (float)SILK_SOCK_V, silk_course_offset(theta));
		sections[row] = silk_saddle_section(section_theta[row], section_y[row]);
		row++;
	}
	for (j = 0; j <= 2u * SILK_SADDLE_U; j++)
	{
		float f = (float)j / (float)(2u * SILK_SADDLE_U);
		float theta = SILK_SADDLE_ANGLE + (2.0f * PI_F - 2.0f * SILK_SADDLE_ANGLE) * f;
		section_theta[row] = theta;
		section_y[row] = silk_cut_height(theta);
		sections[row] = silk_saddle_section(theta, section_y[row]);
		row++;
	}
	for (j = saddle_start + 1u; j <= saddle_end; j++)
	{
		float theta = -SILK_SADDLE_ANGLE;
		section_theta[row] = theta;
		section_y[row] = silk_course_height((float)j * TORSO_HEIGHT / (float)SILK_SOCK_V, silk_course_offset(theta));
		sections[row] = silk_saddle_section(theta, section_y[row]);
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
				float f = (float)i / (float)SILK_SADDLE_U, arch = 4.0f * f * (1.0f - f);
				float x = (f - .5f) * sections[j].width;
				float lift = arch * (sections[j].bow - sections[j].relief * arch * gauss_s(x, 0.0f, .029f));
				SilkVec3 p = v3(sections[j].a.x + (sections[j].b.x - sections[j].a.x) * f,
								sections[j].a.y + (sections[j].b.y - sections[j].a.y) * f + sections[j].ny * lift,
								sections[j].a.z + (sections[j].b.z - sections[j].a.z) * f + sections[j].nz * lift);
				silk_set_particle(&scene->particles[id], p);
				scene->stock_uv[2u * id] = f;
				scene->stock_uv[2u * id + 1u] = (float)j / (float)SILK_SADDLE_V;
			}
		/* The original pelvic saddle chart reverses the regular grid winding. */
		for (j = 0; j < SILK_SADDLE_V; j++)
			for (i = 0; i < SILK_SADDLE_U; i++)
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
void silk_scene_build(SilkSceneData *scene)
{
	if (!scene)
		return;
	ZeroMemory(scene, sizeof(*scene));
	silk_prepare_arch_offsets();
	if (!silk_jobs_init(0))
	{
		silk_build_body(scene);
		silk_build_stockings(scene);
		silk_build_skirt(scene);
		if (!silk_stitch_build(scene))
			OutputDebugStringA("Silk: shared stocking topology could not be constructed.\n");
		silk_build_stock_attributes(scene);
		return;
	}
	{
		int a = silk_jobs_submit(silk_build_body, scene);
		int b = silk_jobs_submit(silk_build_stockings, scene);
		silk_jobs_wait();
		if (!a)
			silk_build_body(scene);
		if (!b)
			silk_build_stockings(scene);
		silk_build_skirt(scene);
		if (!silk_stitch_build(scene))
			OutputDebugStringA("Silk: shared stocking topology could not be constructed.\n");
		silk_build_stock_attributes(scene);
	}
}
void silk_scene_destroy(SilkSceneData *scene)
{
	if (!scene)
		return;
	silk_jobs_shutdown();
	silk_skirt_destroy(scene);
	silk_stitch_destroy(scene);
	free(scene->body.vertices);
	free(scene->body.indices);
	free(scene->skirt.vertices);
	free(scene->skirt.indices);
	free(scene->particles);
	free(scene->stock_uv);
	free(scene->stock_attributes);
	free(scene->stock_indices);
	ZeroMemory(scene, sizeof(*scene));
}