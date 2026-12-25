#include "aura/asset_discovery.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <map>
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
    std::vector<fs::path> definitions, placements;
    std::size_t entries = 0;
    for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, error), end;
         it != end && !error; it.increment(error)) {
        if (++entries > 20000) throw std::runtime_error("Game directory scan exceeds 20,000 entries");
        const auto name = lower(it->path().filename().string());
        if (it.depth() >= 12 || name == "modloader") it.disable_recursion_pending();
        std::error_code entry_error;
        if (!it->is_regular_file(entry_error) || it->is_symlink(entry_error)) continue;
        const auto ext = lower(it->path().extension().string());
        const auto full = it->path().string();
        if (ext == ".img") paths.imgs.push_back(full);
        else if (ext == ".col") paths.cols.push_back(full);
        else if (name == "vehicles.ide") paths.vehicle_definitions = full;
        else if (ext == ".ide") definitions.push_back(it->path());
        else if (ext == ".ipl") placements.push_back(it->path());
        else if (name == "timecyc.dat") paths.timecyc = full;
        else if (name == "water.dat") paths.water = full;
        else if (name == "handling.cfg") paths.handling = full;
        else if (name == "carcols.dat") paths.carcols = full;
    }
    std::sort(definitions.begin(), definitions.end());
    std::sort(placements.begin(), placements.end());
    if (!definitions.empty() && !placements.empty()) {
        paths.ide = definitions.front().string();
        paths.ipl = placements.front().string();
        // Prefer a colocated map pair to unrelated auxiliary definitions or IPLs.
        std::map<fs::path, fs::path> by_section;
        for (const auto& ide : definitions)
            by_section.emplace(ide.parent_path() / lower(ide.stem().string()), ide);
        for (const auto& ipl : placements) {
            const auto match = by_section.find(ipl.parent_path() / lower(ipl.stem().string()));
            if (match == by_section.end()) continue;
            paths.ide = match->second.string();
            paths.ipl = ipl.string();
            break;
        }
    }
    const auto bounds=fs::path(root)/"visual_bounds.dat";
    std::error_code bounds_error;
    if(fs::is_regular_file(bounds,bounds_error)&&!fs::is_symlink(bounds,bounds_error))
        paths.visual_bounds=bounds.string();
    std::sort(paths.imgs.begin(), paths.imgs.end());
    std::sort(paths.cols.begin(), paths.cols.end());
    if (paths.ide.empty() || paths.ipl.empty() || paths.imgs.empty() || paths.cols.empty())
        throw std::runtime_error("Game directory lacks IDE, IPL, IMG or COL assets");
    if (paths.imgs.size() > 16 || paths.cols.size() > 32)
        throw std::runtime_error("Game directory exceeds the supported IMG or COL count");
    if (paths.timecyc.empty() || paths.water.empty()) {
        paths.timecyc.clear();
        paths.water.clear();
    }
    return paths;
}
}
