#ifndef SILK_MATH_H
#define SILK_MATH_H

#include "silk_types.h"

int silk_math_is_finite_float(float value);
int silk_math_clamp_float(float value, float lower, float upper, float *result);
int silk_math_smoothstep(float lower, float upper, float value, float *result);
int silk_math_gaussian_weight(float value, float center, float width, float *result);

SilkVec3 silk_math_cross_vec3(SilkVec3 left, SilkVec3 right);
float silk_math_dot_vec3(SilkVec3 left, SilkVec3 right);
int silk_math_normalize_vec3(SilkVec3 value, SilkVec3 *result);

#endif
