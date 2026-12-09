#include "Object3d.hlsli"

// Existing static-object bindings. UV.x is distance from the deep centre to the actual shore.
cbuffer Pond : register(b0) {
    float4 horizonNight : packoffset(c0);
    float4 zenithPhase : packoffset(c8);
    float4 footWaves[3] : packoffset(c9);
};
ConstantBuffer<DirectionalLight> sun : register(b1);
ConstantBuffer<Camera> eye : register(b2);
#include "ScenicWaterSurface.hlsli"
ScenicLight ObjectWaterLight() {
    ScenicLight light={horizonNight,zenithPhase,eye.worldPosition,normalize(-sun.direction),sun.color.rgb,sun.intensity};return light;
}
// A short crest/trough pair travels on the water mesh, never across the dry bank.
float3 contactWave(float2 p) {
    float3 sum=0;
    float pixel=max(length(ddx(p)),length(ddy(p)));
    [unroll] for(uint i=0;i<3;i++) {
        float4 hit=footWaves[i];
        if(hit.w<=0) continue;
        float2 d=(p-hit.xy)*float2(1,.90);
        float radius=length(d);
        float front=radius-(.045+hit.z*(.84+.42*hit.w));
        if(abs(front)>.35) continue;
        float width=.046+.048*hit.z;
        float a=front/width, b=a+1.60;
        float h=exp2(-a*a)-.56*exp2(-b*b);
        float slope=(-a*exp2(-a*a)+.56*b*exp2(-b*b));
        float strength=hit.w*saturate(hit.z*18)*(1-smoothstep(.10,1.35,hit.z))*
            (1-smoothstep(.035,.17,pixel));
        sum+=float3(d/max(radius,.025)*slope*.47,h)*strength;
    }
    return sum;
}
PondOut main(VertexShaderOutput input) {
    return ScenicPond(input.worldPosition,input.texcoord.x,ObjectWaterLight(),contactWave(input.worldPosition.xz));
}
