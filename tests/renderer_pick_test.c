#include "renderer.h"

#include <float.h>
#include <math.h>
#include <stdio.h>

static int silk_test_camera_pitch_clamp(void)
{
	const float in_range = 0.58f;
	const float outside_positive = 2.0f;
	const float outside_negative = -2.0f;

	if (silk_renderer_clamp_camera_pitch(in_range) != in_range)
	{
		fprintf(stderr, "Camera pitch clamp changed an in-range angle.\n");
		return 0;
	}
	if (silk_renderer_clamp_camera_pitch(outside_positive) != SILK_RENDERER_MAX_PITCH_RADIANS ||
		silk_renderer_clamp_camera_pitch(outside_negative) != -SILK_RENDERER_MAX_PITCH_RADIANS)
	{
		fprintf(stderr, "Camera pitch clamp did not enforce the symmetric pole guard.\n");
		return 0;
	}
	if (silk_renderer_clamp_camera_pitch(FLT_MAX) != SILK_RENDERER_MAX_PITCH_RADIANS ||
		silk_renderer_clamp_camera_pitch(-FLT_MAX) != -SILK_RENDERER_MAX_PITCH_RADIANS)
	{
		fprintf(stderr, "Camera pitch clamp failed for large finite input.\n");
		return 0;
	}
	if (silk_renderer_clamp_camera_pitch(NAN) != 0.0f ||
		silk_renderer_clamp_camera_pitch(INFINITY) != 0.0f ||
		silk_renderer_clamp_camera_pitch(-INFINITY) != 0.0f)
	{
		fprintf(stderr, "Camera pitch clamp did not reset non-finite input to zero.\n");
		return 0;
	}
	return 1;
}

static int silk_test_camera_vectors_are_finite(void)
{
	static const float pitch_values[] = {
		-FLT_MAX, -SILK_RENDERER_MAX_PITCH_RADIANS, -0.58f, 0.0f, 0.58f,
		SILK_RENDERER_MAX_PITCH_RADIANS, FLT_MAX, NAN, INFINITY, -INFINITY};
	static const float yaw_values[] = {0.0f, 6.28318530718f * 1200.0f, -6.28318530718f * 37.0f, 1000000.0f};
	const SilkSceneData scene = {0};
	const SilkVec3 origin = {0.7f, 1.2f, -0.4f};
	SilkRenderer renderer = {0};
	uint32_t pitch_index, yaw_index;

	renderer.initialized = 1;
	renderer.width = 1280u;
	renderer.height = 900u;
	renderer.distance = 7.0f;

	for (yaw_index = 0u; yaw_index < (uint32_t)(sizeof(yaw_values) / sizeof(yaw_values[0])); yaw_index++)
	{
		renderer.yaw = yaw_values[yaw_index];
		for (pitch_index = 0u; pitch_index < (uint32_t)(sizeof(pitch_values) / sizeof(pitch_values[0])); pitch_index++)
		{
			SilkPickHit hit;
			SilkVec3 drag_target, skirt_delta;

			renderer.pitch = pitch_values[pitch_index];
			if (silk_renderer_pick_surface(&renderer, &scene, 640, 450, &hit) != 0 ||
				hit.surface != SILK_PICK_SURFACE_NONE)
			{
				fprintf(stderr, "Empty-scene camera pick returned an unexpected hit.\n");
				return 0;
			}
			drag_target = silk_renderer_calculate_drag_target(&renderer, origin, 80, -40);
			skirt_delta = silk_renderer_calculate_skirt_drag_delta(&renderer, 80, -40);
			if (!isfinite(drag_target.x) || !isfinite(drag_target.y) || !isfinite(drag_target.z) ||
				!isfinite(skirt_delta.x) || !isfinite(skirt_delta.y) || !isfinite(skirt_delta.z))
			{
				fprintf(stderr,
						"Camera vectors are non-finite at yaw=%g pitch=%g.\n",
						(double)renderer.yaw,
						(double)renderer.pitch);
				return 0;
			}
		}
	}
	return 1;
}

int main(void)
{
	if (!silk_test_camera_pitch_clamp() || !silk_test_camera_vectors_are_finite())
		return 1;
	puts("Camera pitch tests passed.");
	return 0;
}
