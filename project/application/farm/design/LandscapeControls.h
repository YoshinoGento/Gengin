#pragma once
#include "farm/design/LandscapeFile.h"
#include "io/Input.h"

namespace farm::land {
class Controls {
    static constexpr float eyeHeight=1.55f, speed=5.2f, sensitivity=.0028f;
    static constexpr char document[]="Settings/landscape/garden.json";
public:
    Vector3 eye{5,8,-3};float yaw=-.49f,tilt=.52f;
    Brush brush=Brush::Height;int radius=0,target=-1,message=0;bool flying=true,help=false;
    void Update(World& w,const WinApp& win,const Input& input,float dt){
        dt=std::clamp(dt,0.f,.10f);
        const bool active=GetForegroundWindow()==win.GetHwnd();
        if(!active){Finish(w);focused_=false;return;}
        const auto press=[&](unsigned key){return win.WindowKeyPressed(key);};
        const auto held=[&](unsigned key){return win.WindowKeyHeld(key);};
        const auto look=win.SampleFieldLookDelta();
        if(focused_){yaw=std::remainder(yaw+look.x*sensitivity,6.2831853f);tilt=std::clamp(tilt+look.y*sensitivity,-1.51f,1.51f);}
        focused_=true;
        messageTime_-=dt;if(messageTime_<=0)message=0;
        Brush next=brush;int size=radius;
        for(int n=0;n<int(Brush::Count);++n)if(press('1'+n))next=Brush(n);
        const int wheel=input.GetMouseWheelDelta();
        constexpr int tools=int(Brush::Count);
        if(wheel)next=Brush((int(next)+(wheel>0?tools-1:1))%tools);
        if(press(VK_OEM_4) || press('Q'))size=(size+2)%3;
        if(press(VK_OEM_6) || press('E'))size=(size+1)%3;
        if(next!=brush || size!=radius){Finish(w);brush=next;radius=size;}
        if(press(VK_PRIOR))w.SetLimit(w.Limit()+1);
        if(press(VK_NEXT))w.SetLimit(w.Limit()-1);
        if(press('H'))help=!help;
        if(press(VK_TAB)){Finish(w);flying=!flying;}
        if(press(VK_F7)){Finish(w);VisitDeck(w);}
        if(press('Z')){Finish(w);w.Undo();}
        if(press('Y')){Finish(w);w.Redo();}
        if(press(VK_F5)){Finish(w);Notify(Save(w,document)?1:3);}
        if(press(VK_F9)){Finish(w);Notify(Load(w,document)?2:3);}
        float f=float(held('W'))-held('S'),s=float(held('D'))-held('A');
        const float step=dt*speed*(held(VK_SHIFT)?2.f:1.f)/(std::max)(1.f,std::hypot(f,s));
        const float sy=std::sin(yaw),cy=std::cos(yaw);
        eye.x=std::clamp(eye.x+(s*cy+f*sy)*step,west+.05f,west+side*pitch-.05f);
        eye.z=std::clamp(eye.z+(f*cy-s*sy)*step,south+.05f,south+side*pitch-.05f);
        const float floor=w.Floor(eye.x,eye.z)+eyeHeight;
        eye.y=flying?std::clamp(eye.y+(int(held(VK_SPACE))-int(held(VK_CONTROL)))*dt*speed,floor,34.f):floor;
        target=w.Pick(eye,{sy*std::cos(tilt),-std::sin(tilt),cy*std::cos(tilt)});
        const auto left=win.ReadLeftDrag();const bool right=input.PushMouseButton(InputMouseButton::Right);
        if(!drag_ && (left.began || input.TriggerMouseButton(InputMouseButton::Right))){
            drag_=true;erase_=!left.began;w.Begin();
        }
        if(drag_){if(Inside(target))w.Paint(target,brush,radius,erase_);else w.BreakStroke();
            if(erase_?!right:!left.down)Finish(w);}
    }
    int Footprint() const{return brush==Brush::Tree || brush==Brush::Spring?0:radius;}
private:
    void Finish(World& w){w.End();drag_=false;}
    void Notify(int code){message=code;messageTime_=2.7f;}
    void VisitDeck(const World& w){
        if(visiting_){eye=back_;yaw=backYaw_;tilt=backTilt_;flying=backFlying_;visiting_=false;return;}
        int best=-1;float closest=1e10f;
        for(int i=0;i<count;++i)if(w.Cells()[i].deck){float d=std::hypot(X(i)-eye.x,Z(i)-eye.z);
            if(d<closest){closest=d;best=i;}}
        if(best<0){Notify(4);return;}
        back_=eye;backYaw_=yaw;backTilt_=tilt;backFlying_=flying;visiting_=true;flying=false;
        eye={X(best),w.Surface(best)+.14f+eyeHeight,Z(best)};tilt=.12f;
        int wet=-1;closest=1e10f;
        for(int i=0;i<count;++i)if(w.Distance(i)>=0 && !w.Cells()[i].deck){
            float d=std::hypot(X(i)-eye.x,Z(i)-eye.z);if(d<closest){closest=d;wet=i;}}
        if(wet>=0)yaw=std::atan2(X(wet)-eye.x,Z(wet)-eye.z);
    }
    Vector3 back_{};float backYaw_{},backTilt_{},messageTime_{};
    bool drag_{},erase_{},focused_{},visiting_{},backFlying_{};
};
}
