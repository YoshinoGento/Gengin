#pragma once
#include "farm/design/LandscapeGround.h"
#include "base/Framework.h"
#include "base/SrvManager.h"
#include <fstream>

template<class Draw>
bool ReadTestFrame(Framework& game,const char* output,const Draw& draw);

// Read back the production terrain pass without modifying a garden on disk.
inline bool CaptureLandscapeTerrain(Framework& game,const char* output,bool roads){
    using namespace farm::land;
    World w; Board board{};board.fill(BareGround());
    constexpr int row=24;
    constexpr std::array grades{4,2,1,0,-2,-4,-4,-4};
    for(int k=0;k<int(grades.size());++k)
        board[Id(20+k,row)]={static_cast<std::int8_t>(grades[k]),k?Cover::River:Cover::Spring};
    board[Id(27,row+1)]={-4,Cover::River};
    if(!w.Replace(board,maxLevel))return false;
    if(roads){
        w.StartEmpty();
        for(const auto& [x,tool]:std::array{std::pair{19,Brush::Path},std::pair{24,Brush::Road},std::pair{29,Brush::Road}}){
            const int radius=x==29?0:1;w.Begin();
            w.Paint(Id(x,row-3),tool,radius,false);w.Paint(Id(x,row+3),tool,radius,false);w.End();
        }
    }
    auto* dx=game.GetDxCommon();GroundRenderer terrain;
    if(!terrain.Initialize(dx,TextureManager::GetInstance(),game.GetModelManager()))return false;
    const auto tex=dx->GetRenderTextureResource()->GetDesc();
    Camera cam;cam.SetAspectRatio(float(tex.Width)/tex.Height);cam.SetFovY(.86f);
    cam.SetTranslate({X(Id(24,row))+3.6f,4.1f,Z(Id(24,row))+8.4f});
    cam.SetRotate({.43f,std::atan2(-3.6f,-8.4f),0});
    if(roads){cam.SetTranslate({X(Id(24,row)),18.f,Z(Id(24,row))-3.f});cam.SetRotate({1.40f,0,0});}
    cam.Update();
    return ReadTestFrame(game,output,[&]{terrain.Draw(w,cam,-1,0,1.4f);});
}

template<class Draw>
bool ReadTestFrame(Framework& game,const char* output,const Draw& draw){
    auto* dx=game.GetDxCommon();auto* source=dx->GetRenderTextureResource();const auto tex=source->GetDesc();
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};UINT64 total=0;
    dx->GetDevice()->GetCopyableFootprints(&tex,0,1,0,&footprint,nullptr,nullptr,&total);
    D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC buf{};buf.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;buf.Width=total;buf.Height=1;
    buf.DepthOrArraySize=buf.MipLevels=1;buf.SampleDesc.Count=1;buf.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    Microsoft::WRL::ComPtr<ID3D12Resource> read;
    if(FAILED(dx->GetDevice()->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&buf,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&read))))return false;
    dx->PreDraw();game.GetSrvManager()->PreDraw();draw();
    dx->TransitionRenderTexture(D3D12_RESOURCE_STATE_COPY_SOURCE);
    D3D12_TEXTURE_COPY_LOCATION dst{},src{};dst.pResource=read.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    dst.PlacedFootprint=footprint;src.pResource=source;src.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    dx->GetCommandList()->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
    dx->RestoreRenderTextureToRenderTarget();dx->BeginSwapChainRenderTarget();dx->PostDraw();
    void* data=nullptr;const D3D12_RANGE range{0,static_cast<SIZE_T>(total)};
    if(FAILED(read->Map(0,&range,&data)))return false;
    std::ofstream out(output,std::ios::binary);out<<"P6\n"<<tex.Width<<" "<<tex.Height<<"\n255\n";
    std::vector<char> rgb(tex.Width*3);
    for(UINT y=0;y<tex.Height;++y){
        auto* p=static_cast<const char*>(data)+footprint.Offset+y*footprint.Footprint.RowPitch;
        for(UINT x=0;x<tex.Width;++x)std::copy_n(p+4*x,3,rgb.data()+3*x);
        out.write(rgb.data(),rgb.size());
    }
    const D3D12_RANGE noWrite{};read->Unmap(0,&noWrite);out.close();return out.good();
}
