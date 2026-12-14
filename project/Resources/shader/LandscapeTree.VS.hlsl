#include "LandscapeWorld.hlsli"
StructuredBuffer<float4> roots : register(t0);
struct Leaf {float4 clip:SV_POSITION;float2 uv:TEXCOORD0;float light:TEXCOORD1;};
Leaf main(float4 pos:POSITION,float3 normal:NORMAL,float2 uv:TEXCOORD0,uint id:SV_InstanceID){
    float4 root=roots[id];bool tree=root.w>0;
    float angle=tree?frac(dot(root.xz,float2(.417,.189)))*6.283:-root.w-8;
    float s,c;sincos(angle,s,c);
    float2x2 rot=float2x2(c,-s,s,c);
    pos.xz=mul(rot,pos.xz);normal.xz=mul(rot,normal.xz);
    float lever=tree?smoothstep(.65,4.3,pos.y):0;
    float breeze=sin(brush.w*1.8-dot(root.xz,float2(.31,.18)));
    pos.xz+=float2(.072,.035)*lever*breeze;
    Leaf o;o.clip=mul(float4(root.xyz+pos.xyz*(tree?root.w:1),1),vp);o.uv=uv;
    o.light=(.76+.30*saturate(dot(normal,solar.xyz)))*solar.w;
    return o;
}
