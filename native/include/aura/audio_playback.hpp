#pragma once
#include "aura/audio_mixer.hpp"
#include "RadioStream.h"
#include <list>
#include <memory>
#include <mutex>

namespace aura {
// One control thread owns the catalog, raw track reader and cache. The mixed
// output may be pulled by a separate audio thread. Keep file I/O off that path.
class AudioPlayback {
public:
    explicit AudioPlayback(std::size_t pcm_budget = 16 * 1024 * 1024) : budget_(pcm_budget) {}

    bool load(const std::string& directory) {
        SfxBanks banks;
        TrackTable tracks;
        if (!banks.load(directory) || !tracks.load(directory) || tracks.packs.empty()) return false;
        banks_ = std::move(banks);
        tracks_ = std::move(tracks);
        track_.reset();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            mixer_.clear();
        }
        cache_.clear();
        bytes_ = 0;
        return true;
    }

    bool play(int bank, int sound, float gain = 1) {
        if (bank < 0 || sound < 0 || !std::isfinite(gain) || gain < 0 || gain > 2) return false;
        auto hit = std::find_if(cache_.begin(), cache_.end(), [&](const Entry& entry) {
            return entry.bank == bank && entry.sound == sound;
        });
        if (hit != cache_.end()) {
            cache_.splice(cache_.end(), cache_, hit);
        } else {
            SfxSound clip;
            if (!banks_.loadSound(bank, sound, budget_, clip) || clip.pcm.empty() || clip.rate <= 0)
                return false;
            const auto size = clip.pcm.size() * sizeof(std::int16_t);
            if (!make_room(size)) return false;
            cache_.push_back({bank, sound, std::move(clip)});
            bytes_ += size;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        return mixer_.play(cache_.back().clip, gain);
    }

    std::size_t read_mixed(std::int16_t* output, std::size_t frames) {
        std::lock_guard<std::mutex> lock(mutex_);
        return mixer_.read(output, frames);
    }
    std::size_t cached_bytes() const { return bytes_; }
    void trim() { make_room(0); }

    bool open_track(std::size_t index) {
        // Vorbis borrows its compressed buffer. Validate a separate decoder
        // before releasing the old track so a failed selection can keep playing.
        auto candidate = std::make_unique<RadioStream>();
        if (!candidate->openTrack(tracks_, index) || candidate->channels < 1 ||
            candidate->channels > 2 || candidate->rate <= 0) return false;
        track_ = std::move(candidate);
        return true;
    }
    int channels() const noexcept { return track_ ? track_->channels : 0; }
    int rate() const noexcept { return track_ ? track_->rate : 0; }
    std::size_t read_track(std::int16_t* output, std::size_t frames) {
        return track_ ? track_->read(output, frames) : 0;
    }

private:
    struct Entry { int bank, sound; SfxSound clip; };
    // List nodes keep borrowed PCM addresses stable across LRU promotion.
    // A zero request is a memory warning and drops every idle clip.
    bool make_room(std::size_t size) {
        if (size > budget_) return false;
        std::list<Entry> retired;
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto it = cache_.begin(); it != cache_.end();) {
            if (size && cache_.size() < 128 && bytes_ <= budget_ - size) break;
            if (mixer_.playing(it->clip)) { ++it; continue; }
            bytes_ -= it->clip.pcm.size() * sizeof(std::int16_t);
            retired.splice(retired.end(), cache_, it++);
        }
        return bytes_ <= budget_ - size;
    }

    const std::size_t budget_;
    std::size_t bytes_ = 0;
    std::list<Entry> cache_;
    SfxBanks banks_;
    TrackTable tracks_;
    std::unique_ptr<RadioStream> track_;
    std::mutex mutex_;
    AudioMixer mixer_;
};
}
