#include "silk.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* The following profile and shape functions are ported from silk.html.
 * Coordinates and landmarks are in the source model's world-space units. */
typedef SilkVec3 (*SilkPointFn)(void *, float, float);
typedef struct SilkPointContext { int kind; int side; } SilkPointContext;

static const float profile[][5] = {
	{0,.150f,.095f,.540f,-.245f},{.22f,.154f,.101f,.538f,-.258f},
	{.48f,.184f,.142f,.528f,-.273f},{.69f,.228f,.195f,.502f,-.307f},
	{.87f,.253f,.222f,.466f,-.326f},{1.08f,.250f,.241f,.422f,-.313f},
	{1.37f,.227f,.265f,.375f,-.258f},{1.50f,.224f,.291f,.353f,-.220f},
	{1.62f,.232f,.311f,.343f,-.202f},{1.71f,.236f,.313f,.345f,-.202f},
	{1.83f,.241f,.311f,.350f,-.212f},{2.00f,.260f,.328f,.363f,-.234f},
	{2.26f,.298f,.367f,.382f,-.261f},{2.54f,.346f,.396f,.401f,-.315f},
	{2.79f,.389f,.409f,.421f,-.390f},{3.03f,.424f,.413f,.427f,-.453f},
	{3.24f,.435f,.410f,.425f,-.498f},{3.42f,.424f,.401f,.422f,-.508f},
	{3.65f,.405f,.386f,.414f,-.468f},{3.92f,.380f,.350f,.400f,-.450f}
};
static const float torso_sections[][5] = {
	{2.86f,.852f,.409f,-.450f,0},{2.98f,.867f,.411f,-.507f,0},
	{3.12f,.878f,.411f,-.567f,0},{3.26f,.876f,.410f,-.612f,0},
	{3.39f,.861f,.407f,-.633f,0},{3.51f,.839f,.407f,-.632f,0},
	{3.65f,.798f,.413f,-.597f,0},{3.80f,.745f,.427f,-.545f,0},
	{3.92f,.700f,.436f,-.456f,0},{4.01f,.652f,.432f,-.365f,0},
	{4.115f,.602f,.417f,-.308f,0},{4.187f,.566f,.405f,-.291f,0},
	{4.32f,.521f,.389f,-.286f,0},{4.395f,.515f,.385f,-.290f,0}
};
static const float thigh_arch[][5] = {
	{2.48f,.082f,.177f,.175f,0},{2.70f,.057f,.153f,.146f,0},
	{2.87f,.045f,.137f,.122f,0},{2.99f,.044f,.124f,.096f,0},
	{3.09f,.048f,.111f,.068f,0},{3.145f,.054f,.103f,.049f,0},
	{3.185f,.055f,.091f,.037f,0},{3.23f,.045f,.078f,.033f,0},
	{3.27f,.031f,.066f,.027f,0},{3.32f,.016f,.049f,.020f,0},
	{3.37f,.005f,.029f,.013f,0},{3.42f,0,0,0,0}
};
#define PROFILE_COUNT ((unsigned)(sizeof(profile)/sizeof(profile[0])))
#define TORSO_COUNT ((unsigned)(sizeof(torso_sections)/sizeof(torso_sections[0])))
#define ARCH_COUNT ((unsigned)(sizeof(thigh_arch)/sizeof(thigh_arch[0])))
#define TORSO_HEIGHT 3.92f
#define PI_F 3.14159265358979323846f
#define SQRT_HALF 0.7071067811865475f

