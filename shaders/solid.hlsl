cbuffer Camera : register(b0)
{
	row_major float4x4 gMvp;
	row_major float4x4 gWorld;
	float4 gCamera;
	float4 gTint;
};

struct VSInput
{
	float3 position : POSITION;
	float3 normal : NORMAL;
	float2 uv : TEXCOORD0;
};

struct VSOutput
{
	float4 position : SV_POSITION;
	float3 worldPosition : TEXCOORD0;
	float3 normal : TEXCOORD1;
	float2 uv : TEXCOORD2;
};

VSOutput VSMain(VSInput input)
{
	VSOutput output;
	float4 worldPosition = mul(float4(input.position, 1.0), gWorld);
	output.position = mul(float4(input.position, 1.0), gMvp);
	output.worldPosition = worldPosition.xyz;
	output.normal = normalize(mul(float4(input.normal, 0.0), gWorld).xyz);
	output.uv = input.uv;
	return output;
}

float4 PSMain(VSOutput input) : SV_TARGET
{
	float3 N = normalize(input.normal);
	float3 L = normalize(float3(-0.45, 0.76, 0.62));
	float3 V = normalize(gCamera.xyz - input.worldPosition);
	float diffuse = saturate(dot(N, L));
	float rim = pow(1.0 - saturate(dot(N, V)), 2.2);
	float pleat = 0.5 + 0.5 * cos(input.uv.x * 113.097336);
	float fabric = 0.985 + 0.015 * pleat * smoothstep(0.0, 0.18, 1.0 - input.uv.y);
	float3 color = gTint.rgb * (0.40 + 0.60 * diffuse) * fabric;
	color += gTint.rgb * (0.08 * rim);
	return float4(color, gTint.a);
}
