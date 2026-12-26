#version 450

layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv;
layout(location = 3) in vec4 in_auxiliary;

layout(set = 0, binding = 0, std140, column_major) uniform FrameUniform
{
	mat4 view_projection;
	mat4 body_model;
	vec4 light_direction;
	vec4 lighting;
	vec4 camera_forward;
} frame_data;

layout(location = 1) out vec3 out_world_normal;
layout(location = 2) out vec3 out_world_wale;
layout(location = 3) out vec2 out_uv;
layout(location = 4) out float out_visual_stretch;
layout(location = 5) out vec3 out_world_position;

void main()
{
	vec4 world_position = frame_data.body_model * vec4(in_position, 1.0);
	gl_Position = frame_data.view_projection * world_position;
	out_world_normal = normalize(mat3(frame_data.body_model) * in_normal);
	out_world_position = world_position.xyz;
	out_world_wale = mat3(frame_data.body_model) * in_auxiliary.xyz;
	out_uv = in_uv;
	out_visual_stretch = in_auxiliary.w;
}
