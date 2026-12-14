// Offscreen numerical comparison only: the game uses DX12/SM6, this oracle uses WARP/SM5.
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <vector>
using Microsoft::WRL::ComPtr;
namespace {
constexpr int width=128,height=80;
void check(HRESULT hr){if(FAILED(hr)){std::fprintf(stderr,"HRESULT %08lx\n",hr);throw std::runtime_error("D3D failure");}}
ComPtr<ID3DBlob> compile(const std::filesystem::path& path,const char* source=nullptr){
    ComPtr<ID3DBlob> code,errors;
    HRESULT hr=source?D3DCompile(source,std::strlen(source),"test",nullptr,nullptr,"main","vs_5_0",0,0,&code,&errors):
        D3DCompileFromFile(path.c_str(),nullptr,D3D_COMPILE_STANDARD_FILE_INCLUDE,"main","ps_5_0",0,0,&code,&errors);
    if(FAILED(hr)&&errors)std::fprintf(stderr,"%s\n",static_cast<const char*>(errors->GetBufferPointer()));
    check(hr);return code;
}
constexpr char vertices[]=R"(
struct Out {float4 pos:SV_Position;float2 uv:TEXCOORD0;float3 normal:NORMAL0;float3 world:POSITION0;};
cbuffer Test:register(b0){float4 params;};
Out main(uint id:SV_VertexID){
    float2 uv=float2((id<<1)&2,id&2);Out o;
    o.pos=float4(uv*float2(2,-2)+float2(-1,1),.5,1);
    o.world=float3((uv.x-.5)*2.7,0,uv.y*7);
    o.uv=float2(params.x>0?2.65+uv.x*2.70:(1-params.y)*uv.x*1.099,(uv.y-1)*7);
    o.normal=float3(0,1,0);return o;
})";
constexpr char editorVertices[]=R"(
cbuffer Test:register(b0){float4 params;};
struct Out {float4 clip:SV_POSITION;float3 world:TEXCOORD0;nointerpolation int mat:TEXCOORD1;
    float2 local:TEXCOORD2;
#ifdef LEGACY_FAN
    nointerpolation float2 flow:TEXCOORD3;
#endif
    nointerpolation float dist:TEXCOORD4;nointerpolation int mask:TEXCOORD5;
#ifdef LEGACY_FAN
    float travel:TEXCOORD6;float2 look:TEXCOORD7;
#endif
};
Out main(uint id:SV_VertexID){
    static const float2 corners[6]={float2(0,0),float2(1,0),float2(0,1),float2(1,0),float2(1,1),float2(0,1)};
    float2 uv=corners[id];if(params.z>0)uv=float2(1-uv.y,uv.x);Out o=(Out)0;
    o.clip=float4(uv*float2(2,-2)+float2(-1,1),.5,1);o.world=float3((uv.x-.5)*2.7,0,uv.y*7);
    if(params.w!=0)o.world.x=-.5+(uv.x-.5)*.00004+params.w;
    o.local=uv*2-1+float2(params.z,0);o.mat=6;o.dist=4;o.mask=15;
#ifdef LEGACY_FAN
    o.travel=4+uv.x+uv.y*3+uv.x*uv.y*2;o.flow=float2(0,1);
    o.look=params.x>0?float2(.5,1):float2(2,0);
#endif
    return o;})";
