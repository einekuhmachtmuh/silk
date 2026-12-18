cbuffer SilkRendererDebugConstants : register(b0)
{
	row_major float4x4 mvp;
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
	output.normal = input.normal;
	output.tint = tint;
	return output;
}

float4 solid_ps_main(SilkDebugVertexShaderOutput input, bool front_face : SV_IsFrontFace) : SV_TARGET
{
	float normal_length_squared = dot(input.normal, input.normal);
	float3 normal = normal_length_squared > 1.0e-12f
		? input.normal * rsqrt(normal_length_squared)
		: float3(0.0f, 1.0f, 0.0f);
	float3 light_direction = normalize(float3(-0.73f, 0.52f, 0.87f));
	float diffuse;

	if (!front_face)
		normal = -normal;

	diffuse = 0.32f + 0.68f * saturate(dot(normal, light_direction));
	return float4(input.tint.rgb * diffuse, input.tint.a);
}
