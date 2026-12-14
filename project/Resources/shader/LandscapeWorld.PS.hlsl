#include "LandscapeWorld.hlsli"
#include "ScenicWaterSurface.hlsli"
Texture2D<float4> meadow : register(t1);
SamplerState tiles : register(s0);
StructuredBuffer<Cell> ground : register(t2);
struct WaterField {float bank,stream,travel,depth;float2 flow;};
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
        result.depth+=weight*c.depth;
        result.flow+=weight*c.flow;
        result.travel+=weight*c.wet;
        wetWeight+=weight;
    }
    float inv=rcp(max(wetWeight,1e-5));
    result.flow*=inv;result.stream*=inv;result.travel*=area.z*inv;result.depth*=inv;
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
        bool joinsX=(i.neighbours & (16|64))!=0,joinsZ=(i.neighbours & (32|128))!=0;
        // Wider roads and junctions have no single direction for a pair of wheel tracks.
        float dirt=.84;
        if(i.material==5 && joinsX!=joinsZ){
            float across=abs(joinsX?i.local.y:i.local.x);
            float ruts=1-smoothstep(.10,.37,abs(across-.55));
            dirt=.64+.31*ruts;
        }
        col=lerp(grass,earth*float3(.92,.88,.80),dirt);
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
        // The depth-tested bank closes the water physically; a second noisy cut leaves a suspended edge.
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
        float3 view=normalize(eye.xyz-i.world);
        float optical=max(field.depth-.25,0)*smoothstep(0,.36,bank)/max(.4,abs(view.y));
        float3 transmit=exp2(-optical*float3(2.2,1.25,.85));
        float reflection=pow(1-saturate(abs(view.y)),5);
        col=lerp(lerp(float3(.025,.133,.154),col,transmit),col,reflection);
        if(i.neighbours & (15<<17)){
            float gap=2;
            if(i.neighbours & (1<<17))gap=min(gap,1-i.local.x);
            if(i.neighbours & (1<<18))gap=min(gap,1-i.local.y);
            if(i.neighbours & (1<<19))gap=min(gap,1+i.local.x);
            if(i.neighbours & (1<<20))gap=min(gap,1+i.local.y);
            float foam=(1-smoothstep(.03,.48,gap))*(.3+.6*patch(p*12+float2(0,-brush.w*2)));
            col=lerp(col,float3(.75,.88,.84),foam);
        }
    }
    if(i.material==8){
        float across=i.local.x*area.z;
        float2 ribbons=float2(across*13,i.world.y*3.5+brush.w*3.7);
        float streak=patch(ribbons)+.32*patch(ribbons*2.7+.3);
        float air=smoothstep(.38,1.02,streak)*lerp(.43,.86,saturate(i.dist));
        air+=.2*smoothstep(.68,1,i.local.y);
        col=lerp(float3(.075,.30,.32),float3(.80,.92,.90),saturate(air));
    }
    if(i.material==7){
        float board=floor(p.y*4);
        float2 woodUV=(.025+.95*float2(frac(p.x*.29+grain(board.xx)),frac(p.y*4)))/float2(3,2)+float2(1./3,.5);
        col=meadow.Sample(tiles,woodUV).rgb*(.84+.16*grain(board.xx))*
            lerp(.60,1,smoothstep(.0,.09,frac(p.y*4)));
    }
    const float3 n=normalize(cross(ddy(i.world),ddx(i.world)));
    if(i.material==3 || i.material==4 || (i.material==0 && (i.neighbours & (1<<21)))){
        float rockFace=1-smoothstep(.48,.94,abs(n.y));
        float2 sideUV=float2(abs(n.x)>abs(n.z)?p.y:p.x,i.world.y);
        sideUV=(.025+.95*(1-abs(frac(sideUV*.42)*2-1)))/float2(3,2)+float2(1./3,0);
        col=lerp(col,meadow.Sample(tiles,sideUV).rgb*float3(.64,.57,.46),rockFace);
    }
    if(i.material!=6 && i.material!=8)col*=.82+.24*abs(dot(n,solar.xyz));
    float2 delta=abs(p-brush.xy)/area.z;
    float d=brush.z<0?max(delta.x,delta.y)-(-brush.z-1+.47):
        brush.z<.5?max(delta.x,delta.y)-.47:length(delta)-(brush.z+.4);
    col=lerp(col,lerp(float3(.98,.83,.36),float3(1,.24,.63),zenith.w),1-smoothstep(.015,.055,abs(d)));
    float mist=smoothstep(45,140,length(eye.xyz-i.world));
    return float4(lerp(col,float3(.67,.76,.70),mist*.78)*solar.w,1);
}
