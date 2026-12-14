#pragma once
#include <array>
namespace editor::workshop {
enum class Panel { Code, Experiment, Reference, Files, Preview, Inspector, Count };
constexpr unsigned Bit(Panel panel){return 1u<<static_cast<unsigned>(panel);}
constexpr unsigned allPanels=Bit(Panel::Count)-1;
constexpr unsigned initialPanels=Bit(Panel::Code)|Bit(Panel::Experiment)|Bit(Panel::Reference);
// The suffixes and bit positions are persisted independently of the displayed titles.
inline constexpr std::array<const char*,static_cast<unsigned>(Panel::Count)> titles{
    "コード###WorkshopCode","実験###WorkshopExperiment","リファレンス###WorkshopReference",
    "OBJ一覧###WorkshopFiles","OBJプレビュー###WorkshopPreview","OBJ情報###WorkshopInspector"
};
}
