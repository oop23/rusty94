// Every tune of UltimaChip R through chosen sound cores: what it costs and how it sounds beside another recording.
//   cores_test RATE SECONDS "ym2608=fmgen dmg=direct" OUT_FOLDER [REFERENCE_FOLDER]      (from the project folder, no sound device)
// Prints per tune: % of one processor core, level, difference from the reference (level in dB, and in bands), "same" where bit for bit.
// OLD_LIBS: without cores/, to record what a library did before a change.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
extern "C" {
#include "svgm.h"
}
#ifndef OLD_LIBS
#include "../cores/cores.h"
#endif
namespace fs = std::filesystem;
static std::vector<char> whole(const fs::path& p) { std::ifstream f(p, std::ios::binary); return { std::istreambuf_iterator<char>(f), {} }; }
static double level(const std::vector<int16_t>& a) { double s = 0; for (int16_t v : a) s += (double)v * v; return 10 * std::log10(s / std::max<size_t>(1, a.size()) + 1e-9); }
// four bands: low, middle, upper, top (one-pole filters: enough to compare two recordings of the same tune)
static void bands(const std::vector<int16_t>& a, int rate, double out[4]) {
    const double k[3] = { 250, 1200, 5000 }; double s[3] = {}, e[4] = {};
    for (size_t i = 0; i + 1 < a.size(); i += 2) {
        const double x = a[i] + a[i + 1]; double low = 0;
        for (int b = 0; b < 3; ++b) { s[b] += (x - s[b]) * (1 - std::exp(-2 * 3.14159265 * k[b] / rate)); const double y = s[b] - low; low = s[b]; e[b] += y * y; }
        e[3] += (x - s[2]) * (x - s[2]);
    }
    for (int b = 0; b < 4; ++b) out[b] = 10 * std::log10(e[b] / (a.size() / 2) + 1e-9);
}
int main(int argc, char** argv) {
    if (argc < 5) { std::puts("cores_test RATE SECONDS CORES OUT_FOLDER [REFERENCE_FOLDER]"); return 2; }
    const int rate = std::atoi(argv[1]), secs = std::atoi(argv[2]);
#ifndef OLD_LIBS
    cores::data = "assets/music_pc98/";
    if (!cores::use(argv[3])) return 1;
    std::printf("cores: %s\n", cores::used().c_str());
#endif
    fs::create_directories(argv[4]);
    double all = 0, worst = 0, off = 0; int n = 0, same = 0;
    std::vector<fs::path> tunes; for (auto& e : fs::directory_iterator("assets/ultimachip_r")) if (e.path().extension() == ".svgm") tunes.push_back(e.path());
    std::sort(tunes.begin(), tunes.end());
    for (auto& t : tunes) {
        auto d = whole(t); svgm_player* p = nullptr;
        if (svgm_player_create(d.data(), d.size(), (uint32_t)rate, &p) != SVGM_OK || svgm_start_track(p, 0, 0, 0.0) != SVGM_OK) { std::printf("CANNOT PLAY %s\n", t.filename().string().c_str()); return 1; }
        std::vector<int16_t> pcm((size_t)rate * secs * 2);
        const auto t0 = std::chrono::steady_clock::now();
        for (size_t at = 0; at < pcm.size() / 2; ) { const uint32_t k = (uint32_t)std::min<size_t>(1024, pcm.size() / 2 - at); if (svgm_render(p, pcm.data() + at * 2, k) == 0) break; at += k; }
        const double cost = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / secs * 100;
        svgm_player_destroy(p); all += cost; worst = std::max(worst, cost); ++n;
        const std::string name = t.stem().string();
        std::ofstream(fs::path(argv[4]) / (name + ".pcm"), std::ios::binary).write((const char*)pcm.data(), (std::streamsize)(pcm.size() * 2));
        std::printf("%-44.44s %5.2f%%  %5.1f dB", name.c_str(), cost, level(pcm));
        if (argc > 5) {
            auto r = whole(fs::path(argv[5]) / (name + ".pcm")); std::vector<int16_t> ref(r.size() / 2); std::memcpy(ref.data(), r.data(), ref.size() * 2);
            if (ref == pcm) { ++same; std::printf("  same"); }
            else { double a[4], b[4]; bands(ref, rate, a); bands(pcm, rate, b); std::printf("  %+5.2f dB  bands %+.1f %+.1f %+.1f %+.1f", level(pcm) - level(ref), b[0] - a[0], b[1] - a[1], b[2] - a[2], b[3] - a[3]); off = std::max(off, std::fabs(level(pcm) - level(ref))); }
        }
        std::puts("");
    }
    std::printf("%d tunes, mean %.2f%% of a core, worst %.2f%%; same %d, largest difference %.2f dB\n", n, all / n, worst, same, off);
}
