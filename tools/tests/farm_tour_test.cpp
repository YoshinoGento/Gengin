#include "farm/system/FarmTourSystem.h"
#include "farm/system/FarmTourFootfalls.h"
#include "farm/system/FarmTourTalk.h"
#include "3d/Camera.h"
#include <cassert>
#include <iostream>

namespace {
bool NearIdentity(const Matrix4x4& m, float tolerance) {
    for (int r=0;r<4;++r) for (int c=0;c<4;++c)
        if (!(std::abs(m.m[r][c]-(r==c ? 1.f : 0.f)) <= tolerance)) return false;
    return true;
}

void TestFootContacts() {
    using namespace farm::tour;
    using Step=Visit::StepSound;
    for(int fps : {30,60,120}) {
        Visit v; v.Enter({}); v.pose.rotation={};
        Footfalls feet;
        float peak=0;
        int contacts=0;
        const auto start=v.pose.position;
        for(int i=0;i<fps;++i) {
            v.Move(0,0,0,0,0,false,1.f/fps,i==0 || i==fps/4);
            peak=(std::max)(peak,v.altitude);
            assert(v.pose.position.x==start.x && v.pose.position.z==start.z);
            assert(!v.Airborne() || v.Contact()==Step::None);
            if(v.Contact()!=Step::None) {
                ++contacts; assert(v.JustLanded() && v.Contact()==Step::Earth);
                feet.Emit(v,false);
            }
        }
        assert(std::abs(peak-Visit::jumpPeak)<.004f && contacts==1 && v.altitude==0);
        assert(feet.Read().size()==8 && feet.Read().front().kind==farm::FieldGrain::Dust);
        for(int i=0;i<fps;++i) feet.Update(1.f/fps);
        assert(feet.Read().empty());
    }
    RiverFootprint river;
    assert(river.Append({-16,18},{-14,18}) && river.Append({-16,14},{-14,14}));
    for(bool clear : {false,true}) {
        Visit v; v.Enter({},river); v.pose.position={-17,0,16}; v.pose.rotation={};
        for(int i=0;i<60 && !v.JustLanded();++i) {
            v.Move(1,0,0,0,0,clear,1.f/60,i==0);
            if(v.Airborne()) assert(v.Contact()==Step::None);
        }
        assert(v.JustLanded() && v.Contact()==(clear?Step::Earth:Step::Water));
        Footfalls feet; feet.Emit(v,false);
        if(!clear) {
            assert(feet.Read().size()==15 && feet.Read().front().kind==farm::FieldGrain::FootSheet);
            assert(v.WaterWaves()[0].w==1.f);
            for(int i=0;i<100;++i) { v.Move(0,0,0,0,0,false,1.f/60); feet.Update(1.f/60); }
            assert(feet.Read().empty() && v.WaterWaves()[0].w==0);
            for(int i=0;i<60;++i) v.Move(1,0,0,0,0,false,1.f/60);
            assert(v.pose.position.x>-14 && !river.Contains(v.pose.position.x,v.pose.position.z));
        }
    }
    Visit v; v.Enter({}); v.pose.position={pierX,0,pierEnd-.05f};
    for(int i=0;i<41;i++) v.Move(0,0,0,0,0,false,1.f/60,i==0);
    assert(v.JustLanded() && v.Contact()==Step::Timber);
    Footfalls feet; feet.Emit(v,false); assert(feet.Read().empty());
    v.Enter({}); v.pose.position={-13.1f,0,10}; v.pose.rotation={};
    for(int i=0;i<41;++i) v.Move(1,0,0,0,0,false,1.f/60,i==0);
    assert(v.JustLanded() && v.Contact()==Step::Water);
    for(int i=0;i<50;++i) v.Move(1,0,0,0,0,false,1.f/60);
    assert(PondRadius(v.pose.position.x,10)>=.77f && v.pose.position.x<-9);
    for(int i=0;i<75;++i) v.Move(-1,0,0,0,0,false,1.f/60);
    assert(Walkable(v.pose.position.x,10));
    v.Enter({}); v.pose.position={0,0,16}; v.pose.rotation={};
    for(int i=0;i<25;++i) v.Move(1,0,0,0,0,false,1.f/60);
    const auto stopped=v.GrassTrail()[0];
    assert(stopped.w==1);
    for(int i=0;i<600;++i) v.Move(0,0,0,4,0,false,1.f/60);
    assert(v.GrassTrail()[0].w==1 && v.GrassTrail()[0].x==stopped.x && v.GrassTrail()[0].y==stopped.y);
    for(int i=0;i<27;++i) v.Move(1,0,0,0,0,false,1.f/60);
    const auto hasPrint=[&] {
        for(const auto& s:v.GrassTrail())
            if(s.w>.01f && std::hypot(stopped.x-s.x,stopped.y-s.y)<.23f) return true;
        return false;
    };
    assert(hasPrint());
    for(int i=0;i<540;++i) v.Move(0,0,0,0,0,false,1.f/60);
    assert(!hasPrint() && v.GrassTrail()[0].w==1);
    v.Move(0,0,0,0,0,false,.03f,true); v.ToggleFlight();
    v.Move(0,0,1,0,0,false,.05f,true);
    assert(!v.Airborne() && v.flying && v.altitude>2.4f && v.Contact()==Step::None);
    std::cout<<"PASS: jump at 30/60/120 Hz, wet landing vs dry crossing, timber, dust, grass release and flight\n";
}
bool LookWithoutTravel() {
    using namespace farm::tour;
    Visit visit; visit.Enter({});
    Camera camera;
    float maxEyeError=0;
    bool roundTrips=true;
    for (bool fly : {false,true}) {
        if (fly) visit.ToggleFlight();
        visit.Move(0,0,0,0,0,false,1.f/60);
        const auto eye=visit.pose.position;
        for (int i=0;i<360;++i) {
            visit.Move(0,0,0,11.f,i%120<60 ? 13.f : -13.f,false,1.f/60);
            const auto& p=visit.pose.position;
            if (p.x!=eye.x || p.y!=eye.y || p.z!=eye.z) return false;
            camera.SetTranslate(p); camera.SetRotate(visit.pose.rotation); camera.Update();
            const auto& world=camera.GetWorldMatrix();
            const auto& view=camera.GetViewMatrix();
            const auto localEye=MatrixMath::Transform(p,view);
            maxEyeError=(std::max)(maxEyeError,MatrixMath::Length(localEye));
            roundTrips &= NearIdentity(MatrixMath::Multiply(world,view),2e-5f) &&
                NearIdentity(MatrixMath::Multiply(view,world),2e-5f);
        }
    }
    std::cout<<"Stationary eye, ground and flight: max view-space displacement "<<maxEyeError<<" m\n";
    if (!(maxEyeError<=2e-5f && roundTrips)) return false;
    const Matrix4x4 projective{{{2,1,-1,.25f},{.2f,3,1,-.3f},{1,-.5f,4,.1f},{5,-7,3,1}}};
    const auto inverse=MatrixMath::Inverse(projective);
    return NearIdentity(MatrixMath::Multiply(projective,inverse),2e-5f) &&
        NearIdentity(MatrixMath::Multiply(inverse,projective),2e-5f);
}
}

