#pragma once
#include "boot.h"
#include "install.h"
#include "run.h"
#include "setup.h"
#include <chrono>
#include <map>

// The prompt, the menu, the last screen. The prompt is a live one: after the start it waits for a command, as a computer of 1994 did.
// Whoever does not care for typing presses ENTER alone (or clicks), and the command of the hint types itself.
class Dos {
public:
    explicit Dos(Pc& pc) : p(pc), m(pc.m) {}

    void run() {
        const bool first = !p.set("installed");
        boot::start(p, p.set("quick") && !first);
        disk();
        dir = first ? "D:\\" : "C:\\RUSTY94";
        if (!first && p.set("straight")) { prompt(); m.type("RUSTY94", .05); m.print("\n"); play(); }
        hint(); prompt();
        shell();
        off();
    }

private:
    Pc& p;
    Machine& m;
    std::string dir;

    void prompt() { m.mode = Machine::TEXT; m.cursor = true; m.ink = 0x07; m.print(dir + ">"); }
    void hint() {
        if (p.set("installed")) m.print(p.L("RUSTY94 starts the game, SETUP changes the settings, HELP lists the rest.\nENTER on its own opens the menu.\n\n", "RUSTY94 uruchamia grę, SETUP zmienia ustawienia, HELP pokazuje resztę.\nSam ENTER otwiera menu.\n\n"), 0x07);
        else m.print(p.L("RUSTY '94 is in drive D:. Type SETUP and press ENTER to install it.\nCan't be bothered to type? Just press ENTER.\n\n", "Płyta RUSTY '94 jest w napędzie D:. Wpisz SETUP i naciśnij ENTER, żeby zacząć.\nNie chce ci się pisać? Wystarczy sam ENTER.\n\n"), 0x07);
    }
    void extender(const char* what, double sec) { m.print("DOS/4GW Protected Mode Run-time  Version 1.95\n\n"); m.wait(.45); m.print(what); m.wait(sec); }
    void install() {
        m.noise.seekCd(); m.wait(.5); extender("Loading SETUP.EXE...\n", .5); m.noise.seekCd(); m.wait(.6);
        m.cursor = false;
        const Installer::Result res = Installer(p).run();
        m.mode = Machine::TEXT; m.cls(); m.colours(); m.cursor = true;
        if (res == Installer::LEFT) { p.readChoice(); m.print(p.L("Setup was cancelled. RUSTY '94 is not installed.\n\n", "Instalacja przerwana. RUSTY '94 nie jest zainstalowana.\n\n")); return; }
        p.saveChoice(); p.set("installed") = 1; p.set("quick") = 1; p.saveOwn();
        disk(); dir = "C:\\RUSTY94";
        if (res == Installer::PLAY) { prompt(); m.type("RUSTY94", .05); m.print("\n"); play(); }
        hint();
    }

