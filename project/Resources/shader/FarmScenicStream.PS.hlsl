// Both bodies share one static mesh, the existing MRT layout and pond lighting constants.
#define main ShadePond
#include "FarmScenicPond.PS.hlsl"
#undef main

PondOut main(VertexShaderOutput input) {
    if(input.texcoord.x < 2) return ShadePond(input);
    float across=input.texcoord.x-4, s=input.texcoord.y; // metres, increasing toward the mouth (zero)
    float shore=saturate(abs(across));
    float2 p=input.worldPosition.xz;
    float2 dx=ddx(p), dy=ddy(p);
    float det=dx.x*dy.y-dx.y*dy.x;
    float2 along=float2(ddy(p.y)*ddx(s)-ddx(p.y)*ddy(s), dx.x*ddy(s)-dy.x*ddx(s));
    along*=det<0?-1:1;
    along*=rsqrt(max(dot(along,along),1e-14));
    PondOut o=ScenicCurrent(input.worldPosition,across,s,along,ObjectWaterLight(),contactWave(p));
    if(s>-.95) {
        input.texcoord=float2(.58+.42*shore+.10*smoothstep(1,1.35,abs(across)),.5);
        PondOut lake=ShadePond(input);
        float settle=smoothstep(-.95,0,s);
        o.color=lerp(o.color,lake.color,settle);
        o.normal=lerp(o.normal,lake.normal,settle);
    }
    return o;
}
