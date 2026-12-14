#pragma once
#include "farm/design/LandscapeControls.h"
#include "2d/Sprite.h"
namespace farm::land {
class EditorHUD {
public:
    bool Initialize(SpriteCommon* common,TextureManager* tex){
        auto atlas=tex->LoadTexture2D("Resources/farm/design/hud.png");
        if(!atlas.IsValid() || atlas==tex->GetFallback2D())return false;
        for(auto& s:parts_)if(!s.Initialize(common,atlas.Index()))return false;
        return true;
    }
    void Update(const World& world,const Controls& c){
        active_=0;
        auto stamp=[&](int u,int v,int w,int h,int x,int y){
            if(active_>=parts_.size())return;
            auto& s=parts_[active_++];Vector2 size{float(w),float(h)};
            s.SetTextureRect({float(u),float(v)},size);s.SetSize(size);s.SetPosition({float(x),float(y)});s.Update();
        };
        auto notice=[&](int y){
            if(c.message==Notice::None)return;
            const int id=int(c.message);
            if(id>=int(Notice::MissingGarden))stamp(776,96+(id-int(Notice::MissingGarden))*36,234,36,523,y);
            else stamp(0,96+(1+id)*36,234,36,523,y);
        };
        auto button=[&](int u,const ExitButton& b){stamp(u,1304,b.w,b.h,b.x,b.y);};
        if(c.InExitMenu()){
            stamp(0,1216,560,88,360,286);
            button(304,ExitLayout::resume);button(552,ExitLayout::leave);
            return;
        }
        if(c.ChoosingLand()){
            using L=LandChoiceLayout;
            constexpr int sheetTop=1024;
            stamp(0,sheetTop,L::width,L::height,L::x,L::top-L::stride);
            for(int i=0;i<int(L::choices.size());++i)
                stamp(0,sheetTop+(i+1)*L::height,L::width,L::height,L::x,L::top+i*L::stride);
            notice(L::top+3*L::stride);button(0,ExitLayout::chooser);return;
        }
        stamp(0,96+(c.flying?0:36),234,36,20,18);
        if(c.brush==Brush::Clear)stamp(320,1120,360,36,264,18);
        else stamp(248,c.brush==Brush::Grass?980:96+36*int(c.brush),360,36,264,18);
        stamp(620,96+36*(c.brush==Brush::Tree?c.radius+3:c.Footprint()),140,36,634,18);
        auto number=[&](int index,int top,int x){stamp((index%8)*114,top+(index/8)*36,114,36,x,18);};
        number(world.Limit(),836,1022);
        if(Inside(c.target))number(world.Cells()[c.target].height-minLevel,620,1146);
        constexpr int tabWidth=112, tools=int(Brush::Count);
        for(int i=0;i<tools;++i){
            const bool clear=i==int(Brush::Clear);
            stamp(clear?640:i*tabWidth,(clear?1024:0)+(i==int(c.brush)?44:0),tabWidth,44,(1280-tools*tabWidth)/2+i*tabWidth,658);
        }
        stamp(966,400,9,9,636,356);
        for(int i=0;i<(c.help?6:1);++i)stamp(0,398+36*i,720,36,280,610-36*i);
        notice(68);
        stamp(0,1352,252,36,1008,65);
    }
    void Draw(){for(size_t i=0;i<active_;++i)parts_[i].Draw();}
private:
    // Toolbar, open help rows, active notice and exit control can coexist.
    std::array<Sprite,32> parts_{};size_t active_{};
};
}
