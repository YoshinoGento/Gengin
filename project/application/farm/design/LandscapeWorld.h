#pragma once
#include "math/Struct.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include <utility>

namespace farm::land {
inline constexpr int side=48, count=side*side, baseLevel=2, maxLevel=32, maxRadius=2;
inline constexpr float pitch=1.5f, west=-36.f, south=-24.f, baseY=-.235f, rise=.28f;
enum class Cover : std::uint8_t { Grass, Bed, Path, River, Spring, Road };
enum class Brush { Height, River, Spring, Bed, Path, Tree, Road, Deck, Grass, Count };
enum class GrassCover : std::uint8_t { Natural, Cut, Planted };
struct Cell {
    std::uint8_t height=baseLevel;
    Cover cover=Cover::Grass;
    std::uint8_t tree{},deck{};
    GrassCover grass=GrassCover::Natural;
    bool operator==(const Cell&) const = default;
};
using Board=std::array<Cell,count>;
inline int Id(int x,int z) {return x>=0 && z>=0 && x<side && z<side?z*side+x:-1;}
inline bool Inside(int i) {return i>=0 && i<count;}
inline int Under(float x,float z) {
    if(!(x>=west && x<west+side*pitch && z>=south && z<south+side*pitch)) return -1;
    return Id(int((x-west)/pitch),int((z-south)/pitch));
}
inline float X(int i){return west+(float(i%side)+.5f)*pitch;}
inline float Z(int i){return south+(float(i/side)+.5f)*pitch;}
inline bool Water(Cover c){return c==Cover::River || c==Cover::Spring;}
inline bool Road(const Cell& c){return c.cover==Cover::Road || c.deck!=0;}
inline bool GrassAllowed(const Cell& c){return !Water(c.cover) && !Road(c);}
inline bool HasGrass(const Cell& c){return GrassAllowed(c) && (c.grass==GrassCover::Planted ||
    (c.cover==Cover::Grass && c.grass==GrassCover::Natural));}
inline int Neighbour(int i,int d){constexpr int dx[]={1,0,-1,0},dz[]={0,1,0,-1};return Id(i%side+dx[d],i/side+dz[d]);}

class World {
public:
    World() { Reset(); }
    const Board& Cells() const {return cells_;}
    int Limit() const {return limit_;}
    int Distance(int i) const {return Inside(i)?distance_[i]:-1;}
    std::uint64_t Revision() const {return revision_;}
    void SetLimit(int n) {limit_=std::clamp(n,5,maxLevel);}
    bool Replace(const Board& board,int limit) {
        if(limit<5 || limit>maxLevel) return false;
        for(const auto& c:board) if(c.height>maxLevel || c.cover>Cover::Road || c.tree>3 || c.deck>1 ||
            (c.tree && (c.cover!=Cover::Grass || c.deck)) || c.grass>GrassCover::Planted ||
            (!GrassAllowed(c) && c.grass!=GrassCover::Natural)) return false;
        cells_=board;limit_=limit;history_.clear();cursor_=0;drag_=false;Refresh();return true;
    }
    void Reset() {
        Board initial{};
        const auto put=[&](int x,int z,Cover c){initial[Id(x,z)].cover=c;};
        for(int z=0;z<side;++z) put(31,z,Cover::Road);
        for(int z=19;z<=22;++z) for(int x=21;x<=26;++x) put(x,z,Cover::Bed);
        for(int z=19;z<=23;++z) for(int x=14;x<=19;++x)
            if(std::hypot((x-16.5f)/3.3f,(z-21.f)/2.65f)<1.f) put(x,z,Cover::River);
        int last=17;
        for(int z=22;z<=36;++z){
            const int x=17+int(std::round(2*std::sin((z-22)*.46f)));
            for(int k=(std::min)(x,last);k<=(std::max)(x,last);++k) put(k,z,Cover::River);
            last=x;
        }
        put(last,36,Cover::Spring);
        for(int z=17;z<=21;++z) initial[Id(17,z)].deck=1;
        for(int x=17;x<=24;++x) put(x,17,Cover::Path);
        for(auto [x,z]:std::array<std::pair<int,int>,7>{{{11,28},{9,38},{27,36},{35,31},{41,42},{7,13},{38,10}}})
            initial[Id(x,z)].tree=2;
        Replace(initial,5);
    }
    void BreakStroke(){last_=-1;}
    void Begin(){End();before_=cells_;drag_=true;changed_=false;last_=-1;}
    void End(){
        if(drag_ && changed_){
            history_.resize(cursor_);
            if(history_.size()==historyLimit)history_.erase(history_.begin());
            history_.push_back(before_);cursor_=history_.size();
        }
        drag_=false;last_=-1;
    }
    bool Undo(){End();if(!cursor_)return false;cells_.swap(history_[--cursor_]);Refresh();return true;}
    bool Redo(){End();if(cursor_==history_.size())return false;cells_.swap(history_[cursor_++]);Refresh();return true;}
    bool Paint(int i,Brush brush,int size,bool erase){
        if(!drag_ || !Inside(i)){BreakStroke();return false;}
        if(last_==i)return false;
        size=std::clamp(size,0,maxRadius);
        bool edit=false;
        const auto stamp=[&](int x,int z){
            const int radius=brush==Brush::Tree || brush==Brush::Spring?0:size;
            for(int dz=-radius;dz<=radius;++dz)for(int dx=-radius;dx<=radius;++dx){
                if(dx*dx+dz*dz>radius*radius)continue;
                const int j=Id(x+dx,z+dz); if(j<0)continue;
                auto& c=cells_[j]; const auto old=c;
                if(brush==Brush::Height){
                    const int start=before_[j].height;
                    c.height=static_cast<std::uint8_t>(erase?(std::max)(0,start-1):start<limit_?start+1:start);
                }else if(brush==Brush::Grass){
                    if(GrassAllowed(c))c.grass=erase?(c.cover==Cover::Grass?GrassCover::Cut:GrassCover::Natural):GrassCover::Planted;
                }else if(brush==Brush::Deck) {c.deck=!erase;if(!erase){c.tree=0;c.grass=GrassCover::Natural;}}
                else if(brush==Brush::Tree){
                    if(erase)c.tree=0;
                    else {c.tree=std::uint8_t(size+1);c.deck=0;c.cover=Cover::Grass;}
                }else{
                    const auto cover=brush==Brush::River?Cover::River:brush==Brush::Spring?Cover::Spring:
                        brush==Brush::Bed?Cover::Bed:brush==Brush::Road?Cover::Road:Cover::Path;
                    if(!erase){c.cover=cover;c.tree=0;c.grass=GrassCover::Natural;if(!Water(cover))c.deck=0;}
                    else if(c.cover==cover)c.cover=cover==Cover::Spring?Cover::River:Cover::Grass;
                }
                edit|=old!=c;
            }
        };
        int x=(last_<0?i:last_)%side,z=(last_<0?i:last_)/side;
        const int tx=i%side,tz=i/side,dx=std::abs(tx-x),dz=std::abs(tz-z);
        int nx=0,nz=0;
        if(last_<0)stamp(x,z);
        // Four-connected strokes do not leave diagonal holes in a quick mouse sweep.
        while(x!=tx || z!=tz){
            if(z==tz || (x!=tx && (2*nx+1)*dz<=(2*nz+1)*dx)){x+=tx>x?1:-1;++nx;}
            else {z+=tz>z?1:-1;++nz;}stamp(x,z);
        }
        last_=i;
        if(edit){changed_=true;Refresh();}
        return edit;
    }
    float Surface(int i) const {return baseY+(int(cells_[i].height)-baseLevel)*rise;}
    float Land(int i) const {return Surface(i)-(Water(cells_[i].cover)?.34f:0.f);}
    float Corner(int x,int z) const {
        float sum=0;int n=0;
        for(int dz=-1;dz<=0;++dz)for(int dx=-1;dx<=0;++dx){int i=Id(x+dx,z+dz);if(i>=0){sum+=Land(i);++n;}}
        return n?sum/n:baseY;
    }
    float Ground(float x,float z) const {
        const int i=Under(x,z);if(i<0)return baseY;
        const int cx=i%side,cz=i/side;
        const float u=(x-X(i))/pitch*2,v=(z-Z(i))/pitch*2;
        const bool ew=std::abs(u)>std::abs(v);
        const float a=ew?std::abs(u):std::abs(v), b=ew?v:u;
        const int ox=ew && u>0?1:0,oz=!ew && v>0?1:0;
        const float l=Corner(cx+ox,cz+oz),r=Corner(cx+ox+!ew,cz+oz+ew);
        return (1-a)*Land(i)+(a-b)*.5f*l+(a+b)*.5f*r;
    }
    float Floor(float x,float z) const {
        const int i=Under(x,z);return i>=0 && cells_[i].deck?Surface(i)+.14f:Ground(x,z);
    }
    int Pick(const Vector3& eye,const Vector3& dir) const {
        constexpr float step=.18f,reach=100.f;float prev=0;
        for(float t=0;t<=reach;prev=t,t+=step){
            const auto p=Vector3{eye.x+t*dir.x,eye.y+t*dir.y,eye.z+t*dir.z};
            if(Under(p.x,p.z)<0 || p.y>Floor(p.x,p.z))continue;
            float lo=prev,hi=t;for(int k=0;k<7;++k){const float m=(lo+hi)*.5f;
                const float x=eye.x+m*dir.x,z=eye.z+m*dir.z;
                if(Under(x,z)>=0 && eye.y+m*dir.y<=Floor(x,z))hi=m;else lo=m;}
            return Under(eye.x+hi*dir.x,eye.z+hi*dir.z);
        }return -1;
    }
private:
    void Refresh(){
        ++revision_;distance_.fill(-1);int head=0,tail=0;
        for(int i=0;i<count;++i)if(cells_[i].cover==Cover::Spring){distance_[i]=0;queue_[tail++]=i;}
        while(head<tail){const int i=queue_[head++];
            for(int d=0;d<4;++d){const int j=Neighbour(i,d);
                if(j>=0 && distance_[j]<0 && Water(cells_[j].cover) && cells_[j].height<=cells_[i].height){
                    distance_[j]=distance_[i]+1;queue_[tail++]=j;}}
        }
    }
    static constexpr size_t historyLimit=48;
    Board cells_{},before_{};
    std::array<int,count> distance_{},queue_{};
    std::vector<Board> history_;
    size_t cursor_{};std::uint64_t revision_{};
    int last_=-1,limit_=5;bool drag_{},changed_{};
};
}
