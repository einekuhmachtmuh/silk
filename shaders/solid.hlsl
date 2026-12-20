cbuffer SilkRendererDebugConstants : register(b0)
{
	row_major float4x4 mvp;
	row_major float4x4 body_rotation;
	float4 tint;
};

struct SilkDebugVertexShaderInput
{
	float3 position : POSITION;
	float3 normal : NORMAL;
};

struct SilkDebugVertexShaderOutput
{
	float4 position : SV_POSITION;
	float3 normal : NORMAL;
	float4 tint : COLOR0;
};

SilkDebugVertexShaderOutput solid_vs_main(SilkDebugVertexShaderInput input)
{
	SilkDebugVertexShaderOutput output;
	output.position = mul(float4(input.position, 1.0f), mvp);
	output.normal = mul(float4(input.normal, 0.0f), body_rotation).xyz;
	output.tint = tint;
	return output;
}

float4 solid_ps_main(SilkDebugVertexShaderOutput input, bool front_face : SV_IsFrontFace) : SV_TARGET
{
	float normal_length_squared = dot(input.normal, input.normal);
	float3 normal = normal_length_squared > 1.0e-12f
		? input.normal * rsqrt(normal_length_squared)
		: float3(0.0f, 1.0f, 0.0f);
	float3 key_light_direction = normalize(float3(-0.73f, 0.52f, 0.87f));
	float3 fill_light_direction = normalize(float3(0.58f, 0.30f, 0.76f));
	const float3 view_direction = float3(0.0f, 0.0f, 1.0f);
	float3 half_direction = normalize(key_light_direction + view_direction);
	float hemisphere;
	float key;
	float fill;
	float rim;
	float specular;
	float illumination;

	if (!front_face)
		normal = -normal;

	hemisphere = saturate(0.5f + 0.5f * normal.y);
	key = saturate(dot(normal, key_light_direction));
	fill = saturate(dot(normal, fill_light_direction));
	rim = pow(saturate(1.0f - abs(dot(normal, view_direction))), 2.0f);
	specular = pow(saturate(dot(normal, half_direction)), 24.0f);
	illumination = 0.66f
		+ 0.10f * hemisphere
		+ 0.26f * key
		+ 0.16f * fill
		+ 0.10f * rim
		+ 0.04f * specular;
	illumination = min(illumination, 1.32f);

	return float4(input.tint.rgb * illumination, input.tint.a);
}
