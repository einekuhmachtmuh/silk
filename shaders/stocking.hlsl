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
struct StitchNode
{
	uint representative;
	uint adjacentOffset;
	uint adjacentCount;
	uint faceOffset;
	uint faceCount;
	uint copyCount;
	float weight;
	float loadWeight;
};
struct StitchFace
{
	uint a;
	uint b;
	uint c;
};
struct StockAttribute
{
	float3 restWale;
	float3 riseWeave;
};
StructuredBuffer<Particle> gParticles : register(t0);
StructuredBuffer<uint> gParticleStitchNodes : register(t1);
StructuredBuffer<StitchNode> gStitchNodes : register(t2);
StructuredBuffer<StitchFace> gStitchFaces : register(t3);
StructuredBuffer<StockAttribute> gStockAttributes : register(t4);

float3 ResolveStitchNormal(uint particleId, float3 fallback)
{
	uint nodeId = gParticleStitchNodes[particleId];
	if (nodeId == 0xffffffff)
		return fallback;
	StitchNode node = gStitchNodes[nodeId];
	if (node.copyCount <= 1 || node.faceCount == 0)
		return fallback;
	float3 normal = 0.0;
	for (uint i = 0u; i < node.faceCount; i++)
	{
		StitchFace face = gStitchFaces[node.faceOffset + i];
		float3 a = gParticles[face.a].position.xyz;
		float3 b = gParticles[face.b].position.xyz;
		float3 c = gParticles[face.c].position.xyz;
		normal += cross(b - a, c - a);
	}
	float lengthSquared = dot(normal, normal);
	return lengthSquared > 1.0e-16 ? normal * rsqrt(lengthSquared) : fallback;
}

static const uint GRID_U = 128;
static const uint GRID_V = 140;
static const uint GRID_COLS = GRID_U + 1;
static const uint GRID_STRIDE = GRID_COLS * (GRID_V + 1);
static const uint LEG_PARTICLE_COUNT = 2 * GRID_STRIDE;
static const uint SADDLE_U = 16;
static const uint SADDLE_V = 50;
static const uint SADDLE_COLS = SADDLE_U + 1;
static const uint SADDLE_STRIDE = SADDLE_COLS * (SADDLE_V + 1);
static const float TAU = 6.28318530718;
static const float DENIER = 120.0;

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
	float3 wale : TEXCOORD2;
	float2 uv : TEXCOORD3;
	float elongation : TEXCOORD4;
	float3 riseChart : TEXCOORD5;
};

