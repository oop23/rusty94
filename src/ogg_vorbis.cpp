// The PS1-style CD tracks ship as Ogg Vorbis (assets/cd_audio); stb_vorbis decodes them.
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wunused-value"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#endif
#include "game_folder.h"
#include "../third_party/stb/stb_vorbis.c"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
#include "ogg_vorbis.h"
#include <cstdio>
#include <vector>

struct OggStream {
    std::vector<unsigned char> data;
    stb_vorbis* v = nullptr;
};

bool readSongFile(const std::string& path, std::vector<uint8_t>& all) {
    all.clear();
    std::FILE* f = std::fopen(gamedir::at(path).c_str(), "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    const long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (n > 0) { all.resize((size_t)n); if (std::fread(all.data(), 1, (size_t)n, f) != (size_t)n) all.clear(); }
    std::fclose(f);
    return !all.empty();
}

OggStream* oggOpenFile(const std::string& path, int& rate) {
    std::vector<uint8_t> all;
    return readSongFile(path, all) ? oggOpenBytes(std::move(all), rate) : nullptr;
}

OggStream* oggOpenBytes(std::vector<uint8_t>&& all, int& rate) {
    auto* s = new OggStream();
    s->data = std::move(all);
    int err = 0;
    if (!s->data.empty()) s->v = stb_vorbis_open_memory(s->data.data(), (int)s->data.size(), &err, nullptr);
    if (!s->v) { delete s; return nullptr; }
    rate = (int)stb_vorbis_get_info(s->v).sample_rate;
    return s;
}

int oggRead(OggStream* s, int16_t* stereo, int frames) {
    if (!s || !s->v || frames <= 0) return 0;
    return stb_vorbis_get_samples_short_interleaved(s->v, 2, stereo, frames * 2);
}

int oggRate(const OggStream* s) { return s && s->v ? (int)stb_vorbis_get_info(s->v).sample_rate : 0; }

void oggRewind(OggStream* s) { if (s && s->v) stb_vorbis_seek_start(s->v); }

void oggClose(OggStream* s) {
    if (!s) return;
    if (s->v) stb_vorbis_close(s->v);
    delete s;
}