static float clampf_s(float x,float a,float b){return x<a?a:(x>b?b:x);}
static float smooth_s(float a,float b,float x){float t=clampf_s((x-a)/(b-a),0,1);return t*t*(3-2*t);}
static float gauss_s(float x,float c,float w){float q=(x-c)/w;return expf(-q*q);}
static SilkVec3 v3(float x,float y,float z){SilkVec3 p={x,y,z};return p;}
static SilkVec3 sub3(SilkVec3 a,SilkVec3 b){return v3(a.x-b.x,a.y-b.y,a.z-b.z);}
static SilkVec3 cross3(SilkVec3 a,SilkVec3 b){return v3(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
static void normalize3(SilkVec3 *v){float q=sqrtf(v->x*v->x+v->y*v->y+v->z*v->z);if(q>1e-12f){v->x/=q;v->y/=q;v->z/=q;}else *v=v3(0,0,1);}

static float curve_sample(const float rows[][5],unsigned count,float x,unsigned column)
{
	unsigned i=0;float slope0,slope1,h,t,q,da,db,w0,w1,h0,h1,left,right;
	if(x<=rows[0][0])return rows[0][column];
	if(x>=rows[count-1][0])return rows[count-1][column];
	while(i<count-2&&x>rows[i+1][0])++i;
	h=rows[i+1][0]-rows[i][0];t=clampf_s((x-rows[i][0])/h,0,1);q=t*t;
	h0=rows[i][0]-rows[i?i-1:i][0];h1=h;
	left=rows[i][column]-rows[i?i-1:i][column];right=rows[i+1][column]-rows[i][column];
	if(i==0)slope0=right/h1;
	else {da=left/h0;db=right/h1;if(da*db<=0)slope0=0;else{w0=2*h1+h0;w1=h1+2*h0;slope0=(w0+w1)/(w0/da+w1/db);}}
	if(i+2>=count)slope1=right/h1;
	else {h0=h1;h1=rows[i+2][0]-rows[i+1][0];left=right;right=rows[i+2][column]-rows[i+1][column];da=left/h0;db=right/h1;if(da*db<=0)slope1=0;else{w0=2*h1+h0;w1=h1+2*h0;slope1=(w0+w1)/(w0/da+w1/db);}}
	return (2*q*t-3*q+1)*rows[i][column]+(q*t-2*q+t)*h*slope0+(-2*q*t+3*q)*rows[i+1][column]+(q*t-q)*h*slope1;
}
static float sample_profile(float y,unsigned c){return curve_sample(profile,PROFILE_COUNT,y,c);}
static float half_depth(float y){return .5f*(sample_profile(y,2)-sample_profile(y,4));}
static void torso_section(float y,float *width,float *front,float *back)
{
	*width=curve_sample(torso_sections,TORSO_COUNT,y,1);
	*front=curve_sample(torso_sections,TORSO_COUNT,y,2);
	*back=curve_sample(torso_sections,TORSO_COUNT,y,3);
}
static SilkVec3 pelvic_surface(float y,float sn,float cs)
{
	float width,frontZ,backZ,x,ax,mid,depth,front,back,shaped,height,seat,cheek,groove,sacrum,backArc,belly,iliac;
	torso_section(y,&width,&frontZ,&backZ);x=width*sn;ax=fabsf(x);mid=.5f*(frontZ+backZ);depth=.5f*(frontZ-backZ);
	front=fmaxf(0,cs);back=fmaxf(0,-cs);shaped=1-smooth_s(3.80f,3.975f,y);
	height=3.008f+.72f*(ax-.275f)*(ax-.275f)+.035f*gauss_s(ax,0,.11f);
	seat=gauss_s(y,3.38f,.52f)*smooth_s(height-.18f,height+.14f,y);
	cheek=.048f*gauss_s(ax,.34f,.32f)*seat;
	groove=(.148f*gauss_s(y,3.31f,.36f)+.041f*gauss_s(y,3.65f,.33f))*gauss_s(x,0,.096f+.055f*smooth_s(3.30f,3.87f,y));
	sacrum=.023f*gauss_s(y,3.99f,.24f)*gauss_s(x,0,.091f)+.008f*gauss_s(y,3.91f,.18f)*gauss_s(ax,.245f,.11f);
	backArc=powf(back,1-.27f*shaped);
	belly=.030f*gauss_s(x,0,.39f)*gauss_s(y,3.86f,.33f)+.012f*gauss_s(x,0,.30f)*gauss_s(y,3.54f,.25f);
	iliac=.023f*gauss_s(ax,.55f,.155f)*gauss_s(y,4.00f,.25f);
	return v3(x,y,mid+depth*(front-backArc)+shaped*((groove+sacrum-cheek)*back+(belly+iliac)*front));
}
static SilkVec3 half_pelvis(float y,int side,float sn,float cs)
{
	float theta=atan2f(cs,(float)side*sn);
	if(fabsf(theta)<=.75f*PI_F+1e-8f){float phi=theta*2.0f/3.0f;return pelvic_surface(y,(float)side*cosf(phi),sinf(phi));}
	{float z=pelvic_surface(y,0,-1).z,anterior=pelvic_surface(y,0,1).z;return v3(0,y,z+(anterior-z)*clampf_s(.5f+cs*.70710678f,0,1));}
}
static float stance_height(float y,int side){return side<0?.018f*(1-smooth_s(2.76f,3.19f,y)):0;}
static float adductor_width(float y,float medial,float c)
{
	float gap=curve_sample(thigh_arch,ARCH_COUNT,y,1),rail=curve_sample(thigh_arch,ARCH_COUNT,y,c>=0?2:3),q=(1-medial)/(1-SQRT_HALF);
	return gap+(rail-gap)*q+.075f*fmaxf(0,q-1)*fmaxf(0,q-1);
}
static void leg_center(float y,int side,float *x,float *z)
{
	float bend=gauss_s(y,1.60f,.70f),support=.407f+.063f*(1-smooth_s(.32f,1.64f,y))-.044f*gauss_s(y,1.63f,.56f)+.022f*smooth_s(2.10f,3.23f,y);
	*x=(float)side*support+(side<0?.009f*bend:0);
	*z=.5f*(sample_profile(y,2)+sample_profile(y,4))+(side<0?-.085f+.010f*bend:.018f)*(1-smooth_s(2.53f,3.09f,y));
}
static SilkVec3 thigh_surface(float u,float v,int side)
{
	float y=v*TORSO_HEIGHT,a=(u-.5f)*2*PI_F,s=sinf(a),c=cosf(a),medial=-s*(float)side;
	float rx=sample_profile(y,1),rz=half_depth(y),cx,cz,anterior=fmaxf(0,c),posterior=fmaxf(0,-c);
	float joint=side<0?1.59f:1.63f,height,halfFace,capRadius,facet,recess,quad,tibialRidge,thighPlane,tendon,calfHeads,hamstrings,popliteal,calf,condyle;
	SilkVec3 point,upper;float blend,saddle,medialJoin,toSeat,toBelly,depthBlend,upperVolume,front,apron,underturn;
	leg_center(y,side,&cx,&cz);
	height=(y-joint)/.147f;halfFace=.32f+.18f*clampf_s((height+1)*.5f,0,1);
	capRadius=hypotf((medial-.055f)/halfFace,height+.074f*medial);
	facet=.023f*expf(-powf(capRadius,2.65f));
	recess=.023f*gauss_s(y,joint-.10f,.10f)*gauss_s(medial,-.50f,.25f)+.015f*gauss_s(y,joint-.05f,.12f)*gauss_s(medial,.56f,.23f)+.007f*gauss_s(y,joint-.15f,.065f)*gauss_s(medial,.12f,.36f);
	quad=.032f*gauss_s(y,joint+.24f,.18f)*gauss_s(medial,.58f,.34f);
	tibialRidge=.008f*gauss_s(y,joint-.245f,.145f)*gauss_s(medial,.065f,.24f);
	thighPlane=.014f*gauss_s(y,2.39f,.39f)*gauss_s(medial,-.25f,.44f);
	tendon=.010f*gauss_s(y,1.44f,.17f)*s*s;
	calfHeads=.026f*gauss_s(y,.97f,.24f)*gauss_s(medial,.44f,.27f)+.016f*gauss_s(y,1.05f,.23f)*gauss_s(medial,-.40f,.27f);
	hamstrings=.016f*gauss_s(y,joint+.10f,.25f)*(gauss_s(medial,-.58f,.21f)+.78f*gauss_s(medial,.58f,.19f));
	popliteal=.020f*gauss_s(y,joint-.025f+.024f*medial,.15f)*gauss_s(medial,.03f,.58f);
	calf=.022f*gauss_s(y,.87f,.30f)*fmaxf(0,medial)+.014f*gauss_s(y,1.07f,.24f)*fmaxf(0,-medial);
	condyle=(.010f+.005f*medial)*gauss_s(y,joint+.02f,.13f)*medial*medial;
	point=v3(cx+(rx+calf+condyle)*s,y+stance_height(y,side),cz+rz*c+(facet+quad+tibialRidge+thighPlane-recess-tendon)*anterior+(popliteal-hamstrings-calfHeads)*posterior);
	if(y>2.86f){
		upper=half_pelvis(y,side,s,c);blend=smooth_s(2.86f,3.68f,y);
		saddle=3.255f+.016f*fminf(1,fabsf(c)/SQRT_HALF)-(.036f+.033f*posterior)*smooth_s(.50f,.71f,medial)*smooth_s(.12f,.65f,fabsf(c));
		medialJoin=smooth_s(saddle-.139f,saddle,y)*smooth_s(.51f,.705f,medial);
		point.y+=(y-point.y)*medialJoin;point.x+=(upper.x-point.x)*blend;
		toSeat=smooth_s(2.87f,3.44f,y);toBelly=smooth_s(2.86f,3.57f,y);depthBlend=toBelly+(toSeat-toBelly)*posterior;
		point.z+=(upper.z-point.z)*(depthBlend+(1-depthBlend)*medialJoin);
		point.z-=.023f*gauss_s(y,3.16f,.161f)*posterior;
		upperVolume=smooth_s(2.74f,3.14f,y)*(1-smooth_s(3.31f,3.67f,y));point.z+=.009f*upperVolume*gauss_s(medial,.10f,.82f)*anterior;
		if(y<3.918f){front=smooth_s(.015f,.24f,point.z);apron=.018f*gauss_s(point.x,0,.29f)*gauss_s(y,3.64f,.21f);underturn=.029f*gauss_s(point.x,0,.23f)*gauss_s(y,3.255f,.119f);point.z+=front*(.62f*apron-underturn)*(1-smooth_s(3.81f,3.916f,y));}
	}
	if(medial>.42f&&y>2.48f&&y<3.68f){float influence=smooth_s(2.48f,2.71f,y)*smooth_s(.42f,SQRT_HALF-1e-8f,medial),inner=(float)side*adductor_width(y,medial,c),upperX=half_pelvis(y,side,s,c).x,t=smooth_s(3.27f,3.42f,y);point.x+=influence*(inner+(upperX-inner)*t-point.x);}
	if(y>2.96f&&y<3.62f){float turn=smooth_s(2.96f,3.13f,y)*(1-smooth_s(3.15f,3.61f,y));point.z-=(point.z+.034f)*turn*gauss_s(point.x,0,.19f)*.33f;}
	return point;
}
static SilkVec3 silk_leg_point(float u,float v,int side,float gap)
{
	SilkVec3 p=thigh_surface(u,v,side);float y=v*TORSO_HEIGHT;
	if(gap!=0){float cx,cz,medial=-sinf((u-.5f)*2*PI_F)*(float)side,sewn=fmaxf(smooth_s(3.18f,3.68f,y),smooth_s(3.03f,3.31f,y)*smooth_s(.70f,.96f,medial)),dx,dz,r;leg_center(y,side,&cx,&cz);dx=p.x-cx*(1-sewn);dz=p.z-cz;r=hypotf(dx,dz);if(r>1e-8f){p.x+=gap*dx/r;p.z+=gap*dz/r;}}
	return p;
}

/* Original silk.html tights chart: the two leg panels are cut at the
 * U-shaped opening and joined by a separate knitted saddle strip. */
#define SILK_SADDLE_ANGLE (0.75f * PI_F)
#define SILK_TIGHTS_TOP 4.015f
#define SILK_SADDLE_COURSE (114.0f * TORSO_HEIGHT / 140.0f)
static const float leg_opening[][5] = {
	{-180,3.154f,0,0,0},{-163,3.158f,0,0,0},{-151,3.168f,0,0,0},
	{-142,3.186f,0,0,0},{-135,3.211f,0,0,0},{-132.5f,3.244f,0,0,0},
	{-132.36f,3.320f,0,0,0},{-131.75f,3.428f,0,0,0},{-131.3f,3.485f,0,0,0},
	{-130.25f,3.532f,0,0,0},{-128.7f,3.570f,0,0,0},{-125.3f,3.640f,0,0,0},
	{-120.5f,3.700f,0,0,0},{-114.5f,3.750f,0,0,0},{-103.8f,3.800f,0,0,0},
	{-90,3.840f,0,0,0},{-76.6f,3.860f,0,0,0},{-48,3.881f,0,0,0},
	{-22,3.887f,0,0,0},{0,3.879f,0,0,0},{24,3.862f,0,0,0},
	{42.5f,3.838f,0,0,0},{53.6f,3.800f,0,0,0},{70.1f,3.750f,0,0,0},
	{83,3.700f,0,0,0},{93.8f,3.640f,0,0,0},{105.3f,3.550f,0,0,0},
	{115,3.440f,0,0,0},{120.2f,3.345f,0,0,0},{123.9f,3.290f,0,0,0},
	{128,3.245f,0,0,0},{135,3.211f,0,0,0},{143,3.178f,0,0,0},
	{154,3.162f,0,0,0},{168,3.155f,0,0,0},{180,3.154f,0,0,0}
};
#define OPENING_COUNT ((unsigned)(sizeof(leg_opening)/sizeof(leg_opening[0])))
static float silk_leg_azimuth(float u,int side)
{
	float a=(u-.5f)*2.0f*PI_F;
	return atan2f(cosf(a),(float)side*sinf(a));
}
static float silk_cut_height(float theta)
{
	float degrees=atan2f(sinf(theta),cosf(theta))*180.0f/PI_F;
	return curve_sample(leg_opening,OPENING_COUNT,degrees,1u);
}
static float silk_course_offset(float theta)
{
	float angle=fabsf(theta),end=theta<0.0f?-SILK_SADDLE_ANGLE:SILK_SADDLE_ANGLE;
	float cut=silk_cut_height(angle<SILK_SADDLE_ANGLE?end:theta);
	return smooth_s(SILK_SADDLE_ANGLE-.30f,SILK_SADDLE_ANGLE,angle)*(cut-SILK_SADDLE_COURSE);
}
static float silk_course_height(float h,float offset)
{
	return h+offset*(1.0f-smooth_s(0.0f,.19f,fabsf(h-SILK_SADDLE_COURSE)));
}
static float silk_rise_height(float h)
{
	return h+(SILK_TIGHTS_TOP-TORSO_HEIGHT)*smooth_s(3.49f,TORSO_HEIGHT,h);
}
static float silk_brief_waist(float theta)
{
	float t=clampf_s(theta,-SILK_SADDLE_ANGLE,SILK_SADDLE_ANGLE)*2.0f/3.0f;
	float f=sinf(t),front=fmaxf(f,0.0f),back=fmaxf(-f,0.0f);
	return 3.914f-.302f*front*front-.092f*back*back*back
		+.015f*(4.0f*back*back*(1.0f-back*back));
}
static float silk_inguinal_recess(float x,float y)
{
	float ax=fabsf(x),height=3.14f+1.34f*ax-.52f*ax*ax;
	float reach=smooth_s(.042f,.17f,ax)*(1.0f-smooth_s(.53f,.76f,ax));
	float width=.080f+.044f*ax;
	return .048f*reach*gauss_s(y,height,width)*(1.0f-smooth_s(3.83f,3.916f,y));
}
static SilkVec3 silk_saddle_rail(float theta,int side,float y)
{
	if(y<=TORSO_HEIGHT){
		float u=.5f+atan2f((float)side*cosf(theta),sinf(theta))/(2.0f*PI_F);
		return silk_leg_point(u,y/TORSO_HEIGHT,side,0.0f);
	}
	{
		float phi=clampf_s(theta,-SILK_SADDLE_ANGLE,SILK_SADDLE_ANGLE)*2.0f/3.0f;
		return pelvic_surface(y,(float)side*cosf(phi),sinf(phi));
	}
}
static SilkVec3 silk_tights_form(float theta,int side,float y)
{
	return silk_saddle_rail(theta,side,y);
}
static void silk_saddle_normal(float theta,float y,float *ny,float *nz)
{
	const float d=.0015f;
	float front=sinf(theta)>0.0f?1.0f:-1.0f;
	float angle=fabsf(atan2f(sinf(theta),cosf(theta)));
	SilkVec3 along;
	if(angle>=SILK_SADDLE_ANGLE-.00001f&&fabsf(y-silk_cut_height(theta))<.0002f){
		SilkVec3 a=silk_saddle_rail(theta+d,1,silk_cut_height(theta+d));
		SilkVec3 b=silk_saddle_rail(theta-d,1,silk_cut_height(theta-d));
		along=sub3(a,b);
	}else{
		SilkVec3 a=silk_saddle_rail(theta,y-d*front,1);
		SilkVec3 b=silk_saddle_rail(theta,y+d*front,1);
		along=sub3(a,b);
	}
	{
		float len=hypotf(along.y,along.z);
		if(len<1.0e-8f){*ny=0.0f;*nz=1.0f;}
		else {*ny=along.z/len;*nz=-along.y/len;}
	}
}
static SilkVec3 silk_tights_support(float theta,int side,float y)
{
	const float d=.002f;
	SilkVec3 p=silk_tights_form(theta,side,y);
	SilkVec3 across=sub3(silk_tights_form(theta+d,side,y),silk_tights_form(theta-d,side,y));
	SilkVec3 up=sub3(silk_tights_form(theta,side,y+d),silk_tights_form(theta,side,y-d));
	SilkVec3 n=cross3(across,up);
	float medial=-cosf(theta),ax=fabsf(p.x),cut=silk_cut_height(theta),ny,nz;
	float seam=smooth_s(.48f,SQRT_HALF,medial)*smooth_s(cut-.10f,cut,y);
	if(seam>0.0f&&y<3.444f){
		silk_saddle_normal(theta,y,&ny,&nz);
		n=v3(n.x*(1.0f-.87f*seam),n.y*(1.0f-.87f*seam)+ny*.87f*seam,
			n.z*(1.0f-.87f*seam)+nz*.87f*seam);
	}
	n.x*=smooth_s(.0001f,.073f,ax);normalize3(&n);
	{
		float anterior=smooth_s(.06f,.29f,p.z)*(1.0f-smooth_s(.46f,.68f,ax))*smooth_s(2.97f,3.17f,p.y);
		float over=smooth_s(-.16f,.012f,y-cut)*(1.0f-smooth_s(-.020f,.075f,y-silk_brief_waist(theta)));
		n=v3(n.x*(1.0f-.82f*anterior),n.y*(1.0f-.82f*anterior),n.z*(1.0f-.82f*anterior)+.82f*anterior);normalize3(&n);
		p.x+=n.x*(.004f+.019f*over);p.y+=n.y*(.004f+.019f*over);p.z+=n.z*(.004f+.019f*over);
		p.z+=anterior*silk_inguinal_recess(p.x,p.y)
			-over*.039f*gauss_s(p.x,0.0f,.13f)*gauss_s(p.y,3.48f,.30f)*smooth_s(.17f,.43f,-p.z);
	}
	return p;
}
static SilkVec3 silk_tights_point(float u,float v,int side)
{
	float theta=silk_leg_azimuth(u,side);
	float h=v*TORSO_HEIGHT;
	float y=silk_rise_height(silk_course_height(h,silk_course_offset(theta)));
	if(y<2.94f)return silk_leg_point(u,y/TORSO_HEIGHT,side,.004f);
	return silk_tights_support(theta,side,y);
}
typedef struct SilkSaddleSection {
	SilkVec3 a,b;
	float ny,nz,bow,relief,width;
} SilkSaddleSection;
static SilkSaddleSection silk_saddle_section(float theta,float y)
{
	SilkSaddleSection s;
	float ny,nz,d=.001f,u=.5f+atan2f(cosf(theta),sinf(theta))/(2.0f*PI_F);
	SilkVec3 across,up,n;
	silk_saddle_normal(theta,y,&ny,&nz);
	s.a=silk_saddle_rail(theta,-1,y);s.b=silk_saddle_rail(theta,1,y);
	s.width=s.b.x-s.a.x;
	across=sub3(silk_leg_point(u+d,y/TORSO_HEIGHT,1,0.0f),silk_leg_point(u-d,y/TORSO_HEIGHT,1,0.0f));
	up=sub3(silk_leg_point(u,(y+d)/TORSO_HEIGHT,1,0.0f),silk_leg_point(u,(y-d)/TORSO_HEIGHT,1,0.0f));
	n=cross3(across,up);normalize3(&n);
	{
		float slope=n.x/fmaxf(.20f,n.y*ny+n.z*nz);
		float limit=.62f+(.24f-.62f)*smooth_s(-.58f,.48f,nz)+.56f*gauss_s(nz,0.0f,.43f);
		s.bow=.25f*s.width*limit*tanhf(slope/limit);
	}
	s.ny=ny;s.nz=nz;
	s.relief=.008f*smooth_s(.022f,.087f,s.width)*smooth_s(-.17f,-.030f,s.a.z)*(1.0f-smooth_s(3.29f,3.51f,s.a.y));
	return s;
}
static void silk_set_particle(SilkParticle *p,SilkVec3 v)
{
	p->position[0]=p->rest[0]=v.x;p->position[1]=p->rest[1]=v.y;p->position[2]=p->rest[2]=v.z;
	p->position[3]=p->rest[3]=1.0f;
	p->velocity[0]=p->velocity[1]=p->velocity[2]=p->velocity[3]=0.0f;
}
static SilkVec3 silk_body_point(void *opaque,float u,float v)
{
	SilkPointContext *ctx=(SilkPointContext *)opaque;
	if(ctx->kind==0)return silk_leg_point(u,v,ctx->side,0);
	{float a=u*2*PI_F,y=3.92f+.475f*v;return pelvic_surface(y,sinf(a),cosf(a));}
}
static SilkVec3 silk_skirt_point(void *opaque,float u,float v)
{
	float a=u*2*PI_F,pleat=cosf(16*a+.18f*sinf(3*a)),flare=1-v,rx=.286f+.126f*flare+.010f*pleat*flare,rz=.188f+.095f*flare+.008f*pleat*flare;
	(void)opaque;return v3(sinf(a)*rx,2.98f+.61f*v+.012f*pleat*flare,cosf(a)*rz);
}
static int silk_mesh_append(SilkMesh *mesh,uint32_t uc,uint32_t vc,SilkPointFn point,void *context)
{
	uint32_t rows=vc+1,cols=uc+1,count=rows*cols,ic=uc*vc*6,base=mesh->vertex_count;
	SilkVertex *vertices=(SilkVertex *)realloc(mesh->vertices,(size_t)(base+count)*sizeof(SilkVertex));
	uint32_t *indices=(uint32_t *)realloc(mesh->indices,(size_t)(mesh->index_count+ic)*sizeof(uint32_t));
	uint32_t i,j,k=0;
	if(!vertices||!indices){if(vertices)mesh->vertices=vertices;if(indices)mesh->indices=indices;return 0;}
	mesh->vertices=vertices;mesh->indices=indices;
	for(j=0;j<=vc;j++)for(i=0;i<=uc;i++){float u=(float)i/uc,v=(float)j/vc;SilkVec3 p=point(context,u,v);SilkVertex *o=&mesh->vertices[base+j*cols+i];o->position[0]=p.x;o->position[1]=p.y;o->position[2]=p.z;o->normal[0]=o->normal[1]=o->normal[2]=0;o->uv[0]=u;o->uv[1]=v;}
	for(j=0;j<vc;j++)for(i=0;i<uc;i++){uint32_t a=base+j*cols+i,b=a+cols,*q=&mesh->indices[mesh->index_count+k];q[0]=a;q[1]=a+1;q[2]=b+1;q[3]=a;q[4]=b+1;q[5]=b;k+=6;}
	mesh->vertex_count+=count;mesh->index_count+=ic;return 1;
}
static void silk_mesh_compute_normals(SilkMesh *mesh)
{
	uint32_t i;
	for(i=0;i<mesh->index_count;i+=3){uint32_t ia=mesh->indices[i],ib=mesh->indices[i+1],ic=mesh->indices[i+2];SilkVertex *a=&mesh->vertices[ia],*b=&mesh->vertices[ib],*c=&mesh->vertices[ic];SilkVec3 pa=v3(a->position[0],a->position[1],a->position[2]),pb=v3(b->position[0],b->position[1],b->position[2]),pc=v3(c->position[0],c->position[1],c->position[2]),n=cross3(sub3(pb,pa),sub3(pc,pa));a->normal[0]+=n.x;a->normal[1]+=n.y;a->normal[2]+=n.z;b->normal[0]+=n.x;b->normal[1]+=n.y;b->normal[2]+=n.z;c->normal[0]+=n.x;c->normal[1]+=n.y;c->normal[2]+=n.z;}
	for(i=0;i<mesh->vertex_count;i++){SilkVertex *v=&mesh->vertices[i];SilkVec3 n=v3(v->normal[0],v->normal[1],v->normal[2]);normalize3(&n);v->normal[0]=n.x;v->normal[1]=n.y;v->normal[2]=n.z;}
}
static void silk_build_body(void *arg)
{
	SilkSceneData *scene=(SilkSceneData *)arg;SilkPointContext left={0,-1},right={0,1},yoke={1,0};
	silk_mesh_append(&scene->body,128,140,silk_body_point,&left);
	silk_mesh_append(&scene->body,128,140,silk_body_point,&right);
	silk_mesh_append(&scene->body,168,22,silk_body_point,&yoke);
	silk_mesh_compute_normals(&scene->body);
}
static void silk_build_skirt(void *arg)
{
	SilkSceneData *scene=(SilkSceneData *)arg;
	silk_mesh_append(&scene->skirt,128,16,silk_skirt_point,NULL);silk_mesh_compute_normals(&scene->skirt);
}
static void silk_build_stockings(void *arg)
{
	SilkSceneData *scene=(SilkSceneData *)arg;
	const uint32_t cols=SILK_SOCK_U+1u,rows=SILK_SOCK_V+1u;
	const uint32_t grid=cols*rows,leg_count=2u*grid;
	const uint32_t saddle_cols=SILK_SADDLE_U+1u,saddle_rows=SILK_SADDLE_V+1u;
	const uint32_t saddle_count=saddle_cols*saddle_rows,total=leg_count+saddle_count;
	const uint32_t index_capacity=2u*SILK_SOCK_U*SILK_SOCK_V*6u+SILK_SADDLE_U*SILK_SADDLE_V*6u;
	const uint32_t saddle_start=(uint32_t)floorf(3.18f/TORSO_HEIGHT*(float)SILK_SOCK_V+.5f);
	const uint32_t saddle_end=(uint32_t)ceilf(3.42f/TORSO_HEIGHT*(float)SILK_SOCK_V);
	SilkSaddleSection sections[SILK_SADDLE_V+1u];
	float section_theta[SILK_SADDLE_V+1u],section_y[SILK_SADDLE_V+1u];
	uint32_t leg,j,i,cursor=0u,row=0u;
	scene->particles=(SilkParticle *)calloc(total,sizeof(SilkParticle));
	scene->stock_uv=(float *)malloc((size_t)total*2u*sizeof(float));
	scene->stock_indices=(uint32_t *)malloc((size_t)index_capacity*sizeof(uint32_t));
	if(!scene->particles||!scene->stock_uv||!scene->stock_indices)return;
	scene->stock_vertex_count=total;
	for(leg=0;leg<2u;leg++){
		int side=leg==0u?-1:1;uint32_t base=leg*grid;
		for(j=0;j<rows;j++)for(i=0;i<cols;i++){
			uint32_t id=base+j*cols+i;
			float u=(float)i/(float)SILK_SOCK_U,v=(float)j/(float)SILK_SOCK_V;
			SilkVec3 p=silk_tights_point(u,v,side);
			silk_set_particle(&scene->particles[id],p);
			scene->stock_uv[2u*id]=u;scene->stock_uv[2u*id+1u]=v;
		}
		for(j=0;j<SILK_SOCK_V;j++)for(i=0;i<SILK_SOCK_U;i++){
			float u=((float)i+.5f)/(float)SILK_SOCK_U;
			float theta=silk_leg_azimuth(u,side);
			uint32_t a=base+j*cols+i,b=a+cols;
			if(j>=saddle_start&&fabsf(theta)>SILK_SADDLE_ANGLE)continue;
			scene->stock_indices[cursor++]=a;scene->stock_indices[cursor++]=a+1u;
			scene->stock_indices[cursor++]=b+1u;scene->stock_indices[cursor++]=a;
			scene->stock_indices[cursor++]=b+1u;scene->stock_indices[cursor++]=b;
		}
	}
	/* Build the same U-shaped saddle course path as silk.html:
	 * down one medial rail, across the curved leg opening, then up the other. */
	for(j=saddle_end;j>saddle_start;j--){
		float theta=SILK_SADDLE_ANGLE;
		section_theta[row]=theta;
		section_y[row]=silk_course_height((float)j*TORSO_HEIGHT/(float)SILK_SOCK_V,silk_course_offset(theta));
		sections[row]=silk_saddle_section(section_theta[row],section_y[row]);row++;
	}
	for(j=0;j<=2u*SILK_SADDLE_U;j++){
		float f=(float)j/(float)(2u*SILK_SADDLE_U);
		float theta=SILK_SADDLE_ANGLE+(2.0f*PI_F-2.0f*SILK_SADDLE_ANGLE)*f;
		section_theta[row]=theta;section_y[row]=silk_cut_height(theta);
		sections[row]=silk_saddle_section(theta,section_y[row]);row++;
	}
	for(j=saddle_start+1u;j<=saddle_end;j++){
		float theta=-SILK_SADDLE_ANGLE;
		section_theta[row]=theta;
		section_y[row]=silk_course_height((float)j*TORSO_HEIGHT/(float)SILK_SOCK_V,silk_course_offset(theta));
		sections[row]=silk_saddle_section(theta,section_y[row]);row++;
	}
	if(row!=saddle_rows)return;
	{
		uint32_t base=leg_count;
		for(j=0;j<saddle_rows;j++)for(i=0;i<saddle_cols;i++){
			uint32_t id=base+j*saddle_cols+i;
			float f=(float)i/(float)SILK_SADDLE_U,arch=4.0f*f*(1.0f-f);
			float x=(f-.5f)*sections[j].width;
			float lift=arch*(sections[j].bow-sections[j].relief*arch*gauss_s(x,0.0f,.029f));
			SilkVec3 p=v3(sections[j].a.x+(sections[j].b.x-sections[j].a.x)*f,
				sections[j].a.y+(sections[j].b.y-sections[j].a.y)*f+sections[j].ny*lift,
				sections[j].a.z+(sections[j].b.z-sections[j].a.z)*f+sections[j].nz*lift);
			silk_set_particle(&scene->particles[id],p);
			scene->stock_uv[2u*id]=f;scene->stock_uv[2u*id+1u]=(float)j/(float)SILK_SADDLE_V;
		}
		for(j=0;j<SILK_SADDLE_V;j++)for(i=0;i<SILK_SADDLE_U;i++){
			uint32_t a=base+j*saddle_cols+i,b=a+saddle_cols;
			scene->stock_indices[cursor++]=a;scene->stock_indices[cursor++]=a+1u;
			scene->stock_indices[cursor++]=b+1u;scene->stock_indices[cursor++]=a;
			scene->stock_indices[cursor++]=b+1u;scene->stock_indices[cursor++]=b;
		}
		/* The original pelvic saddle chart reverses the regular grid winding. */
		for(j=0;j<SILK_SADDLE_V;j++)for(i=0;i<SILK_SADDLE_U;i++){
			uint32_t a=leg_count+j*saddle_cols+i,b=a+saddle_cols;
			scene->stock_indices[cursor-6u]=a;
			scene->stock_indices[cursor-5u]=b+1u;
			scene->stock_indices[cursor-4u]=a+1u;
			scene->stock_indices[cursor-3u]=a;
			scene->stock_indices[cursor-2u]=b;
			scene->stock_indices[cursor-1u]=b+1u;
		}
	}
	scene->stock_index_count=cursor;
}
void silk_scene_build(SilkSceneData *scene)
{
	if(!scene)
		return;
	ZeroMemory(scene,sizeof(*scene));
	if(!silk_jobs_init(0)){silk_build_body(scene);silk_build_skirt(scene);silk_build_stockings(scene);return;}
	{int a=silk_jobs_submit(silk_build_body,scene),b=silk_jobs_submit(silk_build_skirt,scene),c=silk_jobs_submit(silk_build_stockings,scene);silk_jobs_wait();if(!a)silk_build_body(scene);if(!b)silk_build_skirt(scene);if(!c)silk_build_stockings(scene);}
	silk_jobs_shutdown();
}
void silk_scene_destroy(SilkSceneData *scene)
{
	if(!scene)
		return;
	free(scene->body.vertices);
	free(scene->body.indices);
	free(scene->skirt.vertices);
	free(scene->skirt.indices);
	free(scene->particles);
	free(scene->stock_uv);
	free(scene->stock_indices);
	ZeroMemory(scene,sizeof(*scene));
}
