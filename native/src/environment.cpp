#include "aura/environment.hpp"
#include "aura/water_geometry.hpp"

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
    // Timecyc supplies the original ambient/directional intensities. The
    // simple day arc is a camera-independent approximation until the native
    // sun/shadow system is available.
    const float sun=(hour_-6.0f)*6.2831853f/24.0f;
    lighting_.light_direction={std::cos(sun),0.23f,std::max(0.12f,std::sin(sun))};
}

float EnvironmentData::water_height(float x, float y) const {
    float result = -std::numeric_limits<float>::infinity();
    for (const auto& poly : water_) {
        if (poly.n < 3 || poly.n > 4) continue;
        const auto indices=water_triangle_indices(poly);
        for (int i = 0; i < 6; i+=3) {
            const int ia=indices[i],ib=indices[i+1],ic=indices[i+2];
            if(ia<0||ib<0||ic<0)continue;
            const auto ax = poly.x[ia], ay = poly.y[ia];
            const auto bx = poly.x[ib], by = poly.y[ib];
            const auto cx = poly.x[ic], cy = poly.y[ic];
            const auto denominator = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy);
            if (std::abs(denominator) < 1e-8f) continue;
            const auto u = ((by - cy) * (x - cx) + (cx - bx) * (y - cy)) / denominator;
            const auto v = ((cy - ay) * (x - cx) + (ax - cx) * (y - cy)) / denominator;
            const auto w = 1.0f - u - v;
            if (u >= -1e-5f && v >= -1e-5f && w >= -1e-5f)
                result = std::max(result, u * poly.z[ia] + v * poly.z[ib] + w * poly.z[ic]);
        }
    }
    return std::isfinite(result) ? result : std::numeric_limits<float>::quiet_NaN();
}
}
