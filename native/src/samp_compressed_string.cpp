#include "aura/samp_compressed_string.hpp"
#include <algorithm>
#include <array>
#include <limits>
#include <utility>

namespace aura {
namespace {
// Frequency table reproduced from the BSD-licensed RakNet StringCompressor.
// Copyright (c) 2014, Oculus VR, Inc. All rights reserved.
// See native/third_party/raknet_string/LICENSE and ORIGIN.md.
constexpr std::array<unsigned, 256> frequencies{
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 722, 0, 0, 2, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    11084, 58, 63, 1, 0, 31, 0, 317, 64, 64, 44, 0, 695, 62, 980, 266,
    69, 67, 56, 7, 73, 3, 14, 2, 69, 1, 167, 9, 1, 2, 25, 94,
    0, 195, 139, 34, 96, 48, 103, 56, 125, 653, 21, 5, 23, 64, 85, 44,
    34, 7, 92, 76, 147, 12, 14, 57, 15, 39, 15, 1, 1, 1, 2, 3,
    0, 3611, 845, 1077, 1884, 5870, 841, 1057, 2501, 3212, 164, 531, 2019, 1330, 3056, 4037,
    848, 47, 2586, 2919, 4771, 1707, 535, 1106, 152, 1243, 100, 0, 2, 0, 10, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

struct Node {
    unsigned frequency = 0;
    int left = -1, right = -1, value = -1;
};
struct Tree {
    std::array<Node, 511> nodes{};
    int root = -1;
    Tree() {
        std::vector<int> queue;
        queue.reserve(256);
        // The protocol inserts newly constructed equal-weight nodes before
        // existing ones. A stable sort or ordinary priority_queue is not
        // equivalent for the many low-frequency symbols.
        auto enqueue = [&](int id) {
            const auto it = std::lower_bound(queue.begin(), queue.end(), nodes[id].frequency,
                [&](int known, unsigned weight) { return nodes[known].frequency < weight; });
            queue.insert(it, id);
        };
        for (int symbol = 0; symbol < 256; ++symbol) {
            nodes[symbol] = {std::max(1u, frequencies[symbol]), -1, -1, symbol};
            enqueue(symbol);
        }
        for (int id = 256; id < 511; ++id) {
            const auto left = queue[0], right = queue[1];
            queue.erase(queue.begin(), queue.begin() + 2);
            nodes[id] = {nodes[left].frequency + nodes[right].frequency, left, right, -1};
            enqueue(id);
        }
        root = queue.front();
    }
};
class Bits {
public:
    Bits(const std::vector<std::uint8_t>& bytes, std::size_t start, std::size_t end)
        : bytes_(bytes), at_(start), end_(end) {}
    bool take(unsigned n, unsigned& result) {
        if (n > 16 || n > left()) return false;
        result = 0;
        while (n--) {
            result = (result << 1) | ((bytes_[at_ / 8] >> (7 - at_ % 8)) & 1u);
            ++at_;
        }
        return true;
    }
    // Legacy RakNet writes an unsigned short (not the modern uint32 length).
    bool compressed16(unsigned& length) {
        unsigned flag = 0, low = 0, high = 0;
        if (!take(1, flag)) return false;
        if (flag == 0) {
            if (!take(8, low) || !take(8, high)) return false;
            length = low | (high << 8);
            return true;
        }
        if (!take(1, flag) || !take(flag ? 4 : 8, low)) return false;
        length = low;
        return true;
    }
    std::size_t left() const { return end_ - at_; }
private:
    const std::vector<std::uint8_t>& bytes_;
    std::size_t at_, end_;
};

const Tree& default_tree() {
    static const Tree tree;
    return tree;
}
}

std::optional<std::string> decode_samp_compressed_string(
    const std::vector<std::uint8_t>& data, std::size_t byte_offset,
    std::optional<std::size_t> payload_bits, std::size_t max_bytes) {
    if (data.size() > std::numeric_limits<std::size_t>::max() / 8 ||
        byte_offset > data.size() || max_bytes > 4096) return std::nullopt;
    const auto stored_bits = data.size() * 8;
    const auto end = payload_bits.value_or(stored_bits);
    if (end > stored_bits || stored_bits - end > 7 || byte_offset * 8 > end)
        return std::nullopt;

    Bits bits(data, byte_offset * 8, end);
    unsigned encoded = 0;
    if (!bits.compressed16(encoded) || encoded % 8 || encoded > bits.left())
        return std::nullopt;
    // The compressed string is the final RPC field. Reject extra data.
    const auto leftover = bits.left() - encoded;
    if ((payload_bits && leftover != 0) || leftover > 7) return std::nullopt;

    const auto& tree = default_tree();
    std::string output;
    output.reserve(std::min<std::size_t>(encoded / 4, max_bytes));
    int node = tree.root;
    unsigned partial = 0;
    for (unsigned i = 0; i < encoded; ++i) {
        unsigned bit = 0;
        if (!bits.take(1, bit)) return std::nullopt;
        node = bit == 0 ? tree.nodes[node].left : tree.nodes[node].right;
        if (node < 0) return std::nullopt;
        ++partial;
        const int value = tree.nodes[node].value;
        if (value >= 0) {
            if (value == 0 || output.size() == max_bytes) return std::nullopt;
            output.push_back(static_cast<char>(value));
            node = tree.root;
            partial = 0;
        }
    }
    // EncodeArray pads its bitstream to a byte using an incomplete code.
    // It can leave at most seven bits after the last complete character.
    if (partial > 7) return std::nullopt;
    unsigned padding = 0;
    if (!bits.take(static_cast<unsigned>(leftover), padding) || padding != 0)
        return std::nullopt;
    return output;
}
}
