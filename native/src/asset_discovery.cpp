#include "aura/asset_discovery.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <stdexcept>

namespace aura {
namespace {
std::string lower(std::string value) {
    for (auto& c : value) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return value;
}
}

GameAssetPaths discover_game_assets(const std::string& root) {
    namespace fs = std::filesystem;
    if (root.empty() || !fs::is_directory(root)) throw std::runtime_error("Game directory is unavailable");
    GameAssetPaths paths;
    std::error_code error;
    for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, error), end;
         it != end && !error; it.increment(error)) {
        if (!it->is_regular_file(error)) continue;
        const auto ext = lower(it->path().extension().string());
        const auto name = lower(it->path().filename().string());
        const auto full = it->path().string();
        if (ext == ".img") paths.imgs.push_back(full);
        else if (ext == ".col") paths.cols.push_back(full);
        else if (ext == ".ide" && paths.ide.empty() && name != "vehicles.ide") paths.ide = full;
        else if (ext == ".ipl" && paths.ipl.empty()) paths.ipl = full;
        else if (name == "timecyc.dat") paths.timecyc = full;
        else if (name == "water.dat") paths.water = full;
        else if (name == "handling.cfg") paths.handling = full;
    }
    std::sort(paths.imgs.begin(), paths.imgs.end());
    std::sort(paths.cols.begin(), paths.cols.end());
    if (paths.ide.empty() || paths.ipl.empty() || paths.imgs.empty() || paths.cols.empty())
        throw std::runtime_error("Game directory lacks IDE, IPL, IMG or COL assets");
    return paths;
}
}
