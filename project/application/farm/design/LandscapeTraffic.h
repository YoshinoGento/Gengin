#pragma once
#include "farm/design/LandscapeWorld.h"
namespace farm::land {
struct Walker {
    int from=-1,to=-1,style{}; float t{},stride{};
};
class RoadTraffic {
public:
    const auto& People() const {return people_;}
    void Step(const World& w,float dt){
        const auto& cells=w.Cells();
        if(revision_!=w.Revision()){
            revision_=w.Revision();entryCount_=0;
            std::array<bool,count> seen{};std::array<int,count> queue{};
            for(int start=0;start<count;++start)if(Road(cells[start]) && !seen[start]){
                const int before=entryCount_;int head=0,tail=1;queue[0]=start;seen[start]=true;
                while(head<tail){
                    int i=queue[head++],n=0;
                    for(int d=0;d<4;++d){const int j=Neighbour(i,d);if(j<0 || !Road(cells[j]))continue;
                        ++n;if(!seen[j]){seen[j]=true;queue[tail++]=j;}}
                    if(n==1 || (n && (i%side==0 || i%side==side-1 || i/side==0 || i/side==side-1)))entries_[entryCount_++]=i;
                }
                // A closed loop has no endpoint but is still an independently usable road.
                if(before==entryCount_ && tail>1)entries_[entryCount_++]=start;
            }
            for(auto& p:people_)if(p.from>=0 && (!Road(cells[p.from]) || !Road(cells[p.to])))p.from=-1;
        }
        if(!(dt>0) || !std::isfinite(dt))return;
        dt=(std::min)(dt,.1f);delay_-=dt;
        if(entryCount_ && delay_<=0){
            for(auto& p:people_)if(p.from<0){
                const int start=entries_[serial_%entryCount_],next=Next(cells,start,-1);
                if(next>=0){p={start,next,int(serial_%3),0,0};++serial_;}break;
            }
            delay_=4.f;
        }
        for(auto& p:people_)if(p.from>=0){
            const float dist=dt*(1.25f+.12f*p.style);p.stride+=dist;p.t+=dist/pitch;
            if(p.t>=1.f){const int next=Next(cells,p.to,p.from);
                if(next<0){p.from=-1;continue;}
                p.from=p.to;p.to=next;p.t-=1.f;}
        }
    }
private:
    int Next(const Board& cells,int i,int back){
        std::array<int,4> options{};int n=0;
        for(int d=0;d<4;++d){int j=Neighbour(i,d);if(j>=0 && j!=back && Road(cells[j]))options[n++]=j;}
        seed_=1664525u*seed_+1013904223u;return n?options[(seed_>>16)%n]:-1;
    }
    std::array<Walker,6> people_{}; std::array<int,count> entries_{};
    std::uint64_t revision_{};unsigned serial_{},seed_=732;
    int entryCount_{};float delay_{};
};
}
