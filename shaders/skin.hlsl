cbuffer SilkSkinConstants : register(b0)
{
	row_major float4x4 mvp;
	row_major float4x4 yarn_light_matrix;
	row_major float4x4 body_rotation;
	float4 view_direction;
	float4 skin_parameters;
};

Texture2D<float4> photo_texture : register(t0);
Texture2D<float4> dermis_texture : register(t1);
Texture2D<float4> grain_texture : register(t2);
Texture2D<float4> edge_shadow_texture : register(t3);
Texture2D<float> yarn_depth_texture : register(t4);
Texture2D<float4> yarn_coverage_texture : register(t5);

SamplerState photo_sampler : register(s0);
SamplerState dermis_sampler : register(s1);
SamplerState grain_sampler : register(s2);
SamplerState edge_shadow_sampler : register(s3);
SamplerState yarn_shadow_sampler : register(s4);

struct SilkSkinVertexInput
{
	float3 position : POSITION;
	float3 normal : NORMAL;
	float2 uv : TEXCOORD0;
};

struct SilkSkinVertexOutput
{
	float4 position : SV_POSITION;
	float3 local_position : TEXCOORD0;
	float3 normal : TEXCOORD1;
	float2 uv : TEXCOORD2;
};

struct SilkSkinLayer
{
	float3 color;
	float3 normal;
	float roughness;
};

struct SilkTorsoSkinVertexInput
{
	float3 position : POSITION;
	float3 normal : NORMAL;
	float2 uv : TEXCOORD0;
	float height_above_band : TEXCOORD1;
};

struct SilkTorsoSkinVertexOutput
{
	float4 position : SV_POSITION;
	float3 local_position : TEXCOORD0;
	float3 normal : TEXCOORD1;
	float2 uv : TEXCOORD2;
	float belt_distance : TEXCOORD3;
};

static const float silk_skin_tau = 6.2831853071795864769f;

SilkSkinVertexOutput skin_vs_main(SilkSkinVertexInput input)
{
	SilkSkinVertexOutput output;
	output.position = mul(float4(input.position, 1.0f), mvp);
	output.local_position = input.position;
	output.normal = input.normal;
	output.uv = input.uv;
	return output;
}

float silk_skin_bell(float value, float center, float radius)
{
	float t = (value - center) / radius;
	return exp(-t * t);
}

float silk_skin_hem_light(float3 position_local)
{
	float2 radial = float2(position_local.x, position_local.z + 0.048f);
	float2 edge = edge_shadow_texture.Sample(
		edge_shadow_sampler,
		float2(atan2(radial.x, radial.y) / silk_skin_tau, 0.5f)).rg;
	float hem = 2.1f + 1.9f * edge.x;
	float air = clamp(1.95f * edge.y - length(radial), 0.0f, 0.55f);
	float below = hem - position_local.y;
	float legacy =
		0.50f +
		0.36f * smoothstep(-0.018f, 0.11f + air * 0.36f, below) +
		0.14f * smoothstep(0.012f, 0.05f + 0.18f * air, below);
	float penumbra = 0.10f + 0.59f * air;
	float opening =
		0.52f + 0.12f * air +
		0.43f * smoothstep(-penumbra, 0.25f + penumbra, below) +
		0.05f * smoothstep(0.0f, penumbra, below);
	return lerp(legacy, min(1.0f, opening), smoothstep(2.64f, 2.99f, position_local.y));
}

float silk_skin_seat_cavity(float3 position_local)
{
	return smoothstep(0.14f, 0.39f, -position_local.z) *
		silk_skin_bell(position_local.x, 0.0f, 0.092f) *
		smoothstep(3.02f, 3.21f, position_local.y) *
		(1.0f - smoothstep(3.38f, 3.78f, position_local.y));
}

