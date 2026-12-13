#include "aura/samp_connection.hpp"

#include <array>
#include <cassert>
#include <chrono>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {
constexpr std::array<unsigned char, 16> magic = {
    0x00, 0xff, 0xff, 0x00, 0xfe, 0xfe, 0xfe, 0xfe,
    0xfd, 0xfd, 0xfd, 0xfd, 0x12, 0x34, 0x56, 0x78};
void u16(std::vector<unsigned char>& packet, unsigned value) {
    packet.push_back(static_cast<unsigned char>(value >> 8));
    packet.push_back(static_cast<unsigned char>(value));
}
}

int main() {
    const int server = socket(AF_INET, SOCK_DGRAM, 0);
    assert(server >= 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;
    assert(bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
    socklen_t length = sizeof(address);
    assert(getsockname(server, reinterpret_cast<sockaddr*>(&address), &length) == 0);
    const auto port = ntohs(address.sin_port);

    std::thread peer([&] {
        std::array<unsigned char, 2048> input{};
        sockaddr_in client{};
        socklen_t client_length = sizeof(client);
        const auto first = recvfrom(server, input.data(), input.size(), 0,
                                     reinterpret_cast<sockaddr*>(&client), &client_length);
        assert(first >= 18 && input[0] == 0x05);
        std::vector<unsigned char> reply1{0x06};
        reply1.insert(reply1.end(), magic.begin(), magic.end());
        for (int i = 0; i < 8; ++i) reply1.push_back(static_cast<unsigned char>(i));
        reply1.push_back(0);
        u16(reply1, 1492);
        sendto(server, reply1.data(), reply1.size(), 0,
               reinterpret_cast<sockaddr*>(&client), client_length);
        const auto second = recvfrom(server, input.data(), input.size(), 0,
                                      reinterpret_cast<sockaddr*>(&client), &client_length);
        assert(second >= 43 && input[0] == 0x07);
        std::vector<unsigned char> reply2{0x08};
        reply2.insert(reply2.end(), magic.begin(), magic.end());
        reply2.insert(reply2.end(), 6, 0);
        for (int i = 0; i < 8; ++i) reply2.push_back(static_cast<unsigned char>(i));
        reply2.insert(reply2.end(), 8, 0);
        reply2.push_back(0);
        reply2.push_back(0);
        u16(reply2, 1492);
        reply2.insert(reply2.end(), 8, 0);
        sendto(server, reply2.data(), reply2.size(), 0,
               reinterpret_cast<sockaddr*>(&client), client_length);
    });

    aura::SampConnection connection;
    assert(connection.connect({"127.0.0.1", port}, 1000));
    assert(connection.state() == aura::SampConnectionState::connected);
    assert(connection.negotiated_mtu() == 1492);
    connection.disconnect();
    assert(connection.state() == aura::SampConnectionState::disconnected);
    peer.join();
    close(server);
}
