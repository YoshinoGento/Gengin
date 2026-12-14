#pragma once
#include "editor/WorkshopMesh.h"
#include <future>
#include <memory>

namespace editor {
class WorkshopAssetsView {
public:
    explicit WorkshopAssetsView(std::filesystem::path root);
    void Tick();
    void Browser();
    void Viewport();
    void Inspector();
private:
    struct Frame {std::shared_ptr<const assets::Mesh> mesh;std::vector<assets::Run> runs;};
    void Refresh();
    void Select(const std::filesystem::path& path);
    void ListFolder();
    std::filesystem::path root_,folder_,selected_,inFlight_;
    std::future<assets::Catalog> scanning_;
    std::future<Frame> rendering_;
    assets::Catalog catalog_;
    Frame frame_;
    assets::Orbit orbit_;
    std::array<char,128> query_{};
    struct Item {std::filesystem::path path;std::string label,tip;bool directory;};
    std::vector<Item> items_;
    std::filesystem::path listedFolder_;
    std::string listedQuery_;
    bool relist_=true;
    bool started_=false,dirty_=false,resetImport_=false;
    std::string issue_;
};
}
