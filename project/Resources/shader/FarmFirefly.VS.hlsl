cbuffer Frame : register(b0) {
    row_major float4x4 viewProjection;
    float4 rightPhase, upIntensity, bank;
};

struct Mote {
    float4 position : SV_POSITION;
    float2 local : TEXCOORD0;
    nointerpolation float2 light : TEXCOORD1;
};

Mote main(uint vertex : SV_VertexID, uint insect : SV_InstanceID) {
    static const float2 quad[6] = {float2(-1,-1),float2(-1,1),float2(1,1),
                                   float2(-1,-1),float2(1,1),float2(1,-1)};
    // Loose groups over the rushes, not a ring of lights tracing the entire waterline.
    static const float beds[5] = {.69,1.86,3.05,4.29,5.70};
    float id = float(insect) + .5;
    float3 seed = frac(id * float3(.618034,.414214,.754878));
    float angle = beds[insect % 5] + (seed.x-.5)*.83;
    float phase = rightPhase.w;
    float3 p = bank.xyz + float3(3.43*cos(angle),.33+seed.y*.67,2.38*sin(angle));
    p.x += .34*sin(phase*(7+insect%4)+id*3.1) + .08*cos(phase*17+id);
    p.z += .30*cos(phase*(8+insect%5)+id*1.7);
    p.y += .12*sin(phase*(12+insect%7)+id*2.3);
    float pulse = .5+.5*sin(phase*(26+insect%13)+id*3.71);
    float4 center = mul(float4(p,1),viewProjection);
    float radius = (.065+.035*seed.z) * (1+.035*min(max(center.w,0),18));
    Mote o;
    o.local = quad[vertex];
    p += radius*(rightPhase.xyz*o.local.x + upIntensity.xyz*o.local.y);
    o.position = mul(float4(p,1),viewProjection);
    o.light = float2(smoothstep(.24,.93,pulse)*upIntensity.w*smoothstep(.22,.85,center.w),seed.z);
    return o;
}
