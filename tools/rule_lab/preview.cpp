#include "../../project/application/farm/rules/GardenRuleTypes.h"
namespace farm::rules {
struct Sample {Tile design,game;};
constexpr bool Mark([[maybe_unused]] const Tile& design,[[maybe_unused]] const Tile& game){
#include <draft.inl>
}
constexpr Sample samples[]={
#include <samples.inl>
};
struct Marks {unsigned char cells[sizeof(samples)/sizeof(Sample)];};
constexpr Marks Evaluate(){
    Marks result{};
    for(unsigned i=0;i<sizeof(result.cells);++i)
        result.cells[i]=Mark(samples[i].design,samples[i].game);
    return result;
}
// Only this section is read by the editor. No generated code is linked or loaded.
#pragma section(".marks",read)
extern "C" {
__declspec(allocate(".marks")) extern constinit const Marks gardenMarks=Evaluate();
}
}
