#version 450

layout(set = 0, binding = 0, std140, column_major) uniform FrameUniform
{
	mat4 view_projection;
	mat4 body_model;
	vec4 light_direction;
	vec4 lighting;
} frame_data;

layout(push_constant, std430) uniform MaterialPushConstants
{
	vec4 base_color;
	vec4 parameters;
} material_data;

layout(location = 0) in vec3 in_world_normal;
layout(location = 0) out vec4 out_color;

void main()
{
	vec3 normal = normalize(in_world_normal);
	if (material_data.parameters.y > 0.5 && !gl_FrontFacing)
		normal = -normal;
	vec3 light_direction = normalize(-frame_data.light_direction.xyz);
	float diffuse = max(dot(normal, light_direction), 0.0);
	float ambient_intensity = max(frame_data.lighting.x, 0.0);
	float diffuse_intensity = max(frame_data.lighting.y, 0.0);
	float opacity = clamp(material_data.parameters.x, 0.0, 1.0);
	vec3 lit_color = material_data.base_color.rgb *
		(ambient_intensity + diffuse_intensity * diffuse);
	out_color = vec4(lit_color, material_data.base_color.a * opacity);
}
