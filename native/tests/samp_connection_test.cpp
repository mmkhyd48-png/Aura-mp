#include "aura/samp_session.hpp"

#include <array>
#include <cassert>
#include <chrono>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>
#include <cmath>

namespace {
constexpr std::array<unsigned char, 16> magic = {
    0x00, 0xff, 0xff, 0x00, 0xfe, 0xfe, 0xfe, 0xfe,
    0xfd, 0xfd, 0xfd, 0xfd, 0x12, 0x34, 0x56, 0x78};
void u16(std::vector<unsigned char>& packet, unsigned value) {
    packet.push_back(static_cast<unsigned char>(value >> 8));
    packet.push_back(static_cast<unsigned char>(value));
}
void u32(std::vector<unsigned char>& packet, unsigned value) {
    for (unsigned i = 0; i != 4; ++i) packet.push_back(static_cast<unsigned char>(value >> (8 * i)));
}
}

int main() {
    const auto login = aura::encode_samp_login("Aura_Test", 0x12345678);
    assert(login.size() == 4 + 1 + 1 + 9 + 4 + 1 + 1 + 5);
    aura::SampSessionCodec codec;
    aura::SampRpcMessage outgoing{32, {1, 0}};
    const auto wire = codec.encode_reliable(7, outgoing);
    auto event = codec.decode(wire);
    assert(event.kind == aura::SampPacketKind::rpc && event.sequence == 7);
    assert(event.rpc.id == 32 && event.rpc.payload == outgoing.payload);
    assert(codec.decode(wire).kind == aura::SampPacketKind::ignored);
    const auto ack = codec.decode(aura::SampSessionCodec::encode_ack(7));
    assert(ack.kind == aura::SampPacketKind::ack && ack.sequence == 7);
    aura::SampChatMessage chat;
    assert(aura::decode_samp_chat({93, {2, 'h', 'i', 0xff, 0, 0, 0}}, chat));
    assert(chat.text == "hi" && chat.colour == 0xff);
    std::uint16_t quit_id = 0;
    std::uint8_t quit_reason = 0;
    assert(aura::decode_samp_quit({138, {7, 0, 2}}, quit_id, quit_reason));
    assert(quit_id == 7 && quit_reason == 2);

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
        const auto login = recvfrom(server, input.data(), input.size(), 0,
                                    reinterpret_cast<sockaddr*>(&client), &client_length);
        assert(login >= 10 && input[0] == 0x84 && input[3] == 0);
        std::vector<unsigned char> spawn{0x84, 1, 0, 0, 0, 0xa0, 0x01, 1, 32,
                                         7, 0, 0, 0, 0, 0, 0};
        u32(spawn, 0x41200000); // x = 10
        u32(spawn, 0x00000000); // y = 0
        u32(spawn, 0x42500000); // z = 52
        u32(spawn, 0x00000000); // angle
        u32(spawn, 0xffffffff); // colour
        spawn.push_back(0);
        for (int i = 0; i < 11; ++i) u16(spawn, 0);
        sendto(server, spawn.data(), spawn.size(), 0,
               reinterpret_cast<sockaddr*>(&client), client_length);
        const auto spawn_ack = recvfrom(server, input.data(), input.size(), 0,
                                        reinterpret_cast<sockaddr*>(&client), &client_length);
        assert(spawn_ack >= 7 && input[0] == 0xc0);
        const auto chat = recvfrom(server, input.data(), input.size(), 0,
                                   reinterpret_cast<sockaddr*>(&client), &client_length);
        assert(chat >= 11 && input[0] == 0x84 && input[1] == 1);
        const std::vector<unsigned char> ack{0xc0, 1, 0, 1, 1, 0, 0};
        sendto(server, ack.data(), ack.size(), 0,
               reinterpret_cast<sockaddr*>(&client), client_length);
    });

    aura::SampClientSession connection;
    assert(connection.connect({"127.0.0.1", port}, "Aura_Test", 0x12345678, 1000));
    assert(connection.state() == aura::SampConnectionState::connected);
    assert(connection.poll(1000).kind == aura::SampPacketKind::rpc);
    assert(connection.local_spawn() != nullptr);
    assert(connection.local_spawn()->player_id == 7);
    assert(std::abs(connection.local_spawn()->position[0] - 10.0) < 0.001);
    assert(connection.send_chat("hello"));
    assert(connection.poll(1000).kind == aura::SampPacketKind::ack);
    assert(connection.retransmit_due() == 0);
    connection.disconnect();
    peer.join();
    close(server);
}
