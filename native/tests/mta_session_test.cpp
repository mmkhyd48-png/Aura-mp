#include "aura/mta_session.hpp"
#include <stdexcept>
using namespace aura;
struct FixtureTransport final : MtaTransport {
    Receive receive; bool connected=false, sent=false;
    bool connect(const std::string&, std::uint16_t, Receive r, Closed) override { receive=std::move(r); connected=true; return true; }
    bool send(Bytes packet) override { sent=!packet.empty(); return sent; }
    void close() noexcept override { connected=false; }
};
int main() {
    FixtureTransport transport; MtaClientSession session(&transport);
    if (!session.start("local.test", 22003, "Aura", [](const auto& challenge){ return MtaTransport::Bytes{challenge.front(), 0x42}; })) throw std::runtime_error("MTA start");
    transport.receive({7,8}); if (session.state() != MtaState::authenticating || !transport.sent) throw std::runtime_error("MTA challenge");
    transport.receive(std::vector<std::uint8_t>(4097)); if (session.state() != MtaState::failed) throw std::runtime_error("MTA packet bound");
    if (!session.start("local.test", 22003, "Aura", [](const auto& challenge){ return MtaTransport::Bytes{challenge.front(), 0x42}; })) throw std::runtime_error("failed session restart");
    session.disconnect();
    if (!session.start("local.test", 22003, "Aura", [](const auto& challenge){ return MtaTransport::Bytes{challenge.front(), 0x42}; })) throw std::runtime_error("MTA restart");
    session.tick(10000); if (session.state() != MtaState::failed) throw std::runtime_error("MTA timeout");
    session.disconnect();
    if (!session.start("local.test", 22003, "Aura", [](const auto& challenge){ return MtaTransport::Bytes{challenge.front(), 0x42}; })) throw std::runtime_error("MTA lifecycle restart");
    transport.receive({7,8});
    session.authenticated(); session.resource_manifest({{"base", "abc", 12}}); session.spawned();
    if (session.state() != MtaState::spawned || session.resources().size()!=1) throw std::runtime_error("MTA lifecycle");
    session.disconnect(); if (session.state()!=MtaState::disconnected) throw std::runtime_error("MTA disconnect");
}
