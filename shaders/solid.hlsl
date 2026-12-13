cbuffer Camera : register(b0)
{
	row_major float4x4 gMvp;
	row_major float4x4 gWorld;
	float4 gCamera;
	float4 gTint;
};

Texture2D gDermis : register(t1);
Texture2D gGrain : register(t2);
Texture2D gPhoto : register(t3);
SamplerState gSkinSampler : register(s1);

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

struct SkinLayer
{
	float3 color;
	float3 normal;
	float roughness;
};

static const float TAU = 6.28318530718;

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

float3 keyLight()
{
	return normalize(float3(-0.73, 0.52, 0.87));
}

float3 edgeLight()
{
	return normalize(float3(0.81, 0.34, -0.91));
}

float3 sightLine(float3 worldPosition)
{
	return normalize(gCamera.xyz - worldPosition);
}

float bell(float x, float center, float width)
{
	float q = (x - center) / width;
	return exp(-q * q);
}

float3 safeNormalize(float3 value, float3 fallback)
{
	float lengthSquared = dot(value, value);
	return lengthSquared > 1.0e-10 ? value * rsqrt(lengthSquared) : fallback;
}

SkinLayer skinAtUV(float3 outward, float warmth, float golden, float dryness, float u, float tiles, float2 offset,
				   float worldY)
{
	uint width, height;
	float azimuth = u * TAU;
	float2 coord = float2(u * tiles, worldY * 1.55) + offset;
	float2 wide = float2(u, worldY * 0.61) + offset * 0.37;
	float3 field, broad, grainSample;
	float2 ridge, slope, texel;
	float blood, pigment, follicle;
	float3 albedo, tangent, bitangent;
	SkinLayer skin;

	gDermis.GetDimensions(width, height);
	texel = 1.0 / float2(max(width, 1u), max(height, 1u));
	coord += 0.023 * float2(sin(azimuth * 2.0 + worldY * 2.6), cos(azimuth + worldY * 3.2));
	field = gDermis.Sample(gSkinSampler, coord).rgb;
	broad = gDermis.Sample(gSkinSampler, wide).rgb;
	blood = (field.r - 0.50) * 0.98 + (broad.r - 0.50) * 0.78 + warmth;
	pigment = (field.g - 0.50) * 0.69 + (broad.g - 0.50) * 0.42;
	follicle = max(0.0, 0.535 - field.b);
	albedo = float3(0.931, 0.745, 0.660);
	albedo += blood * float3(0.044, -0.076, -0.059);
	albedo -= pigment * float3(0.084, 0.110, 0.099);
	albedo += golden * float3(0.021, 0.011, -0.044) - follicle * float3(0.19, 0.23, 0.20);
	grainSample = gGrain.Sample(gSkinSampler, coord * 3.0 + 0.032 * field.rg).rgb;
	ridge = float2(gDermis.Sample(gSkinSampler, coord + float2(texel.x, 0.0)).b - field.b,
				   gDermis.Sample(gSkinSampler, coord + float2(0.0, texel.y)).b - field.b);
	slope = (grainSample.rg - 0.502) * 0.49 - ridge * 0.83;
	tangent = safeNormalize(cross(float3(0.0, 1.0, 0.0), outward), float3(1.0, 0.0, 0.0));
	bitangent = safeNormalize(cross(outward, tangent), float3(0.0, 0.0, 1.0));
	skin.normal = safeNormalize(outward + slope.x * tangent + slope.y * bitangent, outward);
	skin.color = albedo + (grainSample.b - 0.55) * 0.025;
	skin.roughness = clamp(0.48 + dryness + (field.b - 0.52) * 0.23 + (broad.g - 0.5) * 0.14, 0.37, 0.64);
	return skin;
}

