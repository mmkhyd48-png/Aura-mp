#include "aura/samp_session.hpp"

#include <charconv>
#include <chrono>
#include <iostream>
#include <string_view>
#include <thread>

int main(int argc, char** argv) {
    unsigned port = 0;
    if (argc != 2) {
        std::cerr << "Usage: samp_live_test <authorized localhost open.mp port>\n";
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
    while (steady_clock::now() < deadline) {
        sender.poll(10);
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
            sender.send_foot_sync(foot);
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
        if (chat_relayed && movement_relayed) {
            std::cout << "Two clients authenticated, spawned and relayed chat and packet 207\n";
            return 0;
        }
        std::this_thread::sleep_for(milliseconds(25));
    }
    std::cerr << "Live exchange incomplete. Spawned: " << bool(sender_spawn) << ", "
              << bool(receiver_spawn) << ". Relayed chat: " << chat_relayed
              << ". Relayed movement: " << movement_relayed << ".\n";
    return 1;
}
