#include "aura/samp_session.hpp"

#include <charconv>
#include <chrono>
#include <iostream>
#include <string_view>
#include <thread>

int main(int argc, char** argv) {
    unsigned port = 0;
    const bool vehicle_fixture = argc == 3 && std::string_view(argv[2]) == "--vehicle-fixture";
    if (argc != 2 && !vehicle_fixture) {
        std::cerr << "Usage: samp_live_test <authorized localhost open.mp port> [--vehicle-fixture]\n";
        return 2;
    }
    const std::string_view argument(argv[1]);
    const auto parsed = std::from_chars(argument.data(), argument.data() + argument.size(), port);
    if (parsed.ec != std::errc{} || parsed.ptr != argument.data() + argument.size() ||
        port == 0 || port > 65535) return 2;

    const aura::SampEndpoint endpoint{"127.0.0.1", static_cast<std::uint16_t>(port)};
    aura::SampClientSession sender, receiver;
    if (!sender.connect(endpoint, "Aura_Live_One", 0, 3000) ||
        !receiver.connect(endpoint, "Aura_Live_Two", 0, 3000)) {
        std::cerr << "Legacy transport connection failed\n";
        return 1;
    }

    using namespace std::chrono;
    const auto deadline = steady_clock::now() + seconds(12);
    std::optional<aura::SampPlayerSpawn> sender_spawn, receiver_spawn;
    bool chat_sent = false, chat_relayed = false, movement_relayed = false;
    constexpr std::string_view text = "Aura loopback live check";
    std::array<float, 3> target{};
    aura::SampVehicleStream vehicle;
    bool entered_vehicle = false, vehicle_relayed = false, dialog_reassembled = false;
    bool dialog_response_sent=false, dialog_response_verified=false;
    bool global_label=false, player_label=false;
    while (steady_clock::now() < deadline) {
        const auto source = sender.poll(10);
        aura::SampVehicleStream streamed;
        if (source.kind == aura::SampPacketKind::rpc &&
            aura::decode_samp_vehicle_stream(source.rpc, streamed)) vehicle = streamed;
        const auto event = receiver.poll(10);
        sender.retransmit_due();
        receiver.retransmit_due();
        if (auto spawn = sender.take_spawn()) sender_spawn = spawn;
        if (auto spawn = receiver.take_spawn()) receiver_spawn = spawn;

        if (sender_spawn && receiver_spawn) {
            for (unsigned axis = 0; axis < 3; ++axis)
                target[axis] = static_cast<float>(receiver_spawn->position[axis]);
            aura::SampFootSync foot;
            foot.position = target;
            receiver.send_foot_sync(foot);
            foot.position[0] += 1;
            if (!entered_vehicle) sender.send_foot_sync(foot);
            if (vehicle_fixture && movement_relayed && vehicle.id) {
                if (!entered_vehicle) entered_vehicle = sender.notify_vehicle(vehicle.id, true);
                aura::SampVehicleSync snapshot;
                snapshot.vehicle_id = vehicle.id;
                snapshot.vehicle_health = vehicle.health;
                snapshot.driver.position = {static_cast<float>(vehicle.position[0]) + 1,
                                            static_cast<float>(vehicle.position[1]),
                                            static_cast<float>(vehicle.position[2])};
                if (entered_vehicle) sender.send_vehicle_sync(snapshot);
            }
            if (!chat_sent) chat_sent = sender.send_chat(text.data());
        }

        aura::SampChatMessage chat;
        if (event.kind == aura::SampPacketKind::rpc &&
            aura::decode_samp_chat(event.rpc, chat) && chat.text.find(text) != std::string::npos)
            chat_relayed = true;
        if (sender_spawn && receiver_spawn && event.movement &&
            event.movement->position[0] == target[0] + 1 &&
            event.movement->position[1] == target[1])
            movement_relayed = true;
        if (event.vehicle_movement && event.vehicle_movement->vehicle_id == vehicle.id &&
            event.vehicle_movement->driver.position[0] == static_cast<float>(vehicle.position[0]) + 1)
            vehicle_relayed = true;
        if (vehicle_fixture && event.kind == aura::SampPacketKind::rpc) {
            aura::SampDialog dialog;
            if (aura::decode_samp_dialog(event.rpc, dialog) && dialog.id == 1 &&
                dialog.title == "Fragmentation test" && dialog.body == std::string(2399, 'A') &&
                event.rpc.payload.size() > 1800) {
                dialog_reassembled = true;
                if (!dialog_response_sent) dialog_response_sent = receiver.send_dialog_response({1,1,-1,""});
            }
            aura::SampTextLabel label;
            if (aura::decode_samp_text_label(event.rpc, label) && label.visible) {
                if (!label.player_label() && label.text == "Aura global label\nTest") global_label=true;
                if (label.player_label() && label.text == "Aura player label") player_label=true;
            }
            if (aura::decode_samp_chat(event.rpc, chat) &&
                chat.text.find("Aura dialog response verified") != std::string::npos)
                dialog_response_verified=true;
        }
        if (dialog_reassembled && !dialog_response_sent) dialog_response_sent=receiver.send_dialog_response({1,1,-1,""});
        if (chat_relayed && movement_relayed &&
            (!vehicle_fixture || (vehicle_relayed && dialog_reassembled && dialog_response_verified && global_label && player_label))) {
            std::cout << "Two clients authenticated, spawned and relayed chat and packet 207";
            if (vehicle_fixture) std::cout << ", vehicle packet 200, and a decoded fragmented dialog with response, plus global/player text labels";
            std::cout << '\n';
            return 0;
        }
        std::this_thread::sleep_for(milliseconds(25));
    }
    std::cerr << "Live exchange incomplete. Spawned: " << bool(sender_spawn) << ", "
              << bool(receiver_spawn) << ". Relayed chat: " << chat_relayed
              << ". Relayed movement: " << movement_relayed << ". Vehicle stream ID: " << vehicle.id
              << ". Vehicle relay: " << vehicle_relayed << ". Decoded dialog: " << dialog_reassembled
              << ". Dialog response sent/verified: " << dialog_response_sent << "/" << dialog_response_verified << ". Global/player label: " << global_label << "/" << player_label << ".\n";
    return 1;
}