VSOutput VSMain(VSInput input)
{
	VSOutput o;
	uint id = input.vertexId;
	if (id >= LEG_PARTICLE_COUNT)
	{
		uint local = id - LEG_PARTICLE_COUNT;
		uint row = local / SADDLE_COLS;
		uint col = local - row * SADDLE_COLS;
		uint leftId = row * SADDLE_COLS + (col > 0 ? col - 1 : col);
		uint rightId = row * SADDLE_COLS + (col < SADDLE_U ? col + 1 : col);
		uint downId = row > 0 ? id - SADDLE_COLS : id;
		uint upId = row < SADDLE_V ? id + SADDLE_COLS : id;
		Particle p = gParticles[id];
		float3 across = gParticles[rightId].position.xyz - gParticles[leftId].position.xyz;
		float3 vertical = gParticles[upId].position.xyz - gParticles[downId].position.xyz;
		float3 normal = ResolveStitchNormal(id, normalize(cross(across, vertical)));
		StockAttribute attribute = gStockAttributes[id];

		float4 wp = mul(float4(p.position.xyz, 1), gWorld);
		o.position = mul(float4(p.position.xyz, 1), gMvp);
		o.worldPosition = wp.xyz;
		o.normal = normalize(mul(float4(normal, 0), gWorld).xyz);
		o.wale = normalize(mul(float4(attribute.restWale, 0), gWorld).xyz);
		o.uv = input.uv;
		o.elongation = 0.0;
		o.riseChart = attribute.riseWeave;
		return o;
	}
	uint local = id % GRID_STRIDE;
	uint row = local / GRID_COLS;
	uint col = local - row * GRID_COLS;
	uint base = (id / GRID_STRIDE) * GRID_STRIDE;
	uint leftCol = (col == 0) ? GRID_U - 1 : col - 1;
	uint rightCol = (col == GRID_U) ? 1 : col + 1;
	uint leftId = base + row * GRID_COLS + leftCol;
	uint rightId = base + row * GRID_COLS + rightCol;
	uint downId = (row > 0) ? id - GRID_COLS : id;
	uint upId = (row < GRID_V) ? id + GRID_COLS : id;
	Particle p = gParticles[id];
	float3 pos = p.position.xyz;
	float3 left = gParticles[leftId].position.xyz;
	float3 right = gParticles[rightId].position.xyz;
	float3 down = gParticles[downId].position.xyz;
	float3 up = gParticles[upId].position.xyz;
	float3 restLeft = gParticles[leftId].rest.xyz;
	float3 restRight = gParticles[rightId].rest.xyz;
	float3 restDown = gParticles[downId].rest.xyz;
	float3 restUp = gParticles[upId].rest.xyz;
	float3 across = right - left;
	float3 vertical = up - down;
	float3 restAcross = restRight - restLeft;
	float3 restVertical = restUp - restDown;
	float stretchU = length(across) / max(length(restAcross), 1.e-5) - 1.0;
	float stretchV = length(vertical) / max(length(restVertical), 1.e-5) - 1.0;
	float3 normal = ResolveStitchNormal(id, normalize(cross(across, vertical)));
	StockAttribute attribute = gStockAttributes[id];

	float4 wp = mul(float4(pos, 1), gWorld);
	o.position = mul(float4(pos, 1), gMvp);
	o.worldPosition = wp.xyz;
	o.normal = normalize(mul(float4(normal, 0), gWorld).xyz);
o.wale = normalize(mul(float4(attribute.restWale, 0), gWorld).xyz);
	o.uv = input.uv;
	o.elongation = clamp(max(stretchU, stretchV), 0.0, 5.0);
	o.riseChart = attribute.riseWeave;
	return o;
}
float hash21(float2 p)
{
	p = frac(p * float2(.1031, .11369));
	p += dot(p, p.yx + 19.19);
	return frac((p.x + p.y) * p.x);
}
float noise2(float2 p)
{
	float2 i = floor(p), f = frac(p);
	f = f * f * (3.0 - 2.0 * f);
	return lerp(
		lerp(hash21(i), hash21(i + float2(1, 0)), f.x), lerp(hash21(i + float2(0, 1)), hash21(i + 1.0), f.x), f.y);
}
float band(float phase)
{
	float width = fwidth(phase);
	return cos(phase * TAU) * exp(-3.2 * pow(width, 2.0));
}
float4 knitDetail(float2 uv)
{
	float2 yarn = uv * float2(242.0, 660.0);
	float knit = band(yarn.y + .24 * cos(TAU * yarn.x)) * .55 + band(2.0 * yarn.x + abs(frac(yarn.y) - .5)) * .45;
	float2 footprint = fwidth(yarn);
	float resolved = 1.0 - smoothstep(.19, .58, max(footprint.x, footprint.y));
	float course = frac(yarn.y);
	float needle = abs(frac(yarn.x + .5) - .5);
	float yarnPath = .09 + .27 * sin(3.14159265 * course);
	float filament = exp(-pow((needle - yarnPath) / .090, 2.0));
	float slub = (noise2(float2(uv.x * 47.0, uv.y * 1160.0)) - .5) * exp(-fwidth(uv.y) * 410.0);
	float wale = band(uv.x * 157.0 + .10 * sin(TAU * uv.y * 12.0));
	return float4(knit, resolved * (filament - .30), slub, wale);
}
float stripReflection(float3 L, float3 V, float3 N, float3 wale, float3 course, float width, float lengthwise)
{
	float3 H = normalize(L + V);
	float2 slope = float2(dot(H, course) / width, dot(H, wale) / lengthwise);
	return exp(-dot(slope, slope)) * smoothstep(-.15, .30, dot(N, L)) * smoothstep(.16, .70, dot(N, H));
}
float3 keyLight()
{
	return normalize(float3(-.72, .64, .91));
}
float3 edgeLight()
{
	return normalize(float3(.81, .34, -.91));
}
float3 sightLine(float3 worldPosition)
{
	return normalize(gCamera.xyz - worldPosition);
}
float seatCavity(float3 p)
{
	return smoothstep(.14, .39, -p.z) * exp(-pow(p.x / .092, 2.0)) * smoothstep(3.02, 3.21, p.y) *
		   (1.0 - smoothstep(3.38, 3.78, p.y));
}
float seatContact(float3 p, float3 normal)
{
	float ax = abs(p.x);
	float foldY = 3.008 + .72 * (ax - .275) * (ax - .275) + .035 * exp(-pow(ax / .11, 2.0));
	float span = smoothstep(.004, .080, ax) * (1.0 - smoothstep(.44, .72, ax));
	float contact =
		.145 * exp(-pow((p.y - (foldY - .006)) / .049, 2.0)) + .048 * exp(-pow((p.y - (foldY - .032)) / .12, 2.0));
	return 1.0 - .16 * seatCavity(p) -
		   span * contact * smoothstep(.18, .70, -normal.z) * (.58 + .42 * smoothstep(-.1, .6, -normal.y));
}

