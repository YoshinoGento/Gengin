#include "TitleGrass.hlsli"
struct GrassInput {
    float4 position : POSITION0;
    float3 normal : NORMAL0;
    float2 texcoord : TEXCOORD0;
    float4 positionScale : TEXCOORD1;
    float4 tint : COLOR0;
#ifdef FARM_MEADOW
    float4 yaw : TEXCOORD2;
#else
    float2 yaw : TEXCOORD2;
#endif
};
float LandscapeHeight(float2 location) {
    float distance = max(max(abs(location.x)-18,location.y-32),0);
    float t = saturate(distance/18);
    return -.235+t*t*(3-2*t)*(.45+.16*sin(location.x*.12)+.12*cos(location.y*.11));
}
float3 TerrainHeightGradient(float2 location) {
    // Match generate_title_landscape.py's five-unit triangulated ground exactly.
    float2 origin = float2(-50,-74)+floor((location-float2(-50,-74))/5)*5;
    float2 fraction = (location-origin)/5;
    float a = LandscapeHeight(origin), b = LandscapeHeight(origin+float2(0,5));
    float c = LandscapeHeight(origin+float2(5,5)), d = LandscapeHeight(origin+float2(5,0));
    float2 gradient = fraction.y >= fraction.x ? float2(c-b,b-a)/5 : float2(d-a,c-d)/5;
    return float3(a+dot(gradient,location-origin),gradient);
}
GrassOutput main(GrassInput input) {
    GrassOutput output;
    float c = input.yaw.x, s = input.yaw.y;
    float3 local = input.position.xyz*input.positionScale.w;
    float3 world = float3(local.x*c+local.z*s,local.y,-local.x*s+local.z*c)+input.positionScale.xyz;
    float3 normal = float3(input.normal.x*c+input.normal.z*s,input.normal.y,-input.normal.x*s+input.normal.z*c);
#ifdef FARM_MEADOW
    // Only shorten an edge bordering an absent patch. Both the colour and shadow passes
    // deform the same vertices, before terrain projection and root-anchored wind.
    uint edges = (uint)input.yaw.z;
    float2 offset = world.xz-input.positionScale.xz;
    float2 ex = float2((edges&1u) ? -offset.x : -2, (edges&2u) ? offset.x : -2);
    float2 ez = float2((edges&4u) ? -offset.y : -2, (edges&8u) ? offset.y : -2);
    float mx=max(ex.x,ex.y), mz=max(ez.x,ez.y);
    float2 axis=mx>mz ? float2(ex.x>ex.y ? -1:1,0) : float2(0,ez.x>ez.y ? -1:1);
    float t=saturate((max(mx,mz)-.30)/1.08);
    const float interiorGrowth = 1.15;
    const float vergeScale = .58;
    float edge=t*t*(3-2*t), interior=1-edge;
    float scale=lerp(1,vergeScale,edge)+interiorGrowth*interior*interior;
    float2 gradientY=-(1-vergeScale+2*interiorGrowth*interior)*6*t*(1-t)/1.08*axis;
    normal.y/=scale;
    normal.xz-=local.y*normal.y*gradientY;
    local.y*=scale;
    world.y=input.positionScale.y+local.y;
#endif
    float3 terrain = TerrainHeightGradient(world.xz);
    world.y += terrain.x-input.positionScale.y;
    normal.xz -= terrain.yz*normal.y;
    // Camera-right is the fixed world axis of cloud motion; signed phase reverses with the wind.
    float phase = wind.z-dot(world.xz,wave.xy)*wave.z+input.texcoord.y*wave.w;
    float crest = .5+.5*sin(phase);
    float gust = .08+.92*crest*crest;
    float height = max(local.y,0);
    // Quadratic height weight leaves roots and their tangent fixed on the terrain.
    float lever = height*height;
    float leverSlope = 2*height;
#ifdef FARM_MEADOW
    // The baked farm layout reserves wind clearance for a 0.46 m reference blade.
    // Tall blades may bend further than short ones, but cannot leave that swept footprint.
    const float clearanceBladeHeight = .46;
    float bound = clearanceBladeHeight*input.positionScale.w;
    float ratio = lever/(bound*bound);
    float limit = rsqrt(1+ratio*ratio);
    lever *= limit;
    leverSlope *= limit*limit*limit;
#endif
    float weight = lever*wind.w*gust;
    world.xz += wind.xy*weight;
    float gustDerivative = .92*crest*cos(phase);
    float2 horizontalGradient = -wave.xy*wave.z*gustDerivative*lever*wind.w;
    float verticalDerivative = leverSlope*wind.w*gust;
    horizontalGradient -= terrain.yz*verticalDerivative;
    float3 gradient = float3(horizontalGradient.x,verticalDerivative,horizontalGradient.y);
    float3 displacement = float3(wind.x,0,wind.y);
    // Inverse-transpose of I + displacement * gradient^T; spatial wave gradients matter too.
    normal -= gradient*dot(displacement,normal)/(1+dot(displacement,gradient));
#ifdef FARM_MEADOW
    const float brushRadius=.82;
    float pressure=0;
    float2 away=0;
    [unroll] for(uint i=0;i<7;++i) {
        float2 d=world.xz-wind.xy*weight-footTrail[i].xy;
        float mask=saturate(1-dot(d,d)/(brushRadius*brushRadius));
        float strength=mask*mask*footTrail[i].w;
        away=strength>pressure ? d : away;
        pressure=max(pressure,strength);
    }
    float2 bend=away*(1.55*pressure);
    float flex=saturate(height/.50);
    world.xz+=bend*(flex*flex)-wind.xy*(weight*pressure*.75);
    world.y-=height*.68*pressure;
    normal.y/=1-.68*pressure;
    normal.y-=dot(normal.xz,bend)*(height<.50 ? 4*flex : 0);
#endif
    output.position = mul(float4(world,1),viewProjection);
    output.worldPosition = world;
    output.normal = normalize(normal);
    output.tint = input.tint;
    output.shade = input.texcoord.x;
    output.wave = crest;
    return output;
}
