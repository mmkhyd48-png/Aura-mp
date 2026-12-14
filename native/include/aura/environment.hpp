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
    PreviewLighting lighting() const { return lighting_; }
    float water_height(float x, float y) const;
    bool has_water() const { return !water_.empty(); }
private:
    sa::Timecyc timecyc_;
    std::vector<sa::WaterPoly> water_;
    PreviewLighting lighting_{};
};
}
