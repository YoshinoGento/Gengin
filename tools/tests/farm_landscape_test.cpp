#include "farm/design/LandscapeTraffic.h"
#include "farm/design/LandscapeWaterLook.h"
#include "farm/design/LandscapeFile.h"
#include <iostream>
#define CHECK(x) do { if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
using namespace farm::land;
int main(){
    World w;auto stroke=[&](Brush b,int i,bool erase=false,int r=0,int j=-1){
        w.Begin();w.Paint(i,b,r,erase);if(j>=0)w.Paint(j,b,r,erase);w.End();
    };
    for(int i:{0,side-1,count-side,count-1}){stroke(Brush::Height,i,true);CHECK(w.Cells()[i].height==1);}
    CHECK(w.Pick({X(0),18,Z(0)},{0,-1,0})==0);CHECK(Under(west-1,south)<0);
    w.SetLimit(100);for(int k=0;k<40;++k)stroke(Brush::Height,0);
    CHECK(w.Limit()==32 && w.Cells()[0].height==32);w.SetLimit(5);
    stroke(Brush::Height,0);CHECK(w.Cells()[0].height==32);
    for(int k=0;k<40;++k)stroke(Brush::Height,0,true);CHECK(w.Cells()[0].height==0);
    CHECK(w.Replace({},16));int s=Id(1,1),e=Id(11,7);
    stroke(Brush::River,s,false,0,e);CHECK(w.Distance(e)<0);stroke(Brush::Spring,s);
    CHECK(w.Distance(e)==16);
    stroke(Brush::Height,e);CHECK(w.Distance(e)<0);CHECK(w.Undo() && w.Distance(e)==16);
    stroke(Brush::Spring,s,true);CHECK(w.Distance(e)<0);CHECK(w.Undo() && w.Distance(e)==16);
    CHECK(w.Redo() && w.Distance(e)<0);stroke(Brush::Spring,e);CHECK(w.Distance(s)==16);
    int t=Id(21,20);stroke(Brush::Tree,t,false,2);CHECK(w.Cells()[t].tree==3);
    stroke(Brush::Tree,t,false,0);CHECK(w.Cells()[t].tree==1);
    stroke(Brush::Path,t,false,2);CHECK(w.Cells()[t].tree==0 && w.Cells()[t+2].cover==Cover::Path);
    stroke(Brush::Deck,e);CHECK(w.Cells()[e].deck && w.Distance(e)==0 && w.Floor(X(e),Z(e))>w.Ground(X(e),Z(e)));
    auto p=std::filesystem::path("generated/landscape_test/roundtrip.json");
    stroke(Brush::Grass,e);CHECK(w.Cells()[e].grass==GrassCover::Natural && w.Distance(e)==0);
    const int lawn=Id(30,25);CHECK(HasGrass(w.Cells()[lawn]));
    stroke(Brush::Grass,lawn,true,1);CHECK(!HasGrass(w.Cells()[lawn+1]) && HasGrass(w.Cells()[lawn+2]));
    CHECK(w.Undo() && HasGrass(w.Cells()[lawn+1]));CHECK(w.Redo() && !HasGrass(w.Cells()[lawn+1]));
    stroke(Brush::Grass,t,false,0,t+2);CHECK(w.Cells()[t].cover==Cover::Path && HasGrass(w.Cells()[t+1]));
    stroke(Brush::Road,t+2);stroke(Brush::Grass,t+2);CHECK(!HasGrass(w.Cells()[t+2]));
    stroke(Brush::Tree,lawn);stroke(Brush::Grass,lawn);CHECK(w.Cells()[lawn].tree && HasGrass(w.Cells()[lawn]));
    stroke(Brush::Deck,lawn);stroke(Brush::Grass,lawn);CHECK(!HasGrass(w.Cells()[lawn]));
    CHECK(Save(w,p));World loaded;CHECK(Load(loaded,p) && loaded.Cells()==w.Cells() && loaded.Limit()==16);
    std::ofstream(p)<<"{\"version\":1,\"side\":48,\"limit\":5,\"cells\":[[99999,2,0,0,0]]}";
    CHECK(!Load(loaded,p) && loaded.Cells()==w.Cells());
    std::ofstream(p)<<"{\"version\":2,\"side\":48,\"limit\":5,\"cells\":[[0,2,0,0,0,3]]}";
    CHECK(!Load(loaded,p) && loaded.Cells()==w.Cells());
    std::ofstream(p)<<"{\"version\":1,\"side\":48,\"limit\":5,\"cells\":[[0,4,0,2,0]]}";
    CHECK(Load(loaded,p) && loaded.Cells()[0].height==4 && loaded.Cells()[0].tree==2 && HasGrass(loaded.Cells()[0]));
    CHECK(w.Replace({},5));int a=Id(7,6),b=Id(7,16);
    stroke(Brush::Road,a,false,0,b);RoadTraffic traffic;bool moving=false;
    for(int k=0;k<250;++k){traffic.Step(w,.1f);for(auto& walker:traffic.People())if(walker.from>=0){
        CHECK(Road(w.Cells()[walker.from]) && Road(w.Cells()[walker.to]));moving|=walker.from!=a && walker.from!=b;
    }}CHECK(moving);
    stroke(Brush::Road,a,true,0,b);traffic.Step(w,.016f);for(auto& person:traffic.People())CHECK(person.from<0);
    Board pond{};for(int z=8;z<13;++z)for(int x=8;x<13;++x)pond[Id(x,z)].cover=Cover::River;
    pond[Id(10,13)].cover=Cover::Spring;CHECK(w.Replace(pond,5));
    std::array<WaterLook,count> looks{};for(int i=0;i<count;++i)looks[i]=SampleWaterLook(w,i);
    CHECK(looks[Id(10,10)].bank>1 && looks[Id(10,10)].stream==0);
    CHECK(looks[Id(10,13)].stream==1 && looks[Id(10,14)].bank<0);
    CHECK(looks[Id(9,8)].stream>0 && looks[Id(9,8)].stream<1);
    stroke(Brush::Spring,Id(10,13),true);CHECK(SampleWaterLook(w,Id(10,10)).bank<0);
    std::cout<<"PASS: board edges, height cap, strokes, water connectivity, tree size, deck, history, save rejection and traffic.\n";
}
