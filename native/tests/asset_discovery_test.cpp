#include "aura/asset_discovery.hpp"
#include <filesystem>
#include <fstream>
#include <stdexcept>

int main() {
    const auto root = std::filesystem::path("/tmp/aura-discovery-fixture");
    std::filesystem::create_directories(root / "models");
    for (const auto& name : {"aa_unrelated.ide", "bb_unrelated.ipl", "section.ide", "SECTION.IPL", "ground.col", "gta3.img", "gta_int.img", "timecyc.dat", "water.dat", "handling.cfg"})
        std::ofstream(root / "models" / name).put('\n');
    const auto found = aura::discover_game_assets(root.string());
    if (std::filesystem::path(found.ide).filename() != "section.ide" ||
        std::filesystem::path(found.ipl).filename() != "SECTION.IPL" || found.cols.size() != 1 || found.imgs.size() != 2 ||
        found.timecyc.empty() || found.water.empty() || found.handling.empty())
        throw std::runtime_error("asset discovery did not find the complete fixture");
}
