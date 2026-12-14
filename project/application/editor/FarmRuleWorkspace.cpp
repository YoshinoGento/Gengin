#include "editor/FarmRuleWorkspace.h"
#include <charconv>

namespace editor::rulelab {
namespace {
constexpr auto draftPath="user-work/rule-lab/draft.inl";
}
Workspace::Workspace(){
    SelectGarden(-1);
    RefreshGardens();
    baselineRead_=!root_.empty() && ReadCode(RuleFile(root_),baseline_);
    initial_=baseline_;
    if(!root_.empty() && ReadCode(DraftFile(),savedDraft_)){hasDraft_=true;initial_=savedDraft_;}
    if(!baselineRead_)message_="ゲーム用のソースが見つかりません。プロジェクトから起動してください。";
}
void Workspace::RefreshGardens(){
    if(!library_.Read(gardens_))message_="保存した庭の一覧を読めません。";
}
void Workspace::SelectGarden(int slot){
    if(Busy() || slot < -1 || slot>farm::land::GardenLibrary::maxSlots)return;
    farm::land::World garden;
    if(slot>=0 && !farm::land::Load(garden,library_.Path(slot))){
        message_="庭を開けませんでした。表示中の庭を残します。";return;
    }
    for(int i=0;i<farm::land::count;++i){
        auto cell=garden.Cells()[i];
        if(slot==-1 && i==farm::land::Under(0,8)){cell={};cell.height=3;cell.tree=2;}
        cells_[i]=farm::rules::Inspect(cell,i);
        marks_[i]=farm::rules::Mark(cells_[i].design,cells_[i].game);
    }
    slot_=slot;tested_=false;
    message_="この庭にビルド済みのルールを適用しました。";
}
void Workspace::Try(const std::string& body){
    Start(body,cells_,-1);
}
void Workspace::TryCases(const std::string& body,int first,int count){
    if(first<0 || first>=caseCount || count<1 || count>caseCount-first)return;
    Start(body,std::span(cases_).subspan(first,count),first);
}
bool Workspace::SetCase(int index,const farm::rules::Sample& sample){
    auto valid=[](const farm::rules::Tile& t){
        return t.height>=farm::land::minLevel && t.height<=farm::land::maxLevel && t.tree>=0 && t.tree<=3;
    };
    if(Busy() || index<0 || index>=caseCount || !valid(sample.design) || !valid(sample.game))return false;
    cases_[index]=sample;answers_[index].reset();return true;
}
std::optional<bool> Workspace::CaseResult(int index,const char* body) const{
    if(index<0 || index>=caseCount || caseBodies_[index]!=body)return {};
    return answers_[index];
}
void Workspace::Start(const std::string& body,std::span<const farm::rules::Sample> inputs,int firstCase){
    if(Busy())return;
    if(root_.empty()){message_="コンパイラの起動元が見つかりません。";return;}
    try{
        verifying_=body;
        firstCase_=firstCase;batchSize_=static_cast<int>(inputs.size());errorLine_=0;
        pending_=std::async(std::launch::async,[root=root_,text=body,cells=std::vector(inputs.begin(),inputs.end())]{
            return Compile(root,text,cells);
        });
        message_="コンパイル中…";
    }catch(const std::exception& e){message_=e.what();}
}
void Workspace::Poll(){
    if(!Busy() || pending_.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
    try{
        auto result=pending_.get();
        message_=std::move(result.message);
        if(!result.ok){
            constexpr std::string_view tag="draft.inl(";
            auto pos=message_.find(tag);
            if(pos!=message_.npos){
                auto start=message_.data()+pos+tag.size();int line=0;
                if(std::from_chars(start,message_.data()+message_.size(),line).ec==std::errc{} && line>0){
                    errorLine_=line;failedBody_=verifying_;
                }
            }
        }else if(firstCase_<0){
            marks_=result.marks;verified_=std::move(verifying_);tested_=true;
        }else{
            for(int n=0;n<batchSize_;++n){
                answers_[firstCase_+n]=result.marks[n]!=0;
                caseBodies_[firstCase_+n]=verifying_;
            }
        }
    }catch(const std::exception& e){message_=e.what();}
}
bool Workspace::CanAdopt(const char* body) const {
    return !Busy() && baselineRead_ && IsCurrent(body) && baseline_!=body;
}
void Workspace::SaveDraft(const std::string& body){
    if(!root_.empty() && WriteCode(DraftFile(),body)){
        hasDraft_=true;savedDraft_=body;message_="下書きを保存しました。";
    }else message_="下書きを保存できません。";
}
std::filesystem::path Workspace::DraftFile() const{return root_/draftPath;}
void Workspace::Adopt(const std::string& body){
    if(!CanAdopt(body.c_str()))return;
    std::string disk;
    if(!ReadCode(RuleFile(root_),disk) || disk!=baseline_){
        message_="ソースが外部で変更されました。下書きを保存し、エディタを再起動してください。";return;
    }
    if(!WriteCode(RuleFile(root_),body)){message_="ゲーム用のソースを更新できません。";return;}
    baseline_=body;message_="採用しました。ゲームには次回のビルドで反映されます。";
}
}
