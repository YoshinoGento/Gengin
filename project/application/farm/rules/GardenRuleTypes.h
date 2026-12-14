#pragma once
namespace farm::rules {
struct Tile {
    int height,tree;
    bool deck;
};
constexpr bool HasTree(const Tile& tile){ return tile.tree!=0; }
constexpr int HeightDelta(const Tile& design,const Tile& game){ return game.height-design.height; }
}
