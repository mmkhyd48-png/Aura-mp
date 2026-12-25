#pragma once
#include "aura/world.hpp"
#include <optional>
#include <unordered_map>
#include <map>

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
    bool append_dynamic(std::uint16_t id, rw::Bytes col, const WorldObject& object);
    void remove_dynamic(std::uint16_t id);
    void move_dynamic(std::uint16_t id,const std::array<float,3>& from,
                      const std::array<float,3>& to,double yaw_delta);
    void clear_dynamic();
    // Replace only streamed static faces, preserving dynamic network collision.
    void replace_static(GroundCollision&& replacement);
    // Finds the highest triangle under the query, within the given vertical interval.
    std::optional<GroundHit> trace(double x, double y, double top, double bottom) const;
    // Resolve a bounded horizontal capsule against steep COL faces. The
    // returned position is the nearest non-penetrating point.
    std::array<double, 2> resolve_horizontal(double x, double y, double z,
                                              double radius = 0.35) const;
    std::size_t index_rebuilds() const noexcept { return index_rebuilds_; }
private:
    std::vector<CollisionFace> faces_;
    mutable std::unordered_map<std::uint64_t,std::vector<std::size_t>> cells_;
    mutable std::vector<std::size_t> broad_;
    mutable bool index_dirty_=true;
    std::vector<CollisionFace> static_faces_;
    std::map<std::uint16_t, std::vector<CollisionFace>> dynamic_faces_;
    bool static_sealed_=false;
    mutable std::size_t index_rebuilds_=0;
    void rebuild_index() const;
};
// Index COLL/COL2/3/4 files once, then instantiate only nearby placement
// meshes. Source bytes are owned by the index and never re-read per object.
class CollisionLibrary {
public:
    struct Record {
        std::vector<std::uint8_t> bytes;
        std::array<double,3> center{};
        double radius = 0;
        std::uint16_t model_id = 0;
    };
    void add(rw::Bytes col);
    const std::vector<Record>* find(std::string model) const;
    const Record* find_for(const WorldObject& object) const;
    GroundCollision build_window(const std::vector<WorldObject>& objects,
        std::array<double,3> center, unsigned interior, double radius) const;
    std::size_t records() const noexcept { return count_; }
private:
    std::map<std::string,std::vector<Record>> records_;
    std::size_t bytes_=0, count_=0;
};
struct WalkerState {
    std::array<double, 3> feet;
    double vertical_speed = 0;
    bool grounded = false;
};

// Offline ground contact and jump integration. Movement input is in world XY;
// walls, rendered character, animation and networking are separate systems.
void step_walker(WalkerState& state, const GroundCollision& ground,
                 std::array<double, 2> move, bool jump_pressed, double seconds, double speed = 3.5, double gravity = 9.81);
}
