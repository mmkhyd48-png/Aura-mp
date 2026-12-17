#include "aura/audio_playback.hpp"
#include <filesystem>
#include <fstream>
#include <limits>
#include <random>
#include <stdexcept>

namespace fs = std::filesystem;
using Bytes = std::vector<std::uint8_t>;

static void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

static void put(Bytes& data, std::size_t at, std::uint32_t value, int width = 4) {
    for (int i = 0; i < width; ++i) data.at(at+i) = value >> (8*i);
}

static void write_file(const fs::path& path, const Bytes& bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    check(out.good(), "Cannot create audio fixture");
}

struct Fixture {
    fs::path root = fs::temp_directory_path() / ("aura-pcm-" + std::to_string(std::random_device{}()));
    Fixture() {
        check(fs::create_directory(root), "Fixture path occupied");
        for (auto name : {"CONFIG", "sfx", "streams"}) fs::create_directory(root / name);
        Bytes banks(12), packs(52), streams(16);
        put(banks, 8, 12);
        packs[0] = 'A';
        streams[0] = 'B';
        write_file(root / "CONFIG/BankLkup.dat", banks);
        write_file(root / "CONFIG/PakFiles.dat", packs);
        write_file(root / "CONFIG/StrmPaks.dat", streams);
        write_file(root / "CONFIG/TrakLkup.dat", Bytes(12));
    }
    ~Fixture() { std::error_code ignored; fs::remove_all(root, ignored); }
};

static void effects(const fs::path& root) {
    constexpr auto header = 0x12c4;
    Bytes pack(header + 12);
    put(pack, 0, 3, 2);
    for (unsigned i = 0; i < 3; ++i) {
        put(pack, 4 + 12*i, 4*i);
        put(pack, 12 + 12*i, 22050, 2);
        put(pack, header + 4*i, 100 + i, 2);
        put(pack, header + 4*i + 2, 200 + i, 2);
    }
    const auto path = root / "sfx/A";
    write_file(path, pack);
    SfxBanks banks;
    SfxBank full;
    check(banks.load(root.string()) && banks.loadBank(0, full) && full.sounds.size() == 3 &&
          full.sounds[2].pcm[1] == 202, "Full bank load changed");

    aura::AudioPlayback audio(8); // Two clips fit, the whole bank does not.
    check(audio.load(root.string()) && audio.play(0, 0) && audio.play(0, 1), "Cannot play two sounds");
    check(!audio.play(0, 2) && audio.cached_bytes() == 8, "Evicted active PCM");
    std::int16_t out[2]{};
    audio.trim();
    check(audio.read_mixed(out, 2) == 2 && out[0] == 201 && out[1] == 401, "Trim interrupted playback");
    check(audio.play(0, 0) && audio.read_mixed(out, 2) == 2, "Cannot promote cached clip");
    check(audio.play(0, 2) && audio.cached_bytes() == 8, "Cannot replace idle clip");
    fs::rename(path, root / "sfx/offline");
    check(!audio.play(0, 1) && audio.play(0, 0), "Expected LRU eviction and cache hit without disk");
    check(!audio.load((root / "missing").string()), "Accepted missing directory");
    check(audio.read_mixed(out, 2) == 2 && out[0] == 202 && out[1] == 402, "Failed reload lost voices");
    audio.trim();
    check(audio.cached_bytes() == 0, "Idle PCM retained after trim");
    put(pack, header, 777, 2);
    write_file(path, pack);
    check(audio.play(0, 0) && audio.load(root.string()) && audio.cached_bytes() == 0, "Stale cache on reload");
    check(audio.play(0, 0) && audio.read_mixed(out, 2) == 2 && out[0] == 777, "Reload duplicated voices");
    aura::AudioPlayback small(3);
    check(small.load(root.string()) && !small.play(0, 0), "Oversized clip admitted");
    pack.pop_back();
    write_file(path, pack);
    check(!audio.play(0, 2) && audio.cached_bytes() == 4, "Truncated bank changed cache");
}

static void track(const fs::path& root, const char* tone) {
    std::ifstream in(tone, std::ios::binary);
    const Bytes ogg(std::istreambuf_iterator<char>(in), {});
    check(!ogg.empty(), "Missing synthetic tone");
    constexpr std::uint8_t key[]{0xea,0x3a,0xc4,0xa1,0x9a,0xa8,0x14,0xf3,0x48,0xb0,0xd7,0x23,0x9d,0xe8,0xff,0xf1};
    Bytes pack(0x1f84);
    for (auto byte : ogg) pack.push_back(byte ^ key[pack.size() % 16]);
    Bytes table(24);
    put(table, 8, pack.size());
    put(table, 20, pack.size()+1); // Truncated second track.
    write_file(root / "streams/B", pack);
    write_file(root / "CONFIG/TrakLkup.dat", table);
    aura::AudioPlayback audio;
    check(audio.load(root.string()) && audio.open_track(0), "Cannot open synthetic track");
    check(audio.channels() == 2 && audio.rate() == 22050, "Wrong track format");
    std::array<std::int16_t, 512> split{}, whole{};
    check(!audio.read_track(nullptr, 5) && !audio.read_track(split.data(), std::numeric_limits<std::size_t>::max()),
          "Invalid frame request advanced the decoder");
    check(audio.read_track(split.data(), 73) == 73, "Decoder did not start");
    check(!audio.open_track(1) && !audio.open_track(2), "Invalid track selected");
    check(audio.read_track(split.data()+146, 183) == 183, "Interrupted track after failed change");
    check(audio.open_track(0) && audio.read_track(whole.data(), 256) == 256 && whole == split &&
          std::any_of(whole.begin(), whole.end(), [](auto x){ return x != 0; }), "Track cursor discontinuity");
    check(audio.load(root.string()) && audio.channels() == 0 && audio.read_track(whole.data(), 1) == 0,
          "Old decoder survived catalog change");
}

int main(int argc, char** argv) {
    Fixture fixture;
    if (argc == 2) track(fixture.root, argv[1]);
    else effects(fixture.root);
}