float skinReflection(float3 N, float3 V, float3 L, float roughness)
{
	float3 H = normalize(V + L);
	float nl = max(dot(N, L), 0.0);
	float nv = max(dot(N, V), 0.025);
	float nh = max(dot(N, H), 0.0);
	float a2 = pow(roughness, 4.0) + 0.017;
	float d = nh * nh * (a2 - 1.0) + 1.0;
	float distribution = a2 / (3.14159265 * d * d);
	float visibility = 0.5 / max(0.001, nv * sqrt(nl * nl * (1.0 - a2) + a2) +
										 nl * sqrt(nv * nv * (1.0 - a2) + a2));
	float fresnel = 0.031 + 0.969 * pow(1.0 - clamp(dot(V, H), 0.0, 1.0), 5.0);
	return distribution * visibility * fresnel * nl;
}

float3 illuminateSkin(SkinLayer skin, float3 worldPosition, float contact, float cavity)
{
	float3 N = skin.normal;
	float3 V = sightLine(worldPosition);
	float3 L = keyLight();
	float3 H = normalize(L + V);
	float nl = dot(N, L);
	float direct = clamp((nl + 0.18) / 1.18, 0.0, 1.0);
	float facing = max(0.0, dot(N, V));
	float3 scatter = float3(0.030, 0.013, 0.007) * (1.0 - direct);
	float3 color = skin.color * (0.54 + 0.40 * direct * (1.0 - contact) + 0.06 * facing) + scatter;
	float nh = max(dot(N, H), 0.0);
	float specular = 0.044 * pow(nh, 7.0) + 2.25 * skinReflection(N, V, L, skin.roughness);
	color += float3(1.0, 0.954, 0.905) * specular * (1.0 - contact);
	color += float3(0.79, 0.86, 0.95) * 0.80 *
			 skinReflection(N, V, normalize(float3(0.76, 0.25, 0.79)), skin.roughness + 0.055) * (1.0 - contact);
	color += float3(0.045, 0.048, 0.052) * pow(max(dot(N, edgeLight()), 0.0), 3.0) *
			 (0.55 + 0.45 * pow(1.0 - facing, 2.0));
	float fill = max(dot(N, normalize(float3(0.59, 0.62, -0.70))), 0.0);
	color += skin.color * 0.22 * fill * fill * smoothstep(2.70, 3.24, worldPosition.y) *
			 (1.0 - smoothstep(4.24, 4.60, worldPosition.y));
	float3 backLamp = normalize(float3(-0.24, 0.86, -0.88));
	float wrap = clamp((dot(N, backLamp) + 0.13) / 1.13, 0.0, 1.0);
	float reflected = pow(max(dot(N, normalize(backLamp + V)), 0.0), 10.0);
	color += (skin.color * 0.196 * wrap + 0.050 * reflected * wrap) *
			 smoothstep(2.54, 3.05, worldPosition.y);
	return color * cavity;
}

float3 lightTorso(float3 color, float3 N)
{
	float windowLight = dot(N, normalize(float3(-0.92, 0.36, 0.60)));
	color *= 0.85 + 0.16 * smoothstep(-0.50, 0.67, windowLight);
	color += float3(0.068, 0.063, 0.060) * pow(max(0.0, windowLight), 2.0);
	return color + float3(0.036, 0.040, 0.047) * pow(max(dot(N, edgeLight()), 0.0), 4.0);
}

