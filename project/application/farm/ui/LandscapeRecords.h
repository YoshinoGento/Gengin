#pragma once
#include "farm/design/LandscapeControls.h"
#include "farm/ui/FarmRecordDialog.h"
#include <format>

namespace farmui {
inline void ShowLandscapeRecord(HWND owner,farm::land::RecordRequest request,
    farm::land::Controls& controls,farm::land::World& world){
    using namespace farm::land;
    const auto& doc=controls.Document();
    if(request==RecordRequest::Browse){
        std::vector<std::string> labels;
        labels.reserve(doc.Entries().size());
        for(const auto& entry:doc.Entries()){
            const auto& t=entry.local;
            const auto slot=entry.slot?std::format("土地 {:02}",entry.slot):std::string("以前の土地");
            labels.push_back(std::format("{}　{}　{:04}/{:02}/{:02} {:02}:{:02}",
                entry.name.empty()?"（名前なし）":entry.name,slot,t.tm_year+1900,t.tm_mon+1,t.tm_mday,t.tm_hour,t.tm_min));
        }
        const auto result=ShowRecordDialog(owner,RecordDialogMode::GardenPicker,labels);
        if(result.action==RecordDialogAction::Load && result.selected>=0){
            const auto index=static_cast<size_t>(result.selected);
            if(controls.SelectRecord(world,index)==Notice::ConfirmLoad &&
               MessageBoxW(owner,L"保存していない変更を破棄して、選んだ土地を開きますか？",
                   L"土地の読み込み",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)==IDYES)
                controls.SelectRecord(world,index);
        }
        controls.CloseRecords();
    }else if(request==RecordRequest::Save || request==RecordRequest::SaveCopy){
        const auto result=ShowRecordDialog(owner,RecordDialogMode::GardenName,{},
            doc.Name().empty()?std::string("私の土地"):doc.Name());
        if(result.action==RecordDialogAction::SaveNew)
            controls.AcceptName(world,request==RecordRequest::SaveCopy,result.name);
    }
}
}
