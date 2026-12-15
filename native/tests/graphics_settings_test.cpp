#include "aura/gameplay_world.hpp"
#include <cassert>
int main() {
    aura::GameplayWorldLimits limits;
    aura::GraphicsSettings s; s.quality=aura::GraphicsQuality::medium; s.target_fps=60;
    assert(s.render_scale==1.0);
    s.quality=aura::GraphicsQuality::custom; s.render_scale=.5; s.draw_distance=32; s.target_fps=30;
    assert(s.render_scale>=.5 && s.render_scale<=1.0 && s.draw_distance>=32 && (s.target_fps==30 || s.target_fps==60));
    (void)limits;
}
