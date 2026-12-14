cbuffer SilkCameraCB : register(b0)
{
	row_major float4x4 mvp;
	row_major float4x4 world;
	float4 camera;
	float4 tint;
};

Texture2D edge_shadow_texture : register(t0);
Texture2D dermis_texture : register(t1);
Texture2D grain_texture : register(t2);
Texture2D photo_texture : register(t3);
SamplerState edge_shadow_sampler : register(s0);
SamplerState skin_sampler : register(s1);

struct SilkVertexShaderInput
{
	float3 position : POSITION;
	float3 normal : NORMAL;
	float2 uv : TEXCOORD0;
	float detail : TEXCOORD1;
};

struct SilkVertexShaderOutput
{
	float4 position : SV_POSITION;
	float3 world_position : TEXCOORD0;
	float3 normal : TEXCOORD1;
	float2 uv : TEXCOORD2;
	float detail : TEXCOORD3;
};

struct SilkSkinLayer
{
	float3 color;
	float3 normal;
	float roughness;
};

static const float tau = 6.28318530718;

SilkVertexShaderOutput solid_vs_main(SilkVertexShaderInput input)
{
	SilkVertexShaderOutput output;
	float4 world_position = mul(float4(input.position, 1.0), world);
	output.position = mul(float4(input.position, 1.0), mvp);
	output.world_position = world_position.xyz;
	output.normal = normalize(mul(float4(input.normal, 0.0), world).xyz);
	output.uv = input.uv;
	output.detail = input.detail;
	return output;
}

float3 key_light()
{
	return normalize(float3(-0.73, 0.52, 0.87));
}

float3 edge_light()
{
	return normalize(float3(0.81, 0.34, -0.91));
}

float3 sight_line(float3 world_position)
{
	return normalize(camera.xyz - world_position);
}

float skin_bell(float x, float center, float width)
{
	float q = (x - center) / width;
	return exp(-q * q);
}

float3 safe_normalize(float3 value, float3 fallback)
{
	float length_squared = dot(value, value);
	return length_squared > 1.0e-10 ? value * rsqrt(length_squared) : fallback;
}

SilkSkinLayer skin_at_uv(
	float3 outward, float warmth, float golden, float dryness, float u, float tiles, float2 offset, float world_y)
{
	uint width, height;
	float azimuth = u * tau;
	float2 coord = float2(u * tiles, world_y * 1.55) + offset;
	float2 wide = float2(u, world_y * 0.61) + offset * 0.37;
	float3 field, broad, grain_sample;
	float2 ridge, slope, texel;
	float blood, pigment, follicle;
	float3 albedo, tangent, bitangent;
	SilkSkinLayer skin;

	dermis_texture.GetDimensions(width, height);
	texel = 1.0 / float2(max(width, 1u), max(height, 1u));
	coord += 0.023 * float2(sin(azimuth * 2.0 + world_y * 2.6), cos(azimuth + world_y * 3.2));
	field = dermis_texture.Sample(skin_sampler, coord).rgb;
	broad = dermis_texture.Sample(skin_sampler, wide).rgb;
	blood = (field.r - 0.50) * 0.98 + (broad.r - 0.50) * 0.78 + warmth;
	pigment = (field.g - 0.50) * 0.69 + (broad.g - 0.50) * 0.42;
	follicle = max(0.0, 0.535 - field.b);
	albedo = float3(0.931, 0.745, 0.660);
	albedo += blood * float3(0.044, -0.076, -0.059);
	albedo -= pigment * float3(0.084, 0.110, 0.099);
	albedo += golden * float3(0.021, 0.011, -0.044) - follicle * float3(0.19, 0.23, 0.20);
	grain_sample = grain_texture.Sample(skin_sampler, coord * 3.0 + 0.032 * field.rg).rgb;
	ridge = float2(dermis_texture.Sample(skin_sampler, coord + float2(texel.x, 0.0)).b - field.b,
				   dermis_texture.Sample(skin_sampler, coord + float2(0.0, texel.y)).b - field.b);
	slope = (grain_sample.rg - 0.502) * 0.49 - ridge * 0.83;
	tangent = safe_normalize(cross(float3(0.0, 1.0, 0.0), outward), float3(1.0, 0.0, 0.0));
	bitangent = safe_normalize(cross(outward, tangent), float3(0.0, 0.0, 1.0));
	skin.normal = safe_normalize(outward + slope.x * tangent + slope.y * bitangent, outward);
	skin.color = albedo + (grain_sample.b - 0.55) * 0.025;
	skin.roughness = clamp(0.48 + dryness + (field.b - 0.52) * 0.23 + (broad.g - 0.5) * 0.14, 0.37, 0.64);
	return skin;
}

