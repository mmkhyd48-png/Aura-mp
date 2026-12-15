#include <chrono>
#include <cstdint>
#include <iostream>
#include <vector>
#include <sys/resource.h>
int main() {
    std::vector<std::uint8_t> buffer(1024 * 1024);
    const auto start = std::chrono::steady_clock::now();
    std::uint64_t checksum = 0;
    for (unsigned frame = 0; frame < 120; ++frame)
        for (std::size_t i = 0; i < buffer.size(); i += 64) checksum += buffer[i] + frame;
    const auto elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    rusage usage{}; getrusage(RUSAGE_SELF, &usage);
    std::cout << "streaming_upload_sim_ms=" << elapsed << " checksum=" << checksum
              << " max_rss_kb=" << usage.ru_maxrss << '\n';
    return elapsed >= 0 ? 0 : 1;
}