    // ---- the title in letters
    std::vector<uint8_t> title;
    void drawTitle(int x, int y) {
        if (title.empty()) { std::ifstream f(p.assets + "/launcher/TITLE.ans16", std::ios::binary); title.assign(std::istreambuf_iterator<char>(f), {}); }
        if (title.size() < 50) return;
        for (int i = 0; i < 16; ++i) m.pal[i] = 0xFF000000u | (uint32_t)title[i * 3] << 16 | (uint32_t)title[i * 3 + 1] << 8 | title[i * 3 + 2];
        const int w = title[48], h = title[49]; if (title.size() < 50 + (size_t)w * h * 2) return;
        for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) { const uint8_t *c = &title[50 + (size_t)(j * w + i) * 2]; if (c[0] || c[1]) m.put(x + i, y + j, 0x2580, (uint8_t)(c[1] << 4 | c[0])); }
    }

    // false: switch the machine off
    bool menu() {
        int at = 0;
        for (;;) {
            struct Item { const char *en, *pl; };
            static const Item k[] = { { "Play RUSTY", "Graj w RUSTY" }, { "Settings", "Ustawienia" }, { "Manual", "Instrukcja" }, { "Run the installer again", "Uruchom instalator jeszcze raz" }, { "Back to DOS", "Wróć do DOS-u" }, { "Switch the computer off", "Wyłącz komputer" } };
            const int n = (int)SDL_arraysize(k);
            m.mode = Machine::TEXT; m.over = nullptr; m.cursor = false; m.cls(); drawTitle(3, 0);
            for (int i = 0; i < n; ++i) { const std::string s = p.L(k[i].en, k[i].pl); m.middle(0, 80, 17 + i, (i == at ? "►  " : "   ") + s + (i == at ? "  ◄" : "   "), i == at ? 0x0E : 0x07); }
            m.at(1, 24, "RUSTY '94  " RUSTY_VERSION, 0x07); const std::string s = p.soundName(p.choice["music"]) + ", " + (p.choice["picture"] == 3 ? "640 x 400" : "640 x 200"); m.at(79 - Machine::width(s), 24, s, 0x07);
            const Key key = m.ask(true);
            if (key.code == Key::HOVER) { const int i = key.y / 16 - 17; if (i >= 0 && i < n && key.x > 200 && key.x < 520) at = i; continue; }
            bool go = key.code == Key::ENTER;
            if (key.code == Key::UP) { at = (at + n - 1) % n; m.noise.key(); }
            if (key.code == Key::DOWN) { at = (at + 1) % n; m.noise.key(); }
            if (key.code == Key::ESC) { m.cls(); m.colours(); return true; }
            if (key.code == Key::CLICK) { const int i = key.y / 16 - 17; if (i >= 0 && i < n && key.x > 200 && key.x < 520) { at = i; go = true; } }
            if (!go) continue;
            m.colours(); m.cls();
            if (at == 0) { play(); }
            if (at == 1) Setup(p).run();
            if (at == 2) manual();
            if (at == 3) { install(); return true; }
            if (at == 4) return true;
            if (at == 5) return false;
        }
    }

    // ---- the game
    void play() {
        m.mode = Machine::TEXT; m.colours();
        if (p.game.empty()) { m.cls(); m.print(p.L("Cannot find the game.\nRusty94_DOS.exe has to sit in the same folder as RUSTY itself.\n\n", "Nie widzę gry.\nRusty94_DOS.exe musi leżeć w tym samym folderze co RUSTY.\n\n")); m.cursor = true; m.ask(); return; }
        m.cursor = false; m.cls();
        m.noise.seek(); extender("RUSTY '94\n\n", .2);
        m.print(std::string("Sound:  ") + (p.choice["music"] == 2 ? "UltimaChip R at 220h" : p.choice["music"] == 1 ? "CD audio, drive D:" : "NEC PC-9801-86") + "\nVideo:  " + (p.choice["picture"] == 3 ? "SVGA HiColor 640 x 400" : "VGA 640 x 200, double scan") + "\nLoading"); m.noise.seek();
        for (int i = 0; i < 6; ++i) { m.wait(.16); m.print("."); }
        m.noise.seek();
        p.sound().stopMusic();
        const bool heard = m.noise.on; m.noise.on = false;
        m.mode = Machine::DARK; m.frame();
        SDL_setenv("RUSTY_FROM_DOS", "1", 1);
        const bool ok = runGame(p.game, [&] { SDL_PumpEvents(); SDL_FlushEvents(SDL_KEYDOWN, SDL_TEXTINPUT); SDL_Delay(60); }, [&](bool there) { if (there) { SDL_ShowWindow(m.win); SDL_RaiseWindow(m.win); } else SDL_HideWindow(m.win); }, m.testing);
        m.noise.on = heard; m.forget();
        p.readChoice();                                      // what was changed in the game's own menu
        p.played = true;
        m.warm(m.now); m.mode = Machine::TEXT; m.cls();
        if (!ok) { m.print("Cannot execute " + p.game + "\n"); m.cursor = true; m.ask(); return; }
        farewell();
    }
    // the coloured page a game left behind when it ended
    void farewell() {
        m.cls(); drawTitle(3, 0);
        m.middle(0, 80, 18, p.L("Thanks for playing.", "Dzięki za grę."), 0x0E);
        m.middle(0, 80, 20, p.L("C-Lab made RUSTY in 1993. This remake was made by fans.", "RUSTY to dzieło C-Lab z 1993 roku. Ten remake zrobili fani."), 0x07);
        m.middle(0, 80, 21, p.L("It's free. If you paid for it, ask for your money back.", "Jest za darmo. Ktoś ci go sprzedał? Żądaj zwrotu pieniędzy."), 0x07);
        m.cx = 0; m.cy = 23; m.ink = 0x07; m.print(dir + ">"); m.cursor = true;
        m.ask(); m.colours(); m.cls();
    }
    void manual() {
        namespace fs = std::filesystem;
        const char* pl[] = { "Instrukcja.pdf", "docs/manuals/Rusty_Handbook_90s_PL.pdf", "manual/Rusty_Handbook_90s_PL.pdf" };
        const char* en[] = { "Manual.pdf", "docs/manuals/Rusty_Handbook_90s_EN.pdf", "manual/Rusty_Handbook_90s_EN.pdf" };
        for (int i = 0; i < 3; ++i) { const fs::path f = p.pl ? pl[i] : en[i]; std::error_code ec; if (fs::exists(f, ec)) { std::string u = fs::absolute(f).generic_string(), e; for (char c : u) e += c == ' ' ? std::string("%20") : std::string(1, c); if (!m.testing) SDL_OpenURL(("file:///" + e).c_str()); return; } }
        m.print("\n" + keysText()); m.cursor = true; m.ask();
    }
    std::string keysText() const {
        return p.L("RUSTY '94: the keys\n\n  Arrows     walk, climb, duck\n  A, SPACE   jump\n  S, CTRL    whip\n  W          sub-weapon\n  Q          next sub-weapon\n  Z          backdash\n  X, SHIFT   run\n  TAB, M     map\n  ESC        pause and settings\n  F11        full screen\n\nPrefer other keys? Change them in the game, under Controls.\n",
                   "RUSTY '94: klawisze\n\n  Strzałki   chodzenie, drabiny, kucanie\n  A, SPACJA  skok\n  S, CTRL    bicz\n  W          broń dodatkowa\n  Q          następna broń dodatkowa\n  Z          odskok w tył\n  X, SHIFT   bieg\n  TAB, M     mapa\n  ESC        pauza i ustawienia\n  F11        pełny ekran\n\nWolisz inne? Zmienisz je w grze, w menu sterowania.\n");
    }

    // ---- the disks: names and sizes for show, but the save and the settings are the player's real files, and what is made here stays till the switch
    struct File { std::string name; long long size; std::string date, text; bool own = false; };
    std::map<std::string, std::vector<File>> at;
    std::string when(const std::string& f) const { std::error_code ec; const auto t = std::filesystem::last_write_time(f, ec); if (ec) return "12-24-94"; const std::time_t c = std::time(nullptr) + std::chrono::duration_cast<std::chrono::seconds>(t - std::filesystem::file_time_type::clock::now()).count(); std::tm d{}; if (std::tm* l = std::localtime(&c)) d = *l; return boot::two(d.tm_mon + 1) + "-" + boot::two(d.tm_mday) + "-94"; }
    void disk() {
        const bool in = p.set("installed") != 0; const std::string day = "12-24-94", os = "05-31-94"; std::error_code ec;
        const File up[2] = { { ".", -1, day, "" }, { "..", -1, day, "" } };
        const std::string readme = p.L("RUSTY '94\n\nC-Lab released Rusty for the Japanese PC-98 in 1993. It never came out in the\nWest. This is what it might have looked like if it had: redrawn, rescored, and\nstill the same castle. The firms on the box, in the BIOS and in your drive bay\nnever existed either.\n\nTo install: D:, then SETUP.\nTo play:    C:, CD \\RUSTY94, then RUSTY94. RUSTY94 /? lists the switches.\n\nIt's free. If you paid for it, ask for your money back.\n",
                                    "RUSTY '94\n\nRusty wyszła w Japonii na PC-98 w 1993 roku i nigdy nie trafiła na Zachód. Tak\nmogła wyglądać, gdyby trafiła: nowe rysunki, nowe brzmienie, ten sam zamek.\nFirmy z pudełka, z BIOS-u i z napędu też nigdy nie istniały.\n\nInstalacja: D:, potem SETUP.\nGra:        C:, CD \\RUSTY94, potem RUSTY94. Przełączniki pokaże RUSTY94 /?\n\nGra jest za darmo. Ktoś ci ją sprzedał? Żądaj zwrotu pieniędzy.\n");
        at["C:\\"] = { { "DOS", -1, os, "" }, { "COMMAND.COM", 54645, os, "" }, { "CONFIG.SYS", 214, day, "DEVICE=C:\\DOS\\HIMEM.SYS\nDOS=HIGH,UMB\nFILES=40\nBUFFERS=20\nDEVICEHIGH=C:\\DOS\\TRISPIN.SYS /D:MSCD001\nDEVICEHIGH=C:\\DOS\\ULTIMA.SYS /A220 /I5 /D1\n" },
            { "AUTOEXEC.BAT", 176, day, std::string("@ECHO OFF\nPROMPT $P$G\nPATH C:\\DOS;C:\\RUSTY94\nSET ULTIMA=A220 I5 D1\nLH C:\\DOS\\MSCDEX.EXE /D:MSCD001 /L:D\n") + (in ? "CD \\RUSTY94\n" : "D:\n") } };
        if (in) at["C:\\"].insert(at["C:\\"].begin() + 1, { "RUSTY94", -1, day, "" });
        at["C:\\DOS"] = { up[0], up[1], { "CHKDSK.EXE", 12241, os, "" }, { "DOSKEY.COM", 5883, os, "" }, { "HIMEM.SYS", 29136, os, "" }, { "MEM.EXE", 32502, os, "" }, { "MSCDEX.EXE", 25361, os, "" }, { "TREE.COM", 6945, os, "" }, { "TRISPIN.SYS", 21544, "08-02-94", "" }, { "ULTIMA.SYS", 18206, "10-13-94", "" } };
        if (in) {
            auto& g = at["C:\\RUSTY94"] = { up[0], up[1], { "DOS4GW.EXE", 265420, day, "" }, { "KEYS.TXT", 512, day, keysText() }, { "MENU.COM", 4096, day, "" }, { "README.TXT", (long long)readme.size(), day, readme }, { "RUSTY94.EXE", 721408, day, "" }, { "SETUP.EXE", 98304, day, "" }, { "WEST_GFX.PAK", 18874368, day, "" } };
            const std::pair<const char*, std::string> real[] = { { "RUSTY.SAV", p.save }, { "RUSTY.CFG", p.video } };
            for (const auto& r : real) if (const auto n = std::filesystem::file_size(r.second, ec); !ec) g.push_back({ r.first, (long long)n, when(r.second), "" });
        } else at.erase("C:\\RUSTY94");
        at["D:\\"] = { { "DATA", -1, day, "" }, { "README.TXT", (long long)readme.size(), day, readme }, { "SETUP.EXE", 482304, day, "" } };
        at["D:\\DATA"] = { up[0], up[1], { "MUSIC.PAK", 31457280, day, "" }, { "RUSTY94.EXE", 721408, day, "" }, { "SCENES.PAK", 25165824, day, "" }, { "SPEECH.PAK", 18874368, day, "" }, { "WEST_GFX.PAK", 18874368, day, "" } };
    }
    // a name typed by the player as a full path without a tail; empty: no such drive
    std::string full(std::string s) const {
        for (char& c : s) if (c == '/') c = '\\';
        std::string out = dir;
        if (s.size() > 1 && s[1] == ':') { if (s[0] != 'C' && s[0] != 'D') return ""; if (s[0] != dir[0]) out = std::string(1, s[0]) + ":\\"; s.erase(0, 2); }
        if (!s.empty() && s[0] == '\\') { out = out.substr(0, 3); s.erase(0, 1); }
        for (size_t i = 0; i <= s.size();) {
            const size_t e = std::min(s.find('\\', i), s.size()); const std::string w = s.substr(i, e - i); i = e + 1;
            if (w == "..") out = parent(out); else if (!w.empty() && w != ".") out += (out.size() > 3 ? "\\" : "") + w;
        }
        return out;
    }
    static std::string parent(const std::string& d) { const size_t k = d.rfind('\\'); return d.size() <= 3 ? d : k <= 2 ? d.substr(0, 3) : d.substr(0, k); }
    static std::string leaf(const std::string& d) { return d.size() <= 3 ? "" : d.substr(d.rfind('\\') + 1); }
    File* file(const std::string& f) { const auto d = at.find(parent(f)); if (d != at.end()) for (File& i : d->second) if (i.name == leaf(f)) return &i; return nullptr; }
    static bool like(const char* m, const char* s) { return !*m ? !*s : *m == '*' ? like(m + 1, s) || (*s && like(m, s + 1)) : *s && (*m == '?' || *m == *s) && like(m + 1, s + 1); }
    static std::string upper(std::string s) { for (char& c : s) c = (char)std::toupper((unsigned char)c); return s; }
    static std::string commas(long long v) { std::string s = std::to_string(v); for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert((size_t)i, ","); return s; }
    void look(const std::string& d) { if (d[0] == 'D') { m.noise.seekCd(); m.wait(.35); } else { m.noise.seek(); m.wait(.1); } }

    std::vector<std::string> past;
    std::string readLine() {
        std::string s, base; size_t back = past.size(), pos = 0; int tab = -1;
        const int x = m.cx, y = m.cy;
        auto set = [&](const std::string& n, size_t where) { m.fill(x, y, 80 - x, 1, ' ', 7); s = n; pos = std::min(where, s.size()); m.at(x, y, s, 7); m.cx = x + (int)pos; m.cy = y; };
        m.cursor = true; m.ink = 0x07;
        for (;;) {
            const Key k = m.ask();
            if (k.code == Key::CLICK && !s.empty()) continue;
            if ((k.code == Key::ENTER || k.code == Key::CLICK) && s.empty()) { s = p.set("installed") ? "MENU" : dir[0] == 'D' ? "SETUP" : "D:\\SETUP"; m.type(s, .06); break; }
            m.noise.key();
            if (k.code == Key::ENTER) break;
            if (k.code == Key::TAB) {                        // names that begin like the last word, one after another
                if (tab < 0) base = s;
                const std::string b = upper(base); const size_t w = b.find_last_of(' ') == std::string::npos ? 0 : b.find_last_of(' ') + 1, cutAt = b.find_last_of("\\:") == std::string::npos || b.find_last_of("\\:") < w ? w : b.find_last_of("\\:") + 1;
                const std::string where = cutAt > w ? full(b.substr(w, cutAt - w)) : dir, head = b.substr(cutAt); std::vector<std::string> all;
                if (const auto d = at.find(where); d != at.end()) for (const File& f : d->second) if (f.name[0] != '.' && f.name.rfind(head, 0) == 0) all.push_back(f.name);
                if (!all.empty()) { tab = (tab + 1) % (int)all.size(); set(b.substr(0, cutAt) + all[tab], 99); }
                continue;
            }
            tab = -1;
            if (k.code == Key::ESC) set("", 0);
            if (k.code == Key::BACK && pos > 0) { std::string n = s; n.erase(pos - 1, 1); set(n, pos - 1); }
            if (k.code == Key::DEL && pos < s.size()) { std::string n = s; n.erase(pos, 1); set(n, pos); }
            if (k.code == Key::LEFT && pos > 0) set(s, pos - 1);
            if (k.code == Key::RIGHT) set(s, pos + 1);
            if (k.code == Key::HOME) set(s, 0);
            if (k.code == Key::END) set(s, 99);
            if (k.code == Key::F1 + 2 && !past.empty()) set(past.back(), 99);
            if (k.code == Key::UP && back > 0) set(past[--back], 99);
            if (k.code == Key::DOWN && back < past.size()) { ++back; set(back < past.size() ? past[back] : "", 99); }
            if (k.code == Key::CHAR && k.text.size() == 1 && (unsigned char)k.text[0] >= 32 && x + (int)s.size() < 78) { std::string n = s; n.insert(pos, k.text); set(n, pos + 1); }
        }
        if (!s.empty()) past.push_back(s);
        m.cx = x + (int)s.size(); m.print("\n");
        return s;
    }
    char ask(const std::string& s) { m.print(s); m.cursor = true; for (;;) { const Key k = m.ask(); if (k.code == Key::ESC) { m.print("\n"); return 'n'; } if (k.ch()) { m.noise.key(); m.print(k.text + "\n"); return k.ch(); } } }

    int lines = 0; bool paged = false;                       // DIR /P, MORE
    void out(const std::string& s) { for (size_t i = 0; i < s.size();) { const size_t e = std::min(s.find('\n', i), s.size() - 1); m.print(s.substr(i, e + 1 - i)); i = e + 1; m.wait(.012); if (paged && ++lines % 23 == 0) { m.print("Press any key to continue . . ."); m.ask(); m.print("\n"); } } }
    void list(const std::string& arg) {
        std::string what; bool wide = false; paged = false; lines = 0;
        for (const std::string& w : words(arg)) if (w[0] != '/') what = w; else { wide |= w.find('W') != std::string::npos; paged |= w.find('P') != std::string::npos; }
        std::string d = full(what), mask = "*";
        if (d.empty()) { noDrive(what); return; }
        if (!at.count(d)) { mask = leaf(d); d = parent(d); if (mask.find('.') == std::string::npos) mask += "*"; if (mask == "*.*") mask = "*"; }
        look(d);
        if (!at.count(d)) { m.print("\nPath not found\n\n"); return; }
        out(std::string("\n Volume in drive ") + d[0] + (d[0] == 'D' ? " is RUSTY_94\n" : " is HALCYON\n") + " Volume Serial Number is " + (d[0] == 'D' ? "1994-1224\n" : "1A2B-486D\n") + " Directory of " + d + "\n\n");
        int n = 0, i = 0; long long sum = 0;
        for (const File& f : at[d]) {
            if (!like(mask.c_str(), f.name.c_str())) continue;
            const size_t dot = f.name[0] == '.' ? std::string::npos : f.name.find('.'); char b[96];
            if (wide) { std::string c = f.size < 0 ? "[" + f.name + "]" : f.name; c.resize(16, ' '); m.print(c); if (++i % 5 == 0) out("\n"); }
            else { std::snprintf(b, sizeof b, "%-8s %-3s %14s  %s  %s\n", f.name.substr(0, dot).c_str(), dot == std::string::npos ? "" : f.name.substr(dot + 1).c_str(), f.size < 0 ? "<DIR>        " : commas(f.size).c_str(), f.date.c_str(), f.date == "05-31-94" ? " 6:22a" : " 7:30p"); out(b); }
            ++n; if (f.size > 0) sum += f.size;
        }
        if (wide && i % 5) out("\n");
        if (!n) { out("File not found\n\n"); return; }
        char b[128]; std::snprintf(b, sizeof b, "%9d file(s) %14s bytes\n%32s bytes free\n\n", n, commas(sum).c_str(), d[0] == 'D' ? "0" : commas(312606720).c_str()); out(b);
        paged = false;
    }
    void noDrive(const std::string& what) {
        if (what[0] != 'A') { m.print("Invalid drive specification\n\n"); return; }
        for (;;) { m.noise.play(Noise::FLOPPY); m.wait(.9); const char c = ask("\nNot ready reading drive A\nAbort, Retry, Fail? "); if (c != 'r') break; }
        m.print("\n");
    }
    static std::vector<std::string> words(const std::string& s) { std::vector<std::string> w; for (size_t i = 0; i < s.size();) { if (s[i] == ' ') { ++i; continue; } const size_t e = std::min(s.find_first_of(" /", i + 1), s.size()); w.push_back(s.substr(i, e - i)); i = e; } return w; }

    // RUSTY94 with switches: they are real, and stay chosen
    void game(const std::string& arg) {
        static const struct { const char *sw, *key; int v; const char *en, *pl; } k[] = {
            { "/EN", "language", 0, "English", "po angielsku" }, { "/PL", "language", 1, "Polish", "po polsku" }, { "/JP", "language", 2, "Japanese", "po japońsku" },
            { "/ULTIMA", "music", 2, "music: UltimaChip R", "muzyka: UltimaChip R" }, { "/CD", "music", 1, "music: CD audio", "muzyka: płyta CD" }, { "/PC98", "music", 0, "music: the 1993 sound", "muzyka: brzmienie z 1993" },
            { "/SVGA", "picture", 3, "640 x 400, redrawn art", "640 x 400, nowe rysunki" }, { "/VGA", "picture", 2, "640 x 200, the coarse dots of the PC-98", "640 x 200, grubszy punkt PC-98" },
            { "/WIDE", "aspect", 3, "wide screen", "szeroki ekran" }, { "/TUBE", "aspect", 0, "4:3", "4:3" }, { "/FULL", "window", 2, "full screen", "pełny ekran" }, { "/WINDOW", "window", 0, "window", "okno" } };
        bool some = false;
        for (const std::string& w : words(arg)) {
            const auto* e = std::find_if(std::begin(k), std::end(k), [&](const auto& i) { return w == i.sw; });
            if (e == std::end(k)) {
                if (w != "/?") m.print("Invalid switch - " + w + "\n");
                m.print(p.L("\nRUSTY94 [switches]     They stay set until you change them.\n\n", "\nRUSTY94 [przełączniki]     Obowiązują, dopóki ich nie zmienisz.\n\n"));
                for (const auto& i : k) { std::string s = i.sw; s.resize(10, ' '); m.print("  " + s + p.L(i.en, i.pl) + "\n"); }
                m.print("\n"); return;
            }
            p.choice[e->key] = e->v; some = true;
        }
        if (some) { p.saveChoice(); p.pl = p.choice["language"] == 1; }
        play(); disk(); hint();
    }
    void change(const std::string& cmd, const std::vector<std::string>& w) {       // MD RD DEL REN COPY: only what the player has made can go
        const bool two = cmd == "REN" || cmd == "COPY";
        if (w.size() < (two ? 2u : 1u)) { m.print("Required parameter missing\n\n"); return; }
        const std::string a = full(w[0]), b = two ? cmd == "REN" ? parent(a) + (parent(a).size() > 3 ? "\\" : "") + w[1] : full(w[1]) : "";
        look(a.empty() ? dir : a);
        if (a.empty() || (two && b.empty())) { m.print("Invalid drive specification\n\n"); return; }
        auto bad = [](const std::string& n) { const size_t d = n.find('.'); return n.empty() || n.find_first_of("*?<>|\"+=;,") != std::string::npos || (d == std::string::npos ? n.size() > 8 : d == 0 || d > 8 || n.size() - d > 4 || n.find('.', d + 1) != std::string::npos); };
        if ((cmd == "COPY" ? b : a)[0] == 'D') { m.print("Write protect error writing drive D\n\n"); return; }
        File* f = file(a);
        if (cmd == "MD") { if (f || at.count(a) || bad(leaf(a)) || !at.count(parent(a))) { m.print("Unable to create directory\n\n"); return; } at[parent(a)].push_back({ leaf(a), -1, day(), "", true }); at[a] = { { ".", -1, day(), "" }, { "..", -1, day(), "" } }; m.print("\n"); return; }
        if (!f || (f->size < 0) != (cmd == "RD")) { m.print(cmd == "RD" ? "Invalid path, not directory,\nor directory not empty\n\n" : "File not found\n\n"); return; }
        if (cmd == "COPY") {
            File c = *f; std::string to = b; if (at.count(to)) to += (to.size() > 3 ? "\\" : "") + c.name;
            if (to == a) { m.print("File cannot be copied onto itself\n        0 file(s) copied\n\n"); return; }
            if (File* o = file(to); (o && !o->own) || bad(leaf(to)) || !at.count(parent(to))) { m.print("Access denied\n        0 file(s) copied\n\n"); return; } else if (o) { c.name = o->name; c.own = true; *o = c; }
            else { c.name = leaf(to); c.own = true; at[parent(to)].push_back(c); }
            m.print("        1 file(s) copied\n\n"); return;
        }
        if (!f->own) { m.print("Access denied\n\n"); return; }
        if (cmd == "REN") { if (file(b) || bad(leaf(b)) || f->size < 0) { m.print("Duplicate file name or file not found\n\n"); return; } f->name = leaf(b); m.print("\n"); return; }
        if (cmd == "RD") { if (at[a].size() > 2 || dir == a) { m.print("Invalid path, not directory,\nor directory not empty\n\n"); return; } at.erase(a); }
        auto& d = at[parent(a)]; d.erase(std::find_if(d.begin(), d.end(), [&](const File& i) { return i.name == leaf(a); })); m.print("\n");
    }
    static std::string day() { const std::tm t = boot::today(); return boot::two(t.tm_mon + 1) + "-" + boot::two(t.tm_mday) + "-94"; }
    void tree(const std::string& d, const std::string& bars) {
        std::vector<std::string> in; for (const File& f : at[d]) if (f.size < 0 && f.name[0] != '.') in.push_back(f.name);
        for (size_t i = 0; i < in.size(); ++i) { const bool last = i + 1 == in.size(); m.print(bars + (last ? "└───" : "├───") + in[i] + "\n"); m.wait(.04); tree(d + (d.size() > 3 ? "\\" : "") + in[i], bars + (last ? "    " : "│   ")); }
    }
    void type(const File& f) {
        if (!f.text.empty()) { out("\n" + f.text + "\n"); return; }
        m.print("♥☺R▓░◄U♪►S▒T☺Y♥\n\n"); m.noise.play(Noise::BEEP);
    }
    void help() {
        m.print(p.L("\nRUSTY94   the game itself (RUSTY94 /? for switches)\nSETUP     settings; on drive D: the installer\nMENU      all of it without typing\nMANUAL    the handbook\nEXIT      switches the computer off\n\n",
                    "\nRUSTY94   sama gra (RUSTY94 /? pokaże przełączniki)\nSETUP     ustawienia, a na dysku D: instalator\nMENU      to samo bez pisania\nMANUAL    podręcznik\nEXIT      wyłącza komputer\n\n"));
        m.print("CD  CHKDSK  CLS  COPY  DATE  DEL  DIR  ECHO  MD  MEM  MORE  PATH  RD  REN\nSET  TIME  TREE  TYPE  VER  VOL\n\n");
        m.print(p.L("TAB finishes a name, F3 and the up arrow bring back the last command.\n\n", "TAB dokańcza nazwę, F3 i strzałka w górę przywołują ostatnie polecenie.\n\n"));
    }
    void shell() {                                           // until the computer is switched off
        for (;;) {
            const std::string line = readLine(); std::string up = upper(line);
            while (!up.empty() && up.back() == ' ') up.pop_back();
            up.erase(0, std::min(up.find_first_not_of(' '), up.size()));
            size_t cut = up.find_first_of(" /\\");
            if (up.rfind("CD", 0) == 0 && up.size() > 2 && up[2] == '.') cut = 2;
            std::string cmd, arg;
            if (up.size() > 3 && up[1] == ':' && up[2] == '\\') cut = std::min(up.find(' '), up.size());       // a whole path of a program
            cmd = up.substr(0, cut); arg = cut == std::string::npos ? "" : up.substr(cut); arg.erase(0, std::min(arg.find_first_not_of(' '), arg.size()));
            std::string here = dir; if (cmd.find('\\') != std::string::npos) { here = parent(full(cmd)); cmd = leaf(full(cmd)); }
            for (const char* e : { ".EXE", ".COM", ".BAT" }) if (cmd.size() > 4 && cmd.compare(cmd.size() - 4, 4, e) == 0) cmd.resize(cmd.size() - 4);
            const std::vector<std::string> w = words(arg);
            const bool in = p.set("installed") != 0, disc = here[0] == 'D';           // installed: the game is on the PATH
            if (cmd.empty()) {}
            else if (cmd == "MENU" && in) { if (!menu()) return; disk(); hint(); }
            else if (cmd == "RUSTY94" || cmd == "RUSTY") { if (in) game(arg); else m.print(p.L("RUSTY '94 is not installed yet. Go to drive D: and type SETUP.\n\n", "RUSTY '94 nie jest jeszcze zainstalowana. Przejdź na dysk D: i wpisz SETUP.\n\n")); }
            else if ((cmd == "SETUP" || cmd == "SETSOUND") && in && !disc) { m.noise.seek(); m.wait(.3); Setup(p).run(); m.cursor = true; disk(); hint(); }
            else if ((cmd == "SETUP" || cmd == "INSTALL") && disc) install();
            else if (cmd == "MANUAL") { manual(); m.print("\n"); }
            else if (cmd == "EXIT") return;
            else if (cmd == "CLS") m.cls();
            else if (cmd == "DIR") list(arg);
            else if (cmd == "VER") m.print("\nMS-DOS Version 6.22\n\n");
            else if (cmd == "VOL") m.print(disc ? "\n Volume in drive D is RUSTY_94\n Volume Serial Number is 1994-1224\n\n" : "\n Volume in drive C is HALCYON\n Volume Serial Number is 1A2B-486D\n\n");
            else if (cmd == "DATE" || cmd == "TIME") { const std::tm t = boot::today(); m.print(cmd == "DATE" ? "Current date is " + day() + "\n\n" : "Current time is " + boot::two(t.tm_hour) + ":" + boot::two(t.tm_min) + ":" + boot::two(t.tm_sec) + "\n\n"); }
            else if (cmd == "MEM") m.print("\nMemory Type        Total       Used       Free\n----------------  --------   --------   --------\nConventional          640K        22K       618K\nUpper                 155K        91K        64K\nExtended (XMS)     15,589K     1,088K    14,501K\n\nLargest executable program size       618K (632,832 bytes)\nMS-DOS is resident in the high memory area.\n\n");
            else if (cmd == "CHKDSK") { look("C:\\"); m.noise.seek(); m.wait(.8); m.print("\nVolume HALCYON     created 05-31-1994 6:22a\nVolume Serial Number is 1A2B-486D\n\n  540,672,000 bytes total disk space\n  312,606,720 bytes available on disk\n\n        8,192 bytes in each allocation unit\n       66,000 total allocation units on disk\n       38,160 available allocation units on disk\n\n      655,360 total bytes memory\n      632,832 bytes free\n\n"); }
            else if (cmd == "HELP" || cmd == "?") help();
            else if (cmd == "ECHO") m.print((arg.empty() ? "ECHO is on" : line.substr(std::min(line.size(), line.find_first_not_of(' ') + 5))) + "\n\n");
            else if (cmd == "SET") m.print("COMSPEC=C:\\COMMAND.COM\nPROMPT=$P$G\nPATH=C:\\DOS;C:\\RUSTY94\nULTIMA=A220 I5 D1\n\n");
            else if (cmd == "PATH") m.print("PATH=C:\\DOS;C:\\RUSTY94\n\n");
            else if (cmd == "TREE") { const std::string d = w.empty() ? dir : full(w[0]); if (d.empty() || !at.count(d)) m.print("Invalid path\n\n"); else { look(d); m.print("Directory PATH listing\n" + d + "\n"); tree(d, ""); m.print("\n"); } }
            else if (cmd == "MD" || cmd == "MKDIR") change("MD", w); else if (cmd == "RD" || cmd == "RMDIR") change("RD", w); else if (cmd == "DEL" || cmd == "ERASE") change("DEL", w); else if (cmd == "REN" || cmd == "RENAME") change("REN", w); else if (cmd == "COPY") change("COPY", w);
            else if (cmd == "FORMAT") { if (ask("\nWARNING, ALL DATA ON NON-REMOVABLE DISK\nDRIVE C: WILL BE LOST!\nProceed with Format (Y/N)?") == 'y') { m.noise.play(Noise::SEEK4); m.wait(.8); m.print("\nCannot format a drive with a castle on it.\n"); } m.print("Format terminated.\n\n"); }
            else if (cmd.size() == 2 && cmd[1] == ':' && arg.empty()) { if (cmd == "C:" || cmd == "D:") { if (cmd[0] != dir[0]) { dir = cmd + "\\"; if (dir[0] == 'D') { m.noise.seekCd(); m.wait(.4); } } m.print("\n"); } else noDrive(cmd); }
            else if (cmd == "TYPE" || cmd == "MORE") { const std::string f = w.empty() ? "" : full(w[0]); if (f.empty()) m.print("Required parameter missing\n\n"); else if (const File* i = file(f); i && i->size >= 0) { look(f); paged = cmd == "MORE"; lines = 0; type(*i); paged = false; } else m.print("File not found - " + w[0] + "\n\n"); }
            else if (cmd == "CD" || cmd == "CHDIR") { const std::string d = arg.empty() ? "" : full(arg); if (arg.empty()) m.print(dir + "\n\n"); else if (d.empty()) m.print("Invalid drive specification\n\n"); else if (!at.count(d)) m.print("Invalid directory\n\n"); else { if (d[0] == dir[0]) dir = d; m.print("\n"); } }
            else m.print("Bad command or file name\n\n");
            prompt();
        }
    }

    void off() {
        m.over = nullptr; m.cursor = false; m.colours(); m.cls(); m.frame();
        m.noise.play(Noise::SWITCH); m.noise.hush(); m.noise.play(Noise::SPIN_DOWN); m.noise.loop(Noise::DISK, 0, 1.2f);
        m.mode = Machine::DARK; const double end = m.now + (m.noise.on ? 1.3 : .2); while (m.now < end) m.frame();
    }
};
