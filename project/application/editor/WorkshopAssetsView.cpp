#include "editor/WorkshopAssetsView.h"
#include "editor/WorkshopControls.h"
#include "editor/FarmRuleReference.h"
#include <set>
#include <algorithm>
#include <cmath>

namespace editor {
namespace fs=std::filesystem;
WorkshopAssetsView::WorkshopAssetsView(fs::path root):root_(std::move(root)){}
void WorkshopAssetsView::Refresh(){
    if(scanning_.valid() || root_.empty())return;
    try{scanning_=std::async(std::launch::async,assets::Scan,root_/"project/Resources");}
    catch(const std::exception& e){issue_=e.what();}
}
void WorkshopAssetsView::Select(const fs::path& path){
    selected_=path;frame_={};orbit_={};issue_.clear();dirty_=!path.empty();resetImport_=true;
}
void WorkshopAssetsView::Tick(){
    using namespace std::chrono_literals;
    if(!started_){started_=true;Refresh();}
    if(scanning_.valid() && scanning_.wait_for(0s)==std::future_status::ready){
        try{
            catalog_=scanning_.get();
            relist_=true;
            auto pick=std::find(catalog_.paths.begin(),catalog_.paths.end(),selected_);
            if(pick==catalog_.paths.end())pick=std::find(catalog_.paths.begin(),catalog_.paths.end(),fs::path("farm/crop_carrot.obj"));
            if(pick==catalog_.paths.end())pick=catalog_.paths.begin();
            Select(pick==catalog_.paths.end()?fs::path{}:*pick);
            folder_=selected_.parent_path();
        }catch(const std::exception& e){issue_=e.what();}
    }
    if(rendering_.valid() && rendering_.wait_for(0s)==std::future_status::ready){
        try{
            auto done=rendering_.get();
            if(inFlight_==selected_ && !resetImport_){frame_=std::move(done);issue_.clear();}
        }catch(const std::exception& e){if(inFlight_==selected_ && !resetImport_)issue_=e.what();}
    }
    if(!dirty_ || rendering_.valid() || selected_.empty())return;
    dirty_=false;inFlight_=selected_;resetImport_=false;
    try{
        rendering_=std::async(std::launch::async,[model=frame_.mesh,file=root_/"project/Resources"/selected_,orbit=orbit_]{
            Frame f;f.mesh=model?model:std::make_shared<assets::Mesh>(assets::Import(file));
            f.runs=assets::Raster(*f.mesh,orbit);return f;
        });
    }catch(const std::exception& e){issue_=e.what();}
}
void WorkshopAssetsView::ListFolder(){
    if(!relist_ && listedFolder_==folder_ && listedQuery_==query_.data())return;
    items_.clear();listedFolder_=folder_;listedQuery_=query_.data();relist_=false;
    std::set<fs::path> listed;
    for(const auto& path:catalog_.paths){
        if(listedQuery_.empty() && path.parent_path()!=folder_){
            auto rel=path.lexically_relative(folder_);
            if(rel.empty() || *rel.begin()==".." || !rel.has_parent_path())continue;
            auto target=folder_/ *rel.begin();
            if(listed.insert(target).second)items_.push_back({target,assets::Utf8(target.filename())+" /",assets::Utf8(target),true});
        }else{
            auto full=assets::Utf8(path);
            if(rulelab::ContainsFolded(full,listedQuery_))items_.push_back({path,listedQuery_.empty()?assets::Utf8(path.filename()):full,full,false});
        }
    }
    std::stable_partition(items_.begin(),items_.end(),[](const Item& i){return i.directory;});
}
void WorkshopAssetsView::Browser(){
    ImGui::SeparatorText("プロジェクト");
    if(ImGui::SmallButton("Resources")){folder_.clear();query_[0]=0;}
    fs::path prefix;
    const auto current=folder_;
    for(const auto& part:current){
        prefix/=part;
        if(ImGui::GetContentRegionAvail().x>110)ImGui::SameLine();
        auto label=assets::Utf8(part);ImGui::PushID(assets::Utf8(prefix).c_str());
        if(ImGui::SmallButton(label.c_str())){folder_=prefix;query_[0]=0;}ImGui::PopID();
    }
    ImGui::SetNextItemWidth(-1);ImGui::InputTextWithHint("##assetQuery","全フォルダーからOBJを検索",query_.data(),query_.size());
    ImGui::TextDisabled("OBJ  %zu 件",catalog_.paths.size());ImGui::SameLine();
    ImGui::BeginDisabled(scanning_.valid());
    if(ImGui::SmallButton("再読込"))Refresh();ImGui::EndDisabled();
    if(scanning_.valid())ImGui::TextUnformatted("一覧を読込中");
    if(!catalog_.issue.empty())ImGui::TextWrapped("%s",catalog_.issue.c_str());
    if(ImGui::BeginChild("##assetsList",{0,ImGui::GetContentRegionAvail().y>200?ImGui::GetContentRegionAvail().y-2:150.f},ImGuiChildFlags_Borders)){
        ListFolder();
        ImGuiListClipper clip;clip.Begin(int(items_.size()));
        while(clip.Step())for(int i=clip.DisplayStart;i<clip.DisplayEnd;++i){
            const auto& item=items_[i];
            if(ImGui::Selectable(item.label.c_str(),selected_==item.path)){
                if(item.directory)folder_=item.path;else Select(item.path);
            }
            workshop::Tip(item.tip.c_str());
        }
        if(items_.empty() && !scanning_.valid())ImGui::TextUnformatted("該当するOBJなし");
    }ImGui::EndChild();
}
void WorkshopAssetsView::Viewport(){
    ImGui::SeparatorText("形状プレビュー");
    if(ImGui::Checkbox("辺を表示",&orbit_.edges))dirty_=true;
    ImGui::SameLine();if(ImGui::SmallButton("視点を戻す")){orbit_={};dirty_=true;}
    const float width=std::max(1.f,ImGui::GetContentRegionAvail().x);
    const float h=std::clamp(width*.85f,160.f,360.f);
    auto p=ImGui::GetCursorScreenPos();ImGui::InvisibleButton("##orbit",{width,h});
    auto& io=ImGui::GetIO();
    if(ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)){
        orbit_.yaw+=.012f*io.MouseDelta.x;orbit_.pitch=std::clamp(orbit_.pitch+.012f*io.MouseDelta.y,-1.5f,1.5f);
        dirty_|=io.MouseDelta.x!=0 || io.MouseDelta.y!=0;
    }
    if(ImGui::IsItemHovered() && io.MouseWheel!=0){
        orbit_.zoom=std::clamp(orbit_.zoom*std::pow(1.15f,io.MouseWheel),.4f,3.f);dirty_=true;
    }
    workshop::Tip("左ドラッグ：回転　ホイール：拡大・縮小");
    auto* draw=ImGui::GetWindowDrawList();ImVec2 end{p.x+width,p.y+h};
    draw->AddRectFilled(p,end,workshop::tone::sidebar);draw->PushClipRect(p,end,true);
    constexpr ImU32 grid=IM_COL32(206,218,221,255);
    for(float x=p.x+16;x<end.x;x+=24)draw->AddLine({x,p.y},{x,end.y},grid);
    for(float y=p.y+16;y<end.y;y+=24)draw->AddLine({p.x,y},{end.x,y},grid);
    const float size=std::min(width,h),s=size/assets::resolution;
    const ImVec2 at{p.x+(width-size)*.5f,p.y+(h-size)*.5f};
    for(const auto& run:frame_.runs){
        const int k=run.tone;
        const ImU32 col=k==1?workshop::tone::ink:IM_COL32(53+5*k,46+4*k,45+3*k,255);
        draw->AddRectFilled({at.x+run.x*s,at.y+run.y*s},{at.x+(run.x+run.len)*s,at.y+(run.y+1)*s},col);
    }
    draw->PopClipRect();
    if(rendering_.valid())ImGui::TextDisabled("表示を更新中…");
    if(!issue_.empty())ImGui::TextWrapped("%s",issue_.c_str());
}
void WorkshopAssetsView::Inspector(){
    ImGui::SeparatorText("選択中のOBJ");
    if(selected_.empty()){ImGui::TextUnformatted("未選択");return;}
    const auto relative=fs::path("project/Resources")/selected_;
    ImGui::TextWrapped("%s /",assets::Utf8(relative.parent_path()).c_str());
    ImGui::TextWrapped("%s",assets::Utf8(relative.filename()).c_str());
    if(ImGui::SmallButton("絶対パスをコピー"))ImGui::SetClipboardText(assets::Utf8(root_/relative).c_str());
    workshop::Tip(assets::Utf8(root_/relative).c_str());
    if(!frame_.mesh)return;
    const auto& m=*frame_.mesh;
    ImGui::Text("読込頂点  %zu    三角形  %zu",m.vertices.size(),m.faces.size());
    ImGui::Text("メッシュ  %u    %.1f KiB",m.parts,double(m.bytes)/1024);
    ImGui::Text("寸法 XYZ   %.3g / %.3g / %.3g",m.extent.x,m.extent.y,m.extent.z);
    ImGui::TextDisabled("読み取り専用  /  材質・テクスチャなし");
}
}
