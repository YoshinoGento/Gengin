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
        stamp(0,96+(c.flying?0:36),234,36,20,18);
        stamp(248,c.brush==Brush::Grass?980:96+36*int(c.brush),360,36,264,18);
        stamp(620,96+36*(c.brush==Brush::Tree?c.radius+3:c.Footprint()),140,36,634,18);
        auto number=[&](int n,int k,int x){stamp((n%8)*114,620+((n/8)*2+k)*36,114,36,x,18);};
        number(world.Limit(),0,1022);
        if(Inside(c.target))number(world.Cells()[c.target].height,1,1146);
        constexpr int tabWidth=112, tools=int(Brush::Count);
        for(int i=0;i<tools;++i)stamp(i*tabWidth,i==int(c.brush)?44:0,tabWidth,44,(1280-tools*tabWidth)/2+i*tabWidth,658);
        stamp(966,400,9,9,636,356);
        for(int i=0;i<(c.help?6:1);++i)stamp(0,398+36*i,720,36,280,610-36*i);
        if(c.message)stamp(0,96+(1+c.message)*36,234,36,523,68);
    }
    void Draw(){for(size_t i=0;i<active_;++i)parts_[i].Draw();}
private:
    std::array<Sprite,22> parts_{};size_t active_{};
};
}
