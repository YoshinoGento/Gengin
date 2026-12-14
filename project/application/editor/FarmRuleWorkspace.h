#pragma once
#include "editor/FarmRuleCompiler.h"
#include "farm/design/LandscapeLibrary.h"
#include <future>
#include <optional>

namespace editor::rulelab {
class Workspace {
public:
    Workspace();
    void RefreshGardens();
    void SelectGarden(int slot);
    void Try(const std::string& body);
    static constexpr int caseCount=3;
    void TryCases(const std::string& body,int first,int count);
    bool SetCase(int index,const farm::rules::Sample& sample);
    const auto& Cases() const { return cases_; }
    std::optional<bool> CaseResult(int index,const char* body) const;
    int ErrorLine(const char* body) const {return failedBody_==body?errorLine_:0;}
    void Poll();
    void SaveDraft(const std::string& body);
    void Adopt(const std::string& body);
    bool CanAdopt(const char* body) const;
    bool Busy() const { return pending_.valid(); }
    bool IsCurrent(const char* body) const { return tested_ && verified_ == body; }
    const Samples& Cells() const { return cells_; }
    const Marks& Map() const { return marks_; }
    const auto& Gardens() const { return gardens_; }
    const std::string& InitialCode() const { return initial_; }
    const auto& Root() const {return root_;}
    std::filesystem::path DraftFile() const;
    bool HasDraft() const {return hasDraft_;}
    bool IsDirty(const char* body) const {return (hasDraft_?savedDraft_:initial_)!=body;}
    const std::string& Message() const { return message_; }
    int Slot() const { return slot_; }
private:
    void Start(const std::string& body,std::span<const farm::rules::Sample> inputs,int firstCase);
    std::array<farm::rules::Sample,caseCount> cases_{{{{0,2,false},{0,0,false}},{{0,2,false},{0,2,false}},{{0,0,false},{0,0,false}}}};
    std::array<std::optional<bool>,caseCount> answers_{};
    std::array<std::string,caseCount> caseBodies_;
    int firstCase_=-1,batchSize_=0,errorLine_=0;
    std::string failedBody_;
    std::filesystem::path root_=FindCheckout();
    farm::land::GardenLibrary library_{"Settings/landscape/garden.json"};
    std::vector<farm::land::GardenEntry> gardens_;
    Samples cells_{};
    Marks marks_{};
    int slot_=-1;
    bool tested_=false, baselineRead_=false;
    std::string baseline_, initial_, verifying_, verified_, message_;
    bool hasDraft_=false;
    std::string savedDraft_;
    std::future<Result> pending_;
};
}
