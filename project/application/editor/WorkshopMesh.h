#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace editor::assets {
struct Point {float x,y,z;};
struct Mesh {
    std::vector<Point> vertices;
    std::vector<std::array<unsigned,3>> faces;
    Point extent{};
    unsigned parts{};
    std::uintmax_t bytes{};
};
struct Orbit {float yaw=.58f,pitch=.32f,zoom=1.f;bool edges=false;};
struct Run {std::uint16_t x,y,len;std::uint8_t tone;};
inline constexpr int resolution=240;
struct Catalog {std::vector<std::filesystem::path> paths;std::string issue;};
Catalog Scan(const std::filesystem::path& resources);
std::string Utf8(const std::filesystem::path& path);
Mesh Import(const std::filesystem::path& path);
std::vector<Run> Raster(const Mesh& mesh,const Orbit& orbit);
}
