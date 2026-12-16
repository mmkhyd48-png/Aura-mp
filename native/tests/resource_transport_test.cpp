#include "aura/resource_transport.hpp"
#include "aura/gameplay_session.hpp"
#include <cstring>
#include <stdexcept>
using namespace aura;
int main() {
    const char payload[] = "Aura 0.3DL fixture";
    if (resource_crc32(payload, sizeof(payload)-1) == 0) throw std::runtime_error("CRC fixture failed");
    if (resource_crc32(payload, sizeof(payload)-1) != resource_crc32(payload, sizeof(payload)-1))
        throw std::runtime_error("CRC is not deterministic");
    ResourceRequest request{"https://authorized.invalid/model.dff", 1, 64, 0};
    if (request.url.empty() || request.expected_size != 64) throw std::runtime_error("request fixture failed");
    request.model_id = 30001;
    request.model_type = 1;
    if (request.model_id != 30001 || request.model_type != 1)
        throw std::runtime_error("model association fixture failed");
    ResourceResult result;
    result.ok = true;
    result.model_id = request.model_id;
    result.model_type = request.model_type;
    result.file_type = request.file_type;
    if (result.model_id != 30001 || result.file_type != 0)
        throw std::runtime_error("model result association failed");
    const auto a = GameplaySession::cached_character_path(30001, "/tmp/aura-models", ".dff");
    const auto b = GameplaySession::cached_character_path(30002, "/tmp/aura-models", ".dff");
    if (a == b || a.filename() == "character.dff" || b.filename() == "character.dff")
        throw std::runtime_error("custom character cache IDs collide");
}