int main() {
    TestFootContacts();
    if (!LookWithoutTravel()) return 1;
    using namespace farm::tour;
    {
        RiverFootprint river;
        assert(!river.Contains(-15,16));
        assert(river.Append({-16,18},{-14,18}) && river.Append({-16,14},{-14,14}));
        assert(river.Contains(-15,16) && !river.Contains(-16.1f,16));
        Visit visitor; visitor.Enter({},river);
        visitor.pose.position={-15,0,12}; visitor.pose.rotation={};
        bool waded=false;
        Footfalls feet;
        for(int i=0;i<62;++i) {
            visitor.Move(0,1,0,0,0,false,1.f/60);
            if(visitor.Contact()==Visit::StepSound::Water) {
                assert(!visitor.Airborne() && !visitor.JustLanded() && visitor.WaterWaves()[0].w<.5f);
                feet.Clear(); feet.Emit(visitor,false); assert(feet.Read().size()==4);
                waded=true;
            }
        }
        assert(waded && river.Contains(visitor.pose.position.x,visitor.pose.position.z));
        visitor.ToggleFlight();
        for(int i=0;i<32;++i) visitor.Move(0,1,0,0,0,false,1.f/60);
        assert(river.Contains(visitor.pose.position.x,visitor.pose.position.z));
        visitor.ToggleFlight();
        for(int i=0;i<180;++i) visitor.Move(0,0,0,0,0,false,1.f/60);
        assert(!visitor.flying && !river.Contains(visitor.pose.position.x,visitor.pose.position.z));
        visitor.Enter({}); visitor.pose.position={-15,0,12}; visitor.pose.rotation={};
        for(int i=0;i<70;++i) visitor.Move(0,1,0,0,0,false,1.f/60);
        assert(river.Contains(visitor.pose.position.x,visitor.pose.position.z));
        std::cout<<"PASS: walked into stream without jumping; flight landing still chooses a dry bank\n";
    }
    {
        Visit v; v.Enter({});
        using Step=Visit::StepSound;
        const auto walk=[&](float side,float forward) {
            v.Move(side,forward,0,0,0,false,1.f/60);
            const auto cue=v.TakeStep();
            assert(v.TakeStep()==Step::None);
            return cue;
        };
        v.pose.rotation={};
        while(v.pose.position.x>pierX+.03f) walk(-1,0);
        bool dirt=false, wood=false;
        for(int i=0;i<220;++i) {
            const auto before=v.pose.position;
            const auto cue=walk(0,1);
            const auto& p=v.pose.position;
            dirt|=cue==Step::Earth;
            wood|=cue==Step::Timber;
            if(OnPier(p.x,p.z) && !OnPier(before.x,before.z)) assert(cue==Step::Timber);
            if(p.z==before.z) assert(cue==Step::None);
            assert(std::abs(p.y-before.y)<.03f);
        }
        assert(dirt && wood && v.pose.position.z>pierEnd-.06f && v.pose.position.z<=pierEnd);
        assert(std::abs(v.pose.position.y-groundY-pierRise-eyeHeight)<.0001f);
        for(int i=0;i<60;++i) assert(walk(0,0)==Step::None);
        const float z=v.pose.position.z;
        for(int i=0;i<65;++i) walk(1,0);
        assert(OnPier(v.pose.position.x,z) && !Walkable(v.pose.position.x+.07f,z));
        assert(walk(1,0)==Step::None);
        for(int i=0;i<85;++i) {
            const auto before=v.pose.position;
            const auto cue=walk(0,-1);
            if(OnPier(before.x,before.z) && !OnPier(v.pose.position.x,v.pose.position.z)) assert(cue==Step::Earth);
        }
        assert(v.pose.position.z<pierStart);
        v.ToggleFlight();
        for(int i=0;i<75;++i) assert(walk(0,1)==Step::None);
        v.ToggleFlight();
        for(int i=0;i<180;++i) assert(walk(0,0)==Step::None);
        assert(!v.flying && OnPier(v.pose.position.x,v.pose.position.z));
        std::cout<<"PASS: walked farm to pier, ramp, both surface cues, water edges, idle, airborne and landing\n";
    }
    Traffic traffic;
    std::array<int,Traffic::capacity> previous{};
    std::array<bool,3> costumes{};
    int departures=0, maxCount=0;
    for(int tick=0;tick<36000;++tick) {
        if(tick==4000) traffic.ChangeRoad();
        traffic.Step(1.f/60);
        int count=0;
        for(size_t i=0;i<previous.size();++i) {
            const auto& p=traffic.People()[i];
            if(previous[i] && !p.sign) ++departures;
            previous[i]=p.sign;
            if(!p.sign) continue;
            ++count;
            assert(p.z>=south && p.z<=north && p.costume<costumes.size());
            costumes[p.costume]=true;
            for(size_t j=0;j<i;++j) {
                const auto& other=traffic.People()[j];
                if(other.sign==p.sign) assert(std::abs(other.z-p.z)>4.9f);
            }
        }
        maxCount=(std::max)(count,maxCount);
    }
    assert(departures>10 && maxCount==Traffic::capacity);
    assert(costumes[0] && costumes[1] && costumes[2]);
    {
        Traffic local; local.Step(.01f);
        Matrix4x4 vp{}; vp.m[0][0]=.025f;vp.m[1][1]=.1f;vp.m[3][3]=1;vp.m[3][2]=.5f;
        const Vector3 eye{8,1.5f,4};
        RoadTalk talk; talk.Start(72);
        assert(RoadTalk::Gain(0)==1 && RoadTalk::Gain(3)==1 && RoadTalk::Gain(13)==0 && RoadTalk::Gain(50)==0);
        assert(RoadTalk::Gain(4)>RoadTalk::Gain(8) && RoadTalk::Gain(8)>RoadTalk::Gain(12));
        assert(RoadTalk::Gain(NAN)==0);
        std::array<int,3> last{-1,-1,-1};
        unsigned voiced=0;
        std::optional<unsigned> active;
        int frames=0;
        for(int i=0;i<36000;++i) {
            auto bubble=talk.Step(local,eye,vp,1.f/60);
            if(!bubble) {
                if(active) assert(frames/60.f>=clips[*active].seconds);
                active.reset(); frames=0; continue;
            }
            ++frames;
            assert(bubble->gain>0 && bubble->gain<=1);
            assert(bubble->line<12 && bubble->tip.x>=RoadTalk::width*.5f);
            if(active) assert(*active==bubble->line);
            else {
                const unsigned group=bubble->line/RoadTalk::linesPerCostume;
                assert(last[group]!=static_cast<int>(bubble->line));
                last[group]=static_cast<int>(bubble->line);++voiced;
            }
            active=bubble->line;
        }
        assert(voiced>70 && voiced<135);
        for(int i=0;i<600;++i) assert(!talk.Step(local,{8,30,4},vp,1.f/60));
        vp.m[3][3]=-1;
        assert(!RoadTalk::Project(eye,vp));
        std::cout<<"PASS: "<<voiced<<" distinct talk windows; adjacent lines, distance and behind-camera guards\n";
    }
    for(unsigned r=0;r<2;++r) for(size_t i=0;i<roads[r].size();++i) {
        const auto at=RoadAt(r,float(south)+float(i)*step);
        assert(std::abs(at.x-roads[r][i])<.0001f && std::isfinite(at.yaw));
    }
    Visit visit; visit.Enter({{1,2,3},{.2f,.3f,0}});
    {
        farm::land::World garden;
        farm::land::Board tiles{};
        const int deck=farm::land::Under(-9,10);
        tiles[deck]={4,farm::land::Cover::Spring,0,1};
        assert(garden.Replace(tiles,30));
        Visit walker;walker.Enter({});
        walker.pose.position={farm::land::X(deck),0,farm::land::Z(deck)};
        walker.Move(0,0,0,0,0,false,.016f,true,&garden);
        for(int i=0;i<45;++i)walker.Move(0,0,0,0,0,false,.016f,false,&garden);
        assert(!walker.Airborne() && std::abs(walker.pose.position.y-garden.DeckY(deck)-eyeHeight)<.001f);
        walker.pose.position={-13,0,22};walker.pose.rotation={};
        walker.Move(1,0,0,0,0,false,.08f,false,&garden);
        assert(walker.pose.position.x>-13); // no invisible trunk from the original landscape
    }
    visit.ToggleFlight();
    for(int i=0;i<3000;++i) visit.Move(1,1,1,0,0,true,1.f/60);
    assert(visit.altitude==30 && visit.pose.position.x<=48 && visit.pose.position.z<=north-2);
    assert(visit.saved.position.x==1 && visit.saved.position.z==3);
    visit.pose.position={-9,TerrainHeight(-9,10)+eyeHeight+visit.altitude,10}; visit.ToggleFlight();
    for(int i=0;i<300;i++) visit.Move(0,0,0,0,0,false,1.f/60);
    const auto bank=visit.pose.position;
    assert(!visit.flying && visit.altitude==0 && Walkable(bank.x,bank.z));
    assert(std::hypot(bank.x+9,bank.z-10)<3 && std::abs(bank.y-FootingHeight(bank.x,bank.z)-eyeHeight)<.001f);
    visit.ToggleFlight(); visit.Move(0,0,1,0,0,false,.05f);
    visit.ToggleFlight(); visit.ToggleFlight(); // cancel automatic landing
    visit.Move(0,0,0,0,0,false,.05f); assert(visit.flying && visit.altitude>2.4f);
    for(int i=0;i<120;i++) visit.Move(0,0,-1,0,0,false,1.f/60);
    assert(!visit.flying && visit.pose.position.x==bank.x && visit.pose.position.z==bank.z);
    visit.ToggleFlight(); visit.pose.position={-13,4,22};
    for(int i=0;i<120;i++) visit.Move(0,0,-1,0,0,false,1.f/60);
    assert(!visit.flying && Walkable(visit.pose.position.x,visit.pose.position.z));
    for(int j=0;j<8;++j) {
        visit.ChangeTime();
        for(int i=0;i<180;++i) visit.Move(0,0,0,0,0,false,1.f/60);
        if(j%4==1) assert(std::sin(visit.angle)<-.7f);
    }
    std::cout<<"PASS: 600 simulated seconds, "<<departures<<" departures, peak "<<maxCount
             <<", three costumes, lane spacing, both roads, flight bounds, pond and lighting cycle\n";
}
