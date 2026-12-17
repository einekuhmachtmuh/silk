#include "profile.h"

#include <string.h>

/* Source: silk.html profile[] and torsoSections[]; values remain in model-space units. */
#define SILK_PROFILE_NAVEL_HEIGHT 4.187f
#define SILK_PROFILE_TORSO_FRAME_TOP_OFFSET 0.170f
#define SILK_PROFILE_TORSO_MESH_TOP_OFFSET 0.038f
#define SILK_PROFILE_TORSO_MESH_TOP \
	(SILK_PROFILE_NAVEL_HEIGHT + SILK_PROFILE_TORSO_FRAME_TOP_OFFSET + SILK_PROFILE_TORSO_MESH_TOP_OFFSET)

static const float silk_profile_leg_landmark_x[SILK_PROFILE_LEG_POINT_COUNT] = {
	0.0f, 0.22f, 0.48f, 0.69f, 0.87f,
	1.08f, 1.37f, 1.50f, 1.62f, 1.71f,
	1.83f, 2.00f, 2.26f, 2.54f, 2.79f,
	3.03f, 3.24f, 3.42f, 3.65f, 3.92f
};

/* Columns: half width, front boundary, horizontal center, back boundary. */
static const float silk_profile_leg_values[SILK_PROFILE_LEG_POINT_COUNT * SILK_PROFILE_LEG_COLUMN_COUNT] = {
	0.150f, 0.095f, 0.540f, -0.245f,
	0.154f, 0.101f, 0.538f, -0.258f,
	0.184f, 0.142f, 0.528f, -0.273f,
	0.228f, 0.195f, 0.502f, -0.307f,
	0.253f, 0.222f, 0.466f, -0.326f,
	0.250f, 0.241f, 0.422f, -0.313f,
	0.227f, 0.265f, 0.375f, -0.258f,
	0.224f, 0.291f, 0.353f, -0.220f,
	0.232f, 0.311f, 0.343f, -0.202f,
	0.236f, 0.313f, 0.345f, -0.202f,
	0.241f, 0.311f, 0.350f, -0.212f,
	0.260f, 0.328f, 0.363f, -0.234f,
	0.298f, 0.367f, 0.382f, -0.261f,
	0.346f, 0.396f, 0.401f, -0.315f,
	0.389f, 0.409f, 0.421f, -0.390f,
	0.424f, 0.413f, 0.427f, -0.453f,
	0.435f, 0.410f, 0.425f, -0.498f,
	0.424f, 0.401f, 0.422f, -0.508f,
	0.405f, 0.386f, 0.414f, -0.468f,
	0.380f, 0.350f, 0.400f, -0.450f
};

static const float silk_profile_torso_landmark_x[SILK_PROFILE_TORSO_POINT_COUNT] = {
	2.86f, 2.98f, 3.12f, 3.26f, 3.39f, 3.51f, 3.65f,
	3.80f, 3.92f, 4.01f, 4.115f, SILK_PROFILE_NAVEL_HEIGHT,
	4.32f, SILK_PROFILE_TORSO_MESH_TOP
};

/* Columns: width, front boundary, back boundary. */
static const float silk_profile_torso_values[SILK_PROFILE_TORSO_POINT_COUNT * SILK_PROFILE_TORSO_COLUMN_COUNT] = {
	0.852f, 0.409f, -0.450f,
	0.867f, 0.411f, -0.507f,
	0.878f, 0.411f, -0.567f,
	0.876f, 0.410f, -0.612f,
	0.861f, 0.407f, -0.633f,
	0.839f, 0.407f, -0.632f,
	0.798f, 0.413f, -0.597f,
	0.745f, 0.427f, -0.545f,
	0.700f, 0.436f, -0.456f,
	0.652f, 0.432f, -0.365f,
	0.602f, 0.417f, -0.308f,
	0.566f, 0.405f, -0.291f,
	0.521f, 0.389f, -0.286f,
	0.515f, 0.385f, -0.290f
};


/* Source: silk.html thighArch; columns are gap and the two cosine-side rails. */
static const float silk_profile_thigh_arch_landmark_x[SILK_PROFILE_THIGH_ARCH_POINT_COUNT] = {
	2.48f, 2.70f, 2.87f, 2.99f, 3.09f, 3.145f,
	3.185f, 3.23f, 3.27f, 3.32f, 3.37f, 3.42f
};

static const float silk_profile_thigh_arch_values[SILK_PROFILE_THIGH_ARCH_POINT_COUNT * SILK_PROFILE_THIGH_ARCH_COLUMN_COUNT] = {
	0.082f, 0.177f, 0.175f,
	0.057f, 0.153f, 0.146f,
	0.045f, 0.137f, 0.122f,
	0.044f, 0.124f, 0.096f,
	0.048f, 0.111f, 0.068f,
	0.054f, 0.103f, 0.049f,
	0.055f, 0.091f, 0.037f,
	0.045f, 0.078f, 0.033f,
	0.031f, 0.066f, 0.027f,
	0.016f, 0.049f, 0.020f,
	0.005f, 0.029f, 0.013f,
	0.000f, 0.000f, 0.000f
};

