#include "aura/asset_discovery.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
int main(){
    assert(!aura::validate_game_assets("/definitely/missing/aura-assets").empty());
    const auto root = std::filesystem::temp_directory_path() / "aura-invalid-assets";
    std::filesystem::remove_all(root); std::filesystem::create_directories(root);
    auto touch = [&](const char* name, const char* body) { std::ofstream(root / name, std::ios::binary) << body; };
    touch("map.ide", "ide!"); touch("map.ipl", "ipl!"); touch("map.img", ""); touch("map.col", "col!");
    const auto error = aura::validate_game_assets(root.string());
    assert(error.find("IMG resource") != std::string::npos);
    touch("map.img", "img!");
    assert(aura::validate_game_assets(root.string()).empty());
    std::filesystem::remove_all(root);
}