float silk_skin_seat_contact(float3 position_local, float3 normal)
{
	float axis_x = abs(position_local.x);
	float fold_y = 3.008f + 0.72f * (axis_x - 0.275f) * (axis_x - 0.275f) +
		0.035f * silk_skin_bell(axis_x, 0.0f, 0.11f);
	float span = smoothstep(0.004f, 0.080f, axis_x) *
		(1.0f - smoothstep(0.44f, 0.72f, axis_x));
	float contact = 0.145f * silk_skin_bell(position_local.y, fold_y - 0.006f, 0.049f) +
		0.048f * silk_skin_bell(position_local.y, fold_y - 0.032f, 0.12f);
	return 1.0f - 0.16f * silk_skin_seat_cavity(position_local) -
		span * contact *
		smoothstep(0.18f, 0.70f, -normal.z) *
		(0.58f + 0.42f * smoothstep(-0.1f, 0.6f, -normal.y));
}

float silk_skin_reflection(float3 normal, float3 view, float3 light, float roughness)
{
	float3 half_vector = normalize(view + light);
	float normal_light = max(dot(normal, light), 0.0f);
	float normal_view = max(dot(normal, view), 0.025f);
	float normal_half = max(dot(normal, half_vector), 0.0f);
	float alpha_squared = pow(roughness, 4.0f) + 0.017f;
	float denominator = normal_half * normal_half * (alpha_squared - 1.0f) + 1.0f;
	float distribution = alpha_squared / (3.14159265f * denominator * denominator);
	float visibility = 0.5f / max(
		0.001f,
		normal_view * sqrt(normal_light * normal_light * (1.0f - alpha_squared) + alpha_squared) +
		normal_light * sqrt(normal_view * normal_view * (1.0f - alpha_squared) + alpha_squared));
	float fresnel = 0.031f + 0.969f * pow(1.0f - clamp(dot(view, half_vector), 0.0f, 1.0f), 5.0f);
	return distribution * visibility * fresnel * normal_light;
}

float silk_skin_shadow_tap(float2 uv, float surface_depth, float bias)
{
	float gap = surface_depth - yarn_depth_texture.SampleLevel(yarn_shadow_sampler, uv, 0.0f);
	float2 yarn = yarn_coverage_texture.SampleLevel(yarn_shadow_sampler, uv, 0.0f).rg;
	float contact = 1.0f - smoothstep(0.025f, 0.105f, gap * 8.75f);
	return (yarn.x * 0.15f + yarn.y * 0.40f) *
		contact * smoothstep(bias, bias + 0.00025f, gap);
}

float silk_skin_yarn_shadow(float3 position_local, float3 normal, float3 light)
{
	float3 light_coordinate = mul(
		float4(position_local, 1.0f),
		yarn_light_matrix).xyz;
	float bias;
	float gap;
	float step_size;
	float sum = 0.0f;
	int row;
	int column;

	if (any(light_coordinate < 0.0f) || any(light_coordinate > 1.0f))
		return 0.0f;

	bias = 0.000075f + 0.00016f * (1.0f - max(dot(normal, light), 0.0f));
	gap = max(0.0f, light_coordinate.z -
		yarn_depth_texture.SampleLevel(yarn_shadow_sampler, light_coordinate.xy, 0.0f));
	step_size = clamp(0.80f + gap * 320.0f, 0.8f, 6.0f) / 1024.0f;
	for (row = -1; row <= 1; ++row)
	{
		for (column = -1; column <= 1; ++column)
		{
			float2 offset = float2((float)column, (float)row) * step_size;
			float weight = (column == 0 ? 2.0f : 1.0f) *
				(row == 0 ? 2.0f : 1.0f);
			sum += weight * silk_skin_shadow_tap(
				light_coordinate.xy + offset, light_coordinate.z, bias);
		}
	}
	return sum / 16.0f;
}

