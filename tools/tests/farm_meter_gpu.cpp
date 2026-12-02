#include "base/DirectXCommon.h"
#include "Game.h"
#include "base/SrvManager.h"
#include "2d/SpriteCommon.h"
#include "2d/TextureManager.h"
#include "farm/ui/FarmRuntimeUI.h"
#include "farm/ui/FarmMenuView.h"
#include "farm/ui/FarmControlGuideView.h"
#include "farm/ui/FarmPestView.h"
#include "farm/ui/FarmQualityView.h"
#include "farm/ui/FarmFieldActionView.h"
#include "farm/ui/FarmTerrainView.h"
#include "farm/system/FarmBedMeter.h"
#include <d3d12sdklayers.h>
#include <psapi.h>
#pragma comment(lib,"psapi.lib")
#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;
using namespace Microsoft::WRL;
void Require(bool ok, const char* what) { if (!ok) throw std::runtime_error(what); }
void Ok(HRESULT hr, const char* what) { Require(SUCCEEDED(hr), what); }
double Us(Clock::duration d) { return std::chrono::duration<double,std::micro>(d).count(); }

struct Sample { UINT64 begin, end; D3D12_QUERY_DATA_PIPELINE_STATISTICS stats; };
struct Queries {
    ComPtr<ID3D12QueryHeap> times, stats;
    ComPtr<ID3D12Resource> readback;
    UINT64 hz = 0;
    explicit Queries(DirectXCommon& dx) {
        auto* device = dx.GetDevice();
        D3D12_QUERY_HEAP_DESC q{D3D12_QUERY_HEAP_TYPE_TIMESTAMP, 2, 0};
        Ok(device->CreateQueryHeap(&q, IID_PPV_ARGS(&times)), "timestamp heap");
        q = {D3D12_QUERY_HEAP_TYPE_PIPELINE_STATISTICS, 1, 0};
        Ok(device->CreateQueryHeap(&q, IID_PPV_ARGS(&stats)), "statistics heap");
        D3D12_HEAP_PROPERTIES heap{D3D12_HEAP_TYPE_READBACK};
        D3D12_RESOURCE_DESC desc{};
        desc.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER; desc.Width=sizeof(Sample);
        desc.Height=desc.DepthOrArraySize=desc.MipLevels=desc.SampleDesc.Count=1;
        desc.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        Ok(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,D3D12_RESOURCE_STATE_COPY_DEST,
            nullptr,IID_PPV_ARGS(&readback)), "readback buffer");
        Ok(dx.GetCommandQueue()->GetTimestampFrequency(&hz),"timestamp frequency");
        Require(hz!=0,"zero timestamp frequency");
    }
    void Begin(ID3D12GraphicsCommandList* cmd) {
        cmd->BeginQuery(stats.Get(),D3D12_QUERY_TYPE_PIPELINE_STATISTICS,0);
        cmd->EndQuery(times.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);
    }
    void End(ID3D12GraphicsCommandList* cmd) {
        cmd->EndQuery(times.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);
        cmd->EndQuery(stats.Get(),D3D12_QUERY_TYPE_PIPELINE_STATISTICS,0);
        cmd->ResolveQueryData(times.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,readback.Get(),0);
        cmd->ResolveQueryData(stats.Get(),D3D12_QUERY_TYPE_PIPELINE_STATISTICS,0,1,readback.Get(),offsetof(Sample,stats));
    }
    Sample ReadAfterFence() const {
        void* p=nullptr;
        D3D12_RANGE read{0,sizeof(Sample)}, wrote{};
        Ok(readback->Map(0,&read,&p),"read results");
        Sample sample{};
        memcpy(&sample,p,sizeof(sample)); readback->Unmap(0,&wrote);
        Require(sample.end>=sample.begin,"timestamp order");
        return sample;
    }
};
void InspectMessages(ID3D12InfoQueue* info,std::ostream& log) {
    if (!info) return;
    unsigned warnings=0, errors=0;
    const auto count=info->GetNumStoredMessagesAllowedByRetrievalFilter();
    for (UINT64 i=0;i<count;++i) {
        SIZE_T size=0; Ok(info->GetMessage(i,nullptr,&size),"message size");
        std::vector<unsigned char> bytes(size);
        auto* m=reinterpret_cast<D3D12_MESSAGE*>(bytes.data());
        Ok(info->GetMessage(i,m,&size),"message");
        if (m->Severity <= D3D12_MESSAGE_SEVERITY_WARNING) {
            log << "message " << m->ID << ": " << m->pDescription << '\n';
            if (m->Severity==D3D12_MESSAGE_SEVERITY_WARNING) ++warnings; else ++errors;
        }
    }
    log<<"warnings="<<warnings<<" errors="<<errors<<" discarded="<<info->GetNumMessagesDiscardedByMessageCountLimit()<<std::endl;
    Require(!errors && !warnings && !info->GetNumMessagesDiscardedByMessageCountLimit(),"validation diagnostics");
}
struct Beds {
    farm::FarmGrid grid;
    FarmEconomySystem economy;
    FarmGrowthSystem growth;
    FarmToolActionSystem tools;
    Beds() {
        Require(grid.Initialize(2,1),"fixture grid");
        economy.Initialize({}); growth.Initialize(); tools.Initialize({});
        farm::FarmTile t;
        t.state=farm::FarmTileState::Planted; t.crop=farm::CropType::Carrot; t.growth=1.f; t.moisture=.5f;
        Require(grid.SetTile(0,t),"normal bed"); t.moisture=1.f;
        Require(grid.SetTile(1,t),"excess bed");
    }
    farmui::View::BedMark At(int frame,bool diagnostics) {
        const int action=diagnostics ? frame%6 : 1;
        const int index=action>=2 && action<=4 ? 1 : 0;
        Require(grid.SelectTile(index) || grid.GetSelectedIndex()==index,"select bed");
        if (action==3) Require(tools.ApplyTool(grid,FarmTool::Harvest,farm::CropType::Carrot,economy),"harvest");
        if (action==4) Require(tools.Undo(),"undo harvest");
        const auto m=farm::ReadBedMeter(grid,index,growth,tools,economy);
        Require(m && ((action==3) ? m->growthStep==-1 : (m->growthStep==20 && m->harvestable)),"project real bed");
        return {{index?600.f:700.f,320,25,25},m->harvestable?farmui::HUDIcon::HarvestBasket:farmui::HUDIcon::WaterDrop,
            m->moisture,m->excess,false,index,true,m->growthStep,m->harvestable};
    }
};
}

