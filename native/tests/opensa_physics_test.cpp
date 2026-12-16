#include "VehiclePhysics.h"
#include "aura/vehicle.hpp"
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

    aura::VehicleState aura_state;
    aura_state.position = {0, 0, 0.5};
    aura_state.handling.use_open_sa(handling);
    aura::GroundCollision empty_ground;
    aura::step_vehicle(aura_state, empty_ground, {}, 0.02);
    if (!aura_state.open_sa_physics) throw std::runtime_error("Aura adapter did not initialize openSA physics");

    aura::VehicleState one_frame;
    one_frame.position = {0, 0, 0.5};
    one_frame.handling.use_open_sa(handling);
    aura::VehicleState five_frames = one_frame;
    aura::GroundCollision no_ground;
    aura::step_vehicle(one_frame, no_ground, {0.5, 0, 0}, 0.1);
    for (int i = 0; i < 5; ++i) aura::step_vehicle(five_frames, no_ground, {0.5, 0, 0}, 0.02);
    if (std::abs(one_frame.position[0] - five_frames.position[0]) > 1e-5 ||
        std::abs(one_frame.position[1] - five_frames.position[1]) > 1e-5 ||
        std::abs(one_frame.speed - five_frames.speed) > 1e-5)
        throw std::runtime_error("Aura vehicle timestep is frame-rate dependent");
}
