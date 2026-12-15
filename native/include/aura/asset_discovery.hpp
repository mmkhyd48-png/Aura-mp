#pragma once

#include <string>
#include <vector>
#include <exception>

namespace aura {
struct GameAssetPaths {
    std::string ide;
    std::string ipl;
    std::vector<std::string> cols;
    std::vector<std::string> imgs;
    std::string timecyc;
    std::string water;
    std::string handling;
    std::string carcols;
    std::string vehicle_definitions;
};

GameAssetPaths discover_game_assets(const std::string& root);
inline std::string validate_game_assets(const std::string& root) noexcept {
    try { (void)discover_game_assets(root); return {}; }
    catch (const std::exception& e) { return e.what(); }
}
}
