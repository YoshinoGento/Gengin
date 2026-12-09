#pragma once
#include "2d/Sprite.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace farmui {
struct FirstPersonFrame {
    int slot{}, message{};
    bool valid{}, reached{}, gripping{}, thirdPerson{};
    float swing{};
    int flightTool=-1,flightHeight=-1;
    bool meadow{},landed{};
    int exhibitHint=-1;
};
class FirstPersonHUD {
public:
    bool Initialize(SpriteCommon* common,bool design=false) {
        design_=design;
        for(auto& s:parts_) if(!s.Initialize(common,design?"Resources/farm/first_person/design_hud.png":"Resources/farm/first_person/hud.png")) return false;
        return true;
    }
    void Draw(const FirstPersonFrame& f) {
        const auto blit=[&](size_t i,float u,float v,float w,float h,float x,float y,float scale=1.f) {
            auto& s=parts_[i]; s.SetTextureRect({u,v},{w,h}); s.SetPosition({x,y});
            s.SetSize({w*scale,h*scale}); s.Update(); s.Draw();
        };
        if(f.flightTool>=0) {
            const bool exhibit=f.exhibitHint>=0;
            blit(0,0,exhibit?(f.landed?1676.f:1640.f):f.meadow?(f.landed?1408.f:1368.f):832.f,960,36,24,24);
            blit(1,0,(f.meadow?1448.f:872.f)+36*f.flightTool,f.meadow?950.f:670.f,36,24,648);
            blit(2,680,872.f+28*std::clamp(f.flightHeight+1,0,6),250,28,24,610);
            blit(3,730.f+(f.valid?2:f.reached?1:0)*40.f,740,32,32,624,344);
            if(exhibit) blit(4,0,1712.f+36*std::clamp(f.exhibitHint,0,6),660,36,24,68);
            return;
        }
        constexpr std::array<int,6> toolArt{0,1,2,2,2,3};
        const float swing=std::sin(f.swing*3.14159f);
        if (!f.gripping && !f.thirdPerson) blit(0,256.f*toolArt.at(f.slot),0,256,256,1022-62*swing,473+35*swing,1.03f);
        if(design_) blit(1,0,1080.f+f.slot*48,608,48,24,646);
        else blit(1,0,256.f+f.slot*48,240,48,24,646);
        blit(2,0,740,686,34,24,24);
        blit(3,730.f+(f.valid?2:f.reached?1:0)*40.f,740,32,32,624,344);
        blit(4,260,256.f+f.message*32,360,32,24,607);
    }
private:
    bool design_{};
    std::array<Sprite,5> parts_{};
};
}
