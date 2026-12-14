#include "editor/FarmRuleCodeEditor.h"
#include "editor/WorkshopControls.h"
#include "externals/imgui/imgui_internal.h"
#include <algorithm>
#include <cstdio>

namespace editor {
namespace {
bool Letter(char ch){return (ch>='a' && ch<='z') || (ch>='A' && ch<='Z') || ch=='_';}
bool Digit(char ch){return ch>='0' && ch<='9';}
bool Identifier(char ch){return Letter(ch)||Digit(ch);}
}
FarmRuleCodeEditor::FarmRuleCodeEditor(const std::string& initial){
    std::copy_n(initial.data(),(std::min)(initial.size(),code_.size()-1),code_.data());
    Retokenize();
}
std::pair<int,int> FarmRuleCodeEditor::LineColumn() const{
    int line=1,column=1;
    for(int i=0;i<cursor_ && code_[i];++i){
        if(code_[i]=='\n'){++line;column=1;}
        else if((static_cast<unsigned char>(code_[i])&0xc0)!=0x80)++column;
    }
    return {line,column};
}
std::string FarmRuleCodeEditor::Word() const{
    const std::string_view text=Body();
    int a=std::clamp(cursor_,0,int(text.size())),b=a;
    while(a>0 && Identifier(text[a-1]))--a;
    while(b<int(text.size()) && Identifier(text[b]))++b;
    return std::string(text.substr(a,b-a));
}
void FarmRuleCodeEditor::OpenFind(){findOpen_=focusFind_=true;}
void FarmRuleCodeEditor::GoToLine(int line){
    if(line<1)return;
    const std::string_view text=Body();size_t from=0;
    for(int i=1;i<line;++i){auto n=text.find('\n',from);if(n==text.npos)break;from=n+1;}
    auto to=text.find('\n',from);
    selFrom_=int(from);selTo_=int(to==text.npos?text.size():to);focusCode_=true;
}
void FarmRuleCodeEditor::Find(bool forward){
    const std::string_view text=Body(),needle=query_.data();
    if(needle.empty()){notFound_=false;return;}
    const size_t start=std::clamp(end_,0,int(text.size()));
    size_t pos;
    if(forward){pos=text.find(needle,start);if(pos==text.npos)pos=text.find(needle);}
    else{
        const size_t begin=std::clamp(cursor_,0,int(text.size()));
        pos=begin?text.rfind(needle,begin-1):text.npos;
        if(pos==text.npos)pos=text.rfind(needle);
    }
    notFound_=pos==text.npos;
    if(!notFound_){selFrom_=int(pos);selTo_=int(pos+needle.size());focusCode_=true;}
}
int FarmRuleCodeEditor::OnEdit(ImGuiInputTextCallbackData* d){
    auto& e=*static_cast<FarmRuleCodeEditor*>(d->UserData);
    if(e.selFrom_>=0){
        d->SelectionStart=std::clamp(e.selFrom_,0,d->BufTextLen);
        d->CursorPos=d->SelectionEnd=std::clamp(e.selTo_,0,d->BufTextLen);
        e.selFrom_=-1;
    }
    e.cursor_=(std::min)(d->SelectionStart,d->SelectionEnd);
    e.end_=(std::max)(d->SelectionStart,d->SelectionEnd);
    if(d->SelectionStart==d->SelectionEnd)e.cursor_=e.end_=d->CursorPos;
    return 0;
}
void FarmRuleCodeEditor::Retokenize(){
    tokens_.clear();const std::string_view t=Body();
    using namespace workshop::tone;
    bool block=false;
    for(int i=0,n=int(t.size());i<n;){
        int a=i;unsigned color=0;
        if(t[i]=='\n'){++i;}
        else if(block || t.substr(i,2)=="/*"){
            if(!block)i+=2;
            block=true;
            while(i<n && t[i]!='\n' && t.substr(i,2)!="*/")++i;
            if(t.substr(i,2)=="*/"){i+=2;block=false;}
            color=comment;
        }else if(t.substr(i,2)=="//"){while(i<n && t[i]!='\n')++i;color=comment;}
        else if(t[i]=='"' || t[i]=='\''){
            char q=t[i++];while(i<n && t[i]!='\n'){if(t[i]=='\\' && i+1<n && t[i+1]!='\n')i+=2;else if(t[i++]==q)break;}
            color=literal;
        }else if(Letter(t[i])){
            while(i<n && Identifier(t[i]))++i;
            auto w=t.substr(a,i-a);
            if(w=="return"||w=="const"||w=="if"||w=="else"||w=="bool"||w=="int"||w=="auto"||w=="constexpr")color=keyword;
            else if(w=="true"||w=="false")color=literal;
            else if(w=="design"||w=="game"||w=="height"||w=="tree"||w=="deck"||w=="HasTree"||w=="HeightDelta")color=member;
        }else if(Digit(t[i])){while(i<n && Digit(t[i]))++i;color=literal;}
        else{++i;continue;}
        if(color || t[a]=='\n')tokens_.push_back({a,i,color});
    }
}
void FarmRuleCodeEditor::Decorate(unsigned id){
    // Use the native input's scroll offsets so the overlay never handles selection or IME.
    ImGuiWindow* child=nullptr;
    for(auto* w:ImGui::GetCurrentWindow()->DC.ChildWindows)if(w->ChildId==id){child=w;break;}
    if(!child)return;
    const auto& style=ImGui::GetStyle();const float h=ImGui::GetTextLineHeight();
    const auto* state=ImGui::GetInputTextState(id);
    const auto origin=ImVec2(child->DC.CursorStartPos.x+style.FramePadding.x-
        (state && ImGui::GetActiveID()==id?state->Scroll.x:0),child->DC.CursorStartPos.y+style.FramePadding.y);
    const ImRect clip=child->InnerClipRect;
    auto* gutter=ImGui::GetWindowDrawList();auto* ink=child->DrawList;
    gutter->PushClipRect({child->Pos.x-50,clip.Min.y},{child->Pos.x,clip.Max.y},true);
    ink->PushClipRect(clip.Min,clip.Max,true);
    int line=1,pos=0;float x=origin.x,y=origin.y;
    auto number=[&]{
        if(y+h<clip.Min.y || y>clip.Max.y)return;
        char label[12];std::snprintf(label,sizeof(label),"%d",line);
        gutter->AddText({child->Pos.x-6-ImGui::CalcTextSize(label).x,y},ImGui::GetColorU32(ImGuiCol_TextDisabled),label);
    };
    number();
    const auto width=[&](int a,int b){return ImGui::GetFont()->CalcTextSizeA(h,FLT_MAX,0,Body()+a,Body()+b).x;};
    for(const auto& token:tokens_){
        if(y>clip.Max.y)break;
        if(!token.color){++line;y=origin.y+(line-1)*h;x=origin.x;pos=token.end;number();continue;}
        if(y+h>=clip.Min.y){
            x+=width(pos,token.start);
            ink->AddText({x,y},token.color,Body()+token.start,Body()+token.end);
            x+=width(token.start,token.end);
        }
        pos=token.end;
    }
    ink->PopClipRect();gutter->PopClipRect();
}
void FarmRuleCodeEditor::Draw(){
    if(findOpen_){
        if(focusFind_){ImGui::SetKeyboardFocusHere();focusFind_=false;}
        ImGui::SetNextItemWidth(145);
        if(ImGui::InputTextWithHint("##find","コード内検索",query_.data(),query_.size(),ImGuiInputTextFlags_EnterReturnsTrue))Find(true);
        ImGui::SameLine();if(ImGui::SmallButton("次"))Find(true);
        ImGui::SameLine();if(ImGui::SmallButton("前"))Find(false);
        ImGui::SameLine();if(ImGui::SmallButton("閉じる##find"))findOpen_=false;
        if(notFound_)ImGui::TextUnformatted("一致なし");
    }
    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+ImGui::CalcTextSize("9999 ").x);
    const auto id=ImGui::GetID("##body");
    if(focusCode_){ImGui::SetKeyboardFocusHere();focusCode_=false;}
    const float height=std::clamp(ImGui::GetContentRegionAvail().y*.54f,185.f,370.f);
    if(ImGui::InputTextMultiline("##body",code_.data(),code_.size(),{-1,height},
        ImGuiInputTextFlags_AllowTabInput|ImGuiInputTextFlags_CallbackAlways,OnEdit,this))Retokenize();
    Decorate(id);
}
}
