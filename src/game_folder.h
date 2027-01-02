// More than one game on this engine (docs/TOTSUGEKI.md). Rusty is the base and lies in `assets` itself. Any other game is a folder
// assets/games/<name> laid out the same way, with a file game.cfg: what lies there is taken first, what is missing comes from Rusty.
//   title=Totsugeki! Mix        the name in the menu and on the window
//   own=meta/BG                 files of Rusty beginning like this are not taken (may be repeated)
//   shared=music/LOGO          .. but these are, all the same
//   stage1=STAGE 1|ETAP 1       name of a map, English and Polish
// The engine never asks which game it is: it asks at() for a file and the lines of game.cfg for the rest.
#pragma once
#include <cstdio>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include <algorithm>
#include <dirent.h>

namespace gamedir {
struct Info {
    std::string id, title;                                 // id: name of the folder, empty for Rusty
    std::vector<std::string> own, shared;
    std::map<std::string, std::string> words;              // every other line
};
inline std::string root;                                   // the data folder of this machine
inline Info now;                                           // chosen at the start of the program, the same to its end

inline bool read(const std::string& id, Info& g) {
    std::FILE* f = std::fopen((root + "/games/" + id + "/game.cfg").c_str(), "rb");
    if (!f) return false;
    g = Info{}; g.id = g.title = id;
    char b[512];
    while (std::fgets(b, sizeof b, f)) {
        std::string l = b;
        while (!l.empty() && (l.back() == '\n' || l.back() == '\r' || l.back() == ' ')) l.pop_back();
        const size_t e = l.find('=');
        if (l.empty() || l[0] == '#' || e == std::string::npos) continue;
        const std::string k = l.substr(0, e), v = l.substr(e + 1);
        if (k == "title") g.title = v; else if (k == "own") g.own.push_back(v); else if (k == "shared") g.shared.push_back(v); else g.words[k] = v;
    }
    std::fclose(f);
    return true;
}
// all games there are, Rusty first
inline std::vector<Info> all() {
    std::vector<Info> out(1);
    out[0].title = "Rusty '94";
    if (DIR* d = opendir((root + "/games").c_str())) {
        Info g;
        while (const dirent* e = readdir(d)) if (e->d_name[0] != '.' && read(e->d_name, g)) out.push_back(g);
        closedir(d);
    }
    std::sort(out.begin() + 1, out.end(), [](const Info& a, const Info& b) { return a.title < b.title; });
    return out;
}
inline bool choose(const std::string& id) {
    Info g;
    if (!id.empty() && !read(id, g)) return false;
    now = std::move(g);
    return true;
}
// where a file of the data really lies; `path` begins with the data folder
inline std::string at(const std::string& path) {
    if (now.id.empty() || path.compare(0, root.size() + 1, root + "/") != 0) return path;
    const std::string rest = path.substr(root.size() + 1), mine = root + "/games/" + now.id + "/" + rest;
    for (const std::string& o : now.shared) if (rest.compare(0, o.size(), o) == 0) return path;
    for (const std::string& o : now.own) if (rest.compare(0, o.size(), o) == 0) return mine;
    if (std::FILE* f = std::fopen(mine.c_str(), "rb")) { std::fclose(f); return mine; }
    return path;
}
// saves and settings of their own: rusty_save.dat -> totsugeki_save.dat
inline std::string userName(const std::string& name) { return now.id.empty() || name.compare(0, 6, "rusty_") ? name : now.id + name.substr(5); }
// Maps of their own: lines map1=.. map2=.. one after another. Inside the engine they bear the numbers 101, 102, .. so that no rule of
// one of Rusty's maps (1..20) ever meets them.
inline int maps() { int n = 0; while (now.words.count("map" + std::to_string(n + 1))) ++n; return n; }
inline int mapNumber(int n) { const int all = maps(); return all ? 100 + std::clamp(n > 100 ? n - 100 : n, 1, all) : std::clamp(n, 1, 20); }
inline std::string mapFile(int n) { return std::to_string(n > 100 ? n - 100 : n); }          // the number its files carry
inline std::string line(const std::string& key) { const auto it = now.words.find(key); return it == now.words.end() ? std::string() : it->second; }
// a line of game.cfg in two languages, or what the engine has itself
inline const char* word(const std::string& key, bool pl, const char* otherwise) {
    const auto it = now.words.find(key);
    if (it == now.words.end()) return otherwise;
    static std::map<std::string, std::string> kept;        // the callers keep the pointer
    const size_t bar = it->second.find('|');
    std::string& s = kept[now.id + key + (pl ? "/pl" : "/en")];
    s = bar == std::string::npos ? it->second : pl ? it->second.substr(bar + 1) : it->second.substr(0, bar);
    return s.c_str();
}
}
