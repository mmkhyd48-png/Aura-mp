#pragma once
#include "AudioBank.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace aura {
class AudioMixer {
public:
    void clear() { voices_.clear(); engine_ = nullptr; engine_cursor_ = 0; engine_gain_ = 0; }
    // Samples are borrowed until the last voice finishes or is cleared.
    bool playing(const SfxSound& sound) const {
        return engine_ == &sound || std::any_of(voices_.begin(), voices_.end(),
            [&](const Voice& voice) { return voice.sound == &sound; });
    }
    bool play(const SfxSound& sound, float gain = 1.0f) {
        if (sound.pcm.empty() || sound.rate <= 0 || !std::isfinite(gain) || gain < 0 || gain > 2) return false;
        voices_.push_back({&sound, 0.0, gain});
        if (voices_.size() > 32) voices_.erase(voices_.begin());
        return true;
    }
    void set_engine(const SfxSound* sound, float throttle) {
        if (engine_ != sound) engine_cursor_ = 0;
        engine_ = sound; engine_gain_ = std::clamp(throttle, 0.0f, 1.0f);
    }
    std::size_t read(std::int16_t* output, std::size_t frames, int rate = 22050) {
        if (!output || !frames || rate <= 0) return 0;
        // Saturate only the final sum. A loud pair may be cancelled by a later voice.
        std::array<double, 256> block;
        for (std::size_t offset = 0; offset < frames;) {
            const auto count = std::min(block.size(), frames - offset);
            std::fill_n(block.begin(), count, 0.0);
            for (auto& voice : voices_) mix(block.data(), count, rate, voice.sound, voice.cursor, voice.gain);
            if (engine_ && engine_gain_ > 0)
                mix(block.data(), count, rate, engine_, engine_cursor_, engine_gain_, true);
            for (std::size_t i = 0; i < count; ++i)
                output[offset+i] = static_cast<std::int16_t>(std::lround(std::clamp(block[i], -32768.0, 32767.0)));
            offset += count;
        }
        voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [](const Voice& v){ return !v.sound || v.cursor >= v.sound->pcm.size(); }), voices_.end());
        return frames;
    }
private:
    struct Voice { const SfxSound* sound; double cursor; float gain; };
    static void mix(double* out, std::size_t frames, int rate, const SfxSound* sound, double& cursor, float gain, bool loop = false) {
        if (!sound || sound->pcm.empty()) return;
        if (sound->rate <= 0 || !std::isfinite(cursor) || !std::isfinite(gain)) return;
        const double step = static_cast<double>(sound->rate) / rate;
        for (std::size_t i=0;i<frames && (loop || cursor<sound->pcm.size());++i) {
            if (loop) cursor = std::fmod(cursor, static_cast<double>(sound->pcm.size()));
            const auto index = static_cast<std::size_t>(cursor);
            const auto next = (index + 1 < sound->pcm.size()) ? index + 1 : (loop ? 0 : index);
            const double fraction = cursor - index;
            const double sample = sound->pcm[index] + (sound->pcm[next] - sound->pcm[index]) * fraction;
            out[i] += sample * gain;
            cursor += step;
        }
    }
    std::vector<Voice> voices_;
    const SfxSound* engine_ = nullptr;
    double engine_cursor_ = 0;
    float engine_gain_ = 0;
};
}
