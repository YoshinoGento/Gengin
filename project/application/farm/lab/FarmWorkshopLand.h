#pragma once
#include "farm/core/FarmGrid.h"
#include <algorithm>
#include <array>

namespace farm::workshop {
struct Size { int width, height; bool operator==(const Size&) const = default; };
inline constexpr Size start{5,6};
inline constexpr std::array<Size,8> sizes{{{5,4},{5,5},start,{6,8},{7,10},{7,12},{7,14},{7,16}}};
inline constexpr int capacity=sizes.back().width*sizes.back().height;
inline constexpr bool InMeadow(int width,int index) noexcept {
    return width==sizes.back().width && index>=start.height*width && index<capacity;
}
inline constexpr bool Supported(Size size) { return std::find(sizes.begin(),sizes.end(),size)!=sizes.end(); }
inline constexpr Size Next(Size size) {
    for(size_t i=0;i+1<sizes.size();++i) if(sizes[i]==size) return sizes[i+1];
    return size;
}
inline bool Grow(FarmGrid& grid) {
    const Size old{grid.GetWidth(),grid.GetHeight()}, next=Next(old);
    if(next==old) return false;
    FarmGrid::Snapshot board;
    grid.CaptureSnapshot(board);
    // A wider stride changes indices, not coordinates. Commit only after every row has been copied.
    std::vector<FarmTile> tiles(next.width*next.height);
    for(int row=0;row<old.height;++row)
        std::copy_n(board.tiles.begin()+row*old.width,old.width,tiles.begin()+row*next.width);
    board.tiles.swap(tiles); board.width=next.width; board.height=next.height;
    return grid.ReplaceSnapshot(board);
}
}
