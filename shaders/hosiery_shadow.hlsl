cbuffer SilkHosieryShadowConstants : register(b0)
{
	row_major float4x4 lightMvp;
};

struct SilkHosieryShadowVertexInput
{
	float3 position : POSITION;
	float stretch : TEXCOORD3;
};

struct SilkHosieryShadowVertexOutput
{
	float4 position : SV_POSITION;
	float stretch : TEXCOORD0;
};

SilkHosieryShadowVertexOutput hosiery_shadow_vs_main(SilkHosieryShadowVertexInput input)
{
	SilkHosieryShadowVertexOutput output;
	output.position = mul(float4(input.position, 1.0f), lightMvp);
	output.stretch = input.stretch;
	return output;
}

float4 hosiery_shadow_ps_main(SilkHosieryShadowVertexOutput input) : SV_TARGET
{
	/* Fixed black 120D, patterned=0, intact=1: no tear/fray branches. */
	float retainedCoverage = 1.0f / (1.0f + 2.65f * clamp(input.stretch, 0.0f, 5.0f));
	return float4(retainedCoverage, 0.0f, 0.0f, 1.0f);
}
