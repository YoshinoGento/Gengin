#pragma once
#include <string_view>

namespace editor::rulelab {
struct Entry { const char *name,*kind,*signature,*description,*aliases; };
inline constexpr Entry reference[]={
    {"Mark","編集する関数","bool Mark(const Tile& design, const Tile& game)","2つの入力を比べ、強調するマスなら true を返します。工房で書くのはこの関数の中身です。","判定 強調 戻り値"},
    {"HasTree","使える関数","bool HasTree(const Tile& tile)","引数はマス1つ。木の大きさが0でなければ true を返します。例：HasTree(design)","木 樹木 有無"},
    {"HeightDelta","使える関数","int HeightDelta(const Tile& design, const Tile& game)","保護後の高さから設計時の高さを引きます。負なら低くなっています。引数の順序に注意。","高低差 標高 段差 地形"},
    {"Tile","入力の型","struct Tile","1マス分の読み取り用データ。height、tree、deck の3項目があります。","構造体 マス"},
    {"design","引数","const Tile& design","デザインした時点のマス。design.tree のように項目を読みます。","設計 変更前"},
    {"game","引数","const Tile& game","初期農地を保護した後のマス。セーブを書き換える変数ではありません。","反映後 保護後"},
    {"height","項目","int Tile::height","地形の高さ。-10から30までの整数で、0が基準です。","高さ 標高 段差"},
    {"tree","項目","int Tile::tree","木の大きさ。0は木なし、1は小、2は中、3は大です。","木 樹木 大きさ"},
    {"deck","項目","bool Tile::deck","橋があれば true、なければ false です。","橋 桟橋"},
    {"return","C++","return 式;","この時点で判定を終え、式の値を返します。","返す 戻り値"},
    {"bool","C++","bool","true（真）または false（偽）を表す型。","真偽 true false"},
    {"int","C++","int","整数を表す型。この工房では高さと木の大きさに使います。","整数"},
    {"if","C++","if (条件) { ... } else { ... }","条件が真かどうかで処理を分けます。","分岐 else"},
    {"ProjectCell","内部専用・呼出不可","Cell ProjectCell(Cell, int, const FieldBounds&)","本編が農地を守るために使う変換。工房ではこの関数を呼ばず、結果を game から読みます。","保護 エンジン 内部関数"}
};
inline bool ContainsFolded(std::string_view text,std::string_view key){
    const auto lower=[](char c){return c>='A' && c<='Z'?char(c-'A'+'a'):c;};
    if(key.size()>text.size())return false;
    for(size_t i=0;i<=text.size()-key.size();++i){
        size_t j=0;while(j<key.size() && lower(text[i+j])==lower(key[j]))++j;
        if(j==key.size())return true;
    }
    return false;
}
inline bool Matches(const Entry& entry,std::string_view key){
    return ContainsFolded(entry.name,key)||ContainsFolded(entry.aliases,key)||ContainsFolded(entry.description,key)||
        ContainsFolded(entry.kind,key)||ContainsFolded(entry.signature,key);
}
}
