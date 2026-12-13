#pragma once
#include "aura/world.hpp"
#include <optional>

namespace aura {
struct CollisionFace {
    std::array<std::array<double, 3>, 3> points;
    std::uint8_t material;
};

struct GroundHit {
    double height;
    std::array<double, 3> normal;
    std::uint8_t material;
};

class GroundCollision {
public:
    // Import transformed COL2/3/4 triangle meshes for one placement model.
    // Returns false when the selected record has no indexed triangles.
    bool append(rw::Bytes col, const WorldObject& object);
    // Finds the highest triangle under the query, within the given vertical interval.
    std::optional<GroundHit> trace(double x, double y, double top, double bottom) const;
private:
    std::vector<CollisionFace> faces_;
};
struct WalkerState {
    std::array<double, 3> feet;
    double vertical_speed = 0;
    bool grounded = false;
};

// Offline ground contact and jump integration. Movement input is in world XY;
// walls, rendered character, animation and networking are separate systems.
void step_walker(WalkerState& state, const GroundCollision& ground,
                 std::array<double, 2> move, bool jump_pressed, double seconds, double speed = 3.5);
}
