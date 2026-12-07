// Both bodies share one static mesh, the existing MRT layout and pond lighting constants.
#define main ShadePond
#include "FarmScenicPond.PS.hlsl"
#undef main

PondOut main(VertexShaderOutput input) {
    if(input.texcoord.x < 2) return ShadePond(input);
    float across=input.texcoord.x-4, s=input.texcoord.y; // metres, increasing toward the mouth (zero)
    float shore=saturate(abs(across)), night=saturate(horizonNight.w), t=zenithPhase.w;
    // The extra 0.35 UV units span only the strip of exposed gravel outside the actual waterline.
    float exposed=smoothstep(1,1.35,abs(across));
    float2 p=input.worldPosition.xz;
    float2 dx=ddx(p), dy=ddy(p);
    float det=dx.x*dy.y-dx.y*dy.x;
    float2 along=float2(ddy(p.y)*ddx(s)-ddx(p.y)*ddy(s), dx.x*ddy(s)-dy.x*ddx(s));
    along*=det<0?-1:1;
    along*=rsqrt(max(dot(along,along),1e-14));
    float2 lateral=float2(-along.y,along.x);
    float bend=across*across*4.6+1.1*sin(4.9*across+s*.84)+.55*sin(across*8-s*.47);
    float angle=s*8.7-bend-t*9;
    float ripples=resolvedCos(angle), riffle=.5+.5*sin(s*1.52+.9);
    float2 slope=along*(ripples*(.02+.053*riffle)+.027*resolvedCos(s*14+2*across-t*15))
                +lateral*.045*resolvedCos(4.2*across+s*3.5-t*4);
    float3 contact=contactWave(p)*(1-smoothstep(.92,1,shore));
    slope=(slope+contact.xy)*(1-exposed);
    float3 n=normalize(float3(-slope.x,1,-slope.y));
    float3 view=normalize(eye.worldPosition-input.worldPosition), refl=reflect(-view,n);
    float fresnel=.026+.974*pow(1-saturate(dot(view,n)),5);
    float3 sky=lerp(horizonNight.rgb,zenithPhase.rgb,sqrt(saturate(refl.y)));
    float grit=patch(p*4.2), grains=patch(p*29);
    float close=1-smoothstep(.18,.85,max(fwidth(p.x),fwidth(p.y))*22);
    float3 gravel=lerp(float3(.16,.195,.136),float3(.36,.32,.20),grit)+(grains-.5)*.14*close;
    float localShallows=smoothstep(.32,.83,patch(p*1.7));
    float3 body=lerp(float3(.038,.195,.184),gravel,.19+.29*localShallows+.49*shore*shore);
    float2 stones=p*float2(9,11);
    stones.x+=.46*fmod(floor(stones.y),2);
    float2 id=floor(stones);
    float2 q=frac(stones)-(.29+.42*float2(grain(id+6),grain(id+12)));
    float pebble=1-smoothstep(.10,.34,length(q*float2(1.25,1)));
    float gravelDetail=pebble*(grain(id+9)-.36)*close;
    body+=gravelDetail*.14*(.27+.73*localShallows);
    body*=lerp(1,.26,night)*(1+.19*contact.z);
    float3 rgb=lerp(body,sky,fresnel);
    float crest=smoothstep(.64,.98,ripples)*(.18+.82*riffle);
    float broken=smoothstep(.35,.77,patch(float2(across*4.1,s*1.12)));
    float aa=1-smoothstep(.5,2.3,fwidth(angle));
    rgb+=crest*broken*aa*sky*.23*(1-.65*shore);
    rgb+=sun.color.rgb*sun.intensity*.65*pow(saturate(dot(refl,normalize(-sun.direction))),72);
    float3 wetGravel=gravel*float3(.69,.72,.65)+gravelDetail*.19;
    rgb=lerp(rgb,wetGravel*lerp(1,.28,night),exposed);
    PondOut o;
    o.color=float4(saturate(rgb),1);
    o.normal=float4(n*.5+.5,1);
    if(s>-.95) {
        input.texcoord=float2(.58+.42*shore+.10*exposed,.5);
        PondOut lake=ShadePond(input);
        float settle=smoothstep(-.95,0,s);
        o.color=lerp(o.color,lake.color,settle);
        o.normal=lerp(o.normal,lake.normal,settle);
    }
    return o;
}
