#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <cstddef>
namespace aura {
struct ResourceRequest {
    std::string url;
    std::uint32_t checksum=0, expected_size=0;
    std::uint8_t file_type=0;
    // Optional 0.3DL association.  These trailing fields preserve source
    // compatibility with the transport aggregate initializers.
    std::int32_t model_id=0;
    std::uint8_t model_type=0;
};
struct ResourceResult {
    bool ok=false; std::string path; std::uint32_t checksum=0, size=0;
    std::int32_t model_id=0; std::uint8_t model_type=0, file_type=0;
};
inline std::uint32_t resource_crc32(const void* data, std::size_t size) noexcept {
    const auto* bytes = static_cast<const std::uint8_t*>(data); std::uint32_t crc = 0xffffffffu;
    for (std::size_t i=0;i<size;++i) { crc ^= bytes[i]; for (unsigned b=0;b<8;++b) crc = (crc>>1) ^ (0xedb88320u & (0u-(crc&1u))); }
    return ~crc;
}
class ResourceTransport { public: using Completion=std::function<void(ResourceResult)>; virtual ~ResourceTransport()=default; virtual std::uint64_t fetch(ResourceRequest,Completion)=0; virtual void cancel(std::uint64_t)=0; };
}
