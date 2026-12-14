#include "editor/FarmRuleWindow.h"
#include "editor/WorkshopControls.h"
#include "externals/imgui/imgui_internal.h"

namespace editor {
namespace {
using workshop::Panel;
const char* Title(Panel p){return workshop::titles[static_cast<unsigned>(p)];}
ImGuiWindowClass PanelClass(){
    ImGuiWindowClass c;
    c.ClassId=ImHashStr("FarmWorkshop.PanelClass");
    c.DockingAllowUnclassed=false;
    return c;
}
void BuildLayout(ImGuiID root,const ImVec2& size){
    ImGui::DockBuilderRemoveNode(root);
    ImGui::DockBuilderAddNode(root,ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(root,size);
    ImGuiID main,right,top,bottom;
    ImGui::DockBuilderSplitNode(root,ImGuiDir_Right,.30f,&right,&main);
    ImGui::DockBuilderSplitNode(right,ImGuiDir_Down,.34f,&bottom,&top);
    for(auto p:{Panel::Code,Panel::Experiment,Panel::Preview})ImGui::DockBuilderDockWindow(Title(p),main);
    for(auto p:{Panel::Reference,Panel::Files})ImGui::DockBuilderDockWindow(Title(p),top);
    ImGui::DockBuilderDockWindow(Title(Panel::Inspector),bottom);
    ImGui::DockBuilderFinish(root);
}
}
void FarmRuleWindow::Reveal(Panel p){
    visible_|=workshop::Bit(p);
    reveal_|=workshop::Bit(p);
}
void FarmRuleWindow::Draw(bool& open){
    workspace_.Poll();
    workshop::Palette colors;
    constexpr float scale[]={1.f,1.15f,1.3f};
    ImGui::PushFont(nullptr,ImGui::GetStyle().FontSizeBase*scale[textScale_]);
    const auto* vp=ImGui::GetMainViewport();
    ImGui::SetNextWindowViewport(vp->ID);
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    constexpr auto flags=ImGuiWindowFlags_NoDocking|ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoMove|
        ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBringToFrontOnFocus;
    const bool shown=ImGui::Begin("畑ルール工房###GardenRuleWorkshop",&open,flags);
    if(shown && open){
        bool reset=false;
        if(ImGui::Button("パネル"))ImGui::OpenPopup("##windows");
        if(ImGui::BeginPopup("##windows")){
            for(unsigned i=0;i<workshop::titles.size();++i){
                auto p=static_cast<Panel>(i);
                if(ImGui::MenuItem(Title(p),nullptr,(visible_ & workshop::Bit(p))!=0))Reveal(p);
            }
            ImGui::Separator();
            reset=ImGui::MenuItem("工房の配置を初期化");
            ImGui::EndPopup();
        }
        ImGui::SameLine();
        if(ImGui::Button("OBJ素材を開く")){
            Reveal(Panel::Files);Reveal(Panel::Inspector);Reveal(Panel::Preview);
        }
        workshop::Tip("一覧・プレビュー・情報を表示");
        ImGui::SameLine();ImGui::SetNextItemWidth(ImGui::CalcTextSize("文字 130%").x+ImGui::GetFrameHeight()+10.f);
        ImGui::Combo("##textScale",&textScale_,"文字 100%\0文字 115%\0文字 130%\0");
        const auto dock=ImGui::GetID("WorkshopDockSpace");
        if(reset || !ImGui::DockBuilderGetNode(dock)){
            if(reset){visible_=workshop::initialPanels;reveal_=0;}
            if(visible_ & workshop::Bit(Panel::Code))Reveal(Panel::Code);
            const auto size=ImGui::GetContentRegionAvail();
            BuildLayout(dock,{ImMax(1.f,size.x),ImMax(1.f,size.y)});
        }
        const auto cls=PanelClass();
        ImGui::DockSpace(dock,{},ImGuiDockNodeFlags_None,&cls);
    }
    ImGui::End();
    if(shown && open){
        bool assetsUpdated=false;
        for(unsigned i=0;i<workshop::titles.size();++i)
            if(visible_ & (1u<<i))DrawPanel(static_cast<Panel>(i),assetsUpdated);
    }
    ImGui::PopFont();
}
void FarmRuleWindow::DrawPanel(Panel p,bool& assetsUpdated){
    const auto bit=workshop::Bit(p);
    const auto cls=PanelClass();
    ImGui::SetNextWindowClass(&cls);
    const bool requested=(reveal_ & bit)!=0;
    if(requested)ImGui::SetNextWindowFocus();
    ImGui::SetNextWindowSize({520,390},ImGuiCond_FirstUseEver);
    bool open=true;
    if(p==Panel::Reference)ImGui::PushStyleColor(ImGuiCol_WindowBg,workshop::tone::sidebar);
    const bool shown=ImGui::Begin(Title(p),&open,ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_HorizontalScrollbar|ImGuiWindowFlags_NoFocusOnAppearing);
    if(requested){
        auto* w=ImGui::GetCurrentWindow();
        // A reopened panel joins the dock tab bar one frame after its first Begin.
        if(!w->DockId || w->DockTabIsVisible)reveal_ &= ~bit;
        else if(auto* bar=w->DockNode?w->DockNode->TabBar:nullptr;bar && ImGui::TabBarFindTabByID(bar,w->TabId)){
            bar->NextSelectedTabId=w->TabId;
            reveal_ &= ~bit;
        }
    }
    if(shown){
        if((p==Panel::Code || p==Panel::Experiment) && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)){
            if(ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F,false)){Reveal(Panel::Code);editor_.OpenFind();}
            if(ImGui::IsKeyPressed(ImGuiKey_F1,false))ExplainWord();
        }
        if(p==Panel::Code){DrawCode();DrawMessages();}
        else if(p==Panel::Experiment){DrawExperiments();DrawMessages();}
        else if(p==Panel::Reference){DrawReference();DrawFileLocations();}
        else if(workspace_.Root().empty())ImGui::TextUnformatted("プロジェクトの場所を特定できません。");
        else{
            if(!assetsUpdated){assets_.Tick();assetsUpdated=true;}
            if(p==Panel::Files)assets_.Browser();
            else if(p==Panel::Preview)assets_.Viewport();
            else assets_.Inspector();
        }
    }
    ImGui::End();
    if(p==Panel::Reference)ImGui::PopStyleColor();
    if(!open)visible_ &= ~bit;
}
}
