#pragma once
#include "game_folder.h"
// The third language as one dictionary (assets/scripts/ja.tsv: english TAB japanese). The game goes on choosing between Polish and
// English; when Japanese is on, a text is looked up by its English just before it is measured, wrapped or drawn. So a line has one place
// to live, and a text nobody has translated yet simply stands there in English. Numbers in a text are written # in both columns.
// RUSTY_JAMISS=file collects what was drawn and not found (tools/check_japanese.py).
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace ja {
inline bool on = false;
inline std::unordered_map<std::string, std::string> words;

inline bool wide(uint32_t cp) { return cp >= 0x2E80 && cp < 0xE000 ? true : cp >= 0xFF00 && cp < 0xFFF0; }
inline bool written(const std::string& s) { for (unsigned char c : s) if (c >= 0xE3 && c <= 0xE9) return true; return false; }     // has kana or kanji

inline bool load(const std::string& path) {
    std::ifstream f(gamedir::at(path), std::ios::binary);
    std::string l;
    while (std::getline(f, l)) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        const size_t t = l.find('\t');
        if (t == std::string::npos || t + 1 >= l.size()) continue;            // a heading has no tab
        words[l.substr(0, t)] = l.substr(t + 1);
    }
    return !words.empty();
}

inline void missed(const std::string& s) {
    static const char* const to = std::getenv("RUSTY_JAMISS");
    if (!to) return;
    static std::set<std::string> told;
    bool letters = false;
    for (unsigned char c : s) letters |= (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
    if (!letters || !told.insert(s).second) return;
    if (std::FILE* f = std::fopen(to, "ab")) { std::fprintf(f, "%s\n", s.c_str()); std::fclose(f); }
}

// What stands round a word: the arrows of a value, the key of a hint ("ENTER: SELECT     ESC: BACK", "[ESC] SKIP")
inline std::string pieces(const std::string& s) {
    static const std::string L = "\xE2\x97\x84 ", R = " \xE2\x96\xBA";
    const auto word = [](const std::string& w) { const auto it = words.find(w); return it == words.end() ? std::string() : it->second; };
    if (s.size() > L.size() + R.size() && s.compare(0, L.size(), L) == 0 && s.compare(s.size() - R.size(), R.size(), R) == 0) {
        const std::string in = word(s.substr(L.size(), s.size() - L.size() - R.size()));
        return in.empty() ? in : L + in + R;
    }
    if (s[0] == '[') if (const size_t e = s.find("] "); e != std::string::npos) { const std::string in = word(s.substr(e + 2)); return in.empty() ? in : s.substr(0, e + 2) + in; }
    std::string out;
    for (size_t p = 0; p < s.size();) {                       // hints stand three blanks apart or more
        size_t e = s.find("   ", p); if (e == std::string::npos) e = s.size();
        const std::string one = s.substr(p, e - p);
        size_t c = one.find(": ");
        if (c == std::string::npos && one.size() > 4 && one[0] == '\xEE' && one[3] == ' ') c = 4;       // a button drawn as a picture, then the word
        const std::string in = c == std::string::npos ? std::string() : word(one.substr(c));
        if (in.empty()) return in;
        out += one.substr(0, c) + in;
        while (e < s.size() && s[e] == ' ') { out += ' '; ++e; }
        p = e;
    }
    return out;
}

// The Japanese of a text, or the text itself.
inline const std::string& say(const std::string& en) {
    if (!on || words.empty() || en.empty() || written(en)) return en;
    if (const auto it = words.find(en); it != words.end()) return it->second;
    static std::unordered_map<std::string, std::string> made;             // with numbers, or with blanks round it
    if (const auto it = made.find(en); it != made.end()) return it->second;
    const size_t a = en.find_first_not_of(' '), b = en.find_last_not_of(' ');
    if (a == std::string::npos) return en;
    const std::string core = en.substr(a, b - a + 1);
    std::string key; std::vector<std::string> nums;
    for (size_t i = 0; i < core.size();) {
        if (core[i] < '0' || core[i] > '9') { key += core[i++]; continue; }
        size_t j = i;
        while (j < core.size() && core[j] >= '0' && core[j] <= '9') ++j;
        nums.push_back(core.substr(i, j - i)); key += '#'; i = j;
    }
    auto it = words.find(core);
    std::string out;
    if (it != words.end()) out = it->second;
    else if (it = words.find(key); it != words.end()) {
        size_t n = 0;
        for (char c : it->second) if (c == '#' && n < nums.size()) out += nums[n++]; else out += c;
    } else if (out = pieces(core); out.empty()) { missed(core); return en; }
    if (made.size() > 600) made.clear();
    return made[en] = en.substr(0, a) + out + en.substr(b + 1);
}

// Marks that may not begin a line, and those that may not end one
inline bool notFirst(uint32_t c) {
    static const char32_t k[] = U"、。，．・：；？！゛゜ー～…）〕］｝〉》」』】ぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮヵヶ々ゝゞ,.!?)";
    for (char32_t x : k) if (x && x == c) return true;
    return false;
}
inline bool notLast(uint32_t c) {
    static const char32_t k[] = U"（〔［｛〈《「『【(";
    for (char32_t x : k) if (x && x == c) return true;
    return false;
}
}
