#pragma once
#include "farm/design/LandscapeLibrary.h"

namespace farm::land {
enum class LandStart { Empty, Scenic, Saved };
enum class Notice { None, Saved, Loaded, FileError, NoDeck, MissingGarden, ConfirmLoad, LibraryFull };

struct LandChoiceLayout {
    static constexpr int x=488, top=278, width=304, height=48, stride=58;
    static constexpr int canvasWidth=1280,canvasHeight=720;
    static constexpr std::array choices{LandStart::Empty,LandStart::Scenic,LandStart::Saved};
    static int Hit(Vector2 p){
        for(int i=0;i<static_cast<int>(choices.size());++i){
            const int y=top+i*stride;
            if(p.x>=x && p.x<x+width && p.y>=y && p.y<y+height)return i;
        }
        return -1;
    }
};

struct ExitButton {
    int x,y,w,h;
    bool Hit(Vector2 p) const {
        return p.x>=x && p.x<x+w && p.y>=y && p.y<y+h;
    }
};
struct ExitLayout {
    static constexpr ExitButton chooser{488,486,304,48};
    static constexpr ExitButton resume{376,380,248,48}, leave{656,380,248,48};
    enum class Action { Wait, Resume, Leave };
    static Action Select(Vector2 click,bool escape,bool middle){
        if(escape || leave.Hit(click))return Action::Leave;
        if(middle || resume.Hit(click))return Action::Resume;
        return Action::Wait;
    }
};

struct LibraryLayout {
    static constexpr int perPage=5,top=174,stride=60;
    static constexpr int LastPage(size_t entries){return entries?int((entries-1)/perPage):0;}
    static constexpr ExitButton Row(int index){return {356,top+index*stride,568,48};}
    static constexpr ExitButton previous{356,502,164,44},back{558,502,164,44},next{760,502,164,44};
};

class GardenDocument {
public:
    explicit GardenDocument(std::filesystem::path path="Settings/landscape/garden.json"):library_(std::move(path)){}
    bool Choosing() const{return choosing_;}
    bool Browsing() const{return browsing_;}
    int ActiveSlot() const{return active_;}
    const std::string& Name() const{return name_;}
    const auto& Entries() const{return entries_;}
    void CloseList(){browsing_=false;pending_=-1;}
    void CancelLoad(){pending_=-1;}
    Notice Browse(){
        browsing_=true;pending_=-1;
        if(!library_.Read(entries_))return Notice::FileError;
        return entries_.empty()?Notice::MissingGarden:Notice::None;
    }
    Notice Open(World& w,LandStart start){
        if(start==LandStart::Saved)return Browse();
        if(start==LandStart::Empty)w.StartEmpty();else w.Reset();
        active_=-1;name_.clear();choosing_=false;CloseList();MarkClean(w);
        return Notice::None;
    }
    Notice Select(World& w,size_t index){
        if(!browsing_ || index>=entries_.size())return Notice::FileError;
        const int slot=entries_[index].slot;
        if(!choosing_ && (w.Revision()!=revision_ || w.Limit()!=limit_) && pending_!=slot){
            pending_=slot;return Notice::ConfirmLoad;
        }
        pending_=-1;
        if(!Load(w,library_.Path(slot)))return Notice::FileError;
        active_=slot;name_=entries_[index].name;choosing_=false;CloseList();MarkClean(w);return Notice::Loaded;
    }
    Notice Store(const World& w,bool separate=false){
        return Store(w,separate,name_);
    }
    Notice Store(const World& w,bool separate,const std::string& name){
        if(choosing_ || browsing_)return Notice::FileError;
        int slot=active_;const bool fresh=separate || slot<0;
        if(fresh){
            std::error_code ec;slot=library_.FreeSlot(ec);
            if(slot<0)return ec?Notice::FileError:Notice::LibraryFull;
        }
        if(!Save(w,library_.Path(slot),!fresh,name))return Notice::FileError;
        active_=slot;name_=name;MarkClean(w);return Notice::Saved;
    }
private:
    void MarkClean(const World& w){revision_=w.Revision();limit_=w.Limit();}
    GardenLibrary library_;
    std::string name_;
    std::vector<GardenEntry> entries_;
    std::uint64_t revision_{};
    int active_=-1,pending_=-1,limit_{};
    bool choosing_=true,browsing_=false;
};
}
