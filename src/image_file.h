#pragma once
// Every picture of the game is read here, whatever its file format: the first bytes say what it is, not the name.
//   raw   u32 width, u32 height, RGBA bytes   the workshop's format (tools/*.py write it)                     .rgba
//   PNG   all colour types, 1..16 bits, interlaced or not: what the PC package carries, easy to edit          .png
//   R16C  "R16C", width, height, format, PackBits-16 of RGBA5551 / RGBA4444: the 3DS port's                    .r16c
// The code asks for "NAME.rgba"; loadImage takes the first of NAME.rgba, NAME.png, NAME.r16c that is there. A platform's
// package is made by tools/export_assets.py. A new format needs a decode function and a line in decodeImage and kImageExt.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "game_folder.h"

#ifdef RUSTY_ZLIB          // the build links zlib: several times faster than the reader below
#include <zlib.h>
#endif

struct ImageFile {
    uint32_t w = 0, h = 0;
    std::vector<uint8_t> px;   // RGBA, w * h * 4
    bool empty() const { return px.empty(); }
};

namespace imgfile {
constexpr uint32_t kMaxSide = 32768;
constexpr uint64_t kMaxPixels = 1ull << 26;
inline bool sane(uint32_t w, uint32_t h) { return w && h && w <= kMaxSide && h <= kMaxSide && (uint64_t)w * h <= kMaxPixels; }
inline uint32_t le32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
inline uint32_t be32(const uint8_t* p) { return p[3] | p[2] << 8 | p[1] << 16 | (uint32_t)p[0] << 24; }

// ---- zlib / deflate (RFC 1950, 1951) ----
struct Bits {
    const uint8_t* p; const uint8_t* end;
    uint64_t acc = 0; int n = 0; int over = 0;   // over: zero bytes handed out past the end
    void fill() { while (n <= 56) { if (p < end) acc |= (uint64_t)*p++ << n; else ++over; n += 8; } }
    uint32_t get(int k) { if (n < k) fill(); const uint32_t v = (uint32_t)(acc & ((1ull << k) - 1)); acc >>= k; n -= k; return v; }
    bool bad() const { return over * 8 > n; }     // more bits used than there were
};
struct Huff {
    static constexpr int FAST = 10;
    uint16_t fast[1 << FAST]; uint16_t count[16], symbol[288];
    bool build(const uint8_t* len, int k) {
        std::memset(count, 0, sizeof count); std::memset(fast, 0, sizeof fast);
        for (int i = 0; i < k; ++i) ++count[len[i]];
        count[0] = 0;
        int left = 1; uint16_t off[16] = {}, next[16] = {}; int code = 0;
        for (int l = 1; l < 16; ++l) {
            left = left * 2 - count[l]; if (left < 0) return false;
            code = (code + count[l - 1]) << 1; next[l] = (uint16_t)code;
            if (l < 15) off[l + 1] = (uint16_t)(off[l] + count[l]);
        }
        for (int i = 0; i < k; ++i) {
            const int l = len[i]; if (!l) continue;
            symbol[off[l]++] = (uint16_t)i;
            int c = next[l]++, r = 0;
            if (l > FAST) continue;
            for (int b = 0; b < l; ++b) r |= ((c >> b) & 1) << (l - 1 - b);
            for (; r < (1 << FAST); r += 1 << l) fast[r] = (uint16_t)(l << 12 | i);   // i < 512, l <= 10
        }
        return true;
    }
    int read(Bits& b) const {
        if (b.n < 16) b.fill();
        if (const uint16_t e = fast[b.acc & ((1 << FAST) - 1)]) { b.acc >>= e >> 12; b.n -= e >> 12; return e & 0xFFF; }
        int code = 0, first = 0, index = 0;
        for (int l = 1; l < 16; ++l) {
            code |= (int)b.get(1);
            if (code - count[l] < first) return symbol[index + code - first];
            index += count[l]; first = (first + count[l]) << 1; code <<= 1;
        }
        return -1;
    }
};
// out has the exact size the picture needs; anything else is an error
inline bool inflate(const std::vector<uint8_t>& in, std::vector<uint8_t>& out) {
#ifdef RUSTY_ZLIB
    if (in.size() < 6) return false;
    uLongf dstLen = (uLongf)out.size();
    return uncompress(out.data(), &dstLen, in.data(), (uLong)in.size()) == Z_OK && dstLen == (uLongf)out.size();
#else
    if (in.size() < 6 || (in[0] & 15) != 8 || (in[0] << 8 | in[1]) % 31 || (in[1] & 32)) return false;
    static const uint16_t LB[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
    static const uint8_t LX[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
    static const uint16_t DB[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
    static const uint8_t DX[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };
    Bits b{ in.data() + 2, in.data() + in.size() };
    Huff lit, dist;
    size_t at = 0; const size_t N = out.size();
    for (bool last = false; !last;) {
        last = b.get(1) != 0;
        const uint32_t type = b.get(2);
        if (type == 0) {
            b.get(b.n & 7);
            const uint32_t len = b.get(16), inv = b.get(16);
            if ((len ^ 0xFFFF) != inv || at + len > N) return false;
            for (uint32_t i = 0; i < len; ++i) out[at++] = (uint8_t)b.get(8);
            if (b.bad()) return false;
            continue;
        }
        if (type == 3) return false;
        uint8_t len[320] = {};
        if (type == 1) {
            for (int i = 0; i < 288; ++i) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            uint8_t d[30]; std::memset(d, 5, sizeof d);
            lit.build(len, 288); dist.build(d, 30);
        } else {
            static const uint8_t ORD[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
            const int nl = (int)b.get(5) + 257, nd = (int)b.get(5) + 1, nc = (int)b.get(4) + 4;
            if (nl > 286 || nd > 30) return false;
            uint8_t cl[19] = {};
            for (int i = 0; i < nc; ++i) cl[ORD[i]] = (uint8_t)b.get(3);
            if (!lit.build(cl, 19)) return false;
            for (int i = 0; i < nl + nd;) {
                const int s = lit.read(b);
                if (s < 0 || b.bad()) return false;
                if (s < 16) { len[i++] = (uint8_t)s; continue; }
                if (s == 16 && !i) return false;
                const uint8_t v = s == 16 ? len[i - 1] : 0;
                int rep = s == 16 ? 3 + (int)b.get(2) : s == 17 ? 3 + (int)b.get(3) : 11 + (int)b.get(7);
                if (i + rep > nl + nd) return false;
                while (rep--) len[i++] = v;
            }
            if (!dist.build(len + nl, nd) || !lit.build(len, nl)) return false;
        }
        for (;;) {
            const int s = lit.read(b);
            if (s < 0 || s > 285 || b.bad()) return false;
            if (s == 256) break;
            if (s < 256) { if (at >= N) return false; out[at++] = (uint8_t)s; continue; }
            const size_t run = LB[s - 257] + b.get(LX[s - 257]);
            const int ds = dist.read(b);
            if (ds < 0 || ds > 29) return false;
            const size_t back = DB[ds] + b.get(DX[ds]);
            if (back > at || at + run > N) return false;
            uint8_t* o = out.data() + at; const uint8_t* f = o - back;
            if (back >= run) std::memcpy(o, f, run); else for (size_t i = 0; i < run; ++i) o[i] = f[i];
            at += run;
        }
    }
    return at == N && !b.bad();
#endif
}

inline bool decodePng(const std::vector<uint8_t>& f, ImageFile& im) {
    uint32_t w = 0, h = 0; int depth = 0, type = 0, lace = 0, nPal = 0;
    uint8_t pal[256][4]; uint16_t key[3] = {}; bool hasKey = false;
    for (auto& c : pal) { c[0] = c[1] = c[2] = 0; c[3] = 255; }
    std::vector<uint8_t> z;
    for (size_t at = 8; at + 12 <= f.size();) {
        const uint32_t n = be32(&f[at]); const uint8_t* d = &f[at] + 8;
        if (n > f.size() - at - 12) return false;
        auto is = [&](const char* t) { return !std::memcmp(&f[at + 4], t, 4); };
        if (is("IHDR")) {
            if (n < 13) return false;
            w = be32(d); h = be32(d + 4); depth = d[8]; type = d[9]; lace = d[12];
            if (!sane(w, h) || d[10] || d[11] || lace > 1) return false;
        } else if (is("PLTE")) { nPal = (int)std::min<uint32_t>(256, n / 3); for (int i = 0; i < nPal; ++i) std::memcpy(pal[i], d + i * 3, 3); }
        else if (is("tRNS")) {
            if (type == 3) for (uint32_t i = 0; i < n && i < 256; ++i) pal[i][3] = d[i];
            else { hasKey = n >= (type == 2 ? 6u : 2u); for (int i = 0; hasKey && i < (type == 2 ? 3 : 1); ++i) key[i] = (uint16_t)(d[i * 2] << 8 | d[i * 2 + 1]); }
        } else if (is("IDAT")) z.insert(z.end(), d, d + n);
        else if (is("IEND")) break;
        at += (size_t)n + 12;
    }
    const int ch = type == 0 || type == 3 ? 1 : type == 2 ? 3 : type == 4 ? 2 : type == 6 ? 4 : 0;
    const bool okDepth = depth == 8 || (depth == 16 && type != 3) || ((depth == 1 || depth == 2 || depth == 4) && (type == 0 || type == 3));
    if (!w || !ch || !okDepth || (type == 3 && !nPal)) return false;
    struct Pass { uint32_t x0, y0, dx, dy; };
    static const Pass ADAM[7] = { {0,0,8,8}, {4,0,8,8}, {0,4,4,8}, {2,0,4,4}, {0,2,2,4}, {1,0,2,2}, {0,1,1,2} }, WHOLE[1] = { {0,0,1,1} };
    const Pass* ps = lace ? ADAM : WHOLE; const int np = lace ? 7 : 1;
    auto size = [&](const Pass& p, uint32_t& pw, uint32_t& ph, size_t& row) {
        pw = w > p.x0 ? (w - p.x0 + p.dx - 1) / p.dx : 0; ph = h > p.y0 ? (h - p.y0 + p.dy - 1) / p.dy : 0;
        row = ((size_t)pw * ch * depth + 7) / 8;
    };
    size_t total = 0, row = 0; uint32_t pw = 0, ph = 0;
    for (int i = 0; i < np; ++i) { size(ps[i], pw, ph, row); if (pw) total += (row + 1) * ph; }
    std::vector<uint8_t> raw(total);
    if (!inflate(z, raw)) return false;
    im.px.resize((size_t)w * h * 4);
    const size_t bpp = (size_t)std::max(1, ch * depth / 8);
    uint8_t* s = raw.data();
    for (int i = 0; i < np; ++i) {
        const Pass& p = ps[i];
        size(p, pw, ph, row);
        if (!pw) continue;
        const uint8_t* up = nullptr;
        for (uint32_t y = 0; y < ph; ++y, s += row) {
            const int filter = *s++;
            for (size_t x = 0; x < row; ++x) {
                const int a = x >= bpp ? s[x - bpp] : 0, b = up ? up[x] : 0, c = up && x >= bpp ? up[x - bpp] : 0;
                int add = 0;
                if (filter == 1) add = a; else if (filter == 2) add = b; else if (filter == 3) add = (a + b) / 2;
                else if (filter == 4) { const int q = a + b - c, da = std::abs(q - a), db = std::abs(q - b), dc = std::abs(q - c); add = da <= db && da <= dc ? a : db <= dc ? b : c; }
                else if (filter) return false;
                else break;
                s[x] = (uint8_t)(s[x] + add);
            }
            up = s;
            for (uint32_t x = 0; x < pw; ++x) {
                uint8_t* o = &im.px[((size_t)(p.y0 + y * p.dy) * w + p.x0 + (size_t)x * p.dx) * 4];
                if (type == 3) {
                    const int v = depth == 8 ? s[x] : (s[(size_t)x * depth / 8] >> (8 - depth - (x * depth) % 8)) & ((1 << depth) - 1);
                    std::memcpy(o, pal[v], 4);
                    continue;
                }
                int v[4] = {}, full[4] = {};   // 8 bits for the picture, the sample as it is for the colour key
                for (int k = 0; k < ch; ++k) {
                    if (depth == 16) { const uint8_t* q = s + ((size_t)x * ch + k) * 2; full[k] = q[0] << 8 | q[1]; v[k] = q[0]; }
                    else if (depth == 8) v[k] = full[k] = s[(size_t)x * ch + k];
                    else { full[k] = (s[(size_t)x * depth / 8] >> (8 - depth - (x * depth) % 8)) & ((1 << depth) - 1); v[k] = full[k] * 255 / ((1 << depth) - 1); }
                }
                const bool grey = ch < 3;
                o[0] = (uint8_t)v[0]; o[1] = (uint8_t)(grey ? v[0] : v[1]); o[2] = (uint8_t)(grey ? v[0] : v[2]);
                o[3] = ch == 4 ? (uint8_t)v[3] : ch == 2 ? (uint8_t)v[1] : 255;
                if (hasKey && full[0] == key[0] && (grey || (full[1] == key[1] && full[2] == key[2]))) o[3] = 0;
            }
        }
    }
    im.w = w; im.h = h;
    return true;
}

inline bool decodeR16c(const std::vector<uint8_t>& f, ImageFile& im) {
    if (f.size() < 16) return false;
    const uint32_t w = le32(&f[4]), h = le32(&f[8]), fmt = le32(&f[12]);
    if (!sane(w, h) || fmt > 1) return false;
    const size_t total = (size_t)w * h; size_t at = 16, n = 0;
    im.px.resize(total * 4);
    auto put = [&](const uint8_t* s) {
        const int v = s[0] | s[1] << 8; uint8_t* o = &im.px[n++ * 4];
        auto five = [](int c) { return (uint8_t)(c << 3 | c >> 2); };
        if (fmt) for (int k = 0; k < 4; ++k) o[k] = (uint8_t)((v >> (12 - 4 * k) & 15) * 17);
        else { o[0] = five(v >> 11 & 31); o[1] = five(v >> 6 & 31); o[2] = five(v >> 1 & 31); o[3] = v & 1 ? 255 : 0; }
    };
    while (n < total) {
        if (at + 4 > f.size()) return false;
        const int c = f[at] | f[at + 1] << 8; const size_t k = (size_t)(c & 0x7FFF) + 1;
        at += 2;
        if (n + k > total || (!(c & 0x8000) && at + k * 2 > f.size())) return false;
        for (size_t i = 0; i < k; ++i) put(&f[c & 0x8000 ? at : at + i * 2]);
        at += c & 0x8000 ? 2 : k * 2;
    }
    im.w = w; im.h = h;
    return true;
}

inline bool decodeRaw(std::vector<uint8_t>& f, ImageFile& im) {
    if (f.size() < 8) return false;
    const uint32_t w = le32(&f[0]), h = le32(&f[4]);
    if (!sane(w, h) || f.size() - 8 < (size_t)w * h * 4) return false;
    im.w = w; im.h = h;
    im.px.assign(f.begin() + 8, f.begin() + 8 + (std::ptrdiff_t)((size_t)w * h * 4));
    return true;
}
}  // namespace imgfile

inline bool decodeImage(std::vector<uint8_t>& f, ImageFile& im) {
    if (f.size() >= 8 && !std::memcmp(f.data(), "\x89PNG\r\n\x1a\n", 8)) return imgfile::decodePng(f, im);
    if (f.size() >= 4 && !std::memcmp(f.data(), "R16C", 4)) return imgfile::decodeR16c(f, im);
    return imgfile::decodeRaw(f, im);
}

inline std::string damagedImage;   // the last file that could not be read, for the message at the start

inline std::FILE* openImage(const std::string& path, std::string* found = nullptr) {
    static const char* const kImageExt[] = { ".rgba", ".png", ".r16c" };
    const size_t dot = path.rfind('.');
    for (const char* e : kImageExt) {
        const std::string p = gamedir::at(path.substr(0, dot) + e);
        if (std::FILE* f = std::fopen(p.c_str(), "rb")) { if (found) *found = p; return f; }
    }
    // another game without western art yet: its original pictures stand in
    if (const size_t at = path.rfind("/west/"); at != std::string::npos && gamedir::maps()) return openImage(path.substr(0, at) + "/orig/" + path.substr(at + 6), found);
    return nullptr;
}
// Has the game this set of pictures ("west", "west_uhr")? Rusty has them all; of another game its first map tells.
inline bool haveLook(const std::string& data, const char* set) {
    if (!gamedir::maps()) return true;
    for (const char* e : { ".rgba", ".png", ".r16c" })
        if (std::FILE* f = std::fopen(gamedir::at(data + "/" + set + "/BG1_tiles" + e).c_str(), "rb")) { std::fclose(f); return true; }
    return false;
}
// width and height without decoding
inline bool imageSize(const std::string& path, int& w, int& h) {
    std::FILE* f = openImage(path);
    if (!f) return false;
    uint8_t b[24] = {};
    const size_t n = std::fread(b, 1, sizeof b, f);
    std::fclose(f);
    if (n < 16) return false;
    if (!std::memcmp(b, "\x89PNG", 4)) { w = (int)imgfile::be32(b + 16); h = (int)imgfile::be32(b + 20); }
    else { const uint8_t* p = !std::memcmp(b, "R16C", 4) ? b + 4 : b; w = (int)imgfile::le32(p); h = (int)imgfile::le32(p + 4); }
    return true;
}
inline bool imageExists(const std::string& path) {
    std::FILE* f = openImage(path);
    if (f) std::fclose(f);
    return f != nullptr;
}
// West keeps to the colours of 1994-95: 15 bits, five each of red, green and blue, as the PS1 and the HiColor cards for DOS showed
// them (docs/KOLORY_WEST.md). Every picture of that edition is brought to them here, those of fans too. Eastern is left alone.
// RUSTY_8BIT=1 shows the pictures as they are in the files (tests).
inline bool hiColorOn() { static const bool on = std::getenv("RUSTY_8BIT") == nullptr; return on; }
inline uint8_t hiColor(int v) { const int q = (v * 31 + 127) / 255; return (uint8_t)(q << 3 | q >> 2); }
inline void hiColor(uint8_t* rgba, size_t dots) {
    if (!hiColorOn()) return;
    uint8_t to[256];
    for (int i = 0; i < 256; ++i) to[i] = hiColor(i);
    for (size_t i = 0; i < dots; ++i, rgba += 4) for (int c = 0; c < 3; ++c) rgba[c] = to[rgba[c]];
}
inline bool westPicture(const std::string& path) { return path.find("/west/") != std::string::npos || path.find("/west_uhr/") != std::string::npos; }

// Reads and decodes; touches nothing shared, so the thread that reads ahead can use it too. `found`: the file it came from.
inline bool loadImageQuiet(const std::string& path, ImageFile& im, std::string* found = nullptr) {
    im = ImageFile{};
    std::FILE* f = openImage(path, found);
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    const long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    std::vector<uint8_t> b((size_t)std::max(0l, n));
    const bool whole = std::fread(b.data(), 1, b.size(), f) == b.size();
    std::fclose(f);
    if (whole && decodeImage(b, im)) {
        if (westPicture(path)) hiColor(im.px.data(), im.px.size() / 4);
        return true;
    }
    im = ImageFile{};
    return false;
}

// False and an empty picture when there is none or it is damaged (the latter is said on stderr).
inline void (*loadTick)() = nullptr;    // called for every picture and sound read, while a loading bar is up (boot_film.h)
inline bool loadImage(const std::string& path, ImageFile& im) {
    if (loadTick) loadTick();
    std::string found;
    if (loadImageQuiet(path, im, &found)) return true;
    if (!found.empty()) { std::fprintf(stderr, "ERROR: damaged picture %s\n", found.c_str()); damagedImage = found; }
    return false;
}
