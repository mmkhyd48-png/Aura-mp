#include "PathNodes.h"
#include "PopCycle.h"
#include <cassert>
#include <filesystem>
#include <fstream>

int main() {
    const auto root = std::filesystem::temp_directory_path() / "aura-path-fixture";
    std::filesystem::create_directories(root);
    std::ofstream out(root / "nodes0.dat", std::ios::binary);
    const int header[5] = {1, 1, 0, 0, 0};
    out.write(reinterpret_cast<const char*>(header), sizeof(header));
    unsigned char node[28]{};
    node[22] = 16;
    out.write(reinterpret_cast<const char*>(node), sizeof(node));
    out.close();
    PathData paths;
    assert(paths.load(root.string()));
    assert(paths.totalNodes() == 1);
    PopCycle population;
    assert(!population.load((root / "missing-popcycle.dat").string(),
                           (root / "missing-cargrp.dat").string()));
    std::filesystem::remove_all(root);
}
