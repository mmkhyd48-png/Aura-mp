#include "aura/samp_foot_sync.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace aura {
namespace {
static_assert(sizeof(float) == sizeof(std::uint32_t) &&
              std::numeric_limits<float>::is_iec559);

constexpr float velocity_epsilon = 0.00001f;
constexpr std::size_t client_size = 69;

class BroadcastReader {
public:
    BroadcastReader(const std::uint8_t* data, std::size_t size)
        : data_(data), size_(size) {}

    bool flag() { return bits(1) != 0; }
    std::uint8_t byte() { return static_cast<std::uint8_t>(bits(8)); }
    std::uint16_t word() { return static_cast<std::uint16_t>(little_endian(2)); }

    std::uint32_t dword() { return little_endian(4); }

    float scalar() {
        const auto encoded = little_endian(4);
        float result;
        std::memcpy(&result, &encoded, sizeof(result));
        return result;
    }

    std::array<float, 3> vector() { return {scalar(), scalar(), scalar()}; }
    bool complete() const { return valid_ && offset_ == size_; }

private:
    std::uint32_t bits(unsigned count) {
        if (!valid_ || count > size_ - offset_) {
            valid_ = false;
            return 0;
        }
        std::uint32_t result = 0;
        for (unsigned i = 0; i < count; ++i, ++offset_) {
            result = (result << 1) | ((data_[offset_ / 8] >> (7 - offset_ % 8)) & 1);
        }
        return result;
    }

    std::uint32_t little_endian(unsigned bytes) {
        std::uint32_t result = 0;
        for (unsigned i = 0; i < bytes; ++i) result |= bits(8) << (8 * i);
        return result;
    }

    const std::uint8_t* data_;
    std::size_t size_;
    std::size_t offset_ = 0;
    bool valid_ = true;
};

template <std::size_t Size>
bool finite(const std::array<float, Size>& values) {
    return std::all_of(values.begin(), values.end(),
                       [](float value) { return std::isfinite(value); });
}

bool valid_position(const std::array<float, 3>& p) {
    return std::abs(p[0]) < 20000 && std::abs(p[1]) < 20000 &&
           p[2] > -1000 && p[2] < 200000;
}

class ClientWriter {
public:
    std::vector<std::uint8_t> packet;
    void append(std::uint32_t value, unsigned bytes) {
        for (unsigned i = 0; i < bytes; ++i)
            packet.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
    }
    void scalar(float value) {
        std::uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        append(bits, 4);
    }
    template <std::size_t Size>
    void floats(const std::array<float, Size>& values) {
        for (const auto value : values) scalar(value);
    }
    void rotation(const std::array<float, 4>& value) {
        floats(std::array<float, 4>{value[3], value[0], value[1], value[2]});
    }
};

bool read_rotation(BroadcastReader& reader, std::array<float, 4>& rotation) {
    const bool negative_w = reader.flag();
    const std::array<bool, 3> negative{reader.flag(), reader.flag(), reader.flag()};
    float square_sum = 0;
    for (unsigned axis = 0; axis < 3; ++axis) {
        const float value = reader.word() / 65535.0f;
        rotation[axis] = negative[axis] ? -value : value;
        square_sum += value * value;
    }
    if (square_sum > 1.0001f) return false;
    rotation[3] = std::sqrt(std::max(0.0f, 1 - square_sum));
    if (negative_w) rotation[3] = -rotation[3];

    return true;
}

bool read_velocity(BroadcastReader& reader, std::array<float, 3>& velocity) {
    const float speed = reader.scalar();
    if (!std::isfinite(speed) || speed < 0 || speed > 100) return false;
    if (speed > velocity_epsilon) {
        for (auto& axis : velocity)
            axis = (reader.word() / 32767.5f - 1) * speed;
    }
    return true;
}

unsigned percent(unsigned nibble) {
    return nibble == 15 ? 100 : nibble * 7;
}
}

std::vector<std::uint8_t> encode_samp_foot_sync(const SampFootSync& sync) {
    const auto& v = sync.velocity;
    if (!valid_position(sync.position) || !finite(sync.rotation) ||
        !finite(sync.surfing_offset) || !(std::hypot(v[0], v[1], v[2]) <= 100)) return {};

    ClientWriter writer;
    writer.packet.reserve(client_size);
    writer.append(samp_foot_sync_id, 1);
    writer.append(sync.left_right, 2);
    writer.append(sync.up_down, 2);
    writer.append(sync.keys, 2);
    writer.floats(sync.position);
    // The client struct stores its quaternion scalar first on the wire.
    writer.rotation(sync.rotation);
    writer.append(sync.health, 1);
    writer.append(sync.armour, 1);
    writer.append(sync.weapon_and_key, 1);
    writer.append(sync.special_action, 1);
    writer.floats(sync.velocity);
    writer.floats(sync.surfing_offset);
    writer.append(sync.surfing_id, 2);
    writer.append(sync.animation_id, 2);
    writer.append(sync.animation_flags, 2);
    return std::move(writer.packet);
}

