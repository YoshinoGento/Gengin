#pragma once
#include "editor/FarmRuleWorkspace.h"
#include "editor/FarmRuleCodeEditor.h"
#include "editor/WorkshopAssetsView.h"
#include "editor/WorkshopPanels.h"
namespace editor {
class FarmRuleWindow {
public:
    explicit FarmRuleWindow(unsigned visible=workshop::initialPanels);
    void Draw(bool& open);
    unsigned VisiblePanels() const { return visible_; }
private:
    using Panel=workshop::Panel;
    void Reveal(Panel panel);
    void DrawPanel(Panel panel,bool& assetsUpdated);
    void DrawCode();
    void DrawGarden();
    void DrawExperiments();
    void DrawReference();
    void ExplainWord();
    void DrawMessages();
    void DrawFileLocations();
    rulelab::Workspace workspace_;
    FarmRuleCodeEditor editor_;
    unsigned visible_, reveal_=0;
    int textScale_=0;
    WorkshopAssetsView assets_;
    std::array<char,96> lookup_{};
    int entry_=0,case_=0;
    std::array<int,rulelab::Workspace::caseCount> predictions_{};
    std::array<int,rulelab::Workspace::caseCount> origins_{{-1,-1,-1}};
    int selected_=farm::land::Under(0,8);
};
}
