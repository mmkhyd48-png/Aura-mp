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

unsigned percent(unsigned nibble) {
    return nibble == 15 ? 100 : nibble * 7;
}
}

std::vector<std::uint8_t> encode_samp_foot_sync(const SampFootSync& sync) {
    const auto& v = sync.velocity;
    if (!valid_position(sync.position) || !finite(sync.rotation) ||
        !finite(sync.surfing_offset) || !(std::hypot(v[0], v[1], v[2]) <= 100)) return {};

    std::vector<std::uint8_t> packet;
    packet.reserve(client_size);
    const auto append = [&packet](std::uint32_t value, unsigned bytes) {
        for (unsigned i = 0; i < bytes; ++i)
            packet.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
    };
    const auto floats = [&append](const auto& values) {
        for (float value : values) {
            std::uint32_t bits;
            std::memcpy(&bits, &value, sizeof(bits));
            append(bits, 4);
        }
    };

    append(samp_foot_sync_id, 1);
    append(sync.left_right, 2);
    append(sync.up_down, 2);
    append(sync.keys, 2);
    floats(sync.position);
    // The client struct stores its quaternion scalar first on the wire.
    floats(std::array<float, 4>{sync.rotation[3], sync.rotation[0],
                                sync.rotation[1], sync.rotation[2]});
    append(sync.health, 1);
    append(sync.armour, 1);
    append(sync.weapon_and_key, 1);
    append(sync.special_action, 1);
    floats(sync.velocity);
    floats(sync.surfing_offset);
    append(sync.surfing_id, 2);
    append(sync.animation_id, 2);
    append(sync.animation_flags, 2);
    return packet;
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

    const bool negative_w = reader.flag();
    const std::array<bool, 3> negative{reader.flag(), reader.flag(), reader.flag()};
    float square_sum = 0;
    for (unsigned axis = 0; axis < 3; ++axis) {
        const float value = reader.word() / 65535.0f;
        sync.rotation[axis] = negative[axis] ? -value : value;
        square_sum += value * value;
    }
    if (square_sum > 1.0001f) return std::nullopt;
    sync.rotation[3] = std::sqrt(std::max(0.0f, 1 - square_sum));
    if (negative_w) sync.rotation[3] = -sync.rotation[3];

    const auto vitals = reader.byte();
    sync.health = percent(vitals >> 4);
    sync.armour = percent(vitals & 15);
    sync.weapon_and_key = reader.byte();
    sync.special_action = reader.byte();
    const float speed = reader.scalar();
    if (!std::isfinite(speed) || speed < 0 || speed > 100) return std::nullopt;
    if (speed > velocity_epsilon) {
        for (auto& axis : sync.velocity)
            axis = (reader.word() / 32767.5f - 1) * speed;
    }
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

} // namespace aura
