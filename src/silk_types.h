#ifndef SILK_TYPES_H
#define SILK_TYPES_H

typedef struct SilkVec3
{
	float x;
	float y;
	float z;
} SilkVec3;

/* Source-derived rigid transform for the body group: Z rotation plus world-X translation. */
typedef struct SilkBodyTransform
{
	float rotation_z_radians;
	float translation_x;
} SilkBodyTransform;

#endif
