#pragma once
#include "farm/design/LandscapeStart.h"
#include "io/Input.h"
#include "scene/SceneViewportInput.h"

namespace farm::land {
enum class RecordRequest { None, Save, SaveCopy, Browse };
class Controls {
    static constexpr float eyeHeight=1.55f, speed=5.2f, sensitivity=.0028f;
public:
    Vector3 eye{5,8,-3};float yaw=-.49f,tilt=.52f;
    Brush brush=Brush::Height;int radius=0,target=-1;Notice message=Notice::None;bool flying=true,help=false;
    bool ChoosingLand() const{return document_.Choosing();}
    bool InExitMenu() const{return exitMenu_;}
    bool UsesMouseLook() const{return !ChoosingLand() && !document_.Browsing() && !exitMenu_;}
    const GardenDocument& Document() const{return document_;}
    RecordRequest TakeRecordRequest(){return std::exchange(record_,RecordRequest::None);}
    void AcceptName(const World& w,bool copy,const std::string& name){Notify(document_.Store(w,copy,name));}
    Notice SelectRecord(World& w,size_t index){
        Notify(document_.Select(w,index));if(message==Notice::Loaded)visiting_=false;
        return message;
    }
    void CloseRecords(){document_.CloseList();focused_=false;if(message==Notice::ConfirmLoad)message=Notice::None;}
    void Update(World& w,const WinApp& win,const Input& input,float dt,const scene::ViewportPointerInput* viewport=nullptr){
        dt=std::clamp(dt,0.f,.10f);
        const bool active=GetForegroundWindow()==win.GetHwnd() && (!viewport || viewport->focused);
        if(!active){Finish(w);focused_=false;CancelConfirmation();return;}
        const auto press=[&](unsigned key){return win.WindowKeyPressed(key);};
        const auto held=[&](unsigned key){return win.WindowKeyHeld(key);};
        if(!document_.Browsing()){messageTime_-=dt;if(messageTime_<=0)message=Notice::None;}
        const auto& click=win.ReadLeftDrag();
        Vector2 pointer{-1,-1};
        if(viewport){
            if(viewport->valid && viewport->pressed && viewport->sourceResolution.x>0 && viewport->sourceResolution.y>0)
                pointer={viewport->position.x*LandChoiceLayout::canvasWidth/viewport->sourceResolution.x,
                         viewport->position.y*LandChoiceLayout::canvasHeight/viewport->sourceResolution.y};
        }else if(click.began && win.GetClientWidth() && win.GetClientHeight())
            pointer={float(click.press.x)*LandChoiceLayout::canvasWidth/win.GetClientWidth(),
                     float(click.press.y)*LandChoiceLayout::canvasHeight/win.GetClientHeight()};
        if(document_.Browsing())return;
        if(ChoosingLand()){
            if(press(VK_ESCAPE) || ExitLayout::chooser.Hit(pointer)){requestTitle_=true;return;}
            int choice=-1;
            for(int i=0;i<int(LandChoiceLayout::choices.size());++i)if(press('1'+i))choice=i;
            if(press(VK_F9))choice=2;
            if(viewport?viewport->pressed:click.began)choice=LandChoiceLayout::Hit(pointer);
            if(choice==2)Browse();
            else if(choice>=0)Notify(document_.Open(w,LandChoiceLayout::choices[choice]));
            return;
        }
        const bool middle=input.TriggerMouseButton(InputMouseButton::Middle);
        if(exitMenu_){
            const auto action=ExitLayout::Select(pointer,press(VK_ESCAPE),middle);
            if(action==ExitLayout::Action::Leave)requestTitle_=true;
            else if(action==ExitLayout::Action::Resume)exitMenu_=false;
            return;
        }
        if(press(VK_ESCAPE) || middle){
            Finish(w);CancelConfirmation();focused_=false;exitMenu_=true;return;
        }
        const auto look=win.SampleFieldLookDelta();
        if(focused_){yaw=std::remainder(yaw+look.x*sensitivity,6.2831853f);tilt=std::clamp(tilt+look.y*sensitivity,-1.51f,1.51f);}
        focused_=true;
        Brush next=brush;int size=radius;
        for(int n=0;n<int(Brush::Count);++n)if(press('0'+(n+1)%10))next=Brush(n);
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
        if(press(VK_F5)){Finish(w);focused_=false;record_=held(VK_SHIFT)?RecordRequest::SaveCopy:RecordRequest::Save;return;}
        if(press(VK_F9)){Finish(w);Browse();return;}
        float f=float(held('W'))-held('S'),s=float(held('D'))-held('A');
        const float step=dt*speed*(held(VK_SHIFT)?2.f:1.f)/(std::max)(1.f,std::hypot(f,s));
        const float sy=std::sin(yaw),cy=std::cos(yaw);
        eye.x=std::clamp(eye.x+(s*cy+f*sy)*step,west+.05f,west+side*pitch-.05f);
        eye.z=std::clamp(eye.z+(f*cy-s*sy)*step,south+.05f,south+side*pitch-.05f);
        const float floor=w.Floor(eye.x,eye.z)+eyeHeight;
        eye.y=flying?std::clamp(eye.y+(int(held(VK_SPACE))-int(held(VK_CONTROL)))*dt*speed,floor,34.f):floor;
        target=w.Pick(eye,{sy*std::cos(tilt),-std::sin(tilt),cy*std::cos(tilt)});
        const auto left=win.ReadLeftDrag();const bool right=input.PushMouseButton(InputMouseButton::Right);
        if(!drag_ && (!viewport || viewport->valid) && (left.began || input.TriggerMouseButton(InputMouseButton::Right))){
            drag_=true;erase_=!left.began;w.Begin();
        }
        if(drag_){CancelConfirmation();if(Inside(target))w.Paint(target,brush,radius,erase_);else w.BreakStroke();
            if(erase_?!right:!left.down)Finish(w);}
    }
    int Footprint() const{return brush==Brush::Tree || brush==Brush::Spring?0:radius;}
    bool TakeTitleRequest(){return std::exchange(requestTitle_,false);}
private:
    void Browse(){
        focused_=false;Notify(document_.Browse());
        if(message==Notice::None)record_=RecordRequest::Browse;
        else document_.CloseList();
    }
    void Finish(World& w){w.End();drag_=false;}
    void Notify(Notice code){message=code;messageTime_=2.7f;}
    void CancelConfirmation(){document_.CancelLoad();if(message==Notice::ConfirmLoad)message=Notice::None;}
    void VisitDeck(const World& w){
        if(visiting_){eye=back_;yaw=backYaw_;tilt=backTilt_;flying=backFlying_;visiting_=false;return;}
        int best=-1;float closest=1e10f;
        for(int i=0;i<count;++i)if(w.Cells()[i].deck){float d=std::hypot(X(i)-eye.x,Z(i)-eye.z);
            if(d<closest){closest=d;best=i;}}
        if(best<0){Notify(Notice::NoDeck);return;}
        back_=eye;backYaw_=yaw;backTilt_=tilt;backFlying_=flying;visiting_=true;flying=false;
        eye={X(best),w.DeckY(best)+eyeHeight,Z(best)};tilt=.12f;
        int wet=-1;closest=1e10f;
        for(int i=0;i<count;++i)if(w.Distance(i)>=0 && !w.Cells()[i].deck){
            float d=std::hypot(X(i)-eye.x,Z(i)-eye.z);if(d<closest){closest=d;wet=i;}}
        if(wet>=0)yaw=std::atan2(X(wet)-eye.x,Z(wet)-eye.z);
    }
    Vector3 back_{};float backYaw_{},backTilt_{},messageTime_{};
    bool drag_{},erase_{},focused_{},visiting_{},backFlying_{};
    bool requestTitle_{},exitMenu_{};
    RecordRequest record_{};
    GardenDocument document_;
};
}
