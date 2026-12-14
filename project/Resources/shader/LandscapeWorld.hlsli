cbuffer Frame : register(b0) { float4x4 vp; float4 area; float4 brush; float4 eye; float4 horizon,zenith,solar; };
struct Cell {float land,base;int cover,wet;float4 corners,receivers;int deck,mask;float2 flow;
    float2 waterLook;float depth,waterY;float4 waterCorners;};
struct Fragment {
    float4 clip : SV_POSITION;
    float3 world : TEXCOORD0;
    nointerpolation int material : TEXCOORD1;
    float2 local : TEXCOORD2;
    nointerpolation float dist : TEXCOORD4;
    nointerpolation int neighbours : TEXCOORD5;
};
