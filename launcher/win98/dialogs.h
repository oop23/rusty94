#pragma once
#include "classic.h"
#include "japanese.h"
#include <objbase.h>
#include <shlobj.h>
// What SETUP, AUTORUN and the one-file package share: the language, the box with a yellow triangle, where the game has been put.
inline bool pl = false, ja = false;                          // Japanese: the launcher only
inline const wchar_t* L(const wchar_t* en, const wchar_t* polish) { return ja ? japanese(en) : pl ? polish : en; }
inline Str env(const wchar_t* n) { wchar_t b[1024]; const DWORD k = GetEnvironmentVariableW(n, b, 1024); return k && k < 1024 ? Str(b, k) : L""; }
inline void ownLanguage() { pl = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_POLISH; if (const Str s = env(L"RUSTY98_PL"); !s.empty()) pl = s == L"1"; }
inline Str regKey() { return L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Rusty94Gold" + env(L"RUSTY98_KEY"); }
inline Str regText(const wchar_t* n) { wchar_t b[1024]{}; DWORD k = sizeof b - 2; return RegGetValueW(HKEY_CURRENT_USER, regKey().c_str(), n, RRF_RT_REG_SZ, nullptr, b, &k) ? L"" : b; }

inline int message(Form* over, const Str& title, const Str& t, const std::vector<std::pair<Str, int>>& b, int escape, int def = 0, Canvas::Sign s = Canvas::WARN) {
    Canvas c; c.make(8, 8); const int n = (int)b.size(), th = c.para(0, 0, 290, t), w = 370, h = std::max(40, th) + 88;
    Form f(title, w, h, over); f.escape = escape; f.paint = [&] { f.sign(s, 18, 38); f.para(64, 38, 290, t); };
    const int x = (w - n * 83 + 8) / 2; for (int i = 0; i < n; ++i) f.button(x + i * 83, h - 36, b[i].first, b[i].second, i == def);
    f.show(); if (s == Canvas::ASK) app.media(L"ding", MB_ICONQUESTION); else app.beep(s == Canvas::STOP ? MB_ICONHAND : s == Canvas::INFO ? MB_ICONASTERISK : MB_ICONEXCLAMATION); return f.wait();      // Windows itself is silent at a question now
}
inline void sorry(Form* over, const Str& title, const Str& t, Canvas::Sign s = Canvas::WARN) { message(over, title, t, { { L"OK", 1 } }, 1, 0, s); }
