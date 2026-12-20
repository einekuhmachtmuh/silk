cbuffer SilkBriefsCB : register(b0)
{
	row_major float4x4 mvp;
	row_major float4x4 body_rotation;
	float4 view_direction;
	float4 key_light_direction;
	float4 fill_light_direction;
};

Texture2D<float4> edge_shadow_texture : register(t0);
SamplerState edge_shadow_sampler : register(s0);

struct SilkBriefsVertexShaderInput
{
	float3 position : POSITION;
	float3 normal : NORMAL;
	float2 uv : TEXCOORD0;
};

struct SilkBriefsVertexShaderOutput
{
	float4 position : SV_POSITION;
	float3 normal : TEXCOORD0;
	float2 uv : TEXCOORD1;
	float3 local_position : TEXCOORD2;
};

static const float briefs_tau = 6.28318530718;

SilkBriefsVertexShaderOutput briefs_vs_main(SilkBriefsVertexShaderInput input)
{
	SilkBriefsVertexShaderOutput output;
	output.position = mul(float4(input.position, 1.0), mvp);
	output.normal = normalize(mul(float4(input.normal, 0.0), body_rotation).xyz);
	output.uv = input.uv;
	output.local_position = input.position;
	return output;
}

float briefs_band(float phase)
{
	float width = fwidth(phase);
	return cos(phase * briefs_tau) * exp(-3.2 * width * width);
}

float briefs_hash(float2 value)
{
	value = frac(value * float2(0.1031, 0.11369));
	value += dot(value, value.yx + 19.19);
	return frac((value.x + value.y) * value.x);
}

float briefs_noise(float2 value)
{
	float2 cell = floor(value);
	float2 local = frac(value);
	local = local * local * (3.0 - 2.0 * local);
	float lower = lerp(
		briefs_hash(cell),
		briefs_hash(cell + float2(1.0, 0.0)),
		local.x);
	float upper = lerp(
		briefs_hash(cell + float2(0.0, 1.0)),
		briefs_hash(cell + float2(1.0, 1.0)),
		local.x);
	return lerp(lower, upper, local.y);
}

float briefs_bell(float value, float center, float radius)
{
	float normalized = (value - center) / radius;
	return exp(-normalized * normalized);
}

/* Match silk.html's skirt-edge-derived soft hem illumination in body-local space. */
float briefs_hem_light(float3 position)
{
	float2 radial = float2(position.x, position.z + 0.048);
	float angle = atan2(radial.x, radial.y) / briefs_tau;
	float2 edge = edge_shadow_texture.Sample(
		edge_shadow_sampler, float2(angle, 0.5)).rg;
	float hem = 2.1 + 1.9 * edge.r;
	float air = clamp(1.95 * edge.g - length(radial), 0.0, 0.55);
	float below = hem - position.y;
	float legacy =
		0.50 +
		0.36 * smoothstep(-0.018, 0.11 + air * 0.36, below) +
		0.14 * smoothstep(0.012, 0.05 + 0.18 * air, below);
	float penumbra = 0.10 + 0.59 * air;
	float opening =
		0.52 + 0.12 * air +
		0.43 * smoothstep(-penumbra, 0.25 + penumbra, below) +
		0.05 * smoothstep(0.0, penumbra, below);
	return lerp(legacy, min(1.0, opening), smoothstep(2.64, 2.99, position.y));
}

float briefs_seat_cavity(float3 position)
{
	return smoothstep(0.14, 0.39, -position.z) *
		briefs_bell(position.x, 0.0, 0.092) *
		smoothstep(3.02, 3.21, position.y) *
		(1.0 - smoothstep(3.38, 3.78, position.y));
}

float3 briefs_key_light()
{
	return normalize(key_light_direction.xyz);
}

float3 briefs_fill_light()
{
	return normalize(fill_light_direction.xyz);
}

float3 briefs_sight_line()
{
	return normalize(view_direction.xyz);
}

float4 briefs_ps_main(SilkBriefsVertexShaderOutput input) : SV_TARGET
{
	float3 normal = normalize(input.normal);
	float3 view = briefs_sight_line();
	if (dot(normal, view) < 0.0)
		normal = -normal;

	/* Knit wale/course structure follows the source's local azimuth chart. */
	float azimuth = atan2(input.local_position.x, input.local_position.z + 0.052) / briefs_tau;
	float2 yarn = float2(azimuth * 708.0, input.local_position.y * 297.0);
	float wale = briefs_band(yarn.x + 0.19 * cos(briefs_tau * yarn.y));
	float course = briefs_band(yarn.y + 0.23 * cos(briefs_tau * yarn.x));
	float fibre = 0.60 * wale + 0.40 * course;
	float2 texture_coordinate = float2(azimuth * 150.0, input.local_position.y * 46.0);
	float marl =
		0.55 * (briefs_noise(texture_coordinate * float2(2.0, 4.0)) - 0.5) +
		0.45 * (briefs_noise(texture_coordinate * float2(1.5, 11.0)) - 0.5);
	float3 tangent = normalize(
		float3(normal.z, 0.0, -normal.x) + float3(0.0001, 0.0001, 0.0001));
	float3 bitangent = normalize(cross(normal, tangent));
	normal = normalize(normal + 0.048 * wale * tangent + 0.030 * course * bitangent);

	float binding = 1.0 - smoothstep(0.010, 0.019, input.uv.y);
	float stitch = briefs_bell(input.uv.y, 0.0125, 0.0017) *
		(0.5 + 0.5 * briefs_band(azimuth * 390.0 + input.local_position.y * 210.0));
	float3 dye = float3(0.794, 0.676, 0.819) *
		(0.98 + 0.038 * marl + 0.021 * fibre - 0.031 * binding);
	dye += binding * float3(0.013, 0.010, 0.022);

	float3 key = briefs_key_light();
	float3 fill = briefs_fill_light();
	float key_amount = smoothstep(-0.35, 0.90, dot(normal, key));
	float fill_amount = smoothstep(-0.18, 0.94, dot(normal, fill));
	float3 color = dye * (0.47 + 0.54 * key_amount + 0.34 * fill_amount);
	float view_facing = clamp(dot(normal, view), 0.0, 1.0);
	float silk = 0.60 * pow(max(dot(normal, normalize(key + view)), 0.0), 18.0) +
		0.35 * pow(max(dot(normal, normalize(fill + view)), 0.0), 13.0);
	color += float3(0.116, 0.113, 0.109) * silk +
		0.033 * pow(1.0 - view_facing, 2.5) *
		(0.28 + 0.72 * max(key_amount, fill_amount));
	color += (0.023 * fibre + 0.017 * marl) * (0.55 + 0.45 * key_amount) +
		0.032 * stitch;

	float enclosure = briefs_bell(input.local_position.x, 0.0, 0.16) *
		(1.0 - smoothstep(3.12, 3.46, input.local_position.y));
	color *= 1.0 - 0.25 * enclosure *
		(0.33 + 0.67 * smoothstep(-0.2, 0.87, -normal.y));
	color *= 1.0 - 0.30 * briefs_seat_cavity(input.local_position);
	color *= briefs_hem_light(input.local_position);
	return float4(color, 1.0);
}
