#include "Timecyc.h"
#include "WaterDat.h"
#include "aura/environment.hpp"
#include <fstream>
#include <cmath>
#include <stdexcept>

int main() {
    const auto timecyc = std::string("/tmp/aura-timecyc-fixture.txt");
    const auto water = std::string("/tmp/aura-water-fixture.txt");
    {
        std::ofstream out(timecyc);
        for (int key = 0; key < 8; ++key) {
            for (int i = 0; i < 21; ++i) out << (20 + key + i) << ' ';
            out << "1 2 3 10 20 30 1000 500 1 2 3 4 5 6 7 8 9 10 11\n";
        }
    }
    {
        std::ofstream out(water);
        out << "0 0 0 1 0 0.5 0.25 10 0 0 0 1 0.5 0.25 10 10 0 0 1 0.5 0.25\n";
    }
    sa::Timecyc cycle;
    if (!cycle.Load(timecyc) || cycle.NumWeathers() != 1 || !cycle.Sample(0, 6).ok)
        throw std::runtime_error("openSA timecyc parser failed");
    std::vector<sa::WaterPoly> polygons;
    if (!sa::LoadWaterDat(water, polygons) || polygons.size() != 1 || polygons[0].n != 3)
        throw std::runtime_error("openSA water parser failed");
    aura::EnvironmentData environment;
    if (!environment.load(timecyc, water) || !environment.has_water() ||
        !std::isfinite(environment.water_height(2, 2)) || environment.lighting().ambient <= 0)
        throw std::runtime_error("Aura environment adapter failed");
    const auto sloped = std::string("/tmp/aura-sloped-water-fixture.txt");
    {
        std::ofstream out(sloped);
        out << "0 0 0 1 0 0.5 0.25 4 0 4 1 0 0.5 0.25 0 4 4 1 0 0.5 0.25\n";
    }
    aura::EnvironmentData sloped_environment;
    if (!sloped_environment.load(timecyc, sloped) ||
        std::abs(sloped_environment.water_height(1, 1) - 2.0f) > 1e-4f ||
        std::isfinite(sloped_environment.water_height(6, 6)))
        throw std::runtime_error("Sloped water interpolation failed");
    {
        std::ofstream out(sloped);
        // Original row-strip quad: (0,0),(4,0),(0,4),(4,4).
        out << "0 0 2 0 0 0 0 4 0 2 0 0 0 0 0 4 2 0 0 0 0 4 4 2 0 0 0 0 1\n";
    }
    aura::EnvironmentData strip;
    if(!strip.load(timecyc,sloped)||std::abs(strip.water_height(3.5f,3.0f)-2.0f)>1e-4f)
        throw std::runtime_error("Processed water quad lost half its original coverage");
}