float skin_reflection(float3 normal, float3 view_direction, float3 light_direction, float roughness)
{
	float3 half_vector = normalize(view_direction + light_direction);
	float nl = max(dot(normal, light_direction), 0.0);
	float nv = max(dot(normal, view_direction), 0.025);
	float nh = max(dot(normal, half_vector), 0.0);
	float a2 = pow(roughness, 4.0) + 0.017;
	float d = nh * nh * (a2 - 1.0) + 1.0;
	float distribution = a2 / (3.14159265 * d * d);
	float visibility = 0.5 / max(0.001, nv * sqrt(nl * nl * (1.0 - a2) + a2) + nl * sqrt(nv * nv * (1.0 - a2) + a2));
	float fresnel = 0.031 + 0.969 * pow(1.0 - clamp(dot(view_direction, half_vector), 0.0, 1.0), 5.0);
	return distribution * visibility * fresnel * nl;
}

float3 illuminate_skin(SilkSkinLayer skin, float3 world_position, float contact, float cavity)
{
	float3 normal = skin.normal;
	float3 view_direction = sight_line(world_position);
	float3 light_direction = key_light();
	float3 half_vector = normalize(light_direction + view_direction);
	float nl = dot(normal, light_direction);
	float direct = clamp((nl + 0.18) / 1.18, 0.0, 1.0);
	float facing = max(0.0, dot(normal, view_direction));
	float3 scatter = float3(0.030, 0.013, 0.007) * (1.0 - direct);
	float3 color = skin.color * (0.54 + 0.40 * direct * (1.0 - contact) + 0.06 * facing) + scatter;
	float nh = max(dot(normal, half_vector), 0.0);
	float specular =
		0.044 * pow(nh, 7.0) + 2.25 * skin_reflection(normal, view_direction, light_direction, skin.roughness);
	color += float3(1.0, 0.954, 0.905) * specular * (1.0 - contact);
	color += float3(0.79, 0.86, 0.95) * 0.80 *
			 skin_reflection(normal, view_direction, normalize(float3(0.76, 0.25, 0.79)), skin.roughness + 0.055) *
			 (1.0 - contact);
	color += float3(0.045, 0.048, 0.052) * pow(max(dot(normal, edge_light()), 0.0), 3.0) *
			 (0.55 + 0.45 * pow(1.0 - facing, 2.0));
	float fill = max(dot(normal, normalize(float3(0.59, 0.62, -0.70))), 0.0);
	color += skin.color * 0.22 * fill * fill * smoothstep(2.70, 3.24, world_position.y) *
			 (1.0 - smoothstep(4.24, 4.60, world_position.y));
	float3 back_lamp = normalize(float3(-0.24, 0.86, -0.88));
	float wrap = clamp((dot(normal, back_lamp) + 0.13) / 1.13, 0.0, 1.0);
	float reflected = pow(max(dot(normal, normalize(back_lamp + view_direction)), 0.0), 10.0);
	color += (skin.color * 0.196 * wrap + 0.050 * reflected * wrap) * smoothstep(2.54, 3.05, world_position.y);
	return color * cavity;
}

float3 light_torso(float3 color, float3 normal)
{
	float window_light = dot(normal, normalize(float3(-0.92, 0.36, 0.60)));
	color *= 0.85 + 0.16 * smoothstep(-0.50, 0.67, window_light);
	color += float3(0.068, 0.063, 0.060) * pow(max(0.0, window_light), 2.0);
	return color + float3(0.036, 0.040, 0.047) * pow(max(dot(normal, edge_light()), 0.0), 4.0);
}


float hem_light(float3 position)
{
	float2 radial = float2(position.x, position.z + 0.048);
	float2 edge = edge_shadow_texture.Sample(
		edge_shadow_sampler, float2(atan2(radial.x, radial.y) / tau, 0.5)).rg;
	float hem = 2.1 + 1.9 * edge.x;
	float air = clamp(1.95 * edge.y - length(radial), 0.0, 0.55);
	float below = hem - position.y;
	float legacy = 0.50 + 0.36 * smoothstep(-0.018, 0.11 + air * 0.36, below) +
				   0.14 * smoothstep(0.012, 0.05 + 0.18 * air, below);
	float penumbra = 0.10 + 0.59 * air;
	float opening = 0.52 + 0.12 * air + 0.43 * smoothstep(-penumbra, 0.25 + penumbra, below) +
					0.05 * smoothstep(0.0, penumbra, below);
	return lerp(legacy, min(1.0, opening), smoothstep(2.64, 2.99, position.y));
}

float brief_band(float phase)
{
	float width = fwidth(phase);
	return cos(phase * tau) * exp(-3.2 * width * width);
}

