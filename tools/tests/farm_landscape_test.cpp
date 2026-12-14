#include "farm/design/LandscapeTraffic.h"
#include "farm/system/FarmScenerySystem.h"
#include "farm/design/LandscapeWaterLook.h"
#include "farm/design/LandscapeStart.h"
#include <iostream>
#define CHECK(x) do { if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
using namespace farm::land;
int main(){
    using Action=ExitLayout::Action;
    CHECK(ExitLayout::chooser.Hit({640,510}) && LandChoiceLayout::Hit({640,510})==-1);
    CHECK(ExitLayout::Select({500,404},false,false)==Action::Resume);
    CHECK(ExitLayout::Select({780,404},false,false)==Action::Leave);
    CHECK(ExitLayout::Select({640,404},false,false)==Action::Wait);
    CHECK(ExitLayout::Select({-1,-1},true,false)==Action::Leave);
    CHECK(ExitLayout::Select({-1,-1},false,true)==Action::Resume);
    World w;auto stroke=[&](Brush b,int i,bool erase=false,int r=0,int j=-1){
        w.Begin();w.Paint(i,b,r,erase);if(j>=0)w.Paint(j,b,r,erase);w.End();
    };
    for(auto b:{Brush::Path,Brush::Road})for(int r:{0,1,2}){
        w.StartEmpty();const auto c=b==Brush::Path?Cover::Path:Cover::Road;
        stroke(b,Id(10,10),false,r,Id(15,10));
        for(int z=0;z<side;++z)for(int x=0;x<side;++x)
            CHECK((w.Cells()[Id(x,z)].cover==c)==(x>=10-r && x<=15+r && z>=10-r && z<=10+r));
        stroke(b,Id(10,10),true,r,Id(15,10));CHECK(w.Cells()[Id(10,10)].cover!=c);
        CHECK(w.Undo() && w.Cells()[Id(10-r,10-r)].cover==c);
    }
    w.Reset();
    for(int i:{0,side-1,count-side,count-1}){stroke(Brush::Height,i,true);CHECK(w.Cells()[i].height==-1);}
    CHECK(w.Pick({X(0),18,Z(0)},{0,-1,0})==0);CHECK(Under(west-1,south)<0);
    w.SetLimit(100);for(int k=0;k<40;++k)stroke(Brush::Height,0);
    CHECK(w.Limit()==30 && w.Cells()[0].height==30);w.SetLimit(5);
    stroke(Brush::Height,0);CHECK(w.Cells()[0].height==30);
    for(int k=0;k<45;++k)stroke(Brush::Height,0,true);CHECK(w.Cells()[0].height==-10);
    CHECK(w.Undo() && w.Cells()[0].height==-9);CHECK(w.Redo() && w.Cells()[0].height==-10);
    CHECK(w.Pick({X(0),18,Z(0)},{0,-1,0})==0);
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
    CHECK(Load(loaded,p) && loaded.Cells()[0].height==2 && loaded.Cells()[0].tree==2 && HasGrass(loaded.Cells()[0]));
    CHECK(loaded.Surface(0)==baseY+2*rise && loaded.Surface(1)==baseY && loaded.Limit()==3);
    std::ofstream(p)<<R"({"version":2,"side":48,"limit":32,"cells":[[0,0,0,0,0,1],[1,32,0,0,0,2]]})";
    CHECK(Load(loaded,p) && loaded.Cells()[0].height==-2 && loaded.Cells()[1].height==30 && loaded.Limit()==30);
    CHECK(!HasGrass(loaded.Cells()[0]) && HasGrass(loaded.Cells()[1]));
    const auto rev=loaded.Revision();
    for(const char* bad:{"-11","31","-1.5","18446744073709551615"}){
        std::ofstream(p)<<R"({"version":3,"side":48,"limit":30,"cells":[[0,)"<<bad<<",0,0,0,0]]}";
        CHECK(!Load(loaded,p) && loaded.Revision()==rev);
    }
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
    CHECK(LandChoiceLayout::Hit({488,278})==0 && LandChoiceLayout::Hit({640,354})==1 && LandChoiceLayout::Hit({791,441})==2);
    CHECK(LandChoiceLayout::Hit({640,326})<0 && LandChoiceLayout::Hit({792,300})<0);
    GardenDocument missing(p/"not-a-slot");CHECK(missing.Open(w,LandStart::Saved)!=Notice::Loaded && missing.Choosing());
    const auto dir=p.parent_path()/("library-"+std::to_string(GetTickCount64())+"-"+std::to_string(GetCurrentProcessId()));
    const auto legacy=dir/"garden.json";
    {
        const FieldBounds field{0,8,3.6f,2.9f};
        FarmScenerySystem link(dir/"surroundings");
        Board edits{};edits.fill({30,Cover::Grass,3});
        const int middle=Under(0,8),outer=Id(2,46),future=Under(10,8);
        edits[middle]={-10,Cover::Spring,0,1};edits[outer]={-10,Cover::Spring};
        CHECK(w.Replace(edits,maxLevel) && Save(w,link.Library().Path(1),false,"庭"));
        CHECK(!link.View() && !link.Remembered() && link.Apply(1,field) && link.Remembered()==1);
        const auto* shown=link.View();
        CHECK(shown && shown->Cells()[middle]==BareGround() && shown->Distance(middle)<0);
        CHECK(std::abs(shown->Floor(0,8)-baseY)<1e-5f);
        CHECK(shown->Distance(outer)==0 && shown->Cells()[outer]==edits[outer]);
        CHECK(shown->Cells()[Under(0,-2)].tree==0 && shown->Cells()[Under(0,-2)].height<30);
        CHECK(shown->Cells()[future].height==30);
        const auto projectionRevision=shown->Revision();
        link.Refit(field);CHECK(shown->Revision()==projectionRevision);
        link.Refit({0,8,10,5});CHECK(shown->Cells()[future]==BareGround());
        link.Refit(field);CHECK(shown->Cells()[future].height==30);
        std::ofstream(link.Library().Path(2))<<"{}";
        CHECK(!link.Apply(2,field) && link.Remembered()==1 && link.View()==shown && shown->Cells()[outer]==edits[outer]);
        FarmScenerySystem fresh(dir/"surroundings");
        CHECK(fresh.Remembered()==1 && fresh.Apply(1,field,false) && fresh.View()->Cells()==shown->Cells());
        CHECK(fresh.Clear() && !fresh.View() && !fresh.Remembered());
        CHECK(Load(w,link.Library().Path(1)) && w.Cells()==edits);
    }
    GardenDocument doc(legacy);CHECK(doc.Choosing() && doc.Browse()==Notice::MissingGarden);
    CHECK(doc.Open(w,LandStart::Scenic)==Notice::None && !doc.Choosing());
    const auto scenic=w.Cells();CHECK(Save(w,legacy));
    CHECK(doc.Open(w,LandStart::Empty)==Notice::None && w.Limit()==30 && !w.Undo());
    for(int i=0;i<count;++i){
        const auto& c=w.Cells()[i];
        CHECK(w.Surface(i)==baseY && c.cover==Cover::Grass && !HasGrass(c) && !c.tree && !c.deck && w.Distance(i)<0);
    }
    const std::string gardenName="月の川 / 段々畑";
    CHECK(!ValidGardenName("") && !ValidGardenName("　 ") && !ValidGardenName(std::string(65,'a')) && !ValidGardenName("\xff"));
    CHECK(doc.Store(w,false,gardenName)==Notice::Saved && doc.ActiveSlot()==1 && Load(loaded,legacy) && loaded.Cells()==scenic);
    for(int k=0;k<10;++k)stroke(Brush::Height,1,true);
    for(int k=0;k<30;++k)stroke(Brush::Height,2);
    stroke(Brush::Spring,0);stroke(Brush::River,1);stroke(Brush::River,2);
    CHECK(w.Distance(0)==0 && w.Distance(1)==1 && w.Distance(2)<0);
    stroke(Brush::Tree,10);stroke(Brush::Grass,11);w.SetLimit(12);
    CHECK(doc.Store(w,true,gardenName)==Notice::Saved && doc.ActiveSlot()==2);
    CHECK(doc.Store(w,false,"\n")==Notice::FileError && doc.Name()==gardenName);
    CHECK(doc.Store(w,false,"橋のある庭")==Notice::Saved && doc.ActiveSlot()==2);
    GardenDocument reopened(legacy);CHECK(reopened.Open(loaded,LandStart::Saved)==Notice::None && reopened.Choosing());
    CHECK(reopened.Entries().size()==3 && reopened.Entries()[0].slot==2);
    CHECK(reopened.Entries()[0].name=="橋のある庭");
    for(const auto& row:reopened.Entries())if(row.slot==1)CHECK(row.name==gardenName);
    CHECK(reopened.Select(loaded,0)==Notice::Loaded && !reopened.Choosing());
    CHECK(loaded.Cells()==w.Cells() && loaded.Limit()==12 && loaded.Distance(1)==1);
    CHECK(loaded.Cells()[1].height==-10 && loaded.Cells()[2].height==30);
    CHECK(reopened.Name()=="橋のある庭" && reopened.Store(loaded)==Notice::Saved && reopened.ActiveSlot()==2);
    CHECK(Load(loaded,dir/"garden-01.json") && loaded.Cells()[1]==BareGround());
    loaded.SetLimit(4);
    CHECK(reopened.Browse()==Notice::None && reopened.Select(loaded,0)==Notice::ConfirmLoad);
    reopened.CloseList();CHECK(loaded.Limit()==4);
    CHECK(reopened.Browse()==Notice::None && reopened.Select(loaded,0)==Notice::ConfirmLoad);
    CHECK(reopened.Select(loaded,0)==Notice::Loaded && loaded.Limit()==12);
    std::ofstream(dir/"garden-03.json")<<"broken";
    CHECK(reopened.Browse()==Notice::None);const auto beforeLoad=loaded.Cells();
    const auto& entries=reopened.Entries();
    const auto broken=std::find_if(entries.begin(),entries.end(),[](const auto& row){return row.slot==3;});
    CHECK(broken!=entries.end() && reopened.Select(loaded,size_t(broken-entries.begin()))==Notice::FileError);
    CHECK(loaded.Cells()==beforeLoad && reopened.ActiveSlot()==2 && reopened.Browsing());
    const auto old=std::find_if(entries.begin(),entries.end(),[](const auto& row){return row.slot==0;});
    CHECK(old!=entries.end() && reopened.Select(loaded,size_t(old-entries.begin()))==Notice::Loaded && loaded.Cells()==scenic);
    CHECK(!Save(w,legacy,false) && Load(loaded,legacy) && loaded.Cells()==scenic);
    GardenLibrary library(legacy);
    for(int slot=4;slot<=GardenLibrary::maxSlots;++slot)std::ofstream(library.Path(slot))<<"{}";
    std::ofstream(dir/"notes.json")<<"{}";std::ofstream(dir/"garden-01.json.tmp")<<"{}";
    CHECK(reopened.Store(loaded,true)==Notice::LibraryFull && reopened.ActiveSlot()==0);
    CHECK(reopened.Browse()==Notice::None && reopened.Entries().size()==100);
    CHECK(LibraryLayout::LastPage(0)==0 && LibraryLayout::LastPage(5)==0 && LibraryLayout::LastPage(6)==1 &&
          LibraryLayout::LastPage(reopened.Entries().size())==19);
    const auto shaped=w.Cells();stroke(Brush::Clear,0,false,2);
    CHECK(w.Cells()[0]==BareGround() && w.Cells()[1]==BareGround(-10) && w.Cells()[2]==BareGround(30) && w.Distance(1)<0);
    CHECK(w.Undo() && w.Cells()==shaped && w.Distance(1)==1);
    stroke(Brush::Clear,1,true,0,2);CHECK(w.Cells()[1]==BareGround() && w.Cells()[2]==BareGround());
    CHECK(w.Undo() && w.Cells()==shaped);
    w.StartEmpty();
    const int lip=Id(12,12),pool=lip+1,tail=pool+1;
    for(int k=0;k<6;++k)stroke(Brush::Height,pool,true,0,tail);
    CHECK(w.Cells()[pool].cover==Cover::Trench && w.Distance(tail)<0);
    CHECK(w.Ground(X(pool),Z(pool)+pitch*.24f)==w.Land(pool));
    CHECK(w.Ground(X(pool),Z(pool)+pitch*.48f)>w.Land(pool));
    stroke(Brush::Spring,lip);CHECK(w.Distance(tail)==2 && w.Distance(pool+side)<0);
    CHECK(w.DropsTo(lip,pool) && !w.DropsTo(pool,tail) && !w.DropsTo(pool,lip));
    CHECK(w.WaterY(pool)==w.WaterY(tail) && w.WaterY(lip)>w.WaterY(pool));
    CHECK(w.WaterY(pool)-w.Land(pool)>1.f && w.WaterY(pool)<w.Surface(pool+side));
    CHECK(w.Corner(13,12)>w.WaterY(lip) && w.Corner(13,13)>w.WaterY(lip));
    // A low spill bank limits the whole pool without allowing water to paint the field.
    stroke(Brush::Height,tail+side,true);stroke(Brush::Clear,tail+side);
    CHECK(w.WaterY(pool)<w.Surface(tail+side) && w.Distance(tail+side)<0);
    stroke(Brush::Deck,tail);CHECK(w.Floor(X(tail),Z(tail))>w.WaterY(tail));
    CHECK(Save(w,p) && Load(loaded,p) && loaded.WaterY(pool)==w.WaterY(pool) && loaded.Cells()==w.Cells());
    stroke(Brush::Spring,lip,true);CHECK(!w.DropsTo(lip,pool) && w.Distance(pool)<0);
    CHECK(w.Undo() && w.DropsTo(lip,pool));CHECK(w.Redo() && w.Distance(tail)<0);
    for(int d=0;d<4;++d){
        Board steps{};steps.fill(BareGround());
        const int src=Id(20,20),dst=Neighbour(src,d);
        steps[src]={4,Cover::Spring};steps[dst]={-4,Cover::River};
        CHECK(w.Replace(steps,maxLevel) && w.DropsTo(src,dst));
        const float mx=(X(src)+X(dst))*.5f,mz=(Z(src)+Z(dst))*.5f;
        const float nx=(X(dst)-X(src))/pitch,nz=(Z(dst)-Z(src))/pitch;
        for(int sample:{-4,0,4}){
            const float across=sample*.05f*pitch;
            CHECK(std::abs(w.Ground(mx-nz*across,mz+nx*across)-w.Land(dst))<1e-4f);
        }
        for(float sign:{-1.f,1.f}){
            const float x=mx-nz*sign*pitch*.5f,z=mz+nx*sign*pitch*.5f;
            CHECK(w.Ground(x,z)>w.WaterY(src));
        }
        for(int k=0;k<4;++k){
            int j=Neighbour(src,k);if(j==dst)continue;
            const float dx=(X(j)-X(src))*.5f,dz=(Z(j)-Z(src))*.5f;
            for(float offset:{-.98f,-.5f,0.f,.5f,.98f})
                CHECK(w.Ground(X(src)+dx-offset*dz,Z(src)+dz+offset*dx)>w.WaterY(src));
        }
    }
    Board bend{};bend.fill(BareGround());const int a0=Id(10,10),a1=a0+1,a2=a1+side;
    bend[a0]={2,Cover::Spring};bend[a1]={1,Cover::River};bend[a2]={0,Cover::River};
    CHECK(w.Replace(bend,maxLevel) && !w.HasFall(a0,a1) && !w.HasFall(a1,a2));
    CHECK(w.WaterCorner(11,11,a0)==w.WaterCorner(11,11,a1) && w.WaterCorner(11,11,a1)==w.WaterCorner(11,11,a2));
    bend[a2].height=-8;CHECK(w.Replace(bend,maxLevel) && w.HasFall(a1,a2));
    CHECK(w.WaterCorner(11,11,a1)>w.WaterCorner(11,11,a2));
    std::cout<<"PASS: terrain, guarded saves, flat trench floor, downhill supply, pool depth, waterfall edges, dry undo/redo, deck clearance and traffic.\n";
}
