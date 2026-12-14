#pragma once
#include "farm/design/LandscapeWorld.h"
#include "farm/design/LandscapeDaylight.h"
#include "farm/design/LandscapeWaterLook.h"
#include "base/DirectXCommon.h"
#include "3d/Camera.h"
#include "2d/TextureManager.h"
#include "3d/ModelManager.h"
#include "3d/Model.h"
#include <filesystem>

namespace farm::land {
class GroundRenderer {
    struct Instance {float center,base;int cover,wet;Vector4 corners,receivers;int deck,mask;float directionX,directionZ;
        float bank,stream,depth,waterY;Vector4 waterCorners;};
    static_assert(sizeof(Instance)==96);
    struct Frame {Matrix4x4 vp;Vector4 area,brush,eye,horizon,zenith,solar;};
    static_assert(sizeof(Frame)==160);
public:
    bool Initialize(DirectXCommon* dx,TextureManager* textures,ModelManager* models) {
        if(!dx || !textures || !models)return false;
        dx_=dx;tex_=textures;land_=tex_->LoadTexture2D("Resources/farm/arrival/meadow_land.png");
        if(!land_.IsValid() || land_==tex_->GetFallback2D())return false;
        auto vs=dx->CompileShader(L"Resources/shader/LandscapeWorld.VS.hlsl",L"vs_6_0");
        auto ps=dx->CompileShader(L"Resources/shader/LandscapeWorld.PS.hlsl",L"ps_6_0");
        if(!vs || !ps)return false;
        D3D12_DESCRIPTOR_RANGE range{};range.RangeType=D3D12_DESCRIPTOR_RANGE_TYPE_SRV;range.NumDescriptors=1;range.BaseShaderRegister=1;
        D3D12_ROOT_PARAMETER p[4]{};p[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        p[0].Constants.Num32BitValues=sizeof(Frame)/4;
        p[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;p[1].ShaderVisibility=D3D12_SHADER_VISIBILITY_VERTEX;
        p[2].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;p[2].DescriptorTable={1,&range};p[2].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
        p[3]=p[1];p[3].Descriptor.ShaderRegister=2;p[3].ShaderVisibility=D3D12_SHADER_VISIBILITY_ALL;
        D3D12_STATIC_SAMPLER_DESC sampler{};sampler.Filter=D3D12_FILTER_MIN_MAG_MIP_LINEAR;sampler.MaxLOD=D3D12_FLOAT32_MAX;
        sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D12_TEXTURE_ADDRESS_MODE_CLAMP;sampler.ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
        D3D12_ROOT_SIGNATURE_DESC desc{};desc.NumParameters=4;desc.pParameters=p;desc.NumStaticSamplers=1;desc.pStaticSamplers=&sampler;
        desc.Flags=D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
        Microsoft::WRL::ComPtr<ID3DBlob> blob,err;
        auto* device=dx->GetDevice();
        if(FAILED(D3D12SerializeRootSignature(&desc,D3D_ROOT_SIGNATURE_VERSION_1,&blob,&err)) ||
           FAILED(device->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&root_))))return false;
        D3D12_GRAPHICS_PIPELINE_STATE_DESC s{};s.pRootSignature=root_.Get();
        s.VS={vs->GetBufferPointer(),vs->GetBufferSize()};s.PS={ps->GetBufferPointer(),ps->GetBufferSize()};
        s.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID;s.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;s.RasterizerState.DepthClipEnable=TRUE;
        s.BlendState.RenderTarget[0].RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_ALL;
        s.DepthStencilState.DepthEnable=TRUE;s.DepthStencilState.DepthWriteMask=D3D12_DEPTH_WRITE_MASK_ALL;
        s.DepthStencilState.DepthFunc=D3D12_COMPARISON_FUNC_LESS_EQUAL;s.DSVFormat=DXGI_FORMAT_D24_UNORM_S8_UINT;
        s.NumRenderTargets=1;s.RTVFormats[0]=DXGI_FORMAT_R8G8B8A8_UNORM;s.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;s.SampleDesc.Count=1;s.SampleMask=UINT_MAX;
        if(FAILED(device->CreateGraphicsPipelineState(&s,IID_PPV_ARGS(&pso_))))return false;
        vs=dx->CompileShader(L"Resources/shader/LandscapeTree.VS.hlsl",L"vs_6_0");
        ps=dx->CompileShader(L"Resources/shader/LandscapeTree.PS.hlsl",L"ps_6_0");
        if(!vs || !ps)return false;
        constexpr D3D12_INPUT_ELEMENT_DESC layout[]={
            {"POSITION",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,0,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,16,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,28,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0}};
        s.InputLayout={layout,3};s.VS={vs->GetBufferPointer(),vs->GetBufferSize()};s.PS={ps->GetBufferPointer(),ps->GetBufferSize()};
        if(FAILED(device->CreateGraphicsPipelineState(&s,IID_PPV_ARGS(&treePso_))))return false;
        vs=dx->CompileShader(L"Resources/shader/LandscapeMeadow.VS.hlsl",L"vs_6_0");
        ps=dx->CompileShader(L"Resources/shader/LandscapeMeadow.PS.hlsl",L"ps_6_0");
        if(!vs || !ps)return false;
        s.VS={vs->GetBufferPointer(),vs->GetBufferSize()};s.PS={ps->GetBufferPointer(),ps->GetBufferSize()};
        if(FAILED(device->CreateGraphicsPipelineState(&s,IID_PPV_ARGS(&grassPso_))))return false;
        constexpr std::array paths{"farm/design/tree.obj","farm/design/tree_far.obj","farm/design/spring.obj","farm/design/bank.obj","farm/arrival/meadow_far.obj"};
        for(size_t i=0;i<paths.size();++i){
            if(!std::filesystem::is_regular_file(std::filesystem::path("Resources")/paths[i]))return false;
            models->LoadModel(paths[i]);props_[i]=models->GetModel(paths[i]);
            if(!props_[i] || !props_[i]->GetIndexCount())return false;
        }
        buf_=dx->CreateBufferResource(count*sizeof(Instance));const D3D12_RANGE noRead{};
        roots_=dx->CreateBufferResource(4*count*sizeof(Vector4));
        if(!roots_ || FAILED(roots_->Map(0,&noRead,reinterpret_cast<void**>(&positions_))))return false;
        return buf_ && SUCCEEDED(buf_->Map(0,&noRead,reinterpret_cast<void**>(&mapped_)));
    }
    void Draw(const World& w,const Camera& cam,int target,int radius,float time,bool squareBrush=false,
        const LandscapeLight& light={}) {
        if(!mapped_)return;
        if(revision_!=w.Revision()){
            // PostDraw fences the graphics queue before the next frame can reuse this upload.
            for(int i=0;i<count;++i){const auto& c=w.Cells()[i];const int x=i%side,z=i/side;
                int mask=c.grass==GrassCover::Planted?4096:0;float vx=0,vz=0,inX=0,inZ=0;
                const float level=w.WaterY(i);
                std::array<float,4> toe{level,level,level,level};
                for(int d=0;d<4;++d){const int j=Neighbour(i,d);if(j<0)continue;
                    if(w.HasFall(i,j))toe[d]=w.WaterY(j);
                    if(w.HasFall(j,i))mask|=1<<(17+d);
                    if(Water(w.Cells()[j].cover))mask|=1<<21;
                    if(w.JoinedBed(i,j))mask|=1<<(22+d);
                    if(w.Cells()[j].cover==c.cover)mask|=16<<d;
                    if(HasGrass(w.Cells()[j]))mask|=256<<d;
                    if(w.Cells()[j].grass==GrassCover::Planted)mask|=8192<<d;
                    if(w.Distance(j)<0)continue;
                    mask|=1<<d;if(w.Distance(i)>=0 && w.Distance(j)>w.Distance(i)){vx+=X(j)-X(i);vz+=Z(j)-Z(i);}
                    if(w.Distance(i)>w.Distance(j)){inX+=X(i)-X(j);inZ+=Z(i)-Z(j);}}
                if(vx==0 && vz==0){vx=inX;vz=inZ;}
                const auto look=SampleWaterLook(w,i);
                mapped_[i]={w.Land(i),w.Surface(i),int(c.cover==Cover::Trench?Cover::River:c.cover),w.Distance(i),
                    {w.Corner(x,z),w.Corner(x+1,z),w.Corner(x+1,z+1),w.Corner(x,z+1)},
                    {toe[0],toe[1],toe[2],toe[3]},c.deck,mask,vx/pitch,vz/pitch,
                    look.bank,look.stream,w.Distance(i)>=0?level-w.Land(i):0.f,level,
                    w.Distance(i)<0?Vector4{}:Vector4{w.WaterCorner(x,z,i),w.WaterCorner(x+1,z,i),w.WaterCorner(x+1,z+1,i),w.WaterCorner(x,z+1,i)}};
                if(c.cover==Cover::Spring)sourceYaw_[i]=std::atan2(-vx,vz);
                bankSide_[i]=-1;
                if(w.Distance(i)>=0 && !c.deck && c.cover==Cover::River && i%3!=0){
                    for(int k=0;k<4;++k){int d=(k+i*3)%4;
                        if(!(mask&(1<<d)) && Neighbour(i,d)>=0){bankSide_[i]=static_cast<int8_t>(d);break;}}
                }
            }
            revision_=w.Revision();
        }
        const auto e=cam.GetTranslate();
        const Frame f{cam.GetViewProjectionMatrix(),{west,south,pitch,float(side)},
            {Inside(target)?X(target):-1000.f,Inside(target)?Z(target):-1000.f,squareBrush?-float(radius+1):float(radius),time},{e.x,e.y,e.z,baseY},
            {light.horizon.x,light.horizon.y,light.horizon.z,bedCore},
            {light.zenith.x,light.zenith.y,light.zenith.z,light.markTarget?1.f:0.f},{light.sun.x,light.sun.y,light.sun.z,light.exposure}};
        auto* cmd=dx_->GetCommandList();dx_->SetSceneRenderTarget();
        cmd->SetPipelineState(pso_.Get());cmd->SetGraphicsRootSignature(root_.Get());
        cmd->SetGraphicsRoot32BitConstants(0,sizeof(f)/4,&f,0);
        cmd->SetGraphicsRootShaderResourceView(1,buf_->GetGPUVirtualAddress());
        cmd->SetGraphicsRootShaderResourceView(3,buf_->GetGPUVirtualAddress());
        cmd->SetGraphicsRootDescriptorTable(2,tex_->GetGpuHandle(land_));cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        cmd->DrawInstanced(102,count+4,0,0);
        unsigned nearCount=0,farCount=0,springs=0,banks=0,grass=0;
        const auto& view=cam.GetViewMatrix();const auto& projection=cam.GetProjectionMatrix();
        for(int i=0;i<count;++i){const auto& c=w.Cells()[i];
            const float x=X(i),z=Z(i),dx=x-e.x,dz=z-e.z;
            if(dx*dx+dz*dz>80.f*80.f)continue;
            const float y=w.Land(i);
            const auto axis=[&](int k){return x*view.m[0][k]+y*view.m[1][k]+z*view.m[2][k]+view.m[3][k];};
            const float depth=axis(2),pad=c.tree?11.f:3.f;
            if(depth < -pad || std::abs(axis(0))>depth/projection.m[0][0]+2*pad ||
                 std::abs(axis(1))>depth/projection.m[1][1]+2*pad)continue;
            if(c.cover==Cover::Spring && !c.deck)
                positions_[count+springs++]={x,w.WaterY(i),z,-(8.f+sourceYaw_[i])};
            if(bankSide_[i]>=0 && dx*dx+dz*dz<32.f*32.f){
                constexpr std::array<float,4> angle{-1.5707963f,0.f,1.5707963f,3.1415927f};
                int d=bankSide_[i],neighbour=Neighbour(i,d);
                float offset=(float((i*137u)%39)-19.f)*.013f;
                float nx=(X(neighbour)-x)/pitch,nz=(Z(neighbour)-z)/pitch;
                float bx=x+nx*.68f+nz*offset,bz=z+nz*.68f-nx*offset;
                positions_[2*count+banks++]={bx,(std::max)(w.Ground(bx,bz),w.Surface(i)-.12f),bz,-(8.f+angle[d])};
            }
            if(HasGrass(c) && dx*dx+dz*dz<24.f*24.f)
                positions_[3*count+grass++]={x,y,z,float(i)};
            if(!c.tree)continue;
            const bool close=dx*dx+dz*dz<16.f*16.f && nearCount<24;
            const float scale=c.tree==1?.65f:c.tree==3?1.48f:1.f;
            positions_[close?nearCount++:count-1-farCount++]={x,y,z,scale};
        }
        cmd->SetPipelineState(treePso_.Get());
        const std::array sizes{nearCount,farCount,springs,banks,grass};
        const std::array<unsigned,5> offsets{0,count-farCount,count,2*count,3*count};
        for(size_t batch=0;batch<sizes.size();++batch){
            if(!sizes[batch])continue;
            if(batch==sizes.size()-1)cmd->SetPipelineState(grassPso_.Get());
            cmd->SetGraphicsRootShaderResourceView(1,roots_->GetGPUVirtualAddress()+offsets[batch]*sizeof(Vector4));
            props_[batch]->Draw(cmd,sizes[batch]);
        }
    }
private:
    DirectXCommon* dx_{};TextureManager* tex_{};Texture2DHandle land_{};
    Microsoft::WRL::ComPtr<ID3D12RootSignature> root_;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> pso_;
    Microsoft::WRL::ComPtr<ID3D12Resource> buf_;
    Instance* mapped_{};std::uint64_t revision_{};
    Microsoft::WRL::ComPtr<ID3D12PipelineState> treePso_,grassPso_;
    Microsoft::WRL::ComPtr<ID3D12Resource> roots_;Vector4* positions_{};std::array<Model*,5> props_{};
    std::array<float,count> sourceYaw_{};std::array<int8_t,count> bankSide_{};
};
}