float3 silk_skin_illuminate(
	SilkSkinLayer skin,
	float contact,
	float cavity,
	float3 position_local,
	float3 view,
	float3 edge_light)
{
	float3 normal = skin.normal;
	float3 light = normalize(float3(-0.73f, 0.52f, 0.87f));
	float3 half_vector = normalize(light + view);
	float normal_light = dot(normal, light);
	float direct = clamp((normal_light + 0.18f) / 1.18f, 0.0f, 1.0f);
	float facing = max(0.0f, dot(normal, view));
	float3 scatter = float3(0.030f, 0.013f, 0.007f) * (1.0f - direct);
	float3 color = skin.color * (0.54f + 0.40f * direct * (1.0f - contact) + 0.06f * facing) + scatter;
	float normal_half = max(dot(normal, half_vector), 0.0f);
	float specular = 0.044f * pow(normal_half, 7.0f) +
		2.25f * silk_skin_reflection(normal, view, light, skin.roughness);
	color += float3(1.0f, 0.954f, 0.905f) * specular * (1.0f - contact);
	color += float3(0.79f, 0.86f, 0.95f) * 0.80f *
		silk_skin_reflection(
			normal, view, normalize(float3(0.76f, 0.25f, 0.79f)), skin.roughness + 0.055f) *
		(1.0f - contact);
	color += float3(0.045f, 0.048f, 0.052f) *
		pow(max(dot(normal, edge_light), 0.0f), 3.0f) *
		(0.55f + 0.45f * pow(1.0f - facing, 2.0f));
	{
		float fill = max(dot(normal, normalize(float3(0.59f, 0.62f, -0.70f))), 0.0f);
		color += skin.color * 0.22f * fill * fill *
			smoothstep(2.70f, 3.24f, position_local.y) *
			(1.0f - smoothstep(4.24f, 4.60f, position_local.y));
	}
	{
		float3 back_light = normalize(float3(-0.24f, 0.86f, -0.88f));
		float wrap = clamp((dot(normal, back_light) + 0.13f) / 1.13f, 0.0f, 1.0f);
		float reflected = pow(max(dot(normal, normalize(back_light + view)), 0.0f), 10.0f);
		color += (skin.color * 0.196f * wrap + 0.050f * reflected * wrap) *
			smoothstep(2.54f, 3.05f, position_local.y);
	}
	return color * cavity;
}

float3 silk_skin_light_torso(float3 color, float3 normal, float3 edge_light)
{
	float window_light = dot(normal, normalize(float3(-0.92f, 0.36f, 0.60f)));
	color *= 0.85f + 0.16f * smoothstep(-0.50f, 0.67f, window_light);
	color += float3(0.068f, 0.063f, 0.060f) * pow(max(0.0f, window_light), 2.0f);
	return color + float3(0.036f, 0.040f, 0.047f) *
		pow(max(dot(normal, edge_light), 0.0f), 4.0f);
}

SilkTorsoSkinVertexOutput torso_skin_vs_main(SilkTorsoSkinVertexInput input)
{
	SilkTorsoSkinVertexOutput output;
	output.position = mul(float4(input.position, 1.0f), mvp);
	output.local_position = input.position;
	output.normal = input.normal;
	output.uv = input.uv;
	output.belt_distance = input.height_above_band;
	return output;
}

