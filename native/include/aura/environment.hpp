#pragma once

#include "aura/mesh_preview.hpp"
#include "Timecyc.h"
#include "WaterDat.h"

#include <string>
#include <vector>

namespace aura {
class EnvironmentData {
public:
    bool load(const std::string& timecyc_path, const std::string& water_path);
    void set_time(float hour, int weather);
    void update(float seconds) { set_time(hour_ + seconds / 3600.0f, weather_); }
    PreviewLighting lighting() const { return lighting_; }
    float water_height(float x, float y) const;
    bool has_water() const { return !water_.empty(); }
    const std::vector<sa::WaterPoly>& water_polygons() const noexcept { return water_; }
    std::array<float,3> sky_top() const { return lighting_.sky_top; }
    std::array<float,3> sky_bottom() const { return lighting_.sky_bottom; }
private:
    sa::Timecyc timecyc_;
    std::vector<sa::WaterPoly> water_;
    PreviewLighting lighting_{};
    float hour_ = 12;
    int weather_ = 0;
};
}
