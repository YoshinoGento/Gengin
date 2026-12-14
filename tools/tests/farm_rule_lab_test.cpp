#include "editor/FarmRuleWorkspace.h"
#include "editor/FarmRuleReference.h"
#include "editor/WorkshopMesh.h"
#include <iostream>
#include <thread>
#include <stdexcept>

namespace fs=std::filesystem;
using namespace editor::rulelab;
void CheckRuleWidgets();
void Check(bool value,const char* name){if(!value)throw std::runtime_error(name);}
void CheckModels(const fs::path& checkout,const fs::path& base){
    using namespace editor::assets;
    auto root=checkout/"project/Resources";auto assets=Scan(root);
    Check(assets.issue.empty() && std::find(assets.paths.begin(),assets.paths.end(),fs::path("farm/crop_carrot.obj"))!=assets.paths.end(),"asset index");
    auto mesh=Import(root/"farm/crop_carrot.obj");
    Check(mesh.parts>0 && !mesh.vertices.empty() && !mesh.faces.empty() && mesh.extent.y>0,"real crop geometry");
    const auto pixels=[](const std::vector<Run>& runs){
        std::array<unsigned char,resolution*resolution> out{};
        for(auto r:runs){Check(r.y<resolution && r.x+r.len<=resolution && r.len>0,"outside preview");
            std::fill_n(out.begin()+r.y*resolution+r.x,r.len,r.tone);}
        return out;
    };
    Orbit orbit;auto first=pixels(Raster(mesh,orbit));Check(std::count(first.begin(),first.end(),0)<int(first.size())-100,"empty preview");
    orbit.yaw+=.8f;Check(first!=pixels(Raster(mesh,orbit)),"orbit unchanged");
    orbit={};orbit.edges=true;auto wire=pixels(Raster(mesh,orbit));Check(std::count(wire.begin(),wire.end(),1)>0 && wire!=first,"missing edges");
    const auto malformed=base/"invalid.obj";{std::ofstream f(malformed);f<<"v 0 0 0\nf 99 98 97\n";}
    bool rejected=false;try{Import(malformed);}catch(const std::exception&){rejected=true;}Check(rejected,"bad obj accepted");
    Check(!Scan(base/"missing").issue.empty(),"missing catalog");
    std::cout<<"OBJ catalog "<<assets.paths.size()<<", crop "<<mesh.faces.size()<<" triangles, orbit/edges/rejection: PASS\n";
}
void Wait(Workspace& work){
    while(work.Busy()){std::this_thread::sleep_for(std::chrono::milliseconds(30));work.Poll();}
    std::cout<<work.Message()<<'\n';
}
int main(){
    try{
        const auto checkout=FindCheckout();
        Check(!checkout.empty(),"no checkout");
        const auto base=checkout/"generated/rule_lab_tests"/std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        for(const auto path:{"tools/rule_lab/compile.cmd","tools/rule_lab/preview.cpp","project/application/farm/rules/GardenRuleTypes.h"}){
            fs::create_directories((base/path).parent_path());
            fs::copy_file(checkout/path,base/path);
        }
        const std::string neutral="return false;",condition="return design.height != game.height;";
        CheckModels(checkout,base);
        Check(WriteCode(RuleFile(base),neutral),"fixture");
        fs::current_path(base);
        Workspace w;Check(w.InitialCode()==neutral,"initial");
        const int center=farm::land::Under(0,8);
        const auto treeEntry=std::find_if(std::begin(reference),std::end(reference),[](const Entry& e){return std::string_view(e.name)=="tree";});
        Check(treeEntry!=std::end(reference) && Matches(*treeEntry,"木") && Matches(*treeEntry,"TrEe") && !Matches(*treeEntry,"流量"),"dictionary");
        const std::string probe="return HasTree(design) && HeightDelta(design, game) < 0;";
        const auto initialMap=w.Map();
        Check(w.SetCase(0,w.Cells()[center]),"copy garden cell");
        Check(!w.SetCase(-1,w.Cells()[center]) && !w.SetCase(3,w.Cells()[center]) &&
              !w.SetCase(0,{{31,0,false},{}}),"bounds checks");
        w.TryCases(probe,0,3);
        Check(!w.SetCase(0,{}),"changed in-flight case");
        Wait(w);
        Check(w.CaseResult(0,probe.c_str())==true && w.CaseResult(1,probe.c_str())==false &&
            w.CaseResult(2,probe.c_str())==false && w.Map()==initialMap && !w.CanAdopt(probe.c_str()),"three separate inputs, no adoption");
        Check(!w.CaseResult(0,neutral.c_str()).has_value(),"stale code result");
        Check(w.SetCase(1,{{-10,1,false},{30,0,true}}) && !w.CaseResult(1,probe.c_str()).has_value(),"stale input result");
        w.TryCases("return game.deck;",1,1);Wait(w);
        Check(w.CaseResult(1,"return game.deck;")==true && w.CaseResult(0,probe.c_str())==true,"single run damaged other results");
        Check(w.Cells()[center].design.height==3 && w.Cells()[center].game.height==0,"projection");
        w.Try(neutral);Wait(w);Check(w.IsCurrent(neutral.c_str()),"valid false");
        w.Try(condition);Wait(w);Check(w.CanAdopt(condition.c_str()),"valid condition");
        const auto before=w.Map();
        for(int i=0;i<farm::land::count;++i)Check(before[i]==(w.Cells()[i].design.height!=w.Cells()[i].game.height),"map mismatch");
        Check(before[center] && std::count(before.begin(),before.end(),0)>0,"mixed result");
        w.Try("return false;\nunknown_name;");Wait(w);
        Check(w.Message().find("draft.inl(2")!=std::string::npos && w.Map()==before,"error/line/rollback");
        Check(w.ErrorLine("return false;\nunknown_name;")==2 && w.ErrorLine(neutral.c_str())==0,"error navigation");
        Check(!w.HasDraft() && w.IsDirty(condition.c_str()),"unsaved state");
        w.SaveDraft(condition);Workspace reopened;Check(reopened.InitialCode()==condition && reopened.HasDraft() &&
            !w.IsDirty(condition.c_str()) && reopened.DraftFile()==base/"user-work/rule-lab/draft.inl","draft recovery");
        std::string text;Check(ReadCode(RuleFile(base),text) && text==neutral,"draft changed source");
        Check(WriteCode(RuleFile(base),"return true;"),"simulate external edit");
        w.Adopt(condition);Check(ReadCode(RuleFile(base),text) && text=="return true;","overwrote external edit");
        Check(WriteCode(RuleFile(base),neutral),"restore fixture");
        w.Try(condition);Wait(w);w.Adopt(condition);
        Check(ReadCode(RuleFile(base),text) && text==condition,"could not adopt");
        w.SelectGarden(97);Check(w.Map()==before && w.Slot()==-1,"bad garden rollback");
        Check(!fs::exists(base/"Settings"),"test wrote garden data");
        farm::land::GardenLibrary library{"Settings/landscape/garden.json"};
        const auto file=library.Path(4);
        farm::land::World garden;garden.StartEmpty();
        Check(farm::land::Save(garden,file,false,"川辺"),"save fixture");
        auto readGarden=[&]{std::ifstream in(file,std::ios::binary);return std::string(std::istreambuf_iterator<char>(in),{});};
        const auto original=readGarden();
        w.RefreshGardens();Check(w.Gardens().size()==1 && w.Gardens()[0].name=="川辺","list garden");
        w.SelectGarden(4);
        Check(w.Slot()==4 && w.Cells()[center].design.height==0 && !w.IsCurrent(condition.c_str()),"switch snapshot");
        Check(readGarden()==original,"modified garden save");
        CheckRuleWidgets();
        std::cout<<"2304 cells, failed compile, draft recovery and adoption: PASS\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
