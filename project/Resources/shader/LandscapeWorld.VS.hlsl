#include "LandscapeWorld.hlsli"
StructuredBuffer<Cell> cells : register(t0);
static const float2 corner[4]={float2(-1,-1),float2(1,-1),float2(1,1),float2(-1,1)};
static const uint quad[6]={0,1,2,0,2,3};

Fragment main(uint vertex:SV_VertexID,uint instance:SV_InstanceID){
    uint side=(uint)area.w;
    Fragment o=(Fragment)0;
    if(instance>=side*side){
        uint n=instance-side*side;float2 lo=area.xy,hi=lo+area.z*side;
        float2 a=n==0?lo-160:n==1?float2(hi.x,lo.y-160):n==2?float2(lo.x,lo.y-160):float2(lo.x,hi.y);
        float2 b=n==0?float2(lo.x,hi.y+160):n==1?hi+160:n==2?float2(hi.x,lo.y):float2(hi.x,hi.y+160);
        float2 p=lerp(a,b,corner[quad[vertex%6]]*.5+.5);
        o.world=vertex<6?float3(p.x,eye.w,p.y):0;
    }else{
        Cell c=cells[instance];
        float2 center=area.xy+(float2(instance%side,instance/side)+.5)*area.z;
        float core=(c.cover==3 || c.cover==4)?horizon.w:0;
        float2 local=0;float y=c.land;
        o.material=c.cover;o.dist=c.wet;o.neighbours=c.mask;
        if(vertex<6){
            local=core*corner[quad[vertex]];
        }else if(vertex<54){
            uint face=(vertex-6)/12,v=(vertex-6)%12,d=(face+3)%4;
            uint a=face,b=(face+1)%4;
            if((uint)c.mask & (1u<<(22u+d))){
                // Inner left/right, outer left, two throat shoulders, outer right.
                static const uint strip[12]={0,2,3,0,3,4,0,4,1,1,4,5};
                uint k=strip[v];
                if(k<=1)local=core*corner[k==0?a:b];
                else if(k==2 || k==5){uint ci=k==2?a:b;local=corner[ci];y=c.corners[ci];}
                else{
                    int offset=d==0?1:d==1?(int)side:d==2?-1:-(int)side;
                    y=min(c.land,cells[(int)instance+offset].land);
                    local=lerp(corner[a],corner[b],.5+(k==3?-.5:.5)*core);
                }
            }else if(v<6){
                uint k=quad[v],ci=(face+(k>=2?1:0))%4;
                bool outer=k==1 || k==2;
                local=corner[ci]*(outer?1:core);y=outer?c.corners[ci]:c.land;
            }
        }else if(vertex<78){
            bool deck=vertex>=66;
            uint v=(vertex-54)%12,k=v%3;
            uint ci=(v/3+k+3)%4;local=k==0?0:corner[ci];
            if(deck?c.deck==0:c.wet<0)local=0;
            float2 high=max(c.waterCorners.xy,c.waterCorners.zw);
            float deckBase=c.wet<0?c.base:max(max(c.base,c.waterY),max(high.x,high.y));
            y=deck?deckBase+.14:k==0?c.waterY:c.waterCorners[ci];
            o.material=deck?7:6;
        }else{
            // Each edge has one owner: either an outer skirt or the higher wet reach.
            uint face=(vertex-78)/6,k=quad[(vertex-78)%6],d=(face+3)%4;
            uint x=instance%side,z=instance/side;
            bool boundary=face==0?z==0:face==1?x==side-1:face==2?z==side-1:x==0;
            bool drop=c.wet>=0 && c.receivers[d]<c.waterY;
            if(boundary || drop){
                uint ci=(face+((k==1 || k==2)?1:0))%4;
                local=corner[ci];
                y=k>=2?eye.w:c.corners[ci];
                if(drop){
                    int offset=d==0?1:d==1?(int)side:d==2?-1:-(int)side;
                    y=k>=2?cells[(int)instance+offset].waterCorners[ci^((face%2)?1u:3u)]:c.waterCorners[ci];
                }
                o.material=drop?8:3;
                if(drop){o.local=float2(k==1 || k==2,k>=2);o.dist=c.waterY-c.receivers[d];}
            }
        }
        if(o.material!=8)o.local=local;
        float2 p=center+local*(area.z*.5);o.world=float3(p.x,y,p.y);
    }
    o.clip=mul(float4(o.world,1),vp);return o;
}