/* Source: silk.html seatSections; columns are peak, inset and lateral breadth. */
static const float silk_profile_seat_landmark_x[SILK_PROFILE_SEAT_POINT_COUNT] = {
	2.94f, 3.00f, 3.065f, 3.16f, 3.28f, 3.40f,
	3.47f, 3.56f, 3.68f, 3.81f, 3.92f
};

static const float silk_profile_seat_values[SILK_PROFILE_SEAT_POINT_COUNT * SILK_PROFILE_SEAT_COLUMN_COUNT] = {
	0.441f, 0.214f, 0.159f,
	0.456f, 0.236f, 0.156f,
	0.508f, 0.267f, 0.151f,
	0.568f, 0.279f, 0.146f,
	0.620f, 0.242f, 0.136f,
	0.650f, 0.202f, 0.123f,
	0.654f, 0.180f, 0.119f,
	0.644f, 0.152f, 0.122f,
	0.605f, 0.112f, 0.133f,
	0.536f, 0.078f, 0.148f,
	0.476f, 0.052f, 0.159f
};

int silk_profile_initialize(SilkProfileSet *profiles)
{
	SilkProfileSet initialized_profiles;

	if (profiles == NULL)
		return 0;

	memset(&initialized_profiles, 0, sizeof(initialized_profiles));
	if (!silk_geometry_build_curve_slopes(
			silk_profile_leg_landmark_x,
			silk_profile_leg_values,
			SILK_PROFILE_LEG_POINT_COUNT,
			SILK_PROFILE_LEG_COLUMN_COUNT,
			initialized_profiles.leg_slopes))
		return 0;

	if (!silk_geometry_build_curve_slopes(
			silk_profile_torso_landmark_x,
			silk_profile_torso_values,
			SILK_PROFILE_TORSO_POINT_COUNT,
			SILK_PROFILE_TORSO_COLUMN_COUNT,
			initialized_profiles.torso_slopes))
		return 0;

	if (!silk_geometry_build_curve_slopes(
			silk_profile_thigh_arch_landmark_x,
			silk_profile_thigh_arch_values,
			SILK_PROFILE_THIGH_ARCH_POINT_COUNT,
			SILK_PROFILE_THIGH_ARCH_COLUMN_COUNT,
			initialized_profiles.thigh_arch_slopes))
		return 0;

	if (!silk_geometry_build_curve_slopes(
			silk_profile_seat_landmark_x,
			silk_profile_seat_values,
			SILK_PROFILE_SEAT_POINT_COUNT,
			SILK_PROFILE_SEAT_COLUMN_COUNT,
			initialized_profiles.seat_slopes))
		return 0;

	initialized_profiles.initialized = 1;
	*profiles = initialized_profiles;
	return 1;
}

int silk_profile_get_leg_curve(const SilkProfileSet *profiles, SilkCurveView *curve)
{
	SilkCurveView view;

	if (profiles == NULL || curve == NULL || profiles->initialized != 1)
		return 0;

	view.landmark_x = silk_profile_leg_landmark_x;
	view.values = silk_profile_leg_values;
	view.slopes = profiles->leg_slopes;
	view.point_count = SILK_PROFILE_LEG_POINT_COUNT;
	view.column_count = SILK_PROFILE_LEG_COLUMN_COUNT;
	*curve = view;
	return 1;
}

int silk_profile_get_torso_curve(const SilkProfileSet *profiles, SilkCurveView *curve)
{
	SilkCurveView view;

	if (profiles == NULL || curve == NULL || profiles->initialized != 1)
		return 0;

	view.landmark_x = silk_profile_torso_landmark_x;
	view.values = silk_profile_torso_values;
	view.slopes = profiles->torso_slopes;
	view.point_count = SILK_PROFILE_TORSO_POINT_COUNT;
	view.column_count = SILK_PROFILE_TORSO_COLUMN_COUNT;
	*curve = view;
	return 1;
}

int silk_profile_get_thigh_arch_curve(const SilkProfileSet *profiles, SilkCurveView *curve)
{
	SilkCurveView view;

	if (profiles == NULL || curve == NULL || profiles->initialized != 1)
		return 0;

	view.landmark_x = silk_profile_thigh_arch_landmark_x;
	view.values = silk_profile_thigh_arch_values;
	view.slopes = profiles->thigh_arch_slopes;
	view.point_count = SILK_PROFILE_THIGH_ARCH_POINT_COUNT;
	view.column_count = SILK_PROFILE_THIGH_ARCH_COLUMN_COUNT;
	*curve = view;
	return 1;
}

int silk_profile_get_seat_curve(const SilkProfileSet *profiles, SilkCurveView *curve)
{
	SilkCurveView view;

	if (profiles == NULL || curve == NULL || profiles->initialized != 1)
		return 0;

	view.landmark_x = silk_profile_seat_landmark_x;
	view.values = silk_profile_seat_values;
	view.slopes = profiles->seat_slopes;
	view.point_count = SILK_PROFILE_SEAT_POINT_COUNT;
	view.column_count = SILK_PROFILE_SEAT_COLUMN_COUNT;
	*curve = view;
	return 1;
}
