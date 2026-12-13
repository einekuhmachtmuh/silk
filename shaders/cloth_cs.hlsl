struct Particle
{
	float4 position;
	float4 velocity;
	float4 rest;
};
StructuredBuffer<Particle> SourceParticles : register(t0);
RWStructuredBuffer<Particle> DestinationParticles : register(u0);

cbuffer ClothParameters : register(b0)
{
	float gDt;
	float gTime;
	float gWindStrength;
	float gDragStrength;
	uint gParticleCount;
	uint gGridU;
	uint gGridV;
	uint gGridStride;
	uint gDragEnabled;
	uint gDragIndex;
	float gDragX;
	float gDragY;
	float gDragZ;
	float gStiffness;
	float gPad0;
	float gPad1;
	float gDragOriginX;
	float gDragOriginY;
	float gDragOriginZ;
	float gPad2;
	float gDragU;
	float gDragV;
	float gDragRadius;
	float gPad4;
};

static const float TAU = 6.28318530718;
static const float SADDLE_ANGLE = 4.71238898038;
static const uint SADDLE_START_ROW = 114;
static const float TORSO_HEIGHT = 3.92;

float PatchWeight(uint id, uint anchorLeg)
{
	uint leg = id / gGridStride;
	uint local = id - leg * gGridStride;
	uint cols = gGridU + 1;
	uint row = local / cols;
	uint column = local - row * cols;
	if (leg != anchorLeg || row == 0 || row == gGridV)
		return 0.0;

	/* The source legPatch chart identifies the duplicate U seam with column 0. */
	uint chartColumn = column == gGridU ? 0 : column;
	float u = (float)chartColumn / (float)gGridU;
	float deltaU = abs(u - gDragU);
	deltaU = min(deltaU, 1.0 - deltaU);

	/* Radius is measured once at the grabbed row on the CPU and shared
	 * by every particle in this patch, matching source legPatch(). */
	float radius = gDragRadius;
	float circumference = TAU * radius;
	float reach = min(.68, 2.6 * radius);
	if (reach < 1.0e-5)
		return 0.0;

	float dx = deltaU * circumference;
	float dy = abs((float)row / (float)gGridV - gDragV) * TORSO_HEIGHT;
	float normalizedDistance = length(float2(dx / reach, dy / .73));
	if (normalizedDistance >= 1.0)
		return 0.0;

	float a = ((float)chartColumn / (float)gGridU - .5) * TAU;
	float side = leg == 0 ? -1.0 : 1.0;
	float theta = atan2(cos(a), side * sin(a));
	if (row > SADDLE_START_ROW && abs(theta) > SADDLE_ANGLE)
		return 0.0;

	return pow(saturate(1.0 - normalizedDistance), 2.35);
}

[numthreads(64, 1, 1)] void CSMain(uint3 dispatchId : SV_DispatchThreadID)
{
	uint id = dispatchId.x;
	if (id >= gParticleCount)
		return;
	Particle particle = SourceParticles[id];
	uint legParticleCount = 2 * gGridStride;
	/* The sewn saddle remains on the fitted source surface. */
	if (id >= legParticleCount)
	{
		DestinationParticles[id] = particle;
		return;
	}

	/* No source cloth interaction is active: preserve the fitted rest geometry. */
	if (gDragEnabled == 0)
	{
		particle.position = particle.rest;
		particle.velocity = 0.0;
		DestinationParticles[id] = particle;
		return;
	}

	uint anchorLeg = gDragIndex / gGridStride;
	float weight = PatchWeight(id, anchorLeg);
	if (weight <= 0.0)
	{
		particle.position = particle.rest;
		particle.velocity = 0.0;
		DestinationParticles[id] = particle;
		return;
	}

	uint local = id - (id / gGridStride) * gGridStride;
	uint cols = gGridU + 1;
	uint row = local / cols;
	uint column = local - row * cols;
	uint chartColumn = column == gGridU ? 0 : column;
	uint base = (id / gGridStride) * gGridStride;
	uint leftColumn = chartColumn == 0 ? gGridU - 1 : chartColumn - 1;
	uint rightColumn = chartColumn == gGridU - 1 ? 0 : chartColumn + 1;
	uint left = base + row * cols + leftColumn;
	uint right = base + row * cols + rightColumn;
	uint down = base + (row - 1) * cols + chartColumn;
	uint up = base + (row + 1) * cols + chartColumn;

	float3 restP = particle.rest.xyz;
	float3 displacement = particle.position.xyz - restP;
	float3 neighbourCoupling = 0.0;
	Particle other;
	float3 otherDisplacement;

	if (PatchWeight(left, anchorLeg) > 0.0)
	{
		other = SourceParticles[left];
		otherDisplacement = other.position.xyz - other.rest.xyz;
		neighbourCoupling += otherDisplacement - displacement;
	}
	if (PatchWeight(right, anchorLeg) > 0.0)
	{
		other = SourceParticles[right];
		otherDisplacement = other.position.xyz - other.rest.xyz;
		neighbourCoupling += otherDisplacement - displacement;
	}
	if (PatchWeight(down, anchorLeg) > 0.0)
	{
		other = SourceParticles[down];
		otherDisplacement = other.position.xyz - other.rest.xyz;
		neighbourCoupling += otherDisplacement - displacement;
	}
	if (PatchWeight(up, anchorLeg) > 0.0)
	{
		other = SourceParticles[up];
		otherDisplacement = other.position.xyz - other.rest.xyz;
		neighbourCoupling += otherDisplacement - displacement;
	}

	/* Match silk.html physics(): local target spring, neighbour coupling,
	 * and the original held/released damping constants. */
	float3 target = 0.0;
	if (gDragEnabled == 1)
		target = float3(gDragX - gDragOriginX, gDragY - gDragOriginY, gDragZ - gDragOriginZ);
	float damping = gDragEnabled == 1 ? 34.0 : 12.55;
	float3 force = (target * weight - displacement) * gStiffness + neighbourCoupling * gDragStrength;
	float3 velocity = (particle.velocity.xyz + force * gDt) * exp(-damping * gDt);
	float3 nextPosition = restP + displacement + velocity * gDt;

	/* Preserve contact against the actual fitted rest surface. */
	float3 restAcross = SourceParticles[right].rest.xyz - SourceParticles[left].rest.xyz;
	float3 restVertical = SourceParticles[up].rest.xyz - SourceParticles[down].rest.xyz;
	float3 surfaceNormal = normalize(cross(restAcross, restVertical));
	float signedOffset = dot(nextPosition - restP, surfaceNormal);
	if (signedOffset < -.003)
	{
		nextPosition += surfaceNormal * (-.003 - signedOffset);
		float inward = dot(velocity, surfaceNormal);
		if (inward < 0.0)
			velocity -= surfaceNormal * inward;
	}

	particle.position = float4(nextPosition, 1.0);
	particle.velocity = float4(velocity, 0.0);
	DestinationParticles[id] = particle;
}
