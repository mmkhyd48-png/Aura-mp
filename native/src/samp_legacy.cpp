#include "aura/samp_legacy.hpp"

#include <algorithm>
#include <array>

namespace aura::legacy {
namespace {
// The legacy datagram byte mapping is a fixed protocol parameter.
constexpr std::array<std::uint8_t, 256> substitution{
    0x27, 0x69, 0xfd, 0x87, 0x60, 0x7d, 0x83, 0x02, 0xf2, 0x3f, 0x71, 0x99, 0xa3, 0x7c, 0x1b, 0x9d,
    0x76, 0x30, 0x23, 0x25, 0xc5, 0x82, 0x9b, 0xeb, 0x1e, 0xfa, 0x46, 0x4f, 0x98, 0xc9, 0x37, 0x88,
    0x18, 0xa2, 0x68, 0xd6, 0xd7, 0x22, 0xd1, 0x74, 0x7a, 0x79, 0x2e, 0xd2, 0x6d, 0x48, 0x0f, 0xb1,
    0x62, 0x97, 0xbc, 0x8b, 0x59, 0x7f, 0x29, 0xb6, 0xb9, 0x61, 0xbe, 0xc8, 0xc1, 0xc6, 0x40, 0xef,
    0x11, 0x6a, 0xa5, 0xc7, 0x3a, 0xf4, 0x4c, 0x13, 0x6c, 0x2b, 0x1c, 0x54, 0x56, 0x55, 0x53, 0xa8,
    0xdc, 0x9c, 0x9a, 0x16, 0xdd, 0xb0, 0xf5, 0x2d, 0xff, 0xde, 0x8a, 0x90, 0xfc, 0x95, 0xec, 0x31,
    0x85, 0xc2, 0x01, 0x06, 0xdb, 0x28, 0xd8, 0xea, 0xa0, 0xda, 0x10, 0x0e, 0xf0, 0x2a, 0x6b, 0x21,
    0xf1, 0x86, 0xfb, 0x65, 0xe1, 0x6f, 0xf6, 0x26, 0x33, 0x39, 0xae, 0xbf, 0xd4, 0xe4, 0xe9, 0x44,
    0x75, 0x3d, 0x63, 0xbd, 0xc0, 0x7b, 0x9e, 0xa6, 0x5c, 0x1f, 0xb2, 0xa4, 0xc4, 0x8d, 0xb3, 0xfe,
    0x8f, 0x19, 0x8c, 0x4d, 0x5e, 0x34, 0xcc, 0xf9, 0xb5, 0xf3, 0xf8, 0xa1, 0x50, 0x04, 0x93, 0x73,
    0xe0, 0xba, 0xcb, 0x45, 0x35, 0x1a, 0x49, 0x47, 0x6e, 0x2f, 0x51, 0x12, 0xe2, 0x4a, 0x72, 0x05,
    0x66, 0x70, 0xb8, 0xcd, 0x00, 0xe5, 0xbb, 0x24, 0x58, 0xee, 0xb4, 0x80, 0x81, 0x36, 0xa9, 0x67,
    0x5a, 0x4b, 0xe8, 0xca, 0xcf, 0x9f, 0xe3, 0xac, 0xaa, 0x14, 0x5b, 0x5f, 0x0a, 0x3b, 0x77, 0x92,
    0x09, 0x15, 0x4e, 0x94, 0xad, 0x17, 0x64, 0x52, 0xd3, 0x38, 0x43, 0x0d, 0x0c, 0x07, 0x3c, 0x1d,
    0xaf, 0xed, 0xe7, 0x08, 0xb7, 0x03, 0xe6, 0x8e, 0xab, 0x91, 0x89, 0x3e, 0x2c, 0x96, 0x42, 0xd9,
    0x78, 0xdf, 0xd0, 0x57, 0x5d, 0x84, 0x41, 0x7e, 0xce, 0xf7, 0x32, 0xc3, 0xd5, 0x20, 0x0b, 0xa7,
};

class Writer {
public:
    void bits(std::uint32_t value, unsigned count) {
        for (unsigned bit = count; bit > 0; --bit) {
            if (offset_ % 8 == 0) data.push_back(0);
            data.back() |= ((value >> (bit - 1)) & 1) << (7 - offset_++ % 8);
        }
    }
    void word(std::uint32_t value, unsigned width) {
        for (unsigned i = 0; i < width; ++i) bits((value >> (i * 8)) & 0xff, 8);
    }
    void compact(std::uint32_t value, unsigned width) {
        while (width > 1 && (value >> ((width - 1) * 8)) == 0) {
            bits(1, 1);
            --width;
        }
        if (width > 1) {
            bits(0, 1);
            word(value, width);
        } else {
            const bool nibble = value < 16;
            bits(nibble, 1);
            bits(value, nibble ? 4 : 8);
        }
    }
    void align() { offset_ = static_cast<unsigned>(data.size() * 8); }
    std::vector<std::uint8_t> data;
private:
    unsigned offset_ = 0;
};

class Reader {
public:
    Reader(const std::vector<std::uint8_t>& data, unsigned limit)
        : data_(data), limit_(limit) {}
    std::uint32_t bits(unsigned count) {
        if (count > remaining()) { valid = false; return 0; }
        std::uint32_t value = 0;
        for (unsigned i = 0; i < count; ++i, ++offset_)
            value = (value << 1) | ((data_[offset_ / 8] >> (7 - offset_ % 8)) & 1);
        return value;
    }
    std::uint32_t word(unsigned width) {
        std::uint32_t value = 0;
        for (unsigned i = 0; i < width; ++i) value |= bits(8) << (i * 8);
        return value;
    }
    std::uint32_t compact(unsigned width) {
        while (width > 1) {
            if (!bits(1)) return word(width);
            --width;
        }
        return bits(bits(1) ? 4 : 8);
    }
    void align() { bits((8 - offset_ % 8) % 8); }
    unsigned remaining() const { return valid ? limit_ - offset_ : 0; }
    bool valid = true;
private:
    const std::vector<std::uint8_t>& data_;
    unsigned limit_;
    unsigned offset_ = 0;
};

std::uint32_t rotate(std::uint32_t word, unsigned shift) {
    return (word << shift) | (word >> (32 - shift));
}

// SHA-1 is required by the historical authentication wire format.
std::array<std::uint32_t, 5> sha1(std::vector<std::uint8_t> input) {
    const auto bit_length = static_cast<std::uint64_t>(input.size()) * 8;
    input.push_back(0x80);
    input.resize((input.size() + 8 + 63) / 64 * 64 - 8, 0);
    for (unsigned shift = 64; shift > 0; shift -= 8)
        input.push_back(static_cast<std::uint8_t>(bit_length >> (shift - 8)));
    std::array<std::uint32_t, 5> hash{0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0};
    for (std::size_t block = 0; block < input.size(); block += 64) {
        std::array<std::uint32_t, 80> words{};
        for (unsigned i = 0; i < 64; ++i) words[i / 4] = (words[i / 4] << 8) | input[block + i];
        for (unsigned i = 16; i < 80; ++i)
            words[i] = rotate(words[i-3] ^ words[i-8] ^ words[i-14] ^ words[i-16], 1);
        auto [a, b, c, d, e] = hash;
        constexpr std::array<std::uint32_t, 4> constants{0x5a827999, 0x6ed9eba1, 0x8f1bbcdc, 0xca62c1d6};
        for (unsigned i = 0; i < words.size(); ++i) {
            const unsigned round = i / 20;
            std::uint32_t mix = b ^ c ^ d;
            if (round == 0) mix = (b & c) | (~b & d);
            if (round == 2) mix = (b & c) | (b & d) | (c & d);
            const auto next = rotate(a, 5) + mix + e + constants[round] + words[i];
            e = d; d = c; c = rotate(b, 30); b = a; a = next;
        }
        hash[0] += a; hash[1] += b; hash[2] += c; hash[3] += d; hash[4] += e;
    }
    return hash;
}
}

std::vector<std::uint8_t> wrap(const std::vector<std::uint8_t>& body, std::uint16_t port) {
    if (body.empty() || body.size() >= 1500) return {};
    std::vector<std::uint8_t> wire(1);
    const auto port_mask = static_cast<std::uint8_t>(port ^ 0xcc);
    for (std::size_t i = 0; i < body.size(); ++i) {
        wire[0] ^= body[i] & 0xaa;
        wire.push_back(substitution[body[i]] ^ (i % 2 ? port_mask : 0));
    }
    return wire;
}

std::vector<std::uint8_t> encode(std::uint16_t sequence, std::uint8_t reliability,
                                 const std::vector<std::uint8_t>& body) {
    Writer writer;
    writer.bits(0, 1); // No ACK range list.
    writer.word(sequence, 2);
    writer.bits(reliability, 4);
    writer.bits(0, 1); // Unsplit message.
    writer.compact(static_cast<unsigned>(body.size() * 8), 2);
    writer.align();
    writer.data.insert(writer.data.end(), body.begin(), body.end());
    return std::move(writer.data);
}

std::vector<std::uint8_t> ack(std::uint16_t sequence) {
    Writer writer;
    writer.bits(1, 1);
    writer.compact(1, 2);
    writer.bits(1, 1);
    writer.word(sequence, 2);
    return std::move(writer.data);
}

std::optional<Datagram> decode(const std::vector<std::uint8_t>& data) {
    if (data.empty() || data.size() > 1500) return std::nullopt;
    Reader reader(data, static_cast<unsigned>(data.size() * 8));
    Datagram incoming;
    if (reader.bits(1)) {
        const auto count = reader.compact(2);
        if (count > reader.remaining() / 17) return std::nullopt;
        for (unsigned i = 0; i < count; ++i) {
            const bool singleton = reader.bits(1);
            const auto first = reader.word(2);
            const auto last = singleton ? first : reader.word(2);
            if (last < first) return std::nullopt;
            incoming.acknowledgements.emplace_back(first, last);
        }
    }
    while (reader.remaining() >= 22) {
        Message item;
        item.sequence = reader.word(2);
        item.reliability = reader.bits(4);
        if (item.reliability < 6 || item.reliability > 10) return std::nullopt;
        if (item.reliability != 6 && item.reliability != 8) {
            item.channel = reader.bits(5);
            item.order = reader.word(2);
        }
        const bool split = reader.bits(1);
        if (split) {
            item.fragment = Fragment{static_cast<std::uint16_t>(reader.word(2)),
                                     reader.compact(4), reader.compact(4)};
        }
        item.bits = reader.compact(2);
        reader.align();
        const auto bytes = (item.bits + 7) / 8;
        if (!bytes || bytes > reader.remaining() / 8) return std::nullopt;
        item.body.reserve(bytes);
        for (unsigned i = 0; i < bytes; ++i) item.body.push_back(reader.bits(8));
        incoming.messages.push_back(std::move(item));
    }
    if (!reader.valid) return std::nullopt;
    return incoming;
}

bool Receiver::deliver(Message& message, std::deque<Message>& ready) {
    const auto channel = message.channel;
    if (message.reliability == 9) {
        auto& next = expected_[channel];
        auto& queue = waiting_[channel];
        const auto distance = static_cast<std::uint16_t>(message.order - next);
        if (distance >= 0x8000) return true;
        if (distance != 0) {
            if (queue.count(message.order)) return true;
            if (distance > 128 || waiting_bytes_ + message.body.size() > 1024 * 1024)
                return false;
            waiting_bytes_ += message.body.size();
            queue.emplace(message.order, std::move(message));
            return true;
        }
        ready.push_back(std::move(message));
        while (true) {
            auto pending = queue.find(++next);
            if (pending == queue.end()) break;
            waiting_bytes_ -= pending->second.body.size();
            ready.push_back(std::move(pending->second));
            queue.erase(pending);
        }
        return true;
    }
    if (message.reliability == 7 || message.reliability == 10) {
        auto& previous = latest_[channel];
        if (previous && static_cast<std::uint16_t>(message.order - *previous - 1) >= 0x7fff)
            return true;
        previous = message.order;
    }
    ready.push_back(std::move(message));
    return true;
}

bool Receiver::accept(Message message, std::deque<Message>& ready) {
    if (message.channel >= expected_.size() || message.body.empty() || !message.bits ||
        (message.bits + std::uint64_t{7}) / 8 != message.body.size()) return false;
    if (!fragments_.empty()) {
        const auto now = Clock::now();
        for (auto it = fragments_.begin(); it != fragments_.end();) {
            if (now - it->second.created >= std::chrono::seconds(15)) it = fragments_.erase(it);
            else ++it;
        }
    }
    const auto sequence = message.sequence;
    if (std::find(seen_.begin(), seen_.end(), sequence) != seen_.end()) return true;
    if (message.fragment) {
        const auto split = *message.fragment;
        if (split.count < 2 || split.count > 256 || split.index >= split.count ||
            message.body.size() > 1500 ||
            (split.index + 1 != split.count && message.bits % 8 != 0)) return false;
        if (!fragments_.count(split.id)) {
            if (fragments_.size() >= 16) return false;
            fragments_.emplace(split.id, Assembly{Clock::now(), std::vector<std::optional<Message>>(split.count)});
        }
        auto found = fragments_.find(split.id);
        auto& assembly = found->second;
        if (assembly.parts.size() != split.count) return false;
        auto& slot = assembly.parts[split.index];
        if (slot) return slot->body == message.body && slot->bits == message.bits;
        if (assembly.bytes + message.body.size() > 256 * 1024) return false;
        if (assembly.received + 1 == split.count) {
            Message complete = split.index == 0 ? message : *assembly.parts.front();
            complete.fragment.reset();
            complete.body.clear();
            complete.bits = 0;
            complete.body.reserve(assembly.bytes + message.body.size());
            for (std::size_t index = 0; index < assembly.parts.size(); ++index) {
                const auto& part = index == split.index ? message : *assembly.parts[index];
                if (part.channel != complete.channel || part.order != complete.order ||
                    part.reliability != complete.reliability) return false;
                complete.body.insert(complete.body.end(), part.body.begin(), part.body.end());
                complete.bits += part.bits;
            }
            if (!deliver(complete, ready)) return false;
            fragments_.erase(found);
        } else {
            assembly.bytes += message.body.size();
            ++assembly.received;
            slot = std::move(message);
        }
    } else if (!deliver(message, ready)) {
        return false;
    }
    seen_.push_back(sequence);
    if (seen_.size() > 1024) seen_.pop_front();
    return true;
}

std::vector<std::uint8_t> rpc(std::uint8_t id, const std::vector<std::uint8_t>& body) {
    Writer writer;
    writer.word(20, 1);
    writer.word(id, 1);
    writer.compact(static_cast<unsigned>(body.size() * 8), 4);
    for (const auto value : body) writer.word(value, 1);
    return std::move(writer.data);
}

std::optional<std::pair<std::uint8_t, std::vector<std::uint8_t>>> read_rpc(const Message& message, unsigned* payload_bits) {
    if (message.bits > message.body.size() * 8) return std::nullopt;
    Reader reader(message.body, message.bits);
    if (reader.bits(8) != 20) return std::nullopt;
    const auto id = static_cast<std::uint8_t>(reader.bits(8));
    auto bits = reader.compact(4);
    if (!reader.valid || bits > reader.remaining()) return std::nullopt;
    const auto exact_bits = bits;
    std::vector<std::uint8_t> body;
    while (bits >= 8) {
        body.push_back(reader.bits(8));
        bits -= 8;
    }
    if (bits) body.push_back(static_cast<std::uint8_t>(reader.bits(bits) << (8 - bits)));
    if (payload_bits) *payload_bits = exact_bits;
    return std::pair{id, std::move(body)};
}

std::vector<std::uint8_t> respond_to_auth(const std::vector<std::uint8_t>& request) {
    if (request.size() < 3 || request[0] != 12 ||
        request[1] != request.size() - 2) return {};
    const auto begin = request.begin() + 2;
    const auto end = std::find(begin, request.end(), 0);
    const auto digest = sha1({begin, end});
    // The legacy mask is the effective byte mask after folding the fixed XORs.
    constexpr std::array<std::uint8_t, 20> mask{
        0x73, 0xa9, 0xb8, 0xb5, 0xc1, 0x8c, 0x1c, 0x1c, 0x1c, 0x1c,
        0xda, 0xdb, 0xdc, 0x07, 0xc8, 0xa8, 0x98, 0x01, 0x80, 0x0c};
    constexpr char hex[] = "0123456789ABCDEF";
    std::vector<std::uint8_t> response{12, 40};
    for (unsigned i = 0; i < mask.size(); ++i) {
        const auto value = static_cast<std::uint8_t>(digest[i / 4] >> (8 * (i % 4))) ^ mask[i];
        response.push_back(hex[value >> 4]);
        response.push_back(hex[value & 15]);
    }
    return response;
}
}
