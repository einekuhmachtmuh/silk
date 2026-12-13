cbuffer Camera : register(b0)
{
	row_major float4x4 gMvp;
	row_major float4x4 gWorld;
	float4 gCamera;
	float4 gTint;
};

struct Particle
{
	float4 position;
	float4 velocity;
	float4 rest;
};

StructuredBuffer<Particle> gParticles : register(t0);

static const uint GRID_U = 64;
static const uint GRID_V = 88;
static const uint GRID_COLS = GRID_U + 1;
static const uint GRID_STRIDE = GRID_COLS * (GRID_V + 1);

struct VSInput
{
	float2 uv : TEXCOORD0;
	uint vertexId : SV_VertexID;
};

struct VSOutput
{
	float4 position : SV_POSITION;
	float3 worldPosition : TEXCOORD0;
	float3 normal : TEXCOORD1;
	float3 tangent : TEXCOORD2;
	float2 uv : TEXCOORD3;
};

VSOutput VSMain(VSInput input)
{
	VSOutput output;
	uint id = input.vertexId;
	uint local = id % GRID_STRIDE;
	uint row = local / GRID_COLS;
	uint col = local - row * GRID_COLS;
	uint leg = id / GRID_STRIDE;
	uint base = leg * GRID_STRIDE;
	uint leftCol = col == 0 ? GRID_U - 1 : col - 1;
	uint rightCol = col == GRID_U ? 1 : col + 1;
	float3 p = gParticles[id].position.xyz;
	float3 left = gParticles[base + row * GRID_COLS + leftCol].position.xyz;
	float3 right = gParticles[base + row * GRID_COLS + rightCol].position.xyz;
	float3 down = gParticles[row > 0 ? id - GRID_COLS : id].position.xyz;
	float3 up = gParticles[row < GRID_V ? id + GRID_COLS : id].position.xyz;
	float3 tangent = normalize(right - left);
	float3 vertical = up - down;
	float3 normal = normalize(cross(tangent, vertical));
	float4 worldPosition = mul(float4(p, 1.0), gWorld);

	output.position = mul(float4(p, 1.0), gMvp);
	output.worldPosition = worldPosition.xyz;
	output.normal = normalize(mul(float4(normal, 0.0), gWorld).xyz);
	output.tangent = normalize(mul(float4(tangent, 0.0), gWorld).xyz);
	output.uv = input.uv;
	return output;
}

float4 PSMain(VSOutput input) : SV_TARGET
{
	float3 N = normalize(input.normal);
	float3 T = normalize(input.tangent - N * dot(input.tangent, N));
	float3 V = normalize(gCamera.xyz - input.worldPosition);
	float3 L = normalize(float3(-0.52, 0.59, 0.92));
	float3 H = normalize(L + V);
	float facing = saturate(abs(dot(N, V)));
	float grazing = pow(1.0 - facing, 2.2);

	const float denier = 120.0;
	float wale = sin(input.uv.x * 2.0 * 3.14159265 * 190.0);
	float course = sin(input.uv.y * 2.0 * 3.14159265 * 460.0);
	float knit = 0.5 + 0.5 * wale * course;
	float anisotropic = pow(saturate(1.0 - abs(dot(H, T))), 22.0);
	float specular = pow(saturate(dot(reflect(-L, N), V)), 54.0);
	float silkGlint = (0.026 + 0.030 * anisotropic) * (0.75 + 0.25 * knit);
	float denierDensity = saturate(denier / 120.0);

	float3 base = gTint.rgb * (0.52 + 0.11 * saturate(dot(N, L)));
	base += float3(0.085, 0.083, 0.092) * (silkGlint + 0.016 * specular);
	base += float3(0.025, 0.032, 0.043) * grazing * (0.55 + denierDensity * 0.45);
	base += float3(0.004, 0.004, 0.006) * knit;
	return float4(base, gTint.a);
}
