#include "aura/audio_mixer.hpp"
#include <limits>
#include <stdexcept>

static void check(bool ok) {
    if (!ok) throw std::runtime_error("Unexpected mixed PCM output");
}

int main() {
    SfxSound sound{{1000, -1000, 1000}, 22050};
    aura::AudioMixer mixer;
    check(!mixer.play(sound, std::numeric_limits<float>::quiet_NaN()));
    check(mixer.play(sound));
    std::array<std::int16_t, 4> out{};
    check(mixer.read(out.data(), 4, 44100) == 4);
    check(out == std::array<std::int16_t, 4>{1000, 0, -1000, 0});
    check(mixer.read(out.data(), 4, 44100) == 4);
    check(out == std::array<std::int16_t, 4>{1000, 1000, 0, 0});
    mixer.set_engine(&sound, .5f);
    std::array<std::int16_t, 521> loop{};
    check(mixer.read(loop.data(), loop.size()) == loop.size());
    for (std::size_t i = 0; i < loop.size(); ++i) check(loop[i] == sound.pcm[i % 3] / 2);
    check(mixer.read(out.data(), 4) == 4 && out[0] == 500 && out[2] == -500);
    SfxSound empty;
    mixer.set_engine(&empty, 1.0f);
    check(mixer.read(out.data(), 4) == 4 && out == std::array<std::int16_t, 4>{});
    mixer.clear();
    SfxSound loud{{30000, -30000, 30000, -30000}};
    SfxSound opposite{{-30000, 30000}};
    check(mixer.play(loud) && mixer.play(loud) && mixer.play(opposite));
    check(mixer.read(out.data(), 4) == 4);
    check(out == std::array<std::int16_t, 4>{30000, -30000, 32767, -32768});
}
