#ifndef SILK_RENDERER_VULKAN_SCENE_FRAME_UNIFORM_H
#define SILK_RENDERER_VULKAN_SCENE_FRAME_UNIFORM_H

#include "camera.h"
#include "scene_abi.h"
#include "silk_types.h"

/*
 * Build the 176-byte std140 frame block consumed by scene.vert/scene.frag.
 *
 * The camera API returns a row-major matrix for row-vector multiplication.
 * GLSL consumes column-major matrices with column vectors; the same 16
 * row-major elements therefore encode the required transposed matrix when
 * interpreted as GLSL column-major storage. Do not transpose the elements a
 * second time.
 *
 * body_model applies the separate body-group Z rotation and world-X translation;
 * the CPU scene mesh streams remain in that group's local coordinate space.
 * Camera forward must be finite and normalized; the shader negates it to obtain
 * the constant orthographic view direction. The light direction must be finite
 * and non-zero. The shader normalizes it; ambient and diffuse intensities must
 * be finite and nonnegative.
 *
 * On failure, uniform_out is left unchanged.
 */
int silk_vk_scene_frame_uniform_build(
	const SilkCamera *camera,
	const SilkBodyTransform *body_transform,
	float aspect_ratio,
	const float light_direction[3],
	float ambient_intensity,
	float diffuse_intensity,
	SilkVkFrameUniform *uniform_out);

#endif
