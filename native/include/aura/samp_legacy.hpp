#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <deque>
#include <map>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace aura::legacy {

struct Fragment {
    std::uint16_t id = 0;
    std::uint32_t index = 0, count = 0;
};

struct Message {
    std::uint16_t sequence = 0;
    std::uint8_t reliability = 8;
    std::vector<std::uint8_t> body;
    unsigned bits = 0;
    std::uint8_t channel = 0;
    std::uint16_t order = 0;
    std::optional<Fragment> fragment;
};

// Accepts one parsed record. A true return allows acknowledging it.
class Receiver {
public:
    bool accept(Message message, std::deque<Message>& ready);
private:
    using Clock = std::chrono::steady_clock;
    struct Assembly {
        Clock::time_point created;
        std::vector<std::optional<Message>> parts;
        std::size_t bytes = 0, received = 0;
    };
    bool deliver(Message& message, std::deque<Message>& ready);
    std::map<std::uint16_t, Assembly> fragments_;
    std::array<std::uint16_t, 32> expected_{};
    std::array<std::optional<std::uint16_t>, 32> latest_{};
    std::array<std::map<std::uint16_t, Message>, 32> waiting_;
    std::deque<std::uint16_t> seen_;
    std::size_t waiting_bytes_ = 0;
};

struct Datagram {
    std::vector<Message> messages;
    std::vector<std::pair<std::uint16_t, std::uint16_t>> acknowledgements;
};

std::vector<std::uint8_t> wrap(const std::vector<std::uint8_t>& body, std::uint16_t port);
std::vector<std::uint8_t> encode(std::uint16_t sequence, std::uint8_t reliability,
                                 const std::vector<std::uint8_t>& body);
std::vector<std::uint8_t> ack(std::uint16_t sequence);
std::optional<Datagram> decode(const std::vector<std::uint8_t>& data);
std::vector<std::uint8_t> rpc(std::uint8_t id, const std::vector<std::uint8_t>& body);
std::optional<std::pair<std::uint8_t, std::vector<std::uint8_t>>> read_rpc(const Message& message, unsigned* payload_bits = nullptr);
std::vector<std::uint8_t> respond_to_auth(const std::vector<std::uint8_t>& request);

}
