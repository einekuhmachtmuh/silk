cbuffer SilkHosieryConstants : register(b0)
{
	row_major float4x4 mvp;
	float4 viewDirection;
	float4 keyLightDirection;
	float4 edgeLightDirection;
	float4 phase;
};

Texture2D edgeShadowTexture : register(t0);
SamplerState edgeShadowSampler : register(s0);

struct SilkHosieryVertexInput
{
	float3 position : POSITION;
	float3 normal : NORMAL;
	float2 uv : TEXCOORD0;
	float3 restWale : TEXCOORD1;
	float3 restPosition : TEXCOORD2;
	float stretch : TEXCOORD3;
};

struct SilkHosieryVertexOutput
{
	float4 position : SV_POSITION;
	float3 localPosition : TEXCOORD0;
	float3 normal : TEXCOORD1;
	float2 uv : TEXCOORD2;
	float3 restWale : TEXCOORD3;
	float stretch : TEXCOORD4;
	float3 riseChart : TEXCOORD5;
};

SilkHosieryVertexOutput hosiery_vs_main(SilkHosieryVertexInput input)
{
	SilkHosieryVertexOutput output;
	float3 rest = input.restPosition;
	float blend = smoothstep(2.96f, 3.15f, rest.y) *
		(1.0f - smoothstep(0.13f, 0.31f, abs(rest.x)));

	output.position = mul(float4(input.position, 1.0f), mvp);
	output.localPosition = input.position;
	output.normal = input.normal;
	output.uv = input.uv;
	output.restWale = input.restWale;
	output.stretch = input.stretch;
	output.riseChart = float3(
		0.5f + 0.43f * rest.x,
		0.84f + 0.13f * atan2(rest.z + 0.055f, 3.65f - rest.y),
		blend);
	return output;
}

static const float silkTau = 6.2831853f;

/*
 * Uncalibrated visual-fit controls from the supplied reference/runtime images.
 * These scale the existing detail response only; frequencies and PS footprints
 * remain unchanged. The cool-black tint is not measured spectral dye data.
 */
static const float3 silkHosieryBlackDye = float3(0.028f, 0.033f, 0.050f);
static const float silkDetailCoverageGain = 0.60f;
static const float silkDetailColorGain = 0.48f;

float silkBand(float value)
{
	float width = fwidth(value);
	return cos(value * silkTau) * exp(-3.2f * width * width);
}

float silkHash(float2 p)
{
	p = frac(p * float2(0.1031f, 0.11369f));
	p += dot(p, p.yx + 19.19f);
	return frac((p.x + p.y) * p.x);
}

float silkNoise(float2 p)
{
	float2 i = floor(p);
	float2 f = frac(p);
	f = f * f * (3.0f - 2.0f * f);
	return lerp(
		lerp(silkHash(i), silkHash(i + float2(1.0f, 0.0f)), f.x),
		lerp(silkHash(i + float2(0.0f, 1.0f)), silkHash(i + float2(1.0f, 1.0f)), f.x),
		f.y);
}

float silkBell(float x, float center, float radius)
{
	float t = (x - center) / radius;
	return exp(-t * t);
}

float silkHemLight(float3 p)
{
	float2 radial = float2(p.x, p.z + 0.048f);
	float2 edge = edgeShadowTexture.Sample(
		edgeShadowSampler,
		float2(atan2(radial.x, radial.y) / silkTau, 0.5f)).rg;
	float hem = 2.1f + 1.9f * edge.x;
	float air = clamp(1.95f * edge.y - length(radial), 0.0f, 0.55f);
	float below = hem - p.y;
	float legacy =
		0.50f +
		0.36f * smoothstep(-0.018f, 0.11f + air * 0.36f, below) +
		0.14f * smoothstep(0.012f, 0.05f + 0.18f * air, below);
	float penumbra = 0.10f + 0.59f * air;
	float opening =
		0.52f + 0.12f * air +
		0.43f * smoothstep(-penumbra, 0.25f + penumbra, below) +
		0.05f * smoothstep(0.0f, penumbra, below);
	return lerp(legacy, min(1.0f, opening), smoothstep(2.64f, 2.99f, p.y));
}

float silkSeatCavity(float3 p)
{
	return smoothstep(0.14f, 0.39f, -p.z) *
		silkBell(p.x, 0.0f, 0.092f) *
		smoothstep(3.02f, 3.21f, p.y) *
		(1.0f - smoothstep(3.38f, 3.78f, p.y));
}

float silkSeatContact(float3 p, float3 normal)
{
	float ax = abs(p.x);
	float foldY = 3.008f + 0.72f * (ax - 0.275f) * (ax - 0.275f) +
		0.035f * silkBell(ax, 0.0f, 0.11f);
	float span = smoothstep(0.004f, 0.080f, ax) *
		(1.0f - smoothstep(0.44f, 0.72f, ax));
	float contact = 0.145f * silkBell(p.y, foldY - 0.006f, 0.049f) +
		0.048f * silkBell(p.y, foldY - 0.032f, 0.12f);
	return 1.0f - 0.16f * silkSeatCavity(p) -
		span * contact *
		smoothstep(0.18f, 0.70f, -normal.z) *
		(0.58f + 0.42f * smoothstep(-0.1f, 0.6f, -normal.y));
}

