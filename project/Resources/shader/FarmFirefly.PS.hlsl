float4 main(float4 position : SV_POSITION, float2 local : TEXCOORD0,
            nointerpolation float2 light : TEXCOORD1) : SV_TARGET0 {
    float r2 = dot(local,local);
    float core = exp2(-64*r2);
    float halo = exp2(-5.8*r2)*saturate(1-r2);
    float3 tint = lerp(float3(.61,.94,.16),float3(1,.80,.19),light.y);
    return float4(light.x*(float3(1,.98,.66)*core + tint*halo*.43),0);
}
