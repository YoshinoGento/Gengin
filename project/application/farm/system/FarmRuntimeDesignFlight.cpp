#ifdef FARM_TERRACE_WORKSHOP
#include "farm/system/FarmRuntimeController.h"
#include "farm/system/FarmRuntimeContext.h"
#include "editor/GamePlayEditorBridge.h"
#include "io/Input.h"
#include "base/WinApp.h"
#include "farm/lab/FarmWorkshopLand.h"
#include "farm/lab/FarmMeadowExhibit.h"

void FarmRuntimeController::UpdateDesignFlight(const FarmRuntimeContext& s,const Input& input,
                                               const Vector3& groundedEye,bool armed,float dt) {
    using Brush=farm::design::Brush;
    using Cmd=editor::GamePlayEditorCommandType;
    auto& flight=plot_.flight;
    const auto pressed=[&](unsigned key){return armed && s.window->WindowKeyPressed(key);};
    const auto held=[&](unsigned key){return armed && s.window->WindowKeyHeld(key);};
    const auto& grid=s.farmGrid;
    constexpr float takeoffLift=2.f;
    const bool meadow=s.farmVisualSystem.GetLayout().creativeMeadow;
    const bool exhibit=s.farmVisualSystem.GetLayout().meadowExhibit;
    auto eye=groundedEye;
    if(flight.active) {
        if(flight.altitude==0.f) flight.altitude=groundedEye.y+takeoffLift;
        const float rate=exhibit && held(VK_SHIFT)?farm::meadow::exhibit::fineSpeed:1.f;
        flight.MoveVertical(groundedEye.y,s.farmVisualSystem.GetLayout().center.y,int(held(VK_SPACE))-int(held(VK_CONTROL)),dt*rate);
        eye.y=flight.altitude;
    }
    s.host.ApplyCameraPose({eye,{fps_.pitch,fps_.yaw,0}},false);
    int index=-1;
    if(!s.farmVisualSystem.TryPickTile(grid,eye,fps_.Direction(),index)) index=-1;
    if(meadow && !farm::workshop::InMeadow(grid.GetWidth(),index)) index=-1;
    fps_.target=index;
    const auto dispatch=[&](Cmd type) {
        editor::GamePlayEditorCommand command{};
        command.type=type; command.farmTileIndex=index; command.farmGeneration=grid.GetGeneration();
        return s.gamePlayEditorBridge.Execute(command);
    };
    const auto drag=s.window->ReadLeftDrag();
    const int count=meadow?5:3;
    const auto previous=flight.brush;
    const int wheel=input.GetMouseWheelDelta();
    if(meadow && armed && wheel) flight.brush=static_cast<Brush>((static_cast<int>(previous)+(wheel>0?count-1:1))%count);
    for(int i=0;i<count;++i) if(pressed('1'+i)) flight.brush=static_cast<Brush>(i);
    const bool changeBrush=flight.brush!=previous;
    if(!armed || !drag.down || changeBrush || drag.began) flight.lastCanal=-1;
    const bool undo=pressed('Z'),redo=pressed('Y');
    if(undo || redo) {
        flight.lastCanal=-1;
        dispatch(undo?Cmd::UndoFarmEdit:Cmd::RedoFarmEdit);
    } else if(armed && (!changeBrush || (exhibit && drag.began))) {
        const bool remove=input.TriggerMouseButton(InputMouseButton::Right);
        const bool stroke=flight.brush==Brush::Canal || farm::design::IsCover(flight.brush);
        const bool paint=stroke && drag.down && flight.Connected(index,grid.GetWidth());
        if(remove || drag.began || paint) {
            const auto* tile=grid.GetTile(index);
            bool connected=!remove && tile && tile->feature==farm::FarmTileFeature::Canal;
            if(flight.CanEdit(grid,s.farmToolActionSystem,index,remove)) {
                if(farm::design::IsCover(flight.brush)) {
                    connected=s.farmToolActionSystem.PaintCover(s.farmGrid,index,farm::design::Cover(flight.brush,remove));
                    if(connected) s.farmDocumentSystem.MarkDirty();
                } else {
                    const auto cmd=flight.brush==Brush::Height?(remove?Cmd::LowerFarmTile:Cmd::RaiseFarmTile):
                    flight.brush==Brush::Canal?Cmd::ToggleFarmCanal:Cmd::ToggleFarmWaterSource;
                    connected=dispatch(cmd) && !remove;
                }
            } else if(!remove && tile && farm::design::IsCover(flight.brush) && tile->feature==farm::FarmTileFeature::None) {
                connected=flight.brush==Brush::Path?tile->footpath:tile->state==farm::FarmTileState::Tilled;
            }
            if(stroke) flight.lastCanal=connected && !remove?index:-1;
        }
    }
    const auto* tile=grid.GetTile(index);
    fpsFrame_.flightTool=static_cast<int>(flight.brush);
    fpsFrame_.meadow=meadow;
    fpsFrame_.exhibitHint=exhibit?static_cast<int>(farm::meadow::exhibit::Read(grid,s.farmIrrigationSystem,index,flight.brush==Brush::Canal)):-1;
    if(exhibit && exhibitRestartSeconds_>0.f) fpsFrame_.exhibitHint=6;
    fpsFrame_.landed=!flight.active;
    fpsFrame_.flightHeight=tile?tile->heightLevel:-1;
    fpsFrame_.valid=flight.CanEdit(grid,s.farmToolActionSystem,index,false);
    fpsFrame_.reached=tile!=nullptr;
}
#endif
