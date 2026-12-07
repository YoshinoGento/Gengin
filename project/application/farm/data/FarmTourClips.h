#pragma once
#include <array>
namespace farm::tour {
struct Clip { const char* file; float seconds; };
inline constexpr std::array<Clip,12> clips{{
    {"road_00.wav", 1.884250f},
    {"road_01.wav", 2.528542f},
    {"road_02.wav", 2.773375f},
    {"road_03.wav", 2.167708f},
    {"road_04.wav", 1.530667f},
    {"road_05.wav", 2.587208f},
    {"road_06.wav", 2.958125f},
    {"road_07.wav", 3.477125f},
    {"road_08.wav", 2.907917f},
    {"road_09.wav", 3.485583f},
    {"road_10.wav", 2.724583f},
    {"road_11.wav", 3.838625f},
}};
}
