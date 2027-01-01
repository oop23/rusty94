#pragma once
#include <cstdio>
#include <fstream>
#include <map>
#include <string>

// What the launcher (launcher/) was told to set: rusty_setup.cfg beside the save, lines "name number". The launcher only reads the
// player's own files; the game takes the wishes over at its next start, writes them into its settings and throws the note away.
//   music 0 PC-98, 1 CD, 2 UltimaChip R    effects 0 as the music, 1 PC-98, 2 UltimaChip R    picture 3 Ultra-HiRez, 2 PC-98 dots
//   crt 0/1    aspect 0 tube 4:3, 3 wide    window 0, 1 largest, 2 whole screen    language 0 English, 1 Polish, 2 Japanese
namespace setupfile {
using Wishes = std::map<std::string, int>;
inline Wishes read(const std::string& path) {
    Wishes w;
    std::ifstream f(path);
    std::string name; int v;
    while (f >> name >> v) w[name] = v;
    return w;
}
inline bool write(const std::string& path, const Wishes& w) {
    std::ofstream f(path, std::ios::trunc);
    for (const auto& e : w) f << e.first << ' ' << e.second << '\n';
    return (bool)f.flush();
}
inline bool has(const Wishes& w, const char* name, int lo, int hi, int& v) {
    const auto i = w.find(name);
    if (i == w.end() || i->second < lo || i->second > hi) return false;
    v = i->second;
    return true;
}
}
