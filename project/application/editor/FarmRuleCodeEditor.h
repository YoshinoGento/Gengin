#pragma once
#include <array>
#include <string>
#include <vector>
#include "editor/FarmRuleCompiler.h"
struct ImGuiInputTextCallbackData;
namespace editor {
class FarmRuleCodeEditor {
public:
    explicit FarmRuleCodeEditor(const std::string& initial);
    const char* Body() const {return code_.data();}
    std::string Word() const;
    std::pair<int,int> LineColumn() const;
    void OpenFind();
    void GoToLine(int line);
    void Draw();
private:
    static int OnEdit(ImGuiInputTextCallbackData*);
    void Find(bool forward);
    void Decorate(unsigned id);
    struct Token {int start,end;unsigned color;};
    void Retokenize();
    std::array<char,rulelab::maxCode+1> code_{};
    std::array<char,96> query_{};
    std::vector<Token> tokens_;
    bool findOpen_=false,focusFind_=false,focusCode_=false,notFound_=false;
    int cursor_=0,end_=0,selFrom_=-1,selTo_=0;
};
}
