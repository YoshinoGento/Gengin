#pragma once
#include "farm/design/LandscapeWorld.h"
#include "io/JsonFile.h"
#include <Windows.h>
#include <filesystem>
#include <fstream>
namespace farm::land {
inline bool Save(const World& w,const std::filesystem::path& path){
    try{
        std::filesystem::create_directories(path.parent_path());
        auto cells=nlohmann::json::array();
        for(int i=0;i<count;++i){const auto& c=w.Cells()[i];if(c!=Cell{})
            cells.push_back({i,c.height,int(c.cover),c.tree,c.deck,int(c.grass)});}
        nlohmann::json doc={{"version",2},{"side",side},{"limit",w.Limit()},{"cells",std::move(cells)}};
        const std::filesystem::path tmp=path.wstring()+L".tmp";
        std::ofstream out(tmp,std::ios::binary|std::ios::trunc);out<<doc.dump();out.close();
        return out.good() && MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    }catch(const std::exception&){return false;}
}
inline bool Load(World& w,const std::filesystem::path& path){
    try{
        if(std::filesystem::file_size(path)>512*1024)return false;
        std::ifstream in(path,std::ios::binary);auto j=nlohmann::json::parse(in);
        if((j.at("version")!=1 && j.at("version")!=2) || !j.at("version").is_number_integer() ||
           j.at("side")!=side || !j.at("limit").is_number_integer() ||
           j["limit"]<5 || j["limit"]>maxLevel)return false;
        const auto& rows=j.at("cells");if(!rows.is_array() || rows.size()>count)return false;
        Board b{};std::array<bool,count> seen{};
        const size_t columns=j.at("version")==1?5:6;
        for(const auto& r:rows){if(!r.is_array() || r.size()!=columns)return false;
            constexpr std::array bounds{count-1,maxLevel,int(Cover::Road),3,1,int(GrassCover::Planted)};
            for(size_t k=0;k<columns;++k)if(!r[k].is_number_integer() || r[k]<0 || r[k]>bounds[k])return false;
            const int i=r[0].get<int>();if(seen[i])return false;seen[i]=true;
            b[i]={r[1].get<std::uint8_t>(),static_cast<Cover>(r[2].get<int>()),r[3].get<std::uint8_t>(),r[4].get<std::uint8_t>()};
            if(columns==6)b[i].grass=static_cast<GrassCover>(r[5].get<int>());
        }return w.Replace(b,j.at("limit").get<int>());
    }catch(const std::exception&){return false;}
}
}
