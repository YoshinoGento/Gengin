#pragma once
#include "externals/imgui/imgui.h"
namespace editor::workshop {
// Labels keep the same ID whether the system symbol font is available or not.
inline const char* Label(ImWchar glyph,const char* decorated,const char* plain){
    return ImGui::GetFont()->IsGlyphInFont(glyph)?decorated:plain;
}
inline void Tip(const char* text){
    if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort|ImGuiHoveredFlags_AllowWhenDisabled))ImGui::SetTooltip("%s",text);
}
namespace tone {
inline constexpr ImU32 canvas=IM_COL32(243,246,245,255), paper=IM_COL32(254,254,251,255);
inline constexpr ImU32 sidebar=IM_COL32(230,237,240,255), bar=IM_COL32(212,227,227,255);
inline constexpr ImU32 ink=IM_COL32(35,46,54,255), secondary=IM_COL32(70,87,97,255);
inline constexpr ImU32 accent=IM_COL32(13,102,91,255), hover=IM_COL32(213,233,230,255);
inline constexpr ImU32 pressed=IM_COL32(181,210,208,255), selection=IM_COL32(199,229,228,255);
inline constexpr ImU32 divider=IM_COL32(171,188,191,255), controlEdge=IM_COL32(122,141,147,255);
inline constexpr ImU32 keyword=IM_COL32(87,55,145,255), literal=IM_COL32(141,63,19,255);
inline constexpr ImU32 member=IM_COL32(0,95,92,255), comment=IM_COL32(70,97,69,255);
inline constexpr ImU32 error=IM_COL32(149,46,51,255);
}
inline bool RunButton(const char* label){
    ImGui::PushStyleColor(ImGuiCol_Text,tone::paper);
    ImGui::PushStyleColor(ImGuiCol_Button,tone::accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,IM_COL32(15,90,81,255));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,IM_COL32(17,74,68,255));
    const bool pressed=ImGui::Button(label);
    ImGui::PopStyleColor(4);
    return pressed;
}
class Palette {
    int count=0;
public:
    Palette(){
        using namespace tone;
        auto color=[this](ImGuiCol slot,ImU32 rgba){ImGui::PushStyleColor(slot,rgba);++count;};
        color(ImGuiCol_WindowBg,canvas);           color(ImGuiCol_ChildBg,canvas);
        color(ImGuiCol_PopupBg,paper);             color(ImGuiCol_MenuBarBg,sidebar);
        color(ImGuiCol_Text,ink);                  color(ImGuiCol_TextDisabled,secondary);
        color(ImGuiCol_TitleBg,sidebar);           color(ImGuiCol_TitleBgActive,bar);
        color(ImGuiCol_TitleBgCollapsed,sidebar);  color(ImGuiCol_Border,controlEdge);
        color(ImGuiCol_BorderShadow,0);            color(ImGuiCol_Separator,divider);
        color(ImGuiCol_FrameBg,paper);             color(ImGuiCol_FrameBgHovered,hover);
        color(ImGuiCol_FrameBgActive,selection);   color(ImGuiCol_CheckMark,accent);
        color(ImGuiCol_Button,sidebar);            color(ImGuiCol_ButtonHovered,hover);
        color(ImGuiCol_ButtonActive,pressed);      color(ImGuiCol_Header,selection);
        color(ImGuiCol_HeaderHovered,hover);       color(ImGuiCol_HeaderActive,pressed);
        color(ImGuiCol_SliderGrab,controlEdge);    color(ImGuiCol_SliderGrabActive,accent);
        color(ImGuiCol_TextSelectedBg,selection);  color(ImGuiCol_InputTextCursor,ink);
        color(ImGuiCol_NavCursor,accent);          color(ImGuiCol_TextLink,accent);
        color(ImGuiCol_SeparatorHovered,accent);   color(ImGuiCol_SeparatorActive,accent);
        color(ImGuiCol_TableHeaderBg,bar);         color(ImGuiCol_TableBorderStrong,divider);
        color(ImGuiCol_TableBorderLight,divider);  color(ImGuiCol_ScrollbarBg,sidebar);
        color(ImGuiCol_ScrollbarGrab,controlEdge); color(ImGuiCol_ScrollbarGrabHovered,secondary);
        color(ImGuiCol_ScrollbarGrabActive,accent);
        color(ImGuiCol_Tab,sidebar);               color(ImGuiCol_TabHovered,hover);
        color(ImGuiCol_TabSelected,selection);     color(ImGuiCol_TabSelectedOverline,accent);
        color(ImGuiCol_TabDimmed,sidebar);         color(ImGuiCol_TabDimmedSelected,bar);
        color(ImGuiCol_TabDimmedSelectedOverline,accent);
        color(ImGuiCol_DockingEmptyBg,sidebar);    color(ImGuiCol_DockingPreview,IM_COL32(13,102,91,100));
        const float unit=ImGui::GetStyle().FontScaleMain;
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,4.f*unit);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,1.f*unit);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{8*unit,4*unit});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{12*unit,10*unit});
    }
    Palette(const Palette&)=delete;
    Palette& operator=(const Palette&)=delete;
    ~Palette(){ImGui::PopStyleVar(4);ImGui::PopStyleColor(count);}
};
}
