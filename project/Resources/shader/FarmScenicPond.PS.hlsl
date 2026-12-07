#include "Object3d.hlsli"

// Existing static-object bindings. UV.x is distance from the deep centre to the actual shore.
cbuffer Pond : register(b0) {
    float4 horizonNight : packoffset(c0);
    float4 zenithPhase : packoffset(c8);
    float4 footWaves[3] : packoffset(c9);
};
ConstantBuffer<DirectionalLight> sun : register(b1);
ConstantBuffer<Camera> eye : register(b2);
struct PondOut { float4 color : SV_Target0; float4 normal : SV_Target1; };

float grain(float2 cell) {
    float3 p=frac(cell.xyx*float3(.1031,.1030,.0973));
    p+=dot(p,p.yzx+33.33);
    return frac((p.x+p.y)*p.z);
}
float patch(float2 p) {
    float2 i=floor(p), f=frac(p);
    f=f*f*(3-2*f);
    return lerp(lerp(grain(i),grain(i+float2(1,0)),f.x),
                lerp(grain(i+float2(0,1)),grain(i+1),f.x),f.y);
}
// Fade wave normals whose period the pixel footprint can no longer resolve.
float resolvedCos(float phase) {
    return cos(phase)*(1-smoothstep(.75,3.14,fwidth(phase)));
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
    float2 p=input.worldPosition.xz;
    float t=zenithPhase.w, night=saturate(horizonNight.w);
    float depth=1-smoothstep(.18,1,saturate(input.texcoord.x));
    float2 slope=float2(.085,.024)*resolvedCos(dot(p,float2(4.7,1.3))+t*3)
                +float2(-.021,.064)*resolvedCos(dot(p,float2(-2.4,7.3))-t*4)
                +float2(.023,-.011)*resolvedCos(dot(p,float2(13.4,-6.1))+t*7);
    float3 contact=contactWave(p)*(1-smoothstep(.94,1,input.texcoord.x));
    slope+=contact.xy;
    float3 n=normalize(float3(-slope.x,1,-slope.y));
    float3 v=normalize(eye.worldPosition-input.worldPosition);
    float3 reflection=reflect(-v,n);
    float fresnel=.022+.978*pow(1-saturate(dot(v,n)),5);
    float3 sky=lerp(horizonNight.rgb,zenithPhase.rgb,sqrt(saturate(reflection.y)));
    float2 bed=p+slope*.19;
    float silt=.5+.5*sin(bed.x*3.4+sin(bed.y*2.5))*cos(bed.y*3.9);
    float mottled=patch(bed*3.1);
    float2 scalePos=bed*float2(19,26);
    float2 gravel=scalePos+.31*float2(sin(bed.y*5),cos(bed.x*4));
    gravel.x+=.5*fmod(floor(gravel.y),2);
    float2 gid=floor(gravel);
    float tone=grain(gid);
    float2 center=.29+.42*float2(grain(gid+18),grain(gid+42));
    float pebble=saturate(1-length(frac(gravel)-center)*lerp(3.5,6.3,tone));
    float detail=(patch(bed*28)-.5)*.085+pebble*(tone-.41)*.25;
    detail*=1-smoothstep(.4,1.1,max(fwidth(scalePos.x),fwidth(scalePos.y)));
    float3 shallows=lerp(float3(.126,.233,.164),float3(.32,.37,.236),mottled)+detail;
    // UV depth is an artistic proxy, not a depth-buffer read or underwater mesh.
    float opticalPath=(.035+depth*1.30)/max(.46,saturate(v.y));
    float3 transmission=exp2(-float3(3.9,2.05,1.40)*opticalPath);
    float3 water=lerp(float3(.029,.139,.155),shallows,transmission);
    float strands=abs(sin(bed.x*8+sin(bed.y*5-t*2))+.68*sin(bed.y*9+t*2+cos(bed.x*5)));
    float caustic=1-smoothstep(.04,.12+fwidth(strands),strands);
    water+=float3(.065,.105,.066)*caustic*(1-depth)*(.25+.75*silt)*(1-night);
    water*=lerp(1,.27,night)*(1+.18*contact.z);
    float3 rgb=lerp(water,sky,fresnel);
    float3 towardLight=normalize(-sun.direction);
    float spec=pow(saturate(dot(reflection,towardLight)),90);
    rgb+=sun.color.rgb*spec*sun.intensity*.68;
    // Art direction: a few blue-green points under the deep water at night, not a second light source.
    float2 cell=p*4.5, id=floor(cell);
    float seed=grain(id);
    float2 d=frac(cell)-(.24+.52*float2(grain(id+7),grain(id+21)));
    float spark=exp2(-95*dot(d,d))*smoothstep(.77,.96,seed)*(.6+.4*sin(t*2+seed*30));
    rgb+=float3(.052,.43,.38)*spark*night*depth*(1-fresnel);
    float dry=smoothstep(.978,1.098,input.texcoord.x);
    float3 margin=lerp(float3(.11,.115,.074),float3(.27,.255,.159),mottled)+detail*.75;
    rgb=lerp(rgb,margin*lerp(1,.32,night),dry);
    PondOut o;
    o.color=float4(saturate(rgb),1);
    o.normal=float4(n*.5+.5,1);
    return o;
}
