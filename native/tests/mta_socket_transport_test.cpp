#include "aura/mta_socket_transport.hpp"

#include <arpa/inet.h>
#include <chrono>
#include <cstring>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

using namespace aura;

static void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

class FixtureCodec final : public MtaWireCodec {
public:
    bool begin(const std::string&, std::uint16_t, const std::string& nickname,
               MtaTransport::Bytes& datagram, std::string&) override {
        datagram = {0xA1, static_cast<std::uint8_t>(nickname.size())};
        datagram.insert(datagram.end(), nickname.begin(), nickname.end());
        return true;
    }
    bool encode_client(const MtaTransport::Bytes& packet,
                       MtaTransport::Bytes& datagram, std::string&) override {
        datagram = {0xA2};
        datagram.insert(datagram.end(), packet.begin(), packet.end());
        return true;
    }
    bool encode_movement(const MtaMovement& movement,
                         MtaTransport::Bytes& datagram, std::string&) override {
        datagram = {0xA3, static_cast<std::uint8_t>(movement.mode)};
        return true;
    }
    bool decode(const MtaTransport::Bytes& datagram,
                std::vector<MtaWireEvent>& events, std::string& error) override {
        if (datagram.empty()) { error = "empty fixture datagram"; return false; }
        switch (datagram[0]) {
        case 0xB1:
            events.push_back({MtaWireEvent::Kind::challenge, MtaSecurityEvent::login_denied,
                              MtaTransport::Bytes(datagram.begin() + 1, datagram.end())});
            return true;
        case 0xB2:
            if (datagram.size() != 2 || (datagram[1] != 1 && datagram[1] != 2)) {
                error = "invalid fixture security event"; return false;
            }
            events.push_back({MtaWireEvent::Kind::security,
                              datagram[1] == 1 ? MtaSecurityEvent::login_accepted
                                               : MtaSecurityEvent::integrity_accepted, {}});
            return true;
        case 0xB3:
            events.push_back({MtaWireEvent::Kind::payload, MtaSecurityEvent::login_denied,
                              MtaTransport::Bytes(datagram.begin() + 1, datagram.end())});
            return true;
        default: error = "unknown fixture datagram"; return false;
        }
    }
};

struct UdpFixture {
    int fd = -1;
    std::uint16_t port = 0;
    std::thread worker;
    bool saw_auth = false;

    UdpFixture() {
        fd = ::socket(AF_INET, SOCK_DGRAM, 0);
        check(fd >= 0, "fixture socket");
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = 0;
        check(::bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0, "fixture bind");
        socklen_t length = sizeof(address);
        check(::getsockname(fd, reinterpret_cast<sockaddr*>(&address), &length) == 0, "fixture port");
        port = ntohs(address.sin_port);
        worker = std::thread([this] { run(); });
    }
    ~UdpFixture() {
        if (fd >= 0) ::close(fd);
        if (worker.joinable()) worker.join();
    }
    void run() {
        std::uint8_t buffer[512]{};
        sockaddr_in peer{};
        socklen_t length = sizeof(peer);
        const auto first = ::recvfrom(fd, buffer, sizeof(buffer), 0,
                                      reinterpret_cast<sockaddr*>(&peer), &length);
        if (first < 3 || buffer[0] != 0xA1) return;
        const std::uint8_t challenge[] = {0xB1, 0x11, 0x22};
        ::sendto(fd, challenge, sizeof(challenge), 0,
                 reinterpret_cast<sockaddr*>(&peer), length);
        const auto auth = ::recvfrom(fd, buffer, sizeof(buffer), 0,
                                     reinterpret_cast<sockaddr*>(&peer), &length);
        if (auth < 2 || buffer[0] != 0xA2 || buffer[1] != 0xCA) return;
        saw_auth = true;
        const std::uint8_t login[] = {0xB2, 1};
        const std::uint8_t integrity[] = {0xB2, 2};
        ::sendto(fd, login, sizeof(login), 0, reinterpret_cast<sockaddr*>(&peer), length);
        ::sendto(fd, integrity, sizeof(integrity), 0, reinterpret_cast<sockaddr*>(&peer), length);
    }
};

int main() {
    UdpFixture fixture;
    auto codec = std::make_shared<FixtureCodec>();
    auto transport = std::make_shared<MtaSocketTransport>(codec);
    MtaClientSession session(transport.get());
    check(session.start("127.0.0.1", fixture.port, "Aura",
                       [](const MtaTransport::Bytes&) { return MtaTransport::Bytes{0xCA}; }, 0),
          "socket transport start");

    for (std::uint64_t now = 1; now < 200 && session.state() == MtaState::authenticating; ++now) {
        session.tick(now);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(fixture.saw_auth, "fixture observed authentication response");
    check(session.state() == MtaState::loading_resources, "security events reached session");
    session.resource_manifest({});
    check(session.spawned(), "socket session spawned after empty manifest");
    MtaMovement movement;
    movement.position = {1, 2, 3};
    check(session.send_movement(movement), "movement encoded by codec");
    session.disconnect();
    check(!transport->connected(), "disconnect closes socket");
    check(session.last_error() == "MTA disconnected by host", "disconnect diagnostic");
    return 0;
}
