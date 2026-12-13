#include "VehiclePhysics.h"
#include <cmath>
#include <stdexcept>

int main() {
    HandlingData handling;
    handling.name = "AURA_TEST";
    handling.mass = 1500;
    handling.turnMass = 3000;
    handling.dragMult = 2;
    handling.percentSubmerged = 85;
    handling.tractionMult = 0.8f;
    handling.tractionLoss = 0.9f;
    handling.tractionBias = 0.5f;
    handling.numGears = 5;
    handling.maxVelocity = 160;
    handling.engineAccel = 10;
    handling.engineInertia = 5;
    handling.driveType = 'R';
    handling.brakeDecel = 8;
    handling.brakeBias = 0.5f;
    handling.steeringLock = 30;
    handling.suspForce = 1;
    handling.suspDamping = 0.1f;
    handling.suspUpper = 0.2f;
    handling.suspLower = -0.15f;
    handling.suspBias = 0.5f;
    handling.damageMult = 1;
    vp::V3 wheels[4] = {{-0.85f, 1.4f, -0.45f}, {-0.85f, -1.4f, -0.45f},
                        {0.85f, 1.4f, -0.45f}, {0.85f, -1.4f, -0.45f}};
    vp::CarPhysics car;
    car.init(handling, wheels, 0.7f);
    car.place({0, 0, 0.5f}, 0);
    const vp::GroundFn ground = [](float, float, float from, float to, vp::GroundHit& hit) {
        if (from < 0 || to > 0) return false;
        hit.z = 0;
        hit.adhesion = 4.5f;
        return true;
    };
    vp::Input gas;
    gas.gas = 1;
    for (int i = 0; i < 250; ++i) car.step(1, gas, ground);
    if (!(car.forwardSpeed() > 0 && car.wheelsOnGround > 0 && std::isfinite(car.pos.z)))
        throw std::runtime_error("openSA vehicle physics did not advance");
    const auto speed = car.forwardSpeed();
    gas = {};
    gas.brake = 1;
    for (int i = 0; i < 250; ++i) car.step(1, gas, ground);
    if (!(car.forwardSpeed() < speed)) throw std::runtime_error("openSA braking did not reduce speed");
}
