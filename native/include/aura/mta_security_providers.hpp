#pragma once

#include "aura/mta_session.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace aura {

// Legitimate, configurable authentication & integrity provider interfaces for
// authorized Aura/MTA-compatible servers. These do NOT bypass official MTA
// Blue anti-cheat or forge integrity attestations.
struct MtaAuthResult {
    bool ok = false;
    MtaTransport::Bytes response;
    std::string error;
};

struct MtaIntegrityResult {
    bool ok = false;
    std::uint32_t manifest_crc32 = 0;
    std::string error;
};

class MtaAuthProvider {
public:
    virtual ~MtaAuthProvider() = default;
    // Produce a bounded challenge-response payload for an authorized server.
    // Never embed raw passwords or unhashed tokens directly on the wire.
    virtual MtaAuthResult respond(const std::string& nickname,
                                  const MtaTransport::Bytes& challenge) = 0;
};

class MtaIntegrityProvider {
public:
    virtual ~MtaIntegrityProvider() = default;
    // Verify client build/resource manifest integrity against expected digests.
    virtual MtaIntegrityResult verify(const std::string& build_id,
                                      const std::vector<MtaResourceManifest>& manifest) = 0;
};

// Keyed challenge-response provider for authorized custom/test servers.
// HMAC-SHA-256 over a domain-separated, length-prefixed nickname and challenge.
// Requires a randomly generated shared key of at least 32 bytes; the server
// must use a fresh single-use challenge. This is not an MTA Blue provider,
// a secure transport, or a platform integrity attestation.
class TokenChallengeAuthProvider final : public MtaAuthProvider {
public:
    explicit TokenChallengeAuthProvider(std::string shared_secret);
    MtaAuthResult respond(const std::string& nickname,
                          const MtaTransport::Bytes& challenge) override;
    static bool verify_response(const std::string& shared_secret,
                                const std::string& nickname,
                                const MtaTransport::Bytes& challenge,
                                const MtaTransport::Bytes& response);

private:
    std::string shared_secret_;
};

// Local manifest structure check and CRC32 diagnostic, NOT a cryptographic
// resource digest or integrity attestation. Actual content verification and
// authoritative integrity approval still belong to the authorized adapter.
class ManifestIntegrityProvider final : public MtaIntegrityProvider {
public:
    explicit ManifestIntegrityProvider(std::string expected_build_id = {});
    MtaIntegrityResult verify(const std::string& build_id,
                              const std::vector<MtaResourceManifest>& manifest) override;

private:
    std::string expected_build_id_;
};

} // namespace aura
