#include "aura/mta_security_providers.hpp"
#include "aura/mta_wire_codec.hpp"

#include <array>
#include <cstring>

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

// Deterministic 64-bit FNV-1a mixer expanded into a 16-byte tag for portable,
// dependency-free challenge verification on authorized test/custom servers.
std::uint64_t fnv1a_64(const std::uint8_t* data, std::size_t size, std::uint64_t seed) noexcept {
    std::uint64_t hash = seed;
    for (std::size_t i = 0; i < size; ++i) {
        hash ^= static_cast<std::uint64_t>(data[i]);
        hash *= 1099511628211ULL;
    }
    return hash;
}

MtaTransport::Bytes compute_tag(const std::string& secret,
                                const std::string& nickname,
                                const MtaTransport::Bytes& challenge) {
    std::vector<std::uint8_t> buf;
    buf.reserve(secret.size() + nickname.size() + challenge.size() + 2);
    buf.insert(buf.end(), secret.begin(), secret.end());
    buf.push_back(':');
    buf.insert(buf.end(), nickname.begin(), nickname.end());
    buf.push_back(':');
    buf.insert(buf.end(), challenge.begin(), challenge.end());

    const std::uint64_t h1 = fnv1a_64(buf.data(), buf.size(), 14695981039346656037ULL);
    const std::uint64_t h2 = fnv1a_64(buf.data(), buf.size(), h1 ^ 0x9E3779B97F4A7C15ULL);
    MtaTransport::Bytes tag;
    tag.reserve(16);
    for (int i = 0; i < 8; ++i) tag.push_back(static_cast<std::uint8_t>((h1 >> (i * 8)) & 0xFF));
    for (int i = 0; i < 8; ++i) tag.push_back(static_cast<std::uint8_t>((h2 >> (i * 8)) & 0xFF));
    return tag;
}
} // namespace

TokenChallengeAuthProvider::TokenChallengeAuthProvider(std::string shared_secret)
    : shared_secret_(std::move(shared_secret)) {}

MtaAuthResult TokenChallengeAuthProvider::respond(const std::string& nickname,
                                                  const MtaTransport::Bytes& challenge) {
    MtaAuthResult result;
    if (shared_secret_.empty()) {
        result.error = "Auth provider secret is not configured";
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
    result.ok = true;
    result.response = compute_tag(shared_secret_, nickname, challenge);
    return result;
}

bool TokenChallengeAuthProvider::verify_response(const std::string& shared_secret,
                                                 const std::string& nickname,
                                                 const MtaTransport::Bytes& challenge,
                                                 const MtaTransport::Bytes& response) {
    if (shared_secret.empty() || nickname.empty() || challenge.empty() ||
        challenge.size() > kMaxChallengeBytes || response.size() != 16) {
        return false;
    }
    const auto expected = compute_tag(shared_secret, nickname, challenge);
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
    if (build_id.empty()) {
        result.error = "Client build identifier is missing";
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
    canonical.insert(canonical.end(), build_id.begin(), build_id.end());
    for (const auto& entry : manifest) {
        if (entry.name.empty() || entry.size == 0) {
            result.error = "Manifest contains an empty resource entry";
            return result;
        }
        canonical.push_back('|');
        canonical.insert(canonical.end(), entry.name.begin(), entry.name.end());
        append_u32_le(canonical, entry.size);
        canonical.push_back(':');
        canonical.insert(canonical.end(), entry.checksum.begin(), entry.checksum.end());
    }
    result.ok = true;
    result.manifest_crc32 = AuraMtaWireCodec::crc32(canonical.data(), canonical.size());
    return result;
}

} // namespace aura
