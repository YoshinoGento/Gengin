#include "editor/FarmRuleWindow.h"
#include "editor/WorkshopControls.h"
#include "externals/imgui/imgui_internal.h"
#include <cmath>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace {
double Luminance(ImU32 color){
    const auto linear=[color](int shift){
        const double c=((color>>shift)&255)/255.;
        return c<=.04045?c/12.92:std::pow((c+.055)/1.055,2.4);
    };
    return .2126*linear(IM_COL32_R_SHIFT)+.7152*linear(IM_COL32_G_SHIFT)+.0722*linear(IM_COL32_B_SHIFT);
}
void CheckPalette(){
    using namespace editor::workshop;
    const ImGuiStyle original=ImGui::GetStyle();
    {
        Palette scoped;
        const auto check=[](ImU32 bg,ImU32 fg){
            if((Luminance(bg)+.05)/(Luminance(fg)+.05)<4.5)
                throw std::runtime_error("workshop text contrast");
        };
        for(const auto bg:{tone::canvas,tone::sidebar,tone::paper,tone::pressed,tone::bar}){
            check(bg,tone::ink);check(bg,tone::secondary);
        }
        for(const auto bg:{tone::paper,tone::selection})
            for(const auto fg:{tone::keyword,tone::literal,tone::member,tone::comment,tone::ink})check(bg,fg);
        check(tone::canvas,tone::error);
        check(tone::paper,tone::accent);
    }
    const auto& style=ImGui::GetStyle();
    if(std::memcmp(original.Colors,style.Colors,sizeof(style.Colors)) ||
       original.FrameBorderSize!=style.FrameBorderSize || original.FrameRounding!=style.FrameRounding ||
       original.FramePadding.x!=style.FramePadding.x || original.FramePadding.y!=style.FramePadding.y ||
       original.WindowPadding.x!=style.WindowPadding.x || original.WindowPadding.y!=style.WindowPadding.y)
        throw std::runtime_error("workshop style leaked outside the window");
}
void CheckEditorNavigation(){
    const std::string body="// 木\nreturn design.tree != game.tree;\n";
    editor::FarmRuleCodeEditor editor(body);
    auto& io=ImGui::GetIO();
    auto frame=[&]{
        ImGui::NewFrame();ImGui::SetNextWindowSize({700,400});
        ImGui::Begin("Navigation");editor.Draw();ImGui::End();ImGui::Render();
    };
    auto selected=[&]{
        const auto& input=ImGui::GetCurrentContext()->InputTextState;
        const int a=input.GetSelectionStart(),b=input.GetSelectionEnd();
        if(a<0 || b<a || size_t(b)>body.size())return std::string{};
        return body.substr(a,b-a);
    };
    frame();editor.GoToLine(2);frame();frame();
    if(selected()!="return design.tree != game.tree;")throw std::runtime_error("error line selection");
    editor.OpenFind();frame();frame();
    io.AddInputCharactersUTF8("tree");frame();
    io.AddKeyEvent(ImGuiKey_Enter,true);frame();io.AddKeyEvent(ImGuiKey_Enter,false);frame();frame();
    if(selected()!="tree" || editor.Word()!="tree")throw std::runtime_error("search selection / F1 token");
    if(editor.Body()!=body)throw std::runtime_error("navigation changed the code");
}
void CheckPanelDocking(editor::FarmRuleWindow& lab){
    auto& io=ImGui::GetIO();bool open=true;
    auto frame=[&]{ImGui::NewFrame();lab.Draw(open);ImGui::Render();};
    auto window=[](const char* name){
        auto* w=ImGui::FindWindowByName(name);
        if(!w)throw std::runtime_error(name);
        return w;
    };
    auto* code=window("###WorkshopCode");auto* ref=window("###WorkshopReference");
    if(!code->DockId || !ref->DockId || code->DockId==ref->DockId)throw std::runtime_error("initial panel split");
    auto* host=window("###GardenRuleWorkshop");
    ImGui::ActivateItemByID(host->GetID("OBJ素材を開く"));for(int i=0;i<6;++i)frame();
    if(lab.VisiblePanels()!=editor::workshop::allPanels)throw std::runtime_error("open all OBJ panels");
    auto* files=window("###WorkshopFiles");auto* shape=window("###WorkshopPreview");auto* info=window("###WorkshopInspector");
    const auto visible=[](ImGuiWindow* w){return w->Active && (!w->DockId || w->DockTabIsVisible);};
    if(!visible(files) || !visible(shape) || !visible(info))
        throw std::runtime_error("OBJ overview tabs hidden");
    ref->DockNode->TabBar->NextSelectedTabId=ref->TabId;
    frame();frame();
    const ImGuiID mainDock=code->DockId;
    const auto* bar=ref->DockNode->TabBar;
    auto* tab=bar?ImGui::TabBarFindTabByID(ref->DockNode->TabBar,ref->TabId):nullptr;
    if(!tab)throw std::runtime_error("reference tab missing");
    const float x=bar->BarRect.Min.x+tab->Offset-bar->ScrollingAnim+tab->Width*.35f,y=bar->BarRect.GetCenter().y;
    io.AddMousePosEvent(x,y);frame();io.AddMouseButtonEvent(0,true);frame();
    io.AddMousePosEvent(x,y+80);frame();frame();
    auto target=ImRect(code->DockNode->Pos,ImVec2(code->DockNode->Pos.x+code->DockNode->Size.x,
        code->DockNode->Pos.y+code->DockNode->Size.y)).GetCenter();
    io.AddMousePosEvent(target.x,target.y);frame();frame();
    io.AddMouseButtonEvent(0,false);frame();frame();frame();
    if(ref->DockId!=mainDock)throw std::runtime_error("drag reference tab to center");
    ImGui::DockContextQueueUndockWindow(ImGui::GetCurrentContext(),info);frame();frame();
    if(info->DockId)throw std::runtime_error("floating inspector");
    size_t n=0;
    const char* ini=ImGui::SaveIniSettingsToMemory(&n);
    const std::string saved(ini,n);
    auto* original=ImGui::GetCurrentContext();auto* fresh=ImGui::CreateContext();
    ImGui::SetCurrentContext(fresh);
    struct Restore {ImGuiContext* previous;~Restore(){ImGui::DestroyContext();ImGui::SetCurrentContext(previous);}} restore{original};
    auto& restoredIO=ImGui::GetIO();restoredIO.IniFilename=nullptr;restoredIO.DisplaySize={1280,720};
    restoredIO.ConfigFlags|=ImGuiConfigFlags_DockingEnable;
    unsigned char* pixels;int width,height;restoredIO.Fonts->GetTexDataAsRGBA32(&pixels,&width,&height);
    ImGui::LoadIniSettingsFromMemory(saved.data(),saved.size());
    editor::FarmRuleWindow restored(lab.VisiblePanels());
    auto restoreFrame=[&]{ImGui::NewFrame();restored.Draw(open);ImGui::Render();};
    restoreFrame();restoreFrame();restoreFrame();
    if(window("###WorkshopCode")->DockId!=mainDock || window("###WorkshopReference")->DockId!=mainDock ||
       window("###WorkshopInspector")->DockId!=0)throw std::runtime_error("dock placement after restarting");
    auto* restoredHost=window("###GardenRuleWorkshop");
    ImGui::ActivateItemByID(restoredHost->GetID("パネル"));restoreFrame();restoreFrame();
    auto& popups=fresh->OpenPopupStack;
    if(popups.empty() || !popups.back().Window)throw std::runtime_error("panel menu missing");
    ImGui::ActivateItemByID(popups.back().Window->GetID("工房の配置を初期化"));restoreFrame();restoreFrame();
    if(restored.VisiblePanels()!=editor::workshop::initialPanels || window("###WorkshopReference")->DockId==window("###WorkshopCode")->DockId)
        throw std::runtime_error("workshop-only reset");
}
}

