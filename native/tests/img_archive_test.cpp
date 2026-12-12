#include "aura/img_archive.hpp"

#include <sstream>
#include <stdexcept>

static std::string fixture() {
    std::string data(6144, '\0');
    data.replace(0, 4, "VER2");
    data[4] = 2;
    data[8] = 1;
    data[12] = 1;
    data.replace(16, 8, "CITY.DFF");
    data[40] = 2;
    data[44] = 2;
    data[46] = 1;
    data.replace(48, 8, "CITY.TXD");
    return data;
}

static aura::ImgArchive parse(const std::string& data) {
    std::istringstream input(data);
    return aura::ImgArchive::parse(input);
}

static void reject(const std::string& data) {
    try {
        parse(data);
    } catch (const std::runtime_error&) {
        return;
    }
    throw std::logic_error("Accepted malformed IMG archive");
}

static void check(bool passed) {
    if (!passed) throw std::logic_error("Unexpected IMG test result");
}

int main() {
    auto data = fixture();
    const auto archive = parse(data);
    check(archive.size() == 2);
    check(archive.find("city.dff")->offset == 2048);
    check(archive.find("CITY.dff")->stored_bytes == 2048);
    check(archive.find("city.txd")->stored_bytes == 2048);
    check(archive.find("city.txd")->streaming_bytes == 4096);
    check(!archive.find("missing.col"));

    auto stored_only = data;
    stored_only[44] = 0;
    check(parse(stored_only).find("CITY.TXD")->streaming_bytes == 2048);

    reject(data.substr(0, 6));
    reject(data.substr(0, 45));
    reject(data.substr(0, 4097));
    data[0] = 'B';
    reject(data);
    data = fixture();
    data[8] = 0;
    reject(data);
    data = fixture();
    data[7] = 1;
    reject(data);
    data = fixture();
    data.replace(48, 8, "city.dff");
    reject(data);
    data.replace(48, 8, "../a.dff");
    reject(data);
}
