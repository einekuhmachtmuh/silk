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
StructuredBuffer<Particle> SourceParticles : register(t0);
StructuredBuffer<StitchNode> StitchNodes : register(t1);
StructuredBuffer<uint> StitchParticleNode : register(t2);
StructuredBuffer<uint> StitchAdjacency : register(t3);
StructuredBuffer<StitchFace> StitchFaces : register(t4);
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
	uint gStitchPatchEnabled;
	uint3 gStitchPad;
};

static const float TAU = 6.28318530718;
static const float SADDLE_ANGLE = 4.71238898038;
static const uint SADDLE_START_ROW = 114;
static const uint SADDLE_U = 16;
static const uint SADDLE_V = 50;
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

float3 StitchNodeNormal(uint nodeId, uint particleId)
{
	StitchNode node = StitchNodes[nodeId];
	float3 across;
	float3 vertical;
	float3 normal;
	if (node.copyCount > 1 && node.faceCount > 0)
	{
		normal = 0.0;
		for (uint i = 0u; i < node.faceCount; i++)
		{
			StitchFace face = StitchFaces[node.faceOffset + i];
			float3 a = SourceParticles[face.a].position.xyz;
			float3 b = SourceParticles[face.b].position.xyz;
			float3 c = SourceParticles[face.c].position.xyz;
			normal += cross(b - a, c - a);
		}
	}
	else if (particleId < 2 * gGridStride)
	{
		uint local = particleId % gGridStride;
		uint row = local / (gGridU + 1);
		uint column = local - row * (gGridU + 1);
		uint base = (particleId / gGridStride) * gGridStride;
		uint leftColumn = column == 0 ? gGridU - 1 : column - 1;
		uint rightColumn = column == gGridU ? 1 : column + 1;
		uint left = base + row * (gGridU + 1) + leftColumn;
		uint right = base + row * (gGridU + 1) + rightColumn;
		uint down = row > 0 ? particleId - (gGridU + 1) : particleId;
		uint up = row < gGridV ? particleId + (gGridU + 1) : particleId;
		across = SourceParticles[right].position.xyz - SourceParticles[left].position.xyz;
		vertical = SourceParticles[up].position.xyz - SourceParticles[down].position.xyz;
		normal = cross(across, vertical);
	}
	else
	{
		uint local = particleId - 2 * gGridStride;
		uint row = local / (SADDLE_U + 1);
		uint column = local - row * (SADDLE_U + 1);
		uint base = 2 * gGridStride;
		uint left = base + row * (SADDLE_U + 1) + (column > 0 ? column - 1 : column);
		uint right = base + row * (SADDLE_U + 1) + (column < SADDLE_U ? column + 1 : column);
		uint down = row > 0 ? particleId - (SADDLE_U + 1) : particleId;
		uint up = row < SADDLE_V ? particleId + (SADDLE_U + 1) : particleId;
		across = SourceParticles[right].position.xyz - SourceParticles[left].position.xyz;
		vertical = SourceParticles[up].position.xyz - SourceParticles[down].position.xyz;
		normal = cross(across, vertical);
	}
	float lengthSquared = dot(normal, normal);
	return lengthSquared > 1.0e-16 ? normal * rsqrt(lengthSquared) : float3(0.0, 1.0, 0.0);
}

[numthreads(64, 1, 1)] void CSMain(uint3 dispatchId : SV_DispatchThreadID)
{
	uint id = dispatchId.x;
	if (id >= gParticleCount)
		return;
	Particle particle = SourceParticles[id];
	if (gDragEnabled == 0)
	{
		particle.position = particle.rest;
		particle.velocity = 0.0;
		DestinationParticles[id] = particle;
		return;
	}

	if (gStitchPatchEnabled != 0)
	{
		uint nodeId = StitchParticleNode[id];
		if (nodeId == 0xffffffff)
		{
			particle.position = particle.rest;
			particle.velocity = 0.0;
			DestinationParticles[id] = particle;
			return;
		}
		StitchNode node = StitchNodes[nodeId];
		if (node.weight <= 0.0)
		{
			particle.position = particle.rest;
			particle.velocity = 0.0;
			DestinationParticles[id] = particle;
			return;
		}

		Particle representative = SourceParticles[node.representative];
		float3 displacement = representative.position.xyz - representative.rest.xyz;
		float3 neighbourCoupling = 0.0;
		for (uint k = 0u; k < node.adjacentCount; k++)
		{
			uint adjacentId = StitchAdjacency[node.adjacentOffset + k];
			StitchNode adjacentNode = StitchNodes[adjacentId];
			Particle adjacent = SourceParticles[adjacentNode.representative];
			neighbourCoupling += adjacent.position.xyz - adjacent.rest.xyz - displacement;
		}

		float3 target = 0.0;
		if (gDragEnabled == 1)
			target = float3(gDragX - gDragOriginX, gDragY - gDragOriginY, gDragZ - gDragOriginZ);
		float3 normal = StitchNodeNormal(nodeId, node.representative);
		float normalLoad = dot(target, normal);
		float lift = max(0.0, normalLoad);
		float slide = 0.08 + 0.60 * smoothstep(0.09, 0.44, lift);
		float shear = length(target - normalLoad * normal);
		float outward = (1.0 - slide) * lift + 0.25 * shear;
		target = slide * target + outward * normal;

		float damping = gDragEnabled == 1 ? 34.0 : 2.0 * sqrt(gStiffness);
		float3 force = (target * node.weight - displacement) * gStiffness + neighbourCoupling * gDragStrength;
		float3 velocity = (representative.velocity.xyz + force * gDt) * exp(-damping * gDt);
		float3 nextPosition = representative.rest.xyz + displacement + velocity * gDt;
		particle.position = float4(nextPosition, 1.0);
		particle.velocity = float4(velocity, 0.0);
		DestinationParticles[id] = particle;
		return;
	}

	uint legParticleCount = 2 * gGridStride;
	if (id >= legParticleCount)
	{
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

	float3 target = 0.0;
	if (gDragEnabled == 1)
		target = float3(gDragX - gDragOriginX, gDragY - gDragOriginY, gDragZ - gDragOriginZ);
	float damping = gDragEnabled == 1 ? 34.0 : 12.55;
	float3 force = (target * weight - displacement) * gStiffness + neighbourCoupling * gDragStrength;
	float3 velocity = (particle.velocity.xyz + force * gDt) * exp(-damping * gDt);
	float3 nextPosition = restP + displacement + velocity * gDt;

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
