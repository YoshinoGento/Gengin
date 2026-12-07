#include "farm/system/FarmTourSystem.h"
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
    if (!LookWithoutTravel()) return 1;
    using namespace farm::tour;
    {
        RiverFootprint river;
        assert(!river.Contains(-15,16));
        assert(river.Append({-16,18},{-14,18}) && river.Append({-16,14},{-14,14}));
        assert(river.Contains(-15,16) && !river.Contains(-16.1f,16));
        Visit visitor; visitor.Enter({},river);
        visitor.pose.position={-15,0,12}; visitor.pose.rotation={};
        for(int i=0;i<100;++i) visitor.Move(0,1,0,0,0,false,1.f/60);
        assert(visitor.pose.position.z>13.9f && visitor.pose.position.z<14);
        visitor.ToggleFlight();
        for(int i=0;i<32;++i) visitor.Move(0,1,0,0,0,false,1.f/60);
        assert(river.Contains(visitor.pose.position.x,visitor.pose.position.z));
        visitor.ToggleFlight();
        for(int i=0;i<180;++i) visitor.Move(0,0,0,0,0,false,1.f/60);
        assert(!visitor.flying && !river.Contains(visitor.pose.position.x,visitor.pose.position.z));
        visitor.Enter({}); visitor.pose.position={-15,0,12}; visitor.pose.rotation={};
        for(int i=0;i<70;++i) visitor.Move(0,1,0,0,0,false,1.f/60);
        assert(river.Contains(visitor.pose.position.x,visitor.pose.position.z));
        std::cout<<"PASS: trial river blocks walking, landing selects bank; normal visit has no barrier\n";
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
