#pragma once
#include "farm/design/LandscapeWorld.h"
#include "io/JsonFile.h"
#include <Windows.h>
#include <filesystem>
#include <fstream>
namespace farm::land {
inline constexpr int gardenVersion=4;
inline constexpr size_t maxGardenFileBytes=512*1024;
inline bool ValidGardenName(const std::string& name){
    if(name.empty() || name.size()>192)return false;
    wchar_t wide[64]{};
    const int length=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name.data(),
        static_cast<int>(name.size()),wide,64);
    bool visible=false;
    for(int i=0;i<length;++i){
        if(wide[i]<L' ' || wide[i]==0x7f)return false;
        if(wide[i]!=L' ' && wide[i]!=0x3000)visible=true;
    }
    return visible;
}
inline bool GardenInteger(const nlohmann::json& v,int lo,int hi){
    if(v.is_number_unsigned()){
        const auto n=v.get<std::uint64_t>();
        return n>=static_cast<std::uint64_t>((std::max)(lo,0)) && n<=static_cast<std::uint64_t>(hi);
    }
    if(!v.is_number_integer())return false;
    const auto n=v.get<std::int64_t>();return n>=lo && n<=hi;
}
inline bool Save(const World& w,const std::filesystem::path& path,bool replace=true,const std::string& name={}){
    try{
        if(!name.empty() && !ValidGardenName(name))return false;
        std::filesystem::create_directories(path.parent_path());
        auto cells=nlohmann::json::array();
        for(int i=0;i<count;++i){const auto& c=w.Cells()[i];if(c!=Cell{})
            cells.push_back({i,c.height,int(c.cover),c.tree,c.deck,int(c.grass)});}
        nlohmann::json doc={{"version",gardenVersion},{"side",side},{"limit",w.Limit()},{"cells",std::move(cells)}};
        if(!name.empty())doc["name"]=name;
        const std::filesystem::path tmp=path.wstring()+L".tmp."+std::to_wstring(GetCurrentProcessId());
        std::ofstream out(tmp,std::ios::binary|std::ios::trunc);out<<doc.dump();out.close();
        if(out.good() && MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH|(replace?MOVEFILE_REPLACE_EXISTING:0)))return true;
        std::error_code ec;std::filesystem::remove(tmp,ec);return false;
    }catch(const std::exception&){return false;}
}
inline bool Load(World& w,const std::filesystem::path& path){
    try{
        if(std::filesystem::file_size(path)>maxGardenFileBytes)return false;
        std::ifstream in(path,std::ios::binary);auto j=nlohmann::json::parse(in);
        if(!GardenInteger(j.at("version"),1,gardenVersion) || !GardenInteger(j.at("side"),side,side))return false;
        const int version=j.at("version").get<int>();
        // V1/V2 stored absolute levels: their level 2 was today's zero in world space.
        const bool legacy=version<3;const int offset=legacy?2:0;
        if(!GardenInteger(j.at("limit"),minLimit+offset,maxLevel+offset))return false;
        const auto& rows=j.at("cells");if(!rows.is_array() || rows.size()>count)return false;
        Board b{};std::array<bool,count> seen{};
        const size_t columns=version==1?5:6;
        for(const auto& r:rows){if(!r.is_array() || r.size()!=columns)return false;
            const std::array bounds{count-1,maxLevel+offset,int(version<4?Cover::Road:Cover::Trench),3,1,int(GrassCover::Planted)};
            for(size_t k=0;k<columns;++k)if(!GardenInteger(r[k],k==1 && !legacy?minLevel:0,bounds[k]))return false;
            const int i=r[0].get<int>();if(seen[i])return false;seen[i]=true;
            b[i]={static_cast<std::int8_t>(r[1].get<int>()-offset),static_cast<Cover>(r[2].get<int>()),r[3].get<std::uint8_t>(),r[4].get<std::uint8_t>()};
            if(columns==6)b[i].grass=static_cast<GrassCover>(r[5].get<int>());
        }return w.Replace(b,j.at("limit").get<int>()-offset);
    }catch(const std::exception&){return false;}
}
}
