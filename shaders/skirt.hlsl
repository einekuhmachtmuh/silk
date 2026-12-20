cbuffer SilkSkirtCB : register(b0)
{
	row_major float4x4 mvp;
	float4 view_direction;
	float4 key_light_direction;
	float4 fill_light_direction;
};

Texture2D<float4> wool_texture : register(t0);
SamplerState wool_sampler : register(s0);

struct SilkSkirtVertexShaderInput
{
	float3 position : POSITION;
	float3 normal : NORMAL;
	float2 uv : TEXCOORD0;
};

struct SilkSkirtVertexShaderOutput
{
	float4 position : SV_POSITION;
	float3 normal : TEXCOORD0;
	float2 uv : TEXCOORD1;
};

static const float tau = 6.28318530718;
static const float3 dark_yarn = float3(0.163, 0.170, 0.189);
static const float3 light_ribbon = float3(0.750, 0.735, 0.700);

SilkSkirtVertexShaderOutput skirt_vs_main(SilkSkirtVertexShaderInput input)
{
	SilkSkirtVertexShaderOutput output;
	output.position = mul(float4(input.position, 1.0), mvp);
	output.normal = normalize(input.normal);
	output.uv = input.uv;
	return output;
}

SilkSkirtVertexShaderOutput skirt_pile_vs_main(SilkSkirtVertexShaderInput input)
{
	input.position += input.normal * 0.0048;
	return skirt_vs_main(input);
}

float skirt_band(float phase)
{
	float width = fwidth(phase);
	return cos(phase * tau) * exp(-3.2 * width * width);
}

float skirt_hash(float2 point)
{
	point = frac(point * float2(0.1031, 0.11369));
	point += dot(point, point.yx + 19.19);
	return frac((point.x + point.y) * point.x);
}

float skirt_noise(float2 point)
{
	float2 cell = floor(point);
	float2 local = frac(point);
	local = local * local * (3.0 - 2.0 * local);
	float lower = lerp(
		skirt_hash(cell),
		skirt_hash(cell + float2(1.0, 0.0)),
		local.x);
	float upper = lerp(
		skirt_hash(cell + float2(0.0, 1.0)),
		skirt_hash(cell + 1.0),
		local.x);
	return lerp(lower, upper, local.y);
}

float skirt_bell(float value, float center, float radius)
{
	float normalized = (value - center) / radius;
	return exp(-normalized * normalized);
}

float3 key_light()
{
	return normalize(key_light_direction.xyz);
}

float3 fill_light()
{
	return normalize(fill_light_direction.xyz);
}

float3 sight_line()
{
	return normalize(view_direction.xyz);
}

float2 pile_uv(float2 cloth)
{
	return cloth * float2(14.0, 2.6) +
		0.058 * float2(
			sin(tau * (cloth.x * 3.0 + cloth.y * 0.71)),
			cos(tau * (cloth.x * 4.0 - cloth.y * 0.67)));
}

float3 skirt_flannel(
	float3 dye,
	float2 chart,
	float3 normal,
	float pile,
	float occlusion)
{
	float2 uv = pile_uv(chart);
	float3 fibres = wool_texture.Sample(wool_sampler, uv).rgb;
	float2 slope = float2(
		wool_texture.Sample(
			wool_sampler, uv + float2(1.0 / 512.0, 0.0)).g,
		wool_texture.Sample(
			wool_sampler, uv + float2(0.0, 1.0 / 512.0)).g) - fibres.gg;
	float3 across = normalize(
		cross(float3(0.0, 1.0, 0.0), normal) +
		float3(0.00001, 0.0, 0.0));
	float3 along = normalize(cross(normal, across));
	float3 perturbed_normal = normalize(
		normal - pile * 0.46 * (slope.x * across + slope.y * along));
	float loft = wool_texture.Sample(
		wool_sampler, uv * float2(0.5, 0.53) + float2(0.37, 0.21)).r - 0.45;
	float marl = (fibres.r - 0.45) * 1.60 + loft * 0.68;
	float azimuth = tau * chart.x;
	float tufts = skirt_noise(float2(
		cos(azimuth) * 32.0 + sin(azimuth) * 8.0,
		sin(azimuth) * 30.0 + chart.y * 22.0)) - 0.5;
	float lambert = dot(perturbed_normal, key_light());
	float facing = abs(dot(perturbed_normal, sight_line()));
	float lighting =
		0.48 + 0.49 * max((lambert + 0.18) / 1.18, 0.0) +
		0.11 * max(dot(perturbed_normal, fill_light()), 0.0);
	float grazing =
		pow(1.0 - saturate(facing), 2.0) *
		(0.27 + 0.73 * max(lambert, 0.0));
	float pale = smoothstep(
		0.18, 0.80, dot(dye, float3(0.24, 0.63, 0.13)));
	float3 wool = dye * (
		1.0 + pile * (
			marl * lerp(0.70, 0.23, pale) +
			tufts * lerp(0.13, 0.047, pale)));
	wool += float3(0.063, 0.061, 0.057) *
		pile * (marl + 0.82 * fibres.b) * (1.0 - 0.65 * pale);
	return (
		wool * lighting +
		pile * grazing * (0.64 + dye * 0.35) *
		(0.050 + 0.13 * fibres.b + 0.033 * tufts)) * occlusion;
}

float3 skirt_dye(float2 uv, float3 original)
{
	/* The fixed project wardrobe is silk.html's default black skirt. */
	return original;
}

