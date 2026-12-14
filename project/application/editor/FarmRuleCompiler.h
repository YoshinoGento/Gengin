#pragma once
#include <array>
#include <filesystem>
#include <string>
#include <span>
#include "farm/rules/GardenRule.h"

namespace editor::rulelab {
using Samples=std::array<farm::rules::Sample,farm::land::count>;
using Marks=std::array<unsigned char,farm::land::count>;
struct Result {bool ok=false;Marks marks{};std::string message;};
constexpr size_t maxCode=8191;
std::filesystem::path FindCheckout();
std::filesystem::path RuleFile(const std::filesystem::path& root);
bool ReadCode(const std::filesystem::path& file,std::string& text);
bool WriteCode(const std::filesystem::path& file,const std::string& text);
Result Compile(const std::filesystem::path& root,const std::string& body,std::span<const farm::rules::Sample> cells);
}
