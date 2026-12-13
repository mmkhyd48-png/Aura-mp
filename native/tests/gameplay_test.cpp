#include "aura/gameplay_world.hpp"
#include <limits>
#include <stdexcept>

using namespace aura;
static void check(bool ok) { if (!ok) throw std::runtime_error("Gameplay regression"); }
static bool near(double a, double b) { return std::abs(a-b)<1e-8; }
int main() {
    GroundCollision ground;
    WorldObject distant{};
    distant.interior=1;
    GameplayWorld world({distant},{},{},ground,{{0,0,0},0,false},0);
    check(world.resident_count()==0);
    world.update({0,1,0,false},0.1);
    check(near(world.walker().feet[0],0.35));
    GameplayController forward({{0,0,0},0,false});
    forward.update(ground,{0,1,0,false},0.1);
    check(near(forward.walker().feet[0],0.35));
    check(near(forward.walker().feet[1],0));
    GameplayController diagonal({{0,0,0},0,false});
    diagonal.update(ground,{1,1,0,false},0.1);
    const auto p=diagonal.walker().feet;
    check(near(std::hypot(p[0],p[1]),0.35));
    GameplayController rotated({{0,0,0},0,false});
    rotated.update(ground,{0,1,1.5707963267948966,false},0.1);
    check(near(rotated.walker().feet[0],0));
    check(near(rotated.walker().feet[1],0.35));
    const auto camera=rotated.camera();
    check(near(camera.target[1]-camera.eye[1],4));
    check(near(camera.target[2],rotated.walker().feet[2]+1.2));
    const auto before=rotated.walker().feet;
    bool rejected=false;
    try { rotated.update(ground,{0,1,std::numeric_limits<double>::quiet_NaN(),false},0.1); }
    catch (const std::runtime_error&) { rejected=true; }
    check(rejected && rotated.walker().feet==before);
    rotated.update(ground,{0,1,1,false},0);
    check(rotated.walker().feet==before);
}