struct Oracle{
    ComPtr<ID3D11Device> dev;ComPtr<ID3D11DeviceContext> ctx;ComPtr<ID3D11VertexShader> vs,editorVS;
    std::array<ComPtr<ID3D11Texture2D>,2> rt;std::array<ComPtr<ID3D11RenderTargetView>,2> views;
    ComPtr<ID3D11Texture2D> readback;
    explicit Oracle(bool legacy){
        check(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&dev,nullptr,&ctx));
        auto code=compile({},vertices);check(dev->CreateVertexShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&vs));
        const std::string source=std::string(legacy?"#define LEGACY_FAN\n":"")+editorVertices;
        code=compile({},source.c_str());check(dev->CreateVertexShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&editorVS));
        D3D11_TEXTURE2D_DESC d{};d.Width=width;d.Height=height;d.MipLevels=1;d.ArraySize=1;
        d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.SampleDesc.Count=1;d.BindFlags=D3D11_BIND_RENDER_TARGET;
        for(int i=0;i<2;++i){check(dev->CreateTexture2D(&d,nullptr,&rt[i]));check(dev->CreateRenderTargetView(rt[i].Get(),nullptr,&views[i]));}
        d.BindFlags=0;d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        check(dev->CreateTexture2D(&d,nullptr,&readback));
    }
    template<std::size_t N> ComPtr<ID3D11Buffer> constants(const std::array<float,N>& values){
        static_assert(N%4==0);D3D11_BUFFER_DESC d{};d.ByteWidth=sizeof(values);d.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        D3D11_SUBRESOURCE_DATA init{};init.pSysMem=values.data();ComPtr<ID3D11Buffer> buf;
        check(dev->CreateBuffer(&d,&init,&buf));return buf;
    }
    auto draw(const std::filesystem::path& shader,bool stream,float phase,float night,bool deep=false,bool editor=false,float alternate=0,float edgeOffset=0,int sheet=-1,float depth=0){
        auto code=compile(shader);ComPtr<ID3D11PixelShader> ps;
        check(dev->CreatePixelShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&ps));
        std::array<float,48> pond{};pond[0]=.71f;pond[1]=.79f;pond[2]=.76f;pond[3]=night;
        pond[32]=.19f;pond[33]=.48f;pond[34]=.69f;pond[35]=phase;
        pond[36]=.15f;pond[37]=2.7f;pond[38]=.46f;pond[39]=deep?0.f:.8f;
        auto b0=constants(pond),b1=constants(std::array<float,8>{1,.97f,.87f,1,.36f,-.91f,-.21f,1});
        auto b2=constants(std::array<float,4>{.9f,2.1f,-2.2f,0});
        auto test=constants(std::array<float,4>{stream?1.f:0.f,deep?1.f:0.f,alternate,edgeOffset});
        if(editor){
            std::array<float,40> f{};f[16]=-5;f[17]=-2;f[18]=1.5f;f[19]=8;f[20]=-1000;f[21]=-1000;f[23]=phase/.251327412f;
            f[24]=.9f;f[25]=2.1f;f[26]=-2.2f;
            std::copy_n(pond.begin(),4,f.begin()+28);f[31]=1;
            std::copy_n(pond.begin()+32,4,f.begin()+32);
            f[36]=-.36f;f[37]=.91f;f[38]=.21f;f[39]=1;
            if(sheet>=0){
                f[2]=f[5]=f[15]=1;f[11]=.5f; // Side view: clip X = world Z, clip Y = world Y.
                f[16]=f[17]=-.75f;f[27]=-4;
            }
            b0=constants(f);
            struct Cell {float land,base;int cover,wet;float corners[8];int deck,mask;float flow[2],bank,current,pad[2],waterCorners[4];};
            static_assert(sizeof(Cell)==96);
            std::array<Cell,64> cells{};
            for(int z=0;z<8;++z)for(int x=0;x<8;++x){
                auto& c=cells[z*8+x];c.wet=2+x+z;c.bank=stream?(x==2?.5f:1.1f):2.f;
                c.current=stream?1.f:0.f;c.flow[0]=z>3?1.f:0.f;c.flow[1]=z<=3?1.f:0.f;
                c.pad[0]=depth;
            }
            if(sheet>=0){
                auto& source=cells[0];source.wet=sheet==2?-1:0;source.pad[1]=.7f;
                source.land=-4;std::fill_n(source.corners,4,-4.f); // Only the vertical water face intersects this view.
                std::fill_n(source.corners+4,4,.7f);source.corners[4]=sheet==0?.7f:-.7f;
                std::fill_n(source.waterCorners,4,.7f);std::fill_n(cells[1].waterCorners,4,-.7f);
            }
            D3D11_BUFFER_DESC desc{};desc.ByteWidth=sizeof(cells);desc.StructureByteStride=sizeof(Cell);
            desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;desc.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
            D3D11_SUBRESOURCE_DATA data{};data.pSysMem=cells.data();ComPtr<ID3D11Buffer> board;
            check(dev->CreateBuffer(&desc,&data,&board));ComPtr<ID3D11ShaderResourceView> srv;
            check(dev->CreateShaderResourceView(board.Get(),nullptr,&srv));ctx->PSSetShaderResources(2,1,srv.GetAddressOf());
            if(sheet>=0)ctx->VSSetShaderResources(0,1,srv.GetAddressOf());
        }
        ID3D11Buffer* buffers[]{b0.Get(),b1.Get(),b2.Get()};ctx->PSSetConstantBuffers(0,3,buffers);
        ctx->VSSetConstantBuffers(0,1,test.GetAddressOf());ctx->VSSetShader(editor?editorVS.Get():vs.Get(),nullptr,0);ctx->PSSetShader(ps.Get(),nullptr,0);
        ID3D11RenderTargetView* targets[]{views[0].Get(),views[1].Get()};ctx->OMSetRenderTargets(2,targets,nullptr);
        const float clear[]{1,0,1,0};for(auto& v:views)ctx->ClearRenderTargetView(v.Get(),clear);
        D3D11_VIEWPORT viewport{0,0,float(width),float(height),0,1};ctx->RSSetViewports(1,&viewport);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        if(sheet>=0){
            ComPtr<ID3DBlob> bytes,errors;const auto path=shader.parent_path()/"LandscapeWorld.VS.hlsl";
            auto hr=D3DCompileFromFile(path.c_str(),nullptr,D3D_COMPILE_STANDARD_FILE_INCLUDE,"main","vs_5_0",0,0,&bytes,&errors);
            if(FAILED(hr) && errors)std::fprintf(stderr,"%s\n",static_cast<const char*>(errors->GetBufferPointer()));
            check(hr);ComPtr<ID3D11VertexShader> terrain;
            check(dev->CreateVertexShader(bytes->GetBufferPointer(),bytes->GetBufferSize(),nullptr,&terrain));
            D3D11_RASTERIZER_DESC rs{};rs.FillMode=D3D11_FILL_SOLID;rs.CullMode=D3D11_CULL_NONE;rs.DepthClipEnable=TRUE;
            ComPtr<ID3D11RasterizerState> state;check(dev->CreateRasterizerState(&rs,&state));ctx->RSSetState(state.Get());
            ctx->VSSetConstantBuffers(0,1,b0.GetAddressOf());ctx->VSSetShader(terrain.Get(),nullptr,0);
            ctx->DrawInstanced(102,1,0,0);ctx->RSSetState(nullptr);
        }else ctx->Draw(editor?6:3,0);
        ctx->OMSetRenderTargets(0,nullptr,nullptr);
        std::vector<unsigned char> bytes(2*width*height*4);
        for(int i=0;i<2;++i){ctx->CopyResource(readback.Get(),rt[i].Get());D3D11_MAPPED_SUBRESOURCE mapped{};
            check(ctx->Map(readback.Get(),0,D3D11_MAP_READ,0,&mapped));
            for(int y=0;y<height;++y)std::memcpy(bytes.data()+(i*height+y)*width*4,
                static_cast<unsigned char*>(mapped.pData)+y*mapped.RowPitch,width*4);
            ctx->Unmap(readback.Get(),0);}
        return bytes;
    }
};
}
int main(int argc,char** args){
    if(argc!=3 && !(argc==4 && std::strcmp(args[3],"--legacy-fan")==0))return 2;
    try{
        // SM5 needs the legacy spelling for a typed constant buffer. The material code and layout are untouched.
        std::array<std::filesystem::path,2> adapted{};
        for(int i=0;i<2;++i){
            auto source=std::filesystem::path(args[1+i]);auto out=std::filesystem::path("generated/landscape_test")/(i?"current_sm5":"baseline_sm5");
            std::filesystem::create_directories(out);adapted[i]=out;
            for(auto file:{"Object3d.hlsli","ScenicWaterSurface.hlsli","FarmScenicStream.PS.hlsl"})
                if(std::filesystem::exists(source/file))std::filesystem::copy_file(source/file,out/file,std::filesystem::copy_options::overwrite_existing);
            std::ifstream in(source/"FarmScenicPond.PS.hlsl");std::string data{std::istreambuf_iterator<char>(in),{}};
            for(const auto& [a,b]:std::array<std::pair<std::string,std::string>,2>{{
                {"ConstantBuffer<DirectionalLight> sun : register(b1);","cbuffer TestSun:register(b1){DirectionalLight sun;};"},
                {"ConstantBuffer<Camera> eye : register(b2);","cbuffer TestEye:register(b2){Camera eye;};"}}}){
                data.replace(data.find(a),a.size(),b);
            }
            std::ofstream(out/"FarmScenicPond.PS.hlsl")<<data;
        }
        Oracle oracle(argc==4);int worst=0;
        for(bool stream:{false,true})for(float night:{0.f,1.f})for(float phase:{.12f,2.65f}){
            auto file=stream?"FarmScenicStream.PS.hlsl":"FarmScenicPond.PS.hlsl";
            auto a=oracle.draw(adapted[0]/file,stream,phase,night);
            auto b=oracle.draw(adapted[1]/file,stream,phase,night);
            int lo=255,hi=0;
            for(size_t i=0;i<b.size();++i){worst=std::max(worst,std::abs(a[i]-b[i]));
                if(i<width*height*4 && i%4==0){lo=std::min(lo,int(b[i]));hi=std::max(hi,int(b[i]));}
                if(i%4==3 && b[i]!=255)throw std::runtime_error("pass did not cover target");}
            if(hi-lo<8)throw std::runtime_error("blank or flat colour target");
        }
        std::printf("8 pond/current, day/night, animated comparisons: max colour/normal error %d/255\n",worst);
        int deepError=0;
        auto reference=oracle.draw(adapted[0]/"FarmScenicPond.PS.hlsl",false,2.65f,0,true);
        auto design=oracle.draw(std::filesystem::path(args[2])/"LandscapeWorld.PS.hlsl",false,2.65f,0,true,true);
        for(size_t i=0;i<reference.size()/2;++i)deepError=std::max(deepError,std::abs(reference[i]-design[i]));
        std::printf("Editor daylight deep water vs normal daylight: max colour error %d/255\n",deepError);
        auto shader=std::filesystem::path(args[2])/"LandscapeWorld.PS.hlsl";
        int seam=0,animated=0,edge=0;std::vector<unsigned char> previous;
        for(float phase:{.12f,2.65f}){
            auto a=oracle.draw(shader,true,phase,0,false,true);
            auto b=oracle.draw(shader,true,phase,0,false,true,1);
            auto left=oracle.draw(shader,true,phase,0,false,true,0,-.00004f);
            auto right=oracle.draw(shader,true,phase,0,false,true,1,.00004f);
            for(size_t i=0;i<a.size()/2;++i){
                if(i%4==3 && (a[i]!=255 || b[i]!=255))throw std::runtime_error("missing water coverage");
                seam=std::max(seam,std::abs(a[i]-b[i]));
                edge=std::max(edge,std::abs(left[i]-right[i]));
                if(!previous.empty())animated=std::max(animated,std::abs(a[i]-previous[i]));
            }
            previous=std::move(a);
        }
        std::printf("Editor moving water, same world samples with different triangle gradients and tile origins: max %d/255\n",seam);
        std::printf("Across a cell boundary (0.00008 world units): max %d/255; animation signal %d/255\n",edge,animated);
        if(argc==3){
            auto sheet=[&](int mode,float t){return oracle.draw(shader,true,t,0,false,true,0,0,mode);};
            const auto fall=sheet(1,.12f),later=sheet(1,.5f),flat=sheet(0,.12f),dry=sheet(2,.12f);
            int covered=0,changing=0;
            for(size_t i=0;i<width*height*4;i+=4){
                if(flat[i+3] || dry[i+3])throw std::runtime_error("phantom sheet on flat or dry edge");
                if(fall[i+3]){++covered;if(std::abs(int(fall[i])-int(later[i]))>4)++changing;}
            }
            const auto shallow=oracle.draw(shader,true,.12f,0,false,true,0,0,-1,.25f);
            const auto pool=oracle.draw(shader,true,.12f,0,false,true,0,0,-1,1.8f);
            int darkened=0;for(size_t i=0;i<width*height*4;i+=4)if(int(shallow[i])-int(pool[i])>4)++darkened;
            std::printf("Vertical sheet pixels %d, animated %d, depth-darkened %d; flat/dry pixels 0\n",covered,changing,darkened);
            if(covered<1500 || changing<500 || darkened<500)return 1;
        }
        return worst>1 || deepError>1 || seam>1 || edge>3 || animated<8;
    }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
}
