#include "aura/carcols.hpp"
#include <sstream>
#include <stdexcept>
int main() {
    aura::Carcols colours; std::istringstream fixture("# synthetic\ncol\n0, 0, 0, 0\n1 255 128 64\ncars\n411, 1\ninvalid\n");
    if (!colours.load(fixture) || colours.size()!=2) throw std::runtime_error("carcols parse failed");
    const auto c=colours.colour(1); if (c[0]!=255 || c[1]!=128 || c[2]!=64 || c[3]!=255) throw std::runtime_error("carcols colour mismatch");
    if (colours.colour(99)[0]!=255) throw std::runtime_error("carcols fallback failed");
    if (colours.vehicle_combinations(411).size()!=1) throw std::runtime_error("carcols vehicle combinations failed");
}
