// The list of the sound cores and the choice among them. No core is named here.
#include "cores.h"
#include <cctype>
#include <cstdio>
#include <deque>

namespace cores {
std::string data = "assets/music_pc98/";

namespace {
struct Chip { const char* name; uint16_t type; };
constexpr Chip kChips[] = { { "ym2608", 0x0004 }, { "sdsp", 0x0010 }, { "dmg", 0x0011 } };

std::vector<Core>& ours() { static std::vector<Core> v; return v; }        // filled before main() by the files of this folder
std::vector<const svgm_chip_ops*>& given() { static std::vector<const svgm_chip_ops*> v; return v; }     // what libsvgm was handed

// libsvgm asks first for a core of its preferred tier (the exact ones), so a light one would never be taken. A chosen core is handed
// over as one of any tier. The copies stay: a player that still sounds holds on to its core.
struct Handed { const svgm_chip_ops* from; svgm_chip_ops ops; };
std::deque<Handed>& handed() { static std::deque<Handed> v; return v; }
const svgm_chip_ops* anyTier(const svgm_chip_ops* o) {
    for (Handed& h : handed()) if (h.from == o) return &h.ops;
    handed().push_back({ o, *o });
    handed().back().ops.tier = 0;
    return &handed().back().ops;
}
const svgm_chip_ops* origin(const svgm_chip_ops* o) { for (Handed& h : handed()) if (&h.ops == o) return h.from; return o; }

const char* chipOf(uint16_t type) { for (const Chip& c : kChips) if (c.type == type) return c.name; return nullptr; }

// libsvgm names its cores "YM2608 OPNA (ymfm)", "S-DSP (blargg SPC_DSP, accurate)": the first word in the brackets
std::string shortName(const char* full) {
    std::string out, s = full ? full : "";
    for (size_t i = s.rfind('('); i != std::string::npos && ++i < s.size() && std::isalnum((unsigned char)s[i]); ) out += (char)std::tolower((unsigned char)s[i]);
    return out;
}
}

Add::Add(const char* chip, const char* name, const svgm_chip_ops* ops) { ours().push_back({ chip, name, ops }); }

std::vector<Core> all() {
    std::vector<Core> v = ours();
    const svgm_chip_ops* in[64];
    const uint32_t n = svgm_backend_list(in, 64);
    for (uint32_t i = 0; i < n; ++i) {
        const char* chip = chipOf(in[i]->chip_type);
        if (chip && origin(in[i]) == in[i]) v.push_back({ chip, shortName(in[i]->name), in[i] });
    }
    return v;
}

bool use(const std::string& wanted) {
    std::vector<const svgm_chip_ops*> pick;
    const std::vector<Core> have = all();
    for (size_t i = 0; i < wanted.size(); ) {
        const size_t end = std::min(wanted.find_first_of(" \t\r\n,", i), wanted.size());
        const std::string word = wanted.substr(i, end - i);
        i = end + 1;
        if (word.empty()) continue;
        const svgm_chip_ops* found = nullptr;
        for (const Core& c : have) if (word == std::string(c.chip) + "=" + c.name) { found = anyTier(c.ops); break; }
        if (!found) { std::fprintf(stderr, "[cores] there is no %s\n", word.c_str()); return false; }
        pick.push_back(found);
    }
    for (const svgm_chip_ops* o : given()) svgm_unregister_backend(o);
    given().clear();
    for (const svgm_chip_ops* o : pick) if (svgm_register_backend(o) == SVGM_OK) given().push_back(o);
    return true;
}

std::string used() {
    std::string s;
    for (const Chip& c : kChips) if (const svgm_chip_ops* o = svgm_find_backend(c.type))
        for (const Core& k : all()) if (k.ops == origin(o)) { s += (s.empty() ? "" : " ") + std::string(c.name) + "=" + k.name; break; }
    return s;
}
}
