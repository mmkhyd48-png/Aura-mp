#pragma once

#include <cstddef>
#include <chrono>
#include <map>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace aura::legacy {

struct Message {
    std::uint16_t sequence = 0;
    std::uint8_t reliability = 8;
    std::vector<std::uint8_t> body;
    unsigned bits = 0;
    std::optional<std::uint16_t> split_id;
    std::uint32_t split_index = 0, split_count = 0;
};

// Receive-only bounded fragment assembly. Non-final fragments must be byte aligned.
class FragmentAssembler {
public:
    std::optional<Message> accept(Message message);
    void clear() noexcept { groups_.clear(); }
private:
    struct Group {
        std::chrono::steady_clock::time_point created;
        std::vector<std::optional<Message>> parts;
        std::size_t bytes = 0, received = 0;
        std::uint8_t reliability = 0;
    };
    std::map<std::uint16_t, Group> groups_;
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
std::optional<std::pair<std::uint8_t, std::vector<std::uint8_t>>> read_rpc(const Message& message);
std::vector<std::uint8_t> respond_to_auth(const std::vector<std::uint8_t>& request);

}
