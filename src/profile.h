#ifndef SILK_PROFILE_H
#define SILK_PROFILE_H

#include "geometry.h"

#define SILK_PROFILE_LEG_POINT_COUNT 20u
#define SILK_PROFILE_LEG_COLUMN_COUNT 4u
#define SILK_PROFILE_TORSO_POINT_COUNT 14u
#define SILK_PROFILE_TORSO_COLUMN_COUNT 3u
#define SILK_PROFILE_THIGH_ARCH_POINT_COUNT 12u
#define SILK_PROFILE_THIGH_ARCH_COLUMN_COUNT 3u
#define SILK_PROFILE_SEAT_POINT_COUNT 11u
#define SILK_PROFILE_SEAT_COLUMN_COUNT 3u

typedef enum SilkLegProfileColumn
{
	SILK_LEG_PROFILE_HALF_WIDTH = 0,
	SILK_LEG_PROFILE_FRONT = 1,
	SILK_LEG_PROFILE_CENTER = 2,
	SILK_LEG_PROFILE_BACK = 3
} SilkLegProfileColumn;

typedef enum SilkTorsoProfileColumn
{
	SILK_TORSO_PROFILE_WIDTH = 0,
	SILK_TORSO_PROFILE_FRONT = 1,
	SILK_TORSO_PROFILE_BACK = 2
} SilkTorsoProfileColumn;

typedef enum SilkThighArchColumn
{
	SILK_THIGH_ARCH_GAP = 0,
	SILK_THIGH_ARCH_POSITIVE_RAIL = 1,
	SILK_THIGH_ARCH_NEGATIVE_RAIL = 2
} SilkThighArchColumn;

typedef enum SilkSeatProfileColumn
{
	SILK_SEAT_PROFILE_PEAK = 0,
	SILK_SEAT_PROFILE_INSET = 1,
	SILK_SEAT_PROFILE_BREADTH = 2
} SilkSeatProfileColumn;

typedef struct SilkProfileSet
{
	float leg_slopes[SILK_PROFILE_LEG_POINT_COUNT * SILK_PROFILE_LEG_COLUMN_COUNT];
	float torso_slopes[SILK_PROFILE_TORSO_POINT_COUNT * SILK_PROFILE_TORSO_COLUMN_COUNT];
	float thigh_arch_slopes[SILK_PROFILE_THIGH_ARCH_POINT_COUNT * SILK_PROFILE_THIGH_ARCH_COLUMN_COUNT];
	float seat_slopes[SILK_PROFILE_SEAT_POINT_COUNT * SILK_PROFILE_SEAT_COLUMN_COUNT];
	int initialized;
} SilkProfileSet;

int silk_profile_initialize(SilkProfileSet *profiles);
int silk_profile_get_leg_curve(const SilkProfileSet *profiles, SilkCurveView *curve);
int silk_profile_get_torso_curve(const SilkProfileSet *profiles, SilkCurveView *curve);
int silk_profile_get_thigh_arch_curve(const SilkProfileSet *profiles, SilkCurveView *curve);
int silk_profile_get_seat_curve(const SilkProfileSet *profiles, SilkCurveView *curve);

#endif