float4 PSMain(VSOutput input) : SV_TARGET
{
	float3 N = normalize(input.normal);
	float3 V = sightLine(input.worldPosition);
	float y = input.worldPosition.y;
	float angle = (input.uv.x - 0.5) * TAU;
	float front = smoothstep(0.08, 0.83, cos(angle));
	float3 color;

	if (abs(input.detail) < 1.5)
	{
		float side = input.detail < 0.0 ? 1.0 : -1.0;
		float medial = side * sin(angle);
		float kneeY = side > 0.0 ? 1.608 : 1.63;
		float dy = y - kneeY;
		float blushWidth = 0.67 + 0.09 * smoothstep(-0.12, 0.13, dy);
		float blush = exp(-pow((dy + 0.024 * medial) / 0.205, 2.0) -
						  pow((medial - 0.055) / blushWidth, 2.0)) * front;
		float innerThigh = smoothstep(-0.10, 0.85, medial) * bell(y, 2.65, 0.61);
		float backKnee = bell(dy, 0.0, 0.22) * smoothstep(0.05, 0.88, -cos(angle));
		float warmth = 0.87 * blush + 0.20 * innerThigh + 0.15 * backKnee -
					   0.13 * bell(y, 1.02, 0.39) * front;
		float golden = 0.36 + 0.28 * cos(angle - 0.85) * bell(y, 2.22, 1.13);
		float2 skinOffset = input.detail < 0.0 ? float2(0.23, 0.64) : float2(0.78, 0.17);
		SkinLayer skin = skinAtUV(N, warmth, golden, 0.02 * front - 0.029 * blush,
								  input.uv.x, 3.0, skinOffset, y);
		float2 photoUV = float2(0.5 + 0.5 * side * sin(angle), saturate((y - 1.10) / 1.70));
		float photoDetail = gPhoto.Sample(gSkinSampler, photoUV).r - 0.502;
		skin.color += 0.25 * photoDetail * smoothstep(1.10, 1.29, y) * (1.0 - smoothstep(2.68, 2.80, y));
		float hollow = bell(y, kneeY - 0.106, 0.087) * bell(medial, -0.47, 0.26) +
					   0.72 * bell(y, kneeY - 0.065, 0.104) * bell(medial, 0.56, 0.23);
		float highThigh = smoothstep(2.72, 3.20, y);
		float innerContact = 0.13 * highThigh * smoothstep(0.60, 0.97, medial) * (0.58 + 0.42 * front);
		color = illuminateSkin(skin, input.worldPosition, 0.0,
							   (1.0 - 0.078 * hollow * front) * (1.0 - innerContact));
		if (y > 3.48)
		{
			float pelvicU = 0.5 + atan2(input.worldPosition.x, input.worldPosition.z + 0.05) / TAU;
			SkinLayer hip = skinAtUV(N, 0.04, 0.22, 0.0, pelvicU, 5.0, float2(0.51, 0.31), y);
			color = lerp(color, lightTorso(illuminateSkin(hip, input.worldPosition, 0.0, 1.0), hip.normal),
						 smoothstep(3.48, 3.82, y));
		}
	}
	else if (input.detail < 2.5)
	{
		float pelvicU = 0.5 + atan2(input.worldPosition.x, input.worldPosition.z + 0.05) / TAU;
		SkinLayer hip = skinAtUV(N, 0.04, 0.22, 0.0, pelvicU, 5.0, float2(0.51, 0.31), y);
		color = lightTorso(illuminateSkin(hip, input.worldPosition, 0.0, 1.0), hip.normal);
		if (y > 3.93)
		{
			SkinLayer waist = skinAtUV(N, 0.04, 0.22, 0.0, input.uv.x, 5.0, float2(0.51, 0.31), y);
			color = lerp(color, lightTorso(illuminateSkin(waist, input.worldPosition, 0.0, 1.0), waist.normal),
						 smoothstep(3.93, 4.00, y));
		}
	}
	else
	{
		float dy = y - 4.187;
		float dx = input.worldPosition.x - 0.085 * dy;
		float frontNavel = smoothstep(0.20, 0.90, cos(angle));
		float hollow = bell(dx, 0.0, 0.021) * bell(dy, 0.004, 0.031) * frontNavel;
		float lidY = 0.026 - 0.009 * pow(dx / 0.030, 2.0) + 0.07 * dx;
		float innerFold = bell(dx, 0.001, 0.022) * bell(dy, lidY - 0.010, 0.0065) * frontNavel;
		float warmth = 0.13 * frontNavel * bell(dy, 0.005, 0.27) + 0.26 * hollow - 0.15 * (1.0 - frontNavel);
		float golden = 0.15 + 0.32 * abs(sin(angle)) + 0.16 * bell(dy, -0.115, 0.12);
		SkinLayer skin = skinAtUV(N, warmth, golden, -0.016, input.uv.x, 5.0, float2(0.51, 0.31), y);
		color = illuminateSkin(skin, input.worldPosition, 0.0, 1.0 - 0.26 * hollow - 0.18 * innerFold);
		color = lightTorso(color, skin.normal);
	}
	return float4(color, 1.0);
}
