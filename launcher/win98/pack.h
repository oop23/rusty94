#pragma once
#include "classic.h"
#include <compressapi.h>
#include <filesystem>
#include <fstream>
#include <memory>
namespace fs = std::filesystem;

// The archive of the disc (made by tools/pack_win98.py): DATA1.PAK beside SETUP.EXE, or the same thing behind PACKAGE.EXE when all is in
// one file. Packed solid with LZMS, the strongest packer Windows itself has (cabinet.dll), in pieces that each carry a checksum.
inline std::string utf8(const Str& s) { const int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0, nullptr, nullptr); std::string o((size_t)n, 0); WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), o.data(), n, nullptr, nullptr); return o; }
inline Str wide(const std::string& s) { const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0); Str o((size_t)n, 0); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), o.data(), n); return o; }
inline bool safe(const fs::path& r) { if (r.empty() || r.is_absolute() || r.has_root_name() || r.has_root_directory() || r.wstring().find(L':') != Str::npos) return false; for (const auto& p : r) if (p == L"..") return false; return true; }
inline uint32_t crc(const std::vector<char>& d) { static const auto t = [] { std::vector<uint32_t> v(256); for (uint32_t i = 0; i < 256; ++i) { uint32_t c = i; for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ c >> 1 : c >> 1; v[i] = c; } return v; }(); uint32_t c = ~0u; for (const char b : d) c = t[(c ^ (uint8_t)b) & 255] ^ c >> 8; return ~c; }

class Pack {
public:
    struct Chunk { uint32_t packed, size, crc; uint64_t from, at; };       // crc: of the packed bytes; from: in the archive, at: in the plain stream
    struct Entry { fs::path name; uint64_t size, at; };
    std::vector<Chunk> chunks; std::vector<Entry> files;
    ~Pack() { if (h_) CloseDecompressor(h_); }

    bool open(const fs::path& p) {
        f_.open(p, std::ios::binary); if (!f_) return false;
        struct Tail { uint64_t index; uint32_t size, crc; char magic[8]; } t{};
        f_.seekg(0, std::ios::end); const uint64_t end = (uint64_t)f_.tellg(); if (end < sizeof t) return false;
        f_.seekg((std::streamoff)(end - sizeof t)); f_.read((char*)&t, sizeof t); if (!f_ || memcmp(t.magic, "KNIGHT99", 8) || t.index > end || t.index + t.size + sizeof t != end) return false;
        std::vector<char> d(t.size); f_.seekg((std::streamoff)t.index); f_.read(d.data(), t.size); if (!f_ || crc(d) != t.crc) return false;
        size_t p2 = 0; auto get = [&](auto& v) { if (p2 + sizeof v > d.size()) return false; memcpy(&v, d.data() + p2, sizeof v); p2 += sizeof v; return true; };
        uint32_t n = 0, m = 0; uint64_t packed = 0, plain = 0, total = 0; if (!get(n) || !get(m)) return false;
        for (uint32_t i = 0; i < n; ++i) { Chunk c{}; if (!get(c.packed) || !get(c.size) || !get(c.crc) || c.size > 64u << 20 || c.packed > 65u << 20) return false; c.from = packed; c.at = plain; packed += c.packed; plain += c.size; chunks.push_back(c); }
        if (packed > t.index) return false;
        for (Chunk& c : chunks) c.from += t.index - packed;
        for (uint32_t i = 0; i < m; ++i) { uint64_t s = 0; uint16_t l = 0; if (!get(s) || !get(l) || p2 + l > d.size()) return false; const fs::path name = wide(std::string(d.data() + p2, l)); p2 += l; if (!safe(name)) return false; files.push_back({ name, s, total }); total += s; }
        return total == plain && CreateDecompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &h_);
    }
    bool sound(size_t i) { return load(i); }                 // is this piece what it was when it was packed
    bool read(uint64_t at, char* to, size_t n) {             // a stretch of the plain stream; pieces nobody asks for are never unpacked
        while (n) {
            if (now_ >= chunks.size() || at < chunks[now_].at || at >= chunks[now_].at + chunks[now_].size) {
                size_t i = 0; while (i < chunks.size() && at >= chunks[i].at + chunks[i].size) ++i;
                now_ = chunks.size(); if (i == chunks.size() || !load(i)) return false;
                plain_.resize(chunks[i].size); SIZE_T got = 0; if (!Decompress(h_, packed_.data(), packed_.size(), plain_.data(), plain_.size(), &got) || got != plain_.size()) return false;
                now_ = i;
            }
            const size_t o = (size_t)(at - chunks[now_].at), k = std::min(n, plain_.size() - o); memcpy(to, plain_.data() + o, k); to += k; at += k; n -= k;
        }
        return true;
    }
private:
    std::ifstream f_; DECOMPRESSOR_HANDLE h_ = nullptr; std::vector<char> packed_, plain_; size_t now_ = (size_t)-1;
    bool load(size_t i) { const Chunk& c = chunks[i]; packed_.resize(c.packed); f_.clear(); f_.seekg((std::streamoff)c.from); f_.read(packed_.data(), c.packed); return f_ && crc(packed_) == c.crc; }
};