float brief_hash(float2 position)
{
	position = frac(position * float2(0.1031, 0.11369));
	position += dot(position, position.yx + 19.19);
	return frac((position.x + position.y) * position.x);
}

float brief_noise(float2 position)
{
	float2 cell = floor(position), fraction = frac(position);
	fraction = fraction * fraction * (3.0 - 2.0 * fraction);
	return lerp(lerp(brief_hash(cell), brief_hash(cell + float2(1.0, 0.0)), fraction.x),
				lerp(brief_hash(cell + float2(0.0, 1.0)), brief_hash(cell + 1.0), fraction.x),
				fraction.y);
}

float brief_seat_cavity(float3 position)
{
	return smoothstep(0.14, 0.39, -position.z) * exp(-pow(position.x / 0.092, 2.0)) *
		   smoothstep(3.02, 3.21, position.y) * (1.0 - smoothstep(3.38, 3.78, position.y));
}

float4 solid_ps_main(SilkVertexShaderOutput input) : SV_TARGET
{
	float3 normal = normalize(input.normal);
	float3 view_direction = sight_line(input.world_position);
	float y = input.world_position.y;
	float angle = (input.uv.x - 0.5) * tau;
	float front = smoothstep(0.08, 0.83, cos(angle));
	float3 color;

	if (abs(input.detail) < 1.5)
	{
		float side = input.detail < 0.0 ? 1.0 : -1.0;
		float medial = side * sin(angle);
		float knee_y = side > 0.0 ? 1.608 : 1.63;
		float dy = y - knee_y;
		float blush_width = 0.67 + 0.09 * smoothstep(-0.12, 0.13, dy);
		float blush = exp(-pow((dy + 0.024 * medial) / 0.205, 2.0) - pow((medial - 0.055) / blush_width, 2.0)) * front;
		float inner_thigh = smoothstep(-0.10, 0.85, medial) * skin_bell(y, 2.65, 0.61);
		float back_knee = skin_bell(dy, 0.0, 0.22) * smoothstep(0.05, 0.88, -cos(angle));
		float warmth = 0.87 * blush + 0.20 * inner_thigh + 0.15 * back_knee - 0.13 * skin_bell(y, 1.02, 0.39) * front;
		float golden = 0.36 + 0.28 * cos(angle - 0.85) * skin_bell(y, 2.22, 1.13);
		float2 skin_offset = input.detail < 0.0 ? float2(0.23, 0.64) : float2(0.78, 0.17);
		SilkSkinLayer skin =
			skin_at_uv(normal, warmth, golden, 0.02 * front - 0.029 * blush, input.uv.x, 3.0, skin_offset, y);
		float2 photo_uv = float2(0.5 + 0.5 * side * sin(angle), saturate((y - 1.10) / 1.70));
		float photo_detail = photo_texture.Sample(skin_sampler, photo_uv).r - 0.502;
		skin.color += 0.25 * photo_detail * smoothstep(1.10, 1.29, y) * (1.0 - smoothstep(2.68, 2.80, y));
		float hollow = skin_bell(y, knee_y - 0.106, 0.087) * skin_bell(medial, -0.47, 0.26) +
					   0.72 * skin_bell(y, knee_y - 0.065, 0.104) * skin_bell(medial, 0.56, 0.23);
		float high_thigh = smoothstep(2.72, 3.20, y);
		float inner_contact = 0.13 * high_thigh * smoothstep(0.60, 0.97, medial) * (0.58 + 0.42 * front);
		color =
			illuminate_skin(skin, input.world_position, 0.0, (1.0 - 0.078 * hollow * front) * (1.0 - inner_contact));
		if (y > 3.48)
		{
			float pelvic_u = 0.5 + atan2(input.world_position.x, input.world_position.z + 0.05) / tau;
			SilkSkinLayer hip = skin_at_uv(normal, 0.04, 0.22, 0.0, pelvic_u, 5.0, float2(0.51, 0.31), y);
			color = lerp(color,
						 light_torso(illuminate_skin(hip, input.world_position, 0.0, 1.0), hip.normal),
						 smoothstep(3.48, 3.82, y));
		}
	}
	else if (input.detail < 2.5)
	{
		float pelvic_u = 0.5 + atan2(input.world_position.x, input.world_position.z + 0.05) / tau;
		SilkSkinLayer hip = skin_at_uv(normal, 0.04, 0.22, 0.0, pelvic_u, 5.0, float2(0.51, 0.31), y);
		color = light_torso(illuminate_skin(hip, input.world_position, 0.0, 1.0), hip.normal);
		if (y > 3.93)
		{
			SilkSkinLayer waist = skin_at_uv(normal, 0.04, 0.22, 0.0, input.uv.x, 5.0, float2(0.51, 0.31), y);
			color = lerp(color,
						 light_torso(illuminate_skin(waist, input.world_position, 0.0, 1.0), waist.normal),
						 smoothstep(3.93, 4.00, y));
		}
	}
	else if (input.detail < 3.5)
	{
		float dy = y - 4.187;
		float dx = input.world_position.x - 0.085 * dy;
		float front_navel = smoothstep(0.20, 0.90, cos(angle));
		float hollow = skin_bell(dx, 0.0, 0.021) * skin_bell(dy, 0.004, 0.031) * front_navel;
		float lid_y = 0.026 - 0.009 * pow(dx / 0.030, 2.0) + 0.07 * dx;
		float inner_fold = skin_bell(dx, 0.001, 0.022) * skin_bell(dy, lid_y - 0.010, 0.0065) * front_navel;
		float warmth = 0.13 * front_navel * skin_bell(dy, 0.005, 0.27) + 0.26 * hollow - 0.15 * (1.0 - front_navel);
		float golden = 0.15 + 0.32 * abs(sin(angle)) + 0.16 * skin_bell(dy, -0.115, 0.12);
		SilkSkinLayer skin = skin_at_uv(normal, warmth, golden, -0.016, input.uv.x, 5.0, float2(0.51, 0.31), y);
		color = illuminate_skin(skin, input.world_position, 0.0, 1.0 - 0.26 * hollow - 0.18 * inner_fold);
		color = light_torso(color, skin.normal);
	}
	else
	{
		float azimuth = atan2(input.world_position.x, input.world_position.z + 0.052) / tau;
		float2 yarn = float2(azimuth * 708.0, y * 297.0);
		float wale = brief_band(yarn.x + 0.19 * cos(tau * yarn.y));
		float course = brief_band(yarn.y + 0.23 * cos(tau * yarn.x));
		float fiber = 0.60 * wale + 0.40 * course;
		float2 tex = float2(azimuth * 150.0, y * 46.0);
		float marl =
			0.55 * (brief_noise(tex * float2(2.0, 4.0)) - 0.5) + 0.45 * (brief_noise(tex * float2(1.5, 11.0)) - 0.5);
		if (dot(normal, view_direction) < 0.0)
			normal = -normal;
		float3 tangent = normalize(float3(normal.z, 0.0, -normal.x) + float3(0.0001, 0.0, 0.0));
		float3 bitangent = normalize(cross(normal, tangent));
		normal = normalize(normal + 0.048 * wale * tangent + 0.030 * course * bitangent);
		float binding = 1.0 - smoothstep(0.010, 0.019, input.uv.y);
		float stitch =
			exp(-pow((input.uv.y - 0.0125) / 0.0017, 2.0)) * (0.5 + 0.5 * brief_band(azimuth * 390.0 + y * 210.0));
		float3 dye = float3(0.794, 0.676, 0.819) * (0.98 + 0.038 * marl + 0.021 * fiber - 0.031 * binding);
		dye += binding * float3(0.013, 0.010, 0.022);
		float3 key = normalize(float3(-0.81, 0.70, 0.65));
		float3 fill = normalize(float3(0.67, 0.58, -0.84));
		float key_light = smoothstep(-0.35, 0.90, dot(normal, key));
		float fill_light = smoothstep(-0.18, 0.94, dot(normal, fill));
		float3 view_normal = dot(normal, view_direction) >= 0.0 ? normal : -normal;
		float facing = saturate(dot(view_normal, view_direction));
		float silk = 0.60 * pow(max(dot(view_normal, normalize(key + view_direction)), 0.0), 18.0) +
					 0.35 * pow(max(dot(view_normal, normalize(fill + view_direction)), 0.0), 13.0);
		color = dye * (0.47 + 0.54 * key_light + 0.34 * fill_light);
		color += float3(0.116, 0.113, 0.109) * silk +
				 0.033 * pow(1.0 - facing, 2.5) * (0.28 + 0.72 * max(key_light, fill_light));
		color += (0.023 * fiber + 0.017 * marl) * (0.55 + 0.45 * key_light) + 0.032 * stitch;
		float enclosure = exp(-pow(input.world_position.x / 0.16, 2.0)) * (1.0 - smoothstep(3.12, 3.46, y));
		color *= 1.0 - 0.25 * enclosure * (0.33 + 0.67 * smoothstep(-0.2, 0.87, -normal.y));
		color *= 1.0 - 0.30 * brief_seat_cavity(input.world_position);
	}
	color *= hem_light(input.world_position);
	return float4(color, 1.0);
}