namespace {
thread_local Queries* activeFrameQueries=nullptr;
thread_local Clock::time_point beforePresent;
}
void EndFarmTestFrame(ID3D12GraphicsCommandList* list) {
    if(activeFrameQueries){activeFrameQueries->End(list);beforePresent=Clock::now();}
}
int WINAPI WinMain(HINSTANCE,HINSTANCE,LPSTR arg,int) {
    const std::string_view mode(arg ? arg : "");
    const auto dir=std::filesystem::current_path().generic_string();
    const bool field=mode.empty() && dir.find("/generated/tutorial_meter_phase1/")!=std::string::npos &&
        dir.ends_with("-field-gbv/run");
    const bool fieldPerf=mode.empty() && dir.find("/generated/tutorial_meter_phase1/")!=std::string::npos &&
        dir.ends_with("-field-perf/run");
    const bool demo=mode=="demo" || mode=="demo-gbv";
    const bool practical=mode=="practical" || mode=="practical-gbv";
    const bool gbv=mode=="gbv" || mode=="demo-gbv" || mode=="practical-gbv" || field;
    const bool news=mode=="news";
    const bool disease=mode=="disease";
    const bool fair=mode=="fair";
    if ((!gbv && !fieldPerf && mode!="release" && !news && !disease && !fair && !demo && !practical) || !std::filesystem::is_directory("Resources/ui") ||
        dir.find("/generated/")==std::string::npos) return 2;
    std::ofstream log(practical?(gbv?"practical-gbv.log":"practical.log"):demo?(gbv?"demo-gbv.log":"demo.log"):field?"meter-field.log":gbv?"meter-gbv.log":news?"news-release.log":disease?"disease-release.log":fair?"fair-release.log":"meter-release.log");
    std::ofstream csv(practical?(gbv?"practical-gbv.csv":"practical.csv"):demo?(gbv?"demo-gbv.csv":"demo.csv"):field?"meter-field.csv":gbv?"meter-gbv.csv":news?"news-release.csv":disease?"disease-release.csv":fair?"fair-release.csv":"meter-release.csv");
    if (!log || !csv) return 2;
    try {
        if(fieldPerf){
            Game game; game.Initialize();
            auto* dx=game.GetDxCommon();
            Require(dx && dx->GetCommandList(),"frame profiling init");
            {
                Queries q(*dx);
                ComPtr<IDXGIFactory4> factory; ComPtr<IDXGIAdapter3> adapter;
                Ok(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"frame factory");
                Ok(factory->EnumAdapterByLuid(dx->GetDevice()->GetAdapterLuid(),IID_PPV_ARGS(&adapter)),"frame adapter");
                DXGI_ADAPTER_DESC1 adapterDesc{}; Ok(adapter->GetDesc1(&adapterDesc),"frame adapter name");
                char name[512]{};
                Require(WideCharToMultiByte(CP_UTF8,0,adapterDesc.Description,-1,name,sizeof(name),nullptr,nullptr)>0,"frame adapter name");
                log<<"gpu="<<name<<" gbv=0 width="<<game.GetWinApp()->GetClientWidth()<<" height="<<game.GetWinApp()->GetClientHeight()<<std::endl;
                std::ofstream memory("full-memory.csv");
                memory<<"utc_ms,local_usage_bytes,working_bytes,private_bytes\n";
                std::ofstream frames("full-frame.csv");
                Require(frames.good(),"frame output");
                frames<<"frame,utc_ms,update_us,cpu_record_us,frame_us,gpu_us,srv,texture_bytes,triangles\n";
                unsigned n=0;
                while(true){
                    const auto start=Clock::now();
                    game.Update(); if(game.IsEndRequest()) break;
                    const auto record=Clock::now();
                    activeFrameQueries=&q;
                    q.Begin(dx->GetCommandList()); game.Draw(); activeFrameQueries=nullptr;
                    const auto end=Clock::now();
                    const auto sample=q.ReadAfterFence();
                    Require(beforePresent>=record && beforePresent<=end,"missing game draw marker");
                    frames<<++n<<','<<std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::system_clock::now().time_since_epoch()).count()<<','<<Us(record-start)<<','
                        <<Us(beforePresent-record)<<','<<Us(end-start)<<','<<1000000.0*(sample.end-sample.begin)/q.hz<<','
                        <<game.GetSrvManager()->GetAllocatedCount()<<','<<game.GetTextureManager()->GetStatistics().estimatedGpuBytes
                        <<','<<sample.stats.IAPrimitives<<'\n';
                    if(n%60==0) {
                        frames.flush();
                        DXGI_QUERY_VIDEO_MEMORY_INFO mem{};
                        PROCESS_MEMORY_COUNTERS_EX pm{}; pm.cb=sizeof(pm);
                        if(SUCCEEDED(adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&mem)) &&
                           GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pm),sizeof(pm)))
                            memory<<std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count()
                                <<','<<mem.CurrentUsage<<','<<pm.WorkingSetSize<<','<<pm.PrivateUsage<<std::endl;
                    }
                }
            }
            game.Finalize(); log<<"PASS full-frame instrumentation"<<std::endl; return 0;
        }
        ComPtr<ID3D12Debug1> debugger;
        if (gbv) {
            Ok(D3D12GetDebugInterface(IID_PPV_ARGS(&debugger)),"Debug Layer unavailable");
            debugger->EnableDebugLayer(); debugger->SetEnableGPUBasedValidation(TRUE);
        }
        if (field) {
            ComPtr<ID3D12InfoQueue> queue;
            ComPtr<ID3D12DebugDevice> debugDevice;
            unsigned frames=0;
            {
            Game game; game.Initialize();
            auto* device=game.GetDxCommon()->GetDevice();
            Ok(device->QueryInterface(IID_PPV_ARGS(&queue)),"game info queue");
            Ok(device->QueryInterface(IID_PPV_ARGS(&debugDevice)),"debug device");
            csv<<"frame,srv,texture_bytes\n";
            while (true) {
                game.Update(); if (game.IsEndRequest()) break;
                game.Draw(); ++frames;
                if (frames%60==0) csv<<frames<<','<<game.GetSrvManager()->GetAllocatedCount()<<','
                    <<game.GetTextureManager()->GetStatistics().estimatedGpuBytes<<std::endl;
            }
            Ok(device->GetDeviceRemovedReason(),"game device removed");
            game.Finalize();
            }
            log<<"gbv=1 game_frames="<<frames<<std::endl;
            InspectMessages(queue.Get(),log);
            queue->ClearStoredMessages();
            Ok(debugDevice->ReportLiveDeviceObjects(D3D12_RLDO_FLAGS(D3D12_RLDO_DETAIL|D3D12_RLDO_IGNORE_INTERNAL)),"report live objects");
            unsigned children=0;
            for(UINT64 i=0;i<queue->GetNumStoredMessagesAllowedByRetrievalFilter();++i){
                SIZE_T n=0; Ok(queue->GetMessage(i,nullptr,&n),"live message size");
                std::vector<unsigned char> bytes(n);
                auto* message=reinterpret_cast<D3D12_MESSAGE*>(bytes.data());
                Ok(queue->GetMessage(i,message,&n),"live message");
                log<<"live: "<<message->pDescription<<'\n';
                if(message->ID!=D3D12_MESSAGE_ID_LIVE_DEVICE && message->ID!=D3D12_MESSAGE_ID_LIVE_OBJECT_SUMMARY) ++children;
            }
            log<<"live_child_messages="<<children<<std::endl;
            Require(!children,"live children after game destruction");
            log<<"PASS"<<std::endl; return 0;
        }
        WinApp window; window.Initialize();
        Require(window.GetHwnd()!=nullptr,"create test window");
        DirectXCommon dx; dx.Initialize(&window);
        auto* device=dx.GetDevice();
        ComPtr<ID3D12InfoQueue> info;
        if (gbv) Ok(device->QueryInterface(IID_PPV_ARGS(&info)),"GBV info queue");
        ComPtr<IDXGIFactory4> factory; ComPtr<IDXGIAdapter3> adapter;
        Ok(CreateDXGIFactory1(IID_PPV_ARGS(&factory)),"DXGI factory");
        Ok(factory->EnumAdapterByLuid(device->GetAdapterLuid(),IID_PPV_ARGS(&adapter)),"selected adapter");
        DXGI_ADAPTER_DESC1 adapterDesc{}; Ok(adapter->GetDesc1(&adapterDesc),"adapter name");
        char name[512]{};
        Require(WideCharToMultiByte(CP_UTF8,0,adapterDesc.Description,-1,name,sizeof(name),nullptr,nullptr)>0,"adapter name conversion");
        log<<"gpu="<<name<<" width="<<window.GetClientWidth()
            <<" height="<<window.GetClientHeight()<<" gbv="<<gbv<<std::endl;
        SrvManager srv; srv.Initialize(&dx);
        auto* textures=TextureManager::GetInstance();
        Require(textures->Initialize(&dx,&srv),"texture manager");
        SpriteCommon common; common.Initialize(&dx);
        Queries queries(dx);
        csv<<"cycle,frame,on,cpu_draw_us,gpu_draw_us,frame_us,triangles,ps_invocations,srv\n";
        unsigned active=0, released=0;
        for (int cycle=0;cycle<3;++cycle) {
            auto ui=std::make_unique<farmui::RuntimeUI>();
            Require(ui->Initialize(&common),"initialize actual farm HUD");
            if(demo){
                const auto before=srv.GetAllocatedCount();
                const auto bytes=textures->GetStatistics().estimatedGpuBytes;
                const auto memory=[&](){
                    PROCESS_MEMORY_COUNTERS_EX pm{}; pm.cb=sizeof(pm);
                    DXGI_QUERY_VIDEO_MEMORY_INFO vm{};
                    Require(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pm),sizeof(pm)),"process memory");
                    Ok(adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&vm),"adapter memory");
                    return std::pair{static_cast<long long>(pm.PrivateUsage),static_cast<long long>(vm.CurrentUsage)};
                };
                const auto idle=memory();
                const auto start=Clock::now();
                Require(ui->PrepareWaterDemo(),"missing or invalid experiment sheet");
                const double first=Us(Clock::now()-start);
                const auto warm=Clock::now();
                Require(ui->PrepareWaterDemo(),"cached guide texture");
                const auto cached=Us(Clock::now()-warm);
                const auto loaded=memory();
                log<<"load_us="<<first<<" reopen_us="<<cached<<" extra_srv="<<srv.GetAllocatedCount()-before
                   <<" extra_texture_bytes="<<textures->GetStatistics().estimatedGpuBytes-bytes
                   <<" process_private_delta="<<loaded.first-idle.first<<" dxgi_local_delta="<<loaded.second-idle.second<<std::endl;
            }
            const auto expected=srv.GetAllocatedCount();
            if (cycle==0) active=expected;
            Require(active==expected,"scene entry descriptor count drift");
            farmui::View view{};
            Beds beds;
            const int frames=gbv?20:120;
            for (int n=0;n<frames;++n) {
                Require(!window.ProcessMessage(),"window closed");
                // Timing always projects the same ripe bed, changing visibility only (ABBA).
                const bool on=gbv ? n%6!=0 : (n%4==1 || n%4==2);
                if(practical){
                    view={};
                    farmui::BuildPlayQuickView(view,false,true);
                    if(on) {
                        view.Outline(farmui::Action::TerrainField);
                        farmui::BuildFungicideTargetView(view,FarmFungicideSystem::Status::Protected,2,true,true,12.f);
                    }
                }else if(demo){
                    view={};
                    farmui::BuildWaterDemo(view,n%16);
                    view.demoAvailable=on; // Identical board; only the single sheet draw differs.
                }else{
                    view.bedMarks[0]=beds.At(n,gbv);
                    view.bedMarkCount=on?1:0;
                }
                if (news) {
                    view={}; farmui::MenuOverviewState menu{}; menu.unlocked=true;
                    if (on) menu.news=farm::FarmProgressLessons::Note::BothCrops;
                    farmui::BuildMenuShell(view,0,false,false,false,farmui::Label::Ready);
                    farmui::BuildMenuOverview(view,menu);
                }
                if (disease) {
                    view={};
                    farmui::BuildPestView(view,6,false,true,2,true,on);
                }
                if (fair) {
                    view={};
                    farmui::BuildContestDayNoticeView(view,30,on ? farmui::Label::FairBoth : farmui::Label::Ready);
                }
                const auto frame=Clock::now();
                dx.BeginSwapChainRenderTarget(); srv.PreDraw(); common.PreDraw();
                auto* cmd=dx.GetCommandList(); queries.Begin(cmd);
                const auto begin=Clock::now(); ui->Draw(view,{-1,-1}); const auto end=Clock::now();
                queries.End(cmd); dx.PostDraw(); // PostDraw waits on this direct queue's frame fence.
                const auto submitted=Clock::now();
                Ok(device->GetDeviceRemovedReason(),"device removed");
                const auto s=queries.ReadAfterFence();
                Require(!on || (s.stats.IAPrimitives>=4 && s.stats.PSInvocations>0),"visible meter submitted no fragments");
                Require(srv.GetAllocatedCount()==expected,"frame descriptor drift");
                csv<<cycle<<','<<n<<','<<on<<','<<Us(end-begin)<<','<<(s.end-s.begin)*1e6/queries.hz<<','
                    <<Us(submitted-frame)<<','<<s.stats.IAPrimitives<<','<<s.stats.PSInvocations<<','<<expected<<'\n';
            }
            DXGI_QUERY_VIDEO_MEMORY_INFO memory{};
            Ok(adapter->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&memory),"local video memory");
            const auto live=textures->GetStatistics();
            ui.reset(); textures->ReleaseSceneTextures();
            if (cycle==0) released=srv.GetAllocatedCount();
            Require(released==srv.GetAllocatedCount(),"scene release descriptor count drift");
            log<<"cycle="<<cycle<<" active_srv="<<active<<" released_srv="<<released<<" textures="<<live.texture2DCount
                <<" texture_bytes="<<live.estimatedGpuBytes<<" adapter_process_local_bytes="<<memory.CurrentUsage<<std::endl;
        }
        textures->Finalize();
        InspectMessages(info.Get(),log);
        window.Finalize(); log<<"PASS"<<std::endl; return 0;
    } catch (const std::exception& e) {log<<"FAIL: "<<e.what()<<std::endl; return 1;}
}
