#pragma once
#include "farm/system/FarmSceneryProjection.h"
#include "farm/design/LandscapeLibrary.h"
#include <memory>
#include <optional>

namespace farm::land {

class FarmScenerySystem {
public:
    explicit FarmScenerySystem(std::filesystem::path directory="Settings/landscape")
        :library_(directory/"garden.json"),preference_(directory/"farm-scenery.slot"){}
    const GardenLibrary& Library() const noexcept {return library_;}
    const World* View() const noexcept {return source_?display_.get():nullptr;}
    std::optional<int> Remembered() const {
        std::error_code ec;
        if(std::filesystem::file_size(preference_,ec)>8 || ec)return {};
        std::ifstream in(preference_);int slot;
        if(!(in>>slot) || slot<0 || slot>GardenLibrary::maxSlots)return {};
        in>>std::ws;return in.eof()?std::optional<int>{slot}:std::nullopt;
    }
    bool Apply(int slot,const FieldBounds& bounds,bool remember=true){
        if(slot<0 || slot>GardenLibrary::maxSlots)return false;
        auto candidate=std::make_unique<World>();
        if(!Load(*candidate,library_.Path(slot)))return false;
        if(!display_)display_=std::make_unique<World>();
        if(remember && !Remember(slot))return false;
        source_=std::move(candidate);bounds_.reset();Refit(bounds);return true;
    }
    bool Clear(){
        std::error_code ec;std::filesystem::remove(preference_,ec);
        if(ec)return false;
        source_.reset();bounds_.reset();return true;
    }
    void Refit(const FieldBounds& b){
        if(!source_ || bounds_==b)return;
        // The projection only removes features and clamps valid levels towards zero.
        display_->Replace(ProtectField(source_->Cells(),b),source_->Limit());bounds_=b;
    }
private:
    bool Remember(int slot) const {
        std::error_code ec;std::filesystem::create_directories(preference_.parent_path(),ec);
        if(ec)return false;
        const std::filesystem::path tmp=preference_.wstring()+L".tmp."+std::to_wstring(GetCurrentProcessId());
        std::ofstream out(tmp,std::ios::trunc);out<<slot;out.close();
        if(out && MoveFileExW(tmp.c_str(),preference_.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
        std::filesystem::remove(tmp,ec);return false;
    }
    GardenLibrary library_;
    std::filesystem::path preference_;
    std::unique_ptr<World> source_,display_;
    std::optional<FieldBounds> bounds_;
};
}