float4 skirt_ps_main(
	SilkSkirtVertexShaderOutput input,
	bool front_face : SV_IsFrontFace) : SV_TARGET
{
	float3 normal = normalize(input.normal);
	if (!front_face)
		normal = -normal;

	float distance_from_waist = input.uv.y * 1.36;
	float pleat_phase = frac(input.uv.x * 18.0);
	float derivative_width = fwidth(distance_from_waist) * 0.8;
	float ribbon =
		(smoothstep(
			0.034 - derivative_width,
			0.034 + derivative_width,
			distance_from_waist) -
			smoothstep(
				0.058 - derivative_width,
				0.058 + derivative_width,
				distance_from_waist)) +
		(smoothstep(
			0.078 - derivative_width,
			0.078 + derivative_width,
			distance_from_waist) -
			smoothstep(
				0.111 - derivative_width,
				0.111 + derivative_width,
				distance_from_waist));
	float selvage =
		skirt_bell(distance_from_waist, 0.012, 0.004) +
		skirt_bell(distance_from_waist, 0.119, 0.0025);
	float groove =
		skirt_bell(pleat_phase, 0.27, 0.128) +
		0.24 * skirt_bell(pleat_phase, 0.43, 0.14);
	float occlusion =
		1.0 - 0.36 * groove *
		(1.0 - smoothstep(0.78, 1.0, input.uv.y));
	float3 base = lerp(dark_yarn, light_ribbon, ribbon);
	float3 color = skirt_flannel(
		skirt_dye(input.uv * float2(12.0, 3.3), base),
		input.uv,
		normal,
		(1.0 - 0.40 * ribbon) * (1.0 - 0.24 * groove),
		occlusion);
	float ribbon_edge =
		skirt_bell(distance_from_waist, 0.034, 0.003) +
		skirt_bell(distance_from_waist, 0.079, 0.003);
	color += 0.019 * ribbon_edge;
	color *= 1.0 - 0.09 * (
		skirt_bell(distance_from_waist, 0.060, 0.0035) +
		skirt_bell(distance_from_waist, 0.114, 0.0035));
	color += selvage * (
		0.021 + 0.013 * skirt_band(input.uv.x * 460.0));
	color *= 1.0 - 0.075 *
		skirt_bell(distance_from_waist, 0.018, 0.005);
	return float4(color, 1.0);
}

float4 skirt_hem_ps_main(
	SilkSkirtVertexShaderOutput input,
	bool front_face : SV_IsFrontFace) : SV_TARGET
{
	float3 normal = normalize(input.normal);
	if (!front_face)
		normal = -normal;
	float3 dye = float3(0.147, 0.155, 0.181);
	float bound =
		skirt_bell(input.uv.y, 0.056, 0.0023) *
		(0.63 + 0.37 * skirt_band(input.uv.x * 340.0));
	float turn = 1.0 - smoothstep(0.008, 0.074, input.uv.y);
	float3 color =
		skirt_flannel(dye, input.uv, normal, 0.55, 0.78 + 0.13 * turn) +
		0.022 * bound;
	return float4(color, 1.0);
}

float4 skirt_waistband_ps_main(
	SilkSkirtVertexShaderOutput input,
	bool front_face : SV_IsFrontFace) : SV_TARGET
{
	float y = min(1.0, input.uv.y * 16.0 / 13.0);
	float stitch =
		skirt_bell(y, 0.09, 0.013) +
		0.58 * skirt_bell(y, 0.92, 0.014);
	float3 normal = normalize(input.normal);
	if (!front_face)
		normal = -normal;
	float3 dye = float3(0.139, 0.145, 0.162);
	float3 cloth = skirt_flannel(
		dye, float2(input.uv.x, 1.0 + y * 0.15), normal, 0.69, 1.0);
	cloth += 0.018 * stitch *
		(0.65 + 0.35 * skirt_band(input.uv.x * 420.0));
	cloth *= 1.0 -
		0.18 * smoothstep(14.0 / 16.0, 1.0, input.uv.y);
	return float4(cloth, 1.0);
}

float4 skirt_pile_ps_main(
	SilkSkirtVertexShaderOutput input,
	bool front_face : SV_IsFrontFace) : SV_TARGET
{
	float3 normal = normalize(input.normal);
	if (!front_face)
		normal = -normal;
	float2 uv = pile_uv(input.uv);
	float3 fibre = wool_texture.Sample(wool_sampler, uv).rgb;
	float width = max(fwidth(uv.x), fwidth(uv.y)) * 512.0;
	float edge = 1.0 - abs(dot(normal, sight_line()));
	float alpha =
		smoothstep(0.10, 0.72, fibre.b) *
		(0.23 + 0.65 * edge * edge) *
		(1.0 - smoothstep(2.0, 5.5, width));
	if (alpha < 0.015)
		discard;
	float distance_from_waist = input.uv.y * 1.36;
	float ribbon =
		step(0.034, distance_from_waist) *
		(1.0 - step(0.058, distance_from_waist)) +
		step(0.078, distance_from_waist) *
		(1.0 - step(0.111, distance_from_waist));
	float3 dye = lerp(dark_yarn, light_ribbon, ribbon);
	float diffuse = 0.62 + 0.34 *
		max(dot(normal, key_light()), 0.0);
	return float4(
		dye * diffuse +
		float3(0.070, 0.068, 0.064) * (0.35 + fibre.r),
		alpha);
}
