#include "farm/system/FarmWaterDemo.h"
#include "farm/ui/FarmControlGuideView.h"
#include <cassert>
#include <limits>

int main() {
    farm::WaterDemo demo;
    demo.Tick(std::numeric_limits<float>::quiet_NaN()); demo.Tick(-1);
    assert(demo.frame==0 && demo.elapsed==0);
    for(int loop=0;loop<5;++loop){
        for(int n=0;n<farm::WaterDemo::kFrames;++n){
            assert(demo.frame==n);
            for(int i=0;i<int(farm::WaterDemo::Duration(n)*8);++i) demo.Tick(.125f);
        }
        assert(demo.frame==0 && demo.elapsed==0);
    }
    demo.Tick(999); assert(demo.frame==0 && demo.elapsed==.25f);
    demo.frame=15; demo.elapsed=3.875f; demo.Tick(.25f);
    assert(demo.frame==0 && demo.elapsed==.125f);
    farmui::View view{};
    farmui::BuildWaterDemo(view,14);
    assert(view.modal && view.controlGuide && view.demoFrame==14 && view.count==1);
    assert(view.items[0].request.action==farmui::Action::WaterDemoBack);
}