float4 PSMain(VSOutput input) : SV_TARGET
{
	float3 N = normalize(input.normal);
	float3 V = sightLine(input.worldPosition);
	float facing = abs(dot(N, V));
	float4 detail = knitDetail(input.uv);
	if (input.riseChart.z > 0.0)
		detail = lerp(detail, knitDetail(input.riseChart.xy), input.riseChart.z);
	float knit = detail.x, loops = detail.y, slub = detail.z, wale = detail.w;
	float pull = clamp(input.elongation, 0.0, 5.0);
	float retained = 1.0 / (1.0 + 2.65 * pull);
	float base = .246 + .0060 * DENIER;
	float density = 1.0 - pow(1.0 - base, 1.0 / max(.20, pow(facing, .71)));
	density += .039 * knit + .083 * slub + .115 * loops;
	float3 Nlight = dot(N, V) >= 0.0 ? N : -N;
	float3 dpdx = ddx(input.worldPosition), dpdy = ddy(input.worldPosition);
	float2 du = ddx(input.uv), dv = ddy(input.uv);
	float3 tangent = du.x * dpdy - dv.x * dpdx;
	tangent *= sign(du.x * dv.y - du.y * dv.x);
	tangent -= Nlight * dot(tangent, Nlight);
	float3 W = normalize(tangent);
	float3 restAxis = input.wale - Nlight * dot(input.wale, Nlight);
	float relaxed = smoothstep(2.85, 3.12, input.worldPosition.y) * (1.0 - smoothstep(.03, .30, pull));
	if (length(restAxis) > .1)
		W = normalize(lerp(W, normalize(restAxis) * (dot(restAxis, W) < 0.0 ? -1.0 : 1.0), relaxed));
	float3 T = normalize(cross(W, Nlight));
	float3 softbox = normalize(float3(-.57, .44, .96));
	float3 rimBox = normalize(float3(.92, .24, -.58));
	float soft = stripReflection(softbox, V, Nlight, W, T, .48, .86);
	float silk = stripReflection(softbox, V, Nlight, W, T, .215, .72);
	float rim = stripReflection(rimBox, V, Nlight, W, T, .24, .76);
	float grazing = pow(1.0 - facing, 2.3);
	float3 dye = float3(.092, .091, .098);
	float3 C = dye * (.75 + .25 * max(dot(Nlight, keyLight()), 0.0));
	C += float3(.105, .10, .115) * grazing;
	C += float3(.053, .086, .106) * pow(max(dot(Nlight, edgeLight()), 0.0), 3.6);
	C += .059 * loops + knit * .045 + slub * .063 + min(pull, 1.0) * float3(.050, .056, .055) * wale;
	C += float3(.023, .023, .026) * pow(1.0 - facing, 3.6);
	C += float3(.032, .049, .050) * min(pull, 1.4);
	float rib = band(input.uv.x * 189.0 + .13 * cos(TAU * input.uv.y * 82.0));
	if (input.riseChart.z > 0.0)
		rib = lerp(rib,
				band(input.riseChart.x * 189.0 + .13 * cos(TAU * input.riseChart.y * 82.0)),
				input.riseChart.z);
	float stretchedKnit = lerp(.53 * knit + .47 * rib, rib, .55 * smoothstep(.65, 1.8, pull));
	float thinSheet = 1.0 - pow(1.0 - clamp(density, .001, .992), retained);
	density = thinSheet;
	density += .094 * stretchedKnit * (1.0 - retained) * sqrt(retained);
	C += .090 * stretchedKnit * (1.0 - retained);
	float glints = clamp(1.0 + .40 * knit + .85 * loops + .34 * slub, .52, 1.55);
	float gloss = 1.0;
	C += gloss * ((1.0 - .48 * smoothstep(2.77, 3.26, input.worldPosition.y) * smoothstep(.18, .80, N.z)) *
					  (float3(.213, .201, .207) * soft + float3(.154, .147, .148) * silk) * glints +
				  float3(.10, .26, .29) * rim);
	float hem = smoothstep(2.1, 2.35, input.worldPosition.y);
	C *= lerp(1.0, seatContact(input.worldPosition, N), hem);
	return float4(C, saturate(density));
}