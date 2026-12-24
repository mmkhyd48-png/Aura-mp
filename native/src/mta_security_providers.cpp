#include "aura/mta_security_providers.hpp"
#include "aura/mta_wire_codec.hpp"

#include "../third_party/hmac_sha256/hmac_sha256.h"

#include <set>

namespace aura {
namespace {
constexpr std::size_t kMaxChallengeBytes = 256;
constexpr std::size_t kMaxManifestEntries = 512;

void append_u32_le(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFF));
}

// Custom Aura proof only; never use it to represent official MTA integrity.
// Domain and length separation prevent ambiguous nicknames/challenges.
constexpr std::size_t kMinSecretBytes = 32;
constexpr std::size_t kMaxSecretBytes = 1024;
constexpr std::size_t kTagBytes = 32;
bool valid_inputs(const std::string& secret, const std::string& nickname,
                  const MtaTransport::Bytes& challenge) {
    return secret.size() >= kMinSecretBytes && secret.size() <= kMaxSecretBytes &&
           !nickname.empty() && nickname.size() <= 24 &&
           !challenge.empty() && challenge.size() <= kMaxChallengeBytes;
}

MtaTransport::Bytes compute_tag(const std::string& secret,
                                const std::string& nickname,
                                const MtaTransport::Bytes& challenge) {
    constexpr char domain[] = "Aura-MTA-auth-v2";
    MtaTransport::Bytes message(domain, domain + sizeof(domain) - 1);
    append_u32_le(message, static_cast<std::uint32_t>(nickname.size()));
    message.insert(message.end(), nickname.begin(), nickname.end());
    append_u32_le(message, static_cast<std::uint32_t>(challenge.size()));
    message.insert(message.end(), challenge.begin(), challenge.end());
    MtaTransport::Bytes tag(kTagBytes);
    if (hmac_sha256(secret.data(), secret.size(), message.data(), message.size(),
                    tag.data(), tag.size()) != tag.size()) return {};
    return tag;
}
} // namespace

TokenChallengeAuthProvider::TokenChallengeAuthProvider(std::string shared_secret)
    : shared_secret_(std::move(shared_secret)) {}

MtaAuthResult TokenChallengeAuthProvider::respond(const std::string& nickname,
                                                  const MtaTransport::Bytes& challenge) {
    MtaAuthResult result;
    if (shared_secret_.size() < kMinSecretBytes || shared_secret_.size() > kMaxSecretBytes) {
        result.error = "Auth provider requires a 32-1024 byte secret";
        return result;
    }
    if (nickname.empty() || nickname.size() > 24) {
        result.error = "Invalid nickname for MTA authentication";
        return result;
    }
    if (challenge.empty() || challenge.size() > kMaxChallengeBytes) {
        result.error = "Invalid MTA challenge length";
        return result;
    }
    result.response = compute_tag(shared_secret_, nickname, challenge);
    result.ok = result.response.size() == kTagBytes;
    if (!result.ok) result.error = "Custom auth proof failed";
    return result;
}

bool TokenChallengeAuthProvider::verify_response(const std::string& shared_secret,
                                                 const std::string& nickname,
                                                 const MtaTransport::Bytes& challenge,
                                                 const MtaTransport::Bytes& response) {
    if (!valid_inputs(shared_secret, nickname, challenge) || response.size() != kTagBytes) {
        return false;
    }
    const auto expected = compute_tag(shared_secret, nickname, challenge);
    if (expected.size() != kTagBytes) return false;
    std::uint8_t diff = 0;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        diff |= static_cast<std::uint8_t>(expected[i] ^ response[i]);
    }
    return diff == 0;
}

ManifestIntegrityProvider::ManifestIntegrityProvider(std::string expected_build_id)
    : expected_build_id_(std::move(expected_build_id)) {}

MtaIntegrityResult ManifestIntegrityProvider::verify(const std::string& build_id,
                                                     const std::vector<MtaResourceManifest>& manifest) {
    MtaIntegrityResult result;
    if (build_id.empty() || build_id.size() > 255) {
        result.error = "Client build identifier is invalid";
        return result;
    }
    if (!expected_build_id_.empty() && build_id != expected_build_id_) {
        result.error = "Client build identifier mismatch";
        return result;
    }
    if (manifest.size() > kMaxManifestEntries) {
        result.error = "Manifest exceeds maximum entry count";
        return result;
    }
    std::vector<std::uint8_t> canonical;
    append_u32_le(canonical, static_cast<std::uint32_t>(build_id.size()));
    canonical.insert(canonical.end(), build_id.begin(), build_id.end());
    std::set<std::string> names;
    std::uint64_t total = 0;
    for (const auto& entry : manifest) {
        total += entry.size;
        if (entry.name.empty() || entry.name.size() > 255 || entry.size == 0 ||
            entry.checksum.empty() || entry.checksum.size() > 256 ||
            total > 64u * 1024u * 1024u || !names.insert(entry.name).second) {
            result.error = "Manifest contains an invalid or duplicate resource entry";
            return result;
        }
        append_u32_le(canonical, static_cast<std::uint32_t>(entry.name.size()));
        canonical.insert(canonical.end(), entry.name.begin(), entry.name.end());
        append_u32_le(canonical, entry.size);
        append_u32_le(canonical, static_cast<std::uint32_t>(entry.checksum.size()));
        canonical.insert(canonical.end(), entry.checksum.begin(), entry.checksum.end());
        canonical.push_back(entry.client_script ? 1 : 0);
    }
    result.ok = true;
    result.manifest_crc32 = AuraMtaWireCodec::crc32(canonical.data(), canonical.size());
    return result;
}

} // namespace aura
