#include "LandscapeWorld.hlsli"
#include "ScenicWaterSurface.hlsli"
Texture2D<float4> meadow : register(t1);
SamplerState tiles : register(s0);
StructuredBuffer<Cell> ground : register(t2);
struct WaterField {float bank,stream,travel;float2 flow;};
WaterField waterAt(float2 p){
    int side=(int)area.w;
    float2 grid=(p-area.xy)/area.z-.5, f=frac(grid);
    int2 origin=(int2)floor(grid);
    WaterField result=(WaterField)0;float wetWeight=0;
    // All triangles evaluate the same cell-centred field at this world position.
    [unroll] for(int z=0;z<2;++z)[unroll] for(int x=0;x<2;++x){
        int2 at=clamp(origin+int2(x,z),0,side-1);
        Cell c=ground[at.y*side+at.x];
        float weight=(x?f.x:1-f.x)*(z?f.y:1-f.y);
        result.bank+=weight*c.waterLook.x;
        weight*=c.wet>=0;
        result.stream+=weight*c.waterLook.y;
        result.flow+=weight*c.flow;
        result.travel+=weight*c.wet;
        wetWeight+=weight;
    }
    float inv=rcp(max(wetWeight,1e-5));
    result.flow*=inv;result.stream*=inv;result.travel*=area.z*inv;
    return result;
}
float4 main(Fragment i):SV_TARGET {
    float2 p=i.world.xz;
    // Continuous mirrored coordinates use the same turf swatch across both new and untouched ground.
    float2 uv=1-abs(frac((p+float2(50,74))*.1)*2-1);
    float2 tile=(.025+uv*.95)/float2(3,2);
    float3 grass=meadow.Sample(tiles,tile).rgb;
    float2 soilUv=(.025+.95*(1-abs(frac(p/5.4)*2-1)))/float2(3,2);
    float3 earth=meadow.Sample(tiles,soilUv+float2(1./3,0)).rgb;
    float3 col=grass;
    if(i.material==1)col=earth*float3(.68,.49,.35)*(.88+.12*cos(p.x*16+.16*sin(p.y*3)));
    if(i.material==2 || i.material==5){
        float2 axis=(i.neighbours & 160)?float2(1,0):float2(0,1);
        float across=abs(dot(i.local,axis));
        float ruts=(1-smoothstep(.10,.37,abs(across-.55)));
        col=lerp(grass,earth*float3(.92,.88,.80),i.material==5?.47+.48*ruts:.84);
    }
    if(i.material==3 || i.material==4)col=lerp(earth*.58,grass*.64,.25);
    if(i.material==1 || i.material==2 || i.material==5){
        float2 edge=1-abs(i.local);
        if(i.neighbours & (i.local.x>0?16:64))edge.x=2;
        if(i.neighbours & (i.local.y>0?32:128))edge.y=2;
        float verge=.12+.065*sin(p.x*5+p.y*2)+.05*sin(p.y*8-p.x*3);
        col=lerp(grass,col,smoothstep(.0,verge+.08,min(edge.x,edge.y)));
    }
    if(i.material<=2 && (i.neighbours & 4096)){
        float2 edge=1-abs(i.local);
        if(i.neighbours & (i.local.x>0?8192:32768))edge.x=2;
        if(i.neighbours & (i.local.y>0?16384:65536))edge.y=2;
        float stand=smoothstep(.02,.35,min(edge.x,edge.y)-.13*patch(p*3));
        col=lerp(col,grass*float3(.77,.89,.65),stand*.76);
    }
    if(i.material==6){
        WaterField field=waterAt(p);
        float bank=field.bank-.035-.07*patch(p*3.1);
        clip(bank);
        float shore=1-smoothstep(0,1.42,bank);
        // Alpha in the sky palette means opacity, not the scenic material's night fraction.
        ScenicLight light={float4(horizon.rgb,0),float4(zenith.rgb,brush.w*.251327412),eye.xyz,normalize(solar.xyz),float3(1,.97,.87),1};
        float r=length(i.local)*area.z*.5;
        float falloff=(1-smoothstep(.10,.64,r))*(i.dist==0);
        float phase=r*27-brush.w*4.8;
        float2 gradient=i.local/max(length(i.local),.04);
        float3 bubbling=float3(gradient*(.10*resolvedCos(phase)),.08*sin(phase))*falloff;
        float speed=length(field.flow);
        float2 along=field.flow/max(speed,.08);
        float moving=smoothstep(.06,.90,field.stream)*smoothstep(0,.28,speed);
        float3 calm=ScenicPond(i.world,shore,light,bubbling).color.rgb;
        float3 current=ScenicCurrent(i.world,shore,field.travel,along,light,bubbling).color.rgb;
        col=lerp(calm,current,moving);
    }
    if(i.material==7){
        float board=floor(p.y*4);
        float2 woodUV=(.025+.95*float2(frac(p.x*.29+grain(board.xx)),frac(p.y*4)))/float2(3,2)+float2(1./3,.5);
        col=meadow.Sample(tiles,woodUV).rgb*(.84+.16*grain(board.xx))*
            lerp(.60,1,smoothstep(.0,.09,frac(p.y*4)));
    }
    const float3 n=normalize(cross(ddy(i.world),ddx(i.world)));
    if(i.material!=6)col*=.82+.24*abs(dot(n,solar.xyz));
    float2 delta=abs(p-brush.xy)/area.z;
    float d=brush.z<.5?max(delta.x,delta.y)-.47:length(delta)-(brush.z+.4);
    col=lerp(col,float3(.98,.83,.36),1-smoothstep(.015,.055,abs(d)));
    float mist=smoothstep(45,140,length(eye.xyz-i.world));
    return float4(lerp(col,float3(.67,.76,.70),mist*.78),1);
}