SilkSkinLayer silk_skin_sample_surface(
	float3 outward,
	float warmth,
	float golden,
	float dryness,
	float coordinate_u,
	float local_y,
	float skin_tiles,
	float2 skin_offset)
{
	float2 coordinate = float2(coordinate_u * skin_tiles, local_y * 1.55f) + skin_offset;
	float2 broad_coordinate = float2(coordinate_u, local_y * 0.61f) + skin_offset * 0.37f;
	float2 grain_coordinate;
	float2 ridge;
	float2 slope;
	float3 field;
	float3 broad;
	float3 grain_sample;
	float3 albedo = float3(0.931f, 0.745f, 0.660f);
	float3 tangent;
	float3 bitangent;
	float blood;
	float pigment;
	float follicle;
	uint dermis_width;
	uint dermis_height;
	uint dermis_mip_count;
	float2 dermis_texel;
	SilkSkinLayer skin;

	coordinate += 0.023f * float2(
		sin(coordinate_u * silk_skin_tau * 2.0f + local_y * 2.6f),
		cos(coordinate_u * silk_skin_tau + local_y * 3.2f));
	field = dermis_texture.Sample(dermis_sampler, coordinate).rgb;
	broad = dermis_texture.Sample(dermis_sampler, broad_coordinate).rgb;
	blood = (field.r - 0.50f) * 0.98f + (broad.r - 0.50f) * 0.78f + warmth;
	pigment = (field.g - 0.50f) * 0.69f + (broad.g - 0.50f) * 0.42f;
	follicle = max(0.0f, 0.535f - field.b);
	albedo += blood * float3(0.044f, -0.076f, -0.059f);
	albedo -= pigment * float3(0.084f, 0.110f, 0.099f);
	albedo += golden * float3(0.021f, 0.011f, -0.044f) -
		follicle * float3(0.19f, 0.23f, 0.20f);
	grain_coordinate = coordinate * 3.0f + 0.032f * field.rg;
	grain_sample = grain_texture.Sample(grain_sampler, grain_coordinate).rgb;
	dermis_texture.GetDimensions(0u, dermis_width, dermis_height, dermis_mip_count);
	dermis_texel = 1.0f / float2(
		max((float)dermis_width, 1.0f), max((float)dermis_height, 1.0f));
	ridge = float2(
		dermis_texture.Sample(dermis_sampler, coordinate + float2(dermis_texel.x, 0.0f)).b - field.b,
		dermis_texture.Sample(dermis_sampler, coordinate + float2(0.0f, dermis_texel.y)).b - field.b);
	slope = (grain_sample.rg - 0.502f) * 0.49f - ridge * 0.83f;
	tangent = cross(float3(0.0f, 1.0f, 0.0f), outward);
	tangent = dot(tangent, tangent) > 1.0e-12f
		? normalize(tangent)
		: normalize(cross(float3(1.0f, 0.0f, 0.0f), outward));
	bitangent = normalize(cross(outward, tangent));
	skin.normal = normalize(outward + slope.x * tangent + slope.y * bitangent);
	skin.color = albedo + (grain_sample.b - 0.55f) * 0.025f;
	skin.roughness = clamp(
		0.48f + dryness +
		(field.b - 0.52f) * 0.23f + (broad.g - 0.5f) * 0.14f,
		0.37f,
		0.64f);
	return skin;
}

float4 pelvic_skin_ps_main(SilkTorsoSkinVertexOutput input) : SV_TARGET
{
	float3 normal = normalize(input.normal);
	float3 view = normalize(view_direction.xyz);
	float3 edge_light = normalize(float3(0.81f, 0.34f, -0.91f));
	float pelvis_u = 0.5f + atan2(input.local_position.x, input.local_position.z + 0.05f) /
		silk_skin_tau;
	SilkSkinLayer skin = silk_skin_sample_surface(
		normal, 0.04f, 0.22f, 0.0f, pelvis_u, input.local_position.y,
		skin_parameters.y, skin_parameters.zw);
	SilkSkinLayer lit_skin = skin;
	float3 color;

	lit_skin.normal = normalize(mul(float4(skin.normal, 0.0f), body_rotation).xyz);
	color = silk_skin_light_torso(
		silk_skin_illuminate(lit_skin, 0.0f, 1.0f, input.local_position, view, edge_light),
		lit_skin.normal,
		edge_light);
	if (input.local_position.y > 3.93f)
	{
		SilkSkinLayer waist = silk_skin_sample_surface(
			normal, 0.04f, 0.22f, 0.0f, input.uv.x, input.local_position.y,
			skin_parameters.y, skin_parameters.zw);
		SilkSkinLayer lit_waist = waist;
		float3 waist_color;

		lit_waist.normal = normalize(mul(float4(waist.normal, 0.0f), body_rotation).xyz);
		waist_color = silk_skin_light_torso(
			silk_skin_illuminate(
				lit_waist, 0.0f, 1.0f, input.local_position, view, edge_light),
			lit_waist.normal,
			edge_light);
		color = lerp(color, waist_color, smoothstep(3.93f, 4.00f, input.local_position.y));
	}
	color *= silk_skin_hem_light(input.local_position);
	return float4(color, 1.0f);
}

