struct Particle { float4 position; float4 velocity; float4 rest; };
StructuredBuffer<Particle> SourceParticles : register(t0);
RWStructuredBuffer<Particle> DestinationParticles : register(u0);

cbuffer ClothParameters : register(b0)
{
	float gDt; float gTime; float gWindStrength; float gDragStrength;
	uint gParticleCount; uint gGridU; uint gGridV; uint gGridStride;
	uint gDragEnabled; uint gDragIndex;
	float gDragX; float gDragY; float gDragZ; float gStiffness;
	float gPad0; float gPad1;
	float gDragOriginX; float gDragOriginY; float gDragOriginZ; float gPad2;
};

float3 SpringForce(uint neighborIndex,float3 p,float3 restP)
{
	Particle other=SourceParticles[neighborIndex];
	float3 delta=other.position.xyz-p;
	float3 restDelta=other.rest.xyz-restP;
	float currentLength=max(length(delta),1.0e-5);
	float restLength=length(restDelta);
	return (delta/currentLength)*(currentLength-restLength);
}

[numthreads(64,1,1)]
void CSMain(uint3 dispatchId : SV_DispatchThreadID)
{
	uint id=dispatchId.x;
	if(id>=gParticleCount)return;
	Particle particle=SourceParticles[id];
	uint legParticleCount=2*gGridStride;
	/* The source saddle is a sewn fitted patch, not a free rectangular cloth.
	 * Its particles remain on the source rest surface in this solver pass. */
	if(id>=legParticleCount){DestinationParticles[id]=particle;return;}
	/* No gravity/wind integration is applied to fitted hosiery when idle.
	 * silk.html changes its stretch field during an explicit fabric interaction. */
	if(gDragEnabled==0){
		particle.position=particle.rest;
		particle.velocity=0.0;
		DestinationParticles[id]=particle;
		return;
	}
	uint local=id%gGridStride;
	uint leg=id/gGridStride;
	uint cols=gGridU+1;
	uint row=local/cols;
	uint column=local-row*cols;
	uint base=leg*gGridStride;
	uint leftColumn=column==0?gGridU-1:column-1;
	uint rightColumn=column==gGridU?1:column+1;
	uint left=base+row*cols+leftColumn;
	uint right=base+row*cols+rightColumn;
	uint down=row>0?id-cols:id;
	uint up=row<gGridV?id+cols:id;
	float3 p=particle.position.xyz;
	float3 restP=particle.rest.xyz;
	if(row==0||row==gGridV){
		particle.position=particle.rest;particle.velocity=0.0;
		DestinationParticles[id]=particle;return;
	}
	float3 force=SpringForce(left,p,restP)+SpringForce(right,p,restP)
		+SpringForce(down,p,restP)+SpringForce(up,p,restP);
	float3 acceleration=force*gStiffness+(restP-p)*18.0;
	float3 velocity=(particle.velocity.xyz+acceleration*gDt)*exp(-5.2*gDt);
	float3 nextPosition=p+velocity*gDt;
	/* silk.html applies a Gaussian force to a local patch around the
	 * grabbed rest point. It does not pin one vertex to the cursor. */
	float3 dragDelta=float3(gDragX-gDragOriginX,gDragY-gDragOriginY,gDragZ-gDragOriginZ);
	float2 localOffset=restP.xz-float2(gDragOriginX,gDragOriginZ);
	float reach=smoothstep(2.08,max(2.45,restP.y-.12),gDragOriginY);
	float influence=reach*exp(-dot(localOffset,localOffset)/.52);
	float3 dragForce=float3(
		gDragStrength*.8333333*influence*dragDelta.x,
		influence*(.5*gDragStrength*dragDelta.y+.1875*gDragStrength*length(dragDelta.xz)),
		gDragStrength*.8333333*influence*dragDelta.z);
	acceleration+=dragForce;
	velocity=(velocity+acceleration*gDt)*exp(-2.0*gDt);
	nextPosition=p+velocity*gDt;
	/* Contact is resolved against the actual rest-surface tangent plane,
	 * not the old fixed-radius cylinders centered at +/-0.158. */
	float3 restAcross=SourceParticles[right].rest.xyz-SourceParticles[left].rest.xyz;
	float3 restVertical=SourceParticles[up].rest.xyz-SourceParticles[down].rest.xyz;
	float3 surfaceNormal=normalize(cross(restAcross,restVertical));
	float signedOffset=dot(nextPosition-restP,surfaceNormal);
	if(signedOffset<-.003){
		nextPosition+=surfaceNormal*(-.003-signedOffset);
		float inward=dot(velocity,surfaceNormal);
		if(inward<0.0)velocity-=surfaceNormal*inward;
	}
	particle.position=float4(nextPosition,1.0);
	particle.velocity=float4(velocity,0.0);
	DestinationParticles[id]=particle;
}