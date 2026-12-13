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
	float detail : TEXCOORD1;
};

struct VSOutput
{
	float4 position : SV_POSITION;
	float3 worldPosition : TEXCOORD0;
	float3 normal : TEXCOORD1;
	float2 uv : TEXCOORD2;
	float detail : TEXCOORD3;
};

VSOutput VSMain(VSInput input)
{
	VSOutput output;
	float4 worldPosition = mul(float4(input.position, 1.0), gWorld);
	output.position = mul(float4(input.position, 1.0), gMvp);
	output.worldPosition = worldPosition.xyz;
	output.normal = normalize(mul(float4(input.normal, 0.0), gWorld).xyz);
	output.uv = input.uv;
	output.detail = input.detail;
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
	if (input.detail > 0.5)
	{
		float signedU = input.uv.x * 2.0 - 1.0;
		float absoluteU = abs(signedU);
		float azimuth = sign(signedU) * (absoluteU < 0.32 ? absoluteU / 0.32 * 0.26
														  : 0.26 + (absoluteU - 0.32) / 0.68 * (3.14159265359 - 0.26));
		float front = smoothstep(0.06, 0.89, cos(azimuth));
		float dy = input.worldPosition.y - 4.187;
		float dx = input.worldPosition.x - 0.085 * dy;
		float pocketWidth = 0.015 + 0.008 * smoothstep(-0.026, 0.021, dy);
		float hollow = exp(-pow(dx / 0.021, 2.0) - pow((dy - 0.004) / 0.031, 2.0));
		float lidY = 0.026 - 0.009 * pow(dx / 0.030, 2.0) + 0.07 * dx;
		float innerFold = exp(-pow((dx - 0.001) / 0.022, 2.0) - pow((dy - lidY + 0.010) / 0.0065, 2.0));
		float warmth = 0.13 * front * exp(-pow((dy - 0.005) / 0.27, 2.0)) + 0.26 * hollow - 0.15 * (1.0 - front);
		color += float3(0.012, 0.006, 0.003) * warmth;
		color -= float3(0.034, 0.056, 0.049) * hollow;
		color *= 1.0 - 0.18 * innerFold * front;
	}
	return float4(color, gTint.a);
}