float4 abdomen_skin_ps_main(SilkTorsoSkinVertexOutput input) : SV_TARGET
{
	float3 normal = normalize(input.normal);
	float3 view = normalize(view_direction.xyz);
	float3 edge_light = normalize(float3(0.81f, 0.34f, -0.91f));
	float angle = (input.uv.x - 0.5f) * silk_skin_tau;
	float front = smoothstep(0.20f, 0.90f, cos(angle));
	float delta_y = input.local_position.y - skin_parameters.x;
	float delta_x = input.local_position.x - 0.085f * delta_y;
	float hollow = silk_skin_bell(delta_x, 0.0f, 0.021f) *
		silk_skin_bell(delta_y, 0.004f, 0.031f) * front;
	float lid_y = 0.026f - 0.009f * pow(delta_x / 0.030f, 2.0f) + 0.07f * delta_x;
	float inner_fold = silk_skin_bell(delta_x, 0.001f, 0.022f) *
		silk_skin_bell(delta_y, lid_y - 0.010f, 0.0065f) * front;
	float warmth = 0.13f * front * silk_skin_bell(delta_y, 0.005f, 0.27f) +
		0.26f * hollow - 0.15f * (1.0f - front);
	float golden = 0.15f + 0.32f * abs(sin(angle)) +
		0.16f * silk_skin_bell(delta_y, -0.115f, 0.12f);
	SilkSkinLayer skin = silk_skin_sample_surface(
		normal, warmth, golden, -0.016f, input.uv.x, input.local_position.y,
		skin_parameters.y, skin_parameters.zw);
	SilkSkinLayer lit_skin;
	float3 color;
	float under_cloth;

	skin.color -= float3(0.034f, 0.056f, 0.049f) * hollow;
	lit_skin = skin;
	lit_skin.normal = normalize(mul(float4(skin.normal, 0.0f), body_rotation).xyz);
	color = silk_skin_illuminate(
		lit_skin, 0.0f, 1.0f - 0.26f * hollow - 0.18f * inner_fold,
		input.local_position, view, edge_light);
	color = silk_skin_light_torso(color, lit_skin.normal, edge_light);
	under_cloth = lerp(
		silk_skin_hem_light(input.local_position),
		1.0f,
		smoothstep(-0.072f, -0.008f, input.belt_distance));
	return float4(color * under_cloth, 1.0f);
}

