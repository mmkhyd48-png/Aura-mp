#pragma once
#include <cstdint>
#include <functional>
#include <string>
namespace aura {
struct ResourceRequest { std::string url; std::uint32_t checksum=0, expected_size=0; std::uint8_t file_type=0; };
struct ResourceResult { bool ok=false; std::string path; std::uint32_t checksum=0, size=0; };
class ResourceTransport { public: using Completion=std::function<void(ResourceResult)>; virtual ~ResourceTransport()=default; virtual std::uint64_t fetch(ResourceRequest,Completion)=0; virtual void cancel(std::uint64_t)=0; };
}
