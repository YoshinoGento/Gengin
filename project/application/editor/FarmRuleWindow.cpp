#include "editor/FarmRuleWindow.h"
#include "editor/FarmRuleReference.h"
#include "editor/WorkshopControls.h"
#include "externals/imgui/imgui.h"
#include <cstdio>

namespace editor {
FarmRuleWindow::FarmRuleWindow(unsigned visible)
    :editor_(workspace_.InitialCode()),visible_(visible & workshop::allPanels),assets_(workspace_.Root()){}
void FarmRuleWindow::DrawCode(){
    ImGui::TextUnformatted(workspace_.HasDraft()?"draft.inl":"PlayerGardenRule.inl");
    ImGui::SameLine();ImGui::TextDisabled("%s",workspace_.IsDirty(editor_.Body())?"* 未保存":"作業コピー");
    ImGui::SameLine();if(ImGui::SmallButton(workshop::Label(0xe721,"\ue721  検索###find","検索###find")))editor_.OpenFind();
    workshop::Tip("コード内で文字列を検索  Ctrl+F");
    ImGui::SameLine();if(ImGui::SmallButton("用語  F1"))ExplainWord();
    ImGui::TextUnformatted("bool Mark(const Tile& design, const Tile& game)");
    const auto [line,column]=editor_.LineColumn();ImGui::SameLine();
    ImGui::TextDisabled("C++20   Ln %d, Col %d",line,column);
    editor_.Draw();
    ImGui::BeginDisabled(workspace_.Busy());
    if(workshop::RunButton(workshop::Label(0xe768,"\ue768  庭全体で試す###go","庭全体で試す###go"))){workspace_.Try(editor_.Body());Reveal(Panel::Experiment);}
    workshop::Tip("現在の下書きで2,304マスを判定します。セーブは変更しません。");
    ImGui::EndDisabled();ImGui::SameLine();
    if(ImGui::Button(workshop::Label(0xe74e,"\ue74e  下書き保存###save","下書き保存###save")))workspace_.SaveDraft(editor_.Body());
    workshop::Tip("user-work/rule-lab/draft.inl に保存。ゲームにはまだ反映しません。");
    ImGui::SameLine();ImGui::BeginDisabled(!workspace_.CanAdopt(editor_.Body()));
    if(ImGui::Button("ゲーム用に採用"))ImGui::OpenPopup("採用の確認");
    workshop::Tip("庭全体で試行が成功した変更だけ採用できます。確認後にゲーム用ソースを更新します。");
    ImGui::EndDisabled();
    if(ImGui::BeginPopupModal("採用の確認",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        ImGui::TextUnformatted("PlayerGardenRule.inl を更新します。次回のビルドから有効です。");
        if(ImGui::Button("採用する")){workspace_.Adopt(editor_.Body());ImGui::CloseCurrentPopup();}
        ImGui::SameLine();
        if(ImGui::Button("キャンセル"))ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if(origins_[case_]>=0){
        auto& c=workspace_.Cases()[case_];const int i=origins_[case_];
        ImGui::Separator();ImGui::Text("参照マス (%d, %d)    高さ %d → %d    木 %d → %d    橋 %d → %d",
            i%farm::land::side,i/farm::land::side,c.design.height,c.game.height,c.design.tree,c.game.tree,c.design.deck,c.game.deck);
    }
}
void FarmRuleWindow::DrawFileLocations(){
    ImGui::SeparatorText("ファイルの場所");
    if(workspace_.Root().empty()){ImGui::TextUnformatted("プロジェクトが見つかりません。");return;}
    const auto row=[&](const char* title,const auto& absolute){
        ImGui::PushID(title);ImGui::TextDisabled("%s",title);ImGui::SameLine();
        if(ImGui::SmallButton(workshop::Label(0xe8c8,"\ue8c8###path","コピー###path")))
            ImGui::SetClipboardText(assets::Utf8(absolute).c_str());
        if(ImGui::IsItemHovered())ImGui::SetTooltip("絶対パスをコピー\n%s",assets::Utf8(absolute).c_str());
        const auto relative=absolute.lexically_relative(workspace_.Root());
        ImGui::TextWrapped("%s /",assets::Utf8(relative.parent_path()).c_str());
        ImGui::TextUnformatted(assets::Utf8(relative.filename()).c_str());
        ImGui::PopID();
    };
    row(workspace_.HasDraft()?"保存済み下書き":"下書きの保存先",workspace_.DraftFile());
    row("採用先（次回ビルド）",rulelab::RuleFile(workspace_.Root()));
}
void FarmRuleWindow::DrawMessages(){
    ImGui::Separator();
    const int line=workspace_.ErrorLine(editor_.Body());
    if(line>0){
        char link[64];std::snprintf(link,sizeof(link),"%d 行目のエラーへ",line);
        if(ImGui::Button(link)){Reveal(Panel::Code);editor_.GoToLine(line);}
    }
    ImGui::PushTextWrapPos(0);
    if(line>0)ImGui::PushStyleColor(ImGuiCol_Text,workshop::tone::error);
    ImGui::TextUnformatted(workspace_.Message().c_str());
    if(line>0)ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();
}
void FarmRuleWindow::ExplainWord(){
    const auto word=editor_.Word();
    if(word.empty())return;
    Reveal(Panel::Reference);
    std::snprintf(lookup_.data(),lookup_.size(),"%s",word.c_str());
    entry_=-1;
    for(int i=0;i<int(std::size(rulelab::reference));++i){
        if(word==rulelab::reference[i].name){entry_=i;break;}
    }
}
void FarmRuleWindow::DrawReference(){
    ImGui::TextUnformatted("リファレンス");
    ImGui::SetNextItemWidth(-1);
    if(ImGui::InputTextWithHint("##lookup","木・関数名・キーワード",lookup_.data(),lookup_.size()))entry_=-1;
    if(lookup_[0] && ImGui::SmallButton("絞り込みを解除"))lookup_[0]=0;
    if(ImGui::BeginListBox("##entries",{-1,ImGui::GetTextLineHeightWithSpacing()*7})){
        int first=-1;
        for(int i=0;i<int(std::size(rulelab::reference));++i){
            const auto& e=rulelab::reference[i];
            if(!rulelab::Matches(e,lookup_.data()))continue;
            if(first<0)first=i;
            if(ImGui::Selectable(e.name,i==entry_))entry_=i;
        }
        if(first<0)ImGui::TextDisabled("該当なし");
        if(entry_<0 || !rulelab::Matches(rulelab::reference[entry_],lookup_.data()))entry_=first;
        ImGui::EndListBox();
    }
    if(entry_<0)return;
    const auto& e=rulelab::reference[entry_];
    ImGui::Separator();ImGui::TextDisabled("%s",e.kind);ImGui::TextUnformatted(e.name);
    ImGui::TextWrapped("%s",e.signature);ImGui::Spacing();ImGui::TextWrapped("%s",e.description);
}
void FarmRuleWindow::DrawExperiments(){
    if(!ImGui::BeginTable("##experiments",2,ImGuiTableFlags_Resizable|ImGuiTableFlags_BordersInnerV))return;
    ImGui::TableNextColumn();ImGui::TextUnformatted("1マス実験");
    for(int i=0;i<rulelab::Workspace::caseCount;++i){
        char name[16];std::snprintf(name,sizeof(name),"枠 %d",i+1);
        if(i)ImGui::SameLine();
        if(ImGui::RadioButton(name,case_==i))case_=i;
    }
    auto sample=workspace_.Cases()[case_];
    ImGui::BeginDisabled(workspace_.Busy());
    const auto editTile=[](const char* name,farm::rules::Tile& tile){
        ImGui::PushID(name);ImGui::SeparatorText(name);
        ImGui::SetNextItemWidth(-55);
        bool changed=ImGui::SliderInt("高さ",&tile.height,farm::land::minLevel,farm::land::maxLevel,"%d",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetNextItemWidth(-55);
        changed|=ImGui::SliderInt("木",&tile.tree,0,3,"%d",ImGuiSliderFlags_AlwaysClamp);
        changed|=ImGui::Checkbox("橋",&tile.deck);
        ImGui::PopID();return changed;
    };
    bool changed=editTile("design",sample.design);
    changed|=editTile("game",sample.game);
    if(changed && workspace_.SetCase(case_,sample))origins_[case_]=-1;
    ImGui::SetNextItemWidth(-55);
    ImGui::Combo("予想",&predictions_[case_],"未指定\0false\0true\0");
    if(workshop::RunButton("この1件を実行"))workspace_.TryCases(editor_.Body(),case_,1);
    ImGui::SameLine();if(ImGui::Button("3件を比較"))workspace_.TryCases(editor_.Body(),0,rulelab::Workspace::caseCount);
    ImGui::EndDisabled();
    if(ImGui::BeginTable("##results",4,ImGuiTableFlags_BordersInnerH)){
        for(const char* h:{"枠","予想","実測","比較"})ImGui::TableSetupColumn(h);
        ImGui::TableHeadersRow();
        for(int i=0;i<rulelab::Workspace::caseCount;++i){
            const auto result=workspace_.CaseResult(i,editor_.Body());const auto pred=predictions_[i];
            ImGui::TableNextColumn();ImGui::Text("%d",i+1);
            ImGui::TableNextColumn();ImGui::TextUnformatted(pred==0?"-":pred==1?"false":"true");
            ImGui::TableNextColumn();ImGui::TextUnformatted(!result?"-":*result?"true":"false");
            ImGui::TableNextColumn();ImGui::TextUnformatted(!result||!pred?"-":*result==(pred==2)?"一致":"不一致");
        }
        ImGui::EndTable();
    }
    ImGui::TableNextColumn();DrawGarden();ImGui::EndTable();
}
void FarmRuleWindow::DrawGarden(){
    constexpr int side=farm::land::side;
    ImGui::BeginDisabled(workspace_.Busy());
    std::string label="練習用の庭";
    const auto name=[](const auto& g){return std::to_string(g.slot)+" : "+(g.name.empty()?"名前なし":g.name);};
    for(const auto& g:workspace_.Gardens())if(g.slot==workspace_.Slot())label=name(g);
    if(ImGui::BeginCombo("庭",label.c_str())){
        if(ImGui::Selectable("練習用の庭",workspace_.Slot()==-1))workspace_.SelectGarden(-1);
        for(const auto& g:workspace_.Gardens()){
            ImGui::PushID(g.slot);
            if(ImGui::Selectable(name(g).c_str(),workspace_.Slot()==g.slot))workspace_.SelectGarden(g.slot);
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    if(ImGui::Button("一覧を更新"))workspace_.RefreshGardens();
    ImGui::EndDisabled();
    ImGui::SameLine();if(ImGui::Button("庭全体で試す") && !workspace_.Busy())workspace_.Try(editor_.Body());
    ImGui::TextWrapped("%s",workspace_.IsCurrent(editor_.Body())?"現在のコード  /  桃色：true":"参考表示  /  入力中のコードとは限りません");
    const float extent=std::clamp(ImGui::GetContentRegionAvail().x,1.f,280.f), step=extent/side;
    auto start=ImGui::GetCursorScreenPos();ImGui::InvisibleButton("##cells",{extent,extent});
    if(ImGui::IsItemClicked()){
        const auto p=ImGui::GetMousePos();
        selected_=farm::land::Id(std::clamp(int((p.x-start.x)/step),0,side-1),std::clamp(int((p.y-start.y)/step),0,side-1));
    }
    auto* draw=ImGui::GetWindowDrawList();
    for(int i=0;i<farm::land::count;++i){
        const auto& tile=workspace_.Cells()[i].design;
        const auto color=workspace_.Map()[i]?IM_COL32(236,124,177,255):tile.tree?IM_COL32(36,90,58,255):
            tile.deck?IM_COL32(167,139,95,255):IM_COL32(105,139,102,255);
        const int x=i%side,z=i/side;
        draw->AddRectFilled({start.x+x*step,start.y+z*step},{start.x+(x+1)*step,start.y+(z+1)*step},color);
    }
    const int x=selected_%side,z=selected_/side;
    draw->AddRect({start.x+x*step,start.y+z*step},{start.x+(x+1)*step,start.y+(z+1)*step},IM_COL32_WHITE);
    const auto& s=workspace_.Cells()[selected_];
    ImGui::Text("(%d, %d)     %s",x,z,workspace_.Map()[selected_]?"true":"false");
    ImGui::Text("        height   tree   deck");
    ImGui::Text("design  %6d   %4d   %s",s.design.height,s.design.tree,s.design.deck?"true":"false");
    ImGui::Text("game    %6d   %4d   %s",s.game.height,s.game.tree,s.game.deck?"true":"false");
    ImGui::BeginDisabled(workspace_.Busy());
    if(ImGui::Button("実験枠へコピー") && workspace_.SetCase(case_,s))origins_[case_]=selected_;
    if(ImGui::Button("このマスを持って編集へ") && workspace_.SetCase(case_,s)){
        origins_[case_]=selected_;Reveal(Panel::Code);
    }
    ImGui::EndDisabled();
}
}
