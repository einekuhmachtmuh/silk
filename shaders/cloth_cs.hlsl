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
};

float3 SpringForce(uint neighborIndex, float3 p, float3 restP)
{
	Particle other = SourceParticles[neighborIndex];
	float3 delta = other.position.xyz - p;
	float3 restDelta = other.rest.xyz - restP;
	float currentLength = max(length(delta), 1.0e-5);
	float restLength = length(restDelta);
	return (delta / currentLength) * (currentLength - restLength);
}

[numthreads(64, 1, 1)]
void CSMain(uint3 dispatchId : SV_DispatchThreadID)
{
	uint id = dispatchId.x;
	if (id >= gParticleCount)
		return;

	Particle particle = SourceParticles[id];
	uint local = id % gGridStride;
	uint leg = id / gGridStride;
	uint cols = gGridU + 1;
	uint row = local / cols;
	uint column = local - row * cols;
	uint base = leg * gGridStride;
	uint leftColumn = column == 0 ? gGridU - 1 : column - 1;
	uint rightColumn = column == gGridU ? 1 : column + 1;
	uint left = base + row * cols + leftColumn;
	uint right = base + row * cols + rightColumn;
	uint down = row > 0 ? id - cols : id;
	uint up = row < gGridV ? id + cols : id;

	float3 p = particle.position.xyz;
	float3 restP = particle.rest.xyz;

	if (row == 0 || row == gGridV)
	{
		particle.position = particle.rest;
		particle.velocity = 0.0;
		DestinationParticles[id] = particle;
		return;
	}

	float3 force = 0.0;
	force += SpringForce(left, p, restP);
	force += SpringForce(right, p, restP);
	force += SpringForce(down, p, restP);
	force += SpringForce(up, p, restP);

	float3 acceleration = force * gStiffness;
	acceleration += float3(0.0, -0.34, 0.0);
	acceleration += float3(sin(gTime * 0.73 + restP.y * 1.7), 0.0,
		cos(gTime * 0.61 + restP.x * 2.0)) * gWindStrength;

	if (gDragEnabled != 0)
	{
		float3 target = float3(gDragX, gDragY, gDragZ);
		float3 offset = target - p;
		float influence = exp(-dot(offset, offset) * 16.0);
		acceleration += offset * (gDragStrength * influence);
		if (id == gDragIndex)
		{
			particle.position.xyz = target;
			particle.velocity.xyz = 0.0;
			DestinationParticles[id] = particle;
			return;
		}
	}

	float3 velocity = (particle.velocity.xyz + acceleration * gDt) * exp(-5.2 * gDt);
	float3 nextPosition = p + velocity * gDt;

	float centerX = leg == 0 ? -0.158 : 0.158;
	float y = nextPosition.y;
	float calf = exp(-pow((y - 0.68) / 0.43, 2.0));
	float thigh = saturate((y - 1.34) / (2.62 - 1.34));
	thigh = thigh * thigh * (3.0 - 2.0 * thigh);
	float radius = 0.071 + 0.040 * calf + 0.104 * thigh + 0.010;
	float2 radial = float2(nextPosition.x - centerX, nextPosition.z);
	float radialLength = max(length(radial), 1.0e-5);
	if (radialLength < radius)
	{
		nextPosition.x = centerX + radial.x / radialLength * radius;
		nextPosition.z = radial.y / radialLength * radius;
		velocity *= 0.68;
	}

	particle.position = float4(nextPosition, 1.0);
	particle.velocity = float4(velocity, 0.0);
	DestinationParticles[id] = particle;
}