std::optional<SampFootSync> decode_samp_foot_sync(const std::uint8_t* body,
                                                 std::size_t bit_count) {
    if (!body || bit_count < 248 || bit_count > 472) return std::nullopt;
    BroadcastReader reader(body, bit_count);
    if (reader.byte() != samp_foot_sync_id) return std::nullopt;
    SampFootSync sync;
    sync.player_id = reader.word();
    if (reader.flag()) sync.left_right = reader.word();
    if (reader.flag()) sync.up_down = reader.word();
    sync.keys = reader.word();
    sync.position = reader.vector();

    if (!read_rotation(reader, sync.rotation)) return std::nullopt;

    const auto vitals = reader.byte();
    sync.health = percent(vitals >> 4);
    sync.armour = percent(vitals & 15);
    sync.weapon_and_key = reader.byte();
    sync.special_action = reader.byte();
    if (!read_velocity(reader, sync.velocity)) return std::nullopt;
    if (reader.flag()) {
        sync.surfing_id = reader.word();
        sync.surfing_offset = reader.vector();
    }
    if (reader.flag()) {
        sync.animation_id = reader.word();
        sync.animation_flags = reader.word();
    }
    if (!reader.complete() || !valid_position(sync.position) ||
        !finite(sync.surfing_offset)) return std::nullopt;
    return sync;
}

std::vector<std::uint8_t> encode_samp_vehicle_sync(const SampVehicleSync& sync) {
    const auto& driver = sync.driver;
    const auto& v = driver.velocity;
    if (!sync.vehicle_id || !valid_position(driver.position) || !finite(driver.rotation) ||
        !(std::hypot(v[0], v[1], v[2]) <= 100) || !std::isfinite(sync.vehicle_health)) return {};
    ClientWriter writer;
    writer.packet.reserve(64);
    writer.append(samp_vehicle_sync_id, 1);
    writer.append(sync.vehicle_id, 2);
    writer.append(driver.left_right, 2);
    writer.append(driver.up_down, 2);
    writer.append(driver.keys, 2);
    writer.rotation(driver.rotation);
    writer.floats(driver.position);
    writer.floats(driver.velocity);
    writer.scalar(sync.vehicle_health);
    writer.append(driver.health, 1);
    writer.append(driver.armour, 1);
    writer.append(driver.weapon_and_key, 1);
    writer.append(sync.siren, 1);
    writer.append(sync.landing_gear, 1);
    writer.append(sync.has_trailer ? sync.trailer_id : 0, 2);
    writer.append(sync.hydra_thrust, 4);
    return std::move(writer.packet);
}

std::optional<SampVehicleSync> decode_samp_vehicle_sync(const std::uint8_t* body,
                                                        std::size_t bit_count) {
    if (!body || bit_count < 304 || bit_count > 400) return std::nullopt;
    BroadcastReader reader(body, bit_count);
    if (reader.byte() != samp_vehicle_sync_id) return std::nullopt;
    SampVehicleSync sync;
    auto& driver = sync.driver;
    driver.player_id = reader.word();
    sync.vehicle_id = reader.word();
    driver.left_right = reader.word();
    driver.up_down = reader.word();
    driver.keys = reader.word();
    if (!read_rotation(reader, driver.rotation)) return std::nullopt;
    driver.position = reader.vector();
    if (!read_velocity(reader, driver.velocity)) return std::nullopt;
    sync.vehicle_health = reader.word();
    const auto vitals = reader.byte();
    driver.health = percent(vitals >> 4);
    driver.armour = percent(vitals & 15);
    driver.weapon_and_key = reader.byte();
    sync.siren = reader.flag();
    sync.landing_gear = reader.flag();
    if (reader.flag()) sync.hydra_thrust = reader.dword();
    sync.has_trailer = reader.flag();
    if (sync.has_trailer) sync.trailer_id = reader.word();
    if (!reader.complete() || !sync.vehicle_id || !valid_position(driver.position)) return std::nullopt;
    return sync;
}

std::optional<SampPassengerSync> decode_samp_passenger_sync(const std::uint8_t* body,
                                                            std::size_t bit_count) {
    // Packet 211 is byte-aligned and consists of the packet/player/vehicle
    // identifiers, the packed drive-by/seat/weapon field, two compressed
    // vitals bytes, three key words and a VEC3 (see open.mp vehicle.hpp).
    constexpr std::size_t minimum_bits = (1 + 2 + 2 + 2 + 1 + 1 + 2 + 2 + 2 + 12) * 8;
    if (!body || bit_count != minimum_bits) return std::nullopt;
    BroadcastReader reader(body, bit_count);
    if (reader.byte() != samp_passenger_sync_id) return std::nullopt;
    SampPassengerSync sync;
    sync.player_id = reader.word();
    sync.vehicle_id = reader.word();
    sync.drive_by_seat_weapon = reader.word();
    const auto health = reader.byte(); const auto armour = reader.byte();
    if (health > 100 || armour > 100) return std::nullopt;
    sync.health = health; sync.armour = armour;
    sync.left_right = reader.word();
    sync.up_down = reader.word();
    sync.keys = reader.word();
    sync.position = reader.vector();
    if (!reader.complete() || !sync.player_id || !sync.vehicle_id ||
        !valid_position(sync.position) || !finite(sync.position)) return std::nullopt;
    return sync;
}

std::vector<std::uint8_t> encode_samp_passenger_sync(const SampPassengerSync& sync) {
    if (!sync.player_id || !sync.vehicle_id || !valid_position(sync.position)) return {};
    ClientWriter writer;
    writer.packet.reserve(27);
    writer.append(samp_passenger_sync_id, 1);
    writer.append(sync.player_id, 2);
    writer.append(sync.vehicle_id, 2);
    writer.append(sync.drive_by_seat_weapon, 2);
    writer.append(sync.health, 1);
    writer.append(sync.armour, 1);
    writer.append(sync.left_right, 2);
    writer.append(sync.up_down, 2);
    writer.append(sync.keys, 2);
    writer.floats(sync.position);
    return std::move(writer.packet);
}

} // namespace aura
