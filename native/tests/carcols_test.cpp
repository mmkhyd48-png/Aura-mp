#include "aura/carcols.hpp"
#include <sstream>
#include <stdexcept>
int main() {
    aura::Carcols colours; std::istringstream fixture("# synthetic\ncol\n0, 0, 0, 0\n1 255 128 64\ncars\n411, 1, 2, 3, 4\ninvalid\n");
    if (!colours.load(fixture) || colours.size()!=2) throw std::runtime_error("carcols parse failed");
    const auto c=colours.colour(1); if (c[0]!=255 || c[1]!=128 || c[2]!=64 || c[3]!=255) throw std::runtime_error("carcols colour mismatch");
    if (colours.colour(99)[0]!=255) throw std::runtime_error("carcols fallback failed");
    const auto combinations=colours.vehicle_combinations(411);
    if (combinations.size()!=2 || combinations[1][0]!=3 || combinations[1][1]!=4) throw std::runtime_error("carcols vehicle combinations failed");
    std::istringstream original_format("  col\r\n12, 34, 56 # one\r\n78, 90, 123\r\nend\r\ncar\r\nTestcar, 0, 1, 1, 0 # pairs\r\ncar4\r\nTesttruck, 0, 1, 2, 3\r\nend\r\n");
    if(!colours.load(original_format)||colours.size()!=2||colours.colour(0)[1]!=34||colours.colour(1)[2]!=123)
        throw std::runtime_error("implicit original palette failed");
    if(colours.vehicle_combinations("TESTCAR").size()!=2||colours.vehicle_combinations("testtruck").front()[1]!=1)
        throw std::runtime_error("named original vehicle combinations failed");
}
