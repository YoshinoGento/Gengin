#pragma once
#include "math/Struct.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include <utility>

namespace farm::land {
inline constexpr int side=48, count=side*side, minLevel=-10, maxLevel=30, minLimit=3, maxRadius=2;
inline constexpr float pitch=1.5f, west=-36.f, south=-24.f, baseY=-.235f, rise=.28f;
inline constexpr float bedCut=.34f, waterRecess=.09f, bedCore=.54f, poolFill=.65f;
inline constexpr float rapidHead=.36f;
enum class Cover : std::uint8_t { Grass, Bed, Path, River, Spring, Road, Trench };
enum class Brush { Height, River, Spring, Bed, Path, Tree, Road, Deck, Grass, Clear, Count };
inline constexpr bool SquareBrush(Brush b){return b==Brush::Path || b==Brush::Road;}
enum class GrassCover : std::uint8_t { Natural, Cut, Planted };
struct Cell {
    std::int8_t height=0;
    Cover cover=Cover::Grass;
    std::uint8_t tree{},deck{};
    GrassCover grass=GrassCover::Natural;
    bool operator==(const Cell&) const = default;
};
using Board=std::array<Cell,count>;
inline constexpr Cell BareGround(std::int8_t height=0){return {height,Cover::Grass,0,0,GrassCover::Cut};}
inline int Id(int x,int z) {return x>=0 && z>=0 && x<side && z<side?z*side+x:-1;}
inline bool Inside(int i) {return i>=0 && i<count;}
inline int Under(float x,float z) {
    if(!(x>=west && x<west+side*pitch && z>=south && z<south+side*pitch)) return -1;
    return Id(int((x-west)/pitch),int((z-south)/pitch));
}
inline float X(int i){return west+(float(i%side)+.5f)*pitch;}
inline float Z(int i){return south+(float(i/side)+.5f)*pitch;}
inline bool Water(Cover c){return c==Cover::River || c==Cover::Spring || c==Cover::Trench;}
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
    void SetLimit(int n) {limit_=std::clamp(n,minLimit,maxLevel);}
    bool Replace(const Board& board,int limit) {
        if(limit<minLimit || limit>maxLevel) return false;
        for(const auto& c:board) if(c.height<minLevel || c.height>maxLevel || c.cover>Cover::Trench || c.tree>3 || c.deck>1 ||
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
        Replace(initial,maxLevel);
    }
    void StartEmpty() {
        Board blank{};
        blank.fill(BareGround());
        Replace(blank,maxLevel);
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
                if(!SquareBrush(brush) && dx*dx+dz*dz>radius*radius)continue;
                const int j=Id(x+dx,z+dz); if(j<0)continue;
                auto& c=cells_[j]; const auto old=c;
                if(brush==Brush::Height){
                    const int start=before_[j].height;
                    c.height=static_cast<std::int8_t>(erase?(std::max)(minLevel,start-1):start<limit_?start+1:start);
                    if(c.height<start && c.cover==Cover::Grass && !c.tree && !c.deck){
                        c.cover=Cover::Trench;c.grass=GrassCover::Natural;
                    }
                }else if(brush==Brush::Clear){
                    c=BareGround(erase?0:c.height);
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
                    else if(c.cover==cover || (cover==Cover::River && c.cover==Cover::Trench))c.cover=cover==Cover::Spring?Cover::River:Cover::Grass;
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
    float Surface(int i) const {return baseY+int(cells_[i].height)*rise;}
    float Land(int i) const {return Surface(i)-(Water(cells_[i].cover)?bedCut:0.f);}
    float WaterY(int i) const {return waterY_[i];}
    float DeckY(int i) const {
        float top=Surface(i);
        if(Distance(i)>=0){
            const int x=i%side,z=i/side;
            top=(std::max)({top,WaterY(i),WaterCorner(x,z,i),WaterCorner(x+1,z,i),WaterCorner(x+1,z+1,i),WaterCorner(x,z+1,i)});
        }
        return top+.14f;
    }
    bool DropsTo(int i,int j) const {
        return Distance(i)>=0 && Distance(j)>=0 && cells_[i].height>cells_[j].height;
    }
    bool HasFall(int i,int j) const {return DropsTo(i,j) && WaterY(i)-WaterY(j)>rapidHead;}
    float WaterCorner(int x,int z,int owner) const {
        const std::array ids{Id(x-1,z-1),Id(x,z-1),Id(x,z),Id(x-1,z)};
        unsigned group=0;
        for(int k=0;k<4;++k)if(ids[k]==owner && Distance(owner)>=0)group=1u<<k;
        if(!group)return baseY;
        // Every face in a connected rapid uses the same endpoint, even at a bend or junction.
        for(unsigned previous=0;previous!=group;){
            previous=group;
            for(int k=0;k<4;++k){
                const int next=(k+1)%4;const unsigned pair=(1u<<k)|(1u<<next);
                if((group&pair) && Distance(ids[k])>=0 && Distance(ids[next])>=0 &&
                    std::abs(WaterY(ids[k])-WaterY(ids[next]))<=rapidHead)group|=pair;
            }
        }
        float sum=0;int n=0;
        for(int k=0;k<4;++k)if(group&(1u<<k)){sum+=WaterY(ids[k]);++n;}
        return sum/n;
    }
    float Corner(int x,int z) const {
        const std::array ids{Id(x-1,z-1),Id(x,z-1),Id(x,z),Id(x-1,z)};
        float sum=0,crest=baseY+minLevel*rise,bed=baseY+maxLevel*rise;
        int n=0,channels=0;
        for(int i:ids)if(Inside(i)){
            sum+=Land(i);++n;crest=(std::max)(crest,Surface(i));bed=(std::min)(bed,Land(i));
            channels+=Water(cells_[i].cover);
        }
        if(!channels)return n?sum/n:baseY;
        // Mixed vertices are banks. Incise only the shared throat between two beds.
        if(channels==4)return bed;
        return n==4?crest:(std::max)(crest,baseY);
    }
    bool JoinedBed(int i,int j) const {return Inside(i) && Inside(j) && Water(cells_[i].cover) && Water(cells_[j].cover);}
    float Ground(float x,float z) const {
        const int i=Under(x,z);if(i<0)return baseY;
        const int cx=i%side,cz=i/side;
        const float u=(x-X(i))/pitch*2,v=(z-Z(i))/pitch*2;
        const bool ew=std::abs(u)>std::abs(v);
        const float a=ew?std::abs(u):std::abs(v),core=Water(cells_[i].cover)?bedCore:0.f;
        if(a<=core)return Land(i);
        const int face=ew?(u>0?1:3):(v>0?2:0);
        constexpr int ox[]={0,1,1,0},oz[]={0,0,1,1};
        const float along=face==0?u:face==1?v:face==2?-u:-v;
        const float t=(a-core)/(1-core),right=std::clamp((along+a)*.5f,0.f,t);
        const float l=Corner(cx+ox[face],cz+oz[face]),r=Corner(cx+ox[(face+1)%4],cz+oz[(face+1)%4]);
        const int j=Neighbour(i,(face+3)%4);
        if(JoinedBed(i,j)){
            const float sill=(std::min)(Land(i),Land(j));
            return (1-t)*Land(i)+t*sill+((std::max)(0.f,-core-along)*(l-sill)+(std::max)(0.f,along-core)*(r-sill))/(1-core);
        }
        return (1-t)*Land(i)+(t-right)*l+right*r;
    }
    float Floor(float x,float z) const {
        const int i=Under(x,z);return i>=0 && cells_[i].deck?DeckY(i):Ground(x,z);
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
        UpdatePoolLevels();
    }
    void UpdatePoolLevels(){
        std::array<bool,count> seen{};
        for(int i=0;i<count;++i)waterY_[i]=Surface(i)-waterRecess;
        for(int start=0;start<count;++start){
            if(distance_[start]<0 || seen[start])continue;
            const int grade=cells_[start].height;int rim=maxLevel+1,head=0,tail=1;
            queue_[0]=start;seen[start]=true;
            // Equal-height reaches share one level, constrained by their lowest bank or inlet.
            while(head<tail){const int i=queue_[head++];
                for(int d=0;d<4;++d){const int j=Neighbour(i,d);
                    if(j<0){rim=(std::min)(rim,0);continue;}
                    const int h=cells_[j].height;
                    if(distance_[j]<0 || h>grade){rim=(std::min)(rim,h);continue;}
                    if(h==grade && !seen[j]){seen[j]=true;queue_[tail++]=j;}
                }
            }
            const int extra=rim>maxLevel?0:(std::max)(0,rim-grade);
            const float level=Surface(start)-waterRecess+poolFill*extra*rise;
            for(int k=0;k<tail;++k)waterY_[queue_[k]]=level;
        }
    }
    static constexpr size_t historyLimit=48;
    Board cells_{},before_{};
    std::array<int,count> distance_{},queue_{};
    std::array<float,count> waterY_{};
    std::vector<Board> history_;
    size_t cursor_{};std::uint64_t revision_{};
    int last_=-1,limit_=maxLevel;bool drag_{},changed_{};
};
}
