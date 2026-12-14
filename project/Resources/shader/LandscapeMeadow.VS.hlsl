#include "LandscapeWorld.hlsli"
StructuredBuffer<float4> roots:register(t0);
StructuredBuffer<Cell> ground:register(t2);
struct Grass {float4 clip:SV_POSITION;float3 color:COLOR0;float clearance:SV_ClipDistance0;};
Grass main(float4 pos:POSITION,float3 normal:NORMAL,float2 uv:TEXCOORD0,uint id:SV_InstanceID){
    float4 root=roots[id];uint tile=(uint)root.w;
    Cell c=ground[tile];float2 q=pos.xz*.55;
    uint quarter=(tile*747796405u+2891336453u)>>30;
    if(quarter&1)q=float2(-q.y,q.x);
    if(quarter&2)q=-q;
    float2 local=q/(area.z*.5);float2 a=abs(local);
    bool ew=a.x>a.y;
    float2 ends=ew?(local.x>0?c.corners.yz:c.corners.xw):(local.y>0?c.corners.wz:c.corners.xy);
    float d=ew?a.x:a.y,b=ew?local.y:local.x;
    float soil=(1-d)*c.land+.5*dot(float2(d-b,d+b),ends);
    float2 p=root.xz+q;
    float stand=.5+.25*sin(p.x*.77+p.y*.36)+.25*cos(p.y*1.1-p.x*.31);
    float2 margin=1-a;
    if(c.mask & (local.x>0?256:1024))margin.x=2;
    if(c.mask & (local.y>0?512:2048))margin.y=2;
    float verge=saturate((min(margin.x,margin.y)-.06)*3);
    float reach=1-smoothstep(16,24,length(eye.xz-p));
    float h=pos.y*(.72+stand*.97)*verge*reach*((c.mask & 4096)?1.38:1);
    float crest=.5+.5*sin(brush.w*2.4-dot(p,float2(.92,.48))+uv.y*.7);
    float gust=.08+.92*crest*crest;
    float2 bent=p+float2(.93,.36)*h*h*1.45*gust;
    Grass o;o.clip=mul(float4(bent.x,soil+h-.005,bent.y,1),vp);
    float shade=saturate(uv.x);
    float3 pigment=lerp(float3(.18,.30,.085),float3(.64,.81,.32),shade);
    float illumination=(.90+.10*abs(dot(normal,solar.xyz)))*solar.w;
    o.color=pigment*float3(.55,.65,.40)*illumination*(.80+.20*crest+.21*saturate((shade-.32)*2)*crest*crest);
    o.clearance=min(min(1-max(a.x,a.y),verge-.025),stand+.10-.44*uv.y);
    return o;
}