float4 skin_ps_main(SilkSkinVertexOutput input) : SV_TARGET
{
	float3 normal = normalize(input.normal);
	float3 view = normalize(view_direction.xyz);
	float3 light = normalize(float3(-0.73f, 0.52f, 0.87f));
	float3 edge_light = normalize(float3(0.81f, 0.34f, -0.91f));
	float side = skin_parameters.x;
	float skin_tiles = skin_parameters.y;
	float2 skin_offset = skin_parameters.zw;
	float angle = (input.uv.x - 0.5f) * silk_skin_tau;
	float medial = side * sin(angle);
	float knee_y = side > 0.0f ? 1.608f : 1.63f;
	float delta_y = input.local_position.y - knee_y;
	float front = smoothstep(0.08f, 0.83f, cos(angle));
	float blush_width = 0.67f + 0.09f * smoothstep(-0.12f, 0.13f, delta_y);
	float blush = exp(
		-pow((delta_y + 0.024f * medial) / 0.205f, 2.0f) -
		pow((medial - 0.055f) / blush_width, 2.0f)) * front;
	float inner_thigh = smoothstep(-0.10f, 0.85f, medial) *
		silk_skin_bell(input.local_position.y, 2.65f, 0.61f);
	float back_knee = silk_skin_bell(delta_y, 0.0f, 0.22f) *
		smoothstep(0.05f, 0.88f, -cos(angle));
	float warmth = 0.87f * blush + 0.20f * inner_thigh + 0.15f * back_knee -
		0.13f * silk_skin_bell(input.local_position.y, 1.02f, 0.39f) * front;
	float golden = 0.36f + 0.28f * cos(angle - 0.85f) *
		silk_skin_bell(input.local_position.y, 2.22f, 1.13f);
	float2 coordinate = float2(input.uv.x, input.local_position.y);
	float2 photo_coordinate;
	float3 field;
	float3 broad;
	float blood;
	float pigment;
	float follicle;
	float3 albedo;
	float2 grain_coordinate;
	float3 grain_sample;
	float2 ridge;
	float2 slope;
	float3 tangent;
	float3 bitangent;
	float3 outward = normal;
	uint dermis_width;
	uint dermis_height;
	uint dermis_mip_count;
	float2 dermis_texel;
	SilkSkinLayer skin;
	SilkSkinLayer lit_skin;
	float hollow;
	float high_thigh;
	float inner_contact;
	float3 color;

	coordinate = float2(input.uv.x * skin_tiles, input.local_position.y * 1.55f) + skin_offset;
	coordinate += 0.023f * float2(
		sin(input.uv.x * silk_skin_tau * 2.0f + input.local_position.y * 2.6f),
		cos(input.uv.x * silk_skin_tau + input.local_position.y * 3.2f));
	field = dermis_texture.Sample(dermis_sampler, coordinate).rgb;
	broad = dermis_texture.Sample(
		dermis_sampler,
		float2(input.uv.x, input.local_position.y * 0.61f) + skin_offset * 0.37f).rgb;
	blood = (field.r - 0.50f) * 0.98f + (broad.r - 0.50f) * 0.78f + warmth;
	pigment = (field.g - 0.50f) * 0.69f + (broad.g - 0.50f) * 0.42f;
	follicle = max(0.0f, 0.535f - field.b);
	albedo = float3(0.931f, 0.745f, 0.660f);
	albedo += blood * float3(0.044f, -0.076f, -0.059f);
	albedo -= pigment * float3(0.084f, 0.110f, 0.099f);
	albedo += golden * float3(0.021f, 0.011f, -0.044f) -
		follicle * float3(0.19f, 0.23f, 0.20f);
	grain_coordinate = coordinate * 3.0f + 0.032f * field.rg;
	grain_sample = grain_texture.Sample(grain_sampler, grain_coordinate).rgb;
	dermis_texture.GetDimensions(0u, dermis_width, dermis_height, dermis_mip_count);
	dermis_texel = 1.0f / float2(
		max((float)dermis_width, 1.0f), max((float)dermis_height, 1.0f));
	ridge = float2(
		dermis_texture.Sample(dermis_sampler, coordinate + float2(dermis_texel.x, 0.0f)).b - field.b,
		dermis_texture.Sample(dermis_sampler, coordinate + float2(0.0f, dermis_texel.y)).b - field.b);
	slope = (grain_sample.rg - 0.502f) * 0.49f - ridge * 0.83f;
	tangent = cross(float3(0.0f, 1.0f, 0.0f), outward);
	tangent = dot(tangent, tangent) > 1.0e-12f
		? normalize(tangent)
		: normalize(cross(float3(1.0f, 0.0f, 0.0f), outward));
	bitangent = normalize(cross(outward, tangent));
	skin.normal = normalize(outward + slope.x * tangent + slope.y * bitangent);
	skin.color = albedo + (grain_sample.b - 0.55f) * 0.025f;
	skin.roughness = clamp(
		0.48f + 0.02f * front - 0.029f * blush +
		(field.b - 0.52f) * 0.23f + (broad.g - 0.5f) * 0.14f,
		0.37f,
		0.64f);
	lit_skin = skin;
	lit_skin.normal = normalize(mul(float4(skin.normal, 0.0f), body_rotation).xyz);

	photo_coordinate = float2(
		0.5f + 0.5f * side * sin(angle),
		clamp((input.local_position.y - 1.10f) / 1.70f, 0.0f, 1.0f));
	{
		float photo_detail = photo_texture.Sample(photo_sampler, photo_coordinate).r - 0.502f;
		skin.color += 0.25f * photo_detail *
			smoothstep(1.10f, 1.29f, input.local_position.y) *
			(1.0f - smoothstep(2.68f, 2.80f, input.local_position.y));
	}

	hollow =
		silk_skin_bell(input.local_position.y, knee_y - 0.106f, 0.087f) *
			silk_skin_bell(medial, -0.47f, 0.26f) +
		0.72f * silk_skin_bell(input.local_position.y, knee_y - 0.065f, 0.104f) *
			silk_skin_bell(medial, 0.56f, 0.23f);
	high_thigh = smoothstep(2.72f, 3.20f, input.local_position.y);
	inner_contact = 0.13f * high_thigh * smoothstep(0.60f, 0.97f, medial) *
		(0.58f + 0.42f * front);
	color = silk_skin_illuminate(
		lit_skin,
		silk_skin_yarn_shadow(input.local_position, lit_skin.normal, light),
		(1.0f - 0.078f * hollow * front) * (1.0f - inner_contact),
		input.local_position,
		view,
		edge_light);
	if (input.local_position.y > 3.48f)
	{
		float pelvis_u = 0.5f + atan2(input.local_position.x, input.local_position.z + 0.05f) / silk_skin_tau;
		float2 pelvis_coordinate = float2(pelvis_u * 5.0f, input.local_position.y * 1.55f) +
			float2(0.51f, 0.31f);
		pelvis_coordinate += 0.023f * float2(
			sin(pelvis_u * silk_skin_tau * 2.0f + input.local_position.y * 2.6f),
			cos(pelvis_u * silk_skin_tau + input.local_position.y * 3.2f));
		float3 pelvis_field = dermis_texture.Sample(dermis_sampler, pelvis_coordinate).rgb;
		float3 pelvis_broad = dermis_texture.Sample(
			dermis_sampler,
			float2(pelvis_u, input.local_position.y * 0.61f) + float2(0.51f, 0.31f) * 0.37f).rgb;
		float3 pelvis_grain = grain_texture.Sample(
			grain_sampler,
			pelvis_coordinate * 3.0f + 0.032f * pelvis_field.rg).rgb;
		float3 pelvis_albedo = float3(0.931f, 0.745f, 0.660f);
		float pelvis_blood = (pelvis_field.r - 0.50f) * 0.98f +
			(pelvis_broad.r - 0.50f) * 0.78f + 0.04f;
		float pelvis_pigment = (pelvis_field.g - 0.50f) * 0.69f +
			(pelvis_broad.g - 0.50f) * 0.42f;
		float pelvis_follicle = max(0.0f, 0.535f - pelvis_field.b);
		float3 pelvis_color = pelvis_albedo +
			pelvis_blood * float3(0.044f, -0.076f, -0.059f) -
			pelvis_pigment * float3(0.084f, 0.110f, 0.099f) +
			0.22f * float3(0.021f, 0.011f, -0.044f) -
			pelvis_follicle * float3(0.19f, 0.23f, 0.20f) +
			(pelvis_grain.b - 0.55f) * 0.025f;
		float2 pelvis_texel = dermis_texel;
		float2 pelvis_ridge = float2(
			dermis_texture.Sample(dermis_sampler, pelvis_coordinate + float2(pelvis_texel.x, 0.0f)).b - pelvis_field.b,
			dermis_texture.Sample(dermis_sampler, pelvis_coordinate + float2(0.0f, pelvis_texel.y)).b - pelvis_field.b);
		float2 pelvis_slope = (pelvis_grain.rg - 0.502f) * 0.49f - pelvis_ridge * 0.83f;
		float3 pelvis_tangent = normalize(cross(float3(0.0f, 1.0f, 0.0f), normal));
		float3 pelvis_bitangent = normalize(cross(normal, pelvis_tangent));
		SilkSkinLayer pelvis_skin;
		SilkSkinLayer lit_pelvis_skin;
		pelvis_skin.normal = normalize(normal + pelvis_slope.x * pelvis_tangent + pelvis_slope.y * pelvis_bitangent);
		pelvis_skin.color = pelvis_color;
		pelvis_skin.roughness = clamp(
			0.48f + (pelvis_field.b - 0.52f) * 0.23f +
			(pelvis_broad.g - 0.5f) * 0.14f,
			0.37f,
			0.64f);
		lit_pelvis_skin = pelvis_skin;
		lit_pelvis_skin.normal = normalize(mul(float4(pelvis_skin.normal, 0.0f), body_rotation).xyz);
		color = lerp(
			color,
			silk_skin_light_torso(
				silk_skin_illuminate(lit_pelvis_skin, 0.0f, 1.0f, input.local_position, view, edge_light),
				lit_pelvis_skin.normal,
				edge_light),
			smoothstep(3.48f, 3.82f, input.local_position.y));
	}
	color *= silk_skin_hem_light(input.local_position) *
		silk_skin_seat_contact(input.local_position, normal);
	return float4(color, 1.0f);
}
