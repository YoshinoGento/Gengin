#include "LandscapeWorld.hlsli"
StructuredBuffer<Cell> cells : register(t0);
Fragment main(uint vertex:SV_VertexID,uint instance:SV_InstanceID){
    static const float2 corner[4]={float2(-1,-1),float2(1,-1),float2(1,1),float2(-1,1)};
    uint layer=vertex/12,tri=(vertex%12)/3,k=vertex%3,idx=(tri+(k==2?1:0))%4;
    float2 local=k==0?float2(0,0):corner[idx];int side=(int)area.w;
    Fragment o=(Fragment)0;
    if(instance>=side*side){
        uint n=instance-side*side;float2 lo=area.xy,hi=lo+area.z*side;
        float2 a=n==0?lo-160:n==1?float2(hi.x,lo.y-160):n==2?float2(lo.x,lo.y-160):float2(lo.x,hi.y);
        float2 b=n==0?float2(lo.x,hi.y+160):n==1?hi+160:n==2?float2(hi.x,lo.y):float2(hi.x,hi.y+160);
        o.world=float3(lerp(a,b,local*.5+.5).x,eye.w,lerp(a,b,local*.5+.5).y);
        if(layer!=0)o.world=0;
    }else{
        Cell c=cells[instance];float2 center=area.xy+(float2(instance%side,instance/side)+.5)*area.z;
        float y=k==0?c.land:c.corners[idx];
        o.material=c.cover;o.dist=c.wet;o.neighbours=c.mask;
        if(layer==1){
            if(c.wet<0)local=0;
            // Shared low banks agree at tile boundaries even between different terrace heights.
            y=k==0?c.base-.09:c.waterCorners[idx];
            o.material=6;
        }else if(layer==2){
            if(c.deck==0)local=0;
            y=c.base+.14; o.material=7;
        }else if(vertex>=36){
            // Close the survey boundary where an edited edge no longer meets the surrounding meadow.
            uint face=(vertex-36)/6,vi=(vertex-36)%6;
            uint x=instance%side,z=instance/side;
            bool boundary=(face==0 && z==0)||(face==1 && x==side-1)||(face==2 && z==side-1)||(face==3 && x==0);
            if(!boundary){local=0;y=c.land;}
            else {
                uint ci=(face+((vi==1||vi==2||vi==4)?1:0))%4;
                local=corner[ci];y=(vi==2||vi==4||vi==5)?eye.w:c.corners[ci];
                o.material=3;
            }
        }
        float2 p=center+local*(area.z*.5);o.world=float3(p.x,y,p.y);
    }
    o.local=local;o.clip=mul(float4(o.world,1),vp);return o;
}
