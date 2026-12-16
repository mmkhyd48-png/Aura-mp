#include "aura/audio_mixer.hpp"
#include <cassert>
int main() {
    SfxSound sound; sound.rate = 22050; sound.pcm = {1000, -1000, 1000};
    aura::AudioMixer mixer; assert(mixer.play(sound, 1));
    std::int16_t out[3]{}; assert(mixer.read(out, 3) == 3); assert(out[0] == 1000 && out[1] == -1000);
    mixer.set_engine(&sound, .5f); std::int16_t loop[4]{}; assert(mixer.read(loop, 4) == 4);
    SfxSound empty; empty.rate = 22050;
    mixer.set_engine(&empty, 1.0f);
    assert(mixer.read(loop, 4) == 4);
    mixer.clear();
    return 0;
}
