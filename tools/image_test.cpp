// Checks src/image_file.h; driven by tools/test_images.py.  image_test hash FILE... | time FILE... | fuzz ROUNDS FILE...
#include "../src/image_file.h"
#include <chrono>
static std::vector<uint8_t> bytes(const char* p) {
    std::vector<uint8_t> b; if (std::FILE* f = std::fopen(p, "rb")) { int c; while ((c = std::fgetc(f)) != EOF) b.push_back((uint8_t)c); std::fclose(f); } return b;
}
int main(int n, char** a) {
    const std::string what = n > 1 ? a[1] : "";
    double ms = 0; uint32_t seed = 12345; size_t ok = 0, bad = 0;
    auto rnd = [&] { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; };
    const int first = what == "fuzz" ? 3 : 2, rounds = what == "fuzz" ? std::atoi(a[2]) : 1;
    for (int i = first; i < n; ++i) {
        const std::vector<uint8_t> src = bytes(a[i]);
        for (int r = 0; r < rounds; ++r) {
            std::vector<uint8_t> b = src; ImageFile im;
            if (what == "fuzz") {
                if (r % 4 == 0) b.resize(rnd() % (b.size() + 1));
                else for (int k = 1 + rnd() % 8; k--;) b[rnd() % std::min<size_t>(b.size(), r % 2 ? 80 : b.size())] = (uint8_t)rnd();
            }
            const auto t = std::chrono::steady_clock::now();
            const bool good = decodeImage(b, im);
            ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
            ++(good ? ok : bad);
            if (what == "hash") {
                uint64_t h = 14695981039346656037ull; for (uint8_t c : im.px) h = (h ^ c) * 1099511628211ull;
                std::printf("%d %u %u %016llx\n", good, im.w, im.h, (unsigned long long)h);
            }
        }
    }
    if (what != "hash") std::printf("%zu read, %zu refused, %.1f ms\n", ok, bad, ms);
}
