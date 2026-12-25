#ifndef SILK_RENDERER_VULKAN_SCENE_FRAME_UNIFORM_H
#define SILK_RENDERER_VULKAN_SCENE_FRAME_UNIFORM_H

#include "camera.h"
#include "scene_abi.h"

/*
 * Build the std140 frame block consumed by scene.vert/scene.frag.
 *
 * The camera API returns a row-major matrix for row-vector multiplication.
 * GLSL consumes column-major matrices with column vectors; the same 16
 * row-major elements therefore encode the required transposed matrix when
 * interpreted as GLSL column-major storage. Do not transpose the elements a
 * second time.
 *
 * body_model is identity because the current CPU scene streams already carry
 * the body/pose transforms. This helper does not apply another model transform.
 * The light direction must be a finite, non-zero direction vector. The shader
 * normalizes it; ambient and diffuse intensities must be finite and nonnegative.
 *
 * On failure, uniform_out is left unchanged.
 */
int silk_vk_scene_frame_uniform_build(
	const SilkCamera *camera,
	float aspect_ratio,
	const float light_direction[3],
	float ambient_intensity,
	float diffuse_intensity,
	SilkVkFrameUniform *uniform_out);

#endif
