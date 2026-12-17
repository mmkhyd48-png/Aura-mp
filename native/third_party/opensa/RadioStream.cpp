#include "RadioStream.h"
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#define STB_VORBIS_NO_PUSHDATA_API
#include "stb_vorbis.c"

bool RadioStream::open(const std::string &path)
{
	static const uint8_t key[16] = {0xEA, 0x3A, 0xC4, 0xA1, 0x9A, 0xA8, 0x14, 0xF3, 0x48, 0xB0, 0xD7, 0x23, 0x9D, 0xE8, 0xFF, 0xF1};
	FILE *f = std::fopen(path.c_str(), "rb");
	if (!f) return false;
	std::fseek(f, 0, SEEK_END);
	long n = std::ftell(f);
	std::fseek(f, 0, SEEK_SET);
	std::vector<uint8_t> raw(n);
	if (std::fread(raw.data(), 1, n, f) != (size_t)n) { std::fclose(f); return false; }
	std::fclose(f);
	for (long i = 0; i < n; i++) raw[i] ^= key[i & 15];
	size_t at = 0;
	for (size_t i = 0; i + 4 <= raw.size() && i < 20000; i++)
		if (raw[i] == 'O' && raw[i + 1] == 'g' && raw[i + 2] == 'g' && raw[i + 3] == 'S') { at = i; break; }
	if (!at) return false;
	end();
	ogg.assign(raw.begin() + at, raw.end());
	int err = 0;
	stb_vorbis *v = stb_vorbis_open_memory(ogg.data(), (int)ogg.size(), &err, nullptr);
	if (!v) return false;
	stb_vorbis_info in = stb_vorbis_get_info(v);
	channels = in.channels; rate = (int)in.sample_rate;
	stb_vorbis_close(v);
	return true;
}

size_t RadioStream::decode(std::vector<int16_t> &out, size_t maxFrames) const
{
	int err = 0;
	stb_vorbis *v = stb_vorbis_open_memory(ogg.data(), (int)ogg.size(), &err, nullptr);
	if (!v) return 0;
	out.resize(maxFrames * channels);
	size_t got = 0;
	while (got < maxFrames) {
		int r = stb_vorbis_get_samples_short_interleaved(v, channels, out.data() + got * channels, (int)((maxFrames - got) * channels));
		if (r <= 0) break;
		got += r;
	}
	stb_vorbis_close(v);
	out.resize(got * channels);
	return got;
}

static const uint8_t kStreamKey[16] = {0xEA, 0x3A, 0xC4, 0xA1, 0x9A, 0xA8, 0x14, 0xF3, 0x48, 0xB0, 0xD7, 0x23, 0x9D, 0xE8, 0xFF, 0xF1};

static bool slurp(const std::string &p, std::vector<uint8_t> &o)
{
	FILE *f = std::fopen(p.c_str(), "rb");
	if (!f) return false;
	std::fseek(f, 0, SEEK_END); long n = std::ftell(f); std::fseek(f, 0, SEEK_SET);
	o.resize(n);
	bool ok = std::fread(o.data(), 1, n, f) == (size_t)n;
	std::fclose(f);
	return ok;
}

bool TrackTable::load(const std::string &audioDir)
{
	dir = audioDir;
	std::vector<uint8_t> a, b;
	if (!slurp(audioDir + "/CONFIG/StrmPaks.dat", a) || !slurp(audioDir + "/CONFIG/TrakLkup.dat", b)) return false;
	for (size_t i = 0; i + 16 <= a.size(); i += 16) packs.push_back(std::string((const char *)&a[i], strnlen((const char *)&a[i], 16)));
	for (size_t i = 0; i + 12 <= b.size(); i += 12) {
		Entry e; e.pack = b[i]; std::memcpy(&e.offset, &b[i + 4], 4); std::memcpy(&e.size, &b[i + 8], 4);
		tracks.push_back(e);
	}
	return !tracks.empty();
}

bool RadioStream::openTrack(const TrackTable &t, size_t id)
{
	if (id >= t.tracks.size()) return false;
	const auto &e = t.tracks[id];
	if (e.pack >= t.packs.size()) return false;
	if (e.size <= 0x1F84 || e.size - 0x1F84 > std::numeric_limits<int>::max()) return false;
	const auto closeFile = [](FILE *handle) { std::fclose(handle); };
	std::unique_ptr<FILE, decltype(closeFile)> file(
	    std::fopen((t.dir + "/streams/" + t.packs[e.pack]).c_str(), "rb"), closeFile);
	FILE *f = file.get();
	if (!f || std::fseek(f, 0, SEEK_END) != 0) return false;
	const uint64_t start = uint64_t(e.offset) + 0x1F84;
	const auto length = std::ftell(f);
	if (length < 0 || uint64_t(e.offset) + e.size > uint64_t(length) ||
	    std::fseek(f, static_cast<long>(start), SEEK_SET) != 0) return false;
	std::vector<uint8_t> payload(e.size - 0x1F84);
	if (std::fread(payload.data(), 1, payload.size(), f) != payload.size()) return false;
	for (size_t i = 0; i < payload.size(); i++) payload[i] ^= kStreamKey[(start + i) & 15];
	int err = 0;
	stb_vorbis *v = stb_vorbis_open_memory(payload.data(), (int)payload.size(), &err, nullptr);
	if (!v) return false;
	stb_vorbis_info in = stb_vorbis_get_info(v);
	end();
	// The decoder borrows the payload buffer. Swapping preserves its address.
	ogg.swap(payload);
	channels = in.channels; rate = (int)in.sample_rate;
	dec = v;
	return true;
}

uint64_t RadioStream::lengthFrames() const
{
	int err = 0;
	stb_vorbis *v = stb_vorbis_open_memory(ogg.data(), (int)ogg.size(), &err, nullptr);
	if (!v) return 0;
	uint64_t n = stb_vorbis_stream_length_in_samples(v);
	stb_vorbis_close(v);
	return n;
}

bool RadioStream::begin()
{
	end();
	int err = 0;
	dec = stb_vorbis_open_memory(ogg.data(), (int)ogg.size(), &err, nullptr);
	return dec != nullptr;
}

size_t RadioStream::read(int16_t *out, size_t frames)
{
	if (!dec || !out || channels <= 0 || !frames ||
	    frames > size_t(std::numeric_limits<int>::max()) / channels) return 0;
	int r = stb_vorbis_get_samples_short_interleaved((stb_vorbis *)dec, channels, out, (int)(frames * channels));
	return r > 0 ? (size_t)r : 0;
}

void RadioStream::end()
{
	if (dec) stb_vorbis_close((stb_vorbis *)dec);
	dec = nullptr;
}