float4 silkKnitDetail(float2 uv)
{
	float2 yarn = uv * float2(242.0f, 660.0f);
	float knit =
		silkBand(yarn.y + 0.24f * cos(silkTau * yarn.x)) * 0.55f +
		silkBand(2.0f * yarn.x + abs(frac(yarn.y) - 0.5f)) * 0.45f;
	float2 footprint = fwidth(yarn);
	float resolved = 1.0f - smoothstep(0.19f, 0.58f, max(footprint.x, footprint.y));
	float course = frac(yarn.y);
	float needle = abs(frac(yarn.x + 0.5f) - 0.5f);
	float yarnPath = 0.09f + 0.27f * sin(3.14159f * course);
	float filament = exp(-pow((needle - yarnPath) / 0.090f, 2.0f));
	float slub = (silkNoise(float2(uv.x * 47.0f, uv.y * 1160.0f)) - 0.5f) *
		exp(-fwidth(uv.y) * 410.0f);
	float wale = silkBand(uv.x * 157.0f + 0.10f * sin(silkTau * uv.y * 12.0f));
	return float4(
		resolved * knit,
		resolved * (filament - 0.30f),
		resolved * slub,
		resolved * wale);
}

float3 silkKeyLight()
{
	return normalize(keyLightDirection.xyz);
}

float3 silkEdgeLight()
{
	return normalize(edgeLightDirection.xyz);
}

float3 silkSightLine()
{
	return normalize(viewDirection.xyz);
}

/*
 * Provisional anisotropic dielectric microfacet lobe.
 * F0 and both roughness axes are generic uncalibrated starting values;
 * 120D does not determine them. Replace them only after sample measurement.
 */
float silkAnisotropicLambda(
	float3 direction,
	float3 normal,
	float3 wale,
	float3 course,
	float alphaW,
	float alphaT)
{
	float NoV = max(dot(normal, direction), 1.0e-5f);
	float projectedW = alphaW * dot(direction, wale);
	float projectedT = alphaT * dot(direction, course);
	float slopeSquared =
		(projectedW * projectedW + projectedT * projectedT) / (NoV * NoV);
	return 0.5f * (sqrt(1.0f + slopeSquared) - 1.0f);
}

float3 silkAnisotropicGGX(
	float3 light,
	float3 view,
	float3 normal,
	float3 wale,
	float3 course)
{
	const float roughnessW = 0.34f;
	const float roughnessT = 0.48f;
	const float alphaW = roughnessW * roughnessW;
	const float alphaT = roughnessT * roughnessT;
	const float3 F0 = float3(0.04f, 0.04f, 0.04f);
	float NoV = max(dot(normal, view), 1.0e-5f);
	float NoL = max(dot(normal, light), 0.0f);
	float3 halfVector;
	float NoH;
	float VoH;
	float dW;
	float dT;
	float distributionDenominator;
	float distribution;
	float geometry;
	float3 fresnel;

	if (NoL <= 0.0f)
		return float3(0.0f, 0.0f, 0.0f);

	halfVector = normalize(light + view);
	NoH = max(dot(normal, halfVector), 1.0e-5f);
	VoH = saturate(dot(view, halfVector));
	dW = dot(halfVector, wale) / alphaW;
	dT = dot(halfVector, course) / alphaT;
	distributionDenominator = dW * dW + dT * dT + NoH * NoH;
	distribution = 1.0f /
		(max(0.5f * silkTau * alphaW * alphaT *
			distributionDenominator * distributionDenominator, 1.0e-8f));
	geometry = 1.0f / (
		1.0f +
		silkAnisotropicLambda(view, normal, wale, course, alphaW, alphaT) +
		silkAnisotropicLambda(light, normal, wale, course, alphaW, alphaT));
	fresnel = F0 + (1.0f - F0) * pow(1.0f - VoH, 5.0f);
	return fresnel * (distribution * geometry / max(4.0f * NoV * NoL, 1.0e-6f));
}

