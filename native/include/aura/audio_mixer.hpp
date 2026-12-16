#pragma once
#include "AudioBank.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace aura {
class AudioMixer {
public:
    void clear() { voices_.clear(); engine_ = nullptr; engine_cursor_ = 0; engine_gain_ = 0; }
    bool play(const SfxSound& sound, float gain = 1.0f) {
        if (sound.pcm.empty() || sound.rate <= 0 || gain < 0 || gain > 2) return false;
        voices_.push_back({&sound, 0, gain});
        if (voices_.size() > 32) voices_.erase(voices_.begin());
        return true;
    }
    void set_engine(const SfxSound* sound, float throttle) {
        if (engine_ != sound) engine_cursor_ = 0;
        engine_ = sound; engine_gain_ = std::clamp(throttle, 0.0f, 1.0f);
    }
    std::size_t read(std::int16_t* output, std::size_t frames, int rate = 22050) {
        if (!output || !frames || rate <= 0) return 0;
        std::fill(output, output + frames, 0);
        for (auto& voice : voices_) mix(output, frames, rate, voice.sound, voice.cursor, voice.gain);
        if (engine_ && engine_gain_ > 0 && !engine_->pcm.empty()) {
            std::size_t cursor = engine_cursor_;
            mix(output, frames, rate, engine_, cursor, engine_gain_);
            engine_cursor_ = cursor % engine_->pcm.size();
        }
        voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [](const Voice& v){ return !v.sound || v.cursor >= v.sound->pcm.size(); }), voices_.end());
        return frames;
    }
private:
    struct Voice { const SfxSound* sound; std::size_t cursor; float gain; };
    static void mix(std::int16_t* out, std::size_t frames, int rate, const SfxSound* sound, std::size_t& cursor, float gain) {
        if (!sound || sound->pcm.empty()) return;
        for (std::size_t i=0;i<frames && cursor<sound->pcm.size();++i,++cursor) {
            const auto value = int(out[i]) + int(float(sound->pcm[cursor]) * gain * float(sound->rate) / float(rate));
            out[i] = static_cast<std::int16_t>(std::clamp(value, -32768, 32767));
        }
    }
    std::vector<Voice> voices_;
    const SfxSound* engine_ = nullptr;
    std::size_t engine_cursor_ = 0;
    float engine_gain_ = 0;
};
}
