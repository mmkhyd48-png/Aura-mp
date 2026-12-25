#include "aura/samp_session.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <chrono>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>
#include <cmath>
#include <limits>

namespace {
void check(bool ok) { if (!ok) throw std::runtime_error("SA-MP connection regression"); }


constexpr std::array<unsigned char, 16> magic = {
    0x00, 0xff, 0xff, 0x00, 0xfe, 0xfe, 0xfe, 0xfe,
    0xfd, 0xfd, 0xfd, 0xfd, 0x12, 0x34, 0x56, 0x78};
// Wire fixtures describe opposite directions of packet 207. The broadcast
// exercises all option flags and an unaligned negative quaternion component.
const std::vector<std::uint8_t> broadcast{
    0xcf, 0x07, 0x00, 0xc0, 0x7f, 0xdf, 0xc0, 0x0d, 0x04, 0x80, 0x00, 0x08,
    0x10, 0x40, 0x00, 0x28, 0x30, 0x40, 0x00, 0x14, 0x10, 0x84, 0x00, 0x00,
    0x00, 0x00, 0x12, 0xd7, 0xde, 0x14, 0x0c, 0x00, 0x00, 0x01, 0x03, 0xff,
    0xff, 0xfd, 0xff, 0xfd, 0xfe, 0x06, 0x00, 0x00, 0x01, 0x00, 0x7e, 0x00,
    0x00, 0x01, 0x80, 0x00, 0x00, 0x80, 0x81, 0x23, 0x01, 0x56, 0x04};
const std::vector<std::uint8_t> idle_broadcast{
    0xcf, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x10, 0x40, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x14, 0x10, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03,
    0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
const std::vector<std::uint8_t> client_body{
    0xcf, 0x80, 0xff, 0x7f, 0x00, 0x34, 0x12, 0x00, 0x00, 0x20, 0x41, 0x00,
    0x00, 0xa0, 0xc1, 0x00, 0x00, 0x50, 0x42, 0x00, 0x00, 0x40, 0x3f, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xbf, 0x64,
    0x31, 0x85, 0x03, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3f, 0x00, 0x00, 0x00, 0xc0, 0x00,
    0x00, 0x40, 0x40, 0x03, 0x00, 0x23, 0x01, 0x56, 0x04};

aura::SampFootSync local_snapshot() {
    aura::SampFootSync sync;
    sync.left_right = 0xff80;
    sync.up_down = 0x007f;
    sync.keys = 0x1234;
    sync.position = {10, -20, 52};
    sync.rotation = {0, 0, -0.5f, 0.75f};
    sync.armour = 49;
    sync.weapon_and_key = 0x85;
    sync.special_action = 3;
    sync.velocity = {2, 0, 0};
    sync.surfing_id = 3;
    sync.surfing_offset = {1, -2, 3};
    sync.animation_id = 0x0123;
    sync.animation_flags = 0x0456;
    return sync;
}

void check_foot_sync() {
    auto local = local_snapshot();
    check(aura::encode_samp_foot_sync(local) == client_body);
    local.position[0] = std::numeric_limits<float>::quiet_NaN();
    check(aura::encode_samp_foot_sync(local).empty());

    const auto decoded = aura::decode_samp_foot_sync(broadcast.data(), broadcast.size() * 8);
    check(decoded && decoded->player_id == 7);
    const auto expected = local_snapshot();
    check(decoded->position == expected.position);
    check(decoded->keys == expected.keys && decoded->left_right == expected.left_right &&
           decoded->up_down == expected.up_down);
    check(decoded->health == 100 && decoded->armour == 49 &&
           decoded->weapon_and_key == expected.weapon_and_key &&
           decoded->special_action == expected.special_action);
    check(std::abs(decoded->rotation[2] + 0.7071f) < 0.0001f &&
           std::abs(decoded->rotation[3] - 0.7071f) < 0.0001f);
    check(decoded->velocity[0] == 2 && std::abs(decoded->velocity[1]) < 0.0001f);
    check(decoded->surfing_id == expected.surfing_id &&
           decoded->surfing_offset == expected.surfing_offset &&
           decoded->animation_id == expected.animation_id &&
           decoded->animation_flags == expected.animation_flags);
    for (std::size_t bits = 0; bits < broadcast.size() * 8; ++bits)
        check(!aura::decode_samp_foot_sync(broadcast.data(), bits));

    const auto idle = aura::decode_samp_foot_sync(idle_broadcast.data(), idle_broadcast.size() * 8);
    check(idle && idle->rotation[3] == 1 && idle->velocity[0] == 0 &&
           idle->left_right == 0 && idle->up_down == 0 &&
           idle->surfing_id == 0 && idle->animation_id == 0);
}

void u16(std::vector<unsigned char>& packet, unsigned value) {
    packet.push_back(static_cast<unsigned char>(value >> 8));
    packet.push_back(static_cast<unsigned char>(value));
}
void u32(std::vector<unsigned char>& packet, unsigned value) {
    for (unsigned i = 0; i != 4; ++i) packet.push_back(static_cast<unsigned char>(value >> (8 * i)));
}
}

void check_legacy_loss_and_vehicle_sync() {
    using aura::legacy::Message;
    using aura::legacy::Fragment;
    std::deque<Message> ready;
    aura::legacy::Receiver receiver;
    // The first datagram is lost. The later ordered message and repeated final
    // fragment must wait until the original first fragment arrives.
    check(receiver.accept(Message{12, 9, {0x55}, 8, 2, 1, {}}, ready));
    check(receiver.accept(Message{11, 9, {0xa0}, 3, 2, 0, Fragment{17, 1, 2}}, ready));
    check(receiver.accept(Message{11, 9, {0xa0}, 3, 2, 0, Fragment{17, 1, 2}}, ready));
    check(ready.empty());
    check(!receiver.accept(Message{99, 9, {0xff}, 8, 2, 0, Fragment{18, 2, 2}}, ready));
    check(receiver.accept(Message{10, 9, {0xfa}, 8, 2, 0, Fragment{17, 0, 2}}, ready));
    check(ready.size() == 2 && ready.front().bits == 11 &&
          ready.front().body == std::vector<std::uint8_t>({0xfa, 0xa0}) &&
          ready.back().body[0] == 0x55);
    ready.clear();
    check(receiver.accept(Message{13, 7, {0xfe}, 8, 1, 0, {}}, ready));
    check(receiver.accept(Message{14, 7, {0xfd}, 8, 1, 65535, {}}, ready));
    check(ready.size() == 1 && ready.front().body[0] == 0xfe);

    const std::vector<std::uint8_t> broadcast{
        0xc8,0x07,0x00,0x2a,0x00,0x08,0x00,0x10,0x00,0x04,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x02,0x04,0x10,0x00,0x0a,
        0x0c,0x10,0x00,0x07,0x04,0x10,0x00,0x00,0x00,0x0e,0xe0,0x2f,
        0x30,0x2a,0xf0,0xac,0x68,0x25,0x0c,0x00};
    const auto car = aura::decode_samp_vehicle_sync(broadcast.data(), 352);
    check(car && car->vehicle_id == 42 && car->driver.player_id == 7 &&
          car->driver.position == std::array<float, 3>{10, -20, 15} &&
          car->driver.health == 100 && car->driver.armour == 21 &&
          car->vehicle_health == 750 && car->siren && !car->landing_gear &&
          car->hydra_thrust == 0x12345678 && car->has_trailer && car->trailer_id == 12);
    check(!aura::decode_samp_vehicle_sync(broadcast.data(), 351));
    std::vector<std::uint8_t> vehicle_frame{0x84, 1, 0, 0, 0, 0x60, 0x01};
    vehicle_frame.insert(vehicle_frame.end(), broadcast.begin(), broadcast.end());
    aura::SampSessionCodec incoming_codec;
    const auto vehicle_event = incoming_codec.decode(vehicle_frame);
    check(vehicle_event.kind == aura::SampPacketKind::vehicle_sync &&
          vehicle_event.vehicle_movement && vehicle_event.vehicle_movement->vehicle_id == 42);
    const auto outgoing = aura::encode_samp_vehicle_sync(*car);
    check(outgoing.size() == 64 && outgoing[0] == 200 && outgoing[1] == 42 &&
          outgoing[9] == 0 && outgoing[12] == 0x3f &&
          outgoing[58] == 12 && outgoing[60] == 0x78 && outgoing.back() == 0x12);

    std::vector<std::uint8_t> passenger{211, 7, 0, 42, 0, 0x02, 0x01,
                                        100, 100, 0x34, 0x12, 0x78, 0x56,
                                        0xbc, 0x9a};
    const auto append_float = [&](float value) {
        std::uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        for (unsigned i = 0; i != 4; ++i)
            passenger.push_back(static_cast<std::uint8_t>(bits >> (8 * i)));
    };
    append_float(10.0f); append_float(-20.0f); append_float(15.0f);
    const auto rider = aura::decode_samp_passenger_sync(passenger.data(), passenger.size() * 8);
    check(rider && rider->player_id == 7 && rider->vehicle_id == 42 &&
          rider->drive_by_seat_weapon == 0x0102 && rider->health == 100 &&
          rider->armour == 100 && rider->left_right == 0x1234 &&
          rider->up_down == 0x5678 && rider->keys == 0x9abc &&
          rider->position == std::array<float, 3>{10, -20, 15});
    std::vector<std::uint8_t> passenger_frame{0x84, 2, 0, 0, 0, 0xd8, 0x00};
    passenger_frame.insert(passenger_frame.end(), passenger.begin(), passenger.end());
    const auto passenger_event = incoming_codec.decode(passenger_frame);
    check(passenger_event.kind == aura::SampPacketKind::passenger_sync &&
          passenger_event.passenger_movement && passenger_event.passenger_movement->player_id == 7);
    check(!aura::decode_samp_passenger_sync(passenger.data(), passenger.size() * 8 - 1));
    aura::SampPassengerSync rider_out;
    rider_out.player_id = 7; rider_out.vehicle_id = 42; rider_out.drive_by_seat_weapon = 0x0102;
    rider_out.health = 100; rider_out.armour = 100; rider_out.left_right = 0x1234;
    rider_out.up_down = 0x5678; rider_out.keys = 0x9abc; rider_out.position = {10, -20, 15};
    check(aura::encode_samp_passenger_sync(rider_out) == passenger);

    aura::SampRpcMessage shown{61, {0x2a, 0x00, 2, 5, 'T', 'i', 't', 'l', 'e',
                                   2, 'O', 'K', 6, 'C', 'a', 'n', 'c', 'e', 'l',
                                   0x90,0x0c,0x4d,0xa0,0x30,0x9d,0x24,0xab,0x62,0x80}, 19*8+74};
    aura::SampDialog dialog;
    check(aura::decode_samp_dialog(shown, dialog) && dialog.id == 42 &&
          dialog.style == 2 && dialog.title == "Title" &&
          dialog.first_button == "OK" && dialog.second_button == "Cancel" &&
          dialog.body == "Name:\t_");
    const auto response = aura::encode_samp_dialog_response({42, 1, 3, "Ada"});
    check(response == std::vector<std::uint8_t>({62, 42, 0, 1, 3, 0, 3, 'A', 'd', 'a'}));
    aura::SampObjectUpdate object;
    std::vector<std::uint8_t> create{1,0, 0x10,0x02,0,0};
    auto putf=[&](float v){std::uint32_t b;std::memcpy(&b,&v,4);for(unsigned i=0;i<4;++i)create.push_back(static_cast<std::uint8_t>(b>>(8*i)));};
    for(float v:{1.f,2.f,3.f,0.f,0.f,90.f}) putf(v); putf(50.f); create.push_back(0);
    check(aura::decode_samp_object({44,create},object) && object.id==1 && object.model==528 && object.position[0]==1);
    check(aura::decode_samp_object_id({47,{1,0}}, object.id));
    check(aura::decode_samp_object_transform({45,{1,0,0,0,0,0,0,0,0,0,0,0,0,0}}, object.id, object.position));
}

int main() {
    {
        aura::legacy::Receiver fragments;
        std::deque<aura::legacy::Message> ready;
        aura::legacy::Message first, last;
        first.sequence = 10;
        first.fragment = aura::legacy::Fragment{42, 0, 2};
        first.body = {20, 93}; first.bits = 16;
        last.sequence = 11;
        last.fragment = aura::legacy::Fragment{42, 1, 2};
        last.body = {0xa0}; last.bits = 3;
        check(fragments.accept(last, ready) && ready.empty());
        check(fragments.accept(last, ready) && ready.empty());
        check(fragments.accept(first, ready));
        check(ready.size() == 1 && !ready.front().fragment && ready.front().bits == 19 &&
              ready.front().body == std::vector<std::uint8_t>({20, 93, 0xa0}));
        ready.clear();
        first.sequence = 12;
        first.fragment->count = 257;
        check(!fragments.accept(first, ready));
        first.fragment->count = 2;
        first.bits = 15;
        check(!fragments.accept(first, ready));
        first.bits = 16;
        check(fragments.accept(first, ready) && ready.empty());
        fragments = {};
        check(fragments.accept(last, ready) && ready.empty());
    }

    check_foot_sync();
    check_legacy_loss_and_vehicle_sync();
    using Bytes = std::vector<std::uint8_t>;
    check(aura::legacy::wrap({24, 0, 0}, 27777) == Bytes({0x08, 0x1e, 0x6a, 0x27}));
    check(aura::legacy::encode(0, 8, {11}) == Bytes({0, 0, 0x43, 0x80, 11}));
    const Bytes challenge{0xe3, 0, 0, 0, 0, 0x85, 0x30, 0x0c, 0x11,
                          '3','4','5','1','7','C','B','C','6','A','E','E','5','F','1','F',0};
    const auto received = aura::legacy::decode(challenge);
    check(received && received->messages.size() == 1 &&
          received->acknowledgements.size() == 1);
    const auto auth = aura::legacy::respond_to_auth(received->messages[0].body);
    check(auth.size() == 42 && auth[0] == 12 && auth[1] == 40 &&
          std::string(auth.begin() + 2, auth.end()) == "246E6FF71D6CA74ADD99363E464A8F30BEEC04AC");
    auto truncated = challenge;
    truncated.pop_back();
    check(!aura::legacy::decode(truncated));

    const auto login = aura::encode_samp_login("Aura_Test", 0x12345678);
    check(login.size() == 4 + 1 + 1 + 9 + 4 + 1 + 1 + 5);
    aura::SampSessionCodec codec;
    aura::SampRpcMessage outgoing{32, {1, 0}};
    const auto wire = codec.encode_reliable(7, outgoing);
    auto event = codec.decode(wire);
    check(event.kind == aura::SampPacketKind::rpc && event.sequence == 7);
    check(event.rpc.id == 32 && event.rpc.payload == outgoing.payload);
    check(codec.decode(wire).kind == aura::SampPacketKind::ignored);
    aura::SampVehicleSync modern_vehicle;
    modern_vehicle.vehicle_id = 42;
    modern_vehicle.driver.position = {10, -20, 15};
    modern_vehicle.driver.health = 100;
    modern_vehicle.driver.armour = 25;
    const auto modern_vehicle_wire = codec.encode_vehicle_sync(8, modern_vehicle);
    const auto modern_vehicle_body = aura::encode_samp_vehicle_sync(modern_vehicle);
    check(modern_vehicle_wire.size() == modern_vehicle_body.size() + 7 &&
          std::equal(modern_vehicle_body.begin(), modern_vehicle_body.end(), modern_vehicle_wire.begin() + 7));
    aura::SampPassengerSync modern_passenger;
    modern_passenger.player_id = 7;
    modern_passenger.vehicle_id = 42;
    modern_passenger.position = {10, -20, 15};
    const auto modern_passenger_wire = codec.encode_passenger_sync(9, modern_passenger);
    const auto modern_passenger_body = aura::encode_samp_passenger_sync(modern_passenger);
    check(modern_passenger_wire.size() == modern_passenger_body.size() + 7 &&
          std::equal(modern_passenger_body.begin(), modern_passenger_body.end(), modern_passenger_wire.begin() + 7));
    const auto ack = codec.decode(aura::SampSessionCodec::encode_ack(7));
    check(ack.kind == aura::SampPacketKind::ack && ack.sequence == 7);
    aura::SampChatMessage chat;
    check(aura::decode_samp_chat({93, {0xff, 0, 0, 0, 2, 0, 0, 0, 'h', 'i'}}, chat));
    check(chat.text == "hi" && chat.colour == 0xff);
    std::uint16_t quit_id = 0;
    std::uint8_t quit_reason = 0;
    check(aura::decode_samp_quit({138, {7, 0, 2}}, quit_id, quit_reason));
    check(quit_id == 7 && quit_reason == 2);

    const int server = socket(AF_INET, SOCK_DGRAM, 0);
    check(server >= 0);
    const timeval receive_timeout{2, 0};
    check(setsockopt(server, SOL_SOCKET, SO_RCVTIMEO, &receive_timeout,
                     sizeof(receive_timeout)) == 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;
    check(bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
    socklen_t length = sizeof(address);
    check(getsockname(server, reinterpret_cast<sockaddr*>(&address), &length) == 0);
    const auto port = ntohs(address.sin_port);

    const auto serve = [&] {
        std::array<unsigned char, 2048> input{};
        sockaddr_in client{};
        socklen_t client_length = sizeof(client);
        const auto first = recvfrom(server, input.data(), input.size(), 0,
                                     reinterpret_cast<sockaddr*>(&client), &client_length);
        check(first >= 18 && input[0] == 0x05);
        std::vector<unsigned char> reply1{0x06};
        reply1.insert(reply1.end(), magic.begin(), magic.end());
        for (int i = 0; i < 8; ++i) reply1.push_back(static_cast<unsigned char>(i));
        reply1.push_back(0);
        u16(reply1, 1492);
        sendto(server, reply1.data(), reply1.size(), 0,
               reinterpret_cast<sockaddr*>(&client), client_length);
        const auto second = recvfrom(server, input.data(), input.size(), 0,
                                      reinterpret_cast<sockaddr*>(&client), &client_length);
        check(second >= 43 && input[0] == 0x07);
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
        check(login >= 10 && input[0] == 0x84 && input[1] == 0 && input[8] == 25);
        const auto send_packet = [&](const std::vector<std::uint8_t>& packet) {
            check(sendto(server, packet.data(), packet.size(), 0,
                         reinterpret_cast<sockaddr*>(&client), client_length) ==
                  static_cast<ssize_t>(packet.size()));
        };
        const auto receive = [&] {
            return recvfrom(server, input.data(), input.size(), 0,
                            reinterpret_cast<sockaddr*>(&client), &client_length);
        };
        const aura::SampSessionCodec server_codec;
        const auto expect_rpc = [&](std::uint8_t server_sequence, std::uint8_t client_sequence,
                                    std::uint8_t id) {
            check(receive() == 7 && input[0] == 0xc0 && input[4] == server_sequence);
            check(receive() >= 9 && input[1] == client_sequence && input[8] == id);
            send_packet(aura::SampSessionCodec::encode_ack(client_sequence));
        };
        send_packet(aura::SampSessionCodec::encode_ack(0));
        std::vector<std::uint8_t> init(266);
        init[13]=42; // RPC 139: local assigned player ID at byte 13.
        send_packet(server_codec.encode_reliable(1, {139, init}));
        expect_rpc(1, 1, 128);

        std::vector<std::uint8_t> spawn_info{1, 0}; // selectable, team
        u32(spawn_info, 7);
        spawn_info.push_back(0);
        u32(spawn_info, 0x41200000); // x = 10
        u32(spawn_info, 0x00000000); // y = 0
        u32(spawn_info, 0x42500000); // z = 52
        u32(spawn_info, 0x42b40000); // angle = 90
        spawn_info.resize(47);
        send_packet(server_codec.encode_reliable(2, {128, spawn_info}));
        expect_rpc(2, 2, 129);

        send_packet(server_codec.encode_reliable(3, {129, {1, 0, 0, 0}}));
        expect_rpc(3, 3, 52);

        std::vector<unsigned char> spawn{0x84, 4, 0, 0, 0, 0xa0, 0x01, 1, 32,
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
        check(spawn_ack >= 7 && input[0] == 0xc0);
        const auto chat = recvfrom(server, input.data(), input.size(), 0,
                                   reinterpret_cast<sockaddr*>(&client), &client_length);
        check(chat >= 11 && input[0] == 0x84 && input[1] == 4 && input[8] == 101);
        send_packet(aura::SampSessionCodec::encode_ack(4));
        send_packet(server_codec.encode_reliable(5, {101, {7, 0, 2, 'h', 'i'}}));
        check(receive() == 7 && input[0] == 0xc0 && input[4] == 5);
        const auto foot = recvfrom(server, input.data(), input.size(), 0,
                                   reinterpret_cast<sockaddr*>(&client), &client_length);
        const auto expected_foot = aura::SampSessionCodec().encode_foot_sync(5, local_snapshot());
        check(foot == static_cast<ssize_t>(7 + client_body.size()));
        check(std::equal(expected_foot.begin(), expected_foot.end(), input.begin()));
        check(std::equal(client_body.begin(), client_body.end(), input.begin() + 7));

        std::vector<unsigned char> movement{0x84, 6, 0, 0, 0, 0xd8, 0x01};
        movement.insert(movement.end(), broadcast.begin(), broadcast.end());
        for (int duplicate = 0; duplicate < 2; ++duplicate)
            sendto(server, movement.data(), movement.size(), 0,
                   reinterpret_cast<sockaddr*>(&client), client_length);
    };

    aura::SampClientSession connection;
    const auto play = [&] {
        check(connection.connect({"127.0.0.1", port, aura::SampTransport::loopback_fixture}, "Aura_Test", 0x12345678, 1000));
        check(connection.state() == aura::SampConnectionState::connected);
        using State = aura::SampPlayState;
        using Kind = aura::SampPacketKind;
        check(connection.play_state() == State::authenticating);
        check(connection.poll(1000).kind == Kind::ack);
        check(connection.poll(1000).kind == Kind::rpc && connection.play_state() == State::selecting_class);
        check(connection.poll(1000).kind == Kind::ack);
        check(connection.poll(1000).kind == Kind::rpc && connection.play_state() == State::requesting_spawn);
        check(connection.poll(1000).kind == Kind::ack);
        check(connection.poll(1000).kind == Kind::rpc && connection.play_state() == State::playing);
        const auto approved = connection.take_spawn();
        check(approved && approved->player_id == 42 && approved->position[0] == 10 && approved->position[2] == 52 && approved->yaw == 90);
        check(!connection.take_spawn());
        check(connection.poll(1000).kind == Kind::ack);
        check(connection.poll(1000).kind == Kind::rpc);
        check(connection.local_spawn() != nullptr);
        check(connection.local_spawn()->player_id == 7);
        check(std::abs(connection.local_spawn()->position[0] - 10.0) < 0.001);
        check(connection.send_chat("hello"));
        check(connection.poll(1000).kind == aura::SampPacketKind::ack);
        check(connection.retransmit_due() == 0);
        const auto message = connection.poll(1000);
        check(message.kind == Kind::rpc);
        aura::SampChatMessage received_chat;
        check(aura::decode_samp_chat(message.rpc, received_chat) && received_chat.text == "7: hi");
        check(connection.send_foot_sync(local_snapshot()));
        const auto movement = connection.poll(1000);
        check(movement.kind == aura::SampPacketKind::foot_sync && movement.movement);
        check(movement.movement->player_id == 7 && movement.movement->position[1] == -20);
        check(connection.poll(1000).kind == aura::SampPacketKind::ignored);
        connection.disconnect();
        check(connection.play_state() == State::disconnected && !connection.take_spawn() &&
              connection.local_spawn() == nullptr);
    };
    for (int attempt = 0; attempt < 2; ++attempt) {
        std::thread peer(serve);
        play();
        peer.join();
    }
    {
        aura::SampCheckpointUpdate cp;
        std::vector<std::uint8_t> payload(16); float xyz[4]={1,2,3,4}; std::memcpy(payload.data(), xyz, sizeof(xyz));
        check(aura::decode_samp_checkpoint({107,payload}, cp) && !cp.race && cp.size == 4);
        payload.push_back(0); check(!aura::decode_samp_checkpoint({107,payload}, cp));
        std::vector<std::uint8_t> race(29);
        std::memcpy(race.data()+1,xyz,12);
        std::memcpy(race.data()+13,xyz,16);
        check(aura::decode_samp_checkpoint({38,race},cp) && cp.race && cp.next_position[2]==3);
        std::memset(race.data()+13,255,4);
        check(!aura::decode_samp_checkpoint({38,race},cp));
        aura::SampPickupUpdate pickup; std::vector<std::uint8_t> pp(24); std::uint32_t id=9, model=1240, type=1; std::memcpy(pp.data(),&id,4); std::memcpy(pp.data()+4,&model,4); std::memcpy(pp.data()+8,&type,4); std::memcpy(pp.data()+12,xyz,12);
        check(aura::decode_samp_pickup({95,pp}, pickup) && pickup.id == 9);
        check(!aura::decode_samp_pickup({95,std::vector<std::uint8_t>(3)}, pickup));
        std::vector<std::uint8_t> icon(18); icon[0]=4; std::memcpy(icon.data()+1,xyz,12); icon[13]=22; std::uint32_t colour=0xff00ffffu; std::memcpy(icon.data()+14,&colour,4); aura::SampMapIconUpdate map{};
        check(aura::decode_samp_map_icon({56,icon}, map) && map.id==4 && map.type==22);
        check(!aura::decode_samp_map_icon({56,std::vector<std::uint8_t>(17)}, map));
        aura::SampCameraUpdate camera{}; std::vector<std::uint8_t> cam(12); std::memcpy(cam.data(),xyz,12);
        check(aura::decode_samp_camera({157,cam}, camera) && camera.position[0] == 1);
        cam.push_back(2); check(aura::decode_samp_camera({158,cam}, camera) && camera.cut == 2);
        check(!aura::decode_samp_camera({158,std::vector<std::uint8_t>(12)}, camera));
        std::uint8_t interior=0; check(aura::decode_samp_interior({156,{7}}, interior) && interior==7); check(!aura::decode_samp_interior({156,{}}, interior));
        std::int32_t world=0; std::vector<std::uint8_t> w(4); std::uint32_t wid=42; std::memcpy(w.data(),&wid,4); check(aura::decode_samp_virtual_world({48,w}, world) && world==42);
        std::uint16_t vid=0; std::uint8_t mode=0; check(aura::decode_samp_spectate_vehicle({127,{3,0,2}}, vid, mode) && vid==3 && mode==2); check(!aura::decode_samp_spectate_vehicle({127,{3,0,9}}, vid, mode));
        aura::SampPlayerStateUpdate player{}; std::vector<std::uint8_t> pos(12); std::memcpy(pos.data(),xyz,12);
        check(aura::decode_samp_player_position({12,pos},player) && player.position[1]==2);
        check(aura::decode_samp_player_position({13,pos},player));
        aura::SampPlayerControlUpdate ctl{}; check(aura::decode_samp_player_controllable({15,{0}},ctl) && !ctl.controllable);
        aura::SampPlayerSpecialActionUpdate action{}; check(aura::decode_samp_player_special_action({88,{3}},action) && action.action==3);
        float value=75; std::vector<std::uint8_t> health(4); std::memcpy(health.data(),&value,4);
        check(aura::decode_samp_player_health({14,health},value) && value==75);
        check(aura::decode_samp_player_armour({66,health},value));
        check(!aura::decode_samp_player_controllable({15,{0,1}},ctl));
        aura::SampVehicleStateUpdate vs{}; std::vector<std::uint8_t> vp(14); vp[0]=4; float vxyz[3]={3,4,5}; std::memcpy(vp.data()+2,vxyz,12); check(aura::decode_samp_vehicle_position({159,vp},vs) && vs.vehicle_id==4);
        std::vector<std::uint8_t> va(6); va[0]=4; float angle=0.5f; std::memcpy(va.data()+2,&angle,4); check(aura::decode_samp_vehicle_angle({160,va},vs));
        std::vector<std::uint8_t> vv(13); vv[0]=0; std::memcpy(vv.data()+1,vxyz,12); check(aura::decode_samp_vehicle_velocity({91,vv},vs));
        std::vector<std::uint8_t> vd(12); vd[0]=4; std::uint32_t damage=3; std::memcpy(vd.data()+2,&damage,4); std::memcpy(vd.data()+6,&damage,4); check(aura::decode_samp_vehicle_damage({106,vd},vs));
        float facing=1.5f; std::vector<std::uint8_t> facing_bytes(4); std::memcpy(facing_bytes.data(),&facing,4); check(aura::decode_samp_player_facing({19,facing_bytes},facing) && facing==1.5f);
        aura::SampPlayerVelocityUpdate velocity{}; check(aura::decode_samp_player_velocity({90,pos},velocity) && velocity.velocity[2]==3);
        std::vector<std::uint8_t> skin(10); skin[0]=7; std::uint32_t sid=305, custom=30001;
        std::memcpy(skin.data()+2,&sid,4); std::memcpy(skin.data()+6,&custom,4);
        check(aura::decode_samp_player_skin({153,skin},player) && player.player_id==7 && player.custom_skin==30001);
        check(!aura::decode_samp_player_skin({153,std::vector<std::uint8_t>(9)},player));
        std::vector<std::uint8_t> attachment(59); attachment[0]=7; attachment[2]=2; attachment[6]=1; std::uint32_t model_id=1234, bone=5; std::memcpy(attachment.data()+7,&model_id,4); std::memcpy(attachment.data()+11,&bone,4); float one=1; for (unsigned i=0;i<3;++i) std::memcpy(attachment.data()+39+i*4,&one,4);
        aura::SampPlayerAttachmentUpdate attached{}; check(aura::decode_samp_player_attachment({113,attachment},attached) && attached.player_id==7 && attached.model==1234 && attached.bone==5);
        check(aura::decode_samp_player_attachment({113,std::vector<std::uint8_t>{7,0,2,0,0,0,0}},attached) && !attached.create);
        check(!aura::decode_samp_player_attachment({113,std::vector<std::uint8_t>(58)},attached));
    }
    close(server);
    check(!connection.connect({"127.0.0.1", port, aura::SampTransport::loopback_fixture}, "Aura_Test", 0, 50));
    check(connection.play_state() == aura::SampPlayState::disconnected);
}