float4 hosiery_ps_main(SilkHosieryVertexOutput input) : SV_TARGET
{
	float3 normal = normalize(input.normal);
	float3 litNormal;
	float3 view = silkSightLine();
	float facing = abs(dot(normal, view));
	float4 detail;
	float knit;
	float loops;
	float slub;
	float wale;
	/* HTML legacy empirical term: 0.246 + 0.0060 * 120D; not physical opacity. */
	float baseDensity = 0.966f;
	float density;
	float pull = clamp(input.stretch, 0.0f, 5.0f);
	float retained = 1.0f / (1.0f + 2.65f * pull);
	float3 dpdx;
	float3 dpdy;
	float2 du;
	float2 dv;
	float determinant;
	float3 tangent;
	float3 waleAxis;
	float3 W;
	float3 T;
	float relaxed;
	float3 softbox;
	float3 rimBox;
	float3 softboxSpecular;
	float3 edgeSpecular;
	float grazing;
	float3 dye = silkHosieryBlackDye;
	float3 color;
	float rib;
	float stretchedKnit;
	float thinSheet;
	float softboxNoL;
	float edgeNoL;

	litNormal = dot(normal, view) < 0.0f ? -normal : normal;
	detail = silkKnitDetail(input.uv);
	if (input.riseChart.z > 0.0f)
		detail = lerp(detail, silkKnitDetail(input.riseChart.xy), input.riseChart.z);
	knit = detail.x;
	loops = detail.y;
	slub = detail.z;
	wale = detail.w;

	density = 1.0f - pow(1.0f - baseDensity, 1.0f / max(0.20f, pow(facing, 0.71f)));
	density += silkDetailCoverageGain * (0.039f * knit + 0.083f * slub + 0.115f * loops);

	dpdx = ddx(input.localPosition);
	dpdy = ddy(input.localPosition);
	du = ddx(input.uv);
	dv = ddy(input.uv);
	tangent = du.x * dpdy - dv.x * dpdx;
	determinant = du.x * dv.y - du.y * dv.x;
	tangent *= determinant > 0.0f ? 1.0f : (determinant < 0.0f ? -1.0f : 0.0f);
	tangent -= litNormal * dot(tangent, litNormal);
	if (length(tangent) > 1.0e-8f)
		W = normalize(tangent);
	else
	{
		float3 fallbackAxis = abs(litNormal.y) < 0.90f
			? float3(0.0f, 1.0f, 0.0f)
			: float3(1.0f, 0.0f, 0.0f);
		W = normalize(cross(fallbackAxis, litNormal));
	}
	waleAxis = input.restWale - litNormal * dot(input.restWale, litNormal);
	relaxed = smoothstep(2.85f, 3.12f, input.localPosition.y) *
		(1.0f - smoothstep(0.03f, 0.30f, input.stretch));
	if (length(waleAxis) > 0.1f)
	{
		float3 restDirection = normalize(waleAxis);
		if (dot(restDirection, W) < 0.0f)
			restDirection = -restDirection;
		W = normalize(lerp(W, restDirection, relaxed));
	}
	T = normalize(cross(W, litNormal));

	softbox = normalize(float3(-0.57f + 0.29f * sin(phase.x), 0.44f, 0.96f));
	rimBox = normalize(float3(0.92f, 0.24f, -0.58f));
	softboxNoL = saturate(dot(litNormal, softbox));
	edgeNoL = saturate(dot(litNormal, rimBox));
	softboxSpecular = silkAnisotropicGGX(softbox, view, litNormal, W, T);
	edgeSpecular = silkAnisotropicGGX(rimBox, view, litNormal, W, T);
	grazing = pow(saturate(1.0f - facing), 2.3f);

	color = dye * (0.75f + 0.25f * max(dot(litNormal, silkKeyLight()), 0.0f));
	color += float3(0.105f, 0.10f, 0.115f) * grazing;
	color += float3(0.053f, 0.086f, 0.106f) *
		pow(max(dot(litNormal, silkEdgeLight()), 0.0f), 3.6f);
	color += silkDetailColorGain * (
		0.059f * loops + knit * 0.045f + slub * 0.063f +
		min(pull, 1.0f) * float3(0.050f, 0.056f, 0.055f) * wale);
	color += float3(0.023f, 0.023f, 0.026f) * pow(saturate(1.0f - facing), 3.6f);
	color += float3(0.032f, 0.049f, 0.050f) * min(pull, 1.4f);

	rib = silkBand(input.uv.x * 189.0f + 0.13f * cos(silkTau * input.uv.y * 82.0f));
	if (input.riseChart.z > 0.0f)
	{
		float riseRib = silkBand(
			input.riseChart.x * 189.0f +
			0.13f * cos(silkTau * input.riseChart.y * 82.0f));
		rib = lerp(rib, riseRib, input.riseChart.z);
	}
	stretchedKnit = lerp(
		0.53f * knit + 0.47f * rib,
		rib,
		0.55f * smoothstep(0.65f, 1.8f, pull));
	thinSheet = 1.0f - pow(1.0f - clamp(density, 0.001f, 0.992f), retained);
	density = thinSheet;
	density += silkDetailCoverageGain * 0.094f * stretchedKnit * (1.0f - retained) * sqrt(retained);
	color += silkDetailColorGain * 0.090f * stretchedKnit * (1.0f - retained);

	/*
	 * These are directional-light approximations, not measured area-light
	 * integrals. Their lobe shape now comes from the anisotropic microfacet
	 * distribution rather than hand-authored bright strips and synthetic rim.
	 */
	color += softboxSpecular * softboxNoL * float3(0.78f, 0.75f, 0.80f);
	color += edgeSpecular * edgeNoL * float3(0.36f, 0.43f, 0.50f);

	color *= silkHemLight(input.localPosition) * silkSeatContact(input.localPosition, normal);
	return float4(color, clamp(density, 0.0f, 0.98f));
}
