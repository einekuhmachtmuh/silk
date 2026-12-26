#ifndef SILK_VK_SCENE_ABI_H
#define SILK_VK_SCENE_ABI_H
#include <stddef.h>
#include <stdint.h>

#define SILK_VK_SCENE_ABI_VERSION 3u

/* Vertex binding 0, stride 48:
 * location 0 position vec3 @0; location 1 normal vec3 @12;
 * location 2 UV vec2 @24; location 3 layout-specific auxiliary vec4 @32.
 * auxiliary.x carries abdomen height_above_band; for HOSIERY xyz carries
 * rest_wale and w carries stretch; all other layouts use zero auxiliary data. */
typedef struct SilkVkSceneVertex
{
	float position[3];
	float normal[3];
	float uv[2];
	float auxiliary[4];
} SilkVkSceneVertex;

/* std140 set 0/binding 0. mat4 arrays are column-major.
 * The frame-uniform builder preserves camera row-major bytes; GLSL reads those
 * bytes as the equivalent transposed column-major matrix. Do not transpose again.
 * Descriptor base offsets must separately meet minUniformBufferOffsetAlignment. */
typedef struct SilkVkFrameUniform
{
	float view_projection[16];
	float body_model[16];
	float light_direction[4];
	float lighting[4];
	/* Normalized world-space direction from camera toward focus; w=0. */
	float camera_forward[4];
} SilkVkFrameUniform;

/* std430 fragment push constants: base_color is linear RGB plus material-specific alpha;
 * HOSIERY uses base_color[3] as an uncalibrated transmission preview proxy, while
 * opaque materials use it as ordinary alpha. parameters[0] is the existing opacity
 * multiplier for opaque materials and the uncalibrated coverage preview proxy for
 * HOSIERY; parameters[1..3] keep the two-sided flag and wale/course roughness. */
typedef struct SilkVkMaterialPushConstants
{
	float base_color[4];
	float parameters[4];
} SilkVkMaterialPushConstants;

_Static_assert(sizeof(float) == 4u, "Vulkan scene ABI requires 32-bit float.");
_Static_assert(offsetof(SilkVkSceneVertex, position) == 0u, "Vertex position offset mismatch.");
_Static_assert(offsetof(SilkVkSceneVertex, normal) == 12u, "Vertex normal offset mismatch.");
_Static_assert(offsetof(SilkVkSceneVertex, uv) == 24u, "Vertex UV offset mismatch.");
_Static_assert(offsetof(SilkVkSceneVertex, auxiliary) == 32u, "Vertex auxiliary offset mismatch.");
_Static_assert(sizeof(SilkVkSceneVertex) == 48u, "Vertex stride mismatch.");
_Static_assert(offsetof(SilkVkFrameUniform, view_projection) == 0u, "view_projection offset mismatch.");
_Static_assert(offsetof(SilkVkFrameUniform, body_model) == 64u, "body_model offset mismatch.");
_Static_assert(offsetof(SilkVkFrameUniform, light_direction) == 128u, "light_direction offset mismatch.");
_Static_assert(offsetof(SilkVkFrameUniform, lighting) == 144u, "lighting offset mismatch.");
_Static_assert(offsetof(SilkVkFrameUniform, camera_forward) == 160u, "camera_forward offset mismatch.");
_Static_assert(sizeof(SilkVkFrameUniform) == 176u, "Frame uniform size mismatch.");
_Static_assert(offsetof(SilkVkMaterialPushConstants, base_color) == 0u, "base_color offset mismatch.");
_Static_assert(offsetof(SilkVkMaterialPushConstants, parameters) == 16u, "parameters offset mismatch.");
_Static_assert(sizeof(SilkVkMaterialPushConstants) == 32u, "Push-constant size mismatch.");

uint32_t silk_vk_scene_abi_contract_version(void);
#endif
