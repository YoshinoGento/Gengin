struct ScenicLight { float4 horizonNight, zenithPhase; float3 eyePosition, towardLight, sunColor; float sunIntensity; };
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
PondOut ScenicPond(float3 position,float shore,ScenicLight light,float3 impact) {
    float2 p=position.xz;
    float t=light.zenithPhase.w, night=saturate(light.horizonNight.w);
    float depth=1-smoothstep(.18,1,saturate(shore));
    float2 slope=float2(.085,.024)*resolvedCos(dot(p,float2(4.7,1.3))+t*3)
                +float2(-.021,.064)*resolvedCos(dot(p,float2(-2.4,7.3))-t*4)
                +float2(.023,-.011)*resolvedCos(dot(p,float2(13.4,-6.1))+t*7);
    float3 contact=impact*(1-smoothstep(.94,1,shore));
    slope+=contact.xy;
    float3 n=normalize(float3(-slope.x,1,-slope.y));
    float3 v=normalize(light.eyePosition-position);
    float3 reflection=reflect(-v,n);
    float fresnel=.022+.978*pow(1-saturate(dot(v,n)),5);
    float3 sky=lerp(light.horizonNight.rgb,light.zenithPhase.rgb,sqrt(saturate(reflection.y)));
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
    float3 towardLight=light.towardLight;
    float spec=pow(saturate(dot(reflection,towardLight)),90);
    rgb+=light.sunColor*spec*light.sunIntensity*.68;
    // Art direction: a few blue-green points under the deep water at night, not a second light source.
    float2 cell=p*4.5, id=floor(cell);
    float seed=grain(id);
    float2 d=frac(cell)-(.24+.52*float2(grain(id+7),grain(id+21)));
    float spark=exp2(-95*dot(d,d))*smoothstep(.77,.96,seed)*(.6+.4*sin(t*2+seed*30));
    rgb+=float3(.052,.43,.38)*spark*night*depth*(1-fresnel);
    float dry=smoothstep(.978,1.098,shore);
    float3 margin=lerp(float3(.11,.115,.074),float3(.27,.255,.159),mottled)+detail*.75;
    rgb=lerp(rgb,margin*lerp(1,.32,night),dry);
    PondOut o;
    o.color=float4(saturate(rgb),1);
    o.normal=float4(n*.5+.5,1);
    return o;
}
PondOut ScenicCurrent(float3 position,float across,float s,float2 along,ScenicLight light,float3 impact) {
    float shore=saturate(abs(across)), night=saturate(light.horizonNight.w), t=light.zenithPhase.w;
    // The extra 0.35 UV units span only the strip of exposed gravel outside the actual waterline.
    float exposed=smoothstep(1,1.35,abs(across));
    float2 p=position.xz;
    float2 lateral=float2(-along.y,along.x);
    float bend=across*across*4.6+1.1*sin(4.9*across+s*.84)+.55*sin(across*8-s*.47);
    float angle=s*8.7-bend-t*9;
    float ripples=resolvedCos(angle), riffle=.5+.5*sin(s*1.52+.9);
    float2 slope=along*(ripples*(.02+.053*riffle)+.027*resolvedCos(s*14+2*across-t*15))
                +lateral*.045*resolvedCos(4.2*across+s*3.5-t*4);
    float3 contact=impact*(1-smoothstep(.92,1,shore));
    slope=(slope+contact.xy)*(1-exposed);
    float3 n=normalize(float3(-slope.x,1,-slope.y));
    float3 view=normalize(light.eyePosition-position), refl=reflect(-view,n);
    float fresnel=.026+.974*pow(1-saturate(dot(view,n)),5);
    float3 sky=lerp(light.horizonNight.rgb,light.zenithPhase.rgb,sqrt(saturate(refl.y)));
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
    rgb+=light.sunColor*light.sunIntensity*.65*pow(saturate(dot(refl,light.towardLight)),72);
    float3 wetGravel=gravel*float3(.69,.72,.65)+gravelDetail*.19;
    rgb=lerp(rgb,wetGravel*lerp(1,.28,night),exposed);
    PondOut o;
    o.color=float4(saturate(rgb),1);
    o.normal=float4(n*.5+.5,1);
    return o;
}
