#pragma once

#include <string>
#include <vector>
#include <exception>
#include <filesystem>
#include <stdexcept>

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
    std::string visual_bounds;
};

GameAssetPaths discover_game_assets(const std::string& root);
inline std::string validate_game_assets(const std::string& root) noexcept {
    try {
        const auto paths = discover_game_assets(root);
        namespace fs = std::filesystem;
        auto check = [](const std::string& path, const char* kind) {
            std::error_code ec;
            const auto size = fs::file_size(path, ec);
            if (ec || size < 4) throw std::runtime_error(std::string(kind) + " is missing, empty or truncated: " + path);
        };
        check(paths.ide, "IDE resource");
        check(paths.ipl, "IPL resource");
        for (const auto& path : paths.imgs) check(path, "IMG resource");
        for (const auto& path : paths.cols) check(path, "COL resource");
        return {};
    }
    catch (const std::exception& e) { return e.what(); }
}
}
