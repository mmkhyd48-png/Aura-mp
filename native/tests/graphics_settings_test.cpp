#include "aura/gameplay_world.hpp"
int main() {
    using namespace aura;
    const GameplayWorldLimits initial;
    const auto low=graphics_streaming_limits(GraphicsQuality::low,90,initial);
    const auto balanced=graphics_streaming_limits(GraphicsQuality::medium,150,initial);
    const auto high=graphics_streaming_limits(GraphicsQuality::high,300,initial);
    if(low.radius!=90||low.objects>=balanced.objects||low.bytes>=balanced.bytes)return 1;
    if(balanced.objects!=initial.objects||balanced.bytes!=initial.bytes||balanced.loads!=initial.loads)return 2;
    if(high.radius!=300||high.objects!=256||high.loads>16||high.bytes>256u*1024u*1024u)return 3;
    const auto custom=graphics_streaming_limits(GraphicsQuality::custom,120,high);
    if(custom.radius!=120||custom.objects!=high.objects||custom.bytes!=high.bytes)return 4;
    return 0;
}