// The caller supplies a disposable checkout, never the user's draft or garden.
void CheckRuleWidgets(){
    ImGui::CreateContext();
    struct Cleanup {~Cleanup(){ImGui::DestroyContext();}} cleanup;
    auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.DisplaySize={1280,720};
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    unsigned char* pixels;int width,height;
    io.Fonts->GetTexDataAsRGBA32(&pixels,&width,&height);
    CheckPalette();
    editor::FarmRuleWindow window;bool open=true;
    const auto frame=[&]{
        ImGui::NewFrame();window.Draw(open);ImGui::Render();
        unsigned pink=0;
        for(auto* list:ImGui::GetDrawData()->CmdLists)
            for(const auto& v:list->VtxBuffer)if(v.col==IM_COL32(236,124,177,255))++pink;
        return pink;
    };
    frame();frame();
    ImGuiWindow* input=nullptr;
    for(auto* w:ImGui::GetCurrentContext()->Windows)
        if(std::string_view(w->Name).find("##body")!=std::string_view::npos)input=w;
    if(!input)throw std::runtime_error("multiline editor was not drawn");
    const auto click=[&](float x,float y){
        io.AddMousePosEvent(x,y);frame();
        io.AddMouseButtonEvent(0,true);frame();io.AddMouseButtonEvent(0,false);frame();
    };
    click(input->Pos.x+12,input->Pos.y+12);
    io.AddKeyEvent(ImGuiMod_Ctrl,true);io.AddKeyEvent(ImGuiKey_A,true);frame();
    io.AddKeyEvent(ImGuiKey_A,false);io.AddKeyEvent(ImGuiMod_Ctrl,false);frame();
    io.AddInputCharactersUTF8("return true;");frame();
    click(input->Pos.x+8,input->Pos.y+input->Size.y+ImGui::GetStyle().ItemSpacing.y+5);
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(55);
    while(frame()!=4*farm::land::count){
        if(std::chrono::steady_clock::now()>deadline)throw std::runtime_error("UI edit/try/map did not finish");
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
    }
    std::cout<<"ImGui input -> Try button -> 2304 highlighted cells: PASS\n";
    CheckPanelDocking(window);
    std::cout<<"Mouse dock, OBJ panels, floating and layout restore/reset: PASS\n";
    CheckEditorNavigation();
    std::cout<<"Jump to diagnostic after Japanese comment; find and look up identifier: PASS\n";
}
