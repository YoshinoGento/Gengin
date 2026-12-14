#pragma once
#include "farm/design/LandscapeFile.h"
#include <chrono>
#include <ctime>

namespace farm::land {
struct GardenEntry {
    int slot{};
    std::filesystem::file_time_type modified{};
    std::tm local{};
    std::string name;
};

// Slot zero is the original garden.json; new gardens never claim it.
class GardenLibrary {
public:
    static constexpr int maxSlots=99;
    explicit GardenLibrary(std::filesystem::path legacy):legacy_(std::move(legacy)){}
    std::filesystem::path Path(int slot) const {
        if(slot==0)return legacy_;
        return legacy_.parent_path()/("garden-"+std::to_string(slot/10)+std::to_string(slot%10)+".json");
    }
    bool Read(std::vector<GardenEntry>& result) const {
        result.clear();
        std::error_code ec;
        const auto dir=legacy_.parent_path();
        if(!std::filesystem::exists(dir,ec))return !ec;
        std::filesystem::directory_iterator it(dir,ec),end;
        for(;!ec && it!=end;it.increment(ec)){
            const auto name=it->path().filename().native();
            int slot=0;
            if(name!=legacy_.filename().native()){
                if(name.size()!=14 || !name.starts_with(L"garden-") || !name.ends_with(L".json") ||
                   name[7]<L'0' || name[7]>L'9' || name[8]<L'0' || name[8]>L'9')continue;
                slot=int((name[7]-L'0')*10+name[8]-L'0');
                if(!slot)continue;
            }
            if(!std::filesystem::is_regular_file(it->symlink_status(ec)))continue;
            const auto modified=it->last_write_time(ec);
            if(ec)break;
            const auto stamp=std::chrono::system_clock::to_time_t(std::chrono::clock_cast<std::chrono::system_clock>(modified));
            GardenEntry entry{slot,modified,{},ReadName(it->path())};
            localtime_s(&entry.local,&stamp);result.push_back(std::move(entry));
        }
        if(ec){result.clear();return false;}
        std::sort(result.begin(),result.end(),[](const GardenEntry& a,const GardenEntry& b){
            return a.modified==b.modified?a.slot>b.slot:a.modified>b.modified;
        });
        return true;
    }
    int FreeSlot(std::error_code& ec) const {
        for(int slot=1;slot<=maxSlots;++slot){
            const bool taken=std::filesystem::exists(Path(slot),ec);
            if(ec)return -1;
            if(!taken)return slot;
        }
        return -1;
    }
private:
    static std::string ReadName(const std::filesystem::path& path){
        std::error_code ec;
        if(std::filesystem::file_size(path,ec)>maxGardenFileBytes || ec)return {};
        std::ifstream in(path,std::ios::binary);
        if(!in)return {};
        auto doc=nlohmann::json::parse(in,nullptr,false);
        if(!doc.is_object())return {};
        const auto it=doc.find("name");
        if(it==doc.end() || !it->is_string())return {};
        const auto& name=it->get_ref<const std::string&>();
        return ValidGardenName(name)?name:std::string{};
    }
    std::filesystem::path legacy_;
};
}
