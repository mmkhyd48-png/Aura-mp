#include "aura/environment.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace aura {
bool EnvironmentData::load(const std::string& timecyc_path, const std::string& water_path) {
    if (timecyc_path.empty() || water_path.empty() || !timecyc_.Load(timecyc_path) ||
        !sa::LoadWaterDat(water_path, water_)) return false;
    set_time(12.0f, 0);
    return true;
}

void EnvironmentData::set_time(float hour, int weather) {
    if (!std::isfinite(hour)) return;
    hour_ = std::fmod(std::fmod(hour, 24.0f) + 24.0f, 24.0f); weather_ = weather;
    const auto key = timecyc_.Sample(weather_, hour_);
    if (!key.ok) return;
    const auto ambient = (key.ambient[0] + key.ambient[1] + key.ambient[2]) / (3.0f * 255.0f);
    const auto directional = (key.directional[0] + key.directional[1] + key.directional[2]) / (3.0f * 255.0f);
    lighting_.ambient = std::clamp(ambient, 0.05f, 1.0f);
    lighting_.directional = std::clamp(directional, 0.0f, 1.0f - lighting_.ambient);
    for (unsigned i=0;i<3;++i) {
        lighting_.sky_top[i] = std::clamp(key.skyTop[i] / 255.0f, 0.0f, 1.0f);
        lighting_.sky_bottom[i] = std::clamp(key.skyBottom[i] / 255.0f, 0.0f, 1.0f);
        lighting_.fog_color[i] = lighting_.sky_bottom[i];
    }
    // Weather keys are authoritative for colour; weather index only adjusts
    // atmospheric density, keeping transitions smooth without inventing
    // protocol state.
    lighting_.fog_density = std::clamp(0.0015f + 0.00035f * float(std::abs(weather_ % 8)),
                                       0.001f, 0.006f);
    lighting_.water_phase = std::fmod(hour_ * 0.35f, 6.2831853f);
}

float EnvironmentData::water_height(float x, float y) const {
    float result = -std::numeric_limits<float>::infinity();
    for (const auto& poly : water_) {
        float min_x = poly.x[0], max_x = poly.x[0], min_y = poly.y[0], max_y = poly.y[0];
        for (int i = 1; i < poly.n; ++i) {
            min_x = std::min(min_x, poly.x[i]); max_x = std::max(max_x, poly.x[i]);
            min_y = std::min(min_y, poly.y[i]); max_y = std::max(max_y, poly.y[i]);
        }
        if (x >= min_x && x <= max_x && y >= min_y && y <= max_y) {
            for (int i = 0; i < poly.n; ++i) result = std::max(result, poly.z[i]);
        }
    }
    return std::isfinite(result) ? result : std::numeric_limits<float>::quiet_NaN();
}
}
